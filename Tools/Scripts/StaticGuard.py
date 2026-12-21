#!/usr/bin/env python3
"""HeroKill 静态红线检查脚本。

职责：把 Rules.md 与 ProjectMemory.md 中可机械判定的红线转为确定性检查：
1. 手写文件行数：达 1000 行预警、达 1500 行阻断；接近预警线时提示余量。
2. HeroKillCore 纯内存与确定性红线：Build.cs 仅依赖 Core；禁用浮点、文件路径 I/O、
   非 PCG32 随机源与系统时间（编译器不会拦截这些 Core 模块自带的能力）。
3. 提示性扫描：TODO/FIXME/HACK/XXX 标记，以及生产代码注释中的审查编号（应归 CRDocs 与提交说明）。

依赖：仅使用 Python 3 标准库与本机 git，零第三方依赖。
生命周期边界：短生命周期只读命令行工具，由 Tools/Scripts/StaticGuard.bat 或构建面板调用；
退出码 0 表示无阻断项，1 表示存在 ERROR，2 表示工具自身无法完成扫描。
"""

import argparse
from pathlib import Path
import re
import subprocess
import sys


# ---------------------------------------------------------------------------
# 常量定义：扫描范围与红线阈值
# ---------------------------------------------------------------------------

SCRIPTS_DIR = Path(__file__).resolve().parent
PROJECT_ROOT = SCRIPTS_DIR.parent.parent

SCAN_ROOTS = ("Source", "Tools/Scripts")
LINE_COUNT_SUFFIXES = {".h", ".cpp", ".cs", ".py", ".bat", ".html"}
CPP_SUFFIXES = {".h", ".cpp"}

LINE_ERROR = 1500
LINE_WARN = 1000
LINE_HINT = 900
# 004 契约：技能与事件拆分单元内部目标 < 800 行。
LINE_HINT_SPLIT_UNITS = 800
SPLIT_UNIT_DIRS = (
    "Source/HeroKillCore/Private/Skills/",
    "Source/HeroKillCore/Private/Events/",
)

CORE_DIR = "Source/HeroKillCore/"
CORE_BUILD_CS = "Source/HeroKillCore/HeroKillCore.Build.cs"
CORE_ALLOWED_MODULES = {"Core"}
PRODUCTION_DIRS = ("Source/HeroKillCore/", "Source/HeroKillData/", "Source/HeroKill/")

CORE_FORBIDDEN_INCLUDES = [
    (re.compile(r"^(Misc/(Paths|FileHelper)\.h|HAL/(PlatformFile\w*|FileManager\w*)\.h|GenericPlatform/GenericPlatformFile\.h)$"),
     "Core 禁止文件路径 I/O，静态数据与存档归 HeroKillData"),
    (re.compile(r"^(Math/RandomStream\.h|random|cstdlib)$"),
     "Core 禁止非 PCG32 随机源，统一走 FHeroKillBattleRng 三路流"),
    (re.compile(r"^(chrono|ctime|HAL/PlatformTime\.h|Misc/DateTime\.h)$"),
     "Core 禁止读取系统时间，否则破坏确定性重放"),
]

CORE_FORBIDDEN_TOKENS = [
    (re.compile(r"\b(float|double)\b"),
     "Core 禁用浮点，概率与数值一律走整数／int64 定点"),
    (re.compile(r"\b(FPaths|FFileHelper|IFileManager|FPlatformFileManager|IPlatformFile)\b"),
     "Core 禁止文件路径 I/O，静态数据与存档归 HeroKillData"),
    (re.compile(r"\bFRandomStream\b|\bFMath::\w*Rand\w*|\bstd::(random_device|mt19937\w*|default_random_engine|uniform_\w+_distribution)\b|\bs?rand\s*\("),
     "Core 禁止非 PCG32 随机源，统一走 FHeroKillBattleRng 三路流"),
    (re.compile(r"\bFPlatformTime::|\bFDateTime::(Now|UtcNow|Today)\b|\bstd::chrono\b"),
     "Core 禁止读取系统时间，否则破坏确定性重放"),
]

INCLUDE_PATTERN = re.compile(r'^\s*#\s*include\s*[<"]([^">]+)[">]')
MODULE_LIST_PATTERN = re.compile(r"\w*ModuleNames\s*\.\s*Add(?:Range)?\s*\((.*?)\)\s*;", re.S)
STRING_LITERAL_PATTERN = re.compile(r'"([^"\\]*)"')
MARKER_PATTERN = re.compile(r"\b(TODO|FIXME|HACK|XXX)\b")
REVIEW_ID_PATTERN = re.compile(r"\bS\d{2}[AB]?-R\d+-\d+\b")

# 按出现顺序切分 C/C++/C# 的注释、原始字符串、普通字符串与字符字面量。
CPP_TOKEN_PATTERN = re.compile(
    r"//[^\n]*"
    r"|/\*.*?\*/"
    r'|(?<![A-Za-z0-9_])R"(?P<delim>[^\s()\\]{0,16})\(.*?\)(?P=delim)"'
    r'|"(?:\\.|[^"\\\n])*"'
    r"|(?<![A-Za-z0-9_])'(?:\\.|[^'\\\n])*'",
    re.S,
)


# ---------------------------------------------------------------------------
# 基础工具：文件枚举与源码切分
# ---------------------------------------------------------------------------

def configure_utf8_stdio():
    """统一标准输出/错误流为 UTF-8，避免 Windows 控制台与构建面板中文乱码。"""
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            try:
                stream.reconfigure(encoding="utf-8", errors="replace")
            except (OSError, ValueError):
                pass


def list_candidate_files():
    """列出扫描范围内已跟踪及未被忽略的手写文件（相对路径，正斜杠）。

    借助 .gitignore 天然排除 Binaries/Intermediate/__pycache__ 等生成物；
    git 不可用时抛出 RuntimeError，由主入口转为退出码 2。
    """
    proc = subprocess.run(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", *SCAN_ROOTS],
        cwd=str(PROJECT_ROOT),
        capture_output=True,
    )
    if proc.returncode != 0:
        err_text = proc.stderr.decode("utf-8", errors="replace").strip()
        raise RuntimeError(f"git ls-files 失败（rc={proc.returncode}）：{err_text}")

    files = set()
    for entry in proc.stdout.split(b"\x00"):
        if not entry:
            continue
        rel = entry.decode("utf-8", errors="surrogateescape")
        lowered = rel.lower()
        if "/thirdparty/" in lowered or lowered.endswith(".generated.h"):
            continue
        if Path(rel).suffix.lower() not in LINE_COUNT_SUFFIXES:
            continue
        # 已跟踪但工作区已删除的文件不参与扫描。
        if (PROJECT_ROOT / rel).is_file():
            files.add(rel)
    return sorted(files)


def blank(segment):
    """把片段内除换行外的字符替换为空格，保持行列号不变。"""
    return re.sub(r"[^\r\n]", " ", segment)


def split_cpp_source(text):
    """返回三份与原文等长的视图：去注释保留字符串、纯代码（注释与字符串均抹去）、纯注释。"""
    keep, code, comments = [], [], []
    cursor = 0
    for match in CPP_TOKEN_PATTERN.finditer(text):
        plain = text[cursor:match.start()]
        keep.append(plain)
        code.append(plain)
        comments.append(blank(plain))

        token = match.group(0)
        if token.startswith("//") or token.startswith("/*"):
            keep.append(blank(token))
            code.append(blank(token))
            comments.append(token)
        else:
            keep.append(token)
            code.append(blank(token))
            comments.append(blank(token))
        cursor = match.end()

    tail = text[cursor:]
    keep.append(tail)
    code.append(tail)
    comments.append(blank(tail))
    return "".join(keep), "".join(code), "".join(comments)


def read_text(rel_path):
    """以 UTF-8（兼容 BOM）读取文本，非法字节替换后继续扫描。"""
    return (PROJECT_ROOT / rel_path).read_bytes().decode("utf-8-sig", errors="replace")


# ---------------------------------------------------------------------------
# 检查项
# ---------------------------------------------------------------------------

class Report:
    """收集分级诊断；ERROR 决定退出码，WARN/INFO 仅提示。"""

    def __init__(self):
        self.items = {"ERROR": [], "WARN": [], "INFO": []}

    def add(self, level, rel_path, line, reason):
        location = f"{rel_path}:{line}" if line else rel_path
        self.items[level].append(f"[{level}] {location}  {reason}")


def check_line_count(rel_path, text, report):
    """行数按编辑器末行号计：文件以换行结尾时编辑器仍显示一个空末行。"""
    line_count = text.count("\n") + 1
    if line_count >= LINE_ERROR:
        report.add("ERROR", rel_path, None, f"{line_count} 行，已达 {LINE_ERROR} 行硬上限，须先按单一职责实质拆分")
    elif line_count >= LINE_WARN:
        report.add("WARN", rel_path, None, f"{line_count} 行，已达 {LINE_WARN} 行重构预警，须记录拆分评估")
    else:
        in_split_unit = rel_path.startswith(SPLIT_UNIT_DIRS)
        hint = LINE_HINT_SPLIT_UNITS if in_split_unit else LINE_HINT
        if line_count >= hint:
            scope = "技能／事件拆分单元设计余量" if in_split_unit else "预警线"
            report.add("INFO", rel_path, None, f"{line_count} 行，接近{scope}（{hint} 行），新增业务前先评估归属")


def check_core_build_cs(report):
    """HeroKillCore.Build.cs 的全部模块依赖只能是 Core，防止通过放宽依赖绕开纯内存红线。"""
    build_cs = PROJECT_ROOT / CORE_BUILD_CS
    if not build_cs.is_file():
        report.add("ERROR", CORE_BUILD_CS, None, "未找到 HeroKillCore 构建规则文件")
        return
    keep, _code, _comments = split_cpp_source(read_text(CORE_BUILD_CS))
    for match in MODULE_LIST_PATTERN.finditer(keep):
        line = keep.count("\n", 0, match.start()) + 1
        for module in STRING_LITERAL_PATTERN.findall(match.group(1)):
            if module not in CORE_ALLOWED_MODULES:
                report.add("ERROR", CORE_BUILD_CS, line, f"HeroKillCore 只允许依赖 Core，发现新增依赖 \"{module}\"")


def check_core_source(rel_path, keep, code, report):
    """检查 HeroKillCore 源码中的禁用头文件与禁用调用（注释与字符串已剥离）。"""
    for index, line_text in enumerate(keep.splitlines(), start=1):
        match = INCLUDE_PATTERN.match(line_text)
        if not match:
            continue
        header = match.group(1)
        for pattern, reason in CORE_FORBIDDEN_INCLUDES:
            if pattern.match(header):
                report.add("ERROR", rel_path, index, f"#include \"{header}\"：{reason}")

    for index, line_text in enumerate(code.splitlines(), start=1):
        for pattern, reason in CORE_FORBIDDEN_TOKENS:
            found = pattern.search(line_text)
            if found:
                report.add("ERROR", rel_path, index, f"{found.group(0).strip()}：{reason}")


def check_comments(rel_path, comments, report, review_counts):
    """提示 TODO 类标记；统计生产代码注释中的审查编号（测试代码允许保留）。"""
    is_production = rel_path.startswith(PRODUCTION_DIRS)
    for index, line_text in enumerate(comments.splitlines(), start=1):
        marker = MARKER_PATTERN.search(line_text)
        if marker:
            report.add("INFO", rel_path, index, f"{marker.group(1)} 标记：确认是否应根因修复，暂缓须登记 CRDocs/DEFERRED.md")
        if is_production and REVIEW_ID_PATTERN.search(line_text):
            review_counts.setdefault(rel_path, []).append(index)


# ---------------------------------------------------------------------------
# 主流程
# ---------------------------------------------------------------------------

def run(verbose):
    """执行全部检查并打印分级结果，返回退出码。"""
    files = list_candidate_files()
    report = Report()
    review_counts = {}
    max_lines = (0, "")

    check_core_build_cs(report)
    for rel_path in files:
        text = read_text(rel_path)
        line_count = text.count("\n") + 1
        if line_count > max_lines[0]:
            max_lines = (line_count, rel_path)
        check_line_count(rel_path, text, report)

        if Path(rel_path).suffix.lower() not in CPP_SUFFIXES:
            continue
        keep, code, comments = split_cpp_source(text)
        if rel_path.startswith(CORE_DIR):
            check_core_source(rel_path, keep, code, report)
        check_comments(rel_path, comments, report, review_counts)

    if review_counts:
        total = sum(len(lines) for lines in review_counts.values())
        report.add("INFO", "生产代码", None,
                   f"共 {total} 处注释写有审查编号（{len(review_counts)} 个文件），应归入 CRDocs 与提交说明，改到对应文件时顺手清理")
        for rel_path, lines in sorted(review_counts.items()):
            if verbose:
                for line in lines:
                    report.add("INFO", rel_path, line, "注释含审查编号")
            else:
                report.add("INFO", rel_path, None, f"{len(lines)} 处审查编号注释（--verbose 列出行号）")

    for level in ("ERROR", "WARN", "INFO"):
        for item in report.items[level]:
            print(item)

    errors, warns, infos = (len(report.items[level]) for level in ("ERROR", "WARN", "INFO"))
    print(f"[静态红线] 扫描 {len(files)} 个手写文件，最长 {max_lines[0]} 行（{max_lines[1]}）。")
    print(f"[静态红线] ERROR {errors} / WARN {warns} / INFO {infos}")
    if errors:
        print("[静态红线失败] 存在阻断项，修复后方可送审。", file=sys.stderr)
        return 1
    print("[静态红线通过] 无阻断项。")
    return 0


def main():
    """脚本主入口，工具自身故障返回 2，与红线违规的 1 区分。"""
    configure_utf8_stdio()
    parser = argparse.ArgumentParser(description="HeroKill 静态红线检查（行数、Core 纯内存与确定性、注释标记）")
    parser.add_argument("--verbose", action="store_true", help="逐行列出审查编号注释")
    args = parser.parse_args()
    try:
        return run(args.verbose)
    except (OSError, RuntimeError) as exc:
        print(f"[错误] {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
