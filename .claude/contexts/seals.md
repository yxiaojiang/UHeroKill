# Seals 模块上下文

## 已验收基线

Step 23 于 2026-12-17 通过第 2 轮 L2 独立复审，114/114 无头用例通过；Step 24 于同日通过第 2 轮 L2 独立复审，121/121 通过，均已完成独立提交与 CRDocs 归档。[Step 24 归档](../../CRDocs/archive/2026-12-17_Step24_印槽装卸隔离与主辅印绑定审核/INDEX.md)

- `HeroKillCore/Public/Seals/` 与 `Private/Seals/` 承载主辅印定义、等级、作用域、来源锚点、槽位装配与绑定诊断。主辅印等级通过安全查表读取；默认印路径兼容旧版无印夹具，自定义缺失文件明确报错。
- `HeroKillData` 负责 JSON 元数据、等级连续性、技能/英雄/谓词/效果引用及运算符校验，整批失败不替换旧快照。
- Step 24 已闭环槽位容量/类别/英雄限制/互斥/同名策略、主印换级确认锁定、英雄自带与主印授予技能绑定、`Scope::Target` 运行态与预览态一致、孤儿 `Inactive: TargetSkillMissing` 诊断，以及 `S19B-D01` 出队/确认双点实时来源校验。

## Step 25 当前入口

- 当前目标是跨来源四象限联动与等价辅槽交换不变性。辅印 `NumericParam`、`QuotaCostCondition`、`AppendedSubEffect` 三类修正的运行时结算优先独立放在 `Seals/`，复用既有技能注册、效果预检、概率流水线和事件预算。
- 绑定顺序固定为英雄自带技能、主印授予技能、辅印来源；`Target` 只接受判定前锁定的目标座位。跨来源回归须验证双方成败、目标存活/阵亡、费用、限次、事件顺序和三路随机流均不发生非预期消耗。
- 等价辅槽交换必须保持最终阈值、数值结果、追加效果、日志和有效分母一致；独立/合并/覆盖策略按稳定来源键排序，不依赖装配先后。
- `HeroKillSkillExecutor.cpp` 当前 990 行，`HeroKillSkillRegistry.cpp` 当前 952 行；新增逻辑不得直接堆入这两个文件，必要接入点保持最小。

## 相关入口

- `HeroKillSealLoadout.*`：候选配装、槽位原子提交、主印等级与来源锚点。
- `HeroKillSealBinding.cpp`：技能 ID/标签/主槽绑定、作用域匹配、诊断与概率修正收集。
- `HeroKillBattle.*`：对局内印快照、辅印修正接入点和挂起判定的上下文。
- `HeroKillS24SealLoadoutTest.cpp`：Step 24 回归夹具；Step 25 新增用例应保持单文件职责清晰并优先在独立测试文件或 `Seals/` 测试辅助中承载。
