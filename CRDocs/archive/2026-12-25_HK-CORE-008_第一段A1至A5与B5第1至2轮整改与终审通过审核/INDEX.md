# 归档索引 · HK-CORE-008 第一段（A1～A5、B5）第 1～2 轮整改与终审通过审核（2026-12-25）

- **任务编号**：`HK-CORE-008` 第一段（M5 前独立跨阶段整改：判定返回保护、A1、A5、S2 拆分、B5、A3、A2 及雷伤归属、A4）
- **审核等级**：`L2`（中等级）
- **轮次**：第 1～2 轮（第 1 轮 `REJECTED`，指出 `008-R1-01`、`008-R1-02` P1 与 `008-R1-03` P2；第 2 轮 `APPROVED`，三项全部 `RESOLVED`，无新增问题）
- **日期**：2026-12-25
- **结论**：第 2 轮独立 L2 复审 **`APPROVED`**（0 P0／0 P1／0 P2）。分支 `codex/architecture-eval`，整改起点 `e0ae566`，第 1 轮终点 `49c6457`，第 2 轮终点 `6edabc0`，业务基线 `37d3cdf`。原工程 UE 5.4.3 编译退出 0，独立全量回归 **390/390 全绿**（[HK008_R2Review/index.json](../../../AutomationReports/HK008_R2Review/index.json)，含 376 基线、14 项新增及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`），原始探针复验通过（[HK008_R2Review_probe/index.json](../../../AutomationReports/HK008_R2Review_probe/index.json)），`StaticGuard` `ERROR 0 / WARN 0 / INFO 40`，`git diff --check` 零报错。
- **跨阶段承接边界**：[`DEFERRED.md`](../../DEFERRED.md) 保持 `M2-D03`～`M2-D05` 不变；本段仅限截至 A4 的隔离内核与自动化夹具。第二段 A6、B1/B2、A7 与后续 Step M5、正式牌库、实机及 Shipping 按原计划承接。
- **归档原因**：HK-CORE-008 第一段已获第 2 轮独立 L2 终审批准，启动第二段前按三轮与任务切换规则完整归档。
- **检索关键词**：`HK-CORE-008`、`第一段`、`APPROVED`、`008-R1-01`、`008-R1-02`、`008-R1-03`、`A1`、`A2`、`A3`、`A4`、`A5`、`B5`、`S2`、`390/390`

## 原始文件

- [`STATUS.md`](STATUS.md) — 第 2 轮终审批准状态快照
- [`REVIEW.md`](REVIEW.md) — 第 1～2 轮独立复审记录
- [`IMPLEMENTATION.md`](IMPLEMENTATION.md) — 第 1～2 轮执行与自测记录
