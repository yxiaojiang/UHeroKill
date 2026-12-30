# HK-CORE-012 · 战斗内核复核与 Step 29A 准入

第 2 轮 · Review Tier `L2` · 2026-12-30 · **CHANGES_REQUESTED**（保留 Codex 既有第 2 轮核对记录，合并 Gemini 独立复核补充与阻断意见） · [完整提案](PROPOSAL.md) · [状态](STATUS.md)

## 本轮核对了什么

本轮仅审核方案，不修改业务源码、测试、提案、已采纳决定、项目记忆或 CRDocs。此前第 2 轮由 Codex 会话按用户要求自核并暂标 `CONVERGED`；现由 **Gemini 独立复核**（补齐第二模型视角），在保留既有核对记录与 `012-R2-01～04` 的前提下，独立通读并核验相关 C++ 源码、脚本与测试，按 [010 单机口径](../../HK-CORE-010/PROPOSAL.md#L11)、[Rules 第 9 条](../../../.claude/Rules.md#L68)、[006 执行契约](../../HK-CORE-006/GUIDE.md#L33)、[007 承接](../../HK-CORE-007/REQUIREMENTS.md#L50)、[011 第 1 批前置拆分](../../HK-CORE-011/PROPOSAL.md#L25)及[已采纳决定](../../DECISIONS.md#L281)做出最终裁定。下表“成立”评价提案处理，“等价、已批准变化、未完成”只评价相应证据。

- **既有核对范围（Codex 记录，已复核保留）**：Windows 本机，`codex/architecture-eval`，HEAD `143f868`。区间 `e9f2c18..143f868` 差异检查通过。Source、Tools、.claude、CRDocs 与 DECISIONS 相对 HEAD 无差异。独立解析[原报告](../../../AutomationReports/Run_20261229_195148_68c677/index.json)及[首轮报告](../../../AutomationReports/Run_20261229_214258_cc9df5/index.json)，两份各 508 个唯一成功名、集合差为零，174 原名与 159 编号齐全。它们仅证明旧基线。
- **Gemini 独立复核范围（只读源码与脚本核验）**：
  - 全量通读统一内核核心文件：`HKBattleFlowKernel.h`、`HKBattleFlowKernel.cpp`、`HKBattleFlowContexts.h`、`HKBattleFlowStartup.cpp`、`HKBattleFlowTurns.cpp`、`HKBattleFlowCardIO.cpp`、`HKBattleFlowWindows.cpp`、`HKBattleFlowWindowStep.cpp`、`HKWindowListenerExecution.cpp`、`HKCardMoveWritePoint.cpp`、`HKTrickFlow.cpp`、`HKTrickResolve.cpp`、`HKNullifyFlow.cpp`、`HKSpecialInteractionFlow.cpp`、`HKSpecialInteractionDecision.cpp`、`HKBattleFlowCombatProb.cpp`、`HKActiveSkillFlow.cpp`、`HKLoadoutFlow.cpp`、`HKDelayedFlow.cpp`、`HKJudgmentFlow.cpp`、`HKJudgmentDecision.cpp`、`HKStrikeFlow.cpp`、`HKStrikeResolve.cpp`、`HKDamageResolve.cpp`、`HKVitalityFlow.cpp`、`HKDyingDeathFlow.cpp`、`HKBattleFlowDiagnostics.cpp`、`HKDecisionPolicy.cpp`、`HKAtomicCatalog.cpp` 及 `Tools/Scripts/StaticGuard.py`。
  - 独立运行只读扫描脚本：统计 `Kernel/` 全部文件物理行数及 `StaticGuard.py` 编辑器末行号口径（`count('\n')+1`）；横查全 `Kernel/` 的 11 处 `CommitDrawCards`、5 处 `CommitCardMove(..., false)`、全部 `RecycleSettlementCardsForEvent`、全部 `NextPrivateOpaqueToken`/`NextPrivateRequestSeq`/`ActiveHarvestPool` 引用；对 `HKAtomicCatalog.cpp` 全部 164 项做词边界精确符号匹配与实际发布函数逐项反查。
  - 抽查既有测试断言：`HeroKillS28C07TurnAndDrawTest.cpp`、`HeroKillM6Batch7AuditTest.cpp`、`HeroKillM5R8SpecialAndParityTest.cpp`。本轮未编译或执行新增场景。

## 属实

以下 10 项（`012-R1-01～05, 08, 11, 14, 15, 16`）经 Gemini 独立核对源码确认全部属实，同意作为本轮有限整改的真实问题底账；**但 A、C、E 三项的落地机制与口径存在阻断级遗漏（见「遗漏」`012-R2-05～09`）**。

| 首轮编号 | 第 2 轮处理与独立证据（下文文件相对 [Kernel](../../../Source/HeroKillCore/Private/Kernel/)、[公开头](../../../Source/HeroKillCore/Public/Kernel/) 及 [测试](../../../Source/HeroKillTests/Private/)） |
| --- | --- |
| 012-R1-01 | **C 成立，玩法 P1，未完成。** 两席存活，行动席有被动妙计，用原生非黑桃 CARD_HARVEST，Amount=1，目标自动生成，无其他取牌。HKTrickFlow.cpp:531–542、654–709 提交 C03 后先取池再推进。HKBattleFlowWindows.cpp:211–216、448–458 只压窗，HKWindowListenerExecution.cpp:77–110 才摸，观察者在 HKBattleFlowDiagnostics.cpp:294 已能见池。按 [B413～416](../../../.claude/contexts/requirements-2026-12-18.md#L371) 应手 A 池 B/C，当前静态推导手 C 池 A/B。必须移动实际取牌时点，只延 N12 无效。HeroKillS28BRound3FixesTest.cpp:249–294 的无中分类等价，不能替五谷。 |
| 012-R1-02 | **D 成立，B4 未完成。** 0、1 均放弃，仅席 1 一张普通牌与未公开无懈互换。HKNullifyFlow.cpp:72–122 按公开资格询问，按暗牌匹配数增号（111 行），与 HKSpecialInteractionFlow.cpp:655 共用全局 `NextPrivateOpaqueToken`。HKBattleFlowStartup.cpp:381、HKBattleFlowKernel.cpp:327–339 和 HKBattleFlowDiagnostics.cpp:275–278 使持同一无懈的席 2 首号相差一。独立复核确认 `NextPrivateRequestSeq` 按公开轮询递增无跨席泄露，泄露源仅限 `NextPrivateOpaqueToken`。按 [008 B4](../../HK-CORE-008/PROPOSAL.md#L42) 修可见差异，保留实体、授权和目标校验。 |
| 012-R1-03 | **B 成立，通用获得调度未完成。** HKWindowListenerExecution.cpp:237–261、377–390 只取本事件首张，传 `false` 后 HKBattleFlowCardIO.cpp:180–206 只记账不调度。对照同文件 264–301 弃牌承接传 `true` 及 HeroKillS28C12FullChainA_Test.cpp:587–617 的三张两批。新验须在取得后等子树再恢复，前源取尽不回取外层。假想回血不作正式 P1，双底与雷留 32F。 |
| 012-R1-04 | **A 成立，D04 未完成。** 独立扫描确证全统一核 11 处 `CommitDrawCards` 调用，仅 HKBattleFlowTurns.cpp:248 有阶段 `D04`；无中、妙计、杀之贪、追加、主动技、配装、判中补摸、舍身及受限延时补摸均直达 `CommitDrawCards` 而无 `D04`。**但同步写点改异步挂起在 4 处调用方存在严重状态机断点，详见 `012-R2-06`。** |
| 012-R1-05 | **E 成立，目录未完成。** 独立词边界正则复查 `HKAtomicCatalog.cpp` 164 项：缺前缀 `F` 恰为 3 种 29 条（`CommitMoveBatch` 24、`CommitDraw` 4、`CommitOpeningDeal` 1），L11 含在其中且实际由 HKDyingDeathFlow.cpp:649 的 `StepDeathFrame` 发布。`HeroKillM6Batch7AuditTest.cpp:135–154` 仅查 5 项写死名称，不足以守门。 |
| 012-R1-08 | **B 分类成立，分支证据未完成。** 独立扫描确证 5 处 `CommitCardMove(..., false)`（HKDelayedFlow.cpp:367,527,600,636 与 HKWindowListenerExecution.cpp:261）及 3 处 `RecycleSettlementCardsForEvent(..., false)`（HKDelayedFlow.cpp:685、HKNullifyFlow.cpp:45、HKSpecialInteractionFlow.cpp:362）。逐项交代业务事实与排除依据，不机械改 `true`。 |
| 012-R1-11 | **F 随 B 修正成立，P2。** HKCardMoveWritePoint.cpp:328–337 仅比 `FromLocation.OwnerSeat != ToLocation.OwnerSeat`，未限定原主有效（`!= INDEX_NONE`），使五谷、承接、底牌误报 `M09`。随 B 修正，保留探囊（HKBattleFlowCardIO.cpp:374–390）与借刀夺武器（HKTrickResolve.cpp:52–61）的正例。 |
| 012-R1-14 | **A 成立，顺序未完成。** HKCardMoveWritePoint.cpp:639–683 先构造 `D05` 再构造 `M03/M04/M11/M12/M06`，HKBattleFlowWindows.cpp:424–455 与 HKBattleFlowWindowStep.cpp:121–183 按序入账并执行。按 [006 第 56 行](../../HK-CORE-006/GUIDE.md#L56) 普通入手应先真实移牌，再 `M11 → M12 → D05`。 |
| 012-R1-15 | **E 归属判断成立，实际覆盖未完成。** 除提案已列的 T13、A19、C05/06、C12/13、L05、J03/06、N03/09/11、S14/17 外，**Gemini 全量脚本另抓出 6 处漏列错指及多写点单字符串口径缺失，详见 `012-R2-08`。** |
| 012-R1-16 | **C 成立，群攻时序未完成。** [30F 第 3 项](../../HK-CORE-005/Steps/30F.md#L26) 与 [006 第 57 行](../../HK-CORE-006/GUIDE.md#L57) 要求“必要移牌触发 → N05 与按张锁威力 → 其他用牌技 → 逐目标反制”。**Gemini 复核另发现 `C03` 在同包内甚至早于 `M07`（空手强运），且拆窗涉及防重放拦截与额外 1 格预算预留，详见 `012-R2-07`。** |

## 不成立或说重了

对首轮 6 项降级/撤销判断独立复核如下：

| 首轮编号 | 独立裁定与校准 |
| --- | --- |
| 012-R1-07 | **同意撤销独立阻断。** 原例 152 核心语义等价，6A 来源授权属已批准变化，HKJudgmentDecision.cpp:99–175 原子换牌且无必须发通用 `M08` 的规则依据。保留补强实体方向、旧牌离结算一次、新牌只付一次与普通翻牌负例的维护建议。 |
| 012-R1-09 | **同意降级非阻断。** HKTrickFlow.cpp:355–367、501–518 及 HKTrickResolve.cpp:369–393 的扩目标/多人决斗问题未见现行正式组合，留 29C / 29G 复验。 |
| 012-R1-10 | **同意降级非阻断。** 拼点附带无关字段属内部畸形输入，按 010 留请求协议维护时补保号重交。 |
| 012-R1-12 | **同意降级非阻断。** HKBattleFlowStartup.cpp:352 已清牌名，跨局仿用不成立；但遗漏字段建议随 `012-R2-09` 顺手清理。 |
| 012-R1-13 | **同意降级非阻断。** HeroKillM6ScaleAndFuzzTest.cpp:457–510 原守恒与十万移动有效，仅注释过强，留规模测试维护时补分项对账。 |
| 012-R1-06 | **部分同意分级，但建议并入本次一并顺手清零（见 `012-R2-09`）。** 按 010 口径未证实正式入口与同实例复用同时发生，确不构成独立玩法 P1；但源码复核确认 `HKBattleFlowStartup.cpp:332-461` 漏清 `PendingActiveSource`、`bPendingActiveSkillStart`、`LastGroupTurn`、`LastGroupActor`、`bTestFailAfterDecisionCommit`，复用现成 `ClearAllPendingContinuations()`（HKBattleFlowKernel.cpp:130-157）不仅零风险，还能净删约 20 行重复重置代码并直接消除 Step 34 会话复用雷区，不建议推迟。 |

**012-R2-01 · E 的覆盖尺度（保留既有校准）。** [28C-01 第 29–31 行](../../HK-CORE-006/Steps/28C-01.md#L29) 区分已有、须接入、仅夹具和后续正式步。164 项均须追到真实主责并列证据，动态正反样本按族及已批准矩阵执行，不额外要求 164 套新场景。全 Core 查 `ProvideCard` 只见拼点和攻心两处赋值，均未附 `LogicalCard`；公共投影仅填行动席与回合席，无法识别独立受益者。实施记录应如实列明 `C06` 统一核证据未完成，按 [006 最小定义](../../HK-CORE-006/GUIDE.md#L11) 核通道与双方身份，禁止虚构英雄动作或靠改字符串核销。

## 遗漏

以下 `012-R2-02～04` 为保留的既有补充提示；**`012-R2-05～09` 为 Gemini 独立复核发现的阻断级落地缺口与直接耦合隐患**，须在第 3 轮提案中明确锁定后再定稿开工，避免实施期再次反复返工。

**012-R2-02 · A 的分配时点（保留，并由 `012-R2-07` 补齐口径拍板）。** 普通入手的四项顺序不能直接套到两段式舍身。按 [009-R2-N1](../../DECISIONS.md#L281) 和 `HeroKillM5R8SpecialAndParityTest.cpp:290–407`，双空无 `S16/S17`，跨回收后先拒绝再同号合法提交；同席两张为两条 `M11` 一条 `M12`，异席两张为两条 `M11` 两条 `M12`，最后一条获得事实的子树结束才发一次 `S17`。`07.08` 的预填受益席不能抵真实选择。

**012-R2-03 · C 的锁定证据（保留）。** `HeroKillS28C12FullChainA_Test.cpp:238–265` 的 `N05` 可选窗在抽样前，`HeroKillM5R8SpecialAndParityTest.cpp:586` 起的 `11.09` 使用通配来源；保留两例，另以非空 `RequiredEffectiveCardId` 对照匹配与错印。在其他用牌技等待时核实际判定记录和本事件威力，锁后、受效前改变可变条件再恢复，核不重掷不改既锁结果。依 [28C-03](../../HK-CORE-006/Steps/28C-03.md#L37) 保留同包历史候选和执行时重验。妙笔负例按 [31I-09](../../HK-CORE-005/Steps/31I.md#L51) 用红桃手牌，正式英雄留 31I。

**012-R2-04 · 同版门禁（保留）。** 提案第 115 行漏写 [正式计划第 15 行](../../../.claude/Plan.md#L15) 的 `git diff --cached --check`。该项须与工作树、提交区间检查及未跟踪新增文件核对一并强制执行。

**012-R2-05 · 【阻断】前置行数拆分缺失（影响第 1 步开工与 `< 800` 硬门禁）。** 独立实测 `Kernel/` 关键文件行数（格式：`物理行数 / StaticGuard 编辑器末行号`）：
- [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h)：**798 / 799 行**（距 `< 800` 门禁仅余 **0～1 行**）；
- [HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp) **790 / 791**、[HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) **787 / 788**、[HKKernelWritePoints.cpp](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp) **780 / 781**、[HKDelayedFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp) **779 / 780**、[HKCardMoveWritePoint.cpp](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp) **768 / 769**、[HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp) **762 / 763**、[HKLoadoutFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp) **744 / 745**、[HKSpecialInteractionFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp) **736 / 737**、[HKBattleFlowTurns.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp) **736 / 737**。

提案第 115 行强制要求 `Kernel` 全文件严格 `< 800` 行，但第 119 行仅称“模块拆分由职责和行数决定”，未延续 [HK-CORE-011 第 1 批前置拆分](../../HK-CORE-011/PROPOSAL.md#L25) 与 [SessionBrief 首要架构警戒](../../../.claude/SessionBrief.md#L13)。A、C、D 任一改动新增 2 行声明即会击穿 `HKBattleFlowKernel.h` 的 800 行上限。
- **最小修正**：第 3 轮提案须把**前置职责迁移与余量评估**列为第 1 步必做项：先将根续点状态（主动技/桃/判定摸牌续点字段）打包为值结构体迁入 `HKBattleFlowContexts.h`，或迁出只读查询/辅助声明，使 `HKBattleFlowKernel.h` 至少腾出 40～60 行安全余量（D 项若采纳派生令牌还可删去 `NextPrivateOpaqueToken`），同时评估 `HKCardMoveWritePoint.cpp`、`HKTrickResolve.cpp`、`HKDelayedFlow.cpp` 改动前后的净增行数与拆分归属，禁止机械截断或先写爆再拆。

**012-R2-06 · 【阻断】A 项补齐 `D04` 时 4 处同步调用方存在严重挂起断点（影响 A 项架构与守恒）。** 当前 `CommitDrawCards`（[HKBattleFlowCardIO.cpp:209](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L209)）是同步写点，调用方立即读取 `OutResult.DrawnEntityIds` 并推进游标。一旦在摸牌前发布 `D04` 并可能挂起等待，实摸尚未执行、`OutResult.DrawnEntityIds` 为空，以下 4 处将直接出错：
1. **舍身（[HKSpecialInteractionFlow.cpp:602-614](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L602)）**：先置 `Step = 1U`，紧接着把空的 `Res.DrawnEntityIds` 写入 `Ctx->PendingDrawnIds`；`D04` 恢复实摸后 `PendingDrawnIds` 仍为空，Step 1 误判双空跳过 `S16/S17`，导致暂存牌永久滞留结算区、牌区守恒失效。
2. **监听摸牌（[HKWindowListenerExecution.cpp:110,369-373](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L110)）**：以 `Res.DrawnEntityIds.Num() > 0` 同步判定 `bActionSucceeded`；`D04` 挂起即判 `false`，导致 `S08` 错报失败且 `bCountOnSuccessOnly` 来源漏扣额度。
3. **杀之贪概率摸牌（[HKBattleFlowCombatProb.cpp:301-305,127-134](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCombatProb.cpp#L301)）**：挂起恢复后 `FinalizeDeferredEffect` 仅验 `IsSeatAlive(Tgt)`，若 `D04` 期间牌堆耗尽实得 0 张仍会误记 `P04` 生效成功。
4. **配装摸牌（[HKLoadoutFlow.cpp:688,733](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L688)）**：`CommitDrawCards` 挂起返回 `true` 即提前写 `Current->bLoadoutApplied |= true`，不等实摸完成即记成功。

此外，无中生有（[HKTrickResolve.cpp:295-305](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L295)）先递增 `CurrentTargetIdx` 再调 `CommitDrawCards`；正常摸牌（[HKBattleFlowTurns.cpp:248,254](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L248)）已单独以 `PerPhase` 发 `D04` 且恢复后重读 `PendingDrawModifierDelta`。
- **最小修正**：第 3 轮提案须明确 A 项的异步挂起承载模型（推荐引入统一轻量的摸牌请求子帧或标准帧栈回执机制，将 `D04` 预检/等待 → 恢复重验 → 实摸 `CommitDraw` → `M11/M12/M06/D05` 封装在单一可挂起单元内，实摸结束后经标准回执将真实实得牌与数量交回父帧，再由父帧决定 `PendingDrawnIds`、`bSkillApplied`、`bCountOnSuccessOnly` 扣次、`P04` 延迟结清与 `bLoadoutApplied`）；同时明确 `D04` 统一后的 `UnitKind`/`UnitIndex` 与正常摸牌 `Draw_AfterD04` 的衔接关系，杜绝双发，并明确 56 重洗故障（`bStateMutated` → `SealFault`）在挂起恢复后的完整传播路径。

**012-R2-07 · 【阻断】五谷/舍身 `D05` 口径未拍板 + C 项 `C03` 拆包存在顺序、防重放与预算三重暗礁（影响 A、C 规则验收）。**
1. **五谷与舍身的 `D05` 口径**：[HKCardMoveWritePoint.cpp:588,639](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L588) 当前对五谷公开亮池（`HarvestReveal`）仍构造 `D05`；对舍身私密暂存（`SettlementPrivateAssign`）不仅构造 `D05`、经 [HKSpecialInteractionFlow.cpp:603](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L603) 传 `true` 开窗，还将 `Parts.AffectedSeat` 设为 `ActorSeat`，导致监听 `D05`/`OnDraw` 的技能在尚未选人分配（`S16`）前即按发动者提前触发。`012-R2-02` 将私密 `D05` 口径推给“开工时注明”，易在 CR 阶段引发规则争议。
2. **C 项群攻 `M07 → N05 → C03` 的三重代码暗礁**：
   - `HKCardMoveWritePoint.cpp:241` 将 `C03` 排在同包 `M07`（第 483 行，空手强运）之前；不仅早于 `N05`（[HKTrickResolve.cpp:179](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L179)），在末手打空锦囊时也早于必要移牌触发 `M07`/`M13`。
   - 若 `CommitCardMove` 先将 `C03` 记入 `PublishedFacts`/`DispatchedFactIndices`，后续在 `StepTrickFrame` 的 `N05` 之后再调用 `PublishAndPushWindow` 会被 [HKBattleFlowWindows.cpp:362-391](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L362) 判定为重放直接吞掉。
   - 将原单窗拆为「必要移牌窗 + 延后 `C03` 窗」会多占 1 格根预算，而 [HKTrickFlow.cpp:592](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L592) 当前仅预留 `1 + (bMoveNeedsWin ? 1 : 0)`，预算紧张时会在移牌已落盘后触发中途封口。
- **最小修正**：
  - 在第 3 轮提案直接拍板 `D05` 边界：**五谷公开亮池绝不生成 `D05`**（只生成 `D06/D07/D08`、`M03/M04/M18` 与 `N12`）；**舍身 Step 0 私密暂存不得以发动者为 `AffectedSeat` 触发普通 `D05` 监听**，明确选定唯一口径（推荐：私密暂存不发普通 `D05`，交付给实际接收席后以 `M11/M12/M06 + S17` 闭环；或显式将暂存记录 `AffectedSeat`/`ToOwnerSeat` 均置 `INDEX_NONE` 且排除普通摸牌监听，须二选一锁定）。
  - 在第 3 轮提案锁定 C 项拆包机制：参考 `StepDamageFrame` 冻结 `H07～H10` 的成熟模式（[HKDamageResolve.cpp:241-322](../../../Source/HeroKillCore/Private/Kernel/HKDamageResolve.cpp#L241)），`CommitCardMove` 对群攻先发必要移牌事实（`M02～M07/M13/M18`）并在该提交点构造 `C03` 及其历史冻结候选（**不得提前写入 `DispatchedFactIndices`**），待必要移牌窗结清、`N05` 与按张抽样锁威力完成后，再在 `StepTrickFrame` 投递该冻结 `C03` 窗；同步在 `HKTrickFlow.cpp:592` 的写前联合预留中计入拆窗所需的额外 1 格预算。同时明确非群攻 `UseCard` 末手打空时 `M07` 与 `C03` 的同包顺序（按 [006 第 55～57 行](../../HK-CORE-006/GUIDE.md#L55) 必要移牌先于其他用牌技）。

**012-R2-08 · 【阻断】E 项漏抓 6 处写点错指且缺多写点单字符串口径（影响 E 项全表签收）。** Gemini 独立全量比对 [HKAtomicCatalog.cpp](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp) 164 项与统一内核实发点，除提案已列清单外，新增确认 6 处错指：
- `G06`（60 行）：目录写 `PumpTurnLifecycle`，实发 `RotateToNextAliveTurnOwner`（[HKBattleFlowTurns.cpp:707](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L707)）；
- `T05`（69 行）：目录写 `PumpTurnLifecycle`，实发 `TryAdvancePhase`（[487 行](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L487)）与 `TryEndPlay`（[561 行](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L561)）；
- `A05`、`A12`（133、140 行）：目录写 `HandleStrikeDecision`，实发 `StepStrikeFrame`（[HKStrikeResolve.cpp:224,281](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L224)）；
- `H14`（163 行）：目录写 `CommitRecovery`，实发 `ExecuteRecoverHpInCurrentRoot`（[HKVitalityFlow.cpp:303](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L303)）；
- `J11`（193 行）：目录写 `PassThunder`，实发 `StepDelayedSettleFrame`（[HKDelayedFlow.cpp:706](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L706)）。

此外，`C10/11/12/13`、`D07`、`M03/04/06/11/12/18`、`S03`、`S09` 等均存在 2 处及以上实发函数，而 `FHKAtomicMomentDescriptor::WritePointOwner` 仅保留单个 `FString`。
- **最小修正**：第 3 轮提案补录上述 6 处追踪，并明确单字符串 `WritePointOwner` 在多写点场景下的统一登记规则（如：有共用写点填共用写点，多业务帧分别发布时填主责代表并在交接表与测试全量登记全部实际分支），并将 `HeroKillM6Batch7AuditTest.cpp:135–154` 升级为对全部 164 项完整限定名规范的全量自动核验，防止漏 `F` 或符号漂移复发。

**012-R2-09 · C 项直接耦合项与零风险顺手根治（第 3 轮并入范围）。**
1. **五谷公开池嵌套清空（直接耦合 C 项，建议并入 C 项）**：[HKTrickResolve.cpp:458](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L458) 任意锦囊退出均无条件执行 `ActiveHarvestPool.Reset()`，五谷期间触发嵌套锦囊会清空父五谷池。既然 C 项已将五谷取池/亮池迁入 `StepTrickFrame`，应一并改为按帧栈当前活跃五谷帧维护或恢复 `ActiveHarvestPool`，一步解决嵌套污染。
2. **P1-01 / P2-04 开局重开清理（低成本高回报，建议并入收口）**：在 [HKBattleFlowStartup.cpp:332-461](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L332) 校验全通过后统一调用 `ClearAllPendingContinuations()`，补清 `LastGroupTurn`、`LastGroupActor` 与 `bTestFailAfterDecisionCommit`；净删约 20 行重复重置代码、零风险，顺手消除挂起重开雷区并补 1 条对照反例。
3. **D 项派生令牌优化（非阻塞实现建议）**：推荐在 [OpenFlowRequest](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L319) 为涉暗手牌请求分配 `RequestSeq` 时直接按 `(OpenRequest.RequestSeq << 16) | (OptionIdx + 1)` 写入选项令牌，覆盖 `C04` 挂起后重开且数学保证零跨席泄露，同时可移除 `NextPrivateOpaqueToken` 为 `HKBattleFlowKernel.h` 节省 2 行声明。

## 顺序

1. **先补齐第 3 轮方案再定稿**：Codex 提案方先归档本第 2 轮材料至 `PlanDocs/HK-CORE-012/Round-02/`，按 `012-R2-01～09` 修订第 3 轮提案（补齐前置拆分设计、A 项异步摸牌承载与 4 处同步断点处理、五谷/舍身 `D05` 口径、C 项冻结 `C03` 延迟发布与预算预留、E 项新增 6 处与多写点规则、以及五谷池帧栈化与重开清理），交回 Gemini 独立终审（按规则第 3 轮为收口轮，结论为 `CONVERGED` 或 `BLOCKED`）。用户明确采纳并归档同步决定后再开 CRDocs L2。
2. **CRDocs 第 1 步（前置拆分与开局清理）**：按第 3 轮定稿先腾出 `HKBattleFlowKernel.h`（及临近 800 行实现文件）安全余量，并顺手用 `ClearAllPendingContinuations()` 清理 `TryStart` 重开遗留，跑定向回归与全 `Kernel` `< 800` 行校验。
3. **CRDocs 第 2 步（A 项统一异步摸牌与顺序）**：先落地可挂起摸牌承载单元，核普通摸二与未抵消无中的 `D04` 等待 → 实摸 → `M11 → M12 → M06 → D05` 顺序及 56 重洗封口传播；再逐一接入额外摸、杀之贪、追加、配装、判中、受限延时与舍身（重点核 4 处同步调用方断点及五谷/舍身 `D05` 口径）。
4. **CRDocs 第 3 步（B、C、D、E 依次收口）**：B 从 `ClaimSettlementBaseCard` 贯通获得子树、修 `M09` 原主有效校验并逐项留证 5 处 `false` 与 3 处回收分支；C 落地五谷帧内取池/帧栈化公开池及群攻 `M07 → N05 锁威力 → 冻结 C03 延迟窗`（含写前预算预留与 `RequiredEffectiveCardId` 正反对照）；D 独立落实私密选项隔离与跨席双局差分；E 随写点同步更新 164 项归属并升级全表自动守门测试。
5. **CRDocs 第 4 步（同版五项门禁与独审）**：同一候选执行工作树、`git diff --cached --check`、基线区间检查和未跟踪核对，`StaticGuard`、`Kernel` 全文件严格 `< 800` 行、`BuildEditor`、定向及全量无头回归（508 原名零回退、174/159/164 对账、新反例、`S19B.Fuzz`、综合模糊、十万守恒、5σ、`KP08`、`M6.Bench` 与热路径零 UObject）。独立 L2 通过并提交后再启动 [29A](../../HK-CORE-005/Steps/29A.md)，005 后续 573 行不减。

## 未核实

本轮为静态源码与脚本复核，未编译、未实跑新增反例，未逐条动态触发 164 项、复译全部 174 项旧断言，也未实测正式英雄、AI 整局、桌面 UI、战绩全字段转换或 Shipping 打包。保留 [CRDocs 延期边界](../../../CRDocs/DEFERRED.md)，不追改 M6 历史归档。

## 结论

**CHANGES_REQUESTED（打回修订第 3 轮，暂缓采纳与 29A）。** 提案对 A～E 五组问题的源码定性准确，但作为实施蓝图仍缺少 5 项直接决定能否一次闭合、避免再次返工的关键设计与口径（`012-R2-05～09`）：`HKBattleFlowKernel.h` 798/799 行无余量却缺前置拆分、`D04` 挂起击穿舍身/监听/杀之贪/配装 4 处同步调用方、五谷/舍身 `D05` 未拍板、C 项 `C03` 拆包遗漏 `M07` 顺序与防重放/额外预算、以及 E 项漏抓 6 处错指与多写点单字符串口径。请 Codex 提案方按 [交接规则](../../README.md) 保存第 2 轮材料，逐条回应 `012-R2-01～09` 并提交第 3 轮方案，交由 Gemini 独立终审收口。本结论不改动业务代码、测试、已采纳决定、项目记忆或 CRDocs。
