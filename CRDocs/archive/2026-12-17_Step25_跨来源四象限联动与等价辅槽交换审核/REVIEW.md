# 独立审核记录（REVIEW）

## Step 25 第 3 轮独立复审（2026-12-17｜Review Tier `L2`｜`APPROVED`）

审核基线为 Step 24 收口提交 `96999cb`。本轮逐项核查了前两轮指出的实现与回归缺口。`S25-R1-01` 至 `S25-R1-05` 全部核销为 `RESOLVED`，Step 25 当前范围通过。[Step 25 验收口径](../.claude/Plan.md#L224) · [第 3 轮送审记录](IMPLEMENTATION.md)

| 问题 ID | 原级别／复核结论 | 代码与独立复跑证据 |
| --- | --- | --- |
| `S25-R1-01` | `P1`／`RESOLVED` | 主动意图和提交都预检生效定义。转化技携带已匹配的追加子效果时明确拒绝；摸牌和回复的显式参数检查类型与取值。通过的 `PrecheckAppendedEffectsAndTimings` 覆盖转化追加、错误类型的摸牌和回复参数，以及确认前换入缺参辅印，断言诊断、手牌、计次和随机流。 [校验](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L32) · [意图入口](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L119) · [回归](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L179) |
| `S25-R1-02` | `P1`／`RESOLVED` | 正式事件栈内的强制加费监听者单独记为跳过，杀响应继续结算。通过的 `RealStrikeMandatoryCostIsolation` 由正式出杀意图、提交和响应覆盖 `Pass` 与 `Defend`，核对零额外弃牌、零计次、零随机消耗、原伤害结果及后续阶段可推进。转化改费及可选确认交费重试用例继续通过。 [触发入口](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L208) · [正式响应断言](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L692) |
| `S25-R1-03` | `P1`／`RESOLVED` | 追加列表随原父续体保留，嵌套子时点结束并弹栈后再执行。压栈前核对原父事件在栈顶，轨迹取实际父 ID。通过的 `NestedSuspendAppendedOrderAndBudget` 断言挂起期间追加项未执行，预算 3 时恢复后在原父事件下结算且清空栈和请求，预算 2 时仅在恢复并尝试分配追加事件时触发 `BudgetExceeded`，追加摸牌零提交。 [保存与执行](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L741) · [恢复入口](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L943) · [预算与顺序回归](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L799) |
| `S25-R1-04` | `P1`／`RESOLVED` | 参数消费按实际处理器判定。绑定诊断与运行时效果参数改写共享消费规则。通过的 `NumericDistanceTargetCountAndDiagnostics` 保留距离、目标数边界验证，并断言摸牌效果中无人读取的整数 `Damage` 被诊断为 `Inactive: UnsupportedNumericParam`、生效定义仍保留原值。 [消费规则](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L624) · [运行时改写](../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp#L180) · [诊断回归](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L557) |
| `S25-R1-05` | `P1`／`RESOLVED` | `EquivalentSupportSlotSwapInvariance` 逐次核对支付牌 ID、离手及进入弃牌堆，按实际成败断言绝对体力与手牌数，并要求至少一次自然成功。交换后的子事件轨迹、三路随机流、条件、计次、阈值及有效分母比对通过。四象限与目标阵亡用例保留双方成败、分母及回合和整局计次断言。 [交换断言](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L411) · [四象限断言](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L208) |

### 独立复跑与边界

| 检查项 | 结果 |
| --- | --- |
| UE 5.4.3 编译 | 刷新变更 C++ 文件修改时间后运行 `Tools\Scripts\BuildEditor.bat`。复编 11 个编译单元，重链 Core 和 Tests，共 16 项构建动作，退出 0、零错误零警告。实际引擎路径 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0。 |
| 全量无头测试 | 两次独立运行 `Tools\Scripts\RunHeadlessTests.bat`。首跑 129/130，`HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 的回环连接报 `WinError 10053`，UE 进程退出 255。复跑 **130/130**，进程与完成日志退出 0，0 警告、0 失败、0 漏跑、0 进行中。用例集合完整保留第 2 轮独立复跑的 128 项，新增 2 项 Step 25 用例。全部 9 项 `HeroKill.S25.*` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 两次均通过。本轮未确立首次回环中止的原因。 [首跑报告](../AutomationReports/Run_20261217_124804_00b146/index.json) · [全量复跑报告](../AutomationReports/Run_20261217_124839_bcf564/index.json) |
| 单文件行数与注释 | 扫描 Git 跟踪及未忽略的 146 个手写源码文件。最长为 `HeroKillS19ARegressionTest.cpp` 992 行，`HeroKillSkillRegistry.cpp` 981 行、`HeroKillSkillExecutor.cpp` 979 行、`HeroKillEventStack.cpp` 909 行、`HeroKillS25SealRuntimeGatesTest.cpp` 866 行。达到 1000 或 1500 行均为 0。增改注释使用中文。 |
| Git 格式 | `git diff --check` 与 `git diff --cached --check` 均退出 0。个别文件有 LF 转 CRLF 提示。3 份未跟踪源码通过 `git diff --no-index --check` 单独检查，无空白诊断。未发现构建产物进入跟踪或未忽略清单。 |

当前验收证据为本机 Windows Editor 无头合成夹具与固定种子的自然随机流。正式内容覆盖率、SQLiteCore 持久化、桌面 UI 与独立发布包按后续步骤验收。

### 给执行者的下一份提示词

> 读取 CRDocs。Step 25 第 3 轮 L2 复审已通过，按项目规则完成 Step 25 收口。更新 `.claude/Plan.md`、`SessionBrief.md` 与相关模块上下文，保存三轮审核、实施及报告索引，完成带步骤号的独立 Git 提交。切换任务前将 Step 25 活动记录归档到 `CRDocs/archive/` 并更新根归档索引。随后按 `.claude/Plan.md` 建立 Step 26 的 CRDocs 交接，范围为 SQLiteCore V1、故障恢复及配装回归。

---

## Step 25 第 2 轮独立复审（2026-12-17｜Review Tier `L2`｜`REJECTED`）

基线为 Step 24 收口提交 `96999cb`。独立复编与全量无头回归通过，逐项核查后 `S25-R1-01` 至 `S25-R1-05` 仍有 `P1` 残项。下表区分已复跑的断言与代码走查确认的反例。反例尚未纳入本轮 128 项自动化执行。[Step 25 验收口径](../.claude/Plan.md#L224) · [第 2 轮实施](IMPLEMENTATION.md)

| 问题 ID | 级别／结论 | 已核查的修复、仍缺的验收 |
| --- | --- | --- |
| `S25-R1-01` | `P1`／`OPEN` | **生效定义已接入预检，仍有追加项通过预检但不执行。** `PrecheckAppendedEffectsAndTimings` 通过，覆盖主动时点缺 `JudgmentColor` 与等待确认期间换入无效辅印，核对手牌、计次及技能随机流零消耗。仍可给转化技附加合法的 `OnSuccess EFF_DRAW_CARDS`，因为预检仅验证转化是唯一主效果，允许通过追加列表校验，而专用转化提交只结算虚拟牌，整条追加列表被忽略。追加摸牌或回复显式传入错误类型的参数也会通过预检。补齐分支和参数校验，使已接受的追加项能正常执行，或在提交前给出明确诊断并零消耗。 [效果预检](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L39) · [专用转化入口](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L80) · [虚拟牌结算](../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L527) · [回归](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L92) |
| `S25-R1-02` | `P1`／`OPEN` | **加费的强制被动仍会让正式杀响应进入内部故障。** `CostModificationAcrossConvertAndTriggers` 通过，覆盖转化由 1 底牌减为 0、直接时点调用拒绝强制加费、可选被动交费不足后重试。正式出杀时，防御方提交 `Pass` 后请求已关闭，再进入 `BeforeStrikeDamage`；若匹配的强制技由辅印从零增至一张费用且手牌充足，初筛通过，随后 `TryTriggerTiming` 直接返回失败，响应续体调用 `MarkInternalFault`。`AfterStrikeDefended` 也调用同一入口。补正式出杀与响应的端到端回归，核对该技零消耗、杀继续结算、对局可推进。 [触发入口](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L208) · [杀响应](../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L285) · [内部故障处理](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L778) · [直接入口夹具](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L214) |
| `S25-R1-03` | `P1`／`OPEN` | **常规子效果已入栈计费，嵌套时点挂起时会挂错父事件。** `AppendedSubEffectBudgetAndOrder` 通过，预算 3 时完成主效果和两个子效果，预算 2 时第二个子效果零提交。若末尾主效果 `EFF_TRIGGER_TIMING` 派发的子技能等待玩家确认，主效果只设置挂起标记，外层仍循环追加项。此时栈顶已是待确认的嵌套事件，`TryPushChildEvent` 从栈顶取父 ID，追加项因而提前执行并消耗预算，实际父 ID 与执行记录中的传入父 ID 不同。应在挂起时维持父事件顺序与归属，或在预检时明确拦截当前续体不能承接的组合。补挂起、恢复、父 ID 及跨响应预算回归。 [挂起后执行循环](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L523) · [嵌套等待](../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L211) · [父事件取值](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L793) · [预算夹具](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L322) |
| `S25-R1-04` | `P1`／`OPEN` | **距离、目标上限已接入，诊断仍可把无人读取的参数判为生效。** `NumericDistanceTargetCountAndDiagnostics` 通过，覆盖防御马超距、距离加减、目标数压至零及不适用的 `Distance` 诊断。普通参数的诊断仅检查效果字典中是否有同名整数。例如给 `EFF_DRAW_CARDS` 配置整数 `Damage`，再配 `NumericParam Damage +1`，加载保留该字段，诊断视为可消费，解析器也改写它，但摸牌只读取 `DrawCount`。让运行时与诊断共用实际处理器消费规则，补已存在但无人读取的字段回归。 [参数加载](../Source/HeroKillData/Private/StaticData/HeroKillGameDataReader.cpp#L359) · [绑定诊断](../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp#L51) · [运行时写入](../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp#L179) · [摸牌读取](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L390) |
| `S25-R1-05` | `P1`／`OPEN` | **四象限断言已补齐，交换用例仍漏掉数值绝对结果。** `FourQuadrantAndTargetDeath` 已直接断言双方成败、自然分母与双计次。交换用例已比较两局支付牌 ID、子效果轨迹、条件列表和随机流，另验证同名合并、独立来源下概率覆盖的稳定性。夹具注释写明主摸 `2+2-1=3`、子摸 1 和回血 1，但只比较两局最终体力和手牌，两局同时漏算同一数值增量仍可能通过。补每次成功的绝对结算或完整等价的精确结果断言，同时核对实际支付牌确实离开手牌。 [四象限](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L208) · [交换用例](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L406) · [现有结果断言](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L453) |

### 独立复跑

| 检查项 | 独立证据 |
| --- | --- |
| UE 5.4.3 编译 | 刷新变更 C++ 文件的修改时间后运行 `Tools\Scripts\BuildEditor.bat`，实际复编 11 个编译单元并重链 Core 和 Tests，共 16 个构建动作。退出码 0，零错误、零警告。引擎路径 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 工具链 14.38.33145，Windows SDK 10.0.19041.0。 |
| 全量无头测试 | 重链后运行 `Tools\Scripts\RunHeadlessTests.bat`。进程和完成日志均为 0，独立报告 **128/128**，0 失败、0 警告、0 漏跑、0 进行中。逐个比对用例名称，保留 Step 24 基线 121 项并新增全部 7 项 `HeroKill.S25.*`，含通过的 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[第 2 轮独立报告](../AutomationReports/Run_20261217_122554_7f9b8f/index.json) |
| 单文件行数与中文注释 | 本轮按 Git 跟踪及未忽略的 `.cpp/.h/.cs/.py/.bat` 扫描 146 个手写文件。最长为 `HeroKillS19ARegressionTest.cpp` 992 行，`HeroKillSkillRegistry.cpp` 981 行，`HeroKillSkillExecutor.cpp` 967 行，`HeroKillEventStack.cpp` 909 行。达到 1000 或 1500 行均为 0。复核增改注释为中文。 |
| Git 格式 | `git diff --check` 与 `git diff --cached --check` 均退出 0。个别文件有 LF 转 CRLF 提示。3 份未跟踪源码另用 `git diff --no-index --check` 核查，无空白诊断。核对 Git 跟踪和未跟踪清单，未发现构建产物混入。 |

证据范围为本机 Windows Editor 无头合成夹具。正式清单覆盖率、持久化、桌面 UI 和独立发布包依计划由后续步骤验收。

### 给执行者的下一份提示词

> 读取 CRDocs，按 `REVIEW.md` 第 2 轮记录收口 `S25-R1-01` 至 `S25-R1-05` 的残项。覆盖转化技追加效果与显式错误参数、真实杀响应上的强制加费、嵌套时点挂起后的父子顺序及预算、无消费者参数的诊断，以及辅槽交换的绝对数值和实际费用。用正式入口补回归并保留既有 7 项 Step 25 回归。复跑 UE 5.4.3 编译、全量无头测试（含 S19B Fuzz）、单文件行数和工作区及暂存区差异检查。逐项在 `IMPLEMENTATION.md` 记录结果与证据，将 `STATUS.md` 置为 `READY_FOR_REVIEW`，交第 3 轮 L2 独立复审。当前任务范围为 Step 25。

---

## Step 25 第 1 轮独立审核（2026-12-17｜Review Tier `L2`｜`REJECTED`）

审核基线为 Step 24 收口提交 `96999cb`。本轮检查了三类非概率辅印修正的绑定、合并与结算，技能意图、出队、确认和执行链路，杀的攻防修正，以及 Step 25 自动化验收。复编与现有回归通过，以下 5 项 `P1` 阻断验收。问题证据来自调用链和断言核查，表中负例尚未加入自动化复跑。[Step 25 验收口径](../.claude/Plan.md#L224) · [核心规则 §5.1–5.2](../PlanDocs/HK-CORE-001/PROPOSAL.md#L115)

### 阻断问题

| ID | 级别／状态 | 复核结果与整改验收 |
| --- | --- | --- |
| `S25-R1-01` | `P1`／`OPEN` | **追加效果绕过完整的执行前预检。** 主动意图及提交、被动和嵌套时点入口仍将基础定义传给 `ValidateExecutableEffects`；注册表虽遍历生效效果，仅检查部分战斗上下文；执行器则在付费、计次、抽数后使用追加过的效果。辅印加载接受已注册的 `EFF_JUDGMENT_DRAW` 与空参数对象，给成功的普通技能追加它时可走到缺键的 `FindChecked("JudgmentColor")`。另外主动技能未声明 `ListenTiming` 时，预检默认取空值，执行却传入 `ActivePlayPhase`，可造成同一追加项仅出现在执行阶段。统一按实际触发时点与锁定目标预检生效定义，提交副作用前校验处理器、参数和时点约束。补已注册处理器缺参数、主动时点与被动确认的回归，断言无费用、计次及随机流消耗。 [加载](../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L405) · [注册表](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L704) · [执行](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L712) · [效果](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L459) |
| `S25-R1-02` | `P1`／`OPEN` | **改费在转化和强制被动入口不一致。** 主动转化的注册表重验读取修正后的 `Cost.CardCount`，意图与专用提交仍使用基础定义；例如把 1 张底牌减至 0 后，提交 0 张仍按 1 张拒绝，有牌时交 1 张可按旧费用执行。强制被动从 0 加费后，注册表在持有足量牌时放行，执行固定传空费用数组，结算返回失败。统一转化预检、提交与结算的生效费用；对无法提交费用牌的强制被动在配装校验或实际出队进入执行前明确拒绝或跳过。补转化改费、强制被动加费以及可选确认改费的零副作用回归。 [意图](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L133) · [转化提交](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L83) · [底牌检查](../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L115) · [强制执行](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L558) |
| `S25-R1-03` | `P1`／`OPEN` | **追加子效果缺少父子事件与操作级预算计账。** 辅印把子效果平铺进 `Def.Effects`。例如追加摸牌沿用父技能的 `EventId`，没有分配子事件或增加对应的事件预算。基线要求追加子效果随父事件排序并计入预算。接入现有事件入口，补可观察的父子顺序及预算刚好用尽和少一格时的行为，核对后者能在追加效果提交前进入 `BudgetExceeded`。 [规则](../PlanDocs/HK-CORE-001/PROPOSAL.md#L129) · [追加](../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp#L264) · [执行循环](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L372) · [事件预算](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L278) |
| `S25-R1-04` | `P1`／`OPEN` | **部分数值修正可加载，却没有规则消费。** `NumericParam` 仅改写现存的基础效果参数，缺省补值仅覆盖 `DrawCount` 和 `Heal`。解析器接受 `Distance`、`TargetCount` 等整数增量；运行时只列出两者的限幅分支，目标规则和转化距离仍走原有固定规则。应把核心规则明确要求的数值字段接入实际使用点并验证边界，对无对应消费或不适用的目标给出明确诊断。补有效目标或距离变化的正负例。 [数值契约](../PlanDocs/HK-CORE-001/PROPOSAL.md#L131) · [加载](../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L356) · [应用](../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp#L165) · [目标规则](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L84) · [距离检查](../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L256) |
| `S25-R1-05` | `P1`／`OPEN` | **关键验收断言不足。** 四象限已比对体力、手牌、触发技能顺序、随机推进、回合计数与自带摸牌分母。需要直接断言双方 `bRollSuccess`、各自自然分母及回合和整局计次，才能区分同为 1 伤的两个象限。辅槽交换只比较最终体力、手牌、技能阈值等汇总，未比较子效果事件序列或实际支付牌 ID；费用 `-1/+1` 正好抵消，`DrawCount` 增量均为正，两枚印的子效果彼此交换也可能留下相同最终状态。补非零费用净变化、正负数值增量、修正后的绝对结果、支付明细与可观察的子事件顺序；加测条件追加与替换决胜，以及独立、同名合并和概率覆盖的交换结果。 [四象限断言](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L205) · [交换夹具](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L289) · [交换断言](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L379) |

### 独立复跑与证据边界

| 检查项 | 独立审核结果 |
| --- | --- |
| 绑定与伤害链路 | 复用 `CollectSealModifiers` 的 Step 24 绑定与来源键。新解析器以优先级、来源键、修正 ID 排序。杀的待结算伤害按攻守座位分别写入 `SourceModifier` 和 `TargetModifier`。现有四象限及阵亡用例均通过。 |
| 编译 | `Tools\Scripts\BuildEditor.bat` 退出码 `0`。首次显示目标已是最新。随后刷新本轮变更的 C++ 文件修改时间，实际复编 7 个编译单元、重链 Core 与 Tests，共 12 项构建动作，零错误、零警告。UE 5.4.3 解析到 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 工具链 14.38.33145，Windows SDK 10.0.19041.0。 |
| 全量无头 | 重新链接后独立执行 `Tools\Scripts\RunHeadlessTests.bat`。进程与完成日志退出码均为 `0`，报告 **124/124**，零失败、零警告、零漏跑、零进行中。比较报告用例集合，Step 24 基线 121 项全部保留，仅新增 3 项 `HeroKill.S25.*`，`HeroKill.S19B.Fuzz.RandomActionsInvariant` 通过。[本轮报告](../AutomationReports/Run_20261217_120904_886d16/index.json) |
| 单文件行数及中文注释 | 按 Git 跟踪及未忽略的手写源码扫描 145 个文件（`Source/` 139、`Tools/` 6）。最长 `HeroKillSkillExecutor.cpp` 993 行，`HeroKillSkillRegistry.cpp` 964 行，`HeroKillEventStack.cpp` 909 行，新增运行时 308 行、测试 537 行。达到 1000 或 1500 行均为 0。本轮增改注释使用中文。 |
| Git 检查 | 工作区 `git diff --check` 和暂存区 `git diff --cached --check` 均退出 `0`，Git 对个别文件提示 LF 将转为 CRLF。另对两份未跟踪源码执行 `git diff --no-index --check`，返回差异状态 `1`，无空白诊断。逐项核对未跟踪清单与构建目录的跟踪状态，未发现构建产物混入。 |

验证范围为本机 Windows Editor 无头合成夹具与固定种子的自然随机流。正式清单覆盖率、持久化、桌面 UI 和独立发布包依计划由后续步骤验收。[Step 24 历史审核](archive/2026-12-17_Step24_印槽装卸隔离与主辅印绑定审核/INDEX.md)

### 给执行者的下一份提示词

> 读取 CRDocs，按 `REVIEW.md` 整改 Step 25 第 1 轮的 `S25-R1-01` 至 `S25-R1-05`。统一生效技能定义与触发时点的预检，修正转化和被动费用链路，让辅印子效果进入父子事件及预算，并将受支持的数值修正落到实际使用点。补齐 `HeroKill.S25.*` 针对性回归，逐项核对问题表的验收要求；复跑 UE 5.4.3 编译、全量无头测试（含 S19B Fuzz）、行数和工作区／暂存区差异检查。把逐项改动和证据写入 `IMPLEMENTATION.md`，将 `STATUS.md` 置为 `READY_FOR_REVIEW`，交回第 2 轮 L2 独立复审。当前任务范围为 Step 25。
