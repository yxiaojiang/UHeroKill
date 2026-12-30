# HeroKill 原生 C++ 战斗内核整体体检记录

2026-12-29 · Codex 独立审核 · L2 · Step M1～M6 与 HK-CORE-008 · [HK-CORE-012 第 1 轮提案](../PlanDocs/PROPOSAL.md)

| 审核基线 | 内容 |
| --- | --- |
| 分支与范围 | `codex/architecture-eval`，Step 28B `e9f2c18` → `143f868ca9c98e171aa909258106b699396ee94f` |
| 产品边界 | Windows 离线单机，1 名真人与 1～6 名 AI 共用规则。遵循 [010](../PlanDocs/HK-CORE-010/PROPOSAL.md) 与 [Rules 第 9 条](../.claude/Rules.md#L68) |
| 审核方法 | 主树独立运行、77 文件清点及符号扫描、重点实现和测试深读、跨模块调用链与基线集合比对。原审核没有改动源码、测试、项目记忆或文档 |
| 证据限制 | 未逐行人工复核全部 35,267 行，未重新逐条对译 174 项旧断言。新增反例均为源码推演，未编写或实跑失败用例。未实测完整 UI、AI 整局、正式内容或 Shipping |

## 一、总体定性

**原审建议暂缓 Step 29A，先复核并修复成立的阻断项。** 未确认 P0。原审提出 6 组 P1、5 组 P2 和 5 项架构建议。P1-04、06 主要涉及验收门禁，P1-03 需分路径裁定。下列编号保留原审判断，供独立审核方逐项反证、拆分或调整等级。原审意见为 `REJECTED`，未变更 [M6 历史终审](../CRDocs/archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/INDEX.md) 或 [CRDocs 当前状态](../CRDocs/STATUS.md)。

本次主树 508 项全部通过。最可能影响实际对局的是跨局续点、五谷牌序和获得牌监听。建议保留统一内核，集中修正事件顺序和边界契约。

## 二、问题、复现方法与最小整改

### P1-01　M3/M5 · 主动技能挂起后同实例重开

**源码链**　[HKActiveSkillFlow.cpp:416-425](../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L416) 保存 PendingActiveSource、bPendingActiveSkillStart 和摸牌续点。[HKBattleFlowStartup.cpp:333-461](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L333) 重置了摸牌、席位、技能 ID、帧栈和请求，却遗漏前两个字段。[HKBattleFlowKernel.h:514-519](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L514) 以来源号非零判定有续点，[HKBattleFlowKernel.cpp:36-43](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L36) 拒绝外部动作，[HKBattleFlowTurns.cpp:442-452](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L442) 的正常推进也经过该检查。

**复现**　沿 [HeroKillS20SkillActivationTest.cpp:78-129](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L78) 付一摸二，停在第 127 行 D05 等待，换 BattleId 在同实例 TryStart 新局，从 Start 调用 TryAdvancePhase。对照同配置新实例。预期均能正常推进，复用实例按代码会被旧来源挡住。若先调裸 Advance，[HKBattleFlowKernel.cpp:529-583](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L529) 还可能提交缺失行动席与技能名的旧 S07/S08。未证实永久卡死。

**整改与反例**　复用 [HKBattleFlowKernel.cpp:130-156](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L130) 的续点清理职责，在开局校验全部通过后统一清空。分别测费用窗、S07、摸牌及追加效果等待时重开，核首动作、请求、来源、事实、预算、三流、审计与新实例一致。开局失败应保留旧局。[HeroKillM6Batch7AuditTest.cpp:605-622](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L605) 只覆盖前局业务已结清的情形。

### P1-02　M4/M5 · 五谷抢在用牌监听前取牌

**源码链**　[HKTrickFlow.cpp:653-709](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L653) 提交锦囊，C03 监听可能已压栈，随后立即 CommitDrawCards(false) 并写公开池，最后才 Advance。[HKBattleFlowWindows.cpp:211-215](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L211) 允许原生锦囊触发妙计，[HKWindowListenerExecution.cpp:77-110](../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L77) 执行摸牌。[HKTrickResolve.cpp:168-178](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L168) 到 N12 时牌池已经生成。

**复现**　沿 [HeroKillS28BRound3FixesTest.cpp:249-272](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L249) 装配行动席妙计，改用原生五谷，两席存活，牌顶依次 A、B、C，无其他取牌。按 [B74](../.claude/contexts/requirements-2026-12-18.md#L68)、[子树顺序](GameAtomicMoments.md#L140) 和 [妙计映射](../PlanDocs/HK-CORE-006/MAPPING.md#L63)，妙计应先拿 A，池为 B、C。当前推导池先取 A、B，妙计拿 C。可选用牌监听等待期间还应检查公开池是否提前可见。

**整改与反例**　把取牌、亮池放入锦囊帧可恢复步骤，前序子树结清后执行一次。核实体次序、接受与放弃、转化五谷不触发妙计、牌堆不足和多次恢复。总数及守恒相同无法排除错序。

### P1-03　M3～M5 · 事实已记录但监听缺失，部分摸牌缺前置请求

**A　取得结算底牌。** [HKWindowListenerExecution.cpp:237-261](../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L237) 的 ClaimSettlementBaseCard 用 CommitCardMove(false) 将牌交给角色。[HKCardMoveWritePoint.cpp:393-406](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L393) 和 [HKCardMoveWritePoint.cpp:436-448](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L436) 构造 M11/M12，[HKBattleFlowCardIO.cpp:180-206](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L180) 的关闭窗口分支只追加 PublishedFacts。与 [HKWindowListenerExecution.cpp:289-300](../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L289) 弃牌承接的 true 分支形成对照。

复现时让存活角色取得仍在结算区的致伤牌，同时注册按张或按批获得后回复。核对实际取得、M11/M12、回复、父帧恢复顺序。当前推导可能有牌有事实却无回复。已被先前来源取走的底牌不得重复取得。参考 [12.04～06](../PlanDocs/HK-CORE-006/Steps/28C-12.md#L43)。应核定该组合现有合法装配范围及批准的通用事件承诺。

**B　D04。** [目录要求每次请求](../PlanDocs/HK-CORE-006/CATALOG.md#L54)。[HKAtomicCatalog.cpp:84](../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L84) 登记 CommitDrawCards，[HKBattleFlowCardIO.cpp:209-248](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L209) 未发 D04。统一核的正常摸牌在 [HKBattleFlowTurns.cpp:242-272](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L242) 单独发出。另查 [HKBattleFlowKernel.cpp:552](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L552) 主动技、[HKTrickResolve.cpp:305](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L305) 锦囊、[HKWindowListenerExecution.cpp:110](../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L110) 妙计和 [HKSpecialInteractionFlow.cpp:603](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L603) 直接分配。逐例对照请求原因、数量、受益者、分配方式及等待前牌堆是否未动。需区分普通摸牌、直接分配和公开翻牌，防止正常阶段重复发布。

**C　同类排查，尚未逐项定错。** [HKTrickFlow.cpp:680](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L680)、[HKDelayedFlow.cpp:527-636](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L527)、[HKNullifyFlow.cpp:45](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L45)、[HKSpecialInteractionFlow.cpp:362](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L362) 也有关闭窗口的取牌、移牌或回收。逐项核实哪些业务事实应调度、哪些仅记账。保留用毕入堆不算弃置的规则。建议统一按事实类别及原因决定调度，禁止批量机械改为 true。

### P1-04　M4/008/M6 · 改判等待测试的证明范围

[HKJudgmentDecision.cpp:107-121](../Source/HeroKillCore/Private/Kernel/HKJudgmentDecision.cpp#L107) 将新牌入结算、旧牌入弃堆作为 RespondCard 整批提交。[HKCardMoveWritePoint.cpp:502-518](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L502) 仅对 DiscardEffect、DiscardPhase 发 M08。[HeroKillS28C10JudgeNullifyTrickTest.cpp:167-200](../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp#L167) 注释说 M08，实际注册 M02。[HeroKillS28ARegressionFixesTest.cpp:590-600](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L590) 的 6A 同样注册 M02。

**复现**　让席 1 有来源 A、B，席 2 有来源 A。席 1 用 A 换牌后，分别追踪旧牌实体、弃堆归属、相关监听和下一请求。普通翻牌同样有 M02，因此现有等待只能证明整批提交能阻塞。需独立判断 [B102/B103](../.claude/contexts/requirements-2026-12-18.md#L88)、[10.03](../PlanDocs/HK-CORE-006/Steps/28C-10.md#L44)、[J06](../PlanDocs/HK-CORE-006/CATALOG.md#L188) 是否要求 M08，或允许按改判原因精准识别旧牌的其他等价事实。

**建议**　优先补旧牌专属证据，核旧实体只弃一次、后席看到新牌、重复来源拒绝保号保牌、恢复不重付。普通翻牌与用毕回收不得误触发。原审按门禁缺口判级，未证明所有改判都必须发通用 M08。

### P1-05　M5/008 · 私密选项令牌跨席差异

[HKBattleFlowStartup.cpp:380-381](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L380) 初始化全局私密令牌。[HKNullifyFlow.cpp:102-122](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L102) 只为合格暗牌递增 NextPrivateOpaqueToken。[HKBattleFlowKernel.cpp:327-339](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L327) 保存选项，[HKBattleFlowDiagnostics.cpp:275-278](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L275) 把本席请求完整交给观察者。

**双局对照**　三席按 0、1、2 轮询，席 2 固定持一张无懈。仅交换席 1 一张普通暗牌与未公开的无懈，公开状态与手牌数相同，席 1 均放弃。席 2 自己的首个选项令牌分别为 N 与 N+1。该差异可由合法观察者数据读取，未验证桌面 UI 是否展示。依据 [008 B4](../PlanDocs/HK-CORE-008/PROPOSAL.md#L42) 核对可见字段边界。

[HeroKillM5R3VerificationTest.cpp:296-331](../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L296) 只比较轮询后的公共盲选令牌。建议按席隔离私密令牌或绑定请求与本席选项序号，补多层无懈、后续舍身、旧令牌拒绝和各席视图对照。

### P1-06　M2/M6 · 目录符号与实际归属

164 个编号齐全，58 种归属字符串。完整限定名复查发现 [HKAtomicCatalog.cpp:57-179](../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L57) 有 29 行将 FHKCardMoveWritePoint 写成 HKCardMoveWritePoint。分别为 57 G03、78 T14、85～88 D05～08、92～109 M02～19、114 C03、118～120 C07～09、179 L11。实际类见 [HKCardMoveWritePoint.h:151](../Source/HeroKillCore/Public/Kernel/HKCardMoveWritePoint.h#L151)，定义见 [HKCardMoveWritePoint.cpp:24](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L24)、[HKCardMoveWritePoint.cpp:531](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L531)、[HKCardMoveWritePoint.cpp:715](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L715)。按子串查找会掩盖缺失的 F。

L11 的实际发布位于 [HKDyingDeathFlow.cpp:640-649](../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L640) 的 StepDeathFrame。非终局死亡三区为空仍应发布，不能归到仅在有清区移动时才调用的 CommitMoveBatch。D04 另见 P1-03B。H16、L12 有明确夹具标记，排除在误报之外。

[011 第 7 批](../PlanDocs/HK-CORE-011/PROPOSAL.md#L78) 要求实际符号。[HeroKillM6Batch7AuditTest.cpp:135-154](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L135) 只验非空、禁词及若干重点名称。建议分别判定拼写、归属和门禁责任。全量核对完整符号与发布路径，保留查询、记录和夹具例外。原审按工程漏项计一组，未主张 29 个玩法故障。

### P2　局部偏差与覆盖不足

| 编号 | 证据和触发条件 | 处置建议 |
| --- | --- | --- |
| P2-01 | [HKTrickFlow.cpp:355-367](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L355)、[HKTrickFlow.cpp:501-518](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L501) 在扩目标后只要求至少一席三区非空。单目标拦截有效，多目标混选可能放过空席 | 先证明正式扩目标组合，再按逐目标资格或自动排除规则处理，覆盖转化与免疫改写 |
| P2-02 | [HKDecisionPolicy.cpp:49-176](../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp#L49)、[HKSpecialInteractionDecision.cpp:16-37](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionDecision.cpp#L16) 的合法拼点实体可夹带部分无关令牌、目标或排序字段 | 内部畸形组合，按 010 不阻断。按真实请求补拒绝与原号重试 |
| P2-03 | [HKTrickResolve.cpp:748](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L748)、[HKWindowListenerExecution.cpp:253-300](../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L253) 复用 StealTake。[HKCardMoveWritePoint.cpp:328-337](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L328) 将公共区原主 -1 与取得者不同也算 M09 | 核对五谷、继承、结算底牌和真正探囊。限定有效原主，未证明正式收益错误 |
| P2-04 | [HKBattleFlowKernel.h:684-685](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L684)、[HKBattleFlowKernel.h:758](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L758) 的 LastGroupTurn、LastGroupActor、bTestFailAfterDecisionCommit 未显式重置 | 仿用已有空牌名保护，故障开关仅测试。与 P1-01 同查。两个 bResuming 标志有作用域保护 |
| P2-05 | [HeroKillM6ScaleAndFuzzTest.cpp:493-510](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L493) 注释称 M02 与 MoveSeq 严格对账，实际仅检查 M02 大于零 | 独立计算批次及实体移动预期，勿把批次数直接等同实体数 |

**条件风险**　[HKTrickResolve.cpp:161-162](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L161)、[HKTrickResolve.cpp:369-393](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L369) 新决斗目标重设 DuelRound，未见同步清零 PublishedDuelRound。若允许多目标决斗，核第二目标首轮 N08。尚未确认正式组合，不计入阻断。

## 三、计划与决定对账

| 范围 | 原审判断 |
| --- | --- |
| M1 | 骨架基础门禁通过。帧池、父子号检查、KP08 有实际实现 |
| M2 | 目录与注册、排序、防重有实现，真实符号仍有 P1-06 |
| M3 | 六阶段、预检和牌区有回归，重开与非阶段摸牌见 P1-01、03 |
| M4 | 攻防、生命、判定、延时和锦囊已切流，P1-02～04 待核 |
| 008 | 正式入口与恢复已有实现，获得子树和 B4 仍需核对 |
| M5 | 配装、概率及持久化有证据，跨席私密数据与获得牌链待核 |
| M6 | 拆旧、数量、性能通过。目录、时点等价和挂起重开证据不充分 |

[007 台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) 174 个原名和 [006 矩阵](../PlanDocs/HK-CORE-006/Steps/28C-12.md) 159 个编号均见本次报告。历史 483 项缺失 0，新增 25。核对 [已采纳决定](../PlanDocs/DECISIONS.md) 时保留原 005 后续 573 行，不提前签收正式内容。

1A、2A、5A 的自定义延时受开发宏保护。3A 意图有设置、取消、提交和计次验证，待补挂起重开。4A 有等级和有效技能评估入口。6A 同席多来源及世代校验已实现，待核旧牌子树。7A 见 [HeroKillS25CrossSourceAndSwapTest.cpp:394-438](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L394) 的 Demo Merge 7500、Independent 5500 和 Official 禁叠装对照。

[延期清单](../CRDocs/DEFERRED.md) 中 M5-R1-03 群攻印作用域留 30F，M5-R8-10 强制概率标记留工具维护，M2-D05 Shipping 剔除留 Step 39。未发现可据此推迟本次全部发现的依据。

## 四、测试可信度与红线抽查

- **结构与正式链分列。** [HeroKillKernelPilotTest.cpp:22](../Source/HeroKillTests/Private/HeroKillKernelPilotTest.cpp#L22) 和 [HeroKillS28C05ControlledNestingA_Test.cpp:234-277](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L234) 能验证骨架、深层挂起与重复交付。[HKFramePool.h:50-123](../Source/HeroKillCore/Public/Kernel/HKFramePool.h#L50) 检查世代，[HKBattleFlowKernel.cpp:185-195](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L185)、[HKBattleFlowKernel.cpp:240-263](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L240)、[HKBattleFlowKernel.cpp:449-477](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L449) 对应封口、12 类帧释放、未消费子结果检查。[HKBattleFlowWindows.cpp:355-393](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L355) 处理事实重放。未穷举所有写前预留和部分提交失败。
- **真实动作。** [HeroKillM3MigrationRegressionTest.cpp:493](../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L493) 先出杀再支付虎符，[HeroKillS20SkillActivationTest.cpp:96-129](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L96) 核拒绝时牌区、费用、随机和次数，[HeroKillS25CrossSourceAndSwapTest.cpp:148](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L148) 核逐来源，[HeroKillS28C12FullChainA_Test.cpp:327](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L327) 核旧请求。另抽查 S19A、S24、S28A/B、M4/M5 及 S28C01～12。[HeroKillS28C12FullChainB_Test.cpp:590-675](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L590) 的台账发现检查不能证明所有原断言等价。未发现足以认定故意凑测的证据。
- **来源与决策。** [HKWindowScheduler.cpp:155-214](../Source/HeroKillCore/Private/Kernel/HKWindowScheduler.cpp#L155)、[HKWindowScheduler.cpp:433-459](../Source/HeroKillCore/Private/Kernel/HKWindowScheduler.cpp#L433) 区分 B68、单项放弃与支付取消。[HKSourceRegistry.cpp:142-206](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L142) 维护世代。[HKBattleFlowTypes.h:95-121](../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h#L95) 有 24 个非 None 枚举，未找到 StrikeArmorJudge 单独开窗，实际防具走 [HKStrikeResolve.cpp:550](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L550) 的 StrikeDodge 变体。[HKBattleFlowKernel.cpp:695-725](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L695) 校验身份、栈顶和 6A 专属候选。
- **概率与审计。** [HKProbabilityRuntime.cpp:39-48](../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L39)、[HKLoadoutFlow.cpp:453-455](../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L453)、[HKBattleFlowAuditRecords.cpp:263-267](../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuditRecords.cpp#L263) 共用窗口、来源、世代、处理器、事实键，未见耦合 LoadoutRollCount。PCG32 三流分离，均匀抽样按整除阈值拒绝。S10/S11、Q01～05 有独立审计写点，未见据此额外派发监听。[HeroKillM6Batch7AuditTest.cpp:297-373](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L297) 真实调用 SettleAndRecordBattleOutcome 并关库冷读。测试自行组装统计输入，查询重点是 SourceId、PlayerDeclined 和 EffectiveNaturalRolls，未证明正式整局适配的全部字段。
- **拆旧与隔离。** 基线到 HEAD 删除 64 个 Core 文件，生产模块未见旧战斗类型或旧头文件代码依赖。自定义延时及测试入口有宏保护，卡牌、规则、技能、印 JSON 和正常来源注册有保留号校验。未实编 Shipping。

## 五、独立运行实测

[本地主树 index.json](../AutomationReports/Run_20261229_195148_68c677/index.json) · 2026-12-29 19:52:38 · Windows 10 22H2 · UE 5.4.3。报告在本机生成，其他副本缺少时按同一基线重新跑并记录新路径。

| 检查 | 本次结果 |
| --- | --- |
| Git | 审核前后工作树干净，领先远程 1 个提交。工作树及 e9f2c18..143f868 的 git diff --check 均为 0 |
| Tools/Scripts/StaticGuard.bat | 286 文件，ERROR 0、WARN 0、INFO 13，退出 0。仅命令行输出 |
| Tools/Scripts/BuildEditor.bat | HeroKillEditor Win64 Development，Target is up to date，UBT 2.23 秒，退出 0。增量检查，未清理重编 |
| Tools/Scripts/RunHeadlessTests.bat | 508 个不同完整名，成功 508，带警告成功、失败、未跑、运行中均 0，累计 19.0318 秒，退出 0 |
| 专项成功数 | KP 8、M3 8、M4 45、HK008 29、M5 66、M6 13、S19A 13、S19B 6、S20 15、S24 7、S25 9、S28A 9、S28B 20、S28C01～12 共 159 |
| S19B.Fuzz | PCG199 双席 29 正常、B 组 1 截断，多席 30 正常。两组 A 截断、预算超限、故障均 0。[HeroKillS19BFuzzTest.cpp:725-740](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L725) 限定 A 组零截断 |
| 探针 | 双席/多席合法推进 5338/2946，旧号 243/756，错席 1962/756，嵌套 1096/508。双席装卸 74/32，非栈顶恢复 325 |
| M6.Fuzz | 20 种子全部结束，死亡 43、空手 47、判定 219、雷传递 115、跳阶段 45、回复 36 |
| M6.Scale | MoveSeq 增量 100000，M11、M08、M02 各 33350，20 牌守恒。3500 bp 自然判定 100000 次，命中 35153，5σ 区间 34246～35754 |
| KP08 | 200 次平均 0.0443 ms，P95 0.0478 ms，最大深度 5，峰值预算 8/256。基础移牌平均 0.0069 ms，P95 0.0076 ms |
| M6.Bench | 200 次平均 0.0804 ms，P95 0.0841 ms，峰值预算 2/256。两类基准场景不同。基准与规模测试 UObjectDelta 均为 0，仅代表测量范围的净增量 |

Kernel 全 77 文件均低于 800 行。最紧的文件为 HKBattleFlowKernel.h 798、HKStrikeResolve.cpp 790、HKBattleFlowKernel.cpp 787、HKKernelWritePoints.cpp 780、HKDelayedFlow.cpp 779、HKCardMoveWritePoint.cpp 768、HKTurnPhaseKernel.cpp 767、HKTrickResolve.cpp 762、HKLoadoutFlow.cpp 744、HKBattleFlowTurns.cpp 和 HKSpecialInteractionFlow.cpp 各 736。前三个文件实际可增加 1、9、12 行。

## 六、29A～32K 前置架构建议

1. **对局生命周期。** 统一重开与续点所有权，优先迁出独立状态，避免机械分片。用新实例和挂起重开对照验收。
2. **事实与调度。** 明确写入、事实、监听、恢复顺序，按业务原因排除，保留预算、封口及同批子树约束。
3. **正式牌解析。** 29A～29C 关注 [HKTrickFlow.cpp:22-42](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L22) 的牌名分支与静态定义、转化、仿用、装备和修正的统一解析，供真人及 AI 共用。
4. **观察与结算。** 持续做跨请求、逐席视图差分。正式结算接入时共用七级漏斗字段转换，核全字段冷读。
5. **组合回归。** 除六组反例外，补扩目标弃取与空区、群攻挂起与来源死亡及 B289 例外。保留原 508 项和 demo 夹具，后续 106 张牌、11 辅印、39 英雄逐步签收。
