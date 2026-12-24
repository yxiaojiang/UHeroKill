# 独立审核记录（REVIEW） — Step M4 第 2 轮完整归档

## 第 2 轮｜Step M4（HK-CORE-007｜Review Tier: L2）

- **日期／分支**：2026-12-23／`codex/architecture-eval`
- **结论**：**`REJECTED`**（0 P0 / 9 P1 / 0 P2）。第 1 轮 `M4-R1-01`～`09` 均有实际改进，但仍有该 ID 的当期验收条件未满足，保持 `OPEN`；未新增重复 ID。
- **范围**：第 2 轮 12 个 M4 内核文件及 5 个测试文件、M2/M3 已验收底座、28C-08/09/10 主体、M4 53 项逐名迁入、M2-D02/D03。依据 [007 定稿](../../../PlanDocs/HK-CORE-007/PROPOSAL.md)、[内核设计](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md)、[正式迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[28C-08](../../../PlanDocs/HK-CORE-006/Steps/28C-08.md)、[28C-09](../../../PlanDocs/HK-CORE-006/Steps/28C-09.md)、[28C-10](../../../PlanDocs/HK-CORE-006/Steps/28C-10.md)。
- 独立全量 **338/338** 通过；第 1 轮三项反例在正式新增用例中通过，包括未知动作之后用原序号重试。新增独立普通路径反例 **0/4 通过**，涉及轮数终局、无来源零底牌锦囊、非法逻辑牌元数据、M06 监听写前预算。本轮保留第 1 轮原审核记录。

### 第 1 轮问题逐项复核

#### M4-R1-01｜P1｜OPEN｜同局阶段已贯通，M3 轮末胜负、阶段窗口、根预算等契约仍缺失

- **已修复子项**：新增 [HKBattleFlowTurns.cpp:32](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L32) 六阶段、自动延时结算、跨回合杀次数归零，测试 `UnifiedSixPhaseTurnAndDelayedAndQuotaReset` 实际通过。同局基本转移与攻击请求阻止阶段推进已验证。
- **未闭合**：MaxRounds 在 HKBattleFlowKernel.cpp:182 赋值，HKBattleFlowTurns.cpp:236～291 轮转到下一席只递增轮数，没有 M3 已验收的轮限和双空零进展平局。M3 真实处理参见 [HKTurnPhaseFrames.cpp:278](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L278)；M4 默认开局直入 Play，所建六阶段没有 M3 的 D01 摸牌替代、D03 修正、D04 写前窗和完整阶段边界发布（对比 HKTurnPhaseFrames.cpp:140～190）。HKBattleFlowTurns.cpp:75～94 普通摸牌直接沿用 CurrentRootEventId（上个业务根），没有为独立阶段操作初始化新根预算，弃牌亦未在写前初始化预算；轮转 PendingSeatsThisRound 未移除已死的非当前席，轮计数可迟滞。仍是平行重写的部分回合逻辑，未继承已验收 M3 生命周期。
- **独立实测 RoundLimit**：2 席、MaxRounds=1、BaseDrawPerTurn=0、开局各 1 张、从 Start 开始，摸牌堆还有牌，依次合法推进及结束出牌，两席完整一轮后仍 InProgress。
- **整改验收**：将同局阶段功能补到已验收 M3 契约（真实阶段事实/窗口续点、跳阶段/整回合、到期清理、轮限/双空、存活轮计数、B132、根预算身份）。复跑 RoundLimit，并以同一 M4 对局执行 M3 07.01～11 和相关迁入必要断言，尤其摸牌替代/修正挂起、非归属席死亡后的轮计数和跨根预算独立。

#### M4-R1-02｜P1｜OPEN｜原两条非法发起反例已通过，完整用牌支付预检仍可绕过

- **已修复子项**：非回合席主动出杀、实体 ID 99999 的锦囊、跨座位底牌、未授权假杀来源、未授权多目标回归均独立通过。
- [HKTrickFlow.cpp:62](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L62) 仅在底牌非空才查存在/去重/归属，没有零底牌授权、牌种/真实转化、普通目标数量与合法目标检查；131～148 行非法原目标静默过滤。任意牌或空牌可构成调用方指定的锦囊效果。[HKStrikeFlow.cpp:129](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L129) 只在单底牌验证牌种，二张以上没有合法转化能力/费用校验；[HKBattleFlowWindows.cpp:205](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L205) 通过 CardId.Contains 推断牌种或自报已授权 SourceKey 无条件通行，尚无正式定义的合法 0..N 及支付条件。HKStrikeFlow.cpp:186～222 在帧栈、额度变化后构造逻辑元数据，若 EffectiveCardId 为空，写点拒绝但此前状态污染。
- **独立实测 FreeTrick**：正常先手主动发无任何实体底牌、无 SourceKey、不可无懈的一点普通伤害锦囊，TryBeginTrick 返回 true，目标 4→3 血。
- **独立实测 InvalidLogicalMetadata**：合法实体杀、目标 1、EffectiveCardId 设为空，TryBeginStrike 返回 false，帧深度和出杀额度均为 1（预期均 0）。
- **整改验收**：从真实受检动作/来源派生牌种、花色、使用方式、有效牌名、允许的底牌数量、目标和费用；零底牌只能由当前授权能力产生。所有预检错误必须在改状态、分配帧和序号前返回，以四条正负用牌路径复验之前及本轮独立反例，保留 M3 只读原子门禁。

#### M4-R1-03｜P1｜OPEN｜部分响应门禁和原请求重试已修复，统一合法响应仍未闭合

- **已修复子项**：独立全量中原 InvalidChoiceRetry 已正常保留请求序号 2，原序号放弃重试成功；顺次双弃裸暗牌 ID 被拒绝；决斗/群攻加入牌种检查。
- [HKVitalityFlow.cpp:576](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L576) 普通求药仅在提供牌号时验证归属，不检查该牌是否药或能够合法转化，空牌号直接进入 TryRecoverHp；533～573 行鸩杀也只检查持有者，非药的普通手牌照样能触发鸩杀。普通求药的可接受载荷没有授权零底牌来源条件。符合当前 09.05～07 的正常响应范围。
- [HKStrikeFlow.cpp:602](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L602) 选择防具虚闪时未拒绝同时声明实体闪；639～650 行实体闪只按白名单，不处理合法转化或完整费用。[HKBattleFlowKernel.cpp:668](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L668) 仍缺统一载荷互斥/令牌绑定的当前窗口提交门禁。追杀 725～735 行先推进父目标再调用会进一步预检的子入口；受理失败没有通用原子回退。
- **整改验收**：用当前请求的实时授权能力解析药/鸩杀/谪仙、杀闪转化、借刀/追杀的真实费用，拒绝无来源空给、错牌、双重声明、错误旧令牌等，并证明零副作用后同序号可重试。已通过的三条旧反例保留。

#### M4-R1-04｜P1｜OPEN｜三段式预留已引入，部分真实事实窗口仍先写后扣预算

- **已修复子项**：致死伤害预算 1 预留濒死帧失败时目标血量未扣；Advance 现在对预计子事件号、未消费结果及 Faulted 做检查/封口。
- [HKBattleFlowWindows.cpp:132](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L132) 硬编码的移牌预算时刻列表遗漏 M05/M06/M12/M15/M17/M18/M19/C06/C07/C09/T14 等写点实际投影；[HKCardMoveWritePoint.cpp:389](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L389) 每次手牌数变化就生成 M06。CommitMoveBatch 已落地后，PublishAndPushWindow 才判断匹配窗口超限并封口。摸牌列表亦遗漏 D06/D07/D08/M06。提前按全场同名监听估算也可能为本次根本不匹配的候选错误拒绝。
- **独立实测 BudgetM06**：MaxRootBudget=1，席 0 注册 M06 监听（Actor 关系、Self 效果目标、强制 SuspendConfirmOnly），合法实体杀。根帧用完预算，TryBeginStrike 返回 false，但底牌离开手牌且额度变 1（预期底牌留手、额度 0）。独立证明 R1-04 的核心前置原子门禁仍失效。
- [HKVitalityFlow.cpp:490](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L490) 已进入濒死后另收死亡确认帧，需明确费用不足时已落地前序与本次尚未提交的界线；[HKJudgmentFlow.cpp:332](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L332) 改判新牌和旧牌分两次写批，后一子树预算不足可能留下前半次替换。
- **整改验收**：使用实际预演批次与可执行匹配候选取得完整必要预算，通过同一事务预留/提交/派发，避免散列时刻枚举遗漏；用 M06 与其他遗漏投影、有/无可执行监听、全部真实移牌/摸牌/改判及生命入口验证阈值与原子性。须复验根预算耗尽前后额度、牌、血、事实、RNG 及诊断，错误父子号、双消费与故障封口。保留上一轮已通过的预算 1 致死反例。

#### M4-R1-05｜P1｜OPEN｜群攻 B76、门神接管后重询及 B87 多次转移路径已增加，合法费用/绑定生命周期仍未受检

- **已修复子项**：群攻第一项目反死发起者停止后续并 N2 回收，已绑定门神强制接管后再向新目标询问沉鱼，B87 三次转移及单目标 B289 约束新增回归通过。
- [HKStrikeFlow.cpp:393](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L393) 在绑定分支之外仍保留未绑定盟友可任选接管的分支（413～435）；MenShenProtectedSeat 只为静态配置，没有指定者到期/死亡解绑。沉鱼 [HKStrikeFlow.cpp:551](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L551) 接受目标仅查存活、不同及已历链，未校验 B216～221 的本人手牌/装备支付、模拟支付后射程和多目标不得转入未历的其他已锁目标。合法门神重叠与沉鱼禁重应分开。
- [HKVitalityFlow.cpp:376](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L376) B87 改为目标数组成员和根预算检查，仍没有真实曼舞费用/能力授权、最终受伤方防御重验（281～299 直接扣血）。单目标 B289 布尔可由普通攻击输入自报，单目标数量校验不足以证明已授权绝击特例。
- **整改验收**：门神依法绑定和到期清理，强制接管不走普通任选；沉鱼按支付模拟后合法范围、已锁目标与回链规则逐次重验；B87 有合法费用与当前能力、最终防御重验、原伤害来源和增伤一次，B289 仅真正特例。以真实最小技能定义验证并保留本轮群攻、门神与三次转移正例。

#### M4-R1-06｜P1｜OPEN｜强类型判定修复误计虚闪，天香费用/改判和 J 族派发未闭合

- **已修复子项**：HKStrikeFlow.cpp 防具仅 Matched 计闪，双空对应 08.08 新反例独立通过，判定回收改经写点并补 J03/J04/J06/J07/J08 事实数量。
- [HKJudgmentFlow.cpp:274](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L274) 天香费用由 bBeforeJudgeCancelRequiresCard 可选（默认 false），仅接手牌，293 行费用移动明确不派发。B183～185 要求支付本人一张手牌或装备实体，装备效力即时失效、记录空手与失装备，首位支付后停止后问。
- [HKJudgmentFlow.cpp:118](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L118)、158、192、239、265、387 行 J 族事实均 PublishSingleFact(..., false, false, ...)，仅写历史，不开放对应监听子树。J07 在目录是最终判定后时刻，需要固定最终牌、有效花色、点数和结果，[同文件 239 行] 仅塞结果整数，不能替代完整判定历史事实。改判分两独立批次并只派旧牌，340～354 行新牌移动不派发；前置预算和正常子树见 R1-04。
- **整改验收**：合法天香付手/装备→完整支付子树→取消/留置，零费用拒绝且原请求保持；强类型结果保留。J 族按目录分类、固定真实最终属性与身份并实际开窗，改判两牌原子移动并在子树结束前不询问后席；继续检查双空、取消与翻黑不误计、有效花色、取牌后独一去向/收尾。

#### M4-R1-07｜P1｜OPEN｜逻辑牌与实伤历史投影部分接入，唯一生命写点和派发仍存在缺口

- **已修复子项**：实体攻击、锦囊、手闪新增 C03/C05 LogicalCard 元数据，伤害提交点提前锁定事实投影、H11/H13 批次与 H15/L09/L12 编号对齐，部分正常收尾支持派发，既有测试通过。
- [HKStrikeFlow.cpp:202](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L202) 合法授权零底牌且无额外费用时整个 LogicalCard 写点分支被跳过，C03 仍缺失；[HKTrickFlow.cpp:159](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L159) 同理。A 族指定/命中等关键事实、真实逐目标及收尾事件不能用字符串日志充抵。
- [HKVitalityFlow.cpp:177](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L177) 支付体力直接写血且 H12 只记录事实不派发；204～232 行回血直接写血，H15 推窗口使用不计费模式。普通求药及死亡专属清区走不派发写点（573/602/690/728），当前业务重要的空手、装备和死亡专属子树可能被绕过；伤后历史只能锁投影，监听候选直到 PublishAndPushWindow/StepWindowFrame 才收集，不能证明濒死前历史资格冻结并按 B79 双点重验。
- **整改验收**：按 C/A/H/J/N 目录及 09 真实断言统一生命写点、完整逻辑牌/零底牌事实、历史资格冻结、实时复核与受检派发，保留正常 ExitClean、终局 AbortClean 分离；验支付/流失/实回、救援后按点效果、合法收尾子树、死亡专属与终局禁止效果的因果链。

#### M4-R1-08｜P1｜OPEN｜53 项旧批准测试仍无逐名、逐有效断言迁移证据

- **已修复子项**：M4 测试从 40 增至 43 项，新增固化反例，08.08、09.03、10.01 等补充子案，原 174 项旧用例原名未变，全量通过。
- 执行记录仍按业务域宣称覆盖 53 项，没有逐名对应的新入口与断言位置。M4 需要按 [007 PROPOSAL.md:67](../../../PlanDocs/HK-CORE-007/PROPOSAL.md#L67) 及 [TEST_MIGRATION_REGISTER.md](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) 立即迁入 53 项旧批准有效断言；[HeroKillM4MigrationRegressionTest.cpp:251](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L251) 两项汇总迁入仍不足以证明十牌、装备变动、数据驱动、S20/S21 全套真实攻防连锁等。
- 09.02 的 A～E 中真实复仇判定后选择整批弃两手、反击支付并形成真实攻击/红杀强命、第三方资格和禁止副作用仍未逐案举证；源代码和本轮 4 个反例也证明当前聚合测试覆盖不足。M5 承接的具体四象限和特殊观察者断言按台账保持边界。
- **整改验收**：逐名提供 53 项 → 新真实入口及断言位置、报告，完成 M4 当期语义；逐行审计 36 行的正式并列子案、禁止副作用及事件号，不得用测试设值或受控事实代替真实业务。

#### M4-R1-09｜P1｜OPEN｜R4/R5 与跨类型真实混栈加强，旧有效断言和同种请求隔离尚未完整复验

- **已修复子项**：R4 现在走真实杀/锦囊路径，R5 对照使用同一局号和种子，三路编码差分、放弃超限不扣血；M2-D03 真实借刀→杀→伤害→濒死四层混栈及真人死亡终局清零，较上轮直接强设死亡已有实质改善。
- [HeroKillM4MigrationRegressionTest.cpp:72](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L72) R4 只放弃防御，名单为 CARD_A/CARD_B，未按旧批准断言实际尝试在含逗号或引号的单项名单交正常实体闪/无懈并确认拒绝保留请求，再与合法多项对照。R5 142～174 行没有断言提交返回、支付差值、原序号；普通项只凭开放请求消失判为合法，预算故障亦会清请求（182 行），因此证据不足。另 HKBattleFlowKernel.cpp:709～716 若处理器中触发预算故障并返回 false，导致该合法触发操作没有追加 InputSequence，须结合 R1-04 修复完整诊断。
- 同文件 223～247 行跨帧仍是原借刀序号和不同 Kind 重答；没有同种请求配当前序号旧令牌的真实复验。四层新增真业务混栈没有进入防具判定分支，P2 判定配置未实际被本例使用。M2-D03 部分剩余来源帧本可由 M5 接续，当前业务帧义务仍需完成。
- **整改验收**：针对旧 R4/R5 全量有效断言真实入口逐项正负对照，固定局号种子，精确验合法支付与拒绝零变化/原请求、三路编码与完整输入序列。M2-D03 复跑同种请求错帧旧令牌、多类型含真实判定的混栈、真实终局清零和 B76/B289 规则，不提前核销 M5 边界。两项保留 `DEFERRED`。

### 独立验证

| 核验项 | 独立结果 |
| --- | --- |
| 静态检查 | `Tools/Scripts/StaticGuard.bat` 278 个手写文件，ERROR 0 / WARN 0 / INFO 38。 |
| 编译 | `Tools/Scripts/BuildEditor.bat` UE 5.4.3，路径 D:\Ga\UEEngine\UnrealEngine-5.4.3-release，HeroKillEditor Win64 Development，退出 0；临时探针新增后实编/链接通过，VS2022 14.38.33145、Windows SDK 10.0.19041.0；撤出临时探针后再次编译链接成功（退出 0）。 |
| 全量 | 独立 [报告](../../../AutomationReports/Run_20261223_202842_66ebe4/index.json) 338 Success、0 Failed、0 NotRun、0 Warning；M3 295 项和 M4 第1轮 335 项分别逐名差集缺 0，新增 M4 43 项，三条正式加固用例及 Fuzz.RandomActionsInvariant 均 Success。 |
| 独立反例 | `Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.M4IndependentReviewR2`，[报告](../../../AutomationReports/Run_20261223_203023_129a6f/index.json)，发现 4 项，0 成功/4 失败/0 漏跑（UE 退出 255、脚本退出 1）。 |
| Git | `git diff --check` 和 `git diff --cached --check` 无空白错误；核对 17 个手写新增文件、旧 HeroKillBattle.h/174 原批准测试无变更，无构建产物入库。 |

**独立反例复现条件**：各案单独新开局。沿用 HeroKillM4ReviewHardeningTest.cpp 的 MakeReviewProbeConfig，BattleId/Seed=99123，座0真人我方先手、座1敌方、两人4血、固定牌表依次 CARD_STRIKE/CARD_DODGE/CARD_OTHER/CARD_STRIKE（红桃7），不洗牌，默认开局各2张、从 Play 开始。

- `HeroKill.M4IndependentReviewR2.RoundLimit`：改 MaxRounds=1、BaseDrawPerTurn=0、OpeningCardsPerSeat=1、bStartInPlayPhase=false；用 TryAdvancePhase 和 TryEndPlay 逐步合法推进，一整轮后仍 InProgress（预期终局）。
- `HeroKill.M4IndependentReviewR2.FreeTrick`：ActorSeat=0, Kind=NormalDamage, TargetSeats={1}, bCanBeNullified=false, Amount=1, BackingCardIds 空、SourceKey 空；TryBeginTrick=true，目标血量3（预期 false、4）。
- `HeroKill.M4IndependentReviewR2.InvalidLogicalMetadata`：Attack seat 0、目标{1}、第一张手牌作底牌，EffectiveCardId 空字符串；TryBeginStrike=false，但帧深度1、杀额度1（预期均0）。
- `HeroKill.M4IndependentReviewR2.BudgetM06`：MaxRootBudget=1，席0固有监听 M06、Actor 关系、Self 目标、强制 SuspendConfirmOnly，使用第一张实体杀，目标1；TryBeginStrike=false，但底牌不再位于手牌区，杀额度1（预期手牌区、0）。

上述临时探针源码已撤出工作树，整改者可据报告及复现条件固化正式回归。其余缺口为明确源码路径和验收契约对照，尚未逐一动态验证。

### 延期及交接

M2-D02、M2-D03 仍 `DEFERRED`；M2-D04/D05 按既定 M5/M6 与 Step39 承接。本轮仅无头纯内存与源码证据，UI/实机、Shipping、M6 切流不在本轮验收。活动区仅第 1～2 轮，无需归档。

**下一份提示词**

`读取 CRDocs，按 REVIEW.md 第 2 轮仍 OPEN 的 M4-R1-01～09 整改。先复现并固化四条独立反例（RoundLimit、FreeTrick、InvalidLogicalMetadata、BudgetM06），补齐已验收 M3 同局契约、合法用牌/响应/费用、真正写前预算与事实/监听闭环，逐名映射 53 项及 M2-D02/D03 当期断言。保留已修复子项和全部旧批准测试，完成全量回归、编译、红线与 Git 门禁后交接第 3 轮；暂不进入 M5，不自行 APPROVED。`

> 更早的第 1 轮完整审核记录已按三轮规则归档至 [`archive/2026-12-24_StepM4_第1轮攻防伤害判定锦囊初审/REVIEW.md`](../2026-12-24_StepM4_第1轮攻防伤害判定锦囊初审/REVIEW.md)。
