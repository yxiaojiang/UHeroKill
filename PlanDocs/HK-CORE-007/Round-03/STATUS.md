# 当前计划讨论状态

- **Status**　`CONVERGED`
- **Topic**　`HK-CORE-007`
- **Round**　3（终轮）
- **Review Tier**　`L2`
- **Last updated at**　2026-12-23
- **Current owner**　用户（采纳裁定及试点量化阈值确认）
- **Worktree**　`D:\TEmp\HeroKill-ArchitectureEval`
- **Branch**　`codex/architecture-eval`
- **Baseline**　`b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`
- **Proposal**　[第 3 轮提案](PROPOSAL.md) · [内核设计与 123 迁移蓝图](HK-CORE-007/KERNEL_DESIGN.md) · [研究](HK-CORE-007/RESEARCH.md) · [需求覆盖与 732 行承接](HK-CORE-007/REQUIREMENTS.md) · [验证与成本](HK-CORE-007/VALIDATION.md)
- **Review**　[第 3 轮 L2 独立终审及调整后顺序](REVIEW.md)
- **Previous Round**　[第 2 轮归档](HK-CORE-007/Round-02/REVIEW.md) · [第 1 轮归档](HK-CORE-007/Round-01/REVIEW.md)

第三轮独立终审 `CONVERGED`，推荐采纳修订 B-Clean 路线（留稳定底座、深入参考 123 六大核心机制、以 HeroKill 规则实现原生 C++ 战斗内核，先 M0 后 M1）。重新核实 123 三个核心调度文件与 GPL v3 参考仓 SHA256 一致并复现真实 Lua 调度探针。行为规格借鉴和 C++ 独立实现方向成立，具体文件直接迁入授权仍须逐文件确认。

- `007-R2-01/02/04/05` 方案层核销；M0/M1 作为实际实施与验收前置，未提前核销业务成绩。
- `007-R2-03` 测试发现与 732 行承接方向核销，独立审核按 `007-R3-01` 调整阶段测试迁入顺序。41/12/53/21/1 为初步迁移组，真实跨业务用例按首次具备全部前提的里程碑完整核销；M2/M3 不能用受控事实充抵 M4/M5 才具备的真实攻防、无懈、判定及生命联动断言，174 名与 732 行原要求一条不减。采纳时以 REVIEW 的调整后顺序为准。
- **本轮独立实测**　StaticGuard `ERROR 0 / WARN 0 / INFO 38`；[全量复跑](../AutomationReports/Run_20261223_115125_e11301/index.json) 177/177、0 失败、0 警告、0 漏跑，Host 校验和 S19B 模糊回归均恢复绿色。原型仍在发现目录，两次历史 Host 失败仍需经 M0 基线复验确认。

本轮仅回写 REVIEW 与 STATUS，未修改生产代码、Tools、正式 Plan、DECISIONS 或旧测试。`D:\TEmp\HeroKill-28C01` 第 4 轮候选仍为 `READY_FOR_REVIEW`，Step 29 继续 `BLOCKED` 保全。正式 Plan 仍为 90 验收点、32 已完成、58 待执行。

**下一步**　由用户决定是否采纳第 3 轮提案及终审核定顺序，并确认 M1 性能建议阈值。如采纳，按 PlanDocs 规则记录 DECISIONS、归档全部轮次、保全候选、更新正式 Plan（登记 M0、M1～M6 及逐名逐行承接），继而启动 M0。M0 移出原型、重编并取得批准 174/174 全绿后方可启动 M1 的 5～8 有效人日计时。M1 独立 L2 达标及用户 Go 后再启动 M2。
