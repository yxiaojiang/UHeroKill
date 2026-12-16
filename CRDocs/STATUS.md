# 当前任务 — Step 23：主印与辅印定义加载、品质等级表、绑定作用域与四类修正模型

- **状态**　`IDLE`
- **轮次／Review Tier**　未开始／`L2`
- **日期／分支**　2026-12-16／`main`，Step 22 已完成并归档，Commit `25b4e6e`
- **执行者／独立审核者**　Executor／Reviewer
- **当前负责人**　Executor
- **范围**　建立主印与辅印静态定义、品质等级表、适用英雄和绑定作用域，以及 `Probability`、`NumericParam`、`QuotaCostCondition`、`AppendedSubEffect` 四类修正模型。接入主印来源实时绑定校验，解决 `S19B-D01`。
- **启动约束**　`HeroKillSkillExecutor.cpp` 当前 984 行，`HeroKillSkillRegistry.cpp` 当前 943 行。印定义、解析和修正计算优先放入 `Source/HeroKillCore/*/Seals/` 与 `HeroKillData`，不向两个临界文件追加业务分支。
- **当前材料**　Step 02 已有 DEMO 主印/辅印 JSON 与清单。正式内容仍待后续冻结，演示数据不计入 V1 正式覆盖率。
- **下一步**　完成模块职责拆分记录、纯值模型和数据快照接入，再补 `HeroKill.S23.*` 加载与负例回归。

## 最近 3 轮审核记忆

| 轮次 | 日期 | 结论 | 入口 |
| --- | --- | --- | --- |
| 尚未开始 | — | `IDLE` | — |
