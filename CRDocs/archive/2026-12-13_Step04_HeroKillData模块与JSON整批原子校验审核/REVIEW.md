# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 3 轮独立审核

- **任务、日期与基线**　Step 04 · 2026-12-13 · main / 41ffaa3 的待提交工作区。
- **审核等级与结论**　L2 · `APPROVED`。S04-01、S04-02 均已 `RESOLVED`，本轮未发现新增分级问题。Step 04 待用户验收核销。

### S04-01 · P1 · `RESOLVED` · 批次元数据精确匹配

规则、卡牌、牌表分别严格校验 `dataScope` 枚举，再以区分大小写的方式比较卡牌及牌表与规则文件的 `contentVersion`、`dataScope`。负例 17 将卡牌版本改为 `0.1.0-DEMO`，诊断准确定位到 Cards/demo_cards.json / `<root>` / `contentVersion`，原因含实际值与规则文件值。另在隔离副本验证牌表版本仅大小写不同、卡牌作用域改为小写 demo、卡牌作用域改为 OFFICIAL，均返回相应文件和字段诊断，不发布新快照并保留原生效快照。牌表条目 version 仍可独立取值 2.4.0-custom 并成功加载。[枚举校验](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L357-L375) · [批次比较](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L576-L612) · [隔离报告](../../../AutomationReports/Reviewer_S04_R3/IsolatedRun/index.json)

### S04-02 · P1 · `RESOLVED` · 以原始数字文本精确校验整数

反序列化启用 `StoreNumbersAsStrings`，保留 Number 类型及完整数字文本。`ReadIntField` 和数值型效果参数均走 `TryExtractStrictInt32`，按十进制有效位、小数位和指数计算精确整数，核验 `int32` 范围后才转换。负例 18、19 分别拒绝 `4.0000000000000001` 和 `1.00000000000000001`，诊断包含原始值，并准确定位到牌表 count 与效果 `params.Damage`。

隔离补测确认能拒绝带引号的牌表份数、指数表示的非整数、超出 `int32` 两端的值以及 1e400 / 1e-400。合法输入 40e-1、1.0000、-0.000E+1000 与科学计数法表示的 `int32` 两端值均按精确整数加载。[文本解析与共用校验](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L58-L261) · [反序列化](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L325-L330) · [效果参数](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L398-L410) · [隔离报告](../../../AutomationReports/Reviewer_S04_R3/IsolatedRun/index.json)

### 负例与旧快照保护

| 负例 | 核验的完整诊断 |
| --- | --- |
| 17 · 卡牌版本仅大小写不同 | Cards/demo_cards.json / `<root>` / `contentVersion`。包含 `0.1.0-DEMO` 和 `0.1.0-demo`。 |
| 18 · 高精度小数份数 | Decks/demo_deck.json / `DECK_DEMO_V1.entries[0]` / count。包含 `4.0000000000000001`。 |
| 19 · 高精度小数伤害 | Cards/demo_cards.json / `CARD_DEMO_STRIKE` / `params.Damage`。包含 `1.00000000000000001`。 |

隔离副本对 19 项逐一断言失败、无候选快照，诊断的完整相对路径、条目 ID、字段名及原因符合预期，原快照指针及抽查内容保持一致。抽查内容包括原版本、作用域、14 个处理器、10 个卡牌定义、牌表首项 4 份及总量 24 张。[负例 17～19 源码](../../../Source/HeroKillTests/Private/HeroKillS04GameDataLoaderTest.cpp#L457-L505) · [逐项运行报告](../../../AutomationReports/Reviewer_S04_R3/IsolatedRun/index.json)

### 独立验证门禁

| 项目 | 结果 |
| --- | --- |
| UE 5.4.3 Editor 编译 | 工作区 BuildEditor.bat 退出 0，目标已是最新。隔离副本实际编译 23/23 个动作，退出 0，0 错误、0 警告。业务源码哈希与工作区一致，隔离副本加入审核断言。引擎为 D:/Ga/UEEngine/UnrealEngine-5.4.3-release。工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[工作区日志](../../../AutomationReports/Reviewer_S04_R3/Build.log) · [隔离编译日志](../../../AutomationReports/Reviewer_S04_R3/IsolatedBuild.log) |
| 两次标准无头回归 | 工作区连续两次运行 RunHeadlessTests.bat，进程均退出 0，发现并通过相同 9 项用例，0 失败、0 漏跑、0 带警告。三份项目配置 SHA-256 前后相同。独立隔离回归 10/10 项通过，包含 19 项负例的加强断言与 14 个额外验证场景。[第一次报告](../../../AutomationReports/Reviewer_S04_R3/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S04_R3/Run2/index.json) · [隔离报告](../../../AutomationReports/Reviewer_S04_R3/IsolatedRun/index.json) |
| 全量临时索引 Git 双检 | 21 个候选路径均纳入两项检查。工作区临时索引以 `git add -N -A` 纳入新文件，`git diff --check` 退出 0。独立暂存索引以 `git add -A` 纳入全部路径，`git diff --cached --check` 退出 0。项目 GitDiffCheck.bat 退出 0。真实索引哈希、修改时间和空暂存区一致，候选路径无构建生成物。[全量双检](../../../AutomationReports/Reviewer_S04_R3/TempIndex.log) · [项目门禁](../../../AutomationReports/Reviewer_S04_R3/GitDiffCheck.log) |
| 注释、行数与模块边界 | 核对了全中文注释及构建目标。加载器 979 行，测试文件 512 行，以工作区实际物理行数为准，均低于 1000 行预警线。HeroKillData 属于 Runtime，HeroKillTests 属于 Editor，HeroKillCore 仍仅依赖 UE Core。 |

证据范围为 Windows Editor 构建、无头回归、隔离夹具与静态模块配置。实际发布包随 Step 35 验证。当前停在 Step 04，等待用户验收。

---

## 第 2 轮独立审核

- **任务、日期与基线**　Step 04 · 2026-12-13 · main / 41ffaa3 的待提交工作区。
- **审核等级与结论**　L2 · `REJECTED`。S04-01、S04-02 仍为 P1 / `OPEN`，S04-03 已 `RESOLVED`。未发现 P0 或 P2。Step 04 待核销。

### S04-01 · P1 · `OPEN` · 仅大小写不同的批次版本仍可发布

常规混批已拦截。现有负例验证了卡牌版本不同和牌表作用域不同。隔离复核补齐反向组合，牌表版本不同和卡牌作用域不同也被拒绝，诊断的 `FilePath`、`EntryId`、`FieldName` 及 `Reason` 均正确。牌表条目自己的 version 改为 2.4.0-custom 后能成功切换快照，持有的旧快照仍可读取原牌表版本。

批次比较使用 UE `FString` 的不区分大小写比较。规则、牌表仍为 0.1.0-demo，仅把卡牌 `contentVersion` 改为 0.1.0-DEMO 时，加载成功，返回新快照并替换生效快照，诊断数为 0。冻结 Schema 将 `contentVersion` 定义为内容快照版本，代码把规则文件版本写入快照，导致这组不同版本被记录为同一版本。批次版本应作区分大小写的精确匹配，并在不匹配时报告对应文件、`<root>`、`contentVersion` 及实际值与规则文件值，补齐快照保护断言。[批次比较](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L422-L463) · [Schema](../../../docs/ManifestSchema.md#3-contentgamedata-顶层-json-schemaformatversion--1) · [隔离报告](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/IsolatedProbeFinal/index.json)

### S04-02 · P1 · `OPEN` · JSON 数值在整数校验之前已丢失精度

牌表份数与数值型效果参数已共用 `TryExtractStrictInt32`。4.000000001 与 1.000000001 均被拒绝，分别定位到 DECK_DEMO_V1.entries[0] / count 与 `CARD_DEMO_STRIKE` / `params.Damage`。校验对读出的 `double` 检查有限值、精确截断相等和 `int32` 范围，再执行窄化。

JSON 反序列化先把数字转为 `double`，舍入后的整数仍可通过该校验。隔离复核分别将首条牌表份数设为 4.0000000000000001、伤害设为 1.00000000000000001。两次均返回成功和新快照，替换生效的旧快照，诊断数均为 0。严格整数校验应在丢失数字文本精度前判断输入是否为数学上的整数，并核验 `int32` 范围。两个字段应继续共用这条校验路径，补齐对应字段诊断和快照保护回归。[反序列化](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L174-L179) · [共用校验](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L58-L111) · [效果参数](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L244-L256) · [隔离报告](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/IsolatedProbeFinal/index.json)

### S04-03 · P1 · `RESOLVED` · 卡牌边界错误返回准确字段

目标上下限倒置、负距离、负限次均在加载层产出准确的 `maxTargets`、`baseDistance`、`limitPerTurn`。隔离复核另验证了负目标下限定位到 `minTargets`，文件为 Cards/demo_cards.json，条目为 `CARD_DEMO_STRIKE`，`Reason` 包含实际非法值。四项均拒绝发布，原生效快照指针保留。[字段校验](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L547-L571) · [16 项负例](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/IsolatedSixteen/index.json) · [额外复核](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/IsolatedProbeFinal/index.json)

### 16 项负例逐项复核

隔离副本沿用现有 16 项注入场景，逐项断言完整相对路径、条目 ID、字段名、非空原因、失败结果无新快照，以及旧快照同一实例和代表性内容。16 项全部通过。旧快照仍可读取原版本、作用域、规则集、14 个处理器、10 个卡牌定义、牌表首项 4 份及总量 24 张。[测试源码](../../../Source/HeroKillTests/Private/HeroKillS04GameDataLoaderTest.cpp#L189-L448) · [逐项报告](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/IsolatedSixteen/index.json)

| 序号 | 注入场景 | 核验的 `EntryId` / `FieldName` |
| --- | --- | --- |
| 1 | 缺卡牌文件 | `<root>` / `<file>` |
| 2 | 卡牌 JSON 损坏 | `<root>` / `<json>` |
| 3 | 规则格式版本不支持 | `<root>` / `formatVersion` |
| 4 | 卡牌 ID 重复 | `CARD_DEMO_STRIKE` / `cardId` |
| 5 | 未注册效果处理器 | `CARD_DEMO_STRIKE` / `handlerId` |
| 6 | 牌表引用不存在的卡牌 | DECK_DEMO_V1.entries[0] / `cardId` |
| 7 | 牌表份数为 0 | DECK_DEMO_V1.entries[0] / count |
| 8 | 预期总牌数与展开数量不符 | DECK_DEMO_V1 / `expectedTotalCount` |
| 9 | 越界相对路径 | `<root>` / `relativePath` |
| 10 | 卡牌内容版本混批 | `<root>` / `contentVersion` |
| 11 | 牌表数据作用域混批 | `<root>` / `dataScope` |
| 12 | 牌表份数 4.000000001 | DECK_DEMO_V1.entries[0] / count |
| 13 | 效果参数 1.000000001 | `CARD_DEMO_STRIKE` / `params.Damage` |
| 14 | 卡牌目标上下限倒置 | `CARD_DEMO_STRIKE` / `maxTargets` |
| 15 | 卡牌距离为负 | `CARD_DEMO_STRIKE` / `baseDistance` |
| 16 | 卡牌限次为负 | `CARD_DEMO_STRIKE` / `limitPerTurn` |

加载器只在诊断列表为空时交付候选快照，存储器只在成功且快照有效时替换生效指针。既有 16 项失败均保持旧快照。额外的版本与精度反例被判为成功，因而触发了替换。[发布门禁](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L818-L824) · [存储器](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataStore.cpp#L8-L20)

### 独立验证门禁

| 项目 | 结果 |
| --- | --- |
| UE 5.4.3 Editor 编译 | 工作区 BuildEditor.bat 退出 0，目标已是最新。业务源文件与工作区逐字节一致的隔离副本实际编译 23/23 个动作，0 错误、0 警告，退出 0。引擎解析到 D:/Ga/UEEngine/UnrealEngine-5.4.3-release，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。隔离副本的额外断言位于 Editor 测试中。[工作区编译](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/Build.log) · [隔离编译](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/IsolatedBuild.log) |
| 两次标准无头回归 | 工作区以 RunHeadlessTests.bat 连续运行到两个全新目录。两次进程退出均为 0，完成标记正常，用例集合一致，均为 9 项通过、0 失败、0 漏跑、0 项带警告。三份项目配置 SHA-256 各轮前后相同。正常 24 张牌及花色、点数分布通过。[第一次报告](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/Run2/index.json) |
| 隔离补充复核 | 加强断言的 Step 04 套件 3/3 项通过。额外复核的单项套件因上述 3 个输入被接受而失败，UnrealEditor-Cmd 进程退出 255。两套均使用独立报告目录。[加强断言报告](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/IsolatedSixteen/index.json) · [额外复核报告](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/IsolatedProbeFinal/index.json) |
| 全量临时索引 Git 双检 | 21 个候选路径均进入两项检查。工作区检查以 `git add -N -A` 纳入新文件，`git diff --check` 退出 0。暂存检查使用独立索引执行 `git add -A`，再运行 `git diff --cached --check`，退出 0。GitDiffCheck.bat 退出 0。真实索引哈希、修改时间及空暂存区一致。候选路径无构建生成物。[项目门禁](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/GitDiffCheck.log) · [全量双检](../../../AutomationReports/Reviewer_S04_R2_4bc5cd73/TempIndex.log) |
| 模块边界与行数 | HeroKillData 为 Runtime 模块，依赖 Core、HeroKillCore 和 Json。HeroKillCore 仅依赖 Core，HeroKillTests 仍为 Editor 模块。本次实数为加载器 825 行、Step 04 用例 448 行，均低于 1000 行预警线。 |

证据范围为 Windows Editor 编译、无头测试、隔离夹具和静态核对。实际发布包随 Step 35 验证。业务整改交回执行者，当前停在 Step 04。

---

## 第 1 轮独立审核

- **任务、日期与基线**　Step 04 · 2026-12-13 · `main` / `41ffaa3` 的待提交工作区。
- **审核等级与结论**　`L2` · `REJECTED`。3 个 P1 待整改。P0、P2 未发现。

### 阻塞问题

#### S04-01 · P1 · OPEN · 混合版本或作用域的批次仍会发布快照

三个文件分别校验 `contentVersion` 和 `dataScope` 的格式后，卡牌、牌表的值未与规则文件比对。发布时只把规则文件的值写入快照。因此卡牌、牌表即使来自其他内容版本或另一作用域，仍会随该快照发布。冻结 Schema 将 `contentVersion` 定义为内容快照版本，并要求演示与正式内容单独核算。[加载器](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L386-L402) · [Schema](../../../docs/ManifestSchema.md#3-contentgamedata-顶层-json-schemaformatversion--1)

隔离项目保留规则文件原值，将卡牌顶层版本改为 `0.2.0-demo`、牌表作用域改为 `OFFICIAL`。运行现有的 `HeroKill.S04.LoadDefaultDemoBatchAndDistribution`，实际仍加载成功，快照仍报告 `0.1.0-demo` / `DEMO`。[隔离运行报告](../../../AutomationReports/Reviewer_S04_R1_68d09892/MixedBatchMetadata/index.json)

整改时应比对本批次各文件的内容版本和作用域，标明不匹配的文件、字段和原因，并验证失败时无新快照且已有快照保留。牌表条目自己的 `version` 仍按其独立字段语义处理。

#### S04-02 · P1 · OPEN · 整数字段会将接近整数的小数静默舍入

通用整数字段和整数效果参数均以 `IsNearlyEqual` 判定是否接近整数，再执行舍入。隔离项目将首条牌表份数改为 `4.000000001`，并将伤害参数改为 `1.000000001`。现有正常加载用例仍通过，并验证总牌量为 `24`、伤害为整数 `1`。非法数值未产生诊断，整个批次得到发布。[整数字段](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L58-L83) · [效果参数](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L216-L233) · [隔离运行报告](../../../AutomationReports/Reviewer_S04_R1_68d09892/NonIntegralFields/index.json)

整改时应共用严格整数校验，在窄化转换前验证有限值、整数语义与 `int32` 范围。补充牌表份数和效果参数的独立负例，验证诊断字段、失败结果和旧快照保护。

#### S04-03 · P1 · OPEN · 卡牌字段约束失败时缺少结构化字段名

`minTargets < 0`、`maxTargets < minTargets`、负数 `baseDistance` 或 `limitPerTurn` 都能读取为整数，随后由核心模型拒绝。加载器将这些诊断的 `FieldName` 统一写成 `<card>`，只有供人阅读的 `Reason` 带字段信息。比如 `maxTargets` 小于 `minTargets` 时，调用方无法从结构化字段定位 `maxTargets`，直接违反 Step 04 的字段级诊断验收条件。本项来自代码路径核对。[加载器](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L557-L562) · [核心模型](../../../Source/HeroKillCore/Private/Cards/HeroKillCardDefinition.cpp#L109-L127) · [验收计划](../../../.claude/Plan.md)

整改时应让边界校验返回准确的 JSON 字段名。补充目标上下限倒置和负距离或负限次用例，断言 `FilePath`、`EntryId`、`FieldName`、`Reason` 及快照保护。

### 独立复核证据

| 项目 | 结果 |
| --- | --- |
| 依赖与目标配置 | `HeroKillData` 为 Runtime 模块，公开依赖 `Core`、`HeroKillCore`，私有依赖 `Json`。`HeroKillCore` 仍仅依赖 `Core`，`HeroKillTests` 仍为 Editor 模块，Game 目标配置未列入它。 |
| 编译 | UE 5.4.3 Editor 对本步四个编译单元重新编译，9/9 个动作完成，0 错误、0 警告，退出 `0`。引擎解析到 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，工具链 VS2022 `14.38.33145`、MSVC `14.38.33130`、Windows SDK `10.0.19041.0`。[编译日志](../../../AutomationReports/Reviewer_S04_R1_68d09892/Build.log) |
| 两次标准无头回归 | 各运行一次 `Tools\Scripts\RunHeadlessTests.bat` 并写入新目录。两次均发现同样的 9 项用例，9 项通过，0 失败、0 漏跑、0 项带警告，进程退出 `0`。覆盖 24 张展开牌量与花色点数分布、常规越界路径拒绝、已有九类负例和旧快照保护。三份配置的 SHA-256 在每轮前后一致。[第一次报告](../../../AutomationReports/Reviewer_S04_R1_68d09892/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S04_R1_68d09892/Run2/index.json) |
| Git 门禁 | `GitDiffCheck.bat` 退出 `0`。以临时索引覆盖 21 个拟提交文件，工作区和暂存区两项 Git 空白检查均退出 `0`。真实索引哈希与修改时间一致，暂存区为空。[Git 日志](../../../AutomationReports/Reviewer_S04_R1_68d09892/GitDiffCheck.log) |
| 归档与行数 | Step 03 的三份原始记录与 `41ffaa3` 对照，正文保持一致，归档内 16 条相对链接及锚点均可达。本步最长的新增手写文件为 736 行，低于 1000 行预警线。[Step 03 归档](../2026-12-13_Step03_花色颜色点数与卡牌牌表纯C++模型审核/INDEX.md) |

本轮证据来自 Windows Editor 构建、无头测试、隔离夹具和静态代码核对。Game 目标的模块边界经配置核对，实际发布包随 Step 35 验证。当前停在 Step 04，等待执行者整改后重新送审。
