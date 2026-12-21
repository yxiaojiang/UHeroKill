# Step 27 第 1 轮整改与第 2 轮送审记录（归档副本）

> 本文件完整移自 `CRDocs/IMPLEMENTATION.md` 第 2 轮段落，仅将相对路径调整为归档目录层级，正文结论与证据保持原貌。

## 第 1 轮整改与第 2 轮送审（2026-12-20｜Review Tier `L2`）

### 逐项整改说明与证据（`S27-R1-01`～`S27-R1-06`）

- **`S27-R1-01`（单将正式预检与实际开局、绑定统一）**：
  - [HeroKillBattle.h](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [HeroKillBattle.cpp](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp)：开局请求与对局增补 `LoadoutMode`（默认 `Demo` 兼容全部既有测试）与双方 `HeroStar/HeroLevel`，`Official` 模式开局前复用 `FHeroKillSingleHeroLoadoutValidator::Validate`。
  - [HeroKillSealLoadout.cpp](../../../Source/HeroKillCore/Private/Seals/HeroKillSealLoadout.cpp) / [HeroKillSealBinding.cpp](../../../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp)：正式模式装卸复用同一单将校验器，辅印万分比阈值改用 `FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp`，不再回退旧品质等级表。
  - [HeroKillSingleHeroLoadout.cpp](../../../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp)：核验 `TargetMainSlotIndex`、技能启用状态，`Target/Global` 需实际匹配已启用技能定义，不盲目视为激活。
  - 回归证据：`HeroKill.S27.Loadout.DualModeSingleHeroConsistency` 验证五星十级装十级辅印在 AI / Data / `Battle::TryStart` 全部通过，原生专属、重复自带技能、跨星同种叠装与超等级辅印同步拒绝，演示模式保留同印双槽与孤儿诊断。
- **`S27-R1-02`（严格养成经济配表校验）**：
  - [HeroKillProgressionConfig.h](../../../Source/HeroKillData/Public/StaticData/HeroKillProgressionConfig.h) / [HeroKillProgressionJson.cpp](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp)：无损严格整数校验（2^53 精确整数范围），强校验君/臣/民完整 9 种材料、两套完整 2..50 级双货币费用（无重复/缺项）、完整 1..5 星拆印费、升星配方（含多材料清单与 20/50/120/250 元神消耗）、商店 `itemType`/原生专属排除/星级与定义一致、奖励档位范围与无负数；任意坏表拒载且旧配置零变更。
  - 回归证据：`HeroKill.S27.Migration.PureV1ToV2AndV3Guard` 纳入 `BAD` 阵营/空升级表/负升星/`BadType` 商品组合坏 JSON 负例，确认多项诊断且旧 9 材料配置保持完整。
- **`S27-R1-03`（元神与多材料升星、库存与拆印费合法性）**：
  - [HeroKillProgressionService.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp)：`UpgradeHeroStar` 校验合法阵营、对应英雄元神与全部材料并原子扣除；`InsertSealInstanceInTx` 校验星级 1..5、等级 1..50、主印等级为 1 与非空 ID，阻断 B30 非法发印；装备时核验库存星级与静态定义一致；普通拆印/替换缺失拆印费配置时明确失败，严禁静默免单。
  - 回归证据：`HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement` 覆盖 0 元神拒升星、120 元神+材料+金币原子扣除、B30 9 星 99 级辅印拒发、缺 3 星拆印费拒拆与正常扣 40 元宝拆印。
- **`S27-R1-04`（模拟局隔离真人存档与局号）**：
  - [HeroKillBattleSettlement.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp)：`bIsSimulation == true` 时直接返回 `bSimulatedIsolated = true`，绝不写入真人 `BattleRecords`、库存、余额、备份或占用真人 `BattleId`。
  - 回归证据：`HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement` 先以 `BattleId=100` 提交模拟胜利，断言真人 `BattleRecords` 为 0；随后同 `BattleId=100` 提交真实胜利成功发奖。
- **`S27-R1-05`（终局回滚清理与确定性预固定奖励）**：
  - [HeroKillBattleSettlement.cpp](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp)：仅在 `Out.Storage.bPrimaryCommitted == true` 时暴露 `GrantedSealInstanceIds` / `bRewardsApplied` / `bAlreadySettled`，回滚时清空；前置校验 `Outcome` 合法性、非负奖励、元神英雄 ID、材料引用与掉印合法性；新增 `ComputeDeterministicBattleReward`（基于 `Hash(BattleId, BattleSeed)` 与战力差档位，零消耗局内随机流）。
  - 回归证据：`HeroKill.S27.Economy.UpgradeDetachShopDebugAndSettlement` 用 SQLite 触发器阻断第 2 枚掉印插入，断言整笔回滚、`GrantedSealInstanceIds` 为空、`bRewardsApplied=false`，负奖励拒收，重试同 `BattleId` 成功且重复回调幂等。
- **`S27-R1-06`（纯 V1 迁移与 V3 主备字节保护回归）**：
  - `HeroKill.S27.Migration.PureV1ToV2AndV3Guard` 补充：① 源库确为纯 V1（`user_version=1` 且无 V2 表）；② 仅剩纯 V1 迁移前快照恢复并升级至 V2；③ `BEFORE INSERT` 触发器阻断 V2 时原 V1 库保持版本 1 且完整可读；④ 启动与在途均拒 V3（含养成写入口 `UpgradeHeroLevel` 与 `PurchaseSealFromShop`），核验**主库与备份原始字节均未改变**。

### 五项硬门禁自测（第 2 轮送审）

| 门禁 | 自测结果与证据 |
| --- | --- |
| 中文注释 | 本轮新增与修改源码注释均为中文，核心职责、故障与事务边界说明清晰。 |
| 单文件行数 | 按 UTF-8 扫描 `Source/`、`Tools/` 共 **169** 个手写文件，**>=1000 行为 0**。最长 `HeroKillS19ARegressionTest.cpp` 992 行。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，SDK 10.0.19041.0），零错误、零警告。 |
| 全量无头测试 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0，**143/143** 全部通过（0 失败、0 警告、0 漏跑、0 进行中），含全部 10 项 S26、3 项 S27 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。`%LOCALAPPDATA%\HeroKill` 不存在。[第 2 轮送审报告](../../../AutomationReports/Run_20261220_223938_a9611f/index.json) |
| Git 检查 | `git diff --check` 与 `git diff --cached --check` 均退出 0（存在既有 LF/CRLF 提示）；未改动或删除外部 `.claude.zip`、`Source.zip`。 |
