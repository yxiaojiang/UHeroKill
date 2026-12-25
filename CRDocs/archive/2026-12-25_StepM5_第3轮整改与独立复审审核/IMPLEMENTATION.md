# Step M5｜执行记录（IMPLEMENTATION）· 第 3 轮归档

## 第 3 轮｜Step M5 整改 M5-R1-01、03、05～08（开局事实顺序、概率结算、暗牌令牌隔离、底牌约束、末牌拼点与 12 类真实帧置顶证据）· 2026-12-25 · Executor · Review Tier `L2`

按 [REVIEW.md](REVIEW.md) 第 2 轮独立复审意见整改全部 6 项未结 P1（`M5-R1-01`、`03`、`05`～`08`），保留已核销项 `M5-R1-02`、`M5-R1-04` 与既有 433 项测试零缺失，新增 6 项专项验收回归（433 → **439** 全绿），顺手根治两处隐藏真 Bug（`S13` 误将 `FrameEventId` 传入 `ExplicitDamageId` 阻断结算区取牌、`ReleasePoolSlot` 遗漏 `VitalityLoseHp` 池槽释放）。

### 逐项整改与根治清单

1. **`M5-R1-01`｜开局事实顺序、主动技能预检提交、监听额度联动与动态光环封锁（`M2-D04` 运行期对照）**
   - **原子开局与 G01～G05 严格顺序**：在 [HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) 新增 `PrepareOpeningStateAndFacts` 并在 [HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) `TryStart` 提交前统一调用：`Config.ActiveSkills` 改为在 `LocalRegistry` 上预检注册（空名/越界/同名冲突整局零副作用拒绝）；完整开局（`!bStartInPlayPhase`）按目录顺序产出 `G01` → `G02` → `G03`（保留 `DealRes.Projections` 全部实得首手明细与原批次号 `1`）→ `G04` → `G05`。
   - **统一监听限次快照**：在 [HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) 新增 `GetEffectiveTurnLimitForInstance` 与 `HasAvailableQuotaWithSeals`，接入 [HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) 的候选筛选、实时重验与 `TryConsumeQuotaWithLimit`，使监听与主动技能共用 `SealLinkage.ResolveEffectiveSnapshot` 的限次与强制成本隔离规则。
   - **实测与回归**：[HeroKill.M5.R3.01_OpeningOrderActiveSkillsAndAuraLock](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp) 验证 G01～G05 顺序与 `G03` 明细、空名/重复主动技整局拒绝、实发 `SK_OPT`（弃 1 摸 1 + 额外限次第 2 发）与强制 `SK_MAND`（成本隔离零弃牌）、监听额度联动主辅印（基础 1 + 辅印 1 = 2 次摸牌），以及动态花色光环双令牌封锁/半解封/全解封全链。

2. **`M5-R1-03`｜强化逐有效命中目标、群攻按牌种匹配加威力、延迟结清与同组重复拒绝**
   - **强化（`Empower`）**：从 [HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp) 命中前移出，改为防伤替代判定之后、实伤之前按每个有效命中目标（`PerTargetItem`，新增 `FHKStrikeTargetItem::bEmpowerProbEvaluated`）独立判定一次并原笔加伤；防伤锁定跳过不耗技能流。
   - **群攻（狼烟/万箭）**：在 `FHKProbSourceSpec`（[HKProbabilityRuntime.h](../../../Source/HeroKillCore/Public/Kernel/HKProbabilityRuntime.h)）新增可选 `RequiredEffectiveCardId`；[HKTrickFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp) 同步兼容正式牌名 `CARD_BEACON_FIRE` / `CARD_ARROW_BARRAGE`；`EvaluateCombatGroupTrickProb` 按牌种严格匹配并将成功结果累加至 `Ctx.DerivedAmount`，[HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp) 群攻伤害改读 `FMath::Max(1, Ctx->DerivedAmount)`。
   - **延迟结清与伤后移牌派窗**：`EvaluateCombatPostDamageProb` 改为按 `(FrameIdx, PoolIdx, PoolGen)` 重取池槽防止扩容悬垂，全阶段（0～4）启用 `bDeferEffectFinalize = true`；伤后移牌（`StrikeDisarm` / `OverlordBow` / `DamageDisarm`）统一 `CommitCardMove(..., true, ...)` 派窗并校验写点结果；子帧（含 `DamageRevenge`）挂起期间不提前记 `EffectsApplied`，恢复后通过 `PendingDeferredProbKeys` 唯一结清一次（杀伤来源致死的反伤子帧正常入账生效）。
   - **同组重复拒绝与显式来源校验**：新增统一入口 `TryBindAndValidateProbSource`（同时收口 `InitializeStartSealsAndProb` 与 `TryRegisterCombatProbSource`）：拒绝空名/非法等级/越界万分比、拒绝同席同组重复（`GroupCardTrigger` 允许按不同显式牌种独立登记），并对非零 `SourceInstanceId` 严格核验存在性、活跃/存活、席位、技能名、世代与可用限次；[HKProbabilityRuntime.cpp](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp) `Precision` 门禁同步检查 `Ctx.bPrecisionSucceeded` 做纵深防重。
   - **回归**：[HeroKill.M5.R3.02_ProbEmpowerGroupDeferAndValidation](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp)（叠加既有 `S28C11.01`～`12` 与 `R2.03`）。

3. **`M5-R1-05`｜暗牌私密令牌与公开盲选令牌彻底隔离**
   - 在 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) / [HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) 新增独立 `NextPrivateOpaqueToken`（起值 `10000001ULL`）；[HKNullifyFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp) 私有选项改用 `NextPrivateOpaqueToken++`，与 `SequentialDiscardSelect` 等公开盲选令牌 `NextOpaqueToken` 彻底分离，保证有无暗无懈绝不偏移旁观者所见令牌且旧令牌恒拒绝。
   - **回归**：[HeroKill.M5.R3.03_HiddenTokenIsolationAndPublicViews](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp)（双局逐项断言令牌 `9001 == 9001`、公开请求序号、可见日志、公开装备内容严格一致及旧令牌拒绝）。

4. **`M5-R1-06`｜统一底牌数量与牌面约束（含追杀）**
   - 在 `FHKSourceRegistrationSpec`（[HKSourceRegistry.h](../../../Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h)）新增 `MinBackingCards`、`MaxBackingCards`、`RequiredBackingSuit`、`RequiredBackingColor`、`bAllowBackingFromEquipment`；在共用收集器 `TryCollectAuthorizedResponseBackingCards`（[HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp)）统一校验上下限（转化未显式设置上限时默认至多 2 张）、装备区许可与有效花色/颜色（复用 `ResolveEffectiveSuitForSeat`）。
   - [HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp) `StrikeAfterDodgeChoice` 追杀分支统一收口至 `TryCollectAuthorizedResponseBackingCards`，覆盖决斗、借刀、闪、群攻、无懈、救援与追杀全链路。
   - **回归**：[HeroKill.M5.R3.04_BackingCountAndSuitConstraints](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp)（双牌来源交 1/2/3 张、默认上限拒 3 张、拒绝后保留请求/手牌/零扣次）。

5. **`M5-R1-07`｜末牌拼点恢复分离与 `S13` 结算区取牌真 Bug 修复**
   - [HKSpecialInteractionFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp) `StepSpecialInterFrame` 仅在 `Step == 0U && (!Ctx->bActorSubmitted || !Ctx->bTargetSubmitted)` 时检查 `CanStartPindian`，已提交共同移牌后的空手恢复继续执行 `S13` 揭示与余牌回收各一次。
   - **真 Bug 修复**：`S13` 的 `PublishSingleFact` 第 9 参数误将 `FrameEventId` 写入 `ExplicitDamageId`，导致 `ResolveSettlementOwnerEventId` 返回 `0ULL`、`ClaimSettlementBaseCard` 在 `S13` 无法取走拼点牌；已修正为 `0ULL`。
   - **回归**：[HeroKill.M5.R3.05_LastCardPindianAndS13Claim](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp)（末牌 `M07` 挂起放弃后 `S13=1`、弃堆 `=2`；`S13` 监听取走 1 张后弃堆仅回收剩余 1 张）。

6. **`M5-R1-08`｜全部 12 类真实帧逐类置顶终局证据、池槽泄漏修复与 B6/B10 对照（`M2-D03`）**
   - **真 Bug 修复**：`ReleasePoolSlot`（[HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp)）遗漏 `EHKFlowFrameKind::VitalityLoseHp` 分支，导致终局/故障清理时活动池槽残留为 1；已补齐至 `DamagePool.Release` 并同步 `TestOnly_IsPoolSlotValid`。
   - **测试辅助与位置均衡**：在 [HKBattleFlowDiagnostics.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp) 放置只读/终局探针辅助（同时将 `HasAnyNullifyAuthSource` 与 `IsSecretHandRequestKind` 归入该文件，确保全部手写文件严格 `< 1000` 行）。
   - **回归**：[HeroKill.M5.R3.06_ExactTopFrameTerminal12AndB6B10](../../../Source/HeroKillTests/Private/HeroKillM5R3VerificationTest.cpp) 对全部 12 类 `EHKFlowFrameKind` 逐一断言**终局前栈顶精确种类**，并核验终局胜负、`FrameStackDepth == 0`、`ActiveContextSlotCount == 0`、`!HasOpenRequest()`、无待消费子结果、无挂起续点、禁止擅自清区与旧问拒绝；补齐 B6 实际装卸重装世代 `1→2` 及 B10 反序合法依赖与成环拒绝。

### 隔离副本 `HeroKill.AuditR2` 反例复跑结果

在保留审核者原用例不改的前提下，将最新 `Source/HeroKillCore` 同步至 `Temps/M5R2AuditProbe`（刷新时间戳强制重编，`PROBE_BUILD_EXIT=0`）并复跑 `StartsWith:HeroKill.AuditR2`（[探针报告](../../../AutomationReports/M5_R3_Probe/index.json) · [探针日志](../../../AutomationReports/M5_R3_Probe.log)）：
- **`HeroKill.AuditR2.Counterexamples` → `Success`**（暗牌令牌 `9001 == 9001`、双牌转化拒收 3 张且保留手牌 3、单目标精准只判 1 次，3 条原失败断言全部转绿）。
- **`HeroKill.AuditR2.Lifecycle`**：
  - 末牌拼点 + `M07` 挂起恢复（`S13 == 1`、`DiscardPile == 2`）**通过**。
  - 完整开局（`G03 == 1`）**通过**。
  - 第 746 行 `双精准开局`（同席注册两个不同 `SkillId` 的 `EHKProbHookKind::Precision`）按 [MAPPING.md#L76](../../../PlanDocs/HK-CORE-006/MAPPING.md#L76)“同组重复拒绝”规则在开局预检被拒绝（此即审核意见要求的“先按同组重复拒绝规则核定注册合法性”，未篡改副本原用例）。

### 原工程五项门禁（Step M5 第 3 轮）

1. **全中文注释契约**：新增与修改源码全部中文注释，生产代码零审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 311 个手写文件，最长 993 行（`HKBattleFlowSealsAndProb.cpp` 980 行、`HKBattleFlowTurns.cpp` 972 行、`HKBattleFlowKernel.cpp` 938 行、`HKBattleFlowCardIO.cpp` 931 行）。摘要：`ERROR 0 / WARN 0 / INFO 43`。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../../../AutomationReports/M5_R3_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/M5_R3"` 退出码 `0`。逐名核对上轮 433 项（`MISSING=0`, `ADDED=6`），共计 **439/439 全绿**（0 失败、0 警告、0 漏跑），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../../../AutomationReports/M5_R3/index.json) · [运行日志](../../../AutomationReports/M5_R3.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`。

### 未验证边界

限本机无头、隔离战斗内核与纯内存自动化夹具；`HeroKillBattle.h` 及 174 项既有批准测试零改动。`M2-D03` 与 `M2-D04` 运行期核销结论交第 3 轮独立 L2 审核者复核裁定；`M2-D04` 跨层持久化与切流归 Step M6，正式牌库、实机、Shipping 及 `M2-D05` 沿用 [DEFERRED.md](../../DEFERRED.md)。
