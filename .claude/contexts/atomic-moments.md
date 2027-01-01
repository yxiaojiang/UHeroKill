# 原子时刻与新内核模块当前态

2026-12-31 · [HK-CORE-012 第 4 步追加整改](../../CRDocs/IMPLEMENTATION.md)独立 L2 已通过，R01～R04 全部核销，T10 标注偏差延期至 32H 前核对。81 个 Kernel 文件最长 794 行，主头 753 行。回合进展由移牌、摸牌、体力和持续状态写点累积，阶段及整回合跳过预约按实际新增和清理登记，超限弃牌经 T14 子树再走 BeginPhaseExit 发 T05，D06 按实抽两段各自转空发机会，C04 后用当前手牌与提交同源判定生成私密选项。原生无懈保留 008 提交限制，29B 复验正式组合。C06 未完成。原 532 项加 10 项 Recheck，执行与独审均 542/542。当前以[审查状态](../../CRDocs/STATUS.md)为准。

2026-12-29 · **Step M6 已完成全部第 1～8 批整改、同版切流拆旧与独立 L2 终审（`APPROVED`）**。64 个旧战斗文件及隔离 Pair 探针已彻底移除，**`FHKBattleFlowKernel` 成为全工程唯一生产战斗核心**（`Kernel/` 共 77 文件均严格 `< 800` 行；注意 `HKBattleFlowKernel.h` 已达 798 行，后续进入 `Step 29A～32K` 扩展接口前须先拆分或采用组合子单元）。本步补齐：1A 职责迁出、原例 56 三层重洗补摸断链与应答续体封口、用户批准 `1A～7A`（受限自定义延时、内核主动技意图、受限临时状态贡献、多来源改判 `JudgeModify` 与演示同名辅印）、原例 69 全层 12 类帧只读快照、`HKTrickFlow` 三区全空锦囊写前拦截、`HKAtomicCatalog.cpp` 全部 164 项对齐 58 个真实生产符号、`HKBattleFlowAuditRecords.cpp`（`P02` 放弃/取消/`ConditionSkipped` 漏斗、`S10/S11`、`Q01～05` 独立只读审计记录）及 `TryStart` 重开隔离。双树终审复验均 **`508/508` 全绿**（`8.3` 拆旧前先验 `516/516`），详见 [M6 终审归档](../../CRDocs/archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/INDEX.md)。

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
- **延期边界**　D01～D04 已全部核销（D04 持久化与 `P02` 战绩冷读在 M6 终审复跑通过），两项 P2（`M5-R1-03`、`M5-R8-10`）与 `M2-D05`（归 Step 39 Shipping 打包）保留于[延期清单](../../CRDocs/DEFERRED.md)。Step M6 已终审收口归档，Step 29A、29B、29C、29D 均已验收（29D 第 2 轮独立 L2 旧名 4/4、定向 13/13、全量 582/582、独审补测 2/2，画地与手捧雷 13/13 等价，S29-A01 与 S29D-R1-01～05 核销，`HKDelayedFlow.cpp` 799 行；保留独审非阻断维护建议与天香/变法/集权/免疫/转化复验边界），当前进入 29E，详见[审查状态](../../CRDocs/STATUS.md)。
