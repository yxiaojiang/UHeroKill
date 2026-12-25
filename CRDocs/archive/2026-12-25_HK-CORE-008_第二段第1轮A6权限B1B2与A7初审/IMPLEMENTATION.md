# HK-CORE-008｜第二段执行记录（归档）

## 第 1 轮 · 2026-12-25 · Executor · Review Tier `L2`

本轮起点为第一段归档提交 `bce0009`（业务基线 `6edabc0`，历史全量基线 `37d3cdf`）。按[第 3 轮定稿](../../../PlanDocs/HK-CORE-008/PROPOSAL.md)及[实施补充说明](../../../PlanDocs/HK-CORE-008/SUPPLEMENT.md)（措辞有出入时以补充说明为准）依次完成 A6 权限收口与正向夹具迁移、B1/B2 鸩杀射程及普通救援阵营校验、A7 监听动作白名单，交独立 L2 审核。第二段审查差异用 `git diff bce0009 HEAD`，完整 008 差异用 `git diff e0ae566 HEAD`。

### 实际改动摘要

1. **A6｜权限收口、授权复用 `FHKSourceRegistry`、决斗换边重算与夹具迁移**
   - **来源注册表复用（S4）**：在 [HKSourceRegistry.h](../../../Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h) 统一定义 `EHKCardRole`、`EHKSourceAuthPurpose` 及 `FHKSourceRegistrationSpec` 授权契约字段（`bAllowZeroBacking`、`bAllowVirtualConvert`、`AllowedAuthPurposes`、`AllowedAuthRoles`、`AllowedEffectiveCardIds`、`BoundOpportunitySeq`、`bSingleUseOpportunity`），并新增 `FHKSourceRegistry::TryDeactivateSource`（[HKSourceRegistry.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp)）支持实例与世代显式失活。
   - **统一权限校验**：在 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) 实现 `ValidateSourceAuthorization` 与 `ConsumeSingleUseAuthorizationIfNeeded`，校验持有席、用途、牌种、生效牌名、实例号与世代、当前机会号与限次，消费单次授权后立即失活防重放。覆盖 [HKStrikeFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp)、[HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp)、[HKTrickFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp)、[HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp)、[HKDelayedFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp) 与 [HKDyingDeathFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp)。`HKPrecheckService` 仅接收经注册表核验通过的零底牌来源键。
   - **玩家意图与规则内部入口分离**：在 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 将 `ScheduleSkipPhase`、`ScheduleSkipFullTurn`、`TryAddTurnStatus`、`TryBeginDamage`、`TryLoseHp`、`TryPayHp`、`TryRecoverHp`、`TryBeginJudgment`、`TryBeginDelayedJudgmentPhase` 收口至 `#if WITH_DEV_AUTOMATION_TESTS` 隔离验证入口；外部 `TryBeginStrike` 仅允许 `ActivePlay` 且禁止自报基础伤害；`TryPlaceDelayedTrick` 强制校验回合归属席、出牌阶段、发起人持牌权与 `DelayedPlace` 转化授权；`TryBeginSpecialInteraction` 校验回合席出牌阶段、攻心暂存牌须在目标实时手牌区及直接分配目标存活性。
   - **决斗逐轮复算与不可无懈规则推导**：在 [HKBattleFlowTypes.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h) 增加 `bHasDuelDoubleSlash` 与 `bHasUnnullifiableDuel`。`TryBeginTrick` 拒绝决斗自报 `Amount != 1` 或无能力自报不可无懈，原生/转化/零底牌的可否无懈均由规则推导；[HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp) 在决斗首次及每次换边时调用 `ComputeDuelRequiredSlash(OpponentSeat)` 重算欠杀数，挂起不重算已付数。
   - **正向夹具迁移（保留全部既有断言）**：按[基线迁移表](../../HK-CORE-008-Baseline.md)迁移 `S28C10.04`（席 0 经 `SK_DELAY_CONVERT` 放置异名延时，补 H1 越权反例）、`S28C10.05`（经唯一写点 `TestOnly_PlaceDelayedTrickSetup` 布场，补席 1 越回合反例）、`S28C10.09`（`S28C10_DUEL` + `bHasDuelDoubleSlash`/`bHasUnnullifiableDuel`，补伪造次数与禁无懈反例）、`Migration53.S20ToS21`（经内部反击机会路径触发 `SK_ZERO_SLASH`，补外部自报反击反例）、`M4MigrationRegression` 借刀（保留 B=U 实体杀与嵌套断言，补 B=A 支付前拒绝反例），以及其余依赖 `AuthorizedZeroBackingSources`/`AuthorizedConvertSources` 的 M4/S28C/008 夹具迁移至 `Config.AuthSources` 与 `TestOnly_PlaceDelayedTrickSetup`。

2. **B1/B2｜鸩杀射程与普通救援阵营校验**
   - 在 [HKDyingDeathFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp) 抽出共用资格函数 `CanSeatLvZhiPoisonKill`（存活、非本人、具备鸩杀能力且 `IsInAttackRange` 为真）与 `CanSeatNormalRescue`（存活且同阵营）。
   - `StepDyingFrame` 开问与 `HandleDyingDecision` 提交共用上述资格：敌方超射程直接跳过不问；敌方射程内提交普通救援（非鸩杀）拒绝并保留原请求；本人禁止毒杀自己；鸩杀拒转化药、仅收原生实体药，立即打断后续求药与谪仙并保留原伤害来源；友方射程外仍询问且可普通救援，但禁止鸩杀。

3. **A7｜监听动作白名单与执行兜底封口**
   - 在 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) 实现 `IsSupportedListenerAction`，由 `TryStart`（[HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp)）、`TestOnly_AddListener`（[HKBattleFlowTurns.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp)）、`HandleWindowDecision` 与 `ExecuteWindowListenerAction`（[HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp)）共用。
   - 注册及扣费/扣次前拒绝 `None`、`InheritDiscardedCards`、`ModifyDamageDelta`、`DisableSourceThisTurn` 及未知枚举值并在错误信息中指明动作；`SuspendConfirmOnly` 仅在 `WITH_DEV_AUTOMATION_TESTS` 下允许注册；`ExecuteWindowListenerAction` 默认 `bActionSucceeded = false`，杜绝未知动作默认成功。全量盘点既有监听夹具，全部已显式指定 `Action`。

### 新增第二段专项回归（[HeroKill008Phase2Test.cpp](../../../Source/HeroKillTests/Private/HeroKill008Phase2Test.cpp)）

| 用例名 | 覆盖范围与核心断言 |
| --- | --- |
| `HeroKill.HK008.AuthBoundary` | 杀键放锦囊/救友、救援键出杀、借刀键反击、外部自报伤 3/伪反击/伪决斗 5 杀/他人牌延时/攻心非目标牌全部零变更拒绝（对比完整快照）；单次机会授权跨席/错世代/重放/显式失活均拒绝 |
| `HeroKill.HK008.DuelDynamicSlash` | 单方双杀两轮对手均欠 2 杀自身欠 1 杀（含 M02 挂起恢复不重置已付）；双方双杀各欠 2 杀；交一未足不换边，放弃仅受 1 点伤 |
| `HeroKill.HK008.DyingPoisonAndFaction` | 四席距离 2：射程 1 跳过敌方吕雉；射程 2 询问后拒敌方伪普通药与转化药、保留原问，实体药鸩杀截断谪仙并保留原伤源席 3；本人禁毒杀；友方射程外仍问、禁毒杀但普通救援成功 |
| `HeroKill.HK008.ListenerActionGuard` | `TryStart` 与 `TestOnly_AddListener` 对 `None`、三项未支持动作及未知枚举（含发动/成功两种计次与弃牌费用）注册前拒绝，注册表与全局快照零变更；显式 `SuspendConfirmOnly` 正向挂起确认通过 |

### 原工程五项门禁

1. **全中文注释契约**：新增/修改的头文件公开契约、类/结构体注释及实现内说明均使用中文，生产代码不含审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 296 个手写文件，最长 993 行（`Kernel/` 内最长 `HKBattleFlowKernel.cpp` 969 行、`HKBattleFlowTurns.cpp` 956 行，全部 `< 1000` 行）。末两行摘要：

```text
[静态红线] ERROR 0 / WARN 0 / INFO 40
[静态红线通过] 无阻断项。
```

3. **UE 5.4.3 编译门禁**：引擎路径 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release/Engine`，Visual Studio 2022 MSVC `14.38.33145`（工具目录 `14.38.33130`），Windows SDK `10.0.19041.0`。执行 `Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5`，退出码 `0`，零编译错误、零警告。[构建日志](../../../AutomationReports/HK008_P2_build.log)
4. **无头自动化回归门禁**：执行 `UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/HK008_P2"`，退出码 `0`，完成日志正常。[全量报告](../../../AutomationReports/HK008_P2/index.json) · [运行日志](../../../AutomationReports/HK008_P2.log)。逐名核对历史 376 基线（缺 0）与第一段 390 基线（缺 0），新增 4 项，共计 **394/394 全绿**（0 失败、0 漏跑、0 警告），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`，`git status --short -uall` 仅含源码、测试与 `CRDocs` 文档，无构建产物混入。

### 未验证边界

本段验证范围限隔离战斗内核与纯内存自动化夹具；旧 `HeroKillBattle.h` 及 174 项既有批准测试零改动。后续 Step M5（完整来源生命周期、拼点共同结算、完整观察者脱敏、四象限与概率漏斗）、正式牌库（29A～29L）、UI/实机、Shipping 打包剔除测试注入及[延期项](../../DEFERRED.md)（`M2-D03`～`M2-D05`）仍按原计划承接，待独立 L2 审核通过后由用户另行启动 M5。
