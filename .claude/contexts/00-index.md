# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

当前已验收基线为 Step 25（130/130）。旧 Step 26 第 3 轮 L2 复审仍有两项 P1 挂起在工作区，用户已暂停整改。按[2026-12-18～12-20 需求对齐纪要](requirements-2026-12-18.md)，**A～E 全组需求（至 B441、C9、D7、E4）已 100% 对齐收官**，当前等待用户授权启动 `PlanDocs` 架构与开发计划重排提案。下表为现有模块实现与历史计划入口。[开发计划](../Plan.md)

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建） | 纯 C++ 规则核心（仅依赖 UE `Core`）：已落盘卡牌、随机流、七大区域、英雄、双座位对局、六阶段回合、统一行动响应与跨挂起预算。Step 19B～25 已完成技能派发、发动时点、转化、触发型装备、主辅印装卸绑定与三类修正运行时联动；核心保持零数据库/路径依赖 | 直接读 `Source/HeroKillCore/Public/` |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 27） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与简单电脑对手调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：Step 25 验收基线共 130 项无头用例，含 9 项 `HeroKill.S25.*` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant` | 直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（已建，库自 Step 26） | Runtime 数据模块（依赖 `Core`/`HeroKillCore`/`Json`）：加载器已按规则/卡牌/牌表/共用读取职责拆分，支持强类型技能与主辅印校验、整批原子切换与只读快照。Step 26 启用 `SQLiteCore` 落盘 `%LOCALAPPDATA%\HeroKill\player.db` 与备份恢复 | 直接读 `Source/HeroKillData/Public/` |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁白名单脚本（`BuildPanelServer.py` 已补本机带端口 `Host` 校验，`Ue5Tool.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |

| `Seals` | `Source/HeroKillCore/Public/Seals/`、`Source/HeroKillCore/Private/Seals/`、`Source/HeroKillData/` | Step 23～25 已验收 | 主辅印定义、槽位隔离绑定、孤儿诊断、`NumericParam`/`QuotaCostCondition`/`AppendedSubEffect` 运行时结算、四象限联动与等价辅槽交换不变性已验收 | [`seals.md`](seals.md) |
