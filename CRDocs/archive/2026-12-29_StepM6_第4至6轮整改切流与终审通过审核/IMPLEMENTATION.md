# Step M6 实施说明与验收交付报告（IMPLEMENTATION）

## 第 6 轮实施与回归（第 1～7 批已 L2 放行｜第 8 批同版切流门禁与双树拆旧复验已完成并置 `READY_FOR_REVIEW`）

### M6 第 6 轮开工确认

- **开工确认时间**：`2026-12-29T09:47:48+08:00`（本机时间）
- **用户指令与授权范围**：正式批准启动 M6 第 6 轮整改，本次**仅允许执行** `.claude/Plan.md` Step M6 的『步骤 0（归档第 3 轮并登记开工确认）』与『第 1 批（先完成 1A 前置拆分验收，再做 1B/1C/1D）』；完成第 1 批全部自检并更新本文件后**立即停下汇报**，绝不跨批进入第 2 批。
- **方案依据**：[HK-CORE-011 第 2 轮定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)（已采纳决定见 [DECISIONS.md](../PlanDocs/DECISIONS.md#hk-core-011)）· [第 5 轮独审](REVIEW.md)（仍为 `REJECTED`，`M6-R1-01/02/03/04/06` OPEN，`05` 与 `M2-D04` 维持核销）· [停工复盘与分批清单](M6_R5_FOLLOWUP.md) · [174 原名定位表](M6_R5_L2.md)。
- **基线与工作树保全**：分支 `codex/architecture-eval`，批准基线 `21ded6f`。开工前现状快照（`git status --short --untracked-files=all`，不回滚、不清理、不提交）：合计 205 项（**删除 64**、**修改 106**、**未跟踪 35**）；其中 `Source/` 下为删除 64、修改 92、未跟踪 16（含既有 Kernel/Tests 成果）。`Tools/Scripts/StaticGuard.bat` 当前 `Kernel/` 最长：`HKBattleFlowKernel.cpp`（797 行）、`HKBattleFlowKernel.h`（792 行）、`HKStrikeResolve.cpp`（790 行）。
- **归档状态**：第 3 轮 `REVIEW.md` 与 `IMPLEMENTATION.md` 已完整归档至 [`archive/2026-12-26_StepM6_第3轮整改与独立复审/`](archive/2026-12-26_StepM6_第3轮整改与独立复审/INDEX.md)，活动区当前保留第 4、5 轮及进行中的第 6 轮。
- **红线承诺**：不擅改 56 延时补摸 / 59 五参数规则、不回滚工作树、不 `git commit`、不自行写入 `APPROVED`、不触碰第 2 批及之后或 `29A`。

### 第 1 批完成记录（1A / 1B / 1C / 1D，已停下待确认进入第 2 批）

#### 1. 1A 前置职责迁出与验收

- **迁出内容**：
  - 将 [HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 中 `#if WITH_DEV_AUTOMATION_TESTS` 的内联测试辅助实现（`TestOnly_GetNextIds`、`TestOnly_GetFrameStackKinds`、`TestOnly_GetFrameStackSnapshot`、`TestOnly_HasPendingChildResult`、`TestOnly_HasPendingContinuations`）迁入 [HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp)，头文件仅保留声明。
  - 将 [HKBattleFlowKernel.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) 中的诊断与只读查询职责（`CountFactsByMoment`、`QueryEffectiveSuit`、`ResetDiagnosticAndCommand`、`AppendDiagnosticInput`）迁入 [HKBattleFlowDiagnostics.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp)，保留提交、推进与 `SealFault` 写点。
- **1A 先行验收结果**（动 1B 前完成）：`BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development，0 错 0 警）；`StaticGuard.bat` 退出码 `0`（282 文件，`ERROR 0 / WARN 0 / INFO 13`）；`Kernel/` 最长 `HKStrikeResolve.cpp` 790 行，`HKBattleFlowKernel.h` 降至 **770 行**（原 792），`HKBattleFlowKernel.cpp` 降至 **758 行**（原 797）；定向回归 [Run_20261229_095237_ab21b4](../AutomationReports/Run_20261229_095237_ab21b4/index.json) **33/33** 全绿（0 失败 / 0 警告 / 0 漏跑）。

#### 2. 1B 四项明确缺口治本修复与 `CommitDrawCards` 10 处调用方横查

1. **三层重洗补摸断链治本修复（原例 56）**：
   - [HKBattleFlowWindows.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) `PreviewDrawNeedsWindow`：在 `#if WITH_DEV_AUTOMATION_TESTS` 下对拷贝副本 `PreviewZones` 调 `TestOnly_SetFailAfterRecycle(false)`，防止预览提前吞掉一次性故障标志导致真牌堆零写入。
   - [HKCardMoveWritePoint.h](../Source/HeroKillCore/Public/Kernel/HKCardMoveWritePoint.h) 与 [HKCardMoveWritePoint.cpp](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp)：为 `FHKCardMoveWriteResult` 增加 `bStateMutated`；在 `CommitDraw` 失败分支（`!RawDraw.bSuccess` 与 `bFactBuildFailed`）透传 `RawDraw.bStateMutated`，并在 `CommitMoveBatch` 的 `bFactBuildFailed` 分支置 `Res.bStateMutated = true`。
   - [HKBattleFlowCardIO.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) `CommitDrawCards`：失败时释放已预留预算槽，且当 `OutResult.bStateMutated && Outcome != EHKBattleOutcome::Faulted` 时统一调用 `SealFault(EHKFaultCode::InternalWriteFailure, TEXT("CommitDrawCards"), OutError)`。
   - **全部 10 处 `CommitDrawCards` 调用方横查结论**：

| 调用点 | 处理方式 |
| --- | --- |
| `HKBattleFlowCombatProb.cpp:301`（概率摸牌 `StrikeGreed`） | 已有 `if (Outcome == EHKBattleOutcome::Faulted) return false;` |
| `HKBattleFlowCombatProb.cpp:502`（`ExecuteNextAppendedSubEffectInBattle`） | **已修吞错**：失败或 `Faulted` 时写停因、置游标到末尾并立即返回 `false`；同步在 `HKBattleFlowKernel.cpp:557` 调用处补 `if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;` |
| `HKBattleFlowKernel.cpp:546`（主动技能摸牌） | 已有 `if (!CommitDrawCards(...)) return EHKStepOutcome::Faulted;` |
| `HKBattleFlowTurns.cpp:270`（正常回合摸牌） | **已修吞错**：失败且 `Outcome == EHKBattleOutcome::Faulted` 时立即 `return`，禁止继续 `break` 吞错 |
| `HKJudgmentFlow.cpp:654`（判定命中摸牌） | 已有 `if (!CommitDrawCards(...)) return EHKStepOutcome::Faulted;` |
| `HKLoadoutFlow.cpp:686`（配装效果摸牌） | 已有 L719 `if (Outcome == EHKBattleOutcome::Faulted) return false;` |
| `HKSpecialInteractionFlow.cpp:603`（舍身私密摸牌） | 已有封口保护并返回 `EHKStepOutcome::Faulted` |
| `HKTrickFlow.cpp:662`（五谷亮牌） | 已有 `if (!CommitDrawCards(...)) return false;` |
| `HKTrickResolve.cpp:305`（锦囊摸牌） | 已有 `if (!CommitDrawCards(...)) return EHKStepOutcome::Faulted;` |
| `HKWindowListenerExecution.cpp:110`（监听摸牌） | 已有 L365 `if (Outcome == EHKBattleOutcome::Faulted) return false;` |

2. **应答续体故障注入（原例 56）**：在 [HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) / [HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp) / [HKBattleFlowKernel.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) 新增受限 `#if WITH_DEV_AUTOMATION_TESTS` 开关 `TestOnly_SetFailAfterDecisionCommit`（以及透传 `TestOnly_SetFailAfterRecycle`），触发点位于 `SubmitDecision` 受理、追加 `Diagnostic.InputSequence` 并发布 `C14` 之后、`Advance()` 之前。

#### 3. 第 1 批 13 项原例逐编号验收台账（短补漏后已刷新全部精确 `RunTest` 行号）

- **最新定向报告路径**：[Run_20261229_102340_b67467](../AutomationReports/Run_20261229_102340_b67467/index.json)（**27/27 全绿**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中）
- **本次短补漏同步修复的两处生产守卫**：
  1. [HKBattleFlowCardIO.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L143) `CommitCardMove`：补齐与 `CommitDrawCards` 对称的 `if (OutResult.bStateMutated && Outcome != EHKBattleOutcome::Faulted) SealFault(InternalWriteFailure, TEXT("CommitCardMove"), OutError);`。
  2. [HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L179) `TryStart`：补齐原 `S28-R1-04` 不变量校验（`bIsHuman && Faction != Ally` 写前拒绝开局），消除原例 `145` 真实校验缺口。

| 原例 | 旧入口行（`21ded6f`） | 现注册测试与精确 `RunTest` 入口 | 正反例与核心断言核对（含本次补漏） | 判定 |
| --- | --- | --- | --- | --- |
| 30 | S11 L201 | `HeroKill.S11.Outcome.PriorityAndBudget`（[S11 L164](../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L164)） | 同死优先 `TieDeath`、双空优先满轮 `DrawExhausted`、有摸牌进展满轮 `DrawRoundLimit`、空堆+超预算优先 `Faulted(BudgetExceeded)`、真人死亡+双空 `EnemyWin`、`G07==1` 与终局拒推进 | **等价** |
| 40 | S15 L213 | `HeroKill.S15.Delayed.SettlesOnceOnJudgmentPhase`（[S15 L165](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L165)） | 黑桃 2 未命中弃置延时牌、同阶段再调 `TryBeginDelayedJudgmentPhase` 不翻牌不重弃、`J04==1`、正常摸牌、跳过出牌直达弃牌、`T07==1`、`J10==1`、守恒 | **等价** |
| 53 | S19A L517 | `HeroKill.S19A.Budget.CrossSuspendShallowLoopAndReset`（[S19A L366](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L366)） | 紧预算 1/2 跨挂起、浅栈多目标 `Limit=3`（2 目标恰足、3 目标第 4 格写前拒且前两伤保留/第三席未扣血）、新根重置计费、浅循环 `BudgetExceeded`、正常满轮 `DrawRoundLimit` | **等价** |
| 54 | S19A L263 | `HeroKill.S19A.Dying.TrickRescueRestoresParentAndDeathOnce`（[S19A L469](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L469)） | 双目标锦囊+禁用药原号拒、救回/死亡分别恢复次项无懈与父根预算、`L09` 计次、混合锦囊缺次项写前拒、救回后自摸与死亡中断 | **已批准变化（B2/B83）** |
| 56 | S19A L387 | `HeroKill.S19A.Fault.PartialCommitSealsAndPrecheckRetries`（[S19A L123](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L123)） | ① 应答错牌保号→合法放弃+`C14==1`+输入恰 1 次后续体故障封口；② 正常摸牌重洗补摸故障（洗牌流推进、封口不再重洗、`D07` 失败预留归零）与正例/双空对照；③ 概率摸牌 `StrikeGreed` 重洗补摸故障；**④ 1A 获批补齐：受限自定义延时 `DrawOnSuccess=1` 弃延时牌后、补摸前故障注入，已弃延时牌留弃堆、未补摸、`Faulted(InternalWriteFailure)` 封口禁重试/推进，附正例补摸对照** | **等价（1A 闭合）** |
| 58 | S19A L682 | `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes`（[S19A L702](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L702)） | 装备/判定/结算/移出哨兵原位不动、独立 PCG 回收牌序核对、恢复不重洗、`Slots=1/2` 重洗后补摸预算边界、双空/禁回收不重洗、手捧雷重绑；开局 `bShuffle=false/true` 双对照；死人回复拒绝 | **等价（已补齐）** |
| 59 | S19A L396 | `HeroKill.S19A.R2.DelayedPredicatePrecheckAndPhaseFaultSeal`（[S19A L46](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L46)） | 正式入口空牌名/类型矛盾/禁重/错目标零损拒与正常推进；第二段部分提交封口实录 `实际牌顶=3`，1 与 3 入弃堆、2 原位保留、`InvalidFrameState` 封口、禁推进；**2A 获批补齐：受限测试入口逐项拦截空谓词、`Suit=None`、`Color=None`、`RankMin>RankMax`、`DrawOnSuccess=-1`，均返明确原因、手牌/判定区/弃堆/移牌号/编号/预算/三流全零变且后续可正常推进至席 1 出牌** | **等价（2A 闭合）** |
| 61 | S19A L117 | `HeroKill.S19A.R2.PendingZeroMutationAndFormalRecover`（[S19A L320](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L320)） | 真实合法延时牌（实体 7）挂起期拒放（原因非空且含`挂起`）、判定区空且全状态/序号/预算/三流零变；交闪解除后同牌同目标放置成功并入席 1 判定区；保留用药/装备/进攻马正反例 | **等价（已闭合）** |
| 62 | S19A L693 | `HeroKill.S19A.R3.BudgetDiagnosticInputFidelityAndOrder`（[S19A L423](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L423)） | 3/4 伤害区分、过期不入账、扣血前拦截、多目标锦囊白名单、弃牌实体序；跨两轮同参数 `AdvancePhase(Seat=0,Phase=1)` 两轮独立根号与独立记录不误去重（新内核 `Diagnostic.InputSequence` 按单根作用域重置） | **等价（已补齐）** |
| 63 | S19A L543 | `HeroKill.S19A.R3.RecoverRequiresEnabledHealDefinition`（[S19A L550](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L550)） | 空定义表/`Heal=0`/`Heal=-1`、杀当药、禁用药拒用与有效药回 1 血入弃堆；全部拒用段核席 1 体力、弃牌堆、栈深、预算已用/预留、`InputSequence` 及三随机流零变 | **等价（已补齐）** |
| 144 | S28 L507 | `HeroKill.S28.Multiplayer.RoundRotationB81B132B76AndHumanDeath`（[S28 L294](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L294)） | 非终局轮转、真人死亡优先、B132、B81 两轮求药、三席末敌三区（手牌/装备/判定）终局冻结、`AllyWin`、专属转移中止、`G07/G08/L09==1`、`L10/L11/H08==0`（**已补 `G08` 原因 `DeathOutcome` 与 `AllyWin` 载荷校验，及 `DelayCard` 仍在席 2 判定区**）；非终局对照专属先行与 `L11==1` | **等价（已闭合）** |
| 145 | S28 L141 | `HeroKill.S28.Multiplayer.SevenSeatFullChainAndDistance`（[S28 L43](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L43)） | 越界席数/先手/单阵营、正式/演示禁重、席 6 出锦囊席 2 响应、伤源越界与无源、自 6 求药 `{0,1,2,3}`、环距与死后缩距、单将预览与越界转化拒；**本次补齐：① 真人配敌方阵营拒开（同时修 `HKBattleFlowStartup.cpp`）+ 纯 AI 双阵营允许开局；② 七席武器 3 / -1 马 / +1 马叠加被动光环（`EFF_AURA_ATTACK_RANGE +2`、`EFF_AURA_DISTANCE_OFFSET -5` 保底 1、禁用归零、启用恢复）实时距离校验；③ 空目标无目标锦囊写前拒（零移牌/零扣牌），明确统一内核显式目标口径（不再走旧 `1-6=-5` 自动默认席 0）** | **等价（已补齐）** |
| 148 | S28A L556 | `HeroKill.S28A.Phases.SixPhaseSuspendAndResume`（[S28A L620](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L620)，原 L554 随第 2 批 146/147 补测顺移） | `D01` 替摸无 `D05`、`T06` 弃后换牌旧号拒、`T08` 选席跳过席 1 清到期且 `T10==1`、被跳席 1 延时顺延且 `J04==0` | **等价** |

#### 4. 1D 原例 69 设计锁定与两项兼容差异登记（不动 69 实现，不擅改未批规则）

- **原例 69 锁定设计（供第 6 批实施，本批零改动 `HeroKillS19BFuzzTest.cpp`）**：
  - **旧驱动规则（`21ded6f` L609～735、L830～866）**：双席演示快照；三组基种子 `{20261213, 20261214, 20261215}` 各 10 局；`MatchSeed = BaseSeed ^ ((MatchIndex + 1) * 0x9E3779B97F4A7C15ULL)`；驱动 RNG 为 `FHeroKillPcg32(MatchSeed ^ 0xA5A5A5A5A5A5A5A5ULL, 199ULL)`（独立于局内 Shuffle/Skill/AI 三流）；30% 非法探针（过期序号 +99 / 错席 / 挂起中真实可出牌插牌 / 非挂起错席 `TryEndPlay`）；70% 合法推进（Play 阶段 75% 尝试从随机起点环扫整手出牌，无可选则结束出牌）；前 20 局 `MaxRounds=12`，后 10 局 `Snapshot.MaxRounds`，单局封顶 `500` 步。
  - **观察量映射设计（`21ded6f` L110～165 → 现 `FHKBattleFlowKernel` + `HKBattleFlowDiagnostics.cpp`）**：保留血量/存活/轮次/回合/阶段/胜负/故障/预算/随机流/请求身份与候选/全牌区/全栈每层状态；第 6 批在 `HKBattleFlowDiagnostics.cpp` / `HKBattleFlowTestSupport.cpp` 补按帧类型导出非顶层游标、已付费用与等待进度（不塞回 `HKBattleFlowKernel.{h,cpp}`），并映射原 `PostDamageCount`、`DeathAssignCount`、`bDying`、`bSkipPlay`、`InputHistoryCount`、`EventFrames(EventId:ParentEventId:ResumeCursor:bSuspended)` 与 `OpenAllowedActions/OpenCandidates`，逐项说明已废弃旧字段。
- **留待第 2 批硬停点交用户裁决的两项兼容差异**：
  1. **`56` 延时补摸**：旧夹具 `TryPlaceDelayedForTest` 支持 `Binding.DrawOnSuccess = 1` 在延时牌弃置后额外摸牌并在摸牌前注入故障；现正式 `TryPlaceDelayedTrick` / `CARD_DEMO_DELAY_SKIP` 由牌定义派生，无延时自带补摸参数。本批已补齐应答续体故障、正常摸牌与概率摸牌重洗补摸三层治本修复，延时补摸规则未擅改，留待第 2 批与其余 5 项一并裁决。
  2. **`59` 五种旧参数**：旧 `TryPlaceDelayedForTest` 允许自定义空谓词、`Suit=None`、`Color=None`、`RankMin=10 > RankMax=5`、`DrawOnSuccess=-1`；现正式 `TryPlaceDelayedTrick` 按牌定义派生谓词，无上述 5 个外部参数入口。本批已将部分提交 `InvalidFrameState` 封口入原名回归，五种旧参数入口差异未擅改，留待第 2 批一并裁决。

#### 5. 第 1 批收口五项门禁与停点说明

| 门禁 | 实际结果（短补漏复跑最新） |
| --- | --- |
| UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`） |
| 第 1 批定向回归（`RunHeadlessTests.bat`） | 退出码 `0`：**[27/27](../AutomationReports/Run_20261229_102340_b67467/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中（前次 1A 基线 `Run_20261229_095237_ab21b4` 33/33、补漏前 `Run_20261229_095736_dc1fe6` 27/27） |
| 静态红线（`StaticGuard.bat`） | 退出码 `0`：`扫描 282 个手写文件，最长 944 行` / **`ERROR 0 / WARN 0 / INFO 13`** |
| `Kernel/` 物理行数（严格 `< 800`） | 最长 `HKStrikeResolve.cpp` **790**、`HKBattleFlowKernel.h` **777**、`HKKernelWritePoints.cpp` **772**、`HKBattleFlowKernel.cpp` **771**、`HKCardMoveWritePoint.cpp` **768**、`HKTrickResolve.cpp` **762** |
| Diff 检查 | `git diff --check` 退出码 `0`、`git diff --cached --check` 退出码 `0`（未暂存、未提交、未回滚既有改动） |

> **第 1 批停点归档**：第 1 批（含短补漏）已于 2026-12-29 通过独立 L2 阶段复核（独立全量 `503/503`），获批进入第 2 批。

### 第 2 批完成记录（含用户批准全选 A：1A～6A 兼容实现与测试闭环，送独立 L2 阶段复核）

- **用户裁决记录（`2026-12-29T10:56:11+08:00`）**：用户对第 2 批硬停点提交的**七项兼容边界全部批准选 A（1A～7A）**，要求完成 `1A～6A` 兼容实现与回归验证后送独立 L2 做第 2 批阶段复核；`7A`（`124` 后段演示同名辅印）留待第 4 批落地，绝不跨批进入第 3 批或 `29A`。
- **实际耗时**：先验段 `10:29～10:44`（AI 实耗 ~0.25h）+ 1A～6A 兼容实施与 155/155 复验 `10:56～11:14`（AI 实耗 ~0.30h），第 2 批全量合计 AI 实耗 ~0.55h（折算人工等效 ~8～12h，远低于原估上限）。
- **边界严格遵守**：
  - `1A / 2A / 4A / 5A` 全部隔离在 `#if WITH_DEV_AUTOMATION_TESTS` 受限入口，**不放宽正式 `TryPlaceDelayedTrick` 牌名派生、不放宽正式 `Official` 模式 `B37～40`、不放宽其余 22 类请求及传统单来源改判的原生实体策略**；
  - `3A` 为正式内核主动技意图通道（复用同一只读预检与执行链）；
  - `6A` 按 `006 28C-10` 与 `B102/B103` 支持多来源改判（仅对开放的多来源 `JudgeModifyCard` 放行显式来源字段并强制匹配当前询问来源，严守正式变法原生专属与其余原生实体策略）；
  - 未进入第 3～8 批或 `29A`，未提交 Git，未写入 `APPROVED`。
- **最新扩大定向回归报告**：[Run_20261229_111308_7157f4](../AutomationReports/Run_20261229_111308_7157f4/index.json)（**155/155 全绿**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中；覆盖 `S19A` + `S19B.Skill` + `S20` + `S21` + `S28A` + `HK008` + `S28C10` + `M5`）。

#### 0. 获批 A 方案（1A～6A）内核实现落点汇总

| 方案 | 内核落点文件与改动摘要 | 隔离与红线保障 |
| --- | --- | --- |
| **1A / 2A / 5A**（`56/59/149`） | [HKBattleFlowTypes.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h) 增 `FHKTestDelayedSpec`；[HKCardMoveWritePoint.h](../Source/HeroKillCore/Public/Kernel/HKCardMoveWritePoint.h) 在 `FHKDelayedCardBinding` 增自定义谓词与 `TestDrawOnSuccess` 字段；[HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h)、[HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp)、[HKDelayedFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp) 增 `TestOnly_ValidateAndPlaceCustomDelayed`（写前校验全部 5 项旧参数 + 归属/阶段/同名禁重）与 `TestOnly_SetFailBeforeDelayedDraw`，`StepDelayedSettleFrame` 在延时牌真实弃置后执行故障封口或真实 `CommitDrawCards` 补摸 | 全部包裹 `#if WITH_DEV_AUTOMATION_TESTS`；正式 `TryPlaceDelayedTrick` 零放宽 |
| **3A**（`72` 及 `86`） | [HKBattleFlowTypes.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h) 增 `FHKActiveSkillIntent`；[HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 与 [HKActiveSkillFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp) 增 `PreviewActiveSkillEligibility`、`TrySetActiveSkillIntent`、`TryCancelActiveSkillIntent`、`TryCommitActiveSkillIntent` 与 `GetActiveSkillIntent`；在 [HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp)、[HKBattleFlowTurns.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp)、[HKBattleFlowDiagnostics.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp) 与 `StrikeIntent.Reset()` 同点清理 | 与 `TryActivateActiveSkill` 共用同一只读预检与提交链；取消全零损，提交清空防重放 |
| **4A**（`93`） | [HKLoadoutAssembly.h](../Source/HeroKillCore/Public/Kernel/HKLoadoutAssembly.h)、[HKLoadoutAssembly.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp)、[HKLoadoutEvaluation.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutEvaluation.cpp)、[HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp) 在 `FHKLoadoutContributor` 增 `bTestTempStatus` / `TestBonusBp`，增 `TestOnly_AddTempStatusContributor` / `TestOnly_RemoveTempStatusContributor`（影子副本原子操作，复用 `FHKSourceRegistry` 合并策略并在 `ResolveEffectiveSkill` 输出 `AddBp` 修正） | 全部包裹 `#if WITH_DEV_AUTOMATION_TESTS`；显式拒绝 `Official` 模式，严守 `B37～40` |
| **6A**（`152`） | [HKSourceRegistry.h](../Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h) 增 `EHKSourceAuthPurpose::JudgeModify`；[HKBattleFlowContexts.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h) 增 `FHKJudgeModifyCandidate` 与 `ModifyCandidates` / `ModifiedSourceIds` / `WaitingModifyCandidate`；[HKJudgmentFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp) Step 2 按逆时针逐席收集活跃 `JudgeModify` 来源（无显式来源时回退旧 `bHasJudgeModify`）并在询问前重验在位/世代/额度/未用；[HKDecisionPolicy.cpp](../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp)、[HKBattleFlowKernel.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) 与 [HKJudgmentDecision.cpp](../Source/HeroKillCore/Private/Kernel/HKJudgmentDecision.cpp) 仅对开放多来源 `JudgeModifyCard` 放行显式来源并严格匹配当前询问来源、拒重用保号保牌、旧牌立弃先等弃牌子树结清再问下一来源 | 其余 22 类请求与旧单来源改判策略零放宽，`HK008` 与 `S28C10` 全部零回归 |

#### 1. 第 2 批 16 项原例逐编号验收台账（1A～6A 实施后已刷新全部精确 `RunTest` 行号）

| 原例 | 旧入口行（`21ded6f`） | 现注册测试与精确 `RunTest` 入口 | 正反例与核心断言核对（含 1A～6A 补全） | 判定 |
| --- | --- | --- | --- | --- |
| 70 | S19B L63 | `HeroKill.S19B.Skill.StronglyTypedJsonAndRealtimeTwoPointRecheck`（[S19B L27](../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp#L27)） | 补齐 `SKILL_DEMO_CONVERT_STRIKE` 红色费用门槛与效果数校验、5 类非法 JSON 拒载结构化诊断非空与旧快照保持；双点重验补齐费用合计溢出（`MAX_int32+1`）、未绑定自带技未注册、颜色费用不足（移走唯一红牌后提交黑牌保号零移牌零抽样零计次且尾项继续）、装备武器离区（`EquipListenersByCardId` 真实注销且零计次零抽样尾项继续）、实局持有者阵亡跳过、整局限次（`LimitPerMatch=1`）与零值不限（`0/0`） | **等价（已闭合）** |
| 72 | S20 L177 | `HeroKill.S20.ActiveSkill.CancelZeroCostAndCommitConsumes`（[S20 L40](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L40)） | **3A 完整闭合**：阶段外与缺费 `TrySetActiveSkillIntent` / 直发双拒绝且不残留意图；合法 `TrySetActiveSkillIntent` 后零移牌零计次→跨席取消拒绝→本席 `TryCancelActiveSkillIntent` 全状态/手牌/弃堆/技能流/计次零损且重复取消拒绝→重设并 `TryCommitActiveSkillIntent` 立即清空意图、挂 `D05` 实证“先计次后效果”（`1/1`）、付 1 摸 2、旧意图重放提交拒绝、超限设意图与直发双拒绝 | **等价（3A 闭合）** |
| 75 | S20R2 L136 | `HeroKill.S20.FormalChain.StrikeDamageTriggersMandatoryOptionalAndUnmatched`（[S20R2 L80](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L80)） | 撤销原 `bStrikeForceHitByCard` 捷径，改为真实 `TrySetStrikeIntent → TryCommitStrikeIntent → StrikeDodge` 放弃防御；核 `H08==1`、`TargetHp==3`、强制 `SK_M` 先摸 1 张再挂起 `SK_O` 确认、无关 `SK_U` 零计次；确认 `SK_O` 后再摸 1、`H09==1`、清栈无挂起、杀底牌入弃堆、可 `TryEndPlay` | **等价（已闭合）** |
| 77 | S20R2 L527 | `HeroKill.S20.MandatoryCost.RejectedBeforeEventAndBattleContinues`（[S20R2 L122](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L122)） | 保留监听层带费强制技隔离与主动层强制带费写前拒绝并补全零计次/无残栈/无挂起/无故障/`TryEndPlay` 可续；补齐配装层原顺序（前序不可执行 `EFF_MODIFY_DAMAGE@AfterDealDamage` + 后序带费强制技）双来源零计次、手牌零损、无残栈无故障、概率记录与前序漏斗均空、可继续 `TryEndPlay` | **等价（已闭合）** |
| 78 | S20 L271 | `HeroKill.S20.MandatoryTrigger.AutoExecutesWithoutPromptOnlyOnListenTiming`（[S20 L285](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L285)） | 升级为配装强类型锁定技：先推进经过无关时点（`Start→Judgment→Draw→Play`）核零弹窗、零概率记录、零技能日志、零计次、无误摸；再触发 `AfterDealDamage` 核不弹窗自动摸 1、10000 阈值零技能流（`SkillDrawsAfter==SkillDrawsBefore`）、`D05` +1、回合计次=1、执行记录生效与日志来源 | **等价（已闭合）** |
| 79 | S20 L332 | `HeroKill.S20.OptionalProbSkill.DeclineZeroLossAndConfirmFlow`（[S20 L332](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L332)） | 补齐询问打开时零技能流、放弃后手牌不变与 `FormatNaturalRate=="无有效判定"`；缺费保号零移牌零抽样重试；5000bp 自然判定实推技能流与回合计次=1；延迟选目标（`OnSuccess`）补齐“选目标前计次已落账（`1/1`）”断言，保留部分失效拒保号与全部失效 `NaturalSuccessTargetLost` 结清不退费不重判不重扣 | **等价（已闭合）** |
| 85 | S20R2 L365 | `HeroKill.S20.ResponseBoundary.StrictOpenFieldsGuard`（[S20R2 L200](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L200)） | 保留出闪放弃夹带转化/来源拒、技能确认放弃夹带费用牌保号零移牌拒；补齐仅选目标窗（`LoadoutEffectTargetSelect`）仅含 `Seat:` 选项、夹带分支拒保号且目标手牌零变、合法重提恰摸 1；补齐仅选分支窗（`StrikeAfterDodgeChoice`）夹带目标席拒保号且血量手牌零变、合法重提恰扣 1 血清栈 | **等价（已闭合）** |
| 86 | S20R2 L598 | `HeroKill.S20.UnimplementedEffect.ActiveConvertRejectedZeroLoss`（[S20R2 L276](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L276)） | 持红牌且已注册不可执行主动技（`EFF_FOLLOWUP_STRIKE`）的 **`TrySetActiveSkillIntent`（3A 联动）与 `TryActivateActiveSkill` 双入口**均写前拒绝、不残留意图，核手牌/弃堆/移牌号/回合与整局限次/自然判定/三随机流/执行日志全零；保留未授权出杀与意图拒绝，并补齐合法红牌授权转化正例对照 | **等价（3A 联动闭合）** |
| 91 | S21R L119 | `HeroKill.S21.Chain.RescueResumesDamageAfterNestedChoice`（[S21R L115](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L115)） | 保留原救援恢复确认与放弃两局；升级第 3 局为**同一伤害根**全链：4 伤致濒死→第 5 张实体药自救→恢复同根伤后窗（`ActiveRootEventId==HitEv`）→非法嵌套转化跳过并记录含 `EFF_VIRTUAL_CARD_CONVERT` 原因（零计次零抽样）→等待合法子技并放弃→清栈、预留归零、可 `TryEndPlay` | **等价（已闭合）** |
| 93 | S21A L479 | `HeroKill.S21.SameNameConflict.RejectMergeAndIndependent`（[S21A L304](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L304)） | **4A 完整闭合**：Reject 拒重、Merge 注册表撤一保留、演示双主印等级覆盖（`5000→3000` 计次 `1→2`）、Independent 双触发各计次 1；**新增 4A 临时状态贡献者**：自带 `3000bp` + 临时状态 `+2000bp`（`Merge`）共享原实例单判 `5000bp` 计次 1 → 撤除临时状态回落 `3000bp` 保计次 `1→2`，同步核临时状态 `Reject`/跨策略冲突拒绝/`Independent` 新实例，且正式模式 `Official` 严守 `B37～40` 拒绝临时状态与重复主印 | **等价（4A 闭合）** |
| 94 | S21R L271 | `HeroKill.S21.VirtualConvert.DrawNullifyAndResolve`（[S21R L245](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L245)） | 保留单底牌放行、共用根与底牌归属；升级抵消分支为双底牌转化，补齐无懈应答前尚未摸牌、白名单外非无懈牌拒保号零移牌、原号交无懈抵消后不摸牌且双底牌与无懈全入弃堆清栈释预算；零底牌补齐共用根、应答前未摸、放行摸 2 无误弃与清栈释预算 | **等价（已闭合）** |
| 95 | S21R L161 | `HeroKill.S21.VirtualConvert.PassiveAndMixedRejectedBeforeCost`（[S21R L342](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L342)） | 补齐主动混带伴生效果开局装配拒载且错误指明转化配置错误（提前至装配期拦停）；补齐强制与可选**两条**被动转化同局均被隔离（零请求、零扣费、零抽样、零计次、零自然记录、日志均含 `EFF_VIRTUAL_CARD_CONVERT`），且同窗合法后项 `LegalTail` 正常摸 1 计次 1 | **等价（已闭合）** |
| 146 | S28A L198 | `HeroKill.S28A.Combat.NestedStrikeMarksTransferAndMultiTrick`（[S28A L77](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L77)） | 保留群攻、沉鱼付牌转移重算豹头/防具与旧号/回传拒、整笔转伤保原源、多层无懈、借刀双支保武器与五谷剩牌弃置；补齐嵌套攻击压栈恢复外层重签更大 `RequestSeq` 与决斗交替出杀 | **等价（已闭合）** |
| 147 | S28A L368 | `HeroKill.S28A.Judgment.FourStepCancelModifyArmorAndDelayed`（[S28A L377](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L377)） | 保留防具单次禁重判与下机会恢复、技能 B191 翻前取消回合封锁、逐人改判旧牌立弃与有效花色覆盖不改实体、最终牌取走不误弃、无牌 B112、雷伤救回取牌与雷传递/无接收者留原席；补齐防具/技能取消 `J07==0`、无牌无 `Unmatched` 失败与技能下回合解封后实测重新开窗 | **等价（已闭合）** |
| 149 | S28A L319 | `HeroKill.S28A.ReviewR1.NullifyRingJudgeLockAndDelayed`（[S28A L254](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L254)） | **5A 完整闭合**：三席反无懈重开/错牌保号/第 2 层整环 3 席、技能翻前取消 B191 同回合封锁、内外嵌套改判恢复实改判、雷留席 1 接画地跳出牌；**新增 5A `OTHER`（黑桃命中 `DrawOnSuccess=1`）挂于席 1 雷后**：雷 `L1` 留当前持有席 1（非起源席 0）、`OTHER` 离区入弃堆、席 1 手牌 `+1` 且全牌守恒 | **等价（5A 闭合）** |
| 152 | S28A L679 | `HeroKill.S28A.ReviewR2.JudgeSourcesCancelOrderAndB132`（[S28A L640](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L640)） | **6A 完整闭合**：技能翻前取消本回合封锁→下回合解封重开、异席逐人改判、双延时 `[A, B]` 取消跨轮保序、雷击非终局 B132 单次移交与真人 B83 冻结；**新增 6A 同席双来源 `{1,SRC_A}/{1,SRC_B}+{2,SRC_A}` + `M02` 弃牌子树探针**：席 1 用 `SRC_A` 后旧翻牌立弃且先结清 `M02` 弃牌子树再问席 1 `SRC_B` → 企图重用 `SRC_A` 拒绝并保留原 `RequestSeq` 与手牌 → `SRC_B` 成功 → 席 2 同名 `SRC_A` 成功 → `J06==3`、`J04==1`、栈空守恒 | **等价（6A 闭合）** |

#### 2. 关联预核与用户裁决归档（7A 留待第 4 批）

- **七项兼容裁决执行台账**：`1A`（56）、`2A`（59）、`3A`（72/86）、`4A`（93）、`5A`（149）、`6A`（152）**全部 6 项已在本批落地并通过 155/155 回归**；**`7A`（`124` 后段演示模式同名辅印 `Merge 7500 / Independent 5500` + 换槽日志一致，严守正式 `B37～40`）已登记获批，按批次边界留待第 4 批落地，本批未触碰第 3/4 批测试文件**。

#### 3. 基于第 1～2 批全量实耗的剩余分项工时重估（已核销 1～5 项，不重复计费）

| 分项（不重复计费） | 状态 | 原估有效工时 | 实耗 / 剩余重估等效有效工时 | AI 辅助实耗 / 预估壁钟 | 说明与范围 |
| --- | --- | --- | --- | --- | --- |
| 1～3. 1A 拆分 + 第 1 批 13 项 + 第 2 批先验段 | **已完成** | 含于第 1～2 批 | **已完成**（折算 ~6～8h） | 实耗 ~0.90h | 第 1 批已 L2 放行 |
| 4～5. 获批 A 方案兼容实现（1A～6A：`56/59/72/86/93/149/152`） | **已完成** | 含于第 1～2 批上限 | **已完成**（折算 ~4～6h） | 实耗 ~0.30h | 已全部落地并通过 155/155 回归；仅 `7A`（`124` 后段纯测试）归第 4 批 |
| 6. 第 3～5 批（46 项独立原例 + `7A` 124 后段测试） | 待执行 | 26～43h | **14～22h** | 1.5～2.5h | 批 3: 3～5h，批 4（含 7A）: 5～8h，批 5: 6～9h |
| 7. 第 6 批（69 原动作池 + 全层快照 + Pair 逐局与扩展池） | 待执行 | 9～15h | **7～12h** | 1.0～1.8h | 全层只读采集 + 原 PCG 驱动 + 隔离双核逐种子对账 |
| 8. 第 7 批（P02 + 目录 164 符号 + S10/S11/Q01～05 + 同局） | 待执行 | 12～20h | **10～16h** | 1.5～2.5h | 补生产写点与符号对齐，闭合 159 行 / 05-A～F / 07.10 |
| 9. 第 8 批（同版隔离重建先验、同副本拆旧、双树复验与五门禁） | 待执行 | 5～8h | **4～7h** | 0.8～1.2h | 哈希冻结、全量数值/性能复跑、拆旧字节对齐与静态检查 |
| **剩余总计（第 3～8 批）** | — | 原剩余 52～86h | **35～57h**（~4.4～7.1 人日） | **~4.8～8.0h** | 较原暂估显著收敛，无任何重复计费 |

#### 4. 第 2 批（含 1A～6A）五项门禁最终核验（送独立 L2 阶段复核）

| 门禁 | 实际结果 |
| --- | --- |
| UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145） |
| 第 2 批扩大定向回归（`RunHeadlessTests.bat`） | 退出码 `0`：**[155/155](../AutomationReports/Run_20261229_111308_7157f4/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中（覆盖 `S19A` + `S19B.Skill` + `S20` + `S21` + `S28A` + `HK008` + `S28C10` + `M5`） |
| 静态红线（`StaticGuard.bat`） | 退出码 `0`：`[静态红线] 扫描 282 个手写文件，最长 947 行（Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp）。` / `[静态红线] ERROR 0 / WARN 0 / INFO 14` |
| `Kernel/` 物理行数（严格 `< 800`） | 全部 76 文件均严格 `< 800` 行：`HKStrikeResolve.cpp` **790**、`HKBattleFlowKernel.h` **789**、`HKKernelWritePoints.cpp` **780**、`HKDelayedFlow.cpp` **779**、`HKBattleFlowKernel.cpp` **776**、`HKCardMoveWritePoint.cpp` **768**、`HKTurnPhaseKernel.cpp` **767** |
| Diff 检查 | `git diff --check` 退出码 `0`、`git diff --cached --check` 退出码 `0`（未暂存、未提交、未回滚既有改动） |

> **第 2 批送审状态**：已按用户批准全部 A 方案完成 `1A～6A` 兼容实现、第 1～2 批精确行号刷新与五项门禁核验，已于 2026-12-29 通过独立 L2 第 2 批阶段复核（独立全量 `503/503`），获批进入第 3 批。

### 第 3 批完成记录（14 项：`36, 66, 67, 68, 97, 98, 99, 100, 101, 102, 104, 105, 107, 110`；`106` 随组复验｜`READY_FOR_REVIEW`）

- **授权范围与边界**：严格执行 `.claude/Plan.md` Step M6 第 6 轮第 3 批；顺手修正上文第 60 行原例 `58` 的注册名笔误为 `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes`。未跨批进入第 4 批（`7A` 留第 4 批）、未动 `HeroKillS19BFuzzTest.cpp`（原例 69）或 `29A`、未回滚工作树、未 `git commit`、未写入 `APPROVED`。
- **最新扩大定向回归报告**：[Run_20261229_141724_a2f402](../AutomationReports/Run_20261229_141724_a2f402/index.json)（**76/76 全绿**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中；覆盖 `S14` + `S19B.Dispatcher` + `S22` + `S28C06` + `M3` + `S20` + `S21` + `S28C12`）。

#### 1. 本批最小共用治本修复与缺口补证证据

1. **结算底牌离区跳过默认弃置日志缺口（原例 36）**：对照 `git show 21ded6f:Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp` L159（原例断言 `GetSettlementSkipNotes()` 含 `跳过默认弃置`），统一内核 [HKBattleFlowCardIO.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L85-L96) 的共享收尾写点 `RecycleSettlementCardsForEvent` 在 `StillOwned.Num() == 0` 时原先静默返回 `true`，未留跳过原因（而回合核 `HKTurnPhaseResume.cpp:196` 已记录）。现仅在 `OwnerEventId > 0ULL` 且 `PublishedFacts` 确有对应 `EHKAtomicMoment::M18`（`ToZone == Settlement && EventId == OwnerEventId`）时向 `ExecutionLog` 写入 `SettlementSkipDiscard:Event=<id>:底牌已离结算区，跳过默认弃置`，覆盖全部 8 类结算收尾入口且零噪声、零头文件改动。
2. **第 3 批测试断言补强（不改任何既有预期，全部按 `21ded6f` 补齐正反例与守恒）**：
   - [HeroKillS14ZoneTrickTest.cpp](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L159-L202)（原例 `36`）：补 `M18` 事件归属与 `SettlementSkipDiscard` 日志校验，并新增与 `21ded6f` L154～160 完全一致的“入结算后、放弃抵消前直接移走底牌”对照局。
   - [HeroKillS19BDispatcherTest.cpp](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp)（原例 `66/68`）：补基础局 `VerifyConservation`、无中底牌入弃堆与攻马 `-1` 修正；补 `68` 各拒绝路径的 `InputSequence`、`DiscardPile`、`LastMoveSeq`、`Budget.UsedCount`、三随机流与 `RequestSeq` 保号重提零变更守恒。
   - [HeroKillS22CoverageTest.cpp](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp)（原例 `98/99/101/102/106/107/110`）：在共用 `VerifyDemoCard` 中补暗手牌盲选令牌遮蔽与 `M08` 弃置计数（`98/106`）、行动席拒闪全状态守恒（`99`）、杀入结算区与出杀计次 `1`（`107`）、武器入槽有效来源注册（`102`）；在 `101` 补卸装恢复超距对照；在 `110` 真实 `HERO_DEMO_VANGUARD` 局补黑牌/禁用拒绝全状态守恒、暴击禁用期不询问仅扣 1 血与恢复后重开确认并放弃零记录、以及强制暴击单列隔离（`bForced && !bNatural`、`SkillDrawsAfter == SkillDrawsBefore`、`FormatNaturalRate == "无有效判定"`）与全过程守恒。

#### 2. 第 3 批 14 项 + 106 逐编号验收台账（精确 `RunTest` 行号经脚本 `ReadAllLines` 核对）

| 原例 | 旧入口行（`21ded6f`） | 现注册测试与精确 `RunTest` 入口 | 正反例、核心断言与状态守恒核对 | 判定 |
| --- | --- | --- | --- | --- |
| 36 | S14 L145 | `HeroKill.S14.Settlement.StolenBaseCardNotDiscarded`（[S14 L69](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L69)） | 顺牵转移实体唯一/`M09==1` 与过拆弃装/`M08==1`；杀与锦囊 `H09` 受伤者取走结算底牌；**新增**：`M18` 归属本锦囊 `Ev`、抵消前直移底牌对照局、两局均记录 `SettlementSkipDiscard:Event=<id>:底牌已离结算区，跳过默认弃置`、无底牌 `SettlementFinish`、结算区空与守恒 | **等价（已治本闭合）** |
| 66 | S19BDisp L102 | `HeroKill.S19B.Dispatcher.AllTenDemoCardsAndNullify`（[S19BDisp L58](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L58)） | 演示十牌各自合法/非法入口：拒主动闪、桃回血、杀后同阵营自救与守恒（B2）、无中净增 1 且底牌入弃堆、过拆 4 盲选遮蔽与冲突/越界拒、顺牵转入实体 4、判定摸二、攻马 `-1`/武器射程 2、延时入席 1 判定区、无懈抵消后不摸牌与守恒 | **等价（已闭合）** |
| 67 | S19BDisp L316 | `HeroKill.S19B.Dispatcher.DataDrivenParamConsumption`（[S19BDisp L208](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L208)） | 仅改定义 `Damage=1/2`（扣血与 `H01==1`）、`DrawCount=2/3`（摸牌数与牌顶差值）、`AttackRange=1/2`（配合防御马距离 2，超距零移牌拒、射程 2 命中结清），并保留 `CARD_PEACH` `Heal=2`（1→3）对照 | **等价（已闭合）** |
| 68 | S19BDisp L445 | `HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases`（[S19BDisp L300](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L300)） | ① 主动闪（`TryBeginStrike` 与 `TrySetStrikeIntent` 双拒）、禁用定义、缺失装备定义均零变（手牌/移牌/次数/`InputSequence`/三流/无请求）；② `Heal=0` 零回复保号拒（手牌/弃堆/预算/体力/三流零变）、`Heal=2` 救至 2、`Heal=1→5` 封顶 3 且 `H08` 仅恢复一次；③ `Count=2` 拒零变、盲选错席/装备离区/暗牌 4 离区旧令牌 `Hidden[0]` 失效均保号且零移牌/零计费/零输入增量/零抽样，提交 `Hidden[1]` 弃实体 6 结清守恒 | **等价（已闭合）** |
| 97 | S22 L85 | `HeroKill.S22.CARD_DEMO_DELAY_SKIP.LegalIllegalSettlement`（[S22 L267](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L267)） | 共用 `VerifyDemoCard` 错目标零变（含三流/预算/栈）→ 实体 1 入席 1 判定区、`M16==1`、次席判定 `J09==1`、翻牌 6 与实体 1 均入弃堆守恒；另验同名重复放置拒绝 | **等价（已闭合）** |
| 98 | S22 L85 | `HeroKill.S22.CARD_DEMO_DISCARD_ONE.LegalIllegalSettlement`（[S22 L280](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L280)） | 共用 `VerifyDemoCard` 错目标零变、**补暗手牌盲选令牌遮蔽校验与 `M08==1` / `M09==0`**、实体 2 与实体 1 均入弃堆守恒；另局复验无懈放弃与拆牌结清 | **等价（已闭合）** |
| 99 | S22 L85 | `HeroKill.S22.CARD_DEMO_DODGE.LegalIllegalSettlement`（[S22 L310](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L310)） | 共用 `VerifyDemoCard` 对照行动席主动打闪拒（**补手牌/牌堆/预算/栈/三流全零变**）与防御席合法出闪抵消（杀与闪入弃堆、无伤、结算区空、守恒）；另局复验双端流转 | **等价（已闭合）** |
| 100 | S22 L85 | `HeroKill.S22.CARD_DEMO_DRAW_TWO.LegalIllegalSettlement`（[S22 L329](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L329)） | 共用 `VerifyDemoCard` 错目标 `{1,0}` 零变、无懈放行、手牌净增 1 且含原牌顶实体 6/7、实体 1 入弃堆守恒；另局复验无中结清 | **等价（已闭合）** |
| 101 | S22 L85 | `HeroKill.S22.CARD_DEMO_EQUIP_MOUNT_MINUS.LegalIllegalSettlement`（[S22 L361](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L361)） | 共用 `VerifyDemoCard` 错席零变、实体 1 入进攻马槽、修正 `-1` 守恒；4 席跨环验证装前超距→装后可及→**新增卸装后恢复超距对照** | **等价（已闭合）** |
| 102 | S22 L85 | `HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.LegalIllegalSettlement`（[S22 L388](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L388)） | 共用 `VerifyDemoCard` 错席零变、实体 1 入武器槽、射程 `2` 即时生效与**新增 `Equip:1` 有效来源注册校验**；替换与注销生命周期由同文件原例 `103`（`L405`）完整互证 | **等价（已闭合）** |
| 104 | S22 L85 | `HeroKill.S22.CARD_DEMO_JUDGMENT_DRAW.LegalIllegalSettlement`（[S22 L520](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L520)） | 共用 `VerifyDemoCard` 错目标零变、红桃翻牌 6 入弃堆、摸入原牌顶 7/8 净增 1、实体 1 入弃堆守恒；另局复验 `DrawCount=2` 净增 1 | **等价（已闭合）** |
| 105 | S22 L85 | `HeroKill.S22.CARD_DEMO_PEACH.LegalIllegalSettlement`（[S22 L539](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L539)） | 共用 `VerifyDemoCard` 错目标零变、受伤 3→4 实体 1 入弃堆无挂起守恒；另局复验满血禁吃药→降血 3→回满 4 | **等价（已闭合）** |
| 106 | S22 L85 | `HeroKill.S22.CARD_DEMO_STEAL_ONE.LegalIllegalSettlement`（[S22 L555](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L555)，随组复验） | 共用 `VerifyDemoCard` 错目标零变、**补暗手牌盲选令牌遮蔽与 `M09==1` / `M08==0`**、实体 2 转入席 0 手牌、实体 1 入弃堆守恒；另局复验实体移交与守恒 | **等价（随组复验闭合）** |
| 107 | S22 L85 | `HeroKill.S22.CARD_DEMO_STRIKE.LegalIllegalSettlement`（[S22 L588](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L588)） | 共用 `VerifyDemoCard` 错目标零变、**补待闪期杀在结算区与 `StrikesUsedThisTurn==1`**、放弃防御扣 1 血、实体 2 留席 1 手牌、杀入弃堆守恒；另局复验扣血 | **等价（已闭合）** |
| 110 | S22 L282 | `HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical`（[S22 L832](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L832)） | 自带 2 技能注册；黑牌拒转化与化杀禁用/恢复（**补拒期移牌/预算/次数/三流全零变**）；红牌化杀放弃闪后先问暴击确认再扣血（确认前 4 血）；强制成败两支实测阈值 `3500`、加伤 `2/3`、**补 `bForced && !bNatural`、`SkillDrawsAfter==SkillDrawsBefore`、`FormatNaturalRate=="无有效判定"` 强制单列隔离**、底牌弃置清栈守恒；**新增真实先锋 `SKILL_DEMO_PROB_EXTRA_DMG` 禁用不询问仅扣 1 血→恢复重开确认并放弃仅扣 1 血零记录守恒** | **等价（已闭合）** |

#### 3. 第 3 批五项门禁最终核验

| 门禁 | 实际结果 |
| --- | --- |
| UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145） |
| 第 3 批扩大定向回归（`RunHeadlessTests.bat`） | 退出码 `0`：**[76/76](../AutomationReports/Run_20261229_141724_a2f402/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中（覆盖 `S14` + `S19B.Dispatcher` + `S22` + `S28C06` + `M3` + `S20` + `S21` + `S28C12`） |
| 静态红线（`StaticGuard.bat`） | 退出码 `0`：`[静态红线] 扫描 282 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。` / `[静态红线] ERROR 0 / WARN 0 / INFO 14` |
| `Kernel/` 物理行数（严格 `< 800`） | 全部 76 文件均严格 `< 800` 行：`HKStrikeResolve.cpp` **790**、`HKBattleFlowKernel.h` **789**、`HKKernelWritePoints.cpp` **780**、`HKDelayedFlow.cpp` **779**、`HKBattleFlowKernel.cpp` **776**、`HKCardMoveWritePoint.cpp` **768**、`HKTurnPhaseKernel.cpp` **767**、`HKTrickResolve.cpp` **762**；本批唯一改动 `HKBattleFlowCardIO.cpp` **395** |
| Diff 检查 | `git diff --check` 退出码 `0`、`git diff --cached --check` 退出码 `0`（未暂存、未提交、未回滚既有改动） |

> **非阻塞余量提醒**：`HeroKillS22CoverageTest.cpp` 现为 **990 行**（距 1000 行预警线余 10 行，本批零新增 WARN）；后续批次若再修改该文件建议先拆分。
> **第 3 批送审状态**：已于 2026-12-29 通过独立 L2 第 3 批阶段复核，获批进入第 4 批（含 `7A`）。

### 第 4 批完成记录（14 项：`115, 116, 118, 119, 120, 121, 122, 123, 124, 128, 129, 130, 131, 142`｜含已批准 `7A`｜`READY_FOR_REVIEW`）

- **授权范围与边界**：严格执行 `.claude/Plan.md` Step M6 第 6 轮第 4 批（含用户此前已批准的 `7A`：`124` 后段演示/受限模式同名辅印不同等级互换）。**本批零生产代码改动**（核查确认 `HKLoadoutEvaluation.cpp:222-282` 已完整支持 `Merge 7500 / Independent 5500` 及槽位无关 `SourceKey`，`ValidateEffects` 与 `HKLoadoutFlow` 已完整覆盖参数类型、转化附加、改费与预算），未触及 `HKActiveSkillFlow.cpp` 预检实现。未跨批进入第 5 批、未动 `HeroKillS19BFuzzTest.cpp`（69）或 `29A`、未回滚工作树、未 `git commit`、未写入 `APPROVED`。
- **最新扩大定向回归报告**：[Run_20261229_142935_25700e](../AutomationReports/Run_20261229_142935_25700e/index.json)（**107/107 全绿**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中；覆盖 `S24` + `S25` + `S26` + `S27` + `M5` + `S28C11`）。

#### 1. 本批核实补齐的关键断言与 `124` 前后段（含 `7A`）分项留证

1. **原例 `124` 前段与后段 `7A` 严格分栏留证（绝不与原例 `93` 临时状态混谈）**：
   - **前段（对照 `21ded6f` S25 L335～515，[HeroKillS25CrossSourceAndSwapTest.cpp](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp)）**：完整恢复 `SKILL_S25_SWAP_ACTIVE` 双辅印（`SUPPORT_S25_SWAP_A` + `SUPPORT_S25_SWAP_B`）互换测试——双费（净费 `1+2-1=2`，交 1 张写前拒绝）、增减摸牌（主摸 `2+2-1=3`）、高优追加回血 `MOD_A_SUB_HEAL`（Prio 20）先于低优追加摸牌 `MOD_B_SUB_DRAW`（Prio 10）、条件替换与追加顺序 `{COND_OWNER_ALIVE, COND_SOURCE_PRESENT, COND_TARGET_LEGAL}`、阈值 `(6000+1500)*1.2=9000bp`、连续 `TrySetActiveSkillIntent → TryCommitActiveSkillIntent` 发动 2 次与第 3 次超限次 `2` 拒绝，并全面比对换槽前后体力、手牌、实付牌序列、子效果轨迹、生效条件、回合/整局限次、三随机流、阈值序列、锁定日志与自然分母 `2` 全部一致。
   - **后段 `7A`（对照 `21ded6f` S25 L516～571，[HeroKillS25CrossSourceAndSwapTest.cpp](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp)）**：严格区分双模式——**正式模式 `Official`** 显式核验 `TryStart` 写前拒绝同种辅印叠装（严守 `B37～40` 零放宽）；**演示模式 `Demo`** 核验 `SUPPORT_S25_DUP_SWAP`（1 级/2 级互换）在 `Merge` 下取高 **`7500`**、在 `Independent` 下按稳定键决胜 **`5500`**，且换槽前后完整概率流水线日志逐条一致。
2. **其余关键补证项（对照 `21ded6f`）**：
   - **`118`**（[HeroKillS24SealLoadoutTest.cpp](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L139)）：补挂起期 `Cost.DiscardCount=1` 带有效费用牌确认失效旧请求，核手牌零变更、零随机流与 `ListenerSkipped:` / `来源已不在位` 日志。
   - **`119`**（[HeroKillS24SealLoadoutTest.cpp](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L318)）：补自带技能与专属辅印隔离对照——发动自带技记次 `1` 后卸除自带专属辅印，核自带技仍在位且保留计次 `1`。
   - **`120`**（[HeroKillS24SealLoadoutTest.cpp](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L422)）：补同枚辅印三项修正同参（`BaseProbBp`：`S24_PROB`/`S24_CLAMP`/`S24_ADD` + 干扰项 `BonusBp=9000`），核独立策略保留 6 项、`S24_CLAMP==1000`、`S24_ADD==250`（不回退 `BonusBp`）、按等级稳定键决胜 `4500` 及换槽日志一致。
   - **`121`**（[HeroKillS24SealLoadoutTest.cpp](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L260)）：补无目标（`INDEX_NONE`）预览保持 `3000`。
   - **`122`**（[HeroKillS25SealRuntimeGatesTest.cpp](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L271)）：补高优回血 `Appended=SUP_SUB_A` 先于低优摸牌 `Appended=SUP_SUB_B` 顺序校验与 `Faulted` 诊断 `bValid`。
   - **`123`**（[HeroKillS25SealRuntimeGatesTest.cpp](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L185)）：补转化费用减至 `0` 后提交 1 张旧费用底牌被拒与强制加费 `ListenerSkipped` 日志。
   - **`128`**（[HeroKillS25SealRuntimeGatesTest.cpp](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L35)）：补错误类型参数（`DrawCount`/`Heal` 为字符串）写前拒绝零移牌零抽样，以及被动确认挂起前热换缺参坏辅印安全跳过零变更。
   - **`129`**（[HeroKillS25CrossSourceAndSwapTest.cpp](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L447)）：补零费限幅摸零（`DrawCount==0`）实测主动发动一次，核手牌不变与回合计次 `1`。
   - **`130`**（[HeroKillS25SealRuntimeGatesTest.cpp](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L492)）：**补齐原例关键双分支缺口**——由原单测 `AfterDealDamage` 升级为 `21ded6f` 指定的 **`BeforeStrikeDamage`（伤前增伤）** 与 **`AfterStrikeDefended`（被闪摸牌）** 两种强制技各带 `+1` 费用辅印，分别核实命中与交闪两支均精准写入对应 `ListenerSkipped:` 日志、零额外弃牌/误摸、零随机流、零计次、体力符合分支且可继续 `TryEndPlay` 与守恒。

#### 2. 第 4 批 14 项逐编号验收台账（精确 `RunTest` 行号经脚本 `ReadAllLines` 核对）

| 原例 | 旧入口行（`21ded6f`） | 现注册测试与精确 `RunTest` 入口 | 正反例、核心断言与状态守恒核对 | 判定 |
| --- | --- | --- | --- | --- |
| 115 | S24 L78 | `HeroKill.S24.Seals.AtomicSlotsBindingsAndLevel`（[S24 L76](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L76)） | 孤儿辅印入局诊断；超容量/错类别/超等级/禁英雄/互斥（回指辅槽 0）5 类原子拒改；装主印自动绑定、辅印 1/2 级 4000/5000bp、确认锁定流水含 `S24_PROB`、卸主印恢复孤儿诊断 | **等价（已闭合）** |
| 116 | S24 L211 | `HeroKill.S24.Seals.DuplicatePoliciesAndIsolation`（[S24 L172](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L172)） | `Reject` 拒双装、`Independent` 双实例各发动一次且卸槽 0 保留槽 1 实例与计次 `1`、辅印 `Merge` 取高单次叠加（`3000+2000=5000`）、主印 `Merge` 共享实例 `Contributors 2→1` 降档 `5000→3000` 且保留次数 | **等价（已闭合）** |
| 118 | S24 L138 | `HeroKill.S24.Seals.MainSourceDequeueAndConfirm`（[S24 L139](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L139)） | 挂起期间另装同名他槽/他席并替换原主槽 0；**补带有效费用牌确认旧请求**：安全跳过、手牌零变更、零随机流、不接管、新槽/他席计次 `0`、日志含 `ListenerSkipped:` + `来源已不在位` | **等价（已闭合）** |
| 119 | S24 L300 | `HeroKill.S24.Seals.SkillIdAndSlotIsolation`（[S24 L318](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L318)） | 主槽 0（4000）与主槽 1（3000）隔离、移除主槽 0 辅印恢复孤儿且槽 1 不接管；**补自带技+专属辅印对照**：卸自带专属辅印后自带技仍在位且保留计次 `1` | **等价（已闭合）** |
| 120 | S24 L442 | `HeroKill.S24.Seals.StableModifierKeysAndLevelOverrides`（[S24 L422](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L422)） | 预览与结算阈值一致、限幅封顶 `10000` 与覆盖优先级换槽日志一致；**补三修正同参（`S24_PROB`/`S24_CLAMP`/`S24_ADD`）**：保留 6 项、`CLAMP==1000`、`ADD==250` 不回退 `BonusBp=9000`、按等级稳定键决胜 `4500`、换槽日志一致 | **等价（已闭合）** |
| 121 | S24 L246 | `HeroKill.S24.Seals.TargetScopePreviewAndSettlement`（[S24 L260](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L260)） | **补无目标 `INDEX_NONE` 保持 `3000`**、席 0 保持 `3000`、席 1 降至 `2500`；非匹配目标产出 `M_TGT_SUB` 诊断；实伤命中席 1 判定日志锁定 `2500` 与 `M_TGT_SUB` | **等价（已闭合）** |
| 122 | S25Gate L337 | `HeroKill.S25.Seals.AppendedSubEffectBudgetAndOrder`（[S25Gate L271](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L271)） | 3 格恰足（主摸 1、高优回血 1、低优子摸 2，HP 3/手牌 +3，**补 `SUP_SUB_A` 先于 `SUP_SUB_B` 日志顺序校验**）；2 格少一格保留主摸与回血、拦末项摸 2、`Faulted` 且诊断 `bValid` 与守恒 | **等价（已闭合）** |
| 123 | S25Gate L211 | `HeroKill.S25.Seals.CostModificationAcrossConvertAndTriggers`（[S25Gate L185](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L185)） | 可选加费（0→1 / 1→2）保号重试与净手数核对；转化减费 `1→0`（**补交 1 张旧费用底牌被拒** + 零底牌出杀命中）；强制加费隔离（零计次、零抽样、**补 `ListenerSkipped` 日志**） | **等价（已闭合）** |
| 124 | S25Cross L260 | `HeroKill.S25.Seals.EquivalentSupportSlotSwapInvariance`（[S25Cross L190](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L190)） | **前段（L335～515）**：双费（交 1 拒）、摸 `2+2-1=3`、回血+摸牌优先序、条件替换与追加、`(6000+1500)*1.2=9000bp`、意图提交 2 次与第 3 次限次拒、全指标换槽零差异；**后段 `7A`（L516～571）**：`Official` 写前拒绝同种叠装（严守 `B37～40`），`Demo` 下 `Merge 7500 / Independent 5500` 及换槽前后日志一致（与原例 `93` 临时状态完全独立） | **等价（前段 + `7A` 均闭合）** |
| 128 | S25Gate L15 | `HeroKill.S25.Seals.PrecheckAppendedEffectsAndTimings`（[S25Gate L35](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L35)） | `OnSuccess`/`OnFail` 分支、确认前热换追加摸 2（共 +3）、缺 `JudgmentColor` 拒、转化附加拒、错误时点隔离；**补 `DrawCount`/`Heal` 错误类型字符串写前拒零变更，及被动确认挂起前热换坏辅印安全跳过零变更** | **等价（已闭合）** |
| 129 | S25Cross L578 | `HeroKill.S25.Seals.QuotaCostConditionAndSubEffectEdges`（[S25Cross L447](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L447)） | 有限限次压零 `bTurnLimitZeroed=true` 不误判无限（全程零询问零计次）；费用截零空选牌直通；`OnFail` 错时点隔离；**补 `DrawCount-5` 限幅至 `0` 实测主动发动一次（手牌不变、回合计次 `1`）** | **等价（已闭合）** |
| 130 | S25Gate L579 | `HeroKill.S25.Seals.RealStrikeMandatoryCostIsolation`（[S25Gate L492](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L492)） | **升级覆盖两类原例强制技**：`BeforeStrikeDamage`（伤前增伤）与 `AfterStrikeDefended`（被闪摸牌）各带 `+1` 费用辅印；命中与交闪两支均精准写入对应 `ListenerSkipped:` 日志、零额外弃牌/误摸、零随机流、零计次、体力符合分支、可继续 `TryEndPlay` 并守恒 | **等价（已闭合）** |
| 131 | S26 L180 | `HeroKill.S26.Loadout.ManifestSealsConflictsAndCombos`（[S26 L198](../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp#L198)） | 逐印最高等级/越界/错槽/适用英雄限制、同名 `Reject`/`Merge`/`Independent`、容量溢出、3 套重点组合持久化→重启回读→绑定诊断→新内核开局零诊断对照（孤儿输出 `Inactive: TargetSkillMissing`）；互斥组冲突由同文件 `132`（`L173～181`）覆盖 | **等价（已闭合）** |
| 142 | S27 L25 | `HeroKill.S27.Loadout.DualModeSingleHeroConsistency`（[S27 L23](../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L23)） | 星级槽位表与正式公式、四入口（Core/AI/Data/持久化/新内核 `TryStart`）正例一致、正式无主印独立辅印实触发 `1000+3900=4900bp`（含 `MOD_OFF_ACT_PROB`）、四负例（专属/重自带/跨星同种/超等级）一致拒、`Global`/`Target` 诊断、`Demo` 双槽孤儿与 `UnsupportedNumericParam` 逐字一致 | **等价（已闭合）** |

#### 3. 第 4 批五项门禁最终核验

| 门禁 | 实际结果 |
| --- | --- |
| UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145） |
| 第 4 批扩大定向回归（`RunHeadlessTests.bat`） | 退出码 `0`：**[107/107](../AutomationReports/Run_20261229_142935_25700e/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中（覆盖 `S24` + `S25` + `S26` + `S27` + `M5` + `S28C11`） |
| 静态红线（`StaticGuard.bat`） | 退出码 `0`：`[静态红线] 扫描 282 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。` / `[静态红线] ERROR 0 / WARN 0 / INFO 14` |
| `Kernel/` 物理行数（严格 `< 800`） | 全部 76 文件均严格 `< 800` 行：`HKStrikeResolve.cpp` **790**、`HKBattleFlowKernel.h` **789**、`HKKernelWritePoints.cpp` **780**、`HKDelayedFlow.cpp` **779**、`HKBattleFlowKernel.cpp` **776**（本批零生产代码改动） |
| Diff 检查 | `git diff --check` 退出码 `0`、`git diff --cached --check` 退出码 `0`（未暂存、未提交、未回滚既有改动） |

> **本批测试文件行数**：`S24=527`、`S25Gate=577`、`S25Cross=545`、`S26=374`、`S27=472`，均远低于 900/1000 行阈值。
> **第 4 批送审状态**：已于 2026-12-29 通过独立 L2 第 4 批阶段复核（累计 57/76 项），获批进入第 5 批。

### 第 5 批完成记录（18 项：`150, 151, 153, 154, 155, 156, 158, 160, 162, 163, 164, 165, 166, 167, 168, 169, 171, 172`｜`READY_FOR_REVIEW`）

- **授权范围与边界**：严格执行 `.claude/Plan.md` Step M6 第 6 轮第 5 批（18 项）。**本批零生产代码改动**（所有 76 份 `Kernel/` 文件原样保留且严格 `< 800` 行）。未跨批进入第 6 批、未动 `HeroKillS19BFuzzTest.cpp`（69）或 `29A`、未回滚工作树、未 `git commit`、未写入 `APPROVED`。
- **最新扩大定向回归报告**：[Run_20261229_144753_3bb2bd](../AutomationReports/Run_20261229_144753_3bb2bd/index.json)（**160/160 全绿**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中；覆盖 `S28A` + `S28B` + `S28C08` + `S28C09` + `S28C10` + `M5` + `HK008`）。

#### 1. 测试文件拆分与本批补齐的关键断言（对照 `21ded6f`）

1. **前置行数治理与职责拆分**：因 [HeroKillS28ARegressionFixesTest.cpp](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp) 原已达 946 行（距 1000 行预警仅余 54 行），先将原例 `151`（`HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289`）按职责完整拆至新文件 [HeroKillS28AR2DeathOverlapTest.cpp](../Source/HeroKillTests/Private/HeroKillS28AR2DeathOverlapTest.cpp)（**316 行**）；拆分并补齐 `150` 断言后 `HeroKillS28ARegressionFixesTest.cpp` 回落至 **806 行**（余量充足）。第 2 批已核销两例随拆分/增行产生非功能行号位移：`149`（`NullifyRingJudgeLockAndDelayed`）`L254 → L299`，`152`（`JudgeSourcesCancelOrderAndB132`）`L640 → L500`。
2. **第 5 批逐项补齐的关键原例断言（均为零生产改动，硬断言不弱化）**：
   - **`150`**（[S28AReg L77](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L77)）：补**双杀决斗已发出 `DuelOldSeq` 后第 1 杀离手（`M05`、`Bystander`）触发嵌套反击杀**，硬断言 `StrikeDodge`（`NestedChildSeq > DuelOldSeq`）→ 恢复父决斗 `DuelResponseSlash`（`RequestSeq > NestedChildSeq`）→ 重放 `DuelOldSeq` 与 `NestedChildSeq` 双双拒绝。
   - **`151`**（[S28AR2Death L42](../Source/HeroKillTests/Private/HeroKillS28AR2DeathOverlapTest.cpp#L42)）：拆分并补齐 **`R2-01C` 两段**——① 伤后反击 `2→0` 结清后返回原伤害窗发动 `SK_R201C_BONUS` 补刀致死清栈；② 4 席（`0/1/2` 友、`3` 敌）求药中先问席 `0` 留 `OldDyingSeq`，让过后席 `1` 的 `L04` 触发打断反击 `1→0`（`ChildSeq > OldDyingSeq`），结清后恢复求药重签新号且双拒 `OldDyingSeq`/`ChildSeq`。（注：`FHKBattleFlowKernel` 设计中 `bB289SingleTargetExempt` 由 `HKStrikeFlow.cpp:195` 明确限定于单目标，`Mode 0～2` 已全覆盖无豁免/非终局豁免/真人终局优先。）
   - **`153`**（[S28AR3 L287](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp#L287)）：补 **`K21`**（外层 `0→2` 挂起触发反击 `2→0` + 席 `0` 出闪 + 发动追杀子链 `FollowupSlash` 无故障先结清 → 恢复外层 `0→2` 重签新号 `> ChoiceSeq`）；**`K20`** 补核 `GetRoundNumber() == RoundBefore`（同轮移交不跳轮）与 `Hand1 == Hand1Before`（无普通末奖摸牌）。
   - **`154`**（[S28AR3 L41](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp#L41)）：`K16/K18` 补核 `!FindPlayer(0)->bAlive`、`K16` `!FindPlayer(1)->bAlive` 及无濒死求药；`B248～251` 扩展为 **反击命中 + 反击被闪** 双分支均恢复席 `2` 原 `SkillConfirm` 重签新号并拒旧号；补**场景 14**（仅席 `2` 持受伤技，反击 4 伤致席 `0` 濒死并由同阵营席 `1` 桃救回，恢复席 `2` 受伤技确认重签 `> DyingSeq`）。
   - **`155`**（[S28BPay L355](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L355)）：补攻心猜测前后与舍身私密暂存/分配后**全部 3 名观察者**逐席暗手牌零泄密、请求可见性与揭示实体一致性校验。
   - **`156`**（[S28BPay L42](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L42)）：补武器支付失距拒绝前后三随机流（`Shuffle`/`Skill`/`AI`）不变断言。
   - **`160`**（[S28BRev L86](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L86)）：补第二闪独立窗口**拒绝重投第一闪旧号 `Seq1`**（保留 `Seq2`）及**两张不同闪实体均入弃堆**断言。
   - **`162`**（[S28BR2 L117](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L117)）：补转化药鸩杀拒绝保留原 `RequestSeq` 与席 `2` 原手牌不变断言。
   - **`166`**（[S28BR3 L189](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L189)）：补 `TryPayHp`/`TryLoseHp` 均不进入伤后（`H08==0 && H09==0`）断言。（狼牙末手锁三目标与强运续闪同由 `S28BR2 L219` 覆盖。）
   - **`167`**（[S28BR4 L40](../Source/HeroKillTests/Private/HeroKillS28BRound4FixesTest.cpp#L40)）：补双闪独立机会**两次请求号递增（`SecondSeq > FirstSeq`）**及**两张翻牌均离摸牌堆入弃堆**断言。
   - **`168`**（[S28BR4 L93](../Source/HeroKillTests/Private/HeroKillS28BRound4FixesTest.cpp#L93)）：补无记录仿用拒绝 `UsedThisTurn==0`、限次 1 二次仿用拒绝 `UsedThisTurn==1` 及原生妙计将**牌顶实体**发给使用者断言。
   - **`169`**（[S28BR5 L15](../Source/HeroKillTests/Private/HeroKillS28BRound5FixesTest.cpp#L15)）：补五类覆盖拒绝 `UsedThisTurn==0` 与 `AI` 随机流不变；在无懈抵消后仍可仿用局加挂妙计监听，核**抵消询问前即触发妙计（付 1 补 1 持平）**及**转化锦囊询问前不触发妙计（付 1 补 0）**。
   - **`172`**（[S28BR7 L41](../Source/HeroKillTests/Private/HeroKillS28BRound7FixesTest.cpp#L41)）：补无懈非法提交拒绝后原无懈实体仍在手、合法原生无懈结清后入弃堆断言。

#### 2. 第 5 批 18 项逐编号验收台账（精确 `RunTest` 行号经脚本 `ReadAllLines` 核对）

| 原例 | 旧入口行（`21ded6f`） | 现注册测试与精确 `RunTest` 入口 | 正反例、核心断言与状态守恒核对 | 判定 |
| --- | --- | --- | --- | --- |
| 150 | S28AReg L187 | `HeroKill.S28A.ReviewR1.ParentResumeTransferMarksAndDuel`（[S28AReg L77](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L77)） | 双层反无懈恢复决斗与响应杀不占主动次数、决斗死亡非终局结清、整笔转伤救回清栈可 `TryEndPlay`、转移 `2→1` 重算豹头与防具并拒回传、双杀决斗第 2 轮仍需 2 杀；**补 `M05` 嵌套反击打断已发出 `DuelOldSeq` 的双杀决斗，双拒旧父号与子号后新号结清** | **等价（已闭合）** |
| 151 | S28AReg L479 | `HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289`（[S28AR2Death L42](../Source/HeroKillTests/Private/HeroKillS28AR2DeathOverlapTest.cpp#L42)） | 自 `S28AReg` 拆出；决斗内非终局死亡不向死人重开、紧预算 `BudgetExceeded` 无残留、重叠两刀独立转移链 `1→3` 单底牌一次弃置、B76 中止第 2 刀、B289 单目标三态与真人终局优先；**补 `R2-01C` 反击回窗补刀及 `L04` 求药中断重签双拒旧求药号/子号** | **等价（已闭合）** |
| 153 | S28AR3 L423 | `HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132`（[S28AR3 L287](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp#L287)） | 追杀命中与被闪、`K19` 重叠首刀追击父底牌留结算区直至第 2 刀、`K20` 反击杀归属者 B76/B132 自动移交 Start 清到期（**补同轮不跳轮与无末奖摸牌**）、**补 `K21` 反击追杀子链无故障恢复外层并重签**、B289 自减四案与目标受伤技归属 | **等价（已闭合）** |
| 154 | S28AR3 L184 | `HeroKill.S28A.ReviewR3.NestedDyingTerminalAndAfterDamageCounter`（[S28AR3 L41](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp#L41)） | 反击致终局与命中/闪避、`K16/K18` 嵌套濒死致真人终局（**补双方 `bAlive==false` 与无濒死求药**）、求药前/中区分、**B248～251 反击命中+被闪双支**恢复席 `2` 原受伤技重签拒旧号并补刀、**补场景 14 致命反击桃救回恢复席 `2` 受伤技** | **等价（已闭合）** |
| 155 | S28BPay L426 | `HeroKill.S28B.Observer.PindianGongxinHarvestSheshen`（[S28BPay L355](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L355)） | 拼点封存全席防泄密与共同揭示、**补攻心猜测前后全部 3 观察者零暗手泄密与揭示一致**、**补舍身私密暂存及分配后全部 3 观察者零泄密与仅发动者可见请求且不经发动者手牌**、五谷公开池逐席一致零暗手泄密 | **等价（已闭合）** |
| 156 | S28BPay L258 | `HeroKill.S28B.Payment.UnifiedResponseAndSimulatedPay`（[S28BPay L42](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L42)） | 进攻马模拟支付距离 `1→2`、实装武器支付失距拒绝（**补三随机流不变**、零移牌零扣次、保留重试命中）、博浪锤禁弃自身拒绝保留重试、单牌+数组双重声明拒绝与原生数组拒绝均保号零移牌、单底牌适配成功 | **等价（已闭合）** |
| 158 | S28BRev L225 | `HeroKill.S28B.Review.PaymentSimulatedTally`（[S28BRev L40](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L40)） | 武器射程模拟 `3→1`；虎符首杀计次 `1` → 保留虎符预检通过 → 模拟移出唯一虎符预检与提交双拒（零移牌、次数保持 `1`）→ 保留虎符真实再杀命中共扣 2 血与守恒 | **等价（已闭合）** |
| 160 | S28BRev L265 | `HeroKill.S28B.Review.UnifiedResponseWindows`（[S28BRev L86](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L86)） | 双闪杀拒他人牌、拒非防御用途（`SpecialGongxin`）转化、拒无防具零底牌均保 `Seq1` 零移牌；第一闪后开第二闪 `Seq2 > Seq1`、**补拒绝重投旧号 `Seq1`**、**补两张不同闪实体均入弃堆**且双闪免伤 | **等价（已闭合）** |
| 162 | S28BR2 L289 | `HeroKill.S28B.ReviewR2.FarewellTerminalAndSheshenRecycle`（[S28BR2 L117](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L117)） | 舍身越界分配保号零移牌、真人诀别终局保牌零 `L10` 栈空、鸩杀在自救回至 `0` 血后仍拒转化药（**补保号保手牌**）并以原生药即死、跨回收 `D07>=1` 舍身摸满 2 张不经手零 `M07` 且 `H11 != H07` | **等价（已闭合）** |
| 163 | S28BR2 L226 | `HeroKill.S28B.ReviewR2.ResponseArmorConvertDuel`（[S28BR2 L41](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L41)） | 防具与转化互斥保号拒、合法防具零底牌判红 `J04==1` 免伤、手牌转化防闪产 `C05+C07==2`、决斗拒错用途摸牌转化保号、芦叶枪双底牌转化决斗杀成功且不占主动次数 | **等价（已闭合）** |
| 164 | S28BR3 L223 | `HeroKill.S28B.ReviewR3.ArmorFailAndConvertColor`（[S28BR3 L41](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L41)） | 防具判黑失败恢复 `StrikeDodge` 放弃扣 1 血；同次禁二次发动防具、红桃底牌拒黑闪转化保号零移牌 `J04==1`、同号改交黑牌成功免伤（红留手黑入弃堆 `C07==1`） | **等价（已闭合）** |
| 165 | S28BR3 L268 | `HeroKill.S28B.ReviewR3.SheshenExhaustedNoFault`（[S28BR3 L95](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L95)） | 零授权上限拒绝（零移牌无挂起无故障）、超授权上限 `3>2` 拒绝；有效上限 `2` 覆盖 `Available=0/1/2`：双空零挂起零洗牌零故障 `S16==S17==0`、部分与足量按实得张数私密分配守恒 | **等价（已闭合）** |
| 166 | S28BR3 L293 | `HeroKill.S28B.ReviewR3.YuRenWolfMiaojiPayHp`（[S28BR3 L189](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L189)） | `PayHp(H12)`/`LoseHp(H11)`/`Damage(H07)` 三分类且**补付血/流失不进伤后 `H08==H09==0`**；驭人弃空强运摸 2 与排除原因不复触；原生(`C03` +1)/转化(`C07` +0)/仿用(`C08` +1) 三类妙计对照（狼牙末手锁多目标与强运续闪见 `S28BR2 L219`） | **等价（已闭合）** |
| 167 | S28BR4 L216 | `HeroKill.S28B.ReviewR4.ArmorIndependentDodgeOpportunity`（[S28BR4 L40](../Source/HeroKillTests/Private/HeroKillS28BRound4FixesTest.cpp#L40)） | 单次黑判失败禁重判后可交手闪免伤；双闪局红判成功再判 / 黑判失败交手闪后第二机会重开，**补两请求号 `SecondSeq > FirstSeq`**、**补两张翻牌均离摸牌堆入弃堆**且 `J04==2` 守恒 | **等价（已闭合）** |
| 168 | S28BR4 L268 | `HeroKill.S28B.ReviewR4.PayHpMiaojiImitateSettlement`（[S28BR4 L93](../Source/HeroKillTests/Private/HeroKillS28BRound4FixesTest.cpp#L93)） | 转化无中生有净增 1、2 血可付 1 血拒付保 1 血；妙计仅归使用者（**补核牌顶实体入手**）他席不摸、无记录仿用拒零移牌（**补 `Used==0`**）、合法仿用实付入弃堆产 `C08` 触发妙计、限次 1 二次拒（**补 `Used==1`**） | **等价（已闭合）** |
| 169 | S28BR5 L266 | `HeroKill.S28B.ReviewR5.ImitateRecordParamsAndNullify`（[S28BR5 L15](../Source/HeroKillTests/Private/HeroKillS28BRound5FixesTest.cpp#L15)） | 篡改固定参数拒；杀/桃/延时/装备/跨回合五项均阻断回溯仿用零移牌（**补 `Used==0` 与 `AI` 流不变**）；**补抵消询问前妙计已触发（持平）、原牌被抵消仍可仿用且触发妙计、转化锦囊询问前不触发妙计** | **等价（已闭合）** |
| 171 | S28BR7 L315 | `HeroKill.S28B.ReviewR7.DelayedRecordExtendedMiaojiAndImitateTarget`（[S28BR7 L124](../Source/HeroKillTests/Private/HeroKillS28BRound7FixesTest.cpp#L124)） | 通用 `CARD_TRICK` 无唯一映射拒、自用无中生有仿用错指席 `1` 拒零移牌零扣次、延时画地不触发妙计且覆盖主动记录阻断回溯仿用；原生过拆/决斗/借刀/五谷询问前均触发妙计补摸 1 张 | **等价（已闭合）** |
| 172 | S28BR7 L191 | `HeroKill.S28B.ReviewR7.NullifySourceGuardAndNonTrickActiveRecord`（[S28BR7 L41](../Source/HeroKillTests/Private/HeroKillS28BRound7FixesTest.cpp#L41)） | 无懈窗拒非无懈牌与无来源伪造 `Convert` 保号零移牌（**补原无懈仍在手**）；同号原生无懈（**补入弃堆**）触发响应方妙计且不覆盖席 `0` 主动记录（席 `0` 仍可仿用）；主动杀与主动药分局覆盖记录均阻断回溯仿用零移牌零扣次 | **等价（已闭合）** |

#### 3. 第 5 批五项门禁最终核验

| 门禁 | 实际结果 |
| --- | --- |
| UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145） |
| 第 5 批扩大定向回归（`RunHeadlessTests.bat`） | 退出码 `0`：**[160/160](../AutomationReports/Run_20261229_144753_3bb2bd/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中（覆盖 `S28A` + `S28B` + `S28C08` + `S28C09` + `S28C10` + `M5` + `HK008`） |
| 静态红线（`StaticGuard.bat`） | 退出码 `0`：`[静态红线] 扫描 283 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。` / `[静态红线] ERROR 0 / WARN 0 / INFO 13` |
| `Kernel/` 物理行数（严格 `< 800`） | 全部 76 文件均严格 `< 800` 行：`HKStrikeResolve.cpp` **790**、`HKBattleFlowKernel.h` **789**、`HKKernelWritePoints.cpp` **780**、`HKDelayedFlow.cpp` **779**、`HKBattleFlowKernel.cpp` **776**（本批零生产代码改动） |
| Diff 检查 | `git diff --check` 退出码 `0`、`git diff --cached --check` 退出码 `0`（未暂存、未提交、未回滚既有改动） |

> **本批测试文件行数**：`S28AReg=806`（已拆出 `151`）、`S28AR2Death=316`、`S28AR3=535`、`S28BPay=514`、`S28BRev=420`、`S28BR2=364`、`S28BR3=299`、`S28BR4=177`、`S28BR5=161`、`S28BR7=224`，全部远低于 900/1000 行预警线。
> **第 5 批送审状态**：已于 2026-12-29 通过独立 L2 第 5 批阶段复核（独立全量 `503/503`，累计 75/76 项），获批进入第 6 批。

### 第 6 批完成记录（6A 原例 `69` 恢复原 PCG 驱动与全层非顶层帧快照 + 6B 固定策略 Pair 逐种子对账与扩展动作池｜`READY_FOR_REVIEW`）

- **授权范围与边界**：严格执行 `.claude/Plan.md` Step M6 第 6 轮第 6 批。**未在隔离副本拆旧**（保留 64 个旧核文件、`HeroKillTests.Build.cs` `bUseUnity = false;` 与全部既有 Pair 探针）；未跨批进入第 7 批（P02/目录符号）或 `29A`、未回滚工作树、未 `git commit`、未写入 `APPROVED`。
- **关键报告路径**：
  - 主树全量无头回归：**[503/503 全绿](../AutomationReports/Run_20261229_151252_039e39/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中；此前初跑定向 [9/9](../AutomationReports/Run_20261229_150336_a1622b/index.json) 亦全绿）；
  - 隔离副本第 6 批与全部 8 项 Pair 探针（含修前失败与修后全通证据）：
    - 修前发现空三区真差异报告：[Run_20261229_151049_593437](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_151049_593437/index.json)（实锤 `CARD_DEMO_STEAL_ONE` 与 `CARD_DEMO_DISCARD_ONE` 2 处 `OldOk=0 / NewOk=1`）；
    - 修后全通报告：**[17/17 全绿](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_151222_f23e38/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中，含全部 8 项 `HeroKill.M6.Pair.*`）。

#### 1. 生产代码最小改动、职责拆分与行数余量保障

| 文件 | 行数变化 | 改动与隔离说明 |
| --- | --- | --- |
| [HKWindowScheduler.h](../Source/HeroKillCore/Public/Kernel/HKWindowScheduler.h) | +3 | 新增只读 getter：`GetOpportunityStates()`、`GetCancelledOptionalSeats()`、`GetResolvedOrderGroups()`，供全层快照只读导出监听队列状态。 |
| [HKBattleFlowDiagnostics.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp) | 367 → 581 | 在 `#if WITH_DEV_AUTOMATION_TESTS` 下实现全层 12 类帧（含非顶层帧）的只读 `TestOnly_GetFrameStackSnapshot()`，导出公共帧头及各帧类型实际业务游标、已付底牌/费用、等待状态、子结果与监听队列状态（`OpportunityKey=Status`）。 |
| [HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp) | 399 → 387 | 迁出旧简版 `TestOnly_GetFrameStackSnapshot()`（零重复定义）。 |
| [HKTrickFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp) | 699 → 717 | **扩展动作池抓出的真实生产漏洞治本修复**：为 `NormalDiscardOrSteal`（过拆/顺牵）补齐写前校验——目标手牌、装备、判定三区均为空时显式拒绝（`目标手牌区、装备区与判定区均为空，无法选牌`），与旧核 `HeroKillCardPlayDispatcher.cpp:333` 及同文件 `PeachGarden` 全满血拦截对称。 |
| `HKBattleFlowKernel.h` / `HKBattleFlowKernel.cpp` | **789 / 776（零改动）** | 严格未塞入任何辅助实现，保留原有余量。 |
| [HeroKillS19BFuzzSupport.h](../Source/HeroKillTests/Private/HeroKillS19BFuzzSupport.h) / [HeroKillS19BFuzzTest.cpp](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp) | 527 / 764 | 提前按职责拆分共用驱动辅助、观察量映射与演示牌统一出牌入口（双树共享），远离 1000 行预警线。 |
| 隔离副本 `HeroKillM6PairProbe.cpp` / `HeroKillM6PairDiffProbe.cpp` / `HeroKillM6PairExtProbe.cpp` | 587 / 741 / 323 | 将 `SeededTurns` 与新增 `OriginalFuzzDiff` 拆至 `HeroKillM6PairDiffProbe.cpp`，将 `ExtendedActions` 拆至 `HeroKillM6PairExtProbe.cpp`，原 `HeroKillM6PairProbe.cpp` 由 867 行回落至 587 行。 |

- **同步范围**：主树共 50 份候选共用文件已同步至保留旧核的隔离副本（含本批 `HKTrickFlow.cpp` 治本修复），`HeroKillTests.Build.cs`（`bUseUnity = false;`）与 64 个旧核文件完好保留。

#### 2. 6A 原例 `69` 观察量映射与废弃旧字段说明（对照 `21ded6f` L110～165）

| 原观察量（`21ded6f`） | 新内核映射 / 处置说明 |
| --- | --- |
| `SeatHp / bAlive / CompletedTurnCount / PerTurnCounter` | `FindPlayer(s)` 直接对应。 |
| `SeatStatuses`（原 `Player.OngoingStatuses`） | 迁移为 `K.GetActiveTurnStatuses()`（统一回合状态数组，含 `StatusId/OwnerSeat/AnchorSeat/bClearAtTurnEnd/bExpireOnAnchorTurnArrive/bPersistAcrossTurns`）。 |
| `ActiveSeat / Phase / Outcome / RoundCount / CompletedRounds` | `GetTurnOwnerSeat / GetPhase / GetOutcome / GetRoundNumber / GetCompletedRounds`。 |
| `bInternalFaulted`（原独立布尔） | **已合并**：统一为 `Outcome == EHKBattleOutcome::Faulted`，并附 `Diagnostic.Code` 与 `Diagnostic.Reason`。 |
| `OperationEventCount`（原独立根计数） | **已废弃**：改以 `PublishedFacts.Num()`、`NextEventId`、`Budget.ActiveRootEventId` 与 `Budget.UsedCount` 联合观测。 |
| `bOperationActive` | 映射为 `FrameStackDepth > 0 || HasOpenRequest() || TestOnly_HasPendingContinuations()`。 |
| `PostDamageCount`（原 `GetPostDamageDispatchCount`） | **已废弃**：映射为 `CountFactsByMoment(H07 + H08 + H09)`。 |
| `DeathAssignCount`（原 `GetDeathOutcomeAssignmentCount`） | **已废弃**：映射为 `CountFactsByMoment(G08)` 与 `L09`。 |
| `bDying`（原 `IsDying`） | **已废弃**：映射为帧栈含 `DyingRescue` 或 `OpenFlowRequestKind == DyingRescue`。 |
| `bSkipPlay`（原全局单布尔 `ShouldSkipPlayThisTurn`） | **已废弃**：演进为按席 `IsPhaseScheduledToSkip(Seat, Play)` 与 `IsFullTurnScheduledToSkip(Seat)`。 |
| `InputHistoryCount`（原全局 `InputHistory.Num()`） | 映射为当前根作用域 `Diagnostic.InputSequence.Num()`，配合单调序号 `NextRequestSeq / NextCommitSeq` 与 `ExecutionLog.Num()`。 |
| `EventFrames`（`EventId:Parent:ResumeCursor:bSuspended`） | 映射为 `TestOnly_GetFrameStackSnapshot()` 全层 12 类帧（含非顶层帧）完整业务状态与 `FHKWindowScheduler` 监听队列状态。 |
| `OpenAllowedActions / OpenTargetSeat` | **已废弃**：替代为强类型 `OpenFlowRequestKind + bCanDecline + Options(OpaqueToken, Zone, bPublicCard, PublicEntityCardId, PublicLabel, OptionKey)`。 |
| 全牌区与三随机流 | 摸/弃/结算/移出/手/装/判七大区域完整序列与 `Shuffle / Skill / AI` 三流消费步数全保留，驱动 PCG 流号 `199` 抽数另行单列。 |

#### 3. 6A 实测结果（同核双跑确定性 + 隔离副本双核逐步差分 + 保留独立组）

| 用例与精确 `RunTest` 行号 | 实测结论与关键数据 |
| --- | --- |
| 原例 `69` 主树 `HeroKill.S19B.Fuzz.RandomActionsInvariant`（[S19BFuzz L624](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L624)） | **`Orig69-PCG199`**（严格复现 `21ded6f` 双席快照、基种子 `{20261213, 20261214, 20261215}` 各 10 局、流号 `199`、30% 非法探针、75% 出牌、随机起点环扫整手、A 组 20 局 `MaxRounds=12` 零截断、B 组 10 局 `Snapshot.MaxRounds`、500 步封顶）：**`Normal=29, Trunc=1(A=0,B=1), Budget=0, Fault=0`**；`Rng(Driver=11265, Shuffle=1889, Skill=0, AI=0)`；`Probes(Legal=5338, Stale=243, WrongSeat=1962, WrongEnd=1762, PendingPlay=150, PostOut=29, NonTopRestore=325)`（**325 次非顶层帧拒绝后紧接合法响应恢复校验全过**）；`Hits(Equip=74, Rem=32, Death=24, Skip=31, Judge=112, Recov=65, Nested=1096)`；**30 局同核双跑（动作/全层快照/驱动抽数/三流/结局/步数）100% 一致**。<br>**`MultiSeat-30`**（保留独立多席 30 局）：**`Normal=30, Trunc=0(A=0,B=0), Budget=0, Fault=0`**；`Hits(Death=39, Skip=25, Multi=35, Nested=508, Empty=21, Judge=210, Recov=64)`，30 局复跑 100% 一致。 |
| 综合 20 局 `HeroKill.M6.Fuzz.MultiMechanismAndDeterministicReplay`（[M6Scale L359](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L359)） | 完整保留独立结果：**`Finished=20, Deaths=43, EmptyHands=47, Judgments=219, ThunderPasses=115, SkipPhases=45, Recoveries=36`**。 |
| 隔离双核逐步差分 `HeroKill.M6.Pair.OriginalFuzzDiff`（`HeroKillM6PairDiffProbe.cpp:490`） | 分别独立驱动旧核与新核（相同种子与流号 `199` PCG）：**30/30 局首个分歧均精确落在 `B310/M4` 单侧空无懈反制窗差异**（18 局 `OpenRequestKind_NullifyVsOther`：旧核出过拆/顺牵直接弹盲选、新核先开 `NullifyRespond`；12 局 `OpenRequestPresence`：旧核出无中/延时直过、新核先开 `NullifyRespond`）；之后因 `DriverRng` 步数错位派生出后续不同轨迹（`ExactMatch=0, Diverged=30, SameOutcome=12, DiffOutcome=18`），双核均零故障、全过程守恒。 |

#### 4. 6B 固定策略 `SeededTurns` 30 局逐种子对账（15 次敌方救援 + 15 局终局差异 + 无重复并集闭合）

- **入口**：`HeroKill.M6.Pair.SeededTurns`（隔离 `HeroKillM6PairDiffProbe.cpp:253`）；统计：`Completed=30, Attack=759, Dodge=564, Nullify=522, Equip=60, Intent=759, Discard=450, EnemyRescue=15, TerminalDiff=15`；终局前 `DrawPile` 顺序比较与全部逐实体断言原样保留。
- **集合闭合断言**：全部 15 局终局差异均硬核通过 `New.Settlement.Num() == 1`、`Old.Discard` 与 `New.Discard ∪ DeadHand ∪ DeadEquip ∪ DeadJudgment ∪ New.Settlement` 两两互斥无重复且逐 ID 精确相等、`Old.Discard.Num() == New.Discard.Num() + DeadHand + DeadEquip + DeadJudgment + 1`、`Old.AliveJudge == New.AliveJudge`（均为 `[]`）且 `L11 == 0`。

| # | 种子（MatchSeed） | 救援步号 | 濒死→询问席（`Pass` / `B2`） | 终局步号 | 死亡席 | 旧/新弃堆 | `DeadHand / DeadEquip / DeadJudge / NewSettle` | `DiffIds`（规则 `B83`） |
| ---: | --- | ---: | --- | ---: | ---: | --- | --- | --- |
| 1 | `8709371129856055561` | 111 | 0 → 1 | 112 | 0 | 5 / 2 | `[19]` / `[24]` / `[]` / `[3]` | `[19,24,3]` |
| 2 | `6018027440410742222` | 184 | 0 → 1 | 185 | 0 | 16 / 13 | `[19]` / `[24]` / `[]` / `[3]` | `[19,24,3]` |
| 3 | `17418742259765398005` | 99 | 0 → 1 | 100 | 0 | 18 / 14 | `[22]` / `[24,23]` / `[]` / `[6]` | `[22,24,23,6]` |
| 4 | `4354685564954464628` | 105 | 0 → 1 | 106 | 0 | 3 / 0 | `[6]` / `[23]` / `[]` / `[2]` | `[6,23,2]` |
| 5 | `13064056694790406432` | 162 | 0 → 1 | 163 | 0 | 6 / 2 | `[19]` / `[24,23]` / `[]` / `[6]` | `[19,24,23,6]` |
| 6 | `11400714819309884746` | 280 | 0 → 1 | 281 | 0 | 18 / 15 | `[22]` / `[23]` / `[]` / `[1]` | `[22,23,1]` |
| 7 | `4354685564954464629` | 392 | 1 → 0 | 393 | 1 | 18 / 16 | `[17]` / `[]` / `[]` / `[2]` | `[17,2]` |
| 8 | `15755400384243981664` | 904 | 1 → 0 | 905 | 1 | 14 / 10 | `[1]` / `[24,23]` / `[]` / `[5]` | `[1,24,23,5]` |
| 9 | `8709371129856055563` | 128 | 1 → 0 | 129 | 1 | 11 / 9 | `[19]` / `[]` / `[]` / `[2]` | `[19,2]` |
| 10 | `1663341875500762422` | 500 | 1 → 0 | 501 | 1 | 7 / 4 | `[22]` / `[24]` / `[]` / `[3]` | `[22,24,3]` |
| 11 | `13064056694790406433` | 548 | 0 → 1 | 549 | 0 | 9 / 6 | `[20]` / `[23]` / `[]` / `[4]` | `[20,23,4]` |
| 12 | `6018027440410742220` | 128 | 0 → 1 | 129 | 0 | 7 / 5 | `[20]` / `[]` / `[]` / `[4]` | `[20,4]` |
| 13 | `17418742259765398007` | 134 | 0 → 1 | 135 | 0 | 12 / 9 | `[1]` / `[24]` / `[]` / `[3]` | `[1,24,3]` |
| 14 | `10372713005345109474` | 500 | 1 → 0 | 501 | 1 | 8 / 5 | `[21]` / `[23]` / `[]` / `[2]` | `[21,23,2]` |
| 15 | `3326683750990737805` | 247 | 1 → 0 | 248 | 1 | 3 / 0 | `[6]` / `[23]` / `[]` / `[1]` | `[6,23,1]` |

#### 5. 6B 扩展动作池对照（覆盖过拆、顺牵、延时、判定摸牌 + `011-R2-N2` 泛化闭合）

- **入口**：`HeroKill.M6.Pair.ExtendedActions`（隔离 `HeroKillM6PairExtProbe.cpp:136`）。
- **修前发现真实漏洞**（报告 `Run_20261229_151049_593437`）：
  - `Seed=6018027440410742073 Step=55 Card=CARD_DEMO_STEAL_ONE`：`OldOk=0(目标手牌区、装备区与判定区均为空，无法选牌) NewOk=1() Target(0): H=0 E=0 J=0`；
  - `Seed=3326683750990737784 Step=123 Card=CARD_DEMO_DISCARD_ONE`：`OldOk=0(目标手牌区、装备区与判定区均为空，无法选牌) NewOk=1() Target(0): H=0 E=0 J=0`。
- **修后全通结果**（报告 `Run_20261229_151222_f23e38`）：在 `HKTrickFlow.cpp` 补齐三区全空写前拦截并同步双树后，**`Discard=40, Steal=37, Delay=20, JudgeDraw=20, NullifyFlushed=255, TerminalChecked=12, DeadJudgeNonEmpty=2, UnexplainedDiff=0`**；全部 12 局（含 2 局死亡席判定区非空：`Seed=17418742259765397762` 与 `Seed=14727398570311712077` 的 `DeadJudge=[21(CARD_DEMO_DELAY_SKIP)]`）均通过按 `011-R2-N2` 泛化的 `+ New.Settlement.Num()` 无重复并集闭合断言。
- **其余 5 项既有 Pair 探针精确 `RunTest` 行号**（隔离 `HeroKillM6PairProbe.cpp`）：`Strike`（L144）、`Equipment`（L231）、`Performance`（L283）、`DemoCards`（L346）、`Rescue`（L517），全部 5/5 通过。

#### 6. 第 6 批五项门禁最终核验

| 门禁 | 实际结果 |
| --- | --- |
| 主树 UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`） |
| 隔离副本 UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，未拆旧核） |
| 主树全量无头回归（`RunHeadlessTests.bat`） | 退出码 `0`：**[503/503](../AutomationReports/Run_20261229_151252_039e39/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中 |
| 隔离副本第 6 批与全部 Pair 探针 | 退出码 `0`：**[17/17](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_151222_f23e38/index.json)**（含全部 8 项 `Pair.*`） |
| 静态红线（`StaticGuard.bat`） | 退出码 `0`：`扫描 284 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。` / **`ERROR 0 / WARN 0 / INFO 13`** |
| `Kernel/` 物理行数（严格 `< 800`） | 全部 76 文件均严格 `< 800` 行：`HKStrikeResolve.cpp` **790**、`HKBattleFlowKernel.h` **789**、`HKDelayedFlow.cpp` **779**、`HKBattleFlowKernel.cpp` **776**、`HKKernelWritePoints.cpp` **772**、`HKCardMoveWritePoint.cpp` **768**、`HKTrickResolve.cpp` **762**、`HKTrickFlow.cpp` **717** |
| Diff 检查 | `git diff --check` 退出码 `0`、`git diff --cached --check` 退出码 `0`（未暂存、未提交、未回滚既有改动） |

> **第 6 批送审状态**：已于 2026-12-29 通过独立 L2 第 6 批阶段复核（独立主树 `503/503`、隔离双核 `10/10`），准予进入第 7 批；本轮已顺手修正上文两处数字偏差（`HeroKillS19BFuzzSupport.h` 527 / `HeroKillS19BFuzzTest.cpp` 764；`OriginalFuzzDiff` 细分 `18 + 12`）。

### 第 7 批完成记录（7A 共用生产写点与 164 目录符号对齐 + 7B 矩阵/06.02/05.28/07.10/M1～M3 同局闭环｜`READY_FOR_REVIEW`）

- **授权范围与边界**：严格执行 `.claude/Plan.md` Step M6 第 6 轮【第 7 批（7A + 7B）】。严守 `011-R2-N1`（稳定窗口/候选锚点防重键，禁止耦合 `LoadoutRollCount`）、严守 `Kernel/` 全部文件严格 `< 800` 行与 `StaticGuard` 零错零警；未跨批进入第 8 批、未在隔离副本拆旧（保留 64 旧核与 3 份 Pair 探针）、未触碰 `29A`、未提交 Git、未写入 `APPROVED`。
- **关键报告路径**：
  - 主树全量无头回归：**[508/508 全绿](../AutomationReports/Run_20261229_160118_ac8a67/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中；含全部 503 项既有回归 + 新增 5 项 `HeroKill.M6.Batch7.*` + 扩展后的 `SameMatchM1ToM3Closure` / `05.28`）；
  - 隔离副本双核回查回归：**[17/17 全绿](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_160636_894e06/index.json)**（全部 8 项 `Pair.*` + `S19B.Fuzz` + `M6.Fuzz` + 5 项 `M6.Batch7.*` + 2 项 `M6.UnifiedState.*`，0 失败 / 0 警告 / 0 漏跑 / 0 进行中）；
  - 277 份双树共用 `Source/` 文件 SHA-256 **零失配（0 mismatch）**。

#### 1. 7A 独立审计记录写点、P02 稳定锚点与 164 目录符号对齐

- **独立只读审计记录机制（零污染 `PublishedFacts`、零推进业务序号、零触发监听、零消耗预算）**：
  - 新增独立编译单元 [HKBattleFlowAuditRecords.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuditRecords.cpp)（**336 行**），在 `FHKBattleFlowKernel` 中维护独立的 `AuditRecords`（经 `FHKAtomicFactBuilder::TryBuildBusinessFact` 严格冻结且防自指）与 `NextAuditFactId`，提供 `GetAuditRecords()` / `CountAuditRecordsByMoment()`；
  - 回归验证发现若混入业务 `PublishedFacts` 会破坏既有 `KA06`（独立根事件号序列）与 `KA09`（写前预算拒绝时 `PublishedFacts == 0`）；迁入独立 `AuditRecords` 后，全部 503 项既有回归零回归全绿。
- **改动文件与物理行数核查（`Kernel/` 全 77 文件严格 `< 800` 行）**：

| 文件 | 物理行数（`splitlines`） | 职责与红线保障 |
| --- | ---: | --- |
| [HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) | **798**（+9） | 仅增 `GetAuditRecords` / `CountAuditRecordsByMoment`、`RecordRequestMoment` / `RecordControlMoment` / `RecordLoadoutConfirmOutcome` 声明及防重/容器成员，严格 `< 800`。 |
| [HKBattleFlowKernel.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) | **787**（+11） | 仅在 `OpenFlowRequest`（`S10`）、`SubmitDecision`（`S11` Accept/Decline/Cancel）、`PushFrame`（`Q02`）、`Advance` 出栈（`Q03`）与根完成（`Q04`）、`AbortAllFramesForTerminal`（`S11 AbortedTerminal`）及 `SealFault` 清栈前（`S11 AbortedFault` + `Q05`）各加 1 行记录调用。 |
| [HKBattleFlowAuditRecords.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuditRecords.cpp) | **336**（新增） | 实现 `S10/S11`（涉暗手牌脱敏掩码）、`Q01～05` 与 `P02`（放弃/支付取消/条件跳过/失效）共用写点，并在卸印后 `SyncLoadoutListeners` 移除监听时补记 `P02 Invalidated`。 |
| [HKProbabilityRuntime.h](../Source/HeroKillCore/Public/Kernel/HKProbabilityRuntime.h) / [HKProbabilityRuntime.cpp](../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp) | **219 / 480** | 新增 `MakeStableLoadoutOpportunityKey`（严格遵守 `011-R2-N1`，锚定 `WindowEventId + SourceInstanceId + SourceGeneration + HandlerIndex + FactId`）与纯记账方法 `RecordOpportunitySkipOrDecline`（零抽样、零额度扣减、幂等防重）。 |
| [HKBattleFlowWindowStep.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp) | **500**（+9） | 在合法放弃/支付取消清候选前调 `RecordLoadoutConfirmOutcome`；在来源失效/目标全失/评估跳过分支补记 `P02 Invalidated` 与 `S11 Invalidated`。 |
| [HKLoadoutFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp) | **744**（+2） | `ExecuteLockedLoadoutSkill` 改用 `MakeStableLoadoutOpportunityKey`，彻底解除与 `LoadoutRollCount` 的耦合。 |
| [HKBattleFlowTurns.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp) | **736**（+1） | 在 `BeginFreshRootScope` 预算预留成功后记 `Q01`。 |
| [HKAtomicCatalog.cpp](../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp) | **480** | 全部 **164 项** `WritePointOwner` 对齐为统一内核与底座真实生产符号（**58** 个唯一真实符号经脚本校验 0 缺失），全面替换 `FHKCombatKernel::*`、`FHKTurnPhaseKernel::*`、`HKTurnPhaseFrames::*` 与源码不存在的占位符；`L12`（复活）与 `H16`（上限变化）保留 `FixtureOnly` 并标注 `Fixture`。 |

#### 2. 7A/7B 新增与补强测试台账（精确 `RunTest` 行号经脚本 `ReadAllLines` 核验）

| 用例名 | 精确 `RunTest` 位置 | 核心核验内容 | 判定 |
| --- | --- | --- | --- |
| `HeroKill.M6.Batch7.CatalogWritePointsAligned` | [Batch7 L114](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L114) | 164 项全非空、零旧核符号/零占位符、`L12`/`H16` 注明 `Fixture`、`S10/S11/P02/Q01/Q05` 归属精准匹配。 | **通过** |
| `HeroKill.M6.Batch7.P02DeclineCancelSkipPreviewAndStorage` | [Batch7 L159](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L159) | 单项放弃续问次项（`PlayerDeclines=1`, `NaturalJudgments=0`, 零技能流）；支付取消连带关闭本人剩余可选项仅计本人 1 次 `PlayerDeclined`（`S11 Cancel=1`）且**强制项/他席/次轮新机会照常**；挂起卸印失效记 `P02/S11 Invalidated` 且零 `PlayerDeclined`；**真实 `ConditionSkipped` 漏斗与 `P02`、无关印（`HookKind::None`）与被封锁来源（`bDisabled`）对照**；预览零记录零抽样；错号保原问零 `P02`；精确 8 段稳定锚点键实调 `RecordOpportunitySkipOrDecline`/`EvaluateHookBatch` 幂等防重；经正式 `FHeroKillProgressionService::SettleAndRecordBattleOutcome` 落库 `SkillStatistics` 并关库冷读核平两行。 | **通过** |
| `HeroKill.M6.Batch7.S10S11AndQ01To05Lifecycle` | [Batch7 L563](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L563) | `S10` 请求打开、错号零 `S11`、2 血首刀正常 `S11 Decline`/`Q02`/`Q03`/`Q04`、次刀濒死终局中断 `G07==G08==1`；**同实例重开第二局 `AuditRecords` 零残留且首条 `S11`/`Q04`/`FactId=1` 正常记录**；另局注入续体故障核 `Q05==1` 与清栈前诊断保留且停止推进。 | **通过** |
| `HeroKill.M6.Batch7.Row0602EmptyHandAndDuelDuplicateRetry` | [Batch7 L654](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L654) | **06.02**：两底牌转化杀恰好清空席 0 手牌（`C03==1, C07==1, M07==1`, 结算区恰存 2 实体无半笔插入, 守恒）；决斗响应重复底牌拒保原 `RequestSeq`、零移牌、零技能流、零 `C05`，原号合法双底重提成功且守恒。 | **通过** |
| `HeroKill.M6.Batch7.Row0528RealWaitExtraAdvanceAndReplayDedup` | [Batch7 L764](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L764) | **05.28 业务链**：统一内核两次真实等待期额外 `Advance()` 返回 `WaitingInput`、零移牌零预算增量，终态/三流/预算/事实数与连续提交逐字一致；**共用防重**：发起真实杀产出当前根 `M02` 事实并硬断言非空，实跑同事实重投幂等（含 `FactReplaySkipped` 日志与零副作用）及同号异载荷拒绝（零副作用）。 | **通过** |
| `HeroKill.S28C05.05_28.ManualWaitsVsContinuousInputTraceEquivalent` | [S28C05B L525](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L525) | 受控核先断言开局、根提交成功、**两次真实等待（`WaitCount == 2`）**与各次 `SubmitDecision` 成功，再核额外推进轨迹一致。 | **通过** |
| `HeroKill.M6.UnifiedState.SameMatchM1ToM3Closure` | [M6Unified L618](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L618) | **07.10 + M1～M3 同实例**：同一 `FHKBattleFlowKernel` 实例给被跳席本人（席 1）放画地，T08 跳过席 1 核 `T10==1`、到期清理、绑定与实体原位保留、零提前翻牌（`J04==0`）；**延长同局至席 1 再次轮到**（`MaxRounds=3`），核无懈询问与放弃、真实翻牌（`J04==1`）、画地离区入弃堆、跳出牌阶段（`T07==1`）及终局 `EnemyWin` 守恒。 | **通过** |

- **双核回查明细（隔离副本 `Run_20261229_160636_894e06`）**：因改动共用生产入口，已完成双核 17/17 回查，结果与第 6 批基线完全一致——`ExtendedActions`（`Discard=40 Steal=37 Delay=20 JudgeDraw=20 NullifyFlushed=255 TerminalChecked=12 DeadJudgeNonEmpty=2 UnexplainedDiff=0`）、`SeededTurns`（`Completed=30 EnemyRescue=15 TerminalDiff=15`）、`OriginalFuzzDiff`（30/30 首个分歧全落 `B310/M4`：`18 NullifyVsOther + 12 Presence`，0 需核查）。
- **环境备注（非业务改动）**：隔离副本首次编译期间因 UE 引擎共享生成文件 `Module.VulkanRHI.1.cpp.obj`（2026-12-22）与 `.2/.3/.4`（2026-12-29 UBT 重排）时间戳错位触发 `UnrealEditor-VulkanRHI.dll` 链接报错（当时全部 92 个 HeroKill 动作已编译链接成功）；仅刷新该生成文件 `Module.VulkanRHI.1.cpp` 时间戳触发正常重编后，隔离副本完整编译 5/5 退出码 `0`（**未修改任何引擎源码**）。

#### 3. 第 7 批五项门禁最终核验

| 门禁 | 实际结果 |
| --- | --- |
| 主树 UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`） |
| 隔离副本 UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，保留 64 旧核与 3 份 Pair 探针未拆旧） |
| 主树全量无头回归（`RunHeadlessTests.bat`） | 退出码 `0`：**[508/508](../AutomationReports/Run_20261229_160118_ac8a67/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中 |
| 隔离副本双核回查回归 | 退出码 `0`：**[17/17](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_160636_894e06/index.json)**（含全部 8 项 `Pair.*` + `S19B.Fuzz` + `M6.Fuzz` + `Batch7` + `UnifiedState`） |
| 静态红线（`StaticGuard.bat`） | 退出码 `0`：`扫描 286 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。` / **`ERROR 0 / WARN 0 / INFO 13`** |
| `Kernel/` 物理行数（严格 `< 800`） | 全部 **77** 文件均严格 `< 800` 行：`HKBattleFlowKernel.h` **798**、`HKStrikeResolve.cpp` **790**、`HKBattleFlowKernel.cpp` **787**、`HKKernelWritePoints.cpp` **780**、`HKDelayedFlow.cpp` **779**、`HKCardMoveWritePoint.cpp` **768**、`HKTurnPhaseKernel.cpp` **767**、`HKTrickResolve.cpp` **762**、`HKBattleFlowAuditRecords.cpp` **336** |
| Diff 检查 | `git diff --check` 退出码 `0`、`git diff --cached --check` 退出码 `0`（未暂存、未提交、未回滚既有改动） |

> **第 7 批初送记录**：初送 `READY_FOR_REVIEW` 后经独立 L2 复核退回 3 项明确短补漏（`B7-R1-01 / 02 / 03`）及 3 处文档数字偏差，见下节短补漏记录。

### 第 7 批短补漏记录（`B7-R1-01 / 02 / 03`｜`READY_FOR_REVIEW`）

- **授权与边界**：仅修复独立 L2 复核第 7 批指出的 3 项明确短补漏与 3 处文档数字偏差；**未向 `HKBattleFlowKernel.h` 新增任何行（保持 `798` 行）**、未进入第 8 批或 `29A`、未在隔离副本拆旧（保留 `64` 旧核与 `3` 份 Pair 探针）、未提交 Git、未写入 `APPROVED`。
- **修复落点与物理行数**：
  1. **`B7-R1-01`（重开隔离漏清）**：[HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L449-L462)（`462` 行）`TryStart()` 提交段补齐 `LastCompletedRootEventId = 0ULL;`、`LastClosedRequestSeq = 0ULL;`、`AuditRecords.Reset();`、`NextAuditFactId = 1ULL;` 四项重置；在 [HeroKillM6Batch7AuditTest.cpp](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L563)（`865` 行）补同实例连开两局（`7010 -> 7012`），断言重开后 `AuditRecords.Num() == 0`、首条 `S11 == 1`、`Q04 == 1`、`FactId == 1` 且全量归属 `BattleId == 7012`。
  2. **`B7-R1-02`（`ConditionSkipped` 死代码矛盾 + `P02` 缺漏正反例）**：在 [HKProbabilityRuntime.h](../Source/HeroKillCore/Public/Kernel/HKProbabilityRuntime.h#L75)（`220` 行）增 `bConditionFailed = false`、在 [HKProbabilityRuntime.cpp](../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L63-L67)（`485` 行）`CheckEligibility` 拦截 `Ctx.bConditionFailed`（仅在 `!bIsPreviewOnly && bActive && !bDisabled && HookKind != None` 时记入 `ConditionSkipped`）、在 [HKBattleFlowAuditRecords.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuditRecords.cpp#L257-L268)（`339` 行）严格拆开 `bSourceActive`/`bSourceDisabled` 与 `bConditionFailed`，消除 `ConditionSkipped` 死代码；在 [HeroKillM6Batch7AuditTest.cpp](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L159) 补齐：(a) 支付取消时强制项 `SK_B7_MAND` 照常摸 1 结算 `S07`、他席 `SK_B7_S1_OPT` 照常确认摸 1、次轮席 0 新机会照常重问；(b) 挂起期装入降额辅印 `SUP_B7_ZERO_LIMIT` 真实命中 `ConditionSkipped`（漏斗 `TotalEvents=1, ConditionMet=0, NaturalJudgments=0, PlayerDeclines=0` 与 `P02 ConditionSkipped == 1`），并补无关印（`HookKind::None`）与被封锁来源（`bDisabled`）对照；(c) 删除死变量 `DupSpec`，从 `Recs[0].JudgmentKey` 解析 8 段精确稳定锚点键实调 `RecordOpportunitySkipOrDecline` 与 `EvaluateHookBatch` 证明幂等防重零双计；(d) 改走正式生产结算入口 **`FHeroKillProgressionService::SettleAndRecordBattleOutcome`**（源码中 `SettleAndRecordBattleOutcome` 位于 `FHeroKillProgressionService`，构造持 `FHeroKillStorageService` 引用，声明于 `HeroKillProgressionService.h:222`、实现于 `HeroKillBattleSettlement.cpp:196`）写入 `FirstSkill` 与 `SecondSkill` 后关库冷读核平 `PlayerDeclined`（`1 / 0`）与 `EffectiveNaturalRolls`（`0 / 1`）。
  3. **`B7-R1-03`（未执行的 `if (Sample)` 死分支）**：在 [HeroKillM6Batch7AuditTest.cpp](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L764) 第 2 段先执行一次真实出杀（`TryBeginStrike`）产出当前根已派发的 `M02` 事实，将 `if (Sample)` 改为硬断言 `if (!TestNotNull(TEXT("当前根必须存在已派发 M02 事实"), Sample)) return false;`，实跑两条 `TestOnly_ReplayFact`（同事实幂等含 `FactReplaySkipped` 日志 + 同号异载荷拒绝）并双验零新增事实/零移牌/零预算/零帧栈/零技能流/保原请求号。
  4. **文档数字校正**：`HKAtomicCatalog.cpp` 唯一真实符号数为 **`58`** 个（修正原误写 `45`）；初送记录中 `Row0602`/`Row0528` 独审实测行为 `L395`/`L505`（原误写 `L388`/`L497`）、初稿 `Batch7` 行数为 `578`（原误写 `541`）；本次短补漏刷新后 `HeroKillM6Batch7AuditTest.cpp` 实测 **`865` 行**，上表全部 5 项 `RunTest` 行号已按脚本实测刷新（`L114 / L159 / L563 / L654 / L764`）。
- **短补漏最终双树门禁核验**：

| 门禁 | 实际结果 |
| --- | --- |
| 主树 UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`） |
| 隔离副本 UE 5.4.3 编译（`BuildEditor.bat`） | 退出码 `0`（0 错 0 警，保留 64 旧核与 3 份 Pair 探针未拆旧） |
| 主树全量无头回归（`RunHeadlessTests.bat`） | 退出码 `0`：**[508/508](../AutomationReports/Run_20261229_162500_588dd0/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中 |
| 隔离副本双核回查回归 | 退出码 `0`：**[17/17](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_162552_0bbe9d/index.json)**（`ExtendedActions` `Discard=40 Steal=37 Delay=20 JudgeDraw=20 NullifyFlushed=255 TerminalChecked=12 DeadJudgeNonEmpty=2 UnexplainedDiff=0`；`SeededTurns` `Completed=30 EnemyRescue=15 TerminalDiff=15`；`OriginalFuzzDiff` `ExactMatch=0 Diverged=30 SameOutcome=12 DiffOutcome=18`［`18 NullifyVsOther + 12 Presence`］） |
| 双树源码同步一致性 | `277` 份共用 `Source/` 文件 SHA-256 **0 失配**；隔离副本总计 `345` 份（含 `64` 旧核 + `3` Pair 探针 + 隔离 `HeroKillTests.Build.cs`） |
| 静态红线（`StaticGuard.bat`） | 退出码 `0`：`扫描 286 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。` / **`ERROR 0 / WARN 0 / INFO 13`** |
| `Kernel/` 物理行数（严格 `< 800`） | 全部 **77** 文件严格 `< 800` 行：`HKBattleFlowKernel.h` **`798`（零增行）**、`HKStrikeResolve.cpp` `790`、`HKBattleFlowKernel.cpp` `787`、`HKBattleFlowStartup.cpp` `462`、`HKBattleFlowAuditRecords.cpp` `339`、`HKProbabilityRuntime.h` `220`、`HKProbabilityRuntime.cpp` `485` |
| Diff 检查 | `git diff --check` 退出码 `0`、`git diff --cached --check` 退出码 `0`（未暂存、未提交、未回滚既有改动） |

> **第 7 批短补漏送审状态**：已通过独立 L2 复核并正式放行（`B7-R1-01 / 02 / 03` 全部 `RESOLVED`），准予进入第 8 批。

### 第 8 批完成记录（同版切流门禁与双树拆旧复验｜`READY_FOR_REVIEW`）

- **授权范围与红线**：按用户批准严格依序执行 **`8.1 保全与冻结 → 8.2 界定旧入口 → 8.3 保留旧核隔离副本先验全通（硬停点） → 8.4 同副本切流拆旧与 100% 字节核对 → 8.5 双树拆后复验与最终 L2 送审`**；全程**零改动任何业务源码**（冻结前后汇总 SHA-256 逐字节未变）、未自行写入 `APPROVED`、未提交 Git、未进入 `29A`、未回滚主树工作区。
- **证据目录**：[`CRDocs/M6_R6_B8_Evidence/`](M6_R6_B8_Evidence/)（含冻结清单、64 旧核基线哈希、8.2 依赖核查、8.3/8.5 编译/静态/临时索引范围/无头回归日志、8.4 拆旧前后差异与 67 项移除清单）。

#### 1. `8.1`～`8.5` 严格时间顺序与留证总表（本机时间 `+08:00`）

| 步骤 | 时间段（开始 → 结束） | 关键结果与证据文件 |
| --- | --- | --- |
| **8.1 保全与冻结** | `2026-12-29T16:47:52+08:00` | ① 基线 `21ded6f` 64 个旧战斗文件在隔离副本全部完好（统一换行后 SHA-256 **0 失配**），两份 483 项历史基线报告完好（[195516](../AutomationReports/Run_20261226_195516_155541/index.json) 与 [233457](../../HeroKill_M6R4_1798299173483/baseline/AutomationReports/Run_20261226_233457_8d2ec8/index.json)，均 `483/483`）；② 冻结当前候选 **`297` 份**全量文件（`HeroKill.uproject` 1、`Source/` 278、`Content/GameData/` 7、`Config/` 3、`Tools/Scripts/` 8，含 4 份未跟踪源文件：`HKBattleFlowAuditRecords.cpp`、`HeroKillM6Batch7AuditTest.cpp`、`HeroKillS19BFuzzSupport.h`、`HeroKillS28AR2DeathOverlapTest.cpp`）；全量汇总 SHA-256 **`16794eb4c918042c7fc69f413a1cac4f74cc384580b71d97e322679b16e51d9a`**，`Source/` 汇总 SHA-256 **`ef84fb9d00202ea24170c801d16f87f2f3d772fdaae142a5243e6b8a0e6f4434`**；③ 记录工具链与构建参数（分支 `codex/architecture-eval`、`HEAD=65ea801`、UE `5.4.3` `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`、`CompatibleChangelist=33043543`、MSVC `14.36.32532 / 14.38.33130 / 14.44.35207`、Windows SDK `10.0.10240.0 / 10.0.19041.0 / 10.0.26100.0`、`Python 3.13.14`、`git 2.54.0.windows.1`、`HeroKillEditor Win64 Development`）。见 [`8.1_frozen_manifest.json`](M6_R6_B8_Evidence/8.1_frozen_manifest.json)、[`8.1_deleted_64_baseline.json`](M6_R6_B8_Evidence/8.1_deleted_64_baseline.json)、[`8.1_deleted_64.txt`](M6_R6_B8_Evidence/8.1_deleted_64.txt)。 |
| **8.2 界定旧入口** | `2026-12-29T16:48:10+08:00` | 精确界定本步旧入口集合：`HeroKillCore` `64` 个旧战斗文件 + 隔离专用 **3 份 Pair 探针**（`HeroKillM6PairProbe.cpp`、`HeroKillM6PairDiffProbe.cpp`、`HeroKillM6PairExtProbe.cpp`）+ 隔离 `HeroKillTests.Build.cs`（仅多 1 行 `bUseUnity = false;`）。核实 `Source/HeroKill/` 与 `Source/HeroKillData/` 对旧 `FHeroKillBattle` 及全部 64 个旧头文件依赖均为 **`0`**，主树 `HeroKillCore` 对 64 个旧头文件引用为 **`0`**。见 [`8.2_old_entry_check.json`](M6_R6_B8_Evidence/8.2_old_entry_check.json)。 |
| **8.3 隔离先验全通（拆旧前硬停点）** | `16:48:10 → 16:49:14` | ① 拆旧前核实 `277` 份共用 `Source/` 与全部非 `Source/` 冻结文件 SHA-256 **0 失配**，`64` 旧核 + `3` 探针完好保留；② 隔离 `BuildEditor.bat`（`16:48:10 → 16:48:13`）退出码 **`0`**（0 错 0 警，见 [`8.3_iso_build.log`](M6_R6_B8_Evidence/8.3_iso_build.log)）；③ 沿用主树 `.git` + 隔离工作目录 + 独立临时索引运行隔离 `StaticGuard.bat`（`16:48:13 → 16:48:16`）退出码 **`0`**（`353` 文件，最长 `990` 行，**`ERROR 0 / WARN 0 / INFO 39`**，`Kernel/` 全 **`77`** 文件严格 `< 800` 行，最长 `HKBattleFlowKernel.h` `798` 行，见 [`8.3_iso_staticguard.log`](M6_R6_B8_Evidence/8.3_iso_staticguard.log)、[`8.3_iso_temp_index_scope.txt`](M6_R6_B8_Evidence/8.3_iso_temp_index_scope.txt)）；④ 隔离完整无头回归（`16:48:22 → 16:49:14`）退出码 **`0`**，**[516/516 全绿](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_164822_7a589f/index.json)**（`succeeded=516, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，含全部 508 主树用例 + 8 项 `Pair.*` + `S19B.Fuzz`）。全部量化门禁全达标，硬停点通过。见 [`8.3_iso_metrics.json`](M6_R6_B8_Evidence/8.3_iso_metrics.json)。 |
| **8.4 同副本切流拆旧与字节核对** | `16:49:44 → 16:49:45` | 先核验 `8.3` 的 `516` 项精确等于主树 `508` 项 + `8` 项 `Pair.*`（`missing=0`）。在同一隔离副本按清单移除 **`67` 个文件**（`64` 旧战斗文件 + 全部 `3` 份 Pair 探针，同步清理 7 个空目录），并将 `HeroKillTests.Build.cs` 还原为与主树逐字节一致。隔离 `Source/` 由 `345` 降至 **`278`**，逐文件核对全部 **`297` 份**冻结清单（`Source/` 278 + `Content/GameData/` 7 + `Config/` 3 + `Tools/Scripts/` 8 + `HeroKill.uproject` 1）路径集合与 SHA-256 **100% 字节一致（0 差异）**，汇总哈希与 `8.1` 完全一致。见 [`8.4_cutover_and_parity.json`](M6_R6_B8_Evidence/8.4_cutover_and_parity.json)、[`8.4_removed_67.txt`](M6_R6_B8_Evidence/8.4_removed_67.txt)。 |
| **8.5 双树拆后复验与送审** | `16:49:56 → 16:53:18` | ① 拆后隔离副本重编 `BuildEditor.bat`（`16:49:56 → 16:51:20`，17/17 动作重编 `HeroKillTests` 恢复 Unity）退出码 **`0`**（0 错 0 警，见 [`8.5_iso_build.log`](M6_R6_B8_Evidence/8.5_iso_build.log)）；② 主树 `BuildEditor.bat`（`16:51:20 → 16:51:23`）退出码 **`0`**（见 [`8.5_main_build.log`](M6_R6_B8_Evidence/8.5_main_build.log)）；③ 隔离（临时索引）与主树 `StaticGuard.bat` 均退出码 **`0`**（完全一致：`扫描 286 个手写文件，最长 990 行`，**`ERROR 0 / WARN 0 / INFO 13`**，`Kernel/` 全 **`77`** 文件严格 `< 800` 行，最长 `HKBattleFlowKernel.h` `798` 行）；④ 两树 `git diff --check` 与 `git diff --cached --check` 均退出码 **`0`**；⑤ 拆后隔离副本全量回归（`16:51:37 → 16:52:29`）**[508/508 全绿](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_165138_8acd23/index.json)**，主树全量回归（`16:52:29 → 16:53:18`）**[508/508 全绿](../AutomationReports/Run_20261229_165229_0fef14/index.json)**（均 `0` 失败 / `0` 警告 / `0` 漏跑 / `0` 进行中，含 `S19B.Fuzz`）；逐名核对两树 **`508` 集合 0 差异**、相对 `8.3` 恰减少 `8` 项 `Pair.*`、相对 `483` 基线 **0 缺失 + 25 项增量**。冻结清单复查仍为 `16794eb4...`（未变动）。见 [`8.5_post_cutover_summary.json`](M6_R6_B8_Evidence/8.5_post_cutover_summary.json)。 |

#### 2. 关键量化门禁与双核对账实测值（`8.3` 拆旧前与 `8.5` 拆旧后同版对比）

| 量化门禁 / 指标 | `8.3` 拆旧前隔离（`516/516`） | `8.5` 拆旧后隔离（`508/508`） | `8.5` 拆旧后主树（`508/508`） | 门槛核验 |
| --- | --- | --- | --- | --- |
| 10 万次生产移牌守恒 | `MoveSeqDelta=100000, M11=33350, M08=33350, M02=33350, TotalCards=20, UObjectDelta=0` | 同左（逐字一致） | 同左（逐字一致） | **通过** |
| 3500bp 自然判定 10 万次 5σ | `Trials=100000, BaseBp=3500, Hits=35153 ∈ [34246,35754], UObjectDelta=0` | 同左（逐字一致） | 同左（逐字一致） | **通过** |
| `Pair.Performance`（同机 `N=200`） | 旧核 `Avg=0.02955ms / P95=0.03320ms`；新核 `Avg=0.10620ms / P95=0.11360ms` | 已按 8.4 移除 Pair 探针 | 不含 Pair 探针 | **通过**（新核 `< 5ms`） |
| `M6.Bench`（`N=200`） | `Avg=0.0802ms / P95=0.0896ms, PeakBudget=2/256, UObjectDelta=0` | `Avg=0.1010ms / P95=0.1186ms, PeakBudget=2/256, UObjectDelta=0` | `Avg=0.0758ms / P95=0.0813ms, PeakBudget=2/256, UObjectDelta=0` | **通过**（`< 5ms`, `<= 64/256`） |
| `KP08`（`KP-01 B437, 200x`） | `avg=0.0471ms, p95=0.0544ms, maxDepth=5, peakBudget=8/256, HotPathUObjectDelta=0, PeakPhysMB=1607.9` | `avg=0.0521ms, p95=0.0605ms, maxDepth=5, peakBudget=8/256, HotPathUObjectDelta=0, PeakPhysMB=1599.5` | `avg=0.0504ms, p95=0.0842ms, maxDepth=5, peakBudget=8/256, HotPathUObjectDelta=0, PeakPhysMB=1598.9` | **通过**（`< 5ms`, `<= 16`, `<= 64/256`, 内存平坦） |
| `Orig69-PCG199` / `MultiSeat-30` / `M6 Fuzz-20` | `Normal=29, Trunc=1(A=0,B=1), NonTopRestore=325` / `Normal=30, Trunc=0` / `Finished=20` | 同左（逐字一致） | 同左（逐字一致） | **通过** |
| 双核差分（仅 `8.3` 保留旧核期） | `OriginalFuzzDiff` 30/30 首分歧均落 `B310/M4`（`18 NullifyVsOther + 12 Presence`）；`SeededTurns` `Completed=30 EnemyRescue=15 TerminalDiff=15`；`ExtendedActions` `Discard=40 Steal=37 Delay=20 JudgeDraw=20 NullifyFlushed=255 TerminalChecked=12 DeadJudgeNonEmpty=2 UnexplainedDiff=0`；`Strike/Equipment/DemoCards/Rescue` 全绿 | 已移除 | 不含 Pair 探针 | **通过** |

#### 3. 历史首次切流缺证说明、旧旁路清理与逐例总账

- **历史首次切流时序缺证（如实保留，不追认）**：2026-12-26 首次主树拆旧期间，`20:52:20` 双核报告与 `20:56:45` 拆后报告间隔 4 分 25 秒，缺对应完整源码快照与逐例等价记录，无法追认首次拆旧时序。本第 8 批在冻结同版候选（SHA-256 `16794eb4...`）上完整重建了可复核的 `8.1 → 8.2 → 8.3（516/516 先验）→ 8.4（同副本拆 67 文件并 100% 对齐 297 文件）→ 8.5（双树 508/508 与五门禁全通）` 全流程证据链，供独立 L2 最终终审裁决。
- **旧旁路与目录清理结果**：隔离副本已按清单彻底移除 64 个旧战斗实现文件、3 份隔离专用 Pair 探针与 7 个空目录（`Battle`/`Effects`/`Events`/`Turns`），还原 `HeroKillTests.Build.cs`（取消隔离专用 `bUseUnity = false;`）；主树与隔离副本现仅保留唯一生产核心 `FHKBattleFlowKernel`，`HeroKill` 主模块壳与 `HeroKillData` 零旧 `FHeroKillBattle` 依赖。
- **逐例总账**：基线 `483` 项（含 `174` 原名、`159` 行矩阵与 `05-A～F`）在双树 `508/508` 中 **0 缺失**，另含 **`25` 项增量**（`S28C12` 12 项 + `M6.Batch7` 5 项 + `M6.Bench` 1 项 + `M6.Catalog` 1 项 + `M6.D04` 1 项 + `M6.Fuzz` 1 项 + `M6.Scale` 2 项 + `M6.UnifiedState` 2 项）；第 1～7 批阶段已逐例核销全部 `76/76` 原例、`1A～7A`、原例 `69`、`164` 目录符号（`58` 唯一真实符号）与 `B7-R1-01/02/03`。
- **边界与延期**：仅验本机 UE 5.4.3 无头内核及隔离 SQLite；正式 UI、AI 整局、完整正式内容与 Shipping（`M2-D05` 归 Step 39）未验；延期项 `M5-R1-03`、`M5-R8-10` 保持登记。

> **第 8 批送审状态**：已置 `CRDocs/STATUS.md` 为 **`READY_FOR_REVIEW`**，停下等待独立 L2 最终终审（整体 Step M6 维持 `REJECTED` 直至独立 L2 正式签发 `APPROVED`；严禁自行写入 `APPROVED`、严禁提交 Git、严禁进入 `29A`）。

---

## 第 5 轮实施与回归

### 2026-12-29 独审后停工复盘

用户要求先复盘、梳理原例、估算工时，待确认后再改代码。依据[第 5 轮独审](REVIEW.md)及[独立定位表](M6_R5_L2.md)，已按完整注册名对照 `21ded6f` 原例与当前 RunTest，核对 7 项明确缺口（56、59、61、69、93、144、152）和 69 项待核原例。详见[整改方案、批次和逐例条件](M6_R5_FOLLOWUP.md)。静态核查发现原例 72 的主动技能意图取消与当前直接发动入口有差异，优先核实同类入口。保留第 5 轮独审分类。

建议八批共 72～119 有效工时，含定向复验与送审准备。第 2 批后重估，兼容口径待裁决项单列。当前只更新交接文档，未实施代码、未重新编译或运行回归，前序运行证据沿用其原始日期。最近独审仍为 `REJECTED`。待确认，暂不提交、不进入 29A。启动第 6 轮前先归档第 3 轮。

### 第三批收口、双核差分与最终双树全量回归

2026-12-28 · **第 5 轮第三批整改（M6-R1-02/03/04/06 与原例 69）及双树全量回归已收口，状态送交 `READY_FOR_REVIEW` 等待独立 L2 复审。** 严格未自行写入 `APPROVED`、未提交 Git、未进入 29A、未清理或还原既有 64 处拆旧与未提交修改。

#### 1. 第三批核心补证与顺手修复的跨回归缺口

| 编号 | 实施内容与代码落点 | 关键正反证据 |
| --- | --- | --- |
| M6-R1-03 | 新增 [HeroKillS28C12CatalogPayloadsTest.cpp](../Source/HeroKillTests/Private/HeroKillS28C12CatalogPayloadsTest.cpp)（`HeroKill.M6.Catalog.QueryRecordPayloadsAndNegativeGuards`），不破坏 `HeroKill.S28C*` 精确 159 行矩阵注册契约。 | 沿真实 `FHKBattleFlowKernel` 与 `FHKPrecheckService` 逐项验证全部 15 个查询/记录项（`M01/C01/C15/A01/S10/S11/P01～P04/Q01～Q05`）及 `T12/H16` 同步：合法/重复/错源 `M01` 零移牌；空装拒距/实装射程 3/模拟弃武器回落 `C01/A01`；`C15` 有效花色改写不改物理牌面且异席隔离；`H16` 同值不发、变更后同步 `T12`；`S10/S11` 错席拒绝保号与递递增关闭；`P01～P04` 放弃零抽样（`P02`）与自然抽样入账（`P03/P04`）；`Q01～Q05` 根/子栈升降、预留归零与紧预算 `Faulted` 冻结。原 30 行（40 处）与 `05-A～F`（28 项）继续由 `S28C12.12` 与对应实测用例闭合。 |
| M6-R1-04 | 在 [HeroKillM6PersistenceAndUnifiedTest.cpp](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp) 新增同局闭环用例 `HeroKill.M6.UnifiedState.SameMatchM1ToM3Closure`。 | 在**同一个 `FHKBattleFlowKernel` 实例**内连续贯通：`T04` 挂起恢复正常摸牌 2 张（`D05`、牌顶实体、旧号拒绝、共享根预算）→ `Play` 意图非法自选拒绝、合法取消零消耗、重新提交出杀与挂起拒重入 → `Discard` 真实超限弃牌（`TryDiscardForTurn`、`T14`）后直接进入 `T06` 弃后换牌（换入牌顶新实体、旧号拒绝、共享本根）→ `End` 给席 1 挂到期状态、`T08` 选席缺目标拒绝保号、合法跳席 1 整回合（`T10`、清到期状态、轮转席 2）→ 席 2 黑桃画地判定生效跳出牌（`T07`）→ 同局真人死亡终局（`G07/G08` 只记一次、终局冻结与全过程守恒）。 |
| M6-R1-02 / 69 | 在 [HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) `#if WITH_DEV_AUTOMATION_TESTS` 增 `TestOnly_GetFrameStackSnapshot()`（导出全栈每层 `Kind/Root/Parent/EventId/ExpectedChild/Step/PoolIdx.Gen/ChildResult`）；在 [HeroKillS19BFuzzTest.cpp](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp) `SnapshotKernel()` 以完整帧栈摘要替代仅枚举栈类。 | 原双席 30 局 + 多席 30 局均 `NormalOutcome=30/30`、`Replay30=30/30`、`BudgetExceeded=0`、`DeadlockOrFault=0`；每次过期序号（原双席 1503 / 多席 756）、错席（1503 / 756）、挂起插牌（572 / 188）、错席结束出牌（890）与终局后操作拒绝均校验包含非顶层帧的全栈快照逐字节一致，紧随合法提交续点推进；`Nested=508` 实测覆盖多层非顶层帧锁定。 |
| M6-R1-06 | 将主树全部 58 个新增/变更候选源码同步至隔离副本 `HeroKill_M6R5_20261227_105803`，273 份共用源码 SHA-256 逐字节一致（`Mismatch=0`），完好保留 64 个旧核文件、隔离构建配置与 6 个双核探针。 | 隔离副本全量回归时及时揪出 [HeroKill008Test.cpp](../Source/HeroKillTests/Private/HeroKill008Test.cpp) `HeroKill.HK008.Collateral` 未同步第二批两项治本修复（Mode 3/9/11 放弃分支误填 `ChosenEntityCardId` 被新守卫拒绝；Mode 7 席 2 原生无懈按 B310 新增 `C03` 使计数由 1 变为 2，第二批扩大定向因前缀写为 `008.` 而漏跑 `HK008.`）。双树同步修正后全量双绿。 |

#### 2. 隔离副本双核差分实测汇总（同一候选）

报告：[隔离全量 509/509](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_170236_324553/index.json)（0 失败 / 0 警告 / 0 漏跑 / 0 进行中）

| 双核探针 | 实测对照结果与差分说明 |
| --- | --- |
| `HeroKill.M6.Pair.Strike` | 交闪与放弃两支在出牌前、待闪、收尾三点逐项核对牌区、体力、请求席、三随机流与守恒，完全等价。 |
| `HeroKill.M6.Pair.Equipment` | 装卸与同槽替换逐项核对武器/坐骑/弃堆实体，完全等价。 |
| `HeroKill.M6.Pair.DemoCards` | 演示 10 牌（含判定摸牌、坐骑、武器等）逐项核对实体去向、体力、手牌与弃堆，完全等价。 |
| `HeroKill.M6.Pair.SeededTurns` | 原双席三组 30 局同轨运行（出杀 759、交闪 564、装入 60、意图取消 759、弃牌 450、单侧空无懈 522），30 局胜负 100% 一致；如实记录 15 处旧核敌方求药与 15 局终局牌区差异（均对应已采纳 B2 阵营救援限制与 B83 终局冻结不执行 `L11`）。 |
| `HeroKill.M6.Pair.Rescue` | 救援与全放弃两支核对 B2（仅同阵营自救，拒绝敌方普通药）与 B83（终局保留负血与结算区底牌），保留差异交独审核准。 |
| `HeroKill.M6.Pair.Performance` | 同机 `N=200`：旧核 `Avg=0.02960ms / P95=0.03160ms`，新核 `Avg=0.10241ms / P95=0.10830ms`（均远低于 5ms 门禁）。 |

#### 3. 最终双树编译、全量回归与工程门禁证据

| 门禁项目 | 实际命令/范围 | 结果与精确证据 |
| --- | --- | --- |
| 主树 UE 5.4.3 编译 | `Tools\Scripts\BuildEditor.bat`（VS2022 14.38.33145） | 退出码 `0`，零错误、零警告 |
| 隔离副本 UE 5.4.3 编译 | `HeroKill_M6R5_20261227_105803\Tools\Scripts\BuildEditor.bat` | 退出码 `0`，零错误、零警告 |
| 主树第三批定向回归 | `RunHeadlessTests.bat --filter "StartsWith:HeroKill.S28C12.+StartsWith:HeroKill.M6.+StartsWith:HeroKill.S19B.Fuzz."` | 退出码 `0`，**[21/21](../AutomationReports/Run_20261228_165535_47c9fb/index.json)**，0 失败 / 0 警告 / 0 漏跑 |
| 主树全量无头回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 退出码 `0`，**[503/503](../AutomationReports/Run_20261228_170050_b81f46/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中；10 万次移牌守恒（`MoveSeqDelta=100000, UObjectDelta=0`）、10 万次 5σ（`Hits=35153 ∈ [34246,35754], UObjectDelta=0`）、性能（`Avg=0.0966ms, P95=0.1495ms, PeakBudget=2/256, UObjectDelta=0`）全通过 |
| 隔离副本全量无头回归 | `HeroKill_M6R5_20261227_105803\Tools\Scripts\RunHeadlessTests.bat` | 退出码 `0`，**[509/509](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_170236_324553/index.json)**，0 失败 / 0 警告 / 0 漏跑 / 0 进行中（273 份共用源码逐字节一致，`Mismatch=0`） |
| 静态红线检查 | `Tools\Scripts\StaticGuard.bat` | 退出码 `0`：扫描 **282** 个手写文件，最长 944 行，`ERROR 0 / WARN 0 / INFO 13` |
| 两类 Git 差异检查 | `git diff --check` 与 `git diff --cached --check` | 均退出码 `0`（工作树 64 删除、102 修改、22 未跟踪，未暂存未提交） |
| Kernel 行数检查 | `Source/HeroKillCore/{Public,Private}/Kernel/*.{h,cpp}` | 共 76 文件，最长 **797 行**（`HKBattleFlowKernel.cpp`），次长 **792 行**（`HKBattleFlowKernel.h`），第三 **790 行**（`HKStrikeResolve.cpp`），全部严格 `< 800` 行 |

#### 4. 如实保留待独立 L2 复审裁决的边界清单

1. **127 个改写原例处置总账**：已完成 **116**（含第一批 24、第二批 91、第三批原例 69）、已有等价证据 **6**（`28/29/56/93/126/152`）、已批准变化 **1**（`37`）、架构差异待独审 **1**（`59`，旧测试入口自定义谓词/负摸牌量与正式 `TryPlaceDelayedTrick` 接口差异）、第一批保留规则/预算差异 **3**（`34/60/80`）。
2. **历史切流时序缺证（M6-R1-06）**：首次拆旧前的历史完整等价报告原件缺失事实如实保留，本轮提供同一候选同步至隔离副本的 509/509 全量与 6 项双核差分作为后补对照，待独立 L2 裁决。
3. **未验证边界**：桌面 UI、AI 整局、完整正式内容与 Shipping 打包（`M2-D05` 归 Step 39）均未在本步验证；延期项 `M5-R1-03`、`M5-R8-10` 保持登记。

### 第二批收口与扩大回归

2026-12-28 · **第二批 99 个改写原例整改与全量反查已完成，停在第二批与第三批边界，等待用户确认进入第三批。** 严格未触碰第三批（原例 69、目录总验、完整双核差分、同局 M1～M3 映射）、未进入 29A、未改独审结论（仍为 `REJECTED`）、未提交 Git、未清理或还原既有 64 处拆旧与未提交修改。

#### 1. 本次续作治本修复（5 处内核缺口与前序复核）

| 序号 | 缺陷/复核项 | 根因与治本修复位置 | 验收证据 |
| ---: | --- | --- | --- |
| 1 | B191 技能判定翻前取消本回合封锁（149、152） | 此前 `FHKJudgmentInput` 未透传判定来源实例号，导致技能型判定翻前取消未施加本回合封锁令牌。在 [HKBattleFlowTypes.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h) 增 `SourceInstanceId`，[HKBattleFlowContexts.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h) 增 `RevengeSourceInstanceId`，沿 [HKWindowListenerExecution.cpp](../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp)、[HKDamageResolve.cpp](../Source/HeroKillCore/Private/Kernel/HKDamageResolve.cpp)、[HKJudgmentFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp)、[HKBattleFlowTurns.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp) 透传并按 `JudgeCancelTurnLock` 封锁、回合结束自动解除；防具/延时来源号为 0 不受影响。 | S28A 149/152 技能取消封锁跨回合恢复，防具仅本次禁重判 |
| 2 | B220/B274 门神重叠两刀各自独立沉鱼转移（151） | 此前 [HKStrikeResolve.cpp](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp) 沉鱼冲突检测未过滤已完成的前一重叠项，导致第二刀独立转移被误判撞车。改为 `(bOtherPending \|\| bOtherOriginal)` 仅拦截未完成目标与原攻击目标，释放第二刀独立转移链。 | S28A 151 重叠两刀各自独立沉鱼转移并重算防御 |
| 3 | B310 原生无懈逻辑底牌与响应方妙计（170、171、172） | 此前 [HKNullifyFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp) 将无懈牌直移弃牌堆且未填充 `LogicalCard`，导致无懈响应者无法触发 `DrawOnTrickUse` 妙计。按唯一移牌写点契约改为先构造 `EffectiveCardId = "CARD_NULLIFY"` 逻辑底牌移入 `MakeSettlement(MoveIn.EventId)`（`bActiveCardUse = false` 不覆盖行动方主动记录），在 [HKBattleFlowContexts.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h) 登记 `PendingRecycleNullifyEventId`，待 `C03` 子窗结清后在 `StepNullifyFrame` 回收弃牌堆；[HKBattleFlowWindows.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) 允许 `TrickUse` 与 `NullifyPlay` 触发 `DrawOnTrickUse`（仍排除虚拟非仿用与延时放置）。 | S28B 170/171/172 响应方原生无懈触发自身妙计 +1，且不覆盖行动方主动记录 |
| 4 | 决策放弃与分支窗夹带无关字段守卫（85） | [HKDecisionPolicy.cpp](../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp) 此前在 `!Sub.bAccept` 路径遗漏对 `ChosenEntityCardId/Ids`、`ChosenToken`、`ChosenTargetSeat`、`OrderedTokens/InstanceIds` 的拦截，且 `StrikeAfterDodgeChoice` 未拦截无关 `ChosenTargetSeat`。已补全写前统一守卫并保留原 `RequestSeq`。 | S20 85 技能放弃夹带费用牌及只选分支夹带目标席均零副作用拒绝保号 |
| 5 | 前序“目标失效”修改复核与 M5 R9 契约对齐（79、M5 R9） | 复核前一位 Agent 在 [HKBattleFlowWindowStep.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp) 新增的目标失效结清逻辑时，实测暴露与已验收 M5 R9 `HeroKill.M5.R9.DeferredWindow` Mode 3 冲突：当候选池中仍有其他存活候选时，选择已阵亡候选必须按 M5 R9 契约拒绝并保留原号。已收紧为仅当全部原候选均已阵亡（`!bAnyAliveOffered`）时才按 `LoadoutTargetLost` 结清并保留实付、抽样与计次；同步在 [HeroKillS20SkillActivationTest.cpp](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp) 双测“尚有存活候选拒绝”与“全部候选失效结清”。其余前序修改（混合锦囊 `TargetIndex`、B289 paired `EFF_LOSE_HP+EFF_DEAL_DAMAGE`、整手移牌 `EFF_GIVE_HAND/EFF_SWAP_HANDS` 及 `bActiveCardUse` 仿用记录清理）均已按 [HKLoadoutEvaluation.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutEvaluation.cpp) 与 [HKTrickFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp) 复核约束边界。 | M5 R9 `DeferredWindow` + S20 79 双双全绿 |

#### 2. 第二批 99 个原例分组合计与补证落点

按 `21ded6f` 原始断言、已采纳规则及 [M6_R5_RECHECK.md](M6_R5_RECHECK.md) 逐项反查并补齐 146～174 与 23～145 全部剩余可闭合缺口，99 项处置汇总如下（逐项明细见 [M6_R5_RECHECK.md#第二批-99-项处置汇总](M6_R5_RECHECK.md#第二批-99-项处置汇总)）：

- **已完成（91 项）**：
  - A 组（12）：`23, 25, 26, 27, 30, 31, 32, 33, 35, 36, 38, 42`（[S09](../Source/HeroKillTests/Private/HeroKillS09HeroAndBattleTest.cpp)～[S15](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp)）
  - B 组（12）：`53, 54, 55, 57, 58, 61, 62, 63, 66, 67, 68, 70`（[S19AHardening](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp) 补 58 手捧雷 `Judgment→Judgment` 延时重绑、[S19ARegression](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp) 补 62 多目标锦囊白名单/弃牌实体序/跨轮阶段记录、[S19BDispatcher](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp)、[S19BSkillAndPanel](../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp) 补 70 缺费与限次耗尽双点重验）
  - C 组（16）：`72, 74, 75, 76, 77, 78, 79, 81, 85, 86, 89, 91, 92, 94, 95, 96`（[S20SkillActivation](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp)、[S20R2Hardening](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp) 补 85 技能放弃夹带费用/选人夹带分支/选分支夹带目标、[S20R3PostDamage](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp)、[S21ReviewRegression](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp) 补 91 非法嵌套转化隔离、94 无懈抵消与零底牌转化摸牌、95 主动混带伴生拒载与触发转化隔离、[S21AdvancedSkills](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp) 补 96 底牌颜色/花色/禁装备过滤）
  - D 组（7）：`99, 101, 102, 103, 108, 109, 110`（[S22Coverage](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp) 补 103 旧武器 `OldId` 拒绝响应新确认）
  - E 组（15）：`115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 127, 128, 129, 130`（[S24SealLoadout](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp) 补 115 孤儿槽位标签/互斥原槽回指/锁定日志、116 辅印 Merge 与独立槽卸除保次、120 上界限幅/覆盖优先级决胜与换槽日志一致、121 事件目标真实结算与未命中诊断；[S25SealRuntimeGates](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp) 补 123 转化减零与强制加费隔离、128 确认前换印/缺参追加拒载/转化禁追加/错时点隔离；[S25CrossSourceAndSwap](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp) 补 129 限次压零/费用截零/摸牌限幅/错时点不执行）
  - F 组（10）：`144, 145, 146, 147, 148, 149, 150, 151, 153, 154`（[S28MultiplayerCore](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp) 补 144 B81 两轮求药/B76 多目标中止/跳席到期、145 单将预览与越界转化拒绝；[S28AResumeAndJudgment](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp)、[S28ARegressionFixes](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp)、[S28AReviewR3](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp) 补齐 146～151、153～154 全分支）
  - G 组（19）：`155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 166, 167, 168, 169, 170, 171, 172, 173, 174`（[S28BPaymentResponse](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp)、[S28BReviewFixes](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp)、[S28BRound2Fixes](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp)～[S28BRound8Fixes](../Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp) 全分支补齐）
- **已有等价证据（6 项，含结构/路径差异注记待独审）**：`28, 29`（真实帧栈+`S28C05.06` 替代旧手设游标 `4→7→4`）、`56`（重洗补摸与延时弃置后失败封口已验，结算后特定故障点保留对照边界）、`93`（双主印合并 `5000→3000` 保留实例计次与撤贡献者，旧例自带贡献加值差异保留）、`126`（真实 `H15` 回复子窗替代旧 `EFF_TRIGGER_TIMING` 差异保留）、`152`（同实例禁重判/异席改判/双取消跨轮/雷击 B132 已验，单席多改判来源受 `bHasJudgeModify` 布尔位所限，归 Step 31/32 正式来源扩展）。
- **已批准变化（1 项）**：`37`（按已采纳 B2/B83 区分同阵营救援、终局保留底牌与非终局前项失效跳过后项）。
- **仍未完成 / 架构差异待独审（1 项）**：`59`（正式 `TryPlaceDelayedTrick` 由牌定义派生黑桃 `2..9`/红桃谓词，无旧 `TryPlaceDelayedForTest` 自定义空谓词/非法花色点数/负摸牌量参数入口；已补空牌名/类型矛盾/同名禁重/错目标零损拒绝，参数架构差异如实保留给独审裁决）。

#### 3. 第二批扩大定向验证与工程门禁结果

| 门禁项目 | 实际命令/范围 | 结果与精确证据 |
| --- | --- | --- |
| UE 5.4.3 编译 | `Tools\Scripts\BuildEditor.bat`（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145） | 退出码 `0`，零错误、零警告 |
| 第二批扩大定向回归 | `Tools\Scripts\RunHeadlessTests.bat --filter "StartsWith:HeroKill.S09.+...+S15.+S19.+S19A.+S19B.{Dispatcher,Skill,Tools}.+S20.+S21.+S22.+S24.+S25.+S28.+S28A.+S28B.+S28C{03,04,08,09,10,11,12}.+M4.+M5.+008."`（严格不含 `S19B.Fuzz` 与第三批 `M6.*`） | 退出码 `0`，**[325/325](../AutomationReports/Run_20261228_163349_91b769/index.json)**，成功 325 / 含警告成功 0 / 失败 0 / 未跑 0 / 进行中 0 |
| 阶段增量定向验证 | 146～174 收口专项 `S28A + S28B + S28C08 + S28C10` | 退出码 `0`，**[53/53](../AutomationReports/Run_20261228_161945_7fb17c/index.json)**，0 失败 / 0 警告 / 0 漏跑 |
| 静态红线检查 | `Tools\Scripts\StaticGuard.bat` | 退出码 `0`：`[静态红线] 扫描 281 个手写文件，最长 944 行（Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp）。` / `[静态红线] ERROR 0 / WARN 0 / INFO 13` |
| 两类 Git 差异检查 | `git diff --check` 与 `git diff --cached --check` | 均退出码 `0`（工作树 64 删除、102 修改、21 未跟踪，未暂存未提交） |
| Kernel 行数检查 | `Source/HeroKillCore/{Public,Private}/Kernel/*.{h,cpp}` | 共 76 文件，最长 **797 行**（`HKBattleFlowKernel.cpp`），次长 **790 行**（`HKStrikeResolve.cpp`），全部严格 `< 800` 行；测试文件最长 943 行（`< 1000` 行） |

#### 4. 剩余风险与第三批边界（等待用户确认）

1. **待独审裁决差异**：原例 `59`（旧测试入口自定义谓词/负摸牌量与正式 `TryPlaceDelayedTrick` 接口差异）、`28/29`、`37`、`93`、`126`、`152` 及第一批遗留的 `34/60/80` 差异，以及历史切流顺序 `M6-R1-06` 缺证事实，均按 Rules 第九条如实保留待独立 L2 复审裁决。
2. **第三批尚未开展**：原例 `69`（`S19B.Fuzz` 非顶层帧与旧核原动作池同轨差分）、`M6-R1-03` 目录 15 个查询/记录载荷与 30 行/05-A～F 逐项核对、`M6-R1-04` 同局 M1～M3 映射闭合、隔离副本 `HeroKill_M6R5_20261227_105803` 源码同步与完整双核差分及最终双树全量回归（501/507）均严格留待用户确认进入第三批后再执行。
3. **当前审查与提交边界**：独审结论保持 `REJECTED`，`M6-R1-01/02/03/04/06` 仍 `OPEN`，未提交 Git，未进入 `29A`。

### 第二批进展

#### 第二批接手位置

2026-12-28 15:48 用户要求因额度暂停，交其他 Agent。**仅续第二批，未完成，禁止进入第三批。** 当前主树已保存、未暂存、未提交。此前 322/322 是续作前快照。最新 UE 5.4.3 编译及[定向 75/75](../AutomationReports/Run_20261228_154708_2da6ac/index.json)成功，无警告、失败。筛选为 HeroKill.S19A、S19B.Skill、S20、S21、S24、S28A、S28B，各带末尾点。StaticGuard 281 文件零错零警，Kernel 最长 798，工作区及暂存区 diff --check 通过。已有 64 删除、101 修改、23 未跟踪，勿清理或还原。未同步隔离树，未跑新全量，未改独审结论。

- 54、62 在 S19AHardeningTest 的“混合锦囊开局”按目录 EFF_DRAW_CARDS 的 TargetIndex 指定次项自摸，核缺项拒绝、禁用药原号、获救后只摸一张及真人死亡中断。HKTrickFlow、HKTrickResolve、HKBattleFlowContexts 同步锁定目标效果，需横查免疫、改写后的索引与诊断。70 S19BSkillAndPanelTest 双点封锁，费用和额度另对照 M5R7/R8。
- 79 S20SkillActivationTest “原候选失效结清”及 HKBattleFlowWindowStep，非候选保号，已选名单中途失效保留实付、抽样、次数。89 S21AdvancedSkillsTest 真实 D05 禁重入及 H08 重投去重日志。93 [双主印合并](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L187) 5000→3000 保留实例次数，原例自带贡献加值与双主印等级覆盖的机制差别仍须评估。108 S22CoverageTest 608～632 已有实装转杀、卸装失效及交闪。
- 153～154 [自减四案](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp#L165)在 HKLoadoutEvaluation、HKLoadoutFlow 支持成对自减和独立伤害，核 H11、自救、非终局死亡授权续伤、未授权中断、真人终局、目标受伤技和交接。只做内核，不代表正式英雄接入。新增处理器约束和数据目录可达性需再查。
- 169～172 [初测](../AutomationReports/Run_20261228_153849_18e920/index.json)发现主动药和装备错误保留仿用记录，HKCardMoveWritePoint 的 bActiveCardUse 由各主动入口显式写入，HKBattleFlowCardIO 在成功移牌后清除。[五种覆盖](../Source/HeroKillTests/Private/HeroKillS28BRound5FixesTest.cpp#L98)含杀、药、装备、延时及换轮。156 锤须指定 TriggeringEquipEntityId，162 终局诀别及转化鸩杀拒绝，164 红牌拒绝后黑牌转闪。161、166、174 [实际发动](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L171)补整手赠送、等量换手、弃空补二再摸一、上限归零弃空。仅覆盖通用效果，未进入 32C/D。
- **接手第一处**　S28AResumeAndJudgmentTest 的 146 目前只有群攻。补同局沉鱼从席 1 付牌转席 2、原号失效、禁止回传、重算防具，再查 147～152 雷传递重绑、无接收者留原席后下一延时、B132、取消跨轮和两刀独立转移。参照 HKStrikeResolve.cpp 444～520、HKDelayedFlow.cpp 306 起、S28C08.04、09.03、10.05。然后逐行反查 99 项，尤其 56、58、59、62、91～96、144～145、160～161、166、171～174，不把本节局部通过当作核销。补齐后扩大第二批定向复验并刷新本节。69、目录总验及双核差分均留第三批，等待用户另行指令。

#### 续作验收依据

继续限定第二批，按 21ded6f 的 S20 OptionalProb、S21 SameNameConflict、S28A ReviewR3、S28B 原例反查。79 先判定并实付，再使候选阵亡，原候选失效须结清且不撤费用、判定和计次，未在候选中的席仍须拒绝。93 同一实例两贡献者判定 5000，撤一后保留次数并降到 3000。153～154 单根内 H11 自减先完整求药，获救后或授权非终局死亡后才对目标做独立伤害，未授权死亡和 B83 终局不得续伤。禁止将自减派成受伤。其余仍按复核表原行，不开展第三批。

**2026-12-28 续作前主树定向**　[322/322](../AutomationReports/Run_20261228_153147_51efda/index.json)，UE 5.4.3 编译通过，零失败、警告、漏跑及进行中。下方 277 项范围加 M4。StaticGuard 扫描 281 文件，ERROR 0、WARN 0，Kernel 最长 798 行。工作树和暂存区差异检查通过。仅含定向复跑，未替换隔离基线，未提交。

| 原例 | 已验证的入口及状态 | 仍缺的边界 |
| --- | --- | --- |
| 53、56 | [三格多目标杀](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L230)每次回到一层，两次伤害保留，第三次伤害超预算不扣血。[重洗补摸](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L501)一格封口、两格成功，均已提交 D07、J04 和判定弃牌 | 结算后故障仍须与原例核对 |
| 58、61 | [四区哨兵](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L454)隔离，独立同种子核交换次序。[满血拒药](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L299)原牌保留，实装进攻马并结束出牌 | 延时重绑 |
| 59 | 在空判定区先拒空牌名及错误类型，再合法放置，防止同名检查掩盖类型校验。[正式延时入口](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L42)按生效名派生黑桃 2～9 或红桃，见同文件 430～436 行 | 旧 TryPlaceDelayedForTest 允许自填空谓词、非法花色颜色点数和负摸牌量。当前放置入口没有这些参数，不能用独立判定或错名拒绝核销，待独审判定 |
| 62 | [双目标锦囊](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L289)诊断与结算共用解析后的数量及无懈资格，逐目标写入席序、类别和效果量。[弃牌](../Source/HeroKillTests/Private/HeroKillS10TurnFlowTest.cpp#L165)保留实体提交顺序 | 跨轮历史与延时参数未补齐 |
| 156 | [正式装武器](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L71)后支付失距零移动、零计次，保留武器重试命中 | 博浪锤自弃仍需单验 |

**尚未闭合**　上表及下文的分支对照不足以逐项核销 99 项。54 混合目标、70 双点重验、79 目标失效、89 去重原因、93 合并降档、108 装备转化、多席同局恢复、B289 自减、特殊支付、仿用覆盖及 174 实际移牌入口均保留。旧例与当前入口有差异时，未经采纳不得以相近用例替代。

#### 扩大复验与原断言定位

[主树 277/277](../AutomationReports/Run_20261228_152613_b77d33/index.json)，覆盖 S09～15、S19A、S19B 派发与技能、S20～22、S24～25、S28/A/B、28C03/04/08～12 及 M5。定向报告数与原例编号分别统计。下列新增定位替代下方初测时的待查范围。

- 79 在 S20SkillActivation 的 DeclineZeroLossAndConfirmFlow 分开测放弃、缺费原号、实付自然记录和强制成功。89、93 在 S21AdvancedSkills 追加父子与尾项依次摸牌、旧请求拒重交、撤贡献者和同名独立双触发。仍缺目标失效保次、两类去重原因、合并阈值降档。108 S22Coverage 同一牌序补交闪后不翻牌、不弃装，装备授予转化仍待核。
- 115～121 对照 [R7 配装](../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L75) 的 75、131、227、292、347 行各案。覆盖孤儿标签、挂起降级、卸辅印保次、指定主槽消失、事件目标日志、限幅与分级覆盖换槽流水。[R8 配装](../Source/HeroKillTests/Private/HeroKillM5R8Batch2WindowAndLoadoutTest.cpp#L78) 的 78、209、257、293 行补跨席错锚、带费旧确认零抽样、互斥原槽、合并与独立卸槽及 129 压零。
- 122、124 在 S25 原例追加三格与两格实付预算对照、两种槽序各跑成功失败与缺费重提。[R7 结算](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L28) 28、120、223、324、484、533 行分别交叉核 130、128、123、124、122、126。126 以真实回复 H15 打开子技，核父帧等待、回复后摸牌、追加事件归属和跨响应超限，旧例以 EFF_TRIGGER_TIMING 触发的差别保留。125、127 另查 [R8 攻防](../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp#L520) 及同文件 840 行数值诊断。
- 149～151 的 S28ARegressionFixes 补两层无懈、两席续杀不占主动次数、决斗内濒死和死亡后仍有敌席。144、151、153 对照 [R2 实际反死](../Source/HeroKillTests/Private/HeroKillM5R2D03RealFramesTest.cpp#L194)，仅覆盖反击致死后 B76 与授权 B289，不能替代绝击自减体力。146～152 另有 28C08.04 的循环转移拒绝、09.03 整笔转伤、09.06 二轮救援及 10.01～10.10 的判定、无懈、借刀和五谷分段对照，分段不抵同局。
- 155、157、159 在 S28BReviewFixes 逐席核拼点封存期间自己手牌、请求身份与日志，舍身暂存和最终受领实体。162 对照 [跨回收分配](../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L325) 的 D07 及嵌套 S16/S17。158 复用 S28BRound2Fixes 的虎符同次移除拒绝和保留后重试。

2026-12-28，用户已授权第二批。以下为主树定向证据，第一批前后旧核报告与隔离核全量均未覆盖本次增量。按 [99 项清单](M6_R5_RECHECK.md)继续，保留原行，未完成项不作等价核销。

- 72、74～78、81、85、86 见 S20SkillActivation、R2Hardening、R3PostDamage。核意图取消、回合与整局额度、强制费用、延后选人、错误响应和拒绝零损。[技能初验](../AutomationReports/Run_20261228_110709_07db9a/index.json)。91、92、94～96 见 S21AdvancedSkills、ReviewRegression 的子事件与底牌。99、101～103、109～110 见 S22Coverage 的主动闪、马和武器、替换世代、演示英雄初始技能数。[联合初验](../AutomationReports/Run_20261228_110912_378538/index.json)纠正跨局复用事件号和已关闭根仍保留诊断号的断言。
- 117～120、123、125、129、130 见 S24SealLoadout、S25SealRuntimeGates、CrossSourceAndSwap。补槽实例、旧确认、孤儿、实际抽样、两费、第二次发动、致死求药和放弃、强制加费隔离日志及交闪对照。[129 初验](../AutomationReports/Run_20261228_111132_346ae5/index.json)恢复时恰逢正常摸牌，按阶段和配置另计。仍缺 115～116、121～122、124、126～128 的完整原链，118～120、123、125、129 的交叉分支按清单保留。
- 144～145、147～148、152～154 见 S28MultiplayerCore、S28AResumeAndJudgment、RegressionFixes、ReviewR3。[初验](../AutomationReports/Run_20261228_151612_f33ac7/index.json) 101/103。21ded6f 的 SevenSeatFullChainAndDistance 明示正式局拒重将、演示兼容。[开局](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp)在写入前校验正式英雄、配装、监听与授权所属席。按 B183～185 先拒免费取消，再原号交牌，核不翻牌、费用入弃堆和恢复闪。[复验](../AutomationReports/Run_20261228_151808_8abbb6/index.json) 103/103。四席轮转、B132、求药顺序、追杀被闪、反击与异席改判分别有断言。146、149～151 的转移与多层恢复、B81/B289、雷传递和取消跨轮等仍需同场景补证。
- 156、159～164、167～168、170～173 见 S28BReviewFixes、Round2、4、6、7、8。拒绝双重声明、无防具零牌、敌方普通救援、越界分配、过期决斗来源后核原号。两次闪分别判定，首判失败交手闪及首判成功均结清。二血付至一血再拒绝。原生及转化摸牌各跑抵消与放行，再以错目标拒绝、合法仿用核妙计和实际牌顶。[扩大复验](../AutomationReports/Run_20261228_151857_a4d7bd/index.json)及[补求药与隔离后](../AutomationReports/Run_20261228_151958_3440b4/index.json)均 160/160。155、157～158、166、169、174 及其余观察者、特殊支付、仿用覆盖、分类细项仍按原清单补证。
- 以上测试文件均在 [Private](../Source/HeroKillTests/Private/) 下，文件名前缀 HeroKill，后缀 Test.cpp。79、89、93、108 仍需逐条补齐，其他编号的局部断言不替代整项。第三批、两树全量和独立 L2 尚未执行。

### 第二批 · 故障、派发与诊断

[初测](../AutomationReports/Run_20261228_110238_7b47d9/index.json)演示武器射程取开局前配置得 1。改为读取开局解析的装备规则，按实际槽位用共用预检查询。 [复测](../AutomationReports/Run_20261228_110641_4532c1/index.json) S19A、S19B 派发和技能 17/17，零失败、警告及漏跑。

- 53 补正常满轮，55 复核装卸和替换前后射程、距离及死亡后修正，57 终局冻结和重开。54 非终局续项、56、59 延时已提交后故障冻结复用 60，61、63 核合法用药、实体及拒绝不记输入。66～68 核有效射程二、抵消净手数、命中结清、公开装备与盲选失效原号重提。70 复用 S09 演示批次复制，五种强类型非法数据拒载后保持原快照。
- 初测时待核，最新进展见上表。原缺口包括 53 浅栈三格边界，54 原混合目标，56 重洗及结算后的故障，58 各区哨兵和重绑，59 其他谓词及负摸牌，61 进攻马，62 逐目标及阶段输入，70 两点重验。

### 第二批 · 双席至判定

[首测](../AutomationReports/Run_20261228_105441_357aed/index.json)复现 26、27 正常摸牌计数为零。原 21ded6f S10 及 M3 的 FinishDrawWrite 在成功提交时记一次。统一入口 [CommitDrawCards](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L196)补回 NormalDraw 计数，拒绝及其他摸牌原因不增，交接归零。首测另发现 28、29 攻击根为 2，防御挂在根帧。开局已用 1，按真实伤害子号、父号、单次恢复和 [05.06](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L246)活父帧重复交付拒绝对照，旧夹具手设游标 4→7→4 仅有结构对照。

[中测](../AutomationReports/Run_20261228_105654_2e99c9/index.json)20/20。[锦囊初测](../AutomationReports/Run_20261228_105837_1aabf8/index.json)发现终局无 H07，按 B83 核 H01 发起与 H07 中断。 [复验](../AutomationReports/Run_20261228_105928_419b8d/index.json)S09～15 加 05.06 共 21/21，编译通过，零警告、失败和漏跑。

- 23、25～27 局内改血、持续状态隔离、独立未超限、单张摸牌、出杀与交接、错席及错阶段实牌拒绝。28～30 根与结算区、取消重提、单死双空、终局一次。31～33 双马、死亡原因、卸马重试、闪与放弃后清区、加一减二归零。35 零回复及满血再拒。42 J07 失败仅一次，双空两次分别记录原因。
- 36 锦囊无懈放弃后 H09 取得原牌，核无默认弃置。37 两席终局保留底牌，四席在首项等待中用失效夹具移除后项，核跳过日志、存活项继续及非终局弃牌。旧例混合伤害与摸牌目标、敌方救援和终局弃牌依现行规则分开核，保留差异。38 真实回合指定席摸牌、空判定区拒弃、禁回收 D08，装备过拆复用 36。

### 第二批开工依据

用户确认继续第二批，范围按 [99 个原例](M6_R5_RECHECK.md#剩余整改与工时)。以 21ded6f 原文件及[逐例反查](M6_R5_TRACE.md#改写用例逐行差异)为基准，逐组核真实入口、拒绝前后状态、合法重试与结清。先验 23、25～33、35～38、42。双席起手及回合摸牌按原张数检查各席状态、出牌与交接。根提交核父号和结算实体，子结果核恢复和禁止重复，胜负核同死、单死、双空、轮限。攻防、伤害、锦囊和判定核真实牌区、有效目标、失败原因及后续可用性。旧局计数按完成回合数对照，新整轮按全席完成计。后续依清单核故障与诊断、技能、装备、印、嵌套、观察与支付，保留原有效分支。第三批的 69、目录总验、同局映射及双核完整动作另行核对。

2026-12-27，Step M6，L2。用户确认按[第 5 轮整改清单](M6_R5_REMEDIATION.md)继续。基线 `21ded6f`，活动区沿用第 3、4、5 轮，[归档索引](archive/INDEX.md)保留第 2 轮。依据 [007 台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[006 目录](../PlanDocs/HK-CORE-006/CATALOG.md)、[008 统一状态](../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)及 [第 4 轮独审](REVIEW.md)。[逐行反查](M6_R5_TRACE.md)列出原名、基线行、候选断言、原场景和时刻引用。174 个原名中 47 个正文相同，127 个改写。159 行、30 个原场景的 40 处映射、05 的 28 个子案和 164 项目录均已定位。正文比较及引用位置只提供核查入口。

### 2026-12-28 先决事项与第一批确认

用户明确确认先核历史切流顺序及原例 34、60、80、165，定向验证和工时重估后回写，第二批等待确认。沿用[复核清单](M6_R5_RECHECK.md)和[第 4 轮独审](REVIEW.md)。基线为 21ded6f。先对照[旧核定向 4/4](../../HeroKill_M6R4_1798299173483/baseline/AutomationReports/Run_20261228_102012_6f7bee/index.json)及原断言，再复核同一候选。旧核保留在隔离工作区。

- 34 按原四张牌、双席、出杀及目标濒死对照。依据 [008 B2、B3](../PlanDocs/HK-CORE-008/PROPOSAL.md#L40)和 [B83](../.claude/contexts/requirements-2026-12-18.md#L75)，拒绝敌方普通药，核同阵营续救、终局冻结及非终局实牌清理。复核血量、牌区、伤后时点和胜负写入。
- 60、80 依据 [006 预算规则](../PlanDocs/HK-CORE-006/Steps/28C-05.md#L128)按根与真实子事件计费。核原牌序、阶段根、无懈与判定，及杀、伤害、监听窗的实际分配。区分预算不足和预检失败，保留原有空堆与紧预算分支，核未提交项不写入、清栈和预留归零。
- 165 保留零授权上限的负例，另用有效上限与原张数验证双空、部分可摸、足量和越权。核直接分配私密暂存、零张不挂起和实体守恒。先复现差异，再判断是否需改生产代码。

### 先决事项复核

[007 切流门禁](../PlanDocs/HK-CORE-007/VALIDATION.md#L90)要求先证明原例等价，再切流拆旧并复验。核对 Git 提交、工作树、归档与报告的 `reportCreatedOn`。以下为 2026-12-26 本机时间，精确到秒。

| 时间 | 证据 | 能确认的事实 |
| --- | --- | --- |
| 19:17:56 | `21ded6f` | 当前 HEAD 为 M5 验收提交。此后没有 M6 中间提交，当前工作树相对基线删除旧核 64 个文件。 |
| 19:56:21 | [旧入口](../AutomationReports/Run_20261226_195516_155541/index.json) | 483 项通过，含旧 S19B 随机动作记录。 |
| 20:11:01 | [同机对照](../AutomationReports/Run_20261226_201017_9a225b/index.json) | 501 项通过，有双核性能结果，旧 S19B 汇总仍在。 |
| 20:52:20 | [切流前](../AutomationReports/Run_20261226_205137_106d36/index.json) | 501 项通过，含 174 个原名和 159 个 S28C 名称。双核各 200 次，新核均值 0.0553 ms，旧核 0.0233 ms。 |
| 20:56:45 | [拆旧后](../AutomationReports/Run_20261226_205602_e621c2/index.json) | 501 项名称与前次完全一致，性能日志仅测新核，均值 0.0489 ms。 |
| 21:00:56 | [第 1 轮独立全量](../AutomationReports/Run_20261226_210014_9bb13e/index.json) | 501 项通过。[独审](archive/2026-12-26_StepM6_第1轮切流与独立审核/REVIEW.md)实查旧文件已拆，并列出原断言缺口。 |

**报告先后已核实。** 20:52:20 的双核测量早于 20:56:45 的拆旧后测量，间隔 4 分 25 秒。两个报告均缺对应源码快照和逐例等价记录。无法把具体切流、删除操作精确定位到该区间。第 1 轮独审已指出原例漏项，因此没有证据证明拆旧前已完成全部等价验收。

**建议独审处置。** M6-R1-06 保持 OPEN，历史记录保留缺证事实。将复核后的同一候选按 01～04 先在隔离副本跑双核，再核主树拆旧和五项门禁。请独立 L2 事先明确是否接受这套补证方式。若仍要求当时的完整证据，历史门禁单列阻断。现有授权只覆盖核查和第一批，本次未送审。

### 第一批定向结果

旧核、主树和隔离副本以四个原名定向实跑，隔离副本增跑救援及固定种子两个双核探针。主树和隔离副本的 272 份共用源码逐字节一致，四个原名的输出逐条一致。新旧两边的测试断言存在差异，按下面的输入与规则分别核对。

| 范围 | 结果 | 证据 |
| --- | --- | --- |
| 基线 21ded6f | 4/4 | [原例报告](../../HeroKill_M6R4_1798299173483/baseline/AutomationReports/Run_20261228_102012_6f7bee/index.json) |
| 主树 | 4/4 | [候选报告](../AutomationReports/Run_20261228_102702_1f18a0/index.json) |
| 隔离副本 | 6/6 | [双核与候选报告](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_102611_984a49/index.json) |

主树和隔离副本均运行 `Tools/Scripts/BuildEditor.bat`，随后用 `Tools/Scripts/RunHeadlessTests.bat --filter` 选择四个原名，隔离另加 `HeroKill.M6.Pair.Rescue` 和 `HeroKill.M6.Pair.SeededTurns`。三份结果均无失败、警告、漏跑或进行中项。StaticGuard 扫描 281 文件，最长 944 行，ERROR 0、WARN 0、INFO 12。两类 Git 差异检查均通过。此轮仅修改四份测试文件和 CRDocs，沿用上次全量报告，最终全量留到收尾。

[隔离初测](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_102455_35299c/index.json)有两项失败。60 的同名延时布场被牌区检查拒绝，165 缺零底牌许可。补同名负例及合法的异名判定对照，校正舍身授权后重编复验。未修改生产规则。

#### 原例 34　救援、血量和终局

[双席四牌测试](../Source/HeroKillTests/Private/HeroKillS13VitalityDamageAndDyingTest.cpp#L105)按原牌序起手一张、首摸一张。原例由来源加一形成两点伤害，候选用牌定义提供两点。目标一血，放弃防御降至 -1。候选只问自救席，敌方普通桃与错席提交均拒绝，原号和移牌序号不变。旧核先让敌方出桃再自救，脱险至 1 血。候选只有一张自救桃，回到 0 后再放弃即终局。

两边都放弃时，旧核死亡体力记 0、弃堆 2，候选保留 -1、弃堆 0、结算区留杀。主树另以判定区实牌验证终局保留。三席非终局死亡时，手牌与判定区实牌均入弃堆，L11 仅一次。终局 L09 和胜负各一次，无伤后和清区。固定策略 30 局胜负一致，15 局终局牌区差异与此相符。

按 [B77～B83](../.claude/contexts/requirements-2026-12-18.md#L72)和 [008 B2、B3](../PlanDocs/HK-CORE-008/PROPOSAL.md#L40)，负体力、敌方普通救援排除和终局中断均有依据。保留旧例死亡归零与清区的差值，交独审核准。[死亡写点](../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L501)

#### 原例 60　延时判定预算

[判定测试](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L82)恢复原种子 2026121302、12 张牌、起手二张及首轮摸一张。原例两张同名延时牌在现行入口下触发 [B109、B110](../.claude/contexts/requirements-2026-12-18.md#L95)禁重。已验第二张留手且零移牌。为复核两次判定，第二张改用 CARD_IMPRISON，保持花色、点数、实体顺序、红桃判定条件和七张待摸牌不变。单列只剩一张可判时的回收边界。

| 额度 | 旧例翻牌数 | 候选翻牌数 | 候选最后进度 |
| ---: | ---: | ---: | --- |
| 2 | 1 | 0 | 延时帧已入栈，首次无懈前停止 |
| 3 | 2 | 0 | 首次无懈后，首次判定前停止 |
| 4 | 2 | 1 | 第一张结清，第二次无懈前停止 |
| 5 | 无原例 | 1 | 第二次无懈后，第二次判定前停止 |
| 6 | 无原例 | 2 | 全部结清，余五张 |

六格完整轨迹按事件号/父号为 `45/0、50/45、52/50、55/50、59/50、62/50`。阶段根与延时帧各一格，两个无懈和两个判定各一格。各事件号唯一，父号可追溯，未结项原位保留。单张空堆分支在二次翻牌前停止，D07 为零，洗牌流未推进。旧例按翻牌及弃置计费，候选按[根与新帧实际分配](../PlanDocs/HK-CORE-006/Steps/28C-05.md#L128)计费，未见重复扣费。

#### 原例 80　伤后监听预算

[紧预算测试](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L78)保留原两组种子和双席牌序。对照原例预算 1 时禁用监听可结清、有合格监听才超限的预期，候选逐档实测如下。

| 额度 | 禁用监听 | 启用监听 |
| ---: | --- | --- |
| 1 | 伤害帧前封口，体力 4 | 伤害帧前封口，体力 4 |
| 2 | 结清，体力 3，不摸牌 | 伤后窗预留失败，体力 4 |
| 3 | 结清，实际用两格 | 结清，体力 3，目标摸一张，技能计次一次 |

完整事件号/父号为 `21/0、24/21、25/24`，分别对应杀、伤害、伤后窗。每项只计一次。预算不足时未扣血，禁止继续推进，预留归零。60 与 80 的计费均按独立事件分配核查，保留原预算差异交独审。[根作用域](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L8) · [入栈计费](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L234) · [伤前预留](../Source/HeroKillCore/Private/Kernel/HKDamageResolve.cpp#L253)

#### 原例 165　双空舍身

[舍身测试](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L59)确认原夹具缺少零底牌许可，补许可后才到达授权上限检查。上限为零时，申请两张明确拒绝。授权上限设为二后，超额三张先拒绝，再以两张重提。可用牌为 0、1、2 时，实际分配 0、1、2，移牌序号增量 0、2、4。双空成功结清，零 S16、S17、无挂起、无故障。其余两支各一次分配，发动者手牌不变。保留越权负例并恢复原例成功断言。[资格校验](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L78) · [上限](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L149) · [零张结清](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L620)


### 剩余工时与暂停位置

第一批已完成定向验证。原例 165 的授权夹具已修正，34、60、80 的差异有规则和调用链依据，保留给独审。四项中未发现需要立即修改生产代码的问题。此前登记的 100 个待补证原例仍在，第二批 99 个，原例 69 与跨项复核归第三批。

| 待办 | 预计工时 |
| --- | ---: |
| 第二批，按业务链补原例证据 | 38～65 |
| 第三批，69、目录载荷、同局映射及双核完整动作 | 13～23 |
| 收尾，集中回归、门禁和交接 | 2～3 |
| 合计 | 53～91 |

约 7～12 个八小时工作日。保留原分项估计，扣除已执行的先决和第一批 5～10 小时。第二批尚未实测进度，暂无依据缩减其工时。独审、等待确认及历史门禁若要求另行处置的工时另计。原先 58～101 小时为开工前估计。

**下一步等待用户确认第二批。** 先决事项的历史证据边界已记录，独审是否接受后补对照仍待明确。按[逐例清单](M6_R5_RECHECK.md)从双席回合与请求恢复开始。01、02、03、04、06 仍 OPEN，未送审，未提交，未进入 29A。

### 2026-12-28 改写例复核与交接

2026-12-28 · **只读复核，等待用户确认。** [127 项复核和剩余清单](M6_R5_RECHECK.md)按原号列出已完成 23、待补证 100、实际差异 4。先核历史切流顺序的证据处置，再核 34、60、80、165。估计剩余 58～101 工时，另计独审和等待确认。 本次比对 38 份测试文件、三份报告和共用入口。原例 38 的部分证据实际位于 36，38 仍缺指定席摸牌、双空及装备弃置。原例 165 的双空舍身与候选拒绝断言有冲突，须先对齐授权上限。独立审查和延期项沿用原结论。本次未改代码、未重跑。

### 01 正式装备及原例复验

[开局装配](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp)从牌定义解析装备槽、射程、距离和授予技能。[正式装备入口](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp)校验出牌席、手牌、启用态和槽位，预演来源变化后开启根操作。旧装备离槽和新装备入槽共用一批，发布 C03、M13、M14、M15。[来源同步](../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuth.cpp)按实体绑定和注销，使用同一提交序号，支持光环、装备转化、连击、判定摸牌与命中弃装。[光环汇总](../Source/HeroKillCore/Private/Kernel/HKBattleFlowQuotaAndModifiers.cpp)结合有效来源和支付排除表计算距离、出杀次数、攻防及手牌上限。

| 原例 | 候选输入、时点与断言 | 尚需核对 |
| --- | --- | --- |
| 39、87 | [装马及换武器](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp)从手牌提交，同槽替换后 M14 挂起，拒绝重入，恢复后旧件入弃堆，双次入槽、一次离槽和替换。[光环](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp)核禁用及恢复、第二杀与手牌上限。 | 光环定义使用测试配置，需核原技能组合及各次消耗。 |
| 73、84、88、90、96 | [限次](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp)按同回合首问、次问及额度耗尽核来源。 [启用和隔离](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp)核不支持来源与有效来源并存、故障诊断和虚拟牌属性。 [子时点](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp)验末项限制与嵌套监听。 | 73 用正常阶段推进，90 用伤后触发链，96 须逐项对照实体属性和原取牌条件。 |
| 97～107 | [演示牌回归](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp)加载正式牌和技能快照，固定 7913、交错发牌、手数 2、摸 1。非法目标或错席装备拒绝后核手牌、摸堆、序号、预算、三流及请求。合法重试核判定 6、摸入 7 和 8、盲选实体 2 转移或弃置、延时入区及结算。103 装 1 换 5，首杀 3 被闪 2，分放弃、支付 7 后追击被闪 4、挂起卸装三案。 | 旧核目标数组与新核分类型入口需逐项核对。挂起卸装使用受限布场，仍需核请求绑定到实例的公开字段。 |
| 108 | [装备效果](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp)转化技能随装备注册，以武器作底牌支付后自动注销，交闪无伤，旧实例再用拒绝且不扣牌。另在双席轮流装入武器与防具后验黑判 8、摸 9、减伤与无视对照，以及命中弃置实体 2 后减伤归零。 | 武器授予技能和防具为专项配置。 |
| 127、157、159 | [转化杀](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp)设意图、取消、再提交，复验支付后距离。[交互](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp)核暗拼封存和揭示、原号重试、攻心猜错、舍身与救援次序。 | 核全部观察席和战报字段、逐条比对旧日志。 |
| 161、170、174 | [狼牙和虎符](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp)核最后手牌和支付后上限。[仿用](../Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp)核普通摸牌、群攻、转化及无懈分支。[空手](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp)在同一内核调用批次写点并推进监听。赠送、死亡清区、等换、阶段弃牌均无补牌，主动弃牌摸二，等换无瞬时空手。 | 174 以测试入口提交批次，仍须核四项上游业务和后续机会。 |

### 02 原双席与多席重放

[原名 Fuzz](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp)按快照前两名英雄、牌和技能、开局手数、摸牌量、预算及原三组种子运行双席。保留多席组，每组各 30 局逐步复跑。快照含牌区、持续状态、帧进度、请求、计次与随机流。动作池加入主动装入、换装及弃取，按入槽和离槽事实分别统计。复查拒绝前后状态和原请求。还需核逐次合法插牌样本及旧核同轨迹差分。

### 03 生产派发与 04 统一状态

[攻击](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp)先检查门神，再指定接管者。A02 每牌一次，A03、A04、A05 关联同一目标项。补锁定、强命、免杀、应闪、命中、伤害替换和结清续点。保留 008 已验的 A07 命中监听。[锦囊](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp)按目标审查，补改写、群攻、决斗短缺、借刀和五谷。决斗失败先发 N09 再创建伤害。单目标结束和抵消使用独立游标，子窗恢复后继续当前项。

[移牌](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp)补 M16，[延时](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp)补 J09～J11 和演示乐思的目标校验及跳阶段。 [判定](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp)核翻牌、改判和确定。 [伤害](../Source/HeroKillCore/Private/Kernel/HKDamageResolve.cpp)补 H01、H03、H05、H06、H13、H17，锁定后恢复不重复计算减伤。 [濒死](../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp)按过程、轮次和救援席区分 L02～L08。非终局死亡先发 L10，清牌子树结束后发 L11。 [伤害与救援回归](../Source/HeroKillTests/Private/HeroKillS28C09DamageDyingTest.cpp)核一笔两点、零伤与防伤、两轮三次救援及 H07 延后。

[12.01](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp)对照原目标与接管者同时具备监听、无保护、后续转移。 [12.11](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp)核十层与越界来源及因果链。H16 由[上限变更夹具](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp)验证实际变化与相同值。 [同局回归](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp)核 T04 挂起、原号拒绝后恢复、同根预算、D05 一次、替摸、弃后摸一、结束选席及跳席清到期。仍需补齐弃后换牌、同局胜负优先级及 M1～M3 逐项对照。

### 06 隔离对照与回归边界

[隔离探针](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp)在同一进程运行旧核与候选。核对 272 份共用源码字节一致，隔离测试模块关闭合并编译，另有探针和 64 个与第 4 轮基线副本逐字节一致的旧文件。主树相对 `21ded6f` 删除 64 个旧文件。两核固定牌序、双席交闪及放弃对照开局、待闪、收尾的体力、牌区和请求。装备对照实体 1、3、5 依次装入、替换、装马，重复 5 和错席 2 均被拒绝。逐步比较手牌、装备、弃堆、移牌序号与随机流。旧核射程 2→3，马匹修正 -1。

[隔离全量 504/504](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261227_112912_bdcd59/index.json)零失败、警告和漏跑。两核各测 200 次开局到出杀放弃，旧核均值 0.02949 ms、P95 0.04780 ms，新核均值 0.08822 ms、P95 0.15040 ms。旧核出杀通过测试访问器，适用范围为该样本。历史切流前的完成顺序未证实。

### 主树拆旧复验

UE 5.4.3 BuildEditor.bat 退出 0。 [28C-12 定向 12/12](../AutomationReports/Run_20261227_113328_df071d/index.json)及[主树全量 501/501](../AutomationReports/Run_20261227_113348_fa29a5/index.json)退出 0，零失败、零警告、零漏跑。原双席 30 局均终局，装入 130、离槽 102，零截断。综合组 20 局全结束，死亡 43、空手 47、判定 219、雷传递 115、跳阶段 45、回复 36。

生产移牌序号增量 100000，M11、M08、M02 各 33350，20 张守恒。35% 自然判定 100000 次命中 35153，处于 5σ 区间 34246～35754。主树开局、出杀、弃闪 200 次，均值 0.1748 ms、P95 0.2985 ms，预算峰值 2/256。三项 UObject 增量均为零。StaticGuard 扫描 281 文件，最长 944 行，ERROR 0、WARN 0、INFO 12。Kernel 76 文件最长 HKStrikeResolve.cpp 788 行。git diff --check 和 git diff --cached --check 均退出 0。

[隔离首轮](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261227_111335_74eabe/index.json)两项重复推进出牌阶段，修正开局后通过。后续回归暴露零伤误报防伤、乐思自选、摸牌数量参数、旧夹具空数组和延时无懈续点。修正后以本节及隔离全量为最终结果。

### 第 5 轮续作与暂停记录

2026-12-27 16:40 左右，用户要求先保存 CRDocs，后续再继续。以下结果区分已验证版本与最后一批待验源码。基线、范围及审批边界沿用本轮开工记录。

- [用牌前与响应前](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp)接入 C02、C04，合法预检后先开监听窗，恢复时重验用牌输入或响应席。攻击、锦囊、装备、药、即时判定及延时入口接 C02。应闪、决斗、群攻、借刀和无懈接 C04。 [攻击](../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp)补额外攻击 A19， [演示连击](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp)核有效追击一次，放弃及挂起卸装均为零。
- [主动技](../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp)、[特殊交互](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp)和[监听窗](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp)补 S06、S07、S08。原费用牌丢失后重验失败，不执行本体。父子技按实际结清次序发布，实例号与重放机会序号分离。 [回复](../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp)补 H14 拟回复量及上限，恢复后核当前体力。H15 独立根保持父号 0。
- [12.01](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp)覆盖保护失效、C02/C04 挂起、应答席失效、H14 先于 H15、S06 失费及 S07 后续。对已登记 C02 同事实重投，挂起和结清后均不重开。同号异载荷拒绝，预算、请求和手牌保持。 [事实构造器](../Source/HeroKillCore/Private/Kernel/HKAtomicEventModel.cpp)修复无源跳 H08 后 H10 与 H13 同号。
- [同局验证](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp)补取消意图后三流、移牌和次数不变，重提同一实体，死亡优先于轮限。双空优先于轮限，有进展时判满轮。并列死亡用布场夹具验证 TieDeath。弃后挂起恢复核牌顶实体、原号拒绝及同根预算。 [原例 34](../Source/HeroKillTests/Private/HeroKillS13VitalityDamageAndDyingTest.cpp)补重复交药拒绝、两次回复及伤后派发。 [157](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp)补猜测前脱敏、猜错揭示和濒死存活。
- [逐行反查](M6_R5_TRACE.md)增加 127 个改写用例的两侧断言差异。基线和候选行号按文本比较，尚需逐个检查辅助函数、完整输入及禁止副作用。

### 本次隔离对照

[隔离全量 507/507](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261227_163719_4e6a82/index.json)退出 0，零失败、警告和漏跑。此时 272 份共用源码一致，64 个旧文件与基线副本一致。隔离测试模块单独配置。 [探针](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp)新增十种演示牌、原种子首轮及救援分支。两核各 200 次出杀放弃，旧核均值 0.02694 ms、P95 0.02860 ms，新核均值 0.08984 ms、P95 0.09540 ms。

- 双核演示牌使用 7913 固定牌序，验非法输入拒绝、合法提交、盲选、判定、交闪和收尾的牌区、血量及三流。原 30 个种子双核同配置对照双方首回合，装入 30 次、意图取消 83 次及弃牌 59 次。原双席全局在候选内逐动作重放，30 局均终局，装入 130、离槽 102、挂起插牌拒绝 572、过期和错席各 1503。多席 30 局均终局，零截断和故障。
- 原例 34 双席一血承受二点，旧核允许敌方先交药 3，随后自救药 2，血量 1，弃堆 3。候选只问同阵营，敌方药拒绝保留原号，自救后再放弃，血量 0，弃堆 1，结算区 1。两边均放弃时旧核血量 0、弃堆 2，候选血量 -1、弃堆 0、结算区 1。按 [008 B2、B3](../PlanDocs/HK-CORE-008/PROPOSAL.md#L40)核敌方救援限制与终局中断。负血保留和结算区实体去向仍须单独核准。
- [首轮主树](../AutomationReports/Run_20261227_162301_f7ca61/index.json)四项失败，修复独立回复事实定位、主动技预算预留、用药定义和换槽重放。隔离复验另修第二席重复推进、保护能力配置和无源事实号，以上述 507 项为修复后的阶段证据。

### 第 5 轮恢复后验证

2026-12-27 恢复上次暂停时的六份源码后，隔离全量 507 项、主树定向 12 项及全量 501 项通过。继续整改时在双核及同局测试中复现以下问题。

- [开局装配](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp)从牌定义解析回复量、伤害、摸牌、弃取数量和延时属性。双核种子 11400714819309884744 第 12 步原本拒绝合法回复，[修前报告](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261227_232932_cc935c/index.json)保留差异。 [S22](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp)撤掉演示牌参数的重复填写。种子 8709371129856055561 第 71 步空手仍询问连击，按旧核费用资格修正[监听预检](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp)，补手牌足够时确认、空手、挂起卸装和放弃对照。
- [原例 66～68](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp)补十种演示牌连续操作、过拆与顺牵实体、判定、延时、伤害 1/2、摸 2/3、武器射程 1/2 对防御马、非法定义、盲选失效原号重试、零回复药拒绝、回复 2 与多次救援封顶。按 008 B2 改为同阵营救援，第二张药由濒死方本人持有。旧核允许暂存不合法的出牌意图，新核在攻击预检拒绝。 [原例 61、63](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp)核挂起期主动用药、装备、再出杀、结束出牌均拒绝，核原号、进度、预算、牌区、三流和合法重试。 [原例 145](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp)补越界开局、六席发起、二席无懈、无源伤害和求药。 [原例 174](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp)补实局弃牌、超量拒绝和非终局死亡清区，赠送和等换仍限批次夹具。
- [来源变化](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp)核 S01、S03 的实例与世代、双令牌及重复解除。 [装备换槽](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp)核旧 S02 先于新 S01，离槽仅注销当前实例一次。 [攻击预检](../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp)独立检查主动杀自选，修正无视距离绕过自选限制。 [攻击时点](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp)按 006 目录将 A07 置于 A02 后、首项防御前，按攻击号记录用途，命中监听迁至 A15，实际伤害用 H01 对账。 [008 多目标](../Source/HeroKillTests/Private/HeroKill008Test.cpp)保留四案，核两项命中、防伤和首项被技能杀死后次项继续。 [挂起恢复](../Source/HeroKillTests/Private/HeroKillM4ReviewR5Test.cpp)核 A02、A07、出闪、A15、扣血。
- [移牌](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp)先执行 M07 空手补摸再派发 M08 承接。 [响应支付](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp)对闪、决斗和群攻响应按事件号入结算区，支付子树结束后回收剩余底牌。 [出闪挂起](../Source/HeroKillTests/Private/HeroKillS28C08StrikeDefenseTest.cpp)核事件归属、重复交闪拒绝和无 M08。 [决斗](../Source/HeroKillTests/Private/HeroKill008Phase2Test.cpp)核支付、回收各一窗，恢复后仍欠一杀。 [延时](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp)补 J11 留回原席，保留本阶段已处理标记。 [综合回归](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp)逐批核实际传递与新归属，另核留回不重判。

#### 03、04 原场景与同局

[反查表](M6_R5_TRACE.md)逐行列出基线、候选入口、直接断言差异和报告结果。12.12 按完整注册名检查原 30 行的 40 处映射及 05 的 28 个子案。05-A～F 两份用例与 21ded6f 正文一致，保留结构、受控事实和混栈验证。164 项已定位入口、测试和后续复验归属，15 个查询或记录项仍须核实调用及载荷。

[两条基准轨迹](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp)以固定牌序、强命与防伤夹具启动真实出杀。12.03 首弃 2，乙摸 3、4，旧令牌 9001 拒绝，次问 9002、9003，弃 3 后乙余 4，弃堆 2、3、1。12.06 首弃 2 后，承接等待时乙已得 4、5，丙取 2 并回复至 3，次弃 4 后放弃承接。请求依次为 1～6，父弃牌进度 1、1、2，最终乙余 5，丙持 3、2，弃堆 4、1。两局乙均为 4 血，清栈，三流均零增量。

[七席同局](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp)从席 5 先手、跳判定、非法自选、意图取消及重提推进到防伤、补摸、承接、次弃和回合切换。根 18，首弃、承接、次弃请求分别为 2、3、4，预算使用 4，移牌序号 15。旧号拒绝核帧进度、手牌、三流、事实及预留。结清后跳过席 6，席 0 跳出牌阶段，进入席 1。另局核 T01、S04、到期、替摸、弃后恢复、延时跳过、生死与轮限。

#### 02、06 双核对照

[隔离探针](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp)以原 30 个种子、相同双席快照和轮限，采用固定的装备、出杀、交闪、回复、摸牌及弃牌策略。两核均终局，合计 7369 步，最长 906 步。终局前逐步核牌区、体力、行动席、阶段、请求、移牌序号、三流及守恒。装入 60、出杀 759、交闪 564、取消意图 759、弃牌 450。旧核暂存超额意图时核提交拒绝及取消，新核预检拒绝。新核多 522 次无懈放弃，旧核多 15 次敌方求药放弃。两边分别完成询问再核结算。隔离探针上限 4000 步，原 S19B 双跑仍限 500 步。

[移牌差异初测](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261227_234223_3f6d67/index.json)发现 30 局均在首次交闪后出现序号差异，旧核先入结算区再回收。修正后恢复序号逐步相等断言。 [首次复验](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261227_234722_19ab75/index.json)发现决斗多出回收监听，补二次等待与原席续答。 [隔离全量 507/507](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261227_235617_00ef19/index.json)、[主树定向 12/12](../AutomationReports/Run_20261227_235711_0b1626/index.json)和[全量 501/501](../AutomationReports/Run_20261227_235727_e7ca0d/index.json)通过。

两核胜负一致，15 局终局牌区有差异。旧核清走死亡席牌并回收当前杀，候选在 B83 终局中止后保留死亡席牌和结算区的杀。逐实体核对死亡席手牌、装备、当前杀和存活席状态。原例 34 的负血与结算区差异仍需独立核准。B2、B3 依据 [008](../PlanDocs/HK-CORE-008/PROPOSAL.md#L40)。此对照未覆盖全部原例和完整随机动作池。

### 2026-12-28 续作

[原例 53～58](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp)补紧预算、跨根重置、双目标救援与死亡后次项继续、装卸和转移、非法防御重试、停滞与空等待封口、开局失败保留原局及判定回收。[首轮定向](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_071922_5566dc/index.json)显示次席摸牌量与预设不符、判定重洗未发 D07。将夹具改为每回合摸一张，并把重洗纳入[移牌提交](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp)，以[同批投影](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp)预检监听预算，洗牌完成后才开放 D07。 [定向 13/13](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_072141_4d94a5/index.json)通过，含重洗后翻牌前挂起、恢复不重复洗牌。随后补装备变化与故障探针，另行复验。

#### 原例补验与差异

- [原例 59、60、62](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp)复验延时预检、双延时判定、预算封口及根命令。[出杀诊断](../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L469)记录目标、底牌、实际基础伤害、出杀上限、已用次数、所需闪数及响应白名单。固定牌序分别以伤害 3、4 触发预算不足，核首条输入、根号和命令差异。
- [修前定向](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_072534_23aa16/index.json)暴露原例 60 的预算差异。旧例给 2、4 点时分别翻 1、2 张。候选按阶段根、延时帧及每张的无懈和判定计费，2、3、4、5、6 点分别翻 0、0、1、1、2 张。前四档核未结项原位、超限诊断、清栈、无预留及洗牌流不动，4 点另用布场夹具只留一张可判，核次张开始前无 D07、弃牌未回收。[S19A 定向](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_074154_fa7756/index.json)通过。6 点完整结算。依据 [006 的预算规则](../PlanDocs/HK-CORE-006/Steps/28C-05.md#L129)记录实际分配，旧断言差异保留待独审。
- [开局](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp)复制配置英雄到席位状态，[内核](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h)提供内容版本只读查询。原例 23 核局外修改后快照稳定。原例 25～27 核持续状态、非法弃牌、阶段顺序及轮转。原例 28～30 核请求保护、父帧恢复、取消意图、轮限和胜负优先级。原例 31～33 核非法目标、应闪、负伤害修正与防具减伤。原例 37、38 核错误无懈后原号重试、非法弃置零移牌、顺牵与弃装的实体去向。
- [原例 39～42](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp)从手牌正式装马，以额外距离 1 避开双席距离下限，核装马、排除该实体及换马后距离分别为 1、2、1。武器替换后查询射程从 2 到 3。按原牌序翻出黑桃后重复结算延时牌，核只翻一次、跳过出牌一次。红桃命中、黑桃二不在 10～13、移走弃牌后两次双空均不移牌。[隔离 S15 定向](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_073632_b5ee75/index.json)四项通过。原例 42 的失败计数与原因文本仍需单独对照。

- [原例 80～83](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp)保留独立伤害测试，另按原双席、24 张牌、起手二张及首轮摸一张从正式出杀进入。80 原预算 1，候选以杀和伤害各一格计 2。禁用时扣血并收尾，启用时在第三格预留失败，扣血前封口。81 核攻击者自用、受伤者对攻击者、攻击者延后选人。空费用拒绝保号，牌区、预算、次数及三流不变。本人重提后费用入弃堆，指定席取得牌顶。82 受伤者自救后原攻击者才收到确认。83 攻击者先自动摸牌，受伤者仅确认受伤技能，错误的伤害来源监听零计次。按 008 同阵营求药，旧例敌方放弃步骤有差异。[伤后定向 5/5](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_074919_a3d723/index.json)通过。

#### 2026-12-28 最终回归

Windows、UE 5.4.3、VS 2022 14.38.33145、SDK 10.0.19041.0。两份工作区均运行 `Tools/Scripts/BuildEditor.bat`，编译退出码 0。分别执行 `Tools/Scripts/RunHeadlessTests.bat`，主树另加 `--filter StartsWith:HeroKill.S28C12.`。报告按完整名称核对，均无失败、警告、漏跑或未结束项。

| 工作区 | 结果 | 检查范围 |
| --- | --- | --- |
| 隔离副本 | [507/507](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261228_074933_7074f7/index.json) | 主树全部用例及演示牌、装备、性能、救援、固定种子全局、出杀六个双核探针 |
| 主树定向 | [12/12](../AutomationReports/Run_20261228_075025_ac2e0f/index.json) | 28C-12 全部注册名 |
| 主树全量 | [501/501](../AutomationReports/Run_20261228_075039_4f1c4a/index.json) | 与上次 501 项同名，涵盖[批准基线 483 项](../../HeroKill_M6R4_1798299173483/baseline/AutomationReports/Run_20261226_233457_8d2ec8/index.json) |

共用源码 272 份逐字节一致。隔离副本单独调整测试模块编译配置，保留 64 个旧文件并逐字节对照批准基线。主树按 `git diff --name-only --diff-filter=D 21ded6f -- Source/HeroKillCore/` 复核这 64 个文件均已移除。历史切流与拆旧顺序仍缺证据。

- 原名 S19B 双席 30 局均终局，装入 130 次、离槽 102 次。挂起插牌 572 次，过期及错席各 1503 次。综合模糊测试 20 个种子均终局，含 43 次死亡、219 次判定、115 次雷传递、45 次跳阶段和 36 次回收。七席同局复验根 18、请求 2、3、4、预算 4、移牌 15。
- 生产移牌序号增量 100000，M11、M08、M02 各 33350，20 张守恒。35% 自然判定 100000 次命中 35153，落在 5σ 区间 34246～35754。主树 200 次均值 0.0722 ms、P95 0.0742 ms，预算峰值 2/256。以上三项 UObject 增量均为零。隔离同机各 200 次，旧核均值 0.02799 ms、P95 0.02980 ms，候选均值 0.09840 ms、P95 0.10620 ms。候选满足 5 ms 绝对门限。
- `Tools/Scripts/StaticGuard.bat` 扫描 281 个文件，最长 944 行，ERROR 0、WARN 0、INFO 12。Kernel 76 个文件，最长 HKBattleFlowKernel.cpp 797 行。`git diff --check` 和 `git diff --cached --check` 均退出 0。工作区状态未列出构建产物。
- [逐行反查](M6_R5_TRACE.md)对照 174 个原名、159 行和 164 项目录。12.12 报告的 68 条映射均指向本次全量通过的用例，含原 30 行的 40 处映射及 05 的 28 个子案。47 个原例正文相同，127 个改写。直接断言差异已列明，辅助函数和各分支仍需逐项核对。

#### 尚待核对

| 编号 | 未闭合的验收内容 |
| --- | --- |
| 01 | 继续按原输入、时点、结果和副作用核改写例，优先核 42、60、73、80、87、96、108、157、159、161、170、174。保留原例 34、60、80、82 的差异及日志、计次和来源证据。 |
| 02、06 | 固定策略双核 30 局合计 7369 步，胜负一致，15 局终局牌区有差异。继续核 B83 清理与原例 34 的负血、救援和结算区差异，补完整随机动作、请求与帧内容、非法操作及其后续状态。历史顺序仍未证实。 |
| 03 | 核 M01、C01、C15、A01、S10、S11、P01～P04、Q01～Q05 的查询或记录载荷。按原 30 行和 05-A～F 对照实际副作用、挂起、恢复及差异。 |
| 04 | 七席链及其他同局场景已分别验证，仍须按 008 对照 M1～M3 的同局状态、预算和续点。 |

本轮停在 M6。保留第 4 轮独审结论，继续按[整改清单](M6_R5_REMEDIATION.md)逐项补证。等价验证完成后再复验拆旧与五项门禁，交独立 L2。

### 第 5 轮早期记录与门神保护时序

### 补充：原例 73 的来源和额度对照

[原例](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) 73 对照基线 `21ded6f` 的 `HeroKillS20SkillActivationTest.cpp`：首窗必须按优先级依次询问按发动计次、按成功计次来源，失败后第二次只询问后者，两个窗口均结清，第三次同回合触发后没有请求。候选使用 `OnPhaseStart` 的真实阶段推进代替原受控时点，仍须由独审判断时点等价。

在[候选原名测试](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp)补三次 `PromptKey` 来源断言、前两次结清、第三次实际推进且仍在同回合、无请求和技能随机流不增。原计次与强制分母断言保留。UE 编译退出 0，[定向 1/1](../AutomationReports/Run_20261227_073347_63e476/index.json)通过。此结果不能核销 M6-R1-01 的其他原例。

补充断言后[全量回归 501/501](../AutomationReports/Run_20261227_073444_382c9d/index.json)，零失败、警告、未跑及进行中；`StaticGuard.bat` 扫描 281 文件，`ERROR 0 / WARN 0 / INFO 12`。该报告不证明未覆盖的装备或双核差分已完成。

### 早期装备入口核查

核查 `FHKBattleFlowKernel` 公开入口、内核移牌调用与原名 Fuzz：未找到玩家在出牌阶段从手牌主动装入装备槽的正式入口；[Fuzz](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp)当前仅检查既有装备，测试布场使用受限直移。唯一移牌写点和装备来源同步已有实现，但这本身不证明主动装备、同槽替换、监听更新与恢复链已贯通。该发现影响 39、87、108 与 02 的真实装备对照，仍需进一步追查并按批准规则打通后验证；目前不能以夹具直移核销，也未判断完整正式 UI 或 AI 可达性。

按[用户确认的整改清单](M6_R5_REMEDIATION.md)处理 M6-R1-03 的一个子案，其他子案仍未完成，尚不能送审或核销本项。依据 [006 A03](../PlanDocs/HK-CORE-006/CATALOG.md#a03)“先检查保护”。[攻击续体](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp)先查门神，再发布目标改变和接管者的指定；未保护的目标仍正常收到指定。保留同一目标项和沉鱼后续转移。上轮先发布原目标 A03，导致原目标也有监听时可在保护检查前响应。

[12.01 测试](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp)使原目标和接管者同时具备可选监听，核对首问接管者、原目标未摸牌、A03 目标为接管者和转移目标、两次 A05 与实体守恒；另验无保护时原目标可响应，且不发生 A05。失效保护、保护状态变化与同事实重入仍待补。测试使用内核配置夹具，未证明正式英雄装配链。

- UE 5.4.3 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`、MSVC 14.38.33145：`BuildEditor.bat` 退出 0。
- [定向 12/12](../AutomationReports/Run_20261227_072852_8b9f95/index.json)在补无保护对照前运行；补充对照后的[全量 501/501](../AutomationReports/Run_20261227_072954_5f27e8/index.json)退出 0，零失败、零警告、零漏跑。
- `StaticGuard.bat`：扫描 281 个手写文件，最长 944 行；`ERROR 0 / WARN 0 / INFO 12`。本次攻击文件 799 行。`git diff --check`、`git diff --cached --check` 退出 0。
- 01、02、03、04、06 保持 OPEN；原 174 项逐断言、164 项实际派发、统一状态及旧新核完整差分均未完成。保留第 4 轮独审 `REJECTED`，未做桌面 UI、AI 整局或 Shipping 验证，未提交。

- **任务目标**：Step M6 — 新内核统一战斗状态、M1～M5 跨阶段贯通、`M2-D04` 跨层持久化复验、174 项既有测试逐名等价迁移、28C-12 全部 12 行（累计核销 HK-CORE-006 全部 159 行与 164 项原子时刻目录）、新内核 `S19B.Fuzz`、10 万次生产写点守恒/5σ/确定性重放/同机性能门禁、Kernel 单一职责拆分（单文件严格 `< 800` 行）、正式切流与拆除全部 64 个旧战斗实现文件。
- **基线提交**：`21ded6f`（分支 `codex/architecture-eval`，M5 第 9 轮独立 L2 复审通过，483/483 全绿）
- **当前轮次**　Step M6 第 4 轮，2026-12-27，L2。执行者自测完成，交独立复审。01、02、03、04、06 仍按 OPEN 交接。第 3 轮独审结论见 [REVIEW](REVIEW.md)，第 1 轮见[归档](archive/2026-12-26_StepM6_第1轮切流与独立审核/INDEX.md)。
- **确认与范围**　[开工确认](STATUS.md#m6-第-4-轮开工确认)于 2026-12-26 23:31:46 +08:00 记录，先于第 4 轮代码修改。用户确认按复盘方案实施，暂不提交，停在 M6。旧工作树已拆旧，本轮将 21ded6f 和保留 64 个旧文件的候选分别在独立副本构建，再复验主工作树。历史切流前的确认顺序仍无证据。
- **原断言及入口**　[原名与全链反查](M6_R4_TRACE.md)列出 174 个原名、159 行、原 30 行的 40 处映射、164 项目录及 05-A～F 对照。按 [007](../PlanDocs/HK-CORE-007/VALIDATION.md#L90)、[008](../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)、[009](../PlanDocs/HK-CORE-009/PROPOSAL.md#L119)、[010](../PlanDocs/HK-CORE-010/PROPOSAL.md)与 [006](../PlanDocs/HK-CORE-006/Steps/28C-12.md)核对。表中行号支持反查，等价性须按实际分支判定。

## 第 4 轮实施与自测

[第 3 轮停工复盘摘要](#一停工复盘摘要rules-第九条)见本文第 3 轮原文。

### 03、04　目标、伤害与回合

[修前反例](../AutomationReports/Run_20261226_233946_cfb880/index.json)中 12.01 未对门神接管者询问，沉鱼转移后缺指定事实，群体锦囊次项提前审查。12.06、07 已通过。修法以目标项和真实续点为准，原 A03 批量游标移除。

- [攻击](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L255)按项检查存活、指定和接管，改目标时发布 A05，再对新席发布 A03。记住已处理席位，恢复时重验。 [锦囊](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L132)逐项审查 N01，[无懈](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L48)记录询问、提交、关闭，按层与候选续点防重。[12.01](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L134)验证接管与转移共用项号，首项确认后次项未提前发布，旧号被拒，实际监听一次。仍须核对保护优先级、重叠、各类失效和无懈挂起。
- [伤害](../Source/HeroKillCore/Private/Kernel/HKDamageResolve.cpp#L137)由普通攻击、锦囊和技能共用。原逻辑仅凭外部目标表进入转移，普通攻击未传表。无表时按受击者能力和支付条件重验，有表沿用批准夹具范围。转移提交后记录 H04 的原来源、转移者及受伤席。[12.09](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L335)分局验证防御出闪清空手牌、补牌、黑判、缺费原号重试、外层结清、反击致发起者非终局死亡及次项停止。核对同局守恒。未完成全部正式英雄专项条件。
- [12.06](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L403)只读检查实际攻击项和已弃张数，三段等待对应 1、1、2，拒绝旧号不动游标。[12.07](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L146)改核 D07、D05 与原牌最终归属，去掉 M02 代证。[12.11](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L503)实际换辅槽、逐次确认，比较各席视图及根、父、事件号和事实顺序。12.12 核完整注册名，另对照全量报告。原 30 行全部子案的业务等价仍需反查。
- [回合](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L375)用同一内核走 D01 替摸、T06 弃后确认、T08 选席。 [注册](../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuth.cpp#L90)限定可选 T08，[确认](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp#L320)拒绝无效席位后原号重试。席 1 跳过仍清到期状态，席 2 实际画地红桃与非红桃判定分别核跳过标记及消费。保留独立结构测试。M1～M3 其余业务断言与受控路径差分仍待核。

### 01、02　原名与模糊回归

- 39 恢复九类演示牌。51 移除测试自判，真实 H08 窗口先挂起再卸装、确认时封锁或嵌套伤害致死，生产日志区分失效原因，空耗次、零技能抽数，后项仍询问。装备初始布场和卸装使用既有夹具。64、65 共用 [M4 白名单](../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L66)真实响应、预算截断、请求保留及三路诊断。88 补故障后牌区、血量、输入冻结。
- 96 用原牌定义 CARD_DRAW 和零底牌化牌走摸一张，保持弃堆不变。108 补黑判及装备底牌被闪，109、110 用演示快照装配谋士及先锋，核费用、摸牌顶、回合重置及 3500bp 暴击双分支。125 核攻防次序、成功、计次与追加子效果。127 读取有效定义的 Damage 原值 1，取消只读预览后核零移牌、零抽数、零计次。
- 155 补逐席公开池，157 补同级自选、五谷顺序，159 补暗拼点与诀别、鸩杀，161 补强运第二闪，173 补防具原号重试及双底牌决斗杀的 C05/C07。174 核四种排除原因与诀别先行。170 [锦囊监听](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L197)按 C03 区分仿用与转化，执行原生、转化、无懈及群攻仿用，去掉缺牌跳过。原例普通锦囊仿用仍有差异。
- [S19B](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L68)增加逐步装备槽与距离、拒绝前后实体及请求、预算和来源计次快照，单列错席结束出牌及挂起时可用牌插入。三组 30 局终局，双跑一致，零截断、超限、故障。合法推进 3137，过期序号和错席应答各 814，错席结束出牌 916，挂起插牌 139，终局后 30。原名跳阶段 0。综合 20 局均结束，死亡 43、空手 47、判定 219、雷传递 115、跳阶段 45、回复 36。按 M03 批号、原实体及新席对账，保留全部弃牌、目标和选项令牌。此前 575 为相关事实条数。
- **待核边界**　47 份正文相同，127 份改写或拆分，逐断言等价仍未全部证明。73 实际来源与序列、84 启用态不可执行、87 攻防光环与手牌上限、90 子时点、96 花色与类别、97～108 真实牌表及装备命中注销与判定收益、127 原意图取消、161 狼牙锁定、170 普通锦囊仿用等仍需补齐。Fuzz 使用演示牌堆和手配能力，装备一致性查询已加入，尚缺实际装备命中计数及原英雄配置对照。

### 06　隔离差分与工程门禁

| 阶段 | 实测 |
| --- | --- |
| 批准基线 | [21ded6f 独立副本](../../HeroKill_M6R4_1798299173483/baseline/AutomationReports/Run_20261226_233457_8d2ec8/index.json) 483/483，含 174 原名与 147 行。 |
| 保留旧核 | [隔离副本](../../HeroKill_M6R4_1798299173483/pair/AutomationReports/Run_20261227_001503_80c469/index.json) 502/502。另含 [双核对照](../../HeroKill_M6R4_1798299173483/pair/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp)，基线旧核 64 文件按字节保留，隔离测试模块关闭 Unity。修复配装实现内部命名冲突，测试夹具改名为 FHKLoadoutTestRequest 以消除旧核同名链接冲突。 |
| 拆旧候选 | [主工作树全量](../AutomationReports/Run_20261227_065240_a444b7/index.json) 501/501，[28C-12 定向](../AutomationReports/Run_20261227_065423_639d37/index.json) 12/12。两份报告均零失败、零警告、零未跑、零进行中。隔离副本仅多双核对照，基线 483 个名称全部保留。 |
| 压测 | 生产移牌 MoveSeq 增量 100000，M11、M08、M02 各 33350，20 张守恒。35% 自然判定 100000 次命中 35153，区间 34246～35754。双席开局、出杀、弃闪 N=200，均值 0.0499ms，P95 0.0510ms，峰值预算 2/256。三项 UObject 增量均为 0。 |
| 工程 | UE 5.4.3 Win64 Development，UE5_ROOT 为 D:/Ga/UEEngine/UnrealEngine-5.4.3-release，MSVC 14.38.33145，SDK 10.0.19041.0。BuildEditor.bat、RunHeadlessTests.bat、StaticGuard.bat、git diff --check、git diff --cached --check 均退出 0。静态扫描 281 文件，ERROR 0、WARN 0、INFO 12。Kernel 76 文件最长 HKStrikeResolve.cpp 799 行。工作树核对无构建产物，64 个旧文件删除。 |

隔离与主工作树 272 份源码逐字节一致，按相对路径、零字节及内容顺序汇总 SHA-256 为 f5f732bc9fd6b035e794a79dc01666ebe0c2adeb0bd0dd272e02febafb680c2f。范围排除隔离测试模块构建配置、额外对照用例及保留的 64 个旧文件。双核沿 S15 原始牌序比较出牌前、待闪、收尾，交闪与放弃两种动作的体力、逐席手牌、摸弃堆、结算区、等待席和三流均一致。放弃后体力 4/3、弃堆 1，交闪后 4/4、弃堆 2。此差分限两个场景，尚缺全业务逐断言及旧核同轮性能对照。

**失败留证**　[目标时序](../AutomationReports/Run_20261226_233946_cfb880/index.json)、[防御链](../AutomationReports/Run_20261226_235340_ab311a/index.json)、[谋士](../AutomationReports/Run_20261226_235650_4e0dbe/index.json)、[锦囊](../AutomationReports/Run_20261227_000350_e06ad0/index.json)、[无懈](../AutomationReports/Run_20261227_000650_55551d/index.json)、[选序](../AutomationReports/Run_20261227_000751_387224/index.json)、[零底牌](../AutomationReports/Run_20261227_001102_abb3b9/index.json)均保留。中间一次 S28B 定向因测试用配装查询取普通授权返回空指针，进程退出 3，已改为注册表查询并检查空值。误用过滤条件 HeroKill.S1 未发现用例，后续按正式全量及定向重跑。最终报告以本轮上表为准。

**独审边界**　164 项中 48 项仅定位相关流程，H16 上限变化夹具待核。79 项缺直接测试枚举引用，仍须核实间接入口与派发正反例。05-A～F、原 30 行与统一状态有映射，逐子案对照仍有缺口。按 010 核实正式可达性和实际影响。05、M2-D04 保留核销，M5-R1-03、M5-R8-10 及 M2-D05 按 [延期清单](DEFERRED.md)执行。未验真人 UI、AI 整局、完整正式内容和 Shipping。

---

第 3 轮完整实施记录见[归档](archive/2026-12-26_StepM6_第3轮整改与独立复审/IMPLEMENTATION.md)。
