// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B Review R5 模仿记录参数与无懈校验（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR5ImitateRecordTest, "HeroKill.S28B.ReviewR5.ImitateRecordParamsAndNullify",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHeroKillS28BR5ImitateRecordTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg;
	Cfg.BattleId = 2891ULL; Cfg.BattleSeed = 2891ULL; Cfg.FirstActiveSeat = 0;
	Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
	Cfg.Deck.DeckId = TEXT("DECK_S28B_R5"); Cfg.Deck.Name = TEXT("S28B R5 牌表"); Cfg.Deck.Version = TEXT("1.0");
	Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
	const TCHAR* Ids[] = { TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_NULLIFY"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER") };
	for (int32 i = 0; i < 12; ++i)
	{
		FHeroKillDeckEntry E; E.CardId = Ids[i % UE_ARRAY_COUNT(Ids)];
		E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
		Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
	}
	for (int32 s = 0; s < 2; ++s)
	{
		FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
	}
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKTrickActionInput BadAmt; BadAmt.ActorSeat = 0; BadAmt.Kind = EHKTrickKind::NormalDraw; BadAmt.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	BadAmt.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; BadAmt.TargetSeats = { 0 }; BadAmt.Amount = 5; // 篡改固定摸牌数
	uint64 Ev = 0ULL;
	TestFalse(TEXT("篡改无中生有固定参数被拒"), K.TryBeginTrick(BadAmt, Ev, Err));
	BadAmt.Amount = 2;
	TestTrue(TEXT("合法无中生有发起并弹出无懈"), K.TryBeginTrick(BadAmt, Ev, Err));
	TestEqual(TEXT("进入无懈窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
	TestTrue(TEXT("结清无懈"), HKLoadoutParity::DeclineAll(K, Err));
	for (const FString& Card : TArray<FString>{TEXT("CARD_STRIKE"), TEXT("CARD_PEACH"), TEXT("CARD_DEMO_DELAY_SKIP"), TEXT("CARD_WEAPON"), TEXT("NEXT_TURN")})
	{
		auto Scenario = Cfg;
		Scenario.Deck.Entries[2].CardId = Card == TEXT("NEXT_TURN") ? TEXT("CARD_OTHER") : Card;
		Scenario.Seats[0].InitialHp = Card == TEXT("CARD_PEACH") ? 3 : 4;
		Scenario.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_PEACH")).Heal = 1;
		auto& Rule = Scenario.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"));
		Rule.CardId = TEXT("CARD_WEAPON");
		Rule.bIsEquipment = true;
		Rule.Slot = EHeroKillEquipmentSlot::Weapon;
		Rule.AttackRange = 2;
		FHKSourceRegistrationSpec Copy;
		Copy.OwnerSeat = 0;
		Copy.SkillId = TEXT("SK_DRAW_COPY");
		Copy.HandlerId = TEXT("AUTH_COPY");
		Copy.Channel = EHKSourceChannel::Active;
		Copy.bAllowVirtualConvert = true;
		Copy.AllowedAuthRoles = {EHKCardRole::Trick};
		Copy.AllowedEffectiveCardIds = {BadAmt.EffectiveCardId};
		Copy.AllowedAuthPurposes = {EHKSourceAuthPurpose::ImitateTrick};
		Scenario.AuthSources.Add(Copy);
		FHKBattleFlowKernel Live;
		if (!TestTrue(TEXT("前牌结清"), Live.TryStart(Scenario, Err) && Live.TryBeginTrick(BadAmt, Ev, Err)
			&& HKLoadoutParity::DeclineAll(Live, Err))) return false;
		bool bUsed = false;
		if (Card == TEXT("CARD_STRIKE"))
		{
			FHKStrikeActionInput Strike;
			Strike.AttackerSeat = 0;
			Strike.TargetSeats = {1};
			Strike.BackingCardIds = {3};
			bUsed = Live.TryBeginStrike(Strike, Ev, Err) && HKLoadoutParity::DeclineAll(Live, Err);
		}
		else if (Card == TEXT("CARD_PEACH")) bUsed = Live.TryPlayPeachCard(0, 3, {0}, Err);
		else if (Card == TEXT("CARD_WEAPON")) bUsed = Live.TryPlayEquipment(0, 3, Err);
		else if (Card == TEXT("CARD_DEMO_DELAY_SKIP")) bUsed = Live.TryPlaceDelayedTrick(0, 1, 3, Card, false, Err);
		else
		{
			bUsed = true;
			for (int32 Seat : {0, 1})
			{
				bUsed = bUsed && Live.GetTurnOwnerSeat() == Seat && Live.TryEndPlay(Seat, Err) && Live.TryAdvancePhase(Err)
					&& Live.TryAdvancePhase(Err) && HKLoadoutParity::AdvanceToPlay(Live, Err);
			}
		}
		if (!TestTrue(Card, bUsed)) { AddError(Err); return false; }
		const auto& Source = Live.GetRegistry().GetAllInstances()[0];
		auto Imitate = BadAmt;
		Imitate.SourceKey = Copy.SkillId;
		Imitate.SourceInstanceId = Source.SourceInstanceId;
		Imitate.SourceGeneration = Source.SourceGeneration;
		Imitate.BackingCardIds = {5};
		if (!TestTrue(TEXT("新底牌仍在手"), Live.GetZones().GetHandCards(0).Contains(5))) return false;
		const auto Before = Live.GetZones().GetLastMoveSeq();
		const uint64 ShuffleBefore = Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		const uint64 SkillRngBefore = Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const uint64 AiRngBefore = Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		TestFalse(Card + TEXT(" 后禁止回溯仿用"), Live.TryBeginTrick(Imitate, Ev, Err));
		TestTrue(TEXT("最近主动记录校验"), Err.Contains(TEXT("最近结清")));
		TestEqual(TEXT("不支付新底牌"), Live.GetZones().GetLastMoveSeq(), Before);
		TestEqual(TEXT("拒绝后零扣次"), Live.GetRegistry().FindInstance(Source.SourceInstanceId)->UsedThisTurn, 0);
		TestEqual(TEXT("拒绝后洗牌随机流不变"), Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);
		TestEqual(TEXT("拒绝后技能随机流不变"), Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillRngBefore);
		TestEqual(TEXT("拒绝后 AI 随机流不变"), Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), AiRngBefore);
		TestTrue(TEXT("无遗留请求"), !Live.HasOpenRequest() && Live.GetZones().VerifyConservation(Err));
	}
	// 原锦囊被无懈抵消结清后（抵消前妙计已触发），仍允许同回合仿用；转化锦囊不触发妙计。
	{
		auto NullCfg = Cfg;
		FHKFlowListenerSpec Mj;
		Mj.Registration.OwnerSeat = 0; Mj.Registration.SkillId = TEXT("SK_R5_MJ0");
		Mj.Registration.HandlerId = TEXT("EFF_DRAW"); Mj.Registration.ListenMoment = EHKAtomicMoment::C03;
		Mj.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor; Mj.Registration.bMandatory = true;
		Mj.Action = EHKFlowListenerAction::DrawOnTrickUse; Mj.IntParam = 1;
		NullCfg.Listeners.Add(Mj);
		FHKSourceRegistrationSpec Copy;
		Copy.OwnerSeat = 0; Copy.SkillId = TEXT("SK_R5_COPY"); Copy.HandlerId = TEXT("AUTH_COPY");
		Copy.Channel = EHKSourceChannel::Active; Copy.bAllowVirtualConvert = true;
		Copy.AllowedAuthRoles = { EHKCardRole::Trick }; Copy.AllowedEffectiveCardIds = { TEXT("CARD_DEMO_DRAW_TWO") };
		Copy.AllowedAuthPurposes = { EHKSourceAuthPurpose::ImitateTrick };
		FHKSourceRegistrationSpec Conv = Copy;
		Conv.SkillId = TEXT("SK_R5_CONV"); Conv.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse };
		NullCfg.AuthSources = { Copy, Conv };
		FHKBattleFlowKernel N;
		if (!TestTrue(TEXT("抵消后仿用局开局"), N.TryStart(NullCfg, Err))) return false;
		const auto H0 = N.GetZones().GetHandCards(0);
		const auto H1 = N.GetZones().GetHandCards(1);
		const int32 Hand0Init = H0.Num();
		BadAmt.BackingCardIds = { H0[0] };
		TestTrue(TEXT("打出原生无中生有"), N.TryBeginTrick(BadAmt, Ev, Err));
		TestEqual(TEXT("抵消询问前即触发妙计(付1补1持平)"), N.GetZones().GetHandCards(0).Num(), Hand0Init);
		if (N.GetOpenRequest().ResponderSeat == 0) TestTrue(TEXT("席0让过无懈"), N.SubmitDecision(HKLoadoutParity::Reply(N, false), Err));
		auto NullSub = HKLoadoutParity::Reply(N, true); NullSub.ChosenEntityCardId = H1[0];
		TestTrue(TEXT("席1无懈抵消原锦囊"), N.SubmitDecision(NullSub, Err) && HKLoadoutParity::DeclineAll(N, Err));
		uint64 CopyId = 0ULL, ConvId = 0ULL; uint32 CopyGen = 0U, ConvGen = 0U;
		for (const auto& I : N.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == TEXT("SK_R5_COPY")) { CopyId = I.SourceInstanceId; CopyGen = I.SourceGeneration; }
			if (I.Spec.SkillId == TEXT("SK_R5_CONV")) { ConvId = I.SourceInstanceId; ConvGen = I.SourceGeneration; }
		}
		auto Imit = BadAmt; Imit.BackingCardIds = { H0[1] };
		Imit.SourceKey = Copy.SkillId; Imit.SourceInstanceId = CopyId; Imit.SourceGeneration = CopyGen;
		const int32 HandBefore = N.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("原锦囊被抵消后仍可仿用"), N.TryBeginTrick(Imit, Ev, Err) && HKLoadoutParity::DeclineAll(N, Err));
		TestEqual(TEXT("仿用触发妙计并按原参数摸2(付1+妙计1+本体2)"), N.GetZones().GetHandCards(0).Num(), HandBefore - 1 + 1 + 2);
		const int32 HandBeforeConv = N.GetZones().GetHandCards(0).Num();
		auto ConvIn = BadAmt; ConvIn.BackingCardIds = { N.GetZones().GetHandCards(0)[0] };
		ConvIn.SourceKey = Conv.SkillId; ConvIn.SourceInstanceId = ConvId; ConvIn.SourceGeneration = ConvGen;
		TestTrue(TEXT("转化锦囊发起"), N.TryBeginTrick(ConvIn, Ev, Err));
		TestEqual(TEXT("转化锦囊询问前不触发妙计(付1补0)"), N.GetZones().GetHandCards(0).Num(), HandBeforeConv - 1);
		TestTrue(TEXT("转化锦囊结清"), HKLoadoutParity::DeclineAll(N, Err));
		TestTrue(TEXT("抵消后仿用守恒"), N.GetZones().VerifyConservation(Err));
	}
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
