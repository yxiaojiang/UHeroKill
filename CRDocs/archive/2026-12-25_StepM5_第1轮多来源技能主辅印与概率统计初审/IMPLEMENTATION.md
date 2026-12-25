# Step M5｜执行记录（IMPLEMENTATION）· 第 1 轮归档

## 第 1 轮｜Step M5 多来源技能/主辅印联动、观察者零泄密与概率统计 · 2026-12-25 · Executor · Review Tier `L2`

本轮起点为 `HK-CORE-008` 第二段归档提交 `46d58fb`（`HK-CORE-008` 终审代码基线 `9000a89`）。遵循[系统性根治与统一入口优先原则](../../README.md)与[正式计划](../../../.claude/Plan.md#L127)，先核对 `FHKSourceRegistry` 来源生命周期、权限与限次共用入口，按单一职责新增三个纯 C++ 隔离内核模块（`HKEffectiveSuit`、`HKProbabilityRuntime`、`HKSealLinkage`），并在 `FHKBattleFlowKernel` 既有共用通道上收口 B3、B4、B6～B10、拼点共同结算（S12/S13、按席 M06/M07）与跨席 `DrawCards` 目标投递，逐行补齐 `28C-11`（12 行）及 `M5` 专项（含 `M2-D03` 与 `M2-D04` 运行期复验），通过五项门禁后交独立 L2 审核。增量差异用 `git diff 46d58fb HEAD`。

### 架构收口与核心改动

1. **统一来源生命周期、多令牌封锁与装备自动绑定（B6）**
   - 在 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) / [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) 开放 `TryDisableSourceByToken` / `TryEnableSourceByToken`，直接复用 `FHKSourceRegistry` 多令牌封锁与解封，跨监听、授权与四象限快照同步生效。
   - 在 [HKBattleFlowTypes.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h) 新增 `EquipListenersByCardId` 与 `EffectiveSuitRules`；在 `CommitCardMove` 与 `TestOnly_MoveCardDirect`（[HKBattleFlowTurns.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp)）统一接入 `SyncEquipmentListenersForCardMove`，实现装备入槽自动绑定监听、卸换失活、重装分配新实例/世代。

2. **B3（L09 死亡专属监听）、B4（零泄密观察者视图）、B7～B10 与拼点共同结算（S12/S13）**
   - **B3**：[HKDyingDeathFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp) 在 `StepDeathFrame` 先判 B83 终局（终局直接截断不派业务窗）；非终局先以同提交序号调用 `Registry.MarkOwnerDead` 生成死亡专属快照，再派发 `L09` 窗口（[HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) 仅豁免 `bDeathExclusive` 历史快照，普通第三方仍须存活），待子树结清后再清理余牌；同步修复跨席 `DrawCards` 监听未设 `DirectAssignHand` 导致误摸入发动者手牌的系统性缺陷。
   - **B4 + 观察者投影**：[HKBattleFlowDiagnostics.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp) `BuildObserverView` 对涉暗手牌窗口（`NullifyRespond`、`CollateralStrikeOrYield`、`PindianSubmitCard`、`GongxinGuessSuit`、`DirectAssignSelect`）向非应答旁观者脱敏隐藏 `OpenRequestResponderSeat`、`OpenRequestKind` 与 `OpenRequestSeq`，并完整填充 `PublicEquipIdsBySeat`、`PublicJudgmentIdsBySeat` 与过滤私密牌号的 `VisibleLogs`。
   - **B7 + 拼点共同结算**：[HKSpecialInteractionFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp) 升级拼点为三步原子流：先发 `S12` 并单批原子移入 `Settlement(FrameEventId)` 派发 `M06`/按席 `M07`，再比较点数（平点 `LastPindianWinnerSeat = INDEX_NONE`）并派发 `S13` 窗口（允许挂起或取走拼点牌），最后仅回收仍留结算区的牌入弃牌堆，不重复计失手。
   - **B8**：在 `EHKFlowListenerAction` 与 `IsSupportedListenerAction` 新增 `BeginTrick` / `BeginSpecialInteraction`，支持监听通过内部私有入口（[HKTrickFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp) `BeginTrickInternal` 等）压入继承根预算的嵌套子帧。
   - **B9**：在 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) 新增 `TryCollectAuthorizedResponseBackingCards` 并接入 [HKTrickResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp) 决斗响应：原生单牌禁多底牌，授权转化支持多底牌整批原子校验（重复/错区/未授权全批拒绝）。
   - **B10**：在 [HKWindowScheduler.h](../../../Source/HeroKillCore/Public/Kernel/HKWindowScheduler.h) / [HKWindowScheduler.cpp](../../../Source/HeroKillCore/Private/Kernel/HKWindowScheduler.cpp) 新增 `ComputeEffectiveSpecialDependencyOrders` 并接入 `StepWindowFrame`：仅对当前窗口内双端均活跃的有效边计算提级（缺席依赖不提级无关后席），同时保留全图成环拒绝。

3. **有效花色纯派生、主辅印四象限联动与统一概率/漏斗运行期（`28C-11` + `S24`/`S25`）**
   - [HKEffectiveSuit.h](../../../Source/HeroKillCore/Public/Kernel/HKEffectiveSuit.h) / [HKEffectiveSuit.cpp](../../../Source/HeroKillCore/Private/Kernel/HKEffectiveSuit.cpp)：纯值派生有效花色与颜色（绝不改实体牌面），接入 `ResolveEffectiveSuitForSeat` 与攻心猜色。
   - [HKProbabilityRuntime.h](../../../Source/HeroKillCore/Public/Kernel/HKProbabilityRuntime.h) / [HKProbabilityRuntime.cpp](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp)：复用 `FHeroKillProbPipeline`、`FHeroKillFunnel` 与三路隔离 `FHeroKillBattleRng`，集中实现 11 组触发单位与资格门禁、按稳定业务键排序防槽位依赖、判定键去重防挂起重掷、`FinalizeDeferredEffect` 延迟唯一结清与零分母既有展示。
   - [HKSealLinkage.h](../../../Source/HeroKillCore/Public/Kernel/HKSealLinkage.h) / [HKSealLinkage.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp)：复用 `FHKSourceRegistry`，实现 1 主印 + N 辅印原子装载（重复主印/Reject 策略零副作用拒绝）、确认期主印等级锁定、四象限（数值/额度费用与强制成本隔离/追加子效果预算与目标阵亡截断/独立辅印）汇总及等价辅槽交换不变性。

### 新增 M5 自动化回归（19 项，405 → 424）

| 文件与用例前缀 | 数量 | 覆盖范围 |
| --- | --- | --- |
| [HeroKillS28C11ProbabilityTest.cpp](../../../Source/HeroKillTests/Private/HeroKillS28C11ProbabilityTest.cpp)（`HeroKill.S28C11.01`～`12`） | 12 | 逐行核销 `28C-11` 12 行验收矩阵（预览/放弃/失效零耗、强命/精准屏蔽盾、混色无色、杀之贪/强化单位、满血吸血/空装杀之卸、先拆末马跳过霸王弓、伤之仇反死跳伤之卸、非杀/自伤 B274、群攻抵消与仿用、自然/强制/目标失效分离、判后挂起不重掷、等价换槽与零分母展示） |
| [HeroKillM5MultiSourceAndObserverTest.cpp](../../../Source/HeroKillTests/Private/HeroKillM5MultiSourceAndObserverTest.cpp)（`HeroKill.M5.*`） | 7 | B3 L09 死亡专属与 B83 终局对照、B4 观察者零泄密与公开装备/判定/日志投影、B6 装备自动绑定与重装新世代、B7 拼点 S12/S13/M07 + B8 嵌套锦囊 + B9 多底牌原子转化 + B10 有效边与成环、有效花色与多令牌封锁、S24/S25 四象限与等价换槽（`M2-D04` 运行期）、`M2-D03` 真实业务帧跨类型混栈/同种请求隔离/终局清零 |

### 原工程五项门禁（Step M5 第 1 轮）

1. **全中文注释契约**：新增与修改源码注释均为中文，生产代码不含审查轮次编号。
2. **静态红线检查**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，扫描 306 个手写文件，最长 993 行（`HKBattleFlowKernel.cpp` 939 行、`HKBattleFlowTurns.cpp` 961 行，全部新增 `Kernel/` 文件均 `< 320` 行）。摘要：`ERROR 0 / WARN 0 / INFO 41`，无阻断项。
3. **UE 5.4.3 编译门禁**：`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出码 `0`，零错误、零警告。[构建日志](../../../AutomationReports/M5_R1_build.log)
4. **无头自动化回归门禁**：`UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/M5_R1"` 退出码 `0`。逐名核对 405 基线（缺 0），新增 19 项，共计 **424/424 全绿**（0 失败、0 漏跑、0 警告），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。[全量报告](../../../AutomationReports/M5_R1/index.json) · [运行日志](../../../AutomationReports/M5_R1.log)
5. **Git 洁净门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`，仅提交源码、测试与 `CRDocs` 文档。

### 未验证边界

限隔离战斗内核与纯内存无头自动化夹具；旧 `HeroKillBattle.h` 及 174 项既有批准测试零改动。`M2-D03` 与 `M2-D04` 运行期核销结论待独立审核者复核裁定；`M2-D04` 跨层持久化与全量等价切流归 Step M6，正式牌库、实机、Shipping 及 `M2-D05` 沿用原计划。
