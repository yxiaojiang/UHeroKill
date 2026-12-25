# HK-CORE-008｜第二段执行记录

## 第 5 轮｜以统一决策提交策略门禁根治 `008-P2-R1-06` · 2026-12-25 · Executor · Review Tier `L2`

本轮起点为第 4 轮送审提交 `1eb0da4`（第二段总基线 `bce0009`，完整 008 基线 `e0ae566`）。写入第 5 轮前已按三轮保留规则将第 2 轮完整归档至 [`../2026-12-25_HK-CORE-008_第二段第2轮整改与送审/INDEX.md`](../2026-12-25_HK-CORE-008_第二段第2轮整改与送审/INDEX.md) 并更新双索引。按用户新增的系统性根治与统一入口优先规则（已写入 [`README.md`](../../README.md) 与 [`RULES.md`](../../RULES.md)）及[第 4 轮独立复审](REVIEW.md) 仅余 1 项 P1（`008-P2-R1-06`），先在 [HeroKill008Phase2R3ReviewTest.cpp](../../../Source/HeroKillTests/Private/HeroKill008Phase2R3ReviewTest.cpp) 新增 `HeroKill.HK008.P2R4.UnifiedDecisionSourcePolicy` 覆盖 9360～9362、9370～9371 及五谷选牌非转化对照，修复前实跑复现 4 组反例全红（14 项失败断言，[红灯报告](../../../AutomationReports/HK008_P2R5Red/index.json) · [日志](../../../AutomationReports/HK008_P2R5Red.log)），随后以统一决策提交策略门禁一次性收口全部 23 类 `EHKFlowRequestKind` 并复跑五项门禁，交第 5 轮独立 L2 复审。本轮增量差异用 `git diff 1eb0da4 HEAD`，第二段完整差异用 `git diff bce0009 HEAD`，完整 008 差异用 `git diff e0ae566 HEAD`。

### 逐项整改摘要

1. **`008-P2-R1-06`｜在唯一决策提交入口 `SubmitDecision` 建立统一策略表门禁，根治各类响应来源字段与转化标志漏检**
   - 在 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 与 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) 新增 `ValidateDecisionSubmissionPolicy` 与按 `EHKFlowRequestKind` 登记的 `FHKDecisionSourcePolicy` 策略表（明确区分：支持实体转化的 6 类请求、支持零底牌授权来源的 3 类请求、动作选择键模式 2 类请求，其余全部 16 类含 `NullifyRespond`、`HarvestPickCard` 等默认按最严格纯原生策略拦截）。
   - 在唯一中央入口 [HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) `SubmitDecision` 写前统一调用 `ValidateDecisionSubmissionPolicy`：
     - **原生无懈（9361/9362）**：`NullifyRespond` 策略不允许转化与显式来源，携带无效来源或 `bUseVirtualConvert=true` 时在预算检查、移牌与清问前零副作用拒绝并保留原问供纯原生改答。
     - **零底牌追杀（9371）**：任何允许转化的请求在无实体底牌（`ChosenEntityCardId == Invalid`）时统一禁止 `bUseVirtualConvert=true`，在清问与扣次前零副作用拒绝并保留原问供合法绑定追杀改答。
     - **跨请求特化标志与放弃提交**：集中拦截跨请求使用 `bUseArmorZeroBacking` / `bIsLvZhiPoisonKill`、同时提交 `OrderedTokens`/`OrderedInstanceIds`、以及放弃提交夹带转化/来源字段。
   - 清理 [HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp)、[HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp) 与 [HKDyingDeathFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp) 中已由统一门禁替代的 65 行零散重复分支，使后续新增决策请求天然复用同一套约束。

### 新增第 5 轮专项回归（[HeroKill008Phase2R3ReviewTest.cpp](../../../Source/HeroKillTests/Private/HeroKill008Phase2R3ReviewTest.cpp)）

| 用例名 | 覆盖范围与核心断言 |
| --- | --- |
| `HeroKill.HK008.P2R4.UnifiedDecisionSourcePolicy` | `008-P2-R1-06`：9360 纯原生无懈成功；9361 无懈附带 `SK_MISSING`/999/1 零变更拒绝并原问改答成功；9362 无懈再加 `bUseVirtualConvert=true` 零变更拒绝并原问改答成功；9370 绑定零底牌追杀成功扣 1 次；9371 零底牌追杀加 `bUseVirtualConvert=true` 零变更零扣次拒绝并合法改答成功；9372 五谷选牌携带多余来源字段零变更拒绝并原问改答成功 |

### 原工程五项门禁（第 5 轮）

1. **全中文注释契约**：本轮新增与修改注释均为中文，生产代码不含审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 298 个手写文件，最长 993 行（`HKBattleFlowKernel.cpp` 缩至 934 行、`HKBattleFlowTurns.cpp` 958 行，全部 `< 1000` 行）。摘要：`ERROR 0 / WARN 0 / INFO 41`，无阻断项。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../../../AutomationReports/HK008_P2R5_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/HK008_P2R5"` 退出码 `0`。逐名核对第 4 轮 404 基线（缺 0），新增 1 项，共计 **405/405 全绿**（0 失败、0 漏跑、0 警告），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../../../AutomationReports/HK008_P2R5/index.json) · [运行日志](../../../AutomationReports/HK008_P2R5.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`，仅提交源码、测试与 `CRDocs` 文档（含规则增补与第 2 轮归档）。

### 未验证边界

同前轮，限隔离战斗内核与纯内存自动化夹具；旧 `HeroKillBattle.h` 及 174 项既有批准测试零改动。后续 Step M5、正式牌库、UI/实机、Shipping 与[延期项](../../DEFERRED.md)（`M2-D03`～`M2-D05`）沿用原计划，停在 M5 前等待第 5 轮独立 L2 复审。

---

## 第 4 轮｜整改第 3 轮剩余 4 项 P1 · 2026-12-25 · Executor · Review Tier `L2`

本轮起点为第 3 轮送审提交 `e64a7c8`（第二段总基线 `bce0009`，完整 008 基线 `e0ae566`）。写入第 4 轮前已按三轮保留规则将第 1 轮完整归档至 [`../2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/INDEX.md`](../2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/INDEX.md) 并更新双索引。按[第 3 轮独立复审](REVIEW.md) 4 项 P1 意见（`008-P2-R1-03`、`008-P2-R1-06`、`008-P2-R3-01`、`008-P2-R3-02`），先在 [HeroKill008Phase2R3ReviewTest.cpp](../../../Source/HeroKillTests/Private/HeroKill008Phase2R3ReviewTest.cpp) 补齐 4 组失败反例并复现 0/4 全红（[修复前红灯报告](../../../AutomationReports/HK008_P2R4Red/index.json) · [日志](../../../AutomationReports/HK008_P2R4Red.log)），随后修复四项根因并复跑五项门禁，交第 4 轮独立 L2 复审。本轮增量差异用 `git diff e64a7c8 HEAD`，第二段完整差异用 `git diff bce0009 HEAD`，完整 008 差异用 `git diff e0ae566 HEAD`。

### 逐项整改摘要

1. **`008-P2-R1-03`｜特殊交互单次机会绑定回合窗口，窗口结束自动失活**
   - 在 [HKSourceRegistry.h](../../../Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h) 为 `FHKSourceRegistrationSpec` 新增 `BoundTurnNumber`，在 [HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp)（开局注册）与 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp)（`TestOnly_RegisterAuthSource`）为单次特殊交互机会（`SpecialPindian` / `SpecialGongxin` / `SpecialDirectAssign`）自动绑定当前回合号。
   - 在 [HKSpecialInteractionFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp) 实现 `ExpireSpecialInteractionOpportunities()` 并在 [HKBattleFlowTurns.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp) 的 `TryEndPlay` 与 `RotateToNextAliveTurnOwner` 调用，使离开出牌/结束回合时未使用的单次特殊交互许可立即失活；`BeginSpecialInteractionInternal` 同步校验 `BoundTurnNumber == TurnNumber`。

2. **`008-P2-R1-06`｜原生与转化路径分流前统一校验来源字段与动作一致性**
   - 在 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) 新增 `HasExplicitSourceFields`，覆盖全部 6 条响应路径：群攻响应（[HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp)）、决斗出杀（`HKTrickResolve.cpp`）、借刀内杀（`HKTrickResolve.cpp`）、攻击出闪与防具判定闪（[HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp)）、闪避后追杀/强行命中（`HKStrikeResolve.cpp`，保留合法动作键 `FollowupSlash`/`ForceHit`）及濒死求药/鸩杀/谪仙（[HKDyingDeathFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp)）。原生提交携带多余或错误来源字段一律零变更拒绝并保留原问供合法改答。

3. **`008-P2-R3-01`｜原生、转化及授权零底牌救援按生效药定义统一预检与回复**
   - 在 [HKDyingDeathFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp) `HandleDyingDecision` 中：原生药按实体牌定义、转化药与授权零底牌救援统一按生效药定义（`CARD_PEACH`）核验 `bEnabled` 与 `Heal`；禁用或 `Heal == 0` 在支付底牌与消耗授权次前零变更拒绝并保留原问，合法时按生效定义回复；谪仙作为固有自救能力不受药牌定义阻断。

4. **`008-P2-R3-02`｜拒绝通用锦囊名 `CARD_TRICK` 自选效果，由受信来源或实体唯一确定规则**
   - 在 [HKTrickFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp) 移除 `TryResolveAuthorizedKindRule` 通用回退，新增 `TryResolveAuthorizedConcreteTrick`：零底牌与转化路径仅接受具体锦囊牌名或仅允许单一具体牌名的受信来源，拒绝无法唯一确定效果的通用声明 `CARD_TRICK`（零变更、零扣次）；保留原生单实体牌传 `CARD_TRICK` 时按实体牌定义解析与明确具体牌名转化。
   - 同步将 [HeroKillM4MigrationRegressionTest.cpp](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp)、[HeroKillM4ReviewHardeningTest.cpp](../../../Source/HeroKillTests/Private/HeroKillM4ReviewHardeningTest.cpp) 与 [HeroKillS28C10JudgeNullifyTrickTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp) 中 3 处使用默认 `CARD_TRICK` 的测试夹具明确为具体生效牌名，保留全部原有测试名与有效断言。

### 新增第 4 轮专项回归（[HeroKill008Phase2R3ReviewTest.cpp](../../../Source/HeroKillTests/Private/HeroKill008Phase2R3ReviewTest.cpp)）

| 用例名 | 覆盖范围与核心断言 |
| --- | --- |
| `HeroKill.HK008.P2R3.SpecialOpportunityTurnExpiry` | `008-P2-R1-03`：种子 9350 当场使用成功；9351 推进完整双席回合后旧单次机会（覆盖分配/拼点/攻心三种）零变更拒绝；9352 新回合新签发机会成功 |
| `HeroKill.HK008.P2R3.ExplicitSourceOnNativeResponse` | `008-P2-R1-06`：种子 9341 群攻原生杀及决斗、出闪、追杀（保留 `FollowupSlash` 合法动作键）、借刀、救援原生提交附带错误/多余来源字段全部零变更拒绝且原问可合法改答 |
| `HeroKill.HK008.P2R3.RescueEffectiveCardDefinition` | `008-P2-R3-01`：种子 9300 底牌 Heal=3/生效药 Heal=1 转化仅回 1；9301 生效药 Heal=2 零底牌回 2；9302 生效药 Heal=0 时转化/零底牌/原生药均在支付扣次前零变更拒绝并保留原问，谪仙对照成功 |
| `HeroKill.HK008.P2R3.GenericTrickNameRejection` | `008-P2-R3-02`：种子 9310/9311/9312 通用名 `CARD_TRICK` 转化摸牌/转化伤害/零底牌伤害全部零变更零扣次拒绝；原生实体牌与明确 `CARD_DUEL` 转化对照成功 |

### 原工程五项门禁（第 4 轮）

1. **全中文注释契约**：本轮新增与修改注释均为中文，生产代码不含审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 298 个手写文件，最长 993 行（`HKBattleFlowKernel.cpp` 947 行、`HKBattleFlowTurns.cpp` 957 行，全部 `< 1000` 行）。摘要：`ERROR 0 / WARN 0 / INFO 41`，无阻断项。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../../../AutomationReports/HK008_P2R4_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/HK008_P2R4"` 退出码 `0`。逐名核对第 3 轮 400 基线（缺 0），新增 4 项，共计 **404/404 全绿**（0 失败、0 漏跑、0 警告），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../../../AutomationReports/HK008_P2R4/index.json) · [运行日志](../../../AutomationReports/HK008_P2R4.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`，仅提交源码、测试与 `CRDocs` 文档（含第 1 轮归档）。

### 未验证边界

同前轮，限隔离战斗内核与纯内存自动化夹具；旧 `HeroKillBattle.h` 及 174 项既有批准测试零改动。后续 Step M5、正式牌库、UI/实机、Shipping 与[延期项](../../DEFERRED.md)（`M2-D03`～`M2-D05`）沿用原计划，停在 M5 前等待第 4 轮独立 L2 复审。

---

## 第 3 轮 · 2026-12-25 · Executor · Review Tier `L2`

本轮基线 `4dc4aa1`。按 [REVIEW](REVIEW.md) 复查六项，扩展 [原六项测试](../../../Source/HeroKillTests/Private/HeroKill008Phase2ReviewTest.cpp)，保留原测试名与断言。修复前运行 `StartsWith:HeroKill.HK008.P2R1`，6 项中 3 项失败，进程退出 255。种子 9001 原生杀冒充闪，9101 无效来源回退原生锦囊，9108 转化杀自报颜色且限次未扣。[报告](../../../AutomationReports/HK008_P2R3Red/index.json) · [日志](../../../AutomationReports/HK008_P2R3Red.log)

- [攻击](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp)拒绝自报颜色与错误生效牌名，兼容通用杀名，按实体或转化后的定义取伤害。 [锦囊](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp)显式声明来源时必须通过授权。
- [授权](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp)要求非空键与实例、世代匹配，统一处理合法提交的计次和单次失活。监听派发保持原扣次时点。新增整局限次、群攻原问改答及回合扣次断言。
- [特殊交互](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp)只接受单次机会，迁移拼点、攻心、分配夹具。补常驻来源拒绝及分配重放断言。两项补充断言随修复后全量运行。

### 五项门禁

1. 核对本轮新增注释均为中文，生产源码无新增审查编号。
2. `Tools/Scripts/StaticGuard.bat` 退出 0，297 文件最长 993 行。末两行摘要

```text
[静态红线] ERROR 0 / WARN 0 / INFO 41
[静态红线通过] 无阻断项。
```

3. `D:/Ga/UEEngine/UnrealEngine-5.4.3-release/Engine/Build/BatchFiles/Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出 0，MSVC 14.38.33145，SDK 10.0.19041.0，零错零警。[构建](../../../AutomationReports/HK008_P2R3_build.log)
4. `UnrealEditor-Cmd.exe D:/TEmp/HeroKill/HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/HK008_P2R3"` 退出 0。与第 2 轮逐名比对 400 个唯一名称完全一致，全部成功，0 失败、漏跑、警告，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[报告](../../../AutomationReports/HK008_P2R3/index.json) · [日志](../../../AutomationReports/HK008_P2R3.log)
5. `git diff --check`、`git diff --cached --check` 通过，`git status --short -uall` 核对源码、测试与交接文档。Git 提示用户级 ignore 文件权限及部分文件换行转换。

验证限隔离内核与编辑器无头夹具。正式牌库、实机、Shipping 和 [延期项](../../DEFERRED.md) 按原计划承接。待独立 L2 复审，M5 由用户另行启动。

---

> 第 2 轮执行记录（`4dc4aa1`）已按三轮保留规则完整归档至 [`../2026-12-25_HK-CORE-008_第二段第2轮整改与送审/INDEX.md`](../2026-12-25_HK-CORE-008_第二段第2轮整改与送审/INDEX.md)。
> 第 1 轮执行记录（`181516b`）已按三轮保留规则完整归档至 [`../2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/INDEX.md`](../2026-12-25_HK-CORE-008_第二段第1轮A6权限B1B2与A7初审/INDEX.md)。
