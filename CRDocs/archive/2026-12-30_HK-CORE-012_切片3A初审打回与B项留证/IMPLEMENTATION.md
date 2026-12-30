# 归档执行记录（切片 3A 初审）

### 第 3 步切片 3A 执行明细与门禁证据（2026-12-30｜送审 `READY_FOR_REVIEW`）

#### 修前失败证据（规则第 9 条：先于修改生产代码捕获）

- 新增 `Source/HeroKillTests/Private/HeroKillHK012BItem3ATest.cpp`（674 行，3 个专项测试：`ClaimSettlementBaseCardSubtreeAndBounds`、`M09ValidDiffSeatOwnerOnly`、`DelayedNullifyPindianPostMoveAndExclude`）。
- 修前运行：`RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3A`，退出码 **`255`**，报告 `AutomationReports/Run_20261230_173244_1b45a4/index.json`（`succeeded=0 / failed=3`）：
  1. `ClaimSettlementBaseCardSubtreeAndBounds`：单底伤害 `H09` 后未挂起于 `M11`/`M12` 监听确认，父动作 `A17` 已提前完成（`1 != 0`），`SK_3A_ON_M11`/`SK_3A_ON_M12` 未执行（HP `3 != 4`、手牌 `3 != 4`），且结算底牌误发 `M09 == 1`；
  2. `M09ValidDiffSeatOwnerOnly`：探囊/借刀夺武器正例通过（`M09 == 1`），但五谷公开池（`M09 == 2`）、弃牌承接（`M09 == 1`）及直接无主区 `DrawPile`/`DiscardPile`/`Settlement` `StealTake`（各 `M09 == 1`）全部误发 `M09`；
  3. `DelayedNullifyPindianPostMoveAndExclude`：延时抵消离区（`3A`）与延时判完离区（`3C`）未挂起 `M17`，拼点结算回收（`3E`）未挂起 `M02`。（注：修前 `3D` 夹具缺 `TargetSeats = {0}` 及 `3B` 过滤判定翻牌 `M18/M02`，已同步修正测试夹具断言使其严格指向 `ThunderExplode` 与 `ThunderId` 回收。）

#### B 项治本改动（全 `Kernel/` 严格 `< 800` 行，零新增第 13 种业务帧）

1. **`Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp`（419 行，第 288 行）**：`ClaimSettlementBaseCard` 的 `CommitCardMove` 由 `false` 改为 `true`，沿既有预演、预算、去重和调度入口驱动真实 `M11`/`M12`/`M06` 获得子树；`ExecuteWindowListenerAction`（第 396 行）按世代重取 `Pools.Window.Find` 后再写 `bSkillApplied` 与消费 `bCountOnSuccessOnly` 额度；`StepWindowFrame`（第 112/242 行）通过 `HasPushedChildAbove` 确保等待结束后才恢复父动作。保留 `ResolveSettlementOwnerEventId`（仅查本事件/显式 `LogicalCardId`，不回取外层牌、不重复回收、不整取同事件结算区），完整保留 `HeroKillS28C12FullChainA_Test.cpp:560-617` 与 `HeroKillM4KernelHardeningA_Test.cpp:814-835` 原有断言。
2. **`Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp`（589 行，第 328–332 行）**：修正 `StealTake` 产生 `M09` 条件为 `Input.Reason == EHKCardMoveReason::StealTake && bLeftSeatZone && Rec.ToLocation.OwnerSeat != INDEX_NONE && Rec.FromLocation.OwnerSeat != Rec.ToLocation.OwnerSeat`，严格排除无主区、五谷、弃牌承接与结算底牌，保留探囊与借刀夺武器正例。
3. **`Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h`（619 → **623** 行）**、**`HKDelayedFlow.cpp`（639 → **677** 行）**、**`HKNullifyFlow.cpp`（239 行）**、**`HKSpecialInteractionFlow.cpp`（765 → **769** 行）**：修复确认存在合法后置事实漏调度的 6 处生产入口，并补齐防重恢复状态与 `HasPushedChildAbove` 守卫（见下表）。

#### 5 处 `CommitCardMove(..., false)` + 3 处 `RecycleSettlementCardsForEvent(..., false)` 逐项留证（附五谷公开池）

| 分类 | 当前位置（1A 前参考行号） | `Reason / ReasonTag` | 实际产生的事实 | 可订阅性 | 恢复点与防重措施 | 裁定与依据 / 正反例 |
| --- | --- | --- | --- | --- | --- | --- |
| 移牌 1 | `HKDelayedTestSupport.cpp:161`（原 `HKDelayedFlow.cpp:367`） | `UseCard / TestOnlyPlaceDelayed` | `M02, M03, M04, M16`（及源区 `M05/M06/M13/M17`） | 仅 `#if WITH_DEV_AUTOMATION_TESTS` | 无（测试开场布场前调用） | **保持 `false`（排除）**：开发态布场辅助函数，开启窗口会污染测试前置条件、预算与触发轨迹；反例见 `3F`（登记 `M16` 强制摸牌后仍 `M16==1`、牌堆不变、无开放请求）。 |
| 移牌 2 | `HKWindowListenerExecution.cpp:288`（原 `261`） | `StealTake / ClaimSettlementBase` | `M02, M03, M04, M11, M12, M06`（修后无 `M09`） | **是**（`After` 族） | `ExecuteWindowListenerAction` 按世代重取 `Pools.Window` 写 `bSkillApplied` 与额度；`StepWindowFrame` `HasPushedChildAbove` 挂起父窗 | **已改 `true`**：B 项核心门禁，真实获得子树必须等待结束后才恢复父动作；正反例见 `ClaimSettlementBaseCardSubtreeAndBounds`（`1A/1B/1C`）。 |
| 移牌 3 | `HKDelayedFlow.cpp:390`（原 `527`） | `SettlementFinish / DelayedNegatedDiscard` | `M02, M03, M04, M05, M17`（清延时绑定，无 `M08`） | **是**（`After` 族） | 调前已清 `Ctx->bWaitingNullify = false` 且牌已离判定区；已统一覆盖雷与非雷两条抵消分支的 `Faulted / Terminal / HasPushedChildAbove` 与重取 `Ctx`，恢复后直达 `J11/J10` 不重开无懈或判定 | **已改 `true`**：与同文件 `PassThunder`（第 311 行）口径一致；测试见 `3A` 及 `NullifiedThunderPassSuspendsBeforeJ11AndJ10`。 |
| 移牌 4 | `HKDelayedFlow.cpp:467`（原 `600`） | `UseCard / ThunderExplode` | `M02, M03, M04, M05, M17, M18`（未设 `LogicalCard`，无 `C03`） | **是**（`After` 族） | `FHKDelayedSettleContext` 新增 `bPendingThunderDamage`（先置位后移牌）；窗口结束后清位并分流：存活则 `BeginDamageInternal`，**宿主非终局死亡则调 `RecycleSettlementCardsForEvent`（第 553 行）回收至弃堆**，杜绝滞留泄漏与重复伤害 | **已改 `true`**：消除雷爆入结算漏调度 `M17/M18/M05`；测试见 `3B` 与 `ThunderDeathInM18WindowRecyclesSettlement`。 |
| 移牌 5 | `HKDelayedFlow.cpp:498`（原 `636`） | `SettlementFinish / DelayedFinishDiscard` | `M02, M03, M04, M05, M17`（清延时绑定，无 `M08`） | **是**（`After` 族） | `FHKDelayedSettleContext` 新增 `bPendingDelayedPostDiscard` 与 `PendingDelayedJudgeOutcome`（先存后移牌）；窗口结束后清位再处理 `ScheduledSkipPhases` 及测试补摸 | **已改 `true`**：消除普通延时判完离区漏调度 `M17/M05`；测试见 `3C`（停在 `M17`，恢复后 `T07==1` 恰跳过出牌 1 次）。 |
| 回收 1 | `HKDelayedFlow.cpp:511`（原 `685`） | `SettlementFinish / SettlementFinish`（雷伤后回收） | `M02, M03, M04`（无 `M08`） | **是**（`After` 族） | 调前已清 `Ctx->bWaitingThunderDamage = false`；补 `if (Outcome != Faulted) SealFault` 及 `Faulted / Terminal / HasPushedChildAbove` 与重取 `Ctx`，恢复后直达 `J10` | **已改 `true`**：与全仓库其余 `RecycleSettlementCardsForEvent(..., true)` 一致；测试见 `3B`（雷牌入弃堆停在 `M02`，恢复后 `J10==1` 无二次伤害）。 |
| 回收 2 | `HKNullifyFlow.cpp:45` | `SettlementFinish / SettlementFinish`（无懈回收） | `M02, M03, M04`（无 `M08`） | **是**（`After` 族） | 第 42–43 行已先清 `PendingRecycleNullifyEventId/Seat`，补 `if (Outcome != Faulted) SealFault` 并沿用 `Faulted / Terminal / HasPushedChildAbove` 与重取 `Ctx` | **已改 `true`**：对齐 `HKBattleFlowCardIO.cpp:188,198`；测试见 `3D` 与 `RecycleBudgetFaultPreservesCode`。 |
| 回收 3 | `HKSpecialInteractionFlow.cpp:363` | `SettlementFinish / SettlementFinish`（拼点回收） | `M02, M03, M04`（无 `M08`） | **是**（`After` 族） | 调前先推进 `FrameStack[FrameIdx].Step = 3U`，补 `if (Outcome != Faulted) SealFault` 及 `Faulted / Terminal / HasPushedChildAbove`，恢复后直接返回 `Completed` | **已改 `true`**：对齐全仓库回收调度口径；测试见 `3E`（拼点回收停在 `M02`，恢复后两牌入弃堆、无 `M08`）。 |
| 附：公开池摸牌 | `HKTrickFlow.cpp:680`（`CommitDrawCards`） | `HarvestReveal / HarvestPoolReveal` | `D06/D07/D08, M03, M04, M18`（无普通 `D04/D05`） | 公开暂存无获得（留 **3B** 帧栈化与 `N12`） | 切片 3A 不改动，留归切片 **3B** 迁入锦囊帧内按存活人数取池并公开 `N12` | **本切片维持 `false`（留 3B）**：符合 `PROPOSAL.md` B/C 分步边界；反例 `M09ValidDiffSeatOwnerOnly` 已验五谷 `M09==0`、`M11==2`、`M12==2`。 |

#### 3A 同版门禁核验结果

1. **时间戳同版链**：最新核心与测试源码 `17:33:39` → `UnrealEditor-HeroKillCore.dll` `17:37:15` → `UnrealEditor-HeroKillTests.dll` `17:38:05` → 定向 `Run_20261230_173811_93aff5`（`17:38:33`）→ 全量 `Run_20261230_173839_8a9331`（`17:39:29`）。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（51/51 动作，0 错误 0 警告）。
3. **无头回归门禁**：
   - 定向 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3A`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_173811_93aff5/index.json`：**`3/3`** 全绿（0 失败 0 警告 0 漏跑）。
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_173839_8a9331/index.json`：**`521/521`** 全 `Success`（`succeeded=521 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`，相对 2B 的 `518` 精确新增 3 项 `HeroKill.HK012.3A.*`、0 缺失）。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 **293** 文件，最长 **990** 行，`ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` 严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` **781**、`HKSpecialInteractionFlow.cpp` **769**、`HKDelayedFlow.cpp` **677**、`HKBattleFlowContexts.h` **623**、`HKCardMoveWritePoint.cpp` **589**、`HKWindowListenerExecution.cpp` **419**、`HKNullifyFlow.cpp` **239**）。
5. **Git 洁净与后续边界**：`git diff --check` 与 `git diff --cached --check` 均为 **`0`**；**未进入 3B～3D，未执行 `git commit`**；五谷池帧栈化与群攻拆窗（3B）、派生私密令牌（3C）、164 项真实归属与 `C06`（3D）及 Step 29D 正式延时复验均保持后续阶段。
