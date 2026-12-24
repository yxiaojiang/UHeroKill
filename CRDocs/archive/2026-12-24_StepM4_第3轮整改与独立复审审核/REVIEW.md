# 独立审核记录（REVIEW｜第 3 轮归档完整正文）

## 第 3 轮｜Step M4（HK-CORE-007｜Review Tier: L2）

- **日期／分支**　2026-12-23／codex/architecture-eval
- **结论**　**REJECTED（0 P0 / 9 P1 / 0 P2）**。前两轮全部 7 项独立反例的整改均获确认，原 M4-R1-01～09 的当期验收条件仍有残余，保持 OPEN，不重复分配 ID。
- **范围及依据**　12 个 M4 内核文件、6 个测试文件与 HKEventFrame.h 枚举扩展；[007 定稿](../../../PlanDocs/HK-CORE-007/PROPOSAL.md)、[内核设计](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[28C-08](../../../PlanDocs/HK-CORE-006/Steps/28C-08.md)、[28C-09](../../../PlanDocs/HK-CORE-006/Steps/28C-09.md)、[28C-10](../../../PlanDocs/HK-CORE-006/Steps/28C-10.md) 及 M2-D02/D03 当期条件。
- 独立全量 342/342 通过，新增独立普通业务反例 0/4 通过。以下明确区分独立实测与源码核查，M5 多来源/概率/观察者全链维持原承接阶段。

### 逐项复核

#### M4-R1-01｜P1｜OPEN｜轮限反例修复，阶段根预算和事件身份仍可被替换

- **已通过**　RoundLimit 固化回归、同局六阶段及自动延时、D03 修正、跨回合额度重置，新增轮限/双空、非归属席死亡移出待轮转席。保留这些已验证子项。
- **剩余**　[HKBattleFlowTurns.cpp:402](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L402) 已建立阶段根、推进 T05/T06/T03/T04；[HKDelayedFlow.cpp:81](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L81) 在阶段栈为空后 TryBeginDelayedJudgmentPhase 又认定新根、ResetDiagnosticAndCommand 重置预算并递归 Advance；[HKBattleFlowKernel.cpp:430](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L430) 空栈 PushFrame 直接覆盖 CurrentRootEventId，阶段前半部所耗预算、根身份与输入无法贯穿延时和其他阶段窗口。源码核查。
- **验收**　区分独立外部根与生命周期内部子树，复用唯一推进循环；比对 T 阶段→延时→无懈/判定→恢复的根/父 ID、预算和请求顺序。阈值前后无重置，保留 M3 阶段续点、B132 及轮限等已通过断言。

#### M4-R1-02｜P1｜OPEN｜两条本轮前置预检反例修复，合法锦囊身份与目标仍可绕过

- **已通过**　FreeTrick、InvalidLogicalMetadata、非回合席主动杀、跨座底牌、假零底牌来源等正式固化反例独立通过。零底牌和多底牌授权、逻辑元数据预演已改善。
- [HKTrickFlow.cpp:106](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L106) 只根据字符串黑名单识别基本牌，未由真实牌定义校验 Kind、合法效果与目标；119～130 行查存活但不拒绝重复目标，后续按重复项分别结算。
- **实测 TrickIdentity**　无中生有实体牌，EffectiveCardId= CARD_DEMO_DRAW_TWO，自报 NormalDamage、攻击另一席、不许无懈，TryBeginTrick=true、目标4→3血、底牌离手（应拒绝且零变化）。
- **实测 DuplicateTrickTarget**　普通伤害锦囊指定 {1,1}，TryBeginTrick=true、同席4→2血（应拒绝、保持4血）。正常接管导致的重叠两刀是有明确规则的例外。
- **验收**　真实牌定义与当前授权能力决定类别、效果参数、底牌、合法目标唯一性/上限及距离。所有无效元数据写前拒绝，固化两条新反例，并保留合法多目标、原全部预检反例。

#### M4-R1-03｜P1｜OPEN｜互斥载荷和药牌核验改善，求药支付子树仍可能未结即回血

- **已通过**　原非法追杀选择重试、裸暗牌 ID 拒绝，以及新增防具/实体双声明拒绝与普通药、鸩杀、授权零底牌检查。
- [HKVitalityFlow.cpp:740](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L740) 救援 CommitCardMove(..., true) 可压支付监听子窗，773～781 行未待支付子树即清请求、调用 TryRecoverHp；若 H15 亦开窗，前一子窗还未处理，支付效果与回血时序颠倒。783 行在回血失败后仍返回 true。该正常救援组合属 B74/B81 与 09.05～07 现有范围，源码核查。
- **验收**　救援支付、子树结清、实时资格重验、实际回血与 H15 子树具有显式顺序；复测末手药触发空手挂起→恢复→回血监听→原濒死，非法拒绝保持原请求、支付失败/终局正确封口，无重复收费。保留前两轮通过的响应反例。

#### M4-R1-04｜P1｜OPEN｜M06 预算反例修复，J04 判定仍先移牌后超限

- **已通过**　BudgetM06 固化用例与致死伤害预算1不扣血均独立通过，真实批次预演、攻击/锦囊联合预留和改判单批原子移牌已有实质进展。
- [HKJudgmentFlow.cpp:173](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L173) 翻牌先 CommitCardMove(..., false)，203 行才发布并收费 J04 窗口；未联合预留实际需要的判定窗。改判423/440 行移牌窗口与 J06 连续压入，未分别等子树结清、也未联合预留。
- **实测 BudgetJ04**　MaxRootBudget=1、席0有实际匹配的 J04 监听，发起正常判定。TryBeginJudgment=false，但摸牌堆由2→1、原堆顶牌已离堆（预期原牌留摸牌堆、张数2）。
- **验收**　将本笔实际事实和必须匹配的窗口统一写前预算，补齐判定翻牌/改判/取牌及前序已落地效果的边界，J04 反例及支付监听组合断言牌、预算、事实与根/父子号，保留 M06 和致死预算已通过子项。

#### M4-R1-05｜P1｜OPEN｜门神绑定、B76/B87 与 B289 有改善，沉鱼范围主体错误

- **已通过**　群攻第一项反死发起者后截断、门神强制接管再询问新目标、B87 连续转回与最终防御、B289 未授权和多目标拒绝等通过。
- [HKStrikeFlow.cpp:628](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L628) 取沉鱼响应席支付牌，却在 643～650 行以原出杀者 Ctx.Input.AttackerSeat 检射程及距离，亦可能依据原攻击的 bIgnoreDistance 跳过检查。B216～221 要求沉鱼发动者支付后的攻击范围，原出杀者距离不参与。HKBattleFlowTypes.h:396 沉鱼付牌默认 false，既有沉鱼技能明确要求支付一张手/装备牌；[HKBattleFlowTurns.cpp:51](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L51) 绑定接口可直接赋予门神能力，缺当前真实门神来源与合法选择阶段的授权。
- **验收**　按支付席重算沉鱼攻击范围；验证出杀者够不到但沉鱼够得到允许、反向拒绝，弃本人武器/进攻马导致射程变动，以及无费用拒绝。门神绑定必须来自真实授权来源；保留合法重叠和死亡解绑。其余已通过的 B76/B87/B289 子项不重复提出。

#### M4-R1-06｜P1｜OPEN｜判定开窗与原子改判增加，正常放弃取牌会重复询问

- **已通过**　08.08 原防具双空反例保持，J03/J04/J06/J07/J08 开窗、天香手/装备支付以及改判单批原子移动均有实质整改。
- [HKJudgmentFlow.cpp:284](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L284) J07 后直接签发 JudgeTakeCard 时设 Step=4；[298～307 行](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L298) 该 Step 在放弃后因 bFinalCardTaken=false 再次签发同样请求。
- **实测 JudgmentTakeDecline**　正常红色判定，允许座0取得最终牌，向当前 JudgeTakeCard 交合法放弃，SubmitDecision=true，但请求仍开、栈深1（预期一次放弃正常结束、栈深0）。
- **验收**　取牌续点只发一次且单消费，含 J07 监听有/无挂起；取得和放弃各自结清同一判定，唯一归属清理与 J08；保留防具/天香/改判通过证据，J04 预算关联 R1-04。

#### M4-R1-07｜P1｜OPEN｜零底牌事实/伤后冻结增加，实际指定命中与死亡清理仍缺子树续点

- **已通过**　授权零底牌 C03、提前冻结伤后候选、H12/H15 事实编号、部分生命监听改进已独立回归。
- [HKStrikeFlow.cpp:287](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L287) A02 指定目标以及 554～562 行 A07 命中均以 false/false 调 PublishSingleFact，只记事实便继续流程，尚未实际派发相应可执行窗口。
- [HKVitalityFlow.cpp:832](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L832) 非终局死亡专属移牌 860 行可开监听窗，却直接在866～898行清剩余三区，未等死亡专属子树结清，亦忽略两次 CommitCardMove 返回；违反 B74/B83 和 09.08 的先专属后清余牌。212/253 行公共 TryPayHp/TryRecoverHp 只返回 PublishSingleFact，独立调用不初始化独立根且不推进实际子窗。源码核查。
- **验收**　按目录开实际指定/命中、支付/回血及死亡合法窗口；真实子树挂起，非终局专属交接→子树完整结清→才清余牌和来源，终局禁止玩法。断言身份、实际数值、顺序及禁止重复副作用。

#### M4-R1-08｜P1｜OPEN｜映射表与三项专项测试进展明确，逐名有效断言仍不足

- **已通过**　47 项新内核用例，Migration53 三项专项聚合用例、补充 09.02 子案、装备/延时、状态到期与原反例通过。
- 第3轮 IMPLEMENTATION.md 的 97～110、144～174 行号范围聚合映射未逐个列旧 fullTestPath 和实际断言位置。正式台账首次承接栏中 86 条含 M4（含 M2 先验/M5 复验的共享子断言），与 [007 VALIDATION.md:63](../../../PlanDocs/HK-CORE-007/VALIDATION.md#L63) 的分类 53 项有口径差异。应按定稿 53 项及明确当期的跨阶段子断言核对具体名，不将 86 条都强制拆出独立测试。
- **实质功能证据缺口**　旧 [HeroKillS19BDispatcherTest.cpp:102](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L102) 经真实默认数据快照、统一用牌派发检验十示范牌，含偷/弃牌；新 [HeroKillM4FullMigration53Test.cpp:56](../../../Source/HeroKillTests/Private/HeroKillM4FullMigration53Test.cpp#L56) 所对应仅射程/测试直移装备及延时抵消两案。新枚举存在 NormalDiscardOrSteal（HKBattleFlowTypes.h:301），HKTrickFlow.cpp:397～500 实际逐类型执行无釜底/探囊，直接推进目标。这是当期已承诺的基础牌功能缺失，与 TrickIdentity 实测缺失真实牌种派发相互印证。
- 旧 [HeroKillS20SkillActivationTest.cpp:561](../../../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L561) 比较 OnActivate/OnSuccess 失败计次与重试，被映射至防具 08.08 与聚合 S20ToS21，无对应有效计次断言；如果某断言属于 M5 概率管线，应显式列待验边界而非计已迁入。
- **验收**　逐名确定 53 项与实际断言/行号、报告；补真正缺失十示范牌/数据驱动及当期核心计次和连锁语义。共享用例可复用，无须重复测试，但每个旧有效断言要可追溯；M5 专项按正式边界留证。

#### M4-R1-09｜P1｜OPEN｜白名单和真实混栈已大幅补齐，紧预算交牌与同类跨帧还需验证

- **已通过**　独立全量中 M2D02 的 R4 逗号/引号单项真实响应拒绝、R5 普通响应成功与嵌入零字符拒绝、三路诊断差分通过；M2D03 已真实借刀→杀→防具判定/改判→伤害→濒死→真人终局，栈/池/请求清零，另验同种 SequentialDiscardSelect 请求新序号旧令牌拒绝。
- **M2-D02 余项**　旧 [HeroKillS19AWhitelistDiagTest.cpp:73](../../../Source/HeroKillTests/Private/HeroKillS19AWhitelistDiagTest.cpp#L73) R5 含紧预算普通白名单合法交牌触发子事件超限 vs 含零字符非法交牌保持原请求两类结果；新 [HeroKillM4MigrationRegressionTest.cpp:179](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L179) 合法交牌对照使用预算16，191～205紧预算仅放弃。编码及匹配核心通过，旧批准紧预算交牌的两类边界未等价证实；以新帧成本构造同等不足的真实合法交牌及拒绝对照，关联 R1-04，避免机械要求新旧数字预算相同。
- **M2-D03 余项**　同文件268～295实际是同一顺次双弃帧内两次选牌，不是05.18两个业务帧同种请求。Part A 跨帧重答原借刀请求仍为不同种类/旧序号。补不同真实帧同种请求新序号配旧令牌的拒绝及原请求保留；B76/B289 及剩余帧按当前和 M5 边界验证。
- 两项保持 DEFERRED，已通过的具体路径可作为后续核销证据。

### 独立命令及证据

| 核验项 | 结果 |
| --- | --- |
| StaticGuard | 279 个手写文件，最长993行；ERROR 0 / WARN 0 / INFO 40。M4 Windows817、Strike905、Vitality907 超过内核设计800行目标，仍未触1000/1500红线；下次对应职责整改评估拆分，单独不作 L2 阻断。 |
| 编译 | Tools/Scripts/BuildEditor.bat，UE5.4.3（D:\Ga\UEEngine\UnrealEngine-5.4.3-release），HeroKillEditor Win64 Development，退出0；实际编译临时探针/链接成功，VS2022 14.38.33145、Windows SDK 10.0.19041.0。 |
| 独立全量 | [342/342](../../../AutomationReports/Run_20261223_205248_364dcf/index.json)，失败0、未跑0、警告0、脚本退出0；比对 M3 295、M4 R2 338 两基线逐名缺0；新增 M4 47项，Fuzz、前两轮7项固化反例及 M2-D02/D03 两测试通过。 |
| 第3轮独立反例 | Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.M4IndependentReviewR3，[独立报告](../../../AutomationReports/Run_20261223_205433_aa1aea/index.json)，0成功/4失败/0漏跑，UE退出255、脚本退出1。 |
| Git | git diff --check / git diff --cached --check 无空白错误。18个新增手写文件、HKEventFrame.h 枚举改动与 CRDocs；原174项和 HeroKillBattle.h 无修改、无构建脏产物入库。 |

**4 条独立反例复现条件**：各案单独开局，沿用 MakeReviewProbeConfig，BattleId/Seed=99123，座0真人先手座1敌方各4血，固定牌表 CARD_STRIKE、CARD_DODGE、CARD_OTHER、CARD_STRIKE（红桃7，不洗牌，默认开局各2张、Play开始）。

- HeroKill.M4IndependentReviewR3.TrickIdentity：首牌改 CARD_DEMO_DRAW_TWO，席0消费该牌自报 Kind=NormalDamage、EffectiveCardId=CARD_DEMO_DRAW_TWO、TargetSeats={1}、bCanBeNullified=false；返回true，席1血3且底牌离手（期望false、4、留手）。
- HeroKill.M4IndependentReviewR3.DuplicateTrickTarget：首牌改 CARD_TRICK，席0消费该牌 Kind=NormalDamage、TargetSeats={1,1}、bCanBeNullified=false、Amount=1；返回true，席1血2（期望false、4）。
- HeroKill.M4IndependentReviewR3.BudgetJ04：OpeningCardsPerSeat=1、MaxRootBudget=1，座0固有强制 J04 监听 Actor→Self、SuspendConfirmOnly，正常判定 JudgeSeat=0、RequiredColor=Red；返回false但摸牌堆2→1，原堆顶离区（期望2、原牌仍在堆）。
- HeroKill.M4IndependentReviewR3.JudgmentTakeDecline：OpeningCardsPerSeat=1，JudgeSeat=0、RequiredColor=Red、bAllowTakeFinalCard=true、TakeFinalCardSeat=0；提交当前 JudgeTakeCard 身份 bAccept=false；返回true但原判定未结，HasOpenRequest=true、帧深1（期望false、0）。

临时探针源码已撤出工作树，报告与复现条件留存。其余剩余问题为源码路径和已采纳契约对照，未逐案动态穷举。

### 延期、归档及下一步

- M2-D02/D03 仍 DEFERRED，已验证路径及剩余条件见 R1-09；D04/D05 以及 M5/M6、实机 UI/Shipping 保持原边界。
- 当前仅 1～3 轮，无需提前归档。**第4轮写入前须先将第1轮 REVIEW/IMPLEMENTATION/STATUS 轮次记录完整归档至 CRDocs/archive/，更新根索引后再写第4轮。**
- 下一轮聚焦原 9 个 ID 的具体余项与四条新反例，保留前两轮全部已通过子项。

**下一份提示词**

读取 CRDocs，按 REVIEW.md 第3轮仍 OPEN 的 M4-R1-01～09 整改，只处理已列剩余问题；固化 TrickIdentity、DuplicateTrickTarget、BudgetJ04、JudgmentTakeDecline 四条新反例，补齐同局根/父子续点、真实派发、53项逐名有效断言及 M2-D02/D03 当期剩余核销证据。第4轮交接前先完整归档最旧第1轮并更新 archive/INDEX，保留既有通过用例，经编译、全量回归、红线与 Git 门禁后送独立复审。暂不进入 M5，不自行 APPROVED。
