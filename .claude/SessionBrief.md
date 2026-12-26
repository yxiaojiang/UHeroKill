# SessionBrief — HeroKill

2026-12-25 `HK-CORE-008` 第二段（A6 权限与夹具迁移、B1/B2 鸩杀射程与普通救援阵营、A7 监听动作白名单）已通过第 5 轮独立 L2 复审（`APPROVED`，`9000a89`，`008-P2-R1-01`～`06` 与 `008-P2-R3-01/02` 全部核销），并已完整归档至 [`CRDocs/archive/2026-12-25_HK-CORE-008_第二段第3至5轮整改与终审通过审核/`](../CRDocs/archive/2026-12-25_HK-CORE-008_第二段第3至5轮整改与终审通过审核/INDEX.md)。`CRDocs` 已新增“系统性根治与统一入口优先（防打地鼠原则）”并重置 `IDLE`，`PlanDocs` 为 `IDLE`。工作目录 `D:\TEmp\HeroKill`，分支 `codex/architecture-eval`。保全原 28C-01 候选和 Step 29 工作树。

## 已验收基线

- [正式计划](Plan.md)九阶段 85 点，37 已完成、48 待执行（M5～M6 共 2 点 + 005 的 39 步 + 33～39 共 7 点）。沿用 007 路线 B-Clean，保留 174 项批准测试名及有效断言、006 的 159 行和 005 的 573 行。已通过 28B、M0～M4、M1～M4 跨阶段加固（`37d3cdf`，376/376）、HK-CORE-008 第一段（`6edabc0`，390/390）及 **HK-CORE-008 第二段**（`9000a89`，独立全量 [P2R5Audit/index.json](../AutomationReports/P2R5Audit/index.json) **405/405** + 独立副本 264 项策略断言与 25 组对照全绿，`StaticGuard` 零错零警）。
- 第二段落地成果：玩家意图/规则内部命令/受限测试三路边界彻底隔离；唯一决策入口 `SubmitDecision` + `ValidateDecisionSubmissionPolicy` 策略表覆盖全部 23 类 `EHKFlowRequestKind`；来源授权严格校验 `(SourceInstanceId, SourceGeneration)`、用途、角色、生效牌名、回合/机会绑定与扣次失活；B1/B2 鸩杀射程与普通救援阵营资格共用；A7 监听动作白名单与两种计次时点闭环。旧 `HeroKillBattle.h` 及 174 项旧测试零改动。

## 当前任务与下一步

1. **Step M5 第 7 轮（Review Tier: `L2`）已完成 3-P1/3-P2 送审前定向收口，处于 `READY_FOR_REVIEW`**：正式配装装配层、实杀 H02/A14、批内逐机会锁额度、`BeforeStrikeDamage` 杀伤过滤、阵亡席位 Global 辅印失活、`LockedLoadout` 失效清理与 `HKWindowListenerExecution.cpp` 拆分均已落地；静态检查 `ERROR 0 / WARN 0`（322 文件，最长 993 行），主工程全量无头回归 **463/463** 全绿（`AutomationReports/Run_20261225_235903_a6705f/index.json`），隔离副本 `Temps/M5R2AuditProbe`（167/167 SHA256 一致）复跑 `HeroKill.Audit` 11/12 通过，待独立 L2 审核者复审裁定 `M5-R1-01`、`M5-R1-03` 与 `M2-D04` 运行期核销。
2. 遵循 **系统性根治与统一入口优先原则**：先核对来源生命周期（原生/主印/独立辅印/装备/状态）、权限和限次的共用入口，确保目标、伤害、判定、移牌、濒死五处统一资格、支付与恢复重验；再接入完整开局、来源封锁、替代与修正、B3/B6～B10、拼点共同结算（S12/S13、按席 M06/M07）、四象限与等价换槽、有效花色纯派生、脱敏观察者视图（含 B4、借刀省问脱敏、装备/判定区与可见日志）及概率漏斗统计（不提前写正式概率表）。
3. 渐进迁入回归完整核销 `S24`、`S25`、`S26/S27` 运行时联验与 `S28B` 观察者/暗牌交互混合用例；保持单文件 `< 1000` 行与全中文注释，通过五项门禁后送独立 L2 审核。

## 后续分界

M6 接统一状态、全量 174 具名等价、`S19B.Fuzz` 直跑新内核、10 万次守恒/`5σ`、D04 持久化核销与切流拆旧（64 文件 / 20,880 行），独立 L2 终审通过后再进 29A～32K 与 33～39（29D 正式复跑 13 行，Step 39 核销 `M2-D05`）。

[模块入口](contexts/00-index.md) · [稳定契约](ProjectMemory.md) · [采纳决定](../PlanDocs/DECISIONS.md) · [迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)
