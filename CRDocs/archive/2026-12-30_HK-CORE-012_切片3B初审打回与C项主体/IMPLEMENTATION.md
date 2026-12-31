# 归档执行记录（切片 3B 初版）

### 第 3 步切片 3B 执行明细与门禁证据（2026-12-30｜初审 `REJECTED`）

#### 修前失败证据（规则第 9 条：先于修改生产代码捕获）

- 新增 `Source/HeroKillTests/Private/HeroKillHK012GroupHarvest3BTest.cpp`（507 行，3 个专项测试：`HarvestMiaojiOrderAndAlivePool`、`HarvestNestedFramePoolIsolation`、`GroupTrickSplitOrderLockAndBudget`）。
- 修前运行：`RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3B`，退出码 **`255`**，报告 `AutomationReports/Run_20261230_191211_eb5782/index.json`（`19:13:00`，`succeeded=0 / failed=3`）：
  1. `HarvestMiaojiOrderAndAlivePool`：妙计未先摸走 `A`、挂起期间已提前取池并公开（`0 != 2`）、且仅按固定 2 而非存活人数 3 亮池；
  2. `HarvestNestedFramePoolIsolation`：子五谷公开期间未隔离父池（`1 != 2` 且混入父池 `B`），退出后父池未恢复（`0 != 1`）；
  3. `GroupTrickSplitOrderLockAndBudget`：`3A` 首停 `C03` 早于 `M07` 与 `N05` 且全程重掷、`3B` `C07` 早于 `M07` 提前发布、`3C` 差一（`2 < 3`）未拒绝写前移牌、`3D` 非群攻 `C03` 仍早于 `M07`。

#### C 项治本改动（12 个 `Kernel/` 文件，零新增业务帧，全 `Kernel/` 81 文件严格 `< 800` 行）

1. **五谷池帧栈化（`012-R3-N3`）**：
   - `HKBattleFlowContexts.h`（634 行）：`FHKTrickContext` 新增 `bHarvestPoolDrawn`、`bDeferredUseDispatched`、`bHasReservedDeferredC03`、`DeferredUseCardProjections`、`DeferredUseCardCandidates` 并计入 `GetInnerAllocatedBytes()`。
   - `HKBattleFlowKernel.h`（742 行）：删除全局成员 `ActiveHarvestPool`，将 `GetActiveHarvestPool() const` 改为非内联声明（无公开未关五谷帧时返回 `static const TArray<int32> Empty`，零破坏既有 8+ 处测试调用方签名）。
   - `HKTrickFlow.cpp`（693 行）、`HKTrickDecision.cpp`（260 行）、`HKBattleFlowStartup.cpp`（417 行）、`HKBattleFlowKernel.cpp`（650 行）、`HKBattleFlowDiagnostics.cpp`（561 行）：移除全部旧版预取池与 `ActiveHarvestPool` 读写，`BuildObserverView` 改为调用 `GetActiveHarvestPool()` 从 `FrameStack` 栈顶向下读取最近仍公开且未关闭的五谷帧。
   - `HKTrickResolve.cpp`（621 行）：实现栈顶 `GetActiveHarvestPool() const`；在 `StepTrickFrame` 顶部按 `!bHarvestPoolDrawn` 以存活人数（`IsSeatAlive`）与 `HarvestOrderSeats` 调 `CommitDrawCards(..., true, ...)`（含 `Faulted / Terminal / HasPushedChildAbove` 守卫），之后再发 `N12`；清空池时改为 `Ctx->HarvestPoolCardIds.Reset()`。保留先妙计后亮池、空池 `N12(0)`、普通子锦囊不动父池、子五谷退出恢复父池。
   - `HKWindowListenerExecution.cpp`（419 行）：嵌套 `BeginTrick` 在 `Spec.NestedTrickKind == EHKTrickKind::Harvest` 时传 `TIn.TargetSeats = {}`，沿用 `HKTrickFlow` 既定规则自动按逆时针生成全部存活目标席（测试 `2B` 通过合法 `N13` 监听嵌套，不伪造仿用五谷）。
2. **群攻冻结 `C03` 拆窗与 `012-R3-N2` 配对延后、非群攻顺序收敛**：
   - `HKCardMoveWritePoint.cpp`（623 行）：当 `LogicalMoment == EHKAtomicMoment::C03` 时，将 `C03` 及其配对 `C07/C08` 推迟至 `M03..M06/M07` 循环之后发射（`C05/C06/C09` 不变），使非群攻 `UseCard` 同样保持同包内 `M07/M13` 排在 `C03` 前。
   - `HKBattleFlowWindows.cpp`（626 行）：`PreviewCardMoveNeedsWindow` 在传入 `bOutDeferredUseNeedsWin != nullptr` 时分离即时移牌事实与延迟 `C03/C07/C08` 事实分别预演是否需要窗口。
   - `HKBattleFlowCardIO.cpp`（744 行）：`CommitCardMove` 支持可选 `OutDeferredUseFacts` / `OutDeferredUseCandidates`，在提交瞬间经 `CollectFilteredCandidatesForFact` 冻结 `C03/C07/C08` 候选并暂存本帧，**绝不提前写入 `PublishedFacts` / `DispatchedFactIndices`**，仅投递即时移动批次。
   - `HKTrickFlow.cpp`（693 行）+ `HKTrickResolve.cpp`（621 行）+ `HKBattleFlowKernel.cpp`（650 行）：群攻写前联合预留 `1 + bMoveNeedsWin + bDeferredC03NeedsWin` 并在 `PushFrame` / `CommitCardMove` 失败及 `ReleasePoolSlot(TrickResolve)` 时回收未消费的 `bHasReservedDeferredC03` 槽位；`StepTrickFrame` 严格按「必要移动（含 `M07/M13`）→ `N05` → `EvaluateCombatGroupTrickProb` 锁威力 → `!bDeferredUseDispatched` 投递冻结 `C03/C07/C08` 延迟窗 → 逐目标反制」推进，确保锁后变更不重掷。
   - **`012-R3-N2` 显式结论**：转化/仿用 `C07/C08` 与冻结 `C03` 同批延后至 `N05` 锁威力之后投递，不归入即时物理移动批，亦不会被 `DispatchedFactIndices` 吞掉或重复发布（`3B` 专项验证）。

#### 3B 同版门禁核验结果

1. **时间戳同版链**：核心与测试源码最新 `19:18:43`（`HKWindowListenerExecution.cpp`、`HeroKillHK012GroupHarvest3BTest.cpp`；其余 11 个核心文件 `19:14:03`～`19:14:18`）→ `UnrealEditor-HeroKillCore.dll` `19:19:02` → `UnrealEditor-HeroKillTests.dll` `19:19:03` → 定向 `Run_20261230_191916_fd0fe8`（`19:19:34`）→ 全量 `Run_20261230_191949_4eb184`（`19:20:40`）。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（全量 52/52 与增量 7/7 均 0 错误 0 警告）。
3. **无头回归门禁**：
   - 定向 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3B`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_191916_fd0fe8/index.json`：**`3/3`** 全绿（0 失败 0 警告 0 漏跑）。
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_191949_4eb184/index.json`：**`527/527`** 全 `Success`（`succeeded=527 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`，相对 3A 复审基线 `Run_20261230_180850_e7e692` 的 `524` 精确新增 3 项 `HeroKill.HK012.3B.*`、`REMOVED: []`、`NON-OK: []`）。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 **294** 文件，最长 **990** 行，`ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` **81** 文件编辑器末行严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKSpecialInteractionFlow.cpp` **772**、`HKStrikeResolve.cpp` **771**、`HKTurnPhaseKernel.cpp` **768**；本次修改文件最长 `HKBattleFlowCardIO.cpp` **744**、`HKBattleFlowKernel.h` **742**）。
5. **三轮归档与后续边界**：写入本轮前已将最旧一轮 `切片 2B` 完整归档至 [`archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/`](archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/INDEX.md) 并同步更新 `archive/INDEX.md` 与 `REVIEW.md`。`git diff --check` 与 `git diff --cached --check` 均为 **`0`**；**未进入 3C～3D，未执行 `git commit`**。
