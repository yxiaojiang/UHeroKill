# 当前任务 — Step 25：主印、辅印跨来源四象限联动与等价辅槽交换不变性

- **审查状态**　`IDLE`
- **轮次／Review Tier**　未开始／`L2`
- **日期／分支**　2026-12-17／`main`，Step 24 已完成独立提交并归档。
- **当前负责人**　Executor
- **范围**　接通辅印 `NumericParam`、`QuotaCostCondition`、`AppendedSubEffect` 三类修正的运行时结算；验证英雄自带技能、主印授予技能和辅印在双方成败、目标存活/阵亡场景下的四象限联动，以及等价辅槽交换不变性。[Step 25 计划](../.claude/Plan.md#L222)
- **前置基线**　Step 24 第 2 轮 L2 独立复审 `APPROVED`，121/121 通过，`S24-R1-01`～`04` 与 `S19B-D01` 全部核销；[完整归档](archive/2026-12-17_Step24_印槽装卸隔离与主辅印绑定审核/INDEX.md)。
- **实现约束**　新增辅印运行时逻辑优先放在 `Source/HeroKillCore/{Public,Private}/Seals/`；`HeroKillSkillExecutor.cpp` 当前 990 行、`HeroKillSkillRegistry.cpp` 当前 952 行，避免突破 1000 行预警线。
- **验收门禁**　保持中文注释、单文件 1000/1500 行、UE 5.4.3 编译、全量无头回归（含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`）及工作/暂存区 `git diff --check`。
- **证据边界**　正式清单覆盖率、SQLiteCore 持久化、桌面 UI 与独立发布包仍按 Step 26～36 验收，不由本步提前宣称。
- **下一步**　先完成 `Seals/` 接入评估和最小夹具，再实现 `HeroKill.S25.*` 回归并提交第 1 轮 L2 审核。

## 最近 3 轮索引

| 轮次 | 日期 | Review Tier | 结论 | 摘要 |
| --- | --- | --- | --- | --- |
| 尚未开始 | — | `L2` | `IDLE` | Step 25 尚未产生实施或审核记录。 |
