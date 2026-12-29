// 版权与工程归属：HeroKill
// 职责：覆盖 Step 25 四象限跨来源联动与目标阵亡、等价辅槽交换不变性、限次/费用/条件与追加子效果边界（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，3 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS25TestInternal
{
	FHKLoadoutTestRequest MakeFourQuadrantRequest(
		int32 MainAmpProbBp,
		int32 DefMitigateProbBp,
		int32 DefenderInitialHp)
	{
		const TCHAR* InnateDrawSkillId = TEXT("SKILL_S25_INNATE_DRAW");
		const TCHAR* MainAmpSkillId = TEXT("SKILL_S25_MAIN_AMP");
		const TCHAR* DefBaseSkillId = TEXT("SKILL_S25_DEF_BASE");
		const TCHAR* MainAmpSealId = TEXT("MAIN_S25_AMP");
		const TCHAR* SupportDefSealId = TEXT("SUPPORT_S25_DEF_MITIGATE");

		FHeroKillSkillDefinition InnateDraw = HKLoadoutParity::MakeSkill(
			InnateDrawSkillId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterDealDamage"), TEXT("Self"), 9999,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		InnateDraw.LimitPerTurn = 1;

		FHeroKillSkillDefinition MainAmp = HKLoadoutParity::MakeSkill(
			MainAmpSkillId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("BeforeStrikeDamage"), TEXT("Other"), MainAmpProbBp,
			HKLoadoutParity::MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), 1));
		MainAmp.SourceCategory = EHeroKillSkillDefSource::MainSeal;
		MainAmp.LimitPerTurn = 1;

		FHeroKillSkillDefinition DefBase = HKLoadoutParity::MakeSkill(
			DefBaseSkillId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("BeforeStrikeDamage"), TEXT("Self"), 5000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), 0));
		DefBase.LimitPerTurn = 1;

		FHKLoadoutTestRequest Request = HeroKillS21TestInternal::MakeBaseRequest(
			2501ULL, 2501001ULL, { InnateDrawSkillId }, { DefBaseSkillId },
			{ { InnateDrawSkillId, InnateDraw }, { MainAmpSkillId, MainAmp }, { DefBaseSkillId, DefBase } });
		Request.Seat0Hero.MainSealSlotCount = 1;
		Request.Seat0Hero.SupportSealSlotCount = 1;
		Request.Seat1Hero.InitialHp = DefenderInitialHp;
		Request.Seat1Hero.MainSealSlotCount = 1;
		Request.Seat1Hero.SupportSealSlotCount = 1;

		FHeroKillMainSealDefinition MainSeal;
		MainSeal.SealId = MainAmpSealId;
		MainSeal.GrantedSkillIds.Add(MainAmpSkillId);
		MainSeal.Levels.AddDefaulted_GetRef().Level = 1;
		Request.MainSealsById.Add(MainAmpSealId, MainSeal);

		FHeroKillSupportSealDefinition DefSupport;
		DefSupport.SealId = SupportDefSealId;
		DefSupport.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition ProbMod;
		ProbMod.ModifierId = TEXT("S25_DEF_PROB");
		ProbMod.Scope = EHeroKillSealBindingScope::Owner;
		ProbMod.TargetSkillId = DefBaseSkillId;
		ProbMod.Kind = EHeroKillSealModifierKind::Probability;
		ProbMod.Op = EHeroKillSealModifierOp::Override;
		ProbMod.Parameter = TEXT("BaseProbBp");
		ProbMod.Value = FHeroKillSealModifierValue::MakeInt(DefMitigateProbBp);
		ProbMod.Priority = 10;
		DefSupport.Modifiers.Add(ProbMod);

		FHeroKillSealModifierDefinition SubMod;
		SubMod.ModifierId = TEXT("S25_DEF_SUB_MITIGATE");
		SubMod.Scope = EHeroKillSealBindingScope::Owner;
		SubMod.TargetSkillId = DefBaseSkillId;
		SubMod.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
		SubMod.Op = EHeroKillSealModifierOp::AppendEffect;
		SubMod.Parameter = TEXT("Effects");
		SubMod.Priority = 10;
		SubMod.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		SubMod.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
		SubMod.Value.SubEffect.ConditionIds.Add(TEXT("COND_OWNER_ALIVE"));
		SubMod.Value.SubEffect.Effect = HKLoadoutParity::MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), -1);
		DefSupport.Modifiers.Add(SubMod);
		Request.SupportSealsById.Add(SupportDefSealId, DefSupport);

		Request.Seat0Seals = { { EHeroKillSealCategory::Main, 0, MainAmpSealId, 1 } };
		Request.Seat1Seals = { { EHeroKillSealCategory::Support, 0, SupportDefSealId, 1 } };
		return Request;
	}
}

namespace HeroKillS25KernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static int32 FindStrikeCard(const FHKBattleFlowKernel& K, int32 Seat)
	{
		for (int32 CId : K.GetZones().GetHandCards(Seat))
		{
			if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
			{
				if (C->CardId == TEXT("CARD_STRIKE")) return CId;
			}
		}
		return FHeroKillEntityCard::InvalidEntityCardId;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25FourQuadrantTest, "HeroKill.S25.Seals.FourQuadrantAndTargetDeath", HeroKillS25KernelTests::Flags)
bool FHeroKillS25FourQuadrantTest::RunTest(const FString& Parameters)
{
	// 复用 MakeFourQuadrantRequest：英雄自带 AfterDealDamage 摸牌 + 主印 BeforeStrikeDamage 增伤 + 防守方辅印追加子效果减伤
	struct FCase { const TCHAR* Name; int32 AmpBp; int32 MitBp; int32 DefHp; int32 ExpectHp; bool bExpectAlive; bool bExpectPostDraw; int32 ExpectDraws; int32 ExpectInnateUsed; };
	const FCase Cases[] = {
		{ TEXT("都失败_1伤摸牌"), 1, 1, 4, 3, true, true, 3, 1 },
		{ TEXT("仅攻成_2伤摸牌"), 9999, 1, 4, 2, true, true, 3, 1 },
		{ TEXT("仅防成_0伤不摸"), 1, 9999, 4, 4, true, false, 2, 0 },
		{ TEXT("都成功_1伤摸牌"), 9999, 9999, 4, 3, true, true, 3, 1 },
		{ TEXT("致死_阵亡不摸"), 9999, 1, 2, 0, false, false, 2, 0 }
	};
	for (const FCase& C : Cases)
	{
		FHKLoadoutTestRequest Req = HeroKillS25TestInternal::MakeFourQuadrantRequest(C.AmpBp, C.MitBp, C.DefHp);
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(C.Name, K.TryStart(HKLoadoutParity::MakeConfig(Req, true), Err))) return false;
		const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
		const uint64 DrawsBefore = HKLoadoutParity::SkillDraws(K);
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { HeroKillS25KernelTests::FindStrikeCard(K, 0) }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(C.Name, K.TryBeginStrike(In, Ev, Err));
		if (!C.bExpectAlive)
		{
			TestEqual(TEXT("致死前先开放闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
			if (!TestTrue(TEXT("放弃闪"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err))) return false;
			TestEqual(TEXT("致死伤害先问求药"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
			TestEqual(TEXT("伤者先自救"), K.GetOpenRequest().ResponderSeat, 1);
			TestTrue(TEXT("明确放弃自救"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(C.Name, HKLoadoutParity::DeclineAll(K, Err));
		TestEqual(C.Name, K.FindPlayer(1)->CurrentHp, C.ExpectHp);
		TestEqual(C.Name, K.FindPlayer(1)->bAlive, C.bExpectAlive);
		TestEqual(C.Name, K.GetZones().GetHandCards(0).Num(), Hand0 - 1 + (C.bExpectPostDraw ? 1 : 0));
		TestEqual(FString::Printf(TEXT("[%s] 技能随机流消耗次数"), C.Name), static_cast<int32>(HKLoadoutParity::SkillDraws(K) - DrawsBefore), C.ExpectDraws);
		const FHKSourceInstance* InnateSrc = HKLoadoutParity::FindSource(K, 0, TEXT("SKILL_S25_INNATE_DRAW"));
		const FHKSourceInstance* MainSrc = HKLoadoutParity::FindSource(K, 0, TEXT("SKILL_S25_MAIN_AMP"));
		TestTrue(FString::Printf(TEXT("[%s] 自带技回合计次"), C.Name), InnateSrc && InnateSrc->UsedThisTurn == C.ExpectInnateUsed);
		TestTrue(FString::Printf(TEXT("[%s] 主印整局计次=1"), C.Name), MainSrc && MainSrc->UsedThisMatch == 1);
		// 逐来源日志与各来源自然分母分别核对（非仅凭记录条数）
		const auto* Defense = HKLoadoutParity::FindSource(K, 1, TEXT("SKILL_S25_DEF_BASE"));
		if (!TestNotNull(TEXT("防方来源"), Defense)) return false;
		TestEqual(TEXT("防方回合计次"), Defense->UsedThisTurn, 1);
		TestEqual(TEXT("防方整局计次"), Defense->UsedThisMatch, 1);
		TestEqual(TEXT("主印回合计次"), MainSrc->UsedThisTurn, 1);
		TestEqual(TEXT("自带技整局计次"), InnateSrc->UsedThisMatch, C.ExpectInnateUsed);
		int32 Appended = 0;
		for (const auto& Log : K.GetExecutionLog())
		{
			if (Log.Contains(TEXT("LoadoutEffect:SKILL_S25_DEF_BASE:")) && Log.Contains(TEXT(":Appended="))) ++Appended;
		}
		TestEqual(TEXT("防方追加子效果次数"), Appended, C.MitBp == 9999 ? 1 : 0);
		const TArray<FHKProbJudgmentRecord>& Recs = K.GetProbabilityRuntime().GetRecords();
		if (!TestTrue(TEXT("攻防均有判定记录"), Recs.Num() >= 2)) return false;
		TestEqual(TEXT("先攻后防"), Recs[0].SourceId, FString(TEXT("SKILL_S25_MAIN_AMP")));
		TestEqual(TEXT("防方次序"), Recs[1].SourceId, FString(TEXT("SKILL_S25_DEF_BASE")));
		TestEqual(TEXT("攻方判定成败"), Recs[0].bSuccess, C.AmpBp == 9999);
		TestEqual(TEXT("防方判定成败"), Recs[1].bSuccess, C.MitBp == 9999);
		TestEqual(FString::Printf(TEXT("[%s] 概率记录条数"), C.Name), Recs.Num(), C.ExpectDraws);
		int64 AmpDenom = 0, DefDenom = 0, InnateDenom = 0;
		bool bHasAmpLog = false, bHasDefLog = false;
		for (const FHKProbJudgmentRecord& R : Recs)
		{
			FHeroKillFunnelKey Key;
			Key.SourceId = R.SourceId; Key.Level = R.Level; Key.JudgmentUnit = R.UnitLabel; Key.FinalThreshold = R.FinalThreshold;
			const FHeroKillFunnelCounts* FC = K.GetProbabilityRuntime().GetFunnel().Find(Key);
			const int64 Nat = (FC != nullptr) ? FC->NaturalJudgments : 0LL;
			if (FC) TestEqual(TEXT("逐来源自然成功数"), FC->NaturalSuccesses, R.bSuccess ? 1LL : 0LL);
			if (R.SourceId == TEXT("SKILL_S25_MAIN_AMP")) { bHasAmpLog = true; AmpDenom = Nat; }
			else if (R.SourceId == TEXT("SKILL_S25_DEF_BASE")) { bHasDefLog = true; DefDenom = Nat; }
			else if (R.SourceId == TEXT("SKILL_S25_INNATE_DRAW")) { InnateDenom = Nat; }
		}
		TestEqual(FString::Printf(TEXT("[%s] 攻方主印自然分母=1"), C.Name), AmpDenom, 1LL);
		TestEqual(FString::Printf(TEXT("[%s] 防方辅印自然分母=1"), C.Name), DefDenom, 1LL);
		TestEqual(FString::Printf(TEXT("[%s] 自带伤后摸牌自然分母"), C.Name), InnateDenom, static_cast<int64>(C.ExpectInnateUsed));
		TestTrue(FString::Printf(TEXT("[%s] 逐来源日志含主印与防方来源"), C.Name), bHasAmpLog && bHasDefLog);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25SlotSwapInvarianceTest, "HeroKill.S25.Seals.EquivalentSupportSlotSwapInvariance", HeroKillS25KernelTests::Flags)
bool FHeroKillS25SlotSwapInvarianceTest::RunTest(const FString& Parameters)
{
	auto RunOrder = [&](bool bSwap) -> TPair<int32, FString>
	{
		FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_25_SWAP"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 4000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2502ULL, 2502ULL, { TEXT("SK_25_SWAP") }, {}, { { TEXT("SK_25_SWAP"), Sk } });
		Req.Seat0Hero.SupportSealSlotCount = 2;
		Req.SupportSealsById.Add(TEXT("SUP_A"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_A"), TEXT("SK_25_SWAP"), EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::AddBp, TEXT("BaseProbBp"), 500));
		Req.SupportSealsById.Add(TEXT("SUP_B"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_B"), TEXT("SK_25_SWAP"), EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::AddBp, TEXT("BaseProbBp"), 700));
		Req.Seat0Seals = bSwap
			? TArray<FHeroKillSealSlot>{ { EHeroKillSealCategory::Support, 0, TEXT("SUP_B"), 1 }, { EHeroKillSealCategory::Support, 1, TEXT("SUP_A"), 1 } }
			: TArray<FHeroKillSealSlot>{ { EHeroKillSealCategory::Support, 0, TEXT("SUP_A"), 1 }, { EHeroKillSealCategory::Support, 1, TEXT("SUP_B"), 1 } };
		FHKBattleFlowKernel K; FString Err;
		K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err);
		auto Eff = HKLoadoutParity::Resolve(K, HKLoadoutParity::FindSource(K, 0, TEXT("SK_25_SWAP")), 0);
		FHeroKillProbPipelineResult Res; FString PErr;
		const bool bOk = Eff.IsSet() && FHeroKillProbPipeline::TryEvaluate(Eff->Definition.BaseProbBp, Eff->ProbModifiers, Res, PErr);
		auto& Paid = Req.SkillsById.FindChecked(TEXT("SK_25_SWAP"));
		Paid.Cost.DiscardCount = Paid.CostDiscardCount = 2;
		Paid.LimitPerTurn = 1;
		for (bool bSuccess : {false, true})
		{
			FHKBattleFlowKernel Live;
			if (!TestTrue(TEXT("换槽实付局"), Live.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err)
				&& HKLoadoutParity::AdvanceToSkillAsk(Live, Err))) break;
			const auto Hand = Live.GetZones().GetHandCards(0);
			if (!TestTrue(TEXT("足两费"), Hand.Num() >= 2)) break;
			const int32 Hp = Live.FindPlayer(0)->CurrentHp;
			const auto Seq = Live.GetOpenRequest().RequestSeq;
			TestFalse(TEXT("缺一费"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, true, {Hand[0]}), Err));
			TestEqual(TEXT("缺费原号"), Live.GetOpenRequest().RequestSeq, Seq);
			TestEqual(TEXT("缺费手牌不变"), Live.GetZones().GetHandCards(0), Hand);
			Live.TestOnly_ForceNextLoadoutRoll(bSuccess ? EHeroKillPermyriadForce::Success : EHeroKillPermyriadForce::Fail);
			if (!TestTrue(TEXT("两费确认"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, true, {Hand[0], Hand[1]}), Err))) break;
			const auto& Logs = Live.GetProbabilityRuntime().GetRecords();
			TestTrue(TEXT("换槽实际阈值与结果"), Logs.Num() == 1 && Logs[0].FinalThreshold == 5200 && Logs[0].bSuccess == bSuccess);
			TestEqual(TEXT("支付后仅成功摸一"), Live.GetZones().GetHandCards(0).Num(), Hand.Num() - 2 + (bSuccess ? 1 : 0));
			TestEqual(TEXT("体力不变"), Live.FindPlayer(0)->CurrentHp, Hp);
			TestTrue(TEXT("两张费用均入弃堆"), Live.GetZones().GetDiscardPile().Contains(Hand[0]) && Live.GetZones().GetDiscardPile().Contains(Hand[1]));
		}
		return { bOk ? Res.Final : -1, bOk ? FString::Join(Res.Log, TEXT("|")) : FString() };
	};
	const auto A = RunOrder(false);
	const auto B = RunOrder(true);
	TestEqual(TEXT("辅槽互换最终阈值严格一致（5200）"), A.Key, 5200);
	TestEqual(TEXT("辅槽互换阈值不变"), A.Key, B.Key);
	TestEqual(TEXT("辅槽互换确定性修正顺序轨迹严格一致"), A.Value, B.Value);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25ModifierEdgeCasesTest, "HeroKill.S25.Seals.QuotaCostConditionAndSubEffectEdges", HeroKillS25KernelTests::Flags)
bool FHeroKillS25ModifierEdgeCasesTest::RunTest(const FString& Parameters)
{
	FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_25_EDGE"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 9999,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Sk.LimitPerTurn = 1;
	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2503ULL, 2503ULL, { TEXT("SK_25_EDGE") }, {}, { { TEXT("SK_25_EDGE"), Sk } });
	Req.Seat0Hero.SupportSealSlotCount = 2;
	Req.SupportSealsById.Add(TEXT("SUP_QUOTA"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_QUOTA"), TEXT("SK_25_EDGE"), EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("LimitPerTurn"), 1));
	Req.SupportSealsById.Add(TEXT("SUP_COST"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_COST"), TEXT("SK_25_EDGE"), EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("DiscardCount"), 1));
	Req.Seat0Seals = {
		{ EHeroKillSealCategory::Support, 0, TEXT("SUP_QUOTA"), 1 },
		{ EHeroKillSealCategory::Support, 1, TEXT("SUP_COST"), 1 }
	};
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	auto Eff = HKLoadoutParity::Resolve(K, HKLoadoutParity::FindSource(K, 0, TEXT("SK_25_EDGE")), 0);
	TestTrue(TEXT("有效定义求值成功"), Eff.IsSet());
	TestEqual(TEXT("限次辅印生效 1+1=2"), Eff->Definition.LimitPerTurn, 2);
	TestEqual(TEXT("加费辅印生效 0+1=1"), Eff->GetTotalCostCount(), 1);
	for (int32 Use : {1, 2})
	{
		if (!TestTrue(TEXT("同回合内可用"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
		const auto Hand = K.GetZones().GetHandCards(0);
		const auto Seq = K.GetOpenRequest().RequestSeq;
		TestFalse(TEXT("拒绝零费"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		TestEqual(TEXT("请求保持"), K.GetOpenRequest().RequestSeq, Seq);
		TestEqual(TEXT("拒绝保留费用"), K.GetZones().GetHandCards(0), Hand);
		K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("重提一张"), K.SubmitDecision(HKLoadoutParity::Reply(K, true, {Hand[0]}), Err));
		TestEqual(TEXT("扣次"), HKLoadoutParity::FindSource(K, 0, Sk.SkillId)->UsedThisTurn, Use);
		const int32 NormalDraw = K.GetPhase() == EHeroKillTurnPhase::Draw ? Req.DrawPerTurn : 0;
		TestEqual(TEXT("付一摸一并计入恢复后的正常摸牌"), K.GetZones().GetHandCards(0).Num(), Hand.Num() + NormalDraw);
	}
	TestTrue(TEXT("额度耗尽仍可推进"), K.TryAdvancePhase(Err));
	TestFalse(TEXT("同回合第三次无询问"), K.HasOpenRequest());

	// 补证 129：额度压零、费用截零、摸牌限幅与错误时点不执行
	{
		FHeroKillSkillDefinition EdgeSk = HKLoadoutParity::MakeSkill(TEXT("SK_25_CLAMP"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 10000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		EdgeSk.LimitPerTurn = 1;
		EdgeSk.Cost.DiscardCount = EdgeSk.CostDiscardCount = 1;

		auto ReqE = HeroKillS21TestInternal::MakeBaseRequest(25035ULL, 25035ULL, { EdgeSk.SkillId }, {}, { { EdgeSk.SkillId, EdgeSk } });
		ReqE.Seat0Hero.SupportSealSlotCount = 3;
		ReqE.SupportSealsById.Add(TEXT("SUP_Q_ZERO"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_Q_ZERO"), *EdgeSk.SkillId, EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("LimitPerTurn"), -2));
		ReqE.SupportSealsById.Add(TEXT("SUP_C_ZERO"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_C_ZERO"), *EdgeSk.SkillId, EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("DiscardCount"), -3));
		ReqE.SupportSealsById.Add(TEXT("SUP_D_CLAMP"), HKLoadoutParity::MakeIntSeal(TEXT("SUP_D_CLAMP"), *EdgeSk.SkillId, EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("DrawCount"), -5));
		FHeroKillSupportSealDefinition OnFailSub;
		OnFailSub.SealId = TEXT("SUP_ON_FAIL_ONLY");
		HKLoadoutParity::AddSubEffect(OnFailSub, TEXT("MOD_FAIL_ONLY"), *EdgeSk.SkillId, TEXT("OnFail"), HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
		ReqE.SupportSealsById.Add(OnFailSub.SealId, OnFailSub);

		// 1) 额度压零：bTurnLimitZeroed=true，整个回合不触发询问、零抽样
		ReqE.Seat0Seals = { { EHeroKillSealCategory::Support, 0, TEXT("SUP_Q_ZERO"), 1 } };
		FHKBattleFlowKernel KZ;
		if (!TestTrue(TEXT("额度压零局开局"), KZ.TryStart(HKLoadoutParity::MakeConfig(ReqE, false), Err))) return false;
		const auto EffZ = HKLoadoutParity::Resolve(KZ, HKLoadoutParity::FindSource(KZ, 0, EdgeSk.SkillId), 0);
		TestTrue(TEXT("有限限次压零标记生效"), EffZ.IsSet() && EffZ->bTurnLimitZeroed && EffZ->Definition.LimitPerTurn == 0);
		TestTrue(TEXT("额度压零推进至出牌全程不询问"), HKLoadoutParity::AdvanceToPlay(KZ, Err));
		TestEqual(TEXT("额度压零零计次"), HKLoadoutParity::FindSource(KZ, 0, EdgeSk.SkillId)->UsedThisMatch, 0);

		// 2) 费用截零 + 成功支下 OnFail 追加子效果不执行 + 摸牌下限限幅验证
		ReqE.Seat0Seals = {
			{ EHeroKillSealCategory::Support, 0, TEXT("SUP_C_ZERO"), 1 },
			{ EHeroKillSealCategory::Support, 1, OnFailSub.SealId, 1 }
		};
		FHKBattleFlowKernel KC;
		if (!TestTrue(TEXT("费用截零局开局"), KC.TryStart(HKLoadoutParity::MakeConfig(ReqE, false), Err)
			&& HKLoadoutParity::AdvanceToSkillAsk(KC, Err))) return false;
		const auto EffC = HKLoadoutParity::Resolve(KC, HKLoadoutParity::FindSource(KC, 0, EdgeSk.SkillId), 0);
		TestTrue(TEXT("费用截零不得为负"), EffC.IsSet() && EffC->GetTotalCostCount() == 0);
		const int32 HandBeforeC = KC.GetZones().GetHandCards(0).Num();
		KC.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("费用截零后空选牌直接确认成功"), KC.SubmitDecision(HKLoadoutParity::Reply(KC, true), Err));
		TestEqual(TEXT("仅执行主摸 1，OnFail 错时点追加不执行"), KC.GetZones().GetHandCards(0).Num(), HandBeforeC + 1);
		// 装入 DrawCount-5 辅印核查下限限幅不产生负摸牌
		TestTrue(TEXT("装摸牌负修正辅印"), KC.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 2, TEXT("SUP_D_CLAMP"), 1 }, Err));
		const auto EffD = HKLoadoutParity::Resolve(KC, HKLoadoutParity::FindSource(KC, 0, EdgeSk.SkillId), 0);
		int32 ClampedDraw = -1;
		TestTrue(TEXT("摸牌负修正限幅不小于 0"), EffD.IsSet() && EffD->Definition.Effects[0].Params.FindChecked(TEXT("DrawCount")).TryGetInt(ClampedDraw) && ClampedDraw >= 0);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
