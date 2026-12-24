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
		AddInfo(FString::Printf(TEXT("Mode=%d"), Mode));
		FString Err;
		uint64 Event = 0;
		FCards Cards = {{TEXT("CARD_X"), S}, {TEXT("CARD_X"), S}, {TEXT("CARD_X"), S}};
		if (Mode != 2) Cards.Add({TEXT("CARD_J"), H});
		if (Mode == 1) Cards[1] = {TEXT("CARD_NULLIFY"), H};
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
		TestEqual(TEXT("下家再判类型"), K.GetLastJudgmentOutcome(), Mode == 2 ? EHKJudgmentOutcome::NoCardB112 : EHKJudgmentOutcome::Unmatched);
		TestTrue(TEXT("继续传给第三席"), K.GetZones().GetJudgmentCards(2).Contains(Thunder));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Pindian, "HeroKill.HK008.Pindian", HK008::Flags)
bool FHK008Pindian::RunTest(const FString&)
{
	using namespace HK008;
	for (int32 Mode = 0; Mode < 6; ++Mode)
	{
		AddInfo(FString::Printf(TEXT("Mode=%d"), Mode));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Skip, "HeroKill.HK008.Skip", HK008::Flags)
bool FHK008Skip::RunTest(const FString&)
{
	using namespace HK008;
	using Phase = EHeroKillTurnPhase;
	using M = EHKAtomicMoment;
	for (int32 Mode = 0; Mode < 8; ++Mode)
	{
		AddInfo(FString::Printf(TEXT("Mode=%d"), Mode));
		FString Err;
		FCards Cards;
		for (int32 i = 0; i < 24; ++i) Cards.Add({TEXT("CARD_X"), S});
		auto Cfg = Make(6500 + Mode, 2, 6, Cards);
		auto L = Listener(0, M::T07, EHKFlowListenerAction::SuspendConfirmOnly, 1, EHKEffectTargetRule::Self, TEXT("SK_SKIP"));
		L.bAskConfirm = true;
		L.Registration.bMandatory = false;
		Cfg.Listeners.Add(L);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Seat = Mode == 4 || Mode == 5 ? 0 : 1;
		if (Mode == 7)
		{
			FHKFlowTurnStatus Status;
			Status.OwnerSeat = 1;
			Status.StatusId = TEXT("SK_EXPIRE");
			TestTrue(TEXT("回合到期"), K.TryAddTurnStatus(Status, Err));
		}
		const int32 First = Mode < 6 ? Mode : 0;
		const int32 Last = Mode < 6 ? Mode : 5;
		for (int32 Index = First; Index <= Last; ++Index)
		{
			TestTrue(TEXT("预约跳过"), K.ScheduleSkipPhase(Seat, static_cast<Phase>(Index + 1), Err));
		}
		TestTrue(TEXT("结束出牌"), K.TryEndPlay(0, Err));
		if (Seat == 1 || Mode == 5)
		{
			TestTrue(TEXT("弃牌"), K.TryDiscardForTurn(0, {K.GetZones().GetHandCards(0)[0], K.GetZones().GetHandCards(0)[1]}, Err));
		}
		int32 Asks = 0;
		for (int32 Step = 0; Step < 12 && Asks < Last - First + 1; ++Step)
		{
			if (K.HasOpenRequest())
			{
				++Asks;
				TestTrue(TEXT("挂起确认"), K.SubmitDecision(Reply(K, true), Err));
			}
			else if (K.GetPhase() == Phase::Play)
			{
				TestTrue(TEXT("结束出牌"), K.TryEndPlay(Seat, Err));
			}
			else
			{
				TestTrue(TEXT("推进"), K.TryAdvancePhase(Err));
			}
		}
		TestEqual(TEXT("跳过次数"), Asks, Last - First + 1);
		TestEqual(TEXT("T07"), K.CountFactsByMoment(M::T07), Asks);
		const auto& Facts = K.GetPublishedFacts();
		for (int32 i = 0; i < Facts.Num(); ++i)
		{
			const auto& Fact = Facts[i];
			if (Fact.Moment != M::T07) continue;
			TestFalse(TEXT("原因"), Fact.ReasonTag.IsEmpty());
			for (int32 j = i + 1; j < Facts.Num(); ++j)
			{
				const auto Next = Facts[j].Moment;
				if (Next == M::T03 || Next == M::T08) break;
				TestFalse(TEXT("跳过不进阶段"), Next == M::T04 || Next == M::T05 || Next == M::T06 || Next == M::T13 || Next == M::D01);
			}
		}
		if (Last == 5) TestEqual(TEXT("轮转"), K.GetTurnOwnerSeat(), 1 - Seat);
		else TestEqual(TEXT("下一阶段"), K.GetPhase(), static_cast<Phase>(Last + 2));
		if (Mode == 7)
		{
			TestTrue(TEXT("状态到期"), K.GetActiveTurnStatuses().IsEmpty());
			TestEqual(TEXT("仅清一次"), K.CountFactsByMoment(M::S05), 1);
			TestEqual(TEXT("过点一次"), K.FindPlayer(1)->CompletedTurnCount, 1);
		}
		if (Mode == 4 || Mode == 2) TestEqual(TEXT("手牌不变"), K.GetZones().GetHandCards(Seat).Num(), 6);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Strike, "HeroKill.HK008.TargetItems", HK008::Flags)
bool FHK008Strike::RunTest(const FString&)
{
	using namespace HK008;
	for (int32 Mode = 0; Mode < 4; ++Mode)
	{
		AddInfo(FString::Printf(TEXT("Mode=%d"), Mode));
		FString Err;
		uint64 Event = 0;
		FCards Cards = {{TEXT("CARD_STRIKE"),S}};
		for (int32 i = 0; i < 9; ++i) Cards.Add({TEXT("CARD_X"), S});
		auto Cfg = Make(6010 + Mode, 3, 2, Cards);
		Cfg.SeatProfiles.Add(0).MaxStrikeTargets = 2;
		if (Mode == 2)
		{
			Cfg.Seats[1].InitialHp = 1;
			Cfg.Listeners.Add(Listener(0, EHKAtomicMoment::A07, EHKFlowListenerAction::DealSkillDamage, 1, EHKEffectTargetRule::FactAffected, TEXT("SK_A07HIT")));
		}
		if (Mode == 3)
		{
			auto& Profile = Cfg.SeatProfiles.Add(2);
			Profile.bHasMenShenTakeover = true;
			Profile.MenShenProtectedSeat = 1;
		}
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In;
		In.AttackerSeat = 0;
		In.TargetSeats = {1, 2};
		In.BackingCardIds = {K.GetZones().GetHandCards(0)[0]};
		In.bForceHitByCard = true;
		In.bEnablePreventReplace = Mode < 2;
		if (!TestTrue(TEXT("双目标"), K.TryBeginStrike(In, Event, Err))) return false;
		int32 Asked = 0;
		for (int32 Step = 0; K.HasOpenRequest() && Step < 20; ++Step)
		{
			auto R = Reply(K, false);
			if (R.Kind == EHKFlowRequestKind::DamagePreventConfirm) R.bAccept = ++Asked == 1 && Mode == 0;
			if (R.Kind == EHKFlowRequestKind::SequentialDiscardSelect)
			{
				R.bAccept = true;
				R.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
			}
			if (Mode == 3) R.bAccept = true;
			if (!TestTrue(TEXT("应答"), K.SubmitDecision(R, Err))) return false;
		}
		TestEqual(TEXT("逐项询问"), Asked, Mode < 2 ? 2 : 0);
		TestEqual(TEXT("一次支付"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
		TestEqual(TEXT("二次命中"), K.CountFactsByMoment(EHKAtomicMoment::A07), Mode == 0 ? 1 : 2);
		TestEqual(TEXT("第二项体力"), K.FindPlayer(2)->CurrentHp, Mode >= 2 ? 2 : 3);
		TSet<uint64> HitItems;
		for (const auto& Fact : K.GetPublishedFacts())
		{
			if (Fact.Moment == EHKAtomicMoment::A07) HitItems.Add(Fact.Participants.TargetItemId);
		}
		TestEqual(TEXT("命中目标项独立"), HitItems.Num(), Mode == 0 ? 1 : 2);
		TestEqual(TEXT("首项存活"), K.FindPlayer(1)->bAlive, Mode != 2);
		TestEqual(TEXT("首项体力"), K.FindPlayer(1)->CurrentHp, Mode == 2 ? 0 : Mode == 1 ? 3 : 4);
		TestEqual(TEXT("结清"), K.GetFrameStackDepth(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Collateral, "HeroKill.HK008.Collateral", HK008::Flags)
bool FHK008Collateral::RunTest(const FString&)
{
	using namespace HK008;
	using Slot = EHeroKillEquipmentSlot;
	using M = EHKAtomicMoment;
	FHKObserverView Control;
	for (int32 Mode = 0; Mode < 15; ++Mode)
	{
		AddInfo(FString::Printf(TEXT("Mode=%d"), Mode));
		FString Err;
		uint64 Event = 0;
		FCards Cards = {{TEXT("CARD_COLLATERAL"),S},{TEXT("CARD_WEAPON"),S},{TEXT("CARD_X"),S},{TEXT("CARD_X"),S},
			{TEXT("CARD_X"),S},{TEXT("CARD_HORSE"),S},{TEXT("CARD_X"),S},{TEXT("CARD_X"),S},
			{TEXT("CARD_X"),S},{TEXT("CARD_STRIKE"),S},{TEXT("CARD_X"),S},{TEXT("CARD_X"),S},
			{TEXT("CARD_X"),S},{TEXT("CARD_WEAPON"),S},{TEXT("CARD_X"),S},{TEXT("CARD_X"),S}};
		if (Mode == 7 || Mode == 1 || Mode == 5 || Mode == 6) Cards[2].Key = TEXT("CARD_NULLIFY");
		if (Mode == 9) Cards[9].Key = TEXT("CARD_X");
		auto Cfg = Make(6400 + Mode, 4, 4, Cards);
		auto& WeaponRule = Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"));
		WeaponRule.bIsEquipment = true;
		WeaponRule.AttackRange = Mode == 10 ? 2 : 1;
		auto& HorseRule = Cfg.EquipRulesByCardId.Add(TEXT("CARD_HORSE"));
		HorseRule.bIsEquipment = true;
		HorseRule.Slot = Slot::OffensiveHorse;
		HorseRule.OffensiveDistanceDelta = -1;
		auto& Profile = Cfg.SeatProfiles.Add(1);
		Profile.AuthorizedConvertRolesBySource.Add(TEXT("HORSE_SLASH"), TArray<EHKCardRole>{EHKCardRole::Strike});
		if (Mode == 8) Profile.bStrikeForbidden = true;
		if (Mode == 4)
		{
			auto L = Listener(0, M::A02, EHKFlowListenerAction::SuspendConfirmOnly, 1, EHKEffectTargetRule::Self, TEXT("SK_LOCK"));
			L.Registration.bMandatory = false;
			L.bAskConfirm = true;
			Cfg.Listeners.Add(L);
		}
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("四席开局"), K.TryStart(Cfg, Err))) return false;
		const auto& Z = K.GetZones();
		const int32 Parent = Z.GetHandCards(0)[0];
		const int32 Weapon = Z.GetHandCards(1)[0];
		const int32 Horse = Z.GetHandCards(1)[1];
		const int32 Slash = Z.GetHandCards(1)[2];
		const int32 Replacement = Z.GetHandCards(1)[3];
		TestTrue(TEXT("装武器"), K.TestOnly_MoveCardDirect(Weapon, FHeroKillCardLocation::MakeEquipment(1, Slot::Weapon), Err));
		if (Mode != 0) TestTrue(TEXT("装马"), K.TestOnly_MoveCardDirect(Horse, FHeroKillCardLocation::MakeEquipment(1, Slot::OffensiveHorse), Err));
		FHKTrickActionInput In;
		In.ActorSeat = 0;
		In.Kind = EHKTrickKind::Collateral;
		In.BackingCardIds = {Parent};
		In.TargetSeats = {1};
		In.CollateralVictimSeat = Mode == 14 ? 1 : 3;
		if (Mode == 0 || Mode == 14)
		{
			const auto Before = Snapshot(K);
			TestFalse(TEXT("非法指定"), K.TryBeginTrick(In, Event, Err));
			TestTrue(TEXT("原局不变"), Before == Snapshot(K));
			continue;
		}
		if (!TestTrue(TEXT("借刀"), K.TryBeginTrick(In, Event, Err))) return false;
		if (Mode == 1 || Mode == 5 || Mode == 6 || Mode == 7)
		{
			TestEqual(TEXT("无懈链"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
			if (Mode == 1) TestTrue(TEXT("失马"), K.TestOnly_MoveCardDirect(Horse, FHeroKillCardLocation::MakeDiscardPile(), Err));
			if (Mode == 5) TestTrue(TEXT("受击者死亡"), K.TestOnly_SetSeatAliveTransition(3, false, Err));
			if (Mode == 6)
			{
				TestTrue(TEXT("换武器"), K.TestOnly_MoveCardDirect(Weapon, FHeroKillCardLocation::MakeDiscardPile(), Err)
					&& K.TestOnly_MoveCardDirect(Replacement, FHeroKillCardLocation::MakeEquipment(1, Slot::Weapon), Err));
			}
			auto R = Reply(K, Mode == 7);
			if (R.bAccept) R.ChosenEntityCardId = Z.GetHandCards(2)[0];
			TestTrue(TEXT("结清无懈"), K.SubmitDecision(R, Err));
		}
		const bool bAsked = Mode != 1 && Mode != 5 && Mode != 6 && Mode != 7 && Mode != 8;
		if (!TestEqual(TEXT("是否签问"), K.HasOpenRequest(), bAsked)) continue;
		if (bAsked)
		{
			TestEqual(TEXT("问持刀者"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::CollateralStrikeOrYield);
			auto R = Reply(K, true);
			if (Mode == 9 || Mode == 11)
			{
				auto View = K.BuildObserverView(2);
				if (Mode == 9) Control = View;
				else TestTrue(TEXT("暗牌对照"), View.bHasOpenRequest == Control.bHasOpenRequest &&
					View.OpenRequestResponderSeat == Control.OpenRequestResponderSeat && View.OpenRequestSeq == Control.OpenRequestSeq &&
					View.OpenRequestKind == Control.OpenRequestKind);
			}
			if (Mode == 2 || Mode == 3 || Mode == 10)
			{
				R.bUseVirtualConvert = true;
				R.ChosenActionKey = TEXT("HORSE_SLASH");
				R.ChosenEntityCardId = Horse;
				if (Mode != 10)
				{
					const auto Before = Snapshot(K);
					TestFalse(TEXT("支付后失距"), K.SubmitDecision(R, Err));
					TestTrue(TEXT("原问与预算"), Before == Snapshot(K));
					R = Reply(K, true);
				}
			}
			if (Mode == 12 || Mode == 13)
			{
				auto L = Listener(0, M::C03, EHKFlowListenerAction::SuspendConfirmOnly, 1, EHKEffectTargetRule::Self, TEXT("SK_PAYMENT"));
				L.Registration.bMandatory = false;
				L.bAskConfirm = true;
				uint64 Source = 0;
				TestTrue(TEXT("仅内杀支付监听"), K.TestOnly_AddListener(L, Source, Err));
				TestTrue(TEXT("预算边界"), K.TestOnly_SetMaxRootBudget(K.GetBudget().UsedCount + (Mode == 12 ? 2 : 1), Err));
			}
			if (Mode != 10) R.ChosenEntityCardId = Slash;
			R.bAccept = Mode != 3 && Mode != 9 && Mode != 11;
			const bool bOk = K.SubmitDecision(R, Err);
			if (Mode == 3)
			{
				const auto Before = Snapshot(K);
				TestFalse(TEXT("旧号重放"), K.SubmitDecision(R, Err));
				TestTrue(TEXT("重放零写"), Before == Snapshot(K));
			}
			if (Mode == 13)
			{
				TestFalse(TEXT("差一槽"), bOk);
				TestEqual(TEXT("预算诊断"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
				TestEqual(TEXT("预算停止"), K.GetOutcome(), EHKBattleOutcome::Faulted);
				TestFalse(TEXT("清问"), K.HasOpenRequest());
				TestEqual(TEXT("清栈"), K.GetFrameStackDepth(), 0);
				TestTrue(TEXT("不交武器"), Z.GetAllEquipmentCards(1).Contains(Weapon));
				TestTrue(TEXT("内杀未支付"), Z.GetHandCards(1).Contains(Slash));
				continue;
			}
			TestTrue(TEXT("应答"), bOk);
			if (Mode == 4 || Mode == 12)
			{
				TestTrue(TEXT("内杀已锁定"), K.HasOpenRequest() && K.GetOpenRequestOwnerEventId() != Event);
				if (Mode == 4) TestTrue(TEXT("内杀后失马"), K.TestOnly_MoveCardDirect(Horse, FHeroKillCardLocation::MakeDiscardPile(), Err));
				if (Mode == 12)
				{
					TestEqual(TEXT("联合预留恰足"), K.GetBudget().GetRemaining(), 0);
					TestTrue(TEXT("内杀已支付"), Z.GetSettlementPile().Contains(Slash));
					continue;
				}
				TestTrue(TEXT("恢复"), K.SubmitDecision(Reply(K, true), Err));
			}
			if (K.HasOpenRequest()) TestTrue(TEXT("放弃防御"), K.SubmitDecision(Reply(K, false), Err));
		}
		const bool bYield = Mode == 1 || Mode == 3 || Mode == 8 || Mode == 9 || Mode == 11;
		const bool bHit = Mode == 2 || Mode == 4 || Mode == 10;
		TestEqual(TEXT("武器去向"), Z.GetHandCards(0).Contains(Weapon), bYield);
		TestEqual(TEXT("原槽"), Z.GetEquipmentCardInSlot(1, Slot::Weapon), Mode == 6 ? Replacement : bYield ? FHeroKillEntityCard::InvalidEntityCardId : Weapon);
		TestEqual(TEXT("内杀伤害"), K.FindPlayer(3)->CurrentHp, bHit ? 3 : 4);
		TestEqual(TEXT("主动次数"), K.GetStrikesUsedThisTurn(), 0);
		TestEqual(TEXT("父牌与内杀各付一次"), K.CountFactsByMoment(M::C03), bHit ? 2 : 1);
		TestEqual(TEXT("内杀实伤次数"), K.CountFactsByMoment(M::H07), bHit ? 1 : 0);
		TestEqual(TEXT("武器只交一次"), K.GetZones().GetHandCards(0).FilterByPredicate([&](int32 Id){ return Id == Weapon; }).Num(), bYield ? 1 : 0);
		if (Mode == 2 || Mode == 3) TestTrue(TEXT("拒绝后马仍在槽"), Z.GetAllEquipmentCards(1).Contains(Horse));
		TestTrue(TEXT("父牌结清"), Z.GetDiscardPile().Contains(Parent));
		TestFalse(TEXT("无遗留问"), K.HasOpenRequest());
		TestEqual(TEXT("栈空"), K.GetFrameStackDepth(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Delayed, "HeroKill.HK008.Delayed", HK008::Flags)
bool FHK008Delayed::RunTest(const FString&)
{
	using namespace HK008;
	using M = EHKAtomicMoment;
	using Phase = EHeroKillTurnPhase;
	for (int32 Mode = 0; Mode < 7; ++Mode)
	{
		AddInfo(FString::Printf(TEXT("Mode=%d"), Mode));
		FString Err;
		FCards Cards = {{TEXT("CARD_X"),S},{TEXT("CARD_X"),H}};
		if (Mode != 3) Cards.Add({TEXT("CARD_J"), Mode == 1 ? H : S});
		if (Mode == 5) Cards[1].Key = TEXT("CARD_NULLIFY");
		auto Cfg = Make(6001 + Mode, 2, 1, Cards);
		if (Mode == 2) Cfg.SeatProfiles.Add(1).bHasJudgeModify = true;
		if (Mode == 4)
		{
			auto& P = Cfg.SeatProfiles.Add(1);
			P.bHasBeforeJudgeCancel = true;
			P.bBeforeJudgeCancelRequiresCard = false;
		}
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Delay = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("画地"), K.TryPlaceDelayedTrick(0, 1, Delay, Mode == 6 ? TEXT("DELAY_OTHER") : TEXT("CARD_IMPRISON"), false, Err));
		TestTrue(TEXT("轮转"), K.TryEndPlay(0, Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		TestTrue(TEXT("判定阶段"), K.TryAdvancePhase(Err));
		if (Mode == 2 || Mode == 4 || Mode == 5)
		{
			auto R = Reply(K, true);
			if (Mode != 4) R.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
			TestTrue(TEXT("改判、取消或抵消"), K.SubmitDecision(R, Err));
		}
		TestEqual(TEXT("J09"), K.CountFactsByMoment(M::J09), 1);
		TestEqual(TEXT("J10"), K.CountFactsByMoment(M::J10), 1);
		uint64 ItemEvent = 0;
		for (const auto& Fact : K.GetPublishedFacts())
		{
			if (Fact.Moment == M::J09) ItemEvent = Fact.EventId;
			if (Fact.Moment == M::J10) TestTrue(TEXT("延时同项收尾"), ItemEvent != 0 && Fact.EventId == ItemEvent);
		}
		TestEqual(TEXT("留置"), K.GetZones().GetJudgmentCards(1).Contains(Delay), Mode == 4);
		TestTrue(TEXT("进摸牌及出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		TestEqual(TEXT("画地只在未中跳过"), K.GetPhase(), Mode == 0 ? Phase::Discard : Phase::Play);
		TestEqual(TEXT("跳过次数"), K.CountFactsByMoment(M::T07), Mode == 0 ? 1 : 0);
	}
	for (int32 Mode = 0; Mode < 2; ++Mode)
	{
		AddInfo(FString::Printf(TEXT("Mode=%d"), Mode));
		FString Err;
		uint64 Event = 0;
		auto Cfg = Make(6600 + Mode, 2, 1, {{TEXT("CARD_X"),S},{TEXT("CARD_PEACH"),H},{TEXT("CARD_J"),S},{TEXT("CARD_X"),H}});
		Cfg.Seats[0].InitialHp = 3;

		auto L = Listener(0, M::H09, EHKFlowListenerAction::ClaimSettlementBaseCard, 1, EHKEffectTargetRule::Self, TEXT("SK_CLAIM"));
		L.bCountOnSuccessOnly = true;
		Cfg.Listeners.Add(L);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Thunder = K.GetZones().GetHandCards(0)[0];
		const int32 Flip = K.GetZones().GetDrawPile()[0];
		TestTrue(TEXT("放雷"), K.TryPlaceDelayedTrick(0, 0, Thunder, TEXT("CARD_LIGHTNING"), true, Err));
		TestTrue(TEXT("判雷"), K.TryBeginDelayedJudgmentPhase(0, Event, Err));
		TestTrue(TEXT("濒死等待"), K.HasOpenRequest());
		TestTrue(TEXT("雷独立暂驻"), K.GetZones().GetSettlementPile().Contains(Thunder));
		if (K.HasOpenRequest())
		{
			auto R = Reply(K, false);
			if (Mode == 0)
			{
				const int32 Peach = K.GetZones().GetHandCards(1)[0];
				TestTrue(TEXT("布置自救牌"), K.TestOnly_MoveCardDirect(Peach, FHeroKillCardLocation::MakeHand(0), Err));
				R.ChosenEntityCardId = Peach;
				R.bAccept = true;
			}
			TestTrue(TEXT("救援"), K.SubmitDecision(R, Err));
		}
		if (Mode == 0)
		{
			TestEqual(TEXT("救回"), K.FindPlayer(0)->CurrentHp, 1);
			TestTrue(TEXT("只取雷"), K.GetZones().GetHandCards(0).Contains(Thunder));
			TestTrue(TEXT("判定牌弃置"), K.GetZones().GetDiscardPile().Contains(Flip));
			TestTrue(TEXT("取尽"), K.GetZones().GetSettlementPile().IsEmpty());
			TestEqual(TEXT("无伤源"), K.CountFactsByMoment(M::H08), 0);
			for (const auto& F : K.GetPublishedFacts())
			{
				if (F.Moment == M::H09) TestTrue(TEXT("致伤事件隔离"), F.LogicalCardId != 0 && F.LogicalCardId != Event);
			}
		}
		else TestTrue(TEXT("终局停止"), K.GetOutcome() != EHKBattleOutcome::InProgress);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Nested, "HeroKill.HK008.NestedJudgment", HK008::Flags)
bool FHK008Nested::RunTest(const FString&)
{
	using namespace HK008;
	using M = EHKAtomicMoment;
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		FString Err;
		uint64 Event = 0;
		auto Cfg = Make(6700 + Mode, 2, 1, {{TEXT("CARD_STRIKE"),S},{TEXT("CARD_X"),H},
			{TEXT("CARD_J"),H},{TEXT("CARD_J"),S},{TEXT("CARD_X"),H}});
		Cfg.SeatProfiles.Add(1).bHasArmorDodgeJudge = true;
		auto L = Listener(1, M::J07, Mode == 0 ? EHKFlowListenerAction::DrawCards : EHKFlowListenerAction::SuspendConfirmOnly,
			1, EHKEffectTargetRule::Self, TEXT("SK_ARMOR"));
		L.Registration.bMandatory = Mode == 0;
		L.bAskConfirm = Mode != 0;
		Cfg.Listeners.Add(L);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In;
		In.AttackerSeat = 0;
		In.TargetSeats = {1};
		In.RequiredDodgeCount = 2;
		In.BackingCardIds = {K.GetZones().GetHandCards(0)[0]};
		TestTrue(TEXT("双闪"), K.TryBeginStrike(In, Event, Err));
		auto Armor = Reply(K, true);
		Armor.bUseArmorZeroBacking = true;
		TestTrue(TEXT("防具判定"), K.SubmitDecision(Armor, Err));
		if (Mode != 0)
		{
			TestTrue(TEXT("挂起"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() != EHKFlowRequestKind::StrikeDodge);
			TestTrue(TEXT("确认"), K.SubmitDecision(Reply(K, true), Err));
		}
		TestEqual(TEXT("仍欠一闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestTrue(TEXT("放弃"), K.SubmitDecision(Reply(K, false), Err));
		TestEqual(TEXT("只抵一次"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("判定一次"), K.CountFactsByMoment(M::J07), 1);
		TestEqual(TEXT("红牌成功"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
		TestTrue(TEXT("仅抵一闪"), K.GetExecutionLog().ContainsByPredicate([](const FString& Line)
		{
			return Line.Contains(TEXT("StrikeArmorDodgeSuccess:Target=1:Count=1"));
		}));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Binding, "HeroKill.HK008.Binding", HK008::Flags)
bool FHK008Binding::RunTest(const FString&)
{
	using namespace HK008;
	FString Err;
	FHKBattleFlowKernel K;
	const auto Cfg = Make(6800, 3, 1, {{TEXT("CARD_X"),S},{TEXT("CARD_X"),S},{TEXT("CARD_X"),S}});
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	auto Zones = K.GetZones();
	auto Registry = K.GetRegistry();
	TMap<int32, uint64> Equipment;
	TMap<int32, FHKDelayedCardBinding> Bindings;
	uint64 NextFact = 1;
	FHKCardMoveWriteInput Move;
	Move.BattleId = 6800;
	Move.ActorSeat = 0;
	Move.TurnOwnerSeat = 0;
	Move.RootEventId = 1;
	Move.EventId = 2;
	Move.CommitSeq = 1;
	Move.BusinessBatchId = 1;
	Move.Reason = EHKCardMoveReason::UseCard;
	Move.ReasonTag = TEXT("Thunder");
	auto& Item = Move.BatchRequest.Items.AddDefaulted_GetRef();
	Item.EntityCardId = Zones.GetHandCards(0)[0];
	Item.FromLocation = FHeroKillCardLocation::MakeHand(0);
	Item.ToLocation = FHeroKillCardLocation::MakeJudgment(0);
	FHKDelayedCardBinding Binding;
	Binding.OwnerSeat = 0;
	Binding.EntityCardId = Item.EntityCardId;
	Binding.EffectiveCardId = TEXT("CARD_LIGHTNING");
	Binding.bIsThunder = true;
	Move.NewDelayedBinding = Binding;
	auto Commit = [&]()
	{
		return FHKCardMoveWritePoint::CommitMoveBatch(Zones, Registry, Equipment, Bindings, NextFact, Move).bSuccess;
	};
	if (!TestTrue(TEXT("原子建绑"), Commit())) return false;
	Move.NewDelayedBinding.Reset();
	Item.FromLocation = Item.ToLocation;
	Item.ToLocation = FHeroKillCardLocation::MakeJudgment(1);
	Move.EventId++;
	Move.CommitSeq++;
	Move.BusinessBatchId++;
	const uint64 Before = NextFact;
	const auto Original = Zones.GetJudgmentCards(0);
	const int32 Other = Zones.GetHandCards(1)[0];
	FHeroKillCardMoveBatchRequest Setup;
	auto& OtherItem = Setup.Items.AddDefaulted_GetRef();
	OtherItem.EntityCardId = Other;
	OtherItem.FromLocation = FHeroKillCardLocation::MakeHand(1);
	OtherItem.ToLocation = FHeroKillCardLocation::MakeJudgment(1);
	TestTrue(TEXT("同名布场"), Zones.MoveCards(Setup).bSuccess);
	Bindings.Add(Other, Binding).OwnerSeat = 1;
	Bindings[Other].EntityCardId = Other;
	TestFalse(TEXT("同名拒绝"), Commit());
	TestTrue(TEXT("拒绝无写"), NextFact == Before && Zones.GetJudgmentCards(0) == Original &&
		Bindings[Item.EntityCardId].OwnerSeat == 0 && Bindings[Item.EntityCardId].bIsThunder);
	Item.ToLocation = FHeroKillCardLocation::MakeJudgment(2);
	TestTrue(TEXT("改投第三席"), Commit());
	const auto* Bound = Bindings.Find(Item.EntityCardId);
	TestTrue(TEXT("保留身份"), Bound && Bound->OwnerSeat == 2 && Bound->bIsThunder && Bound->EffectiveCardId == Binding.EffectiveCardId);
	Item.FromLocation = Item.ToLocation;
	Item.ToLocation = FHeroKillCardLocation::MakeHand(2);
	Move.EventId++;
	Move.BusinessBatchId++;
	Move.CommitSeq++;
	TestTrue(TEXT("取走"), Commit());
	TestFalse(TEXT("解绑"), Bindings.Contains(Item.EntityCardId));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Edges, "HeroKill.HK008.EdgeCases", HK008::Flags)
bool FHK008Edges::RunTest(const FString&)
{
	using namespace HK008;
	using M = EHKAtomicMoment;
	for (int32 Mode = 0; Mode < 2; ++Mode)
	{
		FString Err;
		uint64 Event = 0;
		auto Cfg = Make(6900 + Mode, 2, 2, {{TEXT("CARD_X"),S},{TEXT("CARD_X"),S},
			{TEXT("CARD_X"),S},{TEXT("CARD_X"),S},{TEXT("CARD_J"),H},{TEXT("CARD_J"),H}});
		Cfg.SeatProfiles.Add(0).bImmuneToThunder = Mode == 1;
		Cfg.SeatProfiles.Add(1).bImmuneToThunder = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Other = K.GetZones().GetHandCards(0)[0];
		const int32 Thunder = K.GetZones().GetHandCards(0)[1];
		TestTrue(TEXT("先画地再雷"), K.TryPlaceDelayedTrick(0, 0, Other, TEXT("CARD_IMPRISON"), false, Err)
			&& K.TryPlaceDelayedTrick(0, 0, Thunder, TEXT("CARD_LIGHTNING"), true, Err));
		TestTrue(TEXT("判定"), K.TryBeginDelayedJudgmentPhase(0, Event, Err));
		TestEqual(TEXT("雷留回或弃置"), K.GetZones().GetJudgmentCards(0).Contains(Thunder), Mode == 0);
		TestEqual(TEXT("自身免疫弃置"), K.GetZones().GetDiscardPile().Contains(Thunder), Mode == 1);
		TestTrue(TEXT("其余延时继续"), K.GetZones().GetDiscardPile().Contains(Other));
		TestEqual(TEXT("每项一次"), K.CountFactsByMoment(M::J10), 2);
	}
	{
		FString Err;
		auto Cfg = Make(6910, 3, 1, {{TEXT("CARD_X"),S},{TEXT("CARD_X"),S},{TEXT("CARD_X"),S},{TEXT("CARD_X"),S}});
		Cfg.Seats[1].InitialHp = 1;
		Cfg.Listeners.Add(Listener(0, M::T07, EHKFlowListenerAction::DealSkillDamage, 1, EHKEffectTargetRule::FactAffected, TEXT("SK_SKIP_DMG")));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("跳过起始"), K.ScheduleSkipPhase(1, EHeroKillTurnPhase::Start, Err));
		TestTrue(TEXT("进入下家"), K.TryEndPlay(0, Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		for (int32 i = 0; K.HasOpenRequest() && i < 5; ++i)
		{
			TestTrue(TEXT("放弃救援"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestEqual(TEXT("中断一次"), K.CountFactsByMoment(M::T11), 1);
		TestEqual(TEXT("轮转"), K.GetTurnOwnerSeat(), 2);
		TestEqual(TEXT("时钟"), K.FindPlayer(1)->CompletedTurnCount, 1);
		TestEqual(TEXT("仅跳过一次"), K.CountFactsByMoment(M::T07), 1);
	}
	{
		FString Err;
		uint64 Event = 0;
		auto Cfg = Make(6920, 2, 1, {{TEXT("CARD_X"),S},{TEXT("CARD_X"),H},{TEXT("CARD_J"),S},{TEXT("CARD_J"),S}});
		Cfg.Seats[0].MaxHp = 5;
		Cfg.Seats[0].InitialHp = 5;
		Cfg.SeatProfiles.Add(0).bHasArmorDodgeJudge = true;
		Cfg.SeatProfiles.Add(1).AuthorizedZeroBackingSources.Add(TEXT("SK_COUNTER"));
		auto L = Listener(1, M::J07, EHKFlowListenerAction::CounterStrikeBack, 1, EHKEffectTargetRule::FactAffected, TEXT("SK_COUNTER"));
		L.Registration.LimitPerTurn = 1;
		Cfg.Listeners.Add(L);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("外层雷"), K.TryPlaceDelayedTrick(0, 0, K.GetZones().GetHandCards(0)[0], TEXT("CARD_LIGHTNING"), true, Err));
		TestTrue(TEXT("外层判定"), K.TryBeginDelayedJudgmentPhase(0, Event, Err));
		TestEqual(TEXT("反击问闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		auto R = Reply(K, true);
		R.bUseArmorZeroBacking = true;
		TestTrue(TEXT("内层防具判定"), K.SubmitDecision(R, Err));
		TestTrue(TEXT("放弃闪"), K.SubmitDecision(Reply(K, false), Err));
		TestEqual(TEXT("内外相反判定"), K.CountFactsByMoment(M::J07), 2);
		TestEqual(TEXT("外层命中"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
		TestEqual(TEXT("先受杀再受雷"), K.CountFactsByMoment(M::H07), 2);
		TestEqual(TEXT("最终体力"), K.FindPlayer(0)->CurrentHp, 1);
	}
	return true;
}
#endif
