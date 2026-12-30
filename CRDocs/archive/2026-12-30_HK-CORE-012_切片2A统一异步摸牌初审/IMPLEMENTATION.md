# 执行记录归档：HK-CORE-012 第 1 轮（切片 2A 初版送审）

### 第 2 步切片 2A 执行明细与门禁证据（2026-12-30｜送审 `READY_FOR_REVIEW`）

#### 修前失败证据（先于修改生产代码捕获）

- 新增 `Source/HeroKillTests/Private/HeroKillHK012Draw2ATest.cpp`（3 个专项测试：`NormalDrawD04OrderAndReceipt`、`WuzhongD04OrderNoReNullifyAndCancel`、`Case56FaultAfterD04RecyclePropagation`）。
- 修前运行：`RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.2A`，退出码 **`255`**，报告 `AutomationReports/Run_20261230_163738_9243bb/index.json`（3 项中 **2 失败**：`NormalDrawD04OrderAndReceipt`、`WuzhongD04OrderNoReNullifyAndCancel`）：
  1. 正常摸二与跨重洗 `D04` 为 `PerPhase`（枚举值 `3`）而非 `PerBatch`（枚举值 `4`），与 `D05` 不共享 `BusinessBatchId`，且 `D05` 早于 `M11/M12/M06`；
  2. 无中生有直调 `CommitDrawCards` 无 `D04`，放弃无懈后立即抽牌（牌堆 `6 → 4`、`D05=1`）且无 `D04` 挂起。

#### 2A 核心改动（零新增第 13 种业务帧，零栈上 `OutResult` 悬垂引用）

1. **`Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h`（562 → **606**，≤611）**：新增 `EHKDrawRequestPhase`（六阶段/五态结果）、`FHKDrawReceipt`（值回执）、`FHKPendingDrawRequest`（独立摸牌值状态，含发起帧世代身份与 `Reset()`/`GetInnerAllocatedBytes()`）；分别挂载至 `FHKRootContinuationState::PendingDraw`（并入 `HasPendingActiveOrCardContinuation()`）与 `FHKTrickContext::PendingDraw`（并入内存遥测）。
2. **`Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`（736 → **739**，仅 +3 行，余量 61 行）**：`PublishSingleFact` 增加可选 `uint64 ExplicitBusinessBatchId = 0ULL`；声明 `BeginSuspendableDraw` 与 `ContinueSuspendableDraw`。
3. **`Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp`（191 → **204**）**：普通入手（`!bToSettlement`）严格重排为 **`D06`（若由非空转空）→ `D07`（若重洗）→ `M03/M04`（真实移牌）→ `M11`（按张）→ `M12`（按席）→ `M06`（手牌变化）→ `D05`（`PerBatch / BusinessBatchId`）→ `D08`（若不足）**；`bToSettlement`（五谷公开池/舍身私密暂存）留归 **2B** 处理，不越界改动。
4. **`Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp`（599 → **603**）**：`PublishSingleFact` 透传 `ExplicitBusinessBatchId` 并在 `TryBuildBusinessFact` 失败时释放已预留槽位（`ReleaseReservedBudgetSlots(1)`）。
5. **`Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp`（395 → **610**）**：实现 `BeginSuspendableDraw` 与 `ContinueSuspendableDraw`：
   - 一次分配稳定 `EventId` 与 `BusinessBatchId`，恢复不重分；`CommitSeq` 延至实摸阶段分配；
   - 写前按 `HasAnyListenerForMoment(D04)` 预留 1 格预算，先置 `WaitingD04` 再发布唯一 `PerBatch / BusinessBatchId` 的 `D04`；
   - 恢复后先校验 `BattleId == Slot.BattleId`，正常摸重读 `RootCont.PendingDrawModifierDelta`（额外摸不读）；资格失效或 `RequestedCount <= 0` 直接记 `Aborted` 回执、零实摸、零后窗；
   - 实摸阶段复用唯一写点 `CommitDrawCards`（内含屏蔽测试故障标志的 `PreviewDrawNeedsWindow` 预演、1 格预算预留与原例 `56` `bStateMutated → SealFault(InternalWriteFailure)`）；遇故障封口立即返回 `false` **不再写入可能已释放的池槽**；
   - 实摸成功且压入后窗时置 `WaitingPostWin`，待后窗整棵子树结清才按 `(PoolIdx, PoolGen)` 重取槽位并交付 `Completed` 回执。
6. **`Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp`（736 → **757**）**：`Draw_AfterD03` 移除旧 `PerPhase` `D04` 发布，统一调用 `BeginSuspendableDraw(..., /*bReadNormalDeltaOnResume=*/true)`；`Draw_AfterD04` 仅续跑同一请求 `ContinueSuspendableDraw(..., true)`（杜绝双发 `D04`）；仅实得张数 `> 0` 时置 `bAnyProgressThisRound = true` 并清空回执。
7. **`Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp`（504 → **529**）**：`StepTrickFrame` 消费 `Ctx->PendingDraw` 并在回执结清后才递增 `CurrentTargetIdx`、复位 `Step = 0U`；无中生有分支保持 `Step = 1U` 且不提前推进游标，确保恢复后绝不重开第二次无懈窗口。

#### 2A 门禁核验结果

1. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（0 错误 0 警告，含 `HeroKillCore` 与 `HeroKillTests`）。
2. **无头回归门禁（单份同版全量报告）**：
   - 首轮 512 用例暴露新增测试夹具两处写法偏差（无中 `bCanBeNullified=false` 被内核强制改回 `true` 未跳过无懈即断言 `D04`；打无懈未显式传 `ChosenEntityCardId`），509 个既有基线用例已全绿；修正 `HeroKillHK012Draw2ATest.cpp` 并重编后专项 `Run_20261230_164444_fe5603` **3/3** 全绿（含直接推进、无中应答续体与三层嵌套原例 `56` 故障传播）。
   - 同版全量回归 `Tools\Scripts\RunHeadlessTests.bat --filter StartsWith:HeroKill` 退出码 **`0`**，报告 `AutomationReports/Run_20261230_164505_e27151/index.json`：**`512/512`** 全 `Success`（`succeeded=512 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`），相对基线 `508` 与第 1 步 `509` 均 **0 缺失**，精确新增 3 项：`HeroKill.HK012.2A.{NormalDrawD04OrderAndReceipt, WuzhongD04OrderNoReNullifyAndCancel, Case56FaultAfterD04RecyclePropagation}`。
3. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**，末两行摘要：
   - `[静态红线] 扫描 291 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。`
   - `[静态红线] ERROR 0 / WARN 0 / INFO 13`
   - 全 `Kernel/` 共 **81** 个文件，`>= 800` 行数为 **0**（最长 `HKStrikeResolve.cpp` **791**，`HKKernelWritePoints.cpp` **781**，均零修改）。
4. **Git 洁净检查**：`git diff --check` 退出码 **`0`**、`git diff --cached --check` 退出码 **`0`**；无构建脏产物，未执行 `git commit`。
5. **未完成与后续边界**：第 2 步 **2B**（其余 8 处 `CommitDrawCards` 入口、4 处同步断点、两段式舍身及五谷/舍身无普通 `D05`、`012-R3-N1`）、第 3 步（3A～3D）、第 4 步（全量终验）及 Step 34 正式会话复用均保持未开始/后续阶段。
