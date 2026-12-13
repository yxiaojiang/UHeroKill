# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 13 · 2026-12-13 · `main` 的 HEAD 为 `1071e39c68a3251427145d9be08534eabef3532d`，Step 13 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 12 归档

HEAD 等于 `1071e39`。提交说明首行是「Step 12: 实现目标合法性校验、座次距离计算与基础攻防响应闭环」。该提交的源码没有 `TryRecover`、`ComputeFinalDamage`、`ApplyResolutionHp`、`TryAnswerRescue`、`IsDying` 或 `HeroKill.S13`。工作区另有回复、伤害、濒死，以及 Step 12 归档。`HeroKillCore.Build.cs` 与 `HeroKillGameDataLoader.cpp` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `1071e39` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 12 一行，既有条目未改。[Step 12 归档](../2026-12-13_Step12_目标校验距离与基础攻防闭环审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S13_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 回复 | 回复量小于等于 0 被拒绝。满血直接拒绝，体力不变。未满时加上回复量，再截到当前上限。写入仍走原来的 `TrySetSeatHp`。[回复](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp#L10-L31) |
| 伤害流水线 | 最终伤害按基础、来源侧、目标侧相加，低于 0 时托成 0。结果为 0 时成功返回，不改体力，也不增加伤害后计数。大于 0 才扣血；扣完仍大于 0 才派发伤害后事件。放弃防御改走这条 `Apply`，不再单独做 `max(0, 体力 - 基础伤害)`。[计算](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L111-L115) · [结算](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L163-L216) · [杀牌](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L180-L202) |
| 濒死求救 | 扣到 0 及以下时人还留在座位上，体力可以暂时为负。当前伤害事件下压入濒死子事件，从当前行动座位起依次请求 `Rescue` 或 `Pass`。每张救援牌经本次濒死事件的结算区进入弃牌堆，所以同一张牌不能再从手牌扣第二次。体力回到 0 以上就弹出子事件、派发伤害后事件，并收尾父进攻。[求救](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L219-L283) · [负体力](../../../Source/HeroKillCore/Private/Players/HeroKillPlayerState.cpp#L22-L36) |
| 死亡终局 | 从行动者数起连续两家放弃，才清掉该座位的手牌、判定区和装备区，把体力记为 0 并离场。离场不派发伤害后事件。结局仍是 `None` 时才写一次胜负；再调用 `TrySettleDeathOutcome` 失败，次数不增加。[离场](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L291-L318) · [终局](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L136-L161) |
| 范围边界 | 移牌走 `MoveCards`，子流程走已有的挂起、压栈和出栈。没有摸牌、弃置、转移锦囊，也没有多目标逐一响应或无懈抵消。伤害代码在 `Effects`，没有写入加载器。`HeroKillCore` 仍只依赖 UE `Core`。 |
| 用例 | `HeroKill.S13.Vitality.RecoverClampedAndFullRejected` 覆盖非正回复、截断到上限和满血拒绝。`HeroKill.S13.Damage.SourceThenTargetAndZeroSkipsAfter` 覆盖来源增伤后目标减伤，以及减到 0 不扣血、不派发伤害后事件。`HeroKill.S13.Dying.MultiRescueContinuesAndDeathSettlesOnce` 覆盖两张桃才救回、同一张桃不能再扣、父事件随后继续，以及两家放弃后离场且终局只写一次。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 回复、伤害请求、伤害入口和结算体力写入写明职责或用途、依赖、生命周期、参数、返回值与失败行为。减到 0 就停、濒死期间留在场上、死亡不派发伤害后事件，这三处都有中文说明。 |
| 手写源码行数 | 本步改动文件最大为 `HeroKillBattle.h` 的 344 行。伤害实现 319 行，杀牌实现 260 行，测试 199 行。`HeroKillGameDataLoader.cpp` 未改。均低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S13_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 因目标已是最新，1.82 秒退出 0；当时五个对象文件已经存在。删除这些对象文件后再次执行，10/10 完成，编译了回复、伤害、杀牌、玩家状态和 Step 13 测试并重新链接。日志无错误行、无警告行，退出 0。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S13_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S13_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S13_R1/Run1` 与 `Reviewer_S13_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=35`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。35 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。三个 `HeroKill.S13.*` 都是 `Success`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S13_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S13_R1/Run2/index.json) |
| Git 洁净 | 18 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `188A917E71F77E4B960FC1EC0CA1986E65E300FB5E3D0891812775C9A5EB3C06`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S13_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S13_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S13_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。摸牌、弃置、转移和无懈抵消留在 Step 14，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 12 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 12 归档](../2026-12-13_Step12_目标校验距离与基础攻防闭环审核/INDEX.md)
