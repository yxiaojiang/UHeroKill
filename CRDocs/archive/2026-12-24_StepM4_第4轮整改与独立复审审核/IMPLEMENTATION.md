# 实施与自测记录（IMPLEMENTATION｜第 4 轮归档完整正文）

## 第 4 轮｜Step M4 整改交接（`HK-CORE-007`｜闭合第 3 轮残余项、固化 4 项新反例与逐名 53 项零折叠映射｜`Review Tier: L2`）

- **日期／分支**：2026-12-24／`codex/architecture-eval`
- **归档与隔离守恒**：已将第 1 轮完整归档至 [`archive/2026-12-24_StepM4_第1轮攻防伤害判定锦囊初审/INDEX.md`](../2026-12-24_StepM4_第1轮攻防伤害判定锦囊初审/INDEX.md) 并更新 [`archive/INDEX.md`](../INDEX.md)（活动区保持第 2～4 轮）；零修改 `HeroKillBattle.h` 与全部 174 项既有旧批准测试；暂不进入 M5；不自行写入 `APPROVED`。

### 一、第 3 轮 4 项独立反例固化与 `M4-R1-01`～`09` 残余项逐项闭合证据

| 问题 ID | 第 4 轮残余整改源码落点 | 固化回归与验证用例 |
| :--- | :--- | :--- |
| `M4-R1-01` | `HKBattleFlowKernel.h`/`.cpp`、`HKBattleFlowTurns.cpp`、`HKDelayedFlow.cpp` 新增 `bInTurnLifecycleRoot` 标志：阶段推进开启独立根后，判定阶段自动调用 `TryBeginDelayedJudgmentPhase` 复用当前阶段 `CurrentRootEventId` 与预算，不再重置诊断或递归调 `Advance()`；`PushFrame` 空栈压帧在阶段根内不再覆盖 `CurrentRootEventId`。 | `HeroKill.M4.ReviewR1.UnifiedSixPhaseTurnAndDelayedAndQuotaReset`、`HeroKill.M4.ReviewR2.FourIndependentProbesAndContracts`（`RoundLimit`） |
| `M4-R1-02` | `HKTrickFlow.cpp` 新增 `DoesTrickCardIdMatchKind` 真实牌种校验（拦截无中生有冒充伤害锦囊、延时牌走普通锦囊入口等）与 `SeenTargets` 目标去重（拦截 `{1,1}` 重复指定），同时落地 `NormalDiscardOrSteal`（釜底抽薪/探囊取物）真实三区盲选执行（`HKBattleFlowWindows.cpp` 支持 `bStealToActor`）。 | `HeroKill.M4.ReviewR3.FourIndependentProbesAndDeepContracts`（固化 **`TrickIdentity`** 与 **`DuplicateTrickTarget`**）、`HeroKill.M4.Migration53.S12ToS19B_CombatEquipDelayedAndTenDemoCards`（釜底/探囊） |
| `M4-R1-03` | `HKDyingDeathFlow.cpp`（自 `HKVitalityFlow.cpp` 拆出，384 行）在 `HandleDyingDecision` 仅提交支付移牌并登记 `bPendingRecoverAfterPay` 续点，不在支付子窗未结时提前回血；待支付子树（如末手药触发 `M07` 空手挂起）结清后，由 `StepDyingFrame` 实时重验再执行 `TryRecoverHp` 并开放 `H15` 子窗，故障时返回 `Faulted`。 | `HeroKill.M4.ReviewR3.FourIndependentProbesAndDeepContracts`（末手药触发 `M07` 空手挂起→恢复→回血 `H15`→脱离濒死严格时序） |
| `M4-R1-04` | `HKJudgmentFlow.cpp` 翻牌前先构造 `J04` 预览并用 `HasAnyExecutableListenerForProjections` 检查匹配监听，预算不足在 `CommitCardMove` 前直接封口，原堆顶牌留置摸牌堆；改判联合预演 `SwapIn` 与 `J06` 总预算槽，并在原子移牌子树结清后经 `bPendingJ06AfterModify` 顺次派发 `J06`。 | `HeroKill.M4.ReviewR3.FourIndependentProbesAndDeepContracts`（固化 **`BudgetJ04`**，验证摸牌堆保持 2、原堆顶仍在堆） |
| `M4-R1-05` | `HKBattleFlowTypes.h` 将 `bChenYuRequiresCard` 默认置为 `true`；`HKStrikeFlow.cpp` 沉鱼改由 **`Sub.ResponderSeat`**（沉鱼发动者本人）按模拟支付后的真实攻击范围检验新目标，且不受原杀 `bIgnoreDistance` 跳过；`HKBattleFlowTurns.cpp` `TryBindMenShenProtection` 校验保护席已具备 `bHasMenShenTakeover` 能力且处于合法阶段/回合席。 | `HeroKill.M4.ReviewR3.FourIndependentProbesAndDeepContracts`（无费用拒、原杀无视距离但沉鱼够不到拒、原杀够不到但沉鱼够得到放行、未授权门神绑定拒） |
| `M4-R1-06` | `HKJudgmentFlow.cpp` 移除 `Step 3` 重复签发 `JudgeTakeCard` 分支，统一由 `Step 4` 先推进 `Frame.Step = 5U` 再签发唯一一次取牌请求，确保无论 `J07` 是否挂起，接受或放弃均仅问一次即结清并产出 `J08`。 | `HeroKill.M4.ReviewR3.FourIndependentProbesAndDeepContracts`（固化 **`JudgmentTakeDecline`**，一次放弃后 `HasOpenRequest=false`、帧深 `0`） |
| `M4-R1-07` | `HKStrikeFlow.cpp` 将 `A02`（指定目标）与 `A07`（命中）改为 `StepStrikeFrame` 显式游标 `bPushWindow=true, bChargeBudget=true` 真实开窗；`HKDyingDeathFlow.cpp` `StepDeathFrame` 拆为 `Step 0/1/2/3`，非终局先完成 `DeathSpecialTransfer` 子树挂起与恢复后再清理剩余三区并检查返回值；`HKVitalityFlow.cpp` `TryPayHp`/`TryRecoverHp` 独立调用时初始化独立根并调用 `Advance()`。 | `HeroKill.S28C09.08`、`HeroKill.M4.ReviewR3.FourIndependentProbesAndDeepContracts`、`HeroKill.M4.Migration53.S22DemoCardsAndS28MultiplayerLifecycle` |
| `M4-R1-08` | 补齐 `CARD_DEMO_DISCARD_ONE`（釜底抽薪）与 `CARD_DEMO_STEAL_ONE`（探囊取物）真实三区盲选执行及 `S20.CountPolicy`（`OnActivate` vs `OnSuccess` 限次与跨回合重置）；下表展开**全部 53 项零折叠逐名映射**与 M5 显式边界声明。 | `HeroKill.M4.Migration53.*`（3 项）+ `HeroKill.S28C08/09/10.*`（36 项）+ `HeroKill.M4.Review*`/`Deferred.*`/`Migration.*`（9 项），共 **48 项 M4 新增用例** |
| `M4-R1-09` | `HeroKillM4MigrationRegressionTest.cpp` 补齐 `M2-D02` R5 紧预算下合法交牌触发超限诊断 vs 含 `U+0000` 预检拒绝保持原请求的正负对照；补齐 `M2-D03` 05.18 两个**不同真实业务帧**（两张独立釜底抽薪各自压入的 `SequentialDiscard` 帧）同种请求配新序号+旧帧令牌拒绝与原请求保留。两项保持 `DEFERRED` 待独立复审核销。 | `HeroKill.M4.Deferred.M2D02_WhitelistBoundaryAndEmbeddedZero`、`HeroKill.M4.Deferred.M2D03_RealBusinessFramesAndTerminalZero` |

### 二、历史交叉承接索引（不计入本轮正式 53 项）

> 正式 53 项逐名有效断言已移至 [`M4_MIGRATION_53.md`](../../M4_MIGRATION_53.md)。本节保留第 4 轮历史交叉承接记录，含 S20/S21 和跨阶段共享项，不作为 53 项计数，避免重复核销。

| # | 原 `fullTestPath` | M4 新内核真实入口与断言落点 | M5 边界说明 |
| ---: | :--- | :--- | :--- |
| 31 | `HeroKill.S12.Rules.TargetAndDistanceBounds` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B`（4席距离/射程越界拒与合法命中） | 无 |
| 32 | `HeroKill.S12.Strike.DefenseNegatesAndPassDamages` | `HeroKillM4MigrationRegressionTest.cpp` `S12ToS22` + `S12ToS19B` | 无 |
| 33 | `HeroKill.S13.Damage.SourceThenTargetAndZeroSkipsAfter` | `HeroKillS28C09DamageDyingTest.cpp` `09.01` + `09.02` + `S20ToS21` | 无 |
| 34 | `HeroKill.S13.Dying.MultiRescueContinuesAndDeathSettlesOnce` | `HeroKillS28C09DamageDyingTest.cpp` `09.05` + `09.06` | 无 |
| 35 | `HeroKill.S13.Vitality.RecoverClampedAndFullRejected` | `HeroKillM4MigrationRegressionTest.cpp` `S12ToS22` + `HeroKillS28C09.11` | 无 |
| 37 | `HeroKill.S14.Trick.NullifySkipsAndDeadTargetSkipped` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` `10.06` + `ReviewR1.StrictTokens...` 群攻 B76 | 无 |
| 39 | `HeroKill.S15.Benchmark.NonTriggerDemoCards` | `HeroKillM4MigrationRegressionTest.cpp` `S12ToS22` + `S12ToS19B` | 无 |
| 40 | `HeroKill.S15.Delayed.SettlesOnceOnJudgmentPhase` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B` + `HeroKillS28C10.04` | 无 |
| 41 | `HeroKill.S15.Equipment.SlotReplaceDoesNotStack` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B`（射程 3→2 不叠加） | 无 |
| 42 | `HeroKill.S15.Judgment.SuccessFailAndNoCard` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` `10.01` + `HeroKillS28C08.08` | 无 |
| 54 | `HeroKill.S19A.Dying.TrickRescueRestoresParentAndDeathOnce` | `HeroKillM4MigrationRegressionTest.cpp` `M2D03` + `HeroKillS28C09.06` | 无 |
| 55 | `HeroKill.S19A.Equipment.RealtimeDerivationAcrossAllMutations` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B` + `HeroKillS28C08.02` | 无 |
| 58 | `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` `10.02` + `10.03` + `10.05` | 无 |
| 59 | `HeroKill.S19A.R2.DelayedPredicatePrecheckAndPhaseFaultSeal` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B` + `ReviewR1.UnifiedSixPhase...` | 无 |
| 60 | `HeroKill.S19A.R2.JudgmentBudgetLifecycleAndDiagnostics` | `HeroKillM4ReviewHardeningTest.cpp` `ReviewR3.FourIndependentProbes`（`BudgetJ04`） | 无 |
| 61 | `HeroKill.S19A.R2.PendingZeroMutationAndFormalRecover` | `HeroKillM4ReviewHardeningTest.cpp` `ReviewR2` + `ReviewR3` + `09.11` | 无 |
| 62 | `HeroKill.S19A.R3.BudgetDiagnosticInputFidelityAndOrder` | `HeroKillM4MigrationRegressionTest.cpp` `M2D02_WhitelistBoundaryAndEmbeddedZero` | 无 |
| 63 | `HeroKill.S19A.R3.RecoverRequiresEnabledHealDefinition` | `HeroKillM4FullMigration53Test.cpp` `S22DemoCards` + `09.05`/`09.11` | 无 |
| 66 | `HeroKill.S19B.Dispatcher.AllTenDemoCardsAndNullify` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B`（含釜底/探囊）+ `S22DemoCards` + `S12ToS22` | 完整 Data 快照主辅印派发 M5 复验 |
| 67 | `HeroKill.S19B.Dispatcher.DataDrivenParamConsumption` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B` + `S20ToS21` | 同上 |
| 68 | `HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases` | `HeroKillS28C09.05`/`07`/`10` + `ReviewR3` 求药空手时序 + `ReviewR1` 暗牌令牌 | 无 |
| 72 | `HeroKill.S20.ActiveSkill.CancelZeroCostAndCommitConsumes` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` | 无 |
| 73 | `HeroKill.S20.CountPolicy.OnActivateVsOnSuccessDiff` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part C（`LimitPerTurn` 发动耗次 vs 成功耗次与重置） | 概率失败分支 M5 复验 |
| 74 | `HeroKill.S20.DeferredTarget.NoPreboundTargetConfirmDeclineFailAndSuccess` | `HeroKillS28C09.12` + `S20ToS21` | 多来源延后选人 M5 复验 |
| 75 | `HeroKill.S20.FormalChain.StrikeDamageTriggersMandatoryOptionalAndUnmatched` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part A | 无 |
| 76 | `HeroKill.S20.LimitReset.TurnResetVsMatchPersistAndNewMatchReset` | `HeroKillM4FullMigration53Test.cpp` `S22DemoCards` + `S20ToS21` Part C | 无 |
| 77 | `HeroKill.S20.MandatoryCost.RejectedBeforeEventAndBattleContinues` | `HeroKillM4ReviewHardeningTest.cpp` `ReviewR1` + `ReviewR2` + `ReviewR3` | 无 |
| 78 | `HeroKill.S20.MandatoryTrigger.AutoExecutesWithoutPromptOnlyOnListenTiming` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part A | 无 |
| 79 | `HeroKill.S20.OptionalProbSkill.DeclineZeroLossAndConfirmFlow` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part A（放弃零损失） | 概率管线四象限 M5 承接 |
| 80 | `HeroKill.S20.PostDamage.BudgetBoundaryDisabledVsEligibleListener` | `HeroKillM4ReviewHardeningTest.cpp` `ReviewR1`（预算1致死）+ `ReviewR2`（`BudgetM06`） | 无 |
| 81 | `HeroKill.S20.PostDamage.OptionalCostPrecheckRejectsAndResubmitsAcrossTargetRules` | `HeroKillS28C09.02` + `09.12` + `ReviewR3` | 无 |
| 82 | `HeroKill.S20.PostDamage.RescuePreservesSourceAndTargetRoles` | `HeroKillS28C09.05` + `09.10`（B79 冻结历史候选与角色保持） | 无 |
| 83 | `HeroKill.S20.PostDamage.SourceTargetAndEffectTargetAreDistinct` | `HeroKillS28C09.12` + `S20ToS21` Part A | 无 |
| 84 | `HeroKill.S20.PostDamage.UnsupportedAndDisabledListenersAreIsolated` | `HeroKillS28C09.02` + `09.04` | 无 |
| 85 | `HeroKill.S20.ResponseBoundary.StrictOpenFieldsGuard` | `HeroKillM4ReviewHardeningTest.cpp` `ReviewR1` + `ReviewR2` + `ReviewR3` | 无 |
| 86 | `HeroKill.S20.UnimplementedEffect.ActiveConvertRejectedZeroLoss` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part B | 无 |
| 87 | `HeroKill.S21.Aura.DisableRemovesAndReenableRestoresOnce` | `HeroKillM4MigrationRegressionTest.cpp` `S28_SevenSeat...` + M2 Registry 封锁恢复 | 主辅印组合光环 M5 复验 |
| 88 | `HeroKill.S21.Budget.MutualRecursionHaltsWithFullDiagnostic` | `HeroKillM4MigrationRegressionTest.cpp` `M2D02` + `ReviewR2` `BudgetM06` + `ReviewR3` `BudgetJ04` | 无 |
| 89 | `HeroKill.S21.Chain.ParentChildResumeAndDedupNoReentry` | `HeroKillM4MigrationRegressionTest.cpp` `M2D03` | 无 |
| 91 | `HeroKill.S21.Chain.RescueResumesDamageAfterNestedChoice` | `HeroKillS28C09.05` + `09.10` + `ReviewR3` 求药空手挂起恢复 | 无 |
| 92 | `HeroKill.S21.Chain.ThreeLevelsResumeInOrder` | `HeroKillM4MigrationRegressionTest.cpp` `M2D03`（5 层真实业务混栈） | 无 |
| 93 | `HeroKill.S21.SameNameConflict.RejectMergeAndIndependent` | `HeroKillS28C10.04` + M2 Registry 既有核销 | 主辅印同名策略 M5 复验 |
| 94 | `HeroKill.S21.VirtualConvert.DrawNullifyAndResolve` | `HeroKillS28C10.06`/`07` + `S20ToS21` Part B | 无 |
| 95 | `HeroKill.S21.VirtualConvert.PassiveAndMixedRejectedBeforeCost` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part B | 无 |
| 96 | `HeroKill.S21.VirtualConvert.ZeroOneMultiBaseAndIllegalRejected` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part B（0/1/2 底牌与未授权拒） | 无 |
| 97 | `HeroKill.S22.CARD_DEMO_DELAY_SKIP.LegalIllegalSettlement` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B` + `HeroKillS28C10.04` | 无 |
| 98 | `HeroKill.S22.CARD_DEMO_DISCARD_ONE.LegalIllegalSettlement` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B`（釜底抽薪真实令牌弃牌） | 无 |
| 99 | `HeroKill.S22.CARD_DEMO_DODGE.LegalIllegalSettlement` | `HeroKillM4MigrationRegressionTest.cpp` `S12ToS22` + `HeroKillS28C08.07` | 无 |
| 100 | `HeroKill.S22.CARD_DEMO_DRAW_TWO.LegalIllegalSettlement` | `HeroKillM4MigrationRegressionTest.cpp` `S12ToS22` + `ReviewR3` `TrickIdentity` | 无 |
| 101 | `HeroKill.S22.CARD_DEMO_EQUIP_MOUNT_MINUS.LegalIllegalSettlement` | `HeroKillS28C08.02` + `HeroKillM4FullMigration53Test.cpp` `S12ToS19B` | 无 |
| 102 | `HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.LegalIllegalSettlement` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B` + `HeroKillS28C08.10` | 无 |
| 103 | `HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.ReplaceAndFollowup` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B` + `HeroKillS28C08.10` | 无 |
| 104 | `HeroKill.S22.CARD_DEMO_JUDGMENT_DRAW.LegalIllegalSettlement` | `HeroKillS28C10.01～03` + `ReviewR3` `JudgmentTakeDecline` | 无 |
| 105 | `HeroKill.S22.CARD_DEMO_PEACH.LegalIllegalSettlement` | `HeroKillM4FullMigration53Test.cpp` `S22DemoCards` + `HeroKillS28C09.05`/`11` | 无 |
| 106 | `HeroKill.S22.CARD_DEMO_STEAL_ONE.LegalIllegalSettlement` | `HeroKillM4FullMigration53Test.cpp` `S12ToS19B`（探囊取物真实令牌偷牌） | 无 |
| 107 | `HeroKill.S22.CARD_DEMO_STRIKE.LegalIllegalSettlement` | `HeroKillM4MigrationRegressionTest.cpp` `S12ToS22` + `HeroKillS28C08.01` | 无 |
| 108 | `HeroKill.S22.Equipment.JudgmentConversionArmorAndHitDiscard` | `HeroKillS28C08.08` + `08.11`（防具判定与命中防伤双弃） | 无 |
| 109 | `HeroKill.S22.HERO_DEMO_STRATEGIST.OnceDrawAndTurnReset` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part C + `S22DemoCards` | 正式英雄配装 M5 复验 |
| 110 | `HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical` | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part B + `HeroKillS28C08.05` | 暴击概率管线 M5 承接 |
| 144～174（历史交叉承接） | `S28.Multiplayer.*` / `S28A.*` / `S28B.*` | 正式 53 项及 M5 边界分别见 [`M4_MIGRATION_53.md`](../../M4_MIGRATION_53.md) 与台账，历史入口不再以聚合行替代逐名断言 | 多来源四象限、观察者脱敏、概率和后续来源仍留 M5 |

### 三、第 4 轮文件行数与五项硬门禁自测证据

- **M4 全部 13 个 `Kernel/`（已拆出 `HKDyingDeathFlow.cpp`）与 6 个 `Tests/` 文件均严格 `< 925` 行**：
  - `HKBattleFlowKernel.h` (528) / `HKBattleFlowTypes.h` (431) / `HKBattleFlowKernel.cpp` (783) / `HKBattleFlowTurns.cpp` (718) / `HKBattleFlowWindows.cpp` (817) / `HKDelayedFlow.cpp` (400) / `HKDyingDeathFlow.cpp` (384) / `HKJudgmentFlow.cpp` (563) / `HKNullifyFlow.cpp` (137) / `HKSpecialInteractionFlow.cpp` (249) / `HKStrikeFlow.cpp` (923) / `HKTrickFlow.cpp` (832) / `HKVitalityFlow.cpp` (595)。
  - `HeroKillM4FullMigration53Test.cpp` (308) / `HeroKillM4MigrationRegressionTest.cpp` (402) / `HeroKillM4ReviewHardeningTest.cpp` (573) / `HeroKillS28C08StrikeDefenseTest.cpp` (549) / `HeroKillS28C09DamageDyingTest.cpp` (528) / `HeroKillS28C10JudgeNullifyTrickTest.cpp` (541)。
- **静态红线检查（`Tools/Scripts/StaticGuard.bat`）**：退出码 `0`
  ```text
  [静态红线] 扫描 280 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。
  [静态红线] ERROR 0 / WARN 0 / INFO 39
  [静态红线通过] 无阻断项。
  ```
- **UE 5.4.3 编译（`Tools/Scripts/BuildEditor.bat`）**：引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 `14.38.33145` / Win10 SDK `10.0.19041.0`，退出码 `0`，**0 错误、0 警告**。
- **全量无头自动化回归（`Tools/Scripts/RunHeadlessTests.bat`）**：
  - 报告：`AutomationReports/Run_20261224_084754_5e64fc/index.json`
  - 结果：**`Tests=343 / Succeeded=343 / Failed=0 / NotRun=0 / Warnings=0`**（M3 基线 295 项缺 0，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`；新增 48 项 M4 用例含第 1～3 轮全部 11 项独立反例全部发现并通过）。
- **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 零报错；`HeroKillBattle.h` 与 174 项旧批准测试零修改，无构建脏产物入库。

### 四、未验证与跨阶段承接边界

- 本轮全部为纯内存无头规则验证，不宣称 UI/实机或 Shipping 打包验收；`M2-D02`/`M2-D03` 保持 `DEFERRED` 待独立复审核准核销；`M2-D04`（多来源/主辅印四象限/概率/观察者脱敏混合）与 `M2-D05`（Shipping 剔除）分别按原计划延至 M5/M6 与 Step 39。
