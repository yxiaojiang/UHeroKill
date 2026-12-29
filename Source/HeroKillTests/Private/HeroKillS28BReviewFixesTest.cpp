// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B Review R1 修复 4 项（模拟支付计票、统一响应窗口、拼点泄密与濒死顺序、交互重试与顺序）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，4 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28BR1Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 Seats = 3)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S28B_R1"); Cfg.Deck.Name = TEXT("S28B R1 牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 18; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = (i % 2 == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_DODGE");
			E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BFixPaymentTest, "HeroKill.S28B.Review.PaymentSimulatedTally", HeroKillS28BR1Tests::Flags)
bool FHeroKillS28BFixPaymentTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR1Tests::MakeConfig(2851ULL, 2);
	FHKCardEquipRuleInfo W; W.CardId = TEXT("CARD_DODGE"); W.Slot = EHeroKillEquipmentSlot::Weapon; W.AttackRange = 3; W.bIsEquipment = true;
	Cfg.EquipRulesByCardId.Add(W.CardId, W);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 WId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("装备武器"), K.TestOnly_MoveCardDirect(WId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
	int32 R1 = 0, Q1 = 0, R2 = 0, Q2 = 0; bool U1 = false, U2 = false;
	FHKPrecheckService::QueryAttackRangeAndStrikeQuota(K.GetZones(), Cfg.EquipRulesByCardId, 0, {}, 1, 0, R1, U1, Q1);
	FHKPrecheckService::QueryAttackRangeAndStrikeQuota(K.GetZones(), Cfg.EquipRulesByCardId, 0, { WId }, 1, 0, R2, U2, Q2);
	TestEqual(TEXT("持有武器射程 3"), R1, 3);
	TestEqual(TEXT("模拟支付武器后射程回落 1"), R2, 1);

	// 虎符无限杀 + 同次支付移出唯一虎符拒绝（零移牌零扣次）+ 保留虎符重试成功。
	FHKBattleFlowStartConfig TCfg = HeroKillS28BR1Tests::MakeConfig(28510ULL, 3);
	TCfg.OpeningCardsPerSeat = 3;
	TCfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
	TCfg.Deck.Entries[3].CardId = TEXT("CARD_STRIKE");
	TCfg.Deck.Entries[6].CardId = TEXT("CARD_TALLY");
	FHKCardEquipRuleInfo Tally; Tally.CardId = TEXT("CARD_TALLY"); Tally.Slot = EHeroKillEquipmentSlot::Weapon; Tally.bIsEquipment = true; Tally.bGrantsUnlimitedStrike = true;
	TCfg.EquipRulesByCardId.Add(Tally.CardId, Tally);
	FHKBattleFlowKernel T;
	if (!TestTrue(TEXT("虎符模拟支付局开局"), T.TryStart(TCfg, Err))) return false;
	const auto Hand0 = T.GetZones().GetHandCards(0);
	TestTrue(TEXT("装备虎符"), T.TryPlayEquipment(0, Hand0[2], Err));
	FHKStrikeActionInput First; First.AttackerSeat = 0; First.BackingCardIds = { Hand0[0] }; First.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("首杀结清"), T.TryBeginStrike(First, Ev, Err) && HKLoadoutParity::DeclineAll(T, Err));
	TestEqual(TEXT("已用 1 次杀"), T.GetStrikesUsedThisTurn(), 1);
	FHKStrikeActionInput Second; Second.AttackerSeat = 0; Second.BackingCardIds = { Hand0[1] }; Second.TargetSeats = { 1 };
	TestTrue(TEXT("保留虎符预检可再杀"), T.PreviewStrikeEligibility(Second, Err));
	Second.CostCardIds = { Hand0[2] };
	const uint64 MoveSeqBefore = T.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("移除唯一虎符后预检与提交均拒绝"), T.PreviewStrikeEligibility(Second, Err) || T.TryBeginStrike(Second, Ev, Err));
	TestEqual(TEXT("拒绝后零移牌"), T.GetZones().GetLastMoveSeq(), MoveSeqBefore);
	TestEqual(TEXT("拒绝后不扣出杀次数"), T.GetStrikesUsedThisTurn(), 1);
	Second.CostCardIds.Reset();
	TestTrue(TEXT("保留虎符真实再杀成功"), T.TryBeginStrike(Second, Ev, Err) && HKLoadoutParity::DeclineAll(T, Err));
	TestEqual(TEXT("连杀后席 1 扣 2 血"), T.FindPlayer(1)->CurrentHp, 2);
	TestTrue(TEXT("虎符局守恒"), T.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BFixResponseTest, "HeroKill.S28B.Review.UnifiedResponseWindows", HeroKillS28BR1Tests::Flags)
bool FHeroKillS28BFixResponseTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR1Tests::MakeConfig(2852ULL, 2);
	Cfg.OpeningCardsPerSeat = 3;
	Cfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
	Cfg.Deck.Entries[1].CardId = TEXT("CARD_DODGE");
	Cfg.Deck.Entries[3].CardId = TEXT("CARD_DODGE");
	Cfg.SeatProfiles.FindOrAdd(0).StrikeRequiredDodgeCount = 2;
	FHKSourceRegistrationSpec WrongPurpose;
	WrongPurpose.OwnerSeat = 1; WrongPurpose.SkillId = TEXT("SK_FAKE_FAREWELL"); WrongPurpose.HandlerId = TEXT("EFF_FAKE");
	WrongPurpose.Channel = EHKSourceChannel::Active; WrongPurpose.bAllowVirtualConvert = true;
	WrongPurpose.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialGongxin };
	Cfg.AuthSources.Add(WrongPurpose);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const auto& FakeInst = K.GetRegistry().GetAllInstances()[0];
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出双闪杀打开统一响应窗"), K.TryBeginStrike(In, Ev, Err));
	const uint64 Seq1 = K.GetOpenRequest().RequestSeq;
	const uint64 MovePre = K.GetZones().GetLastMoveSeq();
	FHKFlowDecisionSubmission Bad = HKLoadoutParity::Reply(K, true); Bad.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0]; // 他人牌
	TestFalse(TEXT("越权提交他人牌被拒"), K.SubmitDecision(Bad, Err));
	FHKFlowDecisionSubmission Impersonate = HKLoadoutParity::Reply(K, true);
	Impersonate.bUseVirtualConvert = true; Impersonate.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	Impersonate.ChosenActionKey = TEXT("SK_FAKE_FAREWELL"); Impersonate.ChosenSourceInstanceId = FakeInst.SourceInstanceId; Impersonate.ChosenSourceGeneration = FakeInst.SourceGeneration;
	TestFalse(TEXT("非防御用途实例不能转化防御"), K.SubmitDecision(Impersonate, Err));
	FHKFlowDecisionSubmission NoArmor = HKLoadoutParity::Reply(K, true); NoArmor.bUseArmorZeroBacking = true;
	TestFalse(TEXT("无防具零底牌拒绝"), K.SubmitDecision(NoArmor, Err));
	TestEqual(TEXT("全部非法提交后保留原序号"), K.GetOpenRequest().RequestSeq, Seq1);
	TestEqual(TEXT("非法提交零移牌"), K.GetZones().GetLastMoveSeq(), MovePre);
	// 独立双闪：第一闪后重签新序号开启第二闪，拒绝重投旧号并核两张闪实体入弃堆。
	const int32 Dodge1Id = K.GetZones().GetHandCards(1)[0];
	FHKFlowDecisionSubmission D1 = HKLoadoutParity::Reply(K, true); D1.ChosenEntityCardId = Dodge1Id;
	TestTrue(TEXT("提交第一闪"), K.SubmitDecision(D1, Err));
	TestEqual(TEXT("进入第二闪独立窗口"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
	const uint64 Seq2 = K.GetOpenRequest().RequestSeq;
	TestTrue(TEXT("第二闪重签新号"), Seq2 > Seq1);
	const int32 Dodge2Id = K.GetZones().GetHandCards(1)[0];
	FHKFlowDecisionSubmission ReplayOld = HKLoadoutParity::Reply(K, true);
	ReplayOld.RequestSeq = Seq1; ReplayOld.ChosenEntityCardId = Dodge2Id;
	TestFalse(TEXT("第二闪窗口拒绝重投旧序号"), K.SubmitDecision(ReplayOld, Err));
	TestEqual(TEXT("重投旧号拒绝保留第二闪序号"), K.GetOpenRequest().RequestSeq, Seq2);
	FHKFlowDecisionSubmission D2 = HKLoadoutParity::Reply(K, true); D2.ChosenEntityCardId = Dodge2Id;
	TestTrue(TEXT("提交第二闪完成防御"), K.SubmitDecision(D2, Err));
	TestTrue(TEXT("两张不同闪实体均入弃堆"), Dodge1Id != Dodge2Id && K.GetZones().GetDiscardPile().Contains(Dodge1Id) && K.GetZones().GetDiscardPile().Contains(Dodge2Id));
	TestEqual(TEXT("双闪免伤"), K.FindPlayer(1)->CurrentHp, 4);
	TestFalse(TEXT("无残留挂起"), K.HasOpenRequest());
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BFixPindianDyingTest, "HeroKill.S28B.Review.PindianLeakDyingOrder", HeroKillS28BR1Tests::Flags)
bool FHeroKillS28BFixPindianDyingTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR1Tests::MakeConfig(2853ULL, 3);
	Cfg.Seats[1].InitialHp = 1;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("致濒死求药按顺时针问席"), K.TryBeginDamage(Dmg, Ev, Err));
	TArray<int32> RescueOrder;
	while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
	{
		RescueOrder.Add(K.GetOpenRequest().ResponderSeat);
		TestTrue(TEXT("放弃求药"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	}
	const TArray<int32> ExpectedRescueOrder = { 1, 2 };
	TestEqual(TEXT("同阵营求药按顺时针席序问过席 1 -> 席 2"), RescueOrder, ExpectedRescueOrder);
	TestFalse(TEXT("席1阵亡"), K.FindPlayer(1)->bAlive);
	{
		auto Pindian = HeroKillS28BR1Tests::MakeConfig(28531, 3);
		FHKSourceRegistrationSpec Auth;
		Auth.OwnerSeat = 0;
		Auth.SkillId = TEXT("SK_PINDIAN");
		Auth.HandlerId = TEXT("AUTH_PINDIAN");
		Auth.Channel = EHKSourceChannel::Active;
		Auth.bAllowZeroBacking = true;
		Auth.bSingleUseOpportunity = true;
		Auth.AllowedAuthPurposes = {EHKSourceAuthPurpose::SpecialPindian};
		Pindian.AuthSources.Add(Auth);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("暗拼点开局"), B.TryStart(Pindian, Err))) return false;
		const auto& Source = B.GetRegistry().GetAllInstances()[0];
		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::Pindian;
		In.ActorSeat = 0;
		In.TargetSeat = 1;
		In.SourceKey = Auth.SkillId;
		In.SourceInstanceId = Source.SourceInstanceId;
		In.SourceGeneration = Source.SourceGeneration;
		if (!TestTrue(TEXT("拼点"), B.TryBeginSpecialInteraction(In, Ev, Err))) return false;
		auto First = HKLoadoutParity::Reply(B, true);
		First.ChosenEntityCardId = B.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("先封存"), B.SubmitDecision(First, Err));
		const auto Hidden = B.BuildObserverView(2);
		TestTrue(TEXT("旁观未揭示"), Hidden.RevealedPindianCardIds.IsEmpty());
		TestFalse(TEXT("旁观不可见选牌"), Hidden.VisibleRequest.bOpen);
		for (int32 Viewer = 0; Viewer < 3; ++Viewer)
		{
			const auto View = B.BuildObserverView(Viewer);
			TestEqual(TEXT("封存中仅能查看自己的暗牌"), View.ViewerHandEntityIds, B.GetZones().GetHandCards(Viewer));
			TestEqual(TEXT("仅对手可见第二次提交请求"), View.VisibleRequest.bOpen, Viewer == 1);
			TestEqual(TEXT("其他观察者隐藏序号"), View.OpenRequestSeq, Viewer == 1 ? B.GetOpenRequest().RequestSeq : 0ULL);
			TestEqual(TEXT("其他观察者隐藏响应席"), View.OpenRequestResponderSeat, Viewer == 1 ? 1 : INDEX_NONE);
			TestTrue(TEXT("双方提交前无公开牌"), View.RevealedPindianCardIds.IsEmpty());
		}
		for (int32 Seat = 0; Seat < 3; ++Seat)
		{
			for (const auto& Line : B.BuildObserverView(Seat).VisibleLogs)
				TestFalse(TEXT("封存期无实体及点数字段"), Line.Contains(TEXT("ActorCard=")) || Line.Contains(TEXT("ActorRank="))
					|| Line.Contains(TEXT("TargetCard=")) || Line.Contains(TEXT("TargetRank=")));
		}
		auto Second = HKLoadoutParity::Reply(B, true);
		Second.ChosenEntityCardId = B.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("共同揭示"), B.SubmitDecision(Second, Err));
		const auto Revealed = B.BuildObserverView(2);
		TestTrue(TEXT("仅在双方提交后公开两牌"), Revealed.RevealedPindianCardIds.Contains(First.ChosenEntityCardId)
			&& Revealed.RevealedPindianCardIds.Contains(Second.ChosenEntityCardId));
		for (int32 Seat = 0; Seat < 3; ++Seat)
		{
			const auto View = B.BuildObserverView(Seat);
			const auto Expected = FString::Printf(TEXT("PindianRevealed:ActorCard=%d:TargetCard=%d:ActorRank=%d:TargetRank=%d:Winner=%d"),
				First.ChosenEntityCardId, Second.ChosenEntityCardId, 1, 2, 1);
			TestTrue(TEXT("共同揭示双方实体、点数及胜者"), View.VisibleLogs.Contains(Expected));
		}
	}
	{
		auto Dying = HeroKillS28BR1Tests::MakeConfig(28532, 3);
		Dying.FirstActiveSeat = 2;
		Dying.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Dying.Seats[1].InitialHp = 1;
		Dying.SeatProfiles.FindOrAdd(1).bHasFarewellBeforeRescue = true;
		Dying.SeatProfiles.FindOrAdd(2).bHasLvZhiPoisonKill = true;
		Dying.Deck.Entries[2].CardId = TEXT("CARD_PEACH");
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("诀别鸩杀局"), B.TryStart(Dying, Err))) return false;
		FHKDamageInput Damage;
		Damage.SourceSeat = 0;
		Damage.TargetSeat = 1;
		Damage.BaseAmount = 1;
		TestTrue(TEXT("进入濒死"), B.TryBeginDamage(Damage, Ev, Err));
		TestEqual(TEXT("诀别先问"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingFarewell);
		TestTrue(TEXT("放弃诀别"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
		TestEqual(TEXT("轮到吕雉"), B.GetOpenRequest().ResponderSeat, 2);
		auto Poison = HKLoadoutParity::Reply(B, true);
		Poison.bIsLvZhiPoisonKill = true;
		Poison.ChosenEntityCardId = B.GetZones().GetHandCards(2)[0];
		auto Ordinary = Poison;
		Ordinary.bIsLvZhiPoisonKill = false;
		const auto Before = B.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("敌席不能普通救援"), B.SubmitDecision(Ordinary, Err));
		TestEqual(TEXT("保留鸩杀原号"), B.GetOpenRequest().RequestSeq, Poison.RequestSeq);
		TestEqual(TEXT("拒绝不耗药"), B.GetZones().GetLastMoveSeq(), Before);
		auto Converted = Poison;
		Converted.bUseVirtualConvert = true;
		TestFalse(TEXT("鸩杀禁止转化药"), B.SubmitDecision(Converted, Err));
		TestEqual(TEXT("转化拒绝保留原号"), B.GetOpenRequest().RequestSeq, Poison.RequestSeq);
		TestEqual(TEXT("转化拒绝不耗药"), B.GetZones().GetLastMoveSeq(), Before);
		TestTrue(TEXT("实体药鸩杀"), B.SubmitDecision(Poison, Err));
		TestTrue(TEXT("死亡且无后续求药"), !B.FindPlayer(1)->bAlive && !B.HasOpenRequest());
		auto Terminal = Dying;
		Terminal.Seats[1].bIsHuman = true;
		Terminal.Seats[0].bIsHuman = false;
		Terminal.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		Terminal.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
		FHKBattleFlowKernel End;
		if (!TestTrue(TEXT("真人诀别局"), End.TryStart(Terminal, Err) && End.TryBeginDamage(Damage, Ev, Err))) return false;
		const auto Saved = End.GetZones().GetHandCards(1);
		if (!TestEqual(TEXT("诀别先于求药"), End.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingFarewell)) return false;
		TestTrue(TEXT("接受诀别"), End.SubmitDecision(HKLoadoutParity::Reply(End, true), Err));
		TestEqual(TEXT("真人死亡终局"), End.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestEqual(TEXT("终局牌不交接"), End.GetZones().GetHandCards(1), Saved);
		TestEqual(TEXT("无死亡移交"), End.CountFactsByMoment(EHKAtomicMoment::L10), 0);
		TestTrue(TEXT("终局无额外求药"), !End.HasOpenRequest() && End.GetFrameStackDepth() == 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BFixInteractionOrderTest, "HeroKill.S28B.Review.InteractionRetryAndOrder", HeroKillS28BR1Tests::Flags)
bool FHeroKillS28BFixInteractionOrderTest::RunTest(const FString& Parameters)
{
	// 1. 攻心空花色拒绝与合法猜错造成 1 点独立伤害
	FHKBattleFlowStartConfig Cfg = HeroKillS28BR1Tests::MakeConfig(2854ULL, 2);
	FHKSourceRegistrationSpec GxAuth;
	GxAuth.OwnerSeat = 0; GxAuth.SkillId = TEXT("SK_GX"); GxAuth.HandlerId = TEXT("EFF_GX");
	GxAuth.Channel = EHKSourceChannel::Active; GxAuth.bAllowZeroBacking = true; GxAuth.bSingleUseOpportunity = true;
	GxAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialGongxin };
	FHKSourceRegistrationSpec ShAuth = GxAuth; ShAuth.SkillId = TEXT("SK_SH"); ShAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialDirectAssign }; ShAuth.MaxAssignDrawCount = 2;
	Cfg.AuthSources = { GxAuth, ShAuth };

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	uint64 GxId = 0ULL, ShId = 0ULL; uint32 GxGen = 0U, ShGen = 0U;
	for (const auto& I : K.GetRegistry().GetAllInstances())
	{
		if (I.Spec.SkillId == TEXT("SK_GX")) { GxId = I.SourceInstanceId; GxGen = I.SourceGeneration; }
		if (I.Spec.SkillId == TEXT("SK_SH")) { ShId = I.SourceInstanceId; ShGen = I.SourceGeneration; }
	}
	FHKSpecialInteractionInput Gx; Gx.Kind = EHKSpecialInteractionKind::Gongxin; Gx.ActorSeat = 0; Gx.TargetSeat = 1;
	Gx.SourceKey = TEXT("SK_GX"); Gx.SourceInstanceId = GxId; Gx.SourceGeneration = GxGen;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起攻心"), K.TryBeginSpecialInteraction(Gx, Ev, Err));
	TestEqual(TEXT("先猜花色"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::GongxinGuessSuit);
	for (int32 Viewer = 0; Viewer < 2; ++Viewer)
	{
		const auto View = K.BuildObserverView(Viewer);
		TestEqual(TEXT("猜测前不公开实体"), View.RevealedGongxinCardId, FHeroKillEntityCard::InvalidEntityCardId);
		TestFalse(TEXT("猜测前无揭示战报"), View.VisibleLogs.ContainsByPredicate([](const auto& Line){return Line.Contains(TEXT("GongxinRevealed"));}));
	}
	const auto GuessSeq = K.GetOpenRequest().RequestSeq;
	const auto BeforeGuess = K.GetZones().GetHandCards(0);
	const auto BeforeRng = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	FHKFlowDecisionSubmission BadGuess = HKLoadoutParity::Reply(K, true); BadGuess.ChosenSuit = EHeroKillCardSuit::None;
	TestFalse(TEXT("空花色拒绝"), K.SubmitDecision(BadGuess, Err));
	TestEqual(TEXT("非法猜测保持原号"), K.GetOpenRequest().RequestSeq, GuessSeq);
	TestEqual(TEXT("非法猜测不抽手牌"), K.GetZones().GetHandCards(0), BeforeGuess);
	TestEqual(TEXT("非法猜测不消耗技能流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), BeforeRng);
	// 牌表全为 Heart，故意猜 Spade 验证猜错造成目标席 1 受 1 点独立伤害
	FHKFlowDecisionSubmission WrongGuess = HKLoadoutParity::Reply(K, true); WrongGuess.ChosenSuit = EHeroKillCardSuit::Spade;
	TestTrue(TEXT("猜错花色触发 1 点独立伤害"), K.SubmitDecision(WrongGuess, Err));
	TestEqual(TEXT("目标席 1 猜错受 1 点独立伤害"), K.FindPlayer(1)->CurrentHp, 3);
	TestTrue(TEXT("攻心不归入攻击杀"), K.GetPublishedFacts().ContainsByPredicate([](const auto& Fact)
	{
		return Fact.Moment == EHKAtomicMoment::H08 && Fact.ReasonTag == TEXT("Cat=IndependentSkill");
	}));
	TestEqual(TEXT("攻心不占主动杀次数"), K.GetStrikesUsedThisTurn(), 0);

	const auto Revealed = K.BuildObserverView(1).RevealedGongxinCardId;
	TestTrue(TEXT("揭示来自发动者原手牌"), BeforeGuess.Contains(Revealed));
	const auto LogLine = FString::Printf(TEXT("GongxinRevealed:Card=%d:EffectiveSuit=%d:GuessedSuit=%d:Matched=0"),
		Revealed, static_cast<int32>(EHeroKillCardSuit::Heart), static_cast<int32>(EHeroKillCardSuit::Spade));
	for (int32 Viewer = 0; Viewer < 2; ++Viewer)
	{
		const auto View = K.BuildObserverView(Viewer);
		TestEqual(TEXT("猜错后同时揭示"), View.RevealedGongxinCardId, Revealed);
		TestTrue(TEXT("公开实体、有效花色和猜测结果"), View.VisibleLogs.Contains(LogLine));
	}
	// 2. 舍身错误分配拒绝后保留原请求序号并可合法重试
	FHKSpecialInteractionInput Sh; Sh.Kind = EHKSpecialInteractionKind::DirectAssignDraw; Sh.ActorSeat = 0; Sh.DrawCount = 2;
	Sh.SourceKey = TEXT("SK_SH"); Sh.SourceInstanceId = ShId; Sh.SourceGeneration = ShGen;
	const auto ActorBefore = K.GetZones().GetHandCards(0);
	const auto Pool = K.GetZones().GetDrawPile();
	if (!TestTrue(TEXT("舍身有两张可分配"), Pool.Num() >= 2)) return false;
	TestTrue(TEXT("发起舍身"), K.TryBeginSpecialInteraction(Sh, Ev, Err));
	const uint64 ShSeq = K.GetOpenRequest().RequestSeq;
	TestEqual(TEXT("舍身暂存不经发动者手牌"), K.GetZones().GetHandCards(0), ActorBefore);
	TestTrue(TEXT("只有发动者可见选择窗"), K.BuildObserverView(0).VisibleRequest.bOpen && !K.BuildObserverView(1).VisibleRequest.bOpen);
	FHKFlowDecisionSubmission BadAssign = HKLoadoutParity::Reply(K, true); BadAssign.ChosenTargetSeats = { 0 }; // 少于 2 席
	TestFalse(TEXT("舍身长度不匹配拒绝"), K.SubmitDecision(BadAssign, Err));
	TestEqual(TEXT("拒绝后保留原请求序号"), K.GetOpenRequest().RequestSeq, ShSeq);
	FHKFlowDecisionSubmission GoodAssign = HKLoadoutParity::Reply(K, true); GoodAssign.ChosenTargetSeats = { 0, 1 };
	TestTrue(TEXT("同序号合法重试成功"), K.SubmitDecision(GoodAssign, Err));
	TestTrue(TEXT("首张归发动者"), K.GetZones().GetHandCards(0).Contains(Pool[0]));
	TestTrue(TEXT("第二张只归受领席"), K.GetZones().GetHandCards(1).Contains(Pool[1]) && !K.GetZones().GetHandCards(0).Contains(Pool[1]));
	TestEqual(TEXT("舍身直接分配不产空手 M07"), K.CountFactsByMoment(EHKAtomicMoment::M07), 0);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));

	// 3. 攻心猜错致 1 血目标进入濒死求药
	{
		FHKBattleFlowStartConfig CfgD = HeroKillS28BR1Tests::MakeConfig(2855ULL, 2);
		CfgD.Seats[1].InitialHp = 1;
		CfgD.AuthSources = { GxAuth };
		FHKBattleFlowKernel KD;
		if (!TestTrue(TEXT("1血攻心局开局"), KD.TryStart(CfgD, Err))) return false;
		const auto& InstD = KD.GetRegistry().GetAllInstances()[0];
		FHKSpecialInteractionInput GxD; GxD.Kind = EHKSpecialInteractionKind::Gongxin; GxD.ActorSeat = 0; GxD.TargetSeat = 1;
		GxD.SourceKey = TEXT("SK_GX"); GxD.SourceInstanceId = InstD.SourceInstanceId; GxD.SourceGeneration = InstD.SourceGeneration;
		uint64 EvD = 0ULL;
		TestTrue(TEXT("1血目标发起攻心"), KD.TryBeginSpecialInteraction(GxD, EvD, Err));
		FHKFlowDecisionSubmission WrongD = HKLoadoutParity::Reply(KD, true); WrongD.ChosenSuit = EHeroKillCardSuit::Spade;
		TestTrue(TEXT("猜错触发 1 点独立伤害进入濒死"), KD.SubmitDecision(WrongD, Err));
		TestEqual(TEXT("1血目标进入濒死求药窗"), KD.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		TestTrue(TEXT("濒死仍存活待救"), KD.FindPlayer(1)->bAlive && KD.FindPlayer(1)->CurrentHp == 0);
		TestTrue(TEXT("放弃救援结清"), HKLoadoutParity::DeclineAll(KD, Err));
		TestFalse(TEXT("目标阵亡"), KD.FindPlayer(1)->bAlive);
	}
	{
		auto Order = HeroKillS28BR1Tests::MakeConfig(2856, 3);
		Order.Deck.Entries[0].CardId = TEXT("CARD_HARVEST");
		Order.SeatProfiles.FindOrAdd(2).bHasHarvestPriority = true;
		for (int32 i = 0; i < 2; ++i)
		{
			FHKFlowListenerSpec L;
			L.Registration.OwnerSeat = 0;
			L.Registration.SkillId = i == 0 ? TEXT("SK_A") : TEXT("SK_B");
			L.Registration.HandlerId = TEXT("EFF_DRAW");
			L.Registration.ListenMoment = EHKAtomicMoment::C03;
			L.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
			L.bAskConfirm = true;
			L.Action = EHKFlowListenerAction::DrawCards;
			L.IntParam = 1;
			Order.Listeners.Add(L);
		}
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("自选和五谷开局"), B.TryStart(Order, Err))) return false;
		FHKTrickActionInput Harvest;
		Harvest.ActorSeat = 0;
		Harvest.Kind = EHKTrickKind::Harvest;
		Harvest.EffectiveCardId = TEXT("CARD_HARVEST");
		Harvest.BackingCardIds = {B.GetZones().GetHandCards(0)[0]};
		Harvest.TargetSeats = {0, 1, 2};
		if (!TestTrue(TEXT("出五谷"), B.TryBeginTrick(Harvest, Ev, Err))) return false;
		if (!TestEqual(TEXT("同级自选"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillOrder)) return false;
		auto Select = HKLoadoutParity::Reply(B, true);
		for (const auto& Option : B.GetOpenRequest().Options)
		{
			if (Option.OptionKey == TEXT("SK_B")) Select.OrderedTokens.Insert(Option.OpaqueToken, 0);
			else Select.OrderedTokens.Add(Option.OpaqueToken);
		}
		if (!TestTrue(TEXT("先选第二项"), B.SubmitDecision(Select, Err))) return false;
		TestEqual(TEXT("第二项先问"), B.GetOpenRequest().PromptKey, FString(TEXT("SK_B")));
		TestTrue(TEXT("放弃第二项"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
		TestEqual(TEXT("第一项仍可选"), B.GetOpenRequest().PromptKey, FString(TEXT("SK_A")));
		TestTrue(TEXT("放弃第一项"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
		TArray<int32> Seats;
		for (int32 i = 0; i < 24 && B.HasOpenRequest(); ++i)
		{
			auto Reply = HKLoadoutParity::Reply(B, false);
			if (Reply.Kind == EHKFlowRequestKind::HarvestPickCard)
			{
				Seats.Add(Reply.ResponderSeat);
				Reply.bAccept = true;
				Reply.ChosenEntityCardId = B.GetActiveHarvestPool()[0];
			}
			if (!TestTrue(TEXT("依次选牌"), B.SubmitDecision(Reply, Err))) return false;
		}
		TestEqual(TEXT("优先席先选，随后按回合顺序"), Seats, TArray<int32>({2, 0, 1}));
		TestTrue(TEXT("选牌清栈守恒"), !B.HasOpenRequest() && B.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
