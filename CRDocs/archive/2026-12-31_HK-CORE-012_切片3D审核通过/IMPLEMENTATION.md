# 执行记录（IMPLEMENTATION）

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
5. **三轮归档与后续边界**：最旧一轮 `切片 3B 初审` 已在提交 `34c742e` 归档至 [`archive/2026-12-30_HK-CORE-012_切片3B初审打回与C项主体/`](../2026-12-30_HK-CORE-012_切片3B初审打回与C项主体/INDEX.md)。`git diff --check` 与 `git diff --cached --check` 均为 **`0`**；**本轮经独立 L2 `APPROVED`（0 P0 / 0 P1 / 2 非阻塞 P2 留待第 4 步前收口），已于提交 `8f74895` 固化并推送至 `origin/codex/architecture-eval`**。
