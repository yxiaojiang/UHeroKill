# Step 26 第 1 轮实施与自测记录（归档）

> 本文档完整移出自活动区 `CRDocs/IMPLEMENTATION.md`（仅调整相对路径，未修改任何内容、问题 ID 或证据边界）。基线提交为 `9483ed2`（Step 25 收口）。

## 第 1 轮实施与送审（2026-12-17）

### 代码改动与关键实现说明

1. **插件启用与模块隔离边界**
   - [HeroKill.uproject](../../../HeroKill.uproject)：显式启用引擎内置 `SQLiteCore` 插件；[HeroKillData.Build.cs](../../../Source/HeroKillData/HeroKillData.Build.cs) 在私有依赖中接入 `SQLiteCore`；[HeroKillTests.Build.cs](../../../Source/HeroKillTests/HeroKillTests.Build.cs) 仅在 Editor 测试模块接入 `SQLiteCore` 以模拟第二连接独占锁与高版本篡改场景。`HeroKillCore` 保持零数据库与路径 IO 依赖，且未改动 `HeroKillSkillRegistry.cpp`、`HeroKillSkillExecutor.cpp` 与 `HeroKillEventStack.cpp`。
2. **V1 全表一次建齐与目录管理**
   - 新增 [HeroKillStorageTypes.h](../../../Source/HeroKillData/Public/Storage/HeroKillStorageTypes.h)、[HeroKillStorageService.h](../../../Source/HeroKillData/Public/Storage/HeroKillStorageService.h)、[HeroKillStorageInternal.h](../../../Source/HeroKillData/Private/Storage/HeroKillStorageInternal.h)、[HeroKillStorageSchema.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp) 与 [HeroKillStorageService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp)。
   - 默认根目录解析 `%LOCALAPPDATA%\HeroKill\`（支持通过 `FHeroKillStorageOptions::StorageRootDir` 注入隔离测试目录），自动创建主目录、`Logs\` 与 `Backups\`，管理 `player.db`、`Logs\storage.log` 与 `Backups\player_consistent.db`。
   - `InitializeV1SchemaAndSeed` 在单一 `BEGIN IMMEDIATE ... COMMIT` 事务内一次性建立全部 10 张 V1 表并播种 `SchemaVersions (Version = 1)` 与默认档案 `PlayerProfiles ('default')`：`SchemaVersions`、`PlayerProfiles`、`GameSettings`、`HeroLoadouts`、`LoadoutSeals`（同时声明 `UNIQUE (LoadoutId, SlotIndex)` 与 `UNIQUE (LoadoutId, SlotCategory, CategorySlotIndex)`，以 `SupportSlotIndexOffset = 100000` 统一编码主/辅零基槽位防止主槽 0 与辅槽 0 冲突）、`CustomDecks`、`CustomDeckCards`、`BattleRecords`（`BattleId` 主键唯一）、`BattleActions`（`UNIQUE (BattleId, ActionSeq)`）、`SkillStatistics`。
3. **L2 存储异常防护、锁重试与备份恢复**
   - **不可写/目录冲突拦截**：缺目录自动创建；若目录路径被普通文件占用、无写权限或 `player.db` 为只读，返回 `DirectoryCreateFailed` / `PathNotWritable` 携带具体路径与中文原因，严禁伪报成功，且调用方内存中的未保存编辑结构保持原样。
   - **UE 5.4.3 默认 HAL VFS 锁重试与事务回滚**：经检查 UE 5.4.3 默认 `bCompileCustomSQLitePlatform = true` 下 `SQLiteCore` 对可写库持有独占 OS 写句柄（且 `FSQLitePreparedStatement::Execute` 会掩盖 `Busy`）。`HeroKillStorageService` 采用按操作短连接 `FScopedSqliteDb` + 写锁探测与指数退避重试 `OpenDatabaseWithLockRetry` + 直接检查 `Step()` 的 `StepStatementWithRetry`，在第二连接短时持锁后退避重试成功，持续持锁退避耗尽时干净回滚并保留旧方案可读。
   - **一致性备份与损坏自愈**：建表与保存提交后经 `VACUUM INTO` + `InspectDatabaseFile`（校验 `>= 100` 字节、16 字节 `SQLite format 3\0` 魔数头、`PRAGMA quick_check`、版本与十表完备性）生成原子备份；迁移前另存 `player_premigrate_v*` 备份。启动发现主库截断或损坏时，将原坏库移至 `Logs\player.corrupt_<timestamp>.db` 保留现场，逐个校验 `Backups\` 有效副本恢复至主库；无有效备份时返回 `DatabaseCorruptNoBackup` 提示另建新档案（提供显式 `ResetAndCreateFreshDatabase`）；发现高于当前版本 `SchemaVersions` 时返回 `IncompatibleHigherVersion` 并拒绝任何写入或自动降级。
4. **已存配装重校验与全量配装回归**
   - 新增 [HeroKillLoadoutValidator.h](../../../Source/HeroKillData/Public/Storage/HeroKillLoadoutValidator.h) 与 [HeroKillLoadoutValidator.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp)：读取已存配装对照当前 `FHeroKillGameDataSnapshot` 重验英雄存在/启用、槽位容量、印存在/启用/类别、适用英雄限制、等级合法性、互斥组与同名策略冲突，精确定位失效槽位并原样保留原配装供修复；结构合法时复用 `FHeroKillBattle::GetSealBindingDiagnostics` 产出孤儿辅印 `Inactive: TargetSkillMissing` 诊断。
   - 新增 [HeroKillS26StorageAndRecoveryTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp) 与 [HeroKillS26LoadoutValidationAndManifestTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp) 共 5 项用例。

### 五项硬门禁自测（第 1 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 全部新增与修改源码、构建脚本及测试文件均使用全中文注释，标明职责、依赖与生命周期边界。 |
| 单文件行数 | 扫描 `Source/` 与 `Tools/` 共 155 个手写文件，最长 992 行（`HeroKillS19ARegressionTest.cpp`），Step 26 新增 `HeroKillStorageService.cpp` 812 行、`HeroKillStorageSchema.cpp` 651 行、`HeroKillLoadoutValidator.cpp` 296 行、`HeroKillS26StorageAndRecoveryTest.cpp` 395 行、`HeroKillS26LoadoutValidationAndManifestTest.cpp` 354 行；达到 1000/1500 行均为 0。 |
| UE 编译 | `Tools\Scripts\BuildEditor.bat` 退出码 `0`（UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0），`HeroKillData` 与 `HeroKillTests` 增量编译重链通过，零错误、零警告。 |
| 全量无头测试 | `Tools\Scripts\RunHeadlessTests.bat` 退出码 `0`，**135/135** 全部通过（`0` 失败、`0` 警告、`0` 漏跑、`0` 进行中），保留 Step 25 基线 130 项并新增 5 项 `HeroKill.S26.*`（含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`），且实测 `%LOCALAPPDATA%\HeroKill\` 目录不存在（零污染）。[第 1 轮送审测试报告](../../../AutomationReports/Run_20261217_131006_6cbe9d/index.json) |
| Git 检查 | 工作区 `git diff --check` 与暂存区 `git diff --cached --check` 退出码均为 `0`。 |

### 验证边界

- 当前无头测试基于 Windows Editor 下的 `Saved\TempS26Tests` / `Saved\TempS26LoadoutTests` 隔离临时目录；尚未接入 Step 27～31 桌面 UI 页面、Step 33 人机历史落库回查、Step 34 正式内容清单 100% 放行及 Step 35～36 干净机独立发布包演练。
