# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

当前实现基线为 Step 19A（已通过 L2 独立审核）。下一步按 `HK-CORE-002` §3 实施 Step 19B。[定稿](../../PlanDocs/HK-CORE-002/PROPOSAL.md) · [开发计划](../Plan.md)

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建） | 纯 C++ 规则核心（仅依赖 UE `Core`）：已落盘卡牌、随机流、七大区域、英雄、双座位对局与六阶段回合。Step 19A 已收口统一行动与响应入口、跨挂起事件预算与完整超限诊断、实时装备属性派生、共用濒死救援集合及判定回收/内部故障封口。万分比概率、漏斗统计及技能注册表已落盘 | 直接读 `Source/HeroKillCore/Public/` |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 27） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与简单电脑对手调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：已落盘 `HeroKill.S01.*`～`HeroKill.S19A.*` 共 65 项无头用例，覆盖基础规则、概率统计、技能注册及 19A 全套加固与诊断回归 | 直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（已建，库自 Step 26） | Runtime 数据模块（依赖 `Core`/`HeroKillCore`/`Json`）：已落盘规则/卡牌/牌表/英雄 JSON 整批原子校验与只读快照。可选万分比字段校验已落盘（`HeroKillPermyriadJson`），旧演示文件缺字段仍能通过。技能 JSON 整批校验已落盘（`HeroKillSkillJson`），演示技能仍能加载。`SQLiteCore` 待 Step 26 | 直接读 `Source/HeroKillData/Public/StaticData/` |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁白名单脚本（`BuildPanelServer.py`、`Ue5Tool.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |
