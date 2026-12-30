// 版权与工程归属：HeroKill
// 职责：HK-CORE-012 2A 专项正反例（正常摸二、无中生有统一异步摸牌 D04、M11→M12→M06→D05 顺序、替代/抵消无 D04、双空零张、跨重洗同批与原例 56 写后故障传播）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，不触碰正式牌/将/印资产。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK012Draw2ATests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeBaseConfig(uint64 Id, int32 OpeningCards, int32 DeckCount, bool bStartInPlay, bool bAllowRecycle = true, const FString& ExtraCardId = TEXT("CARD_OTHER"))
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningCards;
		Cfg.bStartInPlayPhase = bStartInPlay;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.Deck.DeckId = TEXT("DECK_HK012_2A");
		Cfg.Deck.Name = TEXT("HK012 2A 摸牌顺序夹具");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = bAllowRecycle;
		for (int32 i = 0; i < DeckCount; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = ExtraCardId;
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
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

	static FHKFlowListenerSpec MakeConfirmListener(int32 OwnerSeat, const FString& SkillId, EHKAtomicMoment Moment)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = OwnerSeat;
		Spec.Registration.SkillId = SkillId;
		Spec.Registration.HandlerId = TEXT("EFF_PROBE");
		Spec.Registration.ListenMoment = Moment;
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.bMandatory = false;
		Spec.bAskConfirm = true;
		Spec.Action = EHKFlowListenerAction::DrawCards;
		Spec.IntParam = 0;
		return Spec;
	}

	static FHKFlowListenerSpec MakeReplaceDrawListener(int32 OwnerSeat, const FString& SkillId)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = OwnerSeat;
		Spec.Registration.SkillId = SkillId;
		Spec.Registration.HandlerId = TEXT("EFF_REPLACE_DRAW");
		Spec.Registration.ListenMoment = EHKAtomicMoment::D01;
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.bMandatory = true;
		Spec.Action = EHKFlowListenerAction::ReplaceNormalDraw;
		return Spec;
	}

	static bool AdvanceFromStartToDraw(FHKBattleFlowKernel& K, FString& Err)
	{
		// Start -> Judgment；随后一次 TryAdvancePhase 会进入 Draw 并在 D04 处挂起或完成摸牌
		while (K.GetPhase() == EHeroKillTurnPhase::Start && !K.HasOpenRequest() && K.GetOutcome() == EHKBattleOutcome::InProgress)
		{
			if (!K.TryAdvancePhase(Err)) return false;
		}
		return K.GetPhase() == EHeroKillTurnPhase::Judgment;
	}

	static int32 FindFirstFactIndex(const TArray<FHKAtomicFactRecord>& Facts, EHKAtomicMoment Moment, int32 StartIdx = 0)
	{
		for (int32 i = StartIdx; i < Facts.Num(); ++i)
		{
			if (Facts[i].Moment == Moment) return i;
		}
		return INDEX_NONE;
	}

	static bool CheckOrderAndBatch(
		FAutomationTestBase& Test,
		const TCHAR* Label,
		const TArray<FHKAtomicFactRecord>& Facts,
		int32 StartIdx,
		const TArray<int32>& ExpectedDrawnIds,
		bool bExpectD06 = false,
		bool bExpectD07 = false)
	{
		const int32 IdxD04 = FindFirstFactIndex(Facts, EHKAtomicMoment::D04, StartIdx);
		const int32 IdxD05 = FindFirstFactIndex(Facts, EHKAtomicMoment::D05, StartIdx);
		if (!Test.TestTrue(*FString::Printf(TEXT("%s_存在D04与D05"), Label), IdxD04 != INDEX_NONE && IdxD05 != INDEX_NONE))
		{
			return false;
		}
		const FHKAtomicFactRecord& FD04 = Facts[IdxD04];
		const FHKAtomicFactRecord& FD05 = Facts[IdxD05];
		Test.TestEqual(*FString::Printf(TEXT("%s_D04为PerBatch"), Label), static_cast<int32>(FD04.UnitKind), static_cast<int32>(EHKUnitKind::PerBatch));
		Test.TestEqual(*FString::Printf(TEXT("%s_D05为PerBatch"), Label), static_cast<int32>(FD05.UnitKind), static_cast<int32>(EHKUnitKind::PerBatch));
		Test.TestTrue(*FString::Printf(TEXT("%s_D04与D05共享非零BatchId"), Label), FD04.BusinessBatchId != 0ULL && FD04.BusinessBatchId == FD05.BusinessBatchId && FD04.UnitIndex == FD04.BusinessBatchId && FD05.UnitIndex == FD05.BusinessBatchId);

		int32 IdxM11First = INDEX_NONE;
		int32 IdxM11Second = INDEX_NONE;
		int32 IdxM12 = INDEX_NONE;
		int32 IdxM06 = INDEX_NONE;
		int32 IdxD06 = INDEX_NONE;
		int32 IdxD07 = INDEX_NONE;
		for (int32 i = IdxD04 + 1; i < Facts.Num(); ++i)
		{
			const auto& F = Facts[i];
			if (F.BusinessBatchId != FD04.BusinessBatchId) continue;
			if (F.Moment == EHKAtomicMoment::D06 && IdxD06 == INDEX_NONE) IdxD06 = i;
			if (F.Moment == EHKAtomicMoment::D07 && IdxD07 == INDEX_NONE) IdxD07 = i;
			if (F.Moment == EHKAtomicMoment::M11)
			{
				if (IdxM11First == INDEX_NONE) IdxM11First = i;
				else if (IdxM11Second == INDEX_NONE) IdxM11Second = i;
			}
			if (F.Moment == EHKAtomicMoment::M12 && IdxM12 == INDEX_NONE) IdxM12 = i;
			if (F.Moment == EHKAtomicMoment::M06 && IdxM06 == INDEX_NONE) IdxM06 = i;
		}
		if (bExpectD06) Test.TestTrue(*FString::Printf(TEXT("%s_同批含D06"), Label), IdxD06 > IdxD04 && IdxD06 < IdxD05);
		if (bExpectD07) Test.TestTrue(*FString::Printf(TEXT("%s_同批含D07"), Label), IdxD07 > IdxD04 && IdxD07 < IdxD05);
		if (ExpectedDrawnIds.Num() >= 2)
		{
			Test.TestTrue(*FString::Printf(TEXT("%s_顺序为M11A_M11B_M12_M06_D05"), Label),
				IdxM11First > IdxD04 && IdxM11Second > IdxM11First && IdxM12 > IdxM11Second && IdxM06 > IdxM12 && IdxD05 > IdxM06);
			if (IdxM11First != INDEX_NONE && IdxM11Second != INDEX_NONE && IdxM12 != INDEX_NONE)
			{
				Test.TestEqual(*FString::Printf(TEXT("%s_M11A实体匹配"), Label), Facts[IdxM11First].EntityCardIds, TArray<int32>{ ExpectedDrawnIds[0] });
				Test.TestEqual(*FString::Printf(TEXT("%s_M11B实体匹配"), Label), Facts[IdxM11Second].EntityCardIds, TArray<int32>{ ExpectedDrawnIds[1] });
				Test.TestEqual(*FString::Printf(TEXT("%s_M12有序明细匹配"), Label), Facts[IdxM12].EntityCardIds, ExpectedDrawnIds);
				Test.TestEqual(*FString::Printf(TEXT("%s_D05实得张数"), Label), FD05.Amount, ExpectedDrawnIds.Num());
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012NormalDraw2ATest, "HeroKill.HK012.2A.NormalDrawD04OrderAndReceipt", HK012Draw2ATests::Flags)
bool FHK012NormalDraw2ATest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 正常摸二：D04 等待时未抽牌，M11(A) 等待时两牌已入手且后续监听未执行，完整顺序 M11(A)→M11(B)→M12→M06→D05(2)
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12001ULL, 1, 8, false);
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_D04_HOLD"), EHKAtomicMoment::D04));
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_M11_HOLD"), EHKAtomicMoment::M11));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("正常摸二开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("推进至摸牌阶段"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		const int32 TopA = K.GetZones().GetDrawPile()[0];
		const int32 TopB = K.GetZones().GetDrawPile()[1];
		const int32 FactsBefore = K.GetPublishedFacts().Num();
		TestTrue(TEXT("推进摸牌阶段挂起于D04"), K.TryAdvancePhase(Err) && K.HasOpenRequest());
		TestEqual(TEXT("D04等待时手牌未变"), K.GetZones().GetHandCards(0).Num(), HandBefore);
		TestEqual(TEXT("D04等待时牌堆未减"), K.GetZones().GetDrawPile().Num(), PileBefore);
		TestEqual(TEXT("D04等待时无M11"), K.CountFactsByMoment(EHKAtomicMoment::M11), 0);
		TestEqual(TEXT("D04等待时无D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestEqual(TEXT("D04恰1次"), K.CountFactsByMoment(EHKAtomicMoment::D04), 1);

		TestTrue(TEXT("确认D04后挂起于首张M11"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.HasOpenRequest());
		TestEqual(TEXT("首张M11等待时两牌已入手"), K.GetZones().GetHandCards(0).Num(), HandBefore + 2);
		TestTrue(TEXT("确认D04后不再重复发D04"), K.CountFactsByMoment(EHKAtomicMoment::D04) == 1);
		TestTrue(TEXT("首张M11等待时后续M11仍待执行"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.HasOpenRequest());
		TestTrue(TEXT("第二张M11确认后全部结清"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && !K.HasOpenRequest());
		HK012Draw2ATests::CheckOrderAndBatch(*this, TEXT("正常摸二"), K.GetPublishedFacts(), FactsBefore, { TopA, TopB });
	}

	// 2. 替代原摸牌请求：D02 替代后无 D04、无 D05
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12002ULL, 1, 8, false);
		Cfg.Listeners.Add(HK012Draw2ATests::MakeReplaceDrawListener(0, TEXT("SK_012_REPLACE_D01")));
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_D04_HOLD"), EHKAtomicMoment::D04));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("替代局开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("替代局推进至摸牌"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		TestTrue(TEXT("替代后正常结束且不挂D04"), K.TryAdvancePhase(Err) && !K.HasOpenRequest());
		TestEqual(TEXT("替代后有D02"), K.CountFactsByMoment(EHKAtomicMoment::D02), 1);
		TestEqual(TEXT("替代后无D04"), K.CountFactsByMoment(EHKAtomicMoment::D04), 0);
		TestEqual(TEXT("替代后无D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
	}

	// 3. 合法双空零张：发 D04、无获得、有 D08、完成一次且非故障
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12003ULL, 1, 2, false);
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_D04_HOLD"), EHKAtomicMoment::D04));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("双空局开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("双空局推进至摸牌"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		TestEqual(TEXT("双空前牌堆弃牌均空"), K.GetZones().GetDrawPile().Num() + K.GetZones().GetDiscardPile().Num(), 0);
		TestTrue(TEXT("双空局挂起于D04"), K.TryAdvancePhase(Err) && K.HasOpenRequest());
		TestTrue(TEXT("双空局恢复完成且无故障"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.GetOutcome() == EHKBattleOutcome::InProgress && !K.HasOpenRequest());
		TestEqual(TEXT("双空零张无M11"), K.CountFactsByMoment(EHKAtomicMoment::M11), 0);
		TestEqual(TEXT("双空零张无M12"), K.CountFactsByMoment(EHKAtomicMoment::M12), 0);
		TestEqual(TEXT("双空零张有D08"), K.CountFactsByMoment(EHKAtomicMoment::D08), 1);
		TestEqual(TEXT("双空零张D05恰1次"), K.CountFactsByMoment(EHKAtomicMoment::D05), 1);
	}

	// 4. 跨重洗单批：牌堆 1 张 + 弃牌堆 3 张摸 2 张，只算 1 批且含 D06/D07
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12004ULL, 2, 5, false, true);
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_D04_HOLD"), EHKAtomicMoment::D04));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("跨重洗局开局"), K.TryStart(Cfg, Err))) return false;
		// 把席 1 的 2 张手牌移入弃牌堆，使牌堆余 1、弃牌余 2
		const auto Hand1 = K.GetZones().GetHandCards(1);
		for (int32 CId : Hand1)
		{
			TestTrue(TEXT("移牌入弃牌堆"), K.TestOnly_MoveCardDirect(CId, FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
		if (!TestTrue(TEXT("跨重洗推进至摸牌"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		const int32 FactsBefore = K.GetPublishedFacts().Num();
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("跨重洗挂起D04"), K.TryAdvancePhase(Err) && K.HasOpenRequest());
		TestTrue(TEXT("跨重洗确认D04完成"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && !K.HasOpenRequest());
		const auto Hand0After = K.GetZones().GetHandCards(0);
		TestEqual(TEXT("跨重洗实得2张"), Hand0After.Num() - Hand0Before, 2);
		const TArray<int32> Drawn = { Hand0After[Hand0After.Num() - 2], Hand0After[Hand0After.Num() - 1] };
		HK012Draw2ATests::CheckOrderAndBatch(*this, TEXT("跨重洗摸二"), K.GetPublishedFacts(), FactsBefore, Drawn, true, true);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012Wuzhong2ATest, "HeroKill.HK012.2A.WuzhongD04OrderNoReNullifyAndCancel", HK012Draw2ATests::Flags)
bool FHK012Wuzhong2ATest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 无妙计未抵消无中生有：D04等待未抽牌，恢复后 M11→M12→M06→D05 且不再开第二次无懈，两窗父事件一致
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12011ULL, 1, 8, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_NULLIFY");
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_WZ_D04"), EHKAtomicMoment::D04));
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_WZ_M11"), EHKAtomicMoment::M11));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("无中局开局"), K.TryStart(Cfg, Err))) return false;
		const int32 WzCard = K.GetZones().GetHandCards(0)[0];
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		const int32 TopA = K.GetZones().GetDrawPile()[0];
		const int32 TopB = K.GetZones().GetDrawPile()[1];
		const int32 FactsBefore = K.GetPublishedFacts().Num();
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDraw; In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In.BackingCardIds = { WzCard }; In.TargetSeats = { 0 }; In.Amount = 2; In.bCanBeNullified = true;
		uint64 RootEv = 0ULL;
		TestTrue(TEXT("无中生有先挂无懈"), K.TryBeginTrick(In, RootEv, Err) && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond);
		TestEqual(TEXT("无懈阶段无D04"), K.CountFactsByMoment(EHKAtomicMoment::D04), 0);
		TestTrue(TEXT("放弃无懈后挂D04"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.HasOpenRequest());
		TestEqual(TEXT("无中D04等待时未抽牌"), K.GetZones().GetDrawPile().Num(), PileBefore);
		TestEqual(TEXT("无中D04等待时无D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestTrue(TEXT("无中确认D04后挂起首张M11"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.HasOpenRequest());
		TestTrue(TEXT("无中确认首张M11后挂起次张M11"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.HasOpenRequest());
		TestTrue(TEXT("无中确认次张M11后全部结清"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && !K.HasOpenRequest());
		TestEqual(TEXT("无中仅开一次无懈询问N02"), K.CountFactsByMoment(EHKAtomicMoment::N02), 1);
		HK012Draw2ATests::CheckOrderAndBatch(*this, TEXT("无中生有"), K.GetPublishedFacts(), FactsBefore, { TopA, TopB });
		// 校验备注1：D04 与后窗的 Q02 父事件均指向同一个 TrickResolve 帧事件号（由 NullifyChain 的 Q02 父事件取出）。
		uint64 TrickFrameEv = 0ULL;
		TArray<uint64> WinParents;
		for (const auto& A : K.GetAuditRecords())
		{
			if (A.Moment != EHKAtomicMoment::Q02) continue;
			if (A.Amount == static_cast<int32>(EHKFlowFrameKind::NullifyChain) && TrickFrameEv == 0ULL)
			{
				TrickFrameEv = A.ParentEventId;
			}
			else if (A.Amount == static_cast<int32>(EHKFlowFrameKind::PostEventWindow) && TrickFrameEv != 0ULL && A.ParentEventId == TrickFrameEv)
			{
				WinParents.Add(A.ParentEventId);
			}
		}
		TestTrue(TEXT("无中D04窗与后窗均以锦囊帧为ParentEventId"), TrickFrameEv != 0ULL && WinParents.Num() == 2);
	}

	// 2. 无中生有被无懈抵消：ZERO D04、ZERO D05
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12012ULL, 1, 8, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_NULLIFY");
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_WZ_D04"), EHKAtomicMoment::D04));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("无中被抵消局开局"), K.TryStart(Cfg, Err))) return false;
		const int32 WzCard = K.GetZones().GetHandCards(0)[0];
		const int32 NullifyCard = K.GetZones().GetHandCards(1)[0];
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDraw; In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In.BackingCardIds = { WzCard }; In.TargetSeats = { 0 }; In.Amount = 2; In.bCanBeNullified = true;
		uint64 RootEv = 0ULL;
		TestTrue(TEXT("无中挂起无懈"), K.TryBeginTrick(In, RootEv, Err) && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond);
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat != 1)
		{
			TestTrue(TEXT("非席1跳过无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		FHKFlowDecisionSubmission ReplyNull;
		ReplyNull.BattleId = K.GetBattleId();
		ReplyNull.RequestSeq = K.GetOpenRequest().RequestSeq;
		ReplyNull.ResponderSeat = K.GetOpenRequest().ResponderSeat;
		ReplyNull.Kind = EHKFlowRequestKind::NullifyRespond;
		ReplyNull.bAccept = true;
		ReplyNull.ChosenEntityCardId = NullifyCard;
		TestTrue(TEXT("席1打出无懈抵消"), K.SubmitDecision(ReplyNull, Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("不再反无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestFalse(TEXT("抵消后无挂起"), K.HasOpenRequest());
		TestEqual(TEXT("被抵消无D04"), K.CountFactsByMoment(EHKAtomicMoment::D04), 0);
		TestEqual(TEXT("被抵消无D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012Case56Fault2ATest, "HeroKill.HK012.2A.Case56FaultAfterD04RecyclePropagation", HK012Draw2ATests::Flags)
bool FHK012Case56Fault2ATest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 正常摸二在 D04 恢复后重洗写后故障：沿 bStateMutated -> SealFault(InternalWriteFailure) -> Faulted 传出
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12021ULL, 2, 5, false, true);
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_56_D04"), EHKAtomicMoment::D04));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("原例56正常摸开局"), K.TryStart(Cfg, Err))) return false;
		const auto Hand1 = K.GetZones().GetHandCards(1);
		for (int32 CId : Hand1)
		{
			TestTrue(TEXT("移牌造重洗条件"), K.TestOnly_MoveCardDirect(CId, FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
		if (!TestTrue(TEXT("推进至摸牌"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		TestTrue(TEXT("挂起于D04"), K.TryAdvancePhase(Err) && K.HasOpenRequest());
		K.TestOnly_SetFailAfterRecycle(true);
		TestFalse(TEXT("D04恢复后重洗补摸失败返回false"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("故障码InternalWriteFailure"), static_cast<int32>(K.GetDiagnostic().Code), static_cast<int32>(EHKFaultCode::InternalWriteFailure));
		TestEqual(TEXT("结果态Faulted"), static_cast<int32>(K.GetOutcome()), static_cast<int32>(EHKBattleOutcome::Faulted));
		TestFalse(TEXT("故障清空开放请求"), K.HasOpenRequest());
		TestFalse(TEXT("故障清空续点"), K.TestOnly_HasPendingContinuations());
		TestEqual(TEXT("再次Advance仍Faulted"), static_cast<int32>(K.Advance()), static_cast<int32>(EHKStepOutcome::Faulted));
	}

	// 2. 无中生有在 D04 恢复后重洗写后故障：同样封口并清空帧栈与请求
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12022ULL, 2, 5, true, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_56_WZ_D04"), EHKAtomicMoment::D04));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("原例56无中开局"), K.TryStart(Cfg, Err))) return false;
		const int32 WzCard = K.GetZones().GetHandCards(0)[0];
		const auto Hand1 = K.GetZones().GetHandCards(1);
		for (int32 CId : Hand1)
		{
			TestTrue(TEXT("移牌造重洗条件W"), K.TestOnly_MoveCardDirect(CId, FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDraw; In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In.BackingCardIds = { WzCard }; In.TargetSeats = { 0 }; In.Amount = 2; In.bCanBeNullified = true;
		uint64 RootEv = 0ULL;
		TestTrue(TEXT("无中发起"), K.TryBeginTrick(In, RootEv, Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过无懈进入D04"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(TEXT("无中挂起D04"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("无中D04恰1次"), K.CountFactsByMoment(EHKAtomicMoment::D04), 1);
		TestEqual(TEXT("无中D04等待时无D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		K.TestOnly_SetFailAfterRecycle(true);
		TestFalse(TEXT("无中D04恢复后重洗故障返回false"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("无中故障码InternalWriteFailure"), static_cast<int32>(K.GetDiagnostic().Code), static_cast<int32>(EHKFaultCode::InternalWriteFailure));
		TestEqual(TEXT("无中结果态Faulted"), static_cast<int32>(K.GetOutcome()), static_cast<int32>(EHKBattleOutcome::Faulted));
		TestEqual(TEXT("无中故障清空帧栈"), K.GetFrameStackDepth(), 0);
		TestFalse(TEXT("无中故障清空开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("无中故障再次Advance仍Faulted"), static_cast<int32>(K.Advance()), static_cast<int32>(EHKStepOutcome::Faulted));
	}

	// 3. 真实三层以上帧栈（TrickResolve → D04 PostEventWindow → DamageApply → H02 PostEventWindow）：
	// L1 实际确认触发伤害并压入第 3 层子帧，待两层子帧结清恢复父无中摸牌时再命中原例 56 故障穿回全栈
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12023ULL, 2, 5, true, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		FHKFlowListenerSpec L1 = HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_56_NEST_DMG"), EHKAtomicMoment::D04);
		L1.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
		L1.Action = EHKFlowListenerAction::DealSkillDamage;
		L1.IntParam = 1;
		L1.bAskConfirm = true;
		FHKFlowListenerSpec L2 = HK012Draw2ATests::MakeConfirmListener(1, TEXT("SK_012_56_NEST_H02"), EHKAtomicMoment::H02);
		L2.bAskConfirm = true;
		Cfg.Listeners.Add(L1);
		Cfg.Listeners.Add(L2);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("三层嵌套原例56开局"), K.TryStart(Cfg, Err))) return false;
		const int32 WzCard = K.GetZones().GetHandCards(0)[0];
		const auto Hand1 = K.GetZones().GetHandCards(1);
		for (int32 CId : Hand1)
		{
			TestTrue(TEXT("移牌造重洗条件N"), K.TestOnly_MoveCardDirect(CId, FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDraw; In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In.BackingCardIds = { WzCard }; In.TargetSeats = { 0 }; In.Amount = 2; In.bCanBeNullified = true;
		uint64 RootEv = 0ULL;
		TestTrue(TEXT("三层嵌套发起"), K.TryBeginTrick(In, RootEv, Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("嵌套跳过无懈进入D04"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(TEXT("三层嵌套挂起L1确认"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("D04窗栈深为2"), K.GetFrameStackDepth(), 2);
		TestTrue(TEXT("确认L1压入DamageApply第3层子帧并挂起L2"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err) && K.HasOpenRequest());
		TestTrue(TEXT("显式断言帧栈深度>=3"), K.GetFrameStackDepth() >= 3);
		const TArray<EHKFlowFrameKind> StackKinds = K.TestOnly_GetFrameStackKinds();
		TestTrue(TEXT("栈含TrickResolve_PostEventWindow_DamageApply"),
			StackKinds.Contains(EHKFlowFrameKind::TrickResolve)
			&& StackKinds.Contains(EHKFlowFrameKind::PostEventWindow)
			&& StackKinds.Contains(EHKFlowFrameKind::DamageApply));
		TestEqual(TEXT("第3层子帧期间仍未抽牌"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		K.TestOnly_SetFailAfterRecycle(true);
		TestFalse(TEXT("多层子帧结清恢复父摸重洗故障"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("嵌套故障码InternalWriteFailure"), static_cast<int32>(K.GetDiagnostic().Code), static_cast<int32>(EHKFaultCode::InternalWriteFailure));
		TestEqual(TEXT("嵌套结果态Faulted"), static_cast<int32>(K.GetOutcome()), static_cast<int32>(EHKBattleOutcome::Faulted));
		TestEqual(TEXT("嵌套故障清空帧栈"), K.GetFrameStackDepth(), 0);
		TestFalse(TEXT("嵌套故障清空开放请求"), K.HasOpenRequest());
	}

	// 4. 原例 56 直接推进（无 D04 等待）：直接命中重洗写后故障封口
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12024ULL, 2, 5, false, true);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("原例56直接推进开局"), K.TryStart(Cfg, Err))) return false;
		const auto Hand1 = K.GetZones().GetHandCards(1);
		for (int32 CId : Hand1)
		{
			TestTrue(TEXT("移牌造重洗条件D"), K.TestOnly_MoveCardDirect(CId, FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
		if (!TestTrue(TEXT("直接推进至摸牌"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		K.TestOnly_SetFailAfterRecycle(true);
		TestFalse(TEXT("直接推进重洗故障返回false"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("直接推进故障码InternalWriteFailure"), static_cast<int32>(K.GetDiagnostic().Code), static_cast<int32>(EHKFaultCode::InternalWriteFailure));
		TestEqual(TEXT("直接推进结果态Faulted"), static_cast<int32>(K.GetOutcome()), static_cast<int32>(EHKBattleOutcome::Faulted));
		TestFalse(TEXT("直接推进故障清空开放请求"), K.HasOpenRequest());
		TestFalse(TEXT("直接推进故障清空续点"), K.TestOnly_HasPendingContinuations());
		TestEqual(TEXT("直接推进故障预算预留归零"), K.GetBudget().ReservedCount, 0);
		TestEqual(TEXT("直接推进故障再次Advance仍Faulted"), static_cast<int32>(K.Advance()), static_cast<int32>(EHKStepOutcome::Faulted));
	}

	// 5. 写前拒绝零改区：预算不足无法预留 D04 窗口时拒绝，零移牌、零重洗、零 D05/D06/D07
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12025ULL, 2, 5, false, true);
		Cfg.Listeners.Add(HK012Draw2ATests::MakeConfirmListener(0, TEXT("SK_012_56_BUDGET_D04"), EHKAtomicMoment::D04));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("写前拒绝零改区开局"), K.TryStart(Cfg, Err))) return false;
		const auto Hand1 = K.GetZones().GetHandCards(1);
		for (int32 CId : Hand1)
		{
			TestTrue(TEXT("移牌造重洗条件B"), K.TestOnly_MoveCardDirect(CId, FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
		if (!TestTrue(TEXT("写前拒绝推进至摸牌"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		const int32 DrawBefore = K.GetZones().GetDrawPile().Num();
		const int32 DiscardBefore = K.GetZones().GetDiscardPile().Num();
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("设为临界预算1"), K.TestOnly_SetMaxRootBudget(1, Err));
		TestFalse(TEXT("预算不足拒绝开启D04窗"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("写前拒绝故障码BudgetExceeded"), static_cast<int32>(K.GetDiagnostic().Code), static_cast<int32>(EHKFaultCode::BudgetExceeded));
		TestEqual(TEXT("写前拒绝牌堆零改区"), K.GetZones().GetDrawPile().Num(), DrawBefore);
		TestEqual(TEXT("写前拒绝弃牌堆零改区"), K.GetZones().GetDiscardPile().Num(), DiscardBefore);
		TestEqual(TEXT("写前拒绝手牌零改区"), K.GetZones().GetHandCards(0).Num(), Hand0Before);
		TestEqual(TEXT("写前拒绝无D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestEqual(TEXT("写前拒绝无D06"), K.CountFactsByMoment(EHKAtomicMoment::D06), 0);
		TestEqual(TEXT("写前拒绝无D07"), K.CountFactsByMoment(EHKAtomicMoment::D07), 0);
		TestEqual(TEXT("写前拒绝无M03"), K.CountFactsByMoment(EHKAtomicMoment::M03), 0);
		TestEqual(TEXT("写前拒绝无M04"), K.CountFactsByMoment(EHKAtomicMoment::M04), 0);
		TestEqual(TEXT("写前拒绝预算预留归零"), K.GetBudget().ReservedCount, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012BudgetAndDelta2ATest, "HeroKill.HK012.2A.TightBudgetAndD04DeltaReread", HK012Draw2ATests::Flags)
bool FHK012BudgetAndDelta2ATest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 临界预算反例A：席1持有 Affected 订阅关系的 D04 监听（与席0摸牌不匹配），临界预算 1 不误杀
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12041ULL, 1, 8, false);
		FHKFlowListenerSpec Mismatch = HK012Draw2ATests::MakeConfirmListener(1, TEXT("SK_012_D04_MISMATCH"), EHKAtomicMoment::D04);
		Mismatch.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Cfg.Listeners.Add(Mismatch);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("不匹配D04监听开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("推进至摸牌"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("设为临界预算1"), K.TestOnly_SetMaxRootBudget(1, Err));
		TestTrue(TEXT("不匹配D04不误触BudgetExceeded"), K.TryAdvancePhase(Err) && K.GetOutcome() == EHKBattleOutcome::InProgress && !K.HasOpenRequest());
		TestEqual(TEXT("不匹配D04正常摸2张"), K.GetZones().GetHandCards(0).Num() - Hand0Before, 2);
		TestEqual(TEXT("不匹配D04预留归零"), K.GetBudget().ReservedCount, 0);
	}

	// 2. 临界预算反例B：已耗尽额度的 D04 监听，临界预算下二次摸牌不误杀
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12042ULL, 2, 10, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		Cfg.Deck.Entries[2].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		Cfg.Deck.Entries[3].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		FHKFlowListenerSpec OnceD04;
		OnceD04.Registration.Category = EHKSourceCategory::Innate;
		OnceD04.Registration.OwnerSeat = 0;
		OnceD04.Registration.SkillId = TEXT("SK_012_D04_ONCE");
		OnceD04.Registration.HandlerId = TEXT("EFF_PROBE");
		OnceD04.Registration.ListenMoment = EHKAtomicMoment::D04;
		OnceD04.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		OnceD04.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		OnceD04.Registration.bMandatory = true;
		OnceD04.Registration.LimitPerTurn = 1;
		OnceD04.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		Cfg.Listeners.Add(OnceD04);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("耗尽额度D04开局"), K.TryStart(Cfg, Err))) return false;
		const auto Hand0 = K.GetZones().GetHandCards(0);
		FHKTrickActionInput In1;
		In1.ActorSeat = 0; In1.Kind = EHKTrickKind::NormalDraw; In1.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In1.BackingCardIds = { Hand0[0] }; In1.TargetSeats = { 0 }; In1.Amount = 2; In1.bCanBeNullified = true;
		uint64 RootEv1 = 0ULL;
		TestTrue(TEXT("首张无中消耗D04额度"), K.TryBeginTrick(In1, RootEv1, Err));
		while (K.HasOpenRequest()) TestTrue(TEXT("首张无中跳过请求"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		const int32 TightBudget = FMath::Max(1, K.GetBudget().UsedCount - 1);
		TestTrue(TEXT("设为恰不含D04窗的临界预算"), K.TestOnly_SetMaxRootBudget(TightBudget, Err));
		FHKTrickActionInput In2;
		In2.ActorSeat = 0; In2.Kind = EHKTrickKind::NormalDraw; In2.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In2.BackingCardIds = { Hand0[1] }; In2.TargetSeats = { 0 }; In2.Amount = 2; In2.bCanBeNullified = true;
		uint64 RootEv2 = 0ULL;
		TestTrue(*FString::Printf(TEXT("额度耗尽后次张无中不误触BudgetExceeded(%s)"), *Err), K.TryBeginTrick(In2, RootEv2, Err));
		while (K.HasOpenRequest()) TestTrue(TEXT("次张无中跳过请求"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("次张无中无故障"), static_cast<int32>(K.GetOutcome()), static_cast<int32>(EHKBattleOutcome::InProgress));
		TestEqual(TEXT("次张无中预留归零"), K.GetBudget().ReservedCount, 0);
	}

	// 3. D04 恢复重读 PendingDrawModifierDelta 正例（+1 摸 3 张）与负例（-2 归零失效中止零实摸）
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12043ULL, 1, 8, false);
		FHKFlowListenerSpec Plus1;
		Plus1.Registration.Category = EHKSourceCategory::Innate;
		Plus1.Registration.OwnerSeat = 0;
		Plus1.Registration.SkillId = TEXT("SK_012_D04_PLUS1");
		Plus1.Registration.HandlerId = TEXT("EFF_MOD_DRAW");
		Plus1.Registration.ListenMoment = EHKAtomicMoment::D04;
		Plus1.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Plus1.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Plus1.Registration.bMandatory = true;
		Plus1.Action = EHKFlowListenerAction::ModifyNormalDrawDelta;
		Plus1.IntParam = 1;
		Cfg.Listeners.Add(Plus1);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("Delta正例开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("Delta正例推进至摸牌"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("Delta正例推进完成"), K.TryAdvancePhase(Err) && !K.HasOpenRequest());
		TestEqual(TEXT("D04加1后实摸3张"), K.GetZones().GetHandCards(0).Num() - Hand0Before, 3);
	}
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12044ULL, 1, 8, false);
		FHKFlowListenerSpec Minus2;
		Minus2.Registration.Category = EHKSourceCategory::Innate;
		Minus2.Registration.OwnerSeat = 0;
		Minus2.Registration.SkillId = TEXT("SK_012_D04_MINUS2");
		Minus2.Registration.HandlerId = TEXT("EFF_MOD_DRAW");
		Minus2.Registration.ListenMoment = EHKAtomicMoment::D04;
		Minus2.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Minus2.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Minus2.Registration.bMandatory = true;
		Minus2.Action = EHKFlowListenerAction::ModifyNormalDrawDelta;
		Minus2.IntParam = -2;
		Cfg.Listeners.Add(Minus2);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("Delta负例开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("Delta负例推进至摸牌"), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		TestTrue(TEXT("Delta负例推进完成无故障"), K.TryAdvancePhase(Err) && K.GetOutcome() == EHKBattleOutcome::InProgress && !K.HasOpenRequest());
		TestEqual(TEXT("D04减至0零实摸手牌不变"), K.GetZones().GetHandCards(0).Num(), Hand0Before);
		TestEqual(TEXT("D04减至0牌堆未减"), K.GetZones().GetDrawPile().Num(), PileBefore);
		TestEqual(TEXT("D04减至0无M11"), K.CountFactsByMoment(EHKAtomicMoment::M11), 0);
		TestEqual(TEXT("D04减至0无M12"), K.CountFactsByMoment(EHKAtomicMoment::M12), 0);
		TestEqual(TEXT("D04减至0无D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestFalse(TEXT("D04减至0无残留续点"), K.TestOnly_HasPendingContinuations());
		TestEqual(TEXT("D04减至0预算预留归零"), K.GetBudget().ReservedCount, 0);
	}
	{
		// 额外摸（无中生有）不重读正常摸修正 PendingDrawModifierDelta
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(12045ULL, 1, 8, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		FHKFlowListenerSpec Plus1;
		Plus1.Registration.Category = EHKSourceCategory::Innate;
		Plus1.Registration.OwnerSeat = 0;
		Plus1.Registration.SkillId = TEXT("SK_012_WZ_PLUS1_IGNORED");
		Plus1.Registration.HandlerId = TEXT("EFF_MOD_DRAW");
		Plus1.Registration.ListenMoment = EHKAtomicMoment::D04;
		Plus1.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Plus1.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Plus1.Registration.bMandatory = true;
		Plus1.Action = EHKFlowListenerAction::ModifyNormalDrawDelta;
		Plus1.IntParam = 1;
		Cfg.Listeners.Add(Plus1);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("额外摸忽略Delta开局"), K.TryStart(Cfg, Err))) return false;
		const int32 WzCard = K.GetZones().GetHandCards(0)[0];
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDraw; In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In.BackingCardIds = { WzCard }; In.TargetSeats = { 0 }; In.Amount = 2; In.bCanBeNullified = true;
		uint64 RootEv = 0ULL;
		TestTrue(TEXT("无中发起"), K.TryBeginTrick(In, RootEv, Err));
		while (K.HasOpenRequest()) TestTrue(TEXT("无中跳过请求"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("无中不受正常摸修正影响仍摸2张"), PileBefore - K.GetZones().GetDrawPile().Num(), 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012DeathInterrupt2ATest, "HeroKill.HK012.2A.DeathInterruptDuringDrawWindows", HK012Draw2ATests::Flags)
bool FHK012DeathInterrupt2ATest::RunTest(const FString& Parameters)
{
	auto RunSubcase = [this](const TCHAR* Label, uint64 BattleId, EHKAtomicMoment KillMoment, bool bExpectSeat1Drew) -> bool
	{
		FString Err;
		FHKBattleFlowStartConfig Cfg = HK012Draw2ATests::MakeBaseConfig(BattleId, 0, 8, false);
		Cfg.FirstActiveSeat = 1;
		Cfg.Seats[1].InitialHp = 1;
		FHKSeatStartConfig Seat2;
		Seat2.Seat = 2;
		Seat2.Faction = EHeroKillBattleFaction::Enemy;
		Seat2.bIsHuman = false;
		Seat2.MaxHp = 4;
		Seat2.InitialHp = 4;
		Cfg.Seats.Add(Seat2);
		Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy;

		FHKFlowListenerSpec KillSpec;
		KillSpec.Registration.Category = EHKSourceCategory::Innate;
		KillSpec.Registration.OwnerSeat = 2;
		KillSpec.Registration.SkillId = FString::Printf(TEXT("SK_012_KILL_%d"), static_cast<int32>(KillMoment));
		KillSpec.Registration.HandlerId = TEXT("EFF_KILL_PROBE");
		KillSpec.Registration.ListenMoment = KillMoment;
		KillSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		KillSpec.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
		KillSpec.Registration.bMandatory = true;
		KillSpec.Registration.LimitPerTurn = 1;
		KillSpec.Action = EHKFlowListenerAction::DealSkillDamage;
		KillSpec.IntParam = 1;
		Cfg.Listeners.Add(KillSpec);

		FHKBattleFlowKernel K;
		if (!TestTrue(*FString::Printf(TEXT("%s_开局"), Label), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(*FString::Printf(TEXT("%s_推进至摸牌阶段"), Label), HK012Draw2ATests::AdvanceFromStartToDraw(K, Err))) return false;
		TestEqual(*FString::Printf(TEXT("%s_当前回合归属席1"), Label), K.GetTurnOwnerSeat(), 1);

		const bool bOk = K.TryAdvancePhase(Err);
		while (K.HasOpenRequest() && K.GetOutcome() == EHKBattleOutcome::InProgress)
		{
			if (!K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err)) break;
		}
		TestTrue(*FString::Printf(TEXT("%s_推进成功无故障(%s)"), Label, *K.GetDiagnostic().Reason), bOk && K.GetOutcome() == EHKBattleOutcome::InProgress);
		TestNotEqual(*FString::Printf(TEXT("%s_未触发NoProgressStall"), Label), static_cast<int32>(K.GetDiagnostic().Code), static_cast<int32>(EHKFaultCode::NoProgressStall));
		TestTrue(*FString::Printf(TEXT("%s_席1已死亡"), Label), K.FindPlayer(1) && !K.FindPlayer(1)->bAlive);
		TestTrue(*FString::Printf(TEXT("%s_席0与席2存活非终局"), Label), K.FindPlayer(0) && K.FindPlayer(0)->bAlive && K.FindPlayer(2) && K.FindPlayer(2)->bAlive);
		TestEqual(*FString::Printf(TEXT("%s_发T11回合中断"), Label), K.CountFactsByMoment(EHKAtomicMoment::T11), 1);
		TestEqual(*FString::Printf(TEXT("%s_轮转至下一存活席2"), Label), K.GetTurnOwnerSeat(), 2);
		TestFalse(*FString::Printf(TEXT("%s_无残留续点"), Label), K.TestOnly_HasPendingContinuations());
		TestEqual(*FString::Printf(TEXT("%s_预算预留归零"), Label), K.GetBudget().ReservedCount, 0);
		if (!bExpectSeat1Drew)
		{
			TestEqual(*FString::Printf(TEXT("%s_D04死亡席未摸牌"), Label), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
			TestEqual(*FString::Printf(TEXT("%s_D04死亡席手牌仍为0"), Label), K.GetZones().GetHandCards(1).Num(), 0);
		}
		return true;
	};

	RunSubcase(TEXT("D04窗死亡"), 12031ULL, EHKAtomicMoment::D04, false);
	RunSubcase(TEXT("M11后窗死亡"), 12032ULL, EHKAtomicMoment::M11, true);
	RunSubcase(TEXT("D05后窗死亡"), 12033ULL, EHKAtomicMoment::D05, true);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
