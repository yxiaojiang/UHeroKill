# 独立审核记录（REVIEW）· 第 3 轮归档

## 第 3 轮｜Step M5 · 2026-12-25 · Reviewer · L2 · REJECTED

审核 `codex/architecture-eval` 上的 `8db7ee1` 加第 3 轮工作树，含 5 个未跟踪源码及夹具文件。P0 0 项，P1 4 项 `OPEN`，P2 0 项。本轮核销 2 项。依据[正式计划](../../../.claude/Plan.md#L127)、[008 采纳范围](../../../PlanDocs/HK-CORE-008/PROPOSAL.md)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)及[延期清单](../../DEFERRED.md)。

### 独立验证

- UE 5.4.3 `Build.bat HeroKillEditor Win64 Development` 按执行记录参数复查，目标已是最新，退出 0。无头 `Automation RunTests StartsWith:HeroKill;Quit` 完成码与进程均为 0。**439/439 Success**，0 错 0 警，含 S19B.Fuzz。逐名对照 405 基线及上轮 433 项均缺 0，本轮新增 6 项。[独立全量报告](../../../AutomationReports/M5R3Audit/index.json) · [运行日志](../../../AutomationReports/M5R3Audit.log)
- 逐文件比对隔离副本 `Temps/M5R2AuditProbe` 与原工程 `Source/HeroKillCore` 内容一致。保留两项原始审核用例，仅在副本追加 6 项对照，增量编译退出 0。首次按不完整层级前缀筛选未命中，改用 `Automation RunTests HeroKill.Audit;Quit`，最终发现 8 项，2 项通过，6 项失败，UE 完成码 -1，进程 255。原始 Lifecycle 仅余 1 条预期与规则相反的断言，另有 **5 项新用例共 10 条失败断言**。下文按业务原因归入原问题 ID。[隔离报告](../../../AutomationReports/M5R3AuditCases/index.json) · [日志](../../../AutomationReports/M5R3AuditCases.log) · [审核用例](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L618)
- `StaticGuard.bat` 退出 0，311 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 43。核对源码、测试差异和未跟踪项，`git diff --check` 与 `git diff --cached --check` 通过。Git 有用户全局 ignore 权限及换行提示。证据限本机无头、内存夹具及源码审阅。

### 已核销

- **M5-R1-05 · RESOLVED**　[无懈私有选项](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L65)使用独立令牌计数器。原始 Counterexamples 通过，暗牌交换后席 0 的后续盲选令牌均为 9001。[R3.03](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L290)另验公开序号、日志和旧令牌拒绝。装备数组对照为空，判定区及 S28B 混合观察者迁入证据仍随 01 核对。
- **M5-R1-07 · RESOLVED**　[拼点恢复](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L251)将开局资格与已提交续点分开，[S13](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L352)修正伤害归属参数。原始 Lifecycle 的末牌 M07 挂起恢复通过，S13 一次、弃牌两张。另跑[非末牌对照](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L904)，两席 M06 共两次、M07 零次，S13 挂起取一张后仅回收一张。延时放置、传递和嵌套分配沿用上轮通过证据。

### P1｜仍待整改

1. **M5-R1-01 · OPEN**　G01～G05 顺序、G03 发牌明细、主动技预检及动态光环已有通过证据。**实测** [Quota](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L874)以可选 H07 监听、基础限次 1 加辅印 1 连续受伤两次。两次均询问且确认返回成功，手牌从 1 增至 2，预期 3。[候选筛选](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L63)使用修正额度，[确认](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L515)和[支付后恢复](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L305)仍按原始额度判失效。R3.01 仅测强制监听。统一候选、确认、支付后及扣次的有效额度和费用口径，补可选、带费用、挂起后失效及第三次拒绝对照。
   - [主印绑定](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp#L84)登记为 Aura，[主动技能表](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L165)只从独立配置登记原生技能。现有测试没有证明主印单独授技、确认锁级与失活，也缺台账 115～130、155 及 S26/S27 运行期逐项对照。补真实主印、独立辅印、等价换槽、五处资格重验和带实际装备、判定区、暗牌交互的逐席投影。**M2-D04 运行期仍待核销**。

2. **M5-R1-03 · OPEN**　逐有效命中强化、群攻牌种与反伤延迟结清已有通过证据。原始 Lifecycle 第 746 行仍要求双精准开局成功，按[同组重复拒绝](../../../PlanDocs/HK-CORE-006/MAPPING.md#L76)应拒绝，独立 Sources 对照确认显式双精准已拒绝，单枚独立辅印在实战判定一次。以下两处仍阻断。
   - **实测** [Sources](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L760)中，显式精准加独立精准、两枚不同名的同组独立精准均可开局。[重复检查](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L28)仅遍历显式来源，[独立辅印](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L366)在结算时另行合并。开局及运行期配装、登记须共享同席组键校验，验异组独立、跨席允许、失败原子回滚和失活后重装。
   - **实测** [Resume](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L831)同一杀伤触发杀之贪与吸血，贪摸牌后 M06 挂起。放行后摸牌一次，攻击者仍为 3/4，吸血生效计数缺失。[阶段 0](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L566)在批内执行前已推进至阶段 1，第 598 行挂起返回后丢失余项。保存批内游标和已判结果，子树结清后重验并继续，确保每项唯一结清。按[28C-11](../../../PlanDocs/HK-CORE-006/Steps/28C-11.md#L41)补多次挂起、三流与漏斗对照、真实等价换槽和全抵消/仿用独立判定。

3. **M5-R1-06 · OPEN**　决斗 1/2/3 张约束及原始三牌拒绝已通过。**实测** [Payment](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L798)将同样的双底牌限制用于主动转杀，单张提交成功，手牌 2→1、已用次数 0→1。另设仅红桃，黑桃加红桃仍成功。[响应收集器](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L666)验证数量和有效花色，[主动出杀](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L203)及[锦囊转化](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L109)直接调用来源授权。将底牌约束下沉至主动和响应共用的支付预检，验单转、双牌、装备区、有效花色及颜色、零底牌、超距和重试，失败保留原请求、牌区、额度及预算。

4. **M5-R1-08 · OPEN**　[R3.06](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L454)已覆盖 12 类精确栈顶，流失、死亡确认、延时三类采用受限直接压帧，其余经业务入口。流失池槽释放已修复。**实测** [Terminal](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L947)从首回合推进到 T05 监听挂起后注入敌席死亡，胜负为我方胜，帧栈与池槽均归零，但 `TestOnly_HasPendingContinuations()` 仍为真。[推进阶段](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L597)留有 `Phase_AfterT05`，[终局清理](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L505)未清 `TurnResumeStep`。统一清理阶段、回合和根续点，补真实挂起后终局与[05.22](../../../PlanDocs/HK-CORE-006/Steps/28C-05.md#L169)对照。**M2-D03 仍待核销**。

**交接**　执行者按 01、03、06、08 整改。第 4 轮写入前先完整归档第 1 轮并更新归档索引。保留原始审核用例，按同组拒绝口径复验，回写执行记录及状态后交第 4 轮 L2。持久化与切流归 M6，M2-D05 归 Step 39。
