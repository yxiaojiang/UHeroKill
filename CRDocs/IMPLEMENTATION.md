# Step 29D 执行记录

## 第 2 轮整改 · 2027-01-01

回应[第 1 轮独审](REVIEW.md#s29d-r1)的 `S29D-R1-01～05`。基线 `51a1361` 加送审工作树，**未改动任何内核生产代码**（[HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp) 仍为 422 行、[HKDelayedFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp) 仍为 799 行，严格低于 800 行，后续扩展须先评估职责拆分余量）。

### 改动文件与精确校验摘要（`StaticGuard.py` 编辑器末行口径 `count('\n') + 1`）

| 文件 | 编辑器行数 | SHA256 |
| --- | ---: | --- |
| [HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp)（未改） | 422 | `0D2B990E7F4B71EF6EEB5D32001CAE72515BE9C6565414B8F5E978749C0DF921` |
| [HKDelayedFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp)（未改） | 799 | `136E571D2A8B7C21D0C95EB26F1034E3A2D2D2AAD5DCE8377F3A35B434495519` |
| [HeroKillS29DLegacyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29DLegacyTest.cpp)（更新） | 263 | `2D924EB78D109C26EC0B15604014B4C75B749AA9E19BAC9F787F3B015AD397A4` |
| [HeroKillS29DDelayedTest.cpp](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp)（更新） | 975 | `751A1FA2EAE1B28F6AF89E4FF6DD5EDA511BF4688D699DA0CE9D2FCB50BD44E1` |
| [HeroKillS29DReverifyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29DReverifyTest.cpp)（更新） | 594 | `AF189B94673041915A5BF14B1E73EBAF1CA8A7AFD6FB7ABF4B21082FB8CF651F` |

### 逐项整改说明（`S29D-R1-01～05`）

1. **S29D-R1-01 · 29D-13 两牌跨步复验补齐**（[HeroKillS29DReverifyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29DReverifyTest.cpp) / [HeroKillS29DDelayedTest.cpp](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp)）：
   - `29B-02`：画地改由席 5 挂至席 6，雷由席 6 自挂，两牌均实际从席 6 跨 `6→0` 跳过已死席 1（`{6, 0, 2, 3, 4, 5}`）。
   - `29B-07`：雷改为席 1 持有并在自身出牌阶段正式 `TryPlaceDelayedTrick(1, 1, ...)` 自挂后自然轮转至判定阶段（零 `TestOnly_PlaceDelayedTrickSetup`）；两牌在非终局宿主 `N02` 阵亡后均停问、无 `J04`、死亡清理将原延时实体移入弃牌堆且无滞留、对局可继续推进至席 2。
   - `29B-09`：在 `DuplicateAndBadConfig` 新增第 5 例「手捧雷清空 `ResponseCardIds`」写前拒绝与 `CheckUnchanged` 状态守恒。
   - `29B-10`：两牌均挂真实 `C03`/`M02`/`N03` 监听（独立 `SkillId`）并限制 `MaxRootBudget=5`，在真实无懈提交跨挂起后触发 `Faulted`、`Code == EHKFaultCode::BudgetExceeded`、`ReservedCount == 0`，并核对无懈实体手牌/离手状态与 `N03` 次数一致。
   - `29B-11`：两牌均补齐反制 `N02` 期间真人宿主（席 0，1 血）阵亡用例，核 `Outcome == EnemyWin`、立即停问、无 `J04`、无 `J11` 与守恒。
   - 同号对照表见下方。
2. **S29D-R1-02 · 14 条挂起恢复完整断言**（`PublishResume`）：
   - 在原 `M02/L1,2`、`N03/L1,2`、`N04/L0,1` 基础上补齐两牌无懈支付子窗 **`C03/L1`**，共 **14 条**挂起恢复分支。
   - 每分支保存真实 `LastNullify` 与 `Child`，拒绝原始旧无懈号与错席后均执行 `CheckUnchanged`（比对牌区、序号、各席手牌/判定/体力、请求帧、预算、来源次数与三路随机流）；原号接受子窗后立即核监听摸 1 仅一次，再拒旧子窗号并执行 `CheckUnchanged`。
   - 核对 `C03/M02/N03` 从回合宿主席重问且不重复付款，`N04` 不重开询问；最终断言 `Paid == Layers`、`N03 == Layers`、`N04 == 1`、`J04`（奇数 0、偶数 1）、已付无懈恰离手入弃牌一次；画地同回合验摸牌→出牌（奇数）或摸牌→弃牌（偶数）；雷验传递不伤不弃（奇数）或炸 3 血且弃置（偶数）。
3. **S29D-R1-03 · 29D-06 相反结果连续改判**（`SequentialModify`）：
   - 改用 `FindHandBySuitRank` 精确锁定花色点数实体：画地原翻 `♠5` → 首改 `♥9`（安全不跳）→ 末改 `♣8`（非红跳出牌）；雷原翻 `♠5` → 首改 `♠6`（爆炸）→ 末改 `♥9`（安全传递）。
   - 两牌均核旧牌立即入弃牌、次位看到最新牌、**唯一 `J07`** 严格绑定最终牌 `SecondSwap` 与对应结果，以及画地同回合 `Draw → Discard`、雷 `Hp=4` 传给席 1 且非弃置。
4. **S29D-R1-04 · 同名雷自挂与同回合阶段校验**：
   - `DuplicateAndBadConfig` 新增席 0 持两张正式 `CARD_LIGHTNING`（`♠1`、`♥12`），先自挂再拒第二张自挂，`CheckUnchanged` 核原绑定、手牌、预算与三流不变。
   - 新增 `CheckSameTurnDrawToPlay` 严格锁定同一 `TurnNumber` 与 `TurnOwnerSeat` 逐步 `Judgment → Draw → Play`：`29D-03` 1 层抵消、`29D-05` 翻前取消、`29D-08` 双空无牌均切换为此断言。
   - `29D-05` 补无费取消拒绝后 `CheckUnchanged` 再用原请求支付取消；`29D-03` 翻后拒无懈后补 `CheckUnchanged`、确认保留原改判请求号并提交原请求收尾守恒。
5. **S29D-R1-05 · 行数口径修正与旧聚合两席计数**：
   - 全部行数改用 `StaticGuard.py` 精确编辑器末行口径（见上表）；`HKDelayedFlow.cpp` 实测 799 行（未改动，仍低于 800）。
   - [HeroKillS29DLegacyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29DLegacyTest.cpp) 场景 A 显式断言画地与雷各询问 2 席。

### `29B-01～11` 两牌同号对照表（`29D-13`）

| 编号 | `CARD_IMPRISON`（画地） | `CARD_LIGHTNING`（手捧雷） |
| --- | --- | --- |
| 29B-01 | `S29D.Reverify29B.ThreeLayerAndRedecide`（0～3 层、第三席支付） | 同左 |
| 29B-02 | `S29D.Reverify29B.SeatsDeathAndBudget`（席 5 挂席 6，跨 `6→0` 跳死席 1） | 同左（席 6 自挂，跨 `6→0` 跳死席 1） |
| 29B-03 | `ThreeLayerAndRedecide`（奇不翻同回合进出牌，偶恰翻一次同回合跳弃牌） | 同左（奇不翻传递不伤，偶恰翻一次炸 3 血） |
| 29B-04 | `ThreeLayerAndRedecide`（席 1 首弃次付，席 2 两付后空手跳过，`N02=3/5/6/7`） | 同左（`N02=3/6/8/11`，席 2 经自身回合摸牌仍持手牌） |
| 29B-05 | `S29D.Reverify29B.PublishResume`（`C03/L1`、`M02/L1,2`、`N03/L1,2`） | 同左 |
| 29B-06 | `S29D.Reverify29B.PublishResume`（`N04/L0,1` 不重问、核 `J04` 与终态） | 同左 |
| 29B-07 | `SeatsDeathAndBudget`（正式放席 1，`N02` 阵亡停问弃置无 `J04`） | 同左（席 1 正式自挂，`N02` 阵亡停问弃置无 `J04`） |
| 29B-08 | 不适用（`official_cards.json` `baseDistance=0`，限距由 29C 探囊承担） | 同左 |
| 29B-09 | `S29D.Delayed.DuplicateAndBadConfig`（禁用、空响应表） | 同左（空响应表、`RankMin` 错、`Damage` 错） |
| 29B-10 | `SeatsDeathAndBudget`（真实无懈跨挂起 `BudgetExceeded`） | 同左 |
| 29B-11 | `SeatsDeathAndBudget`（反制 `N02` 真人阵亡 `EnemyWin` 停问无 `J04/J11`） | 同左 |

### 第 2 轮 14 条挂起恢复轨迹（[Run_20270101_173208_149cca](../AutomationReports/Run_20270101_173208_149cca/index.json)）

- `CARD_IMPRISON` `C03/L1`：`top=34 parent=33 req=1 seat=2 used=5 res=0`（`lyr=1/0,cur=0,lr=1,w=0/1,cl=0,rec=33/1`）
- `CARD_IMPRISON` `M02/L1,L2`：`top=37 parent=36 req=3 seat=2 used=6 res=0`（`lyr=1/0,cur=0,lr=1,w=0/1,cl=0,rec=0/-1`）
- `CARD_IMPRISON` `N03/L1,L2`：`top=35 parent=31 req=1 seat=2 used=5 res=0`（`lyr=1/1,cur=0,lr=1,w=0/1,cl=0,rec=0/-1`）
- `CARD_IMPRISON` `N04/L0`：`top=35 parent=31 req=1 seat=2 used=4 res=0`（`lyr=0/0,cur=3,lr=-1,w=0/0,cl=1,dec=3`）
- `CARD_IMPRISON` `N04/L1`：`top=38 parent=31 req=1 seat=2 used=5 res=0`（`lyr=1/1,cur=3,lr=1,w=0/0,cl=1,dec=3`）
- `CARD_LIGHTNING` `C03/L1`：`top=113 parent=112 req=1 seat=2 used=5 res=0`（`lyr=1/0,cur=0,lr=1,w=0/1,cl=0,rec=112/1`）
- `CARD_LIGHTNING` `M02/L1,L2`：`top=116 parent=115 req=3 seat=2 used=6 res=0`（`lyr=1/0,cur=0,lr=1,w=0/1,cl=0,rec=0/-1`）
- `CARD_LIGHTNING` `N03/L1,L2`：`top=114 parent=109 req=1 seat=2 used=5 res=0`（`lyr=1/1,cur=0,lr=1,w=0/1,cl=0,rec=0/-1`）
- `CARD_LIGHTNING` `N04/L0`：`top=113 parent=109 req=1 seat=2 used=4 res=0`（`lyr=0/0,cur=3,lr=-1,w=0/2,cl=1,dec=3`）
- `CARD_LIGHTNING` `N04/L1`：`top=117 parent=109 req=1 seat=2 used=5 res=0`（`lyr=1/1,cur=3,lr=1,w=0/2,cl=1,dec=3`）

### 第 2 轮五项门禁

1. 中文注释与作用域：全部新增/改动文件全中文注释，生产代码零改动、零审查编号。
2. `Tools/Scripts/StaticGuard.bat` 退出 `0`：扫描 306 个手写文件，最长 990 行（`HeroKillS22CoverageTest.cpp`），`HKDelayedFlow.cpp` 799 行（`< 800`）。
   - `[静态红线] ERROR 0 / WARN 0 / INFO 17`
   - `[静态红线通过] 无阻断项。`
3. `Tools/Scripts/BuildEditor.bat` 退出 `0`：UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`），VS2022 `14.38.33145`，WinSDK `10.0.19041.0`，Win64 Development，仅增量重编测试模块，零错误零警告。
4. `Tools/Scripts/RunHeadlessTests.bat`：
   - 旧名前缀 `StartsWith:HeroKill.S29.` **4/4**（[Run_20270101_173139_c6eb0b](../AutomationReports/Run_20270101_173139_c6eb0b/index.json)）。
   - 定向 `StartsWith:HeroKill.S29D` **13/13**（[Run_20270101_173153_38285a](../AutomationReports/Run_20270101_173153_38285a/index.json)）。
   - 全量 **582/582**（[Run_20270101_173208_149cca](../AutomationReports/Run_20270101_173208_149cca/index.json)），零缺失、零警告、零失败、零未跑、零进行中，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。
5. `git diff --check`、`git diff --cached --check` 均退出 `0`；未跟踪仅 3 份 `HeroKillS29D*` 测试文件，无构建脏产物。

边界保持不变：限编辑器内核、正式定义与构造牌序，英雄和印仍留后步正式复验。送第 2 轮独立 L2 复审。

---

## 第 1 轮实施 · 2027-01-01

- 基线：`codex/architecture-eval`，提交 `51a1361`（Step 29C 第 2 轮独立 L2 `APPROVED`，已归档至[29C 归档](archive/2027-01-01_Step29C_基本牌与普通锦囊/INDEX.md)），基线测试 `567/567`。
- 依据：[29D 任务单](../PlanDocs/HK-CORE-005/Steps/29D.md) · [GUIDE](../PlanDocs/HK-CORE-005/GUIDE.md) · [TRACE](../PlanDocs/HK-CORE-005/TRACE.md) · [official_cards.json](../Content/GameData/Cards/official_cards.json)。
- 本步对象：正式延时锦囊 `CARD_IMPRISON`（画地为牢）与 `CARD_LIGHTNING`（手捧雷）的完整判定生命周期（自然回合进入判定阶段、翻前无懈、翻前取消留置、连续改判、雷伤边界、双空 `B112`、绕场传递防死循环、濒死救回取得致伤雷、雷伤终局阻断后续、以及两牌复跑 `29B-01～11` 适用行）。

### 开工锁定与现有入口缺口

| 现有入口 | 修前状态与缺口 | 本步最小修复 |
| --- | --- | --- |
| `HKBattleFlowStartup.cpp` `ResolveCardParameters` | 仅解析 `EFF_DELAY_JUDGMENT_SKIP_PLAY`，漏解析 `EFF_DELAY_JUDGMENT_LIGHTNING` | 补解析 `EFF_DELAY_JUDGMENT_LIGHTNING`（置 `bIsDelayedTrick = true`、`bIsDelayedThunder = true`），禁用配置同步生效 |
| `HKDelayedFlow.cpp` `TryPlaceDelayedTrick` | 仅拦截 `CARD_DEMO_DELAY_SKIP` 放置自身，未拦正式 `CARD_IMPRISON`/`CARD_HUADI`；未校验正式延时配置；官方 `CARD_LIGHTNING` 未按 `official_cards.json`（`minTargets=0,maxTargets=0`）限制仅自挂 | 新增 `IsOfficialDelayedTrick` 与 `ValidateOfficialDelayedTrickDefinition`；统一拦画地放自身；加载正式牌表时校验目标/响应白名单/判定参数并限正式雷自挂（兼容未加载正式牌表的旧 `S28A` 夹具） |
| `HKDelayedFlow.cpp` `StepDelayedSettleFrame`（无懈链） | ① 询问无懈期间若宿主非终局阵亡，死亡清理已移出判定牌，返回后仍继续 `CommitCardMove` 或 `BeginJudgmentInternal` 导致故障；② 正式延时推入 `NullifyChain` 时未锁 `AllowedNullifyCardIds`；③ `J11` 后未复查 `Outcome != InProgress` 并重取 `Ctx` | ① `bWaitingNullify` 返回后先查 `!IsSeatAlive(Ctx->OwnerSeat)`，阵亡直接记已处理并安全结清 `J10` 退出；② 加载正式牌表时锁 `NCtx.AllowedNullifyCardIds = CatalogCard->ResponseCardIds`（唯一 `CARD_NULLIFY`）；③ `J11` 后补齐终局检查与 `Ctx` 重取 |
| `HKBattleFlowTurns.cpp` / `HKJudgmentFlow.cpp` / `HKDamageResolve.cpp` | 已支持默认无开关自然进入判定阶段、`CancelledBeforeFlip` 留置、`JudgeModifyCard` 旧牌立弃并看最新牌、`NoCardB112` 不问改判、无源雷伤（有 `H09` 无 `H08`）与 `ClaimSettlementBaseCard` 绑雷实体 | 直接通过正式四表与自然回合推进全量验证 |

### 改动文件与校验摘要

1. [HKBattleFlowStartup.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp)（417 行，SHA256 `0D2B990E7F4B71EF6EEB5D32001CAE72515BE9C6565414B8F5E978749C0DF921`）
2. [HKDelayedFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp)（787 行，SHA256 `136E571D2A8B7C21D0C95EB26F1034E3A2D2D2AAD5DCE8377F3A35B434495519`）
3. 新增 [HeroKillS29DLegacyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29DLegacyTest.cpp)（235 行，SHA256 `1247040CA87D46B8C2A2C965D4E965086133A58F066D13C1B481C949CACAEE6A`）
4. 新增 [HeroKillS29DDelayedTest.cpp](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp)（858 行，SHA256 `F84B59A9409E2F09F98C5169C071FC3A19AEDBB867A3D6AD4D1464FD40ACAE34`）
5. 新增 [HeroKillS29DReverifyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29DReverifyTest.cpp)（412 行，SHA256 `071545CEF384A03CE22E1A3ADABC44227860DAF1A177C2A00B50B914827B11EF`）


### 两个旧原名恢复（对照 `0ea266e`）

- `HeroKill.S29.DelayedTricks.ImprisonAndLightning`（[HeroKillS29DLegacyTest.cpp#L118](../Source/HeroKillTests/Private/HeroKillS29DLegacyTest.cpp#L118)）：无开关自然回合。局 A 验画地禁自放、同名禁重、非红桃跳过出牌、雷黑桃 5 炸 3 点无来源伤且弃置；局 B 验双雷无合法接收者留回原席停判防死循环与守恒。
- `HeroKill.S29.Lightning.DefaultJudgmentAndNullify`（[HeroKillS29DLegacyTest.cpp#L186](../Source/HeroKillTests/Private/HeroKillS29DLegacyTest.cpp#L186)）：种子 `29211` 两席默认路径挂雷、自然进入判定阶段产生 `NullifyRespond` 问两席放弃、翻黑桃 5 扣 3 血与守恒。

### 29D 验收矩阵逐行自测（13/13）

| 编号 | 用例全名 | 关键断言与结果 |
| --- | --- | --- |
| 29D-01 | `HeroKill.S29D.Delayed.DuplicateAndBadConfig` | 正式画地禁自放、官方雷禁放他人、转化杀为画地后再放原生画地按生效名拒绝（`CheckUnchanged` 零副作用）；4 例坏配置写前拒绝 |
| 29D-02 | `HeroKill.S29D.Delayed.LifoAndSuspend` | 先放雷再放画地，自然进入判定后按 LIFO 先问画地再判雷，首张挂起不漏第二张，`J09/J10` 各 2 次，守恒 |
| 29D-03 | `HeroKill.S29D.Delayed.NullifyLayersAndWindow` | 画地/雷各自 1 层抵消（画地弃不跳、雷直接传递不伤）、2 层继续结算；窗外无懈与翻后改判窗内普通无懈均写前拒绝零副作用 |
| 29D-04 | `HeroKill.S29D.Delayed.ImprisonOutcomes` | 画地翻红桃正常进入出牌阶段并可出杀；翻非红桃跳过出牌直达弃牌，摸牌与结束阶段均不误跳 |
| 29D-05 | `HeroKill.S29D.Delayed.BeforeFlipCancel` | 受限 `bHasBeforeJudgeCancel`（正式天香留 `31D`）：不付费用拒绝，付 1 手牌取消后原位留置、无 `J04/J11`、不伤害不跳出牌，下轮自然重判生效 |
| 29D-06 | `HeroKill.S29D.Delayed.SequentialModify` | 受限双席 `bHasJudgeModify`（正式变法留 `32F`）：首位改判旧牌立弃，次位看到最新牌再改，前改判牌立弃，仅最终牌求值 |
| 29D-07 | `HeroKill.S29D.Delayed.LightningBoundaries` | 黑桃 2、9 各爆 3 点无来源伤（有 `H09` 且 `bExplicitSourceless/ActorSeat=INDEX_NONE`，无 `H08`）并弃置；黑桃 1、10 安全传递记 `J11` |
| 29D-08 | `HeroKill.S29D.Delayed.NoCardB112` | 双空无牌不问改判（即使席位有改判能力），记 `JudgmentNoCardB112`；画地弃置不跳出牌，雷尝试传递不伤 |
| 29D-09 | `HeroKill.S29D.Delayed.PassSkipsAndNoLoop` | 5 席环传雷跳过死亡席 1、已有雷席 2、免疫席 3（受限标记留 `32D/32F/32G`），直达席 4 记 `J11(0→4)` |
| 29D-10 | `HeroKill.S29D.Delayed.PassSkipsAndNoLoop` | 无人接收且自身合法则留回不循环（`ThunderStayedSelfNoLoop`）；自身亦免疫则弃置不循环，均守恒 |
| 29D-11 | `HeroKill.S29D.Delayed.RescueClaimAndTerminal` | 2 血非真人Ally受 3 点雷伤至 -1，交 2 张正式药经 0 回 1；受限 `H09 ClaimSettlementBaseCard`（正式集权留 `32F`）取得致伤雷入席 1 手牌，不二次弃置，弃牌堆恰为 2 桃 + 1 独立判定牌 |
| 29D-12 | `HeroKill.S29D.Delayed.RescueClaimAndTerminal` | 3 血真人底层预置画地、顶层正式放雷，雷先炸死真人立即 `EnemyWin`，无残留请求、未开取得或画地 `J09`（仅 `J09=1`） |
| 29D-13 | `ThreeLayerAndRedecide`、`SeatsDeathAndBudget`、`PublishResume` | 两牌复跑 `29B-01～11` 适用行：0～3 层反制与跨层改答（画地 `N02=3/5/6/7` 第 3 层席 2 空手跳过，雷 `N02=3/6/8/11` 因席 2 经自身回合摸牌仍持手牌）、七席跨零跳死席 1、非终局宿主 `N02` 死亡停问不故障不翻牌、预算超限封口不付无懈、`M02/N03/N04` 共 12 条挂起恢复全过 |

### 29D-13 挂起恢复轨迹（[全量报告 Run_20270101_172037_8dbdc5](../AutomationReports/Run_20270101_172037_8dbdc5/index.json)）

- `CARD_IMPRISON` `M02/L1,L2`：`top=35 parent=34 req=2 seat=2 used=5 res=0`（`lyr=1/0,cur=0,lr=1,w=0/1,cl=0,rec=34/1`）
- `CARD_IMPRISON` `N03/L1,L2`：`top=35 parent=31 req=1 seat=2 used=5 res=0`（`lyr=1/1,cur=0,lr=1,w=0/1,cl=0,rec=0/-1`）
- `CARD_IMPRISON` `N04/L0`：`top=35 parent=31 req=1 seat=2 used=4 res=0`（`lyr=0/0,cur=3,lr=-1,w=0/0,cl=1,dec=3`）
- `CARD_IMPRISON` `N04/L1`：`top=38 parent=31 req=1 seat=2 used=5 res=0`（`lyr=1/1,cur=3,lr=1,w=0/0,cl=1,dec=3`）
- `CARD_LIGHTNING` `M02/L1,L2`：`top=114 parent=113 req=2 seat=2 used=5 res=0`（`lyr=1/0,cur=0,lr=1,w=0/1,cl=0,rec=113/1`）
- `CARD_LIGHTNING` `N03/L1,L2`：`top=114 parent=109 req=1 seat=2 used=5 res=0`（`lyr=1/1,cur=0,lr=1,w=0/1,cl=0,rec=0/-1`）
- `CARD_LIGHTNING` `N04/L0`：`top=113 parent=109 req=1 seat=2 used=4 res=0`（`lyr=0/0,cur=3,lr=-1,w=0/2,cl=1,dec=3`）
- `CARD_LIGHTNING` `N04/L1`：`top=117 parent=109 req=1 seat=2 used=5 res=0`（`lyr=1/1,cur=3,lr=1,w=0/2,cl=1,dec=3`）

### 五项门禁

1. 中文注释与作用域：全部新增/改动文件全中文注释，生产代码零审查编号。
2. `Tools/Scripts/StaticGuard.bat` 退出 `0`：扫描 306 个手写文件，最长 990 行，`HKBattleFlowStartup.cpp` 417 行，`HKDelayedFlow.cpp` 787 行（严格 `< 800`）。
   - `[静态红线] ERROR 0 / WARN 0 / INFO 16`
   - `[静态红线通过] 无阻断项。`
3. `Tools/Scripts/BuildEditor.bat` 退出 `0`：UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`），VS2022 `14.38.33145`，WinSDK `10.0.19041.0`，Win64 Development，零错误零警告。
4. `Tools/Scripts/RunHeadlessTests.bat`：
   - 旧名前缀 `StartsWith:HeroKill.S29.` **4/4**（[Run_20270101_172007_8ba946](../AutomationReports/Run_20270101_172007_8ba946/index.json)），含 `DelayedTricks.ImprisonAndLightning` 与 `Lightning.DefaultJudgmentAndNullify`。
   - 定向 `StartsWith:HeroKill.S29D` **13/13**（[Run_20270101_172022_11d2ca](../AutomationReports/Run_20270101_172022_11d2ca/index.json)）。
   - 全量 **582/582**（[Run_20270101_172037_8dbdc5](../AutomationReports/Run_20270101_172037_8dbdc5/index.json)），相对 Step 29C 基线 `567` 精确新增 `15` 项（2 旧原名 + 13 `S29D`），零缺失、零警告、零失败、零未跑、零进行中，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。
5. `git diff --check`、`git diff --cached --check` 均退出 `0`；未跟踪仅 3 份 `HeroKillS29D*` 测试文件，无构建脏产物。

### 未验证边界

- 限编辑器内核、正式牌子集与受控牌序；翻前取消（`bHasBeforeJudgeCancel`）留 `31D` 正式天香复验；改判（`bHasJudgeModify`）与致伤雷取得（`H09 ClaimSettlementBaseCard`）留 `32F` 正式变法/集权复验；免疫雷（`bImmuneToThunder`）留 `32D/32F/32G` 正式睿德/洞察/红妆复验。
- 群体锦囊留 `29E`，决斗/借刀留 `29G`，装备与武器留 `29H～K`，转化仿用留 `29L`。现行延期项见 [DEFERRED.md](DEFERRED.md)。送独立 L2 审核。
