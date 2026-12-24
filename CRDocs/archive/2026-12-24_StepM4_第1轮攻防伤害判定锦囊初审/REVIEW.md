# 独立审核记录（REVIEW）— Step M4 第 1 轮归档

## 第 1 轮｜Step M4（HK-CORE-007｜Review Tier: L2）

- **日期／分支**：2026-12-23／`codex/architecture-eval`
- **结论**：**`REJECTED`**（0 P0 / 9 P1 / 0 P2；全部 P1 为 `OPEN`）。
- **范围**：M4 新增 9 个内核及 4 个测试源文件、M3 已验收边界、006 的 28C-08/09/10 主体、007 的 M4 迁移台账，以及 M2-D02/D03 跨阶段核销条件。依据为 [007 定稿](../../../PlanDocs/HK-CORE-007/PROPOSAL.md)、[内核设计](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md)、[28C-08](../../../PlanDocs/HK-CORE-006/Steps/28C-08.md)、[28C-09](../../../PlanDocs/HK-CORE-006/Steps/28C-09.md)、[28C-10](../../../PlanDocs/HK-CORE-006/Steps/28C-10.md)。
- 全量独立回归 335/335 通过，新增独立普通业务入口反例 3/3 失败。现有 40 项新增测试通过不足以证明矩阵和旧批准断言全部等价迁入。问题均在已承诺的 M4 核心玩法／协议范围内，按 L2 判定。

### 阻断项

#### M4-R1-01｜P1｜OPEN｜回合、攻防和原子帧仍分属多个状态机，真实回合内的业务链无法贯通

- [HKBattleFlowKernel.h:18](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L18) 新增独立对局类型，其 365～398 行自有归属席、杀次数、玩家、牌区、请求和帧栈；[HKTurnPhaseKernel.h:176](../../../Source/HeroKillCore/Public/Kernel/HKTurnPhaseKernel.h#L176) 的 M3 已验收类型也自有对应状态及推进接口；M2 [HKControlledNestingKernel.h:111](../../../Source/HeroKillCore/Public/Kernel/HKControlledNestingKernel.h#L111) 另有原子帧内核。M4 的 `Advance`（HKBattleFlowKernel.cpp:490～580）只调度 M4 的 11 种帧，没有六阶段、回合轮转或 M3 判定阶段／出牌提交的调用衔接。M4 内唯一可后改回合归属席的入口为测试专用设置（HKBattleFlowWindows.cpp:602），杀次数仅在开局重置（HKBattleFlowKernel.cpp:179）。
- 007 内核设计「构件 1、2」要求同一对局的单一状态与唯一推进权，M4 是在已完成 M3 六阶段上加真实业务帧的渐进构建。当前组合无法用同一局验证杀次数跨回合重置、延时牌自动进入判定阶段、B132 回合归属者中途死亡收尾、根预算和请求全程连续。隔离旧 Battle 的 M6 切流约束不等于可以把新内核的各阶段长期隔离。
- **整改验收**：复用已验收的 M2/M3 调度、状态、写点与请求协议，完成同局六阶段 → 真出牌 → 攻防/伤害/濒死/判定/无懈子树 → 阶段恢复；非零席先手、跨回合额度、延时、B132、事件号及预算应由同一组状态验证。保留 M1～M3 已验收行为与旧 Battle 隔离边界。

#### M4-R1-02｜P1｜OPEN｜攻击和锦囊未完整采用提交前只读合法性门禁，拒绝可遗留活跃帧

- [HKStrikeFlow.cpp:94](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L94) 固定 `bIsPlayPhase=true`，未检查主动发起者是否回合归属席；103 行以请求目标数作为允许上限，110～113 行把输入自报 SourceKey 放进合法零底牌来源列表。也未按正式牌定义校验底牌派生的有效牌名，10～28 行可自报颜色或直接用原始牌面颜色。冷门或恶意输入不是本项前提，常规席位、牌类别和费用拒绝即适用。
- [HKTrickFlow.cpp:27](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L27) 仅验发起席存活及休养条件，96～101 行已创建帧／扣预算，118～125 行才查底牌存在。无主牌或他人手牌也没有统一支付预检，写点只有在提供 LogicalCard 元数据时才执行相关归属约束（HKCardMoveWriteSupport.cpp:51～67、93～159）。
- **实测**：独立 `NonOwnerStrike` 用 2 席、先手 0、席 1 持合法杀发主动攻击，期待拒绝且额度 0，实际接受且额度 1。`TrickPrecheck` 用不存在的实体 ID 99999 发普通伤害锦囊，返回 false 后帧深度及活跃池槽均为 1（预期 0）。
- **整改验收**：统一合法用牌入口、阶段/座位/来源能力/牌定义/0..N 底牌及费用/合法目标数量和距离的预检；用真实授权能力派生零底牌、花色、类别和额外攻击。不合法请求在费用、帧、预算、ID、随机流或事实变动前拒绝并允许正常重试。新增上述两条反例及跨座位底牌、任意假 SourceKey、非法多目标等负例。

#### M4-R1-03｜P1｜OPEN｜响应未继承已通过的令牌和实时重验契约，非法选项会撤销原请求

- [HKBattleFlowKernel.cpp:582](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L582) 校验身份后 608 行先追加诊断输入再调用分派。各处理器没有统一的载荷互斥／实时候选／令牌提交门禁。[HKBattleFlowWindows.cpp:224](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L224) 顺次双弃公开选项使用不透明令牌，但无效令牌可以回退为裸实体 ID（包括暗手牌），违反 M3 已验收契约；400～415 行允许裸来源实例 ID 绕过令牌顺序校验。
- [HKStrikeFlow.cpp:585](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L585) 闪避后动作先清请求，620～621 行才拒绝未知选项。[HKTrickFlow.cpp:606](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L606) 群攻同样先清请求，再验手牌。决斗/群攻分别在 525～530、613～618 行仅验手牌位置，即使是普通无关牌也当杀／闪响应；借刀 568～578 行允许无底牌无来源的空交，并强制忽略距离。追杀 HKStrikeFlow.cpp:594～609 亦凭常量 SourceKey 零底牌发起新杀。
- **实测**：独立 `InvalidChoiceRetry` 正常出杀、交闪进入追杀选择后，提交原请求身份和未知动作 INVALID。调用返回 false，但请求撤销、原序号 2 变为 0；后续合法重试不能通过原身份。
- **整改验收**：沿用 M2/M3 的双点查询及令牌解析，先查合法载荷再原子提交，非法选项／牌种／令牌／来源／费用拒绝原请求保持。所有暗手牌仅接受当前令牌；旧令牌配新序号、双重声明均拒绝。决斗、烽火、万箭、借刀及追杀逐类验真实合法杀闪、实体/转化/授权零底牌与支付；增加无合法牌、错牌、错选项、重试断言。

#### M4-R1-04｜P1｜OPEN｜预算在写入之后才尝试预留，父子恢复与故障封口退化

- [HKBattleFlowWindows.cpp:119](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L119)：先调用实际移牌／摸牌写点，129/148 行随后发布并压监听窗口；8～42 行先加入 PublishedFacts，再由 PushFrame 尝试耗预算，超限时牌/RNG/事实已变。[HKVitalityFlow.cpp:248](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L248) 先真实扣血，274 行才为濒死帧收费，313 行伤后窗口也到扣血后才收费；流失 99～129 行同理。预算 1 的致死伤害从满血以下进入濒死、普通支付触发空手窗口都可碰到该路径。符合 007「构件 3」的写入前根预算必需空间预留义务。
- [HKBattleFlowKernel.cpp:338](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L338) 记录 ExpectedChildEventId，但 555～567 行弹出及交付并未核对预期子事件／父事件号，也不验证上一子结果是否已消费。543～546 行 StepOut=Faulted 时直接返回，若子处理器没有 SealFault（例如 HKTrickFlow.cpp:414 的失败），对局仍可能 InProgress 且残留帧。
- **整改验收**：真实伤害、流失、摸牌/移牌及所有即将开启的受检窗口先预留必要预算，提交失败零副作用；区分已合法落地的前序效果与当前未提交操作。复用已批准子结果身份、单消费、故障封口机制，零残留请求/池槽、诊断含根父子号、真实命令和输入。复验预算阈值前后差值、错父、重复交付、子帧提交失败及正常可重试边界。

#### M4-R1-05｜P1｜OPEN｜攻防转移、伤害转移和来源阵亡中断违反规则链

- [HKStrikeFlow.cpp:333](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L333) 同一目标仅有 `bTransferChecked`，门神提出请求即设置为 true；462～489 行选择/放弃后不重开沉鱼，因此门神后沉鱼、连续转移及回链拒绝路径均不完整。门神根据盟友布尔标记扫描，且可放弃；B272～276 用已绑定保护关系强制接管，需要按该关系及有效期校验。319 行按每个目标项直接拷贝的 B289 标志跳过死亡检查（219 行），没有限制为单项特例。
- [HKVitalityFlow.cpp:239](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L239) 仅检测 AllowedTransferTargets 非空；333～345 行允许列表外任意存活席，且将转移链长度硬限为 3，从而最多两次转移，违背 B87「能支付时允许连续转回及再转，受异常预算保护」。最终受伤方防御重验尚无明确分支。
- [HKTrickFlow.cpp:350](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L350) 逐目标循环只检查目标存活，不检查发起者中途死亡；群攻、锦囊可继续后续目标，违反 B76。
- **整改验收**：门神绑定/强制接管后按当前目标重新核验沉鱼及合法费用，保留重叠两项、锁定的豹头快照、转移重算；B87 只准合法新目标、按真实能力及预算持续转移至少验证第三次及转回，来源增伤仅一次。覆盖两刀与群攻第一项反死发起者，终局无后续，非终局 N2 清本事件仍归属底牌；B289 仅指定单项且终局最高优先。

#### M4-R1-06｜P1｜OPEN｜防具判定取消或无牌会被错误计作成功虚闪，判定支付与事实不完整

- [HKStrikeFlow.cpp:279](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L279) 对判定子结果使用 `bChildOk && ChildVal > 0` 计已交闪。[HKJudgmentFlow.cpp:112](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L112) 翻前取消返回 Completed/2；147～154 行牌堆双空返回 Completed/3。两者均满足前述判断，错误免伤并重置本次防具限制，违反 B112、08.08、10.01；正常正判值才是 1。
- HKJudgmentFlow.cpp:252～262 的翻前取消确认直接置位，不验证或提交首位取消者费用；126～145 行直接调用 Zones.MoveCards/ShuffleDrawPile，绕过 M3 事实写点。四步判定只记字符串日志，未通过 J 族原子时刻产生完整事实。
- **整改验收**：采用强类型判定结果及正常子结果消费，取消／无牌／翻黑均不得计虚闪，应允许同一次需闪改手闪且不得重翻。验证旧牌弃置子树、先无懈后翻前取消、支付成功首人停止、双空不改判不算失败、实际有效花色、取牌之后唯一去向，以及 J 族与收尾事实/派发的真实调用和先后。

#### M4-R1-07｜P1｜OPEN｜已承诺的用牌、伤后、生命事实与收尾派发未闭合

- [HKStrikeFlow.cpp:154](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L154) / [HKTrickFlow.cpp:104](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L104) 未向唯一移牌写点提供 LogicalCard 元数据；HKCardMoveWriteSupport.cpp:64～67 直接跳过逻辑用牌验证，HKCardMoveWritePoint.cpp:168～182 的 C03 投影仅在有元数据时生成。响应过程同样只移实体牌，未形成逻辑响应、指定、逐目标、收尾原子事实。
- [HKBattleFlowWindows.cpp:88](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L88) 正常结算区回收调用 CommitCardMove(..., false, ...)，相应丢弃／离区监听不会入栈。[HKVitalityFlow.cpp:112](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L112) H13 按点流失事实只记录不派发，166～171、193～202 行 H12/H14 同样直接写血后仅记录事实；263～309 行实伤资格直到濒死子树退出后才创建，缺少 09 要求的立即锁定历史资格再 B79 实时重验。生命变化分散在多个入口与救援，未形成受检统一写点。
- **整改验收**：接入独一逻辑牌和生命写点，产出 C/A/H/J/N 实际业务投影及历史资格，按 B79、B74 有序派发并消费；正常 ExitClean 允许完整合法子树，终局 AbortClean 禁派玩法或移牌。补验支付/流失/回复与按点监听，第三席旁听、救援后来源与目标重验、取走底牌后零误弃；原子流水比对事件号、批次、实际数值及禁止副作用。

#### M4-R1-08｜P1｜OPEN｜M4 正式矩阵与逐名迁移 53 项验收证据未达到约定

- 007 PROPOSAL.md:67 明定 M4 立即迁入 53 项既有用例；[TEST_MIGRATION_REGISTER.md](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) 逐一列名。新增 40 项包含 36 行命名及 4 项汇总迁移，后两项真实业务汇总测试（HeroKillM4MigrationRegressionTest.cpp:201～267）仅验杀闪、摸二、体力流失和回复上限、七席距离和有效花色，远未证明 53 项旧批准有效断言。
- 具体缺口：[HeroKillS28C09DamageDyingTest.cpp:87](../../../Source/HeroKillTests/Private/HeroKillS28C09DamageDyingTest.cpp#L87) 09.02 A/D 直接按输入类别创建伤害，未跑复仇判定/选择伤害或 B 整批弃两手的分支；C 只验决斗日志出现，未验杀与决斗的真实反击出杀、距离、红杀强命重验；未完整保存 A～E 请求、触发日志和因果号。08、10 的矩阵名称亦不能替代并列子案（例如 R1-06 的防具取消／双空）。本轮旧 174 项确实原样保留并通过，旧入口测试通过不能充抵新入口等价迁入。
- **整改验收**：按台账对 53 项逐名列出新真实入口、旧必要断言对应的新断言位置及报告，完成 M4 当期子断言；对 M5 明确承接项继续注明具体边界。逐行复核 08/09/10，每个并列分支、禁止副作用与事件号都有证据，特别是 09.02 A～E、08.04、08.09、防具无牌与 B76 群攻。不得改名、弱化旧测试、借受控事实或测试设置代替真实业务。

#### M4-R1-09｜P1｜OPEN｜M2-D02 尚不能核销，M2-D03 当期真实帧复验不足

- [HeroKillM4MigrationRegressionTest.cpp:58](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L58) 的 R4 仅静态调用编码器比较逗号和引号，没有经真实杀/锦囊入口及非法白名单拒绝、合法对照、超限扣血前拦截和三路诊断复验（旧 HeroKillS19ARegressionTest.cpp:913～990）；R5 虽调用业务帧，但用不同局号/种子且没有核验普通白名单合法响应、拒绝前后状态或体力，测试中的两份真实操作均可失败而不被明确断言。是否完整无碰撞不可据此核销。
- 同文件 159～199 行的 M2-D03 探测实际仅三类混栈（借刀、杀、判定），跨帧提交使用外层旧序号且 Kind 也不同；终局由 TestOnly_ForceMarkSeatDeadForTerminal 直接标真人死亡。该用例缺同种请求配新序号旧令牌/错帧隔离及真实伤害→濒死→死亡触发的终局全栈清零。M4 当前应覆盖真实杀/判定/伤害/濒死/锦囊，M5 未接入的来源类别仍按原计划承接。
- **整改验收**：逐项迁入旧 R4/R5 全量语义，真实杀/锦囊同配置受检白名单，逗号、引号、反斜杠、U+0000，明确正负应答、原请求、血量及 RootCommand/OperationInputs/InputSequence 三路诊断。真实混栈复验 05.16/18/22/23，含同种请求令牌错配、真实终局与 B76/B289（关联 R1-03/05）；对 M5 余项单列。两项保持 DEFERRED，待独立复审核销。

### 独立命令与复核证据

| 核验项 | 独立结果 |
| --- | --- |
| `Tools/Scripts/StaticGuard.bat` | 274 个手写文件，最长 993 行；ERROR 0 / WARN 0 / INFO 38，退出 0。 |
| `Tools/Scripts/BuildEditor.bat` | UE 5.4.3（D:\Ga\UEEngine\UnrealEngine-5.4.3-release），HeroKillEditor Win64 Development，初次目标已最新，退出 0；追加临时反例后实际编译、链接、写元数据通过（VS2022 14.38.33145 / Windows SDK 10.0.19041.0，无报错或编译警告）；撤出临时探针后再次编译链接成功，退出 0。 |
| `Tools/Scripts/RunHeadlessTests.bat` | 退出 0；[独立报告](../../../AutomationReports/Run_20261223_200810_baac6d/index.json) 335 Success、0 Failed、0 NotRun、0 Warning；与 M3 [批准报告](../../../AutomationReports/Run_20261223_193538_7b1e4c/index.json) 逐名差集核对，295 项缺 0、新增 40，包含 Fuzz.RandomActionsInvariant。 |
| 独立反例（真业务入口） | `Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.M4IndependentReview`，发现 3 项，失败 3、未执行 0；UE 退出 255、脚本退出 1。[独立报告](../../../AutomationReports/Run_20261223_200951_5b1774/index.json)。 |
| Git 门禁 | `git diff --check` / `git diff --cached --check` 无空白错误，只有 LF→CRLF 提示。送审业务文件全部为 13 个未跟踪源码；旧批准测试及 HeroKillBattle.h 无修改。 |

**独立反例复跑初态**：临时 AutomationTest 使用牌表不洗牌，2 席、开局 2 张，座 0 为真人我方和第一先手，座 1 为敌方，两者 4 血；按顺序四张红桃 7，CARD_STRIKE、CARD_DODGE、CARD_OTHER、CARD_STRIKE（轮转开局发牌），BattleId/Seed 99123。三案各自新开局。

- `HeroKill.M4IndependentReview.NonOwnerStrike`：AttackerSeat=1, TargetSeats={0}, BackingCardIds={GetHandCards(1)[1]}, 默认 ActivePlay。结果 TryBeginStrike=true、StrikesUsedThisTurn=1（预期 false、0）。
- `HeroKill.M4IndependentReview.TrickPrecheck`：ActorSeat=0, Kind=NormalDamage, TargetSeats={1}, bCanBeNullified=false, BackingCardIds={99999}。TryBeginTrick=false，但 FrameStackDepth=1、ActiveContextSlotCount=1（预期均 0）。
- `HeroKill.M4IndependentReview.InvalidChoiceRetry`：席 0 对席 1 出第一张手牌杀，bAllowFollowupOnFullDodge=true；席 1 使用第一张手牌闪；按当前请求身份 bAccept=true, ChosenActionKey=INVALID。SubmitDecision=false，HasOpenRequest=false，序号 2→0（预期 true、2）。临时探针源码已撤出送审工作树，报告与上述复现条件作为独立证据，整改者应将其改写为正式回归。

### 证据边界、延期项及下一步

- 本次独立验证属于纯内存无头回归及源码路径审查；3 条实际失败如上，其他阻断按所列源码和正式验收契约判定，未单独动态穷举每个子案。
- `M2-D02`、`M2-D03` 仍 `DEFERRED`，M4 部分尚未获准核销；`M2-D04`、`M2-D05` 保持正式承接阶段。M5 多来源、概率与特殊观察者联验及 M6 切流拆旧、Shipping 打包未纳入本轮实机验收。
- 当前活动区仅第 1 轮，不触发归档。下一步由执行者按 M4-R1-01～09 完成整改、自测及逐项举证，再提交第 2 轮 L2；不得提前切入 M5。

**下一份提示词**

`读取 CRDocs，按 REVIEW.md 修改；逐项整改 M4-R1-01～09，复现并修复 3 个独立反例，核对 28C-08/09/10 与 M4 的 53 项迁移断言及 M2-D02/D03；完成全量回归、红线检查和规定的编译/Git 门禁后按规则交接第 2 轮。暂不进入 M5，不自行 APPROVED。`
