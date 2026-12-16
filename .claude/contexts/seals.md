# Seals 模块上下文

## 当前状态

Step 23 已开始。项目已有 `Content/GameData/Seals/Main/demo_main_seals.json` 和 `Content/GameData/Seals/Support/demo_support_seals.json`，但现有 `HeroKillGameDataLoader` 尚未把主印、辅印纳入快照，也没有运行时装配模型。Step 22 的 `S19B-D01` 主印来源实时绑定延期项在本步开始处理。

## Step 23 边界

- `HeroKillCore/Public/Seals/` 与 `Private/Seals/` 承载纯 C++ 值模型、枚举、等级表解析后的不可变定义和四类修正结构。
- `HeroKillData` 负责主印/辅印 JSON 的路径安全、版本作用域一致性、字段类型、等级连续性、引用和修正参数原子校验。
- `Probability` 修正复用现有万分比流水线的数据契约。`NumericParam`、`QuotaCostCondition`、`AppendedSubEffect` 先以结构化值保存，Step 24 再接入运行时绑定和应用。
- 主印定义需要表达授予技能、适用英雄、互斥组、同名策略和品质等级参数。辅印修正统一保存 `Scope + Target + Kind + Parameter + Op + Value + Priority + ModifierId` 八元组。

## 依赖和风险

`HeroKillSkillExecutor.cpp` 当前 984 行，`HeroKillSkillRegistry.cpp` 当前 943 行。Step 23 不向这两个文件追加印解析和装配分支。现有 `FHeroKillSkillDefinition`、`FHeroKillProbModifier` 与 `HeroKillData` 分段加载器是只读依赖。正式主辅印清单仍是 DEMO，不能把演示覆盖率写成正式 V1 覆盖率。

## 计划入口

先增加 `Seals` 结构和加载结果，再在 `HeroKillGameDataSnapshot` 中原子发布主印/辅印表，最后补 `HeroKill.S23.*` 的最低/最高等级、越界等级、未知引用、四类修正和失败保旧快照用例。每一步完成后运行 `git diff --check`、UE 编译与全量无头回归，并按 CRDocs 交接。
