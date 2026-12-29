// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B Review R6 统一锦囊结算与记录守卫（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR6UnifiedTrickSettlementTest, "HeroKill.S28B.ReviewR6.UnifiedTrickSettlementAndRecord",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHeroKillS28BR6UnifiedTrickSettlementTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg;
	Cfg.BattleId = 2892ULL; Cfg.BattleSeed = 2892ULL; Cfg.FirstActiveSeat = 0;
	Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
	Cfg.Deck.DeckId = TEXT("DECK_S28B_R6"); Cfg.Deck.Name = TEXT("S28B R6 牌表"); Cfg.Deck.Version = TEXT("1.0");
	Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
	const TCHAR* Ids[] = { TEXT("CARD_PEACH_GARDEN"), TEXT("CARD_NULLIFY"), TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_OTHER") };
	for (int32 i = 0; i < 8; ++i)
	{
		FHeroKillDeckEntry E; E.CardId = Ids[i % UE_ARRAY_COUNT(Ids)];
		E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
		Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
	}
	for (int32 s = 0; s < 2; ++s)
	{
		FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 3; Cfg.Seats.Add(Seat);
	}
	FHKFlowListenerSpec Miaoji;
	Miaoji.Registration.OwnerSeat = 0;
	Miaoji.Registration.SkillId = TEXT("SK_MIAOJI");
	Miaoji.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	Miaoji.Registration.ListenMoment = EHKAtomicMoment::C03;
	Miaoji.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	Miaoji.Registration.bMandatory = true;
	Miaoji.Action = EHKFlowListenerAction::DrawOnTrickUse;
	Miaoji.IntParam = 1;
	Cfg.Listeners.Add(Miaoji);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKTrickActionInput Pg; Pg.ActorSeat = 0; Pg.Kind = EHKTrickKind::PeachGarden; Pg.EffectiveCardId = TEXT("CARD_PEACH_GARDEN");
	Pg.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Pg.TargetSeats = { 0, 1 }; Pg.Amount = 1;
	uint64 Ev1 = 0ULL;
	TestTrue(TEXT("休养生息按统一锦囊帧逐目标回血"), K.TryBeginTrick(Pg, Ev1, Err));
	TestEqual(TEXT("休养使用后妙计先摸一张"), K.GetZones().GetHandCards(0).Num(), 2);
	TestTrue(TEXT("结清无懈"), HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("席0回满至4"), K.FindPlayer(0)->CurrentHp, 4);
	TestEqual(TEXT("席1回满至4"), K.FindPlayer(1)->CurrentHp, 4);
	TestTrue(TEXT("记录恢复时刻 H15"), K.CountFactsByMoment(EHKAtomicMoment::H15) >= 2);
	TestTrue(TEXT("统一锦囊结算记录落日志且底牌归入弃牌堆"), K.GetExecutionLog().Num() > 0 && K.GetZones().GetDiscardPile().Contains(Pg.BackingCardIds[0]));

	// 2. 紧接发动妙计（无中生有），验证独立事件编号与无懈独立响应，不覆盖前一条锦囊记录
	const int32 LogCountAfterPg = K.GetExecutionLog().Num();
	int32 DrawTrickId = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : K.GetZones().GetHandCards(0))
	{
		if (K.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_DEMO_DRAW_TWO")) { DrawTrickId = CId; break; }
	}
	if (!TestTrue(TEXT("下一张锦囊必须在手"), DrawTrickId != FHeroKillEntityCard::InvalidEntityCardId)) return false;
	{
		FHKTrickActionInput Dr; Dr.ActorSeat = 0; Dr.Kind = EHKTrickKind::NormalDraw; Dr.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		Dr.BackingCardIds = { DrawTrickId }; Dr.TargetSeats = { 0 }; Dr.Amount = 2;
		uint64 Ev2 = 0ULL;
		TestTrue(TEXT("发起妙计产生独立事件编号"), K.TryBeginTrick(Dr, Ev2, Err) && Ev2 > Ev1);
		TestEqual(TEXT("妙计先于无懈结算"), K.GetZones().GetHandCards(0).Num(), 2);
		TestTrue(TEXT("结清无懈"), HKLoadoutParity::DeclineAll(K, Err));
		TestEqual(TEXT("妙计一张和本体两张"), K.GetZones().GetHandCards(0).Num(), 4);
		TestTrue(TEXT("妙计底牌落弃牌堆且前序日志未被覆盖"),
			K.GetZones().GetDiscardPile().Contains(DrawTrickId) && K.GetExecutionLog().Num() >= LogCountAfterPg);
	}
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));

	for (bool bConverted : {false, true})
	for (bool bCancel : {false, true})
	{
		auto DrawCfg = Cfg;
		DrawCfg.Deck.bAllowDiscardRecycle = false;
		const auto Filler = DrawCfg.Deck.Entries[3];
		for (int32 i = 0; i < 4; ++i)
		{
			DrawCfg.Deck.Entries.Add(Filler);
			++DrawCfg.Deck.ExpectedTotalCount;
		}
		DrawCfg.Deck.Entries[0].CardId = bConverted ? TEXT("CARD_OTHER") : TEXT("CARD_DEMO_DRAW_TWO");
		DrawCfg.Deck.Entries[2].CardId = TEXT("CARD_OTHER");
		FHKSourceRegistrationSpec Copy;
		Copy.OwnerSeat = 0;
		Copy.SkillId = TEXT("SK_DRAW_COPY");
		Copy.HandlerId = TEXT("AUTH_COPY");
		Copy.Channel = EHKSourceChannel::Active;
		Copy.bAllowVirtualConvert = true;
		Copy.AllowedAuthRoles = {EHKCardRole::Trick};
		Copy.AllowedEffectiveCardIds = {TEXT("CARD_DEMO_DRAW_TWO")};
		Copy.AllowedAuthPurposes = {EHKSourceAuthPurpose::ImitateTrick};
		DrawCfg.AuthSources.Add(Copy);
		if (bConverted)
		{
			Copy.SkillId = TEXT("SK_DRAW_CONVERT");
			Copy.AllowedAuthPurposes = {EHKSourceAuthPurpose::TrickUse};
			DrawCfg.AuthSources.Add(Copy);
		}
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("摸牌仿用开局"), B.TryStart(DrawCfg, Err))) return false;
		const auto Hand = B.GetZones().GetHandCards(0);
		FHKTrickActionInput In;
		In.ActorSeat = 0;
		In.Kind = EHKTrickKind::NormalDraw;
		In.Amount = 2;
		In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		In.TargetSeats = {0};
		In.BackingCardIds = {Hand[0]};
		auto SetSource = [&](const TCHAR* Key)
		{
			const auto* Source = B.GetRegistry().GetAllInstances().FindByPredicate([&](const auto& Item){ return Item.Spec.SkillId == Key; });
			if (!Source) return false;
			In.SourceKey = Source->Spec.SkillId;
			In.SourceInstanceId = Source->SourceInstanceId;
			In.SourceGeneration = Source->SourceGeneration;
			return true;
		};
		const auto Original = In;
		if (!SetSource(TEXT("SK_DRAW_COPY"))) return false;
		In.BackingCardIds = {Hand[1]};
		const auto InitialSeq = B.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("无主动记录拒绝仿用"), B.TryBeginTrick(In, Ev1, Err));
		TestEqual(TEXT("无记录不付牌"), B.GetZones().GetLastMoveSeq(), InitialSeq);
		In = Original;
		if (bConverted && !SetSource(TEXT("SK_DRAW_CONVERT"))) return false;
		if (!TestTrue(TEXT("主动摸牌锦囊"), B.TryBeginTrick(In, Ev1, Err))) { AddError(Err); return false; }
		TestEqual(TEXT("转化不触发妙计"), B.GetZones().GetHandCards(0).Num(), bConverted ? 1 : 2);
		if (bCancel)
		{
			if (B.GetOpenRequest().ResponderSeat == 0) TestTrue(TEXT("首席放弃"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
			auto Reply = HKLoadoutParity::Reply(B, true);
			Reply.ChosenEntityCardId = B.GetZones().GetHandCards(1)[0];
			TestTrue(TEXT("无懈抵消摸牌"), B.SubmitDecision(Reply, Err));
			TestTrue(TEXT("响应底牌离手"), !B.GetZones().GetHandCards(1).Contains(Reply.ChosenEntityCardId));
		}
		TestTrue(TEXT("前牌结清"), HKLoadoutParity::DeclineAll(B, Err));
		if (!SetSource(TEXT("SK_DRAW_COPY"))) return false;
		In.BackingCardIds = {Hand[1]};
		const int32 Before = B.GetZones().GetHandCards(0).Num();
		TestEqual(TEXT("本体与妙计分别入账"), Before, 1 + (bConverted ? 0 : 1) + (bCancel ? 0 : 2));
		uint64 CopyEvent = 0;
		auto WrongTarget = In;
		WrongTarget.TargetSeats = {1};
		const auto Seq = B.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("自用仿用不能改指他人"), B.TryBeginTrick(WrongTarget, CopyEvent, Err));
		TestEqual(TEXT("错目标不付款"), B.GetZones().GetLastMoveSeq(), Seq);
		if (!TestTrue(TEXT("仿用本人最近主动摸牌"), B.TryBeginTrick(In, CopyEvent, Err))) { AddError(Err); return false; }
		TestTrue(TEXT("独立事件"), CopyEvent != Ev1);
		TestEqual(TEXT("妙计抵消费用"), B.GetZones().GetHandCards(0).Num(), Before);
		const auto Pile = B.GetZones().GetDrawPile();
		if (!TestTrue(TEXT("仿用前牌堆足量"), Pile.Num() >= 2)) return false;
		TestTrue(TEXT("放行仿用"), HKLoadoutParity::DeclineAll(B, Err));
		TestTrue(TEXT("两张牌顶实体入手"), B.GetZones().GetHandCards(0).Contains(Pile[0])
			&& B.GetZones().GetHandCards(0).Contains(Pile[1]));
		TestEqual(TEXT("仿用摸两张"), B.GetZones().GetHandCards(0).Num(), Before + 2);
		TestEqual(TEXT("仅一次仿用"), B.CountFactsByMoment(EHKAtomicMoment::C08), 1);
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Err));
	}
	for (bool bConvert : {false, true})
	{
		auto Group = Cfg;
		Group.Deck.Entries[0].CardId = bConvert ? TEXT("CARD_OTHER") : TEXT("CARD_SAVAGE");
		Group.Deck.Entries[1].CardId = TEXT("CARD_NULLIFY");
		Group.Deck.Entries[2].CardId = TEXT("CARD_OTHER");
		Group.Deck.Entries[3].CardId = TEXT("CARD_OTHER");
		FHKSourceRegistrationSpec Source;
		Source.OwnerSeat = 0;
		Source.SkillId = TEXT("SK_COPY");
		Source.HandlerId = TEXT("AUTH_COPY");
		Source.Channel = EHKSourceChannel::Active;
		Source.bAllowVirtualConvert = true;
		Source.AllowedAuthRoles = {EHKCardRole::Trick};
		Source.AllowedEffectiveCardIds = {TEXT("CARD_SAVAGE")};
		Source.AllowedAuthPurposes = {EHKSourceAuthPurpose::ImitateTrick};
		Group.AuthSources.Add(Source);
		if (bConvert)
		{
			Source.SkillId = TEXT("SK_CONVERT");
			Source.AllowedAuthPurposes = {EHKSourceAuthPurpose::TrickUse};
			Group.AuthSources.Add(Source);
		}
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("群攻与仿用"), B.TryStart(Group, Err))) return false;
		const auto Hand = B.GetZones().GetHandCards(0);
		FHKTrickActionInput In;
		In.ActorSeat = 0;
		In.Kind = EHKTrickKind::GroupSavage;
		In.EffectiveCardId = TEXT("CARD_SAVAGE");
		In.TargetSeats = {1};
		auto SetSource = [&](const TCHAR* Id)
		{
			const auto* Inst = B.GetRegistry().GetAllInstances().FindByPredicate([&](const auto& Entry)
			{
				return Entry.bActive && Entry.Spec.SkillId == Id;
			});
			if (!TestNotNull(TEXT("来源必须已注册"), Inst)) return false;
			In.SourceKey = Inst->Spec.SkillId;
			In.SourceInstanceId = Inst->SourceInstanceId;
			In.SourceGeneration = Inst->SourceGeneration;
			return true;
		};
		if (!SetSource(TEXT("SK_COPY"))) return false;
		In.BackingCardIds = {Hand[1]};
		TestFalse(TEXT("无前牌拒绝仿用"), B.TryBeginTrick(In, Ev1, Err));
		if (bConvert) { if (!SetSource(TEXT("SK_CONVERT"))) return false; }
		else { In.SourceKey.Reset(); In.SourceInstanceId = 0; In.SourceGeneration = 0; }
		In.BackingCardIds = {Hand[0]};
		if (!TestTrue(TEXT("发起原生或转化群攻"), B.TryBeginTrick(In, Ev1, Err))) return false;
		TestEqual(TEXT("只有原生触发妙计"), B.GetZones().GetHandCards(0).Num(), bConvert ? 1 : 2);
		if (B.GetOpenRequest().ResponderSeat == 0) TestTrue(TEXT("首席放弃"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
		if (!TestEqual(TEXT("无懈应答席"), B.GetOpenRequest().ResponderSeat, 1)) return false;
		auto Nullify = HKLoadoutParity::Reply(B, true);
		Nullify.ChosenEntityCardId = B.GetZones().GetHandCards(1)[0];
		if (!TestTrue(TEXT("实际无懈"), B.SubmitDecision(Nullify, Err))) { AddError(Err); return false; }
		TestTrue(TEXT("反制链收尾"), HKLoadoutParity::DeclineAll(B, Err));
		TestEqual(TEXT("实际反制一次"), B.CountFactsByMoment(EHKAtomicMoment::N03), 1);
		TestEqual(TEXT("抵消未伤"), B.FindPlayer(1)->CurrentHp, 3);
		TestTrue(TEXT("无懈落弃堆"), B.GetZones().GetDiscardPile().Contains(Nullify.ChosenEntityCardId));
		if (!SetSource(TEXT("SK_COPY"))) return false;
		In.BackingCardIds = {Hand[1]};
		const int32 Before = B.GetZones().GetHandCards(0).Num();
		uint64 Ev2 = 0;
		if (!TestTrue(TEXT("仿用已结清的群攻"), B.TryBeginTrick(In, Ev2, Err))) return false;
		TestEqual(TEXT("仿用支付一张再触发妙计一张"), B.GetZones().GetHandCards(0).Num(), Before);
		TestTrue(TEXT("仿用放行"), HKLoadoutParity::DeclineAll(B, Err));
		TestEqual(TEXT("转化记录"), B.CountFactsByMoment(EHKAtomicMoment::C07), bConvert ? 1 : 0);
		TestEqual(TEXT("仿用记录"), B.CountFactsByMoment(EHKAtomicMoment::C08), 1);
		TestEqual(TEXT("仿用实际伤害"), B.FindPlayer(1)->CurrentHp, 2);
		TestTrue(TEXT("牌区守恒"), B.GetZones().VerifyConservation(Err));
	}

	// 反例 1 + 2B：回合外响应席原生无懈触发响应者妙计（不覆盖行动席主动记录）+ 仿用被无懈抵消保留妙计、不退费、不退限次。
	{
		auto R6Cfg = Cfg;
		R6Cfg.BattleId = 28929ULL;
		R6Cfg.OpeningCardsPerSeat = 2;
		R6Cfg.Deck.Entries.Reset(); R6Cfg.Deck.ExpectedTotalCount = 0;
		const TCHAR* R6Ids[] = { TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_NULLIFY"), TEXT("CARD_OTHER"), TEXT("CARD_NULLIFY"),
			TEXT("CARD_OTHER"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER") };
		for (int32 i = 0; i < UE_ARRAY_COUNT(R6Ids); ++i)
		{
			FHeroKillDeckEntry E; E.CardId = R6Ids[i]; E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
			R6Cfg.Deck.Entries.Add(E); ++R6Cfg.Deck.ExpectedTotalCount;
		}
		// 给响应席 1 也装妙计
		FHKFlowListenerSpec RespMj = Miaoji;
		RespMj.Registration.OwnerSeat = 1; RespMj.Registration.SkillId = TEXT("SK_MIAOJI_RESP1");
		R6Cfg.Listeners.Add(RespMj);
		FHKSourceRegistrationSpec Imit;
		Imit.OwnerSeat = 0; Imit.SkillId = TEXT("SK_R6_IMIT_1"); Imit.HandlerId = TEXT("AUTH_COPY");
		Imit.Channel = EHKSourceChannel::Active; Imit.bAllowVirtualConvert = true; Imit.LimitPerTurn = 1;
		Imit.AllowedAuthRoles = { EHKCardRole::Trick }; Imit.AllowedEffectiveCardIds = { TEXT("CARD_DEMO_DRAW_TWO") };
		Imit.AllowedAuthPurposes = { EHKSourceAuthPurpose::ImitateTrick };
		R6Cfg.AuthSources.Add(Imit);
		FHKBattleFlowKernel R6;
		if (!TestTrue(TEXT("响应无懈妙计局开局"), R6.TryStart(R6Cfg, Err))) return false;
		const auto H0 = R6.GetZones().GetHandCards(0);
		const auto H1 = R6.GetZones().GetHandCards(1);
		FHKTrickActionInput Dr; Dr.ActorSeat = 0; Dr.Kind = EHKTrickKind::NormalDraw; Dr.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		Dr.BackingCardIds = { H0[0] }; Dr.TargetSeats = { 0 }; Dr.Amount = 2;
		TestTrue(TEXT("打出原生无中生有"), R6.TryBeginTrick(Dr, Ev1, Err));
		if (R6.GetOpenRequest().ResponderSeat == 0) TestTrue(TEXT("席0让过"), R6.SubmitDecision(HKLoadoutParity::Reply(R6, false), Err));
		const int32 Resp1Before = R6.GetZones().GetHandCards(1).Num();
		auto Null1 = HKLoadoutParity::Reply(R6, true); Null1.ChosenEntityCardId = H1[0];
		TestTrue(TEXT("席1原生无懈触发席1妙计"), R6.SubmitDecision(Null1, Err) && HKLoadoutParity::DeclineAll(R6, Err));
		TestEqual(TEXT("响应者付1无懈+妙计补1持平"), R6.GetZones().GetHandCards(1).Num(), Resp1Before);
		// 行动席 0 仍可仿用 CARD_DEMO_DRAW_TWO（证明无懈未覆盖 0 主动记录），再被席 1 第二张无懈抵消。
		uint64 IId = 0ULL; uint32 IGen = 0U;
		for (const auto& I : R6.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == TEXT("SK_R6_IMIT_1")) { IId = I.SourceInstanceId; IGen = I.SourceGeneration; break; } }
		auto Im = Dr; Im.BackingCardIds = { H0[1] }; Im.SourceKey = Imit.SkillId; Im.SourceInstanceId = IId; Im.SourceGeneration = IGen;
		const int32 ActorBeforeIm = R6.GetZones().GetHandCards(0).Num();
		uint64 EvIm = 0ULL;
		TestTrue(TEXT("无懈未覆盖主动记录，仿用发起并触发妙计"), R6.TryBeginTrick(Im, EvIm, Err));
		if (R6.GetOpenRequest().ResponderSeat == 0) TestTrue(TEXT("席0让过仿用无懈"), R6.SubmitDecision(HKLoadoutParity::Reply(R6, false), Err));
		auto Null2 = HKLoadoutParity::Reply(R6, true); Null2.ChosenEntityCardId = H1[1];
		TestTrue(TEXT("席1抵消仿用锦囊"), R6.SubmitDecision(Null2, Err) && HKLoadoutParity::DeclineAll(R6, Err));
		TestEqual(TEXT("仿用被抵消后保留妙计1张不含本体"), R6.GetZones().GetHandCards(0).Num(), ActorBeforeIm);
		TestTrue(TEXT("仿用底牌落弃牌堆不退费"), R6.GetZones().GetDiscardPile().Contains(H0[1]));
		Im.BackingCardIds = { R6.GetZones().GetHandCards(0)[0] };
		TestFalse(TEXT("仿用被抵消后限次 1 不退还"), R6.TryBeginTrick(Im, EvIm, Err));
		TestTrue(TEXT("响应无懈妙计局守恒"), R6.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
