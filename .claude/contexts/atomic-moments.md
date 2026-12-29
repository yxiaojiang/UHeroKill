# 原子时刻与新内核模块当前态

2026-12-28 · M6 第 5 轮第二批 99 项已收口（[扩大定向 325/325](../../AutomationReports/Run_20261228_163349_91b769/index.json)，待确认进入第三批）。主树已拆旧 64 文件，隔离副本保留旧核（待第三批同步）。HKBattleFlowStartup、HKBattleFlowCardIO、HKBattleFlowAuth 负责正式装配、装备支付与来源同步。本批治本修复 5 处内核缺口：B191 技能判定取消本回合封锁（`SourceInstanceId` 透传与 `JudgeCancelTurnLock`）、B220/B274 门神重叠两刀独立沉鱼转移、B310 原生无懈逻辑底牌先入结算区再回收并触发响应方妙计且不覆盖行动方主动记录、`HKDecisionPolicy` 放弃夹带及分支窗目标席守卫、以及 `HKBattleFlowWindowStep` 仅在全部原候选均阵亡时按目标失效结清（对齐 M5 R9 契约）。详见[第二批收口报告](../../CRDocs/IMPLEMENTATION.md#第二批收口与扩大回归)与[99 项处置表](../../CRDocs/M6_R5_RECHECK.md#第二批-99-项处置汇总)。

2026-12-26 · [009 第 2 轮已采纳](../../PlanDocs/HK-CORE-009/STATUS.md)，继续 007 路线 B-Clean。M1～M4 及跨阶段加固已验收（`37d3cdf`，376/376）。M5 第 9 轮按 [010](../../PlanDocs/HK-CORE-010/PROPOSAL.md) 独立 L2 复评通过，保留旧战斗入口与 174 项批准回归。

[架构说明](../../docs/GameAtomicMoments.md) · [007 定稿](../../PlanDocs/HK-CORE-007/STATUS.md) · [006 目录](../../PlanDocs/HK-CORE-006/CATALOG.md) · [对象反查](../../PlanDocs/HK-CORE-006/MAPPING.md) · [174 测试迁移台账](../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) · [延期清单](../../CRDocs/DEFERRED.md)

- **已完成（M1 + M2 + M3 + M4）**：
  - **M1 + M2**：`HKAtomicCatalog`（13 族 164 项封闭枚举）、`HKAtomicEventModel`（三分离不可变事实）、`HKSourceRegistry`（五类来源/五能力分道/稳定实例世代）、`HKWindowScheduler` + `FHKAtomicKernel`（12 类强类型帧与 256 根预算预留）、`HeroKillSkillCapabilityQuery`（N1 中立查询）与四类 JSON 测试号拒绝（`28C-01～05` 核销）。
  - **M3**：`HKPrecheckService`（C01/A01/M01 模拟支付只读预检）、`HKCardMoveWritePoint`（唯一移牌/摸牌写点与结算区 `EventId` 归属）、`HKTurnPhaseKernel`（2～7 席双阵营环、17 态六阶段续点、B132 非终局死亡与 100 轮限，`28C-06/07` 与 `M2-D01` 核销）。
  - **M4 与 M1～M4 跨阶段加固**：`FHKBattleFlowKernel`（`HKBattleFlow{Types,Kernel,Turns,Windows,CardIO,Diagnostics}`、`HKFramePool.h`、`HKStrikeFlow`、`HKVitalityFlow`、`HKDyingDeathFlow`、`HKJudgmentFlow`、`HKDelayedFlow`、`HKNullifyFlow`、`HKTrickFlow`、`HKSpecialInteractionFlow`）统一承接攻防/伤害濒死/四步判定/延时无懈/锦囊全链；已完成 10 项内核加固（全公开入口挂起拒绝、帧索引与世代复用池、双限额与主动技能写前联合预留、共用专项依赖拓扑与环拒绝、强类型 `EHKCardRole` 优先校验、防自指事实硬门禁与语义化结算归属查询 `ResolveSettlementOwnerEventId`、统一 `RunWithProgress` 推进校验）。
- **已通过并归档｜HK-CORE-008 第一段**　基线 `37d3cdf`，2026-12-25 第 2 轮独立 L2 `APPROVED`（`6edabc0`，独立全量 390/390）。完成判定输出保护、A1 唯一写点延时绑定原子迁移与整批禁重、A5 拼点双席预检、S2 拆分 `HKStrikeResolve.cpp`/`HKTrickResolve.cpp`、B5 借刀双重锁定及公开信息省问与联合预留、A3 六阶段 T07 续点及真实原因、A2 画地排程与雷伤独立归属及非终局 J10 收尾、A4 按目标项隔离防御与命中进度。
- **已通过并归档｜008 第二段**　`9000a89`，405/405。A6 来源授权与决斗逐轮复算、B1/B2 鸩杀射程和普通救援阵营、A7 监听白名单已验收。
- **M5 已验收**　[第 7～9 轮归档](../../CRDocs/archive/2026-12-26_StepM5_第7至9轮整改与单机口径独立复审通过审核/INDEX.md)。本步覆盖来源与五处窗口、B3、B6～B10、拼点共同结算 S12/S13 和按席 M06/M07、B4 与借刀双局脱敏、有效花色、四象限、概率漏斗及 28C-10/11。
- **交互复验**　S14 目标先猜，发动者手牌盲抽暂存后 S15 揭示，猜错独立伤 1，救回交目标、非终局死亡退发动者。009-R2-N1 舍身 S16/S17 核真实选择、非法分配后原序号重试、回收和耗尽、实际受益者与零中转。正式英雄复验按 [006 映射](../../PlanDocs/HK-CORE-006/MAPPING.md)分别归 32D、32I。
- **延期边界**　D01～D03 已核销。D04 运行期（含[印与限次](seals.md)的 009-R2-N2）已在 M5 核销，两项 P2 见[延期清单](../../CRDocs/DEFERRED.md)，持久化已在 M6 第 2 轮核销，D05 归 39。M6 第 5 轮整改中，详见[审查状态](../../CRDocs/STATUS.md)。
