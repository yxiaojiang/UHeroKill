# Step 28C-01 写点、恢复点与旧通知盘点

批准基线：`b5e5d38`（业务树与已验收 `e9f2c18` 的 `Source`/`Content`/`Tools` 树哈希一致）。盘点对象是隔离工作树中的 28B 业务代码，不含原工作树未审 Step 29 差异。

运行期统一事实类型、全场监听和调度器留给 28C-02～05。本表只冻结责任与缺口。

## 唯一提交入口

| 状态 | 当前唯一或主入口 | 说明 |
| --- | --- | --- |
| 实体牌跨区 | `FHeroKillCardZoneManager::MoveCards` | 七区守恒的物理提交点 |
| 装备联动移牌 | `FHeroKillBattle::MoveCardsWithEquipment` | 先移牌再收集空手；多数业务走此包装 |
| 摸牌（入手牌） | `FHeroKillCardZoneManager::DrawCards` | 经 `DrawPrefixInto` 调用 `MoveCards` 入座位手牌，不走装备包装；**唯一发布** `D04/D05/D06/D08`（先真实移牌再按需投影 `M11/M12`），`TryAdvancePhase` / `TryDrawForSeat` / `DrawCardsForS28B` / `TriggerNativeMiaojiBeforeTrick` / `ResumeTurnPhaseWindow` 为委托调用方不重复发布 |
| 摸牌（入结算区） | `FHeroKillCardZoneManager::DrawCardsToSettlement` | 经 `DrawPrefixInto` 以 `ReasonTag = Draw` 直调 `MoveCards` 入指定事件结算区，绕过 `MoveCardsWithEquipment`、不经过任何座位手牌；**唯一发布** `D04/D05/D06/D08` 与 `M18` 结算区暂存（不提前产 `M11/M12`，分配给接收者后才产获得）。调用方 `TryBeginSheshen` 仅负责 `S16`，不重复标唯一发布者 |
| 发牌 | `DealOpeningHands` | 内部 `MoveCards` |
| 洗牌与回收重洗 | `ShuffleDrawPile`（`GetShuffleStream`） | 开局 `Battle.TryStart -> ShuffleDrawPile` 属**初始化**，**不产生 `D07`**（抑制样本）；仅弃牌堆回收重洗（`DrawRecycle.DrawCards`、`DrawRecycle.DrawCardsToSettlement`、`Judgment.TryFlip`、恢复态 `Judgment.ResumeInteractiveJudgment`）才对应 `D07` |
| 体力与存活 | `PlayerState.ApplyResolutionHp` / `TrySetCurrentHp` | 物理写点。生产分路：伤害 `DamagePlay.Apply`（H06～H09/L01，旧通知 `TryDispatchPostDamage` 不作第二唯一发布者）、体力支付 `SkillExecutor.TryCommitActiveSkill`（H12）、标准回复统一提交 `EventStack.ApplyRecoverHp`（H15 唯一发布点，调用方包括普通用药 `CardPlayDispatcher -> Vitality.TryUseRecoverCard`、技能回血 `SkillEffects.ExecuteSingleEffect`、转换药 `VirtualCardConvert.TryCommitConversion`；`Vitality.TryRecover` 当前仅由 `BattleTestAccessor` 调用，标为**仅夹具**）、普通求药恢复 `DamagePlay.ContinueAfterResponse`（恢复，H15/L05/L07）、谪仙恢复 `DyingExclusive.TryHandleRescueAction`（恢复，弃牌+回血+`DrawCardsForS28B` 摸三，属濒死回复非 L12 死转活）、诀别/鸩杀标死 `ContinueFarewell` / `TryHandleRescueAction`（恢复，先标死再交 `AdvanceOrFinalizeDyingRound`，防重复死亡确认）、普通死亡确认与终局 `DamagePlay.AdvanceOrFinalizeDyingRound`（团队模式 B83 终局，互斥）/ `TrySettleDeathOutcome`（演示模式终局，互斥）。`DamagePlay.TrySelfLossThenSkillDamage` 当前仅由 `HeroKillBattleTestAccessor` 调用，标为**仅夹具**（保留 H11 缺正式技能接入边界） |
| 阶段 | `TryAdvancePhase` / `FinishTurn` / `DelayedPlay.ResumeTurnPhaseWindow` | 直接改 `Phase` 与回合清理（含 `FinishTurn -> EvaluateRoundEnd` 终局检查） |
| 技能额度与封锁/撤销 | `TryIncrementUsage` / `ResetTurnUsage` / `TryDisable` / `TryEnable` / `UnregisterEquipment` / `TryRemoveContributor` | `TurnFlow.FinishTurn` 调用 `SkillRegistry.ResetTurnUsage`（S09 重置）；`TryDisable` / `TryEnable` 已有值类型 API，当前 `Source` 全库仅测试模块调用，标为**仅夹具**（正式封锁接入留 28C-03/31D）；`EquipmentPlay` 对局离装调用 `SkillRegistry.UnregisterEquipment`（S02 离装撤销），`SealLoadout.TrySetSealSlot` 装配期替换/卸下主印调用 `SkillRegistry.TryRemoveContributor`（S02 主印贡献者撤销，与对局期离装撤销互斥） |
| 判定翻牌 | `Judgment.TryFlip` / `ResumeInteractiveJudgment` | `MoveOne` → `MoveCardsWithEquipment`；空堆回收时调用 `ShuffleDrawPile`（D07） |
| 三路随机 | `GetShuffleStream` / `GetSkillStream` / `GetAiStream` | 洗牌流归 `ShuffleDrawPile`；技能流归 `Permyriad.TryRoll`（`ProbPipeline.TryEvaluate` 查类预检不得抽数）；AI 流当前仅在 `EventStack` 预算诊断读取，尚未接入对局决策 |

## 三路追踪

- **根命令**：`TryStart`、`TryCommitPlayIntent`（`HeroKillEventStack.cpp:62`，提交后调用 `CardPlayDispatcher.TryPlayCard` 并清空意图）、`TryPlayCard`、`TryAdvancePhase`、`FinishTurn`（含 `ResetTurnUsage` 与回合末终局检查）、`TryReplace`、弃牌阶段。
- **恢复**：`TrySubmitResponse`、`ResumeTopFrame`、`ContinueAfterResponse`（含攻防与普通求药回血）、`TryHandleRescueAction`（谪仙回复、鸩杀标死）、`ContinueFarewell`（诀别标死与移牌）、`ResumeInteractiveJudgment`、`ResumeTurnPhaseWindow`。恢复只继续已提交事实，不另列唯一发布者。
- **直接效果与清理**：`DamagePlay.Apply`、`TryUseRecoverCard`（普通用药）、`ExecuteSingleEffect`（技能回血）、`TryCommitConversion`（转化移牌与转换药回血）、`ApplyRecoverHp`（标准回复提交点）、`DrawCards`、`DrawCardsToSettlement`、`TryBeginSheshen`、`TriggerNativeMiaojiBeforeTrick`、`TryCommitActiveSkill`（支付体力）、`AdvanceOrFinalizeDyingRound`（普通死亡确认/团队终局/清区）、`TrySettleDeathOutcome`（演示终局）、`ClearSeatZones`、技能费用移牌、判定改判、`ResetTurnUsage`、`UnregisterEquipment`、`TrySetSealSlot -> TryRemoveContributor`（装配期主印撤销）。（`Vitality.TryRecover`、`TrySelfLossThenSkillDamage`、`TryDisable`/`TryEnable` 当前仅由测试调用，标为仅夹具边界。）

## 旧通知

| 旧入口 | 现状 | 后续 |
| --- | --- | --- |
| `ListenTiming` 字符串 | `TryTriggerTiming` / `TryTriggerNestedTiming` 按名单点匹配 | 02 适配，03 类型化订阅 |
| `AfterDealDamage` / `AfterTakeDamage` | `TryDispatchPostDamage` 只匹配来源与受伤者 | 09 补 H10 旁观 |
| `AfterStrikeDefended` | 完全闪避后触发 | 08 接入 A14 |
| `BeforeStrikeDamage` | 防伤或修正 | 08/09 分 A16 与 H02 |
| `EFF_HAND_EMPTY_DRAW` | `HandEmptyFacts.Dispatch` 直接摸二 | 06 迁入统一 M07 |
| `ActivePlayPhase` | 主动记录，不自动扫描发动 | 04 接入 S06 |

## 已定位旁路（均已归属，不是未登记漏口）

1. `TryAdvancePhase`、`TryDrawForSeat`、`DrawCardsForS28B`、`TriggerNativeMiaojiBeforeTrick`、`DyingExclusive.TryHandleRescueAction`（谪仙摸三）、`HandEmptyFacts.Dispatch`、延时恢复摸牌直调或经 `DrawCardsForS28B` 调 `Zones.DrawCards`，绕过 `MoveCardsWithEquipment`。D04～D08 发布责任归物理提交点 `DrawCards`，上述调用方不重复声明唯一发布者。
2. `SkillInteraction.TryBeginSheshen`（`Source/HeroKillCore/Private/Skills/HeroKillSkillInteraction.cpp`）直调 `Zones.DrawCardsToSettlement`（`Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp`），经 `DrawPrefixInto` 以 `ReasonTag = Draw` 直调 `MoveCards` 将 `LostHp * 2` 张牌直接移入事件结算区，绕过 `MoveCardsWithEquipment`、不经过手牌、无旧空手通知。`DrawCardsToSettlement` 为 `D04～D08` 与 `M18` 结算区暂存的唯一发布者（不提前产生 `M11/M12`，分配后才形成获得）；`TryBeginSheshen` 仅负责 `S16` 交互发起，不重复标唯一发布者，也不是恢复发布者。
3. `EquipmentPlay.TryReplace` 直调 `Zones.MoveCards`，随后自行 `HandEmptyFacts::Collect/Dispatch`。功能上补了空手，但不是包装入口。
4. `DrawCards` 与 `DrawCardsToSettlement` 内部 `MoveCards` 均不走装备包装、不收集空手。
5. `FHeroKillCardZoneManager::DiscardCards`（`HeroKillCardZoneManager.cpp`）虽直调 `MoveCards`，但全库反搜仅由 S07 单元测试调用，属**非对局生产路径**；已纳入 01.05 符号级反搜边界核验。
6. `DamagePlay.TrySelfLossThenSkillDamage` 当前仅由 `HeroKillBattleTestAccessor::TrySelfLossThenSkillDamageForTest` 调用，属**仅夹具**路径，H11 正式技能接入留待后续步骤。
7. 开局 `MakePlayer` 直接写 `CurrentHp`/`bAlive` 与 `TryStart -> ShuffleDrawPile` 均属**初始化**，不应当局内伤害事实或 `D07` 弃堆回收重洗事实。
8. 测试访问器 `TrySetSeatHp` 等可摆体力与移牌，标为**仅夹具**。

## 查询与记录

距离、支付预检、有效花色、手牌上限、概率资格为只读。预算、挂起请求、漏斗入账、根操作起止为内部记录，禁止当玩法触发源。
