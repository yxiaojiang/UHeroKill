# Step M5｜执行记录（IMPLEMENTATION）· 第 4 轮归档

## 第 4 轮｜Step M5 整改 M5-R1-01、03、06、08（统一监听限次与主印授技、概率来源同组校验与批内挂起恢复、转化底牌统一预检与终局续点清零）· 2026-12-25 · Executor · Review Tier `L2`

按三轮保留硬规则，写入第 4 轮前已先将 Step M5 第 1 轮完整归档至 [`archive/2026-12-25_StepM5_第1轮多来源技能主辅印与概率统计初审/`](../2026-12-25_StepM5_第1轮多来源技能主辅印与概率统计初审/INDEX.md) 并更新 [`archive/INDEX.md`](../INDEX.md)。本轮按 [REVIEW.md](REVIEW.md) 第 3 轮独立复审意见统一整改全部 4 项未结 P1（`M5-R1-01`、`03`、`06`、`08`），保留已核销项 `02`/`04`/`05`/`07` 与既有 439 项测试零缺失，新增 4 项专项验收回归（439 → **443** 全绿），隔离副本 `Temps/M5R2AuditProbe` 的全部 6 项 `HeroKill.AuditR3.*` 与 `HeroKill.AuditR2.Counterexamples` 共 7 项全部通过（原始双精准用例保持未改并按同组拒绝规则核验）。

### 逐项整改与统一入口清单

1. **`M5-R1-01`｜统一监听限次与费用口径、主印单独授技/确认锁级/失活及台账/投影联验（`M2-D04` 运行期对照）**
   - **全链统一限次与费用口径**：在 [HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) 新增 `GetEffectiveListenerCostCount` 并将候选筛选、实时重验、确认接受（原第 515 行）、支付后恢复（原第 305 行）与执行扣次全部统一收口至 `HasAvailableQuotaWithSeals` / `GetEffectiveTurnLimitForInstance`；同步将 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) `ValidateSourceAuthorization` / `ConsumeSourceAuthorization` 与 [HKBattleFlowDiagnostics.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp) `HasAnyNullifyAuthSource` 一并切至 `HasAvailableQuotaWithSeals` / `TryConsumeQuotaWithLimit`，消除全部 `Registry.HasAvailableQuota` 分叉。
   - **主印单独授技、确认锁级与失活**：在 [HKSealLinkage.h](../../../Source/HeroKillCore/Public/Kernel/HKSealLinkage.h) / [HKSealLinkage.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp) 为主印绑定支持 `bGrantsActiveSkill`（登记为 `EHKSourceChannel::Active` 与独立限次）并新增 `TryFindGrantedMainSealActiveSkill`；[HKBattleFlowTurns.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp) `TryActivateActiveSkill` 统一支持原生主动技与主印单独授技，确认期按 `ActiveSnap.EffectiveLevel` 锁定等级与收益，主印卸除/封锁后立即可见失活并拒绝。
   - **迁移台账与运行期对照**：新增 [HeroKill.M5.R4.01_ListenerQuotaCostMainSealAndProjection](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp)，与既有 `R2.01`/`R2.02`/`R3.01` 共同覆盖迁移台账 115～130（S24/S25 原子槽位、策略隔离、确认锁级、稳定键、四象限与等价换槽、强制成本隔离）、155（S28B 混合投影）及 S26/S27 运行期联验：覆盖可选 H07 基础 1 + 辅印 1 = 2 次摸牌与第 3 次拒绝、带费用监听挂起恢复成功与挂起期间封锁失效对照、主印单独授技+挂起卸主印锁级+卸后拒绝、等价换槽不变性，以及含实际装备区、判定区与暗拼点交互的逐席脱敏投影。

2. **`M5-R1-03`｜统一概率来源同组登记校验与伤后概率批内挂起恢复（`28C-11` 对照）**
   - **统一同席组键校验**：在 [HKSealLinkage.h](../../../Source/HeroKillCore/Public/Kernel/HKSealLinkage.h) / [HKSealLinkage.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp) 抽取公共规则 `AreProbHooksConflicting`，在 `TryBindSeatLoadoutAtomic` 预检整批独立辅印同组冲突；在 [HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) `TryBindAndValidateProbSource` 与 `TryBindSeatSealLoadout` 中统一交叉核验本席活跃显式来源与活跃独立辅印（已失活/过期世代自动豁免以支持失活后重装），冲突整批原子拒绝零副作用。
   - **批内挂起恢复**：在 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) `FDamageContext` 新增 `PostDamageStageItems`、`PostDamageStageCursor` 与 `bPostDamageStagePrepared`（同步计入 `GetInnerAllocatedBytes` 与 [HKBattleFlowDiagnostics.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp) `ComputeTopFrameProgressFingerprint`）；重构 [HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) `EvaluateCombatPostDamageProb` 全部 0～4 阶段，保存批内已判结果与游标，任一子效果挂起返回时不推进阶段，待子树结清后先结清延迟键、再重验实时状态并续跑余项，确保每项唯一结清。
   - **实测与回归**：[HeroKill.M5.R4.02_ProbGroupValidationAndBatchSuspendResume](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp) 验证显式+独立辅印冲突、两枚不同名同组独立辅印冲突、异组独立、跨席允许、运行期冲突原子回滚、失活后重装、贪+吸血双挂起（M06+H15）恢复与三流隔离、真实等价换槽不变性，以及群攻全抵消与转化仿用独立判定。

3. **`M5-R1-06`｜底牌约束下沉至主动与响应共用支付预检**
   - 在 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) 抽取统一入口 `ValidateAuthorizedBackingCardConstraints`（校验 `MinBackingCards`、`MaxBackingCards`、`bAllowBackingFromEquipment`、`RequiredBackingSuit`、`RequiredBackingColor`，花色复用 `ResolveEffectiveSuitForSeat`），并横向接入全部转化入口：`TryCollectAuthorizedResponseBackingCards`（响应路径）、`BeginStrikeInternal`（[HKStrikeFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp) 主动/额外杀转化）、`BeginTrickInternal`（[HKTrickFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp) 主动锦囊转化）与 `TryPlaceDelayedTrick`（[HKDelayedFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp) 延时转化）。
   - **回归**：[HeroKill.M5.R4.03_ActiveAndResponseBackingConstraints](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp) 覆盖主动转杀双牌拒单张、红桃限制拒混色与光环改色后通过、禁装备区底牌拒绝、超距拒绝与合法目标重试、主动转锦囊红牌限制拒黑桃并红桃重试成功，全部失败零副作用保留原手牌、限次与预算。

4. **`M5-R1-08`｜终局与故障清理统一清零阶段、回合与根续点（`M2-D03` 与 `05.22`）**
   - 在 [HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) 新增 `ClearAllPendingContinuations` 统一清零 `TurnResumeStep`、回合生命周期标志、摸牌修正与全部根续点（主动技、实体药、判定摸牌），由 `AbortAllFramesForTerminal` 与 `SealFault` 共用，杜绝终局或故障后残留 `Phase_AfterT05` 等挂起续点。
   - **回归**：[HeroKill.M5.R4.04_RealSuspendTerminalCleanupAnd0522](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp) 结合既有 `R3.06`（12 类栈顶）覆盖真实 `TryAdvancePhase`（`T05`）、`TryEndPlay`（`T05`）与 `TryActivateActiveSkill`（`M06`）挂起后注入终局，逐项断言胜负、帧栈=0、池槽=0、无开放请求、无未消费子结果、`!TestOnly_HasPendingContinuations()` 且不擅自清区。

### 隔离副本 `Temps/M5R2AuditProbe` 对照复跑结果

同步最新 `Source/HeroKillCore` 至 `Temps/M5R2AuditProbe`（保留审核者原用例完全未改，`PROBE_BUILD_EXIT=0`），运行 `Automation RunTests HeroKill.Audit;Quit`（[副本报告](../../../AutomationReports/M5_R4_Probe/index.json) · [副本日志](../../../AutomationReports/M5_R4_Probe.log)）：
- **`HeroKill.AuditR3.*` 6/6 全绿**：`Sources`、`Payment`、`Resume`、`Quota`、`Pindian`、`Terminal` 全部 `Success`。
- **`HeroKill.AuditR2.Counterexamples` → `Success`**。
- **`HeroKill.AuditR2.Lifecycle`**：末牌拼点恢复与完整开局均通过；保留未改的第 746 行原始双精准开局断言按 [MAPPING.md#L76](../../../PlanDocs/HK-CORE-006/MAPPING.md#L76) 同组重复拒绝规则被拒绝（预期行为，未修改原用例）。

### 原工程五项门禁（Step M5 第 4 轮）

1. **全中文注释契约**：新增与修改源码全部中文注释，生产代码零审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 312 个手写文件，最长 997 行（`HKBattleFlowTurns.cpp` 997 行、`HKBattleFlowSealsAndProb.cpp` 972 行、`HKBattleFlowKernel.cpp` 959 行、`HKBattleFlowCardIO.cpp` 950 行、`HKBattleFlowWindows.cpp` 910 行）。摘要：`ERROR 0 / WARN 0 / INFO 44`。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../../../AutomationReports/M5_R4_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/M5_R4"` 退出码 `0`。逐名对照上轮 439 项（`MISSING=0`, `ADDED=4`），共计 **443/443 全绿**（0 失败、0 警告、0 漏跑），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../../../AutomationReports/M5_R4/index.json) · [运行日志](../../../AutomationReports/M5_R4.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`。

### 未验证边界

限本机无头、隔离战斗内核与纯内存自动化夹具；`HeroKillBattle.h` 及 174 项既有批准测试零改动。`M2-D03` 与 `M2-D04` 运行期核销结论交第 4 轮独立 L2 审核者复核裁定；`M2-D04` 跨层持久化与切流归 Step M6，正式牌库、实机、Shipping 及 `M2-D05` 沿用 [DEFERRED.md](../../DEFERRED.md)。
