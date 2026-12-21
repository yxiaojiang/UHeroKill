# 独立审核记录（REVIEW）

## Step 28B 第 9 轮 · 2026-12-21 · L2 · APPROVED

仅复核 S28B-R1-08 及第 8 轮三个反例。08 改为 RESOLVED，01～08 全部 RESOLVED，P0 0 项、P1 0 项，无新增 P2。依据 [004 统一响应](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L49) 与 [28B 单步验收](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L117)，攻防与决斗响应已由 Core 按窗口和底牌数核实来源，结算只消费预检确认的分类。以下路径相对 Source/HeroKillCore/Private。

### S28B-R1-08 · RESOLVED

[独立探针](../../../AutomationReports/Run_20261221_195152_c433fb/index.json) 照搬 HeroKillS28BRound2FixesTest.cpp 的 MakeReq，在原 28401～28403 三局复现，另加 28414 局。S28B 专项连同探针共 21 项通过，探针 16 次拒绝均命中预期分支，每次拒绝后断言原序号、请求类型、响应席、1 号手牌、摸牌堆、弃牌堆、防具槽、LastUsageMode、LastStrikeRole、1 号体力全部不变，牌区守恒。

1. **原生闪与决斗原生杀不再被错记为转化。** 28402 局原生 CARD_DODGE 携带 SKILL_R2_DRAWCONV 被拒，改用 Respond 标签或携带产出闪的 SKILL_R2_DODGECONV 同样被拒，原序号清零来源后重试成功，记为 Respond。28403 局先拒 SKILL_R2_DRAWCONV 转化，再拒原生杀携带该来源，Respond 标签、原生杀携带 SKILL_R2_SPEAR、SPEAR 单底牌和 Imitate 也都被拒，原序号原生重试成功，记为 Respond 并轮到 0 号。Events/HeroKillDecisionPrecheck.cpp:145–149、525–529 让原生有牌分支拒绝任何非零来源。Events/HeroKillEventResumeRouter.cpp:361–367 把预检确认值写回 Normalized.UsageMode。Effects/HeroKillStrikePlay.cpp:718–720 和 Effects/HeroKillTrickModes.cpp:126–128 只写入该值，已删除按来源效果重推的逻辑。
2. **零底牌防具先查模式。** 28401 局绑定 SKILL_R2_ARMOR 后，提交 Cost、Imitate、Convert 均被拒，无来源和冒用 SKILL_R2_DODGECONV 也被拒。之后同序号合法提交成功，记为 Respond，说明防具机会未被消耗。Events/HeroKillDecisionPrecheck.cpp:75–89 把模式检查放在零底牌分支之前，零底牌另拒 Convert，116 行固定确认为 Respond。
3. **真转化和双底牌响应保留。** 送审用例覆盖 SKILL_R8_DODGECONV 转化防御与 SPEAR 双底牌决斗出杀，均记为 Convert。探针在 28414 局另行复现 SPEAR 双底牌，结果为 Convert 且守恒。

静态核对 ValidateDecision 只有 TrySubmitResponse 一个调用方，Normalize 不改写模式与来源。StrikeDefend 和 DuelRespond 的续体只经该路由进入，生产代码无处构造带来源的响应，收紧不影响正常路径。

### 独立证据与边界

- 核对 main HEAD 3f91832、工作区差异、第 6 轮归档及两个索引。`git diff --check` 工作区与缓存区均退出 0。
- 带探针 BuildEditor 退出 0。删除探针后重建退出 0，StaticGuard 退出 0，210 个文件，最长 993 行，ERROR 0 / WARN 0 / INFO 38。Source 改动项恢复为送审时的 54 项。
- [独立全量](../../../AutomationReports/Run_20261221_195234_6cc6bb/index.json) 退出 0，174/174，失败及漏跑 0。名称集与 [送审](../../../AutomationReports/Run_20261221_194344_b750d5/index.json) 逐项一致，含 S28B 20 项和 S19B Fuzz，不含探针。
- 非阻塞备注：Events/HeroKillDecisionPrecheck.cpp:517、541 的决斗杀类白名单仅在 StrikeCardIds 非空时生效。目前 TryBeginDuel 只由测试访问器调用，Step 29 正式接线时须传入非空杀类名单。防具机会未被消耗由同序号合法重试间接证明，未直接断言内部标志。第 8 轮列出的非零来源无懈、顺牵、即时判定等分支仍以静态核对为主。
- 报告仅本机可用，限 Windows Editor 无头与纯内存夹具，未验 UI、正式 106 牌、39 英雄或发布包。APPROVED 只覆盖 Step 28B 本步范围。暂不进入 Step 29。切换任务前，先把 Step 28B 第 7～9 轮活动记录归档并更新索引。

## Step 28B 第 8 轮 · 2026-12-21 · L2 · REJECTED

仅复核 S28B-R1-08。01～07 保持 RESOLVED，P0 0 项，P1 OPEN 1 项，无新增 P2。第 7 轮两个原始反例已通过。依据 [004 统一响应](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L49) 和 [28B 单步验收](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L117)，攻防和决斗仍可绕开来源核实。以下路径相对 Source/HeroKillCore/Private。

### S28B-R1-08 · OPEN

[独立探针](../../../AutomationReports/Run_20261221_191723_1826f2/index.json) 复用 HeroKillS28BRound2FixesTest.cpp:231–273 的三局。送审 173 项均过，新增 HeroKill.S28B.Review8.Probe 一项失败，3 条断言失败，进程退出 255。

1. **原生闪和决斗杀均可被错记为转化。** 28402 局用 CARD_DODGE 防御，28403 局先确认 SKILL_R2_DRAWCONV 转化决斗杀被拒，再在原请求用 CARD_STRIKE 响应。两局均传 Native，来源填 1 号的 SKILL_R2_DRAWCONV。两次都提交成功，LastUsageMode 均变成 Convert。Events/HeroKillDecisionPrecheck.cpp:105–149、471–514 只在 Convert 分支核来源，原生分支放过了冲突实例。Effects/HeroKillStrikePlay.cpp:718–737 和 Effects/HeroKillTrickModes.cpp:126–145 又按该实例效果重推分类。实测证明分类错误，未据此推断额外摸牌。
2. **零底牌防具绕过非法模式检查。** 28401 局装备 CARD_ARMOR，以绑定的 SKILL_R2_ARMOR 提交无底牌 Defend，UsageMode 改为 Cost，实际返回成功。Events/HeroKillDecisionPrecheck.cpp:75–105 在模式检查前已返回 true，Imitate 同样可达此分支（静态判断）。

整改时按窗口和底牌数量核实模式与来源，结算仅消费预检确认的分类。原生有牌响应拒绝冲突来源，防具保留合法绑定来源并前置模式检查。固化上述三例，断言拒绝后原序号、牌区、观察态及防具机会不变，同请求合法重试成功，保留真转化与双底牌响应。

### 已通过部分与证据边界

- 核对 main HEAD 3f91832、工作区差异及第 5 轮归档与索引。HeroKillS28BRound7FixesTest.cpp 两项实际执行，无来源 Convert 无懈拒绝后同序号原生补摸一次，主动杀、药及延时牌覆盖旧记录，过拆、决斗、借刀、五谷发动时妙计补摸及自用牌仿用他席拒绝均通过。
- 静态核对普通及延时无懈共用非零来源拒绝，结算传 Native。选牌锦囊共用过拆／顺牵结清记录，即时判定在翻牌前触发妙计、结束后记牌，转化杀记录生效牌名。转化观察态写入已后移到概率预检与锁牌之后，仿用目标数量及存活检查先于扣费。新增两项未直接断言非零来源无懈、顺牵、即时判定、选牌完成后的记录或转化概率失败观察态，不能将 173/173 解读为这些分支全部实测。
- StaticGuard 退出 0，209 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 38。UE 5.4.3 BuildEditor 退出 0。[送审](../../../AutomationReports/Run_20261221_190724_d60e2a/index.json) 与 [独立全量](../../../AutomationReports/Run_20261221_191548_3ba739/index.json) 均为 173 个唯一用例，名称集一致，成功 173、失败及漏跑 0，含 S28B 19 项和 S19B Fuzz。
- 移除探针并重建后，[首次全量](../../../AutomationReports/Run_20261221_191821_216b44/index.json) 172/173，仅 S19B 构建面板 Host 校验报 WinError 10053，未归因于本步。[原样重跑](../../../AutomationReports/Run_20261221_191855_7ac6bd/index.json) 退出 0，173/173，名称集一致。报告仅本机可用，限 Windows Editor 无头与内存夹具，未验 UI、正式牌库及英雄或发布包。
- 第 9 轮写入前归档第 6 轮并更新两个索引，仅整改 08 后送 L2。暂不进入 Step 29。

## Step 28B 第 7 轮 · 2026-12-21 · L2 · REJECTED

01～07 保持 RESOLVED，P0 0 项，P1 OPEN 仅 S28B-R1-08。第 6 轮三个反例均已通过。以下两例复用 HeroKillS28BRound6FixesTest.cpp 的 MakeReq，代码路径相对 Source/HeroKillCore/Private。

### S28B-R1-08 · OPEN

1. **原生无懈可用无来源的 Convert 标签跳过妙计。** MakeReq(28971,1,true,true)，0 出 CARD_DRAW，响应者用手中 CARD_NULLIFY，未提供 SourceInstanceId，仅将 UsageMode 设为 Convert。提交成功，手牌从 4 降到 3。Events/HeroKillDecisionPrecheck.cpp:210–246 未核实该来源，Effects/HeroKillTrickPlay.cpp:400–401 将响应自报模式传给 Skills/HeroKillSkillInteraction.cpp:572–591，导致排除妙计。依 [004](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L49) 和 [B413～416](../../../.claude/contexts/requirements-2026-12-18.md#L371)，由 Core 判定来源。非法组合应在支付前无副作用拒绝，或按原生处理并恰好补摸一张。同步检查 Effects/HeroKillDelayedPlay.cpp:478–479 的同类传参，延时路径仅静态检查。
2. **主动杀结清后仍可仿用更早的锦囊。** MakeReq(28972,1,false,true)，0 出 CARD_DRAW，再对 1 出 CARD_STRIKE，1 Pass，已无请求。LastActivePlayCardId 仍是 CARD_DRAW，0 用 CARD_PEACH 向自身提交 SKILL_R6_IMITATE 成功，手牌净增加。Effects/HeroKillStrikePlay.cpp 未更新最近记录，Skills/HeroKillSkillExecutor.cpp:106–138、212 消费了旧值。依 [B203～B206](../../../.claude/contexts/requirements-2026-12-18.md#L241)，主动牌结清应更新最近记录，响应不覆盖。补测主动杀等非锦囊结清，若最近牌暂不支持仿用，应在扣费前拒绝，不能回溯旧锦囊。

### 已通过部分与独立证据

- 已核对 main HEAD 3f91832 工作区及未跟踪实现、第 4 轮归档和索引。正常原生无懈触发响应者妙计、仿用独立询问与一次支付、转化直结及挂起恢复后保留生效牌名均通过。
- StaticGuard 退出 0，208 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 38。UE 5.4.3 BuildEditor 退出 0。[独立全量](../../../AutomationReports/Run_20261221_183534_30e330/index.json) 171/171。[独立专项](../../../AutomationReports/Run_20261221_183659_ba3408/index.json) 送审 S28B 17 项通过，新增 Review7.Probe 一项失败，含上述 3 条失败断言，两局牌区守恒通过。
- 移除临时探针并重建后，[最终全量](../../../AutomationReports/Run_20261221_183747_8246f7/index.json) 退出 0，171/171，名称集与送审一致，含 S19B Fuzz。报告仅本机可用。限 Windows Editor 无头及内存夹具，未验 UI、正式数据或发布包。
- 第 8 轮写入前归档第 5 轮并更新两个索引，仅整改 08，固化两个反例后送 L2。暂不进入 Step 29。

Step 28B 第 6 轮 `L2` 独立复审 `REJECTED` 已归档至 [`archive/2026-12-21_Step28B_第6轮整改与独立复审审核/REVIEW.md`](../2026-12-21_Step28B_第6轮整改与独立复审审核/REVIEW.md)。

Step 28B 第 5 轮 `L2` 独立复审 `REJECTED` 已归档至 [`archive/2026-12-21_Step28B_第5轮整改与独立复审审核/REVIEW.md`](../2026-12-21_Step28B_第5轮整改与独立复审审核/REVIEW.md)。

Step 28B 第 4 轮 `L2` 独立复审 `REJECTED` 已归档至 [`archive/2026-12-21_Step28B_第4轮整改与独立复审审核/REVIEW.md`](../2026-12-21_Step28B_第4轮整改与独立复审审核/REVIEW.md)。

Step 28B 第 3 轮 `L2` 独立复审 `REJECTED` 已归档至 [`archive/2026-12-21_Step28B_第3轮整改与独立复审审核/REVIEW.md`](../2026-12-21_Step28B_第3轮整改与独立复审审核/REVIEW.md)。

Step 28B 第 2 轮 `L2` 独立复审 `REJECTED` 已归档至 [`archive/2026-12-21_Step28B_第2轮整改与独立复审审核/REVIEW.md`](../2026-12-21_Step28B_第2轮整改与独立复审审核/REVIEW.md)。

Step 28B 第 1 轮 `L2` 独立审核 `REJECTED` 已归档至 [`archive/2026-12-21_Step28B_第1轮支付预检统一响应与观察者视图审核/REVIEW.md`](../2026-12-21_Step28B_第1轮支付预检统一响应与观察者视图审核/REVIEW.md)。

上一任务静态红线检查第 1 轮 `L1` 独立审核 `APPROVED` 已归档至 [`archive/2026-12-21_静态红线检查与注释计划上下文收口审核/REVIEW.md`](../2026-12-21_静态红线检查与注释计划上下文收口审核/REVIEW.md)。
