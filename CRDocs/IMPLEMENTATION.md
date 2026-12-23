# 实施与自测记录（IMPLEMENTATION）

## Step 28C-01 第 4 轮整改送审（2026-12-23）

- **任务**　Step 28C-01｜原子时刻完整目录（第 3 轮 `REJECTED` 整改）
- **Review Tier**　`L2`
- **批准基线**　`b5e5d38`（隔离工作树 `D:\TEmp\HeroKill-28C01`，分支 `step-28c-01`，未提交 Git）
- **原工作树**　`D:\TEmp\HeroKill` 未改动，仍保持 Step 29 `BLOCKED` 混合差异；未核销 `.claude/Plan.md`，未启动 28C-02
- **第 1 轮归档**　写入第 4 轮前已按三轮保留规则将第 1 轮完整审核/实施记录归档至 [`archive/2026-12-23_Step28C01_第1轮原子时刻完整目录审核/INDEX.md`](archive/2026-12-23_Step28C01_第1轮原子时刻完整目录审核/INDEX.md)，并同步登记总索引 [`archive/INDEX.md`](archive/INDEX.md)
- **整改范围**　仅处理第 3 轮剩余 OPEN 三项：`S28C01-R2-01`（P1）、`S28C01-R2-02`（P1）、`S28C01-R1-03`（P2）；保留已核销项与全部 184 个测试名，不改 `HeroKillCore` 生产代码

### 逐项整改说明

1. **`S28C01-R2-01`（P1，补齐真实回复生产入口、主印贡献者撤销与夹具归属）**
   - 在 `HeroKillS28C01WritePointsExpected.cpp`、`HeroKillS28C01CatalogExpected.cpp`（H14/H15）、[写点清单](../docs/S28C01_WritePointInventory.md) 与 [差异台账](../docs/S28C01_GapLedger.md) 同步补齐并校正：
     - 标准回复共同实际提交与 H15 唯一发布点归 `W-HEAL-STACK`（`EventStack.ApplyRecoverHp`）；补登三条真实生产回复调用方：`W-HEAL-CARD`（`CardPlayDispatcher.cpp:207 -> Vitality.TryUseRecoverCard`）、`W-HEAL-SKILL`（`SkillEffects.ExecuteSingleEffect`）、`W-HEAL-CONVERT`（`VirtualCardConvert.TryCommitConversion`），均置 `bUniquePublisher = false` 委托 `W-HEAL-STACK` 发布 H15。
     - 将 `W-HEAL`（`Vitality.TryRecover`，当前全库仅由 `BattleTestAccessor.cpp:416` 调用）与 `W-DISABLE` / `W-ENABLE`（已有值类型 API，当前全库仅 `HeroKillTests` 调用）如实校正为 `仅夹具`、`bUniquePublisher = false`，明示正式封锁接入留待 28C-03/31D。
     - 补登装配期主印贡献者撤销：`W-UNREG-SEAL`（`SealLoadout.cpp::TrySetSealSlot -> TryRemoveContributor`）与 `W-UNREG-CONTRIB`（`SkillRegistry.cpp::TryRemoveContributor`），标明其与对局期离装撤销 `W-UNREG-EQ` 生命周期互斥。
     - 补登谪仙摸三写点行 `W-ZHEXIAN-DRAW`（`DyingExclusive.cpp::TryHandleRescueAction -> DrawCardsForS28B`），与 `W-ZHEXIAN`（`ApplyResolutionHp`）分列核验。
2. **`S28C01-R2-02`（P1，消除四组同次调用链双重唯一发布冲突并补正反例）**
   - 集中核对全部 `bUniquePublisher = true` 重合行并消除四组调用链冲突：
     - `M02`：`W-MOVE` 唯一持有 `M02 M03 M04 M05`，包装入口 `W-MOVE-EQ` 改为仅持 `M06 M13`（不重复声明 `M02`）。
     - `G02/G03`：`W-DEAL` 唯一持有 `G02 G03`，调用方 `W-START` 改为仅持 `G01 G04`。
     - `H15`：`W-HEAL-STACK` 唯一持有 `H15`，`W-HEAL`（仅夹具）及三条生产调用方均置 `bUniquePublisher = false`。
     - `H08/H09`：`W-DMG` 持有 `H06 H07 H08 H09 L01`，旧通知 `W-POSTDMG` 置 `bUniquePublisher = false` 不再作第二唯一发布者。
     - 互斥路径显式注明互斥条件：`W-DEATH-CONFIRM`（团队 B83 终局）与 `W-OUTCOME-DEATH`（演示模式终局）、`W-UNREG-EQ`（对局离装）与 `W-UNREG-CONTRIB`（装配期主印撤销）、`W-DRAW` 与 `W-DRAW-SETTLE`。
   - 新增 `HeroKillS28C01_ValidateCallChainPublish`（`HeroKillS28C01Validate.cpp`）并在 01.04 验证上述全部调用链正例、注入 `W-MOVE-EQ` 双重声明 `M02` 冲突负例、以及互斥路径正例。
3. **`S28C01-R1-03`（P2，反搜升级为三元组精确匹配被调入口并补负例）**
   - `HeroKillS28C01Validate.cpp::HeroKillS28C01_ValidateObservedWriteCalls` 改为同时校验 `(RelativePath, CallerSymbol, CalleeToken)`，要求 `CommitSymbol` 精确匹配被调入口（或自实现定义）。
   - 01.05 反搜扩展纳入 `ApplyRecoverHp(` 与 `TryRemoveContributor(`，显式断言捕获谪仙回血与摸三、普通用药、技能回复、转换药回复及主印撤销 6 条真实调用链。
   - 新增负例：在已登记函数 `HeroKillDyingExclusive.cpp::TryHandleRescueAction` 下注入未登记被调入口 `MoveCards`，确认拦截并同时定位调用方与被调符号。

### 本轮验证证据（隔离工作树 `D:\TEmp\HeroKill-28C01`）

1. **StaticGuard**：退出码 `0`。末两行：`扫描 217 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` / `ERROR 0 / WARN 0 / INFO 38`。
2. **UE 5.4.3 增量编译**：`.\Tools\Scripts\BuildEditor.bat`（VS 2022 14.38.33145，Windows SDK 10.0.19041.0），9 动作，退出码 `0`，无警告。
3. **定向测试**：`.\Tools\Scripts\RunHeadlessTests.bat --filter StartsWith:HeroKill.S28C01`，报告 [Run_20261223_095903_6c10f4](../AutomationReports/Run_20261223_095903_6c10f4/index.json)，退出码 `0`，10/10 通过。
4. **全量测试**：`.\Tools\Scripts\RunHeadlessTests.bat`，报告 [Run_20261223_095930_13a534](../AutomationReports/Run_20261223_095930_13a534/index.json)，退出码 `0`，184/184 一次通过，失败 0，警告 0，未跑 0（含全部 174 旧名 + 本步 10 名）。
5. **Git 门禁**：`.\Tools\Scripts\GitDiffCheck.bat` 退出码 `0`；工作树仅含本步测试/文档、CRDocs、Step 29 与第 1 轮归档，未触碰 `HeroKillCore` 与原工作树。

### 未验证边界

- 与前轮相同：本步为静态目录与写点契约冻结，未验运行期事件类型、全场监听、调度器、业务迁移（28C-02～11）；未验正式英雄/技能/主辅印/106 张牌真实来源（29A～32K）；未验 UI、Shipping 剔除与发布包。

---

## Step 28C-01 第 3 轮整改送审（2026-12-23）

- **任务**　Step 28C-01｜原子时刻完整目录（第 2 轮 `REJECTED` 整改）
- **Review Tier**　`L2`
- **批准基线**　`b5e5d38`（隔离工作树 `D:\TEmp\HeroKill-28C01`，分支 `step-28c-01`，未提交 Git）
- **原工作树**　`D:\TEmp\HeroKill` 未改动，仍保持 Step 29 `BLOCKED` 混合差异；未核销 `.claude/Plan.md`，未启动 28C-02
- **整改范围**　仅处理第 2 轮 OPEN 三项：`S28C01-R2-01`（P1）、`S28C01-R2-02`（P1）、`S28C01-R1-03`（P2 剩余部分）；保留所有已核销项与全部 184 个测试名，不改 `HeroKillCore` 生产代码

### 逐项整改说明

1. **`S28C01-R2-01`（P1，补齐体力/死亡/根命令/重置/封锁/随机等写点归属）**
   - 在 `Source/HeroKillTests/Private/HeroKillS28C01WritePointsExpected.cpp`、[写点清单](../docs/S28C01_WritePointInventory.md) 与 [差异台账](../docs/S28C01_GapLedger.md) 补齐：
     - **生命与濒死/死亡**：物理写点 `W-HP-PHYS-RES`（`ApplyResolutionHp`）/ `W-HP-PHYS-SET`（`TrySetCurrentHp`）；普通求药恢复 `W-RESCUE-HEAL`（`DamagePlay.ContinueAfterResponse`，恢复态，H15/L05/L07）；谪仙恢复 `W-ZHEXIAN`（`DyingExclusive.TryHandleRescueAction`，恢复态，弃牌+回血+`DrawCardsForS28B` 摸三，明确属濒死回复而非 L12 死转活）；诀别/鸩杀分列 `W-FAREWELL-DEAD`（`ContinueFarewell`）与 `W-POISON-DEAD`（`TryHandleRescueAction`，防重复死亡确认）；普通死亡确认与终局 `W-DEATH-CONFIRM`（`AdvanceOrFinalizeDyingRound`，区分团队模式 B83 先标死判终局停清区与演示模式先清区再标死判终局）与 `W-OUTCOME-DEATH`（`TrySettleDeathOutcome`）；夹具边界 `W-SELFLOSS-FIXTURE`（`TrySelfLossThenSkillDamage`，当前仅由测试访问器调用，保留 H11 缺正式接入边界）；修正 `W-PAYHP` 调用符号为 `TryCommitActiveSkill`、`W-TEST-HP` 调用符号为 `TrySetSeatHp`。
     - **根命令、重置、封锁恢复、离装撤销、三路随机与非生产边界**：补登 `W-INTENT-COMMIT`（`HeroKillEventStack.cpp::TryCommitPlayIntent`）、`W-USAGE-RESET`（`ResetTurnUsage`，由 `TurnFlow.FinishTurn` 调用）、`W-ENABLE`（`TryEnable`）、`W-UNREG-EQ`（`UnregisterEquipment`）、`W-DRAW-MIAOJI`（`TriggerNativeMiaojiBeforeTrick`）、`W-RNG-SKILL`（`Permyriad.TryRoll -> GetSkillStream`，注明 AI 流当前仅预算诊断计数未接入对局决策）、`W-DISCARD-TESTONLY`（`DiscardCards`，标明非对局生产路径仅 S07 单测调用）。
2. **`S28C01-R2-02`（P1，消除目录与写点唯一发布责任冲突，分列开局洗牌与 D07）**
   - 校准 `HeroKillS28C01CatalogExpected.cpp` 的 `D04～D08` 与 `M18`：明确 `D04/D05/D06/D08` 生产入口包含 `DrawCards` 与 `DrawCardsToSettlement`；`D05` 后继按 GUIDE 区分普通入手（先真实移牌再 M11/M12）与结算区摸牌（仅 M18 暂存，分配给接收者后才产 M11/M12）；`D07` 明确仅归弃堆回收重洗（不含开局 `ShuffleDrawPile`）。
   - 消除 `W-DRAW-SETTLE` 与 `W-DRAW-SHESHEN` 的双重唯一发布冲突：仅物理提交点 `W-DRAW` / `W-DRAW-SETTLE` 持有 `D04/D05/D06/D08`（及 `M18`）的 `bUniquePublisher = true`；调用方 `W-DRAW-SHESHEN`（`S16`）、`W-DRAW-TURN`、`W-DRAW-ZONE`、`W-DRAW-S28B`、`W-DRAW-MIAOJI` 均置 `bUniquePublisher = false` 且不重复声明 `D05/M18`。
   - 将原 `W-SHUFFLE` 拆分为开局洗牌 `W-SHUFFLE-OPEN`（`HeroKillBattle.cpp::TryStart`，初始化、`bUniquePublisher = false`、不产 D07 抑制样本）、洗牌流物理提交 `W-SHUFFLE-CORE`（`ShuffleDrawPile`）与四条弃堆回收重洗入口 `W-RECYCLE-DRAW` / `W-RECYCLE-SETTLE` / `W-RECYCLE-JUDGE`（D07 唯一发布）及恢复态 `W-RECYCLE-JUDGE-INT`。
   - 在 01.04 补充静态正反例断言：校验 `D05`/`D07` 目录语义、校验 `W-DRAW-SETTLE` 不提前声明 `M11`、`W-DRAW-SHESHEN` 不重复声明 `D05/M18`、校验开局洗牌不产 `D07`。
3. **`S28C01-R1-03`（P2 剩余部分，反搜升级到符号级并补负例）**
   - 在 `HeroKillS28C01Expected.h` 与 `HeroKillS28C01Validate.cpp` 新增 `FHeroKillS28C01ObservedWriteCall` 与纯校验函数 `HeroKillS28C01_ValidateObservedWriteCalls`，按 `(RelativePath, CallerSymbol, CalleeToken)` 核对调用方符号而非文件级白名单。
   - 01.05（`HeroKillS28C01CatalogTest.cpp`）递归扫描 `Source/HeroKillCore/Private/**/*.cpp`，提取每个 `MoveCards(`、`DrawCards*(`、`DiscardCards(`、`ApplyResolutionHp(`、`TrySetCurrentHp(`、`ShuffleDrawPile(` 所在函数符号并交由 `ValidateObservedWriteCalls` 校验。
   - 新增两条负例断言：① 在已登记文件 `HeroKillDyingExclusive.cpp` 注入未登记调用方 `UnregisteredStealthHeal -> ApplyResolutionHp`，确认报错并精确返回文件与符号；② 移除 `W-RESCUE-HEAL` 后对真实反搜结果复验，确认报错并精确返回 `ContinueAfterResponse`。

### 本轮验证证据（隔离工作树 `D:\TEmp\HeroKill-28C01`）

1. **StaticGuard**：退出码 `0`。末两行：`扫描 217 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` / `ERROR 0 / WARN 0 / INFO 38`。
2. **UE 5.4.3 增量编译**：`.\Tools\Scripts\BuildEditor.bat`（VS 2022 14.38.33145，Windows SDK 10.0.19041.0），退出码 `0`，无警告。
3. **定向测试**：`.\Tools\Scripts\RunHeadlessTests.bat --filter StartsWith:HeroKill.S28C01`，报告 [Run_20261223_093148_cadbaa](../AutomationReports/Run_20261223_093148_cadbaa/index.json)，退出码 `0`，10/10 通过。
4. **全量测试**：`.\Tools\Scripts\RunHeadlessTests.bat`，报告 [Run_20261223_093214_1fa641](../AutomationReports/Run_20261223_093214_1fa641/index.json)，退出码 `0`，184/184 一次通过，失败 0，警告 0，未跑 0（含全部 174 旧名 + 本步 10 名）。
5. **Git 门禁**：`.\Tools\Scripts\GitDiffCheck.bat` 退出码 `0`；工作树仅含本步测试/文档、CRDocs 与 Step 29 归档，未触碰 `HeroKillCore` 与原工作树。

### 未验证边界

- 与前两轮相同：本步仍为静态目录与写点契约冻结，未验运行期事件类型、全场监听、调度器、业务迁移（28C-02～11）；未验正式英雄/技能/主辅印/106 张牌真实来源（29A～32K）；未验 UI、Shipping 剔除与发布包。

---

## Step 28C-01 第 2 轮整改送审（2026-12-23）

- **任务**　Step 28C-01｜原子时刻完整目录（第 1 轮 `REJECTED` 整改）
- **Review Tier**　`L2`
- **批准基线**　`b5e5d38`（隔离工作树 `D:\TEmp\HeroKill-28C01`，分支 `step-28c-01`，未提交 Git）
- **原工作树**　`D:\TEmp\HeroKill` 未改动，仍保持 Step 29 `BLOCKED` 混合差异；未核销 `.claude/Plan.md`，未启动 28C-02
- **整改范围**　仅处理第 1 轮 OPEN 项：`S28C01-R1-01`（P1）、`S28C01-R1-02`（P2）、`S28C01-R1-03`（P2），不改 `HeroKillCore` 生产代码

### 逐项整改说明

1. **`S28C01-R1-01`（P1，写点补登 `DrawCardsToSettlement`）**
   - 在 [写点清单](../docs/S28C01_WritePointInventory.md) 与 [差异台账](../docs/S28C01_GapLedger.md) 补登 `FHeroKillCardZoneManager::DrawCardsToSettlement`（`HeroKillDrawRecycle.cpp`）及生产调用点 `FHeroKillSkillInteraction::TryBeginSheshen`（`HeroKillSkillInteraction.cpp`）：明确提交点为经 `DrawPrefixInto` 以 `ReasonTag = Draw` 直调 `MoveCards`，绕过 `MoveCardsWithEquipment`、不入手牌、无旧空手通知；对应 D 族摸牌完成/回收（D04～D08）与 M18 结算区暂存，不并入普通入手摸牌 D05/M11，属直接效果入口而非恢复发布者。同时注明 `DiscardCards` 全库反搜仅由 S07 单测调用，属非对局生产路径。
   - 在 `Source/HeroKillTests/Private/HeroKillS28C01WritePointsExpected.cpp` 冻结写点表补登 `W-DRAW-SETTLE` 与 `W-DRAW-SHESHEN`（均为 `直接效果`，关联 `D04-D08 M18` / `D05 M18 S16`）。
   - 在 `HeroKillS28C01CatalogTest.cpp` 的 01.04 与 01.05 增加对 `DrawCardsToSettlement` 与 `TryBeginSheshen` 的源码定位、M18 关联及“非恢复发布者”断言。
2. **`S28C01-R1-02`（P2，01.07 五档展开断言加固）**
   - 在 `HeroKillS28C01MappingTest.cpp`（`L75-L115`）补强 01.07：校验 11 组 `GroupKey` 非空、无重复、仅含大写字母/下划线且首尾无下划线；逐档还原验证 `SUP_<组键>_S<星>` 前后缀与中间组键一致性及 55 项唯一展开；补充精准/伤之仇 1～5 星正例与 0 星/6 星负例，保持“不假设同组双装”。
3. **`S28C01-R1-03`（P2，01.04 严格符号定位与 01.05 源码反搜）**
   - 01.04（`HeroKillS28C01CatalogTest.cpp:251-253`）移除 `Source.Contains(Item.Symbol) || Source.Contains(Item.CommitSymbol)` 的兜底 `||`，强制要求 `Item.Symbol` 在目标源码文件中精确命中。
   - 01.05（`HeroKillS28C01CatalogTest.cpp:365-434`）新增全量源码反搜：扫描 `HeroKillCardZoneManager.h` 全部 `DrawCards*(` 公开入口必须登记在冻结表；递归扫描 `Source/HeroKillCore/Private/**/*.cpp` 全部独立 `MoveCards(`、`DrawCards*(` 与 `DiscardCards(`，阻断未登记的生产直调移牌/摸牌入口，并核验 `DiscardCards(` 无生产调用方。

### 本轮验证证据（隔离工作树 `D:\TEmp\HeroKill-28C01`）

1. **StaticGuard**：退出码 `0`。末两行：`扫描 217 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` / `ERROR 0 / WARN 0 / INFO 38`。
2. **UE 5.4.3 增量编译**：`.\Tools\Scripts\BuildEditor.bat`（VS 2022 14.38.33145，Windows SDK 10.0.19041.0），6 动作（编译 3 个改动测试文件并链接 `HeroKillTests`），退出码 `0`，无警告。
3. **定向测试**：`.\Tools\Scripts\RunHeadlessTests.bat --filter StartsWith:HeroKill.S28C01`，报告 [Run_20261223_091020_cff565](../AutomationReports/Run_20261223_091020_cff565/index.json)，退出码 `0`，10/10 通过（含加固后的 01.04 / 01.05 / 01.07）。
4. **全量测试**：`.\Tools\Scripts\RunHeadlessTests.bat`，报告 [Run_20261223_091128_58a1e1](../AutomationReports/Run_20261223_091128_58a1e1/index.json)，退出码 `0`，184/184 一次通过，失败 0，警告 0，未跑 0（含全部 174 旧名 + 本步 10 名）。
5. **Git 门禁**：`.\Tools\Scripts\GitDiffCheck.bat` 退出码 `0`；工作树仅含本步测试/文档、CRDocs 与 Step 29 归档，未触碰 `HeroKillCore` 与原工作树。

### 未验证边界

- 与第 1 轮相同：未验运行期事件类型、全场监听、调度器、业务迁移（28C-02～11）；未验正式英雄/技能/主辅印/106 张牌真实来源（29A～32K）；未验 UI、Shipping 剔除与发布包。

---

Step 28C-01 第 1 轮完整送审记录已归档至 [`archive/2026-12-23_Step28C01_第1轮原子时刻完整目录审核/IMPLEMENTATION.md`](archive/2026-12-23_Step28C01_第1轮原子时刻完整目录审核/IMPLEMENTATION.md)。全部历史记录见 [归档索引](archive/INDEX.md)。
