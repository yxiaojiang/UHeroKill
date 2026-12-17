# Step 26 实施与自测记录（IMPLEMENTATION）

> 当前任务为 Step 26，Step 25 的完整实施、审核和延期项记录见 [归档索引](archive/2026-12-17_Step25_跨来源四象限联动与等价辅槽交换审核/INDEX.md)。

## Step 26 启动记录（2026-12-17）

- **前置状态**　Step 25 第 3 轮 `L2` 独立复审已 `APPROVED`，独立全量复跑 130/130 通过，`S25-R1-01`～`05` 已全部核销并完成独立提交与归档。
- **计划范围**　
  1. 在 `HeroKill.uproject` 启用内置 `SQLiteCore` 插件，在 `HeroKillData` 构建 `Storage/` 管理 `%LOCALAPPDATA%\HeroKill\player.db`（支持测试注入隔离目录）、`Logs\` 与 `Backups\`；
  2. 单事务一次建齐 V1 全量表：`SchemaVersions`、`PlayerProfiles`、`GameSettings`、`HeroLoadouts`、`LoadoutSeals`（`(LoadoutId, SlotIndex)` 唯一）、`CustomDecks`、`CustomDeckCards`、`BattleRecords`（`BattleId` 唯一）、`BattleActions`（`(BattleId, ActionSeq)` 唯一）、`SkillStatistics`；
  3. 落实 L2 存储异常防护（自动建目录、不可写报错并保留内存态、双连接短锁退避重试与失败回滚、一致性备份与损坏自动恢复、高版本库拒绝写入）；
  4. 回读已存方案时重走当前静态数据校验并精确指出失效槽位（保留原方案供修复），完成当前版四类清单逐印、逐冲突规则与重点组合无头配装回归（`HeroKill.S26.*`）。
- **未开始项**　尚未修改 `HeroKill.uproject` 与 `HeroKillData` 源码，尚未产生 `HeroKill.S26.*` 回归报告；完成实现并通过五项门禁后更新本记录，再交第 1 轮 L2 独立审核。
