# 方案提案（PROPOSAL）

- **Topic ID**：`HK-CORE-002`
- **话题名称**：Step 20 前置地基加固——统一行动闸门、防重入响应、操作级事件预算、实时装备派生与数据驱动派发层
- **Round**：第 2 轮
- **Review Tier**：`L2`（中等级）
- **提案方**：Antigravity
- **日期**：2026-12-13

---

## 要决定的问题

在对 Step 01～19 代码库进行独立审查与基线复跑后，确认对局流程层（Step 11～15、Step 19）存在以下必须在 Step 20 之前封口的结构性缺陷：响应入口绕过防重入可致对局卡死或吞牌、缺少全局行动闸门与接口分层、装备修正与装备区双份维护导致离场残留、事件预算未跨挂起按单次操作累计、跨堆摸牌与判定缺少统一收口、卡牌/技能参数未由数据驱动，以及回复复活死人、技能 `params` 解析丢失等隐患。

本提案需要决定以下四件事：
1. **实施节奏**：在 Step 19 与 Step 20 之间插入 `Step 19A` 与 `Step 19B`（保持 Step 20～36 原编号不变），先完成两步地基加固再启动 Step 20。
2. **判定空堆回收口径（用户已拍板）**：判定翻牌遇到「摸牌堆空、弃牌堆非空」且牌表允许回收时，先按五区隔离规则回收弃牌堆重洗后再翻牌；仅在双堆皆空或禁回收导致无牌可翻时返回 `NoJudgmentCard`。
3. **两步切分与接口边界**：按本提案明确 `Step 19A`（行动/响应/跨挂起预算/最小卡牌定义与实时装备派生/摸牌与判定边界）与 `Step 19B`（数据驱动派发层/强类型技能解析与加载器拆分/真实技能重验/无头随机压测）的独立可验收边界。
4. **验收门禁升级**：将“改配置数值即改结算结果”的数据驱动核销与固定种子无头随机回归纳入自 Step 19B 起的常规自动化门禁。

---

## 建议决定

### 1. 双步编号与总体切分
- 在 [`.claude/Plan.md`](../../../.claude/Plan.md) 的 Step 19 与 Step 20 之间插入 **`Step 19A`** 与 **`Step 19B`**，后续 Step 20～36 编号与既有文档索引保持不变。
- `HeroKillGameDataLoader.cpp`（当前 **977 行**，距 1000 行预警线仅余 23 行）的按领域拆分并入 **`Step 19B`**，与技能/卡牌参数解析改造同步落地，避免二次改动。

### 2. Step 19A：对局状态机、防重入响应、跨挂起预算与最小定义装备派生

#### 2.1 区分对外命令、内部续体与测试夹具（回应 R1-02）
将 `FHeroKillBattle` 及效果类接口明确划分为三层：
- **对外命令入口（玩家与 AI 共用）**：`TryStart`、`TryAdvancePhase`、`TryEndPlay`、`TryDiscardForTurn`、`TrySetPlayIntent`、`TryCancelPlayIntent`、`TryCommitPlayIntent`、`TrySubmitResponse`（19A 保留受闸门保护的既有出牌入口，19B 收口为统一 `TryPlayCard`）。
  - 所有主动命令必须先过统一闸门 `EnsureCanAct(Seat, ExpectedPhase, ActionName, OutError)`，强制同时满足：`MatchOutcome == None`、`!OpenRequest.bOpen`、顶层主动行动时 `EventStack.Num() == 0`、行动座位 `bAlive == true`。
  - `FinishTurn` 跳过死亡座位；双人局一方已死时立即终局，不再交接回合给死人。
- **内部结算续体（不作为顶层对外命令）**：`ApplyDamage`、`AskRescue`、`AskNullify`、`BeginJudgmentPhase`、`TryFlipJudgment`、收尾弃牌等，仅由活动事件/续体在合法父事件上下文内调用，不走顶层空栈闸门，而按父事件与当前续体状态校验。
- **仅测试夹具入口**：`TryArrangeCards`、`TrySetSeatHp`、`TryAddSeatStatus`、`TrySetResumeCursor`、`BeginRoundProgressWindow`、`TryDispatchEvents` 归入专用测试辅助入口（如 `FHeroKillBattleTestAccessor` 或显式 `TestOnly_` 命名隔离），从对外命令路径剥离；原 `TrySubmitDecision`、`TryPushChildEvent`、`TryPopChildEvent` 收归内部，不允许外部绕过续体直接关闭请求或操纵栈帧。

#### 2.2 统一防重入响应入口与失败边界（回应 R1-03）
- `FHeroKillDecisionRequest` 增加 `EHeroKillRequestKind Kind`（如 `StrikeDefend`、`DyingRescue`、`TrickNullify`、`SelectTargetCard`）与 `uint64 SourceEventId`，并与当前挂起事件帧绑定。
- 统一对外响应入口 `TrySubmitResponse(const FHeroKillResponse& Response, FString& OutError)`，由调用方显式传入 `(BattleId, RequestSeq, ResponderSeat, ChosenAction, EntityCardId, TargetZone, TargetEntityCardId)`，严禁内部偷读 `GetOpenRequest()->RequestSeq`。
- **提交与失败边界**：
  1. **只读预检阶段（`ValidateDecision`）**：在任何状态变更前一次性校验 `MatchOutcome == None`、`OpenRequest.bOpen`、`BattleId`、`RequestSeq`、`ResponderSeat`、`Kind` 与挂起帧一致、`ChosenAction` 在 `AllowedActions` 中；若为交牌类动作（`Defend / Rescue / Nullify`），校验实体牌在响应者手牌中、且对应白名单**非空且包含该牌 ID**（**空白名单仅拒绝交牌类动作，对应的 `Pass / Resolve` 仍可合法提交**）。预检失败保证请求、牌区、体力、父游标、限次、随机流 100% 不变，调用方可安全重试。
  2. **提交与续体阶段**：预检全部通过后，先关闭当前请求并标记对应续体推进，再执行移牌（如“闪/桃/无懈”入结算区与弃牌堆）与后续结算。因唯一移牌入口单批原子且所有前置条件已在预检锁定，合法局面不会半路失败；若出现极端内部不变量违背（如续体状态损毁），立即将对局封口为内部异常状态并拒绝后续提交，绝不留下孤立挂起请求或静默吞牌。
  3. **死亡终局优先**：濒死无人救回时，按固定顺序执行「清理死亡座位区域 → `bAlive = false` → 立即写入 `MatchOutcome`（全局仅结算一次）」，且严格**早于**任何后续多目标询问或下一阶段推进。

#### 2.3 跨挂起的操作级事件预算（回应 R1-04）
- **操作定义**：一次「操作（Operation）」从有效顶层根命令启动开始，贯穿其派生子事件以及所有 `Suspend / TrySubmitResponse` 挂起与恢复过程，直到**根事件彻底收尾且事件栈清空**（或因异常/终局终止）才结束。**函数返回绝不重置未收尾的操作计数**。
- **统一计数与编号口径**：
  - 区分 **事件号 `EventId`**（根帧、子帧及所有实际派发事件均经 `TryAllocateEventId()` 分配并递增 `OperationEventCount`）与 **牌区批次追踪号 `MoveSeq`**（同一事件内的多次移牌共享该事件的 `EventId`，不重复扣减事件预算）。
  - 消除全部绕过点（涵盖 `StrikePlay`、`TrickPlay`、`Judgment`、`DelayedPlay`、`EquipmentPlay`、`DamagePlay::EnsureDamageParent` 以及 `EventStack` 内部分配），统一走 `TryAllocateEventId()`。
- **前置拦截与诊断封口**：预算检查（`OperationEventCount + Needed > EventStackBudget`）必须发生在**该事件的移牌、扣血与随机流抽取之前**。超限时立即置 `MatchOutcome = EHeroKillMatchOutcome::BudgetExceeded`，封锁后续全部提交，并保留当前事件链、局面快照、随机种子与已提交输入序列供诊断。

#### 2.4 最小卡牌定义前置与实时装备派生（回应 R1-01）
- 在 **19A** 即让 `FHeroKillBattleStartRequest` 接收并深拷贝 Core 层的最小卡牌定义表 `TMap<FString, FHeroKillCardDefinition> CardsById`（保持 `HeroKillCore` 零反向依赖 `HeroKillData`；同时为不破坏老夹具，允许在 19A 对纯基础测试提供最小辅助构造，但装备与攻防距离测试必须经定义表驱动）。
- 删除 `FHeroKillBattle` 中的 `SeatAttackRange / SeatOffensiveMod / SeatDefensiveMod` 三个缓存数组。
- `FHeroKillEquipmentPlay::GetDistance(Battle, ActorSeat, TargetSeat)` 每次实时读取 `Zones.GetEquipmentCardInSlot(...)`，查 `Battle.CardsById` 中对应装备的槽位与属性参数（`AttackRange` / `DistanceDelta`）推导当前攻击范围与攻防距离修正，并让 `FHeroKillStrikePlay` 的距离校验**实际调用 `GetDistance`**，不再接受外部手传距离。

#### 2.5 摸牌/判定提交边界与其余边界修复（回应 R1-05）
- **跨堆摸牌收口**：选定「**前置不变量校验 + 可追踪部分提交封口**」策略——摸牌前先校验座位、张数与牌区初始化；第一段抽牌与弃牌回收均经唯一原子移牌入口完成，回收后 `SecondTake` 按实余牌数截断，合法局面下不会在移牌后失败。在 `FHeroKillDrawResult` 中显式增加 `bStateMutated` 标志：一旦发生不可恢复的内部异常且 `bStateMutated == true`，`TryAdvancePhase` 必须拒绝重试并封口异常，彻底杜绝重试重摸。
- **判定翻牌按用户拍板改为先回收再翻**：`FHeroKillJudgment::TryFlip` 在摸牌堆为空时，复用与 `DrawCards` 相同的弃牌回收规则（尊重 `bAllowDiscardRecycle` 与手牌/结算/装备/判定/移出五区严格隔离），将弃牌堆经洗牌流重洗转入摸牌堆后再翻牌顶一张；仅当双堆皆空或禁回收导致无牌可翻时返回 `NoJudgmentCard`（不计失败、不重试）。实际翻牌或弃置延时牌时均置 `bRoundProgress = true`。
- **其余四处边界修复**：
  1. `FHeroKillVitality::TryRecover` 校验 `MatchOutcome == None` 且 `Player->bAlive == true`，杜绝死人复活；
  2. 延时牌离开判定区（结算弃置、被拆或被转移）时清理 `DelayedBindings` 对应条目，避免实体牌回收再贴命中旧绑定；
  3. `FHeroKillBattle::TryStart` 尊重 `Request.Deck.bShuffle`：`true` 时在开局发牌前调用洗牌流洗牌，`false` 时保持牌表原序；
  4. 收敛 `FHeroKillBattle` 零散单例状态字段为结构化活动续体，同步收口 `friend` 写入口。

---

### 3. Step 19B：数据驱动派发层、强类型技能解析、真实重验与无头随机压测

#### 3.1 统一出牌派发层与演示牌闭合表（回应 R1-06）
- 将 `TryPlayFromHand` 与 `TryCommitPlayIntent` 统一收口到 `FHeroKillCardPlayDispatcher` 驱动的 `TryPlayCard(int32 Seat, int32 EntityCardId, const TArray<int32>& TargetSeats, FString& OutError)`；根事件 `EventId` 与结算区归属 `SettlementEventId` 使用同一个由 `TryAllocateEventId()` 分配的事件号。
- **当前 10 张演示牌（[`demo_cards.json`](../../../Content/GameData/Cards/demo_cards.json)）闭合规格**：

| 卡牌 ID | 时机 | 处理器与参数 | 入口与选择方式 | 响应/预期结果 |
| :--- | :--- | :--- | :--- | :--- |
| `CARD_DEMO_STRIKE` | `PlayPhase` | `EFF_DEAL_DAMAGE` (`Damage`) | `TryPlayCard(Seat, CardId, {Target})`；距离查实时 `GetDistance`，限次查 `limitPerTurn` | 挂起 `StrikeDefend`，白名单取 `responseCardIds`；`Defend` 免伤，`Pass` 扣 `Damage` |
| `CARD_DEMO_DODGE` | `ResponseToAttack` | `EFF_NEGATE_ATTACK` | 仅经 `TrySubmitResponse(Defend)`；主动 `TryPlayCard` 一律拒绝 | 抵消本次攻击，闪与杀均按归属入弃牌堆 |
| `CARD_DEMO_PEACH` | `PlayPhaseOrDying` | `EFF_HEAL_HP` (`Heal`) | 出牌阶段 `TryPlayCard` 自回血（满血拒绝）；濒死阶段经 `TrySubmitResponse(Rescue)` | 回复 `Heal` 点（截断上限）；濒死救回恢复父事件 |
| `CARD_DEMO_DRAW_TWO` | `PlayPhase` | `EFF_DRAW_CARDS` (`DrawCount`) | `TryPlayCard(Seat, CardId, {})` | 行动方摸 `DrawCount` 张 |
| `CARD_DEMO_DISCARD_ONE` | `PlayPhase` | `EFF_DISCARD_TARGET_CARD` (`Count`) | `TryPlayCard(Seat, CardId, {Target})`；目标三区皆空时直接拒绝；否则挂起 `SelectTargetCard` 带序号请求，由行动方选定 `(TargetZone, TargetEntityCardId)` | 弃置所选实体牌入弃牌堆；若为装备牌则加成即时失效 |
| `CARD_DEMO_STEAL_ONE` | `PlayPhase` | `EFF_TRANSFER_TARGET_CARD` (`Count`) | 同上，额外校验实时距离 `≤ baseDistance`；经 `SelectTargetCard` 选定目标牌 | 转移至行动方手牌，保持 `EntityCardId` 不变；若为装备牌则原主加成即时失效 |
| `CARD_DEMO_DELAY_SKIP` | `PlayPhase` | `EFF_DELAY_JUDGMENT_SKIP_PLAY` (`SafeSuit`) | `TryPlayCard(Seat, CardId, {Target})` | 移入目标判定区并按 `SafeSuit` 绑定谓词；下回合判定失效跳出牌，收尾清绑定 |
| `CARD_DEMO_JUDGMENT_DRAW` | `PlayPhase` | `EFF_IMMEDIATE_JUDGMENT_DRAW` (`MatchColor`, `DrawCount`) | `TryPlayCard(Seat, CardId, {})` | 立刻翻牌（空堆按 19A 回收规则），匹配颜色则摸 `DrawCount` 张 |
| `CARD_DEMO_EQUIP_MOUNT_MINUS` | `PlayPhase` | `EFF_STAT_DISTANCE_OFFSET` (`DistanceDelta`) | `TryPlayCard(Seat, CardId, {})` | 装入 `OffensiveHorse`（同槽替换），实时影响 `GetDistance` |
| `CARD_DEMO_EQUIP_WEAPON_TRIGGER` | `PlayPhase` | `EFF_STAT_ATTACK_RANGE` (`AttackRange`) | `TryPlayCard(Seat, CardId, {})` | **19B 核销武器装卸与基础 `AttackRange`**；其 `grantedSkillId`（`EFF_FOLLOWUP_STRIKE`）按原计划留待 **Step 22** 核销 |

- **抵消（无懈）覆盖方式**：当前 `demo_cards.json` 尚未配置无懈演示牌，19B 保留并经统一 `TrySubmitResponse(Nullify)` 与多目标锦囊测试夹具核销抵消流程，同时在核销报告中显式标注“演示牌表暂无无懈条目，以测试定义覆盖机制”。
- **处理器注册与兼容**：[`demo_rules.json`](../../../Content/GameData/Rules/demo_rules.json) 登记的 14 个处理器中，19B 完整执行并参数校验上述 10 个卡牌处理器；其余 4 个技能处理器（`EFF_VIRTUAL_CARD_CONVERT / EFF_MODIFY_DAMAGE / EFF_REDUCE_DAMAGE / EFF_FOLLOWUP_STRIKE`）在 Data 加载期保持注册兼容（留待 Step 20～22 执行），若被错误配置在卡牌出牌派发中则返回明确诊断错误，且任意参数类型/范围非法均触发整批校验失败、旧快照不替换。
- **数据消费证明**：改造后的 S15/19B 核销不仅遍历快照逐张执行，还必须包含“**修改已加载定义中的数值（如将 `Damage` 改为 `2`、`DrawCount` 改为 `3`、`DistanceDelta` 改为 `-2`）后，运行时结算结果同步变化**”的定向断言。

#### 3.2 强类型技能解析、加载器拆分与真实技能重验（回应 R1-07）
- **加载器拆分与强类型解析**：
  - 将 977 行的 `HeroKillGameDataLoader.cpp` 按领域拆分为独立单元（规则/牌表/卡牌/公共读取辅助），使每个手写 `.cpp` 远低于 1000 行预警线。
  - `HeroKillSkillJson.cpp` 改用 `TryGetObjectField` 读取 `cost`，使用强类型 `FHeroKillSkillCost`（`CardCount >= 0`、`DiscardCount >= 0`、可选 `RequiredColor` 仅允许 `Red / Black`）与强类型 `FHeroKillEffectSpec`（保留 `HandlerId` 及带类型校验的整型/字符串参数），覆盖非对象 `cost`、负数、非法颜色、非法参数类型负例，断言旧快照零污染。
  - 技能定义表深拷贝进入 `FHeroKillBattle`。
- **真实技能重验与删除恒假字段**：
  - `FHeroKillSkillInstance` 明确绑定锚点：`OwnerSeat`、`Source`、`DefId`、装备实例的 `BoundEntityCardId`、临时状态的 `BoundStatusId`。
  - `TryRecheck` 接收实时局面上下文 `FHeroKillSkillRecheckContext`（引用 `FHeroKillBattle`、事件/目标信息与本步可读计次快照）：
    - 持有者存活 → 查 `Battle.FindPlayer(OwnerSeat)->bAlive`；
    - 来源在位 → 装备查 `Zones.GetAllEquipmentCards(OwnerSeat).Contains(BoundEntityCardId)`，临时状态查 `Player->OngoingStatuses`；
    - 禁用态 → 查注册表禁用标记；
    - 条件/目标/费用/限次 → 查实时手牌数及颜色（匹配 `RequiredColor`）、目标存活合法性以及当前已记录的每回合/整局使用次数（完整发动、扣费、按发动/按成功扣次与重置留待 Step 20 接入）。
  - 删除 `FHeroKillSkillSkip` 中恒为 `false` 的 `bCharged / bCounted / bRolled` 字段；S19 新验收通过真实对局操作（过拆拆掉装备、伤害击杀持有者、禁用技能）制造资格失效，在 `TryPrepareExecute` 与 `TryPrepareConfirm` 两个检查点直接断言手牌/装备区未变化、使用计数未递增、`Battle.GetRng().GetSkillStream().GetRawDrawsConsumed()` 未递增。

#### 3.3 无头随机动作压测门禁与构建面板小修
- 新增 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 并纳入后续每步常规自动化回归：
  - **配置参数**：3 组固定种子（`20261213ULL`、`20261214ULL`、`20261215ULL`）× 每种子 10 局 = 共 30 局；使用当前已加载的 `demo_cards / demo_deck / demo_heroes / demo_rules` 快照；单局动作上限 500 步。
  - **驱动策略**：每步以 70% 概率选择当前合法推进动作（出牌、合法响应、结束出牌、弃牌、推进阶段）并附带 30% 非法/乱序探针（过期序号、错座位、挂起中插牌、终局后操作）。
  - **不变量与通过条件**：每步断言：① 全场实体牌总数守恒且无一牌两区；② 非法探针拒绝前后状态快照逐项一致；③ 挂起请求存在时合法响应必可推进、零死锁；④ 终局后一切操作被拒；⑤ `GetDistance` 与装备区实体牌实时一致；⑥ 同种子复跑动作序列与终局结果逐字一致。任一失败时输出可复现摘要（种子、局号、步号、最近动作序列、错误原因）。
- `Tools/Scripts/BuildPanelServer.py` 的 `GET / POST` 入口统一增加 `Host` 头校验（仅允许带实际绑定端口的 `127.0.0.1:<port>` 与 `localhost:<port>`），补齐自动化验证覆盖合法本机请求通过与伪造 `Host` 返回 `403`。

---

## 证据

1. **基线实测结果（审核方第 1 轮独立复跑）**：Windows 10 x64 + 源码版 UE 5.4.3 下 `BuildEditor.bat` 增量构建退出码 `0`；`RunHeadlessTests.bat` 运行 S01～S19 共 52 项用例全部通过（`failed=0`、`notRun=0`、`succeededWithWarnings=0`），三份 `Config/*.ini` SHA-256 不变（见 [`HK-CORE-002/Round-01/REVIEW.md`](../Round-01/REVIEW.md)）。
2. **源码事实核验位置**：
   - 防重入绕过、先移牌后校验与空白名单反转：[`HeroKillEventTypes.h`](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h#L64-L80)、[`HeroKillStrikePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L165-L259)、[`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L224-L299)、[`HeroKillTrickPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L192-L271)。
   - 缺全局闸门与对外/内部/测试接口混杂：[`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L118-L323)、[`HeroKillTurnFlow.cpp`](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L29-L190)、[`HeroKillTrickPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L58-L162)。
   - 预算绕过点与未跨挂起累计：[`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L54-L102)、[`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L175-L353)、[`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L44-L58) 及效果层 6 处直接 `NextEventId++`。
   - 装备双份状态与未接入距离检查：[`HeroKillEquipmentPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L10-L90)、[`HeroKillZoneEffects.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillZoneEffects.cpp#L21-L87)、[`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L95-L114)、[`HeroKillStrikePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L89-L108)。
   - 跨堆摸牌、判定空堆与进展标记、延时绑定、开局洗牌、死人回复：[`HeroKillDrawRecycle.cpp`](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L91-L175)、[`HeroKillJudgment.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L73-L123)、[`HeroKillDelayedPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L33-L123)、[`HeroKillBattle.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L70-L96)、[`HeroKillVitality.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp#L10-L31)、[`HeroKillPlayerState.cpp`](../../../Source/HeroKillCore/Private/Players/HeroKillPlayerState.cpp#L8-L20)。
   - 伪数据驱动核销、技能参数丢失、加载器行数（977 行）与面板 Host 缺失：[`HeroKillS15JudgmentEquipTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L222-L381)、[`HeroKillSkillJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L267-L327)、[`HeroKillSkillRegistry.h`](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h#L104-L120)、[`HeroKillSkillRegistry.cpp`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L158-L243)、[`HeroKillGameDataLoader.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp)、[`BuildPanelServer.py`](../../../Tools/Scripts/BuildPanelServer.py#L166-L232)。

---

## 未核实

1. **Step 19A / 19B 尚未实施**：跨请求错类型响应、跨挂起操作级预算耗尽、跨堆摸牌中途失败封口、新派发入口与 30 局无头随机压测的实机耗时，均待方案采纳后在实施阶段通过 UE 5.4.3 干净编译与无头回归实测验证。
2. **既有 52 项用例的适配明细**：收口旧对外入口与启用开局 `bShuffle` 后，既有 `S09～S15` 测试中若存在依赖旧手传参数接口或默认不洗牌的夹具，需在 19A/19B 实施时逐项迁移并保证原有 52 项验收语义 100% 保留。

---

## 建议顺序

1. **Step 19A｜行动闸门、统一防重入响应、跨挂起预算、最小定义装备派生与边界修复（L2）**
   - 实施上述第 2.1～2.5 节全部改造。
   - **单步验收**：过全局五项硬门禁；既有 52 项验收语义不降级；新增 `HeroKill.S19A.*` 定向覆盖：① 挂起/终局拒绝插入与合法响应推进；② 旧局/旧序号/错类型/错座位/连点/空白名单（拒交牌、放行 Pass/Resolve）/锦囊致濒死救回与无人救回（死亡终局优先且仅结算一次）；③ 预算恰好 `N` 与 `N+1`、浅栈循环、跨多次响应累计、下一操作重置、成功后正常触发 `DrawRoundLimit`；④ 装备同槽替换/拆马/转移/死亡清区与攻防真实距离校验；⑤ 判定摸空弃非空回收、禁回收、双空、五区隔离、延时牌离区清理同 ID 重贴、死人回复拦截、开局 `bShuffle` 开关与随机流消费断言。

2. **Step 19B｜加载器拆分、数据驱动派发层、强类型技能解析、真实重验与无头随机压测（L2）**
   - 实施上述第 3.1～3.3 节全部改造。
   - **单步验收**：过全局五项硬门禁；`HeroKillGameDataLoader.cpp` 拆分后全工程手写源码远低于 1000 行；新增 `HeroKill.S19B.*` 与改造后的 `S15 / S19` 全绿，覆盖：① 10 张演示牌全链路数据驱动核销（含过拆/顺牵 `SelectTargetCard` 选牌请求与触发型武器基础属性）及“改定义值→改结算结果”断言；② 强类型 `cost` / `params` 负例校验与旧快照零污染；③ 真实对局移牌/死亡/禁用触发出队与确认双点重验零消耗（已删恒假字段）；④ 30 局固定种子无头随机回归全绿且同种子复跑逐字一致；⑤ `BuildPanelServer.py` 本机 `Host` 放行与伪造 `Host` 拒绝验证。

3. **Step 20 → Step 21 → … → Step 36**
   - 严格沿用 [`DECISIONS.md`](../../DECISIONS.md) 已采纳顺序推进，后续每步回归门禁自动携带 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。

---

## 明确不做

1. **不提前实现 Step 20+ 玩法机制**：不在 19A/19B 中实现主动技取消扣费、锁定技自动发动、可选概率技先确认、转化技、同名技能冲突、触发型武器技能结算（留 Step 22）或主辅印（留 Step 23～25）。
2. **不重写已验证稳健的底层模块**：不重构 `PCG32` 随机源、万分比 `int64` 定点流水线、七级概率漏斗与 `FHeroKillCardZoneManager` 唯一移牌核心。
3. **不引入联机、GAS 或 UI 层代码**：保持 `HeroKillCore` 纯原生 C++ 与双座位 V1 边界。
4. **不将演示夹具充抵正式 V1 100% 覆盖率**：正式内容清单终验仍归 Step 34。

---

## 对上一轮审核的处理

第 1 轮归档已保存至 [`HK-CORE-002/Round-01/`](../Round-01/STATUS.md)。对 [`Round-01/REVIEW.md`](../Round-01/REVIEW.md) 全部意见逐条处理如下：

1. **R1-01（19A 装备派生依赖卡牌定义表）— 采纳**
   - 依据：第 1 轮拆分确实存在 19A 查定义而 19B 才传定义表的依赖倒挂。
   - 改动位置：在「建议决定 2.4」与「建议顺序 Step 19A」将最小 Core 卡牌定义副本与装备属性映射前置到 19A，并要求攻防距离校验实际调用实时 `GetDistance`，补齐同槽/拆马/转移/死亡清区与距离合法性验收。
2. **R1-02（区分对外命令、内部续体与测试夹具）— 采纳**
   - 依据：不划清三类接口边界会导致闸门错拦合法响应或对外暴露测试后门。
   - 改动位置：新增「建议决定 2.1」明确三层接口清单，并在「建议决定 3.1」明确 `TryPlayFromHand` 与意图提交收归 `TryPlayCard` 且共享根事件 `EventId`。
3. **R1-03（响应提交点、出错去向与死亡终局顺序）— 采纳**
   - 依据：仅调整校验顺序不足以封闭多步移牌边界，空白名单亦不应拦截 `Pass / Resolve`。
   - 改动位置：在「建议决定 2.2」明确只读预检可重试边界、已提交后内部异常封口、空白名单仅拒交牌类动作及死亡终局优先且仅结算一次，并在「建议顺序 Step 19A」补齐全部定向用例。
4. **R1-04（预算跨挂起与多次提交累计）— 采纳**
   - 依据：函数作用域守卫会在挂起返回时过早清零计数，无法拦住跨响应连锁。
   - 改动位置：在「建议决定 2.3」改为以根命令开始到根事件栈清空为止的跨挂起操作周期，明确事件号与移牌批次号口径、前置超限拦截与诊断信息保留，并在「建议顺序 Step 19A」补齐五类预算定向用例。
5. **R1-05（摸牌与判定提交结果及验收补全）— 采纳**
   - 依据：跨堆摸牌回收后若失败可能已改动牌堆与洗牌流，需明确防重摸机制。
   - 改动位置：在「建议决定 2.5」选定前置校验 + `bStateMutated` 异常封口策略，明确判定复用回收与五区隔离、实际翻牌/弃延时牌记进展、延时牌离区清绑定与开局 `bShuffle` 验收。
6. **R1-06（19B 演示牌派发闭合与数据消费证明）— 采纳**
   - 依据：过拆/顺牵需明确选牌协议，且需明确 10 张演示牌与 14 个处理器的边界。
   - 改动位置：在「建议决定 3.1」补齐 10 张演示牌闭合规格表（明确 `SelectTargetCard` 带序号请求、无懈覆盖说明、触发型武器仅验基础属性、4 个技能处理器加载兼容）及“改配置值→改结算结果”断言。
7. **R1-07（19B 真实技能重验与强类型解析）— 采纳**
   - 依据：重验必须对接真实局面来源，且需验证删去恒假字段后的零消耗。
   - 改动位置：在「建议决定 3.2」明确实例绑定锚点、实时查询上下文、强类型 `cost / params` 校验与基于真实移牌/死亡/禁用的双检查点零消耗验收。
8. **事实与顺序补充（加载器 977 行拆步、伤害根帧预算点、随机回归规格）— 采纳**
   - 改动位置：在「证据」更正加载器行数为 977 行并补列 `EnsureDamageParent` 等分配点；在「建议决定 1 / 3.2」将加载器拆分调整至 19B；在「建议决定 3.3」补齐随机回归的固定种子、30 局规模、500 步上限、合法/非法混合策略、不变量清单与失败复现摘要格式。
