import os
from pathlib import Path

# ===== 配置区（按需修改）=====
# 本脚本放在 Tools/ 目录下，上一级就是工程根目录（与 Source、.claude、CRDocs 平级）
SCRIPT_DIR = Path(__file__).resolve().parent
ROOT_DIR = SCRIPT_DIR.parent
OUTPUT_FILE = ROOT_DIR / "HeroKill_Bundle.md"

# 要打包的文件夹（相对于工程根目录）
TARGET_DIRS = [".claude", "CRDocs", "Source"]

# 只收集这些后缀的文本文件
INCLUDE_EXTS = {".h", ".hpp", ".cpp", ".cs", ".md", ".txt", ".json"}

# 是否跳过 HeroKillTests 测试代码（默认跳过，省得文件太大）
SKIP_TESTS = True

# 是否跳过 CRDocs/archive 历史审核归档（默认跳过，只保留当前活跃审核文档；想全打改成 False）
SKIP_CRDOCS_ARCHIVE = True

# 忽略的目录名
IGNORE_DIRS = {".git", "Binaries", "Intermediate", "Saved", "DerivedDataCache"}
# ============================

def is_ignored(path: Path) -> bool:
    rel_parts = path.relative_to(ROOT_DIR).parts
    if set(rel_parts) & IGNORE_DIRS:
        return True
    if SKIP_TESTS and "HeroKillTests" in rel_parts:
        return True
    if SKIP_CRDOCS_ARCHIVE and len(rel_parts) >= 2 and rel_parts[0] == "CRDocs" and rel_parts[1] == "archive":
        return True
    return False

def collect_files():
    files = []
    for d in TARGET_DIRS:
        target = ROOT_DIR / d
        if not target.exists():
            print(f"[提示] 未找到目录，已跳过: {target}")
            continue
        for root, dirs, filenames in os.walk(target):
            root_path = Path(root)
            if is_ignored(root_path):
                dirs[:] = []  # 不再往里递归
                continue
            for name in sorted(filenames):
                fp = root_path / name
                if fp.suffix.lower() in INCLUDE_EXTS and not is_ignored(fp):
                    files.append(fp)
    return sorted(files, key=lambda p: str(p.relative_to(ROOT_DIR)))

def read_text_safely(fp: Path) -> str:
    for enc in ("utf-8", "utf-8-sig", "gbk", "latin-1"):
        try:
            return fp.read_text(encoding=enc)
        except UnicodeDecodeError:
            continue
    return fp.read_text(encoding="utf-8", errors="replace")

def main():
    files = collect_files()
    if not files:
        print(f"没有找到符合条件的文件，请确认本脚本放在 Tools/ 目录下（当前识别工程根目录: {ROOT_DIR}）。")
        return

    with OUTPUT_FILE.open("w", encoding="utf-8") as out:
        out.write("# HeroKill Project Bundle\n\n")
        out.write(f"> Project Root: `{ROOT_DIR}`\n")
        out.write(f"> Included: `{', '.join(TARGET_DIRS)}` | SKIP_TESTS={SKIP_TESTS} | SKIP_CRDOCS_ARCHIVE={SKIP_CRDOCS_ARCHIVE}\n\n")
        out.write("## 1. File List\n\n")
        for fp in files:
            rel = fp.relative_to(ROOT_DIR).as_posix()
            out.write(f"- `{rel}`\n")
        out.write("\n---\n\n## 2. File Contents\n\n")

        for fp in files:
            rel = fp.relative_to(ROOT_DIR).as_posix()
            ext = fp.suffix.lower().lstrip(".")
            lang = "cpp" if ext in ("h", "hpp", "cpp") else ("csharp" if ext == "cs" else ext)
            content = read_text_safely(fp)

            out.write(f"### FILE: `{rel}`\n\n")
            out.write(f"```{lang}\n")
            out.write(content)
            if not content.endswith("\n"):
                out.write("\n")
            out.write("```\n\n")

    size_kb = OUTPUT_FILE.stat().st_size / 1024
    print(f"打包完成！共收录 {len(files)} 个文件。")
    print(f"工程根目录: {ROOT_DIR}")
    print(f"输出文件: {OUTPUT_FILE} ({size_kb:.1f} KB)")

if __name__ == "__main__":
    main()