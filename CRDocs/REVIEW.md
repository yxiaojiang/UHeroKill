# 独立审核记录（REVIEW）

## HK-CORE-008 第二段｜第 3 轮 · 2026-12-25 · L2 · 执行者整改交接

基于 `4dc4aa1` 复核第 1 轮六项意见。下列是执行者自测记录，原问题状态由独立审核者复核后裁定。

- **008-P2-R1-01、06**　原生杀能申报闪名，转化杀能自报颜色，限次来源使用后整局计数仍为 0。现校验生效牌种，原生杀按实体定义结算，转化杀按生效定义结算，颜色按底牌推导。授权成功后扣次，监听派发沿用原计次时点。群攻拒绝错误牌名后可在原问改答合法转化。
- **008-P2-R1-03**　拼点、攻心、分配要求单次机会。常驻来源不能直接分配，超额和重放均拒绝，合法分配按名单发牌。
- **008-P2-R1-04、06**　显式无效来源曾可回退为原生锦囊。现拒绝无效来源，来源键、实例和世代须同时匹配。
- **008-P2-R1-02、05**　复跑延时定义、同名禁重、绑定追杀、错误机会与预算封口专项。请独立复审六项及 B1/B2、A7，重点核对机会消费与监听计次。

[修复前专项](../AutomationReports/HK008_P2R3Red/index.json) · [修复后全量 400/400](../AutomationReports/HK008_P2R3/index.json) · [执行记录](IMPLEMENTATION.md) · [交接状态](STATUS.md)

## HK-CORE-008 第二段｜第 2 轮 · 2026-12-25 · L2 · 执行者送审

提交 `4dc4aa1` 对第 1 轮六项 P1 做了整改，自测 400/400。第 2 轮送审后由执行者继续补修，独立结论待复审。[第 2 轮执行记录](IMPLEMENTATION.md#第-2-轮整改-008-p2-r1-0106--2026-12-25--executor--review-tier-l2)

## HK-CORE-008 第二段｜第 1 轮 · 2026-12-25 · L2 · REJECTED

分支 `codex/architecture-eval`，送审提交 `181516b`。本轮差异 `bce0009..181516b`，累计差异 `e0ae566..181516b`。结合[第一段终审](archive/2026-12-25_HK-CORE-008_第一段A1至A5与B5第1至2轮整改与终审通过审核/INDEX.md)核对两段调用链和夹具迁移。按[定稿 A6](../PlanDocs/HK-CORE-008/PROPOSAL.md#L87)和[补充 S4](../PlanDocs/HK-CORE-008/SUPPLEMENT.md#L40)，P0 0 项，P1 6 项，P2 0 项。问题均限隔离内核的玩家意图契约。

### 需整改

**008-P2-R1-01｜P1 · OPEN · 主动杀可自报距离、强命和欠闪数。** [入口](../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L85)限制了用途和基础伤害，第 204 行仍用输入决定是否测距。[目标初始化](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L38)和[防御分支](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L227)直接采用输入。四席无装备无技能，席 0 手牌杀，席 1 手牌闪。种子 9000 攻席 2 超距拒绝，9001 加 bIgnoreDistance 后杀已支付并签问。9002 攻席 1 正常问闪，9003 加 bForceHitByCard 后跳过询问，席 1 从 4 血降至 3。9007 指定 RequiredDodgeCount=5，交一闪后仍问。由规则推导这些参数及三板斧、强命加伤、追杀、防伤和响应白名单，将受控构造移至测试边界，保留合法技能的正向断言。

**008-P2-R1-02｜P1 · OPEN · 无授权手牌可冒充延时牌。** [放置入口](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L54)仅在显式传来源时验证转化，随后照录 EffectiveCardId 和 bIsThunder。9004 和 9008 均用席 0 的 CARD_STRIKE，无来源，分别作为画地和雷放入席 1 判定区，手牌 1→0，判定区 0→1。原生按实体定义确定生效名与类型，转化按授权确定，两者都拒绝矛盾类型。把 [CARD_X 布场](../Source/HeroKillTests/Private/HeroKill008Test.cpp#L79)迁至受限构造或显式定义，复跑传雷、画地及同名禁重。

**008-P2-R1-03｜P1 · OPEN · 特殊交互缺少发动机会。** [特殊交互入口](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L36)只验目标牌位置或接收席存活，[分配循环](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L232)按名单逐张发牌。9005 无技能席直接提交 DirectAssignDraw 和 [0,0,0]，手牌从 1 增至 4。9006 指定席 1 的真实暗手牌发起攻心，席 1 手牌归零，结算区增加一张并签问。须由受信规则生成机会、封存牌和可分配数量，玩家只提交当前窗口允许的选择。补无机会、猜中真实牌号、超额名单及合法攻心与分配对照。

**008-P2-R1-04｜P1 · OPEN · 锦囊可在预检后自改目标。** [目标检查](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L288)校验原目标后，第 323 行直接接受 RewriteTargetFromSeat/ToSeat。[伤害结算](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L173)按改写结果扣血。双席无技能，席 0 使用 CARD_DEMO_TRICK_DAMAGE 指定席 1。9100 结算体力 4/3，9101 自报 1→0 后为 3/4。改写、免疫、五谷优先和无懈白名单应由规则生成。同步验证 [无懈白名单](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L10)不能由玩家替换原生资格。保留合法改写和借刀重新锁定对照。

**008-P2-R1-05｜P1 · OPEN · 合法绑定本次请求的追杀被误拒。** [追杀应答](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L573)初验后在第 586 行清问，第 591 行重入攻击，[二次校验](../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L146)取到机会号 0。9102/9103 在交闪后用受限夹具注册 FollowupSlash 零底牌来源，实例与世代均传入。请求号同为 2，未绑定时成功，绑定 2 时失败，原问仍开放。准备与提交全程保留同一受信机会，验零底牌、转化、错误号、重放和预算失败，避免放宽校验。

**008-P2-R1-06｜P1 · OPEN · 来源身份与用途仍有回退路径。** 静态调用链证据。[来源匹配](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L224)对世代 0 跳过比较，实例号 0 时按键遍历并选首个匹配项。[旧角色表转换](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L150)把一个 Strike 角色同时授权为主动、借刀和响应，缺少逐用途依据。[群攻响应](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L446)传空生效名，跳过第 244 行的牌名限制。玩家提交须绑定具体实例、世代及机会，禁止同名替补和隐式扩权，群攻按规则传入实际所需牌名。补同键旧实例失活再注册、缺号或缺世代、只授权借刀却主动出杀、限定牌名不符的反例，并保留授权正例。

以上各项先补失败断言。可重试拒绝须比较牌区、体力、来源及限次、三条随机流、预算、事件号与请求，原问可合法改答。保留已有测试名及有效断言。

### 复核证据与边界

- 原工程 UE 5.4.3 HeroKillEditor Win64 Development 构建退出 0。UnrealEditor-Cmd 使用 NullRHI、NoZenLocalFallback，执行 `Automation RunTests StartsWith:HeroKill;Quit`，退出 0。394 个唯一名称全部成功，0 失败、漏跑、警告。逐名覆盖历史 376 和第一段 390，含 S19B.Fuzz 和第二段四项。[构建](../AutomationReports/P2Review_build.log) · [全量](../AutomationReports/P2Review/index.json) · [日志](../AutomationReports/P2Review.log)
- 独立副本运行[采集探针](../Temps/P2Audit/Source/HeroKillTests/Private/P2Audit.cpp)。Intent 和 Opportunity 均运行完成，按记录值判定行为。首次无中生有改写对照手牌数相同，后改用伤害锦囊直接核对扣血席位。01～03 见[首次报告](../AutomationReports/P2ReviewProbe/index.json)，04～05 见[伤害和追杀报告](../AutomationReports/P2ReviewTarget/index.json)。06 仅做代码追踪。
- 核对[求药开问与提交](../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L8)、[决斗换边](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L359)和[动作白名单](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L149)。射程、阵营、本人禁毒、原生药、伤源保留、双杀换边及监听注册拒绝专项通过。B1/B2、A7 本轮未发现独立阻断项。
- StaticGuard 退出 0，ERROR 0 / WARN 0 / INFO 40。两区间、工作树及暂存区 diff --check 通过。审核前工作树干净，Git 提示用户级 ignore 权限。正式牌库、实机、Shipping、M5 和[延期项](DEFERRED.md)按原计划承接。下一位执行者整改后交第二段第 2 轮独立复审。
