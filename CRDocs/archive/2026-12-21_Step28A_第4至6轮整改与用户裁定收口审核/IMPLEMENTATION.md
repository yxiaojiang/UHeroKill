# Step 28A 第 4～6 轮实施与自测记录（归档）

> 本文件自活动区 `CRDocs/IMPLEMENTATION.md` 完整移出归档，相对路径已按归档层级调整。结论、问题 ID 与证据边界未改。

# Step 28A 实施与自测记录（IMPLEMENTATION）

> 基线提交为 `a5cf980`（Step 28 收口）。Step 28 第 1～2 轮已完整归档至 [Step 28 终审归档](../2026-12-21_Step28_第1至2轮多人全链路与终审通过审核/INDEX.md)；Step 28A 第 1 轮已完整归档至 [Step 28A 第 1 轮归档](../2026-12-21_Step28A_第1轮事件恢复判定与六阶段挂起审核/INDEX.md)；Step 28A 第 2 轮已于写入第 5 轮前完整归档至 [Step 28A 第 2 轮归档](../2026-12-21_Step28A_第2轮整改与独立复审审核/INDEX.md)；Step 28A 第 3 轮已于写入第 6 轮前完整归档至 [Step 28A 第 3 轮归档](../2026-12-21_Step28A_第3轮嵌套求药追击与B132移交审核/INDEX.md)。

## 第 5 轮整改与第 6 轮送审（2026-12-21｜Review Tier `L2`）

### 一、逐项整改说明与证据（仅整改 1 项 OPEN：`S28A-R5-01`）

- **`S28A-R5-01`（P2：两处行尾注释遗漏中文）**：
  - [HeroKillJudgment.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp)（787 行）第 536、681 行：将 `OutcomeStatus = 3; // Cancelled` 改为 `OutcomeStatus = 3; // 翻牌前已取消（Cancelled）`。未改玩法逻辑，第 5 轮已核销的 `S28A-R1-01`、`S28A-R1-03`、`S28A-R4-01` 及既有 7 项保持不动。
  - 按含行尾口径复扫工作树全部 **31** 个修改/新增 `.h/.cpp`：提取独立注释行、块注释与行尾注释，`NON_CJK_COMMENTS = 0`。原两处纯英文行尾已清零。

### 二、五项硬门禁自测（第 6 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 全量扫描 `Source/` 下全部 **31** 个修改/新增 `.h/.cpp` 源码文件（含行尾），`NON_CJK_COMMENTS = 0`。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/`（排除 `__pycache__` 与外部未跟踪 `Tools/bundle.py`）：代码文件（`.h/.cpp/.cs/.py/.bat`）**184** 个 + HTML **1** 个（合计 **185** 个），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；本轮唯一改动源码 `HeroKillJudgment.cpp` 787 行。 |
| UE 编译 | 移除完成度临时探针后 `Tools/Scripts/BuildEditor.bat` 退出 0（重链 3/3 动作，6.86 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。此前含注释整改的增量编译亦退出 0。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**154/154** 全部通过（0 失败、0 含警告成功、0 漏跑、0 进行中，6.88 秒）。与第 5 轮独立全量 [Run_20261221_115251_ba0793](../../../AutomationReports/Run_20261221_115251_ba0793/index.json) 154 项按 `fullTestPath` 精确对比：`removed = []`，`added = []`（含 S28A 9 项、七人贯通与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`）。`%LOCALAPPDATA%\HeroKill` 不存在。[第 6 轮送审报告](../../../AutomationReports/Run_20261221_120508_061ff1/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（仅原有 LF/CRLF 提示）；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 三、Step 28A 机制完成度核对（玩法核心）

对照 [Plan Step 28A](../../../.claude/Plan.md#L262)、[004 恢复与判定契约](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L27) 与现有 9 项 `HeroKill.S28A.*` 永久回归，隔离夹具路径上的核心机制保持成立：栈顶恢复与新序号、重叠两刀与底牌一次、反击回原掉血窗口再补刀、整笔转伤、借刀/决斗/多层无懈、B76/B289/终局优先、K16/K18、场景 13～15、四步判定取消/改判/无牌、延时救回取牌与传递停手、六阶段挂起。本轮另用临时探针复测永久回归未单列的 4 条验收路径，全部通过后已删除探针并重链：① 防御中防具改判后恢复原 `StrikeDefend` 并重签序号；② 防御中无牌可判不开改判并恢复攻防；③ 延时无懈错牌零消费、奇数层抵消后不跳过下一张延时牌；④ `DrawModify` 在常规摸 2 上加 1。探针报告 [Run_20261221_120423_459dc5](../../../AutomationReports/Run_20261221_120423_459dc5/index.json) 仅用于本轮核对，不计入 154 项正式名单。

仍属步骤边界、不在本轮扩大整改：`bEnableInteractiveJudgment` 默认关闭以保持旧同步用例；正式防具/延时出牌接线与统一响应留给 28B/29；反击与补刀仍由隔离夹具驱动。未发现需要改玩法代码的机制错误。

### 四、验证边界与停审

- 限本机 Windows Editor 无头与纯内存隔离夹具，未接入 UI、正式 106 牌/39 英雄或发布包。实现已提交 `d18f28d`。用户随后指示跳过第 6 轮独立复审，直接将 Step 28A 置为 `APPROVED`。未进入 Step 28B。

---

## 第 4 轮整改与第 5 轮送审（2026-12-21｜Review Tier `L2`）

### 一、逐项整改说明与证据（仅整改 3 项 OPEN：`S28A-R1-01`、`S28A-R1-03`、`S28A-R4-01`）

- **`S28A-R1-01`（场景 13 反击引出第二个独立 `SkillConfirm` 拒绝后卡栈 3、场景 14 反击救回后误挂外层让位队列卡栈 3）**：
  - [HeroKillSkillExecutor.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillExecutor.h)（347 行）：`FHeroKillSkillTriggerContinuation` 新增 `bool bResumeOuterFrameOnFinish = false`（并在 `Reset()` 中归零），精确区分“嵌套于已让位外层 `SkillConfirm` 上的异步子队列”与“同步父子技能链 / 同步完成的强制技”。
  - [HeroKillSkillDamageAndPhaseHooks.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp)（245 行）与 [HeroKillSkillCombatHooks.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillCombatHooks.cpp)（186 行）：`TryDispatchPostDamage` 与 `TryTriggerTiming` 在外层 `SkillTrigger` 已让位且 `LaunchTriggerQueue` 异步挂起（`Battle.OpenRequest.bOpen && Battle.SkillTrigger.bActive`）时，沿 `ParentSkillTriggerStack` 回溯至 `PrevSkillTriggerEventId` 之前，仅给**本次新启动队列组的根**打上 `bResumeOuterFrameOnFinish = true`（同步完成的强制技不打标，避免与原调用者双重推进）；`FinishSkillTriggerContinuation` 弹回外层 `SkillTrigger` 后，若 `bAsyncResume` 为假且 `bResumeOuterFrame` 为真，继续落入 `CompleteDeferredParent` / `ResumeTopFrame` 恢复下方真实嵌套业务帧（如反击 `Strike`），每帧仅推进一次（修复场景 13）。
  - [HeroKillDamagePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)（870 行）：`FinishParent` 派发 `DispatchPostDamage` 前记录 `PrevSkillTriggerEventId`，仅在 `bNewSkillTriggerStarted`（`EventId != PrevSkillTriggerEventId`）时挂载 `bResumeDamageParentOnFinish` / `bResumeDamageRootOwned` / `ResumeDamageRootEventId`，且回溯 `ParentSkillTriggerStack` 时遇到 `PrevSkillTriggerEventId` 即止（不再误写到更外层已让位的 `ParentSkillTriggerStack[0]`）；无新监听者时立即调用 `CompleteDeferredParent` 恢复反击帧并回到原掉血窗口重签序号（修复场景 14）。同步将 `CompleteDeferredParent` 第 94 行 `Apply(SkillDmg)` 挂起判断收紧为 `bNewDyingStarted || bNewSkillTriggerStarted || GetOpenRequest() != nullptr`。
  - 永久回归：扩展 `HeroKill.S28A.ReviewR3.NestedDyingTerminalAndAfterDamageCounter`（[HeroKillS28AReviewR3Test.cpp](../../../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp)，626 行）新增：① 场景 13（0、2 均持 `SK_REACT_PAUSE`，反击 1 伤触发席 0 独立 `SkillConfirm`，拒绝后双方各 3 血、恢复席 2 原 `SourceEventId` 且 `RequestSeq` 递增、拒旧序号，再补刀至 2 血、拒二次确认后无请求且栈深 0）；② 场景 14（仅席 2 持 `SK_REACT_PAUSE`，反击 4 伤由席 1 救回至 1 血、2 仍 3 血，脱离濒死并恢复席 2 原 `SourceEventId` 与新 `RequestSeq`、拒旧序号，再补刀至 2 血、拒二次确认后无请求且栈深 0）。
- **`S28A-R1-03`（场景 15：`B289` 1 血自减救回误派普通 `AfterTakeDamage` 受伤技）**：
  - [HeroKillBattle.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h)（924 行） / [HeroKillDamagePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)（870 行）：`FHeroKillDyingContinuation` 新增 `bool bIsHpLoss = false`（`Reset()` 归零），在 `TrySelfLossThenSkillDamage` 中置 `true`；`ResumeDyingRescue` 与 `ContinueAfterResponse` 救回分支均传 `!Battle.Dying.bIsHpLoss`，且 `FinishParent` 顶部二次守卫 `bEffectiveDispatchPost = bDispatchPostDamage && !Battle.Dying.bIsHpLoss`，严格区分非伤害体力流失与实际伤害。独立技能伤害本身走 `Apply(Battle, SkillDmg, OutError)`（`bIsHpLoss = false`），目标侧普通受伤技仍正常触发。
  - 永久回归：扩展 `HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132` 新增场景 15（0 电脑与敌 1 均配普通 `AfterTakeDamage` 可选摸牌技，0 从 1 血自减并由 2 救回：不向 0 派发 `SkillConfirm`，0 回到 1 血，随后对敌 1 的独立技能伤扣至 3 血并正常触发敌 1 的 `SkillConfirm`，拒绝后无请求且栈深 0）。
- **`S28A-R4-01`（P2：两处阶段注释仅英文）**：
  - [HeroKillS28ARegressionFixesTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp)（857 行，第 159 行）与 [HeroKillS28AResumeAndJudgmentTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp)（597 行，第 169 行）：补齐中文阶段说明（`// 依次推进阶段：开始 -> 判定 -> 摸牌 -> 出牌（Start -> Judgment -> Draw -> Play）。`）。全量扫描工作树全部 **31** 个修改/新增源码文件，`NON_CJK_COMMENTS = 0`。

### 二、五项硬门禁自测（第 5 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 全量扫描 `Source/` 下全部 **31** 个修改/新增 `.h/.cpp` 源码文件，`NON_CJK_COMMENTS = 0`，含原 P2 两处已清零。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/`（排除 `__pycache__` 与外部未跟踪 `Tools/bundle.py`）：代码文件（`.h/.cpp/.cs/.py/.bat`）**184** 个 + HTML **1** 个（合计 **185** 个），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；本轮改动文件：`HeroKillBattle.h` 924、`HeroKillDamagePlay.cpp` 870、`HeroKillS28ARegressionFixesTest.cpp` 857、`HeroKillS28AReviewR3Test.cpp` 626、`HeroKillS28AResumeAndJudgmentTest.cpp` 597、`HeroKillSkillExecutor.h` 347、`HeroKillSkillDamageAndPhaseHooks.cpp` 245、`HeroKillSkillCombatHooks.cpp` 186。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（31/31 动作，67.93 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 首跑退出 0，**154/154** 全部通过（0 失败、0 含警告成功、0 漏跑、0 进行中，6.65 秒；未复现 `WinError 10053`）。与第 4 轮基准 [Run_20261221_113857_d9b877](../../../AutomationReports/Run_20261221_113857_d9b877/index.json) 154 项按 `fullTestPath` 精确对比：`removed = []`，`added = []`（含 S26/27/28/28A 各 10/3/2/9 项及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`）。`%LOCALAPPDATA%\HeroKill` 不存在。[第 5 轮送审报告](../../../AutomationReports/Run_20261221_114635_ea3c0c/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（仅原有 LF/CRLF 提示）；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 三、验证边界与停审

- 限本机 Windows Editor 无头与纯内存隔离夹具，未接入 UI、正式 106 牌/39 英雄或发布包。未提交 Step 28A、未自行批准、未进入 Step 28B。待第 5 轮 `L2` 独立复审。

---

## 第 3 轮整改与第 4 轮送审（2026-12-21｜Review Tier `L2`）

### 一、逐项整改说明与证据（仅整改 3 项 OPEN：`S28A-R1-01`、`S28A-R1-03`、`S28A-R3-01`）

- **`S28A-R1-01`（嵌套求药失效席位推进 `K16`、终局续体清理 `K18`、实际掉血后反击回原窗口再补刀与求药前/中打断区分）**：
  - [HeroKillDamagePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)（856 行） / [HeroKillDamagePlay.h](../../../Source/HeroKillCore/Public/Effects/HeroKillDamagePlay.h)（135 行）：濒死压帧改为显式 `EHeroKillEventFrameKind::Dying`（不再落入 `Generic` 静音吞帧）；抽出共用 `AdvanceOrFinalizeDyingRound` 并新增 `ResumeDyingRescue`，当嵌套事件杀掉当前被询问救援者后跳过已死席位（`B81`）、向存活席位重签新 `RequestSeq` 或推进本轮结束/死亡/终局判定（修复 `K16`）。`FinishParent` 在 `MatchOutcome != None` 时清空 `Dying`、`SuspendedDyings` 与 `DeferredSkillDamage`、跳过 `DispatchPostDamage` 并经 `CompleteDeferredParent` 转入终局清理（修复 `K18`）。`ResumeActiveDamage` 改用 `bNewDyingStarted` / `bNewSkillTriggerStarted` 防止误把外层已让位状态当成新事件。
  - [HeroKillEventResumeRouter.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp)（437 行） / [HeroKillEventStack.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)（692 行）：终局分支一次性重置 `SuspendedRequests`、`DeferredSkillDamage`、`Dying`、`SuspendedDyings`、`SuspendedStrikes`、`SuspendedDamages`、`SuspendedJudgments`、`SkillTrigger`、`ParentSkillTriggerStack` 并排空全部帧类型（保留 B83 玩家手牌/装备/判定区）；`SkillConfirm` 允许合法让位给嵌套子事件并按 `EventId` 重验恢复；`case EHeroKillEventFrameKind::Dying:` 路由至 `ResumeDyingRescue`。
  - [HeroKillSkillDamageAndPhaseHooks.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp)（220 行） / [HeroKillSkillCombatHooks.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillCombatHooks.cpp)（165 行）：当外层 `SkillConfirm` 合法让位（`SkillTrigger.bActive && SkillTrigger.bWaitingConfirm && !OpenRequest.bOpen`）时允许嵌套 `TryDispatchPostDamage` 与 `TryTriggerTiming` 正常推进，并在嵌套队列非空时压栈保存外层 `SkillTrigger` 至 `ParentSkillTriggerStack`。
  - 永久回归：`HeroKill.S28A.ReviewR3.NestedDyingTerminalAndAfterDamageCounter`（[HeroKillS28AReviewR3Test.cpp](../../../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp)，507 行）覆盖：① `K16`（2→0 致 4 伤，轮到 1 求药时 2→1 致 4 伤杀 1，外层自动跳过已死 1 结算 0 死判 `EnemyWin`、栈深 0、无请求）；② `K18`（2 濒死求药中 1→0 致 4 伤杀 0 判 `EnemyWin`，栈深 0、`IsDying() == false`、无请求且保留 B83 牌区）；③ 按 `B248～251` 真实时序，目标先实扣 1 血触发 `AfterTakeDamage` `SkillConfirm`，反击命中与落空两条路径均回到同一 `SkillConfirm` 窗口再触发补刀、原伤不重扣（并处理补刀自身触发的第二次 `SkillConfirm` 后栈深归 0）；④ 区分 `TransferDamageRespond` 求药前打断与 `DyingRescue` 求药中打断。
- **`S28A-R1-03`（追击子链保留父目标项与底牌一次 `K19`、嵌套反击追击不冲突 `K21`、`B274` 实伤后反击致死停第二刀、`B289` 1 血自减独立技能伤）**：
  - [HeroKillStrikePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)（731 行）：`TryCompleteAfterDamage` 在 `Followup != nullptr && !Battle.Strike.bFollowup` 时不再提前调用 `FinishAttackCards`，改为清空 `PendingFollowupCardId`、校验终局与 `B76` 后将追击压为独立子 `Strike` 帧（`bFollowup = true`、`bIsNested = true`、`ParentContextEventId = ParentEventId`），父 `Strike` 保存在 `SuspendedStrikes` 且父底牌留在 `Settlement(ParentEventId)`，待追击子链收尾后再恢复父目标推进下一目标项且底牌仅结一次（同时修复 `K19` 与 `K21`）；各返回路径改用 `bNewDyingStarted` / `bNewSkillTriggerStarted` 守卫。
  - [HeroKillResumeTypes.h](../../../Source/HeroKillCore/Public/Events/HeroKillResumeTypes.h)（413 行） / [HeroKillBattle.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h)（921 行） / [HeroKillBattleTestAccessor.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattleTestAccessor.h)（297 行） / [HeroKillBattleTestAccessor.cpp](../../../Source/HeroKillCore/Private/Battle/HeroKillBattleTestAccessor.cpp)（654 行）：新增纯 C++ 值结构 `FHeroKillDeferredSkillDamage` 与 `Battle.DeferredSkillDamage`、`TrySelfLossThenSkillDamage`（及测试入口 `TrySelfLossThenSkillDamageForTest`）。非伤害自减至 `<= 0` 时带着延迟技能伤害进入濒死：救回或 `bContinueAfterActorDeath` 非终局阵亡时在 `CompleteDeferredParent` 消费一次打出独立技能伤，终局则作废跳过；普通多目标杀仍严格受 `B76` 限制。
  - 永久回归：`HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132` 覆盖：① `K19` 单张杀 `0→{1,1}` 首刀追击被闪后底牌仍在结算区、继续第 2 刀令 1 剩 2 血且底牌仅弃一次；② `K21` 外层 `0→2`、反击 `2→0` 登记追击交闪后不报“已有未完成的决策请求”、不入故障且干净收尾；③ `B274 + B76` 首刀实扣血后 `AfterTakeDamage` 反击杀 0，非终局中止第 2 刀；④ `B289` 四分支（救活结算目标 1 伤 / 非终局阵亡仍结算目标 1 伤 / 终局中断跳过 / 未豁免 `B76` 停止）。
- **`S28A-R3-01`（`K20`：攻击收尾后漏掉 `B132` 回合归属者非终局阵亡移交）**：
  - [HeroKillEventResumeRouter.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp)（437 行）：在 `TrySubmitResponse` 末尾、`EndRootOperation()` 之前，当 `EventStack.Num() == 0 && !OpenRequest.bOpen && !bInternalFaulted && MatchOutcome == None` 时统一检查 `TurnOwner = FindPlayer(ActiveSeat)`，若已阵亡则调用一次 `HandleTurnOwnerDeathCleanup(OutError)`，避免根 `FinishAttackCards` 弹栈后直接返回漏移交。
  - 永久回归：`HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132` 复用 `28605` 阵营（0 电脑回合归属者、2 真人友方、1 敌方），`0→{1,1}` 首刀实伤后反击致 0 非终局死亡，验证停第 2 刀、栈深 0、无请求、无普通末奖、`ActiveSeat == 1`、`Phase == Start`、`RoundCount` 递增；并另验终局死亡不移交。

### 二、五项硬门禁自测（第 4 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮 12 个新增与改动文件逐行检查，`NON_CJK_COMMENTS = 0`，全部流程注释均为中文并标明职责与生命周期边界。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **186** 个手写文件（不含 `__pycache__` 与外部未跟踪 `Tools/bundle.py`），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；本轮改动文件：`HeroKillBattle.h` 921、`HeroKillDamagePlay.cpp` 856、`HeroKillStrikePlay.cpp` 731、`HeroKillEventStack.cpp` 692、`HeroKillBattleTestAccessor.cpp` 654、`HeroKillS28AReviewR3Test.cpp` 507、`HeroKillEventResumeRouter.cpp` 437、`HeroKillResumeTypes.h` 413、`HeroKillBattleTestAccessor.h` 297、`HeroKillSkillDamageAndPhaseHooks.cpp` 220、`HeroKillSkillCombatHooks.cpp` 165、`HeroKillDamagePlay.h` 135。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（增量 4/4 动作，7.71 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | 首跑 [Run_20261221_112732_df2864](../../../AutomationReports/Run_20261221_112732_df2864/index.json) 为 153/154（两项新增 `ReviewR3` 全过，仅 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 触发此前已知偶发 `WinError 10053`）；未改代码完整复跑一次 `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**154/154** 全部通过（0 失败、0 含警告成功、0 漏跑、0 进行中，7.48 秒）。与第 3 轮基准 [Run_20261221_111005_82ca1e](../../../AutomationReports/Run_20261221_111005_82ca1e/index.json) 152 项精确对比：`removed = []`，`added = [HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132, HeroKill.S28A.ReviewR3.NestedDyingTerminalAndAfterDamageCounter]`（含 S26/27/28/28A 各 10/3/2/9 项及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`）。`%LOCALAPPDATA%\HeroKill` 不存在。[第 4 轮送审报告](../../../AutomationReports/Run_20261221_112814_35efa6/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（仅原有 LF/CRLF 提示）；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 三、验证边界与停审

- 限本机 Windows Editor 无头与纯内存隔离夹具，未接入 UI、正式 106 牌/39 英雄或发布包。未提交 Step 28A、未自行批准、未进入 Step 28B。待第 4 轮 `L2` 独立复审。

---

> Step 28A 第 3 轮送审记录（`L2`，152/152）已于写入第 6 轮前完整归档至 [`archive/2026-12-21_Step28A_第3轮嵌套求药追击与B132移交审核/IMPLEMENTATION.md`](../2026-12-21_Step28A_第3轮嵌套求药追击与B132移交审核/IMPLEMENTATION.md)。
> Step 28A 第 2 轮送审记录（`L2`，150/150）已于写入第 5 轮前完整归档至 [`archive/2026-12-21_Step28A_第2轮整改与独立复审审核/IMPLEMENTATION.md`](../2026-12-21_Step28A_第2轮整改与独立复审审核/IMPLEMENTATION.md)。
> Step 28A 第 1 轮送审记录（`L2`，148/148，原 7 项 P1）已于写入第 4 轮前完整归档至 [`archive/2026-12-21_Step28A_第1轮事件恢复判定与六阶段挂起审核/IMPLEMENTATION.md`](../2026-12-21_Step28A_第1轮事件恢复判定与六阶段挂起审核/IMPLEMENTATION.md)。
