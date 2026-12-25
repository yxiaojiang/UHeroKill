# HK-CORE-008 第二段第 2 轮执行记录（归档副本）

## 第 2 轮｜整改 `008-P2-R1-01`～`06` · 2026-12-25 · Executor · Review Tier `L2`

本轮起点为第二段第 1 轮送审提交 `181516b`（第二段总基线 `bce0009`，完整 008 基线 `e0ae566`）。按[第 1 轮独立审核记录](../2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/REVIEW.md)全部 6 项 P1 意见（`008-P2-R1-01`～`06`），先在 [HeroKill008Phase2ReviewTest.cpp](../../../Source/HeroKillTests/Private/HeroKill008Phase2ReviewTest.cpp) 补齐 6 组失败反例并实跑复现 6/6 失败，再逐项修复权限根因并迁移受控测试夹具，复跑五项门禁后交第二段第 2 轮独立 L2 复审。本轮增量差异用 `git diff 181516b HEAD`，第二段完整差异用 `git diff bce0009 HEAD`，完整 008 差异用 `git diff e0ae566 HEAD`。

### 逐项整改摘要（`008-P2-R1-01`～`06`）

1. **`008-P2-R1-01`｜主动杀禁止玩家自报规则参数，全部改由规则能力推导**
   - 在 [HKBattleFlowTypes.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h) 的 `FHKSeatCombatProfile` 增设规则推导能力字段（`bStrikeIgnoreDistance`、`bStrikeIgnoreArmor`、`bStrikeForceHitByCard`、`StrikeRequiredDodgeCount`、`bStrikeThreeAxe`、`bStrikeEnablePreventReplace`、`StrikePreventReplaceMaxDiscard`、`bStrikeAllowFollowupOnFullDodge`、`bStrikeAllowForceHitOnFullDodge`、`StrikeForceHitExtraDamage`）。
   - 在 [HKStrikeFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp) `BeginStrikeInternal` 对外部玩家入口（`!bInternalCall`）写前零副作用拒绝任何非默认规则参数（`BaseDamage != 1`、`RequiredDodgeCount != 1`、`bIgnoreDistance`、`bIgnoreArmor`、`bForceHitByCard`、`bIsThreeAxe`、`bEnablePreventReplace`、`PreventReplaceMaxDiscard != 2`、`bAllowFollowupOnFullDodge`、`bAllowForceHitOnFullDodge`、`ForceHitExtraDamage != 0`、`AllowedResponseCardIds` 非空）；所有运行期测距、强命、欠闪、防伤、追杀与加伤均由规则能力（或内部受限路径叠加）推导后写入 `Ctx.Input`。
   - 在 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 的 `#if WITH_DEV_AUTOMATION_TESTS` 下增设 `TestOnly_BeginStrikeWithWhitelist`，将 M2-D02 响应白名单编码验证隔离在测试边界内。

2. **`008-P2-R1-02`｜延时锦囊强制按实体定义或合法转化授权校验，拒绝无源冒充与矛盾类型**
   - 在 [HKBattleFlowTypes.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h) 的 `FHKCardEffectParamOverride` 增设 `bIsDelayedTrick` / `bIsDelayedThunder` 显式延时定义支持；在 [HKDelayedFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp) 新增 `TryResolveDelayedCardDefinition`。
   - `TryPlaceDelayedTrick` 原生路径强制核验实体牌为已定义延时牌、生效牌名与实体牌名一致且 `bIsThunder` 与定义一致；转化路径强制经 `ValidateSourceAuthorization(..., DelayedPlace, ...)` 核验实例/世代/用途并校验目标生效牌定义与 `bIsThunder` 一致，禁止矛盾类型。
   - 将 [HeroKill008Test.cpp](../../../Source/HeroKillTests/Private/HeroKill008Test.cpp)（含第 79 行 `CARD_X` 布场）与 [HeroKill008ReviewTest.cpp](../../../Source/HeroKillTests/Private/HeroKill008ReviewTest.cpp) 中的非延时牌测试布场迁至 `TestOnly_PlaceDelayedTrickSetup`，并将 `S28C10.04` 的 `DELAY_A`/`DELAY_B` 迁至显式 `CardEffectParamsByCardId` 定义。

3. **`008-P2-R1-03`｜特殊交互强制受信规则机会、封存牌归核选定与分配上限校验**
   - 在 [HKSourceRegistry.h](../../../Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h) 新增 `EHKSourceAuthPurpose::SpecialPindian`、`SpecialGongxin`、`SpecialDirectAssign` 与 `FHKSourceRegistrationSpec::MaxAssignDrawCount`；在 `FHKSpecialInteractionInput` 增加 `SourceKey`、`SourceInstanceId`、`SourceGeneration`。
   - 在 [HKSpecialInteractionFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp) `TryBeginSpecialInteraction` 强制校验对应特殊交互机会的实例号与世代；玩家路径 `Gongxin` 禁止自报 `GongxinHeldEntityId`（即使猜中目标真实暗手牌也零变更拒绝），改为由内核从目标实时手牌封存；`DirectAssignDraw` 强制校验 `AssignTargetSeats.Num() <= MaxAssignDrawCount`，超额名单零变更拒绝；消费单次机会防重放。

4. **`008-P2-R1-04`｜锦囊禁止玩家自报目标改写、免疫、五谷优先与无懈白名单**
   - 在 `FHKSeatCombatProfile` 新增规则能力 `bImmuneToTricks`、`TrickRewriteTargetSeat`、`bHasHarvestPriority`。
   - 在 [HKTrickFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp) 拆出 `BeginTrickInternal`，外部 `TryBeginTrick` 写前零副作用拒绝非默认 `RewriteTargetFromSeat`/`RewriteTargetToSeat`、`ImmuneSeats`、`PriorityHarvestSeat` 与 `AllowedNullifyCardIds`；目标改写、免疫排除、五谷优先顺序均按规则能力推导，借刀在规则改写后对新持刀席重新锁定武器与射程；无懈白名单编码测试迁至 `#if WITH_DEV_AUTOMATION_TESTS` 的 `TestOnly_BeginTrickWithWhitelist`，玩家路径无法替换原生无懈资格。

5. **`008-P2-R1-05`｜追杀全程透传同一受信机会号，修复绑定当前请求号误拒**
   - 在 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) / [HKStrikeFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp) / [HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp) / [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) 为 `BeginStrikeInternal`、`IsCardAuthorizedForRole`、`IsConvertSourceAuthorizedForRole` 增加显式 `TrustedOpportunitySeq` 参数（并区分监听窗已扣次的 `bSkipAuthQuotaCheck`）。
   - `HandleStrikeDecision` 的 `FollowupSlash` 在清问前捕获 `OpenRequest.RequestSeq` 并透传至转化/零底牌初验与 `BeginStrikeInternal` 二次校验，全程保留同一受信机会号，不放宽任何机会或预算校验。

6. **`008-P2-R1-06`｜收紧来源实例与世代唯一身份匹配、删除旧角色表隐式扩权、补齐群攻生效牌名**
   - 在 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) `ValidateSourceAuthorization` 强制要求 `SourceInstanceId != 0ULL && SourceGeneration != 0U` 并严格比较 `Found->SourceGeneration == SourceGeneration`，彻底删除 `SourceInstanceId == 0ULL` 按键遍历回退；`AllowedEffectiveCardIds` 非空时禁止空 `EffectiveCardId` 跳过检查。
   - 在 [HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) 删除 `TryStart` 中将旧 `AuthorizedConvertRolesBySource` 隐式扩权为 `StrikeActive + StrikeCollateral + StrikeResponse` 的转换循环，并移除 `FHKSeatCombatProfile` 中遗留的旧授权表字段。
   - 在 [HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp) 群攻响应（`GroupTrickRespond`）按规则传入真实所需生效牌名（烽火 `CARD_STRIKE`、万箭 `CARD_DODGE`），不再传空串。
   - 同步将全部既有测试夹具迁至显式 `Config.AuthSources`（逐用途授权）与 `(SourceInstanceId, SourceGeneration)` 提交，保留全部既有测试名及有效断言。

### 新增第 2 轮专项回归（[HeroKill008Phase2ReviewTest.cpp](../../../Source/HeroKillTests/Private/HeroKill008Phase2ReviewTest.cpp)）

| 用例名 | 覆盖范围与核心断言 |
| --- | --- |
| `HeroKill.HK008.P2R1.StrikeRuleForgery` | `008-P2-R1-01`：种子 9001/9003/9007 及三板斧/无视防具/防伤替换/追杀/闪避后强命加伤/自定义响应白名单全部零变更拒绝（完整 `Snapshot` 对比）+ 合法攻席 1 问闪对照 |
| `HeroKill.HK008.P2R1.DelayedCardForgery` | `008-P2-R1-02`：种子 9004/9008 无来源杀冒充画地/雷、原生与转化矛盾类型、原生冒充他牌名全部零变更拒绝 + 合法转化与同名禁重对照 |
| `HeroKill.HK008.P2R1.SpecialInteractionOpportunity` | `008-P2-R1-03`：种子 9005/9006 无机会分配/攻心/拼点、有机会时自报真实暗手牌 ID、超额分配名单全部零变更拒绝 + 合法攻心猜色退回与合法分配对照 |
| `HeroKill.HK008.P2R1.TrickTargetAndWhitelistForgery` | `008-P2-R1-04`：种子 9101 自报改写、自报免疫、自报五谷优先、自报无懈白名单替换原生资格全部零变更拒绝 + 规则改写与借刀按新持刀席重新锁定武器对照 |
| `HeroKill.HK008.P2R1.FollowupBoundOpportunity` | `008-P2-R1-05`：种子 9103 错机会号零变更拒绝且保留原问、绑定当前请求号的零底牌与转化追杀均成功、单次重放拒绝、预算耗尽正确 `Faulted` 封口 |
| `HeroKill.HK008.P2R1.SourceIdentityStrictness` | `008-P2-R1-06`：缺实例号/缺世代拒绝、旧实例失活再注册同名新实例不得替补、仅授权借刀不可主动出杀、群攻转化限定牌名不符拒绝并保留原问 + 绑定新实例与世代的正向主动杀对照 |

### 原工程五项门禁（第 2 轮）

1. **全中文注释契约**：新增/修改的头文件公开契约与实现说明均使用中文，生产代码不含审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 297 个手写文件，最长 993 行（`HKBattleFlowKernel.cpp` 缩至 938 行，`HKBattleFlowTurns.cpp` 956 行，全部 `< 1000` 行）。摘要：`ERROR 0 / WARN 0 / INFO 41`，无阻断项。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../../../AutomationReports/HK008_P2R2_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/HK008_P2R2"` 退出码 `0`。逐名核对第 1 轮 394 基线（缺 0），新增 6 项，共计 **400/400 全绿**（0 失败、0 漏跑、0 警告），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../../../AutomationReports/HK008_P2R2/index.json) · [运行日志](../../../AutomationReports/HK008_P2R2.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`，仅提交源码、测试与 `CRDocs` 文档。

### 未验证边界

同第 1 轮，限隔离战斗内核与纯内存自动化夹具；旧 `HeroKillBattle.h` 及 174 项既有批准测试零改动。后续 Step M5、正式牌库、UI/实机、Shipping 与[延期项](../../DEFERRED.md)（`M2-D03`～`M2-D05`）沿用原计划，停在 M5 前等待第二段第 2 轮独立 L2 复审。
