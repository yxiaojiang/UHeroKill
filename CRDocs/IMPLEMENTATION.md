# 执行记录（IMPLEMENTATION）

> 步骤 0 与第 1 步（1A + 1B）已归档至 [第 1 步归档记录](archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/IMPLEMENTATION.md)；切片 2A 初审（`REJECTED`）已归档至 [切片 2A 初审归档](archive/2026-12-30_HK-CORE-012_切片2A统一异步摸牌初审/IMPLEMENTATION.md)；切片 2A 复审（`APPROVED`）已归档至 [切片 2A 复审归档](archive/2026-12-30_HK-CORE-012_切片2A复审通过/IMPLEMENTATION.md)；切片 2B（`APPROVED`）已归档至 [切片 2B 归档](archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/IMPLEMENTATION.md)；切片 3A 初审（`REJECTED`，含 5+3 `false` 分支逐项留证表）已归档至 [切片 3A 初审归档](archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/IMPLEMENTATION.md)；切片 3A 复审（`APPROVED`）已归档至 [切片 3A 复审归档](archive/2026-12-30_HK-CORE-012_切片3A复审通过/IMPLEMENTATION.md)。下方保留全轮批准底账表及最近 2 轮活动记录（3B 初版、3B 整改），为切片 3C 预留槽位。

## HK-CORE-012 全轮批准依据与待核底账（锁定，严禁按输出倒推期望）

| 项 | 批准依据与原断言定位 | 正式输入 / 真实时点 | 预期结果 | 负例 / 禁止副作用 | 当前阶段状态 |
| --- | --- | --- | --- | --- | --- |
| **1A 前置职责拆分** | `HK-CORE-012` 第 3 轮定稿「前置拆分与重开」及 `011` 第 1 批；全 `Kernel/` 编辑器末行 `< 800` | `HKBattleFlowKernel.h` (799→736)、4 个拆分文件 | 迁出 4 个值状态结构与 4 个完整职责实现；全量 `508/508` 集合一致 | **等价**（零行为变更） | **`APPROVED`**（已归档） |
| **1B 开局重开清理** | `HK-CORE-012` 证据 F 与 `HKBattleFlowStartup.cpp:332-461` | 主动技费用等待与摸后等待分别触发非法/合法重开 | 非法重开零副作用；合法重开清全部跨局续点与开发故障位 | **已批准变化**（`509/509` 全绿） | **`APPROVED`**（已归档） |
| **A 统一异步摸牌 `D04` 与顺序（切片 2A）** | `HK-CORE-012` A、`006` `D04/D05` 指南第 56 行 | 正常摸二与无中生有统一走 `BeginSuspendableDraw`/`ContinueSuspendableDraw`，含原例 `56`、死亡中断与 `Delta` 重读 | 不增第 13 种业务帧；`D04`/`D05` `PerBatch` 同批；`M03/M04→M11→M12→M06→D05`；无中不重开无懈；死亡中断清续点 | **已批准变化**（复审 **`APPROVED`**，`514/514` 全绿） | **`APPROVED`** |
| **A 其余 8 处入口与两段式舍身（切片 2B）** | `HK-CORE-012` A、`012-R3-N1`、`009-R2-N1` | 监听摸牌、杀之贪、配装、普通主动技、追加、判中、受限延时、舍身、五谷无 `D05` | 全数接可挂起摸牌与回执消费；闭合 4 处同步断点；五谷/舍身无普通 `D05`；`StepWindowFrame` 恢复先于 `S08` | **已批准变化**（独审 **`APPROVED`**，`518/518` 全绿） | **`APPROVED`** |
| **B 结算底牌、`M09` 与 5+3 `false` 分支** | `HK-CORE-012` B、`B354～360`、`HeroKillS28C12FullChainA_Test.cpp:560-617`、`HeroKillM4KernelHardeningA_Test.cpp:814-835` | `ClaimSettlementBaseCard`、探囊/借刀 `M09`、5 处 `CommitCardMove(..., false)` + 3 处 `RecycleSettlementCardsForEvent(..., false)` | 单底伤害只取一次并走真实获得子树；`M09` 要求有效异席原主；5+3 分支逐项留证 | 禁止机械全改 `true`；禁止五谷/承接/结算底牌发 `M09`；禁止回取外层牌 | **`APPROVED`**（第 3A 复审，`524/524`） |
| **C 五谷池帧栈化与群攻拆窗** | `HK-CORE-012` C、`B74`/`B413～416`/`32F-11`/`11.09`、`012-R3-N2/N3`、`HeroKillS28BRound3FixesTest.cpp:249-294`、`HeroKillS28C12FullChainA_Test.cpp:238` | 两席存活 + 被动妙计 + 原生五谷（A/B/C）；烽火/万箭 + 匹配/错印来源 | 五谷先摸 A 再亮 B/C，删全局 `ActiveHarvestPool` 改栈顶五谷帧；群攻写前多预留 1 格、`M07/M13→N05 锁威力→冻结 C03 延迟窗→逐目标反制` | 严禁提前写 `PublishedFacts`/`DispatchedFactIndices`；锁后变更不重掷；不伪造仿用五谷 | **`APPROVED`**（第 3B 复审，`528/528`） |
| **D 逐席私密选项派生令牌** | `HK-CORE-012` D、`008 B4`、`012-R3-N4`、`HeroKillM5R3VerificationTest.cpp:296-331` | 三席双局差分（席 1 暗牌与未公开无懈互换），`NullifyRespond`/`DirectAssignSelect` | `OpenFlowRequest` 按 `(uint64(RequestSeq) << 16) \| (OptionIdx + 1)` 派生，删 `NextPrivateOpaqueToken`，含 48 位/65535 项越界报错 | 禁止静默截断；不新增私密令牌鉴权；拒旧局/旧号/旧盲选令牌 | 后续（第 3C） |
| **E 164 项真实归属与 `C06` 边界** | `HK-CORE-012` E、`011` 第 7 批、`012-R3-N5`、`HeroKillM6Batch7AuditTest.cpp:135-154` | `HKAtomicCatalog.cpp` 164 项 | 修 29 处缺 `F` 与全部错指，单字符串代表+全分支期望表自动守门；`C06` 如实单列未完成边界 | 禁止虚构 `C06` 或仅改字符串核销 | 后续（第 3D） |

### 第 3 步切片 3B 执行明细与门禁证据（2026-12-30｜初审 `REJECTED`）

#### 修前失败证据（规则第 9 条：先于修改生产代码捕获）

- 新增 `Source/HeroKillTests/Private/HeroKillHK012GroupHarvest3BTest.cpp`（507 行，3 个专项测试：`HarvestMiaojiOrderAndAlivePool`、`HarvestNestedFramePoolIsolation`、`GroupTrickSplitOrderLockAndBudget`）。
- 修前运行：`RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3B`，退出码 **`255`**，报告 `AutomationReports/Run_20261230_191211_eb5782/index.json`（`19:13:00`，`succeeded=0 / failed=3`）：
  1. `HarvestMiaojiOrderAndAlivePool`：妙计未先摸走 `A`、挂起期间已提前取池并公开（`0 != 2`）、且仅按固定 2 而非存活人数 3 亮池；
  2. `HarvestNestedFramePoolIsolation`：子五谷公开期间未隔离父池（`1 != 2` 且混入父池 `B`），退出后父池未恢复（`0 != 1`）；
  3. `GroupTrickSplitOrderLockAndBudget`：`3A` 首停 `C03` 早于 `M07` 与 `N05` 且全程重掷、`3B` `C07` 早于 `M07` 提前发布、`3C` 差一（`2 < 3`）未拒绝写前移牌、`3D` 非群攻 `C03` 仍早于 `M07`。

#### C 项治本改动（12 个 `Kernel/` 文件，零新增业务帧，全 `Kernel/` 81 文件严格 `< 800` 行）

1. **五谷池帧栈化（`012-R3-N3`）**：
   - `HKBattleFlowContexts.h`（634 行）：`FHKTrickContext` 新增 `bHarvestPoolDrawn`、`bDeferredUseDispatched`、`bHasReservedDeferredC03`、`DeferredUseCardProjections`、`DeferredUseCardCandidates` 并计入 `GetInnerAllocatedBytes()`。
   - `HKBattleFlowKernel.h`（742 行）：删除全局成员 `ActiveHarvestPool`，将 `GetActiveHarvestPool() const` 改为非内联声明（无公开未关五谷帧时返回 `static const TArray<int32> Empty`，零破坏既有 8+ 处测试调用方签名）。
   - `HKTrickFlow.cpp`（693 行）、`HKTrickDecision.cpp`（260 行）、`HKBattleFlowStartup.cpp`（417 行）、`HKBattleFlowKernel.cpp`（650 行）、`HKBattleFlowDiagnostics.cpp`（561 行）：移除全部旧版预取池与 `ActiveHarvestPool` 读写，`BuildObserverView` 改为调用 `GetActiveHarvestPool()` 从 `FrameStack` 栈顶向下读取最近仍公开且未关闭的五谷帧。
   - `HKTrickResolve.cpp`（621 行）：实现栈顶 `GetActiveHarvestPool() const`；在 `StepTrickFrame` 顶部按 `!bHarvestPoolDrawn` 以存活人数（`IsSeatAlive`）与 `HarvestOrderSeats` 调 `CommitDrawCards(..., true, ...)`（含 `Faulted / Terminal / HasPushedChildAbove` 守卫），之后再发 `N12`；清空池时改为 `Ctx->HarvestPoolCardIds.Reset()`。保留先妙计后亮池、空池 `N12(0)`、普通子锦囊不动父池、子五谷退出恢复父池。
   - `HKWindowListenerExecution.cpp`（419 行）：嵌套 `BeginTrick` 在 `Spec.NestedTrickKind == EHKTrickKind::Harvest` 时传 `TIn.TargetSeats = {}`，沿用 `HKTrickFlow` 既定规则自动按逆时针生成全部存活目标席（测试 `2B` 通过合法 `N13` 监听嵌套，不伪造仿用五谷）。
2. **群攻冻结 `C03` 拆窗与 `012-R3-N2` 配对延后、非群攻顺序收敛**：
   - `HKCardMoveWritePoint.cpp`（623 行）：当 `LogicalMoment == EHKAtomicMoment::C03` 时，将 `C03` 及其配对 `C07/C08` 推迟至 `M03..M06/M07` 循环之后发射（`C05/C06/C09` 不变），使非群攻 `UseCard` 同样保持同包内 `M07/M13` 排在 `C03` 前。
   - `HKBattleFlowWindows.cpp`（626 行）：`PreviewCardMoveNeedsWindow` 在传入 `bOutDeferredUseNeedsWin != nullptr` 时分离即时移牌事实与延迟 `C03/C07/C08` 事实分别预演是否需要窗口。
   - `HKBattleFlowCardIO.cpp`（744 行）：`CommitCardMove` 支持可选 `OutDeferredUseFacts` / `OutDeferredUseCandidates`，在提交瞬间经 `CollectFilteredCandidatesForFact` 冻结 `C03/C07/C08` 候选并暂存本帧，**绝不提前写入 `PublishedFacts` / `DispatchedFactIndices`**，仅投递即时移动批次。
   - `HKTrickFlow.cpp`（693 行）+ `HKTrickResolve.cpp`（621 行）+ `HKBattleFlowKernel.cpp`（650 行）：群攻写前联合预留 `1 + bMoveNeedsWin + bDeferredC03NeedsWin` 并在 `PushFrame` / `CommitCardMove` 失败及 `ReleasePoolSlot(TrickResolve)` 时回收未消费的 `bHasReservedDeferredC03` 槽位；`StepTrickFrame` 严格按「必要移动（含 `M07/M13`）→ `N05` → `EvaluateCombatGroupTrickProb` 锁威力 → `!bDeferredUseDispatched` 投递冻结 `C03/C07/C08` 延迟窗 → 逐目标反制」推进，确保锁后变更不重掷。
   - **`012-R3-N2` 显式结论**：转化/仿用 `C07/C08` 与冻结 `C03` 同批延后至 `N05` 锁威力之后投递，不归入即时物理移动批，亦不会被 `DispatchedFactIndices` 吞掉或重复发布（`3B` 专项验证）。

#### 3B 同版门禁核验结果

1. **时间戳同版链**：核心与测试源码最新 `19:18:43`（`HKWindowListenerExecution.cpp`、`HeroKillHK012GroupHarvest3BTest.cpp`；其余 11 个核心文件 `19:14:03`～`19:14:18`）→ `UnrealEditor-HeroKillCore.dll` `19:19:02` → `UnrealEditor-HeroKillTests.dll` `19:19:03` → 定向 `Run_20261230_191916_fd0fe8`（`19:19:34`）→ 全量 `Run_20261230_191949_4eb184`（`19:20:40`）。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（全量 52/52 与增量 7/7 均 0 错误 0 警告）。
3. **无头回归门禁**：
   - 定向 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3B`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_191916_fd0fe8/index.json`：**`3/3`** 全绿（0 失败 0 警告 0 漏跑）。
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_191949_4eb184/index.json`：**`527/527`** 全 `Success`（`succeeded=527 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`，相对 3A 复审基线 `Run_20261230_180850_e7e692` 的 `524` 精确新增 3 项 `HeroKill.HK012.3B.*`、`REMOVED: []`、`NON-OK: []`）。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 **294** 文件，最长 **990** 行，`ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` **81** 文件编辑器末行严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKSpecialInteractionFlow.cpp` **772**、`HKStrikeResolve.cpp` **771**、`HKTurnPhaseKernel.cpp` **768**；本次修改文件最长 `HKBattleFlowCardIO.cpp` **744**、`HKBattleFlowKernel.h` **742**）。
5. **三轮归档与后续边界**：写入本轮前已将最旧一轮 `切片 2B` 完整归档至 [`archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/`](archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/INDEX.md) 并同步更新 `archive/INDEX.md` 与 `REVIEW.md`。`git diff --check` 与 `git diff --cached --check` 均为 **`0`**；**未进入 3C～3D，未执行 `git commit`**。

### 切片 3B 打回整改明细与门禁证据（2026-12-30｜复审 `APPROVED`）

#### 修前失败证据（规则第 9 条：先于修改生产代码捕获）

- 在 `Source/HeroKillTests/Private/HeroKillHK012GroupHarvest3BTest.cpp` 新增 `HeroKill.HK012.3B.GroupTrickDeferredC03CostShortageBudget`（`HK012-3B-01`：带 1 牌费用且提交瞬间空手的可选 `C03` 监听，临界预算下验证是否写前拒绝而非写后 `BudgetExceeded` 封口）。
- 修前运行（**修改任何生产代码前**）：`RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3B`，退出码 **`255`**，报告 `AutomationReports/Run_20261230_192803_811499/index.json`（`19:28:19`，`succeeded=3 / failed=1`）：
  - `3B01差一(1<2)` 触发**写后**故障封口：`Outcome != InProgress`、`底牌已离开席0手牌`、`概率已抽样 1 次`、`移牌/用牌事实已发出`，确证预演与提交冻结候选判定源分裂导致写前漏预留延迟 `C03` 格并在写后触发 `BudgetExceeded`。（注：同批 `BudgetCap == 2` 后续因 `NullifyChain`+`DamageApply` 实需 4 槽，修后同步校正为 `{1, 2, 4}` 分层验证写前 `TrickBeginPreReserve` 拒绝、预留消费不死于 `PostEventWindow` 及完整结清。）

#### 逐项治本修复

1. **`HK012-3B-01`（P1 · 延迟 `C03/C07/C08` 写前预演与提交冻结候选判定源分裂）**：
   - `Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp`（626 → **639** 行，第 312–324 行）：将 `PreviewCardMoveNeedsWindow` 对 `DeferredUseFacts` 的判定由 `HasAnyExecutableListenerForProjections` 统一改为与 `CommitCardMove`（`HKBattleFlowCardIO.cpp:197`）及 `HKDamageResolve.cpp:244-251` 同源的 `CollectFilteredCandidatesForFact`（任一延迟事实候选非空即 `*bOutDeferredUseNeedsWin = true`）。即时移牌批 `ImmediateFacts` 维持 `HasAnyExecutableListenerForProjections` 与其派发入口一致。
2. **P2-1（`PushFrame` 失败路径防双释放）**：
   - `Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp`（693 行，第 623–627 行）：`PushFrame` 失败分支的 `ReleasePoolSlot(TrickResolve)` 已释放 `bHasReservedDeferredC03`，此处改为仅在 `bMoveNeedsWin` 为真时释放 1 格必要移牌窗格，消除双释放隐患。
3. **`HK012-3B-02`（P1 · 补齐 `012-R2-03` 与定稿 C 节锁定必验反例）**：
   - 更新 `Source/HeroKillTests/Private/HeroKillHK012GroupHarvest3BTest.cpp`（507 → **778** 行）：
     1. **锁后受效前改变可变条件 + 万箭匹配正例**：`3A` 在 `SK_3B_C03` 停点实调用 `TryDisableSourceByToken` 禁用 `SK_3B_BEACON_PWR`，验目标 1/2 仍受锁威力 2 伤、概率记录不增、`Skill` 随机流消费数（`GetStreamConsumedDraws`）不再推进；新增 `3A-Arrows`（`CARD_ARROW_BARRAGE` 匹配正例，含锁后禁用、零重掷、零流推进、双目标 2 伤）；
     2. **后装 `C03` 不追溯**：`3A` 在 `M07` 恢复后、`N05` 前调用 `TestOnly_AddListener` 装入 `SK_3B_LATE_C03`，全程验未出现在 `PromptKey` 且未追溯触发；
     3. **写前预算仅单窗与差一不扣授权/不抽样对照**：`3C` 补带限次授权来源 `SK_3B_BUD_AUTH`（`LimitPerTurn = 1`）与概率来源 `SK_3B_BUD_PROB`，验差一（`2 < 3`）写前拒绝时 `Code == BudgetExceeded`、`LastSource == "TrickBeginPreReserve"`、`UsedThisTurn == 0`、`ProbRecords == 0`、`SkillDraws == 0`、`ReservedCount == 0` 且底牌在手、零 `M02/M03/M07/C03`；新增 `3C-Single`（席 0 持 2 张非末手无 `M07`、仅挂 `C03`，预算 2 放行停 `C03`、预算 1 写前拒绝）；
     4. **五谷嵌套拒绝重试 + 首人无懈 + 短堆对照**：`2B` 子五谷公开期间提交 `ParentB` 验返回 `false` 且保留原 `RequestSeq` 后再合法选子池；新增 `1E`（首人被席 1 `CARD_NULLIFY` 无懈后余池仍为 2 张、席 1 正常选牌、`N14 == 1`、结算区清空守恒）与 `1F`（3 席存活禁重洗牌堆仅 2 张，亮池 2 张、`N12.Amount == 2`、前 2 席各选 1 张末席跳过、`N14 == 1` 守恒）。

#### 3B 整改同版门禁核验结果

1. **时间戳同版链**：核心源码 `19:28:34`（`HKBattleFlowWindows.cpp`、`HKTrickFlow.cpp`）→ `UnrealEditor-HeroKillCore.dll` `19:29:32`；测试源码 `19:30:47`（`HeroKillHK012GroupHarvest3BTest.cpp`）→ `UnrealEditor-HeroKillTests.dll` `19:30:52` → 定向 `Run_20261230_193053_0aeff9`（`19:31:06`）→ 全量 `Run_20261230_193112_78c27c`（`19:32:02`）。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（0 错误 0 警告）。
3. **无头回归门禁**：
   - 定向 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3B`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_193053_0aeff9/index.json`：**`4/4`** 全绿（0 失败 0 警告 0 漏跑）。
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_193112_78c27c/index.json`：**`528/528`** 全 `Success`（`succeeded=528 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`，相对 3B 初版基线 `Run_20261230_191949_4eb184` 的 `527` 精确新增 1 项 `HeroKill.HK012.3B.GroupTrickDeferredC03CostShortageBudget`、`REMOVED: []`、`NON-OK: []`）。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 **294** 文件，最长 **990** 行，`ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` **81** 文件编辑器末行严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKSpecialInteractionFlow.cpp` **772**、`HKStrikeResolve.cpp` **771**、`HKTurnPhaseKernel.cpp` **768**；本次修改 `HKTrickFlow.cpp` **693**、`HKBattleFlowWindows.cpp` **639**）。
5. **三轮归档与后续边界**：写入本轮前已将最旧一轮 `切片 3A 初审` 完整归档至 [`archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/`](archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/INDEX.md) 并同步更新 `archive/INDEX.md` 与 `REVIEW.md`。`git diff --check` 与 `git diff --cached --check` 均为 **`0`**；**未进入 3C～3D，未执行 `git commit`**。

---

[历史 Step M6 第 4～6 轮执行记录](archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/IMPLEMENTATION.md) · [历史索引](archive/INDEX.md) · [当前状态](STATUS.md)
