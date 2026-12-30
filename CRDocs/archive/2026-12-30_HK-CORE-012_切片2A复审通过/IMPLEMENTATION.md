# 执行记录归档：HK-CORE-012 第 1 轮（切片 2A 打回整改）

### 切片 2A 打回整改明细与门禁证据（2026-12-30｜送审 `READY_FOR_REVIEW`）

#### 修前失败证据（`HK012-2A-01` 先于修复捕获）

- 在 `Source/HeroKillTests/Private/HeroKillHK012Draw2ATest.cpp` 新增 3 席单机非终局死亡中断测试 `HeroKill.HK012.2A.DeathInterruptDuringDrawWindows`（席 0 真人我方、席 1 AI 我方 HP=1 回合归属席、席 2 AI 敌方持强制 `DealSkillDamage(1)` 监听，分别覆盖 `D04` 窗、`M11` 后窗、`D05` 后窗内击杀席 1）。
- 修前运行：`RunHeadlessTests.bat --filter HeroKill.HK012.2A.DeathInterruptDuringDrawWindows`，退出码 **`255`**，报告 `AutomationReports/Run_20261230_165622_f234fc/index.json`（`succeeded=0 / failed=1`），3 个子例全部复现预期故障：
  1. `D04窗死亡_推进成功无故障(推进循环超出安全迭代上限)` + `未触发NoProgressStall` 断言失败；
  2. `M11后窗死亡_推进成功无故障(推进循环超出安全迭代上限)` + `未触发NoProgressStall` 断言失败；
  3. `D05后窗死亡_推进成功无故障(推进循环超出安全迭代上限)` + `未触发NoProgressStall` 断言失败。

#### 逐项治本修复

1. **`HK012-2A-01`（P0 · 死亡中断漏清 `PendingDraw` 与未用预留）**：
   - `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`（739 → **740**）：新增统一助手声明 `CleanupInterruptedTurnState()`。
   - `Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp`（756 → **780**）：新增 `CleanupInterruptedTurnState()`，统一清空 `RootCont.TurnResumeStep = None`、`RootCont.PendingDraw.Reset()`，并在 `FrameStack.Num() == 0 && Budget.ReservedCount > 0` 时调用 `ReleaseReservedBudgetSlots(Budget.ReservedCount)`；同时接入 `PumpTurnLifecycle()` 死亡中断分支与 `FinishInterruptedTurnIfIdle()`，并在 `RotateToNextAliveTurnOwner()` 同步清空 `RootCont.PendingDraw.Reset()` 防跨回合泄漏。
   - `Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp`（613 → **615**）：横查终局与故障收口点，在 `SealFault()` 与 `AbortAllFramesForTerminal()` 释放帧栈后同步清零 `Budget.ReservedCount = 0`。
2. **`HK012-2A-02`（P1 · 池槽重取防 UAF、`D04` 精确预算预留、失败分支收口）+ 备注 1**：
   - `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`（**740**）与 `Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp`（609 → **644**）：
     - `CommitDrawCards` 新增可选 `uint64 ExplicitWindowParentEventId = 0ULL`（默认回退 `Input.EventId`），`ContinueSuspendableDraw` 传入 `OwnerFrameEventId`，使无中生有 `D04` 窗与后窗 `Q02` 的 `ParentEventId` 均统一指向同一 `TrickResolve` 帧（备注 1）。
     - `ContinueSuspendableDraw` 在调用 `CommitDrawCards` **之前**一并值拷贝 `OwnerFrameEventId/OwnerFrameKind/OwnerFramePoolIdx/OwnerFramePoolGen`，并通过统一 `ResolveLiveSlot` 闭包按世代重取宿主槽位，同时覆盖成功与非故障失败分支（宿主槽失效则 `SealFault(InvalidFrameState)`）。
     - `BeginSuspendableDraw` 将 `D04` 粗粒度 `HasAnyListenerForMoment(D04)` 替换为按待发 `D04` 事实预览（`FHKAtomicFactBuilder::TryBuildBusinessFact`）+ `HasAnyExecutableListenerForProjections({ D04Frozen })` 精确判定，对齐 `PublishAndPushWindow`，避免不可执行监听在临界预算下误触 `BudgetExceeded`。
   - `Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp`（**780**）：`Draw_AfterD03` 与 `Draw_AfterD04` 在非故障返回 `false`（`Outcome == InProgress`）时统一执行 `RootCont.PendingDraw.Reset()` 与 `RootCont.TurnResumeStep = None`，杜绝续点/回执残留。
3. **`HK012-2A-03`（P1 · 补齐真三层帧栈、原例 `56` 直接推进/写前拒绝零改区、`Delta` 重读正反例）**：
   - `Source/HeroKillTests/Private/HeroKillHK012Draw2ATest.cpp`（416 → **700**）：
     - `Case56FaultAfterD04RecyclePropagation` 第 3 子例改造为真实多层帧栈（`TrickResolve → D04 PostEventWindow → DamageApply → H02 PostEventWindow`）：`L1` 实际确认触发 `DealSkillDamage(1)` 压入第 3 层 `DamageApply` 子帧并由 `L2` 挂起，显式断言 `GetFrameStackDepth() >= 3` 且栈含 `TrickResolve`/`PostEventWindow`/`DamageApply`；
     - 新增原例 `56` 直接推进（无 `D04` 等待）命中重洗写后故障封口子例，以及预算不足拒绝开启 `D04` 窗的写前拒绝零改区对照（验证牌堆/弃牌/手牌零变化、零 `D05/D06/D07/M03/M04`、`ReservedCount == 0`）；
     - 新增 `HeroKill.HK012.2A.TightBudgetAndD04DeltaReread`：涵盖 `SubscriptionRelation` 不匹配与额度已耗尽两类不可执行 `D04` 监听在临界预算下不误杀反例、正常摸 `D04` 恢复重读 `PendingDrawModifierDelta`（`+1` 实摸 3 张、`-2` 减至 0 失效中止零实摸且无 `M11/M12/D05`/无残留续点）及额外摸（无中）忽略正常修正对照；
     - `WuzhongD04OrderNoReNullifyAndCancel` 补核 `D04` 窗与后窗 `Q02` 均指向同一 `TrickResolve` 帧 `ParentEventId`（备注 1）。
     - 首轮新测试 2 处夹具笔误（`Hand0[1]` 牌种未覆盖及从depth-0 `TrickResolve` 查 `Q02`）已修正后重编重跑通过。

#### 2A 整改同版门禁核验结果

1. **时间戳同版核验**：最新 `Core` 源码 `2026-12-30 16:57:16` → `UnrealEditor-HeroKillCore.dll` `17:00:47`；最新 `Tests` 源码 `17:02:30` → `UnrealEditor-HeroKillTests.dll` `17:02:41`；全量报告 `Run_20261230_170303_8653c2/index.json` 生成于 `17:03:53`（严格晚于全部源码与 DLL）。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（0 错误 0 警告）。
3. **无头回归门禁**：
   - 定向 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.2A`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_170242_b86929/index.json`：**`5/5`** 全 `Success`（0 失败 0 警告 0 漏跑）。
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_170303_8653c2/index.json`：**`514/514`** 全 `Success`（`succeeded=514 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`），相对基线 `508`、第 1 步 `509`、2A 首版 `512` 均 **0 缺失**，本轮新增 `DeathInterruptDuringDrawWindows` 与 `TightBudgetAndD04DeltaReread`。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 **291** 文件，最长 **990** 行，`ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` **81** 文件严格 `< 800` 行（最长 `HKStrikeResolve.cpp` **791**、`HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKBattleFlowKernel.h` **740**）。
5. **Git 洁净与备注 2 清理**：`git diff --check` 退出码 **`0`**、`git diff --cached --check` 退出码 **`0`**；已清理本文件底部残留的第 1 步旧段落；未进入 2B，未执行 `git commit`。
6. **后续边界**：**2B**（其余 8 处 `CommitDrawCards` 入口、4 处同步断点、两段式舍身及五谷/舍身无普通 `D05`、`012-R3-N1`）、第 3 步（3A～3D）、第 4 步（全量终验）及 Step 34 正式会话复用均保持未开始/后续阶段。
