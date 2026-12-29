# 独立审核记录（REVIEW）

## Step M6 第 6 轮（第 1～8 批全部放行｜同版切流门禁与双树复验闭环）· 2026-12-29 · L2 · **APPROVED**

### 第 8 批与 Step M6 最终 L2 终审结论（2026-12-29 · `M6-R1-01/02/03/04/06` 全部 `RESOLVED` · **`APPROVED`**）

独立终审 Step M6 第 6 轮**第 8 批交付（同版切流门禁与双树拆旧复验）**及整个 Step M6 冻结候选（分支 `codex/architecture-eval`，基线 `21ded6f`，`HEAD=65ea801`，`Review Tier: L2`）。按 [HK-CORE-007 验收门禁](../PlanDocs/HK-CORE-007/VALIDATION.md#L90)、[HK-CORE-008](../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)、[HK-CORE-009](../PlanDocs/HK-CORE-009/PROPOSAL.md#L114)、[HK-CORE-010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)与[规则第九条](../.claude/Rules.md#L68)，逐项独立核查冻结清单哈希、双树文件字节一致性、67 份旧文件与探针移除完整性、旧入口零依赖、8.1～8.5 严格时间顺序、全部原始报告 JSON 及独立双树编译/静态/全量无头回归。

**终审结论：未发现正式玩家或 AI 路径 P0/P1，无工程阻断缺陷；第 8 批全部 5 步切流门禁与双树复验 100% 闭合，`M6-R1-01 / 02 / 03 / 04 / 06` 全部核销为 `RESOLVED`（`M6-R1-05` 与 `M2-D04` 维持 `RESOLVED`），Step M6 独立 L2 终审正式签发 `APPROVED`！** 2026-12-26 首次主树拆旧的历史时序缺证事实如实独立保留、不作追认；本次签发严格依据冻结同版候选（SHA-256 `16794eb4...`）上完整重建并经独立复验的 `8.1 → 8.2 → 8.3 → 8.4 → 8.5` 全证据链。活动区当前保留第 4～6 轮，无需新增归档；暂未提交 Git，待用户确认后由执行者完成记忆刷新、Step M6 独立提交与归档准备，再开启 `Step 29A`。

#### 1. `M6-R1-01 ～ M6-R1-06` 与 `M2-D04` 终审核销总账

| 问题 ID | 终审核销证据汇总 | 结论 |
| --- | --- | --- |
| **`M6-R1-01`** | 174 原名全覆盖且零缺失：47 正文一致 + 46 原业务等价 + 5 批准变化沿用原证据，第 1～6 批累计 **76/76 项**原例与用户批准全部七项兼容方案（**`1A～7A`**）悉数通过独立 L2 阶段复核，并在本冻结候选 `8.3`（`516/516`）与独立双树 `508/508` 完整复跑通过。 | **`RESOLVED`** |
| **`M6-R1-02`** | 原例 `69` 完整恢复双席演示快照、PCG 流号 `199` 驱动与 12 类业务帧全层只读快照（`Orig69-PCG199` 双树逐字一致，`NonTopRestore=325, Budget=0, Fault=0`）；同版 `8.3` 隔离双核 `OriginalFuzzDiff` 30/30 首分歧全落已采纳 `B310/M4`、`SeededTurns` 30/30 逐种子核平 15 次敌方救援（`B2`）与 15 局终局差异（`B83`）、`ExtendedActions` 12/12（含 2 局非空死亡席判定区）`UnexplainedDiff=0`；独立保留 `MultiSeat-30` 与 `M6 Fuzz-20`。 | **`RESOLVED`** |
| **`M6-R1-03`** | [HKAtomicCatalog.cpp](../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp) 全部 164 项对齐 58 个统一内核真实生产符号（0 缺失、0 占位符）；`P02` 放弃/取消/`ConditionSkipped` 漏斗与正式 `FHeroKillProgressionService::SettleAndRecordBattleOutcome` 冷读、`S10/S11`、`Q01～05`、`TryStart` 重开隔离（`B7-R1-01`）、真实 `M02` 重放防重（`B7-R1-03`）、`06.02`/`05.28` 及 159 行矩阵/原 30 行/05-A～F 全部闭合。 | **`RESOLVED`** |
| **`M6-R1-04`** | 同一 `FHKBattleFlowKernel` 实例贯通 M1～M3 六阶段全链与 `07.10` 被跳席延时留置延长至次轮真实无懈/翻牌/弃置/跳出牌，并在冻结候选独立双树 `508/508` 复跑通过。 | **`RESOLVED`** |
| **`M6-R1-05` / `M2-D04`** | 维持第 2 轮独立 L2 核销，且在冻结候选独立双树 `508/508` 复跑 `HeroKill.M6.D04.PersistenceRoundTripAndNewKernelSettlement` 通过。 | **`RESOLVED`** |
| **`M6-R1-06`** | 保留 2026-12-26 首次切流时序缺证事实（不追认）；本第 8 批在零改动的冻结同版候选（SHA-256 `16794eb4...`）上严格按序完成 `8.1` 保全冻结 → `8.2` 界定旧入口 → `8.3` 拆旧前隔离先验 `516/516` 全通 → `8.4` 同副本移除 67 文件并 100% 字节对齐 297 文件 → `8.5` 双树拆后 `508/508` 与全套五项门禁，且全部经独立 L2 复验 100% 吻合。 | **`RESOLVED`** |

#### 2. 第 8 批独立 L2 复验实测证据

| 独立核验项目 | 独立实测结果与证据 |
| --- | --- |
| 冻结清单与零漂移 | 第 7 批放行后主树 `Source/` 278 份文件 mtime 全早于 `16:30`（全程零改源码）；脚本独立逐文件计算全部 **`297` 份**冻结文件（`HeroKill.uproject` 1、`Source/` 278、`Content/GameData/` 7、`Config/` 3、`Tools/Scripts/` 8）SHA-256，与 [8.1_frozen_manifest.json](M6_R6_B8_Evidence/8.1_frozen_manifest.json) **0 缺失 / 0 失配**，且主树与拆后隔离副本 **100% 字节一致（0 差异）**。 |
| 拆旧彻底性与零旧依赖 | 核对 `git diff --name-status 21ded6f -- Source/` 精确删除 64 份旧战斗文件（与 `8.1_deleted_64.txt` 100% 吻合）；全部 **67** 份移除清单（64 旧核 + 3 份隔离 Pair 探针）在主树与隔离副本残留均为 **`0`**；正则扫描主树全部 278 份 `Source/` 文件，对 64 个旧头文件 `#include` 为 **`0`**，对 `\bFHeroKillBattle\b` 非注释引用为 **`0`**（仅 8 处中文说明注释）。 |
| 时序链与前置 `8.3` 直查 | 核验两份 483/483 基线报告（`195516` 与 `233457`）名称集合 100% 相同；直查 `8.3` 拆旧前隔离报告 [Run_20261229_164822_7a589f/index.json](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_164822_7a589f/index.json)：`reportCreatedOn=2026.12.29-16.49.13`（严格早于 `8.4` 拆旧 `16:49:44`），`516/516` 全绿（0 失败 / 0 警告 / 0 漏跑 / 0 进行中），`KP08`、`M6.Bench`、`Pair.*` 8 项与 10 万次守恒/5σ 全部达标；`8.5` 拆后双树报告（`16:52:28` / `16:53:18`）严格晚于 `8.4` 拆旧与 `8.5` 隔离重编（`16:51:20`，83.86s）。 |
| 独立双树编译与静态 | 独立运行主树与隔离副本 `BuildEditor.bat` 均退出码 **`0`**（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`）；独立运行主树 `StaticGuard.bat` 与隔离副本（主树 `.git` + 临时索引）`StaticGuard.bat` 均退出码 **`0`**，完全一致（`扫描 286 个手写文件，最长 990 行`，**`ERROR 0 / WARN 0 / INFO 13`**）；独立脚本核验 `Kernel/` 全部 **77** 文件严格 `< 800` 行（最长 `HKBattleFlowKernel.h` `798`、`HKStrikeResolve.cpp` `790`、`HKBattleFlowKernel.cpp` `787`）；两类 `git diff --check` 均退出码 `0`，无构建脏产物混入工作区。 |
| 独立双树全量无头回归 | 独立运行主树全量 **[`Run_20261229_170302_442500/index.json`](../AutomationReports/Run_20261229_170302_442500/index.json)** 与隔离副本全量 **[`Run_20261229_170354_338a0a/index.json`](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_170354_338a0a/index.json)** 均退出码 **`0`**、**`508/508` 全绿**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中）。逐名核对两树 `508` 集合 **0 差异**、相对 `8.3` 恰减少 8 项 `Pair.*`、相对 `483` 基线 **0 缺失 + 25 项增量**、`S19B.Fuzz` 全绿。关键指标：10 万次移牌 `MoveSeqDelta=100000, UObjectDelta=0`、10 万次 5σ `Hits=35153 ∈ [34246,35754], UObjectDelta=0`、`M6.Bench` 主树 `Avg=0.1034ms / P95=0.1129ms`（隔离 `0.1026ms / 0.1142ms`）、`KP08` 主树 `avg=0.0466ms / p95=0.0479ms / maxDepth=5 / peakBudget=8/256 / PeakPhysMB=1613.7平坦`（隔离 `0.0675ms / 0.1040ms / 1606.0平坦`）、`Orig69-PCG199` / `MultiSeat-30` / `M6 Fuzz-20` 双树逐字一致。 |

#### 3. 边界声明与后续非阻塞提醒

- **未验证边界与活动延期**：本次 `APPROVED` 仅代表本机 Windows UE 5.4.3 无头战斗内核、全量回归及隔离 SQLite 持久化范围通过；正式桌面 UI、AI 整局、完整正式牌/将/印内容与独立 Shipping 打包尚未验收。[DEFERRED.md](DEFERRED.md) 维持登记 `M5-R1-03`、`M5-R8-10` 与 Step 39 的 `M2-D05`。
- **非阻塞架构提醒（面向 Step 29A～32K）**：[HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 当前已达 **`798` 行**（距 `< 800` 硬红线仅余 **2 行**），后续进入 `Step 29A` 及正式内容扩展前，如需新增内核公开入口或字段，严禁向该头文件直接追加，须优先通过独立子模块/组合单元或先迁出声明保持余量。

- **下一步**：用户可批准执行者按项目记忆规则收口 **Step M6**（刷新 `.claude/SessionBrief.md` 与 `.claude/Plan.md` 划掉 M6、按需归档 M6 审查材料、执行带步骤号的独立 Git 提交 `Step M6: ...`），提交完成后正式开启 **`Step 29A`**（锁定正式牌表与逐牌验收底账）。

---

### 第 7 批短补漏复核结论（2026-12-29 · `B7-R1-01 / 02 / 03` 全部 `RESOLVED` · 第 7 批放行）

独立复核第 6 轮**第 7 批短补漏交付**（5 份源码：`HKBattleFlowStartup.cpp`、`HKBattleFlowAuditRecords.cpp`、`HKProbabilityRuntime.{h,cpp}`、`HeroKillM6Batch7AuditTest.cpp`，零改动 `HKBattleFlowKernel.h`；分支 `codex/architecture-eval`，基线 `21ded6f`）。逐行核查 `B7-R1-01 / 02 / 03` 源码与测试断言、双树 SHA-256 同步一致性及独立双树全量/双核回归。**未发现新的正式玩家或 AI 路径 P0/P1；`B7-R1-01 / 02 / 03` 与 3 处文档数字偏差全部闭合（`RESOLVED`），第 7 批（7A + 7B）阶段门禁正式放行，准予启动第 8 批（必经同版切流门禁：8.1 保全与冻结 → 8.2 界定旧入口 → 8.3 隔离先验硬停点 → 8.4 同副本拆旧与字节核对 → 8.5 双树拆后复验并送独立 L2 终审）。整体 Step M6 仍未闭环，维持 `REJECTED`（`M6-R1-01/02/03/04/06` 待第 8 批冻结同版证据后统一终审核销，`05`/`M2-D04` 维持 `RESOLVED`），暂不提交 Git、不进入 `29A`。** 活动区保留第 4～6 轮，无需新增归档。

#### 1. `B7-R1-01 / 02 / 03` 逐项复核核销

| 编号 | 独立复核证据 | 结论 |
| --- | --- | --- |
| **`B7-R1-01`** | [HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L451-L458) `TryStart()` 已补齐 `LastCompletedRootEventId = 0ULL`、`LastClosedRequestSeq = 0ULL`、`AuditRecords.Reset()`、`NextAuditFactId = 1ULL` 四项重置；[HeroKillM6Batch7AuditTest.cpp](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L605-L627) 实测同实例连开两局（`7010 -> 7012`），硬断言重开后 `AuditRecords.Num()==0`、第二局首条 `S11==1`、`Q04==1`、`FactId==1` 且全部归属 `BattleId==7012`。 | **`RESOLVED`** |
| **`B7-R1-02`** | [HKProbabilityRuntime.h](../Source/HeroKillCore/Public/Kernel/HKProbabilityRuntime.h#L75) 增 `bConditionFailed`，[HKProbabilityRuntime.cpp](../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L64-L68) 与 [HKBattleFlowAuditRecords.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuditRecords.cpp#L257-L268) 严格分离 `bSourceActive`/`bSourceDisabled` 与 `bConditionFailed`，彻底消除 `ConditionSkipped` 死代码；[HeroKillM6Batch7AuditTest.cpp](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L218-L558) 已删除死变量 `DupSpec` 并以精确 8 段稳定锚点键实调 `RecordOpportunitySkipOrDecline` 与 `EvaluateHookBatch` 验证幂等防重；补齐支付取消时强制项 `SK_B7_MAND`、他席 `SK_B7_S1_OPT` 与次轮新机会照常；补齐真实 `ConditionSkipped`（挂起装入 `SUP_B7_ZERO_LIMIT` 记漏斗与 `P02`）、无关印（`HookKind::None`）与被封锁来源（`bDisabled`）对照；SQLite 落库已切换为正式生产入口 `FHeroKillProgressionService::SettleAndRecordBattleOutcome` 并关库冷读核平两行。 | **`RESOLVED`** |
| **`B7-R1-03`** | [HeroKillM6Batch7AuditTest.cpp](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L826-L862) 先执行 `TryBeginStrike` 产出当前根真实 `M02` 事实，改用硬断言 `if (!TestNotNull(..., Sample)) return false;`，真实执行 `TestOnly_ReplayFact(SampleCopy)`（含 `FactReplaySkipped:Fact=<id>` 日志与 6 项零副作用校验）及 `TestOnly_ReplayFact(Mut)` 异载荷拒绝与 6 项零副作用校验。 | **`RESOLVED`** |

#### 2. 独立双树工程门禁与行数/行号核查

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立双树编译与静态 | 主树与隔离副本 `BuildEditor.bat` 均退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，Target is up to date）；主树 `StaticGuard.bat` 退出码 `0`（`286` 文件，最长 `990` 行，`ERROR 0 / WARN 0 / INFO 13`）；`Kernel/` 全 `77` 文件严格 `< 800` 行，**`HKBattleFlowKernel.h` 保持 `798` 行（零增行）**；两类 `git diff --check` 均退出码 `0`。 |
| 独立双树无头回归 | 独立执行主树全量 `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出码 `0`，**[主树全量 508/508 全绿](../AutomationReports/Run_20261229_163127_d5dd05/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中）；独立执行隔离副本双核回查退出码 `0`，**[隔离双核 17/17 全绿](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_163236_1d10ce/index.json)**（全部 8 项 `Pair.*` + `S19B.Fuzz` + `M6.Fuzz` + 5 项 `Batch7` + 2 项 `UnifiedState`）。同步核验执行者报告 `508/508`（`Run_20261229_162500_588dd0`）与 `17/17`（`Run_20261229_162552_0bbe9d`）一致。 |
| 同步与文档精确度 | 双树 `277` 份共用 `Source/` 文件 SHA-256 **0 失配**（主树 `278`、隔离 `345` = `278` + `64` 旧核 + `3` 份 Pair 探针，**未拆旧**）；脚本逐项核验 `HeroKillM6Batch7AuditTest.cpp`（`865` 行）全部 `5/5` `RunTest` 行号（`L114 / L159 / L563 / L654 / L764`）与 `HKAtomicCatalog.cpp` `58` 个唯一符号数 **100% 精确匹配**。 |

#### 3. 第 8 批必经切流门禁前置提醒（严禁跳过或颠倒顺序）

1. **严格按 `8.1 → 8.2 → 8.3（硬停点）→ 8.4 → 8.5` 顺序留证**：任一 `8.3` 前置指标未过严禁拆旧；若第 8 批期间修改任何源码，必须重新冻结清单/哈希并重验受影响的前置证据。
2. **拆旧清单含全部 3 份隔离 Pair 探针**：`8.2` 界定与 `8.4` 拆旧清单须包含 `64` 个旧核文件 + **3 份隔离探针**（`HeroKillM6PairProbe.cpp`、`HeroKillM6PairDiffProbe.cpp`、`HeroKillM6PairExtProbe.cpp`），并还原 `HeroKillTests.Build.cs` 至主树版本，核对拆后隔离副本与冻结主树全部 **`278` 份 `Source/` 文件**及 `Content/GameData`、`Config`、`Tools/Scripts` **100% 字节一致**。
3. **隔离树无 `.git` 时的静态检查方法**：`8.3` 与 `8.5` 在隔离副本跑 `StaticGuard.bat` 时，沿用主树 Git 元数据 + 隔离工作目录 + 独立临时索引覆盖全部未跟踪源文件并留存输出。

- **下一步**：用户可批准执行者启动 **第 8 批（必经同版切流门禁、同副本拆旧与双树复验）**，完成后置 `CRDocs/STATUS.md` 为 `READY_FOR_REVIEW` 交独立 L2 终审（**严禁自行写 `APPROVED`、未经授权不得提交 Git、严禁进入 `29A`**）。

---

### 第 7 批阶段复核结论（2026-12-29 · 7A 生产写点与 164 目录对齐 + 7B 矩阵/06.02/05.28/07.10/M1～M3 · `REJECTED` 需短补漏）

独立复核第 6 轮**第 7 批交付**（9 份 Kernel 源码含新增 `HKBattleFlowAuditRecords.cpp`、3 份测试源码含新增 `HeroKillM6Batch7AuditTest.cpp` 及双树同步；分支 `codex/architecture-eval`，基线 `21ded6f`）。按 [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md#L76-L93)、[执行提示 `011-R2-N1`](../PlanDocs/DECISIONS.md#L311)、[010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)与[规则第九条](../.claude/Rules.md#L68)逐项检查源码逻辑、164 项符号映射、重开隔离、测试断言可执行性与双树工程门禁。

**结论：第 7 批主体架构方向正确（独立 `AuditRecords` 零污染、164 项符号全真实、稳定锚点已解耦 `LoadoutRollCount`、`06.02`/`05.28`/`07.10` 核心断言扎实），但在实码审查中发现 3 项须在第 8 批冻结切流前收口的明确缺口（1 项重开隔离漏清生产缺陷 + 1 项 `ConditionSkipped` 死代码与 `P02` 必验分支缺漏 + 1 项 `if (Sample)` 永假死测试分支触犯规则第九条）。第 7 批暂不放行，退回做一次聚焦短补漏（预计仅改 `HKBattleFlowStartup.cpp`、`HKBattleFlowAuditRecords.cpp`、`HKProbabilityRuntime.cpp` 与 `HeroKillM6Batch7AuditTest.cpp`，零增加 `HKBattleFlowKernel.h` 行数），复核通过后再进入第 8 批。整体 Step M6 仍维持 `REJECTED`（`M6-R1-01/02/03/04/06` OPEN，`05`/`M2-D04` 维持 `RESOLVED`），未拆旧、未提交 Git、未进入 `29A`。** 活动区保留第 4～6 轮，无需新增归档。

#### 1. 独立工程复跑与已通过项确认

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立双树编译与静态 | 主树与隔离副本 `BuildEditor.bat` 均退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`）；主树 `StaticGuard.bat` 退出码 `0`（`286` 文件，最长 `990` 行，`ERROR 0 / WARN 0 / INFO 13`）；`Kernel/` 全部 `77` 文件严格 `< 800` 行（最长 `HKBattleFlowKernel.h` **`798`** 仅余 2 行、`HKStrikeResolve.cpp` `790`、`HKBattleFlowKernel.cpp` `787`、`HKBattleFlowAuditRecords.cpp` `336`）。 |
| 独立无头复跑与同步 | 独立执行主树定向 `StartsWith:HeroKill.M6.Batch7.+StartsWith:HeroKill.M6.UnifiedState.+StartsWith:HeroKill.S28C05.05_28+StartsWith:HeroKill.S28C12.` 退出码 `0`，**[20/20 全绿](../AutomationReports/Run_20261229_161152_10b480/index.json)**；核验执行者主树 [508/508](../AutomationReports/Run_20261229_160118_ac8a67/index.json) 与隔离副本双核回查 [17/17](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_160636_894e06/index.json) 均零失败；双树 `277` 份共用源码 SHA-256 **0 失配**，隔离副本 `345` 份源码完好保留 64 旧核与 3 份 Pair 探针未拆旧；两类 `git diff --check` 退出码 `0`。 |
| 已确认闭合的部分 | ① **164 项目录符号**：脚本独立解析 [HKAtomicCatalog.cpp](../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp) 全部 **164** 项，提取 **58** 个唯一符号在 `Source/HeroKillCore` **0 缺失**、**0 旧核/占位符残留**，仅 `L12`/`H16` 标 `FixtureOnly`；② **`011-R2-N1` 稳定锚点**：`MakeStableLoadoutOpportunityKey` 已彻底解耦 `LoadoutRollCount`；③ **`06.02`**（`Batch7 L395` 两底转杀恰好空手 + 决斗重复底牌保号零变重提）、**`05.28`**（`S28C05B L525` `WaitCount==2` + `Batch7 L505` 前段业务双等待额外推进一致）及 **`07.10`**（`M6Unified L618` 同局被跳席 1 放画地零提前翻牌并延长至次轮真实无懈/翻牌/弃置/跳出牌）均核查通过。 |

#### 2. 阻断第 7 批放行的 3 项短补漏清单（须全部闭合后复核）

| 编号 | 分级与归类 | 源码落点与实证根因 | 最小治本修法与验收条件 |
| --- | --- | --- | --- |
| **`B7-R1-01`** | **工程/重开隔离缺陷**（正式单机重开可达） | [HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L449-L457)：`TryStart()` 逐字段手工重置内核，但**遗漏第 7 批新增的 4 个成员**（`AuditRecords`、`NextAuditFactId`、`LastCompletedRootEventId`、`LastClosedRequestSeq`）。单机同一 `FHKBattleFlowKernel` 实例重开第二局时，上一局审计记录残留，且新局重置 `NextRequestSeq=1 / NextEventId=2` 后，首条 `S11`（当 `RequestSeq == LastClosedRequestSeq`）或首条 `Q04`（当 `EventId == LastCompletedRootEventId`）会被去重判断静默丢弃。 | 在 `HKBattleFlowStartup.cpp`（当前 458 行，不触碰 `HKBattleFlowKernel.h`）`TryStart` 提交段补齐 4 行重置：`AuditRecords.Reset(); NextAuditFactId = 1ULL; LastCompletedRootEventId = 0ULL; LastClosedRequestSeq = 0ULL;`；在 `HeroKillM6Batch7AuditTest.cpp` 补“同实例连开两局，第二局 `AuditRecords` 零残留且首条 `S11`/`Q04` 正常记录”回归断言。 |
| **`B7-R1-02`** | **7A 门禁缺漏与死代码**（`HK-CORE-011` L80～81） | ① **死代码矛盾**：[HKBattleFlowAuditRecords.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuditRecords.cpp#L258) 令 `Roll.bDisabled = !Inst \|\| !Inst->DisableTokens.IsEmpty() \|\| !bEligible`，随后调用 [HKProbabilityRuntime.cpp](../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L453) 的 `if (... && !Spec.bDisabled ...)` 记录 `ConditionSkipped`——当 `!bEligible` 时 `Spec.bDisabled` 必为 `true`，导致 **`ConditionSkipped` 永远无法落入 `ProbRuntime` 漏斗，L306 为死代码**；② **必验分支缺漏**：[HeroKillM6Batch7AuditTest.cpp](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L158-L323) 中：支付取消（L274～302）未验**强制项、他人与新机会照常**；未验**条件跳过（`ConditionSkipped`）**与**无关印（`HookKind::None`）**；恢复重投防重（L221～226）构造了未使用的死变量 `DupSpec`，未实际调用 `RecordOpportunitySkipOrDecline`/`EvaluateHookBatch` 验证同稳定锚点防重；SQLite 冷读（L236～270）采用裸 `INSERT`，未走正式落库入口 `FHeroKillStorageService::SettleAndRecordBattleOutcome`（`HeroKillBattleSettlement.cpp:593`）。 | ① 在 `RecordLoadoutConfirmOutcome`（与 `RecordOpportunitySkipOrDecline`）严格区分“来源失活/被封锁（`bDisabled`，不进自然/条件跳过漏斗）”与“来源有效但本次条件不满足（记 `ConditionSkipped`）”；② 补齐支付取消时**强制项、他席、新机会照常**、**条件跳过**、**无关印**与**同稳定锚点真实重投防重**正反例（删死变量 `DupSpec`），并经正式 `FHeroKillStorageService::SettleAndRecordBattleOutcome` 落库 `SkillStatistics` 后关库冷读核平 `PlayerDeclined` 与 `EffectiveNaturalRolls`。 |
| **`B7-R1-03`** | **Rules 第九条阻断**（测试断言未执行） | [HeroKillM6Batch7AuditTest.cpp](../Source/HeroKillTests/Private/HeroKillM6Batch7AuditTest.cpp#L560-L575)：`Row0528RealWaitExtraAdvanceAndReplayDedup` 第 2 段（共用防重）仅执行 `K.TryStart(Cfg, Err)`，但 `CommitOpeningDeal` 只产出 `G01/G02/G03/G04`、**绝不产生 `M02`**；L567 查找 `M02` 必返 `nullptr`，且 L568 用 `if (Sample)` 静默跳过，导致 **`TestOnly_ReplayFact` 两条防重断言从未执行**却绿灯通过（实证 `TestOnly_ReplayFact` 还要求事实属于 `CurrentRootEventId` 且已入 `DispatchedFactIndices`）。 | 在 L566 开局后执行一次真实根操作（如发起杀/弃牌）产出当前根已派发的 `M02` 事实，将 `if (Sample)` 改为硬断言 `if (!TestNotNull(TEXT("当前根必须存在已派发 M02 事实"), Sample)) return false;`，确保两条 `TestOnly_ReplayFact`（同事实幂等 + 同号异载荷拒绝）真实执行并核验副作用零增长。 |

#### 3. 顺手同步的文档小误差与行数预警（非单独阻断，随短补漏一并校正）

1. **文档精确度校正**：[IMPLEMENTATION.md](IMPLEMENTATION.md#L446-L447) 中 `Row0602` 实际 `RunTest` 行为 **`L395`**（误写 `L388`）、`Row0528` 实际为 **`L505`**（误写 `L497`）；[STATUS.md](STATUS.md#L6) 中 `HeroKillM6Batch7AuditTest.cpp` 实际为 **`578` 行**（误写 `541`）；[IMPLEMENTATION.md](IMPLEMENTATION.md#L437) 中 `HKAtomicCatalog.cpp` 唯一真实符号数为 **`58` 个**（误写 `45`）。
2. **头文件行数红线警戒**：[HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 当前已达 **`798` 行**（距 `< 800` 硬红线仅余 **2 行**），本次短补漏严禁向 `HKBattleFlowKernel.h` 新增任何行！上述全部修法均可零改动 `HKBattleFlowKernel.h` 完成。

- **下一步**：执行者仅针对 `B7-R1-01 / 02 / 03` 与文档数字误差完成**第 7 批短补漏**，同步隔离副本后复跑双树编译、全量回归（主树 508+、隔离双核 17/17）、`StaticGuard`、`Kernel < 800` 行与 `git diff --check`，更新 `IMPLEMENTATION.md` 与 `STATUS.md`（`READY_FOR_REVIEW`）后停下交独立 L2 复核；**严禁跳过复核直接进入第 8 批或拆旧**。

---

### 第 6 批阶段复核结论（2026-12-29 · 6A 原例 `69` + 6B Pair 逐种子对账与扩展动作池）

独立复核第 6 轮**第 6 批交付**（主树 4 份 Kernel 源码、2 份 Fuzz 测试源码 `HeroKillS19BFuzzSupport.h` / `HeroKillS19BFuzzTest.cpp`；隔离副本同步候选并拆分为 3 份 Pair 探针 `HeroKillM6PairProbe.cpp` / `HeroKillM6PairDiffProbe.cpp` / `HeroKillM6PairExtProbe.cpp`，保留 64 旧核未拆旧；分支 `codex/architecture-eval`，基线 `21ded6f`）。按 [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)、[010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[执行提示 `011-R2-N2`](../PlanDocs/DECISIONS.md#L312)与[规则第九条](../.claude/Rules.md#L68)逐项核查源码 diff、生产治本修法、原例 `69`（对照 `git show 21ded6f` L110～165 / L609～735 / L831～866）、Pair 逐种子明细与双树门禁。**未发现正式玩家或 AI 路径 P0/P1，无阻断缺陷；第 6 批（6A 原例 `69` 闭合为等价 + 6B 固定策略 `SeededTurns` 30 局逐种子对账、原例 `69` 双核差分与扩展动作池均闭合）准予放行，至此累计 76/76 项原例与用户裁决 `1A～7A` 已悉数通过独立 L2 阶段复核，准予进入第 7 批（`M6-R1-03/04` 生产写点、目录对齐、159 行矩阵与同局闭环）。整体 Step M6 仍未闭环，维持 `REJECTED`（`M6-R1-01/02/03/04/06` 仍 `OPEN`，待第 7～8 批与同版切流终审统一核销；`05` 与 `M2-D04` 维持 `RESOLVED`），暂不提交 Git、不进入 `29A`、未在隔离副本拆旧。** 活动区保留第 4～6 轮，无需新增归档。

#### 1. 独立双树工程复跑、同步一致性与行号核查

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立双树编译与静态 | 主树与隔离副本 `BuildEditor.bat` 均退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，Target is up to date）；主树 `StaticGuard.bat` 退出码 `0`（`284` 文件，最长 `990` 行，`ERROR 0 / WARN 0 / INFO 13`）；`Kernel/` 全部 `76` 文件严格 `< 800` 行（最长 `HKStrikeResolve.cpp` `790`、`HKBattleFlowKernel.h` `789` 零改动、`HKBattleFlowKernel.cpp` `776` 零改动、`HKTrickFlow.cpp` `717`、`HKBattleFlowDiagnostics.cpp` `581`）。 |
| 独立主树全量无头回归 | 独立执行主树 `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出码 `0`，**[主树全量 503/503 全绿](../AutomationReports/Run_20261229_153616_71bdec/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中）。逐项复核确定性指标与执行者报告 [503/503](../AutomationReports/Run_20261229_151252_039e39/index.json) 逐字吻合：`Orig69-PCG199` `Normal=29, Trunc=1(A=0,B=1), Budget=0, Fault=0, Driver=11265, Shuffle=1889, Skill=0, AI=0, NonTopRestore=325, Nested=1096`；`MultiSeat-30` `Normal=30, Trunc=0`；`M6 Comprehensive Fuzz` `Finished=20`。 |
| 独立隔离副本双核复跑 | 独立执行隔离副本 `RunHeadlessTests.bat --filter "StartsWith:HeroKill.M6.Pair+StartsWith:HeroKill.S19B.Fuzz+StartsWith:HeroKill.M6.Fuzz"` 退出码 `0`，**[隔离双核 10/10 全绿](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_153733_bb316c/index.json)**（含全部 8 项 `HeroKill.M6.Pair.*` + `S19B.Fuzz` + `M6.Fuzz`，0 失败 / 0 警告 / 0 漏跑 / 0 进行中）；同步核验执行者修前真漏洞证据 [Run_20261229_151049_593437](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_151049_593437/index.json) 与修后 [17/17](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_151222_f23e38/index.json) 真实一致。 |
| 双树同步与边界检查 | 脚本校验主树 `275` 份共用 `Source/` 文件（排除隔离 `HeroKillTests.Build.cs` 的 `bUseUnity = false;`）与隔离副本 SHA-256 **零失配（0 mismatch）**；隔离副本 `343` 份源码 = 主树 `276` + 64 旧核文件（`HeroKillBattle.h` 完好）+ 3 份隔离 Pair 探针，**未提前拆旧**；两类 `git diff --check` 均退出码 `0`，未越界触碰第 7 批或 `29A`。 |
| 行号脚本核验 | 脚本（`ReadAllLines`）逐项核验第 6 批全部 **10/10** 个 `RunTest` 行号（`S19BFuzz L624`、`M6Scale L359`、`PairDiff L253/L490`、`PairExt L136`、`PairProbe L144/L231/L283/L346/L517`），100% 精确匹配。 |

#### 2. 生产代码改动、6A 原例 `69` 与 6B 双核差分独立审查

- **生产代码最小改动（4 份文件）**：
  - [HKWindowScheduler.h](../Source/HeroKillCore/Public/Kernel/HKWindowScheduler.h#L161-L163)（+3 只读 `const` getter）与 [HKBattleFlowDiagnostics.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L337-L550) / [HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp#L18)：**通过**。`TestOnly_GetFrameStackSnapshot()` 严格包裹 `#if WITH_DEV_AUTOMATION_TESTS` 且纯只读，覆盖 `EHKFlowFrameKind` 全部 12 类业务帧（无遗漏），逐层导出公共帧头、业务游标、已付底牌/费用、等待态、子结果及 `PostEventWindow` 监听队列（`OpportunityKey=Status`、取消席、已决序组），未侵占 `HKBattleFlowKernel.{h,cpp}` 余量。
  - [HKTrickFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L501-L518)（`BeginTrickInternal`）：**通过（治本）**。扩展动作池实锤抓出 `CARD_DEMO_STEAL_ONE` / `CARD_DEMO_DISCARD_ONE` 对三区全空目标放行的生产缺陷；修复落在全内核唯一的锦囊入口 `BeginTrickInternal` 的写前校验段（先于预算预留与移牌提交），手牌+装备+判定三区全空时零副作用拒绝，且经 503/503 全量零回归验证。
- **6A 原例 `69` 判定（[S19BFuzz L624](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L624)）**：**等价（闭合）**。核实 [HeroKillS19BFuzzSupport.h](../Source/HeroKillTests/Private/HeroKillS19BFuzzSupport.h) 与 [HeroKillS19BFuzzTest.cpp](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp) 完整恢复 `21ded6f` 双席演示快照、三组基种子 `{20261213, 20261214, 20261215}` 各 10 局、流号 `199` 驱动 PCG（与局内三流分列）、30% 非法探针、75% 出牌随机起点环扫、A 组 20 局 12 轮零截断、B 组 10 局配置上限、500 步封顶、325 次非顶层帧拒绝后同号合法响应恢复及 30/30 同核双跑逐动作/全层快照/三流一致性；原观察量映射与废弃旧字段逐项说明完整；独立保留 `MultiSeat-30` 与 `HeroKill.M6.Fuzz.MultiMechanismAndDeterministicReplay`（20 局）。
- **6B 双核差分与逐种子对账（隔离副本 3 份 Pair 探针）**：**全部闭合**。
  - **`HeroKill.M6.Pair.OriginalFuzzDiff`**（`PairDiff L490`）：30/30 局双核均零故障且守恒；**30/30 局首个分歧均精确落在 `B310/M4` 单侧空无懈反制窗**（独立复跑核实 `18` 局 `OpenRequestKind_NullifyVsOther` + `12` 局 `OpenRequestPresence`，`0` 项需核查）。
  - **`HeroKill.M6.Pair.SeededTurns`**（`PairDiff L253`）：30/30 局终局一致，保留终局前 `DrawPile` 逐元素顺序比对与既有逐实体断言；逐种子实录并核平 15 次敌方救援（`B2`）与 15 局终局牌区差异（`B83`、`L11==0`、`New.Settlement==1`、旧弃堆恰为新弃堆∪死亡席三区∪新结算区无重复并集）。
  - **`HeroKill.M6.Pair.ExtendedActions`**（`PairExt L136`）：12/12 局覆盖 `Discard=40, Steal=37, Delay=20, JudgeDraw=20, NullifyFlushed=255, TerminalChecked=12, DeadJudgeNonEmpty=2`（2 局含非空死亡席判定区 `[21(CARD_DEMO_DELAY_SKIP)]`），按 `011-R2-N2` 泛化 `+ New.Settlement.Num()` 并集闭合全过且 `UnexplainedDiff=0`。其余 5 项既有 Pair 探针（`Strike`/`Equipment`/`Performance`/`DemoCards`/`Rescue`）全绿。

#### 3. 非阻塞提醒（不阻断第 6 批，供第 7～8 批留意）

1. **交接文档两处轻微数字偏差（下批顺手校正）**：[IMPLEMENTATION.md](IMPLEMENTATION.md#L335) 与 [STATUS.md](STATUS.md#L6) 所记 `HeroKillS19BFuzzSupport.h (507) / HeroKillS19BFuzzTest.cpp (757)` 实际行数为 **`527 / 764`** 行（仍远低于 1000 预警）；[IMPLEMENTATION.md](IMPLEMENTATION.md#L365) 所记 `OriginalFuzzDiff` 细分 `19 + 11` 实测（修后双树报告）为 **`18` 局 `OpenRequestKind_NullifyVsOther` + `12` 局 `OpenRequestPresence`**（合计仍 30/30 全落 `B310/M4`，0 项需核查）。
2. **轻微泛化备注（非 P0/P1）**：`HKTrickFlow.cpp:504-512` 对 `NormalDiscardOrSteal` 以 `bHasAnySelectable` 检查目标三区非空（当前单目标牌定义下完全等价；未来若有正式技能给过拆/顺牵赋 `TargetCountDelta > 0` 多目标时，建议收紧为“每个指定目标均非空”）；`HeroKillM6PairExtProbe.cpp:304` 假定终局必有 1 席阵亡（当前 12/12 均确为阵亡终局，若后续扩展种子含满轮平局可补 `IsSameTerminalOutcome` 与存活守卫）。
3. **第 7 批与第 8 批关键前置提醒**：
   - **第 7 批（7A + 7B）**：严守 **`011-R2-N1`**——抽取共用 P02 放弃/取消漏斗记账时，采用稳定窗口/候选锚点（如 `WindowEventId + Cand.OpportunityKey` 或 `FactId + SourceInstanceId + SourceGeneration`）构造防重键，**禁止耦合 `HKLoadoutFlow.cpp:452` 递增计数器 `LoadoutRollCount`**；`HKBattleFlowKernel.h`（789 行，仅余 11 行）与 `HKBattleFlowKernel.cpp`（776 行，仅余 24 行）余量极薄，7A 的 `S10/S11`、`Q01～05` 与 `P02` 结构化记录写点务必落入余量充足的单元，严守 `Kernel/` 全文件 `< 800` 行，且改动共用入口须回查受影响的前六批与双核轨迹。
   - **第 8 批拆旧清单提醒**：因第 6 批已将隔离专用 Pair 探针拆为 **3 份**（`HeroKillM6PairProbe.cpp`、`HeroKillM6PairDiffProbe.cpp`、`HeroKillM6PairExtProbe.cpp`），第 8 批 8.4 同副本拆旧时须将这 3 份探针连同 64 个旧核文件一并按清单移除，再逐文件核对拆后与冻结主树 `Source/` 100% 字节一致。

- **累计核销进展**：第 1～6 批合计 **76/76 项**原例与用户裁决 `1A～7A` 已全部通过独立 L2 阶段复核（剩余：第 7 批 `M6-R1-03/04` 生产写点、目录对齐、矩阵与同局闭环 + 第 8 批 `M6-R1-06` 同版切流门禁与全量终审）。
- **下一步**：用户可批准执行者启动 **第 7 批（7A 补齐 P02 放弃漏斗、S10/S11 与 Q01～05 记录、对齐 `HKAtomicCatalog.cpp` 164 项符号 + 7B 159 行矩阵/原 30 行/05-A～F/06.02/05.28/07.10/M1～M3 同局闭环）**，完成后停下交独立 L2 阶段复核。

---

### 第 5 批阶段复核结论（2026-12-29 · 18 项）

独立复核第 6 轮**第 5 批交付**（1 份新拆测试文件 `HeroKillS28AR2DeathOverlapTest.cpp`、9 份 `S28A`/`S28B` 测试文件与交接文档，零生产代码改动；分支 `codex/architecture-eval`，基线 `21ded6f`）。按 [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)、[010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)与[规则第九条](../.claude/Rules.md#L68)逐项核查源码 diff、拆分完整性、测试断言（对照 `git show 21ded6f`）、行号精度与工程门禁。**未发现正式玩家或 AI 路径 P0/P1，无阻断缺陷；第 5 批（18 项：`150, 151, 153, 154, 155, 156, 158, 160, 162, 163, 164, 165, 166, 167, 168, 169, 171, 172`）全部闭合为等价，准予进入第 6 批（原例 `69` + Pair 双核差分）。整体 Step M6 仍未闭环，维持 `REJECTED`（`M6-R1-01/02/03/04/06` 仍 `OPEN`，`05` 与 `M2-D04` 维持 `RESOLVED`），暂不提交 Git、不进入 `29A`。** 活动区保留第 4～6 轮，无需新增归档。

#### 1. 独立工程复跑、拆分治理、改动范围与行号核查

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立编译与静态 | `BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，Target is up to date）；`StaticGuard.bat` 退出码 `0`（283 文件，最长 990 行，`ERROR 0 / WARN 0 / INFO 13`，因 `S28AReg` 拆降至 806 行，INFO 反降 1 项）；`Kernel/` 全部 76 文件严格 `< 800` 行（最长 `HKStrikeResolve.cpp` 790、`HKBattleFlowKernel.h` 789）。 |
| 独立全量无头回归 | 独立执行 `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出码 `0`，**[主树全量 503/503 全绿](../AutomationReports/Run_20261229_145242_87bde0/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`、拆分后原例 `151`、原第 2 批位移项 `149`/`152` 及本批全部 18 项）。同步核验执行者定向报告 [Run_20261229_144753_3bb2bd](../AutomationReports/Run_20261229_144753_3bb2bd/index.json) 确为 160/160 零失败。 |
| 拆分与范围边界 | 执行者先将原例 `151` 按职责拆至 [HeroKillS28AR2DeathOverlapTest.cpp](../Source/HeroKillTests/Private/HeroKillS28AR2DeathOverlapTest.cpp)（316 行），使 `HeroKillS28ARegressionFixesTest.cpp` 从 947 行回落至 **806 行**，且确认同文件既有 `149`/`152` 内容完整无损；全部 10 份本批测试文件在 `161～806` 行间。按修改时间核验第 5 批**零生产代码改动**，未越界触碰 `HeroKillS19BFuzzTest.cpp`（69）、第 6～8 批或 `29A`；两类 `git diff --check` 均退出码 `0`，无构建脏产物混入。 |
| 行号脚本核验 | 脚本（`ReadAllLines`）逐项核验 [IMPLEMENTATION.md](IMPLEMENTATION.md#L283-L302) 第 5 批全部 **18/18** 个 `RunTest` 行号及位移后的 `149`（L299）、`152`（L500），**20/20** 100% 精确匹配。 |

#### 2. 18 项原例逐项独审判定（对照 `21ded6f` 与 [M6_R5_FOLLOWUP.md](M6_R5_FOLLOWUP.md#第五批--嵌套观察与响应18-项)）

- **150**（[S28AReg L77](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L77)）：**等价**。核齐双层反无懈恢复决斗与响应杀不占主动次、决斗非终局死亡清栈、整笔转伤救回清栈可 `TryEndPlay`、转移 `2→1` 重算豹头与防具并拒回传 `1→2`、双杀决斗第 2 轮仍需 2 杀；补齐 `M05` 嵌套反击打断已发 `DuelOldSeq` 的双杀决斗，结清后恢复父决斗重签新号并双拒旧父号与子号。
- **151**（[S28AR2Death L42](../Source/HeroKillTests/Private/HeroKillS28AR2DeathOverlapTest.cpp#L42)）：**等价**。独立拆出并核齐决斗死亡不向死人重开、紧预算 `BudgetExceeded` 无残请求、重叠两刀 `{1,2}→{1,1}` 单底牌一次弃置与各自独立 `1→3` 转移链、B76 中止第 2 刀及 B289 三态优先级（核实 [HKStrikeFlow.cpp:195](../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L195) 单目标豁免约束与 `Mode 0～2` 完全吻合）；补齐 `R2-01C` 反击回原窗 `SK_R201C_BONUS` 补刀与 4 席 `L04` 求药中断重签双拒旧求药号/子号。
- **153**（[S28AR3 L287](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp#L287)）：**等价**。核齐追杀命中与被闪、`K19` 重叠首刀追击父底牌留结算区直至第 2 刀、`K20` 反击杀归属者 B76/B132 同轮自动移交 Start（补同轮不跳轮与无末奖摸牌）、B289 自减四案与目标受伤技归属；补齐 `K21` 外层 `0→2` 被反击 `2→0` 闪后追杀子链无故障先结清并恢复外层重签新号。
- **154**（[S28AR3 L41](../Source/HeroKillTests/Private/HeroKillS28AReviewR3Test.cpp#L41)）：**等价**。核齐反击致终局与闪避/自救、`K16/K18` 嵌套濒死致真人终局（补双方 `!bAlive` 与无濒死求药）、求药前/中区分、`B248～251` 反击命中与被闪双支均恢复席 `2` 受伤技重签拒旧号再补刀（原伤不重扣），以及新增场景 14 致命反击桃救回后恢复席 `2` 受伤技重签 `> DyingSeq`。
- **155**（[S28BPay L355](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L355)）：**等价**。核齐拼点封存全席防泄密与共同揭示、五谷公开池逐席一致零暗手泄密，并补齐攻心猜测前后与舍身私密暂存/分配后全部 3 名观察者逐席暗手零泄密、请求可见性与不经发动者手牌校验。
- **156、158**（[S28BPay L42](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L42)、[S28BRev L40](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L40)）：**全部等价**。156 核齐进攻马与武器模拟支付失距拒（补三随机流不变、零移牌零扣次、保留重试命中）、博浪锤禁弃自身拒重试、双报与原生数组拒保号零移牌及单底牌适配；158 核齐武器射程模拟 `3→1` 与虎符模拟移除唯一虎符预检/提交双拒（零移牌保次 `1`）及保留虎符再杀命中。
- **160、163、164、167**（[S28BRev L86](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L86)、[S28BR2 L41](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L41)、[S28BR3 L41](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L41)、[S28BR4 L40](../Source/HeroKillTests/Private/HeroKillS28BRound4FixesTest.cpp#L40)）：**全部等价**。160 核齐越权/错用途转化/无防具零底牌均保 `Seq1` 零移牌、双闪重签 `Seq2 > Seq1` 拒重投 `Seq1` 与两张不同闪入弃堆；163 核齐防具转化互斥、零底牌红判免伤、转化闪 `C05+C07`、决斗拒错用途保号与双底牌芦叶枪不占主动次；164 核齐防具判黑同次禁重判、红牌拒黑闪转化保号零移牌与黑牌成功；167 核齐单次黑判后交手闪与双闪两支独立机会重签 `SecondSeq > FirstSeq`、两张翻牌均入弃堆与 `J04==2`。
- **162、165**（[S28BR2 L117](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L117)、[S28BR3 L95](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L95)）：**全部等价**。162 核齐舍身越界拒保号、真人诀别终局保牌零 `L10`、鸩杀自救回 `0` 血后仍拒转化药（补保号保手牌）与原生药即死、跨回收 `D07>=1` 舍身不经手零 `M07`；165 核齐零授权/超上限拒及有效上限 `2` 下 `Available=0/1/2` 双空零挂起零洗牌零故障（`S16==S17==0`）与部分/足量私密分配守恒。
- **166、168、169、171、172**（[S28BR3 L189](../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L189)、[S28BR4 L93](../Source/HeroKillTests/Private/HeroKillS28BRound4FixesTest.cpp#L93)、[S28BR5 L15](../Source/HeroKillTests/Private/HeroKillS28BRound5FixesTest.cpp#L15)、[S28BR7 L124](../Source/HeroKillTests/Private/HeroKillS28BRound7FixesTest.cpp#L124)、[S28BR7 L41](../Source/HeroKillTests/Private/HeroKillS28BRound7FixesTest.cpp#L41)）：**全部等价**。166 核齐 `H12/H11/H07` 三分类（补 `PayHp`/`LoseHp` 均 `H08==H09==0`）、驭人弃空强运与排除原因不复触、原生/转化/仿用三类妙计（狼牙末手锁三目标与强运续闪同步由 `S28BR2 L219` 覆盖）；168 核齐转化无中生有、2/1 血付血边界、妙计牌顶实体归使用者他席不变、无记录拒与限次 1 二次拒计次守恒；169 核齐篡改参数拒、五类覆盖阻断回溯（补 `Used==0` 与三随机流不变）、抵消询问前妙计触发、被抵消后仍可仿用与转化不触发妙计；171 核齐通用 `CARD_TRICK` 拒、自用仿用错目标拒零损、延时覆写记录不触妙计与过拆/决斗/借刀/五谷四类原生锦囊询问前妙计触发；172 核齐无懈错牌/伪造 `Convert` 保号零移牌原无懈留手、同号原生无懈入弃堆触发响应方妙计且不覆盖席 `0` 主动记录，以及主动杀与主动药分局覆盖记录阻断回溯。

#### 3. 非阻塞提醒（不阻断第 5 批，供第 6 批提前防范）

1. **第 6 批目标文件余量预警（首要留意）**：
   - [HeroKillS19BFuzzTest.cpp](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp) 当前 **841 行**（距 1000 预警余 159 行），隔离副本 [HeroKillM6PairProbe.cpp](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp) 当前 **867 行**（距 1000 预警余 133 行）。第 6 批恢复原策略驱动与补全 Pair 逐种子对账/扩展动作池时，如净增会逼近 1000 行，务必按职责提前拆出辅助单元，严守 `StaticGuard` 零 WARN。
   - [HKBattleFlowKernel.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 当前 **789 行**（距 `< 800` 仅余 11 行），第 6 批全层非顶层只读采集实现须落在余量充足的 [HKBattleFlowDiagnostics.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp)（367 行）与 [HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp)（399 行），头文件只加极简声明或通过独立结构/接口保持 `< 800` 行。
2. **隔离副本同步与门禁提醒**：第 6 批需在保留旧核的隔离副本 `HeroKill_M6R5_20261227_105803` 跑原例 `69` 双核差分与 `SeededTurns` 30 局逐种子对账 + 扩展动作池（注意 `011-R2-N2`：扩展动作池终局集合闭合按 `+ New.Settlement.Num()` 泛化核对），但**第 6 批仍严禁在隔离副本拆旧**（拆旧严格留待第 8 批 8.3 全通之后）。

- **累计核销进展**：第 1 批（13）+ 第 2 批（16）+ 第 3 批（14，含 `106` 随组复验）+ 第 4 批（14，含 `7A`）+ 第 5 批（18）= **75/76 项**已通过独立 L2 阶段复核（仅剩第 6 批原例 `69` + Pair 双核差分，随后第 7 批 `M6-R1-03/04` 与第 8 批 `M6-R1-06` 同版切流门禁）。
- **下一步**：用户可批准执行者启动 **第 6 批（原例 `69` 恢复原 PCG 驱动与全层非顶层快照 + 固定策略 Pair 逐种子对账与扩展动作池）**，完成后停下交独立 L2 阶段复核。

---

### 第 4 批阶段复核结论（2026-12-29 · 14 项含已批准 `7A`）

独立复核第 6 轮**第 4 批交付**（3 份测试源码 `S24` / `S25Gate` / `S25Cross` 与交接文档，零生产代码改动；分支 `codex/architecture-eval`，基线 `21ded6f`）。按 [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)、[010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[规则第九条](../.claude/Rules.md#L68)与第 2 批用户裁决 **`7A`** 逐项核查源码 diff、测试断言（对照 `git show 21ded6f`）、生产求值与校验路径、行号精度及工程门禁。**未发现正式玩家或 AI 路径 P0/P1，无阻断缺陷；第 4 批（14 项：`115, 116, 118, 119, 120, 121, 122, 123, 124, 128, 129, 130, 131, 142`，含 `124` 前段及已批准 `7A` 后段演示同名辅印 `Merge 7500 / Independent 5500`）全部闭合为等价，至此用户批准的全部七项兼容方案（`1A～7A`）已悉数闭合，准予进入第 5 批。整体 Step M6 仍未闭环，维持 `REJECTED`（`M6-R1-01/02/03/04/06` 仍 `OPEN`，`05` 与 `M2-D04` 维持 `RESOLVED`），暂不提交 Git、不进入 `29A`。** 活动区保留第 4～6 轮，无需新增归档。

#### 1. 独立工程复跑、改动范围与行号核查

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立编译与静态 | `BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，Target is up to date）；`StaticGuard.bat` 退出码 `0`（282 文件，最长 990 行，`ERROR 0 / WARN 0 / INFO 14`）；`Kernel/` 全部 76 文件严格 `< 800` 行（最长 `HKStrikeResolve.cpp` 790、`HKBattleFlowKernel.h` 789）。本批 5 份测试文件均远低于 1000 行预警：`S24=527`、`S25Gate=577`、`S25Cross=545`、`S26=374`、`S27=472`。 |
| 独立全量无头回归 | 独立执行 `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出码 `0`，**[主树全量 503/503 全绿](../AutomationReports/Run_20261229_143601_dff8cb/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 与本批全部 14 项用例）。同步核验执行者定向报告 [Run_20261229_142935_25700e](../AutomationReports/Run_20261229_142935_25700e/index.json) 确为 107/107 零失败。 |
| 范围边界与 Diff | `git diff --check` 与 `git diff --cached --check` 均退出码 `0`，无构建脏产物混入；按修改时间核验第 4 批仅改动 `HeroKillS24SealLoadoutTest.cpp`、`HeroKillS25SealRuntimeGatesTest.cpp`、`HeroKillS25CrossSourceAndSwapTest.cpp` 共 3 份测试文件，**零生产代码改动**，未越界触碰第 5～8 批、`HeroKillS19BFuzzTest.cpp` 或 `29A`。 |
| 行号脚本核验 | 脚本（`ReadAllLines`）逐项核验 [IMPLEMENTATION.md](IMPLEMENTATION.md#L228-L243) 第 4 批全部 **14/14** 个 `RunTest` 行号 100% 精确匹配。 |

#### 2. 生产求值/校验路径复查与 14 项原例（含 `7A`）逐项独审

- **生产路径独立核实（`7A` 与配装共享门禁）**：
  - [HKLoadoutEvaluation.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutEvaluation.cpp#L222-L283) `CollectModifiers` 对 `Merge` 生成不含槽位号的 `Support:<Seat>:<SealId>` 并按高等级去重（`7500`），对 `Independent` 生成 `Support:<Seat>:<SealId>:<02d Level>` 并按 `(Priority 降序, SourceKey 升序, ModifierId 升序)` 稳定排序决胜（`5500`），且同一参数多条修正按 `ModifierId` 独立取等级值不回退 `BonusBp`；
  - [HKLoadoutAssembly.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L85-L125) `ValidateSlots` 复用唯一入口 `FHeroKillSingleHeroLoadoutValidator::Validate`，确保正式模式 `Official` 严格执行 `B37～40` 拒绝同种辅印叠装；
  - [HKLoadoutFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L184-L245) `EvaluateLoadoutSkill` 统一以 `HasAvailableQuotaWithSeals` 仲裁主动与触发技能的额度压零（`bTurnLimitZeroed`），无旁路漂移。
- **14 项原例逐项判定（对照 `21ded6f` 与 [M6_R5_FOLLOWUP.md](M6_R5_FOLLOWUP.md#第四批--主辅印和跨层装配14-项)）**：
  - **115**（[S24 L76](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L76)）：**等价**。核齐孤儿辅印入局诊断（类别/槽位/印 ID/原因）、超容量/错类别/超等级/禁英雄/互斥 5 类原子拒改（互斥回指辅槽 0 并验证原槽保留）、装主印自动绑定清诊断、辅印 1/2 级预览 `4000/5000`、真实确认锁定 `5000` 与 `S24_PROB` 流水、卸主印恢复孤儿诊断。
  - **116**（[S24 L172](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L172)）：**等价**。核齐 `Reject` 拒双装、`Independent` 双实例各发动一次且卸槽 0 保槽 1 实例及计次 `1`、辅印 `Merge` 取高单次叠加（`3000+2000=5000`）、主印 `Merge` 共享实例 `Contributors 2→1` 降档 `5000→3000` 保留计次（辅印 `Reject` 同步由 `S26` L279 覆盖）。
  - **118**（[S24 L139](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L139)）：**等价**。核齐 `Cost.DiscardCount=1` 主印在位出队开问→挂起期同席他槽与他席装同名并替换原槽 0→带有效费用牌确认旧请求安全跳过、手牌零变、零抽样、无判定记录、他槽/他席零计次，日志记录 `来源已不在位`。
  - **119**（[S24 L318](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L318)）：**等价**。核齐主槽 0（4000）与主槽 1（3000）隔离、卸主槽 0 恢复孤儿且槽 1 保原实例不接管；新增自带技发动记次 `1` 后卸专属辅印仍保在位与计次 `1`。
  - **120**（[S24 L422](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L422)）：**等价**。核齐预览与结算一致、限幅封顶 `10000` 及覆盖优先级换槽日志一致；新增 `21ded6f` 原例三修正同参（`S24_PROB`/`S24_CLAMP`/`S24_ADD` + 干扰 `BonusBp=9000`），核保留 6 项、`CLAMP==1000`、`ADD==250` 不回退 `9000`、按等级稳定键决胜 `4500` 及换槽日志逐条一致。
  - **121**（[S24 L260](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L260)）：**等价**。核齐无目标 `INDEX_NONE`（3000）、席 0（3000）、席 1（2500）三路预览、非匹配目标产出 `M_TGT_SUB` 诊断，以及实伤命中席 1 结算锁定 `2500` 与 `M_TGT_SUB`。
  - **122**（[S25Gate L271](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L271)）：**等价**。核齐 3 格恰足（主摸 1、高优回血 1、低优子摸 2，`Appended=SUP_SUB_A` 先于 `Appended=SUP_SUB_B`）与 2 格少一格（保留主摸与回血、拦末项摸 2、`Faulted`、诊断 `bValid` 与守恒）。
  - **123**（[S25Gate L185](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L185)）：**等价**。核齐可选加费（0→1 / 1→2）少交保号零移牌零计次重提与净手数、强制加费隔离（零计次、零抽样、`ListenerSkipped` 日志）以及转化减费 `1→0`（交 1 张旧费用底牌被拒、零底牌出杀命中且不消耗手牌）。
  - **124**（[S25Cross L190](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L190)）：**等价（前段 + `7A` 均闭合）**。
    - 前段（L240～392，对照 `21ded6f` S25 L335～515）：双费（交 1 拒）、主摸 `2+2-1=3`、高优回血先于低优摸牌、条件替换与追加 `{COND_OWNER_ALIVE, COND_SOURCE_PRESENT, COND_TARGET_LEGAL}`、阈值 `(6000+1500)*1.2=9000`、真实 `TrySetActiveSkillIntent → TryCommitActiveSkillIntent` 发动 2 次与第 3 次超限次 `2` 拒绝，换槽前后全部 13 项快照指标（体力/手牌/实付牌/子效果轨迹/生效条件/回合与整局限次/三流/阈值/锁定日志/自然分母 `2`）逐一核平；
    - 后段 `7A`（L394～442，对照 `21ded6f` S25 L516～571）：正式模式 `Official` 显式写前拒绝同种辅印叠装（严守 `B37～40`）；演示模式 `Demo` 核齐 `Merge` 取高 **`7500`**、`Independent` 按稳定键决胜 **`5500`** 且换槽前后完整日志逐条一致，与原例 `93` 临时状态完全独立。
  - **128**（[S25Gate L35](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L35)）：**等价**。核齐 `OnSuccess`/`OnFail` 分支、确认前热换追加摸 2（共 +3）、缺 `JudgmentColor` 写前拒零移牌零抽样、转化附加写前拒零移牌零计次、错误时点 `OnUnknownTiming` 隔离、错型字符串 `DrawCount`/`Heal` 写前拒含参数名且零变，以及被动挂起确认前热换坏辅印安全跳过零手牌/零抽样/零计次。
  - **129**（[S25Cross L447](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L447)）：**等价**。核齐限次加一与加费保号重提、有限限次压零 `bTurnLimitZeroed=true` 全程零询问零计次不误判无限、费用截零空选牌直通、`OnFail` 错时点隔离，以及 `DrawCount-5` 限幅至 `0` 实测主动发动一次手牌不变且回合计次 `1`。
  - **130**（[S25Gate L492](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L492)）：**等价**。完整对齐 `21ded6f` 双分支：`BeforeStrikeDamage`（伤前增伤）与 `AfterStrikeDefended`（被闪摸牌）各带 `+1` 费用辅印，放弃防御承伤与交闪免伤两支均精确记录对应 `ListenerSkipped:` 日志、仅扣原杀零技能弃牌/误摸、零随机流、零计次、体力按分支准确且可继续 `TryEndPlay` 与守恒。
  - **131**（[S26 L198](../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp#L198)）：**等价**。对照 `21ded6f` 仅迁至 `FHKBattleFlowKernel` 并补充新内核 `GetSeatLoadoutDiagnostics(0).IsEmpty()` 校验，原逐印最高等级/越界/错槽/适用英雄、同名三策略、超槽与 3 套组合 SQLite 重启回读开局断言全量无损保留。
  - **142**（[S27 L23](../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L23)）：**等价**。对照 `21ded6f` 仅迁至 `FHKBattleFlowKernel`，保留正式星级槽位与公式、五入口（Core/AI/Data/持久化/新内核 `TryStart`）正反例一致、无主印独立辅印实触发 `1000+3900=4900`（`MOD_OFF_ACT_PROB` 与 `DrawPerTurn=1` + 技能摸 `1` = `HandBefore + 2`）、`Global`/`Target` 诊断及 `Demo` 双槽孤儿与 `UnsupportedNumericParam` 逐字一致。

#### 3. 非阻塞提醒（不阻断第 4 批，供第 5 批提前防范）

1. **第 5 批测试文件余量预警（首要留意）**：[HeroKillS28ARegressionFixesTest.cpp](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp) 当前已达 **947 行**（距 1000 行预警仅余 53 行），第 5 批须核查/补强原例 `150` 与 `151`（均落在该文件）。若补测会接近或突破 1000 行，务必先按职责拆分测试文件，避免触发 `StaticGuard` 行数 WARN；其余第 5 批 `S28A/S28B` 测试文件当前在 `137～461` 行，余量充足。`HeroKillS22CoverageTest.cpp`（990 行）与 `HKBattleFlowKernel.h`（789 行）/ `HKStrikeResolve.cpp`（790 行）余量仍薄，改动前须先核余量。
2. **轻微覆盖备注**：原例 `116` 的辅印 `Reject` 由 `S26`（`131`）覆盖，原例 `129` 的 `bTurnLimitZeroed` 经被动触发验证（独审已核实生产入口 `HKLoadoutFlow.cpp:241` 与主动技共用同一 `HasAvailableQuotaWithSeals` 门禁）；均无正式路径风险，不阻断本批。

- **累计核销进展**：第 1 批（13 项）+ 第 2 批（16 项）+ 第 3 批（14 项，另 `106` 随组复验）+ 第 4 批（14 项，含 `7A` 闭环，`1A～7A` 全部完成）= **57/76 项**已通过独立 L2 阶段复核（剩余 19 项原例：第 5 批 18 项 + 第 6 批原例 `69`；随后第 7 批 `03/04` 与第 8 批 `06` 同版切流门禁）。
- **下一步**：用户可批准执行者启动 **第 5 批（18 项：`150, 151, 153, 154, 155, 156, 158, 160, 162, 163, 164, 165, 166, 167, 168, 169, 171, 172`）**，完成后停下交独立 L2 阶段复核。

---

### 第 3 批阶段复核结论（2026-12-29 · 14 项 + `106` 随组复验）

独立复核第 6 轮**第 3 批交付**（1 份 Kernel 源码、3 份测试源码及交接文档，分支 `codex/architecture-eval`，基线 `21ded6f`）。按 [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)、[010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)与[规则第九条](../.claude/Rules.md#L68)逐项核查源码 diff、测试断言、行号精度与工程门禁。**未发现正式玩家或 AI 路径 P0/P1，无阻断缺陷；第 3 批（14 项：`36, 66, 67, 68, 97, 98, 99, 100, 101, 102, 104, 105, 107, 110`，另含 `106` 随组复验）全部闭合为等价，准予进入第 4 批（含用户已批准的 `7A` 124 后段）。整体 Step M6 仍未闭环，维持 `REJECTED`（`M6-R1-01/02/03/04/06` 仍 `OPEN`，`05` 与 `M2-D04` 维持 `RESOLVED`），暂不提交 Git、不进入 `29A`。** 活动区保留第 4～6 轮，无需新增归档。

#### 1. 独立工程复跑、改动范围与行号核查

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立编译与静态 | `BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，Target is up to date）；`StaticGuard.bat` 退出码 `0`（282 文件，最长 990 行，`ERROR 0 / WARN 0 / INFO 14`）；`Kernel/` 全部 76 文件严格 `< 800` 行（最长 `HKStrikeResolve.cpp` 790、`HKBattleFlowKernel.h` 789；本批唯一改动 `HKBattleFlowCardIO.cpp` 395 行）。 |
| 独立全量无头回归 | 独立执行 `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出码 `0`，**[主树全量 503/503 全绿](../AutomationReports/Run_20261229_142201_790c63/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 与本批全部 15 项用例，确认 `ExecutionLog` 新增记录对全工程零回归）。同步核验执行者定向报告 [Run_20261229_141724_a2f402](../AutomationReports/Run_20261229_141724_a2f402/index.json) 确为 76/76 零失败。 |
| 范围边界与 Diff | `git diff --check` 与 `git diff --cached --check` 均退出码 `0`，无构建脏产物混入；源码仅改动 `HKBattleFlowCardIO.cpp`、`HeroKillS14ZoneTrickTest.cpp`、`HeroKillS19BDispatcherTest.cpp`、`HeroKillS22CoverageTest.cpp` 共 4 份，未越界触碰第 4～8 批（`7A` 仍留第 4 批）、`HeroKillS19BFuzzTest.cpp` 或 `29A`。 |
| 行号与笔误核验 | 脚本（`ReadAllLines`）逐项核验 [IMPLEMENTATION.md](IMPLEMENTATION.md#L176-L190) 第 3 批全部 **15/15** 个 `RunTest` 行号 100% 精确匹配；第 60 行原例 `58` 的注册名笔误已同步修正为 `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes`。 |

#### 2. 生产治本修复与 15 项原例（14 项 + 106）逐项独审

- **生产代码修复（原例 36）**：[HKBattleFlowCardIO.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L83-L97) 共享写点 `RecycleSettlementCardsForEvent` 在 `StillOwned.Num() == 0` 且 `PublishedFacts` 存在对应 `M18(ToZone==Settlement, EventId==OwnerEventId)` 时以 `AddUnique` 写入 `SettlementSkipDiscard:Event=<id>:底牌已离结算区，跳过默认弃置` — **通过**。既补齐了 `21ded6f` 原例 36 的跳过默认弃置记录契约，又避免零底牌虚化产生噪声，且通过全量 503/503 零回归。
- **15 项原例逐项判定（对照 `21ded6f` 与 [M6_R5_FOLLOWUP.md](M6_R5_FOLLOWUP.md#第三批--牌表与实体去向14-项)）**：
  - **36**（[S14 L69](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L69)）：**等价**。覆盖顺牵/过拆单次 `M09`/`M08`、杀与锦囊 `H09` 取走结算底牌，以及新增的抵消前直移底牌对照局，均核 `M18` 归属、`SettlementSkipDiscard` 日志、无底牌 `SettlementFinish` 与守恒。
  - **66、67、68**（[S19BDisp L58/L208/L300](../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L58)）：**全部等价**。66 核齐演示十牌合法/非法入口、无中底牌入弃堆、盲选遮蔽与越界/冲突拒、攻马 `-1`/武器射程 2、无懈抵消不摸牌与基础局守恒；67 核齐仅改定义 `Damage=1/2`、`DrawCount=2/3`、`AttackRange=1/2` 与 `Heal=2`；68 核齐主动闪（`TryBeginStrike`/`TrySetStrikeIntent` 双拒）、禁用/缺失定义、`Heal=0` 保号零损、`Heal=2`/`1→5` 封顶 3、`Count=2` 拒零变、盲选错席/装备离区/暗牌 4 离区旧令牌失效均保号零移牌零输入增量零抽样，提交 `Hidden[1]` 弃实体 6 结清守恒。
  - **97～102、104～107**（[S22 L267～L588](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L267)，含 `106` 随组复验）：**全部等价**。共用 `VerifyDemoCard` 逐牌核非法入口全状态/三流/预算/栈零变与合法实体去向，补齐暗手牌盲选令牌遮蔽与 `M08`/`M09` 区分（`98/106`）、行动席拒闪全状态守恒（`99`）、进攻马卸装恢复超距（`101`）、武器 `Equip:1` 有效来源注册（`102`，与 `103` 互证替换注销）、待闪期杀驻结算区与出杀计次 `1`（`107`）。
  - **110**（[S22 L832](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L832)）：**等价**。核齐真实 `HERO_DEMO_VANGUARD` 自带 2 技能、黑牌/禁用化杀拒期全状态零变、红牌化杀放弃闪先问暴击确认再扣血、强制成败阈值 `3500` 及单列隔离（`bForced && !bNatural`、`SkillDrawsAfter==SkillDrawsBefore`、`FormatNaturalRate=="无有效判定"`）、底牌弃置清栈守恒，以及新增真实暴击 `SKILL_DEMO_PROB_EXTRA_DMG` 禁用不询问仅扣 1 血→恢复重开确认并放弃零记录守恒。

#### 3. 非阻塞提醒（不阻断第 3 批，供后续批次留意）

1. **特殊交互 `M18` 事件号备注**：`HKBattleFlowCardIO.cpp:91` 依赖 `F.EventId == OwnerEventId` 匹配入结算 `M18`，已覆盖出杀、锦囊、桃、判定摸牌、无懈、雷击与判定 7 类写点；[HKSpecialInteractionFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L283) 拼点/攻心移入结算区时 `MoveIn.EventId` 取 `NextEventId`（而 `ToLocation` 用 `FrameEventId`）。当前 M6 无取走拼点/攻心结算牌玩法，不阻断；Step 32 如引入此类正式技能再同步对齐。
2. **测试文件余量预警**：[HeroKillS22CoverageTest.cpp](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp) 已达 **990 行**（距 1000 行预警仅余 10 行），后续如需再改该文件须先拆分；第 4 批动笔前同样先核 `S24/S25/S26/S27` 各测试文件与 `Kernel/` 文件余量。

- **累计核销进展**：第 1 批（13 项）+ 第 2 批（16 项）+ 第 3 批（14 项，另 `106` 随组复验闭环）= **43/76 项**已通过独立 L2 阶段复核（剩余 33 项原例：第 4 批 14 项 + 第 5 批 18 项 + 第 6 批原例 `69`）。
- **下一步**：用户可批准执行者启动 **第 4 批（14 项：`115, 116, 118, 119, 120, 121, 122, 123, 124, 128, 129, 130, 131, 142`，含已批准 `7A` 124 后段演示同名辅印 `Merge 7500 / Independent 5500`）**，完成后停下交独立 L2 阶段复核。

---

### 第 2 批阶段复核结论（2026-12-29 · 含用户批准全选 A：1A～6A 兼容实现）

独立复核第 6 轮**第 2 批交付**（18 份 Kernel 源码、9 份测试源码及交接台账，分支 `codex/architecture-eval`，基线 `21ded6f`）。按 [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)、[010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[规则第九条](../.claude/Rules.md#L68)与用户全选 A（`1A～7A`）裁决逐项审查源码 diff、测试断言、隔离边界及工程门禁。**未发现正式玩家或 AI 路径 P0/P1，无阻断缺陷；第 2 批（含 `1A～6A` 兼容实现、16 项本批原例与 `56/59` 补齐）阶段门禁全部闭合，准予进入第 3 批。整体 Step M6 仍未闭环，维持 `REJECTED`（`M6-R1-01/02/03/04/06` 仍 `OPEN`，`05` 与 `M2-D04` 维持 `RESOLVED`），暂不提交 Git、不进入 `29A`。** 活动区保留第 4～6 轮，无需新增归档。

#### 1. 独立工程复跑与范围边界核查

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立编译与静态 | `BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，Target is up to date）；`StaticGuard.bat` 退出码 `0`（282 文件，最长 947 行，`ERROR 0 / WARN 0 / INFO 14`）；`Kernel/` 全部 76 文件严格 `< 800` 行（最长 `HKStrikeResolve.cpp` 790、`HKBattleFlowKernel.h` 789、`HKKernelWritePoints.cpp` 780、`HKDelayedFlow.cpp` 779、`HKBattleFlowKernel.cpp` 776）。 |
| 独立全量无头回归 | 独立执行 `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出码 `0`，**[主树全量 503/503 全绿](../AutomationReports/Run_20261229_114135_0f0cbc/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`、`HK008`、`S28C10` 及第 2 批全部 18 项原例，确认 1A～6A 对全工程零回归）。同步核验执行者定向报告 [Run_20261229_111308_7157f4](../AutomationReports/Run_20261229_111308_7157f4/index.json) 确为 155/155 零失败。 |
| Diff 与越界检查 | `git diff --check` 与 `git diff --cached --check` 均退出码 `0`，无 `Binaries/`/`Intermediate/`/`DerivedDataCache/`/`Saved/` 构建脏产物混入；按修改时间戳核验 `PlanDocs/`、`Content/`、`Config/`、`Tools/`、`.claude/` 及第 3～8 批测试（含 `HeroKillS19BFuzzTest.cpp`）零改动，`7A`（`124` 后段）合规留待第 4 批。 |
| 行号脚本核验 | 脚本用精确编辑器行号（`ReadAllLines`）逐项核验 [IMPLEMENTATION.md](IMPLEMENTATION.md#L53-L129) 第 1 批 + 第 2 批全部 **29/29** 个 `RunTest` 行号，100% 精确匹配。 |

#### 2. 获批 A 方案（1A～6A）内核源码独立审查

| 方案 | 独立审查结果与边界确认 |
| --- | --- |
| **1A / 2A / 5A**（`56/59/149`） | **通过。** [HKBattleFlowTypes.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h#L596)、[HKCardMoveWritePoint.h](../Source/HeroKillCore/Public/Kernel/HKCardMoveWritePoint.h#L66)、[HKDelayedFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L8) 全部受限类型与 `TestOnly_ValidateAndPlaceCustomDelayed` / `TestOnly_SetFailBeforeDelayedDraw` 严格包裹于 `#if WITH_DEV_AUTOMATION_TESTS`；写前拦截全部 5 类非法参数（空谓词/`Suit=None`/`Color=None`/`MinRank>MaxRank`/`DrawOnSuccess<0`）且零副作用；`StepDelayedSettleFrame` 在延时牌真实 `CommitCardMove` 弃置后执行故障 `SealFault` 或真实 `CommitDrawCards` 补摸；正式 `TryPlaceDelayedTrick` 零放宽。 |
| **3A**（`72/86`） | **通过。** [HKActiveSkillFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L8-L239) 实现 `PreviewActiveSkillEligibility` / `TrySetActiveSkillIntent` / `TryCancelActiveSkillIntent` / `TryCommitActiveSkillIntent`，与 `StrikeIntent` 对称并在全部三处清理点（`HKBattleFlowStartup.cpp:347`、`HKBattleFlowTurns.cpp:12`、`HKBattleFlowDiagnostics.cpp:66`）同步重置；取消零移牌零计次零抽样，提交立即清空防重放。 |
| **4A**（`93`） | **通过。** [HKLoadoutAssembly.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L401-L575)、[HKLoadoutEvaluation.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutEvaluation.cpp#L385-L398) 与 [HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp#L80-L137) 严格包裹 `#if WITH_DEV_AUTOMATION_TESTS`，显式拒绝 `EHeroKillLoadoutMode::Official`（严守 `B37～40`），采用影子副本原子提交/回滚，复用 `FHKSourceRegistry` 同名策略（`Reject`/`Merge`/`Independent`/跨策略冲突）与既有 `int64` 万分比管线（`EOp::AddBp`）。 |
| **6A**（`152`） | **通过。** [HKSourceRegistry.h](../Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h#L73)、[HKJudgmentFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L512-L587)、[HKJudgmentDecision.cpp](../Source/HeroKillCore/Private/Kernel/HKJudgmentDecision.cpp#L66-L182) 与 [HKDecisionPolicy.cpp](../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp#L164) 按逆时针逐席收集活跃 `JudgeModify` 来源并按 `(Priority 降序, SourceInstanceId 升序)` 稳定排序，无显式来源时回退 `bHasJudgeModify`；询问与提交双重重验存活/在位/封锁/世代/额度/未用；策略门禁仅对开放的多来源 `JudgeModifyCard` 放行显式来源字段（`!Sub.bAccept` 放弃分支、旧单来源改判与其余 22 类请求均保持零放宽），旧牌立弃先结清 `M02` 弃牌子树再问下一来源。 |

#### 3. 本批 18 项原例（56/59 补齐 + 第 2 批 16 项）逐项独审判定

对照 `git show 21ded6f:Source/HeroKillTests/Private/*` 与 [M6_R5_FOLLOWUP.md](M6_R5_FOLLOWUP.md) 逐项核实全部断言与正反例，**18/18 全部闭合为“等价”**：

| 原例 | 实核入口 | 独审判定 | 独立反查要点 |
| ---: | --- | --- | --- |
| 56 | [S19A L123](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L123) | **等价（1A 闭合）** | 延续第 1 批三段封口并补齐第 4 段（L313～361）：受限延时 `DrawOnSuccess=1` 弃延时牌后补摸前注入 `InternalWriteFailure`，核弃牌留弃堆、离判定区、未补摸、禁推进与正例补摸 +1 对照。 |
| 59 | [S19A L46](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L46) | **等价（2A 闭合）** | 延续第 1 批部分提交封口并补齐第 3 段（L115～174）：逐项拒空谓词、`Suit=None`、`Color=None`、`RankMin>RankMax`、`DrawOnSuccess=-1`，均核非空错误与手牌/判定/弃堆/移牌号/编号/预算/三流全零变及续推至席 1 出牌。 |
| 70 | [S19B L27](../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp#L27) | **等价** | 核齐演武化杀红费门槛与 5 类非法 JSON 拒载诊断及旧快照保持；双点重验覆盖禁用、阵亡、缺费、限次、费用溢出（`MAX_int32+1`）、未绑定自带、颜色不足保号重试、装备离区真实注销、整局限次与零值不限，尾项均继续。 |
| 72 | [S20 L40](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L40) | **等价（3A 闭合）** | 核齐阶段外与缺费意图/直发双拒、设意图零移牌零计次、跨席取消拒、本席取消全状态零损与重取消拒、重设提交立清意图、`D05` 探针实证“先计次（1/1）后效果”、付 1 摸 2、重放提交拒与超限双拒。 |
| 75 | [S20R2 L80](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L80) | **等价** | 撤掉直击捷径，走真实出杀意图→提交→放弃防御，核 `H08==1`、扣至 3 血、强制 `SK_M` 先摸 1 再问 `SK_O`、`SK_U` 零次、确认再摸 1、`H09==1`、清栈、杀入弃堆与 `TryEndPlay`。 |
| 77 | [S20R2 L122](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L122) | **等价** | 监听层、主动层与配装层（前序 `EFF_MODIFY_DAMAGE@AfterDealDamage` + 后序带费强制）三路均零计次/零费/零漏斗/无残栈无故障隔离且顶层可续。 |
| 78 | [S20 L285](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L285) | **等价** | 配装强类型锁定技先经无关时点核零弹窗/零记录/零日志/零计次/无误摸，再触 `AfterDealDamage` 核不弹窗自动摸 1、10000 阈值零随机流、`D05` +1、回合计次 1 与执行记录生效。 |
| 79 | [S20 L332](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L332) | **等价** | 核齐问前零抽样、放弃手牌不变与“无有效判定”、缺费保号重试、5000bp 自然推流与计次 1、延迟选目标前计次已落账（1/1）、部分失效保号与全部失效 `NaturalSuccessTargetLost` 不退不重扣。 |
| 85 | [S20R2 L200](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L200) | **等价** | 核齐放弃夹带拒、仅选目标窗（仅 `Seat:` 项）夹带分支键保号拒与重提摸 1、仅选分支窗（`StrikeAfterDodgeChoice`）夹带目标席保号拒与重提扣 1 血。 |
| 86 | [S20R2 L276](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L276) | **等价（3A 联动）** | 持红牌不可执行主动技（`EFF_FOLLOWUP_STRIKE`）的 `TrySetActiveSkillIntent` 与 `TryActivateActiveSkill` 双拒且不残留、手牌/弃堆/移牌/计次/自然记录/三流/日志全零；另含未授权转化拒与合法红牌转化正例。 |
| 91 | [S21R L115](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L115) | **等价** | 保留确认与放弃两局，并补同根 4 伤致濒死→第 5 张实体药自救→恢复同根（`ActiveRootEventId==HitEv`）→非法嵌套转化跳过（日志含 `EFF_VIRTUAL_CARD_CONVERT`、零次零流）→合法子技放弃收尾释预算。 |
| 93 | [S21A L304](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L304) | **等价（4A 闭合）** | 核齐 Reject、Merge 注册表撤一保留、演示双主印等级覆盖（`5000→3000`）与 `Independent` 双触发；新增 4A 临时状态 `+2000bp` 合并单判 `5000bp` 计次 1 → 撤除回落 `3000bp` 计次 `1→2`，同步验 `Reject`/跨策略冲突/`Independent` 及正式模式 `Official` 拒载。 |
| 94 | [S21R L245](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L245) | **等价** | 核齐单底牌放行、双底牌转化无懈前未摸/错牌保号重试/无懈抵消不摸且双底牌与无懈全入弃堆清栈、零底牌转化无懈前未摸/放行摸 2 无误弃清栈释预算。 |
| 95 | [S21R L342](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L342) | **等价** | 核齐主动混带伴生效果装配期写前拒载、强制与可选两条触发式转化同局均零损隔离（零请求/零费/零流/零次/零记录、日志均含 `EFF_VIRTUAL_CARD_CONVERT`）且合法后项摸 1 计次 1。 |
| 146 | [S28A L77](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L77) | **等价** | 核齐群攻、沉鱼付牌转移重算豹头与防具及旧号/回传拒、整笔转伤保原源、双层无懈、借刀双支保武器、五谷剩牌弃置、嵌套攻击压栈恢复外层重签更大 `RequestSeq` 与决斗轮询交替出杀。 |
| 147 | [S28A L377](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L377) | **等价** | 核齐防具单次禁重判与下机会恢复、技能 B191 翻前取消回合封锁与下回合解封重开、取消 `J07==0`、逐人改判旧牌立弃与有效花色覆盖、取牌不误弃、无牌 B112 不计 `Unmatched`、雷伤救回取牌与传递/留原席。 |
| 149 | [S28A L254](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L254) | **等价（5A 闭合）** | 核齐三席双层反无懈重开与错牌保号、技能翻前取消锁、内外嵌套改判分席恢复、雷留席 1 接画地跳出牌；新增 5A `OTHER`（黑桃命中摸 1）挂于雷后，核雷 `L1` 留当前持有席 1、`OTHER` 离区入弃堆、席 1 手牌 +1 与守恒。 |
| 152 | [S28A L640](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L640) | **等价（6A 闭合）** | 核齐技能取消跨回合解封、异席逐人改判、双延时 `[A, B]` 跨轮保序、雷击 B132/B83；新增 6A `{1,SRC_A}/{1,SRC_B}+{2,SRC_A}` + `M02` 弃牌子树探针，实证旧牌立弃先结清弃牌子树再问 `SRC_B`、重用 `SRC_A` 拒保号保牌、`SRC_B` 与跨席同名 `SRC_A` 均成功、`J06==3`/`J04==1`、栈空守恒。 |

#### 4. 非阻塞提醒（不阻断第 2 批，供第 3～7 批提前防范）

1. **行数余量预警**：[HeroKillS28ARegressionFixesTest.cpp](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp) 已达 **947 行**（距 1000 行预警仅余 53 行），第 5 批改动原例 `150/151` 前建议先评估拆分测试文件；`HKBattleFlowKernel.h` 已达 **789 行**（距 `< 800` 红线仅余 11 行）、`HKStrikeResolve.cpp` 790 行，第 6/7 批新增只读接口或写点前须先核余量或落入独立单元。
2. **公用预检防漂移建议**：[HKActiveSkillFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp) 中 `PreviewActiveSkillEligibility` 与 `TryActivateActiveSkill` / `TryActivateLoadoutSkill` 存在重复预检段（当前一致），后续第 4/5 批若触及主动技预检变更，建议收口为单一私有预检辅助函数防漂移。
3. **交接台账笔误顺手修正**：[IMPLEMENTATION.md](IMPLEMENTATION.md#L60) 原例 `58` 的注册名误写为 `HeroKill.S19A.Recycle.OrderIsolationAndNoDoubleShuffle`（真实注册名为 `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes`，行号 `L702` 准确），下批更新文档时顺手修正即可。

- **累计核销进展**：第 1 批（13 项，含 56/59 补齐）+ 第 2 批（16 项）共 **29/76 项**已通过独立 L2 阶段复核（剩余 47 项原例分布于第 3～6 批）。
- **下一步**：用户可批准执行者启动 **第 3 批（14 项：`36, 66, 67, 68, 97, 98, 99, 100, 101, 102, 104, 105, 107, 110`；`106` 随组复验）**，完成后停下送独立 L2 复核。

---

### 第 1 批短补漏复核结论（2026-12-29）

独立复核第 1 批短补漏（2 份 Kernel、3 份测试及交接文档，分支 `codex/architecture-eval`，基线 `21ded6f`）。**第 1 批（步骤 0 + 1A/1B/1C/1D）阶段门禁全部闭合，准予进入第 2 批；整体 Step M6 仍处于进行中（最近全量独审维持 `REJECTED`，`M6-R1-01/02/03/04/06` 仍 `OPEN`，`05` 与 `M2-D04` 维持 `RESOLVED`），暂不提交、不进入 `29A`。**

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立工程复跑 | `BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development）；`StaticGuard.bat` 退出码 `0`（282 文件，最长 944 行，`ERROR 0 / WARN 0 / INFO 13`）；`Kernel/` 全部 76 文件 `< 800` 行（最长 `HKStrikeResolve.cpp` 790 行、`HKBattleFlowKernel.h` 777 行、`HKBattleFlowKernel.cpp` 771 行）；两类 `git diff --check` 退出码 `0`，无构建脏产物；独立全量回归 **[Run_20261229_102625_4448de](../AutomationReports/Run_20261229_102625_4448de/index.json) 503/503 全绿**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中）。 |
| 生产代码补强 | [HKBattleFlowCardIO.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L150-L154) `CommitCardMove` 已补齐与 `CommitDrawCards` 对称的 `OutResult.bStateMutated` 故障封口；[HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L179-L183) `TryStart` 已补齐 `bIsHuman && Faction != Ally` 写前拒绝守卫，且全量 503/503 零回归。 |
| 原例 `58`（阻断项） | **等价（已闭合）**。[S19A L792～822](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L792-L822) 补齐 `bShuffle=false`（洗牌流 0、席 0 首牌 1）vs `bShuffle=true`（同种子双开洗牌流、双手牌、余牌堆完全一致且异于未洗牌）双对照，以及死人调用 `TryRecoverHp` 拒绝（`ActualRec==0`、`bAlive==false`、`CurrentHp==0`）。 |
| 原例 `62`（阻断项） | **等价（已闭合）**。[S19A L455～485](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L455-L485) 补齐跨两轮同席同参数 `AdvancePhase(Seat=0,Phase=1)` 各自生成独立根号并独立记录 `RootCommand` 与 `InputSequence[0]`、不误去重，同时明确统一内核单根 `InputSequence` 与旧全局 `InputHistory` 口径差异。 |
| 原例 `145`（阻断项） | **等价（已闭合）**。[S28 L68～85](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L68-L85) 补齐真人配敌方拒绝与纯 AI 双阵营开局；[L229～289](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L229-L289) 补齐七席武器 3 / -1 马 / +1 马叠加真实被动光环（`EFF_AURA_ATTACK_RANGE +2`、`EFF_AURA_DISTANCE_OFFSET -5`、禁用归零、启用恢复）实时距离校验；[L125～134](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L125-L134) 补齐空目标锦囊写前拒绝（零移牌/零扣牌）并明确显式目标口径。 |
| 行号与顺手项 | 脚本逐项核验 [IMPLEMENTATION.md](IMPLEMENTATION.md#L53-L67) 全部 **13/13** `RunTest` 行号精确匹配；顺手项 `56`（L178 原因非空、L216～252 洗牌流不重洗与 `D07` 监听 `ReservedCount==0`）、`61`（L299 挂起原因）、`63`（L503～549 全部拒用段席 1 体力/弃堆/栈/预算/三流零变）与 `144`（L423～429 `G08` 载荷及判定区延时实体保留）均已到位。 |

- **第 1 批 13 项最终核销汇总**：`30`、`40`、`53`、`58`、`61`、`62`、`63`、`144`、`145`、`148` 共 10 项**等价闭合**；`54` **已批准变化闭合**；`56`、`59` **本批范围闭合**（`56 延时补摸` 与 `59 五参数` 旧夹具差异留待第 2 批硬停点交用户裁决）；1D 原例 `69` 锁定设计通过。
- **下一步**：用户可批准执行者启动 **第 2 批（16 项：`70, 72, 75, 77, 78, 79, 85, 86, 91, 93, 94, 95, 146, 147, 149, 152`）**；第 2 批严禁擅改未批规则，先完成可先验部分与同批独立项，收口时须在硬停点向用户提交**七项兼容边界裁决表**与**分项工时重估**。

---

### 第 1 批初审记录（2026-12-29 · REJECTED，历史原件保留）

独立审核第 6 轮**步骤 0 + 第 1 批（1A/1B/1C/1D）**阶段交付，分支 `codex/architecture-eval`，基线 `21ded6f`。按 [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)、[010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)与[规则第九条](../.claude/Rules.md#L68)复核。**未复现正式玩家或 AI 路径 P0/P1；整体 `M6-R1-01/02/03/04/06` 仍 `OPEN`（`05` 与 `M2-D04` 维持 `RESOLVED`）。** 本批步骤 0、1A 前置拆分、1B 内核治本修复、1D 设计锁定与五项工程门禁均通过，但 **1C 逐断言核查发现 `58`、`62`、`145` 漏检原例有效断言，且交接台账存在 6 处过期偏移行号**，暂不放行进入第 2 批，须完成一次轻量补漏后再推进。活动区当前保留第 4～6 轮，第 3 轮已完整[归档](archive/2026-12-26_StepM6_第3轮整改与独立复审/INDEX.md)。

### 独立复跑与工程门禁

| 检查项 | 独立复核结果 |
| --- | --- |
| 步骤 0 与边界 | 第 3 轮 `REVIEW.md`（13,848 B）与 `IMPLEMENTATION.md`（10,125 B）已完整归档并更新目录与根[索引](archive/INDEX.md)。按修改时间与隔离树 diff 核对本批共改 10 份 Kernel、4 份测试、2 份活动 CRDocs 与归档，未回滚主树、未触碰 `HeroKillS19BFuzzTest.cpp`（69）、未越界触碰第 2～8 批、`29A` 或 `PlanDocs/DECISIONS.md`。 |
| 1A 拆分与行数 | `HKBattleFlowKernel.h` 迁出 5 个 `#if WITH_DEV_AUTOMATION_TESTS` 内联辅助体至 [HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp)（降至 **777 行**）；`HKBattleFlowKernel.cpp` 迁出 4 个诊断/只读查询函数至 [HKBattleFlowDiagnostics.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp)（降至 **771 行**）。全部 76 份 `Kernel/` 文件严格 `< 800` 行，最长 `HKStrikeResolve.cpp` **790 行**。 |
| 编译与静态 | `BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，Target is up to date）；`StaticGuard.bat` 退出码 `0`（282 文件，最长 944 行，`ERROR 0 / WARN 0 / INFO 13`）。 |
| 独立全量无头 | 执行 `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出码 `0`，**[主树全量 503/503](../AutomationReports/Run_20261229_100741_75e9af/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中），确认 1A/1B 零回归。 |
| Diff 与洁净 | `git diff --check` 与 `git diff --cached --check` 均退出码 `0`；工作树共 208 项，无 `Binaries/`、`Intermediate/`、`DerivedDataCache/`、`Saved/` 构建脏产物混入。 |

### 1B 内核治本修复与 10 处调用方独立核查

- **三层重洗补摸断链与应答续体故障**：
  1. [PreviewDrawNeedsWindow](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L314) 在 `#if WITH_DEV_AUTOMATION_TESTS` 下对 `PreviewZones` 副本屏蔽 `TestOnly_SetFailAfterRecycle(false)`，避免预览提前吞掉一次性注入标志 — **通过**。
  2. [CommitDraw](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L569) 在 `!RawDraw.bSuccess`（L572）与 `bFactBuildFailed`（L706）均透传 `Res.bStateMutated = RawDraw.bStateMutated`；[CommitDrawCards](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L196) 失败先释放已预留预算槽，遇 `OutResult.bStateMutated && Outcome != EHKBattleOutcome::Faulted` 统一调用 `SealFault(InternalWriteFailure, TEXT("CommitDrawCards"), OutError)` — **通过**。
  3. 独立核查全部 10 处 `CommitDrawCards` 调用方及上游传播链：`HKBattleFlowCombatProb.cpp:301`（经 `HasPushedChildAbove` 后 L303 判 `Faulted` 返回 `false` → `HKDamageResolve.cpp:328` 返 `Faulted`）、`HKBattleFlowCombatProb.cpp:502`（已修吞错，且三处调用方 `HKBattleFlowKernel.cpp:560` 与 `HKStrikeResolve.cpp:83/104` 均即时判 `Faulted` 退出）、`HKBattleFlowTurns.cpp:270`（已修吞错，故障立刻返回 → `HKBattleFlowKernel.cpp:650` 判 `Faulted` 退出）、`HKBattleFlowKernel.cpp:546`、`HKJudgmentFlow.cpp:654`、`HKTrickResolve.cpp:305`、`HKSpecialInteractionFlow.cpp:603`、`HKTrickFlow.cpp:662`、`HKLoadoutFlow.cpp:686`（无中间读写直达 L719 判 `Faulted`）与 `HKWindowListenerExecution.cpp:110`（无中间读写直达 L365 判 `Faulted`）— **全部通过**。
  4. [SubmitDecision](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L755) 在受理、追加诊断输入并发布 `C14` 后、`Advance()` 前以 `#if WITH_DEV_AUTOMATION_TESTS` 注入 `bTestFailAfterDecisionCommit` 并 `SealFault` 返回 `false` — **通过**。
- **同类写点一致性发现（非阻断 P2 / 建议同步补齐）**：执行者在 [CommitMoveBatch](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L522) 的 `bFactBuildFailed` 分支置了 `Res.bStateMutated = true`，但对应上层写点 [CommitCardMove](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L143) 失败返回前**未检查 `OutResult.bStateMutated` 并调用 `SealFault`**。虽正常玩法路径 `bFactBuildFailed` 不会触发，但既然已打通标志就应补齐 4 行对称封口，避免半套防御逻辑。

### 1B / 1C 共 13 项原例逐断言反查（对照 `21ded6f` 与 `HK-CORE-011`）

| 原例 | 真实当前入口 | 独审判定 | 独立反查依据与缺口 |
| ---: | --- | --- | --- |
| 30 | [S11 L164](../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L164) | **等价** | 核齐双空优先满轮、有进展满轮、双空同死 `TieDeath`、空堆/循环超预算 `Faulted(BudgetExceeded)`、真人死亡+双空 `EnemyWin`、`G07==1` 及终局拒推进。 |
| 40 | [S15 L165](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L165) | **等价** | 黑桃 2 未命中弃延时、同阶段重调不翻牌不重弃、`J04/J10/T07` 各 1、正常摸牌后跳出牌直达弃牌与守恒。 |
| 53 | [S19A L288](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L288) | **等价**（交接表误标 L162） | 紧预算 1/2 跨挂起及扣血前拦截、新根重置、浅循环超限、浅栈多目标（`Limit=3` 栈深恒 1，第 4 格写前拒且前两伤保留/第三席无伤）、正常满轮。 |
| 54 | [S19A L391](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L391) | **已批准变化**（交接表误标 L265） | 双目标锦囊禁用药原号拒、救回与死亡恢复次项无懈与原根、混合锦囊缺次项写前拒、救回自摸 1 张与死亡中断；按 B2/B83 口径对齐。 |
| 56 | [S19A L123](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L123) | **本批主体到位（2 处细节建议补；延时补摸待第 2 批裁决）** | 应答错牌保号→原号放弃+`C14==1`+输入恰 1 次后续体故障封口、正常摸牌与 `StrikeGreed` 重洗补摸故障封口及正常回收/双空对照均通过。**细节补强**：`2a` 补洗牌流推进且封口后再推不重洗，并挂 `D07`/`D05` 监听实测 `bNeedReserve==true` 失败释放预留（`ReservedCount==0`）；`C` 段补 `!Diagnostic.Reason.IsEmpty()`。 |
| 58 | [S19A L624](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L624) | **未完成（阻断本批）**（交接表误标 L498） | 原例第 1 段（原牌顶、四区哨兵隔离、同种子重洗序、恢复不重洗、双空/禁回收、重洗后补摸预算）已覆；**但对照 `21ded6f` L769～860 及 [复盘表](M6_R5_FOLLOWUP.md#L80) 漏掉两项原断言**：① 开局 `bShuffle=false`（零洗牌流、原序）与 `bShuffle=true`（同种子双开手牌/余堆/洗牌流一致且异于未洗牌）；② 死人回复体力拒绝（`bAlive=false`、`CurrentHp=0`）。 |
| 59 | [S19A L46](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L46) | **本批范围已闭合（五参数待第 2 批裁决）** | 已将原 `L2.Partial` 部分提交封口纳入原名，实录 `实际牌顶=3`，1 与牌顶已弃、2 原位保留、`InvalidFrameState` 封口、禁推进与守恒。 |
| 61 | [S19A L259](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L259) | **等价**（交接表误标 L228） | 新增合法延时实体 7（`CARD_DEMO_DELAY_SKIP`），防御挂起拒放且全状态/序号/预算/三流零变，原号交闪解除后同牌同目标放置成功入席 1 判定区，保留原用药与进攻马正反例。（建议顺手核挂起拒放时 `Error` 非空/含挂起守卫原因。） |
| 62 | [S19A L361](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L361) | **未完成（阻断本批）**（交接表误标 L325） | 3/4 伤害区分、过期不入账、扣血前拦截、多目标锦囊与弃牌实体序已覆；**但对照 `21ded6f` L857～870 及 [复盘表](M6_R5_FOLLOWUP.md#L81) 漏掉“同席跨两轮同参数阶段推进各留一条（不误去重）”断言**（现 L452 仅断言切到席 1 与守恒，未核输入历史/记录计数，也未说明 `InputHistory` 与单根 `InputSequence` 差异）。 |
| 63 | [S19A L458](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L458) | **未完成（轻量缺口，建议随本批补齐）**（交接表误标 L422） | 空定义表/`Heal<=0`/杀当药/禁用药拒用与有效药回血已覆；对照 `21ded6f` L577～602 及 [复盘表](M6_R5_FOLLOWUP.md#L82)，拒用后漏核席 1 体力、弃堆、栈/预算及三随机流零变（禁用药段亦缺输入序列与三流断言）。 |
| 144 | [S28 L205](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L205) | **等价** | 三席末敌合法装武器、席 0 合法放画地、挂专属转移 `2→1`，友席 1 致死弃救后判 `AllyWin`、三区原位冻结、专属转移中止、`G07/G08/L09` 各 1、`L10/L11/H08` 为 0、禁推进、守恒；另局非终局对照专属先行与 `L11==1`；保留 B132/B81/B76/真人死亡优先。（建议顺手补断言 `G08` 中断原因或延时绑定原位保留。） |
| 145 | [S28 L43](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L43) | **未完成（阻断本批）** | 越界席数/先手/单阵营、正式/演示重复英雄、注册越界、席 6 出锦囊席 2 无懈、越界伤源与无源伤害、自席 6 起算求药 `{0,1,2,3}`、七席环距与死后缩距、单将预览与越界转化拒绝已覆；**但对照 `21ded6f` L195～212、L312～348、L404～450 及 [复盘表](M6_R5_FOLLOWUP.md#L83) 漏掉 3 项原断言**：① 真人配敌方阵营拒绝 + 纯 AI 双阵营模拟允许开局；② 七席装备（武器 3 / -1 马 / +1 马）叠加被动光环（射程 +2、减距 -5 保底 1、禁用恢复）实时距离校验；③ 席 6 无显式目标实体锦囊与主动转化技的默认敌对席 0 响应对照（或注明统一内核显式目标口径差异）。 |
| 148 | [S28A L554](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L554) | **等价** | 开始挂起恢复、`D01` 替摸无 `D05`、`T06` 弃后换牌与旧号拒绝、`T08` 选席跳过席 1 清到期且 `T10==1`、新增席 0 放画地给被跳席 1 原位顺延且 `J04==0`。（延局至下轮席 1 实际判定按 `HK-CORE-011` 归第 7 批 `07.10`。） |

### 1D 设计锁定与交接准确度

- **1D 通过**：原例 69 驱动种子、流号 199、30%/75% 策略、12/200 轮上限、500 步封顶与观察量字段设计核对 `21ded6f` L110～166、L825～870 无误；`56 延时补摸` 与 `59 五参数` 差异登记准确且未擅改未批规则。
- **交接表行号偏移（阻断本批）**：[IMPLEMENTATION.md](IMPLEMENTATION.md#L50) 第 1 批台账中 `53/54/58/61/62/63` 共 6 处现行号链接未随 56、59 新增代码同步刷新，复发第 5 轮行号偏移问题，须修正。

### 下一步交接（第 1 批短补漏，收口后进第 2 批）

1. **必须补齐（第 1 批闭环门禁）**：补齐原例 `58`（开局 `bShuffle` 双对照 + 死人回复拒绝）、`62`（跨两轮同参数独立操作不误去重，或核实输入记录口径）、`145`（真人阵营拒配敌方与纯 AI 开局 + 七席装备与光环叠加距离 + 席 6 无目标锦囊/转化默认响应对照），并修正 `IMPLEMENTATION.md` 第 1 批台账全部 6 处偏移行号。
2. **建议顺手收口**：在 `HKBattleFlowCardIO.cpp:143` `CommitCardMove` 补齐 `OutResult.bStateMutated` 对称 `SealFault`；补全 `56`（洗牌流不重洗、`bNeedReserve==true` 预留归零与诊断原因非空）、`63`（拒用后三流/预算/弃堆/席 1 体力）、`61`（拒放原因）与 `144`（`G08` 原因/绑定保留）细节断言。
3. 补漏后复跑编译、定向回归、`StaticGuard`、`Kernel < 800` 行与 `git diff --check`，回写 `IMPLEMENTATION.md` 后交独立 L2 快速复核通过即可正式进入第 2 批。暂不提交、不进入 `29A`。

---

## Step M6 第 5 轮 · 2026-12-29 · L2 · REJECTED

独立审核三批整改后的完整候选，分支 `codex/architecture-eval`，基线 `21ded6f`，含未跟踪源码。**M6-R1-01、02、03、04、06 仍 OPEN。05 与 M2-D04 维持 RESOLVED。** 按 [010](../PlanDocs/HK-CORE-010/PROPOSAL.md)审核 Windows 离线一名玩家与 1～6 名 AI 共用内核。未复现正式路径 P0/P1。打回依据是 [007](../PlanDocs/HK-CORE-007/VALIDATION.md#L90)、[008](../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)、[009](../PlanDocs/HK-CORE-009/PROPOSAL.md#L114)及[规则第九条](../.claude/Rules.md#L72)的有效断言、阶段交付及切流顺序。第 2 轮已有[归档](archive/2026-12-27_StepM6_第2轮独立复审/INDEX.md)，活动区保留第 3～5 轮。

### 独立复跑与范围

| 检查 | 独立结果 |
| --- | --- |
| 源码 | 主树 274 份 Source 文件，隔离树 339 份。273 份共用文件 SHA-256 一致，另有测试模块构建配置差异、双核探针及 64 个旧文件。旧文件统一换行后逐份吻合 Git 基线。主树已删除这 64 个文件。复跑前主树 64 删除、102 修改、22 未跟踪，无构建产物混入。 |
| 编译及静态 | 两树 `BuildEditor.bat` 均退出 0，UE 5.4.3 Win64 Development，目标已是最新。主树 `StaticGuard.bat` 282 文件、最长 944 行，ERROR 0、WARN 0、INFO 13。隔离副本缺 Git 元数据，直接运行时 git ls-files 失败。用主树 Git 元数据、独立临时索引及隔离工作目录重跑，347 文件、最长 969 行，ERROR 0、WARN 0、INFO 39。Kernel 76 文件最长 797 行，均小于 800。两类 diff 检查通过。 |
| 全量 | 先跑[隔离 509/509](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_083120_5bfa53/index.json)，再跑[主树 503/503](../AutomationReports/Run_20261229_083313_30adfa/index.json)，均用 `RunHeadlessTests.bat`，退出 0，失败、警告、漏跑、进行中均为 0。主树含[旧核 483 项](../AutomationReports/Run_20261226_195516_155541/index.json)全部名称，隔离树只多六项 Pair。 |
| 额外核验 | 在独立副本仅增两个测试，重新编译后运行 `StartsWith:HeroKill.L2.`，[2/2 通过](../../HeroKill_L2_20261229_083300/AutomationReports/Run_20261229_083835_7a55a2/index.json)。此证据限探针，主树与送审隔离树均未改业务或测试。 |

### M6-R1-01 · OPEN · 原名及有效断言

按[迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)逐名查 Git 基线及当前注册类，见[独立定位表](M6_R5_L2.md)。174 名均在，47 个正文相同、117 个改写、10 个由 S22 动态子例拆出。交接表中 84 个当前 RunTest 行号已偏移，例如 71 指到技能测试、126 指到 127、152 指到决斗。已按名称重新定位。正文一致只说明该段未改，不能单凭两个报告的 Success 判断辅助路径等价。下表列出已核实的分支及仍缺的原断言。未完成逐断言核销的条目保留在定位表，区分已知漏项和待核证据。

| 原例 | 独审判定与依据 |
| --- | --- |
| 28、29 | **等价。** [S11](../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L57)核错局、序号、席位、原号续答及伤害父号、单次扣血、清栈。旧夹具手置游标 4→7→4 的单次恢复由[活父帧重复交付](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L247)和[真实父项进度](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L643)对照。29 载入 200 轮、256 预算，取消后零写并能重提，根号 2 来自开局先占 1，父号 0，底牌归根后入弃堆。 |
| 34、37 | **已批准变化。** [B2、B3](../PlanDocs/HK-CORE-008/PROPOSAL.md#L40)与 [B83](../.claude/contexts/requirements-2026-12-18.md#L75)支持敌方普通药拒绝及终局中断。双核原例两点伤，旧核敌方先救再自救至 1，候选仅自救一次至 0 后放弃。全放弃时旧核 0 血、弃堆 2，候选 -1 血、弃堆 0、结算区 1。保留血量显示差异。[34](../Source/HeroKillTests/Private/HeroKillS13VitalityDamageAndDyingTest.cpp#L105)另核非终局清区。[37](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L173)错牌无懈保号再提交，四席挂起夹具使后项失效，跳过该席后仍命中末席，终局冻结。 |
| 52、90 | **已批准变化与等价。** [B68](../PlanDocs/HK-CORE-006/Steps/28C-04.md#L29)五项正反入队均为 3:0、1:0、1:1、4:0、2:0。[S21](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L41)保留末项限制，非法序列零计次，合法父技先摸，子技挂起后各结清一次，旧号拒绝。 |
| 56 | **未完成。** 基线 S19AHardeningTest.cpp 第 424、460、499 行分别在应答续体、重洗后补摸及延时弃置后注入故障。[现例](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L123)先正常结清，再另开两局注入空等待或停滞。另有[重洗后预算](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L558)及[延时预算](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L87)对照。缺原请求已消费、续体失败后原号不可再用及相应已支付状态。旧延时自带摸牌若已失去入口，须说明对应规则及仍有效的部分提交断言。 |
| 59 | **未完成。** 基线 S19ARegressionTest.cpp 第 423～485 行的空谓词、非法花色颜色、倒置点数、负摸牌量属于旧夹具参数，现[放置入口](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L42)按牌名派生。空名、类型矛盾、禁重及错目标拒绝已验，旧参数差异单列。第 511～526 行另有完整故障子案，[现例](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L46)只验正常结束。独立探针先用受限直移把无绑定实体 2 放入判定区，再正式放画地 1。后放先判，1 与翻牌 3 已弃，2 原位，进入 InvalidFrameState，后续推进拒绝且守恒。[实际封口](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L579)可复验，须把该分支纳入批准回归。 |
| 60、80 | **已批准变化。** [B109/B110](../.claude/contexts/requirements-2026-12-18.md#L95)禁重和 [006 预算](../PlanDocs/HK-CORE-006/Steps/28C-05.md#L128)按根和真实子事件计费。[60](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L110)同名拒绝零移牌，换不同名后 2～6 格分别翻 0、0、1、1、2 张，根、延时、两轮无懈与判定各一格，未结项原位。[80](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L100)一格两支均伤前停，两格仅禁用组结清，三格启用组摸一、计次一次。父号与预留归零有断言。 |
| 93、126 | **93 未完成，126 嵌套业务等价。** [93](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L304)验三策略及独立双触发，[S24](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L218)验双主印等级覆盖及撤槽保次。原例是同名合并贡献者加 2000bp，撤除后回到 3000bp，须核贡献者加值路径或给出采纳依据。126 的原名只验选目标，另有[真实 H15 子窗](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L533)核父等待、子项、恢复后追加归属和跨响应超限，保留旧 EFF_TRIGGER_TIMING 与 H15 触发差异。 |
| 152 | **未完成。** 旧 S28ARegressionFixesTest.cpp 第 704～729 行，席 1 先用 SRC_A，次问 SRC_B 时拒绝重用 A 并保号保牌，再接受 B，席 2 同名 A 仍可改判。[当前](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L543)验证异席交牌和旧号拒绝。[生产入口](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L516)只按席排除，无法对照同席来源。[006](../PlanDocs/HK-CORE-006/Steps/28C-10.md#L30)按独立来源，正式变法为原生专属。此项按兼容验收缺口处理，正式可达性未证实。 |

横查前轮问题。原 39 马匹、51 失效跳过、73 两种计次、84 单项隔离、106 顺牵实体、108 武器黑判与自动注销均有实际断言。[117](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L331)和[125](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L110)沿用挂起锁级和攻防四组合。 [159](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L174)封存期逐席日志与共同揭示、[161](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L339)末手锁三项再补摸、[170](../Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp#L265)原生无懈响应方妙计和主动记录、[174](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L130)实际移牌排除已复核。上述结论限对应分支。原 69 另见 02。

补充反查的业务分支如下。定位表中 47 项正文相同，46 项核到业务分支等价，5 项按已批准变化处理，76 项未完成。未完成项含 7 项明确缺口及 69 项有运行证据但尚未逐断言核销。

| 编号 | 复核内容 |
| --- | --- |
| 23、26、27、31～33、35、41、42 | 开局英雄及局外变更隔离，单张摸牌、次席轮转，错阶段及错席零写，距离修正、交闪和放弃、零伤无伤后、回复截断，马和武器替换、双空判定。 [开局](../Source/HeroKillTests/Private/HeroKillS09HeroAndBattleTest.cpp#L251) · [生命](../Source/HeroKillTests/Private/HeroKillS13VitalityDamageAndDyingTest.cpp#L58) |
| 55、57、74、76、81～83 | 装备修正随移牌更新，挂起门禁和重开，放弃及失败不选目标，回合和整局限次分开，拒费保号重试、救回后恢复、伤后来源区分。 |
| 87～89、96、103、109 | 光环禁用后恢复，故障局号及因果链，父子恢复与去重，零底牌、单牌属性和混色双牌，追击后拆武器，谋士回合重置。 [装备追击](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L438) |
| 127、157、173 | [距离](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L389)意图取消后零消耗、支付失距、保留距离印后命中。[攻心](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L307)猜错揭示与舍身重试、五谷选序。[防具和决斗](../Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp#L64)拒绝夹带、原号再答、双底牌转换及实体去向。 |
| 61、144 | **未完成。** [61](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L228)挂起期验用药、装备、结束和推进，缺原例放置延时牌拒绝。当前牌序无延时牌。补行动席持合法延时牌，挂起拒绝及解除后原牌成功放置。[144](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L205)非终局死亡与轮转已验，缺原例末敌死亡终局时装备与判定区原位、终局中断记录。另局真人死亡与非终局清区只覆盖相邻分支。 |

### M6-R1-02 · OPEN · 模糊回归与原动作池

[原名](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L714)已直跑新核。原三组种子、12/200 轮、500 步上限，双席及多席各 30 局均终局并重放一致。双席装入 130、离槽 102、过期与错席各 1503、挂起插牌 572。多席嵌套 508、过期与错席各 756、插牌 188、错席结束出牌 890。另[综合组](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L300)20 局结束，死亡 43、空手 47、判定 219、雷传递 115、跳阶段 45、回复 36。每步检查守恒、装备与距离。

**原动作池和拒绝快照仍有缺口。** 基线 S19BFuzzTest.cpp 第 609～735 行用 PCG 驱动随机探针、75% 尝试出牌、随机起点扫描整手并从候选随机选择。 [现例](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L324)改用线性递推，按手牌顺序扫描，五分之一直接发起判定，选牌优先装备或首项。 [双核探针](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp#L688)只试装备、杀、桃、摸牌，未覆盖原拆、牵和延时等动作。保留两套补充组，补原策略对应的合法动作、首处分歧与后续轨迹。无需强求不同规则下动作次数一致。

原快照第 110～165 行含已完成轮数、伤后派发及胜负写入、濒死、输入历史、目标和允许动作等。[候选](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L70)已有牌区、额度、状态及请求摘要，[全栈导出](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L321)增加各层步骤、事件号、槽世代和子结果号。非顶层仍缺池内目标游标、已付费用及等待进度，只有[栈顶指纹](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L96)读业务上下文。补实际父项状态及原观察量映射，或逐项说明已废弃字段，核拒绝前后与合法恢复。此为回归覆盖缺口。

### M6-R1-03 · OPEN · 006 全目录、原 30 行与 05-A～F

[006](../PlanDocs/HK-CORE-006/Steps/28C-12.md#L27)要求实际写点、恢复、正反派发及逐入口防重。159 个矩阵行号与报告精确匹配，164 个目录编号与代码集合一致。原 30 行的 40 处映射及 05 的 28 项均命中，见[独立定位表](M6_R5_L2.md#原-30-行与-05-af)。以下复核限内核和批准夹具。

| 行 | 独审结果 |
| --- | --- |
| 12.01 | [门神](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L153)先保护再询问，原席不发动，接管与转移沿用原项。独立探针复用 08.04，席 0 同时杀席 1、2，席 2 保护席 1，两刀扣 2 血，A03 分别为项 1、2，A05 一次，A04 两次。此前怀疑第二刀漏发，经[逐项重置](../Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h#L39)及实测排除。N05 先锁、N01 分项、C02 重投及异载荷拒绝通过。 |
| 12.02～05 | 无补结清。12.03 首弃 2 后摸 3、4，令牌 9001 换 9002、9003，旧令牌保号拒绝，终态余 4、零伤、预算 3。12.04 承接回血一次，12.05 按张三次、按批两次。 |
| 12.06～08 | 第二条基准轨迹从首弃 2 到承接、回复、次弃，等待号 3、4、5、6，父弃置进度 1、1、1、2。席 2 手牌由 3 变为 3、2，体力 2→3。末态席 1 余 5，弃堆 4、1，栈空，预算 5。两条轨迹三流均零。争抢、D07 后两次摸回同一实体、三区明盲与无牌停止通过。 |
| 12.09～11 | [救援、反击、失效及死亡](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L234)分局保留，终局冻结，复活限夹具。十层链逐席观察、换槽、重放及越界已核，诊断含 12 格、根父号、起止来源。 |
| 12.12 | [总验](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L581)核名称、映射和目录状态。具体漏项见下。 |

[载荷专项](../Source/HeroKillTests/Private/HeroKillS28C12CatalogPayloadsTest.cpp#L100)补 M01、C01、C15、A01、T12/H16，核只读、支付后失距、异席花色及上限变更。S10 核局号、应答席、源事件，S11 核换号和结清。P03/P04 核自然抽样与效果，Q01～05 核根、栈、预留和故障。**未完成**的具体例子是 P02 仅断言没有自然记录，未核跳过原因及记录，零条记录也能过。S11 未逐项对照接受、放弃、取消载荷，Q02/Q03 只凭深度和退栈不能证明父游标及退出原因。C02 同事实重投覆盖共用防重分支，其他入口仍须对照[实际派发](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L333)及各自恢复点。

[原 28C-02/03](M6_R5_TRACE.md#L352)映射 06.02，起手三张移两张，能核一次逻辑用牌及两张实体，无法观察从正数到零的一次空手。拒绝分支本来无请求。[决斗补例](../Source/HeroKillTests/Private/HeroKillM5MultiSourceAndObserverTest.cpp#L275)用两张手牌，重复拒绝后重提成功，仍缺原号、零抽样和整批空手事实对账。05.16 的受控混栈与 05.23 的豁免、05.28 的两次等待有结构证据。[05.28](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L525)只比较两次受控日志字符串，未分别断言等待命中、提交成功及业务父项零副作用。补真实入口和受控入口逐子案差异，保留原结构测试。05.26 发布构建仍归 Step 39。

### M6-R1-04 · OPEN · 统一状态

[七席](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L194)和[同局链](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L617)已贯通 T04 正常摸牌、取消再提交、T14 超限实弃、T06 牌顶换入、T08 错选保号再提交、T10 到期清理、T07 画地跳出牌、真人死亡冻结。另有[胜负优先级](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L473)和[画地正反](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L606)对照。前轮列举的主要链路已补。

**仍缺业务映射。** [07.10](../Source/HeroKillTests/Private/HeroKillS28C07TurnAndDrawTest.cpp#L391)在独立回合核给被跳席挂延时牌，断言到期只清一次且延时实体与绑定原位保留。统一同局把画地放在席 2，跳的是席 1，无法验证被跳席的延时顺延。[同局复验](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L618)也只核到期和 T10。补同一被跳席的留置、下次实际判定与零提前翻牌。按 M1～M3 原业务断言逐项标明对应统一入口、续点、预算和结果，保留结构核用例。

### M6-R1-05 · RESOLVED · M2-D04

复跑[冷读及结算](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L43)通过。隔离 SQLite 重开回读印实例、槽位和等级，预检、装配、4900bp 与实际摸牌，真实内核胜负驱动结算及重开幂等。维持[第 2 轮核销](archive/2026-12-27_StepM6_第2轮独立复审/REVIEW.md)。

### M6-R1-06 · OPEN · 切流前置

主树生产移牌 100000，M11、M08、M02 各 33350，20 张守恒。自然判定 100000 次，35% 命中 35153，位于 34246～35754。N=200 主树均值 0.1512ms、P95 0.2324ms、峰值 2/256，三项 UObject 增量均为 0。隔离同机旧核均值 0.03714ms、P95 0.03950ms，新核 0.12958ms、0.13390ms，均低于 5ms。

六项双核对照通过。交闪与放弃、装备、十牌、救援及性能各限所测路径。固定策略 30 局胜负相同，15 次旧核敌方求药、15 局终局牌区差异。 [探针](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp#L770)终局差异计数不能逐局解释每张牌的归属。当前同版隔离对照可以用于补证。 [历史报告](IMPLEMENTATION.md#先决事项复核)只能证明双核测量早于拆后测量，首次拆旧前等价完成仍缺证。01～04 先决项仍开放。本轮复跑顺序不能追认历史门禁。待等价闭合后锁定同版源码，在隔离树先验并留证，再复验拆旧全量和五项门禁。历史事实独立保留。

### 交接

按[规则第九条](../.claude/Rules.md#L77)停工复盘。前轮以注册、简化动作和局部观察覆盖业务分支，本轮仍有同类缺口。执行者先按上述原编号列明上轮失效原因、同类入口、统一修法、原断言、负例和旁路清理，留存确认后实施。优先处理 56、59、61、93、144、152，原动作与父帧快照、06.02 批次空手、05 与目录载荷、07.10 被跳席留置。其余原例按[定位表](M6_R5_L2.md)补齐证据，修正过期行号。先验等价，再验拆旧。暂不提交，停在 M6。 [延期](DEFERRED.md)保留 M5-R1-03、M5-R8-10 两项 P2 和 M2-D05。未验桌面 UI、AI 整局、完整正式内容及 Shipping。

---

## Step M6 第 4 轮 · 2026-12-27 · L2 · REJECTED

分支 `codex/architecture-eval`，基线 `21ded6f`，审核含未跟踪源码的拆旧候选。**M6-R1-01、02、03、04、06 均 OPEN，阻断切流验收。** 05 与 M2-D04 保持第 2 轮核销。按 [010](../PlanDocs/HK-CORE-010/PROPOSAL.md) 验收 Windows 离线 1 真人与 1～6 名 AI 共用规则。下列缺口属于批准回归、必交业务覆盖及切流顺序门禁。未复现正式对局 P0/P1。测试夹具差异及未证实可达的组合单独列明，至多 P2。

### 归档、停工复盘与方案确认

写入前核对[第 1 轮归档](archive/2026-12-26_StepM6_第1轮切流与独立审核/INDEX.md)和[根索引](archive/INDEX.md)。归档已有完整独审、原结论及 01～06，独审原文 60 个链接目标均存在。索引说明当时缺单独的实施和状态原件。沿用该归档，活动区保留第 2～4 轮。

[第 3 轮复盘](IMPLEMENTATION.md#L56)列出原契约、替身写点、配置失配和事件错位。[第 4 轮确认](STATUS.md#m6-第-4-轮开工确认)记载用户于 2026-12-26 23:31:46 +08:00 确认按方案实施，限五项，暂不提交。记录列出受影响链路、前次失败原因、统一修法及清理安排。首份[修前反例](../AutomationReports/Run_20261226_233946_cfb880/index.json)晚于记录时间。工作树无中间提交，能核实确认记录和报告次序，历史首次切流及各文件修改先后仍缺独立证据。

未见单列的旁路清理清单。按[开工确认](STATUS.md#m6-第-4-轮开工确认)、[实施记录](IMPLEMENTATION.md#L9)和实际入口逐项核对如下。

| 清理对象 | 独审结果 |
| --- | --- |
| 出队自判、确认失效 | [51](../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L201)走 H08、真实确认和生产跳过日志。卸装用夹具，封锁及嵌套死亡分别验零计次、零技能抽数和后项继续。 |
| 守恒直移、重洗代证、父游标 | [压测](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L411)走生产回合， [12.07](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L146)核 D07 和 D05，[12.06](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L403)读取真实弃置进度。保留 12.08 余牌移走和布场夹具，证据限对应分支。 |
| 首牌探针、雷传递计数 | [原名](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L336)按当前手牌筛选，实际插牌单计。[综合](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L300)按 M03 批号去重，核雷实体及新席。 |
| 目标批量审查、简化动作 | [N01](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L132)改逐项。A03 仍有保护顺序缺口。原例中实际装配、意图取消、武器判定和空手排除仍有替代，详见 01、03。结构测试保留。 |

### 独立工程复验

| 门禁 | 结果 |
| --- | --- |
| 编译与静态 | UE 5.4.3，`UE5_ROOT=D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，HeroKillEditor Win64 Development，BuildEditor.bat 退出 0，Target is up to date。StaticGuard.bat 退出 0，281 文件，最长 944 行，ERROR 0、WARN 0、INFO 12。 |
| 无头 | RunHeadlessTests.bat 先以 `--filter StartsWith:HeroKill.S28C12.` 跑[定向 12/12](../AutomationReports/Run_20261227_070304_b85225/index.json)，再跑[全量 501/501](../AutomationReports/Run_20261227_070353_9ac308/index.json)，均退出 0，零失败、警告、未跑及进行中。名称集合与[送审全量](../AutomationReports/Run_20261227_065240_a444b7/index.json)相同。 |
| 工作树及拆分 | `git diff --check` 和 `git diff --cached --check` 通过。核对含未跟踪文件的状态及删除集，64 个旧文件已拆，未见构建产物混入。Kernel 76 文件均小于 800 行，最长 HKStrikeResolve.cpp 799 行。 |
| 名称与行号 | 对照[反查表](M6_R4_TRACE.md)，174 个原名、159 个 S28C 行名、原 30 行的 40 处映射（38 个不同名称）均命中本轮报告。逐名比对 RunTest 正文，47 项相同，127 项改写或拆分。正文比较含 S22 共用旧入口，辅助函数和循环需另验。 |

### M6-R1-01 · OPEN · 174 原名与有效断言

按[迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)和 `21ded6f:Source/HeroKillTests/Private/` 反查。第 1 轮原样组、117 效果前挂起及 52 的 [B68 批准变化](../PlanDocs/HK-CORE-006/Steps/28C-04.md#L29)保留。以下按原编号更新，未列改写项沿用[首轮待验范围](archive/2026-12-26_StepM6_第1轮切流与独立审核/REVIEW.md)，尚未完成全部辅助分支逐断言核销。

| 编号 | 第 4 轮复核 |
| --- | --- |
| 39、51、64、65 | [39](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L55)九类恢复，底牌去向、红桃不跳出牌通过。原 433～434 装马及进攻修正 -1 仍缺，现直移后只测双席距离下限 1。51 三种失效分支通过，卸装限夹具。64、65 **等价**，原名调用[共用例](../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L66)，用白名单夹具进入杀与锦囊，拒绝保号、预算截断及三路诊断通过。 |
| 69、73、84 | 69 见 02。[73](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L77)核扣次和强制分母，原 617、637、662 三次明确来源断言缺失。第二问只查有请求，第三次只查推进助手返回 false。须核同回合实际来源、前两次结清及两者耗尽后无新窗。[84](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L158)开局拒绝不支持动作，另局封锁可用摸牌技。原 379～402 启用态单条隔离、目标摸牌、零计次与跳过日志未复验。 |
| 87、88、90、96 | [87](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L42)武器射程与摸牌复开仍缺原光环禁用前后射程 3→1→3、出杀上限 2→1→2、手牌上限和第二杀。88 已补故障后冻结，仍缺原 639～641 局号、种子及 12 层事件链。 [90](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L41)末项校验保留，实际发动独立弃一摸一，缺子时点派发与清栈。 [96](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L222)零底牌取牌恢复，仍缺单底牌继承、混色无花色无颜色无点数及类别反例。 |
| 97～110 | [97～107](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L63)手配场景，例 106 仅验结清与守恒，缺指定实体转入手牌。 [108](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L289)装备转杀被闪已验。原 441～450 要求武器黑判摸下一张、无视防具减伤及命中弃装自动注销，现为防具判黑失败承伤、手动注销。 [109、110](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L386)演示英雄装配、费用与牌顶、回合重置、禁用化杀及暴击 3500bp 成败两支通过，暴击用强制分支。 |
| 125、127 | [125](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L110)四组合及死亡、攻防顺序、追加、三来源计次和分母通过。 [127](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L194)实读 Damage=1，转化杀及距离正负、压零、支付失距通过。第 233 行只读预览后离开作用域，缺原设意图、取消及后续提交对照。 |
| 155、157、159 | [155](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L184)逐席公开池与暗手隔离通过。 [157、159](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L73)猜错致濒死、舍身原号重试、自选顺序、五谷 2→0→1、封存揭示、诀别与鸩杀均有实测。战报只验非空，仍须核封存期日志脱敏及揭示字段。 |
| 161、170、173、174 | [161](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L121)强运第二闪与分类通过，缺狼牙锁定及支付移除虎符的同次预检。 [170](../Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp#L102)群攻无懈、转化及仿用通过，原 356～392 普通摸牌锦囊仿用、主动记录归属仍缺。 [173](../Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp#L64)防具原号重试、决斗双底牌 C05/C07 及去向通过。 [174](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L102)诀别先行通过，四类排除仅查原因谓词，缺实际移牌后无补牌的对照。 |

### M6-R1-02 · OPEN · Fuzz 与重放

[原名新核](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L634)三组种子、12/200 轮、500 步上限，30 局均终局，双跑 30/30，零截断、超限或故障。合法推进 3137、过期序号与错席应答各 814、错席结束出牌 916、挂起插牌 139、终局后 30。拒绝时核请求、牌区、预算、计次及三流。原名跳阶段 0。[综合 Fuzz](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L300)20 局均结束，死亡 43、空手 47、判定 219、雷传递 115、跳阶段 45、回复 36。逐批核雷实体、起止席，逐动作记录弃牌、目标及令牌。此前 575 为事实条数。

**未完成原配置对照。** 基线同文件 572～590 从快照取前两名英雄、初始手数、摸牌量、预算、技能和牌定义。 [候选](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L195)手配体力、无视距离、双目标及监听，改为多席。 [装备检查](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L131)逐步核槽位与距离，但动作池未见主动装配，缺非空装备命中证据。保留多席补充组，另复跑原双席快照、实际装卸及拒绝前后状态。 [快照](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L68)仅列帧种类，仍需核原持续状态、帧进度和拒绝后内容保持。

### M6-R1-03 · OPEN · 28C-12、159 行与 164 项目录

按 [006 验收矩阵](../PlanDocs/HK-CORE-006/Steps/28C-12.md#L40)及[定向报告](../AutomationReports/Run_20261227_070304_b85225/index.json)逐行复核。以下局部结论限已验内核与夹具。

| 行号 | 独审结果 |
| --- | --- |
| 12.01 | [目录及实战](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L86)查记拒订、无来源结清、N01 首项挂起、旧号拒绝及两次 N04 关闭通过。A03 同一项 1→2→3、两次 A05 通过。 [生产顺序](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L255)先发布 A03，至 276 行才查门神。 [目录](../PlanDocs/HK-CORE-006/CATALOG.md#L116)要求先查保护。现只给接管席装监听，缺原目标也可响应时的优先级对照。 [08.04](../Source/HeroKillTests/Private/HeroKillS28C08StrikeDefenseTest.cpp#L173)另验重叠两刀。补保护、失效、无懈实际提交与同事实重入。 |
| 12.02～05 | [首弃](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L246)无补结清、B/C 双盲换号和旧令牌拒绝、承接后回复一次、按张三次与按批两次通过，保留核销。 |
| 12.06～08 | [父游标](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L403)首项不动，三次等待进度 1、1、2，错号拒绝、重开换号及无第三问通过。[争抢、重洗及三区](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L85)通过，D07 后 A 两次 D05、最终归席 1，后席未追回。余牌移走限挂起夹具。 |
| 12.09～10 | [分局](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L249)先救援再反击、第三席重验和禁用、首闪空手、黑判、转伤缺费原号重试及 H04 归属、非终局反死停次项通过。 [死亡](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L423)三区清理、真人终局冻结及 L12 死转活一次通过。 |
| 12.11 | [十层重放](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L503)实际换辅槽、逐席请求与手牌、根父事件和日志对照通过。越界只核 BudgetExceeded 与非空原因，缺触发来源、因果链和预算边界对照。 |
| 12.12 | [总验](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L575)已核完整注册名。原 30 行映射命中报告，仍缺逐子案的输入、时点、结果及禁止副作用差分。 [05-A～F](M6_R4_TRACE.md#05-af-与统一状态的交叉核对)仅列交叉索引，受控与真实入口、两条基准轨迹及后续复验归属未逐项闭合。 |

[目录反查](M6_R4_TRACE.md#164-项写点检索)共 164 项，48 项仅列相关流程，79 项测试列待核，两组有重叠。 [H16](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L273)只验证夹具标记，未见上限实际变化、相同值不发布及查询同步。A04、N05 等需沿真实入口核写点、恢复与正反派发。注册成功、默认状态或事实号唯一均无法证明同事实重入防重。前 147 行保留原阶段证据，M6 总验仍 OPEN。

### M6-R1-04 · OPEN · 统一状态

[七席链](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L298)保留挂起拒绝零增量、T08 正常结束、T10 跳整回合及 T07 跳出牌。 [六阶段链](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L375)同一 FHKBattleFlowKernel 走 D01 替摸、T06 弃后确认、T08 选席，缺目标拒绝后原号重试，跳席清到期。画地红桃与非红桃分别核跳过标记和实际进入阶段，通过。

按 [008](../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)仍需逐项迁移 M1～M3 业务断言。 [M3 原例](../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L351)含 T04 挂起后正常摸牌、弃后换牌，新增统一链仅核替摸与弃后摸一。 [S11](../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L136)意图取消再提交及胜负优先级仍需统一入口对照。补同局续点、共享预算、基线与候选差值，保留独立结构测试。

### M6-R1-06 · OPEN · 数值通过，切流准入未完成

[独立全量](../AutomationReports/Run_20261227_070353_9ac308/index.json)生产移牌 MoveSeq 增量 100000，M11、M08、M02 各 33350，20 张守恒。35% 自然判定 100000 次命中 35153，落在 5σ 区间 34246～35754。双席开局、杀、弃闪 N=200，均值 0.0774ms，P95 0.1175ms，峰值预算 2/256。三项 UObject 增量均为 0，绝对耗时小于 5ms。

核对[隔离基线](../../HeroKill_M6R4_1798299173483/baseline/AutomationReports/Run_20261226_233457_8d2ec8/index.json)483/483、[保留旧核候选](../../HeroKill_M6R4_1798299173483/pair/AutomationReports/Run_20261227_001503_80c469/index.json)502/502。基线名称全部保留，隔离候选仅多 `HeroKill.M6.Pair.Strike`。逐文件核对主树与隔离副本 272 份共用源码字节一致，排除测试模块构建配置、额外探针及旧核。64 个旧文件与隔离基线逐字节一致，统一换行后与 Git 基线一致。 [双核探针](../../HeroKill_M6R4_1798299173483/pair/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp)仅覆盖 S15 交闪与放弃，不能证明全部业务等价。当前性能例只测新核，旧核数据来自历史报告。

按 [007](../PlanDocs/HK-CORE-007/VALIDATION.md#L90)先完成 01～04 的候选等价对照，再凭同一版本复核切流及拆后门禁。当前隔离复验可证明本轮样本一致，既往切流顺序与全业务差分仍缺。

### 交接

按 [Rules 第九条](../.claude/Rules.md)和 [009](../PlanDocs/HK-CORE-009/PROPOSAL.md#L119)维持停工复盘。执行者先按原编号整理未完成子案、共同断点、上轮失效原因、受影响入口、统一修法、正反例和旁路清理清单，留存确认后再实施。优先沿真实入口补原断言、统一状态、目录发布及恢复，保留隔离旧核对照至等价核验结束。随后复跑定向、全量与五项门禁，交独立 L2。暂不提交，停在 M6。 [延期](DEFERRED.md)保留 M5-R1-03、M5-R8-10 和 M2-D05。未验桌面 UI、AI 整局、完整正式内容及 Shipping。

---

第 3 轮完整记录见[归档](archive/2026-12-26_StepM6_第3轮整改与独立复审/REVIEW.md)。

第 2 轮完整记录见[归档](archive/2026-12-27_StepM6_第2轮独立复审/REVIEW.md)。
