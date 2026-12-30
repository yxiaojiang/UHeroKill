# 独立审核记录（REVIEW）

## HK-CORE-012 第 1 轮（切片 3B 复审：`HK012-3B-01`/`02` 根治验收与 C 项闭环｜2026-12-30｜`Review Tier: L2`）

- **结论**：**`APPROVED`（仅限当前已闭环范围：步骤 0 + 第 1 步 `1A/1B` + 第 2 步 `2A/2B` 全量 A 项 + 第 3 步切片 `3A` 全量 B 项 + 切片 `3B` 全量 C 项；`HK012-3B-01`、`HK012-3B-02` 与 `P2-1` 全部 `RESOLVED`，0 P0 / 0 P1 / 0 阻塞 P2）**。
- **审核口径**：严格按 **`Review Tier: L2`**、[HK-CORE-010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[项目规则第 9 条](../.claude/Rules.md#L68)、[HK-CORE-012 第 3 轮定稿](../PlanDocs/HK-CORE-012/PROPOSAL.md)（C 节）与 [独立终审](../PlanDocs/HK-CORE-012/REVIEW.md)（`012-R3-N2/N3`）独立复核。本轮只做独立审查，不修改业务代码与测试代码；切片 **3C～3D** 与第 4 步尚未开工，`Step 29A` 继续维持暂缓，直至 HK-CORE-012 全部 4 步闭环通过 L2 终审。
- **三轮归档核对**：核查执行者提交整改前已将最旧一轮 `切片 3A 初审` 完整归档至 [`archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/`](archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/INDEX.md)（`INDEX.md`、`IMPLEMENTATION.md`、`REVIEW.md` 齐全且已登记至 `archive/INDEX.md`）；写入本轮 `切片 3B 复审` 后 `REVIEW.md` 活动区恰为 **3 轮**（`3B 复审`、`3B 初审`、`3A 复审`），符合三轮上限；进入切片 **3C** 送审写入第 4 轮前请先按规则归档最旧一轮 `切片 3A 复审`。

### 原打回项与 P2 核销清单

| 问题 ID | 原级别 | 复审状态 | 独立代码与报告核查证据 |
| --- | --- | --- | --- |
| **`HK012-3B-01`** | **P1** | **`RESOLVED`** | **修前复现属实**：实核 `AutomationReports/Run_20261230_192803_811499/index.json`（`19:28:19`），`HeroKill.HK012.3B.GroupTrickDeferredC03CostShortageBudget` 失败 7 项断言，精确复现空手持带 1 牌费用可选 `C03` 监听时写前漏预留延后格，并在牌已离手、已抽样 1 次且移牌/用牌事实已发出后触发写后 `BudgetExceeded`。<br>**代码治本核验**：[HKBattleFlowWindows.cpp:312-325](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L312-L325) 已将 `PreviewCardMoveNeedsWindow` 对 `DeferredUseFacts` 的预演统一为 `CollectFilteredCandidatesForFact`，与 [HKBattleFlowCardIO.cpp:197](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L197) 冻结逻辑及 [HKDamageResolve.cpp:244-251](../Source/HeroKillCore/Private/Kernel/HKDamageResolve.cpp#L244-L251) 同源。<br>**修后回归**：分层验证 `BudgetCap=1` 拒绝于 `TrickBeginPreReserve`（零改区、零抽样、零事实、`ReservedCount==0`）、`BudgetCap=2` 不死于 `PostEventWindow` 且无残留预留、`BudgetCap=4` 正常结清并按锁威力受 2 伤。 |
| **`HK012-3B-02`** | **P1** | **`RESOLVED`** | 核查 [HeroKillHK012GroupHarvest3BTest.cpp:255-707](../Source/HeroKillTests/Private/HeroKillHK012GroupHarvest3BTest.cpp#L255-L707) 全部 4 组缺口均已实测补齐：<br>1）**锁后受效前改变可变条件 + 万箭匹配正例**：`3A`（第 492–509 行）与 `3A-Arrows`（第 511–549 行）分别对 `CARD_BEACON_FIRE`、`CARD_ARROW_BARRAGE` 在 `C03` 停点调 `TryDisableSourceByToken` 禁用概率源，验证双目标仍受锁威力 2 伤、概率记录不增、`Skill` 随机流消费数未推进；<br>2）**后装 `C03` 不追溯**：`3A`（第 477–504 行）在 `N05` 期间装入 `SK_3B_LATE_C03`，全程验未触发；<br>3）**写前预算仅单窗与差一不扣次/不抽样**：`3C`（第 590–648 行）带限次授权 `SK_3B_BUD_AUTH` 与概率源 `SK_3B_BUD_PROB`，验差一拒绝于 `TrickBeginPreReserve` 时 `UsedThisTurn==0`、`ProbRecords==0`、`SkillDraws==0`、`ReservedCount==0`；`3C-Single`（第 650–683 行）验仅单窗预算 2 放行停 `C03`、预算 1 写前拒绝；<br>4）**五谷嵌套拒绝重试 + 首人无懈 + 短堆**：`2B`（第 412–417 行）验子五谷误选 `ParentB` 拒绝并保留原 `RequestSeq` 后合法选子池；`1E`（第 255–296 行）验首人被无懈后余池仍 2 张、席 1 正常选牌且余牌清空守恒；`1F`（第 298–336 行）验 3 席禁重洗 2 牌短堆亮 2 张（`N12.Amount==2`）、前 2 席选牌末席跳过守恒。 |
| **`P2-1`** | **P2** | **`RESOLVED`** | [HKTrickFlow.cpp:623-628](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L623-L628) 已改为 `if (bMoveNeedsWin) ReleaseReservedBudgetSlots(1);`，消除与 `ReleasePoolSlot(TrickResolve)` 的双释放隐患。 |

### 同版门禁与规则第 9 条裁定

- **时间戳同版链**：核心源码 `HKBattleFlowWindows.cpp`/`HKTrickFlow.cpp` `19:28:34` → `UnrealEditor-HeroKillCore.dll` `19:29:32`；测试源码 `HeroKillHK012GroupHarvest3BTest.cpp` `19:30:47` → `UnrealEditor-HeroKillTests.dll` `19:30:52` → 定向 `Run_20261230_193053_0aeff9`（**4/4**，`19:31:06`）→ 全量 `Run_20261230_193112_78c27c`（**528/528**，`19:32:02`，0 失败 0 警告 0 漏跑，相对 3B 初版 `527` 精确新增 1 项、0 缺失）。
- **静态与 Git 门禁**：独立复跑 `Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 294 文件、最长 990 行、`ERROR 0 / WARN 0 / INFO 13`，全 `Kernel/` 生产代码 0 处审查编号）；独立实测全 `Kernel/` **81** 文件严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` 781、`HKBattleFlowTurns.cpp` 780、`HKSpecialInteractionFlow.cpp` 772、`HKStrikeResolve.cpp` 771、`HKTrickFlow.cpp` 693、`HKBattleFlowWindows.cpp` 639）；`git diff --check` 与 `git diff --cached --check` 均为 **`0`**。
- **规则第 9 条裁定**：**切片 3B（C 项：五谷池帧栈化、`012-R3-N3` 栈顶 `GetActiveHarvestPool()`、群攻冻结 `C03/C07/C08` 拆窗、`012-R3-N2` 归属、写前预演同源与非群攻 `M07/M13→C03` 顺序）— 已批准变化（`APPROVED`）**；**切片 3C（D 项）、3D（E 项）及第 4 步 — 尚未开工**。
- **进入切片 3C 非阻塞提醒**：
  1. `CRDocs/REVIEW.md` 与 `IMPLEMENTATION.md` 现已满 3 轮活动记录，提交 **3C** 送审前请先按三轮规则完整归档最旧一轮 `切片 3A 复审`；
  2. 切片 **3C**（D 项：逐席私密选项派生令牌）请重点落实 `012-R3-N4`（`OpenFlowRequest` 48 位请求号与 65535 项越界报错通道，如触发 `SealFault(InvalidFrameState)` 或返回 `bool`，禁止静默截断或留空请求）、彻底删除 `NextPrivateOpaqueToken`、保留既有 `NullifyRespond`/`DirectAssignSelect` 实体授权与公共盲选旧令牌拒绝，并以三席双局差分（席 1 暗牌与未公开无懈互换）验证逐席信息等价。

---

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

---

[HK-CORE-012 切片 3A 复审（APPROVED）归档记录](archive/2026-12-30_HK-CORE-012_切片3A复审通过/REVIEW.md) · [HK-CORE-012 切片 3A 初审（REJECTED）归档记录](archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/REVIEW.md) · [HK-CORE-012 切片 2B（APPROVED）归档记录](archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/REVIEW.md) · [HK-CORE-012 切片 2A 复审（APPROVED）归档记录](archive/2026-12-30_HK-CORE-012_切片2A复审通过/REVIEW.md) · [HK-CORE-012 切片 2A 初审（REJECTED）归档记录](archive/2026-12-30_HK-CORE-012_切片2A统一异步摸牌初审/REVIEW.md) · [HK-CORE-012 第 1 步（步骤 0 + 1A + 1B）归档记录](archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/REVIEW.md) · [Step M6 第 4～6 轮独立审核记录](archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/REVIEW.md) · [历史索引](archive/INDEX.md) · [当前状态](STATUS.md)
