# 独立审核记录归档：HK-CORE-012 第 1 轮（切片 3B 复审）

> 原记录完整迁自 `CRDocs/REVIEW.md`（基线提交 `8f74895`），未删改任何问题 ID、结论与证据。

## HK-CORE-012 第 1 轮（切片 3B 复审：`HK012-3B-01`/`02` 根治验收与 C 项闭环｜2026-12-30｜`Review Tier: L2`）

- **结论**：**`APPROVED`（仅限当前已闭环范围：步骤 0 + 第 1 步 `1A/1B` + 第 2 步 `2A/2B` 全量 A 项 + 第 3 步切片 `3A` 全量 B 项 + 切片 `3B` 全量 C 项；`HK012-3B-01`、`HK012-3B-02` 与 `P2-1` 全部 `RESOLVED`，0 P0 / 0 P1 / 0 阻塞 P2）**。
- **审核口径**：严格按 **`Review Tier: L2`**、[HK-CORE-010 单机口径](../../../PlanDocs/HK-CORE-010/PROPOSAL.md)、[项目规则第 9 条](../../../.claude/Rules.md#L68)、[HK-CORE-012 第 3 轮定稿](../../../PlanDocs/HK-CORE-012/PROPOSAL.md)（C 节）与 [独立终审](../../../PlanDocs/HK-CORE-012/REVIEW.md)（`012-R3-N2/N3`）独立复核。本轮只做独立审查，不修改业务代码与测试代码；切片 **3C～3D** 与第 4 步尚未开工，`Step 29A` 继续维持暂缓，直至 HK-CORE-012 全部 4 步闭环通过 L2 终审。
- **三轮归档核对**：核查执行者提交整改前已将最旧一轮 `切片 3A 初审` 完整归档至 [`archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/`](../2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/INDEX.md)（`INDEX.md`、`IMPLEMENTATION.md`、`REVIEW.md` 齐全且已登记至 `archive/INDEX.md`）；写入本轮 `切片 3B 复审` 后 `REVIEW.md` 活动区恰为 **3 轮**（`3B 复审`、`3B 初审`、`3A 复审`），符合三轮上限；进入切片 **3C** 送审写入第 4 轮前请先按规则归档最旧一轮 `切片 3A 复审`。

### 原打回项与 P2 核销清单

| 问题 ID | 原级别 | 复审状态 | 独立代码与报告核查证据 |
| --- | --- | --- | --- |
| **`HK012-3B-01`** | **P1** | **`RESOLVED`** | **修前复现属实**：实核 `AutomationReports/Run_20261230_192803_811499/index.json`（`19:28:19`），`HeroKill.HK012.3B.GroupTrickDeferredC03CostShortageBudget` 失败 7 项断言，精确复现空手持带 1 牌费用可选 `C03` 监听时写前漏预留延后格，并在牌已离手、已抽样 1 次且移牌/用牌事实已发出后触发写后 `BudgetExceeded`。<br>**代码治本核验**：[HKBattleFlowWindows.cpp:312-325](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L312-L325) 已将 `PreviewCardMoveNeedsWindow` 对 `DeferredUseFacts` 的预演统一为 `CollectFilteredCandidatesForFact`，与 [HKBattleFlowCardIO.cpp:197](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L197) 冻结逻辑及 [HKDamageResolve.cpp:244-251](../../../Source/HeroKillCore/Private/Kernel/HKDamageResolve.cpp#L244-L251) 同源。<br>**修后回归**：分层验证 `BudgetCap=1` 拒绝于 `TrickBeginPreReserve`（零改区、零抽样、零事实、`ReservedCount==0`）、`BudgetCap=2` 不死于 `PostEventWindow` 且无残留预留、`BudgetCap=4` 正常结清并按锁威力受 2 伤。 |
| **`HK012-3B-02`** | **P1** | **`RESOLVED`** | 核查 [HeroKillHK012GroupHarvest3BTest.cpp:255-707](../../../Source/HeroKillTests/Private/HeroKillHK012GroupHarvest3BTest.cpp#L255-L707) 全部 4 组缺口均已实测补齐：<br>1）**锁后受效前改变可变条件 + 万箭匹配正例**：`3A`（第 492–509 行）与 `3A-Arrows`（第 511–549 行）分别对 `CARD_BEACON_FIRE`、`CARD_ARROW_BARRAGE` 在 `C03` 停点调 `TryDisableSourceByToken` 禁用概率源，验证双目标仍受锁威力 2 伤、概率记录不增、`Skill` 随机流消费数未推进；<br>2）**后装 `C03` 不追溯**：`3A`（第 477–504 行）在 `N05` 期间装入 `SK_3B_LATE_C03`，全程验未触发；<br>3）**写前预算仅单窗与差一不扣次/不抽样**：`3C`（第 590–648 行）带限次授权 `SK_3B_BUD_AUTH` 与概率源 `SK_3B_BUD_PROB`，验差一拒绝于 `TrickBeginPreReserve` 时 `UsedThisTurn==0`、`ProbRecords==0`、`SkillDraws==0`、`ReservedCount==0`；`3C-Single`（第 650–683 行）验仅单窗预算 2 放行停 `C03`、预算 1 写前拒绝；<br>4）**五谷嵌套拒绝重试 + 首人无懈 + 短堆**：`2B`（第 412–417 行）验子五谷误选 `ParentB` 拒绝并保留原 `RequestSeq` 后合法选子池；`1E`（第 255–296 行）验首人被无懈后余池仍 2 张、席 1 正常选牌且余牌清空守恒；`1F`（第 298–336 行）验 3 席禁重洗 2 牌短堆亮 2 张（`N12.Amount==2`）、前 2 席选牌末席跳过守恒。 |
| **`P2-1`** | **P2** | **`RESOLVED`** | [HKTrickFlow.cpp:623-628](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L623-L628) 已改为 `if (bMoveNeedsWin) ReleaseReservedBudgetSlots(1);`，消除与 `ReleasePoolSlot(TrickResolve)` 的双释放隐患。 |

### 同版门禁与规则第 9 条裁定

- **时间戳同版链**：核心源码 `HKBattleFlowWindows.cpp`/`HKTrickFlow.cpp` `19:28:34` → `UnrealEditor-HeroKillCore.dll` `19:29:32`；测试源码 `HeroKillHK012GroupHarvest3BTest.cpp` `19:30:47` → `UnrealEditor-HeroKillTests.dll` `19:30:52` → 定向 `Run_20261230_193053_0aeff9`（**4/4**，`19:31:06`）→ 全量 `Run_20261230_193112_78c27c`（**528/528**，`19:32:02`，0 失败 0 警告 0 漏跑，相对 3B 初版 `527` 精确新增 1 项、0 缺失）。
- **静态与 Git 门禁**：独立复跑 `Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 294 文件、最长 990 行、`ERROR 0 / WARN 0 / INFO 13`，全 `Kernel/` 生产代码 0 处审查编号）；独立实测全 `Kernel/` **81** 文件严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` 781、`HKBattleFlowTurns.cpp` 780、`HKSpecialInteractionFlow.cpp` 772、`HKStrikeResolve.cpp` 771、`HKTrickFlow.cpp` 693、`HKBattleFlowWindows.cpp` 639）；`git diff --check` 与 `git diff --cached --check` 均为 **`0`**。
- **规则第 9 条裁定**：**切片 3B（C 项：五谷池帧栈化、`012-R3-N3` 栈顶 `GetActiveHarvestPool()`、群攻冻结 `C03/C07/C08` 拆窗、`012-R3-N2` 归属、写前预演同源与非群攻 `M07/M13→C03` 顺序）— 已批准变化（`APPROVED`）**；**切片 3C（D 项）、3D（E 项）及第 4 步 — 尚未开工**。
- **进入切片 3C 非阻塞提醒**：
  1. `CRDocs/REVIEW.md` 与 `IMPLEMENTATION.md` 现已满 3 轮活动记录，提交 **3C** 送审前请先按三轮规则完整归档最旧一轮 `切片 3A 复审`；
  2. 切片 **3C**（D 项：逐席私密选项派生令牌）请重点落实 `012-R3-N4`（`OpenFlowRequest` 48 位请求号与 65535 项越界报错通道，如触发 `SealFault(InvalidFrameState)` 或返回 `bool`，禁止静默截断或留空请求）、彻底删除 `NextPrivateOpaqueToken`、保留既有 `NullifyRespond`/`DirectAssignSelect` 实体授权与公共盲选旧令牌拒绝，并以三席双局差分（席 1 暗牌与未公开无懈互换）验证逐席信息等价。
