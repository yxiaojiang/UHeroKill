# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01 | 纯 C++ 规则核心：卡牌七区与唯一移牌入口、事件响应栈、PCG32 随机与万分比概率、英雄技能与主辅印结算（待 Step 01 创建） | 待建模块后补齐 |
| `HeroKill` | `Source/HeroKill/` | Step 01（UI 自 Step 27） | 主游戏模块：`UGameInstanceSubsystem` 对局桥接、UMG/Slate 桌面界面、简单电脑对手调度（待 Step 01 创建） | 待建模块后补齐 |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01 | Editor 专属 `AutomationTest` 模块：单步无头回归、10 万次守恒/概率压测与 1000 局模拟（待 Step 01 创建） | 待建模块后补齐 |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（库自 Step 26） | 版本化 JSON 整批原子校验与只读快照、`SQLiteCore` 本地持久化与备份恢复（待 Step 04 创建） | 待建模块后补齐 |
| `Tools` | `Tools/` | 已初始化（待 Step 01 修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/打包白名单脚本（现有 `BuildPanelServer.py` 待 Step 01 修复布尔字面量） | 直接读 `Tools/Scripts/` |
