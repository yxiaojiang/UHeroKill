# 当前代码审查状态（STATUS）

- **状态**　**`APPROVED`（仅限 HK-CORE-012 已闭环范围：步骤 0 + 第 1 步 `1A/1B` + 第 2 步 `2A/2B` 全量 A 项 + 第 3 步切片 `3A` 全量 B 项 + 切片 `3B` 全量 C 项；第 3C～3D 步与第 4 步未开工，Step 29A 维持暂缓）** · 2026-12-30 · 分支 `codex/architecture-eval` · 基线 `143f868` · **Review Tier: `L2`**。
- **当前任务**　**`HK-CORE-012`｜Step 29A 准入前战斗内核有限整改（第 1 轮 · 第 3 步切片 3B 复审通过，待启动切片 3C）**。依 [第 3 轮定稿](../PlanDocs/HK-CORE-012/PROPOSAL.md)、[独立终审](../PlanDocs/HK-CORE-012/REVIEW.md) 与 [已采纳决定](../PlanDocs/DECISIONS.md#hk-core-012)，暂缓 `Step 29A`，按 `步骤 0 → 第 1 步（已归档 APPROVED）→ 第 2 步（2A+2B 均已归档 APPROVED）→ 第 3 步（3A+3B 均 APPROVED，3C～3D 待执行）→ 第 4 步` 受控执行。
- **本轮复审范围与结论**　独立 `L2` 复审切片 **3B（C 项）**，核销全部初审打回项与 P2（0 P0 / 0 P1 / 0 阻塞 P2）：① **`HK012-3B-01`（`RESOLVED`）**：`HKBattleFlowWindows.cpp:312-325` 已将延迟 `C03/C07/C08` 预演统一为 `CollectFilteredCandidatesForFact`（同源对齐 `CommitCardMove` 与 `HKDamageResolve`），修前 `Run_20261230_192803_811499` 复现写后封口、修后 `GroupTrickDeferredC03CostShortageBudget` 分层通过；② **`HK012-3B-02`（`RESOLVED`）**：补齐锁后禁用概率源不重掷/不改锁值/`Skill` 随机流不推进、万箭匹配正例、后装 `C03` 不追溯、写前预算差一不扣授权/不抽样与仅单窗对照、嵌套五谷误选 `ParentB` 拒绝保原号重试、首人无懈余池不减与短堆对照；③ **`P2-1`（`RESOLVED`）**：`HKTrickFlow.cpp:623-628` 消除 `PushFrame` 失败路径双释放隐患；④ 核查 `切片 3A 初审` 已完整归档至 [`archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/`](archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/INDEX.md)，活动区恰留 3 轮。详见 [REVIEW.md](REVIEW.md#hk-core-012-第-1-轮切片-3b-复审hk012-3b-0102-根治验收与-c-项闭环2026-12-30review-tier-l2)。
- **同版门禁摘要**　修前失败 `Run_20261230_192803_811499`（`3/4`，`19:28:19`）属实；核心源码 `19:28:34` → `Core.dll` `19:29:32`；测试源码 `19:30:47` → `Tests.dll` `19:30:52`；定向 `Run_20261230_193053_0aeff9`（**4/4**，`19:31:06`）；全量 `Run_20261230_193112_78c27c`（**`528/528`**，`19:32:02`，0 失败 0 警告 0 漏跑，相对 3B 初版 527 精确新增 1 项、0 缺失）；独立复跑 `StaticGuard.bat` 退出码 `0`（294 文件、最长 990 行、`ERROR 0 / WARN 0 / INFO 13`，全 `Kernel/` 81 文件 `< 800` 行，最长 `HKKernelWritePoints.cpp` 781）；`git diff --check` 与 `git diff --cached --check` 均为 `0`。
- **上一验收**　[HK-CORE-012 切片 3B 复审（APPROVED）](REVIEW.md#hk-core-012-第-1-轮切片-3b-复审hk012-3b-0102-根治验收与-c-项闭环2026-12-30review-tier-l2)（2026-12-30）· [切片 3A 复审（APPROVED）](REVIEW.md#hk-core-012-第-1-轮切片-3a-复审hk012-3a-0102-根治验收与-b-项闭环2026-12-30review-tier-l2)（2026-12-30）· [切片 3A 初审归档（REJECTED）](archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/INDEX.md)（2026-12-30）。
- **边界与延期**　严守 [HK-CORE-010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md) 与 `Plan.md` 八条防跑偏铁律。未进入 3C～3D，未执行 `git commit`。[延期清单](DEFERRED.md) 维持登记 `M5-R1-03`、`M5-R8-10` 与 Step 39 的 `M2-D05`。
- **下一步**　启动 **HK-CORE-012 第 3 步切片 3C（D 项：逐席私密选项派生令牌，删 `NextPrivateOpaqueToken`，含 `012-R3-N4` 越界保护与三席双局差分）**；遵守规则第 9 条先抓修前失败报告再改生产代码，严控全 `Kernel/` `< 800` 行；最旧一轮 `切片 3A 复审` 已归档至 [`archive/2026-12-30_HK-CORE-012_切片3A复审通过/`](archive/2026-12-30_HK-CORE-012_切片3A复审通过/INDEX.md)，当前活动区留 2 轮，供 3C 送审写入第 3 轮并置 `READY_FOR_REVIEW`。

## 最近三轮

| 任务 | 日期 | L2 结论 | 记录 |
| --- | --- | --- | --- |
| HK-CORE-012 第 1 轮（切片 3B 复审） | 2026-12-30 | **`APPROVED`**（`HK012-3B-01`/`02` 与 `P2-1` 全 `RESOLVED`，C 项闭环，全量 528/528） | [REVIEW.md](REVIEW.md) · [IMPLEMENTATION.md](IMPLEMENTATION.md) |
| HK-CORE-012 第 1 轮（切片 3B 初审） | 2026-12-30 | **`REJECTED`**（`HK012-3B-01`/`02` P1 `OPEN`，五谷帧栈主体与全量 527/527 门禁通过） | [REVIEW.md](REVIEW.md) · [IMPLEMENTATION.md](IMPLEMENTATION.md) |
| （已归档）HK-CORE-012 第 1 轮（切片 3A 复审） | 2026-12-30 | **`APPROVED`**（`HK012-3A-01`/`02` 与 2 项 P2 全 `RESOLVED`，B 项闭环，全量 524/524） | [归档 INDEX.md](archive/2026-12-30_HK-CORE-012_切片3A复审通过/INDEX.md) |

[历史索引](archive/INDEX.md)
