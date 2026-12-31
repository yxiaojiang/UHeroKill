# 执行记录（IMPLEMENTATION）

> 步骤 0 与第 1 步（1A + 1B）已归档至 [第 1 步归档记录](archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/IMPLEMENTATION.md)；切片 2A 初审（`REJECTED`）已归档至 [切片 2A 初审归档](archive/2026-12-30_HK-CORE-012_切片2A统一异步摸牌初审/IMPLEMENTATION.md)；切片 2A 复审（`APPROVED`）已归档至 [切片 2A 复审归档](archive/2026-12-30_HK-CORE-012_切片2A复审通过/IMPLEMENTATION.md)；切片 2B（`APPROVED`）已归档至 [切片 2B 归档](archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/IMPLEMENTATION.md)；切片 3A 初审（`REJECTED`，含 5+3 `false` 分支逐项留证表）已归档至 [切片 3A 初审归档](archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/IMPLEMENTATION.md)；切片 3A 复审（`APPROVED`）已归档至 [切片 3A 复审归档](archive/2026-12-30_HK-CORE-012_切片3A复审通过/IMPLEMENTATION.md)；切片 3B 初审（`REJECTED`）已归档至 [切片 3B 初审归档](archive/2026-12-30_HK-CORE-012_切片3B初审打回与C项主体/IMPLEMENTATION.md)。下方保留全轮批准底账表及最近 2 轮活动记录（3B 整改、3C 审核），为切片 3D 预留槽位。

## HK-CORE-012 全轮批准依据与待核底账（锁定，严禁按输出倒推期望）

| 项 | 批准依据与原断言定位 | 正式输入 / 真实时点 | 预期结果 | 负例 / 禁止副作用 | 当前阶段状态 |
| --- | --- | --- | --- | --- | --- |
| **1A 前置职责拆分** | `HK-CORE-012` 第 3 轮定稿「前置拆分与重开」及 `011` 第 1 批；全 `Kernel/` 编辑器末行 `< 800` | `HKBattleFlowKernel.h` (799→736)、4 个拆分文件 | 迁出 4 个值状态结构与 4 个完整职责实现；全量 `508/508` 集合一致 | **等价**（零行为变更） | **`APPROVED`**（已归档） |
| **1B 开局重开清理** | `HK-CORE-012` 证据 F 与 `HKBattleFlowStartup.cpp:332-461` | 主动技费用等待与摸后等待分别触发非法/合法重开 | 非法重开零副作用；合法重开清全部跨局续点与开发故障位 | **已批准变化**（`509/509` 全绿） | **`APPROVED`**（已归档） |
| **A 统一异步摸牌 `D04` 与顺序（切片 2A）** | `HK-CORE-012` A、`006` `D04/D05` 指南第 56 行 | 正常摸二与无中生有统一走 `BeginSuspendableDraw`/`ContinueSuspendableDraw`，含原例 `56`、死亡中断与 `Delta` 重读 | 不增第 13 种业务帧；`D04`/`D05` `PerBatch` 同批；`M03/M04→M11→M12→M06→D05`；无中不重开无懈；死亡中断清续点 | **已批准变化**（复审 **`APPROVED`**，`514/514` 全绿） | **`APPROVED`** |
| **A 其余 8 处入口与两段式舍身（切片 2B）** | `HK-CORE-012` A、`012-R3-N1`、`009-R2-N1` | 监听摸牌、杀之贪、配装、普通主动技、追加、判中、受限延时、舍身、五谷无 `D05` | 全数接可挂起摸牌与回执消费；闭合 4 处同步断点；五谷/舍身无普通 `D05`；`StepWindowFrame` 恢复先于 `S08` | **已批准变化**（独审 **`APPROVED`**，`518/518` 全绿） | **`APPROVED`** |
| **B 结算底牌、`M09` 与 5+3 `false` 分支** | `HK-CORE-012` B、`B354～360`、`HeroKillS28C12FullChainA_Test.cpp:560-617`、`HeroKillM4KernelHardeningA_Test.cpp:814-835` | `ClaimSettlementBaseCard`、探囊/借刀 `M09`、5 处 `CommitCardMove(..., false)` + 3 处 `RecycleSettlementCardsForEvent(..., false)` | 单底伤害只取一次并走真实获得子树；`M09` 要求有效异席原主；5+3 分支逐项留证 | 禁止机械全改 `true`；禁止五谷/承接/结算底牌发 `M09`；禁止回取外层牌 | **`APPROVED`**（第 3A 复审，`524/524`） |
| **C 五谷池帧栈化与群攻拆窗** | `HK-CORE-012` C、`B74`/`B413～416`/`32F-11`/`11.09`、`012-R3-N2/N3`、`HeroKillS28BRound3FixesTest.cpp:249-294`、`HeroKillS28C12FullChainA_Test.cpp:238` | 两席存活 + 被动妙计 + 原生五谷（A/B/C）；烽火/万箭 + 匹配/错印来源 | 五谷先摸 A 再亮 B/C，删全局 `ActiveHarvestPool` 改栈顶五谷帧；群攻写前多预留 1 格、`M07/M13→N05 锁威力→冻结 C03 延迟窗→逐目标反制` | 严禁提前写 `PublishedFacts`/`DispatchedFactIndices`；锁后变更不重掷；不伪造仿用五谷 | **`APPROVED`**（第 3B 复审，`528/528`） |
| **D 逐席私密选项派生令牌** | `HK-CORE-012` D、`008 B4`、`012-R3-N4`、`HeroKillM5R3VerificationTest.cpp:296-331` | 三席双局差分（席 1 暗牌与未公开无懈互换），`NullifyRespond`/`DirectAssignSelect` | `OpenFlowRequest` 按 `(uint64(RequestSeq) << 16) \| (OptionIdx + 1)` 派生，删 `NextPrivateOpaqueToken`，含 48 位/65535 项越界报错 | 禁止静默截断；不新增私密令牌鉴权；拒旧局/旧号/旧盲选令牌 | **`APPROVED`**（第 3C 审核，`531/531`） |
| **E 164 项真实归属与 `C06` 边界** | `HK-CORE-012` E、`011` 第 7 批、`012-R3-N5`、`HeroKillM6Batch7AuditTest.cpp:135-154`、`HeroKillS28C01CatalogTest.cpp:185-194` | `HKAtomicCatalog.cpp` 164 项 | 修 29 处缺 `F` 与 21 处错指（共 50 行），单字符串代表+全分支期望表自动守门；`C06` 如实单列未完成边界 | 禁止虚构 `C06` 或仅改字符串核销 | **`APPROVED`**（第 3D，`532/532`，**`C06` 当前未完成**） |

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

### 第 3 步切片 3C 执行明细与门禁证据（2026-12-30｜独立 L2 `APPROVED`）

#### 修前失败证据（规则第 9 条：先于修改生产代码捕获）

- 新增 `Source/HeroKillTests/Private/HeroKillHK012PrivateToken3CTest.cpp`，先编写两项无需改生产头文件的反例：`ThreeSeatNullifyDerivedTokenDiff`（三席双局差分：席 0 留 1 普通手牌，席 1 普通暗牌与未公开无懈互换，席 2 持 2 张无懈，覆盖多层无懈与后续舍身分配）与 `NullifyC04ResumeAssignsNewSeqAndToken`（`C04` 挂起恢复重开）。
- 修前报告（基线提交 `94cc2b4`，修改任何生产代码前捕获）：`AutomationReports/Run_20261230_194344_471fa2/index.json`（`19:43:59`，退出码 `255`，`ok=0 / fail=2`）：
  1. `NullifyC04ResumeAssignsNewSeqAndToken`：`C04 恢复后选项按自身 RequestSeq 派生` 期望 `65536131073`，实得共享旧流 `10000002`；
  2. `ThreeSeatNullifyDerivedTokenDiff`：
     - **A 局（席 1 暗牌 `CARD_OTHER`）**：第 0 层席 2 为 `10000001/10000002`（期望 `65536196609/65536196610`），第 1 层席 2 为 `10000003`（期望 `65536393217`），舍身分配席 0 为 `10000004/10000005`（期望 `65536458753/65536458754`）；
     - **B 局（席 1 暗牌 `CARD_NULLIFY`）**：第 0 层席 2 漂移为 `10000002/10000003`（+1 泄密），第 1 层席 2 漂移为 `10000005`（+2 泄密），舍身分配席 0 漂移为 `10000006/10000007`（+2 泄密）；
     - 双局差分断言 `Seat2Step2: OptionTokens`、`Seat2Step5: OptionTokens`、`双局第0层席2令牌完全一致`、`双局第1层席2令牌完全一致`、`双局舍身分配令牌完全一致` 全部失败。

#### D 项与 `012-R3-N4` 治本改动（7 个 `Kernel/` 文件，零新增业务帧，全 `Kernel/` 81 文件严格 `< 800` 行）

1. **彻底删除 `NextPrivateOpaqueToken`**：
   - `Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h`（633 行）：从 `FHKFlowRequestState` 删除 `uint64 NextPrivateOpaqueToken = 10000001ULL;`；保留独立 `NextPrivateRequestSeq` 与公共盲选 `NextOpaqueToken`。
   - `Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp`（241 行）与 `Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp`（771 行）：删除两处 `Opt.OpaqueToken = RequestState.NextPrivateOpaqueToken++;` 赋值。全 `Source/` 检索 `NextPrivateOpaqueToken` 命中 **`0`** 处。
2. **统一在 `OpenFlowRequest` 派生令牌并落地 `012-R3-N4` 越界报错通道**：
   - `Source/HeroKillCore/Private/Kernel/HKBattleFlowRequests.cpp`（188 行）：仅对 `NullifyRespond` 与 `DirectAssignSelect` 在分配请求号前校验 `ProspectiveSeq` 位于 `1 ~ ((1ULL << 48) - 1ULL)` 且 `Options.Num() <= 65535`；越界时立即 `SealFault(EHKFaultCode::InvalidFrameState, TEXT("OpenFlowRequest"), ErrMsg)` 并直接返回（不递增序号、不截断、不留静默空请求）。正常分配 `AssignedSeq` 后，仅对 `!Options[OptIdx].bPublicCard` 按 `(AssignedSeq << 16) | static_cast<uint64>(OptIdx + 1)` 派生 `OpaqueToken`。
   - `Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp`（644 行）：`OpenResponseRequest` 直开分支与 `C04` 挂起恢复 lambda 均检查 `Outcome == EHKBattleOutcome::Faulted`，将越界封口原样向上返回（`EHKStepOutcome::Faulted` / `Reason` + `false`）。
   - `Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp`（771 行）：`DirectAssignSelect` 调用 `OpenFlowRequest` 后同样按 `Outcome == EHKBattleOutcome::Faulted` 回传 `EHKStepOutcome::Faulted`。
   - 不新增私密令牌鉴权：`HKNullifyFlow.cpp` 仍仅验实体授权，`HKSpecialInteractionDecision.cpp` 仍仅验接收者与暂存牌；旧局/旧请求号校验与公共盲选 `NextOpaqueToken` 保持不变。
3. **测试态边界探针与 `012-R3-N4` 专项测试**：
   - `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`（746 行）与 `Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp`（404 行）：在 `#if WITH_DEV_AUTOMATION_TESTS` 下新增 `TestOnly_SetNextPrivateRequestSeq` 与 `TestOnly_ProbeOpenFlowRequest`（纯测试态隔离，生产零影响）。
   - `Source/HeroKillTests/Private/HeroKillHK012PrivateToken3CTest.cpp` 新增 `BoundsCheck48BitAnd65535Options`：实测 `2^48 - 1` 真实无懈通过且无截断、`0` 与 `2^48` 真实无懈/舍身均返回失败并封口为 `InvalidFrameState`（`LastSource == "OpenFlowRequest"`，`!HasOpenRequest()`）、`65535` 选项双入口通过且末项为 `(Seq << 16) | 65535`、`65536` 选项双入口封口 `InvalidFrameState` 禁止截断。

#### 3C 同版门禁核验结果

1. **时间戳同版链**：核心源码 `19:44:17`（6 文件）与 `19:44:30`（`HKBattleFlowKernel.h`）、测试源码 `19:44:30` → `UnrealEditor-HeroKillCore.dll` `19:48:07` → `UnrealEditor-HeroKillTests.dll` `19:49:13` → 定向 `Run_20261230_194914_707087`（`19:49:29`）→ 全量 `Run_20261230_194930_3c3c20`（`19:50:20`）。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（50/50 动作，0 错误 0 警告）。
3. **无头回归门禁**：
   - 定向 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3C`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_194914_707087/index.json`：**`3/3`** 全绿（`ok=3 / warn=0 / fail=0 / notRun=0 / inProc=0`）。
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_194930_3c3c20/index.json`：**`531/531`** 全 `Success`（`ok=531 / warn=0 / fail=0 / notRun=0 / inProc=0`，相对 3B 复审基线 `Run_20261230_193112_78c27c` 的 `528` 精确新增 3 项 `HeroKill.HK012.3C.*`、`REMOVED: []`、`NON-OK: []`）。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（末两行：`[静态红线] 扫描 295 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。` / `[静态红线] ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` **81** 文件编辑器末行严格 `< 800` 行（`Over>=800: 0`，最长 `HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKStrikeResolve.cpp` **771**、`HKSpecialInteractionFlow.cpp` **771**、`HKTurnPhaseKernel.cpp` **768**；其余本次修改：`HKBattleFlowKernel.h` **746**、`HKBattleFlowWindows.cpp` **644**、`HKBattleFlowContexts.h` **633**、`HKBattleFlowTestSupport.cpp` **404**、`HKNullifyFlow.cpp` **241**、`HKBattleFlowRequests.cpp` **188**）。
5. **三轮归档与后续边界**：最旧一轮 `切片 3A 复审` 已在提交 `94cc2b4` 归档至 [`archive/2026-12-30_HK-CORE-012_切片3A复审通过/`](archive/2026-12-30_HK-CORE-012_切片3A复审通过/INDEX.md)，本轮经独立 L2 **`APPROVED`** 并于提交 `34c742e` 固化（同步归档 `切片 3B 初审`）。

### 第 3 步切片 3D 执行明细与门禁证据（2026-12-31｜独立 L2 `APPROVED`）

#### 修前失败证据（规则第 9 条：先于修改生产代码捕获）

- 新增独立 164 项期望守门测试 `Source/HeroKillTests/Private/HeroKillHK012CatalogAudit3DTest.cpp`（308 行），在修改 `HKAtomicCatalog.cpp` 前实跑 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3D`。
- 修前报告（基线提交 `34c742e`，未改任何生产代码）：`AutomationReports/Run_20261231_090456_fca1f8/index.json`（`09:05:44`，退出码 `255`，`ok=0 / fail=1`）：
  - 精确检出 **`missing_F = 29`**（`G03`、`T14`、`D05～D08`、`M02～M19`、`C03/C07～C09`、`L11`）与 **`wrong_owner = 50`**（`G03/G06/T05/T13/T14/D04～D08/M02～M19/C03/C05～C09/C12/C13/A05/A12/A19/H14/L05/L11/J03/J06/J11/N03/N09/N11/S14/S17` 共 50 项精确失配；另含 4 条变异负例因基准仍为旧串而预期翻转）。

#### E 项与 `012-R3-N5` 治本改动（1 个 `Kernel/` 文件 + 3 个测试文件）

1. **`Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp`（481 行，精确 `+50/-50` 行）**：
   - **28 项补 `F` 前缀**（`L11` 为第 29 项缺 `F`，已按真实发布点改归 `StepDeathFrame`）：`G03`（`FHKCardMoveWritePoint::CommitOpeningDeal`）、`T14`、`M02～M19`、`C03/C07～C09`（`FHKCardMoveWritePoint::CommitMoveBatch`）、`D05～D08`（`FHKCardMoveWritePoint::CommitDraw`）。
   - **22 项真实写点修正（含 `L11`）**：
     - `G06` → `FHKBattleFlowKernel::RotateToNextAliveTurnOwner`（`HKBattleFlowTurns.cpp:750`）
     - `T05` → `FHKBattleFlowKernel::TryAdvancePhase`（`HKBattleFlowTurns.cpp:517`，另支 `TryEndPlay:591`）
     - `T13` → `FHKBattleFlowKernel::PumpTurnLifecycle`（`HKBattleFlowTurns.cpp:224`）
     - `D04` → `FHKBattleFlowKernel::BeginSuspendableDraw`（`HKBattleFlowCardIO.cpp:366`，统一可挂起共用入口）
     - `C05` → `FHKCardMoveWritePoint::CommitMoveBatch`（`HKCardMoveWritePoint.cpp:236`）
     - `C06` → `FHKCardMoveWritePoint::CommitMoveBatch`（`HKCardMoveWritePoint.cpp:237`；**仅真实投影归属，业务调用边界仍单列未完成，见下**）
     - `C12/C13` → `FHKBattleFlowKernel::StepStrikeFrame`（`HKStrikeResolve.cpp:259,398`，另支 `StepTrickFrame:315,609`）
     - `A05/A12` → `FHKBattleFlowKernel::StepStrikeFrame`（`HKStrikeResolve.cpp:204,261`）
     - `A19` → `FHKBattleFlowKernel::BeginStrikeInternal`（`HKStrikeFlow.cpp:497`）
     - `H14` → `FHKBattleFlowKernel::ExecuteRecoverHpInCurrentRoot`（`HKVitalityFlow.cpp:303`）
     - `L05` → `FHKBattleFlowKernel::StepDyingFrame`（`HKDyingDeathFlow.cpp:132`）
     - `L11` → `FHKBattleFlowKernel::StepDeathFrame`（`HKDyingDeathFlow.cpp:649`，非终局空区亦发出）
     - `J03/J06` → `FHKBattleFlowKernel::StepJudgmentFrame`（`HKJudgmentFlow.cpp:358,277`；`HKJudgmentDecision.cpp:131` 仅预演）
     - `J11` → `FHKBattleFlowKernel::StepDelayedSettleFrame`（`HKDelayedFlow.cpp:628`）
     - `N03` → `FHKBattleFlowKernel::StepNullifyFrame`（`HKNullifyFlow.cpp:69`）
     - `N09/N11` → `FHKBattleFlowKernel::StepTrickFrame`（`HKTrickResolve.cpp:184,603`）
     - `S14/S17` → `FHKBattleFlowKernel::StepSpecialInterFrame`（`HKSpecialInteractionFlow.cpp:402,757`）
   - 保留 `G01`（`TryStart` 委托 `PrepareOpeningStateAndFacts`）、`S01`（`TryRegisterSource` 委托 `TryRegisterInternal`）、`J09/J10`（共用 `PublishDelayedMoment`）、`S09`（`TryConsumeSourceQuotaUnified` 委托）及仅有的 2 项测试夹具 `H16/L12`。
2. **多分支集合与 `012-R3-N5` 全表登记（独立期望表 `HeroKillHK012CatalogAudit3DTest.cpp`，308 行）**：
   - 全表固定登记 `G01`、`G05`（`PrepareOpeningStateAndFacts` + `PumpTurnLifecycle`）、`G07/G08`（`CheckAndTriggerImmediateTerminal` + `PumpTurnLifecycle`）、`T01`（`PumpTurnLifecycle` + `RotateToNextAliveTurnOwner`）、`T05`（`TryAdvancePhase` + `TryEndPlay`）、`D07`（`CommitDraw` + `CommitMoveBatch`）、`M03/M04/M06/M11/M12/M18`（`CommitMoveBatch` + `CommitDraw`）、`C10～C13`（`StepStrikeFrame` + `StepTrickFrame`）、`H13`（`StepDamageFrame` + `LoseHpInternal`）、`J09/J10`（`PublishDelayedMoment` + `StepDelayedSettleFrame`）、`S01`、`S02`（`TryDeactivateSource` + `MarkOwnerDead` + `TryRemoveContributor` + `TryRegisterInternal`）、`S03`（`TryAddDisableToken` + `TryRemoveDisableToken`）、`S09`（`TryConsumeSourceQuotaUnified` + `TryConsumeQuotaWithPolicy` + `ResetTurnQuotas` + `PumpTurnLifecycle`）。
   - 自动校验：164 项唯一、无缺漏、完整类名含 `F`、方法名精确相等、代表属于分支集合、仅 `H16/L12` 为 `FixtureOnly`，并含 5 项变异负例（漏 `F`、错换无关已定义函数、改名、缺失条目、重复编号均必检出）。
3. **升级 `HeroKillM6Batch7AuditTest.cpp`（866 → 886 行，安全性低于 900 预警）与批准更新 `HeroKillS28C01CatalogTest.cpp`（311 行）**：
   - `HeroKillM6Batch7AuditTest.cpp:134-174` 补齐编号/枚举唯一、完整 `F` 前缀与 `G03/G06/T05/T13/D04/C05/C06/L11/H14/J11` 代表校验。
   - **已批准变化记录（`HeroKillS28C01CatalogTest.cpp:185-194`）**：首轮全量 `Run_20261231_090729_7f241b`（`531/532`）唯一拦下 `HeroKill.S28C01.01_05.FourCardMoveRoutesHaveSingleOwner`，因旧断言仍要求漏 `F` 前缀 `HKCardMoveWritePoint::` 且将 `L11` 误归给 `CommitMoveBatch`。依据已采纳 `HK-CORE-012` E 项（`PROPOSAL.md:122,126`），保留原测试名与全部非空检查，仅更新为 `D05/G03/M15` 归属 `FHKCardMoveWritePoint::`、`L11` 归属 `FHKBattleFlowKernel::StepDeathFrame`。
4. **`C06` 未完成边界如实留证（严禁虚构核销）**：
   - 全统一核源码核实 `ProvideCard` 仅见 `HKCardMoveWritePoint.cpp:237`、`HKCardMoveWriteSupport.cpp:181` 两处定义及 `HKSpecialInteractionFlow.cpp:286`（`PindianJointRevealMove`）、`HKSpecialInteractionFlow.cpp:452`（`GongxinHoldSettlement`）两处赋值，**两处均未设置 `Input.LogicalCard` 且参与者未独立表达受益席**；因此统一核目前不存在可触发的正式 `C06` 业务调用。依 `PROPOSAL.md:137` 与规则第 9 条，保留 `C06` 为 **`未完成`（待后续正式“提供”对象及双方身份契约明确后补真实通道与正反证据再核销）**，本步未虚构提供动作、未把拼点当提供、未通过修改字符串宣称核销。

#### 3D 同版门禁核验结果

1. **时间戳同版链**：核心源码 `HKAtomicCatalog.cpp` `09:06:19` → `UnrealEditor-HeroKillCore.dll` `09:06:47`；测试源码 `HeroKillHK012CatalogAudit3DTest.cpp` `09:03:10`、`HeroKillM6Batch7AuditTest.cpp` `09:06:19`、`HeroKillS28C01CatalogTest.cpp` `09:08:41` → `UnrealEditor-HeroKillTests.dll` `09:08:58` → `Run_20261231_090859_b10d8e`（`S28C01` **10/10**，`09:09:13`）→ 全量 `Run_20261231_090913_753ebf`（**`532/532`**，`09:10:02`）。此前已跑定向 `Run_20261231_090700_702bb9`（`3D` **1/1**，`09:07:14`）与 `Run_20261231_090715_274133`（`M6.Batch7` **5/5**，`09:07:28`），核心库与测试文件未再变动。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（0 错误 0 警告）。
3. **无头回归门禁**：
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261231_090913_753ebf/index.json`：**`532/532`** 全 `Success`（`ok=532 / warn=0 / fail=0 / notRun=0 / inProc=0`，相对 3C 基线 `Run_20261230_194930_3c3c20` 的 `531` 精确新增 1 项 `HeroKill.HK012.3D.Catalog164OwnersAndBranches`、`REMOVED: []`、`NON-OK: []`）。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（末两行：`[静态红线] 扫描 296 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。` / `[静态红线] ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` **81** 文件编辑器末行严格 `< 800` 行（`Over>=800: 0`，最长 `HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKStrikeResolve.cpp` **771**、`HKSpecialInteractionFlow.cpp` **771**、`HKTurnPhaseKernel.cpp` **768**；本次 `HKAtomicCatalog.cpp` **481**）。
5. **三轮归档与后续边界**：最旧一轮 `切片 3B 初审` 已在提交 `34c742e` 归档至 [`archive/2026-12-30_HK-CORE-012_切片3B初审打回与C项主体/`](archive/2026-12-30_HK-CORE-012_切片3B初审打回与C项主体/INDEX.md)，本轮为第 3 条活动记录。`git diff --check` 与 `git diff --cached --check` 均为 **`0`**；**本轮经独立 L2 `APPROVED`（0 P0 / 0 P1 / 2 非阻塞 P2 留待第 4 步前收口），按常规独立提交固化切片 3D**。

---

[历史 Step M6 第 4～6 轮执行记录](archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/IMPLEMENTATION.md) · [历史索引](archive/INDEX.md) · [当前状态](STATUS.md)
