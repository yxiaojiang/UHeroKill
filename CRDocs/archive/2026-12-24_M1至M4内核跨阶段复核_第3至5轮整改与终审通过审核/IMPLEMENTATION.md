# 实施与自测记录（IMPLEMENTATION · 归档副本）

## M1～M4 内核跨阶段复核第 4 轮整改（2026-12-24，L2）

- **送审状态**：`READY_FOR_REVIEW`（第 4 轮整改与全量回归自测完成，第 2 轮已按三轮保留规则先行归档，等待第 5 轮独立复审；未写 `APPROVED`）
- **分支与基线**：`codex/architecture-eval`，基于 `0da850e` 的工作区持续整改（未执行 `git commit`）
- **对应审查清单**：[REVIEW.md](REVIEW.md) 第 4 轮唯一剩余 P1（`KA-R4-01`：按事件语义统一结算区底牌归属查询，严格区分“底牌已取尽/零底牌”与“伤害子事件引用致伤牌”）
- **严格边界**：未修改 `HeroKillBattle.h` 与既有 174 条历史通过测试；未启动 Step M5；未改动 [DEFERRED.md](../../DEFERRED.md) 中的 `M2-D03`～`M2-D05`。

### 一、`KA-R4-01` 根因修复与语义统一

1. **致伤牌伤害事实显式绑定致伤牌事件号（[HKVitalityFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L582-L598)）**：
   - 在 `StepDamageFrame` 构建 `H07`～`H10` 伤害投影时，当伤害类型为 `Strike`/`Duel`/`GroupTrick` 且 `FrameParentId > 0ULL` 时，显式将 `Rec.LogicalCardId = FrameParentId`（精确指向所属致伤牌事件号）；独立技能伤（`IndependentSkill`）、无源雷伤（`DelayedThunder`）与独立发起伤害保持 `LogicalCardId = 0ULL`。
2. **统一语义化归属查询 `ResolveSettlementOwnerEventId`（[HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L535)、[HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L582-L736)）**：
   - `bScaleByRemainingBaseCards` 与 `ClaimSettlementBaseCard` 两条分支共用 `FHKBattleFlowKernel::ResolveSettlementOwnerEventId(Fact)`，彻底移除“当前事件结算区为空就回退查父事件”的误判逻辑。
3. **新增组合反例与对照回归测试**：
   - 在 [HeroKillM4KernelHardeningA_Test.cpp](../../../Source/HeroKillTests/Private/HeroKillM4KernelHardeningA_Test.cpp#L657-L838) 新增 `HeroKill.M4.KernelHardening.KA11_NestedCollateralSettlementOwnerIsolation`，覆盖单/双 A07 取牌、先取再按剩余底牌摸牌及 H07 致伤牌定位 4 组完整对照。

### 二、本轮自测结果

- `Tools\Scripts\StaticGuard.bat`：退出码 `0`，扫描 290 文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 42`。
- `Tools\Scripts\BuildEditor.bat`：UE 5.4.3 / MSVC 14.38.33130，退出码 `0`。
- `Tools\Scripts\RunHeadlessTests.bat`：**`376 / 376 PASSED`**，报告：[Run_20261224_161251_066acd/index.json](../../../AutomationReports/Run_20261224_161251_066acd/index.json)。
- `git diff --check`：退出码 `0`。

---

## M1～M4 内核跨阶段复核第 3 轮整改（2026-12-24，L2）

- **送审状态**：`READY_FOR_REVIEW`（第 3 轮整改与全量回归自测完成，第 1 轮已按三轮保留规则先行归档，等待第 4 轮独立复审；未写 `APPROVED`）
- **对应审查清单**：[REVIEW.md](REVIEW.md) 第 3 轮唯一剩余 P1（`KA-R1-06`）
- **核心改动**：在 `HKAtomicEventModel.cpp` 固化 `ParentEventId != EventId` 硬护栏；全量收口 `HKStrikeFlow.cpp`、`HKBattleFlowCardIO.cpp`、`HKBattleFlowWindows.cpp`、`HKTrickFlow.cpp`、`HKJudgmentFlow.cpp`、`HKDyingDeathFlow.cpp`、`HKSpecialInteractionFlow.cpp`；新增 `KA10_EventTreeIntegrityAcrossFlows`。
- **自测结果**：`StaticGuard.bat` `ERROR 0 / WARN 0 / INFO 42`、`BuildEditor.bat` 退出码 `0`、`RunHeadlessTests.bat` **`375 / 375 PASSED`**（[Run_20261224_155902_983cd7/index.json](../../../AutomationReports/Run_20261224_155902_983cd7/index.json)）、`git diff --check` 退出码 `0`。
