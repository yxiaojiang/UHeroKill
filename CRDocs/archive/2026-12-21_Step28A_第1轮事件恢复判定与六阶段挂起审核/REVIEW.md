# Step 28A 第 1 轮独立审核记录（2026-12-21｜归档）

> 本文件自活动区 `CRDocs/REVIEW.md` 完整移出归档，相对路径已按归档层级调整；结论、问题 ID 与证据边界未作任何改动。

## Step 28A 第 1 轮独立审核（2026-12-21 · L2）

**REJECTED**。基线 `main@a5cf980`，审查工作树含 17 个跟踪源码差异与 7 个新增源码文件。P0 为 0，P1 为 7 项 OPEN，P2 为 0。依据[验收清单](../../../.claude/Plan.md#L262)、[004 定稿](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L27)与[玩法纪要](../../../.claude/contexts/requirements-2026-12-18.md)。下列行号对应送审工作树。

### P1 · OPEN

1. **S28A-R1-01　父窗口丢失与栈顶恢复不完整。** 探针在 0 对 2 的决斗等待出杀时压入 2 对 0 的攻击，0 放弃防御后原决斗请求为空。[攻击](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L153)及[判定](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L274)关闭任意父请求，仅给防御设置重开标志。[路由](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L52)只对阶段检查游标非负，锦囊仅识别借刀与等待伤害，未匹配也返回成功。阶段恢复还会在未选择时直接推进（DelayedPlay:783–836）。EventStack:475–498 未核对 WaitingChildEventId，DamagePlay:65–83 和 SkillDamageAndPhaseHooks:187–199 仍靠全局标志兜底。依帧种类、事件号与下一游标保存并恢复询问、费用和子结果，重签序号，禁止静默吞帧。不支持的嵌套须在让位前拒绝。补真实反击回原伤害窗口再补刀、求药前打断及阶段子事件回返，验证只推进一次。
2. **S28A-R1-02　整笔转伤救回后残栈。** 三席 0、1 同阵营，0 对 2 的 4 点伤害转给 1，0 让过，1 给药回到 1 血，栈深仍为 1。[ResumeActiveDamage](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L609) 在 Apply 前清空活动续体，挂起后路由第 115–126 行无法匹配原 Damage 帧。保留已扣血等待收尾的状态，救回、死亡或后置技能结束后只弹一次，核验来源、栈空、可继续行动及 B132 移交。
3. **S28A-R1-03　攻击目标链和重算缺失。** 探针实测 2→1→2 可回传。[TryTransferTarget](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L82) 只覆盖 DefenderSeat，未保存有序目标项、当前项及已历链。重算只有无视防具与防具存在性，强命只清零，缺少豹头、精准独立求值。用隔离规则覆盖 B222/B273 两方向相反结果、同席两项各结一次、拒绝回传且不改变请求。恢复前重验存活，覆盖 B76、B289 和终局优先。
4. **S28A-R1-04　决斗双响应只在首轮有效。** [TrickModes:88–138](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp#L88) 将剩余数固定重置成 1。探针配置发起方需 1、目标需 2，按 2、2、0、2 出杀后竟轮到 0。分别保存双方每轮需求和本轮余数，补双向多轮、半途放弃与费用次数断言，符合 B277～282。
5. **S28A-R1-05　无懈反制链提前结束。** 静查 [TrickPlay:308–338](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L308) 仅在来源和当前目标之间轮换。[DelayedPlay:232–248、279–299、411–437](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L411) 只走一遍名单，末席出无懈后前席没有反制机会。[预检](../../../Source/HeroKillCore/Private/Events/HeroKillDecisionPrecheck.cpp#L115) 对延时绕过牌种校验，任意手牌均能抵消。按目标保存层次，每次出牌重开合法反制轮，整轮放弃才按奇偶结算。补第三席、末席出牌、错牌零消费、跨目标层数归零和延时先无懈后取消。
6. **S28A-R1-06　取消封锁没有生效，改判候选跨帧污染。** 探针取消座位 0 技能 S 后，同回合可再次启动 S。[Judgment:236–331、413–426、508–519](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L236) 写入封锁集合但启动不查，忽略 ModifyEligibleSeats 入参，改读全局配置。[测试入口](../../../Source/HeroKillCore/Private/Battle/HeroKillBattleTestAccessor.cpp#L574) 预写全局掩盖问题。按持有者和独立来源落实 B191，回合末解除。候选和已用来源随判定帧保存，嵌套后不串席，不用座位替代来源。补防御中改判、装备离区、无牌续防和同一机会禁重判。
7. **S28A-R1-07　雷回错席并截断其他延时牌。** 探针在 1 先放 OTHER 再放雷，0、2 也有雷，雷的 OriginSeat 为 0。1 判失败后 0 有两雷，1 的 OTHER 未结。[DelayedPlay:490–568](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L490) 无人可接时直接回初始席并丢弃剩余队列。按[手捧雷特例](../../../.claude/contexts/requirements-2026-12-18.md#L413)回当前持有者，防止本阶段重复判雷，继续其他牌。另 [Dispatcher:436–442](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L436) 未填 CardName，绕过 TryPlace 空名禁重检查。统一生效牌名，补正常入口禁重、取消原位保序、多牌挂起、无牌传递和救回已取不再移牌。

### 证据与范围

- [送审](../../../AutomationReports/Run_20261221_102345_c03ede/index.json)与[独立复跑](../../../AutomationReports/Run_20261221_102611_0de0b2/index.json)均 148/148，逐名对比等于 Step 28 的 145 项加 3 项 S28A，含七人贯通和 S19B Fuzz。失败、警告成功、漏跑、进行中均为 0。UE 5.4.3，Tools/Scripts 下 BuildEditor.bat 增量检查和 RunHeadlessTests.bat 均退出 0。
- [独立探针](../../../AutomationReports/Review28A_1029/index.json)复用 S28A 三席夹具，单个测试内 7 个场景，6 个场景共 7 条失败断言，退出 255。防具取消后原请求和子请求重放均被拒，恢复后交闪保持 4 血且栈空。首次试跑求药席次有误，已按 0 先让过修正，仅采用修正后证据。
- [原测试](../../../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L232)验证了嵌套两次扣血、偶数层生效、改判旧牌即弃和最终花色、救回取雷、摸牌替代、弃后窗口与跳回合到期。但第 258 行比较的是转移前序号，应另存让位前和子请求序号并验证重放。第 321 行仅 1 对 1，第 403 行选放弃，第 581 行 Swap 只断言摸 1。整改须把上述反例及跨挂起预算、父目标与费用一次性、阶段不重复摸弃纳入 S28A。
- 临时探针源码已移除。首次增量构建仍含旧探针，排除该次混合报告。以 -NoUBTMakefiles 重链退出 0，恢复同一 148 项集合。[重链后全量](../../../AutomationReports/Run_20261221_102959_2f4808/index.json) 147/148，唯一失败 S19B.Tools.BuildPanelLocalHostGuard 报 WinError 10053，未改代码[再次全量](../../../AutomationReports/Run_20261221_103111_a6c0c6/index.json) 148/148，退出 0。此项未改，未确认根因，不归入 28A 业务缺陷。
- Git 双差异检查通过。手写源码按 h/cpp/cs/py/bat 排除外部 bundle.py 共 182 个，另有 1 个 HTML，源码最长 992 行。仅限本机 Windows Editor 无头与内存夹具，未改业务代码，未验正式内容、UI 或发布包。28B 的通用支付、载荷与脱敏不纳入本轮。

### 下一步

执行者按以上稳定 ID 整改并补回归，更新 IMPLEMENTATION.md 与 STATUS.md 后交第 2 轮独立复审。保留本轮结论，不进入 28B。
