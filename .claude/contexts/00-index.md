# 模块上下文索引（HeroKill）

> 按实际业务模块逐步补充上下文文档，在模块源码落盘前不预先堆砌空白文件。全局架构契约见 [`ProjectMemory.md`](../ProjectMemory.md)。

已采纳 [HK-CORE-004](../../PlanDocs/HK-CORE-004/STATUS.md) 、[HK-CORE-006](../../PlanDocs/HK-CORE-006/STATUS.md) 及 [HK-CORE-005](../../PlanDocs/HK-CORE-005/STATUS.md)，[正式计划](../Plan.md) 90 点（32 已验收、58 待执行），含 28C-01～12、29A～32K，**已验收至 Step 28B**（第 9 轮 L2 APPROVED，174/174，业务基线 e9f2c18）。下一实施焦点为 [28C-01](../../PlanDocs/HK-CORE-006/Steps/28C-01.md)。现有 [CRDocs](../../CRDocs/STATUS.md) 为 Step 29 遗留 BLOCKED，保全后续差异并隔离 28C。005 三轮已归档，39 字母步待实施，28C-12 独审提交后才进入 29A。[需求](requirements-2026-12-18.md) · [已采纳决定](../../PlanDocs/DECISIONS.md) · [原子时刻架构](../../docs/GameAtomicMoments.md)。

| 模块名称 | 计划源码路径 | 引入步骤 | 职责范围与当前状态 | 上下文文档 |
| :--- | :--- | :--- | :--- | :--- |
| `HeroKillCore` | `Source/HeroKillCore/` | Step 01（已建） | 纯 C++ 规则核心（仅依赖 UE `Core`）：已落盘卡牌、随机流、七大区域、英雄、2～7 人双阵营环形对局（B81/B83/B132/修订版 B76）、六阶段回合、统一行动响应与跨挂起预算。Step 28A 落地栈顶恢复、嵌套判定与六阶段挂起；Step 28B 已验收支付前只读预检、统一 `0..N` 底牌响应、批次空手事件、同级自选顺序与取消语义及观察者脱敏视图 | 直接读 `Source/HeroKillCore/Public/` |
| `HeroKill` | `Source/HeroKill/` | Step 01（已建，UI 自 Step 34） | 主游戏模块（`Runtime`）：Step 01 已落盘最小主模块入口；后续承载 `UGameInstanceSubsystem` 对局桥接、UMG/Slate 界面与双档战术 AI 调度 | 骨架阶段，直接读 `Source/HeroKill/Public/` |
| `HeroKillTests` | `Source/HeroKillTests/` | Step 01（已建） | Editor 专属 `AutomationTest` 模块（不进正式包）：Step 28B 终审基线共 174 项无头用例，含 20 项 `HeroKill.S28B.*`、9 项 `HeroKill.S28A.*`、2 项 `HeroKill.S28.*` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant` | 直接读 `Source/HeroKillTests/Private/` |
| `HeroKillData` | `Source/HeroKillData/` | Step 04（已建，库自 Step 26） | Runtime 数据模块（依赖 `Core`/`HeroKillCore`/`Json`/`SQLiteCore`）：支持强类型技能、主辅印与养成经济严格配表整批原子校验（强制主/辅印定义表），Step 27 已验收 V1→V2 分版本迁移、历史只读保护、养成经济/商店/B30 调试与双人非模拟 `BattleId` 幂等单事务结算 | 直接读 `Source/HeroKillData/Public/` |
| `Tools` | `Tools/` | Step 01（已修复扩展） | 本地回环网页构建面板与 UE 5.4.3 编译/无头测试/只读 Git 门禁/静态红线检查白名单脚本（`BuildPanelServer.py` 已补本机带端口 `Host` 校验，`Ue5Tool.py`、`StaticGuard.py`、`*.bat` 已闭环） | 直接读 `Tools/Scripts/` |

| `Seals` | `Source/HeroKillCore/Public/Seals/`、`Source/HeroKillCore/Private/Seals/`、`Source/HeroKillData/` | Step 23～25 已验收 | 主辅印定义、槽位隔离绑定、孤儿诊断、`NumericParam`/`QuotaCostCondition`/`AppendedSubEffect` 运行时结算、四象限联动与等价辅槽交换不变性已验收 | [`seals.md`](seals.md) |
