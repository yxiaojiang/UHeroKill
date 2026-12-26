## 第 6 轮｜Step M5 整改 M5-R1-01、03（正式与演示配装运行期等价结算、台账 120/130/155 精确补强与概率来源实际扣次全链）· 2026-12-25 · Executor · Review Tier `L2`

按三轮保留硬规则，写入第 6 轮前已先将 Step M5 第 3 轮完整归档至 [`archive/2026-12-25_StepM5_第3轮整改与独立复审审核/`](../../archive/2026-12-25_StepM5_第3轮整改与独立复审审核/INDEX.md) 并更新 [`archive/INDEX.md`](../../archive/INDEX.md)。本轮按 [REVIEW.md](REVIEW.md) 第 5 轮独立复审意见整改仅余的 2 项 P1（`M5-R1-01`、`M5-R1-03`），保留已核销项 `02`/`04`/`05`/`06`/`07`/`08`、`M2-D03` 与既有 446 项测试零缺失，新增 3 项专项验收回归（446 → **449** 全绿）；隔离副本 `Temps/M5R2AuditProbe` 的 `HeroKill.AuditR5.ProbabilityQuota`、`AuditR4`（2 项）、`AuditR3`（6 项）与 `AuditR2.Counterexamples` 共 10 项全部通过（原始双精准用例保留未改并按同组拒绝规则核验）。

### 逐项整改与统一入口清单

1. **`M5-R1-03`｜概率来源实战统一扣次、区分本次已锁定许可与下次机会**
   - **统一判定与扣次收口**：在 [HKProbabilityRuntime.h](../../../Source/HeroKillCore/Public/Kernel/HKProbabilityRuntime.h) / [HKProbabilityRuntime.cpp](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp) `FHKProbJudgmentRecord` 补充 `SourceInstanceId`；在 [HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) 新增统一包装入口 `EvaluateCombatProbBatchWithQuota`，将战斗四处概率判定入口（攻防精准/盾、强化、伤后 0～4 阶段、群攻）全部收口：仅对 `EvaluateHookBatch` 新产出的有效机会记录通过 `Registry.TryConsumeQuotaWithLimit(SourceInstanceId, GetEffectiveTurnLimitForInstance(*Inst), ...)` 真实扣减来源额度（条件跳过与挂起恢复去重项不进入新记录，绝不误扣或重扣）。
   - **区分已锁定本次许可与下一次机会**：`EvaluateCombatPostDamageProb` 在 `PrepareStage` 判定时已为该次有效机会锁定并扣次；批内挂起恢复继续执行余项时，重验来源活跃态、持有席存活、世代与多令牌封锁（不再因本次刚扣完的额度误杀已锁定的本次机会），同时下一次机会在 `CollectActiveProbSourcesForHooks` 中即被 `HasAvailableQuotaWithSeals` 拦截。
   - **单文件行数均衡**：将只读辅助 `GetEffectiveTurnLimitForInstance` 与 `HasAvailableQuotaWithSeals` 归入 [HKBattleFlowDiagnostics.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp)，保持全工程手写文件严格 `< 1000` 行。
   - **实测与回归**：[HeroKill.M5.R6.03_ProbSourceQuotaConsumptionAndReset](../../../Source/HeroKillTests/Private/HeroKillM5R6VerificationTest.cpp) 验证同回合两次出杀真实扣次（`UsedThisTurn=1`、技能流 `=1`、自然分母 `=1`）、目标无坐骑时霸王弓条件跳过不扣次（`UsedThisTurn=0`）、限次 1 吸血在贪 M06 挂起恢复后仍完成本次已锁定许可回血至 4 且不重扣（`UsedThisTurn=1`），以及推进回合后 `S09` 重置 `UsedThisTurn` 可再判与整局上限 `LimitPerMatch=2` 拦截第 3 回合。

2. **`M5-R1-01`｜正式与演示配装运行期等价断言与台账 120/130/155 精确补强（`M2-D04` 运行期对照）**
   - **正式/演示配装直接驱动新内核运行期结算**：新增 [HeroKill.M5.R6.01_S27OfficialDemoLoadoutRuntimeEquivalence](../../../Source/HeroKillTests/Private/HeroKillM5R6VerificationTest.cpp)：
     - **正式模式**：以 `FHeroKillSingleHeroLoadoutValidator::Validate(EHeroKillLoadoutMode::Official)` 校验五星十级无主印 `HERO_S27_A + SSEAL_OFFICIAL_ACT`（零诊断、`ActiveSupportModifierCount=1`），由校验通过的正式配装直接驱动新内核 2 席与 3 席真实结算，断言 `FHeroKillProbPipeline::TryEvaluate` 与新内核实盘 `Rec.FinalThreshold == 4900`（`1000 + 3900`）、锁定修正日志包含 `MOD_OFF_ACT_PROB`、额外摸牌生效且双人/三人运行期结果一致。
     - **演示模式**：以 `EHeroKillLoadoutMode::Demo` 校验同印双槽 `SSEAL_ORPHAN`（2 条 `Inactive: TargetSkillMissing`）与未消费数值参数 `SSEAL_UNSUP_NUM`（`Inactive: UnsupportedNumericParam`），同步验证新内核 `GetSeatOrphanDiagnostics`（2 条 `InactiveOrphan`）与 `ResolveSeatSkillSnapshot`（`UnconsumedNumericParam`）诊断一致。
   - **迁移台账 120、130、155 精确补强**：新增 [HeroKill.M5.R6.02_Ledger120_130_155ExactKernelParity](../../../Source/HeroKillTests/Private/HeroKillM5R6VerificationTest.cpp)：
     - **台账 120**：不同等级（Lv1/Lv2）同名辅印在独立策略下保留全部 **6 项修正**，覆盖与限幅后流水线与新内核实盘最终阈值均为 **4500**，换槽前后 `Pipe.Log` 与实盘阈值 100% 一致。
     - **台账 130**：实杀命中前（`A07`）强制增伤与被闪后（`M06` 旁观）强制摸牌均挂 `CostDiscardDelta=+1` 辅印，确认强制成本隔离（有效费用为 0）：不闪时零弃牌共伤 2 点，出闪时零弃牌额外摸 1 牌。
     - **台账 155**：舍身直接分配按实际交互无条件断言三席观察者视图（公开手牌数一致、新增暗牌实体仅接收席可见且不泄露给旁观席、不新增发动者 `M07` 空手）。

### 隔离副本 `Temps/M5R2AuditProbe` 对照复跑结果

同步最新 `Source/HeroKillCore` 至 `Temps/M5R2AuditProbe`（保留审核者原用例完全未改，`PROBE_BUILD_EXIT=0`），运行 `Automation RunTests HeroKill.Audit;Quit`（[副本报告](../../../AutomationReports/M5_R6_Probe/index.json) · [副本日志](../../../AutomationReports/M5_R6_Probe.log)）：
- **`HeroKill.AuditR5.ProbabilityQuota` → `Success`**（同回合两次出杀 `UsedThisTurn == 1`、技能流 `== 1`、自然分母 `== 1`）。
- **`HeroKill.AuditR4.*` 2/2 全绿**（`ListenerCost`、`ProbLock`）。
- **`HeroKill.AuditR3.*` 6/6 全绿**（`Sources`、`Payment`、`Resume`、`Quota`、`Pindian`、`Terminal`）。
- **`HeroKill.AuditR2.Counterexamples` → `Success`**；保留未改的 `HeroKill.AuditR2.Lifecycle` 仅余第 746 行原始双精准断言，按同组拒绝规则核验符合预期。

### 原工程五项门禁（Step M5 第 6 轮）

1. **全中文注释契约**：新增与修改源码全部中文注释，生产代码零审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 314 个手写文件，最长 997 行（`HKBattleFlowTurns.cpp` 997 行、`HKBattleFlowSealsAndProb.cpp` 989 行、`HKBattleFlowKernel.cpp` 959 行、`HKBattleFlowCardIO.cpp` 951 行、`HKBattleFlowWindows.cpp` 918 行）。摘要：`ERROR 0 / WARN 0 / INFO 44`。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../../../AutomationReports/M5_R6_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/M5_R6"` 退出码 `0`。逐名对照上轮 446 项（`MISSING=0`, `ADDED=3`），共计 **449/449 全绿**（0 失败、0 警告、0 漏跑），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../../../AutomationReports/M5_R6/index.json) · [运行日志](../../../AutomationReports/M5_R6.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`。

### 未验证边界

限本机无头、隔离战斗内核与纯内存自动化夹具；`HeroKillBattle.h` 及 174 项既有批准测试零改动。`M2-D04` 运行期核销结论交第 6 轮独立 L2 审核者复核裁定；`M2-D04` 跨层持久化与切流归 Step M6，正式牌库、实机、Shipping 及 `M2-D05` 沿用 [DEFERRED.md](../../DEFERRED.md)。
