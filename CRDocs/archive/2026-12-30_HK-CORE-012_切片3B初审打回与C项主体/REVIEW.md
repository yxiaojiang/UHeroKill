# 归档审核记录（切片 3B 初审）

## HK-CORE-012 第 1 轮（切片 3B 初审：C 项五谷池帧栈化与群攻冻结 `C03` 拆窗｜2026-12-30｜`Review Tier: L2`）

- **结论**：**`REJECTED`（0 P0 / 2 P1 `OPEN` / 1 非阻塞 P2；`HK012-3B-01` 为群攻写前预演与提交冻结候选判定源分裂导致写后超预算，`HK012-3B-02` 为 `012-R2-03` 及定稿 C 节锁定必验反例缺口，须整改闭环并复审通过后再进入切片 3C）**。
- **审核口径**：严格按 **`Review Tier: L2`**、[HK-CORE-010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[项目规则第 9 条](../.claude/Rules.md#L68)、[HK-CORE-012 第 3 轮定稿](../PlanDocs/HK-CORE-012/PROPOSAL.md)（C 节）与 [独立终审](../PlanDocs/HK-CORE-012/REVIEW.md)（`012-R3-N2/N3`）独立核查。本轮只做独立审查，不修改业务代码与测试代码；未进入 3C～3D 与第 4 步，`Step 29A` 继续暂缓。
- **三轮归档核对**：核查执行者提交 3B 前已将最旧一轮 `切片 2B` 完整归档至 [`archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/`](archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/INDEX.md)（`INDEX.md`、`IMPLEMENTATION.md`、`REVIEW.md` 齐全且已登记至 `archive/INDEX.md`）；写入本轮 `切片 3B 初审` 后 `REVIEW.md` 活动区恰为 **3 轮**（`3B 初审`、`3A 复审`、`3A 初审`），符合三轮上限；下一轮（`3B 整改送复审`）写入第 4 轮前再按规则先归档 `切片 3A 初审`。

### 逐项裁定与独立核查证据（按项目规则第 9 条）

| 审查项 | 裁定 | 独立代码与报告核查证据 |
| --- | --- | --- |
| **五谷池帧栈化与 `012-R3-N3`** | **主体实现通过（缺拒绝重试等 2 项反例，见 `HK012-3B-02`）** | 全 `Kernel/` 扫描确证已彻底删除全局 `ActiveHarvestPool` 成员，[HKTrickResolve.cpp:65-79](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L65-L79) 实现 `GetActiveHarvestPool() const` 从 `FrameStack` 栈顶向下查找最近已公开且未关闭的五谷帧（无则返回 `static const TArray<int32> Empty`，零破坏既有调用点），[HKBattleFlowDiagnostics.cpp:273](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L273) 同源调用；[HKTrickResolve.cpp:205-265](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L205-L265) 迁入 `StepTrickFrame` 按存活人数（含免疫席）取池、先结清移牌窗再置 `bHarvestRevealed` 发 `N12`，`1A/1B/1C/2A/2B` 验证先妙计摸 `A` 再亮 `B/C`、挂起未提前取池/亮池、免疫席不缩池、普通子锦囊不动父池与子五谷退出恢复父池 `{B}`。 |
| **群攻冻结 `C03` 拆窗、`012-R3-N2` 与非群攻顺序** | **未完成（`HK012-3B-01`、`HK012-3B-02` `OPEN`）** | [HKCardMoveWritePoint.cpp:229-271,533-556](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L533-L556) 将 `C03` 及其配对 `C07/C08` 推迟至必要移牌（含 `M07/M13`）之后发射，非群攻 `UseCard` 顺序与 `012-R3-N2` 显式结论（转化/仿用 `C07/C08` 随冻结 `C03` 同批延后至 `N05` 锁威力后投递、不重复不被防重放吞掉）成立；[HKBattleFlowCardIO.cpp:187-208](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L187-L208) 与 [HKTrickResolve.cpp:266-305](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L266-L305) 实现「必要移牌 → `N05` → `EvaluateCombatGroupTrickProb` 锁威力 → 延迟窗 → 逐目标反制」且不提前写 `PublishedFacts`/`DispatchedFactIndices`。**但写前预演与提交冻结候选判定源分裂导致写后超预算（`HK012-3B-01`），且定稿 C 节锁定必验反例存在明显缺口（`HK012-3B-02`）。** |
| **同版工程门禁、修前失败与行数红线** | **通过** | 1）**修前失败属实**：实核 `AutomationReports/Run_20261230_191211_eb5782/index.json`（`19:13:00`），`0/3` 全部精确失败于 3B 根因（`GroupTrickSplit` 16 错、`HarvestMiaoji` 5 错、`HarvestNestedPool` 5 错）。<br>2）**时间戳同版链**：最新核心与测试源码 `19:18:43` → `UnrealEditor-HeroKillCore.dll` `19:19:02` → `UnrealEditor-HeroKillTests.dll` `19:19:03` → 定向 `Run_20261230_191916_fd0fe8`（**3/3**，`19:19:34`）→ 全量 `Run_20261230_191949_4eb184`（**527/527**，`19:20:40`，0 失败 0 警告 0 漏跑，相对 3A 复审 `524` 精确新增 3 项 `HeroKill.HK012.3B.*`、0 缺失）。<br>3）**静态与 Git 门禁**：独立复跑 `Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（294 文件、最长 990 行、`ERROR 0 / WARN 0 / INFO 13`，全 `Kernel/` 0 处审查编号）；全 `Kernel/` **81** 文件严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` 781、`HKBattleFlowTurns.cpp` 780、`HKSpecialInteractionFlow.cpp` 772、`HKBattleFlowCardIO.cpp` 744、`HKBattleFlowKernel.h` 742）；`git diff --check` 与 `git diff --cached --check` 均为 **`0`**。 |

### 分级问题清单

- **P0**：无。
- **P1（阻断，须整改复审）**：
  1. **`HK012-3B-01`（P1 · `OPEN` · 群攻写前预演与提交冻结候选判定源分裂，导致带选牌费用瞬态缺牌的 `C03` 监听漏预留延后格并在写后触发 `BudgetExceeded` 封口）**
     - **合法场景与动作**：2 席及以上正常单机对局，席 0 打出群攻（如 `CARD_BEACON_FIRE` / `CARD_ARROW_BARRAGE`），席 1 持有合法可选且带 1 牌费用的 `C03`/`C07`/`C08` 监听（`bRequireDiscardCost = true`）且提交瞬间席 1 恰空手无装备（或在 `M07`/`N05` 窗内补牌后变为可执行）。
     - **规则与代码调用链**：
       - [HKBattleFlowWindows.cpp:312](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L312) 的 `PreviewCardMoveNeedsWindow` 对 `DeferredUseFacts` 调用 `HasAnyExecutableListenerForProjections`，内部 `IsListenerCandidateCurrentlyExecutable`（第 157 行）检查 `CanSeatPayDiscardCost` 返回 **`false`** → `*bOutDeferredUseNeedsWin = false` → [HKTrickFlow.cpp:594-610](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L594-L610) **不预留延后 `C03` 格**（`Ctx.bHasReservedDeferredC03 = false`）。
       - [HKBattleFlowCardIO.cpp:194-200](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L194-L200) 的 `CommitCardMove` 对 `C03/C07/C08` 改为调用 `CollectFilteredCandidatesForFact`（不检查可选技能当前费用牌数），仍将该监听冻入 `DeferredUseCardCandidates`（`FrozenCands.Num() == 1`）。
       - [HKTrickResolve.cpp:286-294](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L286-L294) 以 `bUseDeferredSlot = false` 调用 `PublishAndPushWindow`；[HKBattleFlowWindows.cpp:420-445](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L420-L445) 见 `FrozenCandidates` 非空（`List.Num() > 0`）即置 `bHasAnyMatchingListener = true`，并在 `!bUseReservedSlot` 时临时向根预算多索取 1 格。
     - **实际后果**：违反定稿 C 节第 105 行写前联合预留铁律与规则第 9 条“预览与执行共享同一判定源”。临界预算下在**牌已移入结算、来源授权已扣、且 `N05` 与 `EvaluateCombatGroupTrickProb` 已抽样锁威力之后**才爆发 `BudgetExceeded` 写后故障封口；非临界预算下也会对无牌不可执行的监听白耗 1 格根预算。
     - **系统性治本与验证要求**：对齐 [HKDamageResolve.cpp:244-261](../Source/HeroKillCore/Private/Kernel/HKDamageResolve.cpp#L244-L261) 既有冻结模式，让 `PreviewCardMoveNeedsWindow` 判定 `*bOutDeferredUseNeedsWin` 与 `CommitCardMove` 冻结候选共享同一 `CollectFilteredCandidatesForFact` 判定源（确保凡进入冻结集的延迟 `C03/C07/C08` 必在写前预留延后格；同时补修前失败反例验证：带 1 牌费用空手 `C03` 监听在临界预算下不再写后封口，差一写前零副作用拒绝、恰足放行）。
  2. **`HK012-3B-02`（P1 · `OPEN` · `012-R2-03` 与定稿 C 节锁定必验反例缺口）**
     - **缺失项与定稿依据**：
       1. **锁后受效前改变可变条件再恢复（`PROPOSAL.md:108`、`012-R2-03`、规则第 9 条第 2 款）**：`3A`（[HeroKillHK012GroupHarvest3BTest.cpp:392-403](../Source/HeroKillTests/Private/HeroKillHK012GroupHarvest3BTest.cpp#L392-L403)）在 `SK_3B_C03` 等待点仅放弃未改变任何条件，也未核随机流未再推进与 `CARD_ARROW_BARRAGE`（万箭）匹配正例；须在 `C03` 等待时实际变更可变条件（如禁用/注销该概率来源或变更条件）再恢复，验证目标 1/2 仍按锁定威力 `2` 结算且概率记录与随机流不重掷。
       2. **后装 `C03` 不追溯（`PROPOSAL.md:107`）**：须在 `M07` 或 `N05` 挂起窗口期间新装入/激活 `C03` 监听，验证冻结延后 `C03` 窗不追溯触发该后装来源。
       3. **预算仅单窗与差一不扣次/不抽样对照（`PROPOSAL.md:105`）**：`3C` 未带授权来源与概率来源，须补充差一写前拒绝时授权额度未扣、概率未抽样，以及“仅单窗（如仅 `C03` 无 `M07`）预算 `2` 放行”对照。
       4. **五谷嵌套拒绝重试与首人无懈/短堆对照（`PROPOSAL.md:95,101`）**：`2B` 嵌套子五谷公开期间须补“误选父池 `ParentB` 被拒绝并保留原请求号、再选子池合法牌成功”对照；`1D` 注释写明“首人被无懈后余池不减”但正文仅测空池，须补齐首人被无懈后余池不减/后席正常选牌/余牌清理及短堆（牌堆少于存活人数）实测。
- **P2 / 非阻塞备注（建议随本轮 P1 整改顺手收口）**：
  1. [HKTrickFlow.cpp:623-628](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L623-L628)：`PushFrame` 失败分支已由 `PushFrame` 内部 `ReleasePoolSlot(TrickResolve)` 释放 `bHasReservedDeferredC03`，紧接着第 625–626 行又重复按 `bDeferredC03NeedsWin` 减了一次 `ReservedCount`（因 `bUseReservedSlot=true` 当前恒成功而暂不可达，但双释放易成隐患，建议仅释放 `bMoveNeedsWin ? 1 : 0`）。
