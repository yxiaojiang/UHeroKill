# 实施与自测记录（IMPLEMENTATION · 归档副本）

## M1～M4 内核跨阶段复核第 1 轮整改（2026-12-24，L2）

- **送审状态**：`READY_FOR_REVIEW`（自测完成，等待独立复审；未写 `APPROVED`）
- **分支与基线**：`codex/architecture-eval`，基于 `0da850e` 整改（未执行 `git commit`）
- **对应审查清单**：[REVIEW.md](REVIEW.md)（`KA-R1-01`～`KA-R1-08`：6 P1 + 2 P2 全量独立复核确认并修复）
- **严格边界**：未修改 `HeroKillBattle.h` 与既有 174 条历史通过测试；未启动 Step M5；未改动 [DEFERRED.md](../../DEFERRED.md) 中的 `M2-D03`～`M2-D05`。

### 一、逐项独立复核与根因修复

| 问题 ID | 级别 | 独立判断 | 根因修复与关键改动 | 新增回归测试 |
| --- | --- | --- | --- | --- |
| `KA-R1-01` | P1 | 确认属实，且排查出 `TryPlaceDelayedTrick` / `TryBeginDelayedJudgmentPhase` 同样缺挂起守卫 | 拆分公开根入口与私有内部入口（`BeginStrikeInternal` / `BeginDamageInternal` / `LoseHpInternal` / `BeginJudgmentInternal` / `BeginDelayedJudgmentPhaseInternal`），所有公开写入入口统一通过 `IsExternalMutationBlocked()` 拒绝 `bWaitingForInput` 或非空帧栈时的外部插队；防具/技能合法嵌套走内部入口保持正常 | `HeroKill.M4.KernelHardening.KA01_SuspendedExternalEntryRejected` |
| `KA-R1-02` | P1 | 确认属实，且补充排查出 `HandleStrikeDecision` 追击分叉对 `StrikePool` 旧引用失效风险 | 全量消除 `Step*Frame` / `Handle*Decision` 传递 `TArray` 元素引用（改为 `int32 FrameIdx` 传参 + 压栈/池分配前保存续点与 `EventId` + 回来后用 `IsFrameAlive` / `HasPushedChildAbove` / `Pool.Find(Idx, Gen)` 安全重取）；`SealFault` 清空栈后各分支显式返回，杜绝空栈 `Last()` | `HeroKill.M4.KernelHardening.KA02_ReallocSafetyAndFaultNoEmptyRead` |
| `KA-R1-03` | P1 | 确认属实；同时兼容既有 `R6 MandatoryCost`（强制监听无牌时静默排除零收益） | 复用 `Registry.HasAvailableQuota()` 同步覆盖 `LimitPerTurn` 与 `LimitPerMatch`；`IsListenerCandidateCurrentlyExecutable` 实时检查双限额与可付牌；非强制但 `bRequireDiscardCost && !bAskConfirm` 时强制进入支付确认分支；出队、确认、费用子树返回与执行前四次复核，扣额失败直接返回 `false` 零收益 | `HeroKill.M4.KernelHardening.KA03_ListenerCostAndMatchQuota` |
| `KA-R1-04` | P1 | 确认属实 | 在 `FHKWindowScheduler::ComputeSpecialDependencyOrders` 抽出公共拓扑/环检测与最长路边序计算，`HKControlledNestingKernel` 与 `FHKBattleFlowKernel::TryStart` 共用；自环或有环直接拒绝开局，无环结果同步写入注册项 `SpecialDepOrder` | `HeroKill.M4.KernelHardening.KA04_SpecialDependencyOrderingAndCycle` |
| `KA-R1-05` | P1 | 确认属实 | 引入强类型 `EHKCardRole`（`Strike`/`Dodge`/`Peach`/`Nullify`）与精确 `ResolveNativeCardRole` / `IsCardAuthorizedForRole` 匹配（彻底移除 `.Contains("SHA")` 等子串判断）；转化授权支持 `AuthorizedConvertRolesBySource` 按来源 + 目标角色精准校验，并向下兼容既有未填角色映射的测试夹具 | `HeroKill.M4.KernelHardening.KA05_ExactCardRoleAndAuthorizedConversion` |
| `KA-R1-06` | P1 | 确认属实 | 统一 `BeginFreshRootScope(..., bool bChargeInitialRootBudget, ...)` 创建独立根事件号并计入根预算；已由业务帧（`PushFrame`）承载根的入口传 `bChargeInitialRootBudget=false` 防双扣，无主业务帧的独立操作（`TryPayHp`/`TryLoseHp`/`TryRecoverHp`/`TryPlayPeachCard`/`TryPlayJudgmentDrawCard`/`TryPlaceDelayedTrick`）传 `true` 独立计 1 格；`PushFrame` 仅在 `CurrentRootEventId == 0` 时兜底分配，避免同根子帧篡改根号 | `HeroKill.M4.KernelHardening.KA06_RootScopeAndBudgetAccounting` |
| `KA-R1-07` | P2 | 确认属实 | 在 `HKFrameAdvance.h` 新增 `RunWithProgress(...)`（保留原 `Run(...)` 兼容 M1/M2），M4 `Advance()` 全面接入，每步以 `ComputeTopFrameProgressFingerprint` 校验栈深、顶帧步进、上下文游标与 `FactCount` 的真实进度，校验 `WaitingInput` 必有待答复请求，并在测试中注入停滞/空等待探针 + 覆盖 M4 复合脚本消费 | `HeroKill.M4.KernelHardening.KA07_AdvanceContractAndScriptConsumption` |
| `KA-R1-08` | P2 | 确认属实 | 新增世代槽位池 `THKFrameContextPool<TContext>`（`Public/Kernel/HKFramePool.h`），全量替换 11 个业务上下文池；释放时递增世代并重置结构体清空内部大容器（如 `Projections`/`Candidates`/`Order`），复租用 `FreeList` 且 `Find`/`Release` 校验世代；提供活跃数、峰值、槽位容量与真实内存字节遥测 | `HeroKill.M4.KernelHardening.KA08_FramePoolReuseAndMemoryTelemetry` |

### 二、改动文件清单

- **新增核心头文件 / 实现拆分（SRP 拆分，单文件均 < 1000 行）**：
  - `Source/HeroKillCore/Public/Kernel/HKFramePool.h`
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp`
- **修改核心文件**：
  - `Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h`
  - `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`
  - `Source/HeroKillCore/Public/Kernel/HKWindowScheduler.h`
  - `Source/HeroKillCore/Private/Kernel/HKFrameAdvance.h`
  - `Source/HeroKillCore/Private/Kernel/HKWindowScheduler.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp`
- **新增自动化回归测试**：
  - `Source/HeroKillTests/Private/HeroKillM4KernelHardeningA_Test.cpp`（`KA01`～`KA04`）
  - `Source/HeroKillTests/Private/HeroKillM4KernelHardeningB_Test.cpp`（`KA05`～`KA08`）

### 三、自测与验证命令

1. **静态门禁**：`Tools\Scripts\StaticGuard.bat`
   - 结果：退出码 `0`，**`0 ERROR / 0 WARN`**（最长 Core 源文件 `HKStrikeFlow.cpp` 985 行，全部严格低于 1000 行阈值）。
2. **编辑器增量编译**：`Tools\Scripts\BuildEditor.bat`
   - 环境：UE 5.4.3 / MSVC 14.38.33145
   - 结果：退出码 `0`，零编译错误。
3. **无头全量自动化测试**：`Tools\Scripts\RunHeadlessTests.bat`
   - 结果：退出码 `0`，**`373 / 373 PASSED`（`failed = 0`）**（既有 365 条全绿 + 新增 8 条 `HeroKill.M4.KernelHardening.*` 全绿）。
   - 报告证据：[AutomationReports/Run_20261224_143700_857a48/index.json](../../../AutomationReports/Run_20261224_143700_857a48/index.json)
4. **空白与格式检查**：`git diff --check`
   - 结果：退出码 `0`，无行尾空白或冲突标记。

### 四、未验证边界

- 本轮仅完成纯 C++ 内存态无头内核编译、静态门禁与自动化单元测试验证（373/373）。
- 未执行实机/UI 联调、Shipping 发布包构建、性能压测基准或联机同步验收；既有延期项（`M2-D03`～`M2-D05`）仍维持 [DEFERRED.md](../../DEFERRED.md) 原声明不变。
