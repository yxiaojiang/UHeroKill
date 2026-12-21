# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

已采纳 [HK-CORE-004](../../PlanDocs/HK-CORE-004/STATUS.md)，[计划](../Plan.md) 增设 28A、28B。**已验收至 Step 28A**（Step 28 第 2 轮 L2 `APPROVED`，145/145；Step 28A 由用户裁定跳过第 6 轮独立复审后置为 `APPROVED`，送审自测 154/154，提交 `d18f28d`）。静态红线检查任务第 1 轮 `L1` 已 `APPROVED` 并归档，[CRDocs](../../CRDocs/STATUS.md) 为 `IDLE`。下一步待用户决定是否进入 Step 28B。需求见[对齐纪要](requirements-2026-12-18.md)，顺序见[已采纳决定](../../PlanDocs/DECISIONS.md)。

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建） | 纯 C++ 规则核心（仅依赖 UE `Core`）：已落盘卡牌、随机流、七大区域、英雄、2～7 人双阵营环形对局（B81/B83/B132/修订版 B76）、六阶段回合、统一行动响应与跨挂起预算。Step 27 抽离单将双模式校验；Step 28 完成多人全链路与技能注册拆分；Step 28A 已落地栈顶恢复、嵌套判定与六阶段挂起，并由用户裁定置为 APPROVED；28B 继续统一响应与观察者视图 | 直接读 `Source/HeroKillCore/Public/` |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 34） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与双档战术 AI 调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：Step 28A 送审基线共 154 项无头用例，含 10 项 `HeroKill.S26.*`、3 项 `HeroKill.S27.*`、2 项 `HeroKill.S28.*`、9 项 `HeroKill.S28A.*` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant` | 直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（已建，库自 Step 26） | Runtime 数据模块（依赖 `Core`/`HeroKillCore`/`Json`/`SQLiteCore`）：支持强类型技能、主辅印与养成经济严格配表整批原子校验（强制主/辅印定义表），Step 27 已验收 V1→V2 分版本迁移、历史只读保护、养成经济/商店/B30 调试与双人非模拟 `BattleId` 幂等单事务结算 | 直接读 `Source/HeroKillData/Public/` |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁/静态红线检查白名单脚本（`BuildPanelServer.py` 已补本机带端口 `Host` 校验，`Ue5Tool.py`、`StaticGuard.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |

| `Seals` | `Source/HeroKillCore/Public/Seals/`、`Source/HeroKillCore/Private/Seals/`、`Source/HeroKillData/` | Step 23～25 已验收 | 主辅印定义、槽位隔离绑定、孤儿诊断、`NumericParam`/`QuotaCostCondition`/`AppendedSubEffect` 运行时结算、四象限联动与等价辅槽交换不变性已验收 | [`seals.md`](seals.md) |
