// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B Review R8 防具模式守卫与原生来源分类校验（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR8ArmorModeAndNativeSourceTest, "HeroKill.S28B.ReviewR8.ArmorModeGuardAndNativeSourceClassification",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHeroKillS28BR8ArmorModeAndNativeSourceTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg;
	Cfg.BattleId = 2895ULL; Cfg.BattleSeed = 2895ULL; Cfg.FirstActiveSeat = 0;
	Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
	Cfg.Deck.DeckId = TEXT("DECK_S28B_R8"); Cfg.Deck.Name = TEXT("S28B R8 牌表"); Cfg.Deck.Version = TEXT("1.0");
	Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
	for (int32 i = 0; i < 8; ++i)
	{
		FHeroKillDeckEntry E; E.CardId = (i == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_DODGE");
		E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
		Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
	}
	for (int32 s = 0; s < 2; ++s)
	{
		FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
	}
	Cfg.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
	// 1. 防具零底牌模式禁止夹带实体牌（拒绝前后序号与牌区零突变，保留原号重试）+ 原生实体闪免伤
	const uint64 DodgeSeq = K.GetOpenRequest().RequestSeq;
	const uint64 MoveSeqPre = K.GetZones().GetLastMoveSeq();
	const int32 Hand1Pre = K.GetZones().GetHandCards(1).Num();
	FHKFlowDecisionSubmission DirtyArmor = HKLoadoutParity::Reply(K, true);
	DirtyArmor.bUseArmorZeroBacking = true;
	DirtyArmor.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestFalse(TEXT("防具零底牌夹带实体牌被策略门禁拒绝"), K.SubmitDecision(DirtyArmor, Err));
	TestEqual(TEXT("拒绝后原请求序号不变可重试"), K.GetOpenRequest().RequestSeq, DodgeSeq);
	TestEqual(TEXT("拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), MoveSeqPre);
	TestEqual(TEXT("拒绝后席 1 手牌数不变"), K.GetZones().GetHandCards(1).Num(), Hand1Pre);
	// 原生实体闪不得伪造附加未授权来源键
	FHKFlowDecisionSubmission NativeConflict = HKLoadoutParity::Reply(K, true);
	NativeConflict.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	NativeConflict.bUseVirtualConvert = true;
	NativeConflict.ChosenActionKey = TEXT("FAKE_UNAUTH_SOURCE");
	TestFalse(TEXT("原生实体闪夹带未授权转化来源被拒绝"), K.SubmitDecision(NativeConflict, Err));
	TestEqual(TEXT("再次拒绝后仍保持原请求序号"), K.GetOpenRequest().RequestSeq, DodgeSeq);
	FHKFlowDecisionSubmission NativeDodge = HKLoadoutParity::Reply(K, true);
	NativeDodge.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	auto Double = NativeDodge;
	Double.ChosenEntityCardIds = {NativeDodge.ChosenEntityCardId};
	TestFalse(TEXT("单牌与数组不能同时声明"), K.SubmitDecision(Double, Err));
	TestEqual(TEXT("双重声明保留原号"), K.GetOpenRequest().RequestSeq, DodgeSeq);
	TestEqual(TEXT("双重声明不移牌"), K.GetZones().GetLastMoveSeq(), MoveSeqPre);
	TestTrue(TEXT("原号重试原生实体闪免伤通过"), K.SubmitDecision(NativeDodge, Err));
	TestEqual(TEXT("席1无伤"), K.FindPlayer(1)->CurrentHp, 4);

	{
		FHKBattleFlowKernel Armor;
		if (!TestTrue(TEXT("防具重试局"), Armor.TryStart(Cfg, Err) && Armor.TryBeginStrike(In, Ev, Err))) return false;
		TestFalse(TEXT("拒绝夹带"), Armor.SubmitDecision(DirtyArmor, Err));
		auto Retry = HKLoadoutParity::Reply(Armor, true);
		Retry.bUseArmorZeroBacking = true;
		TestEqual(TEXT("防具原号重试"), Retry.RequestSeq, DodgeSeq);
		TestTrue(TEXT("红判免伤"), Armor.SubmitDecision(Retry, Err));
		TestEqual(TEXT("防具成功未用手牌"), Armor.GetZones().GetHandCards(1).Num(), Hand1Pre);
		TestEqual(TEXT("防具免伤"), Armor.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("防具仅判一次"), Armor.CountFactsByMoment(EHKAtomicMoment::J04), 1);
	}

	// 2. 双底牌原子转化响应出闪：两张底牌全部原子落入弃牌堆，且免伤生效
	FHKBattleFlowStartConfig Cfg2 = Cfg;
	Cfg2.BattleId = 2896ULL; Cfg2.SeatProfiles.Reset();
	for (int32 i = 1; i < Cfg2.Deck.Entries.Num(); ++i) Cfg2.Deck.Entries[i].CardId = TEXT("CARD_OTHER");
	FHKSourceRegistrationSpec TwoDodge;
	TwoDodge.OwnerSeat = 1; TwoDodge.SkillId = TEXT("SK_TWO_DODGE"); TwoDodge.HandlerId = TEXT("EFF_CONV_D");
	TwoDodge.Channel = EHKSourceChannel::Active; TwoDodge.bAllowVirtualConvert = true;
	TwoDodge.MinBackingCards = 2; TwoDodge.MaxBackingCards = 2;
	TwoDodge.AllowedAuthPurposes = { EHKSourceAuthPurpose::DodgeResponse }; TwoDodge.AllowedAuthRoles = { EHKCardRole::Dodge };
	Cfg2.AuthSources.Add(TwoDodge);
	FHKBattleFlowKernel K2;
	if (!TestTrue(TEXT("双底牌响应局开局"), K2.TryStart(Cfg2, Err))) return false;
	const auto& DInst = K2.GetRegistry().GetAllInstances()[0];
	const int32 B0 = K2.GetZones().GetHandCards(1)[0];
	const int32 B1 = K2.GetZones().GetHandCards(1)[1];
	FHKStrikeActionInput In2; In2.AttackerSeat = 0; In2.BackingCardIds = { K2.GetZones().GetHandCards(0)[0] }; In2.TargetSeats = { 1 };
	TestTrue(TEXT("出杀"), K2.TryBeginStrike(In2, Ev, Err));
	FHKFlowDecisionSubmission TwoSub = HKLoadoutParity::Reply(K2, true);
	TwoSub.bUseVirtualConvert = true; TwoSub.ChosenActionKey = TEXT("SK_TWO_DODGE");
	TwoSub.ChosenSourceInstanceId = DInst.SourceInstanceId; TwoSub.ChosenSourceGeneration = DInst.SourceGeneration;
	TwoSub.ChosenEntityCardIds = { B0, B1 };
	TestTrue(TEXT("双底牌转化响应出闪通过"), K2.SubmitDecision(TwoSub, Err));
	TestEqual(TEXT("双底牌转化免伤"), K2.FindPlayer(1)->CurrentHp, 4);
	TestTrue(TEXT("两张底牌全部归入弃牌堆"), K2.GetZones().GetDiscardPile().Contains(B0) && K2.GetZones().GetDiscardPile().Contains(B1));

	Cfg2.BattleId = 2897;
	Cfg2.Deck.Entries[0].CardId = TEXT("CARD_DUEL");
	auto& Spear = Cfg2.AuthSources[0];
	Spear.SkillId = TEXT("SK_SPEAR");
	Spear.AllowedAuthPurposes = {EHKSourceAuthPurpose::StrikeResponse};
	Spear.AllowedAuthRoles = {EHKCardRole::Strike};
	FHKBattleFlowKernel Duel;
	if (!TestTrue(TEXT("决斗局开局"), Duel.TryStart(Cfg2, Err))) return false;
	FHKTrickActionInput Trick;
	Trick.ActorSeat = 0;
	Trick.Kind = EHKTrickKind::Duel;
	Trick.EffectiveCardId = TEXT("CARD_DUEL");
	Trick.BackingCardIds = {Duel.GetZones().GetHandCards(0)[0]};
	Trick.TargetSeats = {1};
	if (!TestTrue(TEXT("决斗"), Duel.TryBeginTrick(Trick, Ev, Err))) return false;
	while (Duel.HasOpenRequest() && Duel.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
	{
		if (!TestTrue(TEXT("放弃无懈"), Duel.SubmitDecision(HKLoadoutParity::Reply(Duel, false), Err))) return false;
	}
	if (!TestEqual(TEXT("决斗先问目标"), Duel.GetOpenRequest().ResponderSeat, 1)) return false;
	const auto& Source = Duel.GetRegistry().GetAllInstances()[0];
	auto Slash = HKLoadoutParity::Reply(Duel, true);
	Slash.bUseVirtualConvert = true;
	Slash.ChosenActionKey = Spear.SkillId;
	Slash.ChosenSourceInstanceId = Source.SourceInstanceId;
	Slash.ChosenSourceGeneration = Source.SourceGeneration;
	Slash.ChosenEntityCardIds = Duel.GetZones().GetHandCards(1);
	auto Wrong = Slash;
	++Wrong.ChosenSourceGeneration;
	const auto Before = Duel.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("决斗拒绝过期转化来源"), Duel.SubmitDecision(Wrong, Err));
	TestEqual(TEXT("决斗原号保留"), Duel.GetOpenRequest().RequestSeq, Slash.RequestSeq);
	TestEqual(TEXT("两张底牌均未支付"), Duel.GetZones().GetLastMoveSeq(), Before);
	if (!TestTrue(TEXT("双底牌决斗响应杀"), Duel.SubmitDecision(Slash, Err))) return false;
	TestEqual(TEXT("轮到发起席"), Duel.GetOpenRequest().ResponderSeat, 0);
	TestEqual(TEXT("响应而非主动用杀"), Duel.GetStrikesUsedThisTurn(), 0);
	TestEqual(TEXT("响应事实一次"), Duel.CountFactsByMoment(EHKAtomicMoment::C05), 1);
	TestEqual(TEXT("转化事实一次"), Duel.CountFactsByMoment(EHKAtomicMoment::C07), 1);
	for (const auto& Fact : Duel.GetPublishedFacts())
	{
		if (Fact.Moment != EHKAtomicMoment::C05 && Fact.Moment != EHKAtomicMoment::C07) continue;
		TestEqual(TEXT("转化响应杀"), Fact.EffectiveCardId, FString(TEXT("CARD_STRIKE")));
		TestEqual(TEXT("底牌顺序"), Fact.BackingCardIds, Slash.ChosenEntityCardIds);
	}
	for (int32 Id : Slash.ChosenEntityCardIds) TestTrue(TEXT("底牌入弃堆"), Duel.GetZones().GetDiscardPile().Contains(Id));
	TestTrue(TEXT("决斗结清守恒"), HKLoadoutParity::DeclineAll(Duel, Err) && Duel.GetZones().VerifyConservation(Err));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
