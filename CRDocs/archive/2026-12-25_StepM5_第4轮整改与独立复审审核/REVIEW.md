# 独立审核记录（REVIEW）· 第 4 轮归档

## 第 4 轮｜Step M5 · 2026-12-25 · Reviewer · L2 · REJECTED

复核 `codex/architecture-eval` 的 `8db7ee1` 加第 4 轮工作树。P0 0 项，P1 2 项 `OPEN`，P2 0 项。本轮核销 2 项。依据[正式计划](../../../.claude/Plan.md#L127)、[008 采纳范围](../../../PlanDocs/HK-CORE-008/PROPOSAL.md)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)及[延期清单](../../DEFERRED.md)。

### P1｜仍待整改

1. **M5-R1-01 · OPEN**　上轮可选监听二次确认、单牌支付挂起失效、主印授技及锁级对照已通过。**实测** [ListenerCost](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L971)配置可选 H07 监听，基础弃 1 张，辅印再加 1 张。快照确认应付 2 张，进入 `WindowSkillConfirm`，提交本人两张手牌被拒。手牌仍为 2，预期弃 2 摸 1 后为 1。
   - [提交策略](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L399)把非转化数组一律挡在入口，只有 `DamageRevengeChoice` 例外。[监听支付](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L555)虽支持多张费用，却无法收到合法数组。按请求种类区分费用与转化底牌，统一合法张数、归属、去重及区域校验。错误费用应保留原请求、序号、额度和预算。[费用构造](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L571)在验牌前已递增事件、批次及提交序号，须一并验证拒绝后重试与直接合法提交等价。
   - [R4.01](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)补齐主印和装备/判定区投影。台账 115～130、155 仍需逐项给出新内核等价断言位置，尤其是 S26/S27 双模式配装到开局运行期联验、S28B 攻心/五谷/舍身混合观察者对照。现有 R4.01 只检查暗拼起问及公开牌区数量。**M2-D04 运行期继续延期**。

2. **M5-R1-03 · OPEN**　显式与独立辅印同组冲突、贪摸牌挂起后继续吸血、换槽及群攻对照通过。**实测** [ProbLock](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L1001)沿用上轮 Resume 的种子与牌局，唯一变化是杀之贪摸牌触发 M06 挂起时对吸血来源加封锁令牌。封锁成功，放行后仍从 3/4 回到 4/4，漏斗仍记生效。
   - [批内缓存](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L638)保留结果、钩子、技能名，[恢复执行](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L698)只检查席位及效果条件，未重验待执行来源。保留来源实例和世代，在每项写入前核对活跃、封锁、额度与实时资格。已提交效果保持一次结清，未提交项失效时按实际结果入账。补封锁、卸印、重装、目标失效与连续运行对照，核对三流及漏斗。另核对[显式登记](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L96)的限次与[实际收集](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L395)是否一致，避免只在注册时检查额度。

### 已核销

- **M5-R1-06 · RESOLVED**　[共用底牌约束](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L588)接入[主动出杀](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L250)、[锦囊](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L200)、[延时](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L109)与响应。独立 Payment 通过，双牌来源拒绝单牌，混色拒绝，原手牌和次数保留。[R4.03](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L409)另验装备限制、超距和合法重试。
- **M5-R1-08 · RESOLVED**　[统一清理](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L416)用于故障与终局，独立 Terminal 通过。[R4.04](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L518)覆盖阶段推进、结束出牌及主动技能挂起后注入终局。结合[真实混栈与同种请求隔离](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L271)、[12 类精确栈顶](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L454)及[非终局 B76/B289 对照](../../../Source/HeroKillTests/Private/HeroKillM5R2D03RealFramesTest.cpp#L194)，**M2-D03 核销**。范围为 05.16、05.18、05.22、05.23 的业务帧复验、跨帧隔离、终局清零及来源死亡。流失、死亡确认、延时三类栈顶使用受限压帧，终局注入与正常业务链分开取证。

### 独立证据与交接

- [第 1 轮归档](../2026-12-25_StepM5_第1轮多来源技能主辅印与概率统计初审/INDEX.md)及[根索引](../INDEX.md)已核对，执行记录、审核记录、8 个原问题 ID 及相对链接齐全。活动区保留第 2～4 轮。
- UE 5.4.3 `Build.bat HeroKillEditor Win64 Development` 检查退出 0，目标已是最新。原工程无头 `Automation RunTests StartsWith:HeroKill;Quit` 退出 0，**443/443 Success**，0 错 0 警，含 S19B.Fuzz。逐名核对 405 基线和第 3 轮 439 项，均缺 0，本轮新增 4 项。[全量报告](../../../AutomationReports/M5R4Audit/index.json) · [日志](../../../AutomationReports/M5R4Audit.log)
- 隔离副本与原工程 `Source/HeroKillCore` 逐文件一致。独立复跑[原始 8 项](../../../AutomationReports/M5R4AuditProbe/index.json)，R3 六项和 R2.Counterexamples 均通过，R2.Lifecycle 仅余第 746 行要求双精准开局成功的旧断言。按[同组重复拒绝](../../../PlanDocs/HK-CORE-006/MAPPING.md#L76)应拒绝，保留原始断言作历史对照。副本增量编译退出 0，新加[两项独立对照](../../../AutomationReports/M5R4AuditCases/index.json)均失败，共 4 条失败断言，UE 完成码 -1，进程 255。限本机无头和内存夹具。
- `StaticGuard.bat` 退出 0，312 文件最长 997 行，ERROR 0 / WARN 0 / INFO 44。核对工作树和 6 个未跟踪源码及夹具文件，`git diff --check`、`git diff --cached --check` 通过。Git 提示全局 ignore 读取权限及换行转换。

**交接**　执行者按 01、03 整改并复跑 `HeroKill.AuditR4` 两项对照。第 5 轮写入前先归档第 2 轮并更新索引。持久化与切流归 M6，M2-D05 归 Step 39。
