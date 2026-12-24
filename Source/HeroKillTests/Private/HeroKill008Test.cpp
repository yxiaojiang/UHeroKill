// 008 第一段隔离回归使用固定牌序与内核运行态，夹具随单局销毁。
#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK008
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	using FCards = TArray<TPair<FString, EHeroKillCardSuit>>;
	static const EHeroKillCardSuit S = EHeroKillCardSuit::Spade;
	static const EHeroKillCardSuit H = EHeroKillCardSuit::Heart;

	static FHKBattleFlowStartConfig Make(uint64 Id, int32 Seats, int32 Opening, const FCards& Cards)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0; Cfg.OpeningCardsPerSeat = Opening;
		Cfg.Deck.DeckId = TEXT("DECK_008"); Cfg.Deck.Name = TEXT("HK008"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (const auto& C : Cards)
		{
			FHeroKillDeckEntry E; E.CardId = C.Key; E.Suit = C.Value; FHeroKillCardRank::TryCreatePhysical(5, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
	static FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, bool bAccept)
	{
		FHKFlowDecisionSubmission R; R.BattleId = K.GetBattleId(); R.RequestSeq = K.GetOpenRequest().RequestSeq;
		R.ResponderSeat = K.GetOpenRequest().ResponderSeat; R.Kind = K.GetOpenFlowRequestKind(); R.bAccept = bAccept; return R;
	}
	static FHKFlowListenerSpec Listener(int32 Owner, EHKAtomicMoment M, EHKFlowListenerAction A, int32 Int, EHKEffectTargetRule Rule, const TCHAR* Id)
	{
		FHKFlowListenerSpec L; L.Registration.Category = EHKSourceCategory::Innate; L.Registration.OwnerSeat = Owner;
		L.Registration.SkillId = Id; L.Registration.HandlerId = FString(TEXT("EFF_")) + Id;
		L.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; L.Registration.EffectTargetRule = Rule;
		L.Registration.bMandatory = true; L.Registration.ListenMoment = M; L.Action = A; L.IntParam = Int; return L;
	}
	// 比较拒绝前后各区顺序、来源、限次、随机流、预算、请求和事件编号。
	static TArray<uint64> Snapshot(const FHKBattleFlowKernel& K)
	{
		auto Values = K.TestOnly_GetNextIds();
		const auto& Z = K.GetZones();
		auto AddCards = [&](const TArray<int32>& Cards)
		{
			Values.Add(Cards.Num());
			for (int32 Id : Cards) Values.Add(Id);
		};
		AddCards(Z.GetDrawPile());
		AddCards(Z.GetDiscardPile());
		AddCards(Z.GetSettlementPile());
		AddCards(Z.GetRemovedPile());
		Values.Add(Z.GetLastMoveSeq());
		for (const auto& Pair : Z.GetAllEntityCards()) Values.Add(Pair.Value.Location.SettlementEventId);
		for (int32 Seat = 0; Seat < Z.GetSeatCount(); ++Seat)
		{
			AddCards(Z.GetHandCards(Seat));
			AddCards(Z.GetJudgmentCards(Seat));
			AddCards(Z.GetAllEquipmentCards(Seat));
			Values.Add(K.FindPlayer(Seat)->CurrentHp);
			Values.Add(K.FindPlayer(Seat)->bAlive);
		}
		Values.Add(K.GetStrikesUsedThisTurn());
		Values.Add(K.GetRegistry().GetLifecycleLog().Num());
		for (const auto& Source : K.GetRegistry().GetAllInstances())
		{
			Values.Add(Source.SourceInstanceId);
			Values.Add(Source.SourceGeneration);
			Values.Add(Source.bActive);
			Values.Add(Source.UsedThisTurn);
			Values.Add(Source.UsedThisMatch);
		}
		for (const auto* Stream : {&K.GetRng().GetShuffleStream(), &K.GetRng().GetSkillStream(), &K.GetRng().GetAiStream()})
		{
			Values.Add(Stream->GetInternalState());
			Values.Add(Stream->GetRawDrawsConsumed());
		}
		const auto& Budget = K.GetBudget();
		Values.Add(Budget.ActiveRootEventId);
		Values.Add(Budget.MaxBudget);
		Values.Add(Budget.UsedCount);
		Values.Add(Budget.ReservedCount);
		const auto& R = K.GetOpenRequest();
		Values.Add(R.bOpen);
		Values.Add(R.RequestSeq);
		Values.Add(R.SourceEventId);
		Values.Add(R.ResponderSeat);
		Values.Add(static_cast<uint64>(K.GetOpenFlowRequestKind()));
		for (const auto& Option : R.Options) Values.Add(Option.OpaqueToken);
		Values.Add(K.GetFrameStackDepth());
		Values.Add(K.GetPublishedFacts().Num());
		return Values;
	}
}



IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Judge, "HeroKill.HK008.JudgmentReturn", HK008::Flags)
bool FHK008Judge::RunTest(const FString&)
{
	using namespace HK008;
	for (auto Moment : { EHKAtomicMoment::J03, EHKAtomicMoment::J07, EHKAtomicMoment::J08 })
	{
		const bool bCancel = Moment == EHKAtomicMoment::J03;
		for (int32 Mode = 0; Mode < 3; ++Mode)
		{
			FString Err;
			uint64 Event = 0;
			FCards Cards;
			for (int32 i = 0; i < 12; ++i) Cards.Add({TEXT("CARD_X"), S});
			auto Cfg = Make(6300 + Mode, 2, 1, Cards);
			if (bCancel)
			{
				auto& Profile = Cfg.SeatProfiles.Add(0);
				Profile.bHasBeforeJudgeCancel = true;
				Profile.bBeforeJudgeCancelRequiresCard = false;
			}
			if (Mode)
			{
				auto L = Listener(1, Moment, Mode == 1 ? EHKFlowListenerAction::SuspendConfirmOnly :
					EHKFlowListenerAction::DrawCards, 1, EHKEffectTargetRule::Self, TEXT("SK_JRET"));
				L.bAskConfirm = Mode == 1;
				L.Registration.bMandatory = Mode == 2;
				Cfg.Listeners.Add(L);
			}
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
			const int32 Thunder = K.GetZones().GetHandCards(0)[0];
			const int32 Flip = K.GetZones().GetDrawPile()[0];
			if (!TestTrue(TEXT("布置同名雷"), K.TryPlaceDelayedTrick(0, 0, Thunder, TEXT("CARD_LIGHTNING"), true, Err)
				&& K.TryPlaceDelayedTrick(0, 1, K.GetZones().GetHandCards(1)[0], TEXT("CARD_LIGHTNING"), true, Err))) return false;
			if (!TestTrue(TEXT("判定"), K.TryBeginDelayedJudgmentPhase(0, Event, Err))) return false;
			if (bCancel)
			{
				TestEqual(TEXT("翻前取消"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeBeforeCancel);
				TestTrue(TEXT("取消"), K.SubmitDecision(Reply(K, true), Err));
			}
			TestEqual(TEXT("监听确实挂起"), K.HasOpenRequest(), Mode == 1);
			if (Mode == 1)
			{
				TestEqual(TEXT("监听应答席"), K.GetOpenRequest().ResponderSeat, 1);
				TestTrue(TEXT("确认"), K.SubmitDecision(Reply(K, true), Err));
			}
			TestEqual(TEXT("监听次数"), K.CountFactsByMoment(Moment), 1);
			TestEqual(TEXT("自动摸牌"), K.GetZones().GetHandCards(1).Num(), Mode == 2 ? 1 : 0);
			TestEqual(TEXT("判定结果"), K.GetLastJudgmentOutcome(), bCancel ? EHKJudgmentOutcome::CancelledBeforeFlip : EHKJudgmentOutcome::Matched);
			TestEqual(TEXT("体力"), K.FindPlayer(0)->CurrentHp, bCancel ? 4 : 1);
			TestEqual(TEXT("雷留置"), K.GetZones().GetJudgmentCards(0).Contains(Thunder), bCancel);
			TestEqual(TEXT("雷弃置"), K.GetZones().GetDiscardPile().Contains(Thunder), !bCancel);
			TestEqual(TEXT("翻牌去向"), K.GetZones().GetDiscardPile().Contains(Flip), !bCancel);
			TestEqual(TEXT("结清"), K.GetFrameStackDepth(), 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Pass, "HeroKill.HK008.ThunderPass", HK008::Flags)
bool FHK008Pass::RunTest(const FString&)
{
	using namespace HK008;
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		FString Err;
		uint64 Event = 0;
		FCards Cards = {{TEXT("CARD_X"), S}, {TEXT("CARD_X"), S}, {TEXT("CARD_X"), S}};
		if (Mode == 0) Cards.Add({TEXT("CARD_J"), H});
		if (Mode == 1) Cards[1].Key = TEXT("CARD_NULLIFY");
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("三席开局"), K.TryStart(Make(6100 + Mode, 3, 1, Cards), Err))) return false;
		const int32 Thunder = K.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("放雷"), K.TryPlaceDelayedTrick(0, 0, Thunder, TEXT("CARD_LIGHTNING"), true, Err))) return false;
		if (!TestTrue(TEXT("开判"), K.TryBeginDelayedJudgmentPhase(0, Event, Err))) return false;
		if (Mode == 1)
		{
			TestEqual(TEXT("无懈"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
			auto R = Reply(K, true);
			R.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
			TestTrue(TEXT("抵消"), K.SubmitDecision(R, Err));
		}
		TestFalse(TEXT("结清"), K.HasOpenRequest());
		TestTrue(TEXT("离开原主"), K.GetZones().GetJudgmentCards(0).IsEmpty());
		TestTrue(TEXT("下家持雷"), K.GetZones().GetJudgmentCards(1).Contains(Thunder));
		TestEqual(TEXT("未受伤"), K.FindPlayer(0)->CurrentHp, 4);
		TestFalse(TEXT("同名禁重"), K.TryPlaceDelayedTrick(0, 1, K.GetZones().GetHandCards(2)[0], TEXT("CARD_LIGHTNING"), true, Err));
		TestTrue(TEXT("下家再判"), K.TryBeginDelayedJudgmentPhase(1, Event, Err));
		TestEqual(TEXT("判定次数"), K.CountFactsByMoment(EHKAtomicMoment::J07), Mode == 1 ? 1 : 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Pindian, "HeroKill.HK008.Pindian", HK008::Flags)
bool FHK008Pindian::RunTest(const FString&)
{
	using namespace HK008;
	for (int32 Mode = 0; Mode < 6; ++Mode)
	{
		FString Err;
		uint64 Event = 0;
		FHKBattleFlowKernel K;
		auto Cfg = Make(6030 + Mode, 3, 1, {{TEXT("CARD_X"),S},{TEXT("CARD_X"),H},{TEXT("CARD_X"),S},{TEXT("CARD_X"),S}});
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		if (Mode < 2)
		{
			TestTrue(TEXT("清空一方"), K.TestOnly_MoveCardDirect(K.GetZones().GetHandCards(Mode)[0], FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
		if (Mode == 2) TestTrue(TEXT("目标死亡"), K.TestOnly_SetSeatAliveTransition(1, false, Err));
		FHKSpecialInteractionInput In;
		In.ActorSeat = 0;
		In.TargetSeat = Mode == 3 ? 0 : Mode == 4 ? 3 : 1;
		if (Mode != 5)
		{
			const auto Before = Snapshot(K);
			TestFalse(TEXT("非法拼点"), K.TryBeginSpecialInteraction(In, Event, Err));
			TestTrue(TEXT("零写"), Snapshot(K) == Before && Event == 0);
			TestTrue(TEXT("继续回合"), K.TryEndPlay(0, Err));
			continue;
		}
		if (!TestTrue(TEXT("合法拼点"), K.TryBeginSpecialInteraction(In, Event, Err))) return false;
		for (int32 Seat : {0, 1})
		{
			TestEqual(TEXT("依次签问"), K.GetOpenRequest().ResponderSeat, Seat);
			auto R = Reply(K, true);
			R.ChosenEntityCardId = K.GetZones().GetHandCards(1 - Seat)[0];
			const auto Before = Snapshot(K);
			TestFalse(TEXT("拒绝他人牌"), K.SubmitDecision(R, Err));
			TestTrue(TEXT("原问可重试"), Snapshot(K) == Before);
			R.ChosenEntityCardId = K.GetZones().GetHandCards(Seat)[0];
			TestTrue(TEXT("暗选"), K.SubmitDecision(R, Err));
		}
		TestEqual(TEXT("同点"), K.GetLastPindianWinnerSeat(), INDEX_NONE);
		TestEqual(TEXT("两牌弃置"), K.GetZones().GetDiscardPile().Num(), 2);
	}
	return true;
}

#endif
