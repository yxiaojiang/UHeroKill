// 版权与工程归属：HeroKill
// 职责：HK-CORE-012 3A 专项正反例（B 项：ClaimSettlementBaseCard 真实 M11/M12 获得子树与防重回收、M09 有效异席原主校验、5+3 处 false 分支修正/恢复防重与排除反例）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、Kernel/HKCardMoveWritePoint.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，不触碰正式牌/将/印资产。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Kernel/HKCardMoveWritePoint.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK012BItem3ATests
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

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 NumSeats, int32 OpeningCards, const TArray<FHeroKillDeckEntry>& Entries, bool bStartInPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningCards;
		Cfg.bStartInPlayPhase = bStartInPlay;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.Deck.DeckId = TEXT("DECK_HK012_3A");
		Cfg.Deck.Name = TEXT("HK012 3A B项夹具");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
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

	static int32 CountMomentWithReason(const FHKBattleFlowKernel& K, EHKAtomicMoment Moment, const TCHAR* ReasonTag)
	{
		int32 Count = 0;
		for (const auto& F : K.GetPublishedFacts())
		{
			if (F.Moment == Moment && F.ReasonTag == ReasonTag)
			{
				++Count;
			}
		}
		return Count;
	}

	static bool HasLogContaining(const FHKBattleFlowKernel& K, const TCHAR* Substring)
	{
		for (const FString& Line : K.GetExecutionLog())
		{
			if (Line.Contains(Substring))
			{
				return true;
			}
		}
		return false;
	}
}

// 3A-1：单底伤害 ClaimSettlementBaseCard 触发真实 M11/M12 获得子树（等待结束后才恢复父动作、不重复回收、无 M09）及负例边界
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3A_ClaimSubtreeTest, "HeroKill.HK012.3A.ClaimSettlementBaseCardSubtreeAndBounds", HK012BItem3ATests::Flags)
bool FHeroKillHK012_3A_ClaimSubtreeTest::RunTest(const FString& Parameters)
{
	using namespace HK012BItem3ATests;
	FString Err;

	// 1A. 正例：单底杀伤害 -> H09 ClaimSettlementBaseCard 必须触发真实 M11/M12 监听挂起，等待结束后才恢复父动作、不重复回收、M09 == 0
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 9),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 10)
		};
		auto Cfg = MakeConfig(310101ULL, 2, 2, Deck, true);
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_3A_CLAIM"), EHKAtomicMoment::H09, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::ClaimSettlementBaseCard, true));
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_3A_ON_M11"), EHKAtomicMoment::M11, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::RecoverHp, false, 1));
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_3A_ON_M12"), EHKAtomicMoment::M12, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, false, 1));

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("1A开局"), K.TryStart(Cfg, Err))) return false;
		const int32 StrikeId = K.GetZones().GetHandCards(0)[0];
		const int32 HandBefore = K.GetZones().GetHandCards(1).Num();

		FHKStrikeActionInput In;
		In.AttackerSeat = 0;
		In.BackingCardIds = { StrikeId };
		In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("1A出杀命中"), K.TryBeginStrike(In, Ev, Err))) return false;

		// 必须先停在 M11 可选确认，此时杀已入手、父攻击 A17 尚未收尾、未发 M09
		TestEqual(TEXT("1A先挂起于M11监听确认"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("1A首停标签为SK_3A_ON_M11"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3A_ON_M11")));
		TestTrue(TEXT("1A杀已真实入手席1"), K.GetZones().GetHandCards(1).Contains(StrikeId));
		TestTrue(TEXT("1A结算区已无杀"), K.GetZones().GetSettlementPile().IsEmpty());
		TestEqual(TEXT("1A等待期间父A17尚未完成"), K.CountFactsByMoment(EHKAtomicMoment::A17), 0);
		TestEqual(TEXT("1A结算底牌获得零M09"), K.CountFactsByMoment(EHKAtomicMoment::M09), 0);
		TestEqual(TEXT("1A已发1条M11"), K.CountFactsByMoment(EHKAtomicMoment::M11), 1);
		TestEqual(TEXT("1A已发1条M12"), K.CountFactsByMoment(EHKAtomicMoment::M12), 1);

		// 确认 M11 回复 1 点体力（4->3->4）后，应再停在 M12 可选确认
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			TestTrue(TEXT("1A确认M11回血"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		}
		TestEqual(TEXT("1A恢复后停在M12监听确认"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("1A次停标签为SK_3A_ON_M12"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3A_ON_M12")));
		TestEqual(TEXT("1AM11回血生效"), K.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("1AM12等待期间父A17仍未完成"), K.CountFactsByMoment(EHKAtomicMoment::A17), 0);

		// 确认 M12 摸 1 张（自动推进完 D04/后窗）并结束父攻击
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			TestTrue(TEXT("1A确认M12摸牌"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		}
		while (K.HasOpenRequest())
		{
			TestTrue(TEXT("1A结清剩余窗口"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("1A父动作A17最终完成一次"), K.CountFactsByMoment(EHKAtomicMoment::A17), 1);
		TestEqual(TEXT("1A席1手牌净增2(杀+摸1)"), K.GetZones().GetHandCards(1).Num(), HandBefore + 2);
		TestFalse(TEXT("1A杀未被重复回收入弃堆"), K.GetZones().GetDiscardPile().Contains(StrikeId));
		TestTrue(TEXT("1A记录跳过默认弃置"), HasLogContaining(K, TEXT("SettlementSkipDiscard")));
		TestEqual(TEXT("1A全程结算底牌M09为0"), K.CountFactsByMoment(EHKAtomicMoment::M09), 0);
		TestTrue(TEXT("1A实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 1B. 负例：前源取尽后次源无额外获得、M11/M12 各恰 1、M09 == 0
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8)
		};
		auto Cfg = MakeConfig(310102ULL, 2, 2, Deck, true);
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_3A_C1"), EHKAtomicMoment::H09, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::ClaimSettlementBaseCard, true));
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_3A_C2"), EHKAtomicMoment::H09, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::ClaimSettlementBaseCard, true));
		Cfg.SpecialDependencies.Add({ TEXT("SK_3A_C1"), TEXT("SK_3A_C2") });

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("1B开局"), K.TryStart(Cfg, Err))) return false;
		const int32 StrikeId = K.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("1B出杀"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("1B仅取走一次"), K.GetZones().GetHandCards(1).Contains(StrikeId));
		TestEqual(TEXT("1B M11恰1次"), K.CountFactsByMoment(EHKAtomicMoment::M11), 1);
		TestEqual(TEXT("1B M12恰1次"), K.CountFactsByMoment(EHKAtomicMoment::M12), 1);
		TestEqual(TEXT("1B M09为0"), K.CountFactsByMoment(EHKAtomicMoment::M09), 0);
		TestEqual(TEXT("1B未重复回收"), K.GetZones().GetDiscardPile().Num(), 0);
	}

	// 1C. 负例：无底牌（独立技能伤）零获得；阵亡零获得且底牌正常回收
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8)
		};
		auto CfgNoBase = MakeConfig(310103ULL, 2, 2, Deck, true);
		CfgNoBase.Listeners.Add(MakeListener(1, TEXT("SK_3A_NOBASE"), EHKAtomicMoment::H09, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::ClaimSettlementBaseCard, true));
		FHKBattleFlowKernel KNoBase;
		if (!TestTrue(TEXT("1C无底开局"), KNoBase.TryStart(CfgNoBase, Err))) return false;
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.Category = EHKDamageCategory::IndependentSkill; Dmg.BaseAmount = 1;
		uint64 DmgEv = 0ULL;
		TestTrue(TEXT("1C独立技能伤"), KNoBase.TryBeginDamage(Dmg, DmgEv, Err));
		TestEqual(TEXT("1C无底零M11"), KNoBase.CountFactsByMoment(EHKAtomicMoment::M11), 0);
		TestEqual(TEXT("1C无底零M12"), KNoBase.CountFactsByMoment(EHKAtomicMoment::M12), 0);
		TestEqual(TEXT("1C无底零M09"), KNoBase.CountFactsByMoment(EHKAtomicMoment::M09), 0);

		auto CfgDead = MakeConfig(310104ULL, 3, 1, Deck, true);
		CfgDead.Seats[1].InitialHp = 1;
		CfgDead.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		CfgDead.Listeners.Add(MakeListener(1, TEXT("SK_3A_DEAD"), EHKAtomicMoment::H09, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::ClaimSettlementBaseCard, true));
		FHKBattleFlowKernel KDead;
		if (!TestTrue(TEXT("1C阵亡开局"), KDead.TryStart(CfgDead, Err))) return false;
		const int32 StrikeId = KDead.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		uint64 StrikeEv = 0ULL;
		TestTrue(TEXT("1C致死出杀"), KDead.TryBeginStrike(In, StrikeEv, Err));
		while (KDead.HasOpenRequest())
		{
			TestTrue(TEXT("1C放弃救援"), KDead.SubmitDecision(HKLoadoutParity::Reply(KDead, false), Err));
		}
		TestFalse(TEXT("1C席1阵亡"), KDead.FindPlayer(1)->bAlive);
		TestEqual(TEXT("1C阵亡零M11"), KDead.CountFactsByMoment(EHKAtomicMoment::M11), 0);
		TestEqual(TEXT("1C阵亡零M12"), KDead.CountFactsByMoment(EHKAtomicMoment::M12), 0);
		TestEqual(TEXT("1C阵亡零M09"), KDead.CountFactsByMoment(EHKAtomicMoment::M09), 0);
		TestTrue(TEXT("1C致死杀正常入弃堆"), KDead.GetZones().GetDiscardPile().Contains(StrikeId));
	}
	return true;
}

// 3A-2：M09 严格要求有效异席原主（正例：探囊、借刀夺武器；反例：五谷、弃牌承接、结算底牌、无主区直接 StealTake）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3A_M09OwnerTest, "HeroKill.HK012.3A.M09ValidDiffSeatOwnerOnly", HK012BItem3ATests::Flags)
bool FHeroKillHK012_3A_M09OwnerTest::RunTest(const FString& Parameters)
{
	using namespace HK012BItem3ATests;
	FString Err;

	// 正例 1：真探囊（手牌 -> 手牌，异席有效原主）发 M09 == 1
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_DEMO_STEAL_ONE"), EHeroKillCardSuit::Spade, 3),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8)
		};
		auto Cfg = MakeConfig(310201ULL, 2, 1, Deck, true);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("探囊开局"), K.TryStart(Cfg, Err))) return false;
		const int32 StealId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput Trick;
		Trick.ActorSeat = 0; Trick.TargetSeats = { 1 }; Trick.BackingCardIds = { StealId };
		Trick.Kind = EHKTrickKind::NormalDiscardOrSteal; Trick.EffectiveCardId = TEXT("CARD_DEMO_STEAL_ONE"); Trick.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起探囊"), K.TryBeginTrick(Trick, Ev, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过探囊无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		auto Pick = HKLoadoutParity::Reply(K, true);
		Pick.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
		TestTrue(TEXT("选择偷取"), K.SubmitDecision(Pick, Err));
		TestEqual(TEXT("探囊正例M09==1"), K.CountFactsByMoment(EHKAtomicMoment::M09), 1);
		TestEqual(TEXT("探囊正例M11==1"), K.CountFactsByMoment(EHKAtomicMoment::M11), 1);
		TestEqual(TEXT("探囊正例M12==1"), K.CountFactsByMoment(EHKAtomicMoment::M12), 1);
	}

	// 正例 2：借刀夺武器（装备区 -> 手牌，异席有效原主）发 M09 == 1
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_COLLATERAL"), EHeroKillCardSuit::Club, 12),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 8),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 9)
		};
		auto Cfg = MakeConfig(310202ULL, 3, 1, Deck, true);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("借刀开局"), K.TryStart(Cfg, Err))) return false;
		const int32 CollId = K.GetZones().GetHandCards(0)[0];
		const int32 WeaponId = K.GetZones().GetDrawPile()[0];
		TestTrue(TEXT("布场席1武器"), K.TestOnly_MoveCardDirect(WeaponId, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
		FHKTrickActionInput Coll;
		Coll.ActorSeat = 0; Coll.Kind = EHKTrickKind::Collateral; Coll.EffectiveCardId = TEXT("CARD_COLLATERAL");
		Coll.BackingCardIds = { CollId }; Coll.TargetSeats = { 1 }; Coll.CollateralVictimSeat = 2; Coll.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起借刀"), K.TryBeginTrick(Coll, Ev, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过借刀无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("借刀等待选择"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::CollateralStrikeOrYield);
		TestTrue(TEXT("席1放弃交武器"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestTrue(TEXT("武器进入席0手牌"), K.GetZones().GetHandCards(0).Contains(WeaponId));
		TestEqual(TEXT("借刀夺武器正例M09==1"), K.CountFactsByMoment(EHKAtomicMoment::M09), 1);
		TestEqual(TEXT("借刀夺武器正例M11==1"), K.CountFactsByMoment(EHKAtomicMoment::M11), 1);
		TestEqual(TEXT("借刀夺武器正例M12==1"), K.CountFactsByMoment(EHKAtomicMoment::M12), 1);
	}

	// 反例 1：五谷公开池选牌（Settlement -> Hand）M09 == 0，保留 M11/M12
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9)
		};
		auto Cfg = MakeConfig(310203ULL, 2, 1, Deck, true);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("五谷开局"), K.TryStart(Cfg, Err))) return false;
		const int32 HarvestId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest; In.EffectiveCardId = TEXT("CARD_HARVEST");
		In.BackingCardIds = { HarvestId }; In.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起五谷"), K.TryBeginTrick(In, Ev, Err));
		while (K.HasOpenRequest())
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::HarvestPickCard)
			{
				auto P = HKLoadoutParity::Reply(K, true);
				P.ChosenEntityCardId = K.GetActiveHarvestPool()[0];
				TestTrue(TEXT("五谷选牌"), K.SubmitDecision(P, Err));
			}
			else
			{
				TestTrue(TEXT("跳过五谷无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
			}
		}
		TestEqual(TEXT("五谷反例M09==0"), K.CountFactsByMoment(EHKAtomicMoment::M09), 0);
		TestEqual(TEXT("五谷保留M11==2"), K.CountFactsByMoment(EHKAtomicMoment::M11), 2);
		TestEqual(TEXT("五谷保留M12==2"), K.CountFactsByMoment(EHKAtomicMoment::M12), 2);
	}

	// 反例 2：弃牌承接（DiscardPile -> Hand）M09 == 0，保留 M11/M12
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8)
		};
		auto Cfg = MakeConfig(310204ULL, 2, 1, Deck, true);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3A_INH"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::InheritDiscardedCards, true));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("承接开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DiscId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.TargetSeats = { 1 }; In.BackingCardIds = { DiscId };
		In.Kind = EHKTrickKind::NormalDiscardOrSteal; In.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE"); In.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起过拆"), K.TryBeginTrick(In, Ev, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过过拆无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		auto Pick = HKLoadoutParity::Reply(K, true);
		Pick.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
		TestTrue(TEXT("执行弃置并承接"), K.SubmitDecision(Pick, Err));
		TestEqual(TEXT("弃牌承接反例M09==0"), K.CountFactsByMoment(EHKAtomicMoment::M09), 0);
		TestEqual(TEXT("弃牌承接保留M11==1"), K.CountFactsByMoment(EHKAtomicMoment::M11), 1);
		TestEqual(TEXT("弃牌承接保留M12==1"), K.CountFactsByMoment(EHKAtomicMoment::M12), 1);
	}

	// 反例 3：无主区（DiscardPile/DrawPile/Settlement）直接 CommitMoveBatch(StealTake) M09 == 0
	{
		FHeroKillCardZoneManager Zones;
		FHeroKillDeckDefinition Def;
		Def.DeckId = TEXT("D_OWNERLESS"); Def.Name = TEXT("无主区StealTake"); Def.Version = TEXT("1.0");
		Def.bShuffle = false; Def.bAllowDiscardRecycle = true;
		Def.Entries = {
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 1),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 2),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 3)
		};
		Def.ExpectedTotalCount = 3;
		TestTrue(TEXT("初始化无主区牌堆"), Zones.InitializeFromDeck(Def, 2, Err));
		const int32 C1 = Zones.GetDrawPile()[0];
		const int32 C2 = Zones.GetDrawPile()[1];
		const int32 C3 = Zones.GetDrawPile()[2];
		FHeroKillCardMoveBatchRequest Prep;
		Prep.Items.Add({ C2, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeDiscardPile() });
		Prep.Items.Add({ C3, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeSettlement(77ULL) });
		TestTrue(TEXT("预置弃牌与结算牌"), Zones.MoveCards(Prep).bSuccess);

		FHKSourceRegistry Reg;
		TMap<int32, uint64> EquipMap;
		TMap<int32, FHKDelayedCardBinding> DelayMap;
		uint64 NextFact = 1ULL;
		auto CheckOwnerless = [&](int32 CardId, const FHeroKillCardLocation& From, const TCHAR* Label)
		{
			FHKCardMoveWriteInput Move;
			Move.BattleId = 310205ULL; Move.RootEventId = 1ULL; Move.EventId = 2ULL;
			Move.BusinessBatchId = NextFact; Move.CommitSeq = NextFact;
			Move.ActorSeat = 0; Move.TurnOwnerSeat = 0; Move.Reason = EHKCardMoveReason::StealTake; Move.ReasonTag = Label;
			Move.BatchRequest.Items.Add({ CardId, From, FHeroKillCardLocation::MakeHand(0) });
			const FHKCardMoveWriteResult Res = FHKCardMoveWritePoint::CommitMoveBatch(Zones, Reg, EquipMap, DelayMap, NextFact, Move);
			TestTrue(FString::Printf(TEXT("%s提交成功"), Label), Res.bSuccess);
			int32 M09Cnt = 0; int32 M11Cnt = 0; int32 M12Cnt = 0;
			for (const auto& F : Res.Projections)
			{
				if (F.Moment == EHKAtomicMoment::M09) ++M09Cnt;
				if (F.Moment == EHKAtomicMoment::M11) ++M11Cnt;
				if (F.Moment == EHKAtomicMoment::M12) ++M12Cnt;
			}
			TestEqual(FString::Printf(TEXT("%s反例M09==0"), Label), M09Cnt, 0);
			TestEqual(FString::Printf(TEXT("%s保留M11==1"), Label), M11Cnt, 1);
			TestEqual(FString::Printf(TEXT("%s保留M12==1"), Label), M12Cnt, 1);
		};
		CheckOwnerless(C1, FHeroKillCardLocation::MakeDrawPile(), TEXT("DrawPileSteal"));
		CheckOwnerless(C2, FHeroKillCardLocation::MakeDiscardPile(), TEXT("DiscardPileSteal"));
		CheckOwnerless(C3, FHeroKillCardLocation::MakeSettlement(77ULL), TEXT("SettlementSteal"));
	}
	return true;
}

// 3A-3：延时/无懈/拼点后置事实调度与恢复防重（不重复伤害/传递/跳过/回收）及 TestOnly_PlaceDelayedTrickSetup 排除反例
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3A_DelayedNullifyPindianTest, "HeroKill.HK012.3A.DelayedNullifyPindianPostMoveAndExclude", HK012BItem3ATests::Flags)
bool FHeroKillHK012_3A_DelayedNullifyPindianTest::RunTest(const FString& Parameters)
{
	using namespace HK012BItem3ATests;
	FString Err;

	// 3A. 延时被无懈抵消离区（HKDelayedFlow.cpp:387）触发 M17 等待，恢复后干净弃置且不重开无懈/判定
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_IMPRISON"), EHeroKillCardSuit::Spade, 6),
			MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 11),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5)
		};
		auto Cfg = MakeConfig(310301ULL, 2, 1, Deck, false);
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_3A_NEG_M17"), EHKAtomicMoment::M17, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3A延时抵消开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DelayId = K.GetZones().GetHandCards(0)[0];
		const int32 NullifyId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("3A布置乐思"), K.TestOnly_PlaceDelayedTrickSetup(0, DelayId, TEXT("CARD_IMPRISON"), false, Err));
		uint64 Ev = 0ULL;
		TestTrue(TEXT("3A启动判定"), K.TryBeginDelayedJudgmentPhase(0, Ev, Err));
		// 席 0 无懈放弃 -> 席 1 打无懈 -> 席 0 放弃反无懈
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 0)
		{
			TestTrue(TEXT("3A席0跳过无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("3A席1无懈询问"), K.GetOpenRequest().ResponderSeat, 1);
		auto NullReply = HKLoadoutParity::Reply(K, true); NullReply.ChosenEntityCardId = NullifyId;
		TestTrue(TEXT("3A席1打无懈抵消"), K.SubmitDecision(NullReply, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("3A跳过反无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("3A抵消弃置挂起于M17"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("3A停在SK_3A_NEG_M17"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3A_NEG_M17")));
		TestTrue(TEXT("3A恢复M17"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestFalse(TEXT("3A彻底结清无二次询问"), K.HasOpenRequest());
		TestTrue(TEXT("3A乐思入弃堆"), K.GetZones().GetDiscardPile().Contains(DelayId));
		TestEqual(TEXT("3A无M08"), K.CountFactsByMoment(EHKAtomicMoment::M08), 0);
		TestEqual(TEXT("3A J10恰1次"), K.CountFactsByMoment(EHKAtomicMoment::J10), 1);
	}

	// 3B. 手捧雷入结算（HKDelayedFlow.cpp:460）触发 M18 等待（伤前 HP==4）+ 雷伤后回收（HKDelayedFlow.cpp:544）触发 M02 等待，全程恰 1 次 3 点雷伤
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade, 1),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7), // 判定牌黑桃7命中
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8)
		};
		auto Cfg = MakeConfig(310302ULL, 2, 1, Deck, false);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3A_TH_M18"), EHKAtomicMoment::M18, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3A_TH_M02"), EHKAtomicMoment::M02, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3B雷开局"), K.TryStart(Cfg, Err))) return false;
		const int32 ThunderId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("3B布场雷"), K.TestOnly_PlaceDelayedTrickSetup(0, ThunderId, TEXT("CARD_LIGHTNING"), true, Err));
		uint64 Ev = 0ULL;
		TestTrue(TEXT("3B启动判定"), K.TryBeginDelayedJudgmentPhase(0, Ev, Err));
		bool bSawM18WaitBeforeDmg = false;
		bool bSawM02RecycleWait = false;
		while (K.HasOpenRequest())
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
			{
				const FString Tag = K.GetOpenRequest().PromptKey;
				if (Tag == TEXT("SK_3A_TH_M18") && CountMomentWithReason(K, EHKAtomicMoment::M18, TEXT("ThunderExplode")) > 0)
				{
					bSawM18WaitBeforeDmg = (K.FindPlayer(0)->CurrentHp == 4 && K.CountFactsByMoment(EHKAtomicMoment::H07) == 0);
				}
				else if (Tag == TEXT("SK_3A_TH_M02")
					&& CountMomentWithReason(K, EHKAtomicMoment::M02, TEXT("SettlementFinish")) > 0
					&& K.GetZones().GetDiscardPile().Contains(ThunderId))
				{
					bSawM02RecycleWait = true;
				}
			}
			TestTrue(TEXT("3B推进请求"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(TEXT("3B在雷伤前挂起M18"), bSawM18WaitBeforeDmg);
		TestTrue(TEXT("3B在雷回收时挂起M02"), bSawM02RecycleWait);
		TestEqual(TEXT("3B恢复后仅受1次3点雷伤(4->1)"), K.FindPlayer(0)->CurrentHp, 1);
		TestEqual(TEXT("3B H07恰1次"), K.CountFactsByMoment(EHKAtomicMoment::H07), 1);
		TestEqual(TEXT("3B J10恰1次"), K.CountFactsByMoment(EHKAtomicMoment::J10), 1);
		TestTrue(TEXT("3B雷入弃堆"), K.GetZones().GetDiscardPile().Contains(ThunderId));
		TestEqual(TEXT("3B无M08"), K.CountFactsByMoment(EHKAtomicMoment::M08), 0);
	}

	// 3C. 普通延时判完离区（HKDelayedFlow.cpp:496）触发 M17 等待，恢复后恰跳过出牌 1 次
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_IMPRISON"), EHeroKillCardSuit::Spade, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7), // 非红桃 -> 未中乐思，跳过出牌
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9)
		};
		auto Cfg = MakeConfig(310303ULL, 2, 1, Deck, false);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3A_FIN_M17"), EHKAtomicMoment::M17, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3C乐思开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DelayId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("3C布场乐思"), K.TestOnly_PlaceDelayedTrickSetup(0, DelayId, TEXT("CARD_IMPRISON"), false, Err));
		TestTrue(TEXT("3C推进判定"), K.TryAdvancePhase(Err));
		bool bSawM17Wait = false;
		while (K.HasOpenRequest())
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm && K.GetOpenRequest().PromptKey == TEXT("SK_3A_FIN_M17"))
			{
				bSawM17Wait = true;
			}
			TestTrue(TEXT("3C推进"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(TEXT("3C判完离区挂起M17"), bSawM17Wait);
		TestTrue(TEXT("3C进摸牌及出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		while (K.HasOpenRequest()) TestTrue(TEXT("3C结清"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("3C跳过出牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Discard);
		TestEqual(TEXT("3C T07恰1次"), K.CountFactsByMoment(EHKAtomicMoment::T07), 1);
		TestEqual(TEXT("3C无M08"), K.CountFactsByMoment(EHKAtomicMoment::M08), 0);
	}

	// 3D. 无懈结算回收（HKNullifyFlow.cpp:45）触发 M02 窗口，恢复后无重开无懈、无 M08
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart, 7),
			MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade, 11),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5)
		};
		auto Cfg = MakeConfig(310304ULL, 2, 1, Deck, true);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3A_NUL_M02"), EHKAtomicMoment::M02, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3D无懈回收开局"), K.TryStart(Cfg, Err))) return false;
		const int32 WzId = K.GetZones().GetHandCards(0)[0];
		const int32 NullId = K.GetZones().GetHandCards(1)[0];
		FHKTrickActionInput In; In.ActorSeat = 0; In.TargetSeats = { 0 }; In.Kind = EHKTrickKind::NormalDraw; In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In.BackingCardIds = { WzId }; In.Amount = 2;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("3D发起无中"), K.TryBeginTrick(In, Ev, Err));
		bool bSawNullifyRecycleM02 = false;
		bool bPlayedNullify = false;
		while (K.HasOpenRequest())
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 1 && !bPlayedNullify)
			{
				bPlayedNullify = true;
				auto R = HKLoadoutParity::Reply(K, true); R.ChosenEntityCardId = NullId;
				TestTrue(TEXT("3D席1打无懈"), K.SubmitDecision(R, Err));
				continue;
			}
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm
				&& K.GetOpenRequest().PromptKey == TEXT("SK_3A_NUL_M02")
				&& CountMomentWithReason(K, EHKAtomicMoment::M02, TEXT("SettlementFinish")) > 0
				&& K.GetZones().GetDiscardPile().Contains(NullId))
			{
				bSawNullifyRecycleM02 = true;
			}
			TestTrue(TEXT("3D推进"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(TEXT("3D无懈回收触发M02等待"), bSawNullifyRecycleM02);
		TestTrue(TEXT("3D无懈已入弃堆"), K.GetZones().GetDiscardPile().Contains(NullId));
		TestEqual(TEXT("3D无M08"), K.CountFactsByMoment(EHKAtomicMoment::M08), 0);
	}

	// 3E. 拼点结算回收（HKSpecialInteractionFlow.cpp:362）触发 M02 窗口，恢复后两牌入弃堆且无重复回收
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 10),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8)
		};
		auto Cfg = MakeConfig(310305ULL, 2, 1, Deck, true);
		FHKSourceRegistrationSpec Auth;
		Auth.OwnerSeat = 0; Auth.SkillId = TEXT("SK_3A_PIN"); Auth.bAllowZeroBacking = true;
		Auth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialPindian }; Auth.bSingleUseOpportunity = true;
		Cfg.AuthSources.Add(Auth);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3A_PIN_M02"), EHKAtomicMoment::M02, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3E拼点开局"), K.TryStart(Cfg, Err))) return false;
		FHKSpecialInteractionInput P;
		P.Kind = EHKSpecialInteractionKind::Pindian; P.ActorSeat = 0; P.TargetSeat = 1; P.SourceKey = Auth.SkillId;
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == Auth.SkillId) { P.SourceInstanceId = Inst.SourceInstanceId; P.SourceGeneration = Inst.SourceGeneration; }
		}
		uint64 Ev = 0ULL;
		TestTrue(TEXT("3E发起拼点"), K.TryBeginSpecialInteraction(P, Ev, Err));
		bool bSawPindianRecycleM02 = false;
		while (K.HasOpenRequest())
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::PindianSubmitCard)
			{
				const int32 S = K.GetOpenRequest().ResponderSeat;
				auto R = HKLoadoutParity::Reply(K, true); R.ChosenEntityCardId = K.GetZones().GetHandCards(S)[0];
				TestTrue(TEXT("3E提交拼点牌"), K.SubmitDecision(R, Err));
				continue;
			}
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm
				&& K.GetOpenRequest().PromptKey == TEXT("SK_3A_PIN_M02")
				&& CountMomentWithReason(K, EHKAtomicMoment::M02, TEXT("SettlementFinish")) > 0)
			{
				bSawPindianRecycleM02 = true;
			}
			TestTrue(TEXT("3E推进"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(TEXT("3E拼点回收触发M02等待"), bSawPindianRecycleM02);
		TestEqual(TEXT("3E两拼点牌入弃堆"), K.GetZones().GetDiscardPile().Num(), 2);
		TestEqual(TEXT("3E无M08"), K.CountFactsByMoment(EHKAtomicMoment::M08), 0);
	}

	// 3F. 排除项反例：TestOnly_PlaceDelayedTrickSetup（HKDelayedTestSupport.cpp:161）刻意关闭调度，不污染布场前条件
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_IMPRISON"), EHeroKillCardSuit::Spade, 6),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8)
		};
		auto Cfg = MakeConfig(310306ULL, 2, 1, Deck, false);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3A_SETUP_M16"), EHKAtomicMoment::M16, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::DrawCards, true, 1));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("3F排除反例开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DelayId = K.GetZones().GetHandCards(0)[0];
		const int32 DrawPileBefore = K.GetZones().GetDrawPile().Num();
		TestTrue(TEXT("3F布场调用"), K.TestOnly_PlaceDelayedTrickSetup(0, DelayId, TEXT("CARD_IMPRISON"), false, Err));
		TestEqual(TEXT("3F布场记录M16事实"), K.CountFactsByMoment(EHKAtomicMoment::M16), 1);
		TestEqual(TEXT("3F布场不触发监听摸牌"), K.GetZones().GetDrawPile().Num(), DrawPileBefore);
		TestFalse(TEXT("3F布场不打开窗口请求"), K.HasOpenRequest());
	}
	return true;
}

// 3A-4（HK012-3A-01 反例）：雷爆入结算后在 M17 窗口内发生非终局死亡，手捧雷必须回收至弃牌堆，不得滞留 Settlement
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3A_ThunderDeathLeakTest, "HeroKill.HK012.3A.ThunderDeathInM18WindowRecyclesSettlement", HK012BItem3ATests::Flags)
bool FHeroKillHK012_3A_ThunderDeathLeakTest::RunTest(const FString& Parameters)
{
	using namespace HK012BItem3ATests;
	FString Err;

	TArray<FHeroKillDeckEntry> Deck = {
		MakeCard(TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade, 1),
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6),
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 4), // 席0摸牌1
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 3),   // 席0摸牌2
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7),   // 席1判定牌黑桃7命中手捧雷
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8),
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 9)
	};
	auto Cfg = MakeConfig(310401ULL, 3, 1, Deck, false);
	Cfg.Seats[1].InitialHp = 1; // M17 窗口内受 1 点技能伤即非终局死亡
	FHKFlowListenerSpec KillOnM17 = MakeListener(2, TEXT("SK_3A_KILL_M17"), EHKAtomicMoment::M17, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::DealSkillDamage, true, 1);
	KillOnM17.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
	Cfg.Listeners.Add(KillOnM17);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("雷爆死亡开局"), K.TryStart(Cfg, Err))) return false;
	const int32 ThunderId = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("布场手捧雷至席1"), K.TestOnly_PlaceDelayedTrickSetup(1, ThunderId, TEXT("CARD_LIGHTNING"), true, Err));

	// 推进至席 1 回合判定阶段
	for (int32 Guard = 0; Guard < 32 && K.GetTurnOwnerSeat() != 1 && K.GetOutcome() == EHKBattleOutcome::InProgress; ++Guard)
	{
		if (K.HasOpenRequest())
		{
			if (!TestTrue(TEXT("结清席0请求"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err))) return false;
			continue;
		}
		const bool bOk = (K.GetPhase() == EHeroKillTurnPhase::Play)
			? K.TryEndPlay(K.GetTurnOwnerSeat(), Err)
			: K.TryAdvancePhase(Err);
		if (!TestTrue(TEXT("推进至席1"), bOk)) return false;
	}
	TestEqual(TEXT("到达席1回合"), K.GetTurnOwnerSeat(), 1);
	TestTrue(TEXT("席1进入判定阶段"), K.TryAdvancePhase(Err));
	for (int32 Guard = 0; Guard < 32 && K.HasOpenRequest(); ++Guard)
	{
		if (!TestTrue(TEXT("推进席1判定与死亡"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err))) break;
	}

	TestFalse(TEXT("席1已在M17窗口内阵亡"), K.FindPlayer(1)->bAlive);
	TestEqual(TEXT("3席非终局仍在进行"), K.GetOutcome(), EHKBattleOutcome::InProgress);
	TestTrue(TEXT("手捧雷已回收至弃牌堆"), K.GetZones().GetDiscardPile().Contains(ThunderId));
	TestTrue(TEXT("结算区彻底清空无滞留"), K.GetZones().GetSettlementPile().IsEmpty());
	TestEqual(TEXT("仅受席2技能伤1次(未重复雷伤)"), K.CountFactsByMoment(EHKAtomicMoment::H07), 1);
	TestEqual(TEXT("回合正常轮转至席2"), K.GetTurnOwnerSeat(), 2);
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

// 3A-5（HK012-3A-02 反例）：手捧雷被无懈抵消传递时必须先挂起 M17/M16 窗口，恢复后才发 J11/J10 且仅传递一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3A_NullifiedThunderPassTest, "HeroKill.HK012.3A.NullifiedThunderPassSuspendsBeforeJ11AndJ10", HK012BItem3ATests::Flags)
bool FHeroKillHK012_3A_NullifiedThunderPassTest::RunTest(const FString& Parameters)
{
	using namespace HK012BItem3ATests;
	FString Err;

	// A. 无懈抵消手捧雷传递：先停 SK_3A_PASS_M17（J11==0, J10==0），再停 SK_3A_PASS_J11（J11==1, J10==0），最终传递恰一次
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade, 1),
			MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 11),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5)
		};
		auto Cfg = MakeConfig(310501ULL, 2, 1, Deck, false);
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_3A_PASS_M17"), EHKAtomicMoment::M17, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3A_PASS_J11"), EHKAtomicMoment::J11, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("无懈传雷开局"), K.TryStart(Cfg, Err))) return false;
		const int32 ThunderId = K.GetZones().GetHandCards(0)[0];
		const int32 NullifyId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("布场手捧雷至席0"), K.TestOnly_PlaceDelayedTrickSetup(0, ThunderId, TEXT("CARD_LIGHTNING"), true, Err));
		uint64 Ev = 0ULL;
		TestTrue(TEXT("启动席0判定"), K.TryBeginDelayedJudgmentPhase(0, Ev, Err));
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 0)
		{
			TestTrue(TEXT("席0跳过无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		auto NullReply = HKLoadoutParity::Reply(K, true);
		NullReply.ChosenEntityCardId = NullifyId;
		TestTrue(TEXT("席1无懈抵消手捧雷"), K.SubmitDecision(NullReply, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过反无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}

		TestEqual(TEXT("先停在M17监听确认(不得被吞)"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("首停为SK_3A_PASS_M17"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3A_PASS_M17")));
		TestEqual(TEXT("M17挂起期间J11尚未发布"), K.CountFactsByMoment(EHKAtomicMoment::J11), 0);
		TestEqual(TEXT("M17挂起期间J10尚未发布"), K.CountFactsByMoment(EHKAtomicMoment::J10), 0);

		TestTrue(TEXT("恢复M17"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("再停在J11监听确认"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("次停为SK_3A_PASS_J11"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3A_PASS_J11")));
		TestEqual(TEXT("J11已发布恰1次"), K.CountFactsByMoment(EHKAtomicMoment::J11), 1);
		TestEqual(TEXT("J11挂起期间J10尚未发布"), K.CountFactsByMoment(EHKAtomicMoment::J10), 0);

		TestTrue(TEXT("恢复J11"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestFalse(TEXT("彻底结清"), K.HasOpenRequest());
		TestTrue(TEXT("手捧雷仅传递至席1一次"), K.GetZones().GetJudgmentCards(1).Contains(ThunderId) && K.GetZones().GetJudgmentCards(0).IsEmpty());
		TestEqual(TEXT("J11恰1次"), K.CountFactsByMoment(EHKAtomicMoment::J11), 1);
		TestEqual(TEXT("J10恰1次"), K.CountFactsByMoment(EHKAtomicMoment::J10), 1);
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// B. 未被无懈判定未中传雷：同样先停 M17 再发 J11/J10
	{
		TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade, 1),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 7), // 红桃安全 -> 触发传雷
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8)
		};
		auto Cfg = MakeConfig(310502ULL, 2, 1, Deck, false);
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_3A_UM_M17"), EHKAtomicMoment::M17, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("判未中传雷开局"), K.TryStart(Cfg, Err))) return false;
		const int32 ThunderId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("布场雷"), K.TestOnly_PlaceDelayedTrickSetup(0, ThunderId, TEXT("CARD_LIGHTNING"), true, Err));
		uint64 Ev = 0ULL;
		TestTrue(TEXT("启动判定"), K.TryBeginDelayedJudgmentPhase(0, Ev, Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("判未中传雷停在SK_3A_UM_M17"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_3A_UM_M17")));
		TestEqual(TEXT("M17挂起期间J11未发"), K.CountFactsByMoment(EHKAtomicMoment::J11), 0);
		while (K.HasOpenRequest()) TestTrue(TEXT("恢复"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestTrue(TEXT("雷已传至席1"), K.GetZones().GetJudgmentCards(1).Contains(ThunderId));
		TestEqual(TEXT("J11恰1次"), K.CountFactsByMoment(EHKAtomicMoment::J11), 1);
		TestEqual(TEXT("J10恰1次"), K.CountFactsByMoment(EHKAtomicMoment::J10), 1);
	}
	return true;
}

// 3A-6（P2-1 防覆写反例）：回收触发 BudgetExceeded 封口后不得被外层覆写为 InternalWriteFailure
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012_3A_RecycleBudgetFaultCodeTest, "HeroKill.HK012.3A.RecycleBudgetFaultPreservesCode", HK012BItem3ATests::Flags)
bool FHeroKillHK012_3A_RecycleBudgetFaultCodeTest::RunTest(const FString& Parameters)
{
	using namespace HK012BItem3ATests;
	FString Err;

	TArray<FHeroKillDeckEntry> Deck = {
		MakeCard(TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart, 7),
		MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade, 11),
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5)
	};
	auto Cfg = MakeConfig(310601ULL, 2, 1, Deck, true);
	Cfg.Listeners.Add(MakeListener(0, TEXT("SK_3A_REC_M02"), EHKAtomicMoment::M02, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false));
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("预算码测试开局"), K.TryStart(Cfg, Err))) return false;
	const int32 WzId = K.GetZones().GetHandCards(0)[0];
	const int32 NullId = K.GetZones().GetHandCards(1)[0];
	FHKTrickActionInput In; In.ActorSeat = 0; In.TargetSeats = { 0 }; In.Kind = EHKTrickKind::NormalDraw; In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); In.BackingCardIds = { WzId }; In.Amount = 2;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起无中"), K.TryBeginTrick(In, Ev, Err));
	bool bNullifyPlayed = false;
	bool bTightenedBeforeNullifyEnd = false;
	for (int32 Guard = 0; Guard < 16 && K.HasOpenRequest(); ++Guard)
	{
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 1 && !bNullifyPlayed)
		{
			bNullifyPlayed = true;
			auto R = HKLoadoutParity::Reply(K, true); R.ChosenEntityCardId = NullId;
			TestTrue(TEXT("席1打无懈"), K.SubmitDecision(R, Err));
			continue;
		}
		if (bNullifyPlayed && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm && !bTightenedBeforeNullifyEnd)
		{
			bTightenedBeforeNullifyEnd = true;
			// NullifyPlay 的 M02 窗返回后立即执行 NullifyRecycle(M02)，此时收紧预算确保回收内部触发 BudgetExceeded
			TestTrue(TEXT("收紧根预算至已用值"), K.TestOnly_SetMaxRootBudget(K.GetBudget().UsedCount + K.GetBudget().ReservedCount, Err));
		}
		if (!K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err))
		{
			break;
		}
	}
	TestEqual(TEXT("结果已故障封口"), K.GetOutcome(), EHKBattleOutcome::Faulted);
	TestEqual(TEXT("保留原始BudgetExceeded诊断码不被覆写"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
	return true;
}

#endif
