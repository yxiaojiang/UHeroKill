// 版权与工程归属：HeroKill
// 职责：覆盖 Step 25 运行时门禁 6 项（追加子效果预检与时机、转化与触发加费、追加子效果预算与顺序、距离/目标数数值修正与诊断、实杀强制加费隔离、嵌套挂起追加顺序与预算）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，6 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS25GateTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHeroKillSupportSealDefinition MakeSubEffectSeal(const TCHAR* SealId, const TCHAR* TargetSkill, const TCHAR* Timing, const TCHAR* Handler, const TCHAR* Param, int32 Val)
	{
		FHeroKillSupportSealDefinition Sup;
		Sup.SealId = SealId; Sup.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition M;
		M.ModifierId = SealId; M.Scope = EHeroKillSealBindingScope::Owner; M.TargetSkillId = TargetSkill;
		M.Kind = EHeroKillSealModifierKind::AppendedSubEffect; M.Op = EHeroKillSealModifierOp::AppendEffect;
		M.Parameter = TEXT("Effects");
		M.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		M.Value.SubEffect.TriggerTiming = Timing;
		M.Value.SubEffect.ConditionIds.Add(TEXT("COND_OWNER_ALIVE"));
		M.Value.SubEffect.Effect = HKLoadoutParity::MakeEffect(Handler, Param, Val);
		Sup.Modifiers.Add(M);
		return Sup;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25PrecheckAppendedEffectsTest, "HeroKill.S25.Seals.PrecheckAppendedEffectsAndTimings", HeroKillS25GateTests::Flags)
bool FHeroKillS25PrecheckAppendedEffectsTest::RunTest(const FString& Parameters)
{
	FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_25G_APP"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 5000,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2511ULL, 2511ULL, { TEXT("SK_25G_APP") }, {}, { { TEXT("SK_25G_APP"), Sk } });
	Req.Seat0Hero.SupportSealSlotCount = 2;
	Req.SupportSealsById.Add(TEXT("SUP_ON_SUCC"), HeroKillS25GateTests::MakeSubEffectSeal(TEXT("SUP_ON_SUCC"), TEXT("SK_25G_APP"), TEXT("OnSuccess"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Req.SupportSealsById.Add(TEXT("SUP_ON_FAIL"), HeroKillS25GateTests::MakeSubEffectSeal(TEXT("SUP_ON_FAIL"), TEXT("SK_25G_APP"), TEXT("OnFail"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Req.Seat0Seals = {
		{ EHeroKillSealCategory::Support, 0, TEXT("SUP_ON_SUCC"), 1 },
		{ EHeroKillSealCategory::Support, 1, TEXT("SUP_ON_FAIL"), 1 }
	};
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局(成功支)"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	if (!TestTrue(TEXT("推进至首问"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("成功执行主效果 + OnSuccess 追加（共摸 2 张）"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("成功支手牌 +2"), K.GetZones().GetHandCards(0).Num(), Hand0 + 2);

	FHKBattleFlowKernel K2;
	if (!TestTrue(TEXT("开局(失败支)"), K2.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	if (!TestTrue(TEXT("推进至首问"), HKLoadoutParity::AdvanceToSkillAsk(K2, Err))) return false;
	const int32 Hand1 = K2.GetZones().GetHandCards(0).Num();
	K2.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Fail);
	TestTrue(TEXT("失败不触发主效果与 OnSuccess 追加"), K2.SubmitDecision(HKLoadoutParity::Reply(K2, true), Err));
	TestEqual(TEXT("失败支手牌保持不变"), K2.GetZones().GetHandCards(0).Num(), Hand1);

	// 补证 128：1) 确认前热换辅印按新辅印生效；2) 缺参追加、错误时点追加、转化附加追加零损隔离
	{
		Req.SupportSealsById.Add(TEXT("SUP_ON_SUCC_2"), HeroKillS25GateTests::MakeSubEffectSeal(TEXT("SUP_ON_SUCC_2"), TEXT("SK_25G_APP"), TEXT("OnSuccess"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
		FHKBattleFlowKernel SwapK;
		if (!TestTrue(TEXT("确认前换印局开局"), SwapK.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err)
			&& HKLoadoutParity::AdvanceToSkillAsk(SwapK, Err))) return false;
		TestTrue(TEXT("确认前将辅槽 0 换为摸 2 追加印"), SwapK.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, TEXT("SUP_ON_SUCC_2"), 1 }, Err));
		const int32 HandSwap = SwapK.GetZones().GetHandCards(0).Num();
		SwapK.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("确认后按新辅印执行主 1 + 追加 2 共摸 3"), SwapK.SubmitDecision(HKLoadoutParity::Reply(SwapK, true), Err));
		TestEqual(TEXT("热换辅印手牌 +3"), SwapK.GetZones().GetHandCards(0).Num(), HandSwap + 3);
	}
	{
		// 缺参追加子效果（EFF_JUDGMENT_DRAW 缺失必需的 JudgmentColor 参数）预检写前拒绝、零移牌零抽样
		FHeroKillSkillDefinition BadParamSk = HKLoadoutParity::MakeSkill(TEXT("SK_25G_BADP"), EHeroKillSkillTriggerMode::Active, TEXT(""), TEXT("Self"), 10000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		FHeroKillSupportSealDefinition BadSub;
		BadSub.SealId = TEXT("SUP_MISSING_PARAM"); BadSub.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition BM;
		BM.ModifierId = TEXT("M_BADP"); BM.Scope = EHeroKillSealBindingScope::Owner; BM.TargetSkillId = BadParamSk.SkillId;
		BM.Kind = EHeroKillSealModifierKind::AppendedSubEffect; BM.Op = EHeroKillSealModifierOp::AppendEffect;
		BM.Parameter = TEXT("Effects"); BM.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		BM.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
		BM.Value.SubEffect.Effect.HandlerId = TEXT("EFF_JUDGMENT_DRAW"); // 缺失 JudgmentColor 必需参数
		BadSub.Modifiers.Add(BM);

		FHeroKillSkillDefinition ConvSk;
		ConvSk.SkillId = TEXT("SK_25G_CONV_SUB"); ConvSk.Name = ConvSk.SkillId;
		ConvSk.SourceCategory = EHeroKillSkillDefSource::Innate; ConvSk.TriggerMode = EHeroKillSkillTriggerMode::Active;
		ConvSk.TargetRule = TEXT("Other"); ConvSk.BaseProbBp = 10000; ConvSk.Cost.CardCount = ConvSk.CostCardCount = 1;
		auto& CE = ConvSk.Effects.AddDefaulted_GetRef();
		CE.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
		CE.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
		FHeroKillSupportSealDefinition ConvSub = HeroKillS25GateTests::MakeSubEffectSeal(TEXT("SUP_CONV_SUB"), TEXT("SK_25G_CONV_SUB"), TEXT("OnSuccess"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1);

		FHeroKillSupportSealDefinition WrongTiming = HeroKillS25GateTests::MakeSubEffectSeal(TEXT("SUP_BAD_TIME"), TEXT("SK_25G_BADP"), TEXT("OnUnknownTiming"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2);

		auto ReqBad = HeroKillS21TestInternal::MakeBaseRequest(25115ULL, 25115ULL, { BadParamSk.SkillId, ConvSk.SkillId }, {},
			{ { BadParamSk.SkillId, BadParamSk }, { ConvSk.SkillId, ConvSk } });
		ReqBad.Seat0Hero.SupportSealSlotCount = 2;
		ReqBad.SupportSealsById.Add(BadSub.SealId, BadSub);
		ReqBad.SupportSealsById.Add(ConvSub.SealId, ConvSub);
		ReqBad.SupportSealsById.Add(WrongTiming.SealId, WrongTiming);
		ReqBad.Seat0Seals = {
			{ EHeroKillSealCategory::Support, 0, BadSub.SealId, 1 },
			{ EHeroKillSealCategory::Support, 1, ConvSub.SealId, 1 }
		};
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("非法追加隔离局开局"), B.TryStart(HKLoadoutParity::MakeConfig(ReqBad, true), Err))) return false;
		const uint64 MoveSeq = B.GetZones().GetLastMoveSeq();
		const uint64 RngBefore = HKLoadoutParity::SkillDraws(B);
		TestFalse(TEXT("缺参追加子效果发动写前拒绝"), B.TryActivateActiveSkill(0, BadParamSk.SkillId, {}, 0, Err));
		TestEqual(TEXT("缺参拒绝零移牌"), B.GetZones().GetLastMoveSeq(), MoveSeq);
		TestEqual(TEXT("缺参拒绝零抽样"), HKLoadoutParity::SkillDraws(B), RngBefore);
		// 转化技能附加子效果：禁止通过转化通道执行
		const auto* ConvSrc = HKLoadoutParity::FindSource(B, 0, ConvSk.SkillId);
		if (ConvSrc)
		{
			FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.TargetSeats = { 1 }; SIn.BackingCardIds = { B.GetZones().GetHandCards(0)[0] };
			SIn.SourceKey = ConvSk.SkillId; SIn.SourceInstanceId = ConvSrc->SourceInstanceId; SIn.SourceGeneration = ConvSrc->SourceGeneration;
			uint64 Ev = 0ULL;
			TestFalse(TEXT("转化附带不支持追加子效果写前拒绝"), B.TryBeginStrike(SIn, Ev, Err));
			TestEqual(TEXT("转化拒绝零移牌"), B.GetZones().GetLastMoveSeq(), MoveSeq);
			TestEqual(TEXT("转化拒绝零计次"), ConvSrc->UsedThisMatch, 0);
		}
		// 替换为错误时点追加：主技能仅执行主摸 1，错误时点追加(+2)严格过滤隔离不执行
		TestTrue(TEXT("换装错误时点辅印"), B.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, WrongTiming.SealId, 1 }, Err));
		const int32 HandBeforeWT = B.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("主技能正常执行，错误时点追加静默隔离"), B.TryActivateActiveSkill(0, BadParamSk.SkillId, {}, 0, Err));
		TestEqual(TEXT("仅执行主摸 1 不执行错误时点追加"), B.GetZones().GetHandCards(0).Num(), HandBeforeWT + 1);

		// 错误参数类型（DrawCount / Heal 为字符串）预检写前拦截零变更 + 挂起被动确认前热换坏辅印安全跳过
		auto MakeBadTypeSeal = [&](const TCHAR* SId, const TCHAR* TargetSk, const TCHAR* Handler, const TCHAR* ParamKey)
		{
			FHeroKillSupportSealDefinition S; S.SealId = SId; S.Levels.AddDefaulted_GetRef().Level = 1;
			FHeroKillSealModifierDefinition M;
			M.ModifierId = SId; M.Scope = EHeroKillSealBindingScope::Owner; M.TargetSkillId = TargetSk;
			M.Kind = EHeroKillSealModifierKind::AppendedSubEffect; M.Op = EHeroKillSealModifierOp::AppendEffect;
			M.Parameter = TEXT("Effects"); M.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
			M.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
			M.Value.SubEffect.Effect.HandlerId = Handler;
			M.Value.SubEffect.Effect.Params.Add(ParamKey, FHeroKillEffectParamValue::MakeString(TEXT("not_an_int")));
			S.Modifiers.Add(M);
			return S;
		};
		const auto BadDrawSeal = MakeBadTypeSeal(TEXT("SUP_BAD_DRAW_T"), *BadParamSk.SkillId, TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"));
		const auto BadHealSeal = MakeBadTypeSeal(TEXT("SUP_BAD_HEAL_T"), *BadParamSk.SkillId, TEXT("EFF_HEAL_HP"), TEXT("Heal"));
		auto ReqT = HeroKillS21TestInternal::MakeBaseRequest(25116ULL, 25116ULL, { BadParamSk.SkillId }, {}, { { BadParamSk.SkillId, BadParamSk } });
		ReqT.Seat0Hero.SupportSealSlotCount = 1;
		ReqT.SupportSealsById.Add(BadDrawSeal.SealId, BadDrawSeal);
		ReqT.SupportSealsById.Add(BadHealSeal.SealId, BadHealSeal);
		ReqT.Seat0Seals = { { EHeroKillSealCategory::Support, 0, BadDrawSeal.SealId, 1 } };
		FHKBattleFlowKernel BT;
		if (!TestTrue(TEXT("错型追加局开局"), BT.TryStart(HKLoadoutParity::MakeConfig(ReqT, true), Err))) return false;
		const auto MoveT = BT.GetZones().GetLastMoveSeq(); const auto RngT = HKLoadoutParity::SkillDraws(BT);
		TestFalse(TEXT("错型 DrawCount 拒绝"), BT.TryActivateActiveSkill(0, BadParamSk.SkillId, {}, 0, Err));
		TestTrue(TEXT("报错含 DrawCount"), Err.Contains(TEXT("DrawCount")));
		TestTrue(TEXT("换装错型 Heal 辅印"), BT.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, BadHealSeal.SealId, 1 }, Err));
		TestFalse(TEXT("错型 Heal 拒绝"), BT.TryActivateActiveSkill(0, BadParamSk.SkillId, {}, 0, Err));
		TestTrue(TEXT("报错含 Heal"), Err.Contains(TEXT("Heal")));
		TestEqual(TEXT("错型拒绝零移牌"), BT.GetZones().GetLastMoveSeq(), MoveT);
		TestEqual(TEXT("错型拒绝零抽样"), HKLoadoutParity::SkillDraws(BT), RngT);

		// 被动可选技先进入确认等待，确认前装回缺参坏辅印 -> 安全跳过零变更
		auto ReqHot = Req;
		ReqHot.SupportSealsById.Add(BadSub.SealId, BadSub);
		ReqHot.SupportSealsById.FindChecked(BadSub.SealId).Modifiers[0].TargetSkillId = TEXT("SK_25G_APP");
		ReqHot.Seat0Seals.Reset();
		FHKBattleFlowKernel HotK;
		if (!TestTrue(TEXT("挂起热换坏印局开局"), HotK.TryStart(HKLoadoutParity::MakeConfig(ReqHot, false), Err)
			&& HKLoadoutParity::AdvanceToSkillAsk(HotK, Err))) return false;
		const auto HandHot = HotK.GetZones().GetHandCards(0); const auto RngHot = HKLoadoutParity::SkillDraws(HotK);
		TestTrue(TEXT("确认前热换缺参坏辅印"), HotK.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, BadSub.SealId, 1 }, Err));
		TestTrue(TEXT("确认时安全跳过缺参坏追加"), HotK.SubmitDecision(HKLoadoutParity::Reply(HotK, true), Err));
		TestEqual(TEXT("热换坏印跳过零手牌变更"), HotK.GetZones().GetHandCards(0), HandHot);
		TestEqual(TEXT("热换坏印跳过零抽样"), HKLoadoutParity::SkillDraws(HotK), RngHot);
		TestEqual(TEXT("热换坏印跳过零计次"), HKLoadoutParity::FindSource(HotK, 0, TEXT("SK_25G_APP"))->UsedThisMatch, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25CostModificationTest, "HeroKill.S25.Seals.CostModificationAcrossConvertAndTriggers", HeroKillS25GateTests::Flags)
bool FHeroKillS25CostModificationTest::RunTest(const FString& Parameters)
{
	FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_25G_COST"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 9999,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2512ULL, 2512ULL, { TEXT("SK_25G_COST") }, {}, { { TEXT("SK_25G_COST"), Sk } });
	Req.Seat0Hero.SupportSealSlotCount = 1;
	Req.SupportSealsById.Add(TEXT("SUP_COST1"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_COST1"), TEXT("SK_25G_COST"), EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("DiscardCount"), 1));
	Req.Seat0Seals = { { EHeroKillSealCategory::Support, 0, TEXT("SUP_COST1"), 1 } };
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	if (!TestTrue(TEXT("推进至首问"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	TestFalse(TEXT("未付费用牌拒绝提交"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	const int32 CostCard = K.GetZones().GetHandCards(0)[0];
	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("付 1 弃牌合法发动摸 2"), K.SubmitDecision(HKLoadoutParity::Reply(K, true, { CostCard }), Err));
	TestEqual(TEXT("手牌净增 1"), K.GetZones().GetHandCards(0).Num(), HandBefore + 1);
	Req.SkillsById.FindChecked(Sk.SkillId).Cost.DiscardCount = 1;
	FHKBattleFlowKernel Two;
	if (!TestTrue(TEXT("加费至两张"), Two.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err)
		&& HKLoadoutParity::AdvanceToSkillAsk(Two, Err))) return false;
	const auto Hand = Two.GetZones().GetHandCards(0);
	const auto Seq = Two.GetOpenRequest().RequestSeq;
	const auto Move = Two.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("少交一张拒绝"), Two.SubmitDecision(HKLoadoutParity::Reply(Two, true, {Hand[0]}), Err));
	TestEqual(TEXT("原号重试"), Two.GetOpenRequest().RequestSeq, Seq);
	TestEqual(TEXT("不移动费用"), Two.GetZones().GetLastMoveSeq(), Move);
	TestEqual(TEXT("未扣次数"), HKLoadoutParity::FindSource(Two, 0, Sk.SkillId)->UsedThisTurn, 0);
	Two.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("足额交两张"), Two.SubmitDecision(HKLoadoutParity::Reply(Two, true, {Hand[0], Hand[1]}), Err));
	TestEqual(TEXT("费用归弃堆"), Two.GetZones().GetDiscardPile(), TArray<int32>({Hand[0], Hand[1]}));
	TestEqual(TEXT("摸二净手数不变"), Two.GetZones().GetHandCards(0).Num(), Hand.Num());

	// 补证 123：1) 转化技能费用被辅印减至 0 后支持零底牌转化出杀；2) 强制触发技能被加费后安全隔离零损
	{
		FHeroKillSkillDefinition ConvZero;
		ConvZero.SkillId = TEXT("SK_25G_CONV_ZERO"); ConvZero.Name = ConvZero.SkillId;
		ConvZero.SourceCategory = EHeroKillSkillDefSource::Innate; ConvZero.TriggerMode = EHeroKillSkillTriggerMode::Active;
		ConvZero.TargetRule = TEXT("Other"); ConvZero.BaseProbBp = 10000; ConvZero.Cost.CardCount = ConvZero.CostCardCount = 1;
		auto& CE = ConvZero.Effects.AddDefaulted_GetRef();
		CE.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
		CE.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));

		FHeroKillSkillDefinition MandSk = HKLoadoutParity::MakeSkill(TEXT("SK_25G_MAND_COST"), EHeroKillSkillTriggerMode::MandatoryTrigger,
			TEXT("OnPhaseStart"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));

		auto ReqC = HeroKillS21TestInternal::MakeBaseRequest(25125ULL, 25125ULL, { ConvZero.SkillId, MandSk.SkillId }, {},
			{ { ConvZero.SkillId, ConvZero }, { MandSk.SkillId, MandSk } });
		ReqC.Seat0Hero.SupportSealSlotCount = 2;
		ReqC.SupportSealsById.Add(TEXT("SUP_CARD_MINUS1"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_CARD_MINUS1"), *ConvZero.SkillId, EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("CardCount"), -1));
		ReqC.SupportSealsById.Add(TEXT("SUP_MAND_PLUS1"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_MAND_PLUS1"), *MandSk.SkillId, EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("DiscardCount"), 1));
		ReqC.Seat0Seals = {
			{ EHeroKillSealCategory::Support, 0, TEXT("SUP_CARD_MINUS1"), 1 },
			{ EHeroKillSealCategory::Support, 1, TEXT("SUP_MAND_PLUS1"), 1 }
		};
		FHKBattleFlowKernel C;
		if (!TestTrue(TEXT("转化减零与强制加费局开局"), C.TryStart(HKLoadoutParity::MakeConfig(ReqC, false), Err))) return false;
		const uint64 RngStart = HKLoadoutParity::SkillDraws(C);
		// 推进至出牌阶段：强制技因加费被安全隔离（零抽样、零计次、不挂起）
		TestTrue(TEXT("推进至出牌且强制加费安全隔离"), HKLoadoutParity::AdvanceToPlay(C, Err));
		const auto* MandSrc = HKLoadoutParity::FindSource(C, 0, MandSk.SkillId);
		TestTrue(TEXT("强制加费零计次"), MandSrc && MandSrc->UsedThisMatch == 0);
		TestEqual(TEXT("强制加费零抽样"), HKLoadoutParity::SkillDraws(C), RngStart);
		TestTrue(TEXT("强制加费记录隔离日志"), C.GetExecutionLog().ContainsByPredicate([&MandSk](const FString& Line)
		{
			return Line.Contains(TEXT("ListenerSkipped:")) && Line.Contains(MandSk.SkillId);
		}));
		// 转化技能有效费用已减至 0，交 1 张旧费用底牌被拒，零底牌直接出杀命中
		const auto* ConvSrc = HKLoadoutParity::FindSource(C, 0, ConvZero.SkillId);
		if (!TestNotNull(TEXT("转化来源在位"), ConvSrc)) return false;
		const auto EffConv = HKLoadoutParity::Resolve(C, ConvSrc, 1);
		TestTrue(TEXT("转化有效底牌数降至 0"), EffConv.IsSet() && EffConv->GetTotalCostCount() == 0);
		FHKStrikeActionInput ZStrike; ZStrike.AttackerSeat = 0; ZStrike.TargetSeats = { 1 };
		ZStrike.SourceKey = ConvZero.SkillId; ZStrike.SourceInstanceId = ConvSrc->SourceInstanceId; ZStrike.SourceGeneration = ConvSrc->SourceGeneration;
		uint64 Ev = 0ULL;
		const int32 HandBeforeZero = C.GetZones().GetHandCards(0).Num();
		FHKStrikeActionInput OldFeeStrike = ZStrike; OldFeeStrike.BackingCardIds = { C.GetZones().GetHandCards(0)[0] };
		TestFalse(TEXT("减费至 0 后提交 1 张旧费用底牌被拒"), C.TryBeginStrike(OldFeeStrike, Ev, Err));
		TestTrue(TEXT("费用减至 0 后零底牌转化杀成功"), C.TryBeginStrike(ZStrike, Ev, Err) && HKLoadoutParity::DeclineAll(C, Err));
		TestEqual(TEXT("零底牌杀不消耗手牌"), C.GetZones().GetHandCards(0).Num(), HandBeforeZero);
		TestEqual(TEXT("零底牌杀命中席 1 扣 1 血"), C.FindPlayer(1)->CurrentHp, 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25SubEffectBudgetTest, "HeroKill.S25.Seals.AppendedSubEffectBudgetAndOrder", HeroKillS25GateTests::Flags)
bool FHeroKillS25SubEffectBudgetTest::RunTest(const FString& Parameters)
{
	FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_25G_ORD"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 9999,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2513ULL, 2513ULL, { TEXT("SK_25G_ORD") }, {}, { { TEXT("SK_25G_ORD"), Sk } });
	Req.Seat0Hero.SupportSealSlotCount = 2;
	Req.SupportSealsById.Add(TEXT("SUP_SUB_A"), HeroKillS25GateTests::MakeSubEffectSeal(TEXT("SUP_SUB_A"), TEXT("SK_25G_ORD"), TEXT("OnSuccess"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Req.SupportSealsById.Add(TEXT("SUP_SUB_B"), HeroKillS25GateTests::MakeSubEffectSeal(TEXT("SUP_SUB_B"), TEXT("SK_25G_ORD"), TEXT("OnSuccess"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Req.Seat0Seals = {
		{ EHeroKillSealCategory::Support, 0, TEXT("SUP_SUB_A"), 1 },
		{ EHeroKillSealCategory::Support, 1, TEXT("SUP_SUB_B"), 1 }
	};
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	if (!TestTrue(TEXT("推进至首问"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("确认后按确定性顺序执行主+2追加共摸 3"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("手牌 +3"), K.GetZones().GetHandCards(0).Num(), Hand0 + 3);
	auto& Active = Req.SkillsById.FindChecked(TEXT("SK_25G_ORD"));
	Active.TriggerMode = EHeroKillSkillTriggerMode::Active;
	Active.ListenTiming.Reset();
	Active.BaseProbBp = 10000;
	Req.Seat0Hero.InitialHp = 2;
	auto& Heal = Req.SupportSealsById.FindChecked(TEXT("SUP_SUB_A")).Modifiers[0];
	Heal.Priority = 20;
	Heal.Value.SubEffect.Effect = HKLoadoutParity::MakeEffect(TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1);
	auto& Draw = Req.SupportSealsById.FindChecked(TEXT("SUP_SUB_B")).Modifiers[0];
	Draw.Priority = 10;
	Draw.Value.SubEffect.Effect = HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2);
	for (int32 Slots : {3, 2})
	{
		auto Cfg = HKLoadoutParity::MakeConfig(Req, true);
		Cfg.MaxRootBudget = Slots;
		FHKBattleFlowKernel Live;
		if (!TestTrue(TEXT("主动技预算局"), Live.TryStart(Cfg, Err))) return false;
		const int32 StartHand = Live.GetZones().GetHandCards(0).Num();
		const bool bOk = Live.TryActivateActiveSkill(0, Active.SkillId, {}, 0, Err);
		TestEqual(TEXT("三格够用两格拒绝末项"), bOk, Slots == 3);
		TestEqual(TEXT("高优先级回血先提交"), Live.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("主摸一及末项摸二"), Live.GetZones().GetHandCards(0).Num(), StartHand + (Slots == 3 ? 3 : 1));
		TestEqual(TEXT("少一格封口"), Live.GetOutcome(), Slots == 3 ? EHKBattleOutcome::InProgress : EHKBattleOutcome::Faulted);
		if (Slots == 3)
		{
			int32 HealIdx = INDEX_NONE, DrawIdx = INDEX_NONE;
			for (int32 i = 0; i < Live.GetExecutionLog().Num(); ++i)
			{
				if (Live.GetExecutionLog()[i].Contains(TEXT("Appended=SUP_SUB_A"))) HealIdx = i;
				if (Live.GetExecutionLog()[i].Contains(TEXT("Appended=SUP_SUB_B"))) DrawIdx = i;
			}
			TestTrue(TEXT("高优回血子效果先于低优摸牌执行"), HealIdx != INDEX_NONE && DrawIdx != INDEX_NONE && HealIdx < DrawIdx);
		}
		else TestTrue(TEXT("超限保留有效诊断"), Live.GetDiagnostic().bValid);
		TestTrue(TEXT("超限也须守恒"), Live.GetZones().VerifyConservation(Err));
	}
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25NumericConsumptionTest, "HeroKill.S25.Seals.NumericDistanceTargetCountAndDiagnostics", HeroKillS25GateTests::Flags)
bool FHeroKillS25NumericConsumptionTest::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;
	// 复用 M5 已验真实转化杀、辅印加减距离、TargetCount 压零、未消费参数诊断及支付失距完整链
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
	DrawEff.Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(1));
	SimpleDraw.Effects.Add(DrawEff);

	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(
		2514ULL, 2514001ULL, { ConvStrikeId, SimpleDrawId }, {}, { { ConvStrikeId, ConvStrike }, { SimpleDrawId, SimpleDraw } });
	Req.Seat0Hero.SupportSealSlotCount = 2;
	Req.SupportSealsById.Add(TEXT("SEAL_DIST_PLUS"), MakeIntSeal(TEXT("SEAL_DIST_PLUS"), ConvStrikeId, EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("Distance"), 1));
	Req.SupportSealsById.Add(TEXT("SEAL_DIST_MINUS"), MakeIntSeal(TEXT("SEAL_DIST_MINUS"), ConvStrikeId, EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("Distance"), -1));
	Req.SupportSealsById.Add(TEXT("SEAL_TARGET_ZERO"), MakeIntSeal(TEXT("SEAL_TARGET_ZERO"), SimpleDrawId, EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("TargetCount"), -1));
	Req.SupportSealsById.Add(TEXT("SEAL_UNSUP_DIST"), MakeIntSeal(TEXT("SEAL_UNSUP_DIST"), SimpleDrawId, EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("Distance"), 1));
	Req.SupportSealsById.Add(TEXT("SEAL_UNREAD_DMG"), MakeIntSeal(TEXT("SEAL_UNREAD_DMG"), SimpleDrawId, EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("Damage"), 1));

	FHKBattleFlowStartConfig Cfg = MakeConfig(Req, false);
	FHKCardEquipRuleInfo& HorseRule = Cfg.EquipRulesByCardId.FindOrAdd(TEXT("CARD_HORSE_DEF"));
	HorseRule.bIsEquipment = true; HorseRule.Slot = EHeroKillEquipmentSlot::DefensiveHorse; HorseRule.DefensiveDistanceDelta = 1;
	FHKCardEquipRuleInfo& WeaponRule = Cfg.EquipRulesByCardId.FindOrAdd(TEXT("CARD_WEAPON_R2"));
	WeaponRule.bIsEquipment = true; WeaponRule.Slot = EHeroKillEquipmentSlot::Weapon; WeaponRule.AttackRange = 2;
	FHeroKillDeckEntry WeaponEntry;
	WeaponEntry.CardId = TEXT("CARD_WEAPON_R2"); WeaponEntry.Suit = EHeroKillCardSuit::Spade;
	FHeroKillCardRank::TryCreatePhysical(5, WeaponEntry.Rank); WeaponEntry.Count = 1;
	Cfg.Deck.Entries.Add(WeaponEntry); Cfg.Deck.ExpectedTotalCount += 1;

	FHKBattleFlowKernel Kernel; FString Err;
	if (!TestTrue(TEXT("127 夹具开局"), Kernel.TryStart(Cfg, Err))
		|| !TestTrue(TEXT("推进到出牌阶段"), AdvanceToPlay(Kernel, Err)))
	{
		AddError(Err);
		return false;
	}
	auto EquipSupport = [&](int32 SlotIdx, const TCHAR* SealId)
	{
		return Kernel.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, SlotIdx, SealId, 1 }, Err);
	};

	// 1. TargetCount 压零拒绝、未消费参数诊断及卸印恢复
	TestTrue(TEXT("装TargetCount-1辅印"), EquipSupport(0, TEXT("SEAL_TARGET_ZERO")));
	const int32 HandBeforeZero = Kernel.GetZones().GetHandCards(0).Num();
	TestFalse(TEXT("TargetCount压零拒绝发动"), Kernel.TryActivateActiveSkill(0, SimpleDrawId, {}, 0, Err));
	TestTrue(TEXT("报错指明目标数量修正后无合法目标"), Err.Contains(TEXT("目标数量修正后无合法目标")));
	TestEqual(TEXT("拒绝后手牌不变"), Kernel.GetZones().GetHandCards(0).Num(), HandBeforeZero);
	TestEqual(TEXT("拒绝后计次不变"), FindSource(Kernel, 0, SimpleDrawId)->UsedThisMatch, 0);

	for (const TCHAR* BadSeal : { TEXT("SEAL_UNSUP_DIST"), TEXT("SEAL_UNREAD_DMG") })
	{
		TestTrue(TEXT("装不适用数值辅印"), EquipSupport(1, BadSeal));
		const TArray<FHeroKillSealBindingDiagnostic> Diags = Kernel.GetSeatLoadoutDiagnostics(0);
		TestTrue(TEXT("产出UnsupportedNumericParam诊断"), Diags.ContainsByPredicate([&](const FHeroKillSealBindingDiagnostic& D)
		{
			return D.ModifierId == BadSeal && D.Reason == TEXT("Inactive: UnsupportedNumericParam");
		}));
	}
	FHKEffectiveSkill Effective;
	const auto* DrawSource = FindSource(Kernel, 0, SimpleDrawId);
	if (!TestTrue(TEXT("读取实际生效定义"), DrawSource && Kernel.GetLoadoutRuntime().ResolveEffectiveSkill(
		DrawSource->SourceInstanceId, 0, Kernel.GetRegistry(), [&](int32 Seat) { return Kernel.FindPlayer(Seat)->bAlive; }, Effective))) return false;
	const auto* Damage = Effective.Definition.Effects[0].Params.Find(TEXT("Damage"));
	int32 DamageValue = 0;
	TestTrue(TEXT("无人读取的 Damage 保留原值1"), Damage && Damage->TryGetInt(DamageValue) && DamageValue == 1);
	TestTrue(TEXT("卸下TargetCount-1与诊断印"), EquipSupport(0, TEXT("")) && EquipSupport(1, TEXT("")));
	TestTrue(TEXT("卸印后简摸恢复合法"), Kernel.TryActivateActiveSkill(0, SimpleDrawId, {}, 0, Err));
	TestEqual(TEXT("卸印恢复摸1牌"), Kernel.GetZones().GetHandCards(0).Num(), HandBeforeZero + 1);

	// 2. 转化杀距离消费：无印超距 -> +1 合法 -> 叠 -1 再超距 -> 支付武器失距 -> 卸 -1 真实命中
	int32 HorseId = FindCard(Kernel, 1, TEXT("CARD_HORSE_DEF"));
	if (HorseId == FHeroKillEntityCard::InvalidEntityCardId)
	{
		for (int32 CId : Kernel.GetZones().GetDrawPile())
		{
			if (Kernel.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_HORSE_DEF")) { HorseId = CId; break; }
		}
	}
	TestTrue(TEXT("给席1装防御马(距离变为2)"), Kernel.TestOnly_MoveCardDirect(HorseId, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Err));

	const FHKSourceInstance* ConvInst = FindSource(Kernel, 0, ConvStrikeId);
	FHKStrikeActionInput ConvStrikeIn;
	ConvStrikeIn.AttackerSeat = 0;
	ConvStrikeIn.BackingCardIds = { Kernel.GetZones().GetHandCards(0)[0] };
	ConvStrikeIn.TargetSeats = { 1 };
	ConvStrikeIn.SourceKey = ConvStrikeId;
	ConvStrikeIn.SourceInstanceId = ConvInst->SourceInstanceId;
	ConvStrikeIn.SourceGeneration = ConvInst->SourceGeneration;
	uint64 StrikeEv = 0ULL;

	TestFalse(TEXT("无距离印时预览超距被拒"), Kernel.PreviewStrikeEligibility(ConvStrikeIn, Err));
	TestFalse(TEXT("无距离印时提交超距被拒"), Kernel.TryBeginStrike(ConvStrikeIn, StrikeEv, Err));
	TestEqual(TEXT("无印被拒未扣次"), FindSource(Kernel, 0, ConvStrikeId)->UsedThisMatch, 0);

	TestTrue(TEXT("装配Distance+1辅印"), EquipSupport(0, TEXT("SEAL_DIST_PLUS")));
	const auto MoveBefore = Kernel.GetZones().GetLastMoveSeq();
	const auto SkillBefore = SkillDraws(Kernel);
	{
		FHKStrikeActionInput Intent = ConvStrikeIn;
		TestTrue(TEXT("装配Distance+1后设置意图"), Kernel.TrySetStrikeIntent(Intent, Err));
		TestFalse(TEXT("错席取消拒绝"), Kernel.TryCancelStrikeIntent(1, Err));
		TestTrue(TEXT("本席取消"), Kernel.TryCancelStrikeIntent(0, Err));
		TestFalse(TEXT("取消后不能提交"), Kernel.TryCommitStrikeIntent(0, StrikeEv, Err));
	}
	TestEqual(TEXT("取消意图后零移牌"), Kernel.GetZones().GetLastMoveSeq(), MoveBefore);
	TestEqual(TEXT("取消后零抽样"), SkillDraws(Kernel), SkillBefore);
	TestEqual(TEXT("取消后零计次"), FindSource(Kernel, 0, ConvStrikeId)->UsedThisMatch, 0);
	TestTrue(TEXT("再叠Distance-1抵消回0"), EquipSupport(1, TEXT("SEAL_DIST_MINUS")));
	TestFalse(TEXT("抵消后预览再次超距被拒"), Kernel.PreviewStrikeEligibility(ConvStrikeIn, Err));

	int32 WeaponId = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : Kernel.GetZones().GetDrawPile())
	{
		if (Kernel.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_WEAPON_R2")) { WeaponId = CId; break; }
	}
	if (WeaponId == FHeroKillEntityCard::InvalidEntityCardId)
	{
		WeaponId = FindCard(Kernel, 0, TEXT("CARD_WEAPON_R2"));
		if (WeaponId == FHeroKillEntityCard::InvalidEntityCardId) WeaponId = FindCard(Kernel, 1, TEXT("CARD_WEAPON_R2"));
	}
	TestTrue(TEXT("给席0装备射程2武器"), Kernel.TestOnly_MoveCardDirect(WeaponId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
	FHKStrikeActionInput PayWeaponStrike = ConvStrikeIn;
	PayWeaponStrike.BackingCardIds = { WeaponId };
	TestFalse(TEXT("以武器作底牌支付后失距被拒"), Kernel.TryBeginStrike(PayWeaponStrike, StrikeEv, Err));
	TestTrue(TEXT("明确因支付后失距拒绝"), Err.Contains(TEXT("支付移出装备后目标超出剩余攻击范围")));

	TestTrue(TEXT("卸下Distance-1保留Distance+1"), EquipSupport(1, TEXT("")));
	if (!TestTrue(TEXT("保留Distance+1真实出转化杀命中"), Kernel.TrySetStrikeIntent(PayWeaponStrike, Err) && Kernel.TryCommitStrikeIntent(0, StrikeEv, Err) && DeclineAll(Kernel, Err)))
	{
		AddError(Err);
		return false;
	}
	TestEqual(TEXT("转化杀真实生效后目标掉1血"), Kernel.FindPlayer(1)->CurrentHp, 3);
	TestEqual(TEXT("转化杀真实生效后计次为1"), FindSource(Kernel, 0, ConvStrikeId)->UsedThisMatch, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25RealStrikeMandatoryCostTest, "HeroKill.S25.Seals.RealStrikeMandatoryCostIsolation", HeroKillS25GateTests::Flags)
bool FHeroKillS25RealStrikeMandatoryCostTest::RunTest(const FString& Parameters)
{
	// 补证 130（对照 21ded6f S25 L579～729）：分别覆盖伤前增伤（BeforeStrikeDamage）与被闪摸牌（AfterStrikeDefended）两种强制技加费隔离
	const TCHAR* BeforeDmgId = TEXT("SK_25G_MAND_BEFORE_DMG");
	const TCHAR* AfterDefId = TEXT("SK_25G_MAND_AFTER_DEF");
	FHeroKillSkillDefinition BeforeDmg = HKLoadoutParity::MakeSkill(BeforeDmgId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("BeforeStrikeDamage"), TEXT("Other"), 10000,
		HKLoadoutParity::MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), 1));
	FHeroKillSkillDefinition AfterDef = HKLoadoutParity::MakeSkill(AfterDefId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterStrikeDefended"), TEXT("None"), 10000,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2515ULL, 2515ULL, { BeforeDmgId, AfterDefId }, {},
		{ { BeforeDmgId, BeforeDmg }, { AfterDefId, AfterDef } });
	Req.Seat0Hero.SupportSealSlotCount = 2;
	Req.SupportSealsById.Add(TEXT("SUP_MC_BEFORE"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_MC_BEFORE"), BeforeDmgId, EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("DiscardCount"), 1));
	Req.SupportSealsById.Add(TEXT("SUP_MC_AFTER"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_MC_AFTER"), AfterDefId, EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("DiscardCount"), 1));
	Req.Seat0Seals = {
		{ EHeroKillSealCategory::Support, 0, TEXT("SUP_MC_BEFORE"), 1 },
		{ EHeroKillSealCategory::Support, 1, TEXT("SUP_MC_AFTER"), 1 }
	};
	for (const bool bDefendWithDodge : { false, true })
	{
		auto Cfg = HKLoadoutParity::MakeConfig(Req, true);
		Cfg.BattleId = bDefendWithDodge ? 2522ULL : 2521ULL;
		if (bDefendWithDodge) Cfg.Deck.Entries[1].CardId = TEXT("CARD_DODGE");
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("实杀强制加费隔离局开局"), K.TryStart(Cfg, Err))) return false;
		int32 StrikeId = FHeroKillEntityCard::InvalidEntityCardId;
		for (int32 CId : K.GetZones().GetHandCards(0))
			if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId); C && C->CardId == TEXT("CARD_STRIKE")) { StrikeId = CId; break; }
		const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
		const int32 Hp1 = K.FindPlayer(1)->CurrentHp;
		const auto BeforeRoll = HKLoadoutParity::SkillDraws(K);
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("实杀挂起防御"), K.TryBeginStrike(In, Ev, Err))) return false;
		if (bDefendWithDodge)
		{
			auto Dodge = HKLoadoutParity::Reply(K, true);
			for (int32 Id : K.GetZones().GetHandCards(1))
				if (K.GetZones().FindEntityCard(Id)->CardId == TEXT("CARD_DODGE")) { Dodge.ChosenEntityCardId = Id; break; }
			TestTrue(TEXT("交闪免伤且被闪强制技隔离不崩"), K.SubmitDecision(Dodge, Err));
		}
		else
		{
			TestTrue(TEXT("放弃防御承伤且伤前强制技隔离不崩"), HKLoadoutParity::DeclineAll(K, Err));
		}
		const TCHAR* ExpectedSkill = bDefendWithDodge ? AfterDefId : BeforeDmgId;
		TestEqual(TEXT("对局继续"), K.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("仅扣原杀，零技能弃牌与零误摸"), K.GetZones().GetHandCards(0).Num(), Hand0 - 1);
		TestEqual(TEXT("体力按原规则结算"), K.FindPlayer(1)->CurrentHp, bDefendWithDodge ? Hp1 : Hp1 - 1);
		const auto* Inst = HKLoadoutParity::FindSource(K, 0, ExpectedSkill);
		TestTrue(TEXT("被隔离强制技零计次"), Inst && !Inst->UsedThisTurn && !Inst->UsedThisMatch);
		TestEqual(TEXT("技能随机流零消耗"), HKLoadoutParity::SkillDraws(K), BeforeRoll);
		TestTrue(TEXT("隔离日志精确指向目标强制技"), K.GetExecutionLog().ContainsByPredicate([ExpectedSkill](const FString& Line)
		{
			return Line.Contains(TEXT("ListenerSkipped:")) && Line.Contains(ExpectedSkill);
		}));
		TestTrue(TEXT("隔离后可结束出牌且守恒"), K.TryEndPlay(0, Err) && K.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25NestedSuspendAppendedTest, "HeroKill.S25.Seals.NestedSuspendAppendedOrderAndBudget", HeroKillS25GateTests::Flags)
bool FHeroKillS25NestedSuspendAppendedTest::RunTest(const FString& Parameters)
{
	FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_25G_NEST"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 9999,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Sk.Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2516ULL, 2516ULL, { TEXT("SK_25G_NEST") }, {}, { { TEXT("SK_25G_NEST"), Sk } });
	Req.Seat0Hero.SupportSealSlotCount = 1;
	Req.SupportSealsById.Add(TEXT("SUP_NEST_SUB"), HeroKillS25GateTests::MakeSubEffectSeal(TEXT("SUP_NEST_SUB"), TEXT("SK_25G_NEST"), TEXT("OnSuccess"), TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Req.Seat0Seals = { { EHeroKillSealCategory::Support, 0, TEXT("SUP_NEST_SUB"), 1 } };
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	if (!TestTrue(TEXT("推进至首问"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("确认后挂起于延迟选目标"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("挂起于 LoadoutEffectTargetSelect"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::LoadoutEffectTargetSelect);
	FHKFlowDecisionSubmission Pick = HKLoadoutParity::Reply(K, true); Pick.ChosenTargetSeat = 0;
	TestTrue(TEXT("选目标后顺序执行主效果与追加子效果共摸 2"), K.SubmitDecision(Pick, Err));
	TestEqual(TEXT("手牌 +2"), K.GetZones().GetHandCards(0).Num(), Hand0 + 2);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
