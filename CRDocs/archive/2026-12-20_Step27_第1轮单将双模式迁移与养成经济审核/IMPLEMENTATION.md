# Step 27 第 1 轮实施与送审记录（归档副本）

> 本文件完整移自 `CRDocs/IMPLEMENTATION.md` 第 1 轮段落，仅将相对路径调整为归档目录层级，正文结论与证据保持原貌。

## 第 1 轮实施与送审（2026-12-20｜Review Tier `L2`）

### 实际改动清单

1. **Core 静态模型与单将双模式配装统一校验**
   - [HeroKillHeroDefinition.h](../../../Source/HeroKillCore/Public/Heroes/HeroKillHeroDefinition.h) / [HeroKillHeroDefinition.cpp](../../../Source/HeroKillCore/Private/Heroes/HeroKillHeroDefinition.cpp)：新增 `EHeroKillGender`（`Unspecified / Male / Female`）及 `GetOfficialSealSlotsForStar`（1～5 星依次 `0/0, 0/1, 1/1, 1/2, 2/2`）。
   - [HeroKillSealDefinition.h](../../../Source/HeroKillCore/Public/Seals/HeroKillSealDefinition.h) / [HeroKillSealDefinition.cpp](../../../Source/HeroKillCore/Private/Seals/HeroKillSealDefinition.cpp)：主印增补 `Star (1..5)` 与 `bInnateExclusive`；辅印增补 `Star (1..5)`、`SupportGroupId` 与 `ComputeOfficialProbabilityBp`（`BaseBp(500/1000/1500/2000/3000) + (Level - 1) * 100`）。
   - [HeroKillSingleHeroLoadout.h](../../../Source/HeroKillCore/Public/Seals/HeroKillSingleHeroLoadout.h) / [HeroKillSingleHeroLoadout.cpp](../../../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp)：纯 C++ 单将双模式校验入口（不构造虚构双人局）。正式模式校验星级槽位、等级 1～50、辅印不超英雄等级、主印固定星级禁专属/禁重自带技能/禁重复、辅印跨星级禁同种叠装及独立辅印无主印激活；演示模式保留旧品质等级表、`DuplicatePolicy`、允许的同印双槽与 `Inactive: TargetSkillMissing` 孤儿诊断。
2. **Data 静态配表加载与校验器复用**
   - [HeroKillHeroJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillHeroJson.cpp) 与 [HeroKillSealJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp)：兼容解析可选 `gender`、`star`、`bInnateExclusive`、`supportGroupId`。
   - [HeroKillProgressionConfig.h](../../../Source/HeroKillData/Public/StaticData/HeroKillProgressionConfig.h) / [HeroKillProgressionJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp)：定义并原子校验君/臣/民 9 种升星材料、`2～35` 金币 / `36～50` 元宝升级表、1～5 星拆印元宝费、商店直购价（1～3 星金币 / 4～5 星元宝）与战力差奖励档位。
   - [HeroKillLoadoutValidator.h](../../../Source/HeroKillData/Public/Storage/HeroKillLoadoutValidator.h) / [HeroKillLoadoutValidator.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp)：移除虚构双人局构造逻辑，直接复用 Core 的 `FHeroKillSingleHeroLoadoutValidator`，新增 `ValidateSingleHero`。
3. **单一版本真值源（V2）与纯 V1→V2 分版本迁移恢复**
   - [HeroKillStorageService.h](../../../Source/HeroKillData/Public/Storage/HeroKillStorageService.h) / [HeroKillStorageTypes.h](../../../Source/HeroKillData/Public/Storage/HeroKillStorageTypes.h) / [HeroKillStorageInternal.h](../../../Source/HeroKillData/Private/Storage/HeroKillStorageInternal.h)：统一 `CurrentSchemaVersion = FHeroKillStorageService::SupportedSchemaVersion (2)`，新增 `QueryNextBattleId()` 与 `GetExpectedTablesForVersion(int32)`。
   - [HeroKillStorageSchema.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp) / [HeroKillStorageRecovery.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) / [HeroKillStorageProgression.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageProgression.cpp)：建齐 V2 扩展列与 6 张新表（`HeroRoster`、`MaterialInventory`、`SealInventory`、`HeroEquippedSeals` 含 `SealInstanceId UNIQUE`、`RoomPresets`、`BattleParticipants`），纯 V1→V2 迁移只读保留 V1 十表/设置/旧战绩、不臆造发印、`StarterGrantApplied` 保证首次福利单次幂等。
4. **养成经济、商店、B30 调试与 `BattleId` 幂等结算（按职责拆为两文件）**
   - [HeroKillProgressionService.h](../../../Source/HeroKillData/Public/Storage/HeroKillProgressionService.h) / [HeroKillProgressionService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp)（702 行）：钱包/档案/背包查询、英雄与辅印双货币升级、升星、唯一印实例装卸（正常模式扣元宝拆印费，失败回滚）、商店直购与 AI 虚拟配装校验。
   - [HeroKillBattleSettlement.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp)（377 行）：B30 免费调试操作（降星降级自动免费卸越界/超等级辅印、二次确认重置）与 `SettleAndRecordBattleOutcome` 单 `BEGIN IMMEDIATE` 事务幂等终局结算。
5. **动态化 S26 断言与新增 S27 回归**
   - [HeroKillS26StorageAndRecoveryTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp) / [HeroKillS26StorageEdgeAndFaultTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp)：将高版本测试与断言动态改为 `SupportedSchemaVersion` / `SupportedSchemaVersion + 1`。
   - [HeroKillS27ProgressionAndMigrationTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp)：新增 3 项正式回归：`HeroKill.S27.Loadout.DualModeSingleHeroConsistency`、`HeroKill.S27.Migration.PureV1ToV2AndV3Guard`（独立纯 V1 十表建库夹具）、`HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement`。

### 五项硬门禁自测（第 1 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮新增与修改的头文件、实现及测试文件注释均为中文，写明职责、依赖与生命周期边界。 |
| 单文件行数 | 按 UTF-8 行数扫描 `Source/`、`Tools/` 共 **168** 个手写文件，**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行；本轮拆分后 `HeroKillProgressionService.cpp` 702 行、`HeroKillBattleSettlement.cpp` 377 行。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**143/143** 全部通过（0 失败、0 警告、0 漏跑、0 进行中），含 10 项 S26、3 项 S27 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 运行前后不存在。[最终报告](../../../AutomationReports/Run_20261220_221755_4e5dc8/index.json) |
| Git 检查 | `git diff --check` 退出 0（存在既有 LF/CRLF 转换提示）；未跟踪清单无构建脏产物。 |

> 备注：拆分后首次无头复跑时 142 项通过，既有 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 遇偶发 Windows 10053 连接中止；未改动面板代码直接完整复跑后 **143/143** 全部通过。

### 验证边界与停审

- 仅在本机 Windows Editor 无头环境与 `Saved/TempS27Tests` 隔离目录验证；未接入 UI、未进入 Step 28。等待独立 L2 审核者复审。
