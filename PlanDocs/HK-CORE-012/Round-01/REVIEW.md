# HK-CORE-012 · 战斗内核复核与 29A 准入独审

第 1 轮 · Review Tier `L2` · 2026-12-29 · `CHANGES_REQUESTED` · [提案](PROPOSAL.md) · [原审](../../../docs/BattleKernelM1M6Audit.md)

## 本轮核对了什么

用户要求仅审核。按[单机定稿](../../HK-CORE-010/PROPOSAL.md)、[规则第 9 条](../../../.claude/Rules.md)、[采纳记录](../../DECISIONS.md#hk-core-011)和[007 承接表](../../HK-CORE-007/REQUIREMENTS.md#L50)，从 1 真人与 1～6 AI 合法动作反查实现。沿用原审 ID，前缀只用于追踪。下文“等价、已批准变化、未完成”只评价对应断言。方案交接原列 Gemini，本次由当前 Codex 会话按用户要求独立复核，未取得 Gemini 署名或第二模型背书。

- 基线为 `codex/architecture-eval` 的 `e9f2c18..143f868`，HEAD 与 Source 无差异，区间差异检查通过。检索 [Kernel 实现](../../../Source/HeroKillCore/Private/Kernel/)、[头文件](../../../Source/HeroKillCore/Public/Kernel/)、[测试](../../../Source/HeroKillTests/Private/)、Content/GameData、005/006 任务单、008、011 与 M6 终审归档。下文文件名均相对以上源码目录。按符号边界检查 164 条归属，再反查枚举、调度、业务帧与原例。需求 B 号见[纪要](../../../.claude/contexts/requirements-2026-12-18.md)。
- **独立实跑**　Windows，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，核对 Tools/Scripts/Ue5Tool.py 的引擎、构建和报告入口及本机 Editor 模块。依次执行 StaticGuard、BuildEditor、RunHeadlessTests 三个 bat，退出均为 0。286 文件，错误/警告/提示 0/0/13，Kernel 77 文件最长 798 行。Win64 Development 增量目标已最新，未清编。
- [本轮报告](../../../AutomationReports/Run_20261229_214258_cc9df5/index.json)与[原报告](../../../AutomationReports/Run_20261229_195148_68c677/index.json)各 508 个唯一名全部 Success，集合差为空，007 台账 174 名及 006 的 159 个编号齐全。双席 29 正常、B 组 1 截断，多席 30 正常，A 组截断、超预算和故障均零，符合 HeroKillS19BFuzzTest.cpp:725–740。MoveSeq 增量 100000，3500bp 命中 35153/100000，KP08 通过，M6.Bench 平均 0.1054ms、P95 0.1171ms、UObject 净增 0。下述新增对照均为静态推演，未添加测试。

## 属实

**012-R1-01 · P1-02 成立，玩法 P1，阻断。** 两席存活，行动席有被动妙计，使用一张原生非黑桃 CARD_HARVEST，数量 1，目标留空自动生成，排除其他摸牌。B74、B413～416 和 [32F-11](../../HK-CORE-005/Steps/32F.md#L53)要求结算前立即摸一。HKTrickFlow.cpp:39,115–141,531–542,653–709 先提交 UseCard，HKCardMoveWritePoint.cpp:229–250 生成 C03，HKBattleFlowWindows.cpp:211–216,424–452 只压窗。父调用立即按目标数取牌并写 ActiveHarvestPool，之后才 Advance，HKWindowListenerExecution.cpp:77–110 才执行摸一。牌顶 A/B/C 实际池 A/B、手得 C，应手得 A、池 B/C。HKTrickResolve.cpp:168–178 的 N12 已晚，观察视图 HKBattleFlowDiagnostics.cpp:294 也直接读池。

HeroKillS28BRound3FixesTest.cpp:249–294 的原生、转化、仿用无中分类保留等价，五谷实体顺序未完成。将取牌和亮池放回五谷帧，在前序子树结束后一次执行，先保存续点再允许挂起。核前窗等候期间不亮牌、恢复不重取、无懈只跳该目标、短堆和回收守恒。**妙计为被动，不设放弃妙计**。用无妙计、合法妙笔转化作负例，可选等待另找有资格的监听。当前仿用白名单见 HKTrickFlow.cpp:145–149，不用伪造仿用五谷作首验。

**012-R1-02 · P1-05 成立，008 B4 可见性门禁阻断。** 当前回合席 0，三席依次询问，席 2 固定持一无懈，席 1 普通暗牌与牌堆未公开无懈互换，席 0、1 均放弃。HKNullifyFlow.cpp:72–122 按公开资格轮询，却只按合格暗牌数递增全局号。HKBattleFlowStartup.cpp:381 从 10000001 起号，HKBattleFlowKernel.cpp:327–339、HKBattleFlowDiagnostics.cpp:261–278 将完整选项交本席。此前无其他合格牌时席 2 首号分别为 10000001 和 10000002，能区分前席暗牌。符合[008 B4](../../HK-CORE-008/PROPOSAL.md#L42)要求核对的单机观察面，未证明 AI 已据此决策或桌面已显示。HeroKillM5R3VerificationTest.cpp:296–331 的后续公共盲选隔离等价，本席私密字段未完成。

按现有请求身份和本席序位生成选项，或按席隔离，横查 HKSpecialInteractionFlow.cpp:655 的分配及多层反制。比较本人信息相同的各观察者视图、日志、公开节奏。旧局、旧请求按 HKBattleFlowKernel.cpp:695–712 拒绝，同号合法重提。无懈实际验实体与授权（HKNullifyFlow.cpp:160–168），分配验目标（HKSpecialInteractionDecision.cpp:62–90），不增设私密令牌鉴权。盲选旧令牌仍须拒绝。

**012-R1-03 · P1-03A 部分成立，通用交付未完成，阻断，撤销正式回血 P1。** 存活受伤者取仍在该次伤害结算区的底牌。HKWindowListenerExecution.cpp:237–261,377–390 按逻辑事件找牌，HKCardMoveWritePoint.cpp:393–406,436–448 生成 M11/M12，HKBattleFlowCardIO.cpp:180–206 的 false 只记事实，不进候选、去重与等待。对照HKWindowListenerExecution.cpp:264–301 的弃牌承接走 true。[全场契约](../../../.claude/contexts/requirements-2026-12-18.md#L432)及 [006 获得规则](../../HK-CORE-006/CATALOG.md#m11)要求真实获得可调度。HeroKillS28C12FullChainA_Test.cpp:560–617 的强运和承接按张三次、按批两次等价，不能抵此分支。[获得回血是示例](../../../docs/GameAtomicMoments.md#L15)，未查到正式回血组合。

仅让该真实获得包经已有预演、预算和派发入口，先验受伤存活、取得一次、子窗结束再恢复，前源取尽、无底、死亡不得重复取得或追加收益。用受限监听证明调度，保留 HeroKillM4KernelHardeningA_Test.cpp:814–835 不回取外层牌。原有动作只取 Owned[0]，不可直接改成全取同事件结算区，详见遗漏。

**012-R1-04 · P1-03B 成立，D04 工程门禁阻断，未证额外玩法损失。** [目录](../../HK-CORE-006/CATALOG.md#d04)和[对象映射](../../HK-CORE-006/MAPPING.md#L63)明确每次摸牌请求。正常阶段 HKBattleFlowTurns.cpp:242–272 已有 D04 和恢复，替代跳过。无中未被抵消走 HKTrickResolve.cpp:292–305，妙计走 HKWindowListenerExecution.cpp:110，均直达 HKBattleFlowCardIO.cpp:209–248，预演后就写牌，无 D04。HeroKillS28C07TurnAndDrawTest.cpp:204–230,272–278 使用 FHKTurnPhaseKernel，HKTurnPhaseKernel.cpp:588–635 的独立实现不能证明统一核。M2-D04 是另一项持久化验收。

按 [011 同类调用清单](../../HK-CORE-011/PROPOSAL.md#L41)补查 HKBattleFlowKernel.cpp:552 主动技、HKBattleFlowCombatProb.cpp:301/502 杀之贪及追加、HKLoadoutFlow.cpp:688 配装、HKJudgmentFlow.cpp:705 判中补摸、HKSpecialInteractionFlow.cpp:603 舍身私密暂存，另列 HKDelayedFlow.cpp:666 受限补摸。共用请求预检及可恢复的写前步骤，每业务请求一次，保留原因、数量、受益者和分配方式。不能在同步写点发窗后继续抽牌或以空结果提前结清概率。D04 等待时牌堆未动，恢复不重扣次数或重掷，重洗仍一批。舍身先记待分配，交付才按实际接收席记获得（670–723）。被抵消、无请求不发，发牌、判定翻牌、五谷亮池不按普通摸牌补发。

**012-R1-05 · P1-06 成立，011 第 7 批未完成，阻断。** [采纳要求](../../DECISIONS.md#L306)明确真实符号。HKAtomicCatalog.cpp:57,78,85–88,92–109,114,118–120,179 共 29 行、3 个不同限定名缺 F，真实定义 HKCardMoveWritePoint.cpp:24,531,715。164 项共 58 种字符串，按限定名词边界匹配有 55 种命中，含 H16/L12 夹具。拼写单看仅维护问题，但不满足交付。L11 包含在 29 行中，非终局三区为空也由 HKDyingDeathFlow.cpp:644–649 的 StepDeathFrame 发布，应改归属，不能只补 F。D04 当前由 PumpTurnLifecycle 发，整改后按实际请求入口登记。HeroKillM6Batch7AuditTest.cpp:135–154 仅查非空、禁词、夹具和五个指定符号，未证明全量归属。

## 不成立或说重了

**012-R1-06 · P1-01 部分成立，状态缺陷可证，正式可达性未完成，降 P2，不单独阻断。** HeroKillS20SkillActivationTest.cpp:45,78–88,124–129 是自定义付一摸二加可选 D05 探针。HKActiveSkillFlow.cpp:257–265,410–425 的普通主动技留 PendingActiveSource，费用等待还留 bPendingActiveSkillStart。配装主动技却在 259 行转走另一入口。换局 TryStart 成功后 HKBattleFlowStartup.cpp:332–461 漏这两项，Public/Kernel/HKBattleFlowKernel.h:514–519 → HKBattleFlowKernel.cpp:36–43 → HKBattleFlowTurns.cpp:442–452 会拒绝首推进。D05 时 S07 已执行，裸 Advance 可能走旧 S08，不能笼统说重发两个或永久卡死。HeroKillM6Batch7AuditTest.cpp:600–626 的终局后复用等价，3A 意图为已批准变化，均未证明正式技能在此入口挂起且会话复用同实例。Step 34 要作废旧回调，未指定实例策略。

建议维护开局时在全部校验通过后复用 ClearAllPendingContinuations（HKBattleFlowKernel.cpp:130–157），同时清快照和游标，勿清新局已装配来源。失败开局旧问仍可答，成功换号与新实例比首动作、审计、事实、三流和预算。正式装配或 Step 34 证实同链即重评，无须先拆新模块。

**012-R1-07 · P1-04 部分成立，撤销独立阻断。** [10.03](../../HK-CORE-006/Steps/28C-10.md#L30)、B102/103、J06 要旧牌立即入弃、等子树、下一来源见新牌，无指定必须 M08。HKJudgmentDecision.cpp:99–170 把新入、旧出按 JudgeModifyAtomicSwap 原子提交，HKCardMoveWritePoint.cpp:190–226 的 M02 有原因、批号和有序实体，M03/M04:279–295 有逐实体起讫区，M08:502–518 只含两类弃置。HKJudgmentFlow.cpp:247–270 等移牌子树后才实发 J06。M02 单独无逐牌方向，但该次换牌可由同批事实识别。

原例 152（e9f2c18 的 HeroKillS28ARegressionFixesTest.cpp:717–729）对照现版 617–693，6A 来源授权为已批准变化，三次旧实体立弃、前两次挂起后才问下一来源、见最新牌、重用拒绝保号保牌再合法交、J06 三次和守恒均有断言，原语义等价。HeroKillS28C10JudgeNullifyTrickTest.cpp:167–200 注释误称 M08，翻牌也开 M02，但已先结清翻牌再交改判。单例未精确绑定旧牌、未直接数恢复费用，建议补同批原因、旧实体结算区到弃堆一次、新牌只付一次和普通翻牌负例。专属 M08 要求不成立，勿改变全局弃置收益。

**012-R1-08 · P1-03C 部分成立，逐项留查，不整组阻断。** false 的共同后果是跳过调度，不能由此推出每项都应触发同一技能。

| 场景 | 证据与处置 |
| --- | --- |
| 五谷 | HKTrickFlow.cpp:675–687 用公开暂存，HKCardMoveWritePoint.cpp:639–665 仍造 D05、M03/04/18，未造获得。选牌 HKTrickResolve.cpp:729–754 才正式入手。区分亮池 N12 与摸牌，核公开移牌监听，勿让亮池误触摸牌收益。 |
| 延时 | HKDelayedFlow.cpp:521–527 抵消、593–600 雷入结算、630–636 普通收尾均有真实离区 M17（HKCardMoveWritePoint.cpp:366–381），雷还有 M18。685 为剩余牌回收。按 29D 验离区和绑定、雷伤前后顺序，切勿挂起后重复伤害。367 是测试布置。 |
| 无懈与拼点 | HKNullifyFlow.cpp:45、HKSpecialInteractionFlow.cpp:362 经 HKBattleFlowCardIO.cpp:83–119 做 SettlementFinish，非 M08。无懈本体 180–219 已走 UseCard 真窗，拼点联合移动另见 281 起。对照响应回收 HKBattleFlowCardIO.cpp:184–199 和锦囊收尾 HKTrickResolve.cpp:464 的 true，按 M02/03/04 合法订阅核恢复，不以回收代替用牌。 |

受影响的后置业务事实按全场契约补调度或给已批准排除依据。未证具体正式监听收益变化，列入 03A 同类复核，不机械翻开关。

**012-R1-09～13 · 五项 P2 均不单独阻断。**

| 意见 / 原编号 | 独立裁定、证据和最小处理 |
| --- | --- |
| 09 / P2-01 | 部分成立。HKTrickFlow.cpp:33–35,355–367,388–428,442–466,501–518 的确只要求最终集合至少一席可取。单目标全空拒绝等价，HKBattleFlowQuotaAndModifiers.cpp:260,278 有修正通道，未找到 005 或现有数据给这两种锦囊合法扩目标。29C 或有首个正式修正时核改写后逐席合法与锁后变空，别把后者追溯为非法提交。 |
| 10 / P2-02 | 成立但仅畸形附带字段。HKDecisionPolicy.cpp:45–127 已限花色、多目标、两套排序并填等，HKSpecialInteractionDecision.cpp:16–37 只用本席合法实体，未见正常操作改结果。维护请求协议时按实际字段白名单验拒绝保号后合法重提，无须扩建校验框架。 |
| 11 / P2-03 | 成立，事实误报。HKTrickResolve.cpp:748 和 HKWindowListenerExecution.cpp:253,289 共用 StealTake，HKCardMoveWritePoint.cpp:328–337 让无主区到角色也发 M09。与[被取走](../../HK-CORE-006/CATALOG.md#m09)不符。随 03A 修正为有实际原主且异席的取牌，五谷、承接、底牌 M09 为零而 M11/M12 保留，HKBattleFlowCardIO.cpp:374–390 真探囊为正例。不推定正式额外收益。 |
| 12 / P2-04 | 漏清字段属实，跨局仿用不成立。HKBattleFlowStartup.cpp:352 清牌名，HKTrickFlow.cpp:145–149 必查非空，HKTrickResolve.cpp:495–501 同写三项。故障开关仅开发测试（HKBattleFlowKernel.cpp:772–774），两个恢复位有 TGuardValue（HKBattleFlowWindows.cpp:539、HKStrikeFlow.cpp:500–501）。维护开局时顺清。 |
| 13 / P2-05 | 成立，注释过强。HeroKillM6ScaleAndFuzzTest.cpp:457–510 有周期及局末守恒、M06 等式和十万移动，但 M02 仅大于零。该样本 M02 为 33350，摸牌 CommitDraw 不逐次发 M02。维护规模测试时独立累计成功弃牌批与实体、摸入、回收移动，分别核批次和 MoveSeq，不废弃原守恒成绩。 |

附带多人决斗风险同 09。HKTrickResolve.cpp:161,369–393 重置轮数未同步 PublishedDuelRound，可能漏下一目标首轮 N08。红颜两人对决不是依次对两目标决斗。29G 或正式扩目标来源出现时验每目标首轮和换边，不提前引入玩法。

## 遗漏

**012-R1-14 · 摸牌后置顺序未完成，合入 03B 工程阻断。** [006 GUIDE 必须先结清的关系](../../HK-CORE-006/GUIDE.md#L56)明确普通入手后 M11 → M12 → D05。正常摸二无需额外配置，HKCardMoveWritePoint.cpp:620,639–647,665–683 先追加 D05，之后两条 M11、一条 M12。HKBattleFlowWindows.cpp:424–451 按原序记录并装窗，HKBattleFlowWindowStep.cpp:121–182 按 ProjIdx 推进。仅补 D04 仍逆序。以真实正常摸二和无中为首验，令首张获得子树等待，确认后才轮到下一张、批次和完成监听。双空无获得，跨重洗仍一次完成，分配暂存不虚构入手。暂无正式技能收益差异证据。

**012-R1-15 · 归属漏项，合入 06。** 按实际生成或发布点复查，以下例子即使符号存在也不能据此核销。保留查询、记录、受限夹具及共用构造器的区别，不用枚举文本是否同文件作唯一依据。

| 目录项 | 实际链路 |
| --- | --- |
| T13、A19 | HKBattleFlowTurns.cpp:224 进入弃牌阶段就发，574 才是弃牌动作。HKStrikeFlow.cpp:494–506 在 BeginStrikeInternal 走前检，非 HandleStrikeDecision。 |
| C05/06、C12/13 | HKCardMoveWritePoint.cpp:229–250 依逻辑元数据生成响应或提供。HeroKillS28C06CardMoveTest.cpp:61–109 只证独立核四路，拼点和攻心 HKSpecialInteractionFlow.cpp:286,445 仅有 ProvideCard 原因，不能充抵带逻辑牌的 C06。C12/13 见 HKStrikeResolve.cpp:279,418 和 HKTrickResolve.cpp:202,492，非仅无懈帧或回收函数。 |
| L05、J03/06 | HKDyingDeathFlow.cpp:132 在 StepDyingFrame，HKJudgmentFlow.cpp:341,260–270 在 StepJudgmentFrame。HKJudgmentDecision.cpp:128–141 的 J06 是预演。 |
| N03/09/11、S14/17 | HKNullifyFlow.cpp:66、HKTrickResolve.cpp:147,486、HKSpecialInteractionFlow.cpp:395,723 均在恢复帧发布，选择或准备函数不能替代。 |

逐项列主责符号、共用写点和分支。例 G01 在 TryStart 调 PrepareOpeningStateAndFacts（HKBattleFlowSealsAndProb.cpp:232），有真实委托关系，不因隔文件就判错。实现侧可用现有目录测试对照完整限定名，附实际路径表，无须引入新解析框架。

**012-R1-16 · 同类边界。** [006 GUIDE 第 57 行](../../HK-CORE-006/GUIDE.md#L57)还要求群攻必要移牌触发后按张锁威力，再处理其他用牌技。[30F 实施第 3 项](../../HK-CORE-005/Steps/30F.md#L26)同样明确该顺序。原生烽火配妙计及狼烟时，C03 窗先于 HKTrickResolve.cpp:179–191 的 N05 和概率处理，顺序未完成，随 02 核实并校正。不可把五谷移后简单套到所有群攻。验一次抽样、全目标共用，放弃或无效不重掷，30F 正式复验。与延期的目标额度问题分开。

另有三处留正式步复验，不提前要求完整英雄。B373～378 的五谷按存活数亮，当前 HKTrickFlow.cpp:453–456,674 用排免疫后的目标数，且 HKTrickResolve.cpp:458 任一锦囊退出均清全局池。29E/32E 分开验存活数、免疫、选牌顺序和嵌套父池恢复。B354～360 及 [32F](../../HK-CORE-005/Steps/32F.md#L44)要求集权含芦叶枪双底，当前单取动作不能抵正式双底，按致伤明细与仍归属事件的交集核验，排除费用和无底伤。

## 顺序

1. 提案方先保存本轮两稿，按编号回应，改第 2 轮提案和状态。用户决定前不启动代码整改或 29A。
2. 采纳后，仅对确认阻断范围开 CRDocs L2。先锁规则、原断言、合法来源、真实时点、修前失败或等价反证。先打通普通摸二的请求、获得和完成，再接无中、额外摸牌及分配，补底牌取得和同类移牌复核，接五谷与群攻时序。跨步复验按 29C/D/E、30F、32F/I 原任务单保留。
3. 独立处理私密选项隔离。目录归属随每处写点同步，最终逐项核 164 条。01、04 及五项 P2 不另设前置门禁。对拒绝和跳过比较手牌、费用、额度、三流、预算及残留，同窗再合法提交。涉及同实例最后额度时对照竞争、独立实例、失败和恢复，合法发动后的自然失败按原计次策略保持已付成本。
4. 同版执行两种 git diff --check、未跟踪核对、StaticGuard、Kernel 单文件 <800、UE 编译及完整无头回归。508 原名和有效断言零回退，新增正反例逐条核，保留 Fuzz、十万守恒、5σ、KP08、M6.Bench 和热路径检查。独审闭合后再按 [29A 的 13 行](../../HK-CORE-005/Steps/29A.md#L40)启动数据和底账，不把后步派发塞入 29A，不重做拆旧。

## 未核实

未实跑新增反例，未逐句重译 174 项全部旧断言、逐条动态触发 164 项、重建隔离双核或复跑 Shipping。正式配装、AI 整局、UI、战绩全字段转换未验。报告为本机文件。保持 [延期清单](../../../CRDocs/DEFERRED.md)及 M6 历史结论。架构建议中保留共用生命周期、按原因调度、逐席差分与组合复验。新模块拆分按职责和行数决定，正式牌解析随 29A～C，统计转换随 37。

## 结论

**CHANGES_REQUESTED，建议暂缓 29A。** 暂缓依据为五谷真实牌序错误、008 观察边界及 006/011 已批准交付缺口。未确认 P0，不能按六组玩法 P1 整包整改。29A 数据加载本身无已证技术障碍，暂缓属于基线准入建议。下一位为 Codex 提案方，按上述编号修订后再交独审。本轮不变更业务、测试、决定、记忆或 CRDocs。
