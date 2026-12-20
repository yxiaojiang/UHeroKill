# 独立审核记录（REVIEW）

## Step 26 第 2 轮独立复审（2026-12-17｜Review Tier `L2`｜`REJECTED`）

基线为 Step 25 收口提交 `9483ed2`。本轮核销 `S26-R1-01`、`S26-R1-05`；`S26-R1-02`～`04` 仍有 3 项 P1 残项。现有回归通过，另以隔离 UE 探针复现了恢复和迁移缺口。[Step 26 计划](../../../.claude/Plan.md#L232) · [第 2 轮送审记录](IMPLEMENTATION.md)

| 问题 ID | 级别／复审结论 | 已复核证据与剩余验收 |
| --- | --- | --- |
| `S26-R1-01` | `P1`／`RESOLVED` | 配装、删除及设置的共用写入口在同一 `BEGIN IMMEDIATE` 内读取实际库版本，再决定是否执行写入。建表迁移也在事务内复查，显式备份在已拿到 Windows HAL 写句柄的连接内查询。通过的 `ActiveClientHigherVersionAndResetGuards` 用第二连接升版，断言旧服务的三个写入口与备份均拒绝，原数据、版本及备份字节保持一致。 [共用写入口](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L158) · [迁移复查](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L243) · [回归](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L140) |
| `S26-R1-02` | `P1`／`OPEN` | **归档失败可移走活动主库，标记落盘失败可继续静默建库。** 正常写出标记时，连续启动已能持续阻断。显式重置却先搬主库，再检查旧备份是否只读；独立探针以健康主库和只读备份调用重置，收到失败时原主库已离开活动路径，再普通启动可建空库，原设置无法从活动库回读。现有回归同时锁住主库并设备份只读，且未断言活动主库，未隔离出该路径。另一独立探针用同名目录阻断标记落盘，代码在移走坏库后忽略标记写入失败，第二次普通启动仍静默建空库。应使重置失败后原主库、备份和恢复状态仍能使用，且必须在移走坏库前可靠记录待恢复状态。补两条独立场景回归。 [重置顺序](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L685) · [标记失败分支](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L560) · [现有回归](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L230) · [独立反例](../../../AutomationReports/Run_20261217_133449_0b6baf/index.json) |
| `S26-R1-03` | `P1`／`OPEN` | **正常写入已刷新备份，迁移前备份与部分替换失败仍有缺口。** 现有用例通过设置和删除的恢复验证，以及只读备份时主库已提交、备份失败的结果分离。低版本库被启动检查判为 `NeedsUpgrade` 后，会先生成同版本的快照；备份校验只接受 `Valid`，必然拒绝快照。隔离 UE 探针以十表完整、版本元数据为 0 的库复现升级中止。另在 Windows `ReplaceFileW` 返回 1177 时，旧副本可能已位于 `.prev`；失败分支未还原或验证该路径，恢复只按最新文件及 `*.db` 查找，已有只读测试在调用系统替换前即返回。应允许迁移前校验并保留预期旧版本副本，且在部分替换失败后，将上一份副本还原到可恢复路径或纳入明确的候选校验。补相应回归。 [迁移前备份](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L434) · [验证与发布](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L386) · [恢复候选](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L494) · [ReplaceFileW 返回值](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew#return-value) |
| `S26-R1-04` | `P1`／`OPEN` | **已覆盖锁拒绝和事务中途回滚，仍缺真实只读访问与完整检查分流。** ACL 写拒绝、持锁启动不搬库、槽位冲突后配装头和三个旧槽位回滚的用例通过。但只读查询在 `OpenRead` 成功、文件无只读属性时仍要求 `OpenWrite` 成功，写拒绝 ACL 下直接拒绝读取；用例只断言错误码非 `LockConflict`，没有断言读成功。本机 UE 5.4.3 默认 HAL VFS 的确在文件未设只读属性时要求写句柄，项目层复用这一通道仍未满足只读读取契约。此外 `FileSize=-1` 被并入短文件损坏，`quick_check` 非忙失败、版本读取失败和表目录查询失败仍直接映射 `ConfirmedCorrupt`，可以进入搬库路径。应避免真实只读请求索取写权限，并确保仅有确认的损坏证据触发搬库。补 ACL 实际回读与 I/O 检查失败时主库原位的断言。 [只读探针](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L68) · [完整性与元数据分流](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L243) · [ACL 断言](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L359) · [事务回滚断言](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L305) |
| `S26-R1-05` | `P1`／`RESOLVED` | V1 `SkillStatistics` 主键纳入 `SkillLevel`。`SchemaRestartAndConstraints` 通过，覆盖对局、行动与统计键。另提取实际十表 DDL 在 SQLite 内存库执行，两条同来源同阈值的不同等级记录同时写入，重复完整五元键被拒。 [V1 DDL](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L228) · [约束断言](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L128) |

### 独立复跑与证据边界

| 检查项 | 独立结果 |
| --- | --- |
| UE 5.4.3 编译 | `Tools\Scripts\BuildEditor.bat` 实际重编 8 个编译单元并重链 Data 与 Tests，共 13 个动作，退出 0，零错误、零警告。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 工具链 14.38.33145，Windows SDK 10.0.19041.0。 |
| 全量无头 | `Tools\Scripts\RunHeadlessTests.bat` 完成日志与进程均退出 0，**138/138**，零失败、零警告、零漏跑、零进行中。按用例名比对，保留第 1 轮全部 135 项并新增 3 项。8 项 `HeroKill.S26.*` 及 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 均通过。运行前后 `%LOCALAPPDATA%\HeroKill` 均不存在。清除临时探针并重链后，全量再次 138/138。 [首次全量](../../../AutomationReports/Run_20261217_133344_fe6469/index.json) · [重链后全量](../../../AutomationReports/Run_20261217_133522_0c18ea/index.json) |
| 隔离反例 | 另在 `Saved/` 独立目录运行临时 UE 审核探针，1 项用例触发 4 条失败断言，复现重置失败后原主库离开活动路径、重启丢失原设置、标记落盘失败后静默建库，以及迁移前备份拒绝完整旧库。临时源码已移除并重链测试模块。[`RecoveryBoundaries` 报告](../../../AutomationReports/Run_20261217_133449_0b6baf/index.json) |
| 行数与 Git | 扫描 158 个 Git 跟踪或未忽略的手写源码，最长 992 行。Step 26 最长为存储服务 759 行，恢复模块 600 行。达到 1000 或 1500 行均为 0。工作区 `git diff --check` 与暂存区 `git diff --cached --check` 均退出 0；新增源码另做无索引空白检查，无空白诊断。未发现构建产物混入提交。 |

验证范围为本机 Windows Editor 无头、隔离目录及 SQLite 内存 DDL 验证。桌面 UI、人机历史、正式内容终验及独立发布包由后续步骤验收。

### 给执行者的下一份提示词

> 读取 CRDocs，按 `REVIEW.md` 第 2 轮记录整改 Step 26 的 `S26-R1-02`～`04`。先保证备份归档或恢复标记写入失败时主库仍可安全处理，补齐旧版本的迁移前备份和替换中断后的旧副本恢复，再落实 ACL 只读回读与 I/O 检查失败不搬库。将独立反例纳入 `HeroKill.S26.*`，保留已核销的版本保护与统计键用例。复跑 UE 5.4.3 编译、全量无头测试（含 S19B Fuzz）、单文件行数与工作区及暂存区差异检查，逐项回写 `IMPLEMENTATION.md`，更新 `STATUS.md` 为 `READY_FOR_REVIEW`，提交第 3 轮 L2 独立复审。
