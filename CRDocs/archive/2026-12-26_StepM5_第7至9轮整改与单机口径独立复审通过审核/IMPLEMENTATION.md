# Step M5｜执行记录（IMPLEMENTATION）

## 第 9 轮｜Step M5 · 2026-12-26 · Executor · L2

### 编码前锁定的验收依据

依据 [第 8 轮反例](REVIEW.md) 和 [009 定稿](../../../PlanDocs/HK-CORE-009/PROPOSAL.md#L40)，用户确认后执行。旧核与 174 旧名保留至 M6。

- 03 同实例跨入口只统一账本仍会被无目标预过滤。沿 Quota 的席 1 Target +1，先自摸后实杀，应扣 2 次、技能流 2、余牌 5。无印、非目标、减零和卸印不能多抽。
- 10 真实选目标引入后仍在建队前记生效。沿 Wait，自然成功后挂起期间两标志均假，非法重试不变，恢复只结清一次。核对嵌套、失效、中止。
- 09 猜测只排除了 None。沿 Suit，拒绝非法花色时不清请求、不发 S14/S15、不移牌、不扣血，不额外消耗，原序号合法重试。
- 01 对照 S25SealRuntimeGates:295/534，同一被动技装印直接拒绝与栈内隔离，同一转化底牌取消重试及同武器支付正反例。五窗按来源及事实独立验，11.06～09 用非终局死亡、存活和两类真实群攻、仿用新事件，禁止替身主动技或两张原牌抵扣。正式英雄归 31E。

### 第 9 轮整改与复验索引

分支 `codex/architecture-eval`，基于 `34ed5b1` 和第 8 轮第三批未提交工作树。按三轮规则移出[第 6 轮](../../archive/2026-12-25_StepM5_第6轮整改与独立复审审核/INDEX.md)，更新[归档索引](../../archive/INDEX.md)。第 7、8 轮结论保留。以下四项由执行者提交复核，未自行核销。

| 原问题 | 断点与统一修法 | 第 9 轮实测与断言 |
| --- | --- | --- |
| M5-R1-03 | 前轮统一了扣次，但登记、收集及部分授权仍先按无目标额度淘汰来源。[登记和实杀收集](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L255)区分尚未确定目标与已确定防御席。配装监听先解析事件角色，转化预检、底牌和提交传递同一作用席。整张多目标牌无唯一目标，逐项按实际目标检查，沿用唯一账本。 | [TargetQuota](../../../Source/HeroKillTests/Private/HeroKillM5R9SettlementTest.cpp#L22) 复用同一实例和世代，席 1 增额与耗尽基础额度后再登记均多判一次。无印、非目标、减零、卸印对照核对计次、三流、自然分母及实牌。原 Cross、Hold 和批内竞争继续运行。 |
| M5-R8-10 | 上轮只加选目标等待，旧判定仍即时记账。[判定与结清](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L435)把待结判定键和已执行标志放回原窗。[恢复](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L433)等末项子树退出，队列完成或释放时按原键结清一次，失效项跳过，已执行项保留。 | [DeferredWindow](../../../Source/HeroKillTests/Private/HeroKillM5R9SettlementTest.cpp#L104) 验 9999 自然成功时未结清、未生效，拒绝、重试、重放、末项移牌嵌套、终局未执行、原候选死亡后重选、首项后死亡跳过次项。核对原键、三流、扣次和漏斗。死亡时点由测试钩子注入。 |
| M5-R7-09 | 只排除 None 仍接受越界枚举。[公共决策校验](../../../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp#L53)与攻心处理器共用实体花色判定，清请求前拒绝越界和无关字段。公共策略从 CardIO 拆出。 | [攻心真实请求](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L174) 依次拒绝 0、5、255 和放弃，核对序号、事实、体力、牌、计次与三流后合法重试，保留攻心和舍身时序测试。 |
| M5-R1-01 · 123 | 替身主动技绕过被动的印修正。[明确请求结束出牌](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L469)用指定实例、世代和阶段角色只读预检，成功仍走正常 T05、T06 调度与重验。 | [123](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L270) 同一强制来源装同一加费印，空栈拒绝后正常结束出牌，栈内隔离再由可选技支付。另验无加费入口可用。 |
| M5-R1-01 · 127 | 只读意图归调用方持有，前轮没有验证取消且更换了支付实体。 | [127](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp#L880) PreviewStrikeEligibility → 丢弃草稿 → 原底牌重建 → 换印后 TryBeginStrike 重验。核对无请求、无栈、编号和三流不动。同一射程 2 武器先因移出后超出剩余攻击范围被拒，卸减距印后真实支付入弃堆并命中，手牌底牌保留。 |
| M5-R1-01 · 五窗 | 汇总确认数无法证明每个时点。 | [WindowProof](../../../Source/HeroKillTests/Private/HeroKillM5R9SettlementTest.cpp#L179) A02、M06 用实杀，H08、L01 用伤害，J07 用判定。各自独立对局验证来源与事实、确认前卸印、漏付原序号重试、实付、选目标前重装、按锁定量摸 1、计次、三流及后继。 |
| M5-R1-01 · 11.06～09 | 终局和第二张原牌掩盖了实际分支。[群攻仿用](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L137)由登记用途授权，锁定本人本回合最近结清的主动群攻，校验新底牌并独立发 C08，沿正式锦囊链重新结算。 | [11.06～08](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L535) 实拆最后一马，另有同阵营存活者，反死与存活均非终局，伤之卸分别 0、1 判并查武器去向。非杀、自伤沿用隔离层。[11.09](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L586) 烽火、万箭各验无前牌与错牌拒绝，原牌和另一张普通底牌仿用均被无懈抵消，事件、判定键独立，C08 一次、C07 零次，授权扣一次。 |

### 验证与边界

- 本机 Win64 UE 5.4.3，`Tools/Scripts/BuildEditor.bat` 和 `RunHeadlessTests.bat` 最终退出 0。[第一批 481](../../../AutomationReports/Run_20261226_182436_93426e/index.json)、[第二批 482](../../../AutomationReports/Run_20261226_182720_8cd1b6/index.json)。第三批初跑 127 断言误查“距离”，按预检实际“支付移出装备后目标超出剩余攻击范围”收紧断言。[合并回归 483](../../../AutomationReports/Run_20261226_183350_f54e12/index.json)，补失效场景后[最终 483/483](../../../AutomationReports/Run_20261226_183516_851e10/index.json)，0 失败、0 警告、0 漏跑。第 8 轮 480 名及[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) 174 名全部成功，含旧入口 Fuzz。
- 同步隔离副本 Core，171 个文件逐字节一致。原审核探针未改，`HeroKill.Review8.Quota/Suit/Wait` 从[第 8 轮 0/3](../../../AutomationReports/M5R8Audit/index.json)到[执行者复跑 3/3](../../../AutomationReports/M5R9Audit/index.json)。本地报告与副本仅供复查，永久断言已在主工程。
- `StaticGuard.bat` 330 文件，最长 993 行，0 错 0 警，44 条信息。工作区与暂存区 `git diff --check` 通过。仅覆盖本机无头内存夹具，未验证打包和真人界面。仿用为两种群攻的最小授权来源，完整奸雄仍归 31E。旧核及旧名保留至 M6 切流，M2-D04 持久化归 M6，D05 归 Step 39。等待独立 L2 复审。

## 第 8 轮｜Step M5 统一治本整改 M5-R1-01、03 与 M5-R7-09（三批合并交付：唯一额度仲裁、双向互斥、四角色分离、127 数值消费、117/118/115/122/123/126/142 窗口与台账补证、攻心 32D 与舍身 N1 重建、目录/观察者公开投影与 28C-11 实战补证）· 2026-12-26 · Executor · Review Tier `L2`

写入第 8 轮前，已按三轮保留规则将第 5 轮完整归档至 [`archive/2026-12-25_StepM5_第5轮整改与独立复审审核/`](../../archive/2026-12-25_StepM5_第5轮整改与独立复审审核/INDEX.md) 并更新 [`archive/INDEX.md`](../../archive/INDEX.md)。本轮按用户拍板的 **M5 第 8 轮统一治本方案（方案 3A，3 批独立对话落地、合并 1 次第 8 轮 L2 送审）** 完整整改第 7 轮 3 项 P1（`M5-R1-01`、`M5-R1-03`、`M5-R7-09`），保留旧核 `HeroKillBattle.h` 与 174 项既有批准测试零改动，停在 M5 等待独立 L2 复审，未启动 M6。

### 分批改动总览

1. **第 1 批（Commit `06d85fe`｜底座与求值统一）**：
   - **唯一额度仲裁层（方案 3A，`M5-R1-03`）**：新增 [HKBattleFlowQuotaAndModifiers.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowQuotaAndModifiers.cpp)，废除静态/动态双账本，全内核统一收口至 `ResolveSourceQuotaPolicy`、`TryLockProbQuotaBeforeRoll`、`FinalizeProbQuotaAfterRoll` 与 `TryConsumeSourceQuotaUnified`，覆盖 `LoadoutFlow`/`ActiveSkillFlow`/`BattleFlowWindows`/`BattleFlowCardIO`/`BattleFlowSealsAndProb`/`BattleFlowDiagnostics` 及 `EvaluateHookBatch` 的 `OnActivate`/`OnSuccess` 协同锁定与挂起恢复不重扣。
   - **正式配装与手工绑定双向写前互斥（`M5-R1-01`）**：在 `TryBindSeatSealLoadout`、`TrySwapSeatSupportSlots`、`TrySetSeatLoadoutSlot(s)` 落地按席双向原子写前互斥，拒绝零副作用且不破坏开放请求与同窗后续。
   - **四角色分离唯一解析器（`M5-R1-01` / 台账 125）**：新增 [HKLoadoutRoles.cpp](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutRoles.cpp)，分离监听订阅者 / 事件参与席 / 辅印 `Target` 作用域席 / 效果受益席，贯通 `H02`/`H08`/`H09`/`A14` 与无源、自伤、转伤、0 伤、阵亡边界。
   - **统一支付后修正视图（`M5-R1-01` / 台账 127）**：`ResolveSeatActionModifiers` 接入 `HKStrikeFlow`/`HKTrickFlow`/`HKActiveSkillFlow`/`HKBattleFlowCardIO`，移除 `ValidateLoadoutConvert` 对距离/目标数的一刀切拦截，打通转化杀距离（含支付后失距与取消重试）与主动技 `TargetCount` 压零拒绝/卸印恢复，保留不适用 `Distance` 与未读 `Damage` 诊断。
2. **第 2 批（Commit `34ed5b1`｜窗口挂起与配装台账补证）**：
   - **117 效果前真实挂起**：在 `FHKWindowContext` 与 `EHKFlowRequestKind` 新增 `LoadoutEffectTargetSelect`，`RequireTargetChoice` 判定成功后在效果执行前真实挂起，挂起期间降级/换槽保持已锁定等级 3、阈值 6000 与摸 2，另一槽独立摸 1。
   - **118 统一锚点重验与三类明确原因**：出队、确认、费用后恢复三点统一复用 `RevalidateListenerAnchorAndQuota`（校验 `OwnerSeat+AnchorKey+InstanceId+Generation`），明确区分 `来源已不在位`/`来源已被封锁`/`次数额度已耗尽`，拦截同名异槽顶替与跨席错锚。
   - **115 结构化槽位错误回指**：补充 `TrySetSeatLoadoutSlot(s)(..., FHeroKillSealSlotError&)` 重载，保留 `ConflictingSlot` 冲突槽回指并与单将预览一致。
   - **122/123/126/142(D04 运行期) 补证**：补齐 122 `SUB_LOW_DRAW` 与预算快照、123 原定义驱动与空栈拒绝/栈内跳过对照、126 父生效轨迹单次消费与故障快照、142/D04 运行期常驻对照（含 `Global` 无源/补源与 131/132 诊断）。
3. **第 3 批（本次收口｜特殊交互重建、目录与观察者投影、28C-10/11 补测、公开 API 中文注释与五项门禁）**：
   - **攻心重建（`M5-R7-09` / `32D-10～13`）**：[HKSpecialInteractionFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp) 校验发动者有手牌且非自指 → 目标先猜并锁定发布唯一 `S14` → 从发动者手牌盲抽暂存至结算区（先存游标再派移牌窗，交最后手牌触强运补牌后不换牌） → 按发动者有效花色揭示发布唯一 `S15` → 猜对无伤，猜错造成 1 点 `IndependentSkill` 独立伤（杀伤限定印零判，暂存牌不可自救/弃取/作致伤底牌） → 终局优先停派，非终局存活含救回交目标手牌、死亡退发动者手牌。
   - **舍身重建（`M5-R7-09` / `009-R2-N1`）**：[HKCardMoveWritePoint.h](../../../Source/HeroKillCore/Public/Kernel/HKCardMoveWritePoint.h)/[cpp](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp) 新增 `EHKDrawDestinationKind::SettlementPrivateAssign`，摸入私密暂存区不经发动者手牌中转、不产假 `M07`、支持跨弃牌堆回收；双堆耗尽 0 张不故障不挂起不发 `S16/S17`；实得 `K>=1` 张发布唯一 `S16` 并开 `DirectAssignSelect`；[HKBattleFlowTypes.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h) 增 `ChosenTargetSeats` 且 [HKBattleFlowCardIO.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp) 落地策略门禁，非法分配（如 `[1,7]`/数量不符/阵亡席）零副作用拒绝并保留原 `RequestSeq`，同序号合法提交 `[1,2]` 后直入目标手牌发 `M11/M12/M06` 与每批一次 `S17`；外部与 [HKWindowListenerExecution.cpp](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp) 嵌套统一走真实选择链并检查全部移牌/摸牌返回值。
   - **目录、观察者投影、28C-11 实战缺陷修复与公开 API 中文注释**：[HKAtomicCatalog.cpp](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L234) 更正 `S14/S15→32D`、`S16/S17→32I`；[HKEventFrame.h](../../../Source/HeroKillCore/Public/Kernel/HKEventFrame.h#L257) 与 [HKBattleFlowDiagnostics.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L240) 补齐 `RevealedPindianCardIds`、`RevealedGongxinCardId`、`PublicHarvestPoolCardIds`；修复实战 28C-11 发现的两处内核缺口（[HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L428) 多目标杀强化按 `StrikeEventId` 按张仅判一次；[HKDyingDeathFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L94) 濒死帧发布 `L01` 事实窗）；按单一职责拆出 [HKBattleFlowContexts.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h) 并补全 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 全部公开 API 的参数、返回值与错误契约中文注释。

### Rules.md 第九条逐条对照表（原断言位置 / 输入时点 / 批准变化 / 新入口 / 反例与守恒证据）

| 编号与缺陷 | 原断言位置与输入/时点 | 批准变化说明 | 新内核入口与常驻用例 | 反例与状态守恒证据 |
| --- | --- | --- | --- | --- |
| `M5-R1-03` / `009-R2-N2` | 正式装配自带主动技与 `TryRegisterCombatProbSource` 同实例跨入口（`OnActivate`/`OnSuccess`） | 无（采纳方案 3A：允许跨通道并共享唯一额度仲裁） | `ResolveSourceQuotaPolicy` / `TryLockProbQuotaBeforeRoll`；[Batch1FoundationTest](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp) | 覆盖 `Cross` 全 5 分支、`Hold` 挂起保许可、转化杀限次，核对回合/整局计次、技能流、自然分母与实得一致 |
| `M5-R1-01` 双向互斥 | `SeatLoadouts` 与 `TryBindSeatSealLoadout` 运行期同席并存 | 无（009 采纳按席写前原子互斥） | `TryBindSeatSealLoadout` / `TrySetSeatLoadoutSlot(s)`；[Batch1FoundationTest](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp) | 开放请求期间双向写前拒绝，实例数、旧槽、世代、计次、技能流不变且原请求可合法提交 |
| `M5-R1-01` / 台账 125 | [S25CrossSourceAndSwapTest.cpp#L21](../../../Source/HeroKillTests/Private/HeroKillS25CrossSourceAndSwapTest.cpp#L21) 四象限五例（`H02`/`H08`/`H09`/`A14`） | 无 | [HKLoadoutRoles.cpp](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutRoles.cpp)；[Batch1FoundationTest](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp) | 五例（均败/仅攻成/仅防成/均成/2 血阵亡）血量、手牌、三来源次数、技能流、漏斗、追加全一致，另验无源/自伤/转伤/0 伤 |
| `M5-R1-01` / 台账 127 | [S25SealRuntimeGatesTest.cpp#L445](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp#L445) 转化杀距离 + Self 摸牌目标压零 | 无 | `ResolveSeatActionModifiers`；[Batch1FoundationTest](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch1FoundationTest.cpp) | 无印超距、+1 合法与取消重试、+1−1 超距；目标压零拒绝且手牌/次数不变，卸印恢复；不适用 `Distance`/未读 `Damage` 诊断与原值不变 |
| `M5-R1-01` / 台账 115/117/118 | [S24SealLoadoutTest.cpp#L105/160/385](../../../Source/HeroKillTests/Private/HeroKillS24SealLoadoutTest.cpp) 冲突槽回指、确认后选目标挂起降级、出队/确认/费用锚点重验 | 无（替换 R7 结算后降级为效果前真实挂起） | `LoadoutEffectTargetSelect` / `RevalidateListenerAnchorAndQuota` / `FHeroKillSealSlotError`；[Batch2WindowAndLoadoutTest](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch2WindowAndLoadoutTest.cpp) | 挂起期降级仍按锁级 3/6000 摸 2、另槽摸 1；三类原因明确区分，拦同名异槽顶替与跨席错锚；`ConflictingSlot` 回指一致 |
| `M5-R1-01` / 台账 122/123/126/142 (`M2-D04` 运行期) | [S25SealRuntimeGatesTest.cpp#L296/417/810](../../../Source/HeroKillTests/Private/HeroKillS25SealRuntimeGatesTest.cpp)、[S26](../../../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp#L139)/[S27](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L84) | 无（运行期不复用单将预览 `GlobalSourceContextRequired` 文案） | [Batch2WindowAndLoadoutTest](../../../Source/HeroKillTests/Private/HeroKillM5R8Batch2WindowAndLoadoutTest.cpp) | 补齐 `SUB_LOW_DRAW` 与预算快照、原定义转化与空栈拒绝/栈内跳过、父生效单次消费、142/D04 五星十级 4900+双/三席+`Global` 无源/补源+131/132 |
| `M5-R7-09` 攻心（`32D-10～13` / 155/157/161） | [32D.md#L52](../../../PlanDocs/HK-CORE-005/Steps/32D.md#L52)、[S28BReviewFixesTest.cpp#L381](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L381) | 已批准变化：按 `32D-10～13` 改为目标先猜锁 `S14`→盲抽发动者手牌→`S15` 揭示→猜错独立伤 1；同步修订 `S28C10.11` | [HKSpecialInteractionFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp)；[S28C10.11](../../../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp#L575)、[M5.R8.Special.Gongxin32DMatrix](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L89) | 固定同牌仅改猜测做猜对/猜错对照；杀伤印零判；暂存药不可自救；末手触强运不换牌；有效花色光环；存活/救回交目标、非终局死退发动者、终局停派；实体守恒 |
| `M5-R7-09` 舍身（`009-R2-N1` / 155/157/162/165） | [S28BReviewFixesTest.cpp#L360](../../../Source/HeroKillTests/Private/HeroKillS28BReviewFixesTest.cpp#L360)、[S28BRound2FixesTest.cpp#L357](../../../Source/HeroKillTests/Private/HeroKillS28BRound2FixesTest.cpp#L357)、[S28BRound3FixesTest.cpp#L282](../../../Source/HeroKillTests/Private/HeroKillS28BRound3FixesTest.cpp#L282) | 无（废弃预填直分绕行，外部与嵌套统一走 `S16`+`DirectAssignSelect`+`S17`） | `SettlementPrivateAssign` / `ChosenTargetSeats`；[S28C10.12](../../../Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp#L620)、[M5.R8.Special.SheshenN1AndNestedSelect](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L263) | 双空 0 张不故障不挂起无 `S16/S17`；跨回收守恒；非法 `[1,7]`/缺量/阵亡席/放弃零副作用拒绝且保留原 `RequestSeq`/序号/三流/诊断；同序号合法 `[1,2]` 直入目标发 `M11/M12/M06/S17` 无假 `M07`；监听嵌套同链 |
| 目录/观察者投影/28C-11/装备与五窗 | [CATALOG.md#L236](../../../PlanDocs/HK-CORE-006/CATALOG.md#L236)、[28C-11.md](../../../PlanDocs/HK-CORE-006/Steps/28C-11.md) | 无 | [M5.R8.CatalogAndObserverPublicProjections](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L387)、[S28C11RealBattleCombatParity](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L422)、[EquipBoundariesAndFiveWindowLoadoutParity](../../../Source/HeroKillTests/Private/HeroKillM5R8SpecialAndParityTest.cpp#L575) | `S14/15→32D`、`S16/17→32I`；拼点/攻心/五谷揭示前后逐席投影；11.03 精准败入盾、04-05 两杀多目标、06-08 实战拆马/反死同窗后继、09 仿用连续实战；装备装卸重装换代与辅印边界；五窗配装换卸恢复 |

### 隔离副本 `Temps/M5R7Independent` 只读同步复跑说明（副本不入业务工程）

仅用 `robocopy /MIR` 将最新 `Source/HeroKillCore` 只读同步至本机 `Temps/M5R7Independent/Source/HeroKillCore`（审核者原测试文件一行未改），增量编译退出码 `0`。运行结果（[副本报告](../../../AutomationReports/M5_R8_Probe/index.json)）：
- **`HeroKill.AuditR7.Cross`、`Five`、`Mix` 全部转绿（`Success`）**，且 `Hold`、`Edges`、`Global`、`Duplicate`、`Modifiers`、`Legal`、`Collateral`、`AuditR6.SharedBatchQuota`、`AuditR5.ProbabilityQuota` 均保持 `Success`（12/14 通过）。
- 其余 4 项 R7 旧探针因副本测试本身仍按旧行为编写，但日志均证实新行为已生效：
  - `Choice`：手牌保持 `4`（不再提前跳为 `6`），证实已在 `LoadoutEffectTargetSelect` 效果前真实挂起；完整降级恢复闭环见主工程 `HeroKillM5R8Batch2WindowAndLoadoutTest`。
  - `Numeric`：无印拒绝、`+1` `TryBeginStrike` 真实成功（计次 `0→1` 并挂起 `StrikeDodge`）、`SEAL_UNSUP_DIST`/`SEAL_UNREAD_DMG` 诊断通过；旧探针未关闭 `StrikeDodge` 请求导致后续 `TryActivateActiveSkill` 被开放请求拦截，完整取消/卸印闭环见主工程 `HeroKillM5R8Batch1FoundationTest`。
  - `Guess`：首条断言 `ResponderSeat == 1` 通过；旧探针后续仍以 `ResponderSeat = 0` 提交并在不可放弃请求上 `while (K.HasOpenRequest())` 死循环，完整 32D 闭环见主工程 `S28C10.11` 与 `M5.R8.Special.Gongxin32DMatrix`。
  - `Assign`：`HasOpenRequest() && Kind == DirectAssignSelect` 与 `S16 == 1` 通过；旧探针未提交分配决策即断言 `S17 == 1`，完整 N1 闭环见主工程 `S28C10.12` 与 `M5.R8.Special.SheshenN1AndNestedSelect`。

### 原工程五项硬门禁（Step M5 第 8 轮）

1. **全中文注释与公开 API 契约**：新增与修改源码全部中文注释，生产代码零审查轮次编号；已补齐 [HKBattleFlowKernel.h](../../../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h) 等公开 API 的用途、参数、返回值与错误契约中文注释。
2. **静态红线与单文件 `< 1000` 行门禁**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`，末两行摘要：
   - `[静态红线] 扫描 328 个手写文件，最长 993 行（Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp）。`
   - `[静态红线] ERROR 0 / WARN 0 / INFO 44`
3. **UE 5.4.3 编译门禁**：`Tools/Scripts/BuildEditor.bat`（引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 `14.38.33145`，Windows SDK `10.0.19041.0`，目标 `HeroKillEditor Win64 Development`）退出码 `0`，0 错误、0 警告。
4. **全量无头自动化回归门禁**：`Tools/Scripts/RunHeadlessTests.bat`（`StartsWith:HeroKill;Quit`）退出码 `0`，共计 **480/480 通过**（0 失败、0 警告、0 漏跑），含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`（`Success`）与全部 174 既有批准测试零改动。[全量报告](../../../AutomationReports/Run_20261226_125049_eb66b4/index.json)
5. **Git 洁净与隔离门禁**：`git diff --check` 与 `git diff --cached --check` 均退出 `0`；旧核 `HeroKillBattle.h` 与 174 项旧测试零改动；无 `Binaries/`、`Intermediate/`、`Saved/`、`Temps/` 混入版本库。

### 未验证边界

限本机无头、隔离战斗内核与纯内存自动化夹具；`M2-D04` 运行期核销结论交第 8 轮独立 L2 审核者复核裁定；`M2-D04` 跨层持久化、切流与拆旧归 Step M6，正式牌库、实机、Shipping 及 `M2-D05` 沿用 [DEFERRED.md](DEFERRED.md)。本轮停在 M5，未启动 M6。

---

## 第 7 轮｜Step M5 整改 M5-R1-01、03（配装装配层驱动真实结算、强制加费真实时点隔离、逐机会锁定共享额度与原断言逐条复验）· 2026-12-25 · Executor · Review Tier `L2`

写入第 7 轮前，已按三轮保留规则把第 4 轮完整归档至 [`archive/2026-12-25_StepM5_第4轮整改与独立复审审核/`](../../archive/2026-12-25_StepM5_第4轮整改与独立复审审核/INDEX.md)，并更新 [`archive/INDEX.md`](../../archive/INDEX.md)。本轮依据 [REVIEW.md](REVIEW.md) 第 6 轮意见整改 `M5-R1-01`、`M5-R1-03`。

### 根因复盘

第 4～6 轮反复被退回，原因有三，均为局部缺口，帧栈、来源注册表、概率运行期和挂起恢复主体没有问题：

1. **缺装配层**：新内核没有“配装 → 内核来源”的转换，验收用例只能手造 `FHKSealSlotBinding`、手填阈值或修正数组，无法证明正式配装真实驱动结算（台账 120、142）。
2. **实杀时点只登记未发布**：`BeforeStrikeDamage` 映射 H02、`AfterStrikeDefended` 映射 A14，但实杀流程不发布这两个事实。上轮只好改挂 A07/M06，得到与原例相反的结果（台账 130）。
3. **额度的检查、掷骰和扣次分离**：批内按批前余额放行全部处理器，掷骰后才扣次且忽略失败返回，共享额度的第二个处理器也能执行（SharedBatchQuota）。

此外，上轮用例自编了近似断言，未按原例逐条对照。本轮先补上述三处结构缺口，再按原断言逐条复验。

### 改动清单

1. **`M5-R1-03`｜逐机会锁定额度**
   - [HKProbabilityRuntime.h](../../../Source/HeroKillCore/Public/Kernel/HKProbabilityRuntime.h#L143) 的 `EvaluateHookBatch` 新增 `TryLockQuota` 回调。批内按稳定顺序处理每个机会，先核验并立即扣减额度，再抽样。锁定失败的来源不抽样、不计入分母、不产生记录（[实现](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L250)）。
   - 攻防精准/盾、强化、伤后 0～4 阶段和群攻四个入口，统一经 [HKBattleFlowSealsAndProb.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L422) 的同一锁定回调，取消“整批判定后再逐项扣次”。同一实例在同一批内由多个处理器登记时，按机会依次占用共享额度，判定、扣次和执行许可保持一致。
2. **`M5-R1-01-A`｜强制技能加费按原战斗分支处理**
   - 窗口改用有效费用（基础费用加辅印增量）判定强制技能（[HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L41)）。
   - 栈内触发时，隔离跳过该技能，写日志 `ListenerSkipped:Fact=…:Source=…:Skill=…:Seat=…:原因`，不计次、不耗技能流、不中断后续推进。
   - 直接发动时拒绝（[HKActiveSkillFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp#L81)）。两条分支的原因文案均与[原战斗分支](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillCombatHooks.cpp#L103)一致。
3. **`M5-R1-01-B`｜实杀发布 H02 与 A14**
   - 伤前发布 H02 事实（[HKVitalityFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L560)），伤害修正只允许挂在 H02（[入口约束](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L198)）。
   - 杀被完全闪避后按目标项发布 A14（[HKStrikeResolve.cpp](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L226)）。
4. **`M5-R1-01-C`｜配装装配层**
   - 新增 [HKLoadoutAssembly.h](../../../Source/HeroKillCore/Public/Kernel/HKLoadoutAssembly.h)、[HKLoadoutAssembly.cpp](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp)、[HKLoadoutFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp) 和 [HKActiveSkillFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKActiveSkillFlow.cpp)。
   - 开局时，用原技能定义、印记定义和槽位生成内核来源，并复用原校验器的稳定键、覆盖、限幅、合并和独立策略。运行期以 `TrySetSeatLoadoutSlot(s)` 换槽，用 `GetSeatLoadoutDiagnostics` 输出与原诊断逐字一致的结果。
   - 结算日志固定为 `WindowExec:`、`LoadoutRoll:`、`LoadoutEffect:技能:处理器[:Appended=ID]`、`LoadoutSkillCancelled:`，可与原例逐行比对。
   - 追加效果预检：判定摸牌的颜色参数沿用原执行器的 `JudgmentColor`。参数齐全但处理器未实现时，如实报“尚未实现的效果处理器”。

### 迁移台账逐条复验

各项均以旧版开局请求经 [HeroKillLoadoutParityFixture.h](../../../Source/HeroKillTests/Private/HeroKillLoadoutParityFixture.h) 转为新内核配置，由真实配装驱动，不手造修正或阈值。

| 台账 | 原例断言 | 新内核用例 | 与原例的差异 |
| --- | --- | --- | --- |
| 115 | 原子槽位、绑定与辅印等级 | [Loadout.SlotsBindingsAndSupportLevel](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L75) | 无 |
| 117/118 | 确认时锁定主印等级与来源，卸印后拒绝 | [Loadout.MainSealLevelAndSourceAtConfirmation](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L124) | 原例带 `RequireTargetChoice`。触发技选目标不在装配层范围内，改为先回答选序，判定后降级 |
| 119 | 同名自带与指定主槽隔离 | [Loadout.SkillAndSlotIsolation](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L201) | 原例直接写入计次；本例通过真实发动积累计次，自定义时点改为 OnPhaseStart/OnTurnEnd |
| 120 | 6 项修正、4500/5500、1000、250，排除 9000 回退，换槽日志一致 | [Loadout.StableModifierKeysAndSlotSwap](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L321) | 无，数值按原定义 |
| 121 | 目标作用域预览与结算 | [Loadout.TargetScopePreviewAndSettlement](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L266) | 有目标情形用 AfterDealDamage 加真实伤害，无目标情形用 OnPhaseStart |
| 122/126 | 追加预算缺一、嵌套挂起与父事件归属 | [Settlement.AppendedBudgetAndNestedSuspend](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L453) | 预算换算为技能帧 1、子窗口 1、每条追加 1，取 3 和 2，不足时 Faulted/BudgetExceeded；嵌套用 OnRecover 子技代替 `EFF_TRIGGER_TIMING`，追加摸牌的 D05 父事件等于原父事件 |
| 123 | 转化、强制与可选技能费用 | [Settlement.ConvertMandatoryAndOptionalCost](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L223) | 转化用 `CARD_DEMO_DRAW_TWO` 加 `DrawCount=1` 覆盖；强制技挂 OnPhaseEnd，可选技挂 OnPhaseStart |
| 116/124 | 等价换槽不变、条件替换、追加顺序；Merge/Independent 取值 | [Settlement.EquivalentSupportSlotSwap](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L293) | 无。阈值 9000、限次 2、执行日志逐行一致，Merge 7500、Independent 5500 |
| 128 | 确认前装入非法追加效果，转化预检 | [Settlement.PrecheckAppendedEffects](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L120) | 无。覆盖缺颜色、颜色齐全但处理器未实现、DrawCount/Heal 类型错误、转化技带追加，以及可选技确认前换入坏印 |
| 130 | 实杀强制加费隔离：零计次、零技能流、仅耗杀，未闪扣 1、出闪无伤 | [Settlement.RealStrikeMandatoryCostIsolation](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L28) | 无。另补不加费正常生效、部分闪（三板斧）、红杀盾免伤负例，并核对 H02/A14 发布次数、日志和后续推进 |
| 142 / `M2-D04` | 五星十级无主印实际阈值 4900、锁定日志、摸 2 张；演示同印双槽与未消费参数 | [Loadout.OfficialAndDemoProgression](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L367) | 无。2 席与 3 席一致；演示的两类诊断与预览逐字一致；原生专属技能被拒 |
| 125/127/129 | 实杀扩距、目标数、追加与死亡截断；费用重试 | 保留既有 [R2.01](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L122)、[R5.01](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L88) | 装配层内的 TargetCount/Distance 修正只求值，不改变结算，见“已知边界” |
| 155 | 攻心、五谷、舍身逐席投影 | [R6.02_Ledger155ObserverProjection](../../../Source/HeroKillTests/Private/HeroKillM5R6VerificationTest.cpp#L105) 与既有 [R5.02](../../../Source/HeroKillTests/Private/HeroKillM5R5VerificationTest.cpp#L246) | 无，只保留原 R6.02 的 155 段 |
| `M5-R1-03` | 同实例两个处理器共享限次 | [Probability.PerOpportunityQuotaLock](../../../Source/HeroKillTests/Private/HeroKillM5R7SettlementParityTest.cpp#L541) | 覆盖共享限次 1 和 2、独立实例互不影响、自然失败和强制失败 |

### 旧断言改正（均非批准基线）

- **删除 `HeroKill.M5.R6.01_S27OfficialDemoLoadoutRuntimeEquivalence`**：它直接写入 3900、手填 NumericDelta，没有经过配装入口。原断言由 `Loadout.OfficialAndDemoProgression` 承接。
- **`R6.02` 去掉 120/130 段，改名为 `HeroKill.M5.R6.02_Ledger155ObserverProjection`**：120 段的修正是手造的，130 段的断言与原例相反（未闪扣 2、出闪摸 1）。两段分别由 `StableModifierKeysAndSlotSwap`、`RealStrikeMandatoryCostIsolation` 承接。
- **`R3.01` 的 SK_MAND 加费段**：原断言为直接发动成功且零弃牌。按台账 123 原例，直接触发应被拒绝。现改为断言拒绝、错误信息含“强制触发技能”、手牌不变、计次为 0。
- **`M5MultiSourceAndObserverTest` 的 `EffectiveCostDiscardCount`**：从 0 改为 1。快照现在如实报告有效费用，隔离在执行分支处理，与原战斗分支的分层一致。

### 已知边界

- 转化技只支持锦囊和攻击牌，带概率、弃牌费用、距离或目标数修正的转化配置会在开局时被拒绝。
- 触发技不支持选目标。`EFF_JUDGMENT_DRAW` 等其余处理器未实现，预检如实报错。
- TargetCount/Distance 修正只求值，不影响结算。
- 英雄体力不由配装设置。装备授予的技能不经过装配层。
- [HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp) 已按“窗口调度 / 监听动作执行”单一职责拆出 [HKWindowListenerExecution.cpp](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp)（745 行 / 295 行），消除 1000 行预警线 `WARN`。

### 第 7 轮送审前定向收口（3 P1 + 3 P2）

1. **`BeforeStrikeDamage` 配装监听杀伤过滤**：[HKLoadoutFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L100) `SyncLoadoutListeners` 注册 `BeforeStrikeDamage` 监听时补设 `Listener.bAllowOnStrikeDamageOnly = true`，杜绝非杀伤害误触 H02 增伤或误记 `ListenerSkipped`。
2. **阵亡席位 `Global` 辅印统一失活**：[HKLoadoutAssembly.h](../../../Source/HeroKillCore/Public/Kernel/HKLoadoutAssembly.h#L151)、[HKLoadoutAssembly.cpp](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutAssembly.cpp#L456) 在 `MatchesModifier`、`CollectModifiers` 与 `GetBindingDiagnostics` 统一接入 `IsAlive` 校验，阵亡席位的全局辅印立即失活且诊断与解析同源一致。
3. **费用子树失效后清理 `LockedLoadout`**：[HKBattleFlowWindows.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L396) 命中 `Invalidated` 分支时显式 `Ctx->LockedLoadout.Reset()`，并在 [HKLoadoutFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L280) `BeginLoadoutTrigger` 校验 `SourceInstanceId` 匹配，杜绝残留锁定吞噬同窗后续无询问配装技能。
4. **正式模式 `142 / M2-D04` 运行期换级与卸印对照**：[HeroKillM5R7LoadoutParityTest.cpp](../../../Source/HeroKillTests/Private/HeroKillM5R7LoadoutParityTest.cpp#L414) 补齐正式模式 `SSEAL_OFFICIAL_ACT` 运行期换 5 级实时重算阈值与卸空辅槽回落 1000 的对照断言。
5. **消除 `StaticGuard` 预警**：按单一职责拆出 [HKWindowListenerExecution.cpp](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp)，`StaticGuard` 回到 `ERROR 0 / WARN 0`。
6. **H02 事实补填 `TurnOwnerSeat`**：[HKVitalityFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L558) 发布 H02 补填 `ModP.TurnOwnerSeat = TurnOwnerSeat`。
7. **新增 3 项 P1 反例固化测试**：`HeroKill.M5.R7.Loadout.BeforeStrikeDamageIgnoresNonStrike`、`DeadSeatGlobalSupportSealInactive`、`InvalidatedCostDoesNotSwallowNextSkill`（全量 460 → **463**）。

### 隔离副本 `Temps/M5R2AuditProbe` 对照

用 `robocopy /MIR` 把最新 `Source/HeroKillCore` 同步到副本，审核者原用例一行未改。增量编译退出 0，运行 `Automation RunTests HeroKill.Audit;Quit`（[副本报告](../../../AutomationReports/M5_R7_audit/index.json) · [日志](../../../AutomationReports/M5_R7_audit.log)）：

- **`HeroKill.AuditR6.SharedBatchQuota` → `Success`**
- **`HeroKill.AuditR5.ProbabilityQuota` → `Success`**
- `AuditR4` 2/2、`AuditR3` 6/6、`AuditR2.Counterexamples` 通过。
- `HeroKill.AuditR2.Lifecycle` 只余第 746 行双精准开局成功的旧断言失败。按[同组重复拒绝](../../../PlanDocs/HK-CORE-006/MAPPING.md#L76)，该注册应被拒绝，与第 4～6 轮审核口径相同，原例保留未改。
- 12 项中 11 项通过，UE 完成码 -1，进程 255。

### 原工程门禁

1. **中文注释**：新增和修改的源码均为中文注释，生产代码不含审查轮次号。
2. **静态检查**：`Tools/Scripts/StaticGuard.bat` 退出 0，扫描 322 个手写文件，最长 993 行（`HeroKillS19ARegressionTest.cpp`），`ERROR 0 / WARN 0 / INFO 43`。
3. **UE 5.4.3 编译**：`Tools/Scripts/BuildEditor.bat`（主工程与隔离副本 `Temps/M5R2AuditProbe`）均退出 0，0 错误 0 警告。
4. **全量回归**：`Tools/Scripts/RunHeadlessTests.bat`（`StartsWith:HeroKill`）退出 0，**463/463 通过**，0 失败、0 警告，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`（[全量报告](../../../AutomationReports/Run_20261225_235903_a6705f/index.json)）。相比上轮 449 项，缺失 2 项（已删除 R6.01 与改名前 R6.02 旧名），新增 16 项（R6.02 新名 + 15 项 R7 用例）。隔离副本 `Temps/M5R2AuditProbe` 已同步 167/167 文件 SHA256 一致，复跑 `HeroKill.Audit` 仍为 11/12 通过（唯一失败为已知历史旧断言 `AuditR2.Lifecycle` 第 746 行）。
5. **Git**：`git diff --check` 与 `git diff --cached --check` 均退出 0。

### 未验证边界

限本机无头运行、隔离战斗内核与纯内存自动化夹具。`HeroKillBattle.h` 和 174 项批准测试零改动。`M2-D04` 运行期是否核销由第 7 轮 L2 审核者裁定。跨层持久化与切流归 M6，正式牌库、实机、Shipping 及 `M2-D05` 按 [DEFERRED.md](DEFERRED.md) 原计划处理。

---

> 第 6 轮及更早记录见 [第 6 轮归档](../../archive/2026-12-25_StepM5_第6轮整改与独立复审审核/INDEX.md) 和 [总索引](../../archive/INDEX.md)。
