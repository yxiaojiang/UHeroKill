# Step 27 实施与自测记录（IMPLEMENTATION）

> 基线提交为 `40f2876`（Step 26 收口）。Step 27 第 3 轮已完整归档至 [第 3 轮归档](../2026-12-20_Step27_第3轮跨作用域绑定完整配表与只读保护审核/INDEX.md)；第 2 轮已完整归档至 [第 2 轮归档](../2026-12-20_Step27_第2轮单将诊断严格配表与模拟隔离审核/INDEX.md)；第 1 轮已完整归档至 [第 1 轮归档](../2026-12-20_Step27_第1轮单将双模式迁移与养成经济审核/INDEX.md)；Step 26 第 4～6 轮审核记录已归档至 [第 4～6 轮归档](../2026-12-20_Step26_第4至6轮整改与终审通过审核/INDEX.md)。

## 第 5 轮整改与第 6 轮送审（2026-12-21｜Review Tier `L2`）

### 逐项整改说明与证据（仅闭合 `S27-R1-05`；保留已核销 `01`、`02`、`03`、`04`、`06`）

- **`S27-R1-05`（双人非模拟结算强制完整双席声明、一一对应参与者与对立阵营核验）**：
  - [HeroKillBattleSettlement.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp)：
    - `SettleAndRecordBattleOutcome` 对当前双人非模拟结算（`!Request.bIsSimulation`）在进入写事务前强制核验：
      1. `Seat0HeroId` 与 `Seat1HeroId` 均非空；
      2. `Participants` 恰好包含 2 名参与者，座位号严格覆盖 `0` 与 `1`（拒绝缺敌席、多出或越界座位号）；
      3. 参与者 `0`/`1` 的 `HeroId` 分别与声明的 `Seat0HeroId`/`Seat1HeroId` 严格一致；
      4. 双方去首尾空白后的 `Faction` 均非空且相互对立（忽略大小写判重，拒绝双方同属我方）；
      5. 唯一真人（`HumanCount == 1`），`Victory` 须真人席位获胜，`Defeat` 须明确指定非真人（敌方）获胜席位，`Draw*` 须 `WinnerSeat < 0`；
      6. `RewardHeroShards > 0` 时增加 `HumanPart != nullptr` 防护并按去空白阵营核对奖励英雄归属。
    - 上述任一校验失败均直接返回 `EHeroKillStorageErrorCode::InvalidInput`，不打开写事务、不写主库或备份、不占用 `BattleId`。
    - 保留 `bIsSimulation` 提前隔离逻辑与主库提交但备份失败后的同 `BattleId` 幂等重试刷新备份语义；未提前实现 Step 28 多人模式。
  - [HeroKillS27EconomyAndSettlementTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS27EconomyAndSettlementTest.cpp)（`HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement`）：
    - 新增第三部分独立隔离库 `SettlementR5`（初始金币严格为 500），将第 5 轮两项独立反例及声明不匹配负例纳入正式回归：
      - `BattleId=501`：使用 `ComputeDeterministicBattleReward(501, 777, 0, "HERO_S27_A", ...)` 后仅删除敌方座位 `1` 参与者，断言返回 `InvalidInput` 且不发奖、不占局号；
      - `BattleId=502`：两席均登记为 `我方` 且存活、赢家设为电脑座位 `1`，断言返回 `InvalidInput` 且不发奖、不占局号；
      - `BattleId=503`：声明 `Seat1HeroId` 与参与者 `1` 的 `HeroId` 不一致，断言返回 `InvalidInput`；
      - 全部拒收后逐项断言战绩四表（`BattleRecords`/`BattleParticipants`/`BattleActions`/`SkillStatistics`）均为 0 行，钱包、双将元神、材料、印库存及主库/备份原始字节零变化；
      - 分别以修正后的完整合法请求重提交 `BattleId=501` 与 `BattleId=502`，断言首次提交 `bSuccess && bPrimaryCommitted && bRewardsApplied && !bAlreadySettled` 且精确发放一次奖励（501 校验金/银/元神/材料/掉印全量增量，502 校验金币精确增量）；紧接着各重复回调一次，断言 `bSuccess && bAlreadySettled && !bRewardsApplied` 且零重复发奖。
- **已核销项保持不变**：未修改 `S27-R1-01`、`02`、`03`、`04`、`06` 相关业务代码与回归用例。

### 五项硬门禁自测（第 6 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮仅修改 `HeroKillBattleSettlement.cpp` 与 `HeroKillS27EconomyAndSettlementTest.cpp`，新增与修改正文注释均为中文（原有 `// 1. BattleRecords` 等四行表名标记保持不变）。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 手写文件（`.h/.cpp/.cs/.py/.bat/.html/.ps1`，排除 `__pycache__` 与外部未跟踪 `Tools/bundle.py`）共 **172** 个，**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；本轮改动文件 `HeroKillBattleSettlement.cpp` 786 行、`HeroKillS27EconomyAndSettlementTest.cpp` 550 行。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（7/7 动作，6.14 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**143/143** 全部通过（0 失败、0 警告、0 漏跑、0 进行中），含 10 项 S26、3 项 S27 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 运行前后均不存在。[第 6 轮送审报告](../../../AutomationReports/Run_20261221_093042_c40037/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（仅原有 LF/CRLF 提示）；两份修改源码尾随空白为 0；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 验证边界与停审

- 仅在本机 Windows Editor 无头环境与 `Saved/TempS27Tests` / `Saved/TempS26EdgeTests` 隔离目录验证；仅整改 `S27-R1-05`，未接入 UI、未提交验收、未进入 Step 28。待第 6 轮 L2 独立复审。

---

## 第 4 轮整改与第 5 轮送审（2026-12-21｜Review Tier `L2`）

### 逐项整改说明与证据（仅闭合 `S27-R1-02`、`05` 与 `06` 回归转正；保留已核销 `01`、`03`、`04`）

- **`S27-R1-02`（严格配表发布强制依赖真实主/辅印静态定义表）**：
  - [HeroKillProgressionConfig.h](../../../Source/HeroKillData/Public/StaticData/HeroKillProgressionConfig.h) / [HeroKillProgressionJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp)：`LoadFromJsonString` 入口强制要求 `OptionalMainSeals != nullptr && OptionalSupportSeals != nullptr`；缺少任一定义表时立即输出诊断并返回 `false`，严禁以未验证商品或掉印候选替换已验证的旧配置。同步更新头文件契约注释。
  - [HeroKillS27ProgressionAndMigrationTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp)（`HeroKill.S27.Migration.PureV1ToV2AndV3Guard`）：将第 4 轮 `ReviewS27R4.ConfigReference` 反例转为正式回归——以缺定义表重载含 `UNKNOWN_SEAL` 商品与候选的 JSON（以及合法 JSON 缺定义表），均拒载且完整保留 `bSealDefinitionsVerified == true`、旧合法商品 `MSEAL_B` 及旧掉印目录 `MSEAL_B`。
- **`S27-R1-05`（非模拟结算强制完整参与者与唯一真人获胜授权）**：
  - [HeroKillBattleSettlement.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp)：`SettleAndRecordBattleOutcome` 对所有非模拟结算（无论奖励是金币、元宝、元神、材料还是掉印）均强制要求非空有效 `Participants`、严格唯一真人席位（`HumanCount == 1`）以及赢家与真人阵营对应；缺参与者、全电脑伪真人胜利与双真人模糊身份一律返回 `InvalidInput` 且零写盘。
  - [HeroKillS27EconomyAndSettlementTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS27EconomyAndSettlementTest.cpp)（`HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement`）：将第 4 轮 `ReviewS27R4.SettlementIdentity` 两条反例及双真人负例转为正式回归，断言三类非法请求均返回 `InvalidInput`，且主库字节、备份字节、战绩数（`0`）与钱包零变更；紧接着同局号 `BattleId=100` 以有效真人胜利请求正常结算成功。
- **`S27-R1-06`（V2 必需表缺失拒收回归转正；未修改迁移保护业务代码）**：
  - [HeroKillS27ProgressionAndMigrationTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp)：将已独立验证通过的 `V2MissingTable` 探针转为正式回归——在新建 V2 隔离库删除唯一最新备份并移除必需表 `BattleParticipants`，重开 `OpenOrInitialize` 明确拒收并返回 `DatabaseCorruptNoBackup`。
- **已核销项保持不变**：`S27-R1-01`（四入口一致、独立辅印实触发与跨作用域诊断）、`S27-R1-03`（权威阵营与经济事务）、`S27-R1-04`（模拟局字节隔离）及 `06` 其余已通过迁移/只读/V3 字节保护全部保留。

### 五项硬门禁自测（第 5 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮修改源码与测试注释均为中文，入口约束与失败边界说明清晰。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **171** 个手写文件（不含外部未跟踪 `Tools/bundle.py`），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（10/10 动作，33.08 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**143/143** 全部通过（0 失败、0 警告、0 漏跑、0 进行中），含 10 项 S26、3 项 S27 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 运行前后均不存在。[第 5 轮送审报告](../../../AutomationReports/Run_20261221_091221_dd5fdf/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（仅原有 LF/CRLF 提示）；未触碰外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md`。 |

### 验证边界与停审

- 仅在本机 Windows Editor 无头环境与 `Saved/TempS27Tests` / `Saved/TempS26EdgeTests` 隔离目录验证；未修改范围外业务代码、未接入 UI、未提交验收、未进入 Step 28。待第 5 轮 L2 独立复审。

---

## 第 3 轮整改与第 4 轮送审（2026-12-20｜Review Tier `L2`）

### 逐项整改说明与证据（`S27-R1-01`、`02`、`03`、`05`、`06`；保留已核销 `S27-R1-04`）

- **`S27-R1-01`（跨作用域绑定上下文依赖诊断、四入口一致性与正式独立辅印实触发）**：
  - [HeroKillSingleHeroLoadout.cpp](../../../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp)：`Global` 作用域改为先核验单将自身在位来源，不再遍历全局静态表直接计作 Active；当 `Global`/`Target` 缺少实际来源或目标上下文时，分别输出 `Inactive: GlobalSourceContextRequired` / `Inactive: TargetContextRequired`（静态定义缺失或禁用仍输出 `Inactive: TargetSkillMissing`）。保留共用数值参数消费规则。
  - [HeroKillS27ProgressionAndMigrationTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp)（`HeroKill.S27.Loadout.DualModeSingleHeroConsistency`）：补齐同夹具四入口正反例（Core 预览、AI、Data 校验、Data 持久化写入 `EquipSealToHero` 与 `Battle::TryStart`）；新增无主印正式五星十级独立辅印（`SSEAL_OFFICIAL_ACT`）实触发断言 `FinalThreshold == 4900`（`1000 + 3900`）、锁定修正日志含 `MOD_OFF_ACT_PROB` 且额外摸 1 牌；纳入第 3 轮 `Global` 无来源、`Global` 有本将主印来源、`Target` 无目标上下文与静态缺失四组断言，保留演示同印双槽、孤儿与 `UnsupportedNumericParam` 回归。
- **`S27-R1-02`（完整 12 配方、B440 精确元神成本、兼容单材料阵营一致性与掉印候选校验）**：
  - [HeroKillProgressionConfig.h](../../../Source/HeroKillData/Public/StaticData/HeroKillProgressionConfig.h) / [HeroKillProgressionJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp)：统一复用 `FHeroKillPreFixedSealDrop`；新增 `DropSealCatalogById` 与 `bSealDefinitionsVerified`（仅在同时传入真实主/辅印静态定义表且整批通过时置 `true`）。升星规则禁止空阵营通配、强制 `requiredHeroShards` 严格等于 B440 梯度 `20 / 50 / 120 / 250`、强制 `君/臣/民 × 1→2..4→5` 共 12 条完整配方齐全、数组与兼容单材料分支共用阵营归属/重复/正数校验并禁止混用；商店校验禁用状态与星级严格一致；奖励档位校验材料数量一致性并解析校验 `candidateDropSealIds`（空数组表示显式无掉印，拒绝重复/禁用/原生专属/未知候选）。`OutDiagnostics` 改为按入口计数判断。
  - 回归证据：`HeroKill.S27.Migration.PureV1ToV2AndV3Guard` 新增完整有效 JSON 正例与 7 项单变量拒载负例（缺 `民 4→5` 配方、错元神 `1≠20`、重复材料、错阵营材料数组、兼容单材料错阵营、未知掉印候选、原生专属掉印候选），逐项验证旧配置保持 12 条配方与 9 种材料。
- **`S27-R1-03`（英雄真实静态阵营、禁用/未校验印拦截、查询失败闭合与影响行数核验）**：
  - [HeroKillStorageInternal.h](../../../Source/HeroKillData/Private/Storage/HeroKillStorageInternal.h) / [HeroKillStorageProgression.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageProgression.cpp)：新增 `QueryLastChangeCountInTx`（`SELECT changes();`）。
  - [HeroKillProgressionService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp)：`UpgradeHeroStar` 强制读取绑定 `StaticSnapshot` 的英雄真实启用阵营为权威来源（拒绝空快照、禁用英雄、错阵营参数及跨阵营材料）；`InsertSealInstanceInTx` 快照分支拒绝禁用/原生专属/星级不符，无快照分支仅放行 `bSealDefinitionsVerified == true` 的已校验配表；`PurchaseSealFromShop` 显式拒绝未知 `ItemType`；`UpgradeSupportSealLevel`、`EquipSealToHero`、`DetachSealFromHero`、`GetMaterialQuantity`、`SpendCurrencyInTx`、`UpgradeHeroLevel` 与 `InsertSealInstanceInTx` 全部补齐查询失败闭合与 `changes() == 1` 核验。
  - [HeroKillS27EconomyAndSettlementTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS27EconomyAndSettlementTest.cpp)：新增真实 4 星辅印 `SSEAL_FOUR_STAR` 商店直购（元宝扣 50）、余额不足拒升、第 3 轮错阵营升星反例（星级/元神/材料/金币零变更）、禁用印拦截、辅印 34→35 金币 / 35→36 元宝与不超持有者等级、替换扣费后写入失败触发器回滚（元宝未扣且原主印仍在槽 0）、B30 免费降级卸 36 级超等级辅印、B30 二次确认重置及关闭重启回读。
- **`S27-R1-04`（保持 `RESOLVED`）**：模拟局仍在真实写事务前隔离返回；补齐模拟局前后主库与备份原始字节零变化断言。
- **`S27-R1-05`（JSON 预固定掉印解析、赢家/真人身份/元神英雄校验与全量结算证据）**：
  - [HeroKillBattleSettlement.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp)：`DebugSetHeroStarAndLevel` 与 `DebugGrantCurrency` 补齐查询闭合与 `changes() == 1`，`DebugGrantMaterial` 校验材料存在；`SettleAndRecordBattleOutcome` 校验平局 `WinnerSeat < 0`、真人胜利 `WinnerSeat >= 0`、参与者座位/启用英雄、赢家与真人阵营对齐、元神奖励英雄合法性及存在性（无快照时禁凭空创建未知英雄行）、掉印枚举与定义一致、写入确定性 `RewardSummaryJson` 并核验钱包更新行数；`ComputeDeterministicBattleReward` 从 `DropSealCatalogById`（回退 `ShopPricesByItemId`）解析预固定掉印，非空候选无定义时显式报错、空候选显式 0 掉印。
  - 回归证据：`HeroKill.S27.Migration.PureV1ToV2AndV3Guard` 验证 JSON 单候选 `MSEAL_B` 产出 1 枚一致掉印及显式空候选产出 0 枚；`HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement` 真实填充参与者/行动/统计，验证 `UNKNOWN_HERO`、敌方赢家 Victory、带赢家平局、负奖励、`UNKNOWN_SEAL` 拒绝，验证第 2 枚掉印失败后四表及钱包/元神/材料/印库存全零变更，新增真实文件句柄占用导致主库提交但备份失败、释放后同 `BattleId` 幂等重试刷新备份且零重复发奖，保留三类零奖局全资产零变动与模拟局隔离。
- **`S27-R1-06`（受保护迁移只读标记、旧牌组回读与统一纯 V1 十表夹具）**：
  - [HeroKillStorageService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp)：`SaveSetting` 大小写不敏感并去空白拦截保留键 `LegacyV1ReadOnly`（返回 `InvalidInput`）。
  - [HeroKillStorageProgression.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageProgression.cpp) / [HeroKillStorageLoadouts.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageLoadouts.cpp)：迁移检测 `HeroLoadouts` 或 `CustomDecks` 非空时同步写入 `GameSettings.LegacyV1ReadOnly='1'` 与 `SchemaVersions.Description` 中的 `[legacy_readonly=1]` 审计标记；新增失败闭合助手 `IsLegacyV1ReadOnlyInTx` 供 `SaveLoadout` / `DeleteLoadout` 共用，拦截覆写、新增与删除。
  - [HeroKillPureV1TestFixture.h](../../../Source/HeroKillTests/Private/HeroKillPureV1TestFixture.h)：统一提供纯 V1 十表建库与 `VerifyPureV1Structure`（双元数据 `user_version` + `SchemaVersions`、精确十表、无 V2 新表或扩展列）。
  - [HeroKillS26StorageEdgeAndFaultTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp)：三处旧版本构造（`PreMigrateV0`、`MixedHighAndPreMigrate`、`LatestBackupUnavailable`）全部替换为纯 V1 十表夹具并核验源库及迁移前快照结构。
  - `HeroKill.S27.Migration.PureV1ToV2AndV3Guard`：核验源库双元数据及纯十表无 V2 列，回读旧 `LoadoutSeals` 与 `CustomDecks`/`CustomDeckCards`，验证公开 `SaveSetting("LegacyV1ReadOnly"/"legacyv1readonly","0")` 均被拒且 `DeleteLoadout`/`SaveLoadout` 均拦截；迁移失败后复核原库双元数据、纯十表及全部历史设置/方案/牌组/战绩完好；保留启动/在途 V3 主备原始字节不变验证。

### 五项硬门禁自测（第 4 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮新增与修改源码注释均为中文，职责、事务与只读保护边界说明清晰。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **171** 个手写文件（不含外部未跟踪 `Tools/bundle.py`），**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；`HeroKillS26StorageEdgeAndFaultTest.cpp` 943 行、`HeroKillProgressionService.cpp` 933 行。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（20/20 动作，25.54 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**143/143** 全部通过（0 失败、0 警告、0 漏跑、0 进行中），含 10 项 S26、3 项 S27 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 运行前后均不存在。[第 4 轮送审报告](../../../AutomationReports/Run_20261220_231723_7bc4a1/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（存在既有 LF/CRLF 提示）；新增未跟踪源码文件尾随空白为 0；外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 未触碰。 |

### 验证边界与停审

- 仅在本机 Windows Editor 无头环境、`Saved/TempS27Tests` 与 `Saved/TempS26EdgeTests` 隔离目录验证；未修改范围外业务代码、未接入 UI、未提交验收、未进入 Step 28。待第 4 轮 L2 独立复审。

---

> 第 3 轮实施与送审记录已完整归档至 [第 3 轮归档](../2026-12-20_Step27_第3轮跨作用域绑定完整配表与只读保护审核/IMPLEMENTATION.md)。
>
> 第 2 轮实施与送审记录已完整归档至 [第 2 轮归档](../2026-12-20_Step27_第2轮单将诊断严格配表与模拟隔离审核/IMPLEMENTATION.md)。
>
> 第 1 轮实施与送审记录已完整归档至 [第 1 轮归档](../2026-12-20_Step27_第1轮单将双模式迁移与养成经济审核/IMPLEMENTATION.md)。
