# Step 25 实施与自测记录（IMPLEMENTATION）

> 当前任务为 Step 25，基线提交为 `96999cb`（Step 24 收口）；Step 24 完整归档见 [归档索引](archive/2026-12-17_Step24_印槽装卸隔离与主辅印绑定审核/INDEX.md)。

## 第 2 轮整改与第 3 轮送审（2026-12-17）

### 逐项收口说明与证据（对应 `REVIEW.md` 第 2 轮 `S25-R1-01`～`S25-R1-05`）

- **`S25-R1-01`（转化技追加子效果拦截与显式错误类型参数预检）**：
  - [HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp)：`ValidateExecutableEffects` 拦截携带 `AppendedSealEffects` 的 `EFF_VIRTUAL_CARD_CONVERT`（明确报错“不支持辅印追加子效果”），避免专用转化提交静默忽略追加列表；补齐 `EFF_DRAW_CARDS`（`DrawCount` 须为非负整数）、`EFF_HEAL_HP`（`Heal` 须为非负整数）、`EFF_FOLLOWUP_STRIKE`（`FollowupCardId` 须为非空字符串）与 `EFF_TRIGGER_TIMING`（`ChildTiming`/`SameEventDedupTest` 类型）显式参数校验。
  - [HeroKillEventStack.cpp](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：`TrySetActiveSkillIntent` 改为直接对生效定义 `EffectiveDef` 执行 `ValidateExecutableEffects`，与提交入口完全一致。
  - 回归证据：`HeroKill.S25.Seals.PrecheckAppendedEffectsAndTimings`（[HeroKillS25SealRuntimeGatesTest.cpp](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp)）经正式主动意图入口 `TrySetActiveSkillIntent` 覆盖转化技附加合法 `OnSuccess EFF_DRAW_CARDS` 及追加摸牌/回复显式传入字符串参数，断言明确报错且手牌、计次、技能随机流零消耗。
- **`S25-R1-02`（真实杀响应上的强制被动加费隔离，避免已提交响应进入内部故障）**：
  - [HeroKillSkillExecutor.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp) 与 [HeroKillSkillChain.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp)：`TryTriggerTiming` 在事件栈非空（即已处于正式杀响应后的 `BeforeStrikeDamage` / `AfterStrikeDefended` 等已提交结算流程）时，将辅印加费后的强制被动通过 `PendingSkips` / `AppendSkippedPassiveRecord` 安全隔离跳过，不再直接返回失败导致 `TrySubmitResponse` 触发 `MarkInternalFault`；空栈直接调用仍保持整批零日志拒绝。嵌套时点 `TryTriggerNestedTiming` 同步隔离。
  - 回归证据：新增 `HeroKill.S25.Seals.RealStrikeMandatoryCostIsolation`（[HeroKillS25SealRuntimeGatesTest.cpp](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp)）走正式 `TrySetPlayIntent` + `TryCommitPlayIntent` + `TrySubmitResponse` 覆盖真实出杀被 `Pass`（`BeforeStrikeDamage`）与被 `Defend`（`AfterStrikeDefended`）两条路径，断言持有充足手牌时强制加费技安全跳过且零弃牌、零计次、零随机流消耗、未进内部故障、杀按原规则结算且对局可继续推进阶段。
- **`S25-R1-03`（嵌套时点挂起时延后追加子效果，恢复后按原父事件压栈并遵守跨响应预算）**：
  - [HeroKillSkillExecutor.h](../Source/HeroKillCore/Public/Skills/HeroKillSkillExecutor.h)、[HeroKillSkillEffects.h](../Source/HeroKillCore/Public/Skills/HeroKillSkillEffects.h)、[HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp) 与 [HeroKillSkillExecutor.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：`FHeroKillSkillTriggerContinuation` 新增延后追加子效果快照字段；当末尾主效果 `EFF_TRIGGER_TIMING` 触发嵌套子队列挂起时，`ApplyEffectsAndFinishRecord` 将 `AppendedSealEffects` 挂接到对应原父续体而非在嵌套子帧顶提前执行；待嵌套子队列完成并弹出子事件帧后，`FinishSkillTriggerContinuation` 调用 `FHeroKillSkillEffects::ResumePendingAppendedEffects`，在原父事件栈顶逐条 `TryPushChildEvent` 并记录实际 `ActualParentEventId` 与跨响应预算校验。
  - 回归证据：新增 `HeroKill.S25.Seals.NestedSuspendAppendedOrderAndBudget`（[HeroKillS25SealRuntimeGatesTest.cpp](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp)）走正式主动技提交与 `TrySubmitResponse` 覆盖预算=3（挂起期间追加项未提前执行、恢复后按原父事件 ID 压栈完成）与跨响应预算=2（嵌套子确认恢复压入追加项前触发 `BudgetExceeded`、不误标内部故障且零提交）。
- **`S25-R1-04`（运行时数值改写与绑定诊断共用实际处理器消费规则）**：
  - [HeroKillSkillEffects.h](../Source/HeroKillCore/Public/Skills/HeroKillSkillEffects.h) / [HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp) 新增唯一口径函数 `DoesEffectConsumeNumericParam` 与 `DoesSkillConsumeNumericParam`（`EFF_DRAW_CARDS` 仅消费 `DrawCount`、`EFF_HEAL_HP` 仅消费 `Heal`、`EFF_MODIFY_DAMAGE` 仅消费 `DamageDelta`、`EFF_VIRTUAL_CARD_CONVERT` 伤害牌消费 `Distance`/`AttackRange`，技能级非 `None` 消费 `TargetCount`）。
  - [HeroKillSealBinding.cpp](../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp) 与 [HeroKillSealRuntime.cpp](../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp) 统一改调该共用规则。
  - 回归证据：`HeroKill.S25.Seals.NumericDistanceTargetCountAndDiagnostics` 补测给 `EFF_DRAW_CARDS` 写入无人读取的整数参数 `Damage=1` 并配 `NumericParam Damage +1`，断言诊断输出 `Inactive: UnsupportedNumericParam` 且运行时未改写 `Damage` 原值。
- **`S25-R1-05`（辅槽交换补齐逐次绝对结算与支付牌离手落堆断言）**：
  - [HeroKillS25CrossSourceAndSwapTest.cpp](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp)：`HeroKill.S25.Seals.EquivalentSupportSlotSwapInvariance` 逐次断言实际提交的 2 张支付牌与 `PaidCostCardIds` 一致、确实离开手牌并进入弃牌堆；按每次成败分别断言绝对体力（成功 `+1`）与绝对手牌数（成功 `-2 费 +3 主摸(2+2-1) +1 子摸 = +2`、失败 `-2`），同时断言至少发生 1 次自然成功且两局全部输出零差异。

### 五项硬门禁自测（第 3 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 全部新增/改动头源码与测试均使用全中文注释，标明职责、依赖与生命周期边界。 |
| 单文件行数 | 扫描 `Source/` 与 `Tools/` 共 146 个手写文件（按编辑器精确行号计），最长 `992` 行（`HeroKillS19ARegressionTest.cpp`），`HeroKillSkillRegistry.cpp` 981 行、`HeroKillSkillExecutor.cpp` 979 行、`HeroKillEventStack.cpp` 909 行、`HeroKillS25SealRuntimeGatesTest.cpp` 866 行；达 1000/1500 行均为 `0`。 |
| UE 编译 | `Tools\Scripts\BuildEditor.bat` 退出码 `0`（UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0），Core 与 Tests 实际编译重链，零错误、零警告。 |
| 全量无头测试 | `Tools\Scripts\RunHeadlessTests.bat` 退出码 `0`，**130/130** 全部通过（`0` 失败、`0` 警告、`0` 漏跑、`0` 进行中），保留 Step 24 基线 121 项与既有 7 项 `HeroKill.S25.*`，新增 2 项 `HeroKill.S25.*`（共 9 项），含通过的 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[第 3 轮送审测试报告](../AutomationReports/Run_20261217_124355_676254/index.json) |
| Git 检查 | 工作区 `git diff --check` 与暂存区 `git diff --cached --check` 退出码均为 `0`。 |

---

## 第 1 轮整改与第 2 轮送审（2026-12-17）

### 逐项整改说明（对应 `REVIEW.md` `S25-R1-01`～`S25-R1-05`）

- **`S25-R1-01`（统一按实际触发时点预检生效定义与追加子效果）**：
  - `FHeroKillSkillRecheckContext` 新增 `TriggerTiming` 字段；主动技意图（`HeroKillEventStack.cpp`）、主动技提交（`HeroKillSkillExecutor.cpp`）及 `HeroKillSealRuntime.cpp` 均将主动技触发时点统一为 `ActivePlayPhase`，被动与嵌套入口传入实际监听时点。
  - `FHeroKillSkillEffects::ValidateExecutableEffects` 同步完整校验 `Def.Effects` 与 `Def.AppendedSealEffects`（拦截缺参数 `EFF_JUDGMENT_DRAW`、非法时点/目标规则 `EFF_MODIFY_DAMAGE` 及追加非法转化/嵌套处理器）；`ApplyEffectsAndFinishRecord` 中原 `FindChecked` 全部改为安全判空。
  - 主动意图/提交、被动初筛（`TryTriggerTiming`/`TryDispatchPostDamage`）、嵌套时点（`HeroKillSkillChain`）及 `TryRecheck` 全部使用生效定义 `EffectiveDef` 预检。
  - 新增 `HeroKill.S25.Seals.PrecheckAppendedEffectsAndTimings`：验证主动 `ActivePlayPhase` 缺参 `EFF_JUDGMENT_DRAW` 在意图预检即拦截，被动确认前装入坏辅印时安全跳过，均零费用、零计次、零随机流消耗。
- **`S25-R1-02`（转化技、强制被动与可选确认改费链路一致）**：
  - 转化技意图预检（`HeroKillEventStack.cpp`）与专用提交（`HeroKillSkillExecutor.cpp`）统一传入生效定义 `EffectiveDef`（同步 `Cost.CardCount` 与 `CostCardCount`）。
  - 强制被动加费在 `TryTriggerTiming`/`TryDispatchPostDamage` 与 `TryRecheck` 中统一用生效定义拦截或跳过，不再带着空费用数组进入执行失败。
  - 新增 `HeroKill.S25.Seals.CostModificationAcrossConvertAndTriggers`：覆盖转化减费至 0（0 底牌成功、交 1 张旧费被拒）、强制被动加费在触发入口明确拒绝且零消耗、可选被动加费确认交不足被拒且原请求保持可重试交足成功。
- **`S25-R1-03`（追加子效果独立父子事件与操作级预算）**：
  - `FHeroKillSkillDefinition` 新增独立 `AppendedSealEffects`（不再平铺进 `Effects`）；`FHeroKillSkillExecutionRecord` 新增 `ExecutedSubEffectTrace`。
  - `HeroKillSkillEffects.cpp` 执行每条 `AppendedSealEffects` 前正式调用 `Battle.TryPushChildEvent` 分配子事件并扣减操作级事件预算、写入 `SealSubEffect` 触发轨迹与父子事件轨迹，完成后 `TryPopChildEvent`；预算不足时在提交前立即进入 `BudgetExceeded`。
  - 新增 `HeroKill.S25.Seals.AppendedSubEffectBudgetAndOrder`：验证 1 根 + 2 子在预算=3 时全部按优先级顺序完成并记录父子轨迹，预算=2 时第 2 条子效果在提交前触发 `BudgetExceeded` 且零提交。
- **`S25-R1-04`（`Distance`/`TargetCount` 数值修正实际消费与明确诊断）**：
  - `HeroKillSealRuntime.cpp` 将 `Distance`/`AttackRange` 与 `TargetCount` 汇总写入 `SealAttackRangeDelta` 与 `SealTargetCountDelta`；`HeroKillVirtualCardConvert::ValidatePrecheck` 将 `SealAttackRangeDelta` 叠加到 `Distance.AttackRange`（最低限幅 1）；`HeroKillSkillRegistry::ValidateTargetRule` 与 `HeroKillSkillEffects::ApplyEffectsAndFinishRecord` 消费 `SealTargetCountDelta`（有效目标上限被压至 0 时拒绝）。
  - `HeroKillSealBinding.cpp` 的 `GetSealBindingDiagnostics` 对匹配到技能但无对应消费点的 `NumericParam` 显式输出 `Inactive: UnsupportedNumericParam`（标明槽位、修正 ID 与参数名）。
  - 新增 `HeroKill.S25.Seals.NumericDistanceTargetCountAndDiagnostics`：验证面对防御马（距离 2）时 `Distance +1/-1` 转化杀正负例、`TargetCount -1` 压至 0 拒绝及不适用参数产出 `Inactive: UnsupportedNumericParam`。
- **`S25-R1-05`（补齐四象限与等价辅槽交换关键断言）**：
  - `HeroKill.S25.Seals.FourQuadrantAndTargetDeath` 补齐双方 `bRollSuccess`、防方子效果执行条数、攻防及自带技各自的 `SkillFunnel` 有效自然分母与自然成功数、以及回合与整局双计次断言。
  - `HeroKill.S25.Seals.EquivalentSupportSlotSwapInvariance` 升级为非零费用净变化（1+2-1=2）、正负数值混合（2+2-1=3）、实际支付牌实体 ID 列表、可观察父子事件子效果轨迹 `ExecutedSubEffectTrace`、条件替换决胜与追加顺序，并补充 `Merge`/`Independent`/`Override` 同名策略交换验证。

### 五项硬门禁自测（第 2 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 新增 `HeroKillS25SealRuntimeGatesTest.cpp` 及全部改动处均使用全中文注释，写明职责、依赖与生命周期边界。 |
| 单文件行数 | 扫描 `Source/` 与 `Tools/` 共 147 个手写文件，最长 `992` 行（`HeroKillS19ARegressionTest.cpp`），`HeroKillSkillRegistry.cpp` 为 `981` 行、`HeroKillSkillExecutor.cpp` 精简至 `967` 行、`HeroKillEventStack.cpp` 为 `909` 行；达 1000/1500 行的文件均为 `0`。 |
| UE 编译 | `Tools\Scripts\BuildEditor.bat` 退出码 `0`（UE 5.4.3，VS 2022 14.38.33145，Windows SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools\Scripts\RunHeadlessTests.bat` 退出码 `0`，**128/128** 全部通过（`0` 失败、`0` 警告、`0` 漏跑），保留 Step 24 基线全部 121 项并含全部 7 项 `HeroKill.S25.*` 及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[第 2 轮测试报告](../AutomationReports/Run_20261217_122252_261f21/index.json) |
| Git 检查 | 工作区 `git diff --check` 与暂存区 `git diff --cached --check` 退出码均为 `0`。 |

---

## 第 1 轮实施与自测（2026-12-17）

### 代码改动

- **新增 `Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp`（与 `HeroKillBattle.h` 声明）**：实现 `FHeroKillBattle::ResolveEffectiveSkillDefinition`，全程只读求值并按 `(Priority 降序, SourceKey 升序, ModifierId 升序)` 确定性排序，依次应用：
  1. 主印授予等级与参数覆写（沿用 Step 24 `ApplyMainSealSkillLevel`）；
  2. `NumericParam`（`Add`，`int64` 防溢出累加，按字段合法区间限幅：`DrawCount`/`Heal`/`TargetCount`/`Distance`/`Damage` 下限 0，`DamageDelta` 允许负值）；
  3. `QuotaCostCondition`：限次（`LimitPerTurn`/`LimitPerMatch`）与费用（`DiscardCount`/`CostDiscardCount`/`CardCount`）合计后最低截断为 0 且保留已用次数；若原有限次被减至 0，显式标出避免误判为“0=无限制”；触发条件先按最高优先级+稳定键决胜应用 `ReplaceCondition`，再按稳定顺序去重追加 `AppendCondition`；
  4. `AppendedSubEffect`（`AppendEffect`）：按稳定顺序校验 `TriggerTiming` 与已注册条件谓词后追加子效果，保持 `EFF_TRIGGER_TIMING` 位于效果序列末尾。
- **最小化核心接入（严控大文件行数）**：
  - `HeroKillSkillRegistry.cpp`（964 行）：`TryRecheck` 接入 `ResolveEffectiveSkillDefinition`，统一按修正后的条件、费用、限次（含压至 0 标记）与追加子效果执行双点只读重验。
  - `HeroKillSkillExecutor.cpp`（993 行，仅净增 3 行）：`TryCommitActiveSkill` 与 `ExecuteConfirmedSkill` 接入 `ResolveEffectiveSkillDefinition`，锁定生效定义与主印授予等级。
  - `HeroKillEventStack.cpp`（909 行）：主动技意图预检与 `SkillConfirm` 响应费用牌校验同步使用 `ResolveEffectiveSkillDefinition`。
  - `HeroKillStrikePlay.cpp` 与 `HeroKillSkillEffects.cpp`：`BeforeStrikeDamage` 支持防御方 `EFF_MODIFY_DAMAGE` 写入 `Battle.Strike.TargetModifier`（来源侧写入 `SourceModifier`，经现有 `ComputeFinalDamage` 托底 0 结算）。
- **新增 `Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp`**：
  - `HeroKill.S25.Seals.FourQuadrantAndTargetDeath`：英雄自带被动（造成实际伤害 `> 0` 且目标存活时摸牌）+ 攻击方主印（概率增伤 `+1`）+ 防御方防御技与辅印（追加概率减伤 `-1`），全程走自然随机流验证四象限（都失败→1 伤、仅攻成→2 伤、仅防成→0 伤无后续摸牌、都成功→1 伤）及目标因伤阵亡离场（无后续摸牌）下的体力、手牌、触发顺序、技能随机流推进次数、限次与七级漏斗有效自然分母。
  - `HeroKill.S25.Seals.EquivalentSupportSlotSwapInvariance`：两枚同时涵盖固定/相对概率、`NumericParam`、`QuotaCostCondition`（限次/费用/条件）与 `AppendedSubEffect` 的辅印互换辅槽 0/1，逐项比对体力、精确手牌实体列表、限次、三路随机流、阈值序列、锁定概率日志与有效自然分母，验证零差异。
  - `HeroKill.S25.Seals.QuotaCostConditionAndSubEffectEdges`：验证限次被减至 0 拦截而不误判无限制、费用减至 0 零弃牌发动、`DrawCount` 负增量限幅为 0、错时点追加子效果不执行。

### 五项硬门禁自测

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 新增 `HeroKillSealRuntime.cpp`、`HeroKillS25CrossSourceAndSwapTest.cpp` 及修改处均使用全中文注释并写明职责、依赖与生命周期边界。 |
| 单文件行数 | 扫描 `Source/` 与 `Tools/` 共 146 个手写文件，最长 `993` 行（`HeroKillSkillExecutor.cpp`），`HeroKillSkillRegistry.cpp` 为 `964` 行、`HeroKillEventStack.cpp` 为 `909` 行；达到 1000/1500 行的文件均为 `0`。 |
| UE 编译 | `Tools\Scripts\BuildEditor.bat` 退出码 `0`（UE 5.4.3，VS 2022 14.38.33145，Windows SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools\Scripts\RunHeadlessTests.bat` 退出码 `0`，**124/124** 全部通过（`0` 失败、`0` 警告、`0` 漏跑），保留 Step 24 基线全部 121 项并新增 3 项 `HeroKill.S25.*`，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[完整测试报告](../AutomationReports/Run_20261217_120426_c93b2c/index.json) |
| Git 检查 | 工作区与暂存区 `git diff --check` 退出码均为 `0`。 |

### 验证边界

- 本轮验证基于 Windows Editor 无头合成夹具与固定种子自然随机流；正式内容清单覆盖率、SQLiteCore 持久化（Step 26）、桌面 UI（Step 27～31）与独立发布包验收仍按后续步骤推进。
