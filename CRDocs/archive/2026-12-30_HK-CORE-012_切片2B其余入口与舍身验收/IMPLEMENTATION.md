# 执行记录归档：HK-CORE-012 第 1 轮（切片 2B）

### 第 2 步切片 2B 执行明细与门禁证据（2026-12-30｜送审 `READY_FOR_REVIEW`）

#### 2B 核心改动（零新增第 13 种业务帧，零栈上 `OutResult` 悬垂引用，全 `Kernel/` 严格 `< 800` 行）

1. **两类暂存无普通 `D05` 唯一口径（`Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp`）**：移除 `if (bToSettlement) EmitDrawFact(D05, ...)`；五谷公开池（`HKTrickFlow.cpp:680`）无普通 `D04/D05`，舍身私密暂存（`SettlementPrivateAssign`）仅发待分配 `D04`（`Participants.AffectedSeat = INDEX_NONE`）及 `M03/M04/M18`（无 `D05/M11/M12`），交付经 `CommitCardMove` 发 `M11/M12/M06` 与唯一 `S17` 且不补普通 `D05`。
2. **统一宿主槽与回执辅助（`HKBattleFlowContexts.h`、`HKBattleFlowKernel.h`、`HKBattleFlowCardIO.cpp`）**：
   - 将 `EHKDrawRequestPhase`/`FHKDrawReceipt`/`FHKPendingDrawRequest` 前移至 `HKBattleFlowContexts.h` 顶部，并挂载至 `FHKStrikeContext`、`FHKDamageContext`（含 `PendingDrawGreedRecord`/`bPendingDrawGreedValid`）、`FHKJudgmentContext`、`FHKDelayedSettleContext`、`FHKWindowContext`（含 `bPendingDrawIsLoadout`/`PendingDrawListenerCand`/`bPendingDrawCountOnSuccessOnly`/`bPendingDrawQuotaReserved`）、`FHKSpecialInterContext`，同步计入 `GetInnerAllocatedBytes()`。
   - `BeginSuspendableDraw` 对 `SettlementPrivateAssign` 将 `D04.Participants.AffectedSeat` 置为 `INDEX_NONE`；`ContinueSuspendableDraw` 的 `ResolveLiveSlot` 完整覆盖全部 7 类宿主帧（`TrickResolve`/`PostEventWindow`/`DamageApply`/`JudgmentFourStep`/`DelayedSettle`/`SpecialInteraction`/`StrikeAttack`）及根续点。
   - 新增 `ReleasePendingDrawQuotaIfReserved` 与 `FinalizeWindowPendingDraw` 统一管理窗口摸牌回执消费与成功计次逻辑预占释放；`HKBattleFlowKernel.cpp` 的 `ReleasePoolSlot(PostEventWindow)` 同步调用 `ReleasePendingDrawQuotaIfReserved` 防止中止/故障漏释额度。
3. **其余 8 处 `CommitDrawCards` 入口全部切入可挂起摸牌（核实全 `Kernel/` 仅剩 `CommitDrawCards` 定义、`ContinueSuspendableDraw` 唯一调用及排除项五谷 `HKTrickFlow.cpp:680`）**：
   - **监听摸牌**（`HKWindowListenerExecution.cpp` + `HKBattleFlowWindowStep.cpp`）：`bCountOnSuccessOnly` 在发 `D04` 前先记入 `PendingOnSuccessQuotaReservations`（防同来源最后额度嵌套竞争），回执结清后再扣一次或零张释放；**严格遵守 `012-R3-N1`**：`StepWindowFrame` 恢复 `PendingDraw` 与调用 `FinalizeWindowPendingDraw` 排在 `RunLoadoutEffects` 与 `!SettlingSkill.IsEmpty()` 发 `S08` 之前。
   - **杀之贪**（`HKBattleFlowCombatProb.cpp`）：保存 `PendingDrawGreedRecord`，待 `PendingDraw` 回执后依真实 `DrawnEntityIds.Num() > 0` 结清 `P04`（等待中牌堆被抽空记未生效，不误判为成功）。
   - **配装 `EFF_DRAW_CARDS`**（`HKLoadoutFlow.cpp`）：置 `bPendingDrawIsLoadout = true` 走 `Window->PendingDraw`，回执结清时执行 `bLoadoutApplied |= bDrawnAny`（零张不覆盖此前成功、不制造成功）。
   - **普通主动技与根级追加摸牌**（`HKBattleFlowKernel.cpp`）：`Advance()` 根续点顶部先续跑 `RootCont.PendingDraw`（跳过 `Draw_AfterD04` 回合摸），再续跑主动技追加效果与 `S08`。
   - **攻击杀内追加 `APPEND_DRAW`（`012-R3-N1`）**（`HKBattleFlowCombatProb.cpp` + `HKStrikeResolve.cpp`）：将重复逻辑收口为公共助手 `HandleStrikeAppendedSubEffectStep` 并修复末尾 `APPEND_DRAW` 恢复路径，`HKStrikeResolve.cpp` 由 **791 行缩减至 771 行**。
   - **判中补摸**（`HKJudgmentFlow.cpp`）、**受限延时补摸**（`HKDelayedFlow.cpp`）、**两段式舍身**（`HKSpecialInteractionFlow.cpp`）：均在步进入口续跑 `Ctx->PendingDraw`，舍身等待期间绝不视作双空，回执填 `PendingDrawnIds` 后才入 Step 1 发布唯一 `S16`。

#### 2B 新增验证与同版门禁核验结果

- 新增 `Source/HeroKillTests/Private/HeroKillHK012Draw2BTest.cpp`（433 行，4 个专项用例）：
  1. `HeroKill.HK012.2B.ListenerDrawReceiptAndQuotaContention`（`D04` 等待不提前发 `S08`、实得扣 1 / 双空释放不扣、同来源最后额度嵌套竞争防重入）；
  2. `HeroKill.HK012.2B.GreedDeferredFinalizeOnEmptyDuringD04`（有牌成功结 `P04` vs `D04` 等待抽空牌堆按未生效结 `P04`）；
  3. `HeroKill.HK012.2B.LoadoutActiveAppendedJudgmentDelayed`（普通主动技、攻击末尾 `APPEND_DRAW_1`、配装 `EFF_DRAW_CARDS`、判中补摸、自定义延时补摸 5 路全部 `D04` 挂起与回执结清）；
  4. `HeroKill.HK012.2B.DirectAssignTwoStageAndHarvestNoD05`（舍身待分配 `D04.AffectedSeat == INDEX_NONE`、暂存零 `D05/M11/M12`、异席 `2×M11+2×M12` / 同席 `2×M11+1×M12` / 双空零 `S16/S17/D05`、五谷公开池零 `D04/D05`）。
  - 首轮编译 3 处 API 笔误及 3 处夹具参数（主动技 `bMandatory`、延时跳过无懈、舍身授权实例号）已修正后重编通过。
- **时间戳同版核验**：`Core` 源码 `17:12:37` → `UnrealEditor-HeroKillCore.dll` `17:18:21`；`Tests` 源码 `17:20:33` → `UnrealEditor-HeroKillTests.dll` `17:20:44`；全量报告 `Run_20261230_172106_b95fe3/index.json` 生成于 `17:21:54`。
- **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（0 错误 0 警告）。
- **定向无头回归**：`RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.2B` 退出码 **`0`**，报告 `AutomationReports/Run_20261230_172044_855ed0/index.json`：**`4/4`** 全绿。
- **全量同版无头回归**：`RunHeadlessTests.bat --filter StartsWith:HeroKill` 退出码 **`0`**，报告 `AutomationReports/Run_20261230_172106_b95fe3/index.json`：**`518/518`** 全 `Success`（`succeeded=518 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`，相对 2A 的 `514` 精确新增 4 项、0 缺失）。
- **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 **292** 文件，最长 **990** 行，`ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` **81** 文件严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKStrikeResolve.cpp` **771**、`HKSpecialInteractionFlow.cpp` **765**、`HKLoadoutFlow.cpp` **764**、`HKJudgmentFlow.cpp` **743**、`HKBattleFlowKernel.h` **743**）。
- **Git 洁净与后续边界**：`git diff --check` 与 `git diff --cached --check` 均为 **`0`**；未进入第 3 步（3A～3D），未执行 `git commit`。
