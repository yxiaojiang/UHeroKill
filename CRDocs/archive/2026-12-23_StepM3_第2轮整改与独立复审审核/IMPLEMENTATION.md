# 实施与自测记录（IMPLEMENTATION）— Step M3（第 2 轮归档）

## 第 2 轮整改与自测记录（Step M3 P1 全量整改）

### 1. 逐项整改明细（`M3-R1-01`～`05` + P2 顺手清理）

1. **`M3-R1-01`（回合/阶段显式续点状态机、双 `D01` 互斥、死席清理与阶段定向监听）**：
   - 在 `HKTurnPhaseKernel.h` / `HKTurnPhaseFrames.cpp` 引入 17 态显式续点枚举 `EHKTurnResumeStep` 与 `PumpTurnStateMachine()`，覆盖开局（`G02/G03/G04`）、轮（`G05`）、回合（`T01/T10/T02`）、阶段（`T03/T07/T04/D01/D03/T05/T06`）、回合末（`T08/T09`）及 B132（`T11`）。任意窗口挂起立即停在精确续点，恢复后无损续跑主流程（实测 `T04` 挂起恢复后正常摸牌 2 张完整生效，`T08` 挂起不提前换席）。
   - `RecheckHookCandidateRealtime` 与 `ExecuteHookAction` 严格落实双 `D01` 替摸互斥（首个成立后同窗次项不询问、不扣额度、不写 `Exec:` 日志）。
   - `TryMarkSeatDead` 拒绝已死亡座位重复结算死亡；非终局死亡的回合归属者立即清理悬空 `OpenRequest`、`PlayIntent` 与归属窗口后推进 `T11`。
   - `FHKTurnHookBehavior` 新增 `TOptional<EHeroKillTurnPhase> RequiredPhase` 阶段定向过滤；`07.09` 改由真实 `End` 阶段 `T04` 触发结束摸三；`07.10` 实装席 1 判定区延时牌并断言跳整回合后原位留置且绑定顺延。
2. **`M3-R1-02`（256 根预算预留、`SpecialDependencies`、`FreezePackageCandidates`、窗口双点重验与 `bAccept` 门禁）**：
   - 接通 `FHKBudgetState` 写入前预留与核销（覆盖出牌提交、移牌写点、摸牌写点、触发窗口与钩子执行），超限触发 `SealFault(EHKFaultCode::BudgetExceeded)` 置 `MatchEndKind = Faulted`（明确区分平局）。
   - `TryStart` 保存 `SpecialDependencies`，并在 `TryAdvancePendingWindows` 按 `SortCandidatesB68` 降序拓扑赋权写入 `SpecialDepOrder`；`RecordAndDispatchFactPackage` 在首个子效果前调用 `Registry.FreezePackageCandidates` 冻结同包候选，中途新注册来源绝不追认。
   - 接入 `FHKWindowScheduler` 完整调度（`NeedsOwnerOrderChoice`、`TryApplyOwnerOrderChoice`、`TrySelectNextExecutable`、`MarkSingleItemDeclined`、`GlobalOpportunityStates` 跨入口去重）；出队与确认双点实时重验在位、`SourceGeneration`、`DisableTokens`、额度、`RequiredPhase` 与动作前置条件，失败零扣额度零写 `Exec:`。
   - `SubmitDecision` 对 `SelectTargetCard` 与 `bCanDecline == false` 强制请求严格拒绝 `bAccept == false` 并保留原请求。
3. **`M3-R1-03`（删除 `TryBuildBusinessFact` 静默绕过、换装来源预检原子化、`TryCommitDraw` 校验前置、`D06` 恰好抽空边界与独立离槽）**：
   - 彻底删除 `HKCardMoveWritePoint.cpp` 与 `HKTurnPhaseWindows.cpp` 中全部 `Draft.bFrozen = true` 绕过分支及未使用的 `MakeBaseFact`（顺手清理 P2 备注 1），所有业务投影严格经 `TryBuildBusinessFact` 校验通过。
   - 在 `Zones.MoveCards` 前新增 `PrecheckEquipmentSourceSync`（于注册表隔离副本按先离槽后入槽预演全部装备来源变更），非法新来源原子拒绝且牌区/旧来源/日志零副作用；`M08` 强制校验目的区为 `DiscardPile`。
   - `TryCommitDraw` 将 `RequestedCount > 0` 与席位边界校验前置至 `D04` 之前；`CommitDraw` 修正 `bWasNonEmptyAndDepleted = (DrawBefore > 0 && Input.RequestedCount >= DrawBefore)` 准确覆盖恰好抽空发 `D06`；`06.06` 补齐非法换装失败保全与独立离槽 `EquipUninstall` 用例。
4. **`M3-R1-04`（贯通 `C01`/`C02`/`StrikesUsedThisTurn` 到真实出牌提交、补齐 `ValidateMoveBatch` 与 7 席/坐骑模拟移出）**：
   - `TrySetPlayIntentWithPayment` 校验底牌/费用去重、区域与目标合法；`TryCommitPlayIntent` 贯通 `C01` 只读预检 → 预算预留 → `C02`（使用即将提交）→ 序号递增与移牌入结算区，并在真实杀提交后递增 `StrikesUsedThisTurn`（预检失败零序号消耗、零 `C02`、零移牌）。
   - `FHKPrecheckService::ValidateMoveBatch` 补齐 `FromLocation/ToLocation.Validate(SeatCount, ...)`、`FromLocation == ToLocation` 自移拒绝与 `TargetInsertIndex` 校验。
   - 顺手清理 P2 备注 2：`HKAtomicCatalog.cpp` 中 M3 `WritePointOwner` 对齐真实符号（`FHKTurnPhaseKernel::*`、`FHKPrecheckService::*`）。
5. **`M3-R1-05`（完整补齐 `M2-D01` 与台账 11 项既有测试原断言，附逐项对账表）**：
   - 新增 `HeroKillM3ReviewHardeningTest.cpp` 专项覆盖 `M3-R1-02` 全部窗口契约；全面扩充 `HeroKillM3MigrationRegressionTest.cpp` 完整覆盖全部 11 项既有测试原断言（含 `S09` 英雄/印槽/版本快照隔离、`S11.Outcome` 同死/单死/双空/满轮/超预算 `BudgetExceeded`、`S14.Zone` 全量原断言、`S28A.Phases` `T04` 摸牌+替摸+换牌+跳整回合、`S28B` 真实提交 1 杀后移除虎符拒绝 + 7 席环距 + 进攻/防御马模拟移出）。

### 2. 11 项台账既有测试 + `M2-D01` 逐项映射表

| # | 原旧测试名（174 基线零改动） | 新内核对应测试名 | 覆盖断言位置 |
| ---: | --- | --- | --- |
| 1 | `HeroKill.S09.Battle.DualSeatIsolationAndDealConservation` | `HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit` | `HeroKillM3MigrationRegressionTest.cpp` L50-L79 |
| 2 | `HeroKill.S10.Turn.PhaseOrderSeatRotationAndSingleDraw` | `HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit` | `HeroKillM3MigrationRegressionTest.cpp` L82-L127 |
| 3 | `HeroKill.S10.Turn.DiscardLimitAndEndCleanup` | `HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit` | `HeroKillM3MigrationRegressionTest.cpp` L102-L133 |
| 4 | `HeroKill.S10.Turn.RejectWrongSeatOrPhase` | `HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit` | `HeroKillM3MigrationRegressionTest.cpp` L85-L99 |
| 5 | `HeroKill.S11.Intent.CancelThenCommit`（`M2-D01`） | `HeroKill.M3.Migration.S11_IntentCancelCommitAndOutcomePriority` | `HeroKillM3MigrationRegressionTest.cpp` L143-L173 |
| 6 | `HeroKill.S11.Outcome.PriorityAndBudget`（`M2-D01`） | `HeroKill.M3.Migration.S11_IntentCancelCommitAndOutcomePriority` | `HeroKillM3MigrationRegressionTest.cpp` L175-L253 |
| 7 | `HeroKill.S14.Zone.DrawDiscardAndTransfer` | `HeroKill.M3.Migration.S14_ZoneSettlementAndS28A_PhasesSuspend` | `HeroKillM3MigrationRegressionTest.cpp` L261-L300 |
| 8 | `HeroKill.S14.Settlement.StolenBaseCardNotDiscarded` | `HeroKill.M3.Migration.S14_ZoneSettlementAndS28A_PhasesSuspend` | `HeroKillM3MigrationRegressionTest.cpp` L302-L316 |
| 9 | `HeroKill.S28A.Phases.SixPhaseSuspendAndResume` | `HeroKill.M3.Migration.S14_ZoneSettlementAndS28A_PhasesSuspend` | `HeroKillM3MigrationRegressionTest.cpp` L319-L392 |
| 10 | `HeroKill.S28B.Payment.UnifiedResponseAndSimulatedPay` | `HeroKill.M3.Migration.S28B_SimulatedPaymentTallyRangeAndForbidSelf` | `HeroKillM3MigrationRegressionTest.cpp` L396-L512 |
| 11 | `HeroKill.S28B.Review.PaymentSimulatedTally` | `HeroKill.M3.Migration.S28B_SimulatedPaymentTallyRangeAndForbidSelf` | `HeroKillM3MigrationRegressionTest.cpp` L446-L469 |

### 3. M3 新增内核文件行数与五项硬门禁实测结果（第 2 轮）

- **单文件行数（全部 `< 800` 行）**：`HKPrecheckService.h`（121）、`HKPrecheckService.cpp`（343）、`HKCardMoveWritePoint.h`（152）、`HKCardMoveWritePoint.cpp`（724）、`HKTurnPhaseKernel.h`（364）、`HKTurnPhaseKernel.cpp`（698）、`HKTurnPhaseFrames.cpp`（662）、`HKTurnPhaseWindows.cpp`（750）。
- **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat`（引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 `14.38.33145`，SDK `10.0.19041.0`），退出码 `0`，**0 错误 0 警告**。
- **全量无头自动化测试门禁**：`Tools\Scripts\RunHeadlessTests.bat`，报告 [`Run_20261223_182244_41982b/index.json`](../../../AutomationReports/Run_20261223_182244_41982b/index.json)，进程退出码 `0`，**`Total=292 Succeeded=292 Failed=0`**，`HeroKill.S19B.Fuzz.RandomActionsInvariant = Success`。
- **静态红线门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 `0`：
  ```text
  [静态红线] ERROR 0 / WARN 0 / INFO 38
  [静态红线通过] 无阻断项。
  ```
- **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出码 `0`；`HeroKillBattle.h` 与 174 项既有旧测试零改动。
