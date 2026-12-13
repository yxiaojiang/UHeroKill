#!/usr/bin/env python3
"""HeroKill 本机 UE 5.4.3 工具链定位、编译、无头测试与 Git 门禁脚本。

职责：
1. 按约定定位源码编译版 UE 5.4.3（优先环境变量 UE5_ROOT，其次读取本机注册表固定 GUID），
   校验 Build.version(5.4.3)、Build.bat 与 UnrealEditor-Cmd.exe 完整可用，绝不静默回退。
2. 封装 UE5 Editor 编译（Build.bat）、无头自动化测试（UnrealEditor-Cmd -NullRHI + index.json 核验）
   以及 Git 空白/差异门禁（git diff --check 与 git diff --cached --check）。

依赖：仅使用 Python 3 标准库（winreg/subprocess/json/pathlib 等），零第三方依赖。
生命周期边界：短生命周期命令行工具，由本地开发命令或 Tools/Scripts/*.bat 调用。
"""

import argparse
from datetime import datetime
import json
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import sys
import tempfile


# ---------------------------------------------------------------------------
# 常量定义：工程路径与本机 UE 5.4.3 注册表绑定契约
# ---------------------------------------------------------------------------

SCRIPTS_DIR = Path(__file__).resolve().parent
PROJECT_ROOT = SCRIPTS_DIR.parent.parent
UPROJECT_PATH = PROJECT_ROOT / "HeroKill.uproject"
REPORTS_ROOT = PROJECT_ROOT / "AutomationReports"

UE_REG_SUBKEY = r"Software\Epic Games\Unreal Engine\Builds"
UE_REG_GUID = "{EE0914CA-4ABD-7312-EF97-09983D199F71}"
EXPECTED_UE_VERSION = (5, 4, 3)
DEFAULT_TEST_FILTER = "StartsWith:HeroKill"


def configure_utf8_stdio():
    """统一标准输出/错误流为 UTF-8，避免 Windows 控制台与构建面板中文乱码。"""
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            try:
                stream.reconfigure(encoding="utf-8", errors="replace")
            except (OSError, ValueError):
                pass


def resolve_ue5_root():
    """定位并校验本机 UE 5.4.3 根目录。

    返回：
        tuple[Path, str, str]: (UE根目录, 来源说明, 版本字符串)。
    异常：
        RuntimeError: 未找到注册路径、目录缺失、版本非 5.4.3 或核心可执行文件缺失时抛出。
    """
    env_root = os.environ.get("UE5_ROOT", "").strip()
    source_desc = ""
    raw_root = ""

    if env_root:
        raw_root = env_root
        source_desc = "环境变量 UE5_ROOT"
    else:
        if os.name != "nt":
            raise RuntimeError("非 Windows 环境未设置 UE5_ROOT，无法读取 Windows 注册表定位 UE 5.4.3。")
        import winreg

        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, UE_REG_SUBKEY) as key:
                value, _reg_type = winreg.QueryValueEx(key, UE_REG_GUID)
        except FileNotFoundError as exc:
            raise RuntimeError(
                f"未在环境变量 UE5_ROOT 或注册表 HKCU\\{UE_REG_SUBKEY}\\{UE_REG_GUID} 中找到 UE 5.4.3 路径。"
            ) from exc
        except OSError as exc:
            raise RuntimeError(f"读取 UE 5.4.3 注册表失败：{exc}") from exc

        raw_root = str(value).strip()
        source_desc = f"注册表 HKCU\\{UE_REG_SUBKEY}\\{UE_REG_GUID}"

    if not raw_root:
        raise RuntimeError(f"来自 {source_desc} 的 UE 路径为空。")

    ue_root = Path(raw_root).resolve()
    if not ue_root.is_dir():
        raise RuntimeError(f"UE 根目录不存在（来源：{source_desc}）：{ue_root}")

    # 校验 Build.version 必须精确为 5.4.3，严禁静默回退其他版本
    version_file = ue_root / "Engine" / "Build" / "Build.version"
    if not version_file.is_file():
        raise RuntimeError(f"缺少版本文件 Engine/Build/Build.version：{version_file}")

    try:
        version_data = json.loads(version_file.read_text(encoding="utf-8-sig"))
        actual_tuple = (
            int(version_data.get("MajorVersion", -1)),
            int(version_data.get("MinorVersion", -1)),
            int(version_data.get("PatchVersion", -1)),
        )
    except (OSError, ValueError, TypeError, json.JSONDecodeError) as exc:
        raise RuntimeError(f"解析 Build.version 失败：{exc}") from exc

    version_str = f"{actual_tuple[0]}.{actual_tuple[1]}.{actual_tuple[2]}"
    if actual_tuple != EXPECTED_UE_VERSION:
        expected_str = ".".join(str(x) for x in EXPECTED_UE_VERSION)
        raise RuntimeError(
            f"UE 版本不匹配：期望 {expected_str}，实际在 {ue_root} 检测到 {version_str}（严禁静默回退）。"
        )

    # 校验构建与无头测试所需核心入口文件存在
    build_bat = ue_root / "Engine" / "Build" / "BatchFiles" / "Build.bat"
    editor_cmd = ue_root / "Engine" / "Binaries" / "Win64" / "UnrealEditor-Cmd.exe"
    if not build_bat.is_file():
        raise RuntimeError(f"缺少构建脚本 Build.bat：{build_bat}")
    if not editor_cmd.is_file():
        raise RuntimeError(f"缺少无头编辑器可执行文件 UnrealEditor-Cmd.exe：{editor_cmd}")

    return ue_root, source_desc, version_str


def run_streaming_command(command, cwd=PROJECT_ROOT, env=None):
    """以 UTF-8 实时转发子进程输出并返回退出码。

    参数：
        command (list[str]): 待执行命令及参数列表。
        cwd (Path): 工作目录。
        env (dict | None): 可选环境变量覆盖。
    返回：
        int: 子进程退出码。
    """
    run_env = os.environ.copy()
    if env:
        run_env.update(env)
    run_env["PYTHONUTF8"] = "1"
    run_env["PYTHONIOENCODING"] = "utf-8"

    process = subprocess.Popen(
        command,
        cwd=str(cwd),
        env=run_env,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
        bufsize=1,
    )
    assert process.stdout is not None
    for line in process.stdout:
        sys.stdout.write(line)
        sys.stdout.flush()
    return process.wait()


def cmd_locate(_args):
    """子命令：输出已校验的 UE 5.4.3 路径信息。"""
    ue_root, source_desc, version_str = resolve_ue5_root()
    print(f"[UE5] 版本：{version_str}")
    print(f"[UE5] 来源：{source_desc}")
    print(f"[UE5] 根目录：{ue_root}")
    print(f"[UE5] Build.bat：{ue_root / 'Engine' / 'Build' / 'BatchFiles' / 'Build.bat'}")
    print(f"[UE5] UnrealEditor-Cmd.exe：{ue_root / 'Engine' / 'Binaries' / 'Win64' / 'UnrealEditor-Cmd.exe'}")
    return 0


def cmd_build(args):
    """子命令：调用本机 UE 5.4.3 Build.bat 编译目标。"""
    ue_root, source_desc, version_str = resolve_ue5_root()
    if not UPROJECT_PATH.is_file():
        raise RuntimeError(f"未找到工程文件：{UPROJECT_PATH}")

    build_bat = ue_root / "Engine" / "Build" / "BatchFiles" / "Build.bat"
    print(f"[编译] UE 版本：{version_str}（{source_desc}）")
    print(f"[编译] UE 路径：{ue_root}")
    print(f"[编译] 工程文件：{UPROJECT_PATH}")
    print(f"[编译] 目标：{args.target} Win64 {args.config}")

    command = [
        os.environ.get("COMSPEC", "cmd.exe"),
        "/d",
        "/c",
        "call",
        str(build_bat),
        args.target,
        "Win64",
        args.config,
        f"-Project={UPROJECT_PATH}",
        "-WaitMutex",
        "-UTF8Output",
    ]
    # 仅对编译子进程设置 VSLANG=1033，避免中文版 MSVC/LINK 在 UBT UTF-8 日志管道中产生替换字符乱码（S01-02）
    exit_code = run_streaming_command(command, env={"VSLANG": "1033"})
    print(f"[编译] Build.bat 退出码：{exit_code}")
    return exit_code


def cmd_test(args):
    """子命令：运行无头自动化测试并强制校验 index.json 报告。"""
    ue_root, source_desc, version_str = resolve_ue5_root()
    if not UPROJECT_PATH.is_file():
        raise RuntimeError(f"未找到工程文件：{UPROJECT_PATH}")

    editor_cmd = ue_root / "Engine" / "Binaries" / "Win64" / "UnrealEditor-Cmd.exe"

    # 每次运行默认使用全新独立报告目录，防止误读历史残留 index.json
    if args.report_dir:
        report_dir = Path(args.report_dir).resolve()
    else:
        stamp = datetime.now().strftime("%Y%m%d_%H%M%S")
        suffix = secrets.token_hex(3)
        report_dir = (REPORTS_ROOT / f"Run_{stamp}_{suffix}").resolve()
    report_dir.mkdir(parents=True, exist_ok=True)

    test_filter = args.filter
    print(f"[测试] UE 版本：{version_str}（{source_desc}）")
    print(f"[测试] UE 路径：{ue_root}")
    print(f"[测试] 过滤条件：{test_filter}")
    print(f"[测试] 报告目录：{report_dir}")

    # 添加 -ddc=NoZenLocalFallback 规避本机 ZenServer HTTP 不可达导致默认 DDC 无可写节点崩溃，
    # 并显著缩短无头启动等待耗时；添加 -stdout 将编辑器关键日志同步输出至当前管道。
    command = [
        str(editor_cmd),
        str(UPROJECT_PATH),
        "-NullRHI",
        "-NoSound",
        "-Unattended",
        "-NoSplash",
        "-UTF8Output",
        "-stdout",
        "-ddc=NoZenLocalFallback",
        f"-ExecCmds=Automation RunTests {test_filter};Quit",
        f"-ReportExportPath={report_dir}",
    ]
    exit_code = run_streaming_command(command)
    print(f"[测试] UnrealEditor-Cmd 退出码：{exit_code}")
    if exit_code != 0:
        print("[测试失败] 进程退出码非 0。", file=sys.stderr)
        return exit_code

    # 严格核验 index.json：必须存在、发现用例数非零、0 失败、0 漏跑
    index_file = report_dir / "index.json"
    if not index_file.is_file():
        print(f"[测试失败] 未生成自动化报告文件：{index_file}", file=sys.stderr)
        return 2

    try:
        report = json.loads(index_file.read_text(encoding="utf-8-sig"))
    except (OSError, json.JSONDecodeError) as exc:
        print(f"[测试失败] 解析 index.json 失败：{exc}", file=sys.stderr)
        return 2

    tests = report.get("tests") or []
    succeeded = int(report.get("succeeded", 0))
    succeeded_with_warnings = int(report.get("succeededWithWarnings", 0))
    failed = int(report.get("failed", 0))
    not_run = int(report.get("notRun", 0))
    in_process = int(report.get("inProcess", 0))

    discovered_names = [
        item.get("fullTestPath") or item.get("testDisplayName") or "<unnamed>"
        for item in tests
    ]
    print(f"[测试报告] 发现用例数：{len(tests)} | 成功：{succeeded} | 含警告成功：{succeeded_with_warnings} | 失败：{failed} | 未跑：{not_run} | 进行中：{in_process}")
    for name in discovered_names:
        print(f"  - {name}")

    if len(tests) == 0:
        print("[测试失败] 未发现任何匹配用例（严禁空跑视作通过）。", file=sys.stderr)
        return 3

    non_success = [
        item for item in tests
        if str(item.get("state", "")).lower() != "success"
    ]
    if failed != 0 or not_run != 0 or in_process != 0 or non_success:
        print(f"[测试失败] 存在未通过或未完成用例（failed={failed}, notRun={not_run}, inProcess={in_process}）。", file=sys.stderr)
        return 4

    print("[测试通过] 所有发现用例均已成功闭环。")
    return 0


def cmd_git_check(_args):
    """子命令：以严格只读方式执行 Git 空白与差异门禁（含未跟踪新文件 NUL 分隔扫描）并打印工作区状态。"""
    # 先定位真实索引路径；非 Git 仓库直接报错返回非零
    base_env = os.environ.copy()
    base_env["GIT_OPTIONAL_LOCKS"] = "0"
    idx_proc = subprocess.run(
        ["git", "rev-parse", "--git-path", "index"],
        cwd=str(PROJECT_ROOT),
        env=base_env,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if idx_proc.returncode != 0:
        err_text = idx_proc.stderr.strip() or idx_proc.stdout.strip()
        print(f"[Git门禁失败] 定位 Git 索引失败（rc={idx_proc.returncode}）：{err_text}", file=sys.stderr)
        return idx_proc.returncode

    real_index = Path(idx_proc.stdout.strip())
    if not real_index.is_absolute():
        real_index = (PROJECT_ROOT / real_index).resolve()

    # git diff --check 在 stat 缓存过期时会无视 GIT_OPTIONAL_LOCKS=0 刷新索引；
    # 复制真实索引到临时目录并通过 GIT_INDEX_FILE 运行，从根本上保证真实 .git/index 哈希与 mtime 绝对不变（S01-01）。
    with tempfile.TemporaryDirectory(prefix="herokill_git_ro_") as tmp_dir:
        git_ro_env = {"GIT_OPTIONAL_LOCKS": "0"}
        if real_index.is_file():
            tmp_index = Path(tmp_dir) / "index"
            shutil.copy2(real_index, tmp_index)
            git_ro_env["GIT_INDEX_FILE"] = str(tmp_index)

        print("[Git门禁] 检查工作区：git diff --check")
        code1 = run_streaming_command(["git", "diff", "--check"], env=git_ro_env)
        print("[Git门禁] 检查暂存区：git diff --cached --check")
        code2 = run_streaming_command(["git", "diff", "--cached", "--check"], env=git_ro_env)

        # 使用 -z 以 NUL 分隔枚举全部未跟踪且未忽略文件，避免中文/空格路径被八进制转义导致漏检（S01-01）
        ls_env = os.environ.copy()
        ls_env.update(git_ro_env)
        untracked_proc = subprocess.run(
            ["git", "ls-files", "-z", "--others", "--exclude-standard"],
            cwd=str(PROJECT_ROOT),
            env=ls_env,
            capture_output=True,
        )
        code3 = 0
        if untracked_proc.returncode != 0:
            err_text = untracked_proc.stderr.decode("utf-8", errors="replace").strip()
            print(f"[Git门禁失败] 枚举未跟踪文件失败（rc={untracked_proc.returncode}）：{err_text}", file=sys.stderr)
            code3 = untracked_proc.returncode
        else:
            raw_entries = untracked_proc.stdout.split(b"\x00")
            untracked_files = [
                entry.decode("utf-8", errors="surrogateescape")
                for entry in raw_entries
                if entry
            ]
            null_device = "NUL" if os.name == "nt" else "/dev/null"
            if untracked_files:
                print(f"[Git门禁] 只读检查 {len(untracked_files)} 个未跟踪新文件的空白与行尾规范...")
                for rel_path in untracked_files:
                    abs_path = PROJECT_ROOT / rel_path
                    try:
                        with abs_path.open("rb"):
                            pass
                    except OSError as exc:
                        print(f"[Git门禁失败] 无法读取未跟踪文件 {rel_path}：{exc}", file=sys.stderr)
                        if code3 == 0:
                            code3 = 1
                        continue

                    diff_proc = subprocess.run(
                        ["git", "diff", "--no-index", "--check", "--", null_device, rel_path],
                        cwd=str(PROJECT_ROOT),
                        env=ls_env,
                        capture_output=True,
                        text=True,
                        encoding="utf-8",
                        errors="replace",
                    )
                    if diff_proc.stdout:
                        sys.stdout.write(diff_proc.stdout)
                        sys.stdout.flush()
                    if diff_proc.stderr:
                        sys.stderr.write(diff_proc.stderr)
                        sys.stderr.flush()

                    # git diff --no-index 隐式开启 --exit-code：
                    # 干净空文件返回 0，干净非空文件返回 1（stdout 为空且无 error:/fatal:）；
                    # 存在空白违规返回 2/3（且 stdout 有诊断）；路径不可访问时 stderr 会出现 error:/fatal:。
                    stderr_lines = [line.strip().lower() for line in diff_proc.stderr.splitlines()]
                    has_git_error = any(
                        line.startswith("error:") or line.startswith("fatal:")
                        for line in stderr_lines
                    )
                    failed_file = (
                        diff_proc.returncode not in (0, 1)
                        or bool(diff_proc.stdout.strip())
                        or has_git_error
                    )
                    if failed_file:
                        err_rc = diff_proc.returncode if diff_proc.returncode != 0 else 1
                        print(f"[Git门禁失败] 未跟踪文件检查失败（rc={err_rc}）：{rel_path}", file=sys.stderr)
                        if code3 == 0:
                            code3 = err_rc

        print("[Git门禁] 当前工作区状态：git status --short")
        code4 = run_streaming_command(["git", "status", "--short"], env=git_ro_env)

    if code1 != 0 or code2 != 0 or code3 != 0 or code4 != 0:
        print(
            f"[Git门禁失败] diff={code1}, cached={code2}, untracked={code3}, status={code4}",
            file=sys.stderr,
        )
        return code1 or code2 or code3 or code4
    print("[Git门禁通过] 已跟踪与未跟踪文件的空白与换行规范均无异常。")
    return 0


def build_parser():
    """构建命令行参数解析器。"""
    parser = argparse.ArgumentParser(description="HeroKill UE 5.4.3 构建与无头测试工具")
    subparsers = parser.add_subparsers(dest="command", required=True)

    p_locate = subparsers.add_parser("locate", help="定位并校验本机 UE 5.4.3")
    p_locate.set_defaults(func=cmd_locate)

    p_build = subparsers.add_parser("build", help="编译 UE5 工程目标")
    p_build.add_argument("--target", default="HeroKillEditor", help="编译目标名（默认 HeroKillEditor）")
    p_build.add_argument("--config", default="Development", help="编译配置（默认 Development）")
    p_build.set_defaults(func=cmd_build)

    p_test = subparsers.add_parser("test", help="运行无头自动化测试并校验报告")
    p_test.add_argument("--filter", default=DEFAULT_TEST_FILTER, help="Automation RunTests 过滤表达式")
    p_test.add_argument("--report-dir", default="", help="指定报告输出目录（留空则自动创建全新目录）")
    p_test.set_defaults(func=cmd_test)

    p_git = subparsers.add_parser("git-check", help="运行 Git 差异与空白规范门禁")
    p_git.set_defaults(func=cmd_git_check)

    return parser


def main():
    """脚本主入口，统一捕获工具链异常并返回明确非零退出码。"""
    configure_utf8_stdio()
    parser = build_parser()
    args = parser.parse_args()
    try:
        return int(args.func(args))
    except RuntimeError as exc:
        print(f"[错误] {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
