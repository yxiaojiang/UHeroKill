# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建） | 纯 C++ 规则核心（仅依赖 UE `Core`）：已落盘卡牌/牌表、PCG32、七大区域、洗牌发摸弃与弃牌回收。英雄定义、玩家状态与双座位对局已落盘（`HeroKillHeroDefinition`、`HeroKillPlayerState`、`HeroKillBattle`） | 直接读 `Source/HeroKillCore/Public/` |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 27） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与简单电脑对手调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：已落盘 `HeroKill.S01.*`～`HeroKill.S09.*` 无头用例，测试覆盖到 `HeroKill.S09.*`（英雄加载与双座位对局初始化） | 直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（已建，库自 Step 26） | Runtime 数据模块（依赖 `Core`/`HeroKillCore`/`Json`）：已落盘规则/卡牌/牌表/英雄 JSON 整批原子校验与只读快照（`HeroKillGameDataLoader`/`HeroKillHeroJson`/`Store`）。英雄运行时模型在 Core，本模块只负责加载。`SQLiteCore` 待 Step 26 | 直接读 `Source/HeroKillData/Public/StaticData/` |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁白名单脚本（`BuildPanelServer.py`、`Ue5Tool.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |
