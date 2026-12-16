# 英雄跟踪清单（Heroes Manifest）

> **核算声明**：下表当前仅含 Step 02 机制演示条目（`DEMO`），不充抵 V1 放行所需的 `100%` 正式英雄覆盖率。正式英雄定稿后在此追加 `PENDING`/`APPROVED` 条目。Schema 见 [`ManifestSchema.md`](../ManifestSchema.md)。

| 稳定 ID | 版本号 | 规则来源 | 文字说明 | 效果处理器引用 | 适用自动化用例 ID | 当前状态 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `HERO_DEMO_VANGUARD` | `0.1.0-demo` | `Step02-Demo` | 演武先锋（4 血）：自带转化技能与概率增伤技能，验证多技能协同 | `SKILL_DEMO_CONVERT_STRIKE`、`SKILL_DEMO_PROB_EXTRA_DMG` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical` | `DEMO` |
| `HERO_DEMO_STRATEGIST` | `0.1.0-demo` | `Step02-Demo` | 演武谋士（3 血）：自带限次摸牌技能，验证限次重置与辅印数值/次数修正 | `SKILL_DEMO_ONCE_DRAW` | `HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S22.HERO_DEMO_STRATEGIST.OnceDrawAndTurnReset` | `DEMO` |
