# Step M5｜执行记录（IMPLEMENTATION · 归档）

## 第 5 轮｜Step M5 整改 M5-R1-01、03（多张监听费用统一校验与零副作用重试、伤后概率挂起后来源重验、台账与 M2-D04 运行期对照）· 2026-12-25 · Executor · Review Tier `L2`

按三轮保留硬规则，写入第 5 轮前已先将 Step M5 第 2 轮完整归档至 [`archive/2026-12-25_StepM5_第2轮整改与独立复审审核/`](../2026-12-25_StepM5_第2轮整改与独立复审审核/INDEX.md) 并更新 [`archive/INDEX.md`](../INDEX.md)。本轮按 [REVIEW.md](REVIEW.md) 第 4 轮独立复审意见统一整改仅余的 2 项 P1（`M5-R1-01`、`M5-R1-03`），保留已核销的 `02`/`04`/`05`/`06`/`07`/`08`、`M2-D03` 与既有 443 项测试零缺失，新增 3 项专项验收回归（443 → **446** 全绿）；隔离副本 `Temps/M5R2AuditProbe` 的 `HeroKill.AuditR4` 两项与 `AuditR3` 六项、`AuditR2.Counterexamples` 共 9 项全部通过（原始双精准用例保留未改并按同组拒绝规则核验）。

### 逐项整改与统一入口清单

1. **`M5-R1-01`｜多张监听费用统一校验、错误提交零递增序号与台账/`M2-D04` 运行期对照**
   - **区分费用数组与转化底牌数组**：在 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) `ValidateDecisionSubmissionPolicy` 中明确将 `EHKFlowRequestKind::WindowSkillConfirm`（可选监听多张弃牌费用）与 `EHKFlowRequestKind::DamageRevengeChoice` 归入非转化费用数组白名单，同时继续对决斗/出闪/群攻等非转化响应严格禁止多底牌数组。
   - **先全量校验、后递增序号**：在 [HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) `HandleWindowDecision` 将费用张数、去重、持有席与牌区（手牌/装备区）校验全部前置到 `NextEventId++` / `NextBatchId++` / `NextCommitSeq++` 之前，并补充 `EffCostCount == 0` 拒绝附加费用牌，保证任何错误提交零副作用保留原请求、序号、额度与预算，重试与直接合法提交完全等价。
   - **实测与回归**：
     - [HeroKill.M5.R5.01_MultiCardListenerCostAndZeroSideEffectRetry](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp) 验证基础弃 1 + 辅印 +1 = 2 张监听费用：张数不足、重复牌、他人牌均被拒绝且 `TestOnly_GetNextIds()` 零递增，合法重试（弃 2 摸 1）与直接合法提交最终内部序号 100% 一致；另验 `CostDiscardDelta = -1` 零费用拒绝附带牌与无牌成功。
     - [HeroKill.M5.R5.02_S26S27DualModeLoadoutAndS28BMixedObservers](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp) 补齐 S26/S27 双模式（双人/三人）主辅印四象限从配装到开局运行期联验（含孤儿诊断与宿主恢复、等价换槽不变性）及 S28B 攻心、舍身直分与五谷丰登混合观察者脱敏/公开投影完整对照。

2. **`M5-R1-03`｜伤后概率批内挂起恢复后逐项来源重验与限次口径统一**
   - **保留来源身份并逐项重验**：在 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) `FDamageContext::FPostDamageStageItem` 新增 `SourceInstanceId` 与 `SourceGeneration`；[HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) `PrepareStage` 写入来源实例与世代，并在恢复执行循环中每项写入前实时核验 `bActive`、`bOwnerAlive`、`SourceGeneration`、`DisableTokens.IsEmpty()` 与 `HasAvailableQuotaWithSeals(*LiveInst)`；挂起期间被封锁、卸印或重装新世代的旧项立即调用 `FinalizeNow(Item.Record, false)` 唯一记为 `TargetLost`（`EffectsApplied == 0`），不执行效果。
   - **统一登记与收集限次口径**：同步将 [HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) `TryBindAndValidateProbSource` 与 `CollectActiveProbSourcesForHooks`（含显式来源与独立辅印）统一收口至带辅印快照的有效回合/整局限次检查，额度耗尽后收集即过滤，不再误掷骰。
   - **实测与回归**：[HeroKill.M5.R5.03_ProbResumeSourceRevalidationAndQuotaSync](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp) 分别验证杀之贪 M06 挂起期间对吸血来源执行多令牌封锁、卸除独立辅印、重装新世代、补满血失效 4 种场景（均不回血、`EffectsApplied == 0`、`TargetLost == 1`、三流隔离），以及显式概率来源额度耗尽后收集零耗技能流。

### 迁移台账（115～130、155 与 S26/S27 运行期）新内核逐项断言对照

| 台账编号与旧用例 | 新内核等价验证用例与断言位置 |
| --- | --- |
| 115 `S24.Seals.AtomicSlotsBindingsAndLevel` | [R2.02](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L175)、[R4.01](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)（1 主印+N 辅印原子装载、越界/重复槽拒绝、等级生效） |
| 116 `S24.Seals.DuplicatePoliciesAndIsolation` | [R2.02](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L175)（`Reject`/`Merge`/`Independent` 策略与冲突回滚） |
| 117 `S24.Seals.MainSealLevelAtConfirmation` | [R4.01](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)（主印授技 M06 挂起期间卸主印，仍按确认期锁级 2 结算） |
| 118 `S24.Seals.MainSourceDequeueAndConfirm` | [R4.01](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)、[R5.01](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L56)（主印卸除后失活拒绝、挂起封锁失效重验） |
| 119 `S24.Seals.SkillIdAndSlotIsolation` | [R2.02](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L175)、[R5.02](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（跨技能/跨槽位隔离与孤儿诊断恢复） |
| 120 `S24.Seals.StableModifierKeysAndLevelOverrides` | [R4.01](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)、[R4.02](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L305)（按稳定业务键排序，换槽键序与数值完全一致） |
| 121 `S24.Seals.TargetScopePreviewAndSettlement` | [R2.01](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R3.01](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L57)（射程/目标数/限次预检与真实结算） |
| 122 `S25.Seals.AppendedSubEffectBudgetAndOrder` | [R2.01](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R5.02](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（追加子效果稳定优先级与预算截断） |
| 123 `S25.Seals.CostModificationAcrossConvertAndTriggers` | [R5.01](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L56)、[R4.03](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L409)（监听费用加减、零费用与转化底牌约束） |
| 124 `S25.Seals.EquivalentSupportSlotSwapInvariance` | [R4.01](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)、[R4.02](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L305)、[R5.02](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（等价换槽后快照、手牌、体力、三流与漏斗全一致） |
| 125 `S25.Seals.FourQuadrantAndTargetDeath` | [R2.01](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R5.02](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（四象限实盘结算与目标阵亡截断） |
| 126 `S25.Seals.NestedSuspendAppendedOrderAndBudget` | [R2.01](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R4.02](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L305)（嵌套挂起后按游标恢复余项与根预算守恒） |
| 127 `S25.Seals.NumericDistanceTargetCountAndDiagnostics` | [R2.01](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R2.02](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L175)（数值/距离/目标数修正与诊断留证） |
| 128 `S25.Seals.PrecheckAppendedEffectsAndTimings` | [R2.01](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R3.01](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L57)（开局预检、主动技与伤后追加时机） |
| 129 `S25.Seals.QuotaCostConditionAndSubEffectEdges` | [R4.01](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)、[R5.01](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L56)（限次+1/第3次拒绝、多张费用校验与重试等价） |
| 130 `S25.Seals.RealStrikeMandatoryCostIsolation` | [R3.01](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L57)（强制主动技/强制监听成本隔离零弃牌） |
| 155 `S28B.Observer.PindianGongxinHarvestSheshen` | [R2.05](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L418)、[R3.03](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L290)、[R4.01](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L218)、[R5.02](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L216)（暗拼、攻心、五谷、舍身、无懈零泄密与实际装备/判定区投影） |
| 131/132/142 `S26/S27` 运行期四象限联验（`M2-D04`） | [R5.02](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（双人/三人双模式主辅印四象限开局绑定、孤儿诊断恢复与独立辅印实战；跨层持久化与切流归 M6） |

### 隔离副本 `Temps/M5R2AuditProbe` 对照复跑结果

同步最新 `Source/HeroKillCore` 至 `Temps/M5R2AuditProbe`（保留审核者原用例完全未改，`PROBE_BUILD_EXIT=0`），运行 `Automation RunTests HeroKill.Audit;Quit`（[副本报告](../../../AutomationReports/M5_R5_Probe/index.json) · [副本日志](../../../AutomationReports/M5_R5_Probe.log)）：
- **`HeroKill.AuditR4.*` 2/2 全绿**：`ListenerCost`（两张费用支付成功、弃 2 摸 1 后手牌为 1）、`ProbLock`（M06 挂起封锁吸血来源后不回血且 `EffectsApplied == 0`）。
- **`HeroKill.AuditR3.*` 6/6 全绿**（`Sources`、`Payment`、`Resume`、`Quota`、`Pindian`、`Terminal`）。
- **`HeroKill.AuditR2.Counterexamples` → `Success`**；保留未改的 `HeroKill.AuditR2.Lifecycle` 仅余第 746 行原始双精准断言，按同组拒绝规则核验符合预期。

### 原工程五项门禁（Step M5 第 5 轮）

1. **全中文注释契约**：新增与修改源码全部中文注释，生产代码零审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 313 个手写文件，最长 997 行（`HKBattleFlowSealsAndProb.cpp` 997 行、`HKBattleFlowTurns.cpp` 997 行、`HKBattleFlowKernel.cpp` 959 行、`HKBattleFlowCardIO.cpp` 951 行、`HKBattleFlowWindows.cpp` 918 行）。摘要：`ERROR 0 / WARN 0 / INFO 44`。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../../../AutomationReports/M5_R5_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/M5_R5"` 退出码 `0`。逐名对照上轮 443 项（`MISSING=0`, `ADDED=3`），共计 **446/446 全绿**（0 失败、0 警告、0 漏跑），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../../../AutomationReports/M5_R5/index.json) · [运行日志](../../../AutomationReports/M5_R5.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`。

### 未验证边界

限本机无头、隔离战斗内核与纯内存自动化夹具；`HeroKillBattle.h` 及 174 项既有批准测试零改动。`M2-D04` 运行期核销结论交第 5 轮独立 L2 审核者复核裁定；`M2-D04` 跨层持久化与切流归 Step M6，正式牌库、实机、Shipping 及 `M2-D05` 沿用 [DEFERRED.md](../../DEFERRED.md)。
