# HK-CORE-006｜第 1 轮独立审核

Review Tier　`L2` · Round 1 · 2026-12-22 · 结论 `CHANGES_REQUESTED`

[提案](PROPOSAL.md) · [状态](STATUS.md) · [审核格式](../../README.md)

## 本轮核对了什么

- **范围**　按用户要求审核 006 全题，重点为 28C-03～05：全场监听注册、统一事件调度、多层嵌套与恢复。[005 第 3 轮终审](../../REVIEW.md)状态保持不动，本稿不对 005 下结论。
- **文档**　README、PROPOSAL、STATUS、GUIDE、CATALOG 组头及 S、Q 两族、TRACE，任务单 [01](Steps/28C-01.md)、[02](Steps/28C-02.md)、[03](Steps/28C-03.md)、[04](Steps/28C-04.md)、[05](Steps/28C-05.md)、[06](Steps/28C-06.md)、[12](Steps/28C-12.md)。需求核对 B52～B76、B83、B96、B117～119、B132、B289、B339～345、B434。
- **源码**　HEAD `e9f2c18` 加工作树，含未审 Step 29 差异。逐个打开 03～05 引用的 19 个符号，均存在，行号与工作树一致。另读 HeroKillSkillEffects、HeroKillSkillDamageAndPhaseHooks、HeroKillHandEmptyFacts、HeroKillS28BTypes.h、HeroKillBattle.h 的续体成员，以及 `git diff HEAD` 中 Events、Skills 两目录。
- **测试**　静态阅读 `HeroKill.S19.Registry.UniqueSourceAndStableOrder` 与 S21 监听夹具。
- **未做**　未构建，未运行自动化。以下结论均来自静态阅读。

## 属实

1. **现有基座能承接 03～05。**
   - 同时只有一笔 `OpenRequest`，让位的请求进 `SuspendedRequests`，挂起只绑栈顶事件（[EventStack#L391-L440](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L391-L440)）。"仅栈顶可答"已有结构基础。
   - 预算按根操作跨等待累计。`EndRootOperation` 仅在栈空、无请求、未终局时清零（[#L351-L364](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L351-L364)），超限写 `BudgetExceeded` 和完整诊断（[#L263-L334](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L263-L334)）。05.09、05.10 可以在此基础上验证。
   - 子结果一次性消费已实现：弹栈写 `bChildResultPending`，`ResumeTopFrame` 先清标志再路由（[ResumeRouter#L128-L135](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L128-L135)）。
   - 现有三个候选收集器都遍历 `GetAllInstances` 全表。排序按 `ActiveSeat` 环形距离计算（[RecheckAndQueue#L18-L58](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRecheckAndQueue.cpp#L18-L58)）。
   - 注册表已有锚点、合并贡献者、独立策略和重复拒绝（[SkillRegistry#L177-L351](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L177-L351)）。
2. **03 列出的缺口真实存在。**`TryDisable`、`TryEnable` 只写一个布尔值（[UsageAndDisable#L37-L65](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillUsageAndDisable.cpp#L37-L65)），03.08 的叠加封锁需要新增计数。`UnregisterEquipment` 直接删除实例（[Registry#L142-L163](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L142-L163)），必须先保留离场快照。`TryRecheck` 对阵亡持有者一律拒绝（[RecheckAndQueue#L222-L228](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRecheckAndQueue.cpp#L222-L228)），03.07 的死亡专属需要新增例外。
3. **05.01 针对的是真实缺陷。**技能效果循环（[SkillEffects#L830-L836](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L830-L836)）在首项效果的子事件挂起后，仍立即执行同一技能的后续效果。只有辅印追加效果会延后（[#L843-L862](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L843-L862)）。
4. **计数自洽。**验收共 132 行，即 10×5 + 11×2 + 12×5。采纳后共 90 个交审点，剩余 58 个，算式成立。
5. **04 的排序目标有需求原文支持。**B68～B73 写明"同一时机同级按回合归属者起逆时针逐人处理，个人内部默认强制先于可选。多个强制技能按预设稳定优先级……勿按装配槽排序"。

## 不成立或说重了

1. 提案称"采用……既有显式事件栈"，低估了改造量。现有帧只有 `ResumeCursor` 和 1 字节子结果（[EventTypes.h#L239-L270](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h#L239-L270)），业务进度存放在对局上的单例续体里。05 实际要把单例续体与栈对齐，见 R1-03、R1-04。
2. 05 交付说"业务发射器未齐处用已注册的最小效果"，与 GUIDE"禁止夹具串联下一监听"冲突。06 之前唯一能产生嵌套时点的已注册效果是 `EFF_TRIGGER_TIMING`，它正是按字符串串联下一时点。见 R1-05。
3. 03.01、04.01 在基线上很可能已经通过：收集器本来就全表遍历，排序本来就按环形距离。作为新能力的证据偏弱，需要配上基线会失败的反例，分别并入 R1-01、R1-02。

## 遗漏

### 006-R1-01｜03：事实关系与效果目标没有分开

影响 03，连带 04 与 09。

**事实**　重验上下文只有一个 `TargetSeat`，它同时充当"事实涉及谁"和"效果指向谁"（[SkillRegistry.h#L127-L146](../../../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h#L127-L146)）。`TargetRule=Self` 要求 `TargetSeat` 等于持有者（[RecheckAndQueue#L131-L135](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRecheckAndQueue.cpp#L131-L135)），因此远席的自身目标监听会被过滤掉。伤后收集器还把角色关系写死为"持有者等于来源或目标"（[DamageAndPhaseHooks#L59-L74](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp#L59-L74)）。03 的源码清单不含 `TryTriggerTiming`、`TryTriggerNestedTiming`、`TryDispatchPostDamage` 这三个收集器，03.10 所说的"实际集合"没有明确的比对对象。

**最小修正**　03 步骤 1 规定订阅所声明的角色关系，如行动者、响应者、受影响席、旁观、任意席，并与效果目标分字段，不再复用 `TargetSeat`。源码清单加入上述三个收集器，03.10 逐一与之差分。03.01 增加基线必然漏掉的反例：远席、`TargetRule=Self`、订阅"任意席受伤"。旁观关系的业务接入仍留在 09。

### 006-R1-02｜04：新排序与已批准回归冲突，未给处理口径

**事实**　`TriggerLess` 依次比较 `PhaseOrder`、`Priority`（跨座位、降序）、环形距离，没有强制或可选的排序键（[RecheckAndQueue#L25-L58](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRecheckAndQueue.cpp#L25-L58)）。已批准的 `HeroKill.S19.Registry.UniqueSourceAndStableOrder` 期望顺序为 `{3,4,1,1,2}`（[S19SkillRegistryTest#L146-L163](../../../Source/HeroKillTests/Private/HeroKillS19SkillRegistryTest.cpp#L146-L163)），即 1 号席优先级 9 排在 0 号席优先级 5 之前。按 04.02 和 B68，同一时机应先处理 0 号席。GUIDE 同时要求 174 个旧名全部保留通过，两者无法同时满足。

**最小修正**　04 先明确 `Priority` 的语义：它是跨席生效的"专项依赖"层，还是只在个人内部为强制技提供稳定顺序。若取后者，04 应列出须变更的旧期望，至少包括上述测试，并以 B68～B73 为依据在 CRDocs 逐条登记，不删测试、不弱化断言。门禁相应改为"旧名全在，期望变更逐条有据"。04.02 增加"高优先级项在后席"的反例，并把个人内"强制先于可选"写成显式排序键。

### 006-R1-03｜05：单例续体缺少重入清单，已发现一处泄漏

**事实**　业务续体都是对局上的单例。`Strike`、`Dying`、`Trick`、`ActiveDamage`、`Judgment` 有 `Suspended*` 旁栈，`SkillTrigger` 有 `ParentSkillTriggerStack`。以下几项没有旁栈（[Battle.h#L888-L936](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L888-L936)、[S28BTypes.h#L128-L174](../../../Source/HeroKillCore/Public/Events/HeroKillS28BTypes.h#L128-L174)）：

- `SelectTarget`、`DelayedActive`、`TurnPhaseCont`、`S28B.Interaction`、`DeferredSkillDamage`
- S28B 的自选顺序状态和本机会取消集
- `S28B.Last*` 系列"最近事实"字段

05 允许任意效果压入子帧，这些单例会被子树覆盖。已有现成例子：`LaunchTriggerQueue` 每开一个队列都会调用 `S28B.ResetOpportunityCancel()`（[Executor#L342](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L342)），把父队列的 `ResolvedSkillOrderGroups` 和 `CancelledOptionalSeatsThisOpportunity` 一起清空（[S28BTypes.h#L168-L174](../../../Source/HeroKillCore/Public/Events/HeroKillS28BTypes.h#L168-L174)）。父队列恢复后，同组剩余可选技会再出一次 `SkillOrderChoice`。效果循环问题见"属实"第 3 条。

**最小修正**　05 步骤 1 增加单例续体清单，逐项定为"移入帧或旁栈"或"嵌套开启时显式拒绝并记录原因"，每项配一条测试。源码清单加入 `SkillExecutor.LaunchTriggerQueue` 和 SkillEffects 效果循环。05.01 增加两个分支："父队列已确定自选顺序后，子树开新队列"，以及"同一技能两项效果、首项挂起"。

### 006-R1-04｜05：新旧帧混栈时由谁推进没有定义

**事实**

- 旧续体收尾时同步递归调用 `ResumeTopFrame`：[StrikePlay#L87](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L87)，[DamagePlay#L116](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L116)、[#L488](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L488)、[#L851](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L851)，[Judgment#L778](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L778)，[DamageAndPhaseHooks#L236](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp#L236)，以及 ResumeRouter 自身的三处。`TrySubmitResponse` 本身没有推进循环（[#L414-L518](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L414-L518)）。05 引入栈顶循环后，06～10 之前栈上仍会混有大量旧帧。
- `Generic` 帧在非终局时直接返回成功（[ResumeRouter#L360-L363](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L360-L363)）。调度窗若沿用 `Generic`，栈会静默停住。
- 终局清栈循环遇到 `Interaction`、`CardSelect` 帧就 `break`（[#L93](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L93)），栈清不干净。
- `SkillConfirm` 按请求种类路由到单例 `SkillTrigger`（[#L435-L437](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L435-L437)）。新调度器发出的确认请求会和旧队列争用同一个续体。

**最小修正**　05 明确三条规则：

1. 调度窗使用新的 `FrameKind`，不复用 `Generic`。
2. 弹栈后由谁推进只有一条规则：要么旧的递归入口遇到新帧只返回、不推进，要么全部回到统一循环。
3. 请求按"栈顶帧种类＋请求种类"路由。

验收相应加分支：旧 Strike 或 Damage 帧压出新窗口，新窗口等待后返回，旧帧恰好恢复一次，可并入 05.01 或 05.06。05.08 的终局注入覆盖全部帧种类，包括 `Interaction`、`CardSelect` 和新增种类。

### 006-R1-05｜05：嵌套链没有合规的驱动来源

**事实**　06 之前能产生嵌套时点的已注册效果只有 `EFF_TRIGGER_TIMING`（[SkillEffects#L590-L618](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L590-L618)），它用 `ChildTiming` 字符串直接触发下一时点。它的 `SameEventDedupTest` 参数会复用父事件号，既不分配新帧，也不扣预算（[SkillChain#L191-L205](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L191-L205)）。GUIDE 禁止夹具串联下一监听；02 禁止未知字符串兜底，并规定事实序号不扣事件预算。按现有文字，05.02、05.09、05.10 找不到合规的构造方式，预算按什么单位扣也不明确。

**最小修正**　不改顺序，在 05 写明驱动来源。建议把 `EFF_TRIGGER_TIMING` 收敛为一个类型化的"受控测试事实"族，并满足以下约束：

- 不进入 164 项目录，正式定义不可订阅。
- 只经生产注册和调度器派发。
- 每个子事实包压一帧，扣一次根预算。
- `SameEventDedupTest` 不算新事实。

去留由 12 决定。替代做法是在 05 提前接通真实摸牌 D05，但这会把 07 的工作前移，不建议采用。

## 顺序

不改：28B → 28C-01 → 02 → 03 → 04 → 05 → 06～11 → 12 → 29A～32K。R1-01～05 都在原步骤内补充口径和验收分支，不增删步骤。R1-02 若选择保留跨席优先级，04.01～04.03 的预期要同步改写，仍在 04 内完成。

## 未核实

- 未构建，未运行任何自动化。
- 未逐项复核 MAPPING 中 39 名英雄、60 项技能、55 项可授与 5 项专属的划分、11 组辅印，以及 30 种 106 张牌，也未深审 06～11 的验收矩阵。这些不在本轮重点范围。
- HEAD 与工作树在 ResumeRouter、Executor、RecheckAndQueue、EventTypes.h、ResumeTypes.h 上有 Step 29 差异，本稿行号按工作树。批准版本中尚无 `TryTriggerTiming("AfterStrikeDefended")` 和 AoE 帧分支（[ResumeRouter#L212-L219](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L212-L219)、[#L243-L253](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L243-L253)）。04 的旧入口清单应以 `e9f2c18` 为准，29 新增的入口在 29 复验时补登。
- 改造为栈顶循环后的运行成本，以及默认预算 256 是否仍有余量。

## 结论

`CHANGES_REQUESTED`。

方案方向、拆步和顺序成立，目录与源码引用准确。03～05 有五处缺口会改变实施做法：

- 事实关系与效果目标未分开（R1-01）
- 新排序规则与已批准回归冲突（R1-02）
- 单例续体会被嵌套覆盖（R1-03）
- 新旧帧混栈时推进归属不明（R1-04）
- 嵌套链没有合规驱动来源（R1-05）

请提案方按编号修订 03～05 任务单与 GUIDE，然后交第 2 轮审核。005 第 3 轮终审状态未改动。

### 非阻塞备注

- 外问恢复目前只更换 `RequestSeq`，候选、令牌、池牌都原样复制（[ResumeRouter#L141-L185](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L141-L185)）。让位白名单不含 `SelectTargetCard` 等请求种类（[EventStack#L490-L507](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L490-L507)）。GUIDE 第 7 条已要求重建，05 实施时按请求种类分别重建即可。
- 去重键只在执行时写入（[SkillChain#L56-L64](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L56-L64)），放弃和取消不留记录。04.09 建议增加"放弃后经第二个兼容入口再次进入"的分支。
