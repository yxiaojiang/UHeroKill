#pragma once

// 008 第一段隔离回归使用固定牌序与内核运行态，夹具随单局销毁。
#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK008
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	using FCards = TArray<TPair<FString, EHeroKillCardSuit>>;
	static const EHeroKillCardSuit S = EHeroKillCardSuit::Spade;
	static const EHeroKillCardSuit H = EHeroKillCardSuit::Heart;

	inline FHKBattleFlowStartConfig Make(uint64 Id, int32 Seats, int32 Opening, const FCards& Cards)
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
	inline FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, bool bAccept)
	{
		FHKFlowDecisionSubmission R; R.BattleId = K.GetBattleId(); R.RequestSeq = K.GetOpenRequest().RequestSeq;
		R.ResponderSeat = K.GetOpenRequest().ResponderSeat; R.Kind = K.GetOpenFlowRequestKind(); R.bAccept = bAccept; return R;
	}
	inline FHKFlowListenerSpec Listener(int32 Owner, EHKAtomicMoment M, EHKFlowListenerAction A, int32 Int, EHKEffectTargetRule Rule, const TCHAR* Id)
	{
		FHKFlowListenerSpec L; L.Registration.Category = EHKSourceCategory::Innate; L.Registration.OwnerSeat = Owner;
		L.Registration.SkillId = Id; L.Registration.HandlerId = FString(TEXT("EFF_")) + Id;
		L.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; L.Registration.EffectTargetRule = Rule;
		L.Registration.bMandatory = true; L.Registration.ListenMoment = M; L.Action = A; L.IntParam = Int; return L;
	}
	inline bool FindAuth(const FHKBattleFlowKernel& K, int32 Seat, const FString& SkillId, uint64& OutId, uint32& OutGen)
	{
		OutId = 0ULL; OutGen = 0U;
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.OwnerSeat == Seat && Inst.Spec.SkillId == SkillId)
			{
				OutId = Inst.SourceInstanceId; OutGen = Inst.SourceGeneration;
				return true;
			}
		}
		return false;
	}
	// 比较拒绝前后各区顺序、来源、限次、随机流、预算、请求和事件编号。
	inline TArray<uint64> Snapshot(const FHKBattleFlowKernel& K)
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

#endif
