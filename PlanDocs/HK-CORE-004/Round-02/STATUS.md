# 当前计划讨论状态

- **Topic ID**　`HK-CORE-004` · 正式内容接入前的局部重构与验收顺序
- **Round**　2
- **Review Tier**　`L2`（默认）
- **Status**　`CONVERGED`
- **Current owner**　用户（决定是否采纳）
- **Last updated at**　2026-12-20
- **Last decision**　[HK-CORE-003](../../DECISIONS.md#L91) 仍为已采纳基线。004 尚未采纳，[Step 26 第 5 轮复审](../../../CRDocs/STATUS.md) 仍为 `REJECTED`。

## 当前交接说明

- **本轮结论**　[第 2 轮独立审核](REVIEW.md) 核定 `004-R1-01～03` 全部闭合，无剩余 `L2` 阻塞项，状态收敛为 `CONVERGED`，交由用户决定是否采纳。
- **方案基线**　[第 2 轮提案](PROPOSAL.md) · [第 2 轮审核](REVIEW.md) · [第 1 轮快照](../../HK-CORE-004/Round-01/STATUS.md)。保留 `Step 26～39` 主编号并增设 `28A`／`28B`（共 16 个独立 `L2` 提交点），单将双模式配装校验提前至 Step 27 前半段，五个 `900+` 行大文件按职责拆至独立编译单元，完整保留 `HK-CORE-003` 全部既有验收口径。
- **下一步**　等待用户确认是否采纳。若用户采纳，由指定收口方按 [README](../../README.md) 写入 [DECISIONS.md](../../DECISIONS.md)、归档 `HK-CORE-004` 全量稿件至 `PlanDocs/HK-CORE-004/`、恢复顶层入口为 `IDLE`，并同步更新 [`.claude/Plan.md`](../../../.claude/Plan.md) 与项目记忆；采纳与启动代码整改仍分开执行，获准恢复实施后首个停点仅做 Step 26 第 6 轮整改（先归档 `CRDocs` 第 3 轮，仅闭 `S26-R1-03`）。

### 用户采纳用语

> 我采纳这份方案，按 PlanDocs 规则记录决定并更新计划。
