# HK-CORE-012 · 战斗内核复核与 Step 29A 准入

第 3 轮（收口终审） · Review Tier `L2` · 2026-12-30 · **CONVERGED**（Gemini 独立终审） · [第 3 轮完整提案](PROPOSAL.md) · [交接状态](STATUS.md) · [第 2 轮合并独审](../Round-02/REVIEW.md)

## 本轮核对了什么

本轮为第 3 轮收口独立终审，严格按 [交接规则](../../README.md)（L2 中等级、第 3 轮仅裁 `CONVERGED` 或 `BLOCKED`）、[HK-CORE-010 单机口径](../../HK-CORE-010/PROPOSAL.md#L11)、[项目规则第 9 条](../../../.claude/Rules.md#L68)、[HK-CORE-006 执行契约](../../HK-CORE-006/GUIDE.md#L33)、[HK-CORE-011 采纳决定](../../DECISIONS.md#hk-core-011)及[正式计划五项门禁](../../../.claude/Plan.md#L9)执行。本轮只审核方案，不修改任何业务源码、测试、提案正文、`DECISIONS.md`、`CRDocs` 或 `.claude` 记忆。

- **环境与基线事实**：Windows 本机工作区 `d:\TEmp\HeroKill`，分支 `codex/architecture-eval`，`HEAD` 为 `143f868`。`git status --short` 确认 `Source/`、`Tools/`、`.claude/`、`CRDocs/` 与 `PlanDocs/DECISIONS.md` 相对 `143f868` 零变更，仅 `PlanDocs/` 与 `docs/BattleKernelM1M6Audit.md` 存在本话题讨论稿。
- **独立源码与脚本核验范围（只读，未编译、未运行新增场景）**：
  1. **全目录行数复测**：用独立脚本按 `StaticGuard.py` 编辑器末行号口径（`count('\n') + 1`）与物理行数复测 `Source/HeroKillCore/{Public,Private}/Kernel/` 全部 77 个文件，并实测待迁出代码块行数（`CommitDraw` 183 行、`HandleTrickDecision` 258 行、`HKDelayedFlow.cpp` 测试布置与注入合计 161 行）。
  2. **逐条对照 `012-R2-01～09` 通读源码**：核查 `HKBattleFlowKernel.h`（全文 798 行）、`HKBattleFlowContexts.h`（全文 430 行）、`HKBattleFlowKernel.cpp`（全文 787 行）、`HKBattleFlowStartup.cpp`、`HKBattleFlowTurns.cpp`、`HKCardMoveWritePoint.cpp`、`HKBattleFlowCardIO.cpp`、`HKBattleFlowWindows.cpp`、`HKBattleFlowWindowStep.cpp`、`HKWindowListenerExecution.cpp`、`HKTrickFlow.cpp`、`HKTrickResolve.cpp`、`HKDamageResolve.cpp`、`HKDelayedFlow.cpp`、`HKNullifyFlow.cpp`、`HKSpecialInteractionFlow.cpp`、`HKSpecialInteractionDecision.cpp`、`HKBattleFlowCombatProb.cpp`、`HKActiveSkillFlow.cpp`、`HKLoadoutFlow.cpp`、`HKJudgmentFlow.cpp`、`HKStrikeFlow.cpp`、`HKBattleFlowSealsAndProb.cpp`、`HKBattleFlowQuotaAndModifiers.cpp`、`HKBattleFlowDiagnostics.cpp`、`HKBattleFlowTestSupport.cpp`、`HKBattleFlowTypes.h`、`HKEventFrame.h`、`HKTurnPhaseKernel.cpp` 及 `HKAtomicCatalog.cpp`。
  3. **全仓库符号与回归影响扫描**：独立脚本横查全 `HeroKillCore` 全部 11 处 `CommitDrawCards`、5 处 `CommitCardMove(..., false)`、3 处 `RecycleSettlementCardsForEvent(..., false)`、`ExecuteNextAppendedSubEffectInBattle` 全部调用点、`bResumingAction/bResumingOpportunity` 作用域守卫、`ProvideCard` 全部引用、`ActiveHarvestPool` / `NextPrivateOpaqueToken` / `TestOnly_GetNextIds` / `D04` / `D05` / `M07` 在全 `Source/HeroKillTests/` 的既有断言依赖，并对 `HKAtomicCatalog.cpp` 全部 164 项做词边界精确定义匹配与统一核实发函数全量反查。

## 属实

经独立对照源码与脚本复核，第 3 轮提案对 `012-R2-01～09` 的**全部九项回应均已实质落地且与源码事实吻合**，未发现逻辑矛盾、不可落地设计或新的阻断级架构缺口：

| 意见编号 | 第 3 轮核销结果与独立源码证据 |
| --- | --- |
| `012-R2-01` | **已闭合（属实）。** 提案 E 节与「未核实」已将 164 项全表归属核查与按族/批准矩阵动态实测清晰分列，不强制增设 164 套新场景；专段列明「`C06` 当前未完成」。脚本复核确证全 `HeroKillCore` `ProvideCard` 仅见写点/预检两处定义及 `HKSpecialInteractionFlow.cpp:286,445` 两处赋值（均缺 `LogicalCard` 且公共参与者未表达独立受益席），禁止虚构提供动作或靠改字符串核销符合 [006 最小定义](../../HK-CORE-006/GUIDE.md#L11) 与 [06.01](../../HK-CORE-006/Steps/28C-06.md#L41)。 |
| `012-R2-02` | **已闭合（属实）。** 提案 A 节第 52、66、72 行已将两段式舍身与普通入手彻底分流：Step 0 发待分配 `D04` 并私密暂存（不发 `D05/M11/M12/OnDraw`），回执写回 `PendingDrawnIds` 后才入 Step 1；双空零张无 `S16/S17`，有牌发 `S16` 并验跨回收拒绝后原号重提；交付按实体与接收席发 `M11/M12/M06`（同席 2×`M11` + 1×`M12`，异席 2×`M11` + 2×`M12`），最后获得子树结束后仅一次 `S17`，且交付不补普通 `D05`。与 [009-R2-N1](../../DECISIONS.md#L281) 及 `HKSpecialInteractionFlow.cpp:584-733` 完全一致。 |
| `012-R2-03` | **已闭合（属实）。** 提案 C 节第 99、108 行保留 `HeroKillS28C12FullChainA_Test.cpp:238`（抽样前 `N05` 等待）与 `HeroKillM5R8SpecialAndParityTest.cpp:586`（`11.09` 通配），补齐非空 `RequiredEffectiveCardId` 匹配与错印对照（对应 `HKBattleFlowCombatProb.cpp:401-410`）、在其他用牌技等待时核实际判定记录/随机流/本事件威力、锁后受效前改变可变条件再恢复验证不重掷不改锁值，并锁定妙笔负例按 `31I-09` 用红桃手牌、正式英雄留 `31I`。 |
| `012-R2-04` | **已闭合（属实）。** 提案「建议顺序」第 4 步（第 166 行）已补齐 `git diff --cached --check`，与工作树 `git diff --check`、基线至候选提交区间检查及未跟踪新增文件核对形成完整同版门禁，对齐 [正式计划第 15 行](../../../.claude/Plan.md#L15)。 |
| `012-R2-05` | **已闭合（属实）。** 独立行数扫描确认提案第 31～39 行引用的全部末行号与 `StaticGuard.py` 口径分毫不差（`HKBattleFlowKernel.h` 799、`HKBattleFlowContexts.h` 431、`HKCardMoveWritePoint.cpp` 769、`HKTrickResolve.cpp` 763、`HKDelayedFlow.cpp` 780、`HKBattleFlowKernel.cpp` 788、`HKStrikeResolve.cpp` 791、`HKKernelWritePoints.cpp` 781、`HKBattleFlowTurns.cpp` 737、`HKLoadoutFlow.cpp` 745、`HKSpecialInteractionFlow.cpp` 737）。独立实测待迁出代码块：`CommitDraw` 183 行、`HandleTrickDecision` 258 行、`HKDelayedFlow.cpp` 测试布置/注入合计 161 行、`HKBattleFlowKernel.h` 根续点/请求状态/内联查询合计可净减 ≥60 行，预算真实可落地且设定「任一达到 800 行即停」硬边界。 |
| `012-R2-06` | **已闭合（属实）。** 提案 A 节第 57～70 行锁定「不增第 13 种业务帧、由各发起帧或根续点持有独立摸牌值状态 + 栈顶推进/父帧回执」模型，既兼容既有 11 类业务帧池与原例 69 全层只读快照，又把 4 处同步断点（舍身 `PendingDrawnIds`、监听摸牌 `bActionSucceeded/bSkillApplied/S08` 及 `bCountOnSuccessOnly` 预占、杀之贪 `FinalizeDeferredEffect` 核实际回执、配装 `bLoadoutApplied`）与无中生有 `CurrentTargetIdx`、普通主动技、追加、判中、受限延时全数转为回执消费；统一 `D04` 与普通 `D05` 为 `PerBatch / BusinessBatchId`（对齐 `HKTurnPhaseKernel.cpp:635`），移除正常摸 `PerPhase` 发布由 `Draw_AfterD03` 发起并由 `Draw_AfterD04` 续跑重读 `PendingDrawModifierDelta` 杜绝双发；完整交代 `56` 重洗故障沿 `bStateMutated → SealFault(InternalWriteFailure) → Faulted` 传回并清请求与回执的路径。全测试扫描未发现依赖 `D04=PerPhase` 或 `D05` 早于 `M11/M12` 的冲突断言。 |
| `012-R2-07` | **已闭合（属实）。** ① 两类暂存 `D05` 口径已直接拍板无歧义：五谷公开亮池无普通 `D04/D05`，舍身私密暂存及最终交付均不发普通 `D05`、暂存不发 `M11/M12` 或发动者 `OnDraw`；② C 项群攻拆窗严格对齐 `StepDamageFrame` 冻结模式（`HKDamageResolve.cpp:241-322`）：写前联合预留 `1 + 必要移动有窗 + 延后 C03 有窗`（`N05` 独立核算，未消费部分在空窗/失败/中断/清栈各释放一次），`CommitCardMove` 提交时构造必要移动事实与冻结 `C03`（含历史候选与空集）并暂存本帧、不提前写 `PublishedFacts`/`DispatchedFactIndices`（规避 `HKBattleFlowWindows.cpp:362` 防重放误吞），`StepTrickFrame` 按「必要移动 → `N05` → 按张锁威力 → 投递冻结 `C03` 窗 → 逐目标反制」执行；③ 非群攻 `UseCard` 保持同包，将必要移动（含末手 `M07` 与适用 `M13`）排在 `C03` 之前，投影/预演/监听一致（扫描既有测试未见要求 `C03` 早于 `M07` 的反断言）。 |
| `012-R2-08` | **已闭合（属实）。** 独立全量脚本复核 `HKAtomicCatalog.cpp` 全部 164 项（58 种字符串），确证缺前缀 `F` 恰为提案第 122 行所列 29 行（`CommitMoveBatch` 24、`CommitDraw` 4、`CommitOpeningDeal` 1，含 `L11`）；确认第 2 轮新增 6 处错指（`G06` `HKBattleFlowTurns.cpp:707`、`T05` `487/561`、`A05/A12` `HKStrikeResolve.cpp:224,281`、`H14` `HKVitalityFlow.cpp:303`、`J11` `HKDelayedFlow.cpp:706`）及 `G01` 委托 `HKBattleFlowSealsAndProb.cpp:232` 全部准确补录；单字符串 `WritePointOwner` 口径（共用生产写点取共用点、独立多分支以常规主流程为代表并在测试期望表与交接表逐分支登记全集合）与 `HeroKillM6Batch7AuditTest` 164 项全量自动守门设计完整可落地。 |
| `012-R2-09` | **已闭合（属实）。** ① 五谷公开池移除全局可变 `ActiveHarvestPool` 副本，改由五谷帧自有记录、观察视图从栈顶向下取最近仍公开的五谷帧，选牌只扣本帧、普通子锦囊退出不动父池、子五谷退出恢复父池，一步根治 `HKTrickResolve.cpp:458` 嵌套清空；② 开局重开清理并入第 1 步，在 `TryStart` 全拒绝检查通过后复用 `ClearAllPendingContinuations()` 并补清 `PendingActiveSource`、`bPendingActiveSkillStart`、快照与游标、待消费回执、`LastGroupTurn`、`LastGroupActor` 与开发宏 `bTestFailAfterDecisionCommit`（核对 `HKBattleFlowKernel.h:666-797` 全部成员变量确无其他跨局漏清项，`bResumingAction/bResumingOpportunity` 确由 `TGuardValue` 保护）；③ D 项采纳 `OpenFlowRequest` 按 `(uint64(RequestSeq) << 16) | (OptionIdx + 1)` 仅对 `NullifyRespond`/`DirectAssignSelect` 派生令牌并删 `NextPrivateOpaqueToken`，核查 `RequestSeq`/`OpaqueToken` 均为 `uint64`、`OpenResponseRequest` 经 `C04` 挂起恢复后亦走 `OpenFlowRequest`、`TestOnly_GetNextIds()`（`HKBattleFlowTestSupport.cpp:11`）不含该字段且全测试零硬编码 `10000001`，同时附加 48 位/65535 项越界保护。 |

## 不成立或说重了

无。本轮提案在玩法 P1、工程门禁、降级非阻断项及延期边界上的分级校准均严格遵循 [HK-CORE-010](../../HK-CORE-010/PROPOSAL.md#L13) 与 [项目规则第 9 条](../../../.claude/Rules.md#L68)，未见夸大阻断或逃避门禁情形。

## 遗漏

**本轮未发现阻断级遗漏。** 以下 5 条为独立源码复核提炼的**非阻塞实施提醒**，留作后续 CRDocs L2 编码与代码审查时的核对要点，不构成 `BLOCKED` 依据：

- **`012-R3-N1`（A 项帧内接入与恢复序）**：源码扫描确认 `ExecuteNextAppendedSubEffectInBattle` 除 `Advance()` 根续点（`HKBattleFlowKernel.cpp:563`）外，还在 `HKStrikeResolve.cpp:82,103`（当前 791 行，提案约定不直接追加）调用；落地 `APPEND_DRAW` 异步回执时须避免撑爆 `HKStrikeResolve.cpp` 800 行红线（宜借公共推进助手或先腾出余量）。此外，`StepWindowFrame`（`HKBattleFlowWindowStep.cpp:20-120`）同时承载监听摸牌与配装摸牌，恢复推进 `PendingDraw` 与消费回执**必须排在第 110 行 `!SettlingSkill.IsEmpty()` 发布 `S08` 之前**，防止 `D04` 挂起恢复时提前结清技能。
- **`012-R3-N2`（C 项转化/仿用群攻的 `C07/C08` 归属）**：`HKCardMoveWritePoint.cpp:252-261` 对转化、仿用与零底牌同批还会生成 `C07/C08`。实施群攻拆分必要移牌与冻结 `C03` 时，须在 `CRDocs/IMPLEMENTATION.md` 明确转化/仿用群攻（如 `HeroKillM5R8SpecialAndParityTest.cpp:586` `11.09`）的 `C07/C08` 是随提交包还是随冻结 `C03` 落盘，并确保不重发、不被防重放拦截。
- **`012-R3-N3`（C 项 `GetActiveHarvestPool()` 接口兼容）**：源码扫描确认至少 8 份既有测试调用 `const TArray<int32>& GetActiveHarvestPool() const`（`HKBattleFlowKernel.h:257`）。移除全局 `ActiveHarvestPool` 成员变量后，建议将 `GetActiveHarvestPool()` 改为返回栈顶最近已公开五谷帧的 `HarvestPoolCardIds` 常量引用（无公开池时返回函数内 `static const TArray<int32> Empty;`），实现零调用点破坏且与 `BuildObserverView` 同源。
- **`012-R3-N4`（D 项 `OpenFlowRequest` 越界报错返回通道）**：`OpenFlowRequest`（`HKBattleFlowKernel.h:563`）当前返回类型为 `void`。落地“请求号 ≤ 48 位、选项 ≤ 65535 项，越界在开放前报错禁止截断”时，须明确在越界分支触发 `SealFault(EHKFaultCode::InvalidFrameState, ...)` 或将签名改为返回 `bool` 并由调用方检查，禁止越界后留下静默空请求。
- **`012-R3-N5`（E 项多分支期望表补充核对）**：独立全量扫描确认除提案第 135 行已列 `T05、C10～13、D07、M03/04/06/11/12/18、S03、S09` 外，统一核内 `G05`（开局首轮 `PrepareOpeningStateAndFacts` + 后续轮 `PumpTurnLifecycle`）、`G07/G08`（死亡终局 `CheckAndTriggerImmediateTerminal` + 牌尽/轮限平局 `PumpTurnLifecycle`）、`T01`（`PumpTurnLifecycle` + `RotateToNextAliveTurnOwner`）、`H13`（扣血投影 `StepDamageFrame` + 体力流失 `LoseHpInternal`）与 `S02`（`TryDeactivateSource`、`MarkOwnerDead`、`TryRemoveContributor`、`TryReplaceAnchorInternal`）亦存在多分支实发点；CR 阶段登记全表分支集合时应一并覆盖。

## 顺序

**不改。** 完全同意第 3 轮提案「建议顺序」1～4 步（用户明确采纳并按 [PlanDocs 规则](../../README.md) 完成决定记录与归档后，才开 CRDocs L2）：

1. **第 1 步（前置职责迁移与重开清理）**：先按行数预算完成 `HKBattleFlowKernel.h` 及临近 800 行实现文件的职责迁移与余量核验，再在 `TryStart` 校验全通过后复用 `ClearAllPendingContinuations()` 并补清残留字段，跑定向回归、原例 56/69/重开/嵌套恢复等价对照与全 `Kernel` `< 800` 行检查。
2. **第 2 步（A 项统一异步摸牌与顺序）**：先打通正常摸二与未抵消无中生有的 `D04` 等待 → 实摸 → `M11 → M12 → M06 → D05` 后窗 → 回执消费及原例 `56` 写后故障传播，再逐一接入额外摸、杀之贪、追加、配装、判中、受限延时与两段式舍身（落实五谷/舍身均无普通 `D05` 唯一口径及 `012-R3-N1`）。
3. **第 3 步（B、C、D、E 依次收口，F 按触发点复查）**：B 贯通 `ClaimSettlementBaseCard` 获得子树、修正 `M09` 有效异席原主校验并逐项留证 5 处移牌 `false` 与 3 处回收 `false` 分支；C 落地五谷帧内按存活人数取池/栈顶恢复公开池及群攻 `M07/M13 → N05 锁威力 → 冻结 C03 延迟窗`（含写前多 1 格预算预留、`RequiredEffectiveCardId` 匹配/错印与锁后变更对照及 `012-R3-N2/N3`）；D 独立完成派生私密选项令牌与跨席双局差分（含 `012-R3-N4`）；E 随写点同步修正 29 条缺 `F`、原列与新增 6 处错指，升级 164 项全量自动守门并如实留证 `C06` 未完成边界（含 `012-R3-N5`）。
4. **第 4 步（同版五项门禁与独立 L2 代码审查）**：同一候选核中文注释、工作树 `git diff --check`、暂存区 `git diff --cached --check`、提交区间与未跟踪核对、`StaticGuard` 零错零警、全 `Kernel` 编辑器末行严格 `< 800` 行、UE 5.4.3 `BuildEditor` 与定向及全量无头回归（508 既有名及有效断言零回退、174 原名、159 编号、164 归属、新增正反例、`S19B.Fuzz`、综合模糊、十万守恒、5σ、`KP08`、`M6.Bench` 与热路径零 `UObject`）。独立 L2 通过并提交后，再启动 [Step 29A](../../HK-CORE-005/Steps/29A.md#L40)。

## 未核实

以下范围属方案阶段已知未核实项与保留假设，按第 3 轮规则留待用户采纳后的 CRDocs L2 实测或对应正式步骤验证：

- **待 CRDocs L2 实测**：前置拆分后的真实编译与最终末行余量、A～E 全部新增正反例（含 56 写后故障恢复、同来源最后额度竞争、群攻预算恰足/差一、五谷嵌套恢复与跨席双局差分）、508 既有回归在新顺序（`M11→M12→M06→D05`、非群攻 `M07/M13→C03`）下的零回退表现，以及全表 164 项动态证据与 `C06` 缺口处置。
- **保留的正式内容与后续步骤边界**：五谷免疫/存活数/威强/蝶魂完整联动、芦叶枪双底/手捧雷/救回后集权、妙笔红桃负例、正式辅印换槽与 11 种辅印全档位、39 名正式英雄、整局 AI、桌面 UI、会话复用、战绩全字段转换与 Shipping 打包，分别按 `29A～32K`、`33～39` 及 [CRDocs 延期清单](../../../CRDocs/DEFERRED.md) 承接；不追改 M6 历史归档，不提前塞入 29A。

## 结论

**CONVERGED（第 3 轮独立终审收敛通过，提交用户决定是否采纳）。** 第 3 轮提案已逐条闭合第 2 轮全部 9 项意见（`012-R2-01～09`），前置行数拆分预算、A 项异步摸牌承载与 4 处同步断点处理、五谷/舍身 `D05` 唯一口径、C 项五谷池帧栈化与群攻冻结 `C03` 拆窗/预算预留、D 项派生私密令牌与越界保护、E 项 29 条缺 `F` 与新增 6 处错指及 `C06` 未完成边界、以及同版 `git diff --cached --check` 门禁均已与真实源码核对一致，具备直接进入后续 CRDocs L2 实施的完整蓝图；5 条实施细节提醒（`012-R3-N1～N5`）记为非阻塞参考，不阻碍收敛。**在用户明确采纳并指定收口方完成 `DECISIONS.md` 登记、三轮归档及计划同步前，继续暂缓业务代码整改与 Step 29A，保持业务源码、测试、`CRDocs`、M6 归档与项目记忆不变。**
