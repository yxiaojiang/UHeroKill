# Step M4 第 6 轮实施与自测归档（IMPLEMENTATION）

## 第 6 轮｜Step M4 整改交接（`HK-CORE-007`｜闭合 R5 六项 OPEN 残余、固化 3 项新反例与第 3 轮完整归档｜`Review Tier: L2`）

- **日期／分支**：2026-12-24／`codex/architecture-eval`
- **本轮边界**：仅处理第 5 轮 REVIEW 中仍 `OPEN` 的 `M4-R1-01/02/04/05/07/08` 六项具体残余，固化 `DiscardSelf`、`BindPhase`、`PayOpen` 三项新独立反例；已核销项 `M4-R1-03/06/09`、`M2-D02`、全部既有 346 项通过用例、`HeroKillBattle.h` 与 174 项旧批准测试完整保留；不进入 M5，不自行写入 `APPROVED`。
- **第 3 轮完整归档**：已将第 3 轮原正文（零摘要删减、仅调整相对路径）完整归档至 [`archive/2026-12-24_StepM4_第3轮整改与独立复审审核/INDEX.md`](../2026-12-24_StepM4_第3轮整改与独立复审审核/INDEX.md) 并更新 [`archive/INDEX.md`](../INDEX.md)，活动区严格限第 4～6 轮。

### 一、六项 OPEN 残余整改与三项新独立反例固化

| 问题 ID | 第 6 轮整改源码落点 | 固化回归与验证用例 |
| :--- | :--- | :--- |
| `M4-R1-01` | `HKBattleFlowTurns.cpp:422/459` 两个外部阶段根入口 `T05` 统一传 `ParentEventId = CurrentRootEventId`，与 `PumpTurnLifecycle` 的 `T06/T03/T04` 及 `TryBeginDelayedJudgmentPhase` 共享同一阶段虚拟根与父链契约。 | `HeroKillM4ReviewR5Test.cpp`：`HeroKill.M4.ReviewR5.PhaseRootAndTightBudget`（同局 `T05` 真实挂起→延时无懈/判定→恢复的同根/父链、请求序与紧预算 `ExactUsed` / `ExactUsed - 1` 对照，诊断保留原阶段根命令） |
| `M4-R1-02` | `HKTrickFlow.cpp` 移除泛化 `CARD_TRICK` 兼容绕过与松散 `Contains` 匹配，新增精确牌定义表 `TryResolveTrickCardRule`（派生 `DerivedAmount`、`bDerivedStealToActor`、`bDerivedCanBeNullified`、`bSelfOnly`、`bRequireOtherTarget`、`bSingleTargetOnly`、`MaxDistance`），接入 `FHKPrecheckService::ComputeEffectiveDistance` 校验探囊距离 ≤1 与单目标/他席/固定数量，普通牌禁止自报关闭无懈；`TryBeginTrick` 移牌直接消费预留槽。 | `HeroKillM4ReviewR5Test.cpp`：固化 **`HeroKill.M4.ReviewR5.DiscardSelf`**（含普通牌不可自报关闭无懈）；`HeroKillM4FullMigration53Test.cpp` `S12ToS19B` 4b（探囊距离 2 拒绝、装 `-1` 进攻马后放行、自报冲突数量拒绝）；保留 `CardIdentity`/`DrawTarget`/多目标去重 |
| `M4-R1-04` | `HKBattleFlowWindows.cpp:257-275` 修复 `CommitCardMove` 自预留槽位未传 `bHasReservedSlot=true` 给 `PublishAndPushWindow` 导致的重复计费故障与 `ReservedCount` 泄漏（并归还未使用预留槽）；`HKJudgmentFlow.cpp` 回收失败即返 `Faulted`、回收推子窗即暂停于 Step 1 待结清再翻牌；翻牌联合预留 `M02 + J04`，推移牌子窗后经 `bPendingJ04AfterFlip` 顺次派发 `J04`；改判合并 `M02 + J06` 为单次写前联合预留，少 1 格原子拒绝。 | `HeroKillM4ReviewR5Test.cpp`：`HeroKill.M4.ReviewR5.JudgmentMoveBudgetAndSubtrees`（翻牌 `M02+J04` +/-1 与顺序、`ReservedCount` 归零；改判 `M02+J06` +/-1 与原子拒绝；回收 `M02` 子窗先挂起不提前翻牌）；`HeroKillS28C10.03` 同步适配翻牌移牌子窗 |
| `M4-R1-05` | `HKBattleFlowTurns.cpp:52-79` `TryBindMenShenProtection` 严格同时要求 `CurrentPhase == Play`、`BinderSeat == TurnOwnerSeat`、三方存活、无开放请求/活跃帧与真实 `bHasMenShenTakeover` 能力来源，禁止非出牌阶段或非行动席绕过。 | `HeroKillM4ReviewR5Test.cpp`：固化 **`HeroKill.M4.ReviewR5.BindPhase`**（非出牌阶段非行动席/回合席均拒、出牌阶段非行动席拒、行动席合法绑定通过）；`HeroKillM4FullMigration53Test.cpp` 推进至出牌阶段绑定 |
| `M4-R1-07` | `HKVitalityFlow.cpp:189` `TryPayHp` 补齐 `if (OpenRequest.bOpen)` 外部请求门禁，与 `TryRecoverHp` 一致拒绝开放请求期间外部绕过调用并保持原请求与体力不变；`HKTrickFlow.cpp` `PeachGarden` 回复后检查子窗推栈暂停。 | `HeroKillM4ReviewR5Test.cpp`：固化 **`HeroKill.M4.ReviewR5.PayOpen`**（外部 `TryPayHp`/`TryRecoverHp` 一致拒绝）；`HeroKillM4ReviewR5Test.cpp` `RealListenerSuspensionA02A07H12H15Death`（`A02`/`A07`、`H12`/`H15` 与非终局死亡专属 `M11` 挂起期间死者装备未提前清理、恢复后才清余区） |
| `M4-R1-08` | `HKBattleFlowTypes.h` 与 `HKBattleFlowWindows.cpp` 补齐真实运行期监听窗限次过滤（`LimitPerTurn`）、费用弃牌（`bRequireDiscardCost`）与 `OnActivate` vs `OnSuccess` 计次策略（`bCountOnSuccessOnly`）；`HeroKillM4FullMigration53Test.cpp` 替换合成 `FHKSourceRegistry` 测法为真实对局执行，同步更新 [`M4_MIGRATION_53.md`](../../M4_MIGRATION_53.md) `#67/#98/#106/#109/#166`。 | `HeroKillM4FullMigration53Test.cpp` `S20ToS21` Part C（C1 运行期 `OnActivate` vs `OnSuccess` 计次对照、C2 谋士蓄势真实弃一摸二/非法费用拒绝/同回合限次/回合末重置）与 `S12ToS19B` 4b |

### 二、本轮五项硬门禁自测证据

- **静态红线（`Tools/Scripts/StaticGuard.bat`）**：扫描 282 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 40`，退出码 `0`。
- **UE 5.4.3 编译（`Tools/Scripts/BuildEditor.bat`）**：`HeroKillEditor Win64 Development`，VS2022 `14.38.33145` / Windows SDK `10.0.19041.0`，退出码 `0`，0 错 0 警。
- **全量无头自动化回归（`Tools/Scripts/RunHeadlessTests.bat`）**：报告 [`AutomationReports/Run_20261224_100414_cefafd/index.json`](../../../AutomationReports/Run_20261224_100414_cefafd/index.json)，**`Tests=352 / Succeeded=352 / Failed=0 / NotRun=0 / Warnings=0`**（R5 346 基线逐名缺 0 + 新增 6 项 `HeroKill.M4.ReviewR5.*`，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`），退出码 `0`。
- **Git 洁净与隔离守恒**：`git diff --check` 与 `git diff --cached --check` 均退出码 `0`；`HeroKillBattle.h` 与全部 174 项旧批准测试零修改，无构建脏产物入库；状态置为 `READY_FOR_REVIEW`，交接第 6 轮独立 L2 复审。
