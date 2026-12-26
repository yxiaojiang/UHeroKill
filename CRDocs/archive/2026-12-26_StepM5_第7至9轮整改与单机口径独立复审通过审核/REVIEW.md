# 独立审核记录（REVIEW）

## 第 9 轮｜Step M5 · 2026-12-26 · Reviewer · L2 · APPROVED（010 独立复评）

**P0 0 项，P1 0 项，P2 2 项 DEFERRED。M5 本步通过独立审核。** 按 [010 单机定稿](../../../PlanDocs/HK-CORE-010/PROPOSAL.md) 与 [CRDocs 分级](../../README.md#分级和收口) 重新审查同一工作树。正常对局可达性、实际影响和工程门禁分开判定。原独审 REJECTED 及失败数据保留在下方。03、10 均未修复，当前不触发连续打回复盘。

### 正常对局可达性与四项裁定

**M5-R1-03 · P2 DEFERRED。** 两人局出烽火合法。按 [B168～172](../../../.claude/contexts/requirements-2026-12-18.md#L196)、[B182](../../../.claude/contexts/requirements-2026-12-18.md#L203)、[B200](../../../.claude/contexts/requirements-2026-12-18.md#L219) 和 [30F](../../../PlanDocs/HK-CORE-005/Steps/30F.md)，狼烟、万箭独立装备，按对应牌每事件判一次，全抵消仍保留判定。未找到唯一目标可给主动摸牌技与群攻共用额度加次的正式规则。

- 查 [独立印注册](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp#L125)及[收集](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp#L495)，独立印按槽注册概率来源，携带自身实例、世代和适用牌名。[锦囊帧](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L106)在逐人无懈前只判一次。[按张收集](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L776)用空作用席与[单目标授权](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L135)取值不同，前者判断群攻印，后者核用牌来源。[现有增次印](../../../Content/GameData/Seals/Support/demo_support_seals.json#L71)限定 Owner 和 SKILL_DEMO_ONCE_DRAW。未见正式装配将同一自摸实例另登记为群攻并配对手 Target +1。Scope 仅证明该人工组合下少抽一次。[牌种对照](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp#L212)和[两类仿用](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L586)支持通用流程，正式印仍须在 30F 对照单目标、多目标和无印。
- 主动 Self 漏填、None 多填他席确会多摸和多扣。[接口](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L89)规定自身传发动席。检索 Source 排除测试后，未见玩家或 AI 产生上述输入的调用方。[TargetQuota](../../../Source/HeroKillTests/Private/HeroKillM5R9SettlementTest.cpp#L22)合法自摸后实杀的目标增减、无印、换卸和晚登记对照通过。玩家与 AI 接入时核对目标映射。出现合法输入错扣或漏判即按原 ID 重评。

**M5-R8-10 · P2 DEFERRED。** [Forced](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentScope9.cpp#L45)只在[开发测试注入](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L290)后复现。强制成功提前置两标志，实际摸牌仍等选目标。[判定分支](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L330)单记 ForcedTest。正常开局默认 None，[自然判定](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L432)保存待结键，[DeferredWindow](../../../Source/HeroKillTests/Private/HeroKillM5R9SettlementTest.cpp#L104)覆盖等待、拒绝重试、嵌套、目标失效、中止与恢复，未发现正常费用、随机、自然分母或效果受损。按 [11.10～11 后续口径](../../../PlanDocs/HK-CORE-006/Steps/28C-11.md#L58) 保留技术预期，维护测试工具时复查。正式影响一经证实立即重评。

**M5-R1-01、M5-R7-09 · RESOLVED。** 复核 [123 同被动](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L270)、[127 取消及同武器支付](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp#L880)、[五窗](../../../Source/HeroKillTests/Private/HeroKillM5R9SettlementTest.cpp#L179)与[非终局生死和群攻仿用](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L535)，维持原等价裁定。攻心沿用 32D 批准变化，[提交前四花色校验](../../../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp#L53)和[原序号重试](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L168)通过。其他既有核销及 D04 运行期结论维持。

### 复评门禁与交接

- 范围为 codex/architecture-eval@34ed5b1 加第 8 轮第三批和第 9 轮工作树。核对 Source 已跟踪差异 29 文件及未跟踪的 HKDecisionPolicy.cpp、HKBattleFlowContexts.h、HeroKillM5R8SpecialAndParityTest.cpp、HeroKillM5R9SettlementTest.cpp。中文注释与公开接口抽查，未改源码或测试。
- 本次独立执行 UE 5.4.3 HeroKillEditor Win64 Development [增量编译](../../../AutomationReports/R9Recheck010.build.log)及[主工程无头回归](../../../AutomationReports/R9Recheck010.log)，退出均 0。[新报告](../../../AutomationReports/Run_20261226_191138_92f86c/index.json) 483/483，零警告、失败、漏跑，与原独审逐名及状态一致。174 批准名、旧入口 Fuzz、R9 三项及 S28C11 十二项均通过。StaticGuard 330 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 44。两项 Git 差异检查通过，Git 提示全局 ignore 不可读，未见构建产物混入。
- 重新逐字节比对副本 Core 171/171 一致，复读[原探针报告](../../../AutomationReports/R9Scope/index.json)，未重跑副本。Quota、Suit、Wait 通过，Scope、Forced 仍按失败保留。仅本机无头内核证据，未做真人、AI 整局或打包验收。
- **下一步**　按 [延期条件](DEFERRED.md) 保留两项 P2。M5 完成独立提交后方可启动 M6，D04 持久化归 M6，D05 归 Step 39。换任务前归档本任务活动记录。本次为同轮复评，不新增第 10 轮。

### 历史记录 · 第 9 轮原独审 REJECTED 与送审复评

### 第 9 轮补充复评 · 2026-12-26 · L2

**当前分级为 P0 0 项、P1 0 项、P2 2 项 DEFERRED。** 按用户采纳的 [010](../../../PlanDocs/HK-CORE-010/PROPOSAL.md) 对原证据重新分级。原轮 REJECTED 留档，当前转 `READY_FOR_REVIEW` 待独立确认。无代码变更、无新增测试运行、无修复或通过声明。

| 原 ID | 证据及正常对局影响 | 结论与复核条件 |
| --- | --- | --- |
| M5-R1-03 | [Scope](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentScope9.cpp#L7) 直接漏填 Self 或给 None 多填对方，确能多摸牌和扣次。未找到正常玩家或 AI 生成这两种参数的证据。[主动契约](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L89)要求自身传发动席。 | P2 DEFERRED。接入玩家与 AI 动作时核对本人、无目标及合法他人选择。若正式入口产生错参并导致额度偏差，按原 ID 升级。 |
| 同一 03 的群攻分支 | 两人局出烽火是正常操作。[预检](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L135)与[按张收集](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L776)确有作用席差异。但探针还把主动自摸来源以同实例登记为群攻触发，额外配置对手 Target +1。[009](../../../PlanDocs/HK-CORE-009/PROPOSAL.md#L90)保留跨入口验证，[11.09](../../../PlanDocs/HK-CORE-006/Steps/28C-11.md)要求按张判一次，两者都未单独规定唯一目标必为此来源加次。 | 归入 03 待核，非第三项。独审先查现有合法配置与规则，若已能证明漏判立即升 P1。否则随 [30F](../../../PlanDocs/HK-CORE-005/Steps/30F.md) 正式来源复核。不得据探针直接增加玩法或宣布该分支正确。 |
| M5-R8-10 | [Forced](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentScope9.cpp#L45) 通过[开发测试接口](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L290)固定成功，提前写两项标志，实际摸牌仍等选目标。自然 Wait 与 DeferredWindow 已通过，未见自然分母或正常对局受影响。 | P2 DEFERRED。仅测试统计差异。若正常路径提前生效、污染抽样、重复扣费或无法恢复，按影响升级。 |

01、09 维持 RESOLVED。下文的原分级、整改指令及探针结果保留为历史证据。下一步以 [STATUS](STATUS.md) 为准。

### 第 9 轮原独审记录（原口径）

**P0 0 项，P1 2 项 OPEN，P2 0 项。** 第 8 轮四项中，M5-R1-01、M5-R7-09 核销，M5-R1-03、M5-R8-10 原反例已通过，同类入口仍有反证。审核范围为 `codex/architecture-eval@34ed5b1` 加第 8 轮第三批和第 9 轮工作树，含 [实施记录](IMPLEMENTATION.md) 所列未跟踪源码。按 [009 定稿](../../../PlanDocs/HK-CORE-009/PROPOSAL.md#L40) 保留其他已核销分支及 D04 运行期结论。停在 M5。

### P1 · M5-R1-03 · OPEN｜主动技用申报席计算额度，效果却落在自身

[原 Quota](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentReview8.cpp#L52) 已通过。[TargetQuota](../../../Source/HeroKillTests/Private/HeroKillM5R9SettlementTest.cpp#L22) 的先主动后实杀、耗尽后登记、非目标、无印、减零和卸印对照等价。实杀收集和锁定均带防御席，配装监听先解析角色，单目标转化已将作用席传到授权与扣次。

新增 [Scope](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentScope9.cpp#L6) 使用 8840 固定种子、9999 自然判定、自带主动摸 1、每回合 1、整局不限、OnActivate。逐局只改目标规则和目标印，结果见[独立报告](../../../AutomationReports/R9Scope/index.json)。

| 输入与对照 | 预期 | 实测 |
| --- | --- | --- |
| Self，席 0 自装 Target 限次 −1，传 0 已拒绝，再传 INDEX_NONE | 同样不得发动 | 返回真，手牌 4 → 5，回合计次、技能流、自然分母均 0 → 1 |
| None，席 1 装 Target +1，先无目标合法自摸，再填席 1 | 无目标不能借用他席额度 | 再次成功，席 0 手牌 5 → 6，计次、技能流、自然分母均 1 → 2 |
| 同一主动实例另登记 GroupCardTrigger，先自摸，再对唯一席 1 打实体烽火，席 1 有 Target +1 | 按本轮单一明确目标口径应再判一次 | 技能流停在 1。此项为作用域口径差异，前两例已独立构成阻断 |

[公开契约](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L89)要求自身传发动席。[主动入口](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L190)和[定义求值](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L182)先把原始席位交给修正解析，空席只排除部分 Other，None 也接受多填席位。之后受益席回到本人，额度却保留了错误作用域。[群攻预检](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L135)取唯一目标，[概率收集](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L776)固定传空席，判定上下文也未设置防御席。

**复验条件**　先按动作和规则确定合法目标，再统一供预检、修正、锁定与扣次使用。Self 漏填按契约拒绝或等价归一，None 不得从多填席位获益。保留事件监听的参与席与受益席分离。明确按张群攻单目标和多目标的依据，原牌与仿用同口径。固化上述反例，比较费用、牌区、计次、三流、分母、请求和后续合法动作。

### P1 · M5-R8-10 · OPEN｜自然成功已延后，强制成功仍提前写最终状态

[Wait](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentReview8.cpp#L122) 和 [DeferredWindow](../../../Source/HeroKillTests/Private/HeroKillM5R9SettlementTest.cpp#L104) 通过。自然成功挂起、非法重试、嵌套、失效重选、部分执行、终局释放和恢复只结一次均有证据。部分死亡由测试钩子注入。

[Forced](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentScope9.cpp#L45) 沿用 Wait，仅在确认前注入成功。真实 LoadoutEffectTargetSelect 尚未提交时，bEffectFinalized 和 bEffectApplied 均已为真，选自己后才摸 1。[概率层](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L330)先处理强制分支，绕过延后标志。[配装窗](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L464)因记录已结清而不保存键。问题限测试注入，未见自然分母被污染。按 [28C-11 实施第 4 条及 11.10～11](../../../PlanDocs/HK-CORE-006/Steps/28C-11.md#L31)，强制注入也须区分判定成功和实际生效，属于明确验收项。现有 [117](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L168) 就使用该入口，锁级结论保留。

**复验条件**　强制注入计数与效果结清分开，成功且需等待的记录跟随同一续体。[结清函数](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L374)当前写自然路径，须保留 ForcedTest 分类，不能只调整分支顺序。验挂起双假、非法重试、恢复生效、中止未生效、重放，强制只计一次，自然分母及随机流不增，合法扣次不重扣。

### 本轮核销

- **M5-R7-09 · RESOLVED**　[公共策略](../../../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp#L53)与[攻心提交](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L753)共用四花色判定。原 Suit 通过。[常驻用例](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L168)拒绝 0、5、255 和放弃，保留序号、牌、血量、预算、计次和三流，未发 S14/S15，同序号合法提交。155/157/161 沿用 32D 已批准时序变化。
- **M5-R1-01 · RESOLVED**　[123 原例](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L295)与[同一被动](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L270)等价。装印后按实例与世代预检阶段出口，空栈拒绝无写入，正常结束出牌时栈内隔离，后续可选技漏付再足付，无加费对照判一次。[127](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp#L874)取消等价，调用方丢弃只读草稿，重建同一底牌后换印重验，编号、栈、请求与三流无残留。同一武器支付失距被拒，卸减距印后真实弃武器并命中。
- [五窗](../../../Source/HeroKillTests/Private/HeroKillM5R9SettlementTest.cpp#L179)分别走 A02/M06 实杀、H08/L01 伤害、J07 判定，各验事实和来源、确认前卸印、漏付同序号重试、实付、重装后按锁定量摸 1、一次计次与继续推进。[11.06～09](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L535)末马入弃堆、弓零判，反死和存活均非终局，伤之卸分别 0/1 判，核武器去向。非杀和自伤保留隔离证据。烽火、万箭均用另一普通底牌仿用，两次无懈、无伤、独立事件与判定键、C08 一次、C07 零次，授权仅扣一次。此处只核销通用仿用链，完整奸雄归 31E。

### 独立门禁与下一步

- UE 5.4.3，HeroKillEditor Win64 Development [增量编译](../../../AutomationReports/R9Independent.build.log)退出 0。[主工程日志](../../../AutomationReports/R9Independent.log)及[本轮报告](../../../AutomationReports/Run_20261226_184004_6234ea/index.json)退出 0，483/483，警告、失败、漏跑均 0，与送审成功集逐名差集为空，174 批准名全在，含旧入口 S19B.Fuzz。StaticGuard 330 文件最长 993 行，ERROR 0 / WARN 0 / INFO 44。中文接口抽查。两项 Git 差异检查均 0，Git 提示全局 ignore 不可读，未见构建产物混入。
- 本机忽略目录 Temps/M5R8Audit 的 Core 171 文件逐字节一致，仅新增副本测试。首次筛选未匹配，不计入结果。重新收集源码后 [编译](../../../AutomationReports/R9Scope.build.log)通过，VS 2022 14.38.33145、SDK 10.0.19041.0。[最终日志](../../../AutomationReports/R9Scope.log)及[报告](../../../AutomationReports/R9Scope/index.json)共 5 项，Review8 三项全过，Review9.Scope、Forced 失败，完成码 −1、进程 255。副本和报告仅本机，未测实机或 Shipping。
- **下一位提示词**　读取 Rules、CRDocs 与 009。03、10 连续同号打回，先停工复盘并确认统一方案。解释为何上轮只修正已知目标的传递和自然成功分支，列出原契约、所有相关入口、作用域与结清职责、反例及旁路清理计划。确认后再编码，保留核销项，复跑五个探针和主工程门禁。第 10 轮写入前先完整归档第 7 轮并更新索引。停在 M5，不启动 M6。

---

## 第 8 轮｜Step M5 · 2026-12-26 · Reviewer · L2 · REJECTED

**P0 0 项，P1 4 项 OPEN，P2 0 项。停在 M5。** 审核 `codex/architecture-eval` 上 `7172b16` 之后的 `06d85fe`、`34ed5b1` 和第三批工作树，含未跟踪的 HKBattleFlowContexts.h 与 HeroKillM5R8SpecialAndParityTest.cpp。主工程 480/480，另在同源副本复现 3 个运行期错误。第 4 项为关键验收证据缺口。02、04～08、M2-D03 维持 RESOLVED。

### P1 · 阻断与复验条件

**M5-R1-03 · OPEN｜按目标生效的额度在收集时丢失。** [Quota](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentReview8.cpp#L52) 复用 Cross，席 0 主动技每回合 1、整局不限，原实例同世代登记杀之贪，席 1 装 Target 作用域 LimitPerTurn +1。先主动自摸扣 1，再实杀席 1。解析该目标的限次为 2，实际技能流和回合计次均停在 1，手牌 4，预期分别 2、2、5。固定额度 Cross、Hold 和批内 OnSuccess 竞争已通过。

[来源收集](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L315) 在无目标上下文下先标失活，357～364 才携带 DefenderSeat 锁定，失活项已被跳过。[窗口重验](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L118) 也在解析事件角色前按空目标查限次，[转化授权](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L266) 的检查和扣次同样没有目标。后两处属静态横查，未断言都已复现。收集、预检、锁定及提交须共享同一机会的目标与有效定义。补目标 +1、减零、无印、非目标和换卸对照，逐笔核对三流、计次、漏斗及挂起恢复。

**M5-R8-10 · OPEN｜配装技尚在选目标，已被统计为实际生效。** [Wait](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentReview8.cpp#L122) 以 9999 自然成功进入 LoadoutEffectTargetSelect，尚未选择，bEffectFinalized、bEffectApplied 已同时为真，选自己后才摸 1。违反 [11.10～11 及实施第 4 条](../../../PlanDocs/HK-CORE-006/Steps/28C-11.md#L31)。[配装判定](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L435) 未启用延后结清，[判定层](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L344) 在建队前就写生效，[恢复](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L626) 只执行队列。将判定键随续体保留，判定成功与实际生效分开，按真实结果只结清一次。覆盖非法重试、正常恢复、嵌套、目标失效和中止，核对挂起中状态及最终漏斗，不能重抽或重扣。

**M5-R7-09 · OPEN｜攻心接受非法花色并直接结伤。** [Suit](../../../Temps/M5R8Audit/Source/HeroKillTests/Private/HeroKillIndependentSuit8.cpp#L168) 在合法目标的真实请求上传入枚举值 255，提交返回真，原序号不可重试，体力 4 → 3。[猜测提交](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L753) 仅排除 None。应在清请求前限定四种实体花色。验 None 与越界值均不发 S14/S15、不移牌、不改变血量、计次或三流，原序号可提交合法猜测。合法分支及舍身已修复，勿回退旧时序。

**M5-R1-01 · OPEN｜若干替代输入仍不足以核销原断言。** 同席互斥、四角色及 117 锁级已修复。下列为证据不足，未据此认定所有对应功能失效。

- [123 原例](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L295) 装印后直接触发同一被动技。[新例](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L249) 另造固定费用主动技 DirectMand，285 行调用时还未装 SEAL_MAND_ADD，293 行才装。须用同一正式来源证明空栈拒绝与栈内隔离，核对费用、计次、随机和后续。
- [127 原例](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L534) 有明确取消。[新例](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp#L880) 只读预览后直接换印。903 拒绝以武器支付，909 却改回手牌且射程 2 武器仍在。补同一底牌取消后重试及同一武器支付的正反对照，核实错误原因和三流。若取消由调用方丢弃只读意图实现，给出调用链及零残留等价证据。
- [五窗](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L651) 只为判定窗卸印，伤后与濒死合计确认数 ≥2，无法分别证明各窗，目标与移牌窗未在此段执行。补索引或实测各适用窗的来源、费用、换卸及恢复。装备重装换代和不适用诊断保留。
- [11.09](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L556) 两次从手牌取实体 CARD_SAVAGE，未走仿用，也无万箭。[原隔离测试](../../../Source/HeroKillTests/Private/HeroKillS28C11ProbabilityTest.cpp#L322) 仅改机会键。补两种群攻全抵消和合法仿用来源、独立事件与判定。11.01～05 保留判定层与红盾、两杀多目标、满血空装实战。11.06～08 的 C514～554 以真人席 0 被反死触发终局，零次不能区分终局截断和同窗重验。补非终局死亡与存活有装备对照，验实际马匹、来源生死及后继，非杀、自伤保留隔离证据。11.10～11 见 10，11.12 等价换槽及零分母保留。

### 按原断言复核

对照 [009 证据一至四](../../../PlanDocs/HK-CORE-009/PROPOSAL.md#L40)、[007 台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md#L122)及第 7 轮原例索引。等价仅指表内范围。下表 A、B、C 分别指 [第一批](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp)、[第二批](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch2WindowAndLoadoutTest.cpp)、[第三批](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp)，L、S 为本轮改过的 [配装](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp)与[结算](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp)。

| 台账 | 裁定 | 对照与边界 |
| --- | --- | --- |
| 115、116 | 等价 | L 槽位拒绝与 B 冲突槽回指、B257 三策略实例数及卸另一槽后原计次保留。 |
| 117、118 | 锁级与锚点等价 | L139～195 恢复真实选目标，非法目标后仍可降级并按 3 级、6000 摸 2，另槽摸 1。L 替换及 B78 起覆盖跨席错锚、封锁、耗尽和后继。自然判定挂起统计另列。 |
| 119、120、121 | 原例等价 | 沿用 L 指定槽隔离、六修正换槽与目标 1/0/无目标阈值。121 的概率修正不能推及目标席限次。 |
| 122、126 | 等价 | S 追加轨迹补 SUB_LOW_DRAW、预算 2/2 与故障来源，OnRecover 子窗恢复后父追加一次、原父归属和清栈。沿用批准的 Faulted + BudgetExceeded。 |
| 123 | 未完成 | S247～310 原定义零底牌、栈内隔离和可选费用重试有效。空栈拒绝仍替换了来源，见 01。 |
| 124、125 | 等价 | S 换槽、条件、费用及追加顺序保留。A495 起复用原五例实杀，余血 3/2/4/3/0，技能流及自然分母 3/3/2/3/2，手牌、三来源计次及减伤追加一致。 |
| 127 | 数值消费等价，取消证据未完成 | A 查 Self 压零与卸印恢复、未读参数。A874～915 同一转化杀无印、+1、抵消的预检结果正确。取消及支付对照见 01。 |
| 128、129、130 | 等价 | 保留 S 非法追加预检、H02/A14 强制加费隔离及实杀对照。B293 起限次减零、免付、摸零、错时点无追加、仅扣一次。 |
| 155 | 已批准变化，合法交互等价 | 按 32D 目标先猜、盲抽发动者、猜错独立伤 1。C129 起及 S28C10 验救回交牌、非终局死退、终局停派，目录归属已更正。拼点揭示和五谷公开投影已接入。非法猜测见 09。 |

**跨步与延期项。** 144～147、149～154 的轮转、转移、判定、濒死及父帧恢复，160、163、164、167、173 的响应与花色，166、168～172、174 的空手、支付和来源分类，沿用第 7 轮已验分段。五窗新增证据不足部分见 01。157、159、161、162、165 的拼点公开、攻心分类及舍身重试、跨回收、双空按 C 与 10.10～12 复核。C295～386 在真实选择中拒绝越界、缺量、阵亡席及放弃，三流与序号不变，同序号交 [1,2]，M11/M12/M06 各 2，S17 一次，无假 M07，嵌套可恢复。舍身 N1 达标。B4 借刀双局及合法组合 Legal 保留原核销范围。

**M2-D04 运行期按 009 指定范围核销。** 131/132 沿用 M2 开局、静态失效与冲突证据，B 补槽位错误及 Global 缺源 1 条 TargetSkillMissing、补主印 0 条。142 的 4900 证据在 L408～446，双/三席均有锁定日志、阶段与技能各摸 1，另有换级和卸印。旧例也强制成功，改挂 OnPhaseStart 只证明该阈值和收益，未证明自然分布。125 五例通过。D04 整项仍保留持久化至 M6，D05 归 Step 39。

### 独立门禁与交接

- 本机 UE 5.4.3，HeroKillEditor Win64 Development [增量检查](../../../AutomationReports/M5R8Review.build.log) 已是最新，退出 0。[全量日志](../../../AutomationReports/M5R8Review.log)与[报告](../../../AutomationReports/Run_20261226_132723_4a1f84/index.json) 退出 0，480/480，无警告、失败或漏跑，与送审成功集逐名差集为空，174 原名全在，含 S19B.Fuzz。旧入口通过不替代新核等价。
- 独立副本 Core 170 个文件逐字节一致，仅加测试。VS 2022 14.38.33145、SDK 10.0.19041.0 [编译](../../../AutomationReports/M5R8Audit.build.log)通过。StartsWith:HeroKill.Review8 [日志](../../../AutomationReports/M5R8Audit.log)及[报告](../../../AutomationReports/M5R8Audit/index.json) 3 项均失败，完成码 −1、进程 255。副本与报告仅本机保留。另查[执行者副本报告](../../../AutomationReports/M5_R8_Probe/index.json) 实为 12/14，仅 Choice、Numeric 失败，未收录 Guess、Assign，不以该报告证明后两项。
- StaticGuard 通过，328 文件最长 993 行，ERROR 0 / WARN 0 / INFO 44。公开注释抽查。两项 git diff 检查及相对 7172b16 的 Source 空白检查通过，Git 提示全局 ignore 不可读，未见构建产物混入。第 5 轮归档及索引在位，保留第 6～8 轮。未测正式英雄、实机和 Shipping。
- **下一位提示词**　读取项目规则、CRDocs 和 009 定稿。按第 8 轮 01、03、09、10 先复盘同号连续退回原因，列原契约、上次失效原因、受影响入口、统一修法、反例与旁路清理安排，确认后再编码。保留通过项，逐项复跑独立反例及主工程门禁。第 9 轮写入前完整归档第 6 轮并更新索引。停在 M5，不启动 M6。

---

## 第 7 轮｜Step M5 · 2026-12-26 · Reviewer · L2 · REJECTED

**P0 0 项，P1 3 项 OPEN，P2 0 项。M2-D04 运行期未核销，停在 M5。** 复核 `codex/architecture-eval@7172b16`。对照 [Rules 第九条](../../../.claude/Rules.md)、[正式计划](../../../.claude/Plan.md#L120)、[007 逐名表](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md#L122)、[008 补充](../../../PlanDocs/HK-CORE-008/SUPPLEMENT.md)、[009 第 2 轮证据一至四](../../../PlanDocs/HK-CORE-009/PROPOSAL.md#L40)和 [N1/N2](../../../PlanDocs/HK-CORE-009/REVIEW.md#遗漏)。按原例确定输入、时点和期望，再查装配、派发、提交、恢复及可见结果。M5 源码差异 `46d58fb..4eb48ad` 共 60 文件，+11631/−676。此后两提交对 Source 无差异。

### P1 · 实际缺陷与统一整改

**M5-R1-01 · OPEN｜正式配装的事件角色、目标规则和入口互斥没有贯通。**

1. **125 五例全部实测不等价。** [批准夹具及五组预期](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L21)直接调用 MakeFourQuadrantRequest，经 MakeConfig → TryStart → 推进出牌 → 实体杀 → 放弃闪及救援。[Five](../../../Temps/M5R7Independent/Source/HeroKillTests/Private/HeroKillIndependentR7.cpp#L142) 逐例检查三个来源、血量、手牌、技能流、漏斗、追加。下表为期望 → 实测。攻方主印各扣一次，防方自带技回合及整局均应扣 1，实测全 0。应有的两次防方追加减伤均未执行。伤后技三次应发动均未计次。死亡例确实死亡，仍漏掉死前防御判定。

| 原场景 | 防方余血 | 攻方结算后手牌 | 技能流次数及自然分母 |
| --- | --- | --- | --- |
| 均失败 | 3 → 3 | 6 → 5 | 3 → 1 |
| 仅攻成 | 2 → 2 | 6 → 5 | 3 → 1 |
| 仅防成 | 4 → 3 | 5 → 5 | 2 → 1 |
| 均成功 | 3 → 2 | 6 → 5 | 3 → 1 |
| 目标 2 血阵亡 | 0 → 0 | 5 → 5 | 2 → 1 |

   [伤前事实](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L553)已区分 Actor 和 FinalDamaged。可 [装配关系](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L26)对 H02 默认只订阅 Actor，防方 Self 不入选。H08 的事件目标取最终受伤者，[目标校验](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L149)却要求 Self 等于该目标，攻方伤后自摸被过滤。[效果席](../../../Source/HeroKillCore/Public/Kernel/HKLoadoutAssembly.h#L70)也复用了它。R7 补发 H02/A14 能修复 130，不能证明双方均入窗。应分开建模监听者、事件参与席、辅印作用域与效果受益席，统一供候选、确认、费用后重验、效果和诊断使用。横查 H09 受伤后取原来源、A14、转伤、无来源、自伤、死亡和零伤。保留 121 的 Target 印按事件目标生效。

2. **127 两个消费点均失效。** [原例](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L445)同定义、同底牌、同防御马和目标。[Numeric](../../../Temps/M5R7Independent/Source/HeroKillTests/Private/HeroKillIndependentR7.cpp#L34) 无印与 +1−1 均报超距，单 +1 装入成功却在 [ValidateLoadoutConvert](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L245) 报不支持，合法意图和取消不可达，转化次数仍 0。Self 摸牌技已解析 −1，却受理并摸牌 6 → 7、计次 0 → 1。[求值](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L732)未传到 [主动入口](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L187) 和 [用牌预检](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L623)。卸印恢复、Distance/Damage 不适用诊断和原值 1 通过。应共用支付后视图计算目标上限、距离与授权，覆盖转化主动、响应、借刀和追杀。保留取消、拒绝不扣牌、不扣次、不抽样和可再提交的断言。只删除拒绝判断仍不够。

3. **117 真实挂起缺失，118 失效诊断不完整。** [旧例](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L385)要求确认后先选目标。副本 Choice 恢复 RequireTargetChoice 后，降级前手牌已从 4 变 6，请求已切至下一技能。Kernel 无此参数的处理，[效果队列](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L401)直接执行。须在效果前挂起，保存实例、世代、等级 3、6000 和费用许可，降级后恢复只摸 2。118 换掉原主印时，[确认分支](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L616)只标 Invalidated 后返回，未记录[原例要求的具体失效原因](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp#L160)。同名异槽、异席不能补位。出队和恢复应同查锚点，区分离位、封锁和耗尽。

4. **正式席可再手工绑定。** [开局](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L54)排斥并存，[运行期](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L240)无反向门禁。[Mix](../../../Temps/M5R7Independent/Source/HeroKillTests/Private/HeroKillIndependentR7.cpp#L123) 在 SeatLoadouts 席有真实确认时再绑精准，返回成功，注册实例 1 → 2，技能流未动，原问仍可提交。已证混用，未据此认定双结算。应在任何写入前按席统一排斥两套配置，验旧槽、世代、计次、请求和同窗后续不变。换卸只走 TrySetSeatLoadoutSlot(s)。

**M5-R1-03 · OPEN｜N2 同实例跨入口可达，最后一次额度仍可超用。**

- [Cross](../../../Temps/M5R7Independent/Source/HeroKillTests/Private/HeroKillIndependentR7.cpp#L5) 用正式装配接口的自带主动摸牌技，回合和整局上限均 1。以同席、同名、同实例、同世代经 TryRegisterCombatProbSource 加入杀之贪。先发动，再同回合实杀。OnActivate 在 9999 自然成功和 1 自然失败两局均已用尽，随后仍多摸 1。回合/整局计次、技能流、自然分母均 **1 → 2**。失败局合法首次抽样和扣次保留，错在第二次。
- 对照通过。OnSuccess 首发自然失败不扣次，贪可使用最后一次，共两次抽样、一次计次。先贪后主动被拒。满血吸血跳过无额外消耗。[Hold](../../../Temps/M5R7Independent/Source/HeroKillTests/Private/HeroKillIndependentR7.cpp#L302) 先放弃配装确认，计次和流均 0，同实例吸血在贪的 M06 挂起时已扣 1，恢复后 3 → 4 血，不重扣，两来源共两抽、分母 2。R6.SharedBatchQuota 及 R7.PerOpportunityQuotaLock 共享/独立、自然与强制失败通过，保留这一修复。
- [装配注册](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L235)有意保持静态上限 0。[配装](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L27)读有效定义及重置时点，[显式登记](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L84)、[收集及锁定](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L252)读取静态上限与手工印快照。R7 逐机会锁定顺序正确，却可能锁在“无限制”的口径上。四路共用批次见 SealsAndProb:461/513/631/844。还须横查 CardIO:266/292 的转化授权和 Windows:393/619 的恢复，不能由上述实测推断这些入口都已超扣。
- 先确定同实例可用通道。禁止则登记前原子拒绝并证原路径不变。允许则按实例、世代和当前有效定义统一计算剩余额度，区分无限与减零、回合与整局、按发动、按成功和抽样前锁定。提交产生一次许可，恢复只核许可及仍有效的条件。保留上述正反顺序、同批竞争、跳过、放弃、换卸、独立来源和挂起，逐笔对账。

**M5-R7-09 · OPEN｜特殊交互缺少批准的选择、揭示和归属链。** 新问题限定在交互业务语义及可见结果。此前私密窗口遮蔽和花色派生的核销保留。

- **攻心**。[S14/S15](../../../PlanDocs/HK-CORE-006/CATALOG.md#L236)、[32D-10～13](../../../PlanDocs/HK-CORE-005/Steps/32D.md#L52)优先。旧 157/161 先冻目标牌属已批准变化，猜错伤 1 仍有效。[实际入口](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L105)要求目标有手牌，取目标首牌，375～401 先入结算区再问发动者，465～495 猜中才受独立伤 1，猜错退目标，220～238 非终局死亡弃置。[10.11](../../../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp#L592)反向断言猜中致死并弃牌。Guess 实测猜测席 0，应为 1，S14/S15 各 0。须目标先猜锁 S14，再盲抽发动者手牌暂存并揭示 S15。同牌仅改猜测，猜对无伤，猜错独立伤 1，杀伤限定印零判。暂存不可自救、弃取或当致伤底牌。救回或存活交目标，非终局死亡退发动者，终局不续派。逐席验猜前不可见、揭示一次和实体守恒。
- **舍身 N1**。[原重试](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L360)、[跨回收](../../../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L357)、[耗尽](../../../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L282)。[入口](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L142)要求预填接收席，407～426 直接循环 CommitDrawCards，未检查返回值，嵌套入口 HKWindowListenerExecution:248 也预填同一席。Assign 实测无选择，S16/S17 各 0。Prefill 实测剩一张跨回收两席各得 1，双堆空无故障、不挂起，均守恒，仅证直分。应按实得实体和合法接收者开 S16，非法 [1,7] 后保留同序号再交 [1,2]，拒绝前后费用、计次、三流、暂存和请求一致。按实际去处每批 S17 一次，派发获得事实，无中转和假空手，保留流失分类和零张退出。
- [目录](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L234) S14～17 均标 32E，仅见登记。按采纳映射分别更正为 32D、32I。统一外部与监听嵌套的交互帧、令牌校验、移牌返回值和子树恢复，先存游标再派窗，逐观察者输出授权内容。正式英雄留原步骤。

### 逐项反查与证据边界

原测试入口为 [S24](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp)、[S25 运行门禁](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp)、[S25 跨来源](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp)、[S28B](../../../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp#L423)。下表 L、S 分别指 [R7 配装](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp)和 [R7 结算](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp)的行号。等价只覆盖所列断言。副本通过项可复用，仍需纳入常驻测试。

| 首验 | 裁定 | 反查结果 |
| --- | --- | --- |
| 115 | 未完成 | L75～120 孤儿、五类拒绝、原槽不变、换级阈值/来源、卸印通过。旧 105 的互斥回指未保留，HKLoadoutAssembly:153～176 把 SlotIssues 压成首条原因文本。保留冲突槽身份并核预览。 |
| 116 | 等价 | Duplicate 复跑 Reject/Merge/Independent 双主双辅、1/1/2 实例与修正，真实确认计次后卸另一槽，原实例仍在且次数 1。 |
| 117 | 未完成 | L129～176 确认前升级、两槽独立及降级后历史记录通过。Choice 证实缺确认后效果前选择。 |
| 118 | 未完成 | L178～199 其他主槽与异席同名、替换原槽后旧确认带费提交零消耗通过。缺独立出队、错席锚点和明确原因。 |
| 119 | 等价 | L201～264 自带/异槽/指定槽命中隔离，卸辅保真实计次，卸指定槽恢复孤儿。 |
| 120 | 等价 | L321～363 六修正、1000/250、4500 及换槽流水一致。Modifiers 补验两个 S24_PROB 确有 4500/5500，未回退 9000。 |
| 121 | 等价 | L266～319 目标 1/0/空的诊断、锁定键与 5000/4000/3000 一致。原例强制失败，等价范围只到确认判定。 |
| 122 | 未完成，证据不足 | S453～485 预算 3/2、先回血、次项缺一不摸及 BudgetExceeded 通过。未断言第二项 SUB_LOW_DRAW 身份、完整预算快照，见原 417～434。 |
| 123 | 未完成，证据不足 | S223～290 零底牌、旧单牌拒绝、两牌费用重试通过。CARD_DEMO_DRAW_TWO 另填 DrawCount=1，须证明与原定义驱动等价。原 296 直接强制触发被拒，S275 实为阶段栈内跳过，R3.01 为另一主动入口。 |
| 124 | 等价 | S293～451 条件替换、净费、限次、9000、追加次序、三流、统计和日志逐行一致，Merge/Independent 分开验证。 |
| 125 | 未完成 | Five 五组实测见 01。R2 多目标和死亡、R5 手填绑定不能替代。 |
| 126 | 未完成，证据不足 | S487～536 真 OnRecover 子窗等待、D05 原父号、事件先后、恢复后清栈和预算缺一通过。补原 828～862 父生效轨迹只消费一次及故障时预算快照。允许 Faulted + BudgetExceeded。 |
| 127 | 未完成 | Numeric 两个独立消费点见 01。普通杀扩距仍保留。 |
| 128 | 等价 | S120～220 缺色、未实现处理器、参数错型、转化追加、确认前换入坏印均拒绝或隔离。只核预检。 |
| 129 | 等价 | Edges 复用原 580～654，限次减零按用尽拒绝，换印零费提交、摸零、错时点不追加、仅计一次。R5.01 多牌非法再合法继续通过。 |
| 130 | 等价 | S28～117 实杀 H02/A14，强制加费零次零流、只耗杀、未闪扣 1、全闪无额外收益，含无费、部分闪、免杀及非杀对照。 |
| 155 | 未完成 | 封存遮蔽、接收席暗牌、装备判定区与直分有效。原 484～495 的真实提交和猜测席不可由预填替代，另见 09。 |

**跨步复验，不重复记名。** 结合 [M4 对照](../../M4_MIGRATION_53.md)、[R2](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp)、[R3](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp)、[R4](../../../Source/HeroKillTests/Private/HeroKillM5R4VerificationTest.cpp)、[R5](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp)及 [R6](../../../Source/HeroKillTests/Private/HeroKillM5R6VerificationTest.cpp)。以下沿用既有裁定的部分限已验主体，未逐项重建全部 174 项。

- 144、145 轮转、七席来源与死亡，146、150、151、153 目标重算、转移及父恢复，147、149、152 判定、封锁及延时，154 濒死嵌套与终局，保留 M4 主体及 R2.08/09、R4.04 等价证据。五窗沿 [Windows](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L52) 候选、确认、费用后复验反查。目标和伤害有 01 反证，移牌有 M06 挂起封锁与同窗后继，判定和濒死有专窗与 L09 终局对照。缺少正式配装在各适用窗与手工监听同条件、同费用、换卸后恢复的完整对照，不能整体核销。
- 157 未完成，原 322 揭示两张实体、360～378 分配重试、381 起猜错伤害及 423 五谷逐席。159 拼点揭示前脱敏及濒死顺序保留，揭示后 [日志](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L344)仅点数和胜者，[观察者投影](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L192)未提供两张揭示实体。161 独立伤害类别存在，触发分支相反。R5:283 读取 GetActiveHarvestPool 可证亮牌池存在，缺各席投影等价证据。162 终局诀别保留，舍身跨回收与原序号重试未完成。165 预填零张无故障等价，真实选择路径未完成。
- 160、163、164、167、173 的统一响应、转化花色、防具机会与原生分类沿用 08/10、008 及 R2.04/06、R3.04、R4.03 的适用证据。166、168～172、174 的空手、支付体力、妙计、仿用记录、延时及无懈来源，保留 M4 与 M5 移牌、授权和支付已验段。未定位全部原定义经正式配装触发的同条件断言，联动部分证据不足，不推定功能全部缺失。
- [008](../../../PlanDocs/HK-CORE-008/PROPOSAL.md) B3 非终局死亡专属与终局停止、B6 自动装备注册及换代、B7/8 拼点 S12/S13 与逐席 M06/M07 及嵌套、B9 零/单/多底牌、B10 有效依赖/缺席/反序/环的已验分支保留。B10 部分为排序器级。B4 无懈双局及副本 Collateral 通过，沿用 [008 Mode 9/11](../../../Source/HeroKillTests/Private/HeroKill008Test.cpp#L320) 只换暗杀，有杀放弃与无杀均等待，旁观席 2 的应答席、种类、序号、可见日志及实际请求号一致，交武器后日志一致。未测网络时延。
- 原生与主印走 RegisterGrant，独立辅印走 SealLinkage，装备走 [移牌同步](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWriteSupport.cpp#L17)与 CardIO:594，状态授权见 WindowListenerExecution:227。生死、封锁、换代与卸除已有分段证据。[MatchesModifier](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L448)要求 LoadoutSkillInstance 及贡献者。装备自动监听不证明进入正式印匹配，也无依据要求所有装备享受所有辅印。须列适用定义及不适用对照，验重装、旧世代和状态到期后候选/诊断一致。

**006 回查。** [10](../../../PlanDocs/HK-CORE-006/Steps/28C-10.md) 01～09 保留 M4 判定/无懈/决斗借刀，10 五谷结算保留、公开投影待证，11 拼点平局有效、攻心失败，12 实得直分有效、N1 未完成。[11](../../../PlanDocs/HK-CORE-006/Steps/28C-11.md) 的 [12 项测试](../../../Source/HeroKillTests/Private/HeroKillS28C11ProbabilityTest.cpp) 全过，多为 EvaluateHookBatch 隔离调用。对照 [四个战斗入口](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L415)分别判定如下。

| 行 | 证据与边界 |
| --- | --- |
| 01～03 | 预览、放弃、失活、强命跳过、适色/无色的判定层有效。Legal 以精准加对方红盾实杀，强制检查精准自然成功和只抽一次。03 仍需真实精准失败再入对应盾对照。 |
| 04～05 | 两杀多目标贪、强化去重和满血/空装过滤有隔离证据。R2.03、R3.02、R6.03 支持实战分支，未以同一正式局完整复现两杀各伤两人。 |
| 06～08 | 伤后阶段 1～4 按卸、弓、仇、卸分批重收集。末马、反死、非杀及自伤有条件测试。手改上下文不证明实际拆马或反死后同窗后继，完整路径证据不足。 |
| 09 | 群攻按张、仿用新键有判定及 R3.02 组别对照。原牌全抵消与仿用连续实战证据不足。 |
| 10～12 | 自然/强制、目标丢失、延后结清、重放和换槽零分母的隔离断言有效，R4～R7 补挂起、独立实例、换槽和失败。跨入口分母有 03 反证。另查 LoadoutFlow:341～368 在效果前即按默认成功计生效，须对照实际失效分支，未实证误记。 |

**D04 运行期未完成。** [131/132](../../../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp#L139) 组合、孤儿、MissingSeal、InvalidLevel、冲突回指及 [M2 注册](../../../Source/HeroKillTests/Private/HeroKillM2MigrationRegressionTest.cpp#L321)保留，不重复要求持久化。142 对照 [S27](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L84) 和 L367～462。正式五星十级双/三席，同一次确认阈值 4900、修正日志、推进到出牌合计 +2，定义为技能和阶段各 1。换级、卸印回 1000、演示双槽与不消费诊断通过。改挂 OnPhaseStart 且强制成功，不证明自然分布或原时点完全等价。Global 副本无来源 1 条、补 MSEAL_B 后 0 条。运行期为 TargetSkillMissing，旧 155 行的 GlobalSourceContextRequired 限单将预览，不误报运行期缺陷。125 失败，D04 不得转给 M6 补运行期。

### 门禁、复盘和交接

- UE 5.4.3，`D:/Ga/UEEngine/UnrealEngine-5.4.3-release/Engine`，VS 2022 14.38.33145、SDK 10.0.19041.0。Build.bat HeroKillEditor Win64 Development 两工程通过。[主工程编译](../../../AutomationReports/M5R7Independent.build.log) · [无头日志](../../../AutomationReports/M5R7Independent.log) · [报告](../../../AutomationReports/M5R7Independent/index.json)。StartsWith:HeroKill，完成和进程码 0，463/463，0 错警，与 R7 原报告逐名差集为空，174 原名缺 0，含 S19B.Fuzz。原名和 Fuzz 仍走旧入口。
- 新建忽略路径 [隔离副本](../../../Temps/M5R7Independent/Source/HeroKillTests/Private/)，仅调整副本测试。Core 167/167 SHA256 一致。[最终编译](../../../AutomationReports/M5R7IndependentAudit.build.log) · [最终日志](../../../AutomationReports/M5R7IndependentAudit.log) · [最终报告](../../../AutomationReports/M5R7IndependentAudit/index.json)。HeroKill.Audit 共 27 项，19 过 8 败，完成码 −1，日志请求退出 255。历史 11/12 唯一失败仍是 Lifecycle:746 同组双精准应拒绝，[原报告](../../../AutomationReports/M5_R7_audit/index.json)保留。新增 15 项 8 过 7 败，失败为 Choice、Five、Numeric、Mix、Cross、Guess、Assign。Legal 另跑后段，未把不可达的第二精准认作已测。仅用最终报告，早期探针把未汇总的成功数字段当实值、限定“耗尽”字样、混用 Global 预览原因，均已纠正。副本与报告只在本机，不入业务工程。
- StaticGuard.bat 退出 0，322 文件最长 993 行，ERROR 0 / WARN 0 / INFO 43。中文职责及公开接口抽查，部分公开 API 如 HKBattleFlowKernel.h:218 只写用途，参数和错误契约待补，未宣称全量注释通过。两项 git diff 检查通过，无构建产物混入，Git 提示全局 ignore 无读取权限。第 4 轮归档及根索引在位，活动区第 7、6、5 轮。02、04～08、M2-D03 维持 RESOLVED。当前 L2 门禁未过。
- **停工复盘。** 01/03 已连续同号打回。前轮修了发布时点、批内顺序和个别预检，仍以独立手填绑定或直接运行概率层证明装配行为，混用了“谁监听、谁是事件目标、谁受益”，同一来源又存在两套额度依据。交互测试沿实现改预期，提前返回掩盖后段。先确认上述三条统一修法再编码。每条先打通原输入到可见结果，补负例、费用/次数/三流/预算/请求与残留守恒和同窗后继，再横向铺开。旧内核及批准测试保留至 M6 等价切流。手工夹具和预填交互只作隔离对照，正式入口不得回落绕行，替代测试待新链等价后清理。
- **下一位提示词**　读取 Rules、CRDocs 和 HK-CORE-009 第 2 轮。按 R7 的 01、03、09 先提交同因诊断、统一整改设计与原断言对照供确认，确认前不改业务代码。第 8 轮写入前完整归档第 5 轮并更新索引。保持 M5，不启动 M6。

> 第 6 轮及更早记录见 [第 6 轮归档](../../archive/2026-12-25_StepM5_第6轮整改与独立复审审核/INDEX.md) 和 [总索引](../../archive/INDEX.md)。
