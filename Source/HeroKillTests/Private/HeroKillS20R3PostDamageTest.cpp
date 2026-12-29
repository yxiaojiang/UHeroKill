// 版权与工程归属：HeroKill
// 职责：Step 20 R3 伤后 5 项（预算边界禁用与可用对比、可选费用预检拒绝重试、救援保留来源与目标角色、来源/受击/效果目标三分离、未支持与禁用监听隔离）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS20R3Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 SeatCount = 3, int32 Hp1 = 4)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S20R3"); Cfg.Deck.Name = TEXT("S20 R3 伤后牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 16; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = (i % 2 == 0) ? TEXT("CARD_PEACH") : TEXT("CARD_OTHER");
			E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = (s == 1) ? Hp1 : 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
	static FHeroKillSkillDefinition DrawSkill(const TCHAR* Id, const TCHAR* Timing, const TCHAR* Target, bool bOptional = true)
	{
		const auto Mode = bOptional ? EHeroKillSkillTriggerMode::OptionalTrigger : EHeroKillSkillTriggerMode::MandatoryTrigger;
		return HKLoadoutParity::MakeSkill(Id, Mode, Timing, Target, 10000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	}

	// 沿用原例的双席、交错发牌、起手二张和首轮摸一张。
	static bool Start(FHKBattleFlowKernel& K, FHKLoadoutTestRequest Req, FString& Err, bool bRescue = false)
	{
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;
		Req.Deck.Entries.Reset();
		const EHeroKillCardSuit Suits[] = {
			EHeroKillCardSuit::Heart, EHeroKillCardSuit::Spade, EHeroKillCardSuit::Diamond, EHeroKillCardSuit::Club
		};
		for (int32 i = 0; i < Req.Deck.ExpectedTotalCount; ++i)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = bRescue && i == 1 ? TEXT("CARD_PEACH") : TEXT("CARD_STRIKE");
			Entry.Suit = Suits[i % 4];
			Entry.Count = 1;
			FHeroKillCardRank::TryCreatePhysical(i % 13 + 1, Entry.Rank);
			Req.Deck.Entries.Add(Entry);
		}
		return K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err) && HKLoadoutParity::AdvanceToPlay(K, Err);
	}

	static bool BeginStrike(FHKBattleFlowKernel& K, FString& Err)
	{
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.BackingCardIds = {1};
		Strike.TargetSeats = {1};
		uint64 Event = 0;
		return K.TryBeginStrike(Strike, Event, Err) && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeDodge
			&& K.GetOpenRequest().ResponderSeat == 1;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R3BudgetBoundaryTest, "HeroKill.S20.PostDamage.BudgetBoundaryDisabledVsEligibleListener", HeroKillS20R3Tests::Flags)
bool FHeroKillS20R3BudgetBoundaryTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS20R3Tests::MakeConfig(2031ULL, 2);
	Cfg.MaxRootBudget = 32;
	FHKFlowListenerSpec L;
	L.Registration.Category = EHKSourceCategory::Innate; L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_R3_DIS");
	L.Registration.HandlerId = TEXT("EFF_DRAW_CARDS"); L.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
	L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.ListenMoment = EHKAtomicMoment::H08;
	L.Registration.bMandatory = true; L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 1;
	Cfg.Listeners.Add(L);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const uint64 SId = K.GetRegistry().GetAllInstances()[0].SourceInstanceId;
	TestTrue(TEXT("禁用来源"), K.TryDisableSourceByToken(SId, TEXT("Lock"), Err));
	const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("禁用监听不消耗额外预算也不触发"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("手牌未变"), K.GetZones().GetHandCards(0).Num(), Hand0);

	// 正式杀和伤害各占一格，第三格只在存在可用伤后技能时预留。
	for (int32 Limit : {1, 2, 3})
	{
		for (bool bDisabled : {true, false})
		{
			const auto Skill = HeroKillS20R3Tests::DrawSkill(TEXT("SK_S20_BUDGET"), TEXT("AfterDealDamage"), TEXT("Other"), false);
			const uint64 Seed = bDisabled ? 2035 : 2036;
			auto Req = HeroKillS21TestInternal::MakeBaseRequest(Seed, Seed, {Skill.SkillId}, {}, {{Skill.SkillId, Skill}}, Limit);
			FHKBattleFlowKernel B;
			if (!TestTrue(TEXT("紧预算开局"), HeroKillS20R3Tests::Start(B, Req, Err))) return false;
			const auto* Inst = HKLoadoutParity::FindSource(B, 0, Skill.SkillId);
			if (!TestNotNull(TEXT("技能已装配"), Inst)) return false;
			const uint64 Id = Inst->SourceInstanceId;
			if (bDisabled && !TestTrue(TEXT("禁用监听"), B.TryDisableSourceByToken(Id, TEXT("Lock"), Err))) return false;
			if (!TestTrue(TEXT("正式杀占用一格"), HeroKillS20R3Tests::BeginStrike(B, Err))) return false;
			const uint64 Root = B.GetBudget().ActiveRootEventId;
			TestEqual(TEXT("防御前根预算"), B.GetBudget().UsedCount, 1);
			const bool Finished = B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err);
			const bool bExpectedFinish = Limit >= (bDisabled ? 2 : 3);
			const bool bDraw = bExpectedFinish && !bDisabled;
			const int32 Count = FMath::Min(Limit, bDisabled ? 2 : 3);
			TestEqual(TEXT("放弃防御后按资格预留"), Finished, bExpectedFinish);
			TestEqual(TEXT("真实事件计费"), B.GetBudget().UsedCount, Count);
			TestEqual(TEXT("无残留预留"), B.GetBudget().ReservedCount, 0);
			TestEqual(TEXT("伤前拦截"), B.FindPlayer(1)->CurrentHp, bExpectedFinish ? 3 : 4);
			TestEqual(TEXT("受伤方摸牌量"), B.GetZones().GetHandCards(1).Num(), bDraw ? 3 : 2);
			TestEqual(TEXT("技能次数"), B.GetRegistry().FindInstance(Id)->UsedThisTurn, bDraw ? 1 : 0);
			TestEqual(TEXT("来源伤后事实"), B.CountFactsByMoment(EHKAtomicMoment::H08), bExpectedFinish ? 1 : 0);
			TestEqual(TEXT("预算结局"), B.GetOutcome(), bExpectedFinish ? EHKBattleOutcome::InProgress : EHKBattleOutcome::Faulted);
			const auto& Diag = B.GetDiagnostic();
			const auto& Charges = Diag.ChargedEvents;
			const auto& Parents = Diag.ParentEvents;
			if (!TestEqual(TEXT("实际分配数"), Charges.Num(), Count) || !TestEqual(TEXT("父号数"), Parents.Num(), Count)) return false;
			TestEqual(TEXT("出杀根号"), Charges[0], Root);
			TestEqual(TEXT("根无父号"), Parents[0], 0ULL);
			FString Trace;
			for (int32 i = 0; i < Count; ++i)
			{
				TestEqual(TEXT("事件只计一次"), Charges.Find(Charges[i]), i);
				if (i > 0) TestEqual(TEXT("子事件父号"), Parents[i], Charges[i - 1]);
				Trace += FString::Printf(TEXT(" %llu/%llu"), Charges[i], Parents[i]);
			}
			AddInfo(FString::Printf(TEXT("预算%d，禁用%d，结清%d，血量%d，事件/父号%s，原因%s"),
				Limit, bDisabled, Finished, B.FindPlayer(1)->CurrentHp, *Trace, *Diag.Reason));
			if (bExpectedFinish)
			{
				TestTrue(TEXT("杀收尾"), B.GetZones().GetDiscardPile().Contains(1));
			}
			else
			{
				TestEqual(TEXT("超限诊断"), Diag.Code, EHKFaultCode::BudgetExceeded);
				TestEqual(TEXT("诊断根预算"), Diag.MaxBudget, Limit);
				TestEqual(TEXT("诊断根号"), Diag.RootEventId, Root);
				TestFalse(TEXT("故障封口"), B.TryAdvancePhase(Err));
			}
			TestTrue(TEXT("清栈守恒"), !B.HasOpenRequest() && B.GetFrameStackDepth() == 0 && B.GetZones().VerifyConservation(Err));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R3OptCostRetryTest, "HeroKill.S20.PostDamage.OptionalCostPrecheckRejectsAndResubmitsAcrossTargetRules", HeroKillS20R3Tests::Flags)
bool FHeroKillS20R3OptCostRetryTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS20R3Tests::MakeConfig(2032ULL, 2);
	FHKFlowListenerSpec L;
	L.Registration.Category = EHKSourceCategory::Innate; L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_R3_COST");
	L.Registration.HandlerId = TEXT("EFF_DRAW_CARDS"); L.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
	L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.ListenMoment = EHKAtomicMoment::H08;
	L.Registration.bMandatory = false; L.bAskConfirm = true; L.bRequireDiscardCost = true;
	L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 2;
	Cfg.Listeners.Add(L);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("伤后挂起带费确认"), K.TryBeginDamage(Dmg, Ev, Err));
	const uint64 Seq = K.GetOpenRequest().RequestSeq;
	// 选他席牌支付应拒绝并保留原请求
	FHKFlowDecisionSubmission Bad = HKLoadoutParity::Reply(K, true, { K.GetZones().GetHandCards(1)[0] });
	TestFalse(TEXT("错归属费用牌拒绝"), K.SubmitDecision(Bad, Err));
	TestEqual(TEXT("保留原请求号可重试"), K.GetOpenRequest().RequestSeq, Seq);
	FHKFlowDecisionSubmission Good = HKLoadoutParity::Reply(K, true, { K.GetZones().GetHandCards(0)[0] });
	TestTrue(TEXT("改交本人手牌成功"), K.SubmitDecision(Good, Err));
	TestEqual(TEXT("手牌 2 - 1 + 2 = 3"), K.GetZones().GetHandCards(0).Num(), 3);

	// 同一条正式出杀链，分别核攻击者自用、受伤者作用于攻击者、攻击者延后选人。
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		const int32 Owner = Mode == 1 ? 1 : 0;
		const int32 Recipient = Mode == 2 ? 1 : 0;
		auto Skill = HeroKillS20R3Tests::DrawSkill(TEXT("SK_S20_COST"),
			Owner == 0 ? TEXT("AfterDealDamage") : TEXT("AfterTakeDamage"), Mode == 0 ? TEXT("Self") : TEXT("Other"));
		Skill.Cost.DiscardCount = Skill.CostDiscardCount = 1;
		if (Mode == 2)
		{
			Skill.Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
		}
		TArray<FString> Skills[2];
		Skills[Owner].Add(Skill.SkillId);
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(2041 + Mode, 2041 + Mode, Skills[0], Skills[1], {{Skill.SkillId, Skill}});
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("三种费用场景开局"), HeroKillS20R3Tests::Start(B, Req, Err))) return false;
		if (!TestTrue(TEXT("出杀并放弃防御"), HeroKillS20R3Tests::BeginStrike(B, Err)
			&& B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err))) return false;
		if (!TestTrue(TEXT("伤后确认"), HKLoadoutParity::IsSkillAsk(B))) return false;
		TestEqual(TEXT("费用由持有者支付"), B.GetOpenRequest().ResponderSeat, Owner);
		TestEqual(TEXT("技能来源"), B.GetOpenRequest().PromptKey, Skill.SkillId);
		const auto* Inst = HKLoadoutParity::FindSource(B, Owner, Skill.SkillId);
		if (!TestNotNull(TEXT("已装配技能"), Inst)) return false;
		const uint64 Id = Inst->SourceInstanceId;
		const auto Hand = B.GetZones().GetHandCards(Owner);
		const auto Discard = B.GetZones().GetDiscardPile();
		const auto Draw = B.GetZones().GetDrawPile();
		const auto Rng = B.GetRng();
		const auto Budget = B.GetBudget();
		const auto RequestSeq = B.GetOpenRequest().RequestSeq;
		const auto Move = B.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("空费用拒绝"), B.SubmitDecision(HKLoadoutParity::Reply(B, true), Err));
		if (!TestTrue(TEXT("仍可重试"), HKLoadoutParity::IsSkillAsk(B))) return false;
		TestEqual(TEXT("请求号不变"), B.GetOpenRequest().RequestSeq, RequestSeq);
		TestEqual(TEXT("手牌不变"), B.GetZones().GetHandCards(Owner), Hand);
		TestEqual(TEXT("弃堆不变"), B.GetZones().GetDiscardPile(), Discard);
		TestEqual(TEXT("摸堆不变"), B.GetZones().GetDrawPile(), Draw);
		TestEqual(TEXT("移牌不变"), B.GetZones().GetLastMoveSeq(), Move);
		TestEqual(TEXT("预算不变"), B.GetBudget().UsedCount, Budget.UsedCount);
		TestEqual(TEXT("拒绝零计次"), B.GetRegistry().FindInstance(Id)->UsedThisTurn, 0);
		TestEqual(TEXT("对局正常"), B.GetOutcome(), EHKBattleOutcome::InProgress);
		for (auto Stream : {EHeroKillRngStream::Skill, EHeroKillRngStream::Shuffle, EHeroKillRngStream::AI})
		{
			TestEqual(TEXT("拒绝不抽样"), B.GetRng().GetStreamConsumedDraws(Stream), Rng.GetStreamConsumedDraws(Stream));
		}
		if (!TestTrue(TEXT("重提本人费用"), B.SubmitDecision(HKLoadoutParity::Reply(B, true, {Hand[0]}), Err))) return false;
		TestTrue(TEXT("费用已弃"), B.GetZones().GetDiscardPile().Contains(Hand[0]));
		if (Mode == 2)
		{
			if (!TestEqual(TEXT("延后选人"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::LoadoutEffectTargetSelect)) return false;
			TestEqual(TEXT("选人前未摸牌"), B.GetZones().GetDrawPile(), Draw);
			TestTrue(TEXT("延后候选包含席1"), B.GetOpenRequest().Options.ContainsByPredicate([](const auto& O){return O.OptionKey == TEXT("Seat:1");}));
			auto Pick = HKLoadoutParity::Reply(B, true);
			Pick.ChosenTargetSeat = Recipient;
			TestTrue(TEXT("选择受伤者"), B.SubmitDecision(Pick, Err));
		}
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			const int32 Expected = 2 - (Seat == Owner) + (Seat == Recipient);
			TestEqual(TEXT("各席手牌增减"), B.GetZones().GetHandCards(Seat).Num(), Expected);
		}
		TestTrue(TEXT("指定席取得牌顶"), B.GetZones().GetHandCards(Recipient).Contains(Draw[0]));
		TestEqual(TEXT("计次一次"), B.GetRegistry().FindInstance(Id)->UsedThisTurn, 1);
		TestTrue(TEXT("杀收尾"), B.GetZones().GetDiscardPile().Contains(1));
		TestTrue(TEXT("清栈守恒"), !B.HasOpenRequest() && B.GetFrameStackDepth() == 0 && B.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R3RescueRolesTest, "HeroKill.S20.PostDamage.RescuePreservesSourceAndTargetRoles", HeroKillS20R3Tests::Flags)
bool FHeroKillS20R3RescueRolesTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS20R3Tests::MakeConfig(2033ULL, 3, 1);
	FHKFlowListenerSpec L;
	L.Registration.Category = EHKSourceCategory::Innate; L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_R3_SRC");
	L.Registration.HandlerId = TEXT("EFF_DRAW_CARDS"); L.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
	L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.ListenMoment = EHKAtomicMoment::H08;
	L.Registration.bMandatory = true; L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 1;
	Cfg.Listeners.Add(L);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("致命伤先濒死"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("救援前未提前摸牌"), K.GetZones().GetHandCards(0).Num(), Hand0Before);
	FHKFlowDecisionSubmission Rescue = HKLoadoutParity::Reply(K, true);
	// 轮到有药的席位自救/友救
	while (K.HasOpenRequest())
	{
		const int32 RSeat = K.GetOpenRequest().ResponderSeat;
		int32 Peach = FHeroKillEntityCard::InvalidEntityCardId;
		for (int32 CId : K.GetZones().GetHandCards(RSeat))
		{
			if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
			{
				if (C->CardId == TEXT("CARD_PEACH")) { Peach = CId; break; }
			}
		}
		if (Peach != FHeroKillEntityCard::InvalidEntityCardId)
		{
			FHKFlowDecisionSubmission Sub = HKLoadoutParity::Reply(K, true); Sub.ChosenEntityCardId = Peach;
			TestTrue(TEXT("吃药救回"), K.SubmitDecision(Sub, Err));
		}
		else
		{
			TestTrue(TEXT("无药放弃"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
	}
	TestEqual(TEXT("救回后保留原来源角色并摸 1"), K.GetZones().GetHandCards(0).Num(), Hand0Before + 1);

	const auto Src = HeroKillS20R3Tests::DrawSkill(TEXT("SK_RESCUE_SRC"), TEXT("AfterDealDamage"), TEXT("Self"));
	const auto Wrong = HeroKillS20R3Tests::DrawSkill(TEXT("SK_RESCUE_WRONG"), TEXT("AfterDealDamage"), TEXT("Self"));
	auto Req = HeroKillS21TestInternal::MakeBaseRequest(2032, 2032, {Src.SkillId}, {Wrong.SkillId},
		{{Src.SkillId, Src}, {Wrong.SkillId, Wrong}});
	Req.Seat1Hero.InitialHp = 1;
	FHKBattleFlowKernel B;
	if (!TestTrue(TEXT("救援开局"), HeroKillS20R3Tests::Start(B, Req, Err, true))) return false;
	if (!TestTrue(TEXT("正式杀后放弃防御"), HeroKillS20R3Tests::BeginStrike(B, Err)
		&& B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err))) return false;
	if (!TestEqual(TEXT("濒死求药"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue)) return false;
	TestEqual(TEXT("同阵营自救"), B.GetOpenRequest().ResponderSeat, 1);
	TestEqual(TEXT("救援前攻击者未摸牌"), B.GetZones().GetHandCards(0).Num(), 2);
	auto RescueSelf = HKLoadoutParity::Reply(B, true);
	RescueSelf.ChosenEntityCardId = 2;
	if (!TestTrue(TEXT("濒死者交桃"), B.SubmitDecision(RescueSelf, Err))) return false;
	if (!TestTrue(TEXT("救回后询问来源"), HKLoadoutParity::IsSkillAsk(B))) return false;
	TestEqual(TEXT("攻击者确认"), B.GetOpenRequest().ResponderSeat, 0);
	TestEqual(TEXT("原技能"), B.GetOpenRequest().PromptKey, Src.SkillId);
	TestTrue(TEXT("自用摸牌"), B.SubmitDecision(HKLoadoutParity::Reply(B, true), Err));
	TestEqual(TEXT("来源摸一"), B.GetZones().GetHandCards(0).Num(), 3);
	TestEqual(TEXT("救回一血"), B.FindPlayer(1)->CurrentHp, 1);
	TestEqual(TEXT("仅一次伤后"), B.CountFactsByMoment(EHKAtomicMoment::H08), 1);
	TestTrue(TEXT("桃和杀入弃堆"), B.GetZones().GetDiscardPile().Contains(1) && B.GetZones().GetDiscardPile().Contains(2));
	TestTrue(TEXT("清栈守恒"), !B.HasOpenRequest() && B.GetFrameStackDepth() == 0 && B.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R3ThreeRolesDistinctTest, "HeroKill.S20.PostDamage.SourceTargetAndEffectTargetAreDistinct", HeroKillS20R3Tests::Flags)
bool FHeroKillS20R3ThreeRolesDistinctTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS20R3Tests::MakeConfig(2034ULL, 3);
	// 席 2 监听 H10 旁观，效果作用自身摸 1，绝不篡改原事实来源(席0)与受击(席1)
	FHKFlowListenerSpec L;
	L.Registration.Category = EHKSourceCategory::Innate; L.Registration.OwnerSeat = 2; L.Registration.SkillId = TEXT("SK_R3_BYS");
	L.Registration.HandlerId = TEXT("EFF_DRAW_CARDS"); L.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.ListenMoment = EHKAtomicMoment::H10;
	L.Registration.bMandatory = true; L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 1;
	Cfg.Listeners.Add(L);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 Hand2 = K.GetZones().GetHandCards(2).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("触发旁观三分离"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("席 2 自身摸 1"), K.GetZones().GetHandCards(2).Num(), Hand2 + 1);

	const auto Src = HeroKillS20R3Tests::DrawSkill(TEXT("SK_DEAL"), TEXT("AfterDealDamage"), TEXT("Self"), false);
	const auto Wrong = HeroKillS20R3Tests::DrawSkill(TEXT("SK_WRONG"), TEXT("AfterDealDamage"), TEXT("Self"));
	const auto Take = HeroKillS20R3Tests::DrawSkill(TEXT("SK_TAKE"), TEXT("AfterTakeDamage"), TEXT("Self"));
	auto Req = HeroKillS21TestInternal::MakeBaseRequest(2031, 2031, {Src.SkillId}, {Wrong.SkillId, Take.SkillId},
		{{Src.SkillId, Src}, {Wrong.SkillId, Wrong}, {Take.SkillId, Take}});
	FHKBattleFlowKernel B;
	if (!TestTrue(TEXT("伤后角色开局"), HeroKillS20R3Tests::Start(B, Req, Err))) return false;
	if (!TestTrue(TEXT("正式杀后放弃防御"), HeroKillS20R3Tests::BeginStrike(B, Err)
		&& B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err))) return false;
	TestEqual(TEXT("受伤者扣一血"), B.FindPlayer(1)->CurrentHp, 3);
	TestEqual(TEXT("伤害来源自动摸牌"), B.GetZones().GetHandCards(0).Num(), 3);
	TestEqual(TEXT("伤后只派发一次"), B.CountFactsByMoment(EHKAtomicMoment::H08), 1);
	if (!TestTrue(TEXT("受伤者确认"), HKLoadoutParity::IsSkillAsk(B))) return false;
	TestEqual(TEXT("受伤席"), B.GetOpenRequest().ResponderSeat, 1);
	TestEqual(TEXT("只问受伤技能"), B.GetOpenRequest().PromptKey, Take.SkillId);
	const auto* Unmatched = HKLoadoutParity::FindSource(B, 1, Wrong.SkillId);
	if (!TestNotNull(TEXT("不匹配来源仍在"), Unmatched)) return false;
	TestEqual(TEXT("未匹配零计次"), Unmatched->UsedThisTurn, 0);
	TestTrue(TEXT("受伤者确认自用"), B.SubmitDecision(HKLoadoutParity::Reply(B, true), Err));
	TestEqual(TEXT("受伤者摸一"), B.GetZones().GetHandCards(1).Num(), 3);
	TestTrue(TEXT("杀收尾"), B.GetZones().GetDiscardPile().Contains(1));
	TestTrue(TEXT("清栈守恒"), !B.HasOpenRequest() && B.GetFrameStackDepth() == 0 && B.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R3UnsupportedIsolatedTest, "HeroKill.S20.PostDamage.UnsupportedAndDisabledListenersAreIsolated", HeroKillS20R3Tests::Flags)
bool FHeroKillS20R3UnsupportedIsolatedTest::RunTest(const FString& Parameters)
{
	// 1. 未支持动作写前拒绝
	{
		FHKBattleFlowStartConfig BadCfg = HeroKillS20R3Tests::MakeConfig(2035ULL, 2);
		FHKFlowListenerSpec Bad;
		Bad.Registration.Category = EHKSourceCategory::Innate; Bad.Registration.OwnerSeat = 0; Bad.Registration.SkillId = TEXT("SK_BAD");
		Bad.Registration.HandlerId = TEXT("EFF_NONE"); Bad.Registration.ListenMoment = EHKAtomicMoment::H08;
		Bad.Action = EHKFlowListenerAction::None;
		BadCfg.Listeners.Add(Bad);
		FHKBattleFlowKernel BadK; FString Err;
		TestFalse(TEXT("未支持监听动作写前拒绝"), BadK.TryStart(BadCfg, Err));
	}
	// 2. 真实出杀后：被禁用监听跳过，但同窗合格来源仍正常摸牌且攻击树完整收尾
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS20R3Tests::MakeConfig(2036ULL, 2);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		FHKFlowListenerSpec DisL;
		DisL.Registration.Category = EHKSourceCategory::Innate; DisL.Registration.OwnerSeat = 0; DisL.Registration.SkillId = TEXT("SK_DIS");
		DisL.Registration.HandlerId = TEXT("EFF_DRAW_CARDS"); DisL.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
		DisL.Registration.EffectTargetRule = EHKEffectTargetRule::Self; DisL.Registration.ListenMoment = EHKAtomicMoment::H08;
		DisL.Registration.bMandatory = true; DisL.Action = EHKFlowListenerAction::DrawCards; DisL.IntParam = 2;
		FHKFlowListenerSpec OkL = DisL;
		OkL.Registration.SkillId = TEXT("SK_OK"); OkL.IntParam = 1;
		Cfg.Listeners = { DisL, OkL };

		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		uint64 DisInstId = 0ULL;
		for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == TEXT("SK_DIS")) { DisInstId = Inst.SourceInstanceId; break; }
		}
		TestTrue(TEXT("封锁 SK_DIS 监听"), DisInstId != 0ULL && K.TryDisableSourceByToken(DisInstId, TEXT("S20R3_SILENCE"), Err));
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("实杀命中触发伤后窗"), K.TryBeginStrike(In, Ev, Err));
		TestFalse(TEXT("攻击树干净收尾"), K.HasOpenRequest());
		TestEqual(TEXT("仅合格 SK_OK 摸 1（用 1 杀 + 摸 1 = 手牌不变）"), K.GetZones().GetHandCards(0).Num(), HandBefore);
		TestEqual(TEXT("目标扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
		// 验证启用/禁用态隔离与计次日志
		const FHKSourceInstance* DisInst = K.GetRegistry().FindInstance(DisInstId);
		TestTrue(TEXT("被禁用来源 SK_DIS 零计次"), DisInst && DisInst->UsedThisTurn == 0);
		TestTrue(TEXT("移除禁用令牌恢复 SK_DIS"), K.TryEnableSourceByToken(DisInstId, TEXT("S20R3_SILENCE"), Err));
		FHKDamageInput Dmg2; Dmg2.SourceSeat = 0; Dmg2.TargetSeat = 1; Dmg2.BaseAmount = 1; Dmg2.Category = EHKDamageCategory::Strike;
		const int32 HandBeforeEnable = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("恢复启用后再次造成伤害"), K.TryBeginDamage(Dmg2, Ev, Err));
		TestEqual(TEXT("恢复启用后 SK_DIS(摸2)+SK_OK(摸1) 共同生效"), K.GetZones().GetHandCards(0).Num(), HandBeforeEnable + 3);
		TestTrue(TEXT("恢复后 SK_DIS 计次递增"), K.GetRegistry().FindInstance(DisInstId)->UsedThisTurn == 1);
	}
	for (bool bDisabled : {true, false})
	{
		const auto Bad = HKLoadoutParity::MakeSkill(TEXT("SKILL_S20_R3_MOD_DMG"),
			EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("AfterDealDamage"), TEXT("Other"), 10000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), 1));
		const auto Valid = HKLoadoutParity::MakeSkill(TEXT("SKILL_S20_R3_VALID_DRAW"),
			EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterDealDamage"), TEXT("Other"), 10000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		const auto Req = HeroKillS21TestInternal::MakeBaseRequest(bDisabled ? 2033 : 2034, bDisabled ? 2033 : 2034,
			{Bad.SkillId, Valid.SkillId}, {}, {{Bad.SkillId, Bad}, {Valid.SkillId, Valid}});
		auto Config = HKLoadoutParity::MakeConfig(Req, true);
		Config.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Config.Deck.bShuffle = false;
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("伤后监听装配"), B.TryStart(Config, Error))) return false;
		const auto* Inst = HKLoadoutParity::FindSource(B, 0, Bad.SkillId);
		if (!TestNotNull(TEXT("不可执行来源"), Inst)) return false;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.TargetSeats = {1};
		const int32 Card = B.GetZones().GetHandCards(0)[0];
		Strike.BackingCardIds = {Card};
		uint64 Ev = 0;
		if (!TestTrue(TEXT("出杀等待防御"), B.TryBeginStrike(Strike, Ev, Error) && B.HasOpenRequest())) return false;
		if (bDisabled) TestTrue(TEXT("防御期间禁用"), B.TryDisableSourceByToken(Inst->SourceInstanceId, TEXT("Lock"), Error));
		const int32 Before = B.GetZones().GetHandCards(1).Num();
		if (!TestTrue(TEXT("放弃防御"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error))) return false;
		TestEqual(TEXT("合格来源仅给受伤者摸一张"), B.GetZones().GetHandCards(1).Num(), Before + 1);
		TestEqual(TEXT("隔离来源零计次"), Inst->UsedThisTurn, 0);
		TestTrue(TEXT("杀结清且对局继续"), !B.HasOpenRequest() && B.GetOutcome() == EHKBattleOutcome::InProgress
			&& B.GetZones().GetDiscardPile().Contains(Card));
		if (!bDisabled)
		{
			TestTrue(TEXT("启用态记录单条隔离"), B.GetExecutionLog().ContainsByPredicate([&](const FString& Log)
				{ return Log.Contains(TEXT("ListenerSkipped")) && Log.Contains(Bad.SkillId); }));
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
