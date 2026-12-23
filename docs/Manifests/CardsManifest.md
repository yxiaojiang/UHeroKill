# 卡牌跟踪清单（Cards Manifest）

> **核算声明**：`DEMO` 条目仅用于引擎机制演示，不计入 V1 放行覆盖率。下方 `OFFICIAL` 30 种正式牌种（共 106 张实体牌：基本 53 / 锦囊 36 / 装备 17，严格吻合 `♠26 / ♣26 / ♥27 / ♦27`）已落盘至 `Content/GameData/Cards/official_cards.json` 与 `Content/GameData/Decks/official_deck.json`。**注（`B439`）**：用户已确认暂保留当前 106 张 JSON 配表；逐牌花色与点数及其经典基准对应关系仍待手游实机逐张核对，后续可调整 JSON。正式条目尚待逐项补齐验收测试与独立审核；表中用例链接仅表示相关测试入口，不代表全部特例已覆盖。Schema 见 [`ManifestSchema.md`](../ManifestSchema.md)。

| 稳定 ID | 版本号 | 规则来源 | 文字说明 | 效果处理器引用 | 适用自动化用例 ID | 当前状态 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `CARD_DEMO_STRIKE` | `0.1.0-demo` | `Step02-Demo` | 演武杀：基础攻击牌，距离 1，每回合限 1 次，可被演武闪抵消 | `EFF_DEAL_DAMAGE` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_STRIKE.LegalIllegalSettlement` | `DEMO` |
| `CARD_DEMO_DODGE` | `0.1.0-demo` | `Step02-Demo` | 演武闪：基础防御牌，响应演武杀并抵消本次攻击 | `EFF_NEGATE_ATTACK` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_DODGE.LegalIllegalSettlement` | `DEMO` |
| `CARD_DEMO_PEACH` | `0.1.0-demo` | `Step02-Demo` | 演武桃：基础回复牌，回复 1 点体力（支持出牌与濒死） | `EFF_HEAL_HP` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_PEACH.LegalIllegalSettlement` | `DEMO` |
| `CARD_DEMO_DRAW_TWO` | `0.1.0-demo` | `Step02-Demo` | 演武无中：普通锦囊，从摸牌堆摸 2 张牌 | `EFF_DRAW_CARDS` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_DRAW_TWO.LegalIllegalSettlement` | `DEMO` |
| `CARD_DEMO_DISCARD_ONE` | `0.1.0-demo` | `Step02-Demo` | 演武过拆：普通锦囊，弃置目标 1 张牌至弃牌堆 | `EFF_DISCARD_TARGET_CARD` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_DISCARD_ONE.LegalIllegalSettlement` | `DEMO` |
| `CARD_DEMO_STEAL_ONE` | `0.1.0-demo` | `Step02-Demo` | 演武顺牵：普通锦囊，距离 1，将目标 1 张牌转移至己方手牌 | `EFF_TRANSFER_TARGET_CARD` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_STEAL_ONE.LegalIllegalSettlement` | `DEMO` |
| `CARD_DEMO_DELAY_SKIP` | `0.1.0-demo` | `Step02-Demo` | 演武乐思：延时判定牌，判定结果非红桃则跳过本回合出牌阶段 | `EFF_DELAY_JUDGMENT_SKIP_PLAY` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_DELAY_SKIP.LegalIllegalSettlement` | `DEMO` |
| `CARD_DEMO_JUDGMENT_DRAW` | `0.1.0-demo` | `Step02-Demo` | 演武观星判：普通判定牌，立刻判定 1 次，若为红牌则摸 2 张牌 | `EFF_IMMEDIATE_JUDGMENT_DRAW` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_JUDGMENT_DRAW.LegalIllegalSettlement` | `DEMO` |
| `CARD_DEMO_EQUIP_MOUNT_MINUS` | `0.1.0-demo` | `Step02-Demo` | 演武疾风马：纯属性装备，计算与其他角色距离 -1 | `EFF_STAT_DISTANCE_OFFSET` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_EQUIP_MOUNT_MINUS.LegalIllegalSettlement` | `DEMO` |
| `CARD_DEMO_EQUIP_WEAPON_TRIGGER` | `0.1.0-demo` | `Step02-Demo` | 演武连锋刃：触发型武器装备（攻击距离 2），授予连击技能 `SKILL_DEMO_EQUIP_FOLLOWUP` | `EFF_STAT_ATTACK_RANGE`、`SKILL_DEMO_EQUIP_FOLLOWUP` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.LegalIllegalSettlement`、`HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.ReplaceAndFollowup` | `DEMO` |
| `CARD_STRIKE` | `1.0.0` | `B438/B439`（待实机核对逐张点数） | 杀（30 张）：基础攻击牌，默认距离 1、每回合限 1 次，可被闪抵消 | `EFF_DEAL_DAMAGE` | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal` | `PENDING` |
| `CARD_DODGE` | `1.0.0` | `B438/B439`（待实机核对逐张点数） | 闪（15 张）：基础防御牌，响应攻击杀或万箭齐发 | `EFF_NEGATE_ATTACK` | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal` | `PENDING` |
| `CARD_PEACH` | `1.0.0` | `B438/B439`（待实机核对逐张点数） | 药（8 张）：基础回复牌，出牌阶段自回 1 血或濒死求药救人 | `EFF_HEAL_HP` | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal` | `PENDING` |
| `CARD_DISMANTLE` | `1.0.0` | `B438/B439`（待实机核对逐张点数） | 釜底抽薪（6 张）：无距离限制，弃置目标手牌/装备/判定区 1 张牌 | `EFF_DISCARD_TARGET_CARD` | `HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal` | `PENDING` |
| `CARD_SNATCH` | `1.0.0` | `B438/B439`（待实机核对逐张点数） | 探囊取物（5 张）：距离 1，将目标手牌/装备/判定区 1 张牌转入己方手牌 | `EFF_TRANSFER_TARGET_CARD` | `HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal` | `PENDING` |
| `CARD_EX_NIHILO` | `1.0.0` | `B438/B439`（待实机核对逐张点数） | 无中生有（4 张）：普通锦囊，从摸牌堆摸 2 张牌，可被无懈可击抵消 | `EFF_DRAW_CARDS` | `HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal` | `PENDING` |
| `CARD_NULLIFY` | `1.0.0` | `B105-B107/B438/B439` | 无懈可击（4 张）：抵消锦囊对当前目标的结算，支持多层反制链 | `EFF_NULLIFY_TRICK` | `HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal`、`HeroKill.S29.AoeAndSpecialTricks.Settlement` | `PENDING` |
| `CARD_DUEL` | `1.0.0` | `B438/B439` | 决斗（3 张）：双方交替响应出杀，不出者受 1 点非杀伤害 | `EFF_DUEL` | `HeroKill.S29.AoeAndSpecialTricks.Settlement`、`HeroKill.S29.OfficialReplay.S28AAndS28B` | `PENDING` |
| `CARD_IMPRISON` | `1.0.0` | `B110/B438/B439` | 画地为牢（3 张）：延时锦囊，判定非红桃跳过出牌阶段，同名禁重 | `EFF_DELAY_JUDGMENT_SKIP_PLAY` | `HeroKill.S29.DelayedTricks.ImprisonAndLightning` | `PENDING` |
| `CARD_BEACON_FIRE` | `1.0.0` | `B168/B438/B439` | 烽火狼烟（3 张）：群体锦囊，其余存活角色依次出杀否则受 1 点伤 | `EFF_AOE_STRIKE_OR_DAMAGE` | `HeroKill.S29.AoeAndSpecialTricks.Settlement` | `PENDING` |
| `CARD_BORROW_KNIFE` | `1.0.0` | `B438/B439` | 借刀杀人（2 张）：令持实体武器者对射程内目标出杀，否则交出武器 | `EFF_BORROW_KNIFE` | `HeroKill.S29.AoeAndSpecialTricks.Settlement` | `PENDING` |
| `CARD_HARVEST` | `1.0.0` | `B332/B375/B438/B439` | 五谷丰登（2 张）：亮牌池公开选牌，预留威强先手与蝶魂跳选钩子 | `EFF_HARVEST_POOL` | `HeroKill.S29.AoeAndSpecialTricks.Settlement` | `PENDING` |
| `CARD_LIGHTNING` | `1.0.0` | `B111/B438/B439` | 手捧雷（2 张）：延时锦囊，黑桃 2～9 炸 3 点无来源伤，否则传递，无合法接收者留回原主停判防死循环 | `EFF_DELAY_JUDGMENT_LIGHTNING` | `HeroKill.S29.DelayedTricks.ImprisonAndLightning` | `PENDING` |
| `CARD_ARROW_BARRAGE` | `1.0.0` | `B200/B438/B439` | 万箭齐发（1 张）：群体锦囊，其余存活角色依次出闪（支持玉如意）否则受 1 点伤 | `EFF_AOE_DODGE_OR_DAMAGE` | `HeroKill.S29.AoeAndSpecialTricks.Settlement` | `PENDING` |
| `CARD_RECUPERATE` | `1.0.0` | `B438/B439` | 休养生息（1 张）：全员满血禁发，否则令所有未满血存活角色各回 1 血 | `EFF_AOE_HEAL` | `HeroKill.S29.AoeAndSpecialTricks.Settlement` | `PENDING` |
| `CARD_EQUIP_TIGER_TALLY` | `1.0.0` | `B93/B437/B439` | 虎符（2 张）：武器（范围 1），解除出杀次数限制，模拟移出重验已用次数 | `EFF_STAT_ATTACK_RANGE`、`EFF_STAT_UNLIMITED_STRIKE` | `HeroKill.S29.Equipment.WeaponsAndMounts`、`HeroKill.S29.OfficialReplay.S28AAndS28B` | `PENDING` |
| `CARD_EQUIP_JADE_RUYI` | `1.0.0` | `B435/B439` | 玉如意（2 张）：防具，每独立出闪请求可判定 1 次，判红视为虚拟闪 | `EFF_STAT_ARMOR_DEFENSE`、`SKILL_EQUIP_JADE_RUYI` | `HeroKill.S29.Equipment.ArmorAndSpear` | `PENDING` |
| `CARD_EQUIP_YUCHANG_SWORD` | `1.0.0` | `B197/B437/B439` | 鱼肠剑（1 张）：武器（范围 2），攻击杀无视目标实体玉如意与虚拟国色 | `EFF_STAT_ATTACK_RANGE`、`SKILL_EQUIP_YUCHANG_SWORD` | `HeroKill.S29.Equipment.ArmorAndSpear` | `PENDING` |
| `CARD_EQUIP_DRAGON_BLADE` | `1.0.0` | `B437/B439` | 龙鳞刀（1 张）：武器（范围 2），命中免伤改弃目标三区至多 2 张（三区空禁发） | `EFF_STAT_ATTACK_RANGE`、`SKILL_EQUIP_DRAGON_BLADE` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_PANLONG_STAFF` | `1.0.0` | `B437/B439` | 盘龙棍（1 张）：武器（范围 3），攻击杀完全闪避后对单目标追杀 | `EFF_STAT_ATTACK_RANGE`、`SKILL_EQUIP_PANLONG_STAFF` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_BOLANG_HAMMER` | `1.0.0` | `B437/B439` | 博浪锤（1 张）：武器（范围 3），攻击杀被闪避后弃除自身外 2 牌强行命中 | `EFF_STAT_ATTACK_RANGE`、`EFF_STAT_FORBID_DISCARD_SELF`、`SKILL_EQUIP_BOLANG_HAMMER` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_WOLF_MACE` | `1.0.0` | `B437/B439` | 狼牙棒（1 张）：武器（范围 4），最后手牌出杀离手瞬间空手锁 1～3 目标 | `EFF_STAT_ATTACK_RANGE`、`EFF_STAT_EMPTY_HAND_MULTI` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_OVERLORD_BOW` | `1.0.0` | `B437/B439` | 霸王弓（1 张）：武器（范围 5），攻击杀造成实际伤害后弃置目标装备区 1 匹实体坐骑 | `EFF_STAT_ATTACK_RANGE`、`SKILL_EQUIP_OVERLORD_BOW` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_REED_SPEAR` | `1.0.0` | `B436/B439` | 芦叶枪（1 张）：武器（范围 3），2 张手牌转化杀（一红一黑为无色无花色无点数杀） | `EFF_STAT_ATTACK_RANGE`、`SKILL_EQUIP_REED_SPEAR` | `HeroKill.S29.Equipment.ArmorAndSpear` | `PENDING` |
| `CARD_EQUIP_HORSE_CHITU` | `1.0.0` | `B437/B439` | 赤兔（1 张）：进攻坐骑，计算他人距离 -1 | `EFF_STAT_DISTANCE_OFFSET` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_HORSE_HANXUE` | `1.0.0` | `B437/B439` | 汗血宝马（1 张）：进攻坐骑，计算他人距离 -1 | `EFF_STAT_DISTANCE_OFFSET` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_HORSE_WUZHUI` | `1.0.0` | `B437/B439` | 乌骓（1 张）：进攻坐骑，计算他人距离 -1 | `EFF_STAT_DISTANCE_OFFSET` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_HORSE_DILU` | `1.0.0` | `B437/B439` | 的卢（1 张）：防御坐骑，他人计算自身距离 +1 | `EFF_STAT_DISTANCE_OFFSET` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_HORSE_JUEYING` | `1.0.0` | `B437/B439` | 绝影（1 张）：防御坐骑，他人计算自身距离 +1 | `EFF_STAT_DISTANCE_OFFSET` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
| `CARD_EQUIP_HORSE_ZHAOHUANG` | `1.0.0` | `B437/B439` | 爪黄飞电（1 张）：防御坐骑，他人计算自身距离 +1 | `EFF_STAT_DISTANCE_OFFSET` | `HeroKill.S29.Equipment.WeaponsAndMounts` | `PENDING` |
