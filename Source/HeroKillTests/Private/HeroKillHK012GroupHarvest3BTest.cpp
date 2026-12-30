// 版权与工程归属：HeroKill
// 职责：HK-CORE-012 3B 专项正反例（C 项：五谷帧内按存活人数取池/先妙计后亮池/嵌套池栈顶隔离与恢复、群攻 M07/M13→N05 锁威力→冻结 C03/C07/C08 延迟窗、写前联合预算预留及非群攻必要移动先于 C03）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，不触碰正式牌/将/印资产。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK012GroupHarvest3BTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHeroKillDeckEntry MakeCard(const TCHAR* CardId, EHeroKillCardSuit Suit, int32 Rank)
	{
		FHeroKillDeckEntry E;
		E.CardId = CardId;
		E.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(Rank, E.Rank);
		E.Count = 1;
		return E;
	}

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 NumSeats, int32 OpeningCards, const TArray<FHeroKillDeckEntry>& Entries, bool bAllowRecycle = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningCards;
		Cfg.bStartInPlayPhase = true;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.Deck.DeckId = TEXT("DECK_HK012_3B");
		Cfg.Deck.Name = TEXT("HK012 3B C项夹具");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = bAllowRecycle;
		Cfg.Deck.Entries = Entries;
		for (const auto& E : Entries)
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

	static FHKFlowListenerSpec MakeListener(
		int32 OwnerSeat,
		const TCHAR* SkillId,
		EHKAtomicMoment Moment,
		EHKSubscriptionRelation Rel,
		EHKFlowListenerAction Action,
		bool bMandatory,
		int32 IntParam = 1)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = OwnerSeat;
		Spec.Registration.SkillId = SkillId;
		Spec.Registration.HandlerId = FString::Printf(TEXT("EFF_%s"), SkillId);
		Spec.Registration.ListenMoment = Moment;
		Spec.Registration.SubscriptionRelation = Rel;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.bMandatory = bMandatory;
		Spec.bAskConfirm = !bMandatory;
		Spec.Action = Action;
		Spec.IntParam = IntParam;
		Spec.Tag = SkillId;
		return Spec;
	}

	static int32 FindFirstFactIndex(const FHKBattleFlowKernel& K, EHKAtomicMoment Moment)
	{
		const auto& Facts = K.GetPublishedFacts();
		for (int32 i = 0; i < Facts.Num(); ++i)
		{
			if (Facts[i].Moment == Moment) return i;
		}
		return INDEX_NONE;
	}

	static int32 CountMomentWithReason(const FHKBattleFlowKernel& K, EHKAtomicMoment Moment, const TCHAR* ReasonTag)
	{
		int32 Count = 0;
		for (const auto& F : K.GetPublishedFacts())
		{
			if (F.Moment == Moment && F.ReasonTag == ReasonTag) ++Count;
		}
		return Count;
	}

	static bool HasLogContaining(const FHKBattleFlowKernel& K, const TCHAR* Substring)
	{
		for (const FString& Line : K.GetExecutionLog())
		{
			if (Line.Contains(Substring)) return true;
		}
		return false;
	}
}

// 3B-1：五谷先妙计后亮池（B74/B413~416/32F-11）、挂起期间未公开、按存活人数取池、短堆/空池/首人无懈
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3B_HarvestOrderTest, "HeroKill.HK012.3B.HarvestMiaojiOrderAndAlivePool", HK012GroupHarvest3BTests::Flags)
bool FHeroKillHK012_3B_HarvestOrderTest::RunTest(const FString& Parameters)
{
	using namespace HK012GroupHarvest3BTests;
	FString Err;

	// 1A. 两席存活 + 被动妙计 + 原生非黑桃 CARD_HARVEST（TargetSeats 留空自动生成），牌顶 A/B/C -> 妙计先摸 A，五谷再亮 B/C
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3), // 席0手牌
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),    // 席1手牌
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5), // 牌顶 A -> 妙计应先摸走
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6),   // 牌顶 B -> 公开池
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7)    // 牌顶 C -> 公开池
		};
		auto Cfg = MakeConfig(320101ULL, 2, 1, Deck);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_MIAOJI"), EHKAtomicMoment::C03, EHKSubscriptionRelation::Actor, EHKFlowListenerAction::DrawOnTrickUse, true, 1));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("1A五谷妙计开局"), K.TryStart(Cfg, Err))) return false;
		const int32 HarvestId = K.GetZones().GetHandCards(0)[0];
		const int32 CardA = K.GetZones().GetDrawPile()[0];
		const int32 CardB = K.GetZones().GetDrawPile()[1];
		const int32 CardC = K.GetZones().GetDrawPile()[2];

		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest; In.EffectiveCardId = TEXT("CARD_HARVEST");
		In.BackingCardIds = { HarvestId }; In.Amount = 1; // TargetSeats 留空自动生成
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("1A发起五谷"), K.TryBeginTrick(In, Ev, Err))) return false;
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("1A跳过无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(TEXT("1A妙计先摸走A"), K.GetZones().GetHandCards(0).Contains(CardA));
		TestEqual(TEXT("1A公开亮池2张(B/C)"), K.GetActiveHarvestPool().Num(), 2);
		TestTrue(TEXT("1A公开池含B和C不含A"),
			K.GetActiveHarvestPool().Contains(CardB) && K.GetActiveHarvestPool().Contains(CardC) && !K.GetActiveHarvestPool().Contains(CardA));
		TestEqual(TEXT("1A观察视图与栈顶池一致"), K.BuildObserverView(1).PublicHarvestPoolCardIds, K.GetActiveHarvestPool());
		TestEqual(TEXT("1A五谷取池无普通D05"), CountMomentWithReason(K, EHKAtomicMoment::D05, TEXT("HarvestPoolReveal")), 0);
		TestEqual(TEXT("1A五谷取池无普通D04"), CountMomentWithReason(K, EHKAtomicMoment::D04, TEXT("HarvestPoolReveal")), 0);
		TestTrue(TEXT("1A先妙计M11后N12"), FindFirstFactIndex(K, EHKAtomicMoment::M11) < FindFirstFactIndex(K, EHKAtomicMoment::N12));

		while (K.HasOpenRequest())
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::HarvestPickCard)
			{
				auto P = HKLoadoutParity::Reply(K, true);
				P.ChosenEntityCardId = K.GetActiveHarvestPool()[0];
				TestTrue(TEXT("1A选牌"), K.SubmitDecision(P, Err));
			}
			else
			{
				TestTrue(TEXT("1A推进"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
			}
		}
		TestTrue(TEXT("1A结束池清空"), K.GetActiveHarvestPool().IsEmpty());
		TestTrue(TEXT("1A守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 1B. 前窗可选监听挂起期间不得提前取池/亮池
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6)
		};
		auto Cfg = MakeConfig(320102ULL, 2, 1, Deck);
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_3B_HOLD_C03"), EHKAtomicMoment::C03, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("1B开局"), K.TryStart(Cfg, Err))) return false;
		const int32 HarvestId = K.GetZones().GetHandCards(0)[0];
		const int32 DrawBefore = K.GetZones().GetDrawPile().Num();
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest; In.EffectiveCardId = TEXT("CARD_HARVEST"); In.BackingCardIds = { HarvestId }; In.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("1B发起五谷"), K.TryBeginTrick(In, Ev, Err));
		TestEqual(TEXT("1B停在C03挂起"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_HOLD_C03")));
		TestEqual(TEXT("1B挂起期间尚未取池"), K.GetZones().GetDrawPile().Num(), DrawBefore);
		TestTrue(TEXT("1B挂起期间公开池为空"), K.GetActiveHarvestPool().IsEmpty() && K.BuildObserverView(0).PublicHarvestPoolCardIds.IsEmpty());
		TestEqual(TEXT("1B挂起期间未发N12"), K.CountFactsByMoment(EHKAtomicMoment::N12), 0);
		while (K.HasOpenRequest())
		{
			auto R = HKLoadoutParity::Reply(K, K.GetOpenFlowRequestKind() == EHKFlowRequestKind::HarvestPickCard);
			if (R.bAccept) R.ChosenEntityCardId = K.GetActiveHarvestPool()[0];
			TestTrue(TEXT("1B结清"), K.SubmitDecision(R, Err));
		}
		TestEqual(TEXT("1B恢复后发N12恰1次"), K.CountFactsByMoment(EHKAtomicMoment::N12), 1);
	}

	// 1C. 三席存活其中一席免疫 -> 仍按存活人数亮 3 张（不按排免疫后 2 张），免疫席跳过且余牌清理 1 次
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 8)
		};
		auto Cfg = MakeConfig(320103ULL, 3, 1, Deck);
		Cfg.SeatProfiles.FindOrAdd(2).bImmuneToTricks = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("1C免疫开局"), K.TryStart(Cfg, Err))) return false;
		const int32 HarvestId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest; In.EffectiveCardId = TEXT("CARD_HARVEST"); In.BackingCardIds = { HarvestId }; In.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("1C发起五谷"), K.TryBeginTrick(In, Ev, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("1C跳过无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("1C按存活人数亮3张"), K.GetActiveHarvestPool().Num(), 3);
		while (K.HasOpenRequest())
		{
			auto R = HKLoadoutParity::Reply(K, K.GetOpenFlowRequestKind() == EHKFlowRequestKind::HarvestPickCard);
			if (R.bAccept) R.ChosenEntityCardId = K.GetActiveHarvestPool()[0];
			TestTrue(TEXT("1C选牌"), K.SubmitDecision(R, Err));
		}
		TestEqual(TEXT("1C退出N14恰1次"), K.CountFactsByMoment(EHKAtomicMoment::N14), 1);
		TestTrue(TEXT("1C余牌清理守恒"), K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Err));
	}

	// 1D. 双空空池（N12 Amount==0）与首人被无懈后余池不减
	{
		TArray<FHeroKillDeckEntry> EmptyDeck = {
			MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4)
		};
		auto CfgE = MakeConfig(320104ULL, 2, 1, EmptyDeck, false);
		FHKBattleFlowKernel KE;
		if (!TestTrue(TEXT("1D空池开局"), KE.TryStart(CfgE, Err))) return false;
		FHKTrickActionInput InE; InE.ActorSeat = 0; InE.Kind = EHKTrickKind::Harvest; InE.EffectiveCardId = TEXT("CARD_HARVEST"); InE.BackingCardIds = { KE.GetZones().GetHandCards(0)[0] }; InE.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("1D发起空池五谷"), KE.TryBeginTrick(InE, Ev, Err));
		while (KE.HasOpenRequest()) TestTrue(TEXT("1D跳过无懈"), KE.SubmitDecision(HKLoadoutParity::Reply(KE, false), Err));
		TestEqual(TEXT("1D空池仍发N12"), KE.CountFactsByMoment(EHKAtomicMoment::N12), 1);
		TestEqual(TEXT("1D空池N12数量为0"), KE.GetPublishedFacts()[FindFirstFactIndex(KE, EHKAtomicMoment::N12)].Amount, 0);
		TestEqual(TEXT("1D空池仍发N14"), KE.CountFactsByMoment(EHKAtomicMoment::N14), 1);
	}

	// 1E. 首人被无懈后余池不减、后席正常选牌、余牌清理（PROPOSAL.md:95）
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3),  // 席0手牌
			MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade, 11), // 席1手牌
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5),  // 池 A
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6)     // 池 B
		};
		auto Cfg = MakeConfig(320105ULL, 2, 1, Deck);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("1E首人无懈开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest; In.EffectiveCardId = TEXT("CARD_HARVEST"); In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.Amount = 1;
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("1E发起五谷"), K.TryBeginTrick(In, Ev, Err))) return false;
		const int32 NullifyId = K.GetZones().GetHandCards(1)[0];
		bool bNullifiedFirst = false;
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			if (!bNullifiedFirst && K.GetOpenRequest().ResponderSeat == 1 && K.GetOpenRequest().Options.Num() > 0)
			{
				bNullifiedFirst = true;
				auto N = HKLoadoutParity::Reply(K, true);
				N.ChosenEntityCardId = NullifyId;
				TestTrue(TEXT("1E席1对席0打无懈"), K.SubmitDecision(N, Err));
			}
			else
			{
				TestTrue(TEXT("1E跳过后续无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
			}
		}
		TestTrue(TEXT("1E确已触发首人无懈"), bNullifiedFirst);
		TestEqual(TEXT("1E首人被无懈后余池不减仍2张"), K.GetActiveHarvestPool().Num(), 2);
		TestEqual(TEXT("1E轮到后席1选牌"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::HarvestPickCard);
		TestEqual(TEXT("1E选牌席为1"), K.GetOpenRequest().ResponderSeat, 1);
		auto P1 = HKLoadoutParity::Reply(K, true);
		P1.ChosenEntityCardId = K.GetActiveHarvestPool()[0];
		TestTrue(TEXT("1E席1正常选牌"), K.SubmitDecision(P1, Err));
		TestTrue(TEXT("1E余牌清理完成且守恒"), !K.HasOpenRequest() && K.GetActiveHarvestPool().IsEmpty()
			&& K.CountFactsByMoment(EHKAtomicMoment::N14) == 1
			&& K.GetZones().GetSettlementPile().IsEmpty()
			&& K.GetZones().VerifyConservation(Err));
	}

	// 1F. 短堆对照：3 席存活但禁重洗牌堆仅 2 张 -> 亮 2 张，前两席各选 1 张，末席跳过且守恒
	{
		TArray<FHeroKillDeckEntry> ShortDeck = {
			MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3), // 席0
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),    // 席1
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 5),   // 席2
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 6), // 池1
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 7)    // 池2
		};
		auto Cfg = MakeConfig(320106ULL, 3, 1, ShortDeck, false);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("1F短堆开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest; In.EffectiveCardId = TEXT("CARD_HARVEST"); In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.Amount = 1;
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("1F发起短堆五谷"), K.TryBeginTrick(In, Ev, Err))) return false;
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond) TestTrue(TEXT("1F跳无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("1F短堆亮池2张"), K.GetActiveHarvestPool().Num(), 2);
		TestEqual(TEXT("1F短堆N12数量为2"), K.GetPublishedFacts()[FindFirstFactIndex(K, EHKAtomicMoment::N12)].Amount, 2);
		int32 PickedCount = 0;
		while (K.HasOpenRequest())
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::HarvestPickCard)
			{
				auto P = HKLoadoutParity::Reply(K, true);
				P.ChosenEntityCardId = K.GetActiveHarvestPool()[0];
				TestTrue(TEXT("1F选牌"), K.SubmitDecision(P, Err));
				++PickedCount;
			}
			else
			{
				TestTrue(TEXT("1F推进"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
			}
		}
		TestEqual(TEXT("1F恰2席选牌末席跳过"), PickedCount, 2);
		TestTrue(TEXT("1F短堆结束守恒"), K.GetActiveHarvestPool().IsEmpty()
			&& K.CountFactsByMoment(EHKAtomicMoment::N14) == 1
			&& K.GetZones().GetSettlementPile().IsEmpty()
			&& K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 3B-2（012-R3-N3）：移除全局 ActiveHarvestPool 后，嵌套普通锦囊不动父池，嵌套子五谷退出后恢复父池剩余明细
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3B_HarvestNestedPoolTest, "HeroKill.HK012.3B.HarvestNestedFramePoolIsolation", HK012GroupHarvest3BTests::Flags)
bool FHeroKillHK012_3B_HarvestNestedPoolTest::RunTest(const FString& Parameters)
{
	using namespace HK012GroupHarvest3BTests;
	FString Err;

	// A. 父池已取 1 张（剩 1 张）时嵌套普通子锦囊（NormalDraw）：退出不动父池
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5), // 父池 A
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6),   // 父池 B
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7)    // 子无中摸牌
		};
		auto Cfg = MakeConfig(320201ULL, 2, 1, Deck);
		FHKFlowListenerSpec NestDraw = MakeListener(1, TEXT("SK_3B_NEST_DRAW"), EHKAtomicMoment::N13, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::BeginTrick, true, 1);
		NestDraw.NestedTrickKind = EHKTrickKind::NormalDraw;
		NestDraw.NestedEffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		Cfg.Listeners.Add(NestDraw);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("2A开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest; In.EffectiveCardId = TEXT("CARD_HARVEST"); In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("2A发起父五谷"), K.TryBeginTrick(In, Ev, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond) TestTrue(TEXT("2A跳无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		const int32 CardA = K.GetActiveHarvestPool()[0];
		const int32 CardB = K.GetActiveHarvestPool()[1];
		auto P0 = HKLoadoutParity::Reply(K, true); P0.ChosenEntityCardId = CardA;
		TestTrue(TEXT("2A席0取A"), K.SubmitDecision(P0, Err));
		// 此时应嵌套进入 NormalDraw 无懈或直接结清回到席 1 选牌
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() != EHKFlowRequestKind::HarvestPickCard)
		{
			TestTrue(TEXT("2A结清嵌套普通锦囊"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("2A普通子锦囊退出后父池仍剩1张B"), K.GetActiveHarvestPool().Num(), 1);
		TestTrue(TEXT("2A父池剩余精确为B"), K.GetActiveHarvestPool().Contains(CardB));
		auto P1 = HKLoadoutParity::Reply(K, true); P1.ChosenEntityCardId = CardB;
		TestTrue(TEXT("2A席1成功取B"), K.SubmitDecision(P1, Err));
		TestTrue(TEXT("2A结束守恒"), !K.HasOpenRequest() && K.GetActiveHarvestPool().IsEmpty() && K.GetZones().VerifyConservation(Err));
	}

	// B. 父池剩 1 张 B 时嵌套子五谷（受限帧测试）：子池公开时仅显子池，退出后精确恢复父池 {B}
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5), // 父池 A
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6),   // 父池 B
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7),   // 子池 C
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 8)     // 子池 D
		};
		auto Cfg = MakeConfig(320202ULL, 2, 1, Deck);
		FHKFlowListenerSpec NestHarvest = MakeListener(1, TEXT("SK_3B_NEST_HARV"), EHKAtomicMoment::N13, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::BeginTrick, true, 1);
		NestHarvest.NestedTrickKind = EHKTrickKind::Harvest;
		NestHarvest.NestedEffectiveCardId = TEXT("CARD_HARVEST");
		Cfg.Listeners.Add(NestHarvest);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("2B开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest; In.EffectiveCardId = TEXT("CARD_HARVEST"); In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("2B发起父五谷"), K.TryBeginTrick(In, Ev, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond) TestTrue(TEXT("2B跳父无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		const int32 ParentA = K.GetActiveHarvestPool()[0];
		const int32 ParentB = K.GetActiveHarvestPool()[1];
		auto P0 = HKLoadoutParity::Reply(K, true); P0.ChosenEntityCardId = ParentA;
		TestTrue(TEXT("2B席0取父池A"), K.SubmitDecision(P0, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond) TestTrue(TEXT("2B跳子无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("2B子五谷公开期间显示2张子池"), K.GetActiveHarvestPool().Num(), 2);
		TestFalse(TEXT("2B子五谷公开期间不混入父池B"), K.GetActiveHarvestPool().Contains(ParentB));
		TestEqual(TEXT("2B观察视图与栈顶子池一致"), K.BuildObserverView(0).PublicHarvestPoolCardIds, K.GetActiveHarvestPool());
		// 误选父池 ParentB 必须被拒绝且保留原请求号，再选子池合法牌成功（PROPOSAL.md:101）
		const uint64 SubReqSeq = K.GetOpenRequest().RequestSeq;
		auto BadPick = HKLoadoutParity::Reply(K, true);
		BadPick.ChosenEntityCardId = ParentB;
		TestFalse(TEXT("2B子五谷公开期间误选父池B被拒绝"), K.SubmitDecision(BadPick, Err));
		TestTrue(TEXT("2B拒绝后请求仍开放且保留原请求号"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == SubReqSeq);
		// 结清子五谷（2 次选牌）
		for (int32 i = 0; i < 2; ++i)
		{
			while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond) TestTrue(TEXT("2B跳无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::HarvestPickCard)
			{
				auto SubP = HKLoadoutParity::Reply(K, true); SubP.ChosenEntityCardId = K.GetActiveHarvestPool()[0];
				TestTrue(TEXT("2B子五谷选牌"), K.SubmitDecision(SubP, Err));
			}
		}
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() != EHKFlowRequestKind::HarvestPickCard)
		{
			TestTrue(TEXT("2B收尾子五谷"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("2B子五谷退出后恢复父池1张"), K.GetActiveHarvestPool().Num(), 1);
		TestTrue(TEXT("2B恢复的父池精确为B"), K.GetActiveHarvestPool().Contains(ParentB));
		auto P1 = HKLoadoutParity::Reply(K, true); P1.ChosenEntityCardId = ParentB;
		TestTrue(TEXT("2B席1取回父池B"), K.SubmitDecision(P1, Err));
		TestTrue(TEXT("2B结束守恒"), !K.HasOpenRequest() && K.GetActiveHarvestPool().IsEmpty() && K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 3B-3（012-R3-N2）：群攻拆窗顺序（M07/M13→N05 锁威力→冻结 C03/C07/C08 延迟窗→逐目标反制）、匹配/错印、恰足/差一预算、非群攻顺序
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3B_GroupTrickSplitTest, "HeroKill.HK012.3B.GroupTrickSplitOrderLockAndBudget", HK012GroupHarvest3BTests::Flags)
bool FHeroKillHK012_3B_GroupTrickSplitTest::RunTest(const FString& Parameters)
{
	using namespace HK012GroupHarvest3BTests;
	FString Err;

	// 3A. 末手烽火狼烟 + 匹配来源概率（必中 +1 -> 2 伤）：严格 M07 -> N05 -> 锁威力 -> C03 -> 逐目标响应
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_BEACON_FIRE"), EHeroKillCardSuit::Spade, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8)
		};
		auto Cfg = MakeConfig(320301ULL, 3, 1, Deck);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_M07"), EHKAtomicMoment::M07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::SuspendConfirmOnly, false));
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_N05"), EHKAtomicMoment::N05, EHKSubscriptionRelation::Actor, EHKFlowListenerAction::SuspendConfirmOnly, false));
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_C03"), EHKAtomicMoment::C03, EHKSubscriptionRelation::Actor, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKProbSourceSpec Prob;
		Prob.OwnerSeat = 0; Prob.SkillId = TEXT("SK_3B_BEACON_PWR"); Prob.HookKind = EHKProbHookKind::GroupCardTrigger;
		Prob.RequiredEffectiveCardId = TEXT("CARD_BEACON_FIRE"); Prob.UnitKind = EHKProbUnitGranularity::PerCard; Prob.BasePermyriad = 10000;
		Cfg.ProbSources = { Prob };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3A开局"), K.TryStart(Cfg, Err))) return false;
		const int32 BeaconId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::GroupSavage; In.EffectiveCardId = TEXT("CARD_BEACON_FIRE"); In.BackingCardIds = { BeaconId }; In.TargetSeats = { 1, 2 }; In.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("3A发起烽火"), K.TryBeginTrick(In, Ev, Err));

		TestEqual(TEXT("3A首停M07"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_M07")));
		TestEqual(TEXT("3A M07期间尚未发C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 0);
		TestEqual(TEXT("3A M07期间尚未发N05"), K.CountFactsByMoment(EHKAtomicMoment::N05), 0);
		TestFalse(TEXT("3A M07期间尚未抽样锁威力"), HasLogContaining(K, TEXT("GroupTrickEmpowered")));

		TestTrue(TEXT("3A恢复M07"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		// 后装 C03 监听不得追溯触发到本张群攻冻结的 C03 延迟窗（PROPOSAL.md:107）
		uint64 LateId = 0ULL;
		TestTrue(TEXT("3A N05期间后装C03监听"), K.TestOnly_AddListener(
			MakeListener(1, TEXT("SK_3B_LATE_C03"), EHKAtomicMoment::C03, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false), LateId, Err));
		TestEqual(TEXT("3A次停N05"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_N05")));
		TestEqual(TEXT("3A N05期间尚未发C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 0);
		TestFalse(TEXT("3A N05期间尚未抽样锁威力"), HasLogContaining(K, TEXT("GroupTrickEmpowered")));

		TestTrue(TEXT("3A恢复N05"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("3A三停C03"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_C03")));
		TestTrue(TEXT("3A C03时已完成抽样并锁威力"), HasLogContaining(K, TEXT("GroupTrickEmpowered")));
		TestEqual(TEXT("3A C03期间尚未开始目标项C10"), K.CountFactsByMoment(EHKAtomicMoment::C10), 0);
		const int32 ProbCountAtC03 = K.GetProbabilityRuntime().GetRecords().Num();
		const uint64 SkillDrawsAtC03 = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		// 锁后受效前实际禁用该概率来源（改变可变条件），再恢复并核不重掷、不改锁值（012-R2-03）
		uint64 ProbSrcId = 0ULL;
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_3B_BEACON_PWR")) ProbSrcId = Inst.SourceInstanceId; }
		if (!TestTrue(TEXT("3A找到概率来源实例"), ProbSrcId > 0ULL)) return false;
		TestTrue(TEXT("3A锁后禁用概率来源"), K.TryDisableSourceByToken(ProbSrcId, TEXT("TEST_DISABLE_AFTER_LOCK"), Err));

		// 锁后继续完成，不触发后装 C03、不重掷、随机流未再推进且全目标共享威力 2
		bool bSawLateC03 = false;
		while (K.HasOpenRequest())
		{
			if (K.GetOpenRequest().PromptKey == TEXT("SK_3B_LATE_C03")) bSawLateC03 = true;
			TestTrue(TEXT("3A推进"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestFalse(TEXT("3A后装C03不追溯触发"), bSawLateC03);
		TestEqual(TEXT("3A全程概率判定不重掷"), K.GetProbabilityRuntime().GetRecords().Num(), ProbCountAtC03);
		TestEqual(TEXT("3A锁后技能随机流未再推进"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsAtC03);
		TestEqual(TEXT("3A席1受锁威力2伤(4->2)"), K.FindPlayer(1)->CurrentHp, 2);
		TestEqual(TEXT("3A席2受锁威力2伤(4->2)"), K.FindPlayer(2)->CurrentHp, 2);
	}

	// 3A-Arrows. 万箭齐发匹配来源正例（CARD_ARROW_BARRAGE）：M07 -> N05 -> 锁威力 -> 锁后禁用 -> 仍受 2 伤且零重掷
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_ARROW_BARRAGE"), EHeroKillCardSuit::Heart, 1),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 8)
		};
		auto Cfg = MakeConfig(320312ULL, 3, 1, Deck);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_ARR_M07"), EHKAtomicMoment::M07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::SuspendConfirmOnly, false));
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_ARR_N05"), EHKAtomicMoment::N05, EHKSubscriptionRelation::Actor, EHKFlowListenerAction::SuspendConfirmOnly, false));
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_ARR_C03"), EHKAtomicMoment::C03, EHKSubscriptionRelation::Actor, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKProbSourceSpec Prob;
		Prob.OwnerSeat = 0; Prob.SkillId = TEXT("SK_3B_ARROW_PWR"); Prob.HookKind = EHKProbHookKind::GroupCardTrigger;
		Prob.RequiredEffectiveCardId = TEXT("CARD_ARROW_BARRAGE"); Prob.UnitKind = EHKProbUnitGranularity::PerCard; Prob.BasePermyriad = 10000;
		Cfg.ProbSources = { Prob };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3A万箭开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::GroupArrows; In.EffectiveCardId = TEXT("CARD_ARROW_BARRAGE");
		In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1, 2 }; In.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("3A发起万箭"), K.TryBeginTrick(In, Ev, Err));
		TestEqual(TEXT("3A万箭首停M07"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_ARR_M07")));
		TestTrue(TEXT("3A万箭恢复M07"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("3A万箭次停N05"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_ARR_N05")));
		TestTrue(TEXT("3A万箭恢复N05"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("3A万箭三停C03"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_ARR_C03")));
		TestTrue(TEXT("3A万箭C03前已完成抽样锁威力"), HasLogContaining(K, TEXT("GroupTrickEmpowered")));
		const int32 ProbCnt = K.GetProbabilityRuntime().GetRecords().Num();
		const uint64 SkillDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		uint64 ArrowProbId = 0ULL;
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_3B_ARROW_PWR")) ArrowProbId = Inst.SourceInstanceId; }
		TestTrue(TEXT("3A万箭锁后禁用概率来源"), K.TryDisableSourceByToken(ArrowProbId, TEXT("TEST_DISABLE_ARROW"), Err));
		while (K.HasOpenRequest()) TestTrue(TEXT("3A万箭推进"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("3A万箭不重掷"), K.GetProbabilityRuntime().GetRecords().Num(), ProbCnt);
		TestEqual(TEXT("3A万箭技能随机流未再推进"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDraws);
		TestEqual(TEXT("3A万箭席1受锁威力2伤"), K.FindPlayer(1)->CurrentHp, 2);
		TestEqual(TEXT("3A万箭席2受锁威力2伤"), K.FindPlayer(2)->CurrentHp, 2);
	}

	// 3B. 错印 RequiredEffectiveCardId 不触发；转化/仿用群攻 C07/C08 随 C03 延后且不重复不吞
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6)
		};
		auto Cfg = MakeConfig(320302ULL, 2, 1, Deck);
		FHKSourceRegistrationSpec Conv;
		Conv.OwnerSeat = 0; Conv.SkillId = TEXT("SK_3B_CONV_GRP"); Conv.HandlerId = TEXT("EFF_C");
		Conv.Channel = EHKSourceChannel::Active; Conv.bAllowVirtualConvert = true;
		Conv.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; Conv.AllowedAuthRoles = { EHKCardRole::Trick };
		Conv.AllowedEffectiveCardIds = { TEXT("CARD_BEACON_FIRE") };
		Cfg.AuthSources.Add(Conv);
		FHKProbSourceSpec WrongSeal;
		WrongSeal.OwnerSeat = 0; WrongSeal.SkillId = TEXT("SK_3B_WRONG_SEAL"); WrongSeal.HookKind = EHKProbHookKind::GroupCardTrigger;
		WrongSeal.RequiredEffectiveCardId = TEXT("CARD_ARROW_BARRAGE"); WrongSeal.UnitKind = EHKProbUnitGranularity::PerCard; WrongSeal.BasePermyriad = 10000;
		Cfg.ProbSources = { WrongSeal };
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_GRP_M07"), EHKAtomicMoment::M07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::SuspendConfirmOnly, false));
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_GRP_C07"), EHKAtomicMoment::C07, EHKSubscriptionRelation::Actor, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3B错印转化开局"), K.TryStart(Cfg, Err))) return false;
		uint64 CId = 0ULL; uint32 CGen = 0U;
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_3B_CONV_GRP")) { CId = Inst.SourceInstanceId; CGen = Inst.SourceGeneration; } }
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::GroupSavage; In.EffectiveCardId = TEXT("CARD_BEACON_FIRE");
		In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 }; In.Amount = 1;
		In.SourceKey = TEXT("SK_3B_CONV_GRP"); In.SourceInstanceId = CId; In.SourceGeneration = CGen;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("3B发起转化烽火"), K.TryBeginTrick(In, Ev, Err));
		TestEqual(TEXT("3B首停M07"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_GRP_M07")));
		TestEqual(TEXT("3B M07期间C07未提前发布"), K.CountFactsByMoment(EHKAtomicMoment::C07), 0);
		TestTrue(TEXT("3B恢复M07"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("3B次停C07(随冻结C03延后)"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_GRP_C07")));
		while (K.HasOpenRequest()) TestTrue(TEXT("3B推进"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("3B错印不触发强化(仍受1伤)"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("3B C07恰发1次不重复"), K.CountFactsByMoment(EHKAtomicMoment::C07), 1);
	}

	// 3C. 写前联合预留：恰足（3）放行，差一（2）写前零改区/不扣授权额度/不抽样拒绝且无残留预留；仅单窗（2）放行
	{
		for (int32 BudgetCap : { 2, 3 })
		{
			TArray<FHeroKillDeckEntry> Deck = {
				MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7),
				MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
				MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6)
			};
			auto Cfg = MakeConfig(320303ULL + BudgetCap, 2, 1, Deck);
			FHKSourceRegistrationSpec Auth;
			Auth.OwnerSeat = 0; Auth.SkillId = TEXT("SK_3B_BUD_AUTH"); Auth.HandlerId = TEXT("EFF_B");
			Auth.Channel = EHKSourceChannel::Active; Auth.bAllowVirtualConvert = true; Auth.LimitPerTurn = 1;
			Auth.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; Auth.AllowedAuthRoles = { EHKCardRole::Trick };
			Auth.AllowedEffectiveCardIds = { TEXT("CARD_BEACON_FIRE") };
			Cfg.AuthSources.Add(Auth);
			FHKProbSourceSpec Prob;
			Prob.OwnerSeat = 0; Prob.SkillId = TEXT("SK_3B_BUD_PROB"); Prob.HookKind = EHKProbHookKind::GroupCardTrigger;
			Prob.RequiredEffectiveCardId = TEXT("CARD_BEACON_FIRE"); Prob.UnitKind = EHKProbUnitGranularity::PerCard; Prob.BasePermyriad = 10000;
			Cfg.ProbSources = { Prob };
			Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_BUD_M07"), EHKAtomicMoment::M07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::SuspendConfirmOnly, false));
			Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_BUD_C03"), EHKAtomicMoment::C03, EHKSubscriptionRelation::Actor, EHKFlowListenerAction::SuspendConfirmOnly, false));
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("3C预算局开局"), K.TryStart(Cfg, Err))) return false;
			uint64 AuthId = 0ULL; uint32 AuthGen = 0U;
			for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_3B_BUD_AUTH")) { AuthId = Inst.SourceInstanceId; AuthGen = Inst.SourceGeneration; } }
			TestTrue(TEXT("3C设置根预算"), K.TestOnly_SetMaxRootBudget(BudgetCap, Err));
			const int32 BeaconId = K.GetZones().GetHandCards(0)[0];
			const uint64 SkillDrawsBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
			FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::GroupSavage; In.EffectiveCardId = TEXT("CARD_BEACON_FIRE");
			In.BackingCardIds = { BeaconId }; In.TargetSeats = { 1 }; In.Amount = 1;
			In.SourceKey = TEXT("SK_3B_BUD_AUTH"); In.SourceInstanceId = AuthId; In.SourceGeneration = AuthGen;
			uint64 Ev = 0ULL;
			const bool bOk = K.TryBeginTrick(In, Ev, Err);
			const FHKSourceInstance* AuthAfter = K.GetRegistry().FindInstance(AuthId);
			if (BudgetCap == 2)
			{
				TestFalse(TEXT("3C差一(2<3)写前拒绝"), bOk);
				TestEqual(TEXT("3C拒绝码为BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
				TestEqual(TEXT("3C拒绝于写前预留阶段"), K.GetDiagnostic().LastSource, FString(TEXT("TrickBeginPreReserve")));
				TestTrue(TEXT("3C拒绝后底牌仍在席0手牌"), K.GetZones().GetHandCards(0).Contains(BeaconId));
				TestEqual(TEXT("3C拒绝后无残留预留"), K.GetBudget().ReservedCount, 0);
				TestEqual(TEXT("3C拒绝后授权额度未扣"), AuthAfter ? AuthAfter->UsedThisTurn : -1, 0);
				TestEqual(TEXT("3C拒绝后未抽样概率"), K.GetProbabilityRuntime().GetRecords().Num(), 0);
				TestEqual(TEXT("3C拒绝后技能随机流未推进"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBefore);
				TestTrue(TEXT("3C拒绝后零移牌/用牌事实"),
					K.CountFactsByMoment(EHKAtomicMoment::M02) == 0
					&& K.CountFactsByMoment(EHKAtomicMoment::M03) == 0
					&& K.CountFactsByMoment(EHKAtomicMoment::M07) == 0
					&& K.CountFactsByMoment(EHKAtomicMoment::C03) == 0);
			}
			else
			{
				TestTrue(TEXT("3C恰足(3==3)受理"), bOk);
				TestEqual(TEXT("3C恰足授权额度已扣1"), AuthAfter ? AuthAfter->UsedThisTurn : -1, 1);
				TestEqual(TEXT("3C恰足停M07"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_BUD_M07")));
				TestTrue(TEXT("3C恢复M07"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
				TestEqual(TEXT("3C恰足停C03"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_BUD_C03")));
			}
		}

		// 仅单窗对照：席 0 持 2 张牌（非末手无 M07），仅挂 C03 窗 -> 预算 2 放行，预算 1 写前拒绝（PROPOSAL.md:105）
		for (int32 SingleCap : { 1, 2 })
		{
			TArray<FHeroKillDeckEntry> Deck = {
				MakeCard(TEXT("CARD_BEACON_FIRE"), EHeroKillCardSuit::Spade, 7),
				MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
				MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6),
				MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8),
				MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9)
			};
			auto Cfg = MakeConfig(320320ULL + SingleCap, 2, 2, Deck);
			Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3B_SINGLE_C03"), EHKAtomicMoment::C03, EHKSubscriptionRelation::Actor, EHKFlowListenerAction::SuspendConfirmOnly, false));
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("3C单窗局开局"), K.TryStart(Cfg, Err))) return false;
			TestTrue(TEXT("3C单窗设置预算"), K.TestOnly_SetMaxRootBudget(SingleCap, Err));
			const int32 BeaconId = K.GetZones().GetHandCards(0)[0];
			FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::GroupSavage; In.EffectiveCardId = TEXT("CARD_BEACON_FIRE");
			In.BackingCardIds = { BeaconId }; In.TargetSeats = { 1 }; In.Amount = 1;
			uint64 Ev = 0ULL;
			const bool bOk = K.TryBeginTrick(In, Ev, Err);
			if (SingleCap == 1)
			{
				TestFalse(TEXT("3C单窗差一(1<2)写前拒绝"), bOk);
				TestEqual(TEXT("3C单窗拒绝码为BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
				TestEqual(TEXT("3C单窗拒绝于写前预留阶段"), K.GetDiagnostic().LastSource, FString(TEXT("TrickBeginPreReserve")));
				TestTrue(TEXT("3C单窗拒绝后底牌仍在手"), K.GetZones().GetHandCards(0).Contains(BeaconId));
				TestEqual(TEXT("3C单窗拒绝后无残留预留"), K.GetBudget().ReservedCount, 0);
			}
			else
			{
				TestTrue(TEXT("3C仅单窗预算2放行"), bOk);
				TestEqual(TEXT("3C仅单窗停C03"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3B_SINGLE_C03")));
			}
		}
	}

	// 3D. 非群攻 UseCard 保持同包，必要移动含末手 M07 排在 C03 前
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 8)
		};
		auto Cfg = MakeConfig(320309ULL, 2, 1, Deck);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3D非群攻开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDraw; In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 0 }; In.Amount = 2;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("3D发起非群攻无中"), K.TryBeginTrick(In, Ev, Err));
		while (K.HasOpenRequest()) TestTrue(TEXT("3D结清"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		const int32 M07Idx = FindFirstFactIndex(K, EHKAtomicMoment::M07);
		const int32 C03Idx = FindFirstFactIndex(K, EHKAtomicMoment::C03);
		TestTrue(TEXT("3D存在M07与C03"), M07Idx != INDEX_NONE && C03Idx != INDEX_NONE);
		TestTrue(TEXT("3D非群攻M07排在C03前"), M07Idx < C03Idx);
	}
	return true;
}

// 3B-4（HK012-3B-01）：带 1 牌费用的可选 C03 监听在提交瞬间缺牌，预演与冻结候选必须同源，临界预算必须写前拒绝不得写后封口
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3B_DeferredC03CostShortageBudgetTest, "HeroKill.HK012.3B.GroupTrickDeferredC03CostShortageBudget", HK012GroupHarvest3BTests::Flags)
bool FHeroKillHK012_3B_DeferredC03CostShortageBudgetTest::RunTest(const FString& Parameters)
{
	using namespace HK012GroupHarvest3BTests;
	FString Err;

	for (int32 BudgetCap : { 1, 2, 4 })
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_BEACON_FIRE"), EHeroKillCardSuit::Spade, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6)
		};
		auto Cfg = MakeConfig(320400ULL + BudgetCap, 2, 1, Deck);
		FHKFlowListenerSpec CostC03 = MakeListener(1, TEXT("SK_3B_COST_C03"), EHKAtomicMoment::C03, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false);
		CostC03.bRequireDiscardCost = true;
		Cfg.Listeners.Add(CostC03);
		FHKProbSourceSpec Prob;
		Prob.OwnerSeat = 0; Prob.SkillId = TEXT("SK_3B_COST_PWR"); Prob.HookKind = EHKProbHookKind::GroupCardTrigger;
		Prob.RequiredEffectiveCardId = TEXT("CARD_BEACON_FIRE"); Prob.UnitKind = EHKProbUnitGranularity::PerCard; Prob.BasePermyriad = 10000;
		Cfg.ProbSources = { Prob };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3B01开局"), K.TryStart(Cfg, Err))) return false;
		// 清空席 1 手牌（无装备），使带 1 牌费用的可选 C03 监听在提交瞬间暂缺费用牌。
		const int32 Seat1HandCard = K.GetZones().GetHandCards(1)[0];
		if (!TestTrue(TEXT("3B01置空席1手牌"), K.TestOnly_MoveCardDirect(Seat1HandCard, FHeroKillCardLocation::MakeDiscardPile(), Err))) return false;
		TestEqual(TEXT("3B01席1空手"), K.GetZones().GetHandCards(1).Num(), 0);
		TestTrue(TEXT("3B01设置根预算"), K.TestOnly_SetMaxRootBudget(BudgetCap, Err));

		const int32 BeaconId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::GroupSavage; In.EffectiveCardId = TEXT("CARD_BEACON_FIRE");
		In.BackingCardIds = { BeaconId }; In.TargetSeats = { 1 }; In.Amount = 1;
		uint64 Ev = 0ULL;
		const bool bOk = K.TryBeginTrick(In, Ev, Err);

		if (BudgetCap == 1)
		{
			TestFalse(TEXT("3B01差一(1<2)写前拒绝"), bOk);
			TestEqual(TEXT("3B01差一故障码BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
			TestEqual(TEXT("3B01差一拒绝于写前预留阶段而非写后PostEventWindow"), K.GetDiagnostic().LastSource, FString(TEXT("TrickBeginPreReserve")));
			TestTrue(TEXT("3B01差一底牌仍在席0手牌"), K.GetZones().GetHandCards(0).Contains(BeaconId));
			TestEqual(TEXT("3B01差一无残留预留"), K.GetBudget().ReservedCount, 0);
			TestEqual(TEXT("3B01差一未抽样概率"), K.GetProbabilityRuntime().GetRecords().Num(), 0);
			TestTrue(TEXT("3B01差一零移牌/用牌事实"),
				K.CountFactsByMoment(EHKAtomicMoment::M02) == 0
				&& K.CountFactsByMoment(EHKAtomicMoment::M03) == 0
				&& K.CountFactsByMoment(EHKAtomicMoment::M07) == 0
				&& K.CountFactsByMoment(EHKAtomicMoment::C03) == 0);
		}
		else if (BudgetCap == 2)
		{
			// 恰足预留 Trick(1) + 延后C03(1)：C03 窗必能消费预留槽，不因 PostEventWindow 超预算封口。
			TestTrue(TEXT("3B01预算2不死于PostEventWindow"), K.GetDiagnostic().LastSource != TEXT("PostEventWindow"));
			TestEqual(TEXT("3B01预算2无残留预留"), K.GetBudget().ReservedCount, 0);
		}
		else
		{
			TestTrue(TEXT("3B01充足(4)受理"), bOk);
			TestEqual(TEXT("3B01充足不故障封口"), K.GetOutcome(), EHKBattleOutcome::InProgress);
			while (K.HasOpenRequest()) TestTrue(TEXT("3B01推进"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
			TestEqual(TEXT("3B01充足正常结清且受锁威力2伤"), K.FindPlayer(1)->CurrentHp, 2);
		}
	}
	return true;
}

#endif
