# 执行者实施与自测记录归档 · Step 19A 第 1 轮

> 归档自活动区 `CRDocs/IMPLEMENTATION.md`，正文与原活动区一致，仅调整相对路径，未改任何验证证据与未验证边界。

## 第 1 轮实施记录 · Step 19A（2026-12-13）

- **对应任务**：`Plan.md` Step 19A（对应已采纳定稿 [`PlanDocs/HK-CORE-002/PROPOSAL.md`](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L40-L86) 第 2 节）
- **前置交接**：Step 19 已于提交 `e7e213e` 独立收口，HK-CORE-002 已于 `f4afc85` 收口更新开发计划。Step 19 的第 1 轮完整审核记录已归档至 [`2026-12-13_Step19_技能定义加载多来源注册与出队动态重验审核/INDEX.md`](../2026-12-13_Step19_技能定义加载多来源注册与出队动态重验审核/INDEX.md)，并登记于 [`archive/INDEX.md`](../INDEX.md)。归档正文与原活动区一致，仅调整相对路径，未改任何审核结论。
- **Review Tier**：`L2`（中等级）

### 实际改动清单

1. **开局校验、接口分层与旧骨架入口隔离（§2.1）**：
   - [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [`HeroKillBattle.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp)：`TryStart` 独立校验并原子替换，深拷贝 Core 层 `CardsById`，尊重 `Deck.bShuffle` 开关（`true` 时开局发牌前走洗牌流，`false` 保持原序零消耗）；删除 `SeatAttackRange / SeatOffensiveMod / SeatDefensiveMod` 三个缓存数组，将零散续体收敛为 `FHeroKillStrikeContinuation / FHeroKillDyingContinuation / FHeroKillTrickContinuation`。
   - [`HeroKillTurnFlow.cpp`](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp)：建立统一顶层行动闸门 `EnsureCanAct / EnsureCanActCurrentPhase`（同时校验 `!bInternalFaulted`、`MatchOutcome == None`、`!OpenRequest.bOpen`、`EventStack.Num() == 0`、行动座位存活与阶段匹配）；`FinishTurn` 在双人局任一方已死时立即判终局，绝不把回合交给死人。
   - [`HeroKillBattleTestAccessor.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattleTestAccessor.h) / [`HeroKillBattleTestAccessor.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattleTestAccessor.cpp)：将原仅用于 S10/S11 骨架的 `TryPlayFromHand`、`TryCommitPlayIntent` 以及 `TryArrangeCards / TrySetSeatHp / TryAddSeatStatus / TrySetResumeCursor / BeginRoundProgressWindow / TryDispatchEvents` 和确定性故障注入入口隔离至专用测试访问器。
2. **统一防重入响应入口与提交后内部异常封口（§2.2）**：
   - [`HeroKillEventTypes.h`](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h)：新增 `EHeroKillRequestKind`（`StrikeDefend / DyingRescue / TrickNullify / SelectTargetCard`）、`FHeroKillResponse` 与测试用 `EHeroKillFaultInjectionPoint`；`FHeroKillDecisionRequest` 增加 `Kind` 与 `SourceEventId`。
   - [`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：实现统一对外响应入口 `FHeroKillBattle::TrySubmitResponse` 与只读预检 `ValidateDecision`（校验故障/终局/挂起帧/`BattleId`/`RequestSeq`/`ResponderSeat`/`Kind`/动作/来源手牌与白名单；空白名单拒交牌但放行 `Pass / Resolve`；预检拒绝保证零变更可重试）。预检通过并关闭请求后，如续体推进发生不可恢复内部失败，调用 `MarkInternalFault` 封口并阻断后续提交（绝不伪装成规则平局）。
   - [`HeroKillStrikePlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillStrikePlay.h) / [`HeroKillStrikePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)、[`HeroKillDamagePlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillDamagePlay.h) / [`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)、[`HeroKillTrickPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillTrickPlay.h) / [`HeroKillTrickPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp)：移除旧内部偷读 `RequestSeq` 的 `TryRespond / TryAnswerRescue / TryAnswer` 对外绕过入口，统一收归为 `ContinueAfterResponse` 内部续体；濒死无人救回时严格按“清区 → `bAlive = false` → 写入一次 `MatchOutcome` → 收尾父事件并停止后续询问”顺序执行。
3. **跨挂起操作级事件预算（§2.3）**：
   - 在 `FHeroKillBattle` 引入 `OperationEventCount` 与 `bOperationActive`，所有事件分配统一经 `TryAllocateEventId / CheckEventBudget` 并在移牌、扣血与抽随机数前拦截；超限立即置 `BudgetExceeded` 并封锁后续操作；仅在根事件彻底收尾且事件栈清空后通过 `EndRootOperation` 归零。非事件移牌（回合摸牌/弃牌/区域弃置）改用独立 `NextMoveBatchSeq`。
4. **装备实时派生与共用救援名单（§2.4）**：
   - [`HeroKillEquipmentPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillEquipmentPlay.h) / [`HeroKillEquipmentPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp)：`GetDistance` 每次实时读取双方装备槽并查 `Battle.CardsById` 派生 `AttackRange / OffensiveModifier / DefensiveModifier`；`FHeroKillStrikePlay::TryBegin` 直接调用 `GetDistance`，不再接受外部手传距离。
   - `FHeroKillBattle::GetSharedRescueCardIds()` 基于局内 `CardsById` 筛选 `bEnabled && Timing含Dying && EFF_HEAL_HP`，供杀、锦囊等所有伤害入口进入濒死时共用。
5. **判定回收、部分提交摸牌/延时判定封口与其余边界修复（§2.5）**：
   - [`HeroKillCardZoneManager.h`](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h) / [`HeroKillDrawRecycle.cpp`](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp) / [`HeroKillZoneEffects.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillZoneEffects.cpp)：`FHeroKillDrawResult` 增加 `bStateMutated`；凡回收或第一段摸牌已写入后失败，立即走 `MarkInternalFault` 封口。
   - [`HeroKillJudgment.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp)：摸牌堆非空时优先直翻原牌顶（零洗牌流消耗）；摸空且允许回收、弃牌堆非空时按五区隔离仅回收弃牌堆重洗再翻；双空或禁回收返回 `NoJudgmentCard` 且不计失败；实际翻牌置 `bRoundProgress = true`。
   - [`HeroKillDelayedPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)：`TryPlace` 过统一行动闸门与预算；延时牌任意离区（结算弃置、被拆、被转、死亡清区、夹具摆离）均调用 `CleanupDelayedBinding`；翻牌与弃置后摸牌失败走统一内部异常封口。
   - [`HeroKillVitality.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp)：校验 `!bInternalFaulted`、`MatchOutcome == None` 且 `Player->bAlive == true`，杜绝死人复活。
6. **既有测试适配与新增 `HeroKill.S19A.*` 无头用例**：
   - 适配 `HeroKillS10TurnFlowTest.cpp`～`HeroKillS15JudgmentEquipTest.cpp`，完整保留全部 52 项既有用例的名称与验收语义。
   - 新增 [`HeroKillS19AHardeningTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp)（6 项 `HeroKill.S19A.*` 用例）：
     - `HeroKill.S19A.Gate.StartClosureAndReentryGuards`
     - `HeroKill.S19A.Dying.TrickRescueRestoresParentAndDeathOnce`
     - `HeroKill.S19A.Fault.PartialCommitSealsAndPrecheckRetries`
     - `HeroKill.S19A.Budget.CrossSuspendShallowLoopAndReset`
     - `HeroKill.S19A.Equipment.RealtimeDerivationAcrossAllMutations`
     - `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes`

### 实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`Tools\Scripts\BuildEditor.bat`（解析引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / Windows SDK 10.0.19041.0）。
   - 首次全量相关编译 33/33 动作完成（耗时 `36.85s`），测试修正后增量重编 4/4 动作完成（耗时 `4.19s`），退出码均为 `0`，日志无错误行、无警告行。
2. **连续两次独立无头自动化回归与配置不变性**：
   - 命令：`Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R1_Run1` 与 `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R1_Run2`。
   - 两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=58, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`，用例集合与顺序逐项一致（涵盖原 S01～S19 全部 52 项 + 新增 S19A 6 项）。[第一次报告](../../../AutomationReports/S19A_R1_Run1/index.json) · [第二次报告](../../../AutomationReports/S19A_R1_Run2/index.json)
   - 两次运行前后三份配置 SHA-256 保持不变：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **物理行数、全中文注释与 Git 洁净门禁**：
   - 本步改动及新增手写文件均远低于 1000 行预警线与 1500 行硬上限：`HeroKillS19AHardeningTest.cpp` 806 行，`HeroKillEventStack.cpp` 480 行，`HeroKillS15JudgmentEquipTest.cpp` 430 行，`HeroKillBattle.h` 397 行，`HeroKillBattleTestAccessor.cpp` 345 行，`HeroKillDamagePlay.cpp` 324 行；`HeroKillCore` 仍仅依赖 UE `Core`，零反向依赖 `HeroKillData`。
   - 全部新增与修改的类型、公开方法与关键非显性分支均已编写全中文注释。
   - 回写本交接记录后运行 `Tools\Scripts\GitDiffCheck.bat` 与 `git diff --check` / `git diff --cached --check` 零报错，工作区无构建脏产物纳入跟踪，本步未提交、未标 `APPROVED`。

### 未验证边界

- 统一数据驱动派发（`FHeroKillCardPlayDispatcher::TryPlayCard`）、暗手牌脱敏选牌（`SelectTargetCard`）、加载器按职责拆分、技能实时双点重验及 30 局固定种子无头随机回归属于 **Step 19B**，本次未实施。
- 主动取消扣费、锁定技、可选概率技确认与真实扣费计次属于 **Step 20**，发布包实机验收属于 **Step 35**。
