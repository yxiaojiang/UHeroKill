# Step 28 实施与自测记录（IMPLEMENTATION）

> 基线提交为 `5395e9c`（Step 27 收口）。Step 27 第 4～6 轮已完整归档至 [Step 27 终审归档](archive/2026-12-21_Step27_第4至6轮整改与终审通过审核/INDEX.md)。

## 第 1 轮整改与第 2 轮送审（2026-12-21｜Review Tier `L2`）

### 逐项整改说明与证据（闭合 `S28-R1-01`～`06`）

- **`S28-R1-01`（B132 回合归属者非终局阵亡自动交接）**：
  - [HeroKillDamagePlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)：在 `CompleteDeferredParent` 结清全部合法待处理效果后，若 `EventStack` 为空、无挂起请求、未故障且未终局，且当前回合归属者 `ActiveSeat` 已阵亡，则自动调用 `Battle.HandleTurnOwnerDeathCleanup(OutError)`（清理到期状态/限次、跳过未进入阶段并移交一次，无正常回合末奖励、无提前换席、终局优先）。
  - 正式回归：`HeroKill.S28.Multiplayer.RoundRotationB81B132B76AndHumanDeath` 改为走真实伤害与求药放弃链击杀当前行动席 `2`，断言求药挂起期间行动席仍为 `2`、结清后无需手动收尾自动移交 `3`、`RoundCount` 仅 `+1`、回合末状态清空且非终局正常清区。
- **`S28-R1-02`（B83 末敌阵亡先判终局再决定是否清区）**：
  - [HeroKillDamagePlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)：团队模式死亡确认时先写入死亡态并立即调用 `EvaluateRoundEnd()`；只要触发终局（真人阵亡 `EnemyWin`、末敌阵亡 `AllyWin` 或 `TieDeath`），立即锁定终局、关闭请求、跳过 `ClearSeatZones` 并记录 B83 中断日志；非终局阵亡仍正常清区。旧双席演示模式保持 `S13`/`S19A` 既有清区断言不变。
  - 正式回归：新增第 5 节末敌三人局（末敌 `2` 同时持有手牌、武器装备与判定牌），击倒放弃求药后断言 `AllyWin` 且三区全未清区、记录 B83 中断日志；保留真人阵亡保牌与非终局清区用例。
- **`S28-R1-03`（B81 同人连续给药与二轮求药）**：
  - [HeroKillDamagePlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)：团队模式下救援给药后若目标仍 `<= 0`，不再强制递增 `AskIndex`，允许当前救援者继续给药或主动 `Pass` 让过；整轮结束且曾有实际回复时重开新一轮求药。保留旧双席演示模式 `S13` 兼容行为。
  - 正式回归：拆分 `B81-2A`（同人连续两桃 `-1→0→1` 救回）、`B81-2B`（给首桃后主动让过、`1` 也放弃后重开第 2 轮并由先前放弃者 `0` 交第二桃救回）与 `B81-2C`（整轮无回复直接判 `EnemyWin`）。
- **`S28-R1-04`（旧双席正式禁重、真人必归我方、显式来源与目标座位校验）**：
  - [HeroKillBattle.cpp](../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp)：旧双席 `Official` 分支同步禁止 `Seat0Hero.HeroId == Seat1Hero.HeroId`（演示模式保持兼容）；团队模式强制 `bIsHuman` 座位必须为 `Ally`（纯电脑模拟 `HumanCount == 0` 保留）。
  - [HeroKillDamagePlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)：`Apply` 在任何副作用前校验 `SourceSeat == INDEX_NONE || IsValidSeat(SourceSeat)`（拒绝 `7`/`-2`，放行 `-1` 无来源哨兵）。
  - [HeroKillEventStack.cpp](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：新回归顺带捕获并修复 `TrySetActiveSkillIntent` 把 `-2` 当作无目标放行的问题，现强制校验 `TargetSeat == INDEX_NONE || IsValidSeat(TargetSeat)`。
  - 正式回归：补齐旧双席正式禁重、旧双席演示兼容、真人配敌方拒收、纯电脑开局正例、`ApplyDamageForTest` 拒绝 `7`/`-2` 零副作用与 `-1` 放行，以及转化技拒绝 `7`/`-2` 零副作用。
- **`S28-R1-05`（七人转化默认响应与非零被动技能光环正式联验）**：
  - [HeroKillS28MultiplayerCoreTest.cpp](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp)：
    - 在七人局（先手 `6`）为座位 `6` 登记 `SK_S28_CONV_DRAW`（`EFF_VIRTUAL_CARD_CONVERT` → `CARD_DRAW_TRICK`），验证无显式目标（`-1`）默认由敌对座位 `0` 响应、放行后费用牌只弃 1 张且受益方座位 `6` 摸 1 张、挂起与事件栈清空；
    - 在七人局 `6→2` 装备距离 `3` 基础上注册带真实持续状态锚点的被动光环 `SK_S28_AURA_RANGE`（攻击范围 `+2` → `5`）与 `SK_S28_AURA_OFF`（进攻距离 `-5` → 距离最低托底 `1`），禁用后精确恢复攻击范围 `3` 与距离 `2`。
- **`S28-R1-06`（两处英文流程注释改为中文）**：
  - [HeroKillS28MultiplayerCoreTest.cpp](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp)：`EnterPlayPhase` 与 `PassTurn` 流程注释均改为中文说明（保留枚举名对照）。

### 五项硬门禁自测（第 2 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮所有改动文件（`HeroKillBattle.cpp`、`HeroKillDamagePlay.cpp`、`HeroKillEventStack.cpp`、`HeroKillS28MultiplayerCoreTest.cpp`）正文注释均为中文，无英文流程注释与尾随空白。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **176** 个手写文件（不含 `__pycache__` 与外部未跟踪 `Tools/bundle.py`），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；本轮改动文件 `HeroKillBattle.cpp` 503 行、`HeroKillDamagePlay.cpp` 492 行、`HeroKillS28MultiplayerCoreTest.cpp` 799 行。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（7/7 动作，5.16 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**145/145** 全部通过（0 失败、0 警告、0 漏跑、0 进行中），含全部 10 项 S26、3 项 S27、2 项 S28 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 不存在。[第 2 轮送审报告](../AutomationReports/Run_20261221_095842_fe091f/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（仅原有 LF/CRLF 提示）；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 验证边界与停审

- 限本机 Windows Editor 无头与纯内存隔离夹具，未接入 UI、未提交验收、未进入 Step 28A。待第 2 轮 L2 独立复审。

---

## 第 1 轮送审（2026-12-21｜Review Tier `L2`）

### 实施内容与对应代码

1. **动态 2～7 人双阵营环形对局与任意先手（保留双座位演示兼容）**：
   - [HeroKillPlayerState.h](../Source/HeroKillCore/Public/Players/HeroKillPlayerState.h)：增补公开阵营 `EHeroKillBattleFaction`（`Ally`/`Enemy`）、`bIsHuman`、`bSkipFullTurn`。
   - [HeroKillEventTypes.h](../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h)：`EHeroKillMatchOutcome` 增补 `AllyWin`/`EnemyWin`（保留原有 `Seat0Win`/`Seat1Win`/`TieDeath` 等枚举）；`FHeroKillBudgetDiagnostic` 增补动态 `SeatHps`/`SeatHandCounts` 并保留旧双座位字段。
   - [HeroKillBattle.h](../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [HeroKillBattle.cpp](../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp)：
     - 增补 `FHeroKillBattleSeatConfig` 与 `Request.Seats` / `Request.FirstActiveSeat`（默认 `MaxRounds = 100`，可被调用方或 JSON 覆盖）；
     - 校验 `2..7` 座位、`0 <= FirstActiveSeat < SeatCount`、双阵营皆有人、最多 1 名真人、正式模式全场 `HeroId` 禁重；
     - `SeatHeroStars`/`SeatHeroLevels`/`EquippedSeals` 改为动态 `TArray` 按 `SeatCount` 分配；
     - 新增 `GetSeatCount`/`IsTeamBattle`/`GetHumanSeat`/`GetFirstActiveSeat`/`IsValidSeat`/`FindNextAliveSeat`/`FindDefaultOpponentSeat`/`ComputeBaseRingDistance`/`IsAlliesWith`/`ScheduleSkipFullTurn`/`HandleTurnOwnerDeathCleanup`。
2. **全仓双席假设清扫与多人胜负/求药/中断契约**：
   - [HeroKillTurnFlow.cpp](../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp)：以 `CompletedRoundSeats` 实现真实“全体存活各完一回合计 1 轮”、逆时针跳过死者、`bSkipFullTurn` 跳整回合仍结算过点到期时钟，以及 `B132` 回合归属者中途非终局阵亡收尾。
   - [HeroKillEventStack.cpp](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：`BudgetDiagnostic` 填充全座位状态、`TrySuspendForDecision` 改用 `IsValidSeat`、`EvaluateRoundEnd` 接入团队胜负与 `B83/C6` 真人阵亡立即判敌胜。
   - [HeroKillEquipmentPlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp)：`GetDistance` 接入 `ComputeBaseRingDistance`（存活环形最短路径基础距离 + 武器/坐骑/光环修正，他人间仍由 `ComputeDistance` 下限托底 `1`）。
   - [HeroKillTrickPlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp)：改用 `IsValidSeat`、N 人逆时针目标排序，并落实修订版 `B76`（记录 `SourceSeat` 与预留 `bContinueAfterActorDeath` 豁免，发起者中途阵亡即停后续目标）。
   - [HeroKillStrikePlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)：落实修订版 `B76`（攻击发起者阵亡默认不追加攻击，预留 `bContinueAfterActorDeath` 豁免）。
   - [HeroKillDamagePlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)：`TrySettleDeathOutcome` 动态遍历全座位；濒死求药自回合归属者起逆时针跳过敌方（预留 `bAskEnemiesInRange` 吕雉鸩杀钩子），落实 `B81`（整轮求药有人实际回复仍 `<= 0` 时重开新一轮求药）；落实 `B83/C6`（团队模式真人阵亡立即判 `EnemyWin` 并中止死亡专属移牌 `ClearSeatZones`）。
   - [HeroKillCardPlayDispatcher.cpp](../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp) / [HeroKillVirtualCardConvert.cpp](../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp)：默认响应目标改用 `FindDefaultOpponentSeat(Seat)`（彻底移除 `1 - Seat`）。
   - [HeroKillSealRuntime.cpp](../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp) / [HeroKillSealBinding.cpp](../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp) / [HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp) / [HeroKillSkillChain.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp) / [HeroKillSkillExecutor.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：动态遍历 `SeatCount` 并向 `FHeroKillSkillQueue::Sort` 传入 `Battle.GetSeatCount()`。
3. **按生命周期拆分 `HeroKillSkillRegistry.cpp`（原 981 行）**：
   - [HeroKillSkillRegistry.h](../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h)：新增 `MaxSupportedSeats = 7` 与 `Sort(int32 ActiveSeat, int32 SeatCount)` 重载。
   - [HeroKillSkillRegistryInternal.h](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistryInternal.h)：内部共享纯函数声明。
   - [HeroKillSkillRegistry.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp)：注册、同名冲突策略、来源贡献者与锚点校验（拒收 `-1`/`7` 越界座位）。
   - [HeroKillSkillUsageAndDisable.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillUsageAndDisable.cpp)：限次累加、回合重置、禁用/恢复与持有者阵亡标记。
   - [HeroKillSkillRecheckAndQueue.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillRecheckAndQueue.cpp)：离线/实时双点重验、动态座位 `ValidateTargetRule` 与 N 人环形逆时针稳定排序。
4. **新增 `HeroKill.S28.*` 正式无头回归**：
   - [HeroKillS28MultiplayerCoreTest.cpp](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp)：
     - `HeroKill.S28.Multiplayer.SevenSeatFullChainAndDistance`：覆盖非法开局拒收（1/8 人、单阵营、越界先手、正式重复英雄）、7 人局 `FirstActiveSeat=6`、注册表 `-1`/`7` 零副作用拒收、末席 `6` 队列排序 `6→0→1→2→3→4→5`、跨环基础距离 `3` + 武器/`±1` 马 + 阵亡缩短为 `2`、座位 `6` 发起锦囊→座位 `2` 抵消挂起恢复、实体默认目标 `6→0`、求药自座位 `6` 起跳过敌方首问 `0`、Step 27 单将预览兼容。
     - `HeroKill.S28.Multiplayer.RoundRotationB81B132B76AndHumanDeath`：覆盖四人局非零先手真实整轮计数、跳过整回合仍结算到期状态时钟、`B132` 回合归属者中途死亡安全收尾、`B81` 整轮回复仍 `<= 0` 二轮求药救回、修订版 `B76` 发起者中途阵亡中止剩余目标、`B83/C6` 真人即死判 `EnemyWin` 且不执行死亡专属移牌。

### 五项硬门禁自测（第 1 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮新增与修改源码注释均为中文，核心职责、生命周期与规则边界说明清晰。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **176** 个手写文件（`.h/.cpp/.cs/.py/.bat/.html/.ps1`，不含 `__pycache__` 与外部未跟踪 `Tools/bundle.py`），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；原 `HeroKillSkillRegistry.cpp`（981 行）已拆分为 4 个小文件。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**145/145** 全部通过（0 失败、0 警告、0 漏跑、0 进行中），含全部 10 项 S26、3 项 S27、2 项新增 S28 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 不存在。[第 1 轮送审报告](../AutomationReports/Run_20261221_094624_c08637/index.json) |
| Git 检查 | `git diff --check` 退出 0（仅既有 LF/CRLF 提示）；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 验证边界与待审说明

- 本步未引入正式 106 牌/39 英雄/UI；`bAskEnemiesInRange`（吕雉鸩杀破例）与 `bContinueAfterActorDeath`（修订版 B76 单技能豁免）保留明确钩子，待后续 Step 28A/28B/32 联验。
- 待第 1 轮 L2 独立审核，重点可核验转化默认目标、多目标锦囊/求药与 `B76`/`B81`/`B132`/`B83` 边界。
