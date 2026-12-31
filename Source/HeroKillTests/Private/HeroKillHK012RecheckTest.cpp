// 职责：复核正式内核的阶段出口、摸牌耗尽、轮末进展与无懈响应选项。
// 依赖：沿用原 3C 测试的起局配置与应答构造。生命周期限编辑器自动化测试。
#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HKRecheckTests
{
	using M = EHKAtomicMoment;

	static FHKFlowListenerSpec MakeListener(int32 Seat, M Moment, const TCHAR *Name, EHKFlowListenerAction Action)
	{
		FHKFlowListenerSpec L;
		L.Registration.Category = EHKSourceCategory::Innate;
		L.Registration.OwnerSeat = Seat;
		L.Registration.SkillId = Name;
		L.Registration.HandlerId = FString(TEXT("EFF_")) + Name;
		L.Registration.ListenMoment = Moment;
		L.Registration.SubscriptionRelation =
		    Moment == M::C04 ? EHKSubscriptionRelation::Responder : EHKSubscriptionRelation::Actor;
		L.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		L.Registration.bMandatory = false;
		L.bAskConfirm = true;
		L.Action = Action;
		L.IntParam = 1;
		L.Tag = Name;
		return L;
	}

	static void CheckUnchanged(FAutomationTestBase &Test, const FHKBattleFlowKernel &K, const FHKBattleFlowKernel &Before)
	{
		Test.TestEqual(TEXT("拒绝或取消不移牌"), K.GetZones().GetLastMoveSeq(), Before.GetZones().GetLastMoveSeq());
		Test.TestTrue(TEXT("拒绝或取消保留各席手牌和牌堆"),
		              K.GetZones().GetHandCards(0) == Before.GetZones().GetHandCards(0) &&
		                  K.GetZones().GetHandCards(1) == Before.GetZones().GetHandCards(1) &&
		                  K.GetZones().GetDiscardPile() == Before.GetZones().GetDiscardPile() &&
		                  K.GetZones().GetDrawPile() == Before.GetZones().GetDrawPile());
		Test.TestEqual(TEXT("保留原请求"), K.GetOpenRequest().RequestSeq, Before.GetOpenRequest().RequestSeq);
		Test.TestEqual(TEXT("保留原游标"), K.TestOnly_GetFrameStackSnapshot(), Before.TestOnly_GetFrameStackSnapshot());
		Test.TestEqual(TEXT("保留预算"), K.GetBudget().UsedCount, Before.GetBudget().UsedCount);
		Test.TestEqual(TEXT("保留预留"), K.GetBudget().ReservedCount, Before.GetBudget().ReservedCount);
		Test.TestEqual(TEXT("事实无增量"), K.GetPublishedFacts().Num(), Before.GetPublishedFacts().Num());
		for (const auto &Inst : Before.GetRegistry().GetAllInstances())
		{
			const auto *Current = K.GetRegistry().FindInstance(Inst.SourceInstanceId);
			Test.TestTrue(TEXT("来源及额度不变"), Current && Current->UsedThisTurn == Inst.UsedThisTurn &&
			                                          Current->UsedThisMatch == Inst.UsedThisMatch &&
			                                          Current->bActive == Inst.bActive);
		}
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		{
			Test.TestEqual(TEXT("三流无额外消耗"), K.GetRng().GetStreamConsumedDraws(Stream),
			               Before.GetRng().GetStreamConsumedDraws(Stream));
		}
	}

	static FHKFlowDecisionSubmission MakeReply(const FHKBattleFlowKernel &K, bool bAccept);

	static bool FinishRound(FHKBattleFlowKernel &K, FString &Error)
	{
		const int32 Round = K.GetCompletedRounds();
		for (int32 Step = 0; Step < 30 && K.GetCompletedRounds() == Round && K.GetOutcome() == EHKBattleOutcome::InProgress;
		     ++Step)
		{
			if (K.HasOpenRequest())
			{
				if (!K.SubmitDecision(MakeReply(K, false), Error))
					return false;
				continue;
			}
			const bool bOk =
			    K.GetPhase() == EHeroKillTurnPhase::Play ? K.TryEndPlay(K.GetTurnOwnerSeat(), Error) : K.TryAdvancePhase(Error);
			if (!bOk)
				return false;
		}
		return K.GetCompletedRounds() == Round + 1;
	}

	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHeroKillDeckEntry MakeCard(const TCHAR *CardId, EHeroKillCardSuit Suit, int32 Rank)
	{
		FHeroKillDeckEntry E;
		E.CardId = CardId;
		E.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(Rank, E.Rank);
		E.Count = 1;
		return E;
	}

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 NumSeats, int32 OpeningCards,
	                                           const TArray<FHeroKillDeckEntry> &Entries)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningCards;
		Cfg.bStartInPlayPhase = true;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.Deck.DeckId = TEXT("DECK_HK012_3C");
		Cfg.Deck.Name = TEXT("HK012 3C D项夹具");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		Cfg.Deck.Entries = Entries;
		for (const auto &E : Entries)
		{
			Cfg.Deck.ExpectedTotalCount += E.Count;
		}
		for (int32 s = 0; s < NumSeats; ++s)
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

	static FHKFlowDecisionSubmission MakeReply(const FHKBattleFlowKernel &K, bool bAccept)
	{
		FHKFlowDecisionSubmission Sub;
		const auto &R = K.GetOpenRequest();
		Sub.BattleId = R.BattleId;
		Sub.RequestSeq = R.RequestSeq;
		Sub.ResponderSeat = R.ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = bAccept;
		return Sub;
	}
} // namespace HKRecheckTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReviewC04Options, "HeroKill.Recheck.C04Draw", HKRecheckTests::Flags)
bool FReviewC04Options::RunTest(const FString &Parameters)
{
	using namespace HKRecheckTests;
	const TArray<FHeroKillDeckEntry> Deck = {
	    MakeCard(TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 2),
	    MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 3),
	    MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
	    MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5),
	    MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 8),
	};
	auto Cfg = MakeConfig(120302ULL, 2, 2, Deck);
	Cfg.Listeners.Add(MakeListener(1, M::C04, TEXT("SK_3C_C04"), EHKFlowListenerAction::DrawCards));
	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err)))
		return false;
	const int32 TrickCard = K.GetZones().GetHandCards(0)[0];
	FHKTrickActionInput TIn;
	TIn.ActorSeat = 0;
	TIn.Kind = EHKTrickKind::NormalDiscardOrSteal;
	TIn.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
	TIn.BackingCardIds = {TrickCard};
	TIn.TargetSeats = {1};
	TIn.Amount = 1;
	uint64 Ev = 0ULL;
	if (!TestTrue(TEXT("发起拆迁"), K.TryBeginTrick(TIn, Ev, Err)))
		return false;
	// 先放行席 0 的 NullifyRespond
	if (!TestTrue(TEXT("席0无懈放弃"), K.SubmitDecision(MakeReply(K, false), Err)))
		return false;
	// 席 1 触发 C04 挂起（尚未开放 NullifyRespond）
	if (!TestTrue(TEXT("席1停在 C04 挂起窗"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm))
		return false;
	const uint64 C04Seq = K.GetOpenRequest().RequestSeq;
	if (!TestTrue(TEXT("接受 C04 恢复开放 NullifyRespond"), K.SubmitDecision(MakeReply(K, true), Err)))
		return false;
	if (!TestTrue(TEXT("恢复后进入席1 NullifyRespond"),
	              K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 1))
		return false;

	const auto S1 = K.BuildObserverView(1).VisibleRequest;
	TestTrue(TEXT("C04 恢复后私密请求号独立于公开 C04 序号"), S1.RequestSeq >= 1000001ULL && S1.RequestSeq != C04Seq);
	const auto Hand = K.BuildObserverView(1).ViewerHandEntityIds;
	TestEqual(TEXT("接受监听后手牌数"), Hand.Num(), 3);
	int32 NullifyCount = 0;
	int32 Last = INDEX_NONE;
	for (int32 Id : Hand)
	{
		if (K.GetZones().FindEntityCard(Id)->CardId == TEXT("CARD_NULLIFY"))
		{
			++NullifyCount;
			Last = Id;
		}
	}
	if (!TestEqual(TEXT("唯一原生牌可见"), S1.Options.Num(), 1))
		return false;
	TestEqual(TEXT("实体与手牌一致"), S1.Options[0].PublicEntityCardId, Last);
	TestEqual(TEXT("令牌按私密序号派生"), S1.Options[0].OpaqueToken, (S1.RequestSeq << 16) | 1ULL);
	TestTrue(TEXT("旁观者没有选项"), K.BuildObserverView(0).VisibleRequest.Options.IsEmpty());
	auto Sub = MakeReply(K, true);
	Sub.ChosenEntityCardId = Last;
	const auto Before = K;
	auto Bad = Sub;
	Bad.RequestSeq = C04Seq;
	TestFalse(TEXT("旧号拒绝"), K.SubmitDecision(Bad, Err));
	Bad = Sub;
	Bad.ResponderSeat = 0;
	TestFalse(TEXT("错席拒绝"), K.SubmitDecision(Bad, Err));
	CheckUnchanged(*this, K, Before);
	const bool Played = K.SubmitDecision(Sub, Err);
	AddInfo(FString::Printf(TEXT("手牌数 = %d 无懈实际张数 = %d 观察选项数 = %d 成功提交新牌 = %d"), Hand.Num(), NullifyCount,
	                        S1.Options.Num(), Played));
	TestTrue(TEXT("新摸无懈合法且被受理"), Played);
	TestEqual(TEXT("响应本人应能在列表中看到所有可用原生无懈"), S1.Options.Num(), NullifyCount);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReviewRoundProgress, "HeroKill.Recheck.RoundProgress", HKRecheckTests::Flags)
bool FReviewRoundProgress::RunTest(const FString &Parameters)
{
	using namespace HKRecheckTests;
	const TArray<FHeroKillDeckEntry> Deck = {MakeCard(TEXT("CARD_WEAPON"), EHeroKillCardSuit::Spade, 2),
	                                         MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 3)};
	for (int32 Mode = 0; Mode < 2; ++Mode)
	{
		auto Cfg = MakeConfig(120304ULL, 2, 1, Deck);
		Cfg.bStartInPlayPhase = false;
		Cfg.MaxRounds = 100;
		auto &W = Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"));
		W.bIsEquipment = true;
		W.Slot = EHeroKillEquipmentSlot::Weapon;
		W.AttackRange = 2;
		FHKBattleFlowKernel K;
		FString Err;
		if (!K.TryStart(Cfg, Err))
		{
			AddError(Err);
			return false;
		}
		int32 Plays = 0;
		for (int32 I = 0; I < 30 && K.GetCompletedRounds() == 0 && K.GetOutcome() == EHKBattleOutcome::InProgress; ++I)
		{
			if (K.GetPhase() == EHeroKillTurnPhase::Play)
			{
				const int32 Owner = K.GetTurnOwnerSeat();
				if (Mode && !Owner)
				{
					const int32 Id = K.GetZones().GetHandCards(0)[0];
					if (!K.TryPlayEquipment(0, Id, Err))
					{
						AddError(Err);
						return false;
					}
					TestEqual(TEXT("武器已入槽"), K.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), Id);
				}
				++Plays;
				if (!K.TryEndPlay(Owner, Err))
				{
					AddError(Err);
					return false;
				}
			}
			else if (!K.TryAdvancePhase(Err))
			{
				AddError(Err);
				return false;
			}
		}
		TestEqual(TEXT("两席都完成出牌阶段"), Plays, 2);
		TestEqual(TEXT("完整一轮"), K.GetCompletedRounds(), 1);
		AddInfo(FString::Printf(TEXT("装武器 = %d 双空 = %d 轮末耗尽判平 = %d"), Mode,
		                        K.GetZones().GetDrawPile().IsEmpty() && K.GetZones().GetDiscardPile().IsEmpty(),
		                        K.GetOutcome() == EHKBattleOutcome::DrawExhausted));
		if (Mode)
		{
			if (!TestTrue(TEXT("装备成功是移牌，本轮不应以零进展结束"), K.GetOutcome() == EHKBattleOutcome::InProgress))
				return false;
			TestTrue(TEXT("下一轮只轮转"), FinishRound(K, Err));
			TestEqual(TEXT("进展只保留一轮"), K.GetOutcome(), EHKBattleOutcome::DrawExhausted);
		}
		else
			TestTrue(TEXT("双空整轮无行动应判平"), K.GetOutcome() == EHKBattleOutcome::DrawExhausted);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReviewDiscard, "HeroKill.Recheck.DiscardExit", HKRecheckTests::Flags)
bool FReviewDiscard::RunTest(const FString &Parameters)
{
	using namespace HKRecheckTests;
	for (int32 Mode = 0; Mode < 5; ++Mode)
	{
		TArray<FHeroKillDeckEntry> Deck;
		for (int32 I = 1; I <= 12; ++I)
			Deck.Add(MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, I));
		auto Cfg = MakeConfig(120305ULL, 2, Mode ? 4 : 2, Deck);
		Cfg.bStartInPlayPhase = false;
		if (Mode == 2)
		{
			Cfg.Listeners.Add(MakeListener(0, M::T14, TEXT("SK_T14_WAIT"), EHKFlowListenerAction::SuspendConfirmOnly));
		}
		if (Mode >= 3)
		{
			auto L = MakeListener(0, M::T14, TEXT("SK_T14"),
			                      Mode == 3 ? EHKFlowListenerAction::DrawCards : EHKFlowListenerAction::DealSkillDamage);
			L.IntParam = Mode == 3 ? 1 : 4;
			Cfg.Listeners.Add(L);
			Cfg.Listeners.Add(MakeListener(0, M::T05, TEXT("SK_T05"), EHKFlowListenerAction::DrawCards));
		}
		FHKBattleFlowKernel K;
		FString Err;
		if (!K.TryStart(Cfg, Err))
		{
			AddError(Err);
			return false;
		}
		for (int32 Step = 0; Step < 4; ++Step)
		{
			if (!(Step == 3 ? K.TryEndPlay(0, Err) : K.TryAdvancePhase(Err)))
			{
				AddError(Err);
				return false;
			}
			if (K.HasOpenRequest() && !K.SubmitDecision(MakeReply(K, false), Err))
			{
				AddError(Err);
				return false;
			}
		}
		const int32 Before = K.GetPublishedFacts().Num();
		auto Hand = K.GetZones().GetHandCards(0);
		TestEqual(TEXT("弃牌阶段手数"), Hand.Num(), Mode ? 6 : 4);
		if (Mode)
		{
			const auto BeforeReject = K;
			TestFalse(TEXT("少弃一张拒绝"), K.TryDiscardForTurn(0, {Hand[0]}, Err));
			CheckUnchanged(*this, K, BeforeReject);
		}
		if (Mode ? !K.TryDiscardForTurn(0, {Hand[0], Hand[1]}, Err) : !K.TryAdvancePhase(Err))
		{
			AddError(Err);
			return false;
		}
		if (Mode >= 2)
		{
			TestTrue(TEXT("弃牌后挂起且仍在弃牌阶段"), K.HasOpenRequest() && K.GetPhase() == EHeroKillTurnPhase::Discard);
			const uint64 Root = K.GetBudget().ActiveRootEventId;
			const int32 PreviousT05 = K.CountFactsByMoment(M::T05);
			const int32 PreviousT06 = K.CountFactsByMoment(M::T06);
			TestEqual(TEXT("弃牌已落盘"), K.GetZones().GetDiscardPile().Num(), 2);
			TestFalse(TEXT("T14 等待仍无本阶段 T05"),
			          K.GetPublishedFacts().ContainsByPredicate([&](const auto &F)
			                                                    { return F.Moment == M::T05 && F.RootEventId == Root; }));
			if (!K.SubmitDecision(MakeReply(K, Mode >= 3), Err))
			{
				AddError(Err);
				return false;
			}
			if (Mode == 4)
			{
				for (int32 Attempt = 0; Attempt < 2 && K.HasOpenRequest(); ++Attempt)
				{
					if (!TestTrue(TEXT("等待救援"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue))
						return false;
					if (!K.SubmitDecision(MakeReply(K, false), Err))
					{
						AddError(Err);
						return false;
					}
				}
				TestEqual(TEXT("真人阵亡立即终局"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
				TestEqual(TEXT("终局无 T05"), K.CountFactsByMoment(M::T05), PreviousT05);
				TestEqual(TEXT("终局无 T06"), K.CountFactsByMoment(M::T06), PreviousT06);
				TestFalse(TEXT("终局清续点"), K.TestOnly_HasPendingContinuations() || K.HasOpenRequest());
				continue;
			}
			if (Mode == 3)
			{
				if (!TestTrue(TEXT("T05 再次挂起"), K.HasOpenRequest() && K.GetOpenRequest().PromptKey == TEXT("SK_T05")))
					return false;
				TestEqual(TEXT("T14 补摸后不重弃"), K.GetZones().GetHandCards(0).Num(), 5);
				TestEqual(TEXT("T05 仍在弃牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Discard);
				TestEqual(TEXT("同根预算"), K.GetBudget().ActiveRootEventId, Root);
				TestEqual(TEXT("T05 已发一次"), K.CountFactsByMoment(M::T05), PreviousT05 + 1);
				TestEqual(TEXT("T06 未提前"), K.CountFactsByMoment(M::T06), PreviousT06);
				if (!K.SubmitDecision(MakeReply(K, true), Err))
				{
					AddError(Err);
					return false;
				}
				TestEqual(TEXT("T05 监听真实补摸"), K.GetZones().GetHandCards(0).Num(), 6);
			}
		}
		int32 T14 = 0, T05 = 0, T06 = 0;
		const uint64 ExitRoot = K.GetPublishedFacts()[Before].RootEventId;
		for (int32 I = Before; I < K.GetPublishedFacts().Num(); ++I)
		{
			const auto M = K.GetPublishedFacts()[I].Moment;
			if (M == EHKAtomicMoment::T14 || M == EHKAtomicMoment::T05 || M == EHKAtomicMoment::T06)
			{
				const auto &Fact = K.GetPublishedFacts()[I];
				TestEqual(TEXT("退出沿用同一根"), Fact.RootEventId, ExitRoot);
				if (M != EHKAtomicMoment::T14)
					TestEqual(TEXT("阶段事件父链"), Fact.ParentEventId, ExitRoot);
				if (M == EHKAtomicMoment::T05)
					TestEqual(TEXT("T14 在前"), T14, Mode ? 1 : 0);
				if (M == EHKAtomicMoment::T06)
					TestEqual(TEXT("T05 在前"), T05, 1);
			}
			T14 += M == EHKAtomicMoment::T14;
			T05 += M == EHKAtomicMoment::T05;
			T06 += M == EHKAtomicMoment::T06;
		}
		AddInfo(FString::Printf(TEXT("弃牌模式 = %d T14 = %d T05 = %d T06 = %d 已进结束阶段 = %d"), Mode, T14, T05, T06,
		                        K.GetPhase() == EHeroKillTurnPhase::End));
		TestEqual(TEXT("正常弃牌批次"), T14, Mode ? 1 : 0);
		TestEqual(TEXT("实际弃牌阶段必须有一次阶段结束前"), T05, 1);
		TestEqual(TEXT("实际弃牌阶段必须有一次阶段结束后"), T06, 1);
		TestEqual(TEXT("实际进入结束阶段"), K.GetPhase(), EHeroKillTurnPhase::End);
		TestEqual(TEXT("无残留预留"), K.GetBudget().ReservedCount, 0);
		TestFalse(TEXT("无续点或请求"), K.TestOnly_HasPendingContinuations() || K.HasOpenRequest());
		TestTrue(TEXT("牌区守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReviewReshuffle, "HeroKill.Recheck.DrawDepletion", HKRecheckTests::Flags)
bool FReviewReshuffle::RunTest(const FString &Parameters)
{
	using namespace HKRecheckTests;
	const TCHAR *Expected[] = {TEXT(" D07(2) D06(0)"), TEXT(" D06(1) D07(1) D06(0)"), TEXT(" D08(2)"),
	                           TEXT(" D06(1) D07(2)"), TEXT(" D07(1) D06(1) D08(1)"), TEXT(" D06(1) D08(1)"),
	                           TEXT(" D06(0)"),        TEXT(" D06(1) D07(1) D06(0)")};
	for (int32 Mode = 0; Mode < 8; ++Mode)
	{
		TArray<FHeroKillDeckEntry> Deck;
		const int32 FirstPile = Mode == 6 ? 2 : Mode % 2;
		for (int32 I = 1; I <= 10 + FirstPile; ++I)
			Deck.Add(MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, I));
		auto Cfg = MakeConfig(120306ULL, 2, 4, Deck);
		Cfg.bStartInPlayPhase = false;
		const int32 Counts[] = {2, 1, 0, 2, 1, 2, 2, 1};
		const int32 Discards = Counts[Mode];
		Cfg.Deck.bAllowDiscardRecycle = Mode != 5;
		if (Mode == 7)
		{
			auto L = MakeListener(1, M::D06, TEXT("SK_EMPTY"), EHKFlowListenerAction::SuspendConfirmOnly);
			L.Registration.LimitPerTurn = 2;
			Cfg.Listeners.Add(L);
		}
		Cfg.Seats[0].MaxHp = Cfg.Seats[0].InitialHp = 6 - Discards;
		FHKBattleFlowKernel K;
		FString Err;
		if (!K.TryStart(Cfg, Err))
		{
			AddError(Err);
			return false;
		}
		auto Advance = [&]()
		{
			if (!K.TryAdvancePhase(Err))
			{
				AddError(Err);
				return false;
			}
			return true;
		};
		if (!Advance() || !Advance() || !Advance())
			return false;
		if (!K.TryEndPlay(0, Err))
		{
			AddError(Err);
			return false;
		}
		auto Hand = K.GetZones().GetHandCards(0);
		Hand.SetNum(Discards);
		if (Discards ? !K.TryDiscardForTurn(0, Hand, Err) : !K.TryAdvancePhase(Err))
		{
			AddError(Err);
			return false;
		}
		if (!Advance() || !Advance())
			return false;
		TestEqual(TEXT("第二席判定阶段"), K.GetTurnOwnerSeat(), 1);
		TestEqual(TEXT("摸堆初值"), K.GetZones().GetDrawPile().Num(), FirstPile);
		TestEqual(TEXT("弃堆初值"), K.GetZones().GetDiscardPile().Num(), Discards);
		const int32 Before = K.GetPublishedFacts().Num();
		const auto InitialHand = K.GetZones().GetHandCards(1);
		auto ExpectedOrder = K.GetZones().GetDrawPile();
		auto Rng = K.GetRng();
		if (FirstPile < 2 && Cfg.Deck.bAllowDiscardRecycle)
		{
			auto Recycled = K.GetZones().GetDiscardPile();
			for (int32 Index = Recycled.Num() - 1; Index > 0; --Index)
			{
				uint32 Other = 0;
				if (!Rng.GetShuffleStream().TryNextUniform(Index + 1, Other))
					return false;
				Recycled.Swap(Index, Other);
			}
			ExpectedOrder.Append(Recycled);
		}
		ExpectedOrder.SetNum(FMath::Min(2, ExpectedOrder.Num()));
		if (!Advance())
			return false;
		if (Mode == 7)
		{
			const auto Committed = K.GetZones().GetLastMoveSeq();
			const auto Root = K.GetBudget().ActiveRootEventId;
			for (int32 Turn = 0; Turn < 2; ++Turn)
			{
				if (!TestTrue(TEXT("同批每次转空均可应答"),
				              K.HasOpenRequest() && K.GetOpenRequest().PromptKey == TEXT("SK_EMPTY")))
					return false;
				TestEqual(TEXT("等待期间同根"), K.GetBudget().ActiveRootEventId, Root);
				TestEqual(TEXT("监听前整批已入手"), K.GetZones().GetHandCards(1).Num(), 6);
				TestEqual(TEXT("按次执行监听"), K.GetRegistry().GetAllInstances()[0].UsedThisTurn, Turn);
				if (!K.SubmitDecision(MakeReply(K, true), Err))
				{
					AddError(Err);
					return false;
				}
			}
			TestEqual(TEXT("两次监听分别扣次"), K.GetRegistry().GetAllInstances()[0].UsedThisTurn, 2);
			TestEqual(TEXT("恢复不重复移牌"), K.GetZones().GetLastMoveSeq(), Committed);
		}
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		{
			TestEqual(TEXT("预演和恢复不额外取数"), K.GetRng().GetStream(Stream).GetInternalState(),
			          Rng.GetStream(Stream).GetInternalState());
			TestEqual(TEXT("随机流精确消耗"), K.GetRng().GetStreamConsumedDraws(Stream), Rng.GetStreamConsumedDraws(Stream));
		}
		auto ExpectedHand = InitialHand;
		ExpectedHand.Append(ExpectedOrder);
		TestTrue(TEXT("按原牌顶和重洗顺序入手"), K.GetZones().GetHandCards(1) == ExpectedHand);
		TestTrue(TEXT("摸牌后守恒"), K.GetZones().VerifyConservation(Err));
		TestFalse(TEXT("摸牌回执已消费"), K.HasOpenRequest() || K.TestOnly_HasPendingContinuations());
		TestEqual(TEXT("摸牌无预留残余"), K.GetBudget().ReservedCount, 0);
		uint64 Batch = 0;
		int32 D04 = 0, D05 = 0;
		TSet<uint64> ExhaustionUnits;
		FString Sequence;
		int32 Exhaust = 0;
		for (int32 I = Before; I < K.GetPublishedFacts().Num(); ++I)
		{
			const auto &F = K.GetPublishedFacts()[I];
			if (F.Moment == M::D04)
			{
				Batch = F.BusinessBatchId;
				++D04;
			}
			if (F.Moment == M::D05)
			{
				++D05;
				TestTrue(TEXT("实得明细一致"), F.EntityCardIds == ExpectedOrder);
			}
			if (F.Moment == M::D06 || F.Moment == M::D07 || F.Moment == M::D08 || F.Moment == M::D05)
			{
				TestTrue(TEXT("同一非零摸牌批次"), Batch != 0 && F.BusinessBatchId == Batch);
			}
			if (F.Moment == M::D06)
			{
				TestEqual(TEXT("按耗尽机会计"), F.UnitKind, EHKUnitKind::PerOpportunity);
				ExhaustionUnits.Add(F.UnitIndex);
				++Exhaust;
				Sequence += FString::Printf(TEXT(" D06(%d)"), F.Amount);
			}
			if (F.Moment == EHKAtomicMoment::D07)
				Sequence += FString::Printf(TEXT(" D07(%d)"), F.Amount);
			if (F.Moment == EHKAtomicMoment::D08)
				Sequence += FString::Printf(TEXT(" D08(%d)"), F.Amount);
		}
		AddInfo(FString::Printf(TEXT("摸堆 = %d 弃堆 = %d 需求 = 2 实得 = %d 最终摸堆 = %d 事实 = %s"), FirstPile, Discards,
		                        K.GetZones().GetHandCards(1).Num() - 4, K.GetZones().GetDrawPile().Num(), *Sequence));
		TestEqual(TEXT("耗尽、回收与缺口精确顺序"), Sequence, FString(Expected[Mode]));
		TestEqual(TEXT("每次非空转空都应发布耗尽事实"), Exhaust, Mode == 2 ? 0 : (Mode == 1 || Mode == 7 ? 2 : 1));
		TestEqual(TEXT("耗尽机会不合并"), ExhaustionUnits.Num(), Exhaust);
		TestEqual(TEXT("一次摸前"), D04, 1);
		TestEqual(TEXT("一次摸后"), D05, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReviewRoundControls, "HeroKill.Recheck.RoundControls", HKRecheckTests::Flags)
bool FReviewRoundControls::RunTest(const FString &)
{
	using namespace HKRecheckTests;
	FString Err;
	const TArray<FHeroKillDeckEntry> Deck = {MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 2),
	                                         MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 3)};
	for (int32 Mode = 0; Mode < 5; ++Mode)
	{
		auto Cfg = MakeConfig(120310, 2, 1, Deck);
		Cfg.MaxRounds = 1;
		if (Mode == 1)
			Cfg.Deck.Entries[0].CardId = TEXT("CARD_IMPRISON");
		if (Mode == 2 || Mode == 3)
		{
			FHKActiveSkillSpec Skill;
			Skill.OwnerSeat = 0;
			Skill.SkillId = TEXT("SK_ROUND");
			Skill.CostDiscardCount = Mode == 2 ? 0 : 1;
			Cfg.ActiveSkills.Add(Skill);
			Cfg.Deck.bAllowDiscardRecycle = false;
		}
		FHKBattleFlowKernel K;
		if (!K.TryStart(Cfg, Err))
		{
			AddError(Err);
			return false;
		}
		const int32 Id = K.GetZones().GetHandCards(0)[0];
		if (Mode == 0)
		{
			FHKStrikeActionInput Strike;
			Strike.AttackerSeat = 0;
			Strike.TargetSeats = {1};
			Strike.BackingCardIds = {Id};
			const auto Before = K;
			TestTrue(TEXT("预演合法"), K.PreviewStrikeEligibility(Strike, Err));
			TestTrue(TEXT("设意图后取消"), K.TrySetStrikeIntent(Strike, Err) && K.TryCancelStrikeIntent(0, Err));
			TestFalse(TEXT("错席装备拒绝"), K.TryPlayEquipment(1, Id, Err));
			CheckUnchanged(*this, K, Before);
		}
		else if (Mode == 1)
		{
			if (!TestTrue(TEXT("真实放置延时"), K.TryPlaceDelayedTrick(0, 1, Id, TEXT("CARD_IMPRISON"), false, Err)))
				return false;
			TestTrue(TEXT("延时进入目标判定区"), K.GetZones().GetJudgmentCards(1).Contains(Id));
		}
		else if (Mode == 2 || Mode == 3)
		{
			TArray<int32> Cost;
			if (Mode == 3)
				Cost.Add(Id);
			if (!TestTrue(TEXT("主动技实际发动"), K.TryActivateActiveSkill(0, TEXT("SK_ROUND"), Cost, 0, Err)))
				return false;
			TestEqual(TEXT("主动摸牌零实得"), K.GetZones().GetHandCards(0).Num(), Mode == 2 ? 1 : 0);
			TestEqual(TEXT("真实费用牌数"), K.GetZones().GetDiscardPile().Num(), Cost.Num());
			TestEqual(TEXT("主动技消耗额度"), K.GetRegistry().GetAllInstances()[0].UsedThisTurn, 1);
		}
		else
		{
			FHKFlowTurnStatus Status;
			Status.OwnerSeat = 0;
			Status.StatusId = TEXT("STATUS_ROUND");
			TestTrue(TEXT("施加持续状态"), K.TryAddTurnStatus(Status, Err));
		}
		if (!TestTrue(TEXT("走完当前轮"), FinishRound(K, Err)))
		{
			AddError(Err);
			return false;
		}
		TestEqual(TEXT("双空耗尽先于轮限，真实变化保留到轮末"), K.GetOutcome(),
		          Mode == 0 || Mode == 2 ? EHKBattleOutcome::DrawExhausted : EHKBattleOutcome::DrawRoundLimit);
		TestTrue(TEXT("轮末守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReviewC04Payment, "HeroKill.Recheck.C04Payment", HKRecheckTests::Flags)
bool FReviewC04Payment::RunTest(const FString &)
{
	using namespace HKRecheckTests;
	FString Err;
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		const TArray<FHeroKillDeckEntry> Deck = {
		    MakeCard(TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 2),
		    MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 3),
		    MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
		    MakeCard(Mode != 1 ? TEXT("CARD_NULLIFY") : TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5),
		    MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8),
		};
		auto Cfg = MakeConfig(120311, 2, 2, Deck);
		auto L = MakeListener(1, M::C04, TEXT("SK_C04_COST"), EHKFlowListenerAction::DrawCards);
		L.bRequireDiscardCost = true;
		L.Registration.LimitPerTurn = 1;
		Cfg.Listeners.Add(L);
		if (Mode == 2)
		{
			auto &Auth = Cfg.AuthSources.AddDefaulted_GetRef();
			Auth.OwnerSeat = 1;
			Auth.Category = EHKSourceCategory::Innate;
			Auth.Channel = EHKSourceChannel::Active;
			Auth.SkillId = TEXT("SK_CONVERT");
			Auth.HandlerId = TEXT("AUTH_CONVERT");
			Auth.bAllowVirtualConvert = true;
			Auth.AllowedAuthPurposes = {EHKSourceAuthPurpose::NullifyResponse};
			Auth.AllowedAuthRoles = {EHKCardRole::Nullify};
			Auth.AllowedEffectiveCardIds = {TEXT("CARD_NULLIFY")};
			Auth.LimitPerTurn = 1;
		}
		FHKBattleFlowKernel K;
		if (!K.TryStart(Cfg, Err))
		{
			AddError(Err);
			return false;
		}
		const auto Hand = K.GetZones().GetHandCards(1);
		FHKTrickActionInput Trick;
		Trick.ActorSeat = 0;
		Trick.Kind = EHKTrickKind::NormalDiscardOrSteal;
		Trick.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
		Trick.BackingCardIds = {K.GetZones().GetHandCards(0)[0]};
		Trick.TargetSeats = {1};
		Trick.Amount = 1;
		uint64 Event = 0;
		if (!K.TryBeginTrick(Trick, Event, Err) || !K.SubmitDecision(MakeReply(K, false), Err))
		{
			AddError(Err);
			return false;
		}
		if (!TestTrue(TEXT("监听待付费"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm))
			return false;
		auto Pay = MakeReply(K, true);
		Pay.ChosenEntityCardId = Hand[0];
		if (!K.SubmitDecision(Pay, Err))
		{
			AddError(Err);
			return false;
		}
		if (!TestTrue(TEXT("费用结清后询问"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond))
			return false;
		const auto Options = K.BuildObserverView(1).VisibleRequest.Options;
		TestEqual(TEXT("离手后只保留合法原生牌"), Options.Num(), Mode == 1 ? 0 : 1);
		if (!Options.IsEmpty())
			TestEqual(TEXT("保留第二张"), Options[0].PublicEntityCardId, Hand[1]);
		TestTrue(TEXT("费用已弃且未重复支付"), K.GetZones().GetDiscardPile().Contains(Hand[0]));
		const auto Before = K;
		auto Response = MakeReply(K, true);
		Response.ChosenEntityCardId = Hand[0];
		TestFalse(TEXT("已离手的实体拒绝"), K.SubmitDecision(Response, Err));
		Response.ChosenEntityCardId = Hand[1];
		if (Mode == 1)
			TestFalse(TEXT("非原生牌无授权拒绝"), K.SubmitDecision(Response, Err));
		if (Mode == 2)
		{
			const auto &Auth = K.GetRegistry().GetAllInstances().Last();
			Response.bUseVirtualConvert = true;
			Response.ChosenActionKey = Auth.Spec.SkillId;
			Response.ChosenSourceInstanceId = Auth.SourceInstanceId;
			Response.ChosenSourceGeneration = Auth.SourceGeneration + 1;
			TestFalse(TEXT("错误授权世代拒绝"), K.SubmitDecision(Response, Err));
			Response.ChosenSourceGeneration = Auth.SourceGeneration;
			// 无懈请求沿用原生提交策略，有效来源也不能改写本次响应类别。
			TestFalse(TEXT("有转化来源仍拒绝无懈转化声明"), K.SubmitDecision(Response, Err));
			Response = MakeReply(K, true);
			Response.ChosenEntityCardId = Hand[1];
		}
		CheckUnchanged(*this, K, Before);
		if (Mode == 1)
			Response = MakeReply(K, false);
		if (!TestTrue(TEXT("原号合法重提"), K.SubmitDecision(Response, Err)))
		{
			AddError(Err);
			return false;
		}
		if (Mode == 2)
			TestEqual(TEXT("原生提交不扣转化次数"), K.GetRegistry().GetAllInstances().Last().UsedThisTurn, 0);
		TestTrue(TEXT("应答后守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReviewExitControls, "HeroKill.Recheck.ExitControls", HKRecheckTests::Flags)
bool FReviewExitControls::RunTest(const FString &)
{
	using namespace HKRecheckTests;
	FString Err;
	for (bool bSkip : {true, false})
	{
		TArray<FHeroKillDeckEntry> Deck;
		for (int32 I = 1; I <= 12; ++I)
			Deck.Add(MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, I));
		auto Cfg = MakeConfig(120312, 2, 4, Deck);
		Cfg.MaxRounds = 1;
		if (!bSkip)
			Cfg.Listeners.Add(MakeListener(0, M::T05, TEXT("SK_BUDGET"), EHKFlowListenerAction::SuspendConfirmOnly));
		FHKBattleFlowKernel K;
		if (!K.TryStart(Cfg, Err))
		{
			AddError(Err);
			return false;
		}
		if (bSkip && !K.ScheduleSkipPhase(0, EHeroKillTurnPhase::Discard, Err))
			return false;
		if (!K.TryEndPlay(0, Err))
		{
			AddError(Err);
			return false;
		}
		if (bSkip)
		{
			TestEqual(TEXT("跳过弃牌进入结束"), K.GetPhase(), EHeroKillTurnPhase::End);
			TestEqual(TEXT("跳过一次"), K.CountFactsByMoment(M::T07), 1);
			TestEqual(TEXT("只有出牌阶段退出"), K.CountFactsByMoment(M::T05), 1);
			TestEqual(TEXT("只有出牌阶段结束"), K.CountFactsByMoment(M::T06), 1);
			TestEqual(TEXT("跳过不弃牌"), K.CountFactsByMoment(M::T14), 0);
		}
		else
		{
			if (!K.SubmitDecision(MakeReply(K, false), Err) || !K.TestOnly_SetMaxRootBudget(1, Err))
				return false;
			TestFalse(TEXT("预算不足拒绝推进"), K.TryAdvancePhase(Err));
			TestEqual(TEXT("预算超限独立故障"), K.GetOutcome(), EHKBattleOutcome::Faulted);
			TestEqual(TEXT("无平局事件"), K.CountFactsByMoment(M::G07), 0);
			TestFalse(TEXT("故障清理"), K.HasOpenRequest() || K.TestOnly_HasPendingContinuations());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReviewSettlementDraw, "HeroKill.Recheck.SettlementDraw", HKRecheckTests::Flags)
bool FReviewSettlementDraw::RunTest(const FString &)
{
	using namespace HKRecheckTests;
	FString Err;
	for (bool bHarvest : {true, false})
	{
		TArray<FHeroKillDeckEntry> Deck;
		for (int32 I = 1; I <= 9; ++I)
			Deck.Add(MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, I));
		if (bHarvest)
			Deck[1].CardId = TEXT("CARD_HARVEST");
		auto Cfg = MakeConfig(120313, 2, 4, Deck);
		Cfg.Seats[0].InitialHp = 3;
		auto Replace = MakeListener(1, M::D01, TEXT("SK_REPLACE"), EHKFlowListenerAction::ReplaceNormalDraw);
		Replace.Registration.bMandatory = true;
		Replace.bAskConfirm = false;
		Cfg.Listeners.Add(Replace);
		if (!bHarvest)
		{
			auto &Auth = Cfg.AuthSources.AddDefaulted_GetRef();
			Auth.Category = EHKSourceCategory::Innate;
			Auth.OwnerSeat = 1;
			Auth.SkillId = TEXT("SK_ASSIGN");
			Auth.HandlerId = TEXT("AUTH_ASSIGN");
			Auth.Channel = EHKSourceChannel::Active;
			Auth.bAllowZeroBacking = true;
			Auth.AllowedAuthPurposes = {EHKSourceAuthPurpose::SpecialDirectAssign};
			Auth.bSingleUseOpportunity = true;
			Auth.MaxAssignDrawCount = 2;
			Auth.BoundTurnNumber = 2;
		}
		FHKBattleFlowKernel K;
		if (!K.TryStart(Cfg, Err))
		{
			AddError(Err);
			return false;
		}
		if (!K.TryEndPlay(0, Err))
			return false;
		const int32 Discard = K.GetZones().GetHandCards(0)[0];
		if (!K.TryDiscardForTurn(0, {Discard}, Err) || !K.TryAdvancePhase(Err) || !K.TryAdvancePhase(Err))
			return false;
		for (int32 Step = 0; Step < 2; ++Step)
		{
			if (!K.TryAdvancePhase(Err)) { AddError(Err); return false; }
		}
		if (!TestEqual(TEXT("进入第二席出牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Play)) return false;
		if (!TestEqual(TEXT("暂存前牌顶一张"), K.GetZones().GetDrawPile().Num(), 1))
			return false;
		const int32 Top = K.GetZones().GetDrawPile()[0];
		const int32 Before = K.GetPublishedFacts().Num();
		uint64 Event = 0;
		if (bHarvest)
		{
			FHKTrickActionInput In;
			In.Kind = EHKTrickKind::Harvest;
			In.ActorSeat = 1;
			In.EffectiveCardId = TEXT("CARD_HARVEST");
			In.BackingCardIds = {K.GetZones().GetHandCards(1)[0]};
			In.TargetSeats = {1, 0};
			In.Amount = 1;
			if (!K.TryBeginTrick(In, Event, Err))
			{
				AddError(Err);
				return false;
			}
			TestTrue(TEXT("公开池顺序"), K.GetActiveHarvestPool() == TArray<int32>{Top, Discard});
		}
		else
		{
			FHKSpecialInteractionInput In;
			In.Kind = EHKSpecialInteractionKind::DirectAssignDraw;
			In.ActorSeat = 1;
			In.DrawCount = 2;
			In.SourceKey = TEXT("SK_ASSIGN");
			const auto &Auth = K.GetRegistry().GetAllInstances().Last();
			In.SourceInstanceId = Auth.SourceInstanceId;
			In.SourceGeneration = Auth.SourceGeneration;
			if (!K.TryBeginSpecialInteraction(In, Event, Err))
			{
				AddError(Err);
				return false;
			}
			TestTrue(TEXT("私密暂存归属"), K.GetZones().GetSettlementCardsByEvent(Event) == TArray<int32>{Top, Discard});
			TestTrue(TEXT("旁观者无分配选项"), K.BuildObserverView(0).VisibleRequest.Options.IsEmpty());
		}
		TArray<int32> Gaps;
		int32 BeforeDraw = 0;
		for (int32 I = Before; I < K.GetPublishedFacts().Num(); ++I)
		{
			const auto &F = K.GetPublishedFacts()[I];
			if (F.Moment == M::D06)
				Gaps.Add(F.Amount);
			if (F.Moment == M::D07)
				TestEqual(TEXT("重洗在两次转空之间"), Gaps.Num(), 1);
			if (F.Moment == M::D04)
				++BeforeDraw;
			TestFalse(TEXT("暂存无普通摸后或入手"), F.Moment == M::D05 || F.Moment == M::M11 || F.Moment == M::M12);
		}
		TestTrue(TEXT("两段剩余需求"), Gaps == TArray<int32>{1, 0});
		TestEqual(TEXT("暂存仅舍身发摸前"), BeforeDraw, bHarvest ? 0 : 1);
		TestTrue(TEXT("暂存守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReviewC04Privacy, "HeroKill.Recheck.C04Privacy", HKRecheckTests::Flags)
bool FReviewC04Privacy::RunTest(const FString &)
{
	using namespace HKRecheckTests;
	FString Err;
	FHKBattleFlowKernel Games[2];
	for (int32 I = 0; I < 2; ++I)
	{
		const TArray<FHeroKillDeckEntry> Deck = {
		    MakeCard(TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 2),
		    MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 3),
		    MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Club, 4),
		    MakeCard(I == 0 ? TEXT("CARD_NULLIFY") : TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8),
		};
		auto Cfg = MakeConfig(120314, 3, 1, Deck);
		Cfg.Listeners.Add(MakeListener(1, M::C04, TEXT("SK_C04"), EHKFlowListenerAction::DrawCards));
		auto &K = Games[I];
		if (!K.TryStart(Cfg, Err))
			return false;
		FHKTrickActionInput In;
		In.Kind = EHKTrickKind::NormalDiscardOrSteal;
		In.ActorSeat = 0;
		In.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
		In.BackingCardIds = {K.GetZones().GetHandCards(0)[0]};
		In.TargetSeats = {1};
		In.Amount = 1;
		uint64 Event = 0;
		if (!K.TryBeginTrick(In, Event, Err) || !K.SubmitDecision(MakeReply(K, true), Err))
		{
			AddError(Err);
			return false;
		}
		if (!TestTrue(TEXT("公开条件下照常询问"), K.GetOpenRequest().ResponderSeat == 1))
			return false;
		TestEqual(TEXT("本人见摸入结果"), K.BuildObserverView(1).VisibleRequest.Options.Num(), 1 - I);
	}
	for (int32 Seat : {0, 2})
	{
		const auto A = Games[0].BuildObserverView(Seat);
		const auto B = Games[1].BuildObserverView(Seat);
		TestTrue(TEXT("旁观者视图一致"), A.VisibleLogs == B.VisibleLogs && A.ViewerHandEntityIds == B.ViewerHandEntityIds &&
		                                     A.HandCountsBySeat == B.HandCountsBySeat && A.OpenRequestSeq == B.OpenRequestSeq &&
		                                     A.VisibleRequest.Options.IsEmpty() && B.VisibleRequest.Options.IsEmpty());
	}
	for (auto &K : Games)
	{
		if (!K.SubmitDecision(MakeReply(K, false), Err))
			return false;
		if (!TestTrue(TEXT("下一席仍获无懈询问"), K.GetOpenRequest().ResponderSeat == 2 && K.GetOpenRequest().Options.Num() == 1))
			return false;
	}
	const auto A = Games[0].BuildObserverView(2);
	const auto B = Games[1].BuildObserverView(2);
	TestTrue(TEXT("后席序号和令牌一致"), A.OpenRequestSeq == B.OpenRequestSeq && A.VisibleLogs == B.VisibleLogs &&
	                                         A.VisibleRequest.Options[0].OpaqueToken == B.VisibleRequest.Options[0].OpaqueToken);
	return true;
}
#endif
