# 源码核对与 005 验收迁移

[索引](README.md) · [目录](CATALOG.md) · [对象反查](MAPPING.md) · [005 原页](../../HK-CORE-005/Steps/28C.md)

## 静态核对范围

2026-12-22，HEAD 为 e9f2c18。以下链接按当前工作树定位，包含尚未通过的 29 改动。此处判断入口与缺口，不报告运行结果。开工时以批准版本重查符号。对照 [28B 审核记录](../../../CRDocs/archive/2026-12-21_Step28B_第7至9轮整改与终审通过审核/INDEX.md) 和 [29 阻断记录](../../../CRDocs/STATUS.md)。

| 代码证据 | 发现与行动 |
| --- | --- |
| [定义](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillDefinition.h#L149) · [解析](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L273) · [演示](../../../Content/GameData/Skills/demo_skills.json) · [候选](../../../Content/GameData/Skills/official_skills.json) | ListenTiming 是单个字符串，配置可缺省。02 建明确适配，03 转为按处理项登记的一个或多个类型化订阅，保留无监听的主动、属性和装备定义 |
| [SkillCombatHooks.TryTriggerTiming](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillCombatHooks.cpp#L26) · [SkillChain.TryTriggerNestedTiming](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L81) · [SkillChain.MakeDedupKey](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L12) | 两处按名筛选。复用现有事件、稳定实例、效果序和单位键，补事实及窗口区分。同一时点禁止旧入口与新入口各发一次 |
| [SkillDamageAndPhaseHooks.TryDispatchPostDamage](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp#L12) · [SkillEffects.ExecuteSingleEffect](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L459) | 现有伤后路径按来源和目标匹配，效果对手推导也依赖时机。09 为旁观者单列关系，不能把旁观席强填为受击者 |
| [SkillRegistry.TryRegisterWithPolicy](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L177) · [SkillRegistry.UnregisterEquipment](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L142) · [SealRuntime.ResolveEffectiveSkillDefinition](../../../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp#L72) · [SkillUsageAndDisable.TryEnable](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillUsageAndDisable.cpp#L52) | 复用锚点、合并与有效定义。03 核主印的实际持有者、独立辅印、临时状态和撤销，不能只遍历装备技能 |
| [SkillRecheckAndQueue.TryPrepareExecute](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRecheckAndQueue.cpp#L480) · [SkillExecutor.AdvanceTriggerQueue](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L377) · [SkillChain.MarkExecutedDedup](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L56) | 04 核对入队、跳过、去重写入时机。候选扫描不得消耗机会，支付取消与单项放弃分开 |
| [EventStack.CheckEventBudget](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L263) · [EventStack.TrySuspendForDecision](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L391) · [EventResumeRouter.ResumeTopFrame](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L20) · [ObserverView.Build](../../../Source/HeroKillCore/Private/Events/HeroKillObserverView.cpp#L10) | 已有栈、预算和视图。05 验证跨多次等待的累计消耗，禁止每次收到应答另开根，核对隐藏数据 |
| [CardZoneManager.MoveCards](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L195) · [CardZoneManager.DiscardCards](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L665) · [EquipmentPlay.MoveCardsWithEquipment](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L137) · [EquipmentPlay.TryReplace](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L199) · [HandEmptyFacts.Dispatch](../../../Source/HeroKillCore/Private/Decks/HeroKillHandEmptyFacts.cpp#L73) | 现有专门空手逻辑按 EFF_HAND_EMPTY_DRAW 摸牌。06 统一采集，迁走直调，验证没有绕过装备入口的漏发和双发 |
| [Battle.TryStart](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L31) · [CardZoneManager.DealOpeningHands](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L611) · [DrawRecycle.DrawCards](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L65) · [DrawRecycle.DrawCardsToSettlement](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L193) · [TurnFlow.TryAdvancePhase](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L255) | 初始化注册和发牌、直接摸、窗口摸、直分都须核对。07 处理开局可见边界和跨回收的一次业务请求 |
| [UnifiedResponse.Normalize](../../../Source/HeroKillCore/Private/Events/HeroKillUnifiedResponse.cpp#L8) · [VirtualCardConvert.ValidateResponsePrecheck](../../../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L338) · [StrikePlay.ContinueAfterResponse](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L707) | 06 保留逻辑用途和实体底牌，08 区分攻击、响应、连续闪与免杀，不提前引进正式武器 |
| [DamagePlay.Apply](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L312) · [DamagePlay.TrySelfLossThenSkillDamage](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L514) · [DamagePlay.TrySettleDeathOutcome](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L278) · [EventStack.ApplyRecoverHp](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L601) | 09 追踪扣血、直接流失、救援、死亡和回复的真实写点，避免把原伤害收益提前到濒死前 |
| [Judgment.TryFlip](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L160) · [Judgment.ResumeInteractiveJudgment](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L496) · [DelayedPlay.ResumeDelayedCardFrame](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L313) · [TrickPlay.TryBeginMultiLayerNullify](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L567) · [SkillInteraction.ContinueAfterPindian](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillInteraction.cpp#L202) | 10 统一直达与可挂起分支，覆盖无牌、取消、改判、抵消及交互等待 |
| [ProbPipeline.TryEvaluate](../../../Source/HeroKillCore/Private/Probability/HeroKillProbPipeline.cpp#L103) · [Funnel.Record](../../../Source/HeroKillCore/Private/Probability/HeroKillFunnel.cpp#L11) · [BattleRng.GetStreamConsumedDraws](../../../Source/HeroKillCore/Private/Probability/HeroKillBattleRng.cpp#L72) | 11 核对 ConditionSkipped、PlayerDeclined、ForcedTest、NaturalFail、NaturalSuccessTargetLost 和实际生效路径。只对有效自然判定计分母 |
| [OfficialEquipment.ExecuteDragonBlade](../../../Source/HeroKillCore/Private/Effects/HeroKillOfficialEquipment.cpp#L31) · [OfficialTrickPlay.AdvanceAoeCursorOrFinish](../../../Source/HeroKillCore/Private/Effects/HeroKillOfficialTrickPlay.cpp#L138) | 这两份属于未审工作树的后续实现线索。28C 不引入，29K 和 29E 才验正式调用 |

### 旧时机兼容

| 旧值 | 接入语义 | 防重复证据 |
| --- | --- | --- |
| BeforeStrikeDamage | 命中算伤前，按处理器分 A16 防伤或 H02 修正 | 防伤挡住正常算伤，修正不改成额外伤害 |
| AfterStrikeDefended | A14 完全闪避 | 免杀、部分闪均不发 |
| AfterDealDamage / AfterTakeDamage | H08 / H09 | 共用 H07，加入 H10 后旧攻受项各自次数不变 |
| ActivePlayPhase | 原主动流程与记录上下文 | 主动技 S06、转化 C07，不能扫描自动发动 |
| 空、仅测试用名称 | 保留明确无监听定义，盘点旧测试的显式注册名 | 不开放任意字符串兜底，不删旧测试 |

同时检查 SkillRecheckAndQueue、SkillEffects 中按名分支和 SealRuntime 有效定义，不能只改 JSON 读取。候选版 [牌](../../../Content/GameData/Cards/official_cards.json)、[牌库](../../../Content/GameData/Decks/official_deck.json)、[规则](../../../Content/GameData/Rules/official_rules.json) 用于核对未来范围。旧版业务路径按批准基线实测。

## 第 2 轮补充证据

变更以 e9f2c18 对应的已审业务为核对起点。04 先用 git show 核查旧分支与测试清单，工作树新增的 AfterStrikeDefended 调用、群攻帧和相应响应路由不能作为本步前提。29 接入时按实际符号补验，不提前依赖未审文件。

| 旧入口或断言 | 第 2 轮验收落点 |
| --- | --- |
| TryTriggerTiming、TryTriggerNestedTiming、TryDispatchPostDamage | [03.10～13](Steps/28C-03.md) 三路候选，09.12 真实旁观者 |
| [S19 排序](../../../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L146) | [04.11～12](Steps/28C-04.md) 按席优先，双序逐位核对 |
| LaunchTriggerQueue 与兼容入口 | 04.13 放弃不重问，05.12～13 保留父选序与取消 |
| [S21 旧序列校验](../../../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L224) 与主效果循环 | [05.14～15、05.27](Steps/28C-05.md) 旧限制保留，新事实可在任意合法提交后暂停 |
| ResumeTopFrame 与 TrySubmitResponse | 05.16～22 旧新混栈、按帧路由、逐类重建和终局清理 |
| CheckEventBudget、同事件复用与受控子包 | 05.09～10、05.24～28 分配与实际消耗逐项对账 |

## 第 3 轮补充证据

| 核对项 | 依据及验收 |
| --- | --- |
| 复仇伤害与反击限制 | [B258～262、B267～274](../../../.claude/contexts/requirements-2026-12-18.md#L272)，[31D-10～14](../../HK-CORE-005/Steps/31D.md)、[31H-07～11](../../HK-CORE-005/Steps/31H.md)。MAPPING 复仇改 H01，H11 反查删除；反击只响应杀或决斗实际伤害，09.02 五个子案核对事实类型、救回及来源，正式英雄步再验 |
| 受控事实类型及效果入口 | [EventTypes](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h)、[ExecuteSingleEffect](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L459)、[ExecuteAppendedSealEffects](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L645)、[BattleTestAccessor 的自动化守卫先例](../../../Source/HeroKillCore/Public/Battle/HeroKillBattleTestAccessor.h#L302)。02.08 保留类型边界，05-B 接真实效果发布，05.14～15、05.26 验让出与隔离，C/D、F 复跑 |
| 数据和 Core 的拒绝点 | [SkillJson](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L431)、[SealJson](../../../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L433)、[TryStart 候选定义](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L180)、[SkillRegistry](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L103)。05.26 验正常装载、开局及注册拒绝，包括派生追加效果 |
| 停点及夹具范围 | [05-B～F](Steps/28C-05.md) 明确低层先验、统一单步复跑及混合验证。[GUIDE](GUIDE.md) 写明 06～11 的技能名代表规则行为，按 MAPPING 的正式步复验 |

## 原矩阵逐条转接

左栏为 005 原页验收行，右栏为 006 的「子步.行号」。例如旧 28C-01 指一条用牌测试，新 Step 28C-01 指一整步。原页的全部预期与分支继续有效，右栏指出主要证据，最终由 12.12 全量复验。

| 005 原行 | 原布局 | 006 验收行 |
| --- | --- | --- |
| 28C-01 | 主动使用、响应打出、仅作费用三案 | [06.01](Steps/28C-06.md) |
| 28C-02 | 一次转化两张底牌 | [06.02](Steps/28C-06.md) |
| 28C-03 | 重复底牌或非法提交 | [06.02](Steps/28C-06.md) |
| 28C-04 | 一批多持有者失去最后手牌 | [06.03](Steps/28C-06.md) |
| 28C-05 | 弃置、失去、装备替换、进入弃牌堆 | [06.01](Steps/28C-06.md)、[06.06](Steps/28C-06.md) |
| 28C-06 | 获得、摸牌、转交、判定取牌 | [06.07](Steps/28C-06.md) |
| 28C-07 | 七人局 6 发起、2 响应，远席及对侧另有监听 | [03.01](Steps/28C-03.md) |
| 28C-08 | 原生、主印、装备、状态、独立辅印分别监听 | [03.02](Steps/28C-03.md) |
| 28C-09 | 同人多项强制、可选及不同座位 | [04.02](Steps/28C-04.md)、[04.03](Steps/28C-04.md) |
| 28C-10 | 前项补足后项费用，或拆掉后项来源 | [04.05](Steps/28C-04.md)、[04.06](Steps/28C-04.md) |
| 28C-11 | 单项放弃与进入支付后取消 | [04.07](Steps/28C-04.md)、[04.08](Steps/28C-04.md) |
| 28C-12 | 一张手牌弃后无补牌 | [12.02](Steps/28C-12.md) |
| 28C-13 | 一张手牌弃后立即摸二 | [12.03](Steps/28C-12.md) |
| 28C-14 | 强运及承接后再回复 | [12.04](Steps/28C-12.md) |
| 28C-15 | 所有获得均回复，逐张与按批分局 | [12.05](Steps/28C-12.md) |
| 28C-16 | 同一弃牌有两人可取得 | [06.08](Steps/28C-06.md) |
| 28C-17 | 承接与回复下游各挂起一次 | [12.06](Steps/28C-12.md) |
| 28C-18 | 第二弃再产生可选监听 | [06.10](Steps/28C-06.md) |
| 28C-19 | 第一弃触发移走其余全部候选 | [12.08](Steps/28C-12.md) |
| 28C-20 | 摸牌堆不足并重洗 | [07.07](Steps/28C-07.md)、[12.07](Steps/28C-12.md) |
| 28C-21 | 首项触发判定或概率后挂起 | [11.11](Steps/28C-11.md)、[10.03](Steps/28C-10.md) |
| 28C-22 | 实际伤害、直接流失、支付、零伤 | [09.01](Steps/28C-09.md)、[09.02](Steps/28C-09.md) |
| 28C-23 | 进入濒死、负体力多次救援至正数 | [09.05](Steps/28C-09.md) |
| 28C-24 | 满血回复、濒死救回、复活迁移夹具 | [09.11](Steps/28C-09.md) |
| 28C-25 | 非终局死亡与真人死亡终局 | [09.08](Steps/28C-09.md) |
| 28C-26 | 子事件反死发起者或杀死目标 | [09.09](Steps/28C-09.md)、[08.12](Steps/28C-08.md) |
| 28C-27 | 同源再次遇到新的空手事件 | [05.07](Steps/28C-05.md) |
| 28C-28 | 故意构造互相触发的链并跨挂起 | [05.09](Steps/28C-05.md)、[05.10](Steps/28C-05.md) |
| 28C-29 | 固定种子复跑、换槽、观察者对照 | [11.12](Steps/28C-11.md)、[12.11](Steps/28C-12.md) |
| 28C-30 | 阶段跳过和到期清理 | [07.10](Steps/28C-07.md) |

## 真实来源回归

- [29E](../../HK-CORE-005/Steps/29E.md) 实测群攻逐项和死亡中止。[29K](../../HK-CORE-005/Steps/29K.md) 换正式龙鳞刀跑首弃、两次强制选择、全区取牌和防伤，空手来源此时可用夹具。
- [30F](../../HK-CORE-005/Steps/30F.md) 收齐十一组并对判定次数和概率流对账。[31J](../../HK-CORE-005/Steps/31J.md) 对前批英雄与主印核注册、卸印和重复拒绝。
- [32C](../../HK-CORE-005/Steps/32C.md) 用正式朱元璋与正式武器复跑。承接及获得回血仍为夹具。[32J](../../HK-CORE-005/Steps/32J.md) 按对象表全量核销，保留 [005 复验表](../../HK-CORE-005/TRACE.md) 其他约束。
