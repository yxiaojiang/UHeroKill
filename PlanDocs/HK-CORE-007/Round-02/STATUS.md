# 当前计划讨论状态

- **Status**　`CHANGES_REQUESTED`
- **Topic**　`HK-CORE-007`
- **Round**　2
- **Review Tier**　`L2`
- **Last updated at**　2026-12-23
- **Current owner**　提案方（Antigravity，第 3 轮修订）
- **Worktree**　`D:\TEmp\HeroKill-ArchitectureEval`
- **Branch**　`codex/architecture-eval`
- **Baseline**　`b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`
- **Proposal**　[第 2 轮提案](PROPOSAL.md) · [内核与 1 周试点设计](HK-CORE-007/KERNEL_DESIGN.md) · [研究](HK-CORE-007/RESEARCH.md) · [需求覆盖](HK-CORE-007/REQUIREMENTS.md) · [验证与成本](HK-CORE-007/VALIDATION.md)
- **Review**　[第 2 轮独立 L2 审核](REVIEW.md)
- **Previous Round**　[第 1 轮归档](HK-CORE-007/Round-01/REVIEW.md)

第 2 轮独立审核认可保留已验收底座、隔离建设单一 C++ 调度器且前置 1 周 B437 试点的方向。用户补充要求深入借鉴 `D:\Soft\LanChat\ReceivedFiles\123` 核心战斗逻辑，尽量用 C++ 表达成熟机制，避免无谓从零设计。独立核对 123 源码和探针，复现嵌套恢复、全局优先级及中止清理，发现其三个调度文件与参考 GPL v3 FreeKill 仓库字节一致。第 3 轮须落实行为机制借鉴和 HeroKill 规则适配，逐文件直接迁入需确认兼容授权。

- `007-R2-01`　明确 123 的核心流程、C++ 适配映射与参考边界。
- `007-R2-02`　细化试点真实通用路径、预算预留、请求/终局和 Go/No-Go 验收。
- `007-R2-03`　统一 182/185 等测试发现口径，建立 174 名及 159 行承接映射，回归逐阶段迁入。
- `007-R2-04`　校正单将配装能力查询依赖、保留/替换清单及跨层联验。
- `007-R2-05`　M1 前重建稳定全绿基线。StaticGuard 0 错 0 警；本轮全量两次均 176/177，`HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 失败（WinError 10053），其余全部通过，含 S19B 模糊回归及 3 项原型。报告 [首次](../AutomationReports/Run_20261223_113025_6fe102/index.json) 与 [复跑](../AutomationReports/Run_20261223_113110_7db37c/index.json)。

原 `D:\TEmp\HeroKill-28C01` 第 4 轮候选继续为 `READY_FOR_REVIEW`，Step 29 继续 `BLOCKED` 保全。正式 Plan 仍为 90 验收点、32 已完成、58 待执行。审核只回写 REVIEW 与 STATUS，未修改生产代码、正式 Plan 或 DECISIONS。

**下一步**　提案方先按 PlanDocs 规则归档第 2 轮材料，逐条回应 `007-R2-01～05`，形成第 3 轮提案与交接。基线工具问题可作为独立前置门禁核实解决。第 3 轮独立审核后由用户裁定是否采纳并启动 M1，保留试点失败回退基线的路径。
