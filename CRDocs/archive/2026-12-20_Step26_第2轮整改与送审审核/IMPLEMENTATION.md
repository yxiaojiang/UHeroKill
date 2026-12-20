# Step 26 第 2 轮实施与自测记录（归档）

> 本文档完整移出自活动区 `CRDocs/IMPLEMENTATION.md`（仅调整相对路径，未修改任何内容、问题 ID 或证据边界）。基线提交为 `9483ed2`（Step 25 收口）。

## 第 1 轮整改与第 2 轮送审（2026-12-17）

### 逐项整改说明与证据（对应 `REVIEW.md` `S26-R1-01`～`S26-R1-05`）

- **`S26-R1-01`（在途高版本写保护：同一写事务内复核实际库版本）**：
  - [HeroKillStorageService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp) 的 `RunWriteTransactionWithConnection` 与 `CreateVerifiedBackup`、[HeroKillStorageSchema.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp) 的 `InitializeV1SchemaAndSeed` 均在拿到写锁后的同一 `BEGIN IMMEDIATE` 事务（及备份连接）内调用 `QuerySchemaVersionInConnection` 查询 `SchemaVersions` 与 `PRAGMA user_version` 实际最大版本；一旦 `ActualVersion > CurrentSchemaVersion` 立即回滚并返回 `IncompatibleHigherVersion`，绝不修改表行、版本或备份。
  - 回归证据：`HeroKill.S26.Storage.ActiveClientHigherVersionAndResetGuards`（[HeroKillS26StorageEdgeAndFaultTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp)）覆盖已初始化 V1 服务在第二连接升版后依次调用 `SaveSetting`、`SaveLoadout`、`DeleteLoadout`、`CreateVerifiedBackup`，断言 4 项全部返回 `IncompatibleHigherVersion` 且库内数据、版本及备份字节完全未变。
- **`S26-R1-02`（无备份坏库跨重启状态保留与安全重置）**：
  - [HeroKillStorageRecovery.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) 新增 `Logs\recovery_pending.marker` 跨重启状态标记；无有效备份时落盘保存坏库现场路径，`OpenOrInitialize` 在主库不存在且标记存在时绝不静默新建空 V1 库（仅当出现有效备份时才尝试恢复并清标，否则继续阻断并报 `DatabaseCorruptNoBackup`）。
  - [HeroKillStorageService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp) 的 `ResetAndCreateFreshDatabase` 先校验旧主库/旧备份是否可归档（`CheckFileMoveable` + 校验 `IFileManager::Move` 返回值），归档失败立即中止重置，保留原主库、备份与标记。
  - 回归证据：`HeroKill.S26.Storage.ActiveClientHigherVersionAndResetGuards` 覆盖连续重启普通启动仍阻断、归档受阻停止重置且保留备份与标记、解除后显式重置成功。
- **`S26-R1-03`（设置与删除一致性备份及 `ReplaceFileW` 原子保留旧备份）**：
  - `SaveLoadout`、`DeleteLoadout` 与 `SaveSetting` 统一启用提交后刷新一致性备份；[HeroKillStorageTypes.h](../../../Source/HeroKillData/Public/Storage/HeroKillStorageTypes.h) 的 `FHeroKillStorageResult` 新增 `bPrimaryCommitted`、`bBackupSucceeded` 与 `BackupErrorMessage`，明确区分“主库事务已提交”与“备份发布失败”。
  - [HeroKillStorageRecovery.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) 的 `CreateVerifiedConsistencyBackup` 在已存在目标备份时于 Windows 使用 `::ReplaceFileW(..., REPLACEFILE_WRITE_THROUGH, ...)` 原子替换（非 Windows 先保留 `.prev` 再移动），任何发布失败均完整保留上一份有效备份。
  - 回归证据：`HeroKill.S26.Storage.BackupConsistencyAndMidTxRollback` 覆盖“保存→删除→设置后坏库恢复”验证设置保留且已删配装不复活，以及目标备份只读时 `bPrimaryCommitted=true`、`bBackupSucceeded=false` 且旧备份依然完整可读。
- **`S26-R1-04`（只读/写访问分流、锁/ACL/I/O/确认损坏分类与事务中途回滚）**：
  - [HeroKillStorageRecovery.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) 的 `ProbeFileForMode` 对 `ReadOnly` 查询先走 `OpenRead`；按 Win32 错误码将 `ERROR_SHARING_VIOLATION`/`ERROR_LOCK_VIOLATION` 分类为 `Locked`，将 `ERROR_ACCESS_DENIED`/`ERROR_WRITE_PROTECT` 分类为 `AccessDenied`，其余分类为 `IoFailure`。`InspectDatabaseFile` 返回 `EHeroKillInspectStatus`（7 态精确分流），仅 `ConfirmedCorrupt` 才允许搬移坏库与恢复。
  - 回归证据：`HeroKill.S26.Storage.LockAclAndCorruptClassification` 覆盖只读属性可查询/写拒、Windows 写拒绝 ACL 下读写及启动不误报 `LockConflict` 且不搬移主库、持锁期间启动报 `LockConflict` 且不搬移主库；`HeroKill.S26.Storage.BackupConsistencyAndMidTxRollback` 覆盖已更新 `HeroLoadouts` 并清空 `LoadoutSeals` 后第二条槽位冲突，断言主记录名称/英雄与全部 3 个旧槽位完整回滚。
- **`S26-R1-05`（`SkillStatistics` 主键纳入 `SkillLevel` 维度）**：
  - [HeroKillStorageSchema.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp) 将 `SkillStatistics` 主键更新为 `PRIMARY KEY (BattleId, SourceKey, SkillLevel, EvalUnit, FinalThresholdBp)`。
  - 回归证据：`HeroKill.S26.Storage.SchemaRestartAndConstraints`（[HeroKillS26StorageAndRecoveryTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp)）实测同对局/同来源/同阈值下 `SkillLevel=1` 与 `SkillLevel=2` 可同时写入，完整五元主键重复时被拒。
- **单文件行数职责拆分（SRP）**：为防止存储主文件触及 1000 行预警线，将原 `HeroKillStorageService.cpp` 与 `HeroKillStorageSchema.cpp` 清晰拆分为 [HeroKillStorageSchema.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp)（375 行）、[HeroKillStorageRecovery.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp)（600 行）、[HeroKillStorageService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp)（759 行）与 [HeroKillStorageLoadouts.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageLoadouts.cpp)（271 行）。

### 五项硬门禁自测（第 2 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 全部新增与重构存储代码及测试均使用全中文注释，标明职责、依赖与生命周期边界。 |
| 单文件行数 | 扫描 `Source/` 与 `Tools/` 共 158 个手写文件，最长 992 行（`HeroKillS19ARegressionTest.cpp`），Step 26 相关文件最长为 `HeroKillStorageService.cpp`（759 行）、`HeroKillStorageRecovery.cpp`（600 行）、`HeroKillS26StorageEdgeAndFaultTest.cpp`（412 行）；达到 1000/1500 行均为 0。 |
| UE 编译 | `Tools\Scripts\BuildEditor.bat` 退出码 `0`（UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0），共 12 项构建动作，零错误、零警告。 |
| 全量无头测试 | `Tools\Scripts\RunHeadlessTests.bat` 退出码 `0`，**138/138** 全部通过（`0` 失败、`0` 警告、`0` 漏跑、`0` 进行中），保留既有 130 项并涵盖全部 8 项 `HeroKill.S26.*` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`，实测 `%LOCALAPPDATA%\HeroKill\` 不存在。[第 2 轮送审测试报告](../../../AutomationReports/Run_20261217_133025_21f93c/index.json) |
| Git 检查 | 工作区 `git diff --check`、暂存区 `git diff --cached --check` 及新增源码尾随空格扫描均为 0 错误。 |
