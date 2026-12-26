# 独立审核记录（REVIEW · 归档）

## 第 5 轮｜Step M5 · 2026-12-25 · Reviewer · L2 · REJECTED

复核 `codex/architecture-eval` 的 `8db7ee1` 加第 5 轮工作树，含 7 个未跟踪源码与夹具文件。P0 0 项，P1 2 项 `OPEN`，P2 0 项。依据[正式计划](../../../.claude/Plan.md#L127)、[007 采纳决定](../../../PlanDocs/HK-CORE-007/PROPOSAL.md#L87)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)及[延期清单](../../DEFERRED.md)。

### P1｜仍待整改

1. **M5-R1-01 · OPEN**　双牌费用与错误重试已修复。[提交策略](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L400)允许监听费用数组，[费用预检](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L571)先验牌再递增序号。独立 ListenerCost 通过，[R5.01](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L90)覆盖张数、重复、他人牌、零费用与合法重试。剩余阻断为运行期配装联验及迁入断言。
   - [R5.02](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L155)直接构造 `FHKSealSlotBinding`，比较 2 席与 3 席，预填精准阈值 9999。批准的 [S27 正式模式](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L63)要求同一五星十级无主印夹具实际应用 1000 + 3900 = 4900、锁定修正日志及额外摸牌，[演示模式](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L188)要求同印双槽、孤儿和未消费参数诊断。[M2 迁入](../../../Source/HeroKillTests/Private/HeroKillM2MigrationRegressionTest.cpp#L321)已验单将预检与注册。请让正式/演示配装结果驱动新内核真实结算，保留双人/三人对照，核对实际阈值、修正日志、收益及诊断。**M2-D04 运行期仍待核销**。
   - [执行记录台账](IMPLEMENTATION.md)已列出编号，但部分引用未覆盖原断言。120 的[原例](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L469)要求不同等级同名辅印保留 6 项修正、覆盖与限幅、最终阈值 4500 和换槽日志一致。R4.01 只比快照键序，R4.02 比独立来源的摸牌、血量和判定次数。130 的[原例](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L576)要求实杀伤前增伤与被闪后摸牌的强制费用隔离，[R3.01](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L103)只验主动技和 H07 监听。按原例补新内核断言，逐项定位并核对 115～130、155 的适用分支。R5.02 已补攻心、五谷和舍身直分，舍身旁观断言受 `HasOpenRequest()` 条件保护，须按实际交互验证逐席可见结果。

2. **M5-R1-03 · OPEN**　上轮挂起封锁反例已修复。[批内重验](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L713)核对实例、世代、封锁和额度，独立 ProbLock 通过，[R5.03](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L297)覆盖卸印、重装和满血失效。**实测** [ProbabilityQuota](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L1049)复用 R5.03 的限次 1 精准来源，以辅印放行同回合第二次出杀。两次出杀均成功，每次结算后 `UsedThisTurn` 均为 0，技能流累计消耗 2 次，自然分母未保持 1。
   - [收集](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L400)只读额度，四处概率判定均未为该来源消费额度。[R5.03 第 419 行](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L419)用 `const_cast` 手动耗尽额度，验证了过滤，绕过了真实扣次。统一判定与来源限次提交，定义有效机会的扣次时点，区分已锁定的本次许可与下一次机会。验自然成败、跳过、挂起恢复不重扣、按回合重置与整局上限，复跑同回合两次出杀并对账随机流与漏斗。

### 独立证据与交接

- [第 2 轮归档](../2026-12-25_StepM5_第2轮整改与独立复审审核/INDEX.md)与[根索引](../INDEX.md)已核对，审核、实施、问题编号与相对链接齐全。活动区保留第 3～5 轮。此前核销的 02、04、05、06、07、08 及 M2-D03 维持结论。
- UE 5.4.3 `Build.bat HeroKillEditor Win64 Development` 检查退出 0，目标已是最新。原工程无头 `Automation RunTests StartsWith:HeroKill;Quit` 完成码及进程均为 0。**446/446 Success**，0 错 0 警，含 S19B.Fuzz，逐名核对 405 基线及上轮 443 项均缺 0，新增 3 项。[报告](../../../AutomationReports/M5R5Audit/index.json) · [日志](../../../AutomationReports/M5R5Audit.log)
- 隔离副本与原工程 `Source/HeroKillCore` 逐文件一致。[原始 10 项复跑](../../../AutomationReports/M5R5AuditProbe/index.json)中 R4 两项、R3 六项、R2.Counterexamples 通过。R2.Lifecycle 仅余第 746 行双精准开局成功断言，按[同组重复拒绝](../../../PlanDocs/HK-CORE-006/MAPPING.md#L76)应拒绝，保留原始断言。仅在副本追加 ProbabilityQuota，增量编译退出 0，[独立新对照](../../../AutomationReports/M5R5AuditCases/index.json) 4 条失败断言，UE 完成码 -1，进程 255。
- `StaticGuard.bat` 退出 0，313 文件最长 997 行，ERROR 0 / WARN 0 / INFO 44。核对工作树、未跟踪文件及 `git diff --check`、`git diff --cached --check`，差异检查通过。Git 有全局 ignore 权限提示。证据限本机无头和内存夹具。

**交接**　执行者按 01、03 统一整改，复跑 `HeroKill.AuditR5.ProbabilityQuota` 和既有回归。第 6 轮写入前先完整归档第 3 轮并更新索引。持久化与切流归 M6，M2-D05 归 Step 39。
