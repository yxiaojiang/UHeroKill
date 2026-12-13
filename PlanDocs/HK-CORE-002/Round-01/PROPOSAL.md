# 方案提案（PROPOSAL）

- **Topic ID**：`HK-CORE-002`
- **话题名称**：Step 20 前置地基加固——统一行动闸门、防重入响应、操作级事件预算、实时装备派生与数据驱动派发层
- **Round**：第 1 轮
- **Review Tier**：`L2`（中等级）
- **提案方**：Antigravity
- **日期**：2026-12-13

---

## 要决定的问题

在对 Step 01～19 代码库进行交叉独立审查（见 [`Temps/P1.txt`](../../../Temps/P1.txt) 及本轮源码复核）后，确认当前对局流程层（Step 11～15、Step 19）存在多处高危结构性缺陷：响应入口绕过防重入可致对局永久卡死或吞牌、无全局行动闸门导致终局/挂起期间可插入非法操作、装备加成双份状态残留、事件预算未按单次操作累计、卡牌/技能参数由调用方手传而非由数据驱动，以及死人可被回复复活、技能 `params` 解析丢失等隐患。

本提案需要决定以下四件事：
1. **实施节奏**：是否在 Step 19 与 Step 20 之间插入两个前置加固步（`Step 19A` 与 `Step 19B`，保持后续 Step 20～36 原编号不变），先补齐地基再启动 Step 20？
2. **判定空堆规则口径（用户已拍板）**：判定翻牌遇到「摸牌堆空、弃牌堆非空」时，是否按用户指示改为「先按五区隔离规则回收弃牌堆重洗后再翻牌」，仅在双堆皆空（或禁回收且摸牌堆空）时返回 `NoJudgmentCard`？
3. **架构收口边界**：是否按本提案收口全局行动闸门、统一响应入口、操作级事件预算、实时装备推导、卡牌/技能数据驱动派发层，并提前拆分逼近 1000 行预警线的 `HeroKillGameDataLoader.cpp`？
4. **验收门禁升级**：是否将「数据快照驱动核销」与「固定种子无头随机动作压测（不变量巡检）」纳入自 Step 19B 起的常规自动化回归门禁？

---

## 建议决定

1. **采用双步前置加固（`Step 19A` + `Step 19B`），不改 Step 20～36 原编号**
   - 在 [`.claude/Plan.md`](../../../.claude/Plan.md) 的 Step 19 与 Step 20 之间插入 `Step 19A`（状态机、防重入、预算、装备与边界修复）和 `Step 19B`（数据驱动派发层、技能参数补全与无头随机压测），使 Step 20～36 编号与既有文档引用保持连续。
2. **明确判定翻牌的弃牌回收口径（已获用户确认）**
   - `FHeroKillJudgment::TryFlip` 在摸牌堆为空时：若牌表允许弃牌回收且弃牌堆非空，**先将弃牌堆经洗牌流重洗转入摸牌堆（手牌/结算/装备/判定/移出五区严格隔离），再翻牌顶一张**；仅当双堆皆空或规则禁止回收导致无牌可翻时，返回 `NoJudgmentCard`（不计为判定失败、不重试）。
   - 成功翻牌发生移牌时，必须置 `bRoundProgress = true`，与 Step 11 轮末进展定义对齐。
3. **建立全局行动闸门与统一防重入响应入口**
   - 在 `FHeroKillBattle` 收敛统一的 `EnsureCanAct(Seat, ExpectedPhase, ActionName, OutError)`，强制同时校验：`MatchOutcome == None`、无未完成决策请求 `OpenRequest.bOpen == false`、顶层主动行动时 `EventStack` 为空、行动座位存活；所有公开改局入口（阶段推进、出牌、杀、锦囊、装备、延时牌、回复等）均先过此闸门。
   - `FinishTurn` 跳过已死亡座位（双人局一方已死时直接终局，不再把回合交给死人）。
   - `FHeroKillDecisionRequest` 增加 `EHeroKillRequestKind Kind` 与 `uint64 SourceEventId`；新增只读预检 `ValidateDecision` 与统一提交入口 `TrySubmitResponse(const FHeroKillResponse&, FString&)`，由调用方显式传入 `(BattleId, RequestSeq, ResponderSeat, Action, CardId)`。
   - 所有响应处理严格固定为「① 只读预检（序号/座位/类型/动作/白名单）→ ② 移牌或改血 → ③ 关闭请求」，**响应牌/救援牌/抵消牌白名单为空一律视为拒绝**。
4. **修复事件预算为“单次操作累计制”**
   - 在 `FHeroKillBattle` 引入 `BeginOperation() / EndOperation()`（RAII 作用域守卫）与累计计数 `OperationEventCount`。
   - 所有分配事件号的地方统一走 `TryAllocateEventId()`（消除 `StrikePlay / TrickPlay / Judgment / DelayedPlay / EquipmentPlay` 等 6 处绕过预算的直接 `NextEventId++`），每次递增即检查 `OperationEventCount > EventStackBudget`，超限立即置 `MatchOutcome = BudgetExceeded` 并拒绝后续派发。
   - `TryDispatchEvents` 先预检剩余预算并在测试完成后保证帧状态可收口（或限定为测试辅助接口并正确出栈），避免残留帧阻塞轮末 `DrawRoundLimit` 判定。
5. **消除装备双份状态与五处具体逻辑缺陷**
   - 删除 `FHeroKillBattle` 中的 `SeatAttackRange / SeatOffensiveMod / SeatDefensiveMod` 缓存数组；`GetDistance` 每次实时读取 `Zones.GetEquipmentCardInSlot()` 并查卡牌定义计算加成（确保拆、偷、死亡离场、跨区转移均零残留）。
   - 修复 `FHeroKillVitality::TryRecover`：拒绝已死亡角色（`!Player->bAlive`）与已终局对局，杜绝死人喝桃复活。
   - 修复 `FHeroKillDelayedPlay`：延时牌结算弃置或以任意方式离开判定区时清理 `DelayedBindings` 对应条目，避免实体牌回收再贴时命中旧绑定。
   - 修复 `FHeroKillCardZoneManager::DrawCards` 与 `TryAdvancePhase` 配合：跨牌堆补摸若第一段已移牌而后续异常，须显式标识部分变更或原子收口，防止阶段未推进导致重试重复摸牌。
   - 修复 `FHeroKillBattle::TryStart`：尊重 `Request.Deck.bShuffle` 标志——为 `true` 时在开局发牌前调用洗牌流洗牌，为 `false` 时保留指定牌序供确定性测试。
   - 收敛 `FHeroKillBattle` 内部零散单例中间态字段（`bStrikeActive / bTrickActive / bDyingActive` 等）为结构化活动上下文/事件续体，按模块逐步削减 7 个 `friend` 依赖；同时将当前 956 行的 `HeroKillGameDataLoader.cpp` 按领域拆分为独立解析单元，避免 Step 23 突破 1000 行预警线。
6. **补齐数据驱动派发层、技能参数解析与随机压测门禁**
   - `FHeroKillBattleStartRequest` 接收并深拷贝 Core 层的卡牌定义表与技能定义表（不引入 `HeroKillData` 反向依赖）。
   - 补全 `HeroKillSkillJson.cpp`：改用 `TryGetObjectField` 安全解析 `cost`，校验费用非负，完整保留 `cost.RequiredColor` 及每个 `effects[].params` 键值对进入 `FHeroKillSkillDefinition`。
   - 新增 `FHeroKillCardPlayDispatcher`，按 `handlerId` 分派效果；对外统一暴露 `TryPlayCard(Seat, EntityCardId, Targets, OutError)`，由卡牌定义与当前局面推导伤害、距离、限次、可响应牌列表，旧的带手工规则参数的静态函数降为内部实现。
   - Step 15 基准核销改造为从已加载快照驱动 `TryPlayCard` 遍历执行；Step 19 注册表接入实时状态查询回调（存活、装备在位、禁用、条件、费用与限次），删除恒为 `false` 的伪断言字段 `bCharged / bCounted / bRolled`。
   - 新增无头随机动作压测用例 `HeroKill.S19B.Fuzz.RandomActionsInvariant`（固定种子、多局、合法与非法接口混合调用），每步核查牌数守恒、区域唯一、装备加成一致性、终局锁定与无卡死推进；同时为 `BuildPanelServer.py` 补上本机 `Host` 头校验（`127.0.0.1` / `localhost`）。

---

## 证据

所有问题均已对照仓库当前源码逐行核实（与 [`Temps/P1.txt`](../../../Temps/P1.txt) 交叉印证并补充 5 处新发现）：

1. **防重入绕过、吞牌与白名单反转**
   - [`Source/HeroKillCore/Public/Events/HeroKillEventTypes.h`](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h#L64-L80)：`FHeroKillDecisionRequest` 无请求类型与来源事件字段。
   - [`Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L180-L259)：第 182、223 行直接读取 `Battle.GetOpenRequest()->RequestSeq`；第 217 行白名单为空时默认放行（与 [`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L248) 相反）；第 229～255 行先移“闪”入弃牌堆再提交校验。
   - [`Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L275-L299)、[`HeroKillTrickPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L254-L271)：同样直接取当前打开请求的 `RequestSeq`，且 `Nullify` 先移牌后校验。
2. **规则参数外传与伪数据驱动核销**
   - [`Source/HeroKillCore/Public/Battle/HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L324-L388)：对局内未持有卡牌/技能定义表；7 个 `friend` 类（第 316～322 行）直接读写私有字段。
   - [`Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L222-L381)：核销通过手写参数调用底层静态函数并手工 `Done.Add(...)`，未读取 JSON 快照。
3. **装备修正残留**
   - [`Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L60-L76) 写入 `SeatAttackRange / SeatOffensiveMod / SeatDefensiveMod`，但 [`HeroKillZoneEffects.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillZoneEffects.cpp#L21-L87) 与 [`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L95-L114) 移走装备牌时从未同步撤销。
4. **缺全局行动闸门与终局后继续推进**
   - [`Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp`](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L29-L162)：`EnsureActivePlay` 与 `TryAdvancePhase` 未检查 `MatchOutcome`、未检查 `OpenRequest.bOpen`、未检查座位存活，`FinishTurn` 照常切换至死亡座位。
   - [`Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L65-L160)：未拦 `bStrikeActive` 或挂起请求，失败前已移牌并置 `bTrickActive = true`。
5. **事件预算失效**
   - [`Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L70)：`if (1 > EventStackBudget)` 恒为假；第 187 行只查当前栈深度；第 296～310 行 `TryDispatchEvents` 每次从 0 计数且压入帧从不弹出；另有 6 处绕过预算直接 `NextEventId++`。
6. **独立审查新增证据**
   - 死人复活：[`Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp#L10-L31) 未检查 `bAlive`，调用 [`HeroKillPlayerState.cpp`](../../../Source/HeroKillCore/Private/Players/HeroKillPlayerState.cpp#L17) 将 `bAlive` 重置为 `true`。
   - 技能参数丢失与 JSON 非安全读取：[`Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L267-L327) 丢弃 [`Content/GameData/Skills/demo_skills.json`](../../../Content/GameData/Skills/demo_skills.json) 中的 `params` 与 `RequiredColor`，且第 268 行直接调 `GetObjectField`。
   - 判定未计进展与空堆不回收：[`Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L84-L123)。
   - 延时绑定不清理：[`Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L41)。
   - 开局未尊重 `bShuffle`：[`Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L79-L90)。
   - Step 19 恒假断言：[`Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h`](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h#L113-L119) 与 [`HeroKillS19SkillRegistryTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L199-L228)。
   - 单文件行数预警：实测 [`Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp) 当前为 **956 行**（距 1000 行预警线仅余 44 行）。
   - 构建面板缺 Host 校验：[`Tools/Scripts/BuildPanelServer.py`](../../../Tools/Scripts/BuildPanelServer.py#L166-L209)。

---

## 未核实

1. **未执行编译与无头测试**：本轮提案完全基于静态源码审查，尚未在当前分支复跑 `BuildEditor.bat` 与 `RunHeadlessTests.bat`；死锁与吞牌路径为按代码逐行推演得出，待 Step 19A 编写回归用例并在 UE 5.4.3 无头测试中实测复现与验证。
2. **既有 Step 09～15 测试对旧静态接口的依赖面**：将 `TryBegin / TryReplace` 等降为内部接口或收紧 `EnsureCanAct` 后，需要评估有多少已有 `S09～S15` 测试用例需要同步适配新入口（或在测试中通过合法阶段/快照调用），实施阶段逐一核对并保持全部原有验收语义不降级。

---

## 建议顺序

在既有 36 步计划的 Step 19 与 Step 20 之间插入两步，其余 Step 20～36 顺序与编号不变：

1. **Step 19A｜对局行动闸门、防重入统一响应、操作级事件预算与装备/边界修复**
   - 范围：
     - `EnsureCanAct` 全局闸门与 `FinishTurn` 跳过死亡座位；
     - `FHeroKillDecisionRequest` 增 `Kind + SourceEventId`、`ValidateDecision` 与统一 `TrySubmitResponse`，白名单为空一律拒绝，补「杀→濒死→误响应」防卡死/防吞牌回归；
     - `BeginOperation / EndOperation` + `TryAllocateEventId()` 操作级事件预算，消除 6 处绕过与未弹帧问题；
     - 删除装备缓存数组改为实时查区推导，补拆马/偷武器/死亡离场 3 条回归；
     - 判定翻牌改为「摸空弃非空且允许回收时先回收重洗再翻」并置 `bRoundProgress = true`；
     - 修复 `TryRecover` 复活死人、`DelayedBindings` 清理、`DrawCards` 部分失败防重摸、`TryStart` 尊重 `bShuffle`；
     - 收拢 `FHeroKillBattle` 单例中间态并拆分 `HeroKillGameDataLoader.cpp`（使单文件远低于 1000 行）。
   - 验收：过五项硬门禁，新增 `HeroKill.S19A.*` 全绿，既有 `S01～S19` 无回归。

2. **Step 19B｜卡牌/技能数据驱动派发层、技能参数补全与无头随机压测门禁**
   - 范围：
     - `HeroKillSkillJson.cpp` 完整解析 `effects[].params` 与 `cost.RequiredColor`、拦截负费用、改用 `TryGetObjectField`；
     - 卡牌定义表与技能定义表深拷贝进入 `FHeroKillBattle`；
     - 实现 `FHeroKillCardPlayDispatcher` 与统一出牌入口 `TryPlayCard(Seat, EntityCardId, Targets)`，所有规则参数从定义与局面推导；
     - 改造 S15 非触发演示牌核销为“从快照经派发器逐张驱动”；
     - 为 Step 19 注册表接通实时状态重验回调（存活、装备在位、禁用、条件、费用、限次），移除恒假字段 `bCharged / bCounted / bRolled`；
     - 新增 `HeroKill.S19B.Fuzz.RandomActionsInvariant` 无头随机动作压测并固化为后续每步必跑门禁；
     - 为 `BuildPanelServer.py` 补上本机 `Host` 头校验。
   - 验收：过五项硬门禁，新增 `HeroKill.S19B.*`（含多局随机压测）与改造后的 `S15 / S19` 全绿。

3. **恢复主线：Step 20 ～ Step 36**
   - 在稳固的闸门、预算、派发层与随机压测护航下，按原 [`Plan.md`](../../../.claude/Plan.md) 继续实施 Step 20（主动/被动/强制/可选先确认发动与双模式限次重置）及后续步骤。

---

## 明确不做

1. **不提前实现 Step 20+ 的玩法功能**：本轮提案不实现主动技取消零损耗、锁定技自动发动、可选概率技先确认、转化技、同名技能冲突或主辅印（仍留给 Step 20～25）。
2. **不重写已验证稳健的底层模块**：不重构 `PCG32` 随机源、万分比 `int64` 定点流水线、七级概率漏斗与 `FHeroKillCardZoneManager` 唯一移牌核心。
3. **不引入多人联机、GAS 或 UI 层代码**：严格遵守 `HK-CORE-001` 冻结的 `HeroKillCore` 纯原生 C++ 与双座位 V1 边界（仅顺手避免新增硬编码死假设，不扩展为多人规则）。
4. **不修改正式内容清单范围**：演示夹具仍仅用于机制验证，不充抵 V1 正式 100% 覆盖率。

---

## 对上一轮审核的处理

无（本话题第 1 轮提案）。
