// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B Review R4 修复 2 项（防具独立闪避机会、付血妙计模仿结算）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，2 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28BR4Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S28B_R4"); Cfg.Deck.Name = TEXT("S28B R4 牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 12; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = (i == 0) ? TEXT("CARD_STRIKE") : (i == 1 ? TEXT("CARD_DODGE") : TEXT("CARD_OTHER"));
			E.Suit = EHeroKillCardSuit::Spade; FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR4ArmorOpportunityTest, "HeroKill.S28B.ReviewR4.ArmorIndependentDodgeOpportunity", HeroKillS28BR4Tests::Flags)
bool FHeroKillS28BR4ArmorOpportunityTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR4Tests::MakeConfig(2881ULL);
	Cfg.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
	// 防具判黑失败后同一次闪避机会不得再次重复发动防具，但仍可手牌出闪
	FHKFlowDecisionSubmission Armor = HKLoadoutParity::Reply(K, true); Armor.bUseArmorZeroBacking = true;
	TestTrue(TEXT("首次防具判黑失败"), K.SubmitDecision(Armor, Err));
	FHKFlowDecisionSubmission Armor2 = HKLoadoutParity::Reply(K, true); Armor2.bUseArmorZeroBacking = true;
	TestFalse(TEXT("同次响应禁止二次发动防具"), K.SubmitDecision(Armor2, Err));
	FHKFlowDecisionSubmission Dodge = HKLoadoutParity::Reply(K, true); Dodge.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("随后手牌出闪免伤"), K.SubmitDecision(Dodge, Err));
	TestEqual(TEXT("席1无伤"), K.FindPlayer(1)->CurrentHp, 4);
	for (bool bFirstRed : {false, true})
	{
		auto Two = Cfg;
		Two.SeatProfiles.FindOrAdd(0).StrikeRequiredDodgeCount = 2;
		if (bFirstRed) Two.Deck.Entries[4].Suit = EHeroKillCardSuit::Heart;
		Two.Deck.Entries[5].Suit = EHeroKillCardSuit::Heart;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("双闪局"), B.TryStart(Two, Err) && B.TryBeginStrike(In, Ev, Err))) return false;
		auto First = HKLoadoutParity::Reply(B, true);
		First.bUseArmorZeroBacking = true;
		const uint64 FirstSeq = B.GetOpenRequest().RequestSeq;
		const int32 FlipCard1 = B.GetZones().GetDrawPile()[0];
		const int32 FlipCard2 = B.GetZones().GetDrawPile()[1];
		if (!TestTrue(TEXT("第一闪独立判定"), B.SubmitDecision(First, Err))) return false;
		if (!bFirstRed)
		{
			auto Hand = HKLoadoutParity::Reply(B, true);
			Hand.ChosenEntityCardId = B.GetZones().GetHandCards(1)[0];
			if (!TestTrue(TEXT("黑判后交手闪"), B.SubmitDecision(Hand, Err))) return false;
		}
		TestEqual(TEXT("第二闪仍需响应"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		const uint64 SecondSeq = B.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("第二闪重签新请求号"), SecondSeq > FirstSeq);
		auto Second = HKLoadoutParity::Reply(B, true);
		Second.bUseArmorZeroBacking = true;
		TestTrue(TEXT("第二闪可重新判定"), B.SubmitDecision(Second, Err));
		TestEqual(TEXT("两次判定"), B.CountFactsByMoment(EHKAtomicMoment::J04), 2);
		TestTrue(TEXT("两张翻牌均已离开摸牌堆入弃堆"), B.GetZones().GetDiscardPile().Contains(FlipCard1) && B.GetZones().GetDiscardPile().Contains(FlipCard2));
		TestEqual(TEXT("按首判结果支付手闪"), B.GetZones().GetHandCards(1).Num(), bFirstRed ? 2 : 1);
		TestEqual(TEXT("双闪无伤"), B.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("结清守恒"), !B.HasOpenRequest() && B.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR4PayMiaojiImitateTest, "HeroKill.S28B.ReviewR4.PayHpMiaojiImitateSettlement", HeroKillS28BR4Tests::Flags)
bool FHeroKillS28BR4PayMiaojiImitateTest::RunTest(const FString& Parameters)
{
	// 授权转化具体锦囊（无中生有）结算
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR4Tests::MakeConfig(2882ULL);
	Cfg.Seats[0].InitialHp = 2;
	FHKSourceRegistrationSpec TrickConv;
	TrickConv.OwnerSeat = 0; TrickConv.SkillId = TEXT("SK_MIAOJI"); TrickConv.HandlerId = TEXT("EFF_CONV_TRICK");
	TrickConv.Channel = EHKSourceChannel::Active; TrickConv.bAllowVirtualConvert = true;
	TrickConv.MinBackingCards = 1; TrickConv.MaxBackingCards = 1;
	TrickConv.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse };
	TrickConv.AllowedAuthRoles = { EHKCardRole::Trick };
	TrickConv.AllowedEffectiveCardIds = { TEXT("CARD_DEMO_DRAW_TWO") };
	Cfg.AuthSources.Add(TrickConv);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const auto& Inst = K.GetRegistry().GetAllInstances()[0];
	const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
	FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDraw; TIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	TIn.BackingCardIds = { K.GetZones().GetHandCards(0)[1] }; TIn.TargetSeats = { 0 }; TIn.Amount = 2;
	TIn.SourceKey = TEXT("SK_MIAOJI"); TIn.SourceInstanceId = Inst.SourceInstanceId; TIn.SourceGeneration = Inst.SourceGeneration;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("授权转化无中生有成功"), K.TryBeginTrick(TIn, Ev, Err));
	TestTrue(TEXT("结清无懈"), HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("手牌净增 1"), K.GetZones().GetHandCards(0).Num(), Hand0 + 1);
	TestTrue(TEXT("二血可付"), K.TryPayHp(0, 1, TEXT("PayHp"), Err));
	TestFalse(TEXT("一血拒付"), K.TryPayHp(0, 1, TEXT("PayHp"), Err));
	TestEqual(TEXT("拒付保留一血"), K.FindPlayer(0)->CurrentHp, 1);

	// 2. 妙计只给锦囊使用者（他席妙计持有者不摸牌）+ 无记录仿用零移牌拒 + 仿用实付触发妙计 + 限次 1 二次仿用拒绝。
	{
		FHKBattleFlowStartConfig MCfg = HeroKillS28BR4Tests::MakeConfig(28821ULL);
		MCfg.OpeningCardsPerSeat = 3;
		MCfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		for (int32 Seat : {0, 1})
		{
			FHKFlowListenerSpec Mj;
			Mj.Registration.OwnerSeat = Seat; Mj.Registration.SkillId = FString::Printf(TEXT("SK_R4_MJ_%d"), Seat);
			Mj.Registration.HandlerId = TEXT("EFF_DRAW"); Mj.Registration.ListenMoment = EHKAtomicMoment::C03;
			Mj.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor; Mj.Registration.bMandatory = true;
			Mj.Action = EHKFlowListenerAction::DrawOnTrickUse; Mj.IntParam = 1;
			MCfg.Listeners.Add(Mj);
		}
		FHKSourceRegistrationSpec Imit;
		Imit.OwnerSeat = 0; Imit.SkillId = TEXT("SK_R4_IMIT"); Imit.HandlerId = TEXT("EFF_IMIT");
		Imit.Channel = EHKSourceChannel::Active; Imit.bAllowVirtualConvert = true; Imit.LimitPerTurn = 1;
		Imit.AllowedAuthPurposes = { EHKSourceAuthPurpose::ImitateTrick }; Imit.AllowedAuthRoles = { EHKCardRole::Trick };
		Imit.AllowedEffectiveCardIds = { TEXT("CARD_DEMO_DRAW_TWO") };
		MCfg.AuthSources.Add(Imit);
		FHKBattleFlowKernel M;
		if (!TestTrue(TEXT("妙计仿用局开局"), M.TryStart(MCfg, Err))) return false;
		uint64 IId = 0ULL; uint32 IGen = 0U;
		for (const auto& I : M.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == TEXT("SK_R4_IMIT")) { IId = I.SourceInstanceId; IGen = I.SourceGeneration; break; } }
		const auto H0 = M.GetZones().GetHandCards(0);
		const int32 Seat1Before = M.GetZones().GetHandCards(1).Num();
		const uint64 MovePre = M.GetZones().GetLastMoveSeq();
		FHKTrickActionInput Im; Im.ActorSeat = 0; Im.Kind = EHKTrickKind::NormalDraw; Im.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		Im.BackingCardIds = { H0[1] }; Im.TargetSeats = { 0 }; Im.Amount = 2;
		Im.SourceKey = TEXT("SK_R4_IMIT"); Im.SourceInstanceId = IId; Im.SourceGeneration = IGen;
		TestFalse(TEXT("无主动记录禁止仿用"), M.TryBeginTrick(Im, Ev, Err));
		TestEqual(TEXT("无记录拒绝零移牌"), M.GetZones().GetLastMoveSeq(), MovePre);
		TestEqual(TEXT("无记录拒绝零扣次"), M.GetRegistry().FindInstance(IId)->UsedThisTurn, 0);

		const int32 TopCardPre = M.GetZones().GetDrawPile()[0];
		FHKTrickActionInput Nat; Nat.ActorSeat = 0; Nat.Kind = EHKTrickKind::NormalDraw; Nat.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		Nat.BackingCardIds = { H0[0] }; Nat.TargetSeats = { 0 }; Nat.Amount = 2;
		TestTrue(TEXT("原生无中生有触发使用者妙计"), M.TryBeginTrick(Nat, Ev, Err) && HKLoadoutParity::DeclineAll(M, Err));
		TestTrue(TEXT("妙计将牌顶实体发给使用者"), M.GetZones().GetHandCards(0).Contains(TopCardPre));
		TestEqual(TEXT("他席妙计持有者手牌不变"), M.GetZones().GetHandCards(1).Num(), Seat1Before);
		const int32 HandBeforeIm = M.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("合法仿用并触发妙计"), M.TryBeginTrick(Im, Ev, Err) && HKLoadoutParity::DeclineAll(M, Err));
		TestTrue(TEXT("仿用底牌入弃堆"), M.GetZones().GetDiscardPile().Contains(H0[1]));
		TestEqual(TEXT("仿用付1+妙计1+本体2=净增2"), M.GetZones().GetHandCards(0).Num(), HandBeforeIm + 2);
		TestEqual(TEXT("仿用产 C08"), M.CountFactsByMoment(EHKAtomicMoment::C08), 1);
		Im.BackingCardIds = { H0[2] };
		const int32 HandAfterIm = M.GetZones().GetHandCards(0).Num();
		TestFalse(TEXT("限次 1 二次仿用拒绝"), M.TryBeginTrick(Im, Ev, Err));
		TestEqual(TEXT("二次拒绝手牌不增"), M.GetZones().GetHandCards(0).Num(), HandAfterIm);
		TestEqual(TEXT("二次拒绝不增计次"), M.GetRegistry().FindInstance(IId)->UsedThisTurn, 1);
		TestTrue(TEXT("妙计仿用局守恒"), M.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
