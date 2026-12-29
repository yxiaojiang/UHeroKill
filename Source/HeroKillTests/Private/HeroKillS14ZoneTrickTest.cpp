// 版权与工程归属：HeroKill
// 职责：Step 14 结算区被取底牌不误弃、锦囊无懈跳过与死目标跳过、摸弃移牌测试（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS14KernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 SeatCount = 3)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S14_NEW");
		Cfg.Deck.Name = TEXT("S14 新内核区域与锦囊牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		// 2席或3席均确保席0拿到杀与无中生有、席1拿到无懈
		const TCHAR* Ids[] = { TEXT("CARD_STRIKE"), TEXT("CARD_NULLIFY"), TEXT("CARD_OTHER"), TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_NULLIFY"), TEXT("CARD_STRIKE") };
		for (int32 i = 0; i < 12; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = Ids[i % UE_ARRAY_COUNT(Ids)];
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}

	static int32 FindHandCard(const FHKBattleFlowKernel& K, int32 Seat, const TCHAR* CardId)
	{
		for (int32 CId : K.GetZones().GetHandCards(Seat))
		{
			if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
			{
				if (C->CardId == CardId) return CId;
			}
		}
		return FHeroKillEntityCard::InvalidEntityCardId;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS14SettlementStolenTest, "HeroKill.S14.Settlement.StolenBaseCardNotDiscarded", HeroKillS14KernelTests::Flags)
bool FHeroKillS14SettlementStolenTest::RunTest(const FString& Parameters)
{
	{
		auto Config = HeroKillS14KernelTests::MakeConfig(14010, 2);
		Config.Deck.Entries[0].CardId = TEXT("CARD_DEMO_STEAL_ONE");
		Config.Deck.Entries[1].CardId = TEXT("CARD_WEAPON");
		Config.Deck.Entries[2].CardId = TEXT("CARD_DEMO_DISCARD_ONE");
		auto& Rule = Config.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"));
		Rule.CardId = TEXT("CARD_WEAPON");
		Rule.Slot = EHeroKillEquipmentSlot::Weapon;
		Rule.AttackRange = 2;
		Rule.bIsEquipment = true;
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("牌区局开局"), B.TryStart(Config, Error))) return false;
		const auto Hand = B.GetZones().GetHandCards(0);
		const auto Pile = B.GetZones().GetDrawPile();
		const auto Before = B.GetZones().GetLastMoveSeq();
		FHKCardMoveWriteInput Invalid;
		Invalid.ActorSeat = 0;
		Invalid.Reason = EHKCardMoveReason::DiscardEffect;
		Invalid.BatchRequest.Items.Add({Pile[0], FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeDiscardPile()});
		FHKCardMoveWriteResult Result;
		TestFalse(TEXT("拒绝直接弃摸牌堆"), B.TestOnly_CommitMoveBatch(MoveTemp(Invalid), Result, Error));
		TestEqual(TEXT("拒绝零移牌"), B.GetZones().GetLastMoveSeq(), Before);
		TestEqual(TEXT("保留牌堆"), B.GetZones().GetDrawPile(), Pile);
		TestEqual(TEXT("保留手牌"), B.GetZones().GetHandCards(0), Hand);
		TestTrue(TEXT("布场武器入槽"), B.TestOnly_MoveCardDirect(2, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Error));
		auto Pick = [&](int32 Id, const TCHAR* Key, EHeroKillCardZone Zone)
		{
			FHKTrickActionInput Trick;
			Trick.ActorSeat = 0;
			Trick.TargetSeats = {1};
			Trick.BackingCardIds = {Id};
			Trick.Kind = EHKTrickKind::NormalDiscardOrSteal;
			Trick.EffectiveCardId = Key;
			Trick.Amount = 1;
			uint64 Root = 0;
			if (!B.TryBeginTrick(Trick, Root, Error)) return false;
			while (B.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
				if (!B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error)) return false;
			const auto* Option = B.GetOpenRequest().Options.FindByPredicate([Zone](const auto& O){ return O.Zone == Zone; });
			if (!Option) return false;
			auto Choice = HKLoadoutParity::Reply(B, true);
			Choice.ChosenToken = Option->OpaqueToken;
			return B.SubmitDecision(Choice, Error) && !B.HasOpenRequest();
		};
		if (!TestTrue(TEXT("顺牵实体"), Pick(1, TEXT("CARD_DEMO_STEAL_ONE"), EHeroKillCardZone::Hand))) return false;
		TestTrue(TEXT("转移身份不变"), B.GetZones().GetHandCards(0).Contains(4) && !B.GetZones().GetHandCards(1).Contains(4));
		TestEqual(TEXT("实体转入手牌"), B.GetZones().FindEntityCard(4)->Location, FHeroKillCardLocation::MakeHand(0));
		if (!TestTrue(TEXT("过拆武器"), Pick(3, TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardZone::Equipment))) return false;
		TestTrue(TEXT("武器入弃堆"), B.GetZones().GetAllEquipmentCards(1).IsEmpty() && B.GetZones().GetDiscardPile().Contains(2));
		TestEqual(TEXT("转移与弃置均只记一次"), B.CountFactsByMoment(EHKAtomicMoment::M08), 1);
		TestEqual(TEXT("仅一次取得"), B.CountFactsByMoment(EHKAtomicMoment::M09), 1);
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Error));
	}
	FHKBattleFlowStartConfig Cfg = HeroKillS14KernelTests::MakeConfig(1401ULL, 2);
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
	// 席 1 受伤后取走结算区致伤底牌，攻击收尾时绝不误弃已取走之底牌
	FHKFlowListenerSpec Claim;
	Claim.Registration.Category = EHKSourceCategory::Innate; Claim.Registration.OwnerSeat = 1;
	Claim.Registration.SkillId = TEXT("SK_S14_CLAIM"); Claim.Registration.HandlerId = TEXT("EFF_CLAIM");
	Claim.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	Claim.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Claim.Registration.ListenMoment = EHKAtomicMoment::H09; Claim.Registration.bMandatory = true;
	Claim.Action = EHKFlowListenerAction::ClaimSettlementBaseCard;
	Cfg.Listeners.Add(Claim);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 StrikeId = HeroKillS14KernelTests::FindHandCard(K, 0, TEXT("CARD_STRIKE"));
	TestTrue(TEXT("席 0 持有杀"), StrikeId != FHeroKillEntityCard::InvalidEntityCardId);
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀命中并触发取底牌"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("致伤底牌留在席 1 手牌而非弃牌堆"), K.GetZones().GetHandCards(1).Contains(StrikeId));
	TestFalse(TEXT("底牌未被误弃入弃牌堆"), K.GetZones().GetDiscardPile().Contains(StrikeId));
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	Cfg.BattleId = 14011;
	Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
	FHKBattleFlowKernel Trick;
	if (!TestTrue(TEXT("锦囊取牌局"), Trick.TryStart(Cfg, Err))) return false;
	FHKTrickActionInput Action;
	Action.ActorSeat = 0;
	Action.Kind = EHKTrickKind::NormalDamage;
	Action.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
	Action.BackingCardIds = {1};
	Action.TargetSeats = {1};
	Action.Amount = 1;
	if (!TestTrue(TEXT("锦囊挂起"), Trick.TryBeginTrick(Action, Ev, Err) && Trick.HasOpenRequest())) return false;
	TestEqual(TEXT("原底牌入结算"), Trick.GetZones().GetSettlementCardsByEvent(Ev), Action.BackingCardIds);
	TestTrue(TEXT("M18 归属本锦囊事件"), Trick.GetPublishedFacts().ContainsByPredicate([Ev](const auto& F)
	{
		return F.Moment == EHKAtomicMoment::M18 && F.ToZone == EHeroKillCardZone::Settlement
			&& F.EventId == Ev && F.EntityCardIds.Contains(1);
	}));
	TestTrue(TEXT("全席放弃抵消"), HKLoadoutParity::DeclineAll(Trick, Err));
	TestTrue(TEXT("受伤者取得原牌"), Trick.GetZones().GetHandCards(1).Contains(1));
	TestFalse(TEXT("收尾不误弃"), Trick.GetZones().GetDiscardPile().Contains(1));
	TestTrue(TEXT("结算区已空"), Trick.GetZones().GetSettlementCardsByEvent(Ev).IsEmpty());
	TestTrue(TEXT("记录跳过默认弃置原因"), Trick.GetExecutionLog().Contains(
		FString::Printf(TEXT("SettlementSkipDiscard:Event=%llu:底牌已离结算区，跳过默认弃置"), Ev)));
	TestFalse(TEXT("未执行底牌默认弃置"), Trick.GetPublishedFacts().ContainsByPredicate([](const auto& F)
	{
		return F.ReasonTag == TEXT("SettlementFinish") && F.EntityCardIds.Contains(1);
	}));
	TestTrue(TEXT("锦囊守恒"), Trick.GetZones().VerifyConservation(Err));
	// 原例 36 对照：锦囊入结算区后、放弃抵消前底牌被子流程直接移走，收尾跳过默认弃置且归属清晰。
	{
		FHKBattleFlowStartConfig PreClaimCfg = HeroKillS14KernelTests::MakeConfig(14012ULL, 2);
		PreClaimCfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		FHKBattleFlowKernel PreClaim;
		if (!TestTrue(TEXT("抵消前移走局开局"), PreClaim.TryStart(PreClaimCfg, Err))) return false;
		uint64 Ev2 = 0ULL;
		FHKTrickActionInput Act2;
		Act2.ActorSeat = 0; Act2.Kind = EHKTrickKind::NormalDamage;
		Act2.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		Act2.BackingCardIds = {1}; Act2.TargetSeats = {1}; Act2.Amount = 1;
		if (!TestTrue(TEXT("抵消前锦囊挂起"), PreClaim.TryBeginTrick(Act2, Ev2, Err) && PreClaim.HasOpenRequest())) return false;
		TestEqual(TEXT("原底牌锁入结算区"), PreClaim.GetZones().GetSettlementCardsByEvent(Ev2), Act2.BackingCardIds);
		TestTrue(TEXT("夹具移走结算底牌至席 0 手牌"), PreClaim.TestOnly_MoveCardDirect(1, FHeroKillCardLocation::MakeHand(0), Err));
		TestTrue(TEXT("放弃抵消收尾"), HKLoadoutParity::DeclineAll(PreClaim, Err));
		TestTrue(TEXT("被移走底牌仍在席 0 手牌"), PreClaim.GetZones().GetHandCards(0).Contains(1));
		TestFalse(TEXT("收尾未误弃已移走底牌"), PreClaim.GetZones().GetDiscardPile().Contains(1));
		TestTrue(TEXT("本事件结算区清空"), PreClaim.GetZones().GetSettlementCardsByEvent(Ev2).IsEmpty());
		TestTrue(TEXT("抵消前移走同样记录跳过默认弃置"), PreClaim.GetExecutionLog().Contains(
			FString::Printf(TEXT("SettlementSkipDiscard:Event=%llu:底牌已离结算区，跳过默认弃置"), Ev2)));
		TestFalse(TEXT("未发布底牌 SettlementFinish"), PreClaim.GetPublishedFacts().ContainsByPredicate([](const auto& F)
		{
			return F.ReasonTag == TEXT("SettlementFinish") && F.EntityCardIds.Contains(1);
		}));
		TestTrue(TEXT("抵消前移走守恒"), PreClaim.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS14TrickNullifyTest, "HeroKill.S14.Trick.NullifySkipsAndDeadTargetSkipped", HeroKillS14KernelTests::Flags)
bool FHeroKillS14TrickNullifyTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS14KernelTests::MakeConfig(1402ULL, 3), Err))) return false;
	// 1. 无懈可击抵消普通摸牌锦囊
	const int32 Trick0 = HeroKillS14KernelTests::FindHandCard(K, 0, TEXT("CARD_DEMO_DRAW_TWO"));
	const int32 Nullify1 = HeroKillS14KernelTests::FindHandCard(K, 1, TEXT("CARD_NULLIFY"));
	FHKTrickActionInput TIn;
	TIn.ActorSeat = 0;
	TIn.Kind = EHKTrickKind::NormalDraw;
	TIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	TIn.BackingCardIds = { Trick0 };
	TIn.TargetSeats = { 0 };
	TIn.Amount = 2;
	const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起无中生有弹出无懈询问"), K.TryBeginTrick(TIn, Ev, Err));
	TestEqual(TEXT("进入无懈窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
	// 轮到席 1 时打出无懈可击抵消，其余席放弃
	bool bNullifiedSubmitted = false;
	while (K.HasOpenRequest())
	{
		if (!bNullifiedSubmitted && K.GetOpenRequest().ResponderSeat == 1 && Nullify1 != FHeroKillEntityCard::InvalidEntityCardId)
		{
			FHKFlowDecisionSubmission NullSub = HKLoadoutParity::Reply(K, true);
			const auto Pile = K.GetZones().GetDrawPile();
			const auto Before = K.GetZones().GetLastMoveSeq();
			const auto Seq = K.GetOpenRequest().RequestSeq;
			const auto Used = K.GetBudget().UsedCount;
			NullSub.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
			TestFalse(TEXT("错牌抵消拒绝"), K.SubmitDecision(NullSub, Err));
			TestEqual(TEXT("保留原请求"), K.GetOpenRequest().RequestSeq, Seq);
			TestEqual(TEXT("未移牌"), K.GetZones().GetLastMoveSeq(), Before);
			TestEqual(TEXT("摸牌堆未动"), K.GetZones().GetDrawPile(), Pile);
			TestEqual(TEXT("预算保持"), K.GetBudget().UsedCount, Used);
			NullSub.ChosenEntityCardId = Nullify1;
			TestTrue(TEXT("席 1 提交无懈"), K.SubmitDecision(NullSub, Err));
			bNullifiedSubmitted = true;
		}
		else
		{
			TestTrue(TEXT("其余放弃无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
	}
	TestTrue(TEXT("无懈生效抵消锦囊"), K.WasLastNullifyNegated());
	TestTrue(TEXT("锦囊与无懈均入弃堆"), K.GetZones().GetDiscardPile().Contains(Trick0)
		&& K.GetZones().GetDiscardPile().Contains(Nullify1));
	TestEqual(TEXT("仅一层抵消"), K.CountFactsByMoment(EHKAtomicMoment::N03), 1);
	TestEqual(TEXT("未摸牌"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
	TestTrue(TEXT("原手牌仍在"), K.GetZones().GetHandCards(0).Contains(1));
	TestTrue(TEXT("结清并守恒"), K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Err));
	TestEqual(TEXT("抵消后不摸牌（原手牌用掉锦囊少 1）"), K.GetZones().GetHandCards(0).Num(), Hand0Before - 1);

	// 2. 死亡目标不可指定
	TestTrue(TEXT("标记席 2 阵亡"), K.TestOnly_SetSeatAliveTransition(2, false, Err));
	FHKTrickActionInput DeadT;
	DeadT.ActorSeat = 0; DeadT.Kind = EHKTrickKind::NormalDamage; DeadT.EffectiveCardId = TEXT("CARD_TRICK_DMG");
	DeadT.BackingCardIds = { K.GetZones().GetDrawPile()[0] };
	DeadT.TargetSeats = { 2 };
	TestFalse(TEXT("死亡目标拒绝发起"), K.TryBeginTrick(DeadT, Ev, Err));
	for (int32 Seats : {2, 3, 4})
	{
		auto Config = HeroKillS14KernelTests::MakeConfig(14020 + Seats, Seats);
		Config.Deck.Entries[0].CardId = TEXT("CARD_SAVAGE");
		Config.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel Group;
		if (!TestTrue(TEXT("群攻局"), Group.TryStart(Config, Err))) return false;
		FHKTrickActionInput Attack;
		Attack.ActorSeat = 0;
		Attack.Kind = EHKTrickKind::GroupSavage;
		Attack.EffectiveCardId = TEXT("CARD_SAVAGE");
		Attack.BackingCardIds = {1};
		for (int32 Seat = 1; Seat < Seats; ++Seat) Attack.TargetSeats.Add(Seat);
		Attack.Amount = 1;
		const auto Pile = Group.GetZones().GetDrawPile();
		if (!TestTrue(TEXT("群攻进入首项"), Group.TryBeginTrick(Attack, Ev, Err) && Group.HasOpenRequest())) return false;
		if (Seats >= 3)
		{
			TestTrue(TEXT("挂起期间后项失效"), Group.TestOnly_SetSeatAliveTransition(2, false, Err));
		}
		TestTrue(TEXT("放弃抵消、防御及救援"), HKLoadoutParity::DeclineAll(Group, Err));
		TestFalse(TEXT("受伤席离场"), Group.FindPlayer(1)->bAlive);
		TestEqual(TEXT("只处理存活项"), Group.CountFactsByMoment(EHKAtomicMoment::H01), Seats == 4 ? 2 : 1);
		TestFalse(TEXT("无死亡席伤害"), Group.GetPublishedFacts().ContainsByPredicate([](const auto& F)
		{
			return F.Moment == EHKAtomicMoment::H01 && F.Participants.AffectedSeat == 2;
		}));
		TestEqual(TEXT("无额外摸牌"), Group.GetZones().GetDrawPile(), Pile);
		if (Seats == 4)
		{
			TestEqual(TEXT("后续存活项继续"), Group.FindPlayer(3)->CurrentHp, 3);
			TestEqual(TEXT("未终局"), Group.GetOutcome(), EHKBattleOutcome::InProgress);
			TestTrue(TEXT("非终局结算入弃堆"), Group.GetZones().GetDiscardPile().Contains(1));
			TestTrue(TEXT("记录后项失效"), Group.GetExecutionLog().Contains(TEXT("TrickSkippedDeadTarget:Seat=2")));
		}
		else
		{
			TestEqual(TEXT("胜负只写一次"), Group.CountFactsByMoment(EHKAtomicMoment::G07), 1);
			TestEqual(TEXT("我方获胜"), Group.GetOutcome(), EHKBattleOutcome::AllyWin);
			TestTrue(TEXT("终局保留底牌"), Group.GetZones().GetSettlementCardsByEvent(Ev).Contains(1));
			TestEqual(TEXT("终局中断伤后"), Group.CountFactsByMoment(EHKAtomicMoment::H07), 0);
		}
		TestTrue(TEXT("群攻守恒"), Group.GetZones().VerifyConservation(Err));
	}
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS14ZoneMoveTest, "HeroKill.S14.Zone.DrawDiscardAndTransfer", HeroKillS14KernelTests::Flags)
bool FHeroKillS14ZoneMoveTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS14KernelTests::MakeConfig(1403ULL, 2), Err))) return false;
	const int32 Total = K.GetZones().GetTotalEntityCardCount();
	const int32 C0 = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("转移牌从席 0 到席 1"), K.TestOnly_MoveCardDirect(C0, FHeroKillCardLocation::MakeHand(1), Err));
	TestTrue(TEXT("席 1 获得该牌"), K.GetZones().GetHandCards(1).Contains(C0));
	TestTrue(TEXT("弃置该牌"), K.TestOnly_MoveCardDirect(C0, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestTrue(TEXT("弃牌堆包含该牌"), K.GetZones().GetDiscardPile().Contains(C0));
	TestEqual(TEXT("全场实体牌总数守恒"), K.GetZones().GetTotalEntityCardCount(), Total);
	TestTrue(TEXT("区域守恒通过"), K.GetZones().VerifyConservation(Err));
	auto Config = HeroKillS14KernelTests::MakeConfig(14031, 2);
	Config.Deck.bAllowDiscardRecycle = false;
	Config.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DISCARD_ONE");
	Config.Deck.Entries.SetNum(5);
	Config.Deck.ExpectedTotalCount = 5;
	Config.bStartInPlayPhase = false;
	Config.BaseDrawPerTurn = 1;
	Config.FirstActiveSeat = 1;
	FHKBattleFlowKernel Draw;
	if (!TestTrue(TEXT("指定席摸牌局"), Draw.TryStart(Config, Err))) return false;
	const auto Hand = Draw.GetZones().GetHandCards(0);
	const auto Other = Draw.GetZones().GetHandCards(1);
	TestTrue(TEXT("席1进摸牌"), Draw.TryAdvancePhase(Err) && Draw.TryAdvancePhase(Err));
	TestEqual(TEXT("席1摸一张"), Draw.GetZones().GetHandCards(1).Num(), Other.Num() + 1);
	TestEqual(TEXT("席0牌序不变"), Draw.GetZones().GetHandCards(0), Hand);
	TestTrue(TEXT("空判定区"), Draw.GetZones().GetJudgmentCards(1).IsEmpty());
	FHKCardMoveWriteInput Invalid;
	Invalid.ActorSeat = 1;
	Invalid.Reason = EHKCardMoveReason::DiscardEffect;
	Invalid.BatchRequest.Items.Add({2, FHeroKillCardLocation::MakeJudgment(1), FHeroKillCardLocation::MakeDiscardPile()});
	FHKCardMoveWriteResult Result;
	const auto Before = Draw.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("空判定区不能弃牌"), Draw.TestOnly_CommitMoveBatch(MoveTemp(Invalid), Result, Err));
	TestEqual(TEXT("失败零移牌"), Draw.GetZones().GetLastMoveSeq(), Before);
	TestTrue(TEXT("弃牌堆准备一张"), Draw.TestOnly_MoveCardDirect(2, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestTrue(TEXT("交接至席0摸牌"), Draw.TryAdvancePhase(Err) && Draw.TryEndPlay(1, Err)
		&& Draw.TryAdvancePhase(Err) && Draw.TryAdvancePhase(Err) && Draw.TryAdvancePhase(Err) && Draw.TryAdvancePhase(Err));
	TestEqual(TEXT("禁回收缺牌不补"), Draw.GetZones().GetHandCards(0), Hand);
	TestEqual(TEXT("弃堆保持"), Draw.GetZones().GetDiscardPile(), TArray<int32>{2});
	TestEqual(TEXT("缺牌仅记一次"), Draw.CountFactsByMoment(EHKAtomicMoment::D08), 1);
	TestTrue(TEXT("摸牌守恒"), Draw.GetZones().VerifyConservation(Err));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
