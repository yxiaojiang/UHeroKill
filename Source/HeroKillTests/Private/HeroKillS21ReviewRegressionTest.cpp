// 版权与工程归属：HeroKill
// 职责：Step 21 复审回归 5 项（保留 EFF_TRIGGER_TIMING 末项限制不放宽、救援后恢复嵌套伤害选择、三层嵌套按序恢复、转化摸牌无懈结算、被动与混用写前拒绝）等价切流至 FHKBattleFlowKernel + FHeroKillSkillCapabilityQuery。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、Skills/HeroKillSkillCapabilityQuery.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS21RevTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 Hp1 = 4)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S21R"); Cfg.Deck.Name = TEXT("S21 复审牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 16; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = (i % 3 == 0) ? TEXT("CARD_PEACH") : (i % 3 == 1 ? TEXT("CARD_NULLIFY") : TEXT("CARD_OTHER"));
			E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = (s == 1) ? Hp1 : 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21RejectNonterminalTimingTest, "HeroKill.S21.Chain.RejectNonterminalTimingBeforeDispatch", HeroKillS21RevTests::Flags)
bool FHeroKillS21RejectNonterminalTimingTest::RunTest(const FString& Parameters)
{
	// 严格保留 S21 EFF_TRIGGER_TIMING 必须位于效果序列末项的约束不放宽
	FHeroKillSkillDefinition BadDef;
	BadDef.SkillId = TEXT("SK_BAD_TERM");
	FHeroKillEffectSpec Trig; Trig.HandlerId = TEXT("EFF_TRIGGER_TIMING");
	FHeroKillEffectSpec Draw; Draw.HandlerId = TEXT("EFF_DRAW_CARDS");
	BadDef.Effects = { Trig, Draw };
	FString Err;
	TestFalse(TEXT("EFF_TRIGGER_TIMING 不在末项必须拒绝"), FHeroKillSkillCapabilityQuery::ValidateTriggerTimingTerminalConstraint(BadDef, Err));

	FHeroKillSkillDefinition GoodDef;
	GoodDef.SkillId = TEXT("SK_GOOD_TERM");
	GoodDef.Effects = { Draw, Trig };
	TestTrue(TEXT("EFF_TRIGGER_TIMING 位于末项放行"), FHeroKillSkillCapabilityQuery::ValidateTriggerTimingTerminalConstraint(GoodDef, Err));

	// 实局派发校验：非法调用零计次，合法主动技只执行一次且清栈无残留
	FHKBattleFlowStartConfig Cfg = HeroKillS21RevTests::MakeConfig(2111ULL);
	FHKActiveSkillSpec Act; Act.OwnerSeat = 0; Act.SkillId = TEXT("SK_GOOD_TERM"); Act.CostDiscardCount = 1; Act.DrawCount = 1; Act.LimitPerTurn = 1;
	Cfg.ActiveSkills.Add(Act);
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	TestFalse(TEXT("缺费非法调用零耗次拒绝"), K.TryActivateActiveSkill(0, TEXT("SK_GOOD_TERM"), {}, 0, Err));
	const int32 Cost0 = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("合法发动只执行一次"), K.TryActivateActiveSkill(0, TEXT("SK_GOOD_TERM"), { Cost0 }, 0, Err));
	TestFalse(TEXT("同回合二次发动超限拒绝"), K.TryActivateActiveSkill(0, TEXT("SK_GOOD_TERM"), { K.GetZones().GetHandCards(0)[0] }, 0, Err));
	TestFalse(TEXT("执行完毕栈清零无残留请求"), K.HasOpenRequest());
	TestEqual(TEXT("仅合法发动进入预检后窗口"), K.CountFactsByMoment(EHKAtomicMoment::S06), 1);
	TestEqual(TEXT("主动发动一次"), K.CountFactsByMoment(EHKAtomicMoment::S07), 1);
	TestEqual(TEXT("主动结清一次"), K.CountFactsByMoment(EHKAtomicMoment::S08), 1);
	const auto Child = HKLoadoutParity::MakeSkill(TEXT("SK_CHOICE"), EHeroKillSkillTriggerMode::OptionalTrigger,
		TEXT("OnPhaseStart"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	auto Parent = HKLoadoutParity::MakeSkill(TEXT("SK_PARENT"), EHeroKillSkillTriggerMode::MandatoryTrigger,
		TEXT("AfterDealDamage"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Trig.Params.Add(TEXT("ChildTiming"), FHeroKillEffectParamValue::MakeString(TEXT("OnPhaseStart")));
	Parent.Effects.Add(Trig);
	auto Early = Parent;
	Early.SkillId = TEXT("SK_EARLY");
	Early.Effects.Insert(Trig, 0);
	auto Twice = Parent;
	Twice.SkillId = TEXT("SK_TWICE");
	Twice.Effects.Add(Trig);
	const auto Req = HeroKillS21TestInternal::MakeBaseRequest(2112, 2112, {Early.SkillId, Twice.SkillId, Parent.SkillId, Child.SkillId}, {},
		{{Early.SkillId, Early}, {Twice.SkillId, Twice}, {Parent.SkillId, Parent}, {Child.SkillId, Child}});
	FHKBattleFlowKernel B;
	if (!TestTrue(TEXT("父子技能开局"), B.TryStart(HKLoadoutParity::MakeConfig(Req, true), Err))) { AddError(Err); return false; }
	const int32 Initial = B.GetZones().GetHandCards(0).Num();
	FHKDamageInput Damage;
	Damage.SourceSeat = 0;
	Damage.TargetSeat = 1;
	Damage.Category = EHKDamageCategory::Strike;
	uint64 Root = 0;
	if (!TestTrue(TEXT("伤后派发子时点"), B.TryBeginDamage(Damage, Root, Err))) return false;
	for (const auto& Id : {Early.SkillId, Twice.SkillId})
	{
		const auto* Inst = HKLoadoutParity::FindSource(B, 0, Id);
		TestTrue(TEXT("非法序列零计次"), Inst && Inst->UsedThisMatch == 0);
		TestTrue(TEXT("非法序列隔离日志"), B.GetExecutionLog().ContainsByPredicate([&](const auto& Line)
			{ return Line.Contains(Id) && Line.Contains(TEXT("EFF_TRIGGER_TIMING")); }));
	}
	TestEqual(TEXT("只有合法父技判定"), B.GetProbabilityRuntime().GetRecords().Num(), 1);
	TestEqual(TEXT("父技先摸一张"), B.GetZones().GetHandCards(0).Num(), Initial + 1);
	if (!TestEqual(TEXT("子技挂起"), B.GetOpenRequest().PromptKey, Child.SkillId)) return false;
	TestEqual(TEXT("子技能挂起时父技能尚未结清"), B.CountFactsByMoment(EHKAtomicMoment::S08), 0);
	const auto Confirm = HKLoadoutParity::Reply(B, true);
	TestTrue(TEXT("子技确认"), B.SubmitDecision(Confirm, Err));
	TestEqual(TEXT("父子技能各结清一次"), B.CountFactsByMoment(EHKAtomicMoment::S08), 2);
	TestFalse(TEXT("同号不能重入"), B.SubmitDecision(Confirm, Err));
	TestEqual(TEXT("子技只摸一次"), B.GetZones().GetHandCards(0).Num(), Initial + 2);
	TestTrue(TEXT("清栈"), !B.HasOpenRequest() && B.GetFrameStackDepth() == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21RescueResumeTest, "HeroKill.S21.Chain.RescueResumesDamageAfterNestedChoice", HeroKillS21RevTests::Flags)
bool FHeroKillS21RescueResumeTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS21RevTests::MakeConfig(2112ULL, 1);
	FHKFlowListenerSpec Post; Post.Registration.Category = EHKSourceCategory::Innate; Post.Registration.OwnerSeat = 0;
	Post.Registration.SkillId = TEXT("SK_S21_POST"); Post.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	Post.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource; Post.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Post.Registration.ListenMoment = EHKAtomicMoment::H08; Post.Registration.bMandatory = false; Post.bAskConfirm = true;
	Post.Action = EHKFlowListenerAction::DrawCards; Post.IntParam = 1;
	Cfg.Listeners.Add(Post);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	// 给席 1 塞一颗药
	const int32 Peach = K.GetZones().GetDrawPile()[0];
	TestTrue(TEXT("准备救命药"), K.TestOnly_MoveCardDirect(Peach, FHeroKillCardLocation::MakeHand(1), Err));
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("1 伤致濒死"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("先问救援"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
	int32 Seat1Peach = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : K.GetZones().GetHandCards(1))
	{
		if (K.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_PEACH")) { Seat1Peach = CId; break; }
	}
	FHKFlowDecisionSubmission Rescue = HKLoadoutParity::Reply(K, true); Rescue.ChosenEntityCardId = Seat1Peach;
	TestTrue(TEXT("自救成功"), K.SubmitDecision(Rescue, Err));
	TestEqual(TEXT("救回后恢复伤后可选窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	TestTrue(TEXT("确认伤后摸牌"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestFalse(TEXT("全链结清"), K.HasOpenRequest());
	TestEqual(TEXT("栈清空"), K.GetFrameStackDepth(), 0);
	TestEqual(TEXT("结清后保留最后根号供诊断"), K.GetBudget().ActiveRootEventId, Ev);
	TestEqual(TEXT("无剩余预留"), K.GetBudget().ReservedCount, 0);
	TestTrue(TEXT("后续继续"), K.TryEndPlay(0, Err));
	FHKBattleFlowKernel Decline;
	if (!TestTrue(TEXT("放弃局开局"), Decline.TryStart(Cfg, Err)
		&& Decline.TestOnly_MoveCardDirect(Peach, FHeroKillCardLocation::MakeHand(1), Err)
		&& Decline.TryBeginDamage(Dmg, Ev, Err))) return false;
	auto Save = HKLoadoutParity::Reply(Decline, true);
	Save.ChosenEntityCardId = Seat1Peach;
	if (!TestTrue(TEXT("救回并进入子窗"), Decline.SubmitDecision(Save, Err) && Decline.HasOpenRequest())) return false;
	const auto Hand = Decline.GetZones().GetHandCards(0);
	const auto Seq = Decline.GetOpenRequest().RequestSeq;
	auto Bad = HKLoadoutParity::Reply(Decline, true);
	Bad.ChosenSourceInstanceId = 999;
	TestFalse(TEXT("非法来源拒绝"), Decline.SubmitDecision(Bad, Err));
	TestEqual(TEXT("保持原号"), Decline.GetOpenRequest().RequestSeq, Seq);
	TestTrue(TEXT("合法放弃"), Decline.SubmitDecision(HKLoadoutParity::Reply(Decline, false), Err));
	TestEqual(TEXT("未摸牌"), Decline.GetZones().GetHandCards(0), Hand);
	TestTrue(TEXT("根结清"), !Decline.HasOpenRequest() && Decline.GetFrameStackDepth() == 0);

	// 补证：同一伤害根内濒死由第 5 张实体药救回，恢复后非法嵌套转化技能被零损隔离（带原因），同窗合法可选子技等待并放弃收尾
	{
		FHeroKillSkillDefinition BadNest = HKLoadoutParity::MakeSkill(TEXT("SK_BAD_NEST_CONV"), EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("AfterDealDamage"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_VIRTUAL_CARD_CONVERT")));
		BadNest.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
		BadNest.Priority = 20;
		FHeroKillSkillDefinition GoodPost = HKLoadoutParity::MakeSkill(TEXT("SK_GOOD_POST_DRAW"), EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("AfterDealDamage"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		GoodPost.Priority = 10;
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(21125ULL, 21125ULL, { BadNest.SkillId, GoodPost.SkillId }, {},
			{ { BadNest.SkillId, BadNest }, { GoodPost.SkillId, GoodPost } });
		FHKBattleFlowStartConfig IsoCfg = HKLoadoutParity::MakeConfig(Req, true);
		IsoCfg.Deck.Entries[4].CardId = TEXT("CARD_PEACH");
		IsoCfg.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_PEACH")).Heal = 1;
		FHKBattleFlowKernel Iso;
		if (!TestTrue(TEXT("同根濒死救援与非法嵌套转化局开局"), Iso.TryStart(IsoCfg, Err))) return false;
		TestTrue(TEXT("将第 5 张实体药放入席 1 手牌"), Iso.TestOnly_MoveCardDirect(5, FHeroKillCardLocation::MakeHand(1), Err));
		const uint64 RngBefore = HKLoadoutParity::SkillDraws(Iso);
		const int32 HandBefore = Iso.GetZones().GetHandCards(0).Num();
		FHKDamageInput Hit; Hit.SourceSeat = 0; Hit.TargetSeat = 1; Hit.BaseAmount = 4; Hit.Category = EHKDamageCategory::Strike;
		uint64 HitEv = 0ULL;
		TestTrue(TEXT("4 点伤害致席 1 濒死"), Iso.TryBeginDamage(Hit, HitEv, Err));
		TestEqual(TEXT("先进入濒死救援窗"), Iso.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		auto Rescue5 = HKLoadoutParity::Reply(Iso, true);
		Rescue5.ChosenEntityCardId = 5;
		TestTrue(TEXT("用第 5 张实体药救回并恢复同根伤后窗"), Iso.SubmitDecision(Rescue5, Err));
		TestEqual(TEXT("救回后停在合法子技确认窗"), Iso.GetOpenRequest().PromptKey, GoodPost.SkillId);
		TestEqual(TEXT("仍在同一伤害根内"), Iso.GetBudget().ActiveRootEventId, HitEv);
		TestTrue(TEXT("非法嵌套转化记录跳过原因含 EFF_VIRTUAL_CARD_CONVERT"), Iso.GetExecutionLog().ContainsByPredicate([&BadNest](const FString& Line)
		{
			return Line.Contains(BadNest.SkillId) && Line.Contains(TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		}));
		const auto* BadSrc = HKLoadoutParity::FindSource(Iso, 0, BadNest.SkillId);
		TestTrue(TEXT("非法嵌套转化零计次"), BadSrc && BadSrc->UsedThisMatch == 0);
		TestEqual(TEXT("非法嵌套转化零抽样"), HKLoadoutParity::SkillDraws(Iso), RngBefore);
		TestTrue(TEXT("合法子技放弃收尾"), Iso.SubmitDecision(HKLoadoutParity::Reply(Iso, false), Err));
		TestEqual(TEXT("放弃后手牌不变且无残留"), Iso.GetZones().GetHandCards(0).Num(), HandBefore);
		TestEqual(TEXT("预算预留归零"), Iso.GetBudget().ReservedCount, 0);
		TestTrue(TEXT("根预算关闭且可继续推进"), !Iso.HasOpenRequest() && Iso.GetFrameStackDepth() == 0 && Iso.TryEndPlay(0, Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21ThreeLevelsResumeTest, "HeroKill.S21.Chain.ThreeLevelsResumeInOrder", HeroKillS21RevTests::Flags)
bool FHeroKillS21ThreeLevelsResumeTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS21RevTests::MakeConfig(2113ULL);
	FHKFlowListenerSpec L1; L1.Registration.Category = EHKSourceCategory::Innate; L1.Registration.OwnerSeat = 0;
	L1.Registration.SkillId = TEXT("SK_LVL1"); L1.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	L1.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource; L1.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	L1.Registration.ListenMoment = EHKAtomicMoment::H08; L1.Registration.bMandatory = true; L1.Action = EHKFlowListenerAction::DrawCards; L1.IntParam = 1;
	FHKFlowListenerSpec L2 = L1; L2.Registration.SkillId = TEXT("SK_LVL2"); L2.Registration.ListenMoment = EHKAtomicMoment::D05;
	L2.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; L2.Registration.LimitPerTurn = 1; L2.Registration.bMandatory = false; L2.bAskConfirm = true;
	Cfg.Listeners = { L1, L2 };

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("三层嵌套触发挂起"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("内层 D05 挂起确认"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	TestEqual(TEXT("子技能标识"), K.GetOpenRequest().PromptKey, L2.Registration.SkillId);
	TestEqual(TEXT("共享预算"), K.GetBudget().ActiveRootEventId, Ev);
	TestTrue(TEXT("已分配嵌套帧"), K.GetBudget().UsedCount >= 3);
	TestEqual(TEXT("挂起时只摸第一张"), K.GetZones().GetHandCards(0).Num(), Hand0 + 1);
	TestTrue(TEXT("确认内层再摸 1"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("三层按序恢复共摸 2"), K.GetZones().GetHandCards(0).Num(), Hand0 + 2);
	TestFalse(TEXT("全栈结清"), K.HasOpenRequest());
	FHKBattleFlowKernel Decline;
	if (!TestTrue(TEXT("内层放弃对照"), Decline.TryStart(Cfg, Err) && Decline.TryBeginDamage(Dmg, Ev, Err))) return false;
	TestTrue(TEXT("放弃内层"), Decline.SubmitDecision(HKLoadoutParity::Reply(Decline, false), Err));
	TestEqual(TEXT("仅父技摸牌"), Decline.GetZones().GetHandCards(0).Num(), Hand0 + 1);
	TestTrue(TEXT("已结清"), !Decline.HasOpenRequest() && Decline.GetFrameStackDepth() == 0);
	TestTrue(TEXT("新伤害再次触发"), Decline.TryBeginDamage(Dmg, Ev, Err) && Decline.HasOpenRequest());
	TestTrue(TEXT("再次结清"), HKLoadoutParity::DeclineAll(Decline, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21ConvertDrawNullifyTest, "HeroKill.S21.VirtualConvert.DrawNullifyAndResolve", HeroKillS21RevTests::Flags)
bool FHeroKillS21ConvertDrawNullifyTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS21RevTests::MakeConfig(2114ULL);
	FHKSourceRegistrationSpec Conv;
	Conv.OwnerSeat = 0; Conv.SkillId = TEXT("CONV_DRAW_TWO"); Conv.HandlerId = TEXT("EFF_CONV");
	Conv.Channel = EHKSourceChannel::Active; Conv.bAllowVirtualConvert = true;
	Conv.MinBackingCards = 1; Conv.MaxBackingCards = 1;
	Conv.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; Conv.AllowedAuthRoles = { EHKCardRole::Trick };
	Cfg.AuthSources.Add(Conv);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const auto& Inst = K.GetRegistry().GetAllInstances()[0];
	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
	FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDraw; TIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	TIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; TIn.TargetSeats = { 0 }; TIn.Amount = 2;
	TIn.SourceKey = TEXT("CONV_DRAW_TWO"); TIn.SourceInstanceId = Inst.SourceInstanceId; TIn.SourceGeneration = Inst.SourceGeneration;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("转化无中生有成功"), K.TryBeginTrick(TIn, Ev, Err));
	TestEqual(TEXT("底牌归属原根"), K.GetZones().GetSettlementCardsByEvent(Ev), TIn.BackingCardIds);
	TestEqual(TEXT("允许无懈"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
	TestEqual(TEXT("共享根"), K.GetBudget().ActiveRootEventId, Ev);
	while (K.HasOpenRequest()) { TestTrue(TEXT("全员放弃无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err)); }
	TestEqual(TEXT("转化结算摸 2（手牌 -1 + 2 = +1）"), K.GetZones().GetHandCards(0).Num(), HandBefore + 1);
	TestEqual(TEXT("底牌入弃堆"), K.GetZones().GetDiscardPile(), TIn.BackingCardIds);
	TestTrue(TEXT("结清"), K.GetZones().GetSettlementPile().IsEmpty());

	// 补证：1) 双底牌转化无中生有应答前未摸、白名单外错牌保号重试、被无懈抵消后不摸牌且两底牌与无懈均入弃牌堆；
	//      2) 零底牌转化无中生有应答前未摸、放行正常摸 2、弃牌堆无误弃且清栈释预算。
	{
		FHKBattleFlowStartConfig TwoCfg = Cfg;
		TwoCfg.AuthSources[0].MinBackingCards = 2;
		TwoCfg.AuthSources[0].MaxBackingCards = 2;
		FHKBattleFlowKernel N;
		if (!TestTrue(TEXT("被无懈局开局"), N.TryStart(TwoCfg, Err))) return false;
		const auto& NInst = N.GetRegistry().GetAllInstances()[0];
		const TArray<int32> Bases = { N.GetZones().GetHandCards(0)[0], N.GetZones().GetHandCards(0)[1] };
		int32 Seat1Nullify = FHeroKillEntityCard::InvalidEntityCardId;
		int32 Seat1NonNullify = FHeroKillEntityCard::InvalidEntityCardId;
		for (int32 CId : N.GetZones().GetHandCards(1))
		{
			if (N.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_NULLIFY")) { Seat1Nullify = CId; }
			else { Seat1NonNullify = CId; }
		}
		if (!TestTrue(TEXT("席 1 同时持有无懈与非无懈牌"), Seat1Nullify != FHeroKillEntityCard::InvalidEntityCardId && Seat1NonNullify != FHeroKillEntityCard::InvalidEntityCardId)) return false;
		const int32 H0 = N.GetZones().GetHandCards(0).Num();
		FHKTrickActionInput NIn = TIn; NIn.BackingCardIds = Bases;
		NIn.SourceInstanceId = NInst.SourceInstanceId; NIn.SourceGeneration = NInst.SourceGeneration;
		uint64 NEv = 0ULL;
		TestTrue(TEXT("发起双底牌转化摸牌"), N.TryBeginTrick(NIn, NEv, Err));
		TestEqual(TEXT("双底牌归属原事件结算区"), N.GetZones().GetSettlementCardsByEvent(NEv), Bases);
		TestEqual(TEXT("无懈应答前行动席尚未摸牌"), N.GetZones().GetHandCards(0).Num(), H0 - 2);
		// 席 0 双底牌已空手时无懈环直问席 1；若先问席 0 则由席 0 放弃后再由席 1 应答
		if (N.HasOpenRequest() && N.GetOpenRequest().ResponderSeat == 0)
		{
			TestTrue(TEXT("席 0 放弃无懈"), N.SubmitDecision(HKLoadoutParity::Reply(N, false), Err));
		}
		TestEqual(TEXT("无懈环询问对手席 1"), N.GetOpenRequest().ResponderSeat, 1);
		// 白名单外手牌不能抵消，须保号零移牌重试
		const uint64 NullSeq = N.GetOpenRequest().RequestSeq;
		const uint64 NullMoveSeq = N.GetZones().GetLastMoveSeq();
		auto BadNull = HKLoadoutParity::Reply(N, true); BadNull.ChosenEntityCardId = Seat1NonNullify;
		TestFalse(TEXT("白名单外非无懈牌拒绝抵消"), N.SubmitDecision(BadNull, Err));
		TestEqual(TEXT("错牌拒绝保留原 RequestSeq"), N.GetOpenRequest().RequestSeq, NullSeq);
		TestEqual(TEXT("错牌拒绝零移牌"), N.GetZones().GetLastMoveSeq(), NullMoveSeq);
		auto PlayNull = HKLoadoutParity::Reply(N, true); PlayNull.ChosenEntityCardId = Seat1Nullify;
		TestTrue(TEXT("原号交合法无懈抵消"), N.SubmitDecision(PlayNull, Err) && HKLoadoutParity::DeclineAll(N, Err));
		TestTrue(TEXT("确认被抵消"), N.WasLastNullifyNegated());
		TestEqual(TEXT("抵消后不摸牌（手牌 -2）"), N.GetZones().GetHandCards(0).Num(), H0 - 2);
		TestTrue(TEXT("双底牌与无懈牌均入弃堆"), N.GetZones().GetDiscardPile().Contains(Bases[0])
			&& N.GetZones().GetDiscardPile().Contains(Bases[1]) && N.GetZones().GetDiscardPile().Contains(Seat1Nullify));
		TestTrue(TEXT("抵消后清栈且预留归零"), !N.HasOpenRequest() && N.GetFrameStackDepth() == 0 && N.GetBudget().ReservedCount == 0);
	}
	{
		FHKBattleFlowStartConfig ZCfg = HeroKillS21RevTests::MakeConfig(21142ULL);
		FHKSourceRegistrationSpec ZeroDraw = Conv;
		ZeroDraw.SkillId = TEXT("CONV_ZERO_DRAW"); ZeroDraw.bAllowZeroBacking = true; ZeroDraw.MinBackingCards = 0; ZeroDraw.MaxBackingCards = 0;
		ZCfg.AuthSources.Add(ZeroDraw);
		FHKBattleFlowKernel Z;
		if (!TestTrue(TEXT("零底牌转化摸牌局开局"), Z.TryStart(ZCfg, Err))) return false;
		const auto& ZInst = Z.GetRegistry().GetAllInstances()[0];
		const int32 ZH0 = Z.GetZones().GetHandCards(0).Num();
		FHKTrickActionInput ZIn; ZIn.ActorSeat = 0; ZIn.Kind = EHKTrickKind::NormalDraw; ZIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		ZIn.TargetSeats = { 0 }; ZIn.Amount = 2; ZIn.SourceKey = ZeroDraw.SkillId;
		ZIn.SourceInstanceId = ZInst.SourceInstanceId; ZIn.SourceGeneration = ZInst.SourceGeneration;
		uint64 ZEv = 0ULL;
		TestTrue(TEXT("零底牌转化无中生有挂起无懈"), Z.TryBeginTrick(ZIn, ZEv, Err) && Z.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond);
		TestEqual(TEXT("零底牌共用根"), Z.GetBudget().ActiveRootEventId, ZEv);
		TestEqual(TEXT("零底牌应答前尚未摸牌"), Z.GetZones().GetHandCards(0).Num(), ZH0);
		TestTrue(TEXT("全员放弃无懈结清"), HKLoadoutParity::DeclineAll(Z, Err));
		TestEqual(TEXT("零底牌摸 2 手牌 +2"), Z.GetZones().GetHandCards(0).Num(), ZH0 + 2);
		TestTrue(TEXT("零底牌不消耗任何实牌进弃堆"), Z.GetZones().GetDiscardPile().IsEmpty());
		TestTrue(TEXT("零底牌结清清栈释预算"), !Z.HasOpenRequest() && Z.GetFrameStackDepth() == 0 && Z.GetBudget().ReservedCount == 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21ConvertPassiveRejectedTest, "HeroKill.S21.VirtualConvert.PassiveAndMixedRejectedBeforeCost", HeroKillS21RevTests::Flags)
bool FHeroKillS21ConvertPassiveRejectedTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS21RevTests::MakeConfig(2115ULL), Err))) return false;
	const uint64 Seq = K.GetZones().GetLastMoveSeq();
	FHKTrickActionInput Bad; Bad.ActorSeat = 0; Bad.Kind = EHKTrickKind::NormalDraw; Bad.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	Bad.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Bad.TargetSeats = { 0 };
	Bad.SourceKey = TEXT("PASSIVE_ILLEGAL"); Bad.SourceInstanceId = 777ULL; Bad.SourceGeneration = 1U;
	uint64 Ev = 0ULL;
	TestFalse(TEXT("非授权转化写前拒绝"), K.TryBeginTrick(Bad, Ev, Err));
	TestEqual(TEXT("无事件栈"), K.GetFrameStackDepth(), 0);
	TestTrue(TEXT("无弃牌"), K.GetZones().GetDiscardPile().IsEmpty());
	TestEqual(TEXT("零抽样"), K.GetRng().GetSkillStream().GetRawDrawsConsumed(), 0ULL);
	TestTrue(TEXT("无技能日志"), K.GetExecutionLog().IsEmpty());
	TestEqual(TEXT("拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), Seq);

	// 补证：配装层主动转化混带伴生效果写前拒绝（开局装配拦截）+ 强制/可选两条触发式转化均隔离并记录跳过原因，同窗合法后项正常生效
	{
		FHeroKillSkillDefinition MixedConv;
		MixedConv.SkillId = TEXT("SK_S21_MIXED_CONV"); MixedConv.Name = MixedConv.SkillId;
		MixedConv.SourceCategory = EHeroKillSkillDefSource::Innate;
		MixedConv.TriggerMode = EHeroKillSkillTriggerMode::Active;
		MixedConv.TargetRule = TEXT("Self"); MixedConv.BaseProbBp = 10000;
		MixedConv.Cost.CardCount = MixedConv.CostCardCount = 1;
		auto& E1 = MixedConv.Effects.AddDefaulted_GetRef();
		E1.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
		E1.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DEMO_DRAW_TWO")));
		MixedConv.Effects.Add(HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));

		FHeroKillSkillDefinition ForcedConv = HKLoadoutParity::MakeSkill(TEXT("SK_S21_FORCED_CONV"), EHeroKillSkillTriggerMode::MandatoryTrigger,
			TEXT("OnPhaseStart"), TEXT("Self"), 5000, E1);
		ForcedConv.Priority = 20;
		FHeroKillSkillDefinition OptConv = HKLoadoutParity::MakeSkill(TEXT("SK_S21_OPT_CONV"), EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("OnPhaseStart"), TEXT("Self"), 5000, E1);
		OptConv.Cost.CardCount = OptConv.CostCardCount = 1;
		OptConv.Priority = 10;
		FHeroKillSkillDefinition LegalTail = HKLoadoutParity::MakeSkill(TEXT("SK_S21_LEGAL_TAIL"), EHeroKillSkillTriggerMode::MandatoryTrigger,
			TEXT("OnPhaseStart"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		LegalTail.Priority = 1;
		LegalTail.LimitPerTurn = 1;

		// 1) 主动转化混带伴生效果在开局装配校验即写前拒绝，零副作用不开局
		auto ReqMix = HeroKillS21TestInternal::MakeBaseRequest(21155ULL, 21155ULL, { MixedConv.SkillId }, {},
			{ { MixedConv.SkillId, MixedConv } });
		FHKBattleFlowKernel MMix;
		FString MixErr;
		TestFalse(TEXT("主动转化混带伴生效果写前拒绝"), MMix.TryStart(HKLoadoutParity::MakeConfig(ReqMix, false), MixErr));
		TestFalse(TEXT("混用拒绝后未开局"), MMix.IsStarted());
		TestTrue(TEXT("混用拒绝明确指出转化配置错误"), MixErr.Contains(TEXT("转化")));

		// 2) 强制与可选两条触发式转化入局后在 OnPhaseStart(T04) 均被隔离并记录跳过原因（零请求、零费用、零计次、零自然分母），合法后项正常生效
		auto ReqTrig = HeroKillS21TestInternal::MakeBaseRequest(21156ULL, 21156ULL, { ForcedConv.SkillId, OptConv.SkillId, LegalTail.SkillId }, {},
			{ { ForcedConv.SkillId, ForcedConv }, { OptConv.SkillId, OptConv }, { LegalTail.SkillId, LegalTail } });
		FHKBattleFlowKernel M;
		if (!TestTrue(TEXT("双被动转化与合法后项局开局"), M.TryStart(HKLoadoutParity::MakeConfig(ReqTrig, false), Err))) return false;
		const uint64 RngBefore = HKLoadoutParity::SkillDraws(M);
		const int32 HandBefore = M.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("推进经过 T04 至出牌跳过双触发转化且合法后项摸 1"), HKLoadoutParity::AdvanceToPlay(M, Err));
		TestFalse(TEXT("可选转化不发确认请求"), M.HasOpenRequest());
		TestTrue(TEXT("无弃牌扣费"), M.GetZones().GetDiscardPile().IsEmpty());
		TestEqual(TEXT("零技能随机抽数"), HKLoadoutParity::SkillDraws(M), RngBefore);
		TestEqual(TEXT("常规摸 2 + 合法后项摸 1 生效"), M.GetZones().GetHandCards(0).Num(), HandBefore + ReqTrig.DrawPerTurn + 1);
		const auto* LegalTailSrc = HKLoadoutParity::FindSource(M, 0, LegalTail.SkillId);
		TestTrue(TEXT("合法后项恰触发 1 次"), LegalTailSrc && LegalTailSrc->UsedThisTurn == 1);
		for (const FString& BadId : { ForcedConv.SkillId, OptConv.SkillId })
		{
			const auto* Src = HKLoadoutParity::FindSource(M, 0, BadId);
			TestTrue(TEXT("被动转化回合与整局均零计次"), Src && Src->UsedThisTurn == 0 && Src->UsedThisMatch == 0);
			TestTrue(TEXT("被动转化记录隔离日志含 EFF_VIRTUAL_CARD_CONVERT"), M.GetExecutionLog().ContainsByPredicate([&BadId](const FString& Line)
			{
				return Line.Contains(BadId) && Line.Contains(TEXT("EFF_VIRTUAL_CARD_CONVERT"));
			}));
			TestFalse(TEXT("被动转化不产生自然判定记录"), M.GetProbabilityRuntime().GetRecords().ContainsByPredicate([&BadId](const FHKProbJudgmentRecord& R)
			{
				return R.SourceId == BadId;
			}));
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
