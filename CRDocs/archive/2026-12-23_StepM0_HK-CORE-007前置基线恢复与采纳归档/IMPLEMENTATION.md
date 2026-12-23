# 实施与自测记录（IMPLEMENTATION）

## Step M0｜第 2 轮送审（仅整改 `M0-R1-01` 采纳归档相对链接｜Review Tier: `L1`）

- **日期／分支**　2026-12-23／`codex/architecture-eval`（工作树 `D:\TEmp\HeroKill-ArchitectureEval`，基线 `b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`）
- **整改范围**　仅处理第 1 轮唯一 P1 `M0-R1-01`，零改动任何代码、工具（`BuildPanelServer.py` 保持第 1 轮已通过版）、测试、正式 Plan 与 `Round-01/02/03` 历史快照。

### 逐项整改说明

- **`M0-R1-01`（已修复）**：
  1. [`PlanDocs/HK-CORE-007/PROPOSAL.md`](../PlanDocs/HK-CORE-007/PROPOSAL.md)：修正 19 处移入子目录后多嵌套一级的 `(HK-CORE-007/...)` 相对路径为同级相对路径（如 `KERNEL_DESIGN.md`、`Round-02/REVIEW.md`）；
  2. [`PlanDocs/HK-CORE-007/REVIEW.md`](../PlanDocs/HK-CORE-007/REVIEW.md)：修正 17 处移入子目录后层级偏移的相对路径（`HK-CORE-007/...` → 同级、`DECISIONS.md` → `../DECISIONS.md`、`HK-CORE-006/...` → `../HK-CORE-006/...`、`../.claude/` / `../docs/` / `../AutomationReports/` / `../Source/` → `../../...`），正文结论、轮次、数据与证据一字未改；
  3. [`PlanDocs/HK-CORE-007/VALIDATION.md`](../PlanDocs/HK-CORE-007/VALIDATION.md)：将已移出的旧原型路径 `../../Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp` 改指归档快照 `Round-01/HeroKillArchitectureEvalTest.cpp.txt`。
  - `Round-01/02/03` 原始归档快照原样保全未改动。

### 验证证据

- **UTF-8 全量本地相对链接核验**：扫描 `PlanDocs/` 顶层、`PlanDocs/HK-CORE-007/` 全部 8 份可浏览定稿文档、`.claude/Plan.md`、`.claude/SessionBrief.md`、`CRDocs/STATUS.md`、`CRDocs/IMPLEMENTATION.md`，全部本地相对链接 **0 处失效**（原 37 处失效全部清零）。
- **代码/工具/测试零变更复用证据**：`git diff -- Source Content Config Tools` 与第 1 轮已通过版完全一致；沿用第 1 轮独立审核实测的 174/174 全绿报告（[Run_20261223_123423_d8ab59](../AutomationReports/Run_20261223_123423_d8ab59/index.json)）、Host 50/50 + 20/20 压测与 `StaticGuard` 0 错 0 警。
- **Git 洁净检查**：`git diff --check` 与 `git diff --cached --check` 退出码均 `0`。

---

## Step M0｜第 1 轮送审（`HK-CORE-007` 前置基线恢复短门禁｜Review Tier: `L1`）

- **日期／分支**　2026-12-23／`codex/architecture-eval`（工作树 `D:\TEmp\HeroKill-ArchitectureEval`，基线 `b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`）
- **任务范围**　按已采纳 [HK-CORE-007](../PlanDocs/HK-CORE-007/STATUS.md) 与 [DECISIONS.md](../PlanDocs/DECISIONS.md) 执行 M0 前置基线恢复：
  1. 完成 `HK-CORE-007` 三轮归档、记录 `DECISIONS.md`、顶层 `PlanDocs/` 恢复 `IDLE`，并更新 `.claude/Plan.md`（85 验收点：32 已完成、53 待执行）、`.claude/SessionBrief.md` 与 [174 项逐名迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)；
  2. 归档第 1 轮选型原型至 `PlanDocs/HK-CORE-007/Round-01/HeroKillArchitectureEvalTest.cpp.txt` 并移出 `Source/HeroKillTests/Private/`，刷新 UBT 缓存重编 `HeroKillEditor` 确认 3 项 `HeroKill.ArchitectureEval.*` 不再发现；
  3. 定位并最小修复 `Tools/Scripts/BuildPanelServer.py` 的 Windows TCP RST（`WinError 10053`）偶发竞态（原四项 Host 断言 `200 / 200 / 403 / 403` 与全部 174 项既有测试代码零修改）。

### 改动说明

1. **`Tools/Scripts/BuildPanelServer.py:222–245`**（仅增 15 行）：
   - **复现与根因**：移出原型重编后首次连续两遍全量实跑（`Run_20261223_120033_f3933a` 174/174、`Run_20261223_120059_f273f4` 173/174）再次稳定复现 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 的 `WinError 10053`。根因为 `do_POST` 在 Host/路径/令牌早期拒绝分支直接 `send_json(403)` 或 `send_error(404)` 返回并关连接，未读取客户端已发送的 `b'{}'`（2 字节）请求体；Windows TCP 栈在关闭存在未读接收缓冲数据的套接字时发送 `RST`，与客户端 `getresponse()` 产生调度竞态。
   - **最小修复**：新增 `drain_bounded_body(self, max_bytes=4096)`（上限与既有 4096 字节体限一致，防止超大体滥用），在 `do_POST` 三处早期拒绝分支发送 403/404 前先排空受限体积的请求体。
2. **原型移出与文档收口**：
   - `Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp` 归档至 `PlanDocs/HK-CORE-007/Round-01/HeroKillArchitectureEvalTest.cpp.txt` 并移出测试源码目录；
   - `PlanDocs/` 归档 `HK-CORE-007/Round-03/`、更新 `DECISIONS.md`、顶层置 `IDLE`；更新 `.claude/Plan.md` 与 `.claude/SessionBrief.md`。
   - 零修改任何 `Source/HeroKillCore`、`Source/HeroKillData`、`Source/HeroKill` 与既有 `Source/HeroKillTests` 业务/测试代码。

### 实测验证证据

- **引擎与工具链**：UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`），VS2022 MSVC `14.38.33145`，Windows 10 SDK `10.0.19041.0`，系统 Python 3.13。
- **UE 编译门禁（`Tools/Scripts/BuildEditor.bat`）**：检测到源文件移除后重建 Makefile 并重新链接 `UnrealEditor-HeroKillTests.dll`，耗时 16.27s，退出码 `0`，零错误零警告。
- **Host 校验定向压测**：Python 直接循环执行 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 等价四项请求（`200 / 200 / 403 / 403`）连续 50 轮，`STRESS_PASS 50/50`，0 次 `WinError 10053`。
- **连续两遍全量无头回归（`Tools/Scripts/RunHeadlessTests.bat`）**：
  - 第 1 遍：[Run_20261223_120221_63e340/index.json](../AutomationReports/Run_20261223_120221_63e340/index.json) — 发现 **174**、成功 **174**、失败 **0**、警告 **0**、漏跑 **0**，UE 与脚本退出码均 `0`；
  - 第 2 遍：[Run_20261223_120247_4b3584/index.json](../AutomationReports/Run_20261223_120247_4b3584/index.json) — 发现 **174**、成功 **174**、失败 **0**、警告 **0**、漏跑 **0**，UE 与脚本退出码均 `0`；
  - 逐名核对：两份报告与批准基线 174 项 `fullTestPath` 全集精确一致（`NameDiffCount = 0`，0 项 `HeroKill.ArchitectureEval.*` 残留，`BuildPanelLocalHostGuard` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 均两次全绿）。
- **静态红线门禁（`Tools/Scripts/StaticGuard.bat`）**：
  ```text
  [静态红线] 扫描 210 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。
  [静态红线] ERROR 0 / WARN 0 / INFO 38
  ```
- **Git 洁净检查**：`git diff --check` 与 `git diff --cached --check` 退出码均 `0`。

### 未验证边界

- M0 仅完成采纳归档、原型移出与基线 174/174 恢复，尚未编写任何 M1 新内核（`Kernel/`）代码或开始 M1 5～8 人日计时；
- 本修复仅处理 `Content-Length <= 4096` 的小体积 POST 体排空（与面板既有 4096 上限一致），不涉及公网/高并发或超大流式请求场景（`BuildPanelServer.py` 仅绑定 `127.0.0.1` 随机端口）。
