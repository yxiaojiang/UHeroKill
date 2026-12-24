# 独立审核记录（REVIEW｜第 5 轮归档完整正文）

## 第 5 轮｜Step M4（HK-CORE-007｜Review Tier: L2）

- **日期／分支**　2026-12-24／codex/architecture-eval
- **独立结论**　**REJECTED（0 P0 / 6 P1 / 0 P2）**。M4-R1-09 当期残余核销，03、06 维持 RESOLVED；01、02、04、05、07、08 仍 OPEN。第4轮三项独立反例均已固化通过，新增三项普通业务独立反例 0/3 通过。
- **依据**　[007 定稿](../../../PlanDocs/HK-CORE-007/PROPOSAL.md)、[正式验收分类](../../../PlanDocs/HK-CORE-007/VALIDATION.md#L63)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[28C-08](../../../PlanDocs/HK-CORE-006/Steps/28C-08.md)、[28C-09](../../../PlanDocs/HK-CORE-006/Steps/28C-09.md)、[28C-10](../../../PlanDocs/HK-CORE-006/Steps/28C-10.md)、[28C-05](../../../PlanDocs/HK-CORE-006/Steps/28C-05.md)。本轮独立全量 346/346 通过，不以自测记录替代源码和真实业务证据。

### 逐项复核

#### M4-R1-01｜P1｜OPEN｜阶段父链部分修正，紧预算及完整阶段根续点验收仍缺

- [HKBattleFlowTurns.cpp:110](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L110) 生命周期 EmitPhaseFact 已传 CurrentRootEventId，延时复用阶段根改动保留。已有六阶段、轮限、B132 等回归全绿。
- [同文件 422、459 行](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L422) 两个外部阶段根入口 T05 仍传 ParentEventId=0；应明确 T05 是否为独立根本身还是独立虚根的子事件，统一实际事件身份。未发现新增阶段根、T阶段窗口与延时无懈/判定同根 ID、父 ID、跨挂起预算及诊断紧预算正负对照回归。本轮源码与测试核查。
- **验收**　补具体同局真实监听挂起、阶段进入延时、无懈/判定、恢复后的根/父/请求序号与预算 +/-1 对照，证明 T05 事件与阶段根身份契约贯通。无需重复已经验收的基础阶段实现。

#### M4-R1-02｜P1｜OPEN｜三项旧反例中的锦囊身份与无中目标已通过，弃取合法目标依然缺失

- [HeroKillM4ReviewR4Test.cpp:66](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR4Test.cpp#L66) CardIdentity、DrawTarget 正式独立用例通过。实体单底牌与逻辑牌名校验、未知牌名收紧及 NormalDraw 自摸两张均有实质改进。
- **独立实测 DiscardSelf**：正常出牌阶段，真实 CARD_DEMO_DISCARD_ONE 实体指定自己，TryBeginTrick 返回 true 且底牌离手；旧批准 [HeroKillS22CoverageTest.cpp:113](../../../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L113) 明确釜底/探囊指定自身须拒绝且零变化。[HKTrickFlow.cpp:196](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L196) 仍只通用检存活与去重；[517～518 行](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L517) 继续从自报 Amount 决定弃取数量、从自报名决定偷取。没有一名其他目标、一张牌及探囊距离等真实牌定义门禁；普通牌 bCanBeNullified 亦仍由输入申报。源代码还保留 CARD_TRICK 通用别名及多个字符串 Contains 分支，需避免该兼容入口使具体实体身份或参数丢失。
- **验收**　固化 DiscardSelf，按合法具体牌定义/授权派生目标、数量、距离、效果及无懈资格，使用实际规则校验，不允许泛化别名绕过真实牌义；保留 CardIdentity/DrawTarget、多目标去重与合法正例。

#### M4-R1-03｜RESOLVED｜保持上轮核销结论

- 末手药 M07 子窗先结清再回血的正式回归通过；H15 独立派发及外部命令门禁余项由 07 承接。

#### M4-R1-04｜P1｜OPEN｜回收/取牌监听接入，但翻牌监听与预留消费仍存在写后故障路径

- [HKJudgmentFlow.cpp:183](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L183)、[547](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L547) 回收及取判定牌改为实际移牌派发；J06 独立预留及后续点保留，BudgetJ04/BudgetM06 旧反例均通过。
- **源码直接缺陷**：[HKBattleFlowWindows.cpp:248](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L248) CommitCardMove 自行预留时 bUseReservedSlot=false，成功落地后仍把 false 传给 PublishAndPushWindow。该函数 [135 行](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L135) 使用 UsedCount+ReservedCount+1 重新判窗口；若根恰好余一格，预留一格已满足预算，写牌后却再次算一格并触发故障。余量充足时实际压帧也可能再收费并留下已预留格。此问题直接影响本轮新增的改判、回收、取牌等真实路径，尚未针对临界预算动态执行。
- [HKJudgmentFlow.cpp:246](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L246) 翻牌预算仍只预留 J04，252 行 CommitCardMove(..., false) 仅历史留存；写点真实 M02 等移牌事实有一般订阅能力。183～188 行回收可压移牌窗，却立即洗牌并继续翻牌，未按子树结清分续点，存在同一父帧又压 J04 子树或提前推进的路径。正常回收/翻牌先后和联合预留边界未实测覆盖。
- **验收**　一次预留只消费一次，按实际适用窗口联合预演，顺次执行回收/翻牌移牌子树和 J04、改判子树和 J06、取牌与收尾；进入子窗即暂停父帧，故障返回不得继续。补实际移牌监听、J06 两窗均匹配及 +/-1 槽预算对照，断言牌、事实、RNG、父子事件、ReservedCount/UsedCount 和请求。

#### M4-R1-05｜P1｜OPEN｜门神原反例修复，非出牌阶段授权仍可绕过

- MenShenBinder 固化用例确认 Play 中非行动席拒绝且行动席合法绑定通过。沉鱼正确支付席射程、B76/B87/B289 与既有回归保持。
- **独立实测 BindPhase**：[HKBattleFlowTurns.cpp:67](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L67) 当前条件为 CurrentPhase == Play && BinderSeat != TurnOwnerSeat，仅在 Play 时判行动席，非 Play 时不限制指定者。开局从非 Play 阶段开始，席0有门神能力，席1提供 BinderSeat，TryBindMenShenProtection(0,1,1) 实际 true。上轮要求合法时机与指定者同时受检，本轮未达。
- **验收**　使用真实指定机会及合法指定者、保护能力来源、存活、阶段与绑定生命周期共同约束，固化 BindPhase 并保留已通过 Play 正负例。不得将合法时机改成更宽泛的任意阶段。

#### M4-R1-06｜RESOLVED｜保持上轮核销结论

- 判定取牌放弃只签发一次、原用例与双空防具回归独立通过；适用移牌监听/预算见 04。

#### M4-R1-07｜P1｜OPEN｜回血入口已拒绝开放请求，公共支付仍绕过完整续点

- [HKVitalityFlow.cpp:250](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L250) TryRecoverHp 已检查 OpenRequest；H12/H15 按真实投影预演及独立根推进有实质改进。A02/A07、死亡专属续点前轮改动保留。
- **独立实测 PayOpen**：[HKVitalityFlow.cpp:182](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L182) TryPayHp 未检查 OpenRequest；普通真实出杀开放闪响应，请求尚未答复时调用 TryPayHp(0,1,"ExternalPay")，返回 true、发起席体力 4→3，原请求仍开放，直接绕过当前唯一续点。新增测试仅三条 R4 反例，未固化支付门禁。
- [HeroKillM4FullMigration53Test.cpp:271](../../../Source/HeroKillTests/Private/HeroKillM4FullMigration53Test.cpp#L271) H12/H15 仍只计事实；[HeroKillS28C09DamageDyingTest.cpp:376](../../../Source/HeroKillTests/Private/HeroKillS28C09DamageDyingTest.cpp#L376) 09.08 仍只验最终交接手牌，无死亡专属子树实际监听挂起与清余装备先后观察。关键真实挂起回归余项尚未补齐。
- **验收**　固化 PayOpen，公共支付与回复对开放当前请求一致拒绝，同时保留受权内部流程；真实 A02/A07、H12/H15、死亡专属子树各至少代表性实际监听挂起复测，检查数值/原请求/禁止提前清区与唯一事件消费。

#### M4-R1-08｜P1｜OPEN｜正式 53 项逐名结构合格，仍存在有效断言错配

- [M4_MIGRATION_53.md](../../M4_MIGRATION_53.md) 脚本精确提取 53 行、53 个唯一 ID，台账行号与 fullTestPath 不符 0，报告中旧名缺 0；S28A 8 项、S28B 12 项已逐名展开，S20/S21 交叉项不重复计入。前轮表结构问题已核销。
- 语义核查仍有核心缺口：#98、#100、#106 正式表宣称合法/非法目标、真实牌义有效断言已核对，DiscardSelf 独立实测证明 #98 的旧批准非法自身目标仍未迁入。#109 旧 [HeroKillS22CoverageTest.cpp:333](../../../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L333) 真正武将一次摸牌、费用与跨回合重置，新 [HeroKillM4FullMigration53Test.cpp:224](../../../Source/HeroKillTests/Private/HeroKillM4FullMigration53Test.cpp#L224) 仍直接 TryConsumeQuota 两来源而非真实触发，既未执行摸牌技能，也未设置不同计次策略。#67 旧数据驱动参数断言与新 HKTrickFlow 的输入 Amount 直接驱动实现冲突，映射里宣称定义参数不自报缺对应证据。#166 声称开放请求期间外部支付禁止，PayOpen 已动态反证。
- **验收**　53 行名单无需重列，从确证错误的行及其他尚无真实有效断言的行修正可定位的源码与测试落点。以真实业务测试补齐真实示范牌参数、武将技能触发/费用/限次、支付等当期断言，正式 M5 概率/多来源/观察者边界继续按定稿分阶段验收。禁止把原旧测试仍 Success 当作新入口已迁移证据。

#### M4-R1-09｜RESOLVED｜D02 紧预算交闪当期残余已验收，D03 后续阶段继续承接

- [HeroKillM4MigrationRegressionTest.cpp:137](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L137) 为杀紧预算交牌注册实际 M06 响应移牌监听，预算1时合法交闪导致超限封口、实体闪/血量不扣；含 U+0000 普通闪拒绝且同请求/序号保留，实体闪/血量不扣（218～229 行）。独立全量中 M2D02 通过。此前真实杀/锦囊逗号引号、正常交牌、锦囊紧预算超限及拒绝、三路诊断编码差分均通过。核销 M2-D02，原延期条件保留在本轮记录与旧归档。
- D03 的本期 05.16 真实跨类混栈、05.18 两个真实业务帧令牌隔离、真人终局清零及 B76/B289 既有用例通过。05.22 所有12种真实业务/来源帧置顶终局等 M5 余项仍 DEFERRED，保留原边界。M4-R1-09 当期补证任务完成。

### 独立验证

| 审核项 | 独立结果 |
| --- | --- |
| StaticGuard | Tools/Scripts/StaticGuard.bat，281 个手写文件，最长 993 行，ERROR 0 / WARN 0 / INFO 39，退出0。 |
| UE 编译 | Tools/Scripts/BuildEditor.bat，UE 5.4.3，D:GaUEEngineUnrealEngine-5.4.3-release，HeroKillEditor Win64 Development，退出0；临时探针实际编译链接0错，VS2022 14.38.33145 / Windows SDK 10.0.19041.0；撤出探针后重链接退出0。 |
| 全量 | [独立346/346](../../../AutomationReports/Run_20261224_093741_85bca5/index.json)，失败/漏跑/警告0，脚本0。比对 M3 295、R4 343、R5自测346逐名缺0；新 M4 51项含R4三条正式反例全部成功及 Fuzz.RandomActionsInvariant。 |
| 新独立探针 | Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.M4IndependentReviewR5，[报告](../../../AutomationReports/Run_20261224_093919_4b9a41/index.json)，0成功/3失败/0漏跑，UE255/脚本1。临时源码已撤出且重编。 |
| Git | git diff --check 及 git diff --cached --check 通过；原 HeroKillBattle.h 和174项旧批准测试未修改，无构建脏产物入库。 |

**新反例复现条件**（沿用 HeroKillM4ReviewR4Test.cpp MakeConfig，2 席各4血、各2张、不洗牌、红桃7、真人席0先手；各案独立开局）：

- HeroKill.M4IndependentReviewR5.DiscardSelf：BattleId/Seed=99303，牌表 CARD_DEMO_DISCARD_ONE、CARD_OTHER、CARD_OTHER_2、CARD_DODGE；ActorSeat=0，Kind=NormalDiscardOrSteal，EffectiveCardId=CARD_DEMO_DISCARD_ONE，首张底牌，TargetSeats={0}、Amount=1、bCanBeNullified=false。实际受理且底牌离手，期望拒绝、留手。
- HeroKill.M4IndependentReviewR5.BindPhase：BattleId/Seed=99302，牌表 CARD_STRIKE、CARD_OTHER、CARD_OTHER_2、CARD_DODGE；bStartInPlayPhase=false、席0 bHasMenShenTakeover=true；TryBindMenShenProtection(0,1,1)。实际 true，期望非出牌阶段且非归属席指定拒绝。
- HeroKill.M4IndependentReviewR5.PayOpen：BattleId/Seed=99301，同 BindPhase 牌表，Play 开局，席0实体杀席1打开 StrikeDodge 请求；外部 TryPayHp(0,1,"ExternalPay")。实际 true、席0体力4→3、当前请求仍开放，期望 false、体力4且原请求不变。

上述三项为动态实测；其余残余为源码、有效断言与已采纳契约对照，尚未逐案动态复测。

### 归档与交接

- 第2轮归档原有4文件及索引，但 REVIEW、IMPLEMENTATION 曾用摘要替代完整历史，同时活动区仍留完整第2轮。此次从尚存活动正文完整迁入原归档目录（REVIEW 104行、IMPLEMENTATION 42行，仅相对路径调整），保留 STATUS 快照与 INDEX。相对文件链接均存在，原 9 个 ID、4 个独立反例及报告恢复，活动区严格限第3～5轮。原第2轮快照无法从 Git 独立还原，保留原有 STATUS。
- M2-D02 自本次独立复审核销，M2-D03 留 M5 的真实来源帧；M2-D04、D05 及 M5/M6/UI/实机/Shipping 按原边界。当前不得进入 M5。

**下一份提示词**

读取 CRDocs，按 REVIEW.md 第5轮整改 M4-R1-01/02/04/05/07/08 六项 OPEN 残余，固化 DiscardSelf、BindPhase、PayOpen 三项新独立反例；优先修复弃取真实目标/牌义、门神合法机会、公共支付入口、移牌预留只计费一次与判定子树续点，补阶段同根紧预算及53项有效断言错配。保留已核销03/06/09、M2-D02及全部旧通过用例；第6轮交接前完整归档第3轮并更新索引，五项硬门禁通过后送独立 L2 复审，暂不进入 M5，不自行 APPROVED。

---
