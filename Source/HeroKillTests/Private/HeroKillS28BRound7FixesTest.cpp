// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B Review R7 修复 2 项（无懈来源守卫与非锦囊主动记录、延时记录与扩展妙计/模仿目标校验）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，2 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28BR7Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S28B_R7"); Cfg.Deck.Name = TEXT("S28B R7 牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		const TCHAR* Ids[] = { TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_OTHER"), TEXT("CARD_DEMO_DELAY_SKIP"), TEXT("CARD_OTHER") };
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
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR7NullifyGuardAndActiveRecordTest, "HeroKill.S28B.ReviewR7.NullifySourceGuardAndNonTrickActiveRecord", HeroKillS28BR7Tests::Flags)
bool FHeroKillS28BR7NullifyGuardAndActiveRecordTest::RunTest(const FString& Parameters)
{
	// 1. 无懈窗：非无懈牌拒绝、无来源伪造 Convert 拒绝（原号保留零移牌），同号原生无懈触发响应者妙计且不覆盖行动席主动记录。
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR7Tests::MakeConfig(2893ULL);
	Cfg.Deck.Entries[1].CardId = TEXT("CARD_NULLIFY");
	FHKFlowListenerSpec RespMj;
	RespMj.Registration.OwnerSeat = 1; RespMj.Registration.SkillId = TEXT("SK_R7_MJ1");
	RespMj.Registration.HandlerId = TEXT("EFF_DRAW"); RespMj.Registration.ListenMoment = EHKAtomicMoment::C03;
	RespMj.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor; RespMj.Registration.bMandatory = true;
	RespMj.Action = EHKFlowListenerAction::DrawOnTrickUse; RespMj.IntParam = 1;
	Cfg.Listeners.Add(RespMj);
	FHKSourceRegistrationSpec Imit;
	Imit.OwnerSeat = 0; Imit.SkillId = TEXT("SK_R7_IMIT"); Imit.HandlerId = TEXT("AUTH_COPY");
	Imit.Channel = EHKSourceChannel::Active; Imit.bAllowVirtualConvert = true; Imit.LimitPerTurn = 1;
	Imit.AllowedAuthRoles = { EHKCardRole::Trick }; Imit.AllowedEffectiveCardIds = { TEXT("CARD_DEMO_DRAW_TWO") };
	Imit.AllowedAuthPurposes = { EHKSourceAuthPurpose::ImitateTrick };
	Cfg.AuthSources.Add(Imit);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const auto H0 = K.GetZones().GetHandCards(0);
	const auto H1 = K.GetZones().GetHandCards(1);
	FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDraw; TIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	TIn.BackingCardIds = { H0[0] }; TIn.TargetSeats = { 0 }; TIn.Amount = 2;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起无中生有"), K.TryBeginTrick(TIn, Ev, Err));
	if (K.GetOpenRequest().ResponderSeat == 0) TestTrue(TEXT("席0跳过无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	const uint64 OrigSeq = K.GetOpenRequest().RequestSeq;
	const uint64 MovePre = K.GetZones().GetLastMoveSeq();
	FHKFlowDecisionSubmission FakeNull = HKLoadoutParity::Reply(K, true); FakeNull.ChosenEntityCardId = H1[1];
	TestFalse(TEXT("非无懈牌且无授权来源拒绝"), K.SubmitDecision(FakeNull, Err));
	FHKFlowDecisionSubmission ForgedConv = HKLoadoutParity::Reply(K, true);
	ForgedConv.ChosenEntityCardId = H1[0]; ForgedConv.bUseVirtualConvert = true; ForgedConv.ChosenSourceInstanceId = 0ULL;
	TestFalse(TEXT("无来源伪造 Convert 无懈拒绝"), K.SubmitDecision(ForgedConv, Err));
	TestEqual(TEXT("无懈原号保留"), K.GetOpenRequest().RequestSeq, OrigSeq);
	TestEqual(TEXT("拒绝零移牌"), K.GetZones().GetLastMoveSeq(), MovePre);
	TestTrue(TEXT("拒绝后无懈仍在手"), K.GetZones().GetHandCards(1).Contains(H1[0]));
	const int32 Hand1Pre = K.GetZones().GetHandCards(1).Num();
	FHKFlowDecisionSubmission ValidNull = HKLoadoutParity::Reply(K, true); ValidNull.ChosenEntityCardId = H1[0];
	TestTrue(TEXT("同号合法原生无懈成功并触发席1妙计"), K.SubmitDecision(ValidNull, Err) && HKLoadoutParity::DeclineAll(K, Err));
	TestTrue(TEXT("原生无懈结清入弃堆"), K.GetZones().GetDiscardPile().Contains(H1[0]));
	TestEqual(TEXT("响应席付1补1持平"), K.GetZones().GetHandCards(1).Num(), Hand1Pre);
	// 验证响应席无懈未覆盖 0 号主动记录：0 号仍可仿用 CARD_DEMO_DRAW_TWO。
	uint64 IId = 0ULL; uint32 IGen = 0U;
	for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == TEXT("SK_R7_IMIT")) { IId = I.SourceInstanceId; IGen = I.SourceGeneration; break; } }
	auto Im = TIn; Im.BackingCardIds = { H0[1] }; Im.SourceKey = Imit.SkillId; Im.SourceInstanceId = IId; Im.SourceGeneration = IGen;
	TestTrue(TEXT("响应无懈未覆盖主动记录，仿用成功"), K.TryBeginTrick(Im, Ev, Err) && HKLoadoutParity::DeclineAll(K, Err));
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));

	// 2. 主动杀与主动药结清后均覆盖最近主动记录，阻断回溯仿用（零移牌、零扣次）。
	for (bool bPeach : { false, true })
	{
		FHKBattleFlowStartConfig NonTrick = HeroKillS28BR7Tests::MakeConfig(bPeach ? 28932ULL : 28931ULL);
		NonTrick.Deck.Entries[2].CardId = bPeach ? TEXT("CARD_PEACH") : TEXT("CARD_STRIKE");
		NonTrick.Seats[0].InitialHp = bPeach ? 3 : 4;
		NonTrick.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_PEACH")).Heal = 1;
		NonTrick.AuthSources.Add(Imit);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("非锦囊覆盖局开局"), B.TryStart(NonTrick, Err))) return false;
		const auto BH0 = B.GetZones().GetHandCards(0);
		TIn.BackingCardIds = { BH0[0] };
		TestTrue(TEXT("先结清无中生有"), B.TryBeginTrick(TIn, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err));
		if (bPeach)
		{
			TestTrue(TEXT("再主动用药结清"), B.TryPlayPeachCard(0, BH0[1], { 0 }, Err));
		}
		else
		{
			FHKStrikeActionInput S; S.AttackerSeat = 0; S.BackingCardIds = { BH0[1] }; S.TargetSeats = { 1 };
			TestTrue(TEXT("再主动出杀结清"), B.TryBeginStrike(S, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err));
		}
		const auto& Inst = B.GetRegistry().GetAllInstances()[0];
		Im.BackingCardIds = { B.GetZones().GetHandCards(0)[0] };
		Im.SourceInstanceId = Inst.SourceInstanceId; Im.SourceGeneration = Inst.SourceGeneration;
		const uint64 SeqPre = B.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("非锦囊结清后禁止回溯仿用旧锦囊"), B.TryBeginTrick(Im, Ev, Err));
		TestEqual(TEXT("拒绝零移牌"), B.GetZones().GetLastMoveSeq(), SeqPre);
		TestEqual(TEXT("拒绝零扣次"), B.GetRegistry().FindInstance(Inst.SourceInstanceId)->UsedThisTurn, 0);
		TestTrue(TEXT("非锦囊覆盖守恒"), B.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR7DelayedMiaojiImitateTargetTest, "HeroKill.S28B.ReviewR7.DelayedRecordExtendedMiaojiAndImitateTarget", HeroKillS28BR7Tests::Flags)
bool FHeroKillS28BR7DelayedMiaojiImitateTargetTest::RunTest(const FString& Parameters)
{
	// 1. 通用 CARD_TRICK 无唯一映射拒绝 + 延时锦囊覆写最近主动记录且不触发妙计（阻断回溯仿用）。
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR7Tests::MakeConfig(2894ULL);
	FHKFlowListenerSpec Mj;
	Mj.Registration.OwnerSeat = 0; Mj.Registration.SkillId = TEXT("SK_R7_MJ0");
	Mj.Registration.HandlerId = TEXT("EFF_DRAW"); Mj.Registration.ListenMoment = EHKAtomicMoment::C03;
	Mj.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor; Mj.Registration.bMandatory = true;
	Mj.Action = EHKFlowListenerAction::DrawOnTrickUse; Mj.IntParam = 1;
	Cfg.Listeners.Add(Mj);
	FHKSourceRegistrationSpec Imit;
	Imit.OwnerSeat = 0; Imit.SkillId = TEXT("SK_R7_IMIT_EXT"); Imit.HandlerId = TEXT("AUTH_COPY");
	Imit.Channel = EHKSourceChannel::Active; Imit.bAllowVirtualConvert = true; Imit.LimitPerTurn = 1;
	Imit.AllowedAuthRoles = { EHKCardRole::Trick }; Imit.AllowedEffectiveCardIds = { TEXT("CARD_DEMO_DRAW_TWO") };
	Imit.AllowedAuthPurposes = { EHKSourceAuthPurpose::ImitateTrick };
	Cfg.AuthSources.Add(Imit);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const auto H0 = K.GetZones().GetHandCards(0);
	FHKTrickActionInput Ambig; Ambig.ActorSeat = 0; Ambig.Kind = EHKTrickKind::NormalDraw; Ambig.EffectiveCardId = TEXT("CARD_TRICK");
	Ambig.BackingCardIds = { H0[1] }; Ambig.TargetSeats = { 0 }; Ambig.Amount = 2;
	uint64 Ev = 0ULL;
	TestFalse(TEXT("通用 CARD_TRICK 无唯一映射拒绝"), K.TryBeginTrick(Ambig, Ev, Err));
	// 先打无中生有 -> 自用仿用目标错指 {1} 拒绝零移牌零扣次 -> 再挂延时画地覆写记录且不触发妙计 -> 再仿用拒绝。
	FHKTrickActionInput Draw; Draw.ActorSeat = 0; Draw.Kind = EHKTrickKind::NormalDraw; Draw.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	Draw.BackingCardIds = { H0[0] }; Draw.TargetSeats = { 0 }; Draw.Amount = 2;
	TestTrue(TEXT("结清无中生有"), K.TryBeginTrick(Draw, Ev, Err) && HKLoadoutParity::DeclineAll(K, Err));
	uint64 IId = 0ULL; uint32 IGen = 0U;
	for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == TEXT("SK_R7_IMIT_EXT")) { IId = I.SourceInstanceId; IGen = I.SourceGeneration; break; } }
	FHKTrickActionInput BadTarget = Draw; BadTarget.BackingCardIds = { H0[1] }; BadTarget.TargetSeats = { 1 };
	BadTarget.SourceKey = Imit.SkillId; BadTarget.SourceInstanceId = IId; BadTarget.SourceGeneration = IGen;
	const uint64 SeqPre1 = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("自用无中生有仿用改指席 1 拒绝"), K.TryBeginTrick(BadTarget, Ev, Err));
	TestEqual(TEXT("错目标拒绝零移牌"), K.GetZones().GetLastMoveSeq(), SeqPre1);
	TestEqual(TEXT("错目标拒绝零扣次"), K.GetRegistry().FindInstance(IId)->UsedThisTurn, 0);
	const int32 HandPreDelay = K.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("延时画地合法放置"), K.TryPlaceDelayedTrick(0, 1, H0[1], TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
	TestEqual(TEXT("延时牌不触发妙计，手牌恰好减 1"), K.GetZones().GetHandCards(0).Num(), HandPreDelay - 1);
	TestEqual(TEXT("席1判定区记录1张"), K.GetZones().GetJudgmentCards(1).Num(), 1);
	FHKTrickActionInput Backtrack = Draw; Backtrack.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
	Backtrack.SourceKey = Imit.SkillId; Backtrack.SourceInstanceId = IId; Backtrack.SourceGeneration = IGen;
	const uint64 SeqPre2 = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("延时牌覆盖主动记录后禁止回溯仿用"), K.TryBeginTrick(Backtrack, Ev, Err));
	TestEqual(TEXT("回溯拒绝零移牌"), K.GetZones().GetLastMoveSeq(), SeqPre2);
	TestEqual(TEXT("回溯拒绝零扣次"), K.GetRegistry().FindInstance(IId)->UsedThisTurn, 0);

	// 2. 扩展妙计：原生过拆、决斗、借刀、五谷均触发妙计补摸 1 张。
	const TArray<TPair<EHKTrickKind, FString>> ExtTricks = {
		{ EHKTrickKind::NormalDiscardOrSteal, TEXT("CARD_DEMO_DISCARD_ONE") },
		{ EHKTrickKind::Duel, TEXT("CARD_DUEL") },
		{ EHKTrickKind::Collateral, TEXT("CARD_COLLATERAL") },
		{ EHKTrickKind::Harvest, TEXT("CARD_HARVEST") }
	};
	for (int32 Idx = 0; Idx < ExtTricks.Num(); ++Idx)
	{
		FHKBattleFlowStartConfig ECfg = HeroKillS28BR7Tests::MakeConfig(28941ULL + Idx);
		ECfg.Deck.Entries[0].CardId = ExtTricks[Idx].Value;
		ECfg.Deck.Entries[1].CardId = TEXT("CARD_WEAPON");
		FHKCardEquipRuleInfo Wep; Wep.CardId = TEXT("CARD_WEAPON"); Wep.bIsEquipment = true; Wep.Slot = EHeroKillEquipmentSlot::Weapon; Wep.AttackRange = 3;
		ECfg.EquipRulesByCardId.Add(Wep.CardId, Wep);
		ECfg.Listeners.Add(Mj);
		FHKBattleFlowKernel E;
		if (!TestTrue(TEXT("扩展妙计局开局"), E.TryStart(ECfg, Err))) return false;
		if (ExtTricks[Idx].Key == EHKTrickKind::Collateral)
		{
			TestTrue(TEXT("给席 1 装备武器以供借刀"), E.TestOnly_MoveCardDirect(E.GetZones().GetHandCards(1)[0], FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
		}
		const int32 HandBefore = E.GetZones().GetHandCards(0).Num();
		FHKTrickActionInput T; T.ActorSeat = 0; T.Kind = ExtTricks[Idx].Key; T.EffectiveCardId = ExtTricks[Idx].Value;
		T.BackingCardIds = { E.GetZones().GetHandCards(0)[0] }; T.Amount = 1;
		if (T.Kind == EHKTrickKind::Collateral) { T.TargetSeats = { 1 }; T.CollateralVictimSeat = 0; }
		else if (T.Kind == EHKTrickKind::Harvest) { T.TargetSeats = { 0, 1 }; }
		else { T.TargetSeats = { 1 }; }
		TestTrue(TEXT("打出扩展原生锦囊"), E.TryBeginTrick(T, Ev, Err));
		TestEqual(TEXT("扩展锦囊询问前即触发妙计(付1补1持平)"), E.GetZones().GetHandCards(0).Num(), HandBefore);
		for (int32 Guard = 0; Guard < 16 && E.HasOpenRequest(); ++Guard)
		{
			const EHKFlowRequestKind Kind = E.GetOpenFlowRequestKind();
			if (Kind == EHKFlowRequestKind::SequentialDiscardSelect)
			{
				auto Pick = HKLoadoutParity::Reply(E, true);
				if (E.GetOpenRequest().Options.Num() > 0) Pick.ChosenToken = E.GetOpenRequest().Options[0].OpaqueToken;
				TestTrue(TEXT("完成过拆选牌"), E.SubmitDecision(Pick, Err));
			}
			else if (Kind == EHKFlowRequestKind::HarvestPickCard)
			{
				auto Pick = HKLoadoutParity::Reply(E, true);
				Pick.ChosenEntityCardId = E.GetActiveHarvestPool()[0];
				TestTrue(TEXT("完成五谷选牌"), E.SubmitDecision(Pick, Err));
			}
			else
			{
				TestTrue(TEXT("跳过无懈或响应"), E.SubmitDecision(HKLoadoutParity::Reply(E, false), Err));
			}
		}
		TestTrue(TEXT("扩展锦囊结清守恒"), !E.HasOpenRequest() && E.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
