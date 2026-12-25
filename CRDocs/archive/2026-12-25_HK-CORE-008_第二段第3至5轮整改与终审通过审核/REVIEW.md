# 独立审核记录（REVIEW）

## HK-CORE-008 第二段｜第 5 轮 · 2026-12-25 · 独立 L2 · APPROVED

复审 `9000a89`，分支 `codex/architecture-eval`。核对 `1eb0da4..9000a89`、`bce0009..9000a89`、`e0ae566..9000a89`。按[定稿 A6](../../../PlanDocs/HK-CORE-008/PROPOSAL.md#L87)、[补充 S4](../../../PlanDocs/HK-CORE-008/SUPPLEMENT.md#L40)和[统一入口原则](../../README.md)裁定。P0、P1、P2 均为 0。**008-P2-R1-06 · RESOLVED**，原六项及 `008-P2-R3-01/02` 全部核销。B1/B2、A7 复验通过。

### 统一入口与横向复核

- [SubmitDecision](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L862)先核对局号、请求序号、应答席、种类和栈顶，再调用[统一策略](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L373)。九个帧处理器的调用均经过此处。校验失败直接返回，发生在清问、移牌、扣次、预算消耗及诊断输入追加之前。
- [请求枚举](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h#L91)共 24 个值，含 `None` 和 23 类请求。[策略映射](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L352)允许出闪、决斗、群攻、求药、借刀和追杀声明实体转化。后三类另允授权零底牌。闪避后选择和复仇保留动作键。其余 16 类请求及默认分支拒绝显式来源和转化。防具和鸩杀限制在各自请求，拒绝混带来源。放弃提交及两种序列互斥同样在入口校验。
- 横查所有来源字段读取点。实体转化与零底牌仍由[来源注册表](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L188)核验持有席、用途、角色、牌名、实例与世代、机会号及限次。追杀保留原问序号，强命单独约束其选择载荷。无懈、五谷、判定、拼点、攻心、弃牌及监听等走默认策略。未发现绕过统一入口的同类分支。

### 独立验证

- 原工程 UE 5.4.3 HeroKillEditor Win64 Development 编译退出 0，MSVC 14.38.33145，SDK 10.0.19041.0。NullRHI 无头全量退出 0，**405/405** 唯一名称成功，逐名覆盖第 4 轮 404 项、历史 376/390/394/400 项，新增统一策略专项，与送审清单一致。含 S19B.Fuzz，零失败、漏跑、警告。[构建](../../../AutomationReports/P2R5Audit_build.log) · [报告](../../../AutomationReports/P2R5Audit/index.json) · [日志](../../../AutomationReports/P2R5Audit.log)
- [独立副本](../../../Temps/P2R3Audit/Source/HeroKillTests/Private/P2R3Audit.cpp)同步本轮 7 个源码文件并逐文件核对。仅在副本开放静态校验方法的访问权限，逐枚举运行 11 种载荷，**264 项策略断言全部通过**。这组验证覆盖策略函数，实际业务另复跑 25 组固定牌序对照。[副本构建](../../../AutomationReports/P2R5Probe_build.log) · [对照报告](../../../AutomationReports/P2R5Probe/index.json)
- 9360 原生无懈成功。9361、9362 携带无效来源及叠加转化标志均拒绝，手牌仍为 1，快照相同。9370 绑定零底牌追杀成功扣 1 次，9371 加转化标志拒绝，扣次 0，快照相同。[专项断言](../../../Source/HeroKillTests/Private/HeroKill008Phase2R3ReviewTest.cpp#L489)另验原问改答及五谷 9372。群攻、单次机会过期、转化药、生效牌定义和两种监听计次对照均符合预期。
- StaticGuard 退出 0，298 文件最长 993 行，ERROR 0 / WARN 0 / INFO 41。新增注释及三个提交区间、工作树和暂存区差异检查通过。核对[第 2 轮归档](../2026-12-25_HK-CORE-008_第二段第2轮整改与送审/INDEX.md)及[根索引](../INDEX.md)，保留第 3～5 轮。Git 提示用户级 ignore 权限及换行转换。

本轮批准范围为隔离战斗内核 A6、B1/B2、A7 与无头夹具。正式牌库、实机、Shipping 和[延期项](../../DEFERRED.md)沿用原计划。停在 M5 前，待用户启动。切换任务前完整归档第 3～5 轮。

## HK-CORE-008 第二段｜第 4 轮 · 2026-12-25 · 独立 L2 · REJECTED

复审 `1eb0da4`，分支 `codex/architecture-eval`。核对 `e64a7c8..1eb0da4`、`bce0009..1eb0da4`、`e0ae566..1eb0da4`。按[定稿 A6](../../../PlanDocs/HK-CORE-008/PROPOSAL.md#L87)与[补充 S4](../../../PlanDocs/HK-CORE-008/SUPPLEMENT.md#L40)复核。P0 0 项，P1 1 项，P2 0 项。上一轮四项核销三项。B1/B2、A7 复验通过。

### 008-P2-R1-06｜P1 · OPEN · 响应来源字段仍有两处未校验

上一轮群攻反例 9341 已修复。9340 原生杀成功，9341 携带无效来源、9342 同时声明转化均拒绝，快照相同。[专项](../../../Source/HeroKillTests/Private/HeroKill008Phase2R3ReviewTest.cpp#L149)验证群攻、决斗、闪、实体追杀、借刀和普通救援均可在拒绝后按原问改答。追加两组对照仍复现同一问题。

- **无懈忽略来源。** [无懈应答](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L100)只核对实体、归属与白名单，随后扣预算并清问。双席各一牌，席 0 使用伤害锦囊，席 1 持原生 `CARD_NULLIFY`。9360 纯原生成功。9361 加 `SK_MISSING`、实例 999、世代 1，9362 再加转化标志。两局均成功，席 1 手牌 1→0，体力仍为 4，锦囊被抵消。应在预算和移牌前拒绝无效声明，保留原问供纯原生改答。当前范围只需守住原生入口。
- **零底牌追杀忽略转化标志。** [追杀零底牌分支](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L589)直接按零底牌授权验证。双席各一牌，席 0 出杀，席 1 交闪。签发绑定本次请求的单次 `FollowupSlash`，仅允许零底牌，明确禁止转化。9370 正常提交成功并扣 1 次。9371 仅增加 `bUseVirtualConvert=true`，仍成功并扣 1 次。应与[借刀零底牌](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L425)一致，在清问前拒绝矛盾声明，验证零扣次、原问改答及合法绑定追杀。

### 已核销

- **008-P2-R1-03 · RESOLVED**　[机会绑定和失活](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L8)覆盖出牌结束和轮转。9350 当场分配成功，9351 轮转一圈后旧机会拒绝且快照相同，9352 新签发成功。专项覆盖拼点、攻心、分配。
- **008-P2-R3-01 · RESOLVED**　[求药定义](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L277)按原生实体或生效药取值。9300 底牌 Heal=3、生效药 Heal=1，实回 1 且扣 1 次。9301 零底牌同定义实回 1，专项另验 Heal=2。9302 生效药 Heal=0 拒绝，血量及扣次均为 0，快照相同。原生药、谪仙改答通过。
- **008-P2-R3-02 · RESOLVED**　[具体锦囊规则](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L38)取消按输入类别生成效果。9310～9313 通用名均拒绝，手牌、体力及额度不变。原生按实体解析和明确授权的决斗转化通过。
- **008-P2-R1-01/02/04/05 保持 RESOLVED**。杀牌定义、延时、目标改写、追杀机会号和预算专项通过。B1/B2 射程、阵营、鸩杀截断及伤源复验通过。A7 白名单及 9320～9323 两种监听计次对照通过。

### 独立证据与交接

- UE 5.4.3 HeroKillEditor Win64 Development 增量构建退出 0，目标已是最新。NullRHI 无头全量退出 0，404 个唯一名称均成功，逐名覆盖上一轮 400 项及新增 4 项，含 S19B.Fuzz，零失败、漏跑、警告。[构建](../../../AutomationReports/P2R4Audit_build.log) · [报告](../../../AutomationReports/P2R4Audit/index.json) · [日志](../../../AutomationReports/P2R4Audit.log)
- 复用[独立副本](../../../Temps/P2R3Audit/Source/HeroKillTests/Private/P2R3Audit.cpp)，同步本轮 14 个源文件并逐文件比对，重新编译。固定牌序，种子同局号。复跑原 20 组并新增 5 组。采集用例退出 0，按记录值裁定。[副本构建](../../../AutomationReports/P2R4Probe_build.log) · [25 组结果](../../../AutomationReports/P2R4Probe/index.json)
- StaticGuard 退出 0，298 文件最长 993 行，ERROR 0 / WARN 0 / INFO 41。核对[第 1 轮归档](../2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/INDEX.md)、[根索引](../INDEX.md)及原记录，结论、问题编号和证据保留。三个提交区间及工作树、暂存区差异检查通过。验证限隔离内核与无头夹具，正式牌库、实机、Shipping 和[延期项](../../DEFERRED.md)按原计划承接。
- 下一位执行者先补 9361、9362、9371 失败断言，整改后复跑五项门禁。写入第 5 轮前归档第 2 轮并更新双索引。M5 待复审通过及用户启动。

## HK-CORE-008 第二段｜第 3 轮 · 2026-12-25 · 独立 L2 · REJECTED

复审 `e64a7c8`，分支 `codex/architecture-eval`。核对 `4dc4aa1..e64a7c8`、`bce0009..e64a7c8` 与 `e0ae566..e64a7c8`，按[定稿 A6](../../../PlanDocs/HK-CORE-008/PROPOSAL.md#L87)及[补充 S4](../../../PlanDocs/HK-CORE-008/SUPPLEMENT.md#L40)裁定。P0 0 项，P1 4 项，P2 0 项。原六项核销四项，保留两项，新增两项。B1/B2、A7 专项通过。

### P1 · OPEN

**008-P2-R1-03｜未使用的单次机会跨回合仍有效。** [特殊交互](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L55)固定传入机会号 0，[注册表校验](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L244)对未绑定来源跳过机会比较。成功后失活能阻止重放，放弃本回合时仍保留旧许可。双席各一张起手、每回合摸牌数 0，席 0 注册单次分配上限 1，名单 [0]。9350 当场使用成功。9351 结束双方出牌并各推进五次，回到席 0 出牌阶段，旧实例仍成功，手牌 1→2。9352 在新回合重新签发也成功。应绑定规则签发时的有效窗口，窗口结束使未用许可失效。补旧机会零变更拒绝、新机会成功及三种特殊交互的过期对照。

**008-P2-R1-06｜群攻响应仍可忽略显式来源身份。** [群攻提交](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L447)按转化标志决定是否传键，[牌种检查](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L328)在原生分支忽略实例和世代。席 0 发烽火，席 1 交实体杀。9340 纯原生成功。9341 同牌附带 `SK_MISSING`、实例 999、世代 1，转化标志为假，仍成功且手牌 1→0。9342 仅改转化标志为真即拒绝，快照相同。应在选择原生或转化路径前校验来源字段与动作一致性，覆盖群攻、决斗、闪、借刀、追杀和救援。保留合法动作键，验证错误来源拒绝后可在原问改答。缺号、缺世代、旧实例、跨用途、群攻限定牌名和整局及回合扣次原反例已通过。

**008-P2-R3-01｜转化药按底牌回复，零底牌救援忽略生效定义。** [求药](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L267)按 `CARD_PEACH` 授权，随后用实体牌名查 Heal，零底牌沿用默认 1。双席，席 1 对席 0 造成 4 伤至 0 血，席 0 获单次额度的救援授权，底牌 `CARD_STRIKE` 的 Heal 设 3。9300 生效药 Heal=1，转化后实得 3 血。9301 同定义零底牌实得 1 血。9302 生效药 Heal=0，仍支付并回到 3 血。三局均扣 1 次。原生药按实体、转化及授权零底牌按生效药定义统一预检，禁用或非法回复量须在支付和扣次前拒绝。补原问改答及原生药、谪仙对照。

**008-P2-R3-02｜通用锦囊名允许玩家选择具体效果。** [零底牌](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L156)和[转化](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L219)均用 `CARD_TRICK` 加输入 Kind 生成规则。双席，席 0 的同一授权仅允许 `TrickUse`、Trick、`CARD_TRICK`，整局限 1。9310 用杀作底牌自摸 2，手牌 1→2。9311 同授权改为伤害，席 1 体力 4→3。9312 零底牌也能造成同样伤害，三局均扣次。9313 仅允许 `CARD_DUEL` 时通用名被拒，未扣次。应由受信来源确定具体生效牌名及规则，拒绝无法唯一确定效果的通用声明。保留原生通用名按实体解析及明确授权的合法转化。

### 已核销与专项复核

- **008-P2-R1-01 · RESOLVED**　[主动杀](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L94)拒绝自报规则参数、颜色及错误牌名。9330 原生杀伤害 3，9331 转化杀伤害 2，9332 生效杀禁用时快照相同。前两局均从 4 血开始，放弃闪后分别剩 1、2 血。
- **008-P2-R1-02 · RESOLVED**　[延时入口](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L83)核对持有席、实体或转化定义、雷类型及同名禁重。冒充、矛盾类型、异名转化和传雷回归通过。
- **008-P2-R1-04 · RESOLVED**　[锦囊入口](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L100)拒绝自报改写、免疫、优先席、无懈白名单和无效显式来源。规则改写后重新锁定持刀席及武器，决斗首次与换边重算欠杀数，挂起保留已付进度。
- **008-P2-R1-05 · RESOLVED**　[追杀](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L547)清问前保存受信序号并透传至二次校验。绑定当前请求的零底牌及转化追杀成功，错号保留原问，紧预算故障封口通过。
- **B1/B2 · 通过**　[开问与提交](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L8)共用资格。距离 2 下射程 1 跳过敌席，射程 2 可问。敌方普通药、转化毒药、本人自毒均拒绝，原生药鸩杀截断谪仙并保留原伤源。射程外友方可救。普通救援的牌效问题单列于上。
- **A7 · 通过**　[白名单](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L149)覆盖开局、测试注册和执行。未指定、三项未支持及未知动作在收费扣次前拒绝。 [监听计次](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L581)与[内嵌攻击](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L378)联验。9320、9321 分别按发动和成功计次，单次反击均签发闪问、失活，回合和整局各扣 1。9322、9323 禁杀均无闪问，按发动扣 1，按成功扣 0。

### 独立证据与边界

- 原工程 UE 5.4.3 HeroKillEditor Win64 Development 构建退出 0，MSVC 14.38.33145，SDK 10.0.19041.0。NullRHI 无头全量退出 0，400 个唯一名称全部成功，零失败、漏跑、警告，逐名覆盖 376、390、394 和第 2 轮 400 项，含 S19B.Fuzz。[构建](../../../AutomationReports/P2R3Audit_build.log) · [报告](../../../AutomationReports/P2R3Audit/index.json) · [日志](../../../AutomationReports/P2R3Audit.log)
- [独立副本探针](../../../Temps/P2R3Audit/Source/HeroKillTests/Private/P2R3Audit.cpp)用固定牌序，种子同局号。首次前缀筛选未匹配，改用完整名称 `HeroKill.P2R3Audit` 运行，退出 0。探针采集 20 组结果，按实际记录裁定。[报告](../../../AutomationReports/P2R3Final/index.json) · [日志](../../../AutomationReports/P2R3Final.log)
- StaticGuard 退出 0，297 文件最长 993 行，ERROR 0 / WARN 0 / INFO 41。核对新增中文注释、三个提交区间、工作树和暂存区差异检查。审核前工作树干净，Git 提示用户级 ignore 权限。验证限隔离内核与无头夹具。正式牌库、实机、Shipping 及[延期项](../../DEFERRED.md)按原计划承接。
- 下一位执行者先补四项失败断言，再整改并复跑五项门禁。第 4 轮写入前完整归档第 1 轮并更新双索引。M5 待独审通过及用户启动。

## HK-CORE-008 第二段｜第 3 轮 · 2026-12-25 · L2 · 执行者整改交接

基于 `4dc4aa1` 复核第 1 轮六项意见。下列是执行者自测记录，原问题状态由独立审核者复核后裁定。

- **008-P2-R1-01、06**　原生杀能申报闪名，转化杀能自报颜色，限次来源使用后整局计数仍为 0。现校验生效牌种，原生杀按实体定义结算，转化杀按生效定义结算，颜色按底牌推导。授权成功后扣次，监听派发沿用原计次时点。群攻拒绝错误牌名后可在原问改答合法转化。
- **008-P2-R1-03**　拼点、攻心、分配要求单次机会。常驻来源不能直接分配，超额和重放均拒绝，合法分配按名单发牌。
- **008-P2-R1-04、06**　显式无效来源曾可回退为原生锦囊。现拒绝无效来源，来源键、实例和世代须同时匹配。
- **008-P2-R1-02、05**　复跑延时定义、同名禁重、绑定追杀、错误机会与预算封口专项。请独立复审六项及 B1/B2、A7，重点核对机会消费与监听计次。

[修复前专项](../../../AutomationReports/HK008_P2R3Red/index.json) · [修复后全量 400/400](../../../AutomationReports/HK008_P2R3/index.json) · [执行记录](IMPLEMENTATION.md) · [交接状态](../../STATUS.md)

> 第 2 轮送审记录（`4dc4aa1`）已按三轮保留规则完整归档至 [`../2026-12-25_HK-CORE-008_第二段第2轮整改与送审/INDEX.md`](../2026-12-25_HK-CORE-008_第二段第2轮整改与送审/INDEX.md)。
> 第 1 轮独立审核记录（`181516b`，`REJECTED`）已按三轮保留规则完整归档至 [`../2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/INDEX.md`](../2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/INDEX.md)。
