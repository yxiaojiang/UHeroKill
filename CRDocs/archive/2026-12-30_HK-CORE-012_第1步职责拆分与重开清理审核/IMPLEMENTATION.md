# 执行记录（归档）：HK-CORE-012 第 1 轮 · 步骤 0 与第 1 步（1A + 1B）

## HK-CORE-012 第 1 轮 · 步骤 0 开工登记与底账锁定（2026-12-30｜`Review Tier: L2`）

- **基线核对**
  - 分支：`codex/architecture-eval`
  - 基线提交：`143f868`（`Step M6: 完成战斗内核全量等价终验、同版切流拆旧与 L2 终审收口`）
  - 工作树核对：`git status --short` 仅包含方案采纳与记忆更新（`.claude/Plan.md`、`.claude/SessionBrief.md`、`PlanDocs/{DECISIONS,PROPOSAL,REVIEW,STATUS}.md`、`PlanDocs/HK-CORE-012/`、`docs/BattleKernelM1M6Audit.md`），无 `Binaries/`、`Intermediate/`、`DerivedDataCache/`、`Saved/` 等脏产物。
  - 已读材料：`.claude/Rules.md`、`.claude/SessionBrief.md`、`.claude/Plan.md`、`CRDocs/{README,RULES,STATUS,REVIEW,DEFERRED,IMPLEMENTATION}.md`、`PlanDocs/STATUS.md`、`PlanDocs/HK-CORE-012/{PROPOSAL,REVIEW}.md`。
- **本次执行范围**：仅执行 **步骤 0** 和 **第 1 步（1A 前置职责拆分 + 1B 开局重开清理）**；完成后跑完第 1 步收口门禁、回写本文件并立即停下汇报，不进入第 2 步。

### 第 1 步开工前基线末行快照（`StaticGuard.py` 口径 `count('\n') + 1`）

- `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`：**799**
- `Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp`：**791**（禁直接追加）
- `Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp`：**788**
- `Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp`：**781**（禁直接追加）
- `Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp`：**780**
- `Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp`：**769**
- `Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp`：**763**
- `Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h`：**431**
- 共 77 个文件，全部 `< 800`。

### 第 1 步收口执行明细与门禁证据（2026-12-30）

#### 1A 前置职责拆分（先验收通过后才进入 1B）

- **结构迁移**：
  - `Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h`（431 → **562**，≤611）：引入 `#include "Kernel/HKFramePool.h"`，新增 4 个纯值内聚结构 `FHKRootContinuationState`（归组回合生命周期、主动技、实体药、判中补摸续点及快照/游标，提供 `HasPendingActiveOrCardContinuation()`、`HasAnyPending()`、`Reset()`）、`FHKFlowRequestState`（请求序号/盲选令牌/开放请求及 `ResetOpen()`/`ResetForNewBattle()`）、`FHKBattleLastSummary`（最近根结算摘要含 `LastSettledGroupCard`/`LastGroupTurn`/`LastGroupActor`/`LastAppendedEffects*` 及 `Reset()`）、`FHKBattleFramePools`（11 类业务帧槽位池及 `ResetAll()` 与遥测方法）。
  - `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`（799 → **736**，净减 **63 行**，余量 **64 行**）：替换为 `RootCont`/`RequestState`/`LastSummary`/`Pools`，移除冗余 `#include "Kernel/HKFramePool.h"` 与内联 `HasPendingRootContinuation()` 实现体，将 `IsPhaseScheduledToSkip` 迁至 `HKBattleFlowDiagnostics.cpp`。
  - `Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp`（769 → **585**）：完整迁出 `CommitDraw` 至 `Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp`（**191**）。
  - `Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp`（763 → **504**）：完整迁出 `HandleTrickDecision` 至 `Source/HeroKillCore/Private/Kernel/HKTrickDecision.cpp`（**261**）。
  - `Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp`（780 → **623**）：完整迁出 `#if WITH_DEV_AUTOMATION_TESTS` 受限延时布置与故障注入（`TestOnly_SetFailBeforeDelayedDraw`、`TestOnly_ValidateAndPlaceCustomDelayed`、`TestOnly_PlaceDelayedTrickSetup`）至 `Source/HeroKillCore/Private/Kernel/HKDelayedTestSupport.cpp`（**164**）。
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp`（788 → **613**）：完整迁出 `MapToBaseRequestKind`、`OpenFlowRequest`、`SubmitDecision` 至 `Source/HeroKillCore/Private/Kernel/HKBattleFlowRequests.cpp`（**158**）；`ClearAllPendingContinuations()` 收敛为 `RootCont.Reset()`。
  - `HKBattleFlowDiagnostics.cpp` 迁入 `IsPhaseScheduledToSkip` 并将 4 个池遥测函数委托至 `Pools.*`；27 个 `FHKBattleFlowKernel` 实现文件同步成员前缀（`HKBattleFlowWindows.cpp:580-591` 四处 `Battle.*Pool` 同步修正）。`HKStrikeResolve.cpp`（**791**）与 `HKKernelWritePoints.cpp`（**781**）零追加。
- **1A 等价验证**：
  - `BuildEditor.bat`：退出码 **`0`**（UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 `14.38.33145`，0 错误 0 警告）。
  - `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_160655_2a7237/index.json`，发现 **508** / 成功 **508** / 含警告 **0** / 失败 **0** / 未跑 **0** / 进行中 **0**；与基线 `Run_20261229_214258_cc9df5/index.json` 用例集合完全一致（缺失 `0`、新增 `0`）。
  - `StaticGuard.bat`：退出码 **`0`**（`ERROR 0 / WARN 0 / INFO 13`）。

#### 1B 开局 `TryStart` 重开清理

- **修前失败证据（先于修改 `HKBattleFlowStartup.cpp` 捕获）**：
  - 在 `Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp` 新增 `HeroKill.S20.HK012.RestartCleanupFromCostAndDrawWait`（覆盖主动技费用等待 `S07` 尚欠与摸后等待 `S07` 已发/`S08` 尚欠下的非法重开与合法重开，含 `TestOnly_SetFailAfterDecisionCommit(true)` 清理与全新实例对照）。
  - 修前运行：`RunHeadlessTests.bat --filter HeroKill.S20.HK012.RestartCleanupFromCostAndDrawWait`，退出码 **`255`**，报告 `AutomationReports/Run_20261230_160926_f42d4b/index.json`（失败 **1**）。非法重开两例通过；费用等待与摸后等待两例合法重开均失败于：
    1. `重开后无残留续点`（实为 `true`，因 `PendingActiveSource`/`bPendingActiveSkillStart` 未清）；
    2. `首推进未被旧续点阻断`（`TryAdvancePhase` 返回 `false`）；
    3. `首推进挂起态一致`、预算已用（期望 `2` 实得 `0`）、事实数（期望 `8` 实得 `5`）、审计数（期望 `2` 实得 `0`）均与全新实例不一致。
- **最小治本修复**：
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp`（462 → **418**）：在所有校验通过后、安装新局状态前复用 `ClearAllPendingContinuations()`（一次性清零 `RootCont` 全部续点含 `PendingActiveSource`、`bPendingActiveSkillStart`、快照与游标），改调 `LastSummary.Reset()`（同步清零 `LastSettledGroupCard`/`LastGroupTurn`/`LastGroupActor` 等）、`RequestState.ResetForNewBattle()`、`Pools.ResetAll()`，并在 `#if WITH_DEV_AUTOMATION_TESTS` 中补清 `bTestFailAfterDecisionCommit = false;`（保留 `bTestFailBeforeDelayedDraw = false;`）；不触碰受 `TGuardValue` 保护的 `bResumingAction`/`bResumingOpportunity`。

#### 第 1 步收口五项门禁核验结果

1. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 `14.38.33145`，Windows SDK `10.0.19041.0`，0 错误 0 警告，7.73s）。
2. **无头回归门禁（含 1B 修复后全量）**：`Tools\Scripts\RunHeadlessTests.bat --filter StartsWith:HeroKill` 退出码 **`0`**，报告 `AutomationReports/Run_20261230_161030_da8297/index.json`：**509/509** 全绿（含警告 **0** / 失败 **0** / 未跑 **0** / 进行中 **0**）；对照基线 `Run_20261229_214258_cc9df5` 缺失 **`0`**、唯一新增 `HeroKill.S20.HK012.RestartCleanupFromCostAndDrawWait`（含 `S19B.Fuzz.RandomActionsInvariant` 及原例 `56`/`69`/重开/嵌套全部通过）。
3. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**，末两行摘要：
   - `[静态红线] 扫描 290 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。`
   - `[静态红线] ERROR 0 / WARN 0 / INFO 13`
   - 全 `Kernel/` 共 **81** 个文件，`>= 800` 行数为 **0**，最长为 `HKStrikeResolve.cpp`（**791**）。
4. **Git 洁净门禁**：`git diff --check` 退出码 **`0`**，`git diff --cached --check` 退出码 **`0`**；`git status --short` 无 `Binaries/`、`Intermediate/`、`DerivedDataCache/`、`Saved/` 脏产物（未执行 `git commit`）。
5. **中文注释与停点约束**：全部新增/改动文件均为中文注释，生产代码注释零审查编号；未自行写入 `APPROVED`；**已完成步骤 0 与第 1 步并立即停下，未进入第 2 步。**

#### 第 1 步收口后 `Kernel/` 末行快照（`count('\n') + 1`）

- `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`：799 → **736**（−63）
- `Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h`：431 → **562**（+131）
- `Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp`：788 → **613**（−175）
- `Source/HeroKillCore/Private/Kernel/HKBattleFlowRequests.cpp`：新增 **158**
- `Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp`：462 → **418**（−44）
- `Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp`：769 → **585**（−184）
- `Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp`：新增 **191**
- `Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp`：763 → **504**（−259）
- `Source/HeroKillCore/Private/Kernel/HKTrickDecision.cpp`：新增 **261**
- `Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp`：780 → **623**（−157）
- `Source/HeroKillCore/Private/Kernel/HKDelayedTestSupport.cpp`：新增 **164**
- `Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp`：**791**（未追加）
- `Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp`：**781**（未追加）
- `Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp`：**768**（未改）
- `Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp`：**745**（未改）
- `Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp`：**737**（未改）
- `Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp`：**737**（未改）
