# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

已采纳 [HK-CORE-004](../../PlanDocs/HK-CORE-004/STATUS.md)、[HK-CORE-006](../../PlanDocs/HK-CORE-006/STATUS.md)、[HK-CORE-005](../../PlanDocs/HK-CORE-005/STATUS.md) 及 **[HK-CORE-007](../../PlanDocs/HK-CORE-007/STATUS.md)**（路线 B-Clean），[正式计划](../Plan.md) 更新为 **85 点（35 已验收、50 待执行）**，以 `M0 + M1～M6` 替代原 `28C-01～12`（完整承接 006 159 行 + 005 573 行 = 732 行验收与 174 项既有回归）。**已验收至 Step 28B（`e9f2c18`）、Step M0（`d565416`）、Step M1（`496fcf7`）与 Step M2**（2026-12-23 第 3 轮 L2 `APPROVED`，独立全量 265/265 全绿，`StaticGuard` 0 错 0 警）。当前活跃焦点为 **Step M3｜回合六阶段、唯一移牌写点与支付前只读预检（L2）**。M6 独审通过切流拆旧后进入 29A。[需求](requirements-2026-12-18.md) · [已采纳决定](../../PlanDocs/DECISIONS.md) · [174 测试迁移台账](../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) · [原子时刻架构](../../docs/GameAtomicMoments.md)。

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建，M1/M2 新增 `Kernel/` 与 `HeroKillSkillCapabilityQuery`） | 纯 C++ 规则核心（仅依赖 UE `Core`）：既有旧战斗基线（28B）零改动保全；隔离目录 `Kernel/`（21 文件全 `< 800` 行）已完成 M1 试点与 M2 164 项原子时刻目录、强类型事实模型、全场监听注册表、B68 调度器与 12 类帧受控嵌套内核，并落地 N1 三方共用中立能力查询 | [`atomic-moments.md`](atomic-moments.md) |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 34） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与双档战术 AI 调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：当前 Step M2 终审基线共 **265 项**无头用例（174 项 28B 旧基线零改动 + 8 项 M1 `KP01`～`08` + 77 项 `S28C01`～`05` + 6 项 `M2` 迁移回归，含 `S19B.Fuzz.RandomActionsInvariant`） | 直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（已建，库自 Step 26） | Runtime 数据模块（依赖 `Core`/`HeroKillCore`/`Json`/`SQLiteCore`）：支持强类型技能、主辅印与养成经济严格配表整批原子校验（强制主/辅印定义表），Step 27 已验收 V1→V2 分版本迁移、历史只读保护、养成经济/商店/B30 调试与双人非模拟 `BattleId` 幂等单事务结算 | 直接读 `Source/HeroKillData/Public/` |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁/静态红线检查白名单脚本（`BuildPanelServer.py` 已补本机带端口 `Host` 校验及 Step M0 早期 403/404 `drain_bounded_body` 防 WinError 10053 竞态，`Ue5Tool.py`、`StaticGuard.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |

| `Seals` | `Source/HeroKillCore/Public/Seals/`、`Source/HeroKillCore/Private/Seals/`、`Source/HeroKillData/` | Step 23～25 已验收 | 主辅印定义、槽位隔离绑定、孤儿诊断、`NumericParam`/`QuotaCostCondition`/`AppendedSubEffect` 运行时结算、四象限联动与等价辅槽交换不变性已验收 | [`seals.md`](seals.md) |
