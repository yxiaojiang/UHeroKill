# 执行者实施与自测记录（IMPLEMENTATION）

> 本文件仅保留当前任务最近 3 轮执行记录、验证证据和未验证边界，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 3 轮整改记录 · Step 04（2026-12-13）

- **对应审核意见**：第 2 轮 [`REVIEW.md`](REVIEW.md#第-2-轮独立审核) 剩余 2 项 P1 阻塞项（`S04-01`、`S04-02`；`S04-03` 已于第 2 轮确认 `RESOLVED`）
- **Review Tier**：`L2`（中等级）

### 问题逐项整改

1. **`S04-01`（P1，已整改待复核）—— 批次元数据改用区分大小写精确匹配**：
   - 根因：UE `FString` 的 `!=` 运算符默认执行不区分大小写比较（`ESearchCase::IgnoreCase`），导致 `0.1.0-DEMO` 与 `0.1.0-demo` 被误判相等。
   - 改动：在 [`HeroKillGameDataLoader.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp) 中，将单文件 `dataScope` 枚举校验（`DEMO` / `OFFICIAL`）以及跨文件 `contentVersion`、`dataScope` 一致性校验全部替换为 `FString::Equals(..., ESearchCase::CaseSensitive)`，不匹配时精确报告对应文件、`<root>`、`contentVersion`/`dataScope` 及实际值与规则文件值，并拒绝发布新快照。
   - 回归：在 [`HeroKillS04GameDataLoaderTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS04GameDataLoaderTest.cpp) 新增负例 17（卡牌 `contentVersion` 改为 `0.1.0-DEMO` 而规则/牌表为 `0.1.0-demo`），断言加载失败、无新快照、精确诊断（含 `Cards/demo_cards.json`、`<root>`、`contentVersion` 及原因中区分大小写的 `0.1.0-DEMO` 与 `0.1.0-demo`）以及旧快照指针与内容零污染。
2. **`S04-02`（P1，已整改待复核）—— JSON 反序列化无损保留数字文本并执行零精度损失数学整数校验**：
   - 根因：`FJsonSerializer::Deserialize` 默认以 `double` 解析 JSON 数字，高精度小数（如 `4.0000000000000001`、`1.00000000000000001`）在进入 `TryExtractStrictInt32` 前已被 `double` 舍入为整数。
   - 改动：在 [`HeroKillGameDataLoader.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp) 的 `LoadAndValidateJsonFile` 中显式启用 `FJsonSerializer::EFlags::StoreNumbersAsStrings`（将 JSON `Number` 以 `FJsonValueNumberString` 保留原始数字文本，同时保持 `Type == EJson::Number` 隔离字符串类型）；新增无损文本解析函数 `TryParseExactJsonIntegerToInt32`，在共用校验 `TryExtractStrictInt32`（同时服务于 `ReadIntField` 与 `ParseEffectParams`）中按 RFC 8259 语法解析整数位、小数位与科学计数法指数，零浮点运算精确判定数学整数语义与 `int32` 范围，任何非零小数位（不论小数点后多少位）均严格拒绝并返回原始数字文本。
   - 回归：在 [`HeroKillS04GameDataLoaderTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS04GameDataLoaderTest.cpp) 新增负例 18（牌表份数 `4.0000000000000001` → 定位 `Decks/demo_deck.json` / `DECK_DEMO_V1.entries[0]` / `count`）与负例 19（效果参数 `Damage = 1.00000000000000001` → 定位 `Cards/demo_cards.json` / `CARD_DEMO_STRIKE` / `params.Damage`），逐项断言完整诊断（含原始非整数文本）、失败结果无新快照与旧快照零污染。

### 第 3 轮复验证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`Tools\Scripts\BuildEditor.bat`（引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / WinSDK 10.0.19041.0）。
   - 结果：7/7 动作完成（重新编译 `HeroKillGameDataLoader.cpp` 与 `HeroKillS04GameDataLoaderTest.cpp` 并重链 `HeroKillData`/`HeroKillTests` DLL），**0 错误、0 警告**，耗时 `5.25s`，退出码 `0`。
2. **连续两次独立无头自动化测试与配置不变性**：
   - 运行 `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S04_R3_Run1` 与 `AutomationReports\S04_R3_Run2`：两次退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`，两份 `index.json` 发现并全部通过相同 **9 项**用例（含全部 19 项负例与旧快照保护断言，`succeeded=9, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`）。[第一次报告](../../../AutomationReports/S04_R3_Run1/index.json) · [第二次报告](../../../AutomationReports/S04_R3_Run2/index.json)
   - 两次运行前后 `Config/DefaultEngine.ini` 与 `Config/DefaultGame.ini` 的 SHA-256 100% 不变。
3. **行数与全量 Git 洁净门禁**：
   - `HeroKillGameDataLoader.cpp` 为 `958` 行、`HeroKillS04GameDataLoaderTest.cpp` 为 `497` 行（均低于 `1000` 预警线 / `1500` 硬上限），全中文注释。
   - `Tools\Scripts\GitDiffCheck.bat`（含工作区、暂存区与 13 个未跟踪新文件的只读空白与行尾规范检查）退出码 `0`，无构建脏产物混入。

---

## 第 2 轮整改记录 · Step 04（2026-12-13）

- **对应审核意见**：第 1 轮 [`REVIEW.md`](REVIEW.md#第-1-轮独立审核) 全部 3 项 P1 阻塞项（`S04-01`、`S04-02`、`S04-03`）
- **Review Tier**：`L2`（中等级）

### 问题逐项整改

1. **`S04-01`（P1，已整改待复核）—— 拦截混批 `contentVersion` 与 `dataScope`**：
   - 在 `Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp` 加载完三份 JSON 后，显式比对卡牌与牌表的顶层 `contentVersion`、`dataScope` 与规则文件是否一致；任何不匹配均产出结构化诊断（精确标明不匹配文件、`<root>`、`contentVersion`/`dataScope` 及对比原因），并阻止发布新快照（保留牌表条目自身 `version` 的独立字段语义）。
   - 在 `Source/HeroKillTests/Private/HeroKillS04GameDataLoaderTest.cpp` 新增负例 10（卡牌 `contentVersion = "0.2.0-demo"`）与负例 11（牌表 `dataScope = "OFFICIAL"`），断言失败、无新快照、精确诊断及旧快照零污染。
2. **`S04-02`（P1，已整改待复核）—— 统一零容差严格整数校验，杜绝小数静默舍入**：
   - 在 `HeroKillGameDataLoader.cpp` 提取共用函数 `TryExtractStrictInt32`，在窄化转换前严格校验 JSON 数值类型、有限值（`FMath::IsFinite`）、零容差整数语义（`FMath::TruncToDouble(RawNumber) == RawNumber`）及 `int32` 边界，同时用于 `ReadIntField` 与 `ParseEffectParams`。
   - 新增负例 12（牌表份数 `4.000000001` → 定位 `DECK_DEMO_V1.entries[0]` / `count`）与负例 13（效果参数 `Damage = 1.000000001` → 定位 `CARD_DEMO_STRIKE` / `params.Damage`），验证拒绝发布与旧快照保护。
3. **`S04-03`（P1，已整改待复核）—— 卡牌边界约束失败返回准确 JSON 字段名**：
   - 在 `HeroKillGameDataLoader.cpp` 解析卡牌字段后直接执行 `minTargets < 0`、`maxTargets < minTargets`（及 `< 0`）、`baseDistance < 0`、`limitPerTurn < 0` 语义边界校验，产出精确到 `minTargets`/`maxTargets`/`baseDistance`/`limitPerTurn` 的结构化诊断；仅当该卡牌字段级校验无报错时再运行 `CardDef.Validate(...)` 作为兜底防线，避免噪声覆盖字段名。
   - 新增负例 14（目标上下限倒置 `minTargets=2, maxTargets=1` → 定位 `maxTargets`）、负例 15（负距离 `baseDistance=-1` → 定位 `baseDistance`）、负例 16（负限次 `limitPerTurn=-1` → 定位 `limitPerTurn`），逐项断言 `FilePath`、`EntryId`、`FieldName`、`Reason` 与旧快照零污染。

### 第 2 轮复验证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`Tools\Scripts\BuildEditor.bat`（VS2022 14.38.33145 / MSVC 14.38.33130 / WinSDK 10.0.19041.0）。
   - 结果：7/7 动作完成（重新编译 `HeroKillGameDataLoader.cpp` 与 `HeroKillS04GameDataLoaderTest.cpp` 并重链 `HeroKillData`/`HeroKillTests` DLL），**0 错误、0 警告、0 乱码替换字符**，耗时 `5.44s`，退出码 `0`。
2. **连续两次独立无头自动化测试与配置不变性**：
   - 运行 `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S04_R2_Run1` 与 `AutomationReports\S04_R2_Run2`：两次退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`，两份 `index.json` 发现并全部通过相同 **9 项**用例（含全部 16 类负例与旧快照零污染断言，`succeeded=9, failed=0, notRun=0, inProcess=0`）。
   - 两次运行前后三份 `Config/*.ini` 的 SHA-256 100% 不变。
3. **行数与全量临时索引 Git 双检**：
   - `HeroKillGameDataLoader.cpp` 为 `811` 行、`HeroKillS04GameDataLoaderTest.cpp` 为 `434` 行（均低于 `1000` 预警线 / `1500` 硬上限），全中文注释。
   - `Tools\Scripts\GitDiffCheck.bat` 与全部 21 个拟提交文件的临时索引 `git diff --check` / `git diff --cached --check` 均退出 `0`，真实 `.git/index` 与暂存区未变更。

---

## 第 1 轮实施记录 · Step 04（2026-12-13）

- **对应任务**：`Plan.md` Step 04（建立 `HeroKillData` 模块，实现 JSON 加载与整批原子校验）
- **前置交接**：Step 03 已于提交 `41ffaa3` 独立收口，其完整审核记录已归档至 [`archive/2026-12-13_Step03_花色颜色点数与卡牌牌表纯C++模型审核/INDEX.md`](../2026-12-13_Step03_花色颜色点数与卡牌牌表纯C++模型审核/INDEX.md) 并登记于 [`archive/INDEX.md`](../INDEX.md)（归档内全量 121 条相对链接 0 断链）。
- **Review Tier**：`L2`（中等级：静态数据加载、防路径穿越、整批原子校验与只读快照切换保护）

### 实际改动清单

1. **新增 `HeroKillData` 运行时模块并接入构建目标**：
   - `HeroKill.uproject`、`Source/HeroKill.Target.cs`、`Source/HeroKillEditor.Target.cs`：注册 `HeroKillData`（`Runtime`）模块，保持 `HeroKillTests` 仍仅在 Editor 目标加载；
   - `Source/HeroKillTests/HeroKillTests.Build.cs`：新增 `HeroKillData` 私有依赖；`Source/HeroKillCore/HeroKillCore.Build.cs` 保持未改动（仍仅依赖 UE `Core`）；
   - `Source/HeroKillData/HeroKillData.Build.cs`（`27` 行）：公开依赖 `Core` 与 `HeroKillCore`，私有依赖 UE `Json`，零 `Engine`/`UMG`/`Slate` 依赖；
   - `Source/HeroKillData/Public/HeroKillDataModule.h`（`17` 行）与 `Private/HeroKillDataModule.cpp`（`13` 行）：模块入口注册。
2. **安全路径解析、整批原子校验与只读快照切换**：
   - `Source/HeroKillData/Public/StaticData/HeroKillGameDataTypes.h`（`99` 行）：定义结构化诊断条目 `FHeroKillDataDiagnostic`（`FilePath` + `EntryId` + `FieldName` + `Reason`）、批次请求 `FHeroKillDataBatchRequest`、牌表展开分布摘要 `FHeroKillDeckDistributionSummary`、不可变只读快照 `FHeroKillGameDataSnapshot` 与加载结果 `FHeroKillDataLoadResult`。
   - `Source/HeroKillData/Public/StaticData/HeroKillGameDataLoader.h`（`40` 行）与 `Private/StaticData/HeroKillGameDataLoader.cpp`（`723` 行）：
     - `FHeroKillGameDataPathResolver`：统一经 `FPaths::ProjectContentDir() / TEXT("GameData")` 解析根目录；`TryResolveSafePath` 拒绝空路径、绝对/盘符/前导斜杠、末尾斜杠、空段、`.`/`..` 目录跳转段，并在折叠规范化后强制校验位于 `NormalizedRoot + "/"` 前缀之内（防止兄弟目录前缀碰撞与路径穿越）；
     - `FHeroKillGameDataLoader::LoadAndValidateBatch`：按批次读取并反序列化规则、卡牌与牌表 JSON，全量校验文件缺失、坏 JSON、不支持的 `formatVersion`、重复 ID、未知效果处理器、非法字段值、牌表悬空卡牌引用、非正份数与总牌数不符，按份数安全展开（带 `int64` 溢出保护）核对总牌量与花色/点数分布，并复用 `HeroKillCore` 静态自检；仅当零诊断错误时生成不可变只读快照。
   - `Source/HeroKillData/Public/StaticData/HeroKillGameDataStore.h`（`33` 行）与 `Private/StaticData/HeroKillGameDataStore.cpp`（`23` 行）：实现原子切换保护——整批全绿才替换 `ActiveSnapshot`，任一失败均完整保留旧版只读快照。
3. **无头自动化回归用例**：
   - `Source/HeroKillTests/Private/HeroKillS04GameDataLoaderTest.cpp`（`325` 行）：新增 `HeroKill.S04.LoadDefaultDemoBatchAndDistribution`、`HeroKill.S04.PathTraversalProtection`、`HeroKill.S04.AtomicValidationNegativesAndSnapshotProtection` 三组用例，验证默认 Step 02 演示集加载及 24 张展开分布，覆盖 8 类越界/非法路径拦截，以及 9 类负例（缺文件、坏 JSON、不支持版本、重号、未知效果 ID、悬空卡牌引用、非法份数、总牌数异常、越界相对路径）的精确定位与旧快照指针/内容零污染。

### 实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 首次完整构建 `Tools\Scripts\BuildEditor.bat`（VS2022 14.38.33145 / MSVC 14.38.33130 / WinSDK 10.0.19041.0）13/13 动作完成（生成 `UnrealEditor-HeroKillData.dll` 与 `UnrealEditor-HeroKillTests.dll`）；补齐单点路径 `.` 逐段校验后增量重编 4/4 动作完成（`5.18s`），**0 错误、0 警告、0 乱码替换字符**，退出码 `0`。
2. **连续两次独立无头自动化测试与配置不变性**：
   - 运行 `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S04_Run1` 与 `AutomationReports\S04_Run2`：两次退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`，两份 `index.json` 发现并全部通过相同 **9 项**用例（`succeeded=9, failed=0, notRun=0, inProcess=0`）：
     - `HeroKill.S01.CoreLoads`
     - `HeroKill.S02.DemoGameDataSchemaAndRefs`
     - `HeroKill.S02.ManifestAndPackagingConfig`
     - `HeroKill.S03.CardAndDeckStaticDefinitions`
     - `HeroKill.S03.RankBoundsAndNoRankIsolation`
     - `HeroKill.S03.SuitColorAndMatching`
     - `HeroKill.S04.AtomicValidationNegativesAndSnapshotProtection`
     - `HeroKill.S04.LoadDefaultDemoBatchAndDistribution`
     - `HeroKill.S04.PathTraversalProtection`
   - 两次运行前后三份 `Config/*.ini` 的 SHA-256 100% 不变。
3. **注释行数与全量临时索引 Git 双检**：
   - 全部新增与修改源文件均配全中文注释，本步最大单文件为 `HeroKillGameDataLoader.cpp`（`723` 行，远低于 `1000` 预警线 / `1500` 硬上限）。
   - `Tools\Scripts\GitDiffCheck.bat` 退出码 `0`，全量拟提交文件临时索引 `git diff --check` 与 `git diff --cached --check` 均为 `0`，真实 `.git/index` 与真实暂存区未变更。

### 送审前复跑

- 对当前工作区运行 `Tools\Scripts\BuildEditor.bat`，UE 5.4.3 的 `HeroKillEditor Win64 Development` 目标已是最新，退出码 `0`。[构建日志](../../../AutomationReports/S04_Handoff_69768827/Build.log)
- 分别使用全新报告目录连续运行两次 `Tools\Scripts\RunHeadlessTests.bat`，每次都通过相同 9 项用例，0 失败、0 漏跑、0 项带警告。两次运行均验证三份项目配置文件的 SHA-256 前后一致。[第一次报告](../../../AutomationReports/S04_Handoff_69768827/Run1/index.json) · [第二次报告](../../../AutomationReports/S04_Handoff_69768827/Run2/index.json)
- 复跑 `Tools\Scripts\GitDiffCheck.bat` 退出 `0`，真实 Git 索引哈希一致，暂存区为空。

### 未验证边界

- 本步实现规则注册表、卡牌与牌表三类 JSON 的整批原子加载与只读快照切换；英雄/技能/主辅印 JSON 加载分别在 Step 09、Step 19、Step 23 接入，本地 `SQLiteCore` 持久化在 Step 26 接入。
