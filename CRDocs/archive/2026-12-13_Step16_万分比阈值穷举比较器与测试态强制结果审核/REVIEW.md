# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 16 · 2026-12-13 · `main` 的 HEAD 为 `a4cb8af671d0c30fc8d5aa8c9aa28a230fed8f14`，Step 16 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 15 归档

HEAD 等于 `a4cb8af671d0c30fc8d5aa8c9aa28a230fed8f14`。提交说明首行是「Step 15: 实现判定翻牌、延时类卡牌、纯属性装备槽替换及基础牌核销」。该提交的源码没有 `FHeroKillPermyriad`、`TryCompareSample`、`HeroKill.S16` 或 `ForcedTest`。工作区另有万分比比较器、可选字段校验、Step 16 测试，以及 Step 15 归档。`HeroKillCore.Build.cs`、`HeroKillData.Build.cs` 与 `HeroKillGameDataLoader.cpp` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `a4cb8af` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 15 一行，既有条目未改。[Step 15 归档](../2026-12-13_Step15_判定翻牌延时牌装备替换与基础牌核销审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S16_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 配置范围 | `TryAccept` 只接受 `0..10000`。`baseProbBp`、`minProbBp`、`maxProbBp`、`overrideProbBp` 缺省时通过；出现后必须是 JSON 整数，小于 0 或大于 10000 则拒绝。演示技能文件没有后三个字段，五条技能仍能通过。比较器在 `Probability`，字段读取在 `HeroKillPermyriadJson`，没有写入 955 行的加载器。[校验](../../../Source/HeroKillCore/Private/Probability/HeroKillPermyriad.cpp#L10-L18) · [可选字段](../../../Source/HeroKillData/Private/StaticData/HeroKillPermyriadJson.cpp#L26-L59) |
| 自然判定 | 阈值为 0 确定失败，为 10000 确定成功，两者都不调用技能流，但把自然分母加一，成功时再加成功数。`0 < k < 10000` 时只调用技能流已有的 `TryNextUniform(10000)`，得到 `[0, 9999]` 的整数 `u`，严格 `u < k` 才成功。不用浮点，也不新造随机源。洗牌流和电脑流不参与。[确定结果](../../../Source/HeroKillCore/Private/Probability/HeroKillPermyriad.cpp#L98-L111) · [技能流](../../../Source/HeroKillCore/Private/Probability/HeroKillPermyriad.cpp#L113-L134) |
| 测试注入 | 请求可带技能 ID、事件 ID，以及强制成功、强制失败或指定 `u`。诊断为 `ForcedTest`，不推进技能流，也不写入自然统计。比较器没有接到正式对局界面。[注入](../../../Source/HeroKillCore/Private/Probability/HeroKillPermyriad.cpp#L52-L96) |
| 穷举比较 | `u = 2999` 在阈值 3000 下成功，`u = 3000` 失败。测试对 `0..9999` 做 10000 次真实比较，恰好 3000 次成功，不是抽样。[穷举](../../../Source/HeroKillTests/Private/HeroKillS16PermyriadTest.cpp#L63-L79) |
| 范围边界 | `HeroKillCore` 仍只依赖 UE `Core`。没有定点修正流水线、槽位无关汇总或多次独立判定。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 比较器、自然统计和配置读取的公开类型与方法写明职责、依赖、生命周期、参数、返回值与失败行为。确定结果不耗流、严格小于才成功、强制结果不进自然统计，这三处都有中文说明。 |
| 手写源码行数 | 本步改动文件最大为测试的 159 行。比较器头文件 141 行，实现 135 行，配置读取 102 行。`HeroKillGameDataLoader.cpp` 未改。均低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S16_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 报告目标已是最新，退出 0。删除比较器、配置读取和 Step 16 测试的对象文件后再次执行，10/10 完成并重新链接，退出 0，日志无错误行、无警告行。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S16_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S16_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S16_R1/Run1` 与 `Reviewer_S16_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=45`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。45 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。三个 `HeroKill.S16.*` 都是 `Success`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S16_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S16_R1/Run2/index.json) |
| Git 洁净 | 13 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `03AABF4372FBC752A0B88D47ACE394AB450CF3D54B0B90592F66A3EF6F455617`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S16_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S16_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S16_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。定点修正流水线、槽位无关汇总和多次独立判定留在 Step 17，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 15 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 15 归档](../2026-12-13_Step15_判定翻牌延时牌装备替换与基础牌核销审核/INDEX.md)
