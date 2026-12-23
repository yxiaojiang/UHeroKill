# 原子时刻与新内核模块当前态

2026-12-23 · `HK-CORE-007`（路线 B-Clean，以 `M0 + M1～M6` 承接 006 159 行与 174 既有回归）已推进至 **Step M2 第 3 轮 L2 终审 `APPROVED`**（独立全量 **265/265** 全绿，`StaticGuard` 0 错 0 警，`Kernel/` 21 文件全部 `< 800` 行，最长 `HKSourceRegistry.cpp` 792 行）。旧战斗 `HeroKillBattle.h` 与 174 项旧测试零改动。

[架构说明](../../docs/GameAtomicMoments.md) · [007 定稿](../../PlanDocs/HK-CORE-007/STATUS.md) · [006 目录](../../PlanDocs/HK-CORE-006/CATALOG.md) · [对象反查](../../PlanDocs/HK-CORE-006/MAPPING.md) · [174 测试迁移台账](../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) · [延期清单](../../CRDocs/DEFERRED.md)

- **已完成（M1 + M2）**：
  - `HKAtomicCatalog.{h,cpp}`：13 族精确 164 项原子时刻封闭枚举、唯一写点归属、四分类派发职责校验与旧时机集中映射（`28C-01` 10 行全核销）。
  - `HKAtomicEventModel.{h,cpp}`：不可变 `FHKFrozenAtomicFact`、三分离（参与者/订阅关系/效果目标）、多点/实体/目标项/批单位展开、共享 `DamageId` 四投影与观察者零泄密投影（`28C-02` 12 行全核销）。
  - `HKSourceRegistry.{h,cpp}`：独立 `(SourceInstanceId, SourceGeneration)` 注册表、五类来源与五能力分道、同名双边策略校验、原子换槽、查/记禁订阅、离场/死亡精确锚定一次性快照、多重封锁令牌、同包冻结与独立全扫参照（`28C-03` 13 行全核销）。
  - `HKWindowScheduler.{h,cpp}` + `FHKAtomicKernel`（`HKControlledNesting{Kernel,Frames,Router}.cpp` + 共用 `HKFrameAdvance.h`）：12 类强类型帧、全下标访问、B68 排序与专项依赖成环拒绝、实时可执行选序过滤与双点重验、暂缺费用保留重验、B65/B71/B72 支付取消与令牌校验、持久化跨入口去重、严格父子结果交付门禁、256 根预算预留与公开 `SubmitBusinessFactPackage`（`28C-04` 14 行 + `28C-05` 28 行受控骨架全核销）。
  - `Skills/HeroKillSkillCapabilityQuery.{h,cpp}`（N1 中立查询三方共用）与 `HeroKill{Rules,Cards,Skill,Seal}Json.cpp`（`05.26` 测试保留项全拒绝）。
- **下一步（Step M3｜L2）**：核销 `28C-06`（11 行）、`28C-07`（11 行）与 `M2-D01`（`S11.Intent/Outcome`），实现 2～7 席双阵营环、六阶段实进/跳过、B132 过点清理、100 轮限/双空和局、唯一移牌写点整批原子投影与 `0..N` 模拟支付只读预检。扩展 `HKSourceRegistry.cpp`（当前 792 行）前先评估拆分。
- **跨阶段承接边界（[`DEFERRED.md`](../../CRDocs/DEFERRED.md)）**：`M2-D01`（`S11.Intent/Outcome` → M3）、`M2-D02`（`S19A.R4/R5` 真实白名单与 `U+0000` → M4）、`M2-D03`（`05.16/18/22/23` 真实业务帧 → M4/M5）、`M2-D04`（`S26/S27` 真实概率/四象限与跨层持久化 → M5/M6）、`M2-D05`（`05.26` Shipping 独立打包剔除注入 → Step 39）。
