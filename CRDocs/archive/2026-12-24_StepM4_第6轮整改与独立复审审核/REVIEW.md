# Step M4 第 6 轮独立审核归档（REVIEW）

## 第 6 轮｜Step M4（HK-CORE-007｜Review Tier: L2）

- **日期／分支**　2026-12-24／codex/architecture-eval
- **独立结论**　**REJECTED（0 P0 / 2 P1 / 0 P2）**。本轮剩余六项中 01、04、05、07 核销；03、06、09 维持 RESOLVED；02、08 仍 OPEN。第5轮三项反例全部固化通过；另三项独立真实业务探针 0/3 通过，分别关联 02、08。
- **范围与依据**　[007 定稿](../../../PlanDocs/HK-CORE-007/PROPOSAL.md)、[正式验收分类](../../../PlanDocs/HK-CORE-007/VALIDATION.md#L63)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[28C-08](../../../PlanDocs/HK-CORE-006/Steps/28C-08.md)、[28C-09](../../../PlanDocs/HK-CORE-006/Steps/28C-09.md)、[28C-10](../../../PlanDocs/HK-CORE-006/Steps/28C-10.md) 及 [B74/B168 玩法裁定](../../../.claude/contexts/requirements-2026-12-18.md)。独立复测 352/352，不机械追求 M5/M6 的正式多来源概率与最终切流。

### 逐项复核

#### M4-R1-01｜RESOLVED｜同局阶段父链、实际延时和紧预算均经运行期复验

- [HKBattleFlowTurns.cpp:422](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L422)、[459行](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L459) 统一 T05 父链指向阶段根。独立 [PhaseRootAndTightBudget](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR5Test.cpp#L183) 真实 T05 监听挂起、自动延时无懈与四步判定，核对 T05/T06/T03/T04 父号、整个阶段事实根号一致、J04/J07 实际产生、预留清零；精确预算通过、少一格故障且保留 AdvancePhase 根命令。原阶段/轮限/B132 全绿。本项核销。

#### M4-R1-02｜P1｜OPEN｜弃取目标/身份/数量及普通无懈规则改善，普通群攻合法目标全集仍可由输入删减

- [HKTrickFlow.cpp:22](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L22) 精确牌种与数量表、[275～307行](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L275) 单目标/他席/模拟支付后距离、[401行](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L401) 普通牌无懈由规则派生。DiscardSelf、CardIdentity、DrawTarget、探囊距离负案与进攻马正例、数量冲突拒绝独立通过。已通过的单牌规则不重复打回。
- **独立实测 GroupSubset**：B168 明确原生及转化烽火必须覆盖除本人外所有合法敌友并按逆时针逐目标结算。真实 CARD_SAVAGE 普通用牌只填 TargetSeats={1}；三席局两个其他目标均存活、无免疫或限制，输入被接受，放弃全部响应后未被填的席2体力仍为4（应为3，或非法遗漏目标写前拒绝）。[HKTrickFlow.cpp:62](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L62) 群攻规则只禁止指向自己，无合法全集生成/校验；[403～416行](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L403) 只遍历申报目标，免疫与改写亦依据输入列表。此为核心正常玩法违约，非穷举极端输入。
- **验收**　普通烽火/万箭真实入口确定全部合法目标并按座次顺序推进，其他群体锦囊依据各自目标范围；拒绝非法遗漏/附加/乱序或由规则重建合法序列；免疫、鲁莽改写、真实技能授权与 B76 中途死亡依既定规则保留。固化 GroupSubset 并验多席通路、合法免疫与禁止副作用。

#### M4-R1-03｜RESOLVED｜维持第4轮核销

- 末手药支付 M07 子树结清再回血的正式回归仍通过。

#### M4-R1-04｜RESOLVED｜移牌预留单消费与判定子树实测闭环

- [HKBattleFlowWindows.cpp:254](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L254) CommitCardMove 自预留／预先预留均按实际需要传递并消费一次；未使用格归还；CommitDrawCards 已传真实预留状态。
- [HKJudgmentFlow.cpp:96](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L96)、[201行](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L201)、[273行](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L273) 回收等待、翻牌 M02 后 J04、改判 M02 后 J06 的真实后续点均接入。独立 [JudgmentMoveBudgetAndSubtrees](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR5Test.cpp#L281) 翻牌预算3精确通过（M02 挂起已用2/预留1、J04后已用3/预留0），预算2拒绝且堆顶留堆；改判预算3通过、2原子拒绝及费用留手；回收子树未结前结算区无翻牌，恢复后 J04仅一次，全部通过。既有预算反例全绿。本项核销。

#### M4-R1-05｜RESOLVED｜门神合法绑定机会与行动席同时受检

- [HKBattleFlowTurns.cpp:52](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L52) 三方存活、保护能力、无未结帧/请求以及 Play 且当前行动席均受检。独立 BindPhase 非Play两种指定者拒绝、Play非归属席拒绝、合法行动席通过；MenShenBinder 前轮正负例与沉鱼、B76/B87/B289 回归全绿。核销当前具体余项。

#### M4-R1-06｜RESOLVED｜维持第4轮核销

- 放弃取判定牌单消费、双空、防具及改判既有回归仍通过。

#### M4-R1-07｜RESOLVED｜公共生命接口拒绝开放请求，真实挂起与恢复取得证据

- [HKVitalityFlow.cpp:189](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L189) TryPayHp 和 [255行](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L255) TryRecoverHp 均先查 OpenRequest。独立 PayOpen 拒绝支付/回复且保持数值与原序号。
- 独立 [RealListenerSuspensionA02A07H12H15Death](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR5Test.cpp#L391) 实际指定与命中分别挂起，A07未结不扣血；H12/H15 独立根实际挂起恢复并栈清零；非终局死亡专属 M11 挂起时装备未提前清理，子树完结清余区。上轮验收缺口已补齐。第6轮为 08 新增的监听费用与计次实现缺陷见该 ID，避免重复分配问题。

#### M4-R1-08｜P1｜OPEN｜逐名名单及部分真实断言已通过，数据驱动、武将主动技能和新运行期费用续点仍未等价

- [M4_MIGRATION_53.md](../../M4_MIGRATION_53.md) 逐名结构继续为53唯一行，台账名称/行号冲突0、报告中旧名缺0。#98、#106、#166 具体上一轮反例已通过。C1 真正 H12 监听 OnActivate/OnSuccess 满血回复失败计次对照以及 C2 丢牌、摸二、限次与回合重置均有实际执行，不能再称仅直接操作注册表。
- **独立实测 CostSubtreeOrder**：[HKBattleFlowWindows.cpp:661～690](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L661) 确认技能时 CommitCardMove(..., true) 可推弃牌子窗，却未等待子树结清便清原请求并 ExecuteWindowListenerAction。真实付最后一张手牌的摸2技能触发 M07 空手挂起，当前请求确实是空手确认，但手牌已为2（期望0）。违反 B74 新事件先完整结算再恢复父事件；若后续效果也压子窗还可能使续点颠倒。
- **独立实测 MandatoryCost**：[HKBattleFlowWindows.cpp:556～574](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L556) 必选者直接执行，选牌费用只在 HandleWindowDecision 的可选确认支路检查；配置带费用的强制摸2监听，开局受理并真实支付体力触发 H12，未支付任何牌却直接手牌1→3。旧批准 [HeroKillS20R2HardeningTest.cpp:523](../../../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L523) 明确要求带选牌费用的强制技在受理前拒绝、零损耗零计次及后续战斗可继续。此缺陷是本轮新接入费用机制的正常非法定义门禁，依 007-R3-01 当期交叉承接处理。
- **#67 数据定义错配仍存在（源码与旧批准断言核查）**：[HeroKillS19BDispatcherTest.cpp:310～390](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L310) 通过局内 CardsById 改 Damage 1→2、DrawCount 2→3 和 AttackRange 1→2，按真实用牌入口消费参数；现 [HKTrickFlow.cpp:25](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L25) CARD_DEMO_DRAW_TWO 固定2并拒绝任何3，FHKBattleFlowStartConfig 只有装备规则映射，未见局内可变牌效果参数。固定卡牌规则防自报正确，但无法替代数据定义参数变动测试。#68 旧救援 Heal2/Heal5/非法 Heal0 等亦需按实际局内定义迁入当期断言。
- **#109 武将主动技能入口错配（源码与旧批准断言核查）**：旧 [HeroKillS22CoverageTest.cpp:333](../../../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L333) 加载谋士并在出牌阶段主动 TrySetActiveSkillIntent/TryCommitActiveSkillIntent（无体力费用、非法目标拒绝且费用留手）；新 [HeroKillM4FullMigration53Test.cpp:295](../../../Source/HeroKillTests/Private/HeroKillM4FullMigration53Test.cpp#L295) 将同效果挂 H12，测试先支付体力触发。限次和弃一摸二子断言已实测，真正主动技能入口、目标/费用契约仍未迁移。不得用扣血触发夹具替代原主动技能有效断言。
- **验收**　先固化 CostSubtreeOrder、MandatoryCost，统一真实选牌费用与强制受理门禁、支付子树续点，按真实候选和即时资格执行/计次；补局内牌定义参数变动的真实派发（含 Damage、DrawCount、AttackRange、Heal 合法非法变化）和谋士实际主动技能入口/目标/限次费用回归，更新53项映射到具体有效断言。既有名单、C1/C2 正例和已经核销的 01/04/05/07 不重做；M5 概率/多来源承接按定稿。

#### M4-R1-09｜RESOLVED｜维持第5轮核销

- M2-D02 核销不变；D03 当前业务帧证据保留、M5 剩余来源帧继续 DEFERRED。两项用例独立全绿。

### 独立复测

| 核验项 | 独立结果 |
| --- | --- |
| StaticGuard | Tools/Scripts/StaticGuard.bat，282手写文件，最长993行，ERROR 0 / WARN 0 / INFO 40，退出0。 |
| 编译 | Tools/Scripts/BuildEditor.bat，UE 5.4.3，D:GaUEEngineUnrealEngine-5.4.3-release，HeroKillEditor Win64 Development，退出0；临时探针因 UBT 默认缓存未重编，使用同引擎 Build.bat -NoUBTMakefiles 实际编译链接通过，VS2022 14.38.33145、Windows SDK 10.0.19041.0；撤出探针后同参数重新链接退出0。 |
| 独立全量 | [352/352](../../../AutomationReports/Run_20261224_100749_44f0f2/index.json)，失败/漏跑/警告0，脚本0。M3 295、R5 346、R6自测352三基线逐名缺0；M4 57新增，36行矩阵与 Fuzz 全绿。 |
| 上轮反例 | HeroKill.M4.ReviewR5.DiscardSelf / BindPhase / PayOpen 三项均 Success；PhaseRootAndTightBudget、JudgmentMoveBudgetAndSubtrees、RealListenerSuspensionA02A07H12H15Death 三项独立集成用例也均 Success。 |
| 新探针 | Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.M4IndependentReviewR6，[报告](../../../AutomationReports/Run_20261224_100953_18057d/index.json)，发现3、0成功/3失败/0漏跑，UE255、脚本1。临时源码已撤出并重新链接。 |
| Git | git diff --check、git diff --cached --check 零空白错误；HeroKillBattle.h 和174项旧批准测试源未改，无构建脏产物入库。 |

**本轮新增独立反例复现条件**（均沿用 HeroKillM4ReviewR5Test.cpp MakeConfig：牌表不洗牌、红桃7、真人席0我方先手、其余席敌方，4血、Play、每席开局1张；单独开局）：

- HeroKill.M4IndependentReviewR6.GroupSubset：BattleId/Seed=99403，3席，牌表 CARD_SAVAGE、CARD_OTHER_1～5；实体烽火 ActorSeat=0，Kind=GroupSavage，EffectiveCardId=CARD_SAVAGE，第一张实体作底牌，TargetSeats={1}，Amount=1。实际受理，依次放弃开放的无懈和群攻响应，另一合法席2体力保持4。预期完整结算该目标（3血），或不合法遗漏目标在提交前拒绝留底牌。
- HeroKill.M4IndependentReviewR6.CostSubtreeOrder：BattleId/Seed=99401，2席，牌表 CARD_OTHER_0～3；席0 H12 Actor 可选监听 COST_DRAW，Self、DrawCards、IntParam=2、bAskConfirm=true、bRequireDiscardCost=true、LimitPerTurn=1；席0 M07 Affected 可选 SuspendConfirmOnly 监听 WAIT_EMPTY。TryPayHp(0,1) 打开 COST_DRAW，提交当前合法确认与唯一手牌作费用。实际进入 WAIT_EMPTY 挂起时手牌2，预期0且待子树结清才摸二。
- HeroKill.M4IndependentReviewR6.MandatoryCost：BattleId/Seed=99402，2席，同牌表；席0 H12 Actor、Self、bMandatory=true、DrawCards IntParam=2、bRequireDiscardCost=true、bAskConfirm=true；启动对局后 TryPayHp(0,1) 触发。实际无需费用/确认便从1手牌增至3，预期禁用/拒绝非法强制费用配置或在受理时跳过无收益。现有场景内支付命令应能正常继续。

上述三案为动态实测；其他剩余问题为旧批准有效断言、实际入口与源码对照，未逐案动态穷举。

### 归档及下一步

- [第3轮归档](../2026-12-24_StepM4_第3轮整改与独立复审审核/INDEX.md) 已存在 INDEX（15行）、IMPLEMENTATION（95行）、REVIEW（102行）、STATUS（17行），独立核对相对文件链接全部存在、根索引有入口、九项问题与报告/反例保留，活动区仅第4～6轮。原正文未进入Git独立快照，无法逐字节比较历史版本。
- M2-D02保持核销，M2-D03/04/05 原边界不变，暂不进入 M5。后续交接前须完整归档第4轮及更新索引。

**下一份提示词**

读取 CRDocs，按 REVIEW.md 第6轮只整改 M4-R1-02/08 两项 OPEN 具体残余。固化 GroupSubset、CostSubtreeOrder、MandatoryCost 三条新独立反例；普通群攻真实合法目标全集及座次顺序，统一监听费用受理/子树结清与实际计次；补局内牌定义参数变动和谋士真实主动技能目标/费用/限次有效断言，更新53项映射。保留已核销其余7个问题 ID、M2-D02、全部352项现有回归及M5延期边界。第7轮送审前完整归档第4轮，五项硬门禁通过后交接L2独立复审，不自行APPROVED，暂不进入M5。
