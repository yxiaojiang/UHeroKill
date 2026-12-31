# SessionBrief — HeroKill

2026-12-31 · **`HK-CORE-012` 第 1 轮已通过步骤 0 + 第 1 步（`1A/1B`，`509/509`）+ 第 2 步（`2A/2B` 全量 A 项，`518/518`）+ 第 3 步切片 `3A`（B 项，`524/524`）+ `3B`（C 项，`528/528`）+ `3C`（D 项与 `012-R3-N4`，`531/531`）；当前活跃任务切换为切片 `3D`（E 项：164 项真实归属、`012-R3-N5` 多分支全集合自动守门与 `C06` 未完成边界）**。`Step 29A` 维持暂缓；分支 `codex/architecture-eval`，已验收总进度维持 **85 个正式验收点中 39 已完成、46 待执行**。

## 当前已闭环进展与 3D 焦点

- **已通过（全部不可回退，前序轮次均已归档）**：
  - 第 1 步（`1A/1B`，`509/509`）：职责拆分 + `TryStart` 重开清理。
  - 第 2 步 `2A/2B`（A 项，`518/518`）：全量 11 处摸牌入口接可挂起 `D04` 与回执消费、`M11→M12→M06→D05`、两段式舍身与无普通 `D05`。
  - 第 3 步 `3A`（B 项，`524/524`）：`ClaimSettlementBaseCard` 走真实获得子树、`M09` 有效异席原主、5+3 `false` 分支留证与 6 处收口、雷爆死亡回收与无懈传雷守卫。
  - 第 3 步 `3B`（C 项，`528/528`）：五谷池帧栈化、群攻写前联合预留与冻结 `C03/C07/C08` 拆窗、非群攻 `M07/M13→C03` 顺序与锁后变更不重掷。
  - 第 3 步 `3C`（D 项 + `012-R3-N4`，`531/531`，`Run_20261230_194930_3c3c20`）：删 `NextPrivateOpaqueToken`、`OpenFlowRequest` 按 `(RequestSeq << 16) | (OptIdx + 1)` 派生、48 位/65535 项越界 `SealFault(InvalidFrameState)`、三席双局差分通过（[REVIEW.md](../CRDocs/REVIEW.md)）。
- **当前切片 3D 必做范围（`HK-CORE-012` E 节 + `012-R3-N5`）**：修正 `HKAtomicCatalog.cpp` 29 条缺 `F` 与全部写点错指；单字符串 `WritePointOwner` 取共用写点或常规主流程代表；升级 `HeroKillM6Batch7AuditTest` 校验 164 项唯一、无缺漏、完整类名含 `F`、方法名精确相等、代表属于分支集合（含 `T05、C10～13、D07、M03/04/06/11/12/18、S03、S09` 及 `012-R3-N5` 补充的 `G05、G07/G08、T01、H13、S02`）；核 `G01` 委托与 `H16/L12` 夹具标注；如实单列 `C06` 未完成边界（禁虚构提供动作或靠改字符串核销）。
- **后续未开始**：第 4 步同版五项门禁终审（可顺手清理 `3C` 非阻塞 P2：`Seat0AssignSnaps`/`BlindTok`）→ 解冻 `Step 29A`。

## 当前 `Kernel/` 关键行数与避坑提醒

1. **行数红线（全 81 文件严格 `< 800`，`StaticGuard.py` 口径）**：最长 `HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKStrikeResolve.cpp` **771**、`HKSpecialInteractionFlow.cpp` **771**、`HKTurnPhaseKernel.cpp` **768**、`HKLoadoutFlow.cpp` **764**、`HKBattleFlowKernel.h` **746**、`HKBattleFlowCardIO.cpp` **744**。
2. **3D 硬约束**：① `CRDocs` 活动区已归档 `3B 初审`（留 `3C 审核`、`3B 复审` 2 轮），3D 送审可写为第 3 轮；② 先抓修前失败报告再改 `HKAtomicCatalog.cpp`；③ 禁止虚构 `C06` 或仅改字符串核销。
3. **口径与延期边界**：严守 [010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[Rules 第 9 条](Rules.md#L68)、[Plan.md 八条铁律](Plan.md) 与 [延期清单](../CRDocs/DEFERRED.md)（`M5-R1-03`、`M5-R8-10`、`M2-D05`）。

## 快速索引

- [详细计划与防跑偏清单](Plan.md) · [计划归档](Plan-archive.md) · [稳定契约](ProjectMemory.md) · [审查状态](../CRDocs/STATUS.md) · [审核记录](../CRDocs/REVIEW.md) · [执行记录](../CRDocs/IMPLEMENTATION.md) · [已采纳决定](../PlanDocs/DECISIONS.md#hk-core-012) · [第 3 轮定稿](../PlanDocs/HK-CORE-012/PROPOSAL.md) · [独立终审](../PlanDocs/HK-CORE-012/REVIEW.md)。
