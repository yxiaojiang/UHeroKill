# 当前任务 — Step 26：启用内置 `SQLiteCore` 一次建齐 V1 全表、故障恢复与全量配装回归

- **审查状态**　`IDLE`
- **轮次／Review Tier**　未开始／`L2`
- **日期／分支**　2026-12-17／`main`，Step 25 已通过第 3 轮 L2 复审并完成归档与独立提交。
- **当前负责人**　Executor
- **范围**　在 `HeroKill.uproject` 启用内置 `SQLiteCore` 插件，于 `HeroKillData` 实现 `%LOCALAPPDATA%\HeroKill\player.db`（测试支持隔离临时目录）、`Logs\` 与 `Backups\` 管理；单事务一次建齐 V1 全量 10 张表；实现 L2 存储异常防护、双连接短锁退避重试、一致性备份与损坏自愈、高版本库拒绝写入；读取已存配装时重校验静态数据并精确定位失效槽位；完成四类清单全量印、冲突规则与重点组合的无头配装回归。[Step 26 计划](../.claude/Plan.md#L232)
- **前置基线**　Step 25 第 3 轮 L2 独立复审 `APPROVED`，130/130 通过（含 9 项 `HeroKill.S25.*` 与 S19B Fuzz），`S25-R1-01`～`05` 全部核销；[完整归档](archive/2026-12-17_Step25_跨来源四象限联动与等价辅槽交换审核/INDEX.md)。
- **实现约束**　`SQLiteCore` 仅引入 `Source/HeroKillData/`（`Storage/` 子目录），严禁污染 `HeroKillCore`；不触碰已近 1000 行的 `HeroKillSkillRegistry.cpp`（981 行）、`HeroKillSkillExecutor.cpp`（979 行）与 `HeroKillEventStack.cpp`（909 行）。
- **验收门禁**　全中文注释、单文件 1000/1500 行、UE 5.4.3 编译、`HeroKill.S26.*` 全量无头回归（含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`）及工作/暂存区 `git diff --check`。
- **证据边界**　桌面 UI 接入（Step 27～31）、人机闭环历史落库（Step 33）、正式清单 100% 终验（Step 34）与独立发布包（Step 35～36）仍按后续步骤验收。
- **下一步**　核查 UE 5.4.3 `SQLiteCore` 接口并实现 `HeroKillData/Storage/` V1 建表、配装持久化、故障恢复与 `HeroKill.S26.*` 回归，通过五项硬门禁后提交第 1 轮 L2 独立审核。

## 最近 3 轮索引

| 轮次 | 日期 | Review Tier | 结论 | 摘要 |
| --- | --- | --- | --- | --- |
| 尚未开始 | — | `L2` | `IDLE` | Step 26 尚未产生实施或审核记录。 |
