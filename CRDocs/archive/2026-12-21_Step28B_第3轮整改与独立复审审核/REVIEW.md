# 独立审核记录（REVIEW）

## Step 28B 第 3 轮 · 2026-12-21 · L2 · REJECTED

按 [004 的 28B 契约](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L46) 与 [单步验收](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L117) 复核。上轮 5 个具体反例已通过，另有 4 个场景复现错误。P0 0 项，P1 OPEN 3 项（02、06、08），累计 RESOLVED 5 项（01、03、04、05、07）。以下源码行号相对 Source/HeroKillCore/Private，测试行号指 HeroKillS28BRound2FixesTest.cpp。

### P1 · OPEN

- **S28B-R1-02 · 判定失败被算成成功。** 实测用 MakeReq 全黑桃牌堆，座位 1 装合法防具，响应杀并放行翻牌。判定失败计数为 1，却未恢复 StrikeDefend。Events/HeroKillEventResumeRouter.cpp:127–132 取出 ChildOutcome 后清零帧字段，:195 重读已清零的 LastChildOutcome，按成功增加防御次数。改用本次子结果。复验判黑、取消、无牌不计闪，同一机会不可重判，交闪后新机会可判，以及双闪混用。送审测试 :246 只断言判定启动。
- **S28B-R1-02 · 转化未重验底牌限制。** 实测令 SKILL_R2_DODGECONV 要求黑色，红桃仍成功转闪。Skills/HeroKillVirtualCardConvert.cpp:324–396 只核对张数、区域和归属，遗漏主动路径 :162–228 的颜色、有效花色和类别限制。共用底牌约束，保持响应独立于主动出杀次数和距离。补非法拒绝后原序号重试。已确认绑定防具校验、普通转闪、决斗白名单与双底牌批量移牌修复。
- **S28B-R1-06 · 双堆耗尽时舍身导致对局内部故障。** 跨回收已通过。实测将摸牌堆全部移到座位 2 手牌，弃牌堆为空。座位 0 掉 1 血调用 TryBeginSheshen，仍收到空分配请求，Assign 指向存活座位 1 后 IsInternalFaulted 为真。Skills/HeroKillSkillInteraction.cpp:181–186、:421–438 把零张成功摸牌变成空移牌批次，Decks/HeroKillCardZoneManager.cpp:206 明确拒绝。零张时直接结束并恢复父流程，部分摸到时只分配实际张数，断言无挂起、无故障及守恒。
- **S28B-R1-08 · 驭人弃空漏触发强运。** [B399～B402](../../../.claude/contexts/requirements-2026-12-18.md#L359) 要求先强运摸 2，再驭人等量摸牌。实测带强运的座位 0 以 YuRenDiscard 整批弃空，手牌实际 0，预期 2。Decks/HeroKillHandEmptyFacts.cpp:37 将该原因直接排除。测试 :512–521 只弃一张且断言应排除。改为实测整批清空触发恰好一次，并分别验图强、蝶魂不重复派发。
- **S28B-R1-08 · 交接仍高估覆盖。** ① :91–93 的 CARD_WOLF 仅提供射程，:500 只选 1 人，未经过 HeroKillCardPlayDispatcher.cpp:142 的多目标效果。应真实使用 EFF_STAT_EMPTY_HAND_MULTI 并验证强运后仍结算多个锁定目标。② :446–452 仍手动补 ForcedDodge，应固定牌顶并使用强运摸到的牌。③ :527–532 的 B414 只出杀交闪，没有原生非延时锦囊、奸雄仿用和普通转化的对照。Effects/HeroKillTrickModes.cpp:115–118 直接采信响应的 Imitate 标签。支付体力亦无分类证据。按 004 用隔离夹具覆盖来源与实际触发结果，不能以正式英雄未接入免除本步验证。

### RESOLVED 与证据

- **S28B-R1-05**　真人诀别计数为 1、终局不移牌，转化药鸩杀被拒。送审测试 :315–328 从鸩杀席 2 起问，条件分支跳过先回复。独立探针改为 1 号先手，1 血受 2 伤，放弃诀别后用药从 −1 回到 0，放弃续救，2 号鸩杀，已确认死亡且不再询问。请按此修正送审测试以免回归，归入 08。
- main HEAD 3f91832，检查工作区 diff、未跟踪实现与测试。UE 5.4.3 BuildEditor 退出 0，StaticGuard 退出 0，204 文件、最长 993 行、ERROR 0 / WARN 0 / INFO 37。[独立首跑](../../../AutomationReports/Run_20261221_155645_af7b97/index.json) 164/164。[独立扩展探针](../../../AutomationReports/Run_20261221_155915_e3372b/index.json) 原 164 项全绿，附加 1 项探针内 5 条检查失败，涉及上述 4 个场景。报告仅本机可用。
- 移除临时探针并重建后，[最终全量](../../../AutomationReports/Run_20261221_160012_58898c/index.json) 退出 0，164/164，失败与漏跑均 0，名称集与送审一致，含 10 项 S28B 和 S19B Fuzz。工作区及缓存区 diff --check 均通过。仅本机 Windows Editor 无头与纯内存夹具，未验 UI、正式数据、发布包。未改业务代码。
- 第 4 轮写入前先按 README 归档第 1 轮并登记两个索引。仅整改 S28B-R1-02、06、08，补回归和交接证据，保持 Step 29 未开始。
