# SessionBrief — HeroKill

- **更新日期**　2026-12-17
- **当前阶段**　第六阶段 Step 25 启动。Step 23、Step 24 均已通过第 2 轮 L2 独立复审并完成单步提交与 CRDocs 归档。
- **审查入口**　当前活动交接见 [CRDocs/STATUS.md](../CRDocs/STATUS.md)，Step 24 完整证据见 [Step24 归档](../CRDocs/archive/2026-12-17_Step24_印槽装卸隔离与主辅印绑定审核/INDEX.md)，详细验收口径见 [Plan.md](Plan.md)。

## 当前目标

继续完成 Windows x64 离线单人卡牌游戏 HeroKill。Step 25 聚焦英雄自带技能、主印授予技能与辅印修正的跨来源四象限联动，以及等价辅槽交换不变性；先在 `Seals/` 独立承载 `NumericParam`、`QuotaCostCondition`、`AppendedSubEffect` 三类修正的运行时结算，再复用既有技能注册、效果预检、概率流水线和事件预算。正式内容放行、持久化与界面仍按后续步骤验收，演示夹具不替代正式清单覆盖率。

## 已关闭的风险与里程碑

- Step 01～22 已完成工程骨架、牌区守恒、回合、攻防、定点概率、七级漏斗、统一出牌响应、技能注册与触发型装备回归，第五阶段已归档。
- Step 23 完成主辅印静态定义、品质等级表、英雄范围、互斥/同名策略和四类修正加载校验；第 2 轮独立复跑 114/114 通过并以 `a01aa19` 收口。
- Step 24 完成候选配装原子校验、主辅槽类别/容量/英雄限制、来源锚点、同名策略、孤儿辅印 `Inactive: TargetSkillMissing`、主印换级确认锁定、`Scope::Target` 运行态/预览态一致性及 `S19B-D01` 出队与确认双点重验；第 2 轮独立复跑 121/121 通过，`S24-R1-01`～`04` 全部 `RESOLVED`，已归档。

## Step 25 实施约束与风险

1. 三类辅印修正须沿用 Step 24 的绑定来源与确定性排序，不改变英雄自带技能、主印授予技能和其他槽位的计次、费用与随机流；跨来源组合需覆盖双方成败、目标存活和目标阵亡后的后续判定。
2. 等价辅槽交换前后必须逐项比较最终阈值、数值结果、事件顺序、费用、限次和有效分母；独立/合并/覆盖三种同名策略均不得受装配顺序影响。
3. `HeroKillSkillExecutor.cpp` 当前 990 行，`HeroKillSkillRegistry.cpp` 当前 952 行，新增辅印运行时逻辑优先放在 `Source/HeroKillCore/{Public,Private}/Seals/`，避免突破 1000 行预警线；必要接入点保持最小。
4. 每轮交接继续执行中文注释、UE 5.4.3 编译、全量无头回归（含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`）、行数扫描与工作/暂存区 `git diff --check`。

## 下一步

先读取并补齐 Step 25 活动 CRDocs，评估 `Seals/` 与现有效果流水线的最小接入面，再实现三类修正和 `HeroKill.S25.*` 回归；完成五项硬门禁后交 L2 独立复审。持久化从 Step 26 开始，桌面 UI 与正式内容/发布包验收按计划后移。
