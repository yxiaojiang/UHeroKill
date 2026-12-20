# 独立审核记录（REVIEW）

## Step 26 第 3 轮独立复审（2026-12-17｜Review Tier `L2`｜`REJECTED`）

基线为 Step 25 收口提交 `9483ed2`。本轮核销 `S26-R1-04`，`S26-R1-02`、`S26-R1-03` 仍各有一项 P1 阻断。已有 138 项自动化全部通过，独立隔离探针在两条恢复路径复现了 5 条失败断言。[存储契约](../../../PlanDocs/HK-CORE-001/PROPOSAL.md#L111) · [第 3 轮送审记录](IMPLEMENTATION.md) · [独立反例报告](../../../AutomationReports/Run_20261217_141150_baf1b7/index.json)

| 问题 ID | 级别／复审结论 | 已复核证据与剩余验收 |
| --- | --- | --- |
| `S26-R1-02` | `P1`／`OPEN` | **重置在归档后创建新库失败，原档未恢复至活动路径。** 已有回归通过，覆盖只读备份使预检中止，以及待恢复标记写入受阻时连续启动保留坏库。独立探针在健康库旁创建空 `player.db-journal` 并持有拒绝共享写入的只读句柄。旧库通过体检，随后新库事务返回 `disk I/O error`。解除占用后，原活动备份缺失，普通启动报告无有效备份，旧设置无法回读。调用链在归档并清理标记后直接返回 `OpenOrInitialize` 的结果，建库失败没有恢复旧路径的分支。应将失败处理覆盖到新库成功提交，按实际结果恢复旧主库、备份和原待恢复状态，明确报告恢复原位失败并保留可追踪的归档。回归需在失败后检查活动路径、普通重启及旧设置回读。 [重置流程](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L785) · [新库初始化调用](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L840) |
| `S26-R1-03` | `P1`／`OPEN` | **已验证的迁移前快照无法作为唯一有效恢复来源。** 十表 v0 迁移前快照可生成并保留原版本，目标备份共享冲突时旧副本仍在，且仅剩 `.prev` 时 V1 可恢复。后者用模拟输出验证，未触发系统返回 1177。独立探针正常升级 v0，核对留下迁移前快照，随后移除 V1 最新备份并截断活动库。启动返回 `DatabaseCorruptNoBackup`，旧设置无法回读。快照创建接受十表齐全的预期 `NeedsUpgrade` 版本，恢复候选和恢复临时副本却只接受 `Valid`。应将已支持的旧版本快照纳入校验、恢复并迁移的流程，覆盖仅剩迁移前副本时数据完整回读，同时保留高版本保护。 [迁移快照校验](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L524) · [恢复候选与临时副本校验](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L723) |
| `S26-R1-04` | `P1`／`RESOLVED` | 写拒绝 ACL 且无只读属性时，已启动服务和重启后的服务均成功回读配装，写入明确拒绝且零锁重试。持写锁启动分流正确。`quick_check` 实际注入 `SQLITE_IOERR_READ` 返回 `IoFailure`，主库原位且字节一致。槽位写入中途失败后，原配装头及三个槽位完整回滚。 [只读 VFS](../../../Source/HeroKillData/Private/Storage/HeroKillStorageReadOnlyVfs.cpp#L201) · [体检分流](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L230) · [ACL 与 I/O 回归](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L502) |

第 2 轮已核销的 `S26-R1-01`、`S26-R1-05` 对应回归继续通过。

### 独立复跑与证据边界

| 检查项 | 独立结果 |
| --- | --- |
| UE 5.4.3 编译 | `Tools\Scripts\BuildEditor.bat` 退出 0，复用最新生成目标。独立探针编译链接通过，移除后以 `-NoUBTMakefiles` 重链测试模块，退出 0。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0。 |
| 全量无头回归 | 活动送审工作区独立运行 `Tools\Scripts\RunHeadlessTests.bat`，138/138，失败、用例警告、漏跑与进行中均为 0。用例名称集合与送审报告一致，涵盖 8 项 `HeroKill.S26.*` 和 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。 [首次独立全量](../../../AutomationReports/Run_20261217_140927_1b58e1/index.json) · [移除探针后全量](../../../AutomationReports/Run_20261217_141231_5020b9/index.json) |
| 独立隔离探针 | 在 `Saved/` 的两个隔离目录调用正式存储接口，1 项用例发现 5 条失败断言，用例警告为 0。临时探针源码已移除。 [探针报告](../../../AutomationReports/Run_20261217_141150_baf1b7/index.json) |
| 行数及 Git | 按 Git 跟踪及未忽略的 `Source/`、`Tools/` 手写 `.cpp`、`.h`、`.cs`、`.py`、`.bat` 扫描 159 个文件，最长 992 行，达到 1000 或 1500 行均为 0。工作区和暂存区差异检查通过，13 个新增源码无行尾空白，Git 范围无构建产物。 |

验证环境为本机 Windows Editor 无头与隔离存储目录，运行前后真实 `%LOCALAPPDATA%\HeroKill` 不存在。桌面 UI、人机历史落库、正式内容终验及独立发布包由后续步骤验收。

### 给执行者的下一份提示词

> 读取 CRDocs，按 `REVIEW.md` 第 3 轮记录整改 Step 26 的 `S26-R1-02` 和 `S26-R1-03`。覆盖重置归档后新库事务失败时恢复旧档，以及仅剩有效迁移前快照时的恢复、迁移与原数据回读。将两个反例纳入 `HeroKill.S26.*`，保留已核销项的回归。复跑 UE 5.4.3 编译、全量无头测试（含 S19B Fuzz）、行数和 Git 差异检查。写第 4 轮送审记录前按规则归档第 1 轮，再更新 `IMPLEMENTATION.md` 和 `STATUS.md` 交独立复审。
