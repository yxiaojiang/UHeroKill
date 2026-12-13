# 方案提案（PROPOSAL）

- **Topic ID**：`HK-CORE-002`
- **话题名称**：Step 20 前置地基加固——统一行动闸门、防重入响应、操作级事件预算、实时装备派生与数据驱动派发层
- **Round**：第 3 轮（终轮）
- **Review Tier**：`L2`（中等级）
- **提案方**：Antigravity
- **日期**：2026-12-13

---

## 要决定的问题

在对 Step 01～19 代码库进行独立审查与基线复跑后，确认对局流程层（Step 11～15、Step 19）存在以下必须在 Step 20 之前封口的结构性缺陷：响应入口绕过防重入可致对局卡死或吞牌、缺少全局行动闸门与接口分层、装备修正与装备区双份维护导致离场残留、事件预算未跨挂起按单次操作累计、跨堆摸牌与判定缺少统一异常封口、卡牌/技能参数未由数据驱动，以及回复复活死人、技能 `params` 解析丢失等隐患。

本提案需要决定以下五件事：
1. **实施节奏**：在 Step 19 与 Step 20 之间插入 `Step 19A` 与 `Step 19B`（保持 Step 20～36 原编号不变），先完成两步地基加固再启动 Step 20。
2. **判定空堆回收口径（用户已拍板）**：判定翻牌遇到「摸牌堆空、弃牌堆非空」且牌表允许回收时，先按五区隔离规则回收弃牌堆重洗后再翻牌；仅在双堆皆空或禁回收导致无牌可翻时返回 `NoJudgmentCard`。
3. **术语与基础牌库参考边界（用户已声明）**：明确本项目为**《英雄杀》**（非《三国杀》），通用机制与基础类别以《英雄杀》基础牌库为参考，明确排除「暗杀」「血杀」「鸩」「符」等高级/扩展牌库；**正式 V1 清单条目、规则来源与版本仍沿用 `HK-CORE-001` 与 [`docs/ManifestSchema.md`](../../../docs/ManifestSchema.md) 流程，待后续正式清单冻结时由用户逐项确认**（19A/19B 仅使用演示夹具验证通用机制，不将本提案参考列表直接核定为正式清单）。
4. **两步切分与接口边界**：按本轮修订明确 `Step 19A` 与 `Step 19B` 各自独立的接口收口、异常封口、脱敏选牌、统一救援集合、实时技能重验与验收条件。
5. **验收门禁升级**：将“改配置数值→改结算结果”的数据消费证明与区分正常终局/截断/故障的固定种子无头随机回归纳入自 Step 19B 起的常规自动化门禁。

---

## 建议决定

### 1. 双步编号、总体切分与《英雄杀》术语/范围边界
- 在 [`.claude/Plan.md`](../../../.claude/Plan.md) 的 Step 19 与 Step 20 之间插入 **`Step 19A`** 与 **`Step 19B`**，后续 Step 20～36 编号与既有文档索引保持不变。
- `HeroKillGameDataLoader.cpp`（当前 **977 行**，距 1000 行预警线仅余 23 行）的按职责拆分并入 **`Step 19B`**，与技能/卡牌参数解析改造同步落地。
- **《英雄杀》基础牌库类别与术语参考（回应 R3-03，仅作范围与术语参考，不充抵正式清单定稿）**：
  - **基本牌（3 种）**：杀、闪、药；
  - **非延时锦囊（10 种）**：烽火狼烟、万箭齐发、探囊取物、釜底抽薪、决斗、无中生有、无懈可击、借刀杀人、五谷丰登、休养生息；
  - **延时锦囊（2 种）**：画地为牢、手捧雷；
  - **装备牌**：武器（虎符、龙鳞刀、鱼肠剑、盘龙棍、博浪锤、芦叶枪、狼牙棒、霸王弓）、防具（玉如意）、坐骑（进攻马、防御马）；
  - **明确排除**：暗杀、血杀、鸩、符等高级/扩展牌库；
  - **正式内容边界**：本轮仅冻结“排除高级扩展、以基础类别与《英雄杀》术语推进通用机制”的参考口径；正式 V1 牌表与英雄/技能条目仍严格沿用 `HK-CORE-001` 的原创/用户提供来源口径与 [`docs/ManifestSchema.md`](../../../docs/ManifestSchema.md) 登记流程，不因本提案直接变更已采纳的正式内容来源约定。现有 `Content/GameData/Cards/demo_cards.json` 中的演示 ID（如 `CARD_DEMO_PEACH`、`CARD_DEMO_DISCARD_ONE`、`CARD_DEMO_STEAL_ONE`、`CARD_DEMO_DELAY_SKIP`）在 19A/19B 保持兼容，文档与新增代码注释统一使用《英雄杀》术语。

---

### 2. Step 19A：对局状态机、防重入响应、跨挂起预算、最小定义装备派生与异常封口

#### 2.1 三层接口边界、`TryStart` 生命周期与旧出牌收尾（回应 R2-01）
将 `FHeroKillBattle` 及效果类接口明确划分为四类职责：
1. **对局初始化入口**：`TryStart` 不走回合内 `EnsureCanAct` 闸门（新构造对象 `ActiveSeat == -1, Phase == None`），沿用独立开局校验 + 临时候选对象原子替换；失败时不修改已有对局。
2. **对外命令入口（玩家与 AI 共用）**：
   - 流程控制：`TryAdvancePhase`、`TryEndPlay`、`TryDiscardForTurn`、`TrySetPlayIntent`、`TryCancelPlayIntent`、`TrySubmitResponse`；
   - 19A 正式出牌入口：限定为已具备完整结算与收尾闭环的入口（杀、锦囊、装备、延时牌、药回复），每条入口在根事件结束时保证「请求关闭、根帧出栈清空、仍属本事件结算区的底牌移入弃牌堆」，随后下一合法命令可继续执行；
   - 所有主动命令必须先过统一闸门 `EnsureCanAct(Seat, ExpectedPhase, ActionName, OutError)`，强制同时满足：`!bInternalFaulted`、`MatchOutcome == None`、`!OpenRequest.bOpen`、顶层主动行动时 `EventStack.Num() == 0`、行动座位 `bAlive == true`；
   - `FinishTurn` 跳过死亡座位；双人局一方已死时立即终局，不再把回合交给死人。
3. **内部结算续体（非对外顶层命令）**：`ApplyDamage`、`AskRescue`、`AskNullify`、`BeginJudgmentPhase`、`TryFlipJudgment`、事件收尾弃牌以及 `TrySubmitDecision / TryPushChildEvent / TryPopChildEvent` 收归内部，仅由活动事件/续体在合法父事件上下文内调用。
4. **仅测试夹具入口**：
   - 将原仅用于 S10/S11 骨架测试、**不执行完整效果也不自动收尾**的 `TryPlayFromHand` 与原“只压栈不结算”的 `TryCommitPlayIntent`，连同 `TryArrangeCards / TrySetSeatHp / TryAddSeatStatus / TrySetResumeCursor / BeginRoundProgressWindow / TryDispatchEvents`，在 19A 一并隔离至专用测试辅助入口（如 `TestOnly_` 命名或 `FHeroKillBattleTestAccessor`），明确移出对外命令路径（S11 测试在游标验证后由夹具完成根帧收尾）；
   - 到 **19B** 时，正式出牌以及 `TryCommitPlayIntent` 统一收口到 `FHeroKillCardPlayDispatcher::TryPlayCard`，根事件与结算区归属共用同一个由 `TryAllocateEventId()` 分配的事件号。

#### 2.2 统一防重入响应入口与异常封口（回应 R1-03、R2-02）
- `FHeroKillDecisionRequest` 增加 `EHeroKillRequestKind Kind`（`StrikeDefend / DyingRescue / TrickNullify / SelectTargetCard`）与 `uint64 SourceEventId`，并与当前挂起事件帧绑定。
- 统一对外响应入口 `TrySubmitResponse(const FHeroKillResponse& Response, FString& OutError)`，由调用方显式传入 `(BattleId, RequestSeq, ResponderSeat, ChosenAction, EntityCardId, TargetZone, TargetSlotOrEntityId)`，严禁内部偷读 `GetOpenRequest()->RequestSeq`。
- **只读预检与提交后异常封口**：
  1. **只读预检（`ValidateDecision`）**：在任何状态变更前一次性校验 `!bInternalFaulted`、`MatchOutcome == None`、`OpenRequest.bOpen`、`BattleId`、`RequestSeq`、`ResponderSeat`、`Kind` 与挂起帧一致、`ChosenAction` 在 `AllowedActions` 中；交牌类动作（`Defend / Rescue / Nullify`）校验实体牌在响应者手牌中且白名单非空并包含该牌（**空白名单仅拒绝交牌类动作，对应的 `Pass / Resolve` 仍可合法提交**）。预检失败保证请求、牌区、体力、父游标、限次、随机流 100% 不变，可安全重试。
  2. **已提交后的异常封口**：预检通过后即进入提交阶段（关闭当前请求并推进续体）。若在响应已提交后的移牌或续体推进中发生不可恢复的内部失败，立即置 `bInternalFaulted = true`、记录 `InternalFaultReason`、关闭/封锁所有后续请求与操作，并终止当前操作（绝不伪装成规则平局、绝不再次消费同一响应或留下孤立挂起请求）。
  3. **死亡终局优先**：濒死无人救回时，按固定顺序执行「清理死亡座位区域 → `bAlive = false` → 立即写入 `MatchOutcome`（全局仅结算一次）」，且严格早于任何后续多目标询问或阶段推进。

#### 2.3 跨挂起的操作级事件预算（回应 R1-04）
- **操作周期**：一次操作从有效顶层根命令启动开始，贯穿其派生子事件以及所有 `Suspend / TrySubmitResponse` 挂起与恢复过程，直到**根事件彻底收尾且事件栈清空**（或因 `BudgetExceeded / bInternalFaulted / MatchOutcome` 终止）才结束。**函数返回绝不重置未收尾的操作计数**。
- **统一编号与计数**：区分事件号 `EventId`（经 `TryAllocateEventId()` 分配并递增 `OperationEventCount`）与牌区批次追踪号 `MoveSeq`（同一事件内多次移牌共用该 `EventId`，不重复扣预算）。消除全部绕过点（涵盖 `StrikePlay / TrickPlay / Judgment / DelayedPlay / EquipmentPlay / DamagePlay::EnsureDamageParent / EventStack`）。
- **前置拦截**：`OperationEventCount + Needed > EventStackBudget` 的检查必须发生在该事件的移牌、扣血与随机流抽取之前。超限时立即置 `MatchOutcome = EHeroKillMatchOutcome::BudgetExceeded`，封锁后续全部提交，保留事件链、局面快照、随机种子与输入序列供诊断。

#### 2.4 最小卡牌定义前置、实时装备派生与共用救援名单（回应 R1-01、R3-01）
- 在 **19A** 即让 `FHeroKillBattleStartRequest` 接收并深拷贝 Core 层的最小卡牌定义表 `TMap<FString, FHeroKillCardDefinition> CardsById`（零反向依赖 `HeroKillData`）。
- 删除 `FHeroKillBattle` 中的 `SeatAttackRange / SeatOffensiveMod / SeatDefensiveMod` 三个缓存数组。
- `FHeroKillEquipmentPlay::GetDistance(Battle, ActorSeat, TargetSeat)` 每次实时读取 `Zones.GetEquipmentCardInSlot(...)`，查 `Battle.CardsById` 推导攻击范围与攻防距离修正；`FHeroKillStrikePlay` 距离校验**实际调用 `GetDistance`**，不再接受外部手传距离。
- **共用可救援牌集合前置到 19A（回应 R3-01）**：在 19A 即基于已入局的 `Battle.CardsById` 提供最小共用救援集合生成函数——筛选「`bEnabled == true` 且时机包含 `Dying`（如 `PlayPhaseOrDying`）且具备 `EFF_HEAL_HP` 效果」的卡牌 ID 集合（当前演示表命中 `CARD_DEMO_PEACH` / 英雄杀「药」）。**杀、锦囊、延时判定等任意伤害来源进入濒死求救时均统一使用该集合**，不再依赖外部手传 `RescueCardIds` 或 `TryArmStrike`，确保 19A 锦囊致濒死后通过正式响应入口交救援牌救回并恢复父事件与无人救回只结算一次两条路径均可独立闭环验收。

#### 2.5 摸牌/判定部分提交封口与其余边界修复（回应 R1-05、R2-02）
- **跨堆摸牌与延时判定异常封口**：
  - `FHeroKillDrawResult` 显式携带 `bStateMutated`（凡已执行第一段摸牌或已执行弃牌回收移牌/洗牌，即使 `DrawnEntityIds` 为空，亦标为 `bStateMutated = true`）。
  - 凡在 `bStateMutated == true`（如回收已移牌但尚未摸到牌即失败）或在延时判定已翻牌/已弃置延时牌后于后续摸牌步骤失败时，均走统一内部异常封口（置 `bInternalFaulted = true`、记录原因、关闭/阻断当前操作与后续重试），彻底杜绝重试二次摸牌或残态继续推进；同时与预检拒绝的“零变更可重试”路径严格区分。
- **判定翻牌（已获用户拍板）**：
  - 摸牌堆非空时，**优先直接翻原牌顶**（不触碰弃牌堆、不消耗洗牌流）；
  - 摸牌堆为空且牌表允许回收、弃牌堆非空时，**复用 `DrawCards` 相同的弃牌回收与五区隔离规则**（手牌/结算/装备/判定/移出五区绝不混入），将弃牌堆经洗牌流重洗转入摸牌堆后再翻牌顶一张；
  - 仅当双堆皆空或禁回收导致无牌可翻时返回 `NoJudgmentCard`（不计失败、不重试）。实际翻牌或弃置延时牌时均置 `bRoundProgress = true`。
- **其余边界修复**：
  1. `FHeroKillVitality::TryRecover` 校验 `!bInternalFaulted`、`MatchOutcome == None` 且 `Player->bAlive == true`，杜绝死人复活；
  2. 延时牌以任何方式离开判定区（结算弃置、被拆或被转移）时清理 `DelayedBindings` 对应条目，避免同实体牌回收再贴命中旧绑定；
  3. `FHeroKillBattle::TryStart` 尊重 `Request.Deck.bShuffle`：`true` 时在开局发牌前调用洗牌流洗牌，`false` 时保持牌表原序；
  4. 收敛 `FHeroKillBattle` 零散单例状态为结构化活动续体，收口 `friend` 写入口。

---

### 3. Step 19B：加载器拆分、数据驱动派发层、脱敏选牌/统一救援、真实技能重验与无头随机压测

#### 3.1 统一出牌派发层、选牌脱敏与统一救援集合（回应 R1-06、R2-03）
- 正式出牌与 `TryCommitPlayIntent` 统一收口到 `FHeroKillCardPlayDispatcher::TryPlayCard(int32 Seat, int32 EntityCardId, const TArray<int32>& TargetSeats, FString& OutError)`，根事件 `EventId` 与结算区归属 `SettlementEventId` 共用同一事件号。
- **`SelectTargetCard` 选牌请求规范（用于釜底抽薪、探囊取物）**：
  - 19B 明确仅支持 `Count == 1`（配置其他 `Count` 在加载或派发校验期明确报错）；
  - 挂起请求携带 `TargetSeat` 与允许候选列表：装备区和判定区为明牌，提供 `(Zone, EntityCardId)`；**对手手牌区为暗牌，仅对外提供脱敏的盲选槽位/不透明令牌，严禁在请求中暴露对手手牌的 `CardId / Suit / Rank`，同时在请求打开时由引擎内部锁定 `(OpaqueToken -> ExpectedEntityCardId)` 映射**；
  - 提交时 `ValidateDecision` 复验 `TargetSeat`、选定区域在 `{Hand, Equipment, Judgment}` 内且目标候选仍在位（暗手牌按内部锁定映射复验同一 `ExpectedEntityCardId` 仍在对手手牌区，避免同槽换牌后误选另一张牌）；错目标、非法区、越界/失效令牌或已离区实体牌一律预检拒绝且零变更。
- **统一可救援牌集合（复用 19A 已接入的 `CardsById` 规则）**：
  - 19B 统一派发链路直接沿用 19A 基于 `Battle.CardsById` 生成的共用可救援集合（`bEnabled && Timing含Dying && EFF_HEAL_HP`），不再由攻击牌的 `responseCardIds` 或外部手传 `RescueCardIds`。
- **当前 10 张演示牌（[`demo_cards.json`](../../../Content/GameData/Cards/demo_cards.json)）闭合规格**：

| 演示牌 ID（英雄杀对应） | 时机 | 处理器与参数 | 入口与交互 | 预期结果 |
| :--- | :--- | :--- | :--- | :--- |
| `CARD_DEMO_STRIKE`（杀） | `PlayPhase` | `EFF_DEAL_DAMAGE` (`Damage`) | `TryPlayCard(Seat, CardId, {Target})`；查实时距离与 `limitPerTurn` | 挂起 `StrikeDefend`，白名单取 `responseCardIds`；`Defend` 免伤，`Pass` 扣 `Damage` |
| `CARD_DEMO_DODGE`（闪） | `ResponseToAttack` | `EFF_NEGATE_ATTACK` | 仅经 `TrySubmitResponse(Defend)`；主动 `TryPlayCard` 拒绝 | 抵消攻击，闪与杀均按归属入弃牌堆 |
| `CARD_DEMO_PEACH`（药） | `PlayPhaseOrDying` | `EFF_HEAL_HP` (`Heal`) | 出牌阶段 `TryPlayCard` 自回血（满血拒）；濒死经 `TrySubmitResponse(Rescue)`（由统一救援集合授权） | 回复 `Heal` 点（截断上限）；濒死救回恢复父事件 |
| `CARD_DEMO_DRAW_TWO`（无中生有） | `PlayPhase` | `EFF_DRAW_CARDS` (`DrawCount`) | `TryPlayCard(Seat, CardId, {})` | 行动方摸 `DrawCount` 张 |
| `CARD_DEMO_DISCARD_ONE`（釜底抽薪） | `PlayPhase` | `EFF_DISCARD_TARGET_CARD` (`Count=1`) | `TryPlayCard(Seat, CardId, {Target})`；目标三区皆空拒；否则发脱敏 `SelectTargetCard` 请求 | 弃置所选实体牌；若为装备则加成即时失效 |
| `CARD_DEMO_STEAL_ONE`（探囊取物） | `PlayPhase` | `EFF_TRANSFER_TARGET_CARD` (`Count=1`) | 同上，额外校验实时距离 `≤ baseDistance`；发脱敏 `SelectTargetCard` 请求 | 转移至行动方手牌（保持 `EntityCardId`）；若为装备则原主加成即时失效 |
| `CARD_DEMO_DELAY_SKIP`（画地为牢） | `PlayPhase` | `EFF_DELAY_JUDGMENT_SKIP_PLAY` (`SafeSuit`) | `TryPlayCard(Seat, CardId, {Target})` | 移入目标判定区并按 `SafeSuit` 绑定；判定失效跳出牌，离区清绑定 |
| `CARD_DEMO_JUDGMENT_DRAW`（演示即时判定牌） | `PlayPhase` | `EFF_IMMEDIATE_JUDGMENT_DRAW` (`MatchColor`, `DrawCount`) | `TryPlayCard(Seat, CardId, {})` | 立刻翻牌（空堆按 19A 回收规则），匹配颜色则摸 `DrawCount` 张 |
| `CARD_DEMO_EQUIP_MOUNT_MINUS`（进攻马） | `PlayPhase` | `EFF_STAT_DISTANCE_OFFSET` (`DistanceDelta`) | `TryPlayCard(Seat, CardId, {})` | 装入 `OffensiveHorse`（同槽替换），实时影响 `GetDistance` |
| `CARD_DEMO_EQUIP_WEAPON_TRIGGER`（触发型演示武器） | `PlayPhase` | `EFF_STAT_ATTACK_RANGE` (`AttackRange`) | `TryPlayCard(Seat, CardId, {})` | **19B 核销武器装卸与基础 `AttackRange`**；其 `grantedSkillId`（`SKILL_DEMO_EQUIP_FOLLOWUP`，内部引用 `EFF_FOLLOWUP_STRIKE`）按原计划留待 **Step 22** 核销 |

- **抵消（无懈可击）与处理器兼容**：当前 `demo_cards.json` 尚无无懈可击演示牌，19B 通过测试定义覆盖统一 `TrySubmitResponse(Nullify)` 并在报告显式标注；[`demo_rules.json`](../../../Content/GameData/Rules/demo_rules.json) 中 4 个技能处理器（`EFF_VIRTUAL_CARD_CONVERT / EFF_MODIFY_DAMAGE / EFF_REDUCE_DAMAGE / EFF_FOLLOWUP_STRIKE`）在 Data 加载期保持兼容，非法参数整批拒载且旧快照不变。
- **数据消费证明**：使用不会触发距离下限截断的定向夹具验证运行时真正消费定义——修改 `Damage`（`1 → 2`）、`DrawCount`（`2 → 3`），以及在防守方装备防御马（距离升为 `2`）的局面下将武器 `AttackRange` 从 `1` 改为 `2`（跨越命中边界），断言结算结果同步变化。

#### 3.2 加载器拆分、强类型技能解析与真实双点重验（回应 R1-07、R2-04）
- **加载器拆分与强类型解析**：
  - 将 977 行的 `HeroKillGameDataLoader.cpp` 按职责拆分为规则、卡牌、牌表与公共读取辅助单元，保证所有手写源码远低于 1000 行预警线。
  - `HeroKillSkillJson.cpp` 改用 `TryGetObjectField` 解析 `cost`，使用强类型 `FHeroKillSkillCost`（`CardCount >= 0`、`DiscardCount >= 0`、可选 `RequiredColor` 仅允许 `Red / Black`）与强类型 `FHeroKillEffectSpec`（保留 `HandlerId` 与带类型校验的整型/字符串参数），覆盖非对象 `cost`、负数、非法颜色与非法参数类型负例，断言旧快照不被替换；技能定义表深拷贝进入 `FHeroKillBattle`。
- **真实规则消费与双点独立重验**：
  - `FHeroKillSkillInstance` 绑定真实锚点：`OwnerSeat`、`Source`、`DefId`、装备实例的 `BoundEntityCardId`、临时状态的 `BoundStatusId`，并按 `StableInstanceId` 维护本回合/整局已用次数（19B 提供明确的 `TestOnly_SetUsageCount` 夹具用于测试限次边界；真实发动扣费与按发动/按成功计次累加留给 Step 20）。
  - `TryRecheck` 接收实时 `FHeroKillSkillRecheckContext`（引用 `FHeroKillBattle` 与当前事件/目标上下文），实际执行已登记条件谓词与目标规则：
    - `COND_OWNER_ALIVE` → 查 `Battle.FindPlayer(OwnerSeat)->bAlive`；
    - `COND_SOURCE_PRESENT` → 装备查 `Zones.GetAllEquipmentCards(OwnerSeat).Contains(BoundEntityCardId)`，临时状态查 `Player->OngoingStatuses`，自带/主印查持有者绑定；
    - `COND_TARGET_LEGAL` → 按技能 `TargetRule`（`None / Self / Other / Any`）校验上下文目标存活与合法性；缺少必要目标上下文时安全跳过并写明原因（`"缺少目标上下文"`）；
    - 费用与限次（回应 R3-02）→ 查实时手牌张数与 `RequiredColor` 匹配张数；限次严格遵守 Core 既有的**零值不限契约**（`LimitPerTurn == 0` 表示每回合不限、`LimitPerMatch == 0` 表示整局不限，含演示技能缺省整局上限）：**仅当 `LimitPerTurn > 0` 时校验 `UsedThisTurn < LimitPerTurn`，仅当 `LimitPerMatch > 0` 时校验 `UsedThisMatch < LimitPerMatch`**。
  - 删除 `FHeroKillSkillSkip` 中恒为 `false` 的 `bCharged / bCounted / bRolled` 字段；零消耗断言严格以**每次重验调用前/后**的即时快照比对牌区、计次与 `Battle.GetRng().GetSkillStream().GetRawDrawsConsumed()`，避免把制造失效的外部移牌误算为重验副作用。

#### 3.3 无头随机动作压测门禁与构建面板小修（回应 R2-05）
- 新增 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 并纳入后续每步常规回归：
  - **独立种子派生**：3 组基准种子（`20261213ULL`、`20261214ULL`、`20261215ULL`）× 每种子 10 局 = 30 局；单局种子由 `MatchSeed = BaseSeed ^ (uint64(MatchIndex + 1) * 0x9E3779B97F4A7C15ULL)` 派生，保证每局轨迹独立且 100% 可复现。
  - **区分正常终局与动作上限**：
    - **A 组（快速终局保底组，前 20 局）**：使用演示牌表快照但将测试对局 `MaxRounds` 覆写为 `12`、单局动作上限 `500` 步，要求**全部 20 局在 500 步内到达真实终局（死亡胜负或规则平局）**，超 500 步未终局直接判失败；
    - **B 组（默认规则长局组，后 10 局）**：沿用演示默认 `MaxRounds = 200`、单局动作上限 `500` 步；到达 500 步仍在合法推进的局单列为 `TruncatedByStepCap`（不混充正常终局）。
  - **分类统计与探针覆盖断言**：报告严格四分列 `NormalOutcome / TruncatedByStepCap / BudgetExceeded / DeadlockOrFault`（普通演示局中 `BudgetExceeded` 与 `DeadlockOrFault` 均必须为 `0`，A 组 `TruncatedByStepCap` 必须为 `0`）；驱动策略按 70% 合法推进 + 30% 非法探针混合执行，并在**每局到达正常终局后立即追加一次“终局后操作”探针**（断言拒绝且零变更）再收样，同时断言 30 局累计中每类必测探针（过期序号、错座位、挂起中插牌、终局后操作、合法推进）执行次数均 `> 0`。
  - **每步不变量与复现记录**：断言牌数守恒且无一牌两区、非法探针拒绝前后状态逐项一致、挂起请求存在时合法响应必可推进、终局锁定、装备加成实时一致、同种子复跑序列与结局逐字一致；失败时打印 `(BaseSeed, MatchIndex, MatchSeed, StepIndex, RecentActions, LastError, OutcomeCategory)`。
- `Tools/Scripts/BuildPanelServer.py` 的 `GET / POST` 入口增加本机 `Host` 头校验（仅放行带实际绑定端口的 `127.0.0.1:<port>` 与 `localhost:<port>`），补齐自动化用例覆盖合法本机请求通过与伪造 `Host` 返回 `403`。

---

## 证据

1. **基线实测结果（审核方独立复跑）**：Windows 10 x64 + 源码版 UE 5.4.3，`main` 基线 `e7e213e`，`BuildEditor.bat` 增量构建退出码 `0`；`RunHeadlessTests.bat` 运行 S01～S19 共 52 项用例全部通过（`failed=0`、`notRun=0`、`succeededWithWarnings=0`），三份 `Config/*.ini` SHA-256 不变（[`HK-CORE-002/Round-01/REVIEW.md`](../Round-01/REVIEW.md)）。
2. **源码事实位置**：
   - 旧出牌与意图提交缺收尾、开局状态与三层接口混杂：[`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L118-L337)、[`HeroKillTurnFlow.cpp`](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L29-L192)、[`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L54-L172)。
   - 防重入绕过、先移牌后校验、空白名单反转与救援名单来源：[`HeroKillEventTypes.h`](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h#L64-L80)、[`HeroKillStrikePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L165-L259)、[`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L122-L323)、[`HeroKillTrickPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L58-L313)。
   - 预算绕过点与跨挂起缺失：[`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L175-L353)、[`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L44-L58)。
   - 装备双份状态与距离下限：[`HeroKillEquipmentPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L10-L90)、[`HeroKillCombatRules.cpp`](../../../Source/HeroKillCore/Private/Rules/HeroKillCombatRules.cpp#L47-L56)、[`HeroKillZoneEffects.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillZoneEffects.cpp#L21-L87)。
   - 摸牌部分提交、判定空堆/延时多步结算、开局洗牌、死人回复：[`HeroKillDrawRecycle.cpp`](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L91-L175)、[`HeroKillJudgment.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L73-L123)、[`HeroKillDelayedPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L33-L123)、[`HeroKillBattle.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L70-L96)、[`HeroKillVitality.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp#L10-L31)、[`HeroKillPlayerState.cpp`](../../../Source/HeroKillCore/Private/Players/HeroKillPlayerState.cpp#L8-L20)。
   - 演示数据、技能重验、加载器行数（977 行）与面板 Host：[`demo_cards.json`](../../../Content/GameData/Cards/demo_cards.json)、[`demo_rules.json`](../../../Content/GameData/Rules/demo_rules.json)、[`demo_skills.json`](../../../Content/GameData/Skills/demo_skills.json)、[`HeroKillSkillJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L65-L327)、[`HeroKillSkillRegistry.cpp`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L158-L243)、[`HeroKillGameDataLoader.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp)、[`BuildPanelServer.py`](../../../Tools/Scripts/BuildPanelServer.py#L166-L232)。

---

## 未核实

1. **Step 19A / 19B 尚未实施**：故障注入异常封口、跨挂起操作级预算耗尽、暗手牌脱敏选牌、双检查点独立技能重验及 30 局无头随机回归的实机运行耗时与结果，均待采纳后在实施阶段经 UE 5.4.3 编译与无头自动化测试实测验证。
2. **既有 52 项用例的迁移面**：隔离测试夹具入口与启用开局 `bShuffle` 后，既有 `S09～S15` 测试需按需适配并在实施交接中逐项证明原有 52 项验收语义零降级。
3. **《英雄杀》正式基础牌库完整花色/点数/份数明细**：本提案仅冻结“基础牌库范围（排除暗杀、血杀等高级牌库）”与术语口径，具体每张正式牌的花色、点数、份数与技能微调规则留待正式内容清单阶段由用户逐项确认。

---

## 建议顺序

1. **Step 19A｜三层接口收口、统一防重入响应、跨挂起预算、最小定义装备派生与异常封口（L2）**
   - 实施第 2.1～2.5 节全部改造。
   - **单步验收**：过全局五项硬门禁；既有 52 项验收语义不降级；新增 `HeroKill.S19A.*` 定向覆盖：
     - 正式对外出牌收尾后请求关闭、根栈清空、底牌离结算区且可继续执行下一合法命令；`TryStart` 新局正常启动；挂起/终局拒绝非法插入；
     - 旧局/旧序号/错类型/错座位/连点/空白名单（拒交牌、放行 Pass/Resolve）/锦囊致濒死救回与无人救回（死亡终局优先且仅结算一次）；
     - 最小确定性故障注入验证三条已写状态后异常封口（响应已提交后续体失败、回收已移牌但未摸到牌失败、延时判定翻牌/弃牌后摸牌失败），断言可诊断封口、不可二次消费/重摸，并与预检零变更可重试对照；
     - 跨挂起事件预算（恰好 `N` 与 `N+1`、浅栈循环、跨多次响应累计、下一操作重置、成功后正常触发 `DrawRoundLimit`）；
     - 装备同槽替换/釜底抽薪弃马/探囊取物转移/死亡清区与真实攻防距离校验；
     - 判定原牌顶优先（不碰弃牌堆与洗牌流）、摸空弃非空回收、禁回收、双空、五区隔离、延时牌离区清理同 ID 重贴、死人回复拦截、开局 `bShuffle` 开关与随机流断言。

2. **Step 19B｜加载器拆分、数据驱动派发层、脱敏选牌/统一救援、真实双点重验与无头随机压测（L2）**
   - 实施第 3.1～3.3 节全部改造。
   - **单步验收**：过全局五项硬门禁；`HeroKillGameDataLoader.cpp` 拆分后全工程手写源码远低于 1000 行；新增 `HeroKill.S19B.*` 与改造后的 `S15 / S19` 全绿：
     - 10 张演示牌全链路数据驱动核销（含 `SelectTargetCard` 错目标/失效实体零变更与对手暗手牌脱敏断言、统一救援集合经真实出牌致濒死以「药」救回、触发型武器基础属性、测试定义无懈覆盖）及跨边界改配置值（`Damage`、`DrawCount`、防御马下武器 `AttackRange`）数据消费证明；
     - 强类型 `cost / params` 负例校验与旧快照零污染；
     - 真实对局“先过 `TryPrepareExecute` → 真实移牌/死亡/禁用/限次耗尽/颜色不足 → `TryPrepareConfirm` 拒绝”双检查点独立读取验证，明确覆盖 `LimitPerTurn == 0` 与 `LimitPerMatch == 0`（含演示技能缺省值）放行、正上限恰好耗尽拒绝，且每次重验前/后采样证明零消耗（已删恒假字段）；
     - 30 局固定种子无头随机回归（A 组 20 局 `MaxRounds=12` 100% 在 500 步内正常终局、B 组 10 局默认 200 轮区分 `TruncatedByStepCap`、`BudgetExceeded=0`、`DeadlockOrFault=0`、终局后执行探针再收样、全类探针覆盖计数 `> 0`、同种子复跑逐字一致）；
     - `BuildPanelServer.py` 本机带端口 `Host` 放行与伪造 `Host` 拒绝验证。

3. **Step 20 → Step 21 → … → Step 36**
   - 严格沿用 [`DECISIONS.md`](../../DECISIONS.md) 已采纳顺序推进，后续每步回归门禁自动携带 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。

---

## 明确不做

1. **不提前实现 Step 20+ 玩法机制**：不在 19A/19B 中实现主动技取消扣费、锁定技自动发动、可选概率技先确认、转化技、同名技能冲突、触发型武器技能结算（留 Step 22）或主辅印（留 Step 23～25）。
2. **不实现《英雄杀》高级/扩展牌库**：明确不做「暗杀」「血杀」「鸩」「符」等扩展牌。
3. **不重写已验证稳健的底层模块**：不重构 `PCG32` 随机源、万分比 `int64` 定点流水线、七级概率漏斗与 `FHeroKillCardZoneManager` 唯一移牌核心。
4. **不引入联机、GAS 或 UI 层代码**：保持 `HeroKillCore` 纯原生 C++ 与双座位 V1 边界。

---

## 对上一轮审核的处理

第 2 轮归档已保存至 [`HK-CORE-002/Round-02/`](../Round-02/STATUS.md)。对 [`Round-02/REVIEW.md`](../Round-02/REVIEW.md) 全部意见逐条处理如下：

1. **R2-01（19A 旧出牌独立收尾与 `TryStart` 生命周期边界）— 采纳**
   - 依据：`TryPlayFromHand` 与原“只压栈不结算”的 `TryCommitPlayIntent` 若留在 19A 对外命令路径且启用空栈闸门，会导致根帧残留阻断下一命令；`TryStart` 面向新对象不应套用回合闸门。
   - 改动位置：在「建议决定 2.1」明确 `TryStart` 独立生命周期边界，将无完整收尾的旧骨架方法隔离至测试夹具，限定 19A 正式对外出牌命令均闭环收尾，并在「建议顺序 Step 19A」补齐结算后栈空/底牌离区/可继续下一命令的验收。
2. **R2-02（19A 异常封口的可复核验收与判定原牌顶优先）— 采纳**
   - 依据：已选定的提交后异常封口与跨堆/延时部分提交失败必须有可复现的定向故障注入用例，正常判定亦须断言优先翻原牌顶。
   - 改动位置：在「建议决定 2.2 / 2.5」统一 `bInternalFaulted` 封口规则，覆盖响应已提交后续体失败、回收已移牌未摸到牌失败、延时判定翻牌/弃牌后摸牌失败三条路径，并在「建议顺序 Step 19A」补齐最小确定性故障注入用例与判定原牌顶优先断言。
3. **R2-03（19B 选牌脱敏规则与统一可救援牌集合）— 采纳**
   - 依据：`SelectTargetCard` 须遵守 `HK-CORE-001` 暗手牌不可见契约且限定 `Count == 1`；救援牌名单不能依赖攻击牌的 `responseCardIds` 或外部手传。
   - 改动位置：在「建议决定 3.1」明确 `SelectTargetCard` 的目标座位/合法区域复验与对手暗手牌盲选脱敏，明确所有伤害来源统一从本局 `CardsById` 筛选 `Dying + EFF_HEAL_HP` 形成可救援集合，并在「建议顺序 Step 19B」补齐脱敏、零变更与真实出牌致濒死以「药」救回用例。
4. **R2-04（19B 技能重验消费实际规则与双点独立读取）— 采纳**
   - 依据：重验须真正执行已登记条件谓词与 `TargetRule`，且需证明 `TryPrepareExecute` 与 `TryPrepareConfirm` 各自独立读取实时局面。
   - 改动位置：在「建议决定 3.2」给出 `COND_OWNER_ALIVE / COND_SOURCE_PRESENT / COND_TARGET_LEGAL` 与 `TargetRule` 实时映射、缺上下文安全跳过策略、实例级计次测试夹具，并在「建议顺序 Step 19B」补齐“先过出队→局面变更→确认拒绝”用例及每次重验前/后即时采样零消耗断言。
5. **R2-05（19B 随机回归区分正常终局与动作上限）— 采纳**
   - 依据：默认 200 轮在 500 步内未必终局，且需明确同基准种子下各局独立轨迹与探针实际覆盖率。
   - 改动位置：在「建议决定 3.3」与「建议顺序 Step 19B」明确 `MatchSeed` 派生公式，拆分为 A 组（20 局 `MaxRounds=12`，500 步内必达真实终局，超限判失败）与 B 组（10 局默认 200 轮，超限单列 `TruncatedByStepCap`），并强制分列统计结局与断言每类探针执行次数 `> 0`。
6. **数据事实勘误（非阻塞）与《英雄杀》术语对齐 — 采纳**
   - 改动位置：在「建议决定 3.1」更正连锋刃 `grantedSkillId` 为 `SKILL_DEMO_EQUIP_FOLLOWUP`（引用 `EFF_FOLLOWUP_STRIKE`），将距离数据消费夹具改为防御马下武器 `AttackRange` 跨边界测试；并在「要决定的问题」「建议决定 1」「明确不做」正式对齐《英雄杀》基础牌库术语与范围（不含暗杀、血杀等高级牌库）。

### 终轮恢复条件补齐（回应第 3 轮 `REVIEW.md` 的 R3-01～R3-03）

1. **R3-01（19A 锦囊救回缺少同一步可用救援名单）— 采纳**
   - 依据：19A 已接入 `CardsById` 且要求空白名单拒绝交牌，必须同步在 19A 提供共用救援名单来源，否则锦囊致濒死救回用例无法在 19A 闭环。
   - 改动位置：在「建议决定 2.4」将基于 `Battle.CardsById` 生成共用可救援牌集合（`bEnabled && Timing含Dying && EFF_HEAL_HP`）前置到 19A，供杀、锦囊等所有伤害来源共用；完整数据派发仍归 19B。
2. **R3-02（19B 限次比较须保留零值不限契约）— 采纳**
   - 依据：`FHeroKillSkillDefinition` 与 `HeroKillSkillJson.cpp` 均约定 `LimitPerTurn == 0`、`LimitPerMatch == 0`（含缺省值）表示不限次数，直接比较 `< 0` 会误拒现有技能。
   - 改动位置：在「建议决定 3.2」与「建议顺序 Step 19B」明确两个维度仅在上限 `> 0` 时比较已用次数，并补齐零值/缺省放行与正上限耗尽拒绝用例。
3. **R3-03（明确正式内容边界）— 采纳**
   - 依据：保持 `HK-CORE-001` 已采纳的正式内容来源口径与 [`docs/ManifestSchema.md`](../../../docs/ManifestSchema.md) 登记流程，不将本提案中的参考牌种直接核定为正式清单。
   - 改动位置：在「要决定的问题」与「建议决定 1」明确《英雄杀》基础牌库仅作类别与术语参考、排除高级扩展牌库，正式条目与来源仍待后续正式清单冻结时由用户确认。
4. **终轮非阻塞实施核对项 — 采纳**
   - 改动位置：在「建议决定 3.1」为暗手牌盲选补上请求打开时的内部 `(OpaqueToken -> ExpectedEntityCardId)` 锁定复验；在「建议决定 3.3」与「建议顺序 Step 19B」补齐终局后追加探针再收样，以及普通演示局 `BudgetExceeded = 0` 的四分列统计。
