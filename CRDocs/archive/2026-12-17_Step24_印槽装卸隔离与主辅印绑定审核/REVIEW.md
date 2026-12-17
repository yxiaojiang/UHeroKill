# 独立审核记录（REVIEW）

## 第 2 轮独立复审（2026-12-17｜Review Tier：`L2`｜结论：`APPROVED`）

- **复审范围**：Step 24 第 1 轮两项 `P1`（`S24-R1-01`、`S24-R1-02`）与两项 `P2`（`S24-R1-03`、`S24-R1-04`）整改、新增主印换级等级参数锁定与漏斗键透传，以及 Step 24 收口边界一致性。基线提交 `a01aa19`。
- **总体判定**：**`APPROVED`**（两项 `P1` 与两项 `P2` 全部核销 `RESOLVED`，无遗留 `OPEN` 项；Step 24 当前范围闭环通过）。

### 问题复核与核销清单

| 问题 ID | 原级别 | 复核结论 | 核销证据 |
| --- | --- | --- | --- |
| `S24-R1-01` | `P1` | `RESOLVED` | `HeroKillSealBinding.cpp`（第 9–19 行）移除预览态分支差异，结算与预览共用 `MatchesSealModifier`；`Scope::Target` 统一按 `SealSeat != TargetSeat` 过滤，无锁定目标时双路径均未激活。`HeroKill.S24.Seals.TargetScopePreviewAndSettlement` 独立复跑通过，覆盖跨座、自指与未锁定目标三态。 |
| `S24-R1-02` | `P1` | `RESOLVED` | 新增 `HeroKill.S24.Seals.SkillIdAndSlotIsolation` 覆盖英雄自带技能按 `TargetSkillId` 命中、同标签不误绑、双主槽 `TargetMainSlotIndex` 精确隔离与孤儿恢复、单辅槽卸除隔离与自带技能计次保留；新增 `HeroKill.S24.Seals.MainSealLevelAtConfirmation` 与 `ApplyMainSealSkillLevel` / `PendingEffectDefinition` 锁定主印换级参数及漏斗键 `SkillLevel`；`STATUS.md` 与 `IMPLEMENTATION.md` 已明确 Step 24/25 收口边界。 |
| `S24-R1-03` | `P2` | `RESOLVED` | `HeroKillSealBinding.cpp`（第 87–88 行）将独立辅印 `SourceKey` 改为 `Support:%d:%s:%02d`，移除装配时序 `AnchorId`；`HeroKill.S24.Seals.StableModifierKeysAndLevelOverrides` 证实等优先级覆盖交换辅槽前后阈值与日志一致。 |
| `S24-R1-04` | `P2` | `RESOLVED` | `HeroKillSealBinding.cpp`（第 105–117 行）在同印多条修正共享 `Parameter` 时仅按 `ModifierId` 覆写，仅在单条修正匹配该参数时回退查找参数名与 `BonusBp`；已由 `StableModifierKeysAndLevelOverrides` 验证通过。 |
| `S19B-D01` | 历史延期 | `RESOLVED` | 已于第 1 轮独立核销，本轮回归 `HeroKill.S24.Seals.MainSourceDequeueAndConfirm` 继续通过。 |

### 第 2 轮独立复核证据与边界

| 检查项 | 独立复核结果 |
| --- | --- |
| UE 5.4.3 Editor 编译 | 运行 `Tools\Scripts\BuildEditor.bat`，退出码 `0`（Target is up to date，零错误零警告）。 |
| 全量无头自动化测试 | 独立运行 `Tools\Scripts\RunHeadlessTests.bat`，退出码 `0`，`121/121` 通过（`0` 失败、`0` 警告、`0` 漏跑），含全部 7 项 `HeroKill.S24.*` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[第 2 轮独立复跑报告](../AutomationReports/Run_20261217_114717_8882b7/index.json) |
| 单文件行数门禁 | 扫描 `Source/` 与 `Tools/` 共 144 个手写文件，最长 `992` 行（`HeroKillS19ARegressionTest.cpp`），`HeroKillSkillExecutor.cpp` 为 `990` 行、`HeroKillSkillRegistry.cpp` 为 `952` 行；达 1000/1500 行均为 `0`。 |
| Git 格式检查 | 工作区与暂存区 `git diff --check` 退出码均为 `0`。 |
| 中文注释规范 | 新增 `ApplyMainSealSkillLevel`、`PendingEffectDefinition`、`SkillLevel` 及新增 4 项自动化用例均具备清晰中文注释。 |
| 验收边界声明 | 本轮 `APPROVED` 仅代表 Step 24 范围（印槽装卸隔离、互斥与适用校验、同名策略、孤儿辅印 `Inactive: TargetSkillMissing`、主印换级参数锁定、辅印绑定与概率结算及 `S19B-D01`）在 Windows Editor 无头合成夹具下通过。辅印 `NumericParam`/`QuotaCostCondition`/`AppendedSubEffect` 运行时结算、跨来源四象限联动与完整等价辅槽置换归 Step 25；持久化归 Step 26；桌面 UI 与正式内容实机验收归后续阶段。 |

---

## 第 1 轮独立审核（2026-12-17｜Review Tier：`L2`｜结论：`REJECTED`）

- **审核范围**：Step 24 首轮实现（印槽原子装卸与约束校验、同名策略、辅印运行时绑定与 `Inactive: TargetSkillMissing` 孤儿诊断、辅印换级概率重算、以及历史延期项 `S19B-D01` 主印来源双点实时重验）。基线提交 `a01aa19`。
- **总体判定**：**`REJECTED`**（发现 2 项 `P1` 阻断问题、2 项 `P2` 非阻断建议；历史延期项 `S19B-D01` 独立复核通过，正式核销为 `RESOLVED`）。

### 分级问题清单

#### `P1` 阻断项（须修复并补齐验证后复审）

1. **`S24-R1-01`（`OPEN`，`P1`）— `Scope::Target` 辅印绑定条件写反，且预览诊断与运行时结算不一致**
   - **位置**：`Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp`（`MatchesSealModifier`，第 9–18 行）、`Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp`（第 712 行）。
   - **问题**：
     - 运行时 `ExecuteConfirmedSkill` 传入的 `TargetSeat` 是技能释放的目标座位（无预绑目标时为 `INDEX_NONE`）。
     - `MatchesSealModifier` 对 `EHeroKillSealBindingScope::Target` 判定为 `!bPreview && Instance.OwnerSeat != TargetSeat` 时返回 `false`：
       1. 当座位 A 对座位 B 发动技能（`Instance.OwnerSeat = A, TargetSeat = B`）时，无论辅印装在 A 还是 B，均因 `A != B` 无法命中；
       2. 当座位 A 对自己发动技能（`Instance.OwnerSeat = A, TargetSeat = A`）时，无论辅印装在 A 还是 B，都会因 `A == A` 误命中；
       3. 当技能无预绑目标（`TargetSeat == INDEX_NONE`）时，运行态恒为 `false`，但 `GetSealBindingDiagnostics(Seat)` 预览态（`bPreview == true`）却跳过该判定，造成“诊断显示已激活、运行时完全不生效”的矛盾。
   - **整改要求**：明确并对齐 `Scope::Target` 的座位语义（明确辅印持有者 `SealSeat`、技能持有者 `Instance.OwnerSeat` 与事件目标 `TargetSeat` 三者关系），使运行态结算与诊断预览口径一致，并补充对应正/负例回归测试。

2. **`S24-R1-02`（`OPEN`，`P1`）— Step 24 关键绑定与单槽隔离路径缺少自动化回归，且交接范围与状态未收口**
   - **位置**：`Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp`、`CRDocs/STATUS.md`、`CRDocs/IMPLEMENTATION.md`。
   - **问题**：
     - 对照 `.claude/Plan.md` Step 24 验收标准，当前 `HeroKill.S24.*` 仅验证了 `OwnerMainSeal + TargetMainSlotIndex=0 + TargetSkillTag` 一条绑定组合，缺少以下核心路径回归：
       1. 辅印绑定英雄自带技能（`Innate` + `Scope::Owner`）；
       2. 辅印按具体 `TargetSkillId`（非标签）绑定；
       3. 双主槽同时在位时，指定 `TargetMainSlotIndex` 仅命中对应主槽技能而不误绑另一主槽（卸下指定主槽后即使另一主槽仍在位也应产出 `Inactive: TargetSkillMissing`）；
       4. 辅槽单槽卸除/替换的隔离性（保留另一辅槽修正生效且不影响英雄自带技能）。
     - 此外，送审前 `CRDocs/STATUS.md` 仍处于 `IDLE` 且写明“主印等级参数与其余三类修正的运行时结算仍待接入”。须明确本步收口边界：属于 Step 24 承诺项（特别是主印换级/槽位隔离相关项）应在本轮闭环；若其余三类修正（`NumericParam` / `QuotaCostCondition` / `AppendedSubEffect`）明确划归 Step 25 实现与验证，须在 `STATUS.md` / `IMPLEMENTATION.md` 与 `Plan.md` 口径对齐，完成后将 `STATUS.md` 置为 `READY_FOR_REVIEW`。
   - **整改要求**：补齐上述绑定与装卸隔离自动化用例，核清 Step 24 与 Step 25 边界并按流程送审。

#### `P2` 非阻断建议（不阻断 Step 24 通过，建议择机或随 Step 25 优化）

3. **`S24-R1-03`（`OPEN`，`P2`）— `Independent` 辅印 `SourceKey` 包含自增 `AnchorId`，对同优先级 `Override` 决胜存在装配顺序敏感隐患**
   - **位置**：`Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp`（第 86–87 行）。
   - **说明**：`Support:%d:%s:%02d:%llu` 混入了随装配顺序递增的 `AnchorId`。虽然当前 Step 24 未触发，但在 Step 25“等价辅槽置换不变性”验证中，若出现同优先级 `Override` 或严格比对日志文本，会引入装配顺序依赖。建议改为与装配时序无关的稳定排序/去重键。

4. **`S24-R1-04`（`OPEN`，`P2`）— 辅印等级表按 `Modifier.Parameter` 回退查值时，同印多条同参数修正可能互相覆写**
   - **位置**：`Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp`（第 103–111 行）。
   - **说明**：若同一枚辅印包含两条操作同一参数名（如 `BaseProbBp`）的修正（如 `AddBp` 与 `ClampMin`），等级表仅配置参数名时两条修正都会读到同一覆写值。建议约定多修正必须按 `ModifierId` 配置，或仅在单条匹配该参数时启用参数名回退。

### 历史延期项独立复核

- **`S19B-D01`（`RESOLVED`）— 主印来源技能实时绑定校验**：
  - 已独立核查 `HeroKillSkillRegistry.cpp`（第 173–176 行）与 `HeroKillSealLoadout.cpp`（第 195–203 行），`MainSeal` 来源已取消原占位放行，改为在出队与确认双点实时核对持有者、主槽装配身份 `AnchorId` 及授予 `SkillId`。
  - 独立复跑 `HeroKill.S24.Seals.MainSourceDequeueAndConfirm` 通过，证实换印后旧确认带有效费用牌仍以“来源已不在位”跳过，手牌、计次、技能随机流零消耗，同名其他主槽、其他座位及跨座位伪造锚点均被拒绝。

### 独立复核证据与边界

| 检查项 | 独立复核结果 |
| --- | --- |
| UE 5.4.3 Editor 编译 | 运行 `Tools\Scripts\BuildEditor.bat`，退出码 `0`（Target is up to date，零错误零警告）。 |
| 全量无头自动化测试 | 独立运行 `Tools\Scripts\RunHeadlessTests.bat`，退出码 `0`，`117/117` 通过（`0` 失败、`0` 警告、`0` 漏跑），含 `HeroKill.S24.*` 3 项与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[独立复跑报告](../AutomationReports/Run_20261217_113539_70d6bc/index.json) |
| 单文件行数门禁 | 扫描 `Source/` 与 `Tools/` 共 144 个手写文件，最长 `992` 行（`HeroKillS19ARegressionTest.cpp`），`HeroKillSkillExecutor.cpp` 为 `985` 行、`HeroKillSkillRegistry.cpp` 为 `952` 行；达 1000/1500 行均为 `0`。 |
| Git 格式检查 | 工作区与暂存区 `git diff --check` 退出码均为 `0`（仅存在 LF/CRLF 行尾转换提示）。 |
| 中文注释规范 | 新增 `HeroKillSealLoadout.h/.cpp`、`HeroKillSealBinding.cpp`、`HeroKillS24SealLoadoutTest.cpp` 均含规范中文头部与接口注释。 |
| 验证边界 | 本轮为 Windows Editor 无头合成夹具验证，不代表正式内容清单、持久化（Step 26）或桌面 UI 实机验收；主印等级参数与数值/限次费用条件/追加子效果运行时结算尚未接通。 |
