# 独立审核记录（REVIEW）

## HK-CORE-008 第二段｜第 3 轮 · 2026-12-25 · 独立 L2 · REJECTED

复审 `e64a7c8`，分支 `codex/architecture-eval`。核对 `4dc4aa1..e64a7c8`、`bce0009..e64a7c8` 与 `e0ae566..e64a7c8`，按[定稿 A6](../PlanDocs/HK-CORE-008/PROPOSAL.md#L87)及[补充 S4](../PlanDocs/HK-CORE-008/SUPPLEMENT.md#L40)裁定。P0 0 项，P1 4 项，P2 0 项。原六项核销四项，保留两项，新增两项。B1/B2、A7 专项通过。

### P1 · OPEN

**008-P2-R1-03｜未使用的单次机会跨回合仍有效。** [特殊交互](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L55)固定传入机会号 0，[注册表校验](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L244)对未绑定来源跳过机会比较。成功后失活能阻止重放，放弃本回合时仍保留旧许可。双席各一张起手、每回合摸牌数 0，席 0 注册单次分配上限 1，名单 [0]。9350 当场使用成功。9351 结束双方出牌并各推进五次，回到席 0 出牌阶段，旧实例仍成功，手牌 1→2。9352 在新回合重新签发也成功。应绑定规则签发时的有效窗口，窗口结束使未用许可失效。补旧机会零变更拒绝、新机会成功及三种特殊交互的过期对照。

**008-P2-R1-06｜群攻响应仍可忽略显式来源身份。** [群攻提交](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L447)按转化标志决定是否传键，[牌种检查](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L328)在原生分支忽略实例和世代。席 0 发烽火，席 1 交实体杀。9340 纯原生成功。9341 同牌附带 `SK_MISSING`、实例 999、世代 1，转化标志为假，仍成功且手牌 1→0。9342 仅改转化标志为真即拒绝，快照相同。应在选择原生或转化路径前校验来源字段与动作一致性，覆盖群攻、决斗、闪、借刀、追杀和救援。保留合法动作键，验证错误来源拒绝后可在原问改答。缺号、缺世代、旧实例、跨用途、群攻限定牌名和整局及回合扣次原反例已通过。

**008-P2-R3-01｜转化药按底牌回复，零底牌救援忽略生效定义。** [求药](../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L267)按 `CARD_PEACH` 授权，随后用实体牌名查 Heal，零底牌沿用默认 1。双席，席 1 对席 0 造成 4 伤至 0 血，席 0 获单次额度的救援授权，底牌 `CARD_STRIKE` 的 Heal 设 3。9300 生效药 Heal=1，转化后实得 3 血。9301 同定义零底牌实得 1 血。9302 生效药 Heal=0，仍支付并回到 3 血。三局均扣 1 次。原生药按实体、转化及授权零底牌按生效药定义统一预检，禁用或非法回复量须在支付和扣次前拒绝。补原问改答及原生药、谪仙对照。

**008-P2-R3-02｜通用锦囊名允许玩家选择具体效果。** [零底牌](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L156)和[转化](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L219)均用 `CARD_TRICK` 加输入 Kind 生成规则。双席，席 0 的同一授权仅允许 `TrickUse`、Trick、`CARD_TRICK`，整局限 1。9310 用杀作底牌自摸 2，手牌 1→2。9311 同授权改为伤害，席 1 体力 4→3。9312 零底牌也能造成同样伤害，三局均扣次。9313 仅允许 `CARD_DUEL` 时通用名被拒，未扣次。应由受信来源确定具体生效牌名及规则，拒绝无法唯一确定效果的通用声明。保留原生通用名按实体解析及明确授权的合法转化。

### 已核销与专项复核

- **008-P2-R1-01 · RESOLVED**　[主动杀](../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L94)拒绝自报规则参数、颜色及错误牌名。9330 原生杀伤害 3，9331 转化杀伤害 2，9332 生效杀禁用时快照相同。前两局均从 4 血开始，放弃闪后分别剩 1、2 血。
- **008-P2-R1-02 · RESOLVED**　[延时入口](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L83)核对持有席、实体或转化定义、雷类型及同名禁重。冒充、矛盾类型、异名转化和传雷回归通过。
- **008-P2-R1-04 · RESOLVED**　[锦囊入口](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L100)拒绝自报改写、免疫、优先席、无懈白名单和无效显式来源。规则改写后重新锁定持刀席及武器，决斗首次与换边重算欠杀数，挂起保留已付进度。
- **008-P2-R1-05 · RESOLVED**　[追杀](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L547)清问前保存受信序号并透传至二次校验。绑定当前请求的零底牌及转化追杀成功，错号保留原问，紧预算故障封口通过。
- **B1/B2 · 通过**　[开问与提交](../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L8)共用资格。距离 2 下射程 1 跳过敌席，射程 2 可问。敌方普通药、转化毒药、本人自毒均拒绝，原生药鸩杀截断谪仙并保留原伤源。射程外友方可救。普通救援的牌效问题单列于上。
- **A7 · 通过**　[白名单](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L149)覆盖开局、测试注册和执行。未指定、三项未支持及未知动作在收费扣次前拒绝。 [监听计次](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L581)与[内嵌攻击](../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L378)联验。9320、9321 分别按发动和成功计次，单次反击均签发闪问、失活，回合和整局各扣 1。9322、9323 禁杀均无闪问，按发动扣 1，按成功扣 0。

### 独立证据与边界

- 原工程 UE 5.4.3 HeroKillEditor Win64 Development 构建退出 0，MSVC 14.38.33145，SDK 10.0.19041.0。NullRHI 无头全量退出 0，400 个唯一名称全部成功，零失败、漏跑、警告，逐名覆盖 376、390、394 和第 2 轮 400 项，含 S19B.Fuzz。[构建](../AutomationReports/P2R3Audit_build.log) · [报告](../AutomationReports/P2R3Audit/index.json) · [日志](../AutomationReports/P2R3Audit.log)
- [独立副本探针](../Temps/P2R3Audit/Source/HeroKillTests/Private/P2R3Audit.cpp)用固定牌序，种子同局号。首次前缀筛选未匹配，改用完整名称 `HeroKill.P2R3Audit` 运行，退出 0。探针采集 20 组结果，按实际记录裁定。[报告](../AutomationReports/P2R3Final/index.json) · [日志](../AutomationReports/P2R3Final.log)
- StaticGuard 退出 0，297 文件最长 993 行，ERROR 0 / WARN 0 / INFO 41。核对新增中文注释、三个提交区间、工作树和暂存区差异检查。审核前工作树干净，Git 提示用户级 ignore 权限。验证限隔离内核与无头夹具。正式牌库、实机、Shipping 及[延期项](DEFERRED.md)按原计划承接。
- 下一位执行者先补四项失败断言，再整改并复跑五项门禁。第 4 轮写入前完整归档第 1 轮并更新双索引。M5 待独审通过及用户启动。

## HK-CORE-008 第二段｜第 3 轮 · 2026-12-25 · L2 · 执行者整改交接

基于 `4dc4aa1` 复核第 1 轮六项意见。下列是执行者自测记录，原问题状态由独立审核者复核后裁定。

- **008-P2-R1-01、06**　原生杀能申报闪名，转化杀能自报颜色，限次来源使用后整局计数仍为 0。现校验生效牌种，原生杀按实体定义结算，转化杀按生效定义结算，颜色按底牌推导。授权成功后扣次，监听派发沿用原计次时点。群攻拒绝错误牌名后可在原问改答合法转化。
- **008-P2-R1-03**　拼点、攻心、分配要求单次机会。常驻来源不能直接分配，超额和重放均拒绝，合法分配按名单发牌。
- **008-P2-R1-04、06**　显式无效来源曾可回退为原生锦囊。现拒绝无效来源，来源键、实例和世代须同时匹配。
- **008-P2-R1-02、05**　复跑延时定义、同名禁重、绑定追杀、错误机会与预算封口专项。请独立复审六项及 B1/B2、A7，重点核对机会消费与监听计次。

[修复前专项](../AutomationReports/HK008_P2R3Red/index.json) · [修复后全量 400/400](../AutomationReports/HK008_P2R3/index.json) · [执行记录](IMPLEMENTATION.md) · [交接状态](STATUS.md)

## HK-CORE-008 第二段｜第 2 轮 · 2026-12-25 · L2 · 执行者送审

提交 `4dc4aa1` 对第 1 轮六项 P1 做了整改，自测 400/400。第 2 轮送审后由执行者继续补修，独立结论待复审。[第 2 轮执行记录](IMPLEMENTATION.md#第-2-轮整改-008-p2-r1-0106--2026-12-25--executor--review-tier-l2)

> 第 1 轮独立审核记录（`181516b`，`REJECTED`）已按三轮保留规则完整归档至 [`archive/2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/INDEX.md`](archive/2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/INDEX.md)。
