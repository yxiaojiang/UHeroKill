# SessionBrief — HeroKill

2026-12-23 **Step M3（`HK-CORE-007` 回合六阶段、唯一移牌写点与支付前只读预检）**于第 5 轮独立 `L2` 终审 **`APPROVED`**（0 P0/0 P1/0 P2，`M3-R1-01`～`05` 全部 `RESOLVED`，跨阶段延期 `M2-D01` 正式核销），第 1～5 轮 `CRDocs` 已完整归档并复 `IDLE`，[`DEFERRED.md`](../CRDocs/DEFERRED.md) 保留 `M2-D02`～`M2-D05`。正式 [Plan](Plan.md) 为九阶段 **85 个验收点**，**36 已完成、49 待执行**（`M4～M6` 共 3 点 + 005 的 39 点 + 33～39 七点）。当前工作目录为 `D:\TEmp\HeroKill`（`codex/architecture-eval` 分支），原 `step-28c-01`、`wip/step29-backup` 与 `main` 均完好保全。**下一步活跃焦点：Step M4（`L2`）。**

## 当前状态

- **已验收基线**：Step 28B（`e9f2c18`）+ Step M0（`d565416`，174/174）+ Step M1（`496fcf7`，182/182）+ Step M2（`9e18089`，265/265）+ **Step M3**（独立全量 [295/295](../AutomationReports/Run_20261223_193538_7b1e4c/index.json)，265 项 M2 基线缺 0 + 新增 30 项全绿，含 `S28C06` 11 行、`S28C07` 11 行、`M3` 8 项及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`；第 4 轮原样独立探针复跑 **3/3 Success**；UE 5.4.3 0 错 0 警；`StaticGuard` `ERROR 0 / WARN 0 / INFO 38`）。`HeroKillBattle.h` 与全部 174 项旧测试零改动。
- **M3 新增落地核心资产（`Source/HeroKillCore/{Public,Private}/Kernel/` 累计 32 文件全部 `< 800` 行，最长 `HKSourceRegistry.cpp` 792 行，M3 最长 `HKTurnPhaseKernel.cpp` 767 行）**：
  - `HKPrecheckService.{h,cpp}`：只读支付预检（C01/A01/M01）、0..N 底牌/费用模拟移出与距离/攻击范围/虎符/武器/坐骑重验、防弃自身与合法零底牌来源校验。
  - `HKCardMoveWritePoint.{h,cpp}`、`HKCardMoveWriteSupport.cpp`、`HKCardMoveWriteInternal.h`：唯一牌区移牌与摸牌写点、先离槽后入槽的装备来源同步预演、使用牌结算区 `EventId` 归属锁定、逻辑底牌与费用角色校验、严格受检原子事实投影（M02～M19、C03/05/06/07/09、D05～D08、G03、T14）。
  - `HKTurnPhaseKernel.{h,cpp}`、`HKTurnPhaseFrames.cpp`、`HKTurnPhaseWindows.cpp`、`HKTurnPhaseResume.cpp`：2～7 席双阵营环、任意先手、17 态显式续点六阶段状态机、D04/C02 派发前精确窗口绑定与多层父子结清、真实出牌根/父事件与 256 根预算跨挂起贯穿、B132 非终局死亡中断、100 轮限/双空和局及顺次双弃三区脱敏选择。
  - 完整迁入核销 `S09.Battle`、`S10`、`S11.Intent/Outcome`（核销 `M2-D01`）、`S14.Zone/Settlement`、`S28A.Phases`、`S28B.Payment` 共 11 项既有测试及 `28C-06`/`28C-07` 共 22 行矩阵。
- **跨阶段承接边界（[`DEFERRED.md`](../CRDocs/DEFERRED.md)）**：`M2-D02`（`S19A.R4/R5` 真实杀/锦囊白名单标点与嵌入 `U+0000` → **M4**）、`M2-D03`（`05.16/18/22/23` 真实业务帧 → **M4/M5**）、`M2-D04`（`S26/S27` 真实概率/四象限与跨层持久化 → **M5/M6**）、`M2-D05`（`05.26` Shipping 独立打包剔除注入 → **Step 39**）。

## 下一步

1. **启动 Step M4（`L2`）**：承接 `28C-08`（12 行）、`28C-09`（12 行）、`28C-10`（12 行）主体、核销 `M2-D02` 与复验 `M2-D03`（`05.16/18/22/23` 真实业务帧），落地攻防命中与目标转移链（B222/B273、B76/B289、`N2` 非终局底牌收尾）、伤害/流失/支付三态、非零席 B81 多轮求药、B83 终局截断、四步判定与多层无懈/群攻/决斗/借刀/五谷池。
2. **M5～M6 渐进重建与切流**：按 [Plan.md](Plan.md) 逐步独立 L2 验收，M6 切流拆旧后无缝接续 `29A～32K`（573 行）与 `33～39`。

[模块入口](contexts/00-index.md) · [稳定契约](ProjectMemory.md) · [007 定稿](../PlanDocs/HK-CORE-007/STATUS.md) · [M3 终审归档](../CRDocs/archive/2026-12-23_StepM3_第3至5轮整改与终审通过审核/INDEX.md) · [延期清单](../CRDocs/DEFERRED.md) · [174 测试台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)。
