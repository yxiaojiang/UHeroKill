# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 17 · 2026-12-13 · `main` 的 HEAD 为 `5d0aadc24168763cbf5923859d64ef7b9481f6b6`，Step 17 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 16 归档

HEAD 等于 `5d0aadc24168763cbf5923859d64ef7b9481f6b6`。提交说明首行是「Step 16: 实现万分比基础阈值、0..9999 穷举比较器与测试态强制结果」。该提交的源码没有 `FHeroKillProbPipeline`、`TryResolveIndependent` 或 `HeroKill.S17`。工作区另有定点流水线、独立判定和 Step 17 测试，以及 Step 16 归档。`HeroKillCore.Build.cs` 与 `HeroKillGameDataLoader.cpp` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `5d0aadc` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 16 一行，既有条目未改。[Step 16 归档](../2026-12-13_Step16_万分比阈值穷举比较器与测试态强制结果审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S17_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 集合求和 | 固定增量 `d` 与相对增量 `r` 先按集合加总，循环里不做除法。相对项只做 `Σr`。`Σr < -10000` 拒绝。最坏中间积用绝对值和检查，加法和乘法都有 `int64` 溢出检查。没有 `float` 或 `double`。[求和](../../../Source/HeroKillCore/Private/Probability/HeroKillProbPipeline.cpp#L117-L185) |
| 一次舍入 | `Num = (b + Σd) * (10000 + Σr)`。非负用 `(Num + 5000) / 10000`，负数用 `(Num - 5000) / 10000`。随后限幅到 `[Lower, Upper]`，有覆盖时换成选中的覆盖值，最后截断到 `[0, 10000]`。[舍入与限幅](../../../Source/HeroKillCore/Private/Probability/HeroKillProbPipeline.cpp#L187-L239) |
| 覆盖与日志 | `Lower` 是取高修正的最大值，`Upper` 是取低修正的最小值，前者大于后者报冲突。覆盖选 `Priority` 最高者，同优先级取 `(StableSourceKey, ModifierId)` 字典序最小者。修正日志按稳定键升序，不随放入顺序变化。[决胜与日志](../../../Source/HeroKillCore/Private/Probability/HeroKillProbPipeline.cpp#L140-L160) · [排序](../../../Source/HeroKillCore/Private/Probability/HeroKillProbPipeline.cpp#L241-L265) |
| 独立判定 | 每个来源单独 `TryEvaluate`，再调用 Step 16 的 `TryRoll`。成功才标记效果生效。失败的来源记录仍然保留，日志不合并。[独立抽数](../../../Source/HeroKillCore/Private/Probability/HeroKillProbPipeline.cpp#L273-L311) |
| 算例 | 审核者按公式复算，并与用例断言一致。`b=3000`：单加 `2000` 得 `5000`；单相对 `+2000` 得 `3000 * 12000 / 10000 = 3600`；取高 `2000` 不压低基数，仍为 `3000`；覆盖 `2000` 得 `2000`；固定与相对各 `+2000` 为 `(3000+2000)*12000/10000 = 6000`，交换顺序仍是 `6000`；双相对各 `+2000` 是 `Σr=4000`，得 `4200`。正半值 `1 * 5000` 舍入为 `1`，负半值 `-5000` 舍入为 `-1` 后再截断为 `0`。取高 `5000`、取低 `2000` 报冲突。同优先级 `7` 时 `A/m` 压过 `B/z`，最终为 `222`。四组样本 `(0,0)`、`(0,2000)`、`(3000,0)`、`(3000,2000)` 对阈值 `3000` 与 `2000` 的成败分别是成功/成功、成功/失败、失败/成功、失败/失败，每组都留下两条来源记录。 |
| 范围边界 | `HeroKillCore` 仍只依赖 UE `Core`。流水线在 `Probability`，没有写入加载器。没有七级漏斗、10 万次模拟或 `5σ` 回归。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 修正、汇总结果、独立来源和流水线的公开类型与方法写明职责、依赖、生命周期、参数、返回值与失败行为。相对和小于 `-10000`、同优先级不看槽位先后、负数半值远离零，这三处都有中文说明。 |
| 手写源码行数 | 本步改动文件最大为 `HeroKillProbPipeline.cpp` 的 311 行。头文件 148 行，测试 182 行。`HeroKillGameDataLoader.cpp` 未改。均低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S17_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 报告目标已是最新，退出 0。删除流水线和 Step 17 测试的对象文件后再次执行，7/7 完成并重新链接，退出 0，日志无错误行、无警告行。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S17_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S17_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S17_R1/Run1` 与 `Reviewer_S17_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=47`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。47 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。两个 `HeroKill.S17.*` 都是 `Success`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S17_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S17_R1/Run2/index.json) |
| Git 洁净 | 11 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `160C6F997A2B73B6F1DF90012745BB731D239B894B872C9874F9EE2A0B9377FA`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S17_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S17_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S17_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。七级漏斗、10 万次批量模拟和 `5σ` 统计回归留在 Step 18，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 16 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 16 归档](../2026-12-13_Step16_万分比阈值穷举比较器与测试态强制结果审核/INDEX.md)
