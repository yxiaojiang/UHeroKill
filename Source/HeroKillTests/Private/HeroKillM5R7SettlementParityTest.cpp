// 版权与工程归属：HeroKill
// 职责：对照第 25 步原断言，在新内核真实结算中复验强制加费、追加效果预检、改费、双辅印换槽、子效果预算与嵌套挂起，并补批内共享额度的正反例。
// 依赖：HeroKillLoadoutParityFixture.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行；原用例的自定义测试时点改挂真实时点，数值与断言不变。

#include "Misc/AutomationTest.h"
#include "HeroKillLoadoutParityFixture.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5R7Settlement
{
	using namespace HKLoadoutParity;
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHeroKillSealSlot SupportSlot(int32 Index, const TCHAR* Id, int32 Level = 1) { return { EHeroKillSealCategory::Support, Index, Id, Level }; }
	static FHeroKillSupportSealDefinition CostSeal(const TCHAR* SealId, const TCHAR* SkillId, const TCHAR* Param, int32 Delta)
	{
		return MakeIntSeal(SealId, SkillId, EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, Param, Delta);
	}
	static int32 UsedMatch(const FHKBattleFlowKernel& K, const TCHAR* SkillId)
	{
		const FHKSourceInstance* Inst = FindSource(K, 0, SkillId);
		return Inst ? Inst->UsedThisMatch : -1;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7MandatoryStrikeTest, "HeroKill.M5.R7.Settlement.RealStrikeMandatoryCostIsolation", HeroKillM5R7Settlement::Flags)
bool FHKM5R7MandatoryStrikeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Settlement;
	const TCHAR* BeforeId = TEXT("SKILL_S25_MAND_BEFORE_DMG");
	const TCHAR* AfterId = TEXT("SKILL_S25_MAND_AFTER_DEF");
	enum class EDefend : uint8 { Pass, Dodge, PartialDodge, RedShield };
	const auto Run = [&](EDefend Defend, bool bAddCost)
	{
		const FString Case = FString::Printf(TEXT("[应对=%d 加费=%d] "), static_cast<int32>(Defend), bAddCost ? 1 : 0);
		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2521ULL, 2521001ULL, { BeforeId, AfterId }, {}, {
			{ BeforeId, MakeSkill(BeforeId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("BeforeStrikeDamage"), TEXT("Other"), 10000, MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), 1)) },
			{ AfterId, MakeSkill(AfterId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterStrikeDefended"), TEXT("None"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)) } });
		FHeroKillDeckEntry Dodge;
		Dodge.CardId = TEXT("CARD_DODGE");
		Dodge.Suit = EHeroKillCardSuit::Diamond;
		FHeroKillCardRank::TryCreatePhysical(2, Dodge.Rank);
		Dodge.Count = 1;
		Req.Deck.Entries.Add(Dodge);
		Req.Deck.ExpectedTotalCount += 1;
		Req.Seat0Hero.SupportSealSlotCount = 2;
		Req.SupportSealsById.Add(TEXT("SEAL_ADD_BEFORE"), CostSeal(TEXT("SEAL_ADD_BEFORE"), BeforeId, TEXT("DiscardCount"), 1));
		Req.SupportSealsById.Add(TEXT("SEAL_ADD_AFTER"), CostSeal(TEXT("SEAL_ADD_AFTER"), AfterId, TEXT("DiscardCount"), 1));
		if (bAddCost) Req.Seat0Seals = { SupportSlot(0, TEXT("SEAL_ADD_BEFORE")), SupportSlot(1, TEXT("SEAL_ADD_AFTER")) };
		FHKBattleFlowStartConfig Cfg = MakeConfig(Req, false);
		if (Defend == EDefend::PartialDodge) Cfg.SeatProfiles.FindOrAdd(0).bStrikeThreeAxe = true;
		if (Defend == EDefend::RedShield) Cfg.SeatProfiles.FindOrAdd(1).bHasRedStrikeShield = true;

		FString Err;
		FHKBattleFlowKernel K;
		if (!TestTrue(Case + TEXT("真实杀夹具开局"), K.TryStart(Cfg, Err)) || !TestTrue(Case + TEXT("进入出牌阶段"), AdvanceToPlay(K, Err))) { AddError(Err); return; }
		int32 DodgeId = 0;
		for (int32 Id : K.GetZones().GetDrawPile())
		{
			if (K.GetZones().FindEntityCard(Id)->CardId == TEXT("CARD_DODGE")) DodgeId = Id;
		}
		if (!TestTrue(Case + TEXT("闪放入席 1"), K.TestOnly_MoveCardDirect(DodgeId, FHeroKillCardLocation::MakeHand(1), Err))) { AddError(Err); return; }
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		const int32 HpBefore = K.FindPlayer(1)->CurrentHp;
		const uint64 Draws = SkillDraws(K);
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.BackingCardIds = { FindCard(K, 0, TEXT("CARD_STRIKE")) };
		Strike.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(Case + TEXT("正式出杀"), HandBefore >= 2 && K.TryBeginStrike(Strike, Ev, Err))) { AddError(Err); return; }
		if (Defend != EDefend::RedShield)
		{
			if (!TestTrue(Case + TEXT("打开出闪请求"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeDodge)) return;
			FHKFlowDecisionSubmission Sub = Reply(K, Defend != EDefend::Pass);
			if (Defend != EDefend::Pass) Sub.ChosenEntityCardId = DodgeId;
			if (!TestTrue(Case + TEXT("正式响应提交成功"), K.SubmitDecision(Sub, Err))) { AddError(Err); return; }
			if (!TestTrue(Case + TEXT("余下应答放弃"), DeclineAll(K, Err))) return;
		}
		const bool bHit = Defend == EDefend::Pass || Defend == EDefend::PartialDodge;
		const bool bFullDodge = Defend == EDefend::Dodge;
		TestEqual(Case + TEXT("对局仍在进行"), K.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(Case + TEXT("伤前时点仅命中时发布一次"), K.CountFactsByMoment(EHKAtomicMoment::H02), bHit ? 1 : 0);
		TestEqual(Case + TEXT("闪避时点仅完全闪避时发布一次"), K.CountFactsByMoment(EHKAtomicMoment::A14), bFullDodge ? 1 : 0);
		const int32 BaseDamage = bHit ? 1 : 0;
		if (bAddCost)
		{
			TestEqual(Case + TEXT("席 0 只少出杀那一张"), K.GetZones().GetHandCards(0).Num(), HandBefore - 1);
			TestEqual(Case + TEXT("技能随机流零消耗"), SkillDraws(K), Draws);
			TestEqual(Case + TEXT("伤前技计次为 0"), UsedMatch(K, BeforeId), 0);
			TestEqual(Case + TEXT("被闪技计次为 0"), UsedMatch(K, AfterId), 0);
			if (bHit || bFullDodge)
			{
				TestTrue(Case + TEXT("日志记录强制加费隔离"), K.GetExecutionLog().ContainsByPredicate([&](const FString& Line)
				{
					return Line.Contains(TEXT("ListenerSkipped")) && Line.Contains(bHit ? BeforeId : AfterId) && Line.Contains(TEXT("强制触发技能"));
				}));
			}
			TestEqual(Case + TEXT("杀按原规则扣血"), K.FindPlayer(1)->CurrentHp, HpBefore - BaseDamage);
		}
		else
		{
			TestEqual(Case + TEXT("无加费时伤前增伤生效"), K.FindPlayer(1)->CurrentHp, HpBefore - (bHit ? BaseDamage + 1 : 0));
			TestEqual(Case + TEXT("无加费时仅完全闪避摸牌"), K.GetZones().GetHandCards(0).Num(), HandBefore - 1 + (bFullDodge ? 1 : 0));
			TestEqual(Case + TEXT("伤前技计次"), UsedMatch(K, BeforeId), bHit ? 1 : 0);
			TestEqual(Case + TEXT("被闪技计次"), UsedMatch(K, AfterId), bFullDodge ? 1 : 0);
		}
		TestTrue(Case + TEXT("杀结算后可继续推进阶段"), K.TryEndPlay(0, Err));
	};
	for (const EDefend Defend : { EDefend::Pass, EDefend::Dodge, EDefend::PartialDodge, EDefend::RedShield })
	{
		Run(Defend, true);
		Run(Defend, false);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7PrecheckTest, "HeroKill.M5.R7.Settlement.PrecheckAppendedEffects", HeroKillM5R7Settlement::Flags)
bool FHKM5R7PrecheckTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Settlement;
	const TCHAR* ActiveId = TEXT("SKILL_S25_PRECHECK_ACT");
	const TCHAR* OptId = TEXT("SKILL_S25_PRECHECK_OPT");
	const TCHAR* ConvertId = TEXT("SKILL_S25_PRECHECK_CONV");
	const FHeroKillEffectSpec DrawOne = MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1);
	FHeroKillSkillDefinition Active = MakeSkill(ActiveId, EHeroKillSkillTriggerMode::Active, TEXT("ActivePlayPhase"), TEXT("Self"), 5000, DrawOne);
	Active.Cost.DiscardCount = Active.CostDiscardCount = 1;
	FHeroKillSkillDefinition Opt = MakeSkill(OptId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 5000, DrawOne);
	Opt.Cost.DiscardCount = Opt.CostDiscardCount = 1;
	FHeroKillEffectSpec ConvertEffect = MakeEffect(TEXT("EFF_VIRTUAL_CARD_CONVERT"));
	ConvertEffect.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DEMO_DRAW_TWO")));
	FHeroKillSkillDefinition Convert = MakeSkill(ConvertId, EHeroKillSkillTriggerMode::Active, TEXT("ActivePlayPhase"), TEXT("Self"), 10000, ConvertEffect);
	Convert.Cost.CardCount = Convert.CostCardCount = 1;
	FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2511ULL, 2511001ULL, { ActiveId, OptId, ConvertId }, {},
		{ { ActiveId, Active }, { OptId, Opt }, { ConvertId, Convert } });
	Req.CardsById.Add(TEXT("CARD_DEMO_DRAW_TWO"), HeroKillS21TestInternal::MakeCardDef(TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardCategory::Trick,
		TEXT("Instant"), TEXT("PlayPhase"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Req.Seat0Hero.SupportSealSlotCount = 1;

	FHeroKillSupportSealDefinition Bad;
	Bad.SealId = TEXT("SUPPORT_S25_BAD_JUDGMENT");
	AddSubEffect(Bad, TEXT("BAD_JUDGMENT_ACTIVE"), ActiveId, TEXT("ActivePlayPhase"), MakeEffect(TEXT("EFF_JUDGMENT_DRAW")));
	AddSubEffect(Bad, TEXT("BAD_JUDGMENT_PASSIVE"), OptId, TEXT("OnSuccess"), MakeEffect(TEXT("EFF_JUDGMENT_DRAW")));
	Req.SupportSealsById.Add(Bad.SealId, Bad);
	FHeroKillSupportSealDefinition ConvSeal;
	ConvSeal.SealId = TEXT("SUPPORT_S25_CONV_DRAW");
	AddSubEffect(ConvSeal, TEXT("CONV_APPEND_DRAW"), ConvertId, TEXT("OnSuccess"), DrawOne);
	Req.SupportSealsById.Add(ConvSeal.SealId, ConvSeal);
	const auto AddWrongType = [&](const TCHAR* SealId, const TCHAR* Handler, const TCHAR* Param)
	{
		FHeroKillEffectSpec Effect = MakeEffect(Handler);
		Effect.Params.Add(Param, FHeroKillEffectParamValue::MakeString(TEXT("not_an_int")));
		FHeroKillSupportSealDefinition Seal;
		Seal.SealId = SealId;
		AddSubEffect(Seal, SealId, ActiveId, TEXT("OnSuccess"), Effect);
		Req.SupportSealsById.Add(SealId, Seal);
	};
	// 颜色参数齐全的判定摸牌：不能再报缺少颜色，应如实说明处理器尚未实现。
	FHeroKillEffectSpec ColoredJudgment = MakeEffect(TEXT("EFF_JUDGMENT_DRAW"));
	ColoredJudgment.Params.Add(TEXT("JudgmentColor"), FHeroKillEffectParamValue::MakeString(TEXT("Red")));
	FHeroKillSupportSealDefinition Colored;
	Colored.SealId = TEXT("SUPPORT_S25_COLORED_JUDGMENT");
	AddSubEffect(Colored, TEXT("COLORED_JUDGMENT"), ActiveId, TEXT("OnSuccess"), ColoredJudgment);
	Req.SupportSealsById.Add(Colored.SealId, Colored);
	AddWrongType(TEXT("SUPPORT_S25_BAD_DRAW_TYPE"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"));
	AddWrongType(TEXT("SUPPORT_S25_BAD_HEAL_TYPE"), TEXT("EFF_HEAL_HP"), TEXT("Heal"));
	Req.Seat0Seals = { SupportSlot(0, *Bad.SealId) };

	FString Err;
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("预检回归开局"), K.TryStart(MakeConfig(Req, false), Err)) || !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(K, Err))) { AddError(Err); return false; }
	const TArray<int32> Hand = K.GetZones().GetHandCards(0);
	const uint64 Draws = SkillDraws(K);
	const auto CheckUntouched = [&](const TCHAR* SkillId)
	{
		TestTrue(TEXT("拒绝后手牌零变更"), K.GetZones().GetHandCards(0) == Hand);
		TestEqual(TEXT("拒绝后计次为 0"), UsedMatch(K, SkillId), 0);
		TestEqual(TEXT("拒绝后随机流零消耗"), SkillDraws(K), Draws);
	};
	const auto CheckActiveRejected = [&](const TCHAR* Reason)
	{
		TestFalse(TEXT("主动技预检拒绝"), K.TryActivateActiveSkill(0, ActiveId, { Hand[0] }, 0, Err));
		TestTrue(FString::Printf(TEXT("报错含“%s”，实际：%s"), Reason, *Err), Err.Contains(Reason));
		CheckUntouched(ActiveId);
	};
	CheckActiveRejected(TEXT("红色或黑色"));
	TestTrue(TEXT("换装颜色齐全的判定摸牌辅印"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, *Colored.SealId), Err));
	CheckActiveRejected(TEXT("尚未实现"));
	TestTrue(TEXT("换装错误类型 DrawCount 辅印"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, TEXT("SUPPORT_S25_BAD_DRAW_TYPE")), Err));
	CheckActiveRejected(TEXT("DrawCount"));
	TestTrue(TEXT("换装错误类型 Heal 辅印"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, TEXT("SUPPORT_S25_BAD_HEAL_TYPE")), Err));
	CheckActiveRejected(TEXT("Heal"));

	TestTrue(TEXT("换装转化技追加摸牌辅印"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, *ConvSeal.SealId), Err));
	FHKTrickActionInput Trick;
	Trick.ActorSeat = 0;
	Trick.Kind = EHKTrickKind::NormalDraw;
	Trick.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	Trick.TargetSeats = { 0 };
	Trick.BackingCardIds = { Hand[0] };
	Trick.SourceKey = ConvertId;
	uint64 Ev = 0ULL;
	TestFalse(TEXT("转化技携带追加子效果被拒"), K.TryBeginTrick(Trick, Ev, Err));
	CheckUntouched(ConvertId);
	const FHKSourceInstance* ConvertInst = FindSource(K, 0, ConvertId);
	const TOptional<FHKEffectiveSkill> ConvertEff = Resolve(K, ConvertInst, INDEX_NONE);
	FString Reason;
	TestTrue(TEXT("报错指明转化技不支持追加子效果"), ConvertEff.IsSet()
		&& !FHKLoadoutRuntime::ValidateEffects(*ConvertEff, EHKAtomicMoment::None, Reason) && Reason.Contains(TEXT("不支持辅印追加子效果")));

	// 可选触发技：先卸坏印进入确认，确认前装回，确认时安全跳过。
	if (!TestTrue(TEXT("卸下辅印"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, TEXT("")), Err)) || !TestTrue(TEXT("触发可选技确认"), AdvanceToSkillAsk(K, Err))
		|| !TestTrue(TEXT("确认前装回坏辅印"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, *Bad.SealId), Err))) return false;
	TestTrue(TEXT("确认时安全跳过并推进"), K.SubmitDecision(Reply(K, true, { Hand[0] }), Err));
	CheckUntouched(OptId);
	TestTrue(TEXT("日志记录跳过原因"), LogHas(K, OptId, TEXT("红色或黑色")));
	TestFalse(TEXT("跳过后没有悬空请求"), K.HasOpenRequest());
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7CostTest, "HeroKill.M5.R7.Settlement.ConvertMandatoryAndOptionalCost", HeroKillM5R7Settlement::Flags)
bool FHKM5R7CostTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Settlement;
	const TCHAR* ConvertId = TEXT("SKILL_S25_CONV");
	const TCHAR* MandId = TEXT("SKILL_S25_MAND");
	const TCHAR* OptId = TEXT("SKILL_S25_OPT");
	const FHeroKillEffectSpec DrawOne = MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1);
	FHeroKillEffectSpec ConvertEffect = MakeEffect(TEXT("EFF_VIRTUAL_CARD_CONVERT"));
	ConvertEffect.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DEMO_DRAW_TWO")));
	FHeroKillSkillDefinition Convert = MakeSkill(ConvertId, EHeroKillSkillTriggerMode::Active, TEXT("ActivePlayPhase"), TEXT("Self"), 10000, ConvertEffect);
	Convert.Cost.CardCount = Convert.CostCardCount = 1;
	const FHeroKillSkillDefinition Mand = MakeSkill(MandId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("OnPhaseEnd"), TEXT("Self"), 5000, DrawOne);
	FHeroKillSkillDefinition Opt = MakeSkill(OptId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 5000, DrawOne);
	Opt.Cost.DiscardCount = Opt.CostDiscardCount = 1;
	FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2512ULL, 2512001ULL, { ConvertId, MandId, OptId }, {},
		{ { ConvertId, Convert }, { MandId, Mand }, { OptId, Opt } });
	Req.CardsById.Add(TEXT("CARD_DEMO_DRAW_TWO"), HeroKillS21TestInternal::MakeCardDef(TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardCategory::Trick,
		TEXT("Instant"), TEXT("PlayPhase"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Req.Seat0Hero.SupportSealSlotCount = 1;
	Req.SupportSealsById.Add(TEXT("SEAL_CONV_FREE"), CostSeal(TEXT("SEAL_CONV_FREE"), ConvertId, TEXT("CardCount"), -1));
	Req.SupportSealsById.Add(TEXT("SEAL_MAND_ADD"), CostSeal(TEXT("SEAL_MAND_ADD"), MandId, TEXT("DiscardCount"), 1));
	Req.SupportSealsById.Add(TEXT("SEAL_OPT_ADD"), CostSeal(TEXT("SEAL_OPT_ADD"), OptId, TEXT("DiscardCount"), 1));
	Req.Seat0Seals = { SupportSlot(0, TEXT("SEAL_CONV_FREE")) };
	FHKBattleFlowStartConfig Cfg = MakeConfig(Req, true);
	// 123 改回原定义驱动：不手填 CardEffectParamsByCardId.DrawCount=1，直接读取 LoadoutCatalog 中 CARD_DEMO_DRAW_TWO 的 DrawCount=1。
	FString Err;
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("改费回归开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
	// 1. 转化底牌由 1 减到 0（原牌定义 DrawCount=1 驱动）。
	const TArray<int32> Hand0 = K.GetZones().GetHandCards(0);
	FHKTrickActionInput Trick;
	Trick.ActorSeat = 0;
	Trick.Kind = EHKTrickKind::NormalDraw;
	Trick.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	Trick.TargetSeats = { 0 };
	Trick.SourceKey = ConvertId;
	Trick.SourceInstanceId = FindSource(K, 0, ConvertId)->SourceInstanceId;
	Trick.SourceGeneration = FindSource(K, 0, ConvertId)->SourceGeneration;
	Trick.BackingCardIds = { Hand0[0] };
	uint64 Ev = 0ULL;
	TestFalse(TEXT("减费为 0 后提交 1 张旧费用底牌被拒绝"), K.TryBeginTrick(Trick, Ev, Err));
	TestTrue(TEXT("拒绝后手牌零变更"), K.GetZones().GetHandCards(0) == Hand0);
	Trick.BackingCardIds.Reset();
	if (!TestTrue(TEXT("零底牌正式提交成功"), K.TryBeginTrick(Trick, Ev, Err)) || !TestTrue(TEXT("放弃无懈"), DeclineAll(K, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("零底牌转化按原定义摸牌手牌净 +1"), K.GetZones().GetHandCards(0).Num(), Hand0.Num() + 1);

	if (!TestTrue(TEXT("换装强制加费辅印"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, TEXT("SEAL_MAND_ADD")), Err))) return false;
	const auto* MandSource = FindSource(K, 0, MandId);
	if (!TestNotNull(TEXT("正式被动来源"), MandSource)) return false;
	const uint64 MandInstance = MandSource->SourceInstanceId;
	const uint32 MandGeneration = MandSource->SourceGeneration;
	// 2a. 空栈直接强制触发拒绝：零牌、零计次、零随机流消耗。
	{
		const TArray<int32> HandDirect = K.GetZones().GetHandCards(0);
		const uint64 DrawsDirect = SkillDraws(K);
		const auto Ids = K.TestOnly_GetNextIds();
		const auto RngBefore = K.GetBattleRng();
		TestEqual(TEXT("直接强制触发前事件栈为空"), K.TestOnly_GetFrameStackKinds().Num(), 0);
		TestFalse(TEXT("空栈直接强制触发带费技能明确拒绝"), K.TryEndPlayWithTrigger(0, MandInstance, MandGeneration, Err));
		TestTrue(TEXT("拒绝原因指明强制触发技能不支持选牌费用"), Err.Contains(TEXT("强制触发技能")));
		TestTrue(TEXT("空栈拒绝后手牌零变更"), K.GetZones().GetHandCards(0) == HandDirect);
		TestEqual(TEXT("空栈拒绝后随机流零消耗"), SkillDraws(K), DrawsDirect);
		TestEqual(TEXT("直接触发零计次"), UsedMatch(K, MandId), 0);
		TestTrue(TEXT("拒绝后不开窗不推进"), !K.HasOpenRequest() && K.GetPhase() == EHeroKillTurnPhase::Play && Ids == K.TestOnly_GetNextIds());
		for (auto Stream : { EHeroKillRngStream::Shuffle, EHeroKillRngStream::AI })
		{
			TestEqual(TEXT("其余随机流零消耗"), K.GetBattleRng().GetStreamConsumedDraws(Stream), RngBefore.GetStreamConsumedDraws(Stream));
		}
		TestEqual(TEXT("空栈拒绝后事件栈仍为空"), K.TestOnly_GetFrameStackKinds().Num(), 0);
	}

	{
		FHKBattleFlowKernel Free;
		if (!TestTrue(TEXT("无加费对照开局"), Free.TryStart(Cfg, Err))) return false;
		const auto* Src = FindSource(Free, 0, MandId);
		if (!TestTrue(TEXT("无加费同一入口可正常结束出牌"), Src && Free.TryEndPlayWithTrigger(0, Src->SourceInstanceId, Src->SourceGeneration, Err))) return false;
		TestEqual(TEXT("无加费被动只判一次"), SkillDraws(Free), 1ULL);
	}
	// 2b. 栈内强制技加费后隔离跳过；同一次阶段推进里可选技随后进入确认。
	const TArray<int32> HandMand = K.GetZones().GetHandCards(0);
	const uint64 Draws = SkillDraws(K);
	if (!TestTrue(TEXT("结束出牌触发强制时点"), K.TryEndPlay(0, Err)) || !TestTrue(TEXT("随后进入可选技确认"), IsSkillAsk(K))) return false;
	TestEqual(TEXT("栈内隔离同一实例"), FindSource(K, 0, MandId)->SourceInstanceId, MandInstance);
	TestTrue(TEXT("日志指明强制技能不支持选牌费用"), LogHas(K, MandId, TEXT("强制触发技能")));
	TestTrue(TEXT("强制技拒绝后手牌零变更"), K.GetZones().GetHandCards(0) == HandMand);
	TestEqual(TEXT("强制技拒绝后计次为 0"), UsedMatch(K, MandId), 0);
	TestEqual(TEXT("强制技拒绝后随机流零消耗"), SkillDraws(K), Draws);

	// 3. 可选技 1+1=2：交 1 张被拒且请求保留，交 2 张成功。
	if (!TestTrue(TEXT("换装可选加费辅印"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, TEXT("SEAL_OPT_ADD")), Err))) return false;
	const TArray<int32> HandOpt = K.GetZones().GetHandCards(0);
	const uint64 RequestSeq = K.GetOpenRequest().RequestSeq;
	TestFalse(TEXT("加费后仅交 1 张牌被拒绝"), K.SubmitDecision(Reply(K, true, { HandOpt[0] }), Err));
	TestTrue(TEXT("拒绝后手牌零变更且原请求仍打开"), K.GetZones().GetHandCards(0) == HandOpt && K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == RequestSeq);
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("交足 2 张费用牌确认成功"), K.SubmitDecision(Reply(K, true, { HandOpt[0], HandOpt[1] }), Err));
	TestEqual(TEXT("支付 2 张并摸 1 张后手牌净 -1"), K.GetZones().GetHandCards(0).Num(), HandOpt.Num() - 1);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7SwapTest, "HeroKill.M5.R7.Settlement.EquivalentSupportSlotSwap", HeroKillM5R7Settlement::Flags)
bool FHKM5R7SwapTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Settlement;
	static const TCHAR* const SkillId = TEXT("SKILL_S25_SWAP_ACTIVE");
	const TCHAR* AId = TEXT("SUPPORT_S25_SWAP_A");
	const TCHAR* BId = TEXT("SUPPORT_S25_SWAP_B");
	struct FSnapshot
	{
		int32 Hp = 0;
		int32 UsedTurn = 0;
		int32 UsedMatch = 0;
		uint64 Draws[3] = {};
		TArray<int32> Hand;
		TArray<int32> Paid;
		TArray<int32> Thresholds;
		TArray<FString> Log;
		TArray<FString> Conditions;
		int64 Natural = 0;
		int64 Applied = 0;
		int32 Successes = 0;
	};
	const auto Run = [&](bool bSwapped, FSnapshot& Out) -> bool
	{
		FHeroKillSkillDefinition Active = MakeSkill(SkillId, EHeroKillSkillTriggerMode::Active, TEXT("ActivePlayPhase"), TEXT("Self"), 6000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
		Active.LimitPerTurn = 1;
		Active.Cost.DiscardCount = Active.CostDiscardCount = 1;
		Active.ConditionIds = { TEXT("COND_TARGET_LEGAL") };
		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2502ULL, 2502001ULL, { SkillId }, {}, { { SkillId, Active } });
		Req.Seat0Hero.InitialHp = 2;
		Req.Seat0Hero.SupportSealSlotCount = 2;
		using EKind = EHeroKillSealModifierKind;
		using EOp = EHeroKillSealModifierOp;
		const auto AddMod = [](FHeroKillSupportSealDefinition& Seal, const TCHAR* Id, EKind Kind, EOp Op, const TCHAR* Param, int32 Value)
		{
			FHeroKillSealModifierDefinition M = MakeIntSeal(Id, SkillId, Kind, Op, Param, Value).Modifiers[0];
			M.Priority = 10;
			Seal.Modifiers.Add(M);
		};
		const auto AddCondition = [](FHeroKillSupportSealDefinition& Seal, const TCHAR* Id, EOp Op, const TCHAR* Condition, int32 Priority)
		{
			FHeroKillSealModifierDefinition M = MakeIntSeal(Id, SkillId, EKind::QuotaCostCondition, Op, TEXT("ConditionIds"), 0).Modifiers[0];
			M.Value.Type = FHeroKillSealModifierValue::EType::String;
			M.Value.StringValue = Condition;
			M.Priority = Priority;
			Seal.Modifiers.Add(M);
		};
		FHeroKillSupportSealDefinition A;
		A.SealId = AId;
		A.Levels.AddDefaulted_GetRef().Level = 1;
		AddMod(A, TEXT("MOD_A_PROB"), EKind::Probability, EOp::AddBp, TEXT("BaseProbBp"), 1500);
		AddMod(A, TEXT("MOD_A_DRAW"), EKind::NumericParam, EOp::Add, TEXT("DrawCount"), 2);
		AddMod(A, TEXT("MOD_A_LIMIT"), EKind::QuotaCostCondition, EOp::Add, TEXT("LimitPerTurn"), 1);
		AddMod(A, TEXT("MOD_A_COST"), EKind::QuotaCostCondition, EOp::Add, TEXT("DiscardCount"), 2);
		AddCondition(A, TEXT("MOD_A_REPL_COND"), EOp::ReplaceCondition, TEXT("COND_OWNER_ALIVE"), 30);
		AddCondition(A, TEXT("MOD_A_APP_COND"), EOp::AppendCondition, TEXT("COND_SOURCE_PRESENT"), 10);
		AddSubEffect(A, TEXT("MOD_A_SUB_HEAL"), SkillId, TEXT("OnSuccess"), MakeEffect(TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1), 20);
		A.Modifiers.Last().Value.SubEffect.ConditionIds.Add(TEXT("COND_OWNER_ALIVE"));
		FHeroKillSupportSealDefinition B;
		B.SealId = BId;
		B.Levels.AddDefaulted_GetRef().Level = 1;
		AddMod(B, TEXT("MOD_B_REL"), EKind::Probability, EOp::AddRelativeBp, TEXT("BaseProbBp"), 2000);
		AddMod(B, TEXT("MOD_B_DRAW"), EKind::NumericParam, EOp::Add, TEXT("DrawCount"), -1);
		AddMod(B, TEXT("MOD_B_COST"), EKind::QuotaCostCondition, EOp::Add, TEXT("DiscardCount"), -1);
		AddCondition(B, TEXT("MOD_B_REPL_COND"), EOp::ReplaceCondition, TEXT("COND_TARGET_LEGAL"), 5);
		AddCondition(B, TEXT("MOD_B_APP_COND"), EOp::AppendCondition, TEXT("COND_TARGET_LEGAL"), 5);
		AddSubEffect(B, TEXT("MOD_B_SUB_DRAW"), SkillId, TEXT("OnSuccess"), MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1), 10);
		Req.SupportSealsById.Add(AId, A);
		Req.SupportSealsById.Add(BId, B);
		Req.Seat0Seals = { SupportSlot(0, bSwapped ? BId : AId), SupportSlot(1, bSwapped ? AId : BId) };

		FString Err;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("等价辅槽开局"), K.TryStart(MakeConfig(Req, false), Err)) || !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(K, Err))) { AddError(Err); return false; }
		const TOptional<FHKEffectiveSkill> Eff = Resolve(K, FindSource(K, 0, SkillId), 0);
		if (!TestTrue(TEXT("求得有效定义"), Eff.IsSet())) return false;
		Out.Conditions = Eff->Definition.ConditionIds;
		TestFalse(TEXT("净费用 2 时仅交 1 张牌应被拒绝"), K.TryActivateActiveSkill(0, SkillId, { K.GetZones().GetHandCards(0)[0] }, 0, Err));
		for (int32 Use = 0; Use < 2; ++Use)
		{
			const TArray<int32> Hand = K.GetZones().GetHandCards(0);
			const int32 HpBefore = K.FindPlayer(0)->CurrentHp;
			if (!TestTrue(TEXT("有至少 2 张牌支付"), Hand.Num() >= 2)) return false;
			if (!TestTrue(TEXT("正式发动主动技"), K.TryActivateActiveSkill(0, SkillId, { Hand[0], Hand[1] }, 0, Err))) { AddError(Err); return false; }
			Out.Paid.Append({ Hand[0], Hand[1] });
			for (int32 i = 0; i < 2; ++i)
			{
				TestTrue(TEXT("支付牌进入弃牌堆"), K.GetZones().FindEntityCard(Hand[i])->Location == FHeroKillCardLocation::MakeDiscardPile());
			}
			const FHKProbJudgmentRecord& Rec = K.GetProbabilityRuntime().GetRecords().Last();
			Out.Thresholds.Add(Rec.FinalThreshold);
			Out.Successes += Rec.bSuccess ? 1 : 0;
			TestEqual(TEXT("体力：成功 +1，失败不变"), K.FindPlayer(0)->CurrentHp, HpBefore + (Rec.bSuccess ? 1 : 0));
			TestEqual(TEXT("手牌：成功 -2+3+1，失败 -2"), K.GetZones().GetHandCards(0).Num(), Hand.Num() + (Rec.bSuccess ? 2 : -2));
			TestEqual(TEXT("成功时恰好执行两条追加效果"), LogLines(K, TEXT(":Appended=")).Num(), Out.Successes * 2);
		}
		const TArray<int32> Hand = K.GetZones().GetHandCards(0);
		TestFalse(TEXT("第 3 次超过限次 2 应被拒绝"), K.TryActivateActiveSkill(0, SkillId, Hand.Num() >= 2 ? TArray<int32>{ Hand[0], Hand[1] } : Hand, 0, Err));
		TestTrue(TEXT("第 3 次拒绝原因是次数用尽"), Err.Contains(TEXT("次数")));
		Out.Hp = K.FindPlayer(0)->CurrentHp;
		Out.Hand = Hand;
		Out.UsedTurn = FindSource(K, 0, SkillId)->UsedThisTurn;
		Out.UsedMatch = FindSource(K, 0, SkillId)->UsedThisMatch;
		Out.Draws[0] = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		Out.Draws[1] = SkillDraws(K);
		Out.Draws[2] = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		Out.Log = K.GetExecutionLog();
		Out.Natural = SumFunnel(K).NaturalJudgments;
		Out.Applied = SumFunnel(K).EffectsApplied;
		return true;
	};
	FSnapshot N;
	FSnapshot S;
	if (!Run(false, N) || !Run(true, S)) return false;
	TestTrue(TEXT("两次阈值均为 (6000+1500)*1.2=9000"), N.Thresholds == TArray<int32>({ 9000, 9000 }));
	TestTrue(TEXT("条件替换决胜与追加顺序准确"), N.Conditions == TArray<FString>({ TEXT("COND_OWNER_ALIVE"), TEXT("COND_SOURCE_PRESENT"), TEXT("COND_TARGET_LEGAL") }));
	const TArray<FString> Subs = N.Log.FilterByPredicate([](const FString& Line) { return Line.Contains(TEXT(":Appended=")); });
	TestTrue(TEXT("高优回血先于低优摸牌"), Subs.Num() >= 2 && Subs[0].Contains(TEXT("MOD_A_SUB_HEAL")) && Subs[1].Contains(TEXT("MOD_B_SUB_DRAW")));
	TestEqual(TEXT("两次发动限次均落账"), N.UsedTurn, 2);
	TestEqual(TEXT("自然分母为 2"), N.Natural, 2LL);
	TestTrue(TEXT("至少一次自然成功"), N.Successes >= 1);
	TestTrue(TEXT("换槽后体力、手牌与支付牌零差异"), S.Hp == N.Hp && S.Hand == N.Hand && S.Paid == N.Paid);
	TestTrue(TEXT("换槽后计次零差异"), S.UsedTurn == N.UsedTurn && S.UsedMatch == N.UsedMatch);
	TestTrue(TEXT("换槽后三条随机流零差异"), S.Draws[0] == N.Draws[0] && S.Draws[1] == N.Draws[1] && S.Draws[2] == N.Draws[2]);
	TestTrue(TEXT("换槽后阈值与条件零差异"), S.Thresholds == N.Thresholds && S.Conditions == N.Conditions);
	TestTrue(TEXT("换槽后统计零差异"), S.Natural == N.Natural && S.Applied == N.Applied && S.Successes == N.Successes);
	TestTrue(TEXT("换槽后执行日志（含判定流水与追加顺序）逐行一致"), S.Log == N.Log);

	// 同名辅印：Merge 取高等级 7500，Independent 按稳定键决胜 5500，换槽后判定流水一致。
	for (const EHeroKillSameNameConflictPolicy Policy : { EHeroKillSameNameConflictPolicy::Merge, EHeroKillSameNameConflictPolicy::Independent })
	{
		const TCHAR* DupSkill = TEXT("SKILL_S25_DUP_SWAP");
		FHeroKillSupportSealDefinition Dup = MakeIntSeal(TEXT("DUP_OVR"), DupSkill, EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::Override, TEXT("BaseProbBp"), 5500);
		Dup.SealId = TEXT("SUPPORT_S25_DUP_SWAP");
		Dup.DuplicatePolicy = Policy;
		Dup.MaxLevel = 2;
		Dup.Modifiers[0].Priority = 10;
		FHeroKillSealLevelDefinition& Lv2 = Dup.Levels.AddDefaulted_GetRef();
		Lv2.Level = 2;
		Lv2.Parameters.Add(TEXT("DUP_OVR"), FHeroKillEffectParamValue::MakeInt(7500));
		TArray<FString> FirstLog;
		for (const bool bSwap : { false, true })
		{
			FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2505ULL, 2505001ULL, { DupSkill }, {},
				{ { DupSkill, MakeSkill(DupSkill, EHeroKillSkillTriggerMode::Active, TEXT("ActivePlayPhase"), TEXT("Self"), 3000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)) } });
			Req.Seat0Hero.SupportSealSlotCount = 2;
			Req.SupportSealsById.Add(Dup.SealId, Dup);
			Req.Seat0Seals = { SupportSlot(0, *Dup.SealId, bSwap ? 2 : 1), SupportSlot(1, *Dup.SealId, bSwap ? 1 : 2) };
			FString Err;
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("同名策略开局"), K.TryStart(MakeConfig(Req, true), Err)) || !TestTrue(TEXT("真实发动"), K.TryActivateActiveSkill(0, DupSkill, {}, 0, Err))) { AddError(Err); return false; }
			const FHKProbJudgmentRecord& Rec = K.GetProbabilityRuntime().GetRecords().Last();
			TestEqual(TEXT("同名策略阈值"), Rec.FinalThreshold, Policy == EHeroKillSameNameConflictPolicy::Merge ? 7500 : 5500);
			if (bSwap) TestTrue(TEXT("同名策略换槽流水一致"), Rec.LockedModifierLog == FirstLog);
			else FirstLog = Rec.LockedModifierLog;
		}
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7BudgetTest, "HeroKill.M5.R7.Settlement.AppendedBudgetAndNestedSuspend", HeroKillM5R7Settlement::Flags)
bool FHKM5R7BudgetTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Settlement;
	FString Err;
	const FHeroKillEffectSpec DrawOne = MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1);
	const FHeroKillEffectSpec HealOne = MakeEffect(TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1);
	// 1 个技能帧加 2 条追加效果：预算 3 全部完成，预算 2 时第二条零提交。
	for (const int32 Budget : { 3, 2 })
	{
		const TCHAR* SkillId = TEXT("SKILL_S25_BUDGET");
		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2513ULL, 2513001ULL, { SkillId }, {},
			{ { SkillId, MakeSkill(SkillId, EHeroKillSkillTriggerMode::Active, TEXT("ActivePlayPhase"), TEXT("Self"), 10000, DrawOne) } });
		Req.Seat0Hero.InitialHp = 2;
		Req.Seat0Hero.SupportSealSlotCount = 1;
		FHeroKillSupportSealDefinition Seal;
		Seal.SealId = TEXT("SUPPORT_S25_TWO_SUBS");
		AddSubEffect(Seal, TEXT("SUB_HIGH_HEAL"), SkillId, TEXT("OnSuccess"), HealOne, 20);
		AddSubEffect(Seal, TEXT("SUB_LOW_DRAW"), SkillId, TEXT("OnSuccess"), MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2), 10);
		Req.SupportSealsById.Add(Seal.SealId, Seal);
		Req.Seat0Seals = { SupportSlot(0, *Seal.SealId) };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("预算夹具开局"), K.TryStart(MakeConfig(Req, true), Err)) || !TestTrue(TEXT("设定根预算"), K.TestOnly_SetMaxRootBudget(Budget, Err))) { AddError(Err); return false; }
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		const bool bEnough = Budget == 3;
		TestEqual(TEXT("预算 3 成功，预算 2 被拦截"), K.TryActivateActiveSkill(0, SkillId, {}, 0, Err), bEnough);
		TestEqual(TEXT("终局状态"), K.GetOutcome(), bEnough ? EHKBattleOutcome::InProgress : EHKBattleOutcome::Faulted);
		TestEqual(TEXT("预算诊断"), K.GetDiagnostic().Code, bEnough ? EHKFaultCode::None : EHKFaultCode::BudgetExceeded);
		TestEqual(TEXT("主摸 1，第二条追加仅预算足够时摸 2"), K.GetZones().GetHandCards(0).Num(), HandBefore + (bEnough ? 3 : 1));
		TestEqual(TEXT("第一条回血均已完成"), K.FindPlayer(0)->CurrentHp, 3);
		const TArray<FString> Subs = LogLines(K, TEXT(":Appended="));
		TestEqual(TEXT("追加子效果轨迹条数"), Subs.Num(), bEnough ? 2 : 1);
		if (Subs.Num() >= 1) TestTrue(TEXT("高优回血子项 SUB_HIGH_HEAL 在前"), Subs[0].Contains(TEXT("SUB_HIGH_HEAL")));
		if (bEnough && Subs.Num() >= 2)
		{
			TestTrue(TEXT("低优摸牌子项 SUB_LOW_DRAW 在后"), Subs[1].Contains(TEXT("SUB_LOW_DRAW")));
		}
		if (!bEnough)
		{
			const FHKFlowDiagnostic& Diag = K.GetDiagnostic();
			TestTrue(TEXT("预算超限诊断快照有效"), Diag.bValid);
			TestEqual(TEXT("预算快照记录已用 2"), Diag.UsedBudget, 2);
			TestEqual(TEXT("预算快照记录上限 2"), Diag.MaxBudget, 2);
			TestEqual(TEXT("预算快照来源为追加效果"), Diag.LastSource, FString(TEXT("LoadoutAppendedEffect")));
			TestTrue(TEXT("预算快照原因定位第二子项 SUB_LOW_DRAW"), Diag.Reason.Contains(TEXT("SUB_LOW_DRAW")));
			TestTrue(TEXT("预算快照记录根事件号与对局种子"), Diag.RootEventId > 0ULL && Diag.BattleSeed == 2513001ULL);
		}
	}

	// 父技主效果回血，触发可选子技挂起；恢复后才执行父技追加摸牌。原例用 EFF_TRIGGER_TIMING 开子时点，这里改用真实回复时点。
	const auto Nested = [&](int32 Budget, bool bAccept, bool bEnough) -> bool
	{
		const TCHAR* ParentId = TEXT("SKILL_S25_NESTED_PARENT");
		const TCHAR* ChildId = TEXT("SKILL_S25_NESTED_CHILD");
		FHeroKillSkillDefinition Child = MakeSkill(ChildId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnRecover"), TEXT("Self"), 10000, HealOne);
		Child.LimitPerTurn = 1;
		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2523ULL, 2523001ULL, { ParentId, ChildId }, {},
			{ { ParentId, MakeSkill(ParentId, EHeroKillSkillTriggerMode::Active, TEXT("ActivePlayPhase"), TEXT("Self"), 10000, HealOne) }, { ChildId, Child } });
		Req.Seat0Hero.InitialHp = 2;
		Req.Seat0Hero.SupportSealSlotCount = 1;
		FHeroKillSupportSealDefinition Seal;
		Seal.SealId = TEXT("SUPPORT_S25_NESTED_SUB");
		AddSubEffect(Seal, TEXT("SUB_AFTER_NESTED_DRAW"), ParentId, TEXT("OnSuccess"), DrawOne);
		Req.SupportSealsById.Add(Seal.SealId, Seal);
		Req.Seat0Seals = { SupportSlot(0, *Seal.SealId) };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("嵌套夹具开局"), K.TryStart(MakeConfig(Req, true), Err)) || !TestTrue(TEXT("设定根预算"), K.TestOnly_SetMaxRootBudget(Budget, Err))) { AddError(Err); return false; }
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		if (!TestTrue(TEXT("父技提交后在子技处挂起"), K.TryActivateActiveSkill(0, ParentId, {}, 0, Err) && IsSkillAsk(K))) { AddError(Err); return false; }
		TestEqual(TEXT("栈内只有父帧与子窗口"), K.TestOnly_GetFrameStackKinds().Num(), 2);
		TestEqual(TEXT("挂起期间追加摸牌不提前执行"), K.GetZones().GetHandCards(0).Num(), HandBefore);
		TestTrue(TEXT("挂起期间没有追加轨迹"), LogLines(K, TEXT(":Appended=")).IsEmpty());
		const FHKAtomicFactRecord* ParentHeal = K.GetPublishedFacts().FindByPredicate([](const FHKAtomicFactRecord& F) { return F.Moment == EHKAtomicMoment::H15; });
		if (!TestNotNull(TEXT("父技回复事实已发布"), ParentHeal)) return false;
		const uint64 ParentEvent = ParentHeal->ParentEventId;
		const uint64 HealEvent = ParentHeal->EventId;
		const int32 FactCount = K.GetPublishedFacts().Num();
		TestEqual(TEXT("恢复后的提交结果"), K.SubmitDecision(Reply(K, bAccept), Err), bEnough);
		TestEqual(TEXT("子技回血"), K.FindPlayer(0)->CurrentHp, bAccept ? 4 : 3);
		TestEqual(TEXT("父技追加摸牌"), K.GetZones().GetHandCards(0).Num(), HandBefore + (bEnough ? 1 : 0));
		TestEqual(TEXT("预算诊断"), K.GetDiagnostic().Code, bEnough ? EHKFaultCode::None : EHKFaultCode::BudgetExceeded);
		if (bEnough)
		{
			TestEqual(TEXT("恢复后事件栈清空"), K.TestOnly_GetFrameStackKinds().Num(), 0);
			TestFalse(TEXT("恢复后无残留子结果与开放请求"), K.TestOnly_HasPendingChildResult() || K.HasOpenRequest());
			TestEqual(TEXT("父技只计次一次，未重复执行"), UsedMatch(K, ParentId), 1);
			const TArray<FString> Effects = LogLines(K, TEXT("LoadoutEffect:"));
			TestTrue(TEXT("父生效轨迹完整：父主效果→子效果→父追加"), Effects.Num() == (bAccept ? 3 : 2)
				&& Effects[0].Contains(ParentId) && Effects[0].Contains(TEXT("EFF_HEAL_HP"))
				&& (!bAccept || Effects[1].Contains(ChildId))
				&& Effects.Last().Contains(TEXT("SUB_AFTER_NESTED_DRAW")));
			TestEqual(TEXT("子结果单次消费：父追加只执行 1 次"), LogLines(K, TEXT("SUB_AFTER_NESTED_DRAW")).Num(), 1);
			const FHKAtomicFactRecord* AppendedDraw = nullptr;
			for (int32 i = FactCount; i < K.GetPublishedFacts().Num(); ++i)
			{
				if (K.GetPublishedFacts()[i].Moment == EHKAtomicMoment::D05) AppendedDraw = &K.GetPublishedFacts()[i];
			}
			if (TestNotNull(TEXT("追加摸牌事实"), AppendedDraw))
			{
				TestEqual(TEXT("追加摸牌挂在原父事件下"), AppendedDraw->ParentEventId, ParentEvent);
				TestNotEqual(TEXT("追加摸牌父事件不是嵌套子事件"), AppendedDraw->ParentEventId, HealEvent);
				TestEqual(TEXT("追加摸牌归属同一根事件"), AppendedDraw->RootEventId, ParentHeal->RootEventId);
				TestTrue(TEXT("追加摸牌事件号晚于嵌套子事件"), AppendedDraw->EventId > HealEvent);
			}
		}
		else
		{
			const FHKFlowDiagnostic& Diag = K.GetDiagnostic();
			TestEqual(TEXT("跨响应预算超限终局为 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
			TestTrue(TEXT("跨响应预算超限快照有效"), Diag.bValid);
			TestEqual(TEXT("跨响应预算快照已用 2"), Diag.UsedBudget, 2);
			TestEqual(TEXT("跨响应预算快照上限 2"), Diag.MaxBudget, 2);
			TestEqual(TEXT("跨响应预算快照来源为追加效果"), Diag.LastSource, FString(TEXT("LoadoutAppendedEffect")));
			TestTrue(TEXT("跨响应预算快照指明父追加子项"), Diag.Reason.Contains(TEXT("SUB_AFTER_NESTED_DRAW")));
			TestTrue(TEXT("跨响应预算快照保留根事件号"), Diag.RootEventId > 0ULL);
		}
		return true;
	};
	// 父帧 1、子窗口 1、追加 1，共 3 格；接受与放弃两种情况都不额外占用。
	return Nested(3, true, true) && Nested(3, false, true) && Nested(2, false, false) && !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7SharedQuotaTest, "HeroKill.M5.R7.Probability.PerOpportunityQuotaLock", HeroKillM5R7Settlement::Flags)
bool FHKM5R7SharedQuotaTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Settlement;
	struct FCase
	{
		const TCHAR* Name;
		bool bShared;      // 贪与吸血是否共用同一实例
		int32 Limit;
		int32 Base;
		EHeroKillPermyriadForce Force;
		int32 Records;
		int32 Used;        // 贪所在实例的使用次数
		int32 HandDelta;
		int32 Hp;
		int64 Natural;
	};
	const FCase Cases[] = {
		{ TEXT("共享限次 1"), true, 1, 9999, EHeroKillPermyriadForce::None, 1, 1, 0, 3, 1 },
		{ TEXT("共享限次 2"), true, 2, 9999, EHeroKillPermyriadForce::None, 2, 2, 0, 4, 2 },
		{ TEXT("各自限次 1 互不影响"), false, 1, 9999, EHeroKillPermyriadForce::None, 2, 1, 0, 4, 2 },
		{ TEXT("自然失败也占用额度"), true, 1, 1, EHeroKillPermyriadForce::None, 1, 1, -1, 3, 1 },
		{ TEXT("强制失败占用额度但不入自然分母"), true, 1, 5000, EHeroKillPermyriadForce::Fail, 1, 1, -1, 3, 0 },
	};
	for (const FCase& Case : Cases)
	{
		const FString Tag = FString::Printf(TEXT("[%s] "), Case.Name);
		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8840ULL, 8840ULL, {}, {}, {});
		Req.Seat0Hero.InitialHp = 3;
		FHKBattleFlowStartConfig Cfg = MakeConfig(Req, true);
		for (int32 i = 0; i < 2; ++i)
		{
			FHKSourceRegistrationSpec Auth;
			Auth.OwnerSeat = 0;
			Auth.SkillId = i == 0 ? TEXT("SK_QUOTA_A") : TEXT("SK_QUOTA_B");
			Auth.HandlerId = Auth.SkillId;
			Auth.Channel = EHKSourceChannel::ProbModifier;
			Auth.LimitPerTurn = Case.Limit;
			Cfg.AuthSources.Add(Auth);
		}
		FString Err;
		FHKBattleFlowKernel K;
		if (!TestTrue(Tag + TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
		uint64 FirstId = 0ULL;
		for (int32 i = 0; i < 2; ++i)
		{
			const FString SkillId = (Case.bShared || i == 0) ? TEXT("SK_QUOTA_A") : TEXT("SK_QUOTA_B");
			const FHKSourceInstance* Inst = K.GetRegistry().GetAllInstances().FindByPredicate([&](const FHKSourceInstance& Item) { return Item.Spec.SkillId == SkillId; });
			FHKProbSourceSpec P;
			P.OwnerSeat = 0;
			P.SkillId = SkillId;
			P.HookKind = i == 0 ? EHKProbHookKind::StrikeGreed : EHKProbHookKind::Leech;
			P.UnitKind = EHKProbUnitGranularity::PerTargetItem;
			P.BasePermyriad = Case.Base;
			P.Force = Case.Force;
			P.SourceInstanceId = Inst->SourceInstanceId;
			P.SourceGeneration = Inst->SourceGeneration;
			P.HandlerIndex = i;
			uint64 Id = 0ULL;
			uint32 Gen = 0U;
			if (!TestTrue(Tag + TEXT("登记概率来源"), K.TryRegisterCombatProbSource(P, Id, Gen, Err))) { AddError(Err); return false; }
			if (i == 0) FirstId = Id;
		}
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.BackingCardIds = { FindCard(K, 0, TEXT("CARD_STRIKE")) };
		Strike.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(Tag + TEXT("出杀并放弃应答"), K.TryBeginStrike(Strike, Ev, Err) && DeclineAll(K, Err))) { AddError(Err); return false; }
		TestEqual(Tag + TEXT("判定记录数"), K.GetProbabilityRuntime().GetRecords().Num(), Case.Records);
		TestEqual(Tag + TEXT("实例扣次"), K.GetRegistry().FindInstance(FirstId)->UsedThisTurn, Case.Used);
		TestEqual(Tag + TEXT("手牌变化"), K.GetZones().GetHandCards(0).Num() - HandBefore, Case.HandDelta);
		TestEqual(Tag + TEXT("体力"), K.FindPlayer(0)->CurrentHp, Case.Hp);
		TestEqual(Tag + TEXT("自然分母"), static_cast<int64>(SumFunnel(K).NaturalJudgments), Case.Natural);
	}
	return !HasAnyErrors();
}

#endif
