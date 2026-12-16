# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

当前实现基线为 Step 22（2026-12-16 通过第 1 轮 L2 独立复审，110/110 无头用例通过）。第五阶段已归档，当前进入 Step 23（主印与辅印定义加载、品质等级表、绑定作用域与四类修正模型）。[开发计划](../Plan.md)

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建） | 纯 C++ 规则核心（仅依赖 UE `Core`）：已落盘卡牌、随机流、七大区域、英雄、双座位对局、六阶段回合、统一行动响应与跨挂起预算。Step 19B～22 已完成技能派发、主动/被动发动、实时光环、底牌转化、装备触发与装备来源注销。Step 23 的印修正优先放入 `Seals/`，不继续扩展临界行数文件 | 直接读 `Source/HeroKillCore/Public/` |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 27） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与简单电脑对手调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：已落盘 `HeroKill.S01.*`～`HeroKill.S22.*` 共 110 项无头用例，Step 23 将补充主辅印加载、等级和四类修正模型用例 | 直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（已建，库自 Step 26） | Runtime 数据模块（依赖 `Core`/`HeroKillCore`/`Json`）：加载器已按规则/卡牌/牌表/共用读取职责拆分，支持强类型技能 `cost`/`params` 与防溢出校验、整批原子校验与只读快照。`SQLiteCore` 待 Step 26 | 直接读 `Source/HeroKillData/Public/StaticData/` |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁白名单脚本（`BuildPanelServer.py` 已补本机带端口 `Host` 校验，`Ue5Tool.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |

| `Seals` | `Source/HeroKillCore/Public/Seals/`、`Source/HeroKillCore/Private/Seals/`、`Source/HeroKillData/` | Step 23（当前） | 主印与辅印静态定义、品质等级、作用域和四类修正模型。当前仅有 Step 02 JSON 演示文件，Step 23 先完成纯值模型与原子加载校验，后续 Step 24 接入槽位装卸与实时绑定 | [`seals.md`](seals.md) |
