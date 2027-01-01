// 职责：对正式釜底抽薪（CARD_DISMANTLE）与探囊取物（CARD_SNATCH）复跑 29B 适用行（7 席跨零跳死、N03/N04 挂起恢复、非终局失效与预算超限）。
// 依赖：HeroKillData、统一内核及 UE 自动化。只在编辑器测试中构造对局。
#include "HeroKillS29OfficialData.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29CR
{
	using M = EHKAtomicMoment;
	using R = EHKFlowRequestKind;
	constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* Strike = TEXT("CARD_STRIKE");
	const TCHAR* Dismantle = TEXT("CARD_DISMANTLE");
	const TCHAR* Snatch = TEXT("CARD_SNATCH");
	const TCHAR* Nullify = TEXT("CARD_NULLIFY");

	bool Configure(FHKBattleFlowStartConfig& Config, uint64 Seed, int32 Seats, int32 Owner,
		int32 OpeningPerSeat, const TArray<FString>& DeckOrder)
	{
		const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
			FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), HeroKillS29OfficialData::OfficialRequest());
		if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid()) return false;
		const auto& Snap = *Loaded.Snapshot;
		Config.BattleId = Config.BattleSeed = Seed;
		Config.RuleSetId = Snap.RuleSetId;
		Config.ContentVersion = Snap.ContentVersion;
		Config.FirstActiveSeat = Owner;
		Config.OpeningCardsPerSeat = OpeningPerSeat;
		Config.Deck = Snap.DecksById.FindChecked(TEXT("DECK_OFFICIAL_106_V1"));
		Config.Deck.bShuffle = false;
		Config.Deck.Entries.Reset();
		Config.Deck.ExpectedTotalCount = DeckOrder.Num();
		TArray<FHeroKillDeckEntry> Available = Snap.DecksById.FindChecked(Config.Deck.DeckId).Entries;
		for (const FString& Id : DeckOrder)
		{
			auto* Entry = Available.FindByPredicate([&Id](const FHeroKillDeckEntry& Card)
			{
				return Card.CardId == Id && Card.Count > 0;
			});
			if (!Entry) return false;
			--Entry->Count;
			auto& Single = Config.Deck.Entries.Add_GetRef(*Entry);
			Single.Count = 1;
			Config.LoadoutCatalog.CardsById.Add(Id, Snap.CardsById.FindChecked(Id));
		}
		for (const TCHAR* Id : {Strike, Dismantle, Snatch, Nullify})
		{
			Config.LoadoutCatalog.CardsById.Add(Id, Snap.CardsById.FindChecked(Id));
		}
		for (int32 Seat = 0; Seat < Seats; ++Seat)
		{
			auto& P = Config.Seats.AddDefaulted_GetRef();
			P.Seat = Seat;
			P.bIsHuman = Seat == 0;
			P.Faction = Seat == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			P.InitialHp = P.MaxHp = 4;
		}
		return true;
	}

	int32 FindHandCard(const FHKBattleFlowKernel& K, int32 Seat, const TCHAR* CardId)
	{
		for (int32 Id : K.GetZones().GetHandCards(Seat))
		{
			const auto* Card = K.GetZones().FindEntityCard(Id);
			if (Card && Card->CardId == CardId) return Id;
		}
		return FHeroKillEntityCard::InvalidEntityCardId;
	}

	FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, int32 CardId = 0, uint64 Token = 0)
	{
		const auto& Req = K.GetOpenRequest();
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = Req.BattleId;
		Sub.RequestSeq = Req.RequestSeq;
		Sub.ResponderSeat = Req.ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = CardId != 0 || Token != 0;
		Sub.ChosenEntityCardId = CardId;
		Sub.ChosenToken = Token;
		return Sub;
	}

	FHKTrickActionInput MakeTrick(int32 Actor, const TCHAR* CardId, int32 Entity, int32 Target)
	{
		FHKTrickActionInput In;
		In.ActorSeat = Actor;
		In.Kind = EHKTrickKind::NormalDiscardOrSteal;
		In.EffectiveCardId = CardId;
		In.BackingCardIds = {Entity};
		In.TargetSeats = {Target};
		In.Amount = 1;
		return In;
	}

	FHKFlowListenerSpec MakeListener(int32 Seat, M Moment, EHKFlowListenerAction Action)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = Seat;
		Spec.Registration.SkillId = TEXT("SK_S29CR");
		Spec.Registration.HandlerId = TEXT("EFF_S29CR");
		Spec.Registration.ListenMoment = Moment;
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.LimitPerTurn = 1;
		Spec.bAskConfirm = true;
		Spec.Action = Action;
		Spec.IntParam = 1;
		return Spec;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CRSeatsDeathBudget, "HeroKill.S29C.Reverify29B.SeatsDeathAndBudget", HeroKillS29CR::Flags)
bool FS29CRSeatsDeathBudget::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29CR;
	for (const TCHAR* CardId : {Dismantle, Snatch})
	{
		// 29B-02：七席中席 1 阵亡，席 6 对席 0 出牌，无懈询问 6->0->2->3 后重开 6->0->2->3->4->5。
		{
			FHKBattleFlowStartConfig Config;
			TArray<FString> Deck;
			Deck.Init(Strike, 16);
			Deck[6] = CardId;
			Deck[3] = Nullify;
			if (!Configure(Config, 29400 + (CardId == Snatch ? 1 : 0), 7, 6, 2, Deck)) return false;
			FHKBattleFlowKernel K;
			FString Error;
			if (!K.TryStart(Config, Error) || !K.TryLoseHp(1, 4, TEXT("S29CR"), Error)) { AddError(Error); return false; }
			for (int32 Guard = 0; Guard < 16 && K.HasOpenRequest(); ++Guard)
			{
				if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
			}
			if (!TestTrue(TEXT("七席非终局阵亡"), !K.FindPlayer(1)->bAlive && K.GetOutcome() == EHKBattleOutcome::InProgress)) return false;
			uint64 Root = 0;
			if (!K.TryBeginTrick(MakeTrick(6, CardId, FindHandCard(K, 6, CardId), 0), Root, Error)) { AddError(Error); return false; }
			const int32 Expected[] = {6, 0, 2, 3, 6, 0, 2, 3, 4, 5};
			for (int32 I = 0; I < UE_ARRAY_COUNT(Expected); ++I)
			{
				if (!TestTrue(TEXT("29C-12 七席跨零跳过死者"), K.GetOpenFlowRequestKind() == R::NullifyRespond
					&& K.GetOpenRequest().ResponderSeat == Expected[I])) return false;
				const int32 Card = I == 3 ? FindHandCard(K, 3, Nullify) : 0;
				if (!K.SubmitDecision(Reply(K, Card), Error)) { AddError(Error); return false; }
			}
			TestTrue(TEXT("远席第三方抵消成功"), K.WasLastNullifyNegated() && !K.HasOpenRequest()
				&& K.GetZones().VerifyConservation(Error));
		}
		// 29B-07：非终局目标在 N02 子树阵亡，立即停问并回收原牌，游戏继续。
		{
			FHKBattleFlowStartConfig Config;
			const TArray<FString> Deck = {CardId, Strike, Strike, Strike, Strike, Strike, Strike};
			if (!Configure(Config, 29410 + (CardId == Snatch ? 1 : 0), 3, 0, 2, Deck)) return false;
			Config.Seats[1].InitialHp = 1;
			auto Spec = MakeListener(2, M::N02, EHKFlowListenerAction::DealSkillDamage);
			Spec.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
			Config.Listeners.Add(Spec);
			FHKBattleFlowKernel K;
			FString Error;
			uint64 Root = 0;
			if (!K.TryStart(Config, Error) || !K.TryBeginTrick(MakeTrick(0, CardId, FindHandCard(K, 0, CardId), 1), Root, Error))
			{
				AddError(Error);
				return false;
			}
			for (int32 Guard = 0; Guard < 10 && K.HasOpenRequest(); ++Guard)
			{
				if (!TestTrue(TEXT("目标死亡后不再询问无懈"), K.GetOpenFlowRequestKind() != R::NullifyRespond)) return false;
				auto Rq = Reply(K);
				Rq.bAccept = K.GetOpenFlowRequestKind() == R::WindowSkillConfirm;
				if (!K.SubmitDecision(Rq, Error)) { AddError(Error); return false; }
			}
			TestTrue(TEXT("29C-12 非终局目标死亡停止回收"), !K.FindPlayer(1)->bAlive
				&& K.GetOutcome() == EHKBattleOutcome::InProgress && K.CountFactsByMoment(M::M09) == 0
				&& K.GetZones().GetSettlementPile().IsEmpty() && !K.HasOpenRequest()
				&& K.GetZones().VerifyConservation(Error));
		}
		// 29B-10：预算超限封口且不支付无懈。
		{
			FHKBattleFlowStartConfig Config;
			const TArray<FString> Deck = {CardId, Nullify, Strike, Strike, Strike, Strike, Strike};
			if (!Configure(Config, 29420 + (CardId == Snatch ? 1 : 0), 3, 0, 2, Deck)) return false;
			Config.MaxRootBudget = 3;
			auto Spec = MakeListener(1, M::C03, EHKFlowListenerAction::DrawCards);
			Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
			Config.Listeners.Add(Spec);
			FHKBattleFlowKernel K;
			FString Error;
			uint64 Root = 0;
			if (!K.TryStart(Config, Error) || !K.TryBeginTrick(MakeTrick(0, CardId, FindHandCard(K, 0, CardId), 1), Root, Error)
				|| !K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
			const int32 Nul = FindHandCard(K, 1, Nullify);
			TestFalse(TEXT("29C-12 预算超限拒绝支付无懈"), K.SubmitDecision(Reply(K, Nul), Error));
			TestTrue(TEXT("超限封口且底牌留在手"), K.GetOutcome() == EHKBattleOutcome::Faulted
				&& K.GetDiagnostic().Code == EHKFaultCode::BudgetExceeded
				&& K.GetZones().GetHandCards(1).Contains(Nul) && K.CountFactsByMoment(M::N03) == 0
				&& K.GetZones().VerifyConservation(Error));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CRThreeLayerAndRedecide, "HeroKill.S29C.Reverify29B.ThreeLayerAndRedecide", HeroKillS29CR::Flags)
bool FS29CRThreeLayerAndRedecide::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29CR;
	// 29B-03/04：正式釜底、探囊分别验证 0～3 层反制、席 1 首轮放弃后次层支付、席 2 两次支付及偶数实际生效（釜底弃 1/探囊 M09+1）。
	for (const TCHAR* CardId : {Dismantle, Snatch})
	for (int32 Layers = 0; Layers <= 3; ++Layers)
	{
		FHKBattleFlowStartConfig Config;
		// 席 0：{CardId, Strike}, 席 1：{Strike, Nullify}, 席 2：{Nullify, Nullify}。
		const TArray<FString> Deck = {CardId, Strike, Nullify, Strike, Nullify, Nullify, Strike, Strike};
		if (!Configure(Config, 29440 + Layers + (CardId == Snatch ? 10 : 0), 3, 0, 2, Deck)) return false;
		FHKBattleFlowKernel K;
		FString Error;
		uint64 Root = 0;
		const int32 TrickCard = 1;
		if (!K.TryStart(Config, Error) || !K.TryBeginTrick(MakeTrick(0, CardId, FindHandCard(K, 0, CardId), 1), Root, Error))
		{
			AddError(Error);
			return false;
		}
		const int32 NulSeats[] = {2, 1, 2};
		const int32 NulCards[] = {3, 5, 6};
		const int32 TargetHandBefore = K.GetZones().GetHandCards(1).Num();
		const int32 ActorHandBefore = K.GetZones().GetHandCards(0).Num();
		const uint64 Chain = K.GetOpenRequestOwnerEventId();
		uint64 PrevSeq = 0;
		for (int32 Layer = 0; Layer <= Layers; ++Layer)
		{
			for (int32 Seat = 0; Seat < 3; ++Seat)
			{
				// 第三层后席 2 支付两张无懈已空手，按公开资格跳过。
				if (Layer == 3 && Seat == 2) break;
				if (!TestTrue(TEXT("29C-12 逐层从回合席重问"), K.GetOpenFlowRequestKind() == R::NullifyRespond
					&& K.GetOpenRequest().ResponderSeat == Seat && K.GetOpenRequestOwnerEventId() == Chain
					&& K.GetOpenRequest().RequestSeq > PrevSeq)) return false;
				PrevSeq = K.GetOpenRequest().RequestSeq;
				const bool bPlay = Layer < Layers && Seat == NulSeats[Layer];
				if (!K.SubmitDecision(Reply(K, bPlay ? NulCards[Layer] : 0), Error)) { AddError(Error); return false; }
				if (bPlay) break;
			}
		}
		const bool bNegated = Layers % 2 != 0;
		if (!bNegated)
		{
			if (!TestTrue(TEXT("偶数层进入三区选牌"), K.GetOpenFlowRequestKind() == R::SequentialDiscardSelect)) return false;
			uint64 HandTok = 0;
			for (const auto& Opt : K.GetOpenRequest().Options)
			{
				if (Opt.Zone == EHeroKillCardZone::Hand) { HandTok = Opt.OpaqueToken; break; }
			}
			if (!TestTrue(TEXT("存在目标手牌选项"), HandTok != 0ULL) || !K.SubmitDecision(Reply(K, 0, HandTok), Error)) return false;
		}
		TestEqual(TEXT("29C-12 奇偶结果"), K.WasLastNullifyNegated(), bNegated);
		TestEqual(TEXT("29C-12 逐张 N03"), K.CountFactsByMoment(M::N03), Layers);
		TestEqual(TEXT("29C-12 关闭 N04 一次"), K.CountFactsByMoment(M::N04), 1);
		TestEqual(TEXT("29C-12 N02 询问次数"), K.CountFactsByMoment(M::N02), 3 + (Layers >= 1 ? 3 : 0)
			+ (Layers >= 2 ? 2 : 0) + (Layers >= 3 ? 2 : 0));
		TestEqual(TEXT("29C-12 奇数 C12"), K.CountFactsByMoment(M::C12), bNegated ? 1 : 0);
		if (CardId == Dismantle)
		{
			const int32 ExpectedDiscards = Layers + 1 + (bNegated ? 0 : 1);
			TestEqual(TEXT("29C-12 釜底偶数层实际弃目标一牌"), K.GetZones().GetDiscardPile().Num(), ExpectedDiscards);
			TestTrue(TEXT("釜底原牌回收"), K.GetZones().GetDiscardPile().Contains(TrickCard));
			TestEqual(TEXT("釜底偶数目标手牌减一"), K.GetZones().GetHandCards(1).Num(),
				TargetHandBefore - (Layers >= 2 ? 1 : 0) - (bNegated ? 0 : 1));
		}
		else
		{
			TestEqual(TEXT("29C-12 探囊仅偶数层产生 M09"), K.CountFactsByMoment(M::M09), bNegated ? 0 : 1);
			TestEqual(TEXT("探囊偶数层使用者手牌补一"), K.GetZones().GetHandCards(0).Num(), ActorHandBefore + (bNegated ? 0 : 1));
		}
		TestTrue(TEXT("29C-12 三层结清无残留且守恒"), !K.HasOpenRequest() && K.GetFrameStackDepth() == 0
			&& K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CRPublishResume, "HeroKill.S29C.Reverify29B.PublishResume", HeroKillS29CR::Flags)
bool FS29CRPublishResume::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29CR;
	// 29B-05/06 与 S29-A07：正式釜底、探囊在 M02（回收）、N03、N04（0 层生效选牌 / 1 层抵消）真实挂起，先拒旧号再原号续行。
	struct FCase { M Moment; int32 Layers; };
	const FCase Cases[] = {{M::M02, 1}, {M::M02, 2}, {M::N03, 1}, {M::N03, 2}, {M::N04, 0}, {M::N04, 1}};
	const int32 Payers[] = {1, 2};
	const int32 Cards[] = {2, 3};
	for (const TCHAR* CardId : {Dismantle, Snatch})
	for (int32 Idx = 0; Idx < UE_ARRAY_COUNT(Cases); ++Idx)
	{
		const M Moment = Cases[Idx].Moment;
		const int32 Layers = Cases[Idx].Layers;
		const bool bNegated = Layers % 2 != 0;
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {CardId, Nullify, Nullify, Strike, Strike, Strike, Strike, Strike, Strike};
		if (!Configure(Config, 29460 + Idx + (CardId == Snatch ? 10 : 0), 3, 0, 2, Deck)) return false;
		Config.Listeners.Add(MakeListener(2, Moment, EHKFlowListenerAction::DrawCards));
		FHKBattleFlowKernel K;
		FString Error;
		uint64 Root = 0;
		if (!K.TryStart(Config, Error) || !K.TryBeginTrick(MakeTrick(0, CardId, FindHandCard(K, 0, CardId), 1), Root, Error))
		{
			AddError(Error);
			return false;
		}
		bool bSuspended = false;
		bool bPickedAfterResume = false;
		FHKFlowDecisionSubmission LastNullify;
		uint64 Chain = 0;
		int32 Paid = 0;
		for (int32 Guard = 0; Guard < 40 && K.HasOpenRequest(); ++Guard)
		{
			if (K.GetOpenFlowRequestKind() == R::NullifyRespond)
			{
				if (Chain == 0) Chain = K.GetOpenRequestOwnerEventId();
				const bool bPay = Paid < Layers && K.GetOpenRequest().ResponderSeat == Payers[Paid];
				LastNullify = Reply(K, bPay ? Cards[Paid] : 0);
				if (!K.SubmitDecision(LastNullify, Error)) { AddError(Error); return false; }
				if (bPay) ++Paid;
				continue;
			}
			if (K.GetOpenFlowRequestKind() == R::SequentialDiscardSelect)
			{
				bPickedAfterResume = true;
				uint64 HandTok = 0;
				for (const auto& Opt : K.GetOpenRequest().Options)
				{
					if (Opt.Zone == EHeroKillCardZone::Hand) { HandTok = Opt.OpaqueToken; break; }
				}
				if (!TestTrue(TEXT("恢复后存在可选手牌令牌"), HandTok != 0ULL) || !K.SubmitDecision(Reply(K, 0, HandTok), Error)) return false;
				continue;
			}
			if (!TestTrue(TEXT("仅为监听确认窗口"), K.GetOpenFlowRequestKind() == R::WindowSkillConfirm)) return false;
			// M02 每批移牌均发布：仅在首张无懈已回收且 N03 尚未发布时挂起验收。
			const bool bTarget = !bSuspended && Chain != 0 && (Moment == M::M02
				? K.GetZones().GetDiscardPile() == TArray<int32>{2} && K.CountFactsByMoment(M::N03) == 0
				: K.GetPublishedFacts().Last().Moment == Moment);
			if (!bTarget)
			{
				if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
				continue;
			}
			bSuspended = true;
			const auto Child = Reply(K);
			const int32 AskedBefore = K.CountFactsByMoment(M::N02);
			const int32 DiscardBefore = K.GetZones().GetDiscardPile().Num();
			AddInfo(FString::Printf(TEXT("%s %s/%d 根 %llu 链 %llu 子窗 %llu 父 %llu 请求 %llu 席 %d 付款 %d 弃 %d 预算 %d/%d %s"),
				CardId, Moment == M::M02 ? TEXT("M02") : Moment == M::N03 ? TEXT("N03") : TEXT("N04"), Layers,
				Root, Chain, K.GetOpenRequestOwnerEventId(), K.GetTopFrameParentEventId(), Child.RequestSeq,
				Child.ResponderSeat, Paid, DiscardBefore, K.GetBudget().UsedCount, K.GetBudget().ReservedCount,
				*K.TestOnly_GetFrameStackSnapshot()));
			TestFalse(TEXT("挂起期间拒绝旧无懈号"), K.SubmitDecision(LastNullify, Error));
			auto Wrong = Child;
			Wrong.ResponderSeat = 1;
			TestFalse(TEXT("挂起期间拒绝错席"), K.SubmitDecision(Wrong, Error));
			auto Accept = Child;
			Accept.bAccept = true;
			if (!K.SubmitDecision(Accept, Error)) { AddError(Error); return false; }
			TestFalse(TEXT("恢复后拒绝旧子窗号"), K.SubmitDecision(Accept, Error));
			if (Moment == M::N04)
			{
				TestEqual(TEXT("N04 恢复不重开询问"), K.CountFactsByMoment(M::N02), AskedBefore);
			}
			else
			{
				TestTrue(TEXT("M02/N03 恢复从回合席 0 重问"), K.GetOpenFlowRequestKind() == R::NullifyRespond
					&& K.GetOpenRequest().ResponderSeat == 0 && K.GetOpenRequestOwnerEventId() == Chain);
				TestEqual(TEXT("恢复后不重复回收"), K.GetZones().GetDiscardPile().Num(), DiscardBefore);
			}
		}
		TestTrue(TEXT("29C-12 真实挂起且奇偶正确"), bSuspended && K.WasLastNullifyNegated() == bNegated
			&& K.CountFactsByMoment(M::N03) == Layers && K.CountFactsByMoment(M::N04) == 1
			&& !K.HasOpenRequest() && K.GetBudget().ReservedCount == 0
			&& K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Error));
		TestEqual(TEXT("29C-12 仅偶数层恢复后真正进入选牌"), bPickedAfterResume, !bNegated);
		if (CardId == Snatch)
		{
			TestEqual(TEXT("29C-12 探囊仅偶数层 M09=1"), K.CountFactsByMoment(M::M09), bNegated ? 0 : 1);
		}
		else
		{
			TestEqual(TEXT("29C-12 釜底弃牌含原牌/无懈/偶数被弃一牌"), K.GetZones().GetDiscardPile().Num(), Layers + 1 + (bNegated ? 0 : 1));
		}
	}
	return true;
}

#endif
