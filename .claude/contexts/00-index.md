# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建） | 纯 C++ 规则核心（仅依赖 UE `Core`）：Step 01 已落盘模块入口与 `FHeroKillCoreHealth` 健康检查；后续承载七区守恒、事件响应栈、PCG32 与主辅印结算 | 骨架阶段，直接读 `Source/HeroKillCore/Public/` |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 27） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与简单电脑对手调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：已落盘 `HeroKill.S01.CoreLoads` 与 `HeroKill.S02.*`（含 `Json` 私有依赖校验演示夹具） | 骨架阶段，直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（库自 Step 26） | 版本化 JSON 整批原子校验与只读快照、`SQLiteCore` 本地持久化与备份恢复（待 Step 04 创建） | 待建模块后补齐 |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁白名单脚本（`BuildPanelServer.py`、`Ue5Tool.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |
