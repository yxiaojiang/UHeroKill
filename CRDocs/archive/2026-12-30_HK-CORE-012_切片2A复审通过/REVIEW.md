# 独立审核记录归档：HK-CORE-012 第 1 轮（切片 2A 复审）

## HK-CORE-012 第 1 轮（切片 2A 复审：三项打回根治验收｜2026-12-30｜`Review Tier: L2`）

- **结论**：**`APPROVED`（仅限当前已闭环范围：步骤 0 + 第 1 步 `1A/1B` + 第 2 步切片 `2A`；`HK012-2A-01`、`HK012-2A-02`、`HK012-2A-03` 全部 `RESOLVED`，0 P0 / 0 P1 / 0 阻塞 P2）**。
- **审核口径**：按 **`Review Tier: L2`**、[HK-CORE-010 单机口径](../../../PlanDocs/HK-CORE-010/PROPOSAL.md) 与 [HK-CORE-012 第 3 轮定稿](../../../PlanDocs/HK-CORE-012/PROPOSAL.md)（A 节）独立复核。切片 **2B**（其余 8 处入口、两段式舍身与五谷/舍身无普通 `D05`）与第 3～4 步尚未开工；`Step 29A` 继续维持暂缓，直至 HK-CORE-012 全部 4 步闭环通过 L2 终审。

### 原打回项核销清单

| 问题 ID | 原级别 | 复审状态 | 独立代码与报告核查证据 |
| --- | --- | --- | --- |
| **`HK012-2A-01`** | **P0** | **`RESOLVED`** | **修前复现属实**：实核 `AutomationReports/Run_20261230_165622_f234fc/index.json`（`16:56:56`），`HeroKill.HK012.2A.DeathInterruptDuringDrawWindows` 的 `D04`/`M11`/`D05` 三个子例全部精确命中 `推进循环超出安全迭代上限`（`NoProgressStall`）。<br>**代码治本核验**：[HKBattleFlowTurns.cpp:685-694](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L685-L694) 新增 `CleanupInterruptedTurnState()`，统一清空 `RootCont.TurnResumeStep`、`RootCont.PendingDraw.Reset()` 并在空栈时释放 `Budget.ReservedCount`，同步接入 `PumpTurnLifecycle()`（第 137 行）与 `FinishInterruptedTurnIfIdle()`（第 704 行），`RotateToNextAliveTurnOwner()`（第 726 行）补清 `PendingDraw`；[HKBattleFlowKernel.cpp:144,230](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L144) 在 `SealFault()` 与 `AbortAllFramesForTerminal()` 同步清零 `Budget.ReservedCount`。<br>**修后回归**：3 席单机非终局死亡中断测试 3 子例全绿，确认无 `NoProgressStall`、正常发 `T11` 轮转席 2、`D04` 死未摸牌、无残留续点且预算预留归零。 |
| **`HK012-2A-02`** | **P1** | **`RESOLVED`** | 1）**池槽悬垂防护**：[HKBattleFlowCardIO.cpp:401-407](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L401-L407) 已在 `CommitDrawCards`（第 440 行）**之前**一并拷贝 `OwnerFrameEventId/OwnerFrameKind/OwnerFramePoolIdx/OwnerFramePoolGen`，并通过 `ResolveLiveSlot`（第 427–435 行）在失败与成功两分支统一按世代重取宿主槽位（失效则 `SealFault(InvalidFrameState)`）。<br>2）**`D04` 精确预算预留与失败收口**：[HKBattleFlowCardIO.cpp:301-324](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L301-L324) 改为构造 `D04Draft` 冻结校验后调 `HasAnyExecutableListenerForProjections({ D04Frozen })` 精确决定预留；[HKBattleFlowTurns.cpp:259-263,289-293](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L259-L263) 非故障失败返回分支已清零 `PendingDraw` 与 `TurnResumeStep`。<br>3）**备注 1 同步落地**：`CommitDrawCards` 新增可选 `ExplicitWindowParentEventId`，无中 `D04` 窗与后窗 `Q02` 均指向同一 `TrickResolve` 帧并在单测第 283–297 行验明。 |
| **`HK012-2A-03`** | **P1** | **`RESOLVED`** | 核查 [HeroKillHK012Draw2ATest.cpp:396-697](../../../Source/HeroKillTests/Private/HeroKillHK012Draw2ATest.cpp#L396-L697)：<br>1）`Case56FaultAfterD04RecyclePropagation` 第 3 子例已改造为真实多层帧栈（`TrickResolve → D04 PostEventWindow → DamageApply → H02 PostEventWindow`），显式断言 `GetFrameStackDepth() >= 3` 且栈含三类帧，两层子帧结清恢复父摸时重洗写后故障穿回全栈；<br>2）补齐原例 `56` 直接推进（无 `D04` 等待）与写前拒绝零改区（`MaxRootBudget=1` 拒绝开 `D04` 窗，零牌区变动、零 `D05/D06/D07/M03/M04`、`ReservedCount=0`）；<br>3）新增 `TightBudgetAndD04DeltaReread` 覆盖不匹配与耗尽额度两类 `D04` 监听临界预算不误杀、`PendingDrawModifierDelta` `+1`（摸 3 张）与 `-2`（减至 0 失效中止零实摸无残留续点）及额外摸（无中）忽略正常修正；<br>4）备注 2（`IMPLEMENTATION.md` 底部残留旧段）已清理。 |

### 同版门禁与逐项裁定

- **时间戳同版链**：最新核心源码 `16:57:16` → `UnrealEditor-HeroKillCore.dll` `17:00:47`；最新测试源码 `17:02:30` → `UnrealEditor-HeroKillTests.dll` `17:02:41` → 定向 `Run_20261230_170242_b86929`（**5/5**，`17:02:57`）→ 全量 `Run_20261230_170303_8653c2`（**514/514**，`17:03:53`，0 失败 0 警告 0 漏跑，相对前版 512 精确新增 `DeathInterruptDuringDrawWindows` 与 `TightBudgetAndD04DeltaReread`）。
- **静态与 Git 门禁**：独立复跑 `Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 291 文件、最长 990 行、`ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` 81 文件严格 `< 800` 行（最长 `HKStrikeResolve.cpp` 791、`HKKernelWritePoints.cpp` 781、`HKBattleFlowTurns.cpp` 780、`HKBattleFlowKernel.h` 740、`HKBattleFlowContexts.h` 606、`HKBattleFlowCardIO.cpp` 644）；全部改动生产文件零审查编号；`git diff --check` 与 `git diff --cached --check` 均为 **`0`**。
- **规则第 9 条裁定**：**切片 2A（正常摸二、无中生有统一异步 `D04`、普通入手 `M03/M04→M11→M12→M06→D05` 顺序、原例 `56` 全链路与死亡中断收口）— 已批准变化（`APPROVED`）**；**切片 2B 及第 3～4 步 — 尚未开工**。
- **后续 2B 非阻塞提醒**：
  1. `HKBattleFlowContexts.h`（606 行）与 `HKBattleFlowTurns.cpp`（780 行）余量偏紧，2B 若需在 `FWindowContext`/`FSpecialInterContext`/`FDelayedSettleContext`/`FJudgmentContext` 挂 `PendingDraw`，请继续维持全 `Kernel/` 严格 `< 800` 行，并在 `ResolveLiveSlot` 中补齐对应帧类型分支；
  2. `CRDocs/REVIEW.md` 已满 3 轮活动记录，下轮（2B）写入第 4 轮评审前须按规则先归档最旧轮次。
