// 版权与工程归属：HeroKill
// 职责：覆盖 Step 25 第 1 轮审核整改项（S25-R1-01 至 S25-R1-04）：追加效果预检、转化/强制/可选改费、子事件预算、距离/目标数数值消费与诊断。
// 依赖：对局核心、印槽装配、技能执行器、转化与装备结算、共用 S21 测试夹具。
// 生命周期边界：仅在 Editor 无头自动化测试内运行，严格校验拒绝/预算超限时的零副作用与确定性轨迹。

#include "Misc/AutomationTest.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Skills/HeroKillSkillEffects.h"
#include "HeroKillS21Fixture.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25PrecheckAppendedEffectsTest, "HeroKill.S25.Seals.PrecheckAppendedEffectsAndTimings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS25PrecheckAppendedEffectsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	const TCHAR* ActiveId = TEXT("SKILL_S25_PRECHECK_ACT");
	const TCHAR* OptPassiveId = TEXT("SKILL_S25_PRECHECK_OPT");
	const TCHAR* ConvertId = TEXT("SKILL_S25_PRECHECK_CONV");
	const TCHAR* BadSubSealId = TEXT("SUPPORT_S25_BAD_JUDGMENT");
	const TCHAR* ConvSubSealId = TEXT("SUPPORT_S25_CONV_DRAW");
	const TCHAR* BadDrawTypeSealId = TEXT("SUPPORT_S25_BAD_DRAW_TYPE");
	const TCHAR* BadHealTypeSealId = TEXT("SUPPORT_S25_BAD_HEAL_TYPE");

	FHeroKillSkillDefinition Active;
	Active.SkillId = ActiveId;
	Active.Name = TEXT("主动预检技");
	Active.SourceCategory = EHeroKillSkillDefSource::Innate;
	Active.TriggerMode = EHeroKillSkillTriggerMode::Active;
	Active.TargetRule = TEXT("Self");
	Active.BaseProbBp = 5000;
	Active.Cost.DiscardCount = Active.CostDiscardCount = 1;
	FHeroKillEffectSpec Draw;
	Draw.HandlerId = TEXT("EFF_DRAW_CARDS");
	Draw.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
	Active.Effects.Add(Draw);

	FHeroKillSkillDefinition OptPassive = Active;
	OptPassive.SkillId = OptPassiveId;
	OptPassive.Name = TEXT("被动确认预检技");
	OptPassive.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	OptPassive.ListenTiming = TEXT("OnS25Precheck");
	OptPassive.bAskBeforeRoll = true;

	FHeroKillSkillDefinition Convert;
	Convert.SkillId = ConvertId;
	Convert.Name = TEXT("转化追加预检技");
	Convert.SourceCategory = EHeroKillSkillDefSource::Innate;
	Convert.TriggerMode = EHeroKillSkillTriggerMode::Active;
	Convert.TargetRule = TEXT("Self");
	Convert.BaseProbBp = 10000;
	Convert.Cost.CardCount = Convert.CostCardCount = 1;
	FHeroKillEffectSpec ConvEff;
	ConvEff.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
	ConvEff.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
	Convert.Effects.Add(ConvEff);

	FHeroKillBattleStartRequest Req = MakeBaseRequest(2511ULL, 2511001ULL,
		{ ActiveId, OptPassiveId, ConvertId }, {}, { { ActiveId, Active }, { OptPassiveId, OptPassive }, { ConvertId, Convert } });
	Req.Seat0Hero.SupportSealSlotCount = 1;

	// 辅印追加缺 JudgmentColor 参数的 EFF_JUDGMENT_DRAW，其中主动技显式声明 ActivePlayPhase 时点。
	FHeroKillSupportSealDefinition BadSeal;
	BadSeal.SealId = BadSubSealId;
	BadSeal.Levels.AddDefaulted_GetRef().Level = 1;
	{
		FHeroKillSealModifierDefinition& M = BadSeal.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = TEXT("BAD_JUDGMENT_ACTIVE");
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = ActiveId;
		M.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
		M.Op = EHeroKillSealModifierOp::AppendEffect;
		M.Parameter = TEXT("Effects");
		M.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		M.Value.SubEffect.TriggerTiming = TEXT("ActivePlayPhase");
		M.Value.SubEffect.Effect.HandlerId = TEXT("EFF_JUDGMENT_DRAW");
	}
	{
		FHeroKillSealModifierDefinition& M = BadSeal.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = TEXT("BAD_JUDGMENT_PASSIVE");
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = OptPassiveId;
		M.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
		M.Op = EHeroKillSealModifierOp::AppendEffect;
		M.Parameter = TEXT("Effects");
		M.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		M.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
		M.Value.SubEffect.Effect.HandlerId = TEXT("EFF_JUDGMENT_DRAW");
	}
	Req.SupportSealsById.Add(BadSubSealId, BadSeal);
	// 转化技附加合法 OnSuccess EFF_DRAW_CARDS：预检应明确拦截，不允许静默忽略。
	{
		FHeroKillSupportSealDefinition S;
		S.SealId = ConvSubSealId;
		S.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition& M = S.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = TEXT("CONV_APPEND_DRAW");
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = ConvertId;
		M.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
		M.Op = EHeroKillSealModifierOp::AppendEffect;
		M.Parameter = TEXT("Effects");
		M.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		M.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
		M.Value.SubEffect.Effect.HandlerId = TEXT("EFF_DRAW_CARDS");
		M.Value.SubEffect.Effect.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		Req.SupportSealsById.Add(ConvSubSealId, S);
	}
	// 追加摸牌与回复显式传入错误类型参数（字符串而非整数）：提交前预检应明确拒绝。
	auto MakeBadParamSeal = [&](const TCHAR* SealId, const TCHAR* HandlerId, const TCHAR* ParamKey)
	{
		FHeroKillSupportSealDefinition S;
		S.SealId = SealId;
		S.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition& M = S.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = SealId;
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = ActiveId;
		M.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
		M.Op = EHeroKillSealModifierOp::AppendEffect;
		M.Parameter = TEXT("Effects");
		M.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		M.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
		M.Value.SubEffect.Effect.HandlerId = HandlerId;
		M.Value.SubEffect.Effect.Params.Add(ParamKey, FHeroKillEffectParamValue::MakeString(TEXT("not_an_int")));
		return S;
	};
	Req.SupportSealsById.Add(BadDrawTypeSealId, MakeBadParamSeal(BadDrawTypeSealId, TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount")));
	Req.SupportSealsById.Add(BadHealTypeSealId, MakeBadParamSeal(BadHealTypeSealId, TEXT("EFF_HEAL_HP"), TEXT("Heal")));
	Req.Seat0Seals = { { EHeroKillSealCategory::Support, 0, BadSubSealId, 1 } };

	FHeroKillBattle Battle;
	FString Error;
	FHeroKillSealSlotError SlotError;
	if (!TestTrue(TEXT("预检回归开局"), Battle.TryStart(Req, Error))
		|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error)))
	{
		return false;
	}

	const uint64 ActiveInst = FindInstId(Battle, 0, ActiveId);
	const uint64 PassiveInst = FindInstId(Battle, 0, OptPassiveId);
	const TArray<int32> HandBefore = Battle.GetZones().GetHandCards(0);
	const uint64 DrawsBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);

	// 1. 主动技意图阶段即拦截缺参数的 ActivePlayPhase 追加子效果，零费用/计次/随机流消耗。
	TestFalse(TEXT("主动意图预检拦截缺参 EFF_JUDGMENT_DRAW"),
		Battle.TrySetActiveSkillIntent(0, ActiveInst, { HandBefore[0] }, 0, Error));
	TestTrue(TEXT("报错指明判定摸牌缺少颜色"), Error.Contains(TEXT("红色或黑色")));
	TestTrue(TEXT("主动预检拒绝后手牌零变更"), Battle.GetZones().GetHandCards(0) == HandBefore);
	TestEqual(TEXT("主动预检拒绝后计次为 0"), Battle.GetSkillRegistry().Find(ActiveInst)->UsedThisMatch, 0);
	TestEqual(TEXT("主动预检拒绝后随机流零消耗"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsBefore);

	// 2. 被动可选技先卸下坏辅印进入确认等待，确认前装回坏辅印，确认重验应安全跳过且零消耗。
	if (!TestTrue(TEXT("卸下坏辅印"), Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, FString(), 1 }, SlotError))
		|| !TestTrue(TEXT("触发被动进入确认"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnS25Precheck"), true, 0, {}, Error))
		|| !TestTrue(TEXT("确认前装回坏辅印"), Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, BadSubSealId, 1 }, SlotError)))
	{
		return false;
	}
	const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
	if (!TestNotNull(TEXT("存在待确认请求"), Open)) return false;
	FHeroKillResponse Resp;
	Resp.BattleId = Battle.GetBattleId();
	Resp.RequestSeq = Open->RequestSeq;
	Resp.ResponderSeat = Open->ResponderSeat;
	Resp.Kind = Open->Kind;
	Resp.ChosenAction = TEXT("Activate");
	Resp.CostEntityCardIds.Add(HandBefore[0]);
	TestTrue(TEXT("确认时因追加效果非法安全跳过并推进队列"), Battle.TrySubmitResponse(Resp, Error));
	TestTrue(TEXT("被动跳过后手牌零变更"), Battle.GetZones().GetHandCards(0) == HandBefore);
	TestEqual(TEXT("被动跳过后计次为 0"), Battle.GetSkillRegistry().Find(PassiveInst)->UsedThisMatch, 0);
	TestEqual(TEXT("被动跳过后随机流零消耗"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsBefore);
	TestTrue(TEXT("日志记录了跳过原因"), Battle.GetSkillExecutionLog().ContainsByPredicate([PassiveInst](const FHeroKillSkillExecutionRecord& R)
	{
		return R.StableInstanceId == PassiveInst && R.bSkipped && R.SkipReason.Contains(TEXT("红色或黑色"));
	}));

	// 3. 转化技附加合法 OnSuccess EFF_DRAW_CARDS：在正式主动意图入口即被明确拒绝且零消耗。
	const uint64 ConvertInst = FindInstId(Battle, 0, ConvertId);
	if (!TestTrue(TEXT("换装转化技追加摸牌辅印"),
		Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, ConvSubSealId, 1 }, SlotError))) return false;
	TestFalse(TEXT("转化技携带追加子效果在意图预检即拦截"),
		Battle.TrySetActiveSkillIntent(0, ConvertInst, { HandBefore[0] }, 0, Error));
	TestTrue(TEXT("报错指明转化技不支持追加子效果"), Error.Contains(TEXT("不支持辅印追加子效果")));
	TestTrue(TEXT("转化拦截后手牌零变更"), Battle.GetZones().GetHandCards(0) == HandBefore);
	TestEqual(TEXT("转化拦截后计次为 0"), Battle.GetSkillRegistry().Find(ConvertInst)->UsedThisMatch, 0);
	TestEqual(TEXT("转化拦截后随机流零消耗"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsBefore);

	// 4. 追加摸牌/回复显式传入错误类型参数：在正式主动意图入口即被拦截且零消耗。
	if (!TestTrue(TEXT("换装错误类型 DrawCount 辅印"),
		Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, BadDrawTypeSealId, 1 }, SlotError))) return false;
	TestFalse(TEXT("错误类型 DrawCount 被预检拦截"),
		Battle.TrySetActiveSkillIntent(0, ActiveInst, { HandBefore[0] }, 0, Error));
	TestTrue(TEXT("报错指明 DrawCount 必须为非负整数"), Error.Contains(TEXT("DrawCount")));
	if (!TestTrue(TEXT("换装错误类型 Heal 辅印"),
		Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, BadHealTypeSealId, 1 }, SlotError))) return false;
	TestFalse(TEXT("错误类型 Heal 被预检拦截"),
		Battle.TrySetActiveSkillIntent(0, ActiveInst, { HandBefore[0] }, 0, Error));
	TestTrue(TEXT("报错指明 Heal 必须为非负整数"), Error.Contains(TEXT("Heal")));
	TestTrue(TEXT("错误参数拦截后手牌零变更"), Battle.GetZones().GetHandCards(0) == HandBefore);
	TestEqual(TEXT("错误参数拦截后计次为 0"), Battle.GetSkillRegistry().Find(ActiveInst)->UsedThisMatch, 0);
	TestEqual(TEXT("错误参数拦截后随机流零消耗"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsBefore);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25CostModificationTest, "HeroKill.S25.Seals.CostModificationAcrossConvertAndTriggers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS25CostModificationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	const TCHAR* ConvertId = TEXT("SKILL_S25_CONVERT");
	const TCHAR* MandId = TEXT("SKILL_S25_MAND_COST");
	const TCHAR* OptId = TEXT("SKILL_S25_OPT_COST");

	FHeroKillSkillDefinition Convert;
	Convert.SkillId = ConvertId;
	Convert.Name = TEXT("改费转化");
	Convert.SourceCategory = EHeroKillSkillDefSource::Innate;
	Convert.TriggerMode = EHeroKillSkillTriggerMode::Active;
	Convert.TargetRule = TEXT("Self");
	Convert.BaseProbBp = 10000;
	Convert.Cost.CardCount = Convert.CostCardCount = 1;
	FHeroKillEffectSpec ConvEff;
	ConvEff.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
	ConvEff.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
	Convert.Effects.Add(ConvEff);

	FHeroKillSkillDefinition Mand;
	Mand.SkillId = MandId;
	Mand.Name = TEXT("强制加费技");
	Mand.SourceCategory = EHeroKillSkillDefSource::Innate;
	Mand.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	Mand.ListenTiming = TEXT("OnS25MandCost");
	Mand.TargetRule = TEXT("Self");
	Mand.BaseProbBp = 5000;
	FHeroKillEffectSpec DrawEff;
	DrawEff.HandlerId = TEXT("EFF_DRAW_CARDS");
	DrawEff.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
	Mand.Effects.Add(DrawEff);

	FHeroKillSkillDefinition Opt = Mand;
	Opt.SkillId = OptId;
	Opt.Name = TEXT("可选改费技");
	Opt.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	Opt.ListenTiming = TEXT("OnS25OptCost");
	Opt.bAskBeforeRoll = true;
	Opt.Cost.DiscardCount = Opt.CostDiscardCount = 1;

	FHeroKillBattleStartRequest Req = MakeBaseRequest(2512ULL, 2512001ULL,
		{ ConvertId, MandId, OptId }, {}, { { ConvertId, Convert }, { MandId, Mand }, { OptId, Opt } });
	Req.Seat0Hero.SupportSealSlotCount = 1;

	auto MakeCostSeal = [](const TCHAR* SealId, const TCHAR* TargetId, const TCHAR* Param, int32 Delta)
	{
		FHeroKillSupportSealDefinition S;
		S.SealId = SealId;
		S.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition& M = S.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = SealId;
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = TargetId;
		M.Kind = EHeroKillSealModifierKind::QuotaCostCondition;
		M.Op = EHeroKillSealModifierOp::Add;
		M.Parameter = Param;
		M.Value = FHeroKillSealModifierValue::MakeInt(Delta);
		return S;
	};
	Req.SupportSealsById.Add(TEXT("SEAL_CONV_FREE"), MakeCostSeal(TEXT("SEAL_CONV_FREE"), ConvertId, TEXT("CardCount"), -1));
	Req.SupportSealsById.Add(TEXT("SEAL_MAND_ADD"), MakeCostSeal(TEXT("SEAL_MAND_ADD"), MandId, TEXT("DiscardCount"), 1));
	Req.SupportSealsById.Add(TEXT("SEAL_OPT_ADD"), MakeCostSeal(TEXT("SEAL_OPT_ADD"), OptId, TEXT("DiscardCount"), 1));
	Req.Seat0Seals = { { EHeroKillSealCategory::Support, 0, TEXT("SEAL_CONV_FREE"), 1 } };

	FHeroKillBattle Battle;
	FString Error;
	FHeroKillSealSlotError SlotError;
	if (!TestTrue(TEXT("改费回归开局"), Battle.TryStart(Req, Error))
		|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error)))
	{
		return false;
	}

	// 1. 转化技底牌由 1 减至 0：0 张底牌可合法提交并摸牌成功，交 1 张底牌反而被拒。
	const uint64 ConvInst = FindInstId(Battle, 0, ConvertId);
	const TArray<int32> Hand0 = Battle.GetZones().GetHandCards(0);
	TestFalse(TEXT("转化减费为 0 后提交 1 张旧费用底牌被拒绝"),
		Battle.TrySetActiveSkillIntent(0, ConvInst, { Hand0[0] }, 0, Error));
	TestTrue(TEXT("转化减费为 0 后零底牌准备意图成功"),
		Battle.TrySetActiveSkillIntent(0, ConvInst, {}, 0, Error));
	TestTrue(TEXT("转化零底牌正式提交成功"), Battle.TryCommitActiveSkillIntent(0, Error));
	TestEqual(TEXT("零底牌转化摸牌手牌净 +1"), Battle.GetZones().GetHandCards(0).Num(), Hand0.Num() + 1);

	// 2. 强制被动加费至 1：直接触发时明确拒绝，零费用/计次/随机流消耗。
	if (!TestTrue(TEXT("换装强制被动加费辅印"),
		Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, TEXT("SEAL_MAND_ADD"), 1 }, SlotError))) return false;
	const TArray<int32> HandBeforeMand = Battle.GetZones().GetHandCards(0);
	const uint64 DrawsBeforeMand = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	TestFalse(TEXT("强制被动加费后在触发入口明确拒绝"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnS25MandCost"), true, 0, {}, Error));
	TestTrue(TEXT("报错指明强制技能不支持选牌费用"), Error.Contains(TEXT("强制触发技能")));
	TestTrue(TEXT("强制被动拒绝后手牌零变更"), Battle.GetZones().GetHandCards(0) == HandBeforeMand);
	TestEqual(TEXT("强制被动拒绝后计次为 0"), Battle.GetSkillRegistry().Find(FindInstId(Battle, 0, MandId))->UsedThisMatch, 0);
	TestEqual(TEXT("强制被动拒绝后随机流零消耗"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsBeforeMand);

	// 3. 可选被动确认加费（1+1=2）：只交 1 张被拒且原请求保持打开（零副作用），再交 2 张成功。
	if (!TestTrue(TEXT("换装可选被动加费辅印"),
		Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, TEXT("SEAL_OPT_ADD"), 1 }, SlotError))
		|| !TestTrue(TEXT("触发可选被动进入确认"),
			FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnS25OptCost"), true, 0, {}, Error))) return false;
	const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
	if (!TestNotNull(TEXT("可选被动请求打开"), Open)) return false;
	const TArray<int32> HandBeforeOpt = Battle.GetZones().GetHandCards(0);
	FHeroKillResponse BadResp;
	BadResp.BattleId = Battle.GetBattleId();
	BadResp.RequestSeq = Open->RequestSeq;
	BadResp.ResponderSeat = Open->ResponderSeat;
	BadResp.Kind = Open->Kind;
	BadResp.ChosenAction = TEXT("Activate");
	BadResp.CostEntityCardIds = { HandBeforeOpt[0] };
	TestFalse(TEXT("可选被动加费后仅交 1 张牌被拒绝"), Battle.TrySubmitResponse(BadResp, Error));
	TestTrue(TEXT("拒绝后手牌零变更且请求仍打开"),
		Battle.GetZones().GetHandCards(0) == HandBeforeOpt && Battle.GetOpenRequest() != nullptr);

	FHeroKillResponse GoodResp = BadResp;
	GoodResp.CostEntityCardIds = { HandBeforeOpt[0], HandBeforeOpt[1] };
	FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("交足 2 张费用牌确认成功"), Battle.TrySubmitResponse(GoodResp, Error));
	TestEqual(TEXT("支付 2 张并摸 1 张后手牌净 -1"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeOpt.Num() - 1);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25SubEffectBudgetTest, "HeroKill.S25.Seals.AppendedSubEffectBudgetAndOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS25SubEffectBudgetTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	const TCHAR* SkillId = TEXT("SKILL_S25_BUDGET");
	const TCHAR* SealId = TEXT("SUPPORT_S25_TWO_SUBS");

	auto RunWithBudget = [&](int32 Budget, FHeroKillBattle& OutBattle, uint64& OutInstId) -> bool
	{
		FHeroKillSkillDefinition Skill;
		Skill.SkillId = SkillId;
		Skill.Name = TEXT("双子效果预算技");
		Skill.SourceCategory = EHeroKillSkillDefSource::Innate;
		Skill.TriggerMode = EHeroKillSkillTriggerMode::Active;
		Skill.TargetRule = TEXT("Self");
		Skill.BaseProbBp = 10000;
		FHeroKillEffectSpec BaseDraw;
		BaseDraw.HandlerId = TEXT("EFF_DRAW_CARDS");
		BaseDraw.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		Skill.Effects.Add(BaseDraw);

		FHeroKillBattleStartRequest Req = MakeBaseRequest(2513ULL, 2513001ULL, { SkillId }, {}, { { SkillId, Skill } }, Budget);
		Req.Seat0Hero.InitialHp = 2;
		Req.Seat0Hero.SupportSealSlotCount = 1;

		FHeroKillSupportSealDefinition Seal;
		Seal.SealId = SealId;
		Seal.Levels.AddDefaulted_GetRef().Level = 1;
		{
			FHeroKillSealModifierDefinition& Sub1 = Seal.Modifiers.AddDefaulted_GetRef();
			Sub1.ModifierId = TEXT("SUB_HIGH_HEAL");
			Sub1.Scope = EHeroKillSealBindingScope::Owner;
			Sub1.TargetSkillId = SkillId;
			Sub1.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
			Sub1.Op = EHeroKillSealModifierOp::AppendEffect;
			Sub1.Parameter = TEXT("Effects");
			Sub1.Priority = 20;
			Sub1.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
			Sub1.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
			Sub1.Value.SubEffect.Effect.HandlerId = TEXT("EFF_HEAL_HP");
			Sub1.Value.SubEffect.Effect.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(1));
		}
		{
			FHeroKillSealModifierDefinition& Sub2 = Seal.Modifiers.AddDefaulted_GetRef();
			Sub2.ModifierId = TEXT("SUB_LOW_DRAW");
			Sub2.Scope = EHeroKillSealBindingScope::Owner;
			Sub2.TargetSkillId = SkillId;
			Sub2.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
			Sub2.Op = EHeroKillSealModifierOp::AppendEffect;
			Sub2.Parameter = TEXT("Effects");
			Sub2.Priority = 10;
			Sub2.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
			Sub2.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
			Sub2.Value.SubEffect.Effect.HandlerId = TEXT("EFF_DRAW_CARDS");
			Sub2.Value.SubEffect.Effect.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(2));
		}
		Req.SupportSealsById.Add(SealId, Seal);
		Req.Seat0Seals = { { EHeroKillSealCategory::Support, 0, SealId, 1 } };

		FString Err;
		if (!TestTrue(TEXT("预算夹具开局"), OutBattle.TryStart(Req, Err))
			|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(OutBattle, Err)))
		{
			return false;
		}
		OutInstId = FindInstId(OutBattle, 0, SkillId);
		return TestTrue(TEXT("准备预算技意图"), OutBattle.TrySetActiveSkillIntent(0, OutInstId, {}, 0, Err));
	};

	// 1. 预算刚好用尽（1 根事件 + 2 子事件 = 3）：全部执行成功并记录父子事件顺序。
	{
		FHeroKillBattle Battle;
		uint64 InstId = 0;
		if (!RunWithBudget(3, Battle, InstId)) return false;
		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		FString Err;
		TestTrue(TEXT("预算=3 时双子效果全部完成"), Battle.TryCommitActiveSkillIntent(0, Err));
		TestEqual(TEXT("未触发预算超限"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::None);
		TestEqual(TEXT("主摸 1 + 子摸 2 = 手牌 +3"), Battle.GetZones().GetHandCards(0).Num(), HandBefore + 3);
		TestEqual(TEXT("子回血生效体力变为 3"), Battle.FindPlayer(0)->CurrentHp, 3);
		const auto& Trace = Battle.GetSkillExecutionLog().Last().ExecutedSubEffectTrace;
		if (TestEqual(TEXT("两条子效果均产生父子轨迹"), Trace.Num(), 2))
		{
			TestTrue(TEXT("高优回血子事件在前"), Trace[0].Contains(TEXT("SUB_HIGH_HEAL")));
			TestTrue(TEXT("低优摸牌子事件在后"), Trace[1].Contains(TEXT("SUB_LOW_DRAW")));
		}
	}

	// 2. 预算少一格（预算 = 2）：第 1 条回血子效果完成，第 2 条摸牌子效果在提交前触发 BudgetExceeded。
	{
		FHeroKillBattle Battle;
		uint64 InstId = 0;
		if (!RunWithBudget(2, Battle, InstId)) return false;
		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		FString Err;
		TestFalse(TEXT("预算=2 时第 2 条子效果在提交前被预算拦截"), Battle.TryCommitActiveSkillIntent(0, Err));
		TestEqual(TEXT("对局进入 BudgetExceeded 终局"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
		TestTrue(TEXT("保留完整预算诊断快照"), Battle.GetBudgetDiagnostic().bValid);
		TestEqual(TEXT("第 2 条摸牌子效果未提交（仅主效果摸 1 张）"), Battle.GetZones().GetHandCards(0).Num(), HandBefore + 1);
		TestEqual(TEXT("第 1 条回血子效果已完成"), Battle.FindPlayer(0)->CurrentHp, 3);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25NumericConsumptionTest, "HeroKill.S25.Seals.NumericDistanceTargetCountAndDiagnostics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS25NumericConsumptionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	const TCHAR* ConvStrikeId = TEXT("SKILL_S25_CONV_STRIKE");
	const TCHAR* SimpleDrawId = TEXT("SKILL_S25_SIMPLE_DRAW");

	FHeroKillSkillDefinition ConvStrike;
	ConvStrike.SkillId = ConvStrikeId;
	ConvStrike.Name = TEXT("远射转化杀");
	ConvStrike.SourceCategory = EHeroKillSkillDefSource::Innate;
	ConvStrike.TriggerMode = EHeroKillSkillTriggerMode::Active;
	ConvStrike.TargetRule = TEXT("Other");
	ConvStrike.BaseProbBp = 10000;
	ConvStrike.Cost.CardCount = ConvStrike.CostCardCount = 1;
	FHeroKillEffectSpec ConvEff;
	ConvEff.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
	ConvEff.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
	ConvStrike.Effects.Add(ConvEff);

	FHeroKillSkillDefinition SimpleDraw;
	SimpleDraw.SkillId = SimpleDrawId;
	SimpleDraw.Name = TEXT("简摸");
	SimpleDraw.SourceCategory = EHeroKillSkillDefSource::Innate;
	SimpleDraw.TriggerMode = EHeroKillSkillTriggerMode::Active;
	SimpleDraw.TargetRule = TEXT("Self");
	SimpleDraw.BaseProbBp = 10000;
	FHeroKillEffectSpec DrawEff;
	DrawEff.HandlerId = TEXT("EFF_DRAW_CARDS");
	DrawEff.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
	// 故意在摸牌效果字典中放入无人读取的整数参数 Damage，用于验证诊断与运行时共用实际消费规则。
	DrawEff.Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(1));
	SimpleDraw.Effects.Add(DrawEff);

	FHeroKillBattleStartRequest Req = MakeBaseRequest(2514ULL, 2514001ULL,
		{ ConvStrikeId, SimpleDrawId }, {}, { { ConvStrikeId, ConvStrike }, { SimpleDrawId, SimpleDraw } });
	Req.Seat0Hero.SupportSealSlotCount = 2;

	auto MakeNumSeal = [](const TCHAR* SealId, const TCHAR* TargetId, const TCHAR* Param, int32 Delta)
	{
		FHeroKillSupportSealDefinition S;
		S.SealId = SealId;
		S.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition& M = S.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = SealId;
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = TargetId;
		M.Kind = EHeroKillSealModifierKind::NumericParam;
		M.Op = EHeroKillSealModifierOp::Add;
		M.Parameter = Param;
		M.Value = FHeroKillSealModifierValue::MakeInt(Delta);
		return S;
	};
	Req.SupportSealsById.Add(TEXT("SEAL_DIST_PLUS"), MakeNumSeal(TEXT("SEAL_DIST_PLUS"), ConvStrikeId, TEXT("Distance"), 1));
	Req.SupportSealsById.Add(TEXT("SEAL_DIST_MINUS"), MakeNumSeal(TEXT("SEAL_DIST_MINUS"), ConvStrikeId, TEXT("Distance"), -1));
	Req.SupportSealsById.Add(TEXT("SEAL_TARGET_ZERO"), MakeNumSeal(TEXT("SEAL_TARGET_ZERO"), SimpleDrawId, TEXT("TargetCount"), -1));
	Req.SupportSealsById.Add(TEXT("SEAL_UNSUP_DIST"), MakeNumSeal(TEXT("SEAL_UNSUP_DIST"), SimpleDrawId, TEXT("Distance"), 1));
	Req.SupportSealsById.Add(TEXT("SEAL_UNREAD_DMG"), MakeNumSeal(TEXT("SEAL_UNREAD_DMG"), SimpleDrawId, TEXT("Damage"), 1));

	FHeroKillBattle Battle;
	FString Error;
	FHeroKillSealSlotError SlotError;
	if (!TestTrue(TEXT("数值消费夹具开局"), Battle.TryStart(Req, Error))
		|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error)))
	{
		return false;
	}

	// 给座位 1 装上防御马（距离 +1，总距离变为 2），座位 0 默认攻击范围 1。
	int32 HorseId = 0;
	for (const int32 CardId : Battle.GetZones().GetHandCards(1))
	{
		const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(CardId);
		if (Card != nullptr && Card->CardId == TEXT("CARD_HORSE_DEF")) { HorseId = CardId; break; }
	}
	if (HorseId == 0)
	{
		for (const int32 CardId : Battle.GetZones().GetDrawPile())
		{
			const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(CardId);
			if (Card != nullptr && Card->CardId == TEXT("CARD_HORSE_DEF")) { HorseId = CardId; break; }
		}
	}
	if (!TestTrue(TEXT("找到防御马实体牌"), HorseId > 0)) return false;
	const FHeroKillEntityCard* HorseCard = Battle.GetZones().FindEntityCard(HorseId);
	if (!TestTrue(TEXT("给对手装上防御马"), FHeroKillBattleTestAccessor::TryArrangeCards(
		Battle, { HorseId }, HorseCard->Location, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Error))) return false;

	const uint64 ConvInst = FindInstId(Battle, 0, ConvStrikeId);
	const uint64 DrawInst = FindInstId(Battle, 0, SimpleDrawId);
	const int32 BaseCard = Battle.GetZones().GetHandCards(0)[0];

	// 1. 距离消费：无辅印时距离 2 > 1 被拒；装 Distance +1 后通过；再叠 Distance -1 降回 1 再次被拒。
	TestFalse(TEXT("无距离辅印时转化杀超距被拒"), Battle.TrySetActiveSkillIntent(0, ConvInst, { BaseCard }, 1, Error));
	TestTrue(TEXT("报错指明超出攻击距离"), Error.Contains(TEXT("超出攻击距离")));
	TestTrue(TEXT("装配 Distance +1 辅印"), Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, TEXT("SEAL_DIST_PLUS"), 1 }, SlotError));
	TestTrue(TEXT("Distance +1 生效后转化杀通过距离校验"), Battle.TrySetActiveSkillIntent(0, ConvInst, { BaseCard }, 1, Error));
	TestTrue(TEXT("取消意图"), Battle.TryCancelActiveSkillIntent(0, Error));
	TestTrue(TEXT("再叠 Distance -1 辅印"), Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 1, TEXT("SEAL_DIST_MINUS"), 1 }, SlotError));
	TestFalse(TEXT("Distance 抵消回 0 后转化杀再次超距被拒"), Battle.TrySetActiveSkillIntent(0, ConvInst, { BaseCard }, 1, Error));

	// 2. TargetCount 消费：TargetCount -1 将目标上限压至 0 拒绝发动；卸下后恢复。
	TestTrue(TEXT("装配 TargetCount -1 辅印"), Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, TEXT("SEAL_TARGET_ZERO"), 1 }, SlotError));
	TestFalse(TEXT("TargetCount 压至 0 后目标规则拒绝"), Battle.TrySetActiveSkillIntent(0, DrawInst, {}, 0, Error));
	TestTrue(TEXT("报错指明目标数量修正后无合法目标"), Error.Contains(TEXT("目标数量修正后无合法目标")));

	// 3. 无消费点的 NumericParam（对简摸装 Distance +1）产出明确诊断 Inactive: UnsupportedNumericParam。
	TestTrue(TEXT("装配不适用 Distance 的辅印"), Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 1, TEXT("SEAL_UNSUP_DIST"), 1 }, SlotError));
	const auto Diagnostics = Battle.GetSealBindingDiagnostics(0);
	TestTrue(TEXT("诊断包含 Inactive: UnsupportedNumericParam"), Diagnostics.ContainsByPredicate([](const FHeroKillSealBindingDiagnostic& D)
	{
		return D.ModifierId == TEXT("SEAL_UNSUP_DIST") && D.Target == TEXT("Distance")
			&& D.Reason == TEXT("Inactive: UnsupportedNumericParam");
	}));

	// 4. 效果字典中存在但处理器无人读取的整数参数（EFF_DRAW_CARDS 的 Damage）：诊断须标为不生效且运行时不得改写原值。
	TestTrue(TEXT("装配针对无人读取参数 Damage 的辅印"),
		Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 1, TEXT("SEAL_UNREAD_DMG"), 1 }, SlotError));
	const auto UnreadDiags = Battle.GetSealBindingDiagnostics(0);
	TestTrue(TEXT("无人读取参数 Damage 产出 Inactive: UnsupportedNumericParam 诊断"), UnreadDiags.ContainsByPredicate([](const FHeroKillSealBindingDiagnostic& D)
	{
		return D.ModifierId == TEXT("SEAL_UNREAD_DMG") && D.Target == TEXT("Damage")
			&& D.Reason == TEXT("Inactive: UnsupportedNumericParam");
	}));
	FHeroKillSkillDefinition ResolvedDraw;
	const FString ActiveTiming = TEXT("ActivePlayPhase");
	Battle.ResolveEffectiveSkillDefinition(*Battle.GetSkillRegistry().Find(DrawInst), SimpleDraw, 0, ResolvedDraw, &ActiveTiming);
	int32 ResolvedDamageVal = 0;
	const FHeroKillEffectParamValue* ResolvedDmgParam = ResolvedDraw.Effects[0].Params.Find(TEXT("Damage"));
	TestTrue(TEXT("运行时未改写无人读取的 Damage 参数（保持原值 1）"),
		ResolvedDmgParam != nullptr && ResolvedDmgParam->TryGetInt(ResolvedDamageVal) && ResolvedDamageVal == 1);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25RealStrikeMandatoryCostTest, "HeroKill.S25.Seals.RealStrikeMandatoryCostIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS25RealStrikeMandatoryCostTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	const TCHAR* BeforeDmgSkillId = TEXT("SKILL_S25_MAND_BEFORE_DMG");
	const TCHAR* AfterDefSkillId = TEXT("SKILL_S25_MAND_AFTER_DEF");

	FHeroKillSkillDefinition BeforeDmg;
	BeforeDmg.SkillId = BeforeDmgSkillId;
	BeforeDmg.Name = TEXT("伤前强制增伤");
	BeforeDmg.SourceCategory = EHeroKillSkillDefSource::Innate;
	BeforeDmg.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	BeforeDmg.ListenTiming = TEXT("BeforeStrikeDamage");
	BeforeDmg.TargetRule = TEXT("Other");
	BeforeDmg.BaseProbBp = 10000;
	{
		FHeroKillEffectSpec Mod;
		Mod.HandlerId = TEXT("EFF_MODIFY_DAMAGE");
		Mod.Params.Add(TEXT("DamageDelta"), FHeroKillEffectParamValue::MakeInt(1));
		BeforeDmg.Effects.Add(Mod);
	}

	FHeroKillSkillDefinition AfterDef;
	AfterDef.SkillId = AfterDefSkillId;
	AfterDef.Name = TEXT("被闪强制摸牌");
	AfterDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	AfterDef.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	AfterDef.ListenTiming = TEXT("AfterStrikeDefended");
	AfterDef.TargetRule = TEXT("None");
	AfterDef.BaseProbBp = 10000;
	{
		FHeroKillEffectSpec Draw;
		Draw.HandlerId = TEXT("EFF_DRAW_CARDS");
		Draw.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		AfterDef.Effects.Add(Draw);
	}

	auto MakeAddCostSeal = [](const TCHAR* SealId, const TCHAR* TargetId)
	{
		FHeroKillSupportSealDefinition S;
		S.SealId = SealId;
		S.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition& M = S.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = SealId;
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = TargetId;
		M.Kind = EHeroKillSealModifierKind::QuotaCostCondition;
		M.Op = EHeroKillSealModifierOp::Add;
		M.Parameter = TEXT("DiscardCount");
		M.Value = FHeroKillSealModifierValue::MakeInt(1);
		return S;
	};

	auto RunRealStrikeCase = [&](bool bDefendWithDodge) -> bool
	{
		FHeroKillBattleStartRequest Req = MakeBaseRequest(bDefendWithDodge ? 2522ULL : 2521ULL, 2521001ULL,
			{ BeforeDmgSkillId, AfterDefSkillId }, {}, { { BeforeDmgSkillId, BeforeDmg }, { AfterDefSkillId, AfterDef } });
		if (bDefendWithDodge)
		{
			FHeroKillDeckEntry DodgeEntry;
			DodgeEntry.CardId = TEXT("CARD_DODGE");
			DodgeEntry.Suit = EHeroKillCardSuit::Diamond;
			FHeroKillCardRank::TryCreatePhysical(2, DodgeEntry.Rank);
			DodgeEntry.Count = 1;
			Req.Deck.Entries.Add(DodgeEntry);
			Req.Deck.ExpectedTotalCount += 1;
		}
		Req.Seat0Hero.SupportSealSlotCount = 2;
		Req.SupportSealsById.Add(TEXT("SEAL_ADD_BEFORE"), MakeAddCostSeal(TEXT("SEAL_ADD_BEFORE"), BeforeDmgSkillId));
		Req.SupportSealsById.Add(TEXT("SEAL_ADD_AFTER"), MakeAddCostSeal(TEXT("SEAL_ADD_AFTER"), AfterDefSkillId));
		Req.Seat0Seals = {
			{ EHeroKillSealCategory::Support, 0, TEXT("SEAL_ADD_BEFORE"), 1 },
			{ EHeroKillSealCategory::Support, 1, TEXT("SEAL_ADD_AFTER"), 1 }
		};

		FHeroKillBattle Battle;
		FString Error;
		if (!TestTrue(TEXT("真实杀响应夹具开局"), Battle.TryStart(Req, Error))
			|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error))) return false;

		// 准备手牌中的一张杀给座位 0，若测被闪路径再准备一张闪给座位 1。
		auto FindCardByDef = [&](const TCHAR* CardDefId, int32 PreferSeat) -> int32
		{
			for (const int32 Id : Battle.GetZones().GetHandCards(PreferSeat))
			{
				if (const auto* C = Battle.GetZones().FindEntityCard(Id); C && C->CardId == CardDefId) return Id;
			}
			for (const int32 Id : Battle.GetZones().GetDrawPile())
			{
				if (const auto* C = Battle.GetZones().FindEntityCard(Id); C && C->CardId == CardDefId) return Id;
			}
			return 0;
		};
		const int32 StrikeId = FindCardByDef(TEXT("CARD_STRIKE"), 0);
		if (!TestTrue(TEXT("找到实体杀"), StrikeId > 0)) return false;
		const auto* StrikeCard = Battle.GetZones().FindEntityCard(StrikeId);
		if (StrikeCard->Location != FHeroKillCardLocation::MakeHand(0))
		{
			if (!TestTrue(TEXT("将杀放入座位 0 手牌"), FHeroKillBattleTestAccessor::TryArrangeCards(
				Battle, { StrikeId }, StrikeCard->Location, FHeroKillCardLocation::MakeHand(0), Error))) return false;
		}
		int32 DodgeId = 0;
		if (bDefendWithDodge)
		{
			DodgeId = FindCardByDef(TEXT("CARD_DODGE"), 1);
			if (!TestTrue(TEXT("找到实体闪"), DodgeId > 0)) return false;
			const auto* DodgeCard = Battle.GetZones().FindEntityCard(DodgeId);
			if (DodgeCard->Location != FHeroKillCardLocation::MakeHand(1))
			{
				if (!TestTrue(TEXT("将闪放入座位 1 手牌"), FHeroKillBattleTestAccessor::TryArrangeCards(
					Battle, { DodgeId }, DodgeCard->Location, FHeroKillCardLocation::MakeHand(1), Error))) return false;
			}
		}

		// 确保座位 0 手牌充足（>= 2），使强制加费技通过初筛手牌张数检查并走到时点入口隔离逻辑。
		const int32 Seat0HandBeforePlay = Battle.GetZones().GetHandCards(0).Num();
		const int32 Seat1HpBefore = Battle.FindPlayer(1)->CurrentHp;
		const uint64 SkillDrawsBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		if (!TestTrue(TEXT("座位 0 持有充足手牌"), Seat0HandBeforePlay >= 2)
			|| !TestTrue(TEXT("正式准备出杀意图"), Battle.TrySetPlayIntent(0, StrikeId, 1, Error))
			|| !TestTrue(TEXT("正式提交出杀"), Battle.TryCommitPlayIntent(0, Error))) return false;

		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("出杀后打开防御方 StrikeDefend 请求"), Open)) return false;
		FHeroKillResponse Resp;
		Resp.BattleId = Battle.GetBattleId();
		Resp.RequestSeq = Open->RequestSeq;
		Resp.ResponderSeat = Open->ResponderSeat;
		Resp.Kind = Open->Kind;
		Resp.ChosenAction = bDefendWithDodge ? TEXT("Defend") : TEXT("Pass");
		Resp.EntityCardId = bDefendWithDodge ? DodgeId : 0;

		// 核心断言：提交正式响应不得进入内部故障，强制加费技被安全隔离跳过且零消耗，杀按原规则结算并可继续推进对局。
		TestTrue(TEXT("正式杀响应成功提交且未内部故障"), Battle.TrySubmitResponse(Resp, Error));
		TestFalse(TEXT("对局未进入内部故障封口"), Battle.IsInternalFaulted());
		TestEqual(TEXT("座位 0 仅消耗出杀本身（强制技零弃牌）"), Battle.GetZones().GetHandCards(0).Num(), Seat0HandBeforePlay - 1);
		TestEqual(TEXT("技能随机流零消耗"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBefore);
		const TCHAR* ExpectedSkippedSkill = bDefendWithDodge ? AfterDefSkillId : BeforeDmgSkillId;
		TestEqual(TEXT("被隔离强制技计次为 0"), Battle.GetSkillRegistry().Find(FindInstId(Battle, 0, ExpectedSkippedSkill))->UsedThisMatch, 0);
		TestTrue(TEXT("执行日志记录了强制加费技隔离跳过"), Battle.GetSkillExecutionLog().ContainsByPredicate([ExpectedSkippedSkill](const FHeroKillSkillExecutionRecord& R)
		{
			return R.DefId == ExpectedSkippedSkill && R.bSkipped && R.SkipReason.Contains(TEXT("强制触发技能"));
		}));
		TestEqual(TEXT("杀按原规则结算体力（Pass 扣 1 血 / Defend 无伤）"),
			Battle.FindPlayer(1)->CurrentHp, bDefendWithDodge ? Seat1HpBefore : Seat1HpBefore - 1);
		TestTrue(TEXT("杀结算完成后对局可继续推进阶段"), Battle.TryEndPlay(0, Error));
		return true;
	};

	if (!RunRealStrikeCase(false)) return false;
	if (!RunRealStrikeCase(true)) return false;
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25NestedSuspendAppendedTest, "HeroKill.S25.Seals.NestedSuspendAppendedOrderAndBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS25NestedSuspendAppendedTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	const TCHAR* ParentSkillId = TEXT("SKILL_S25_NESTED_PARENT");
	const TCHAR* ChildSkillId = TEXT("SKILL_S25_NESTED_CHILD");
	const TCHAR* SealId = TEXT("SUPPORT_S25_NESTED_SUB");

	auto SetupNestedBattle = [&](int32 Budget, FHeroKillBattle& OutBattle, uint64& OutParentInst) -> bool
	{
		FHeroKillSkillDefinition Parent;
		Parent.SkillId = ParentSkillId;
		Parent.Name = TEXT("嵌套父技");
		Parent.SourceCategory = EHeroKillSkillDefSource::Innate;
		Parent.TriggerMode = EHeroKillSkillTriggerMode::Active;
		Parent.TargetRule = TEXT("Self");
		Parent.BaseProbBp = 10000;
		FHeroKillEffectSpec TriggerEff;
		TriggerEff.HandlerId = TEXT("EFF_TRIGGER_TIMING");
		TriggerEff.Params.Add(TEXT("ChildTiming"), FHeroKillEffectParamValue::MakeString(TEXT("OnS25NestedChild")));
		Parent.Effects.Add(TriggerEff);

		FHeroKillSkillDefinition Child;
		Child.SkillId = ChildSkillId;
		Child.Name = TEXT("嵌套可选子技");
		Child.SourceCategory = EHeroKillSkillDefSource::Innate;
		Child.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
		Child.ListenTiming = TEXT("OnS25NestedChild");
		Child.bAskBeforeRoll = true;
		Child.TargetRule = TEXT("Self");
		Child.BaseProbBp = 10000;
		FHeroKillEffectSpec HealEff;
		HealEff.HandlerId = TEXT("EFF_HEAL_HP");
		HealEff.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(1));
		Child.Effects.Add(HealEff);

		FHeroKillBattleStartRequest Req = MakeBaseRequest(2523ULL, 2523001ULL,
			{ ParentSkillId, ChildSkillId }, {}, { { ParentSkillId, Parent }, { ChildSkillId, Child } }, Budget);
		Req.Seat0Hero.InitialHp = 2;
		Req.Seat0Hero.SupportSealSlotCount = 1;

		FHeroKillSupportSealDefinition Seal;
		Seal.SealId = SealId;
		Seal.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition& Sub = Seal.Modifiers.AddDefaulted_GetRef();
		Sub.ModifierId = TEXT("SUB_AFTER_NESTED_DRAW");
		Sub.Scope = EHeroKillSealBindingScope::Owner;
		Sub.TargetSkillId = ParentSkillId;
		Sub.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
		Sub.Op = EHeroKillSealModifierOp::AppendEffect;
		Sub.Parameter = TEXT("Effects");
		Sub.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		Sub.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
		Sub.Value.SubEffect.Effect.HandlerId = TEXT("EFF_DRAW_CARDS");
		Sub.Value.SubEffect.Effect.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		Req.SupportSealsById.Add(SealId, Seal);
		Req.Seat0Seals = { { EHeroKillSealCategory::Support, 0, SealId, 1 } };

		FString Err;
		if (!TestTrue(TEXT("嵌套挂起夹具开局"), OutBattle.TryStart(Req, Err))
			|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(OutBattle, Err))) return false;
		OutParentInst = FindInstId(OutBattle, 0, ParentSkillId);
		return TestTrue(TEXT("正式准备父技意图"), OutBattle.TrySetActiveSkillIntent(0, OutParentInst, {}, 0, Err));
	};

	// 1. 预算=3（1 根事件 + 1 嵌套子事件 + 1 追加子效果）：挂起期间追加项不提前执行；子确认恢复后挂在原父事件下完成。
	{
		FHeroKillBattle Battle;
		uint64 ParentInst = 0;
		if (!SetupNestedBattle(3, Battle, ParentInst)) return false;
		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		FString Err;
		if (!TestTrue(TEXT("提交父技并在嵌套子技处挂起"), Battle.TryCommitActiveSkillIntent(0, Err))) return false;
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("挂起等待嵌套子技确认"), Open)) return false;
		TestEqual(TEXT("挂起请求为 SkillConfirm"), Open->Kind, EHeroKillRequestKind::SkillConfirm);
		TestEqual(TEXT("挂起期间追加摸牌不得提前执行"), Battle.GetZones().GetHandCards(0).Num(), HandBefore);
		TestEqual(TEXT("事件栈含父帧与嵌套子帧"), Battle.GetEventCount(), 2);
		const uint64 RootEventId = Battle.GetEventFrame(0) != nullptr ? Battle.GetEventFrame(0)->EventId : 0ULL;
		const uint64 NestedChildEventId = Battle.GetEventFrame(1) != nullptr ? Battle.GetEventFrame(1)->EventId : 0ULL;
		TestEqual(TEXT("挂起期间父记录尚未执行追加子效果"), Battle.GetSkillExecutionLog()[0].ExecutedSubEffectTrace.Num(), 0);

		FHeroKillResponse Resp;
		Resp.BattleId = Battle.GetBattleId();
		Resp.RequestSeq = Open->RequestSeq;
		Resp.ResponderSeat = Open->ResponderSeat;
		Resp.Kind = Open->Kind;
		Resp.ChosenAction = TEXT("Activate");
		TestTrue(TEXT("确认嵌套子技并恢复父技追加子效果"), Battle.TrySubmitResponse(Resp, Err));
		TestNull(TEXT("恢复完成后无悬空请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("恢复完成后事件栈清空"), Battle.GetEventCount(), 0);
		TestEqual(TEXT("嵌套子技回血生效（2 -> 3）"), Battle.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("父技追加摸牌在恢复后执行（手牌 +1）"), Battle.GetZones().GetHandCards(0).Num(), HandBefore + 1);
		const FHeroKillSkillExecutionRecord& ParentRec = Battle.GetSkillExecutionLog()[0];
		TestTrue(TEXT("父记录已标为生效"), ParentRec.bEffectApplied);
		if (TestEqual(TEXT("父记录产生 1 条追加子效果轨迹"), ParentRec.ExecutedSubEffectTrace.Num(), 1))
		{
			TArray<FString> Parts;
			ParentRec.ExecutedSubEffectTrace[0].ParseIntoArray(Parts, TEXT(":"));
			if (TestTrue(TEXT("轨迹格式包含 ChildId:ParentId"), Parts.Num() >= 2))
			{
				const uint64 SubEventId = FCString::Strtoui64(*Parts[0], nullptr, 10);
				const uint64 RecordedParentId = FCString::Strtoui64(*Parts[1], nullptr, 10);
				TestEqual(TEXT("追加子效果实际父事件 ID 等于原父事件而非嵌套子事件"), RecordedParentId, RootEventId);
				TestTrue(TEXT("追加子效果事件号晚于嵌套子事件"), SubEventId > NestedChildEventId);
			}
		}
	}

	// 2. 跨响应预算=2（1 根 + 1 嵌套子已用尽）：子确认恢复后准备压入追加子效果时触发 BudgetExceeded 且零提交。
	{
		FHeroKillBattle Battle;
		uint64 ParentInst = 0;
		if (!SetupNestedBattle(2, Battle, ParentInst)) return false;
		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		FString Err;
		if (!TestTrue(TEXT("预算=2 时父技提交并挂起在嵌套子技"), Battle.TryCommitActiveSkillIntent(0, Err))) return false;
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("存在嵌套确认请求"), Open)) return false;
		FHeroKillResponse Resp;
		Resp.BattleId = Battle.GetBattleId();
		Resp.RequestSeq = Open->RequestSeq;
		Resp.ResponderSeat = Open->ResponderSeat;
		Resp.Kind = Open->Kind;
		Resp.ChosenAction = TEXT("Decline");
		TestFalse(TEXT("跨响应恢复压入追加子效果时被预算拦截"), Battle.TrySubmitResponse(Resp, Err));
		TestEqual(TEXT("对局进入 BudgetExceeded 终局"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
		TestFalse(TEXT("预算超限不误标内部故障"), Battle.IsInternalFaulted());
		TestTrue(TEXT("保留跨响应预算诊断快照"), Battle.GetBudgetDiagnostic().bValid);
		TestEqual(TEXT("被拦截的追加摸牌零提交"), Battle.GetZones().GetHandCards(0).Num(), HandBefore);
	}
	return !HasAnyErrors();
}
