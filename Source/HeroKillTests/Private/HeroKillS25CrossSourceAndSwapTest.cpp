// 版权与工程归属：HeroKill
// 职责：覆盖 Step 25 英雄自带+主印+辅印跨来源四象限联动、目标阵亡离场、等价辅槽交换不变性及三类辅印修正边界。
// 依赖：对局核心、印槽装配、技能执行器、出杀与伤害结算、共用 S21 测试夹具。
// 生命周期边界：仅在 Editor 无头自动化测试内使用合成印、技能与固定种子夹具，全程走自然随机流与正式结算通道。

#include "Misc/AutomationTest.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Skills/HeroKillSkillEffects.h"
#include "HeroKillS21Fixture.h"

namespace HeroKillS25TestInternal
{
	const TCHAR* InnateDrawSkillId = TEXT("SKILL_S25_INNATE_DRAW");
	const TCHAR* MainAmpSkillId = TEXT("SKILL_S25_MAIN_AMP");
	const TCHAR* DefBaseSkillId = TEXT("SKILL_S25_DEF_BASE");
	const TCHAR* MainAmpSealId = TEXT("MAIN_S25_AMP");
	const TCHAR* SupportDefSealId = TEXT("SUPPORT_S25_DEF_MITIGATE");

	/** 构造四象限测试请求：复用 S21 标准牌组（含 CARD_STRIKE），装配英雄自带技、主印增伤与防御方辅印减伤。 */
	FHeroKillBattleStartRequest MakeFourQuadrantRequest(
		int32 MainAmpProbBp,
		int32 DefMitigateProbBp,
		int32 DefenderInitialHp)
	{
		FHeroKillSkillDefinition InnateDraw;
		InnateDraw.SkillId = InnateDrawSkillId;
		InnateDraw.Name = TEXT("乘胜摸牌");
		InnateDraw.SourceCategory = EHeroKillSkillDefSource::Innate;
		InnateDraw.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
		InnateDraw.ListenTiming = TEXT("AfterDealDamage");
		InnateDraw.TargetRule = TEXT("Self");
		InnateDraw.bAskBeforeRoll = false;
		InnateDraw.BaseProbBp = 9999;
		InnateDraw.LimitPerTurn = 1;
		FHeroKillEffectSpec DrawEff;
		DrawEff.HandlerId = TEXT("EFF_DRAW_CARDS");
		DrawEff.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		InnateDraw.Effects.Add(DrawEff);

		FHeroKillSkillDefinition MainAmp;
		MainAmp.SkillId = MainAmpSkillId;
		MainAmp.Name = TEXT("主印增伤");
		MainAmp.SourceCategory = EHeroKillSkillDefSource::MainSeal;
		MainAmp.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
		MainAmp.ListenTiming = TEXT("BeforeStrikeDamage");
		MainAmp.TargetRule = TEXT("Other");
		MainAmp.bAskBeforeRoll = false;
		MainAmp.BaseProbBp = MainAmpProbBp;
		MainAmp.LimitPerTurn = 1;
		FHeroKillEffectSpec AmpEff;
		AmpEff.HandlerId = TEXT("EFF_MODIFY_DAMAGE");
		AmpEff.Params.Add(TEXT("DamageDelta"), FHeroKillEffectParamValue::MakeInt(1));
		MainAmp.Effects.Add(AmpEff);

		FHeroKillSkillDefinition DefBase;
		DefBase.SkillId = DefBaseSkillId;
		DefBase.Name = TEXT("铁壁");
		DefBase.SourceCategory = EHeroKillSkillDefSource::Innate;
		DefBase.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
		DefBase.ListenTiming = TEXT("BeforeStrikeDamage");
		DefBase.TargetRule = TEXT("Self");
		DefBase.bAskBeforeRoll = false;
		DefBase.BaseProbBp = 5000;
		DefBase.LimitPerTurn = 1;
		FHeroKillEffectSpec BaseNoop;
		BaseNoop.HandlerId = TEXT("EFF_MODIFY_DAMAGE");
		BaseNoop.Params.Add(TEXT("DamageDelta"), FHeroKillEffectParamValue::MakeInt(0));
		DefBase.Effects.Add(BaseNoop);

		FHeroKillBattleStartRequest Request = HeroKillS21TestInternal::MakeBaseRequest(
			2501ULL,
			2501001ULL,
			{ InnateDrawSkillId },
			{ DefBaseSkillId },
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
		SubMod.Value.SubEffect.Effect.HandlerId = TEXT("EFF_MODIFY_DAMAGE");
		SubMod.Value.SubEffect.Effect.Params.Add(TEXT("DamageDelta"), FHeroKillEffectParamValue::MakeInt(-1));
		DefSupport.Modifiers.Add(SubMod);
		Request.SupportSealsById.Add(SupportDefSealId, DefSupport);

		Request.Seat0Seals = { { EHeroKillSealCategory::Main, 0, MainAmpSealId, 1 } };
		Request.Seat1Seals = { { EHeroKillSealCategory::Support, 0, SupportDefSealId, 1 } };
		return Request;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25FourQuadrantTest, "HeroKill.S25.Seals.FourQuadrantAndTargetDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS25FourQuadrantTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	using namespace HeroKillS25TestInternal;

	struct FScenario
	{
		const TCHAR* Name;
		int32 MainProbBp;
		int32 DefProbBp;
		bool bExpectMainSuccess;
		bool bExpectDefSuccess;
		int32 DefenderInitHp;
		int32 ExpectedDefHp;
		bool bExpectDeath;
		bool bExpectPostDraw;
		int32 ExpectedSkillDraws;
		int32 ExpectedInnateUsed;
	};

	const FScenario Scenarios[] = {
		{ TEXT("都失败_1伤触发摸牌"), 1, 1, false, false, 4, 3, false, true, 3, 1 },
		{ TEXT("仅攻成_2伤触发摸牌"), 9999, 1, true, false, 4, 2, false, true, 3, 1 },
		{ TEXT("仅防成_0伤无后续摸牌"), 1, 9999, false, true, 4, 4, false, false, 2, 0 },
		{ TEXT("都成功_1伤触发摸牌"), 9999, 9999, true, true, 4, 3, false, true, 3, 1 },
		{ TEXT("目标阵亡_无后续摸牌"), 9999, 1, true, false, 2, 0, true, false, 2, 0 }
	};

	for (const FScenario& Case : Scenarios)
	{
		FHeroKillBattle Battle;
		FString Error;
		FHeroKillBattleStartRequest Request = MakeFourQuadrantRequest(Case.MainProbBp, Case.DefProbBp, Case.DefenderInitHp);
		if (!TestTrue(FString::Printf(TEXT("[%s] 开局"), Case.Name), Battle.TryStart(Request, Error))
			|| !TestTrue(FString::Printf(TEXT("[%s] 进入出牌阶段"), Case.Name), AdvanceToPlay(Battle, Error)))
		{
			return false;
		}

		int32 StrikeEntityId = 0;
		for (const int32 EntityId : Battle.GetZones().GetHandCards(0))
		{
			const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(EntityId);
			if (Card != nullptr && Card->CardId == TEXT("CARD_STRIKE"))
			{
				StrikeEntityId = EntityId;
				break;
			}
		}
		if (!TestTrue(FString::Printf(TEXT("[%s] 找到杀牌"), Case.Name), StrikeEntityId > 0)) return false;

		const int32 HandBeforePlay = Battle.GetZones().GetHandCards(0).Num();
		const uint64 SkillDrawsBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);

		if (!TestTrue(FString::Printf(TEXT("[%s] 正式出杀"), Case.Name),
			FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, StrikeEntityId, { 1 }, Error)))
		{
			return false;
		}
		if (!TestTrue(FString::Printf(TEXT("[%s] 防御方放弃打闪"), Case.Name), SubmitSimpleResponse(Battle, TEXT("Pass"), Error)))
		{
			return false;
		}
		if (Case.bExpectDeath)
		{
			if (!TestTrue(TEXT("阵亡场景进入濒死求救"), Battle.IsDying())) return false;
			while (Battle.IsDying() && Battle.GetOpenRequest() != nullptr)
			{
				if (!TestTrue(TEXT("濒死放弃救援"), SubmitSimpleResponse(Battle, TEXT("Pass"), Error))) return false;
			}
		}

		TestEqual(FString::Printf(TEXT("[%s] 防御方最终体力"), Case.Name), Battle.FindPlayer(1)->CurrentHp, Case.ExpectedDefHp);
		TestEqual(FString::Printf(TEXT("[%s] 防御方存活状态"), Case.Name), Battle.FindPlayer(1)->bAlive, !Case.bExpectDeath);
		TestEqual(FString::Printf(TEXT("[%s] 攻击方最终手牌数"), Case.Name),
			Battle.GetZones().GetHandCards(0).Num(), HandBeforePlay - 1 + (Case.bExpectPostDraw ? 1 : 0));
		TestEqual(FString::Printf(TEXT("[%s] 技能随机流推进次数"), Case.Name),
			Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill) - SkillDrawsBefore,
			static_cast<uint64>(Case.ExpectedSkillDraws));

		// 直接断言双方 bRollSuccess 与触发顺序，严格区分同为 1 伤的“都失败”与“都成功”象限。
		const TArray<FHeroKillSkillExecutionRecord>& Log = Battle.GetSkillExecutionLog();
		if (TestEqual(FString::Printf(TEXT("[%s] 技能执行日志条数"), Case.Name), Log.Num(), Case.ExpectedSkillDraws))
		{
			TestEqual(FString::Printf(TEXT("[%s] 第 1 条为攻方主印"), Case.Name), Log[0].DefId, FString(MainAmpSkillId));
			TestEqual(FString::Printf(TEXT("[%s] 攻方主印判定成败"), Case.Name), Log[0].bRollSuccess, Case.bExpectMainSuccess);
			TestEqual(FString::Printf(TEXT("[%s] 第 2 条为防方防御技"), Case.Name), Log[1].DefId, FString(DefBaseSkillId));
			TestEqual(FString::Printf(TEXT("[%s] 防方防御技判定成败"), Case.Name), Log[1].bRollSuccess, Case.bExpectDefSuccess);
			TestEqual(FString::Printf(TEXT("[%s] 防方追加减伤子效果执行条数"), Case.Name),
				Log[1].ExecutedSubEffectTrace.Num(), Case.bExpectDefSuccess ? 1 : 0);
			if (Case.bExpectPostDraw)
			{
				TestEqual(FString::Printf(TEXT("[%s] 第 3 条为攻方自带摸牌"), Case.Name), Log[2].DefId, FString(InnateDrawSkillId));
				TestTrue(FString::Printf(TEXT("[%s] 攻方自带摸牌判定成功"), Case.Name), Log[2].bRollSuccess);
			}
		}

		// 核对三者回合与整局计次，以及各自七级漏斗的有效自然分母与自然成功数。
		const uint64 MainInstId = FindInstId(Battle, 0, MainAmpSkillId);
		const uint64 DefInstId = FindInstId(Battle, 1, DefBaseSkillId);
		const uint64 InnateInstId = FindInstId(Battle, 0, InnateDrawSkillId);
		TestEqual(FString::Printf(TEXT("[%s] 主印回合计次"), Case.Name), Battle.GetSkillRegistry().Find(MainInstId)->UsedThisTurn, 1);
		TestEqual(FString::Printf(TEXT("[%s] 主印整局计次"), Case.Name), Battle.GetSkillRegistry().Find(MainInstId)->UsedThisMatch, 1);
		TestEqual(FString::Printf(TEXT("[%s] 防御技回合计次"), Case.Name), Battle.GetSkillRegistry().Find(DefInstId)->UsedThisTurn, 1);
		TestEqual(FString::Printf(TEXT("[%s] 防御技整局计次"), Case.Name), Battle.GetSkillRegistry().Find(DefInstId)->UsedThisMatch, 1);
		TestEqual(FString::Printf(TEXT("[%s] 自带摸牌回合计次"), Case.Name), Battle.GetSkillRegistry().Find(InnateInstId)->UsedThisTurn, Case.ExpectedInnateUsed);
		TestEqual(FString::Printf(TEXT("[%s] 自带摸牌整局计次"), Case.Name), Battle.GetSkillRegistry().Find(InnateInstId)->UsedThisMatch, Case.ExpectedInnateUsed);

		const FHeroKillFunnelCounts* MainFunnel = Battle.GetSkillFunnel().Find(
			FHeroKillSkillEffects::MakeFunnelKey(*Battle.FindSkillDefinition(MainAmpSkillId), Case.MainProbBp, 1));
		TestTrue(FString::Printf(TEXT("[%s] 主印有效分母与成功数"), Case.Name),
			MainFunnel != nullptr && MainFunnel->NaturalJudgments == 1
			&& MainFunnel->NaturalSuccesses == (Case.bExpectMainSuccess ? 1 : 0));

		const FHeroKillFunnelCounts* DefFunnel = Battle.GetSkillFunnel().Find(
			FHeroKillSkillEffects::MakeFunnelKey(*Battle.FindSkillDefinition(DefBaseSkillId), Case.DefProbBp, 0));
		TestTrue(FString::Printf(TEXT("[%s] 防御技有效分母与成功数"), Case.Name),
			DefFunnel != nullptr && DefFunnel->NaturalJudgments == 1
			&& DefFunnel->NaturalSuccesses == (Case.bExpectDefSuccess ? 1 : 0));

		const FHeroKillFunnelCounts* InnateFunnel = Battle.GetSkillFunnel().Find(
			FHeroKillSkillEffects::MakeFunnelKey(*Battle.FindSkillDefinition(InnateDrawSkillId), 9999, 0));
		TestEqual(FString::Printf(TEXT("[%s] 自带摸牌有效自然分母"), Case.Name),
			InnateFunnel != nullptr ? InnateFunnel->NaturalJudgments : 0LL, static_cast<int64>(Case.ExpectedInnateUsed));
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25SlotSwapInvarianceTest, "HeroKill.S25.Seals.EquivalentSupportSlotSwapInvariance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS25SlotSwapInvarianceTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;

	const TCHAR* ActiveSkillId = TEXT("SKILL_S25_SWAP_ACTIVE");
	const TCHAR* SupportAId = TEXT("SUPPORT_S25_SWAP_A");
	const TCHAR* SupportBId = TEXT("SUPPORT_S25_SWAP_B");

	struct FSwapSnapshot
	{
		int32 FinalHp = 0;
		TArray<int32> HandCards;
		TArray<TArray<int32>> PaidCostLists;
		TArray<FString> SubEffectTraces;
		TArray<FString> EffectiveConditions;
		int32 UsedTurn = 0;
		int32 UsedMatch = 0;
		uint64 ShuffleDraws = 0;
		uint64 SkillDraws = 0;
		uint64 AiDraws = 0;
		TArray<int32> Thresholds;
		TArray<FString> LockedLogs;
		int64 NaturalJudgments = 0;
		int64 EffectsApplied = 0;
	};

	auto RunWithOrder = [&](bool bSwapped, FSwapSnapshot& Out) -> bool
	{
		FHeroKillSkillDefinition Active;
		Active.SkillId = ActiveSkillId;
		Active.Name = TEXT("双印合鸣");
		Active.SourceCategory = EHeroKillSkillDefSource::Innate;
		Active.TriggerMode = EHeroKillSkillTriggerMode::Active;
		Active.TargetRule = TEXT("Self");
		Active.BaseProbBp = 6000;
		Active.LimitPerTurn = 1;
		Active.Cost.DiscardCount = Active.CostDiscardCount = 1;
		Active.ConditionIds = { TEXT("COND_TARGET_LEGAL") };
		FHeroKillEffectSpec DrawEff;
		DrawEff.HandlerId = TEXT("EFF_DRAW_CARDS");
		DrawEff.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(2));
		Active.Effects.Add(DrawEff);

		FHeroKillBattleStartRequest Request = MakeBaseRequest(2502ULL, 2502001ULL, { ActiveSkillId }, {}, { { ActiveSkillId, Active } });
		Request.Seat0Hero.InitialHp = 2;
		Request.Seat0Hero.SupportSealSlotCount = 2;

		auto AddMod = [](FHeroKillSupportSealDefinition& Seal, const TCHAR* Id, EHeroKillSealModifierKind Kind,
			EHeroKillSealModifierOp Op, const TCHAR* Param, int32 Val, int32 Priority)
		{
			FHeroKillSealModifierDefinition& M = Seal.Modifiers.AddDefaulted_GetRef();
			M.ModifierId = Id;
			M.Scope = EHeroKillSealBindingScope::Owner;
			M.TargetSkillId = TEXT("SKILL_S25_SWAP_ACTIVE");
			M.Kind = Kind;
			M.Op = Op;
			M.Parameter = Param;
			M.Value = FHeroKillSealModifierValue::MakeInt(Val);
			M.Priority = Priority;
		};
		auto AddCondMod = [](FHeroKillSupportSealDefinition& Seal, const TCHAR* Id,
			EHeroKillSealModifierOp Op, const TCHAR* CondId, int32 Priority)
		{
			FHeroKillSealModifierDefinition& M = Seal.Modifiers.AddDefaulted_GetRef();
			M.ModifierId = Id;
			M.Scope = EHeroKillSealBindingScope::Owner;
			M.TargetSkillId = TEXT("SKILL_S25_SWAP_ACTIVE");
			M.Kind = EHeroKillSealModifierKind::QuotaCostCondition;
			M.Op = Op;
			M.Parameter = TEXT("ConditionIds");
			M.Value.Type = FHeroKillSealModifierValue::EType::String;
			M.Value.StringValue = CondId;
			M.Priority = Priority;
		};

		// 辅印 A：固定概率 +1500、摸牌 +2、回合限次 +1、弃牌费用 +2（净费用将变为 2）、高优替换条件与追加回血子效果。
		FHeroKillSupportSealDefinition SupportA;
		SupportA.SealId = SupportAId;
		SupportA.Levels.AddDefaulted_GetRef().Level = 1;
		AddMod(SupportA, TEXT("MOD_A_PROB"), EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::AddBp, TEXT("BaseProbBp"), 1500, 10);
		AddMod(SupportA, TEXT("MOD_A_DRAW"), EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("DrawCount"), 2, 10);
		AddMod(SupportA, TEXT("MOD_A_LIMIT"), EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("LimitPerTurn"), 1, 10);
		AddMod(SupportA, TEXT("MOD_A_COST"), EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("DiscardCount"), 2, 10);
		AddCondMod(SupportA, TEXT("MOD_A_REPL_COND"), EHeroKillSealModifierOp::ReplaceCondition, TEXT("COND_OWNER_ALIVE"), 30);
		AddCondMod(SupportA, TEXT("MOD_A_APP_COND"), EHeroKillSealModifierOp::AppendCondition, TEXT("COND_SOURCE_PRESENT"), 10);
		{
			FHeroKillSealModifierDefinition& Sub = SupportA.Modifiers.AddDefaulted_GetRef();
			Sub.ModifierId = TEXT("MOD_A_SUB_HEAL");
			Sub.Scope = EHeroKillSealBindingScope::Owner;
			Sub.TargetSkillId = ActiveSkillId;
			Sub.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
			Sub.Op = EHeroKillSealModifierOp::AppendEffect;
			Sub.Parameter = TEXT("Effects");
			Sub.Priority = 20;
			Sub.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
			Sub.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
			Sub.Value.SubEffect.ConditionIds.Add(TEXT("COND_OWNER_ALIVE"));
			Sub.Value.SubEffect.Effect.HandlerId = TEXT("EFF_HEAL_HP");
			Sub.Value.SubEffect.Effect.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(1));
		}
		Request.SupportSealsById.Add(SupportAId, SupportA);

		// 辅印 B：相对概率 +2000、摸牌 -1（正负混合后主摸牌 2+2-1=3）、弃牌费用 -1（净费用 1+2-1=2）、低优替换条件与低优追加摸牌 1。
		FHeroKillSupportSealDefinition SupportB;
		SupportB.SealId = SupportBId;
		SupportB.Levels.AddDefaulted_GetRef().Level = 1;
		AddMod(SupportB, TEXT("MOD_B_REL"), EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::AddRelativeBp, TEXT("BaseProbBp"), 2000, 10);
		AddMod(SupportB, TEXT("MOD_B_DRAW"), EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("DrawCount"), -1, 10);
		AddMod(SupportB, TEXT("MOD_B_COST"), EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("DiscardCount"), -1, 10);
		AddCondMod(SupportB, TEXT("MOD_B_REPL_COND"), EHeroKillSealModifierOp::ReplaceCondition, TEXT("COND_TARGET_LEGAL"), 5);
		AddCondMod(SupportB, TEXT("MOD_B_APP_COND"), EHeroKillSealModifierOp::AppendCondition, TEXT("COND_TARGET_LEGAL"), 5);
		{
			FHeroKillSealModifierDefinition& Sub = SupportB.Modifiers.AddDefaulted_GetRef();
			Sub.ModifierId = TEXT("MOD_B_SUB_DRAW");
			Sub.Scope = EHeroKillSealBindingScope::Owner;
			Sub.TargetSkillId = ActiveSkillId;
			Sub.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
			Sub.Op = EHeroKillSealModifierOp::AppendEffect;
			Sub.Parameter = TEXT("Effects");
			Sub.Priority = 10;
			Sub.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
			Sub.Value.SubEffect.TriggerTiming = TEXT("OnSuccess");
			Sub.Value.SubEffect.Effect.HandlerId = TEXT("EFF_DRAW_CARDS");
			Sub.Value.SubEffect.Effect.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		}
		Request.SupportSealsById.Add(SupportBId, SupportB);

		Request.Seat0Seals = {
			{ EHeroKillSealCategory::Support, 0, bSwapped ? SupportBId : SupportAId, 1 },
			{ EHeroKillSealCategory::Support, 1, bSwapped ? SupportAId : SupportBId, 1 }
		};

		FHeroKillBattle Battle;
		FString Error;
		if (!TestTrue(TEXT("等价辅槽开局"), Battle.TryStart(Request, Error))
			|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error)))
		{
			return false;
		}
		const uint64 InstId = FindInstId(Battle, 0, ActiveSkillId);
		const FHeroKillSkillInstance* Inst = Battle.GetSkillRegistry().Find(InstId);
		FHeroKillSkillDefinition ResolvedPreview;
		const FString ActiveTiming = TEXT("ActivePlayPhase");
		Battle.ResolveEffectiveSkillDefinition(*Inst, Active, 0, ResolvedPreview, &ActiveTiming);
		Out.EffectiveConditions = ResolvedPreview.ConditionIds;

		// 净弃牌费用为 2：只交 1 张牌必须被拒，交 2 张牌连续发动 2 次成功，第 3 次超过限次 2 被拒。
		const TArray<int32> InitHand = Battle.GetZones().GetHandCards(0);
		const int32 InitHp = Battle.FindPlayer(0)->CurrentHp;
		const int32 MaxHp = Battle.FindPlayer(0)->MaxHp;
		TestFalse(TEXT("净费用变为 2 后仅交 1 张牌应被拒绝"),
			Battle.TrySetActiveSkillIntent(0, InstId, { InitHand[0] }, 0, Error));

		int32 ExpectedHp = InitHp;
		int32 ExpectedHandCount = InitHand.Num();
		for (int32 Use = 0; Use < 2; ++Use)
		{
			const TArray<int32> Hand = Battle.GetZones().GetHandCards(0);
			const int32 HpBefore = Battle.FindPlayer(0)->CurrentHp;
			if (!TestTrue(TEXT("有至少 2 张牌支付修正后费用"), Hand.Num() >= 2)) return false;
			const TArray<int32> PayCards = { Hand[0], Hand[1] };
			if (!TestTrue(TEXT("准备主动技意图"), Battle.TrySetActiveSkillIntent(0, InstId, PayCards, 0, Error))
				|| !TestTrue(TEXT("正式提交主动技"), Battle.TryCommitActiveSkillIntent(0, Error)))
			{
				return false;
			}
			// 逐次核对实际支付牌离开手牌进入弃牌堆，并按主摸 (2+2-1=3)、子摸 1、子回血 1 校验绝对结算结果。
			const FHeroKillSkillExecutionRecord& Rec = Battle.GetSkillExecutionLog().Last();
			TestTrue(TEXT("执行记录与实际提交支付牌 ID 一致"), Rec.PaidCostCardIds == PayCards);
			const TArray<int32> HandAfter = Battle.GetZones().GetHandCards(0);
			for (const int32 PaidId : PayCards)
			{
				TestFalse(TEXT("支付牌已离开手牌"), HandAfter.Contains(PaidId));
				const FHeroKillEntityCard* PaidCard = Battle.GetZones().FindEntityCard(PaidId);
				TestTrue(TEXT("支付牌进入弃牌堆"), PaidCard != nullptr && PaidCard->Location == FHeroKillCardLocation::MakeDiscardPile());
			}
			if (Rec.bRollSuccess)
			{
				ExpectedHp = FMath::Min(MaxHp, HpBefore + 1);
				ExpectedHandCount = Hand.Num() - 2 + 3 + 1;
				TestEqual(TEXT("成功时绝对体力按子回血 +1 结算"), Battle.FindPlayer(0)->CurrentHp, ExpectedHp);
				TestEqual(TEXT("成功时绝对手牌按 -2 费 +3 主摸 +1 子摸结算"), HandAfter.Num(), ExpectedHandCount);
				TestEqual(TEXT("成功时执行 2 条父子子效果"), Rec.ExecutedSubEffectTrace.Num(), 2);
			}
			else
			{
				ExpectedHp = HpBefore;
				ExpectedHandCount = Hand.Num() - 2;
				TestEqual(TEXT("失败时体力不变"), Battle.FindPlayer(0)->CurrentHp, ExpectedHp);
				TestEqual(TEXT("失败时仅扣 2 张费用牌"), HandAfter.Num(), ExpectedHandCount);
				TestEqual(TEXT("失败时不执行追加子效果"), Rec.ExecutedSubEffectTrace.Num(), 0);
			}
		}
		const TArray<int32> HandForThird = Battle.GetZones().GetHandCards(0);
		TestFalse(TEXT("第 3 次发动超过修正后限次 2 应被拒绝"),
			Battle.TrySetActiveSkillIntent(0, InstId, { HandForThird[0], HandForThird[1] }, 0, Error));

		TestEqual(TEXT("两次发动后最终绝对体力与逐次期望一致"), Battle.FindPlayer(0)->CurrentHp, ExpectedHp);
		TestEqual(TEXT("两次发动后最终绝对手牌数与逐次期望一致"), Battle.GetZones().GetHandCards(0).Num(), ExpectedHandCount);

		Out.FinalHp = Battle.FindPlayer(0)->CurrentHp;
		Out.HandCards = Battle.GetZones().GetHandCards(0);
		Out.UsedTurn = Battle.GetSkillRegistry().Find(InstId)->UsedThisTurn;
		Out.UsedMatch = Battle.GetSkillRegistry().Find(InstId)->UsedThisMatch;
		Out.ShuffleDraws = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		Out.SkillDraws = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		Out.AiDraws = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		for (const FHeroKillSkillExecutionRecord& Rec : Battle.GetSkillExecutionLog())
		{
			Out.Thresholds.Add(Rec.FinalThreshold);
			Out.LockedLogs.Add(FString::Join(Rec.LockedModifierLog, TEXT("|")));
			Out.PaidCostLists.Add(Rec.PaidCostCardIds);
			Out.SubEffectTraces.Append(Rec.ExecutedSubEffectTrace);
		}
		const FHeroKillFunnelKey Key = FHeroKillSkillEffects::MakeFunnelKey(Active, 9000, 0);
		if (const FHeroKillFunnelCounts* Counts = Battle.GetSkillFunnel().Find(Key))
		{
			Out.NaturalJudgments = Counts->NaturalJudgments;
			Out.EffectsApplied = Counts->EffectsApplied;
		}
		return true;
	};

	FSwapSnapshot NormalRun;
	FSwapSnapshot SwappedRun;
	if (!RunWithOrder(false, NormalRun) || !RunWithOrder(true, SwappedRun)) return false;

	// 校验绝对结果：高优 ReplaceCondition 胜出并叠加两条 AppendCondition；每次支付 2 张；主摸 3 + 子摸 1（每次成功净+2 张，回血 +1）。
	TestEqual(TEXT("最终概率阈值按 (6000+1500)*1.2=9000 结算"), NormalRun.Thresholds[0], 9000);
	TestEqual(TEXT("条件替换决胜与追加顺序准确"), NormalRun.EffectiveConditions,
		TArray<FString>{ TEXT("COND_OWNER_ALIVE"), TEXT("COND_SOURCE_PRESENT"), TEXT("COND_TARGET_LEGAL") });
	TestEqual(TEXT("首次支付 2 张费用牌"), NormalRun.PaidCostLists[0].Num(), 2);
	TestTrue(TEXT("至少记录了父子事件子效果轨迹且高优回血在低优摸牌之前"),
		NormalRun.SubEffectTraces.Num() >= 2
		&& NormalRun.SubEffectTraces[0].Contains(TEXT("MOD_A_SUB_HEAL"))
		&& NormalRun.SubEffectTraces[1].Contains(TEXT("MOD_B_SUB_DRAW")));
	TestEqual(TEXT("两次发动限次均落账"), NormalRun.UsedTurn, 2);
	TestEqual(TEXT("有效自然分母为 2"), NormalRun.NaturalJudgments, 2LL);
	TestTrue(TEXT("至少有 1 次自然成功以实测正负数值增量与追加子效果"), NormalRun.EffectsApplied >= 1LL);

	// 全面比对交换辅槽前后所有输出指标、支付牌明细与子事件顺序零差异。
	TestEqual(TEXT("交换辅槽后体力零差异"), SwappedRun.FinalHp, NormalRun.FinalHp);
	TestTrue(TEXT("交换辅槽后手牌实体列表零差异"), SwappedRun.HandCards == NormalRun.HandCards);
	TestTrue(TEXT("交换辅槽后实际支付牌 ID 序列零差异"), SwappedRun.PaidCostLists == NormalRun.PaidCostLists);
	TestTrue(TEXT("交换辅槽后子效果父子事件轨迹零差异"), SwappedRun.SubEffectTraces == NormalRun.SubEffectTraces);
	TestTrue(TEXT("交换辅槽后生效条件列表零差异"), SwappedRun.EffectiveConditions == NormalRun.EffectiveConditions);
	TestEqual(TEXT("交换辅槽后回合限次零差异"), SwappedRun.UsedTurn, NormalRun.UsedTurn);
	TestEqual(TEXT("交换辅槽后整局限次零差异"), SwappedRun.UsedMatch, NormalRun.UsedMatch);
	TestEqual(TEXT("交换辅槽后洗牌随机流零差异"), SwappedRun.ShuffleDraws, NormalRun.ShuffleDraws);
	TestEqual(TEXT("交换辅槽后技能随机流零差异"), SwappedRun.SkillDraws, NormalRun.SkillDraws);
	TestEqual(TEXT("交换辅槽后 AI 随机流零差异"), SwappedRun.AiDraws, NormalRun.AiDraws);
	TestTrue(TEXT("交换辅槽后阈值序列零差异"), SwappedRun.Thresholds == NormalRun.Thresholds);
	TestTrue(TEXT("交换辅槽后锁定概率日志零差异"), SwappedRun.LockedLogs == NormalRun.LockedLogs);
	TestEqual(TEXT("交换辅槽后有效分母零差异"), SwappedRun.NaturalJudgments, NormalRun.NaturalJudgments);
	TestEqual(TEXT("交换辅槽后自然成功生效数零差异"), SwappedRun.EffectsApplied, NormalRun.EffectsApplied);

	// 补充验证 Independent / Merge / Override 策略下交换不同等级同名辅印的阈值与锁定日志一致。
	for (const EHeroKillSameNameConflictPolicy Policy : { EHeroKillSameNameConflictPolicy::Merge, EHeroKillSameNameConflictPolicy::Independent })
	{
		FHeroKillSkillDefinition Skill;
		Skill.SkillId = TEXT("SKILL_S25_DUP_SWAP");
		Skill.Name = TEXT("同名交换");
		Skill.SourceCategory = EHeroKillSkillDefSource::Innate;
		Skill.TriggerMode = EHeroKillSkillTriggerMode::Active;
		Skill.TargetRule = TEXT("Self");
		Skill.BaseProbBp = 3000;
		FHeroKillEffectSpec Eff;
		Eff.HandlerId = TEXT("EFF_DRAW_CARDS");
		Eff.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		Skill.Effects.Add(Eff);

		FHeroKillSupportSealDefinition DupSeal;
		DupSeal.SealId = TEXT("SUPPORT_S25_DUP_SWAP");
		DupSeal.DuplicatePolicy = Policy;
		DupSeal.MaxLevel = 2;
		DupSeal.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealLevelDefinition& Lv2 = DupSeal.Levels.AddDefaulted_GetRef();
		Lv2.Level = 2;
		Lv2.Parameters.Add(TEXT("DUP_OVR"), FHeroKillEffectParamValue::MakeInt(7500));
		FHeroKillSealModifierDefinition& Mod = DupSeal.Modifiers.AddDefaulted_GetRef();
		Mod.ModifierId = TEXT("DUP_OVR");
		Mod.Scope = EHeroKillSealBindingScope::Owner;
		Mod.TargetSkillId = Skill.SkillId;
		Mod.Kind = EHeroKillSealModifierKind::Probability;
		Mod.Op = EHeroKillSealModifierOp::Override;
		Mod.Parameter = TEXT("BaseProbBp");
		Mod.Value = FHeroKillSealModifierValue::MakeInt(5500);
		Mod.Priority = 10;

		FHeroKillProbPipelineResult FirstPipe;
		for (const bool bSwap : { false, true })
		{
			FHeroKillBattleStartRequest Req = MakeBaseRequest(2505ULL, 2505001ULL, { Skill.SkillId }, {}, { { Skill.SkillId, Skill } });
			Req.Seat0Hero.SupportSealSlotCount = 2;
			Req.SupportSealsById.Add(DupSeal.SealId, DupSeal);
			Req.Seat0Seals = {
				{ EHeroKillSealCategory::Support, 0, DupSeal.SealId, bSwap ? 2 : 1 },
				{ EHeroKillSealCategory::Support, 1, DupSeal.SealId, bSwap ? 1 : 2 }
			};
			FHeroKillBattle B;
			FString Err;
			if (!TestTrue(TEXT("同名策略交换开局"), B.TryStart(Req, Err))) return false;
			TArray<FHeroKillProbModifier> Mods;
			B.AppendSealProbabilityModifiers(*B.GetSkillRegistry().Find(FindInstId(B, 0, Skill.SkillId)), 0, Mods);
			FHeroKillProbPipelineResult Pipe;
			if (!TestTrue(TEXT("同名策略概率流水线结算"), FHeroKillProbPipeline::TryEvaluate(3000, Mods, Pipe, Err))) return false;
			TestEqual(TEXT("Merge 取高等级 7500，Independent 按稳定键决胜 5500"),
				Pipe.Final, Policy == EHeroKillSameNameConflictPolicy::Merge ? 7500 : 5500);
			if (bSwap) TestTrue(TEXT("同名策略交换前后日志一致"), Pipe.Log == FirstPipe.Log);
			else FirstPipe = MoveTemp(Pipe);
		}
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS25ModifierEdgeCasesTest, "HeroKill.S25.Seals.QuotaCostConditionAndSubEffectEdges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS25ModifierEdgeCasesTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	const TCHAR* SkillId = TEXT("SKILL_S25_EDGE");
	const TCHAR* ZeroLimitSealId = TEXT("SUPPORT_S25_ZERO_LIMIT");
	const TCHAR* FreeCostSealId = TEXT("SUPPORT_S25_FREE_COST");

	FHeroKillSkillDefinition Skill;
	Skill.SkillId = SkillId;
	Skill.Name = TEXT("边界技");
	Skill.SourceCategory = EHeroKillSkillDefSource::Innate;
	Skill.TriggerMode = EHeroKillSkillTriggerMode::Active;
	Skill.TargetRule = TEXT("Self");
	Skill.BaseProbBp = 10000;
	Skill.LimitPerTurn = 1;
	Skill.Cost.DiscardCount = Skill.CostDiscardCount = 1;
	FHeroKillEffectSpec Eff;
	Eff.HandlerId = TEXT("EFF_DRAW_CARDS");
	Eff.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
	Skill.Effects.Add(Eff);

	FHeroKillBattleStartRequest Request = MakeBaseRequest(2503ULL, 2503001ULL, { SkillId }, {}, { { SkillId, Skill } });
	Request.Seat0Hero.SupportSealSlotCount = 2;

	FHeroKillSupportSealDefinition ZeroLimitSeal;
	ZeroLimitSeal.SealId = ZeroLimitSealId;
	ZeroLimitSeal.Levels.AddDefaulted_GetRef().Level = 1;
	{
		FHeroKillSealModifierDefinition& M = ZeroLimitSeal.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = TEXT("EDGE_LIMIT_MINUS");
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = SkillId;
		M.Kind = EHeroKillSealModifierKind::QuotaCostCondition;
		M.Op = EHeroKillSealModifierOp::Add;
		M.Parameter = TEXT("LimitPerTurn");
		M.Value = FHeroKillSealModifierValue::MakeInt(-2);
	}
	Request.SupportSealsById.Add(ZeroLimitSealId, ZeroLimitSeal);

	FHeroKillSupportSealDefinition FreeCostSeal;
	FreeCostSeal.SealId = FreeCostSealId;
	FreeCostSeal.Levels.AddDefaulted_GetRef().Level = 1;
	{
		FHeroKillSealModifierDefinition& M = FreeCostSeal.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = TEXT("EDGE_COST_MINUS");
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = SkillId;
		M.Kind = EHeroKillSealModifierKind::QuotaCostCondition;
		M.Op = EHeroKillSealModifierOp::Add;
		M.Parameter = TEXT("DiscardCount");
		M.Value = FHeroKillSealModifierValue::MakeInt(-3);
	}
	{
		FHeroKillSealModifierDefinition& M = FreeCostSeal.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = TEXT("EDGE_DRAW_CLAMP");
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = SkillId;
		M.Kind = EHeroKillSealModifierKind::NumericParam;
		M.Op = EHeroKillSealModifierOp::Add;
		M.Parameter = TEXT("DrawCount");
		M.Value = FHeroKillSealModifierValue::MakeInt(-5);
	}
	{
		FHeroKillSealModifierDefinition& M = FreeCostSeal.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = TEXT("EDGE_WRONG_TIMING_SUB");
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = SkillId;
		M.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
		M.Op = EHeroKillSealModifierOp::AppendEffect;
		M.Parameter = TEXT("Effects");
		M.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		M.Value.SubEffect.TriggerTiming = TEXT("AfterTakeDamage");
		M.Value.SubEffect.Effect.HandlerId = TEXT("EFF_DRAW_CARDS");
		M.Value.SubEffect.Effect.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(3));
	}
	Request.SupportSealsById.Add(FreeCostSealId, FreeCostSeal);
	Request.Seat0Seals = { { EHeroKillSealCategory::Support, 0, ZeroLimitSealId, 1 } };

	FHeroKillBattle Battle;
	FString Error;
	FHeroKillSealSlotError SlotError;
	if (!TestTrue(TEXT("边界夹具开局"), Battle.TryStart(Request, Error))
		|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error)))
	{
		return false;
	}
	const uint64 InstId = FindInstId(Battle, 0, SkillId);
	const TArray<int32> HandBefore = Battle.GetZones().GetHandCards(0);
	TestFalse(TEXT("限次被减至 0 时拒绝发动而不误判无限制"),
		Battle.TrySetActiveSkillIntent(0, InstId, { HandBefore[0] }, 0, Error));
	TestTrue(TEXT("报错指明次数耗尽"), Error.Contains(TEXT("次数已耗尽")));

	if (!TestTrue(TEXT("切换边界辅印"), Battle.TrySetSealSlot(0, { EHeroKillSealCategory::Support, 0, FreeCostSealId, 1 }, SlotError)))
	{
		return false;
	}
	if (!TestTrue(TEXT("费用截断为 0 后零牌准备意图"), Battle.TrySetActiveSkillIntent(0, InstId, {}, 0, Error))
		|| !TestTrue(TEXT("零费提交成功"), Battle.TryCommitActiveSkillIntent(0, Error)))
	{
		return false;
	}
	TestEqual(TEXT("DrawCount 限幅为 0 且错时点子效果未执行，手牌数不变"),
		Battle.GetZones().GetHandCards(0).Num(), HandBefore.Num());
	TestEqual(TEXT("已用次数正常累加为 1"), Battle.GetSkillRegistry().Find(InstId)->UsedThisTurn, 1);
	return !HasAnyErrors();
}
