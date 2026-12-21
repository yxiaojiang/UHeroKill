# Step 28A 第 2 轮整改与第 3 轮送审（归档）

> 基线提交为 `a5cf980`（Step 28 收口）。本文件自活动区 `CRDocs/IMPLEMENTATION.md` 完整移出归档，相对路径已按归档层级调整。

## 第 2 轮整改与第 3 轮送审（2026-12-21｜Review Tier `L2`）

### 一、逐项整改说明与证据（仅整改 5 项 OPEN：`S28A-R1-01`、`03`、`06`、`07`、`S28A-R2-01`）

- **`S28A-R1-01`（死亡与超限重开请求 + 真实反击回原伤害窗口再补刀 + 求药前打断）**：
  - [HeroKillEventStack.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)（691 行）：`CheckEventBudget` 触发 `BudgetExceeded` 与 `MarkInternalFault` 时同步清空 `SuspendedRequests`；`RestoreLastYieldedRequestOnFailure` 在故障、终局或预算超限时直接丢弃暂存请求并保持 `OpenRequest.bOpen = false`，正常回滚亦校验响应者存活。
  - [HeroKillEventResumeRouter.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp)（369 行）：恢复暂存请求与 `switch (Kind)` 前重验父帧有效性——`Duel` 重验双方均存活，任一方已死即调用 `FinishTrick` 结清底牌并弹栈续跑（不再向死人或失效决斗发问）；同步补齐 `BorrowKnife` 持有者阵亡收尾与 `HarvestPool` 跳过死者；`DyingRescue` 重验 `Dying.bActive && Dying.EventId == EventId` 且濒死席存活且 `CurrentHp <= 0`。
  - [HeroKillBattle.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [HeroKillDamagePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)（669 行） / [HeroKillStrikePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)（702 行）：自测新回归暴露出濒死求药合法让位给嵌套攻击后，`DamagePlay::Apply` 因 `Dying.bActive` 仍为真而拒绝嵌套伤害触发故障封口，以及 `StrikePlay` / `DamagePlay` 误把外层 `IsDying()` 当成新濒死而提前返回造成残栈。已新增 `SuspendedDyings` 栈（仅 `Dying.bActive && OpenRequest.bOpen` 时维持原外部拒绝语义；合法让位后非致命嵌套伤不覆写外层濒死，致命嵌套伤压栈保存并在收尾恢复），并将挂起判断收紧为 `bNewDyingStarted = (Dying.bActive && Dying.EventId != PrevDyingEventId)`。
  - 永久回归：`HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289` 覆盖① 0/1 友方、2 敌方，0 对 1 决斗中 2 嵌套 4 伤致 1 非终局阵亡后决斗底牌弃置、栈深 0、无请求；② `EventStackBudget = 1` 根杀后压嵌套攻击触发 `BudgetExceeded` 且 `GetOpenRequest() == nullptr`；③ 反击 `2→0` 返回外层伤害窗口并触发补刀（栈深 0）；④ 求药挂起期间被 `1→0` 打断后重签新序号恢复、旧序号重放被拒、最终判 `AllyWin` 且栈深 0。
- **`S28A-R1-03`（有序目标推进、B274 同源重叠两刀、B76 与 B289）**：
  - [HeroKillStrikePlay.h](../../../Source/HeroKillCore/Public/Effects/HeroKillStrikePlay.h) / [HeroKillStrikePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)（702 行）：新增 `TryBeginMultiTarget`（单张底牌只移入结算区一次，逐项校验目标与距离但保留重复座位支持重叠两刀绝不去重，传入 `bContinueAfterActorDeath`）；`TryCompleteAfterDamage` 在无挂起追击且尚有后续目标项时，先判终局优先、再按 B76 判发起者生死（非 `bContinueAfterActorDeath` 即记录跳过原因并 `FinishAttackCards` 弃底牌），跳过已死目标项后重置单项目瞬态状态与 `VisitedTargetSeats = { NextSeat }`（每项独立转移链），并调用 `RecalculateTargetMarks` 重新求值，直至全部完成或中止才一次性弃置底牌。
  - 永久回归：`DeathBudgetOverlapB76B289` 覆盖① 单张杀重叠两刀 `{1,1}`（第 1 刀后底牌仍在结算区，第 1 刀 `1→2` 禁回传，第 2 刀重新启用目标 1 防具并允许独立 `1→2`，收尾底牌仅弃置 1 次）；② B76（座位 2 为真人友方，AI 友方 0 发起 `{1,1}`，反击杀死 0 非终局）中止第 2 刀且栈深 0；③ B289（同非终局设置、`bContinueAfterActorDeath = true`）继续第 2 刀命中；④ 终局优先于 B289（真人 0 死判 `EnemyWin`、立即停止第 2 刀且无请求）。
- **`S28A-R1-06`（独立改判来源：同席双来源、异席同名、同一实例拒重、回合末解除）**：
  - [HeroKillResumeTypes.h](../../../Source/HeroKillCore/Public/Events/HeroKillResumeTypes.h) / [HeroKillEventTypes.h](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h)：新增 `FHeroKillJudgmentModifySource { OwnerSeat, SourceId }`、`MakeJudgmentModifySourceKey`（`Seat:SourceId`，空来源归一为 `DEFAULT`）、`FHeroKillDecisionRequest::JudgmentModifySourceId` 与判定帧内 `bHasExplicitModifySources / ModifyEligibleSources / ModifyAskOrder`。
  - [HeroKillJudgment.h](../../../Source/HeroKillCore/Public/Effects/HeroKillJudgment.h) / [HeroKillJudgment.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp)（787 行） / [HeroKillDecisionPrecheck.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillDecisionPrecheck.cpp)（448 行）：新增 `TryBeginInteractiveWithSources`（先校验前置条件与封锁标记，再让位父请求）；`BuildCounterclockwiseModifyOrder` 逆时针排序并保留同席多来源相对顺序与重复席位次数；Step 0/2 跳过死者；预检与 `ContinueAfterModifyResponse` 统一使用 `Seat:SourceId` 去重与实例匹配校验（解决异席同名误拒与同席双来源无法表达问题）。
  - 永久回归：`HeroKill.S28A.ReviewR2.JudgeSourcesCancelOrderAndB132` 覆盖① 取消 `SK_LOCK` 同回合封锁、推进至下一回合自动解除并允许重启；② 显式来源 `[{1,SRC_A},{1,SRC_B},{2,SRC_A}]` 依次询问，第 2 次重用 `SRC_A` 被拒且 `Mod1B` 留手、序号不变，`1:SRC_B` 与异席同名 `2:SRC_A` 均成功。
- **`S28A-R1-07`（双取消保留相对位置与跨阶段顺序一致）**：
  - [HeroKillCardZoneManager.h](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h) / [HeroKillCardZoneManager.cpp](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp)：`FHeroKillCardMoveItem` 新增可选 `int32 TargetInsertIndex = INDEX_NONE`（不修改 `EHeroKillZoneInsertPosition` 枚举值，保留 S06 非法枚举值 2 拒绝断言）；`MoveCards` 校验 `INDEX_NONE || >= 0`，`InsertIntoLocationInternal` 按钳制下标插入并刷新 `ZoneOrderIndex`。
  - [HeroKillDelayedPlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)（914 行）：在 `BeginJudgmentPhase` 保存阶段初 `InitialJudgmentOrder` 快照并在队列推进中保留；`FinalizeDelayedCardDestination` 原位留置回 `HolderSeat` 判定区时按快照计算相对插入下标，避免 `[A,B]` 按 `B、A` 取消后颠倒为 `[B,A]`。
  - 永久回归：`JudgeSourcesCancelOrderAndB132` 覆盖座位 1 先放 `A` 再放 `B`，首轮按 `B→A` 翻前取消后判定区仍严格为 `[A,B]`，跨回合进入次轮判定阶段仍先判 `B` 再判 `A`。
- **`S28A-R2-01`（B132 雷击致回合归属者非终局阵亡自动移交与终局不移交）**：
  - [HeroKillDelayedPlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp) / [HeroKillTurnFlow.cpp](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp)：`StartNextInteractiveDelayed` 循环内检查 `ActiveSeat` 已死即停止后续延时牌；收尾清空 `DelayedActive` 后，若未终局/未故障/栈空/无请求且 `TurnOwner` 已死，则执行一次 `HandleTurnOwnerDeathCleanup`（无普通末奖、直接移交下一活席 `Start`），不再误切 `Judgment`；`TryAdvancePhase(Start)` 同步判断 `ActiveSeat != StartingSeat` 时保留新席 `Start` 阶段。
  - 永久回归：`JudgeSourcesCancelOrderAndB132` 覆盖① 0 真人、1 友、2 敌，1 触发黑桃必中 4 伤并开启 `bEnableEndWindow`，让过阵亡后 `ActiveSeat == 2`、`Phase == Start`、`RoundCount + 1`、到期状态清空、无普通末奖摸牌、栈深 0、无请求；② 真人 0 触发必中雷阵亡判 `EnemyWin`，`ActiveSeat` 仍为 0 不移交、B83 保留手牌、栈深 0、无请求。

### 二、五项硬门禁自测（第 3 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮全部新增与改动文件注释均为中文，写明职责、依赖与生命周期边界。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **184** 个手写文件（不含 `__pycache__` 与外部未跟踪 `Tools/bundle.py`），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；本轮改动文件 `HeroKillDelayedPlay.cpp` 914 行、`HeroKillJudgment.cpp` 787 行、`HeroKillStrikePlay.cpp` 702 行、`HeroKillDamagePlay.cpp` 669 行、`HeroKillEventStack.cpp` 691 行、`HeroKillEventResumeRouter.cpp` 369 行、`HeroKillDecisionPrecheck.cpp` 448 行、`HeroKillS28ARegressionFixesTest.cpp` 857 行。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（最终增量 5/5 动作，5.97 秒，此前全量改动编译 32/32 与 30/30 均退出 0；UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**152/152** 全部通过（0 失败、0 含警告成功、0 漏跑、0 进行中，6.60 秒）。与上轮 150 项名单集合精确对比：`removed = []`，`added = [HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289, HeroKill.S28A.ReviewR2.JudgeSourcesCancelOrderAndB132]`；含全部 S26/27/28/28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 不存在。[第 3 轮送审报告](../../../AutomationReports/Run_20261221_110228_589275/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（仅原有 LF/CRLF 提示）；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 三、验证边界与停审

- 限本机 Windows Editor 无头与纯内存隔离夹具，未接入 UI、正式 106 牌/39 英雄或发布包。未提交 Step 28A、未自行批准、未进入 Step 28B。待第 3 轮 `L2` 独立复审。

---
