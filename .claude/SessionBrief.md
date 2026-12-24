# SessionBrief — HeroKill

2026-12-24 **M1～M4 内核跨阶段复核与加固**于第 5 轮独立 `L2` 复审 **`APPROVED`**（0 P0 / 0 P1 / 0 P2，`KA-R1-01`～`08`、`KA-R2-01`、`KA-R4-01` 累计 10 项全部 `RESOLVED`），第 1～5 轮 `CRDocs` 已完整归档并复 `IDLE`，[`DEFERRED.md`](../CRDocs/DEFERRED.md) 保留 `M2-D03`～`M2-D05`。正式 [Plan](Plan.md) 仍为九阶段 **85 个验收点**，**37 已完成、48 待执行**（`M5～M6` 共 2 点 + 005 的 39 点 + 33～39 七点）。当前工作目录为 `D:\TEmp\HeroKill`（`codex/architecture-eval` 分支），原 `step-28c-01`、`wip/step29-backup` 与 `main` 均完好保全。**下一步活跃焦点：Step M5（`L2`，暂不启动，待用户指令）。**

## 当前状态

- **已验收基线**：Step 28B（`e9f2c18`）+ Step M0（`d565416`，174/174）+ Step M1（`496fcf7`，182/182）+ Step M2（`9e18089`，265/265）+ Step M3（`b7611e6`，295/295）+ Step M4（`0da850e`，365/365）+ **M1～M4 内核跨阶段加固**（独立全量 [376/376](../AutomationReports/Run_20261224_161626_e870fc/index.json)，既有 365 项零回归 + 新增 11 项 `HeroKill.M4.KernelHardening.*`；独立副本 `NestedClaim` 与 6 组补充断言 11/11 通过；UE 5.4.3 编译退出 0；`StaticGuard` `ERROR 0 / WARN 0 / INFO 42`，290 文件最长 993 行）。`HeroKillBattle.h` 与全部 174 项旧批准测试零改动。
- **M1～M4 内核核心资产（`Source/HeroKillCore/{Public,Private}/Kernel/` 累计 48 文件全部 `< 1000` 行，最长 `HKStrikeFlow.cpp` 985 行）**：
  - **公开/内部入口与挂起防护**：所有公开写入口（含阶段/整回合跳过排程）统一走 `IsExternalMutationBlocked()` 拒绝挂起与非空栈外部插队；防具判定与嵌套业务走私有内部入口。
  - **帧索引/世代复用池与推进契约**：新增 `THKFrameContextPool<T>`（`HKFramePool.h`）统一承载 11 类业务上下文池，释放清空大容器并递增世代复用槽位；全量消除跨扩容栈/池元素引用，接入 `HKFrameAdvance::RunWithProgress` 每步校验真实游标进度与空等待封口。
  - **费用/双限额/预留/依赖与强类型牌种**：监听窗实时复核回合与整局双限额及弃牌费用；主动技能写前只读预演费用窗并与根槽联合预留预算后再锁限次；M2/M4 共用 `ComputeSpecialDependencyOrders` 环路拒绝与边序排序；引入强类型 `EHKCardRole`（`Strike`/`Dodge`/`Peach`/`Nullify`/`Trick`）与显式角色限制优先的 `IsConvertSourceAuthorizedForRole`。
  - **事件树防自指与结算归属语义分离**：`FHKAtomicFactBuilder::TryBuildBusinessFact` 硬拦截 `ParentEventId == EventId`；普通出杀、嵌套借刀杀、底牌回收、判定、五谷、死亡 `L09` 与攻心全链父子事件树闭合；致伤牌伤害事实显式写入 `LogicalCardId`，`ResolveSettlementOwnerEventId` 统一服务取底牌与按剩余底牌摸牌，杜绝嵌套底牌取尽后误拿外层牌。
  - **SRP 拆分**：抽离 `HKBattleFlowCardIO.cpp`（移牌/摸牌/牌种角色/顺次选牌）与 `HKBattleFlowDiagnostics.cpp`（诊断编码/池遥测/推进指纹/观察者视图），保持全核心文件 `< 1000` 行。
- **跨阶段承接边界（[`DEFERRED.md`](../CRDocs/DEFERRED.md)）**：`M2-D03`（`05.16/18/22/23` M5 剩余来源帧 → **M5**）、`M2-D04`（`S26/S27` 真实概率/四象限与跨层持久化 → **M5/M6**）、`M2-D05`（`05.26` Shipping 独立打包剔除注入 → **Step 39**）。纯内存无头验收范围，非 UI/实机/性能/Shipping 终验。

## 下一步

1. **按指令暂不进入 M5**；待用户发起 **Step M5（`L2`）** 时，承接 `28C-10` 特殊交互收口与 `28C-11`（12 行）全量核销，接入五类多来源生命周期、主辅印四象限与等价换槽、观察者零泄密完整视图与概率漏斗统计，并核销 `M2-D03` 剩余来源帧。
2. **M6 切流拆旧**：完成全量等价终验与拆旧后，无缝接续 `29A～32K`（573 行）与 `33～39`。

[模块入口](contexts/00-index.md) · [稳定契约](ProjectMemory.md) · [007 定稿](../PlanDocs/HK-CORE-007/STATUS.md) · [M1～M4 加固终审归档](../CRDocs/archive/2026-12-24_M1至M4内核跨阶段复核_第3至5轮整改与终审通过审核/INDEX.md) · [延期清单](../CRDocs/DEFERRED.md) · [174 测试台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)。
