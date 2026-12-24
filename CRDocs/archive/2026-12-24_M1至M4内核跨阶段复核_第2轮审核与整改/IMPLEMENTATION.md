# 实施与自测记录（IMPLEMENTATION · 归档副本）

## M1～M4 内核跨阶段复核第 2 轮整改（2026-12-24，L2）

- **送审状态**：`READY_FOR_REVIEW`（第 2 轮整改与全量回归自测完成，等待独立复审；未写 `APPROVED`）
- **分支与基线**：`codex/architecture-eval`，基于 `0da850e` 的工作区持续整改（未执行 `git commit`）
- **对应审查清单**：[REVIEW.md](REVIEW.md) 第 2 轮剩余 4 项 P1（`KA-R1-01`、`KA-R1-05`、`KA-R1-06`、`KA-R2-01`）；第 1 轮已关闭的 `KA-R1-02`/`03`/`04`/`07`/`08` 保持无回归
- **严格边界**：未修改 `HeroKillBattle.h` 与既有 174 条历史通过测试；未启动 Step M5；未改动 [DEFERRED.md](../../DEFERRED.md) 中的 `M2-D03`～`M2-D05`。

### 一、第 2 轮 4 项 P1 根因修复与固化反例

| 问题 ID | 级别 | 根因修复与关键改动 | 固化反例与对照测试 |
| --- | --- | --- | --- |
| `KA-R1-01` | P1 | 在 [HKBattleFlowTurns.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L20-L47) 的 `ScheduleSkipPhase` 与 `ScheduleSkipFullTurn` 写入前统一加入 `IsExternalMutationBlocked(OutError)`，并逐项复核 `FHKBattleFlowKernel` 全部公开写入口无遗漏 | 扩展 `HeroKill.M4.KernelHardening.KA01_SuspendedExternalGuard`：H12 挂起时拒绝两类排程、原答复恢复后席 1 正常轮转并摸牌；补充空闲态跳过阶段与跳过整回合合法正例 |
| `KA-R1-05` | P1 | 在 [HKBattleFlowTypes.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h#L199-L210) 为 `EHKCardRole` 增补 `Trick`；在 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L149-L173) 抽出统一 `IsConvertSourceAuthorizedForRole`，明确**显式角色限制表 `AuthorizedConvertRolesBySource` 严格优先于旧版通用集合 `AuthorizedConvertSources`**；在 [HKTrickFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L87-L88) 校验 `EHKCardRole::Trick`，在 [HKStrikeFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L167-L174) 多底牌合杀与花色覆盖校验 `EHKCardRole::Strike` | 扩展 `HeroKill.M4.KernelHardening.KA05_StrongTypedCardRolesAndConvert`：固化 Mode 7（仅 Dodge 来源以 `CARD_SHAN` 转化 `CARD_DUEL` 拒付零帧零预算）、Mode 8（同来源兼登旧集合与仅 Dodge 限制时两牌合杀拒付零帧零预算）及授权 `Trick`/`Strike` 合法转化对照 |
| `KA-R1-06` | P1 | 在 [HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L223-L269) 的 `PublishSingleFact` 中将事实父号 `FactParentEventId` 与监听窗父号 `WinParentEv`（默认取 `Frozen.EventId`）严格分离；在 [HKVitalityFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L182-L375) 让独立 `TryPayHp`（H12）与独立 `TryRecoverHp`（H15）发布事实传 `FactParentEventId = 0ULL`（与预览一致、彻底消除 `Root==Parent==Event` 自指），并让 `LoseHpInternal` 子窗统一指向 `EvId`；增加只读查询 `GetTopFrameParentEventId()` | 扩展 `HeroKill.M4.KernelHardening.KA06_RootScopeAndBudgetAccounting`：验证独立 H12/H11/H13/H15 根事实 `ParentEventId == 0` 且不自指、H12/H15 子监听窗父号精确指向所属事实事件号、监听派生子事实父号指向监听窗事件号，保留全部预算断言 |
| `KA-R2-01` | P1 | 按 `007` 写前预留契约重构 [HKBattleFlowTurns.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L152-L212) 的 `TryActivateActiveSkill`：先只读执行 `PreviewCardMoveNeedsWindow` 探测费用移牌是否开窗，再开启根作用域并联合预留 `1 + (bCostNeedsWin ? 1 : 0)` 格预算；仅预留成功后才核销根槽、锁定技能限次（先于费用子树启动，防子树重入）、置 `bAnyProgressThisRound` 并用 `bUsePreReservedSlot = bCostNeedsWin` 提交费用移牌 | 新增 `HeroKill.M4.KernelHardening.KA09_ActiveSkillPreReserveAndQuota`：固化 Mode 9（预算=1 缺一格触发 `BudgetExceeded`，手牌/事实/预算/`UsedThisTurn`/`UsedThisMatch` 全零变动）及恰够预算=2 跨 M07 挂起对照（挂起前已锁定 `UsedThisTurn==1`、结清后全过程仅扣 1 次、同回合二次发动被拒） |

### 二、本轮改动文件清单

- **修改核心文件**：
  - `Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h`
  - `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp`
  - `Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp`
- **更新自动化回归测试**：
  - `Source/HeroKillTests/Private/HeroKillM4KernelHardeningA_Test.cpp`（扩展 `KA01`）
  - `Source/HeroKillTests/Private/HeroKillM4KernelHardeningB_Test.cpp`（扩展 `KA05`/`KA06`，新增 `KA09`）

### 三、本轮自测与验证命令

1. **静态门禁**：`Tools\Scripts\StaticGuard.bat`
   - 结果：退出码 `0`，扫描 290 个手写文件，最长 993 行，**`ERROR 0 / WARN 0 / INFO 42`**。
2. **编辑器增量编译**：`Tools\Scripts\BuildEditor.bat`
   - 环境：UE 5.4.3 / MSVC 14.38.33130
   - 结果：退出码 `0`，零编译错误。
3. **无头全量自动化测试**：`Tools\Scripts\RunHeadlessTests.bat`
   - 结果：退出码 `0`，**`374 / 374 PASSED`（`failed = 0`）**（既有 365 条全绿 + 9 条 `HeroKill.M4.KernelHardening.*` 全绿）。
   - 报告证据：[AutomationReports/Run_20261224_154507_3665df/index.json](../../../AutomationReports/Run_20261224_154507_3665df/index.json)
4. **空白与格式检查**：`git diff --check`
   - 结果：退出码 `0`。

### 四、未验证边界

- 本轮仅完成纯 C++ 内存态无头内核编译、静态门禁与全量自动化测试回归（374/374）。
- 未执行实机/UI 联调、Shipping 发布包构建、性能压测基准或联机同步验收；既有延期项（`M2-D03`～`M2-D05`）仍维持 [DEFERRED.md](../../DEFERRED.md) 原声明不变；未启动 Step M5。
