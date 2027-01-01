# Step 29C 执行记录

## 第 2 轮整改 · 2027-01-01

回应[第 1 轮独审](REVIEW.md)的 `S29C-R1-01～04`。基线 `3d14f44` 加送审工作树，**未改动任何内核生产代码**（[HKTrickFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp) 仍为 755 行，SHA256 `A2F14B6DE6F9F379411F33754B7F070C4598208558BF1DCE9C1C8D9A971ABEFD`）。

改动文件：
- 新增 [HeroKillS29CLegacyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29CLegacyTest.cpp)（234 行，SHA256 `5DF0FA288220EACAB128F15CF3948E6850B90F811A021D8FA5C525EF8159EF63`）
- 更新 [HeroKillS29COfficialCardsTest.cpp](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp)（952 行，SHA256 `D601EF107ED14E0C63EA2EA702E1E8D7487C4F17BD964E3B72CDEC8F15481AAA`）
- 更新 [HeroKillS29CReverifyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29CReverifyTest.cpp)（393 行，SHA256 `33D3C58A18DF540230E1A2F98122FF9B85ED2A8ABD82D6424FD2D8B4D110C06B`）

### S29C-R1-01 · 恢复旧聚合用例原名与完整断言

新增 `HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal`（[HeroKillS29CLegacyTest.cpp#L70](../Source/HeroKillTests/Private/HeroKillS29CLegacyTest.cpp#L70)），严格对照 `0ea266e` 原文件第 282～364 行（同种子 `29001`、三席各 5 张起手牌花色点数完全一致、摸牌堆顶 `CARD_DISMANTLE(♥Q)`/`CARD_NULLIFY(♣Q)` 及 6 张 `CARD_STRIKE(♠8)`），按统一内核逐轮发牌顺序交错排布，并在所有操作前先校验实体 ID `> 0`。

| 断言项 | `0ea266e` 旧交互 | 当前统一内核新交互 | 终态 |
| --- | --- | --- | --- |
| 主动闪 / 主动无懈 / 满血药 | `FHeroKillCardPlayDispatcher::TryPlayCard` | `TryBeginStrike` / `TryBeginTrick` / `TryPlayPeachCard` | 均写前拒绝 |
| 无中生有首问与席 1 抵消 | `TrySubmitResponse("Resolve"/"Nullify")` | `SubmitDecision` + `NullifyRespond` | 首问席 0，抵消后席 0 手牌减 1 |
| 探囊取席 1 暗手牌 | `SelectCard` + 下标 `1` | `SequentialDiscardSelect` + 盲选不透明令牌 `OpaqueToken` | 消耗 1 得 1，席 0 手牌净数不变 |
| 釜底拆席 2 暗手牌 | `SelectCard` + 下标 `1` | `SequentialDiscardSelect` + 盲选不透明令牌 `OpaqueToken` | 席 2 手牌减 1 |
| 杀命中与牌区守恒 | `TrySubmitResponse("Pass")` | `TryBeginStrike` + `SubmitDecision` | 席 1 体力降为 3，守恒通过 |

独立运行说明：UE5 `StartsWith:` 传入与用例全名完全相等的字符串不匹配（`Run_20270101_160816` 报零匹配），改用前缀 `StartsWith:HeroKill.S29.` 后正确发现并通过 2/2（[Run_20270101_160851_dee8eb](../AutomationReports/Run_20270101_160851_dee8eb/index.json)），同时在全量 567/567 中已核验发现并成功。

### S29C-R1-02 · 29C-10 窗外无懈持牌初态与同类负例横查

- 局 `29340`（[HeroKillS29COfficialCardsTest.cpp#L655](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L655)）牌序改为 `{Nullify, Nullify, Strike, ExNihilo, Strike, Strike, Strike, Strike}`，先硬断言席 0 实际持有 `Nullify0 > 0`（`CardId == CARD_NULLIFY`、`OwnerSeat == 0`、`Zone == Hand`、`!HasOpenRequest()`）与 `Ex0 > 0`、`Nullify1 > 0`。
- 再提交窗外 `TryBeginTrick`，断言拒绝原因包含 `实体锦囊牌定义与申报锦囊类别不匹配`（非底牌缺失）且 `CheckUnchanged` 零副作用；窗内错席拒绝与合法抵消保持不变。
- 横查本步同类负例（`LegalAndIllegal` 主动闪/无懈/满血药、`ThreeZonesAndEmpty` 每次釜底底牌、`ExNihilo` B127 实体、`StrikeAndDodge`、`PeachAndRescue`、`PreflightAndDistanceLock`、`ObserverReplay`），均确认实际持有合法实体且在预期分支拒绝。

### S29C-R1-03 · 29C-12 跨步复跑与三牌同号表

- 新增 `HeroKill.S29C.Reverify29B.ThreeLayerAndRedecide`（[HeroKillS29CReverifyTest.cpp#L205](../Source/HeroKillTests/Private/HeroKillS29CReverifyTest.cpp#L205)）：釜底、探囊分别验证 0～3 层反制、席 1 首轮放弃次层支付实体 5、席 2 两次支付实体 3/6 后空手跳过；核 `N02` 为 `3/6/8/10`、`N03` 逐张、`N04` 一次、奇数 `C12`、釜底偶数弃目标手牌减 1 且原牌回收、探囊偶数 `M09=1` 且使用者手牌补 1。
- 扩充 `HeroKill.S29C.Reverify29B.PublishResume`（[HeroKillS29CReverifyTest.cpp#L283](../Source/HeroKillTests/Private/HeroKillS29CReverifyTest.cpp#L283)）：两牌分别覆盖 `M02/1,2`、`N03/1,2`、`N04/0,1` 共 12 个挂起恢复分支。每分支先拒旧无懈号、再拒错席、再用原号接受、再拒旧子窗号；核 `M02/N03` 从回合席 0 重问且无重复回收，`N04` 不重开询问且偶数（0 层）真正进入 `SequentialDiscardSelect` 选牌结算，奇数（1 层）不选牌不生效。

12 条恢复轨迹（[Run_20270101_160817_0fcf1d](../AutomationReports/Run_20270101_160817_0fcf1d/index.json)）：
- 釜底/探囊 `M02/1,2`：根 2 → 链 5 → 子窗 11（父 10），请求 3，席 2，付款 1，弃 1，预算 6/0，`lyr=1/0,cur=0,lr=1,w=0/1,cl=0,rec=0/-1,dec=0`。
- 釜底/探囊 `N03/1,2`：根 2 → 链 4 → 子窗 9（父 4），请求 1，席 2，付款 1，弃 1，预算 4/0，`lyr=1/1,cur=0,lr=1,cl=0,rec=0/-1,dec=0`。
- 釜底/探囊 `N04/0`：根 2 → 链 4 → 子窗 8（父 4），请求 1，席 2，付款 0，弃 0，预算 3/0，`lyr=0/0,cur=3,lr=-1,w=0/2,cl=1,rec=0/-1,dec=3`；恢复后真正进入选牌。
- 釜底/探囊 `N04/1`：根 2 → 链 4 → 子窗 12（父 4），请求 1，席 2，付款 1，弃 1，预算 4/0，`lyr=1/1,cur=3,lr=1,w=0/2,cl=1,rec=0/-1,dec=3`；恢复后直接抵消不选牌。
- 釜底/探囊 `C03` 付款子窗：根 2，请求 1，席 1，预算 4/0，`lyr=1/0,cur=0,lr=1,w=0/1,cl=0,rec=7/1,dec=0`。

三牌同号对照表（`29B-01～11`）：

| 编号 | `CARD_EX_NIHILO`（无中，保留 29B 全量） | `CARD_DISMANTLE`（釜底） | `CARD_SNATCH`（探囊） |
| --- | --- | --- | --- |
| 29B-01 | `S29B.Nullify.Chain`、`Seats` | `S29C.Reverify29B.ThreeLayerAndRedecide`、`SeatsDeathAndBudget` | 同左 |
| 29B-02 | `S29B.Nullify.Seats` | `S29C.Reverify29B.SeatsDeathAndBudget`（七席跨零 6→0→2→3） | 同左 |
| 29B-03 | `S29B.Nullify.Chain` | `S29C.Reverify29B.ThreeLayerAndRedecide`（0～3 层，偶数弃 1） | 同左（偶数 `M09=1`） |
| 29B-04 | `S29B.Nullify.Chain` | `S29C.Reverify29B.ThreeLayerAndRedecide`（席 1 首弃次付，席 2 两付后空手跳过） | 同左 |
| 29B-05 | `S29B.Nullify.Resume`、`PublishResume` | `S29C.Reverify29B.NullifyAndResume`（C03）、`PublishResume`（M02/N03） | 同左 |
| 29B-06 | `S29B.Nullify.Resume`、`PublishResume` | `S29C.Reverify29B.PublishResume`（N04 0/1 层，偶数选牌、奇数抵消） | 同左 |
| 29B-07 | `S29B.Nullify.Death` | `S29C.Reverify29B.SeatsDeathAndBudget`（N02 非终局目标死亡停问回收） | 同左 |
| 29B-08 | 不适用（无中无距离上限，规则依据 `official_cards.json` `baseDistance=0`） | 不适用（釜底无距离上限，`baseDistance=0`） | `S29C.Official.PreflightAndDistanceLock`（正式赤兔锁距后 N02 失马仍完成 `M09`） |
| 29B-09 | `S29B.Nullify.Preflight` | `S29C.Official.PreflightAndDistanceLock`（坏配置 4 例） | 同左 |
| 29B-10 | `S29B.Nullify.Preflight`、`Resume`、`Budget` | `S29C.Reverify29B.PublishResume`（旧号/错席拒绝）、`SeatsDeathAndBudget`（预算超限不付款） | 同左 |
| 29B-11 | `S29B.Nullify.Death` | `S29C.Reverify29B.NullifyAndResume`（真人 N02 阵亡 `EnemyWin` 留底牌） | 同左 |

### S29C-R1-04 · 29C-06 逐区弃牌去向与 B127 无中短堆回收

- `FS29CDismantleAndEmpty`（[HeroKillS29COfficialCardsTest.cpp#L326](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L326)）：三区选弃每次比对 `HandBefore/EquipBefore/JudgeBefore` 与 `DiscardBefore/DiscardAfter`，硬断言每次新增弃牌恰为 **2 张**（釜底自身底牌 + 目标对应区被弃实体），手牌/装备 `Eq1`/判定 `J1` 均确认离开原区并进入弃牌堆；`C04` 空区例 `K5` 断言弃牌堆恰含 `TargetOnly`（额外费用）与 `DisOnly`（釜底底牌）两张且结算区清空。
- `FS29CExNihiloAndNullify`（[HeroKillS29COfficialCardsTest.cpp#L596](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L596)）：新增 B127 正例（局 `29338`），两层反制后原摸牌堆余 1 张（`LastDrawPileCard`）、弃牌堆有两张已付无懈（`Nul1`、`Nul2`）。断言摸二完整实得（含原堆最后 1 张与至少一张回收无懈，不含结算中无中 `ExId`），触发 `D06=1`、`D07=1`（`Amount=2`）、`D08=0`，最终弃牌堆恰为 `{ExId}`，守恒通过。

### 第 2 轮五项门禁

1. 中文注释与作用域：全部新增/改动文件全中文注释，生产代码零改动、零审查编号。
2. `Tools/Scripts/StaticGuard.bat` 退出 0：扫描 303 个手写文件，最长 990 行（`HeroKillS22CoverageTest.cpp`），三份测试分别为 234 / 952 / 393 行，`HKTrickFlow.cpp` 755 行。
   - `[静态红线] ERROR 0 / WARN 0 / INFO 16`
   - `[静态红线通过] 无阻断项。`
3. `Tools/Scripts/BuildEditor.bat` 退出 0：UE 5.4.3 Win64 Development，仅重编测试模块，零编译错误及警告。
4. `Tools/Scripts/RunHeadlessTests.bat`：
   - 旧名聚合前缀 `StartsWith:HeroKill.S29.` **2/2**（[Run_20270101_160851_dee8eb](../AutomationReports/Run_20270101_160851_dee8eb/index.json)），含 `HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal` 与 `HeroKill.S29.OfficialDeck.CountAndSuitDistribution`。
   - 定向 `StartsWith:HeroKill.S29C` **11/11**（[Run_20270101_160817_0fcf1d](../AutomationReports/Run_20270101_160817_0fcf1d/index.json)）。
   - 全量 **567/567**（[Run_20270101_160914_e84a34](../AutomationReports/Run_20270101_160914_e84a34/index.json)），退出 0，无警告/失败/未跑/进行中。相对第 1 轮独审基线 `816cb9`（565 项）零缺失，精确新增 `HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal` 与 `HeroKill.S29C.Reverify29B.ThreeLayerAndRedecide`，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。
5. `git diff --check`、`git diff --cached --check` 均退出 0；未跟踪仅三份测试文件，无构建产物。

边界保持不变：限编辑器内核、正式牌子集与受限监听；转化/仿用留 `29L`，延时判定留 `29D`，正式英雄与印留后续步。送独立 L2 复审。

---

## 开工锁定 · 第 1 轮 · 2027-01-01

- 基线：`codex/architecture-eval`，提交 `3d14f44`（Step 29B 第 2 轮独立 L2 `APPROVED`，归档见[29B 归档](archive/2027-01-01_Step29B_逐目标无懈与父窗口恢复/INDEX.md)），基线测试 555/555。
- 依据：[29C 任务单](../PlanDocs/HK-CORE-005/Steps/29C.md) · [GUIDE](../PlanDocs/HK-CORE-005/GUIDE.md) · [TRACE](../PlanDocs/HK-CORE-005/TRACE.md) · [official_cards.json](../Content/GameData/Cards/official_cards.json)。
- 本步对象：正式 3 种基本牌（`CARD_STRIKE`、`CARD_DODGE`、`CARD_PEACH`）与 4 种普通锦囊（`CARD_DISMANTLE`、`CARD_SNATCH`、`CARD_EX_NIHILO`、`CARD_NULLIFY`）。辅助摆局使用已无额外技能处理器阻塞的两匹正式马（`CARD_EQUIP_HORSE_CHITU`、`CARD_EQUIP_HORSE_DILU`）与正式延时牌 `CARD_IMPRISON`。

| 现有入口 | 修前状态与缺口 | 本步处理 |
| --- | --- | --- |
| `ResolveNativeCardRole` / `HKStrikeFlow` / `HKVitalityFlow` / `HKDyingDeathFlow` | 已支持正式 `CARD_STRIKE`、`CARD_DODGE`、`CARD_PEACH`、`CARD_NULLIFY`；`ResolveCardParameters` 自动解析 `Heal=1`、`Damage=1`、`Count=1` | 直接编写正式四表正反例测试验证 |
| `HKTrickFlow.cpp` `TryResolveTrickCardRule` | 缺少正式 `CARD_DISMANTLE`（釜底抽薪）与 `CARD_SNATCH`（探囊取物）ID 映射 | 接入两张正式 ID（釜底无距离上限、探囊 `MaxDistance=1`、`bIsSteal=true`） |
| `HKTrickFlow.cpp` 正式普通锦囊配置校验 | 原仅对 `CARD_EX_NIHILO` 校验无懈配置并锁定 `AllowedNullifyCardIds` 与 `bAskEmptyHand` | 抽取公共 `IsOfficialNormalTrick` 与 `ValidateOfficialNormalTrickDefinition`，统一覆盖无中/釜底/探囊并锁定唯一 `CARD_NULLIFY` 白名单 |
| `HKCardMoveWritePoint` / `StepSeqDiscardFrame` / `BuildObserverView` | 已具备 `M09` 异席夺取、`DelayedBindings` 自动解绑、`M17` 离判定区、三区实时重构与暗牌不透明令牌脱敏 | 通过正式三区选弃、三区夺取、防重放、C04 空区收尾与旁观者视图断言全量验证 |

## 修前证据

运行 [Run_20270101_154955_9fb1e8](../AutomationReports/Run_20270101_154955_9fb1e8/index.json)（改内核前）：
- `StrikeAndDodge`、`PeachAndRescue`、`NullifyAndShortDeck` 直接通过。
- `BlindTokenAndReplay`、`PreflightAndDistanceLock`、`NullifyAndResume`、`ThreeZonesAndDistance` 均在写前失败，报错：`实体锦囊牌定义与申报锦囊类别不匹配且未获转化授权，零副作用拒绝`。

## 改动清单

1. [HKTrickFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp)（755 行，SHA256 `A2F14B6DE6F9F379411F33754B7F070C4598208558BF1DCE9C1C8D9A971ABEFD`）：
   - `TryResolveTrickCardRule` 补入 `CARD_DISMANTLE` 与 `CARD_SNATCH`。
   - 新增 `IsOfficialNormalTrick` 与 `ValidateOfficialNormalTrickDefinition`，统一校验无中（0 目标/距离 0/`EFF_DRAW_CARDS` `DrawCount=2`）、釜底（1 目标/距离 0/`EFF_DISCARD_TARGET_CARD` `Count=1`）、探囊（1 目标/距离 1/`EFF_TRANSFER_TARGET_CARD` `Count=1`）的目标、距离、唯一 `CARD_NULLIFY` 响应配置和启用状态，并保持兼容 29B 的“正式无中必须配置摸二”诊断文本。
   - `EffAllowedNullify` 与 `Ctx.bAskEmptyHand` 统一切换为基于 `bOfficialNormalTrick` 判定。
2. [HeroKillS29COfficialCardsTest.cpp](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp)（868 行，SHA256 `68FC38FC1D68CF8454812D62EE1028DA50253E10A687DC085708ABCB12C3DE30`）：新增 8 项正式牌验收用例。
3. [HeroKillS29CReverifyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29CReverifyTest.cpp)（278 行，SHA256 `8B73B31873693A4C16DFA98B60A037F01A425F291E638E44983B7A4ABB41AA96`）：新增 2 项对釜底/探囊的 29B 适用行复跑用例。

## 29C 验收矩阵逐行自测（13/13）

| 编号 | 用例与行号 | 结果 |
| --- | --- | --- |
| 29C-01 | `HeroKill.S29C.Basic.StrikeAndDodge`（L205） | 合法距离首杀挂起 `StrikeDodge`，放弃后扣血 1、底牌结清、阶段次数 +1 |
| 29C-02 | `HeroKill.S29C.Basic.StrikeAndDodge`（L205） | 超距杀与同回合无许可再杀写前拒绝，`CheckUnchanged` 零副作用 |
| 29C-03 | `HeroKill.S29C.Basic.StrikeAndDodge`（L205） | 响应闪抵消一次且不退杀次数；主动打闪经杀/药/锦囊/装备四入口均写前拒绝 |
| 29C-04 | `HeroKill.S29C.Basic.PeachAndRescue`（L268） | 满血主动用药与给他人用药写前拒绝；受伤 3/4 回 1 到 4/4 不过上限 |
| 29C-05 | `HeroKill.S29C.Basic.PeachAndRescue`（L268） | -1 血队友连续交两张正式药，-1→0 不提前脱险重开二轮，0→1 才脱险 |
| 29C-06 | `HeroKill.S29C.Dismantle.ThreeZonesAndEmpty`（L326） | 釜底逐区各弃手牌（脱敏）/防御马/画地（`M17` 解绑），`M09=0`；三区全空禁发 |
| 29C-07 | `HeroKill.S29C.Snatch.ThreeZonesAndDistance`（L457） | 4 席距 2 超距拒绝；距 1 取队友画地入手并解绑（可再放同名），`M09+1`、`M17+1`、`M08` 不变 |
| 29C-08 | `HeroKill.S29C.Dismantle.ThreeZonesAndEmpty`（L326） | C04 费用窗交出目标唯一手牌后三区全空，无懈放弃安全收尾无悬空令牌、无残留请求 |
| 29C-09 | `HeroKill.S29C.ExNihilo.NullifyAndShortDeck`（L564） | 正式无中一层反制摸 0、两层摸 2；短堆余 1 摸 1 记 `D08=1`，双空摸 0 记 `D08=2` |
| 29C-10 | `HeroKill.S29C.ExNihilo.NullifyAndShortDeck`（L564） | 窗外无懈写前拒绝；窗内伪造响应者拒绝；合法响应者抵消成功 |
| 29C-11 | `HeroKill.S29C.Observer.BlindTokenAndReplay`（L655） | 旁观席 1/2 看不到对方候选与令牌；操作者手牌脱敏；裸 ID、冲突 ID、重放旧令牌均拒且零副作用 |
| 29C-12 | `PreflightAndDistanceLock`（L709）、`NullifyAndResume`（L775）、`SeatsDeathAndBudget`（Reverify L116）、`PublishResume`（Reverify L205） | 釜底/探囊坏配置 4×2 写前拒绝；赤兔锁距后 N02 失马仍完成 `M09`；0～2 层反制、C03/N03/N04 挂起恢复、七席跨零跳死、非终局目标失效回收、真人 N02 终局留底牌、预算超限封口不付无懈全过 |
| 29C-13 | `HeroKill.S29C.Snatch.ThreeZonesAndDistance`（L457） | 分三局取手牌（暗牌盲取不暴露 ID）、防御马（先验防马距 2 拒、装赤兔抵消后夺取撤销）、画地（解绑可再放），均入手、`M09+1`、`M08` 不变 |

### 恢复轨迹（定向报告 [Run_20270101_155314_9a6da3](../AutomationReports/Run_20270101_155314_9a6da3/index.json)）

- `CARD_DISMANTLE/1,2` 与 `CARD_SNATCH/1,2` C03 付款子窗：根 2，请求 1，席 1，预算 4/0，`lyr=1/0,cur=0,lr=1,w=0/1,cl=0,rec=7/1,dec=0`。
- `CARD_DISMANTLE` 与 `CARD_SNATCH` N03：根 2 → 链 4 → 子窗 9（父 4），请求 1，席 2，付款 1，预算 4/0，`lyr=1/1,cur=0,lr=1,cl=0,rec=0/-1,dec=0`；先拒旧无懈号，恢复从席 0 重问，再拒旧子窗号。
- `CARD_DISMANTLE` 与 `CARD_SNATCH` N04：根 2 → 链 4 → 子窗 12（父 4），请求 1，席 2，付款 1，预算 4/0，`lyr=1/1,cur=3,lr=1,w=0/2,cl=1,rec=0/-1,dec=3`；恢复不重开询问，一层抵消、`M09=0`。

## 五项门禁

1. 中文注释与作用域核对：改动与新增文件全中文注释，生产代码零审查编号。
2. `Tools/Scripts/StaticGuard.bat` 退出 0：扫描 302 个手写文件，最长 990 行（`HeroKillS22CoverageTest.cpp`），`HKTrickFlow.cpp` 755 行（`< 800`）。
   - `[静态红线] ERROR 0 / WARN 0 / INFO 15`
   - `[静态红线通过] 无阻断项。`
3. `Tools/Scripts/BuildEditor.bat` 退出 0：UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`），Win64 Development，零编译错误及警告。
4. `Tools/Scripts/RunHeadlessTests.bat`：
   - 定向 `StartsWith:HeroKill.S29C` **10/10**（[Run_20270101_155314_9a6da3](../AutomationReports/Run_20270101_155314_9a6da3/index.json)），退出 0，无警告/失败/未跑/进行中。
   - 全量 **565/565**（[Run_20270101_155342_972fd9](../AutomationReports/Run_20270101_155342_972fd9/index.json)），退出 0，无警告/失败/未跑/进行中。相对 29B 独审基线 `07beaf`（555 项）零缺失，精确新增 10 项 `HeroKill.S29C.*`，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。
5. `git diff --check`、`git diff --cached --check` 均退出 0；未跟踪仅两个新测试文件，无构建产物。

## 未验证边界与后续分工

- 证据限编辑器内核、正式牌定义子集（基本 3、普通锦囊 4、两匹正式马、画地为牢）与受限监听，不代表真人实机或 UI 验证。
- 转化与仿用留 `29L`；延时锦囊完整判定生命周期留 `29D`；群体锦囊留 `29E`；决斗/借刀留 `29G`；带技能武器留 `29H～K`；正式英雄与印组合留 `31E/32F`。
- 现行延期项保留见 [DEFERRED.md](DEFERRED.md)。送独立 L2 审核。
