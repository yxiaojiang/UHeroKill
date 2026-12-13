# 主印与辅印跟踪清单（Seals Manifest）

> **核算声明**：下表当前仅含 Step 02 机制演示条目（`DEMO`），不充抵 V1 放行所需的 `100%` 正式主辅印覆盖率。正式主辅印定稿后在此追加 `PENDING`/`APPROVED` 条目。Schema 见 [`ManifestSchema.md`](../ManifestSchema.md)。

| 稳定 ID | 版本号 | 规则来源 | 文字说明 | 效果处理器引用 | 适用自动化用例 ID | 当前状态 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `MSEAL_DEMO_AEGIS` | `0.1.0-demo` | `Step02-Demo` | 演武护盾主印（1/5 级）：授予技能 `SKILL_DEMO_SEAL_GRANTED_SHIELD`，同名策略 `Reject` | `SKILL_DEMO_SEAL_GRANTED_SHIELD` | `HeroKill.S02.DemoGameDataSchemaAndRefs` | `DEMO` |
| `SSEAL_DEMO_PROB_BOOST` | `0.1.0-demo` | `Step02-Demo` | 演武增率辅印（概率修正）：为 `SKILL_DEMO_PROB_EXTRA_DMG` 触发阈值 +1500 bp | `MOD_DEMO_PROB_ADD_1500`（目标 `SKILL_DEMO_PROB_EXTRA_DMG`） | `HeroKill.S02.DemoGameDataSchemaAndRefs` | `DEMO` |
| `SSEAL_DEMO_VALUE_BOOST` | `0.1.0-demo` | `Step02-Demo` | 演武增益辅印（数值参数修正）：为 `SKILL_DEMO_ONCE_DRAW` 摸牌数 `DrawCount` +1 | `MOD_DEMO_DRAW_ADD_1`（目标 `SKILL_DEMO_ONCE_DRAW`） | `HeroKill.S02.DemoGameDataSchemaAndRefs` | `DEMO` |
| `SSEAL_DEMO_LIMIT_BOOST` | `0.1.0-demo` | `Step02-Demo` | 演武增次辅印（限次/费用/条件修正 `QuotaCostCondition`）：为 `SKILL_DEMO_ONCE_DRAW` 每回合限次 +1 | `MOD_DEMO_LIMIT_ADD_1`（目标 `SKILL_DEMO_ONCE_DRAW`） | `HeroKill.S02.DemoGameDataSchemaAndRefs` | `DEMO` |
| `SSEAL_DEMO_EXTRA_EFFECT` | `0.1.0-demo` | `Step02-Demo` | 演武追摸辅印（追加子效果 `AppendedSubEffect`）：`SKILL_DEMO_SEAL_GRANTED_SHIELD` 触发成功（`OnSuccess`）时调用 `EFF_DRAW_CARDS`（`DrawCount = 1`）追加摸 1 张牌 | `EFF_DRAW_CARDS`（`MOD_DEMO_ON_SHIELD_DRAW`，`DrawCount = 1`） | `HeroKill.S02.DemoGameDataSchemaAndRefs` | `DEMO` |
