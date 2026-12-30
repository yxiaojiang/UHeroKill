# 独立审核记录归档：HK-CORE-012 第 1 轮（切片 2A 初审）

## HK-CORE-012 第 1 轮（切片 2A：统一异步摸牌 `D04` 核心承载、正常摸二/无中与原例 `56`｜2026-12-30｜`Review Tier: L2`）

- **结论**：**`REJECTED`（1 项 P0 + 2 项 P1 为 `OPEN`，须整改并通过复审后再进入 2B）**。
- **审核口径**：严格按 **`Review Tier: L2`**、[HK-CORE-010 单机口径](../../../PlanDocs/HK-CORE-010/PROPOSAL.md)、[HK-CORE-012 第 3 轮定稿](../../../PlanDocs/HK-CORE-012/PROPOSAL.md)（A 节）、[独立终审](../../../PlanDocs/HK-CORE-012/REVIEW.md) 与 [项目规则第 9 条](../../../.claude/Rules.md#L68) 执行。仅审查 **切片 2A**；2B（其余 8 处入口、两段式舍身与五谷/舍身无普通 `D05`）与第 3～4 步不在本切片打回范围内；第 1 步（步骤 0 + 1A + 1B）`APPROVED` 结论维持不变。
- **已验证通过部分**：
  - 核心骨架方向正确：未新增第 13 种业务帧；`HKCardDrawWritePoint.cpp:127-192` 已将普通入手重排为 `D06 → D07 → M03/M04 → M11 → M12 → M06 → D05 → D08`；`D04` 与普通 `D05` 统一 `PerBatch / BusinessBatchId` 且共享批号；无中生有维持 `Step = 1U` 且回执结清前不推 `CurrentTargetIdx`，不再重开第二次无懈。
  - 修前失败报告 `Run_20261230_163738_9243bb`（3 项中 2 失败）、专项 `Run_20261230_164444_fe5603`（3/3）与同版全量报告 `Run_20261230_164505_e27151`（**512/512**，0 失败 0 警告 0 漏跑，时间戳 `16:45:53` 晚于最新源码 `16:44:30` 与 DLL `16:42:08`/`16:44:43`）均属实；独立复跑 `StaticGuard.bat` 退出码 `0`（`ERROR 0 / WARN 0 / INFO 13`，全 `Kernel/` 81 文件严格 `< 800` 行，最长 `HKStrikeResolve.cpp` 791）、`git diff --check` 与 `git diff --cached --check` 均为 `0`。

### 分级问题清单

| 问题 ID | 级别 | 状态 | 位置与根因 / 举证 | 整改与验收要求 |
| --- | --- | --- | --- | --- |
| **`HK012-2A-01`** | **P0** | **`OPEN`** | **正常摸牌 `D04` 或摸后窗口期间回合归属席非终局死亡导致死循环 `NoProgressStall` 封口**。<br>**合法单机局面**：3 席离线对局（席 0 真人我方、席 1 AI 我方、席 2 AI 敌方），轮到席 1 摸牌阶段。`HKBattleFlowTurns.cpp:255-257` 置 `RootCont.PendingDraw.bActive = true`、`RootCont.TurnResumeStep = Draw_AfterD04` 并压入 `D04` 窗口（或实摸后 `M11`/`D05` 后窗，`Phase = WaitingPostWin`）。窗口内敌方合法监听致席 1 死亡（席 0、席 2 存活故非终局），`HKDyingDeathFlow.cpp:509` 置 `RootCont.bCurrentTurnInterruptedByDeath = true`。<br>**实际调用链与后果**：窗口退栈后 `Advance()`（`HKBattleFlowKernel.cpp:309,581`）调用 `PumpTurnLifecycle()`，`HKBattleFlowTurns.cpp:135-140` 仅清 `RootCont.TurnResumeStep = None` 并调 `FinishInterruptedTurnIfIdle()`，**漏清 `RootCont.PendingDraw`**。新回合推进完毕 `TurnResumeStep` 归 `None` 后，`Advance()` 外层循环因 `HasPendingRootContinuation()`（`HKBattleFlowContexts.h:509`）仍见 `RootCont.PendingDraw.bActive == true` 而空转 4096 次，直接触发 `SealFault(NoProgressStall)` 导致对局无法继续。<br>**规则依据**：[CRDocs P0 定义](../../README.md#分级和收口) 与 `PlanDocs/HK-CORE-012/PROPOSAL.md:60`（“死亡中断、终局或封口清未用预留和续点”）。 | 在 `PumpTurnLifecycle()` 死亡中断分支（`HKBattleFlowTurns.cpp:135`）与 `FinishInterruptedTurnIfIdle()`（`675`）统一清理 `RootCont.PendingDraw`（并确保无残留预留预算），同时排查其余死亡中断收口点避免同类遗漏；新增 3 席单机“回合归属席在 `D04` 窗口内非终局死亡”与“在 `M11`/`D05` 后窗内非终局死亡”回归测试，验证无 `NoProgressStall`、死亡席不摸牌（`D04` 死）、正常发 `T11` 轮转下一存活席且 `TestOnly_HasPendingContinuations() == false`。 |
| **`HK012-2A-02`** | **P1** | **`OPEN`** | **2A 公共摸牌承载层两处系统性隐患（池槽悬垂引用 + `D04` 粗粒度预算预留误杀）**：<br>1）**写后解引用悬垂池槽**：`HKBattleFlowCardIO.cpp:379-381` 仅在 `CommitDrawCards`（第 404 行）前拷贝了 `LocalIn`/`bPushWin`，**遗漏拷贝 `OwnerKind/OwnerIdx/OwnerGen`**，却在第 `426-428` 行（`CommitDrawCards` 之后）才读取 `Slot.OwnerFrame*`，且第 `412-418` 行非故障失败分支也直接写 `Slot` 未重取。一旦 2B 将 `FWindowContext::PendingDraw` 接入，`CommitDrawCards` 压入嵌套 `PostEventWindow` 触发 `Pools.Window` 扩容重分配，即刻产生 Use-After-Free 崩溃。<br>2）**`D04` 粗粒度预留误杀与错误收口**：`HKBattleFlowCardIO.cpp:294-298` 仅用 `HasAnyListenerForMoment(D04)`（不核 `SubscriptionRelation`/席位/额度）决定 `TryReserveBudgetSlots(1)`；当场上仅有已耗尽额度或不匹配席位的 `D04` 监听且预算恰满时，会提前 `SealFault(BudgetExceeded)` 误杀整局（而 `PublishAndPushWindow` 按 `HasAnyExecutableListenerForProjections` 精准判定并不耗预算）。另 `HKBattleFlowTurns.cpp:255-260,282-285` 在非故障返回 `false` 时未清理 `TurnResumeStep`/`bHasReceipt`。 | 1）在 `ContinueSuspendableDraw` 调用 `CommitDrawCards` **之前**一并值拷贝 `OwnerKind/OwnerIdx/OwnerGen`，并在之后的成功与失败分支均通过统一辅助函数按世代重取 `LiveSlot`（为 2B 多帧宿主做好安全底座）。<br>2）对 `D04` 改为按实际待发事实精确判定是否存在可执行监听（对齐 `HasAnyExecutableListenerForProjections`），不因不可执行的 `D04` 监听误触 `BudgetExceeded`；收口 `HKBattleFlowTurns.cpp` 失败返回分支避免残留续点/回执。补充“不匹配/耗尽额度 `D04` 监听在临界预算下不误杀”反例。 |
| **`HK012-2A-03`** | **P1** | **`OPEN`** | **2A 必交验证缺口与“三层嵌套”测试名不副实（工程门禁 / 规则第 9 条）**：<br>1）`HeroKillHK012Draw2ATest.cpp:377-412` 宣称“三层嵌套（无中生有 → D04 监听窗口 → 再挂第二个 D04 监听）”，实为同一 `D04` `PostEventWindow` 内两个候选先后放弃（`Reply(K, false)`），帧栈深度**从未达到 3**（仅 2 层）。<br>2）对照 `PlanDocs/HK-CORE-012/PROPOSAL.md:59-61`，缺少原例 `56` 的**直接推进**（无 `D04` 等待直接命中重洗写后故障）与**写前拒绝零改区**（如预算不足拒绝时零移牌/零重洗/零 `D05`）对照，亦缺少 `D04` 挂起后重读 `PendingDrawModifierDelta`（含被修正减至 `≤ 0` 失效中止零实摸）验证。 | 补齐 2A 必交验证并全绿：<br>1）将三层嵌套改造成**真实三层帧栈**（`TrickResolve` → `D04 PostEventWindow` → 监听确认压入第 3 层子帧，显式断言 `GetFrameStackDepth() >= 3`），待两层子帧结清恢复父无中摸牌时再命中原例 `56` 故障穿回全栈；<br>2）补原例 `56` 直接推进与写前拒绝零改区对照；<br>3）补 `D04` 恢复重读 `PendingDrawModifierDelta`（含修正为 `≤ 0` 失效中止零实摸）正反例。 |

### 非阻塞备注（不单独打回）

- **备注 1（后窗 `ParentEventId` 统一）**：无中生有 `D04` 窗口 `ParentEventId` 为锦囊帧 `FrameEventId`，但 `CommitDrawCards`（`HKBattleFlowCardIO.cpp:242`）压入的后窗使用 `Input.EventId`。建议为 `CommitDrawCards` 增加可选 `ExplicitWindowParentEventId`（默认 `0ULL` 回退 `Input.EventId`），让 `Q02/Q03` 控制审计与 `Diagnostic.ParentEvents` 的父子链前后一致。
- **备注 2（`IMPLEMENTATION.md` 底部旧段落清理）**：`CRDocs/IMPLEMENTATION.md:133-137` 仍残留第 1 步时的“第 2 步尚未开始”旧段，与第 129 行冲突，下轮回写时顺手清理。
- **备注 3（`HKBattleFlowContexts.h` 行数预警）**：当前已达 **606 行**（方案估算上限 `≤ 611`），2B/3B 新增字段前请提前评估是否把请求/池/根续点迁入独立头文件以留足余量。

### 逐项裁定汇总（按项目规则第 9 条）

- **2A 核心顺序与无中不重开无懈**：部分落地（`M03/M04→M11→M12→M06→D05`、同批 `PerBatch` 与不重开无懈已达成），但因上述 `HK012-2A-01`（P0）、`HK012-2A-02`（P1）、`HK012-2A-03`（P1）尚未闭合，**整体裁定为未完成（`REJECTED`）**。
- **2B 及第 3～4 步**：尚未开工，不计入本次打回。
