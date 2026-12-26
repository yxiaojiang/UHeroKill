# HK-CORE-009｜Step M5 复盘与 M6 准入｜第 1 轮独立审核

2026-12-26 · Review Tier: L2 · 审核方 Astra · **CHANGES_REQUESTED** · [本轮提案](PROPOSAL.md)

## 本轮核对了什么

用户要求独立判断计划偏差、遗留、反复整改原因、下游影响及预防效果。本轮仅评方案，不裁定 [M5 R7 代码审查](../../../CRDocs/STATUS.md)。下文 R1～R7 指代码轮次。

- 在 Windows PowerShell、`codex/architecture-eval`、HEAD `4eb48ad` 检查工作树。原有改动仅 PlanDocs 的 PROPOSAL、STATUS。执行 `git diff --shortstat 46d58fb 4eb48ad -- Source` 得 60 文件、+11631/−676。用 `rg -n` 和逐行读取核对 Core 新旧入口、Tests 的 S24～27、S28B、S28C10、M5 各轮及副本探针。下文源码简称相对 [Kernel](../../../Source/HeroKillCore/Private/Kernel/) 和 [Tests](../../../Source/HeroKillTests/Private/)。
- 依据 [正式计划](../../../.claude/Plan.md#L120)、[007 终审调整](../../HK-CORE-007/REVIEW.md#L64)、[007 采纳](../../HK-CORE-007/STATUS.md#L21)、[008 决定](../../DECISIONS.md#L247)、[006 目录](../../HK-CORE-006/CATALOG.md#L236) 和 [迁移台账](../../HK-CORE-007/TEST_MIGRATION_REGISTER.md)。回查 [归档索引](../../../CRDocs/archive/INDEX.md) 下 StepM5 第 1～4 轮 REVIEW、[第 5～6 轮](../../../CRDocs/REVIEW.md)、[R7 差异表](../../../CRDocs/IMPLEMENTATION.md#L35) 与 [延期条件](../../../CRDocs/DEFERRED.md)。
- 独立用 PowerShell 解析本机已有 UE 5.4.3 [主报告](../../../AutomationReports/Run_20261225_235903_a6705f/index.json) 与 [副本报告](../../../AutomationReports/M5_R7_audit/index.json)。主报告 463 成功、0 失败，台账 174 个 fullTestPath 缺 0，HeroKill.M5 前缀 46 个。副本 11 成功、1 失败。以上是历史结果复核，以下代码差异为静态核查。

## 属实

- **009-A 支持保留 B-Clean。** 新装配、真实杀时点、按机会锁额度均有实质成果。偏离集中在完整路径接入过晚、原断言被相似场景替换及个别规则反转。未见必须推翻状态模型的证据。旧测试仍直跑旧入口符合并行对照阶段要求。
- **009-B 支持暂缓 M6，但优先级需调整。** 127 确有静态反证，攻心还有一条被绿色新测试固定的反向规则，见下。不能只围绕最后两个未关编号找问题。
- **009-C 支持分界。** M5 核销本域与 D04 运行期，M6 做统一状态、持久化与全量等价切流。按行重计 Kernel 有 9 文件达到 800 行，最长 983。M6 的小于 800 行门禁无需提前作为 M5 退回理由。
- **009-D 支持分段自检。** R1 缺战斗连接，R2 补出杀后仍漏开局事实，R3 监听额度、R4 多牌费用与挂起失活、R5 预填阈值与手动耗次、R6 实杀时点和批内共享余额逐步暴露。未关闭 P1 数 8→6→4→2→2→2，说明有收敛。01、03 各含多条契约，不能把轮数当作同一错误重复次数。R7 新规则不能倒推前六轮违规。

## 不成立或说重了

**009-R1-01｜修正 21 与 17 的解释，影响 M5 分母及交接。** [VALIDATION 第 64 行](../../HK-CORE-007/VALIDATION.md#L64) 的 21 来自 7+9+5。007-R3-01 已将 41/12/53/21/1 调整为候选估算。逐名表明确 M5 首验 115～130、155 共 17 项。原估算的 5 项交互只单列了 155，其余义务散在混合测试中，没有批准的唯一四名差集。按原断言至少还要对照 157（舍身重试、攻心）、159（拼点泄露）、161（攻心分类、五谷）、162（舍身回收）、165（耗尽），以及 144～147、149～154、160、163～174 等标注 M5 的适用子断言。不能任选四项凑数。131、132、142 属跨层联验，另列。修订时按首次核销、跨步复验和 M6 终验分栏，保留原 174 名。

**142 的手牌增量需澄清。** [原例 90～102](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L90) 在推进至出牌前取基数，[夹具 95、195](../../../Source/HeroKillTests/Private/HeroKillS27TestFixture.h#L95) 技能摸 1、阶段摸 1。[R7 373～434](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L373) 改用 OnPhaseStart，实际配装、单次判定 4900、修正日志、总增 2、换级与卸印均有证据。认可这部分，不能表述成单次监听摸 2，也不能据此核销全部 D04。原测试也强制成功，不能拿这条证明自然分布。

**副本失败并非新回归证据。** Lifecycle 740～746 同席两个 Precision 违反 [006 同组拒绝](../../HK-CORE-006/MAPPING.md#L76)，R3VerificationTest 192～203 有拒绝及合法对照。保留原始失败记录，另用合法组合验证原探针后半段，提前返回后未执行的断言不能计通过。主报告全绿同样不能证明等价。

## 遗漏

### 009-R1-02｜攻心的伤害、牌权和事件顺序相反，影响 157、161、10.11、32D

这是应与 127 同批优先交 CRDocs 的新反证。既有 05 观察者投影核销不覆盖伤害规则。

- [旧交互 337～347、385～387](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillInteraction.cpp#L337) 猜错伤 1，死亡退发动者。[157 原断言](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L381) 与 [161 原断言](../../../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L465) 要求猜错进濒死、非杀伤。[新交互 471～481](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L471) 花色相等才伤，236～238 死亡弃置。[10.11 新测试](../../../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp#L600) 直接断言猜中致死、进弃堆，违背 [10.11 暂存退回](../../HK-CORE-006/Steps/28C-10.md#L52)。R5.02 检查请求脱敏无法发现此错误。
- 旧夹具本身也先冻目标手牌。应以 006 S14/S15 和 [32D 第 32、52～55 行](../../HK-CORE-005/Steps/32D.md#L32) 区分演进。新入口 112～125、375～401 仍先取目标首牌、由发动者猜。Kernel 搜索 `::S14|::S15` 只见目录登记。M5 要证明先锁猜测再抽取、揭示与伤害树后归属，不能用目录代替发布。正式韩信数据与强运联验留 32D。
- 最小修订为明确 M5 反例和责任边界。固定其他条件只改猜测，验对则无伤、错则独立伤 1、救回交目标、非终局死亡退发动者、终局不续派，核对猜前不可见、事实顺序与实体守恒。若保留过渡夹具，列明与正式牌源和猜测席的差异及依据。不能把旧实现与批准规则冲突的部分直接照搬。

### 009-R1-03｜127 缺两条消费路径，影响 M5、29～32 及 AI/UI 合法动作

[旧例 535～572](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L535) 的距离、目标数是不同技能。HKLoadoutAssembly.cpp:732～734 写两个增量，855～869 按能力做诊断。全 Kernel 检索两字段只见赋值与 [转化拒绝](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L245)。

1. HKActiveSkillFlow.cpp:195 要求转化走用牌，HKStrikeFlow.cpp:250 → HKBattleFlowCardIO.cpp:623 → ValidateLoadoutConvert 对非零增量拒绝。这里是发动校验，R7 所写“开局时拒绝”不能从此推出。普通杀扩距测不到这条链。按同一来源、防御马和底牌验无印超距、+1 可预检并取消、再 −1 超距，拒绝须区分原因且无消耗。
2. [主动技能入口](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L187) → EvaluateLoadoutSkill:158～166 检查对象关系与存活，没消费目标上限。原 Self 摸牌技减至零须按目标规则拒绝。补不适用 Distance、未读取 Damage 的诊断和原值不变。让预览、意图、支付后距离和提交共享同一有效参数，不能只移除拒绝条件。

### 009-R1-04｜迁移证据与 D04 边界，影响 M5 放行

| 核对项 | 判断及最小修订 |
| --- | --- |
| 117、118 | [S24:401～430](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L401) 确认后仍待选目标，此时降级。R7LoadoutParityTest:129～176 在效果结束后降级，只证日志稳定。补确认后、效果前真实挂起与锁级。118 的 181～196 能证换槽后旧确认零费用、零随机和不执行，仍须对照原 S24:160～205 的出队、错席锚点和失效原因，不能以无执行日志代替原因。 |
| 122、126 | [R7Settlement:453～539](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L453) 已证预算差一、先后顺序、挂起不早执行和 D05 父号。允许用 OnRecover 作真实嵌套。原 S25SealRuntimeGates:417～434、828～863 还核对第二子项身份、父生效轨迹、预算快照与非内部错误。补等价诊断字段及父结果一次消费。Faulted + BudgetExceeded 的表示差异本身不判错。 |
| 125、129 | [S25CrossSourceAndSwap:149～252、666～681](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L149) 要攻防四种成败及死亡第五例，逐例验实际伤害、后续摸牌、三来源次数、技能流、漏斗和追加。R2:122～153 只证扩目标、追加和死亡分支。129 的限次减零、费用与摸牌截零、错时点不执行、计次一次不能由 R5 多牌重试抵扣。补同配装对照或定位已有断言。 |
| 120、123、130 | 保留 R7 的六项修正与换槽、零底牌、强制隔离和两牌重试、H02/A14 实杀证据。130 核对未闪扣 1、全闪无收益和零计次，不能恢复 R6 的相反预期。其余 115～130 逐行沿用有效证据，未抽到的分支不推定通过。 |
| D04 | 142 已证部分见上。另映射 S27:139～168 Global 无来源与有主印、131/132 的适用开局和失效诊断、125 真实组合。运行期结果交 CRDocs 明列，存档往返留 M6。155 的逐席投影保留，另索引混合子断言和 008 借刀有杀放弃与无杀两局的序号、等待及日志对照。 |

### 009-R1-05｜同一来源的边界与防复发机制，影响 009-D 和 M6 切流

- [开局 54～67](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L54) 拒绝同席 SeatLoadouts 与 SeatSealLoadouts 并存。运行期 TryBindSeatSealLoadout（HKBattleFlowSealsAndProb.cpp:240～284）未见同样互斥。HKLoadoutAssembly.cpp:448～478 按原生与主槽贡献者匹配，装备注册另走 HKCardMoveWriteSupport.cpp:17。需列出正式配装、手工绑定、装备授技和独立辅印各自允许的入口。用同席开局后再绑定、换装卸装及旧世代恢复验证互斥或明确合并规则。不能推定所有装备都应吃辅印，也不能凭共用 Registry 断言已互通。
- HKLoadoutFlow.cpp:319、347、360 按发动或成功扣次，调用未传战斗锁回调。一般批次在 HKBattleFlowSealsAndProb.cpp:422～426 传回调，HKProbabilityRuntime.cpp:239～255 在跳过或放弃后、抽样前逐机会锁定。未见仅因两处调用而双扣的证据。保留 R6 恢复、重置和 R7Settlement:559～563 共享、独立、失败对照。对能跨入口的同实例再验剩一次额度、失败策略、挂起恢复不重扣；若禁止跨用则证明拒绝。
- 深层原因是把分段通过当作完整因果链通过，且新测试能与实现一起改错。审核也曾按问题编号追局部修复，未及时从批准断言反查相邻入口。R5 手工耗次、R6 连续两杀通过仍漏同批共享、R7 未覆盖攻心反向分支是三个不同层次。大步跨度增加核对成本，无证据量化其贡献。
- 复用 CRDocs/IMPLEMENTATION，不再建表体系。开工先写原断言位置、输入、时点、结果和批准变更依据。执行者填新入口、相反输入对照、报告路径，审核者从旧例反查并标明等价、已批准变化或未完成。缺行、替代场景未证关键时点、反向预期无依据均不得核销。首个共性反例横查同类入口，P0/P1 验费用、次数、随机、残留及同窗后续。按 Rules 第九条同编号或同因连续两轮即停补丁，记录断链、旧修法失效原因、统一入口与清理方案，确认后才继续编码。用 117、125、127、157 回查该机制能否提前发现本轮问题，不以轮次减少为验收。

## 顺序

1. 提案方保存本轮双稿，按 01～05 修订并交第 2 轮独审。方案收敛后由用户决定采纳。现有 CRDocs R7 独审可按原决定并行核查，无须等待新方案授权。
2. M5 先固定原断言和同因诊断，再核对来源及五处窗口，优先处理攻心、127 与真实挂起，继而补四象限、限次、交互脱敏、28C-10/11 和 D04 运行期。保留已核销项，仅按新反证重开相应分支。五项门禁、独立 L2 通过并提交后进 M6。
3. M6 按职责拆分，统一状态，复验 M1～M3 业务、D04 持久化、174 逐名、006 全 159 行与 164 项目录、新内核 Fuzz、固定种子组合和重放、10 万次守恒、5σ、同机性能、热路径零 UObject、Kernel 单文件小于 800 行。等价后才切流拆旧 64 文件，重跑全量、静态零错零警和独审，提交后进 29A。
4. 005 的 29A～32K 共 573 行按原顺序，29D 正式复跑 13 行，30～32 复验来源、转化和 32D 攻心。再进 33～39，33/36～37 复用合法动作与脱敏结果，38 全池验证，39 核销 D05。不增加正式步骤或审核等级。

## 未核实

未重编译、重跑 UE、改变夹具或运行新探针，未逐条重验 174 项、006 全矩阵、五项业务门禁及持久化。运行期双轨并存能否产生重复效果、装备适用范围、替代证据是否另有覆盖交代码独审核实。下游风险是依赖推断，未认定后续步骤已发生故障。

## 结论

**CHANGES_REQUESTED**。支持 009-A、暂缓进入 M6 和 009-C 的总体分界。009-B 漏掉攻心反向规则，127 的目标数疑点已有静态反证，009-D 需把已有记录转为可判定的放行条件。第 2 轮补齐上述方案修订与证据归属即可再次评审，无须先完成代码整改。本结论不代替业务独审或用户采纳。
