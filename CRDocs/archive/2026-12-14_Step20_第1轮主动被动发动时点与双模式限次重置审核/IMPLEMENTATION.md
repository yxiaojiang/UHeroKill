# Step 20 第 1 轮实施与自测记录（归档）

## 第 1 轮实施记录 — Step 20 主动/被动/强制/可选先确认发动时点与双模式限次重置（2026-12-14）

### 一、前置收口与归档动作

1. 已刷新 `.claude/SessionBrief.md`、`.claude/Plan.md` 与 `.claude/contexts/00-index.md`，完成带步骤号的 Step 19B 独立提交（Commit `039afb6`，含新增源码与 Step 19A 第 3～5 轮归档目录，排除 `AutomationReports/`、`Temps/`）。
2. 已将 Step 19B 第 1～2 轮活动记录完整归档至 [`CRDocs/archive/2026-12-14_Step19B_统一数据驱动派发技能双点重验与固定种子回归审核/`](../2026-12-14_Step19B_统一数据驱动派发技能双点重验与固定种子回归审核/INDEX.md)，并更新 [`CRDocs/archive/INDEX.md`](../INDEX.md)；[`CRDocs/DEFERRED.md`](../../DEFERRED.md) 保留 `S19B-D01` 并指向归档复审记录。

### 二、Step 20 核心改动清单

1. **技能注册表真实计次与双生命周期重置**
   - [HeroKillSkillRegistry.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h) / [HeroKillSkillRegistry.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp)：新增 `TryIncrementUsage`（同步累加 `UsedThisTurn` 与 `UsedThisMatch`）、`ResetTurnUsage(SkillsById)`（`ResetTiming == Turn` 时回合末归零 `UsedThisTurn`，`ResetTiming == Match` 与 `UsedThisMatch` 整局保留至新局）、只读 `GetAllInstances`。
2. **事件与决策请求扩展**
   - [HeroKillEventTypes.h](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h)：在 `EHeroKillRequestKind` 新增 `SkillConfirm`（第一步「是否发动技能」询问）与 `SkillEffectTarget`（判定成功后的目标或分支选择）；新增 `FHeroKillActiveSkillIntent` 承载主动技待确认意图；扩展 `FHeroKillDecisionRequest`（`SkillInstanceId`、`SkillDefId`、`AllowedTargetSeats`、`AllowedBranches`）与 `FHeroKillResponse`（`CostEntityCardIds`、`ChosenTargetSeat`、`ChosenBranch`），完全向后兼容既有请求类型。
3. **技能执行器（新增独立单元，避免上帝类）**
   - [HeroKillSkillExecutor.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillExecutor.h) / [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)：
     - **费用牌只读校验**（`ValidateSkillCostCards`）：校验非负费用、`int64` 合计防溢出、去重、在持有者手牌区及可选颜色门槛。
     - **主动技能**（`TryCommitActiveSkill`）：出牌阶段复验资格、限次与费用，开启根操作分配事件预算，锁定修正、扣费、按策略落账计次并执行概率判定与效果。
     - **被动强制技能（锁定技）**（`TryTriggerTiming`）：仅收集 `ListenTiming == TimingName` 的启用技能，按 Step 19 确定性顺序排序，出队前实时重验；`MandatoryTrigger` 不弹确认提示，直接锁定修正、计次、判定与结算。
     - **被动可选技能（含概率可选技）**：出队重验通过后第一步先挂起 `SkillConfirm`（`Activate` / `Decline`）；玩家放弃则记录 `EHeroKillFunnelPath::PlayerDeclined`，零扣费、零计次、零抽技能随机流、不进有效自然判定分母；玩家确认发动则执行确认前二次重验（等待期间来源失效/死亡/禁用/超限时安全跳过零消耗且不卡死），复验通过后锁定修正并支付费用，`OnActivate` 立即计次 +1，随后调用 `FHeroKillPermyriad::TryRoll` 执行万分比判定，`OnSuccess` 仅在判定成功时计次 +1（两种计次均在派发子事件/目标选择前落账）；判定成功且需要后续选择时再挂起 `SkillEffectTarget`，后续目标失效时记 `NaturalSuccessTargetLost` 且绝不撤销已完成判定、费用与计次。
4. **对局集成与测试夹具**
   - [HeroKillBattle.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [HeroKillBattle.cpp](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp)：内置 `SkillRegistry`、`SkillFunnel`、`SkillRollStats`、`ActiveSkillIntent`、`SkillTrigger`、`SkillExecutionLog`；`TryStart` 自动为双方英雄注册 `InnateSkillIds`（新局天然重置整局计次）；暴露 `TrySetActiveSkillIntent` / `TryCancelActiveSkillIntent` / `TryCommitActiveSkillIntent` 与只读查询接口。
   - [HeroKillTurnFlow.cpp](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp)：`FinishTurn` 调用 `SkillRegistry.ResetTurnUsage(SkillsById)` 并清空 `ActiveSkillIntent`；`TryEndPlay` 清空 `ActiveSkillIntent`。
   - [HeroKillEventStack.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：实现主动技能意图设置/取消/提交入口；在 `ValidateDecision` 与 `TrySubmitResponse` 接入 `SkillConfirm` 与 `SkillEffectTarget`；`TrySuspendForDecision` 打开新请求前整结构体重置 `OpenRequest` 防止旧字段残留；`MarkInternalFault` 同步清空 `ActiveSkillIntent`。
   - [HeroKillZoneEffects.h](../../../Source/HeroKillCore/Public/Effects/HeroKillZoneEffects.h)：仅新增 `friend class FHeroKillSkillExecutor;` 授权执行器调用内部受控 `TryDrawForSeat`。
   - [HeroKillBattleTestAccessor.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattleTestAccessor.h) / [HeroKillBattleTestAccessor.cpp](../../../Source/HeroKillCore/Private/Battle/HeroKillBattleTestAccessor.cpp)：新增测试专用 `GetSkillRegistryMutableForTest` 与一次性强制判定注入 `SetNextSkillRollOverrideForTest`。
5. **Step 20 自动化回归**
   - [HeroKillS20SkillActivationTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp)：新增 5 项 `HeroKill.S20.*` 用例，分别验证主动技取消零损耗与提交扣费、强制锁定技仅监听时点无弹窗自动生效、可选概率技先确认/放弃零损耗不入分母/确认预检拒绝与重提/判定成功后分支选择及目标中途失效不撤销判定、按发动与按成功计次差异及前置落账、每回合重置与整局保留及新局重置。

### 三、五项硬门禁自测结果

| 门禁 | 执行命令 / 检查方式 | 结果 |
| --- | --- | --- |
| 1. 全中文注释 | 检查本次新增与修改的全部 `.h`/`.cpp` 文件 | 通过，类/结构体/公开接口与非显性分支均含中文注释 |
| 2. 1000 / 1500 行红线 | PowerShell 统计 `Source/` 与 `Tools/` 全部手写源码行数 | 通过，全工程最长 929 行（`HeroKillS19ARegressionTest.cpp`），本次改动最长为 `HeroKillSkillExecutor.cpp`（896 行）、`HeroKillEventStack.cpp`（825 行）、`HeroKillS20SkillActivationTest.cpp`（740 行），均低于 1000 行 |
| 3. UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat`（注册表定位 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0） | 通过，退出码 `0`，零错误零警告 |
| 4. 无头全量自动化回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 通过，退出码 `0`，发现 76 项，成功 76、失败 0、警告 0、未跑 0；含 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 与 5 项 `HeroKill.S20.*`。[报告](../../../AutomationReports/Run_20261214_142412_2eac7b/index.json) |
| 5. Git 洁净门禁 | `git diff --check`、`git diff --cached --check`、`Tools\Scripts\GitDiffCheck.bat` | 通过，均返回 `0`，无构建脏产物 |

### 四、未验证边界

- 仅在 Windows Editor 与无头纯 C++ 环境验证；持续修正光环禁用/恢复、转化技生成虚拟牌、父子连锁与同名冲突归 Step 21，触发型装备技能结算归 Step 22，主印来源实时绑定见 `DEFERRED.md` (`S19B-D01`，归 Step 23～24)，正式 V1 内容与发布包实机分别归 Step 34、35。
