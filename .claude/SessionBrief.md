# SessionBrief — HeroKill

2026-12-23 **Step M1（`HK-CORE-007` 1 周最小骨架试点）**于第 4 轮独立 `L2` 复审 **`APPROVED`**（0 P0/0 P1/0 P2，`M1-R1-01`～`07` 全部 `RESOLVED`），`CRDocs` 活动区已完整归档并复 `IDLE`。正式 [Plan](Plan.md) 为九阶段 **85 个验收点**，**34 已完成、51 待执行**（`M2～M6` 共 5 点 + 005 的 39 点 + 33～39 七点）。当前工作目录已统一收拢至单目录 `D:\TEmp\HeroKill`（`codex/architecture-eval` 分支），原 `HeroKill-28C01` 与 `HeroKill-ArchitectureEval` 独立工作树已无损移除并分别保全于 `step-28c-01`、`wip/step29-backup` 分支。**M2 当前未启动，等待用户 Go / No-Go 裁定。**

## 当前状态

- **已验收基线**：Step 28B（`e9f2c18`）+ Step M0（`d565416`，174/174）+ **Step M1**（两次独立全量 [182/182](../AutomationReports/Run_20261223_143641_fdc217/index.json)，174 旧基线逐名差异 0 + 8 组 `KP01`～`KP08` 全绿；独立探针组 [10/10](../AutomationReports/Run_20261223_143605_799e22/index.json) 全绿；`StaticGuard` `ERROR 0 / WARN 0`）。79 文件 / 16,007 行底座与 64 个旧战斗文件零改动。
- **M1 已验证核心骨架（`Source/HeroKillCore/{Public,Private}/Kernel/`，8 文件最长 791 行 `< 800`）**：唯一外层推进循环 `Advance()`（七态单步 + 无进度停滞封口）、类型分池强类型帧栈（下标访问零悬空引用 + 物理父子弹栈与期望子号双校验 + 无环不可变因果树）、单事实包多投影零额外预算（`HandEmpty + CardsMoved` 共占 1 格）、全写点写入前预留预算（含统一濒死祖先感知的 `TryCommitHealAndEmitFacts` 一次性预留 `AfterRecover + 父 AfterDamage` 及零/负体力保活）、实时重读重签/空集关闭与脱敏公开战报、普通模式 256 预算锁与测试保留门禁。
- **M1 量化实测与投入**：200 次完整命中 `HitB437` avg **0.0372 ms** / P95 **0.0387 ms**（`< 5 ms`）、峰值帧深 **5**（`<= 16`）、单根峰值预算 **8/256**（`<= 64/256`）、`BaseMove` avg **0.0056 ms**、热路径 `UObject` 净增 **0**、三流 `0/1/0`、50/200/500 次峰值物理工作集 **1598.8 MB** 零增长。M1 累计投入约 **2.0～2.5 有效人日**（远低于 5～8 人日硬上限）；M2～M6 维持谨慎重估 **55～102 有效人日**（含多轮 L2 审阅返工余量）。
- **保全与边界**：`main`（`b5e5d38`）、`step-28c-01`（`a135667`）、`wip/step29-backup`（`0ea266e`）均完好保留回退出口。M1 批准仅限隔离骨架与最小试点，正式 29～32 资产、13 族 164 项原子时刻目录、JSON `effectHandlers` 全拒绝、Shipping 剔除注入及实机发布仍按 M2～M6 与 Step 39 承接。

## 下一步

1. **等待用户 Go / No-Go 裁定**：确认继续路线 B-Clean 后正式启动 **Step M2**（13 族原子时刻目录/模型、全场 `HKSourceRegistry`、`DoesSkillConsumeNumericParamForCards` 中立能力查询抽离、JSON 注入全拒绝与按 [174 项迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) 迁入首批 41 项测试，估 10～16 有效人日）。
2. **M3～M6 渐进重建与切流**：按 [Plan.md](Plan.md) 逐步独立 L2 验收，M6 切流拆旧后无缝接续 `29A～32K`（573 行）与 `33～39`。

[模块入口](contexts/00-index.md) · [稳定契约](ProjectMemory.md) · [007 定稿](../PlanDocs/HK-CORE-007/STATUS.md) · [M1 终审归档](../CRDocs/archive/2026-12-23_StepM1_第2至4轮整改与终审通过审核/INDEX.md) · [174 测试台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)。
