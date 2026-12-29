// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B Review R2 修复 3 项（防具/转化/决斗响应、遗言终局与舍身回收、验收分类守卫）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，3 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28BR2Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 Seats = 2)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S28B_R2"); Cfg.Deck.Name = TEXT("S28B R2 牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 16; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = (i % 2 == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_OTHER");
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR2ResponseTest, "HeroKill.S28B.ReviewR2.ResponseArmorConvertDuel", HeroKillS28BR2Tests::Flags)
bool FHeroKillS28BR2ResponseTest::RunTest(const FString& Parameters)
{
	// 1. 防具与转化互斥拒绝 + 合法防具零底牌成功 + 合法转化防御（C05+C07）。
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR2Tests::MakeConfig(2861ULL, 2);
	Cfg.Deck.Entries[4].Suit = EHeroKillCardSuit::Heart; // 红桃防具判定成功
	Cfg.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
	const uint64 Seq1 = K.GetOpenRequest().RequestSeq;
	FHKFlowDecisionSubmission Bad = HKLoadoutParity::Reply(K, true); Bad.bUseArmorZeroBacking = true; Bad.bUseVirtualConvert = true;
	TestFalse(TEXT("防具与转化互斥拒绝"), K.SubmitDecision(Bad, Err));
	TestEqual(TEXT("拒绝保留原号"), K.GetOpenRequest().RequestSeq, Seq1);
	FHKFlowDecisionSubmission RealArmor = HKLoadoutParity::Reply(K, true); RealArmor.bUseArmorZeroBacking = true;
	TestTrue(TEXT("合法防具零底牌判红免伤"), K.SubmitDecision(RealArmor, Err));
	TestEqual(TEXT("防具判定产 J04"), K.CountFactsByMoment(EHKAtomicMoment::J04), 1);
	TestEqual(TEXT("防具免伤"), K.FindPlayer(1)->CurrentHp, 4);

	// 2. 合法转化防御（手牌非闪转为闪：C05 + C07）+ 决斗拒绝摸牌转化保留原号、双底牌转化决斗杀成功。
	FHKBattleFlowStartConfig Cfg2 = HeroKillS28BR2Tests::MakeConfig(28611ULL, 2);
	Cfg2.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
	Cfg2.Deck.Entries[2].CardId = TEXT("CARD_DUEL");
	FHKSourceRegistrationSpec DodgeConv;
	DodgeConv.OwnerSeat = 1; DodgeConv.SkillId = TEXT("SK_R2_DCONV"); DodgeConv.HandlerId = TEXT("EFF_CONV");
	DodgeConv.Channel = EHKSourceChannel::Active; DodgeConv.bAllowVirtualConvert = true; DodgeConv.MinBackingCards = 1; DodgeConv.MaxBackingCards = 1;
	DodgeConv.AllowedAuthPurposes = { EHKSourceAuthPurpose::DodgeResponse }; DodgeConv.AllowedAuthRoles = { EHKCardRole::Dodge };
	FHKSourceRegistrationSpec DrawConv = DodgeConv;
	DrawConv.SkillId = TEXT("SK_R2_DRAWCONV"); DrawConv.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; DrawConv.AllowedAuthRoles = { EHKCardRole::Trick };
	FHKSourceRegistrationSpec Spear = DodgeConv;
	Spear.SkillId = TEXT("SK_R2_SPEAR"); Spear.MinBackingCards = 2; Spear.MaxBackingCards = 2;
	Spear.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeResponse }; Spear.AllowedAuthRoles = { EHKCardRole::Strike };
	Cfg2.AuthSources = { DodgeConv, DrawConv, Spear };
	FHKBattleFlowKernel C;
	if (!TestTrue(TEXT("转化与决斗局开局"), C.TryStart(Cfg2, Err))) return false;
	auto FindSrc = [&](const TCHAR* Id, uint64& OutId, uint32& OutGen)
	{
		for (const auto& I : C.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == Id) { OutId = I.SourceInstanceId; OutGen = I.SourceGeneration; return true; } }
		return false;
	};
	uint64 SId = 0ULL; uint32 SGen = 0U;
	FHKStrikeActionInput S2; S2.AttackerSeat = 0; S2.BackingCardIds = { C.GetZones().GetHandCards(0)[0] }; S2.TargetSeats = { 1 };
	TestTrue(TEXT("出杀待转化防闪"), C.TryBeginStrike(S2, Ev, Err));
	TestTrue(TEXT("找闪转化源"), FindSrc(TEXT("SK_R2_DCONV"), SId, SGen));
	FHKFlowDecisionSubmission ConvDodge = HKLoadoutParity::Reply(C, true);
	ConvDodge.bUseVirtualConvert = true; ConvDodge.ChosenEntityCardId = C.GetZones().GetHandCards(1)[0];
	ConvDodge.ChosenActionKey = TEXT("SK_R2_DCONV"); ConvDodge.ChosenSourceInstanceId = SId; ConvDodge.ChosenSourceGeneration = SGen;
	TestTrue(TEXT("合法转化防闪成功"), C.SubmitDecision(ConvDodge, Err));
	TestEqual(TEXT("转化防闪免伤"), C.FindPlayer(1)->CurrentHp, 4);
	TestEqual(TEXT("产出响应 C05 与转化 C07"), C.CountFactsByMoment(EHKAtomicMoment::C05) + C.CountFactsByMoment(EHKAtomicMoment::C07), 2);
	// 给席 1 补 1 张牌用于双底牌决斗响应。
	TestTrue(TEXT("席 1 补牌"), C.TestOnly_MoveCardDirect(C.GetZones().GetDrawPile()[0], FHeroKillCardLocation::MakeHand(1), Err));
	FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
	Duel.BackingCardIds = { C.GetZones().GetHandCards(0)[0] }; Duel.TargetSeats = { 1 }; Duel.Amount = 1;
	TestTrue(TEXT("发起决斗"), C.TryBeginTrick(Duel, Ev, Err));
	while (C.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond) TestTrue(TEXT("跳过无懈"), C.SubmitDecision(HKLoadoutParity::Reply(C, false), Err));
	const uint64 DuelSeq = C.GetOpenRequest().RequestSeq;
	TestTrue(TEXT("找错用途摸牌转化源"), FindSrc(TEXT("SK_R2_DRAWCONV"), SId, SGen));
	FHKFlowDecisionSubmission BadDuel = HKLoadoutParity::Reply(C, true);
	BadDuel.bUseVirtualConvert = true; BadDuel.ChosenEntityCardId = C.GetZones().GetHandCards(1)[0];
	BadDuel.ChosenActionKey = TEXT("SK_R2_DRAWCONV"); BadDuel.ChosenSourceInstanceId = SId; BadDuel.ChosenSourceGeneration = SGen;
	TestFalse(TEXT("决斗拒绝错用途转化保留原号"), C.SubmitDecision(BadDuel, Err));
	TestEqual(TEXT("决斗保留原号"), C.GetOpenRequest().RequestSeq, DuelSeq);
	TestTrue(TEXT("找双底牌杀源"), FindSrc(TEXT("SK_R2_SPEAR"), SId, SGen));
	FHKFlowDecisionSubmission SpearSub = HKLoadoutParity::Reply(C, true);
	SpearSub.bUseVirtualConvert = true; SpearSub.ChosenEntityCardIds = { C.GetZones().GetHandCards(1)[0], C.GetZones().GetHandCards(1)[1] };
	SpearSub.ChosenActionKey = TEXT("SK_R2_SPEAR"); SpearSub.ChosenSourceInstanceId = SId; SpearSub.ChosenSourceGeneration = SGen;
	TestTrue(TEXT("双底牌转化决斗杀成功"), C.SubmitDecision(SpearSub, Err));
	TestEqual(TEXT("轮到席 0 回杀"), C.GetOpenRequest().ResponderSeat, 0);
	TestEqual(TEXT("响应杀不占主动次数"), C.GetStrikesUsedThisTurn(), 1);
	TestTrue(TEXT("结清决斗守恒"), HKLoadoutParity::DeclineAll(C, Err) && C.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR2DyingSheshenTest, "HeroKill.S28B.ReviewR2.FarewellTerminalAndSheshenRecycle", HeroKillS28BR2Tests::Flags)
bool FHeroKillS28BR2DyingSheshenTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR2Tests::MakeConfig(2862ULL, 2);
	FHKSourceRegistrationSpec DirAuth;
	DirAuth.OwnerSeat = 0; DirAuth.SkillId = TEXT("SK_SHESHEN"); DirAuth.HandlerId = TEXT("EFF_SHESHEN");
	DirAuth.Channel = EHKSourceChannel::Active; DirAuth.bAllowZeroBacking = true; DirAuth.bSingleUseOpportunity = true; DirAuth.MaxAssignDrawCount = 2;
	DirAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialDirectAssign };
	Cfg.AuthSources.Add(DirAuth);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const auto& Inst = K.GetRegistry().GetAllInstances()[0];
	FHKSpecialInteractionInput DIn; DIn.Kind = EHKSpecialInteractionKind::DirectAssignDraw; DIn.ActorSeat = 0; DIn.DrawCount = 2;
	DIn.SourceKey = TEXT("SK_SHESHEN"); DIn.SourceInstanceId = Inst.SourceInstanceId; DIn.SourceGeneration = Inst.SourceGeneration;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起舍身直接分配"), K.TryBeginSpecialInteraction(DIn, Ev, Err));
	TestEqual(TEXT("进入直接分配选择"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DirectAssignSelect);
	FHKFlowDecisionSubmission Pick = HKLoadoutParity::Reply(K, true); Pick.ChosenTargetSeats = { 0, 1 };
	auto Invalid = Pick;
	Invalid.ChosenTargetSeats = {0, 2};
	const auto Before = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("越界分配拒绝"), K.SubmitDecision(Invalid, Err));
	TestEqual(TEXT("原号保留"), K.GetOpenRequest().RequestSeq, Pick.RequestSeq);
	TestEqual(TEXT("分配前无移牌"), K.GetZones().GetLastMoveSeq(), Before);
	TestTrue(TEXT("提交双席直接分配"), K.SubmitDecision(Pick, Err));
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));

	// 2. 真人诀别终局（保牌、零 L10、栈空）+ 吕雉鸩杀在首救回血至 0 后仍打断（拒转化药、原生药即死）。
	{
		FHKBattleFlowStartConfig FwCfg = HeroKillS28BR2Tests::MakeConfig(28621ULL, 3);
		FwCfg.Seats[0].bIsHuman = false; FwCfg.Seats[1].bIsHuman = true; FwCfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		FwCfg.Seats[1].InitialHp = 1; FwCfg.SeatProfiles.FindOrAdd(1).bHasFarewellBeforeRescue = true;
		FHKBattleFlowKernel Fw;
		if (!TestTrue(TEXT("真人诀别局开局"), Fw.TryStart(FwCfg, Err))) return false;
		const auto Hand1 = Fw.GetZones().GetHandCards(1);
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
		TestTrue(TEXT("致真人濒死"), Fw.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("先问诀别"), Fw.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingFarewell);
		TestTrue(TEXT("发动诀别判 EnemyWin"), Fw.SubmitDecision(HKLoadoutParity::Reply(Fw, true), Err));
		TestEqual(TEXT("真人死亡判敌胜"), Fw.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestEqual(TEXT("终局不交牌保留手牌"), Fw.GetZones().GetHandCards(1), Hand1);
		TestEqual(TEXT("终局零 L10 交接"), Fw.CountFactsByMoment(EHKAtomicMoment::L10), 0);
		TestTrue(TEXT("栈清空无残留"), !Fw.HasOpenRequest() && Fw.GetFrameStackDepth() == 0);

		FHKBattleFlowStartConfig PoCfg = HeroKillS28BR2Tests::MakeConfig(28622ULL, 3);
		PoCfg.FirstActiveSeat = 1; PoCfg.Seats[1].Faction = EHeroKillBattleFaction::Ally; PoCfg.Seats[1].InitialHp = 1;
		PoCfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
		PoCfg.SeatProfiles.FindOrAdd(2).bHasLvZhiPoisonKill = true;
		PoCfg.Deck.Entries[1].CardId = TEXT("CARD_PEACH");
		PoCfg.Deck.Entries[2].CardId = TEXT("CARD_PEACH");
		PoCfg.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_PEACH")).Heal = 1;
		FHKBattleFlowKernel Po;
		if (!TestTrue(TEXT("鸩杀打断局开局"), Po.TryStart(PoCfg, Err))) return false;
		Dmg.BaseAmount = 2;
		TestTrue(TEXT("2 点伤害压至 -1 血"), Po.TryBeginDamage(Dmg, Ev, Err));
		auto Rescue1 = HKLoadoutParity::Reply(Po, true); Rescue1.ChosenEntityCardId = Po.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席 1 先自救回至 0 血"), Po.SubmitDecision(Rescue1, Err));
		TestEqual(TEXT("席 1 回到 0 血仍濒死"), Po.FindPlayer(1)->CurrentHp, 0);
		while (Po.HasOpenRequest() && Po.GetOpenRequest().ResponderSeat != 2) TestTrue(TEXT("过非鸩杀席"), Po.SubmitDecision(HKLoadoutParity::Reply(Po, false), Err));
		const uint64 PoSeq = Po.GetOpenRequest().RequestSeq;
		const auto Hand2Pre = Po.GetZones().GetHandCards(2);
		auto BadPo = HKLoadoutParity::Reply(Po, true); BadPo.bIsLvZhiPoisonKill = true; BadPo.bUseVirtualConvert = true; BadPo.ChosenEntityCardId = Hand2Pre[0];
		TestFalse(TEXT("拒绝转化药鸩杀"), Po.SubmitDecision(BadPo, Err));
		TestEqual(TEXT("转化药鸩杀拒绝保留原号"), Po.GetOpenRequest().RequestSeq, PoSeq);
		TestEqual(TEXT("转化药鸩杀拒绝不消耗手牌"), Po.GetZones().GetHandCards(2), Hand2Pre);
		auto GoodPo = HKLoadoutParity::Reply(Po, true); GoodPo.bIsLvZhiPoisonKill = true; GoodPo.ChosenEntityCardId = Hand2Pre[0];
		TestTrue(TEXT("原生药鸩杀打断续救"), Po.SubmitDecision(GoodPo, Err));
		TestFalse(TEXT("席 1 即死"), Po.FindPlayer(1)->bAlive);
		TestFalse(TEXT("无后续求药"), Po.HasOpenRequest());
	}

	// 3. 跨弃牌回收舍身（牌堆剩 1 张 + 弃堆重洗 D07 >= 1，仍摸满 2 张不进发动者手牌，零 M07，H11 流失与 H07 伤害区分）。
	{
		FHKBattleFlowStartConfig RecCfg = HeroKillS28BR2Tests::MakeConfig(28623ULL, 2);
		RecCfg.AuthSources.Add(DirAuth);
		FHKBattleFlowKernel Rec;
		if (!TestTrue(TEXT("跨回收舍身局开局"), Rec.TryStart(RecCfg, Err))) return false;
		const TArray<int32> DrawInit = Rec.GetZones().GetDrawPile();
		for (int32 i = 1; i < DrawInit.Num(); ++i)
		{
			TestTrue(TEXT("移入弃牌堆留 1 张牌堆"), Rec.TestOnly_MoveCardDirect(DrawInit[i], FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
		TestEqual(TEXT("摸牌堆仅剩 1 张"), Rec.GetZones().GetDrawPile().Num(), 1);
		const int32 Hand0Before = Rec.GetZones().GetHandCards(0).Num();
		const auto& RInst = Rec.GetRegistry().GetAllInstances()[0];
		TestTrue(TEXT("舍身前流失 1 体力产 H11"), Rec.TryLoseHp(0, 1, TEXT("SheshenLose"), Err));
		TestEqual(TEXT("流失产 H11 不产 H07"), Rec.CountFactsByMoment(EHKAtomicMoment::H11), 1);
		TestEqual(TEXT("流失不产伤害 H07"), Rec.CountFactsByMoment(EHKAtomicMoment::H07), 0);
		FHKSpecialInteractionInput RIn; RIn.Kind = EHKSpecialInteractionKind::DirectAssignDraw; RIn.ActorSeat = 0; RIn.DrawCount = 2;
		RIn.SourceKey = TEXT("SK_SHESHEN"); RIn.SourceInstanceId = RInst.SourceInstanceId; RIn.SourceGeneration = RInst.SourceGeneration;
		TestTrue(TEXT("跨弃牌回收启动舍身"), Rec.TryBeginSpecialInteraction(RIn, Ev, Err));
		TestTrue(TEXT("触发弃牌回收 D07"), Rec.CountFactsByMoment(EHKAtomicMoment::D07) >= 1);
		TestEqual(TEXT("回收后仍摸满 2 张暂存"), Rec.GetZones().GetSettlementPile().Num(), 2);
		TestEqual(TEXT("不经发动者手牌"), Rec.GetZones().GetHandCards(0).Num(), Hand0Before);
		auto Assign = HKLoadoutParity::Reply(Rec, true); Assign.ChosenTargetSeats = { 1, 1 };
		TestTrue(TEXT("全部分配给席 1"), Rec.SubmitDecision(Assign, Err));
		TestEqual(TEXT("发动者手牌不变且零 M07"), Rec.CountFactsByMoment(EHKAtomicMoment::M07), 0);
		TestTrue(TEXT("跨回收舍身守恒"), Rec.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR2AcceptanceTest, "HeroKill.S28B.ReviewR2.AcceptanceClassification", HeroKillS28BR2Tests::Flags)
bool FHeroKillS28BR2AcceptanceTest::RunTest(const FString& Parameters)
{
	// 1. 验证未授权来源与转化标志分类守卫
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR2Tests::MakeConfig(2863ULL, 2);
	FHKCardEquipRuleInfo Tiger; Tiger.CardId = TEXT("CARD_OTHER"); Tiger.Slot = EHeroKillEquipmentSlot::Weapon; Tiger.bGrantsUnlimitedStrike = true; Tiger.bIsEquipment = true;
	Cfg.EquipRulesByCardId.Add(Tiger.CardId, Tiger);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 Strike1 = K.GetZones().GetHandCards(0)[0];
	const int32 Strike2 = K.GetZones().GetHandCards(0)[1];
	const int32 TigerCard = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("席 0 装备虎符无限杀武器"), K.TestOnly_MoveCardDirect(TigerCard, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));

	FHKStrikeActionInput In1; In1.AttackerSeat = 0; In1.BackingCardIds = { Strike1 }; In1.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("第 1 杀"), K.TryBeginStrike(In1, Ev, Err));
	FHKFlowDecisionSubmission BadConv = HKLoadoutParity::Reply(K, true); BadConv.bUseVirtualConvert = true; BadConv.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestFalse(TEXT("未授权转化出闪拒绝"), K.SubmitDecision(BadConv, Err));
	TestTrue(TEXT("放弃闪结清第 1 杀"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	// 2. 虎符连续第 2 杀放行；移出虎符后第 3 杀必须拒绝
	FHKStrikeActionInput In2; In2.AttackerSeat = 0; In2.BackingCardIds = { Strike2 }; In2.TargetSeats = { 1 };
	TestTrue(TEXT("虎符连续第 2 杀放行"), K.TryBeginStrike(In2, Ev, Err));
	TestTrue(TEXT("结清第 2 杀"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("连续两杀共扣 2 血"), K.FindPlayer(1)->CurrentHp, 2);
	TestEqual(TEXT("主动杀分类"), K.CountFactsByMoment(EHKAtomicMoment::C03), 2);
	TestEqual(TEXT("两次主动用杀计次"), K.GetStrikesUsedThisTurn(), 2);

	TestTrue(TEXT("移除虎符武器"), K.TestOnly_MoveCardDirect(TigerCard, FHeroKillCardLocation::MakeDiscardPile(), Err));
	int32 ExtraStrike = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : K.GetZones().GetDrawPile())
	{
		if (K.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_STRIKE")) { ExtraStrike = CId; break; }
	}
	if (!TestTrue(TEXT("第三张杀必须存在"), ExtraStrike != FHeroKillEntityCard::InvalidEntityCardId)) return false;
	{
		TestTrue(TEXT("补一张杀到席 0 手牌"), K.TestOnly_MoveCardDirect(ExtraStrike, FHeroKillCardLocation::MakeHand(0), Err));
		FHKStrikeActionInput In3; In3.AttackerSeat = 0; In3.BackingCardIds = { ExtraStrike }; In3.TargetSeats = { 1 };
		TestFalse(TEXT("移出虎符后超次连杀被拒绝"), K.TryBeginStrike(In3, Ev, Err));
	}
	{
		auto Pay = Cfg;
		Pay.OpeningCardsPerSeat = 3;
		Pay.Deck.Entries[4].CardId = TEXT("CARD_OTHER");
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("虎符支付开局"), B.TryStart(Pay, Err))) return false;
		const auto Hand = B.GetZones().GetHandCards(0);
		TestTrue(TEXT("手牌装虎符"), B.TryPlayEquipment(0, Hand[2], Err));
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {Hand[0]};
		if (!TestTrue(TEXT("首杀结清"), B.TryBeginStrike(Attack, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err))) return false;
		Attack.BackingCardIds = {Hand[1]};
		Attack.CostCardIds = {Hand[2]};
		const auto Seq = B.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("同次支付移除虎符后超限"), B.TryBeginStrike(Attack, Ev, Err));
		TestEqual(TEXT("支付拒绝零移动"), B.GetZones().GetLastMoveSeq(), Seq);
		TestEqual(TEXT("支付拒绝零扣次"), B.GetStrikesUsedThisTurn(), 1);
		Attack.CostCardIds.Reset();
		TestTrue(TEXT("保留虎符后重试"), B.TryBeginStrike(Attack, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err));
	}
	{
		auto Lucky = HeroKillS28BR2Tests::MakeConfig(2864, 2);
		Lucky.OpeningCardsPerSeat = 1;
		Lucky.Deck.Entries[1].CardId = TEXT("CARD_DODGE");
		Lucky.Deck.Entries[3].CardId = TEXT("CARD_DODGE");
		Lucky.SeatProfiles.FindOrAdd(0).StrikeRequiredDodgeCount = 2;
		FHKFlowListenerSpec Empty;
		Empty.Registration.OwnerSeat = 1;
		Empty.Registration.SkillId = TEXT("SK_LUCKY");
		Empty.Registration.HandlerId = TEXT("EFF_DRAW");
		Empty.Registration.ListenMoment = EHKAtomicMoment::M07;
		Empty.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Empty.Registration.bMandatory = true;
		Empty.bNeedEmptyHandNonExcluded = true;
		Empty.Action = EHKFlowListenerAction::DrawCards;
		Empty.IntParam = 2;
		Lucky.Listeners.Add(Empty);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("强运局开局"), B.TryStart(Lucky, Err))) return false;
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {B.GetZones().GetHandCards(0)[0]};
		if (!TestTrue(TEXT("双闪攻击"), B.TryBeginStrike(Attack, Ev, Err))) return false;
		auto First = HKLoadoutParity::Reply(B, true);
		First.ChosenEntityCardId = B.GetZones().GetHandCards(1)[0];
		auto NoArmor = HKLoadoutParity::Reply(B, true);
		NoArmor.bUseArmorZeroBacking = true;
		TestFalse(TEXT("无防具不得零底牌出闪"), B.SubmitDecision(NoArmor, Err));
		TestEqual(TEXT("保留首闪"), B.GetOpenRequest().RequestSeq, First.RequestSeq);
		if (!TestTrue(TEXT("首闪"), B.SubmitDecision(First, Err))) { AddError(Err); return false; }
		TestEqual(TEXT("强运补二"), B.GetZones().GetHandCards(1).Num(), 2);
		TestEqual(TEXT("仍需第二闪"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		auto Second = HKLoadoutParity::Reply(B, true);
		TestTrue(TEXT("第二闪换号"), Second.RequestSeq > First.RequestSeq);
		for (int32 Id : B.GetZones().GetHandCards(1))
		{
			if (B.GetZones().FindEntityCard(Id)->CardId == TEXT("CARD_DODGE")) Second.ChosenEntityCardId = Id;
		}
		TestTrue(TEXT("补牌出第二闪"), B.SubmitDecision(Second, Err));
		TestEqual(TEXT("响应分类"), B.CountFactsByMoment(EHKAtomicMoment::C05), 2);
		TestEqual(TEXT("双闪免伤"), B.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Err));
	}
	{
		auto Wolf = HeroKillS28BR2Tests::MakeConfig(2865, 4);
		Wolf.Deck.Entries[0].CardId = TEXT("CARD_WOLF");
		Wolf.Deck.Entries[4].CardId = TEXT("CARD_STRIKE");
		auto& Rule = Wolf.EquipRulesByCardId.Add(TEXT("CARD_WOLF"));
		Rule.bIsEquipment = true;
		Rule.bLastHandStrikeThreeTargets = true;
		Rule.AttackRange = 2;
		FHKFlowListenerSpec Empty;
		Empty.Registration.OwnerSeat = 0;
		Empty.Registration.SkillId = TEXT("SK_EMPTY");
		Empty.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
		Empty.Registration.ListenMoment = EHKAtomicMoment::M07;
		Empty.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Empty.Registration.bMandatory = true;
		Empty.Action = EHKFlowListenerAction::DrawCards;
		Empty.IntParam = 2;
		Wolf.Listeners.Add(Empty);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("狼牙开局"), B.TryStart(Wolf, Err))) return false;
		const auto Hand = B.GetZones().GetHandCards(0);
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.BackingCardIds = {Hand[1]};
		Attack.TargetSeats = {1, 2, 3};
		TestFalse(TEXT("未装且非末手拒绝"), B.TryBeginStrike(Attack, Ev, Err));
		TestTrue(TEXT("装入狼牙棒"), B.TryPlayEquipment(0, Hand[0], Err));
		if (!TestTrue(TEXT("末手锁三目标"), B.TryBeginStrike(Attack, Ev, Err))) return false;
		TestEqual(TEXT("补摸两张"), B.GetZones().GetHandCards(0).Num(), 2);
		TestTrue(TEXT("逐席放弃"), HKLoadoutParity::DeclineAll(B, Err));
		for (int32 Seat = 1; Seat < 4; ++Seat) TestEqual(TEXT("三个目标均受伤"), B.FindPlayer(Seat)->CurrentHp, 3);
		TestEqual(TEXT("单次出杀"), B.GetStrikesUsedThisTurn(), 1);
		TestEqual(TEXT("按张锁定一次"), B.CountFactsByMoment(EHKAtomicMoment::A02), 1);
		TestEqual(TEXT("三项分别确定"), B.CountFactsByMoment(EHKAtomicMoment::A06), 3);
		TestEqual(TEXT("三次放弃闪"), B.CountFactsByMoment(EHKAtomicMoment::A13), 3);
		TestTrue(TEXT("结清守恒"), !B.HasOpenRequest() && B.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
