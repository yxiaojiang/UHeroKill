# 卡牌跟踪清单（Cards Manifest）

> **核算声明**：下表当前仅含 Step 02 机制演示条目（`DEMO`），不充抵 V1 放行所需的 `100%` 正式牌表覆盖率。正式牌表定稿后在此追加 `PENDING`/`APPROVED` 条目。Schema 见 [`ManifestSchema.md`](../ManifestSchema.md)。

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
