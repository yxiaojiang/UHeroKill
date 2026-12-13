# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 18 · 2026-12-13 · `main` 的 HEAD 为 `71b4cc511ca174da19571866fa93e62f1bf0774f`，Step 18 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 17 归档

HEAD 等于 `71b4cc511ca174da19571866fa93e62f1bf0774f`。提交说明首行是「Step 17: 实现与装配槽位顺序无关的 int64 定点修正流水线及多次独立判定」。该提交的源码没有 `FHeroKillFunnel`、`FHeroKillNaturalBatch`、`HeroKill.S18` 或 `TrialsPerThreshold`。工作区另有七级漏斗、批量自然试验和 Step 18 测试，以及 Step 17 归档。`HeroKillCore.Build.cs` 与 `HeroKillGameDataLoader.cpp` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `71b4cc5` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 17 一行，既有条目未改。[Step 17 归档](../2026-12-13_Step17_int64定点修正流水线与多次独立判定审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S18_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 七级漏斗 | 分组键是来源 ID、等级、判定单位和最终阈值。七级为总事件、条件满足、通过限次及费用、确认发动、有效自然判定、自然成功、效果生效。另记玩家放弃、目标失效和强制注入。条件跳过只进总事件。放弃停在确认之前。`ForcedTest` 停在自然判定之前。判定失败进入自然分母但不算成功。成功但目标失效进入自然成功，不进效果生效。成功生效走到第 7 级。[记账](../../../Source/HeroKillCore/Private/Probability/HeroKillFunnel.cpp#L11-L59) |
| 自然触发率 | `FormatNaturalRate` 在分母为 0 时返回「无有效判定」，否则写成「成功数/判定数」。玩家放弃和强制注入都不增加 `NaturalJudgments`。五类路径加上一次强制注入后，计数是总事件 6、条件满足 5、确认发动 4、自然分母 3、自然成功 2、效果生效 1，触发率为 `2/3`。[触发率](../../../Source/HeroKillCore/Private/Probability/HeroKillFunnel.cpp#L73-L81) · [五类路径](../../../Source/HeroKillTests/Private/HeroKillS18FunnelBatchTest.cpp#L64-L93) |
| 10 万次试验 | `TrialsPerThreshold` 是源码常量 `100000`。`TryRun` 按这个次数循环，每次调用 Step 16 的 `TryRoll`，先把结果数组预留到同样长度。1500、3000、5000 各跑一遍，再用同一种子完整再跑一遍，比对成功次数、技能流消费和逐次序列。绝对偏差用 `5 × √(p × (1-p) / n)`，开方只在测试模块。试验前后 `GUObjectArray` 的占用数和槽位数不变。[循环](../../../Source/HeroKillCore/Private/Probability/HeroKillFunnel.cpp#L83-L118) · [次数](../../../Source/HeroKillTests/Private/HeroKillS18FunnelBatchTest.cpp#L15) |
| 范围边界 | `HeroKillCore` 仍只依赖 UE `Core`。漏斗在 `Probability`，没有写入加载器。没有技能 JSON 加载、多来源注册或优先队列。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 分组键、七级计数、漏斗和批量结果的公开类型与方法写明职责、依赖、生命周期、参数、返回值与失败行为。放弃不进分母、强制注入不进分母、批量循环不创建 UObject，这三处都有中文说明。 |
| 手写源码行数 | 本步改动文件最大为 `HeroKillFunnel.h` 的 177 行。实现 119 行，测试 127 行。`HeroKillGameDataLoader.cpp` 未改。均低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S18_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 报告目标已是最新，退出 0。删除漏斗和 Step 18 测试的对象文件后再次执行，7/7 完成并重新链接，退出 0，日志无错误行、无警告行。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S18_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S18_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S18_R1/Run1` 与 `Reviewer_S18_R1/Run2`，进程都跑到结束，没有中途杀掉。退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=49`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。49 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。两个 `HeroKill.S18.*` 都是 `Success`，其中 10 万次用例在两次运行里都完整结束。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S18_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S18_R1/Run2/index.json) |
| Git 洁净 | 11 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `CE457E6633432BC73AB7D7B0168D751E435967661E879AD7D05059132840F63E`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S18_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S18_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S18_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。技能 JSON 加载、多来源注册和优先队列留在 Step 19，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 17 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 17 归档](../2026-12-13_Step17_int64定点修正流水线与多次独立判定审核/INDEX.md)
