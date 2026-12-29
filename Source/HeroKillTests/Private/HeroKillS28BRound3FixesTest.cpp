// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B Review R3 修复 3 项（防具判黑失败与转化花色、舍身牌堆耗尽无故障、羽刃/恶狼/妙计付血）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，3 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28BR3Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, EHeroKillCardSuit TopSuit = EHeroKillCardSuit::Spade)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S28B_R3"); Cfg.Deck.Name = TEXT("S28B R3 牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 10; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = (i == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_OTHER");
			E.Suit = (i >= 4) ? TopSuit : EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR3ArmorConvertTest, "HeroKill.S28B.ReviewR3.ArmorFailAndConvertColor", HeroKillS28BR3Tests::Flags)
bool FHeroKillS28BR3ArmorConvertTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR3Tests::MakeConfig(2871ULL, EHeroKillCardSuit::Spade);
	Cfg.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
	FHKFlowDecisionSubmission Armor = HKLoadoutParity::Reply(K, true); Armor.bUseArmorZeroBacking = true;
	TestTrue(TEXT("防具判黑失败后重新询问出闪"), K.SubmitDecision(Armor, Err));
	TestEqual(TEXT("仍处于出闪响应窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
	TestTrue(TEXT("放弃闪扣 1 血"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("席1扣1血"), K.FindPlayer(1)->CurrentHp, 3);
	Cfg.Deck.Entries[3].Suit = EHeroKillCardSuit::Club;
	auto& Convert = Cfg.AuthSources.AddDefaulted_GetRef();
	Convert.OwnerSeat = 1;
	Convert.SkillId = TEXT("SK_BLACK_DODGE");
	Convert.HandlerId = TEXT("EFF_CONV_D");
	Convert.Channel = EHKSourceChannel::Active;
	Convert.bAllowVirtualConvert = true;
	Convert.MinBackingCards = Convert.MaxBackingCards = 1;
	Convert.RequiredBackingColor = EHeroKillCardColor::Black;
	Convert.AllowedAuthPurposes = {EHKSourceAuthPurpose::DodgeResponse};
	Convert.AllowedAuthRoles = {EHKCardRole::Dodge};
	FHKBattleFlowKernel Live;
	if (!TestTrue(TEXT("判黑后转化局"), Live.TryStart(Cfg, Err) && Live.TryBeginStrike(In, Ev, Err))) return false;
	auto Judge = HKLoadoutParity::Reply(Live, true);
	Judge.bUseArmorZeroBacking = true;
	if (!TestTrue(TEXT("本次黑判"), Live.SubmitDecision(Judge, Err))) return false;
	const auto Seq = Live.GetZones().GetLastMoveSeq();
	auto Again = HKLoadoutParity::Reply(Live, true);
	Again.bUseArmorZeroBacking = true;
	TestFalse(TEXT("同次不能再判"), Live.SubmitDecision(Again, Err));
	auto Flash = HKLoadoutParity::Reply(Live, true);
	const auto& Source = Live.GetRegistry().GetAllInstances()[0];
	Flash.bUseVirtualConvert = true;
	Flash.ChosenSourceInstanceId = Source.SourceInstanceId;
	Flash.ChosenSourceGeneration = Source.SourceGeneration;
	Flash.ChosenActionKey = Convert.SkillId;
	Flash.ChosenEntityCardId = 2;
	TestFalse(TEXT("红牌不能转黑闪"), Live.SubmitDecision(Flash, Err));
	TestEqual(TEXT("拒绝同次防御不换号"), Live.GetOpenRequest().RequestSeq, Again.RequestSeq);
	TestEqual(TEXT("无移牌"), Live.GetZones().GetLastMoveSeq(), Seq);
	TestEqual(TEXT("只判一次"), Live.CountFactsByMoment(EHKAtomicMoment::J04), 1);
	Flash.ChosenEntityCardId = 4;
	if (!TestTrue(TEXT("改用黑牌原号提交"), Live.SubmitDecision(Flash, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("转化闪无伤"), Live.FindPlayer(1)->CurrentHp, 4);
	TestTrue(TEXT("红牌留手，黑牌弃置"), Live.GetZones().GetHandCards(1).Contains(2) && Live.GetZones().GetDiscardPile().Contains(4));
	TestEqual(TEXT("转化一次"), Live.CountFactsByMoment(EHKAtomicMoment::C07), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR3SheshenEmptyTest, "HeroKill.S28B.ReviewR3.SheshenExhaustedNoFault", HeroKillS28BR3Tests::Flags)
bool FHeroKillS28BR3SheshenEmptyTest::RunTest(const FString& Parameters)
{
	// 授权失败与双堆耗尽分别验证，单张和足量沿同一私密分配入口。
	for (int32 Available : {0, 1, 2})
	{
		auto Cfg = HeroKillS28BR3Tests::MakeConfig(2872ULL + Available);
		Cfg.Deck.Entries.SetNum(4 + Available);
		Cfg.Deck.ExpectedTotalCount = 4 + Available;
		Cfg.Deck.bAllowDiscardRecycle = false;
		FHKSourceRegistrationSpec Auth;
		Auth.OwnerSeat = 0;
		Auth.SkillId = TEXT("SK_SH_EMPTY");
		Auth.HandlerId = TEXT("EFF_SH");
		Auth.Channel = EHKSourceChannel::Active;
		Auth.bSingleUseOpportunity = true;
		Auth.bAllowZeroBacking = true;
		Auth.AllowedAuthPurposes = {EHKSourceAuthPurpose::SpecialDirectAssign};
		// 先保留零上限的原拒绝条件，再用有效上限跑相同双空输入。
		if (Available == 0)
		{
			auto Invalid = Cfg;
			Invalid.AuthSources.Add(Auth);
			FHKBattleFlowKernel Rejected;
			FString Error;
			if (!TestTrue(TEXT("零上限开局"), Rejected.TryStart(Invalid, Error))) return false;
			const auto& Source = Rejected.GetRegistry().GetAllInstances()[0];
			FHKSpecialInteractionInput Attempt;
			Attempt.Kind = EHKSpecialInteractionKind::DirectAssignDraw;
			Attempt.ActorSeat = 0;
			Attempt.DrawCount = 2;
			Attempt.SourceKey = Auth.SkillId;
			Attempt.SourceInstanceId = Source.SourceInstanceId;
			Attempt.SourceGeneration = Source.SourceGeneration;
			uint64 Root = 0;
			const auto Before = Rejected.GetZones().GetLastMoveSeq();
			TestFalse(TEXT("零上限拒绝"), Rejected.TryBeginSpecialInteraction(Attempt, Root, Error));
			TestTrue(TEXT("拒绝原因是授权上限"), Error.Contains(TEXT("授权上限 0")));
			TestEqual(TEXT("零上限不移牌"), Rejected.GetZones().GetLastMoveSeq(), Before);
			TestTrue(TEXT("拒绝后无挂起或故障"), !Rejected.HasOpenRequest() && Rejected.GetOutcome() == EHKBattleOutcome::InProgress);
			AddInfo(Error);
		}
		Auth.MaxAssignDrawCount = 2;
		Cfg.AuthSources.Add(Auth);

		FHKBattleFlowKernel K;
		FString Err;
		if (!TestTrue(TEXT("舍身开局"), K.TryStart(Cfg, Err))) return false;
		const auto& Inst = K.GetRegistry().GetAllInstances()[0];
		FHKSpecialInteractionInput Input;
		Input.Kind = EHKSpecialInteractionKind::DirectAssignDraw;
		Input.ActorSeat = 0;
		Input.DrawCount = 3;
		Input.SourceKey = Auth.SkillId;
		Input.SourceInstanceId = Inst.SourceInstanceId;
		Input.SourceGeneration = Inst.SourceGeneration;
		const auto Hand = K.GetZones().GetHandCards(0);
		const auto Draw = K.GetZones().GetDrawPile();
		const auto Before = K.GetZones().GetLastMoveSeq();
		const auto Rng = K.GetRng();
		uint64 Event = 0;
		TestEqual(TEXT("可用牌数"), Draw.Num(), Available);
		TestTrue(TEXT("弃堆为空"), K.GetZones().GetDiscardPile().IsEmpty());
		TestFalse(TEXT("超过授权上限拒绝"), K.TryBeginSpecialInteraction(Input, Event, Err));
		TestEqual(TEXT("超额零移牌"), K.GetZones().GetLastMoveSeq(), Before);
		TestFalse(TEXT("超额无挂起"), K.HasOpenRequest());
		Input.DrawCount = 2;
		if (!TestTrue(TEXT("有效授权舍身"), K.TryBeginSpecialInteraction(Input, Event, Err))) { AddError(Err); return false; }
		TestEqual(TEXT("不经发动者手牌"), K.GetZones().GetHandCards(0), Hand);
		if (Available > 0)
		{
			if (!TestEqual(TEXT("私密分配"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DirectAssignSelect)) return false;
			TestEqual(TEXT("实得实体"), K.GetZones().GetSettlementPile(), Draw);
			auto Pick = HKLoadoutParity::Reply(K, true);
			Pick.ChosenTargetSeats.Init(1, Available);
			TestTrue(TEXT("按实得张数分配"), K.SubmitDecision(Pick, Err));
			for (int32 Card : Draw) TestTrue(TEXT("受领原实体"), K.GetZones().GetHandCards(1).Contains(Card));
		}
		else
		{
			TestEqual(TEXT("双空不移牌"), K.GetZones().GetLastMoveSeq(), Before);
		}
		TestEqual(TEXT("直接分配开始次数"), K.CountFactsByMoment(EHKAtomicMoment::S16), Available ? 1 : 0);
		TestEqual(TEXT("直接分配完成次数"), K.CountFactsByMoment(EHKAtomicMoment::S17), Available ? 1 : 0);
		TestEqual(TEXT("不洗牌"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle));
		TestEqual(TEXT("对局继续"), K.GetOutcome(), EHKBattleOutcome::InProgress);
		TestTrue(TEXT("清栈且无残留"), !K.HasOpenRequest() && K.GetFrameStackDepth() == 0 && K.GetZones().GetSettlementPile().IsEmpty());
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
		AddInfo(FString::Printf(TEXT("舍身可用%d，授权上限2，实际分配%d，移牌增量%llu"), Available,
			K.GetZones().GetHandCards(1).Num() - 2, K.GetZones().GetLastMoveSeq() - Before));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR3AcceptanceTest, "HeroKill.S28B.ReviewR3.YuRenWolfMiaojiPayHp", HeroKillS28BR3Tests::Flags)
bool FHeroKillS28BR3AcceptanceTest::RunTest(const FString& Parameters)
{
	// 1. 失血支付(H12) / 体力流失(H11) / 真实伤害(H07) 三分类严格区分。
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS28BR3Tests::MakeConfig(2873ULL), Err))) return false;
	TestTrue(TEXT("席0支付1点体力（失血）"), K.TryPayHp(0, 1, TEXT("S28BR3PayHp"), Err));
	TestEqual(TEXT("席0体力降为3"), K.FindPlayer(0)->CurrentHp, 3);
	TestEqual(TEXT("发布失血时刻 H12"), K.CountFactsByMoment(EHKAtomicMoment::H12), 1);
	TestTrue(TEXT("席0流失1点体力"), K.TryLoseHp(0, 1, TEXT("S28BR3LoseHp"), Err));
	TestEqual(TEXT("发布流失时刻 H11"), K.CountFactsByMoment(EHKAtomicMoment::H11), 1);
	TestEqual(TEXT("支付与流失均不产伤害 H07"), K.CountFactsByMoment(EHKAtomicMoment::H07), 0);
	TestEqual(TEXT("支付与流失均不进入伤后 H08"), K.CountFactsByMoment(EHKAtomicMoment::H08), 0);
	TestEqual(TEXT("支付与流失均不进入伤后 H09"), K.CountFactsByMoment(EHKAtomicMoment::H09), 0);
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("造成伤害产 H07"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("伤害产 H07"), K.CountFactsByMoment(EHKAtomicMoment::H07), 1);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));

	// 2. 驭人主动弃空触发强运 M07 摸 2（仅一次）；后续排除原因移空不重复派发强运。
	{
		FHKBattleFlowStartConfig YCfg = HeroKillS28BR3Tests::MakeConfig(28731ULL);
		YCfg.OpeningCardsPerSeat = 2;
		FHKFlowListenerSpec Lucky;
		Lucky.Registration.OwnerSeat = 0; Lucky.Registration.SkillId = TEXT("SK_R3_LUCKY");
		Lucky.Registration.HandlerId = TEXT("EFF_DRAW"); Lucky.Registration.ListenMoment = EHKAtomicMoment::M07;
		Lucky.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Lucky.Registration.bMandatory = true; Lucky.bNeedEmptyHandNonExcluded = true;
		Lucky.Action = EHKFlowListenerAction::DrawCards; Lucky.IntParam = 2;
		YCfg.Listeners.Add(Lucky);
		FHKBattleFlowKernel Y;
		if (!TestTrue(TEXT("驭人强运局开局"), Y.TryStart(YCfg, Err))) return false;
		const TArray<int32> AllHand0 = Y.GetZones().GetHandCards(0);
		FHKCardMoveWriteInput Disc; Disc.ActorSeat = 0; Disc.TurnOwnerSeat = 0;
		Disc.Reason = EHKCardMoveReason::DiscardEffect; Disc.ReasonTag = TEXT("YuRenDiscard");
		for (int32 CId : AllHand0) Disc.BatchRequest.Items.Add({ CId, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile() });
		FHKCardMoveWriteResult Res;
		TestTrue(TEXT("驭人整批弃空触发强运摸 2"), Y.TestOnly_CommitMoveBatch(MoveTemp(Disc), Res, Err));
		TestEqual(TEXT("驭人弃空后强运恰好摸 2"), Y.GetZones().GetHandCards(0).Num(), 2);
		FHKCardMoveWriteInput Gift; Gift.ActorSeat = 0; Gift.TurnOwnerSeat = 0;
		Gift.Reason = EHKCardMoveReason::GiveGift; Gift.ReasonTag = TEXT("Excluded:TuQiang");
		for (int32 CId : Y.GetZones().GetHandCards(0)) Gift.BatchRequest.Items.Add({ CId, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeHand(1) });
		TestTrue(TEXT("排除原因再清空不复触强运"), Y.TestOnly_CommitMoveBatch(MoveTemp(Gift), Res, Err));
		TestEqual(TEXT("排除原因不再补摸"), Y.GetZones().GetHandCards(0).Num(), 0);
		TestTrue(TEXT("驭人守恒"), Y.GetZones().VerifyConservation(Err));
	}

	// 3. 妙计：原生锦囊触发(C03)、转化锦囊不触发(C07)、仿用锦囊触发(C08) 三分类对照。
	{
		FHKBattleFlowStartConfig MCfg = HeroKillS28BR3Tests::MakeConfig(28732ULL, EHeroKillCardSuit::Heart);
		MCfg.OpeningCardsPerSeat = 3;
		for (int32 Extra = 0; Extra < 8; ++Extra)
		{
			FHeroKillDeckEntry E; E.CardId = TEXT("CARD_OTHER"); E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
			MCfg.Deck.Entries.Add(E); ++MCfg.Deck.ExpectedTotalCount;
		}
		MCfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		MCfg.Deck.Entries[2].CardId = TEXT("CARD_OTHER");
		MCfg.Deck.Entries[4].CardId = TEXT("CARD_OTHER");
		FHKFlowListenerSpec Miaoji;
		Miaoji.Registration.OwnerSeat = 0; Miaoji.Registration.SkillId = TEXT("SK_R3_MIAOJI");
		Miaoji.Registration.HandlerId = TEXT("EFF_DRAW"); Miaoji.Registration.ListenMoment = EHKAtomicMoment::C03;
		Miaoji.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor; Miaoji.Registration.bMandatory = true;
		Miaoji.Action = EHKFlowListenerAction::DrawOnTrickUse; Miaoji.IntParam = 1;
		MCfg.Listeners.Add(Miaoji);
		FHKSourceRegistrationSpec Conv;
		Conv.OwnerSeat = 0; Conv.SkillId = TEXT("SK_R3_DRAWCONV"); Conv.HandlerId = TEXT("EFF_CONV");
		Conv.Channel = EHKSourceChannel::Active; Conv.bAllowVirtualConvert = true;
		Conv.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; Conv.AllowedAuthRoles = { EHKCardRole::Trick };
		Conv.AllowedEffectiveCardIds = { TEXT("CARD_DEMO_DRAW_TWO") };
		FHKSourceRegistrationSpec Imit = Conv;
		Imit.SkillId = TEXT("SK_R3_IMIT"); Imit.AllowedAuthPurposes = { EHKSourceAuthPurpose::ImitateTrick };
		MCfg.AuthSources = { Conv, Imit };
		FHKBattleFlowKernel M;
		if (!TestTrue(TEXT("妙计三分类局开局"), M.TryStart(MCfg, Err))) return false;
		const auto H0 = M.GetZones().GetHandCards(0);
		// 原生锦囊：-1 +1(妙计) +2(本体) = +2
		FHKTrickActionInput Nat; Nat.ActorSeat = 0; Nat.Kind = EHKTrickKind::NormalDraw; Nat.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		Nat.BackingCardIds = { H0[0] }; Nat.TargetSeats = { 0 }; Nat.Amount = 2;
		TestTrue(TEXT("原生锦囊发起"), M.TryBeginTrick(Nat, Ev, Err));
		TestEqual(TEXT("原生触发妙计先摸 1"), M.GetZones().GetHandCards(0).Num(), 3);
		TestTrue(TEXT("原生放行"), HKLoadoutParity::DeclineAll(M, Err));
		TestEqual(TEXT("原生结清手牌 5 张"), M.GetZones().GetHandCards(0).Num(), 5);
		// 转化锦囊：-1 +0(无妙计) +2(本体) = +1
		uint64 CId = 0ULL, IId = 0ULL; uint32 CGen = 0U, IGen = 0U;
		for (const auto& Inst : M.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == TEXT("SK_R3_DRAWCONV")) { CId = Inst.SourceInstanceId; CGen = Inst.SourceGeneration; }
			if (Inst.Spec.SkillId == TEXT("SK_R3_IMIT")) { IId = Inst.SourceInstanceId; IGen = Inst.SourceGeneration; }
		}
		FHKTrickActionInput Cv = Nat; Cv.BackingCardIds = { H0[1] };
		Cv.SourceKey = TEXT("SK_R3_DRAWCONV"); Cv.SourceInstanceId = CId; Cv.SourceGeneration = CGen;
		TestTrue(TEXT("转化锦囊发起"), M.TryBeginTrick(Cv, Ev, Err));
		TestEqual(TEXT("转化不触发妙计，询问前为 4 张"), M.GetZones().GetHandCards(0).Num(), 4);
		TestTrue(TEXT("转化放行"), HKLoadoutParity::DeclineAll(M, Err));
		TestEqual(TEXT("转化结清手牌 6 张"), M.GetZones().GetHandCards(0).Num(), 6);
		// 仿用锦囊：-1 +1(妙计) +2(本体) = +2
		FHKTrickActionInput Im = Nat; Im.BackingCardIds = { H0[2] };
		Im.SourceKey = TEXT("SK_R3_IMIT"); Im.SourceInstanceId = IId; Im.SourceGeneration = IGen;
		TestTrue(TEXT("仿用锦囊发起"), M.TryBeginTrick(Im, Ev, Err));
		TestEqual(TEXT("仿用触发妙计，询问前持平 6 张"), M.GetZones().GetHandCards(0).Num(), 6);
		TestTrue(TEXT("仿用放行"), HKLoadoutParity::DeclineAll(M, Err));
		TestEqual(TEXT("仿用结清手牌 8 张"), M.GetZones().GetHandCards(0).Num(), 8);
		TestEqual(TEXT("转化产 C07 一次、仿用产 C08 一次"), M.CountFactsByMoment(EHKAtomicMoment::C07) * 10 + M.CountFactsByMoment(EHKAtomicMoment::C08), 11);
		TestTrue(TEXT("妙计三分类守恒"), M.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
