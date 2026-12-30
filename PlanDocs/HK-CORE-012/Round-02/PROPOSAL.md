# HK-CORE-012 · 战斗内核复核与 Step 29A 准入

**第 2 轮** · **Review Tier**　`L2` · 2026-12-29 · 提案方 Codex · [交接状态](STATUS.md) · [首轮提案](../../HK-CORE-012/Round-01/PROPOSAL.md) · [首轮独审](../../HK-CORE-012/Round-01/REVIEW.md) · [原体检记录](../../../docs/BattleKernelM1M6Audit.md)

## 要决定的问题

是否在 29A 前安排一次有限的内核整改，先复验五谷牌序及已采纳的调度、观察、目录门禁，再恢复正式牌表工作？请独审分别核实下列阻断依据、正反验收和延期边界。原报告的 P1/P2 编号仅作追踪。本文是方案建议，采纳权归用户。

## 建议决定

**暂缓 29A，保留现有统一内核与 M6 归档。** 未确认 P0。按 [010](../../HK-CORE-010/PROPOSAL.md#L13) 和 [项目规则第 9 条](../../../.claude/Rules.md#L68)，把正式玩法、已批准交付缺口及未证实的组合分开。29A 的数据加载本身未发现技术障碍，暂缓的理由是避免把已知时序错误带入正式验收基线。

| 准入判断 | 范围 | 解除条件 |
| --- | --- | --- |
| 玩法 P1 | 原 P1-02 五谷与被动妙计 | 合法牌序、公开时点和挂起恢复通过证据 C |
| 工程门禁 | 006 的 D04、M11/M12、D05 顺序、结算区取得调度与群攻锁定 | 证据 A～C 中的真实业务链闭合，同类分支逐项证明调度或批准排除 |
| 工程门禁 | 008 B4 的本席可见选项 | 证据 D 的跨席双局对照通过 |
| 工程门禁 | 011 第 7 批真实归属 | 证据 E 按完整限定名与业务调用链核全 164 项 |
| 不单独阻断 | 原 P1-01 重开降 P2，P1-04 撤销独立阻断，P1-03C 分支核查，原五项 P2 及条件风险 | 见证据 B、F 和未核实。出现合法调用或已批准门禁反例时按原编号重评 |

只对成立项安排后续 CRDocs L2。若有等价反证，保留原有效断言并撤销对应整改。不能以一个人工监听证明正式英雄已有收益，也不能用正式英雄尚未落盘免除通用调度交付。

## 证据

核查基线为 `codex/architecture-eval` 的 `e9f2c18..143f868`。本轮核对 [决定](../../DECISIONS.md#L306)、[007 承接范围](../../HK-CORE-007/REQUIREMENTS.md#L50)、[006 指南](../../HK-CORE-006/GUIDE.md#L56)、[008](../../HK-CORE-008/PROPOSAL.md#L42)、[011](../../HK-CORE-011/PROPOSAL.md#L78)、005 分步任务、[统一核](../../../Source/HeroKillCore/Private/Kernel/)、[头文件](../../../Source/HeroKillCore/Public/Kernel/)、[测试](../../../Source/HeroKillTests/Private/)及现有演示数据。重新读取 [原报告](../../../AutomationReports/Run_20261229_195148_68c677/index.json) 和 [首轮独审报告](../../../AutomationReports/Run_20261229_214258_cc9df5/index.json)，各有 508 个不同成功名，集合一致，失败、带警告成功和未跑均为零。**本轮未编译、未跑新增场景。下列现状来自源码，验收均为拟执行项。**

### A　每次摸牌的前置请求与完成顺序

[28C-07 第 31～32 行](../../HK-CORE-006/Steps/28C-07.md#L31) 区分正常、额外、直接分配、亮池和翻牌。[D04/D05](../../HK-CORE-006/CATALOG.md#d04) 与 [006 指南第 56 行](../../HK-CORE-006/GUIDE.md#L56) 要求每次请求可追踪，真实入手后逐张获得、逐席按批获得、最后摸牌完成。此处 D04 与持久化延期编号 M2-D04 无关。

| 入口 | 实际链与处理范围 |
| --- | --- |
| 正常摸二 | [HKBattleFlowTurns.cpp:229-272](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L229) 在替代和修正后已有 D04 续点。沿用或收归共用入口，禁止双发。[HeroKillS28C07TurnAndDrawTest.cpp:138-160](../../../Source/HeroKillTests/Private/HeroKillS28C07TurnAndDrawTest.cpp#L138) 使用独立 FHKTurnPhaseKernel，仍需统一核首验 |
| 无中、妙计、普通主动技 | [HKTrickResolve.cpp:292-305](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L292)、[HKWindowListenerExecution.cpp:77-110](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L77)、[HKBattleFlowKernel.cpp:537-554](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L537) 直达 [HKBattleFlowCardIO.cpp:209-248](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L209)，该写点无 D04。额外摸有独立原因，不重开正常摸数修正 |
| 概率、追加、配装、判定 | [HKBattleFlowCombatProb.cpp:301](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCombatProb.cpp#L301)、[HKBattleFlowCombatProb.cpp:502](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCombatProb.cpp#L502)、[HKLoadoutFlow.cpp:688](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L688)、[HKJudgmentFlow.cpp:698-711](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L698) 同查。[HKDelayedFlow.cpp:666](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L666) 仅作受限延时补摸对照 |
| 舍身 | [HKSpecialInteractionFlow.cpp:592-723](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L592) 先私密暂存，后选择及交付。请求明示待分配和数量，不能把行动席当成已获得者。暂存不发 M11/M12，实际交付才按实体和接收席发，核 S16/S17、零张无选择、无中转手牌 |
| 排除 | 开局发牌、判定翻牌、五谷公开取池不补普通 D04。当前 [HKCardMoveWritePoint.cpp:639-665](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L639) 对暂存也构造 D05，必须区分公开亮池与私密分配的原因、完成时点和监听资格，不让亮池带来普通摸牌收益 |

**顺序缺口。** [HKCardMoveWritePoint.cpp:623-694](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L623) 先追加 D05，后追加 M11/M12。[HKBattleFlowWindows.cpp:424-452](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L424) 依投影顺序记录装窗，[HKBattleFlowWindowStep.cpp:121-183](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp#L121) 按 ProjIdx 处理。即使不装技能，普通摸二的事实序列也逆序。[HKBattleFlowWindows.cpp:314-337](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L314) 预演复用 CommitDraw，修正时保持预演和实提交同源，预演不得开窗或消耗真实随机流。

**拟改与验收。** 在现有帧和续点中共用请求预检，保存原因、请求数、受益者或待分配方式、关联批号和恢复位置。写前先检查资格和预算，D04 一次，若挂起则等待子树结束后重验，按当前牌堆提交一次。不得把等待解释成零张完成、提前记效果成功、重复付费或重掷。保留已批准的正常阶段替代和回收规则。

- 首验正常摸二及无妙计、未被抵消的无中。D04 等待时本次抽牌尚未发生。真实移动后以同一请求核 M11(A) → M11(B) → M12(A,B) → D05(2)。首张监听等待时，两牌已入手，后续监听尚未执行。区分整包事实入账与逐项执行，分别核顺序。
- 替代掉原请求、无中被抵消、没有发起请求均不为原效果发 D04。已请求但双空时实际零张、无获得、完成一次、无欠债。跨重洗只算一批，D06/D07 与实际明细一致。另验额外摸、挂起失效、分配给同席与不同席，保留原次数、概率及三流约束。

### B　结算底牌取得与同类移牌

**通用调度门禁。** 存活受伤者在合法时点取得仍归本次事件的致伤牌，见 [B354～360](../../../.claude/contexts/requirements-2026-12-18.md#L327) 和 [获得契约](../../HK-CORE-006/CATALOG.md#m11)。[HKWindowListenerExecution.cpp:237-261](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L237) 只取 Owned[0] 并传 false。[HKCardMoveWritePoint.cpp:393-406](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L393)、[HKCardMoveWritePoint.cpp:436-448](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L436) 产生 M11/M12，但 [HKBattleFlowCardIO.cpp:180-206](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L180) 只追加事实，未进入候选和调度。弃牌承接在 [HKWindowListenerExecution.cpp:264-301](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L264) 走 true。[HeroKillS28C12FullChainA_Test.cpp:560-617](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L560) 按张三次、按批两次的断言保留，不能覆盖结算区取得。

沿已有预演、预算、去重和调度入口处理真实获得。以单底伤害为首验，确认只取一次、M11/M12 按张按批、等待结束才恢复父动作、回收不重复。受限监听只证明通用交付，[回血示例](../../../docs/GameAtomicMoments.md#L15) 不作正式回血 P1。前源取尽、无底、阵亡均无额外获得，不回取外层牌，保留 [HeroKillM4KernelHardeningA_Test.cpp:814-835](../../../Source/HeroKillTests/Private/HeroKillM4KernelHardeningA_Test.cpp#L814)。32F 按致伤实体明细与仍归事件的交集验芦叶枪双底、手捧雷、救回后取得，排除弃费和攻心暂存。禁止全取同事件结算区。

**同类分支逐项留证。** 对每一项列出原因、实际产生的事实、可订阅性、恢复点与排除依据。确认有合法后置事实漏调度则随相应门禁修正，无正式收益证据时不另报玩法 P1。

| 路径 | 核查与反例 |
| --- | --- |
| 五谷公开池 | [HKTrickFlow.cpp:675-687](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L675) 关闭窗口，核 M03/M04/M18 和 N12，公开暂存无获得。[HKTrickResolve.cpp:729-754](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L729) 真选牌才获得，拒绝与抵消不取牌 |
| 延时 | [HKDelayedFlow.cpp:521-527](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L521)、[HKDelayedFlow.cpp:593-600](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L593)、[HKDelayedFlow.cpp:630-636](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L630) 核抵消、雷入结算、普通离区的 M17/M18 和绑定。685 核雷剩余牌回收，367 是测试布置。等待恢复不得重复伤害或传递，29D 正式复验 |
| 无懈、拼点 | [HKNullifyFlow.cpp:45](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L45)、[HKSpecialInteractionFlow.cpp:362](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L362) 走 SettlementFinish，核 M02/03/04 的合法订阅，对照 [HKBattleFlowCardIO.cpp:184-199](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L184) 与 [HKTrickResolve.cpp:464](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L464)。用毕不算 M08，保持无懈 UseCard、拼点联合移动各自的真实时点 |

### C　五谷与群攻的两种顺序

**五谷，玩法 P1。** 两席存活，行动席有被动妙计，用原生非黑桃 CARD_HARVEST，Amount 为 1，目标留空自动生成，排除其他摸牌。依据 [B74](../../../.claude/contexts/requirements-2026-12-18.md#L68)、[B413～416](../../../.claude/contexts/requirements-2026-12-18.md#L371)、[32F-11](../../HK-CORE-005/Steps/32F.md#L53)，牌顶 A/B/C 应先摸 A，再亮 B/C。[HKTrickFlow.cpp:653-709](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L653) 在 C03 压窗后、Advance 前已取 A/B 并写公开池，妙计只能拿 C。[HKTrickResolve.cpp:168-178](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L168) 此时才发 N12，[HKBattleFlowDiagnostics.cpp:294](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L294) 已可读取池。

把取池、亮池放回所属锦囊帧，先存续点再允许挂起。前序用牌子树结束后只取一次，前窗未结不得公开新池。用其他有资格的可选监听验等待，妙计本身不可放弃。无妙计、合法妙笔转化均不额外摸，保留 [HeroKillS28BRound3FixesTest.cpp:249-294](../../../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L249) 的原生、转化、仿用对照。[HKTrickFlow.cpp:145-149](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L145) 当前不支持仿用五谷，禁止伪造。另验短堆、回收、首人被无懈后余池不减、后席正常选择和余牌清理。

**烽火与万箭，通用时序门禁。** [006 指南第 57 行](../../HK-CORE-006/GUIDE.md#L57)、[30F 实施第 3 项](../../HK-CORE-005/Steps/30F.md#L26) 明确必要移牌触发 → N05 与按张锁威力 → 其他用牌技 → 逐目标反制。[HKCardMoveWritePoint.cpp:223-261](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L223) 将 C03 与移动投影装入同包，实际用牌监听可先于 [HKTrickResolve.cpp:179-191](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L179) 的 N05 与 [HKBattleFlowCombatProb.cpp:393-437](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCombatProb.cpp#L393) 的抽样。只把五谷取池后移无法纠正群攻顺序。

保留 C03 使用提交事实，分开必要移牌子树与其他用牌效果的执行时点。不得重发同一事实、重复收集机会或让后装来源追溯触发。用匹配的原生烽火和狼烟、万箭和对应辅印对照无印或不匹配来源，核前窗挂起未判、其他用牌技执行时已锁、合法来源每张一次、全目标共享、自然失败与全抵消不退不重判、合法仿用新事件独立判。保留 [11.09](../../HK-CORE-006/Steps/28C-11.md#L49)，30F 复验正式槽位与换槽。目标额度沿既有延期另查。

### D　逐席私密选项

[008 B4](../../HK-CORE-008/PROPOSAL.md#L42) 与 010 限定观察者能得到的信息。[HKNullifyFlow.cpp:72-122](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L72) 按公开资格轮询，却按合格暗牌数递增共享私密令牌，[HKBattleFlowStartup.cpp:381](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L381) 从 10000001 起号。[HKBattleFlowKernel.cpp:327-339](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L327) 与 [HKBattleFlowDiagnostics.cpp:261-278](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L261) 将选项原样交本席。

三席从 0 起问，席 0 留一普通手牌，席 1 一张普通暗牌与未公开无懈互换，席 2 固定持一无懈。0、1 均放弃，此前无私密选项消耗时席 2 首号推导为 10000001 与 10000002。[HeroKillM5R3VerificationTest.cpp:296-331](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L296) 只比较之后的公共盲选。以本席合法视图的差异判观察门禁，不推定桌面已显示或 AI 已利用。

按请求身份和本席选项序位生成，或按席隔离。比较本人信息相同的观察者在每次等待时的请求、可见手牌、选项、日志、序号和公开节奏，覆盖多层无懈及 [HKSpecialInteractionFlow.cpp:655](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L655) 的后续分配。[HKNullifyFlow.cpp:160-168](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L160) 仍验实体授权，[HKSpecialInteractionDecision.cpp:62-90](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionDecision.cpp#L62) 仍验接收者与暂存牌，不新增私密令牌鉴权。按 [HKBattleFlowKernel.cpp:695-712](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L695) 拒旧局和旧请求，当前原号可合法重提，公共盲选旧令牌仍拒绝。

### E　164 项真实归属

按 [011 第 7 批](../../HK-CORE-011/PROPOSAL.md#L78) 和 [采纳记录](../../DECISIONS.md#L306)，本轮从 [HKAtomicCatalog.cpp:55-240](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L55) 提取 164 项、58 种归属字符串，在 Kernel 其他 cpp 按完整限定名词边界加左括号查找，55 种命中，包含 H16/L12 夹具。此法只筛名称，不能独立证明定义、调用和语义。

29 行缺 F，涉及 57、78、85～88、92～109、114、118～120、179。对应 [HKCardMoveWritePoint.cpp:24](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L24) 的 CommitMoveBatch 24 条、531 的 CommitDraw 4 条、715 的 CommitOpeningDeal 1 条。纯拼写属维护偏差，整体不满足真实符号门禁。L11 已含在 29 条中，不能只补 F 或重复计数。[HeroKillM6Batch7AuditTest.cpp:135-154](../../../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L135) 的非空、禁词及五个名称校验不足。

| 项目 | 从实际写点反查归属 |
| --- | --- |
| L11、D04、T13、A19 | [HKDyingDeathFlow.cpp:644-649](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L644) 的 StepDeathFrame 即使非终局空区也能发 L11。[HKBattleFlowTurns.cpp:224-248](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L224) 的 PumpTurnLifecycle 发 T13 与当前 D04，弃牌动作更晚，D04 修后按共用入口登记。[HKStrikeFlow.cpp:494-506](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L494) 在 BeginStrikeInternal 发 A19 |
| C05、C06 | [HKCardMoveWritePoint.cpp:229-250](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L229) 依据 LogicalCard 和原因生成。[HKCardMoveWriteSupport.cpp:177-198](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWriteSupport.cpp#L177) 是预检。[HeroKillS28C06CardMoveTest.cpp:61-109](../../../Source/HeroKillTests/Private/HeroKillS28C06CardMoveTest.cpp#L61) 证明独立四路。[HKSpecialInteractionFlow.cpp:286](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L286)、[HKSpecialInteractionFlow.cpp:445](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L445) 仅有 ProvideCard 原因，不足以证明 C06。列明统一核实际调用、提供者和受益者，若缺调用则据 [06.01](../../HK-CORE-006/Steps/28C-06.md#L41) 及批准承接范围报缺口，禁止虚构提供动作或把拼点当提供 |
| C12、C13 | [HKStrikeResolve.cpp:279](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L279)、[HKStrikeResolve.cpp:418](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L418) 和 [HKTrickResolve.cpp:202](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L202)、[HKTrickResolve.cpp:492](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L492) 有不同攻击及锦囊分支，不能只填无懈帧或回收函数 |
| L05、J03、J06 | [HKDyingDeathFlow.cpp:132](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L132)、[HKJudgmentFlow.cpp:341](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L341) 和 [HKJudgmentFlow.cpp:248-270](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L248) 是恢复发布，[HKJudgmentDecision.cpp:128-141](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentDecision.cpp#L128) 的 J06 仅预演 |
| N03、N09、N11、S14、S17 | [HKNullifyFlow.cpp:66](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L66)、[HKTrickResolve.cpp:147](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L147)、[HKTrickResolve.cpp:486](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L486)、[HKSpecialInteractionFlow.cpp:395](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L395)、[HKSpecialInteractionFlow.cpp:723](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L723) 由对应帧发布，提交选择或准备结果不等同发布 |

实施时在现有目录测试与交接表中逐条核主责、共用构造、委托或分支、恢复点、正反证据及例外。G01 的 TryStart 委托 [HKBattleFlowSealsAndProb.cpp:232](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L232) 可成立。查询只读，记录不派发不耗预算，H16/L12 保留夹具标注。符号存在不能抵扣缺业务调用，多入口也不要求强并为一个函数。修共用入口时回查 011 前六批相关原例。

### F　降级与非阻断复验

| 项目 | 本轮判断与复查触发点 |
| --- | --- |
| 重开与附属字段 | [HKActiveSkillFlow.cpp:257-265](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L257) 配装技转走专用入口，普通主动技在 [HKActiveSkillFlow.cpp:416-425](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L416) 留续点。[HKBattleFlowStartup.cpp:332-461](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L332) 漏清 PendingActiveSource 与 bPendingActiveSkillStart，[HKBattleFlowKernel.h:514-519](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L514) 与 [HKBattleFlowTurns.cpp:442-452](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L442) 会挡首推进。[HeroKillS20SkillActivationTest.cpp:78-129](../../../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L78) 是自定义探针。费用等待可能尚欠 S07，D05 时 S07 已发，仅可能遗留 S08。未证正式装配走此路径且复用实例，降 P2。维护开局或 Step 34 复核，成功校验后复用 [HKBattleFlowKernel.cpp:130-157](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L130) 并清快照游标，不清新来源。失败旧问仍可答，成功与新实例比首动作、三流、预算、事实、审计。第 352 行已清仿用牌名，[HKTrickFlow.cpp:145-149](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L145) 要求非空，未证跨局仿用。顺清 LastGroupTurn/Actor 和开发故障开关，恢复位有作用域保护 |
| 改判 | [10.03](../../HK-CORE-006/Steps/28C-10.md#L44)、[J06](../../HK-CORE-006/CATALOG.md#j06) 未规定必须 M08。[HKJudgmentDecision.cpp:99-175](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentDecision.cpp#L99) 原子置换，M02 载原因、批号和实体，结合 [HKCardMoveWritePoint.cpp:279-295](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L279) 的 M03/M04 可辨方向。对照 e9f2c18 同名测试 717～729 与 [HeroKillS28ARegressionFixesTest.cpp:617-693](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L617)，原例 152 重用拒绝保号保牌、再交独立来源、异席同名与清栈等价，6A 为批准变化，另有旧牌三次立弃、挂起、最新牌和 J06 三次。[HeroKillS28C10JudgeNullifyTrickTest.cpp:167-200](../../../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp#L167) 注释误称 M08，翻牌等待已先结清。维护时补同批原因、旧牌离结算一次、新牌只付一次和普通翻牌负例，不改全局弃置收益 |
| 扩目标 | [HKTrickFlow.cpp:355-367](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L355)、442～466、501～518 对最终集合只验至少一人有牌。[HKBattleFlowQuotaAndModifiers.cpp:260-278](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowQuotaAndModifiers.cpp#L260) 有修正入口，未证正式扩拆牵。29C 或首个合法修正时区分提交前空席与锁后变空。[HKTrickResolve.cpp:369-393](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L369) 的 PublishedDuelRound 跨目标重置留 29G 或正式扩目标时验 N08，红颜两人对决不等于多目标决斗 |
| 字段与事实 | [HKDecisionPolicy.cpp:45-127](../../../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp#L45)、[HKSpecialInteractionDecision.cpp:16-37](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionDecision.cpp#L16) 拼点夹带字段仅属畸形输入，维护时拒绝保号再合法交。[HKCardMoveWritePoint.cpp:328-337](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L328) 的 StealTake 可把无主区误作异席原主，随 B 要求有效原主且异席。五谷、承接、结算底牌 M09 为零，保留 M11/M12，[HKBattleFlowCardIO.cpp:374-390](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L374) 真探囊为正例 |
| 规模断言 | [HeroKillM6ScaleAndFuzzTest.cpp:457-510](../../../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L457) 有周期与局末守恒、M06 等式、十万移动。M02 只验正数，样本 33350，CommitDraw 未逐次发 M02。维护时分别累计成功弃牌批与实体、摸入、回收移动，核批次和 MoveSeq，不强求相等 |

## 未核实

- 新反例未实跑，未重译全部 174 项旧断言、逐项动态触发 164 项、重建隔离双核或实测 Shipping。后续发现真实链与归属不符时保留未完成项，不以测试同名核销。
- [B373～378](../../../.claude/contexts/requirements-2026-12-18.md#L339) 要按存活人数亮牌，[HKTrickFlow.cpp:674](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L674) 当前取排免疫后的目标数。[HKTrickResolve.cpp:458](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L458) 任一锦囊退出均清全局池。随 C 保持池归当前事件，合法嵌套若已能复现则同修。免疫、存活数、威强顺序、蝶魂和父池恢复按 [29E](../../HK-CORE-005/Steps/29E.md#L26)、32D/32E 正式复验，不提前要求完整英雄。
- 29C/D/E、30F、32F/I 保留对应正式牌、印、英雄复验。整局 AI、桌面 UI、会话复用及战绩全字段转换按 33～37 接入。[延期清单](../../../CRDocs/DEFERRED.md) 的群攻目标额度、概率工具标记、Step 39 发布剔除维持原边界。

## 建议顺序

1. 独立审核方按 [流程](../../README.md) 复核本轮编号、正常可达性与门禁依据，写 REVIEW 并更新 STATUS。待用户采纳后再开 CRDocs L2，先在实施记录锁定规则、原断言、正式输入、真实时点、预期、负例和不得发生的副作用。注明修前失败或等价反证。
2. 先打通 A 的普通摸二与无中，再扩到额外摸、概率、直接分配。接 B 的单底取得与同类分支，随后 C 的五谷、群攻分开验。D 独立处理。E 归属随写点同步，最后逐项对账。F 仅随相关维护复核。
3. 每个阻断项按真实时点验证挂起前后，拒绝、取消或跳过核手牌与归属、费用、额度、三流、预算、续点及同窗后续。可重试时先拒绝再原号合法提交。锁定后效果前改变条件，核失效与恢复。共享最后额度对照同实例竞争、独立来源、失败与重入，合法自然失败依计次策略保留应付成本。逐项标明等价、已批准变化或未完成。
4. 同一候选检查工作树、未跟踪文件、git diff --check 与基线至候选区间检查，执行 StaticGuard、Kernel 全文件严格低于 800 行、BuildEditor、定向及全量 RunHeadlessTests。核 508 个既有名及有效断言零回退、174 原名、159 编号、164 归属、增量反例、零失败零警告零漏跑。保留 S19B.Fuzz、综合模糊、十万守恒、5σ、KP08、M6.Bench 和热路径检查，记录退出码与同版报告。独审闭合后按 [29A 的 13 行](../../HK-CORE-005/Steps/29A.md#L40) 启动数据和底账。

## 明确不做

本轮仅修订 PlanDocs，不实施代码、改测试、回写 CRDocs、变更已采纳决定或项目记忆。保留 M6 终审及 005 后续 573 行，不重做拆旧，不把后续正式派发提前塞给 29A。不为假想作弊增加鉴权，不引入通用解析框架，不机械开启所有窗口，不以受限监听代替正式收益。模块拆分由职责和行数决定。

## 对上一轮审核的处理

以下“采纳”指提案方对审核意见的处理，方案仍待用户决定。位置对应上文证据小节。

| 首轮编号 | 处理 | 独立判断与改动位置 |
| --- | --- | --- |
| 012-R1-01 | 采纳 | C。用牌监听仅压栈，取池确实提前。B413 明定被动，撤掉放弃妙计，改验其他合法等待 |
| 012-R1-02 | 采纳 | D。全局私密号泄露前席选项数量，按 B4 观察门禁处理，保留实体与目标提交 |
| 012-R1-03 | 采纳 | B。false 分支只记事实。保留通用调度阻断，撤销正式回血推定，区分单底和集权双底 |
| 012-R1-04 | 采纳 | A。正常阶段外多个直达写点缺 D04，按真实请求分类补续点，区分持久化同号事项 |
| 012-R1-05 | 采纳 | E。完整匹配复核缺前缀 24+4+1，L11 含在其中，D04 随实际落点修正 |
| 012-R1-06 | 采纳 | F。漏清属实，正式配装入口不同，未证会话复用，降 P2 并区分两种等待 |
| 012-R1-07 | 采纳 | F。旧例与 6A 已覆盖核心顺序，撤销独立阻断，补强实体方向和单次支付 |
| 012-R1-08 | 采纳 | B。分列公开暂存、延时离区和结算回收，逐项依业务事实核查，不整包判错 |
| 012-R1-09 | 采纳 | F。目标上限修正存在，正式扩拆牵未证，按锁前锁后复验，附 N08 条件风险 |
| 012-R1-10 | 采纳 | F。拼点无关字段未见正常结果差异，保留协议维护项 |
| 012-R1-11 | 采纳 | F、B。无主区误报 M09 可证，随取得链修正，保留真正异席取牌 |
| 012-R1-12 | 采纳 | F。牌名清空阻断仿用，开发故障开关及辅助字段随开局维护 |
| 012-R1-13 | 采纳 | F。现有守恒有效，M02 仅正数，分开核实体与批次 |
| 012-R1-14 | 采纳 | A。投影与 ProjIdx 共同证明 D05 早于获得，纳入普通摸二首验 |
| 012-R1-15 | 采纳 | E。逐组列出误归属、共用写点和预演，C06 需单列实际调用证据 |
| 012-R1-16 | 采纳 | C、B、未核实。按 006/30F 单列群攻威力顺序，区分目标额度、亮池人数、嵌套池和双底正式复验 |
