# 独立审核记录（归档）：HK-CORE-012 第 1 轮（第 1 步切片：步骤 0 + 1A + 1B）

## HK-CORE-012 第 1 轮（第 1 步切片：步骤 0 + 1A + 1B｜2026-12-30｜`Review Tier: L2`）

- **结论**：**`APPROVED`（仅限当前送审切片：步骤 0 + 第 1 步 `1A` 前置职责拆分与余量核验 + `1B` 开局 `TryStart` 重开清理）**。
- **审核口径**：严格按 **`Review Tier: L2`**、[HK-CORE-010 单机口径](../../../PlanDocs/HK-CORE-010/PROPOSAL.md)、[HK-CORE-012 第 3 轮定稿](../../../PlanDocs/HK-CORE-012/PROPOSAL.md) 与 [独立终审](../../../PlanDocs/HK-CORE-012/REVIEW.md) 执行。第 2～4 步（A～E 项与全量终验）尚未开工，不在本切片审核及打回范围内；`Step 29A` 继续维持暂缓，直至 HK-CORE-012 全部 4 步闭环通过 L2 终审。
- **基线与审查范围**：分支 `codex/architecture-eval`，基线提交 `143f868`，工作树增量涵盖 `Source/HeroKillCore/{Public,Private}/Kernel/` 30 个修改文件、4 个新增实现文件及 `Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp`。未修改任何业务源码与测试代码。

### 逐项裁定（按项目规则第 9 条标注）

| 审查项 | 裁定 | 独立核查证据 |
| --- | --- | --- |
| **步骤 0：底账锁定与基线核对** | **通过** | `CRDocs/IMPLEMENTATION.md` 已锁定基线 `143f868`、全轮 A～F 批准依据与原断言定位、第 1 步开工前 77 个 `Kernel/` 文件末行快照，工作树无 `Binaries/`、`Intermediate/`、`DerivedDataCache/`、`Saved/` 脏产物。 |
| **1A：前置职责拆分与余量核验** | **等价** | 1）**真 SRP 拆分、无机械伪拆分**：`HKBattleFlowContexts.h`（431 → **562**，≤611）内聚归组 4 个纯值状态结构（`FHKRootContinuationState`、`FHKFlowRequestState`、`FHKBattleLastSummary`、`FHKBattleFramePools`）；4 个新建实现文件按完整职责边界切分，无半截函数或 `Utils`/`MiscHelper` 垃圾桶——`HKCardDrawWritePoint.cpp`（191）承接完整 `CommitDraw`、`HKTrickDecision.cpp`（261）承接完整 `HandleTrickDecision`、`HKDelayedTestSupport.cpp`（164）承接全部 `#if WITH_DEV_AUTOMATION_TESTS` 延时布场与故障注入（且顺带把原文件遗漏宏包裹的 `TestOnly_PlaceDelayedTrickSetup` 与头文件宏声明对齐）、`HKBattleFlowRequests.cpp`（158）承接完整 `MapToBaseRequestKind`/`OpenFlowRequest`/`SubmitDecision`；`IsPhaseScheduledToSkip` 迁至 `HKBattleFlowDiagnostics.cpp`。<br>2）**纯重构等价核验**：独立脚本对全部 22 个其余修改的 `Kernel/*.cpp` 做前缀归一化比对，确认 **100% 仅机械成员前缀替换**；对 4 个迁出函数体及剩余源文件做去前缀语义 diff，确认 `CommitDraw`、`HKCardMoveWritePoint`、`HandleTrickDecision`、`HKTrickResolve`、`HKDelayedFlow`、`HKBattleFlowRequests` 均零业务语义漂移；`ClearAllPendingContinuations()` 收敛为 `RootCont.Reset()`，全目录反查 `PendingActiveSkillSnap` 仅在待办判定与 `Advance()` 使用，重置语义安全等价。<br>3）**行数余量红线**：独立扫描 `Source/HeroKillCore/{Public,Private}/Kernel/` 全 **81** 个文件（`count('\n') + 1` 口径），**`>= 800` 行数为 0**；`HKBattleFlowKernel.h` 由 **799 → 736**（**净减 63 行**，满足 `≥ 60` 行要求，余量 64 行）；`HKStrikeResolve.cpp` 维持 **791**、`HKKernelWritePoints.cpp` 维持 **781**，均零直接追加。<br>4）**1A 等价回归**：`AutomationReports/Run_20261230_160655_2a7237/index.json`（`16:08:14`）实核 **508/508** 全 `Success`（0 失败 0 警告 0 漏跑），与基线 `Run_20261229_214258_cc9df5/index.json` 用例集合双向差集为空。 |
| **1B：开局 `TryStart` 重开清理** | **已批准变化** | 1）**成员全闭环与守卫保留**：独立脚本逐一核对 `FHKBattleFlowKernel` 全部 **73** 个成员变量与 `HKBattleFlowStartup.cpp:332-417` 提交区——70 个成员直接重置或覆盖，`RootCont` 在所有校验通过后（第 334 行）完整复用 `ClearAllPendingContinuations()` 清零（涵盖 `PendingActiveSource`、`bPendingActiveSkillStart`、快照与游标及全部根续点），仅余 `bResumingAction` 与 `bResumingOpportunity` 2 个成员未被覆写；全目录反查确认两恢复位仅通过 `TGuardValue<bool>` 作用域守卫修改（`HKBattleFlowWindows.cpp:539`、`HKStrikeFlow.cpp:500-501`），完整保留。<br>2）**辅助字段与开发故障位**：`LastSummary.Reset()`（含 `LastSettledGroupCard`/`LastGroupTurn`/`LastGroupActor` 等）、`RequestState.ResetForNewBattle()`、`Pools.ResetAll()`、`FrameStack.Reset()` 及 `#if WITH_DEV_AUTOMATION_TESTS` 内 `bTestFailAfterDecisionCommit = false;`、`bTestFailBeforeDelayedDraw = false;` 均已补齐；`Zones = MoveTemp(LocalZones)` 同步刷新底层牌区。<br>3）**非法重开零副作用**：核查 `HKBattleFlowStartup.cpp:157-331` 全部前置校验仅操作局部变量，且调用的 `InitializeStartLoadouts`、`InitializeStartSealsAndProb`、`PrepareOpeningStateAndFacts` 均为 `const` 方法，失败绝对零副作用。<br>4）**正反单测与修前失败实证**：通读 `HeroKillS20SkillActivationTest.cpp:423-594` 新增 `HeroKill.S20.HK012.RestartCleanupFromCostAndDrawWait`，覆盖主动技费用等待（`S07=0`）与摸后等待（`S07=1, S08=0`）两类时点的非法重开（保旧局 ID/原请求号/事实/审计/编号/手牌/续点且原号续跑至 `S07=1, S08=1`）与合法重开（拒旧请求、清 `bTestFailAfterDecisionCommit` 并逐项比对全新实例的首推进、三流随机、预算、事实、审计与四牌区）。核查修前报告 `AutomationReports/Run_20261230_160926_f42d4b/index.json`（`16:09:40`）确为 `1` 项失败、12 条断言精确命中费用等待与摸后等待两例合法重开残留续点与首推进阻断（两例非法重开已通过），与问题根因完全吻合。 |
| **工程门禁与同版证据链** | **通过** | 1）**时间戳同版核验**：最新源码改动为 `HKBattleFlowStartup.cpp`（`2026-12-30 16:10:03`），`UnrealEditor-HeroKillCore.dll` 编译于 `16:10:20`（`UnrealEditor-HeroKillTests.dll` 编译于 `16:09:22`），修后全量报告 `AutomationReports/Run_20261230_161030_da8297/index.json` 生成于 `16:11:18`（严格晚于最新源码与 DLL），确为同版运行证据。<br>2）**全量无头回归**：实核 `Run_20261230_161030_da8297/index.json` 为 **509/509** 全 `Success`（`succeeded=509 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`，509 唯一用例名），相对基线 `Run_20261229_214258_cc9df5` 缺失 **0**、唯一新增 `HeroKill.S20.HK012.RestartCleanupFromCostAndDrawWait`；嵌套（15 项）、重开（2 项）、模糊（2 项）、回收（5 项）、快照（5 项）、规模（2 项）、基准（3 项）全绿。<br>3）**独立复跑静态与 Git 门禁**：审核者本轮独立执行 `Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 290 文件、最长 990 行、`ERROR 0 / WARN 0 / INFO 13`，新增与修改的 `Kernel/` 生产代码注释均为中文且 **0 处审查编号**）；独立执行 `git diff --check` 退出码 **`0`**、`git diff --cached --check` 退出码 **`0`**。 |

### 分级问题清单

- **P0**：无。
- **P1**：无。
- **P2 / 非阻塞备注**：
  - 无缺陷打回项。
  - （非阻塞风格提示）`HKBattleFlowTestSupport.cpp:29` 的 `TestOnly_HasPendingContinuations()` 现写为 `HasPendingRootContinuation() || RootCont.TurnResumeStep != EFlowTurnResumeStep::None`，与 `RootCont.HasAnyPending()` 语义等价，后续顺手改到该文件时可直接委托 `RootCont.HasAnyPending()`，无需为此单改。

### 未验证与后续边界（不阻断本切片）

- 本轮 `APPROVED` **仅覆盖步骤 0 + 第 1 步（1A + 1B）**；第 2 步（A 项统一异步摸牌 `D04` 与顺序）、第 3 步（3A～3D：B/C/D/E 项）、第 4 步（全量同版五项门禁与最终 L2 终审）均尚未开工。
- Step 34 正式会话复用复验按方案留待后续正式步；`CRDocs/DEFERRED.md` 维持 `M5-R1-03`、`M5-R8-10` 与 `M2-D05` 原边界。
