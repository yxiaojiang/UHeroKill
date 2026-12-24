# 原子时刻与新内核模块当前态

2026-12-24 · `HK-CORE-007`（路线 B-Clean，以 `M0 + M1～M6` 承接 006 159 行与 174 既有回归）已推进至 **M1～M4 内核跨阶段加固第 5 轮 L2 终审 `APPROVED`**（独立全量 **376/376**，`StaticGuard` 0 错 0 警，`Kernel/` 48 文件全部 `< 1000` 行，最长 `HKStrikeFlow.cpp` 985 行）。旧战斗 `HeroKillBattle.h` 与 174 项旧测试零改动。

[架构说明](../../docs/GameAtomicMoments.md) · [007 定稿](../../PlanDocs/HK-CORE-007/STATUS.md) · [006 目录](../../PlanDocs/HK-CORE-006/CATALOG.md) · [对象反查](../../PlanDocs/HK-CORE-006/MAPPING.md) · [174 测试迁移台账](../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) · [延期清单](../../CRDocs/DEFERRED.md)

- **已完成（M1 + M2 + M3 + M4）**：
  - **M1 + M2**：`HKAtomicCatalog`（13 族 164 项封闭枚举）、`HKAtomicEventModel`（三分离不可变事实）、`HKSourceRegistry`（五类来源/五能力分道/稳定实例世代）、`HKWindowScheduler` + `FHKAtomicKernel`（12 类强类型帧与 256 根预算预留）、`HeroKillSkillCapabilityQuery`（N1 中立查询）与四类 JSON 测试号拒绝（`28C-01～05` 核销）。
  - **M3**：`HKPrecheckService`（C01/A01/M01 模拟支付只读预检）、`HKCardMoveWritePoint`（唯一移牌/摸牌写点与结算区 `EventId` 归属）、`HKTurnPhaseKernel`（2～7 席双阵营环、17 态六阶段续点、B132 非终局死亡与 100 轮限，`28C-06/07` 与 `M2-D01` 核销）。
  - **M4 与 M1～M4 跨阶段加固**：`FHKBattleFlowKernel`（`HKBattleFlow{Types,Kernel,Turns,Windows,CardIO,Diagnostics}`、`HKFramePool.h`、`HKStrikeFlow`、`HKVitalityFlow`、`HKDyingDeathFlow`、`HKJudgmentFlow`、`HKDelayedFlow`、`HKNullifyFlow`、`HKTrickFlow`、`HKSpecialInteractionFlow`）统一承接攻防/伤害濒死/四步判定/延时无懈/锦囊全链；已完成 10 项内核加固（全公开入口挂起拒绝、帧索引与世代复用池、双限额与主动技能写前联合预留、共用专项依赖拓扑与环拒绝、强类型 `EHKCardRole` 优先校验、防自指事实硬门禁与语义化结算归属查询 `ResolveSettlementOwnerEventId`、统一 `RunWithProgress` 推进校验）。
- **待启动｜[HK-CORE-008 第 3 轮](../../PlanDocs/HK-CORE-008/PROPOSAL.md)**　2026-12-24 已采纳，基线 `37d3cdf`。独立 L2 整改和 M5 均暂不启动。先固定 376 项与夹具迁移表，补失败反例。从 HKJudgmentFlow 与 HKBattleFlowKernel 的子帧回执开始，依次处理 A1、A5、B5、A3、A2、A4、A6、B1/B2、A7。详见[执行计划](../Plan.md)。
- **B5 实施重点**　HKTrickFlow 保存借刀关系和原武器，HKPrecheckService 模拟支付，HKStrikeFlow 单次预留并锁定内杀。单纯变距不撤销已锁定目标，错误选牌不交武器，合法放弃或确认无法出杀才按规则移交。验[九行对照](../../PlanDocs/HK-CORE-008/PROPOSAL.md#L71)及特殊来源仍可达的正例，M5 复核省问脱敏。雷伤在 HKVitalityFlow 冻结候选前绑定独立归属。以上均待实施。
- **Step M5｜整改独审通过后仍待用户启动**　先接完整开局和五处替代修正，覆盖 B3、B6～B10、拼点同批入结算区与 S12/S13、B4 观察者对照。承接 `28C-10` 特殊交互收口与 `28C-11`（12 行）全量核销，接入原生/主印/独立辅印/装备/状态完整生命周期、四象限与等价换槽、观察者零泄密完整视图与概率漏斗统计，并核销 `M2-D03` 剩余来源帧。扩展 `HKStrikeFlow.cpp`（985 行）/ `HKTrickFlow.cpp`（979 行）/ `HKBattleFlowTurns.cpp`（928 行）/ `HKBattleFlowKernel.cpp`（908 行）前先评估职责拆分。
- **跨阶段承接边界（[`DEFERRED.md`](../../CRDocs/DEFERRED.md)）**：`M2-D01`（M3 核销）、`M2-D02`（M4 核销）；仍有效 3 项：`M2-D03`（`05.16/18/22/23` M5 剩余来源帧 → M5）、`M2-D04`（`S26/S27` 真实概率/四象限与跨层持久化 → M5/M6）、`M2-D05`（`05.26` Shipping 独立打包剔除注入 → Step 39）。
