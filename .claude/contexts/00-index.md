# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

已采纳 [HK-CORE-004](../../PlanDocs/HK-CORE-004/STATUS.md)、[HK-CORE-006](../../PlanDocs/HK-CORE-006/STATUS.md)、[HK-CORE-005](../../PlanDocs/HK-CORE-005/STATUS.md) 及 **[HK-CORE-007](../../PlanDocs/HK-CORE-007/STATUS.md)**（路线 B-Clean），[正式计划](../Plan.md) 更新为 **85 点（37 已验收、48 待执行）**，以 `M0 + M1～M6` 替代原 `28C-01～12`（完整承接 006 159 行 + 005 573 行 = 732 行验收与 174 项既有回归）。**已验收至 Step 28B（`e9f2c18`）、Step M0（`d565416`）、Step M1（`496fcf7`）、Step M2（`9e18089`）、Step M3（`b7611e6`）、Step M4（`0da850e`）、M1～M4 内核跨阶段加固（`37d3cdf`，376/376）及 HK-CORE-008 第一段（`6edabc0`，2026-12-25 第 2 轮 L2 `APPROVED`，独立全量 390/390，`008-R1-01`～`03` 全核销，`StaticGuard` 0 错 0 警）。** 当前启动 HK-CORE-008 第二段（A6、B1/B2、A7），整改通过独审后仍待用户启动 M5。M6 独审通过切流拆旧后进入 29A。[需求](requirements-2026-12-18.md) · [已采纳决定](../../PlanDocs/DECISIONS.md) · [174 测试迁移台账](../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) · [原子时刻架构](../../docs/GameAtomicMoments.md)。

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建，M1～M4 新增 `Kernel/` 与 `HeroKillSkillCapabilityQuery`） | 纯 C++ 规则核心（仅依赖 UE `Core`）：既有旧战斗基线（28B）零改动保全；隔离目录 `Kernel/`（50 文件全部 `< 1000` 行，已拆分攻击与锦囊结算）已完成 M1～M4 及跨阶段内核加固（世代复用池 `HKFramePool.h`、统一 `RunWithProgress`、强类型 `EHKCardRole`、防自指事件树与语义化结算归属查询、SRP 拆出 `HKBattleFlowCardIO.cpp` / `HKBattleFlowDiagnostics.cpp`） | [`atomic-moments.md`](atomic-moments.md) |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 34） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与双档战术 AI 调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：HK-CORE-008 第一段独立终审 **390 项**全绿，含 14 项新增和 M1～M4 加固终审基线 **376 项**无头用例（174 项 28B 旧基线零改动 + 8 项 M1 + 83 项 M2 + 30 项 M3 + 70 项 M4 + 11 项 `HeroKill.M4.KernelHardening.*`） | 直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（已建，库自 Step 26） | Runtime 数据模块（依赖 `Core`/`HeroKillCore`/`Json`/`SQLiteCore`）：支持强类型技能、主辅印与养成经济严格配表整批原子校验（强制主/辅印定义表），Step 27 已验收 V1→V2 分版本迁移、历史只读保护、养成经济/商店/B30 调试与双人非模拟 `BattleId` 幂等单事务结算 | 直接读 `Source/HeroKillData/Public/` |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁/静态红线检查白名单脚本（`BuildPanelServer.py` 已补本机带端口 `Host` 校验及 Step M0 早期 403/404 `drain_bounded_body` 防 WinError 10053 竞态，`Ue5Tool.py`、`StaticGuard.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |
| `Seals` | `Source/HeroKillCore/Public/Seals/`、`Source/HeroKillCore/Private/Seals/`、`Source/HeroKillData/` | Step 23～25 已验收 | 主辅印定义、槽位隔离绑定、孤儿诊断、`NumericParam`/`QuotaCostCondition`/`AppendedSubEffect` 运行时结算、四象限联动与等价辅槽交换不变性已验收 | [`seals.md`](seals.md) |
