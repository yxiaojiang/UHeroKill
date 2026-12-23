# 独立审核记录（REVIEW）

## 第 5 轮｜Step M3（`HK-CORE-007`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／`9e18089`。复审对象为当前送审工作树，含 1 个已跟踪源码变更及 18 个未跟踪 M3 源码/测试文件。
- **结论**　**`APPROVED`**（0 P0／0 P1 OPEN／0 P2）。第 4 轮剩余 `M3-R1-01/02/03` 全部 `RESOLVED`，第 4 轮已核销 `M3-R1-04/05` 的回归持续通过。独立编译、全量回归 **295/295**、第 4 轮原样独立探针 **3/3** 以及静态/Git 门禁全部通过。`28C-06` 与 `28C-07` 的 22 行具名回归、台账 M3 的 11 项既有回归迁入及 `M2-D01` 在本步通过核销。
- **依据**　[正式计划 M3](../../../.claude/Plan.md#L106-L109)、[007 内核设计](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#L76-L99)、[28C-06](../../../PlanDocs/HK-CORE-006/Steps/28C-06.md)、[28C-07](../../../PlanDocs/HK-CORE-006/Steps/28C-07.md)、[174 项迁入台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[第 4 轮原独立探针](../../../AutomationReports/Run_20261223_191054_2aa46a/ReviewerProbe.cpp.txt)。本轮复审按用户限定的 L2 剩余三项 P1 及其既定验收条件开展。

### 1. 剩余问题逐项核销（3 项 `RESOLVED`）

#### M3-R1-01｜多层前置窗口精确身份与父子结清顺序（`RESOLVED`）

- **源码复核**　[HKTurnPhaseKernel.cpp L471-L491](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L471-L491) 在 C02 派发前分配 `BeforeEventId` 并写入 PendingPlay，派发显式携带该号及 PlayRootId；[L624-L645](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L624-L645) 同样在 D04 派发前绑定 PendingDrawStack 的具体前置事件。两路均已移除派发后 `NextEventId-1` 倒推逻辑及 `bHoldPendingBusiness`。实际 [DispatchSingleFact L28-L69](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L28-L69) 使用显式事件身份，[TryCompletePendingBusiness L233-L273](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L233-L273) 等精确前置窗离栈后恢复对应业务，出牌恢复另要求待摸栈为空。
- **实测闭环**　原样复跑 `HeroKill.M3IndependentRound4.NestedDraw` 成功（上轮失败），确认子 D04 后父 D04 仍挂起，实际仅子摸完成、手牌 3 张、D05 1 批，父窗确认后手牌 4 张、D05 2 批。[第 5 轮独立探针报告](../../../AutomationReports/Run_20261223_193438_f6ddb7/index.json)
- **正式回归对照**　[HeroKillM3Round4HardeningTest.cpp L89-L158](../../../Source/HeroKillTests/Private/HeroKillM3Round4HardeningTest.cpp#L89-L158) 已将同场景纳入正式回归，又实际构造 C02 子摸确认及父 C02 确认两层窗口，子摸完成前后分别断言底牌仍在手、C03 为 0，父窗确认后 C03 恰 1 次并按真实根收尾。S05、C03 收尾门禁、双 D01 及既有六阶段恢复用例均持续通过。满足第 4 轮整改验收条件。

#### M3-R1-02｜子业务真实根/父事件身份与根预算贯穿（`RESOLVED`）

- **源码复核**　[ExecuteHookAction L421-L496](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L421-L496) 从触发事实取 RootEventId 与 EventId，并在 D02、额外摸、强运摸及争抢弃牌的实际子写点输入中携带对应根、父号。[TryCommitMoveBatch L533-L562](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L533-L562) 与 [TryCommitDraw L603-L645](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L603-L645) 以实际传入根开启预算、缺省沿用活动根；`HKCardMoveWritePoint.cpp` L127-L128、L494-L495 的提交后移牌/摸牌事实保存该输入根、父号。C02/C03/真实结算区及收尾仍共享出牌根，活动出牌根未结束时禁止关预算（[Kernel.cpp L21-L35](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L21-L35)、[Resume.cpp L179-L230](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L179-L230)）。
- **实测闭环**　原样复跑 `HeroKill.M3IndependentRound4.ChildRoot` 成功（上轮失败），真实 C03 触发的额外摸 D05 已归属真实出牌根，不再分裂根号，收尾也成功。[第 5 轮独立探针报告](../../../AutomationReports/Run_20261223_193438_f6ddb7/index.json)
- **正式回归对照**　[HeroKillM3Round4HardeningTest.cpp L160-L245](../../../Source/HeroKillTests/Private/HeroKillM3Round4HardeningTest.cpp#L160-L245) 逐条检查 C02/C03、子 D04/D05 根号，子摸父号为触发 C03，诊断活动根号一致，累计预算及收尾 +1；并经真实 M08 弃牌触发争抢子移牌，确认子 M02 名称/根 500/父 500、席 1 唯一获得实体牌。第 4 轮 3 预算恰足与 2 预算收尾缺一零移牌、顺次多弃跨请求预算累计、D04 故障后零写及令牌门禁持续通过。满足第 4 轮整改验收条件。

#### M3-R1-03｜实际用牌事件与底牌结算区归属（`RESOLVED`）

- **源码复核**　[PrecheckLogicalCardAndDiscardSources L51-L64、L119-L158](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWriteSupport.cpp#L51-L64) 在唯一写点之前绑定 `UseCard` 底牌目的结算区的 `SettlementEventId == Input.EventId`，同时保留实际来源区域及独立费用入弃牌堆检查。[CommitMoveBatch L37-L69](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L37-L69) 先运行上述预检，再写 `Zones.MoveCards`。无逻辑元数据的 UseCard 入结算区条目也有前置事件身份校验。
- **实测闭环**　原样复跑 `HeroKill.M3IndependentRound4.SettlementOwnership` 成功（上轮失败）。物理合法的本人手牌批次，逻辑/业务事件 88 试图入事件 89 结算区时，真实公开入口返回失败，MoveSeq 保持原值 4。[第 5 轮独立探针报告](../../../AutomationReports/Run_20261223_193438_f6ddb7/index.json)
- **正式回归对照**　[HeroKillM3Round4HardeningTest.cpp L247-L312](../../../Source/HeroKillTests/Private/HeroKillM3Round4HardeningTest.cpp#L247-L312) 除跨事件失败外，额外断言零 MoveSeq、零事实和底牌仍在手，同事件 88→88 正常成功及两底牌归事件 90、另列费用实际入弃牌堆的正例。`06.01/06.02` 已分别对齐事件 100/201 与实际结算区，并检查 C03 的 EventId（[HeroKillS28C06CardMoveTest.cpp L69-L105](../../../Source/HeroKillTests/Private/HeroKillS28C06CardMoveTest.cpp#L69-L105)、[L150-L181](../../../Source/HeroKillTests/Private/HeroKillS28C06CardMoveTest.cpp#L150-L181)）；既有换装、离槽、整批原子拒绝和结算区被取走后不误弃的回归保持通过。满足第 4 轮整改验收条件。

### 2. 已关闭项与跨阶段承接核销

- `M3-R1-04`、`M3-R1-05` 延续第 4 轮 `RESOLVED`，原 C02 最终资格重验和 S14 真实非法弃置、台账映射及既有迁入断言在全量回归持续通过。
- **`M2-D01` — `RESOLVED`**。原未验证范围为 `S11.Intent.CancelThenCommit` 与 `S11.Outcome.PriorityAndBudget` 的真实出牌意图、结算区及轮限/双空终局。原核销条件为在新内核入口完整核销出牌取消再提交与轮限/双空优先级全量断言。[HeroKillM3MigrationRegressionTest.cpp L140-L271](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L140-L271) 实测取消前后手牌、MoveSeq、三流随机消耗、本回合计数保全，真实 C03 根父号、结算区与收尾，双死/单死终局、双空优先和满轮结果，以及预算缺一 `Faulted(BudgetExceeded)` 零移牌；上列 R1-02 的真实出牌子根及预算贯穿证据已补齐，上一轮延期核销阻碍关闭。`M2-D02`～`D05` 仍按既定 M4/M5/M6/Step 39 验收，不受此结论提前核销。

### 3. 独立五项硬门禁及归档

| 检查 | 第 5 轮独立结果 |
| --- | --- |
| `Tools/Scripts/StaticGuard.bat` | 退出码 0；261 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`。Kernel 32 个 `.h/.cpp` 全部 `< 800` 行，最长 `HKSourceRegistry.cpp` 实际 792 行；M3 最长 `HKTurnPhaseKernel.cpp` 实际 767 行。 |
| `Tools/Scripts/BuildEditor.bat` | UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，`HeroKillEditor Win64 Development`，初检退出码 0、`Target is up to date`（1.63s）。独立探针编译退出码 0（7.32s）；移除探针后的恢复编译退出码 0（5.92s），VS 2022 14.38.33145、Windows 10.0.19041.0 SDK。 |
| `Tools/Scripts/RunHeadlessTests.bat` | [初次独立全量报告](../../../AutomationReports/Run_20261223_193325_0d7f9e/index.json) 295/295；移除探针后 [最终独立全量报告](../../../AutomationReports/Run_20261223_193538_7b1e4c/index.json) 295/295，退出码 0，`succeeded=295, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，无残留探针。 |
| 独立反例原样复跑 | [第 4 轮探针原文件](../../../AutomationReports/Run_20261223_191054_2aa46a/ReviewerProbe.cpp.txt)，SHA256 `CF7A6FF67F8049F85390B6875C0E8629DBC7CBFAE6935835353D6AC76F532F9A` 与临时复编文件完全一致，未改负例或断言。`RunHeadlessTests.bat --filter StartsWith:HeroKill.M3IndependentRound4`：[本轮报告](../../../AutomationReports/Run_20261223_193438_f6ddb7/index.json)，进程退出码 0，发现 3 项、3 Success、0 失败、0 警告、0 漏跑。 |
| 逐名对账 | 最终报告对 [M2 265 项基线](../../../AutomationReports/Run_20261223_163434_70b2bb/index.json) 缺失 0、新增 30；对[第 4 轮独立 294 项](../../../AutomationReports/Run_20261223_191151_58e964/index.json) 缺失 0、新增 1；与[执行者第 5 轮报告](../../../AutomationReports/Run_20261223_192651_515359/index.json) 双向差异 0。S28C06 11、S28C07 11、M3 8，S19B.Fuzz.RandomActionsInvariant Success。 |
| Git 洁净度 | `git diff --check`、`git diff --cached --check` 均退出码 0；18 个未跟踪 M3 源码/测试行尾空白 0 命中。旧 HeroKillBattle.h 及 174 项既有旧测试零改动。临时探针源码已删除，重编和复跑确认无探针测试残留及构建脏产物。 |
| 三轮归档 | [第 2 轮完整归档](../2026-12-23_StepM3_第2轮整改与独立复审审核/INDEX.md) 含审核/实施/状态/索引。审核正文与活动区原文逐字核对，修正归档中原行号 `L176-L181` 为原文 `L176-181`，44 个相对链接解析后目标一致且均存在；移出重复的活动区第 2 轮正文，保留第 3～5 轮。 |

**边界**　本次按 L2 尺度独立复审用户指定的剩余 3 项 P1，结论覆盖 Step M3 的既定 22 行矩阵与迁入回归。审核期间仅暂时重编既有独立探针再移除、复编及复跑，送审生产代码和持久测试源码无修改。真实攻防、伤害、判定、锦囊及后续延期仍按正式计划的验收范围执行。

**后续交接**　`读取 CRDocs，Step M3 第 5 轮 L2 已 APPROVED，5 项 P1 全部 RESOLVED，M2-D01 已核销。按项目规则完成 Step M3 收口归档、刷新项目记忆和独立步骤提交，然后承接 Step M4（L2）的正式计划。`

---

## 第 4 轮｜Step M3（`HK-CORE-007`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／`9e18089`。本次审查对象为当前送审工作树，含 1 个已跟踪源码变更及 17 个未跟踪 M3 源码/测试文件。
- **结论**　**`REJECTED`**（0 P0／3 P1 OPEN／0 新增 P2，2 项本轮 `RESOLVED`）。独立全量 **294/294** 通过，新增专项覆盖了第 3 轮列出的场景；另编译运行 3 项独立探针，其结果均为 `Fail`，实证嵌套时序、真实业务子根归属和结算区事件号一致性仍有缺陷。`M3-R1-01/02/03` 继续 OPEN，`M3-R1-04/05` RESOLVED，不重复提已解决条件。`M2-D01` 等待真实根链路闭环后核销。
- **依据**　[正式计划 M3](../../../.claude/Plan.md#L106-L109)、[007 构件 2～5](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#L76-L99)、[28C-06](../../../PlanDocs/HK-CORE-006/Steps/28C-06.md)、[28C-07](../../../PlanDocs/HK-CORE-006/Steps/28C-07.md)、[迁入台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)。独立探针的可复现源码与失败报告见 [ReviewerProbe.cpp.txt](../../../AutomationReports/Run_20261223_191054_2aa46a/ReviewerProbe.cpp.txt) 和 [index.json](../../../AutomationReports/Run_20261223_191054_2aa46a/index.json)。探针测试文件已移出业务工作树，重新编译并独立复跑原 294 项确认恢复成功。

### 1. 剩余 3 个 P1 阻断项

#### M3-R1-01｜有限子摸已执行，但多层 D04 仍可能提前提交父摸（`OPEN`）

- **已核销条件**　`PendingDrawStack` 解决了父摸期间额外摸被直接拒绝的问题；新增专项 [L84-L147](../../../Source/HeroKillTests/Private/HeroKillM3Round3HardeningTest.cpp#L84-L147) 实测单层有限子摸合计 +2、两个 S05 到期状态逐个确认、C03 窗未闭合拒绝收尾均成功。过点及回合末 S05 清理在 [HKTurnPhaseFrames.cpp L682-L716](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L682-L716) 确有挂起返回与续点保护，前述 S05/C03 缺口已关闭。
- **独立实测反例**　`HeroKill.M3IndependentRound4.NestedDraw`，配置一项高优先级 D04 必发额外摸（每回合 1 次、摸 1 张），外加一项低优先级 D04 确认监听。提交父摸 1 张，子摸确认前手牌保持 2 张。确认子 D04 后父 D04 确认请求仍开放，预期手牌 3 张且 D05 仅 1 批，实际手牌 **4 张**、D05 **2 批**，说明父摸已经提前执行。随后确认父窗测试仍能结束，缺陷是可见的业务时序错误而非缺牌或无限递归。[探针报告](../../../AutomationReports/Run_20261223_191054_2aa46a/index.json)
- **源码根因**　[TryCommitDraw L639-L647、L676-L693](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L639-L647) 把待摸记录压栈后先执行 D04 派发，在派发返回以后才用 `NextEventId-1` 回填 `BeforeEventId`（L691）。若派发间已创建子业务，记录到的可能是子窗事件号；[TryCompletePendingBusiness L171-L193](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L171-L193) 以该号判断是否可完成，子窗关闭后父业务可被误判为已就绪，虽然真实父 D04 仍在栈中。同样的推测式编号仍存在于 `PendingPlay.BeforeEventId`（[Kernel.cpp L490](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L490)）。
- **整改验收**　派发前绑定每个待提交业务实际的前置窗口身份（或由派发入口返回明确身份），依完整父子树结束条件丢弃/恢复，不用当前计数器倒推。新增上述实测多层 D04 挂起用例，子确认后父窗仍开时必须只有子摸完成，父确认后才发布第二批 D05；同时覆盖 C02 含子窗的恢复。保留第 4 轮已核销的 S05、C03 收尾及单层有限子摸断言。

#### M3-R1-02｜真实出牌本体与收尾计费已贯通，子业务事实仍分裂根号（`OPEN`）

- **已核销条件**　[HKTurnPhaseKernel.cpp L21-L36](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L21-L36) 把活动出牌根加入关闭门禁；[L463-L496](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L463-L496) 预分配出牌根，实际 C03 和结算区使用 `PendingPlay.RootEventId`；本轮专项 [L149-L178](../../../Source/HeroKillTests/Private/HeroKillM3Round3HardeningTest.cpp#L149-L178) 能真实验证 C02/C03/结算同根、3 额度恰足及 2 额度收尾缺一零移牌。顺次多弃累计与请求令牌既有回归持续全绿。
- **独立实测反例**　`HeroKill.M3IndependentRound4.ChildRoot`：C03 上注册必发额外摸 1 张（限次 1），通过真实出牌入口完成出牌和子摸。C03 根号为 **26**，该出牌触发的 `ExtraDraw` D05 却记录 `RootEventId=28`，不能归属同一个实际业务根。报告断言失败，而出牌收尾正常执行。[探针报告](../../../AutomationReports/Run_20261223_191054_2aa46a/index.json)
- **源码根因**　[TryCommitDraw L626-L637](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L626-L637) 会打开或沿用根预算，但子摸 Input 未带根号时却把自己的 EventId 赋为 RootEventId（L634）；[CommitDraw L494-L495](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L494-L495) 原样用该号生成 D05，前置 D04 则由 [DispatchSingleFact L38-L44](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L38-L44) 使用 `Budget.ActiveRootEventId`。同一子摸的前置与提交事实因此可分属两个根。同一默认根号模式也存在于子移牌 [TryCommitMoveBatch L565-L578](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L565-L578)。当前 `ExecuteHookAction` 创建子摸/子移牌未填写调用方根、父事件号（[Windows.cpp L427-L475](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L427-L475)）。这是 007 构件 2、5 对根/父子事件关系与同根计费/故障定位的核心契约。
- **整改验收**　真实钩子触发子业务明确传递所属根、发起父事件和子事件身份，D04/D05、子移牌及 C02/C03/收尾事实均可追溯到相同根；诊断 ActiveRootEventId 与业务根一致。补上述真实 C03→额外摸的根号/父号及累计预算断言，再补同根子移牌正例。继续保留第 4 轮的预算恰足、缺一零写以及逐根关闭验证。

#### M3-R1-03｜逻辑底牌区域及费用角色已补，结算区仍允许绑定错误事件（`OPEN`）

- **已核销条件**　[HKCardMoveWriteSupport.cpp L74-L145](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWriteSupport.cpp#L74-L145) 现在核验底牌来自行动席手牌/装备，`UseCard` 目的区必须为 Settlement，同批非底牌必须作为行动席费用进弃牌堆，零底牌可带独立费用。新增专项 [L180-L205](../../../Source/HeroKillTests/Private/HeroKillM3Round3HardeningTest.cpp#L180-L205) 验证把底牌写入弃牌堆、费用冒充底牌均零写拒绝。
- **独立实测反例**　`HeroKill.M3IndependentRound4.SettlementOwnership`：公开 `TryCommitMoveBatch` 提交正常本人手牌为逻辑底牌，`EventId=RootEventId=LogicalCardId=88`，目的区却为 `SettlementEventId=89`。预期拒绝且 MoveSeq 保持 4，实际调用返回成功、MoveSeq **4→5**，底牌被写入别的事件的结算区。这会导致根 88 正常收尾看不见其底牌，违反 28C-06 的真实结算区归属契约。[探针报告](../../../AutomationReports/Run_20261223_191054_2aa46a/index.json)
- **源码根因**　[Support.cpp L124-L130](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWriteSupport.cpp#L124-L130) 仅要求 `SettlementEventId != 0`，未绑定该次实际拥有底牌的业务事件。逻辑事实预检随后使用 Input.EventId，而真实移牌使用不同的 SettlementEventId。06.01/06.02 直接夹具目前也分别硬设结算号 100、201 且由内核另行分配 Input.EventId（[HeroKillS28C06CardMoveTest.cpp L69-L96、L144-L165](../../../Source/HeroKillTests/Private/HeroKillS28C06CardMoveTest.cpp#L69-L96)），待整改时应让夹具真实采用一致的业务事件身份。
- **整改验收**　在唯一移牌写点前锁定底牌所归属的实际用牌事件（根使用、未来子使用按已定契约采用所属事件），拒绝进入其他事件的结算区，并保持零 MoveSeq、事实、底牌变化。不允许只判断非零号。补上述明确 88→89 反例、同事件正例及整批两底/另列费用正例；同步使具名 06.01/02 的结算区和真实用牌事实拥有一致的事件号。

### 2. 本轮核销（2 项 `RESOLVED`）

- **M3-R1-04｜支付前只读预检及 C02 最终资格重验 — `RESOLVED`**。`TryCommitPlayIntent` 与 `FinishPlayCommit` 共用 `BuildPlayPrecheckInput`，在 C02 结束后的真实写点前重跑 `RunPaymentPrecheck`（[Kernel.cpp L433-L443](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L433-L443)、[Resume.cpp L73-L82](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L73-L82)）；公开查询无条件从实际注册表收集零底牌来源权限（[Resume.cpp L203-L218、L260-L277](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L260-L277)）。[新增专项 L207-L253](../../../Source/HeroKillTests/Private/HeroKillM3Round3HardeningTest.cpp#L207-L253) 实测挂起期间目标非终局死亡/来源禁用后无 C03、底牌保全/杀次数不变，以及伪造来源白名单拒绝。此前基础杀、目标数、距离、虎符/武器/坐骑及合法来源的证据均保留。C02 前置窗嵌套时序的剩余问题统一归 R1-01，不重复立项。
- **M3-R1-05｜原断言迁入与 S14 空测修复 — `RESOLVED`**。[迁入测试 L279-L333](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L279-L333) 使用 12 张牌堆，明确验证席 1 实得 1 张及新持有、真实摸牌堆仍有实体、实际调用非法弃置写点并保持 MoveSeq，再独立排空牌堆验证 `RecycleDisabled`，转移后原持有席不再持有。第 3 轮已核实的 S11/S28B 等断言均保留，本轮 11 项映射及新增针对性测试已实跑。迁入证据缺口本身关闭；`S11` 的根预算及业务归属完整核销仍依赖专门的 R1-02，故 `M2-D01` 暂维持 `DEFERRED`。

### 3. 独立验证与归档

| 检查 | 第 4 轮独立结果 |
| --- | --- |
| `Tools/Scripts/StaticGuard.bat` | 退出码 0；260 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`。`Kernel/` 32 个 `.h/.cpp` 全部 `< 800` 行，最长 `HKSourceRegistry.cpp` 792 行，M3 最长 `HKTurnPhaseKernel.cpp` 775 行。 |
| `Tools/Scripts/BuildEditor.bat` | UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，`HeroKillEditor Win64 Development`，初检退出码 0、`Target is up to date`（1.74s）。临时独立探针编译退出码 0；移除探针后恢复编译退出码 0（17.40s）。VS 2022 14.38.33145、Windows 10.0.19041.0 SDK。 |
| `Tools/Scripts/RunHeadlessTests.bat` | 初次 [独立全量报告](../../../AutomationReports/Run_20261223_190834_9a5a20/index.json) 294/294；探针移出后的[最终独立全量报告](../../../AutomationReports/Run_20261223_191151_58e964/index.json) 294/294，退出码 0，`succeeded=294, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，探针测试无残留。 |
| 独立反例专项 | `RunHeadlessTests.bat --filter StartsWith:HeroKill.M3IndependentRound4`，发现 3 项、0 成功、3 失败，UnrealEditor-Cmd 退出码 255。详见上列 P1 与[独立失败报告](../../../AutomationReports/Run_20261223_191054_2aa46a/index.json)；[探针源码副本](../../../AutomationReports/Run_20261223_191054_2aa46a/ReviewerProbe.cpp.txt) 留在忽略的报告目录，可供后续复现。 |
| 逐名对账 | 最终报告对 [M2 265 项](../../../AutomationReports/Run_20261223_163434_70b2bb/index.json) 缺失 0、新增 29；对 [第 3 轮独立 293 项](../../../AutomationReports/Run_20261223_185504_af31ed/index.json) 缺失 0、新增 1；与[执行者第 4 轮](../../../AutomationReports/Run_20261223_190617_3f6d73/index.json) 双向差异 0。S28C06 11、S28C07 11、M3 7，Fuzz.RandomActionsInvariant Success。 |
| Git 洁净度 | `git diff --check`、`git diff --cached --check` 均无错误；17 个未跟踪 M3 源码/测试文件行尾空白 0 命中，旧 `HeroKillBattle.h` 和 174 项旧测试零改动。临时探针不在 Source，构建产物未混入版本库。 |
| 归档 | 已确认[第 1 轮归档](../2026-12-23_StepM3_第1轮回合六阶段与支付预检审核/INDEX.md) 含原审核/实施/状态/索引；同活动区第 1 轮文本逐字核对（链接目标按各自目录解析，57 个目标一致且存在）。本轮移除活动区重复第 1 轮正文，保留第 2～4 轮及现有归档索引。 |

22 行矩阵既有具名测试全部通过。阻断依据为上述三个实际运行失败的核心契约反例，按 L2 尺度提出；不再要求重复修复已关闭的独立问题。`M2-D01` 保持延期至 R1-02 闭环，其他历史延期按原阶段执行。

**边界**　本轮未修改生产代码或持久化测试源码。仅临时编译独立探针、备份其源码至本地忽略报告目录、移出探针并恢复送审构建及回归，回写审核记录；攻防/伤害/判定/锦囊真实链仍按 M4/M5 接续。

**下一轮交接提示词**　`读取 CRDocs，按 REVIEW.md 第 4 轮仅整改仍 OPEN 的 M3-R1-01/02/03：D04/C02 绑定准确前置窗身份及父子结清；C03 子摸/子移牌真实根与父事件号贯穿所有事实；使用底牌结算事件号与实际所属业务事件一致。优先复现独立探针报告中的三个失败场景，用正式回归覆盖并验证转绿，保留 R1-04/05 已关闭回归。复跑五项门禁，按三轮规则归档第 2 轮，回写 IMPLEMENTATION.md/STATUS.md，送第 5 轮独立 L2 复审。`

---

## 第 3 轮｜Step M3（`HK-CORE-007`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／`9e18089`，当前送审工作树含 1 个已跟踪源码变更及 16 个未跟踪源码/测试文件。
- **结论**　**`REJECTED`**（0 P0／5 P1 OPEN／0 新增 P2）。本轮独立全量 **293/293** 通过；第 2 轮指出的单层前置窗挂起、T14/G06、他席应答 B132、顺次弃牌根预算、重复逻辑底牌、基础杀标志、确认令牌与多项旧断言均得到实质整改。剩余问题集中于真实业务续点的嵌套、出牌根生命周期、最终资格与移牌语义一致性，以及一个仍未真正执行的旧测试分支。延用 `M3-R1-01`～`05`；`M2-D01` 暂不核销。
- **依据**　[正式计划 M3](../../../.claude/Plan.md#L106-L109)、[007 内核构件 2～5](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#L76-L99)、[28C-06](../../../PlanDocs/HK-CORE-006/Steps/28C-06.md)、[28C-07](../../../PlanDocs/HK-CORE-006/Steps/28C-07.md)、[006 时刻目录](../../../PlanDocs/HK-CORE-006/CATALOG.md)、[迁入台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) 与 [M2-D01](../../DEFERRED.md#L11)。本轮新增反例为独立源码调用链推演，既有及执行者新增测试已独立实跑，新增反例未单独编写或执行测试。

### 1. 原问题逐项核销与剩余阻断条件

#### M3-R1-01｜单层窗口恢复已补，嵌套摸牌与结束根事件仍可丢效果或越序（`OPEN`）

- **已闭环部分**　`D04/C02` 单层确认挂起后才写牌；`T14` 确认后进入结束，`G06` 确认后新轮，S09 独立续点，以及 B132 撤销所属窗口及他席原请求。专项测试 [L72-L163](../../../Source/HeroKillTests/Private/HeroKillM3Round2HardeningTest.cpp#L72-L163) 与对应实现吻合。
- **前置摸牌窗口内再摸牌会静默丢失子效果**。`TryCommitDraw` 在 [L617-L621](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L617-L621) 检测单个 `PendingDraw` 已活动即拒绝；外层在 D04 之前置其活动（L651-L657），而 [ExecuteHookAction:404-455](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L404-L455) 已扣钩子额度、记录 `Exec:`，再调用 `TryCommitDraw` 且忽略返回值。可用现有公开开局夹具注册 D04 的 `ExtraDrawCards`（必发，`LimitPerTurn=1`，摸 1 张），再提交一笔摸 1：父 D04 激发的额外摸被拒绝却计为已执行；后续父摸实际完成 1 张而非 2 张。限次保证这是有限子树，属于 `07.04/07.06` 正常额外摸业务。当前实现仅有全局单 `PendingDraw` 与全局 `bHoldPendingBusiness`，无法保存多层待写状态。
- **S05 过点/回合末清理仍未建立续点**。[Turn_AfterT01:68-81](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L68-L81) 先调用 `ExpireStatusesOnTurnArrive`，紧接着发 T10 或 T02；[Turn_AfterT09/T11:227-234](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L227-L234) 调用 `ClearTurnEndStatuses` 后直接重置额度并发 S09。两个状态清理函数 [L674-L696](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L674-L696) 每移除一个状态就派发可监听的 S05，未检查挂起。正常给待行动席挂两个到期状态并注册 S05 确认，首次 S05 尚未结清时状态循环已移除第二项，T02/T10 已发布；回合末同理。原 R1-01 明确包含可派发状态清理窗，不能提前进入下一时机。
- **真实出牌收尾缺少子树结清守卫**。[FinishPlayCommit:119-143](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L119-L143) 若 C03 的后置窗挂起，`TryCommitMoveBatch` 仍返回成功，随后登记活动 RootId。普通调用方此时调用 [TryFinishPlayEvent:511-556](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L511-L556)，仅判断 RootId 活动，未判断窗口是否关闭，即可将该事件结算区底牌移出并移除活动根。这直接违反 28C-06 顺序 6 的挂起回传及不能提前清底牌。C03 确认窗可用现有 `SuspendConfirmOnly` 正常注册。
- **整改验收**　用真实业务帧/分层续点保存每一笔待摸牌、其精确 D04 事件及子树恢复位置，合法额外摸必须真正发生；状态到期与回合末清理等待实际 S05 子树结束；真实出牌根的收尾等待所属窗口闭合。分别验证有限 D04 子摸手数与 D05 批次、两个状态 S05 挂起前后计数/T02/T10/S09 顺序、C03 挂起期间结算底牌保全及恢复后恰一次收尾。

#### M3-R1-02｜顺次弃牌与令牌已补，真实出牌根预算仍被过早关闭（`OPEN`）

- **已闭环部分**　顺次两弃跨请求累计、错误非零确认令牌拒绝后原状态保全、实例 ID/当前令牌自选序、D04 预算 1 故障后不摸牌均有有效新增断言（[L165-L245](../../../Source/HeroKillTests/Private/HeroKillM3Round2HardeningTest.cpp#L165-L245)），源码已接通对应门禁。
- **出牌根尚活动，根预算即被清空边界切断**。[CloseRootBudgetIfIdle:21-35](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L21-L35) 的关闭条件没有 `ActivePlayEventIds`。`FinishPlayCommit` 在 [L53、L119-L143](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L119-L143) 先清 PendingPlay，调用移牌写点（内部调用 CloseRootBudgetIfIdle），随后才登记活动 RootId，又调用 CloseRootBudgetIfIdle。此时底牌仍在结算区、根尚活动，却已经结束根预算。随后 `TryFinishPlayEvent` 的收尾移牌走 [TryCommitMoveBatch:571-583](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L571-L583)，`BeginRootBudgetScope` 会重置 UsedCount 和 ActiveRootEventId。反例：预算设 2，普通真实杀提交正好消耗 2，尚未结束根事件；其收尾的独立结算区移牌应受同根剩余预算约束，但当前会以新根预算成功写牌。中间偷取底牌等同根子动作也存在同类问题。此处仍不满足 007 构件 5 的同一根操作连续累计契约。
- **C02 与 C03 的根号不一致**。[TryCommitPlayIntent:477-488](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L477-L488) 以 `NextEventId` 开预算根，`DispatchSingleFact` 将该号用作 C02（[Windows.cpp L38-L44](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseWindows.cpp#L38-L44)）；[FinishPlayCommit:65-71](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L65-L71) 再分配新 RootId 作为 C03 及结算区根号。一个真实出牌逻辑的 C02、C03、诊断和实际结算根号由此分裂，导致无法按实际根追溯计费。现有预算测试只用最大值 1 阻断初次移牌，未验证完整根事件的提交、子树、收尾。
- **整改验收**　根在出牌开始即唯一分配并传入前置窗、实际提交、子业务与收尾；活动根及子树未结束不得关闭预算，失败预检也不得留下悬空根。补预算恰足及缺一的真实根提交→子树→收尾对照，断言各事实根号、结算事件号、UsedCount、故障后 MoveSeq 及底牌归属。保留本轮已补的顺次弃牌和请求门禁。

#### M3-R1-03｜重复逻辑底牌已前置拒绝，逻辑牌与真实移动语义仍可不一致（`OPEN`）

- **已闭环部分**　`HKCardMoveWriteSupport.cpp` 在真实写点前校验重复底牌、实体 ID 成员关系、C03 等必填字段，复跑 [专项 L247-L277](../../../Source/HeroKillTests/Private/HeroKillM3Round2HardeningTest.cpp#L247-L277) 的重复/不在批内底牌零写与零事实反例均通过；本轮补上弃置源区限制。
- **只验证底牌 ID 是批次子集，没有验证其实际角色与目的区**。[PrecheckLogicalCardAndDiscardSources:54-102](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWriteSupport.cpp#L54-L102) 建立 `BatchIds`，仅要求 OrderedBackingCardIds 包含于其中，未校验 `UseCard` 底牌实际移入其根事件的结算区。可通过正常公开 `TryCommitMoveBatch` 提交 `Reason=UseCard`、合法 C03 元数据、唯一本人手牌作为底牌，物理条目却为手牌→弃牌堆：M01 和上述 C03 干跑均通过。[CommitMoveBatch](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L37-L69) 执行真实移动并按原因发布 C03，结果仍声称使用已提交却没有相应结算牌。若同包底牌与费用各一张，声明费用实体为逻辑底牌同样通过成员集合检查。28C-06 步骤 2/3 要求实际移牌与逻辑用牌同一提交边界并区分费用，007 要求结算区 EventId 归属。这是常规错误业务元数据，不涉及极端输入。
- **整改验收**　对每一个逻辑底牌核验实际条目在允许源区、属于许可行动席及与该用牌逻辑匹配的目的区/结算事件；分别识别另列费用，不允许意图与支付实体互换。补上述物理合法但语义不成立的反例，零 MoveSeq/事实/来源变化；保留两底转一及整批支付正例。若零底牌附独立费用是合法输入，也要分别校验其费用而非直接以批次非空拒绝（见 Support.cpp L79-L85）。

#### M3-R1-04｜基础杀与来源初检已接入，C02 结清后的最终资格未重验（`OPEN`）

- **已闭环部分**　基础 `CARD_STRIKE` 可从有效牌名/实体推导杀次数、射程与 1 目标，普通无虎符二连杀、超射程、缺目标拒绝与注册/禁用零底牌来源的正反例已有实测；7 席支付对照与保留虎符再杀通过。
- **C02 期间目标失效后的非法真实提交仍然成立**。[TryCommitPlayIntent:432-452](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseKernel.cpp#L432-L452) 调 C01，随后打开 C02；恢复入口 [FinishPlayCommit:49-119](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L49-L119) 仅确认意图活动、对局运行及底牌/费用实体仍存在，直接按当前实体位置构造移牌，未重验合法目标、归属区域、来源禁用或额度。可在三席同局注册 C02 确认，席 0 出杀目标席 1，另一席敌人仍活；挂起期间 `TryMarkSeatDead(1)` 非终局死亡，且死亡席非回合归属席所以 C02 请求仍在（[Frames.cpp L519-L541](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L519-L541)），确认后仍把底牌入结算区、发 C03、递增杀次数。对零底牌来源同理，挂起期间被禁用也没有最终资格核对。`C02` 是提交前最后窗口，明确要求最终核对，合法支付后目标失效才进入后续规则；此处尚未支付。
- **公开内核只读预检也会信任调用方声明来源白名单**。[RunPaymentPrecheck:219-225](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseResume.cpp#L219-L225) 仅当 `AllowedZeroBackingSourceKeys` 为空时从实际注册表收集；传入非空任意键即覆盖实际来源真值。配合 [CheckUseEligibility:240-252](../../../Source/HeroKillCore/Private/Kernel/HKPrecheckService.cpp#L240-L252) 可让无合法来源的零底牌查询返回通过。应在内核公开查询中只采用实际注册表权限；底层纯服务的显式输入则仍可供受控调用。
- **整改验收**　C02 前后共享同一实时合法性函数并保持意图归属上下文，在真正写牌前二次校验；挂起期间目标阵亡/来源禁用时不产生 C03、不移牌、不消费杀次数。补公开只读查询传入不存在/禁用来源白名单时的拒绝对照。本轮已有基础杀、合法零底牌、距离及费用回归继续保留。

#### M3-R1-05｜大部分迁入缺口已补，S14 的新增非法摸牌堆弃置断言未实际运行（`OPEN`）

- **已闭环部分**　S11 取消后的手牌、回合计数、三流 RNG 与实际 C03 父事件号、真实结算区均有断言；同死夹具补双空初态；预算 1 下真实提交拒绝并保全牌；S28B 支付补弃武器超距、保留虎符再杀及防御马移出距离对照。[迁入 L140-L271、L490-L589](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L140-L271) 与独立报告均可核对。
- **S14.Zone 关键负例仍是空测**。[迁入 L282-L305](../../../Source/HeroKillTests/Private/HeroKillM3MigrationRegressionTest.cpp#L282-L305) 使用 4 张牌、双席各发 1 张、正常摸 1、额外给席 1 摸 1，至该负例前摸牌堆必空。L298 `if (K.GetZones().GetDrawPile().IsEmpty()) return false;` 直接返回 false，外层 `TestFalse` 成功，但没有调用 `K.TryCommitMoveBatch`（L304）。因此原 S14 “摸牌堆不是可弃区域”场景依然未被新内核测试执行，虽本轮已补源码防线。原测试 [HeroKillS14ZoneTrickTest.cpp L113-L125](../../../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L113-L125) 的非法区域拒绝属于台账核心有效断言。应构造至少一张真实摸牌堆实体并明确断言前置成立，然后另行构造空堆验证 `RecycleDisabled`，同时断言实际给席 1 摸到实体 1 张及原持有席不再持有转移牌。
- **整改验收**　消除该空测，保持所有旧有效断言的实际触发条件，补 R1-01～04 剩余反例；M2-D01 的 S11 业务前提已大幅完善，但真实根预算生命周期仍受 R1-02 阻断，待其关单后再核销 M2-D01。避免重复修改本轮已经通过核对的断言。

### 2. 独立五项硬门禁与矩阵核对

| 检查 | 第 3 轮独立结果 |
| --- | --- |
| `Tools/Scripts/StaticGuard.bat` | 退出码 0；259 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`。`Kernel/` 32 个 `.h/.cpp` 全部 `< 800` 行，最长 `HKSourceRegistry.cpp` 792 行；M3 最长 `HKTurnPhaseKernel.cpp` 751 行。 |
| `Tools/Scripts/BuildEditor.bat` | 退出码 0，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，`HeroKillEditor Win64 Development`，`Target is up to date`（1.84s），0 错 0 警。 |
| `Tools/Scripts/RunHeadlessTests.bat` | 退出码 0，[独立报告](../../../AutomationReports/Run_20261223_185504_af31ed/index.json)：`succeeded=293, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，所有 293 项 Success。 |
| 逐名对账 | 对 [M2 265 项批准基线](../../../AutomationReports/Run_20261223_163434_70b2bb/index.json) 缺失 0、新增 28；对 [第 2 轮独立 292 项](../../../AutomationReports/Run_20261223_182627_e05632/index.json) 缺失 0、新增 1；与[第 3 轮执行者报告](../../../AutomationReports/Run_20261223_184806_1f2457/index.json) 双向差异 0。S28C06 11、S28C07 11、M3 6，含 Fuzz.RandomActionsInvariant Success。 |
| Git 洁净度 | `git diff --check`、`git diff --cached --check` 无空白错误；16 个未跟踪文件行尾空白 0 命中。旧 HeroKillBattle.h 与旧测试零变更，无构建脏产物。 |

22 行矩阵的具名测试全部通过；单层续点、换装离槽、替摸互斥、D06 恰好抽空、B132 他席应答和现有支付回归均保留。上列剩余 P1 属于当前 M3 的核心业务契约和常规恢复路径。活动区恰 3 轮，下一轮写入前须依 CRDocs 规则完整归档最旧轮。

**边界**　本轮仅审查、独立复跑和回写审核文档；M2-D01 及其余既有延期仍有效，真实攻防、伤害、判定、锦囊链仍按 M4/M5 接续。

**下一轮交接提示词**　`读取 CRDocs，按 REVIEW.md 第 3 轮继续整改 M3-R1-01～05 的剩余条件：D04 有限子摸、S05 清理续点及 C03 子树结束后才能收尾；真实出牌根 ID/预算贯穿 C02→C03→收尾；逻辑底牌实际目的区及费用一致性；C02 恢复后二次资格预检与只读来源真值；修复 S14 空测并补对应正反例。复跑五项门禁，按三轮保留规则先完整归档第 1 轮，再回写 IMPLEMENTATION.md/STATUS.md，送第 4 轮独立 L2 复审。`
