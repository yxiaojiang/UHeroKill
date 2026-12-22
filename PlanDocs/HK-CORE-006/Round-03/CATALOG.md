# 游戏原子时刻目录

[索引](README.md) · [对象反查](MAPPING.md) · [执行契约](GUIDE.md) · [源码与旧例](TRACE.md)

首版提案共 13 族 164 项。编号用于追踪，数字不规定执行顺序。**前** 是有明文资格才能改写的规则窗口，**后** 是不可回滚的事实或其投影。这两类均按全场来源匹配。**查** 是只读规则计算，允许登记修正器，不能发动效果。**记** 是内部记录或终止信号，禁止订阅。控制记录和日志不递归产生玩法。未列出专属对象的行按公共路径、负例或预留迁移验收。反查列取对象表的显式引用，不是白名单。

组头是查找入口与主责步，包含既有路径和需补齐的缺口，不声称已有对应枚举。S 组 03 建来源，04～05 接技能与选择，07 接到期，10 接交互。C 组的目标与响应由 08、10 完成。G07～08 的停机从 05 起共用。全部数据还须附 [公共字段与顺序](GUIDE.md)。

## G　开局与局轮

[28C-07](Steps/28C-07.md) · [Battle.TryStart](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L31) · [CardZoneManager.DealOpeningHands](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L611) · [EventStack.EvaluateRoundEnd](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L621)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="g01"></a>G01 | 记 | 初始化完成 | 每局 | 玩家、阵营、种子、技能注册成功才成立，坏配置不发布 | 公共契约 |
| <a id="g02"></a>G02 | 前 | 初始发牌前 | 每局 | 首手数与发牌顺序已定，区别正常摸牌 | 公共契约 |
| <a id="g03"></a>G03 | 后 | 初始发牌完成 | 每局 | 逐席实得明细及原始批号，失败整局不提交 | 公共契约 |
| <a id="g04"></a>G04 | 后 | 游戏开始 | 每局 | 起手已稳定、首个回合前，先手不要求座位零 | 公共契约 |
| <a id="g05"></a>G05 | 后 | 轮开始 | 每轮 | 记录轮序和待完成存活席，追加回合不新开轮 | 公共契约 |
| <a id="g06"></a>G06 | 后 | 轮末 | 每轮 | 全部应行动者完成后检查进展、双空及轮限 | 公共契约 |
| <a id="g07"></a>G07 | 记 | 胜负确定 | 每局 | 真人死亡优先，然后阵营胜负、平局；不再开玩法窗 | 公共契约 |
| <a id="g08"></a>G08 | 记 | 对局结束 | 每局 | 保存原因与最终状态，不触发新的局内奖励或清区 | 公共契约 |

## T　回合与六阶段

[28C-07](Steps/28C-07.md) · [TurnFlow.TryAdvancePhase](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L255) · [TurnFlow.FinishTurn](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L87) · [TurnFlow.HandleTurnOwnerDeathCleanup](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L231) · [Battle.ScheduleSkipFullTurn](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L419)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="t01"></a>T01 | 前 | 回合到点 | 每席 | 处理到期、计划跳过与死亡席，不等于正常开始 | 门神、睿德 |
| <a id="t02"></a>T02 | 后 | 回合开始 | 每回合 | 记录归属席、回合号与限次范围 | 公共契约 |
| <a id="t03"></a>T03 | 前 | 阶段进入前 | 每阶段 | 开始、判定、摸牌、出牌、弃牌、结束六值共用；先核跳过 | 公共契约 |
| <a id="t04"></a>T04 | 后 | 阶段开始 | 每实际进入 | 已进入才生效；新出牌阶段只刷新阶段额度 | 楚楚、门神、蓄谋 |
| <a id="t05"></a>T05 | 前 | 阶段结束前 | 每实际阶段 | 完成阶段内动作，禁止提前换席 | 公共契约 |
| <a id="t06"></a>T06 | 后 | 阶段结束 | 每已结束阶段 | 结清后置效果，不倒回重复弃牌 | 公共契约 |
| <a id="t07"></a>T07 | 后 | 阶段跳过 | 每跳过 | 携带原因，禁止伪造 T04/T06 | 画地为牢 |
| <a id="t08"></a>T08 | 前 | 回合结束前 | 每正常回合 | 本人结束窗口处理完再结束 | 公共契约 |
| <a id="t09"></a>T09 | 后 | 回合结束 | 每正常回合 | 归属仍可追溯，清本回合状态后再轮转 | 醉酒 |
| <a id="t10"></a>T10 | 后 | 整回合跳过 | 每到点 | 无六阶段效果，延时顺延，到期照常 | 蓄谋 |
| <a id="t11"></a>T11 | 后 | 回合中断 | 每次 | 原归属者非终局死亡，B132 只走允许清理 | 公共契约 |
| <a id="t12"></a>T12 | 查 | 手牌上限 | 每持有者 | 当前体力、上限、固定和取大修正；预览无副作用 | 控局、隐忍 |
| <a id="t13"></a>T13 | 前 | 弃牌阶段选牌 | 每弃牌要求 | 正常超额仅手牌，先足额校验 | 公共契约 |
| <a id="t14"></a>T14 | 后 | 正常弃牌完成 | 每批 | 实际弃 K 张，供睿德，换牌或效果弃置不冒充 | 睿德 |

## D　摸牌与回收

[28C-07](Steps/28C-07.md) · [TurnFlow.TryAdvancePhase](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L255) · [DelayedPlay.ResumeTurnPhaseWindow](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L888) · [DrawRecycle.DrawCards](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L65) · [DrawRecycle.DrawCardsToSettlement](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L193)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="d01"></a>D01 | 前 | 正常摸牌替代 | 每正常阶段 | 先决定是否替代，跳过无窗口 | 斗神、起义 |
| <a id="d02"></a>D02 | 后 | 替代成立 | 每阶段 | 放弃正常摸牌已确定，后续落空也不补 | 斗神、起义 |
| <a id="d03"></a>D03 | 前 | 正常摸数修正 | 每未替代阶段 | 基础二加减，额外摸牌不套用 | 醉酒、兵仙 |
| <a id="d04"></a>D04 | 前 | 摸牌请求 | 每次 | 记原因、请求张数、受益者及直接分配方式 | 楚楚、强运、驭人、蝶魂、妙计、曼舞、舍身、杀之贪、无中生有 |
| <a id="d05"></a>D05 | 后 | 摸牌完成 | 每次 | 记录实际数量和各实体；零张无获得，跨重洗仍一笔 | 楚楚、谪仙、强运、兵仙、图强、蓄谋、无中生有 |
| <a id="d06"></a>D06 | 后 | 摸牌堆耗尽 | 每次转空 | 记录剩余需求；持续空不重复 | 公共契约 |
| <a id="d07"></a>D07 | 后 | 回收重洗完成 | 每次 | 仅弃堆进摸堆；不算弃置或获得 | 公共契约 |
| <a id="d08"></a>D08 | 记 | 牌不足 | 每请求 | 缺口不挂账，保留实得后结束 | 公共契约 |

## M　移牌与归属

[28C-06](Steps/28C-06.md) · [CardZoneManager.MoveCards](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L195) · [EquipmentPlay.MoveCardsWithEquipment](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L137) · [HandEmptyFacts.Collect](../../../Source/HeroKillCore/Private/Decks/HeroKillHandEmptyFacts.cpp#L46) · [EquipmentPlay.TryReplace](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L199)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="m01"></a>M01 | 查 | 拟移牌 | 每批 | 归属、区域、去重、费用和移后能力，一项不合法整批拒绝 | 傲剑 |
| <a id="m02"></a>M02 | 后 | 整批提交 | 每批 | 先一起更新区域及锚点，再发布同批事实；失败为零 | 芦叶枪 |
| <a id="m03"></a>M03 | 后 | 离开区域 | 每实体 | 原区、原主、原因和旧锚点，内部流转不等于丧失所有权 | 公共契约 |
| <a id="m04"></a>M04 | 后 | 进入区域 | 每实体 | 新区、持有者、操作者和结算事件号 | 公共契约 |
| <a id="m05"></a>M05 | 后 | 失去牌 | 每实体 | 记实际失去者，被取、赠送及弃置各带原因 | 公共契约 |
| <a id="m06"></a>M06 | 后 | 手牌数变化 | 每席每批 | 只在数目改变时报告前后值 | 公共契约 |
| <a id="m07"></a>M07 | 后 | 正变零 | 每席每批 | 有手牌变空才成立，标注排除原因；先结立即效果 | 强运、疏财、驭人、龙鳞刀、狼牙棒 |
| <a id="m08"></a>M08 | 后 | 弃置 | 每实体 | 主动或被迫、费用和操作者；用毕入弃堆不算弃置 | 复仇、释权、刺秦、谪仙、驭人、三板斧、杀之卸、伤之卸、釜底抽薪、龙鳞刀、霸王弓 |
| <a id="m09"></a>M09 | 后 | 被取走 | 每实体 | 原主与取牌者不同，盲选后才定实体 | 神偷、强征、起义、法家、探囊取物、借刀杀人 |
| <a id="m10"></a>M10 | 后 | 赠送 | 每次 | 双方、实交张数，区别分配和交换 | 疏财 |
| <a id="m11"></a>M11 | 后 | 获得牌 | 每实体 | 受益者实际取得才计；摸、取、获赠共用 | 起义、攻心、集权、法家、探囊取物、五谷丰登 |
| <a id="m12"></a>M12 | 后 | 批次获得 | 每受益席每业务批 | 与 M11 共用明细，同一判定单位只能消费一次 | 公共契约 |
| <a id="m13"></a>M13 | 后 | 失去装备 | 每件 | 旧来源撤销，保留事发前身份供合法离场效果 | 骑射、国色、烽火、单骑、绝击、杀之卸、伤之卸、虎符、霸王弓 |
| <a id="m14"></a>M14 | 后 | 装备入槽 | 每件 | 记录武器、防具、进攻马、防御马和新能力 | 骑射、单骑 |
| <a id="m15"></a>M15 | 后 | 装备替换完成 | 每槽 | 旧出新入整体生效再处理，不暴露空槽中间态 | 赤兔、汗血宝马、乌骓、的卢、绝影、爪黄飞电 |
| <a id="m16"></a>M16 | 后 | 延时入区 | 每实体 | 保存生效名、底牌与判定席，含传递 | 魅惑、诀别、画地为牢 |
| <a id="m17"></a>M17 | 后 | 延时离区 | 每实体 | 记录原因，判定暂驻保留必要绑定，取走或弃置才解绑 | 手捧雷 |
| <a id="m18"></a>M18 | 后 | 结算区暂存 | 每实体 | 记录所属事件和用途，不得回收或错当可用手牌 | 攻心、集权 |
| <a id="m19"></a>M19 | 后 | 整批交换 | 每次 | 记录双方净变化，不造中间空手 | 睿德 |

## C　出牌与响应

[28C-06](Steps/28C-06.md) · [CardPlayDispatcher.TryPlayCard](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L88) · [UnifiedResponse.Normalize](../../../Source/HeroKillCore/Private/Events/HeroKillUnifiedResponse.cpp#L8) · [PaymentPrecheck.Validate](../../../Source/HeroKillCore/Private/Events/HeroKillPaymentPrecheck.cpp#L111) · [VirtualCardConvert.TryCommitConversion](../../../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L391) · [SkillInteraction.RecordSettledActivePlay](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillInteraction.cpp#L594)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="c01"></a>C01 | 查 | 使用资格 | 每意图 | 当前阶段、次数、区域、支付后资格、禁用及合法目标 | 轻敏、飞贼、神偷、控局 |
| <a id="c02"></a>C02 | 前 | 使用即将提交 | 每次合法使用 | 最终核对，不得在失败预检中开技能窗口 | 公共契约 |
| <a id="c03"></a>C03 | 后 | 使用已提交 | 每逻辑牌 | 区分主动与额外使用，记录有效名、用途及有序底牌 | 神偷、奸雄、隐忍、妙计、杀、药 |
| <a id="c04"></a>C04 | 前 | 响应机会 | 每请求 | 允许来源、响应者和用途已知；等待阻断父流程 | 武穆、勇闯、闪 |
| <a id="c05"></a>C05 | 后 | 响应打出 | 每次合法打出 | 决斗、烽火交杀等，提供或弃费不等于使用 | 武穆、勇闯、杀、烽火狼烟 |
| <a id="c06"></a>C06 | 后 | 提供完成 | 每次 | 明确提供者和受益者，零底牌不能等同放弃 | 公共契约 |
| <a id="c07"></a>C07 | 后 | 转化成立 | 每逻辑牌 | 来源与有效属性已验证，不再执行原牌效果 | 神偷、烽火、释权、武穆、勇闯、魅惑、妙笔、斗神、傲剑、回春、芦叶枪 |
| <a id="c08"></a>C08 | 后 | 仿用成立 | 每新事件 | 新实体重新算属性与资格，不复用原牌费用 | 奸雄、妙计 |
| <a id="c09"></a>C09 | 后 | 费用支付 | 每笔 | 记实际支付与原因，费用不归致伤底牌 | 天香、治愈、沉鱼、红颜、变法、曼舞、鸩杀、疗伤、博浪锤 |
| <a id="c10"></a>C10 | 后 | 单目标开始 | 每目标项 | 记录原始席、目标项号及当前存活性 | 公共契约 |
| <a id="c11"></a>C11 | 后 | 单目标完成 | 每目标项 | 完成、跳过或失效原因，检查来源死亡 | 公共契约 |
| <a id="c12"></a>C12 | 后 | 牌被抵消 | 每项 | 限当前目标；与防御闪避不同 | 公共契约 |
| <a id="c13"></a>C13 | 后 | 牌结算结束 | 每逻辑牌 | 只清所属剩余底牌，更新合法主动记录 | 奸雄 |
| <a id="c14"></a>C14 | 后 | 响应放弃 | 每请求 | 区分未提供、主动放弃及禁响应 | 公共契约 |
| <a id="c15"></a>C15 | 查 | 有效属性 | 每用途 | 当前持有者或实际判定者决定，原始花色点数不改 | 奸雄、释权、魅惑、妙笔、傲剑、洞察、红妆、芦叶枪 |

## A　指定与攻防

[28C-08](Steps/28C-08.md) · [StrikePlay.TryBeginMultiTarget](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L416) · [StrikePlay.TryTransferTarget](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L134) · [StrikePlay.RecalculateTargetMarks](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L100) · [StrikePlay.ContinueAfterResponse](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L707) · [CombatRules.CheckTargets](../../../Source/HeroKillCore/Private/Rules/HeroKillCombatRules.cpp#L8)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="a01"></a>A01 | 查 | 距离范围及次数 | 每意图或重验 | 距离和射程分算，先模拟移除，锁定后 B104 | 飞贼、骑射、侠胆、单骑、傲剑、天狼、鸩杀、探囊取物、虎符、赤兔、汗血宝马、乌骓、的卢、绝影、爪黄飞电 |
| <a id="a02"></a>A02 | 后 | 目标列表锁定 | 每张 | 合法去重，空手补摸前锁狼牙多目标 | 侠胆、狼牙棒 |
| <a id="a03"></a>A03 | 前 | 被指定或接管 | 每目标项 | 先检查保护，保留重叠项 | 红颜、门神 |
| <a id="a04"></a>A04 | 前 | 防御前转移 | 每链项 | 检查已历目标、支付后距离与原来源 | 沉鱼 |
| <a id="a05"></a>A05 | 后 | 目标改变 | 每次 | 转移或接管后只重算该目标项 | 豹头、沉鱼、门神 |
| <a id="a06"></a>A06 | 后 | 最终目标确定 | 每目标项 | 首人响应前锁全部目标豹头，仅换目标重算对应项 | 豹头、沉鱼、鱼肠剑 |
| <a id="a07"></a>A07 | 后 | 攻击开始 | 每攻击 | 区分主动杀、借刀、反击、追杀、补刀 | 反击、补刀、杀、借刀杀人 |
| <a id="a08"></a>A08 | 前 | 强命检查 | 每目标项 | 先明确强命及刺秦，再判仍适用的精准 | 豹头、反击、刺秦、精准 |
| <a id="a09"></a>A09 | 前 | 免杀检查 | 每目标项 | 只对匹配颜色且未强命者开放盾 | 精准、红杀盾、黑杀盾 |
| <a id="a10"></a>A10 | 后 | 整杀免除 | 每目标项 | 不开闪、追击及实伤窗口 | 三板斧、红杀盾、黑杀盾 |
| <a id="a11"></a>A11 | 前 | 需要一闪 | 每独立闪需 | 记序次、剩余和本次防具机会 | 国色、霸王、闪、万箭齐发、鱼肠剑、玉如意 |
| <a id="a12"></a>A12 | 后 | 闪提供成功 | 每闪 | 实体、转化或虚拟；先强运后图强 | 国色、武穆、霸王、三板斧、图强、闪、玉如意 |
| <a id="a13"></a>A13 | 后 | 闪不足 | 每次失败 | 记录实交数，防具判黑仍可交牌，未最终失败不进入 | 公共契约 |
| <a id="a14"></a>A14 | 后 | 完全闪避 | 每目标项 | 交齐才发，开放追击或强命替换 | 强征、霸王、盘龙棍、博浪锤 |
| <a id="a15"></a>A15 | 后 | 攻击命中 | 每目标项 | 尚未等于实伤，记录三板斧分支 | 三板斧、博浪锤 |
| <a id="a16"></a>A16 | 前 | 杀伤替换 | 每命中 | 龙鳞刀防伤改弃，防伤成功不再走强化扣血 | 强化、龙鳞刀 |
| <a id="a17"></a>A17 | 后 | 攻击完成 | 每攻击 | 所有存续子树已结，检查后续目标与底牌 | 杀 |
| <a id="a18"></a>A18 | 前 | 防御前宣告 | 每张 | 三板斧按张限次，逐人结算 | 三板斧 |
| <a id="a19"></a>A19 | 后 | 额外攻击机会 | 每触发来源 | 资格、目标和额度按专项确定，子攻击用新事件号 | 反击、补刀、盘龙棍 |

## H　伤害与体力

[28C-09](Steps/28C-09.md) · [DamagePlay.ComputeFinalDamage](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L249) · [DamagePlay.Apply](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L312) · [DamagePlay.TryApplyWithTransfer](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L698) · [Vitality.TryRecover](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp#L148) · [EventStack.ApplyRecoverHp](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L601)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="h01"></a>H01 | 前 | 伤害创建 | 每笔 | 原始来源可空，类型、底牌、初值可追溯 | 复仇、绝击、攻心、伤之仇、决斗、手捧雷 |
| <a id="h02"></a>H02 | 前 | 伤害修正 | 每笔 | 记醉酒、强化或锦囊已锁威力，不重复加值 | 醉酒、强化、狼烟、万箭 |
| <a id="h03"></a>H03 | 前 | 即将实伤 | 每受击项 | 正数才可整笔转移，非伤害流失不进 | 曼舞 |
| <a id="h04"></a>H04 | 后 | 伤害转移 | 每次 | 记录原目标、转移者、最终受伤席；不重开闪 | 曼舞 |
| <a id="h05"></a>H05 | 后 | 伤害防止 | 每笔 | 记录被替换原因，无实伤收益 | 龙鳞刀 |
| <a id="h06"></a>H06 | 前 | 最终伤害确定 | 每笔 | 定值后仅扣一次，零值不产生实伤 | 公共契约 |
| <a id="h07"></a>H07 | 后 | 实伤成立 | 每笔 | 唯一扣血事实；H08、H09、H10 共享此号，待濒死优先处理 | 公共契约 |
| <a id="h08"></a>H08 | 后 | 来源造成伤害 | 每笔 | 来源资格按具体技能检查，无来源不造攻击者 | 刺秦、杀之贪、吸血、杀之卸、霸王弓 |
| <a id="h09"></a>H09 | 后 | 目标受到伤害 | 每笔 | 取最终受伤者，按次处理，保留实伤类型及来源并逐项判断存活；反击仅杀或决斗实伤，复仇独立技能伤害另开 H01，不触发反击 | 复仇、反击、集权、法家、曼舞、伤之仇、伤之卸 |
| <a id="h10"></a>H10 | 后 | 旁观角色见伤 | 每笔 | 非攻受双方也可关联，补刀在反击链之后 | 补刀 |
| <a id="h11"></a>H11 | 后 | 体力直接流失 | 每笔 | 可致濒死，不触发普通受伤 | 绝击、三板斧 |
| <a id="h12"></a>H12 | 后 | 支付体力 | 每笔 | 默认至少留一，不能当绝击流失 | 公共契约 |
| <a id="h13"></a>H13 | 后 | 体力减少 | 每笔附点序 | 原因、前后值、实际减少及各点索引，不额外扣血 | 舍身 |
| <a id="h14"></a>H14 | 前 | 回复尝试 | 每次 | 记录拟回复及上限，禁回或满血不产生实回 | 治愈、疏财、回春、疗伤、吸血、药、休养生息 |
| <a id="h15"></a>H15 | 后 | 实际回血 | 每笔 | 正差值，仍非正数继续求药 | 治愈、谪仙、休养生息 |
| <a id="h16"></a>H16 | 后 | 上限变化 | 每次 | 仅实际变化，影响上限查询；无正式来源先夹具 | 公共契约 |
| <a id="h17"></a>H17 | 后 | 伤害结束 | 每笔 | 完成受伤及转移后尾项，再还父流程 | 曼舞 |

## L　濒死死亡与复活

[28C-09](Steps/28C-09.md) · [DamagePlay.AskRescue](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L156) · [DamagePlay.AdvanceOrFinalizeDyingRound](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L428) · [DamagePlay.TrySettleDeathOutcome](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L278) · [DyingExclusive.TryAskFarewell](../../../Source/HeroKillCore/Private/Effects/HeroKillDyingExclusive.cpp#L88) · [DyingExclusive.TryHandleRescueAction](../../../Source/HeroKillCore/Private/Effects/HeroKillDyingExclusive.cpp#L205)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="l01"></a>L01 | 后 | 进入濒死 | 每濒死过程 | 记录原来源与掉血量，暂停普通伤后项 | 公共契约 |
| <a id="l02"></a>L02 | 前 | 求药开始前 | 每过程 | 诀别先于普通求药 | 诀别 |
| <a id="l03"></a>L03 | 后 | 救援轮开始 | 每轮 | 回合归属者起逆时针，含续轮 | 公共契约 |
| <a id="l04"></a>L04 | 前 | 轮到救援者 | 每席机会 | 自救、友救、本人谪仙、吕雉例外分开 | 谪仙、鸩杀、回春、药 |
| <a id="l05"></a>L05 | 后 | 救援实际生效 | 每张或技能 | 关联实回量，轮次推进看真实回复 | 公共契约 |
| <a id="l06"></a>L06 | 后 | 救援轮结束 | 每轮 | 仍濒死且本轮有回复再开，否则求药失败 | 公共契约 |
| <a id="l07"></a>L07 | 后 | 脱离濒死 | 每过程 | 体力恢复为正，恢复延期收益，不报复活 | 谪仙、集权、舍身 |
| <a id="l08"></a>L08 | 后 | 求药失败或被截断 | 每过程 | 记录无回复、诀别或鸩杀，禁止再问 | 鸩杀、诀别 |
| <a id="l09"></a>L09 | 后 | 死亡确认 | 每次 | 先核终局，死者专属和第三方按非终局资格 | 门神、绝击、鸩杀 |
| <a id="l10"></a>L10 | 前 | 死亡特殊移交 | 每死亡 | 非终局先处理遗留牌转交等 | 诀别 |
| <a id="l11"></a>L11 | 后 | 死亡清理完成 | 每死亡 | 只清剩余，失效来源移除，空手排除 | 公共契约 |
| <a id="l12"></a>L12 | 后 | 复活 | 每死转活 | 预留真实迁移夹具，濒死获救绝不触发，不开放复活技能 | 公共契约 |

## J　判定及延时

[28C-10](Steps/28C-10.md) · [Judgment.TryFlip](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L160) · [Judgment.TryBeginInteractiveWithSources](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L390) · [Judgment.FinishInteractiveJudgment](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L752) · [DelayedPlay.StartNextInteractiveDelayed](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L159) · [DelayedPlay.FinalizeDelayedCardDestination](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L553)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="j01"></a>J01 | 前 | 判定请求 | 每次 | 标注判定者、来源、请求号及判据 | 公共契约 |
| <a id="j02"></a>J02 | 前 | 翻前干预 | 每请求 | 延时先过无懈，再按判定席起逆时针问天香，不能看翻牌 | 天香 |
| <a id="j03"></a>J03 | 后 | 判定取消 | 每次 | 不翻牌，不给改判，按来源执行取消后果 | 天香、斗神 |
| <a id="j04"></a>J04 | 后 | 判定翻牌 | 每实体 | 牌顶入暂存，缺牌走失败语义，不造颜色 | 公共契约 |
| <a id="j05"></a>J05 | 前 | 改判机会 | 每顺位 | 依次看当前牌，重验费用及存活 | 变法 |
| <a id="j06"></a>J06 | 后 | 改判成功 | 每替换 | 新牌入位，旧牌立即按改判原因入弃堆 | 变法 |
| <a id="j07"></a>J07 | 后 | 最终判定 | 每请求 | 锁最终牌、有效花色、点数和结果，不重翻 | 强征、国色、复仇、刺秦、斗神、变法、红妆、手捧雷、玉如意 |
| <a id="j08"></a>J08 | 后 | 判定牌处置 | 每请求 | 被取得或正常落弃堆，取消无牌可取 | 斗神 |
| <a id="j09"></a>J09 | 前 | 延时待生效 | 每项 | 本阶段处理名单、当前归属和免疫 | 画地为牢 |
| <a id="j10"></a>J10 | 后 | 延时生效或失效 | 每项 | 画地跳阶段、雷伤或无效后去向 | 画地为牢 |
| <a id="j11"></a>J11 | 后 | 延时传递完成 | 每次 | 新归属或留回，绕一圈为限，本阶段不重判 | 睿德、洞察、手捧雷 |

## N　锦囊与反制

[28C-10](Steps/28C-10.md) · [TrickPlay.TryBeginMultiLayerNullify](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L567) · [TrickModes.TryBeginDuel](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp#L111) · [TrickModes.TryBeginBorrowKnife](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp#L272) · [TrickModes.AdvanceHarvest](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp#L511)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="n01"></a>N01 | 前 | 锦囊目标审查 | 每项 | 禁选、免疫、鲁莽改写及可反制性 | 轻敏、控局、鲁莽、睿德、洞察、釜底抽薪 |
| <a id="n02"></a>N02 | 前 | 无懈询问 | 每席每层 | 标明反制对象及本次范围 | 威强、无懈可击 |
| <a id="n03"></a>N03 | 后 | 无懈提交 | 每张 | 新层绑定上一层，清空连续放弃记录 | 妙计、无懈可击 |
| <a id="n04"></a>N04 | 后 | 反制链关闭 | 每窗口 | 记录奇偶、当前目标和最终有效性 | 无中生有、无懈可击 |
| <a id="n05"></a>N05 | 前 | 群锦囊威力 | 每逻辑牌 | 确认使用后目标逐个结算前锁一次 | 烽火、狼烟、万箭、烽火狼烟、万箭齐发 |
| <a id="n06"></a>N06 | 前 | 群体目标受效 | 每项 | 免疫排除后给蝶魂，含满血休养 | 蝶魂、烽火狼烟、万箭齐发、休养生息 |
| <a id="n07"></a>N07 | 前 | 群攻响应 | 每项 | 区分交杀和交闪，失败转本项伤害 | 烽火、狼烟、万箭、烽火狼烟、万箭齐发 |
| <a id="n08"></a>N08 | 前 | 决斗换边 | 每轮 | 先响应者、对方、连续需求数，交齐才换边 | 霸王、鲁莽、勇闯、红颜、决斗 |
| <a id="n09"></a>N09 | 后 | 决斗失败 | 每次 | 未交齐者受对方伤害，保留决斗来源 | 决斗 |
| <a id="n10"></a>N10 | 前 | 借刀指令 | 每次 | 记使用者、持械者、被攻击者和武器 | 借刀杀人 |
| <a id="n11"></a>N11 | 后 | 借刀结果 | 每次 | 嵌套杀已完或移交仍合法实体武器 | 借刀杀人 |
| <a id="n12"></a>N12 | 后 | 五谷亮牌 | 每池 | 实际翻出数，留在公开池，不算获得 | 妙笔、威强、五谷丰登 |
| <a id="n13"></a>N13 | 前 | 五谷选牌 | 每受益者 | 威强优先，重查池余量 | 威强、五谷丰登 |
| <a id="n14"></a>N14 | 后 | 五谷收尾 | 每池 | 只清剩余，未选不算弃手牌 | 蝶魂、五谷丰登 |
| <a id="n15"></a>N15 | 后 | 锦囊改写 | 每项 | 记录原效果与替代决斗，禁止重复改写 | 鲁莽 |

## S　技能、交互与状态

[28C-03](Steps/28C-03.md) · [SkillRegistry.TryRegisterWithAnchor](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L103) · [SkillUsageAndDisable.TryDisable](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillUsageAndDisable.cpp#L37) · [SkillExecutor.TryCommitActiveSkill](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L18) · [SkillInteraction.TryCommit](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillInteraction.cpp#L43)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="s01"></a>S01 | 后 | 来源生效 | 每实例 | 记录来源、持有者及生效世代，不追溯自己注册的事实 | 公共契约 |
| <a id="s02"></a>S02 | 后 | 来源失效 | 每实例 | 区别解除、离场、死亡及贡献者撤销 | 公共契约 |
| <a id="s03"></a>S03 | 后 | 禁用或恢复 | 每实际变化 | 记录原因和到期条件，多重禁用清一项不能提前恢复 | 天香 |
| <a id="s04"></a>S04 | 后 | 状态施加或更新 | 每状态 | 锚点、旧值、新值、持续到点 | 醉酒、侠胆、门神、睿德、隐忍、蓄谋 |
| <a id="s05"></a>S05 | 后 | 状态消失 | 每实际移除 | 到期、清除、死亡只算一次 | 谪仙 |
| <a id="s06"></a>S06 | 前 | 主动技发动 | 每合法意图 | 校验范围、代价、阶段和限次 | 侠胆、治愈、红颜、绝击、疏财、驭人、疗伤 |
| <a id="s07"></a>S07 | 后 | 技能发动成立 | 每发动 | 主动、强制、可选及印来源，确认后计次点依专项 | 公共契约 |
| <a id="s08"></a>S08 | 后 | 技能结清 | 每发动 | 全部效果完成后，记录成功或落空 | 公共契约 |
| <a id="s09"></a>S09 | 后 | 额度消耗或重置 | 每变化 | 阶段、本人回合、任意回合、轮、局分离 | 妙笔、天狼、疏财、疗伤 |
| <a id="s10"></a>S10 | 记 | 等待选择 | 每请求 | 类型、遮蔽视图和续点，非触发源 | 公共契约 |
| <a id="s11"></a>S11 | 记 | 选择结束 | 每请求 | 合法接受、放弃、取消区分，旧令牌无权推进 | 公共契约 |
| <a id="s12"></a>S12 | 后 | 拼点暗付完成 | 每双方 | 双方锁定后公开，不提前显示第一人手牌 | 侠胆 |
| <a id="s13"></a>S13 | 后 | 拼点结果 | 每次 | 实体点数比较，平视发起者未赢 | 侠胆 |
| <a id="s14"></a>S14 | 后 | 猜花色确定 | 每次 | 先锁猜测再抽牌 | 攻心 |
| <a id="s15"></a>S15 | 后 | 攻心揭示 | 每次 | 暂存结果与猜测比对，等伤害树后决定归属 | 攻心 |
| <a id="s16"></a>S16 | 前 | 分配选择 | 每次 | 按可分配实体及合法接收者，不造中转获得 | 舍身 |
| <a id="s17"></a>S17 | 后 | 分配完成 | 每批 | 按实际去处记账，衍生获得走移牌入口 | 舍身 |

## P　概率与统计

[28C-11](Steps/28C-11.md) · [ProbPipeline.TryEvaluate](../../../Source/HeroKillCore/Private/Probability/HeroKillProbPipeline.cpp#L103) · [ProbPipeline.TryResolveIndependent](../../../Source/HeroKillCore/Private/Probability/HeroKillProbPipeline.cpp#L273) · [Funnel.Record](../../../Source/HeroKillCore/Private/Probability/HeroKillFunnel.cpp#L11) · [BattleRng.GetStreamConsumedDraws](../../../Source/HeroKillCore/Private/Probability/HeroKillBattleRng.cpp#L72)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="p01"></a>P01 | 查 | 概率资格 | 每候选 | 来源、单位、等级、有效概率、开关，预检禁止抽数 | 公共契约 |
| <a id="p02"></a>P02 | 记 | 跳过判定 | 每机会 | 原因及零消耗，不入自然分母 | 公共契约 |
| <a id="p03"></a>P03 | 记 | 概率已判 | 每有效单位 | 记录自然或强制、结果与流位置，挂起沿用 | 公共契约 |
| <a id="p04"></a>P04 | 记 | 效果完成入账 | 每单位 | 结果与实际生效分列，不能反向触发技能 | 公共契约 |

## Q　调度控制

[28C-05](Steps/28C-05.md) · [EventStack.TryPushChildEvent](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L442) · [EventStack.TrySuspendForDecision](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L391) · [EventResumeRouter.ResumeTopFrame](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L20) · [EventStack.CheckEventBudget](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L263)

| 编号 | 类 | 语义 | 单位 | 发生条件与所需信息 | 专项反查 |
| --- | --- | --- | --- | --- | --- |
| <a id="q01"></a>Q01 | 记 | 根操作开启 | 每合法根 | 建立根号及共享预算 | 公共契约 |
| <a id="q02"></a>Q02 | 记 | 子事件入栈 | 每子 | 保留父游标和来路 | 公共契约 |
| <a id="q03"></a>Q03 | 记 | 子事件退出 | 每子 | 返回完成、跳过或中断，不重复生效 | 公共契约 |
| <a id="q04"></a>Q04 | 记 | 根操作完成 | 每根 | 无待决请求和未结算帧 | 公共契约 |
| <a id="q05"></a>Q05 | 记 | 异常暂停 | 每故障 | 保存链路、预算、最后来源，不再推进 | 公共契约 |
