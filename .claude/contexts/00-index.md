# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

当前实现基线为 Step 19B（已通过 L2 独立复审）。下一步进入 Step 20（主动/被动/强制/可选先确认发动时点与双模式限次重置）。[开发计划](../Plan.md)

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建） | 纯 C++ 规则核心（仅依赖 UE `Core`）：已落盘卡牌、随机流、七大区域、英雄、双座位对局、六阶段回合、统一行动响应与跨挂起预算。Step 19B 已收口数据驱动统一出牌派发（`FHeroKillCardPlayDispatcher`）、脱敏选牌、按定义回复的濒死救援及技能费用防溢出实时双点重验；万分比概率、漏斗统计及技能注册表已落盘 | 直接读 `Source/HeroKillCore/Public/` |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 27） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与简单电脑对手调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：已落盘 `HeroKill.S01.*`～`HeroKill.S19B.*` 共 71 项无头用例，覆盖基础规则、概率统计、技能双点重验、19A 加固及 19B 30 局固定种子随机压测 | 直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（已建，库自 Step 26） | Runtime 数据模块（依赖 `Core`/`HeroKillCore`/`Json`）：加载器已按规则/卡牌/牌表/共用读取职责拆分，支持强类型技能 `cost`/`params` 与防溢出校验、整批原子校验与只读快照。`SQLiteCore` 待 Step 26 | 直接读 `Source/HeroKillData/Public/StaticData/` |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁白名单脚本（`BuildPanelServer.py` 已补本机带端口 `Host` 校验，`Ue5Tool.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |
