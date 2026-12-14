# 独立审核记录（REVIEW）

> 本文件保留当前任务（Step 20）最近 3 轮独立审核与整改交接，最新在前。第 1 轮已归档。[归档索引](../INDEX.md) · [第 1 轮审核](../2026-12-14_Step20_第1轮主动被动发动时点与双模式限次重置审核/REVIEW.md)

## Step 20 第 4 轮独立复审

- **日期／等级／结论**　2026-12-14／`L2`／`APPROVED`。`S20-R3-01` 与 `S20-R3-02` 已核销，本轮无新增 P0／P1／P2。通过范围限于 `STATUS.md` 写出的 Step 20 与本轮证据。
- **审核对象**　`main` 相对 Step 19B Commit `039afb6` 的第 4 轮送审工作区。[第 4 轮实施记录](IMPLEMENTATION.md) · [验收口径](../../../.claude/Plan.md#L233)

### 第 3 轮问题核销

| ID | 状态 | 独立复审依据 |
| --- | --- | --- |
| S20-R3-01 | `RESOLVED` | `TryBuildTriggerRecheckContext` 从当前触发器的 `bHasEffectTargetSeat`／`EffectTargetSeat` 构造重验上下文。确认预检、出队重验和确认后续体都调用它。第 3 轮失败的攻击者 `AfterDealDamage`／`Self` 与受伤者 `AfterTakeDamage`／`Other` 两支探针现已通过：空费用在预检被拒，对局不进入内部故障，原 `SkillConfirm` 保持打开，合法费用重提后扣费、生效、杀入弃牌堆。送审用例另覆盖无预绑目标的延后选目标技能。[共用上下文](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L541) · [预检](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L628) · [确认后续体](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L700) · [送审回归](../../../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L467) |
| S20-R3-02 | `RESOLVED` | 直接调用 `TryTriggerTiming` 时，不可执行监听者先进入 `PendingSkips`，整批受理通过后才写跳过日志和漏斗。遇到带选牌费的强制技时在落盘前返回。第 3 轮探针现已通过：拒绝后执行日志仍为 0。送审用例在原 `MandatoryCost` 路径前插入不可执行监听者，并断言日志条数与该技能漏斗键不变。[暂存与落盘](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L302) · [送审断言](../../../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L531) |

第 3 轮 3 个失败探针与第 2 轮 4 个原复现探针、1 个对照探针在同一隔离副本重跑，8 项全部通过。[探针报告](../../../AutomationReports/S20_Review_R4_20261214/index.json)

### 五项硬门禁

| 门禁 | 独立结果 | 证据 |
| --- | --- | --- |
| 中文注释与公开接口契约 | 通过 | `TryBuildTriggerRecheckContext` 有中文职责、参数、返回值与越界说明。[接口文档](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillExecutor.h#L242) |
| 单文件行数 | 通过 | `Source/`、`Tools/` 的 126 个手写源文件按物理行统计，0 个达到 1000 行。并列最长为 `HeroKillS19ARegressionTest.cpp` 与 `HeroKillSkillExecutor.cpp`，各 992 行。 |
| UE 5.4.3 Editor 编译 | 通过 | 主工作区 `Tools\Scripts\BuildEditor.bat` 退出 0，目标为最新。隔离副本含探针增量编译 22 个动作，退出 0，零编译错误和警告。VS2022 14.38.33145／MSVC 14.38.33130／Windows SDK 10.0.19041.0。[隔离构建日志](../../../AutomationReports/S20_Review_R4_20261214/ReviewerBuild.log) |
| 无头全量回归 | 通过 | 主工作区 `Tools\Scripts\RunHeadlessTests.bat`、`StartsWith:HeroKill` 退出 0：86 项全过，0 警告、0 失败、0 漏跑，含 15 个 `HeroKill.S20.*`。Step 19B 压测 28 局正常、2 局合法截断、0 预算超限、0 死锁或故障、30/30 重放一致。隔离探针 8/8 通过。[全量报告](../../../AutomationReports/Run_20261214_155608_f5314e/index.json) · [探针报告](../../../AutomationReports/S20_Review_R4_20261214/index.json) |
| Git 洁净 | 通过 | `git diff --check`、`git diff --cached --check` 和 `Tools\Scripts\GitDiffCheck.bat` 退出 0，仅有 LF/CRLF 转换提示。暂存区为空，无跟踪的构建产物。未跟踪文件为 Step 19B 与 Step 20 第 1 轮归档、7 个 Step 20 源码与测试文件及已有 `Temps/P1.txt`。审核证据位于已忽略的 `AutomationReports/`。 |

- **边界**　证据基于 Windows Editor 构建与无头自动化；探针中的费用配置和禁用状态由测试夹具构造。持续修正、虚拟牌转化和父子技能连锁归 Step 21，触发型装备归 Step 22，主印实时绑定 `S19B-D01` 归 Step 23～24，正式内容和发布包实机分别归 Step 34、35。[延期项](../../DEFERRED.md)

### 收口交接

> Step 20 当前范围已通过。按计划开始 Step 21 前，先把本步改动按既有步骤提交风格提交。持续修正、转化技、父子连锁与同名冲突不在本次通过范围内。

## Step 20 第 3 轮独立复审

- **日期／等级／结论**　2026-12-14／`L2`／`REJECTED`。第 2 轮 3 项 P1 均已核销；正式伤害后可选技的响应预检与续体使用不同目标上下文，新增 1 项 P1，另有 1 项 P2。
- **审核对象**　`main` 相对 Step 19B Commit `039afb6` 的第 3 轮送审工作区，含 7 个未跟踪的 Step 20 源码与测试文件。[第 3 轮实施记录](IMPLEMENTATION.md) · [验收口径](../../../.claude/Plan.md#L233)

### 本轮阻断项

| ID | 级别／状态 | 独立复现与复审验收条件 |
| --- | --- | --- |
| S20-R3-01 | P1／`OPEN` | **正式伤害后可选技的 `SkillConfirm` 预检按伤害目标重验，续体按技能效果目标结算，非法费用绕过预检后在提交后封口。** `TryDispatchPostDamage` 已为每条触发器解析独立 `EffectTargetSeat`，但启动队列时把受伤座位写入 `BaseTargetSeat`。`ValidateDecision` 的确认前重验读取 `BaseTargetSeat`，`ContinueAfterConfirmResponse` 读取当前触发器的 `EffectTargetSeat`。两者不一致时，预检重验以目标规则失败，费用校验被跳过并放行；续体重验通过后在 `ExecuteConfirmedSkill` 才校验费用，响应已提交，对局进入内部故障。独立探针经正式出杀、放弃防御进入：攻击者 `AfterDealDamage`／`Self`／需 1 张费用的可选技，以及受伤者 `AfterTakeDamage`／`Other`／需 1 张费用的可选技，提交 `Activate` 且不附费用牌，均返回失败、`SkillConfirm` 被关闭、内部故障原因为“需要提交 1 张费用牌，实际提交了 0 张”。效果目标与伤害目标一致的攻击者 `Other` 对照在预检被拒，请求保持打开，合法费用重提后正常收尾。复审须让确认预检与续体使用同一份当前触发器上下文，并覆盖攻击者 `Self`、受伤者 `Other` 与无预绑目标的延后选目标技能：非法费用预检拒绝零变更、原请求可重提，合法费用确认后扣费、生效、杀收尾。[伤害后启动队列](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L467) · [预检重验上下文](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L624) · [续体重验上下文](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L660) · [续体费用校验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L734) · [提交后封口](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L748) |

### 非阻断项

- **S20-R3-02／P2／`OPEN`**　直接调用 `TryTriggerTiming` 时，收集循环先为排在前面的不可执行监听者写入跳过日志和 `ConditionSkipped` 漏斗，之后遇到带选牌费的强制技才整体拒绝。独立探针实测返回失败、栈空、无故障，但执行日志由 0 条变为 1 条，与 `S20-R1-04`“受理前拒绝零变更”的契约不一致。建议先完成整批受理判定，再写隔离跳过记录，并在原 `MandatoryCost` 用例补日志与漏斗不变断言。正式伤害链 `TryDispatchPostDamage` 按条目隔离，不受影响。[跳过记录写入](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L300) · [整体拒绝](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L292)

[隔离探针报告](../../../AutomationReports/S20_Review_R3_20261214/index.json) · [探针源码](../../../AutomationReports/S20_Review_R3_20261214/ReviewerProbes.inc)

### 第 2 轮问题核销

| ID | 状态 | 独立复审依据 |
| --- | --- | --- |
| S20-R2-01 | `RESOLVED` | `AfterDealDamage` 只匹配伤害来源座位，`AfterTakeDamage` 只匹配受伤座位，效果目标按技能逐条解析。濒死续体保存 `DamageSourceSeat` 并在救回后透传。第 2 轮原复现探针通过：攻击者 `Self` 锁定技自摸 1 张，受伤者的 `AfterDealDamage` 技能不再打开请求。送审新增用例另覆盖双方同时配监听技与濒死救回后的派发。确认预检与续体的上下文分叉另见 `S20-R3-01`。 |
| S20-R2-02 | `RESOLVED` | 收集阶段先做资格重验，已禁用、不在位或条件不满足的实例直接跳过。通过重验但处理器尚不可执行的实例写入单条跳过记录，计次为 0，不中断已提交的伤害和其余合格监听者。第 2 轮原复现探针通过，未进入内部故障，合法摸牌生效，杀进入弃牌堆。 |
| S20-R2-03 | `RESOLVED` | 合格可执行队列为空时零子事件分配。第 2 轮原复现探针通过：预算恰为 1、唯一监听者已禁用时，杀正常收尾，结局保持 `None`。送审用例另验证存在合格监听者时按既有契约拦截为 `BudgetExceeded`，未误标内部故障。 |

第 2 轮 4 个原复现探针与本轮 4 个新探针在同一隔离副本运行：第 2 轮 4 项及本轮对照 1 项通过，本轮 3 项失败（2 项对应 `S20-R3-01`，1 项对应 `S20-R3-02`）。[合并探针报告](../../../AutomationReports/S20_Review_R3_20261214/index.json)

### 五项硬门禁

| 门禁 | 独立结果 | 证据 |
| --- | --- | --- |
| 中文注释与公开接口契约 | 通过 | 新增 `FHeroKillSkillEffects` 公开接口与 `TryDispatchPostDamage` 均有中文职责、参数、返回值与边界说明；`CompleteDeferredParent` 为私有成员。[效果模块](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillEffects.h#L26) · [伤害后派发](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillExecutor.h#L216) |
| 单文件行数 | 通过 | `Source/`、`Tools/` 的 126 个手写源文件按物理行统计，0 个达到 1000 行。最长 `HeroKillS19ARegressionTest.cpp` 992 行；`HeroKillSkillExecutor.cpp` 由 1006 行降至 958 行，`HeroKillSkillEffects.cpp` 294 行，`HeroKillDamagePlay.cpp` 378 行。拆分按“触发编排／效果校验与落地／伤害父帧收尾”划界，职责评估成立。 |
| UE 5.4.3 Editor 编译 | 通过 | 主工作区 `Tools\Scripts\BuildEditor.bat` 退出 0，目标为最新。隔离副本含探针重新执行 51 个构建动作，退出 0，零编译错误和警告。VS2022 14.38.33145／MSVC 14.38.33130／Windows SDK 10.0.19041.0。[隔离构建日志](../../../AutomationReports/S20_Review_R3_20261214/ReviewerBuild.log) |
| 无头全量回归 | 送审集通过，独立验收探针失败 | 主工作区 `Tools\Scripts\RunHeadlessTests.bat`、`StartsWith:HeroKill` 退出 0：85 项全过，0 警告、0 失败、0 漏跑，含 14 个 `HeroKill.S20.*`。Step 19B 压测 28 局正常、2 局合法截断、0 预算超限、0 死锁或故障、30/30 重放一致。隔离探针 8 项中 5 过、3 失败，外层进程码 `255`。[全量报告](../../../AutomationReports/Run_20261214_152144_2c125e/index.json) · [探针报告](../../../AutomationReports/S20_Review_R3_20261214/index.json) |
| Git 洁净 | 通过 | `git diff --check`、`git diff --cached --check` 和 `Tools\Scripts\GitDiffCheck.bat` 退出 0，仅有 LF/CRLF 转换提示。暂存区为空，无跟踪的构建产物。未跟踪文件为 4 个 Step 19B 归档文件、7 个 Step 20 源码与测试文件及已有 `Temps/P1.txt`。审核证据位于已忽略的 `AutomationReports/`。 |

- **边界**　证据基于 Windows Editor 构建与无头自动化；探针中的费用配置和禁用状态由测试夹具构造。持续修正、虚拟牌转化和父子技能连锁归 Step 21，触发型装备归 Step 22，主印实时绑定 `S19B-D01` 归 Step 23～24，正式内容和发布包实机分别归 Step 34、35。[延期项](../../DEFERRED.md)

### 第 4 轮整改交接

> 按 `S20-R3-01` 统一 `SkillConfirm` 预检与续体的确认前重验上下文，补正式伤害后带费用可选技的非法费用拒绝与重提回归；顺带按 `S20-R3-02` 让直接时点调用的受理前拒绝不留执行日志与漏斗记录。保留原 85 项，复跑五项门禁。写入第 4 轮实施记录前先把 `IMPLEMENTATION.md` 第 1 轮归档，更新 `STATUS.md` 后送第 4 轮复审。

## Step 20 第 2 轮独立复审

- **日期／等级／结论**　2026-12-14／`L2`／`REJECTED`。第 1 轮 6 项原复现场景已核销，正式伤害链另有 3 项 P1 待整改。
- **审核对象**　`main` 相对 Step 19B Commit `039afb6` 的第 2 轮送审工作区，含 4 个未跟踪的 Step 20 源码文件。[第 2 轮实施记录](IMPLEMENTATION.md) · [验收口径](../../../.claude/Plan.md#L233)

### 本轮阻断项

| ID | 级别／状态 | 独立复现与复审验收条件 |
| --- | --- | --- |
| S20-R2-01 | P1／`OPEN` | **正式 `AfterDealDamage` 混淆伤害来源、受伤座位和效果目标。** 出杀后对方放弃防御并实际扣 1 点血。攻击者监听该时点的 `Self` 锁定摸牌技被跳过，手牌实得 2 张、预期 3 张。受伤者的同名时点可选技反而打开了座位 1 的 `SkillConfirm`。伤害请求同时有 `SourceSeat` 和 `TargetSeat`，正式派发只传后者，收集又遍历双方，重验把伤害目标当作技能效果目标。复审须区分造成与受到伤害的角色，以及独立的效果目标。覆盖双方同时配监听技、发动者自作用和濒死救回后续派发。[伤害请求](../../../Source/HeroKillCore/Public/Effects/HeroKillDamagePlay.h#L20) · [正式派发](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L40) · [目标规则重验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L124) · [造成／受到伤害契约](../../../.claude/Plan.md#L138) |
| S20-R2-02 | P1／`OPEN` | **已禁用且尚不可执行的监听者会中断已经提交的出杀。** 攻击者同时有一个已禁用的 `EFF_MODIFY_DAMAGE` 可选技和一个可正常发动的摸牌锁定技。放弃防御后，收集阶段在资格重验前对已禁用技能做处理器校验并返回失败。正式响应已提交，对局进入内部故障，合法摸牌未生效，杀仍未收尾。复审须验证已禁用、不在位或条件不满足的实例会被跳过，且单个不可执行技能的拒绝不会中断合法伤害结算或其余合格监听者。[过早校验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L370) · [禁用重验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L405) · [提交后封口](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L747) |
| S20-R2-03 | P1／`OPEN` | **唯一监听者已禁用时，仍因给空运行队列追加子事件而超出预算。** 将合法根操作预算设为 1，正式杀占用唯一事件，伤害后只有一个已禁用的可执行摸牌技。提交放弃防御时报“1 + 1 超过预算 1”，对局暂停，杀没有进入弃牌堆。当前实现先按时点匹配分配子事件，再检查是否存在合格实例。复审须覆盖预算恰满且无合格监听者时原事件正常收尾，以及确有合格子事件时按既有预算契约拦截。[分配子事件](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L410) · [出队资格重验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L459) · [既有事件预算契约](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L63) |

三个失败探针均通过正式出牌意图、正式防御响应进入。禁用状态由测试夹具写入。独立对照另验证杀导致濒死、正式交救援牌救回、伤害后挂起 `SkillConfirm`、放弃后清栈并把杀移入弃牌堆。该对照通过，伤害后计数为 1，救回体力保留。[隔离探针报告](../../../AutomationReports/S20_Review_R2_20261214/index.json) · [探针源码](../../../AutomationReports/S20_Review_R2_20261214/ReviewerProbes.inc)

### 第 1 轮问题核销

| ID | 状态 | 独立复审依据 |
| --- | --- | --- |
| S20-R1-01 | `RESOLVED` | 已接通正式伤害事件。送审新增用例实测合格强制技、可选确认、无关时点不触发及杀底牌收尾，独立濒死对照也通过。角色与目标边界的新复现见 `S20-R2-01`。 |
| S20-R1-02 | `RESOLVED` | 无预绑座位且声明延后选目标时，先检查场上存在合格候选。新增用例实测放弃、确认失败和确认成功，成功才发效果目标请求。 |
| S20-R1-03 | `RESOLVED` | 仅选目标或分支时，未经请求开放的目标／分支字段在预检被拒，续体只采纳已开放字段。附带费用的放弃在预检被拒。新增用例覆盖拒绝后保留原请求并重新提交。 |
| S20-R1-04 | `RESOLVED` | JSON 加载处增加 `cost` 诊断，Core 运行时在分配事件前拒绝带选牌费的强制技。新增用例实测栈、费用和故障状态均不变，之后仍可继续行动。 |
| S20-R1-05 | `RESOLVED` | 不可执行的主动转化效果在意图与提交路径均有前置校验。新增用例实测手牌、计次、判定与执行记录保持原值。被动队列的错误隔离另见 `S20-R2-02`。 |
| S20-R1-06 | `RESOLVED` | 一次性强制判定注入的声明、实现、状态和读取处均由 `WITH_DEV_AUTOMATION_TESTS` 保护。核对本机 UE 5.4.3 UBT 为默认 Shipping 目标关闭该宏，项目未强制启用。Shipping 构建与实机验收留在既定阶段。 |

[专项回归源码](../../../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp) · [本轮全量结果](../../../AutomationReports/Run_20261214_144509_a9a8b6/index.json)

### 五项硬门禁

| 门禁 | 独立结果 | 证据 |
| --- | --- | --- |
| 中文注释与公开接口契约 | 通过 | 本轮新增注释采用中文。已核对 `TryCommitActiveSkillIntent` 概率修正重载和 `ResetTurnUsage` 中文接口契约。[主动提交文档](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L304) · [限次重置文档](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h#L194) |
| 单文件行数 | 触发 1000 行预警，未触及 1500 行硬上限 | 对 `Source/` 和 `Tools/` 的 122 个手写源文件按物理行统计，含注释与空行。唯一达到预警阈值的 `HeroKillSkillExecutor.cpp` 为 **1006 行**，送审记录为 974 行。本轮新增伤害恢复职责叠加在技能触发、费用、判定与效果执行上。整改时按伤害续体与技能执行的生命周期边界评估归位，避免继续堆叠。此项预警独立于本轮 P1 判定。[技能执行器及伤害续体](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L952) |
| UE 5.4.3 Editor 编译 | 通过 | 主工程运行 `Tools\Scripts\BuildEditor.bat` 退出 0。隔离副本重新执行 80 个构建动作，退出 0，零编译错误和警告。引擎注册表解析至 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145／MSVC 14.38.33130／Windows SDK 10.0.19041.0。[隔离构建日志](../../../AutomationReports/S20_Review_R2_20261214/ReviewerBuild.log) |
| 无头全量回归 | 送审集通过，独立验收探针失败 | 本机 `Tools\Scripts\RunHeadlessTests.bat`、`StartsWith:HeroKill`，完成日志和进程码均为 0。81 个唯一用例全过，0 警告、0 失败、0 漏跑。与送审集一致，相对第 1 轮恰增加 5 项，包含全部 10 个 `HeroKill.S20.*`。Step 19B 压测 28 局正常、2 局合法截断、0 预算超限、0 死锁或故障、30/30 重放一致。隔离探针 4 项中 1 过、3 失败，编辑器完成码 `-1`，外层进程码 `255`。[全量报告](../../../AutomationReports/Run_20261214_144509_a9a8b6/index.json) · [探针报告](../../../AutomationReports/S20_Review_R2_20261214/index.json) |
| Git 洁净 | 通过 | `git diff --check`、`git diff --cached --check` 和 `Tools\Scripts\GitDiffCheck.bat` 退出 0。暂存区为空，无跟踪的构建产物。未跟踪文件为 4 个 Step 19B 归档文件、4 个 Step 20 源码文件及已有 `Temps/P1.txt`。审核证据位于已忽略的 `AutomationReports/`。 |

- **边界**　证据基于 Windows Editor 构建与无头自动化。持续修正、虚拟牌转化和父子技能连锁归 Step 21，触发型装备归 Step 22，主印实时绑定 `S19B-D01` 归 Step 23～24，正式内容和发布包实机分别归 Step 34、35。[延期项](../../DEFERRED.md)

### 第 3 轮整改交接

> 按 `S20-R2-01` 至 `S20-R2-03` 整改正式伤害监听的角色／效果目标、失败隔离与预算边界。将独立复现场景纳入回归，保留原 81 项并重新跑五项门禁，记录技能执行器 1000 行预警的职责评估，更新实施记录与状态后送第 3 轮复审。

> 第 1 轮独立审核全文见 [归档](../2026-12-14_Step20_第1轮主动被动发动时点与双模式限次重置审核/REVIEW.md)。
