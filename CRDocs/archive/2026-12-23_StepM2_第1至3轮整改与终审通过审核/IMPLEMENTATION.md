# 实施与自测记录（IMPLEMENTATION）

## 第 3 轮｜Step M2 整改（针对第 2 轮剩余 `M2-R1-03`/`04`/`05`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／基线提交 `496fcf7`，工作目录 `D:\TEmp\HeroKill`。
- **整改范围**　严格收敛于第 2 轮独立 `L2` 复审剩余的 3 项 `OPEN` P1（`M2-R1-03`、`M2-R1-04`、`M2-R1-05`），不修改 `CRDocs/REVIEW.md`、968 行 `HeroKillBattle.h` 与全部 174 项既有旧测试文件；活动区累计 3 轮（`<= 3`），无需归档。

### 1. 第 2 轮剩余 3 项 P1 逐项整改对照

| 问题 ID | 整改内容与核心源码位置 | 对应验证用例与源码行号 |
| --- | --- | --- |
| **M2-R1-03** | 1. **`HKSourceRegistry.cpp` 同名策略双边校验**：`TryRegisterInternal` 与 `TryReplaceAnchorInternal` 同步核查 `Existing.Spec.SameNamePolicy` 与新来者策略——任一方为 `Reject` 即拒绝（`Reject` 优先），双方策略不一致（如既有 `Merge` vs 新来 `Independent`）一律拒绝，且换槽失败零副作用、零日志写入。<br>2. **`HKSourceRegistry.cpp` 死亡专属快照精确锚定**：`EvaluateInstanceForFact` 与 `CollectCandidatesReferenceFullScan` 将 `bEligibleViaDeathSnap` / `bDeathOk` 同时锚定至归属者自身死亡事实（`Fact.Participants.AffectedSeat == OwnerSeat`）与对应死亡提交（`Fact.CommitSeq == Inst.DeathSnapshotCommitSeq`），彻底消除死后未消费快照跨后续他人死亡或错提交号误匹配。<br>3. **`HKControlledNestingRouter.cpp` 中途注册可执行行为**：`TestOnly_RegisterMidMatchSource` 注册成功后在 `BehaviorByInstanceId` 补充默认可执行 `EFF_NOOP` 行为，确保同包不追认对照中“后续独立事实确实触发执行”为真实内核验真。 | - [`S28C03.03_04`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L99)：既有 `Reject` 拒新来 `Merge`/`Independent`、既有 `Merge` 拒 `Independent` 及同槽替换绕过 `Reject`/策略冲突零副作用。<br>- [`S28C03.03_07`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L231)：`AffectedSeat==2 && CommitSeq==2` 精准命中，主收集与独立全扫均验证未消费快照不误匹配后续他人死亡与错提交号。<br>- [`S28C03.03_13`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L421)：`FHKAtomicKernel` 三条新内核贯通实测——① 死亡专属不误匹配他人死亡、自身死亡执行 1 次并标记消费、二次同锚定 `L09` 不复发；② 多投影伤害包中途调 `TestOnly_RegisterMidMatchSource` 对同包 `H09` 零追认、对后续独立 `H09` 执行 1 次；③ `LimitPerTurn=1` 首事实执行并扣减额度后，二次独立事实被额度拦截。 |
| **M2-R1-04** | 1. **`HKWindowScheduler.{h,cpp}` 实时可执行选序过滤**：新增携带 `IsExecutableFn` 谓词的 `NeedsOwnerOrderChoice` 与 `TryApplyOwnerOrderChoice` 重载（保留原签名为兼容委托），仅将当前实时可执行的同席同级可选项纳入自选顺位组与重排子集，暂缺费用项原位保留为 `Pending` 不被误纳入菜单或覆盖。<br>2. **`HKControlledNestingFrames.cpp` / `HKControlledNestingRouter.cpp` 共用实时重验**：`StepAtomicWindow` 弹出 `SkillOrderChoice` 前与 `SubmitDecision` 应用自选顺位时，均向调度器传入同一 `RecheckCandidateRealtime` 谓词，使菜单、顺位提交与出队严格共享同一实时重验契约。 | - [`S28C04.04_05`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L169)：`FHKAtomicKernel` 贯通实测——① 同级 1 可付 + 1 暂缺（`RequiredCostCards=1`，初始 0 手牌）不误弹选序菜单、直接问可付项，挂起补牌后前项完成、原暂缺项重验通过执行；② 同级 2 可付 + 1 暂缺时选序菜单仅列 2 个可付项且 2 项顺位提交正常生效。<br>- [`S28C04.04_06`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L276)：`FHKAtomicKernel` 贯通实测——窗口中途条件失效与席位死亡跳过后继，零弹窗、零扣费、零扣额度。<br>- [`S28C04.04_07`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L341)：`FHKAtomicKernel` 贯通实测——技能内主效果与追加效果选择放弃均跳过该段（执行 0 次）并继续执行后续段（各执行 1 次）。 |
| **M2-R1-05** | 生产代码第 2 轮已复核通过无缺陷，本轮改写 `05.06` 用例：父技能段 0 发射子事实压入子窗，子窗执行返回并被消费后，父技能停于段 1 技能内确认并驻留栈顶（`FrameStackDepth == 2`、`OpenRequestFrameKind == SkillTrigger`），在**非空活栈**上直接调用 `TryDeliverChildResult` 实测门禁。 | - [`S28C05.05_06`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L246)：活父帧在栈（深度 2）实测 ① 重复交付已消费子号被拒且返回非空诊断（命中 `ExpectedChildEventId == 0ULL` 分支）；② 错父号（`999999` 与非栈顶根帧 `1`）被拒且返回非空诊断（命中 `Parent.EventId != TargetParentEventId` 分支）；③ 门禁拒绝后内核未故障、原请求保留，恢复挂起父帧后段 0/子技能/段 1 均恰执行 1 次、无重复推进。 |

### 2. 第 3 轮五项硬门禁实测证据

1. **静态红线检查 (`Tools/Scripts/StaticGuard.bat`)**：退出码 **`0`**。
   - `[静态红线] 扫描 243 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。`
   - `[静态红线] ERROR 0 / WARN 0 / INFO 38`
   - `Kernel/` 21 个手写 `.h/.cpp` 全部 `< 800` 行（最长 `HKSourceRegistry.cpp` **788 行**，其次 `HKKernelWritePoints.cpp` 772 行、`HKCombatKernel.cpp` 727 行、`HKControlledNestingKernel.cpp` 720 行、`HKControlledNestingRouter.cpp` 646 行、`HKControlledNestingFrames.cpp` 493 行、`HKWindowScheduler.cpp` 401 行）。
2. **本机 UE 5.4.3 编译 (`Tools/Scripts/BuildEditor.bat`)**：退出码 **`0`**，**0 错 0 警**（UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC `14.38.33145`，`HeroKillEditor Win64 Development`，15/15 动作编译链接完成，耗时 15.40s）。
3. **全量无头自动化回归 (`Tools/Scripts/RunHeadlessTests.bat`)**：退出码 **`0`**。
   - 报告路径：[`AutomationReports/Run_20261223_162445_daf81e/index.json`](../AutomationReports/Run_20261223_162445_daf81e/index.json)
   - 统计：**Total=265 / Succeeded=265 / SucceededWithWarnings=0 / Failed=0 / NotRun=0 / InProcess=0**，全部 265 项 `Success`。
4. **逐名对账**：对批准 M1 [182 项报告](../AutomationReports/Run_20261223_143641_fdc217/index.json) 缺失 `0`、新增 `83`；对第 2 轮独立复审 [265 项报告](../AutomationReports/Run_20261223_161102_a8dbc5/index.json) 双向差异 `0`；`HeroKill.S19B.Fuzz.RandomActionsInvariant` 在列并通过。
5. **Git 洁净与红线检查**：`git diff --check` 与 `git diff --cached --check` 退出码均为 **`0`**；22 个未跟踪源码/测试文件行尾空白检查 `0` 命中；`HeroKillBattle.h` 与全部 174 项既有旧测试零改动，无构建脏产物。

### 3. 未验证与跨阶段承接边界（与第 2 轮裁定一致）

- 依 `007-R3-01` 严禁以受控事实冲抵真实业务：① `S11.Intent/Outcome`（真实出牌结算区、轮限/双空）由 **M3** 首次完整核销；② `S19A.R4/R5`（真实杀/锦囊白名单逗号/引号/嵌入 `U+0000` 诊断边界）由 **M4** 首次完整核销；③ `05.16/18/22/23` 真实业务帧由 **M4/M5** 复验；④ `S26/S27` 真实概率/四象限与跨层持久化由 **M5/M6** 复验；⑤ `05.26` Shipping 独立打包剔除注入由 **Step 39** 核销。终审通过时按第 2 轮审核要求将上述跨阶段承接边界同步登记 `CRDocs/DEFERRED.md`。

---

## 第 2 轮｜Step M2 整改（针对第 1 轮 `M2-R1-01`～`08`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／基线提交 `496fcf7`，工作目录 `D:\TEmp\HeroKill`。
- **整改范围**　针对第 1 轮 L2 独立审核的 8 项 P1 提交整改候选（`M2-R1-01`～`08`），问题状态由独立审核者复核核销，不修改 `CRDocs/REVIEW.md`、968 行 `HeroKillBattle.h` 与全部 174 项既有旧测试文件。

### 1. 逐项整改对照（`M2-R1-01`～`08`）

| 问题 ID | 整改内容与核心源码位置 | 对应验证用例 |
| --- | --- | --- |
| **M2-R1-01** | `HKAtomicCatalog.cpp`：`ValidateCatalogEntries` 逐字段校验 `Moment / Family / Category / Unit / WritePointOwner` 与冻结基准完全一致（拦截分类篡改与编号枚举互换）；`FHKAtomicMomentDescriptor` 新增 `EHKWritePointStatus` 区分 `ImplementedInKernel / PlannedForM3..M5 / FixtureOnly`；`TryParseBusinessTiming` 补齐 `demo_skills.json` 的 `BeforeStrikeDamage`(H02) 与 `AfterStrikeDefended`(A14) 等旧合法时机。 | `S28C01.01_01/04`、`S28C02.02_08` |
| **M2-R1-02** | `HKAtomicEventModel.{h,cpp}`：新增只读不可变封装 `FHKFrozenAtomicFact`；`TryBuildBusinessFact` 补齐源/目的个人区与公共区 `FromOwnerSeat / ToOwnerSeat` 双向归属校验；`TryBuildControlledTestFact` 补非法角色组合校验；新增 `ExpandUnitIndicesForFact` 实现按点(`PerDamagePoint`)、按实体(`PerEntity`)、按目标项(`PerTargetItem`)、按笔(`PerDamageEvent`)与按批(`PerBatch`)精准展开。 | `S28C02.02_01/04/06`、`S28C03.03_10` |
| **M2-R1-03** | `HKSourceRegistry.{h,cpp}`：`TryReplaceAnchorSource` 改为先全量预检 `NewSpec` 与 `OwnerSeat/AnchorKey` 一致性再原子替换，失败零副作用、旧来源与日志原样保全；事件监听通道禁止订阅 `Query/Record` 时刻；历史快照锚定 `LeaveSnapshotCommitSeq / DeathSnapshotCommitSeq` 并标记 `bHistoricalDeathException / bHistoricalLeaveException`；`CollectCandidatesReferenceFullScan` 改为真正独立逐席评估（不复用 `EvaluateInstanceForFact`）；新增 `FreezePackageCandidates` 在首个子效果前冻结同包全部投影候选；新内核执行路径正式接入 `TryConsumeQuota` 与 `MarkHistoricalSnapshotConsumed`；合并来源不静默覆盖既有行为。 | `S28C03.03_04/10`、`M2.Migration.S19B_SkillAndS21_NonterminalTiming` |
| **M2-R1-04** | `HKControlledNestingFrames.cpp` / `HKControlledNestingRouter.cpp`：统一 `RecheckCandidateRealtime` 贯通选序菜单构建前、出队及 `SubmitDecision` 确认/支付提交二次重验（覆盖条件、额度、暂缺费用 `bOutTransientShortage=true` 与历史快照）；`SkillPayment` 校验提交令牌，错令牌零副作用保留原问；强制支付项不绕过支付且禁止取消；技能内选择放弃时跳过该段效果不执行；内核维护持久化 `GlobalOpportunityStates` 保证同机会跨入口去重；`TryStartInternal` 实际校验 `SpecialDependencies` 成环拒绝。 | `M2.Migration.S11_FrameRequestBudgetAndCancel`、`M2.Migration.S19A_*`、`M2.Migration.S19B_SkillAndS21_*`、`S28C05.05_27` |
| **M2-R1-05** | `HKControlledNestingKernel.cpp` / `HKControlledNestingFrames.cpp` / `HKControlledNestingRouter.cpp`：全量消除跨 `TryPushFrame / AddDefaulted / Advance` 持有 `TArray` 元素引用，全部改为局部标量拷贝 + 下标访问；`TryPushFrame` 校验 `ParentEventId == 物理栈顶 EventId`；新增真实交付门禁 `TryDeliverChildResult` 校验父号、期望子号与防重复交付，`Advance` 弹栈统一经此门禁交付；各帧消费处校验 `PendingChildEventId == ExpectedChildEventId` 后清零。 | `S28C05.05_02/06/16` |
| **M2-R1-06** | `HKSourceRegistry.h` 移除公开 `bAllowTestPrivilege` 参数，测试注册/替换严格收拢至 `#if WITH_DEV_AUTOMATION_TESTS` 的 `TryRegisterSourceWithTestPrivilege(const FHKTestPrivilegeToken&)`；`TryStartInternal` 普通模式锁定 `MaxRootBudget == 256`、拒绝运行中重开、拒绝非零测试字段并在开局预检 `PublishTestKind` 越界；根测试入口拒绝在已有请求/活动帧时压新根；`StepSkillTrigger` 先预留预算并压栈成功再计 `EffectExecCounts`；`TryPushControlledFactWindow` 先预检载荷与预算再递增序号；让位预算不足不封口且保留原开放请求。 | `S28C05.05_21/26`、`M2.Migration.S19A_*` |
| **M2-R1-07** | `HeroKillSkillCapabilityQuery.{h,cpp}` 新增 `DoesEffectConsumeNumericParam` / `DoesEffectConsumeNumericParamForCards`，`HeroKillSkillEffects.cpp` 全部三个函数（`DoesEffectConsumeNumericParam`、`DoesSkillConsumeNumericParam`、`DoesSkillConsumeNumericParamForCards`）统一委托至中立查询实现三方唯一真值；`FHKAtomicKernel::TryStart` 支持 `SingleHeroLoadoutInput` 真实注册英雄原生技与主印授技至 `HKSourceRegistry`，并由 `S26_S27` 迁移测试带真实适配主辅印槽位贯通验真。 | `M2.CapabilityQuery.*`、`M2.Migration.S26_S27_*` |
| **M2-R1-08** | 新增公开业务事实包提交入口 `FHKAtomicKernel::SubmitBusinessFactPackage` / `SubmitBusinessFact`，使普通业务多投影事实直接走 `FreezePackageCandidates → AtomicWindow → SkillTrigger` 同一管线（单包四投影共占 1 格预算，等待 0 增量，子帧 +1 格）；`05.24` 改在同一提交链对账；`05.26` 补基线通过断言、文件读取成功/实际替换计数/预期字段诊断断言及测试保留时机反例；`05.27` 补合法末项真实新内核派发及持久化机会去重。并将 `HKControlledNesting*` 按单一职责拆分为 3 个单元（688 / 470 / 653 行），确保 `Kernel/` 全部文件 `< 800` 行。 | `S28C05.05_24/26/27` |

### 2. 第 2 轮追加整改与反例实测

接续工作树中已有的第 2 轮候选逐项确认，首次补充复跑 [265/265](../AutomationReports/Run_20261223_154943_1a59d8/index.json)。继续检查真实调用与失败路径后进行了以下补强，原审核记录问题 ID 保留。

| 问题 | 补充修改与实际断言 |
| --- | --- |
| M2-R1-01 | `HeroKillS28C01CatalogTest.cpp` 从已采纳 `CATALOG.md` 独立解析逐号/类别/单位，`MAPPING.md` 核对英雄/主印/辅印/牌库对象及逐项引用，`TRACE.md` 核对旧 30 行反查。01.06 在第一次改造后的 [264/265 报告](../AutomationReports/Run_20261223_155701_527804/index.json) 揭露旧常量将天狼误列为禁授，按定稿 B422～424 与对象表更正为变法；补 `ActivePlayPhase`、`AfterDealDamage`、`AfterTakeDamage` 旧时机转换并由 02.08 验证。 |
| M2-R1-02 | `HKAtomicEventModel.cpp` 以目录实际族而非调用方 Family 决定全部 M 族源/目的归属校验；全字段 `HasSamePayload` 防止同事实号的内容被替换；调度器按来源分组保留独立点机会，04.03 追加同来源两点及与另一同级来源选序、点号不丢失。 |
| M2-R1-03 | `HKSourceRegistry.cpp` 补同槽替换与其他槽位同名合并贡献者冲突的预检，03.04 复跑重复贡献者替换拒绝、旧装备活性/日志保全；统一技能启动实际消费一次性历史快照和额度，死亡专项标志贯穿执行上下文。 |
| M2-R1-04 | `HKControlledNestingFrames.cpp` 与 `HKControlledNestingRouter.cpp` 三个技能启动分支归并至同一 `TryBeginCandidateExecution`；补明文专项依赖层级实际影响新窗口排序、同来源多单位可选自选序、跨入口同号/异载荷验证，错令牌及确认后条件失效原用例继续通过。S19A 迁移用例新增后席先询问的专项贯通验证；04.03 新增两点机会。 |
| M2-R1-05 | M1/M2 同走 `HKFrameAdvance.h` 七态循环进展门禁；父消费明确要求非零期待子号，等待记录在重建和帧释放时清空；05.19/20 追加重复恢复、空集关闭让位记录归零，原 05.02/06/16 的深层和重复交付验证保留。 |
| M2-R1-06 | M1/M2 统一使用 `FHKBudgetState::TryReserve`，先预留技能子帧预算再消费额度/历史快照；S19A 新增预算缺一技能额度保持 0，普通开局校验席序、体力、来源席/费用、重复局号，选牌实际实体必须仍在目标手牌区。新配装 Core 入口检查保留技能和追加处理号。 |
| M2-R1-07 | 单将配装真正把活跃辅印修正按概率/附加/只读通道注册，并将数量与预览激活数对照；迁移测试使用 S27 原 `MakeS27Snapshot` 正式配装夹具，新增无主印独立辅印、精确 DuplicateInnateSkill/DuplicateSupportSealKind/SupportLevelExceedsHero 拒绝及静态缺项槽诊断。N1 共享查询既有调用和 174 基线全部复跑。 |
| M2-R1-08 | M1、M2 外层循环和预算预留规则真实共用，普通事实包及受控事实包统一走 `TryPushFactPackageWindow`；公开业务包保持已提交历史，05.27 重投同号零新增 trace/预算，异载荷拒绝且零轨迹变更，05.24 同链计费和 05.26 JSON 定位反例续跑。M1 KP01～08 同批复跑共同实现。 |

**实测口径**　新增断言扩展现有 M2 具名测试，保持 83 项新名称和 182 项 M1 全部名称。按实际结构与依赖留证：M2 骨架能证明注册、校验、预算、请求、选序等断言；S11 原用例的真实出牌/结算区、轮限/双空，S19A.R4/R5 原用例的真实攻防/锦囊白名单诊断（含标点及嵌入 NUL 的完整 RootCommand/OperationInputs/InputSequence），S26/S27 的真实持久化与概率效果旧断言仍由旧批准用例通过，新内核尚无全部对应真实业务前提。其中 S19A.R4/R5 的新入口逐条等价诊断证据仍需核对，未用受控事实充抵正式行为。现行台账的 M2 标记保持，由独立审核者核定是否还存在迁移缺口；未自行改验收边界。

### 3. 006 77 行具名测试与源码断言索引

本表按现有具名自动化入口逐行列出，链接指向实际测试定义。测试运行成功证明其实际断言通过，具体并列分支与范围由独立审核者按 006 验收原文复核。

| 验收行 | 实际自动化入口（源码） |
| --- | --- |
| 01.01 | [`HeroKill.S28C01.01_01.CatalogCompletenessAndMissingDetection`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L58) |
| 01.02 | [`HeroKill.S28C01.01_02.DuplicateUnitAndDanglingReference`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L107) |
| 01.03 | [`HeroKill.S28C01.01_03.FourCategoriesDispatchResponsibility`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L125) |
| 01.04 | [`HeroKill.S28C01.01_04.UniqueWritePointNoResumeDuplicate`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L156) |
| 01.05 | [`HeroKill.S28C01.01_05.FourCardMoveRoutesHaveSingleOwner`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L173) |
| 01.06 | [`HeroKill.S28C01.01_06.HeroesSkillsAndMainSealGrantBaseline`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L195) |
| 01.07 | [`HeroKill.S28C01.01_07.SupportSealsElevenGroupsFiveStars`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L220) |
| 01.08 | [`HeroKill.S28C01.01_08.DeckThirtyKinds106CardsAndEquipBaseline`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L239) |
| 01.09 | [`HeroKill.S28C01.01_09.FixtureOnlyMomentsNotFormalDefinitions`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L268) |
| 01.10 | [`HeroKill.S28C01.01_10.AllMomentsHaveVerifyAndReverifyOwner`](../Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp#L283) |
| 02.01 | [`HeroKill.S28C02.02_01.LegalSampleBuildAndImmutability`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L17) |
| 02.02 | [`HeroKill.S28C02.02_02.SourcelessLightningVsMissingAttackSource`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L44) |
| 02.03 | [`HeroKill.S28C02.02_03.TwoBackingConvertAndZeroBackingVirtual`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L69) |
| 02.04 | [`HeroKill.S28C02.02_04.RejectDuplicateEntityBadOwnerAndNegativeHeal`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L95) |
| 02.05 | [`HeroKill.S28C02.02_05.DrawTwoOneBatchVsTwoDrawOneBatches`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L127) |
| 02.06 | [`HeroKill.S28C02.02_06.TwoPointDamageSharedDamageIdProjections`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L149) |
| 02.07 | [`HeroKill.S28C02.02_07.OverlappingTargetsKeepDistinctTargetItemIds`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L175) |
| 02.08 | [`HeroKill.S28C02.02_08.LegacyTimingAndTestFactBoundary`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L192) |
| 02.09 | [`HeroKill.S28C02.02_09.ValueStabilityAfterContainerRelease`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L221) |
| 02.10 | [`HeroKill.S28C02.02_10.ObserverMaskedProjectionZeroLeak`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L242) |
| 02.11 | [`HeroKill.S28C02.02_11.ThreeWaySeparationSelfTargetOnOtherDamage`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L262) |
| 02.12 | [`HeroKill.S28C02.02_12.SourcelessDeferredTargetAndSameSeatDedup`](../Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp#L280) |
| 03.01 | [`HeroKill.S28C03.03_01.SevenSeatRemoteListenerNoFactionFilter`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L38) |
| 03.02 | [`HeroKill.S28C03.03_02.FiveSourceCategoriesDistinguishable`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L59) |
| 03.03 | [`HeroKill.S28C03.03_03.SameSkillDifferentOwnersIndependent`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L84) |
| 03.04 | [`HeroKill.S28C03.03_04.RejectDuplicateAndBadAnchorZeroMutation`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L98) |
| 03.05 | [`HeroKill.S28C03.03_05.MergeTwoContributorsDeactivateOnlyOnLast`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L144) |
| 03.06 | [`HeroKill.S28C03.03_06.SlotReplaceGenerationNoRetroactiveMatch`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L164) |
| 03.07 | [`HeroKill.S28C03.03_07.DeadSeatDeathExclusiveVsNormalListener`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L192) |
| 03.08 | [`HeroKill.S28C03.03_08.MultiDisableTokensAndDedup`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L216) |
| 03.09 | [`HeroKill.S28C03.03_09.NonEventChannelsNeverAutoQueue`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L238) |
| 03.10 | [`HeroKill.S28C03.03_10.MainCollectorMatchesReferenceFullScan`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L261) |
| 03.11 | [`HeroKill.S28C03.03_11.SevenSeatSixHurtsTwoRemoteFourSelfTarget`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L300) |
| 03.12 | [`HeroKill.S28C03.03_12.TransferredDamageAndSourcelessFilter`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L325) |
| 03.13 | [`HeroKill.S28C03.03_13.DoubleDisableDeathSnapshotOnceAndNewEquipNoRetro`](../Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp#L359) |
| 04.01 | [`HeroKill.S28C04.04_01.CounterclockwiseAcrossZero`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L46) |
| 04.02 | [`HeroKill.S28C04.04_02.FrontSeatOptionalBeforeRearSeatMandatory`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L61) |
| 04.03 | [`HeroKill.S28C04.04_03.TwoMandatoryStableAndTwoOptionalOwnerChoice`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L76) |
| 04.04 | [`HeroKill.S28C04.04_04.SpecialStartAndDepOverrideAndCycleReject`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L114) |
| 04.05 | [`HeroKill.S28C04.04_05.TransientCostShortageRecheckedAfterEarlierSupply`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L135) |
| 04.06 | [`HeroKill.S28C04.04_06.LostCardOrEquipInvalidatesSuccessorZeroCost`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L161) |
| 04.07 | [`HeroKill.S28C04.04_07.SingleDeclineAllowsOwnOtherOptions`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L177) |
| 04.08 | [`HeroKill.S28C04.04_08.PaymentCancelScopeAndMandatoryReject`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L193) |
| 04.09 | [`HeroKill.S28C04.04_09.SameOpportunityDedupAndNewFactReentry`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L220) |
| 04.10 | [`HeroKill.S28C04.04_10.ZeroCandidatesCleanCloseNoBusyLoop`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L238) |
| 04.11 | [`HeroKill.S28C04.04_11.RearHighPrioMandatoryVsFrontLowPrioOptionalAndSpecialDep`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L249) |
| 04.12 | [`HeroKill.S28C04.04_12.S19MigrationTableForwardAndReverse`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L270) |
| 04.13 | [`HeroKill.S28C04.04_13.DeclineAndCancelIdempotentOnReentry`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L301) |
| 04.14 | [`HeroKill.S28C04.04_14.ThirdPartySelfAndDeferredTargetPreservesFactVictim`](../Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp#L320) |
| 05.01 | [`HeroKill.S28C05.05_01.GrandchildExitsBeforeSecondActionAndSibling`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L80) |
| 05.02 | [`HeroKill.S28C05.05_02.FiveAndTenLevelNestingWithTwoSuspends`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L117) |
| 05.03 | [`HeroKill.S28C05.05_03.OnlyTopOfStackOpenRequestAnswerable`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L161) |
| 05.04 | [`HeroKill.S28C05.05_04.RejectWrongIdentityAndTokenKeepOpenRequest`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L188) |
| 05.05 | [`HeroKill.S28C05.05_05.PreCommitRetryableVsPostCommitNoReplay`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L223) |
| 05.06 | [`HeroKill.S28C05.05_06.DuplicateChildResultDeliveryRejected`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L246) |
| 05.07 | [`HeroKill.S28C05.05_07.AdjacentFactsReenterSameSource`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L267) |
| 05.08 | [`HeroKill.S28C05.05_08.SourceDeathStopsFollowupAndTerminalZeroRequests`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L284) |
| 05.09 | [`HeroKill.S28C05.05_09.BudgetExactFitVsMinusOneFaultsWithDiagnostic`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L312) |
| 05.10 | [`HeroKill.S28C05.05_10.CrossWaitLoopConsumesRootBudgetNoOverflow`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L349) |
| 05.11 | [`HeroKill.S28C05.05_11.StateOwnershipAuditAndParallelPhaseRejected`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L375) |
| 05.12 | [`HeroKill.S28C05.05_12.ParentOrderPreservedAcrossChildQueueInit`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L387) |
| 05.13 | [`HeroKill.S28C05.05_13.ParentCancelDoesNotLeakToChildAndRestoresOnReturn`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L415) |
| 05.14 | [`HeroKill.S28C05.05_14.FirstMainEffectYieldsAndResumesSecondOnce`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L451) |
| 05.15 | [`HeroKill.S28C05.05_15.LastMainAndFirstAppendedSuspendAndResumeInOrder`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp#L478) |
| 05.16 | [`HeroKill.S28C05.05_16.CrossTypeFramesStrikeWindowJudgmentWindow`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L79) |
| 05.17 | [`HeroKill.S28C05.05_17.UnknownFrameNoProgressStallAndGenericCompat`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L114) |
| 05.18 | [`HeroKill.S28C05.05_18.SameRequestKindIsolatedByFrameKind`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L140) |
| 05.19 | [`HeroKill.S28C05.05_19.RealtimeCardSelectRebuildAndLeaveReturnTokenRefresh`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L176) |
| 05.20 | [`HeroKill.S28C05.05_20.EmptiedPoolLawfulClosureZeroEmptyRequest`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L207) |
| 05.21 | [`HeroKill.S28C05.05_21.YieldAuthorizationAndCrossSeqTokenRejection`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L223) |
| 05.22 | [`HeroKill.S28C05.05_22.AllTwelveFrameKindsTerminalCleanupZeroDeathClear`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L262) |
| 05.23 | [`HeroKill.S28C05.05_23.NonTerminalSourceDeathB76VsExplicitB289Exception`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L304) |
| 05.24 | [`HeroKill.S28C05.05_24.MultiProjectionZeroExtraBudgetAndSubPackageOneSlot`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L334) |
| 05.25 | [`HeroKill.S28C05.05_25.RemoveMidSubscriptionDropsDescendantsAndDeterministicTrace`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L364) |
| 05.26 | [`HeroKill.S28C05.05_26.FullRejectionOfReservedTestHandlersAcrossJsonAndCore`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L406) |
| 05.27 | [`HeroKill.S28C05.05_27.S21TriggerTimingTerminalConstraintPreserved`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L479) |
| 05.28 | [`HeroKill.S28C05.05_28.ManualWaitsVsContinuousInputTraceEquivalent`](../Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp#L524) |

### 4. M2 首次完整验收台账逐名定位

以下为本轮的对应新入口与仍需核对的原业务断言边界。全部旧名保持并由最终报告逐名验证。

| 原批准用例 | 新入口及验证内容 |
| --- | --- |
| `HeroKill.S11.Event.RequestGuardAndSingleParentRestore` | 05.01/03/04/06/16、M2.S11：请求身份和错令牌拒绝、一次父子结果消费。 |
| `HeroKill.S11.Intent.CancelThenCommit` | M2.S11、05.05/07/14/15：取消零效果及新机会；真实用牌与结算区承接仍需联验。 |
| `HeroKill.S11.Outcome.PriorityAndBudget` | 05.08/09/10/22、M2.S19A：终局/预算骨架，真实轮限双空暂未在新内核执行。 |
| `HeroKill.S19.Queue.SkipBrokenSuccessorWithZeroCost` | M2.S19、04.05/06/10：失效跳过、暂缺费用重验及无进度关闭。 |
| `HeroKill.S19.Registry.UniqueSourceAndStableOrder` | 03.01～10、04.11/12、M2.S19：稳定来源与 B68 更正精确顺序。 |
| `HeroKill.S19A.Budget.CrossSuspendShallowLoopAndReset` | 05.09/10/24/28、M2.S19A：跨等待根预算、根结束归零和缺一截断。 |
| `HeroKill.S19A.Fault.PartialCommitSealsAndPrecheckRetries` | 05.05/09/21、M2.S19A：预算先预留与请求重试；复杂实体牌部分提交仍需真实流程。 |
| `HeroKill.S19A.Gate.StartClosureAndReentryGuards` | 05.03/04/11/17/26、M2.S19A：普通预算锁、重入与非法配置拒绝。 |
| `HeroKill.S19A.R4.WhitelistBoundaryDiagnostics` | 05.04/09/21、M2.S19A：身份/令牌与超预算诊断骨架；原白名单元素边界完整诊断仍需新真实入口验证。 |
| `HeroKill.S19A.R5.WhitelistEmbeddedZeroDiagnostics` | 同上，原含嵌入 NUL 的根命令/序列无碰撞断言尚无新入口等价证据。 |
| `HeroKill.S19B.Skill.StronglyTypedJsonAndRealtimeTwoPointRecheck` | 05.26、04.05/06、M2.S19B：受限 JSON 和确认后二次重验。 |
| `HeroKill.S21.Chain.RejectNonterminalTimingBeforeDispatch` | 05.27、M2.S19B：合法末项、非法非末项、重复触发及同号重投。 |
| `HeroKill.S26.Loadout.ManifestSealsConflictsAndCombos` | M2.S26_S27：带主辅印新开局及原正式配置冲突。原 Data 持久化断言保留。 |
| `HeroKill.S26.Loadout.StaleStaticDataSlotDiagnostics` | M2.S26_S27：静态缺项槽位诊断、开局拒绝。 |
| `HeroKill.S27.Loadout.DualModeSingleHeroConsistency` | M2.S26_S27：Demo/Official 开局与独立修正分道，正式冲突诊断；真实概率及跨层持久化继续按 M5/M6 联验。 |

### 5. 第 2 轮五项硬门禁实测证据

1. **静态红线检查 (`Tools/Scripts/StaticGuard.bat`)**：退出码 **`0`**。
   - `[静态红线] 扫描 243 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。`
   - `[静态红线] ERROR 0 / WARN 0 / INFO 38`
   - `Kernel/` 目录当前 21 个手写 `.h/.cpp` 均 `< 800` 行（最长 `HKSourceRegistry.cpp` 784 行，其次 `HKKernelWritePoints.cpp` 780 行、`HKCombatKernel.cpp` 727 行，新增共享 `HKFrameAdvance.h`）；改动源码与测试注释按中文规范核对。
2. **本机 UE 5.4.3 编译 (`Tools/Scripts/BuildEditor.bat`)**：退出码 **`0`**，**0 错 0 警**（UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC `14.38.33145`，`HeroKillEditor Win64 Development`）。
3. **全量无头自动化回归 (`Tools/Scripts/RunHeadlessTests.bat`)**：退出码 **`0`**。
   - 报告路径：[`AutomationReports/Run_20261223_160428_f4003a/index.json`](../AutomationReports/Run_20261223_160428_f4003a/index.json)
   - 统计：**Total=265 / Succeeded=265 / Failed=0 / NotRun=0 / Warnings=0**；`MissingM1=0`（174 原基线 + 8 M1 KP 零差异全绿，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`），`NewM2=83` 全绿；与追加前第 2 轮报告双向名字差异 0。原 S27 夹具含 `OnS27OfficialTest` 私有任意时机，在 [第二次 264/265 报告](../AutomationReports/Run_20261223_160227_9c9edf/index.json) 验出普通开局拒绝；保留该负例，仅对新正例采用批准 `OnPhaseStart` 时机，不放宽普通解析，最终 265/265。
4. **Git 洁净与红线检查**：`git diff --check` 与 `git diff --cached --check` 退出码均 **`0`**；未跟踪源码行尾空白单独核验无发现，未发现构建脏产物；`HeroKillBattle.h` 与全部 174 项旧测试零改动。

### 6. 未验证边界（维持既有采纳口径）

- Shipping 独立打包剔除 `#if WITH_DEV_AUTOMATION_TESTS` 注入能力按规交由 **Step 39** 实编核销。
- 跨阶段真实攻防/濒死/无懈与 `05.16/18/22/23` 的真实业务帧按 `TEST_MIGRATION_REGISTER.md`（`007-R3-01`）留待 **M4/M5** 首次完整验收。

---

## 第 1 轮｜Step M2（`HK-CORE-007`｜Review Tier: `L2`）

- **日期／分支／基线**　2026-12-23／`codex/architecture-eval`／基线提交 `496fcf7`（Step M1 终审通过基线），工作目录 `D:\TEmp\HeroKill`。
- **实施目标**　全量核销 `HK-CORE-006` 的 `28C-01`（10 行）、`28C-02`（12 行）、`28C-03`（13 行）、`28C-04`（14 行）与 `28C-05`（28 行）受控骨架及 `05.26`（规则/牌/技能/主辅印 JSON 与 Core 测试保留号全拒绝）；按 `N1` 抽离中立只读技能能力查询模块 `Skills/HeroKillSkillCapabilityQuery.{h,cpp}`；按 `TEST_MIGRATION_REGISTER.md` 立即迁入并核销标明 `M2` 首次完整验收的既有测试。

### 1. 代码变更清单与行数核验

#### 新增 `HeroKillCore` 文件（全部全中文注释，仅依赖 Core，零 UObject/浮点/I/O/系统时间，`Kernel/` 单文件全部 `< 800` 行）
- `Source/HeroKillCore/Public/Skills/HeroKillSkillCapabilityQuery.h` / `Private/Skills/HeroKillSkillCapabilityQuery.cpp`：**N1 中立只读能力查询模块**，完整保留 `DoesSkillConsumeNumericParamForCards` 四类上下文判定（`TargetCount`、`DrawCount/Heal/DamageDelta`、`Distance/AttackRange` 须 `EFF_VIRTUAL_CARD_CONVERT` 的 `VirtualCardId` 存在且首效果为 `EFF_DEAL_DAMAGE`，严禁降级为普通 handler 白名单），并统一提供 `05.26` 测试保留处理号/时机拒绝门禁与 `S21` `EFF_TRIGGER_TIMING` 末项禁重校验。
- `Source/HeroKillCore/Public/Kernel/HKAtomicCatalog.h`（152 行） / `Private/Kernel/HKAtomicCatalog.cpp`（420 行）：13 族（G/T/D/M/C/A/H/L/J/N/S/P/Q）精确 **164 项**原子时刻封闭枚举、唯一写点归属目录、四分类（前/后/查/记）派发职责校验、引用完整性校验及旧时机字符串集中映射。
- `Source/HeroKillCore/Public/Kernel/HKAtomicEventModel.h`（221 行） / `Private/Kernel/HKAtomicEventModel.cpp`（385 行）：强类型不可变原子事实模型、`FHKFactParticipants / EHKSubscriptionRelation / EHKEffectTargetRule` 三分离结构、`FHKOpportunityKey` 去重键、多点实伤共享 `DamageId` 投影、观察者零泄密投影，以及严格隔离在 `#if WITH_DEV_AUTOMATION_TESTS` 内的封闭受控测试事实构造器（`TestKind` 1..16）。
- `Source/HeroKillCore/Public/Kernel/HKSourceRegistry.h`（232 行） / `Private/Kernel/HKSourceRegistry.cpp`（575 行）：独立 `(SourceInstanceId, SourceGeneration)` 全场注册表，支持五类来源（原生/主印/装备/状态/独立辅印）、五能力分道、合并贡献者末项失效、同槽替换防追认旧事实、多重封锁令牌去重与末锁恢复、离场/死亡一次性历史快照及独立逐席全扫对照收集器。
- `Source/HeroKillCore/Public/Kernel/HKWindowScheduler.h`（111 行） / `Private/Kernel/HKWindowScheduler.cpp`（363 行）：统一事件窗口调度器，实现专项依赖成环拒绝、B68 确定性排序（`PhaseOrder → SpecialDepOrder → StartSeat 起逆时针 → 同席强制先于可选 → 强制 Priority 降序 → 稳定业务键`，兼容 `S19` 迁移表 `3,1,1,4,2` / `0,0,1,0,0`）、同席同级可选自选序、暂缺费用可重验、单项放弃与 B65/B71/B72 支付取消范围。
- `Source/HeroKillCore/Public/Kernel/HKControlledNestingKernel.h`（332 行） / `Private/Kernel/HKControlledNestingKernel.cpp`（583 行） / `Private/Kernel/HKControlledNestingFrames.cpp`（713 行）：`FHKAtomicKernel` 受控嵌套与统一栈顶推进骨架，覆及全部 12 类强类型帧、主/追加效果分段让出与恢复、跨类型混栈（`Strike → AtomicWindow → Judgment → AtomicWindow`）、同种请求跨帧隔离路由、256 根预算写入前预留、实时候选重建与全帧类终局无副作用清空。

#### 既有文件外科式修改（零触碰 968 行 `HeroKillBattle.h` 与全部 174 项旧测试文件，生产期零新旧调度器互调）
- `Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp`：移除对旧 `HeroKillSkillEffects.h` 的依赖，改调中立 `FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards`。
- `Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp`：隔离期 `DoesSkillConsumeNumericParamForCards` 委托至 `FHeroKillSkillCapabilityQuery`，实现旧执行器 / 单将配装 / 新内核三方共用唯一真值。
- `Source/HeroKillCore/Private/Kernel/HKCombatKernel.cpp`（790 行）：`IsReservedTestHandlerId` 委托至 `FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId`。
- `Source/HeroKillData/Private/StaticData/HeroKill{Rules,Cards,Skill,Seal}Json.cpp`：落地 `05.26` JSON 全拒绝测试保留处理器与时机（覆盖规则 `effectHandlers`、卡牌效果与时机、技能效果与 `listenTiming`、主/辅印追加子效果 `handlerId` 与 `triggerTiming`）。

#### 新增 `HeroKillTests` 自动化测试文件（共 83 项新用例）
- `Source/HeroKillTests/Private/HeroKillS28C01CatalogTest.cpp`（10 项：`HeroKill.S28C01.01_01`～`01_10`）
- `Source/HeroKillTests/Private/HeroKillS28C02EventModelTest.cpp`（12 项：`HeroKill.S28C02.02_01`～`02_12`）
- `Source/HeroKillTests/Private/HeroKillS28C03SourceRegistryTest.cpp`（13 项：`HeroKill.S28C03.03_01`～`03_13`）
- `Source/HeroKillTests/Private/HeroKillS28C04WindowSchedulerTest.cpp`（14 项：`HeroKill.S28C04.04_01`～`04_14`）
- `Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingA_Test.cpp`（15 项：`HeroKill.S28C05.05_01`～`05_15`）
- `Source/HeroKillTests/Private/HeroKillS28C05ControlledNestingB_Test.cpp`（13 项：`HeroKill.S28C05.05_16`～`05_28`，含 `05.26` 四类 JSON + Core 全拒绝）
- `Source/HeroKillTests/Private/HeroKillM2MigrationRegressionTest.cpp`（6 项：`HeroKill.M2.*`，覆盖 N1 能力查询四类真值及台账 M2 首次完整验收的 `S11`、`S19.Queue/Registry`、`S19A`、`S19B.Skill`、`S21` 末项限制与 `S26/S27` 单将配装一致性）

### 2. 五项硬门禁实测证据

1. **静态红线检查 (`Tools/Scripts/StaticGuard.bat`)**：退出码 **`0`**。
   - `[静态红线] 扫描 241 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。`
   - `[静态红线] ERROR 0 / WARN 0 / INFO 38`
   - `Kernel/` 目录全部 18 个文件最长为 `HKCombatKernel.cpp`（790 行），100% 满足 `< 800` 行红线。
2. **本机 UE 5.4.3 编译 (`Tools/Scripts/BuildEditor.bat`)**：退出码 **`0`**，**0 错 0 警**。
   - 引擎路径：`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`（UE 5.4.3）
   - 工具链：Visual Studio 2022 MSVC `14.38.33145` + Windows SDK `10.0.19041.0`
   - 目标：`HeroKillEditor Win64 Development`
3. **全量无头自动化回归 (`Tools/Scripts/RunHeadlessTests.bat`)**：退出码 **`0`**。
   - 报告路径：[`AutomationReports/Run_20261223_151733_2b8ff2/index.json`](../AutomationReports/Run_20261223_151733_2b8ff2/index.json)
   - 统计：**总计 265 / 成功 265 / 失败 0 / 漏跑 0 / 警告 0**。
   - 逐名对账：M1 基线 182 项（原 174 项基线零差异 + 8 项 M1 `KP01`～`KP08`）`MissingFromM1Baseline = 0`，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 通过；M2 新增 **83 项** 100% 全绿。
4. **Git 洁净与红线检查**：`git diff --check` 退出码 **`0`**；`HeroKillBattle.h` 与全部 174 项既有旧测试文件零改动；无构建脏产物混入版本库。

### 3. 未验证边界与后续接手步骤

- **Shipping 构建测试注入剔除实编（`05.26`）**：所有受限测试构造与受控测试事实入口均已严格包裹在 `#if WITH_DEV_AUTOMATION_TESTS` 中，且 Data/Core 的测试保留号拒绝校验在所有构建配置中常驻生效；本步开发机未执行独立 Shipping 打包编译，按 `Plan.md` 与 `HK-CORE-006/STATUS.md` 规定记入本边界，由 **Step 39** 统一实编核销。
- **跨阶段真实攻防/濒死/无懈/多来源断言**：按 `TEST_MIGRATION_REGISTER.md`（落实 `007-R3-01`），涉及真实攻防/生命濒死/四步判定/多层无懈的 `S12～S15`、`S20/S21` 跨阶段项、`S22`、`S28/S28A/S28B` 留待 **M4/M5** 首次完整核销，本步绝不用受控事实提前冲抵。
