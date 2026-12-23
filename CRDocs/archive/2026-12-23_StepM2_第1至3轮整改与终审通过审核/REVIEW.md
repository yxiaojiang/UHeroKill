# 独立审核记录（REVIEW）

## 第 3 轮｜Step M2（`HK-CORE-007`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／基线提交 `496fcf7`，复审对象为第 3 轮整改后的完整工作树（12 个已跟踪修改文件 + 22 个未跟踪 M2 新源码/测试文件）。
- **结论**　**`APPROVED`**（`0 P0 / 0 P1 / 0 单列 P2`）。第 2 轮剩余 3 项 P1（`M2-R1-03`、`M2-R1-04`、`M2-R1-05`）全部复核通过并核销为 **`RESOLVED`**（第 1 轮全部 8 项 P1 `M2-R1-01`～`08` 均已闭环）。五项硬门禁独立实测全绿（265/265），跨阶段真实业务承接与 Shipping 实编边界已同步登记 [`DEFERRED.md`](DEFERRED.md)（`M2-D01`～`M2-D05`）。
- **审核依据**　[正式计划 M2](../.claude/Plan.md#L101-L104)、[007 终审及 007-R3-01 / N1～N4](../PlanDocs/HK-CORE-007/REVIEW.md)、[逐名迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[006 目录/契约](../PlanDocs/HK-CORE-006/CATALOG.md) 与 [28C-01](../PlanDocs/HK-CORE-006/Steps/28C-01.md)～[05](../PlanDocs/HK-CORE-006/Steps/28C-05.md)。

### 1. 第 2 轮剩余 3 项 P1 逐项核销复核

| 问题 ID | 第 3 轮结论 | 独立代码与测试复核摘要 |
| --- | --- | --- |
| `M2-R1-03` | **`RESOLVED`** | 1. **同名策略双边校验**：[TryRegisterInternal:158-167](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L158-L167) 与 [TryReplaceAnchorInternal:251-260](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L251-L260) 均同步检查 `Existing.Spec.SameNamePolicy` 与新来者策略，`Reject` 优先、策略不一致（如 `Merge` vs `Independent`）一律拒绝，且换槽失败零状态变更与零日志写入；[03.04:109-180](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L109-L180) 完整覆盖注册绕过与同槽替换绕过。<br>2. **死亡专属快照精确锚定**：[EvaluateInstanceForFact:572-574](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L572-L574) 与 [CollectCandidatesReferenceFullScan:699-701](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L699-L701) 均将死亡快照精确锁定至 `Fact.Participants.AffectedSeat == OwnerSeat && Fact.CommitSeq == Inst.DeathSnapshotCommitSeq`；[03.07:255-275](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L255-L275) 双向验证不误匹配后续他人死亡或错提交号。<br>3. **三条新内核贯通实测**：[TestOnly_RegisterMidMatchSource:635-643](../Source/HeroKillCore/Private/Kernel/HKControlledNestingRouter.cpp#L635-L643) 补齐默认 `EFF_NOOP` 行为；[03.13:468-575](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L468-L575) 在 `FHKAtomicKernel` 中实际贯通验证：① 死亡专属不误匹配他人死亡、自身死亡恰执行 1 次并标消费、二次同锚定 `L09` 不复发；② 四投影包挂起于 `H07` 中途注册 `H09` 装备不追认同包、对后续独立 `H09` 正常执行 1 次；③ `LimitPerTurn=1` 首次执行扣减额度后二次独立事实被额度拦截。 |
| `M2-R1-04` | **`RESOLVED`** | 1. **选序菜单实时可执行过滤**：[HKWindowScheduler.cpp:179-314](../Source/HeroKillCore/Private/Kernel/HKWindowScheduler.cpp#L179-L314) 新增携带 `IsExecutableFn` 谓词的 `NeedsOwnerOrderChoice` / `TryApplyOwnerOrderChoice` 重载（保留原签名为兼容委托），仅将当前实时可执行的同席同级可选项纳入菜单与重排子集，暂缺费用项原位保留为 `Pending` 且回写游标与匹配槽数严格一一对应；[StepAtomicWindow:185-193](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L185-L193) 与 [SubmitDecision:238-248](../Source/HeroKillCore/Private/Kernel/HKControlledNestingRouter.cpp#L238-L248) 统一传入 `RecheckCandidateRealtime`。<br>2. **新内核三条贯通实测**：[04.05:193-273](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L193-L273) 实测同级 1 可付 + 1 暂缺（`RequiredCostCards=1`，初始 0 牌）不误弹选序、挂起补牌后原暂缺项重验执行，并实测 2 可付 + 1 暂缺仅列 2 项且顺位提交生效；[04.06:290-338](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L290-L338) 实测中途条件失效与席位死亡跳过后继且零弹窗、零扣费、零扣额度；[04.07:355-386](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L355-L386) 实测技能内主效果段 0 与追加效果段 0 放弃后均跳过不执行，后续段各执行 1 次。 |
| `M2-R1-05` | **`RESOLVED`** | 生产代码第 2 轮已确认无缺陷；本轮改写的 [05.06:246-302](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L246-L302) 让父技能段 0 发射子事实并返回消费后停于段 1 技能内确认，在非空活栈（`FrameStackDepth == 2`、`OpenRequestFrameKind == SkillTrigger`、`SourceEventId == LiveParentId`）上直接调用 [TryDeliverChildResult:510-540](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L510-L540)，真实命中并实测：① 重复交付已消费子号命中 `ExpectedChildEventId == 0ULL` 拒绝且返回非空诊断；② 错父号（`999999`）与非栈顶根帧（`1`）命中 `Parent.EventId != TargetParentEventId` 拒绝且返回非空诊断；③ 拒绝后内核保持 `InProgress` 且栈深仍为 `2`，合法恢复父帧后段 0 / 子技能 / 段 1 均恰执行 1 次、无重复推进。 |

### 2. 跨阶段承接边界登记与非阻塞备注

- **跨阶段承接边界（已登记 [`DEFERRED.md`](DEFERRED.md)）**：按 `007-R3-01` 严禁以受控事实冲抵真实业务，已将 5 项跨阶段核销边界正式登记为 `M2-D01`（`S11.Intent/Outcome` 真实出牌/结算区/轮限双空 → **M3**）、`M2-D02`（`S19A.R4/R5` 真实杀/锦囊白名单标点与嵌入 `U+0000` 诊断边界 → **M4**）、`M2-D03`（`05.16/18/22/23` 真实业务帧 → **M4/M5**）、`M2-D04`（`S26/S27` 真实运行期概率/四象限与跨层持久化 → **M5/M6**）与 `M2-D05`（`05.26` Shipping 独立打包剔除测试注入 → **Step 39**）。
- **非阻塞 P2 备注（延续第 2 轮，可在 M3 顺手清理，不阻断本步通过）**：① `HKAtomicCatalog.cpp` 部分 `ImplementedInKernel` 的 `WritePointOwner` 文本对齐真实方法名；② `HKAtomicEventModel.cpp:109` 顺手覆盖直接构造 `H08/H09/H10` 的 `Amount > 0` 校验；③ `HeroKillSkillEffects.cpp` 的 `DoesSkillConsumeNumericParam` 可进一步直接委托回调重载；④ `HKSourceRegistry.cpp` UTF-8 精确行数为 792 行（`< 800` 红线，接近 800 行余量，后续 M3/M4 扩充来源注册能力前先评估拆分）。

### 3. 第 3 轮独立复核证据

| 检查 | 独立结果 |
| --- | --- |
| `Tools/Scripts/StaticGuard.bat` | 退出码 `0`，扫描 243 个手写文件，最长 993 行（`HeroKillS19ARegressionTest.cpp`），`ERROR 0 / WARN 0 / INFO 38`；`Kernel/` 21 个 `.h/.cpp` 文件按 UTF-8 精确行数统计全部 `< 800` 行（最长 `HKSourceRegistry.cpp` 792 行，其次 `HKKernelWritePoints.cpp` 780 行、`HKCombatKernel.cpp` 727 行、`HKControlledNestingKernel.cpp` 720 行）。 |
| `Tools/Scripts/BuildEditor.bat` | 退出码 `0`，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，`HeroKillEditor Win64 Development`，`Target is up to date`（1.89s），0 错 0 警。 |
| `Tools/Scripts/RunHeadlessTests.bat` | 退出码 `0`，[独立报告](../AutomationReports/Run_20261223_163434_70b2bb/index.json) `succeeded=265, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，全部 265 项 `Success`。 |
| 逐名对账 | 对批准 M1 [182 项报告](../AutomationReports/Run_20261223_143641_fdc217/index.json) 缺失 `0`、新增 `83`；对第 3 轮[执行者报告](../AutomationReports/Run_20261223_162445_daf81e/index.json) 与第 2 轮[独立报告](../AutomationReports/Run_20261223_161102_a8dbc5/index.json) 双向差异均为 `0`；`S28C01`～`05` 分别 `10/12/13/14/28`（77 行）、`M2` `6`；`HeroKill.S19B.Fuzz.RandomActionsInvariant` 在列且 `Success`。 |
| Git 与洁净度 | `git diff --check`、`git diff --cached --check` 均退出码 `0`；22 个未跟踪源码/测试文件行尾空白检查 `0` 命中；`HeroKillBattle.h` 与全部 174 项旧测试零改动，无构建脏产物。 |

**边界**　本轮仅执行只读代码审查与独立五项硬门禁复跑，未修改任何源码或测试代码；`APPROVED` 仅覆盖 `STATUS.md` 声明的 Step M2 范围与实测证据，跨阶段真实业务核销与 Shipping 实编维持 [`DEFERRED.md`](DEFERRED.md) 登记边界。活动区累计 3 轮（`<= 3`），暂无需归档；开启 Step M3 前须先归档 Step M2 全部活动记录。

**下一步交接提示词**　`采纳 Step M2 第 3 轮 L2 终审通过结论：提交 Step M2 独立 Git 提交，按 Rules.md 刷新 .claude/SessionBrief.md、.claude/Plan.md 与相关 contexts，并在启动 Step M3 前将本步 CRDocs 完整归档至 CRDocs/archive/。`

---

## 第 2 轮｜Step M2（`HK-CORE-007`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／基线提交 `496fcf7`，复审对象为第 2 轮整改后的完整工作树（12 个已跟踪修改文件 + 22 个未跟踪 M2 新源码/测试文件）。
- **结论**　`REJECTED`（0 P0 / **3 P1 OPEN** / 0 单列 P2）。第 1 轮 8 项 P1 中 **5 项核销（`M2-R1-01/02/06/07/08` → `RESOLVED`）**，**3 项残留具体代码逻辑缺陷或关键验收路径未实际触发（`M2-R1-03/04/05` → `OPEN`）**。五项硬门禁独立实测全绿（265/265），阻断项均属 L2 尺度内的新内核运行时逻辑缺陷与未执行测试契约，补齐体量较小。
- **审核依据**　[正式计划 M2](../.claude/Plan.md#L101-L104)、[007 终审及 007-R3-01 / N1～N4](../PlanDocs/HK-CORE-007/REVIEW.md)、[逐名迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[006 目录/契约](../PlanDocs/HK-CORE-006/CATALOG.md) 与 [28C-01](../PlanDocs/HK-CORE-006/Steps/28C-01.md)～[05](../PlanDocs/HK-CORE-006/Steps/28C-05.md)。

### 1. 第 1 轮问题逐项核销总览

| 问题 ID | 第 2 轮结论 | 复核摘要 |
| --- | --- | --- |
| `M2-R1-01` | **`RESOLVED`** | `ValidateCatalogEntries` 逐字段校验 `Moment/Family/Category/Unit/WritePointOwner`；`01.01/06/07/08/10` 独立解析 `CATALOG.md`/`MAPPING.md`/`TRACE.md`（修正天狼→变法）；`TryParseBusinessTiming` 补齐 `BeforeStrikeDamage`/`AfterStrikeDefended`/`ActivePlayPhase`/`AfterDealDamage`/`AfterTakeDamage` 并由 `02.08` 实测；`EHKWritePointStatus` 区分三类接入状态。 |
| `M2-R1-02` | **`RESOLVED`** | 新增不可变封装 `FHKFrozenAtomicFact`；`TryBuildBusinessFact` 补齐 M 族源/目的个人区与公共区双向归属校验，`TryBuildControlledTestFact` 补负席位与无源校验；`ExpandUnitIndicesForFact` 接入注册表与调度器，`02.06/03.10/04.03` 验证 2 点伤害按点（2 机会）vs 按笔（1 机会）与同来源多点选序。 |
| `M2-R1-03` | **`OPEN`（收敛）** | 原子换槽、查/记禁订阅、独立全扫参照、合并行为不覆写均已修复；但仍留 2 处源码逻辑缺陷（同名策略未校验既有来源 `Reject`、死亡快照 `CommitSeq >=` 跨后续他人死亡误匹配）及 3 条核心贯通路径零实测（见下）。 |
| `M2-R1-04` | **`OPEN`（收敛）** | 双点重验、支付令牌校验、强制支付禁取消、技能内放弃跳过、专项依赖成环拒绝及实际跨席生效均已接通；但 `StepAtomicWindow` 选序菜单未过滤暂缺费用候选，且 `RequiredCostCards > 0` 暂缺重验与中途失效在 `FHKAtomicKernel` 中仍零实测（见下）。 |
| `M2-R1-05` | **`OPEN`（仅测试缺口）** | 生产源码已彻底消除跨 `TryPushFrame/AddDefaulted/Advance` 持有 `TArray` 引用，`TryPushFrame` 物理父号校验、`TryDeliverChildResult` 真实交付门禁、`ConsumePendingChildAt` 非零期待子号消费均已落地；但 `05.06` 在 `FrameStack` 已清空后调用 `TryDeliverChildResult`，未在活父帧在栈时实测重复/错父号拒绝（见下）。 |
| `M2-R1-06` | **`RESOLVED`** | `HKSourceRegistry` 移除公开 `bAllowTestPrivilege`，受限入口收拢至 `#if WITH_DEV_AUTOMATION_TESTS` + `FHKTestPrivilegeToken`；普通 `TryStart` 锁定 256 预算、拒绝运行中/同局号重开、拒绝测试主/追加字段与配装测试项；预留预算前置至 `EffectExecCounts`/`TryConsumeQuota`/`NextCommitSeq`/`NextFactId` 之前；让位预算不足不封口并保留原请求（`05.21`/`05.26`/`M2.S19A` 实测）。 |
| `M2-R1-07` | **`RESOLVED`** | N1 中立查询 `FHeroKillSkillCapabilityQuery` 统一 `DoesEffectConsumeNumericParam` 与 `DoesSkillConsumeNumericParamForCards`，`HeroKillSingleHeroLoadout`/`HeroKillSkillEffects`/`FHKAtomicKernel` 共用；`FHKAtomicKernel::TryStart` 真实注册英雄原生技、主印授技与活跃独立辅印分道，Demo 与 Official（`MakeS27Snapshot`）及冲突/缺项槽诊断均实测通过。跨阶段真实业务边界依 `007-R3-01` 明确登记留待 M3/M4/M5。 |
| `M2-R1-08` | **`RESOLVED`** | M1 `FHKCombatKernel` 与 M2 `FHKAtomicKernel` 共用 `HKFrameAdvance.h` 七态推进循环与 `FHKBudgetState::TryReserve`；公开 `SubmitBusinessFactPackage` 与受控入口共用 `TryPushFactPackageWindow` 管线；`05.24` 同链计费（4 投影 1 格 + 子技能 1 格 = 2 格）、`05.26` 基线通过 + 变异计数 + 诊断字段定位、`05.27` 真实派发 + 同号零增量重投 + 异载荷拒绝均已落地；77 行逐行索引完整，`Kernel/` 21 文件全部 `< 800` 行。 |

### 2. 仍为 `OPEN` 的 P1 阻断项（3 项）

#### M2-R1-03｜同名策略未核查既有来源、死亡快照可跨后续死亡误匹配，且三类新内核路径零实测（`OPEN`）

- **源码缺陷 1（既有 `Reject` 策略被新来者绕过）**　[TryRegisterInternal:158](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L158) 与 [TryReplaceAnchorInternal:250](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L250) 仅判断新来者的 `Spec.SameNamePolicy` / `NewSpec.SameNamePolicy`，未检查已存在活跃实例 `Existing.Spec.SameNamePolicy`。若座位已有按 `Reject` 注册的技能，后续以 `Merge` 或 `Independent` 同名注册会绕过原有禁重约束。
- **源码缺陷 2（死亡专属快照可误匹配后续他人死亡）**　[EvaluateInstanceForFact:566–567](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L566-L567) 与 [CollectCandidatesReferenceFullScan:692–693](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L692-L693) 判断 `bEligibleViaDeathSnap` 仅检查 `Fact.CommitSeq >= Inst.DeathSnapshotCommitSeq` 且 `!Inst.bDeathSnapshotConsumed`。若某已死席位的 `bDeathExclusive` 技能（如订阅 `AnySeat`）在自身死亡时未消费，之后任意其他席位死亡发出更高 `CommitSeq` 的 `L09/L10` 事实，都会继续命中该早已死亡来源的快照，而非限定在自身死亡事实（如 `AffectedSeat == OwnerSeat` 或锚定对应死亡提交）。
- **未实测路径**　本轮已为新内核补写 `bHistoricalDeathException` 执行支路、`FreezePackageCandidates` 及 [TestOnly_RegisterMidMatchSource:170](../Source/HeroKillCore/Public/Kernel/HKControlledNestingKernel.h#L170) 与 `TryConsumeQuota`，但全量 265 项用例中：① 无用例在 `FHKAtomicKernel` 中实际执行一次死亡专属技能并验证快照仅消费一次；② `TestOnly_RegisterMidMatchSource` 全仓零调用，无用例在多投影包中途注册新来源验证同包后续投影不追认；③ 无用例验证 `LimitPerTurn=1` 首次执行扣减后第二次独立事实被额度拦截。
- **整改验收**　同名注册/换槽同时校验 `Existing.Spec.SameNamePolicy` 与新来者策略（`Reject` 优先、策略冲突拒绝）；将死亡专属快照精确锚定至归属者自身死亡事实（或对应死亡提交），避免跨后续他人死亡误匹配；在新内核补齐上述 3 条贯通用例（死亡专属执行一次且不可复发、同包中途 `TestOnly_RegisterMidMatchSource` 不追认、限次 1 次执行后二次事实拦截）。

#### M2-R1-04｜选序菜单未过滤暂缺费用项，暂缺费用重验与中途失效未在新内核贯通实测（`OPEN`）

- **源码缺陷（暂缺费用候选混入同级可选自选菜单）**　[StepAtomicWindow:169–203](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L169-L203) 在弹出 `SkillOrderChoice` 前先淘汰永久失效项（`!bTransient`），把暂缺费用项保留为 `Pending`（正确）；但随后第 187 行调用 `Scheduler.NeedsOwnerOrderChoice(OrderSeat, TieGroup)` 仅筛选 `*Status == Pending`，未过滤当前 `RecheckCandidateRealtime` 返回 `bTransient == true`（暂缺费用不可付）的候选。若同席同级存在 1 个可付可选技与 1 个暂缺费用可选技，菜单仍会把当前不可付项送给玩家选序，违背「菜单与出队共用实时重验」契约。
- **未实测路径**　[RecheckCandidateRealtime:79–89](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L79-L89) 的 `RequiredCostCards > 0` 暂缺费用分支在全量 265 项用例中零调用（`04.05` 与 `04.06` 仍仅以假 lambda 单测 `FHKWindowScheduler`，未贯通 `FHKAtomicKernel`）；[SubmitDecision:388–393](../Source/HeroKillCore/Private/Kernel/HKControlledNestingRouter.cpp#L388-L393) 的技能内选择放弃跳过分支同样无用例覆盖。
- **整改验收**　`NeedsOwnerOrderChoice`（或调用前过滤）仅将当前实时可执行的同席同级可选项纳入自选菜单（保持暂缺项为 `Pending` 以便后续补足重验）；在 `FHKAtomicKernel` 补齐 `04.05`（初始无牌跳过暂缺项→前项挂起期间补牌→前项结束后原暂缺项重验通过执行，并含同级 1 可付 + 1 暂缺不误弹选序菜单对照）、`04.06`（中途禁用/失效跳过且零扣费零额度）及技能内选择放弃不执行的贯通用例。

#### M2-R1-05｜`05.06` 在空栈上调用 `TryDeliverChildResult`，未实测活父帧重复/错父号交付门禁（`OPEN`）

- **生产源码复核**　跨压栈 `TArray` 引用已全部消除并改为标量拷贝 + 下标访问，`05.02` 10 层（20 帧）嵌套已覆盖扩容安全；`TryPushFrame` 物理父号校验、`TryDeliverChildResult` 门禁及 `ConsumePendingChildAt` 非零期待子号校验源码逻辑完整。
- **测试缺口**　[05.06:257–263](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L257-L263) 先执行 `TestOnly_SubmitControlledRootFact` 直至全栈退空，随后再调用 `Kernel.TryDeliverChildResult(...)`。此时命中 [TryDeliverChildResult:513](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L513) 的 `FrameStack.IsEmpty()` 早退，从未在活父帧驻栈期间验证第 519～533 行的错父号、已消费子号与重复交付拒绝。
- **整改验收**　改写 `05.06` 使父帧在子帧返回消费后仍驻留栈顶（例如父帧在子返回后进入挂起等待或第二段确认），在非空栈上经 `TryDeliverChildResult` 实测：① 重复交付已消费子号被拒且诊断非空；② 错父号交付被拒；③ 合法挂起父帧后续恢复仍恰执行 1 次、不重复推进。

### 3. 77 行、迁移边界与非阻塞备注

- **77 行验收矩阵复核**：`S28C01`（10）、`S28C02`（12）、`S28C03`（13）、`S28C04`（14）、`S28C05`（28）共 77 项具名用例全部发现并通过；除上述 `M2-R1-03/04/05` 对应的 `03.04/03.07/03.13` 贯通、`04.05/04.06` 内核贯通与 `05.06` 活栈验证需补强外，其余行（含 `01.01～10`、`02.01～12`、`04.01～04/07～14`、`05.01～05/07～28`）断言与契约吻合。
- **15 项台账迁移边界裁定（依 `007-R3-01`）**：
  - M2 已具备前提的 11 项主体（`S11.Event`、`S19.Queue/Registry`、`S19A.Budget/Fault/Gate`、`S19B.Skill`、`S21` 末项限制、`S26/S27` 单将配装与双模式开局一致性）已在新入口建立真实回归证据，原 174 项旧测试零修改并全部通过。
  - 其余跨阶段真实业务断言严禁在 M2 以受控事实冲抵，正式明确承接里程碑：① `S11.Intent.CancelThenCommit`（真实出牌意图与结算区）与 `S11.Outcome.PriorityAndBudget`（真实轮限与双空）由 **M3** 首次完整核销；② `S19A.R4/R5`（真实杀/锦囊白名单逗号、引号及嵌入 `U+0000` 诊断边界与 `RootCommand/OperationInputs/InputSequence` 无碰撞）由 **M4**（真实攻防/锦囊与命令诊断格式化落地时）首次完整核销；③ `S26/S27` 真实运行期概率/四象限与跨层持久化由 **M5/M6** 复验；④ `05.16/18/22/23` 真实业务帧由 **M4/M5** 复验；⑤ `05.26` Shipping 实编剔除注入由 **Step 39** 核销。M2 终审通过时须将上述跨阶段未核销项同步登记 `CRDocs/DEFERRED.md` 防遗漏。
- **非阻塞 P2 备注（不作为本次打回依据，可在顺手或 M3 清理）**：
  1. `HKAtomicCatalog.cpp` 中部分标记 `ImplementedInKernel` 的 `WritePointOwner` 文本仍为计划名或 M1 符号（如 `FHKWindowScheduler::PrepareActiveSkill`、`FHKSourceRegistry::TryDeactivateSource`/`TryUpsertStatus`），后续可对齐真实方法名；
  2. `HKAtomicEventModel.cpp:109` 仅对 `H01/H07` 校验 `Amount > 0` 与无源一致性，建议顺手覆盖直接构造 `H08/H09/H10`；
  3. `HeroKillSkillEffects.cpp:669–683` 的 `DoesSkillConsumeNumericParam` 可进一步直接委托给 `FHeroKillSkillCapabilityQuery` 的回调重载，消除 3 行 `TargetCount` 逻辑复用。

### 4. 第 2 轮独立复核证据

| 检查 | 独立结果 |
| --- | --- |
| `Tools/Scripts/StaticGuard.bat` | 退出码 `0`，扫描 243 个手写文件，最长 993 行（`HeroKillS19ARegressionTest.cpp`），`ERROR 0 / WARN 0 / INFO 38`；`Kernel/` 21 个 `.h/.cpp` 全部 `< 800` 行（最长 `HKSourceRegistry.cpp` 784 行）。 |
| `Tools/Scripts/BuildEditor.bat` | 退出码 `0`，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，`HeroKillEditor Win64 Development`，`Target is up to date`，0 错 0 警。 |
| `Tools/Scripts/RunHeadlessTests.bat` | 退出码 `0`，[独立报告](../AutomationReports/Run_20261223_161102_a8dbc5/index.json) `succeeded=265, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，全部 265 项 `Success`。 |
| 逐名对账 | 对批准 M1 [182 项报告](../AutomationReports/Run_20261223_143641_fdc217/index.json) 缺失 0、新增 83；与[执行者报告](../AutomationReports/Run_20261223_160428_f4003a/index.json) 双向差异 0；`S28C01`～`05` 分别 10/12/13/14/28、`M2` 6；`HeroKill.S19B.Fuzz.RandomActionsInvariant` 在列并通过。 |
| Git 与洁净度 | `git diff --check`、`git diff --cached --check` 均退出码 `0`；22 个未跟踪源码/测试文件行尾空白检查 0 命中；`HeroKillBattle.h` 与全部 174 项旧测试零改动，无构建脏产物。 |

**边界**　本轮仅执行只读审核与独立五项门禁复跑，未修改任何源码或测试；Shipping 打包剔除与 M3～M5 真实业务联验维持既有里程碑边界。活动区共 2 轮（<= 3），无需归档。

**下一轮交接提示词**　`读取 CRDocs，按 REVIEW.md 第 2 轮整改剩余 3 项 P1（M2-R1-03 同名既有 Reject 校验、死亡快照锚定及死亡专属/同包不追认/限次贯通用例；M2-R1-04 选序菜单过滤暂缺费用及 04.05/04.06/技能内放弃新内核贯通用例；M2-R1-05 的 05.06 活父帧在栈重复交付门禁实测），复跑五项硬门禁后回写 IMPLEMENTATION.md 与 STATUS.md，提交第 3 轮独立 L2 复审。`

---

## 第 1 轮｜Step M2（`HK-CORE-007`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／`496fcf7`，审核对象为本次未提交的完整工作树（含未跟踪的 M2 新源码和测试）。
- **结论**　`REJECTED`，0 P0 / 8 P1 / 0 单列 P2，以下 8 项均为 `OPEN`。阻断依据为本步明确的 006 验收行、007 终审调整及普通输入/恢复路径的正确性，按 L2 尺度判定。独立全量 265/265 全绿，但现有测试尚不能证明这些契约闭环。
- **审核依据**　[正式计划 M2](../.claude/Plan.md#第七阶段多人全链路核心106-张正式牌库39-英雄与战术-aistep-2828a28b28c-011229a32k33)、[007 终审及 N1～N4](../PlanDocs/HK-CORE-007/REVIEW.md)、[逐名迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[006 目录](../PlanDocs/HK-CORE-006/CATALOG.md)、[01](../PlanDocs/HK-CORE-006/Steps/28C-01.md)～[05](../PlanDocs/HK-CORE-006/Steps/28C-05.md)。

### P1 阻断项

#### M2-R1-01｜目录校验与旧时机转换缺少独立真值（`OPEN`）

- **依据**　01.01～10、02.08。独立解析 `CATALOG.md` 与 `HKAtomicCatalog.cpp` 的 164 行，编号、分类、单位逐项一致，值得保留。但 [ValidateCatalogEntries:283–346](../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L283) 的预期集合直接取 `GetAllEntries()`，不核对同编号对应枚举、分类、单位及写点是否与批准目录相符。例如复制完整表，将一条 `After` 改为 `Record` 或把两个不同编号的枚举互换，仍可返回成功。实际目录兼容映射 [TryParseBusinessTiming:364–423](../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L364) 缺少已随工程提供的 `BeforeStrikeDamage`、`AfterStrikeDefended`（[demo_skills.json:46、82](../Content/GameData/Skills/demo_skills.json#L46)），因此旧合法演示时机走新转换入口会被拒绝。
- **证据缺口**　[01.04～10 测试:86–190](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L86) 只检查字符串非空、常量相等或简单整数和；01.06～08 未连接冻结英雄、主辅印、装备对象名单，01.10 未逐条反查 005 原 30 行，01.04/05 没有实际写点与旧通知的路径清单。未来实现符号作为计划归属可以成立，但目前未区分实际入口、待接入及旁路。
- **整改验收**　以独立冻结目录及对象表为期望，校验编号/枚举/类别/单位/引用/写点契约；补实际入口和迁移标记及 005 逐号对照，旧合法字符串及主动空时机逐一留证，加入错误类别、互换编号、旧演示时机等负例和正例。无需提前制作 M3～M5 正式业务资产。

#### M2-R1-02｜强类型事实构造与判定单位边界未闭合（`OPEN`）

- **依据**　02.01～12、03.11/12。`FHKAtomicFactRecord` [头文件:118–164](../Source/HeroKillCore/Public/Kernel/HKAtomicEventModel.h#L118) 为全部字段公开可写的单一结构，`bFrozen` 只是标记；[TryBuildBusinessFact:33–148](../Source/HeroKillCore/Private/Kernel/HKAtomicEventModel.cpp#L33) 仅校验 EventId/FactId 和少数时刻的字段。例如 M02 从公共区移入手牌却没有 ToOwnerSeat，或来源/终点归属非法、单位与目录不符，均可通过；受控构造 [342–388](../Source/HeroKillCore/Private/Kernel/HKAtomicEventModel.cpp#L342) 同样未校验非法角色组合。历史快照可以在构造后直接改写。
- **实际调用链**　[TryBuildMultiPointDamageProjections:174–212](../Source/HeroKillCore/Private/Kernel/HKAtomicEventModel.cpp#L174) 对四个角色投影全部填 `PerDamageEvent/UnitIndex=DamageId`；[EvaluateInstanceForFact:464–484](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L464) 候选取注册项的 UnitKind 和事实的 UnitIndex，未按实际点索引展开。两点伤害下声明按点的监听只得到一个以 DamageId 为索引的机会。仅保存 `PointIndices` 不足以满足按单位独立机会。
- **整改验收**　按族明确合法载荷及不可变发布边界，补源/目的归属、单位、因果标识和值域的构造失败零副作用；按点/批/实体/目标项产生正确的判定键及一致共享伤害号，补两点按点监听与按笔监听对照、非法目的归属及构造后历史不被改写。实伤扣血流程仍依 M4 执行。

#### M2-R1-03｜来源注册更新失败可丢失旧来源，生命周期与历史收集不完整（`OPEN`）

- **依据**　03.04～10/13、S19 Registry。 [TryReplaceAnchorSource:172–214](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L172) 先把匹配旧槽来源置 inactive、产生 S02 记录，再尝试注册 NewSpec。最小输入：已注册装备锚点 `WEAPON`，替换时传入空 SkillId（或普通模式测试保留 handler）；函数返回 false，旧装备来源却失效且日志已写入。NewSpec 的 OwnerSeat/AnchorKey 与待替换值也未校验一致。
- **生命周期缺口**　[TryRegisterSource:66–115](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L66) 按来者的合并策略处理同名，开局 [LocalBehaviors.Add:147–155](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L147) 会直接覆盖同一合并实例的行为；注册未拒绝 `Query/Record` 时刻的事件订阅；[历史收集:401–484](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L401) 没有按具体离场/死亡事件锚定快照，且后续 [StepAtomicWindow:51–73](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L51) 无条件排除 inactive/dead，导致已收集的合法历史专属项走统一执行路径仍会被排除。`MarkHistoricalSnapshotConsumed` 与 `TryConsumeQuota` 在新内核无调用。
- **证据缺口**　[正向收集与参照:488–559](../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L488) 两者仅遍历顺序不同，共用同一个 EvaluateInstanceForFact，无法独立验证资格、目标及排除理由；未见同一提交包多个投影预先冻结候选的入口。
- **整改验收**　替换先完成检验并原子提交/回滚，确保身份、合并有效定义、到期与历史锚点准确；历史例外独立且仅消费一次，查/记不能自动发动。按 007 隔离边界在新入口覆盖通用/嵌套/伤后角色的独立参照对照、换槽失败保全、死亡专属执行、同包新来源不追认，并补配额状态的真实骨架调用。

#### M2-R1-04｜调度器组件的重验、支付取消及去重未贯通新内核（`OPEN`）

- **依据**　04.03～14、05.04/05.05、B65/B68/B71/B72 和 S19B.Skill 双点重验。[StepAtomicWindow:24–78](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L24) 在实时重验之前构建同级可选菜单，回调只看实例活性、世代和禁用，不复核当前条件、费用、效果目标、额度或历史例外，永远设置 `bOutTransient=false`；[SubmitDecision:382–468](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L382) 在确认和支付接受时直接压 SkillTrigger，没有第二次资格/可付性检查，支付分支甚至未校验提交令牌。强制项或无需确认项直接执行，绕过 bRequiresPayment 分支。技能内部选择 [471–492](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L471) 无论接受还是放弃都推进效果索引，未执行该效果。
- **去重及专项**　[OpenWindow:129–146](../Source/HeroKillCore/Private/Kernel/HKWindowScheduler.cpp#L129) 每次重置机会状态，缺少同一历史事实经另一入口再发时的持久去重；[ValidateSpecialDependencies:22](../Source/HeroKillCore/Private/Kernel/HKWindowScheduler.cpp#L22) 只被测试直接调用，开局/窗口没有配置关联。本步可用受控费用与资格变化验证这些契约，无需提前实现 M3 全部支付业务。
- **整改验收**　让菜单、出队与确认/提交使用同一实时重验契约；合法暂缺费用可重验、无效项不执行/计次/抽数，错支付令牌保留请求后可重试，强制项不能取消且不能绕过费用；明确专项依赖实际生效和同号复用一次性状态，补完整 S19B 与 04.05/06/08/09/13/14 贯通用例。

#### M2-R1-05｜栈顶 TArray 引用跨压栈失效，父子结果校验不足（`OPEN`）

- **依据**　05.01～06/11/14～18/21、M1 已批准下标访问与父子双校验契约。[StepAtomicWindow:10,93–107](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L10) 取得 `FrameStack[StackIdx]` 引用，随后调用 `TryPushFrame` 并执行 `++Frame.Step`；[TryPushFrame:277–282](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L277) 对同一 `TArray` 执行 Add，扩容时旧引用失效。相同问题出现在 StepSkillTrigger（112、169～207）、StepTypedBusiness（224～253）、SubmitDecision（359、420～425、461～466）、TestOnly_TryYieldWithChildFact（660～679，压栈后读 Top.EventId）。正常深层嵌套即可触发重分配，存在悬空读写、父游标错乱与堆损坏风险。此次为源码确定的失效路径，现有测试未复现崩溃。
- **父子归属**　`TryPushFrame` 没检查 ParentEventId 与物理栈顶相同；[Advance:497–520](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L497) 弹出后直接写物理父帧 pending 结果，未校验 Finished.ParentEventId 或 ExpectedChildEventId，消费处也不验证待消费子号。`TestOnly_TryRedeliverLastChildResult` [686–697](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L686) 只固定返回 false，未从实际交付/消费门禁验证重复结果。
- **整改验收**　延续 M1 安全下标与期待子号双校验，无引用跨潜在 TArray 推入/扩容/终止清栈；实际交付统一校验父号、期待子号、重复结果及子状态，非法源帧不能接管请求。补超过初始数组容量的跨类型混栈、错误父号及重复结果经真实消费路径拒绝等反例，确保无父游标重复和悬空访问。

#### M2-R1-06｜开局、根预算及受控注入门禁退化（`OPEN`）

- **依据**　05.04/09/10/17/21/26、S19A Gate/Fault/Budget、007 M1 已批准门禁。[TryStartInternal:44–64,158–204](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L44) 普通开局仅检查 MaxRootBudget > 0，直接使用用户值（M1 普通模式只允许 256）；未拒绝运行中重开，重置请求序号且同 BattleId 可以复用旧请求身份。根测试入口 [TestOnly_StartTypedRootFrame:543–573](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L543) 在已有请求/帧时仍压 ParentEventId=0 的新帧。普通无测试许可也可构造 `FHKAtomicEffectStep.PublishTestKind/PushChildFrameKind`；新注册表 [公开 API:165–195](../Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h#L165) 直接接受 `bAllowTestPrivilege=true`，分支在 Shipping 仍编译，无法保证仅受限令牌授予权限。
- **预算/故障**　[StepSkillTrigger:162–207](../Source/HeroKillCore/Private/Kernel/HKControlledNestingFrames.cpp#L162) 在子帧/事实预算预留及载荷校验之前就递增 EffectExecCounts 和写 EFF_EXEC 轨迹。合法测试开局可配置 `EFF_TEST_PUBLISH_FACT` 种类 0 或 17（未在开局校验），运行到该步先记执行再返回 Faulted；[TryPushControlledFactWindow:365–399](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L365) 先递增提交/事实号，非法载荷只减预留，不封口或恢复序号，[Advance:527](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L527) 原样返回步结果，Outcome 可仍为 InProgress。让位路径预算不足直接清除原请求，与 05.21 未提交失败需保留原问冲突。
- **整改验收**　普通模式锁定 256，阻止运行中重入及非法根/让位；仅编译期受限接口授予注入资格，常驻普通拒绝检查覆盖注册/替换/主追加及派生测试字段；预检封闭载荷和合法角色，预算不足及内部故障按提交边界一致原子拒绝/封口，保留完整诊断、无提前执行计数及无 ID 消耗的拒绝路径。补错令牌、非法种类、普通预算、根重入以及跨等待恰足/缺一完整反例。Shipping 独立打包实编仍按已采纳计划留 Step 39；本轮指出的是当前源码已有的门禁缺口。

#### M2-R1-07｜N1 查询三方唯一真值及按台账迁入断言未完成（`OPEN`）

- **依据**　007 终审 N1 明确要求 `DoesEffectConsumeNumericParam`、`DoesSkillConsumeNumericParam`、`DoesSkillConsumeNumericParamForCards` 收敛，旧运行期/Data/新内核三方共用。新查询忠实保留原四类判断，但 [HeroKillSkillEffects:658–695](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L658) 前两函数仍各自维护规则，实际调用来自 [SealBinding:68](../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp#L68)、[SealRuntime:186](../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp#L186)。新内核 [ValidateSingleHeroLoadoutConsistency:14–27](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L14) 只是调用现有校验器，未进入 TryStart 或将验证结果构建到新来源表。
- **证据缺口**　[M2 迁移测试:70–231](../Source/HeroKillTests/Private/HeroKillM2MigrationRegressionTest.cpp#L70) 6 项测试只覆盖少量子断言。S11 合并测试仅验支付取消及新事实再入，S19A 合并测试仅验非法局号和最小预算故障，S19B/S21 合并测试仅验非末项 EFF_TRIGGER_TIMING；S26/S27 取任一英雄、无主辅印槽位输入和无新内核开局，仅测校验成功。原用例仍全绿，不能据此认定已迁移其所有有效断言。逐名台账明确 M2 首次完整的 15 项（12 项直接 M2 + 3 项 S26/S27 含后续复验）及 S20 等先验无攻防子断言未逐项核销。
- **整改验收**　完成 N1 三入口共用中立真值，校验及实际新内核开局使用同一组带牌/技能上下文的配置，保留原断言与 B68 新期望的精确顺序对照。按逐名台账交旧测试/旧断言→新测试/新入口→报告的证据映射；M2 已具备前提的断言全量迁移，跨真实攻防项依 007-R3-01 留 M4/M5，不以受控事实冲抵。无需修改旧批准测试名或 HeroKillBattle.h。

#### M2-R1-08｜M1 已验证内核与 M2 骨架分离，部分 05 验收以测试替身或间接断言代替（`OPEN`）

- **依据**　007 设计要求以 M1 已验收通用骨架渐进建立新内核、唯一外循环与实际共同入口。当前 M1 `FHKCombatKernel` 保持原实现和 KP01～08，M2 另增 `FHKAtomicKernel`，独立的 Advance、栈、请求、预算、来源状态及轨迹；[实际 StepTopFrame:543–579](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L543) 多种业务类型落入同一个通用 `StepTypedBusiness`，挂起状态仅通用字段。除受控根事实和 TestOnly 根/选牌等入口外没有普通业务事实接入新调度的路径，[TryPushControlledFactWindow:365](../Source/HeroKillCore/Private/Kernel/HKControlledNestingKernel.cpp#L365) 是唯一收集后实际开窗的调用。旧 FHeroKillBattle 隔离保留正确，但 M1 KP 已通过不能作为 M2 新栈与新调度的承接证据。
- **验收偏差**　[05.24:322–338](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L322) 先在纯构造器验证四投影共享 EventId，再另起空监听受控包断言预算 1，未在同一提交链检验多投影加新子包/同号复用/等待预算差值；[05.26:408–432](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L408) JSON 负例在读取失败时跳过断言，且只验证 Load 失败，未检查修改成功、预期文件/字段诊断、合法基线保持、测试时机或主印反例；[05.27:435–450](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L435) 只调用静态校验器，未验证合法末项实际派发及同号去重。按 007-R3-01，05.16/18/22/23 可以先以新类型受控骨架证明结构，真实业务依 M4/M5 补验，不能因尚无真实攻防而打回。
- **整改验收**　明确并实际接通 M1 已验证底座与 M2 的共用帧推进/请求/预算/事实发布路径，避免两套独立新内核各自持有权威逻辑；将 05 骨架用例绑定同一受检提交与消费路径，并按 77 行逐行给出测试与实际断言位置、并列分支及禁止副作用证据。尤其补 05.24 同链计费、05.26 完整 JSON/Core 门禁（验证变异确实发生与精确诊断）、05.27 真实受控派发及同号复用。05.16/18/22/23 的真实业务部分与 Shipping 实编按既定里程碑补验。

### 独立复核证据

| 检查 | 独立结果 |
| --- | --- |
| `Tools/Scripts/StaticGuard.bat` | 退出码 0，241 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`；未发现 1000/1500 红线阻断。 |
| `Tools/Scripts/BuildEditor.bat` | 退出码 0，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，`HeroKillEditor Win64 Development`，UBT `Target is up to date`，本次未强制清理/重编译；命令输出无新增错误或警告。 |
| `Tools/Scripts/RunHeadlessTests.bat` | 退出码 0，[独立报告](../AutomationReports/Run_20261223_152734_745cd9/index.json) `succeeded=265, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0`，全部 265 个状态 Success。 |
| 逐名对账 | 对批准 M1 [182 项报告](../AutomationReports/Run_20261223_143641_fdc217/index.json) 缺失 0、增加 83；与[执行者报告](../AutomationReports/Run_20261223_151733_2b8ff2/index.json) 双向差异 0；`S28C01`～`05` 分别 10/12/13/14/28，M2 6；S19B Fuzz 在列并通过。 |
| 独立目录对照 | 从 006 CATALOG.md 和 HKAtomicCatalog.cpp 独立解析编号/类别/单位，双方各 164 项，缺项/新增/类别/单位差异均为 0。 |
| Git 与范围 | `git diff --check`、`git diff --cached --check` 均退出码 0；已有测试文件、HeroKillBattle.h 未改，未跟踪项为本步新源码和测试；现有 LF/CRLF 提示为 Git 行尾转换警告。 |

**边界**　上述 8 项为根据当前源码、实际调用链及用例断言确定的 L2 问题，本轮未新增独立探针或修改业务代码，也未执行 Shipping 打包或正式攻防实机链。已采纳的 M4/M5 真实业务补验及 Step 39 Shipping 实编边界仍有效。活动区仅第 1 轮，无需归档。

**下一轮交接提示词**　`读取 CRDocs，按 REVIEW.md 整改 Step M2 第 1 轮 M2-R1-01～08，补真实共用入口、负例和逐行/逐名证据，复跑五项硬门禁后回写 IMPLEMENTATION.md 与 STATUS.md，提交独立 L2 复审。`
