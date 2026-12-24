# 实施与自测记录（IMPLEMENTATION）

## 第 9 轮｜Step M4 整改交接（HK-CORE-007｜闭合 R8 仅剩 M4-R1-08 残余、固化 3 条新探针并补齐 #63/#68/#104/#105｜Review Tier: L2）

- **日期／分支**：2026-12-24／codex/architecture-eval
- **本轮边界**：仅处理第 8 轮 REVIEW 中唯一仍 OPEN 的 M4-R1-08 具体残余，固化 NoPeachDefinition、PeachPaymentOrder、JudgmentResumeCleanup 三条新增独立探针，补齐 #63（定义拒绝与全状态守恒）、#68（主动闪、禁用/缺失定义、同请求错响应席/公开装备与暗手牌离区失效/原序号与诊断历史守恒/另一有效令牌继续）、#104/#105（支付子树与挂起恢复同根续点、唯一底牌收尾及终局清理）；已核销 8 项（M4-R1-01/02/03/04/05/06/07/09）、M2-D02、全部既有 361 项回归及 HeroKillBattle.h/174 旧批准测试完整保留；暂不进入 M5，不自行写入 APPROVED。
- **第 6 轮完整归档**：已将第 6 轮原正文（零摘要删减、仅调整相对路径）完整归档至 [archive/2026-12-24_StepM4_第6轮整改与独立复审审核/INDEX.md](../2026-12-24_StepM4_第6轮整改与独立复审审核/INDEX.md) 并更新 [archive/INDEX.md](../INDEX.md)，活动区严格限第 7～9 轮。

### 一、M4-R1-08 残余整改与三条新探针／剩余有效断言固化

| 问题 ID | 第 9 轮整改源码落点 | 固化回归与验证用例 |
| :--- | :--- | :--- |
| M4-R1-08 | HKVitalityFlow.cpp：移除 TryPlayPeachCard 按桃名默认回退 Heal=1 的逻辑，保持空定义表兼容开局但强制主动用药必须命中已登记且启用的 Heal > 0 定义；拆出 ExecuteRecoverHpInCurrentRoot 复用当前根与预算；TryPlayPeachCard 移牌支付后改由 EFlowPeachResumeStep（AfterPayment -> AfterRecover -> None）驱动。<br>HKJudgmentFlow.cpp：TryBeginJudgment 在 Input.ParentEventId > 0 时沿用当前根而非新开根；TryPlayJudgmentDrawCard 移牌支付后改由 EFlowJudgmentDrawResumeStep（AfterPayment -> AfterJudgment -> None）驱动。<br>HKBattleFlowKernel.h / HKBattleFlowKernel.cpp：在 Advance() 统一驱动主动桃与判定摸牌同根续点（先结清支付子树如 M07，再回复并等 H15 子树或四步判定与摸牌子树结清，最后经 RecycleSettlementCardsForEvent 完成底牌唯一去向回收）；PushFrame 保留父事件非零时的 CurrentRootEventId；TryStart/SealFault/AbortAllFramesForTerminal 完整清理续点状态。<br>HKBattleFlowWindows.cpp：HandleSeqDiscardDecision 增加选牌实体当前实时区域与原选项 Zone 一致校验。<br>HKStrikeFlow.cpp：TryBeginStrike 写前校验 CardEffectParamsByCardId 禁用标记。 | HeroKillM4ReviewR8Test.cpp：<br>1. **HeroKill.M4.ReviewR8.NoPeachDefinition**（#63：空定义表兼容开局、未登记/缺失桃定义主动用药写前拒绝，核验血/手牌/摸牌堆/弃牌堆/移牌序号/请求与根/事实/预算/输入诊断/三路随机流全守恒）；<br>2. **HeroKill.M4.ReviewR8.PeachPaymentOrder**（#105：末手桃 M07 挂起期间仍 3 血且底牌留结算区，结清后回血并等 H15 子窗完结才唯一回收至弃牌堆，全链同根，并验支付子树触发终局时 AbortClean 截断）；<br>3. **HeroKill.M4.ReviewR8.JudgmentResumeCleanup**（#104：席 1 改判挂起与末手 M07 支付挂起恢复后红判摸 2 且用牌实体唯一回收至弃牌堆、栈深 0、全链同根）；<br>4. **HeroKill.M4.ReviewR8.SelectCardAndDefBoundaries**（#68：主动闪四入口拒、禁用/缺失定义拒，以及同一 SequentialDiscardSelect 请求内错响应席拒、公开装备离区拒、暗手牌首槽离区旧令牌拒并保持原序号/诊断历史/牌区守恒、另一有效盲选令牌继续收尾）；<br>同步补全 HeroKillM4ReviewR7Test.cpp #63 守恒断言与明确启用定义，并更新 [M4_MIGRATION_53.md](../../M4_MIGRATION_53.md)。 |

### 二、本轮五项硬门禁自测证据

- **静态红线（Tools/Scripts/StaticGuard.bat）**：扫描 285 个手写文件，最长 993 行，ERROR 0 / WARN 0 / INFO 42，退出码 0。
- **UE 5.4.3 编译（Tools/Scripts/BuildEditor.bat）**：HeroKillEditor Win64 Development，VS2022 14.38.33145 / Windows SDK 10.0.19041.0，退出码 0，0 错 0 警。
- **全量无头自动化回归（Tools/Scripts/RunHeadlessTests.bat）**：报告 [AutomationReports/Run_20261224_105627_f95798/index.json](../../../AutomationReports/Run_20261224_105627_f95798/index.json)，**Tests=365 / Succeeded=365 / Failed=0 / NotRun=0 / Warnings=0**（R8 361 基线逐名缺 0 + 新增 4 项 HeroKill.M4.ReviewR8.*，含 HeroKill.S19B.Fuzz.RandomActionsInvariant），退出码 0。
- **Git 洁净与隔离守恒**：git diff --check 与 git diff --cached --check 均退出码 0；HeroKillBattle.h 与全部 174 项旧批准测试零修改，无构建脏产物入库；状态置为 READY_FOR_REVIEW，交接第 9 轮独立 L2 复审。

---
## 第 8 轮｜Step M4 整改交接（`HK-CORE-007`｜闭合 R7 两项残余、固化 AllImmune 与 BadDiscardCount 并补齐 #63/#68/#104/#105｜`Review Tier: L2`）

- **日期／分支**：2026-12-24／`codex/architecture-eval`
- **本轮边界**：仅处理第 7 轮 REVIEW 中仍 `OPEN` 的 `M4-R1-02` 与 `M4-R1-08` 具体残余，固化 `AllImmune`、`BadDiscardCount` 两条新增独立反例，补齐 `#63/#68/#104/#105` 真实有效断言；已核销 7 项（`M4-R1-01/03/04/05/06/07/09`）、`M2-D02`、全部既有 357 项回归及 `HeroKillBattle.h`/174 旧批准测试完整保留；不进入 M5，不自行写入 `APPROVED`。
- **第 5 轮完整归档**：已将第 5 轮原正文（零摘要删减、仅调整相对路径）完整归档至 [`archive/2026-12-24_StepM4_第5轮整改与独立复审审核/INDEX.md`](../2026-12-24_StepM4_第5轮整改与独立复审审核/INDEX.md) 并更新 [`archive/INDEX.md`](../INDEX.md)，活动区严格限第 6～8 轮。

### 一、两项 OPEN 残余整改与新增反例/有效断言固化

| 问题 ID | 第 8 轮整改源码落点 | 固化回归与验证用例 |
| :--- | :--- | :--- |
| `M4-R1-02` | `HKTrickFlow.cpp` 将目标改写与 `ImmuneSeats` 完全排除前移至写前预检（`PreviewCardMoveNeedsWindow`、`ResetDiagnosticAndCommand`、`TryReserveBudgetSlots` 之前），遵守 B108/B173：完全排除后无剩余合法目标时原子拒绝、底牌留手、零帧零事实零预算；`PeachGarden` 同步按排除后的实际合法目标校验受伤状态。 | `HeroKillM4ReviewR7Test.cpp`：固化 **`HeroKill.M4.ReviewR7.AllImmune`**（两席 `CARD_SAVAGE` 唯一目标全免疫写前拒绝，底牌留手、栈深 0、事实 0、预算 0）；保留 `GroupSubset` 部分免疫与 B76 回归 |
| `M4-R1-08` | `HKBattleFlowTypes.h` 为 `FHKCardEffectParamOverride` 新增 `bEnabled` 禁用标记，为 `FHKJudgmentInput` 新增 `DrawOnMatchCount`；`HKTrickFlow.cpp` 对 `NormalDiscardOrSteal` 拦截非法局内 `DiscardCount != 1`（及禁用定义）并压缩牌规则表使文件保持 949 行；`HKVitalityFlow.cpp` 新增出牌阶段主动实体药入口 `TryPlayPeachCard`（校验启用且合法回复定义、自身目标、非满血；走唯一写点进结算区产 `C03`、回血产 `H15` 并回收）；`HKJudgmentFlow.cpp` 新增出牌阶段判定摸牌入口 `TryPlayJudgmentDrawCard`（消费实体进结算区产 `C03`、执行红色四步判定、匹配后按牌序摸两张并统一回收结算区）。 | `HeroKillM4ReviewR7Test.cpp`：固化 **`HeroKill.M4.ReviewR7.BadDiscardCount`**（`#68` 弃牌/探囊 `DiscardCount=2` 写前拒绝）、**`HeroKill.M4.ReviewR7.ActivePeachAndEnabledHealDef`**（`#63/#105` 禁用/Heal=0/非回复/缺失/满血/他人目标零变化拒绝与合法主动桃消费回血）、**`HeroKill.M4.ReviewR7.JudgmentDrawDemoCard`**（`#104` 非法目标拒绝、红判顺次摸两张 vs 黑判零摸牌）；同步更新 [`M4_MIGRATION_53.md`](../../M4_MIGRATION_53.md) |

### 二、本轮五项硬门禁自测证据

- **静态红线（`Tools/Scripts/StaticGuard.bat`）**：扫描 284 个手写文件，最长 993 行（`HKTrickFlow.cpp` 949 行），`ERROR 0 / WARN 0 / INFO 41`，退出码 `0`。
- **UE 5.4.3 编译（`Tools/Scripts/BuildEditor.bat`）**：`HeroKillEditor Win64 Development`，VS2022 `14.38.33145` / Windows SDK `10.0.19041.0`，退出码 `0`，0 错 0 警。
- **全量无头自动化回归（`Tools/Scripts/RunHeadlessTests.bat`）**：报告 [`AutomationReports/Run_20261224_104207_e79828/index.json`](../../../AutomationReports/Run_20261224_104207_e79828/index.json)，**`Tests=361 / Succeeded=361 / Failed=0 / NotRun=0 / Warnings=0`**（R7 357 基线逐名缺 0 + 新增 4 项 `HeroKill.M4.ReviewR7.*`，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`），退出码 `0`。
- **Git 洁净与隔离守恒**：`git diff --check` 与 `git diff --cached --check` 均退出码 `0`；`HeroKillBattle.h` 与全部 174 项旧批准测试零修改，无构建脏产物入库；状态置为 `READY_FOR_REVIEW`，交接第 8 轮独立 L2 复审。

---

## 第 7 轮｜Step M4 整改交接（`HK-CORE-007`｜闭合 R6 仅剩两项 OPEN 残余、固化 3 条反例与第 4 轮完整归档｜`Review Tier: L2`）

- **日期／分支**：2026-12-24／`codex/architecture-eval`
- **本轮边界**：仅处理第 6 轮 REVIEW 中仍 `OPEN` 的 `M4-R1-02` 与 `M4-R1-08` 两项残余，固化 `GroupSubset`、`CostSubtreeOrder`、`MandatoryCost` 三条新独立反例并补齐 `#67/#68/#109` 有效断言；已核销 7 项（`M4-R1-01/03/04/05/06/07/09`）、`M2-D02`、全部既有 352 项回归及 `HeroKillBattle.h`/174 旧批准测试完整保留；不进入 M5，不自行写入 `APPROVED`。
- **第 4 轮完整归档**：已将第 4 轮原正文（零摘要删减、仅调整相对路径）完整归档至 [`archive/2026-12-24_StepM4_第4轮整改与独立复审审核/INDEX.md`](../2026-12-24_StepM4_第4轮整改与独立复审审核/INDEX.md) 并更新 [`archive/INDEX.md`](../INDEX.md)，活动区严格限第 5～7 轮。

### 一、两项 OPEN 残余整改与三条新独立反例固化

| 问题 ID | 第 7 轮整改源码落点 | 固化回归与验证用例 |
| :--- | :--- | :--- |
| `M4-R1-02` | `HKTrickFlow.cpp` 对群体锦囊（B168 烽火/万箭覆盖除己外全部存活席、五谷/休养覆盖全部存活席）按逆时针座次序构造规范全集：申报目标为空时自动派生全集，非空申报若遗漏、附加或乱序则写前零副作用拒绝；保留免疫、鲁莽改写与 B76 中途死亡规则。 | `HeroKillM4ReviewR6Test.cpp`：固化 **`HeroKill.M4.ReviewR6.GroupSubset`**（遗漏席 2 写前拒绝留底牌、乱序拒绝、空目标自动派生逆时针全集结算、合法 `ImmuneSeats` 跳过）；`HeroKillM4ReviewHardeningTest.cpp` B76 同步补齐完整 3 席目标 `{2,3,0}` |
| `M4-R1-08` | `HKBattleFlowWindows.cpp`：`FWindowContext` 新增 `bPendingExecuteAfterCost` 续点，选牌费用移牌若推入子窗（如末手触发 `M07` 空手挂起），暂停本窗待子树完整结清后再重验资格并执行本体效果（严守 B74）；`CollectFilteredCandidatesForFact` 与 `StepWindowFrame` 受理前排除非法带选牌费用的强制触发定义（零收益零计次、战斗继续）。`HKBattleFlowTypes.h`/`HKBattleFlowKernel.h`/`HKBattleFlowKernel.cpp`/`HKBattleFlowTurns.cpp`/`HKStrikeFlow.cpp`/`HKTrickFlow.cpp`/`HKDyingDeathFlow.cpp`：新增局内牌定义参数覆盖 `CardEffectParamsByCardId`（真实驱动 `Damage`/`DrawCount`/`Heal`/`DiscardCount`，`Heal=0` 写前拒绝保原请求）与出牌阶段真实主动技能入口 `TryActivateActiveSkill`（校验阶段/回合席/目标/费用/限次、支持费用子树续点与回合末重置）。 | `HeroKillM4ReviewR6Test.cpp`：固化 **`HeroKill.M4.ReviewR6.CostSubtreeOrder`**、**`HeroKill.M4.ReviewR6.MandatoryCost`**、`HeroKill.M4.ReviewR6.DataDrivenCardParams`（`#67/#68`：`Damage 1->2`、`DrawCount 2->3`、`AttackRange 1->2`、`Heal 0/2/5`）、`HeroKill.M4.ReviewR6.StrategistActiveSkill`（`#109`：无扣血主动弃一摸二、非法目标零损耗、限次与回合末重置）；同步更新 [`M4_MIGRATION_53.md`](../../M4_MIGRATION_53.md) |

### 二、本轮五项硬门禁自测证据

- **静态红线（`Tools/Scripts/StaticGuard.bat`）**：扫描 283 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 41`，退出码 `0`。
- **UE 5.4.3 编译（`Tools/Scripts/BuildEditor.bat`）**：`HeroKillEditor Win64 Development`，VS2022 `14.38.33145` / Windows SDK `10.0.19041.0`，退出码 `0`，0 错 0 警。
- **全量无头自动化回归（`Tools/Scripts/RunHeadlessTests.bat`）**：报告 [`AutomationReports/Run_20261224_101832_9b78ee/index.json`](../../../AutomationReports/Run_20261224_101832_9b78ee/index.json)，**`Tests=357 / Succeeded=357 / Failed=0 / NotRun=0 / Warnings=0`**（R6 352 基线逐名缺 0 + 新增 5 项 `HeroKill.M4.ReviewR6.*`，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`），退出码 `0`。
- **Git 洁净与隔离守恒**：`git diff --check` 与 `git diff --cached --check` 均退出码 `0`；`HeroKillBattle.h` 与全部 174 项旧批准测试零修改，无构建脏产物入库；状态置为 `READY_FOR_REVIEW`，交接第 7 轮独立 L2 复审。

---

> 第 6 轮完整历史见 [归档](../2026-12-24_StepM4_第6轮整改与独立复审审核/IMPLEMENTATION.md)。
