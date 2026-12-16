# Seals 模块上下文

## 当前状态

Step 23 执行者实现已完成并交接第 1 轮 L2 独立审核。`HeroKillGameDataLoader` 已将主印、辅印纳入只读快照，包含品质/等级连续性、作用域、英雄范围、主印授予技能和辅印四类修正校验；运行时装配尚未开始。Step 22 的 `S19B-D01` 主印来源实时绑定仍延期至 Step 24。

## Step 23 边界

- `HeroKillCore/Public/Seals/` 与 `Private/Seals/` 已承载纯 C++ 值模型、枚举、固定品质等级表和四类修正结构。
- `HeroKillData` 已负责主印/辅印 JSON 的路径安全、版本作用域一致性、字段类型、等级连续性、引用和修正参数原子校验，并在整批无诊断时原子发布。
- `Probability` 修正复用现有万分比流水线的数据契约。`NumericParam`、`QuotaCostCondition`、`AppendedSubEffect` 先以结构化值保存，Step 24 再接入运行时绑定和应用。
- 主印定义需要表达授予技能、适用英雄、互斥组、同名策略和品质等级参数。辅印修正统一保存 `Scope + Target + Kind + Parameter + Op + Value + Priority + ModifierId` 八元组。

## 依赖和风险

`HeroKillSkillExecutor.cpp` 当前 984 行，`HeroKillSkillRegistry.cpp` 当前 943 行。Step 23 不向这两个文件追加印解析和装配分支。现有 `FHeroKillSkillDefinition`、`FHeroKillProbModifier` 与 `HeroKillData` 分段加载器是只读依赖。正式主辅印清单仍是 DEMO，不能把演示覆盖率写成正式 V1 覆盖率。

## 计划入口

Step 23 已完成上述结构、原子发布与 `HeroKill.S23.*` 最低/最高等级、越界等级、未知引用、四类修正和失败保旧快照回归。下一步是 Reviewer 独立审核；审核通过后再进入 Step 24 的槽位与实时绑定实现。
