# SessionBrief — HeroKill

2026-12-24 用户明确采纳 [HK-CORE-008 第 3 轮修复方案](../PlanDocs/HK-CORE-008/PROPOSAL.md)。[终审](../PlanDocs/HK-CORE-008/REVIEW.md)为 `CONVERGED`，三轮已归档，话题 `ADOPTED`。用户同意追加[实施补充说明](../PlanDocs/HK-CORE-008/SUPPLEMENT.md)，措辞有出入时以其为准。PlanDocs 与 CRDocs 顶层均为 `IDLE`。**整改和 M5 均未启动，等待用户另行指令。** 下一项为 M5 前独立 L2 整改，不增加正式验收点。工作目录 `D:\TEmp\HeroKill`，分支 `codex/architecture-eval`。保全原 28C-01 候选和 Step 29 工作树。

## 已验收基线

- [正式计划](Plan.md)九阶段 85 点，37 已完成、48 待执行（M5～M6、005 的 39 步、33～39）。沿用 007 路线 B-Clean，保留 174 项批准测试名及有效断言、006 的 159 行和 005 的 573 行。已通过 28B、M0～M4 和 M1～M4 跨阶段加固。
- 加固基线 `37d3cdf`，第 5 轮独立 L2 通过，10 项全部核销，[历史无头报告](../AutomationReports/Run_20261224_161626_e870fc/index.json) 376/376，StaticGuard 零错零警。新内核 48 文件，最长 HKStrikeFlow.cpp 985 行。保留帧世代池、推进检查、统一外部互斥、费用预演、双限额、强类型牌种、事件树与结算归属隔离。旧 HeroKillBattle.h 及 174 项旧测试未改。008 尚无修复实测，原稿 378 项与崩溃栈待独立复核，探针位置和实测结果见补充说明。

## 待启动的整改

1. 用户启动后固定 376 具名基线、入口分类和夹具迁移表。先写失败反例，传雷探针独立进程运行。先保护判定返回（覆盖挂起和自动执行的监听），修 A1 延时绑定、A5 拼点可答性，再拆分 HKStrikeFlow.cpp 和 HKTrickFlow.cpp（不改行为），然后修 B5 借刀，仅凭公开信息省略询问。父牌和内杀分别锁定，支付失距保留原问，放弃或确认无法出杀按规则交原武器，预算耗尽停止。按[四席九行](../PlanDocs/HK-CORE-008/PROPOSAL.md#L71)复验。
2. 再修 A3 六阶段跳过、A2 画地及雷伤归属、A4 多目标杀，第一段全量回归并提交。第二段修 A6 入口权限与正向夹具（授权复用 `FHKSourceRegistry`）、B1/B2 鸩杀及救援、A7 监听动作。执行全局门禁，376 项加新增逐名全绿，交 CRDocs 独立 L2，通过后仍待用户启动 M5。

## 后续分界

M5 接五类来源、替代和修正、拼点共同结算、四象限、有效花色、观察者脱敏及概率统计。核销 [M2-D03 及 D04 运行期部分](../CRDocs/DEFERRED.md)。M6 统一状态、全量等价及压力复验和 D04 持久化通过后切流拆旧，再全量独审。接续 29A～32K 和 33～39，29D 正式复跑 13 行，Step 39 核销 D05。

[模块入口](contexts/00-index.md) · [稳定契约](ProjectMemory.md) · [采纳决定](../PlanDocs/DECISIONS.md#hk-core-008) · [迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)
