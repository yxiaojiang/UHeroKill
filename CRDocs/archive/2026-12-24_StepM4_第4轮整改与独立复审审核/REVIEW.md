# 独立审核记录（REVIEW｜第 4 轮归档完整正文）

## 第 4 轮｜Step M4（HK-CORE-007｜Review Tier: L2）

- **日期／分支**　2026-12-24／codex/architecture-eval
- **结论**　**REJECTED（0 P0 / 7 P1 / 0 P2）**；M4-R1-03、06 本轮残余核销，01、02、04、05、07、08、09 仍 OPEN。第 3 轮四条独立反例均已固化并通过；新增三条普通业务独立探针均失败。
- **审核范围**　遵照 [007 定稿](../../../PlanDocs/HK-CORE-007/PROPOSAL.md)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[正式验收分类](../../../PlanDocs/HK-CORE-007/VALIDATION.md#L63)、[28C-08](../../../PlanDocs/HK-CORE-006/Steps/28C-08.md)、[28C-09](../../../PlanDocs/HK-CORE-006/Steps/28C-09.md)、[28C-10](../../../PlanDocs/HK-CORE-006/Steps/28C-10.md)、[28C-05](../../../PlanDocs/HK-CORE-006/Steps/28C-05.md) 对照 M4 当期契约。独立复测 343/343；以下逐项列明实测与尚缺证据的范围。

### 逐项复核

#### M4-R1-01｜P1｜OPEN｜阶段根已修复重置路径，缺紧预算与实际根/父事件贯穿回归

- [HKBattleFlowTurns.cpp:8](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L8)、[HKDelayedFlow.cpp:82](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L82)、[HKBattleFlowKernel.cpp:431](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L431) 已使自动延时复用阶段根与预算，退出空栈推进才清作用域。旧轮限与同局六阶段回归通过。
- [HeroKillM4ReviewHardeningTest.cpp:129](../../../Source/HeroKillTests/Private/HeroKillM4ReviewHardeningTest.cpp#L129) 验回合/阶段/延时/额度，未检验同一阶段 T05/T06/T03/T04 与实际延时、无懈、判定事实及请求的 RootEventId、ParentEventId 和预算使用量。阶段 EmitPhaseFact 仍传 0 父号；需明确生命周期虚根与实际子树的身份关系（特别是 T 窗口转延时）。
- **验收**　补阶段带实际监听挂起→延时真实无懈/判定→恢复的根/父事件与请求顺序，紧预算足量/不足正负对照，确认预算和诊断不被重置。保留既有轮限、B132、跳阶段及正常回合回归。源码重置路径已改善，本项不再重复要求基础阶段实现。

#### M4-R1-02｜P1｜OPEN｜旧反例闭合，真实牌身份、效果与目标仍可伪造

- TrickIdentity、DuplicateTrickTarget 独立全量中的正式固化回归通过。新增釜底/探囊顺次令牌选牌的真实执行通过。
- **独立实测 CardIdentity**：[HKTrickFlow.cpp:26](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L26)、[160～170](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L160) 只校验两个牌名分别属于同一 Kind，且未知牌名默认 true。实体 CARD_DEMO_DISCARD_ONE 无转化授权却可声明 EffectiveCardId=CARD_DEMO_STEAL_ONE，受理且底牌离手；[499 行](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L499) 据自报字符串设置取牌而非弃置。违反真实用牌身份与零副作用拒绝。
- **独立实测 DrawTarget**：真实 CARD_DEMO_DRAW_TWO 指定其他席，TryBeginTrick=true、底牌离手。旧 [S22CoverageTest.cpp:113](../../../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L113) 明确验证非法目标零变化及无中生有自摸两张；当前 [HKTrickFlow.cpp:177](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L177) 仅存活/去重，[460～464](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L460) 用自报目标与 Amount 摸牌。普通牌的合法效果种类、目标数量/对象、距离、点数与无懈资格仍应由牌定义/实时授权派生（包括探囊距离与两种弃取各一张）。后几处为源码核查。
- **验收**　从真实逻辑牌定义与当前能力派生严格牌种/参数/目标规则，合法转换须精确授权；固化以上两案，核对失败前后牌区、帧、额度、预算、事实与原请求，保留旧反例及合法弃取正例。

#### M4-R1-03｜RESOLVED｜求药支付子树先结清再回血

- [HKDyingDeathFlow.cpp:26](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L26)、[256](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L256) 以显式待回血续点等待支付子树，复核目标生存及体力再回复，故障可封口。独立全量通过 [HeroKillM4ReviewHardeningTest.cpp:521](../../../Source/HeroKillTests/Private/HeroKillM4ReviewHardeningTest.cpp#L521) 末手药 M07 实际挂起、未恢复血仍 0、结清后回血 1 并产 H15 事实。前轮互斥、非法响应重试用例保留且全绿。本 ID 本轮具体时序缺陷核销；H15 实际监听与其他公共生命入口门禁见 07。

#### M4-R1-04｜P1｜OPEN｜J04 旧反例通过，判定移牌监听与 J06 联合预留证据仍有缺口

- [HKJudgmentFlow.cpp:206](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L206) 先构造 J04 预览并预留；BudgetJ04 原堆顶留摸牌堆、张数 2 的固化用例通过。改判在 [475～522](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L475) 联合预演移牌、J06，待移牌子树后续点派发，较上一轮真实推进有改善。
- [HKJudgmentFlow.cpp:183](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L183)、[252](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L252)、[551](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L551) 回收、翻牌、取得最终牌仍使用 CommitCardMove(..., false)，只保留移牌事实，未对实际适用移牌监听进行统一预演/分序派发。取得判定牌是正常业务移牌，不能跳过受认可的相关监听。现有预算测试仅 J04 单监听；未检验 J06 与改判移牌都可执行、少一个预算槽时原子拒绝及子树顺序。源码及测试核查。
- **验收**　按时刻目录明确每笔判定移牌的应派发事实/监听及特殊排除规则，真实匹配窗口写前预算；补 J06 联合预留 +/-1、取牌移牌监听、回收/翻牌前序与本笔原子边界。保留已通过 BudgetJ04、BudgetM06、致死预算1及原子改判用例。

#### M4-R1-05｜P1｜OPEN｜沉鱼主体修正，门神绑定仍可绕过行动席与期间授权

- 沉鱼默认付牌、按发动者模拟支付后射程检查均已接入 [HKStrikeFlow.cpp:649](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L649)；新 4 席无费用/双向距离对照通过，未授权保护席拒绝通过。保留 B76、B87、合法 B289 和门神重叠正例。
- **独立实测 MenShenBinder**：[HKBattleFlowTurns.cpp:67](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L67) 使用 CurrentPhase != Play && BinderSeat != TurnOwnerSeat，任一条件合法即放行。Play 阶段席0为回合席、具门神能力，席1非当前行动席提供 BinderSeat，TryBindMenShenProtection(0,1,1) 返回 true。且只检查 BinderSeat 索引，未校验活着/当前来源归属。真实技能授权条件尚未闭合。
- **验收**　同时校验真正指定者、合法机会、能力来源/存活与绑定生命周期，固化反例并正负对照；沉鱼再补弃自身武器或进攻马后的距离负案和重叠/禁回链实际断言。

#### M4-R1-06｜RESOLVED｜判定取牌放弃仅问一次

- [HKJudgmentFlow.cpp:352](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L352) Step 4 先推进至 Step 5，再签发 JudgeTakeCard；J07 后不会重复签发，Step 6 统一 J08 收尾。JudgmentTakeDecline 固化独立通过，提交一次放弃即无请求且帧深 0；08.08 双空防具、10.01～05、天香/改判既有用例全绿。本 ID 残余核销，移牌派发及预算见 04。

#### M4-R1-07｜P1｜OPEN｜指定/命中、生命与死亡续点接入，公共生命入口与真实挂起闭环仍待补齐

- [HKStrikeFlow.cpp:414](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L414)、[566](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L566) A02、A07 已改实际开窗并等待；[HKDyingDeathFlow.cpp:309](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L309) 死亡专属交接 Step 1 等子树恢复后 Step 2 才清区，检查提交返回。生命独立入口已创建根并推进。
- [HKVitalityFlow.cpp:177](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L177)、[231](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L231) 公共 TryPayHp/TryRecoverHp 未像其他用户提交入口那样拒绝 OpenRequest，开放询问期间外部调用仍直接扣/加血并可能另压窗口，绕过当前请求的唯一合法续点；应限制内部受权生命写点与外部命令。两入口用 HasAnyListenerForMoment 粗估而非实际匹配投影，也须对照 04 的预算契约。
- [HeroKillS28C09DamageDyingTest.cpp:365](../../../Source/HeroKillTests/Private/HeroKillS28C09DamageDyingTest.cpp#L365) 验专属最终手牌，未配置专属移牌实际挂起监听并观察未清余区；[HeroKillM4FullMigration53Test.cpp:271](../../../Source/HeroKillTests/Private/HeroKillM4FullMigration53Test.cpp#L271) 只计 H12/H15 事实，未验证真实监听独立推进。因此本轮新增路径仍需具体因果回归。此处为源码和测试核查。
- **验收**　真实 A02/A07、H12/H15 监听挂起及恢复，死亡专属子树挂起前后与终局截断，入口非法调用保持同请求和数值、实际匹配预算、事件号/次数原子性。已通过的事实和数值回归继续保留。

#### M4-R1-08｜P1｜OPEN｜映射实际为 59 行逐名与一行折叠，53 项定稿口径及有效断言未闭合

- 脚本从第 4 轮 IMPLEMENTATION 映射提取逐名精确行 **59** 条（31～110 中所列行），与台账行号/名称冲突 0，独立报告中旧名缺 0；但第 87 行仍把 144～174 部分合并为一行，声称 25 项，未逐个列名和断言。正式 VALIDATION 第 63 行的 53 项分类包含 S28A 8、S28B 12，现表还混列 S20/S21、共享子断言，故不能将 59 或 84 当作 53 项正式分类逐名核销。此前已指出台账含 M4 首次/共享承接条数差异。
- 逐名核查中 #73 对应 [HeroKillM4FullMigration53Test.cpp:224](../../../Source/HeroKillTests/Private/HeroKillM4FullMigration53Test.cpp#L224) 直接操作 FHKSourceRegistry::TryConsumeQuota，两来源未设置不同 CountPolicy，未经历真实监听发动失败或成功，从编号和注释不能推导语义差异。M5 概率失败可留边界，当期真实触发和限次差异必须用运行期真实能力证明。
- #98/106 的弃取功能已有实质正例；#100 对无中生有合法非法结算的映射仍缺，独立 DrawTarget 反例已实际击穿旧批准的合法目标断言。#98/106 同类实体身份替换亦由 CardIdentity 证明。三条聚合测试全绿无法覆盖这些有效断言。
- **验收**　按正式 53 项分类与台账建立逐名、逐有效断言、源码行号和独立报告的映射，另对共享承接行明确当期/后期子断言，尤其逐名展开 S28A/S28B；补齐实际有效断言而非新增同名空测试。36 行矩阵继续全部保留，M5 多来源/四象限/完整观察者等边界按定稿。

#### M4-R1-09｜P1｜OPEN｜D03 两真实业务帧证据通过，D02 紧预算杀响应仍缺

- **M2-D02**：独立全量的 M2D02 用例通过，R4 真实响应白名单逗号/引号、R5 同种子三路编码差分及正常预算交牌正负对照保留。新 [HeroKillM4MigrationRegressionTest.cpp:191](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L191) 确证紧预算合法交无懈触发预算故障，而嵌入零拒绝保留请求。然而旧批准 [HeroKillS19AWhitelistDiagTest.cpp:83](../../../Source/HeroKillTests/Private/HeroKillS19AWhitelistDiagTest.cpp#L83) 明确对杀、锦囊两类都验紧预算真实交牌；新测试仅 if (bTrick) 进入紧预算交牌支路，杀仍只有正常预算交牌和紧预算放弃。紧预算分支还未断言 TZDelta=0/TZHp 不变及触发提交记录完整。故 D02 本轮保持 DEFERRED。
- **M2-D03**：新测试 [HeroKillM4MigrationRegressionTest.cpp:302](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L302) 两张真实釜底各自压独立 SequentialDiscard 帧，明确不同 OwnerEventId，新序号配旧令牌拒绝且保留第二原请求，05.18 本轮残余已通过。Part A 已证实 05.16 真实借刀→杀→判定/改判与借刀→杀→伤害→濒死混栈，真人死亡后帧池/请求清零。B76/B289 相关 08.12、09.09 及既有回归均通过。当前实际帧证据保留，D03 全部 12 类置顶及 M5 剩余来源帧承接保持 DEFERRED。
- **验收**　补 D02 杀真实合法交闪紧预算超限和零字符保留原请求的对等用例（可用真实响应移牌匹配监听构成预算边界），精确断言手牌、血量、原请求与 InputSequence；维持 D03 已验证具体结论，不提前核销后期承接。

### 独立验证及四条上轮反例复核

| 核验项 | 独立结果 |
| --- | --- |
| StaticGuard | Tools/Scripts/StaticGuard.bat；280 手写文件，最长 993 行；ERROR 0 / WARN 0 / INFO 39；Strike 924 行接近 1000 预警，后续改动评估职责拆分。 |
| 编译 | Tools/Scripts/BuildEditor.bat；UE 5.4.3（D:GaUEEngineUnrealEngine-5.4.3-release），目标 HeroKillEditor Win64 Development，退出 0；临时独立探针实际编译并链接成功，VS2022 14.38.33145、Windows SDK 10.0.19041.0；移除探针后重新链接退出 0。 |
| 独立全量 | [343/343](../../../AutomationReports/Run_20261224_085204_c6f171/index.json)，失败/漏跑/警告均 0，脚本退出 0；M3 295、R3 342、R4 自测 343 三基线逐名差集均缺 0；M4 48 新增，08/09/10 各 12 项，Fuzz.RandomActionsInvariant Success。 |
| 第 3 轮四条反例 | 查看正式 [HeroKillM4ReviewHardeningTest.cpp:445](../../../Source/HeroKillTests/Private/HeroKillM4ReviewHardeningTest.cpp#L445) 同一自动化用例内四个独立开局断言，TrickIdentity、DuplicateTrickTarget、BudgetJ04、JudgmentTakeDecline 全部实际运行成功；前两轮七项固化用例仍通过。 |
| 新独立探针 | Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.M4IndependentReviewR4，[独立报告](../../../AutomationReports/Run_20261224_085357_f620cc/index.json)，发现3、成功0、失败3、漏跑0；UE 255、脚本1。临时源已撤出并重新构建。 |
| Git | git diff --check / git diff --cached --check 无空白错误；原有 HeroKillBattle.h 和 174 项批准旧测试源无改动；新增 19 个手写业务/测试文件与 HKEventFrame.h 枚举修改，未跟踪清单无构建脏产物入库。 |

**新独立反例复现条件**（每案单独新开局，沿用 MakeReviewProbeConfig：BattleId/Seed=99123、两席各4血，0真人我方先手、1敌方，开局各2张、Play开始、不洗牌、牌表 CARD_STRIKE/CARD_DODGE/CARD_OTHER/CARD_STRIKE，红桃7）：

- HeroKill.M4IndependentReviewR4.CardIdentity：首牌改 CARD_DEMO_DISCARD_ONE，ActorSeat=0、Kind=NormalDiscardOrSteal、EffectiveCardId=CARD_DEMO_STEAL_ONE、底牌为该实体、TargetSeats={1}、bCanBeNullified=false、无来源授权。实际受理且实体离手，预期拒绝且留手。
- HeroKill.M4IndependentReviewR4.DrawTarget：首牌改 CARD_DEMO_DRAW_TWO，ActorSeat=0、Kind=NormalDraw、同名 EffectiveCardId、底牌为该实体、TargetSeats={1}、bCanBeNullified=false、Amount=2。实际受理且实体离手，预期拒绝且留手。
- HeroKill.M4IndependentReviewR4.MenShenBinder：配置席0 bHasMenShenTakeover=true，正常 Play，调用 TryBindMenShenProtection(0,1,1)，实际 true，期望非当前行动席绑定拒绝。

除三案及上述正式回归的动态证据外，其余剩余问题依源码和正式验收契约核查，未逐案动态穷举。

### 第 1 轮归档与交接

- [第 1 轮归档](../2026-12-24_StepM4_第1轮攻防伤害判定锦囊初审/INDEX.md) 具 INDEX、IMPLEMENTATION（54行）、REVIEW（93行）、STATUS（7行）四文件；已逐文件核对相对 Markdown 链接、9 个问题 ID、335/335、3 独立反例与 REJECTED、DEFERRED 边界一致，根 archive/INDEX 有对应入口。第1轮未提交至 Git，无法直接对归档正文做历史版本字节比较；现存材料与第2/3轮追溯一致。活动区第2～4轮符合三轮规则。
- M2-D02、M2-D03 保持 DEFERRED，D03 的05.18残余证据已通过；D04/D05、M5/M6、UI/实机/Shipping 按原阶段。当前仍不得进入 M5。

**下一份提示词**

读取 CRDocs，按 REVIEW.md 第4轮整改仍 OPEN 的 M4-R1-01/02/04/05/07/08/09，仅处理具体残余。先固化 CardIdentity、DrawTarget、MenShenBinder 三个独立反例，再补真实牌定义/行动授权、阶段根紧预算、判定移牌与 J06 联合预算、生命公共入口门禁和真实监听续点、正式53项逐名逐有效断言映射（展开 S28A/S28B）、M2-D02 杀紧预算交牌对照。保留已核销 03/06、全部既有用例及 D03 已通过的05.18证据；第5轮交接前完整归档最旧第2轮并更新索引，编译、独立全量送审前自测、红线和 Git 门禁通过后送审，暂不进入 M5，不自行 APPROVED。
