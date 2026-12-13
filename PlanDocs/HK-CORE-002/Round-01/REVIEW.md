# Step 20 前置加固方案独立审核

- **Topic ID**　`HK-CORE-002`
- **Round**　第 1 轮
- **Review Tier**　`L2`（中等级）
- **提案方 / 审核方**　Antigravity / Codex
- **日期**　2026-12-13
- **交接入口**　[本轮提案](PROPOSAL.md) · [当前状态](STATUS.md) · [审核流程](../../README.md) · [已采纳决定](../../DECISIONS.md)

## 本轮核对了什么

- 对照项目规则、Step 19 交接、详细计划和 `HK-CORE-001` 定稿。当前基线为 `main` 的 `e7e213e`。从 Core 的对局、回合、事件和效果入口追到牌区与随机流，对照 Data 的加载器、演示 JSON、S07～S19 的相关断言及构建脚本。提案引用的 `Temps/P1.txt` 用于定位，结论以源码及独立复跑为准。[项目规则](../../../.claude/Rules.md) · [详细计划](../../../.claude/Plan.md) · [Step 19 交接](../../../CRDocs/STATUS.md) · [已采纳的事件契约](../../HK-CORE-001/PROPOSAL.md#51-操作与事件)
- 用户已确认摸牌堆空、弃牌堆非空时先回收重洗再翻牌，沿用牌表回收开关。双堆皆空或禁止回收而无牌可翻时，返回 `NoJudgmentCard`，跳过依赖翻牌的效果。两个加固步骤及其验收门禁仍在评审。[本轮提案](PROPOSAL.md#建议决定)
- Windows 10 x64，注册表定位源码版 UE 5.4.3。执行 `Tools\Scripts\BuildEditor.bat`，`HeroKillEditor Win64 Development` 的增量构建退出码为 0，目标已是最新。执行 `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports/HK-CORE-002_R1_Baseline_20261213`，发现 S01～S19 共 52 项，52 项通过，含警告成功、失败、漏跑和进行中均为 0，编辑器与脚本均以 0 退出。三份 `Config/*.ini` 的 SHA-256 前后一致。[本机基线报告](../../../AutomationReports/HK-CORE-002_R1_Baseline_20261213/index.json)

## 属实

- 阶段推进缺少终局与挂起检查。锦囊开始时先移牌并压帧，之后才尝试打开请求，可能在发请求失败后留下活动锦囊。三类效果响应从当前请求获取序号，闪和抵消先移牌后校验请求，闪的空白名单会放行。统一行动入口和按原请求提交的方向成立。[回合推进](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L29-L95) · [锦囊](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L58-L162) · [防御](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L165-L259) · [救援](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L224-L299)
- 装备区与三个座位加成数组目前分别维护。弃置、转移、死亡清区走移牌入口，距离仍读旧数组。开局初始化后直接发牌，未按 `Deck.bShuffle` 使用洗牌流。普通回复缺死亡及终局检查。判定缺空堆回收与翻牌后的进展标记，延时牌会按实体 ID 命中未清理的旧绑定。[装备](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L52-L90) · [弃置与转移](../../../Source/HeroKillCore/Private/Effects/HeroKillZoneEffects.cpp#L21-L87) · [死亡清区](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L95-L114) · [开局](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L70-L96) · [回复](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp#L10-L31) · [翻牌](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L73-L123) · [延时绑定](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L33-L78)
- S15 核销使用手工参数和 `Done.Add`。S19 两个重验入口确实复用检查，输入来自注册表里的标志，测试也直接操纵注册表。技能加载只留处理器 ID，丢弃效果参数和费用颜色。以真实对局和数据快照补齐两组验收有必要。[S15 核销](../../../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L222-L381) · [技能重验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L158-L243) · [技能加载](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L267-L327) · [演示技能](../../../Content/GameData/Skills/demo_skills.json)
- 构建面板在回环地址使用动态端口，现有任务令牌和白名单，GET、POST 均缺少 `Host` 校验。可把防御性校验单独作为工具小项，验收覆盖带实际端口的本机正常请求与非允许主机的拒绝。[面板入口](../../../Tools/Scripts/BuildPanelServer.py#L166-L232)

## 不成立或说重了

- **R1-01 · 19A 无法按当前拆分直接验收装备派生。** 19A 要删除缓存并查定义，19B 才给对局提供定义表。当前装备接口仍从调用方接收槽位及加成。把最小的 Core 卡牌定义副本和装备槽位、属性映射前置到 19A，从在位实体牌推导加成，并让攻防距离校验实际使用该结果。把完整卡牌派发和技能定义接入放在 19B。19A 用同槽替换、拆马、转移、死亡清区及真实距离合法性断言封口。[对局启动数据](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L23-L61) · [当前装备入口](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L10-L36) · [当前距离检查](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L89-L108) · [演示装备定义](../../../Content/GameData/Cards/demo_cards.json#L167-L201)
- 预算证据应使用实际位置与行为。除提案列出的六处效果层分配外，独立伤害根帧也分配事件号，通用意图提交、压子帧和批量派发另有分配点。当前跨堆摸牌确有“已移牌、后续返回失败”的结构性分支，尚未在合法局面实测重摸。加载器实数为 **977 行**，距 1000 行预警线 **23 行**。七个 `friend` 声明可核对，实施切片以收口实际写入口和活动结算状态为准。[伤害根帧](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L44-L58) · [事件编号](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L54-L102) · [跨堆摸牌](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L91-L168) · [加载器](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp)

## 遗漏

- **R1-02 · 19A 必须区分玩家行动、内部续体与测试夹具。** 列出对外改局入口、内部结算入口和仅测试入口。主动命令保留行动方、阶段、存活、终局与挂起检查。合法防御、抵消、濒死自救和判定阶段结算按请求或父事件校验。把可直接关闭请求、推拉帧、改血、布牌、手传规则参数的旧入口从对外命令路径收口。19B 须明确 `TryPlayFromHand` 和意图提交如何归入统一派发，根事件与结算区归属使用同一个事件标识。验收同时覆盖挂起和终局期间拒绝插入、合法响应仍可推进、取消零消耗及原有 S10/S11 语义。[公开对局接口](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L118-L301) · [旧出牌入口](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L164-L190) · [意图提交与关闭请求](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L54-L172)
- **R1-03 · 19A 要定义响应的提交点及出错去向。** 核对调用方持有的对局号、序号、座位、动作和实体牌，将请求类型及来源事件与当前挂起帧绑定，预检所有能在提交前校验的条件。防御、救援和抵消存在多个移牌步骤，调整校验顺序本身无法保证失败后可重试。明确预检或可重试失败时请求、牌区、体力、父游标、限次和随机位点保持原样的边界，以及已提交后由哪个续体推进或异常封口。空白名单拒绝交牌类动作，对应的放弃或继续动作仍可提交。定向验收覆盖旧局、旧序号、错类型、错座位、连点、空白名单、移牌后续失败，以及锦囊致濒死后救回与无人救回两条路径。死亡终局应先于下一次询问，且只结算一次。[闪的两段移牌](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L211-L259) · [救援与终局顺序](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L224-L323) · [锦囊续体](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L147-L189)
- **R1-04 · 19A 的预算必须跨挂起和多次提交累计。** 定义一次操作从有效根命令开始，经子事件及所有暂停和恢复，直到根事件收尾或异常终止。函数调用结束不能重置尚未收尾的操作计数。把根帧、子帧和实际派发纳入同一口径，写清批次追踪号与事件号的区别。校验或超限必须发生在该事件的移牌、扣血及取数之前，超限时封住后续提交并保留事件链、局面、种子和输入供诊断。用恰好 `N` 和第 `N+1` 个事件、浅栈反复出入、跨响应累计、下一合法操作重新计数、成功后可进入轮末等定向用例验收。[现有预算](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L175-L220) · [批量派发](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L284-L353) · [扣血后申请帧](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L186-L221) · [定稿要求](../../HK-CORE-001/PROPOSAL.md#51-操作与事件)
- **R1-05 · 19A 要明确摸牌与判定的提交结果。** 跨堆摸牌在回收后失败时，`DrawnEntityIds` 为空也可能已经改变牌区，因此仅报告实得张数无法安全重试。修订稿须选定原子失败或可追踪的部分提交，并写清摸牌阶段如何封口、如何处理牌区和洗牌流。判定复用同一回收规则，验收须覆盖摸牌堆原有牌、允许回收、禁止回收、双空和五区隔离。实际翻牌或弃置延时牌时记录移牌进展。再补延时牌离区后以同实体重贴和开局 `shuffle` 开关的固定牌序与随机流断言。[摸牌分段提交](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L91-L175) · [摸牌阶段](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L96-L127) · [延时牌收尾](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L62-L123) · [区间洗牌](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L503-L543)
- **R1-06 · 19B 的派发输入与演示核销范围须闭合。** 给出当前演示牌的时机、处理器、参数、选择来源、响应类型和预期结果。出牌接口只给座位目标时，要明定弃牌、转移所需的区域和实体牌选择是由规则确定，还是通过带序号的后续请求选择。闪应通过防御请求验证，桃的主动回复和救援分别走各自入口，抵消按现有规则与演示缺项明确覆盖方式。演示规则登记的处理器包含后步功能，须定义本步可执行处理器及参数的校验、错误诊断与整批回退，兼容旧数据和后续步骤。核销按稳定牌种 ID 验证真实结算，并用改变定义值后结果相应改变的断言证明运行时消费了数据。触发型武器本步可验基础属性，其触发效果按 Step 22 核销。[演示牌定义](../../../Content/GameData/Cards/demo_cards.json) · [演示规则](../../../Content/GameData/Rules/demo_rules.json) · [区域选择参数](../../../Source/HeroKillCore/Public/Effects/HeroKillZoneEffects.h#L30-L48) · [牌清单](../../../docs/Manifests/CardsManifest.md)
- **R1-07 · 19B 的技能重验必须有真实输入及可观察验收。** 明确实例绑定到哪个英雄、装备实体或状态，以及事件、目标和费用查询从哪里取值。明确本步能查询的条件及已有计次状态，Step 20 再接完整发动和扣次。费用颜色和效果参数须使用有类型的数据，覆盖非对象费用、负数、非法颜色和参数类型，核对旧快照不被替换。S19 新验收通过实际对局移牌、死亡或状态变化制造资格失效，在出队和确认两个点观察牌区或费用状态、计次与技能随机流，删除恒假字段后仍能证明零消耗。[来源键与重验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L63-L103) · [重验实现](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L158-L243) · [现有测试](../../../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L169-L228) · [原定 Step 20](../../../.claude/Plan.md#L205-L212)

## 顺序

1. 修订并经用户采纳后开始 **19A**。先收口行动、响应和跨挂起预算，再以最小卡牌定义输入完成装备实时派生、空堆判定及边界修复。保留原有 52 项验收语义，增加 R1-01～R1-05 对应的定向用例。按源码职责安排加载器拆分，宜与 19B 的解析改动同一步落地。
2. **19B** 接通卡牌派发、技能定义及两处实时重验，完成 R1-06～R1-07 的数据驱动核销。固定种子随机回归在此步接入，修订稿应写明种子与牌表版本、局数、单局动作上限、合法推进策略、失败复现记录及通过条件。至少断言拒绝动作前后状态一致、合法请求能推进、终局锁定、牌区守恒、同种子操作序列与结局一致。五项硬门禁及定向用例仍作为独立验收证据。
3. **Step 20 → Step 21 → … → Step 36** 按已采纳顺序推进。Step 20 负责发动、计次和重置，Step 21 负责连锁去重与循环回归，Step 22 负责触发型装备，Step 34 保留独立的自动对局压力及正式内容终验。[已采纳顺序](../../DECISIONS.md#已采纳的实施顺序八阶段-36-步)

## 未核实

- 本轮跑的是现有构建和自动化套件。跨请求的错类型响应、真实对局的预算耗尽、跨堆中途失败及新派发入口仍是源码推演或待实施的验收条件；Step 19A/19B 尚无实现可测。
- 基线未做干净重编。随机回归耗时、旧接口迁移后的用例集合、发布包与实机均未验证。

## 结论

**`CHANGES_REQUESTED`。** 双步加固方向可取。请提案方保留本轮稿件并提交第 2 轮，逐条回应 **R1-01～R1-07**，补齐两个步骤可以独立验收的接口、依赖和回归条件。已确认的判定回收规则可直接纳入修订稿。
