# 原子时刻模块当前态

2026-12-22 · 006 第 3 轮 CONVERGED，用户采纳并要求更新计划、归档及提交。当前业务仍验收至 28B（e9f2c18，174/174），28C 未实施。005 第 3 轮也已 CONVERGED 并采纳，正式编号与下一步以 [Plan](../Plan.md) 为准。旧单页 28C 已由 006 的 12 点替代。

[架构说明](../../docs/GameAtomicMoments.md) · [定稿与终审提醒](../../PlanDocs/HK-CORE-006/STATUS.md) · [12 步任务](../../PlanDocs/HK-CORE-006/README.md) · [时刻目录](../../PlanDocs/HK-CORE-006/CATALOG.md) · [对象反查](../../PlanDocs/HK-CORE-006/MAPPING.md) · [源码及旧验收](../../PlanDocs/HK-CORE-006/TRACE.md) · [执行契约](../../PlanDocs/HK-CORE-006/GUIDE.md)

- 进度：下一获准实施点 28C-01。先按批准基线盘点所有真实写入点和恢复点；保全未审 Step 29 候选。12 个独立 L2，05-A～F 串行共一次 L2。
- 规则：全场事实关系与效果对象分离，先完整提交，再派发所有合格来源。明文专项先行；普通同窗归属席起逆时针，每人强制优先。每个事件子树先结清，父动作才继续。机会状态、父子帧归属、请求重新签发、实时重验及概率一次性消费必须可定位。B437 动态两弃、复仇实际独立技能伤害、反击限定杀/决斗正伤为核心回归。
- 现有切入点：CardZoneManager、EquipmentPlay、HandEmptyFacts（空手专门通知）；SkillRegistry、SkillChain、SkillCombatHooks、SkillDamageAndPhaseHooks（包括旧字符串和攻受关系）；SkillExecutor、SkillEffects、EventStack、EventResumeRouter（单例续体及恢复）；TurnFlow、DrawRecycle、StrikePlay、DamagePlay、Judgment 等业务入口；SealRuntime、ProbPipeline、Funnel（辅印和概率）。精确入口见各任务单及 TRACE。
- 终审提醒：05.26 规则 JSON 自登记保留处理号及牌效果引用亦须拒绝；另编 Shipping 验新增测试注入剔除，若环境不足记录未验由 39 核销。05/12 实测运行成本和 256 预算余量。旧 174 名与有效覆盖全保留，S19 排序有据迁移、S21 末项限制保留。
- 证据边界：静态终审校对 164 项、159 行矩阵、101 对象双向映射。尚无 28C 运行回归成绩。正式数据及玩法按 [005 29A～32K](../../PlanDocs/HK-CORE-005/README.md) 实接复验。29K 真实龙鳞刀、32C 正式 M07 强运、32J 全场回填，31D/H、32F/G/J 实接 09.02 A～E。
