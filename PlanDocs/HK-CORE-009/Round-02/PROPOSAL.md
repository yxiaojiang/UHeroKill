# HK-CORE-009｜Step M5 整体复盘、M6 准入与后续整改预防

第 2 轮 · Review Tier: L2 · 2026-12-26 · 提案方 Codex · 独立审核方 Astra · [交接状态](STATUS.md)

复盘基线为 `codex/architecture-eval` 的 `46d58fb..4eb48ad`。下文的 R1～R7 均指 M5 代码审查轮次。截止该提交，前六轮独审退回，第七轮已送审。用户希望独立判断原计划偏差、后续影响、返工根因及预防办法。

## 要决定的问题

1. 现有证据是否支持继续采用 B-Clean？哪些差异改变了旧业务语义，哪些只是实现方式变化？
2. 攻心、台账 127 的转化杀与目标数、其他替代场景及运行期 D04 是否达到 M5 要求？哪些证据必须在 M6 开始前补齐？
3. 多轮返工主要源于任务拆分、调用链缺失、验收方法还是审核反馈方式？哪些结论有反证？
4. 在保留 85 个正式验收点和 L2 等级的前提下，怎样让相同缺口更早暴露，控制新增交接成本？

## 建议决定

| 编号 | 提案方判断及建议 | 可改变判断的证据 |
| --- | --- | --- |
| 009-A | 保留 B-Clean 和第七轮成果。来源、窗口、观察者与概率运行期已有实质进展，优先核对跨模块连接和迁移等价性。 | 若出现共用状态模型无法表达已批准规则的实例，指出具体契约与最小改动范围。 |
| 009-B | 暂不建议进入 M6。优先复核攻心、127 和真实挂起，按原入口和有效断言核对下列差异。确认缺失的 M5 能力在本步补齐。 | 如存在另一条正式可达路径，能用原配装与原操作复现全部预期，撤回相应疑点。需求变化须提供已采纳依据。 |
| 009-C | M5 核销所属业务及 D04 运行期，M6 承接跨域整合、持久化、全量等价、切流与拆旧。保留已核销项，只有新反例才重开。 | 对照 007、008 和正式计划逐项列出归属冲突。 |
| 009-D | 后续复杂步骤在现有实施记录中增加调用链、断言对照和同因复盘，按业务链分段自检，正式独审仍按原计划执行。 | 如现有材料已能证明同等覆盖，请指出可直接复用的位置，删减重复工作。 |

## 证据

### 原计划与实际进度

[正式计划 M5～M6](../../../.claude/Plan.md#L120)、[007 方案](../../HK-CORE-007/PROPOSAL.md#L68)、[008 补充](../../HK-CORE-008/SUPPLEMENT.md)及[采纳决定](../../DECISIONS.md)要求 M5 先接完整开局、多来源生命周期与五类窗口，再完成特殊交互、观察者脱敏、概率漏斗和所属回归。M6 才切流。按上述提交范围执行 `git diff --shortstat 46d58fb 4eb48ad -- Source`，涉及 60 个文件，新增 11,631 行、删除 676 行，含测试。变更规模说明核对范围较大，单凭行数不能推断缺陷率。

| 轮次 | 独审未关闭 P1 | 当时的问题与进展 |
| --- | ---: | --- |
| [R1](../../../CRDocs/archive/2026-12-25_StepM5_第1轮多来源技能主辅印与概率统计初审/REVIEW.md) | 8 | 来源与战斗接入、配装原子性、概率键和条件、花色、暗牌、支付、移牌、真实帧均有缺口。 |
| [R2](../../../CRDocs/archive/2026-12-25_StepM5_第2轮整改与独立复审审核/REVIEW.md) | 6 | 两项核销，剩余问题延伸至真实来源、响应和嵌套恢复。 |
| [R3](../../../CRDocs/archive/2026-12-25_StepM5_第3轮整改与独立复审审核/REVIEW.md) | 4 | 观察者与拼点相关项核销，限次、概率、支付、终局清理仍待处理。 |
| [R4](../../../CRDocs/archive/2026-12-25_StepM5_第4轮整改与独立复审审核/REVIEW.md) | 2 | 支付底牌和真实帧问题核销，M2-D03 关闭。剩余 01、03。 |
| [R5、R6](../../../CRDocs/REVIEW.md) | 各 2 | 01、03 延续，先后暴露手填配装、实杀时点错误、真实扣次缺失和同批共享额度超用。 |
| [R7](../../../CRDocs/IMPLEMENTATION.md#L3) | 待裁定 | 增加装配层、实杀 H02/A14、逐机会锁额度，并补杀伤过滤、死亡失活、失效锁清理。 |

R4～R6 主工程分别通过 443、446、449 项。R7 [主工程报告](../../../AutomationReports/Run_20261225_235903_a6705f/index.json)通过 463/463，[隔离副本](../../../AutomationReports/M5_R7_audit/index.json)通过 11/12。副本失败解释见下节。报告为本机历史产物。旧 174 项仍保留旧入口，Fuzz 到 M6 才直跑新内核，当前总通过数不能证明新旧等价。

### 一、迁移分母与证据归属

[007 估算](../../HK-CORE-007/VALIDATION.md#L64)的 21 来自 7＋9＋5。[终审调整](../../HK-CORE-007/REVIEW.md#L64)及[采纳记录](../../HK-CORE-007/STATUS.md#L21)已将分组数字改为候选估算。按[逐名台账](../../HK-CORE-007/TEST_MIGRATION_REGISTER.md)的首次核销栏和复验标记分别统计，不能从 21 减 17 推出四个漏测名称。

| 首次核销 | M5 跨步复验 | M6 终验 |
| --- | --- | --- |
| M5 共 17 名，115～121、122～130、155 分别为 S24 七名、S25 九名、观察者一名 | 155 保留拼点、攻心、五谷、舍身逐席投影。混合场景另核，不能用投影通过证明结算正确。 | 174 个原名和全部有效断言逐一对账，未完成项不可因保留旧名而核销。 |
| M4 已承担攻防等主体 | 查 144～147、149～154、157、159～174 的适用子断言。重点为 157 舍身重试和攻心、159 拼点泄露、161 攻心分类和五谷、162 舍身回收、165 耗尽。另按 [008](../../HK-CORE-008/SUPPLEMENT.md)比较借刀有杀放弃与无杀两局的等待、请求序号及可见日志。 | 核实跨域组合与统一状态，避免重复记名。 |
| 131、132、142 已由 M2 承接开局等断言 | 131、132 沿用既有开局、冲突、静态数据失效证据，索引与运行期相关的诊断。142 与 125 对照 D04。 | 核销 D04 持久化及切流后的跨层一致性。 |

[副本第 746 行](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L740)同席注册两个 Precision，按[同组规则](../../HK-CORE-006/MAPPING.md#L76)应拒绝。[R3 对照](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L192)可复用。保留 11/12 原报告，拒绝符合契约，该失败本身不足以证明新回归。提前返回后的断言未执行，须用合法组合另跑并记录可达的后半段。

### 二、攻心与台账 127 同批优先核对

**攻心。** [006 韩信映射](../../HK-CORE-006/MAPPING.md#L55)明确由对方猜测，再盲揭发动者手牌，正式归属 32D。 [B385～389](../../../.claude/contexts/requirements-2026-12-18.md#L347)、[006 S14/S15](../../HK-CORE-006/CATALOG.md#L236)、[10.11](../../HK-CORE-006/Steps/28C-10.md#L52)和[32D](../../HK-CORE-005/Steps/32D.md#L32)共同限定猜测、抽取、揭示、伤害树和牌权。[旧实现](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillInteraction.cpp#L337)及[157](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L381)、[161](../../../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L465)支持猜错伤 1、非杀伤、死亡退发动者。旧夹具先冻目标牌的顺序与后续批准规则冲突，不沿用该部分。

[新入口](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L112)先取目标首牌，375～401 行先暂存再询问发动者，471～481 行花色相等时伤 1，236～238 行目标死亡后弃置。[新 10.11 测试](../../../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp#L600)也断言猜中致死并弃牌。独审应同时核对实现与测试，已核销的观察者分支不覆盖这些结果。检索私有 Kernel 的 ::S14、::S15 仅见[目录登记](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L234)，其中标注 32E 与任务单 32D 不一致。请核实实际发布与引用归属，不能据此顺延到 32E。

- M5 用通用入口验证目标猜测并锁定 S14 → 从发动者手牌盲抽暂存 → 揭示 S15 → 结清伤害和救援 → 决定牌权。核实猜前不可见、暂存牌不可自救或弃取、不作致伤底牌、实体守恒与各事实只发一次。
- 固定牌与其他条件只改猜测，猜对无伤，猜错独立伤 1，不触发杀伤限定印。存活含救回交目标，非终局死亡退发动者，终局不续派。保留过渡夹具须标明牌源、猜测席及差异依据，不抵正式时序。正式韩信、主印和强运联验留 32D。

**127 的两个消费点。** [旧例 535～572](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L535)用了不同技能。检索 Kernel 的 SealAttackRangeDelta、SealTargetCountDelta 只见[装配求值](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L732)和[转化拒绝](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L245)。[R2 普通攻击](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L121)不能覆盖以下两条链。

1. [转化走用牌](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L195) → [出杀](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L250) → [底牌校验](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L623) → ValidateLoadoutConvert。非零修正会在发动校验被拒，不能由此断定开局拒绝。同一来源、防御马、底牌及目标，验无印超距、Distance +1 预检通过并可取消、再叠 −1 又超距。核对取消和拒绝均无消耗。预览、意图、扣除拟支付装备后的距离和提交共用有效参数，只移除拒绝条件不够。
2. [Self 摸牌技](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L187) → [EvaluateLoadoutSkill](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L158)检查关系和存活，未见消费目标上限。验 TargetCount −1 压至零时按目标规则拒绝、卸下恢复。对不适用 Distance 及效果字典存在但未读取的 Damage，核对 UnsupportedNumericParam、原值不变及无额外效果。

以上为静态反证。若另有正式路径，须给出同输入、同时点、同结果的对照。业务分级与核销由 CRDocs 独审裁定。

### 三、迁移差异与 D04 放行证据

对照 [R7 差异表](../../../CRDocs/IMPLEMENTATION.md#L35)，以下“须补”允许定位已有有效断言。未定位前不推定通过或断言代码缺失。

| 台账 | 已有证据与须补条件 |
| --- | --- |
| 117、118 | [原锁级](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L401)在确认后、选目标前降级。[R7](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L129)保留确认前升级与结算后日志，须补真实挂起期间降级、恢复仍用锁定等级及来源。118 保留卸印后旧确认无费用、无随机、不执行，另核[出队、同名替换、错席锚点及具体失效原因](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L160)。 |
| 122、126 | [R7](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L453)保留真实 OnRecover 嵌套、预算差一、顺序、挂起不早执行和 D05 父号。补[第二子项身份](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L417)、[父生效轨迹、预算快照](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L828)、父结果只消费一次，区分预算不足与内部错误。允许 Faulted + BudgetExceeded 的等价表达。 |
| 125 | [原五例](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L149)用同一配装结构复验攻防成败四组合及死亡截断，逐例核对伤害、后续摸牌、三来源计次、技能流、漏斗和追加。R2 的多目标和死亡对照只覆盖部分。 |
| 129 | [边界用例](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L666)须证明限次减至零按耗尽处理、费用截零可零牌提交、摸牌截零、错时点无追加且只计一次。R5 多牌重试另保留。 |
| 120、123、130 | 保留六项修正与换槽、零底牌、强制隔离、两牌重试和 H02/A14 实杀。未闪扣 1、全闪无额外收益、跳过技能零计次。其余 115～130 按原断言逐行索引。 |
| 142 与 [D04](../../../CRDocs/DEFERRED.md) | [旧例](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L90)及[夹具](../../../Source/HeroKillTests/Private/HeroKillS27TestFixture.h#L95)明确技能摸 1、阶段摸 1。[R7](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L373)改为 OnPhaseStart，已证正式配装单次判定 4900、锁定日志、推进至出牌总增 2、换级和卸印。强制成功不能证明自然分布。补[Global 无来源与有主印](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L139)、131/132 适用诊断及 125 真实联验，CRDocs 单列运行期结论，存档往返归 M6。 |

### 四、来源入口和计次契约

| 来源 | 允许入口与核对条件 |
| --- | --- |
| 正式配装 | SeatLoadouts 开局，TrySetSeatLoadoutSlot(s) 换卸。[开局](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L54)同席排斥 SeatSealLoadouts，换卸后检查旧实例、旧世代挂起恢复和诊断一致性。 |
| 手工绑定 | SeatSealLoadouts 与 [TryBindSeatSealLoadout](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L240)用于独立绑定路径。运行期可见同组检查，未见同样的配装互斥。建议同席正式开局后再绑定写前拒绝并保留旧配置。若允许合并，需明确优先级、去重与卸装责任，先证明不会重复结算。 |
| 装备授技 | 从[装备移牌](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWriteSupport.cpp#L17)注册和失活，对照[装配匹配](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L448)逐项证明适用范围。共用 Registry 不能证明装备自动享受所有辅印。 |
| 独立辅印 | 由适用槽位激活，按来源实例与世代核对同组冲突、换槽、卸印、死亡和恢复。拒绝时旧绑定不变。 |

[配装触发](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L319)按 OnActivate 或 OnSuccess 扣次。[一般批次](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L422)在[跳过与放弃之后、抽样之前](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L239)逐机会锁额度。两处调用不能证明双扣。保留 R6 回合重置、挂起恢复及 [R7 共享与独立实例、失败对照](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L559)。若同一实例可跨入口，验剩一次额度时的成功、自然失败、条件跳过、挂起恢复及漏斗和随机流，按各策略只扣应扣次数。若禁止跨用，须验证拒绝且无副作用。

### 反复整改的原因与解释边界

1. **完整路径建立过晚。** R5 用预填阈值，R6 手填 3900 并分开验证概率和摸牌。到 R7 才由正式配装验证单次判定 4900、锁定日志和推进至出牌总增两张（技能与阶段各一张）。装配层是跨模块依赖，延后接入会让分段验证遗漏连接错误。
2. **验收预期曾随实现改变。** 台账 130 要求强制加费隔离，未闪扣 1、完全闪避无额外收益。R6 改挂 A07/M06，未闪扣 2、闪后摸 1。R7 才发布 H02/A14 并纠正用例。详见[原断言](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L710)与[更正记录](../../../CRDocs/IMPLEMENTATION.md#L56)。
3. **额度检查、扣次、抽样与效果许可分离。** R5 手动耗尽额度只能证明过滤，R6 同回合连续出杀已修复，同一批两个处理器仍能共用最后一次余额各执行一次。R7 [逐机会锁定](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L250)改变了提交顺序。需复核共享与独立实例、自然失败、条件跳过和恢复不重扣。
4. **执行与审核都可更早横查。** 独立反例有效发现了问题，但数轮才覆盖相邻入口。01、03 各自包含多个子问题，编号反复出现不代表每轮都在修同一行代码。应按缺失的业务契约追踪复发，不能仅凭轮数归责。现行[规则第九条](../../../.claude/Rules.md)随 R7 收口加入，不据此追认前六轮违规。
5. **任务跨度加大了集中验收的成本。** 007 预估 M5 为 10～20 人日，涉及多来源、交互、观察者和统计。M3、M4、28B 也出现多轮复审。分段验证有望更早发现缺口，尚无证据量化能减少几轮。

### 后续影响

M6 若接收尚未等价的 M5 功能，将同时承担修规则、迁移状态和拆除 64 个旧文件的工作。切流前应保留对照能力。若合法目标或来源资格在各入口间漂移，29～32 的转化、装备、辅印和英雄会首先受影响，33 的 AI 与 36～37 的界面可能显示无法提交的动作。以上为依赖推断，尚无后续阶段实测故障。

按基线逐文件统计 Core 的 Public/Private Kernel，达到 800 行的有 HKBattleFlowSealsAndProb.cpp（983）、HKBattleFlowCardIO.cpp（976）、HKBattleFlowKernel.cpp（962）、HKBattleFlowKernel.h（911）、HKVitalityFlow.cpp（886）、HKLoadoutAssembly.cpp（878）、HKSourceRegistry.cpp（839）、HKBattleFlowTurns.cpp（826）、HKJudgmentFlow.cpp（802）。当前静态检查零警告与 M6 的单文件小于 800 行可以同时成立。建议 M6 先按职责安排拆分，再扩展相应文件，不将该终验目标提前作为 M5 打回条件。

## 未核实

本轮以 4eb48ad 的计划、源码、测试和已有审核材料做静态复核，未重编译、重跑 UE 或新增探针。尚未逐项实跑全部迁移断言、合法副本后半段、同席运行期混用、装备适用性及跨入口扣次。实际故障范围、修复结果、五项业务门禁和 D04 核销须由代码独审确认。若基线移动，请列出新增差异。

## 建议顺序

1. Astra 按 [交接规则](../../README.md)独审本轮方案，核对五项回应、反证、验收归属和顺序，回写 REVIEW、STATUS。方案收敛后由用户决定采纳。现有 M5 R7 独审可按原决定并行开展，本轮不要求先改代码。
2. M5 先固定原断言和同因诊断，再核对来源生命周期与目标、伤害、判定、移牌、濒死五处资格、支付及恢复。优先处理攻心、127、117/118，再核四象限、限次、追加预算、交互脱敏、28C-10 收口、28C-11 全 12 行和 D04 运行期。仅凭新反证重开相应分支。原断言逐项有据、五项门禁、独立 L2 通过且提交后进 M6。
3. M6 按职责拆分并统一状态。M1～M3 业务断言直跑统一状态，保留结构测试。核 D04 持久化、174 逐名等价、006 全 159 行与 164 项目录、S19B.Fuzz 直跑新内核。固定种子组合死亡、跳阶段、多目标、雷传递和空手，验有界推进、请求可答、守恒与重放。完成 10 万次守恒、5σ、同机性能、热路径零 UObject 和 Kernel 单文件小于 800 行。等价后切流拆旧 64 文件，重跑全量与五项门禁，StaticGuard 零错零警、独立 L2 通过并提交后进 29A。
4. 005 的 29A～32K 全 573 行保持原序。29D 正式复跑 13 行，30～32 复验来源、转化和 32D 攻心。随后 33～39，33、36～37 复用合法动作和脱敏结果，38 全池验证，39 核销 D05。

### 后续步骤如何防止复发

在 [CRDocs 实施记录](../../../CRDocs/IMPLEMENTATION.md)复用既有台账，按业务链分段自检。执行者开工先记原断言位置、输入、真实时点、预期及批准变更依据，交接时补新入口、相反输入对照、报告和断言位置。审核者从原例反查，标明等价、已批准变化或未完成。缺行、关键时点被替代却无等价证据、反向预期无批准依据均不得核销。

首个共性反例出现时，双方横查同类入口。P0/P1 固化负例并检查拒绝时费用、次数、随机流和残留均无增量，同窗后续正常。按[规则第九条](../../../.claude/Rules.md)，同编号或同因连续两轮打回即停止叠补丁，写明断链、旧修法失效原因、影响入口、统一修法、反例和旁路清理，经确认后继续编码。

用四个历史样本检查记录能否拦下错误核销。117 若缺效果前挂起，125 若只有死亡分支，127 若只有普通杀，157 若猜中致死仍被判为正确，均应标为未完成。以能找出这些缺口为准，不用轮数下降代替正确性。

## 明确不做

本轮不修改业务代码、正式计划、已采纳决定、项目记忆或 CRDocs，不代写独审结论，不启动 M6。保留 174 项批准测试及有效断言、006 的 159 行和 005 的 573 行。暂不新增工具、正式子步骤或审查等级，不要求所有场景全排列，不提前实施正式概率表、英雄目录、Shipping 或 M6 持久化。

## 对上一轮审核的处理

[第 1 轮提案](../Round-01/PROPOSAL.md) · [Astra 原审](../Round-01/REVIEW.md) · [交接快照](../Round-01/STATUS.md)

| 意见 | 判断 | 复核依据及改动位置 |
| --- | --- | --- |
| 009-R1-01 | 采纳 | 007 终审覆盖初估，台账直接标 M5 的为 17 名。证据一、三分列复验与终验，修正 142 手牌增量和副本提前返回的覆盖范围。 |
| 009-R1-02 | 采纳 | 新旧伤害条件和死后牌权相反，旧夹具亦不符合 S14。证据二优先采用批准时序，列 M5 反例与 32D 正式联验。另请复核目录的 32E 标注。 |
| 009-R1-03 | 采纳 | 字段引用与调用链支持两处独立缺口。证据二分开验转化距离和主动技上限，撤回由发动校验推断开局拒绝的说法。 |
| 009-R1-04 | 采纳 | 原测试对时点、嵌套轨迹、四象限、截零与诊断有独立要求。证据一、三保留 R7 有效部分，逐项列出待补证据和 D04 分界。 |
| 009-R1-05 | 采纳 | 开局互斥有明文，运行期混用、重复扣次仍待证明。证据四按来源列验证条件，建议顺序补执行与反查职责、四个回查样本及停工条件。 |
