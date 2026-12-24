# M4 正式 53 项逐名有效断言清单

本表严格按 `PlanDocs/HK-CORE-007/VALIDATION.md:63` 的 M4 分类计数，正式集合为 5+1+4+6+3+14+8+12=53 项。S20/S21 的交叉承接、M3 的支付/阶段项和 M5 的观察者/多来源边界保留在既有台账与历史交叉表中，但不重复计入本表。每行均给出旧 `fullTestPath`、新内核真实入口、有效断言和当前报告锚点；聚合测试只作为入口，不能替代行级断言。

| # | 原 `fullTestPath` | 新内核真实入口 | 有效断言 |
| ---: | :--- | :--- | :--- |
| 31 | `HeroKill.S12.Rules.TargetAndDistanceBounds` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B` | 4 席环距离、攻击射程越界拒绝与合法命中结果 |
| 32 | `HeroKill.S12.Strike.DefenseNegatesAndPassDamages` | `HeroKillM4MigrationRegressionTest.cpp` / `S12ToS22` | 真实出杀、交闪抵消、放弃后命中及目标血量变化 |
| 33 | `HeroKill.S13.Damage.SourceThenTargetAndZeroSkipsAfter` | `HeroKillS28C09DamageDyingTest.cpp` / `09.01`、`09.02` | 伤害源后时刻先于目标后时刻，零伤跳过后续效果 |
| 34 | `HeroKill.S13.Dying.MultiRescueContinuesAndDeathSettlesOnce` | `HeroKillS28C09DamageDyingTest.cpp` / `09.05`、`09.06` | 连续求药、恢复父帧、无人救回只结算一次死亡 |
| 35 | `HeroKill.S13.Vitality.RecoverClampedAndFullRejected` | `HeroKillM4MigrationRegressionTest.cpp` / `S12ToS22`、`HeroKillS28C09DamageDyingTest.cpp:09.11` | 回复按缺口截断，满血回复拒绝且数值不变 |
| 37 | `HeroKill.S14.Trick.NullifySkipsAndDeadTargetSkipped` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` / `10.06`、`HeroKillM4ReviewHardeningTest.cpp` / B76 | 无懈跳过效果，死亡目标不再结算群攻后续 |
| 39 | `HeroKill.S15.Benchmark.NonTriggerDemoCards` | `HeroKillM4MigrationRegressionTest.cpp` / `S12ToS22`、`S12ToS19B` | 十示范牌非触发路径不误造监听窗或副作用 |
| 40 | `HeroKill.S15.Delayed.SettlesOnceOnJudgmentPhase` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`、`HeroKillS28C10JudgeNullifyTrickTest.cpp:10.04` | 延时牌仅在判定阶段结算一次并正确移除 |
| 41 | `HeroKill.S15.Equipment.SlotReplaceDoesNotStack` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B` | 同槽装备替换后射程为新值，不叠加旧值 |
| 42 | `HeroKill.S15.Judgment.SuccessFailAndNoCard` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` / `10.01` | 判定成功、失败、牌堆双空 B112 三分支结果 |
| 54 | `HeroKill.S19A.Dying.TrickRescueRestoresParentAndDeathOnce` | `HeroKillM4MigrationRegressionTest.cpp` / `M2D03`、`HeroKillS28C09DamageDyingTest.cpp:09.06` | 锦囊致濒死求药后恢复父帧，死亡确认不重复 |
| 55 | `HeroKill.S19A.Equipment.RealtimeDerivationAcrossAllMutations` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`、`HeroKillS28C08StrikeDefenseTest.cpp:08.02` | 装备移入、替换、移出后距离/属性实时派生 |
| 58 | `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` / `10.02`、`10.03`、`10.05` | 判定优先级、回收隔离和边界牌堆行为 |
| 59 | `HeroKill.S19A.R2.DelayedPredicatePrecheckAndPhaseFaultSeal` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`、`HeroKillM4ReviewHardeningTest.cpp` / 六阶段测试 | 延时前置条件拒绝零副作用，阶段故障封口 |
| 60 | `HeroKill.S19A.R2.JudgmentBudgetLifecycleAndDiagnostics` | `HeroKillM4ReviewHardeningTest.cpp` / `BudgetJ04`、`HeroKillS28C10JudgeNullifyTrickTest.cpp:10.01～03` | 判定根预算预留、消费、诊断根/父/事件顺序 |
| 63 | `HeroKill.S19A.R3.RecoverRequiresEnabledHealDefinition` | `HeroKillM4ReviewR8Test.cpp` / `NoPeachDefinition`、`HeroKillM4ReviewR7Test.cpp` / `ActivePeachAndEnabledHealDef`、`HeroKillS28C09DamageDyingTest.cpp:09.05/11` | 空定义表兼容开局但主动桃拒绝；缺失/禁用/Heal=0/非回复/缺失ID/满血/他人目标写前拒绝且血、牌区、弃牌、移牌序号、请求/根、事实、预算、输入诊断与三路随机流全守恒 |
| 66 | `HeroKill.S19B.Dispatcher.AllTenDemoCardsAndNullify` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`、`S22DemoCards` | 十示范牌逐牌真实派发，含弃取、无懈与结算归属 |
| 67 | `HeroKill.S19B.Dispatcher.DataDrivenParamConsumption` | `HeroKillM4ReviewR6Test.cpp` / `DataDrivenCardParams`、`HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`（4b） | 局内 `CardEffectParamsByCardId` 真实变动 `Damage(1->2)`、`DrawCount(2->3)`、`AttackRange(1->2)` 与防自报冲突拒绝 |
| 68 | `HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases` | `HeroKillM4ReviewR8Test.cpp` / `SelectCardAndDefBoundaries`、`HeroKillM4ReviewR7Test.cpp` / `BadDiscardCount`、`HeroKillM4ReviewR6Test.cpp` / `DataDrivenCardParams`（D）、`HeroKillS28C09DamageDyingTest.cpp` / `09.05/07/10` | 主动闪/禁用/缺失定义拒、弃取 `DiscardCount!=1` 拒、`Heal=0/2/5` 救援边界、同请求错响应席/公开装备离区/暗手牌首槽离区旧令牌拒（原序号与诊断历史守恒）及另一有效令牌继续收尾 |
| 97 | `HeroKill.S22.CARD_DEMO_DELAY_SKIP.LegalIllegalSettlement` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`、`HeroKillS28C10JudgeNullifyTrickTest.cpp:10.04` | 延时牌合法落置、非法重复落置和结算归属 |
| 98 | `HeroKill.S22.CARD_DEMO_DISCARD_ONE.LegalIllegalSettlement` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`、`HeroKillM4ReviewR4Test.cpp:CardIdentity`、`HeroKillM4ReviewR5Test.cpp:DiscardSelf` | 釜底抽薪仅可指定一名其他存活目标弃 1 张，自指/自报改量/身份替换均零副作用拒绝，普通牌不可绕过无懈 |
| 99 | `HeroKill.S22.CARD_DEMO_DODGE.LegalIllegalSettlement` | `HeroKillM4MigrationRegressionTest.cpp` / `S12ToS22`、`HeroKillS28C08StrikeDefenseTest.cpp:08.07` | 原生闪、非法响应和响应牌实体消费边界 |
| 100 | `HeroKill.S22.CARD_DEMO_DRAW_TWO.LegalIllegalSettlement` | `HeroKillM4MigrationRegressionTest.cpp` / `S12ToS22`、`HeroKillM4ReviewR4Test.cpp:DrawTarget` | 无中生有仅能行动席自摸两张，其他目标/张数拒绝且留手 |
| 101 | `HeroKill.S22.CARD_DEMO_EQUIP_MOUNT_MINUS.LegalIllegalSettlement` | `HeroKillS28C08StrikeDefenseTest.cpp` / `08.02`、`HeroKillM4FullMigration53Test.cpp` / `S12ToS19B` | 防御/进攻坐骑装备合法安装、替换和距离即时变化 |
| 102 | `HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.LegalIllegalSettlement` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`、`HeroKillS28C08StrikeDefenseTest.cpp:08.10` | 武器入场触发真实监听，非法槽位/重复安装拒绝 |
| 103 | `HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.ReplaceAndFollowup` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`、`HeroKillS28C08StrikeDefenseTest.cpp:08.10` | 武器替换后后续攻击沿新装备值继续结算 |
| 104 | `HeroKill.S22.CARD_DEMO_JUDGMENT_DRAW.LegalIllegalSettlement` | `HeroKillM4ReviewR8Test.cpp` / `JudgmentResumeCleanup`、`HeroKillM4ReviewR7Test.cpp` / `JudgmentDrawDemoCard`、`HeroKillS28C10JudgeNullifyTrickTest.cpp` / `10.01～03`、`HeroKillM4ReviewHardeningTest.cpp:JudgmentTakeDecline` | `TryPlayJudgmentDrawCard` 真实消费实体产 `C03`、非法目标拒绝、支付 M07 与改判挂起恢复同根续点、红判按牌序摸两张 vs 黑判零摸、用牌实体唯一去向入弃牌堆 |
| 105 | `HeroKill.S22.CARD_DEMO_PEACH.LegalIllegalSettlement` | `HeroKillM4ReviewR8Test.cpp` / `PeachPaymentOrder`、`HeroKillM4ReviewR7Test.cpp` / `ActivePeachAndEnabledHealDef`、`HeroKillS28C09DamageDyingTest.cpp:09.05/11` | `TryPlayPeachCard` 强校验启用回复定义、B74 末手支付 M07 挂起保留原血与结算区底牌、恢复后回血待 H15 子窗结清唯一入弃牌堆、终局中止清理 |
| 106 | `HeroKill.S22.CARD_DEMO_STEAL_ONE.LegalIllegalSettlement` | `HeroKillM4FullMigration53Test.cpp` / `S12ToS19B`（4/4b） | 探囊取物仅可指定距离 ≤1 的一名其他目标偷 1 张（含 -1 进攻马实时重算），超距/自报改量拒绝，令牌转入行动席 |
| 107 | `HeroKill.S22.CARD_DEMO_STRIKE.LegalIllegalSettlement` | `HeroKillM4MigrationRegressionTest.cpp` / `S12ToS22`、`HeroKillS28C08StrikeDefenseTest.cpp:08.01` | 示范杀牌真实出杀、响应、伤害与牌区归属 |
| 108 | `HeroKill.S22.Equipment.JudgmentConversionArmorAndHitDiscard` | `HeroKillS28C08StrikeDefenseTest.cpp` / `08.08`、`08.11` | 防具判定转化、命中防伤与双弃费用原子性 |
| 109 | `HeroKill.S22.HERO_DEMO_STRATEGIST.OnceDrawAndTurnReset` | `HeroKillM4ReviewR6Test.cpp` / `StrategistActiveSkill`、`HeroKillM4FullMigration53Test.cpp` / `S20ToS21` Part C | 出牌阶段真实主动技能入口 `TryActivateActiveSkill`（零扣血、非法目标零损耗、弃一摸二、同回合限次、回合末重置 `UsedThisTurn=0`/`UsedThisMatch=1`）及 `OnActivate` vs `OnSuccess` 运行期对照 |
| 110 | `HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical` | `HeroKillM4FullMigration53Test.cpp` / `S20ToS21` Part B、`HeroKillS28C08StrikeDefenseTest.cpp:08.05` | 转化底牌、暴击/命中正常路径和未授权零副作用拒绝 |
| 146 | `HeroKill.S28A.Combat.NestedStrikeMarksTransferAndMultiTrick` | `HeroKillM4MigrationRegressionTest.cpp` / `S28_SevenSeat...`、`HeroKillS28C08StrikeDefenseTest.cpp` | 嵌套出杀、转伤标记、多锦囊和父子帧续点顺序 |
| 147 | `HeroKill.S28A.Judgment.FourStepCancelModifyArmorAndDelayed` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` / `10.01～04`、`HeroKillS28C08StrikeDefenseTest.cpp:08.08` | 四步判定取消、改判、防具、延时锁定与牌区恢复 |
| 149 | `HeroKill.S28A.ReviewR1.NullifyRingJudgeLockAndDelayed` | `HeroKillS28C10JudgeNullifyTrickTest.cpp` / `10.04/06/07` | 多层无懈环、判定锁定、延时取消和候选冻结 |
| 150 | `HeroKill.S28A.ReviewR1.ParentResumeTransferMarksAndDuel` | `HeroKillS28C08StrikeDefenseTest.cpp`、`HeroKillS28C09DamageDyingTest.cpp` | 父帧恢复、转伤标记、决斗双方多轮响应 |
| 151 | `HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289` | `HeroKillM4ReviewHardeningTest.cpp` / 预算1致死、B76/B289 | 死亡预算重叠在扣血前拦截，群攻/单目标特例保持边界 |
| 152 | `HeroKill.S28A.ReviewR2.JudgeSourcesCancelOrderAndB132` | `HeroKillS28C10JudgeNullifyTrickTest.cpp`、`HeroKillM4ReviewHardeningTest.cpp` | 判定来源取消顺序、回合归属者死亡和 B132 收尾 |
| 153 | `HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132` | `HeroKillS28C08StrikeDefenseTest.cpp`、`HeroKillS28C09DamageDyingTest.cpp` | 后续子帧、B274/B76/B289 和回合移交仅推进一次 |
| 154 | `HeroKill.S28A.ReviewR3.NestedDyingTerminalAndAfterDamageCounter` | `HeroKillS28C09DamageDyingTest.cpp` / `09.01～12` | 嵌套濒死、终局截断、伤后计次与救援恢复顺序 |
| 157 | `HeroKill.S28B.Review.InteractionRetryAndOrder` | `HeroKillM4ReviewHardeningTest.cpp` / 严格令牌与重试 | 非法载荷保持原请求，合法重试按席序和帧序推进 |
| 159 | `HeroKill.S28B.Review.PindianLeakDyingOrder` | `HeroKillS28C10JudgeNullifyTrickTest.cpp`、`HeroKillS28C09DamageDyingTest.cpp` | 判定/拼点信息不越权，濒死顺序和来源保持 |
| 160 | `HeroKill.S28B.Review.UnifiedResponseWindows` | `HeroKillS28C08StrikeDefenseTest.cpp`、`HeroKillS28C10JudgeNullifyTrickTest.cpp` | 杀、决斗、锦囊、判定统一响应窗使用同一请求契约 |
| 161 | `HeroKill.S28B.ReviewR2.AcceptanceClassification` | `HeroKillM4ReviewHardeningTest.cpp`、`HeroKillS28C08StrikeDefenseTest.cpp` | 接受/放弃/非法三态分类不混淆且副作用分别符合规则 |
| 162 | `HeroKill.S28B.ReviewR2.FarewellTerminalAndSheshenRecycle` | `HeroKillS28C09DamageDyingTest.cpp`、`HeroKillS28C10JudgeNullifyTrickTest.cpp` | 终局立即清栈，舍身/取回结算区牌只在合法父帧回收 |
| 163 | `HeroKill.S28B.ReviewR2.ResponseArmorConvertDuel` | `HeroKillS28C08StrikeDefenseTest.cpp` / `08.08`、`HeroKillS28C10JudgeNullifyTrickTest.cpp` | 防具响应、牌种转化和决斗响应按真实身份/授权结算 |
| 164 | `HeroKill.S28B.ReviewR3.ArmorFailAndConvertColor` | `HeroKillS28C08StrikeDefenseTest.cpp` / `08.08` | 防具判定失败后不误计成功，转化花色由实体定义派生 |
| 165 | `HeroKill.S28B.ReviewR3.SheshenExhaustedNoFault` | `HeroKillS28C09DamageDyingTest.cpp`、`HeroKillS28C10JudgeNullifyTrickTest.cpp` | 舍身次数耗尽是正常拒绝，不封根、不泄漏帧 |
| 166 | `HeroKill.S28B.ReviewR3.YuRenWolfMiaojiPayHp` | `HeroKillS28C09DamageDyingTest.cpp`、`HeroKillM4ReviewR5Test.cpp` / `PayOpen`、`RealListenerSuspensionA02A07H12H15Death` | 体力支付先验、开放请求期间外部 `TryPayHp`/`TryRecoverHp` 一致拒绝并保原请求，合法支付/回复真实开窗挂起与恢复 |
| 167 | `HeroKill.S28B.ReviewR4.ArmorIndependentDodgeOpportunity` | `HeroKillS28C08StrikeDefenseTest.cpp` / `08.08` | 防具判定失败后独立交闪机会真实派发且不重复扣牌 |
| 168 | `HeroKill.S28B.ReviewR4.PayHpMiaojiImitateSettlement` | `HeroKillM4ReviewHardeningTest.cpp`、`HeroKillS28C09DamageDyingTest.cpp` | 付血触发、仿制结算与 H12 数值/监听顺序一致 |
| 169 | `HeroKill.S28B.ReviewR5.ImitateRecordParamsAndNullify` | `HeroKillM4FullMigration53Test.cpp`、`HeroKillS28C10JudgeNullifyTrickTest.cpp` | 仿制记录参数、无懈资格与实际事实参与者一致 |

## 报告登记

本表的“有效断言”已由本轮全量报告逐项核对。报告：[`AutomationReports/Run_20261224_105627_f95798/index.json`](../AutomationReports/Run_20261224_105627_f95798/index.json)，结果为 365 项发现、365 项成功、0 失败、0 未跑、0 警告；该报告包含本表 53 项入口及第 4～8 轮全部独立反例与有效断言回归，`M2-D02` 保持第 5 轮核销结论，`M2-D03` 继续按原边界保留 `DEFERRED`。
