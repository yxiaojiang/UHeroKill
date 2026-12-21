# Step 28A 第 1 轮整改与第 2 轮送审（归档）

## 第 1 轮整改与第 2 轮送审（2026-12-21｜Review Tier `L2`）

### 一、逐项整改说明与证据（闭合 `S28A-R1-01`～`07`）

- **`S28A-R1-01`（父窗口丢失与栈顶恢复不完整）**：
  - [HeroKillBattle.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [HeroKillEventStack.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)（680 行）：新增 `SuspendedRequests`、`YieldOpenRequestForChild`（仅允许受支持的父请求让位，否则关闭前直接拒绝）与 `RestoreLastYieldedRequestOnFailure`；`TryPopChildEventWithOutcome` 严格核对 `Child.ParentEventId == Parent.EventId` 与 `Parent.WaitingChildEventId`。
  - [HeroKillEventResumeRouter.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp)：`ResumeTopFrame` 优先按 `EventId` 恢复让位的父请求并**重签全新 `RequestSeq`**（死人跳过）；`TurnPhase` 仅在 `bWindowResolved == true` 时恢复；未匹配真实业务帧直接返回 `false` 拒绝静默吞帧（仅 `Generic` 兼容旧骨架夹具）；终局时执行已有结算帧底牌清理与弹栈，不发起新询问（确保 S14 终局跳过记录完整）。
  - [HeroKillVirtualCardConvert.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp)（652 行）：补标转化杀（`FrameKind = Strike`）与转化锦囊（`FrameKind = Trick`）；[HeroKillSkillDamageAndPhaseHooks.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp) 移除 `Strike.bActive || Trick.bWaitingDamage` 兜底猜测。
  - 永久回归：`HeroKill.S28A.ReviewR1.ParentResumeTransferMarksAndDuel` 验证决斗等待出杀时压入嵌套攻击，返回后原决斗请求重签新序号恢复、旧决斗序号与子请求序号重放均被拒绝。
- **`S28A-R1-02`（整笔转伤救回后残栈）**：
  - [HeroKillDamagePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)（657 行）：`ResumeActiveDamage` 在 `Apply` 返回前保留 `ActiveDamage`（置 `bWaitingApplyCompletion = true` 与 `ResumeCursor = 1`），待濒死/死亡/后置技能结束后经栈顶路由回到本入口精确弹出一次；栈空且回合归属者阵亡时自动走 B132 收尾。
  - 永久回归：`ParentResumeTransferMarksAndDuel` 验证 0 对 2 的 4 点伤害整笔转给 1、0 让过、1 给桃救回 1 血后栈深归 0、无残留请求且可正常结束出牌。
- **`S28A-R1-03`（攻击目标链和重算缺失）**：
  - [HeroKillResumeTypes.h](../../../Source/HeroKillCore/Public/Events/HeroKillResumeTypes.h) / [HeroKillStrikePlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)（510 行）：新增 `FHeroKillStrikeTargetItem`、`TargetItems`（支持同席两项绝不去重）与 `VisitedTargetSeats`；`TryTransferTarget` 拒绝回传/重复经过已历目标链（如 `2→1→2`），保持原目标、标记与序号零变更。`RecalculateTargetMarks` 基于通用规则状态标记（`ST_STRONG_HIT_SOURCE`/`ST_LOCK_RESULT_TARGET`/`ST_PRECISE_SOURCE`/`ST_PRECISE_IMMUNE_TARGET`/`ST_FORCE_HIT_SOURCE`/`ST_IGNORE_ARMOR`）独立重算锁结果、精准、强命与防具可判（零正式英雄 ID 硬编码）。
  - 永久回归：`ParentResumeTransferMarksAndDuel` 覆盖相反方向重算（2 命中锁结果跳过防具 → 转至 1 不继承锁结果、精准免疫生效、重新启用防具）及拒绝回传 `1→2` 零变更。
- **`S28A-R1-04`（决斗双响应只在首轮有效）**：
  - [HeroKillTrickModes.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp)：新增 `DuelRequiredStrikes[2]` 独立保存双方每轮需求，回合轮换时重置为 `DuelRequiredStrikes[TurnIdx]`（不再硬编码 `1`）。
  - 永久回归：`ParentResumeTransferMarksAndDuel` 覆盖发起方需 `1`、目标需 `2` 的两轮出杀（`2、2、0、2、2、0`），确认第二轮目标仍须补第 2 杀。
- **`S28A-R1-05`（无懈反制链提前结束）**：
  - [HeroKillTrickPlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp)（435 行）：多层无懈每次出牌后从出牌者下家起重建完整存活反制环（`Step = 1..SeatCount`），整环全部放弃后才按奇偶结算并归零跨目标层数。
  - [HeroKillDelayedPlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)（865 行）与 [HeroKillDecisionPrecheck.cpp](../../../Source/HeroKillCore/Private/Events/HeroKillDecisionPrecheck.cpp)（436 行）：延时牌无懈同样每次出牌重开合法反制环（前席获反制机会），并强制校验 `DelayedActive.NullifyCardIds` 白名单（拒绝错牌零消费）。
  - 永久回归：`HeroKill.S28A.ReviewR1.NullifyRingJudgeLockAndDelayed` 验证三席第三席 `1` 出第 2 层反无懈并走完 `2→0→1` 放弃环后生效摸牌；同步更新原 `S28A.Combat` 用例走完整 3 席放弃环。
- **`S28A-R1-06`（取消封锁未生效与改判候选跨帧污染）**：
  - [HeroKillJudgment.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp)（617 行）：`TryBeginInteractive` 启动前强制检查 `Battle.IsJudgmentSourceDisabledThisTurn(JudgeSeat, SourceId)`（命中则拒收零变更）；`ModifyEligibleSeats` 随判定帧独立保存（不再读全局 `PhaseHookConfig`）；`ModifiedSources` 按独立来源键（`ChosenBranch` 非空用之，否则 `Seat:<席位>`）限制每独立来源至多改判一次。
  - [HeroKillBattleTestAccessor.cpp](../../../Source/HeroKillCore/Private/Battle/HeroKillBattleTestAccessor.cpp)：移除对全局 `PhaseHookConfig.JudgmentModifyEligibleSeats` 的预写。
  - 永久回归：`NullifyRingJudgeLockAndDelayed` 覆盖同回合禁重判 `SK_LOCK`、嵌套判定外层 `{1}` 与内层 `{2}` 不串席、独立来源键 `SRC_A` 改判。
- **`S28A-R1-07`（雷回错席截断其他延时牌与正式入口空 `CardName`）**：
  - [HeroKillDelayedPlay.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)：传递型延时牌无合法接收者时留回**当前持有者 `HolderSeat`**（非 `OriginSeat`），仅将 `CardName` 加入 `StoppedTransferCardNames` 跳过本阶段后续同名传递牌，继续结算队列中其他非同名延时牌。
  - [HeroKillCardPlayDispatcher.cpp](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp)：正式派发入口放置延时牌时写入 `Binding.CardName = Def->CardId` 统一禁重（`TryPlace` 保留对历史 S19A 低层空名预算夹具的兼容）。
  - 永久回归：`NullifyRingJudgeLockAndDelayed` 覆盖正式入口重复放乐思拒收、座位 `1` 先 `OTHER` 后雷（`OriginSeat=0`）判定失败后雷 `1` 留回 `1`（座位 `0` 仍仅 1 雷）且 `OTHER` 正常结算摸 1 张。

### 二、五项硬门禁自测（第 2 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮新增与修改文件注释均为中文，职责、依赖与边界说明清晰。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **184** 个手写文件（不含 `__pycache__` 与外部未跟踪 `Tools/bundle.py`），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；`HeroKillDelayedPlay.cpp` 865 行，未达 1000 预警线。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（4/4 动作，4.87 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**150/150** 全部通过（0 失败、0 警告、0 漏跑、0 进行中，6.54 秒），含全部 10 项 S26、3 项 S27、2 项 S28、5 项 S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 不存在。[第 2 轮送审报告](../../../AutomationReports/Run_20261221_104144_e5dc85/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（仅原有 LF/CRLF 提示）；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 三、验证边界与停审

- 限本机 Windows Editor 无头与纯内存隔离夹具，未接入 UI、正式 106 牌/39 英雄，未提交 Step 28A、未进入 Step 28B。待第 2 轮 `L2` 独立复审。
