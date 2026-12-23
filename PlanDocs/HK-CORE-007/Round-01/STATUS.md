# 当前计划讨论状态

- **Status**　`CHANGES_REQUESTED`
- **Topic**　`HK-CORE-007`
- **Round**　1
- **Review Tier**　`L2`（默认）
- **Last updated at**　2026-12-23
- **Current owner**　提案方（按第 1 轮 REVIEW 修订；或由用户直接裁定）
- **Worktree**　`D:\TEmp\HeroKill-ArchitectureEval`
- **Branch**　`codex/architecture-eval`
- **Baseline**　`b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`
- **Proposal**　[第 1 轮提案](PROPOSAL.md) · [研究](HK-CORE-007/RESEARCH.md) · [需求覆盖](HK-CORE-007/REQUIREMENTS.md) · [验证与成本](HK-CORE-007/VALIDATION.md)
- **Review**　[第 1 轮独立审核](REVIEW.md)

独立审核者已完成第 1 轮 `L2` 复核（含三项上游源码/许可/探针复验、HeroKill 源码与规模重算、StaticGuard 与 3/3 定向 + 177/177 全量无头回归独立重跑）。大方向成立（排除路线 C，局部重构 A 优于整核重写 B），但提出 3 项实质修订意见：`007-R1-01`（补齐路线 A 与已采纳 28C/路线 D 的结构差异、同口径成本估算与 `28C-01` 处置）、`007-R1-02`（明确试点为“真实 Battle 入口 + 最小隔离规则定义”，消除与 `b5e5d38` 尚无正式 29K/32C 的口径冲突）、`007-R1-03`（步骤 4 前置“唯一推进循环 + 旧处理器单步适配”并明确 `HeroKillBattle.h` 969 行拆分边界），另附 3 处计数/细节勘误与 2 条非阻塞备注。

原 `D:\TEmp\HeroKill-28C01` 第 4 轮候选继续保留在 `READY_FOR_REVIEW`，原工作树 Step 29 继续保持 `BLOCKED` 保全态。当前正式计划仍是 90 验收点、32 已完成、58 待执行，未作任何修改。最近采纳决定为 [HK-CORE-005 第 3 轮](HK-CORE-005/STATUS.md) 和 [HK-CORE-006 第 3 轮](HK-CORE-006/STATUS.md)。

**下一步**　提案方按 [REVIEW.md](REVIEW.md) 归档第 1 轮并逐条修订进入第 2 轮复核；或由用户结合第 1 轮审核意见直接裁定路线与 `28C-01` 处置。采纳前不修改正式 Plan、DECISIONS 与业务代码。
