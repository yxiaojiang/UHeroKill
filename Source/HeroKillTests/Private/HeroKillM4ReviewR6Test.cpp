// 版权与工程归属：HeroKill
// 职责：固化第 6 轮新增三条独立反例（GroupSubset/CostSubtreeOrder/MandatoryCost），并补齐局内数据驱动牌定义参数变动（#67/#68）与谋士真实出牌阶段主动技能（#109）回归。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，零修改 HeroKillBattle.h 与既有 174 项旧测试。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM4ReviewR6Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, const TArray<FString>& Cards, int32 Seats = 2, int32 Opening = 1, bool bStartPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.bStartInPlayPhase = bStartPlay;
		Cfg.Deck.DeckId = TEXT("DECK_M4_R6_COUNTEREXAMPLE");
		Cfg.Deck.Name = TEXT("M4 第6轮独立反例与有效断言牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FString& CardId : Cards)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = CardId;
			Entry.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
			Entry.Count = 1;
			Cfg.Deck.Entries.Add(Entry);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 Seat = 0; Seat < Seats; ++Seat)
		{
			FHKSeatStartConfig SeatConfig;
			SeatConfig.Seat = Seat;
			SeatConfig.Faction = (Seat == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			SeatConfig.bIsHuman = (Seat == 0);
			SeatConfig.MaxHp = 4;
			SeatConfig.InitialHp = 4;
			Cfg.Seats.Add(SeatConfig);
		}
		return Cfg;
	}
}

// 1. 固化第 6 轮独立反例 GroupSubset + 群攻全集/乱序拒绝/逆时针全目标与合法免疫正例
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR6GroupSubsetTest, "HeroKill.M4.ReviewR6.GroupSubset", HeroKillM4ReviewR6Tests::Flags)
bool FHeroKillM4ReviewR6GroupSubsetTest::RunTest(const FString& Parameters)
{
	FString Err;
	// A：完全按第 6 轮独立探针复现条件：3 席均存活，CARD_SAVAGE 仅报 TargetSeats={1} -> 写前零副作用拒绝，底牌留手
	{
		FHKBattleFlowKernel K;
		TestTrue(TEXT("GroupSubset 开局"), K.TryStart(HeroKillM4ReviewR6Tests::MakeConfig(99403ULL,
			{ TEXT("CARD_SAVAGE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"), TEXT("CARD_OTHER_4"), TEXT("CARD_OTHER_5") }, 3, 1), Err));
		const int32 SavageId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput SubIn;
		SubIn.ActorSeat = 0;
		SubIn.Kind = EHKTrickKind::GroupSavage;
		SubIn.EffectiveCardId = TEXT("CARD_SAVAGE");
		SubIn.BackingCardIds = { SavageId };
		SubIn.TargetSeats = { 1 };
		SubIn.Amount = 1;
		uint64 Ev = 0ULL;
		TestFalse(TEXT("普通烽火遗漏合法存活席 2 必须写前拒绝"), K.TryBeginTrick(SubIn, Ev, Err));
		TestTrue(TEXT("拒绝后烽火底牌仍在手"), K.GetZones().GetHandCards(0).Contains(SavageId));
		TestEqual(TEXT("拒绝后无残留帧"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("拒绝后零事实产出"), K.GetPublishedFacts().Num(), 0);

		// 乱序 {2, 1} 同样拒绝
		SubIn.TargetSeats = { 2, 1 };
		TestFalse(TEXT("普通烽火乱序目标 {2,1} 必须拒绝"), K.TryBeginTrick(SubIn, Ev, Err));
		TestTrue(TEXT("乱序拒绝后底牌仍在手"), K.GetZones().GetHandCards(0).Contains(SavageId));

		// 合法逆时针全集 {1, 2}（或空列表由规则自动生成全集）按序结算席 1 -> 席 2，两人均掉血至 3
		SubIn.TargetSeats = {};
		TestTrue(TEXT("空目标列表由规则自动派生逆时针全集 {1,2}"), K.TryBeginTrick(SubIn, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("先问席 1"), K.GetOpenRequest().ResponderSeat, 1);
		while (K.HasOpenRequest())
		{
			FHKFlowDecisionSubmission Pass;
			Pass.BattleId = 99403ULL;
			Pass.RequestSeq = K.GetOpenRequest().RequestSeq;
			Pass.ResponderSeat = K.GetOpenRequest().ResponderSeat;
			Pass.Kind = K.GetOpenFlowRequestKind();
			Pass.bAccept = false;
			TestTrue(TEXT("放弃群攻响应"), K.SubmitDecision(Pass, Err));
		}
		TestEqual(TEXT("席 1 体力 4 -> 3"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("席 2 体力 4 -> 3"), K.FindPlayer(2)->CurrentHp, 3);
	}

	// B：合法全集配合规则免疫（席 2 免疫锦囊）正确跳过席 2、仅席 1 受伤
	{
		FHKBattleFlowStartConfig ImmCfg = HeroKillM4ReviewR6Tests::MakeConfig(99404ULL,
			{ TEXT("CARD_SAVAGE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 3, 1);
		ImmCfg.SeatProfiles.FindOrAdd(2).bImmuneToTricks = true;
		FHKBattleFlowKernel KImm;
		TestTrue(TEXT("群攻免疫局开局"), KImm.TryStart(ImmCfg, Err));
		FHKTrickActionInput ImmIn;
		ImmIn.ActorSeat = 0; ImmIn.Kind = EHKTrickKind::GroupSavage; ImmIn.EffectiveCardId = TEXT("CARD_SAVAGE");
		ImmIn.BackingCardIds = { KImm.GetZones().GetHandCards(0)[0] }; ImmIn.TargetSeats = { 1, 2 }; ImmIn.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("全集带免疫席 2 受理"), KImm.TryBeginTrick(ImmIn, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(KImm);
		FHKFlowDecisionSubmission Pass1; Pass1.BattleId = 99404ULL; Pass1.RequestSeq = KImm.GetOpenRequest().RequestSeq; Pass1.ResponderSeat = 1; Pass1.Kind = KImm.GetOpenFlowRequestKind(); Pass1.bAccept = false;
		TestTrue(TEXT("席 1 放弃后直接收尾跳过免疫席 2"), KImm.SubmitDecision(Pass1, Err));
		TestEqual(TEXT("席 1 掉血至 3"), KImm.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("免疫席 2 保持满血 4"), KImm.FindPlayer(2)->CurrentHp, 4);
	}
	return true;
}

// 2. 固化第 6 轮独立反例 CostSubtreeOrder：付末手牌触发 M07 空手挂起期间手牌为 0，子树结清后才摸 2 张
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR6CostSubtreeOrderTest, "HeroKill.M4.ReviewR6.CostSubtreeOrder", HeroKillM4ReviewR6Tests::Flags)
bool FHeroKillM4ReviewR6CostSubtreeOrderTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR6Tests::MakeConfig(99401ULL,
		{ TEXT("CARD_OTHER_0"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 2, 1);

	FHKFlowListenerSpec CostDraw;
	CostDraw.Registration.Category = EHKSourceCategory::Innate;
	CostDraw.Registration.OwnerSeat = 0;
	CostDraw.Registration.SkillId = TEXT("COST_DRAW");
	CostDraw.Registration.HandlerId = TEXT("EFF_COST_DRAW");
	CostDraw.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	CostDraw.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	CostDraw.Registration.bMandatory = false;
	CostDraw.Registration.ListenMoment = EHKAtomicMoment::H12;
	CostDraw.Registration.LimitPerTurn = 1;
	CostDraw.Action = EHKFlowListenerAction::DrawCards;
	CostDraw.IntParam = 2;
	CostDraw.bAskConfirm = true;
	CostDraw.bRequireDiscardCost = true;
	CostDraw.Tag = TEXT("COST_DRAW");
	Cfg.Listeners.Add(CostDraw);

	FHKFlowListenerSpec WaitEmpty;
	WaitEmpty.Registration.Category = EHKSourceCategory::Innate;
	WaitEmpty.Registration.OwnerSeat = 0;
	WaitEmpty.Registration.SkillId = TEXT("WAIT_EMPTY");
	WaitEmpty.Registration.HandlerId = TEXT("EFF_WAIT_EMPTY");
	WaitEmpty.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
	WaitEmpty.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	WaitEmpty.Registration.bMandatory = false;
	WaitEmpty.Registration.ListenMoment = EHKAtomicMoment::M07;
	WaitEmpty.Action = EHKFlowListenerAction::SuspendConfirmOnly;
	WaitEmpty.bAskConfirm = true;
	WaitEmpty.Tag = TEXT("WAIT_EMPTY");
	Cfg.Listeners.Add(WaitEmpty);

	FHKBattleFlowKernel K;
	FString Err;
	TestTrue(TEXT("CostSubtreeOrder 开局"), K.TryStart(Cfg, Err));
	const int32 SoleCard = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("TryPayHp(0,1) 打开 COST_DRAW 确认"), K.TryPayHp(0, 1, TEXT("TriggerCostDraw"), Err));
	TestEqual(TEXT("挂起于 COST_DRAW"), K.GetOpenRequest().PromptKey, TEXT("COST_DRAW"));

	FHKFlowDecisionSubmission PaySub;
	PaySub.BattleId = 99401ULL;
	PaySub.RequestSeq = K.GetOpenRequest().RequestSeq;
	PaySub.ResponderSeat = 0;
	PaySub.Kind = EHKFlowRequestKind::WindowSkillConfirm;
	PaySub.bAccept = true;
	PaySub.ChosenEntityCardId = SoleCard;
	TestTrue(TEXT("提交唯一手牌作为费用"), K.SubmitDecision(PaySub, Err));

	// B74 铁律：进入 M07 空手挂起期间，本体摸 2 尚未执行，手牌必须为 0！
	TestEqual(TEXT("挂起于 WAIT_EMPTY 空手子窗"), K.GetOpenRequest().PromptKey, TEXT("WAIT_EMPTY"));
	TestEqual(TEXT("空手子窗未结清前席 0 手牌精确为 0"), K.GetZones().GetHandCards(0).Num(), 0);

	FHKFlowDecisionSubmission DoneEmpty;
	DoneEmpty.BattleId = 99401ULL;
	DoneEmpty.RequestSeq = K.GetOpenRequest().RequestSeq;
	DoneEmpty.ResponderSeat = 0;
	DoneEmpty.Kind = EHKFlowRequestKind::WindowSkillConfirm;
	DoneEmpty.bAccept = true;
	TestTrue(TEXT("结清空手子窗后恢复执行摸 2"), K.SubmitDecision(DoneEmpty, Err));
	TestEqual(TEXT("空手子树结清后席 0 手牌增至 2"), K.GetZones().GetHandCards(0).Num(), 2);
	TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
	return true;
}

// 3. 固化第 6 轮独立反例 MandatoryCost：带选牌费用的强制触发监听在受理前排除（零收益零计次，战斗继续）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR6MandatoryCostTest, "HeroKill.M4.ReviewR6.MandatoryCost", HeroKillM4ReviewR6Tests::Flags)
bool FHeroKillM4ReviewR6MandatoryCostTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR6Tests::MakeConfig(99402ULL,
		{ TEXT("CARD_OTHER_0"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 2, 1);

	FHKFlowListenerSpec BadMand;
	BadMand.Registration.Category = EHKSourceCategory::Innate;
	BadMand.Registration.OwnerSeat = 0;
	BadMand.Registration.SkillId = TEXT("SK_BAD_MANDATORY_COST");
	BadMand.Registration.HandlerId = TEXT("EFF_BAD_MAND");
	BadMand.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	BadMand.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	BadMand.Registration.bMandatory = true;
	BadMand.Registration.ListenMoment = EHKAtomicMoment::H12;
	BadMand.Registration.LimitPerTurn = 1;
	BadMand.Action = EHKFlowListenerAction::DrawCards;
	BadMand.IntParam = 2;
	BadMand.bRequireDiscardCost = true;
	BadMand.bAskConfirm = true;
	Cfg.Listeners.Add(BadMand);

	FHKBattleFlowKernel K;
	FString Err;
	TestTrue(TEXT("MandatoryCost 开局"), K.TryStart(Cfg, Err));
	TestTrue(TEXT("支付体力命令正常继续"), K.TryPayHp(0, 1, TEXT("PayWithBadMand"), Err));
	TestEqual(TEXT("支付体力正常扣 1 血"), K.FindPlayer(0)->CurrentHp, 3);
	TestEqual(TEXT("非法带费强制技零收益，席 0 手牌仍为 1"), K.GetZones().GetHandCards(0).Num(), 1);
	TestFalse(TEXT("无残留请求"), K.HasOpenRequest());
	uint64 BadSrcId = 0ULL;
	for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
	{
		if (Inst.Spec.SkillId == TEXT("SK_BAD_MANDATORY_COST")) BadSrcId = Inst.SourceInstanceId;
	}
	TestTrue(TEXT("找到来源实例"), BadSrcId > 0ULL);
	TestEqual(TEXT("非法带费强制技零计次"), K.GetRegistry().FindInstance(BadSrcId)->UsedThisTurn, 0);
	return true;
}

// 4. M4-R1-08（#67/#68）：局内牌定义参数变动真实派发（Damage 1->2、DrawCount 2->3、AttackRange 1->2、Heal 0非法/2/5截断）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR6DataDrivenParamsTest, "HeroKill.M4.ReviewR6.DataDrivenCardParams", HeroKillM4ReviewR6Tests::Flags)
bool FHeroKillM4ReviewR6DataDrivenParamsTest::RunTest(const FString& Parameters)
{
	FString Err;
	// A. Damage 1 -> 2
	auto RunStrikeDamage = [&](int32 DmgVal) -> int32
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR6Tests::MakeConfig(99410ULL + DmgVal,
			{ TEXT("CARD_DEMO_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 2, 1);
		FHKCardEffectParamOverride Ov; Ov.Damage = DmgVal;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_STRIKE"), Ov);
		FHKBattleFlowKernel K;
		if (!K.TryStart(Cfg, Err)) return -1;
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.EffectiveCardId = TEXT("CARD_DEMO_STRIKE"); SIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!K.TryBeginStrike(SIn, Ev, Err)) return -1;
		FHKFlowDecisionSubmission Pass; Pass.BattleId = 99410ULL + DmgVal; Pass.RequestSeq = K.GetOpenRequest().RequestSeq; Pass.ResponderSeat = 1; Pass.Kind = EHKFlowRequestKind::StrikeDodge; Pass.bAccept = false;
		if (!K.SubmitDecision(Pass, Err)) return -1;
		return K.FindPlayer(1)->CurrentHp;
	};
	TestEqual(TEXT("局内 Damage=1 目标血量 4->3"), RunStrikeDamage(1), 3);
	TestEqual(TEXT("局内 Damage=2 目标血量 4->2"), RunStrikeDamage(2), 2);

	// B. DrawCount 2 -> 3（同时校验自报旧值 2 被拒、与新定义 3 一致才放行并实摸 3 张）
	auto RunDrawCount = [&](int32 DefCount, int32 ClaimCount, bool bExpectOk) -> int32
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR6Tests::MakeConfig(99420ULL + DefCount * 10 + ClaimCount,
			{ TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"), TEXT("CARD_OTHER_4"), TEXT("CARD_OTHER_5") }, 2, 1);
		FHKCardEffectParamOverride Ov; Ov.DrawCount = DefCount;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_DRAW_TWO"), Ov);
		FHKBattleFlowKernel K;
		if (!K.TryStart(Cfg, Err)) return -1;
		FHKTrickActionInput DIn; DIn.ActorSeat = 0; DIn.Kind = EHKTrickKind::NormalDraw; DIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		DIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; DIn.TargetSeats = { 0 }; DIn.Amount = ClaimCount;
		uint64 Ev = 0ULL;
		const bool bOk = K.TryBeginTrick(DIn, Ev, Err);
		if (bOk) HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("DrawCount 受理结果符合局内定义"), bOk, bExpectOk);
		return K.GetZones().GetHandCards(0).Num();
	};
	TestEqual(TEXT("局内 DrawCount=2 实摸 2 张"), RunDrawCount(2, 2, true), 2);
	TestEqual(TEXT("局内 DrawCount=3 但自报 2 被拒留手 1 张"), RunDrawCount(3, 2, false), 1);
	TestEqual(TEXT("局内 DrawCount=3 按定义实摸 3 张"), RunDrawCount(3, 3, true), 3);

	// C. AttackRange 1 -> 2（防守方装备 +1 防御马使距离升至 2，跨命中边界）
	auto CanStrikeRange = [&](int32 WepRange) -> bool
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR6Tests::MakeConfig(99430ULL + WepRange,
			{ TEXT("CARD_DEMO_STRIKE"), TEXT("CARD_HORSE_PLUS"), TEXT("CARD_W1"), TEXT("CARD_OTHER_1") }, 2, 2);
		FHKCardEquipRuleInfo Horse; Horse.Slot = EHeroKillEquipmentSlot::DefensiveHorse; Horse.DefensiveDistanceDelta = 1; Horse.bIsEquipment = true;
		FHKCardEquipRuleInfo Wep; Wep.Slot = EHeroKillEquipmentSlot::Weapon; Wep.AttackRange = WepRange; Wep.bIsEquipment = true;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_HORSE_PLUS"), Horse);
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_W1"), Wep);
		FHKBattleFlowKernel K;
		if (!K.TryStart(Cfg, Err)) return false;
		const int32 StrikeId = K.GetZones().GetHandCards(0)[0];
		const int32 WepId = K.GetZones().GetHandCards(0)[1];
		const int32 HorseId = K.GetZones().GetHandCards(1)[0];
		K.TestOnly_MoveCardDirect(WepId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err);
		K.TestOnly_MoveCardDirect(HorseId, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Err);
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.EffectiveCardId = TEXT("CARD_DEMO_STRIKE"); SIn.BackingCardIds = { StrikeId }; SIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		return K.TryBeginStrike(SIn, Ev, Err);
	};
	TestFalse(TEXT("射程 1 对 +1 防御马目标（距离 2）拒绝"), CanStrikeRange(1));
	TestTrue(TEXT("射程 2 对 +1 防御马目标（距离 2）放行"), CanStrikeRange(2));

	// D. #68 药牌 Heal 局内定义：Heal=0 非法拒绝留原请求；Heal=2 一次从 -1 救回至 1；Heal=5 截断至 MaxHp=4
	auto RunPeachHeal = [&](int32 HealDef, int32 StartHp, int32 DmgAmt, bool bExpectAccept, int32 ExpectFinalHp)
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR6Tests::MakeConfig(99440ULL + HealDef,
			{ TEXT("CARD_DEMO_PEACH"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 2, 1);
		FHKCardEffectParamOverride Ov; Ov.Heal = HealDef;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH"), Ov);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("药牌定义局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("设席 0 初始血"), K.TestOnly_SetSeatHp(0, StartHp, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = DmgAmt;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("致濒死打开求药"), K.TryBeginDamage(Dmg, Ev, Err));
		const uint64 OrigSeq = K.GetOpenRequest().RequestSeq;
		const int32 PeachId = K.GetZones().GetHandCards(0)[0];
		FHKFlowDecisionSubmission Rescue; Rescue.BattleId = 99440ULL + HealDef; Rescue.RequestSeq = OrigSeq; Rescue.ResponderSeat = 0; Rescue.Kind = EHKFlowRequestKind::DyingRescue; Rescue.bAccept = true; Rescue.ChosenEntityCardId = PeachId;
		TestEqual(TEXT("药牌提交结果符合 Heal 定义"), K.SubmitDecision(Rescue, Err), bExpectAccept);
		if (!bExpectAccept)
		{
			TestTrue(TEXT("Heal=0 拒绝后保持原求药请求与药牌在手"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == OrigSeq && K.GetZones().GetHandCards(0).Contains(PeachId));
		}
		TestEqual(TEXT("最终体力符合 Heal 定义与上限截断"), K.FindPlayer(0)->CurrentHp, ExpectFinalHp);
	};
	RunPeachHeal(0, 1, 1, false, 0);
	RunPeachHeal(2, 1, 2, true, 1);
	RunPeachHeal(5, 1, 1, true, 4);
	return true;
}

// 5. M4-R1-08（#109）：谋士真实出牌阶段主动技能（无扣血夹具、非法目标零损耗、弃一摸二、末手空手子树序、同回合限次与回合末重置）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR6StrategistActiveTest, "HeroKill.M4.ReviewR6.StrategistActiveSkill", HeroKillM4ReviewR6Tests::Flags)
bool FHeroKillM4ReviewR6StrategistActiveTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR6Tests::MakeConfig(99450ULL,
		{ TEXT("CARD_OTHER_0"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"),
		  TEXT("CARD_DRAW_1"), TEXT("CARD_DRAW_2"), TEXT("CARD_DRAW_3"), TEXT("CARD_DRAW_4") }, 2, 2);
	Cfg.BaseDrawPerTurn = 0;
	FHKActiveSkillSpec OnceDraw;
	OnceDraw.SkillId = TEXT("SKILL_DEMO_ONCE_DRAW");
	OnceDraw.OwnerSeat = 0;
	OnceDraw.LimitPerTurn = 1;
	OnceDraw.CostDiscardCount = 1;
	OnceDraw.DrawCount = 2;
	OnceDraw.bSelfTargetOnly = true;
	Cfg.ActiveSkills.Add(OnceDraw);

	FHKBattleFlowKernel K;
	FString Err;
	TestTrue(TEXT("谋士主动技开局"), K.TryStart(Cfg, Err));
	const int32 Cost1 = K.GetZones().GetHandCards(0)[0];
	const int32 Cost2 = K.GetZones().GetHandCards(0)[1];
	uint64 ActiveSrcId = 0ULL;
	for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
	{
		if (Inst.Spec.SkillId == TEXT("SKILL_DEMO_ONCE_DRAW")) ActiveSrcId = Inst.SourceInstanceId;
	}
	TestTrue(TEXT("谋士蓄势来源已注册"), ActiveSrcId > 0ULL);

	// 1. 非法目标（指定敌方席 1）零损耗拒绝，体力保持 4（全程零扣血夹具）
	TestFalse(TEXT("蓄势不能以他人为目标"), K.TryActivateActiveSkill(0, TEXT("SKILL_DEMO_ONCE_DRAW"), { Cost1 }, 1, Err));
	TestEqual(TEXT("拒绝后费用牌仍在手"), K.GetZones().FindEntityCard(Cost1)->Location.Zone, EHeroKillCardZone::Hand);
	TestEqual(TEXT("拒绝后回合计次仍为 0"), K.GetRegistry().FindInstance(ActiveSrcId)->UsedThisTurn, 0);

	// 2. 合法主动发动：弃 1 摸 2，席 0 满血 4 无任何扣血
	TestTrue(TEXT("出牌阶段主动发动蓄势弃一摸二"), K.TryActivateActiveSkill(0, TEXT("SKILL_DEMO_ONCE_DRAW"), { Cost1 }, 0, Err));
	TestEqual(TEXT("费用牌进入弃牌堆"), K.GetZones().FindEntityCard(Cost1)->Location.Zone, EHeroKillCardZone::DiscardPile);
	TestEqual(TEXT("弃 1 摸 2 后手牌为 3"), K.GetZones().GetHandCards(0).Num(), 3);
	TestEqual(TEXT("席 0 体力保持满血 4"), K.FindPlayer(0)->CurrentHp, 4);
	TestEqual(TEXT("回合计次为 1"), K.GetRegistry().FindInstance(ActiveSrcId)->UsedThisTurn, 1);

	// 3. 同回合第二次主动发动拒绝且费用留手
	TestFalse(TEXT("同回合第二次蓄势拒绝"), K.TryActivateActiveSkill(0, TEXT("SKILL_DEMO_ONCE_DRAW"), { Cost2 }, 0, Err));
	TestEqual(TEXT("第二次拒绝时费用牌未移动"), K.GetZones().FindEntityCard(Cost2)->Location.Zone, EHeroKillCardZone::Hand);

	// 4. 结束回合触发重置：UsedThisTurn 归零，UsedThisMatch 保留为 1
	TestTrue(TEXT("结束出牌"), K.TryEndPlay(0, Err));
	TestTrue(TEXT("过弃牌"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("过结束触发回合重置"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("回合末回合计次归零"), K.GetRegistry().FindInstance(ActiveSrcId)->UsedThisTurn, 0);
	TestEqual(TEXT("整局计次保留为 1"), K.GetRegistry().FindInstance(ActiveSrcId)->UsedThisMatch, 1);
	return true;
}

#endif
