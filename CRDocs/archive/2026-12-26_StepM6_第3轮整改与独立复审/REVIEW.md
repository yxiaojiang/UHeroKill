# 第 3 轮独立复审记录

## Step M6 第 3 轮 · 2026-12-26 · L2 · REJECTED

分支 `codex/architecture-eval`，基线 `21ded6f`，复核本轮工作树及 [实施记录](../../IMPLEMENTATION.md)。**五项均有进展，M6-R1-01、02、03、04、06 仍 OPEN。** 其中 06 的生产压测与性能已通过，剩余切流前等价差分。05 和 M2-D04 保持第 2 轮核销。

### 先核停工复盘与统一修法

[复盘摘要](../../IMPLEMENTATION.md#L11)已写明原契约、前两轮替身写点和简化配置的失效原因、事件编号误用、目录断点与统一入口。工作树可核实已删除压测直移旁路，补 A03、N01、跳过查询和正反例。交接只有整改后的摘要，未见可追溯的修法确认记录、完整受影响入口与旁路清理清单。基线至今没有独立提交，文件时间只能辅助核对编辑顺序。**确认方案后再实施的先后顺序未能独立验证。**

按 [Rules 第九条](../../../.claude/Rules.md)、[007](../../../PlanDocs/HK-CORE-007/VALIDATION.md#L90)、[008](../../../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)、[009](../../../PlanDocs/HK-CORE-009/PROPOSAL.md#L114) 与 [010](../../../PlanDocs/HK-CORE-010/PROPOSAL.md) 审核。Windows 离线 1 真人与 1～6 AI 使用同一玩法规则。以下阻断均有具体原验收缺口。未复现正式路径 P0/P1。测试误标或统计偏差按 010 单独看待，不能据此推定玩家或 AI 对局故障。

### 独立工程复验

| 项目 | 本轮结果 |
| --- | --- |
| 静态与编译 | StaticGuard 退出 0，281 文件，ERROR 0、WARN 0、INFO 12。UE 5.4.3 Win64 Development，`UE5_ROOT=D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，BuildEditor 退出 0，Target is up to date。 |
| 无头 | [28C-12 定向](../../../AutomationReports/Run_20261226_230930_2bc8dd/index.json) 12/12、[全量](../../../AutomationReports/Run_20261226_230947_bf8332/index.json) 501/501，均退出 0，零失败、警告、未跑及进行中。与[送审报告](../../../AutomationReports/Run_20261226_230528_b5facd/index.json)名称集合相同。 |
| 差异与工作树 | `git diff --check` 和 `git diff --cached --check` 均退出 0。回写前 64 删、64 改、15 新，共 143 项，含 4 份 CRDocs。删除路径集合与基线约定一致，未见额外构建残留。 |
| 拆分 | Public/Private Kernel 76 文件均小于 800 行。按实际文本行计，HKStrikeResolve.cpp 789 行、HKKernelWritePoints.cpp 780 行、HKTurnPhaseKernel.cpp 767 行、HKBattleFlowKernel.h 731 行。交接中第二、第三个文件各少计 8 行。 |
| 注册核对 | 501 个唯一测试名均有注册和用例主体。台账 174/174 原名及 006 矩阵 159/159 行号均匹配。按原例正文比对，47 项原样保留，其余 127 项涉及改写或拆分，含原 S22 动态子例。 |

### M6-R1-01 · OPEN · 原名等价

按[台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)与 `git show 21ded6f:Source/HeroKillTests/Private/<原文件>` 反查。以下为本轮改变及仍有明确差异的原例。第 1 轮原样组和第 2 轮 117 的核销继续有效。其他待核项仍须逐条对照原输入、时点、断言与禁止副作用。

| 编号 | 复核结果 |
| --- | --- |
| 39、64、65 | **未完成。** [39](../../../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L55)仍只跑杀，原 290 行起还有闪、桃、无中、拆、牵、延时、判定及马，含实体去向及不跳出牌。[64、65](../../../Source/HeroKillTests/Private/HeroKillS19AWhitelistDiagTest.cpp#L17)只比较编码字符串，原杀和锦囊响应、预算截断、请求留存及 RootCommand、OperationInputs、InputSequence 三路诊断未在原名下执行。保留 M4 已核销的 D02 证据。 |
| 51、52 | **52 已批准变化通过。** [正反入队](../../../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L143)按 [006-04](../../../PlanDocs/HK-CORE-006/Steps/28C-04.md#L29)核准顺序 3:0、1:0、1:1、4:0、2:0。51 已补先入队再失效，但[重验回调](../../../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L242)由测试自行判断并写入预期原因。没有发出确认请求，独立 Rng 未参与调度。仍须用真实出队和确认提交对照失效、计次与技能流。 |
| 73、84、87、88、90、96 | [73](../../../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L60)已核同窗双源、失败和成功扣次及强制分母，需核实际询问来源和同回合序列。84 恢复的是两项可用摸牌监听，原启用态不可执行来源隔离未覆盖。87 [装备射程](../../../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L76)仍缺原光环攻防、次数和手牌上限。88 仅要求最后来源或根命令非空，漏血量、手牌、牌堆快照。[90](../../../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L41)末项限制保留，独立主动技弃一摸一未派发子时点。96 补手牌加装备双底牌，零底牌仍用杀替代原取牌，缺花色及类别反例。 |
| 97～110 | [S22](../../../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L272)仍手配牌表。108 手动注销后拒转，缺命中弃装自动注销、黑判收益及装备转杀被闪。109 已补跨回合整局计次。110 补黑牌拒绝、确认前零伤，但禁用对象改为暴击，未验禁用化杀；手配 SKILL_DEMO_CRITICAL 也未走[演示暴击](../../../Content/GameData/Skills/demo_skills.json#L42)的 3500bp 判定。 |
| 125、127 | [125](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L135)补主印整局计次、各来源自然分母，仍缺防方计次、成功数与追加子效果条数。[127](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L175)已恢复真实转化杀、距离正负修正、目标压零、支付失距与命中。仍缺原合法意图取消以及未消费 Damage 保持原值 1 的断言，诊断存在不能证明参数值。 |
| 155、157、159、161、170、173、174 | 155 补逐席暗手隔离，公开池仅查内核长度。157 补一血猜错濒死，缺同级自选及五谷顺序。159 [只验求药席序](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L73)，漏拼点战报、诀别及鸩杀。161 补移除虎符后拒绝，缺原强运第二闪、狼牙锁定和分类。[170](../../../Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp#L46)以第二次普通摸牌锦囊和日志长度代替妙计触发、实际无懈与仿用记录，找不到牌还可跳过。173 补原号重试，缺原防具成功重试及双底牌决斗出杀的 Convert/Response 分类。174 仍缺四种空手排除及诀别先行。 |

### M6-R1-02 · OPEN · Fuzz 与重放

[原名 Fuzz](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L499)已加载演示牌表，恢复三组种子、12/200 轮及 500 步上限。30 局全部终局，零截断、预算超限或故障，30/30 动作及三流双跑一致。合法推进 3137，过期序号、错席、挂起探针各 814，终局后 30。原名跳过计数为 0。

[综合 Fuzz](../../../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L230)已改为 CARD_LIGHTNING 与 CARD_IMPRISON。20 局全部结束，死亡 43、空手 47、判定 219、跳阶段 45、回复 36。ThunderPasses=575 是按 ReasonTag 计的事实条数，同一传递可能产生多条事实，不能直接等同传递次数。两套 Fuzz 已补真实延时分支和重放。

**剩余原断言缺口。** 基线 S19B 逐步核装备距离与槽位一致性、错席结束出牌、挂起时挑可用牌插入及完整拒绝前后状态。[新配置](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L95)采用演示牌堆加手配体力、技能及射程，无原装备一致性检查。[挂起探针](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L221)对任意首牌尝试杀或桃，空手改结束出牌，均计入 814。不能据该数字认定合法牌插入被拒。补按真实可用牌选取、实际插牌单列计数、错席主动操作及装备与状态快照。综合轨迹还应保留全部弃牌、选项和目标身份，按事件或批号核雷传递的原实体和新座位。

### M6-R1-03 · OPEN · 28C-12、159 行及 164 项目录

[定向报告](../../../AutomationReports/Run_20261226_230930_2bc8dd/index.json)的 12 个完整测试名按 [006 矩阵](../../../PlanDocs/HK-CORE-006/Steps/28C-12.md#L40)逐行反查。下列判定限本步内核能力及批准夹具。

| 行号 | 第 3 轮复核 |
| --- | --- |
| 12.01 | [注册与实杀](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L137)补 FactId 唯一、A02/A03/H08 与一次摸牌。缺各入口同事实重入及全部派发项正反验证。 |
| 12.02～05 | [首弃](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L169)与[两种回血](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L245)通过。03 已保存 Seq2，双盲、B/C 牌顶实体、拒绝旧令牌及原号重试通过。02、04、05 保留原验收。 |
| 12.06 | [等待与恢复](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L333)补请求号、牌数、体力及帧种类。帧种类数组没有父游标，仍需核父目标和弃置进度在各等待点冻结。 |
| 12.07 | [争抢与重洗](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L133)已核 A 回席 1、席 2 未追回、无残留请求及守恒。第 144 行把 M02 整批提交当重洗事实，实际重洗是 [D07](../../../PlanDocs/HK-CORE-006/CATALOG.md#L57)。最终只查实体存在，补具体归属及实得对账。 |
| 12.08 | [三区混选](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L150)通过，含挂起期间夹具移走余牌后的无牌停止。 |
| 12.09 | [新增出杀链](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L278)已验放弃闪、自救、反击中禁用第三席及收尾。注释写防御弃闪，实际放弃出闪，未验证防御空手、判定、转伤和外层返回的完整链。按可达性拆局，另验非终局反死。 |
| 12.10 | [死亡、终局、复活](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L330)保留三区清理、真人终局及死转活一次。 |
| 12.11 | [十层及重放](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L386)窗口并发峰值及日志比较通过。仅反序注册，无实际换槽，旁观者只在终态检查暗牌，缺逐步视图和因果链对照。 |
| 12.12 | [总验](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L452)仍检查目录状态、TRACE 行键和 174 条目数量。缺原 30 行逐子案、05-A～F 差分、两条基准轨迹及后续复验归属。 |

[目录](../../../PlanDocs/HK-CORE-006/CATALOG.md)和代码 164 个编号集合相同。[A03](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L210)与[N01](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L115)已增加游标发布，均先遍历目标再进入逐项结算。A03 只见初始指定，后续接管和转移未见同项新接管对照。N01 未见实际监听正反例。需核多目标挂起、保护、失效重验、逐项无懈及恢复防重。其余目录仍缺逐项真实写点与测试映射，不能以默认状态核销。

### M6-R1-04 · OPEN · 统一状态

[七席贯通](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L298)通过挂起拒绝前后请求序号、事件号和预算零增量。[跳过观察](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L330)核席 5 正常结束 T08、席 6 整轮跳过 T10、席 0 出牌跳过 T07 与标记消费。此前误用 T08 已修正。

**剩余范围**为 008 要求的 M1～M3 业务断言统一入口。例 [M3](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L351)仍在独立回合核验证替摸、弃牌后挂起及 T08 选席，统一链只测直接排程。需逐项列明同一 FHKBattleFlowKernel 对应场景，补实际延时判定生效与未生效时的跳出牌观察，保留独立结构测试。

### M6-R1-06 · OPEN · 数值与生产写点通过，切流差分待补

[守恒压测](../../../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L405)走 TryAdvancePhase、TryEndPlay、TryDiscardForTurn，生产摸牌和弃牌写点已确认。10 局 MoveSeq 增量 100000，M11 33350、M08 33350、M02 33350，每局 20 张，定期与最终守恒通过。M06 与 M11+M08 在此单张夹具中相等。M02 是批次，抽取与回收另有事实，三项数量不能直接相加当移牌总数。

概率 100000 次，35% 自然判定命中 35153，落在 5σ 区间 34246～35754。双席开局、出杀、弃闪 N=200，均值 0.0628ms、P95 0.0794ms、峰值预算 2/256，低于 5ms。三项 UObject 增量均为 0。**本轮压测通过。** 现有切流前报告早于本轮的 A03、N01 及测试改写。尚缺同一候选与批准基线的等价差分，待 01、03 闭环后一并复核，保留旧核可比数据及拆后全量报告。

### 交接

同因连续打回，维持停工复盘。执行者先按原契约补受影响入口、前次修法失效原因、验证反例和旁路清理安排，留存方案确认及实施边界。复用已验场景补原名与统一状态，逐项对照 006 写点及原 30 行，确认等价后复验拆旧候选，交独立 L2。暂缓提交和 29A。M5-R1-03、M5-R8-10 及 M2-D05 按[延期清单](../../DEFERRED.md)保留。未验正式 UI、AI 整局、完整内容和 Shipping。
