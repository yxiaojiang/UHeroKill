# 独立审核记录（REVIEW）

> 本文件保留当前任务（Step 23）最近 3 轮独立审核与整改交接，最新在前。Step 22 完整审核记录见 [归档索引](../2026-12-16_Step22_触发型装备接入与当前版逐牌逐英雄回归审核/INDEX.md)。

## Step 23 第 2 轮独立复审（2026-12-17）

- **结论**　`APPROVED`
- **审核等级（Review Tier）**　`L2`（中等级）
- **审核范围**　基线 `9d48b2e` 之上的 Step 23 第 2 轮工作区整改改动（8 个业务/数据/文档/测试文件），逐项核销第 1 轮 `S23-R1-01`～`04`，复核主/辅印安全查表接口、四类修正运算符白名单、谓词解析、跨文件英雄与技能校验、自定义缺失路径拦截以及 [HeroKillS23SealsTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS23SealsTest.cpp) 4 项自动化回归，并独立复跑五项硬门禁。
- **核心判断**　第 1 轮检出的 4 项 `P1` 阻断问题（`S23-R1-01`、`S23-R1-02`、`S23-R1-03`、`S23-R1-04`）均已按整改要求闭环修复且具备对应自动化回归（并额外补齐了极大 `maxLevel` 提前返回的防护）；未检出新 `P0/P1` 缺陷，五项硬门禁独立复跑全部通过（114/114 无头用例 0 失败 0 警告 0 漏跑）。Step 23 当前范围独立审核通过。

### 一、第 1 轮问题逐项核销

| 问题 ID | 原级别 | 复审状态 | 核销依据 |
| --- | --- | --- | --- |
| `S23-R1-01` | `P1` | `RESOLVED` | [HeroKillSealJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L49-L67) 新增 `IsAllowedModifierOp` 按四类 `Kind` 白名单校验 `Op`；[HeroKillSealJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L405-L421) 接通 `AppendCondition`/`ReplaceCondition` 的 `EType::String` 解析与 `IsKnownCondition` 校验，[ManifestSchema.md](../../../docs/ManifestSchema.md#L54-L61) 同步契约。已由 `NormalizedTablesAndConditionModifiers` 与 `AtomicNegativeAndSnapshotProtection` 覆盖正负例。 |
| `S23-R1-02` | `P1` | `RESOLVED` | [HeroKillSealJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L127-L218) 越界 `maxLevel` 提前返回、校验 `levels[].skillLevels` 属于 `GrantedSkillIds` 并按 `Level` 升序规范化；[HeroKillSealDefinition.cpp](../../../Source/HeroKillCore/Private/Seals/HeroKillSealDefinition.cpp#L8-L50) 提供主/辅印 `TryGetLevelDefinition` 安全查表接口（越界或缺项清指针并返回原因）；`FHeroKillSupportSealDefinition` 与 `demo_support_seals.json` 补齐 `duplicatePolicy`。 |
| `S23-R1-03` | `P1` | `RESOLVED` | [HeroKillSealJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L278-L295) 使用 `HeroesById` 校验主/辅印英雄白/黑名单；[HeroKillGameDataLoader.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L121-L147) 仅对默认印路径保留旧版无印夹具兼容，显式指定的非默认缺失印路径交由读取器报错。 |
| `S23-R1-04` | `P1` | `RESOLVED` | [HeroKillS23SealsTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS23SealsTest.cpp#L98-L399) 扩展至 4 项 `HeroKill.S23.*` 用例，覆盖乱序规范化、最低/最高级与越界查表、四类非法 `Kind/Op`、未知谓词/处理器/技能/英雄、空/断层表、非默认缺失路径及旧快照保护；`STATUS.md` 范围已统一明确 `S19B-D01` 归 Step 24。 |

### 二、独立复核证据（五项硬门禁）

| 复核项 | 独立执行命令 / 核验方式 | 独立结果 |
| --- | --- | --- |
| 1. 全中文注释规范 | 复核本轮变更的 `HeroKillSealDefinition.h/.cpp`、`HeroKillSealJson.cpp`、`HeroKillGameDataLoader.cpp`、`HeroKillGameDataReader.h`、`HeroKillS23SealsTest.cpp` | 通过（中文职责、参数、返回值与指针生命周期说明完整） |
| 2. 单文件 1000/1500 行门禁 | 独立扫描 `Source/` 与 `Tools/` 全部 140 个手写源文件 | 通过，0 个文件 ≥ 1000 行；最长 `HeroKillS19ARegressionTest.cpp` 992 行、`HeroKillSkillExecutor.cpp` 984 行、`HeroKillSkillRegistry.cpp` 943 行 |
| 3. UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat` | 通过（退出码 `0`，`Target is up to date`） |
| 4. 无头全量自动化回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 通过（退出码 `0`，独立报告 [index.json](../../../AutomationReports/Run_20261217_111249_51a300/index.json)：114/114 成功，0 失败、0 警告、0 漏跑，含 4 项 `HeroKill.S23.*` 与 Step 19B 压测） |
| 5. Git 洁净门禁 | `Tools\Scripts\GitDiffCheck.bat` | 通过（退出码 `0`，无空白错误，无未跟踪脏产物） |

### 三、证据边界

- 本轮 `APPROVED` 仅代表 Step 23 静态主/辅印模型、品质等级表、四类修正结构与 JSON 校验在 Windows Editor 无头自动化环境下的验收闭环；运行时印槽装卸、互斥校验、换级重算、孤儿辅印 `Inactive: TargetSkillMissing` 与 `S19B-D01` 主印实时绑定均归 Step 24。

## Step 23 第 1 轮独立审核（2026-12-16）

- **结论**　`REJECTED`
- **审核等级（Review Tier）**　`L2`（中等级）
- **审核范围**　基线 `288efe6` 至 `9d48b2e`（主提交 `eec10a9`）的 Step 23 全部改动（17 个文件），涵盖主印/辅印纯 C++ 值模型、四档品质等级表、`HeroKillSealJson.cpp` 跨文件解析校验、`HeroKillGameDataLoader.cpp` 原子批次接入、演示 JSON 数据与 [HeroKillS23SealsTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS23SealsTest.cpp) 3 项自动化用例。
- **核心判断**　模块分层清晰（未触碰 984 行的 `HeroKillSkillExecutor.cpp` 与 943 行的 `HeroKillSkillRegistry.cpp`），五项硬门禁全部通过（113/113 无头用例 0 失败 0 警告）；但对照 [Plan.md Step 23](../../../.claude/Plan.md#L203) 验收口径独立复核后，在**`QuotaCostCondition` 条件谓词修正与 `Kind/Op` 子集校验**、**等级安全查表与辅印同名策略/`skillLevels` 引用校验**、**未知英雄白/黑名单与缺失印路径校验**以及**负例验收矩阵覆盖**四处存在 `P1` 缺口，需整改闭环后复审。

### 一、分级问题清单

#### `S23-R1-01`（`P1` · `OPEN`）`QuotaCostCondition` 条件谓词修正路径不可用，且未按 `Kind` 校验允许的 `Op` 子集
- **位置**　[HeroKillSealDefinition.h](../../../Source/HeroKillCore/Public/Seals/HeroKillSealDefinition.h#L46-L56)、[HeroKillSealJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L323-L355)
- **现象与根因**　[Plan.md Step 23](../../../.claude/Plan.md#L207) 要求 `QuotaCostCondition` 同时支持限次/费用数值修正以及“追加或替换已注册条件谓词”，`HeroKillSealDefinition.h` 也预留了 `FHeroKillSealModifierValue::EType::String` 并注明“按 kind 校验允许的运算符子集”。但 `ParseModifier` 对所有非 `AppendedSubEffect` 修正一律强行调用 `TryExtractStrictInt32`，导致任何字符串谓词配置都被当作非法整数拒绝、`EType::String` 成为死代码、`IsKnownCondition` 从未作用于 `QuotaCostCondition`；同时仅校验了 `(Kind == AppendedSubEffect) != (Op == AppendEffect)`，未按四类 `Kind` 限制合法 `Op` 子集（如 `NumericParam` 误配 `AddRelativeBp` 或 `Probability` 误配 `Add` 均被静默放行）。
- **整改要求**　按四类 `Kind` 严格校验允许的 `Op` 集合；为 `QuotaCostCondition` 的条件谓词追加/替换接通 `EType::String` 解析并复用 `IsKnownCondition` 校验谓词合法性，未知谓词精准报错。

#### `S23-R1-02`（`P1` · `OPEN`）缺少安全等级查表与越界拒绝接口、`levels[].skillLevels` 未校验技能引用、辅印缺失 `DuplicatePolicy`
- **位置**　[HeroKillSealDefinition.h](../../../Source/HeroKillCore/Public/Seals/HeroKillSealDefinition.h#L144-L178)、[HeroKillSealJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L152-L185)、[HeroKillSealJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L357-L404)
- **现象与根因**
  1. 主印与辅印仅暴露原始 `TArray<FHeroKillSealLevelDefinition> Levels`，未按 `Level` 排序也无安全查表接口（测试 [HeroKillS23SealsTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS23SealsTest.cpp#L88) 直接下标 `Levels[2]` 依赖 JSON 书写顺序），未落地 `Plan.md` 要求的“最低/最高等级参数查表与越界等级访问报错”。
  2. `ParseLevelTable` 解析主印 `levels[].skillLevels` 时仅校验等级为正整数，未校验键名是否属于已注册 `Skills` 及该主印的 `GrantedSkillIds`，拼错技能 ID 会静默通过。
  3. `FHeroKillSupportSealDefinition` 缺少 `DuplicatePolicy` 字段（`Plan.md` Step 23.1 要求主辅印均具备同名叠加策略，Step 24 辅印同名策略依赖该字段）。
- **整改要求**　解析完成后按 `Level` 升序规范化并在主/辅印定义上提供 `TryGetLevelDefinition(int32 Level, ...)` 安全查表接口（越界如 `<= 0` 或 `> MaxLevel` 返回 `false` 并给出明确原因）；校验 `levels[].skillLevels` 的键必须属于该主印的 `GrantedSkillIds`；为 `FHeroKillSupportSealDefinition`、`HeroKillSealJson.cpp` 与 `demo_support_seals.json` 补齐 `duplicatePolicy` 解析校验。

#### `S23-R1-03`（`P1` · `OPEN`）英雄白/黑名单未校验已知英雄引用，自定义缺失印路径被静默跳过
- **位置**　[HeroKillSealJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L241-L249)、[HeroKillGameDataLoader.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L121-L145)
- **现象与根因**
  1. `applicableHeroIds` 与 `excludedHeroIds` 仅检查了白/黑名单自身交集，未对照 `Snapshot->HeroesById` 校验，配置不存在的英雄 ID 会静默通过。
  2. `LoadAndValidateBatch` 对所有缺失印文件均以 `if (FPaths::FileExists(...))` 静默跳过；若调用方显式指定了自定义印路径（非默认路径）却文件缺失，仍会返回成功并发布空印表，掩盖配置错误。
- **整改要求**　将 `Snapshot->HeroesById` 传入主/辅印加载函数，对白/黑名单中的未知英雄 ID 输出精准诊断；仅在默认印路径用于兼容旧版无印夹具时允许缺省跳过，若调用方显式指定非默认印路径而文件不存在必须报错并拒绝发布快照。

#### `S23-R1-04`（`P1` · `OPEN`）Step 23 负例与查表验收矩阵覆盖不足，且 `STATUS.md` 范围表述自相矛盾
- **位置**　[HeroKillS23SealsTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS23SealsTest.cpp#L57-L176)、[STATUS.md](STATUS.md#L8-L13)
- **现象与根因**　当前 3 项 `HeroKill.S23.*` 仅验证了 `maxLevel` 越界与未知目标技能 2 个负例，未覆盖：最低/最高等级参数查表与越界等级访问（`0`、`MaxLevel + 1`）、空/断层等级表、未知条件谓词、未知效果处理器、非 `MainSeal` 授予技能、未知英雄白/黑名单、`QuotaCostCondition` 谓词修正与非法 `Kind/Op` 组合；同时 `STATUS.md` 第 8 行称“解决 `S19B-D01`”而第 13 行称“`S19B-D01` 尚未关闭”，口径冲突。
- **整改要求**　在 `HeroKillS23SealsTest.cpp` 补齐上述正负例与旧快照保护断言；修正 `STATUS.md` 范围表述（明确 `S19B-D01` 仍归 Step 24）。

### 二、独立复核证据（五项硬门禁）

| 复核项 | 独立执行命令 / 核验方式 | 独立结果 |
| --- | --- | --- |
| 1. 全中文注释规范 | 复核 `HeroKillSealDefinition.h/.cpp`、`HeroKillSealJson.cpp`、`HeroKillGameDataLoader.cpp`、`HeroKillGameDataReader.h`、`HeroKillGameDataTypes.h`、`HeroKillS23SealsTest.cpp` | 通过（中文职责、依赖与生命周期说明完整） |
| 2. 单文件 1000/1500 行门禁 | 独立扫描 `Source/` 与 `Tools/` 全部 140 个手写源文件 | 通过，0 个文件 ≥ 1000 行；最长 `HeroKillS19ARegressionTest.cpp` 992 行、`HeroKillSkillExecutor.cpp` 984 行、`HeroKillSkillRegistry.cpp` 943 行 |
| 3. UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat` | 通过（退出码 `0`，9 个构建动作，零错误零警告） |
| 4. 无头全量自动化回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 通过（退出码 `0`，独立报告 [index.json](../../../AutomationReports/Run_20261216_232211_501012/index.json)：113/113 成功，0 失败、0 警告、0 漏跑，含 3 项 `HeroKill.S23.*`） |
| 5. Git 洁净门禁 | `Tools\Scripts\GitDiffCheck.bat` | 通过（退出码 `0`，工作区干净无空白错误） |

### 三、证据边界

- 本轮仅在 Windows Editor 无头纯 C++ 静态数据加载环境下复核；运行时印槽装卸、互斥、换级重算、孤儿辅印 `Inactive: TargetSkillMissing` 与 `S19B-D01` 主印实时绑定均归 Step 24。
