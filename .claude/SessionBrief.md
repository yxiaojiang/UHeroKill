# SessionBrief — HeroKill

2026-12-23 用户采纳 [HK-CORE-007](../PlanDocs/HK-CORE-007/STATUS.md) 第 3 轮定稿与独立终审调整顺序（路线 B-Clean），并确认 M1 建议性能阈值，PlanDocs 已恢复 `IDLE`。**Step M0 前置基线恢复短门禁**已于第 2 轮 `L1` 独立复审 **`APPROVED`**（174/174 全绿、`StaticGuard` 0 错 0 警、`BuildPanelServer.py` `drain_bounded_body` 修复通过 50/50 压测，CRDocs 活动区已归档复 `IDLE`）。正式 [Plan](Plan.md) 为九阶段 **85 个验收点**，**33 已完成、52 待执行**（`M1～M6` 共 6 点 + 005 的 39 点 + 33～39 七点）。732 行正式验收与 174 项既有批准测试名及有效断言零削减。

## 当前状态

- **已验收基线**：Step 28B（`e9f2c18`）+ Step M0（独立 174/174 全绿，`Run_20261223_123423_d8ab59`，R1 原型已归档移出）。79 文件 / 16,007 行稳固底座（`HeroKillData` 35/9,663、`HeroKillCore` 纯值底座与单将配装 39/6,205、工程壳 5/139）完整保留；64 个旧战斗文件（20,880 行）在 M1～M5 隔离不动，M6 切流后整块拆除。
- **技术路线（B-Clean）**：深入参考 `D:\Soft\LanChat\ReceivedFiles\123` 六大核心战斗流程规格（附 YGOPro 步骤帧与 XMage 替代/脚本测试思想），在独立 `Source/HeroKillCore/{Public,Private}/Kernel/` 目录以 HeroKill 已采纳规则实现原生 C++ 战斗内核（单文件 `< 800` 行、零修改 968 行 `HeroKillBattle.h`、生产期零新旧双调度器互调）。不以未清权源码逐文件直译为前提。
- **关键终审约束**：① `007-R3-01` 逐名/逐断言渐进迁入见 [174 项迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)，跨阶段测试在首次具备全部前提的里程碑完整核销；② `N1` M2 抽离 `DoesSkillConsumeNumericParamForCards` 为带卡牌与技能定义上下文的中立能力查询供三方共用；③ `N2` 非终局中止先经合法收尾清理底牌再释放，B83 终局冻结最高优先；④ `N3` 已确认 M1 性能阈值：可比场景 `<= 1.25x` 基线或 `< 5 ms`，KP-01 `< 5 ms`、帧深 `<= 16`、预算峰值 `<= 64/256`、热路径零 `UObject`。
- **保全与未决假设**：`D:\TEmp\HeroKill-28C01` 第 4 轮候选与原工作树 `Step 29` 继续只读保全；保留回退最新获批 M0 快照 / `b5e5d38` 与路线 A/28C 出口。146 项 + B202 实机、B439 牌面、B440/441 配表、006-05.26 Shipping 注入剔除及干净机离线发行假设延续。

## 下一步

1. **Step M1｜1 周最小骨架试点（当前启动，5～8 有效人日硬上限，L2）**：在独立 `Source/HeroKillCore/{Public,Private}/Kernel/` 与 `HeroKillKernelPilotTest.cpp` 落地唯一推进循环、强类型帧池、四段式最小原子窗、带身份唯一请求、256 根预算写入前预留与脚本化测试框架，跑通 `KP-01～KP-08` 与同机基准，独立 L2 达标并由用户 Go 裁定后再入 M2。
2. **M2～M6 渐进重建与切流**：按 [Plan.md](Plan.md) 逐里程碑独立 L2 验收，M6 切流拆旧后无缝接续 `29A～32K`（573 行）与 `33～39`。

[模块入口](contexts/00-index.md) · [稳定契约](ProjectMemory.md) · [007 定稿](../PlanDocs/HK-CORE-007/STATUS.md) · [174 测试台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) · [原子时刻](../docs/GameAtomicMoments.md)。
