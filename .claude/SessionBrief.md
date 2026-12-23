# SessionBrief — HeroKill

2026-12-23 **Step M2（`HK-CORE-007` 13 族目录、强类型模型、监听注册、中立能力查询与 05 受控骨架）**于第 3 轮独立 `L2` 复审 **`APPROVED`**（0 P0/0 P1/0 P2，`M2-R1-01`～`08` 全部 `RESOLVED`），第 1～3 轮 `CRDocs` 已完整归档并复 `IDLE`，跨阶段真实业务承接与 Shipping 边界已登记 [`DEFERRED.md`](../CRDocs/DEFERRED.md)（`M2-D01`～`M2-D05`）。正式 [Plan](Plan.md) 为九阶段 **85 个验收点**，**35 已完成、50 待执行**（`M3～M6` 共 4 点 + 005 的 39 点 + 33～39 七点）。当前工作目录为 `D:\TEmp\HeroKill`（`codex/architecture-eval` 分支），原 `step-28c-01`、`wip/step29-backup` 与 `main` 均完好保全。**下一步活跃焦点：Step M3（`L2`）。**

## 当前状态

- **已验收基线**：Step 28B（`e9f2c18`）+ Step M0（`d565416`，174/174）+ Step M1（`496fcf7`，182/182）+ **Step M2**（独立全量 [265/265](../AutomationReports/Run_20261223_163434_70b2bb/index.json)，182 项 M1 基线缺 0 + 新增 83 项全绿，含 `S28C01`～`05` 共 77 行、`M2` 6 项及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`；UE 5.4.3 0 错 0 警；`StaticGuard` `ERROR 0 / WARN 0 / INFO 38`）。`HeroKillBattle.h` 与全部 174 项旧测试零改动。
- **M2 已落地核心资产（`Source/HeroKillCore/{Public,Private}/Kernel/` 共 21 文件全部 `< 800` 行，最长 `HKSourceRegistry.cpp` 792 行）**：
  - `HKAtomicCatalog.{h,cpp}`：13 族精确 164 项原子时刻封闭枚举、唯一写点归属、四分类派发职责校验与旧时机集中映射。
  - `HKAtomicEventModel.{h,cpp}`：不可变封装 `FHKFrozenAtomicFact`、三分离参与者/订阅/目标规则、按点/笔/实体/目标项/批展开、`DamageId` 共享四投影、观察者脱敏投影与 `#if WITH_DEV_AUTOMATION_TESTS` 受控测试事实构造器。
  - `HKSourceRegistry.{h,cpp}`：独立 `(SourceInstanceId, SourceGeneration)` 注册表、五类来源与五能力分道、同名双边策略校验与原子换槽、查/记禁订阅、离场/死亡精确锚定一次性快照、多重封锁令牌、同包冻结与独立全扫参照收集器。
  - `HKWindowScheduler.{h,cpp}` 与 `FHKAtomicKernel`（`HKControlledNesting{Kernel,Frames,Router}.cpp` + 共用 `HKFrameAdvance.h`）：12 类强类型帧、全下标访问零悬空引用、B68 排序与专项依赖成环拒绝、实时可执行选序过滤与双点重验（含暂缺费用保留重验）、B65/B71/B72 支付取消与令牌校验、持久化跨入口去重、严格父子结果交付门禁、256 根预算预留与公开 `SubmitBusinessFactPackage`。
  - `Skills/HeroKillSkillCapabilityQuery.{h,cpp}`（N1 中立只读查询）：旧执行器 / 单将配装 / 新内核三方共用唯一真值；`HeroKill{Rules,Cards,Skill,Seal}Json.cpp` 落地 `05.26` 测试保留项全拒绝。
- **跨阶段承接边界（[`DEFERRED.md`](../CRDocs/DEFERRED.md)）**：`M2-D01`（`S11.Intent/Outcome` 真实出牌结算区与轮限/双空 → **M3**）、`M2-D02`（`S19A.R4/R5` 真实杀/锦囊白名单标点与嵌入 `U+0000` → **M4**）、`M2-D03`（`05.16/18/22/23` 真实业务帧 → **M4/M5**）、`M2-D04`（`S26/S27` 真实概率/四象限与跨层持久化 → **M5/M6**）、`M2-D05`（`05.26` Shipping 独立打包剔除注入 → **Step 39**）。

## 下一步

1. **启动 Step M3（`L2`）**：承接 `28C-06`（11 行）、`28C-07`（11 行）与 `M2-D01`（`S11.Intent/Outcome`），落实 2～7 席双阵营环、任意先手、六阶段实进/跳过、B132 过点清理、100 轮限/双空和局、唯一移牌写点整批原子投影与 `0..N` 模拟支付只读预检，迁入台账标明 M3 首次完整核销的既有测试（`S09.Battle`、`S10`、`S14.Zone/Settlement`、`S28A.Phases`、`S28B.Payment` 等）。注意 `HKSourceRegistry.cpp` 已 792 行，后续扩展前先评估按职责拆分。
2. **M4～M6 渐进重建与切流**：按 [Plan.md](Plan.md) 逐步独立 L2 验收，M6 切流拆旧后无缝接续 `29A～32K`（573 行）与 `33～39`。

[模块入口](contexts/00-index.md) · [稳定契约](ProjectMemory.md) · [007 定稿](../PlanDocs/HK-CORE-007/STATUS.md) · [M2 终审归档](../CRDocs/archive/2026-12-23_StepM2_第1至3轮整改与终审通过审核/INDEX.md) · [延期清单](../CRDocs/DEFERRED.md) · [174 测试台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)。
