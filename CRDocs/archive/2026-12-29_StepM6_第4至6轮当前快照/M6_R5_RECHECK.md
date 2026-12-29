# M6 第 5 轮改写用例复核与剩余整改清单

2026-12-28 · 执行者只读复核 · 基线 `21ded6f` · 分支 `codex/architecture-eval` · 第一批开工前快照

> **第三批收口更新（2026-12-28）**　第三批（原例 `69` 全栈非顶层帧快照与拒绝续点、`M6-R1-03` 15 个查询/记录载荷与 `T12/H16` 同步、`M6-R1-04` 同局 M1～M3 闭环、`M6-R1-06` 273 份共用源码同步与 6 项双核差分）已全部完成并收口。主树全量 **[503/503](../AutomationReports/Run_20261228_170050_b81f46/index.json)** 与隔离副本全量 **[509/509](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_170236_324553/index.json)** 全绿（0 失败 / 0 警告 / 0 漏跑），StaticGuard（282 文件，ERROR 0 / WARN 0）、两类 `git diff --check` 与 Kernel 行数（76 文件最长 797 行）全通过。127 个改写原例累计执行者复核：**已完成 116（含原例 69）、已有等价证据 6（28/29/56/93/126/152）、已批准变化 1（37）、架构差异待独审 1（59）、保留差异 3（34/60/80）**。状态已送交 `READY_FOR_REVIEW`，等待独立 L2 复审，未提交 Git。 [第三批收口报告](IMPLEMENTATION.md#第三批收口双核差分与最终双树全量回归) · [99 项处置汇总](#第二批-99-项处置汇总)

## 第二批 99 项处置汇总

以下按 7 个业务分组如实列明第二批全部 99 个原例的处置状态、旧断言/规则依据、新代码与测试入口及剩余边界（原例 69 属第三批，不在本表核销）。

| 组别 | 原例编号 | 处置状态 | 对应入口与关键验证依据 | 差异/剩余边界说明 |
| --- | --- | --- | --- | --- |
| A（15） | `23, 25, 26, 27, 30, 31, 32, 33, 35, 36, 38, 42` | **已完成（12）** | [S09](../Source/HeroKillTests/Private/HeroKillS09HeroAndBattleTest.cpp)～[S15](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp)；含 `NormalDraw` 计次修正、双马抵消/卸马重试、加一减二归零、零回复拒药、锦囊挂起取底牌、指定席摸牌/禁回收 D08、双空原因诊断 | 无 |
| A（15） | `28, 29` | **已有等价证据（2）** | [S11](../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp) + [S28C05.06](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L246)；核根父号、结算实体、取消清栈与活父帧重复交付拒绝 | 旧手设游标 `4→7→4` 仅有真实帧栈结构对照，保留待独审 |
| A（15） | `37` | **已批准变化（1）** | [S14](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp)；核无懈重试、四席前项失效跳过后项与非终局弃牌、两席终局保留底牌 | 按已采纳 B2/B83 调整敌方救援与终局弃牌预期，保留待独审 |
| B（14） | `53, 54, 55, 57, 58, 61, 62, 63, 66, 67, 68, 70` | **已完成（12）** | [S19AHardening](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp)、[S19ARegression](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp)、[S19BDispatcher](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp)、[S19BSkillAndPanel](../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp)；本次补齐 58 手捧雷 `Judgment→Judgment` 重绑、62 锦囊白名单/弃牌实体序/跨轮记录、70 缺费与限次耗尽双点重验 | 无 |
| B（14） | `56` | **已有等价证据（1）** | [S19AHardening](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp)（含 58 重洗补摸 1/2 格预算封口、故障探针及 60 延时弃置后封口） | 结算后特定故障点与旧核对照保留边界 |
| B（14） | `59` | **仍未完成 / 架构差异待独审（1）** | [S19ARegression](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L46) + [HKDelayedFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L42)；已补空牌名/类型矛盾/同名禁重/错目标零损拒绝 | 旧 `TryPlaceDelayedForTest` 支持自定义空谓词/非法花色点数/负摸牌量；正式 `TryPlaceDelayedTrick` 由牌定义派生谓词无对应参数，不得以相近拒绝代证，待独审裁决 |
| C（17） | `72, 74, 75, 76, 77, 78, 79, 81, 85, 86, 89, 91, 92, 94, 95, 96` | **已完成（16）** | [S20SkillActivation](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp)、[S20R2Hardening](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp)、[S20R3PostDamage](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp)、[S21ReviewRegression](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp)、[S21AdvancedSkills](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp)；本次治本修复 [HKDecisionPolicy.cpp](../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp) 放弃夹带与分支窗目标守卫（85）及 [HKBattleFlowWindowStep.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp) 仅全候选失效才结清（79 对齐 M5 R9），补齐 91/94/95/96 全剩余分支 | 无 |
| C（17） | `93` | **已有等价证据（1）** | [S21AdvancedSkills](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L303) + [S24SealLoadout](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L171)；已验 `Reject/Merge/Independent`、双主印合并 `5000→3000` 保次、撤贡献者与独立双触发 | 旧例自带贡献加值 vs 新核双主印等级覆盖机制差别保留待独审 |
| D（7） | `99, 101, 102, 103, 108, 109, 110` | **已完成（7）** | [S22Coverage](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp)；本次补齐 103 确认窗提交旧武器 `OldId` 拒绝保号零移牌 | 无 |
| E（16） | `115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 127, 128, 129, 130` | **已完成（15）** | [S24SealLoadout](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp)、[S25SealRuntimeGates](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp)、[S25CrossSourceAndSwap](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp)（并保留 M5R7/R8 交叉证）；本次直接在原例补齐 115/116/120/121/123/128/129 全部剩余分支 | 无 |
| E（16） | `126` | **已有等价证据（1）** | [S25SealRuntimeGates](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp) + [M5R7SettlementParity](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L533)；真实 `H15` 回复窗核父帧等待、回血后追加摸牌、父子事件号与跨响应超限 | 旧例 `EFF_TRIGGER_TIMING` 触发与新核真实 `H15` 回复窗路径差异保留待独审 |
| F（11） | `144, 145, 146, 147, 148, 149, 150, 151, 153, 154` | **已完成（10）** | [S28MultiplayerCore](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp)、[S28AResumeAndJudgment](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp)、[S28ARegressionFixes](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp)、[S28AReviewR3](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp)；本次治本修复 B191 技能取消回合封锁与 B220/B274 重叠两刀独立沉鱼转移，补齐 144～151、153～154 全分支 | 无 |
| F（11） | `152` | **已有等价证据（1）** | [S28ARegressionFixes](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp)；已验同实例禁重判、异席同名改判、双取消跨轮重置、雷击 B132 与终局冻结 | 单席多改判来源受 `FHKSeatCombatProfile::bHasJudgeModify` 布尔位限制，属 Step 31/32 正式来源扩展边界，如实保留 |
| G（19） | `155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 166, 167, 168, 169, 170, 171, 172, 173, 174` | **已完成（19）** | [S28BPaymentResponse](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp)、[S28BReviewFixes](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp)、[S28BRound2Fixes](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp)～[S28BRound8Fixes](../Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp)；本次治本修复 [HKNullifyFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp) 原生无懈结算区逻辑底牌与响应方妙计（170～172），补齐观察者脱敏、双重声明、虎符、双闪、决斗、诀别/鸩杀、跨回收舍身、三类妙计与四类移牌全分支 | 无 |

> **历史开工前快照说明**：下文保留第一批开工前（23 已完成 / 100 待补证 / 4 实际差异）的原始只读复核快照与逐行缺口基线，供第三批与独立 L2 复审比对原始基线与本批收口增量。

## 复核结论

**127 个改写原例中，已完成 23 个，待补证 100 个，实际差异 4 个。** 按原名计，已完成占 18.1%，剩余 104 个。这里的比例只描述改写组的证据覆盖。M6 另有同局、目录与双核门禁，无法从这组比例推算整个阶段的完成度。原先估计的 2～4 个工作日偏低。

| 分类 | 计数 | 判断依据 |
| --- | ---: | --- |
| 已完成 | 23 | 原命题及结果在候选正文、共用入口或已采纳变化中有对应断言，且有通过报告。沿用已有独审和本轮源码证据，限列明范围。 |
| 待补证 | 100 | 有分支、输入、来源、时点、数据或副作用未能逐项对应。先复用已有证据，缺失才补测。部分已有实测，逐项列出最小缺口。 |
| 实际差异 | 4 | 两边对结果或预算边界有明确不同的预期，或已有双核结果差异。逐项核合法输入及规则依据，优先确定是否需要修正。 |

每个原号只计一次，实际差异优先于待补证。已完成是本次执行者复核结论，独审状态仍为第 4 轮 `REJECTED`。M6-R1-01、02、03、04、06 保持 `OPEN`，05 与 M2-D04 沿用核销结果。未新增正式玩法 P0/P1 结论。

### 核对范围

- 按[迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)和[第 5 轮反查表](M6_R5_TRACE.md)对齐原号、完整名称、基线及候选入口。逐项比对 127 个改写正文、直接断言、主要分支和相应共用场景。38 份基线测试文件与 Git 基线按行一致，候选测试文件与隔离副本逐字节一致。其余 47 个正文相同的原例沿用既有记录。
- 三份报告均含全部 127 个原名且状态为 Success。报告只提供用例级结果，缺少逐分支运行轨迹。本次只复核现有文件，未改代码、重编或重跑。已完成项保留原证据。对共用入口核对实际调用及关键辅助断言。[基线 483 项](../../HeroKill_M6R4_1798299173483/baseline/AutomationReports/Run_20261226_233457_8d2ec8/index.json) · [主树 501 项](../AutomationReports/Run_20261228_075039_4f1c4a/index.json) · [隔离 507 项](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_074933_7074f7/index.json)
- 第 4 轮的待办已有部分进展。A03 先查保护，C02 同事实重投、12.11 越界链、原双席装卸、七席恢复及固定策略双核对照已有证据。保留这些分支，仅补下面列明的缺口。[独审](REVIEW.md) · [实施与回归](IMPLEMENTATION.md#2026-12-28-最终回归)
- 纠正原例 38 的归属。非法弃摸牌堆、顺牵和过拆装备写在 36 的前半段。38 本身只验直移转交、弃置及守恒。37 的死亡目标是在发起时拒绝，仍缺前项结算后跳过后项。[36](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L69) · [37](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L151) · [38](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L216)

## 先核四项差异

| 原号 | 已有证据与判断 | 确认后验收 |
| --- | --- | --- |
| 34 | 双核救援探针中，旧核敌方先交药再自救，回至 1 血。候选敌方普通药拒绝，自救一次后放弃，停在 0 血。全放弃时旧核 0 血、弃堆 2，候选 -1 血、结算区留杀。另有 15/30 局终局牌区差异，胜负一致。 | 按 B2 核普通救援阵营限制。分别核 B83 终局冻结、非终局清理、死亡血量显示与牌区去向。对齐救援次数和合法支付，避免将不同动作的结果直接归为缺陷。 |
| 60 | 原预算 2、3、4 分别翻 1、2、2 张，3 在第二张弃置前停止，4 完整结算。候选分别翻 0、0、1 张，6 才完成。候选 4 格另用了只剩一张可判的布场。 | 先按原牌序对齐，再单列空堆。逐事件核根、延时帧、无懈、判定、弃置与预留，确认是否重复计费及失败前最后一次提交。 |
| 80 | 原例预算 1 只计杀，禁用时结清，有合格监听才超限。候选使用预算 2，杀和伤害各占一格，启用时第三格预留失败，扣血前封口。 | 同配置并列 1、2、3 格，禁用与启用各跑一次。核根号、伤害子事件、窗口预留、伤前写点和诊断。与 60 共用计费判据。 |
| 165 | 旧例断言双空舍身成功、零张、无分配。候选断言调用失败并保持进行中。测试未设直接分配授权上限，默认值为 0，生产预检可在摸牌前拒绝。 | 用有效上限及原张数，分别核双空、仅一张、足量和越权。双空应结清且无 S16/S17、无分配请求、守恒。先确认是否仅需改夹具。 |

34 的差异来自[隔离双核探针](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp)及[隔离报告](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_074933_7074f7/index.json)。60、80、165 对照的是两侧源码断言及已有通过结果。165 的拒绝原因依调用链推断，尚未单独运行有效授权样本。[008 B2、B3](../PlanDocs/HK-CORE-008/PROPOSAL.md#L40) · [B83 写点](../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L501) · [006 预算](../PlanDocs/HK-CORE-006/Steps/28C-05.md#L128) · [舍身预检](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L149) · [双空返回](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L620)


## 剩余整改与工时

优先级表示执行次序。先确认历史证据的处置，再跑四个差异的最小对照。第二批按业务链复用夹具，优先处理可能改变实际玩法的分支。第三批复用第二批的同局轨迹，补跨链差分。每批只跑受影响的定向用例，最后集中跑两份全量。涉及核心规则的差异需先确认依据。

| 优先级 | 工作包及原编号 | 执行与验收条件 | 预计工时 |
| --- | --- | --- | ---: |
| 先决 | 06 历史切流顺序 | 核已有提交、归档及报告时间，列出可证与缺失项。先向独审确认如何评价后补证据，保留原时序缺证事实。 | 1～2 |
| 第一批 | 01、02、06，34、60、80、165 | 先对齐输入及批准规则，复现四项差异。核终局清理、预算逐事件账和合法双空舍身，逐项给出保留、补证或修复依据。 | 4～8 |
| 第二批 | 01、04，23、25～33、35～38、42 | 共用双席开局、回合及请求夹具，核拒绝后状态与合法重试、父帧、目标及区域去向。 | 4～7 |
| 第二批 | 01，53～59、61～63、66～68、70 | 共用故障、回收及诊断夹具，覆盖已提交后失败、牌区哨兵、合法重试和输入历史。 | 5～8 |
| 第二批 | 01，72、74～79、81、85、86、89、91～96 | 沿正式技能装配、费用、确认、计次和子事件恢复补分支。核失效、额度耗尽和转化拒绝。 | 6～10 |
| 第二批 | 01，99、101～103、108～110 | 复用演示牌序与装备入口。验主动闪、距离和射程、来源世代、黑判及未发动分支。 | 2～4 |
| 第二批 | 01，115～130 | 按主辅槽、修正顺序、换级、锁定、成本与追加子效果合并复用场景。核实际费用、日志、概率和拒绝后的状态。 | 6～10 |
| 第二批 | 01、04，144～154 | 优先恢复嵌套死亡与反击、B76、B83、B132、B289、决定权恢复和判定来源。复用同局及28C-12已有轨迹。 | 7～12 |
| 第二批 | 01、03，155～164、166～174 | 先核观察者与支付、双闪及决斗，再核主动记录、仿用、妙计、强运与四类移牌。 | 8～14 |
| 第三批 | 03，目录与原子案 | 逐项补15个查询或记录载荷。复用真实分支核30行的40处映射和05-A～F的28项，逐例列出输入、时点、结果及禁止副作用。 | 5～9 |
| 第三批 | 04，同局状态 | 对照M1～M3业务断言，核同实例连续恢复、预算、跳席到期、正常摸牌及弃后换牌，保留独立结构用例。 | 3～5 |
| 第三批 | 02、06，69及全局差分 | 固定同一配置及种子，核完整动作池、每层帧、拒绝后续点及三流。按首个差异定位，分开记录批准变化和异常。 | 5～9 |
| 收尾 | 01～04、06，门禁交接 | 在同一候选上核等价，复验拆旧、两份编译、定向和全量、静态、两类差异检查及文件行数，更新报告后交独立L2。 | 2～3 |

**合计 58～101 小时，约 7～13 个八小时工作日。** 其中先决和第一批 5～10 小时，第二批 38～65 小时，第三批 13～23 小时，收尾 2～3 小时。以一人顺序执行、可复用现有夹具、主要补原断言和少量局部修复估算。100 个待补证项中，99 个归入第二批，69 单列于第三批。估时包含定向验证和最终回归，独立审核、等待确认及重大规则改造另计。第一批后依实际缺陷数重新估时。

先决事项的依据是[切流门禁](../PlanDocs/HK-CORE-007/VALIDATION.md#L90)。现有记录能证明主树已拆旧 64 个文件、隔离候选保留旧核及后续测试结果。缺少首次拆旧之前的完整等价报告。后补同步对照可证明当前候选行为，历史顺序仍待独审处置。若独审要求补历史原件而无法取得，单列阻断，暂停后续全量复跑。

### 跨项复用边界

- **02、06**　已有原双席 30 局及多席复跑。候选快照含手牌、牌区、持续状态、请求、三流、预算和栈顶进度。固定策略双核共 7369 步，胜负一致。补完整动作池及非顶层帧内容，出现不同请求时记录两侧动作与首个分歧，保留 15 局终局差异。[双席快照](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L69) · [隔离探针](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp)
- **03**　164 项已有定位。优先核 M01、C01、C15、A01、S10、S11、P01～P04、Q01～Q05 的实际调用、来源、载荷和不触发条件。已有门神优先顺序、C02 防重、12.11 诊断和 12.12 的 68 条注册映射。补实际事件及原子案差分，H16 的变更夹具仅作该写点证据。[保护顺序](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L202) · [重投](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L318) · [越界](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L565)
- **04**　七席主链已串联非法目标、意图重提、补摸、承接、次弃和轮转。正常摸牌、胜负及六阶段另有独立开局。核同一局的 M1～M3 映射，尤其是弃后实际换牌、旧号重试、跳席到期及父帧共享预算。[统一状态要求](../PlanDocs/HK-CORE-008/PROPOSAL.md#L129) · [七席](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L263) · [弃后恢复](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L571)
- **旁路清理**　按原路径复验，布场只准备初始状态。用实际技能、行动席出牌、正式执行、真实移牌、原实例和有效授权分别核对对应结果。留存各类负例的原号、费用、计次、三流、牌区及后续机会。保留结构测试及已核分支。

## 逐例清单

原号链接到[原断言与候选差异](M6_R5_TRACE.md#改写用例逐行差异)，入口链接到当前正文。原号沿用 007 台账。相同断言及共用函数需结合原文件查看。64、65 共用[白名单对照](../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L66)，97～102、104～107 共用[演示牌验证](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L87)。

### 实际差异（4 项）

| 原号 | 候选入口 | 已有证据与剩余动作 |
| ---: | --- | --- |
| [34](M6_R5_TRACE.md#L614) | [MultiRescueContinuesAndDeathSettlesOnce](../Source/HeroKillTests/Private/HeroKillS13VitalityDamageAndDyingTest.cpp#L105) | 双核救援探针已见敌方先交药与仅同阵营求药的差异，终局血量及牌区也不同。按B2、B3、B83核准，另补非终局判定区实牌清理。 |
| [60](M6_R5_TRACE.md#L632) | [JudgmentBudgetLifecycleAndDiagnostics](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L82) | 原例预算2、3、4分别翻1、2、2张，候选0、0、1张，6格才结清。对齐牌序、事件计费及失败时点。 |
| [80](M6_R5_TRACE.md#L651) | [BudgetBoundaryDisabledVsEligibleListener](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L78) | 原预算1只计杀，候选2计杀和伤害。禁用时收尾，启用时第三格预留失败且未扣血。按006核费用归属与边界。 |
| [165](M6_R5_TRACE.md#L721) | [SheshenExhaustedNoFault](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L59) | 原例双空舍身成功零张，候选断言拒绝。授权上限默认零，预检即可拒绝。先用有效授权验双空零张、无分配、无故障及守恒，再定修法。 |

### 待补证（100 项）

| 原号 | 候选入口 | 已有证据与剩余动作 |
| ---: | --- | --- |
| [23](M6_R5_TRACE.md#L604) | [DualSeatIsolationAndDealConservation](../Source/HeroKillTests/Private/HeroKillS09HeroAndBattleTest.cpp#L202) | 双席英雄、手牌和版本已验，补席0添加状态后席1仍为空及局内体力读回。 |
| [25](M6_R5_TRACE.md#L605) | [DiscardLimitAndEndCleanup](../Source/HeroKillTests/Private/HeroKillS10TurnFlowTest.cpp#L99) | 超限拒绝、足额弃置和清理已验，补原未超限直接进结束的独立分支及回合计数。 |
| [26](M6_R5_TRACE.md#L606) | [PhaseOrderSeatRotationAndSingleDraw](../Source/HeroKillTests/Private/HeroKillS10TurnFlowTest.cpp#L55) | 六阶段、两席各摸一次已验，按原每次摸一张复核牌堆、两席隔离、出牌计数及回合与整轮口径。 |
| [27](M6_R5_TRACE.md#L607) | [RejectWrongSeatOrPhase](../Source/HeroKillTests/Private/HeroKillS10TurnFlowTest.cpp#L145) | 现拒绝错席结束与弃牌，补起始阶段及非行动席实际出牌拒绝，核双方手牌与计数。 |
| [28](M6_R5_TRACE.md#L608) | [RequestGuardAndSingleParentRestore](../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L56) | 错局、序号、席位及重提均已验，补子帧父号、压栈前游标恢复与重复出栈拒绝，关联05.06。 |
| [29](M6_R5_TRACE.md#L609) | [CancelThenCommit](../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L100) | 取消与重提已验，补演示规则200轮和256预算、取消清栈、提交根父号与结算实体。 |
| [30](M6_R5_TRACE.md#L610) | [PriorityAndBudget](../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L137) | 同死、双空、轮限和真人死亡已验，补单死与双空同现及满轮独立分支，核终局只写一次。 |
| [31](M6_R5_TRACE.md#L611) | [TargetAndDistanceBounds](../Source/HeroKillTests/Private/HeroKillS12StrikeAndDistanceTest.cpp#L64) | 目标、超距及死亡拒绝已验，补死亡原因、双马抵消、下限及卸马后合法重试。 |
| [32](M6_R5_TRACE.md#L612) | [DefenseNegatesAndPassDamages](../Source/HeroKillTests/Private/HeroKillS12StrikeAndDistanceTest.cpp#L101) | 闪与放弃、错误响应、限次均已验，补弃堆恰两张、放弃后目标存活及按事件清空结算区。 |
| [33](M6_R5_TRACE.md#L613) | [SourceThenTargetAndZeroSkipsAfter](../Source/HeroKillTests/Private/HeroKillS13VitalityDamageAndDyingTest.cpp#L55) | 来源与目标修正、零伤与顺序已验，补目标减二抵消来源加一及同根无新增伤后。 |
| [35](M6_R5_TRACE.md#L615) | [RecoverClampedAndFullRejected](../Source/HeroKillTests/Private/HeroKillS13VitalityDamageAndDyingTest.cpp#L242) | 满血拒药与超量截断已验，补零回复拒绝和同一受伤席满血后再拒绝。 |
| [36](M6_R5_TRACE.md#L616) | [StolenBaseCardNotDiscarded](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L69) | 现为杀命中取底牌，补锦囊挂起中取回原底牌、放弃抵消和跳过默认弃置记录。 |
| [37](M6_R5_TRACE.md#L617) | [NullifySkipsAndDeadTargetSkipped](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L151) | 无懈重试已验，现死亡目标在发起时拒绝，补前项致死后跳过后项及原因、摸堆与胜负。 |
| [38](M6_R5_TRACE.md#L618) | [DrawDiscardAndTransfer](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L216) | 现仅直移转交和弃牌，补指定席摸牌、空判定区拒弃、禁回收缺牌及装备弃置。非法弃摸堆和过拆在36。 |
| [42](M6_R5_TRACE.md#L622) | [SuccessFailAndNoCard](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L303) | 红桃、点数失败和双空重试已验，补失败计数保持及双空原因文本或对应诊断。 |
| [53](M6_R5_TRACE.md#L625) | [CrossSuspendShallowLoopAndReset](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L147) | 跨挂起及重置已验，补浅栈恰足三格、第四次拒绝及正常满轮终局。 |
| [54](M6_R5_TRACE.md#L626) | [TrickRescueRestoresParentAndDeathOnce](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L211) | 双目标救援及死亡续项已验，补原次项摸牌、救援名单、致死终局阻断及重复胜负写入。 |
| [55](M6_R5_TRACE.md#L627) | [RealtimeDerivationAcrossAllMutations](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L298) | 装卸、转移、死亡及超距已验，补各次派生数值与卸装后射程回落，核死亡席防御修正归零。 |
| [56](M6_R5_TRACE.md#L628) | [PartialCommitSealsAndPrecheckRetries](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L108) | 预检重试与一般故障已验，补重洗后补摸失败、延时弃置后失败及结算后故障的已提交状态和封口。 |
| [57](M6_R5_TRACE.md#L629) | [StartClosureAndReentryGuards](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L44) | 失败开局、挂起重入和重试已验，补终局后推进和应答拒绝及同局重复开局。 |
| [58](M6_R5_TRACE.md#L630) | [PriorityRecycleIsolationAndEdgeFixes](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L365) | 牌顶、重洗挂起和空堆已验，补装备、判定、结算及移出区哨兵、延时重绑与固定种子洗牌序。 |
| [59](M6_R5_TRACE.md#L631) | [DelayedPredicatePrecheckAndPhaseFaultSeal](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L46) | 现测同名、类型、名称及目标拒绝，补空谓词、花色、颜色、点数、负摸牌量与部分提交后封口。 |
| [61](M6_R5_TRACE.md#L633) | [PendingZeroMutationAndFormalRecover](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L218) | 挂起零变化与恢复已验，补满血拒药、进攻马装入后结束出牌及实体弃置。 |
| [62](M6_R5_TRACE.md#L634) | [BudgetDiagnosticInputFidelityAndOrder](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L292) | 出杀诊断已验，补锦囊逐目标效果与白名单、弃牌实体、跨轮阶段记录及输入顺序。 |
| [63](M6_R5_TRACE.md#L635) | [RecoverRequiresEnabledHealDefinition](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L351) | 现测非药和禁用药，补空定义、缺失或无效回复、合法支付后归零及输入历史零增量。 |
| [66](M6_R5_TRACE.md#L638) | [AllTenDemoCardsAndNullify](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L58) | 演示十牌及盲选已验，补实际武器射程二、无懈抵消后手牌净减一和暗牌候选字段。 |
| [67](M6_R5_TRACE.md#L639) | [DataDrivenParamConsumption](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L197) | 牌定义伤害、摸牌与射程边界已验，射程二分支停在防御，补放弃后的命中与收尾。 |
| [68](M6_R5_TRACE.md#L640) | [RescueHealAndSelectEdgeCases](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L282) | 救援和旧令牌拒绝已验，补单次回复二、公开装备可见字段、失效拒绝后的输入历史及合法重试。 |
| [69](M6_R5_TRACE.md#L641) | [RandomActionsInvariant](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L714) | 原双席与多席均已跑，快照含状态、请求及栈顶进度，补非顶层帧内容、拒绝后的续点与旧核原动作池同轨对照。 |
| [70](M6_R5_TRACE.md#L642) | [StronglyTypedJsonAndRealtimeTwoPointRecheck](../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp#L20) | 当前只验禁用和死亡，补强类型数据拒载、旧快照保持及出队与确认两点的来源、费用、额度和跳过原因。 |
| [72](M6_R5_TRACE.md#L643) | [CancelZeroCostAndCommitConsumes](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L40) | 当前直接发动，补非出牌阶段拒绝、设意图后取消、零费用零计次及重提后的弃置和记录。 |
| [74](M6_R5_TRACE.md#L645) | [NoPreboundTargetConfirmDeclineFailAndSuccess](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L40) | 放弃与成功选人已验，补失败不选人不扣次及成功前后计次、候选名单与实际得牌。 |
| [75](M6_R5_TRACE.md#L646) | [StrikeDamageTriggersMandatoryOptionalAndUnmatched](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L62) | 强制与可选摸牌已验，补原受伤者获牌、未匹配实例零计次、技能来源、杀入弃堆及继续出牌。 |
| [76](M6_R5_TRACE.md#L647) | [TurnResetVsMatchPersistAndNewMatchReset](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L134) | 仅直接操作注册表，补实局两轮及新局真实发动、回合次数重置、整局额度保留与新局恢复。 |
| [77](M6_R5_TRACE.md#L648) | [RejectedBeforeEventAndBattleContinues](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L86) | 现为伤后带费技能隔离，补原主动强制带费写前拒绝，核无事件、日志、扣次和支付。 |
| [78](M6_R5_TRACE.md#L649) | [AutoExecutesWithoutPromptOnlyOnListenTiming](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L160) | 已验H08自动摸牌，补无关时点静默及执行日志、阈值、无抽样和一次计次。 |
| [79](M6_R5_TRACE.md#L650) | [DeclineZeroLossAndConfirmFlow](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L184) | 放弃与确认已验，补缺费重提、自然分母与放弃计数、目标失效后保留计次及效果未落地。 |
| [81](M6_R5_TRACE.md#L652) | [OptionalCostPrecheckRejectsAndResubmitsAcrossTargetRules](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L161) | 三种伤后费用路径已验，补延后选择前未预绑、候选包含席1及原号拒绝后的费用和目标快照。 |
| [85](M6_R5_TRACE.md#L656) | [StrictOpenFieldsGuard](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L109) | 现只测出闪夹带，补技能放弃带费、只选分支夹带目标和只选目标夹带分支的拒绝与原号重提。 |
| [86](M6_R5_TRACE.md#L657) | [ActiveConvertRejectedZeroLoss](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L126) | 现为未授权转化拒绝，补红牌主动意图写前失败、手牌弃堆、两类次数、随机和日志零变化。 |
| [89](M6_R5_TRACE.md#L660) | [ParentChildResumeAndDedupNoReentry](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L236) | 当前只验单次摸牌，补父队列尾项、同事实去重与禁重入两类日志及子技确认后续点。 |
| [91](M6_R5_TRACE.md#L662) | [RescueResumesDamageAfterNestedChoice](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L115) | 现为救援后确认摸牌，补非法嵌套转化隔离、合法子技放弃、根预算关闭和后续推进。 |
| [92](M6_R5_TRACE.md#L663) | [ThreeLevelsResumeInOrder](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L148) | 已验三层确认结清，补孙技能身份、挂起预算、父尾项次序、放弃对照和再次派发。 |
| [93](M6_R5_TRACE.md#L664) | [RejectMergeAndIndependent](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L258) | 只核注册策略和实例号，补合并概率5000降至3000、贡献者移除、历史计次及独立实例实际发动。 |
| [94](M6_R5_TRACE.md#L665) | [DrawNullifyAndResolve](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L173) | 仅验转化摸牌放行，补允许与禁止的无懈、底牌锁定、同根、弃堆及零底牌分支。 |
| [95](M6_R5_TRACE.md#L666) | [PassiveAndMixedRejectedBeforeCost](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L197) | 现只验未授权拒绝，补主动伴生效果及被动、可选转化隔离，核零事件、费用、抽样、计次和日志。 |
| [96](M6_R5_TRACE.md#L667) | [ZeroOneMultiBaseAndIllegalRejected](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L283) | 零底牌、装备单底牌及双底牌已验，补红桃手牌继承、颜色花色类别拒绝、底牌数与原回合切换。 |
| [99](M6_R5_TRACE.md#L670) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L256) | 共用入口的非法闪由非行动席发起，另例以闪当杀。补行动席持闪主动打出拒绝与正确失败原因。 |
| [101](M6_R5_TRACE.md#L672) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L307) | 共用入口仅验错席与入槽，另局验四席距离。补演示马实体的即时进攻修正与原非法目标。 |
| [102](M6_R5_TRACE.md#L673) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L332) | 共用入口验错席与入槽，补演示武器即时射程二及原目标数组拒绝。 |
| [103](M6_R5_TRACE.md#L674) | [ReplaceAndFollowup](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L349) | 换槽、追击、放弃和挂起卸装已验，补确认请求直接绑定新实例与世代，核同技能旧来源不可响应。 |
| [108](M6_R5_TRACE.md#L679) | [JudgmentConversionArmorAndHitDiscard](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L535) | 黑判、无视防具及自动注销已验，补判定未发动与命中未弃装的负例及原装备授予转化链。 |
| [109](M6_R5_TRACE.md#L680) | [OnceDrawAndTurnReset](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L670) | 实装、弃一摸二和跨回合计次已验，补演示谋士初始自带技能总数及同一实例标识。 |
| [110](M6_R5_TRACE.md#L681) | [ConvertAndCritical](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L743) | 化杀与暴击两支已验，补先锋自带技能总数、结算后帧深与来源计次。 |
| [115](M6_R5_TRACE.md#L682) | [AtomicSlotsBindingsAndLevel](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L76) | 孤儿、装卸和换级阈值已验，补槽位标签、互斥原槽定位及确认后锁定日志的修正来源。 |
| [116](M6_R5_TRACE.md#L683) | [DuplicatePoliciesAndIsolation](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L136) | 仅核同名主印策略，补辅印合并、独立实例卸除及另一槽计次保留。 |
| [117](M6_R5_TRACE.md#L684) | [MainSealLevelAtConfirmation](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L219) | 换级锁定、效果前降级及另一槽独立结算已验，补同一实例跨换级保持与双槽实例号不同。 |
| [118](M6_R5_TRACE.md#L685) | [MainSourceDequeueAndConfirm](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L117) | 旧确认跳过及零抽样已验，补出队重验、跨席锚点、带费不支付、零计次及日志原因。 |
| [119](M6_R5_TRACE.md#L686) | [SkillIdAndSlotIsolation](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L199) | 两槽阈值已验，补卸辅印保留自带计次、指定槽移除后同名另一槽不能接管和孤儿诊断。 |
| [120](M6_R5_TRACE.md#L687) | [StableModifierKeysAndLevelOverrides](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L266) | 已验单修正键，补同参数限幅、分级覆盖决胜和换槽后完整概率日志一致。 |
| [121](M6_R5_TRACE.md#L688) | [TargetScopePreviewAndSettlement](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L171) | 仅核两席预览值，补事件目标生效、未命中持有者诊断与实际判定日志。 |
| [122](M6_R5_TRACE.md#L689) | [AppendedSubEffectBudgetAndOrder](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L87) | 当前只验主加两次摸牌，补回血与摸牌顺序、预算恰足和少一格的已提交效果。 |
| [123](M6_R5_TRACE.md#L690) | [CostModificationAcrossConvertAndTriggers](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L66) | 单费重提已验，补转化减至零费、强制加费拒绝及可选加至两费后原号重试。 |
| [124](M6_R5_TRACE.md#L691) | [EquivalentSupportSlotSwapInvariance](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L182) | 仅核互换阈值与轨迹，补两费支付、成功失败、子效果、限次及逐次体力手牌和日志。 |
| [125](M6_R5_TRACE.md#L692) | [FourQuadrantAndTargetDeath](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L110) | 四组合与死亡、计次和分母已验，补致死时求药请求和实际放弃、三条执行日志逐项顺序，核防方辅印确实绑定。 |
| [126](M6_R5_TRACE.md#L693) | [NestedSuspendAppendedOrderAndBudget](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L298) | 当前仅延后选人，补嵌套子技确认、父帧等待、回血后追加摸牌、父子事件号及跨响应超限。 |
| [127](M6_R5_TRACE.md#L694) | [NumericDistanceTargetCountAndDiagnostics](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L111) | 转化杀、意图取消、支付失距及诊断已验，补无印超距原错误文本和目标压零的完整状态。 |
| [128](M6_R5_TRACE.md#L695) | [PrecheckAppendedEffectsAndTimings](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L35) | 当前仅验成功追加和失败不追加，补缺参、确认前换印、转化不支持追加和错误时点零损隔离。 |
| [129](M6_R5_TRACE.md#L696) | [QuotaCostConditionAndSubEffectEdges](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L211) | 当前只验正向加次加费，补额度压零、费用截零、摸牌限幅及错误时点不执行。 |
| [130](M6_R5_TRACE.md#L697) | [RealStrikeMandatoryCostIsolation](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L272) | 现只验放弃防御，补交闪、强制加费隔离日志、无费用及零计次零抽样、后续推进。 |
| [144](M6_R5_TRACE.md#L700) | [RoundRotationB81B132B76AndHumanDeath](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L150) | 现验非零先手及阵亡跳席，补四席整轮、跳席到期、B132自动交接、B81三案、B76中止和B83保牌。 |
| [145](M6_R5_TRACE.md#L701) | [SevenSeatFullChainAndDistance](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L43) | 七席距离及非法开局部分已验，补重复英雄、阵营、越界注册和转化、无来源哨兵、求药席序及单将预览。 |
| [146](M6_R5_TRACE.md#L702) | [NestedStrikeMarksTransferAndMultiTrick](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L42) | 仅验群攻，补目标转移后防具重算与换号、整笔转伤、多层无懈、借刀续点和五谷剩牌。 |
| [147](M6_R5_TRACE.md#L703) | [FourStepCancelModifyArmorAndDelayed](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L60) | 仅验放弃改判，补技能及防具取消、改判顺序、无牌、延时传递及无接收者留原席。 |
| [148](M6_R5_TRACE.md#L704) | [SixPhaseSuspendAndResume](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L80) | 当前只核挂起到出牌，补正常摸牌恢复、弃后换牌、结束选席、跳回合到期，复用同局链。 |
| [149](M6_R5_TRACE.md#L705) | [NullifyRingJudgeLockAndDelayed](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L59) | 仅验画地，补双层反无懈、取消锁、内外改判分席、雷留原席且下一张延时照常结算。 |
| [150](M6_R5_TRACE.md#L706) | [ParentResumeTransferMarksAndDuel](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L42) | 仅验单次决斗，补嵌套杀返回原号、整笔转伤、锁结果、转移拒回传和决斗续杀计数。 |
| [151](M6_R5_TRACE.md#L707) | [DeathBudgetOverlapB76B289](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L79) | 现只验绝击死亡，补决斗内死亡、预算、反击、两刀独立转移与B76、B289非终局及终局优先级。 |
| [152](M6_R5_TRACE.md#L708) | [JudgeSourcesCancelOrderAndB132](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L97) | 仅验改判放弃，补同实例重判拒绝、异席同名来源、双取消跨轮重置及雷击后B132交接与终局冻结。 |
| [153](M6_R5_TRACE.md#L709) | [FollowupChildB274B76B289AndB132](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp#L67) | 仅验追杀命中，补追击被闪、嵌套反击、首刀实伤中断、B289自减救回或死亡及受伤技归属。 |
| [154](M6_R5_TRACE.md#L710) | [NestedDyingTerminalAndAfterDamageCounter](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp#L41) | 仅验反击致终局，补嵌套濒死、B83保牌、反击命中与落空、求药前后及受伤技重签与补刀。 |
| [155](M6_R5_TRACE.md#L711) | [PindianGongxinHarvestSheshen](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L220) | 已验四种交互及五谷公开池，补各席暗牌实体、封存中请求与日志、舍身发动者不经手和原意图链。 |
| [156](M6_R5_TRACE.md#L712) | [UnifiedResponseAndSimulatedPay](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L42) | 只验马匹模拟支付，补双重声明拒绝原号、单底牌适配、支付武器失距及博浪锤不可自弃。 |
| [157](M6_R5_TRACE.md#L713) | [InteractionRetryAndOrder](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L166) | 猜错、重试和五谷次序已验，补舍身不经手、分配排除空手及逐席观察者对照。 |
| [158](M6_R5_TRACE.md#L714) | [PaymentSimulatedTally](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L40) | 当前只核武器射程，补虎符保留与移除后的连续出杀、同次支付拒绝零变化，复用161。 |
| [159](M6_R5_TRACE.md#L715) | [PindianLeakDyingOrder](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L73) | 拼点封存和揭示日志已验，补敌席普通救援拒绝与合法鸩杀同一原号、封存期手牌及终局顺序。 |
| [160](M6_R5_TRACE.md#L716) | [UnifiedResponseWindows](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L58) | 当前只验错席出闪，补诀别冒充、无防具零底牌拒绝、两次独立闪及换号重试。 |
| [161](M6_R5_TRACE.md#L717) | [AcceptanceClassification](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L81) | 虎符、狼牙、强运双闪已验，补攻心非攻击、疏财与驭人、图强蝶魂补摸去重及原生分类。 |
| [162](M6_R5_TRACE.md#L718) | [FarewellTerminalAndSheshenRecycle](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L58) | 仅验直接分配，补终局诀别、鸩杀拒绝转化药、跨回收舍身和非法分配原号重试及流失分类。 |
| [163](M6_R5_TRACE.md#L719) | [ResponseArmorConvertDuel](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L41) | 仅验防具与转化互斥，补合法防具、转化出闪、决斗错误转化拒绝及双底牌支付，复用173。 |
| [164](M6_R5_TRACE.md#L720) | [ArmorFailAndConvertColor](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L41) | 黑判失败后放弃已验，补同次禁止重判、交闪分支及红牌不能转黑的原号重试。 |
| [166](M6_R5_TRACE.md#L722) | [YuRenWolfMiaojiPayHp](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L153) | 仅验失血，补驭人弃空、强运与图强、狼牙及原生、转化、仿用各自的妙计和支付分类。 |
| [167](M6_R5_TRACE.md#L723) | [ArmorIndependentDodgeOpportunity](../Source/HeroKillTests/Private/HeroKillS28BRound4FixesTest.cpp#L40) | 已验失败后同次不可重判，补两次闪各自判定资格，首判成功与失败交闪两支。 |
| [168](M6_R5_TRACE.md#L724) | [PayHpMiaojiImitateSettlement](../Source/HeroKillTests/Private/HeroKillS28BRound4FixesTest.cpp#L61) | 当前只验转化摸牌，补一血拒付、二血支付、无记录拒绝、仿用结算与重投零增量。 |
| [169](M6_R5_TRACE.md#L725) | [ImitateRecordParamsAndNullify](../Source/HeroKillTests/Private/HeroKillS28BRound5FixesTest.cpp#L15) | 当前仅验篡改参数，补装备占位、跨回合失效、仿用支付、抵消后记录及转化不触发妙计。 |
| [170](M6_R5_TRACE.md#L726) | [UnifiedTrickSettlementAndRecord](../Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp#L15) | 已验群攻、恢复及转化后仿用，补原生摸牌被抵消后的记录归属、响应不覆盖及放行和抵消各自账目。 |
| [171](M6_R5_TRACE.md#L727) | [DelayedRecordExtendedMiaojiAndImitateTarget](../Source/HeroKillTests/Private/HeroKillS28BRound7FixesTest.cpp#L58) | 仅验延时入区，补延时覆盖主动记录、过拆决斗借刀妙计及自用仿用错目标零损。 |
| [172](M6_R5_TRACE.md#L728) | [NullifySourceGuardAndNonTrickActiveRecord](../Source/HeroKillTests/Private/HeroKillS28BRound7FixesTest.cpp#L41) | 仅验无授权抵消拒绝，补原号重试、主动记录不被响应覆盖及杀和药覆盖后不回溯仿用。 |
| [173](M6_R5_TRACE.md#L729) | [ArmorModeGuardAndNativeSourceClassification](../Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp#L15) | 已验防具与双底牌决斗响应，补各次拒绝前后使用模式、角色、弃堆和装备，核决斗错来源重试。 |
| [174](M6_R5_TRACE.md#L730) | [EmptyHandDyingAndConvert](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L67) | 批次写点和非终局清区已验，补疏财送空、睿德换牌、弃牌阶段等实际业务入口、原因、零补摸与后续机会。 |

### 已完成（23 项）

| 原号 | 候选入口 | 已核范围 |
| ---: | --- | --- |
| [39](M6_R5_TRACE.md#L619) | [NonTriggerDemoCards](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L55) | 九种非触发牌逐项执行，正式装马与排除实体的距离为1和2，核牌区及结清。 |
| [40](M6_R5_TRACE.md#L620) | [SettlesOnceOnJudgmentPhase](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L165) | 原牌序黑桃失效，同阶段再次结算不翻牌，出牌只跳一次，延时牌入弃堆。 |
| [41](M6_R5_TRACE.md#L621) | [SlotReplaceDoesNotStack](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L212) | 两组同槽替换分别核马距减一和射程二到三、旧件弃置，另验武器来源注销。 |
| [51](M6_R5_TRACE.md#L623) | [SkipBrokenSuccessorWithZeroCost](../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L201) | 三种失效分别在出队、确认与子事件返回验证。生产日志、零计次零抽数、无付费及后项继续已验，卸装限布场。 |
| [52](M6_R5_TRACE.md#L624) | [UniqueSourceAndStableOrder](../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L121) | 重复注册、实例号连续、五项正反序排序均验。按已采纳B68顺序3:0、1:0、1:1、4:0、2:0。 |
| [64](M6_R5_TRACE.md#L636) | [WhitelistBoundaryDiagnostics](../Source/HeroKillTests/Private/HeroKillS19AWhitelistDiagTest.cpp#L20) | 原名调用共用例核杀与锦囊白名单、逗号和引号、拒绝保号及三处诊断边界。 |
| [65](M6_R5_TRACE.md#L637) | [WhitelistEmbeddedZeroDiagnostics](../Source/HeroKillTests/Private/HeroKillS19AWhitelistDiagTest.cpp#L36) | 原名及共用例核嵌入U+0000、前缀截断和不同后缀，覆盖杀与锦囊诊断。 |
| [73](M6_R5_TRACE.md#L644) | [OnActivateVsOnSuccessDiff](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L60) | 同回合首问发动计次、次问成功计次，分别强制失败后仅后者再问并成功，第三次都不问，核分母。 |
| [82](M6_R5_TRACE.md#L653) | [RescuePreservesSourceAndTargetRoles](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L256) | 按B2仅问同阵营，原敌方放弃步骤调整。自救后原攻击者确认自用，核一次伤后、体力、手牌与清栈。 |
| [83](M6_R5_TRACE.md#L654) | [SourceTargetAndEffectTargetAreDistinct](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L326) | 来源自动摸牌、受伤者确认、错时点零计次和两席牌数已验，杀入弃堆。 |
| [84](M6_R5_TRACE.md#L655) | [UnsupportedAndDisabledListenersAreIsolated](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L370) | 防御期间禁用与启用态隔离均走正式杀，合格技能给受伤者摸一，隔离来源零计次并留跳过日志。 |
| [87](M6_R5_TRACE.md#L658) | [DisableRemovesAndReenableRestoresOnce](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L42) | 攻防光环、射程和上限随禁用恢复，二次出杀先拒后成，核增减伤与结束阶段。 |
| [88](M6_R5_TRACE.md#L659) | [MutualRecursionHaltsWithFullDiagnostic](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L184) | 递归超限保留局号、种子、十二层父链、来源、输入及局面，故障后拒绝推进且状态冻结。 |
| [90](M6_R5_TRACE.md#L661) | [RejectNonterminalTimingBeforeDispatch](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L41) | 末项限制、两类非法序列隔离与合法子时点均验，挂起时父技未结束，重提不重复摸牌。 |
| [97](M6_R5_TRACE.md#L668) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L213) | 共用演示入口验非法自选、延时入区、次席判定与实体六弃置，另验同名重复拒绝。 |
| [98](M6_R5_TRACE.md#L669) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L226) | 共用入口验错误目标零变化、合法暗手盲选、实体二弃置及结清。 |
| [100](M6_R5_TRACE.md#L671) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L275) | 共用入口验非法目标、摸二净增一、指定牌进入手牌、底牌归堆与无残留。 |
| [104](M6_R5_TRACE.md#L675) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L451) | 共用入口验非法目标、红色实体六判定弃置、摸七和八、底牌去向与结清。 |
| [105](M6_R5_TRACE.md#L676) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L470) | 共用入口验非法目标、受伤回满、一点回复及实体去向，另验满血拒绝。 |
| [106](M6_R5_TRACE.md#L677) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L486) | 共用入口验目标拒绝、盲选后实体二转入行动席及结清，另核原持有者失牌。 |
| [107](M6_R5_TRACE.md#L678) | [LegalIllegalSettlement](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L519) | 共用入口验自选拒绝、放弃防御扣一血、闪留手及杀弃置。 |
| [131](M6_R5_TRACE.md#L698) | [ManifestSealsConflictsAndCombos](../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp#L198) | 原清单、冲突和三套组合持久化核对保留，先锋与谋士改用新开局入口并核绑定诊断。 |
| [142](M6_R5_TRACE.md#L699) | [DualModeSingleHeroConsistency](../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L23) | 正式与演示双模式、预览和持久化、阈值4900及诊断保留，技能测试时点换为阶段开始。冷读沿用05单独核销。 |

第一批开工前的复核至此结束。首批结果见[实施记录](IMPLEMENTATION.md#第一批定向结果)。
