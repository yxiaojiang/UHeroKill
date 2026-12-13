# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 10 · 2026-12-13 · `main` 的 HEAD 为 `3edcaa2667ae9c1b66990aebf4686a59869fdbee`，Step 10 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 09 归档

HEAD 等于 `3edcaa2`。提交说明首行是「Step 09: 加载英雄基础定义与双座位对局初始化」。该提交的源码没有 `TryAdvancePhase`、`EHeroKillTurnPhase`、`TryEndPlay`、`bExpiresAtTurnEnd` 或 `HeroKill.S10`。工作区另有回合阶段、回合推进，以及 Step 09 归档。`HeroKillCore.Build.cs` 与 `Content/GameData/Rules/demo_rules.json` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `3edcaa2` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 09 一行，既有条目未改。[Step 09 归档](../2026-12-13_Step09_英雄定义与双座位对局初始化审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S10_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 六阶段与座次 | 开局后座位 0 处于起始阶段。推进顺序是起始、判定、摸牌、出牌、弃牌、结束。结束阶段完成后行动权交给另一座位，并从起始阶段再开始。[开局](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L64-L70) · [推进](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L66-L132) · [交接](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L48-L63) |
| 摸牌一次 | 离开判定阶段时按对局里复制的 `DrawPerTurn` 调用已有 `DrawCards`。成功后才把阶段记为摸牌，并挡住本回合第二次摸牌。再推进只进入出牌，不再摸牌。出牌阶段不能靠普通推进跳过。[摸牌](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L80-L115) |
| 出牌与弃牌 | 出牌和结束出牌都先核对当前行动方与出牌阶段，通过后才 `MoveCards` 或改阶段。弃牌走 `DiscardCards`。上限未单独配置时等于当前体力且不低于 0。超限时弃牌张数必须正好等于超出量，成功后进入结束阶段。未超限时推进即可离开弃牌阶段。[出牌](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L135-L172) · [弃牌](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L8-L16) · [弃置](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L175-L204) |
| 回合末 | 结束阶段删除 `bExpiresAtTurnEnd` 的状态，`PerTurnCounter` 归零。`CompletedTurnCount` 与整局 `RoundCount` 各加一，不回零。跨回合状态留在表里。[清理](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L48-L63) |
| 零副作用 | 座位或阶段不符时在移牌和改阶段之前返回。失败的出牌不增加移牌序号。 |
| 范围边界 | 回合逻辑在 `Turns`，不在 `HeroKillGameDataLoader.cpp`。加载器只补读已有的 `initialHandSize` 与 `drawPerTurn`。没有意图取消、嵌套事件栈或平局终局。`HeroKillCore` 仍只依赖 UE `Core`。 |
| 用例 | `HeroKill.S10.Turn.PhaseOrderSeatRotationAndSingleDraw` 覆盖六阶段、座次交接和摸牌一次。`HeroKill.S10.Turn.DiscardLimitAndEndCleanup` 覆盖超限精确弃 3 张、未超限直过，以及回合计数归零、整局计数保留。`HeroKill.S10.Turn.RejectWrongSeatOrPhase` 覆盖错阶段和越权出牌后手牌、阶段、移牌序号与计数不变。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 阶段枚举、对局上的回合方法和玩家状态写明职责或用途、依赖、生命周期、参数、返回值与失败行为。摸牌只发生一次、出牌必须主动结束、手牌上限缺省等于体力、只删本回合状态，这四处都有中文说明。 |
| 手写源码行数 | `HeroKillTurnFlow.cpp` 205 行，`HeroKillBattle.h` 174 行，`HeroKillBattle.cpp` 111 行，`HeroKillS10TurnFlowTest.cpp` 212 行，`HeroKillGameDataLoader.cpp` 929 行。最大 929 行，低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S10_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 因目标已是最新，2.96 秒退出 0；当时五个对象文件已经存在。删除这些对象文件后再次执行，12/12 完成，编译了回合推进、对局、玩家状态、加载器和 Step 10 测试并重新链接。日志无错误行、无警告行，退出 0。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S10_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S10_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S10_R1/Run1` 与 `Reviewer_S10_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=27`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。27 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。三个 `HeroKill.S10.*` 都是 `Success`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S10_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S10_R1/Run2/index.json) |
| Git 洁净 | 17 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `BC900A1522ACFD1BC3CDF3B2E2513F3F7548ACDA35243BB6B4B0A3FC9008B16D`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S10_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S10_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S10_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。意图取消、嵌套事件栈和平局终局留在 Step 11，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 09 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 09 归档](../2026-12-13_Step09_英雄定义与双座位对局初始化审核/INDEX.md)
