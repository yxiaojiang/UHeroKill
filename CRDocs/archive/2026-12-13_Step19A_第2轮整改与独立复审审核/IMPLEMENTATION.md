# 执行者实施与自测记录（IMPLEMENTATION）· Step 19A 第 2 轮归档

## 第 2 轮实施记录 · Step 19A 整改（2026-12-13）

- **对应任务**：`Plan.md` Step 19A（对应已采纳定稿 [`PlanDocs/HK-CORE-002/PROPOSAL.md`](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L40-L86) §2，整改第 1 轮独立审核 [`Step 19A 第 1 轮归档`](../2026-12-13_Step19A_第1轮行动响应预算与异常封口审核/REVIEW.md) 的 `S19A-R1-01`、`S19A-R1-02`、`S19A-R1-03`）
- **Review Tier**：`L2`（中等级）

### 逐项整改清单

1. **S19A-R1-01｜收口内部写入口并补齐普通用药正式闭环**：
   - [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h)：将 `FindPlayerMutable` 从 `public` 收归 `private`，杜绝外部绕过闸门直接改写 `FHeroKillPlayerState`。
   - [`HeroKillDamagePlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillDamagePlay.h)：`Apply`、`TryArmStrikeModifiers`、`TrySettleDeathOutcome` 收归 `private`（仅限 `FHeroKillBattle / FHeroKillStrikePlay / FHeroKillTrickPlay / FHeroKillBattleTestAccessor` 友元调用）；公开面仅保留只读纯计算 `ComputeFinalDamage`。
   - [`HeroKillVitality.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillVitality.h) / [`HeroKillVitality.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp)：新增正式对外命令 `FHeroKillVitality::TryUseRecoverCard(Battle, Seat, EntityCardId, Amount, OutError)`，严格过统一顶层行动闸门 `EnsureCanAct(Seat, Play)`、满血/死人/手牌/卡牌定义（`EFF_HEAL_HP`）预检与事件预算分配，一次调用完成「手牌→结算区→截断回血→弃牌堆→根帧出栈与 `EndRootOperation`」完整闭环；原底层 `TryRecover` 收归 `private`（仅限 `FHeroKillBattleTestAccessor`）。
   - [`HeroKillJudgment.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillJudgment.h)、[`HeroKillDelayedPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillDelayedPlay.h)、[`HeroKillTrickPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillTrickPlay.h)、[`HeroKillZoneEffects.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillZoneEffects.h)：将 `TryFlip`、`BeginJudgmentPhase`、`TryResolveJudgmentPhase`、`TryFinishSettlement`、`TryDrawForSeat`、`TryDiscardOne`、`TryTransfer` 全部收归 `private`，仅允许合法内部活动续体与专用测试夹具访问。
   - [`HeroKillBattleTestAccessor.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattleTestAccessor.h) / [`HeroKillBattleTestAccessor.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattleTestAccessor.cpp)：补齐受控测试转发方法；适配 `S09 / S10 / S13 / S14 / S15 / S19A` 既有低层测试改经夹具并完整保留原断言，同时将 `S15` 的桃（药）演示用例升级为直接调用正式 `FHeroKillVitality::TryUseRecoverCard`。
2. **S19A-R1-02｜外层判定推进持有完整根操作周期并记录预算超限诊断快照**：
   - [`HeroKillEventTypes.h`](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h)：新增只读诊断结构 `FHeroKillBudgetDiagnostic`（记录 `BattleId`、`BattleSeed`、三路随机流偏移、`ActiveSeat`、`Phase`、`OperationEventCount`、`NeededEvents`、`EventStackBudget`、`RootCommand`、完整事件号链 `OperationEventChain`、当前根操作输入 `OperationInputs` 与本局输入序列 `InputSequence`）。
   - [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [`HeroKillBattle.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp) / [`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：保存开局 `BattleSeed`，新增 `BeginRootOperation` 与 `RecordCommittedInput`，并在所有正式命令（`TryAdvancePhase`、`TryEndPlay`、`TryDiscardForTurn`、`TrySubmitResponse`、`StrikePlay::TryBegin`、`TrickPlay::TryBegin`、`EquipmentPlay::TryReplace`、`DelayedPlay::TryPlace`、`Vitality::TryUseRecoverCard`）接入；`TryAllocateEventId` 逐个登记事件号链；`CheckEventBudget` 在移牌/扣血/抽随机数前拦截并固化完整 `BudgetDiagnostic`。
   - [`HeroKillDelayedPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)：`BeginJudgmentPhase` 在调用 `TryResolveJudgmentPhase` 前先 `BeginRootOperation`，由外层阶段推进持有整个多张延时牌结算的根操作周期，彻底消除 `TryFlip` 误将自身视为根操作提前归零预算的问题；同一事件内移牌共用 `EventId`，仅在阶段结束且未故障/未超限时调用 `EndRootOperation()`。
3. **S19A-R1-03｜延时牌前置谓词校验与阶段部分提交异常封口**：
   - [`HeroKillJudgment.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillJudgment.h) / [`HeroKillJudgment.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp)：提取公开只读 `FHeroKillJudgment::ValidatePredicate`（校验至少启用花色/颜色/点数之一，且禁用 `Suit == None`、`Color == None` 及非法点数区间 `1..13`），供 `TryPlace` 与 `TryFlip` 共用。
   - [`HeroKillDelayedPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)：`TryPlace` 在分配事件号和移动实体牌前先校验 `DrawOnSuccess >= 0` 与 `ValidatePredicate`，预检拒绝时保证手牌、判定区、移牌序号、操作预算与三路随机流 100% 零变更；`TryResolveJudgmentPhase` 增加 `bPhaseMutated` 追踪，若同阶段先前已有提交操作而后续遇到非预算超限的不可恢复内部错误（如后继牌缺绑定或非法状态），按 §2.5 统一调用 `MarkInternalFault` 封口。

### 新增正反回归用例

- 新增 [`HeroKillS19ARegressionTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp)（3 项 `HeroKill.S19A.R2.*` 用例，全量累计 `61` 项）：
  1. `HeroKill.S19A.R2.PendingZeroMutationAndFormalRecover`：验证防御请求挂起期间所有正式顶层命令拒绝且体力/牌区/请求/事件栈/预算/随机流零变更；错座位、非回复牌、非法回复量与满血均拒绝且零变更；合法正式用药一次消费底牌并完成回血与根事件收尾，不可二次消费，且可立即继续下一合法命令。
  2. `HeroKill.S19A.R2.JudgmentBudgetLifecycleAndDiagnostics`：通过正式 `TryPlace` 放置两张延时牌并经正式 `TryAdvancePhase` 推进判定，分别验收预算恰好 `N=4`（全部完成且预算归零）、`Budget=2`（第 2 张翻牌前阻断，摸牌堆仍剩 6 张、洗牌流消耗 0、诊断快照含种子/根命令/事件链/输入序列）、`Budget=3`（第 2 张弃置前阻断，第 2 张仍留判定区）以及空堆回收预算拦截（拦截在回收重洗前，洗牌流消耗 0）。
  3. `HeroKill.S19A.R2.DelayedPredicatePrecheckAndPhaseFaultSeal`：验证默认空谓词、花色 `None`、颜色 `None`、倒置点数区间与负摸牌数均在移牌与分配事件前被 `TryPlace` 拒绝且零变更，下一座位可正常推进全阶段；另验判定阶段内前序已提交后遇无绑定坏牌按 §2.5 内部故障封口。

### 第 2 轮实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`cmd /c Tools\Scripts\BuildEditor.bat`（解析引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / Windows SDK 10.0.19041.0）。
   - 全量相关变更编译及终版增量构建均以退出码 `0` 完成，日志零错误、零警告。
2. **连续两次独立无头全量回归与配置不变性**：
   - 命令：`cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R2_Run1` 与 `cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R2_Run2`。
   - 两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=61, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`（原 S01～S19 52 项 + S19A 第 1 轮 6 项 + 本轮新增 `HeroKill.S19A.R2.*` 3 项，用例集与顺序逐项一致）。[第 2 轮第一次报告](../../../AutomationReports/S19A_R2_Run1/index.json) · [第 2 轮第二次报告](../../../AutomationReports/S19A_R2_Run2/index.json)
   - 三份 `Config/*.ini` 运行前后 SHA-256 均保持不变：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **五项硬门禁与 Git 洁净检查**：
   - 物理行数：改动及新增手写文件均远低于 1000 行预警线与 1500 行硬上限（`HeroKillS19AHardeningTest.cpp` 806 行、`HeroKillEventStack.cpp` 542 行、`HeroKillS19ARegressionTest.cpp` 490 行、`HeroKillS15JudgmentEquipTest.cpp` 444 行、`HeroKillBattle.h` 418 行、`HeroKillBattleTestAccessor.cpp` 408 行）。
   - 全中文注释：本轮新增与修改的类型、公开/私有方法与关键非显性分支均编写完整中文注释。
   - Git 差异门禁：回写 CRDocs 后运行 `Tools\Scripts\GitDiffCheck.bat`、`git diff --check` 与 `git diff --cached --check` 均返回 `0`，无构建脏产物纳入跟踪，本步未自行写入 `APPROVED`。

### 未验证边界

- 统一数据驱动派发（`FHeroKillCardPlayDispatcher::TryPlayCard`）、暗手牌脱敏选牌（`SelectTargetCard`）、加载器按职责拆分、技能双点实时重验及 30 局固定种子无头随机回归属于 **Step 19B**（待 19A 独立审核通过后再推进）。
- 主动取消扣费、锁定技、可选概率技确认与真实扣费计次属于 **Step 20**；发布包实机验收属于 **Step 35**。
