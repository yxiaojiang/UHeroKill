# Step 26 实施与自测记录（IMPLEMENTATION）

## 第 2 轮整改与第 3 轮送审（2026-12-17）

### 逐项整改说明与证据（对应第 2 轮 `REVIEW.md` `S26-R1-02`～`04`）

- **`S26-R1-02`（重置预检回滚与待恢复标记先落盘后搬库）**：
  - [HeroKillStorageService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp) 的 `ResetAndCreateFreshDatabase` 拆为“预检阶段 + 归档/回滚阶段”：先统一预检旧主库、旧备份与待恢复标记路径（含同名目录阻断检查），任一项受阻即中止重置且不移动任何活动文件；若归档旧备份或清理标记失败，自动将已归档的旧主库/旧备份还原回原位。
  - [HeroKillStorageRecovery.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) 的 `PreserveCorruptAndRecover` 改为**在移走活动坏库前先可靠落盘待恢复标记**（`WritePendingRecoveryMarker` 拒绝同名目录并复验文件落盘）；标记写入失败时保留原坏库在活动路径并阻断启动，绝不让后续普通启动静默新建空库；若主库搬移失败则自动清理刚写入的标记。
  - 回归证据：`HeroKill.S26.Storage.ActiveClientHigherVersionAndResetGuards`（[HeroKillS26StorageEdgeAndFaultTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp)）新增两条独立场景回归：① 健康主库 + 只读旧备份调用重置失败后，断言活动主库与旧备份仍在原位且普通重启可回读原设置；② 同名目录阻断待恢复标记落盘时，断言首次与二次普通启动均阻断且原坏库仍在活动路径，移除目录后正常落盘标记并报 `DatabaseCorruptNoBackup`。
- **`S26-R1-03`（旧版本迁移前备份放行、替换失败 `.prev` 还原与候选恢复）**：
  - [HeroKillStorageRecovery.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) 的 `CreateVerifiedConsistencyBackup` 新增 `bAllowExpectedOlderVersion` / `ExpectedOlderVersion` 参数，[HeroKillStorageService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp) 在 `NeedsUpgrade` 迁移前备份时允许校验并保留预期旧版本（如 `v0`）且十表完整的迁移前快照，升级后再刷新 V1 一致性备份。
  - `CreateVerifiedConsistencyBackup` 在 Windows `::ReplaceFileW` 失败分支检查目标备份是否缺失且 `.prev` 存在（如 `ERROR_UNABLE_TO_MOVE_REPLACEMENT_2` / 1177），优先将 `.prev` 还原回目标路径，还原失败则保留 `.prev` 供恢复扫描；`TryRecoverFromExistingBackups` 将 `player_consistent.db.prev` 与 `*.db.prev` 纳入明确的恢复候选校验列表，且 `OpenOrInitialize` 在已恢复场景下保留实际恢复来源 `BackupUsedPath` 不被后续备份刷新覆盖。
  - 回归证据：`HeroKill.S26.Storage.BackupConsistencyAndMidTxRollback` 新增两条回归：① 十表完整、`SchemaVersions` 与 `user_version=0` 的旧库启动完成迁移前备份（保留 `Backups\player_premigrate_v0_*.db` 且版本为 0）并成功升级至 V1、保留原设置；② 持有目标备份只读句柄绕过 `IsReadOnly` 前置实测 `ReplaceFileW` 失败路径并验证旧备份完整，以及模拟 1177 后仅存 `player_consistent.db.prev` 时坏库成功从 `.prev` 恢复并回读历史设置。
- **`S26-R1-04`（真实只读 VFS 通道、ACL 实际回读与 I/O／确认损坏精确分流）**：
  - 新增 [HeroKillStorageReadOnlyVfs.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageReadOnlyVfs.cpp)（362 行），在进程内懒注册 SQLite VFS 包装层 `herokill_ro_compat`，仅对 `SQLITE_OPEN_READONLY` 路径改用 `PlatformFile.OpenRead(..., bAllowWrite=false)`（不申请写权限，同时与已有写句柄互斥以保持锁冲突检测），其余路径原样透传 UE 默认 VFS；同步移除 `ProbeFileForMode` 只读分支对 `OpenWrite` 的探测，并在 `OpenOrInitialize` 对无写权限（含只读属性与 Windows 写拒绝 ACL）的健康库按只读模式启动。
  - 修复 `InspectDatabaseFile` 与 `QuerySchemaVersionInConnection`：① `FileSize < 0` 独立按 OS 错误码映射为 `Locked`/`AccessDenied`/`IoFailure`，不再并入短文件损坏；② 显式使用 `PrepareStatement` + `IsValid()` 规避 UE 5.4.3 `FSQLiteDatabase::Execute(..., Callback)` 在语句准备失败时返回 `0` 而非 `INDEX_NONE` 的引擎缺陷；③ 引入线程本地只读 VFS I/O 错误锁存（`ResetThreadReadVfsIoError`/`GetThreadReadVfsIoError`）并结合 SQLite `PRAGMA quick_check` 文本诊断错误码与错误文本分流，确保 `quick_check`、版本查询或 `sqlite_master` 遇到 I/O、锁或权限故障时绝不误判为 `ConfirmedCorrupt` 或搬移主库。
  - 回归证据：`HeroKill.S26.Storage.LockAclAndCorruptClassification` 强化为：① Windows 写拒绝 ACL（确认无只读属性）下，写操作仍返回 `PathNotWritable`（0 次锁重试），同时活跃服务 `LoadLoadout` 与新服务 `OpenOrInitialize` + `LoadLoadout` 均**真实只读回读成功**且主库不搬移；② 通过 `FHeroKillScopedStorageReadIoFault`（[HeroKillStorageTypes.h](../../../Source/HeroKillData/Public/Storage/HeroKillStorageTypes.h)）在 `PRAGMA quick_check` 扫描页期间注入真实 `SQLITE_IOERR_READ`，断言启动返回 `IoFailure`、无恢复/无搬库且主库原位字节完全一致。

### 五项硬门禁自测（第 3 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 全部新增与修改代码（含 `HeroKillStorageReadOnlyVfs.cpp`）及测试均使用全中文注释，写明职责、依赖与生命周期边界。 |
| 单文件行数 | 扫描 `Source/` 与 `Tools/` 共 160 个手写源码文件，最长 992 行（`HeroKillS19ARegressionTest.cpp`）；Step 26 相关文件最长为 `HeroKillStorageService.cpp`（841 行）、`HeroKillStorageRecovery.cpp`（820 行）、`HeroKillS26StorageEdgeAndFaultTest.cpp`（585 行）、`HeroKillStorageReadOnlyVfs.cpp`（362 行）；达到 1000/1500 行均为 0。 |
| UE 编译 | `Tools\Scripts\BuildEditor.bat` 退出码 `0`（UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0），新增 `HeroKillStorageReadOnlyVfs.cpp` 已自动触发 makefile 刷新并纳入编译，零错误、零警告。 |
| 全量无头测试 | `Tools\Scripts\RunHeadlessTests.bat` 退出码 `0`，**138/138** 全部通过（`0` 失败、`0` 警告、`0` 漏跑、`0` 进行中），完整覆盖既有 130 项、全部 8 项 `HeroKill.S26.*`（含 `S26-R1-01`～`05` 全部回归）及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`，实测 `%LOCALAPPDATA%\HeroKill` 不存在。[第 3 轮送审测试报告](../../../AutomationReports/Run_20261217_135239_a224c8/index.json) |
| Git 检查 | 工作区 `git diff --check`、暂存区 `git diff --cached --check` 退出码均为 `0`，13 个 Step 26 新增源码文件尾随空白扫描为 0 错误。 |
