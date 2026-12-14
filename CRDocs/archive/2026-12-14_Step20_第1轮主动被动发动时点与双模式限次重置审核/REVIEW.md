# Step 20 第 1 轮独立审核（归档）

> 本文件从活动区 `REVIEW.md` 原样移出。相对链接已按归档目录深度调整，结论、问题 ID、证据与边界未改。当时状态为 `REJECTED`，5 项 P1 与 1 项 P2 均为 `OPEN`；后续核销以活动区第 2、3 轮复审为准。

## Step 20 第 1 轮独立审核

- **日期／等级／结论**　2026-12-14／`L2`／`REJECTED`，5 项 P1 均为 `OPEN`。
- **审核对象**　`main` 相对 Step 19B Commit `039afb6` 的工作区送审快照，含 3 个未跟踪的 Step 20 源码文件。依据 Step 20 开发计划、已采纳的核心契约与本轮交接范围核对正式入口、校验、续体和执行结果。[开发计划](../../../.claude/Plan.md#L233) · [实施记录](IMPLEMENTATION.md) · [当前状态](../../STATUS.md)

### 阻断项

| ID | 级别／状态 | 独立复现与复审验收条件 |
| --- | --- | --- |
| S20-R1-01 | P1／`OPEN` | **正式伤害结算没有派发被动技能。** 技能执行器的 `TryTriggerTiming` 只有送审测试显式调用，正式 `DispatchPostDamage` 只增加计数。隔离探针经正式出牌意图和 `StrikeDefend/Pass` 造成 1 点伤害，伤害后计数增 1，但监听 `AfterDealDamage` 的强制技既未摸牌也无执行记录，可选技也未打开 `SkillConfirm`。复审需从至少一个真实监听事件验证强制自动、可选先确认、未匹配不触发，以及响应完成后原事件正确收尾。[正式伤害派发](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L39) · [直接调用的送审用例](../../../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L299) |
| S20-R1-02 | P1／`OPEN` | **延后选择效果目标的技能在确认前被跳过。** `TargetRule=Other`、`RequireTargetChoice=true` 且事件未预绑目标时，出队重验以“缺少目标上下文”跳过，既无 `SkillConfirm` 也无判定。送审用例预先传入座位 1，绕过了该路径。复审需让效果目标留到判定成功后选择，并覆盖无预绑目标时的确认、放弃、判定失败和成功选目标。[目标重验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L65) · [出队重验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L426) · [判定后构造候选](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L726) |
| S20-R1-03 | P1／`OPEN` | **仅选分支的响应可以改写已锁定目标。** 请求只有 `Draw/Heal`，目标已绑定自身，提交 `Draw` 时附带 `ChosenTargetSeat=1` 仍被接受，导致摸牌未生效，记录误判为目标失效。仅选目标时也缺少对额外分支值的约束。复审核对响应只能影响请求开放的字段，额外字段不能改写目标或分支、丢失效果或提前关闭仍可提交的请求。[响应预检](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L635) · [续体目标解析](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L782) |
| S20-R1-04 | P1／`OPEN` | **带费用的强制技让对局留下无法收尾的事件帧。** 加载逻辑允许强制技配置弃牌费，持有者有足够手牌时可通过出队重验。强制路径随后传入空费用列表，报“需要提交 1 张费用牌，实际提交了 0 张”，且没有挂起请求或故障封口，遗留帧阻止顶层行动。复审需为可接受的强制费用配置明确自动处理方式，或在正式受理前明确拒绝不支持的组合，并验证后续可继续及费用零损耗。[技能加载](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L357) · [强制执行](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L480) · [行动闸门](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L41) |
| S20-R1-05 | P1／`OPEN` | **尚无处理器的主动技可以扣费并上报生效。** 演示英雄已启用的“演武化杀”使用 `EFF_VIRTUAL_CARD_CONVERT`。隔离探针用同样的技能 ID、处理器和红牌费用走正式主动意图，提交成功并移走费用牌，效果处理器被静默跳过，日志仍为已生效。复审需在扣费前明确拒绝本阶段不可执行的效果，并验证手牌、计次、判定和效果记录均未被消费。转化技本身仍归 Step 21。[演示定义](../../../Content/GameData/Skills/demo_skills.json#L6) · [技能归属](../../../Content/GameData/Heroes/demo_heroes.json#L11) · [效果执行及生效记录](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L836) |

### 非阻断项

- **S20-R1-06／P2／`OPEN`**　新增的一次性强制概率注入在 `HeroKillCore` Runtime 中导出，声明、定义和判定分支无编辑器或自动化编译条件。建议按项目约定收口至测试构建。该项为源码确认，未运行 Shipping 编译。[声明](../../../Source/HeroKillCore/Public/Battle/HeroKillBattleTestAccessor.h#L175) · [判定读取点](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L668) · [项目契约](../../../.claude/ProjectMemory.md#2-四模块架构与依赖红线)

### 已复验的行为与边界

- 正式主动意图入口通过取消零扣费、零计次、零抽数及正常提交扣费回归。每回合档在回合结束后解除其回合限次，整局档跨回合保留并在新局解除。自然可选技用例在直接派发后证明先开 `SkillConfirm`，放弃不改手牌、用量、技能随机流和自然分母，非法费用预检后仍可重提。[送审回归](../../../AutomationReports/Run_20261214_142739_8cb933/index.json)
- 确认路径在扣费后先记 `OnActivate` 再判定，`OnSuccess` 在成功后、挂起效果选择或进入效果前落账。独立对照探针预绑目标并支付一张牌，判定成功后使目标阵亡，随后提交选择。请求和事件帧正常收尾，费用仍在弃牌堆，自然判定次数、成功次数和用量均保留。目标阵亡由测试夹具注入，父子技能连锁与实时持续修正归 Step 21。[计次实现](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L641) · [独立探针报告](../../../AutomationReports/S20_Review_R1_20261214/index.json)
- 既有触发型装备技能归 Step 22，主印实时绑定见 `S19B-D01`（Step 23～24）。正式 V1 内容与发布包实机分别归 Step 34、35。本轮的构建和测试证据来自 Windows Editor 与无头自动化。[延期项](../../DEFERRED.md) · [Step 19B 归档](../2026-12-14_Step19B_统一数据驱动派发技能双点重验与固定种子回归审核/INDEX.md)

### 五项硬门禁独立结果

| 门禁 | 结果 | 证据 |
| --- | --- | --- |
| 中文注释与公开接口契约 | 待补齐 | 核查送审 13 个手写源码文件，新增注释采用中文。带 `Modifiers` 的公开主动提交重载只说明用途，缺少参数、返回值和失败说明。`ResetTurnUsage` 缺少 `SkillsById` 参数说明。[主动提交重载](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L304) · [重置接口](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h#L194) |
| 单文件行数 | 通过 | `Source/`、`Tools/` 共计 121 个手写源码文件，按物理行统计含空行与注释。全工程最长 992 行，送审文件最长 923 行。达到 1000／1500 行的文件均为 0。 |
| UE 5.4.3 Editor 编译 | 通过 | 主工作区 `Tools\Scripts\BuildEditor.bat` 退出 0，目标为最新。隔离副本使用相同引擎重新编译 79 个构建动作，退出 0，零编译错误、零编译警告。注册表解析至 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[构建日志](../../../AutomationReports/S20_Review_R1_20261214/ReviewerBuild.log) |
| 无头自动化全量回归 | 送审集通过，独立验收探针失败 | `Tools\Scripts\RunHeadlessTests.bat` 退出 0，日志明确完成。发现 76 个唯一用例，与送审报告用例集合相同，76 成功、0 失败、0 警告、0 漏跑。包含全部 5 个 `HeroKill.S20.*` 和 `HeroKill.S19B.Fuzz.RandomActionsInvariant`（28 局正常、2 局合法截断、0 预算超限、0 死锁或故障、30/30 重放一致）。隔离副本另跑 6 个 `HeroKill.S20Review.*`，1 通过、5 失败、0 漏跑，编辑器日志退出 `-1`，外层进程码 `255`。[全量报告](../../../AutomationReports/Run_20261214_142739_8cb933/index.json) · [探针报告](../../../AutomationReports/S20_Review_R1_20261214/index.json) · [探针源码](../../../AutomationReports/S20_Review_R1_20261214/ReviewerProbes.inc) |
| Git 洁净 | 通过 | `git diff --check`、`git diff --cached --check`、`Tools\Scripts\GitDiffCheck.bat` 均退出 0。按当前仓库行尾配置出现 LF/CRLF 转换提示，无空白错误，暂存区为空，无跟踪的构建产物。已核对未跟踪文件为 Step 19B 的 4 个归档文件、Step 20 的 3 个源码文件和已有的 `Temps/P1.txt`。审核证据写入已忽略的 `AutomationReports/`。 |

### 整改交接

> 读取项目规则和 CRDocs，按 `S20-R1-01` 至 `S20-R1-05` 整改 Step 20，并补齐两处公开接口文档。将正式事件链、未预绑目标、响应字段边界、强制技费用和不可执行主动效果纳入自动化回归。复跑五项门禁，保留 Step 19B 压测，更新 `IMPLEMENTATION.md` 和 `STATUS.md` 后送第 2 轮独立复审。
