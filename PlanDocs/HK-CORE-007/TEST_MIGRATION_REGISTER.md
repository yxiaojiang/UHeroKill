# HK-CORE-007 批准基线 174 项既有测试逐名迁移台账

- **基线来源**　批准业务基线 `e9f2c18`（`b5e5d38` 同树），逐名提取自独立全量报告 `Run_20261223_115125_e11301/index.json`（排除 3 项已定于 M0 移出的 `HeroKill.ArchitectureEval.*` 原型用例），共计 **174 项**。
- **核销纪律（落实 `007-R3-01`）**　每个里程碑须立即迁入前提已具备的原断言；跨阶段真实业务测试仅在「首次完整核销阶段」标为完整核销（此前可拆出所属部分临时对照，严禁用受控事实充抵正式攻防/无懈/判定/生命/多来源断言）。原测试名与全部有效断言零削减，M6 切流删旧后 174 项全部在新内核入口持续回归。

| # | 原 `fullTestPath` | 类别 | 首次完整核销阶段 | 继承约束与规则例外 |
| ---: | --- | --- | --- | --- |
| 1 | `HeroKill.S01.CoreLoads` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 2 | `HeroKill.S02.DemoGameDataSchemaAndRefs` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 3 | `HeroKill.S02.ManifestAndPackagingConfig` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 4 | `HeroKill.S03.CardAndDeckStaticDefinitions` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 5 | `HeroKill.S03.RankBoundsAndNoRankIsolation` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 6 | `HeroKill.S03.SuitColorAndMatching` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 7 | `HeroKill.S04.AtomicValidationNegativesAndSnapshotProtection` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 8 | `HeroKill.S04.LoadDefaultDemoBatchAndDistribution` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 9 | `HeroKill.S04.PathTraversalProtection` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 10 | `HeroKill.S05.BattleRng.ThreeStreamIsolation` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 11 | `HeroKill.S05.Pcg32.GoldenVectorAndReset` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 12 | `HeroKill.S05.RejectionSampling.BoundsAndConsumption` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 13 | `HeroKill.S06.EntityInstantiation.UniqueIdsAndSeatIsolation` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 14 | `HeroKill.S06.SingleMoveEntry.AtomicBatchRejection` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 15 | `HeroKill.S06.VirtualCard.ZeroOneMultiBackingDerivation` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 16 | `HeroKill.S07.Discard.RepeatDiscardRejected` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 17 | `HeroKill.S07.Draw.TopThreeOrderAndRemainder` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 18 | `HeroKill.S07.FixedOrder.OpeningDealHandsAndRemainder` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 19 | `HeroKill.S07.Shuffle.SameSeedOrderReproducible` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 20 | `HeroKill.S08.Conservation.HundredThousandZeroUObject` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 21 | `HeroKill.S08.Recycle.CrossEndOrderAndFiveZoneIsolation` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 22 | `HeroKill.S08.Recycle.DisabledAndExhaustedCodes` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 23 | `HeroKill.S09.Battle.DualSeatIsolationAndDealConservation` | 战斗回合/移牌/预检 | M3 | 六阶段、唯一移牌写点、结算区归属与只读支付预检完整核销 |
| 24 | `HeroKill.S09.HeroJson.LoadAndRejectIllegalFields` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 25 | `HeroKill.S10.Turn.DiscardLimitAndEndCleanup` | 战斗回合/移牌/预检 | M3 | 六阶段、唯一移牌写点、结算区归属与只读支付预检完整核销 |
| 26 | `HeroKill.S10.Turn.PhaseOrderSeatRotationAndSingleDraw` | 战斗回合/移牌/预检 | M3 | 六阶段、唯一移牌写点、结算区归属与只读支付预检完整核销 |
| 27 | `HeroKill.S10.Turn.RejectWrongSeatOrPhase` | 战斗回合/移牌/预检 | M3 | 六阶段、唯一移牌写点、结算区归属与只读支付预检完整核销 |
| 28 | `HeroKill.S11.Event.RequestGuardAndSingleParentRestore` | 战斗调度/帧/预算 | M2 | 新内核入口首次完整核销（帧/请求/预算/实时双点重验） |
| 29 | `HeroKill.S11.Intent.CancelThenCommit` | 战斗调度/帧/预算 | M2 | 新内核入口首次完整核销（帧/请求/预算/实时双点重验） |
| 30 | `HeroKill.S11.Outcome.PriorityAndBudget` | 战斗调度/帧/预算 | M2 | 新内核入口首次完整核销（帧/请求/预算/实时双点重验） |
| 31 | `HeroKill.S12.Rules.TargetAndDistanceBounds` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 32 | `HeroKill.S12.Strike.DefenseNegatesAndPassDamages` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 33 | `HeroKill.S13.Damage.SourceThenTargetAndZeroSkipsAfter` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 34 | `HeroKill.S13.Dying.MultiRescueContinuesAndDeathSettlesOnce` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 35 | `HeroKill.S13.Vitality.RecoverClampedAndFullRejected` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 36 | `HeroKill.S14.Settlement.StolenBaseCardNotDiscarded` | 战斗回合/移牌/预检 | M3 | 六阶段、唯一移牌写点、结算区归属与只读支付预检完整核销 |
| 37 | `HeroKill.S14.Trick.NullifySkipsAndDeadTargetSkipped` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 38 | `HeroKill.S14.Zone.DrawDiscardAndTransfer` | 战斗回合/移牌/预检 | M3 | 六阶段、唯一移牌写点、结算区归属与只读支付预检完整核销 |
| 39 | `HeroKill.S15.Benchmark.NonTriggerDemoCards` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 40 | `HeroKill.S15.Delayed.SettlesOnceOnJudgmentPhase` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 41 | `HeroKill.S15.Equipment.SlotReplaceDoesNotStack` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 42 | `HeroKill.S15.Judgment.SuccessFailAndNoCard` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 43 | `HeroKill.S16.Config.RejectOutOfRangeAndKeepLegacy` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 44 | `HeroKill.S16.Force.DoesNotTouchNaturalStreamOrStats` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 45 | `HeroKill.S16.Roll.BoundsZeroConsumeAndExhaustiveCompare` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 46 | `HeroKill.S17.Independent.FourOutcomePairs` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 47 | `HeroKill.S17.Pipeline.CanonicalCasesAndTieBreak` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 48 | `HeroKill.S18.Batch.HundredThousandWithinFiveSigma` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 49 | `HeroKill.S18.Funnel.FivePathsDoNotMixDenominators` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 50 | `HeroKill.S19.Json.RejectIllegalAndKeepSnapshot` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 51 | `HeroKill.S19.Queue.SkipBrokenSuccessorWithZeroCost` | 跨层注册表 | M2 | 迁入新 HKSourceRegistry；排序按已采纳 B68 留证对齐 |
| 52 | `HeroKill.S19.Registry.UniqueSourceAndStableOrder` | 跨层注册表 | M2 | 迁入新 HKSourceRegistry；排序按已采纳 B68 留证对齐 |
| 53 | `HeroKill.S19A.Budget.CrossSuspendShallowLoopAndReset` | 战斗调度/帧/预算 | M2 | 新内核入口首次完整核销（帧/请求/预算/实时双点重验） |
| 54 | `HeroKill.S19A.Dying.TrickRescueRestoresParentAndDeathOnce` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 55 | `HeroKill.S19A.Equipment.RealtimeDerivationAcrossAllMutations` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 56 | `HeroKill.S19A.Fault.PartialCommitSealsAndPrecheckRetries` | 战斗调度/帧/预算 | M2 | 新内核入口首次完整核销（帧/请求/预算/实时双点重验） |
| 57 | `HeroKill.S19A.Gate.StartClosureAndReentryGuards` | 战斗调度/帧/预算 | M2 | 新内核入口首次完整核销（帧/请求/预算/实时双点重验） |
| 58 | `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 59 | `HeroKill.S19A.R2.DelayedPredicatePrecheckAndPhaseFaultSeal` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 60 | `HeroKill.S19A.R2.JudgmentBudgetLifecycleAndDiagnostics` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 61 | `HeroKill.S19A.R2.PendingZeroMutationAndFormalRecover` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 62 | `HeroKill.S19A.R3.BudgetDiagnosticInputFidelityAndOrder` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 63 | `HeroKill.S19A.R3.RecoverRequiresEnabledHealDefinition` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 64 | `HeroKill.S19A.R4.WhitelistBoundaryDiagnostics` | 战斗调度/帧/预算 | M2 | 新内核入口首次完整核销（帧/请求/预算/实时双点重验） |
| 65 | `HeroKill.S19A.R5.WhitelistEmbeddedZeroDiagnostics` | 战斗调度/帧/预算 | M2 | 新内核入口首次完整核销（帧/请求/预算/实时双点重验） |
| 66 | `HeroKill.S19B.Dispatcher.AllTenDemoCardsAndNullify` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 67 | `HeroKill.S19B.Dispatcher.DataDrivenParamConsumption` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 68 | `HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 69 | `HeroKill.S19B.Fuzz.RandomActionsInvariant` | 全链路模糊回归 | M6（M0～M5 旧基线必绿） | M6 切流起直跑新内核，全程必发现且通过 |
| 70 | `HeroKill.S19B.Skill.StronglyTypedJsonAndRealtimeTwoPointRecheck` | 战斗调度/帧/预算 | M2 | 新内核入口首次完整核销（帧/请求/预算/实时双点重验） |
| 71 | `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` | 纯底座/数据/工具 | M0～M6 原样保留 | 保留原四项 Host 断言（200/200/403/403），M0 复验通过 |
| 72 | `HeroKill.S20.ActiveSkill.CancelZeroCostAndCommitConsumes` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 73 | `HeroKill.S20.CountPolicy.OnActivateVsOnSuccessDiff` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 74 | `HeroKill.S20.DeferredTarget.NoPreboundTargetConfirmDeclineFailAndSuccess` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 75 | `HeroKill.S20.FormalChain.StrikeDamageTriggersMandatoryOptionalAndUnmatched` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 76 | `HeroKill.S20.LimitReset.TurnResetVsMatchPersistAndNewMatchReset` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 77 | `HeroKill.S20.MandatoryCost.RejectedBeforeEventAndBattleContinues` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 78 | `HeroKill.S20.MandatoryTrigger.AutoExecutesWithoutPromptOnlyOnListenTiming` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 79 | `HeroKill.S20.OptionalProbSkill.DeclineZeroLossAndConfirmFlow` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 80 | `HeroKill.S20.PostDamage.BudgetBoundaryDisabledVsEligibleListener` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 81 | `HeroKill.S20.PostDamage.OptionalCostPrecheckRejectsAndResubmitsAcrossTargetRules` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 82 | `HeroKill.S20.PostDamage.RescuePreservesSourceAndTargetRoles` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 83 | `HeroKill.S20.PostDamage.SourceTargetAndEffectTargetAreDistinct` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 84 | `HeroKill.S20.PostDamage.UnsupportedAndDisabledListenersAreIsolated` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 85 | `HeroKill.S20.ResponseBoundary.StrictOpenFieldsGuard` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 86 | `HeroKill.S20.UnimplementedEffect.ActiveConvertRejectedZeroLoss` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 87 | `HeroKill.S21.Aura.DisableRemovesAndReenableRestoresOnce` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 88 | `HeroKill.S21.Budget.MutualRecursionHaltsWithFullDiagnostic` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 89 | `HeroKill.S21.Chain.ParentChildResumeAndDedupNoReentry` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 90 | `HeroKill.S21.Chain.RejectNonterminalTimingBeforeDispatch` | 战斗技能链约束 | M2 | 保留 S21 EFF_TRIGGER_TIMING 末项限制不放宽 |
| 91 | `HeroKill.S21.Chain.RescueResumesDamageAfterNestedChoice` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 92 | `HeroKill.S21.Chain.ThreeLevelsResumeInOrder` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 93 | `HeroKill.S21.SameNameConflict.RejectMergeAndIndependent` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 94 | `HeroKill.S21.VirtualConvert.DrawNullifyAndResolve` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 95 | `HeroKill.S21.VirtualConvert.PassiveAndMixedRejectedBeforeCost` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 96 | `HeroKill.S21.VirtualConvert.ZeroOneMultiBaseAndIllegalRejected` | 战斗技能/攻防/连锁 | M4（M2 先验无攻防子断言） | 依 007-R3-01：涉及真实攻防/濒死/无懈的完整断言于 M4 核销；S20/S21 排序按 B68 留证，S21 末项限制保留 |
| 97 | `HeroKill.S22.CARD_DEMO_DELAY_SKIP.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 98 | `HeroKill.S22.CARD_DEMO_DISCARD_ONE.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 99 | `HeroKill.S22.CARD_DEMO_DODGE.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 100 | `HeroKill.S22.CARD_DEMO_DRAW_TWO.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 101 | `HeroKill.S22.CARD_DEMO_EQUIP_MOUNT_MINUS.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 102 | `HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 103 | `HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.ReplaceAndFollowup` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 104 | `HeroKill.S22.CARD_DEMO_JUDGMENT_DRAW.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 105 | `HeroKill.S22.CARD_DEMO_PEACH.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 106 | `HeroKill.S22.CARD_DEMO_STEAL_ONE.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 107 | `HeroKill.S22.CARD_DEMO_STRIKE.LegalIllegalSettlement` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 108 | `HeroKill.S22.Equipment.JudgmentConversionArmorAndHitDiscard` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 109 | `HeroKill.S22.HERO_DEMO_STRATEGIST.OnceDrawAndTurnReset` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 110 | `HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical` | 战斗核心业务 | M4 | 攻防、伤害濒死、判定延时、锦囊与 10 示范牌全链核销 |
| 111 | `HeroKill.S23.Seals.AtomicNegativeAndSnapshotProtection` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 112 | `HeroKill.S23.Seals.ModelAndFourModifierKinds` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 113 | `HeroKill.S23.Seals.NormalizedTablesAndConditionModifiers` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 114 | `HeroKill.S23.Seals.QualityAndLevelBoundaries` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 115 | `HeroKill.S24.Seals.AtomicSlotsBindingsAndLevel` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 116 | `HeroKill.S24.Seals.DuplicatePoliciesAndIsolation` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 117 | `HeroKill.S24.Seals.MainSealLevelAtConfirmation` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 118 | `HeroKill.S24.Seals.MainSourceDequeueAndConfirm` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 119 | `HeroKill.S24.Seals.SkillIdAndSlotIsolation` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 120 | `HeroKill.S24.Seals.StableModifierKeysAndLevelOverrides` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 121 | `HeroKill.S24.Seals.TargetScopePreviewAndSettlement` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 122 | `HeroKill.S25.Seals.AppendedSubEffectBudgetAndOrder` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 123 | `HeroKill.S25.Seals.CostModificationAcrossConvertAndTriggers` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 124 | `HeroKill.S25.Seals.EquivalentSupportSlotSwapInvariance` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 125 | `HeroKill.S25.Seals.FourQuadrantAndTargetDeath` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 126 | `HeroKill.S25.Seals.NestedSuspendAppendedOrderAndBudget` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 127 | `HeroKill.S25.Seals.NumericDistanceTargetCountAndDiagnostics` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 128 | `HeroKill.S25.Seals.PrecheckAppendedEffectsAndTimings` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 129 | `HeroKill.S25.Seals.QuotaCostConditionAndSubEffectEdges` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 130 | `HeroKill.S25.Seals.RealStrikeMandatoryCostIsolation` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 131 | `HeroKill.S26.Loadout.ManifestSealsConflictsAndCombos` | 跨层 Data+配装+开局 | M2（M6 切流） | 经中立能力查询 + 新内核开局验真，同时继承 Data 与开局断言 |
| 132 | `HeroKill.S26.Loadout.StaleStaticDataSlotDiagnostics` | 跨层 Data+配装+开局 | M2（M6 切流） | 经中立能力查询 + 新内核开局验真，同时继承 Data 与开局断言 |
| 133 | `HeroKill.S26.Storage.ActiveClientHigherVersionAndResetGuards` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 134 | `HeroKill.S26.Storage.BackupConsistencyAndMidTxRollback` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 135 | `HeroKill.S26.Storage.BackupTargetReadFailure` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 136 | `HeroKill.S26.Storage.CorruptRecoveryAndNoBackupPrompt` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 137 | `HeroKill.S26.Storage.LatestBackupUnavailable` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 138 | `HeroKill.S26.Storage.LockAclAndCorruptClassification` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 139 | `HeroKill.S26.Storage.SchemaRestartAndConstraints` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 140 | `HeroKill.S26.Storage.UnwritableLockRetryAndHigherVersion` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 141 | `HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 142 | `HeroKill.S27.Loadout.DualModeSingleHeroConsistency` | 跨层 Data+配装+开局 | M2（M5/M6 复验） | 经中立能力查询 + 新内核双模式开局验真，M5 联验四象限 |
| 143 | `HeroKill.S27.Migration.PureV1ToV2AndV3Guard` | 纯底座/数据/工具 | M0～M6 原样保留 | 零旧战斗依赖，全程原样必绿 |
| 144 | `HeroKill.S28.Multiplayer.RoundRotationB81B132B76AndHumanDeath` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 145 | `HeroKill.S28.Multiplayer.SevenSeatFullChainAndDistance` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 146 | `HeroKill.S28A.Combat.NestedStrikeMarksTransferAndMultiTrick` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 147 | `HeroKill.S28A.Judgment.FourStepCancelModifyArmorAndDelayed` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 148 | `HeroKill.S28A.Phases.SixPhaseSuspendAndResume` | 战斗回合/移牌/预检 | M3 | 六阶段、唯一移牌写点、结算区归属与只读支付预检完整核销 |
| 149 | `HeroKill.S28A.ReviewR1.NullifyRingJudgeLockAndDelayed` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 150 | `HeroKill.S28A.ReviewR1.ParentResumeTransferMarksAndDuel` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 151 | `HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 152 | `HeroKill.S28A.ReviewR2.JudgeSourcesCancelOrderAndB132` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 153 | `HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 154 | `HeroKill.S28A.ReviewR3.NestedDyingTerminalAndAfterDamageCounter` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 155 | `HeroKill.S28B.Observer.PindianGongxinHarvestSheshen` | 战斗多来源/主辅印/观察者 | M5 | 依赖多来源/主辅印四象限、等价换槽或观察者脱敏，M5 完整核销 |
| 156 | `HeroKill.S28B.Payment.UnifiedResponseAndSimulatedPay` | 战斗回合/移牌/预检 | M3 | 六阶段、唯一移牌写点、结算区归属与只读支付预检完整核销 |
| 157 | `HeroKill.S28B.Review.InteractionRetryAndOrder` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 158 | `HeroKill.S28B.Review.PaymentSimulatedTally` | 战斗回合/移牌/预检 | M3 | 六阶段、唯一移牌写点、结算区归属与只读支付预检完整核销 |
| 159 | `HeroKill.S28B.Review.PindianLeakDyingOrder` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 160 | `HeroKill.S28B.Review.UnifiedResponseWindows` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 161 | `HeroKill.S28B.ReviewR2.AcceptanceClassification` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 162 | `HeroKill.S28B.ReviewR2.FarewellTerminalAndSheshenRecycle` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 163 | `HeroKill.S28B.ReviewR2.ResponseArmorConvertDuel` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 164 | `HeroKill.S28B.ReviewR3.ArmorFailAndConvertColor` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 165 | `HeroKill.S28B.ReviewR3.SheshenExhaustedNoFault` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 166 | `HeroKill.S28B.ReviewR3.YuRenWolfMiaojiPayHp` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 167 | `HeroKill.S28B.ReviewR4.ArmorIndependentDodgeOpportunity` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 168 | `HeroKill.S28B.ReviewR4.PayHpMiaojiImitateSettlement` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 169 | `HeroKill.S28B.ReviewR5.ImitateRecordParamsAndNullify` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 170 | `HeroKill.S28B.ReviewR6.UnifiedTrickSettlementAndRecord` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 171 | `HeroKill.S28B.ReviewR7.DelayedRecordExtendedMiaojiAndImitateTarget` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 172 | `HeroKill.S28B.ReviewR7.NullifySourceGuardAndNonTrickActiveRecord` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 173 | `HeroKill.S28B.ReviewR8.ArmorModeGuardAndNativeSourceClassification` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
| 174 | `HeroKill.S28B.Trigger.EmptyHandDyingAndConvert` | 战斗多人/攻防/生命/判定/锦囊 | M4（涉观察者/多来源子断言 M5 复验） | 依 007-R3-01：具备完整攻防/B81/B83/判定/无懈后于 M4 核销 |
