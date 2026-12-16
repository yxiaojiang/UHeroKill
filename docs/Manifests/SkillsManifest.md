# 技能跟踪清单（Skills Manifest）

> **核算声明**：下表当前仅含 Step 02 机制演示条目（`DEMO`），不充抵 V1 放行所需的 `100%` 正式技能覆盖率。正式技能定稿后在此追加 `PENDING`/`APPROVED` 条目。Schema 见 [`ManifestSchema.md`](../ManifestSchema.md)。

| 稳定 ID | 版本号 | 规则来源 | 文字说明 | 效果处理器引用 | 适用自动化用例 ID | 当前状态 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `SKILL_DEMO_CONVERT_STRIKE` | `0.1.0-demo` | `Step02-Demo` | 演武化杀：主动转化技能，将 1 张红牌视为演武杀打出 | `EFF_VIRTUAL_CARD_CONVERT` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical` | `DEMO` |
| `SKILL_DEMO_ONCE_DRAW` | `0.1.0-demo` | `Step02-Demo` | 演武蓄势：主动限次技能，每回合限 1 次，弃 1 牌摸 2 牌 | `EFF_DRAW_CARDS` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.HERO_DEMO_STRATEGIST.OnceDrawAndTurnReset` | `DEMO` |
| `SKILL_DEMO_PROB_EXTRA_DMG` | `0.1.0-demo` | `Step02-Demo` | 演武暴击：可选概率技能（先询问后判定，基础 3500/10000），命中伤害 +1 | `EFF_MODIFY_DAMAGE` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical` | `DEMO` |
| `SKILL_DEMO_SEAL_GRANTED_SHIELD` | `0.1.0-demo` | `Step02-Demo` | 演武印盾：主印授予可选概率技能（基础 5000/10000），受伤时减伤 1 点 | `EFF_REDUCE_DAMAGE` | `HeroKill.S02.DemoGameDataSchemaAndRefs` | `DEMO` |
| `SKILL_DEMO_EQUIP_FOLLOWUP` | `0.1.0-demo` | `Step02-Demo` | 演武连击：触发型武器技能，演武杀被抵消后可弃 1 牌再追击 | `EFF_FOLLOWUP_STRIKE` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.ReplaceAndFollowup` | `DEMO` |
