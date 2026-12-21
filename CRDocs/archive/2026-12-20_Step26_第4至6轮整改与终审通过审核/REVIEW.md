# 独立审核记录（REVIEW）

## Step 26 第 6 轮独立复审（2026-12-20｜Review Tier `L2`｜`APPROVED`）

**`S26-R1-03` · P1 · RESOLVED。** 两条第 5 轮反例均已转为正式回归并独立运行通过，`S26-R1-01`、`02`、`04`、`05` 保持核销。当前无 P0/P1/P2 阻断项或活动延期项。基线 `9483ed2`，审核时工作区 HEAD `089c718`。[第 6 轮送审](IMPLEMENTATION.md) · [Step 26 计划](../.claude/Plan.md#L232)

### S26-R1-03 逐条核定

1. **最新备份暂不可读时禁止回退。** [体检分流](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L230) 将锁、访问拒绝、I/O 故障与确认损坏分别返回。[恢复候选扫描](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L821) 在写回主库之前阻断三类暂不可读状态，返回 `LockConflict`、`PathNotWritable` 或 `IoFailure`，携带备份路径及原因；坏库搬移前已写入待恢复标记，后续普通启动继续扫描。选定候选后的复制、复核或写回失败也停止恢复，只有成功写回才清理标记。[恢复写回](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L763) · [标记落盘](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L905) · [普通启动](../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L329)
   - 独立复跑 `HeroKill.S26.Storage.LatestBackupUnavailable` 成功。测试先保存 `Old`，真实执行 v0→V1 升级留下旧快照，再提交 `New` 刷新最新备份。第二连接 `BEGIN IMMEDIATE` 后截断主库；连续两次启动都报 `LockConflict`、定位最新备份，活动库保持缺失、标记保留且解锁后校对最新备份原始字节一致。解锁后再注入只读 VFS I/O 失败，核对 `IoFailure`、路径、标记及无回退；解除注入后正常启动从最新备份恢复，读出 `New` 并清除标记。[反例回归](../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L793)
2. **目标体检失败时禁止覆盖高版本备份。** [发布路径](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L524) 先校验临时副本，再体检已有目标；高版本与锁、访问拒绝、I/O 故障均在 `ReplaceFileW` 前返回失败、清理临时副本，记录目标路径和原因。无目标时使用禁止覆盖的移动操作。共用写事务在提交后才生成备份，其返回值继续区分主库提交与备份失败。[事务提交与备份](../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L187)
   - 独立复跑 `HeroKill.S26.Storage.BackupTargetReadFailure` 成功。夹具构造完整高版本备份（两处版本元数据为 2、`Theme=New`），保存字节，先验证无注入时高版本拒绝。随后对显式备份与提交后的自动备份分别递增只读 VFS 放行次数，明确以“备份目标体检失败”、目标路径和 I/O 诊断判定命中，非固定读取次数。每次尝试断言备份失败且目标字节一致，自动备份失败时 `bPrimaryCommitted=true`、主库可读 `MainOnly`，显式备份返回失败；解除故障后备份仍为 v2、`Theme=New`。预期 SQLiteCore 注入日志已限定，业务断言正常参与判定。[反例回归](../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L867)

### 既有问题与回归

| 问题 | 结论与复核证据 |
| --- | --- |
| `S26-R1-01` | `RESOLVED`。在途高版本拒绝设置、配装、删除与显式备份，版本、数据和备份原字节保留；启动高版本拒写回归通过。 |
| `S26-R1-02` | `RESOLVED`。无备份连续启动阻断、归档和标记失败、重置新库事务失败后原主库、备份与标记恢复、普通重启回读均通过。 |
| `S26-R1-03` | `RESOLVED`。除两条新反例外，设置及删除刷新、备份发布失败与 `.prev` 恢复、仅剩 v0 快照恢复升级、仅剩高版本及混合版本两次拒绝回退、版本与字节保护均通过。 |
| `S26-R1-04` | `RESOLVED`。写拒绝 ACL 下真实只读配装回读、锁退避、主库体检 I/O 故障原位保留及事务中途失败后原配装头与全部槽位回滚均通过。 |
| `S26-R1-05` | `RESOLVED`。V1 十表及统计等级维度、重复完整统计键、对局与行动唯一键约束通过。 |

全量配装、演示印组合与失效槽位诊断继续通过。已核对第 1～3 轮归档和第 4～5 轮复审的同一问题 ID 与验收口径。

### 五项硬门禁（独立执行）

| 门禁 | 本轮结果 |
| --- | --- |
| 中文注释 | 复核 Step 26 存储实现、公开头文件和回归源码，新增整改注释为中文，故障分流、恢复顺序、禁止覆盖与夹具意图明确，模块及接口文档保持。 |
| 反上帝类及行数 | Git 跟踪与未忽略 `Source/`、`Tools/` 手写 `.h`/`.cpp`/`.cs`/`.py`/`.bat` 共 159 个，最长 `HeroKillS19ARegressionTest.cpp` 992 行；恢复模块 938 行，S26 边界测试 941 行，达到 1000/1500 行均为 0。 |
| UE 5.4.3 编译 | 独立调用 `Tools/Scripts/BuildEditor.bat` 与实际引擎 `Build.bat HeroKillEditor Win64 Development -NoUBTMakefiles`，均退出 0、目标已最新。第二次重建 UBT 行动图确认工具链 VS 2022 MSVC 14.38.33145（目录 14.38.33130）、SDK 10.0.19041.0；引擎 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，本轮无编译警告或错误，无需重编译单元。 |
| 全量无头 | 独立运行 `Tools/Scripts/RunHeadlessTests.bat`，发现并通过 **140/140**，进程退出 0，日志 `TEST COMPLETE. EXIT CODE: 0`；各用例 0 警告、0 错误，报告 0 失败、0 漏跑、0 进行中。与第 5 轮独立报告的 138 个唯一用例逐名比对无缺失，仅新增两条 S26，与第 6 轮送审的 140 项集合完全一致。10 项 S26 及 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 通过。[本轮独立报告](../AutomationReports/Run_20261220_183306_fb71c9/index.json) · [上轮独立报告](../AutomationReports/Run_20261220_171239_83e71c/index.json) |
| Git | `git diff --check`、`git diff --cached --check` 均退出 0；13 个未跟踪新增源码另扫尾随空白为 0，未跟踪清单无 Binaries、Intermediate、DerivedDataCache、Saved 或 AutomationReports，已有 LF/CRLF 转换提示。 |

验证边界为本机 Windows Editor 无头及 Saved 隔离目录，运行前后 `%LOCALAPPDATA%/HeroKill` 均不存在。使用真实 SQLite 连接占用、只读 VFS 故障注入、模拟高版本元数据。备份读拒绝 ACL 分支做了调用链复核，未单独构造该 ACL 负例；`.prev` 用模拟替换中断验证。V2 业务、UI、人机历史落库及独立发布包按后续步骤验收。本轮只回写 CRDocs 审核与状态，停在 Step 26 验收点。

### 下一份提示词（Step 26 收口）

> 读取 CRDocs 与项目规则，Step 26 第 6 轮 L2 已 APPROVED。仅按规则收口 Step 26，核对工作区与独立复审证据，保存项目记忆并勾选已验收步骤，做一次带 Step 26 编号的独立 Git 提交，回填提交信息并停下。不要修改业务代码，不进入 Step 27。

---

## Step 26 第 5 轮独立复审（2026-12-20｜Review Tier `L2`｜`REJECTED`）

**`S26-R1-03` · P1 · OPEN**　最新备份暂时无法检查时仍可回退旧档或覆盖高版本文件。属于 L2 文件占用与读写故障范围。无其他 P0/P1/P2。业务基线 `9483ed2`，工作区 HEAD `fa2218d`。[第 2 轮归档](archive/2026-12-20_Step26_第2轮整改与送审审核/INDEX.md)

[第 4 轮混合版本反例](../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L554) 已通过。高版本可读时，连续两次启动均返回 `IncompatibleHigherVersion`，未应用旧快照，备份字节、版本和新设置不变。仅剩 v0 时恢复升级也通过。此前核销的 01、02、04、05 保持关闭。

### 独立反例与整改验收

1. **最新备份被占用时回退到旧设置。** 由十表 v0 升级留下 `Theme=Old` 快照，保存 `Theme=New` 并确认 V1 备份刷新成功。第二个 SQLiteCore 连接对最新备份执行 `BEGIN IMMEDIATE`，截断主库后启动。[候选扫描](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L814) 将共享冲突（Windows 错误 32）当作无效备份跳过，报告已从 v0 恢复。最新备份因占用未被替换，但释放锁后普通重启仍读出 `Old`。应区分暂不可读和已确认损坏，最新备份被锁、拒绝访问或 I/O 失败时保留待恢复状态，返回具体故障，避免用旧快照写回主库。解除占用重启应读出 `New`。
2. **目标读取失败时覆盖高版本备份。** 在上述 V1 主库旁将最新备份两处版本元数据升至 2，通过完整性检查并保存字节。无故障时 `CreateVerifiedBackup` 正确拒绝。使用现有 `FHeroKillScopedStorageReadIoFault` 从 0 递增注入，计数 26 时临时副本已通过检查，打开目标 `player_consistent.db` 报 `disk I/O error`。[目标校验](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L556) 仅在确认高版本时拒绝，仍继续替换并报告成功。字节改变，SQLite 只读复查目标已变为 V1、`Old`。应在无法确认目标版本时停止发布，保留目标字节并报告备份失败。回归应验证故障确实命中目标检查，避免依赖固定读取次数。

### 独立验证与边界

- [临时探针报告](../AutomationReports/Run_20261220_171207_27950f/index.json) 中原 138 项通过，`HeroKill.ReviewR5.Backup` 触发 3 条失败断言，进程退出 255。占用为实际 SQLite 连接，I/O 为项目只读 VFS 注入，高版本仅模拟两处元数据。
- 本机 UE 5.4.3（`D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0）以 `Build.bat HeroKillEditor Win64 Development -NoUBTMakefiles` 编译探针，移除后重链通过，无编译警告。[原始全量复跑](../AutomationReports/Run_20261220_171239_83e71c/index.json) 退出 0，138/138，与送审集合一致，含 8 项 S26 与 S19B Fuzz，零警告、失败、漏跑或进行中。
- 手写源码 159 个，最长 992 行。工作区与暂存区差异检查通过。仅 Windows Editor 无头、Saved 隔离目录，未验证 V2 业务、UI 或独立发布包。

### 给执行者的下一份提示词

> 读取 CRDocs，仅整改 Step 26 的 S26-R1-03。补齐最新备份被占用时停止回退、目标体检失败时停止覆盖两条回归，保留混合版本与仅剩旧快照用例。复跑五项门禁，第 6 轮前按规则归档第 3 轮，更新 IMPLEMENTATION.md 和 STATUS.md 交 L2 复审。

---

## Step 26 第 4 轮独立复审（2026-12-20｜Review Tier `L2`｜`REJECTED`）

**剩余 1 项 P1，自动恢复会覆盖高版本最新备份。** 按 [Step 26 计划](../.claude/Plan.md#L232) 复核，业务基线 `9483ed2`，送审工作区 HEAD 为 `fa2218d`。无新增 P0、P2。[第 1 轮归档](archive/2026-12-20_Step26_第1轮SQLite存储与故障恢复审核/INDEX.md)

### S26-R1-03 · P1 · OPEN

仅剩十表齐全的 v0 快照时，恢复、升级至 V1、刷新备份及旧设置回读均通过。仅剩高版本备份也能拒绝恢复。[现有测试](../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L509) 将两种情况放在不同目录，漏掉两者共存的路径。

独立用例 `HeroKill.ReviewR4.MixedBackup` 在同一隔离目录执行以下步骤。

1. 保存 `Theme=Old`，清空 `SchemaVersions` 并设 `user_version=0`，重启正常升级并留下迁移前快照。
2. 保存 `Theme=New`，确认最新备份刷新成功。将该备份两处版本元数据升至 2，执行完整性检查并保存文件字节。此处模拟高版本标记，未实现 V2 业务表。
3. 截断主库后普通启动。服务从 v0 快照读出 `Old`，报告备份刷新成功。最新备份字节改变，`user_version` 从 2 变为 1。两条保护断言均失败，包含 `New` 的高版本副本丢失。[探针报告](../AutomationReports/Run_20261220_170312_789b29/index.json)

[候选扫描](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L783) 跳过高版本最新备份后仍应用旧快照。[启动时刷新](../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L490) 再将升级后的 V1 写到同一路径。[发布逻辑](../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L554) 替换成功后删除 `.prev`，未保护已识别的高版本目标。

**整改验收**　在替换活动库前识别最新备份的高版本状态，阻止静默回退及后续覆盖，给出明确诊断。将混合场景纳入 S26，验证再次普通启动也保留高版本备份原始字节、版本和新设置。保留仅剩 v0 时成功恢复与仅剩高版本时拒绝恢复的回归。

### S26-R1-02 · P1 · RESOLVED

[统一回滚](../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L801) 已覆盖[新库初始化失败](../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L909)。[占用回滚日志的测试](../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L307) 通过，原主库与备份恢复至活动路径，解除占用后普通启动无需恢复即可回读旧设置。无主库的待恢复场景也能还原标记并继续阻断静默建库。此前核销的 `01`、`04`、`05` 回归继续通过。

### 独立验证与边界

- `Tools/Scripts/BuildEditor.bat` 退出 0，目标已最新。UE 5.4.3 位于 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0。临时探针编译及移除后用 `-NoUBTMakefiles` 重链均通过，无编译警告。
- `Tools/Scripts/RunHeadlessTests.bat` [首次全量](../AutomationReports/Run_20261220_170214_409748/index.json) 和 [移除探针后全量](../AutomationReports/Run_20261220_170347_84ce6a/index.json) 均退出 0，138/138，与送审用例集合一致，含 8 项 S26 和 S19B Fuzz，零警告、失败、漏跑及进行中。另加探针时 138 通过、1 失败，退出 255。
- 手写源码 159 个，最长 992 行，新增存储与 S26 源码无尾随空白。工作区与暂存区差异检查通过。仅 Windows Editor 无头与 Saved 隔离目录，未使用真实玩家存档，未验证 UI 或发布包。

### 给执行者的下一份提示词

> 读取 CRDocs，仅整改 Step 26 的 `S26-R1-03`，补齐高版本最新备份与旧快照并存时的保护和回归。复跑五项门禁，写第 5 轮前按规则归档第 2 轮，更新 IMPLEMENTATION.md 与 STATUS.md 交 L2 复审，不进入 Step 27。
