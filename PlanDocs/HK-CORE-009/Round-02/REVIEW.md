# HK-CORE-009｜Step M5 复盘与 M6 准入｜第 2 轮独立审核

2026-12-26 · Review Tier: L2 · 审核方 Astra · **CONVERGED** · [第 2 轮提案](PROPOSAL.md) · [首轮原审](../Round-01/REVIEW.md)

## 本轮核对了什么

用户要求逐条复审 009-R1-01～05。本轮判据是修订稿能否识别现有反例、给出可执行的验证条件并阻止错误放行。代码是否已修复由 [CRDocs](../../../CRDocs/STATUS.md) 独立裁定。

- Windows PowerShell，分支 `codex/architecture-eval`，HEAD `4eb48ad`。执行 `git diff 4eb48ad --stat -- .claude Source CRDocs PlanDocs/README.md PlanDocs/DECISIONS.md` 无差异，工作树变化限 PlanDocs。比对首轮归档和原顶层审核，排除链接路径后正文相同。
- 对照 [正式计划](../../../.claude/Plan.md#L120)、[007 终审](../../HK-CORE-007/REVIEW.md#L64)及[采纳顺序](../../HK-CORE-007/STATUS.md#L21)、[008 决定](../../DECISIONS.md#L247)、006 目录与 005 任务单。复核 [R5～R6 独审](../../../CRDocs/REVIEW.md)、[R7 差异表](../../../CRDocs/IMPLEMENTATION.md#L35)、[延期条件](../../../CRDocs/DEFERRED.md)。用 PowerShell 分栏统计台账，按行读取批准测试，使用 `rg -n` 在 Source 全树及 Core 的新旧实现中检索字段、请求、事件和计次入口。
- 解析本机 UE 5.4.3 [历史报告](../../../AutomationReports/Run_20261225_235903_a6705f/index.json)，463 成功、0 失败。117、127、157、161 与新 10.11、10.12 均为 Success。相反的攻心结果可以同时通过各自测试，直接说明总数无法证明语义等价。本轮没有新增运行结果。

## 属实

| 首轮意见 | 方案层裁定 | 复核依据 |
| --- | --- | --- |
| 009-R1-01 | 已解决 | [逐名表](../../HK-CORE-007/TEST_MIGRATION_REGISTER.md) 共 174 行，首次核销列严格等于 M5 的 17 名为 115～130、155。标注 M4 主体且 M5 复验的 27 名为 144～147、149～154、157、159～174。仅复验适用子断言。131、132、142 另属跨层。提案已区分原估算 21、首次核销与终验，未虚构四名差集。副本同席双精准应按[同组规则](../../HK-CORE-006/MAPPING.md#L76)拒绝，保留原失败、合法组合另跑后段的处理合理。 |
| 009-R1-02 | 已解决 | 已按批准规则明确猜测席、牌源、先后、伤害、救援、牌权、终局及 M5/32D 分界。核查见下。 |
| 009-R1-03 | 已解决 | 已拆分转化杀距离与主动技目标上限，区分发动拒绝和开局失败，要求预览、预检和执行同源，含取消、抵消、卸印恢复及未消费参数。 |
| 009-R1-04 | 已解决 | [证据三](PROPOSAL.md#L68) 正确保留局部有效断言并明确真实挂起、预算、四象限、截零与 D04 尚需补证。没有将 R7 自述当作独审结论。 |
| 009-R1-05 | 已解决 | [证据四](PROPOSAL.md#L81) 给出了同席混用的默认处理和跨入口计次的验证分支。[预防措施](PROPOSAL.md#L117) 明确执行者、反查人、不得核销条件与停工确认时点。可直接在现有 CRDocs 内执行。 |

### 攻心与 127

[006 韩信映射](../../HK-CORE-006/MAPPING.md#L55)、[S14/S15](../../HK-CORE-006/CATALOG.md#L236) 和 [32D-10～13](../../HK-CORE-005/Steps/32D.md#L52) 共同确定由目标先猜，再从发动者手牌盲抽暂存并揭示。猜对无伤，猜错独立伤 1，伤害与救援结束后存活交目标、非终局死亡退发动者。终局优先。旧 [157](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L381) 和 [161](../../../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L465) 支持猜错进濒死、非杀伤；死亡退回另有[旧实现](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillInteraction.cpp#L385)和 32D-12 依据。旧例猜前已冻牌属于需要记录批准变化的部分。

[新入口](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L112) 取目标首牌，391～401 先暂存、问发动者，471～481 猜中致伤，236～238 死亡弃置。[新 10.11](../../../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp#L600) 固定了相反结果。检索 Source 的 S14/S15 枚举引用和目录所列发布函数，仅找到[目录登记](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L234)，其正式复验列确写 32E。按映射归 32D，M5 仍须证明真实发布顺序、各一次、猜前不可见及牌区守恒。提案已有明确反例，不需提前实现正式英雄。

[127 原断言](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L535) 要求同一转化来源无印超距、+1 合法可取消、叠 −1 再超距。[装配层](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L732) 写入增量，但 [HKStrikeFlow:250](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L250) 经 HKBattleFlowCardIO:623 进入 [ValidateLoadoutConvert](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L245) 后拒绝非零增量。另一路 Self 摸牌技由 HKActiveSkillFlow:187 进入 EvaluateLoadoutSkill:158～166，仅见关系及存活检查。目标上限为零必须按目标规则拒绝，不能拿任意失败抵扣。修订稿还保留不适用 Distance 和未读取 Damage 的诊断、原值与效果检查，足以判别只删拒绝条件的局部修法。

### 真实挂起、预算与 D04

- [117](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L401) 的关键区间是确认成功后、效果选目标请求尚未回答时。降级后恢复，按原实例、锁定等级 3、阈值 6000 和实际摸 2 验证，另一槽独立。[R7:129～176](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L129) 结算后降级只能证明记录稳定。118 另验出队、同名替换、错席锚点及具体失效原因。提案已将两类时点分开。
- 122/126 的 [OnRecover 嵌套](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L509) 可证明恢复顺序和 D05 父号，仍要按[原例](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L828)查父结果一次消费、第二子项身份、预算不足时未提交及诊断快照。保留明确的 BudgetExceeded 原因即可区分内部写故障。
- [125 五例](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L149) 要逐例核对两方成败、死亡截断、三来源计次、技能流及分母。[129](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L666) 的上限减零与费用、摸牌截零语义不同。提案均已单列。
- 142 的[技能摸 1](../../../Source/HeroKillTests/Private/HeroKillS27TestFixture.h#L95) 加阶段摸 1 与 [R7 总增 2](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L408) 相符。4900 与锁定日志证明阈值，强制成功不能证明自然分布。M5 还须索引 [Global 缺源及补主印](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L138)、[131 的组合与孤儿诊断](../../../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp#L332)、[132 的失效槽及冲突回指](../../../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp#L139)和 125。132 以静态校验为主，沿用适用证据即可。D04 的运行期单列裁定，存档往返与切流一致性由 M6 核销。

## 不成立或说重了

没有发现需再改路线或顺序的事实错误。两处证据边界要保留。

1. 157、161 没有直接断言死亡退牌，不能把这两条通过记为死后牌权通过。提案引用的旧实现及 32D 已补足规则依据。
2. [开局互斥](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L54) 有明文。[正式换槽](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L375) 要求该席已在正式配装表中，而 [手工再绑定](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L240) 未见反向检查。优先按提案对正式席写前拒绝，保留旧绑定、世代、额度及挂起请求。尚不能据此认定已发生双重结算。装备随移牌注册也不等同于自动匹配全部辅印。

## 遗漏

无方案阻断项。以下为本轮横查得到的两条执行提示，已落在提案要求内，需由 CRDocs 验证。

- **009-R2-N1｜舍身的重试和发布。** [157:360～378](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L360) 要求非法分配后原序号仍可提交，162 还验跨回收，165 验双堆耗尽不挂起。[现入口](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L407) 直接遍历预填接收席，[10.12](../../../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp#L635) 只证直接分牌。私有 Kernel 中 DirectAssignSelect 仅见请求分类与投影，S16/S17 仅见目录且同样标 32E。按 [006 映射](../../HK-CORE-006/MAPPING.md#L71) 正式舍身归 32I。M5 应将真实选择、原请求重试和实际去处分开留证，不能以预填非法数组被拒代替重试。提案已点名这三项并禁止替代时点抵扣。
- **009-R2-N2｜跨入口限次。** [显式概率注册](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L84) 可按已有实例、席位、技能名及世代核验，此处分支未见通道互斥。应从 TryRegisterCombatProbSource 验证同实例是否可达。HKLoadoutFlow:319、347、360 按发动或成功计次，[一般批次](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L239) 在跳过、放弃之后且抽样之前锁额度。按提案分别证明禁止跨用时零副作用，或允许时最后一次额度只按策略消费。不能将所有自然失败一律判为零计次。

防复发机制按原例反查可识别四类错误核销。117 缺效果前挂起，125 缺四组合，127 换成普通杀，157 把伤害条件反转，按修订稿都只能标未完成。首次发现共性问题即横查，同编号或同因连续两轮须先诊断并确认统一修法，P0/P1 负例验证拒绝时费用、次数、随机流、残留和同窗后续。已有 01、03 再进入整改前应先落实诊断。机制可执行，实际减少返工的效果尚无数据。

## 顺序

1. 方案交用户决定是否采纳。现有 M5 R7 代码独审可独立继续。若采纳，由指定方记录决定与归档。
2. M5 固定原断言、批准变化和同因诊断，核对来源互斥及目标、伤害、判定、移牌、濒死五处资格、支付和恢复。优先攻心、127、117/118，再核四象限、概率限次、追加预算、舍身等混合交互、借刀双局脱敏、28C-10 收口、28C-11 全 12 行和 D04 运行期。保留有效证据，按新反证限定重开范围。五项门禁及独立 L2 通过并提交后进 M6。
3. M6 按职责拆分、统一状态，保留结构测试并让 M1～M3 业务直跑统一状态。核 D04 持久化、174 逐名、006 全 159 行和 164 项目录、新内核 Fuzz、固定种子组合与重放、10 万次守恒、5σ、同机性能、热路径零 UObject、Kernel 单文件小于 800 行。等价后切流拆旧 64 文件，再过全量门禁、静态零错零警和独立 L2，提交后进 29A。
4. 005 的 29A～32K 共 573 行按原序，29D 正式复跑 13 行，32D、32I 分别复验攻心、舍身。随后 33～39，AI 与界面复用合法动作和脱敏视图，38 全池验证，39 核销 D05。

## 未核实

没有重新编译、运行 UE 或新增探针。未独立实跑合法副本后段、同席混用、跨通道计次、装备适用范围与完整迁移矩阵。历史报告只用于核对当时结果。未判定 R7 通过、D04 关闭或持久化完成。

## 结论

**CONVERGED**。第 1 轮五项要求均已在方案层解决，建议用户采纳第 2 轮，保留 B-Clean 和原验收点。当前仍停在 M5，须按上述条件完成代码独审与验收后才能进入 M6。
