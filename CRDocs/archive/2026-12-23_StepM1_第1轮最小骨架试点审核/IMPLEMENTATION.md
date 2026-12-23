# 实施与自测记录（IMPLEMENTATION）

## Step M1｜第 1 轮送审（`HK-CORE-007` 1 周最小骨架试点｜Review Tier: `L2`）

- **日期／分支**　2026-12-23／`codex/architecture-eval`（工作树 `D:\TEmp\HeroKill-ArchitectureEval`，基于 Step M0 提交 `d565416`）
- **任务范围**　按已采纳 [HK-CORE-007](../../../PlanDocs/HK-CORE-007/STATUS.md) 与 [KERNEL_DESIGN.md 第 5 节](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#5-m0-前置基线复验与-m1-1-周58-人日最小骨架试点规格响应-007-r2-020305)，在完全隔离的新目录 `Source/HeroKillCore/{Public,Private}/Kernel/` 与试点测试文件内实现原生 C++ 战斗内核最小骨架，并全部通过 **KP-01～KP-08** 与已确认量化性能阈值；零修改旧 `FHeroKillBattle`（968 行 `HeroKillBattle.h`）、`HeroKillData`、`Tools/` 或既有 174 项测试。

### 新增文件与行数统计（全部 `< 800` 行设计红线）

| 文件路径 | 行数 | 职责 |
| --- | ---: | --- |
| `Source/HeroKillCore/Public/Kernel/HKEventFrame.h` | 307 | 强类型帧头、七态单步结果、唯一请求与应答、观察者零泄密视图、规范轨迹、256 根预算与故障诊断值类型 |
| `Source/HeroKillCore/Public/Kernel/HKPilotRules.h` | 165 | M1 隔离规则定义、开局/行动请求及 `#if WITH_DEV_AUTOMATION_TESTS` 受限测试许可令牌（`006-05.26`） |
| `Source/HeroKillCore/Public/Kernel/HKCombatKernel.h` | 316 | 新内核公开入口（`TryStart / SubmitAction / SubmitDecision / Advance / BuildObserverView`）与类型分池声明 |
| `Source/HeroKillCore/Private/Kernel/HKCombatKernel.cpp` | 710 | 开局校验（普通 `TryStart` 拒测试保留处理号）、行动/决策入口、唯一外层推进循环 `Advance()`（含无进度 `NoProgressStall` 封口）与观察者视图 |
| `Source/HeroKillCore/Private/Kernel/HKKernelStatePools.cpp` | 379 | 256 根预算写入前预留/核销/释放、压帧与类型分池分配释放、B83 终局逆序无副作用 `AbortClean`、故障封口与轨迹记录 |
| `Source/HeroKillCore/Private/Kernel/HKKernelFrames.cpp` | 641 | 强类型帧步进（`AttackStrike / SequentialDiscard / AfterWindow / Damage / Dying / SettlementCleanup / LoopBudgetTest / FaultNoProgressProbe`）与 `ExitClean` 正常收尾 |
| `Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp` | 547 | 决策路由、唯一移牌/摸牌写点（写入前预留预算 + 真实 `MoveCards` + 单批空手判定）、规则效果执行（先问后掷）、B68 席优先排序与双点重验 |
| `Source/HeroKillTests/Private/HeroKillKernelPilotTestHelper.h` | 206 | 声明式脚本测试工具（`RunScript`）与 B437 最小隔离配置构造器 |
| `Source/HeroKillTests/Private/HeroKillKernelPilotTest.cpp` | 379 | `KP-01～KP-04` 自动化验收用例 |
| `Source/HeroKillTests/Private/HeroKillKernelPilotGatesTest.cpp` | 464 | `KP-05～KP-08` 自动化验收用例（含同机 200 次性能基准） |

### 实测验证证据

- **引擎与工具链**：UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`），VS2022 MSVC `14.38.33145`，Windows 10 SDK `10.0.19041.0`。
- **UE 编译门禁（`Tools/Scripts/BuildEditor.bat`）**：全量增量编译与链接 `UnrealEditor-HeroKillCore.dll` 与 `UnrealEditor-HeroKillTests.dll`，退出码 `0`，零错误零警告。
- **全量无头自动化回归（`Tools/Scripts/RunHeadlessTests.bat`）**：
  - 报告：[Run_20261223_125715_6e2914/index.json](../../../AutomationReports/Run_20261223_125715_6e2914/index.json)
  - 成绩：发现 **182**、通过 **182**、失败 **0**、警告 **0**、未跑 **0**，UE 与脚本退出码均 `0`。
  - 逐名核对：既有批准基线 **174 项全量发现且 0 差异**（`Base174Diff = 0`，含 `BuildPanelLocalHostGuard` 与 `S19B.Fuzz.RandomActionsInvariant`）+ 新增 **8 项 `HeroKill.KernelPilot.KP01～KP08`** 全部 `Success`。
- **同机量化性能基准（实测 vs 已确认阈值）**：
  - `KP-01 B437`（200 次迭代，排除 Editor 启动）：`avg = 0.0252 ms`，`p95 = 0.0300 ms`（阈值 `< 5.0 ms`）；`maxDepth = 4`（阈值 `<= 16`）；`peakBudget = 5 / 256`（阈值 `<= 64 / 256`）；热路径零 `UObject`；
  - `BaseMove` 基础移牌链（200 次迭代）：`avg = 0.0049 ms`，`p95 = 0.0052 ms`（阈值 `< 5.0 ms`）。
- **静态红线门禁（`Tools/Scripts/StaticGuard.bat`）**：扫描 220 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`。
- **Git 洁净检查**：`git diff --check` 与 `git diff --cached --check` 退出码均 `0`；`git diff -- Source/HeroKillCore/Public/Battle Source/HeroKillData Tools` 为空。

### M2～M6 余量重估（供 M1 独立 L2 审核后用户 Go/No-Go 裁定）

- 维持谨慎规划口径，建议 M2～M6 剩余有效人日区间维持原中位偏下预估（合计约 **50～95 有效人日**，仍按各步独立 L2 审阅返工敏感性保留余量），待 M1 独立 L2 审核通过并由用户正式拍板 **Go** 后进入 M2。

### 未验证边界

- M1 仅使用受限隔离规则定义验证骨架与 KP-01～KP-08，未提前引入正式 Step 29～32 牌/英雄/印资产，不充抵正式对象验收；
- 完整 13 族 164 项原子时刻目录、`DoesSkillConsumeNumericParamForCards` 中立能力查询抽离与 JSON/Shipping 注入全拒绝留待 M2（及 Step 39）；
- M1 性能基准测量了新内核 B437 与 BaseMove 绝对耗时（均 `< 0.03 ms`），未在 M1 阶段构造旧 `FHeroKillBattle` 全量 S15/S19B 模糊回归的新内核对照（按 `N3` 留待 M4/M6 具备完整动作空间后进行）。
