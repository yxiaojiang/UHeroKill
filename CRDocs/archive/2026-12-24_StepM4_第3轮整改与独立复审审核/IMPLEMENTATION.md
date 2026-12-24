# 实施与自测记录（IMPLEMENTATION｜第 3 轮归档完整正文）

## 第 3 轮｜Step M4 整改交接（`HK-CORE-007`｜闭合 `M4-R1-01`～`09`、固化 4 项独立反例与 53 项逐名迁移映射｜`Review Tier: L2`）

- **日期／分支**：2026-12-23／`codex/architecture-eval`
- **隔离边界守恒**：零修改 `HeroKillBattle.h` 与全部 174 项既有旧批准测试；不修改 `REVIEW.md`；当前活动区为第 1～3 轮，无需归档；暂不进入 M5；不自行写入 `APPROVED`。

### 一、第 2 轮 4 项独立反例固化与 `M4-R1-01`～`09` 逐项整改证据

| 问题 ID | 第 3 轮新增整改落点（源码与契约） | 固化回归与验证用例 |
| :--- | :--- | :--- |
| `M4-R1-01` | `HKEventFrame.h` 扩展 `EHKBattleOutcome`（`TieDeath`/`DrawExhausted`/`DrawRoundLimit`）；`HKBattleFlowTurns.cpp` 补齐 M3 完整同局显式续点状态机（`PumpTurnLifecycle`），发布 `T01～T14/D01/D03/D04/G05～G08/S05/S09`，接入 `D01` 替摸互斥、`D03` 摸数修正、`D04` 写前窗、`TryAddTurnStatus` 回合/锚点到期清理、每次阶段推进与弃牌均经 `BeginFreshRootScope` 初始化独立根预算、死亡立即经 `CleanupDeadSeatFromRound` 剔除非归属席防轮计数迟滞、轮末按 `DrawExhausted` 与 `CompletedRounds >= MaxRounds` 触发 `DrawRoundLimit` 终局。 | `HeroKill.M4.ReviewR2.FourIndependentProbesAndContracts`（固化 **`RoundLimit`** 与 `D03` 修正）、`HeroKill.M4.Migration53.S22DemoCardsAndS28MultiplayerLifecycle`（状态到期与非归属席死亡轮计数）、`HeroKill.M4.ReviewR1.UnifiedSixPhaseTurnAndDelayedAndQuotaReset` |
| `M4-R1-02` | `HKTrickFlow.cpp` 补齐零底牌必须校验 `AuthorizedZeroBackingSources`、多底牌必须校验 `AuthorizedConvertSources`、单底牌非锦囊基本牌拒绝未授权冒充、空 `EffectiveCardId` 与非法/已阵亡原目标写前拒绝（不再静默过滤）；`HKStrikeFlow.cpp` 将 `EffectiveCardId` 判空、多底牌转化校验与逻辑牌批次预演全部前移至 `PushFrame` 与 `++StrikesUsedThisTurn` 之前，失败零帧零额度零副作用返回。 | `HeroKill.M4.ReviewR2.FourIndependentProbesAndContracts`（固化 **`FreeTrick`** 与 **`InvalidLogicalMetadata`**）、`HeroKill.M4.Migration53.S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert`（0/1/多底牌正负对照）、`HeroKill.M4.ReviewR1.ThreeIndependentProbesAndPrecheckGates` |
| `M4-R1-03` | `HKBattleFlowKernel.cpp` `SubmitDecision` 新增统一载荷互斥门禁（拒防具虚闪与实体牌/令牌同时声明、拒令牌序列与裸实例序列同时声明、拒鸩杀与转化同时声明）；`HKVitalityFlow.cpp` 补齐吕雉鸩杀必须校验原生药牌（拒普通手牌与转化）、普通求药实体牌校验原生药或授权转化、零底牌求药仅允许谪仙或授权零底牌来源；`HKStrikeFlow.cpp` 闪避支持授权转化闪、追杀子入口失败原子回退原 `OpenRequest` 与父游标；预算故障时仍完整追加触发决策到 `Diagnostic.InputSequence`。 | `HeroKill.M4.ReviewR2.FourIndependentProbesAndContracts`（防具+实体双重声明拒绝与原序号保留）、`HeroKill.S28C09.05`/`06`/`07`/`10`、`HeroKill.M4.ReviewR1.ThreeIndependentProbesAndPrecheckGates` |
| `M4-R1-04` | `HKBattleFlowWindows.cpp` 移除硬编码时刻枚举，新增 `CollectFilteredCandidatesForFact`、`PreviewCardMoveNeedsWindow`、`PreviewDrawNeedsWindow`：在真实修改 `Zones`/`Registry`/`Rng` 前先对局部副本完整预演 `CommitMoveBatch`/`CommitDraw` 并按实时过滤规则匹配可执行候选，精确预留所需预算槽，杜绝漏列 `M06/M12/M15/M17/M18/M19/C06/C07/C09/T14/D06～D08` 或无匹配候选误拒；`HKStrikeFlow.cpp` 与 `HKTrickFlow.cpp` 均在 `PushFrame` 与扣杀额度前联合预留“根帧 + 移牌窗”总预算；`HKJudgmentFlow.cpp` 改判合并新牌入结算区与旧牌入弃牌堆为单批原子 `CommitCardMove`。 | `HeroKill.M4.ReviewR2.FourIndependentProbesAndContracts`（固化 **`BudgetM06`**，验证底牌留手、杀额度为 0、故障封口）、`HeroKill.M4.ReviewR1.StrictTokensPreReserveBudgetGroupB76AndMenShenChenYu`（预算 1 致死零扣血） |
| `M4-R1-05` | `HKStrikeFlow.cpp` 移除未绑定盟友任选接管分支，仅允许依法绑定的 `MenShenProtectedSeat` 强制接管，新增 `TryBindMenShenProtection` 与指定者死亡/回合到点自动解绑（`ClearMenShenBindingsForSeat`）；沉鱼补齐 `bChenYuRequiresCard` 手牌/装备支付、模拟支付后攻击范围重验及多目标禁止转入已锁其他目标；B289 要求具备 `bHasB289SingleTargetExempt` 能力授权且限单目标；`HKVitalityFlow.cpp` B87 补齐可选费用支付与转移后最终受伤方防御重验（`bHasFinalDamagePrevent`）。 | `HeroKill.M4.ReviewR2.FourIndependentProbesAndContracts`（未授权 B289 拒绝、最终目标防御重验）、`HeroKill.M4.Migration53.S22DemoCardsAndS28MultiplayerLifecycle`（门神死亡解绑）、`HeroKill.S28C08.04`、`HeroKill.S28C09.03`/`09` |
| `M4-R1-06` | `HKJudgmentFlow.cpp` 天香默认 `bBeforeJudgeCancelRequiresCard=true`，支持支付本人手牌或装备牌并走 `CommitCardMove(..., true)` 派发完整失装备/空手子树；`J03/J04/J06/J07/J08` 全部改为 `bPushWindow=true, bChargeBudget=true` 真实开窗，`J07` 补齐最终牌实体号、有效花色、点数、牌名与结果；改判合并新旧牌为单批原子移动并在子树结束前阻塞后席；各步压入子窗后均严格返回 `PushedChild`。 | `HeroKill.S28C10.01`/`02`/`03`、`HeroKill.S28C08.08`、`HeroKill.M4.Deferred.M2D03_RealBusinessFramesAndTerminalZero` |
| `M4-R1-07` | `HKStrikeFlow.cpp` 与 `HKTrickFlow.cpp` 对授权零底牌同样经 `CommitCardMove`（`bIsZeroBacking=true`）产出 `C03`，并发布真实 `A02`/`A07` 事实；`HKVitalityFlow.cpp` `TryPayHp`（`H12`）与 `TryRecoverHp`（`H15`）均接入写前预算预留与受检开窗派发，普通求药/鸩杀/非终局死亡专属交接与清区均走 `bPushWindow=true`；`StepDamageFrame` 在扣血进入濒死前即冻结 `FrozenPostDamageCandidatesByProj`，濒死后交 `StepWindowFrame` 按 B79 双点实时重验派发。 | `HeroKill.M4.Migration53.S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert`（零底牌 `C03`）、`HeroKill.M4.Migration53.S22DemoCardsAndS28MultiplayerLifecycle`（`H12/H15`）、`HeroKill.S28C09.01`/`02`/`08`/`10`/`12` |
| `M4-R1-08` | 升级 `09.02` 补齐真实复仇判定 + 二选一（子案 B 整批弃 2 手触发空手且零伤零流失，子案 A/C 独立伤与真实反击）；新增 `HeroKillM4FullMigration53Test.cpp`（3 项专项迁移回归）与全套 47 项 M4 用例形成 53 项旧批准 M4 条目逐名映射（见下表）。 | `HeroKill.S28C08.*`（12）、`HeroKill.S28C09.*`（12）、`HeroKill.S28C10.*`（12）、`HeroKill.M4.*`（11），共 **47 项 M4 新增用例** |
| `M4-R1-09` | 升级 `M2-D02`：R4 在 `{RespCard,CARD_OTHER}` 逗号/引号单项名单下实际提交真实 `CARD_DEMO_DODGE`/`CARD_DEMO_NULLIFY` 断言拒绝且原序号保留，再与双项对照三路诊断；R5 明确断言 `SubmitDecision` 返回值、手牌精确消耗差值 1 vs 0、原 `RequestSeq` 保持与故障 `InputSequence` 完整；升级 `M2-D03`：真实进入防具判定（`借刀 -> 内杀 -> 防具判定 -> 改判 -> 伤害 -> 濒死 -> 终局清零`）并新增同种请求（`SequentialDiscardSelect`）新序号配旧不透明令牌拒绝复验。两项保持 `DEFERRED` 待独立复审核销。 | `HeroKill.M4.Deferred.M2D02_WhitelistBoundaryAndEmbeddedZero`、`HeroKill.M4.Deferred.M2D03_RealBusinessFramesAndTerminalZero` |

### 二、M4 53 项旧批准测试逐名迁移映射表（对照 `TEST_MIGRATION_REGISTER.md`）

> 说明：原 174 项旧批准测试全部零改动保留并全绿；下表列出台账中归属 M4 首次核销的 **53 项** → 新内核 `FHKBattleFlowKernel` 真实入口与断言落点（涉主辅印四象限/完整观察者脱敏混合子断言仍按台账保留 M5 复验边界）。

| # | 原 `fullTestPath` | M4 新内核真实入口与断言落点 |
| ---: | :--- | :--- |
| 31 | `HeroKill.S12.Rules.TargetAndDistanceBounds` | `HeroKillM4FullMigration53Test.cpp` → `S12ToS19B_CombatEquipDelayedAndTenDemoCards`（4席射程/装备距离边界） |
| 32 | `HeroKill.S12.Strike.DefenseNegatesAndPassDamages` | `HeroKillM4MigrationRegressionTest.cpp` → `S12ToS22_CoreStrikeDamageJudgeTrick` + `S12ToS19B_CombatEquipDelayedAndTenDemoCards` |
| 33 | `HeroKill.S13.Damage.SourceThenTargetAndZeroSkipsAfter` | `HeroKillS28C09DamageDyingTest.cpp` → `09.01` + `09.02` + `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert` |
| 34 | `HeroKill.S13.Dying.MultiRescueContinuesAndDeathSettlesOnce` | `HeroKillS28C09DamageDyingTest.cpp` → `09.05` + `09.06`（-2 连续回 1、B81 二轮与仅死亡确认一次） |
| 35 | `HeroKill.S13.Vitality.RecoverClampedAndFullRejected` | `HeroKillM4MigrationRegressionTest.cpp` → `S12ToS22_CoreStrikeDamageJudgeTrick` + `HeroKillS28C09.11` |
| 37 | `HeroKill.S14.Trick.NullifySkipsAndDeadTargetSkipped` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` → `10.06` + `HeroKillM4ReviewHardeningTest.cpp` 群攻 B76 |
| 39 | `HeroKill.S15.Benchmark.NonTriggerDemoCards` | `HeroKillM4MigrationRegressionTest.cpp` → `S12ToS22_CoreStrikeDamageJudgeTrick` + `S12ToS19B` |
| 40 | `HeroKill.S15.Delayed.SettlesOnceOnJudgmentPhase` | `HeroKillM4FullMigration53Test.cpp` → `S12ToS19B_CombatEquipDelayedAndTenDemoCards` + `HeroKillS28C10.04` |
| 41 | `HeroKill.S15.Equipment.SlotReplaceDoesNotStack` | `HeroKillM4FullMigration53Test.cpp` → `S12ToS19B_CombatEquipDelayedAndTenDemoCards`（武器同槽替换射程 3→2 不叠加） |
| 42 | `HeroKill.S15.Judgment.SuccessFailAndNoCard` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` → `10.01`（含 B112 双空）+ `HeroKillS28C08.08` |
| 54 | `HeroKill.S19A.Dying.TrickRescueRestoresParentAndDeathOnce` | `HeroKillM4MigrationRegressionTest.cpp` → `M2D03_RealBusinessFramesAndTerminalZero` + `HeroKillS28C09.06` |
| 55 | `HeroKill.S19A.Equipment.RealtimeDerivationAcrossAllMutations` | `HeroKillM4FullMigration53Test.cpp` → `S12ToS19B_CombatEquipDelayedAndTenDemoCards` + `HeroKillS28C08.02` |
| 58 | `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` → `10.02` + `10.03` + `10.05` |
| 59 | `HeroKill.S19A.R2.DelayedPredicatePrecheckAndPhaseFaultSeal` | `HeroKillM4FullMigration53Test.cpp` → `S12ToS19B` + `HeroKillM4ReviewHardeningTest.cpp` `UnifiedSixPhaseTurnAndDelayedAndQuotaReset` |
| 60 | `HeroKill.S19A.R2.JudgmentBudgetLifecycleAndDiagnostics` | `HeroKillM4ReviewHardeningTest.cpp` → `FourIndependentProbesAndContracts` + `HeroKillS28C10.01～03` |
| 61 | `HeroKill.S19A.R2.PendingZeroMutationAndFormalRecover` | `HeroKillM4ReviewHardeningTest.cpp` → `FourIndependentProbesAndContracts` + `HeroKillS28C09.11` |
| 62 | `HeroKill.S19A.R3.BudgetDiagnosticInputFidelityAndOrder` | `HeroKillM4MigrationRegressionTest.cpp` → `M2D02_WhitelistBoundaryAndEmbeddedZero`（三路诊断与触发决策保真） |
| 63 | `HeroKill.S19A.R3.RecoverRequiresEnabledHealDefinition` | `HeroKillM4FullMigration53Test.cpp` → `S22DemoCardsAndS28MultiplayerLifecycle` + `HeroKillS28C09.05`/`11` |
| 66 | `HeroKill.S19B.Dispatcher.AllTenDemoCardsAndNullify` | `HeroKillM4MigrationRegressionTest.cpp` → `S12ToS22` + `HeroKillM4FullMigration53Test.cpp` `S12ToS19B` + `S22DemoCards` |
| 67 | `HeroKill.S19B.Dispatcher.DataDrivenParamConsumption` | `HeroKillM4FullMigration53Test.cpp` → `S12ToS19B_CombatEquipDelayedAndTenDemoCards` + `S20ToS21` |
| 68 | `HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases` | `HeroKillS28C09DamageDyingTest.cpp` → `09.05`/`07`/`10` + `HeroKillM4ReviewHardeningTest.cpp` `StrictTokens...` |
| 72 | `HeroKill.S20.ActiveSkill.CancelZeroCostAndCommitConsumes` | `HeroKillM4FullMigration53Test.cpp` → `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert`（放弃零损失 vs 确认生效） |
| 73 | `HeroKill.S20.CountPolicy.OnActivateVsOnSuccessDiff` | `HeroKillS28C08StrikeDefenseTest.cpp` → `08.08` + `HeroKillM4FullMigration53Test.cpp` `S20ToS21` |
| 74 | `HeroKill.S20.DeferredTarget.NoPreboundTargetConfirmDeclineFailAndSuccess` | `HeroKillS28C09DamageDyingTest.cpp` → `09.12` + `HeroKillM4FullMigration53Test.cpp` `S20ToS21` |
| 75 | `HeroKill.S20.FormalChain.StrikeDamageTriggersMandatoryOptionalAndUnmatched` | `HeroKillM4FullMigration53Test.cpp` → `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert` |
| 76 | `HeroKill.S20.LimitReset.TurnResetVsMatchPersistAndNewMatchReset` | `HeroKillM4FullMigration53Test.cpp` → `S22DemoCardsAndS28MultiplayerLifecycle`（回合末清理 vs 持久保留） |
| 77 | `HeroKill.S20.MandatoryCost.RejectedBeforeEventAndBattleContinues` | `HeroKillM4ReviewHardeningTest.cpp` → `ThreeIndependentProbesAndPrecheckGates` + `FourIndependentProbesAndContracts` |
| 78 | `HeroKill.S20.MandatoryTrigger.AutoExecutesWithoutPromptOnlyOnListenTiming` | `HeroKillM4FullMigration53Test.cpp` → `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert` |
| 79 | `HeroKill.S20.OptionalProbSkill.DeclineZeroLossAndConfirmFlow` | `HeroKillM4FullMigration53Test.cpp` → `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert`（概率管线四象限留 M5） |
| 80 | `HeroKill.S20.PostDamage.BudgetBoundaryDisabledVsEligibleListener` | `HeroKillM4ReviewHardeningTest.cpp` → `StrictTokensPreReserveBudgetGroupB76AndMenShenChenYu` + `BudgetM06` |
| 81 | `HeroKill.S20.PostDamage.OptionalCostPrecheckRejectsAndResubmitsAcrossTargetRules` | `HeroKillS28C09DamageDyingTest.cpp` → `09.02` + `09.12` |
| 82 | `HeroKill.S20.PostDamage.RescuePreservesSourceAndTargetRoles` | `HeroKillS28C09DamageDyingTest.cpp` → `09.05` + `09.10`（B79 濒死前冻结历史资格 + 救后保留源/受击角色） |
| 83 | `HeroKill.S20.PostDamage.SourceTargetAndEffectTargetAreDistinct` | `HeroKillS28C09DamageDyingTest.cpp` → `09.12` + `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert` |
| 84 | `HeroKill.S20.PostDamage.UnsupportedAndDisabledListenersAreIsolated` | `HeroKillS28C09DamageDyingTest.cpp` → `09.02` + `09.04`（无源/自伤/非杀决斗隔离） |
| 85 | `HeroKill.S20.ResponseBoundary.StrictOpenFieldsGuard` | `HeroKillM4ReviewHardeningTest.cpp` → `FourIndependentProbesAndContracts` + `ThreeIndependentProbesAndPrecheckGates` |
| 86 | `HeroKill.S20.UnimplementedEffect.ActiveConvertRejectedZeroLoss` | `HeroKillM4FullMigration53Test.cpp` → `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert` |
| 87 | `HeroKill.S21.Aura.DisableRemovesAndReenableRestoresOnce` | `HeroKillM4MigrationRegressionTest.cpp` → `S28_SevenSeatRingDistanceB81AndEffectiveSuit`（主辅印组合光环留 M5） |
| 88 | `HeroKill.S21.Budget.MutualRecursionHaltsWithFullDiagnostic` | `HeroKillM4MigrationRegressionTest.cpp` → `M2D02_WhitelistBoundaryAndEmbeddedZero` + `BudgetM06` |
| 89 | `HeroKill.S21.Chain.ParentChildResumeAndDedupNoReentry` | `HeroKillM4MigrationRegressionTest.cpp` → `M2D03_RealBusinessFramesAndTerminalZero` |
| 91 | `HeroKill.S21.Chain.RescueResumesDamageAfterNestedChoice` | `HeroKillS28C09DamageDyingTest.cpp` → `09.05` + `09.10` |
| 92 | `HeroKill.S21.Chain.ThreeLevelsResumeInOrder` | `HeroKillM4MigrationRegressionTest.cpp` → `M2D03_RealBusinessFramesAndTerminalZero`（5 层真实混栈恢复） |
| 93 | `HeroKill.S21.SameNameConflict.RejectMergeAndIndependent` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` → `10.04`（同名延时禁重）+ M2 Registry 既有核销（主辅印留 M5） |
| 94 | `HeroKill.S21.VirtualConvert.DrawNullifyAndResolve` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` → `10.06`/`07` + `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert` |
| 95 | `HeroKill.S21.VirtualConvert.PassiveAndMixedRejectedBeforeCost` | `HeroKillM4FullMigration53Test.cpp` → `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert` |
| 96 | `HeroKill.S21.VirtualConvert.ZeroOneMultiBaseAndIllegalRejected` | `HeroKillM4FullMigration53Test.cpp` → `S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert`（0/1/2 底牌与未授权拒绝） |
| 97～110 | `HeroKill.S22.CARD_DEMO_*`（10 示范牌 + 装备 + 2 示范武将，共 14 项） | `HeroKillM4FullMigration53Test.cpp` → `S12ToS19B` + `S22DemoCardsAndS28MultiplayerLifecycle` + `HeroKillS28C08.01～11` + `HeroKillS28C09.05/11` + `HeroKillS28C10.01/04/06/10` |
| 144～174 | `HeroKill.S28.*` / `S28A.*` / `S28B.*`（M4 归属 25 项多人攻防/生命/判定/无懈/响应/交互） | `HeroKillS28C08.01～12`、`HeroKillS28C09.01～12`、`HeroKillS28C10.01～12`、`HeroKillM4MigrationRegressionTest.cpp` `S28_SevenSeat...`、`HeroKillM4FullMigration53Test.cpp` `S22DemoCardsAndS28MultiplayerLifecycle`（涉观察者脱敏与多来源四象限子断言按台账留 M5） |

### 三、第 3 轮文件行数与五项硬门禁自测证据

- **M4 全部 12 个 `Kernel/` 与 6 个 `Tests/` 文件均严格 `< 910` 行（远低于 1000 预警 / 1500 硬上限）**：
  - `HKBattleFlowKernel.h` (517) / `HKBattleFlowTypes.h` (431) / `HKBattleFlowKernel.cpp` (777) / `HKBattleFlowTurns.cpp` (707) / `HKBattleFlowWindows.cpp` (817) / `HKDelayedFlow.cpp` (399) / `HKJudgmentFlow.cpp` (482) / `HKNullifyFlow.cpp` (137) / `HKSpecialInteractionFlow.cpp` (249) / `HKStrikeFlow.cpp` (905) / `HKTrickFlow.cpp` (752) / `HKVitalityFlow.cpp` (907)。
  - `HeroKillM4FullMigration53Test.cpp` (264) / `HeroKillM4MigrationRegressionTest.cpp` (364) / `HeroKillM4ReviewHardeningTest.cpp` (436) / `HeroKillS28C08StrikeDefenseTest.cpp` (547) / `HeroKillS28C09DamageDyingTest.cpp` (528) / `HeroKillS28C10JudgeNullifyTrickTest.cpp` (541)。
- **静态红线检查（`Tools/Scripts/StaticGuard.bat`）**：退出码 `0`
  ```text
  [静态红线] 扫描 279 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。
  [静态红线] ERROR 0 / WARN 0 / INFO 40
  [静态红线通过] 无阻断项。
  ```
- **UE 5.4.3 编译（`Tools/Scripts/BuildEditor.bat`）**：引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 `14.38.33145` / Win10 SDK `10.0.19041.0`，退出码 `0`，**0 错误、0 警告**。
- **全量无头自动化回归（`Tools/Scripts/RunHeadlessTests.bat`）**：
  - 报告：`AutomationReports/Run_20261223_204938_9f6c1d/index.json`
  - 结果：**`Tests=342 / Succeeded=342 / Failed=0 / NotRun=0 / Warnings=0`**（M3 基线 295 项缺 0，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`；新增 47 项 M4 用例含第 1 轮 3 项与第 2 轮 4 项独立反例全部发现并通过）。
- **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 零报错；仅新增/更新 M4 隔离内核与测试文件及 `CRDocs`，`HeroKillBattle.h` 与 174 项旧批准测试零修改，无构建脏产物入库。

### 四、未验证与跨阶段承接边界

- 本轮全部为纯内存无头规则验证，不宣称 UI/实机或 Shipping 打包验收；`M2-D02`/`M2-D03` 保持 `DEFERRED` 待独立复审核准核销；`M2-D04`（多来源/主辅印四象限/概率/观察者脱敏混合）与 `M2-D05`（Shipping 剔除）分别按原计划延至 M5/M6 与 Step 39。
