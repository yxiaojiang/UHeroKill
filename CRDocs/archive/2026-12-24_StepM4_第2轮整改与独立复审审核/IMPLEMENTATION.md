# 实施与自测记录（IMPLEMENTATION） — Step M4 第 2 轮完整归档

## 第 2 轮｜Step M4 整改交接（`HK-CORE-007`｜逐项整改 `M4-R1-01`～`09`｜`Review Tier: L2`）

- **日期／分支**：2026-12-23／`codex/architecture-eval`
- **隔离边界守恒**：零修改 `HeroKillBattle.h` 与全部 174 项既有旧批准测试；不修改 `REVIEW.md`；当前活动区仅 2 轮，无需归档；不进入 M5。

### 一、`M4-R1-01` ～ `M4-R1-09` 逐项整改清单与代码证据

| 问题 ID | 整改内容与核心源码落点 | 对应回归验证用例 |
| :--- | :--- | :--- |
| `M4-R1-01` | 新增 `HKBattleFlowTurns.cpp`（423 行），在 `FHKBattleFlowKernel` 内贯通六阶段状态机（`Start → Judgment 自动解延时 → Draw 唯一写点摸牌 → Play → Discard → End 清理并轮转`），支持非零先手、跨回合杀额度自动归零、跳过阶段/整回合与 B132 回合归属者非终局死亡收尾，全程共享同一对局状态、预算、事件号与请求序列。 | `HeroKill.M4.ReviewR1.UnifiedSixPhaseTurnAndDelayedAndQuotaReset` |
| `M4-R1-02` | `HKStrikeFlow.cpp` 补齐主动杀阶段/回合席门禁、严格 `MaxStrikeTargets` 上限（不再用请求目标数充上限）、`AuthorizedZeroBackingSources` 授权零底牌白名单（拒绝假 `SourceKey`）、实体底牌牌名校验与持有者有效花色派生；`HKTrickFlow.cpp` 改为提交前全量只读预检（阶段/回合席/底牌存在/去重/归属/借刀武器），任一失败零帧零池槽零预算拒绝。 | `HeroKill.M4.ReviewR1.ThreeIndependentProbesAndPrecheckGates`（含 `NonOwnerStrike`、`TrickPrecheck`、跨座位底牌、假 `SourceKey`、非法多目标） |
| `M4-R1-03` | `HKBattleFlowKernel.cpp` 改为载荷校验并受理成功后再追加诊断输入；`HKBattleFlowWindows.cpp` 暗手牌严禁裸实体 ID 绕过当前不透明令牌，选序要求令牌序列且禁双重声明；`HKStrikeFlow.cpp` 闪避后动作与 `HKTrickFlow.cpp` 决斗/群攻/借刀均改为先验牌种/真实射程/授权来源再清 `OpenRequest`，非法提交原请求与序号完整保留且可合法重试。 | `HeroKill.M4.ReviewR1.ThreeIndependentProbesAndPrecheckGates`（含 `InvalidChoiceRetry`）、`HeroKill.M4.ReviewR1.StrictTokensPreReserveBudgetGroupB76AndMenShenChenYu` |
| `M4-R1-04` | `HKBattleFlowKernel.cpp` 引入三段式写前预算预留（`TryReserveBudgetSlots`/`ReleaseReservedBudgetSlots`/`ConsumeReservedBudgetSlots`）；`CommitCardMove`/`CommitDrawCards`/`StepDamageFrame`/`TryLoseHp` 均在修改牌区或扣血前先预留必需窗口/濒死预算，超限零移牌零扣血拒绝；`Advance()` 弹栈交付子结果强制校验 `ExpectedChildEventId` 与单消费，子帧返回 `Faulted` 时兜底 `SealFault` 零残留帧。 | `HeroKill.M4.ReviewR1.StrictTokensPreReserveBudgetGroupB76AndMenShenChenYu`（致死伤害预算 1 扣血前拦截）、`HeroKill.M4.Deferred.M2D02_WhitelistBoundaryAndEmbeddedZero` |
| `M4-R1-05` | `HKStrikeFlow.cpp` 拆分 `bMenShenChecked` 与 `bChenYuChecked`，支持 `MenShenProtectedSeat` 绑定强制接管并继续核验沉鱼链与循环拒绝；B289 严格限单目标攻击；`HKVitalityFlow.cpp` B87 转伤校验 `AllowedTransferTargets` 并移除硬编码 3 次上限（受 256 预算保护）；`HKTrickFlow.cpp` 逐目标循环顶部检查发起者存活，落地群攻/锦囊 B76 中断与 N2 底牌清理。 | `HeroKill.S28C09.03.ChainedDamageTransferAndReturnSingleBonus`（连续 3 次转伤含转回）、`HeroKill.M4.ReviewR1.StrictTokensPreReserveBudgetGroupB76AndMenShenChenYu`（群攻 B76 与门神绑定+沉鱼链） |
| `M4-R1-06` | `HKBattleFlowTypes.h` 定义强类型 `EHKJudgmentOutcome`（`Unmatched=0, Matched=1, CancelledBeforeFlip=2, NoCardB112=3`）；`HKStrikeFlow.cpp` 仅 `Matched` 计防具虚闪成功，取消与双空绝不误计且禁本次重翻；`HKJudgmentFlow.cpp` 补齐天香翻前取消费用校验、经 `CommitCardMove` 回收洗牌，并产出 `J03/J04/J06/J07/J08` 原子事实；拆出 `HKDelayedFlow.cpp` 与 `HKNullifyFlow.cpp` 保持全部 `< 800` 行。 | `HeroKill.S28C08.08.ArmorJudgeFailThenHandDodgeNextNeedRedJudge`（含双空无牌反例）、`HeroKill.S28C10.01.BeforeCancelKeepsDelayedAndEmptyDeckB112`（含费用与 `J03`） |
| `M4-R1-07` | `HKStrikeFlow.cpp`、`HKTrickFlow.cpp` 出牌与响应移牌补齐 `FHKLogicalCardMeta` 产出真实 `C03`/`C05` 事实；`HKBattleFlowWindows.cpp` 正常 `ExitClean` 支持收尾派发；`HKVitalityFlow.cpp` 在扣血瞬间立即锁定不可变 `LockedPostDamageProjections` 并按 B79 濒死后派发，统一 `H11/H13` 派发并严格对齐目录编号 `H15`（实际回血）、`L09`（死亡确认）、`L12`（复活）。 | `HeroKill.M4.ReviewR1.UnifiedSixPhaseTurnAndDelayedAndQuotaReset`（`C03/J04/J07`）、`HeroKill.S28C09.01`/`02`/`06`/`11` |
| `M4-R1-08` | 补齐 `08.08` 双空防具反例、`09.02` 杀与决斗反击子案、`09.03` 3 次 B87 转移、`10.01` 天香费用与 `J03`、以及 3 项独立反例与 B76 群攻/门神+沉鱼链；M4 53 项台账业务域（S12～S15 攻防生命判定延时装备、S19A 生命判定预算诊断、S19B 示范牌分发、S20/S21 攻防连锁与取消排序、S22 示范牌、S28/28A/28B 七人跨环/B81/B83/B132/判定/多层无懈/借刀/决斗/五谷）已由 43 项新内核测试覆盖核心业务路径；原 174 项旧测试零改动全部通过；明确标注涉完整多来源/主辅印四象限与暗牌观察者混合断言仍按台账由 M5 深化。 | `HeroKill.S28C08.*`（12 项）、`HeroKill.S28C09.*`（12 项）、`HeroKill.S28C10.*`（12 项）、`HeroKill.M4.*`（7 项） |
| `M4-R1-09` | 升级 `M2-D02`：R4 逗号/引号与 R5 嵌入 `U+0000`/字面量 `\u0000` 均经同局号/种子真实杀与锦囊入口执行正负应答、目标血量扣血前拦截及 `RootCommand/OperationInputs/InputSequence` 三路无碰撞断言；升级 `M2-D03`：真实 4 层混栈（借刀→内杀→伤害→濒死）+ 跨帧拒绝 + 真实伤害致死触发真人终局并验证帧栈与活跃池槽全部清零。 | `HeroKill.M4.Deferred.M2D02_WhitelistBoundaryAndEmbeddedZero`、`HeroKill.M4.Deferred.M2D03_RealBusinessFramesAndTerminalZero` |

### 二、第 2 轮文件行数与五项硬门禁证据

- **M4 新增 `Kernel/` 全部 12 个文件均严格 `< 800` 行**：
  - `HKBattleFlowKernel.h` (458) / `HKBattleFlowTypes.h` (408) / `HKBattleFlowKernel.cpp` (725) / `HKBattleFlowTurns.cpp` (423) / `HKBattleFlowWindows.cpp` (690) / `HKStrikeFlow.cpp` (782) / `HKVitalityFlow.cpp` (733) / `HKJudgmentFlow.cpp` (429) / `HKDelayedFlow.cpp` (399) / `HKTrickFlow.cpp` (681) / `HKNullifyFlow.cpp` (137) / `HKSpecialInteractionFlow.cpp` (249)。
- **静态红线检查（`Tools/Scripts/StaticGuard.bat`）**：退出码 `0`
  ```text
  [静态红线] 扫描 278 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。
  [静态红线] ERROR 0 / WARN 0 / INFO 38
  [静态红线通过] 无阻断项。
  ```
- **UE 5.4.3 编译（`Tools/Scripts/BuildEditor.bat`）**：引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 `14.38.33145` / Win10 SDK `10.0.19041.0`，退出码 `0`，**0 错误、0 警告**。
- **全量无头自动化回归（`Tools/Scripts/RunHeadlessTests.bat`）**：
  - 报告：`AutomationReports/Run_20261223_202506_714b68/index.json`
  - 结果：**`Tests=338 / Succeeded=338 / Failed=0 / NotRun=0`**（M3 基线 295 项缺 0，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`；新增 43 项 M4 用例全部发现并通过）。
- **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 零报错；仅新增 17 个手写源码/测试文件与更新 `CRDocs`，无构建脏产物混入。

### 三、未验证与跨阶段承接边界

- 本轮全部为纯内存无头规则验证，不宣称 UI/实机或 Shipping 打包验收；`M2-D02`/`M2-D03` 保持 `DEFERRED` 待独立复审核准核销；`M2-D04`（多来源/主辅印四象限/概率/跨层存档）与 `M2-D05`（Shipping 剔除）分别按原计划延至 M5/M6 与 Step 39。

> 更早的第 1 轮完整实施记录已按三轮规则归档至 [`archive/2026-12-24_StepM4_第1轮攻防伤害判定锦囊初审/IMPLEMENTATION.md`](../2026-12-24_StepM4_第1轮攻防伤害判定锦囊初审/IMPLEMENTATION.md)。
