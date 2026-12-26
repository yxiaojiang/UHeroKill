# Step M5｜执行记录（IMPLEMENTATION）

## 第 7 轮｜Step M5 整改 M5-R1-01、03（配装装配层驱动真实结算、强制加费真实时点隔离、逐机会锁定共享额度与原断言逐条复验）· 2026-12-25 · Executor · Review Tier `L2`

写入第 7 轮前，已按三轮保留规则把第 4 轮完整归档至 [`archive/2026-12-25_StepM5_第4轮整改与独立复审审核/`](archive/2026-12-25_StepM5_第4轮整改与独立复审审核/INDEX.md)，并更新 [`archive/INDEX.md`](archive/INDEX.md)。本轮依据 [REVIEW.md](REVIEW.md) 第 6 轮意见整改 `M5-R1-01`、`M5-R1-03`。

### 根因复盘

第 4～6 轮反复被退回，原因有三，均为局部缺口，帧栈、来源注册表、概率运行期和挂起恢复主体没有问题：

1. **缺装配层**：新内核没有“配装 → 内核来源”的转换，验收用例只能手造 `FHKSealSlotBinding`、手填阈值或修正数组，无法证明正式配装真实驱动结算（台账 120、142）。
2. **实杀时点只登记未发布**：`BeforeStrikeDamage` 映射 H02、`AfterStrikeDefended` 映射 A14，但实杀流程不发布这两个事实。上轮只好改挂 A07/M06，得到与原例相反的结果（台账 130）。
3. **额度的检查、掷骰和扣次分离**：批内按批前余额放行全部处理器，掷骰后才扣次且忽略失败返回，共享额度的第二个处理器也能执行（SharedBatchQuota）。

此外，上轮用例自编了近似断言，未按原例逐条对照。本轮先补上述三处结构缺口，再按原断言逐条复验。

### 改动清单

1. **`M5-R1-03`｜逐机会锁定额度**
   - [HKProbabilityRuntime.h](../Source/HeroKillCore/Public/Kernel/HKProbabilityRuntime.h#L143) 的 `EvaluateHookBatch` 新增 `TryLockQuota` 回调。批内按稳定顺序处理每个机会，先核验并立即扣减额度，再抽样。锁定失败的来源不抽样、不计入分母、不产生记录（[实现](../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L250)）。
   - 攻防精准/盾、强化、伤后 0～4 阶段和群攻四个入口，统一经 [HKBattleFlowSealsAndProb.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L422) 的同一锁定回调，取消“整批判定后再逐项扣次”。同一实例在同一批内由多个处理器登记时，按机会依次占用共享额度，判定、扣次和执行许可保持一致。
2. **`M5-R1-01-A`｜强制技能加费按原战斗分支处理**
   - 窗口改用有效费用（基础费用加辅印增量）判定强制技能（[HKBattleFlowWindows.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L41)）。
   - 栈内触发时，隔离跳过该技能，写日志 `ListenerSkipped:Fact=…:Source=…:Skill=…:Seat=…:原因`，不计次、不耗技能流、不中断后续推进。
   - 直接发动时拒绝（[HKActiveSkillFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L81)）。两条分支的原因文案均与[原战斗分支](../Source/HeroKillCore/Private/Skills/HeroKillSkillCombatHooks.cpp#L103)一致。
3. **`M5-R1-01-B`｜实杀发布 H02 与 A14**
   - 伤前发布 H02 事实（[HKVitalityFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L560)），伤害修正只允许挂在 H02（[入口约束](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L198)）。
   - 杀被完全闪避后按目标项发布 A14（[HKStrikeResolve.cpp](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L226)）。
4. **`M5-R1-01-C`｜配装装配层**
   - 新增 [HKLoadoutAssembly.h](../Source/HeroKillCore/Public/Kernel/HKLoadoutAssembly.h)、[HKLoadoutAssembly.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp)、[HKLoadoutFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp) 和 [HKActiveSkillFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp)。
   - 开局时，用原技能定义、印记定义和槽位生成内核来源，并复用原校验器的稳定键、覆盖、限幅、合并和独立策略。运行期以 `TrySetSeatLoadoutSlot(s)` 换槽，用 `GetSeatLoadoutDiagnostics` 输出与原诊断逐字一致的结果。
   - 结算日志固定为 `WindowExec:`、`LoadoutRoll:`、`LoadoutEffect:技能:处理器[:Appended=ID]`、`LoadoutSkillCancelled:`，可与原例逐行比对。
   - 追加效果预检：判定摸牌的颜色参数沿用原执行器的 `JudgmentColor`。参数齐全但处理器未实现时，如实报“尚未实现的效果处理器”。

### 迁移台账逐条复验

各项均以旧版开局请求经 [HeroKillLoadoutParityFixture.h](../Source/HeroKillTests/Private/HeroKillLoadoutParityFixture.h) 转为新内核配置，由真实配装驱动，不手造修正或阈值。

| 台账 | 原例断言 | 新内核用例 | 与原例的差异 |
| --- | --- | --- | --- |
| 115 | 原子槽位、绑定与辅印等级 | [Loadout.SlotsBindingsAndSupportLevel](../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L75) | 无 |
| 117/118 | 确认时锁定主印等级与来源，卸印后拒绝 | [Loadout.MainSealLevelAndSourceAtConfirmation](../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L124) | 原例带 `RequireTargetChoice`。触发技选目标不在装配层范围内，改为先回答选序，判定后降级 |
| 119 | 同名自带与指定主槽隔离 | [Loadout.SkillAndSlotIsolation](../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L201) | 原例直接写入计次；本例通过真实发动积累计次，自定义时点改为 OnPhaseStart/OnTurnEnd |
| 120 | 6 项修正、4500/5500、1000、250，排除 9000 回退，换槽日志一致 | [Loadout.StableModifierKeysAndSlotSwap](../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L321) | 无，数值按原定义 |
| 121 | 目标作用域预览与结算 | [Loadout.TargetScopePreviewAndSettlement](../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L266) | 有目标情形用 AfterDealDamage 加真实伤害，无目标情形用 OnPhaseStart |
| 122/126 | 追加预算缺一、嵌套挂起与父事件归属 | [Settlement.AppendedBudgetAndNestedSuspend](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L453) | 预算换算为技能帧 1、子窗口 1、每条追加 1，取 3 和 2，不足时 Faulted/BudgetExceeded；嵌套用 OnRecover 子技代替 `EFF_TRIGGER_TIMING`，追加摸牌的 D05 父事件等于原父事件 |
| 123 | 转化、强制与可选技能费用 | [Settlement.ConvertMandatoryAndOptionalCost](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L223) | 转化用 `CARD_DEMO_DRAW_TWO` 加 `DrawCount=1` 覆盖；强制技挂 OnPhaseEnd，可选技挂 OnPhaseStart |
| 116/124 | 等价换槽不变、条件替换、追加顺序；Merge/Independent 取值 | [Settlement.EquivalentSupportSlotSwap](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L293) | 无。阈值 9000、限次 2、执行日志逐行一致，Merge 7500、Independent 5500 |
| 128 | 确认前装入非法追加效果，转化预检 | [Settlement.PrecheckAppendedEffects](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L120) | 无。覆盖缺颜色、颜色齐全但处理器未实现、DrawCount/Heal 类型错误、转化技带追加，以及可选技确认前换入坏印 |
| 130 | 实杀强制加费隔离：零计次、零技能流、仅耗杀，未闪扣 1、出闪无伤 | [Settlement.RealStrikeMandatoryCostIsolation](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L28) | 无。另补不加费正常生效、部分闪（三板斧）、红杀盾免伤负例，并核对 H02/A14 发布次数、日志和后续推进 |
| 142 / `M2-D04` | 五星十级无主印实际阈值 4900、锁定日志、摸 2 张；演示同印双槽与未消费参数 | [Loadout.OfficialAndDemoProgression](../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L367) | 无。2 席与 3 席一致；演示的两类诊断与预览逐字一致；原生专属技能被拒 |
| 125/127/129 | 实杀扩距、目标数、追加与死亡截断；费用重试 | 保留既有 [R2.01](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L122)、[R5.01](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L88) | 装配层内的 TargetCount/Distance 修正只求值，不改变结算，见“已知边界” |
| 155 | 攻心、五谷、舍身逐席投影 | [R6.02_Ledger155ObserverProjection](../Source/HeroKillTests/Private/HeroKillM5R6VerificationTest.cpp#L105) 与既有 [R5.02](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L246) | 无，只保留原 R6.02 的 155 段 |
| `M5-R1-03` | 同实例两个处理器共享限次 | [Probability.PerOpportunityQuotaLock](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L541) | 覆盖共享限次 1 和 2、独立实例互不影响、自然失败和强制失败 |

### 旧断言改正（均非批准基线）

- **删除 `HeroKill.M5.R6.01_S27OfficialDemoLoadoutRuntimeEquivalence`**：它直接写入 3900、手填 NumericDelta，没有经过配装入口。原断言由 `Loadout.OfficialAndDemoProgression` 承接。
- **`R6.02` 去掉 120/130 段，改名为 `HeroKill.M5.R6.02_Ledger155ObserverProjection`**：120 段的修正是手造的，130 段的断言与原例相反（未闪扣 2、出闪摸 1）。两段分别由 `StableModifierKeysAndSlotSwap`、`RealStrikeMandatoryCostIsolation` 承接。
- **`R3.01` 的 SK_MAND 加费段**：原断言为直接发动成功且零弃牌。按台账 123 原例，直接触发应被拒绝。现改为断言拒绝、错误信息含“强制触发技能”、手牌不变、计次为 0。
- **`M5MultiSourceAndObserverTest` 的 `EffectiveCostDiscardCount`**：从 0 改为 1。快照现在如实报告有效费用，隔离在执行分支处理，与原战斗分支的分层一致。

### 已知边界

- 转化技只支持锦囊和攻击牌，带概率、弃牌费用、距离或目标数修正的转化配置会在开局时被拒绝。
- 触发技不支持选目标。`EFF_JUDGMENT_DRAW` 等其余处理器未实现，预检如实报错。
- TargetCount/Distance 修正只求值，不影响结算。
- 英雄体力不由配装设置。装备授予的技能不经过装配层。
- [HKBattleFlowWindows.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) 已按“窗口调度 / 监听动作执行”单一职责拆出 [HKWindowListenerExecution.cpp](../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp)（745 行 / 295 行），消除 1000 行预警线 `WARN`。

### 第 7 轮送审前定向收口（3 P1 + 3 P2）

1. **`BeforeStrikeDamage` 配装监听杀伤过滤**：[HKLoadoutFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L100) `SyncLoadoutListeners` 注册 `BeforeStrikeDamage` 监听时补设 `Listener.bAllowOnStrikeDamageOnly = true`，杜绝非杀伤害误触 H02 增伤或误记 `ListenerSkipped`。
2. **阵亡席位 `Global` 辅印统一失活**：[HKLoadoutAssembly.h](../Source/HeroKillCore/Public/Kernel/HKLoadoutAssembly.h#L151)、[HKLoadoutAssembly.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L456) 在 `MatchesModifier`、`CollectModifiers` 与 `GetBindingDiagnostics` 统一接入 `IsAlive` 校验，阵亡席位的全局辅印立即失活且诊断与解析同源一致。
3. **费用子树失效后清理 `LockedLoadout`**：[HKBattleFlowWindows.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L396) 命中 `Invalidated` 分支时显式 `Ctx->LockedLoadout.Reset()`，并在 [HKLoadoutFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L280) `BeginLoadoutTrigger` 校验 `SourceInstanceId` 匹配，杜绝残留锁定吞噬同窗后续无询问配装技能。
4. **正式模式 `142 / M2-D04` 运行期换级与卸印对照**：[HeroKillM5R7LoadoutParityTest.cpp](../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L414) 补齐正式模式 `SSEAL_OFFICIAL_ACT` 运行期换 5 级实时重算阈值与卸空辅槽回落 1000 的对照断言。
5. **消除 `StaticGuard` 预警**：按单一职责拆出 [HKWindowListenerExecution.cpp](../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp)，`StaticGuard` 回到 `ERROR 0 / WARN 0`。
6. **H02 事实补填 `TurnOwnerSeat`**：[HKVitalityFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L558) 发布 H02 补填 `ModP.TurnOwnerSeat = TurnOwnerSeat`。
7. **新增 3 项 P1 反例固化测试**：`HeroKill.M5.R7.Loadout.BeforeStrikeDamageIgnoresNonStrike`、`DeadSeatGlobalSupportSealInactive`、`InvalidatedCostDoesNotSwallowNextSkill`（全量 460 → **463**）。

### 隔离副本 `Temps/M5R2AuditProbe` 对照

用 `robocopy /MIR` 把最新 `Source/HeroKillCore` 同步到副本，审核者原用例一行未改。增量编译退出 0，运行 `Automation RunTests HeroKill.Audit;Quit`（[副本报告](../AutomationReports/M5_R7_audit/index.json) · [日志](../AutomationReports/M5_R7_audit.log)）：

- **`HeroKill.AuditR6.SharedBatchQuota` → `Success`**
- **`HeroKill.AuditR5.ProbabilityQuota` → `Success`**
- `AuditR4` 2/2、`AuditR3` 6/6、`AuditR2.Counterexamples` 通过。
- `HeroKill.AuditR2.Lifecycle` 只余第 746 行双精准开局成功的旧断言失败。按[同组重复拒绝](../PlanDocs/HK-CORE-006/MAPPING.md#L76)，该注册应被拒绝，与第 4～6 轮审核口径相同，原例保留未改。
- 12 项中 11 项通过，UE 完成码 -1，进程 255。

### 原工程门禁

1. **中文注释**：新增和修改的源码均为中文注释，生产代码不含审查轮次号。
2. **静态检查**：`Tools/Scripts/StaticGuard.bat` 退出 0，扫描 322 个手写文件，最长 993 行（`HeroKillS19ARegressionTest.cpp`），`ERROR 0 / WARN 0 / INFO 43`。
3. **UE 5.4.3 编译**：`Tools/Scripts/BuildEditor.bat`（主工程与隔离副本 `Temps/M5R2AuditProbe`）均退出 0，0 错误 0 警告。
4. **全量回归**：`Tools/Scripts/RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出 0，**463/463 通过**，0 失败、0 警告，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`（[全量报告](../AutomationReports/Run_20261225_235903_a6705f/index.json)）。相比上轮 449 项，缺失 2 项（已删除 R6.01 与改名前 R6.02 旧名），新增 16 项（R6.02 新名 + 15 项 R7 用例）。隔离副本 `Temps/M5R2AuditProbe` 已同步 167/167 文件 SHA256 一致，复跑 `HeroKill.Audit` 仍为 11/12 通过（唯一失败为已知历史旧断言 `AuditR2.Lifecycle` 第 746 行）。
5. **Git**：`git diff --check` 与 `git diff --cached --check` 均退出 0。

### 未验证边界

限本机无头运行、隔离战斗内核与纯内存自动化夹具。`HeroKillBattle.h` 和 174 项批准测试零改动。`M2-D04` 运行期是否核销由第 7 轮 L2 审核者裁定。跨层持久化与切流归 M6，正式牌库、实机、Shipping 及 `M2-D05` 按 [DEFERRED.md](DEFERRED.md) 原计划处理。

---

## 第 6 轮｜Step M5 整改 M5-R1-01、03（正式与演示配装运行期等价结算、台账 120/130/155 精确补强与概率来源实际扣次全链）· 2026-12-25 · Executor · Review Tier `L2`

按三轮保留硬规则，写入第 6 轮前已先将 Step M5 第 3 轮完整归档至 [`archive/2026-12-25_StepM5_第3轮整改与独立复审审核/`](archive/2026-12-25_StepM5_第3轮整改与独立复审审核/INDEX.md) 并更新 [`archive/INDEX.md`](archive/INDEX.md)。本轮按 [REVIEW.md](REVIEW.md) 第 5 轮独立复审意见整改仅余的 2 项 P1（`M5-R1-01`、`M5-R1-03`），保留已核销项 `02`/`04`/`05`/`06`/`07`/`08`、`M2-D03` 与既有 446 项测试零缺失，新增 3 项专项验收回归（446 → **449** 全绿）；隔离副本 `Temps/M5R2AuditProbe` 的 `HeroKill.AuditR5.ProbabilityQuota`、`AuditR4`（2 项）、`AuditR3`（6 项）与 `AuditR2.Counterexamples` 共 10 项全部通过（原始双精准用例保留未改并按同组拒绝规则核验）。

### 逐项整改与统一入口清单

1. **`M5-R1-03`｜概率来源实战统一扣次、区分本次已锁定许可与下次机会**
   - **统一判定与扣次收口**：在 [HKProbabilityRuntime.h](../Source/HeroKillCore/Public/Kernel/HKProbabilityRuntime.h) / [HKProbabilityRuntime.cpp](../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp) `FHKProbJudgmentRecord` 补充 `SourceInstanceId`；在 [HKBattleFlowSealsAndProb.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) 新增统一包装入口 `EvaluateCombatProbBatchWithQuota`，将战斗四处概率判定入口（攻防精准/盾、强化、伤后 0～4 阶段、群攻）全部收口：仅对 `EvaluateHookBatch` 新产出的有效机会记录通过 `Registry.TryConsumeQuotaWithLimit(SourceInstanceId, GetEffectiveTurnLimitForInstance(*Inst), ...)` 真实扣减来源额度（条件跳过与挂起恢复去重项不进入新记录，绝不误扣或重扣）。
   - **区分已锁定本次许可与下一次机会**：`EvaluateCombatPostDamageProb` 在 `PrepareStage` 判定时已为该次有效机会锁定并扣次；批内挂起恢复继续执行余项时，重验来源活跃态、持有席存活、世代与多令牌封锁（不再因本次刚扣完的额度误杀已锁定的本次机会），同时下一次机会在 `CollectActiveProbSourcesForHooks` 中即被 `HasAvailableQuotaWithSeals` 拦截。
   - **单文件行数均衡**：将只读辅助 `GetEffectiveTurnLimitForInstance` 与 `HasAvailableQuotaWithSeals` 归入 [HKBattleFlowDiagnostics.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp)，保持全工程手写文件严格 `< 1000` 行。
   - **实测与回归**：[HeroKill.M5.R6.03_ProbSourceQuotaConsumptionAndReset](../Source/HeroKillTests/Private/HeroKillM5R6VerificationTest.cpp) 验证同回合两次出杀真实扣次（`UsedThisTurn=1`、技能流 `=1`、自然分母 `=1`）、目标无坐骑时霸王弓条件跳过不扣次（`UsedThisTurn=0`）、限次 1 吸血在贪 M06 挂起恢复后仍完成本次已锁定许可回血至 4 且不重扣（`UsedThisTurn=1`），以及推进回合后 `S09` 重置 `UsedThisTurn` 可再判与整局上限 `LimitPerMatch=2` 拦截第 3 回合。

2. **`M5-R1-01`｜正式与演示配装运行期等价断言与台账 120/130/155 精确补强（`M2-D04` 运行期对照）**
   - **正式/演示配装直接驱动新内核运行期结算**：新增 [HeroKill.M5.R6.01_S27OfficialDemoLoadoutRuntimeEquivalence](../Source/HeroKillTests/Private/HeroKillM5R6VerificationTest.cpp)：
     - **正式模式**：以 `FHeroKillSingleHeroLoadoutValidator::Validate(EHeroKillLoadoutMode::Official)` 校验五星十级无主印 `HERO_S27_A + SSEAL_OFFICIAL_ACT`（零诊断、`ActiveSupportModifierCount=1`），由校验通过的正式配装直接驱动新内核 2 席与 3 席真实结算，断言 `FHeroKillProbPipeline::TryEvaluate` 与新内核实盘 `Rec.FinalThreshold == 4900`（`1000 + 3900`）、锁定修正日志包含 `MOD_OFF_ACT_PROB`、额外摸牌生效且双人/三人运行期结果一致。
     - **演示模式**：以 `EHeroKillLoadoutMode::Demo` 校验同印双槽 `SSEAL_ORPHAN`（2 条 `Inactive: TargetSkillMissing`）与未消费数值参数 `SSEAL_UNSUP_NUM`（`Inactive: UnsupportedNumericParam`），同步验证新内核 `GetSeatOrphanDiagnostics`（2 条 `InactiveOrphan`）与 `ResolveSeatSkillSnapshot`（`UnconsumedNumericParam`）诊断一致。
   - **迁移台账 120、130、155 精确补强**：新增 [HeroKill.M5.R6.02_Ledger120_130_155ExactKernelParity](../Source/HeroKillTests/Private/HeroKillM5R6VerificationTest.cpp)：
     - **台账 120**：不同等级（Lv1/Lv2）同名辅印在独立策略下保留全部 **6 项修正**，覆盖与限幅后流水线与新内核实盘最终阈值均为 **4500**，换槽前后 `Pipe.Log` 与实盘阈值 100% 一致。
     - **台账 130**：实杀命中前（`A07`）强制增伤与被闪后（`M06` 旁观）强制摸牌均挂 `CostDiscardDelta=+1` 辅印，确认强制成本隔离（有效费用为 0）：不闪时零弃牌共伤 2 点，出闪时零弃牌额外摸 1 牌。
     - **台账 155**：舍身直接分配按实际交互无条件断言三席观察者视图（公开手牌数一致、新增暗牌实体仅接收席可见且不泄露给旁观席、不新增发动者 `M07` 空手）。

### 隔离副本 `Temps/M5R2AuditProbe` 对照复跑结果

同步最新 `Source/HeroKillCore` 至 `Temps/M5R2AuditProbe`（保留审核者原用例完全未改，`PROBE_BUILD_EXIT=0`），运行 `Automation RunTests HeroKill.Audit;Quit`（[副本报告](../AutomationReports/M5_R6_Probe/index.json) · [副本日志](../AutomationReports/M5_R6_Probe.log)）：
- **`HeroKill.AuditR5.ProbabilityQuota` → `Success`**（同回合两次出杀 `UsedThisTurn == 1`、技能流 `== 1`、自然分母 `== 1`）。
- **`HeroKill.AuditR4.*` 2/2 全绿**（`ListenerCost`、`ProbLock`）。
- **`HeroKill.AuditR3.*` 6/6 全绿**（`Sources`、`Payment`、`Resume`、`Quota`、`Pindian`、`Terminal`）。
- **`HeroKill.AuditR2.Counterexamples` → `Success`**；保留未改的 `HeroKill.AuditR2.Lifecycle` 仅余第 746 行原始双精准断言，按同组拒绝规则核验符合预期。

### 原工程五项门禁（Step M5 第 6 轮）

1. **全中文注释契约**：新增与修改源码全部中文注释，生产代码零审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 314 个手写文件，最长 997 行（`HKBattleFlowTurns.cpp` 997 行、`HKBattleFlowSealsAndProb.cpp` 989 行、`HKBattleFlowKernel.cpp` 959 行、`HKBattleFlowCardIO.cpp` 951 行、`HKBattleFlowWindows.cpp` 918 行）。摘要：`ERROR 0 / WARN 0 / INFO 44`。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../AutomationReports/M5_R6_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/M5_R6"` 退出码 `0`。逐名对照上轮 446 项（`MISSING=0`, `ADDED=3`），共计 **449/449 全绿**（0 失败、0 警告、0 漏跑），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../AutomationReports/M5_R6/index.json) · [运行日志](../AutomationReports/M5_R6.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`。

### 未验证边界

限本机无头、隔离战斗内核与纯内存自动化夹具；`HeroKillBattle.h` 及 174 项既有批准测试零改动。`M2-D04` 运行期核销结论交第 6 轮独立 L2 审核者复核裁定；`M2-D04` 跨层持久化与切流归 Step M6，正式牌库、实机、Shipping 及 `M2-D05` 沿用 [DEFERRED.md](DEFERRED.md)。

---

## 第 5 轮｜Step M5 整改 M5-R1-01、03（多张监听费用统一校验与零副作用重试、伤后概率挂起后来源重验、台账与 M2-D04 运行期对照）· 2026-12-25 · Executor · Review Tier `L2`

按三轮保留硬规则，写入第 5 轮前已先将 Step M5 第 2 轮完整归档至 [`archive/2026-12-25_StepM5_第2轮整改与独立复审审核/`](archive/2026-12-25_StepM5_第2轮整改与独立复审审核/INDEX.md) 并更新 [`archive/INDEX.md`](archive/INDEX.md)。本轮按 [REVIEW.md](REVIEW.md) 第 4 轮独立复审意见统一整改仅余的 2 项 P1（`M5-R1-01`、`M5-R1-03`），保留已核销的 `02`/`04`/`05`/`06`/`07`/`08`、`M2-D03` 与既有 443 项测试零缺失，新增 3 项专项验收回归（443 → **446** 全绿）；隔离副本 `Temps/M5R2AuditProbe` 的 `HeroKill.AuditR4` 两项与 `AuditR3` 六项、`AuditR2.Counterexamples` 共 9 项全部通过（原始双精准用例保留未改并按同组拒绝规则核验）。

### 逐项整改与统一入口清单

1. **`M5-R1-01`｜多张监听费用统一校验、错误提交零递增序号与台账/`M2-D04` 运行期对照**
   - **区分费用数组与转化底牌数组**：在 [HKBattleFlowCardIO.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) `ValidateDecisionSubmissionPolicy` 中明确将 `EHKFlowRequestKind::WindowSkillConfirm`（可选监听多张弃牌费用）与 `EHKFlowRequestKind::DamageRevengeChoice` 归入非转化费用数组白名单，同时继续对决斗/出闪/群攻等非转化响应严格禁止多底牌数组。
   - **先全量校验、后递增序号**：在 [HKBattleFlowWindows.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) `HandleWindowDecision` 将费用张数、去重、持有席与牌区（手牌/装备区）校验全部前置到 `NextEventId++` / `NextBatchId++` / `NextCommitSeq++` 之前，并补充 `EffCostCount == 0` 拒绝附加费用牌，保证任何错误提交零副作用保留原请求、序号、额度与预算，重试与直接合法提交完全等价。
   - **实测与回归**：
     - [HeroKill.M5.R5.01_MultiCardListenerCostAndZeroSideEffectRetry](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp) 验证基础弃 1 + 辅印 +1 = 2 张监听费用：张数不足、重复牌、他人牌均被拒绝且 `TestOnly_GetNextIds()` 零递增，合法重试（弃 2 摸 1）与直接合法提交最终内部序号 100% 一致；另验 `CostDiscardDelta = -1` 零费用拒绝附带牌与无牌成功。
     - [HeroKill.M5.R5.02_S26S27DualModeLoadoutAndS28BMixedObservers](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp) 补齐 S26/S27 双模式（双人/三人）主辅印四象限从配装到开局运行期联验（含孤儿诊断与宿主恢复、等价换槽不变性）及 S28B 攻心、舍身直分与五谷丰登混合观察者脱敏/公开投影完整对照。

2. **`M5-R1-03`｜伤后概率批内挂起恢复后逐项来源重验与限次口径统一**
   - **保留来源身份并逐项重验**：在 [HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) `FDamageContext::FPostDamageStageItem` 新增 `SourceInstanceId` 与 `SourceGeneration`；[HKBattleFlowSealsAndProb.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) `PrepareStage` 写入来源实例与世代，并在恢复执行循环中每项写入前实时核验 `bActive`、`bOwnerAlive`、`SourceGeneration`、`DisableTokens.IsEmpty()` 与 `HasAvailableQuotaWithSeals(*LiveInst)`；挂起期间被封锁、卸印或重装新世代的旧项立即调用 `FinalizeNow(Item.Record, false)` 唯一记为 `TargetLost`（`EffectsApplied == 0`），不执行效果。
   - **统一登记与收集限次口径**：同步将 [HKBattleFlowSealsAndProb.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) `TryBindAndValidateProbSource` 与 `CollectActiveProbSourcesForHooks`（含显式来源与独立辅印）统一收口至带辅印快照的有效回合/整局限次检查，额度耗尽后收集即过滤，不再误掷骰。
   - **实测与回归**：[HeroKill.M5.R5.03_ProbResumeSourceRevalidationAndQuotaSync](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp) 分别验证杀之贪 M06 挂起期间对吸血来源执行多令牌封锁、卸除独立辅印、重装新世代、补满血失效 4 种场景（均不回血、`EffectsApplied == 0`、`TargetLost == 1`、三流隔离），以及显式概率来源额度耗尽后收集零耗技能流。

### 迁移台账（115～130、155 与 S26/S27 运行期）新内核逐项断言对照

| 台账编号与旧用例 | 新内核等价验证用例与断言位置 |
| --- | --- |
| 115 `S24.Seals.AtomicSlotsBindingsAndLevel` | [R2.02](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L175)、[R4.01](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)（1 主印+N 辅印原子装载、越界/重复槽拒绝、等级生效） |
| 116 `S24.Seals.DuplicatePoliciesAndIsolation` | [R2.02](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L175)（`Reject`/`Merge`/`Independent` 策略与冲突回滚） |
| 117 `S24.Seals.MainSealLevelAtConfirmation` | [R4.01](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)（主印授技 M06 挂起期间卸主印，仍按确认期锁级 2 结算） |
| 118 `S24.Seals.MainSourceDequeueAndConfirm` | [R4.01](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)、[R5.01](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L56)（主印卸除后失活拒绝、挂起封锁失效重验） |
| 119 `S24.Seals.SkillIdAndSlotIsolation` | [R2.02](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L175)、[R5.02](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（跨技能/跨槽位隔离与孤儿诊断恢复） |
| 120 `S24.Seals.StableModifierKeysAndLevelOverrides` | [R4.01](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)、[R4.02](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L305)（按稳定业务键排序，换槽键序与数值完全一致） |
| 121 `S24.Seals.TargetScopePreviewAndSettlement` | [R2.01](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R3.01](../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L57)（射程/目标数/限次预检与真实结算） |
| 122 `S25.Seals.AppendedSubEffectBudgetAndOrder` | [R2.01](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R5.02](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（追加子效果稳定优先级与预算截断） |
| 123 `S25.Seals.CostModificationAcrossConvertAndTriggers` | [R5.01](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L56)、[R4.03](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L409)（监听费用加减、零费用与转化底牌约束） |
| 124 `S25.Seals.EquivalentSupportSlotSwapInvariance` | [R4.01](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)、[R4.02](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L305)、[R5.02](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（等价换槽后快照、手牌、体力、三流与漏斗全一致） |
| 125 `S25.Seals.FourQuadrantAndTargetDeath` | [R2.01](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R5.02](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（四象限实盘结算与目标阵亡截断） |
| 126 `S25.Seals.NestedSuspendAppendedOrderAndBudget` | [R2.01](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R4.02](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L305)（嵌套挂起后按游标恢复余项与根预算守恒） |
| 127 `S25.Seals.NumericDistanceTargetCountAndDiagnostics` | [R2.01](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R2.02](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L175)（数值/距离/目标数修正与诊断留证） |
| 128 `S25.Seals.PrecheckAppendedEffectsAndTimings` | [R2.01](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)、[R3.01](../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L57)（开局预检、主动技与伤后追加时机） |
| 129 `S25.Seals.QuotaCostConditionAndSubEffectEdges` | [R4.01](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L158)、[R5.01](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L56)（限次+1/第3次拒绝、多张费用校验与重试等价） |
| 130 `S25.Seals.RealStrikeMandatoryCostIsolation` | [R3.01](../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L57)（强制主动技/强制监听成本隔离零弃牌） |
| 155 `S28B.Observer.PindianGongxinHarvestSheshen` | [R2.05](../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L418)、[R3.03](../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L290)、[R4.01](../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp#L218)、[R5.02](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L216)（暗拼、攻心、五谷、舍身、无懈零泄密与实际装备/判定区投影） |
| 131/132/142 `S26/S27` 运行期四象限联验（`M2-D04`） | [R5.02](../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L148)（双人/三人双模式主辅印四象限开局绑定、孤儿诊断恢复与独立辅印实战；跨层持久化与切流归 M6） |

### 隔离副本 `Temps/M5R2AuditProbe` 对照复跑结果

同步最新 `Source/HeroKillCore` 至 `Temps/M5R2AuditProbe`（保留审核者原用例完全未改，`PROBE_BUILD_EXIT=0`），运行 `Automation RunTests HeroKill.Audit;Quit`（[副本报告](../AutomationReports/M5_R5_Probe/index.json) · [副本日志](../AutomationReports/M5_R5_Probe.log)）：
- **`HeroKill.AuditR4.*` 2/2 全绿**：`ListenerCost`（两张费用支付成功、弃 2 摸 1 后手牌为 1）、`ProbLock`（M06 挂起封锁吸血来源后不回血且 `EffectsApplied == 0`）。
- **`HeroKill.AuditR3.*` 6/6 全绿**（`Sources`、`Payment`、`Resume`、`Quota`、`Pindian`、`Terminal`）。
- **`HeroKill.AuditR2.Counterexamples` → `Success`**；保留未改的 `HeroKill.AuditR2.Lifecycle` 仅余第 746 行原始双精准断言，按同组拒绝规则核验符合预期。

### 原工程五项门禁（Step M5 第 5 轮）

1. **全中文注释契约**：新增与修改源码全部中文注释，生产代码零审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 313 个手写文件，最长 997 行（`HKBattleFlowSealsAndProb.cpp` 997 行、`HKBattleFlowTurns.cpp` 997 行、`HKBattleFlowKernel.cpp` 959 行、`HKBattleFlowCardIO.cpp` 951 行、`HKBattleFlowWindows.cpp` 918 行）。摘要：`ERROR 0 / WARN 0 / INFO 44`。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../AutomationReports/M5_R5_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/M5_R5"` 退出码 `0`。逐名对照上轮 443 项（`MISSING=0`, `ADDED=3`），共计 **446/446 全绿**（0 失败、0 警告、0 漏跑），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../AutomationReports/M5_R5/index.json) · [运行日志](../AutomationReports/M5_R5.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`。

### 未验证边界

限本机无头、隔离战斗内核与纯内存自动化夹具；`HeroKillBattle.h` 及 174 项既有批准测试零改动。`M2-D04` 运行期核销结论交第 5 轮独立 L2 审核者复核裁定；`M2-D04` 跨层持久化与切流归 Step M6，正式牌库、实机、Shipping 及 `M2-D05` 沿用 [DEFERRED.md](DEFERRED.md)。

> Step M5 第 4 轮完整执行记录已归档至 [`2026-12-25_StepM5_第4轮整改与独立复审审核/IMPLEMENTATION.md`](archive/2026-12-25_StepM5_第4轮整改与独立复审审核/IMPLEMENTATION.md)；第 3 轮已归档至 [`2026-12-25_StepM5_第3轮整改与独立复审审核/IMPLEMENTATION.md`](archive/2026-12-25_StepM5_第3轮整改与独立复审审核/IMPLEMENTATION.md)；第 2 轮已归档至 [`2026-12-25_StepM5_第2轮整改与独立复审审核/IMPLEMENTATION.md`](archive/2026-12-25_StepM5_第2轮整改与独立复审审核/IMPLEMENTATION.md)；第 1 轮已归档至 [`2026-12-25_StepM5_第1轮多来源技能主辅印与概率统计初审/IMPLEMENTATION.md`](archive/2026-12-25_StepM5_第1轮多来源技能主辅印与概率统计初审/IMPLEMENTATION.md)。
