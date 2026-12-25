# Step M5｜执行记录（IMPLEMENTATION）· 第 2 轮归档

## 第 2 轮｜Step M5 整改 M5-R1-01～08（统一来源战斗接入、原子配装、概率键、有效花色、B4/B7/B8/B9 与 M2-D03/D04 运行期）· 2026-12-25 · Executor · Review Tier `L2`

按 [REVIEW.md](REVIEW.md) 第 1 轮独立审核意见逐项系统性根治 `M5-R1-01`～`08`，严守“系统性根治与统一入口优先”与单文件 `< 1000` 行红线，新增纯隔离战斗接入单元 [HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) 与 9 项真实战斗反例/对照回归测试（424 → **433**，全绿），未修改 `HeroKillBattle.h` 及 174 项既有批准测试。

### 逐项整改与根治清单（`M5-R1-01`～`08`）

1. **`M5-R1-01`｜多来源、四象限与概率运行时接入真实战斗结算（核销 `M2-D04` 运行期）**
   - **完整开局与配装绑定**：在 [HKBattleFlowTypes.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h) `FHKBattleFlowStartConfig` 新增 `SeatSealLoadouts` 与 `ProbSources`；[HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) `TryStart` 通过 `InitializeStartSealsAndProb` 在影子注册表上原子绑定全席主辅印与概率来源（任一失败整局零副作用拒绝），并在 `!bStartInPlayPhase` 时发出 `G01`/`G02` 完整开局事实，经 `TryAdvancePhase` 自然步入首回合 `Play`。
   - **四象限接入真实战斗**：[HKStrikeFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp)、[HKPrecheckService.cpp](../../../Source/HeroKillCore/Private/Kernel/HKPrecheckService.cpp) 与 [HKBattleFlowTurns.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp) 统一调用 `SealLinkage.ResolveEffectiveSnapshot` 将 `ExtraDistance`（射程）、`ExtraMaxTargets`（目标数）、`EffectiveLimitPerTurn`（经 `FHKSourceRegistry::TryConsumeQuotaWithLimit` 真实放行回合限次）、`EffectiveCostDiscardCount`（强制技能成本隔离）及 `TotalNumericDelta`（伤害/摸牌增量）接入真实攻击与主动技能结算，并在确认期锁值。
   - **真实追加子效果与概率结算**：[HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp) 实现 `ExecuteNextAppendedSubEffectInBattle`（真实执行摸牌、伤、顺次弃牌挂起恢复与回复，严格受根预算与目标存活截断），并将 `EvaluateCombatStrikeDefenseProb`、`EvaluateCombatStrikeEmpowerProb`、`EvaluateCombatPostDamageProb`、`EvaluateCombatGroupTrickProb` 接入 [HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp)、[HKVitalityFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp) 与 [HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp)。
   - **台账与运行期复验**：通过 `HeroKill.M5.R2.01_BattleFourQuadrantAndOpening`、`02`、`03`、`05` 对照迁移台账 M5 直接归属的 17 项（115～130、155）及 S26/S27 运行期、S28B 混合交互，旧例全部保留且通过。

2. **`M5-R1-02`｜主辅印原子配装影子预检与零副作用回滚**
   - [HKSealLinkage.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp) `TryBindSeatLoadoutAtomic` 改用影子 `FHKSourceRegistry` 执行旧绑定卸载（支持 `Merge` 贡献者精准移除 `TryRemoveContributor`）与新批次登记，完整保留每条绑定的 `SameNamePolicy`（`Reject`/`Merge`/`Independent`），任一冲突或后项失败直接丢弃影子副本，原注册表、旧来源及世代、绑定、限次、提交序号与快照零变更；新增 `GetSeatOrphanDiagnostics` 实现孤儿辅印 `InactiveOrphan` 诊断与宿主恢复激活。回归：`HeroKill.M5.R2.02_AtomicLoadoutRollbackAndPolicies`。

3. **`M5-R1-03`｜概率判定键身份隔离、跳过/放弃去重与批内条件推进**
   - [HKProbabilityRuntime.cpp](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp) `MakeJudgmentKey` 纳入 `OwnerSeat`、`SourceInstanceId` 与 `SourceGeneration`（区分跨席同名与重装新世代），同时 `EvaluateHookBatch` 仍按因果钩子阶次（`Precision` 恒先于红/黑杀盾）与稳定业务键排序（不依赖槽位号或实例号）。
   - 新增 `RecordedSkipOrDeclineKeys` 对 `ConditionSkipped` 与 `PlayerDeclined` 按判定键去重防重入双计；批内 `Precision` 成功后实时推进 `LiveCtx.bPrecisionSucceeded = true` 屏蔽后续盾判定；真实战斗中 `StrikeDisarm` 拆末马后重查坐骑屏蔽 `OverlordBow`、`DamageRevenge` 反死来源后重查存活屏蔽 `DamageDisarm`。回归：`HeroKill.M5.R2.03_ProbKeyIdentityAndRealBattleHooks` + `HeroKill.S28C11.01`～`12`。

4. **`M5-R1-04`｜统一有效花色唯一求值路径**
   - [HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) `QueryEffectiveSuit` 统一委托至 `ResolveEffectiveSuitForSeat`，使攻心、四步判定与出杀颜色共用唯一派生路径；[HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) `ResolveEffectiveSuitForSeat` 接入 `Registry` 实时过滤失效/阵亡/多令牌封锁的光环规则，实体牌原花色恒不变。回归：`HeroKill.M5.R2.04_UnifiedEffectiveSuitAllPaths`。

5. **`M5-R1-05`｜B4 暗牌零泄密统一轮询与私密请求序号隔离**
   - [HKNullifyFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp) `StepNullifyFrame` 改为默认 B4 统一公开轮询：仅依据公开状态（存活、手牌数 > 0 或公开无懈授权）询问，绝不窥探暗手牌跳过无牌席，合法无懈选项仅私下下发至当前应答席的 `VisibleRequest.Options`；[HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp) `OpenFlowRequest` 为涉暗手牌窗口分配独立 `NextPrivateRequestSeq`，确保后续公开请求序号零泄露；[HKBattleFlowDiagnostics.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp) 过滤私密预揭示日志。
   - 既有新内核 M4/008/S28C10/M5 测试通过公共测试辅助 [HeroKillFlowTestHelpers.h](../../../Source/HeroKillTests/Private/HeroKillFlowTestHelpers.h) 沿 B4 统一轮询正常放弃无懈；174 项旧批准测试零改动。回归：`HeroKill.M5.R2.05_B4ZeroLeakageAndS28BParity`（双局有无无懈逐席比对视图、请求数、节奏、日志、后续公开序号与私有选项）。

6. **`M5-R1-06`｜B9 响应底牌声明与原子支付统一收口**
   - [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) `ValidateDecisionSubmissionPolicy` 与 `TryCollectAuthorizedResponseBackingCards` 统一拒绝单牌与数组双报、原生提交数组、非法/重复实体、错区及越权转化，并支持可选原生响应白名单。
   - 横向统一收口决斗、借刀、群攻（[HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp)）、出闪（[HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp)）、无懈（[HKNullifyFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp)）与濒死救援（[HKDyingDeathFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp)）：先预演移牌与预算，原子移牌成功后再扣授权、清问与推进计数；借刀同步校验多底牌数组及支付后攻击范围。回归：`HeroKill.M5.R2.06_B9UnifiedResponseAndAtomicPay`。

7. **`M5-R1-07`｜B7/B8 延时移牌窗、拼点原子提交与嵌套特殊交互授权**
   - [HKDelayedFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp) `TryPlaceDelayedTrick` 与 `PassThunder` 均接入 `CommitCardMove(..., true, ...)` 派发 M 族移牌窗（预留预算并先登记 `ProcessedEntityIds` 防恢复重传）。
   - [HKSpecialInteractionFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp) 拼点先预检批移与预算再发 `S12` 并检查发布与 `RecycleSettlementCardsForEvent` 失败封口；`BeginSpecialInteractionInternal` 在内部嵌套调用时继承根预算与父帧、不误拒非出牌阶段/非回合席、不递归 `Advance()`。
   - [HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) `BeginSpecialInteraction` 由规则签发唯一单次授权并传递至子帧，失败时回收未用授权且父游标单次推进。回归：`HeroKill.M5.R2.07_B7B8MovesAndNestedSpecial`。

8. **`M5-R1-08`｜`M2-D03` 全部 12 类真实帧置顶终局清零、回合归属者非终局死亡与 B76/B289 真实反死对照**
   - 新增 [HeroKillM5R2D03RealFramesTest.cpp](../../../Source/HeroKillTests/Private/HeroKillM5R2D03RealFramesTest.cpp)：
     - `HeroKill.M5.R2.08_All12RealFramesTerminalAndMixedStack`：逐类覆盖全部 12 类真实 `EHKFlowFrameKind` 置顶终局与混栈清零、活动池槽归零与旧问拒绝。
     - `HeroKill.M5.R2.09_NonTerminalTurnOwnerDeathAndB76VsB289`：验证回合归属者非终局死亡中断、真实反伤致死后 `B76` 跳过剩余目标 vs 授权单目标 `B289` 继续伤害对照，以及 `B10` 成环拒绝。

### 原工程五项门禁（Step M5 第 2 轮）

1. **全中文注释契约**：新增与修改源码全部中文注释，生产代码零审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 310 个手写文件，最长 993 行（`HKBattleFlowKernel.cpp` 975 行、`HKBattleFlowTurns.cpp` 971 行、新增 `HKBattleFlowSealsAndProb.cpp` 479 行）。摘要：`ERROR 0 / WARN 0 / INFO 41`，无阻断项。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../../../AutomationReports/M5_R2_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/M5_R2"` 退出码 `0`。逐名核对 405 基线（缺 0），累计新增 28 项（R1 19 项 + R2 9 项），共计 **433/433 全绿**（0 失败、0 漏跑、0 警告），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../../../AutomationReports/M5_R2/index.json) · [运行日志](../../../AutomationReports/M5_R2.log)
5. **Git 洁净门禁**：`git diff --check` 退出码 `0`。

### 未验证边界

限本机无头、隔离战斗内核与纯内存自动化夹具；旧 `HeroKillBattle.h` 及 174 项既有批准测试零改动。`M2-D03` 与 `M2-D04` 运行期核销结论交第 2 轮独立 L2 审核者复核裁定；`M2-D04` 跨层持久化与全量等价切流归 Step M6，正式牌库、实机、Shipping 及 `M2-D05` 沿用 [DEFERRED.md](../../DEFERRED.md)。
