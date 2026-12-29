# 独立审核记录（REVIEW）

## Step M6 第 1 轮 · 2026-12-26 · L2 · REJECTED

分支 `codex/architecture-eval`，基线 `21ded6f`，审核本次工作树含未跟踪文件。**拆旧后构建和全量回归通过，切流准入未通过。** 原名迁移丢失有效断言，28C-12 存在未执行分支，目录写点及统一状态缺少闭环证据。已拆除旧实现，当前候选停在 M6。

依据 [007 迁移与退出条件](../../../PlanDocs/HK-CORE-007/VALIDATION.md#L90)、[008 统一状态](../../../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)、[009 反查规则](../../../PlanDocs/HK-CORE-009/PROPOSAL.md#L114)、[010 单机口径](../../../PlanDocs/HK-CORE-010/PROPOSAL.md)、[项目规则](../../../.claude/Rules.md)及[正式计划](../../../.claude/Plan.md#L124)。按 Windows 离线 1 真人与 1～6 AI 共用规则审核。玩家与 AI 可在合法出杀、放弃响应、选牌、救援及配装后开局中遇到下列场景。现有证据能证明验收缺项，尚未复现正常对局的 P0/P1。下列 OPEN 均为独立工程门禁，未把测试偏差判成玩法故障。既有 P2 和 Shipping 边界见[延期清单](../../DEFERRED.md)。

### 拆旧后实测

| 工程检查 | 独立结果 |
| --- | --- |
| 静态红线 | `StaticGuard.bat` 退出 0，281 文件，ERROR 0、WARN 0、INFO 12，全工程最长 944 行。 |
| 编译 | `BuildEditor.bat` 退出 0。默认注册表定位失败，指定 `UE5_ROOT=D:\Ga\UEEngine\UnrealEngine-5.4.3-release` 后 UE 5.4.3 Win64 Development 增量构建返回 Target is up to date。 |
| 无头回归 | `RunHeadlessTests.bat` 退出 0，[独立全量](../../../AutomationReports/Run_20261226_210014_9bb13e/index.json) 501 个唯一名称全 Success，零警告、失败、未跑及进行中。另以 `--filter StartsWith:HeroKill.S28C12.` 复跑 [12/12](../../../AutomationReports/Run_20261226_210320_d21251/index.json)，退出 0。 |
| 差异 | `git diff --check` 和 `git diff --cached --check` 均退出 0，Git 有换行转换提示。 |
| 工作树 | 回写前 `git status --short --untracked-files=all` 为 64 删、60 改、15 新，共 **139** 项。新文件为 10 个 Kernel 编译单元或头文件和 5 个测试文件。未见额外构建残留。交接的 138 项需校正。 |

对照基线逐路径核对删除集，Battle 4、Events 12、Effects 21、Skills 21、Turns 1、Decks 2、Seals 3，共 20,853 行。保留技能定义、能力查询、阶段枚举及纯值配装。旧 Battle、事件栈及旧执行器的源码引用只见于注释。新入口为 [FHKBattleFlowKernel](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h)。按文件逐行计数，基线 11 个达到 800 行，现 Public/Private Kernel 共 76 个，最长 **HKKernelWritePoints.cpp 780 行**，HKStrikeResolve.cpp 777 行，全部严格小于 800。核对了启动、授权、窗口步进、伤害、判定、来源查询及测试支持等职责拆分。拆分与删除范围通过。

### M6-R1-01 · OPEN · 原名迁移等价门禁

按[台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)逐名比对基线、[切流前](../../../AutomationReports/Run_20261226_205137_106d36/index.json)、[拆旧后](../../../AutomationReports/Run_20261226_205602_e621c2/index.json)及独立报告。三个 501 项集合相同，174/174 原名成功，拆分后 483 项均在。按 RunTest 正文比对，46 个底座用例及 132 正文相同，另 127 项改写或拆分，含 S22 的 10 个动态子例改成独立注册。以下编号按台账，正文相同项按原样保留核对，改写项按证据判定。

| 编号 | 判定与反查 |
| --- | --- |
| 1–22、24、43–50、71、111–114、132–141、143 | 原样保留。132 为静态槽诊断，71 保留四项 Host 断言。 |
| 52 | **已批准变化**为 B68 席序。**未完成**原布局迁移。[006-04](../../../PlanDocs/HK-CORE-006/Steps/28C-04.md#L29) 要求五项实例序列 3,1,1,4,2 和效果序号 0,0,1,0,0 正反入队。[新例](../../../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L169) 只核三个实例，无效果索引。51 仍验失效零耗次和零抽样，出队重验与跳过原因待补。 |
| 69 | **未完成**，见 R1-02。 |
| 84、87、88、90、96 | **未完成**。84 原出杀后禁用监听仍让合格来源摸牌、收尾，现仅[开局拒绝](../../../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L157)。87 [禁用令牌](../../../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L42)缺攻防和手牌上限变化，88 缺故障快照及后续拒绝，96 缺零/单底牌和装备底牌去向。90 [末项限制](../../../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L41)保留，原实际派发、非法零计次、合法子技只执行一次及清栈未复验。 |
| 97–110 | **未完成**。原 S22 以演示快照驱动，现多为手配牌组。109 [谋士](../../../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L290)只验首发与同回合拒绝，漏费用实体、摸牌顶、回合重置与整局保留。108 仅判红免伤，漏防具注销和装备转化，110 漏暴击。须逐卡恢复原合法、非法与结算分支。 |
| 117、125、127 | **未完成**。117 [确认前升级](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L219)漏同局双主槽、效果前挂起换级和另一槽独立结算。125 [五例](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L110)有四组合及死亡，但防方用自带减伤，未装原辅印追加子效果，缺来源日志、计次和分母。127 [摸三张](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L111)替换转化杀超距拒绝、距离与目标数修正和未消费诊断。M5 专项证据保留，原名仍须继承有效断言。 |
| 142 | **部分等价**。正式 4900、修正日志、净增 2、演示槽及诊断有实测，冷读边界见 R1-05。 |
| 155、157、159、161、173、174 | **未完成**。155 [仅暗拼点](../../../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L91)，缺攻心、五谷及舍身视图。157 [仅攻心重试](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L89)，漏舍身错误分配后原请求重试、五谷逐席次序及猜错独立伤害。159 只核请求种类，漏拼点和实际求药席序。161 [仅未授权转闪](../../../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L81)，漏虎符连续杀及分类。173 [仅防具夹带与原生闪](../../../Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp#L15)，漏双底牌响应角色和去向。174 仅空手补牌。 |
| 23、25–42、53–68、70、72–83、85–86、89、91–95、115–116、118–124、126、128–131、144–154、156、158、160、162–172 | **未完成逐断言核销**。已核对注册及用例主体，原名均通过，缺完整原例到新入口、时点及正反断言映射。例 73 只见失败确认，需核 OnActivate/OnSuccess 差异。64/65 仅编码比较，需对照已验真实三路诊断。170 [仅恢复事实](../../../Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp)缺统一锦囊记录。此组未逐一认定存在玩法错误。 |

整改以 `git show 21ded6f:Source/HeroKillTests/Private/<文件>` 反查，复用已验新内核场景及断言。按编号列原输入、真实时点、新入口、正反结果、禁止副作用与报告。批准变化仅替换冲突预期，保留其他原断言。尤其要验证玩家和 AI 的合法取消、重试、响应及恢复后牌区、费用和次数。

### M6-R1-02 · OPEN · S19B.Fuzz 与多机制重放

[旧入口报告](../../../AutomationReports/Run_20261226_195516_155541/index.json)记录 30 局正常结束、零截断、零预算故障、零死锁，重放 30/30，合法推进、过期序号、错席、挂起插牌、终局后操作分别 5337、108、2055、80、30 次。旧例在基线同文件 831 行起，前 20 局必须结束，后 10 局允许单列截断。

[新 Fuzz](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L98)已直接驱动新核，30 种子双跑、逐步守恒及错局号拒绝通过。90 步耗尽仍 InProgress 可返回成功，只排除 Faulted。快照仅摘要，缺原动作序列、随机流、请求及实体身份，错局号无法覆盖四类原负例。另[综合 Fuzz](../../../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L107) 400 步到顶同样可通过，摘要只比洗牌和技能两流、事实数及血量。雷牌可放置，未断言雷传递、死亡、跳阶段、多目标与空手的实际命中。恢复原演示配置、分组、探针和分类计数，补真实链命中、请求可答、有界推进、三流及规范轨迹双跑。合法截断按原分组单列。

### M6-R1-03 · OPEN · 28C-12 与 006 全目录

按 [006 矩阵](../../../PlanDocs/HK-CORE-006/Steps/28C-12.md)逐号匹配测试注册及报告，01～12 各 10、12、13、14、28、11、11、12、12、12、12、12 项，共 **159** 个 `HeroKill.S28C*`。另有 `HeroKill.M5.R8.S28C11RealBattleCombatParity`，按子串才是 160。前 147 行保留已验阶段证据，M6 终验仍须核对统一入口。下表按定向报告的 `HeroKill.S28C12.` 后缀逐行复核。

| 行 | 测试与证据 | 结论 |
| --- | --- | --- |
| 12.01 | [FullCatalogPositiveNegativeAndZeroCandidate](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L86) | 未完成。查记拒订、无监听出杀通过，缺各派发项正例与逐入口对照。 |
| 12.02 | [SingleHandFirstDiscardNoRefillZeroDamage](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L133) | 等价。首弃等待、放弃后无第二问，零伤、空手及守恒。 |
| 12.03 | [FirstDiscardRefillsTwoSecondAskTwoNewTokens](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L159) | 主链通过。换号、两枚令牌均异于首枚、余一零伤。补 B/C 实体与明盲映射、旧令牌拒绝。 |
| 12.04 | [LuckyInheritThenSingleRecoverBeforeSecondAsk](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L189) | 主链通过。第二问前席 2 回复 1，H15 一次。补承接 A 的实体归属及父子轨迹。 |
| 12.05 | [AllAcquireRecoverPerCardThreeVsPerBatchTwo](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L219) | 分局通过。M11 三次、M12 两次，补逐牌、逐批实际获得对账。 |
| 12.06 | [MultiSuspendInheritHealAndSecondDiscardNoThirdAsk](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L250) | 未完成。三段等待、第二问换号及无第三问通过，缺父游标冻结、错误提交及恢复前后快照。 |
| 12.07 | [TwoClaimantsAndReshuffleNoDuplicate](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L85) | 未完成。仅两席争抢与手牌差值，未让 A 重洗离堆后再承接。 |
| 12.08 | [ThreeZoneMixedSelectAndEmptyStop](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L116) | 未完成。只有手牌和装备，缺判定区、原余牌被移走、重验无牌停止及选项明盲。 |
| 12.09 | [MultiLayerDamageRescueCounterAndBystander](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L154) | 局部通过。直接伤害、自救、反击和第三席先后顺序已验，缺防御空手、判定、转伤至攻击返回及第三席资格变化对照。 |
| 12.10 | [DeathTerminalAndReviveFixtureOnce](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L210) | 局部通过。非终局清手、L11 一次、死转活 L12 去重及真人败局冻结通过，补三区清理、来源注销及反死轨迹。 |
| 12.11 | [DeepChainBudgetFaultSwapAndObserverReplay](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L253) | 未完成。循环耗尽有诊断，正常局只比手牌数和日志长度，未验十层深度、等价换槽、完整因果及旁观重放。 |
| 12.12 | [Legacy30RowsRegisterAndCatalogClosure](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L308) | 未完成。检查 TRACE 的 30 个行键、174 条文本及目录状态，未执行原 30 行全部子案或验证逐号断言。 |

[目录](../../../PlanDocs/HK-CORE-006/CATALOG.md)与[代码](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp)的 164 个编号集合相同。01.01 核类别和单位，H16/L12 为夹具。其余项由 MakeEntry 默认赋值 ImplementedInKernel。去注释后在目录文件之外检索 Kernel，73 个编号无直接枚举引用，含查询、记录及夹具，不能据此推断 73 个故障。须逐项给出真实写点或等价查询、派发或禁止订阅的证据。例如 N01 标为锦囊目标审查，A03 标为被指定或接管，未找到所列函数或对应时刻发布。已确认 [M08 承接](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L203)重查弃堆后走 CommitCardMove，[L11](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L540)在非终局清区后发布。承接、获牌回复和死转活按 006 夹具边界处理。

补两条基准轨迹、逐入口防重复、全目录正反样本、05-A～F 差分及 [TRACE](../../../PlanDocs/HK-CORE-006/TRACE.md) 逐子案证据。正式对象复验按 005 后续步骤归属，05.26 Shipping 保留 D05。

### M6-R1-04 · OPEN · 统一状态

[七席贯通](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L145)实测席 5 先手、跳判定、双弃、空手补牌、席 2 承接及恢复。仍有 [M3 迁移业务](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L66)在 FHKTurnPhaseKernel 单独执行。按 008 逐项映射 M1～M3 的业务断言至统一状态，保留独立结构测试。补原回合跳过查询、跨阶段取消、共享预算及恢复对照，明确各入口读写同一局状态。

### M6-R1-05 · OPEN · M2-D04 跨层复验

[独立回归](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L44)确认隔离 SQLite 写入、关闭重开、回读正式五星 10 级辅印，Data 和 AI 预检、TryStart、强制成功后 4900bp、MOD_OFF_ACT_PROB、技能与阶段合计净增 2。重复 BattleId 幂等通过。另有 [S27 双模式](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L85)及 M5 运行期证据。

冷读只核辅印 ID、等级，未比对实例号、槽位及有效主印来源。重自带主印只测拒绝。开局使用手填英雄星级和等级，夹具覆盖监听时点为 OnPhaseStart。战绩请求手填胜利、三轮、存活及奖励，独立于尚在出牌阶段的 K。保留 M5 运行期核销，D04 持久化继续 DEFERRED。补合法主辅印组合冷读、实例及来源、预览与开局、阈值和效果对照，用同局实际结果验证结算与回读。强制成功仅定位命中分支。

### M6-R1-06 · OPEN · 压测与切流前证据

[守恒](../../../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L329)在新核开局后直接调用牌区管理器，10 万轮摸弃、每 4096 轮及最终守恒通过。计数按循环递增，空摸也计入，需补实际移牌次数及统一写点对账。[概率](../../../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L366)对 35% 自然判定 100,000 次，分母与 5σ 整数区间 34246～35754 通过。报告未输出命中数。两段和基准的 UObject 数组增量均为 0，Core 静态检查通过。

[性能场景](../../../Source/HeroKillTests/Private/HeroKillM6PreCutoverBenchTest.cpp#L61)为 200 次双席开局、出杀、弃闪。独立 Avg 0.0548ms、P95 0.0912ms，预算 2/256，低于 5ms。交接所引 [201017](../../../AutomationReports/Run_20261226_201017_9a225b/index.json)实际新核 0.0560/0.0607ms、旧核 0.0239/0.0262ms，2.34x。[205137](../../../AutomationReports/Run_20261226_205137_106d36/index.json)为 0.0553/0.0574ms 对 0.0233/0.0243ms，2.37x。拆后 [205602](../../../AutomationReports/Run_20261226_205602_e621c2/index.json)为 0.0489/0.0519ms。按批准的相对或绝对条件，绝对耗时通过。请校正交接数据，补切流前可比场景和版本、等价差分及实际计数。当前源码仅保留新核测量，旧核数据取自历史报告。

### 交接

执行者按 M6-R1-01～06 补齐原例、统一入口与逐行证据，复用基线做隔离差分，先验等价再复核拆旧候选。重跑定向、五项工程门禁和全量，更新 IMPLEMENTATION 与 STATUS 交独立 L2。保留 M5-R1-03、M5-R8-10 两项 P2 及 M2-D05。未做真人 UI、AI 整局、完整正式内容或 Shipping 实编。通过并提交前停在 M6。

[上轮 M5 归档](../2026-12-26_StepM5_第7至9轮整改与单机口径独立复审通过审核/INDEX.md) · [历史索引](../INDEX.md)
