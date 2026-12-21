# Step 28A 第 1 轮实施与送审记录（2026-12-21｜归档）

> 基线提交为 `a5cf980`（Step 28 收口）。本文件自活动区 `CRDocs/IMPLEMENTATION.md` 完整移出归档，相对路径已按归档层级调整。

## 第 1 轮送审（2026-12-21｜Review Tier `L2`）

### 一、职责拆分与反上帝类（均 `< 800` 行目标）

1. **拆分 `HeroKillEventStack.cpp`（原 953 行）**：
   - [HeroKillEventStack.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)（607 行）：保留待确认意图、根操作生命周期、事件预算与诊断、异常封口、带 `FrameKind` 的 `TryPushChildEventWithKind` 与一次性子结果传递 `TryPopChildEventWithOutcome`。
   - [HeroKillDecisionPrecheck.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillDecisionPrecheck.cpp)（423 行）：独立承接 `ValidateDecision` 只读预检，覆盖原有 6 类与新增 8 类请求类型。
   - [HeroKillEventResumeRouter.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp)（219 行）：独立承接 `ResumeTopFrame`（按栈顶 `FrameKind + EventId + ResumeCursor` 统一路由恢复，并一次性消费子结果）与 `TrySubmitResponse` 分发。
2. **拆分 `HeroKillSkillExecutor.cpp`（原 979 行）**：
   - [HeroKillSkillExecutor.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)（640 行）：保留主动技提交、队列启动/推进、确认与效果目标选择及单条执行。
   - [HeroKillSkillCombatHooks.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillCombatHooks.cpp)（151 行）：独立承接时点派发（`TryTriggerTiming`）与可执行/费用只读校验委托。
   - [HeroKillSkillDamageAndPhaseHooks.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp)（206 行）：独立承接伤害角色分离派发（`TryDispatchPostDamage`）及子队列收尾（优先经 `ResumeTopFrame` 恢复父帧）。
3. **新增轻量纯 C++ 值类型续体与扩展锦囊模块**：
   - [HeroKillResumeTypes.h](../../../Source/HeroKillCore/Public/Events/HeroKillResumeTypes.h)：定义 `FHeroKillStrikeTargetMarks`、`FHeroKillDamageContinuation`、`FHeroKillJudgmentContinuation`、`FHeroKillDelayedActiveContinuation`、`FHeroKillPhaseHookConfig`、`FHeroKillTurnPhaseContinuation` 与 `EHeroKillTrickMode`（零 `UObject`、零动态键值字典、零堆分配节点、零正式英雄 ID 硬编码）。
   - [HeroKillTrickModes.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp)（402 行）：独立承接决斗轮询、借刀内嵌攻击与五谷亮牌池。

### 二、核心机制落地

1. **统一恢复与外层让位重签**：
   - [HeroKillEventTypes.h](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h)：新增 `EHeroKillEventFrameKind`（10 类帧）、`EHeroKillJudgmentSourceKind`（延时/技能/防具）与 8 类 Step 28A 请求类型；`FHeroKillEventFrame` 新增 `FrameKind`、`WaitingChildEventId`、`bChildResultPending`、`LastChildOutcome`。
   - 外层 `StrikeDefend` 让位给子事件（重叠第二刀/反击/防御中防具判定）时显式标记 `bReopenDefendOnChildReturn = true`，子事件弹出后由 `ResumeTopFrame` 重新挂起并签发全新 `RequestSeq`（旧序号严格拒绝，不误伤 S22 `AfterStrikeDefended` 追击回归）。
2. **战斗嵌套、转移重算与扩展锦囊**：
   - [HeroKillStrikePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)（464 行）：新增 `SuspendedStrikes` 栈、`TryBeginNestedStrike`、`RecalculateTargetMarks` 与 `TryTransferTarget`（B222/B273 先清空旧目标标记再按新目标重算，并重签序号）。
   - [HeroKillDamagePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)（655 行）：新增 `SuspendedDamages` 栈、`TryApplyWithTransfer`、`ContinueAfterTransferResponse`、`ResumeActiveDamage`（实伤前整笔转移保留原 `SourceSeat`；支持 B76 与 B289 豁免标志）；`CompleteDeferredParent` 优先经 `ResumeTopFrame` 路由。
   - [HeroKillTrickPlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp)（400 行）与 `HeroKillTrickModes.cpp`：支持多层无懈（`bEnableMultiLayerNullify`，修复反制移牌取 `Response.ResponderSeat`）、决斗交替出杀、借刀内嵌攻击与放弃交武器、五谷公开亮牌池与剩余弃置。
3. **四步真实判定、延时牌驻留与六阶段挂起**：
   - [HeroKillJudgment.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp)（594 行）：保留兼容同步 `TryFlip`，新增四步 `TryBeginInteractive`（翻前取消：延时留置/技能封锁至回合末/防具仅本次机会禁重判 B192；翻牌入结算区且双空/禁回收返回 `NoJudgmentCard` 不改判不计失败；翻后逆时针改判旧牌即弃且每来源至多一次、装备离区即失效；按有效花色求值不改原牌并支持直接取牌）。
   - [HeroKillDelayedPlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)（841 行）：增加生效 `CardName` 统一禁重；交互模式逐牌结算（无懈链→四步判定→雷伤/濒死/救回→取牌窗口→留置/传递/弃置）；绕场无合法接收者留回原主并停判防死循环；提供摸牌替代/修正、弃牌后换牌、结束阶段摸牌/选人跳回合挂起窗口。
   - [HeroKillTurnFlow.cpp](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp)：按 `PhaseHookConfig` 显式开关接入六阶段挂起窗口，并在 `FinishTurn` 清理 `DisabledJudgmentSourcesThisTurn`。
4. **新增 `HeroKill.S28A.*` 正式无头回归**：
   - [HeroKillS28AResumeAndJudgmentTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp)：
     - `HeroKill.S28A.Combat.NestedStrikeMarksTransferAndMultiTrick`（重叠两刀、转移重算 B222/B273、旧序号拒绝、整笔转伤、多层无懈、决斗轮询、借刀内嵌攻击、五谷亮牌池）；
     - `HeroKill.S28A.Judgment.FourStepCancelModifyArmorAndDelayed`（技能取消封锁、防具取消仅本次禁重判与下一次机会恢复 B192、改判旧牌即弃与有效花色不改原牌、无牌可判禁改判、同名延时禁重、雷伤濒死救回取致伤牌、传递无接收者停手防死循环）；
     - `HeroKill.S28A.Phases.SixPhaseSuspendAndResume`（摸牌替代不补常规摸牌、弃牌后换牌、结束选人跳整回合仍结到期时钟）。

### 三、五项硬门禁自测（第 1 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮全部新增与改动文件注释均为中文，写明职责、依赖与生命周期边界，无英文流程注释。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **183** 个手写文件（不含 `__pycache__` 与外部未跟踪 `Tools/bundle.py`），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；事件栈与技能执行器拆分单元均 `< 800` 行（607/423/219/640/151/206）。说明：`HeroKillDelayedPlay.cpp` 为 841 行（含交互式延时与阶段窗口），未达 1000 预警线。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（27/27 动作，42.41 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**148/148** 全部通过（0 失败、0 警告、0 漏跑、0 进行中，6.14 秒），含全部 10 项 S26、3 项 S27、2 项 S28、3 项 S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 不存在。[第 1 轮送审报告](../../../AutomationReports/Run_20261221_102345_c03ede/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（仅原有 LF/CRLF 提示）；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 四、验证边界与待审说明

- 本步验证限本机 Windows Editor 无头与纯内存隔离夹具，未接 UI、未接入正式 106 牌/39 英雄；通用支付前只读预检、统一 `0..N` 底牌响应载荷、整批空手触发与观察者脱敏视图归属 **Step 28B**。
- 待第 1 轮 `L2` 独立审核。
