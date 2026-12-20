# 独立审核记录（REVIEW）

## Step 26 第 1 轮独立审核（2026-12-17｜Review Tier `L2`｜`REJECTED`）

基线为 Step 25 收口提交 `9483ed2`。V1 十表创建、约定的唯一约束、普通配装重启回读及现有回归均已复核。5 项 `P1` 涉及正式存储入口和冻结前的 V1 约束，阻断验收。[Step 26 计划](../../../.claude/Plan.md#L232) · [存储契约](../../../PlanDocs/HK-CORE-001/PROPOSAL.md#L100)

### 阻断问题

| ID | 级别／状态 | 证据与整改验收 |
| --- | --- | --- |
| `S26-R1-01` | `P1`／`OPEN` | **已初始化的旧客户端可继续写高版本库。** 写入入口只检查服务缓存的 `ActiveSchemaVersion`，随后每次重新打开数据库，但未在本次写事务中核对版本。独立 UE 探针先启动 V1 服务，再用第二连接提交 `SchemaVersions.Version=2`，关闭第二连接后旧服务的 `SaveSetting` 返回成功。应在相同连接及事务边界内检查实际版本，覆盖配装保存、删除、设置及启动迁移写入；高版本拒绝时核对数据、版本和备份不被改写。现有用例只覆盖新建 V1 服务打开已升版库。 [写入口](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L160) · [已有测试](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L287) |
| `S26-R1-02` | `P1`／`OPEN` | **无备份坏库在下次普通启动时静默变成新档。** 恢复先移走主库，无有效副本时返回 `DatabaseCorruptNoBackup`；再次启动只按主库是否存在判断是否首次建库。独立 UE 探针复现了首次报错、第二个服务普通启动成功并新建空库的路径。显式重置目前还忽略主库归档结果，继续删除最新备份。应让待恢复状态跨进程重启保留，只能经明确确认另建；归档失败时停止，保留旧主库与有效备份。补连续启动、显式确认、归档失败三条回归。 [首次建库判定](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L278) · [无备份分支](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L491) · [显式重置](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L771) |
| `S26-R1-03` | `P1`／`OPEN` | **备份遗漏已提交的设置与删除，替换还可能丢失上一份有效副本。** `DeleteLoadout` 和 `SaveSetting` 不刷新备份。独立 UE 探针先保存配装，接着删除配装并保存设置，损坏主库后恢复成功，却找不到设置且已删除方案重新出现。另经本机 UE 5.4.3 源码核实，当前调用的 `IFileManager::Move(..., Replace=true)` 先删除目标再移动源，无法保证移动失败时保有旧副本。应为已提交写入建立一致的备份策略，调用结果明确区分主库已提交与备份失败；发布备份失败时保留上一份可恢复副本。补恢复结果与备份写入失败回归。 [删除与设置](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L641) · [提交后备份结果](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L216) · [备份替换](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L475) |
| `S26-R1-04` | `P1`／`OPEN` | **锁冲突、权限与损坏缺少可靠分流。** 现有文件未设置只读属性时，连只读查询也先开可写探针，任何 `OpenWrite` 失败都被归为 `LockConflict`，会把 Windows ACL 拒绝写入误报成另一连接占用。启动检查同时把读头、打开、完整性查询失败都返回同一个布尔值，随后直接进入坏库搬移和恢复。应让只读查询按其权限打开，明确区分使用中的锁、访问拒绝、I/O 故障和确认损坏；锁或访问失败期间禁止触发搬库。现有长锁用例在连接打开前即被拦截，只比旧方案名称；还需在事务已更新主记录或清空槽位后制造失败，验证主记录与全部槽位一起回滚。 [锁与权限分类](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L76) · [启动检查](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L246) · [恢复分流](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L282) · [已有锁测试](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L213) |
| `S26-R1-05` | `P1`／`OPEN` | **`SkillStatistics` 主键不能直接保存核心的不同等级统计组。** 核心漏斗键按来源、等级、判定单位、最终阈值区分，V1 虽声明 `SkillLevel` 列，主键却未包含它，且没有规定 `SourceKey` 必须编码等级。以实际 DDL 独立执行，来源、判定单位和阈值相同但等级分别为 1 与 2 的两行发生唯一键冲突。冻结 V1 前应落实等级维度，让两行可同时写入、重复同一完整统计键仍被拒，并将该断言和现有对局、行动唯一键断言纳入自动化。 [V1 DDL](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L360) · [核心漏斗键](../../../Source/HeroKillCore/Public/Probability/HeroKillFunnel.h#L18) · [分组契约](../../../PlanDocs/HK-CORE-001/PROPOSAL.md#L146) |

### 独立复核证据

| 检查项 | 结果 |
| --- | --- |
| 模块、V1 DDL 与配装 | `SQLiteCore` 已在工程启用，生产依赖限于 `HeroKillData`，Editor 测试单独引用，`HeroKillCore` 无变更。十条 DDL、版本和默认档案写入在同一 `BEGIN IMMEDIATE` 事务内。将实际 DDL 提取到 Python 自带 SQLite 内存库执行，确认为十张业务表，验证拒绝重复统一槽、重复分类槽、重复 `BattleId` 与重复同局 `ActionSeq`，且删除配装级联清理槽位。配装回归遍历当前演示主辅印和等级、类别与冲突，检查失效槽位保留与定位、三组已存配装及孤儿诊断。 |
| UE 5.4.3 编译 | `Tools\Scripts\BuildEditor.bat` 独立复编 5 个编译单元、重链 Data 和 Tests，共 10 项构建动作，退出 0、零错误零警告。引擎目录 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0。 |
| 独立全量无头测试 | 原始送审工作区独立执行 `Tools\Scripts\RunHeadlessTests.bat`，**135/135**。核对基线用例名称，保留 Step 25 的 130 项，新增全部 5 项 `HeroKill.S26.*`，`HeroKill.S19B.Fuzz.RandomActionsInvariant` 通过。移除临时审核探针并重链后再次全量运行，**135/135**，UE 与完成日志退出 0、0 失败、0 警告、0 漏跑、0 进行中。运行前后 `%LOCALAPPDATA%\HeroKill` 均不存在。 [首次全量](../../../AutomationReports/Run_20261217_131437_b7c839/index.json) · [重链后全量](../../../AutomationReports/Run_20261217_131756_c406f3/index.json) |
| 隔离反例 | 临时 UE 探针使用 `Saved/` 下的独立目录并调用存储公开接口。发现 1 项审核用例、4 条预期保护失败，分别复现 `S26-R1-01`、`02` 与 `03`。首次探针构建复用了 UBT 缓存，未发现探针；加 `-NoUBTMakefiles` 实际编译后取得以下报告，临时源码已移除。 [独立反例报告](../../../AutomationReports/Run_20261217_131721_d55478/index.json) |
| 行数及 Git | 扫描 155 个 Git 跟踪或未忽略的手写源码。最长 992 行，存储主实现 812 行、Schema 651 行、配装校验 296 行，达 1000 或 1500 行均为 0。工作区与暂存区差异检查均退出 0。9 份新增未跟踪源码另做无索引空白检查，无空白诊断。跟踪及未忽略清单未发现构建产物混入。 |

现有回归和反例均在 Windows Editor 无头及隔离目录运行。桌面 UI、人机历史读写、正式清单终验与干净机独立发布包由后续步骤验收。[Step 25 审核归档](../2026-12-17_Step25_跨来源四象限联动与等价辅槽交换审核/INDEX.md)

### 给执行者的下一份提示词

> 读取 CRDocs，按 `REVIEW.md` 整改 Step 26 的 `S26-R1-01` 至 `S26-R1-05`。先收口运行期高版本写保护、无备份状态跨重启与安全重置、设置／删除的备份一致性及原子替换；补启动和读写的锁／权限／损坏分流与事务中途失败回滚；冻结 V1 前补齐统计键等级维度和 SQL 约束回归。使用隔离目录将独立探针的反例纳入 `HeroKill.S26.*`，复跑 UE 5.4.3 编译、全量无头测试（含 S19B Fuzz）、单文件行数和工作区及暂存区差异检查。逐项回写 `IMPLEMENTATION.md`，将 `STATUS.md` 置为 `READY_FOR_REVIEW`，交回第 2 轮 L2 独立复审。当前任务范围为 Step 26。
