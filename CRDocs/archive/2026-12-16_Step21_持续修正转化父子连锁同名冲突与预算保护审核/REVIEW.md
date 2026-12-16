# 独立审核记录（REVIEW）

> 本文件保留当前任务（Step 21）最近 3 轮独立审核与整改交接，最新在前。[归档索引](archive/INDEX.md)

## Step 21 第 2 轮独立复审（2026-12-16）

- **结论**　`APPROVED`
- **审核等级（Review Tier）**　`L2`（中等级）
- **审核范围**　基线 `3a84acc` 之上的 Step 21 全部工作区改动（19 个修改源码文件 + 9 个新增源码文件），逐项核销第 1 轮 `S21-R1-01`～`04`，复核调用链、边界条件与 [HeroKillS21ReviewRegressionTest.cpp](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp) 新增 5 项回归用例，并独立复跑五项硬门禁。
- **核心判断**　第 1 轮检出的 3 项 `P1` 阻断问题（`S21-R1-01`、`S21-R1-02`、`S21-R1-03`）与 1 项 `P2` 建议（`S21-R1-04`）均已按整改要求闭环修复且具备对应自动化回归，未发现新的 `P0/P1` 缺陷；独立复跑五项硬门禁全部通过（96/96 无头自动化 0 失败 0 警告 0 漏跑）。Step 21 当前范围独立审核通过。

### 一、第 1 轮问题逐项核销

| 问题 ID | 原级别 | 复审状态 | 核销依据 |
| --- | --- | --- | --- |
| `S21-R1-01` | `P1` | `RESOLVED` | [HeroKillSkillChain.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L169-L221) 压栈后保存 `SavedParentIndex`，异步挂起时经 `IsValidIndex` 校验精准回写本层续体；[HeroKillSkillExecutor.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L954-L970) 弹栈后按本层续体游标推进，避免同事件复用帧游标串层；关联路径 [HeroKillDamagePlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L127-L137) 将濒死救回后的伤害收尾挂在最外层伤害后队列。已由 `ThreeLevelsResumeInOrder`（新建帧与复用帧双路径）和 `RescueResumesDamageAfterNestedChoice` 回归验证。 |
| `S21-R1-02` | `P1` | `RESOLVED` | [HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L40-L48) 在 `ValidateExecutableEffects` 中收紧为仅允许 `Active` 模式且 `Effects.Num() == 1` 放行 `EFF_VIRTUAL_CARD_CONVERT`；独立检索确认主动意图、主动提交、直接时点、伤害后派发与嵌套时点 5 处入口均先经该预检。已由 `PassiveAndMixedRejectedBeforeCost` 验证强制/可选被动转化与混合主动技零损耗拒绝或隔离。 |
| `S21-R1-03` | `P1` | `RESOLVED` | 按方案①在 [HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L49-L57) 要求 `EFF_TRIGGER_TIMING` 必须位于 `Def.Effects` 末尾，同步与异步统一受控。已由 `RejectNonterminalTimingBeforeDispatch` 验证前置触发与双触发被隔离且零计次，末项触发合法执行。 |
| `S21-R1-04` | `P2` | `RESOLVED` | [HeroKillVirtualCardConvert.cpp](../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L589-L598) 在转化摸牌牌具备 `ResponseCardIds` 时复用 [FHeroKillTrickPlay::TryBeginLocked](../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L145-L187) 沿用根事件与原始底牌走抵消询问，已由 `DrawNullifyAndResolve` 覆盖两底牌抵消与零底牌放行；[HeroKillSkillChain.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L179) 同事件去重注释已与实现对齐；`HeroKillSkillExecutor.cpp` 降至 984 行（仍接近 1000 行预警线，留作 Step 22 扩展前非阻断提醒）。 |

### 二、独立复核证据（五项硬门禁）

| 复核项 | 独立执行命令 / 核验方式 | 独立结果 |
| --- | --- | --- |
| 1. 全中文注释规范 | 抽检本轮全部修改及新增源码文件（含 `HeroKillSkillChain.cpp`、`HeroKillSkillExecutor.cpp`、`HeroKillDamagePlay.cpp`、`HeroKillSkillEffects.cpp`、`HeroKillVirtualCardConvert.cpp`、`HeroKillTrickPlay.h/.cpp`、`HeroKillS21Fixture.h`、`HeroKillS21ReviewRegressionTest.cpp`） | 通过（职责、依赖、生命周期及关键分支均具中文说明） |
| 2. 单文件 1000/1500 行门禁 | 独立扫描 `Source/` 与 `Tools/` 全部 135 个手写源文件 | 通过，0 个文件 ≥ 1000 行，0 个文件 ≥ 1500 行；最长 `HeroKillS19ARegressionTest.cpp` 992 行、`HeroKillSkillExecutor.cpp` 984 行 |
| 3. UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat` | 通过（退出码 `0`，`Target is up to date`） |
| 4. 无头全量自动化回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 通过（退出码 `0`，独立报告 [index.json](../AutomationReports/Run_20261216_222026_82323f/index.json)：96/96 成功，0 失败、0 警告、0 漏跑、0 进行中，含 10 项 `HeroKill.S21.*` 与 Step 19B 压测） |
| 5. Git 洁净门禁 | `Tools\Scripts\GitDiffCheck.bat` 与 `git status --short --untracked-files=all` | 通过（退出码 `0`，已跟踪与 9 个未跟踪源码文件空白及换行规范无异常，未混入构建产物或报告） |

### 三、证据边界与非阻断提醒

- 本轮 `APPROVED` 仅代表 `STATUS.md` 所列 Step 21 范围在 Windows Editor 与无头纯 C++ 自动化环境下的验收闭环；抵消牌与独立伤害根帧使用测试夹具，未实现被动转化、转化伴生效果及子时点后同技能续跑（均在预检阶段零损耗拒绝或隔离）。
- 触发型装备归 Step 22，主印实时绑定 [S19B-D01](DEFERRED.md) 归 Step 23～24，正式内容与发布包实机分别归 Step 34、35。
- **非阻断提醒**：`HeroKillSkillExecutor.cpp` 当前为 984 行，Step 22 扩展前建议优先评估职责拆分，避免触及 1000 行预警线。

## Step 21 第 1 轮独立审核（2026-12-15）

- **结论**　`REJECTED`
- **审核等级（Review Tier）**　`L2`（中等级）
- **审核范围**　基线 `3a84acc` 之上的 Step 21 全部改动（19 个修改文件 + 7 个新增文件），涵盖实时被动光环与禁用/恢复、转化技（`0..N` 底牌）、父子技能连锁与四元组去重、三种同名冲突策略及异常递归 `BudgetExceeded` 诊断快照。
- **核心判断**　被动光环实时汇总、禁用/恢复幂等、同名冲突三策略（`Reject`/`Merge`/`Independent`）、`BudgetExceeded` 诊断快照以及 91/91 自动化基线整体实现清晰且五项硬门禁均通过；但独立代码复核在**多层嵌套异步恢复**、**非主动转化技效果静默空转**与**多效果技能子时点挂起顺序**三处发现实质性 `P1` 缺陷，需整改闭环后复审。

### 一、分级问题清单

#### `S21-R1-01`（`P1` · `OPEN`）三层及以上父子技能连锁异步挂起后丢失外层父续体并死锁事件栈
- **位置**　[HeroKillSkillChain.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L166-L218)、[HeroKillSkillExecutor.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L955-L979)
- **现象与根因**　`FHeroKillSkillChain::TryTriggerNestedTiming` 在调用子队列 `AdvanceTriggerQueue` 前将当前父续体压入 `Battle.ParentSkillTriggerStack`，但未保存该父续体的栈下标。当存在三层及以上嵌套（如祖父 `G` → 父 `P` → 孙可选技 `C`）且 `C` 挂起等待玩家响应时，调用栈逐层返回至 `HeroKillSkillChain.cpp:216`：内层 `P` 将 `ParentSkillTriggerStack.Last()`（即 `P` 自身）的 `bResumeParentOnChildFinish` 置为 `true`；外层 `G` 返回后执行同一句 `ParentSkillTriggerStack.Last().bResumeParentOnChildFinish = true`，仍写到栈顶 `P` 上，`G` 的 `bResumeParentOnChildFinish` 始终为 `false`。
- **影响**　玩家完成 `C` 的响应后，`P` 正常恢复并收尾，随后弹栈还原 `G` 时因 `G.bResumeParentOnChildFinish == false` 直接返回，导致：① `G` 队列中剩余同级技能被静默跳过；② `G` 的根事件帧永不弹栈、`EndRootOperation()` 不执行、`Battle.SkillTrigger.bActive` 保持 `true`，对局后续操作被永久死锁拒绝。
- **整改要求**　压栈 `Battle.ParentSkillTriggerStack.Add(Battle.SkillTrigger)` 后记录 `SavedParentIndex`，挂起回标时按 `SavedParentIndex`（校验 `IsValidIndex`）设置 `bResumeParentOnChildFinish = true`；补三层嵌套异步挂起自动化用例，验证孙技能响应后父与祖父剩余同级技能按 LIFO 顺序全部执行、事件栈归零且对局可继续推进。

#### `S21-R1-02`（`P1` · `OPEN`）`EFF_VIRTUAL_CARD_CONVERT` 在非主动技能上被误放行并静默空转
- **位置**　[HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L36-L45)、[HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L328-L412)、[HeroKillSkillExecutor.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L84-L94)
- **现象与根因**　`ValidateExecutableEffects` 对所有触发模式无条件放行 `EFF_VIRTUAL_CARD_CONVERT`，但仅主动技能提交入口 `TryCommitActiveSkill` 将其派发至 `FHeroKillVirtualCardConvert::TryCommitConversion`；被动触发路径（`MandatoryTrigger` / `OptionalTrigger`）走 `ExecuteConfirmedSkill` → `ApplyEffectsAndFinishRecord`，而 `ApplyEffectsAndFinishRecord` 循环中没有 `EFF_VIRTUAL_CARD_CONVERT` 处理分支。此外，若主动转化技在 `Effects` 中同时配置了其他伴生效果，`TryCommitConversion` 也会直接忽略伴生效果。
- **影响**　被动技能若配置 `EFF_VIRTUAL_CARD_CONVERT`，会通过预检、真实扣除费用/限次并消耗随机流，随后空跑并被记为 `bEffectApplied = true` 及漏斗 `NaturalSuccessApplied`，破坏“未支持效果路径必须零损耗明确拒绝”的核心契约。
- **整改要求**　在 `ValidateExecutableEffects` 中收紧规则：若当前仅支持主动转化技，则仅当 `Def.TriggerMode == EHeroKillSkillTriggerMode::Active` 且不混入被忽略的未执行伴生效果时才放行 `EFF_VIRTUAL_CARD_CONVERT`（或完整补齐被动转化与伴生效果执行）；补被动技能配置 `EFF_VIRTUAL_CARD_CONVERT` 零损耗隔离/拒绝的回归用例。

#### `S21-R1-03`（`P1` · `OPEN`）同技能内 `EFF_TRIGGER_TIMING` 异步挂起后仍继续执行后续效果
- **位置**　[HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L328-L405)
- **现象与根因**　`ApplyEffectsAndFinishRecord` 遍历 `Def.Effects` 时，当某条 `EFF_TRIGGER_TIMING` 派发的子时点挂起等待玩家响应（`bChildSuspended == true`），循环未中断也未持久化剩余效果索引，而是立刻继续执行同一技能的下一条效果。
- **影响**　若技能配置为 `[EFF_TRIGGER_TIMING, EFF_DRAW_CARDS]`，后置摸牌会在子技能尚未确认前提前落地，破坏父子事件栈 LIFO 顺序；若配置为 `[EFF_TRIGGER_TIMING, EFF_TRIGGER_TIMING]`，第二条会在 `Battle.OpenRequest.bOpen == true` 时再次嵌套触发并覆写挂起状态。
- **整改要求**　二选一闭环：① 在 `ValidateExecutableEffects` 中明确限制 `EFF_TRIGGER_TIMING` 必须位于技能 `Effects` 末尾（不允许在可挂起子时点后排布同技后续效果）；② 或在续体中保存未执行完的效果索引并在子时点异步收尾后恢复。补对应自动化回归验证。

#### `S21-R1-04`（`P2` · 非阻断建议）转化摸牌锦囊抵消通路、去重预算注释与 `HeroKillSkillExecutor.cpp` 行数预警
- **位置**　[HeroKillVirtualCardConvert.cpp](../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L573-L588)、[HeroKillSkillChain.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L177-L191)、[HeroKillSkillExecutor.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)
- **建议**
  1. `TryCommitConversion` 对 `EFF_DRAW_CARDS` 目标牌直接 `TryDrawForSeat`，未在 `TargetCardDef->ResponseCardIds.Num() > 0` 时转入 `FHeroKillTrickPlay` 抵消挂起流程；当前演示摸牌牌无抵消名单不阻断 Step 21，建议后续扩展转化锦囊前统一对齐。
  2. `HeroKillSkillChain.cpp:177` 注释称 `bReuseSameEventId == true` 仍记一次预算，实际代码跳过 `TryPushChildEvent` 未扣预算（四元组去重可防死循环），建议同步注释或显式校验预算。
  3. `HeroKillSkillExecutor.cpp` 当前已达 **993 行**，距 1000 行预警线仅 7 行，本轮整改及 Step 22 扩展时请控制增量或提前拆分。

### 二、独立复核证据

| 复核项 | 独立执行命令 / 核验方式 | 独立结果 |
| --- | --- | --- |
| UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat` | 通过（退出码 `0`，`Target is up to date`） |
| 无头全量自动化回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 通过（退出码 `0`，91/91 全部通过，0 失败、0 警告、0 漏跑；报告 [index.json](../AutomationReports/Run_20261215_215338_8aead8/index.json)） |
| 单文件 1000/1500 行门禁 | 独立扫描 `Source/` 与 `Tools/` 全部 133 个手写文件 | 通过，0 个文件 ≥ 1000 行；最长 `HeroKillSkillExecutor.cpp` 993 行、`HeroKillS19ARegressionTest.cpp` 992 行 |
| Git 洁净门禁 | `Tools\Scripts\GitDiffCheck.bat` | 通过（退出码 `0`，已跟踪与 7 个未跟踪文件空白及换行规范无异常） |
| 代码与调用链审查 | 逐行核对 19 个修改 diff 与 7 个新增源文件 | 检出 3 项 `P1` 阻断问题（`S21-R1-01`、`S21-R1-02`、`S21-R1-03`）与 1 项 `P2` 建议（`S21-R1-04`） |

### 三、证据边界与历史追溯

- 本轮仅在 Windows Editor 与无头纯 C++ 自动化环境完成复核，未涉及触发型装备（Step 22）、主印实时绑定 `S19B-D01`（Step 23～24）及发布包实机（Step 35）。
- 上一阶段 Step 20 终审记录见 [Step 20 终审归档](archive/2026-12-14_Step20_主动被动发动时点与双模式限次重置审核/REVIEW.md)。
