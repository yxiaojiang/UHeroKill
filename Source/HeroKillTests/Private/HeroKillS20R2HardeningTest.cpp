// 版权与工程归属：HeroKill
// 职责：Step 20 R2 加固 5 项（延迟目标选人、正式伤害链强制/可选/未匹配隔离、强制技缺费写前拒绝且对局继续、开放字段严格守卫、未实现主动转化零损拒绝）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS20R2Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S20R2"); Cfg.Deck.Name = TEXT("S20 R2 牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 12; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = (i % 2 == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_OTHER");
			E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R2DeferredTargetTest, "HeroKill.S20.DeferredTarget.NoPreboundTargetConfirmDeclineFailAndSuccess", HeroKillS20R2Tests::Flags)
bool FHeroKillS20R2DeferredTargetTest::RunTest(const FString& Parameters)
{
	FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_S20_DEF"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Any"), 5000,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Sk.Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
	Sk.CountPolicy = EHeroKillSkillCountPolicy::OnSuccess;
	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2021ULL, 2021ULL, { TEXT("SK_S20_DEF") }, {}, { { TEXT("SK_S20_DEF"), Sk } });
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	if (!TestTrue(TEXT("首问放弃"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	TestTrue(TEXT("放弃零消耗"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	if (!TestTrue(TEXT("失败分支"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	const auto Before = K.GetZones().GetHandCards(1);
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Fail);
	TestTrue(TEXT("发动失败"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestFalse(TEXT("失败不选目标"), K.HasOpenRequest());
	TestEqual(TEXT("失败不扣次"), K.GetRegistry().GetAllInstances()[0].UsedThisMatch, 0);
	TestEqual(TEXT("目标未得牌"), K.GetZones().GetHandCards(1), Before);
	if (!TestTrue(TEXT("次问确认成功"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("确认后进入延迟选目标窗口"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("挂起于延迟选目标"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::LoadoutEffectTargetSelect);
	TestTrue(TEXT("可选席1"), K.GetOpenRequest().Options.ContainsByPredicate([](const auto& O){return O.OptionKey == TEXT("Seat:1");}));
	const auto TargetHand = K.GetZones().GetHandCards(1);
	const auto TargetSeq = K.GetOpenRequest().RequestSeq;
	auto Invalid = HKLoadoutParity::Reply(K, true);
	Invalid.ChosenTargetSeat = 1;
	Invalid.ChosenActionKey = TEXT("EXTRA");
	TestFalse(TEXT("仅选人禁止夹带分支"), K.SubmitDecision(Invalid, Err));
	TestEqual(TEXT("可重提原号"), K.GetOpenRequest().RequestSeq, TargetSeq);
	FHKFlowDecisionSubmission Pick = HKLoadoutParity::Reply(K, true);
	Pick.ChosenTargetSeat = 1;
	TestTrue(TEXT("选择合法目标完成效果"), K.SubmitDecision(Pick, Err));
	TestEqual(TEXT("受益者得牌"), K.GetZones().GetHandCards(1).Num(), TargetHand.Num() + 1);
	TestEqual(TEXT("成功仅一次"), K.GetRegistry().GetAllInstances()[0].UsedThisMatch, 1);
	TestFalse(TEXT("全流程结清"), K.HasOpenRequest());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R2FormalChainTest, "HeroKill.S20.FormalChain.StrikeDamageTriggersMandatoryOptionalAndUnmatched", HeroKillS20R2Tests::Flags)
bool FHeroKillS20R2FormalChainTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS20R2Tests::MakeConfig(2022ULL);
	FHKFlowListenerSpec Mand; Mand.Registration.Category = EHKSourceCategory::Innate; Mand.Registration.OwnerSeat = 0;
	Mand.Registration.SkillId = TEXT("SK_M"); Mand.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	Mand.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource; Mand.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Mand.Registration.ListenMoment = EHKAtomicMoment::H08; Mand.Registration.bMandatory = true; Mand.Registration.Priority = 10;
	Mand.Action = EHKFlowListenerAction::DrawCards; Mand.IntParam = 1;
	FHKFlowListenerSpec Opt = Mand; Opt.Registration.SkillId = TEXT("SK_O"); Opt.Registration.bMandatory = false; Opt.Registration.Priority = 5; Opt.bAskConfirm = true;
	FHKFlowListenerSpec Unmatch = Mand; Unmatch.Registration.SkillId = TEXT("SK_U"); Unmatch.Registration.ListenMoment = EHKAtomicMoment::H15;
	Cfg.Listeners = { Mand, Opt, Unmatch };

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 StrikeCard = K.GetZones().GetHandCards(0)[0];
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { StrikeCard }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	// 走正式出杀意图 -> 提交 -> 对手放弃防御受 1 点伤害
	if (!TestTrue(TEXT("设置并提交正式出杀意图"), K.TrySetStrikeIntent(In, Err) && K.TryCommitStrikeIntent(0, Ev, Err))) return false;
	TestEqual(TEXT("挂起于防御出闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
	TestEqual(TEXT("防御席为 1"), K.GetOpenRequest().ResponderSeat, 1);
	TestTrue(TEXT("对手放弃防御承受 1 点伤害"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("伤害后 H08 恰派发 1 次"), K.CountFactsByMoment(EHKAtomicMoment::H08), 1);
	TestEqual(TEXT("目标席 1 体力扣至 3"), K.FindPlayer(1)->CurrentHp, 3);
	TestEqual(TEXT("强制已自动摸 1（2 - 1 + 1 = 2），当前停在可选询问"), K.GetZones().GetHandCards(0).Num(), 2);
	TestEqual(TEXT("当前挂起于可选确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	TestEqual(TEXT("待确认来源为 SK_O"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_O")));
	TestEqual(TEXT("无关技能零次数"), K.GetRegistry().GetAllInstances().FindByPredicate([](const auto& S)
	{
		return S.Spec.SkillId == TEXT("SK_U");
	})->UsedThisTurn, 0);
	TestTrue(TEXT("确认可选技再摸 1"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("受伤后 H09 恰派发 1 次"), K.CountFactsByMoment(EHKAtomicMoment::H09), 1);
	TestFalse(TEXT("全部响应完成后无挂起请求"), K.HasOpenRequest());
	TestEqual(TEXT("事件栈彻底清空"), K.GetFrameStackDepth(), 0);
	TestTrue(TEXT("出杀底牌回收至弃牌堆"), K.GetZones().GetDiscardPile().Contains(StrikeCard));
	TestEqual(TEXT("强制与可选各摸 1（2 - 1 + 2 = 3）"), K.GetZones().GetHandCards(0).Num(), 3);
	TestTrue(TEXT("可继续结束出牌"), K.TryEndPlay(0, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R2MandatoryCostTest, "HeroKill.S20.MandatoryCost.RejectedBeforeEventAndBattleContinues", HeroKillS20R2Tests::Flags)
bool FHeroKillS20R2MandatoryCostTest::RunTest(const FString& Parameters)
{
	// 1. 监听层带费强制技安全隔离 + 对局继续
	FHKBattleFlowStartConfig Cfg = HeroKillS20R2Tests::MakeConfig(2023ULL);
	FHKFlowListenerSpec MandCost;
	MandCost.Registration.Category = EHKSourceCategory::Innate; MandCost.Registration.OwnerSeat = 0;
	MandCost.Registration.SkillId = TEXT("SK_MC"); MandCost.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	MandCost.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource; MandCost.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	MandCost.Registration.ListenMoment = EHKAtomicMoment::H08; MandCost.Registration.bMandatory = true;
	MandCost.bRequireDiscardCost = true; MandCost.Action = EHKFlowListenerAction::DrawCards; MandCost.IntParam = 1;
	Cfg.Listeners.Add(MandCost);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("强制带选牌费用被安全隔离且对局继续"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("隔离后手牌不变"), K.GetZones().GetHandCards(0).Num(), HandBefore);
	TestEqual(TEXT("隔离后无残栈"), K.GetFrameStackDepth(), 0);
	TestFalse(TEXT("隔离后无挂起请求"), K.HasOpenRequest());
	TestEqual(TEXT("对局继续无故障"), K.GetOutcome(), EHKBattleOutcome::InProgress);
	const auto* McSrc = K.GetRegistry().GetAllInstances().FindByPredicate([](const FHKSourceInstance& V)
	{
		return V.Spec.OwnerSeat == 0 && V.Spec.SkillId == TEXT("SK_MC");
	});
	TestTrue(TEXT("强制带费来源零计次"), McSrc && McSrc->UsedThisTurn == 0);
	TestTrue(TEXT("后续顶层行动可继续"), K.TryEndPlay(0, Err));

	// 2. 主动层强制带费写前拒绝（零事件、零支付、零日志、无故障、可继续）
	FHKActiveSkillSpec Active;
	Active.OwnerSeat = 0;
	Active.SkillId = TEXT("SK_MAND_ACTIVE");
	Active.bMandatory = true;
	Active.CostDiscardCount = 1;
	Cfg.ActiveSkills.Add(Active);
	FHKBattleFlowKernel Game;
	if (!TestTrue(TEXT("主动强制局"), Game.TryStart(Cfg, Err))) return false;
	const auto Before = Game.TestOnly_GetNextIds();
	const auto Hand = Game.GetZones().GetHandCards(0);
	const auto Log = Game.GetExecutionLog();
	TestFalse(TEXT("强制带费写前拒绝"), Game.TryActivateActiveSkill(0, Active.SkillId, {Hand[0]}, 0, Err));
	TestEqual(TEXT("无事件"), Game.TestOnly_GetNextIds(), Before);
	TestEqual(TEXT("无支付"), Game.GetZones().GetHandCards(0), Hand);
	TestEqual(TEXT("无日志"), Game.GetExecutionLog(), Log);
	TestEqual(TEXT("无故障"), Game.GetOutcome(), EHKBattleOutcome::InProgress);
	TestTrue(TEXT("主动拒后顶层可继续"), Game.TryEndPlay(0, Err));

	// 3. 配装层原顺序：前序不可执行监听（EFF_MODIFY_DAMAGE@AfterDealDamage）+ 后序带费强制技均零计次零漏斗零费无故障隔离
	FHeroKillSkillDefinition Preceding = HKLoadoutParity::MakeSkill(TEXT("SK_S20_PREC_UNIMPL"), EHeroKillSkillTriggerMode::OptionalTrigger,
		TEXT("AfterDealDamage"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), 1));
	Preceding.Priority = 20;
	FHeroKillSkillDefinition BadMand = HKLoadoutParity::MakeSkill(TEXT("SK_S20_MAND_COST"), EHeroKillSkillTriggerMode::MandatoryTrigger,
		TEXT("AfterDealDamage"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	BadMand.Cost.DiscardCount = BadMand.CostDiscardCount = 1;
	BadMand.Priority = 10;
	auto ReqL = HeroKillS21TestInternal::MakeBaseRequest(20235ULL, 20235ULL, { Preceding.SkillId, BadMand.SkillId }, {},
		{ { Preceding.SkillId, Preceding }, { BadMand.SkillId, BadMand } });
	FHKBattleFlowKernel LK;
	if (!TestTrue(TEXT("配装顺序局开局"), LK.TryStart(HKLoadoutParity::MakeConfig(ReqL, true), Err))) return false;
	const auto LHand = LK.GetZones().GetHandCards(0);
	TestTrue(TEXT("触发伤后隔离前序不可执行与带费强制"), LK.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("配装隔离手牌零损耗"), LK.GetZones().GetHandCards(0), LHand);
	TestEqual(TEXT("配装隔离无残栈"), LK.GetFrameStackDepth(), 0);
	TestFalse(TEXT("配装隔离无挂起"), LK.HasOpenRequest());
	TestEqual(TEXT("配装隔离无故障"), LK.GetOutcome(), EHKBattleOutcome::InProgress);
	TestEqual(TEXT("配装隔离概率记录为空"), LK.GetProbabilityRuntime().GetRecords().Num(), 0);
	FHeroKillFunnelKey PrecKey;
	PrecKey.SourceId = Preceding.SkillId; PrecKey.Level = 1; PrecKey.JudgmentUnit = TEXT("PerCard"); PrecKey.FinalThreshold = 10000;
	TestNull(TEXT("前序不可执行漏斗为空"), LK.GetProbabilityRuntime().GetFunnel().Find(PrecKey));
	const auto* PrecSrc = HKLoadoutParity::FindSource(LK, 0, Preceding.SkillId);
	const auto* MandSrc = HKLoadoutParity::FindSource(LK, 0, BadMand.SkillId);
	TestTrue(TEXT("双来源均零计次"), PrecSrc && PrecSrc->UsedThisTurn == 0 && MandSrc && MandSrc->UsedThisTurn == 0);
	TestTrue(TEXT("配装隔离后可继续结束出牌"), LK.TryEndPlay(0, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R2ResponseBoundaryTest, "HeroKill.S20.ResponseBoundary.StrictOpenFieldsGuard", HeroKillS20R2Tests::Flags)
bool FHeroKillS20R2ResponseBoundaryTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS20R2Tests::MakeConfig(2024ULL), Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀挂起出闪"), K.TryBeginStrike(In, Ev, Err));
	// 放弃请求不得夹带转化、特化或显式来源字段（统一决策提交策略门禁）
	FHKFlowDecisionSubmission DirtyDecline = HKLoadoutParity::Reply(K, false);
	DirtyDecline.bUseVirtualConvert = true;
	DirtyDecline.ChosenSourceInstanceId = 1ULL;
	TestFalse(TEXT("放弃夹带转化与来源字段拒绝"), K.SubmitDecision(DirtyDecline, Err));
	TestTrue(TEXT("合法放弃通过"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));

	// 2. 技能确认放弃时夹带费用牌必须零副作用拒绝并保留原 RequestSeq
	{
		FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_S20_GUARD"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Any"), 10000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Sk.Cost.DiscardCount = Sk.CostDiscardCount = 1;
		Sk.Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
		FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(20241ULL, 20241ULL, { Sk.SkillId }, {}, { { Sk.SkillId, Sk } });
		FHKBattleFlowKernel S;
		if (!TestTrue(TEXT("技能守卫局开局"), S.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err)
			&& HKLoadoutParity::AdvanceToSkillAsk(S, Err))) return false;
		const uint64 AskSeq = S.GetOpenRequest().RequestSeq;
		const uint64 MoveSeq = S.GetZones().GetLastMoveSeq();
		const int32 HandCard = S.GetZones().GetHandCards(0)[0];
		FHKFlowDecisionSubmission DirtySkillDecline = HKLoadoutParity::Reply(S, false, { HandCard });
		TestFalse(TEXT("技能放弃夹带费用牌拒绝"), S.SubmitDecision(DirtySkillDecline, Err));
		TestEqual(TEXT("技能放弃夹带拒绝保留原号"), S.GetOpenRequest().RequestSeq, AskSeq);
		TestEqual(TEXT("技能放弃夹带拒绝零移牌"), S.GetZones().GetLastMoveSeq(), MoveSeq);
		// 合法付 1 确认进入延迟选目标窗，验证只选目标时夹带分支动作键被拒并保号重提
		S.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("合法付费确认进入选目标"), S.SubmitDecision(HKLoadoutParity::Reply(S, true, { HandCard }), Err));
		TestEqual(TEXT("处于延迟选目标窗"), S.GetOpenFlowRequestKind(), EHKFlowRequestKind::LoadoutEffectTargetSelect);
		TestTrue(TEXT("仅选目标窗只含席位选项不含分支"), S.GetOpenRequest().Options.Num() > 0
			&& !S.GetOpenRequest().Options.ContainsByPredicate([](const auto& O) { return !O.OptionKey.StartsWith(TEXT("Seat:")); }));
		const uint64 TgtSeq = S.GetOpenRequest().RequestSeq;
		const TArray<int32> Seat1HandBefore = S.GetZones().GetHandCards(1);
		auto BadTgt = HKLoadoutParity::Reply(S, true); BadTgt.ChosenTargetSeat = 1; BadTgt.ChosenActionKey = TEXT("FORGED_BRANCH");
		TestFalse(TEXT("只选目标夹带分支动作键拒绝"), S.SubmitDecision(BadTgt, Err));
		TestEqual(TEXT("夹带分支拒绝保留原号"), S.GetOpenRequest().RequestSeq, TgtSeq);
		TestEqual(TEXT("夹带分支拒绝目标手牌零变更"), S.GetZones().GetHandCards(1), Seat1HandBefore);
		auto GoodTgt = HKLoadoutParity::Reply(S, true); GoodTgt.ChosenTargetSeat = 1;
		TestTrue(TEXT("合法选目标结清"), S.SubmitDecision(GoodTgt, Err));
		TestEqual(TEXT("合法重提目标恰摸 1 张"), S.GetZones().GetHandCards(1).Num(), Seat1HandBefore.Num() + 1);
		TestFalse(TEXT("结清无残留请求"), S.HasOpenRequest());
	}
	// 3. 只选分支窗（StrikeAfterDodgeChoice）夹带无关目标席位拒绝并保留原号，合法重提仅生效一次
	{
		FHKBattleFlowStartConfig B = HeroKillS20R2Tests::MakeConfig(20242ULL);
		B.Deck.Entries[1].CardId = TEXT("CARD_DODGE");
		B.SeatProfiles.FindOrAdd(0).bStrikeAllowForceHitOnFullDodge = true;
		FHKBattleFlowKernel F;
		if (!TestTrue(TEXT("分支守卫局开局"), F.TryStart(B, Err))) return false;
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { F.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		if (!TestTrue(TEXT("出杀并被闪打开分支窗"), F.TryBeginStrike(SIn, Ev, Err))) return false;
		auto Dodge = HKLoadoutParity::Reply(F, true); Dodge.ChosenEntityCardId = F.GetZones().GetHandCards(1)[0];
		if (!TestTrue(TEXT("交闪进入分支选择"), F.SubmitDecision(Dodge, Err) && F.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeAfterDodgeChoice)) return false;
		const uint64 ChoiceSeq = F.GetOpenRequest().RequestSeq;
		const int32 Hp1Before = F.FindPlayer(1)->CurrentHp;
		const TArray<int32> Hand0Before = F.GetZones().GetHandCards(0);
		auto BadBranch = HKLoadoutParity::Reply(F, true); BadBranch.ChosenActionKey = TEXT("ForceHit"); BadBranch.ChosenTargetSeat = 1;
		TestFalse(TEXT("只选分支夹带目标席拒绝"), F.SubmitDecision(BadBranch, Err));
		TestEqual(TEXT("夹带目标拒绝保留原号"), F.GetOpenRequest().RequestSeq, ChoiceSeq);
		TestEqual(TEXT("夹带目标拒绝血量不变"), F.FindPlayer(1)->CurrentHp, Hp1Before);
		TestEqual(TEXT("夹带目标拒绝手牌不变"), F.GetZones().GetHandCards(0), Hand0Before);
		auto GoodBranch = HKLoadoutParity::Reply(F, true); GoodBranch.ChosenActionKey = TEXT("ForceHit");
		TestTrue(TEXT("纯净分支提交成功"), F.SubmitDecision(GoodBranch, Err));
		TestEqual(TEXT("合法分支重提恰扣 1 血"), F.FindPlayer(1)->CurrentHp, Hp1Before - 1);
		TestFalse(TEXT("分支结清无残留请求"), F.HasOpenRequest());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20R2UnimplementedConvertTest, "HeroKill.S20.UnimplementedEffect.ActiveConvertRejectedZeroLoss", HeroKillS20R2Tests::Flags)
bool FHeroKillS20R2UnimplementedConvertTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 持红牌且已注册不可执行主动技（EFF_FOLLOWUP_STRIKE）：发动前零损拒绝，无费用/计次/随机/自然判定/生效日志
	{
		FHeroKillSkillDefinition UnimplAct;
		UnimplAct.SkillId = TEXT("SKILL_DEMO_UNIMPL_ACTIVE");
		UnimplAct.Name = TEXT("演武未实现主动技");
		UnimplAct.SourceCategory = EHeroKillSkillDefSource::Innate;
		UnimplAct.TriggerMode = EHeroKillSkillTriggerMode::Active;
		UnimplAct.TargetRule = TEXT("Other");
		UnimplAct.Cost.CardCount = 1;
		UnimplAct.Cost.bHasRequiredColor = true;
		UnimplAct.Cost.RequiredColor = EHeroKillCardColor::Red;
		UnimplAct.CostCardCount = 1;
		UnimplAct.BaseProbBp = 10000;
		FHeroKillEffectSpec Eff;
		Eff.HandlerId = TEXT("EFF_FOLLOWUP_STRIKE");
		Eff.Params.Add(TEXT("FollowupCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DEMO_STRIKE")));
		UnimplAct.Effects.Add(Eff);
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(20250ULL, 20250ULL, { UnimplAct.SkillId }, {}, { { UnimplAct.SkillId, UnimplAct } });
		FHKBattleFlowKernel U;
		if (!TestTrue(TEXT("不可执行主动技局开局"), U.TryStart(HKLoadoutParity::MakeConfig(Req, true), Err))) return false;
		const auto Hand0 = U.GetZones().GetHandCards(0);
		int32 RedCard = FHeroKillEntityCard::InvalidEntityCardId;
		for (int32 CId : Hand0)
		{
			const auto* C = U.GetZones().FindEntityCard(CId);
			if (C && FHeroKillCardAttributeRules::DeriveColorFromSuit(C->Suit) == EHeroKillCardColor::Red) { RedCard = CId; break; }
		}
		if (!TestTrue(TEXT("席 0 持有红牌"), RedCard != FHeroKillEntityCard::InvalidEntityCardId)) return false;
		const auto Discard0 = U.GetZones().GetDiscardPile();
		const auto Rng0 = U.GetRng();
		const uint64 Seq0 = U.GetZones().GetLastMoveSeq();
		const auto* UnimplSrc = HKLoadoutParity::FindSource(U, 0, UnimplAct.SkillId);
		if (!TestNotNull(TEXT("不可执行来源已注册"), UnimplSrc)) return false;
		TestFalse(TEXT("不可执行主动技设意图拒绝"), U.TrySetActiveSkillIntent({ 0, UnimplAct.SkillId, { RedCard }, 1 }, Err));
		TestFalse(TEXT("不可执行主动技设意图不残留"), U.GetActiveSkillIntent().IsSet());
		TestFalse(TEXT("不可执行主动技写前拒绝"), U.TryActivateActiveSkill(0, UnimplAct.SkillId, { RedCard }, 1, Err));
		TestEqual(TEXT("手牌零变更"), U.GetZones().GetHandCards(0), Hand0);
		TestEqual(TEXT("弃牌堆零变更"), U.GetZones().GetDiscardPile(), Discard0);
		TestEqual(TEXT("零移牌"), U.GetZones().GetLastMoveSeq(), Seq0);
		TestEqual(TEXT("回合计次为 0"), UnimplSrc->UsedThisTurn, 0);
		TestEqual(TEXT("整局限次为 0"), UnimplSrc->UsedThisMatch, 0);
		TestEqual(TEXT("自然判定记录为 0"), U.GetProbabilityRuntime().GetRecords().Num(), 0);
		TestTrue(TEXT("无生效执行日志"), U.GetExecutionLog().IsEmpty());
		for (auto Stream : { EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI })
			TestEqual(TEXT("三流零消耗"), U.GetRng().GetStreamConsumedDraws(Stream), Rng0.GetStreamConsumedDraws(Stream));
	}

	// 2. 未授权转化意图与出杀拒绝零损 + 合法授权转化正例对照
	FHKBattleFlowStartConfig Cfg = HeroKillS20R2Tests::MakeConfig(2025ULL);
	FHKSourceRegistrationSpec GoodConv;
	GoodConv.OwnerSeat = 0; GoodConv.SkillId = TEXT("GOOD_RED_CONV"); GoodConv.HandlerId = TEXT("EFF_CONV");
	GoodConv.Channel = EHKSourceChannel::Active; GoodConv.bAllowVirtualConvert = true;
	GoodConv.MinBackingCards = 1; GoodConv.MaxBackingCards = 1;
	GoodConv.RequiredBackingColor = EHeroKillCardColor::Red;
	GoodConv.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive };
	GoodConv.AllowedAuthRoles = { EHKCardRole::Strike };
	Cfg.AuthSources.Add(GoodConv);
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const uint64 Seq = K.GetZones().GetLastMoveSeq();
	FHKStrikeActionInput BadConv; BadConv.AttackerSeat = 0; BadConv.BackingCardIds = { K.GetZones().GetHandCards(0)[1] };
	BadConv.TargetSeats = { 1 }; BadConv.SourceKey = TEXT("UNIMPLEMENTED_CONV"); BadConv.SourceInstanceId = 999ULL; BadConv.SourceGeneration = 1U;
	uint64 Ev = 0ULL;
	TestFalse(TEXT("未授权转化拒绝"), K.TryBeginStrike(BadConv, Ev, Err));
	const auto Before = K.GetZones().GetHandCards(0);
	const auto Discard = K.GetZones().GetDiscardPile();
	const auto Rng = K.GetRng();
	const auto Log = K.GetExecutionLog();
	TestFalse(TEXT("未授权意图拒绝"), K.TrySetStrikeIntent(BadConv, Err));
	TestEqual(TEXT("手牌不变"), K.GetZones().GetHandCards(0), Before);
	TestEqual(TEXT("弃堆不变"), K.GetZones().GetDiscardPile(), Discard);
	TestEqual(TEXT("无日志"), K.GetExecutionLog(), Log);
	for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		TestEqual(TEXT("无随机消耗"), K.GetRng().GetStreamConsumedDraws(Stream), Rng.GetStreamConsumedDraws(Stream));
	TestEqual(TEXT("拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
	TestEqual(TEXT("拒绝后不扣杀额"), K.GetStrikesUsedThisTurn(), 0);

	const auto* GoodInst = K.GetRegistry().GetAllInstances().FindByPredicate([&GoodConv](const FHKSourceInstance& V)
	{
		return V.Spec.OwnerSeat == 0 && V.Spec.SkillId == GoodConv.SkillId;
	});
	if (!TestNotNull(TEXT("合法转化来源在位"), GoodInst)) return false;
	FHKStrikeActionInput OkConv = BadConv;
	OkConv.SourceKey = GoodConv.SkillId;
	OkConv.SourceInstanceId = GoodInst->SourceInstanceId;
	OkConv.SourceGeneration = GoodInst->SourceGeneration;
	TestTrue(TEXT("合法授权转化设置并提交成功"), K.TrySetStrikeIntent(OkConv, Err) && K.TryCommitStrikeIntent(0, Ev, Err)
		&& HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("合法转化命中扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
