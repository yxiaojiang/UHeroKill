# 独立审核记录（REVIEW）

## 第 1 轮｜Step M3（`HK-CORE-007`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／基线提交 `9e18089`（Step M2 终审基线），审核对象为当前未提交工作树（1 个已跟踪修改源码 `HKAtomicCatalog.cpp` + 11 个未跟踪 M3 新源码/测试文件，旧 `HeroKillBattle.h` 与 174 项旧测试零改动）。
- **结论**　**`REJECTED`**（`0 P0 / 5 P1 OPEN / 0 单列 P2`）。五项硬门禁独立实测均绿灯（291/291，0 错 0 警，`Kernel/` 全部单文件 `< 800` 行），但独立代码审读与调用链核查发现 **5 项 `L2` 尺度阻断缺陷（`M3-R1-01`～`05`）**：回合/阶段状态机多处挂起续点断裂（`T04` 挂起会直接丢失摸牌主流程）、256 根预算与 M2 窗口重验/同包冻结契约在 M3 内核完全未接线、唯一移牌/摸牌写点存在静默绕过 `TryBuildBusinessFact` 与换装非原子及 `D04`/`D06` 边界缺陷、出牌提交链绕过 `C01`/`C02` 且 `StrikesUsedThisTurn` 从未递增，以及 `M2-D01` 与台账 11 项既有测试迁入存在整项与关键分支遗漏。**`M2-D01` 暂不核销**，维持 [`DEFERRED.md`](../../DEFERRED.md) 中的 `DEFERRED` 状态。
- **审核依据**　[正式计划 M3](../../../.claude/Plan.md#L106-L109)、[007 内核设计构件 1～5](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#L56-L99)、[逐名迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[延期清单 M2-D01](../../DEFERRED.md#L11)、[006 目录](../../../PlanDocs/HK-CORE-006/CATALOG.md)、[28C-06](../../../PlanDocs/HK-CORE-006/Steps/28C-06.md) 与 [28C-07](../../../PlanDocs/HK-CORE-006/Steps/28C-07.md)。

### 1. P1 阻断项（5 项，全部 `OPEN`）

#### M3-R1-01｜回合与阶段状态机缺少挂起续点保护，窗口挂起后丢弃主流程或越序推进（`OPEN`）

- **依据**　`28C-07` 实施顺序 1/2/3/5/6、`07.02/07.05/07.09/07.10/07.11`、`S28A.Phases`。
- **源码缺陷**
  1. **`T04` 挂起永久丢失摸牌/弃牌主流程**：[EnterPhase:112-162](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L112-L162) 发布 `T04` 后若 `OpenRequest.bOpen` 直接 `return`，未设置任何续点标志；[ResumeAfterAllWindowsCleared:287-346](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L287-L346) 恢复后不执行任何后续。实证：[HeroKillM3MigrationRegressionTest.cpp:166-188](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L166-L188) 注册 `T04` 确认挂起后推进至摸牌阶段并确认恢复，整个摸牌阶段的 `D01/D03/正常摸牌` **完全被吞掉（摸 0 张）**，仅因测试未检查手牌增量或 `D05` 而漏网；弃牌阶段 `T04` 挂起同样丢失 `T13`。
  2. **相邻时机与阶段转移未检查挂起即同步推进**：`EnterPhase` 在 `T03`/`T07` 后（[L90-L112](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L90-L112)）与 `D03` 后（[L133-L146](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L133-L146)）、`ExitPhase` 在 `T05` 后（[L166-L167](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L166-L167)）、`TryEndPlay` 在 `ExitPhase(Play)` 后（[L240-L241](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L240-L241)）、`ArriveTurnForSeat` 在 `T01`/`T02` 后（[L49-L78](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L49-L78)）、`FinishCurrentTurnAndRotate` 在 `T08`/`T09` 后（[L313-L350](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L313-L350)）以及 `TryStart` 在 `G02`/`G03` 后（[HKTurnPhaseKernel.cpp:175-196](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L175-L196)）均未拦截 `OpenRequest.bOpen`，一旦前一时机挂起，后续时机/摸牌/清状态/换席会被直接强推。
  3. **`D01` 替摸互斥、B132 死席清理与阶段定向监听缺口**：
     - 首个 `D01` 替代成立（`bPendingDrawReplaced == true`）后，[TryAdvancePendingWindows:146-196](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L146-L196) 仍会向同窗后续 `D01` 候选弹出确认并扣额度、写 `Exec:` 日志，破坏 `07.05` 替摸互斥；
     - [TryMarkSeatDead:353-385](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L353-L385) 未拒绝已死亡座位重复死亡；当回合归属者在已有开放请求/出牌意图期间非终局死亡时，未撤销其悬空 `OpenRequest` 与 `PlayIntent`，导致 `T11` 被旧请求卡死无法推进；
     - 钩子缺少按目标 `EHeroKillTurnPhase` 过滤能力，导致 [07.09:312-319](../../../Source/HeroKillTests/Private/HeroKillS28C07TurnAndDrawTest.cpp#L312-L319) 实际在 `T14`（弃牌阶段内）而非真实结束阶段触发“结束摸三”；[07.10:358-369](../../../Source/HeroKillTests/Private/HeroKillS28C07TurnAndDrawTest.cpp#L358-L369) 注释声称测延时牌顺延，但未实际布置或断言判定区延时牌留置。
- **整改验收**　将轮/回合/六阶段及摸牌改写为显式步进续点状态机（任一可派发窗口挂起即暂停，待窗口全清按序恢复，不丢失主流程、不提前换席）；`D01` 成立后跳过同窗其余替摸候选；`TryMarkSeatDead` 拒绝重复死亡并清理非终局死亡归属者的悬空请求与出牌意图；支持阶段监听按具体阶段过滤；补齐 `T04` 挂起后正常摸牌生效、双 `D01` 互斥、`T08`/`T09` 挂起不提前换席、`07.09` 真实结束阶段摸三与 `07.10` 延时牌原位留置断言。

#### M3-R1-02｜M3 内核未接通 256 根预算、`SpecialDependencies` 与 M2 窗口重验/同包冻结契约（`OPEN`）

- **依据**　`HK-CORE-007` 构件 3/4/5、`28C-05/06/07`、`M2-D01`（`S11.Outcome.PriorityAndBudget`）。
- **源码缺陷**
  1. **256 根预算完全空置**：`Budget` 仅在 [TryStart:168-169](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L168-L169) 与 `TestOnly_SetMaxRootBudget` 赋值，全 M3 核心源码（`HKTurnPhaseKernel/Frames/Windows.cpp`）**0 处调用 `Budget.TryReserve`、0 处扣减 `UsedCount`、0 处触发 `BudgetExceeded` 封口**；既无法阻止递归触发循环（如 `M07` 强运循环），也使 `M2-D01` 的超预算非平局契约无真实实现支撑。
  2. **`SpecialDependencies` 校验后丢弃**：[TryStart:56-60](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L56-L60) 仅调用校验器，未保存也未接入窗口排序。
  3. **窗口派发与决策提交退化**：
     - [TryAdvancePendingWindows:126-196](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L126-L196) 逐条投影懒收集，未在同包首效果前调用 `Registry.FreezePackageCandidates`（同包中途新注册来源会追认后续投影）；出队仅检 `bAlive` 与额度，漏检 `Inst->bActive`、`DisableTokens`、`SourceGeneration` 与历史离场例外，亦未接入 `FHKWindowScheduler` 的同席同级自选序（`NeedsOwnerOrderChoice`）、取消范围与去重；
     - [SubmitDecision:410-427](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L410-L427) 在确认后直接执行，缺少第二次实时重验；[ExecuteHookAction:209-280](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L209-L280) 先扣额度并写 `Exec:` 再校验 `ClaimDiscardedCard` 目标牌仍在弃牌堆；
     - [SubmitDecision:365-380](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L365-L380) 对 `SelectTargetCard` 完全未检查 `Submission.bAccept`（传入 `bAccept=false` 仍执行弃牌），对 `bCanDecline == false` 的不可放弃请求亦未拒绝放弃提交。
- **整改验收**　在 M3 内核接通 `FHKBudgetState` 写入前预留/核销与 `Faulted(BudgetExceeded)` 封口（区分平局）；同包提交先调 `FreezePackageCandidates` 冻结候选并接入 `SpecialDependencies` 与 `FHKWindowScheduler` 完整出队/二次重验/去重契约（实时核验在位、世代、未禁用、额度及动作前置条件，失败零扣额度零写 `Exec:`）；补齐 `SelectTargetCard` 与强制请求 `bAccept` 门禁及正反例。

#### M3-R1-03｜唯一移牌/摸牌写点存在事实校验静默绕过、换装非原子及 `D04`/`D06` 边界缺陷（`OPEN`）

- **依据**　`28C-06` 实施顺序 1～6、`06.06`、`28C-07` `07.07`、`M2-R1-02`/`M2-R1-03`。
- **源码缺陷**
  1. **静默绕过 `TryBuildBusinessFact`**：[HKCardMoveWritePoint.cpp:128-138](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L128-L138)、[:524-534](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L524-L534)、[:655-665](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L655-L665)（及死函数 [:38-45](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L38-L45)）与 [HKTurnPhaseWindows.cpp:53-59](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L53-L59) 在 `FHKAtomicFactBuilder::TryBuildBusinessFact` 返回 `false` 时，直接置 `Draft.bFrozen = true` 强行发布，既吞掉构造非法载荷的错误，又会产出 `Family=None / Category=Record` 的损坏记录。
  2. **换装来源同步非原子且吞错**：[CommitMoveBatch:98,268-318](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L98) 先修改 `Zones.MoveCards`，再逐项调用 `TryRemoveContributor` / `TryRegisterSource` 且丢弃后者失败返回值；若新装备 `Spec` 非法（空 `SkillId`、测试保留处理器或同名 `Reject`）或批内顺序先入后出，会造成牌区已换、旧来源已删、新来源缺失而调用仍返回 `true`，违背换槽失败零副作用契约。
  3. **`TryCommitDraw` 非法前置污染 `D04` 与 `D06` 恰好抽空漏报**：
     - [TryCommitDraw:441-450](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L441-L450) 在 `CommitDraw` 校验 `RequestedCount > 0` 与席位边界之前就发布并派发 `D04`，导致非法调用失败后仍留下 `D04` 事实与触发副作用；
     - [CommitDraw:496-498](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L496-L498) 以 `Input.RequestedCount > DrawBefore` 判定 `bWasNonEmptyAndDepleted`，当摸牌堆非空且余牌**恰好等于**请求数（如剩 2 摸 2 → 牌堆由 2 变 0）时漏报 `D06`（摸牌堆转空），且后续再摸因 `DrawBefore == 0` 永久不再补报。
  4. **`M08` 目的区未校验与 `06.06` 漏测独立离槽**：[CommitMoveBatch:243-252](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L243-L252) 未核对 `Rec.ToLocation.Zone == DiscardPile` 即硬写 `ToZone = DiscardPile`；[06.06:342-392](../../../Source/HeroKillTests/Private/HeroKillS28C06CardMoveTest.cpp#L342-L392) 全文未覆盖独立 `EquipUninstall`（离槽）及 `M13`/`M14` 断言。
- **整改验收**　彻底删除全部 `Draft.bFrozen = true` 绕过分支，确保每一条业务投影均经 `TryBuildBusinessFact` 严格通过；将装备来源注册/替换合法性预检前置至 `Zones.MoveCards` 之前并复用原子换槽语义（失败零牌区/来源/日志变更）；将 `TryCommitDraw` 参数预检前置至 `D04` 之前；修正 `D06` 覆盖“非空恰好抽至 0”转空场景；补齐独立离槽 `EquipUninstall`、换装非法来源失败保全、非法摸牌零 `D04` 污染与 `D06` 恰好抽空用例。

#### M3-R1-04｜支付预检与出牌提交链脱节：`C01`/`C02`/`StrikesUsedThisTurn` 未贯通，`ValidateMoveBatch` 弱于底层校验（`OPEN`）

- **依据**　`28C-06` 实施顺序 2/3、[HKAtomicCatalog.cpp:120-122](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L120-L122)（本轮已将 `C01`/`C02`/`C03` 标为 `ImplementedInKernel`）、`S28B.Payment`、`S28B.Review.PaymentSimulatedTally`。
- **源码缺陷**
  1. **`C02` 声明已实现但全仓零引用**：`HKAtomicCatalog.cpp` 本轮将全部 `M3` 时刻升为 `ImplementedInKernel`，但 `EHKAtomicMoment::C02`（使用即将提交）在全部 M3 源码与测试中均为 **0 命中**。
  2. **出牌意图/提交绕过 `C01` 且 `StrikesUsedThisTurn` 从未递增**：[TrySetPlayIntent:224-263](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L224-L263) 未校验 `BackingCardIds` 去重与 `TargetSeats` 合法性；[TryCommitPlayIntent:277-339](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L277-L339) 未调用 `RunPaymentPrecheck`（`C01`）、未发布 `C02`、底牌失效前就递增了 `NextEventId`/`NextBatchId`/`NextCommitSeq`（[L292-L314](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L292-L314)），且 `StrikesUsedThisTurn` 全仓从未递增——致使 [S28B 迁移用例:261-269](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L261-L269) 只能手工硬填 `PayTally.StrikesUsedThisTurn = 1` 调只读函数，未在真实出牌提交链验证拦截。
  3. **`ValidateMoveBatch` 校验弱于 `Zones.MoveCards`**：[HKPrecheckService.cpp:145-217](../../../Source/HeroKillCore/Private/Kernel/HKPrecheckService.cpp#L145-L217) 漏检 `FromLocation == ToLocation` 与 `FromLocation/ToLocation.Validate(SeatCount, ...)`（例如公共区带非法 `OwnerSeat`、结算区 `SettlementEventId == 0` 或非法插入位置），存在 `M01` 返回通过而底层 `MoveCards` 拒绝的不一致。
  4. **坐骑模拟移出与 7 席环距零覆盖**：`OffensiveDistanceDelta`、`DefensiveDistanceDelta` 及 7 席环距在全部 26 项 M3 测试中均为 **0 命中**。
- **整改验收**　在出牌提交路径贯通 `C01` 只读预检与 `C02`（预检失败零 ID 消耗、零 `C02` 发射、零移牌），真实提交杀意图时维护 `StrikesUsedThisTurn`；补齐 `ValidateMoveBatch` 与 `Zones.MoveCards` 的全量位置/自移校验一致；实测真实提交 1 杀后尝试移除唯一虎符被真实提交入口零副作用拒绝、7 席存活环距以及弃进攻马/防御马模拟移出对照。

#### M3-R1-05｜`M2-D01` 与台账 M3 11 项既有测试迁入存在整项遗漏与核心断言缺口（`OPEN`）

- **依据**　[`DEFERRED.md`](../../DEFERRED.md#L11)（`M2-D01` 核销验收条件）、[逐名迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)（原测试有效断言零削减）。
- **逐项核对缺口**（[HeroKillM3MigrationRegressionTest.cpp](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp)）：
  1. **`M2-D01`（`S11.Outcome.PriorityAndBudget` / `S11.Intent.CancelThenCommit`）未闭环**：[L120-L158](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L120-L158) 仅覆盖 `DrawExhausted` 与 `DrawRoundLimit`，**完全遗漏**原 [HeroKillS11EventAndOutcomeTest.cpp:205-256](../../../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L205-L256) 的 ① 双方同死优先于双空与满轮（`TieDeath`）且死亡席禁推阶段、② 单方阵亡即时判胜且终局后禁推阶段、③ **超预算判 `BudgetExceeded` 而非平局**；`S11.Intent` 漏检 `Skill`/`AI` 两路随机流零消耗与根事件 `ParentEventId == 0`。
  2. **`S14.Zone.DrawDiscardAndTransfer` 整项遗漏**：[L161-L205](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L161-L205) 仅在名称和注释中声明迁入 `S14.Zone`，正文**零行断言**覆盖原 [HeroKillS14ZoneTrickTest.cpp:103-135](../../../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L103-L135)（给席 1 摸牌不改席 0 手牌、空判定区与摸牌堆弃牌拒绝且 `MoveSeq` 不变、禁回收空摸堆返回 `RecycleDisabled`、转移保留实体 ID、装备区弃牌入弃牌堆）。
  3. **`S28A.Phases.SixPhaseSuspendAndResume` 核心场景缺失**：原 [HeroKillS28AResumeAndJudgmentTest.cpp:556-597](../../../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L556-L597) 覆盖“摸牌替代不补常规摸牌 + 弃牌后挂起换牌 + 结束阶段选席 1 跳整回合顺延席 2 且清席 1 到期状态”，迁移用例仅测 `T04` 通用确认挂起（且因 `M3-R1-01` 悄悄丢失正常摸牌）。
  4. **`S09.Battle` / `S10×3` / `S28B` 局部断言缺口**：`S09.Battle` 漏检英雄/印槽/版本快照绑定及改一方/改局外配置隔离；`S10` 漏检席 1 摸牌隔离、`CompletedTurnCount == 1`、未超限直接过弃牌零弃牌及越权后 `MoveSeq` 不变；`S28B` 漏检 7 席环距与真实提交拒绝零变更。
- **整改验收**　补全全部 11 项台账旧测试与 `M2-D01` 的缺失场景和原有效断言，在 `IMPLEMENTATION.md` 附「11 项原旧测试 → 新内核测试名与行号」逐项对账表；原 174 项旧测试继续保持零改动全绿。

### 2. 22 行矩阵核对摘要与非阻塞 P2 备注

- **22 行矩阵（`28C-06` 11 行 + `28C-07` 11 行）**：22 项具名用例均已发现并通过（`HeroKill.S28C06.06_01`～`06_11`、`HeroKill.S28C07.07_01`～`07_11`），其中 `06.01～05/07～11` 与 `07.01～04/06/08` 主体断言基本贴合契约；`06.06`（漏独立离槽）、`07.05`（双 `D01` 互斥）、`07.07`（`D06` 恰好抽空边界）、`07.09`（借 `T14` 替代真实结束阶段）、`07.10`（漏延时牌留置断言）、`07.11`（悬空请求中断）随 `M3-R1-01`/`03` 一并补强。
- **非阻塞 P2 备注（不作为本次打回依据，整改时顺手清理）**：
  1. [HKCardMoveWritePoint.cpp:10-46](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L10-L46) 的 `HKCardMoveWriteInternal::MakeBaseFact` 未被调用，可顺手移除；
  2. [HKAtomicCatalog.cpp](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp) 中已标 `ImplementedInKernel` 的部分 M3 `WritePointOwner` 文本仍为计划方法名（如 `HKTurnPhaseFrames::RunOpeningDeal`、`HKCardPlayFrames::CommitUse`），可顺手对齐真实实现符号。

### 3. 第 1 轮独立复核证据

| 检查 | 独立结果 |
| --- | --- |
| `Tools/Scripts/StaticGuard.bat` | 退出码 `0`，扫描 254 个手写文件，最长 993 行（`HeroKillS19ARegressionTest.cpp`），`ERROR 0 / WARN 0 / INFO 38`；`Kernel/` 全部 28 个 `.h/.cpp`（含 M3 新增 8 文件）按 UTF-8 精确行数统计全部 `< 800` 行（最长 `HKSourceRegistry.cpp` 792 行，M3 最长 `HKCardMoveWritePoint.cpp` 670 行、`HKTurnPhaseKernel.cpp` 630 行、`HKTurnPhaseFrames.cpp` 548 行、`HKTurnPhaseWindows.cpp` 432 行、`HKPrecheckService.cpp` 338 行）。 |
| `Tools/Scripts/BuildEditor.bat` | 退出码 `0`，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，`HeroKillEditor Win64 Development`，`Target is up to date`（2.30s），0 错 0 警。 |
| `Tools/Scripts/RunHeadlessTests.bat` | 退出码 `0`，[独立报告](../../../AutomationReports/Run_20261223_180742_0a21e5/index.json) `succeeded=291, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，全部 291 项 `Success`。 |
| 逐名对账 | 对批准 M2 [265 项独立报告](../../../AutomationReports/Run_20261223_163434_70b2bb/index.json) 缺失 `0`、新增 `26`；与[执行者报告](../../../AutomationReports/Run_20261223_172745_22670c/index.json) 双向差异均为 `0`；`S28C06` `11`、`S28C07` `11`、`M3.Migration` `4`；`HeroKill.S19B.Fuzz.RandomActionsInvariant` 在列且 `Success`。 |
| Git 与洁净度 | `git diff --check`、`git diff --cached --check` 均退出码 `0`；11 个未跟踪 M3 源码/测试文件行尾空白检查 `0` 命中；`HeroKillBattle.h` 与全部 174 项旧测试零改动，无构建脏产物。 |

**边界**　本轮仅执行只读代码审查与独立五项硬门禁复跑，未修改任何源码、测试或 `DEFERRED.md`；攻防/生命/判定/锦囊全链与 `M2-D02/D03/D04/D05` 仍维持既有 M4/M5/Step 39 里程碑边界。活动区共 1 轮（`<= 3`），无需归档。

**下一轮交接提示词**　`读取 CRDocs，按 REVIEW.md 第 1 轮整改全部 5 项 P1（M3-R1-01 回合/阶段显式续点状态机、双 D01 互斥、死席悬空清理与阶段定向监听；M3-R1-02 接通 256 根预算预留/BudgetExceeded、SpecialDependencies、FreezePackageCandidates、窗口双点重验与 SelectTargetCard/强制项 bAccept 门禁；M3-R1-03 删除 TryBuildBusinessFact 静默绕过、换装前来源预检原子化、TryCommitDraw 校验前置、D06 恰好抽空边界与独立离槽用例；M3-R1-04 贯通 C01/C02/StrikesUsedThisTurn 到真实出牌提交、补齐 ValidateMoveBatch 与 7 席/坐骑模拟移出；M3-R1-05 补全 M2-D01 与台账 11 项既有测试缺失场景和原断言并附逐项映射），复跑五项硬门禁后回写 IMPLEMENTATION.md 与 STATUS.md，提交第 2 轮独立 L2 复审。`
