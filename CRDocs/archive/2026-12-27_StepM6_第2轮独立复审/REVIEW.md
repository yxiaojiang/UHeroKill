# 第 2 轮独立复审记录

## Step M6 第 2 轮 · 2026-12-26 · L2 · REJECTED

复审 `codex/architecture-eval` 基线 `21ded6f` 与[第 2 轮交接](../../IMPLEMENTATION.md)。**M6-R1-05 已核销。M6-R1-01、02、03、04、06 仍 OPEN。** 依据 [007](../../../PlanDocs/HK-CORE-007/VALIDATION.md#L90)、[008](../../../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)、[009](../../../PlanDocs/HK-CORE-009/PROPOSAL.md#L114)、[010](../../../PlanDocs/HK-CORE-010/PROPOSAL.md)及[规则第九条](../../../.claude/Rules.md)。以 Windows 离线 1 真人与 1～6 AI 共用规则复核。未确认正常操作可达的 P0/P1。阻断依据为原断言和本步工程准入缺口。测试口径偏差按实际影响记录，既有两项 P2 保留。

### 独立复验

| 检查 | 结果 |
| --- | --- |
| 静态与编译 | StaticGuard 退出 0，281 文件，ERROR 0、WARN 0、INFO 12。UE 5.4.3 Win64 Development，`UE5_ROOT=D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，BuildEditor 退出 0，Target is up to date。 |
| 无头 | [定向 28C-12](../../../AutomationReports/Run_20261226_214645_efc762/index.json) 12/12、[全量](../../../AutomationReports/Run_20261226_223736_90a501/index.json) 501/501，退出 0，零失败、警告、漏跑及进行中。与[交接报告](../../../AutomationReports/Run_20261226_212321_4fbd21/index.json)名称集合一致。 |
| Git 与拆分 | 两类 diff 检查均退出 0。回写前 64 删、61 改、15 新，合计 140。核对旧战斗删除集、保留底座及新增文件，Kernel 76 文件，最长 HKKernelWritePoints.cpp 780 行，全部小于 800。 |
| 报告映射 | 174 个原名均成功，006 的 159 个矩阵编号一一匹配注册和报告。另有 1 个名称中段含 S28C11 的 M5 专项。首轮按文件与正文比对的 47 个原样用例本轮仍相同。 |

### M6-R1-05 · RESOLVED · M2-D04 持久化核销

[冷读复验](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L58)写入 MSEAL_B 主槽 0 一级和 SSEAL_OFFICIAL_ACT 辅槽 0 十级，拒绝重自带主印。隔离库重新打开后核对双方印实例号、槽位及等级，英雄五星十级取自名册。Data 与 AI 预检、TryStart、主印与自带来源、预览和实际 4900bp、修正日志及技能和阶段各摸 1 均通过。结合 [S27](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L85) 与 M5 已验运行期，核销 D04 存档往返。

[同局终局](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L152)经 TryBeginDamage、救援放弃至 AllyWin，按实际局号、胜负、轮次及存活状态结算，重复提交和再次开库后同号幂等识别通过。范围限双席隔离夹具，技能时点改为 OnPhaseStart，强制命中验证阈值与收益。终局用内核伤害入口，奖励为夹具值。第三次开库验证重复识别，未逐字段读取战绩表。该项核销范围限[延期条件](../../DEFERRED.md)中的配装、开局和结算一致性。

### M6-R1-01 · OPEN · 原名及有效断言

按[台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)与 `git show 21ded6f:Source/HeroKillTests/Private/<同名文件>` 反查。首轮原样组保留，改写组以下列复核更新首轮结论。已验局部结果保留，未列出的改写项沿用首轮待核销状态。当前仍缺逐断言对照。以下场景均可在内核合法操作或批准夹具上验证。

| 编号 | 第 2 轮复核 |
| --- | --- |
| 51、52 | [S19](../../../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L142)补五项正反入队和 HandlerIndex。**已批准变化**为 B68 席序，[006-04](../../../PlanDocs/HK-CORE-006/Steps/28C-04.md#L29)要求阶段 0 实例 3 先行，顺序 3,1,1,4,2。实测预期写为 1,1,2,4,3，实例 2 还改为席 0，原布局未执行。51 仍在建候选前排除失效来源，缺已入队后拆装、确认中禁用及各自跳过原因。 |
| 39、64、65、73 | 39 原九种非触发牌仅剩出杀。64/65 仍只比较编码，缺真实杀与锦囊的白名单、三路超限诊断及拒绝后请求保持。73 [两策略](../../../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L60)已比较失败后再问，原同窗两来源、成功后回合与整局计次、第三次跳过及强制分母隔离未复验。 |
| 84、87、88、90、96 | 84 补禁用后合格监听摸牌，缺启用态隔离与日志。87 [禁用复开](../../../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L42)以受伤摸牌代替原攻防光环、射程、次数、手牌上限与第二杀。88 补故障后拒绝，仍缺原完整诊断快照。90 [末项检查](../../../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L41)保留，实际发动用独立 FHKActiveSkillSpec 弃一摸一，未派发 EFF_TRIGGER_TIMING 子时点。96 零底牌改成杀，原为虚拟取牌，仍缺花色、颜色、类别、单底牌继承及双底牌含装备对照。 |
| 97～110 | [S22](../../../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L272)仍以手配配置代替演示清单。108 手动注销来源后拒转，缺命中弃装自动注销、黑判收益及装备转杀被闪。109 已补费用、牌顶及次回合再发动，缺整局计次保留。110 用 H02 强制增伤，原[演武暴击](../../../Content/GameData/Skills/demo_skills.json#L42)为 3500bp 可选、先确认后扣血，缺黑牌拒绝、禁用恢复及确认分支。 |
| 117、125、127 | **117 等价**，[双槽](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L219)确认前升二级，选目标挂起时降级仍锁 6000、摸 2，另一槽 3000、摸 1。125 [四组合及死亡](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L110)恢复防方辅印、抽数和自带计次，缺逐来源日志、主印整局计次和各分母，记录条数不能证明分母。127 [普通杀预览](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L129)手设 MaxStrikeTargets=2，未走转化杀、辅印加减距离、目标压零及未消费参数。复用[已验 M5 专项](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp#L750)至原名。 |
| 155、157、159 | [155](../../../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L125)已跑四交互，五谷仅取内核池长度，缺逐席公开视图与暗牌隔离。157 [猜错与舍身重试](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L94)通过，缺一血濒死、同级自选顺序及五谷逐席。159 只验同阵营 1→2 求药，缺暗拼点封存日志、共同揭示、诀别和鸩杀。B81 以归属席起逆时针为准，按实际席序核对，避免把测试文字方向当规则。 |
| 161、170、173、174 | 161 补虎符连杀，缺支付移除虎符后拒绝、强运第二闪、攻心与攻击杀分类、狼牙锁定及排除项。170 [休养生息](../../../Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp#L15)仅验非空日志和弃牌，缺妙计、无懈与仿用独立事件、主动记录不覆盖。173 [双底牌出闪](../../../Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp#L15)补去向，缺防具原号重试、原生来源冲突、Respond/Response 分类和拒绝前后快照。174 已跑转化空手至濒死，缺疏财、死亡清区、换牌、弃牌阶段排除及诀别先行。 |

### M6-R1-02 · OPEN · Fuzz 与确定性重放

[原名新核](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L330)已恢复前 20 局必须结束，后 10 局单列截断。独立报告为 20/20 终局、后组 0 截断，30 双跑一致，合法推进 1249、过期序号 684、错席 684、挂起插队 684、终局后 30。死亡 37、跳过 45、多目标 21、空手 7、判定 71、回复 20。三流和手牌实体已比对。

原用例使用演示快照、三组批准种子和 12/200 轮上限，现为自建牌表、另组种子及 25/40 轮。挂起探针只调用 [TryEndPlay](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L159)，原例要求实际插牌。轨迹漏弃牌实体、阶段推进、响应选择及目标身份。跳过数混计 T08 正常回合结束，嵌套数按确认窗累加。恢复原分组及探针，补合法截断分类和全量动作轨迹。

[综合 Fuzz](../../../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L230)报告 20/20 结束、死亡 45、空手 40、回复 24、**Judgments=0**。驱动使用 CARD_DELAY_THUNDER 和 CARD_DELAY_SKIP，未配对应覆盖项，[延时定义解析](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L8)不识别这两个 ID，放置失败被忽略。原名 Fuzz 另有判定，未覆盖雷传递。用已支持牌定义走真实放置、翻牌及 PassThunder，核实体、目标、推进与重放。未发现正式牌表会产生该错配，限测试覆盖缺口。

### M6-R1-03 · OPEN · 28C-12、159 行及 164 目录

按[验收矩阵](../../../PlanDocs/HK-CORE-006/Steps/28C-12.md)及本轮定向报告逐行复核。以下编号与 `HeroKill.S28C12.` 后缀对应，首轮原有有效结果保留。

| 行 | 第 2 轮结果 |
| --- | --- |
| 12.01 | [注册正反样本](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L86)通过。仍缺逐项写点、实际派发和防重复证据。 |
| 12.02 | [首弃无补](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L142)等价，等待后结清、无第二问、零伤。 |
| 12.03 | [旧令牌拒绝](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L181)通过，**第 195 行请求号与自身比较**，不能验证原号保持。补提交前保存序号、B/C 牌顶实体及第二问两枚盲令牌的可见性。 |
| 12.04 | [承接](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L205)通过，原 A 入席 2、离弃堆，第二问前回复一次。 |
| 12.05 | [两局](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L238)通过，M11 三项和 M12 两项，分别回复三次及两次。 |
| 12.06 | [挂起](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L292)补错序号拒绝及移牌序号不变。父游标、等待层和恢复前后状态待核。 |
| 12.07 | [争抢与重洗](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L85)补空堆重洗，原 A 回席 1，席 2 未追回。补重洗局最后无请求及最终归属。 |
| 12.08 | [三区及移走余牌](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L150)通过一暗二明、有牌必选、无牌停止。余牌移走为挂起期间夹具注入，证据限恢复重验。 |
| 12.09 | [救援、反击及第三席](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L224)仍从直接伤害开始，未覆盖防御空手、判定、转伤、攻击返回及第三席资格变化。 |
| 12.10 | [死亡与复活](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L278)补三区清空及亡者失活，真人败局冻结和 L12 去重通过。保留非终局反死轨迹复验。 |
| 12.11 | [重放](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L335)补逐行日志，D05 数量至少 10 不能证明十层父子深度。仍缺换槽、因果链和旁观者逐步视图。 |
| 12.12 | [总验](../../../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L394)仍检查目录标志、TRACE 行键与台账条数。未交原 30 行子案差分及后续复验清单。 |

[164 项目录](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L33)编号、分类及单位通过。N01、A03 等前置项仍未见对应发布或等价写点。注册能成功只证明资格，必须从正常入口反查候选与恢复。保留 01～11 已验成果，补两条基准轨迹、全目录证据、05-A～F 差分及[原 30 行](../../../PlanDocs/HK-CORE-006/TRACE.md)逐项结果。

### M6-R1-04 · OPEN · 统一状态

[同局贯通](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L298)补挂起拒绝结束出牌、预算上限 256、席 5 后跳席 6 至席 0。第 329 行将 T08 当整回合跳过，[目录](../../../PlanDocs/HK-CORE-006/CATALOG.md#L37)及[生产轮转](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L380)明确 T08 是正常回合结束前，跳过为 T10。已有 [07.10](../../../Source/HeroKillTests/Private/HeroKillS28C07TurnAndDrawTest.cpp#L401)验证 T10。统一链需核跳过席和次数、根事件与预算前后差值，补原 ShouldSkipPlayThisTurn 等价观察及 M1～M3 业务断言映射。独立结构测试继续保留。

### M6-R1-06 · OPEN · 数值通过，写点与切流差分待补

独立 100,000 次实体移动，MoveSeq 增量 100,000、总牌 20，守恒通过。35% 自然判定 100,000 次，命中 35,153，落在 5σ 区间 34,246～35,754。双席开局、杀、弃闪 N=200，均值 0.0516ms、P95 0.0803ms、预算 2/256。三项 UObject 增量均为 0。交接已校正历史性能数据，绝对耗时门禁通过。

[守恒驱动](../../../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L360)调用 [TestOnly_MoveCardDirect](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp#L85)，直接 Zones.MoveCards 后同步装备监听，绕过 [CommitCardMove](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L39)。本轮可确认牌区底座压力结果。补生产写点及事件链对账，明确切流前版本与原例差分，按等价后拆旧顺序复验。

### 连续两轮同因打回 · 停工复盘

按 [Rules 第九条](../../../.claude/Rules.md)暂停继续叠加特判。原契约要求按真实场景逐断言继承、统一写点、事件树结清及同种子重放。上轮以名称、注册和摘要判定完成，本轮补了局部断言，仍有输入、时点和写点替换。影响范围覆盖来源调度、攻防和锦囊响应、恢复、牌区与回合、Fuzz 及目录。执行者先提交根因复盘与统一修法，明确原契约、断点、上轮失效原因、同类入口、反例及旁路清理。确认方案后再实施。

复验以隔离基线和候选逐例对照，复用 M1～M5 已验场景与断言，分别检查合法提交、拒绝重试、锁定后恢复及费用、次数、三流、牌区守恒。完成原名和 006 逐项证据后重跑切流差分、定向、全量及五项门禁。停在 M6，未做桌面 UI、AI 整局、正式内容终验及 Shipping。M5-R1-03、M5-R8-10 与 M2-D05 按原条件保留。

[第 1 轮归档](../../archive/2026-12-26_StepM6_第1轮切流与独立审核/INDEX.md)
