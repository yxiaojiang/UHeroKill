# Step 27 第 2 轮整改与第 3 轮送审记录（归档副本）

> 本文件完整移自 `CRDocs/IMPLEMENTATION.md` 第 3 轮段落，仅将相对路径调整为归档目录层级，正文结论与证据保持原貌。

## 第 2 轮整改与第 3 轮送审（2026-12-20｜Review Tier `L2`）

### 逐项整改说明与证据（`S27-R1-01`、`02`、`03`、`05`、`06`；保留已核销 `S27-R1-04`）

- **`S27-R1-01`（`UnsupportedNumericParam` 绑定诊断一致性）**：
  - [HeroKillSkillEffects.h](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillEffects.h) / [HeroKillSkillEffects.cpp](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp)：新增无对局上下文的 `DoesSkillConsumeNumericParamForCards`，与运行态共用同一数值参数消费规则。
  - [HeroKillSingleHeroLoadout.h](../../../Source/HeroKillCore/Public/Seals/HeroKillSingleHeroLoadout.h) / [HeroKillSingleHeroLoadout.cpp](../../../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp)：单将预览接入 `CardsById` 并复用意图消费判定，对未消费参数精确产出 `Inactive: UnsupportedNumericParam`。
  - [HeroKillLoadoutValidator.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp)、[HeroKillBattle.cpp](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp)、[HeroKillSealLoadout.cpp](../../../Source/HeroKillCore/Private/Seals/HeroKillSealLoadout.cpp)：同步传入 `CardsById`。
  - 回归证据：`HeroKill.S27.Loadout.DualModeSingleHeroConsistency` 新增第 2 轮反例，确认 `ReviewNotConsumed` 在单将预览与 `FHeroKillBattle::GetSealBindingDiagnostics(0)` 均输出 1 条 `Inactive: UnsupportedNumericParam`。
- **`S27-R1-02`（严格配表：重复材料、正元神、数组非空与档位重叠检查）**：
  - [HeroKillProgressionConfig.h](../../../Source/HeroKillData/Public/StaticData/HeroKillProgressionConfig.h) / [HeroKillProgressionJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp)：拒绝升星配方重复 `materialId`、拒绝 `requiredHeroShards <= 0`、核对材料阵营与配方阵营一致、拒绝重复 `(Faction, FromStar)` 配方、强制 `shopPrices`/`powerDiffRewards` 非空、在转 `int32` 前检查 `MIN_int32..MAX_int32` 并拒绝重叠/重复奖励档位；增补可选 `CandidateDropSealIds` 供确定性掉印使用。
  - 回归证据：`HeroKill.S27.Migration.PureV1ToV2AndV3Guard` 新增重复升星材料 JSON 拒载负例，确认旧 9 材料配置不变。
- **`S27-R1-03`（重复材料合计扣除与真实印定义校验）**：
  - [HeroKillProgressionService.h](../../../Source/HeroKillData/Public/Storage/HeroKillProgressionService.h) / [HeroKillProgressionService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp)：`UpgradeHeroStar` 先将 `RequiredMaterials` 按 `MaterialId` 求和再执行预检与扣除；新增可选 `StaticSnapshot` 绑定。`InsertSealInstanceInTx` 严格校对 `EHeroKillSealCategory` 枚举，并强制核验真实快照印定义或合法商店配置（拒绝 `UNKNOWN_SEAL` 等伪造 ID 入库）。
  - 回归证据：`HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement` 新增 `B30` 拒发 `UNKNOWN_SEAL` 与内存重复材料合计不足（仅 4 个需 8 个）拒升星、星级维持 1 且材料维持 4。
- **`S27-R1-04`（保持 `RESOLVED`）**：模拟局直接返回隔离结果，真人存档与局号零污染；正式测试保留相关断言。
- **`S27-R1-05`（掉印引用校验与确定性预固定掉印）**：
  - [HeroKillBattleSettlement.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp)：`DebugGrantSeal` 与 `SettleAndRecordBattleOutcome` 掉印统一传入 `StaticSnapshot` 与 `&Config` 执行真实印定义校验；`ComputeDeterministicBattleReward` 基于 `Hash(BattleId, BattleSeed)` 从档位 `CandidateDropSealIds` 确定性选取预固定掉印（零消耗局内随机流）。
  - 回归证据：`HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement` 新增拒绝 `UNKNOWN_SEAL` 掉印、同种子确定性奖励一致，以及恢复 `Defeat` / `DrawExhausted` / `DrawRoundLimit` 三种零奖局断言。
- **`S27-R1-06`（迁移后遗留配装只读追溯）**：
  - [HeroKillStorageProgression.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageProgression.cpp) / [HeroKillStorageLoadouts.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillStorageLoadouts.cpp)：迁移已有 `HeroLoadouts` 的 V1 库时在 `GameSettings` 落盘 `LegacyV1ReadOnly = '1'`，`SaveLoadout` / `DeleteLoadout` 在事务内拦截对遗留历史配装的覆写或删除，新建 V2 演示库（S26 回归）不受影响。
  - 回归证据：`HeroKill.S27.Migration.PureV1ToV2AndV3Guard` 新增迁移后拒绝 `DeleteLoadout(1)` 且遗留方案数保持 2 的断言。

### 五项硬门禁自测（第 3 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮新增与修改源码注释均为中文，核心职责、故障与事务边界说明清晰。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **169** 个手写文件，**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（30/30 动作，50.32 秒，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**143/143** 全部通过（0 失败、0 警告、0 漏跑、0 进行中），含 10 项 S26、3 项 S27 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 不存在。[第 3 轮送审报告](../../../AutomationReports/Run_20261220_225412_c19b11/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（存在既有 LF/CRLF 提示）；未触碰外部未跟踪文件。 |
