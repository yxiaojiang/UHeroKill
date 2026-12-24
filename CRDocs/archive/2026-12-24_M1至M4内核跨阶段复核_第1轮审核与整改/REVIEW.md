# 独立审核记录（REVIEW · 归档副本）

## M1～M4 跨阶段复核第 1 轮（2026-12-24，L2）

**REJECTED，0 P0、6 P1、2 P2**。基线 `codex/architecture-eval` 的 `0da850e`，检查 `d565416..0da850e` 的 Core 差异、接口、调用链及测试。此次是新增的跨阶段审查，保留 [M4 历史终审](../2026-12-24_StepM4_第7至9轮整改与终审通过审核/INDEX.md)。路径行号相对于 [Private/Kernel](../../../Source/HeroKillCore/Private/Kernel/)。依据为 [007 构件 1～5](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#L56)、[正式承接](../../../PlanDocs/HK-CORE-007/REQUIREMENTS.md) 和 [05-E](../../../PlanDocs/HK-CORE-006/Steps/28C-05.md#L124)。

### 阻断问题

1. **KA-R1-01 · P1 · OPEN　挂起时可插入外部操作，导致原请求无法恢复。** `HKVitalityFlow.cpp:84–114`、`HKJudgmentFlow.cpp:35–75`、`HKSpecialInteractionFlow.cpp:8–44` 把非空栈当作内部调用凭据。探针 Mode 3 在 H12 确认请求挂起时，外部 TryLoseHp 成功把席 1 从 4 扣至 3，序号仍为 1。再提交 TryBeginJudgment 成功压栈，原请求放弃被 `HKBattleFlowKernel.cpp:858` 拒绝，栈深 2。Advance 遇开放请求也会直接返回等待。特殊交互同形路径经静态检查。将公开根入口与内部压子帧分开，统一拒绝挂起中的外部写入。复验各入口拒绝后原序号、体力、事实、预算、栈均不变且原答复能继续，合法防具嵌套判定仍可用。
2. **KA-R1-02 · P1 · OPEN　父帧引用跨扩容，故障清栈后仍读栈顶。** 静态调用链，未实测崩溃。`HKBattleFlowKernel.cpp:762–777` 传入 TArray 元素引用。`HKJudgmentFlow.cpp:376–389` 通过 CommitCardMove → PublishAndPushWindow → PushFrame（`HKBattleFlowKernel.cpp:489`）可能扩容，随后仍写 Frame.Step、读 Frame.EventId。UE 5.4.3 `Containers/Array.h:356` 明示元素引用失效风险。类似地 `HKBattleFlowWindows.cpp:622,715–727` 在费用子窗追加 WindowPool 后写旧 Ctx。另有自动监听发伤害（611–614、807），预算不足时 PushFrame → SealFault 清空栈（455），返回仍调用 Last()。改为压栈前保存续点、按索引和事件号重新取值、显式传回故障并先判空。验收需强制跨容量翻牌和费用子窗，以及 H12 自动伤害恰少一格时只封口、不读空栈。
3. **KA-R1-03 · P1 · OPEN　监听费用与整局限次可绕过。** `HKBattleFlowWindows.cpp:22–30,578–612,688–718,753–756,891–894` 漏整局限次，扣额失败仍执行，选牌费用只存在于确认分支。Mode 1 可选监听要求弃一张、关闭确认，初始一手牌，支付体力触发摸一后手牌变 2，无选牌。Mode 2 关闭费用、LimitPerMatch=1，两次 H12 后手牌 1→2→3。复用 `HKSourceRegistry.cpp:466–512` 的双限额，在出队、确认、费用子树返回时复核。矛盾定义应拒绝或强制进入支付流程。补齐额度不足零收益、无费用牌不询问、成功计次与子树抢占额度的测试。
4. **KA-R1-04 · P1 · OPEN　专项依赖未进入实际排序。** `HKControlledNestingKernel.cpp:104–105,338–352` 校验并计算边序，M4 `HKBattleFlowKernel.cpp:149–159,265` 仅保存配置，`HKSourceRegistry.cpp:623` 只读注册项的 SpecialDepOrder。Mode 5 配置 Z_FIRST 先于 COST_DRAW，同席同级强制监听实际按名称反序执行。Mode 6 自环也开局成功。共用依赖校验和排序计算，补同席、跨席、链式、环路及无边默认席序对照。
5. **KA-R1-05 · P1 · OPEN　子串判断混淆杀与闪。** `HKBattleFlowWindows.cpp:342–368` 中 SHAN 同时包含 SHA，`HKStrikeFlow.cpp:143` 使用该判断。Mode 0 无转化授权时 CARD_SHAN 被当作 CARD_STRIKE 支付，手牌 1→0。决斗、借刀也调用相同判断（`HKTrickFlow.cpp:743,792`）。按定义的强类型角色或精确 ID 映射判断，转化需匹配来源及允许的目标角色。补原生杀、闪、相似名称、授权转化、错误角色拒绝后零支付。
6. **KA-R1-06 · P1 · OPEN　独立操作串用根号且根预算漏计。** `HKBattleFlowTurns.cpp:8–13` 创建根后经 `HKBattleFlowKernel.cpp:336–348` 清零预算，`HKVitalityFlow.cpp:97–102,130,209–233` 的流失仅重置诊断并沿用上次根号。Mode 4 无监听，先独立支付再独立流失，两次均完成，H12、H11/H13 的根号同为 2，两次 UsedCount 均为 0。统一根作用域创建和初次计费，已用业务帧承载根的路径不得双扣。补无监听、恰够、少一、跨挂起、独立连续根及同根子事实测试。

### 非阻断问题

- **KA-R1-07 · P2 · OPEN　推进契约分叉。** M1/M2 调用 `HKFrameAdvance.h:11–45`，M3 有独立回合实现，M4 自有 Advance（`HKBattleFlowKernel.cpp:636–644,795–818`），只设 4096 次兜底，未逐步校验真实进度和 WaitingInput 必有请求。各实现并存不代表单局运行多个循环。建议共用返回值校验，覆盖上下文内部游标变化，再把早期停滞、空等待和脚本消费断言跑在 M4 入口。
- **KA-R1-08 · P2 · OPEN　池槽仅失活，整局保留历史对象。** `HKBattleFlowKernel.cpp:273–310,494–518` 与 `HKBattleFlowWindows.cpp:171–181` 只按 bActive 统计，窗口持续 Add，失活对象仍持有投影等数据。未测得跨局泄漏。建议释放大字段并复用槽位，复用时校验世代。长局记录容量、活跃峰值、实际分配字节，区分历史事实和临时帧。

### 参考与验证边界

- 对照 [研究版本](../../../PlanDocs/HK-CORE-007/RESEARCH.md)。本地 123 的 trigger_event.lua:124–125 逐次检查触发条件与次数，movecard.lua:47 先开移动前窗。M4 已复用来源注册、候选调度与统一移牌，实时复核有缺口。YGOPro Core `2ba354e` processor.cpp:38–76 的子任务优先和等待在栈顶驱动中可见，父续点存储仍有风险。XMage `1c23f48` GameState.java:1085–1093 的替代分工可在 B437 锁防伤后顺次弃牌看到（HKStrikeFlow.cpp:922–935），M1 的脚本消费验证尚不能证明 M4 组合路径成立。
- 原工程 RunHeadlessTests.bat [365/365](../../../AutomationReports/Run_20261224_135637_01f348/index.json)，与 M4 终审报告逐名比较无差异，StaticGuard 0 ERROR / 0 WARN / 42 INFO。独立副本 UE 5.4.3、MSVC 14.38.33145 编译退出 0。单个观察型探针 HeroKill.ReAudit.Probe 含 7 组输入，使用 R6 两席夹具、无洗牌、初始各一牌，读取 index.json 的 entries。探针运行成功仅表示采集完成。未修改原工程业务或测试，未重跑参考引擎、全矩阵、性能或发布包。M5/M6 及 [既有延期](../../DEFERRED.md) 保持原界限。
