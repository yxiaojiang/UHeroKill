# HK-CORE-008｜具名基线与夹具迁移表

基线 37d3cdf，报告 AutomationReports/Run_20261224_161626_e870fc/index.json。下表逐名列出 376 项的测试体入口及直接调用，含 S22 参数展开。按原名保留全部断言。旧战斗、独立结构测试沿用原构造，内核测试按以下规则逐项复验。

- 玩家意图为主动打牌、结束出牌、弃牌及 SubmitDecision。使用当前席和请求令牌，A6 由来源实例和世代推导牌种、额度与费用。反例用同一输入改为越权席、过期令牌或非法费用。
- 内部规则为伤害、判定、延时结算、回合推进、跳过、支付体力、额外杀、触发和特殊交互。按实际机会由帧或监听派发，直接构造仅用于隔离验证。反例拒绝外部伪造同一命令。
- 受限构造为 TestOnly_、开局配置、强类型测试定义与隔离内核夹具。保留布场，A6 正向走真实预检，A7 明确确认监听。拒绝未授权来源与不支持的动作。以下列出已知冲突，第二段迁移。

| 原名定位 | 授权及迁移 | 保留断言 | 拒绝对照 |
| --- | --- | --- | --- |
| S28C10.04 | 席0两牌，第二张合法转A或B | 空区可作A，同名禁重，B先判 | H1越权 |
| S28C10.05 | 两席经写点布同名雷 | 留回不重判 | 席1越回合 |
| S28C10.09 | 席0决斗零底牌与双响应 | 首杀后仍问席1，放弃掉血 | 伪造次数与禁无懈 |
| Migration53.S20ToS21 | 有效反击机会绑定 SK_ZERO_SLASH | C03从1到2，主动额度不变 | 自报反击和忽略距离 |
| M4MigrationRegression 借刀 | B为U，实体杀 | 内杀等待及恢复 | B为A |
| 监听默认动作 | 纯确认显式 SuspendConfirmOnly | 原有挂起与恢复 | None及未实现动作 |

| 具名测试 | 测试体 | 直接入口 |
| --- | --- | --- |
| HeroKill.KernelPilot.KP01.B437NestedAndControls | HeroKillKernelPilotTest.cpp:18 | SubmitDecision, TryStartWithTestPrivilege |
| HeroKill.KernelPilot.KP02.AskBeforeRollAndRejectionSampling | HeroKillKernelPilotTest.cpp:165 | Advance, SubmitDecision, TryStartWithTestPrivilege |
| HeroKill.KernelPilot.KP03.AtomicBatchAndSingleHandEmpty | HeroKillKernelPilotTest.cpp:252 | TryStartWithTestPrivilege |
| HeroKill.KernelPilot.KP04.SeatFirstOrderAndPayCancel | HeroKillKernelPilotTest.cpp:312 | TryStartWithTestPrivilege |
| HeroKill.KernelPilot.KP05.RequestGuardsObserverAndSafety | HeroKillKernelPilotGatesTest.cpp:18 | SubmitDecision, TestOnly_MoveCard, TestOnly_SetMaxRootBudget, TryStart, TryStartWithTestPrivilege |
| HeroKill.KernelPilot.KP06.B81MultiRoundB83TerminalAndCleanup | HeroKillKernelPilotGatesTest.cpp:185 | Advance, SubmitDecision, TryStartWithTestPrivilege |
| HeroKill.KernelPilot.KP07.BudgetPreReserveAndNoProgressFault | HeroKillKernelPilotGatesTest.cpp:349 | Advance, TryStartWithTestPrivilege |
| HeroKill.KernelPilot.KP08.DeterminismSlotSwapAndBenchmark | HeroKillKernelPilotGatesTest.cpp:588 | TryStart, TryStartWithTestPrivilege |
| HeroKill.M2.CapabilityQuery.FourCategoriesAndTriPartyTruth | HeroKillM2MigrationRegressionTest.cpp:43 | 结构或间接调用 |
| HeroKill.M2.Migration.S11_FrameRequestBudgetAndCancel | HeroKillM2MigrationRegressionTest.cpp:87 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.M2.Migration.S19A_BudgetFaultGateAndWhitelist | HeroKillM2MigrationRegressionTest.cpp:165 | TestOnly_SubmitControlledRootFact, TryStart, TryStartWithTestPrivilege |
| HeroKill.M2.Migration.S19B_SkillAndS21_NonterminalTiming | HeroKillM2MigrationRegressionTest.cpp:209 | SubmitDecision, TestOnly_SetBehaviorCondition, TestOnly_SubmitControlledRootFact, TryStart, TryStartWithTestPrivilege |
| HeroKill.M2.Migration.S19_RegistryAndQueueB68 | HeroKillM2MigrationRegressionTest.cpp:132 | TryAddDisableToken, TryRegisterSource, TrySelectNextExecutable |
| HeroKill.M2.Migration.S26_S27_LoadoutAndKernelStartConsistency | HeroKillM2MigrationRegressionTest.cpp:250 | TryStart |
| HeroKill.M3.Hardening.Round2ResumeBudgetPlayAndFactGates | HeroKillM3Round2HardeningTest.cpp:68 | SubmitDecision, TestOnly_AddDisableToken, TestOnly_SetMaxRootBudget, TryAdvancePhase, TryCancelPlayIntent, TryCommitDraw, TryCommitMoveBatch, TryCommitPlayIntent, TryDiscardForTurn, TryEndPlay, TryFinishPlayEvent, TryMarkSeatDead, TrySetPlayIntent, TrySetPlayIntentWithPayment, TryStart, TryStartSequentialDiscard |
| HeroKill.M3.Hardening.Round3NestedRootAndEligibilityGates | HeroKillM3Round3HardeningTest.cpp:80 | TestOnly_AddDisableToken, TestOnly_SetMaxRootBudget, TryAddStatus, TryAdvancePhase, TryCommitDraw, TryCommitMoveBatch, TryCommitPlayIntent, TryEndPlay, TryFinishPlayEvent, TryMarkSeatDead, TrySetPlayIntent, TrySetPlayIntentWithPayment, TryStart |
| HeroKill.M3.Hardening.Round4NestedChildRootAndSettlementGates | HeroKillM3Round4HardeningTest.cpp:85 | TryAdvancePhase, TryCommitDraw, TryCommitMoveBatch, TryCommitPlayIntent, TryFinishPlayEvent, TrySetPlayIntent, TryStart |
| HeroKill.M3.Hardening.SpecialDepFreezeRecheckAndAcceptGate | HeroKillM3ReviewHardeningTest.cpp:51 | SubmitDecision, TestOnly_AddDisableToken, TestOnly_RegisterMidMatchSource, TryCommitMoveBatch, TryStart, TryStartSequentialDiscard |
| HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit | HeroKillM3MigrationRegressionTest.cpp:55 | TestOnly_SetSeatHp, TryAddStatus, TryAdvancePhase, TryDiscardForTurn, TryEndPlay, TrySetPlayIntent, TryStart |
| HeroKill.M3.Migration.S11_IntentCancelCommitAndOutcomePriority | HeroKillM3MigrationRegressionTest.cpp:138 | TestOnly_MoveCardsDirect, TestOnly_ResetRoundProgressFlag, TestOnly_SetMaxRootBudget, TestOnly_SetSeatHp, TryAdvancePhase, TryCancelPlayIntent, TryCommitPlayIntent, TryEndPlay, TryFinishPlayEvent, TryMarkSeatDead, TrySetPlayIntent, TryStart |
| HeroKill.M3.Migration.S14_ZoneSettlementAndS28A_PhasesSuspend | HeroKillM3MigrationRegressionTest.cpp:277 | SubmitDecision, TestOnly_MoveCardsDirect, TryAddStatus, TryAdvancePhase, TryCommitDraw, TryCommitMoveBatch, TryCommitPlayIntent, TryEndPlay, TryFinishPlayEvent, TrySetPlayIntent, TryStart |
| HeroKill.M3.Migration.S28B_SimulatedPaymentTallyRangeAndForbidSelf | HeroKillM3MigrationRegressionTest.cpp:425 | TestOnly_MoveCardsDirect, TryAdvancePhase, TryCancelPlayIntent, TryCommitPlayIntent, TryFinishPlayEvent, TrySetPlayIntentWithPayment, TryStart |
| HeroKill.M4.Deferred.M2D02_WhitelistBoundaryAndEmbeddedZero | HeroKillM4MigrationRegressionTest.cpp:65 | SubmitDecision, TryBeginStrike, TryBeginTrick, TryStart |
| HeroKill.M4.Deferred.M2D03_RealBusinessFramesAndTerminalZero | HeroKillM4MigrationRegressionTest.cpp:253 | SubmitDecision, TestOnly_MoveCardDirect, TryBeginStrike, TryBeginTrick, TryStart |
| HeroKill.M4.KernelHardening.KA01_SuspendedExternalGuard | HeroKillM4KernelHardeningA_Test.cpp:74 | ScheduleSkipFullTurn, ScheduleSkipPhase, SubmitDecision, TryAdvancePhase, TryBeginDamage, TryBeginDelayedJudgmentPhase, TryBeginJudgment, TryBeginSpecialInteraction, TryBeginStrike, TryBeginTrick, TryEndPlay, TryLoseHp, TryPayHp, TryPlaceDelayedTrick, TryRecoverHp, TryStart |
| HeroKill.M4.KernelHardening.KA02_ReallocSafetyAndFaultNoEmptyRead | HeroKillM4KernelHardeningA_Test.cpp:204 | SubmitDecision, TestOnly_GetWindowPoolPeakActive, TryBeginJudgment, TryPayHp, TryStart |
| HeroKill.M4.KernelHardening.KA03_ListenerCostAndMatchQuota | HeroKillM4KernelHardeningA_Test.cpp:365 | SubmitDecision, TryAdvancePhase, TryBeginDamage, TryEndPlay, TryPayHp, TryStart |
| HeroKill.M4.KernelHardening.KA04_SpecialDependenciesAndCycles | HeroKillM4KernelHardeningA_Test.cpp:543 | TryPayHp, TryStart |
| HeroKill.M4.KernelHardening.KA05_StrongTypedCardRolesAndConvert | HeroKillM4KernelHardeningB_Test.cpp:74 | SubmitDecision, TryBeginStrike, TryBeginTrick, TryStart |
| HeroKill.M4.KernelHardening.KA06_RootScopeAndBudgetAccounting | HeroKillM4KernelHardeningB_Test.cpp:249 | SubmitDecision, TryBeginJudgment, TryLoseHp, TryPayHp, TryRecoverHp, TryStart |
| HeroKill.M4.KernelHardening.KA07_AdvanceContractAndScriptConsumption | HeroKillM4KernelHardeningB_Test.cpp:388 | Advance, SubmitDecision, TestOnly_PushFaultProbeFrame, TryBeginStrike, TryStart |
| HeroKill.M4.KernelHardening.KA08_GenerationalPoolReuseAndMemoryBound | HeroKillM4KernelHardeningB_Test.cpp:455 | TestOnly_GetWindowPoolCapacity, TestOnly_GetWindowPoolPeakActive, TestOnly_IsPoolSlotValid, TryPayHp, TryRecoverHp, TryStart |
| HeroKill.M4.KernelHardening.KA09_ActiveSkillPreReserveAndQuota | HeroKillM4KernelHardeningB_Test.cpp:507 | SubmitDecision, TryActivateActiveSkill, TryStart |
| HeroKill.M4.KernelHardening.KA10_EventTreeIntegrityAcrossFlows | HeroKillM4KernelHardeningB_Test.cpp:611 | SubmitDecision, TestOnly_MoveCardDirect, TryBeginDamage, TryBeginJudgment, TryBeginSpecialInteraction, TryBeginStrike, TryBeginTrick, TryStart |
| HeroKill.M4.KernelHardening.KA11_NestedCollateralSettlementOwnerIsolation | HeroKillM4KernelHardeningA_Test.cpp:658 | SubmitDecision, TestOnly_MoveCardDirect, TryBeginTrick, TryStart |
| HeroKill.M4.Migration.S12ToS22_CoreStrikeDamageJudgeTrick | HeroKillM4MigrationRegressionTest.cpp:359 | SubmitDecision, TryBeginStrike, TryBeginTrick, TryLoseHp, TryRecoverHp, TryStart |
| HeroKill.M4.Migration.S28_SevenSeatRingDistanceB81AndEffectiveSuit | HeroKillM4MigrationRegressionTest.cpp:392 | TryBeginStrike, TryStart |
| HeroKill.M4.Migration53.S12ToS19B_CombatEquipDelayedAndTenDemoCards | HeroKillM4FullMigration53Test.cpp:55 | SubmitDecision, TestOnly_MoveCardDirect, TryAdvancePhase, TryBeginStrike, TryBeginTrick, TryEndPlay, TryPlaceDelayedTrick, TryStart |
| HeroKill.M4.Migration53.S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert | HeroKillM4FullMigration53Test.cpp:170 | SubmitDecision, TestOnly_SetSeatHp, TryAdvancePhase, TryBeginDamage, TryBeginStrike, TryDiscardForTurn, TryEndPlay, TryPayHp, TryStart |
| HeroKill.M4.Migration53.S22DemoCardsAndS28MultiplayerLifecycle | HeroKillM4FullMigration53Test.cpp:346 | TestOnly_SetSeatAliveTransition, TryAddTurnStatus, TryAdvancePhase, TryBeginTrick, TryBindMenShenProtection, TryEndPlay, TryPayHp, TryRecoverHp, TryStart |
| HeroKill.M4.ReviewR1.StrictTokensPreReserveBudgetGroupB76AndMenShenChenYu | HeroKillM4ReviewHardeningTest.cpp:189 | SubmitDecision, TestOnly_SetSeatHp, TryBeginDamage, TryBeginStrike, TryBeginTrick, TryStart |
| HeroKill.M4.ReviewR1.ThreeIndependentProbesAndPrecheckGates | HeroKillM4ReviewHardeningTest.cpp:56 | SubmitDecision, TryBeginStrike, TryBeginTrick, TryStart |
| HeroKill.M4.ReviewR1.UnifiedSixPhaseTurnAndDelayedAndQuotaReset | HeroKillM4ReviewHardeningTest.cpp:130 | SubmitDecision, TryAdvancePhase, TryBeginStrike, TryEndPlay, TryPlaceDelayedTrick, TryStart |
| HeroKill.M4.ReviewR2.FourIndependentProbesAndContracts | HeroKillM4ReviewHardeningTest.cpp:296 | SubmitDecision, TryAdvancePhase, TryBeginStrike, TryBeginTrick, TryEndPlay, TryStart |
| HeroKill.M4.ReviewR3.FourIndependentProbesAndDeepContracts | HeroKillM4ReviewHardeningTest.cpp:446 | SubmitDecision, TestOnly_SetSeatHp, TryBeginDamage, TryBeginJudgment, TryBeginStrike, TryBeginTrick, TryBindMenShenProtection, TryStart |
| HeroKill.M4.ReviewR4.CardIdentity | HeroKillM4ReviewR4Test.cpp:67 | TryBeginTrick, TryStart |
| HeroKill.M4.ReviewR4.DrawTarget | HeroKillM4ReviewR4Test.cpp:91 | TryBeginTrick, TryStart |
| HeroKill.M4.ReviewR4.MenShenBinder | HeroKillM4ReviewR4Test.cpp:116 | TryBindMenShenProtection, TryStart |
| HeroKill.M4.ReviewR5.BindPhase | HeroKillM4ReviewR5Test.cpp:128 | TryAdvancePhase, TryBindMenShenProtection, TryStart |
| HeroKill.M4.ReviewR5.DiscardSelf | HeroKillM4ReviewR5Test.cpp:85 | TryBeginTrick, TryStart |
| HeroKill.M4.ReviewR5.JudgmentMoveBudgetAndSubtrees | HeroKillM4ReviewR5Test.cpp:282 | SubmitDecision, TestOnly_MoveCardDirect, TryBeginJudgment, TryStart |
| HeroKill.M4.ReviewR5.PayOpen | HeroKillM4ReviewR5Test.cpp:154 | TestOnly_SetSeatHp, TryBeginStrike, TryPayHp, TryRecoverHp, TryStart |
| HeroKill.M4.ReviewR5.PhaseRootAndTightBudget | HeroKillM4ReviewR5Test.cpp:184 | SubmitDecision, TestOnly_SetMaxRootBudget, TryAdvancePhase, TryEndPlay, TryPlaceDelayedTrick, TryStart |
| HeroKill.M4.ReviewR5.RealListenerSuspensionA02A07H12H15Death | HeroKillM4ReviewR5Test.cpp:392 | SubmitDecision, TestOnly_MoveCardDirect, TestOnly_SetSeatHp, TestOnly_SetSeatSpecialDeathTransfer, TryBeginDamage, TryBeginStrike, TryPayHp, TryRecoverHp, TryStart |
| HeroKill.M4.ReviewR6.CostSubtreeOrder | HeroKillM4ReviewR6Test.cpp:120 | SubmitDecision, TryPayHp, TryStart |
| HeroKill.M4.ReviewR6.DataDrivenCardParams | HeroKillM4ReviewR6Test.cpp:230 | SubmitDecision, TestOnly_MoveCardDirect, TestOnly_SetSeatHp, TryBeginDamage, TryBeginStrike, TryBeginTrick, TryStart |
| HeroKill.M4.ReviewR6.GroupSubset | HeroKillM4ReviewR6Test.cpp:55 | SubmitDecision, TryBeginTrick, TryStart |
| HeroKill.M4.ReviewR6.MandatoryCost | HeroKillM4ReviewR6Test.cpp:190 | TryPayHp, TryStart |
| HeroKill.M4.ReviewR6.StrategistActiveSkill | HeroKillM4ReviewR6Test.cpp:326 | TryActivateActiveSkill, TryAdvancePhase, TryEndPlay, TryStart |
| HeroKill.M4.ReviewR7.ActivePeachAndEnabledHealDef | HeroKillM4ReviewR7Test.cpp:124 | TestOnly_SetSeatHp, TryPlayPeachCard, TryStart |
| HeroKill.M4.ReviewR7.AllImmune | HeroKillM4ReviewR7Test.cpp:56 | TryBeginTrick, TryStart |
| HeroKill.M4.ReviewR7.BadDiscardCount | HeroKillM4ReviewR7Test.cpp:85 | TryBeginTrick, TryStart |
| HeroKill.M4.ReviewR7.JudgmentDrawDemoCard | HeroKillM4ReviewR7Test.cpp:200 | TryPlayJudgmentDrawCard, TryStart |
| HeroKill.M4.ReviewR8.JudgmentResumeCleanup | HeroKillM4ReviewR8Test.cpp:251 | SubmitDecision, TestOnly_AddListener, TryPlayJudgmentDrawCard, TryStart |
| HeroKill.M4.ReviewR8.NoPeachDefinition | HeroKillM4ReviewR8Test.cpp:67 | TestOnly_SetSeatHp, TryPlayPeachCard, TryStart |
| HeroKill.M4.ReviewR8.PeachPaymentOrder | HeroKillM4ReviewR8Test.cpp:137 | SubmitDecision, TestOnly_AddListener, TestOnly_SetSeatHp, TryPlayPeachCard, TryStart |
| HeroKill.M4.ReviewR8.SelectCardAndDefBoundaries | HeroKillM4ReviewR8Test.cpp:337 | SubmitDecision, TestOnly_MoveCardDirect, TryBeginStrike, TryBeginTrick, TryPlayJudgmentDrawCard, TryPlayPeachCard, TryStart |
| HeroKill.S01.CoreLoads | HeroKillS01CoreLoadsTest.cpp:21 | 结构或间接调用 |
| HeroKill.S02.DemoGameDataSchemaAndRefs | HeroKillS02GameDataFixturesTest.cpp:302 | 结构或间接调用 |
| HeroKill.S02.ManifestAndPackagingConfig | HeroKillS02GameDataFixturesTest.cpp:262 | 结构或间接调用 |
| HeroKill.S03.CardAndDeckStaticDefinitions | HeroKillS03CardAndDeckModelsTest.cpp:155 | TryComputeTotalCardCount, TryGetBool, TryGetInt, TryGetString |
| HeroKill.S03.RankBoundsAndNoRankIsolation | HeroKillS03CardAndDeckModelsTest.cpp:77 | TryGetValue |
| HeroKill.S03.SuitColorAndMatching | HeroKillS03CardAndDeckModelsTest.cpp:21 | 结构或间接调用 |
| HeroKill.S04.AtomicValidationNegativesAndSnapshotProtection | HeroKillS04GameDataLoaderTest.cpp:204 | 结构或间接调用 |
| HeroKill.S04.LoadDefaultDemoBatchAndDistribution | HeroKillS04GameDataLoaderTest.cpp:90 | TryGetInt, TryGetString |
| HeroKill.S04.PathTraversalProtection | HeroKillS04GameDataLoaderTest.cpp:158 | 结构或间接调用 |
| HeroKill.S05.BattleRng.ThreeStreamIsolation | HeroKillS05ProbabilityRngTest.cpp:219 | TryNextUniform |
| HeroKill.S05.Pcg32.GoldenVectorAndReset | HeroKillS05ProbabilityRngTest.cpp:20 | 结构或间接调用 |
| HeroKill.S05.RejectionSampling.BoundsAndConsumption | HeroKillS05ProbabilityRngTest.cpp:85 | TryNextUniform |
| HeroKill.S06.EntityInstantiation.UniqueIdsAndSeatIsolation | HeroKillS06CardsAndZonesTest.cpp:65 | 结构或间接调用 |
| HeroKill.S06.SingleMoveEntry.AtomicBatchRejection | HeroKillS06CardsAndZonesTest.cpp:284 | 结构或间接调用 |
| HeroKill.S06.VirtualCard.ZeroOneMultiBackingDerivation | HeroKillS06CardsAndZonesTest.cpp:192 | 结构或间接调用 |
| HeroKill.S07.Discard.RepeatDiscardRejected | HeroKillS07ShuffleDealDrawDiscardTest.cpp:261 | 结构或间接调用 |
| HeroKill.S07.Draw.TopThreeOrderAndRemainder | HeroKillS07ShuffleDealDrawDiscardTest.cpp:221 | 结构或间接调用 |
| HeroKill.S07.FixedOrder.OpeningDealHandsAndRemainder | HeroKillS07ShuffleDealDrawDiscardTest.cpp:166 | TryInjectFixedDrawOrder |
| HeroKill.S07.Shuffle.SameSeedOrderReproducible | HeroKillS07ShuffleDealDrawDiscardTest.cpp:112 | 结构或间接调用 |
| HeroKill.S08.Conservation.HundredThousandZeroUObject | HeroKillS08RecycleAndConservationTest.cpp:245 | 结构或间接调用 |
| HeroKill.S08.Recycle.CrossEndOrderAndFiveZoneIsolation | HeroKillS08RecycleAndConservationTest.cpp:105 | 结构或间接调用 |
| HeroKill.S08.Recycle.DisabledAndExhaustedCodes | HeroKillS08RecycleAndConservationTest.cpp:172 | 结构或间接调用 |
| HeroKill.S09.Battle.DualSeatIsolationAndDealConservation | HeroKillS09HeroAndBattleTest.cpp:203 | TryStart |
| HeroKill.S09.HeroJson.LoadAndRejectIllegalFields | HeroKillS09HeroAndBattleTest.cpp:105 | 结构或间接调用 |
| HeroKill.S10.Turn.DiscardLimitAndEndCleanup | HeroKillS10TurnFlowTest.cpp:127 | TryAdvancePhase, TryDiscardForTurn, TryEndPlay |
| HeroKill.S10.Turn.PhaseOrderSeatRotationAndSingleDraw | HeroKillS10TurnFlowTest.cpp:68 | TryAdvancePhase, TryEndPlay |
| HeroKill.S10.Turn.RejectWrongSeatOrPhase | HeroKillS10TurnFlowTest.cpp:181 | TryAdvancePhase |
| HeroKill.S11.Event.RequestGuardAndSingleParentRestore | HeroKillS11EventAndOutcomeTest.cpp:157 | TrySetPlayIntent |
| HeroKill.S11.Intent.CancelThenCommit | HeroKillS11EventAndOutcomeTest.cpp:98 | TryCancelPlayIntent, TrySetPlayIntent |
| HeroKill.S11.Outcome.PriorityAndBudget | HeroKillS11EventAndOutcomeTest.cpp:201 | TryAdvancePhase |
| HeroKill.S12.Rules.TargetAndDistanceBounds | HeroKillS12StrikeAndDistanceTest.cpp:107 | 结构或间接调用 |
| HeroKill.S12.Strike.DefenseNegatesAndPassDamages | HeroKillS12StrikeAndDistanceTest.cpp:189 | TrySubmitResponse |
| HeroKill.S13.Damage.SourceThenTargetAndZeroSkipsAfter | HeroKillS13VitalityDamageAndDyingTest.cpp:126 | 结构或间接调用 |
| HeroKill.S13.Dying.MultiRescueContinuesAndDeathSettlesOnce | HeroKillS13VitalityDamageAndDyingTest.cpp:165 | TrySubmitResponse |
| HeroKill.S13.Vitality.RecoverClampedAndFullRejected | HeroKillS13VitalityDamageAndDyingTest.cpp:103 | 结构或间接调用 |
| HeroKill.S14.Settlement.StolenBaseCardNotDiscarded | HeroKillS14ZoneTrickTest.cpp:145 | TrySubmitResponse |
| HeroKill.S14.Trick.NullifySkipsAndDeadTargetSkipped | HeroKillS14ZoneTrickTest.cpp:171 | TrySubmitResponse |
| HeroKill.S14.Zone.DrawDiscardAndTransfer | HeroKillS14ZoneTrickTest.cpp:103 | 结构或间接调用 |
| HeroKill.S15.Benchmark.NonTriggerDemoCards | HeroKillS15JudgmentEquipTest.cpp:290 | TryAdvancePhase, TryEndPlay, TrySubmitResponse |
| HeroKill.S15.Delayed.SettlesOnceOnJudgmentPhase | HeroKillS15JudgmentEquipTest.cpp:213 | TryAdvancePhase, TryEndPlay |
| HeroKill.S15.Equipment.SlotReplaceDoesNotStack | HeroKillS15JudgmentEquipTest.cpp:256 | 结构或间接调用 |
| HeroKill.S15.Judgment.SuccessFailAndNoCard | HeroKillS15JudgmentEquipTest.cpp:157 | 结构或间接调用 |
| HeroKill.S16.Config.RejectOutOfRangeAndKeepLegacy | HeroKillS16PermyriadTest.cpp:23 | 结构或间接调用 |
| HeroKill.S16.Force.DoesNotTouchNaturalStreamOrStats | HeroKillS16PermyriadTest.cpp:115 | 结构或间接调用 |
| HeroKill.S16.Roll.BoundsZeroConsumeAndExhaustiveCompare | HeroKillS16PermyriadTest.cpp:55 | 结构或间接调用 |
| HeroKill.S17.Independent.FourOutcomePairs | HeroKillS17ProbPipelineTest.cpp:116 | 结构或间接调用 |
| HeroKill.S17.Pipeline.CanonicalCasesAndTieBreak | HeroKillS17ProbPipelineTest.cpp:46 | 结构或间接调用 |
| HeroKill.S18.Batch.HundredThousandWithinFiveSigma | HeroKillS18FunnelBatchTest.cpp:105 | 结构或间接调用 |
| HeroKill.S18.Funnel.FivePathsDoNotMixDenominators | HeroKillS18FunnelBatchTest.cpp:54 | 结构或间接调用 |
| HeroKill.S19.Json.RejectIllegalAndKeepSnapshot | HeroKillS19SkillRegistryTest.cpp:86 | 结构或间接调用 |
| HeroKill.S19.Queue.SkipBrokenSuccessorWithZeroCost | HeroKillS19SkillRegistryTest.cpp:179 | TryDetach, TryDisable, TryPrepareConfirm, TryPrepareExecute, TryRegister |
| HeroKill.S19.Registry.UniqueSourceAndStableOrder | HeroKillS19SkillRegistryTest.cpp:131 | TryRegister |
| HeroKill.S19A.Budget.CrossSuspendShallowLoopAndReset | HeroKillS19AHardeningTest.cpp:517 | TryAdvancePhase, TryDiscardForTurn, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S19A.Dying.TrickRescueRestoresParentAndDeathOnce | HeroKillS19AHardeningTest.cpp:263 | TryAdvancePhase, TryStart, TrySubmitResponse |
| HeroKill.S19A.Equipment.RealtimeDerivationAcrossAllMutations | HeroKillS19AHardeningTest.cpp:614 | TryStart, TrySubmitResponse |
| HeroKill.S19A.Fault.PartialCommitSealsAndPrecheckRetries | HeroKillS19AHardeningTest.cpp:387 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S19A.Gate.StartClosureAndReentryGuards | HeroKillS19AHardeningTest.cpp:166 | TryAdvancePhase, TryEndPlay, TrySetPlayIntent, TryStart, TrySubmitResponse |
| HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes | HeroKillS19AHardeningTest.cpp:682 | TryAdvancePhase, TryEndPlay, TryStart |
| HeroKill.S19A.R2.DelayedPredicatePrecheckAndPhaseFaultSeal | HeroKillS19ARegressionTest.cpp:396 | TryAdvancePhase, TryStart |
| HeroKill.S19A.R2.JudgmentBudgetLifecycleAndDiagnostics | HeroKillS19ARegressionTest.cpp:248 | TryAdvancePhase, TryStart |
| HeroKill.S19A.R2.PendingZeroMutationAndFormalRecover | HeroKillS19ARegressionTest.cpp:117 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S19A.R3.BudgetDiagnosticInputFidelityAndOrder | HeroKillS19ARegressionTest.cpp:693 | TryAdvancePhase, TryDiscardForTurn, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S19A.R3.RecoverRequiresEnabledHealDefinition | HeroKillS19ARegressionTest.cpp:543 | TryStart |
| HeroKill.S19A.R4.WhitelistBoundaryDiagnostics | HeroKillS19ARegressionTest.cpp:885 | TryStart, TrySubmitResponse |
| HeroKill.S19A.R5.WhitelistEmbeddedZeroDiagnostics | HeroKillS19AWhitelistDiagTest.cpp:83 | TryAdvancePhase, TryStart, TrySubmitResponse |
| HeroKill.S19B.Dispatcher.AllTenDemoCardsAndNullify | HeroKillS19BDispatcherTest.cpp:102 | TryCommitPlayIntent, TrySetPlayIntent, TryStart, TrySubmitResponse |
| HeroKill.S19B.Dispatcher.DataDrivenParamConsumption | HeroKillS19BDispatcherTest.cpp:316 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases | HeroKillS19BDispatcherTest.cpp:445 | TryCancelPlayIntent, TryCommitPlayIntent, TrySetPlayIntent, TryStart, TrySubmitResponse |
| HeroKill.S19B.Fuzz.RandomActionsInvariant | HeroKillS19BFuzzTest.cpp:831 | 结构或间接调用 |
| HeroKill.S19B.Skill.StronglyTypedJsonAndRealtimeTwoPointRecheck | HeroKillS19BSkillAndPanelTest.cpp:63 | TestOnly_SetUsageCount, TryAdvancePhase, TryDisable, TryPrepareConfirm, TryPrepareExecute, TryRegister, TryRegisterWithAnchor, TryStart |
| HeroKill.S19B.Tools.BuildPanelLocalHostGuard | HeroKillS19BSkillAndPanelTest.cpp:413 | 结构或间接调用 |
| HeroKill.S20.ActiveSkill.CancelZeroCostAndCommitConsumes | HeroKillS20SkillActivationTest.cpp:177 | TryCancelActiveSkillIntent, TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart |
| HeroKill.S20.CountPolicy.OnActivateVsOnSuccessDiff | HeroKillS20SkillActivationTest.cpp:561 | TryStart, TrySubmitResponse |
| HeroKill.S20.DeferredTarget.NoPreboundTargetConfirmDeclineFailAndSuccess | HeroKillS20R2HardeningTest.cpp:247 | TryStart, TrySubmitResponse |
| HeroKill.S20.FormalChain.StrikeDamageTriggersMandatoryOptionalAndUnmatched | HeroKillS20R2HardeningTest.cpp:136 | TryCommitPlayIntent, TryEndPlay, TrySetPlayIntent, TryStart, TrySubmitResponse |
| HeroKill.S20.LimitReset.TurnResetVsMatchPersistAndNewMatchReset | HeroKillS20SkillActivationTest.cpp:689 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart |
| HeroKill.S20.MandatoryCost.RejectedBeforeEventAndBattleContinues | HeroKillS20R2HardeningTest.cpp:527 | TryEndPlay, TryStart |
| HeroKill.S20.MandatoryTrigger.AutoExecutesWithoutPromptOnlyOnListenTiming | HeroKillS20SkillActivationTest.cpp:271 | TryStart |
| HeroKill.S20.OptionalProbSkill.DeclineZeroLossAndConfirmFlow | HeroKillS20SkillActivationTest.cpp:332 | TryStart, TrySubmitResponse |
| HeroKill.S20.PostDamage.BudgetBoundaryDisabledVsEligibleListener | HeroKillS20R3PostDamageTest.cpp:412 | TryDisable |
| HeroKill.S20.PostDamage.OptionalCostPrecheckRejectsAndResubmitsAcrossTargetRules | HeroKillS20R3PostDamageTest.cpp:471 | TrySubmitResponse |
| HeroKill.S20.PostDamage.RescuePreservesSourceAndTargetRoles | HeroKillS20R3PostDamageTest.cpp:260 | 结构或间接调用 |
| HeroKill.S20.PostDamage.SourceTargetAndEffectTargetAreDistinct | HeroKillS20R3PostDamageTest.cpp:194 | 结构或间接调用 |
| HeroKill.S20.PostDamage.UnsupportedAndDisabledListenersAreIsolated | HeroKillS20R3PostDamageTest.cpp:330 | TryDisable |
| HeroKill.S20.ResponseBoundary.StrictOpenFieldsGuard | HeroKillS20R2HardeningTest.cpp:365 | TryStart, TrySubmitResponse |
| HeroKill.S20.UnimplementedEffect.ActiveConvertRejectedZeroLoss | HeroKillS20R2HardeningTest.cpp:598 | TrySetActiveSkillIntent, TryStart |
| HeroKill.S21.Aura.DisableRemovesAndReenableRestoresOnce | HeroKillS21AdvancedSkillsTest.cpp:22 | TryAdvancePhase, TryDisable, TryEnable, TryEndPlay, TryStart |
| HeroKill.S21.Budget.MutualRecursionHaltsWithFullDiagnostic | HeroKillS21AdvancedSkillsTest.cpp:585 | TryEndPlay, TryStart |
| HeroKill.S21.Chain.ParentChildResumeAndDedupNoReentry | HeroKillS21AdvancedSkillsTest.cpp:328 | TryStart |
| HeroKill.S21.Chain.RejectNonterminalTimingBeforeDispatch | HeroKillS21ReviewRegressionTest.cpp:223 | TryStart |
| HeroKill.S21.Chain.RescueResumesDamageAfterNestedChoice | HeroKillS21ReviewRegressionTest.cpp:119 | TryAdvancePhase, TryStart |
| HeroKill.S21.Chain.ThreeLevelsResumeInOrder | HeroKillS21ReviewRegressionTest.cpp:57 | TryEndPlay, TryStart |
| HeroKill.S21.SameNameConflict.RejectMergeAndIndependent | HeroKillS21AdvancedSkillsTest.cpp:479 | TryRegisterWithPolicy, TryRemoveContributor, TryStart |
| HeroKill.S21.VirtualConvert.DrawNullifyAndResolve | HeroKillS21ReviewRegressionTest.cpp:271 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart |
| HeroKill.S21.VirtualConvert.PassiveAndMixedRejectedBeforeCost | HeroKillS21ReviewRegressionTest.cpp:161 | TrySetActiveSkillIntent, TryStart |
| HeroKill.S21.VirtualConvert.ZeroOneMultiBaseAndIllegalRejected | HeroKillS21AdvancedSkillsTest.cpp:138 | TryAdvancePhase, TryCommitActiveSkillIntent, TryDiscardForTurn, TryEndPlay, TrySetActiveSkillIntent, TryStart |
| HeroKill.S22.CARD_DEMO_DELAY_SKIP.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_DISCARD_ONE.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_DODGE.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_DRAW_TWO.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_EQUIP_MOUNT_MINUS.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.ReplaceAndFollowup | HeroKillS22CoverageTest.cpp:192 | TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_JUDGMENT_DRAW.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_PEACH.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_STEAL_ONE.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.CARD_DEMO_STRIKE.LegalIllegalSettlement | HeroKillS22CoverageTest.cpp:85 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S22.Equipment.JudgmentConversionArmorAndHitDiscard | HeroKillS22CoverageTest.cpp:379 | TryAdvancePhase, TryCommitActiveSkillIntent, TryEndPlay, TrySetActiveSkillIntent, TryStart |
| HeroKill.S22.HERO_DEMO_STRATEGIST.OnceDrawAndTurnReset | HeroKillS22CoverageTest.cpp:336 | TryAdvancePhase, TryCommitActiveSkillIntent, TryEndPlay, TrySetActiveSkillIntent, TryStart |
| HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical | HeroKillS22CoverageTest.cpp:282 | TryCommitActiveSkillIntent, TryDisable, TryEnable, TrySetActiveSkillIntent, TryStart |
| HeroKill.S23.Seals.AtomicNegativeAndSnapshotProtection | HeroKillS23SealsTest.cpp:290 | 结构或间接调用 |
| HeroKill.S23.Seals.ModelAndFourModifierKinds | HeroKillS23SealsTest.cpp:104 | 结构或间接调用 |
| HeroKill.S23.Seals.NormalizedTablesAndConditionModifiers | HeroKillS23SealsTest.cpp:196 | 结构或间接调用 |
| HeroKill.S23.Seals.QualityAndLevelBoundaries | HeroKillS23SealsTest.cpp:169 | 结构或间接调用 |
| HeroKill.S24.Seals.AtomicSlotsBindingsAndLevel | HeroKillS24SealLoadoutTest.cpp:78 | TrySetSealSlot, TryStart |
| HeroKill.S24.Seals.DuplicatePoliciesAndIsolation | HeroKillS24SealLoadoutTest.cpp:211 | TryIncrementUsage, TrySetSealSlot, TryStart |
| HeroKill.S24.Seals.MainSealLevelAtConfirmation | HeroKillS24SealLoadoutTest.cpp:381 | TrySetSealSlot, TryStart, TrySubmitResponse |
| HeroKill.S24.Seals.MainSourceDequeueAndConfirm | HeroKillS24SealLoadoutTest.cpp:138 | TryPrepareExecute, TryRecheck, TryRegisterWithPolicy, TrySetSealSlot, TryStart, TrySubmitResponse |
| HeroKill.S24.Seals.SkillIdAndSlotIsolation | HeroKillS24SealLoadoutTest.cpp:300 | TryIncrementUsage, TrySetSealSlot, TryStart |
| HeroKill.S24.Seals.StableModifierKeysAndLevelOverrides | HeroKillS24SealLoadoutTest.cpp:442 | TryStart |
| HeroKill.S24.Seals.TargetScopePreviewAndSettlement | HeroKillS24SealLoadoutTest.cpp:246 | TryStart |
| HeroKill.S25.Seals.AppendedSubEffectBudgetAndOrder | HeroKillS25SealRuntimeGatesTest.cpp:337 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart |
| HeroKill.S25.Seals.CostModificationAcrossConvertAndTriggers | HeroKillS25SealRuntimeGatesTest.cpp:211 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TrySetSealSlot, TryStart, TrySubmitResponse |
| HeroKill.S25.Seals.EquivalentSupportSlotSwapInvariance | HeroKillS25CrossSourceAndSwapTest.cpp:260 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart |
| HeroKill.S25.Seals.FourQuadrantAndTargetDeath | HeroKillS25CrossSourceAndSwapTest.cpp:128 | TryStart |
| HeroKill.S25.Seals.NestedSuspendAppendedOrderAndBudget | HeroKillS25SealRuntimeGatesTest.cpp:735 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart, TrySubmitResponse |
| HeroKill.S25.Seals.NumericDistanceTargetCountAndDiagnostics | HeroKillS25SealRuntimeGatesTest.cpp:443 | TryCancelActiveSkillIntent, TrySetActiveSkillIntent, TrySetSealSlot, TryStart |
| HeroKill.S25.Seals.PrecheckAppendedEffectsAndTimings | HeroKillS25SealRuntimeGatesTest.cpp:15 | TrySetActiveSkillIntent, TrySetSealSlot, TryStart, TrySubmitResponse |
| HeroKill.S25.Seals.QuotaCostConditionAndSubEffectEdges | HeroKillS25CrossSourceAndSwapTest.cpp:578 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TrySetSealSlot, TryStart |
| HeroKill.S25.Seals.RealStrikeMandatoryCostIsolation | HeroKillS25SealRuntimeGatesTest.cpp:579 | TryCommitPlayIntent, TryEndPlay, TrySetPlayIntent, TryStart, TrySubmitResponse |
| HeroKill.S26.Loadout.ManifestSealsConflictsAndCombos | HeroKillS26LoadoutValidationAndManifestTest.cpp:180 | TryStart |
| HeroKill.S26.Loadout.StaleStaticDataSlotDiagnostics | HeroKillS26LoadoutValidationAndManifestTest.cpp:91 | 结构或间接调用 |
| HeroKill.S26.Storage.ActiveClientHigherVersionAndResetGuards | HeroKillS26StorageEdgeAndFaultTest.cpp:136 | 结构或间接调用 |
| HeroKill.S26.Storage.BackupConsistencyAndMidTxRollback | HeroKillS26StorageEdgeAndFaultTest.cpp:395 | 结构或间接调用 |
| HeroKill.S26.Storage.BackupTargetReadFailure | HeroKillS26StorageEdgeAndFaultTest.cpp:872 | 结构或间接调用 |
| HeroKill.S26.Storage.CorruptRecoveryAndNoBackupPrompt | HeroKillS26StorageAndRecoveryTest.cpp:336 | 结构或间接调用 |
| HeroKill.S26.Storage.LatestBackupUnavailable | HeroKillS26StorageEdgeAndFaultTest.cpp:797 | 结构或间接调用 |
| HeroKill.S26.Storage.LockAclAndCorruptClassification | HeroKillS26StorageEdgeAndFaultTest.cpp:683 | 结构或间接调用 |
| HeroKill.S26.Storage.SchemaRestartAndConstraints | HeroKillS26StorageAndRecoveryTest.cpp:78 | 结构或间接调用 |
| HeroKill.S26.Storage.UnwritableLockRetryAndHigherVersion | HeroKillS26StorageAndRecoveryTest.cpp:179 | 结构或间接调用 |
| HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement | HeroKillS27EconomyAndSettlementTest.cpp:19 | 结构或间接调用 |
| HeroKill.S27.Loadout.DualModeSingleHeroConsistency | HeroKillS27ProgressionAndMigrationTest.cpp:25 | TryStart |
| HeroKill.S27.Migration.PureV1ToV2AndV3Guard | HeroKillS27ProgressionAndMigrationTest.cpp:226 | 结构或间接调用 |
| HeroKill.S28.Multiplayer.RoundRotationB81B132B76AndHumanDeath | HeroKillS28MultiplayerCoreTest.cpp:507 | ScheduleSkipFullTurn, TryAdvancePhase, TryDiscardForTurn, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S28.Multiplayer.SevenSeatFullChainAndDistance | HeroKillS28MultiplayerCoreTest.cpp:141 | TryCommitActiveSkillIntent, TryDisable, TryRegister, TryRegisterWithAnchor, TrySetActiveSkillIntent, TryStart, TrySubmitResponse |
| HeroKill.S28A.Combat.NestedStrikeMarksTransferAndMultiTrick | HeroKillS28AResumeAndJudgmentTest.cpp:198 | TryStart, TrySubmitResponse |
| HeroKill.S28A.Judgment.FourStepCancelModifyArmorAndDelayed | HeroKillS28AResumeAndJudgmentTest.cpp:368 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S28A.Phases.SixPhaseSuspendAndResume | HeroKillS28AResumeAndJudgmentTest.cpp:556 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S28A.ReviewR1.NullifyRingJudgeLockAndDelayed | HeroKillS28ARegressionFixesTest.cpp:319 | TryAdvancePhase, TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S28A.ReviewR1.ParentResumeTransferMarksAndDuel | HeroKillS28ARegressionFixesTest.cpp:187 | TryEndPlay, TryStart, TrySubmitResponse |
| HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289 | HeroKillS28ARegressionFixesTest.cpp:479 | TryStart, TrySubmitResponse |
| HeroKill.S28A.ReviewR2.JudgeSourcesCancelOrderAndB132 | HeroKillS28ARegressionFixesTest.cpp:679 | TryAdvancePhase, TryStart, TrySubmitResponse |
| HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132 | HeroKillS28AReviewR3Test.cpp:423 | TryStart, TrySubmitResponse |
| HeroKill.S28A.ReviewR3.NestedDyingTerminalAndAfterDamageCounter | HeroKillS28AReviewR3Test.cpp:184 | TryStart, TrySubmitResponse |
| HeroKill.S28B.Observer.PindianGongxinHarvestSheshen | HeroKillS28BPaymentResponseTest.cpp:426 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart, TrySubmitResponse |
| HeroKill.S28B.Payment.UnifiedResponseAndSimulatedPay | HeroKillS28BPaymentResponseTest.cpp:258 | TryStart, TrySubmitResponse |
| HeroKill.S28B.Review.InteractionRetryAndOrder | HeroKillS28BReviewFixesTest.cpp:351 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart, TrySubmitResponse |
| HeroKill.S28B.Review.PaymentSimulatedTally | HeroKillS28BReviewFixesTest.cpp:225 | TryStart, TrySubmitResponse |
| HeroKill.S28B.Review.PindianLeakDyingOrder | HeroKillS28BReviewFixesTest.cpp:299 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart, TrySubmitResponse |
| HeroKill.S28B.Review.UnifiedResponseWindows | HeroKillS28BReviewFixesTest.cpp:265 | TryStart, TrySubmitResponse |
| HeroKill.S28B.ReviewR2.AcceptanceClassification | HeroKillS28BRound2FixesTest.cpp:378 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart, TrySubmitResponse |
| HeroKill.S28B.ReviewR2.FarewellTerminalAndSheshenRecycle | HeroKillS28BRound2FixesTest.cpp:289 | TryStart, TrySubmitResponse |
| HeroKill.S28B.ReviewR2.ResponseArmorConvertDuel | HeroKillS28BRound2FixesTest.cpp:226 | TryStart, TrySubmitResponse |
| HeroKill.S28B.ReviewR3.ArmorFailAndConvertColor | HeroKillS28BRound3FixesTest.cpp:223 | TryStart, TrySubmitResponse |
| HeroKill.S28B.ReviewR3.SheshenExhaustedNoFault | HeroKillS28BRound3FixesTest.cpp:268 | TryStart |
| HeroKill.S28B.ReviewR3.YuRenWolfMiaojiPayHp | HeroKillS28BRound3FixesTest.cpp:293 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart, TrySubmitResponse |
| HeroKill.S28B.ReviewR4.ArmorIndependentDodgeOpportunity | HeroKillS28BRound4FixesTest.cpp:216 | TryStart, TrySubmitResponse |
| HeroKill.S28B.ReviewR4.PayHpMiaojiImitateSettlement | HeroKillS28BRound4FixesTest.cpp:268 | TryCancelActiveSkillIntent, TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart |
| HeroKill.S28B.ReviewR5.ImitateRecordParamsAndNullify | HeroKillS28BRound5FixesTest.cpp:266 | TryCancelActiveSkillIntent, TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart |
| HeroKill.S28B.ReviewR6.UnifiedTrickSettlementAndRecord | HeroKillS28BRound6FixesTest.cpp:204 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart |
| HeroKill.S28B.ReviewR7.DelayedRecordExtendedMiaojiAndImitateTarget | HeroKillS28BRound7FixesTest.cpp:315 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart |
| HeroKill.S28B.ReviewR7.NullifySourceGuardAndNonTrickActiveRecord | HeroKillS28BRound7FixesTest.cpp:191 | TryCommitActiveSkillIntent, TrySetActiveSkillIntent, TryStart, TrySubmitResponse |
| HeroKill.S28B.ReviewR8.ArmorModeGuardAndNativeSourceClassification | HeroKillS28BRound8FixesTest.cpp:211 | TryStart, TrySubmitResponse |
| HeroKill.S28B.Trigger.EmptyHandDyingAndConvert | HeroKillS28BPaymentResponseTest.cpp:349 | TryStart, TrySubmitResponse |
| HeroKill.S28C01.01_01.CatalogCompletenessAndMissingDetection | HeroKillS28C01CatalogTest.cpp:59 | 结构或间接调用 |
| HeroKill.S28C01.01_02.DuplicateUnitAndDanglingReference | HeroKillS28C01CatalogTest.cpp:108 | 结构或间接调用 |
| HeroKill.S28C01.01_03.FourCategoriesDispatchResponsibility | HeroKillS28C01CatalogTest.cpp:126 | 结构或间接调用 |
| HeroKill.S28C01.01_04.UniqueWritePointNoResumeDuplicate | HeroKillS28C01CatalogTest.cpp:157 | 结构或间接调用 |
| HeroKill.S28C01.01_05.FourCardMoveRoutesHaveSingleOwner | HeroKillS28C01CatalogTest.cpp:174 | 结构或间接调用 |
| HeroKill.S28C01.01_06.HeroesSkillsAndMainSealGrantBaseline | HeroKillS28C01CatalogTest.cpp:196 | 结构或间接调用 |
| HeroKill.S28C01.01_07.SupportSealsElevenGroupsFiveStars | HeroKillS28C01CatalogTest.cpp:221 | 结构或间接调用 |
| HeroKill.S28C01.01_08.DeckThirtyKinds106CardsAndEquipBaseline | HeroKillS28C01CatalogTest.cpp:240 | 结构或间接调用 |
| HeroKill.S28C01.01_09.FixtureOnlyMomentsNotFormalDefinitions | HeroKillS28C01CatalogTest.cpp:269 | 结构或间接调用 |
| HeroKill.S28C01.01_10.AllMomentsHaveVerifyAndReverifyOwner | HeroKillS28C01CatalogTest.cpp:284 | 结构或间接调用 |
| HeroKill.S28C02.02_01.LegalSampleBuildAndImmutability | HeroKillS28C02EventModelTest.cpp:18 | 结构或间接调用 |
| HeroKill.S28C02.02_02.SourcelessLightningVsMissingAttackSource | HeroKillS28C02EventModelTest.cpp:45 | 结构或间接调用 |
| HeroKill.S28C02.02_03.TwoBackingConvertAndZeroBackingVirtual | HeroKillS28C02EventModelTest.cpp:70 | 结构或间接调用 |
| HeroKill.S28C02.02_04.RejectDuplicateEntityBadOwnerAndNegativeHeal | HeroKillS28C02EventModelTest.cpp:96 | 结构或间接调用 |
| HeroKill.S28C02.02_05.DrawTwoOneBatchVsTwoDrawOneBatches | HeroKillS28C02EventModelTest.cpp:128 | 结构或间接调用 |
| HeroKill.S28C02.02_06.TwoPointDamageSharedDamageIdProjections | HeroKillS28C02EventModelTest.cpp:150 | 结构或间接调用 |
| HeroKill.S28C02.02_07.OverlappingTargetsKeepDistinctTargetItemIds | HeroKillS28C02EventModelTest.cpp:176 | 结构或间接调用 |
| HeroKill.S28C02.02_08.LegacyTimingAndTestFactBoundary | HeroKillS28C02EventModelTest.cpp:193 | 结构或间接调用 |
| HeroKill.S28C02.02_09.ValueStabilityAfterContainerRelease | HeroKillS28C02EventModelTest.cpp:222 | 结构或间接调用 |
| HeroKill.S28C02.02_10.ObserverMaskedProjectionZeroLeak | HeroKillS28C02EventModelTest.cpp:243 | 结构或间接调用 |
| HeroKill.S28C02.02_11.ThreeWaySeparationSelfTargetOnOtherDamage | HeroKillS28C02EventModelTest.cpp:263 | 结构或间接调用 |
| HeroKill.S28C02.02_12.SourcelessDeferredTargetAndSameSeatDedup | HeroKillS28C02EventModelTest.cpp:281 | 结构或间接调用 |
| HeroKill.S28C03.03_01.SevenSeatRemoteListenerNoFactionFilter | HeroKillS28C03SourceRegistryTest.cpp:40 | TryRegisterSource |
| HeroKill.S28C03.03_02.FiveSourceCategoriesDistinguishable | HeroKillS28C03SourceRegistryTest.cpp:61 | TryRegisterSource |
| HeroKill.S28C03.03_03.SameSkillDifferentOwnersIndependent | HeroKillS28C03SourceRegistryTest.cpp:86 | TryRegisterSource |
| HeroKill.S28C03.03_04.RejectDuplicateAndBadAnchorZeroMutation | HeroKillS28C03SourceRegistryTest.cpp:100 | TryRegisterSource, TryReplaceAnchorSource |
| HeroKill.S28C03.03_05.MergeTwoContributorsDeactivateOnlyOnLast | HeroKillS28C03SourceRegistryTest.cpp:184 | TryRegisterSource, TryRemoveContributor |
| HeroKill.S28C03.03_06.SlotReplaceGenerationNoRetroactiveMatch | HeroKillS28C03SourceRegistryTest.cpp:204 | TryRegisterSource, TryReplaceAnchorSource |
| HeroKill.S28C03.03_07.DeadSeatDeathExclusiveVsNormalListener | HeroKillS28C03SourceRegistryTest.cpp:232 | TryRegisterSource |
| HeroKill.S28C03.03_08.MultiDisableTokensAndDedup | HeroKillS28C03SourceRegistryTest.cpp:279 | TryAddDisableToken, TryRegisterSource, TryRemoveDisableToken |
| HeroKill.S28C03.03_09.NonEventChannelsNeverAutoQueue | HeroKillS28C03SourceRegistryTest.cpp:301 | TryRegisterSource |
| HeroKill.S28C03.03_10.MainCollectorMatchesReferenceFullScan | HeroKillS28C03SourceRegistryTest.cpp:324 | TryRegisterSource |
| HeroKill.S28C03.03_11.SevenSeatSixHurtsTwoRemoteFourSelfTarget | HeroKillS28C03SourceRegistryTest.cpp:363 | TryRegisterSource |
| HeroKill.S28C03.03_12.TransferredDamageAndSourcelessFilter | HeroKillS28C03SourceRegistryTest.cpp:388 | TryRegisterSource |
| HeroKill.S28C03.03_13.DoubleDisableDeathSnapshotOnceAndNewEquipNoRetro | HeroKillS28C03SourceRegistryTest.cpp:422 | SubmitDecision, TestOnly_MarkSeatDeadNonTerminal, TestOnly_RegisterMidMatchSource, TestOnly_SubmitControlledRootFact, TryAddDisableToken, TryRegisterSource, TryRemoveDisableToken, TryStartWithTestPrivilege |
| HeroKill.S28C04.04_01.CounterclockwiseAcrossZero | HeroKillS28C04WindowSchedulerTest.cpp:81 | 结构或间接调用 |
| HeroKill.S28C04.04_02.FrontSeatOptionalBeforeRearSeatMandatory | HeroKillS28C04WindowSchedulerTest.cpp:96 | 结构或间接调用 |
| HeroKill.S28C04.04_03.TwoMandatoryStableAndTwoOptionalOwnerChoice | HeroKillS28C04WindowSchedulerTest.cpp:111 | TryApplyOwnerOrderChoice |
| HeroKill.S28C04.04_04.SpecialStartAndDepOverrideAndCycleReject | HeroKillS28C04WindowSchedulerTest.cpp:149 | 结构或间接调用 |
| HeroKill.S28C04.04_05.TransientCostShortageRecheckedAfterEarlierSupply | HeroKillS28C04WindowSchedulerTest.cpp:170 | SubmitDecision, TestOnly_MoveCard, TestOnly_SubmitControlledRootFact, TrySelectNextExecutable, TryStartWithTestPrivilege |
| HeroKill.S28C04.04_06.LostCardOrEquipInvalidatesSuccessorZeroCost | HeroKillS28C04WindowSchedulerTest.cpp:277 | SubmitDecision, TestOnly_MarkSeatDeadNonTerminal, TestOnly_SetBehaviorCondition, TestOnly_SubmitControlledRootFact, TrySelectNextExecutable, TryStartWithTestPrivilege |
| HeroKill.S28C04.04_07.SingleDeclineAllowsOwnOtherOptions | HeroKillS28C04WindowSchedulerTest.cpp:342 | SubmitDecision, TestOnly_SubmitControlledRootFact, TrySelectNextExecutable, TryStartWithTestPrivilege |
| HeroKill.S28C04.04_08.PaymentCancelScopeAndMandatoryReject | HeroKillS28C04WindowSchedulerTest.cpp:390 | TryCancelAfterEnteringPayment, TrySelectNextExecutable |
| HeroKill.S28C04.04_09.SameOpportunityDedupAndNewFactReentry | HeroKillS28C04WindowSchedulerTest.cpp:417 | 结构或间接调用 |
| HeroKill.S28C04.04_10.ZeroCandidatesCleanCloseNoBusyLoop | HeroKillS28C04WindowSchedulerTest.cpp:435 | TrySelectNextExecutable |
| HeroKill.S28C04.04_11.RearHighPrioMandatoryVsFrontLowPrioOptionalAndSpecialDep | HeroKillS28C04WindowSchedulerTest.cpp:446 | 结构或间接调用 |
| HeroKill.S28C04.04_12.S19MigrationTableForwardAndReverse | HeroKillS28C04WindowSchedulerTest.cpp:467 | 结构或间接调用 |
| HeroKill.S28C04.04_13.DeclineAndCancelIdempotentOnReentry | HeroKillS28C04WindowSchedulerTest.cpp:498 | TryCancelAfterEnteringPayment |
| HeroKill.S28C04.04_14.ThirdPartySelfAndDeferredTargetPreservesFactVictim | HeroKillS28C04WindowSchedulerTest.cpp:517 | TryRegisterSource |
| HeroKill.S28C05.05_01.GrandchildExitsBeforeSecondActionAndSibling | HeroKillS28C05ControlledNestingA_Test.cpp:81 | TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_02.FiveAndTenLevelNestingWithTwoSuspends | HeroKillS28C05ControlledNestingA_Test.cpp:118 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_03.OnlyTopOfStackOpenRequestAnswerable | HeroKillS28C05ControlledNestingA_Test.cpp:162 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_04.RejectWrongIdentityAndTokenKeepOpenRequest | HeroKillS28C05ControlledNestingA_Test.cpp:189 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_05.PreCommitRetryableVsPostCommitNoReplay | HeroKillS28C05ControlledNestingA_Test.cpp:224 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_06.DuplicateChildResultDeliveryRejected | HeroKillS28C05ControlledNestingA_Test.cpp:247 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryDeliverChildResult, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_07.AdjacentFactsReenterSameSource | HeroKillS28C05ControlledNestingA_Test.cpp:305 | TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_08.SourceDeathStopsFollowupAndTerminalZeroRequests | HeroKillS28C05ControlledNestingA_Test.cpp:322 | SubmitDecision, TestOnly_ForceTerminal, TestOnly_MarkSeatDeadNonTerminal, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_09.BudgetExactFitVsMinusOneFaultsWithDiagnostic | HeroKillS28C05ControlledNestingA_Test.cpp:350 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_10.CrossWaitLoopConsumesRootBudgetNoOverflow | HeroKillS28C05ControlledNestingA_Test.cpp:387 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_11.StateOwnershipAuditAndParallelPhaseRejected | HeroKillS28C05ControlledNestingA_Test.cpp:413 | TestOnly_StartTypedRootFrame, TestOnly_TryParallelPhaseAdvance, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_12.ParentOrderPreservedAcrossChildQueueInit | HeroKillS28C05ControlledNestingA_Test.cpp:425 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_13.ParentCancelDoesNotLeakToChildAndRestoresOnReturn | HeroKillS28C05ControlledNestingA_Test.cpp:453 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_14.FirstMainEffectYieldsAndResumesSecondOnce | HeroKillS28C05ControlledNestingA_Test.cpp:489 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_15.LastMainAndFirstAppendedSuspendAndResumeInOrder | HeroKillS28C05ControlledNestingA_Test.cpp:516 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_16.CrossTypeFramesStrikeWindowJudgmentWindow | HeroKillS28C05ControlledNestingB_Test.cpp:80 | SubmitDecision, TestOnly_StartTypedRootFrame, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_17.UnknownFrameNoProgressStallAndGenericCompat | HeroKillS28C05ControlledNestingB_Test.cpp:115 | SubmitDecision, TestOnly_StartTypedRootFrame, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_18.SameRequestKindIsolatedByFrameKind | HeroKillS28C05ControlledNestingB_Test.cpp:141 | SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_19.RealtimeCardSelectRebuildAndLeaveReturnTokenRefresh | HeroKillS28C05ControlledNestingB_Test.cpp:177 | TestOnly_MoveCard, TestOnly_StartCardSelectFrame, TestOnly_TryYieldWithChildFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_20.EmptiedPoolLawfulClosureZeroEmptyRequest | HeroKillS28C05ControlledNestingB_Test.cpp:208 | TestOnly_MoveCard, TestOnly_StartCardSelectFrame, TestOnly_TryYieldWithChildFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_21.YieldAuthorizationAndCrossSeqTokenRejection | HeroKillS28C05ControlledNestingB_Test.cpp:224 | SubmitDecision, TestOnly_StartCardSelectFrame, TestOnly_TryYieldWithChildFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_22.AllTwelveFrameKindsTerminalCleanupZeroDeathClear | HeroKillS28C05ControlledNestingB_Test.cpp:263 | TestOnly_ForceTerminal, TestOnly_StartCardSelectFrame, TestOnly_StartTypedRootFrame, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_23.NonTerminalSourceDeathB76VsExplicitB289Exception | HeroKillS28C05ControlledNestingB_Test.cpp:305 | SubmitDecision, TestOnly_MarkSeatDeadNonTerminal, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_24.MultiProjectionZeroExtraBudgetAndSubPackageOneSlot | HeroKillS28C05ControlledNestingB_Test.cpp:335 | Advance, SubmitDecision, TryStart |
| HeroKill.S28C05.05_25.RemoveMidSubscriptionDropsDescendantsAndDeterministicTrace | HeroKillS28C05ControlledNestingB_Test.cpp:365 | TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C05.05_26.FullRejectionOfReservedTestHandlersAcrossJsonAndCore | HeroKillS28C05ControlledNestingB_Test.cpp:407 | TryRegisterSource, TryStart |
| HeroKill.S28C05.05_27.S21TriggerTimingTerminalConstraintPreserved | HeroKillS28C05ControlledNestingB_Test.cpp:480 | TryStart |
| HeroKill.S28C05.05_28.ManualWaitsVsContinuousInputTraceEquivalent | HeroKillS28C05ControlledNestingB_Test.cpp:525 | Advance, SubmitDecision, TestOnly_SubmitControlledRootFact, TryStartWithTestPrivilege |
| HeroKill.S28C06.06_01.FourLogicalRoutesAndSettlementFinishNoDiscard | HeroKillS28C06CardMoveTest.cpp:59 | TryCommitMoveBatch, TryStart |
| HeroKill.S28C06.06_02.TwoBackingConvertAndDuplicateRejected | HeroKillS28C06CardMoveTest.cpp:118 | TryCommitMoveBatch, TryStart |
| HeroKill.S28C06.06_03.DualSeatEmptyHandAndPersistentZero | HeroKillS28C06CardMoveTest.cpp:189 | TryCommitMoveBatch, TryStart |
| HeroKill.S28C06.06_04.ExcludedEmptyHandReasonsZeroLuckyDraw | HeroKillS28C06CardMoveTest.cpp:225 | TryCommitMoveBatch, TryStart |
| HeroKill.S28C06.06_05.BatchDiscardTwoVsSequentialDiscardTwo | HeroKillS28C06CardMoveTest.cpp:292 | SubmitDecision, TryCommitMoveBatch, TryStart, TryStartSequentialDiscard |
| HeroKill.S28C06.06_06.EquipReplaceUninstallAndJudgmentTake | HeroKillS28C06CardMoveTest.cpp:361 | TestOnly_MoveCardsDirect, TryAddDelayedBinding, TryCommitMoveBatch, TryStart |
| HeroKill.S28C06.06_07.DrawStealGiftJudgmentTakeAcquireVsDraw | HeroKillS28C06CardMoveTest.cpp:440 | TestOnly_MoveCardsDirect, TryCommitDraw, TryCommitMoveBatch, TryStart |
| HeroKill.S28C06.06_08.TwoClaimantsSameDiscardedCard | HeroKillS28C06CardMoveTest.cpp:482 | TryCommitMoveBatch, TryStart |
| HeroKill.S28C06.06_09.SingleHandDiscardEmptyVsRefillTwo | HeroKillS28C06CardMoveTest.cpp:515 | SubmitDecision, TryStart, TryStartSequentialDiscard |
| HeroKill.S28C06.06_10.SecondDiscardSuspendsAndDrawsNoThirdPrompt | HeroKillS28C06CardMoveTest.cpp:559 | SubmitDecision, TryStart, TryStartSequentialDiscard |
| HeroKill.S28C06.06_11.BlindAndPublicMixedSelectionConservation | HeroKillS28C06CardMoveTest.cpp:592 | SubmitDecision, TestOnly_MoveCardsDirect, TryStart, TryStartSequentialDiscard |
| HeroKill.S28C07.07_01.BadConfigNoEmitAndValidFirstSeat | HeroKillS28C07TurnAndDrawTest.cpp:60 | TryStart |
| HeroKill.S28C07.07_02.OpeningListenSuspendNoPrematureRound | HeroKillS28C07TurnAndDrawTest.cpp:81 | SubmitDecision, TryStart |
| HeroKill.S28C07.07_03.SixPhasesFullRoundOnceEach | HeroKillS28C07TurnAndDrawTest.cpp:110 | TryAdvancePhase, TryEndPlay, TryStart |
| HeroKill.S28C07.07_04.NormalDrawAndDirectDrawNoDupD05 | HeroKillS28C07TurnAndDrawTest.cpp:140 | TryAdvancePhase, TryCommitDraw, TryStart |
| HeroKill.S28C07.07_05.DrawReplaceMutexCancelledNoFallback | HeroKillS28C07TurnAndDrawTest.cpp:166 | SubmitDecision, TryAdvancePhase, TryStart |
| HeroKill.S28C07.07_06.NormalDrawDeltaAndIndependentExtraDraw | HeroKillS28C07TurnAndDrawTest.cpp:206 | TryAdvancePhase, TryCommitDraw, TryStart |
| HeroKill.S28C07.07_07.CrossRecycleSingleBatchAndDualEmptyNoDebt | HeroKillS28C07TurnAndDrawTest.cpp:239 | TestOnly_MoveCardsDirect, TryCommitDraw, TryStart |
| HeroKill.S28C07.07_08.DirectAssignHarvestPoolAndNormalHand | HeroKillS28C07TurnAndDrawTest.cpp:291 | TryCommitDraw, TryStart |
| HeroKill.S28C07.07_09.DiscardPhaseEmptyThenEndDrawThree | HeroKillS28C07TurnAndDrawTest.cpp:330 | TryAdvancePhase, TryDiscardForTurn, TryEndPlay, TryStart |
| HeroKill.S28C07.07_10.SkipPhaseAndSkipFullTurnSemantics | HeroKillS28C07TurnAndDrawTest.cpp:370 | ScheduleSkipFullTurn, ScheduleSkipPhase, TestOnly_MoveCardsDirect, TryAddDelayedBinding, TryAddStatus, TryAdvancePhase, TryStart |
| HeroKill.S28C07.07_11.TurnOwnerNonTerminalDeathB132 | HeroKillS28C07TurnAndDrawTest.cpp:411 | SubmitDecision, TryAddStatus, TryAdvancePhase, TryMarkSeatDead, TrySetPlayIntent, TryStart |
| HeroKill.S28C08.01.ActiveVsDuelResponseStrikeQuota | HeroKillS28C08StrikeDefenseTest.cpp:54 | TryBeginStrike, TryStart |
| HeroKill.S28C08.02.SelfPayTallyOrHorseRejectedZeroMove | HeroKillS28C08StrikeDefenseTest.cpp:88 | TestOnly_MoveCardDirect, TryBeginStrike, TryStart |
| HeroKill.S28C08.03.LastHandMultiTargetEmptyDrawKeepsTargets | HeroKillS28C08StrikeDefenseTest.cpp:123 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C08.04.MenShenOverlapChenYuRecalcAndBaoTouSnapshot | HeroKillS28C08StrikeDefenseTest.cpp:168 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C08.05.ForceHitPrecisionAndColorlessShieldSkip | HeroKillS28C08StrikeDefenseTest.cpp:210 | TryBeginStrike, TryStart |
| HeroKill.S28C08.06.ShieldNegateNoFollowupAndYuChangOnlyBlocksArmor | HeroKillS28C08StrikeDefenseTest.cpp:246 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C08.07.DoubleDodgeFirstEmptiesAndDrawsForSecond | HeroKillS28C08StrikeDefenseTest.cpp:277 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C08.08.ArmorJudgeFailThenHandDodgeNextNeedRedJudge | HeroKillS28C08StrikeDefenseTest.cpp:320 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C08.09.ThreeAxeZeroOneTwoDodgeAndShield | HeroKillS28C08StrikeDefenseTest.cpp:379 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C08.10.FullDodgeFollowupVsForceHitSameAttack | HeroKillS28C08StrikeDefenseTest.cpp:413 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C08.11.PreventDamageDeclineVsConfirmedNoCancel | HeroKillS28C08StrikeDefenseTest.cpp:457 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C08.12.FirstTargetKillsAttackerStopsRestAndN2Cleanup | HeroKillS28C08StrikeDefenseTest.cpp:499 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C09.01.SingleTwoPointDamageProjectionsAndSharedDamageId | HeroKillS28C09DamageDyingTest.cpp:54 | TryBeginDamage, TryStart |
| HeroKill.S28C09.02.ZeroPreventLosePayAndDamageCategoryCasesAE | HeroKillS28C09DamageDyingTest.cpp:87 | SubmitDecision, TestOnly_SetSeatHp, TryBeginDamage, TryLoseHp, TryPayHp, TryStart |
| HeroKill.S28C09.03.ChainedDamageTransferAndReturnSingleBonus | HeroKillS28C09DamageDyingTest.cpp:196 | SubmitDecision, TryBeginDamage, TryStart |
| HeroKill.S28C09.04.SourcelessThunderAndSelfDamageB274 | HeroKillS28C09DamageDyingTest.cpp:222 | TryBeginDamage, TryStart |
| HeroKill.S28C09.05.MinusTwoHpRecoversStepByStepUntilPositive | HeroKillS28C09DamageDyingTest.cpp:255 | SubmitDecision, TestOnly_SetSeatHp, TryBeginDamage, TryStart |
| HeroKill.S28C09.06.B81SecondRoundReasksDeclinerThenDiesOnce | HeroKillS28C09DamageDyingTest.cpp:289 | SubmitDecision, TestOnly_SetSeatHp, TryBeginDamage, TryStart |
| HeroKill.S28C09.07.FarewellAndLvZhiPoisonKillInterruptRescue | HeroKillS28C09DamageDyingTest.cpp:325 | SubmitDecision, TestOnly_SetSeatHp, TryBeginDamage, TryStart |
| HeroKill.S28C09.08.NonTerminalSpecialTransferVsHumanTerminalAbort | HeroKillS28C09DamageDyingTest.cpp:377 | SubmitDecision, TestOnly_SetSeatHp, TestOnly_SetSeatSpecialDeathTransfer, TryBeginDamage, TryStart |
| HeroKill.S28C09.09.B76CounterDeathStopVsB289Exempt | HeroKillS28C09DamageDyingTest.cpp:424 | TryBeginStrike, TryStart |
| HeroKill.S28C09.10.PostRescueByPointRemainingBaseAndMissingHp | HeroKillS28C09DamageDyingTest.cpp:443 | SubmitDecision, TestOnly_SetSeatHp, TryBeginDamage, TryStart |
| HeroKill.S28C09.11.FullHpRejectReviveOnceAndDuplicateAliveZeroFact | HeroKillS28C09DamageDyingTest.cpp:477 | TestOnly_SetSeatAliveTransition, TryRecoverHp, TryStart |
| HeroKill.S28C09.12.BystanderSuspendsParentNoDoubleDamage | HeroKillS28C09DamageDyingTest.cpp:494 | SubmitDecision, TryBeginStrike, TryStart |
| HeroKill.S28C10.01.BeforeCancelKeepsDelayedAndEmptyDeckB112 | HeroKillS28C10JudgeNullifyTrickTest.cpp:54 | SubmitDecision, TryBeginDelayedJudgmentPhase, TryBeginJudgment, TryPlaceDelayedTrick, TryStart |
| HeroKill.S28C10.02.TwoConsecutiveJudgeModifiersSeeLatestCard | HeroKillS28C10JudgeNullifyTrickTest.cpp:106 | SubmitDecision, TryBeginJudgment, TryStart |
| HeroKill.S28C10.03.JudgeModifyDiscardSubtreeBlocksNextModifier | HeroKillS28C10JudgeNullifyTrickTest.cpp:148 | SubmitDecision, TryBeginJudgment, TryStart |
| HeroKill.S28C10.04.DelayedSameNameRejectAndLifoOrder | HeroKillS28C10JudgeNullifyTrickTest.cpp:200 | TryBeginDelayedJudgmentPhase, TryPlaceDelayedTrick, TryStart |
| HeroKill.S28C10.05.ThunderWrapAroundNoInfiniteLoop | HeroKillS28C10JudgeNullifyTrickTest.cpp:234 | TryBeginDelayedJudgmentPhase, TryPlaceDelayedTrick, TryStart |
| HeroKill.S28C10.06.ZeroToThreeLayerNullifyParityAndTargetIsolation | HeroKillS28C10JudgeNullifyTrickTest.cpp:259 | SubmitDecision, TryBeginTrick, TryStart |
| HeroKill.S28C10.07.PreviousLayerDeclinerReentersAndOldSeqRejected | HeroKillS28C10JudgeNullifyTrickTest.cpp:308 | SubmitDecision, TryBeginTrick, TryStart |
| HeroKill.S28C10.08.ImmuneRewriteAndUnnullifiableDuel | HeroKillS28C10JudgeNullifyTrickTest.cpp:346 | TryBeginTrick, TryStart |
| HeroKill.S28C10.09.DuelDoubleSlashShortfallAndCollateralEmbedWait | HeroKillS28C10JudgeNullifyTrickTest.cpp:375 | SubmitDecision, TestOnly_MoveCardDirect, TryBeginTrick, TryStart |
| HeroKill.S28C10.10.HarvestPriorityPoolAndSingleRemainderCleanup | HeroKillS28C10JudgeNullifyTrickTest.cpp:431 | SubmitDecision, TryBeginTrick, TryStart |
| HeroKill.S28C10.11.PindianTieNoWinnerAndGongxinLethalCleanup | HeroKillS28C10JudgeNullifyTrickTest.cpp:465 | SubmitDecision, TestOnly_SetSeatHp, TryBeginSpecialInteraction, TryStart |
| HeroKill.S28C10.12.DirectAssignTwoSeatsNoRelayAndNoEmptyHand | HeroKillS28C10JudgeNullifyTrickTest.cpp:525 | TryBeginSpecialInteraction, TryStart |
