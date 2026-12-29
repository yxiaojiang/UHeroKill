# HK-CORE-011｜M6 停工复盘、等价复验与切流门禁独立审核

2026-12-29 · 第 1 轮 · Review Tier `L2` · 独立 AI 审核（保留 09:10 首审记录并合并独立复核补充/校准） · `CHANGES_REQUESTED`

[本轮提案](PROPOSAL.md) · [交接状态](STATUS.md) · [第 5 轮代码独审](../../../CRDocs/REVIEW.md) · [分批清单](../../../CRDocs/M6_R5_FOLLOWUP.md)

## 本轮核对了什么

用户要求先独立审方案，确认后才实施；随后由第二位独立 AI 在保留 09:10 首审记录的前提下独立复核源码、基线、报告与首审结论并合并写回。按 [007 切流门禁](../../HK-CORE-007/VALIDATION.md#L90)、[008 统一状态](../../HK-CORE-008/PROPOSAL.md#L129)、[009 执行顺序](../../HK-CORE-009/PROPOSAL.md#L114)、[010 单机口径](../../HK-CORE-010/PROPOSAL.md)及[项目规则第九条](../../../.claude/Rules.md#L70)核对。正常场景为 Windows 离线一名玩家与 1～6 名 AI 共用规则。以下意见均针对已批准的回归、阶段交付与工程门禁，未发现足以判定正式对局 P0/P1 的新证据。

- **首审核查范围（09:10 原记录）**：在 `codex/architecture-eval` 上核实 HEAD 为 `21ded6f`。用 `git show` 读取基线的 S19A、S19B、S20、S21、S28、S28A 原例和辅助函数。按完整名称反查 [174 项台账](../../HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[独审定位表](../../../CRDocs/M6_R5_L2.md)与[复盘清单](../../../CRDocs/M6_R5_FOLLOWUP.md)。检索 `Source/HeroKillCore` 的 Kernel、Decks、`HeroKillData`、`HeroKill` 和 `HeroKillTests`，核对定义、注册、请求、提交、回合恢复、死亡和存档。比较主树与同级隔离树文件及现存 `index.json`。环境据报告为 Windows 10 22H2、WindowsEditor，UE 5.4.3 Win64 Development 取自[独审记录](../../../CRDocs/REVIEW.md#L10)。
- **独立复核补充范围**：独立重算 [独审定位表](../../../CRDocs/M6_R5_L2.md) 与 [分批清单](../../../CRDocs/M6_R5_FOLLOWUP.md) 76 项集合一致性；全量计算主树与隔离树（`HeroKill_M6R5_20261227_105803`）`Source`/`Content/GameData`/`Config`/`Tools/Scripts` 的 SHA-256 与 6 份 `index.json` 元数据；逐文件统计 `Kernel/` 76 文件物理行数；通过 `git show 21ded6f` 独立读取原例 56、59、61、69、72、93、124、144、149、152、172，并追踪现行 `CommitDrawCards`/`PreviewDrawNeedsWindow`/`HKCardMoveWritePoint`/`HKBattleFlowWindowStep`/`HKProbabilityRuntime`/`HKAtomicCatalog`/`HeroKillM6PairProbe` 及 `git grep FHeroKillBattle 21ded6f` 跨模块依赖。本轮全过程为只读静态核查，未编译、未运行 UE、未修改业务代码或提案。

## 属实

- **原名范围。** 复盘表 76 个编号无重复，与独审标为未完成的集合完全一致（经独立脚本逐号校对：76 = 7 明确缺口 + 69 待核，差集为空）。其余 47 项正文一致、46 项业务分支等价、5 项批准变化按原证据范围保留。第 106 项可随组复验，计入已有证据。目录、同局和切流另有交付，不能用 76 项的完成率代替 M6 进度。
- **报告和版本。** [基线 483](../../../AutomationReports/Run_20261226_195516_155541/index.json)的全部名称及 174 原名都在[主树 503](../../../AutomationReports/Run_20261229_083313_30adfa/index.json)中。[隔离 509](../../../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_083120_5bfa53/index.json)仅多六项 Pair。[独立探针](../../../../HeroKill_L2_20261229_083300/AutomationReports/Run_20261229_083835_7a55a2/index.json)为 Partial、Overlap 两项。报告均为成功，零警告、失败及漏跑。独立 SHA-256 核对确认：主树 `Source/` 274 份、隔离树 339 份，273 份共用文件字节一致，仅 `HeroKillTests.Build.cs` 一份存在 `bUseUnity = false;` 差异，隔离树另多 65 份（64 旧文件 + `HeroKillM6PairProbe.cpp`）；`Content/GameData`(7)、`Config`(3)、`Tools/Scripts`(11) 均零差异。当前比对只能确定现存内容。
- **数值与已核销项。** 主树日志有 100000 次移牌、3500bp 自然判定 100000 次命中 35153、区间 34246～35754，N=200 均值 0.1512ms、P95 0.2324ms，三项 UObject 增量为零。隔离同机测得旧核和新核均值 0.03714ms、0.12958ms。保留原报告及样本范围。[D04](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L43)包含 SQLite 冷读、槽位和实例回读、4900bp、摸牌及结算幂等，主树报告有该原名。05 与 M2-D04 维持核销，随最终候选复验。
- **61、144 可走合法内核入口。** 61 旧实体 5 是桃。现例挂起时只试药、装备、结束、推进和攻击。另给席 0 留一张合法乐思，在席 1 防御时试放，核[挂起守卫](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L42)的拒绝原因及全状态，原号交闪后原牌同目标可放，保留原用药正反例。144 原例用夹具把普通摸牌锦囊直移判定区，实际断言为三区数量和 B83 中断日志。新局可让末敌先装备、前席向其放合法延时，随后由另一友席致死并全员放弃救援。核[死亡确认](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L501)与[终局写点](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L318)的胜负、原因、三区实体及绑定（源码细节补充：终局路径先执行 `CheckAndTriggerImmediateTerminal()` 发布 `G07/G08` 并 `AbortAllFramesForTerminal`，随后记录无窗 `L09`，`L10/L11` 均为零次）；非终局才核专属先行和 L11 一次。两例均可保留原业务断言。

## 不成立或说重了

**011-R1-01 · 第 8 批，切流先决条件。** [历史双核报告](../../../AutomationReports/Run_20261226_205137_106d36/index.json)与[拆后报告](../../../AutomationReports/Run_20261226_205602_e621c2/index.json)各有 501 个相同名称，生成时间为 20:52:20、20:56:45。相隔 4 分 25 秒，只能证明报告先后。[首轮独审](../../../CRDocs/archive/2026-12-26_StepM6_第1轮切流与独立审核/REVIEW.md)已指出断言漏项。首次切流前等价完成仍缺证，后补证据不能追认历史。

同版隔离复验可以满足**本次候选**的门禁，前提是按 [007](../../HK-CORE-007/PROPOSAL.md#L69)重建实际切流顺序。提案把切流演练写成可选，且把数值与静态检查集中到终验，可能出现旧核已移除才发现前置失败。最小修正是把以下操作写成必经步骤。

1. 从基线保全旧核及旧入口，另存候选完整清单和哈希，含未跟踪文件。区分基线原名、候选同名和隔离探针，列明测试构建差异。主树保留现状。
2. 在保留旧核的隔离工作副本完成 01～04、D04、174、159、164、原名 Fuzz、组合重放、两项 10 万次、5σ、同机性能、零 UObject、静态零错零警及 Kernel 小于 800 行。留存带版本、实际入口、逐例结论和报告的前置记录。任何有效断言未闭合、原因不明的业务差异或门禁失败都停在这里。
3. 仅在先验通过后于该副本切换入口、拆除 64 文件，记录前后差异。核对拆后与主树的一致性，重跑全量和五项门禁，交独立 L2。候选发生变化时重新核受影响的前置证据。若找不到可复核的切流前入口或无法重建该过程，M6-R1-06 继续 OPEN，由执行者补齐入口和同版证据，独审复核。此前的历史缺证单列保留。

> **独立复核校准（011-R1-01 入口界定）**：独立执行 `git grep FHeroKillBattle 21ded6f` 与 `git diff 21ded6f` 核实：`Source/HeroKill/`（3 文件模块壳）和 `Source/HeroKillData/`（仅含结算 DTO，单将配装校验已于 M2 抽离中立能力查询）均**不依赖旧 `FHeroKillBattle`**。因此本阶段“切流前入口”的精确文件边界就是：① `HeroKillCore` 保留的 64 个旧战斗文件；② 基线 `21ded6f` 的 174 原名测试（已留存基线报告 `Run_20261226_195516_155541` 483/483）；③ 隔离副本的 `HeroKillM6PairProbe.cpp` 与 `HeroKillTests.Build.cs`（`bUseUnity = false;`）。上述第 3 步“在该副本切换入口、拆除 64 文件”应明确落地为：前置全通后，在同一隔离副本移除 64 个旧文件与 `HeroKillM6PairProbe.cpp`、还原 `HeroKillTests.Build.cs` 与主树一致，校验拆后 `Source/` 274 份与主树 100% 字节一致再复验全量与五项门禁；且隔离副本无 `.git` 元数据时，须写明沿用独立临时索引执行 `StaticGuard` 留证。

**011-R1-02 · 第 1 批，56、59 的旧夹具边界（含 56 重洗链源码纠偏）。** 两例的有效断言是写前拒绝、提交后封口、已提交状态保留及禁止重试。须逐子案指定实际注入点和兼容处理。

- **56 应答。** 旧 S19AHardening 第 424 行是错牌保号后放弃，提交后续体失败。现 [SubmitDecision](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L765)在处理成功后追加输入、发布 C14、再推进。应核原应答已受理、续体失败、故障诊断、请求关闭且不写规则胜负。用原号再答及推进均失败。另局空等待无法证明此时点。
- **56 重洗（首审建议 + 独立复核三层断点纠偏）。** [牌区已有一次性注入](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L169)，在洗完、第二次取牌前失败。内核[牌区访问为只读](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L231)。首审原建议先经受限测试入口复用该点并验失败能否传到封口；**独立复核源码已静态确证直接复用该点必在预览阶段提前失败且无法封口，存在三层断点**：
  1. **预览副本提前撞墙（零写入）**：[CommitDrawCards](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L199) 第一步调用 [PreviewDrawNeedsWindow](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L314)，后者值拷贝 `FHeroKillCardZoneManager PreviewZones = Zones;`（连带拷贝 `bTestFailAfterRecycle == true`）并调用 `FHKCardMoveWritePoint::CommitDraw`。注入故障会在预览副本上直接触发返回 `false`，导致真实 `Zones` **未执行回收且零写入**，甚至真实标志仍未消费；
  2. **部分写入状态丢失且未封口**：真实回收后第二段补摸失败时 [DrawCards](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L158) 已置 `Outcome.bStateMutated = true`，但 [CommitDraw](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L569) 丢弃了 `bStateMutated`，[CommitDrawCards](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L209) 收到 `!OutResult.bSuccess` 仅释放预算并返回 `false`，**未调用 `SealFault`**；
  3. **多处调用方静默吞错**：全 `Kernel/` 共 10 处业务调用 `CommitDrawCards`，其中[正常回合摸牌](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L270)和[战时概率摸牌](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCombatProb.cpp#L502)直接忽略 `false` 返回值继续推进。
  **最小修正**：预览副本在调用 `CommitDraw` 前屏蔽一次性测试故障注入；`FHKCardMoveWriteResult` 透传 `bStateMutated`；`CommitDrawCards` 在 `!bSuccess && bStateMutated` 时统一 `SealFault`；横查全部 10 处 `CommitDrawCards` 调用方（含 `HKBattleFlowTurns.cpp`、`HKBattleFlowCombatProb.cpp`、`HKBattleFlowKernel.cpp`、`HKJudgmentFlow.cpp`、`HKLoadoutFlow.cpp`、`HKSpecialInteractionFlow.cpp`、`HKTrickFlow.cpp`、`HKTrickResolve.cpp`、`HKWindowListenerExecution.cpp`）确保 `Faulted` 即止步。独立牌区测试或预算耗尽不能覆盖这条链。
- **56 延时与 59 参数。** [延时定义](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L8)按牌名和类型派生，[乐思弃置后](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L507)只处理跳阶段。未见原 `DrawOnSuccess` 或自填谓词入口。旧 56 第 499 行的弃置后补摸、59 第 423～485 行的空谓词、无花色、无颜色、倒置点数、负摸牌量逐项列为旧夹具差异。现行合法定义写前拒绝、零损和继续推进可直接验证。保留这些业务断言，若要以其他时点替代原补摸故障或取消旧参数断言，先请用户明确兼容口径。149 的 OTHER 摸一同样处理。
- **59 部分提交。** [独立探针源码](../../../../HeroKill_L2_20261229_083300/Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L473)实际放入的是 `CARD_DEMO_DELAY_SKIP`，演示名为[乐思](../../../Content/GameData/Cards/demo_cards.json#L127)。探针先直移无绑定实体 2，再用合法放置入口放实体 1，核 1 和当时牌顶已弃、2 原位、故障封口及守恒。原名补回该子案，明确记录牌顶身份。夹具直移限布场。

## 遗漏

**011-R1-03 · 第 2 批，兼容裁决须提前。** 三项均有现行入口可以先验的部分。全量原断言仍需明确支持范围。下列差异属于批准回归的工程缺口，未证实正式玩家或 AI 能触发玩法错误。

| 原例 | 静态核对及影响 | 最小处理 |
| --- | --- | --- |
| 72 | 旧 S20 第 209～262 行要设置、取消、重设和提交主动技。全仓递归检索确认仅见[直接发动](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L8)，[攻击意图](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L50)仅用于杀。[现例](../../../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L60)缺费拒绝后直接提交，无法观察合法选择被取消。 | 保留原阶段拒绝和合法付一摸二、先计次、日志及超限拒绝。请用户确定是否保留内核主动技意图，或批准由真实调用方承接未提交选择。后者须有可执行的取消及重提证据，不能用测试局部变量或未来 UI 核销。 |
| 93 | 旧 S21 第 538～559 行是临时状态贡献者加 2000bp。[注册规格](../../../Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h#L76)和[合并](../../../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L168)只留贡献标识，[装配求值](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutEvaluation.cpp#L142)读取主印等级。现有 [Status 来源](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L327)用于独立嵌套授权，未见原临时增量链。 | 先核同实例、撤一保留及独立组。请用户确认受限状态贡献兼容范围，再验 3000→5000→3000、单次判定及原实例计次 1→2。等级覆盖独立核算，遵守 [B37～40](../../../.claude/contexts/requirements-2026-12-18.md#L46)。**独立复核补充**：基线 124（S25 第 335～571 行）前段为双费/增减摸牌/追加子效果/替换条件/9000bp 换槽，后段（第 516～571 行）为**同名辅印不同等级 `Merge 7500 / Independent 5500` 换槽**，与 93 临时状态贡献者机制不同且受正式规则同种辅印禁叠装约束，提案须把 124 后段的演示/测试边界与 93 分开标明。 |
| 152 | [开问](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L512)只遍历座位，[提交](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentDecision.cpp#L135)只记席位，[统一策略](../../../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp#L164)还拒绝原生实体响应携带显式来源。受限注册两项也无法直接产生同席第二问。 | [006](../../HK-CORE-006/Steps/28C-10.md#L30)与 [B102/B103](../../../.claude/contexts/requirements-2026-12-18.md#L88)要求独立来源，建议保留原例。以受限定义明确来源身份、开问与提交共用重验，核 A→B、重用 A 保号保牌、异席 A、旧牌弃置及子树恢复。若拟缩减原例或调整来源授权，须先请用户裁定。正式[变法](../../../.claude/contexts/requirements-2026-12-18.md#L367)仍为原生专属。 |

**011-R1-04 · 第 6～8 批，双核差异的归属。** 原 S19B 第 609～735 行按独立 PCG、流号 199、30% 探针和 75% 出牌执行。[当前原双席](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L324)已含拆、牵、延时分支，但用线性递推、整手顺扫、装备优先选牌和额外直接判定。[全栈快照](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L321)仅有帧头和子结果号。第 6 批先核原策略和父项状态，分开记录驱动抽数与对局三流。遇合法分歧，按各自候选继续重放，核首个差异及后续费用、实体、次数和恢复。保留原前 20 局零截断及后 10 局的原判据。

[固定策略 Pair](../../../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp#L597)与 69 的 30 局是两组样本。前者的 15 次敌方救援、15 局终局牌区差异须按局号和实体核对，不能由后者代证。把逐局对账列入第 6 批，与原策略分开交付。第 7 批若改动共用入口，回到受影响的原例和轨迹。第 8 批仅负责冻结版复验、切流和交接。

> **独立复核校准（011-R1-04 15 局现状）**：审读 [HeroKillM6PairProbe.cpp](../../../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp#L595-L613) 与 L673～680 确认，现有 `SeededTurns` 在非终局每步均全等校验了牌区/血量/三流/MoveSeq，在 15 局终局差异中也已逐实体校验 `New.Settlement[0]`、`New.Hand(Dead)`、`New.Equip(Dead)` 均落入 `Old.Discard`、`New.L11 == 0`、`Old.Hand(Dead) == 0` 及存活席一致，敌方救援 15 次亦校验了对方濒死条件。**尚缺的精确收口点**为：① 补集合基数闭合断言（`Old.Discard.Num() == New.Discard.Num() + DeadHand + DeadEquip + DeadJudgment + 1`）与终局 `DrawPile`/`Judgment` 一致校验；② 按种子输出差值实体明细便于复审核账。主要工作量应聚焦在补足 `SeededTurns` 缺失的拆/牵/延时/判定摸牌动作池与原策略 69 双核差分，避免重复重写已有校验。

**011-R1-05 · 第 7 批，先查生产记录再补断言（独立复核已坐实两处断链）。** [目录](../../HK-CORE-006/CATALOG.md#L232)要求 S10/S11、P02、Q02/Q03 保存请求续点、关闭与跳过原因、父游标和退出原因。[当前专项](../../../Source/HeroKillTests/Private/HeroKillS28C12CatalogPayloadsTest.cpp#L241)只看到请求换号、栈深及零抽样。生产目录的[登记符号](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L222)部分指向独立核。搜统一内核未见这些编号的直接发布，须沿请求、概率记录和帧操作核实等价载荷。若缺实际记录，先补共用写点，再验正反例，不能用测试自行推算的原因代证。[05.28](../../../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L525)应先断言两次等待及提交成功。07.10 在[同局链](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L764)中须让被跳席本人持延时牌，延长局数或另设同局分支确保下次轮到该席，核零提前翻牌、到期一次和实际判定。

> **独立复核源码坐实（011-R1-05 两处具体生产缺口）**：
> 1. **P02 玩家放弃漏斗在统一内核真实断链**：全仓递归搜索确认，[概率运行时](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L268-L276) 虽已实现 `bPlayerDeclined → Funnel.Record(PlayerDeclined)`（且生产落库表 [SkillStatistics](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L253) 已设 `PlayerDeclined` 列），但 `FHKBattleFlowKernel` 生产路径中**从未将 `bPlayerDeclined` 置真**；[窗口确认放弃写点](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp#L335-L350) 仅标记 `MarkSingleItemDeclined`（或 `TryCancelAfterEnteringPayment`）即返回，未向 `ProbRuntime` 记账。这正是现有专项测试只能验“无自然记录”而无法验 `Funnel->PlayerDeclined == 1` 的根因。须在共用窗口放弃/取消路径补齐配装概率技的 P02 记账写点并核对正反例。
> 2. **目录 `OwnerWritePoint` 符号与生产代码脱节**：全仓递归核查确认，[HKAtomicCatalog.cpp](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L55-L243) 中 `G/S10/S11/Q01～Q05` 仍指向独立核 `FHKCombatKernel::*`，而 `A/J/N/S12～S17` 登记的 `HKStrikeAndTrickFrames::*`、`HKJudgmentFrames::*`、`HKDelayedCardFrames::*`、`HKInteractionFrames::*` 以及 `P01/P02` 登记的 `FHeroKillProbPipeline::QueryEligibility` / `RecordSkipped` 在整个 `Source/HeroKillCore/` 中**均不存在对应符号**；全模块亦无 `S10/S11/P01～P04/Q01～Q05` 的生产发布。按 [28C-12 第 1 条](../../HK-CORE-006/Steps/28C-12.md#L27)“逐项填实际生产符号、唯一入口”，第 7 批须将 `HKAtomicCatalog.cpp` 的 `OwnerWritePoint` 同步为统一内核真实符号，并补齐 `S10/S11/P02/Q01～Q05` 的共用结构化记录写点。

**011-R1-06 · 第 1 批前置及后续各批（独立复核新增），`Kernel/` 关键文件贴死 800 行硬上限的拆分前置。** 独立统计 `Source/HeroKillCore/{Public,Private}/Kernel/` 76 个文件物理行数：`HKBattleFlowKernel.cpp` 已达 **797 行**（余量仅 **3 行**）、`HKBattleFlowKernel.h` 已达 **792 行**（余量仅 **8 行**）、`HKStrikeResolve.cpp` 已达 **790 行**（余量仅 **10 行**）；其余 `HKKernelWritePoints.cpp`(772)、`HKCardMoveWritePoint.cpp`(765)、`HKTrickResolve.cpp`(762) 亦接近上限。提案仅在第 8 批终验列明 `Kernel < 800` 行，但第 1 批（56 故障注入与提交/摸牌封口）、第 2 批（视裁决可能扩展的 72/93/152）、第 6 批（69 全层非顶层帧快照）和第 7 批（S10/S11/P02/Q01～Q05 共用记录）均会向 `FHKBattleFlowKernel` 增加声明或逻辑，若无前置拆出安排，第 1～2 批即会撞破 800 行门禁，拖到第 8 批拆分将迫使前置复验全部重跑。

**最小修正**：在第 1 批动代码前明确职责余量预留方案——将 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L321-L331) 中仅自动化测试使用的内联实现外迁至低行数单元 [HKBattleFlowTestSupport.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp)（295 行）或 [HKBattleFlowDiagnostics.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp)（327 行），69 全层快照和目录诊断查询统一落入这两处；将 `StaticGuard` 与 `Kernel < 800` 行检查前移为每批收口必检项（而非仅第 8 批终验）。

## 顺序

保留八批，调整停点与前置动作。用户确认后先归档 CRDocs 第 3 轮、登记确认及旧断言依据，保全基线和现状；**第 1 批改代码前先按 011-R1-06 释放 `HKBattleFlowKernel.{h,cpp}` 行数余量**。每批先复用证据，补缺项后定向回归并同步核 `StaticGuard` 与 `Kernel < 800` 行。遇未决兼容项暂停该分支，其他独立项可继续。

1. **13 项**。先按 011-R1-06 腾出 `HKBattleFlowKernel.{h,cpp}` 行数余量。核 56、59、61、144 及同类入口：按 011-R1-02 修复 `PreviewDrawNeedsWindow` 屏蔽故障注入、`FHKCardMoveWriteResult` 透传 `bStateMutated`、`CommitDrawCards` 部分写入封口并横查 10 处摸牌调用方；核 59 部分提交封口纳入原名、61 挂起放合法延时、144 末敌三区终局冻结。固定 69 旧驱动、观察量和双核配置。
2. **16 项**。先核 72、93、152 与 149 的边界，查同类取消、来源、判定和恢复（同步关联 124 后段同名辅印 `Merge/Independent` 的演示/测试边界）。提交兼容裁决及工时重估，涉及授权变化或正式规则边界先停。
3. **14 项**。演示十牌、装备、实体去向、英雄自带技，核 68 的真实用药与选牌。
4. **14 项**。配装、改费、阈值、追加、换槽与跨层开局，分别核 124 前段正规换槽与后段同名策略边界。
5. **18 项**。嵌套、观察者、双闪、舍身、妙计、仿用与主动记录，核 172 的杀、桃分局。
6. **1 项 + Pair 对账**。69 原双席 PCG 策略、全层快照（落入 Diagnostics/TestSupport）、同核复跑及双核差分。保留多席和综合组；另按 011-R1-04 校准口径，补齐 `SeededTurns` 15 局精确集合基数闭合、终局 `DrawPile`/`Judgment` 对账与分种子明细输出，并补拆/牵/延时/判定摸牌双核对照。
7. **跨步复验**。按 011-R1-05 与 [28C-12](../../HK-CORE-006/Steps/28C-12.md#L27)：先在共用窗口放弃路径补齐 P02 `PlayerDeclined` 漏斗写点、同步 `HKAtomicCatalog.cpp` 为统一内核实际符号并补齐 `S10/S11/Q01～Q05` 结构化记录，再核 159 行、164 项目录、两条基准轨迹、原 30 行的 40 处映射、05 的 28 个子案（05.28 先证两次等待与提交成功）及 M1～M3 同局业务（07.10 被跳席本人留置延时牌并验证下轮实际判定）。核 06.02 两底牌恰好清空、同号拒重再答，保留独立结构测试及 S21 末项限制。若改动共用入口，回查受影响的前六批。
8. **切流终验**。执行 011-R1-01（含精确入口界定与隔离树临时索引静态检查）。隔离副本前置全通后，在同一副本拆除 64 旧文件与 Pair 探针、还原 `HeroKillTests.Build.cs`，核对拆后与主树 274 份 `Source` 100% 字节一致，再核主树全量、五项门禁及独立 L2。M6 通过并提交后按 29A～32K 的 573 行，再接 33～39。05.26 的 Shipping 由 39 承接。

**工时。** 八批合计 72～119 小时，按 8 小时为 9～14.875 人日。前五批 46～76 小时，后三批 26～43 小时。算术成立。[上轮工时表](../../../CRDocs/M6_R5_RECHECK.md#剩余整改与工时)覆盖不同原例及当时的缺项，未给出本轮实耗。当前估算可作复用已有证据的暂估，不能当作上限。第 1 批对 69 只计驱动设计，第 6 批计实现与差异分析，第 7 批复用已有轨迹，第 8 批计固定版本复跑。第二批后按实际用时、待补入口和受影响复跑量校准，单列：56 共用摸牌写点封口与 10 处调用横查、011-R1-06 `Kernel < 800` 行职责拆出、兼容实现（72/93/152）、P02 与目录符号/写点补齐、隔离切流重建及再次复验。独审、等待用户裁决和另行批准的规则扩展另计。

## 未核实

未找到首次切流前的完整源码快照和逐例等价记录。现有报告无法证明当时的入口和删旧顺序。新候选的 56 摸牌封口修复后实测传播、P02 漏斗补链后的战绩衔接、69 原动作池双核命中与首个分歧、目录载荷、逐局差异及运行耗时须在获准实施后实测。正式 UI、AI 整局、全目录实装、Shipping 与两项 P2 按[原延期清单](../../../CRDocs/DEFERRED.md)承接。

## 结论

**CHANGES_REQUESTED。** 请提案方保存第 1 轮材料（含本合并审核稿），按 `011-R1-01`～`06` 修订第 2 轮。修订重点：
1. 把同版隔离先验、同副本拆旧（含精确文件清单与临时索引静态检查）及拆后复验写成必经顺序，历史缺证独立保留（`011-R1-01`）；
2. 明确 56 重洗补摸失败的三层源码断点（预览拷贝屏蔽故障、`bStateMutated` 透传与 `CommitDrawCards` 封口、10 处调用方横查）及 59 夹具边界（`011-R1-02`）；
3. 明确 72、93、152、149 及 124 后段的兼容裁决停点与可先验范围（`011-R1-03`）；
4. 明确 69 原策略双核差分与 `SeededTurns` 15 局精确集合闭合/明细输出的分工（`011-R1-04`）；
5. 补齐 P02 放弃漏斗写点、`HKAtomicCatalog.cpp` 实际符号对齐与 `S10/S11/Q01～Q05` 结构化记录，以及 05.28/07.10 断言（`011-R1-05`）；
6. 在第 1 批前置安排 `HKBattleFlowKernel.{h,cpp}`（当前 797/792 行）余量拆出并将 `Kernel < 800` 行检查前移至每批收口（`011-R1-06`）。

M6 第 5 轮代码审核仍为 `REJECTED`，当前停工。方案收敛后由用户决定采纳和开工时间。
