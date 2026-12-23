# 实施与自测记录（IMPLEMENTATION）— Step M3

## 第 5 轮整改与自测记录（Step M3 第 4 轮剩余 3 项 P1）

第 2 轮实施与审核记录已按三轮保留规则归档至 [`archive/2026-12-23_StepM3_第2轮整改与独立复审审核/`](../2026-12-23_StepM3_第2轮整改与独立复审审核/INDEX.md)。

### 1. 逐项整改明细（仅处理仍 OPEN 的 `M3-R1-01`～`03`，保留已核销的 `04/05`）

1. **`M3-R1-01`（前置窗口精确身份绑定与多层父子结清）**：
   - `DispatchSingleFact` 支持显式传入 `ExplicitEventId`、`ExplicitRootEventId`、`ExplicitParentEventId`。
   - `TryCommitDraw` 与 `TryCommitPlayIntent` 在派发 `D04` / `C02` 前即预分配并绑定 `BeforeEventId`，彻底移除派发后以 `NextEventId - 1` 倒推的脆弱逻辑以及易被重入覆盖的布尔 `bHoldPendingBusiness`。
   - `TryCompletePendingBusiness` 仅在对应精确 `BeforeEventId` 窗口退出且 `PendingDrawStack` 结清后才恢复提交。新增多层 D04 嵌套挂起（复现第 4 轮独立探针）与 C02 含子摸确认窗的正式回归。
2. **`M3-R1-02`（真实钩子子业务同根、父事件号与预算贯穿）**：
   - `ExecuteHookAction` 触发 `ReplaceNormalDraw`（D02）、`ExtraDrawCards`、`EndPhaseBonusDraw`、`LuckyEmptyHandDrawTwo` 与 `ClaimDiscardedCard` 时显式透传触发事实的 `RootEventId` 与 `ParentEventId = Fact.EventId`。
   - `TryCommitDraw` 与 `TryCommitMoveBatch` 在根预算已开且未显式指定根号时沿用 `Budget.ActiveRootEventId`，且 `BeginRootBudgetScope` 与 `DispatchSingleFact` 严格以活动根为基准，失败路径同步释放空闲根范围。
   - 新增真实 C03→额外摸同根/父号/预算累计断言（复现第 4 轮独立探针）及 M08→争抢弃牌同根子移牌正例。
3. **`M3-R1-03`（使用牌结算区事件归属锁定与 06.01/06.02 对齐）**：
   - `PrecheckLogicalCardAndDiscardSources` 校验 `UseCard` 进入结算区的实体牌与逻辑底牌必须满足 `Input.EventId != 0 && Item.ToLocation.SettlementEventId == Input.EventId`，跨事件归属（如 88→89）在 `Zones.MoveCards` 前零 MoveSeq、零事实拒绝。
   - 同步 `06.01`（事件 100）与 `06.02`（事件 201）夹具显式携带一致的 `EventId`/`RootEventId` 并断言 C03 事实一致；新增 88→89 反例、88→88 正例及整批两底入事件 90 结算区+另列费用入弃牌堆正例。

为保持 `Kernel/` 全部文件 `< 800` 行，将 `TryFinishPlayEvent` 归入 `HKTurnPhaseResume.cpp`。

### 2. 新增与保留回归覆盖

- 第 4 轮独立探针及补充反例/正例正式化为 `HeroKill.M3.Hardening.Round4NestedChildRootAndSettlementGates`（[`HeroKillM3Round4HardeningTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillM3Round4HardeningTest.cpp)）。
- 保留第 3 轮已核销的 `M3-R1-04/05` 全部断言（`HeroKillM3Round3HardeningTest.cpp` 与 `HeroKillM3MigrationRegressionTest.cpp` 零删减）。

### 3. 五项硬门禁实测（第 5 轮）

- **行数**：`Kernel/` 32 个 `.h/.cpp` 全部 `< 800` 行：`HKTurnPhaseKernel.cpp` 759、`HKTurnPhaseFrames.cpp` 713、`HKTurnPhaseWindows.cpp` 709、`HKTurnPhaseResume.cpp` 462、`HKTurnPhaseKernel.h` 425、`HKCardMoveWriteSupport.cpp` 253。最长仍为 `HKSourceRegistry.cpp` 788（编辑器 792）。
- **编译**：`Tools\Scripts\BuildEditor.bat`（UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 `14.38.33145`，SDK `10.0.19041.0`）退出码 `0`，0 错 0 警。
- **回归**：`Tools\Scripts\RunHeadlessTests.bat`，报告 [`Run_20261223_192651_515359/index.json`](../../../AutomationReports/Run_20261223_192651_515359/index.json) **295/295** 全绿（`succeeded=295, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，`HeroKill.S19B.Fuzz.RandomActionsInvariant = Success`）；对 M2 265 缺失 0、新增 30；对第 4 轮独立 294 缺失 0、新增 1（`HeroKill.M3.Hardening.Round4NestedChildRootAndSettlementGates`）。
- **StaticGuard**：`Tools\Scripts\StaticGuard.bat` 退出码 `0`，扫描 261 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`。
- **Git**：`git diff --check` 与 `git diff --cached --check` 均退出码 `0`；`HeroKillBattle.h` 与 174 项既有旧测试零改动。

### 4. 未验证边界

- `M2-D01` 仍保持 `DEFERRED`，待第 5 轮独立复审确认真实根链路闭环后决定是否核销。
- 攻防/伤害/判定/锦囊真实链仍按 M4/M5 口径。
- 本轮严格按执行者职责未改 `REVIEW.md` 审核结论。

---

## 第 4 轮整改与自测记录（Step M3 第 3 轮剩余 P1）

第 1 轮实施与审核记录已按三轮保留规则归档至 [`archive/2026-12-23_StepM3_第1轮回合六阶段与支付预检审核/`](../2026-12-23_StepM3_第1轮回合六阶段与支付预检审核/INDEX.md)。

### 1. 逐项整改明细（延用 `M3-R1-01`～`05` 剩余条件）

1. **`M3-R1-01`**：待摸牌改为 `PendingDrawStack`，D04 窗口内的有限额外摸可真正执行；S05 到期/回合末清理改为逐项派发，挂起时回到同一续点；`TryFinishPlayEvent` 在窗口或子树未结清时拒绝收尾。
2. **`M3-R1-02`**：出牌开始即分配唯一根号，C02/C03/结算区共用该根；`ActivePlayEventIds` 非空时不关闭根预算。预算 3 可完成提交+收尾，预算 2 在收尾缺一时零移牌并 `BudgetExceeded`。
3. **`M3-R1-03`**：使用牌逻辑底牌必须来自行动席手牌/装备并进入结算区；同批非底牌只能作为费用入弃牌堆。零底牌允许另列费用，但费用不得冒充底牌。
4. **`M3-R1-04`**：`FinishPlayCommit` 在真正写牌前重跑同一套实时资格预检；C02 挂起期间目标阵亡或零底牌来源被禁用后，不发 C03、不移牌、不增加杀次数。公开 `RunPaymentPrecheck` 只采用注册表来源真值。
5. **`M3-R1-05`**：S14 改为 12 张牌堆，实际摸到实体后再对真实摸牌堆实体执行非法弃置；补转移后原席不再持有。第 3 轮反例集中在 `HeroKill.M3.Hardening.Round3NestedRootAndEligibilityGates`。

### 2. 11 项台账映射（本轮仅更新行号，不重复改已核对断言）

| # | 原旧测试名 | 新内核对应测试名 | 覆盖断言位置 |
| ---: | --- | --- | --- |
| 1 | `HeroKill.S09.Battle.DualSeatIsolationAndDealConservation` | `HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit` | `HeroKillM3MigrationRegressionTest.cpp` L57-L82 |
| 2 | `HeroKill.S10.Turn.PhaseOrderSeatRotationAndSingleDraw` | 同上 | L84-L133 |
| 3 | `HeroKill.S10.Turn.DiscardLimitAndEndCleanup` | 同上 | L104-L133 |
| 4 | `HeroKill.S10.Turn.RejectWrongSeatOrPhase` | 同上 | L87-L102 |
| 5 | `HeroKill.S11.Intent.CancelThenCommit`（`M2-D01`） | `HeroKill.M3.Migration.S11_IntentCancelCommitAndOutcomePriority` | L140-L182 |
| 6 | `HeroKill.S11.Outcome.PriorityAndBudget`（`M2-D01`） | 同上 | L185-L271 |
| 7 | `HeroKill.S14.Zone.DrawDiscardAndTransfer` | `HeroKill.M3.Migration.S14_ZoneSettlementAndS28A_PhasesSuspend` | L279-L333 |
| 8 | `HeroKill.S14.Settlement.StolenBaseCardNotDiscarded` | 同上 | L335-L348 |
| 9 | `HeroKill.S28A.Phases.SixPhaseSuspendAndResume` | 同上 | L351-L419 |
| 10 | `HeroKill.S28B.Payment.UnifiedResponseAndSimulatedPay` | `HeroKill.M3.Migration.S28B_SimulatedPaymentTallyRangeAndForbidSelf` | L424-L597 |
| 11 | `HeroKill.S28B.Review.PaymentSimulatedTally` | 同上 | L496-L525 |

第 3 轮剩余反例：`HeroKillM3Round3HardeningTest.cpp` L80-L252。

### 3. 五项硬门禁实测（第 4 轮）

- **行数**：`HKTurnPhaseKernel.cpp` 775、`HKTurnPhaseFrames.cpp` 716、`HKTurnPhaseWindows.cpp` 699、`HKTurnPhaseResume.cpp` 389、`HKCardMoveWriteSupport.cpp` 241。`Kernel/` 最长仍为 `HKSourceRegistry.cpp` 792。
- **编译**：`BuildEditor.bat` 退出码 `0`，`Target is up to date`，0 错 0 警。
- **回归**：[`Run_20261223_190617_3f6d73/index.json`](../../../AutomationReports/Run_20261223_190617_3f6d73/index.json) **294/294** 全绿；对 M2 265 缺失 0、新增 29；对第 3 轮 293 缺失 0、新增 1。
- **StaticGuard**：退出码 `0`，扫描 260 个文件，`ERROR 0 / WARN 0 / INFO 38`。
- **Git**：`git diff --check` 退出码 `0`；`HeroKillBattle.h` 与 174 项旧测试零改动。

### 4. 未验证边界

- `M2-D01` 仍为 `DEFERRED`，待独立审核在根预算生命周期闭环后决定是否核销。
- 攻防/伤害/判定/锦囊真实链仍按 M4 口径。
- 本轮未改 `REVIEW.md` 审核结论。

---

## 第 3 轮整改与自测记录（Step M3 第 2 轮 P1 续改）

### 1. 逐项整改明细（延用 `M3-R1-01`～`05`）

1. **`M3-R1-01`（D04/C02、T14、S09/G06 续点与 B132 请求归属）**：
   - `TryCommitDraw` 在 D04 前置窗结清前禁止 `CommitDraw`；`TryCommitPlayIntent` 在 C02 结清前禁止移牌。挂起期间牌区保持原状，恢复后按 pending 续跑写点。
   - `TryDiscardForTurn` 在含 T14 的移牌包窗口结清前不 `ExitPhase`；`Turn_AfterS09` 与 `Round_AfterG06` 拆出独立续点，S09/G06 挂起期间不换席、不开新轮、不提前判和局。
   - B132 在撤销窗口时无条件关闭开放请求，不再仅按响应席清理。专项用例覆盖 D04/C02/T14/G06 挂起正反例及他席响应者场景。
2. **`M3-R1-02`（根预算跨挂起累计、缺一原子拒绝、确认/自选序令牌）**：
   - 根预算改为按 `bRootBudgetOpen` 生命周期累计，不再以空栈作为重置边界；顺次多弃共用同一 `RootEventId`。
   - 出牌提交与移牌写点分属同一根的两次计费；预算为 1 时第二次写点在改区前 `Faulted(BudgetExceeded)` 且零移牌。D04 必发监听在预算 1 时故障后零摸牌。
   - `SubmitDecision` 继承 M2：校验源事件归属；确认接受时非零 `ChosenToken` 必须匹配；自选序同时接受实例 ID 与本次签发令牌。错令牌/非法顺位拒绝后原请求、预算与牌区不变。
3. **`M3-R1-03`（逻辑事实元数据写点前预检）**：
   - `CommitMoveBatch` 在 `Zones.MoveCards` 前校验逻辑底牌去重、与实际移牌实体绑定、原因与 C03 等事实必填字段，并干跑 `TryBuildBusinessFact`。重复逻辑底牌或逻辑/实体不一致时零牌区、零事实、零序号变化。
4. **`M3-R1-04`（基础出牌入口资格与零底牌来源）**：
   - 两条出牌入口共用规则推导：`CARD_STRIKE` 强制杀意图、攻击范围与 1 目标；调用方省略标志不能绕过次数/射程。
   - 零底牌来源必须是行动席在位、未禁用且 `bAllowZeroBacking` 的已注册来源；任意非空无效键拒绝。合法零底牌可提交并发布 C03。
5. **`M3-R1-05`（S11/S14/S28B 原断言与 M2-D01 业务证据）**：
   - S11 补取消后手牌/回合计数，正式提交改从实际 C03 根事实读取 `ParentEventId`；同死用例清空剩余摸堆并构造双空竞争初态；超预算改为真实出牌根写点缺一拒绝且底牌仍在手。
   - S14 补“摸牌堆不是可弃区域”且失败 `MoveSeq` 不变。弃置写点拒绝摸牌堆来源。
   - S28B 使用 `W3Id` 做弃武器后超距对照，补保留虎符再杀正例，并真实移出防御马观察距离回落。

为遵守 `Kernel/` 单文件 `< 800` 行，新增 `HKTurnPhaseResume.cpp`、`HKCardMoveWriteSupport.cpp` 与内部预检头 `HKCardMoveWriteInternal.h`。`06.03` 持续空手公共区移动改用非弃置原因，避免与摸牌堆不可弃规则冲突。

### 2. 11 项台账既有测试 + `M2-D01` 逐项映射表

| # | 原旧测试名（174 基线零改动） | 新内核对应测试名 | 覆盖断言位置 |
| ---: | --- | --- | --- |
| 1 | `HeroKill.S09.Battle.DualSeatIsolationAndDealConservation` | `HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit` | `HeroKillM3MigrationRegressionTest.cpp` L57-L82 |
| 2 | `HeroKill.S10.Turn.PhaseOrderSeatRotationAndSingleDraw` | `HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit` | `HeroKillM3MigrationRegressionTest.cpp` L84-L133 |
| 3 | `HeroKill.S10.Turn.DiscardLimitAndEndCleanup` | `HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit` | `HeroKillM3MigrationRegressionTest.cpp` L104-L133 |
| 4 | `HeroKill.S10.Turn.RejectWrongSeatOrPhase` | `HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit` | `HeroKillM3MigrationRegressionTest.cpp` L87-L102 |
| 5 | `HeroKill.S11.Intent.CancelThenCommit`（`M2-D01`） | `HeroKill.M3.Migration.S11_IntentCancelCommitAndOutcomePriority` | `HeroKillM3MigrationRegressionTest.cpp` L140-L182 |
| 6 | `HeroKill.S11.Outcome.PriorityAndBudget`（`M2-D01`） | `HeroKill.M3.Migration.S11_IntentCancelCommitAndOutcomePriority` | `HeroKillM3MigrationRegressionTest.cpp` L185-L271 |
| 7 | `HeroKill.S14.Zone.DrawDiscardAndTransfer` | `HeroKill.M3.Migration.S14_ZoneSettlementAndS28A_PhasesSuspend` | `HeroKillM3MigrationRegressionTest.cpp` L279-L326 |
| 8 | `HeroKill.S14.Settlement.StolenBaseCardNotDiscarded` | `HeroKill.M3.Migration.S14_ZoneSettlementAndS28A_PhasesSuspend` | `HeroKillM3MigrationRegressionTest.cpp` L328-L341 |
| 9 | `HeroKill.S28A.Phases.SixPhaseSuspendAndResume` | `HeroKill.M3.Migration.S14_ZoneSettlementAndS28A_PhasesSuspend` | `HeroKillM3MigrationRegressionTest.cpp` L344-L412 |
| 10 | `HeroKill.S28B.Payment.UnifiedResponseAndSimulatedPay` | `HeroKill.M3.Migration.S28B_SimulatedPaymentTallyRangeAndForbidSelf` | `HeroKillM3MigrationRegressionTest.cpp` L418-L589 |
| 11 | `HeroKill.S28B.Review.PaymentSimulatedTally` | `HeroKill.M3.Migration.S28B_SimulatedPaymentTallyRangeAndForbidSelf` | `HeroKillM3MigrationRegressionTest.cpp` L490-L519 |

第 2 轮反例集中在 `HeroKill.M3.Hardening.Round2ResumeBudgetPlayAndFactGates`（`HeroKillM3Round2HardeningTest.cpp` L67-L336）。

### 3. M3 新增内核文件行数与五项硬门禁实测结果（第 3 轮）

- **单文件行数（全部 `< 800` 行）**：`HKTurnPhaseKernel.h`（429）、`HKTurnPhaseKernel.cpp`（751）、`HKTurnPhaseFrames.cpp`（698）、`HKTurnPhaseWindows.cpp`（699）、`HKTurnPhaseResume.cpp`（355）、`HKCardMoveWritePoint.cpp`（644）、`HKCardMoveWriteSupport.cpp`（198）、`HKPrecheckService.cpp`（351）。`Kernel/` 当前最长仍为 `HKSourceRegistry.cpp` 792 行。
- **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat`（引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`），退出码 `0`，`Target is up to date`，**0 错误 0 警告**。
- **全量无头自动化测试门禁**：`Tools\Scripts\RunHeadlessTests.bat`，报告 [`Run_20261223_184806_1f2457/index.json`](../../../AutomationReports/Run_20261223_184806_1f2457/index.json)，进程退出码 `0`，**`succeeded=293, failed=0, succeededWithWarnings=0`**，`HeroKill.S19B.Fuzz.RandomActionsInvariant = Success`。
- **逐名对账**：对 M2 批准基线 265 项缺失 0、新增 28；对第 2 轮执行者报告 292 项缺失 0、新增 1（`HeroKill.M3.Hardening.Round2ResumeBudgetPlayAndFactGates`）。`S28C06` 11、`S28C07` 11、`M3` 6。
- **静态红线门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 `0`，扫描 259 个手写文件，`ERROR 0 / WARN 0 / INFO 38`。
- **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出码 `0`；未跟踪 M3 源码/测试行尾空白 0 命中；`HeroKillBattle.h` 与 174 项既有旧测试零改动。

### 4. 未验证边界

- 执行者申请核销 `M2-D01`，但 `DEFERRED.md` 仍保持 `DEFERRED`，待独立审核确认。
- 攻防响应真实业务窗口、伤害/判定/锦囊全链仍按 M4 口径，不在本步关闭。
- 本轮未改 `REVIEW.md` 审核结论。
