# 独立审核记录（REVIEW）

## 第 9 轮｜Step M4（HK-CORE-007｜Review Tier: L2）

- **日期／分支**　2026-12-24／codex/architecture-eval
- **结论**　**APPROVED（0 P0 / 0 P1 / 0 P2）**。唯一残余 M4-R1-08 本轮 RESOLVED，九个问题全部核销。独立全量 365/365，上轮三个反例固化回归和本轮独立紧预算探针通过。
- **范围**　依据 [007 定稿](../../../PlanDocs/HK-CORE-007/PROPOSAL.md)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) 与 [第 8 轮复审](#第-8-轮step-m4hk-core-007review-tier-l2)，核验 M4 当期纯内存战斗流程和 #63/#68/#104/#105 残余，复跑既有回归并检查第 6 轮归档。

### M4-R1-08｜RESOLVED｜主动用牌定义、支付子树及唯一收尾闭环

| 旧断言 | 独立复核结论 |
| --- | --- |
| #63 启用回复定义及拒绝守恒 | [HKVitalityFlow.cpp:335](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L335) 将实体归属、阶段、目标、满血、已登记且启用的正数 Heal 检查放在开启根操作和写牌前。NoPeachDefinition 验证空定义表可开局，但真实桃缺失定义拒绝；部分定义表也拒绝未登记实体桃。对照禁用/Heal=0/非回复/无效实体/满血/他席负例，以及显式合法桃正例，核对体力、牌区、移牌序号、开放请求、帧、已用/预留预算、事实、诊断输入与三路随机流。[新增回归](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR8Test.cpp#L66) · [原批准断言](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L532) |
| #68 主动闪、定义、救援与选牌边界 | SelectCardAndDefBoundaries 通过实际杀/锦囊/药/判定摸牌四入口拒绝主动闪，并验证禁用杀/锦囊和缺失锦囊定义的写前拒绝。对同一三区选牌请求，验证暗手牌不公开实体号、装备公开、错答席拒绝、公开装备离区拒绝、暗手牌离区旧令牌拒绝、请求/序号/诊断输入/牌区原样及另一合法令牌完成；处理器同时核对选项原区域和当前区域。BadDiscardCount、Heal0 原请求保留、Heal2 救回、Heal5 封顶及既有多轮救援用例均通过。[新增回归](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR8Test.cpp#L336) · [原批准断言](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L432) |
| #104 主动判定摸牌及挂起恢复 | JudgmentResumeCleanup 分别验席1 改判挂起和末手 M07 支付子窗挂起，支付未结前无翻牌、原牌仍驻结算区；恢复后红判摸二、判定牌与使用牌各自回收到弃牌堆、请求和帧清零。正常红/黑判和非法目标仍通过。续点与判定父事件引用原用牌事件，判定与摸牌子树结束后按其归属回收底牌。[实现](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L705) · [新增回归](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR8Test.cpp#L250) |
| #105 主动桃支付、回复及收尾 | PeachPaymentOrder 验末手 M07 时仍3血、底牌在结算区且无 H15；支付树结清才回血，H15挂起时底牌仍在结算区，恢复后唯一弃置。同根事实、无残留请求、帧清零及支付子树触发真人死亡后禁止 H15 补发均通过。主动药正常消费、非法目标及满血拒绝持续通过。[实现](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L675) · [新增回归](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR8Test.cpp#L136) |

以上包含 NoPeachDefinition、PeachPaymentOrder、JudgmentResumeCleanup 三条前轮独立反例原语义。当前 [53 项映射](../../M4_MIGRATION_53.md) 有 53 个唯一行号及旧测试名，与台账一致，报告逐名均成功；本轮对上述四组剩余断言逐项追查了新版入口、测试配置、结果及旧边界。后续阶段实际集成和实机范围仍按计划承接。

### 回归及归档证据

| 核验项 | 独立结果 |
| --- | --- |
| 全量 | [独立 365/365](../../../AutomationReports/Run_20261224_113810_3b357f/index.json)，脚本退出0，失败/漏跑/警告均0；M3 295、R8独立361、R9自测365逐名缺0；36项矩阵（08/09/10各12项）、Fuzz.RandomActionsInvariant 与四项 ReviewR8 全部通过。 |
| 独立紧预算探针 | [ContinuationBudgetSeal 1/1](../../../AutomationReports/Run_20261224_113932_9d5e0e/index.json)。根预算1时，主动桃与判定摸牌均先合法支付并挂起 M07；恢复后分别在 H15／判定帧需要超预算时封口，保留原用牌根命令，帧/请求/活动池归零，体力不变且无提前 H15/J04。两种真实场景用临时用例验证，探针源已撤出。 |
| 已核销项 | M4-R1-01/02/03/04/05/06/07/09 维持 RESOLVED；原阶段根/紧预算、群攻目标与完全免疫、求药支付、判定移牌预算、门神绑定、判定放弃单消费、开放请求门禁/真实监听续点、白名单及跨帧回归保持通过。M2-D02 的两类响应白名单诊断用例通过，核销维持。[原独立核销记录](../2026-12-24_StepM4_第5轮整改与独立复审审核/REVIEW.md) |
| 编译 / 红线 / Git | UE 5.4.3，D:/Ga/UEEngine/UnrealEngine-5.4.3-release，HeroKillEditor Win64 Development，BuildEditor.bat 退出0；同引擎 -NoUBTMakefiles 编译链接探针及撤出后重链接均退出0，VS2022 14.38.33145、Windows SDK 10.0.19041.0。StaticGuard 285文件、最长993行、ERROR 0 / WARN 0 / INFO 42。git diff --check 与 git diff --cached --check 通过，HeroKillBattle.h 及 174 项旧批准测试源码无改动。 |
| 第6轮归档 | [索引](../2026-12-24_StepM4_第6轮整改与独立复审审核/INDEX.md)、REVIEW（82行）、IMPLEMENTATION（25行）、STATUS（17行）四文件及根索引齐备，所有相对文件链接有效，独立复查了第6轮状态、九个问题 ID、352/352 报告及三个失败探针的复现条件；原活动正文无独立 Git 快照，未做逐字节比对。活动区第7～9轮。 |

### 审核边界与交接

- M2-D03 的 M5 剩余来源帧、M2-D04 和 M2-D05 保留原边界。当前验收为纯内存无头，UI、实机联调、Shipping 与切流留在各自阶段。
- 本轮仅回写 REVIEW.md 和 STATUS.md。送审 IMPLEMENTATION 第9轮含少量 NUL/BEL 控制字符；DEFERRED 里的第5轮核销旧锚点已随该轮移入归档，以上复核表给出可直接追溯的归档入口。这两处记录格式问题不影响 L2 业务结论。
- **暂不进入 M5。** 保留第7～9轮活动记录与上述证据，等待用户指定 M4 收口安排。

---

## 第 8 轮｜Step M4（HK-CORE-007｜Review Tier: L2）

- **日期／分支**　2026-12-24／codex/architecture-eval
- **独立结论**　**REJECTED（0 P0 / 1 P1 / 0 P2）**。M4-R1-02 核销，M4-R1-08 仍 OPEN，其余七项维持 RESOLVED。上轮 AllImmune、BadDiscardCount 两条反例均已固化并独立通过。独立全量 361/361，新增三个普通业务探针 0/3 通过。
- **依据**　[007 定稿](../../../PlanDocs/HK-CORE-007/PROPOSAL.md)、[验收分类](../../../PlanDocs/HK-CORE-007/VALIDATION.md#L63)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[B74/B108/B173 玩法裁定](../../../.claude/contexts/requirements-2026-12-18.md)。复审限于第 7 轮两项残余、指定四组旧断言与第 5 轮归档。

### M4-R1-02｜RESOLVED｜完全排除后无合法目标的锦囊写前拒绝

[HKTrickFlow.cpp:308](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L308) 在预演移牌、重置根诊断及预留预算前确定 PreResolvedTargets，空集合直接拒绝。休养按实际剩余目标查受伤状态。独立 AllImmune 验证返回 false、底牌留手、帧深/新增事实/预算均为零；GroupSubset 的合法部分免疫、逆时针目标全集及 B76 既有回归保持通过。本项核销，正式多来源组合仍按原阶段承接。

### M4-R1-08｜P1｜OPEN｜主动用牌入口已接通，缺失定义与挂起收尾仍违反验收契约

| 旧台账 | 已独立确认 | 剩余有效断言与证据 |
| --- | --- | --- |
| #63 启用回复定义及拒绝守恒 | 主动入口的禁用覆盖、Heal=0、非回复实体、无效实体 ID 在写前拒绝；现有断言检查血量、手牌、摸牌堆、事实和已用预算。 | **NoPeachDefinition 实测**：旧 [HeroKillS19ARegressionTest.cpp:545](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L545) 要求空定义表开局兼容，但真实桃主动用药必须拒绝。新 [HKVitalityFlow.cpp:345](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L345) 在查不到定义时按固定桃名回退 Heal=1；两席空定义表、席0为3血时实际受理、血量3→4、底牌离手。本轮“缺失”测试是不存在的实体 ID，无法证明有效实体的缺失定义拒绝。还需补同一拒绝路径的弃牌、移牌序号、请求/根、输入诊断及随机流守恒断言。 |
| #68 救援与选牌边界 | BadDiscardCount 已复测，釜底／探囊局内 Count=2 都写前拒绝留手，旧数量缺口核销。Heal0 保原请求、Heal2 救回、Heal5 封顶，09.05/07/10 濒死及 B81 用例保持通过。 | 旧 [HeroKillS19BDispatcherTest.cpp:485](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L485) 与 [647～709 行](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L647) 另含主动闪、禁用/缺失定义、错响应席、公开装备与暗手牌在同一个选牌请求内离区、原序号/历史守恒以及另一有效令牌继续。新代码有请求身份及实体归属校验，已有裸 ID 与跨请求旧令牌回归，未在当前 #68 落点找到逐条等价的同一请求候选失效、合法续答及定义边界断言。不要用 M5 全量观察者要求扩张这一条普通业务交互。 |
| #104 判定摸牌示范牌 | 不停顿正例按固定牌表红判、实体和判定牌进弃牌堆、摸到两张预期牌、C03/J07 各一次；黑判零摸，非法目标拒绝留手，正负均通过。 | **JudgmentResumeCleanup 实测**：席1有改判能力，主动用牌正常挂起 JudgeModifyCard，放弃后红判奖励两牌到手、栈深0，但用牌实体未进入弃牌堆，仍滞留原使用事件结算区。[HKJudgmentFlow.cpp:149～170](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L149) 只在初次入口同步跑尽时回收 UseEvId；后续 SubmitDecision 恢复仅清判定事件。该实际业务应在恢复后按同一父事件完成实体唯一去向。 |
| #105 合法/非法主动实体桃 | 正常顶层消费实体、C03、回血 H15、自回1、弃置、栈清零以及非法目标/满血拒绝均通过。 | **PeachPaymentOrder 实测**：有明确启用 Heal=1 定义，3血席0以末手桃发动。进入 M07 空手确认窗时实际已经变4血，底牌也已离开使用结算区。[HKVitalityFlow.cpp:379～391](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L379) 移牌子窗入栈后立刻 TryRecoverHp 与回收，违反 B74 的子树结清顺序。应在挂起期间保留原血量与仍属事件的底牌，子窗完结后执行回复，再待 H15 等合法子窗完结才收尾。 |

53 项名单重新比对，53 个唯一行号和旧名与正式台账一致，独立报告全部发现并通过。表中明确标注了分别运行、只对照源码与尚缺动态等价证据的范围。已有全部旧名成功以及本轮四个定向用例成功，不足以核销上表残余。

**整改验收**　保持空定义表可开局，真实用药以有效且启用的局内回复定义为准。让主动桃、判定摸牌以可恢复的同根续点处理底牌支付、子树、收益和唯一收尾，核对正常、真实挂起/恢复、终局/故障清理。固化本轮三探针，并补齐 #63 守恒及 #68 已列旧业务负例与可继续性证据。保留本轮两条过审反例、实体主动入口正负例和已通过数据参数回归。

### 独立复测与第 5 轮归档

| 核验项 | 独立证据 |
| --- | --- |
| 静态红线 | Tools/Scripts/StaticGuard.bat，284 手写文件，最长993行，ERROR 0 / WARN 0 / INFO 41，退出0。 |
| UE 编译 | 本机 UE5.4.3，D:GaUEEngineUnrealEngine-5.4.3-release；BuildEditor.bat 对 HeroKillEditor Win64 Development 退出0。同一引擎 Build.bat -NoUBTMakefiles 实编并链接三个独立探针，VS2022 14.38.33145 / Windows SDK 10.0.19041.0，探针撤出后同参数重新编译链接退出0。 |
| 独立全量 | [361/361](../../../AutomationReports/Run_20261224_104521_8cdc0c/index.json)，失败/漏跑/警告0，脚本0；M3 295、R7 357及R8自测361三个基线逐名缺0，M4新增66，36项矩阵和 Fuzz 全绿；AllImmune、BadDiscardCount、ActivePeachAndEnabledHealDef、JudgmentDrawDemoCard 全部 Success。 |
| 新独立探针 | Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.M4IndependentReviewR8，[报告](../../../AutomationReports/Run_20261224_104653_7ba4f3/index.json)，发现3、成功0、失败3、漏跑0，UE255/脚本1；临时源码已撤出。 |
| Git | git diff --check、git diff --cached --check 通过；HeroKillBattle.h、174 项旧批准测试源码未变，无构建产物入库。 |
| 第5轮归档 | [归档 INDEX](../2026-12-24_StepM4_第5轮整改与独立复审审核/INDEX.md)、REVIEW（89行）、IMPLEMENTATION（15行）、STATUS（17行）齐备，根索引和相对文件链接均有效，原九项问题、三个反例、结论/报告和 M2-D02 核销可追溯；该轮未提交历史字节快照可直接比照。活动区仅第6～8轮。 |

**独立探针复现条件**（沿用 HeroKillM4ReviewR7Test.cpp MakeConfig，两席各4血、真人席0先手、Play、不洗牌、红桃7、开局各1牌；独立开局）：

- HeroKill.M4IndependentReviewR8.NoPeachDefinition：BattleId/Seed=99601，首牌 CARD_DEMO_PEACH、其后 CARD_OTHER_1～3；不登记任何牌效果定义，设席0为3血，TryPlayPeachCard(0, 首牌, {0})。实际 true、回至4且桃离手；批准断言预期 false、3血、留手。
- HeroKill.M4IndependentReviewR8.PeachPaymentOrder：BattleId/Seed=99602，同牌表、明确登记桃 Heal=1，席0为3血；注册席0 M07 Affected→Self 可选 SuspendConfirmOnly，SkillId=WAIT_PEACH_COST。使用唯一手牌桃，打开该请求时实际已4血、底牌不在结算区；期望3血、底牌仍在结算区，等待子树完成。
- HeroKill.M4IndependentReviewR8.JudgmentResumeCleanup：BattleId/Seed=99603，首牌 CARD_DEMO_JUDGMENT_DRAW，后接 CARD_OTHER_1～4；席1 bHasJudgeModify=true。席0主动用首牌，当前改判响应放弃；栈清零、红判摸2均通过，最终用牌实体未入弃牌堆，期望完成回收。

### 交接与下一份提示词

M4-R1-01/02/03/04/05/06/07/09 已核销。M2-D02 保持核销，D03/D04/D05 原阶段边界继续；UI/实机/Shipping 后续阶段验收。

读取 CRDocs，按 REVIEW.md 第8轮仅整改仍 OPEN 的 M4-R1-08。固化 NoPeachDefinition、PeachPaymentOrder、JudgmentResumeCleanup；严格启用回复定义门禁，给主动桃和判定摸牌补正确的支付子树、挂起恢复与唯一底牌收尾，补齐 #63/#68/#104/#105 已列剩余有效断言。保留已核销八项、M2-D02、两条已通过反例及全部361项回归。第9轮送审前完整归档第6轮，五项门禁通过后交接独立 L2 复审，暂不进入 M5，不自行 APPROVED。

---

## 第 7 轮｜Step M4（HK-CORE-007｜Review Tier: L2）

- **日期／分支**　2026-12-24／codex/architecture-eval
- **独立结论**　**REJECTED（0 P0 / 2 P1 / 0 P2）**。M4-R1-02、08 的上一轮具体反例均已固化并通过，但保留的正式规则及旧批准有效断言仍有两条独立动态反例与具体迁移缺口；原七项 RESOLVED 保持。独立全量 357/357。
- **依据**　[007 定稿](../../../PlanDocs/HK-CORE-007/PROPOSAL.md)、[正式验收分类](../../../PlanDocs/HK-CORE-007/VALIDATION.md#L63)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[28C-08](../../../PlanDocs/HK-CORE-006/Steps/28C-08.md)、[28C-09](../../../PlanDocs/HK-CORE-006/Steps/28C-09.md)、[28C-10](../../../PlanDocs/HK-CORE-006/Steps/28C-10.md)、[B108/B168/B173 玩法裁定](../../../.claude/contexts/requirements-2026-12-18.md)。仅以 M4 已采纳业务及迁移范围作为 L2 门禁，M5/M6 来源、概率、观察者和切流仍按原计划。

### 两项残余复核

#### M4-R1-02｜P1｜OPEN｜群攻全集缺漏已修复，完全排除目标后的空集合仍可消耗锦囊

- [HKTrickFlow.cpp:270～294](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L270) 从存活席位生成规范逆时针全集，烽火/万箭除己、五谷/休养含己，非空申报遗漏/附加/乱序拒绝；空申报自动生成。独立 [HeroKillM4ReviewR6Test.cpp:53](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR6Test.cpp#L53) GroupSubset 原案拒绝留手、乱序拒绝、空集合自动派生全目标、部分免疫合法正例均通过。上轮烽火少打一人缺陷核销。
- **独立实测 AllImmune**：两席局真实 CARD_SAVAGE，唯一其他席在本次锦囊 ImmuneSeats 中并被用作完全排除目标；TryBeginTrick 实际 true、底牌离手，尽管 ResolvedTargets 为空。B108 无合法目标禁用，B173 仅剩完全禁选目标不能用；应区分完全排除与仍可被合法指定但仅免伤/无收益。[HKTrickFlow.cpp:295](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L295) 检查的是过滤前 EffectiveTargetSeats，而 [437～453行](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L437) 在预算预留后再过滤，全部排除也直接压帧支付。该普通单挑目标边界为当前 B108/B173 明文规则，仍属 L2。
- **验收**　把完全排除后的实际合法目标集合及合法改写在提交前确定，最终无合法目标时原子拒绝、底牌留手且无帧/事实/额度或预算变动；保留合法单/多目标、部分免疫、仅免伤仍可用及 B76 已通过回归。用最小隔离夹具固化 AllImmune；正式能力来源组合保留 M5 承接。

#### M4-R1-08｜P1｜OPEN｜数据变动、主动技能、费用子树成果通过，旧批准 Count!=1 与部分真实示范牌有效断言仍欠缺

- [HKBattleFlowWindows.cpp:504](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L504) 费用子树结清后重验候选并执行；[27行](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L27) 与 [587行](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L587) 过滤非法带选牌费用强制定义。独立 CostSubtreeOrder 确认末手支付空手挂起时手牌0，恢复后才摸2；MandatoryCost 确认无免费收益/无计次且正常战斗继续。两条上轮反例通过。
- [HeroKillM4ReviewR6Test.cpp:229](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR6Test.cpp#L229) #67 已实际变更 Damage 1→2、DrawCount 2→3（冲突旧值拒绝）、AttackRange 1→2；#68 Heal0拒绝原请求、Heal2救回、Heal5封顶实际通过。[325行](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR6Test.cpp#L325) #109 真正出牌阶段 TryActivateActiveSkill，无额外扣血、自身/他人目标正负对照、弃一摸二、限次与回合重置均通过。上述具体有效断言已验收，不重复要求。
- **独立实测 BadDiscardCount**：#68 旧批准 [HeroKillS19BDispatcherTest.cpp:593～635](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L593) 明确 Count !=1 的过拆定义拒绝且零变化；当前 [HKTrickFlow.cpp:265](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L265) 用局内 DiscardCount>0 无条件覆盖固定1。[305行](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L305) 只核对外部 Amount 是否与该定义一致，不能阻止非法定义本身。实测配置 CARD_DEMO_DISCARD_ONE 的局内 DiscardCount=2、提交同值，TryBeginTrick true、底牌离手、帧深2，期望 false、留手、帧0。此为原批准 #68 的明确负例，不能由其他合法数据驱动参数的新增测试抵消，也关联 #98/106 一张弃取契约。
- **53 项逐名及有效断言复核**：脚本逐行核对 [M4_MIGRATION_53.md](../../M4_MIGRATION_53.md) 53唯一 ID、53旧名与台账一致、报告发现/成功均有；53行均有实际测试文件引用，所有引用文件均存在并有本轮报告成功用例。结构完全通过。语义核查发现 #68 上述实际反例，以及 #63/#104/#105 的明确旧验收路径缺失：
  - #63 [HeroKillS19ARegressionTest.cpp:532](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L532) 正式主动用药要求仅启用且有回复定义、空/缺失/禁用/非回复定义拒绝并保持血、牌区、移牌序号、预算、历史/随机流；现映射 [HeroKillM4FullMigration53Test.cpp:374](../../../Source/HeroKillTests/Private/HeroKillM4FullMigration53Test.cpp#L374) 直接 TryRecoverHp，09.05/11 为濒死/回复数值。局内 Heal0 校验是救援入口，不能证明真实主动药且禁用定义守恒。应明确 M4 最小牌定义启用/合法效果门禁；旧完整数据加载、多来源与跨层连接按 M5/M6 推进。
  - #104/#105 [HeroKillS22CoverageTest.cpp:113～147](../../../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L113) 十示范牌真实用牌要求主动桃消费实体并自回1，以及 CARD_DEMO_JUDGMENT_DRAW 真正消费实体、红判弃牌后按固定顺序摸两张。现 [HKBattleFlowKernel.h:64～76](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L64) 提供数值回复、独立四步判定、延时、锦囊等入口，但未见主动药牌支付/定义校验及判定摸牌示范牌完整串联；HKTrickFlow 的牌规则亦无 CARD_DEMO_JUDGMENT_DRAW。对应 #104 仅指判定成功/改判/取牌，#105 仅指直接回复/求药。上述为源码与旧断言对照，当前未动态复验全部53行所有原有效断言，不能认定整体语义核销。
- **验收**　固化 BadDiscardCount，将已核销的真实 Damage/DrawCount/AttackRange/Heal 合法数据覆盖与明确非法弃取数量区分；以实际入口补齐 #63/#104/#105 和 #68 旧有效缺口，尤其主动实体药与判定摸牌各自真实消费、定义禁用/缺失拒绝和牌区/序号/预算守恒。对53行给出可定位的具体原有效断言和新断言位置，已有正确落点可复用，不重复新建测试；未派发真实示范牌断言须补齐，M5 多来源概率、跨层正式数据适配保持原范围。

### 既有核销项

M4-R1-01/03/04/05/06/07/09 全部保持 RESOLVED。独立全量中第1～6轮已经固化的用例、08/09/10 共36项矩阵、M2-D02/D03 和 Fuzz.RandomActionsInvariant 均成功。M2-D02 保持第5轮核销，M2-D03 本期证据保留、M5剩余来源帧继续 DEFERRED，D04/D05 按原阶段。

### 独立复测与归档

| 核验项 | 独立结果 |
| --- | --- |
| StaticGuard | Tools/Scripts/StaticGuard.bat，283手写文件，最长993行，ERROR 0 / WARN 0 / INFO 41，退出0。 |
| 编译 | Tools/Scripts/BuildEditor.bat，UE5.4.3（D:GaUEEngineUnrealEngine-5.4.3-release），HeroKillEditor Win64 Development，退出0；同引擎 Build.bat -NoUBTMakefiles 实编独立探针/链接成功，VS2022 14.38.33145、Windows SDK 10.0.19041.0；撤出临时探针后同参数重新链接退出0。 |
| 独立全量 | [357/357](../../../AutomationReports/Run_20261224_102205_2678d2/index.json)，失败/漏跑/警告0，脚本0；M3 295、R6 352、R7自测357三个基线逐名缺0；M4新增62个用例含36项正式矩阵。 |
| 上轮三反例 | HeroKill.M4.ReviewR6.GroupSubset / CostSubtreeOrder / MandatoryCost 全 Success；DataDrivenCardParams 与 StrategistActiveSkill 也 Success。 |
| 新探针 | Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.M4IndependentReviewR7，[报告](../../../AutomationReports/Run_20261224_102350_ffce85/index.json)，2项发现，0成功/2失败/0漏跑，UE255、脚本1。探针源码已撤出并重新链接。 |
| Git | git diff --check、git diff --cached --check 均通过；原 HeroKillBattle.h 及174项旧批准测试源无修改，无构建脏产物入库。 |
| 第4轮归档 | [归档 INDEX](../2026-12-24_StepM4_第4轮整改与独立复审审核/INDEX.md) 与原始 REVIEW（91行）、IMPLEMENTATION（109行）、STATUS（17行）四文件、根索引及相对文件链接齐备，历史 ID/结论/反例与报告可追溯。历史未提交Git，无原字节快照可直接比对。活动区严格第5～7轮。 |

**新增独立反例复现条件**（沿用 HeroKillM4ReviewR6Test.cpp MakeConfig，两席各4血、真人席0先手、Play 开局、固定红桃7、牌表不洗牌；每案独立开局）：

- HeroKill.M4IndependentReviewR7.BadDiscardCount：BattleId/Seed=99501，开局各2张，牌表 CARD_DEMO_DISCARD_ONE、CARD_OTHER_1～3；局内对应实体定义 CardEffectParamsByCardId[相同牌名].DiscardCount=2；ActorSeat=0、Kind=NormalDiscardOrSteal、EffectiveCardId=实体同名、首牌为底牌、TargetSeats={1}、Amount=2。实际受理、实体离手、帧深2；期望 false、牌留手、帧深0。
- HeroKill.M4IndependentReviewR7.AllImmune：BattleId/Seed=99502，开局各1张，牌表 CARD_SAVAGE、CARD_OTHER_1～3；ActorSeat=0、Kind=GroupSavage、EffectiveCardId=CARD_SAVAGE、首牌为底牌、TargetSeats={1}、ImmuneSeats={1}、Amount=1。实际受理且底牌离手，完全排除后没有实际合法目标；期望 false 且留手。免疫名单沿用执行者正例的同一隔离夹具输入契约。

### 交接

本轮仍 REJECTED；未修改生产业务代码；纯内存无头范围尚非 UI/实机/Shipping 终验。

**下一份提示词**

读取 CRDocs，按 REVIEW.md 第7轮仅整改 M4-R1-02/08 两项 OPEN 的具体残余，固化 AllImmune、BadDiscardCount 两项新增独立反例；在支付前确定完全排除后的合法目标，区分实际合法数据覆盖与 Count!=1 非法定义；补齐 #63/#104/#105/#68 真实有效断言（主动药、禁用/缺失定义、判定摸牌实体消费及非法数量、零副作用），逐名给出具体新旧断言落点和报告。保留已通过 GroupSubset/CostSubtreeOrder/MandatoryCost、局内参数变化与谋士主动技能，以及其他七项 RESOLVED、M2-D02、全部357项旧回归。第8轮送审前完整归档第5轮，五项硬门禁通过后交接独立L2复审，不自行 APPROVED，暂不进入M5。

---

> 第 6 轮及更早完整历史见 [第 6 轮归档](../2026-12-24_StepM4_第6轮整改与独立复审审核/REVIEW.md) 与 [归档总索引](../INDEX.md).
