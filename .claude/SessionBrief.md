# SessionBrief — HeroKill

2026-12-30 · **`HK-CORE-012` 第 1 轮已通过步骤 0 + 第 1 步（`1A/1B`，`509/509`）+ 第 2 步（`2A/2B` 全量 A 项，`518/518`）+ 第 3 步切片 `3A`（全量 B 项，`524/524`）+ 切片 `3B`（全量 C 项，`528/528`）；当前活跃任务切换为切片 `3C`（D 项：逐席私密选项派生令牌，删 `NextPrivateOpaqueToken`，含 `012-R3-N4` 越界报错通道与三席双局差分）**。`Step 29A` 维持暂缓；分支 `codex/architecture-eval`，已验收总进度维持 **85 个正式验收点中 39 已完成、46 待执行**。

## 当前已闭环进展与 3C 焦点

- **已通过（全部不可回退，前序轮次均已归档）**：
  - 第 1 步（`1A/1B`，`509/509`）：职责拆分 + `TryStart` 重开清理（[归档](../CRDocs/archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/INDEX.md)）。
  - 第 2 步 `2A/2B`（A 项，`514/514` → `518/518`）：全量 11 处摸牌入口接可挂起 `D04` 与回执消费、`M11→M12→M06→D05`、两段式舍身与两类暂存无普通 `D05`、闭合 4 处同步断点与 `012-R3-N1`（[2B 归档](../CRDocs/archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/INDEX.md)）。
  - 第 3 步 `3A`（B 项，`524/524`）：`ClaimSettlementBaseCard` 走真实获得子树、`M09` 有效异席原主、5+3 `false` 分支留证与 6 处收口、雷爆死亡回收与无懈传雷守卫（[3A 复审归档](../CRDocs/archive/2026-12-30_HK-CORE-012_切片3A复审通过/INDEX.md)）。
  - 第 3 步 `3B`（C 项，`528/528`，`Run_20261230_193112_78c27c`）：五谷池帧栈化（删全局 `ActiveHarvestPool`，`GetActiveHarvestPool()` 读栈顶五谷帧）、群攻写前联合预留与冻结 `C03/C07/C08` 延迟窗（预演同源 `CollectFilteredCandidatesForFact`）、非群攻 `M07/M13→C03` 顺序与锁后变更不重掷（[REVIEW.md](../CRDocs/REVIEW.md)）。
- **当前切片 3C 必做范围（`HK-CORE-012` D 项 + `012-R3-N4`）**：`OpenFlowRequest` 仅对 `NullifyRespond`/`DirectAssignSelect` 按 `(uint64(RequestSeq) << 16) | (OptionIdx + 1)` 派生 `OpaqueToken`，彻底删除 `NextPrivateOpaqueToken` 及初始化；保留 `NextPrivateRequestSeq` 与公共盲选映射；请求号 ≤ 48 位、选项 ≤ 65535 项越界报错禁截断；保留实体授权与旧局/旧号/旧盲选令牌拒绝；三席双局差分（席 1 普通暗牌与未公开无懈互换）。
- **后续未开始**：切片 `3D`（E 项 164 项真实归属与 `C06` 边界）→ 第 4 步同版五项门禁终审 → 解冻 `Step 29A`。

## 当前 `Kernel/` 关键行数与避坑提醒

1. **行数红线（全 81 文件严格 `< 800`，`StaticGuard.py` 口径）**：最长 `HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKSpecialInteractionFlow.cpp` **772**、`HKStrikeResolve.cpp` **771**、`HKTurnPhaseKernel.cpp` **768**、`HKTrickFlow.cpp` **693**、`HKBattleFlowKernel.cpp` **650**、`HKBattleFlowKernel.h` **742**、`HKBattleFlowWindows.cpp` **639**。
2. **3C 硬约束**：① `CRDocs` 活动区已归档 `3A 复审`（留 `3B 复审`、`3B 初审` 2 轮），3C 送审可写为第 3 轮；② 遵守规则第 9 条先抓修前失败报告再改生产代码；③ 禁止静默截断或留空请求，不新增私密令牌鉴权。
3. **口径与延期边界**：严守 [010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[Rules 第 9 条](Rules.md#L68)、[Plan.md 八条铁律](Plan.md) 与 [延期清单](../CRDocs/DEFERRED.md)（`M5-R1-03`、`M5-R8-10`、`M2-D05`）。

## 快速索引

- [详细计划与防跑偏清单](Plan.md) · [计划归档](Plan-archive.md) · [稳定契约](ProjectMemory.md) · [审查状态](../CRDocs/STATUS.md) · [审核记录](../CRDocs/REVIEW.md) · [执行记录](../CRDocs/IMPLEMENTATION.md) · [已采纳决定](../PlanDocs/DECISIONS.md#hk-core-012) · [第 3 轮定稿](../PlanDocs/HK-CORE-012/PROPOSAL.md) · [独立终审](../PlanDocs/HK-CORE-012/REVIEW.md)。
