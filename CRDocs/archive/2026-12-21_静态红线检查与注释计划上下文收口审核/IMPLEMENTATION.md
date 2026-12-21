# 静态红线检查第 1 轮实施与自测记录（归档）

> 本文件自活动区 `CRDocs/IMPLEMENTATION.md` 完整移出归档，相对路径已按归档层级调整。结论、问题 ID 与证据边界未改。

# 静态红线检查与注释、计划上下文收紧 — 实施与自测记录（IMPLEMENTATION）

> 基线提交为 `d18f28d`（Step 28A 实现）。Step 28A 第 4～6 轮已于切换本任务前完整归档至 [Step 28A 第 4～6 轮归档](../2026-12-21_Step28A_第4至6轮整改与用户裁定收口审核/INDEX.md)。本任务不占用九阶段 43 步编号，Review Tier 为 `L1`。

## 第 1 轮送审（2026-12-21｜Review Tier `L1`）

### 一、改动范围

- 新增 [StaticGuard.py](../../../Tools/Scripts/StaticGuard.py)（307 行）与 [StaticGuard.bat](../../../Tools/Scripts/StaticGuard.bat)（31 行）。脚本只读扫描 `Source/` 与 `Tools/Scripts/` 下手写 `.h/.cpp/.cs/.py/.bat/.html`，排除第三方与 `*.generated.h`。检查项：
  1. 行数按编辑器末行计：`>=1000` 为 `WARN`，`>=1500` 为 `ERROR`；接近 900 行，或技能／事件拆分单元接近 800 行，只输出 `INFO`。
  2. `HeroKillCore.Build.cs` 的模块依赖只能是 `Core`。
  3. `HeroKillCore` 源码禁止浮点、文件路径 I/O、非 PCG32 随机源与系统时间；注释和字符串不参与匹配。
  4. `TODO`／`FIXME`／`HACK`／`XXX`，以及生产代码注释中的审查编号，只输出 `INFO`，不阻断。
  5. 退出码：`0` 无阻断，`1` 存在 `ERROR`，`2` 工具自身失败。
- [BuildPanelServer.py](../../../Tools/Scripts/BuildPanelServer.py) 与 [BuildPanel.html](../../../Tools/Scripts/BuildPanel.html) 增加白名单任务 `static-guard`「静态红线检查」。
- [.claude/Rules.md](../../../.claude/Rules.md) 第 6 条改为分层注释契约：头文件公开 API 注释保留；实现体只写原因；禁止翻译式注释、补丁辩解式注释，以及生产代码中的审查编号。第 8 条与工具表接入 `StaticGuard.bat`。表格中的「八阶段 36 步」改为「九阶段 43 步」。
- [.claude/Plan.md](../../../.claude/Plan.md) 折叠第一～四阶段与第六阶段；门禁第 1、2 条写入新注释契约和送审前静态检查。Step 30 的过时行数改为拆分前 982／980、28A 后 407／640。折叠前细项写入 [Plan-archive.md](../../../.claude/Plan-archive.md)。
- [.claude/ProjectMemory.md](../../../.claude/ProjectMemory.md) 门禁小结同步静态检查。
- 未修改 `Source/`。未清理存量审查编号注释。未进入 Step 28B。外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 未纳入本任务。

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 186 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 37`。行数按编辑器末行计，故最长文件比按换行符计数多 1。 |
| 负例探针 | 临时写入 `Source/HeroKillCore/Private/GuardProbe.cpp` 后退出 1，命中 `#include "Misc/Paths.h"`、`float`、`FMath::RandRange`；注释和字符串中的同类词未报。删除探针后复跑退出 0，`Source/` 无残留。 |
| 构建面板 | 本机回环启动面板后，页面出现第 4 张卡片「静态红线检查」。点击执行后日志出现上述摘要，并显示「任务结束：静态红线检查，退出码 0。」原有编译、测试、Git 检查三张卡片仍在。 |
| 中文注释 | 新增脚本注释与面板文案为中文。 |
| 单文件行数 | 本轮新增与改动的工具文件均低于 1000 行：`StaticGuard.py` 307、`StaticGuard.bat` 31、`BuildPanelServer.py` 263、`BuildPanel.html` 192。 |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0。未跟踪的 `StaticGuard.py`、`StaticGuard.bat` 用 `git diff --no-index --check` 检查，无空白诊断。 |
| UE 编译与无头测试 | 本轮未重跑。`git diff -- Source` 为空，游戏源码与 154 项用例未改。 |

### 三、验证边界与停审

- 静态检查是文本扫描，不能替代编译、无头测试或人工审查。`INFO` 中的 83 处生产代码审查编号注释按新规则留待后续改到对应文件时清理，本轮不作为阻断项。
- `Tools/Scripts/GitDiffCheck.bat` 仍会因既有未跟踪 `Tools/HeroKill_Bundle.md` 末尾空行失败；该文件不属于本任务，也未改动。
- 限本机 Windows 命令行与构建面板。未重跑 UE 编译、154 项无头测试、正式牌将或发布包。
- 执行者未自行批准。待第 1 轮 `L1` 独立审核。
