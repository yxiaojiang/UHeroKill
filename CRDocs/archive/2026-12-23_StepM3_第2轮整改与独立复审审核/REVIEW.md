# 独立审核记录（REVIEW）— Step M3（第 2 轮归档）

## 第 2 轮｜Step M3（`HK-CORE-007`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／`9e18089`。复审对象为当前送审工作树，含 1 个已跟踪源码变更和 12 个未跟踪 M3 源码/测试文件。
- **结论**　**`REJECTED`**（0 P0／5 P1 OPEN／0 新增 P2）。独立全量回归 292/292 全绿；第 1 轮整改引入的显式续点、窗口冻结、装备来源预演、支付预检和迁入测试确有实质进展，但原 5 项各有核心验收条件未闭环，延用原问题 ID。`M2-D01` 维持 `DEFERRED`。
- **依据**　[正式计划 M3](../../../.claude/Plan.md#L106-L109)、[007 内核构件 2～5](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#L76-L99)、[28C-06](../../../PlanDocs/HK-CORE-006/Steps/28C-06.md)、[28C-07](../../../PlanDocs/HK-CORE-006/Steps/28C-07.md)、[006 时刻目录](../../../PlanDocs/HK-CORE-006/CATALOG.md)、[逐名迁入台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[M2-D01](../../DEFERRED.md#L11)。以下反例来自独立源码及调用链核查，现有 292 项测试已实跑，新增反例尚未作为独立自动化用例实跑。

### 1. 第 1 轮问题逐项复审（5 P1 仍 `OPEN`）

#### M3-R1-01｜回合/阶段及业务前置窗口的挂起续点仍不完整（`OPEN`）

- 已验证整改　显式状态机覆盖 `G02/G03/G04`、`T03/T04`、`D01/D03`、`T05/T06`、`T08/T09`，迁入测试实际断言 T04 恢复摸 2 张及 T08 挂起不换席；双 D01 互斥、阶段定向监听、07.09 结束摸牌、07.10 延时留置及重复死亡拒绝均有补强。
- **`D04`、`C02` 仍先开窗后同步写牌**。`D04` 和 `C02` 在目录中均是可派发的 `Before`。[TryCommitDraw:615-618](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L615-L618) 发布 D04 后无条件调用 `CommitDraw`，连 `DispatchSingleFact` 返回 `false` 也未处理；[TryCommitPlayIntent:412-465](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L412-L465) 的 C02 成功返回仅代表未 Faulted（见 [RecordAndDispatchFactPackage:96-112](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L96-L112)），挂起仍会移底牌、发 C03。同理，在钩子内部 `bAdvancingWindows=true` 时，D04 只入栈即执行摸牌，前置窗甚至延迟到实际摸牌之后。用现有 `SuspendConfirmOnly + bAskConfirm` 注册 D04/C02 即可构造常规挂起反例，挂起期间必须保有原牌区与精确业务续点。
- **弃牌及轮末仍提前跨窗口推进**。[TryDiscardForTurn:429-436](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L429-L436) 在移牌包（包含 `T14`）挂起后立即调用 `ExitPhase` 发布 T05，形成后置窗尚未关闭却已有下一阶段时机入栈；[Turn_AfterT09/T11:216-249](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L216-L249) 发布 S09 后继续计数、换席；[EvaluateRoundEndAndOutcome:554-570](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L554-L570) 在 G06 窗未结清时继续判和局或由调用方 `BeginNewRound`。实际反例为 T14 或 G06 确认窗，挂起期间 T05 或新轮 G05 已经产生。`28C-07` 顺序 5/6 要求子树结清后才跨阶段、判轮末及换席。
- **B132 的请求与窗口归属仍可能脱节**。[TryMarkSeatDead:484-497](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L484-L497) 仅在应答者等于死亡归属席时清 OpenRequest，却无条件清 WindowStack/SeqDiscard。若席 1 的回合中存在席 2 对归属席事实的确认请求，席 1 非终局死亡后该请求仍开放，而其窗口已经销毁，T11 与收尾均受旧请求阻塞。07.11 当前用例没有覆盖另一席响应者。
- **整改验收**　补全 D04/C02、T14、S09/G06（及可派发状态清理窗）的续点/故障回传，保证父业务在前置窗和子树全部结束后才继续，终局/故障不得再提交玩法；B132 按被撤销窗口归属处理请求而非仅按响应席。补常规挂起正反例，记录窗内及恢复后的牌数、事实顺序、轮号/席号和请求归属。

#### M3-R1-02｜根预算与窗口调度已经接线，但计费、请求校验仍有缺口（`OPEN`）

- 已验证整改　提供了预算故障封口、`SpecialDependencies` 拓扑排序、同包冻结、调度器自选序调用、禁用/世代/额度及弃牌目标实时重验；`SelectTargetCard` 的放弃门禁已生效。专项 `HeroKill.M3.Hardening.SpecialDepFreezeRecheckAndAcceptGate` 已通过。
- **根预算被同一业务内部重新开启**。[BeginRootBudgetScope:9-17](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L9-L17) 只以窗口栈空、无请求为根开始判据；[TryCommitPlayIntent:406-427、463-465](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L406-L465) 创建提交根后又调用 [TryCommitMoveBatch:542-567](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L542-L567)，C02 无挂起时后者清零前者的已用预算；[顺次多弃启动:669-678／选牌提交:556-573](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L556-L573) 同一 `SeqDiscard.RootEventId` 每次确认清掉请求后进入移牌，也可以重置计费。预算应该按根操作身份与完整生命周期累计，包括挂起恢复，不能以空栈作为唯一边界。
- **预算封口后仍可写入**。把现有预算测试入口设为 1，并配置 D04 的必发监听：`TryCommitDraw` 先消费 1 个额度（[L602-606](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L602-L606)），D04 钩子执行前因额度耗尽 `SealFault`（[ExecuteHookAction:380-385](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L380-L385)），外层仍执行 `CommitDraw`（[L615-618](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L615-L618)）。这是明确的故障后牌区写入路径。007 构件 5 要求按本次必需帧数在写点前预留和实际压入核销，缺一原子拒绝。当前迁入预算测试仅断言 `Faulted/BudgetExceeded`，未断言缺一零写、同包计费及跨请求累计。
- **继承的请求协议未闭环**。[OpenRequestInternal/SkillConfirm:16-25、351-362](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L351-L362) 生成来源事件号及不透明选项令牌，但 [SubmitDecision:519-529、605-642](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L519-L529) 只比对局号/请求号/应答席/种类，确认接受不校验 `ChosenToken`，传入旧或任意错误的非零令牌仍能触发。已批准 M2 [HKControlledNestingRouter.cpp:214-231、256-264](../../../Source/HeroKillCore/Private/Kernel/HKControlledNestingRouter.cpp#L214-L231) 验证请求所属栈顶事件、拒绝错误非零确认令牌，同时保留零令牌兼容。M3 应继承此契约。另，自选序仍走实例 ID 列表（与 M2 同口径），但 M3 发给客户端的 `TokenToInstanceId` 目前未参与应答处理，需实测当前选择载荷能否闭环。专项第 3 段只测试选牌拒绝，尚无真正强制 SkillConfirm 或自选序无效提交的负例。
- **整改验收**　以根/子业务上下文统一管理预留和消耗，补同根跨两次顺次选择、根与必需事实恰足/缺一、D04 故障后零移牌反例；沿用 M2 已验收的源帧归属及不透明令牌守卫，真实验证同席同级选序和强制确认的有效/无效载荷，拒绝后原请求、费用、额度、牌区与预算不变。

#### M3-R1-03｜事实构造已严格受检，但写点失败仍可能留下已提交牌区（`OPEN`）

- 已验证整改　删除 `Draft.bFrozen=true` 兜底与死函数 `MakeBaseFact`；换装按先离槽后入槽进行来源副本预演，`M08` 目的区前置限制、独立离槽及非法来源反例补齐。非法摸牌张数/目标席拒绝先于 D04，恰好抽空 D06 有独立正反例。
- **事实构造校验仍在不可逆写点之后**。[CommitMoveBatch:115-164、204-234、252-281、505-510](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L115-L164) 先 `Zones.MoveCards` 及换装同步，才用外部逻辑元数据构造事实；若 `TryBuildBusinessFact` 失败，只清投影并返回失败。[事实校验:74-101](../../../Source/HeroKillCore/Private/Kernel/HKAtomicEventModel.cpp#L74-L101) 会拒绝重复底牌等输入。直接用正常 `TryCommitMoveBatch` 传一张合法手牌移入结算区，`Reason=UseCard`、`LogicalCard.OrderedBackingCardIds={同一实体, 同一实体}`，物理批次本身通过 M01，C03 构造必失败，调用返回 false 但底牌已经移走，MoveSeq 已增长且无事实发布。[上层:557-564](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L557-L564) 仅释放预算并返回 false，无回滚或故障封口。
- **整改验收**　将逻辑底牌/实体、原因与事实必需字段的合法性校验纳入整批预检，绑定实际移牌记录及逻辑元数据，合法提交后才发布已验证事实，失败零牌区、来源、日志、预算和事实变化。补上述重复逻辑底牌（物理批本身合法）与逻辑/实体不一致反例，保留本轮 R1-03 已通过用例。

#### M3-R1-04｜真实提交链已接入 C01/C02，但基础入口仍可绕过资格约束（`OPEN`）

- 已验证整改　`TrySetPlayIntentWithPayment` 做底牌/费用去重、区域和目标校验；显式 `bIsStrikeIntent=true` 的提交维护杀计数，移唯一虎符再杀的迁入反例通过；M01 补齐位置/自移校验，7 席环距及进攻马移出有断言。
- **基础出牌入口不推导杀及射程约束**。[TrySetPlayIntent:256-269](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L256-L269) 只填 Seat/底牌/目标/EffectiveCardId，意图结构 [默认字段:124-137](../../../Source/HeroKillCore/Public/Kernel/HKTurnPhaseKernel.h#L124-L137) 中 `bIsStrikeIntent=false`、`bRequireAttackRange=false`；[TryCommitPlayIntent:363-381、463-473](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L363-L381) 原样信任该标志，`MinTargets=0`、`MaxTargets=当前目标数`，不构成真实目标数约束。用基础入口提交两张 `CARD_STRIKE`、无虎符，均走预检但不会校验次数或增加杀计数；七席跨射程也能提交。当前迁入负例特意改走支付版并手填两个 true，未测试基础入口。
- **零底牌来源只校验字符串非空**。[TrySetPlayIntentWithPayment:285-289](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L285-L289) 与 [CheckUseEligibility:240-246](../../../Source/HeroKillCore/Private/Kernel/HKPrecheckService.cpp#L240-L246) 都不验证来源真实存在、是否属于行动席、是否有效及允许零底牌。普通无来源开局可用任意非空 `SourceKey` 通过预检、C02 与零底牌 C03（[写点 L115-164](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L115-L164)），违背 M3 `0..N` 合法来源和 C01 的禁用/目标资格契约。
- **整改验收**　在两条真实出牌入口共用规则驱动的预检，至少保证基础杀次数/射程与目标数合法，来源许可有据可查、无有效零底牌来源一律拒绝；不得让调用方省略标志就绕过规则。补基础入口两连杀、跨距/缺目标、任意非空无效/禁用来源、合法零底牌及失败零 ID/额度/事实等对照，同时保留有效虎符许可与模拟武器移出/坐骑距离断言。C02 挂起问题按 R1-01 一并关闭。

#### M3-R1-05｜台账映射已补，但原断言及 M2-D01 仍未完整迁入（`OPEN`）

- 已验证整改　11 项映射表已提交，新增四组迁入测试补充三流取消、终局种类、真实结算区、区域操作、阶段恢复和支付场景。全量原 174 个旧测试保持零改动，且全绿。
- **S11.Intent/Outcome（M2-D01）**　原 [S11 测试:101-130、205-215](../../../Source/HeroKillTests/Private/HeroKillS11EventAndOutcomeTest.cpp#L101-L130) 有取消前后手牌/回合计数/活动栈、正式提交实际根帧父号与手数/结算变化，以及同死同时满足双空/满轮竞争条件的断言。新 [迁入:143-181](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L143-L181) 父号只查 `GetLastCommittedPlayParentEventId()`，它在开局/提交均直接置 0（Kernel.cpp L177/L476）；未从实际发布根事实验证归属。K2 同死用例开局 4 张只发 2 张，未清剩余 2 张摸堆，也未满足轮末竞争条件（L176-181）。超预算测试只查故障种类，R1-02 所述根预算实质仍有缺口。因此不可核销 M2-D01。
- **S14.Zone**　原 [S14:113-130](../../../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L113-L130) 还断言摸牌堆不是可弃区域、失败不改 MoveSeq；新 [迁入:261-292](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L261-L292) 仅检查空判定区拒绝，遗漏摸牌堆分支。实际当前 [CommitMoveBatch:124-135](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L124-L135) 对 `DiscardEffect` 仅限制目标为弃牌堆，合法位置的摸牌堆实体仍可被弃置。须在业务弃置入口约束合法源区并补原测试。
- **S28B 两项支付回归**　原 [UnifiedResponseAndSimulatedPay:260-337](../../../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L260-L337) 含七席弃武器后超距、失败零变更及守恒；原 [PaymentSimulatedTally:243-259](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L243-L259) 明确有保留虎符仍可再杀的正例。新 [迁入:404-509](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L404-L509) `W3Id` 只取值未使用，缺失弃武器后超距对照和保留虎符再杀正例。防御马仅固定在目标席，未实际模拟移出防御马；且当前真实提交有 R1-04 所述绕过。攻防响应的真实业务窗口按 M4 接续口径复验，M3 的 0..N 资格与支付断言必须本步闭合。
- **整改验收**　按正式台账和原测试内容修正逐项映射与实际断言位置；补齐上述原有效断言，并对 R1-01～04 的常规失败路径做正反例对照。尤其以实际新内核出牌根/结算区与轮末竞争初态、真实预算写点核销 M2-D01，禁止以测试名称、固定零值 getter 或孤立故障枚举代替业务证据。

### 2. 独立五项硬门禁与矩阵核对

| 检查 | 第 2 轮独立结果 |
| --- | --- |
| `Tools/Scripts/StaticGuard.bat` | 退出码 0；扫描 255 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`。`Kernel/` 29 个 `.h/.cpp` 均小于 800 行，最长 `HKSourceRegistry.cpp` 792 行；本步 `HKTurnPhaseWindows.cpp` 761、`HKCardMoveWritePoint.cpp` 732、`HKTurnPhaseKernel.cpp` 706、`HKTurnPhaseFrames.cpp` 665（按实际 UTF-8 编辑器行数）。 |
| `Tools/Scripts/BuildEditor.bat` | 退出码 0，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，`HeroKillEditor Win64 Development`，`Target is up to date`（1.86s），0 错 0 警。 |
| `Tools/Scripts/RunHeadlessTests.bat` | 退出码 0，[独立报告](../../../AutomationReports/Run_20261223_182627_e05632/index.json)：`succeeded=292, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，所有 292 项 `Success`。 |
| 逐名对账 | 与 [M2 批准基线 265 项](../../../AutomationReports/Run_20261223_163434_70b2bb/index.json) 对比缺失 0、新增 27；与[执行者第 2 轮报告](../../../AutomationReports/Run_20261223_182244_41982b/index.json) 双向差异 0。`S28C06` 11、`S28C07` 11、`M3` 5（4 迁入＋1 专项），`HeroKill.S19B.Fuzz.RandomActionsInvariant` 为 Success。 |
| Git 洁净度 | `git diff --check`、`git diff --cached --check` 无空白错误；12 个未跟踪源码/测试文件行尾空白 0 命中。已跟踪旧 `HeroKillBattle.h`、全部旧测试无变更，无构建脏产物。Git 仅提示活动 Markdown 文件未来 LF→CRLF 转换。 |

- **22 行矩阵**　22 个具名用例均发现并通过；`06.06`、`07.05/07.07/07.09/07.10` 第 1 轮具体缺口均有补强。`06.02` 的逻辑元数据反例、`06.05/06.09/06.10` 根预算累计、`07.02/07.03/07.04/07.09/07.11` 的窗口全链续点与上下文反例仍须按上列 P1 闭环。用例通过结论与契约核销结论分别留证。
- **第 1 轮 P2 备注**　`MakeBaseFact` 已删除；原举例 `G03/C02` 的写点文本已向实际实现调整，目录仍有少数计划符号（D04 等），后续改对应写点时一并同步即可，非本轮阻断项。

**边界**　本轮仅独立审读、复跑门禁和回写审核文档；M2-D01 暂不核销，M4/M5/M6/Step 39 的既定延期及攻防、伤害、判定、锦囊真实链边界保留。活动区现有 2 轮，无需归档。

**下一轮交接提示词**　`读取 CRDocs，按 REVIEW.md 第 2 轮继续整改 M3-R1-01～05（补 D04/C02、T14/S09/G06 及 B132 请求归属续点；根预算跨挂起累计、缺一原子拒绝与确认/自选序令牌门禁；逻辑事实元数据在真实牌区写点前完整预检；基础出牌入口实际杀次数/射程/目标数与合法零底牌来源；补 S11/S14/S28B 原断言和有效新反例，闭合 M2-D01），复跑五项硬门禁，附逐项对账及实测证据，更新 IMPLEMENTATION.md 和 STATUS.md，送第 3 轮独立 L2 复审。`
