# 归档审核记录（切片 3A 复审）

## HK-CORE-012 第 1 轮（切片 3A 复审：`HK012-3A-01`/`02` 根治验收与 B 项闭环｜2026-12-30｜`Review Tier: L2`）

- **结论**：**`APPROVED`（仅限当前已闭环范围：步骤 0 + 第 1 步 `1A/1B` + 第 2 步 `2A/2B` 全量 A 项 + 第 3 步切片 `3A` 全量 B 项；`HK012-3A-01`、`HK012-3A-02` 全部 `RESOLVED`，2 项 P2 均已收口，0 P0 / 0 P1 / 0 阻塞 P2）**。
- **审核口径**：严格按 **`Review Tier: L2`**、[HK-CORE-010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[项目规则第 9 条](../.claude/Rules.md#L68)与 [HK-CORE-012 第 3 轮定稿](../PlanDocs/HK-CORE-012/PROPOSAL.md)（B 节）独立复核。本轮只做独立审查，不修改业务代码与测试代码；切片 **3B～3D** 与第 4 步尚未开工，`Step 29A` 继续维持暂缓，直至 HK-CORE-012 全部 4 步闭环通过 L2 终审。
- **三轮归档核对**：核查执行者提交整改前已将最旧一轮 `切片 2A 复审` 完整归档至 [`archive/2026-12-30_HK-CORE-012_切片2A复审通过/`](archive/2026-12-30_HK-CORE-012_切片2A复审通过/INDEX.md)（`INDEX.md`、`IMPLEMENTATION.md`、`REVIEW.md` 齐全且已登记至 `archive/INDEX.md`）；写入本轮 `切片 3A 复审` 后 `REVIEW.md` 活动区恰为 **3 轮**（`3A 复审`、`3A 初审`、`2B`），符合三轮上限；进入切片 **3B** 送审写入第 4 轮前请先按规则归档最旧一轮 `切片 2B`。

### 原打回项与 P2 核销清单

| 问题 ID | 原级别 | 复审状态 | 独立代码与报告核查证据 |
| --- | --- | --- | --- |
| **`HK012-3A-01`** | **P1** | **`RESOLVED`** | **修前复现属实**：实核 `AutomationReports/Run_20261230_180707_105087/index.json`（`18:07:22`），`HeroKill.HK012.3A.ThunderDeathInM18WindowRecyclesSettlement` 精确复现 `手捧雷已回收至弃牌堆 == false` 与 `结算区彻底清空无滞留 == false`。<br>**代码治本核验**：[HKDelayedFlow.cpp:549-566](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L549-L566) 在 `bPendingThunderDamage` 的 `!IsSeatAlive(Ctx->OwnerSeat)` 分支补齐 `RecycleSettlementCardsForEvent(Ctx->ItemEventId, Ctx->OwnerSeat, RecycleErr, true)`，并具备 `if (Outcome != EHKBattleOutcome::Faulted) SealFault` 防覆写及 `Faulted / Terminal / HasPushedChildAbove / Pools.Delayed.Find` 完整守卫。<br>**修后回归**：3 席非终局死亡用例验证席 1 在 `M17` 窗口内阵亡、对局保持 `InProgress`、手捧雷已进入弃牌堆、`GetSettlementPile().IsEmpty()`、`H07 == 1`（无重复雷伤）、回合正常轮转至席 2 且实体守恒。 |
| **`HK012-3A-02`** | **P1** | **`RESOLVED`** | **修前复现属实**：实核 `AutomationReports/Run_20261230_180621_821196/index.json`（`18:06:41`），`HeroKill.HK012.3A.NullifiedThunderPassSuspendsBeforeJ11AndJ10` 精确复现首停错为 `SK_3A_PASS_J11` 且 `M17` 挂起期间 `J11` 已提前为 `1`。<br>**代码治本核验**：[HKDelayedFlow.cpp:370-397](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L370-L397) 将 `Faulted / Terminal / HasPushedChildAbove / Pools.Delayed.Find` 守卫统一收口至雷（`PassThunder`）与非雷（`DelayedNegatedDiscard`）两条无懈抵消分支之后，并同步在判定未中 `PassThunder` 分支（第 480–481 行）补齐 `Pools.Delayed.Find` 世代重取。<br>**修后回归**：用例验证无懈抵消传雷先停 `SK_3A_PASS_M17`（`J11 == 0, J10 == 0`），恢复后再停 `SK_3A_PASS_J11`（`J11 == 1, J10 == 0`），最终仅传递至席 1 一次且实体守恒；并同步覆盖判定未中传雷 `M17 → J11/J10` 对照。 |
| **P2-1 / P2-2** | **P2** | **`RESOLVED`** | **故障码防覆写**：修前报告 `Run_20261230_180621_821196` 确认 `RecycleBudgetFaultPreservesCode` 失败；现 [HKDelayedFlow.cpp:313,513,555](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L313)、[HKNullifyFlow.cpp:47](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L47) 与 [HKSpecialInteractionFlow.cpp:365](../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L365) 已统一改为 `if (Outcome != EHKBattleOutcome::Faulted) SealFault(...)`，回归验证 `Diagnostic.Code == BudgetExceeded`。<br>**行号校对**：`IMPLEMENTATION.md` 3A 留证表行号已与当前源码逐行对齐（`HKDelayedFlow.cpp:390/467/498/511`、`HKSpecialInteractionFlow.cpp:363`）。 |

### 同版门禁与规则第 9 条裁定

- **时间戳同版链**：测试源码 `HeroKillHK012BItem3ATest.cpp` `18:06:50` → `UnrealEditor-HeroKillTests.dll` `18:07:01`；核心源码 `HKDelayedFlow.cpp`/`HKNullifyFlow.cpp`/`HKSpecialInteractionFlow.cpp` `18:07:35` → `UnrealEditor-HeroKillCore.dll` `18:08:00` → 定向 `Run_20261230_180826_a3e588`（**6/6**，`18:08:40`）→ 全量 `Run_20261230_180850_e7e692`（**524/524**，`18:09:38`，0 失败 0 警告 0 漏跑，相对 3A 初版 `521` 精确新增 3 项、0 缺失）。
- **静态与 Git 门禁**：独立复跑 `Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 293 文件、最长 990 行、`ERROR 0 / WARN 0 / INFO 13`，全 `Kernel/` 生产代码 0 处审查编号）；独立实测全 `Kernel/` **81** 文件严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` 781、`HKBattleFlowTurns.cpp` 780、`HKSpecialInteractionFlow.cpp` 772、`HKStrikeResolve.cpp` 771、`HKDelayedFlow.cpp` 702、`HKNullifyFlow.cpp` 242）；`git diff --check` 与 `git diff --cached --check` 均为 **`0`**。
- **规则第 9 条裁定**：**切片 3A（B 项：`ClaimSettlementBaseCard` 真实 `M11/M12` 获得子树、`M09` 有效异席原主、5+3 处 `false` 分支留证与 6 处生产收口、雷爆死亡回收与雷抵消传递守卫）— 已批准变化（`APPROVED`）**；**切片 3B（C 项）、3C（D 项）、3D（E 项）及第 4 步 — 尚未开工**。
- **进入切片 3B 非阻塞提醒**：
  1. `CRDocs/REVIEW.md` 与 `IMPLEMENTATION.md` 现已满 3 轮活动记录，提交 **3B** 送审前请先按三轮规则完整归档最旧一轮 `切片 2B`；
  2. 切片 **3B**（C 项：五谷池帧栈化与群攻冻结 `C03` 拆窗）请重点核对 `012-R3-N2`（转化/仿用群攻 `C07/C08` 归属）、`012-R3-N3`（`GetActiveHarvestPool()` 兼容接口）以及全 `Kernel/` 严格 `< 800` 行余量（当前 `HKTrickResolve.cpp`、`HKTrickFlow.cpp`、`HKBattleFlowContexts.h` 增量须严控）。
