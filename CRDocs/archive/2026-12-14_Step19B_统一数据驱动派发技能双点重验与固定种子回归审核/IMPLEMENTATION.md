# 执行者实施与自测记录（IMPLEMENTATION）

> 本文件仅保留当前任务最近 3 轮执行记录、验证证据和未验证边界，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 2 轮整改实施记录 · Step 19B 逐项核销 S19B-R1-01 至 05（2026-12-14）

- **对应任务**：`Plan.md` Step 19B 第 2 轮整改（按 [`REVIEW.md`](REVIEW.md#step-19b-第-1-轮独立审核) 逐项整改 `S19B-R1-01` 至 `S19B-R1-05`；活动区当前保留第 1～2 轮，未超 3 轮保留上限）
- **Review Tier**：`L2`（中等级）

### 按问题编号逐项整改清单

1. **`S19B-R1-01`（P1，收口旧公开出牌写入口）**：
   - 将 [`HeroKillStrikePlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillStrikePlay.h) 的 `TryBegin`、[`HeroKillTrickPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillTrickPlay.h) 的 `TryBegin`、[`HeroKillEquipmentPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillEquipmentPlay.h) 的 `TryReplace`（保留只读查询 `GetDistance` 公开）、[`HeroKillDelayedPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillDelayedPlay.h) 的 `TryPlace` 与 [`HeroKillVitality.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillVitality.h) 的 `TryUseRecoverCard` 全部收口至 `private:`，仅授权 `friend class FHeroKillCardPlayDispatcher` 与受控测试夹具 `friend class FHeroKillBattleTestAccessor`。
   - 在 [`HeroKillBattleTestAccessor.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattleTestAccessor.h) / [`HeroKillBattleTestAccessor.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattleTestAccessor.cpp) 补充 `TryBeginStrikeForTest`、`TryBeginTrickForTest`、`TryReplaceEquipmentForTest`、`TryPlaceDelayedForTest`、`TryUseRecoverCardForTest`，并将既有低层单测（`S12 / S13 / S14 / S15 / S19A` 共 7 个测试文件）迁移至测试夹具入口，保持原回归语义 100% 不变。
   - 在 [`HeroKillS19BDispatcherTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp) 新增 `HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases`，复验闪（`CARD_DEMO_DODGE`）经 `TryPlayCard` 与 `TryCommitPlayIntent` 均被拒绝且零变更、禁用定义与缺失定义零变更拒绝。
2. **`S19B-R1-02`（P1，濒死救援消费局内 `Heal`）**：
   - 在 [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [`HeroKillBattle.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp) 新增 `TryResolveRescueHealAmount`，从局内深拷贝 `CardsById` 统一解析并校验救援牌 `EFF_HEAL_HP` 的 `Heal` 参数（未显式配置时默认为 `1`，显式配置必须为正整数）。
   - 在 [`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp) 的 `ValidateDecision(DyingRescue)` 提交前预检调用 `TryResolveRescueHealAmount`，非法 `Heal` 在关闭请求和移牌前零变更拒绝；在 [`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp) 的 `ContinueAfterResponse` 使用 `int64` 累加 `HealAmount` 并按 `MaxHp` 封顶回复。
   - 在 `HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases` 覆盖 `Heal=2` 回 2 点、`Heal=5` 按 `MaxHp=3` 封顶、非法 `Heal=0` 预检零变更拒绝（请求保持打开、手牌与体力不变）、以及 `-1 → 0 → 3` 多次救援后父事件恰好恢复一次（`PostDamageDispatchCount == 1`）。
3. **`S19B-R1-03`（P1，技能费用合计防溢出、自带来源绑定与完整双点零消耗回归）**：
   - 在 [`HeroKillSkillJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp) 增加 `int64(CardCount) + int64(DiscardCount) <= MAX_int32` 校验，整批拒载溢出配置并保留旧快照。
   - 在 [`HeroKillSkillRegistry.cpp`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp) 将实时费用合计改为 `int64 TotalNeededCards = static_cast<int64>(Def->Cost.CardCount) + static_cast<int64>(Def->Cost.DiscardCount)` 并增加负数费用防御性拦截；同时补齐 `IsSourceAnchoredAndPresent` 对 `EHeroKillSkillInstanceSource::Innate` 的 `Owner.Hero.InnateSkillIds.Contains(Instance.DefId)` 实时绑定校验（主印后续阶段接入时同步走实时绑定校验）。
   - 更新 [`HeroKillS19BSkillAndPanelTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp)：新增 JSON 费用合计 32 位溢出负例、运行时 `CardCount=MAX_int32, DiscardCount=1` 在出队与确认双点均拒绝且零消耗、未绑定自带来源拒绝、全七大牌区内容与顺序 + 计次 + 技能随机流完整快照对比，以及完全分离的整局上限、回合上限、禁用、颜色费用、装备来源、持有者死亡六类“先过出队→只改单一条件→确认精准跳过”场景。
4. **`S19B-R1-04`（P1，压测挂起插牌探针、第 500 步终态判定、完整快照与 30 种子逐一复跑）**：
   - 更新 [`HeroKillS19BFuzzTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp)（944 行）：
     - 挂起中插牌探针改用行动方手牌中原本可主动打出的牌调用 `FHeroKillCardPlayDispatcher::TryPlayCard`，并断言拒绝原因含 `"待响应请求"`，才计入 `PendingPlay`；
     - 将故障、预算、守恒、装备与正常终局判定统一收口为每步动作后执行的 `EvaluatePostActionState`，覆盖恰在第 500 步到达终局并追加终局后探针的场景；
     - 扩展 `FBattleInvariantSnapshot` 覆盖全部七大牌区完整实体序列（含顺序）、完整事件帧栈、挂起请求全字段（含脱敏候选）、双方持续状态、回合/限次计数、输入历史与三路随机流；
     - 扩展 `CheckEquipmentConsistency` 核对 `BaseDistance`、`AttackRange`、`OffensiveModifier` 与 `DefensiveModifier`；
     - 逐一复跑全部 30 个固定种子（`Replay30=30/30`）比对结局类别、终局枚举、步数与带实际参数的动作序列，报告同时输出四分列总数（含总 `TruncatedByStepCap`）与 A/B 组截断明细。
5. **`S19B-R1-05`（P2，真实暗手牌失效令牌与选牌边界常规回归）**：
   - 在 `HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases` 接入常规回归：覆盖打开 `SelectTargetCard` 后移走首张暗手牌让第二张牌顶位，旧盲选令牌被拒且请求、序号、手牌、弃牌与输入历史 100% 零变更，另一枚有效令牌可继续完成弃置；同步覆盖错误响应座位、公开装备候选离区失效与 `Count != 1` 拒绝。

### 第 2 轮实测验证证据

1. **UE 5.4.3 Editor 实际编译门禁**：
   - 命令：`cmd /c Tools\Scripts\BuildEditor.bat`（解析引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / Windows SDK 10.0.19041.0）。
   - 实际触发 35/35 动作全量编译与链接，修正测试英雄构造参数顺序后二次增量编译 4/4 通过，退出码均为 `0`，零错误、零警告。
2. **连续两次独立无头全量回归与 30 局固定种子压测**：
   - 命令：`cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19B_R2_Run1` 与 `cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19B_R2_Run2`。
   - 两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=71, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`（既有 65 项全在 + Step 19B 6 项，两次发现用例集与顺序完全一致）。[第 2 轮第一次报告](../../../AutomationReports/S19B_R2_Run1/index.json) · [第 2 轮第二次报告](../../../AutomationReports/S19B_R2_Run2/index.json)
   - `HeroKill.S19B.Fuzz.RandomActionsInvariant` 两次独立运行汇总逐字一致：`NormalOutcome=28, TruncatedByStepCap=2 (GroupATruncated=0, GroupBTruncated=2), BudgetExceeded=0, DeadlockOrFault=0 | Replay30=30/30 | Probes(Legal=5142, StaleSeq=84, WrongSeat=2078, PendingPlay=56, PostOutcome=28)`。
   - 三份 `Config/*.ini` 运行前后 SHA-256 保持不变：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **五项硬门禁与 Git 洁净检查**：
   - 物理行数：`Source/` 与 `Tools/` 全部 119 个手写源码文件（含 HTML；不含 HTML 为 118 个）均低于 1000 行预警线与 1500 行硬上限（最长为 `HeroKillS19ARegressionTest.cpp` 992 行，次长为 `HeroKillS19BFuzzTest.cpp` 944 行）。
   - 全中文注释：全部新增与修改手写文件注释均使用中文。
   - Git 差异门禁：`Tools\Scripts\GitDiffCheck.bat`、`git diff --check` 与 `git diff --cached --check` 均返回 `0`，无构建脏产物纳入跟踪，本步未自行写入 `APPROVED`。

### 未验证边界

- 演示数据中暂未包含正式无懈可击卡牌，`TrySubmitResponse(Nullify)` 由测试定义覆盖。
- 触发型武器（`CARD_DEMO_EQUIP_WEAPON_TRIGGER`）的技能触发结算归 **Step 22**；主动取消扣费、锁定技、可选概率技确认与真实扣费计次归 **Step 20**；主印实时绑定随主印系统在后续阶段接入；正式 V1 内容覆盖率归 **Step 34**；发布包实机验收归 **Step 35**。

---

## 第 1 轮实施记录 · Step 19B 数据驱动派发、加载器拆分、技能双点重验与 30 局压测（2026-12-14）

- **对应任务**：`Plan.md` Step 19B（按 [`PlanDocs/HK-CORE-002/PROPOSAL.md`](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L90-L139) §3 实施；Step 19A 已获第 5 轮 `L2 APPROVED` 并独立提交为 `6bd1017`，活动记录已归档至 [`archive/2026-12-14_Step19A_第3至5轮整改与终审通过审核/INDEX.md`](../2026-12-14_Step19A_第3至5轮整改与终审通过审核/INDEX.md)）
- **Review Tier**：`L2`（中等级）

### 逐项实施清单

1. **§3.1 统一数据驱动派发层、脱敏选牌（`SelectTargetCard`）与统一救援集合**：
   - 新增 [`HeroKillCardPlayDispatcher.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillCardPlayDispatcher.h)（50 行）与 [`HeroKillCardPlayDispatcher.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp)（663 行）：实现 `FHeroKillCardPlayDispatcher::TryPlayCard(Battle, Seat, EntityCardId, TargetSeats, OutError)`，按局内深拷贝 `CardsById` 统一派发 10 种既有演示牌及带抵消白名单的测试锦囊定义，根事件 `EventId` 与结算区归属 `SettlementEventId` 共用同一编号，濒死沿用 19A 共用可救援牌集合。
   - [`HeroKillEventTypes.h`](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h) / [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：新增脱敏候选结构体 `FHeroKillSelectCandidate` 与内部续体 `FHeroKillSelectTargetContinuation`；暗手牌仅公开不透明盲选令牌 `HandOpaqueToken`（`PublicEntityCardId = 0`，严禁泄露 `CardId / Suit / Rank`），并在请求打开时内部锁定 `HandTokenToEntityId` 映射；明牌装备/判定区公开 `PublicEntityCardId`。`ValidateDecision` 严格复验目标座位、合法区域、令牌与实体在位（预检拒绝零变更）；`FHeroKillBattle::TryCommitPlayIntent` 统一收口调用 `FHeroKillCardPlayDispatcher::TryPlayCard`。
2. **§3.2 加载器按职责拆分、强类型技能解析与真实双点独立重验**：
   - 将原 977 行的 [`HeroKillGameDataLoader.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp) 按单一职责拆分为 6 个独立单元，全部远低于 1000 行预警线：[`HeroKillGameDataReader.h`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataReader.h)（128 行）、[`HeroKillGameDataReader.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataReader.cpp)（408 行）、[`HeroKillRulesJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillRulesJson.cpp)（79 行）、[`HeroKillCardsJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillCardsJson.cpp)（194 行，同步校验 `EFF_DISCARD_TARGET_CARD / EFF_TRANSFER_TARGET_CARD` 的 `Count == 1`）、[`HeroKillDecksJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillDecksJson.cpp)（177 行）与精简协调器 `HeroKillGameDataLoader.cpp`（120 行）。
   - [`HeroKillSkillDefinition.h`](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillDefinition.h) / [`HeroKillSkillJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp)：新增强类型 `FHeroKillSkillCost`（`CardCount >= 0`、`DiscardCount >= 0`、可选 `RequiredColor` 仅允许 `Red / Black`）与 `TArray<FHeroKillEffectSpec> Effects`；`cost` 与 `effects.params` 统一改用 `TryGetObjectField` 强类型解析，非法值整批拒载并保留旧快照。`FHeroKillBattleStartRequest` 与 `FHeroKillBattle` 新增 `SkillsById` 开局深拷贝。
   - [`HeroKillSkillRegistry.h`](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h) / [`HeroKillSkillRegistry.cpp`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp)：为 `FHeroKillSkillInstance` 绑定真实来源锚点（`BoundEntityCardId` / `BoundStatusId`）与实例已用次数（含测试夹具 `TestOnly_SetUsageCount`）；删除 `FHeroKillSkillSkip` 中恒为 `false` 的 `bCharged / bCounted / bRolled` 字段并同步更新 [`HeroKillS19SkillRegistryTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp)；实现基于 `FHeroKillSkillRecheckContext` 的实时双点重验（`COND_OWNER_ALIVE`、`COND_SOURCE_PRESENT`、`COND_TARGET_LEGAL`、缺目标上下文报错 `"缺少目标上下文"`、颜色手牌费用门槛与零值/缺省不限契约）。
3. **§3.3 30 局固定种子无头随机压测与构建面板本机 `Host` 校验**：
   - [`Tools/Scripts/BuildPanelServer.py`](../../../Tools/Scripts/BuildPanelServer.py)：在 `GET` 与 `POST` 入口增加 `is_allowed_host()` 校验，仅放行带实际绑定端口的 `127.0.0.1:<port>` 与 `localhost:<port>`，其余伪造 `Host` 或错误端口一律返回 `403`。

### 新增自动化回归用例（新增 5 项，全量累计 70 项）

- [`HeroKillS19BDispatcherTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp)（429 行）：
  1. `HeroKill.S19B.Dispatcher.AllTenDemoCardsAndNullify`：验证 10 种演示牌统一派发、暗手牌盲选脱敏与失效候选零变更、濒死统一救援、顺牵转移保实体 ID 及测试定义无懈抵消（显式标注当前演示数据无无懈可击牌，以测试定义覆盖）。
  2. `HeroKill.S19B.Dispatcher.DataDrivenParamConsumption`：动态修改 `Damage(1->2)`、`DrawCount(2->3)` 及跨命中边界 `AttackRange(1->2)`（配合防守方防御马使距离升至 2），验证结算同步变化。
- [`HeroKillS19BSkillAndPanelTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp)（315 行）：
  3. `HeroKill.S19B.Skill.StronglyTypedJsonAndRealtimeTwoPointRecheck`：验证非对象 `cost`、负数、非法颜色、非法参数类型整批拒载且旧快照完好；验证先通过出队重验、后因移牌/死亡/禁用/颜色不足/回合与整局上限耗尽在确认重验跳过，另验缺目标上下文、零值/缺省不限与每次重验前/后零消耗快照。
  4. `HeroKill.S19B.Tools.BuildPanelLocalHostGuard`：起真实回环服务验证 `127.0.0.1:<port>` / `localhost:<port>` 返回 `200`，伪造 `Host` 与错误端口 `POST` 返回 `403`。
- [`HeroKillS19BFuzzTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp)（681 行）：
  5. `HeroKill.S19B.Fuzz.RandomActionsInvariant`：按定稿公式派生 30 个互异固定种子（A 组前 20 局 `MaxRounds=12`，B 组后 10 局默认 `MaxRounds=200`，每局 500 步上限），70% 合法推进 + 30% 非法探针 + 终局后探针，全程核验牌区守恒、零变更探针、挂起可推进、终局锁定、装备一致与同种子复跑一致性。

### 第 1 轮实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`cmd /c Tools\Scripts\BuildEditor.bat`（解析引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / Windows SDK 10.0.19041.0）。
   - 编译与终版增量构建退出码均为 `0`，日志零错误、零警告。
2. **连续两次独立无头全量回归与 30 局固定种子压测**：
   - 命令：`cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19B_R1_Run1` 与 `cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19B_R1_Run2`。
   - 两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=70, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`（既有 65 项全在 + 新增 5 项 `HeroKill.S19B.*`，用例集与顺序逐项一致）。[第 1 轮第一次报告](../../../AutomationReports/S19B_R1_Run1/index.json) · [第 1 轮第二次报告](../../../AutomationReports/S19B_R1_Run2/index.json)
   - `HeroKill.S19B.Fuzz.RandomActionsInvariant` 实测四分列统计：`NormalOutcome=28`、`GroupATruncated=0`（A 组 20 局全部正常终局）、`GroupBTruncated=2`、`BudgetExceeded=0`、`DeadlockOrFault=0`；必测探针覆盖：`Legal=5152`、`StaleSeq=79`、`WrongSeat=2077`、`PendingPlay=71`、`PostOutcome=28`（全部 `> 0`）。
   - 三份 `Config/*.ini` 运行前后 SHA-256 保持不变：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **五项硬门禁与 Git 洁净检查**：
   - 物理行数：`Source/` 与 `Tools/` 全部 118 个手写源码文件均低于 1000 行预警线与 1500 行硬上限（最长为 `HeroKillS19ARegressionTest.cpp` 992 行；加载器拆分后各单元为 79～408 行）。
   - 全中文注释：全部新增与修改手写文件注释均使用中文。
   - Git 差异门禁：`Tools\Scripts\GitDiffCheck.bat`、`git diff --check` 与 `git diff --cached --check` 均返回 `0`，无构建脏产物纳入跟踪，本步未自行写入 `APPROVED`。

### 未验证边界

- 演示数据中暂未包含正式无懈可击卡牌，`TrySubmitResponse(Nullify)` 由测试定义覆盖。
- 触发型武器（`CARD_DEMO_EQUIP_WEAPON_TRIGGER`）的技能触发结算归 **Step 22**；主动取消扣费、锁定技、可选概率技确认与真实扣费计次归 **Step 20**；正式 V1 内容覆盖率归 **Step 34**；发布包实机验收归 **Step 35**。
