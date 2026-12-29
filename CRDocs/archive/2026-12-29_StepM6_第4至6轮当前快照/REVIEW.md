# 独立审核记录（REVIEW）

## Step M6 第 6 轮（第 1～2 批阶段复核）· 2026-12-29 · L2 · 第 2 批放行（整体 M6 仍 REJECTED，待第 3～8 批）

### 第 2 批阶段复核结论（2026-12-29 · 含用户批准全选 A：1A～6A 兼容实现）

独立复核第 6 轮**第 2 批交付**（18 份 Kernel 源码、9 份测试源码及交接台账，分支 `codex/architecture-eval`，基线 `21ded6f`）。按 [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)、[010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)、[规则第九条](../.claude/Rules.md#L68)与用户全选 A（`1A～7A`）裁决逐项审查源码 diff、测试断言、隔离边界及工程门禁。**未发现正式玩家或 AI 路径 P0/P1，无阻断缺陷；第 2 批（含 `1A～6A` 兼容实现、16 项本批原例与 `56/59` 补齐）阶段门禁全部闭合，准予进入第 3 批。整体 Step M6 仍未闭环，维持 `REJECTED`（`M6-R1-01/02/03/04/06` 仍 `OPEN`，`05` 与 `M2-D04` 维持 `RESOLVED`），暂不提交 Git、不进入 `29A`。** 活动区保留第 4～6 轮，无需新增归档。

#### 1. 独立工程复跑与范围边界核查

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立编译与静态 | `BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，Target is up to date）；`StaticGuard.bat` 退出码 `0`（282 文件，最长 947 行，`ERROR 0 / WARN 0 / INFO 14`）；`Kernel/` 全部 76 文件严格 `< 800` 行（最长 `HKStrikeResolve.cpp` 790、`HKBattleFlowKernel.h` 789、`HKKernelWritePoints.cpp` 780、`HKDelayedFlow.cpp` 779、`HKBattleFlowKernel.cpp` 776）。 |
| 独立全量无头回归 | 独立执行 `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出码 `0`，**[主树全量 503/503 全绿](../AutomationReports/Run_20261229_114135_0f0cbc/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`、`HK008`、`S28C10` 及第 2 批全部 18 项原例，确认 1A～6A 对全工程零回归）。同步核验执行者定向报告 [Run_20261229_111308_7157f4](../AutomationReports/Run_20261229_111308_7157f4/index.json) 确为 155/155 零失败。 |
| Diff 与越界检查 | `git diff --check` 与 `git diff --cached --check` 均退出码 `0`，无 `Binaries/`/`Intermediate/`/`DerivedDataCache/`/`Saved/` 构建脏产物混入；按修改时间戳核验 `PlanDocs/`、`Content/`、`Config/`、`Tools/`、`.claude/` 及第 3～8 批测试（含 `HeroKillS19BFuzzTest.cpp`）零改动，`7A`（`124` 后段）合规留待第 4 批。 |
| 行号脚本核验 | 脚本用精确编辑器行号（`ReadAllLines`）逐项核验 [IMPLEMENTATION.md](IMPLEMENTATION.md#L53-L129) 第 1 批 + 第 2 批全部 **29/29** 个 `RunTest` 行号，100% 精确匹配。 |

#### 2. 获批 A 方案（1A～6A）内核源码独立审查

| 方案 | 独立审查结果与边界确认 |
| --- | --- |
| **1A / 2A / 5A**（`56/59/149`） | **通过。** [HKBattleFlowTypes.h](../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h#L596)、[HKCardMoveWritePoint.h](../Source/HeroKillCore/Public/Kernel/HKCardMoveWritePoint.h#L66)、[HKDelayedFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L8) 全部受限类型与 `TestOnly_ValidateAndPlaceCustomDelayed` / `TestOnly_SetFailBeforeDelayedDraw` 严格包裹于 `#if WITH_DEV_AUTOMATION_TESTS`；写前拦截全部 5 类非法参数（空谓词/`Suit=None`/`Color=None`/`MinRank>MaxRank`/`DrawOnSuccess<0`）且零副作用；`StepDelayedSettleFrame` 在延时牌真实 `CommitCardMove` 弃置后执行故障 `SealFault` 或真实 `CommitDrawCards` 补摸；正式 `TryPlaceDelayedTrick` 零放宽。 |
| **3A**（`72/86`） | **通过。** [HKActiveSkillFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L8-L239) 实现 `PreviewActiveSkillEligibility` / `TrySetActiveSkillIntent` / `TryCancelActiveSkillIntent` / `TryCommitActiveSkillIntent`，与 `StrikeIntent` 对称并在全部三处清理点（`HKBattleFlowStartup.cpp:347`、`HKBattleFlowTurns.cpp:12`、`HKBattleFlowDiagnostics.cpp:66`）同步重置；取消零移牌零计次零抽样，提交立即清空防重放。 |
| **4A**（`93`） | **通过。** [HKLoadoutAssembly.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L401-L575)、[HKLoadoutEvaluation.cpp](../Source/HeroKillCore/Private/Kernel/HKLoadoutEvaluation.cpp#L385-L398) 与 [HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp#L80-L137) 严格包裹 `#if WITH_DEV_AUTOMATION_TESTS`，显式拒绝 `EHeroKillLoadoutMode::Official`（严守 `B37～40`），采用影子副本原子提交/回滚，复用 `FHKSourceRegistry` 同名策略（`Reject`/`Merge`/`Independent`/跨策略冲突）与既有 `int64` 万分比管线（`EOp::AddBp`）。 |
| **6A**（`152`） | **通过。** [HKSourceRegistry.h](../Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h#L73)、[HKJudgmentFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L512-L587)、[HKJudgmentDecision.cpp](../Source/HeroKillCore/Private/Kernel/HKJudgmentDecision.cpp#L66-L182) 与 [HKDecisionPolicy.cpp](../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp#L164) 按逆时针逐席收集活跃 `JudgeModify` 来源并按 `(Priority 降序, SourceInstanceId 升序)` 稳定排序，无显式来源时回退 `bHasJudgeModify`；询问与提交双重重验存活/在位/封锁/世代/额度/未用；策略门禁仅对开放的多来源 `JudgeModifyCard` 放行显式来源字段（`!Sub.bAccept` 放弃分支、旧单来源改判与其余 22 类请求均保持零放宽），旧牌立弃先结清 `M02` 弃牌子树再问下一来源。 |

#### 3. 本批 18 项原例（56/59 补齐 + 第 2 批 16 项）逐项独审判定

对照 `git show 21ded6f:Source/HeroKillTests/Private/*` 与 [M6_R5_FOLLOWUP.md](M6_R5_FOLLOWUP.md) 逐项核实全部断言与正反例，**18/18 全部闭合为“等价”**：

| 原例 | 实核入口 | 独审判定 | 独立反查要点 |
| ---: | --- | --- | --- |
| 56 | [S19A L123](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L123) | **等价（1A 闭合）** | 延续第 1 批三段封口并补齐第 4 段（L313～361）：受限延时 `DrawOnSuccess=1` 弃延时牌后补摸前注入 `InternalWriteFailure`，核弃牌留弃堆、离判定区、未补摸、禁推进与正例补摸 +1 对照。 |
| 59 | [S19A L46](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L46) | **等价（2A 闭合）** | 延续第 1 批部分提交封口并补齐第 3 段（L115～174）：逐项拒空谓词、`Suit=None`、`Color=None`、`RankMin>RankMax`、`DrawOnSuccess=-1`，均核非空错误与手牌/判定/弃堆/移牌号/编号/预算/三流全零变及续推至席 1 出牌。 |
| 70 | [S19B L27](../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp#L27) | **等价** | 核齐演武化杀红费门槛与 5 类非法 JSON 拒载诊断及旧快照保持；双点重验覆盖禁用、阵亡、缺费、限次、费用溢出（`MAX_int32+1`）、未绑定自带、颜色不足保号重试、装备离区真实注销、整局限次与零值不限，尾项均继续。 |
| 72 | [S20 L40](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L40) | **等价（3A 闭合）** | 核齐阶段外与缺费意图/直发双拒、设意图零移牌零计次、跨席取消拒、本席取消全状态零损与重取消拒、重设提交立清意图、`D05` 探针实证“先计次（1/1）后效果”、付 1 摸 2、重放提交拒与超限双拒。 |
| 75 | [S20R2 L80](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L80) | **等价** | 撤掉直击捷径，走真实出杀意图→提交→放弃防御，核 `H08==1`、扣至 3 血、强制 `SK_M` 先摸 1 再问 `SK_O`、`SK_U` 零次、确认再摸 1、`H09==1`、清栈、杀入弃堆与 `TryEndPlay`。 |
| 77 | [S20R2 L122](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L122) | **等价** | 监听层、主动层与配装层（前序 `EFF_MODIFY_DAMAGE@AfterDealDamage` + 后序带费强制）三路均零计次/零费/零漏斗/无残栈无故障隔离且顶层可续。 |
| 78 | [S20 L285](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L285) | **等价** | 配装强类型锁定技先经无关时点核零弹窗/零记录/零日志/零计次/无误摸，再触 `AfterDealDamage` 核不弹窗自动摸 1、10000 阈值零随机流、`D05` +1、回合计次 1 与执行记录生效。 |
| 79 | [S20 L332](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L332) | **等价** | 核齐问前零抽样、放弃手牌不变与“无有效判定”、缺费保号重试、5000bp 自然推流与计次 1、延迟选目标前计次已落账（1/1）、部分失效保号与全部失效 `NaturalSuccessTargetLost` 不退不重扣。 |
| 85 | [S20R2 L200](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L200) | **等价** | 核齐放弃夹带拒、仅选目标窗（仅 `Seat:` 项）夹带分支键保号拒与重提摸 1、仅选分支窗（`StrikeAfterDodgeChoice`）夹带目标席保号拒与重提扣 1 血。 |
| 86 | [S20R2 L276](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp#L276) | **等价（3A 联动）** | 持红牌不可执行主动技（`EFF_FOLLOWUP_STRIKE`）的 `TrySetActiveSkillIntent` 与 `TryActivateActiveSkill` 双拒且不残留、手牌/弃堆/移牌/计次/自然记录/三流/日志全零；另含未授权转化拒与合法红牌转化正例。 |
| 91 | [S21R L115](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L115) | **等价** | 保留确认与放弃两局，并补同根 4 伤致濒死→第 5 张实体药自救→恢复同根（`ActiveRootEventId==HitEv`）→非法嵌套转化跳过（日志含 `EFF_VIRTUAL_CARD_CONVERT`、零次零流）→合法子技放弃收尾释预算。 |
| 93 | [S21A L304](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L304) | **等价（4A 闭合）** | 核齐 Reject、Merge 注册表撤一保留、演示双主印等级覆盖（`5000→3000`）与 `Independent` 双触发；新增 4A 临时状态 `+2000bp` 合并单判 `5000bp` 计次 1 → 撤除回落 `3000bp` 计次 `1→2`，同步验 `Reject`/跨策略冲突/`Independent` 及正式模式 `Official` 拒载。 |
| 94 | [S21R L245](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L245) | **等价** | 核齐单底牌放行、双底牌转化无懈前未摸/错牌保号重试/无懈抵消不摸且双底牌与无懈全入弃堆清栈、零底牌转化无懈前未摸/放行摸 2 无误弃清栈释预算。 |
| 95 | [S21R L342](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L342) | **等价** | 核齐主动混带伴生效果装配期写前拒载、强制与可选两条触发式转化同局均零损隔离（零请求/零费/零流/零次/零记录、日志均含 `EFF_VIRTUAL_CARD_CONVERT`）且合法后项摸 1 计次 1。 |
| 146 | [S28A L77](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L77) | **等价** | 核齐群攻、沉鱼付牌转移重算豹头与防具及旧号/回传拒、整笔转伤保原源、双层无懈、借刀双支保武器、五谷剩牌弃置、嵌套攻击压栈恢复外层重签更大 `RequestSeq` 与决斗轮询交替出杀。 |
| 147 | [S28A L377](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L377) | **等价** | 核齐防具单次禁重判与下机会恢复、技能 B191 翻前取消回合封锁与下回合解封重开、取消 `J07==0`、逐人改判旧牌立弃与有效花色覆盖、取牌不误弃、无牌 B112 不计 `Unmatched`、雷伤救回取牌与传递/留原席。 |
| 149 | [S28A L254](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L254) | **等价（5A 闭合）** | 核齐三席双层反无懈重开与错牌保号、技能翻前取消锁、内外嵌套改判分席恢复、雷留席 1 接画地跳出牌；新增 5A `OTHER`（黑桃命中摸 1）挂于雷后，核雷 `L1` 留当前持有席 1、`OTHER` 离区入弃堆、席 1 手牌 +1 与守恒。 |
| 152 | [S28A L640](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L640) | **等价（6A 闭合）** | 核齐技能取消跨回合解封、异席逐人改判、双延时 `[A, B]` 跨轮保序、雷击 B132/B83；新增 6A `{1,SRC_A}/{1,SRC_B}+{2,SRC_A}` + `M02` 弃牌子树探针，实证旧牌立弃先结清弃牌子树再问 `SRC_B`、重用 `SRC_A` 拒保号保牌、`SRC_B` 与跨席同名 `SRC_A` 均成功、`J06==3`/`J04==1`、栈空守恒。 |

#### 4. 非阻塞提醒（不阻断第 2 批，供第 3～7 批提前防范）

1. **行数余量预警**：[HeroKillS28ARegressionFixesTest.cpp](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp) 已达 **947 行**（距 1000 行预警仅余 53 行），第 5 批改动原例 `150/151` 前建议先评估拆分测试文件；`HKBattleFlowKernel.h` 已达 **789 行**（距 `< 800` 红线仅余 11 行）、`HKStrikeResolve.cpp` 790 行，第 6/7 批新增只读接口或写点前须先核余量或落入独立单元。
2. **公用预检防漂移建议**：[HKActiveSkillFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp) 中 `PreviewActiveSkillEligibility` 与 `TryActivateActiveSkill` / `TryActivateLoadoutSkill` 存在重复预检段（当前一致），后续第 4/5 批若触及主动技预检变更，建议收口为单一私有预检辅助函数防漂移。
3. **交接台账笔误顺手修正**：[IMPLEMENTATION.md](IMPLEMENTATION.md#L60) 原例 `58` 的注册名误写为 `HeroKill.S19A.Recycle.OrderIsolationAndNoDoubleShuffle`（真实注册名为 `HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes`，行号 `L702` 准确），下批更新文档时顺手修正即可。

- **累计核销进展**：第 1 批（13 项，含 56/59 补齐）+ 第 2 批（16 项）共 **29/76 项**已通过独立 L2 阶段复核（剩余 47 项原例分布于第 3～6 批）。
- **下一步**：用户可批准执行者启动 **第 3 批（14 项：`36, 66, 67, 68, 97, 98, 99, 100, 101, 102, 104, 105, 107, 110`；`106` 随组复验）**，完成后停下送独立 L2 复核。

---

### 第 1 批短补漏复核结论（2026-12-29）

独立复核第 1 批短补漏（2 份 Kernel、3 份测试及交接文档，分支 `codex/architecture-eval`，基线 `21ded6f`）。**第 1 批（步骤 0 + 1A/1B/1C/1D）阶段门禁全部闭合，准予进入第 2 批；整体 Step M6 仍处于进行中（最近全量独审维持 `REJECTED`，`M6-R1-01/02/03/04/06` 仍 `OPEN`，`05` 与 `M2-D04` 维持 `RESOLVED`），暂不提交、不进入 `29A`。**

| 复核项目 | 独立核查结果与证据 |
| --- | --- |
| 独立工程复跑 | `BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development）；`StaticGuard.bat` 退出码 `0`（282 文件，最长 944 行，`ERROR 0 / WARN 0 / INFO 13`）；`Kernel/` 全部 76 文件 `< 800` 行（最长 `HKStrikeResolve.cpp` 790 行、`HKBattleFlowKernel.h` 777 行、`HKBattleFlowKernel.cpp` 771 行）；两类 `git diff --check` 退出码 `0`，无构建脏产物；独立全量回归 **[Run_20261229_102625_4448de](../AutomationReports/Run_20261229_102625_4448de/index.json) 503/503 全绿**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中）。 |
| 生产代码补强 | [HKBattleFlowCardIO.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L150-L154) `CommitCardMove` 已补齐与 `CommitDrawCards` 对称的 `OutResult.bStateMutated` 故障封口；[HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L179-L183) `TryStart` 已补齐 `bIsHuman && Faction != Ally` 写前拒绝守卫，且全量 503/503 零回归。 |
| 原例 `58`（阻断项） | **等价（已闭合）**。[S19A L792～822](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L792-L822) 补齐 `bShuffle=false`（洗牌流 0、席 0 首牌 1）vs `bShuffle=true`（同种子双开洗牌流、双手牌、余牌堆完全一致且异于未洗牌）双对照，以及死人调用 `TryRecoverHp` 拒绝（`ActualRec==0`、`bAlive==false`、`CurrentHp==0`）。 |
| 原例 `62`（阻断项） | **等价（已闭合）**。[S19A L455～485](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L455-L485) 补齐跨两轮同席同参数 `AdvancePhase(Seat=0,Phase=1)` 各自生成独立根号并独立记录 `RootCommand` 与 `InputSequence[0]`、不误去重，同时明确统一内核单根 `InputSequence` 与旧全局 `InputHistory` 口径差异。 |
| 原例 `145`（阻断项） | **等价（已闭合）**。[S28 L68～85](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L68-L85) 补齐真人配敌方拒绝与纯 AI 双阵营开局；[L229～289](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L229-L289) 补齐七席武器 3 / -1 马 / +1 马叠加真实被动光环（`EFF_AURA_ATTACK_RANGE +2`、`EFF_AURA_DISTANCE_OFFSET -5`、禁用归零、启用恢复）实时距离校验；[L125～134](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L125-L134) 补齐空目标锦囊写前拒绝（零移牌/零扣牌）并明确显式目标口径。 |
| 行号与顺手项 | 脚本逐项核验 [IMPLEMENTATION.md](IMPLEMENTATION.md#L53-L67) 全部 **13/13** `RunTest` 行号精确匹配；顺手项 `56`（L178 原因非空、L216～252 洗牌流不重洗与 `D07` 监听 `ReservedCount==0`）、`61`（L299 挂起原因）、`63`（L503～549 全部拒用段席 1 体力/弃堆/栈/预算/三流零变）与 `144`（L423～429 `G08` 载荷及判定区延时实体保留）均已到位。 |

- **第 1 批 13 项最终核销汇总**：`30`、`40`、`53`、`58`、`61`、`62`、`63`、`144`、`145`、`148` 共 10 项**等价闭合**；`54` **已批准变化闭合**；`56`、`59` **本批范围闭合**（`56 延时补摸` 与 `59 五参数` 旧夹具差异留待第 2 批硬停点交用户裁决）；1D 原例 `69` 锁定设计通过。
- **下一步**：用户可批准执行者启动 **第 2 批（16 项：`70, 72, 75, 77, 78, 79, 85, 86, 91, 93, 94, 95, 146, 147, 149, 152`）**；第 2 批严禁擅改未批规则，先完成可先验部分与同批独立项，收口时须在硬停点向用户提交**七项兼容边界裁决表**与**分项工时重估**。

---

### 第 1 批初审记录（2026-12-29 · REJECTED，历史原件保留）

独立审核第 6 轮**步骤 0 + 第 1 批（1A/1B/1C/1D）**阶段交付，分支 `codex/architecture-eval`，基线 `21ded6f`。按 [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)、[010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md)与[规则第九条](../.claude/Rules.md#L68)复核。**未复现正式玩家或 AI 路径 P0/P1；整体 `M6-R1-01/02/03/04/06` 仍 `OPEN`（`05` 与 `M2-D04` 维持 `RESOLVED`）。** 本批步骤 0、1A 前置拆分、1B 内核治本修复、1D 设计锁定与五项工程门禁均通过，但 **1C 逐断言核查发现 `58`、`62`、`145` 漏检原例有效断言，且交接台账存在 6 处过期偏移行号**，暂不放行进入第 2 批，须完成一次轻量补漏后再推进。活动区当前保留第 4～6 轮，第 3 轮已完整[归档](archive/2026-12-26_StepM6_第3轮整改与独立复审/INDEX.md)。

### 独立复跑与工程门禁

| 检查项 | 独立复核结果 |
| --- | --- |
| 步骤 0 与边界 | 第 3 轮 `REVIEW.md`（13,848 B）与 `IMPLEMENTATION.md`（10,125 B）已完整归档并更新目录与根[索引](archive/INDEX.md)。按修改时间与隔离树 diff 核对本批共改 10 份 Kernel、4 份测试、2 份活动 CRDocs 与归档，未回滚主树、未触碰 `HeroKillS19BFuzzTest.cpp`（69）、未越界触碰第 2～8 批、`29A` 或 `PlanDocs/DECISIONS.md`。 |
| 1A 拆分与行数 | `HKBattleFlowKernel.h` 迁出 5 个 `#if WITH_DEV_AUTOMATION_TESTS` 内联辅助体至 [HKBattleFlowTestSupport.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp)（降至 **777 行**）；`HKBattleFlowKernel.cpp` 迁出 4 个诊断/只读查询函数至 [HKBattleFlowDiagnostics.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp)（降至 **771 行**）。全部 76 份 `Kernel/` 文件严格 `< 800` 行，最长 `HKStrikeResolve.cpp` **790 行**。 |
| 编译与静态 | `BuildEditor.bat` 退出码 `0`（UE 5.4.3 Win64 Development，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，Target is up to date）；`StaticGuard.bat` 退出码 `0`（282 文件，最长 944 行，`ERROR 0 / WARN 0 / INFO 13`）。 |
| 独立全量无头 | 执行 `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出码 `0`，**[主树全量 503/503](../AutomationReports/Run_20261229_100741_75e9af/index.json)**（0 失败 / 0 警告 / 0 漏跑 / 0 进行中），确认 1A/1B 零回归。 |
| Diff 与洁净 | `git diff --check` 与 `git diff --cached --check` 均退出码 `0`；工作树共 208 项，无 `Binaries/`、`Intermediate/`、`DerivedDataCache/`、`Saved/` 构建脏产物混入。 |

### 1B 内核治本修复与 10 处调用方独立核查

- **三层重洗补摸断链与应答续体故障**：
  1. [PreviewDrawNeedsWindow](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L314) 在 `#if WITH_DEV_AUTOMATION_TESTS` 下对 `PreviewZones` 副本屏蔽 `TestOnly_SetFailAfterRecycle(false)`，避免预览提前吞掉一次性注入标志 — **通过**。
  2. [CommitDraw](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L569) 在 `!RawDraw.bSuccess`（L572）与 `bFactBuildFailed`（L706）均透传 `Res.bStateMutated = RawDraw.bStateMutated`；[CommitDrawCards](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L196) 失败先释放已预留预算槽，遇 `OutResult.bStateMutated && Outcome != EHKBattleOutcome::Faulted` 统一调用 `SealFault(InternalWriteFailure, TEXT("CommitDrawCards"), OutError)` — **通过**。
  3. 独立核查全部 10 处 `CommitDrawCards` 调用方及上游传播链：`HKBattleFlowCombatProb.cpp:301`（经 `HasPushedChildAbove` 后 L303 判 `Faulted` 返回 `false` → `HKDamageResolve.cpp:328` 返 `Faulted`）、`HKBattleFlowCombatProb.cpp:502`（已修吞错，且三处调用方 `HKBattleFlowKernel.cpp:560` 与 `HKStrikeResolve.cpp:83/104` 均即时判 `Faulted` 退出）、`HKBattleFlowTurns.cpp:270`（已修吞错，故障立刻返回 → `HKBattleFlowKernel.cpp:650` 判 `Faulted` 退出）、`HKBattleFlowKernel.cpp:546`、`HKJudgmentFlow.cpp:654`、`HKTrickResolve.cpp:305`、`HKSpecialInteractionFlow.cpp:603`、`HKTrickFlow.cpp:662`、`HKLoadoutFlow.cpp:686`（无中间读写直达 L719 判 `Faulted`）与 `HKWindowListenerExecution.cpp:110`（无中间读写直达 L365 判 `Faulted`）— **全部通过**。
  4. [SubmitDecision](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L755) 在受理、追加诊断输入并发布 `C14` 后、`Advance()` 前以 `#if WITH_DEV_AUTOMATION_TESTS` 注入 `bTestFailAfterDecisionCommit` 并 `SealFault` 返回 `false` — **通过**。
- **同类写点一致性发现（非阻断 P2 / 建议同步补齐）**：执行者在 [CommitMoveBatch](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L522) 的 `bFactBuildFailed` 分支置了 `Res.bStateMutated = true`，但对应上层写点 [CommitCardMove](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L143) 失败返回前**未检查 `OutResult.bStateMutated` 并调用 `SealFault`**。虽正常玩法路径 `bFactBuildFailed` 不会触发，但既然已打通标志就应补齐 4 行对称封口，避免半套防御逻辑。

### 1B / 1C 共 13 项原例逐断言反查（对照 `21ded6f` 与 `HK-CORE-011`）

| 原例 | 真实当前入口 | 独审判定 | 独立反查依据与缺口 |
| ---: | --- | --- | --- |
| 30 | [S11 L164](../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L164) | **等价** | 核齐双空优先满轮、有进展满轮、双空同死 `TieDeath`、空堆/循环超预算 `Faulted(BudgetExceeded)`、真人死亡+双空 `EnemyWin`、`G07==1` 及终局拒推进。 |
| 40 | [S15 L165](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L165) | **等价** | 黑桃 2 未命中弃延时、同阶段重调不翻牌不重弃、`J04/J10/T07` 各 1、正常摸牌后跳出牌直达弃牌与守恒。 |
| 53 | [S19A L288](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L288) | **等价**（交接表误标 L162） | 紧预算 1/2 跨挂起及扣血前拦截、新根重置、浅循环超限、浅栈多目标（`Limit=3` 栈深恒 1，第 4 格写前拒且前两伤保留/第三席无伤）、正常满轮。 |
| 54 | [S19A L391](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L391) | **已批准变化**（交接表误标 L265） | 双目标锦囊禁用药原号拒、救回与死亡恢复次项无懈与原根、混合锦囊缺次项写前拒、救回自摸 1 张与死亡中断；按 B2/B83 口径对齐。 |
| 56 | [S19A L123](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L123) | **本批主体到位（2 处细节建议补；延时补摸待第 2 批裁决）** | 应答错牌保号→原号放弃+`C14==1`+输入恰 1 次后续体故障封口、正常摸牌与 `StrikeGreed` 重洗补摸故障封口及正常回收/双空对照均通过。**细节补强**：`2a` 补洗牌流推进且封口后再推不重洗，并挂 `D07`/`D05` 监听实测 `bNeedReserve==true` 失败释放预留（`ReservedCount==0`）；`C` 段补 `!Diagnostic.Reason.IsEmpty()`。 |
| 58 | [S19A L624](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L624) | **未完成（阻断本批）**（交接表误标 L498） | 原例第 1 段（原牌顶、四区哨兵隔离、同种子重洗序、恢复不重洗、双空/禁回收、重洗后补摸预算）已覆；**但对照 `21ded6f` L769～860 及 [复盘表](M6_R5_FOLLOWUP.md#L80) 漏掉两项原断言**：① 开局 `bShuffle=false`（零洗牌流、原序）与 `bShuffle=true`（同种子双开手牌/余堆/洗牌流一致且异于未洗牌）；② 死人回复体力拒绝（`bAlive=false`、`CurrentHp=0`）。 |
| 59 | [S19A L46](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L46) | **本批范围已闭合（五参数待第 2 批裁决）** | 已将原 `L2.Partial` 部分提交封口纳入原名，实录 `实际牌顶=3`，1 与牌顶已弃、2 原位保留、`InvalidFrameState` 封口、禁推进与守恒。 |
| 61 | [S19A L259](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L259) | **等价**（交接表误标 L228） | 新增合法延时实体 7（`CARD_DEMO_DELAY_SKIP`），防御挂起拒放且全状态/序号/预算/三流零变，原号交闪解除后同牌同目标放置成功入席 1 判定区，保留原用药与进攻马正反例。（建议顺手核挂起拒放时 `Error` 非空/含挂起守卫原因。） |
| 62 | [S19A L361](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L361) | **未完成（阻断本批）**（交接表误标 L325） | 3/4 伤害区分、过期不入账、扣血前拦截、多目标锦囊与弃牌实体序已覆；**但对照 `21ded6f` L857～870 及 [复盘表](M6_R5_FOLLOWUP.md#L81) 漏掉“同席跨两轮同参数阶段推进各留一条（不误去重）”断言**（现 L452 仅断言切到席 1 与守恒，未核输入历史/记录计数，也未说明 `InputHistory` 与单根 `InputSequence` 差异）。 |
| 63 | [S19A L458](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L458) | **未完成（轻量缺口，建议随本批补齐）**（交接表误标 L422） | 空定义表/`Heal<=0`/杀当药/禁用药拒用与有效药回血已覆；对照 `21ded6f` L577～602 及 [复盘表](M6_R5_FOLLOWUP.md#L82)，拒用后漏核席 1 体力、弃堆、栈/预算及三随机流零变（禁用药段亦缺输入序列与三流断言）。 |
| 144 | [S28 L205](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L205) | **等价** | 三席末敌合法装武器、席 0 合法放画地、挂专属转移 `2→1`，友席 1 致死弃救后判 `AllyWin`、三区原位冻结、专属转移中止、`G07/G08/L09` 各 1、`L10/L11/H08` 为 0、禁推进、守恒；另局非终局对照专属先行与 `L11==1`；保留 B132/B81/B76/真人死亡优先。（建议顺手补断言 `G08` 中断原因或延时绑定原位保留。） |
| 145 | [S28 L43](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L43) | **未完成（阻断本批）** | 越界席数/先手/单阵营、正式/演示重复英雄、注册越界、席 6 出锦囊席 2 无懈、越界伤源与无源伤害、自席 6 起算求药 `{0,1,2,3}`、七席环距与死后缩距、单将预览与越界转化拒绝已覆；**但对照 `21ded6f` L195～212、L312～348、L404～450 及 [复盘表](M6_R5_FOLLOWUP.md#L83) 漏掉 3 项原断言**：① 真人配敌方阵营拒绝 + 纯 AI 双阵营模拟允许开局；② 七席装备（武器 3 / -1 马 / +1 马）叠加被动光环（射程 +2、减距 -5 保底 1、禁用恢复）实时距离校验；③ 席 6 无显式目标实体锦囊与主动转化技的默认敌对席 0 响应对照（或注明统一内核显式目标口径差异）。 |
| 148 | [S28A L554](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L554) | **等价** | 开始挂起恢复、`D01` 替摸无 `D05`、`T06` 弃后换牌与旧号拒绝、`T08` 选席跳过席 1 清到期且 `T10==1`、新增席 0 放画地给被跳席 1 原位顺延且 `J04==0`。（延局至下轮席 1 实际判定按 `HK-CORE-011` 归第 7 批 `07.10`。） |

### 1D 设计锁定与交接准确度

- **1D 通过**：原例 69 驱动种子、流号 199、30%/75% 策略、12/200 轮上限、500 步封顶与观察量字段设计核对 `21ded6f` L110～166、L825～870 无误；`56 延时补摸` 与 `59 五参数` 差异登记准确且未擅改未批规则。
- **交接表行号偏移（阻断本批）**：[IMPLEMENTATION.md](IMPLEMENTATION.md#L50) 第 1 批台账中 `53/54/58/61/62/63` 共 6 处现行号链接未随 56、59 新增代码同步刷新，复发第 5 轮行号偏移问题，须修正。

### 下一步交接（第 1 批短补漏，收口后进第 2 批）

1. **必须补齐（第 1 批闭环门禁）**：补齐原例 `58`（开局 `bShuffle` 双对照 + 死人回复拒绝）、`62`（跨两轮同参数独立操作不误去重，或核实输入记录口径）、`145`（真人阵营拒配敌方与纯 AI 开局 + 七席装备与光环叠加距离 + 席 6 无目标锦囊/转化默认响应对照），并修正 `IMPLEMENTATION.md` 第 1 批台账全部 6 处偏移行号。
2. **建议顺手收口**：在 `HKBattleFlowCardIO.cpp:143` `CommitCardMove` 补齐 `OutResult.bStateMutated` 对称 `SealFault`；补全 `56`（洗牌流不重洗、`bNeedReserve==true` 预留归零与诊断原因非空）、`63`（拒用后三流/预算/弃堆/席 1 体力）、`61`（拒放原因）与 `144`（`G08` 原因/绑定保留）细节断言。
3. 补漏后复跑编译、定向回归、`StaticGuard`、`Kernel < 800` 行与 `git diff --check`，回写 `IMPLEMENTATION.md` 后交独立 L2 快速复核通过即可正式进入第 2 批。暂不提交、不进入 `29A`。

---

## Step M6 第 5 轮 · 2026-12-29 · L2 · REJECTED

独立审核三批整改后的完整候选，分支 `codex/architecture-eval`，基线 `21ded6f`，含未跟踪源码。**M6-R1-01、02、03、04、06 仍 OPEN。05 与 M2-D04 维持 RESOLVED。** 按 [010](../PlanDocs/HK-CORE-010/PROPOSAL.md)审核 Windows 离线一名玩家与 1～6 名 AI 共用内核。未复现正式路径 P0/P1。打回依据是 [007](../PlanDocs/HK-CORE-007/VALIDATION.md#L90)、[008](../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)、[009](../PlanDocs/HK-CORE-009/PROPOSAL.md#L114)及[规则第九条](../.claude/Rules.md#L72)的有效断言、阶段交付及切流顺序。第 2 轮已有[归档](archive/2026-12-27_StepM6_第2轮独立复审/INDEX.md)，活动区保留第 3～5 轮。

### 独立复跑与范围

| 检查 | 独立结果 |
| --- | --- |
| 源码 | 主树 274 份 Source 文件，隔离树 339 份。273 份共用文件 SHA-256 一致，另有测试模块构建配置差异、双核探针及 64 个旧文件。旧文件统一换行后逐份吻合 Git 基线。主树已删除这 64 个文件。复跑前主树 64 删除、102 修改、22 未跟踪，无构建产物混入。 |
| 编译及静态 | 两树 `BuildEditor.bat` 均退出 0，UE 5.4.3 Win64 Development，目标已是最新。主树 `StaticGuard.bat` 282 文件、最长 944 行，ERROR 0、WARN 0、INFO 13。隔离副本缺 Git 元数据，直接运行时 git ls-files 失败。用主树 Git 元数据、独立临时索引及隔离工作目录重跑，347 文件、最长 969 行，ERROR 0、WARN 0、INFO 39。Kernel 76 文件最长 797 行，均小于 800。两类 diff 检查通过。 |
| 全量 | 先跑[隔离 509/509](../../HeroKill_M6R5_20261227_105803/AutomationReports/Run_20261229_083120_5bfa53/index.json)，再跑[主树 503/503](../AutomationReports/Run_20261229_083313_30adfa/index.json)，均用 `RunHeadlessTests.bat`，退出 0，失败、警告、漏跑、进行中均为 0。主树含[旧核 483 项](../AutomationReports/Run_20261226_195516_155541/index.json)全部名称，隔离树只多六项 Pair。 |
| 额外核验 | 在独立副本仅增两个测试，重新编译后运行 `StartsWith:HeroKill.L2.`，[2/2 通过](../../HeroKill_L2_20261229_083300/AutomationReports/Run_20261229_083835_7a55a2/index.json)。此证据限探针，主树与送审隔离树均未改业务或测试。 |

### M6-R1-01 · OPEN · 原名及有效断言

按[迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)逐名查 Git 基线及当前注册类，见[独立定位表](M6_R5_L2.md)。174 名均在，47 个正文相同、117 个改写、10 个由 S22 动态子例拆出。交接表中 84 个当前 RunTest 行号已偏移，例如 71 指到技能测试、126 指到 127、152 指到决斗。已按名称重新定位。正文一致只说明该段未改，不能单凭两个报告的 Success 判断辅助路径等价。下表列出已核实的分支及仍缺的原断言。未完成逐断言核销的条目保留在定位表，区分已知漏项和待核证据。

| 原例 | 独审判定与依据 |
| --- | --- |
| 28、29 | **等价。** [S11](../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L57)核错局、序号、席位、原号续答及伤害父号、单次扣血、清栈。旧夹具手置游标 4→7→4 的单次恢复由[活父帧重复交付](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L247)和[真实父项进度](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L643)对照。29 载入 200 轮、256 预算，取消后零写并能重提，根号 2 来自开局先占 1，父号 0，底牌归根后入弃堆。 |
| 34、37 | **已批准变化。** [B2、B3](../PlanDocs/HK-CORE-008/PROPOSAL.md#L40)与 [B83](../.claude/contexts/requirements-2026-12-18.md#L75)支持敌方普通药拒绝及终局中断。双核原例两点伤，旧核敌方先救再自救至 1，候选仅自救一次至 0 后放弃。全放弃时旧核 0 血、弃堆 2，候选 -1 血、弃堆 0、结算区 1。保留血量显示差异。[34](../Source/HeroKillTests/Private/HeroKillS13VitalityDamageAndDyingTest.cpp#L105)另核非终局清区。[37](../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L173)错牌无懈保号再提交，四席挂起夹具使后项失效，跳过该席后仍命中末席，终局冻结。 |
| 52、90 | **已批准变化与等价。** [B68](../PlanDocs/HK-CORE-006/Steps/28C-04.md#L29)五项正反入队均为 3:0、1:0、1:1、4:0、2:0。[S21](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L41)保留末项限制，非法序列零计次，合法父技先摸，子技挂起后各结清一次，旧号拒绝。 |
| 56 | **未完成。** 基线 S19AHardeningTest.cpp 第 424、460、499 行分别在应答续体、重洗后补摸及延时弃置后注入故障。[现例](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L123)先正常结清，再另开两局注入空等待或停滞。另有[重洗后预算](../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L558)及[延时预算](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L87)对照。缺原请求已消费、续体失败后原号不可再用及相应已支付状态。旧延时自带摸牌若已失去入口，须说明对应规则及仍有效的部分提交断言。 |
| 59 | **未完成。** 基线 S19ARegressionTest.cpp 第 423～485 行的空谓词、非法花色颜色、倒置点数、负摸牌量属于旧夹具参数，现[放置入口](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L42)按牌名派生。空名、类型矛盾、禁重及错目标拒绝已验，旧参数差异单列。第 511～526 行另有完整故障子案，[现例](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L46)只验正常结束。独立探针先用受限直移把无绑定实体 2 放入判定区，再正式放画地 1。后放先判，1 与翻牌 3 已弃，2 原位，进入 InvalidFrameState，后续推进拒绝且守恒。[实际封口](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L579)可复验，须把该分支纳入批准回归。 |
| 60、80 | **已批准变化。** [B109/B110](../.claude/contexts/requirements-2026-12-18.md#L95)禁重和 [006 预算](../PlanDocs/HK-CORE-006/Steps/28C-05.md#L128)按根和真实子事件计费。[60](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L110)同名拒绝零移牌，换不同名后 2～6 格分别翻 0、0、1、1、2 张，根、延时、两轮无懈与判定各一格，未结项原位。[80](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L100)一格两支均伤前停，两格仅禁用组结清，三格启用组摸一、计次一次。父号与预留归零有断言。 |
| 93、126 | **93 未完成，126 嵌套业务等价。** [93](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L304)验三策略及独立双触发，[S24](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L218)验双主印等级覆盖及撤槽保次。原例是同名合并贡献者加 2000bp，撤除后回到 3000bp，须核贡献者加值路径或给出采纳依据。126 的原名只验选目标，另有[真实 H15 子窗](../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L533)核父等待、子项、恢复后追加归属和跨响应超限，保留旧 EFF_TRIGGER_TIMING 与 H15 触发差异。 |
| 152 | **未完成。** 旧 S28ARegressionFixesTest.cpp 第 704～729 行，席 1 先用 SRC_A，次问 SRC_B 时拒绝重用 A 并保号保牌，再接受 B，席 2 同名 A 仍可改判。[当前](../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L543)验证异席交牌和旧号拒绝。[生产入口](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L516)只按席排除，无法对照同席来源。[006](../PlanDocs/HK-CORE-006/Steps/28C-10.md#L30)按独立来源，正式变法为原生专属。此项按兼容验收缺口处理，正式可达性未证实。 |

横查前轮问题。原 39 马匹、51 失效跳过、73 两种计次、84 单项隔离、106 顺牵实体、108 武器黑判与自动注销均有实际断言。[117](../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L331)和[125](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L110)沿用挂起锁级和攻防四组合。 [159](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L174)封存期逐席日志与共同揭示、[161](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L339)末手锁三项再补摸、[170](../Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp#L265)原生无懈响应方妙计和主动记录、[174](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L130)实际移牌排除已复核。上述结论限对应分支。原 69 另见 02。

补充反查的业务分支如下。定位表中 47 项正文相同，46 项核到业务分支等价，5 项按已批准变化处理，76 项未完成。未完成项含 7 项明确缺口及 69 项有运行证据但尚未逐断言核销。

| 编号 | 复核内容 |
| --- | --- |
| 23、26、27、31～33、35、41、42 | 开局英雄及局外变更隔离，单张摸牌、次席轮转，错阶段及错席零写，距离修正、交闪和放弃、零伤无伤后、回复截断，马和武器替换、双空判定。 [开局](../Source/HeroKillTests/Private/HeroKillS09HeroAndBattleTest.cpp#L251) · [生命](../Source/HeroKillTests/Private/HeroKillS13VitalityDamageAndDyingTest.cpp#L58) |
| 55、57、74、76、81～83 | 装备修正随移牌更新，挂起门禁和重开，放弃及失败不选目标，回合和整局限次分开，拒费保号重试、救回后恢复、伤后来源区分。 |
| 87～89、96、103、109 | 光环禁用后恢复，故障局号及因果链，父子恢复与去重，零底牌、单牌属性和混色双牌，追击后拆武器，谋士回合重置。 [装备追击](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L438) |
| 127、157、173 | [距离](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L389)意图取消后零消耗、支付失距、保留距离印后命中。[攻心](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L307)猜错揭示与舍身重试、五谷选序。[防具和决斗](../Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp#L64)拒绝夹带、原号再答、双底牌转换及实体去向。 |
| 61、144 | **未完成。** [61](../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L228)挂起期验用药、装备、结束和推进，缺原例放置延时牌拒绝。当前牌序无延时牌。补行动席持合法延时牌，挂起拒绝及解除后原牌成功放置。[144](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L205)非终局死亡与轮转已验，缺原例末敌死亡终局时装备与判定区原位、终局中断记录。另局真人死亡与非终局清区只覆盖相邻分支。 |

### M6-R1-02 · OPEN · 模糊回归与原动作池

[原名](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L714)已直跑新核。原三组种子、12/200 轮、500 步上限，双席及多席各 30 局均终局并重放一致。双席装入 130、离槽 102、过期与错席各 1503、挂起插牌 572。多席嵌套 508、过期与错席各 756、插牌 188、错席结束出牌 890。另[综合组](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L300)20 局结束，死亡 43、空手 47、判定 219、雷传递 115、跳阶段 45、回复 36。每步检查守恒、装备与距离。

**原动作池和拒绝快照仍有缺口。** 基线 S19BFuzzTest.cpp 第 609～735 行用 PCG 驱动随机探针、75% 尝试出牌、随机起点扫描整手并从候选随机选择。 [现例](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L324)改用线性递推，按手牌顺序扫描，五分之一直接发起判定，选牌优先装备或首项。 [双核探针](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp#L688)只试装备、杀、桃、摸牌，未覆盖原拆、牵和延时等动作。保留两套补充组，补原策略对应的合法动作、首处分歧与后续轨迹。无需强求不同规则下动作次数一致。

原快照第 110～165 行含已完成轮数、伤后派发及胜负写入、濒死、输入历史、目标和允许动作等。[候选](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L70)已有牌区、额度、状态及请求摘要，[全栈导出](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L321)增加各层步骤、事件号、槽世代和子结果号。非顶层仍缺池内目标游标、已付费用及等待进度，只有[栈顶指纹](../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L96)读业务上下文。补实际父项状态及原观察量映射，或逐项说明已废弃字段，核拒绝前后与合法恢复。此为回归覆盖缺口。

### M6-R1-03 · OPEN · 006 全目录、原 30 行与 05-A～F

[006](../PlanDocs/HK-CORE-006/Steps/28C-12.md#L27)要求实际写点、恢复、正反派发及逐入口防重。159 个矩阵行号与报告精确匹配，164 个目录编号与代码集合一致。原 30 行的 40 处映射及 05 的 28 项均命中，见[独立定位表](M6_R5_L2.md#原-30-行与-05-af)。以下复核限内核和批准夹具。

| 行 | 独审结果 |
| --- | --- |
| 12.01 | [门神](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L153)先保护再询问，原席不发动，接管与转移沿用原项。独立探针复用 08.04，席 0 同时杀席 1、2，席 2 保护席 1，两刀扣 2 血，A03 分别为项 1、2，A05 一次，A04 两次。此前怀疑第二刀漏发，经[逐项重置](../Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h#L39)及实测排除。N05 先锁、N01 分项、C02 重投及异载荷拒绝通过。 |
| 12.02～05 | 无补结清。12.03 首弃 2 后摸 3、4，令牌 9001 换 9002、9003，旧令牌保号拒绝，终态余 4、零伤、预算 3。12.04 承接回血一次，12.05 按张三次、按批两次。 |
| 12.06～08 | 第二条基准轨迹从首弃 2 到承接、回复、次弃，等待号 3、4、5、6，父弃置进度 1、1、1、2。席 2 手牌由 3 变为 3、2，体力 2→3。末态席 1 余 5，弃堆 4、1，栈空，预算 5。两条轨迹三流均零。争抢、D07 后两次摸回同一实体、三区明盲与无牌停止通过。 |
| 12.09～11 | [救援、反击、失效及死亡](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L234)分局保留，终局冻结，复活限夹具。十层链逐席观察、换槽、重放及越界已核，诊断含 12 格、根父号、起止来源。 |
| 12.12 | [总验](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L581)核名称、映射和目录状态。具体漏项见下。 |

[载荷专项](../Source/HeroKillTests/Private/HeroKillS28C12CatalogPayloadsTest.cpp#L100)补 M01、C01、C15、A01、T12/H16，核只读、支付后失距、异席花色及上限变更。S10 核局号、应答席、源事件，S11 核换号和结清。P03/P04 核自然抽样与效果，Q01～05 核根、栈、预留和故障。**未完成**的具体例子是 P02 仅断言没有自然记录，未核跳过原因及记录，零条记录也能过。S11 未逐项对照接受、放弃、取消载荷，Q02/Q03 只凭深度和退栈不能证明父游标及退出原因。C02 同事实重投覆盖共用防重分支，其他入口仍须对照[实际派发](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L333)及各自恢复点。

[原 28C-02/03](M6_R5_TRACE.md#L352)映射 06.02，起手三张移两张，能核一次逻辑用牌及两张实体，无法观察从正数到零的一次空手。拒绝分支本来无请求。[决斗补例](../Source/HeroKillTests/Private/HeroKillM5MultiSourceAndObserverTest.cpp#L275)用两张手牌，重复拒绝后重提成功，仍缺原号、零抽样和整批空手事实对账。05.16 的受控混栈与 05.23 的豁免、05.28 的两次等待有结构证据。[05.28](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L525)只比较两次受控日志字符串，未分别断言等待命中、提交成功及业务父项零副作用。补真实入口和受控入口逐子案差异，保留原结构测试。05.26 发布构建仍归 Step 39。

### M6-R1-04 · OPEN · 统一状态

[七席](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L194)和[同局链](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L617)已贯通 T04 正常摸牌、取消再提交、T14 超限实弃、T06 牌顶换入、T08 错选保号再提交、T10 到期清理、T07 画地跳出牌、真人死亡冻结。另有[胜负优先级](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L473)和[画地正反](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L606)对照。前轮列举的主要链路已补。

**仍缺业务映射。** [07.10](../Source/HeroKillTests/Private/HeroKillS28C07TurnAndDrawTest.cpp#L391)在独立回合核给被跳席挂延时牌，断言到期只清一次且延时实体与绑定原位保留。统一同局把画地放在席 2，跳的是席 1，无法验证被跳席的延时顺延。[同局复验](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L618)也只核到期和 T10。补同一被跳席的留置、下次实际判定与零提前翻牌。按 M1～M3 原业务断言逐项标明对应统一入口、续点、预算和结果，保留结构核用例。

### M6-R1-05 · RESOLVED · M2-D04

复跑[冷读及结算](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L43)通过。隔离 SQLite 重开回读印实例、槽位和等级，预检、装配、4900bp 与实际摸牌，真实内核胜负驱动结算及重开幂等。维持[第 2 轮核销](archive/2026-12-27_StepM6_第2轮独立复审/REVIEW.md)。

### M6-R1-06 · OPEN · 切流前置

主树生产移牌 100000，M11、M08、M02 各 33350，20 张守恒。自然判定 100000 次，35% 命中 35153，位于 34246～35754。N=200 主树均值 0.1512ms、P95 0.2324ms、峰值 2/256，三项 UObject 增量均为 0。隔离同机旧核均值 0.03714ms、P95 0.03950ms，新核 0.12958ms、0.13390ms，均低于 5ms。

六项双核对照通过。交闪与放弃、装备、十牌、救援及性能各限所测路径。固定策略 30 局胜负相同，15 次旧核敌方求药、15 局终局牌区差异。 [探针](../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp#L770)终局差异计数不能逐局解释每张牌的归属。当前同版隔离对照可以用于补证。 [历史报告](IMPLEMENTATION.md#先决事项复核)只能证明双核测量早于拆后测量，首次拆旧前等价完成仍缺证。01～04 先决项仍开放。本轮复跑顺序不能追认历史门禁。待等价闭合后锁定同版源码，在隔离树先验并留证，再复验拆旧全量和五项门禁。历史事实独立保留。

### 交接

按[规则第九条](../.claude/Rules.md#L77)停工复盘。前轮以注册、简化动作和局部观察覆盖业务分支，本轮仍有同类缺口。执行者先按上述原编号列明上轮失效原因、同类入口、统一修法、原断言、负例和旁路清理，留存确认后实施。优先处理 56、59、61、93、144、152，原动作与父帧快照、06.02 批次空手、05 与目录载荷、07.10 被跳席留置。其余原例按[定位表](M6_R5_L2.md)补齐证据，修正过期行号。先验等价，再验拆旧。暂不提交，停在 M6。 [延期](DEFERRED.md)保留 M5-R1-03、M5-R8-10 两项 P2 和 M2-D05。未验桌面 UI、AI 整局、完整正式内容及 Shipping。

---

## Step M6 第 4 轮 · 2026-12-27 · L2 · REJECTED

分支 `codex/architecture-eval`，基线 `21ded6f`，审核含未跟踪源码的拆旧候选。**M6-R1-01、02、03、04、06 均 OPEN，阻断切流验收。** 05 与 M2-D04 保持第 2 轮核销。按 [010](../PlanDocs/HK-CORE-010/PROPOSAL.md) 验收 Windows 离线 1 真人与 1～6 名 AI 共用规则。下列缺口属于批准回归、必交业务覆盖及切流顺序门禁。未复现正式对局 P0/P1。测试夹具差异及未证实可达的组合单独列明，至多 P2。

### 归档、停工复盘与方案确认

写入前核对[第 1 轮归档](archive/2026-12-26_StepM6_第1轮切流与独立审核/INDEX.md)和[根索引](archive/INDEX.md)。归档已有完整独审、原结论及 01～06，独审原文 60 个链接目标均存在。索引说明当时缺单独的实施和状态原件。沿用该归档，活动区保留第 2～4 轮。

[第 3 轮复盘](IMPLEMENTATION.md#L56)列出原契约、替身写点、配置失配和事件错位。[第 4 轮确认](STATUS.md#m6-第-4-轮开工确认)记载用户于 2026-12-26 23:31:46 +08:00 确认按方案实施，限五项，暂不提交。记录列出受影响链路、前次失败原因、统一修法及清理安排。首份[修前反例](../AutomationReports/Run_20261226_233946_cfb880/index.json)晚于记录时间。工作树无中间提交，能核实确认记录和报告次序，历史首次切流及各文件修改先后仍缺独立证据。

未见单列的旁路清理清单。按[开工确认](STATUS.md#m6-第-4-轮开工确认)、[实施记录](IMPLEMENTATION.md#L9)和实际入口逐项核对如下。

| 清理对象 | 独审结果 |
| --- | --- |
| 出队自判、确认失效 | [51](../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L201)走 H08、真实确认和生产跳过日志。卸装用夹具，封锁及嵌套死亡分别验零计次、零技能抽数和后项继续。 |
| 守恒直移、重洗代证、父游标 | [压测](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L411)走生产回合， [12.07](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L146)核 D07 和 D05，[12.06](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L403)读取真实弃置进度。保留 12.08 余牌移走和布场夹具，证据限对应分支。 |
| 首牌探针、雷传递计数 | [原名](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L336)按当前手牌筛选，实际插牌单计。[综合](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L300)按 M03 批号去重，核雷实体及新席。 |
| 目标批量审查、简化动作 | [N01](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L132)改逐项。A03 仍有保护顺序缺口。原例中实际装配、意图取消、武器判定和空手排除仍有替代，详见 01、03。结构测试保留。 |

### 独立工程复验

| 门禁 | 结果 |
| --- | --- |
| 编译与静态 | UE 5.4.3，`UE5_ROOT=D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，HeroKillEditor Win64 Development，BuildEditor.bat 退出 0，Target is up to date。StaticGuard.bat 退出 0，281 文件，最长 944 行，ERROR 0、WARN 0、INFO 12。 |
| 无头 | RunHeadlessTests.bat 先以 `--filter StartsWith:HeroKill.S28C12.` 跑[定向 12/12](../AutomationReports/Run_20261227_070304_b85225/index.json)，再跑[全量 501/501](../AutomationReports/Run_20261227_070353_9ac308/index.json)，均退出 0，零失败、警告、未跑及进行中。名称集合与[送审全量](../AutomationReports/Run_20261227_065240_a444b7/index.json)相同。 |
| 工作树及拆分 | `git diff --check` 和 `git diff --cached --check` 通过。核对含未跟踪文件的状态及删除集，64 个旧文件已拆，未见构建产物混入。Kernel 76 文件均小于 800 行，最长 HKStrikeResolve.cpp 799 行。 |
| 名称与行号 | 对照[反查表](M6_R4_TRACE.md)，174 个原名、159 个 S28C 行名、原 30 行的 40 处映射（38 个不同名称）均命中本轮报告。逐名比对 RunTest 正文，47 项相同，127 项改写或拆分。正文比较含 S22 共用旧入口，辅助函数和循环需另验。 |

### M6-R1-01 · OPEN · 174 原名与有效断言

按[迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)和 `21ded6f:Source/HeroKillTests/Private/` 反查。第 1 轮原样组、117 效果前挂起及 52 的 [B68 批准变化](../PlanDocs/HK-CORE-006/Steps/28C-04.md#L29)保留。以下按原编号更新，未列改写项沿用[首轮待验范围](archive/2026-12-26_StepM6_第1轮切流与独立审核/REVIEW.md)，尚未完成全部辅助分支逐断言核销。

| 编号 | 第 4 轮复核 |
| --- | --- |
| 39、51、64、65 | [39](../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L55)九类恢复，底牌去向、红桃不跳出牌通过。原 433～434 装马及进攻修正 -1 仍缺，现直移后只测双席距离下限 1。51 三种失效分支通过，卸装限夹具。64、65 **等价**，原名调用[共用例](../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L66)，用白名单夹具进入杀与锦囊，拒绝保号、预算截断及三路诊断通过。 |
| 69、73、84 | 69 见 02。[73](../Source/HeroKillTests/Private/HeroKillS20SkillActivationTest.cpp#L77)核扣次和强制分母，原 617、637、662 三次明确来源断言缺失。第二问只查有请求，第三次只查推进助手返回 false。须核同回合实际来源、前两次结清及两者耗尽后无新窗。[84](../Source/HeroKillTests/Private/HeroKillS20R3PostDamageTest.cpp#L158)开局拒绝不支持动作，另局封锁可用摸牌技。原 379～402 启用态单条隔离、目标摸牌、零计次与跳过日志未复验。 |
| 87、88、90、96 | [87](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L42)武器射程与摸牌复开仍缺原光环禁用前后射程 3→1→3、出杀上限 2→1→2、手牌上限和第二杀。88 已补故障后冻结，仍缺原 639～641 局号、种子及 12 层事件链。 [90](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L41)末项校验保留，实际发动独立弃一摸一，缺子时点派发与清栈。 [96](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp#L222)零底牌取牌恢复，仍缺单底牌继承、混色无花色无颜色无点数及类别反例。 |
| 97～110 | [97～107](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L63)手配场景，例 106 仅验结清与守恒，缺指定实体转入手牌。 [108](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L289)装备转杀被闪已验。原 441～450 要求武器黑判摸下一张、无视防具减伤及命中弃装自动注销，现为防具判黑失败承伤、手动注销。 [109、110](../Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp#L386)演示英雄装配、费用与牌顶、回合重置、禁用化杀及暴击 3500bp 成败两支通过，暴击用强制分支。 |
| 125、127 | [125](../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L110)四组合及死亡、攻防顺序、追加、三来源计次和分母通过。 [127](../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L194)实读 Damage=1，转化杀及距离正负、压零、支付失距通过。第 233 行只读预览后离开作用域，缺原设意图、取消及后续提交对照。 |
| 155、157、159 | [155](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L184)逐席公开池与暗手隔离通过。 [157、159](../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L73)猜错致濒死、舍身原号重试、自选顺序、五谷 2→0→1、封存揭示、诀别与鸩杀均有实测。战报只验非空，仍须核封存期日志脱敏及揭示字段。 |
| 161、170、173、174 | [161](../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L121)强运第二闪与分类通过，缺狼牙锁定及支付移除虎符的同次预检。 [170](../Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp#L102)群攻无懈、转化及仿用通过，原 356～392 普通摸牌锦囊仿用、主动记录归属仍缺。 [173](../Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp#L64)防具原号重试、决斗双底牌 C05/C07 及去向通过。 [174](../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L102)诀别先行通过，四类排除仅查原因谓词，缺实际移牌后无补牌的对照。 |

### M6-R1-02 · OPEN · Fuzz 与重放

[原名新核](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L634)三组种子、12/200 轮、500 步上限，30 局均终局，双跑 30/30，零截断、超限或故障。合法推进 3137、过期序号与错席应答各 814、错席结束出牌 916、挂起插牌 139、终局后 30。拒绝时核请求、牌区、预算、计次及三流。原名跳阶段 0。[综合 Fuzz](../Source/HeroKillTests/Private/HeroKillM6ScaleAndFuzzTest.cpp#L300)20 局均结束，死亡 43、空手 47、判定 219、雷传递 115、跳阶段 45、回复 36。逐批核雷实体、起止席，逐动作记录弃牌、目标及令牌。此前 575 为事实条数。

**未完成原配置对照。** 基线同文件 572～590 从快照取前两名英雄、初始手数、摸牌量、预算、技能和牌定义。 [候选](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L195)手配体力、无视距离、双目标及监听，改为多席。 [装备检查](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L131)逐步核槽位与距离，但动作池未见主动装配，缺非空装备命中证据。保留多席补充组，另复跑原双席快照、实际装卸及拒绝前后状态。 [快照](../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L68)仅列帧种类，仍需核原持续状态、帧进度和拒绝后内容保持。

### M6-R1-03 · OPEN · 28C-12、159 行与 164 项目录

按 [006 验收矩阵](../PlanDocs/HK-CORE-006/Steps/28C-12.md#L40)及[定向报告](../AutomationReports/Run_20261227_070304_b85225/index.json)逐行复核。以下局部结论限已验内核与夹具。

| 行号 | 独审结果 |
| --- | --- |
| 12.01 | [目录及实战](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L86)查记拒订、无来源结清、N01 首项挂起、旧号拒绝及两次 N04 关闭通过。A03 同一项 1→2→3、两次 A05 通过。 [生产顺序](../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L255)先发布 A03，至 276 行才查门神。 [目录](../PlanDocs/HK-CORE-006/CATALOG.md#L116)要求先查保护。现只给接管席装监听，缺原目标也可响应时的优先级对照。 [08.04](../Source/HeroKillTests/Private/HeroKillS28C08StrikeDefenseTest.cpp#L173)另验重叠两刀。补保护、失效、无懈实际提交与同事实重入。 |
| 12.02～05 | [首弃](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L246)无补结清、B/C 双盲换号和旧令牌拒绝、承接后回复一次、按张三次与按批两次通过，保留核销。 |
| 12.06～08 | [父游标](../Source/HeroKillTests/Private/HeroKillS28C12FullChainA_Test.cpp#L403)首项不动，三次等待进度 1、1、2，错号拒绝、重开换号及无第三问通过。[争抢、重洗及三区](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L85)通过，D07 后 A 两次 D05、最终归席 1，后席未追回。余牌移走限挂起夹具。 |
| 12.09～10 | [分局](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L249)先救援再反击、第三席重验和禁用、首闪空手、黑判、转伤缺费原号重试及 H04 归属、非终局反死停次项通过。 [死亡](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L423)三区清理、真人终局冻结及 L12 死转活一次通过。 |
| 12.11 | [十层重放](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L503)实际换辅槽、逐席请求与手牌、根父事件和日志对照通过。越界只核 BudgetExceeded 与非空原因，缺触发来源、因果链和预算边界对照。 |
| 12.12 | [总验](../Source/HeroKillTests/Private/HeroKillS28C12FullChainB_Test.cpp#L575)已核完整注册名。原 30 行映射命中报告，仍缺逐子案的输入、时点、结果及禁止副作用差分。 [05-A～F](M6_R4_TRACE.md#05-af-与统一状态的交叉核对)仅列交叉索引，受控与真实入口、两条基准轨迹及后续复验归属未逐项闭合。 |

[目录反查](M6_R4_TRACE.md#164-项写点检索)共 164 项，48 项仅列相关流程，79 项测试列待核，两组有重叠。 [H16](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L273)只验证夹具标记，未见上限实际变化、相同值不发布及查询同步。A04、N05 等需沿真实入口核写点、恢复与正反派发。注册成功、默认状态或事实号唯一均无法证明同事实重入防重。前 147 行保留原阶段证据，M6 总验仍 OPEN。

### M6-R1-04 · OPEN · 统一状态

[七席链](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L298)保留挂起拒绝零增量、T08 正常结束、T10 跳整回合及 T07 跳出牌。 [六阶段链](../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L375)同一 FHKBattleFlowKernel 走 D01 替摸、T06 弃后确认、T08 选席，缺目标拒绝后原号重试，跳席清到期。画地红桃与非红桃分别核跳过标记和实际进入阶段，通过。

按 [008](../PlanDocs/HK-CORE-008/PROPOSAL.md#L129)仍需逐项迁移 M1～M3 业务断言。 [M3 原例](../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L351)含 T04 挂起后正常摸牌、弃后换牌，新增统一链仅核替摸与弃后摸一。 [S11](../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L136)意图取消再提交及胜负优先级仍需统一入口对照。补同局续点、共享预算、基线与候选差值，保留独立结构测试。

### M6-R1-06 · OPEN · 数值通过，切流准入未完成

[独立全量](../AutomationReports/Run_20261227_070353_9ac308/index.json)生产移牌 MoveSeq 增量 100000，M11、M08、M02 各 33350，20 张守恒。35% 自然判定 100000 次命中 35153，落在 5σ 区间 34246～35754。双席开局、杀、弃闪 N=200，均值 0.0774ms，P95 0.1175ms，峰值预算 2/256。三项 UObject 增量均为 0，绝对耗时小于 5ms。

核对[隔离基线](../../HeroKill_M6R4_1798299173483/baseline/AutomationReports/Run_20261226_233457_8d2ec8/index.json)483/483、[保留旧核候选](../../HeroKill_M6R4_1798299173483/pair/AutomationReports/Run_20261227_001503_80c469/index.json)502/502。基线名称全部保留，隔离候选仅多 `HeroKill.M6.Pair.Strike`。逐文件核对主树与隔离副本 272 份共用源码字节一致，排除测试模块构建配置、额外探针及旧核。64 个旧文件与隔离基线逐字节一致，统一换行后与 Git 基线一致。 [双核探针](../../HeroKill_M6R4_1798299173483/pair/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp)仅覆盖 S15 交闪与放弃，不能证明全部业务等价。当前性能例只测新核，旧核数据来自历史报告。

按 [007](../PlanDocs/HK-CORE-007/VALIDATION.md#L90)先完成 01～04 的候选等价对照，再凭同一版本复核切流及拆后门禁。当前隔离复验可证明本轮样本一致，既往切流顺序与全业务差分仍缺。

### 交接

按 [Rules 第九条](../.claude/Rules.md)和 [009](../PlanDocs/HK-CORE-009/PROPOSAL.md#L119)维持停工复盘。执行者先按原编号整理未完成子案、共同断点、上轮失效原因、受影响入口、统一修法、正反例和旁路清理清单，留存确认后再实施。优先沿真实入口补原断言、统一状态、目录发布及恢复，保留隔离旧核对照至等价核验结束。随后复跑定向、全量与五项门禁，交独立 L2。暂不提交，停在 M6。 [延期](DEFERRED.md)保留 M5-R1-03、M5-R8-10 和 M2-D05。未验桌面 UI、AI 整局、完整正式内容及 Shipping。

---

第 3 轮完整记录见[归档](archive/2026-12-26_StepM6_第3轮整改与独立复审/REVIEW.md)。

第 2 轮完整记录见[归档](archive/2026-12-27_StepM6_第2轮独立复审/REVIEW.md)。
