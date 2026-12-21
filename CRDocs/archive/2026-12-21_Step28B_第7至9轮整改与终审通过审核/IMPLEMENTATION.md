# Step 28B 实施与自测记录（IMPLEMENTATION）

> 基线提交 `d18f28d`（Step 28A）。本步 Review Tier 为 `L2`。执行者不得自行批准。

## 第 9 轮整改送审（2026-12-21｜Review Tier `L2`）

第 6 轮记录已归档至 [`archive/2026-12-21_Step28B_第6轮整改与独立复审审核/`](../2026-12-21_Step28B_第6轮整改与独立复审审核/INDEX.md)。

### 一、按剩余 S28B-R1-08 的整改（攻防与决斗响应来源预检及结算分类统一）

| 问题 | 整改 | 固化反例与验收 |
| --- | --- | --- |
| S28B-R1-08 | 1. **统一预检确认分类**：将 `FHeroKillBattle::ValidateDecision` 扩展为只读输出 `OutConfirmedUsageMode`，`TrySubmitResponse` 在预检通过后把 `Normalized.UsageMode` 写为预检确认值，供结算续体直接消费。<br>2. **零底牌防具前置模式校验**：`HeroKillDecisionPrecheck.cpp` 在 `StrikeDefend`（`Defend`）入口先拦截非 `Native`/`Respond`/`Convert` 模式（拒绝 `Cost`/`Imitate`），并在 `Bases.Num() == 0` 的防具分支额外拒绝 `Convert`，仅保留合法绑定防具来源并确认分类为 `Respond`。<br>3. **原生有牌防御与决斗原生出杀拒绝冲突来源**：`StrikeDefend` 与 `DuelRespond`（`PlayStrike`）的原生有牌分支统一拒绝 `SourceInstanceId != 0ULL`（零副作用），转化分支继续严格校验转化来源与底牌并确认分类为 `Convert`，原生分支确认分类为 `Respond`。<br>4. **结算仅消费预检确认分类**：`HeroKillStrikePlay::ContinueAfterResponse` 与 `HeroKillTrickPlay::ContinueAfterDuelResponse` 删除按 `SourceInstanceId` 效果二次重推 `LastUsageMode` 的旧逻辑，直接写入 `Response.UsageMode`。 | `HeroKill.S28B.ReviewR8.ArmorModeGuardAndNativeSourceClassification`：固化第 8 轮三个新增反例：<br>1) 零底牌绑定防具提交 `Cost`/`Imitate`/`Convert` 均零副作用拒绝，原序号、手牌/弃牌堆/装备区、观察态及防具机会不变，同序号合法 `Native` 重试成功且分类为 `Respond`；<br>2) 原生 `CARD_DODGE` 携带 `SKILL_R8_DRAWCONV` 拒绝且零副作用，同序号清零来源重试成功并分类为 `Respond`，同时保留 `SKILL_R8_DODGECONV` 真转化防御（分类 `Convert`）；<br>3) 决斗先拒 `SKILL_R8_DRAWCONV` 转化，再拒 `Native` + `SKILL_R8_DRAWCONV` 原生杀（零副作用），同序号清零来源重试成功并分类为 `Respond`，同时保留 `SKILL_R8_SPEAR` 双底牌转化响应（分类 `Convert`）。 |

改动文件清单：
- `Source/HeroKillCore/Public/Battle/HeroKillBattle.h`
- `Source/HeroKillCore/Private/Events/HeroKillDecisionPrecheck.cpp`
- `Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp`
- `Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp`
- `Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp`
- `Source/HeroKillTests/Private/HeroKillS28BRound8FixesTest.cpp`（新增）

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 210 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 38`。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0，未见编译警告。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33130，WinSDK 10.0.19041.0。 |
| 无头回归 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0。报告 [`AutomationReports/Run_20261221_194344_b750d5/index.json`](../../../AutomationReports/Run_20261221_194344_b750d5/index.json)：发现 174、成功 174、失败 0、未跑 0。含 20 项 `HeroKill.S28B.*`、既有 S24/S25/S28/S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。 |
| Git 检查 | 工作区与缓存区 `git diff --check` 退出 0。未执行提交或推送；未跟踪外部文件 `HeroKill_Bundle.md`、`Tools/pack_project.py` 不纳入本步。 |

### 三、验证边界

- 限本机 Windows Editor 无头与纯内存隔离夹具。未验 UI、正式 106 牌/39 英雄或发布包。
- 正式装备与完整英雄技能仍留给 Step 29。
- 执行者未自行批准。交接第 9 轮 `L2` 独立复审，暂不进入 Step 29。

## 第 8 轮整改送审（2026-12-21｜Review Tier `L2`）

第 5 轮记录已归档至 [`archive/2026-12-21_Step28B_第5轮整改与独立复审审核/`](../2026-12-21_Step28B_第5轮整改与独立复审审核/INDEX.md)。

### 一、按剩余 S28B-R1-08 的整改（Core 来源核实与全主动牌结清记录收口）

| 问题 | 整改 | 固化反例与验收 |
| --- | --- | --- |
| S28B-R1-08 | 1. **无懈与响应来源由 Core 核实与收紧**：`HeroKillDecisionPrecheck.cpp` 在 `TrickNullify` 支付前无条件拒绝 `SourceInstanceId != 0ULL` 及无来源伪造的 `Convert`/`Imitate`/`Cost` 标签（零副作用），并在 `StrikeDefend` 与 `DuelRespond` 对称拒绝非法 `Imitate`/`Cost` 模式；`HeroKillTrickPlay.cpp` 与 `HeroKillDelayedPlay.cpp` 的无懈妙计触发均由 Core 直接传入 `EHeroKillUsageMode::Native`。<br>2. **全主动牌结清更新最近记录，禁止回溯旧锦囊**：在 `FHeroKillStrikeContinuation` 增加 `EffectiveCardId`；`HeroKillStrikePlay::FinishAttackCards`（非嵌套主动杀，含转化杀）、`HeroKillVitality::TryUseRecoverCard`（主动用药）、`HeroKillCardPlayDispatcher::ContinueAfterSelectResponse`（过拆/顺牵）、`HeroKillCardPlayDispatcher::TryPlayCard`（`EFF_IMMEDIATE_JUDGMENT_DRAW` 即时判定牌）与 `HeroKillDelayedPlay::TryPlace`（出牌阶段主动放置延时锦囊）结清后统一调用 `RecordSettledActivePlay` 更新最近记录（嵌套响应与回合内传递不覆盖）。<br>3. **原生非延时锦囊妙计全线补齐与观察态零污染**：`HeroKillCardPlayDispatcher.cpp`（过拆/顺牵、即时判定牌）与 `HeroKillTrickModes.cpp`（决斗 `TryBeginDuel`、借刀 `TryBeginBorrowKnife`、五谷 `TryBeginHarvestPool`，并显式赋值 `EffectiveCardId`/`UsageMode`/`bRecordActivePlayOnFinish`）锁牌压帧后统一设置 `Battle.S28B.LastUsageMode = Native` 并调用 `TriggerMiaojiForTrickUsage`；`HeroKillVirtualCardConvert.cpp` 将 `Battle.S28B` 观察态写操作移至概率预检与移牌成功之后。<br>4. **仿用目标约束前置校验**：`HeroKillSkillExecutor.cpp` 在仿用扣费与扣次前补齐 `MaxTargets == 0` 禁传他席、`MinTargets > 0` 必选目标及他席合法存活校验，并对暂不支持仿用的最近牌零副作用拒绝。 | `HeroKill.S28B.ReviewR7.NullifySourceGuardAndNonTrickActiveRecord`（反例 1 无来源 `Convert` 无懈支付前零副作用拒绝且原序号合法原生提交仍恰好补摸 1 张；反例 2A/2B 主动杀与主动用药结清后覆盖最近记录，随后仿用扣费前零副作用拒绝、不回溯旧锦囊且守恒）；`HeroKill.S28B.ReviewR7.DelayedRecordExtendedMiaojiAndImitateTarget`（反例 A 主动延时锦囊更新最近记录并阻断仿用回溯 `CARD_DRAW`；反例 B 过拆/决斗/借刀/五谷原生使用均按使用者触发妙计 1 次并补摸 1 张；反例 C 仿用 `MaxTargets == 0` 自用摸牌锦囊传 `TargetSeat = 1` 在扣费扣次前零副作用拒绝）。 |

改动文件清单：
- `Source/HeroKillCore/Private/Events/HeroKillDecisionPrecheck.cpp`
- `Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp`
- `Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp`
- `Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp`
- `Source/HeroKillCore/Public/Battle/HeroKillBattle.h`
- `Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp`
- `Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp`
- `Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp`
- `Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp`
- `Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp`
- `Source/HeroKillTests/Private/HeroKillS28BRound7FixesTest.cpp`（新增）

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 209 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 38`。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0，未见编译警告。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33130，WinSDK 10.0.19041.0。 |
| 无头回归 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0。报告 [`AutomationReports/Run_20261221_190724_d60e2a/index.json`](../../../AutomationReports/Run_20261221_190724_d60e2a/index.json)：发现 173、成功 173、失败 0、未跑 0。含 19 项 `HeroKill.S28B.*`、既有 S24/S25/S28/S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。 |
| Git 检查 | 工作区与缓存区 `git diff --check` 退出 0。未执行提交或推送；未跟踪外部文件 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入本步。 |

### 三、验证边界

- 限本机 Windows Editor 无头与纯内存隔离夹具。未验 UI、正式 106 牌/39 英雄或发布包。
- 正式装备与完整英雄技能仍留给 Step 29。
- 执行者未自行批准。交接第 8 轮 `L2` 独立复审，暂不进入 Step 29。

## 第 7 轮整改送审（2026-12-21｜Review Tier `L2`）

第 4 轮记录已归档至 [`archive/2026-12-21_Step28B_第4轮整改与独立复审审核/`](../2026-12-21_Step28B_第4轮整改与独立复审审核/INDEX.md)。

### 一、按剩余 S28B-R1-08 的整改（统一原生、转化、仿用锦囊结算与记录机制）

| 问题 | 整改 | 固化反例与验收 |
| --- | --- | --- |
| S28B-R1-08 | 1. 新增统一妙计入口 `FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage`，按生效牌定义与来源分类统一判定（原生含回合外无懈响应、仿用触发；转化与延时锦囊不触发并复位标志）。<br>2. 在 `FHeroKillTrickContinuation` 持久化 `EffectiveCardId`、`UsageMode`、`bRecordActivePlayOnFinish`；`FHeroKillTrickPlay::TryExecuteLockedDrawTrick` 统一承接原生（`HeroKillCardPlayDispatcher`）、转化（`HeroKillVirtualCardConvert`）、仿用（`HeroKillSkillExecutor`）三类摸牌锦囊的妙计判定、抵消挂起/直结与结清记录。<br>3. `HeroKillTrickPlay::ContinueAfterResponse` 与 `HeroKillDelayedPlay::ContinueAfterNullifyResponse` 在无懈入结算区后按响应者触发妙计且不覆盖主动记录；仿用改走独立事件号、底牌锁入结算区、提前扣次不退费并复用 `TrickNullify` 询问；主动转化（直结与挂起结清）均写入生效牌名记录。 | `HeroKill.S28B.ReviewR6.UnifiedTrickSettlementAndRecord`：固化第 6 轮三个反例（反例 1 回合外原生无懈触发响应者妙计恰好 1 次且不覆盖主动记录；反例 2A/2B 仿用经抵消窗口放行/抵消的妙计、本体收益、新事件与底牌/次数不退还；反例 3A/3B 直结与挂起主动转化写入 `CARD_DRAW`、转化不触发妙计、后续合法仿用触发 1 次）。 |

改动文件清单：
- `Source/HeroKillCore/Public/Battle/HeroKillBattle.h`
- `Source/HeroKillCore/Public/Skills/HeroKillSkillInteraction.h`
- `Source/HeroKillCore/Private/Skills/HeroKillSkillInteraction.cpp`
- `Source/HeroKillCore/Public/Effects/HeroKillTrickPlay.h`
- `Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp`
- `Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp`
- `Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp`
- `Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp`
- `Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp`
- `Source/HeroKillTests/Private/HeroKillS28BRound6FixesTest.cpp`（新增）

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 208 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 38`。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0，未见编译警告。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33130，WinSDK 10.0.19041.0。 |
| 无头回归 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0。报告 [`AutomationReports/Run_20261221_182718_a51d25/index.json`](../../../AutomationReports/Run_20261221_182718_a51d25/index.json)：发现 171、成功 171、失败 0、未跑 0。含 17 项 `HeroKill.S28B.*`、既有 S24/S25/S28/S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。 |
| Git 检查 | 工作区与缓存区 `git diff --check` 退出 0。未执行提交或推送；未跟踪外部文件 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入本步。 |

### 三、验证边界

- 限本机 Windows Editor 无头与纯内存隔离夹具。未验 UI、正式 106 牌/39 英雄或发布包。
- 正式装备与完整英雄技能仍留给 Step 29。
- 执行者未自行批准。交接第 7 轮 `L2` 独立复审，暂不进入 Step 29。

第 6 轮送审记录已归档至 [`archive/2026-12-21_Step28B_第6轮整改与独立复审审核/IMPLEMENTATION.md`](../2026-12-21_Step28B_第6轮整改与独立复审审核/IMPLEMENTATION.md)。

第 5 轮送审记录已归档至 [`archive/2026-12-21_Step28B_第5轮整改与独立复审审核/IMPLEMENTATION.md`](../2026-12-21_Step28B_第5轮整改与独立复审审核/IMPLEMENTATION.md)。

第 4 轮送审记录已归档至 [`archive/2026-12-21_Step28B_第4轮整改与独立复审审核/IMPLEMENTATION.md`](../2026-12-21_Step28B_第4轮整改与独立复审审核/IMPLEMENTATION.md)。

第 3 轮送审记录已归档至 [`archive/2026-12-21_Step28B_第3轮整改与独立复审审核/IMPLEMENTATION.md`](../2026-12-21_Step28B_第3轮整改与独立复审审核/IMPLEMENTATION.md)。

第 2 轮送审记录已归档至 [`archive/2026-12-21_Step28B_第2轮整改与独立复审审核/IMPLEMENTATION.md`](../2026-12-21_Step28B_第2轮整改与独立复审审核/IMPLEMENTATION.md)。

第 1 轮送审记录已归档至 [`archive/2026-12-21_Step28B_第1轮支付预检统一响应与观察者视图审核/IMPLEMENTATION.md`](../2026-12-21_Step28B_第1轮支付预检统一响应与观察者视图审核/IMPLEMENTATION.md)。
