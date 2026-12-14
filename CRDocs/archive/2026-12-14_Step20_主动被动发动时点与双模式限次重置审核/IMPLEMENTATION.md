# 实施与自测记录（IMPLEMENTATION）

> 本文件保留当前任务（Step 20）最近 3 轮（第 4 轮、第 3 轮、第 2 轮）实施与自测交接，最新在前。第 1 轮实施记录已完整归档至 [`2026-12-14_Step20_第1轮主动被动发动时点与双模式限次重置审核`](../2026-12-14_Step20_第1轮主动被动发动时点与双模式限次重置审核/INDEX.md)。[归档索引](../INDEX.md)

## 第 4 轮整改实施记录 — Step 20 核销 S20-R3-01 与 S20-R3-02（2026-12-14）

### 一、逐项整改明细

1. **`S20-R3-01`（P1：`SkillConfirm` 预检与续体共用同一份当前触发器效果目标上下文）**
   - [HeroKillSkillExecutor.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillExecutor.h) / [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：抽取共用静态函数 `TryBuildTriggerRecheckContext(Battle, TriggerIndex, OutContext)`，统一从当前触发队列的 `Trigger.bHasEffectTargetSeat` / `Trigger.EffectTargetSeat` 与 `BaseContextEventId` 构造实时重验上下文；`AdvanceTriggerQueue`（出队重验）、`ContinueAfterConfirmResponse`（确认后重验）与 `FHeroKillBattle::ValidateDecision`（确认前预检）三处全部复用该函数，彻底消除目标上下文分叉。
   - [HeroKillEventStack.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：`ValidateDecision` 的 `SkillConfirm` / `Activate` 分支改为调用 `FHeroKillSkillExecutor::TryBuildTriggerRecheckContext`，使攻击者 `Self`、受伤者 `Other` 与无预绑目标延后选目标三类带费用可选技的非法费用均在预检阶段被准确拒绝，局面零变更且原请求保持打开可重新提交。
2. **`S20-R3-02`（P2：`TryTriggerTiming` 先完成整批受理判定，再写隔离跳过日志与漏斗）**
   - [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：`TryTriggerTiming` 在候选收集循环内不再边遍历边写 `AppendSkippedPassiveRecord`，而是暂存至局部 `PendingSkips` 数组；仅当整批监听者全部通过受理判定（无带选牌费用的强制技）后，再统一写入单条不可执行监听者的跳过记录与 `ConditionSkipped` 漏斗，确保整批受理前拒绝时执行日志与漏斗均零变更。
3. **新增与增强自动化回归用例**
   - [HeroKillS20R3PostDamageTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp)：新增 `HeroKill.S20.PostDamage.OptionalCostPrecheckRejectsAndResubmitsAcrossTargetRules`，覆盖正式伤害链下攻击者 `AfterDealDamage`/`Self`、受伤者 `AfterTakeDamage`/`Other` 与无预绑目标 `AfterDealDamage`/`Other`/`RequireTargetChoice=true` 三种带费用可选技的非法费用预检拒绝（零变更、原请求保留）及重提合法费用后的扣费、生效与杀收尾。
   - [HeroKillS20R2HardeningTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp)：在 `HeroKill.S20.MandatoryCost.RejectedBeforeEventAndBattleContinues` 中先登记同事件前序不可执行监听者，新增断言验证整批受理前拒绝后 `SkillExecutionLog` 条数不变且 `SkillFunnel` 无残留计数。
4. **三轮归档动作**
   - 写入第 4 轮前，已将 `IMPLEMENTATION.md` 第 1 轮完整归档至 [`archive/2026-12-14_Step20_第1轮主动被动发动时点与双模式限次重置审核/`](../2026-12-14_Step20_第1轮主动被动发动时点与双模式限次重置审核/INDEX.md)，并登记至 [`archive/INDEX.md`](../INDEX.md)。

### 二、五项硬门禁自测结果（第 4 轮）

| 门禁 | 执行命令 / 检查方式 | 结果 |
| --- | --- | --- |
| 1. 全中文注释与接口契约 | 复核 `TryBuildTriggerRecheckContext` 及本轮修改/新增代码中文文档 | 通过 |
| 2. 1000 / 1500 行红线 | 使用 `[System.IO.File]::ReadAllLines()` 按物理行统计 `Source/` 与 `Tools/` 全部 126 个手写源码文件 | 通过，全工程 0 个文件 ≥ 1000 行；最长 `HeroKillS19ARegressionTest.cpp` 992 行、`HeroKillSkillExecutor.cpp` 992 行、`HeroKillEventStack.cpp` 877 行 |
| 3. UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat`（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0） | 通过，退出码 `0`，零错误零警告（33/33 动作） |
| 4. 无头全量自动化回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 通过，退出码 `0`，发现 86 项，成功 86、失败 0、警告 0、未跑 0；含 Step 19B 30 局压测 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 与 15 项 `HeroKill.S20.*`。[报告](../../../AutomationReports/Run_20261214_152902_c66571/index.json) |
| 5. Git 洁净门禁 | `Tools\Scripts\GitDiffCheck.bat`（含 `git diff --check`、`git diff --cached --check` 与未跟踪文件扫描） | 通过，退出码 `0`，无空白错误与跟踪的构建脏产物 |

## 第 3 轮整改实施记录 — Step 20 逐项核销 S20-R2-01 至 S20-R2-03 与技能执行器 SRP 职责拆分（2026-12-14）

### 一、逐项整改明细

1. **`S20-R2-01`（正式伤害后派发严格区分造成伤害、受到伤害与独立效果目标，覆盖濒死救回）**
   - [HeroKillBattle.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h)：在 `FHeroKillDyingContinuation` 增加 `DamageSourceSeat` 并在 `Reset()` 复位，确保濒死求救期间不丢失伤害来源座位。
   - [HeroKillDamagePlay.h](../../../Source/HeroKillCore/Public/Effects/HeroKillDamagePlay.h) / [HeroKillDamagePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)：将 `DispatchPostDamage` 升级为同时携带 `SourceSeat` 与 `TargetSeat` 并调用 `FHeroKillSkillExecutor::TryDispatchPostDamage`；`Apply` 进入濒死时保存 `DamageSourceSeat`，`FinishParent` 救回后完整透传 `DamageSourceSeat` 与 `DyingSeat`。
   - [HeroKillSkillRegistry.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h)：在 `FHeroKillSkillTrigger` 增补 `ListenTiming`、`bHasEffectTargetSeat`、`EffectTargetSeat`，使同一派发周期内每条触发器独立携带真实命中时点与解析后的技能效果目标。
   - [HeroKillSkillExecutor.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillExecutor.h) / [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：新增正式伤害后入口 `TryDispatchPostDamage`，按角色严格区分 `AfterDealDamage`（`PhaseOrder = 0`，仅匹配 `OwnerSeat == DamageSourceSeat`）与 `AfterTakeDamage`（`PhaseOrder = 1`，仅匹配 `OwnerSeat == DamageTargetSeat`）；通过 `ResolveDamageSkillEffectTarget` 为每条技能独立解析效果目标（`Self` 指向 `OwnerSeat`、`Other` 指向事件对侧角色、延后选目标留待判定成功后选择、`None` 无需目标），杜绝把受伤座位错当成 `Self` 技能目标或误触发受伤者的 `AfterDealDamage`。
2. **`S20-R2-02`（资格重验前置 + 单个不可执行监听者隔离，不中断已提交伤害与其余合格技能）**
   - [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：在 `TryDispatchPostDamage` 与 `TryTriggerTiming` 的候选收集阶段，**先执行 `Battle.SkillRegistry.TryRecheck`** 过滤已禁用、不在位、阵亡或条件/限次/目标不满足的实例；对已通过资格重验但包含尚不可执行处理器（如 `EFF_MODIFY_DAMAGE`）的被动监听者，按单条记录 `bSkipped = true` 与 `ConditionSkipped` 漏斗并隔离跳过（零扣费、零计次、零抽数），绝不中断已提交的杀/伤害结算或同事件其余合格监听者；正式伤害链中对不支持选牌费的强制技同样按条目隔离，而直接调用 `TryTriggerTiming` 时保留 `S20-R1-04` 受理前拒绝契约。
3. **`S20-R2-03`（无合格可执行监听者时不分配子事件，保留满预算拦截契约）**
   - [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：因资格重验与不可执行隔离全部前置到事件分配之前，若收集后合格可执行队列为空，直接返回 `true` 且**零子事件分配**，预算恰为 1 且唯一监听者已禁用时原杀牌事件正常收尾入弃牌堆；当确实存在合格可执行监听者且预算已满时，经 `LaunchTriggerQueue` → `TryPushChildEvent` 按既有预算契约准确拦截为 `EHeroKillMatchOutcome::BudgetExceeded`。
4. **1000 行重构预警评估与 SRP 实质拆分**
   - 评估结论：原 `HeroKillSkillExecutor.cpp`（1006 物理行）将“技能触发编排”、“技能效果校验与落地”及“伤害父帧收尾恢复”三类生命周期职责混在同一文件。
   - 拆分落地：
     1. 新增独立模块 [HeroKillSkillEffects.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillEffects.h)（102 行）与 [HeroKillSkillEffects.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp)（294 行），专责可执行处理器预检、费用牌只读校验、目标/分支参数解析、漏斗键构造与判定后效果落地；`FHeroKillSkillExecutor` 保留原公开静态校验转发接口保持 100% 向后兼容；
     2. 将伤害父帧收尾逻辑抽出为 `FHeroKillDamagePlay::CompleteDeferredParent` 归位至 [HeroKillDamagePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)（378 行），移除 `HeroKillSkillExecutor.cpp` 对 `HeroKillStrikePlay.h` / `HeroKillTrickPlay.h` 的耦合与重复代码；
     3. 拆分后 [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp) 降至 **958 物理行**，全工程 126 个手写源文件全部低于 1000 行预警线。
5. **新增 4 项第 3 轮专门回归用例**
   - [HeroKillS20R3PostDamageTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp)（464 行）：新增 `HeroKill.S20.PostDamage.SourceTargetAndEffectTargetAreDistinct`、`HeroKill.S20.PostDamage.RescuePreservesSourceAndTargetRoles`、`HeroKill.S20.PostDamage.UnsupportedAndDisabledListenersAreIsolated`、`HeroKill.S20.PostDamage.BudgetBoundaryDisabledVsEligibleListener`。

### 二、五项硬门禁自测结果（第 3 轮）

| 门禁 | 执行命令 / 检查方式 | 结果 |
| --- | --- | --- |
| 1. 全中文注释与接口契约 | 复核全部新增与修改手写源码（含 `FHeroKillSkillEffects` 与 `TryDispatchPostDamage` 中文职责/参数/返回值/边界文档） | 通过 |
| 2. 1000 / 1500 行红线 | 使用 `[System.IO.File]::ReadAllLines()` 按物理行统计 `Source/` 与 `Tools/` 全部 126 个手写源码文件 | 通过，全工程 0 个文件 ≥ 1000 行；最长 `HeroKillS19ARegressionTest.cpp` 992 行，`HeroKillSkillExecutor.cpp` 958 行，`HeroKillSkillEffects.cpp` 294 行，`HeroKillS20R3PostDamageTest.cpp` 464 行 |
| 3. UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat`（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0） | 通过，退出码 `0`，零错误零警告 |
| 4. 无头全量自动化回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 通过，退出码 `0`，发现 85 项，成功 85、失败 0、警告 0、未跑 0；含 Step 19B 30 局压测 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 与 14 项 `HeroKill.S20.*`。[报告](../../../AutomationReports/Run_20261214_150108_579242/index.json) |
| 5. Git 洁净门禁 | `Tools\Scripts\GitDiffCheck.bat`、`git diff --check`、`git diff --cached --check` | 通过，退出码 `0`，无空白错误与跟踪的构建脏产物 |

## 第 2 轮整改实施记录 — Step 20 逐项核销 S20-R1-01 至 S20-R1-06 与文档契约（2026-12-14）

### 一、逐项整改明细

1. **`S20-R1-01`（正式伤害结算派发被动技能并完整收尾原事件）**
   - [HeroKillDamagePlay.h](../../../Source/HeroKillCore/Public/Effects/HeroKillDamagePlay.h) / [HeroKillDamagePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)：将 `DispatchPostDamage` 升级为带 `TargetSeat` 与错误返回的正式派发入口，在递增 `PostDamageDispatchCount` 后直接调用 `FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("AfterDealDamage"), TargetSeat >= 0, TargetSeat, {}, OutError)`；濒死救回分支在被动技挂起时把伤害父帧归属交接给 `SkillTrigger`。
   - [HeroKillStrikePlay.h](../../../Source/HeroKillCore/Public/Effects/HeroKillStrikePlay.h) / [HeroKillStrikePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)、[HeroKillTrickPlay.h](../../../Source/HeroKillCore/Public/Effects/HeroKillTrickPlay.h) / [HeroKillTrickPlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp)：当伤害后被动技能挂起（`Battle.SkillTrigger.bActive`）时暂缓底牌收尾；在 [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp) 的 `FinishSkillTriggerContinuation` 弹栈后接续完成杀牌收尾、伤害父帧弹栈与锦囊推进，确保响应结束后栈空、底牌入弃牌堆、顶层行动可继续。
2. **`S20-R1-02`（未预绑目标的延后选目标技能不被提前跳过）**
   - [HeroKillSkillRegistry.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp)：在 `ValidateTargetRule` 中识别声明了 `RequireTargetChoice == true` 的技能，当事件未预绑目标（`!Context.bHasTargetSeat`）时，改为核对当前场上至少存在一个满足 `TargetRule` 的存活目标（不存在时以“没有满足目标规则的存活目标”跳过），不再以“缺少目标上下文”提前误跳过；既有非延后技能仍严格保持 Step 19B 语义。
3. **`S20-R1-03`（`SkillEffectTarget` 与 `SkillConfirm` 响应严格按请求开放字段校验）**
   - [HeroKillEventStack.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：`ValidateDecision` 对 `SkillEffectTarget` 强制约束——未开放目标选择（`AllowedTargetSeats` 为空）时禁止传入非 `-1` 的 `ChosenTargetSeat`；未开放分支选择（`AllowedBranches` 为空）时禁止传入非空 `ChosenBranch`；`SkillConfirm` 选择 `Decline` 时禁止携带费用牌。预检拒绝时请求保持打开且局面零变更。
   - [HeroKillSkillExecutor.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillExecutor.h) / [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：续体记录 `bWaitingTargetSelection` / `bWaitingBranchSelection` 并锁定预绑目标，`ContinueAfterTargetResponse` 仅在对应字段显式开放时才采纳响应字段。
4. **`S20-R1-04`（带费用的强制触发技能在正式受理前明确拒绝且不遗留孤帧）**
   - [HeroKillSkillJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp)：加载期拦截 `MandatoryTrigger` 配置 `CardCount > 0 || DiscardCount > 0` 的费用组合。
   - [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：`TryTriggerTiming` 在分配事件号与压栈前预检匹配强制技的费用配置，不支持的组合直接返回 `false`，零推帧、零扣费、零故障，后续顶层行动可继续；同时在 `AdvanceTriggerQueue` 失败路径增加清理兜底，杜绝遗留未收尾事件帧。
5. **`S20-R1-05`（本阶段尚不可执行的效果处理器在扣费前明确拒绝）**
   - [HeroKillSkillExecutor.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillExecutor.h) / [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：新增 `ValidateExecutableEffects`，Step 20 仅放行已具备真实落地的 `EFF_DRAW_CARDS` / `EFF_HEAL_HP`，对 `EFF_VIRTUAL_CARD_CONVERT` 等后续阶段处理器在 `TrySetActiveSkillIntent`、`TryCommitActiveSkill` 与 `TryTriggerTiming` 受理前即拒绝，保证手牌、计次、判定与执行日志零消费。
6. **`S20-R1-06`（P2）与两处公开接口中文契约补齐**
   - [HeroKillBattle.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h)、[HeroKillBattleTestAccessor.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattleTestAccessor.h) / [HeroKillBattleTestAccessor.cpp](../../../Source/HeroKillCore/Private/Battle/HeroKillBattleTestAccessor.cpp)、[HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：将一次性强制概率注入字段、测试接口及判定读取点全部收口至 `#if WITH_DEV_AUTOMATION_TESTS`。
   - 补齐 [HeroKillBattle.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) `TryCommitActiveSkillIntent(..., Modifiers, ...)` 重载与 [HeroKillSkillRegistry.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h) `ResetTurnUsage(SkillsById)` 的完整中文参数、返回值与失败说明。
7. **新增 5 项第 2 轮专门回归用例**
   - [HeroKillS20R2HardeningTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp)：新增 `HeroKill.S20.FormalChain.StrikeDamageTriggersMandatoryOptionalAndUnmatched`、`HeroKill.S20.DeferredTarget.NoPreboundTargetConfirmDeclineFailAndSuccess`、`HeroKill.S20.ResponseBoundary.StrictOpenFieldsGuard`、`HeroKill.S20.MandatoryCost.RejectedBeforeEventAndBattleContinues`、`HeroKill.S20.UnimplementedEffect.ActiveConvertRejectedZeroLoss`，并同步调整 [HeroKillS20SkillActivationTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp) 仅选分支响应传入 `ChosenTargetSeat = -1`。

### 二、五项硬门禁自测结果（第 2 轮）

| 门禁 | 执行命令 / 检查方式 | 结果 |
| --- | --- | --- |
| 1. 全中文注释与接口契约 | 复核全部新增与修改手写源码及两处公开接口补齐 | 通过 |
| 2. 1000 / 1500 行红线 | 统计 `Source/` 与 `Tools/` 全部手写源码行数 | 通过，全工程均低于 1000 行，最长 `HeroKillSkillExecutor.cpp` 974 行、`HeroKillEventStack.cpp` 855 行、`HeroKillS20R2HardeningTest.cpp` 452 行 |
| 3. UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat`（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0） | 通过，退出码 `0`，零错误零警告 |
| 4. 无头全量自动化回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 通过，退出码 `0`，发现 81 项，成功 81、失败 0、警告 0、未跑 0；含 Step 19B 30 局压测 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 与 10 项 `HeroKill.S20.*`。[报告](../../../AutomationReports/Run_20261214_144208_4f907a/index.json) |
| 5. Git 洁净门禁 | `Tools\Scripts\GitDiffCheck.bat`（含 `git diff --check`、`git diff --cached --check` 与未跟踪文件扫描） | 通过，退出码 `0`，无空白错误与构建脏产物 |

### 三、未验证边界

- 仅在 Windows Editor 与无头纯 C++ 环境验证；持续修正光环禁用/恢复、转化技生成虚拟牌、父子连锁与同名冲突归 Step 21，触发型装备技能结算归 Step 22，主印来源实时绑定见 `DEFERRED.md` (`S19B-D01`，归 Step 23～24)，正式 V1 内容与发布包实机分别归 Step 34、35。
