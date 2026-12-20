# Step 26 实施与自测记录（IMPLEMENTATION）

> 当前任务为 Step 26，基线提交为 `9483ed2`（Step 25 收口）；Step 26 第 1～3 轮实施与自测记录已按三轮规则分别归档至 [第 1 轮归档](archive/2026-12-20_Step26_第1轮SQLite存储与故障恢复审核/INDEX.md)、[第 2 轮归档](archive/2026-12-20_Step26_第2轮整改与送审审核/INDEX.md) 与 [第 3 轮归档](archive/2026-12-20_Step26_第3轮整改与独立复审审核/INDEX.md)，Step 25 三轮完整归档见 [Step 25 归档](archive/2026-12-17_Step25_跨来源四象限联动与等价辅槽交换审核/INDEX.md)。

## 第 5 轮整改与第 6 轮送审（2026-12-20｜Review Tier `L2`）

### 逐项整改说明与证据（仅 `S26-R1-03`）

- [HeroKillStorageRecovery.cpp](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) 中 `TryRecoverFromExistingBackups` 对候选体检的 `Locked`、`AccessDenied`、`IoFailure` 分别返回 `LockConflict`、`PathNotWritable`、`IoFailure`，诊断包含具体路径与原因并保留待恢复标记。高版本继续阻断，确认损坏的候选继续允许跳过。选定已通过检查的副本后，复制、复核或写回失败也立即停止，保留待恢复状态；仅当不存在有效当前版本候选时才选择已经验证的旧迁移前快照。
- 同一文件中 `CreateVerifiedConsistencyBackup` 在目标体检出现上述三类暂不可读状态时删除待发布临时副本、报告目标路径及体检原因，并在 `ReplaceFileW` 之前退出。已确认损坏目标沿用现有替换逻辑；新建目标时禁止覆盖检查后新出现的文件。保留可读高版本拒绝、`.prev` 恢复及主库提交和备份失败分别报告的现有契约。
- [HeroKillS26StorageEdgeAndFaultTest.cpp](../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp) 新增两条独立正式回归。
  - `HeroKill.S26.Storage.LatestBackupUnavailable`：真实迁移留下 v0 `Theme=Old`，V1 最新备份保存 `Theme=New` 后由另一 SQLite 连接执行 `BEGIN IMMEDIATE`。截断主库后连续两次普通启动均返回锁冲突，主库未被回退、待恢复标记及备份原始字节保留；解锁后另注入只读 VFS I/O 故障，亦返回 `IoFailure` 并保留待恢复状态；故障解除后普通启动从最新备份恢复 `Theme=New`，清理标记。
  - `HeroKill.S26.Storage.BackupTargetReadFailure`：用版本表与 `user_version=2` 模拟高版本备份并写入 `Theme=New`，保存原字节。显式备份与主库提交后的自动备份分别从 0 逐次增加只读 VFS 放行次数，以含目标路径、体检阶段、I/O 原因的诊断验证故障确实进入目标检查。每次尝试均核对目标字节，确认显式备份失败、自动备份失败时主库已提交；最后回读主库设置及备份版本、设置。仅登记故障注入时 SQLiteCore 预期的夹具打开失败和 `PRAGMA quick_check` 准备失败日志，全部业务断言及其他警告仍纳入自动化判定。

### 五项硬门禁自测（第 6 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 复核本轮两个 C++ 文件的新增与修改注释，均为中文，说明故障分流、禁止回退和备份测试生命周期；保留现有模块与公开接口文档。 |
| 单文件行数 | 扫描 Git 跟踪及未忽略的 `Source/`、`Tools/` 手写 `.cpp`/`.h`/`.cs`/`.py`/`.bat` 共 159 个文件。最长 992 行（`HeroKillS19ARegressionTest.cpp`），本轮 `HeroKillStorageRecovery.cpp` 938 行、`HeroKillS26StorageEdgeAndFaultTest.cpp` 941 行。达到 1000/1500 行均为 0。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 两次退出 0。实际引擎 UE 5.4.3（`D:/Ga/UEEngine/UnrealEngine-5.4.3-release`），VS 2022 14.38.33145，Windows SDK 10.0.19041.0。首次 7 项构建动作，夹具修订后 4 项，零错误、零编译警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 最终进程退出 0，日志 `TEST COMPLETE. EXIT CODE: 0`，**140/140** 通过，0 失败、0 含警告成功、0 漏跑、0 进行中。与第 5 轮独立复跑的 138 项名称集合比对无缺失，仅增加上述两项 S26，共 10 项 S26，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[最终全量报告](../AutomationReports/Run_20261220_183008_18f1d4/index.json) |
| Git 检查 | 工作区和暂存区 `git diff --check`、`git diff --cached --check` 退出码均为 0；新增未跟踪源码及 Markdown 无尾随空白，未跟踪清单无 Binaries、Intermediate、DerivedDataCache、Saved 或 AutomationReports 生成物。归档索引与第 3 轮归档相对链接复核通过。已有 LF/CRLF 转换提示。 |

首次无头复跑中两条新增业务回归均通过，但注入的预期 SQLiteCore 日志被计为警告，且既有 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 遇 Windows 10053 连接中止（138 通过、1 含警告通过、1 失败）。限定夹具预期日志后重新编译并完整复跑，面板测试也通过，未修改面板代码。[首次复跑报告](../AutomationReports/Run_20261220_182817_6cad0b/index.json)

### 验证边界与停审

- Windows Editor 无头环境、实际 SQLite 连接占用、既有只读 VFS 故障注入及模拟高版本元数据，均使用 `Saved/TempS26EdgeTests` 隔离目录。真实 `%LOCALAPPDATA%/HeroKill` 运行前后均不存在。备份读取 ACL 拒绝的分流已实现，未另行构造读拒绝 ACL 注入；既有主库写拒绝 ACL 回读回归仍通过。
- `S26-R1-03` 已完成执行者整改及自测，等待第 6 轮 L2 独立复审核定。保留 Step 26 未验收工作区，暂停于送审点。

---

## 第 4 轮整改与第 5 轮送审（2026-12-20）

### 逐项整改说明与证据（对应第 4 轮 `REVIEW.md` `S26-R1-03`）

- **`S26-R1-03`（混合版本备份保护：阻止跳过高版本最新备份回退旧快照及覆盖高版本备份目标）**：
  - [HeroKillStorageRecovery.cpp](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) 的 `TryRecoverFromExistingBackups` 改为先完整扫描全部候选备份再执行恢复：一旦检测到最新备份或任一候选备份为高版本（`EHeroKillInspectStatus::HigherVersion` 或 `BackupVersion > CurrentSchemaVersion`），立即中止恢复、保留待恢复标记并返回 `IncompatibleHigherVersion`（携带具体高版本号、备份路径与中文诊断），严禁跳过高版本备份去应用 `v0` 等旧快照。
  - [HeroKillStorageRecovery.cpp](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) 的 `CreateVerifiedConsistencyBackup` 在替换已存在目标备份前补充高版本目标纵深检查：若目标备份本身已为高版本，直接清理临时备份并拒绝覆盖。
  - 回归证据：`HeroKill.S26.Storage.BackupConsistencyAndMidTxRollback`（[HeroKillS26StorageEdgeAndFaultTest.cpp](../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp)）转正纳入第 4 轮混合版本备份独立探针反例：同一隔离目录中先由 `v0`（`Theme=Old`）升级留下迁移前快照，再写入 `Theme=New` 并刷新最新备份、将其两处版本元数据升至 `2`；截断主库后首次与再次普通启动均断言返回 `IncompatibleHigherVersion`（版本号 `2`）、主库不被旧快照回退写回，且高版本最新备份原始字节、`user_version=2` 及 `Theme=New` 完好无损。同时保留“仅剩 `v0` 迁移前快照成功恢复升级”与“仅剩高版本备份拒绝恢复（同步明确断言 `IncompatibleHigherVersion`）”回归。

### 五项硬门禁自测（第 5 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮修改的 `HeroKillStorageRecovery.cpp` 与 `HeroKillS26StorageEdgeAndFaultTest.cpp` 全部使用全中文注释。 |
| 单文件行数 | 按 Git 跟踪及未忽略的 `Source/`、`Tools/` 手写 `.cpp`/`.h`/`.cs`/`.py`/`.bat` 扫描 159 个文件，最长 992 行（`HeroKillS19ARegressionTest.cpp`）；Step 26 相关文件最长为 `HeroKillStorageService.cpp`（916 行）、`HeroKillStorageRecovery.cpp`（901 行）、`HeroKillS26StorageEdgeAndFaultTest.cpp`（791 行）；达到 1000/1500 行均为 0。 |
| UE 编译 | `Tools\Scripts\BuildEditor.bat` 退出码 `0`（UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0），共 7 项构建动作，零错误、零警告。 |
| 全量无头测试 | `Tools\Scripts\RunHeadlessTests.bat` 退出码 `0`，**138/138** 全部通过（`0` 失败、`0` 警告、`0` 漏跑、`0` 进行中），完整覆盖既有 130 项、全部 8 项 `HeroKill.S26.*`（含 `S26-R1-01`～`05` 及第 4 轮混合版本备份反例转正）及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`，运行前后实测 `%LOCALAPPDATA%\HeroKill` 不存在。[第 5 轮送审测试报告](../AutomationReports/Run_20261220_170856_b9b364/index.json) |
| Git 检查 | 工作区 `git diff --check`、暂存区 `git diff --cached --check` 退出码均为 `0`。 |

### 验证边界

- 验证环境为本机 Windows Editor 无头与 `Saved\` 隔离临时目录，高版本由 `SchemaVersions` 与 `PRAGMA user_version` 两处元数据模拟，真实 `%LOCALAPPDATA%\HeroKill` 零污染；未提前进入 Step 27。

---

## 第 3 轮整改与第 4 轮送审（2026-12-20）

### 逐项整改说明与证据（对应第 3 轮 `REVIEW.md` `S26-R1-02`、`S26-R1-03`）

- **`S26-R1-02`（重置归档后新库初始化事务失败时原位恢复旧主库、备份与待恢复标记）**：
  - [HeroKillStorageService.cpp](../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp) 的 `ResetAndCreateFreshDatabase` 在阶段 1 前先读取并暂存原 `Logs\recovery_pending.marker` 内容；抽出统一回滚助手 `RollbackArchivedState`，覆盖旧备份归档失败、标记清理失败以及阶段 3 `OpenOrInitialize` 新库创建/事务失败的全路径。
  - 当新库初始化失败时，立即关闭句柄、清理未提交的新库残留文件，并将已归档的原主库、原备份与原待恢复标记完整恢复回活动路径；若恢复原位本身发生异常，明确在返回 `Message` 与 `Logs\storage.log` 中报错并在 `PreservedCorruptPath` 保留可追踪的归档路径。
  - 回归证据：`HeroKill.S26.Storage.ActiveClientHigherVersionAndResetGuards`（[HeroKillS26StorageEdgeAndFaultTest.cpp](../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp)）转正纳入两条回归：① 健康主库旁创建空 `player.db-journal` 并持有拒绝共享写入的只读句柄，触发归档后新库建表事务失败，断言原主库与原备份完整回到活动路径，解除占用后普通重启成功（无坏库恢复）并完整回读原设置；② 待恢复标记状态（无主库）下同样触发新库事务失败，断言原待恢复标记恢复回活动路径、不遗留空新库，且普通重启继续保持 `DatabaseCorruptNoBackup`。
- **`S26-R1-03`（十表齐全的 `NeedsUpgrade` 迁移前快照纳入恢复候选、临时副本校验与自动迁移）**：
  - [HeroKillStorageRecovery.cpp](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp) 的 `TryRecoverFromExistingBackups` 新增 `IsRecoverableStatus` 与 `TryApplyCandidate`：优先尝试当前版本 `Valid` 备份，若均不可用则回退至已验证十表齐全、版本满足 `0 <= Version < CurrentSchemaVersion` 的 `NeedsUpgrade` 迁移前快照，并在临时恢复副本（`.restoring`）复核状态与版本一致后替换活动主库、写回 `InOutResult.FoundSchemaVersion`；严格拒绝 `HigherVersion`（`Version > CurrentSchemaVersion`）与缺表副本，保持高版本拒写与禁降级保护。
  - [HeroKillStorageService.cpp](../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp) 的 `OpenOrInitialize` 在 `PreserveCorruptAndRecover` 返回成功后检查 `Result.FoundSchemaVersion < CurrentSchemaVersion`，自动衔接 `bNeedCreateSchema = true`（不重复生成多余迁移前快照）完成 V1 升级迁移并刷新 `Backups\player_consistent.db`，同时保留 `bRecoveredFromBackup = true` 与实际恢复来源 `BackupUsedPath`。
  - 回归证据：`HeroKill.S26.Storage.BackupConsistencyAndMidTxRollback` 转正纳入第 3 轮独立探针反例：十表 `v0` 库正常升级产生 `player_premigrate_v0_*.db` 后，删除 V1 最新备份并截断损坏活动主库，重启断言从 `v0` 迁移前快照成功恢复（`DatabaseCorruptRecovered`）、自动升级至 V1、刷新 V1 一致性备份并完整回读旧设置；同时补充“仅剩高版本 `v2` 备份时坏库严禁降级恢复（返回 `DatabaseCorruptNoBackup`）”的保护断言。

### 五项硬门禁自测（第 4 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮全部新增与修改代码（`HeroKillStorageService.cpp`、`HeroKillStorageRecovery.cpp`、`HeroKillS26StorageEdgeAndFaultTest.cpp`）均使用全中文注释。 |
| 单文件行数 | 按 Git 跟踪及未忽略的 `Source/`、`Tools/` 手写 `.cpp`/`.h`/`.cs`/`.py`/`.bat` 扫描 159 个文件，最长 992 行（`HeroKillS19ARegressionTest.cpp`）；Step 26 相关文件最长为 `HeroKillStorageService.cpp`（916 行）、`HeroKillStorageRecovery.cpp`（862 行）、`HeroKillS26StorageEdgeAndFaultTest.cpp`（708 行）；达到 1000/1500 行均为 0。 |
| UE 编译 | `Tools\Scripts\BuildEditor.bat` 退出码 `0`（UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0），共 8 项构建动作，零错误、零警告。 |
| 全量无头测试 | `Tools\Scripts\RunHeadlessTests.bat` 退出码 `0`，**138/138** 全部通过（`0` 失败、`0` 警告、`0` 漏跑、`0` 进行中），完整覆盖既有 130 项、全部 8 项 `HeroKill.S26.*`（含 `S26-R1-01`～`05` 及第 3 轮两条独立探针反例转正）及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`，运行前后实测 `%LOCALAPPDATA%\HeroKill` 不存在。[第 4 轮送审测试报告](../AutomationReports/Run_20261220_164634_ec35ce/index.json) |
| Git 检查 | 工作区 `git diff --check`、暂存区 `git diff --cached --check` 退出码均为 `0`。 |

### 验证边界

- 验证环境为本机 Windows Editor 无头与 `Saved\` 隔离临时目录，真实 `%LOCALAPPDATA%\HeroKill` 零污染；未提前混入 Step 27 的 V2 改表或养成业务。桌面 UI、人机历史、正式内容终验及独立发布包按后续计划执行。
