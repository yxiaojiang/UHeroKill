# 实施与自测记录（IMPLEMENTATION）

## Step M1｜第 4 轮整改送审（仅收口 `M1-R1-03` 濒死子树回复写点｜Review Tier: `L2`）

- **日期／分支／目录**　2026-12-23／`codex/architecture-eval`（主工作目录 `D:\TEmp\HeroKill`，获批 M0 基线 `d565416`，M1 未提交）。
- **前置归档**　按 `CRDocs` 三轮保留规则，写入第 4 轮前已将 Step M1 第 1 轮完整归档至 [`archive/2026-12-23_StepM1_第1轮最小骨架试点审核/`](../2026-12-23_StepM1_第1轮最小骨架试点审核/INDEX.md)，并登记于 [`archive/INDEX.md`](../INDEX.md)；活动区仅保留最近 3 轮（第 2～4 轮）。
- **整改范围**　仅针对第 3 轮独立复审 [`REVIEW.md`](REVIEW.md) 唯一仍为 `OPEN` 的 `M1-R1-03`（濒死子树嵌套回复监听再次回血）做最小外科式整改，将第 3 轮独立探针（`AutomationReports/Run_20261223_142429_6311a4/HeroKillKernelPilotReviewR3Temp.cpp.txt`）全部 3 组反例并入正式 `KP07`，完整保留已核销的 `M1-R1-01/02/04/05/06/07` 与旧 174 项既有测试（零改动）。

### `M1-R1-03` 剩余问题收口说明

- **根因**：此前仅 `DyingRescue` 直接调用方检查紧邻父 `Damage` 帧并传入 `bAllowNonPositiveHp / ExtraRequiredBudgetSlots`，而 `AfterRecover` 子窗内的通用 `RecordOrHealSelf` 或 `StepInheritAndHeal` 调用 `TryCommitHealAndEmitFacts` 时固定传 `(false, 0)`，导致濒死子树中二次回血跨过 `>= 1` 时延迟到回父才预留父 `AfterDamage`，或回至 `<= 0` 时误把 `bAlive` 置 `false`。
- **统一收口**（[`HKCombatKernel.h`](../../../Source/HeroKillCore/Public/Kernel/HKCombatKernel.h)、[`HKKernelFrames.cpp`](../../../Source/HeroKillCore/Private/Kernel/HKKernelFrames.cpp)、[`HKKernelWritePoints.cpp`](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp)）：
  1. 移除 `TryCommitHealAndEmitFacts` 的调用方特判参数，改为由统一生命回复写点自身逆序扫描 `FrameStack` 识别目标 `Seat` 是否处于活跃 `EHKFrameKind::Dying` 祖先子树内；
  2. 若存在活跃濒死祖先：回血后即使 `NewHp <= 0` 仍传 `bAllowNonPositiveHp = true` 保持在场存活，并标记 `bAnyRecoverThisRound = true`；若本次回血使 `NewHp >= 1`（脱险）且其父 `Damage` 帧尚未预留 `bAfterDamageReserved`，则在写入 HP **之前**一次性预留 `AfterRecover(1) + 父 AfterDamage(1)`，不足则写入前原子封口 `BudgetExceeded` 保持原 HP 不变；
  3. 成功预留后立即置 `bAfterDamageReserved = true` 供 `StepDamage` Step 1 复用，绝不双扣。
- **正式用例覆盖**（[`HeroKillKernelPilotGatesTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillKernelPilotGatesTest.cpp) `KP07` 第 `2c` 节）：
  - 7 席、`TurnOwnerSeat=2`、目标席 0 初始 `HP=1`、注册 `AfterRecover` 可选 `RecordOrHealSelf(+1)`；
  - `BudgetMax=5, Damage=2`：嵌套实回 `-1 → 0 → 1`，后续放弃后 `RunScriptToCompletion == true`，`HP=1`、`Used=5`、因果树闭合；
  - `BudgetMax=4, Damage=2`：缺一预算子回复在写入前立即封口，`HP` 保持 `0`、`Outcome=Faulted`、`FaultCode=BudgetExceeded`；
  - `BudgetMax=256, Damage=3`：嵌套实回 `-2 → -1 → 0`，`HP=0` 且 `bAlive == true`（濒死期间保持存活在场）、`Outcome=InProgress`；
  - 保留原有直接救援 `256/4/3/2`、B81 两轮救援、B83 终局冻结及全部其他 KP 断言。

### 新增文件与精确物理行数统计（与编辑器／`StaticGuard` 同口径，全部 `< 800` 行）

| 文件路径 | 物理行数 | 职责 |
| --- | ---: | --- |
| `Source/HeroKillCore/Public/Kernel/HKEventFrame.h` | 311 | 强类型帧头、七态单步结果、唯一请求与应答、观察者视图、规范轨迹、256 根预算与故障诊断 |
| `Source/HeroKillCore/Public/Kernel/HKPilotRules.h` | 165 | M1 隔离规则定义、开局/行动请求与 `#if WITH_DEV_AUTOMATION_TESTS` 受限测试许可令牌 |
| `Source/HeroKillCore/Public/Kernel/HKCombatKernel.h` | 367 | 新内核公开入口、按类型分池上下文与统一写点声明 |
| `Source/HeroKillCore/Private/Kernel/HKCombatKernel.cpp` | 791 | 开局校验、预检零副作用 `SubmitAction`、唯一推进循环 `Advance()`、请求刷新与观察者视图 |
| `Source/HeroKillCore/Private/Kernel/HKKernelStatePools.cpp` | 448 | 256 根预算预留/核销/释放、帧身份查询、类型分池分配释放、B83 终局 `AbortClean`、故障封口与轨迹记录 |
| `Source/HeroKillCore/Private/Kernel/HKKernelFrames.cpp` | 560 | 栈顶派发与攻击命中、批量弃牌、连续三区弃牌、单包多投影后置窗、承接回血帧推进 |
| `Source/HeroKillCore/Private/Kernel/HKKernelVitalityAndExitFrames.cpp` | 373 | 生命写入前预算预留、B81/B83 濒死救援与终局截断、结算收尾与 256 预算测试帧 |
| `Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp` | 772 | 决策路由、唯一移牌/摸牌/统一濒死感知回复写点、真实因果记账、B68 席优先排序与双点资格重验 |
| `Source/HeroKillTests/Private/HeroKillKernelPilotTestHelper.h` | 445 | 严格 `RunScriptPartial / RunScriptToCompletion`、完整状态快照比对、无环因果树闭合校验与构造器 |
| `Source/HeroKillTests/Private/HeroKillKernelPilotTest.cpp` | 413 | `KP-01`～`KP-04` 自动化验收用例 |
| `Source/HeroKillTests/Private/HeroKillKernelPilotGatesTest.cpp` | 762 | `KP-05`～`KP-08` 自动化验收用例（含 R2/R3 全部探针反例与同机基准） |

### 实测验证证据

- **引擎与硬件环境**：Intel i7-9750H (6C/12T), Windows 10 x64 (22H2), 16 GiB RAM；UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`），VS2022 MSVC `14.38.33145`，Windows 10 SDK `10.0.19041.0`。
- **静态红线门禁（`Tools/Scripts/StaticGuard.bat`）**：扫描 221 个手写文件，最长 993 行（旧测试 `HeroKillS19ARegressionTest.cpp`），`Kernel/` 最长 791 行（全部 `< 800` 行），**`ERROR 0 / WARN 0 / INFO 38`**，退出码 `0`。
- **UE 编译门禁（`Tools/Scripts/BuildEditor.bat`）**：重新编译链接目标模块，退出码 `0`，零错误零警告。
- **全量无头自动化回归（`Tools/Scripts/RunHeadlessTests.bat`）**：
  - 报告：[Run_20261223_143121_c28a51/index.json](../../../AutomationReports/Run_20261223_143121_c28a51/index.json)
  - 成绩：发现 **182**、通过 **182**、失败 **0**、警告 **0**、未跑 **0**，UE 与脚本退出码均 `0`，`MissingFrom174 = 0` + 8 项 `KP01`～`KP08` 全过。
- **同机量化基准复测（200 次固定迭代，UE Development Editor NullRHI，排除 Editor 启动）**：
  - 完整命中 `HitB437`：avg **`0.0462 ms`**、P95 **`0.0682 ms`**（`< 5.0 ms`），`maxDepth = 5`（`<= 16`），`peakBudget = 8 / 256`（`<= 64 / 256`）；
  - `BaseMove`（7 席开局 + 弃空 2 张）：avg **`0.0085 ms`**、P95 **`0.0117 ms`**；旧批准开局发牌（2 席量级参考）：avg **`0.0086 ms`**、P95 **`0.0105 ms`**；
  - 热路径 `UObject` 净增 **`0`**，三流 `Shuffle=0 / Skill=1 / AI=0`，50/200/500 次（逐样本断言成功）峰值物理工作集 **`1602.7 / 1602.7 / 1602.7 MB`**。
- **Git 洁净检查**：`git diff --check` 与 `git diff --cached --check` 退出码均 `0`；`git diff -- Source/HeroKillCore/Public/Battle Source/HeroKillData Tools Content` 为空。

### M1 有效人日核算与 M2～M6 重估

- **M1 累计有效投入**：累计约 **2.0～2.5 有效人日**（仍在 **5～8 有效人日**硬上限内）。
- **M2～M6 剩余有效人日重估**：维持 **55～102 有效人日**（含各步 L2 审阅返工余量），待 M1 独立 L2 批准后交用户做最终 **Go / No-Go** 裁定。

### 未验证边界

- 仅覆盖 M1 隔离骨架、最小规则定义与 `KP-01`～`KP-08`；正式 Step 29～32 资产、完整 13 族 164 项原子时刻目录、JSON `effectHandlers` 全拒绝、Shipping 剔除注入及完整动作空间等负载对比均按既定里程碑核销。
