# SessionBrief — HeroKill

2026-12-24 **Step M4（`HK-CORE-007` 攻防转移、伤害濒死、四步判定与锦囊全链）**于第 9 轮独立 `L2` 终审 **`APPROVED`**（0 P0 / 0 P1 / 0 P2，`M4-R1-01`～`09` 全部 `RESOLVED`，跨阶段延期 `M2-D02` 正式核销），第 1～9 轮 `CRDocs` 已完整归档并复 `IDLE`，[`DEFERRED.md`](../CRDocs/DEFERRED.md) 保留 `M2-D03`～`M2-D05`。正式 [Plan](Plan.md) 为九阶段 **85 个验收点**，**37 已完成、48 待执行**（`M5～M6` 共 2 点 + 005 的 39 点 + 33～39 七点）。当前工作目录为 `D:\TEmp\HeroKill`（`codex/architecture-eval` 分支），原 `step-28c-01`、`wip/step29-backup` 与 `main` 均完好保全。**下一步活跃焦点：Step M5（`L2`，暂不启动，待用户指令）。**

## 当前状态

- **已验收基线**：Step 28B（`e9f2c18`）+ Step M0（`d565416`，174/174）+ Step M1（`496fcf7`，182/182）+ Step M2（`9e18089`，265/265）+ Step M3（`b7611e6`，295/295）+ **Step M4**（独立全量 [365/365](../AutomationReports/Run_20261224_113810_3b357f/index.json)，295 项 M3 基线缺 0 + 新增 70 项全绿，含 `28C-08/09/10` 36 行正式矩阵、53 项逐名迁入断言、第 4～8 轮全部固化反例与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`；独立紧预算续点探针 `ContinuationBudgetSeal` **1/1 Success**；UE 5.4.3 0 错 0 警；`StaticGuard` `ERROR 0 / WARN 0 / INFO 42`，285 文件最长 993 行）。`HeroKillBattle.h` 与全部 174 项旧批准测试零改动。
- **M4 新增落地核心资产（`Source/HeroKillCore/{Public,Private}/Kernel/` 累计 45 文件全部 `< 1000` 行，最长 `HKTrickFlow.cpp` 948 行）**：
  - `HKBattleFlowTypes.h` / `HKBattleFlowKernel.{h,cpp}` / `HKBattleFlowTurns.cpp` / `HKBattleFlowWindows.cpp`：单一强类型帧栈 + 唯一外层推进循环 `Advance()` + 全局唯一开放请求五元组校验；统一承载同根续点（主动技能/主动桃/判定摸牌支付子树→收益子树→唯一底牌收尾）、回合六阶段与门神绑定、三分离全场监听窗（限次/费用/计次策略/强制费用拦截）与顺次三区脱敏选牌（不透明令牌+实时原区域校验）。
  - `HKStrikeFlow.cpp`、`HKVitalityFlow.cpp`、`HKDyingDeathFlow.cpp`：攻防命中与目标转移链（门神/沉鱼/豹头快照/精准/红黑杀盾/玉如意/三板斧/追杀/B437 防伤替换/B76/B289/N2 收尾）、伤害/流失/支付三态、非零席 B81 多轮求药、B83 终局截断，以及强制启用回复定义门禁的主动实体桃。
  - `HKJudgmentFlow.cpp`、`HKDelayedFlow.cpp`、`HKNullifyFlow.cpp`、`HKTrickFlow.cpp`、`HKSpecialInteractionFlow.cpp`：四步判定（翻前取消/改判先等弃牌子树/有效花色/取牌唯一去向/双空 B112）、延时锦囊（同名禁重/后放先判/手捧雷防死循环）、多层无懈反制链、群攻逆时针全集与 B108/B173 全免疫写前拒绝、决斗/借刀/五谷/休养与暗拼点/攻心/舍身骨架。
  - 完整迁入核销 [`M4_MIGRATION_53.md`](../CRDocs/M4_MIGRATION_53.md) 全部 53 项正式断言及 `M2-D02`（杀/锦囊白名单标点与嵌入 `U+0000` 诊断无碰撞）。
- **跨阶段承接边界（[`DEFERRED.md`](../CRDocs/DEFERRED.md)）**：`M2-D03`（`05.16/18/22/23` M5 剩余来源帧 → **M5**）、`M2-D04`（`S26/S27` 真实概率/四象限与跨层持久化 → **M5/M6**）、`M2-D05`（`05.26` Shipping 独立打包剔除注入 → **Step 39**）。纯内存无头验收范围，非 UI/实机/Shipping 终验。

## 下一步

1. **按指令暂不进入 M5**；待用户发起 **Step M5（`L2`）** 时，承接 `28C-10` 特殊交互收口与 `28C-11`（12 行）全量核销，接入五类多来源生命周期、主辅印四象限与等价换槽、观察者零泄密完整视图与概率漏斗统计，并核销 `M2-D03` 剩余来源帧。
2. **M6 切流拆旧**：完成全量等价终验与拆旧后，无缝接续 `29A～32K`（573 行）与 `33～39`。

[模块入口](contexts/00-index.md) · [稳定契约](ProjectMemory.md) · [007 定稿](../PlanDocs/HK-CORE-007/STATUS.md) · [M4 终审归档](../CRDocs/archive/2026-12-24_StepM4_第7至9轮整改与终审通过审核/INDEX.md) · [延期清单](../CRDocs/DEFERRED.md) · [174 测试台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)。
