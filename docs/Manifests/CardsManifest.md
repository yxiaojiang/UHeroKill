# 卡牌跟踪清单（Cards Manifest）

> **核算声明**：演示条目（`DEMO`）与正式待验条目（`PENDING`）均排除在 V1 放行覆盖率之外。Schema 见 [`ManifestSchema.md`](../ManifestSchema.md)。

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

## Step 29A 正式牌表

[正式定义](../../Content/GameData/Cards/official_cards.json) · [牌堆](../../Content/GameData/Decks/official_deck.json) · [逐牌底账与实体映射](S29ADeckLedger.md) · [规则依据](../../.claude/contexts/requirements-2026-12-18.md#L409)

**B439 待手游实机逐张核对**。沿用已采纳暂用表，♠2、♣2 各二，♥Q、♦Q 各三，其余花色点数组合各二。与剔除♠2、♣2的文字描述有差异。S29-A10 保留至实机核对，S29-A09 由 29L 逐项签收。此处自动化链接仅覆盖装载和牌表。

| 稳定 ID | 版本号 | 规则来源 | 文字说明 | 效果处理器引用 | 适用自动化用例 ID | 当前状态 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `CARD_STRIKE` | `1.0.0` | B438、B439、29C | 杀，距离内命中 | EFF_DEAL_DAMAGE | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_DODGE` | `1.0.0` | B438、B439、29C | 闪，窗内抵消 | EFF_NEGATE_ATTACK | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_PEACH` | `1.0.0` | B438、B439、29C | 药，受伤回复或救援 | EFF_HEAL_HP | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_DISMANTLE` | `1.0.0` | B438、B439、29C | 釜底抽薪，三区各弃一例 | EFF_DISCARD_TARGET_CARD | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_SNATCH` | `1.0.0` | B438、B439、29C | 探囊取物，距离一取判定牌 | EFF_TRANSFER_TARGET_CARD | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EX_NIHILO` | `1.0.0` | B438、B439、29C | 无中生有，反制后摸二 | EFF_DRAW_CARDS | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_NULLIFY` | `1.0.0` | B438、B439、29C | 无懈可击，替第三方反制 | EFF_NULLIFY_TRICK | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_DUEL` | `1.0.0` | B438、B439、29G | 决斗，轮流交杀 | EFF_DUEL | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_IMPRISON` | `1.0.0` | B438、B439、29D | 画地为牢，非红桃跳出牌 | EFF_DELAY_JUDGMENT_SKIP_PLAY | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_BEACON_FIRE` | `1.0.0` | B438、B439、29E | 烽火狼烟，逐人交杀 | EFF_AOE_STRIKE_OR_DAMAGE | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_BORROW_KNIFE` | `1.0.0` | B438、B439、29G | 借刀杀人，持械者攻击 | EFF_BORROW_KNIFE | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_HARVEST` | `1.0.0` | B438、B439、29E | 五谷丰登，选一张亮牌 | EFF_HARVEST_POOL | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_LIGHTNING` | `1.0.0` | B438、B439、29D | 手捧雷，黑桃边界炸三 | EFF_DELAY_JUDGMENT_LIGHTNING | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_ARROW_BARRAGE` | `1.0.0` | B438、B439、29E | 万箭齐发，逐人交闪 | EFF_AOE_DODGE_OR_DAMAGE | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_RECUPERATE` | `1.0.0` | B438、B439、29E | 休养生息，各伤者回一 | EFF_AOE_HEAL | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_TIGER_TALLY` | `1.0.0` | B438、B439、29H | 虎符，范围 1，连续杀 | EFF_STAT_ATTACK_RANGE, EFF_STAT_UNLIMITED_STRIKE | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_YUCHANG_SWORD` | `1.0.0` | B438、B439、29H | 鱼肠剑，范围 2，忽略防具 | EFF_STAT_ATTACK_RANGE, SKILL_EQUIP_YUCHANG_SWORD | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_DRAGON_BLADE` | `1.0.0` | B438、B439、29K | 龙鳞刀，范围 2，免伤改弃 | EFF_STAT_ATTACK_RANGE, SKILL_EQUIP_DRAGON_BLADE | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_PANLONG_STAFF` | `1.0.0` | B438、B439、29J | 盘龙棍，范围 3，完全闪避追杀 | EFF_STAT_ATTACK_RANGE, SKILL_EQUIP_PANLONG_STAFF | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_BOLANG_HAMMER` | `1.0.0` | B438、B439、29J | 博浪锤，范围 3，弃二强命 | EFF_STAT_ATTACK_RANGE, EFF_STAT_FORBID_DISCARD_SELF, SKILL_EQUIP_BOLANG_HAMMER | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_WOLF_MACE` | `1.0.0` | B438、B439、29I | 狼牙棒，范围 4，空手锁三人 | EFF_STAT_ATTACK_RANGE, EFF_STAT_EMPTY_HAND_MULTI | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_OVERLORD_BOW` | `1.0.0` | B438、B439、29K | 霸王弓，范围 5，双马选一 | EFF_STAT_ATTACK_RANGE, SKILL_EQUIP_OVERLORD_BOW | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_REED_SPEAR` | `1.0.0` | B438、B439、29I | 芦叶枪，范围 3，两手牌转杀 | EFF_STAT_ATTACK_RANGE, SKILL_EQUIP_REED_SPEAR | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_JADE_RUYI` | `1.0.0` | B438、B439、29H | 玉如意，红判供闪 | EFF_STAT_ARMOR_DEFENSE, SKILL_EQUIP_JADE_RUYI | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_HORSE_CHITU` | `1.0.0` | B438、B439、29H | 赤兔，本人看他人减一 | EFF_STAT_DISTANCE_OFFSET | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_HORSE_HANXUE` | `1.0.0` | B438、B439、29H | 汗血宝马，本人看他人减一 | EFF_STAT_DISTANCE_OFFSET | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_HORSE_WUZHUI` | `1.0.0` | B438、B439、29H | 乌骓，本人看他人减一 | EFF_STAT_DISTANCE_OFFSET | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_HORSE_DILU` | `1.0.0` | B438、B439、29H | 的卢，他人看本人加一 | EFF_STAT_DISTANCE_OFFSET | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_HORSE_JUEYING` | `1.0.0` | B438、B439、29H | 绝影，他人看本人加一 | EFF_STAT_DISTANCE_OFFSET | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
| `CARD_EQUIP_HORSE_ZHAOHUANG` | `1.0.0` | B438、B439、29H | 爪黄飞电，他人看本人加一 | EFF_STAT_DISTANCE_OFFSET | `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`、`HeroKill.S29A.OfficialDeck.Entities` | `PENDING` |
