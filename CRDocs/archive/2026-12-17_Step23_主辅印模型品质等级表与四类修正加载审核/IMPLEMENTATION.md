# 实施与自测记录（IMPLEMENTATION）

> 当前任务为 Step 23，活动区只记录本步骤的实施与自测。Step 22 完整记录见 [归档索引](../2026-12-16_Step22_触发型装备接入与当前版逐牌逐英雄回归审核/INDEX.md)。

## Step 23 第 1 轮整改与第 2 轮送审（2026-12-16）

| 问题 | 整改与回归证据 |
| --- | --- |
| `S23-R1-01` | 按四类 `Kind` 白名单校验 `Op`。`QuotaCostCondition` 允许整数 `Add`，以及以 `EType::String` 保存的 `AppendCondition`、`ReplaceCondition`。两种条件操作均复用 `IsKnownCondition`。`NormalizedTablesAndConditionModifiers` 验证两种操作、谓词 ID 和优先级；原子负例覆盖四类非法操作组合、未知谓词与错误值类型。JSON 契约同步至 [ManifestSchema.md](../../../docs/ManifestSchema.md)。 |
| `S23-R1-02` | 主辅印的等级表加载后按 `Level` 升序保存。`TryGetLevelDefinition` 返回匹配表项，越界或缺项时清空表项指针并给出原因。主印校验 `levels[].skillLevels` 属于 `GrantedSkillIds`，辅印解析必填 `duplicatePolicy`，演示辅印均使用 `Reject`。回归覆盖乱序输入、最低/最高级参数、`0` 与 `MaxLevel + 1`、空/断层表、极大 `maxLevel`、技能引用和辅印同名策略。 |
| `S23-R1-03` | 主辅印解析均使用批次的 `HeroesById` 校验白/黑名单。默认主辅印路径允许旧版无印夹具缺省，非默认路径缺失时报告文件错误。回归覆盖主辅印各自白/黑名单的未知英雄、两类自定义缺失路径和默认路径兼容。 |
| `S23-R1-04` | 扩展 `HeroKill.S23.*` 至 4 项，覆盖等级查表、条件修正、评审负例及旧快照保护。每个负例校验文件、条目、字段、原因和原活动快照指针，失败批次不返回新快照。状态范围明确把 `S19B-D01` 留给 Step 24。 |

| 硬门禁 | 执行结果 |
| --- | --- |
| 全中文注释 | 逐项复核本轮手写源码变更、查表公开接口及解析声明，注释为中文，接口记录返回行为与表项指针生命周期。 |
| 单文件行数 | 扫描 `Source/`、`Tools/` 下 140 个受版本控制的手写源码和脚本文件（含构建面板 HTML）。最长文件 992 行，达到 1000 或 1500 行的文件均为 0。 |
| UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat`，引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 工具链 14.38.33145，Windows SDK 10.0.19041.0。最终退出码 0，零错误、零警告。 |
| 无头全量回归 | `Tools\Scripts\RunHeadlessTests.bat` 使用 `StartsWith:HeroKill`，最终进程退出码 0，日志正常完成。与第 1 轮清单比对，原 113 项全部发现，新增 1 项，合计 114/114 成功，0 失败、0 警告、0 漏跑，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[本轮报告](../../../AutomationReports/Run_20261216_233026_ae3bf2/index.json) |
| Git 洁净与交接 | `Tools\Scripts\GitDiffCheck.bat`、`git diff --check`、`git diff --cached --check` 通过。暂存区和未跟踪清单均为空。编译产物和无头报告由 Git 忽略。 |

- 首次全量运行的 4 项 Step 23 用例均通过。既有 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 遇到 Windows 回环连接中止（WinError 10053），导致进程退出码 255。使用同一构建重跑完整套件后，该用例与其余 113 项均通过。[首次报告](../../../AutomationReports/Run_20261216_232954_a25e2c/index.json)
- 证据限于 Windows Editor 无头静态数据加载及现有项目回归。印槽装卸、互斥、换级重算、运行时谓词应用、孤儿辅印 `Inactive` 与主印实时绑定 `S19B-D01` 归 Step 24。

## Step 23 实施记录（2026-12-16）

- **前置状态**　Step 22 第 1 轮 `L2` 独立复审已 `APPROVED`，110/110 无头用例通过，活动记录已归档，独立提交为 `25b4e6e`。
- **职责拆分**　Step 23 的印定义、等级表、绑定作用域和四类修正不进入 `HeroKillSkillExecutor.cpp` 与 `HeroKillSkillRegistry.cpp`。核心值模型放入 `Seals/`，JSON 解析沿用 `HeroKillData` 分段职责，运行时技能注册仅在后续装配步骤接入。
- **初始证据**　DEMO 主印与辅印 JSON 已存在，包含主印授予技能及四类辅印修正样例。现有加载快照暂未发布这两类数据。
- **代码落盘**　新增 `HeroKillCore/Public/Seals/HeroKillSealDefinition.h` 与对应品质表实现；新增 `HeroKillData/Private/StaticData/HeroKillSealJson.cpp`，将主印/辅印表接入 `HeroKillGameDataSnapshot` 的原子加载路径；未扩展 `HeroKillSkillExecutor.cpp`（984 行）或 `HeroKillSkillRegistry.cpp`（943 行）。
- **模型范围**　支持 Main/Support 类别、Common/Rare/Epic/Legendary 品质等级表、连续等级参数、英雄白/黑名单、Owner/OwnerMainSeal/Target/Global 作用域、Reject/Merge/Independent 同名策略，以及 Probability、NumericParam、QuotaCostCondition、AppendedSubEffect 四类修正。
- **校验范围**　校验格式/版本/作用域一致性、等级上下界与连续性、重复 ID、主印技能存在且来源为 `MainSeal`、辅印目标技能、已注册效果处理器、已知条件谓词、追加子效果对象结构；任一失败不发布新快照。旧版仅规则/牌/英雄/技能的隔离夹具缺少印文件时保持向后兼容并跳过印表加载。
- **数据夹具**　更新 `Content/GameData/Seals/Main/demo_main_seals.json` 与 `Support/demo_support_seals.json`，补齐品质、绑定范围、英雄范围、1..5 级参数表和四类修正样例。
- **自动化证据**　新增 `HeroKill.S23.Seals.ModelAndFourModifierKinds`、`HeroKill.S23.Seals.QualityAndLevelBoundaries`、`HeroKill.S23.Seals.AtomicNegativeAndSnapshotProtection`；完整无头报告 `AutomationReports/S23_Review2/index.json` 为 113 成功、0 失败、0 漏跑、0 警告，并包含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。
- **构建证据**　`Tools/Scripts/BuildEditor.bat` 使用 UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`）、VS 2022 14.38.33145、Windows SDK 10.0.19041.0，退出码 0。
- **Git 证据**　`git diff --check` 与 `git diff --cached --check` 均通过；独立提交为 `eec10a9 Step 23: 主辅印模型与四类修正加载`，提交后工作树干净。
- **未验证边界**　尚未接入运行时印槽装卸、互斥校验、等级切换实时重算、主印来源双点重验与 `Inactive: TargetSkillMissing`；这些保留给 Step 24，不能表述为本步完成。
