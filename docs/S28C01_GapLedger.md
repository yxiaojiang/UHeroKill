# Step 28C-01 事实发布责任与差异台账

本台账记录批准基线相对 164 项目录的接通状态。夹具不算正式覆盖。未审 Step 29 正式牌与装备只作对账参考，不进入本步候选。

## 发布责任

同一语义只允许一个生产发布点；调用入口与物理提交/逻辑完成的层次可以不同，但同一语义不得双重标成唯一发布者。当前物理移牌以 `MoveCards` 为提交点，空手旧通知以 `HandEmptyFacts` 为专门分派。28C-06 起改为整批提交后统一投影，旧空手直调必须迁走或证明互斥。

摸牌与洗牌发布责任边界：
- `FHeroKillCardZoneManager::DrawCards` 为普通入手摸牌的唯一发布提交点（`D04/D05/D06/D08`，先真实移牌再按需投影 `M11/M12`）；`TryAdvancePhase`、`TryDrawForSeat`、`DrawCardsForS28B`、`TriggerNativeMiaojiBeforeTrick`、`TryHandleRescueAction`（谪仙摸三）与延时恢复均为委托调用方，不重复声明唯一发布者。
- `FHeroKillCardZoneManager::DrawCardsToSettlement`（`HeroKillDrawRecycle.cpp`）为结算区摸牌的唯一发布提交点（经 `DrawPrefixInto` 以 `ReasonTag = Draw` 直调 `MoveCards` 入结算区，绕过 `MoveCardsWithEquipment`、不入手牌、无旧空手通知；发布 `D04/D05/D06/D08` 与 `M18` 结算区暂存，**不提前产生 `M11/M12`**，待分配给接收者后才形成获得）。调用方 `TryBeginSheshen` 仅负责 `S16` 交互发起，不重复声明 `D05/M18` 唯一发布责任。
- `D07`（弃堆回收重洗完成）仅归弃牌堆回收重洗路径（`DrawRecycle.DrawCards`、`DrawRecycle.DrawCardsToSettlement`、`Judgment.TryFlip` 及恢复态 `Judgment.ResumeInteractiveJudgment`）；开局 `Battle.TryStart -> ShuffleDrawPile` 属初始化，**不产生 `D07`**。
- `DiscardCards` 仅由 S07 单测调用，非对局生产路径。

生命、濒死与死亡发布责任边界：
- 普通伤害（`DamagePlay.Apply`，负责 `H06～H09/L01` 唯一投影；旧通知 `TryDispatchPostDamage` 不作第二唯一发布者）、体力支付（`SkillExecutor.TryCommitActiveSkill`）、标准回复提交点 `EventStack.ApplyRecoverHp`（`H15` 唯一发布点，生产调用方为普通用药 `CardPlayDispatcher -> Vitality.TryUseRecoverCard`、技能回血 `SkillEffects.ExecuteSingleEffect`、转换药 `VirtualCardConvert.TryCommitConversion`；`Vitality.TryRecover` 当前仅由 `BattleTestAccessor` 调用，标为**仅夹具**）、普通求药恢复（`DamagePlay.ContinueAfterResponse`，恢复态，可仍 `<=0` 或脱险）、谪仙恢复（`DyingExclusive.TryHandleRescueAction`，恢复态，弃牌+回血+`DrawCardsForS28B` 摸三，属濒死回复而非 `L12` 死转活）、诀别/鸩杀标死（`ContinueFarewell` / `TryHandleRescueAction`，恢复态，标死后转 `AdvanceOrFinalizeDyingRound` 防止重复死亡确认）、普通死亡确认与终局（团队模式 B83 在 `AdvanceOrFinalizeDyingRound` 先标死判终局停清区，演示模式在 `TrySettleDeathOutcome` 写终局，两条分支互斥）已全部在冻结写点表按符号分列。
- 物理整批移牌 `M02` 唯一归 `W-MOVE`（`CardZoneManager.MoveCards`），包装入口 `W-MOVE-EQ`（`MoveCardsWithEquipment`）仅负责 `M06/M13`；开局发牌 `G02/G03` 唯一归 `W-DEAL`（`DealOpeningHands`），`W-START`（`TryStart`）仅负责 `G01/G04`。
- 来源撤销区分对局期离装 `UnregisterEquipment`（`S02-Equip`）与装配期主印槽替换/卸下 `TrySetSealSlot -> TryRemoveContributor`（`S02-Seal`），二者生命周期互斥。`TryDisable`/`TryEnable` 与 `DamagePlay.TrySelfLossThenSkillDamage` 当前全库仅测试模块调用，均标为**仅夹具**，保留 `S03` 与 `H11` 缺正式生产接入的真实边界。

恢复路径（`ResumeTopFrame`、`ContinueAfterResponse`、`TryHandleRescueAction`、`ContinueFarewell`、`ResumeInteractiveJudgment`、`ResumeTurnPhaseWindow`）不得成为第二发布者。

## 差异

| 编号 | 现状 | 缺口 | 首次验证 | 正式复验 |
| --- | --- | --- | --- | --- |
| G01～G08 | 开局、轮次、终局已有流程，无原子时刻发布 | 缺类型化事实与全场窗口 | 28C-07 / 05 | 29A |
| T01～T14 | 六阶段、跳过、B132、弃牌上限已有 | 阶段前后窗口未统一 | 28C-07 | 29D 起 |
| D01～D08 | 摸牌（入手 `DrawCards` 与舍身入结算区 `DrawCardsToSettlement`）、回收、阶段窗口已有 | 替代/修正及双摸牌入口尚未按目录统一发布；`DrawCardsToSettlement` 绕过装备包装、不入手牌，须与普通入手摸牌分列 | 28C-07 | 32B/32D/32I |
| M01～M19 | 唯一移牌、空手、装备替换、舍身结算区摸牌暂存已有 | 按张/按批/失去/获得及 `DrawCardsToSettlement` 入结算区 M18 暂存未统一投影 | 28C-06 | 29C 起 |
| C01～C15 | 出牌、响应、转化、主动记录已有 | 使用/打出/费用未分事实 | 28C-06 | 29F |
| A01～A19 | 多目标、转移、闪避、命中已有 | 全场攻防窗口未统一 | 28C-08 | 29H 起 |
| H01～H17 | 扣血、转移、支付、普通/求药/谪仙回复、伤后旧通知已有；`TrySelfLossThenSkillDamage` 仅夹具 | H10 旁观、H11 正式技能接入、H13 点序未单列 | 28C-09 | 31D/32G/32I |
| L01～L11 | 求药、诀别、鸩杀、谪仙（濒死回复非 L12）、普通死亡确认/终局、清区已有 | 目录化生死窗口及团队/演示终局序未统一发布 | 28C-09 | 32H/32I |
| L12 | 无正式复活入口 | 仅夹具 | 28C-09 | 28C-12 |
| J01～J11 | 判定与延时已有，含可挂起路径 | 翻前/改判/去向未统一发布 | 28C-10 | 29D |
| N01～N15 | 无懈、决斗、借刀、五谷已有演示路径 | 正式锦囊留给 29 | 28C-10 | 29B～29G |
| S01～S17 | 注册、限次、封锁、拼点、攻心、舍身已有 | 全场来源与机会键未统一 | 28C-03/04/10 | 31/32 |
| P01～P04 | 概率管线与漏斗已有 | 按目录单位消费未统一 | 28C-11 | 30F |
| Q01～Q05 | 事件栈、预算、挂起已有 | 唯一循环留给 05 | 28C-05 | 28C-12 |

## 夹具

- 复活 L12
- 承接（取得仍在弃牌堆的弃牌）
- 获牌回血

以上只用于 28C-12 轨迹，不进入 39 英雄、60 技能或 30 牌定义。

## 旧 30 行

005 原页 `28C-01`～`28C-30` 全部保留。主责见 `PlanDocs/HK-CORE-006/TRACE.md`，最终由 `12.12` 复验。旧 `28C-01` 是用牌三案，不是本步 Step 28C-01。
