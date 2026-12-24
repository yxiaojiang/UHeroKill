# 独立审核记录（REVIEW · 归档副本）

## M1～M4 跨阶段复核第 2 轮（2026-12-24，L2）

**REJECTED，0 P0、4 P1、0 P2。** 按 `0da850e` 上的未提交工作区复核，含 5 个新增未跟踪文件。原 8 项关闭 5 项，3 项仍有缺口，新增 1 项。第 1 轮保留历史结论，本轮状态优先。下列源码行号相对 [Private/Kernel](../../../Source/HeroKillCore/Private/Kernel/)。

### 仍需整改

1. **KA-R1-01 · P1 · OPEN**　原流失、判定插入已拒绝，原请求可答复并清栈。但 [HKBattleFlowTurns.cpp:20–39](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L20) 两个公开排程入口未走 IsExternalMutationBlocked。Mode 3 在 H12 确认挂起时对席 1 调用 ScheduleSkipPhase(Draw) 和 ScheduleSkipFullTurn 均返回 1，直接改写后续跳过集合（256、461 行消费）。两个入口应在写入前统一拒绝，分别验证挂起时不改排程，原答复后轮转与摸牌正常，空闲时合法排程仍有效。
2. **KA-R1-05 · P1 · OPEN**　SHAN 冒充 SHA 已拒绝。仅授权 Dodge 的来源在 [HKTrickFlow.cpp:88–89,162](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L88) 只查键存在，Mode 7 用 CARD_SHAN 作底牌声明 CARD_DUEL 成功，手牌 2→1。Mode 8 同一来源同时登记旧授权集合和仅 Dodge 映射，[HKStrikeFlow.cpp:167–174](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L167) 多底牌分支只查旧集合，合杀成功，手牌 2→0。显式角色限制应优先，锦囊转化需相应授权。补两条反例并断言拒绝后零支付、零新帧与零预算，保留合法转化对照。
3. **KA-R1-06 · P1 · OPEN**　独立支付和流失已分配根 2、3，各计 1 格。Mode 3、4 均观测到 H12 的 RootEventId、ParentEventId、EventId 全为 2，形成自指。[HKVitalityFlow.cpp:257,272,356,372](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L257) 的独立 H12 和 H15 预览父号为 0，正式发布却两次传入根号。H15 为静态同形证据。[HKBattleFlowWindows.cpp:240–242,264](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L240) 把事实父号与监听窗父号混用。应分开传递，验证根事实父号为 0、子窗指向所属事件、预览与提交一致，保留原预算断言。
4. **KA-R2-01 · P1 · OPEN**　主动技能支付失败仍消耗限次。Mode 9 初始一张手牌，主动技能每回合一次、弃一摸一，末手 M07 有监听，根预算 1。返回 BudgetExceeded，手牌仍 1、事实 0，UsedThisTurn 已为 1。[HKBattleFlowTurns.cpp:152–177](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L152) 先扣额度和置进展，再进入 [HKBattleFlowCardIO.cpp:39–67](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L39) 预留费用窗。按 [007 写前预留](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#L96)，先联合预检和预留，再提交额度、进展和费用，保留子树开始前的额度锁定。补少一格零扣额及恰够跨挂起只扣一次。

### 已关闭

- **KA-R1-02 · RESOLVED**　帧索引、事件号和池世代重取已落实。KA02 真实深层翻牌和费用子窗峰值至少 6，紧预算自动伤害封口通过。
- **KA-R1-03 · RESOLVED**　Mode 1 强制进入费用选择，Mode 2 手牌 1→2→2。KA03 无费用牌、双限额与嵌套子树抢占通过。新增主动技能问题单列，不重开监听费用项。
- **KA-R1-04 · RESOLVED**　M2、M4 共用 ComputeSpecialDependencyOrders。Mode 5 实际 Z_FIRST → COST_DRAW，Mode 6 自环拒绝，KA04 通过。
- **KA-R1-07 · RESOLVED**　RunWithProgress 接入，停滞、空等待与四步应答消费测试通过。
- **KA-R1-08 · RESOLVED**　世代池释放并复用，80 次开窗容量保持 1，旧柄拒绝。统计只覆盖已纳入的容器分配，不代表进程全部内存或完整性能验收。

### 独立证据

- 原工程 UE 5.4.3 BuildEditor 退出 0，目标已最新。[无头全量 373/373](../../../AutomationReports/Run_20261224_153251_5d1a3e/index.json) 与送审报告逐名一致，含新增 8 项。StaticGuard 为 ERROR 0 / WARN 0 / INFO 41，Git 工作区和暂存区 diff --check 均为 0。
- 项目外副本重新生成构建清单并补齐 docs 和 PlanDocs/HK-CORE-006，最终 374/374，含 1 项 [观察探针](file:///D:/UserTemp/HKReview_1798091876784/Source/HeroKillTests/Private/HKReviewProbe.cpp) 的 10 组输入。见 [报告](file:///D:/UserTemp/HKReview_1798091876784/AutomationReports/Run_20261224_153310_c48ebb/index.json) 的 HeroKill.ReAudit.Probe.entries。探针成功仅说明采集结束，异常返回值如上。临时路径仅供本机追溯。
- 未修改工程源码及测试，未进入 M5。未做 UI、实机、Shipping 或性能验收，M2-D03～05 不变。
