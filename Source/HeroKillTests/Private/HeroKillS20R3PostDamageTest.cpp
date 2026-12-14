// 版权与工程归属：HeroKill
// 职责：Step 20 第 3 轮整改专项回归，覆盖正式伤害事件的角色与效果目标解耦（S20-R2-01）、
//       已禁用/不可执行监听者隔离不中断合法结算（S20-R2-02）及满预算下无合格与有合格监听者边界（S20-R2-03）。
// 依赖：UE 自动化测试框架、HeroKillCore 正式接口与测试夹具。
// 生命周期边界：每条用例独立构建对局，不修改项目持久化配置。

#include "Misc/AutomationTest.h"

#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Skills/HeroKillSkillExecutor.h"

namespace HeroKillS20R3TestInternal
{
	/** 构造摸牌效果规格。 */
	FHeroKillEffectSpec MakeDraw(int32 Count)
	{
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = TEXT("EFF_DRAW_CARDS");
		Spec.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(Count));
		return Spec;
	}

	/** 构造回复体力效果规格。 */
	FHeroKillEffectSpec MakeHeal(int32 Amount)
	{
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = TEXT("EFF_HEAL_HP");
		Spec.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(Amount));
		return Spec;
	}

	/** 构造监听伤害后时点的测试技能定义。 */
	FHeroKillSkillDefinition MakeDamageListener(
		const TCHAR* SkillId,
		const TCHAR* Timing,
		EHeroKillSkillTriggerMode Mode,
		const TCHAR* TargetRule,
		int32 Priority = 0)
	{
		FHeroKillSkillDefinition Skill;
		Skill.SkillId = SkillId;
		Skill.Name = SkillId;
		Skill.SourceCategory = EHeroKillSkillDefSource::Innate;
		Skill.TriggerMode = Mode;
		Skill.ListenTiming = Timing;
		Skill.TargetRule = TargetRule;
		Skill.Priority = Priority;
		Skill.BaseProbBp = 10000;
		Skill.Effects.Add(MakeDraw(1));
		Skill.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));
		return Skill;
	}

	/** 构造含杀牌、双方英雄与自定义技能表的固定牌序开局请求。 */
	FHeroKillBattleStartRequest MakePostDamageRequest(
		uint64 BattleId,
		uint64 Seed,
		const TArray<FString>& Seat0Skills,
		const TArray<FString>& Seat1Skills,
		const TMap<FString, FHeroKillSkillDefinition>& SkillsById)
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = BattleId;
		Request.BattleSeed = Seed;
		Request.RuleSetId = TEXT("RULE_S20_R3");
		Request.ContentVersion = TEXT("0.1.0");
		Request.OpeningCardsPerSeat = 2;
		Request.DrawPerTurn = 1;
		Request.MaxRounds = 20;
		Request.EventStackBudget = 64;
		Request.SkillsById = SkillsById;

		FHeroKillCardDefinition Strike;
		Strike.CardId = TEXT("CARD_DEMO_STRIKE");
		Strike.Name = TEXT("演武杀");
		Strike.Category = EHeroKillCardCategory::Basic;
		Strike.Timing = TEXT("PlayPhase");
		Strike.MinTargets = 1;
		Strike.MaxTargets = 1;
		Strike.BaseDistance = 1;
		Strike.LimitPerTurn = 1;
		Strike.ResponseCardIds.Add(TEXT("CARD_DEMO_DODGE"));
		FHeroKillEffectSpec StrikeEff;
		StrikeEff.HandlerId = TEXT("EFF_DEAL_DAMAGE");
		StrikeEff.Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(1));
		Strike.Effects.Add(StrikeEff);
		Strike.bEnabled = true;
		Request.CardsById.Add(Strike.CardId, Strike);

		Request.Deck.DeckId = TEXT("DECK_S20_R3");
		Request.Deck.Name = TEXT("演武 S20 R3 牌表");
		Request.Deck.Version = TEXT("0.20.3-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = true;
		Request.Deck.ExpectedTotalCount = 24;
		const EHeroKillCardSuit Suits[4] =
		{
			EHeroKillCardSuit::Heart,
			EHeroKillCardSuit::Spade,
			EHeroKillCardSuit::Diamond,
			EHeroKillCardSuit::Club
		};
		for (int32 Index = 0; Index < 24; ++Index)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = Strike.CardId;
			Entry.Suit = Suits[Index % 4];
			FHeroKillCardRank::TryCreatePhysical((Index % 13) + 1, Entry.Rank);
			Entry.Count = 1;
			Request.Deck.Entries.Add(Entry);
		}

		Request.Seat0Hero.HeroId = TEXT("HERO_S20_R3_A");
		Request.Seat0Hero.Name = TEXT("演武甲");
		Request.Seat0Hero.Faction = TEXT("Demo");
		Request.Seat0Hero.MaxHp = 4;
		Request.Seat0Hero.InitialHp = 4;
		Request.Seat0Hero.InnateSkillIds = Seat0Skills;

		Request.Seat1Hero.HeroId = TEXT("HERO_S20_R3_B");
		Request.Seat1Hero.Name = TEXT("演武乙");
		Request.Seat1Hero.Faction = TEXT("Demo");
		Request.Seat1Hero.MaxHp = 4;
		Request.Seat1Hero.InitialHp = 4;
		Request.Seat1Hero.InnateSkillIds = Seat1Skills;
		return Request;
	}

	/** 推进当前回合至出牌阶段。 */
	bool AdvanceToPlayPhase(FHeroKillBattle& Battle, FString& OutError)
	{
		return Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError);
	}

	/** 走正式入口开局、推进至出牌阶段并打出首张杀，停在 StrikeDefend。 */
	bool StartAndCommitStrike(
		FHeroKillBattle& Battle,
		const FHeroKillBattleStartRequest& Request,
		int32& OutStrikeCardId,
		FString& OutError)
	{
		if (!Battle.TryStart(Request, OutError) || !AdvanceToPlayPhase(Battle, OutError))
		{
			return false;
		}
		OutStrikeCardId = Battle.GetZones().GetHandCards(0)[0];
		return Battle.TrySetPlayIntent(0, OutStrikeCardId, 1, OutError)
			&& Battle.TryCommitPlayIntent(0, OutError)
			&& Battle.GetOpenRequest() != nullptr
			&& Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::StrikeDefend;
	}

	/** 提交当前挂起的正式决策请求。 */
	bool SubmitOpenResponse(FHeroKillBattle& Battle, const TCHAR* Action, FString& OutError, int32 EntityCardId = 0)
	{
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (Open == nullptr)
		{
			OutError = TEXT("当前没有待响应的决策请求");
			return false;
		}
		FHeroKillResponse Response;
		Response.BattleId = Battle.GetBattleId();
		Response.RequestSeq = Open->RequestSeq;
		Response.ResponderSeat = Open->ResponderSeat;
		Response.Kind = Open->Kind;
		Response.ChosenAction = Action;
		Response.EntityCardId = EntityCardId;
		return Battle.TrySubmitResponse(Response, OutError);
	}

	/** 按座位与技能定义 ID 查找实例 ID。 */
	uint64 FindInstId(const FHeroKillBattle& Battle, int32 Seat, const FString& DefId)
	{
		for (const FHeroKillSkillInstance& Inst : Battle.GetSkillRegistry().GetAllInstances())
		{
			if (Inst.OwnerSeat == Seat && Inst.DefId == DefId)
			{
				return Inst.StableInstanceId;
			}
		}
		return 0ULL;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R3DamageRolesAndTargetSeparationTest,
	"HeroKill.S20.PostDamage.SourceTargetAndEffectTargetAreDistinct",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R3DamageRolesAndTargetSeparationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R3TestInternal;

	// 攻击者（座位 0）持有造成伤害后自作用锁定摸牌技；
	// 受伤者（座位 1）同时持有造成伤害后可选技（不得误触发）与受到伤害后自作用可选技（应正确触发）。
	const FHeroKillSkillDefinition SourceSelfDraw = MakeDamageListener(
		TEXT("SKILL_S20_R3_DEAL_SELF"), TEXT("AfterDealDamage"), EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("Self"), 10);
	const FHeroKillSkillDefinition VictimDealWrong = MakeDamageListener(
		TEXT("SKILL_S20_R3_VICTIM_DEAL"), TEXT("AfterDealDamage"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("None"), 10);
	const FHeroKillSkillDefinition VictimTakeRight = MakeDamageListener(
		TEXT("SKILL_S20_R3_VICTIM_TAKE"), TEXT("AfterTakeDamage"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("Self"), 5);

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(SourceSelfDraw.SkillId, SourceSelfDraw);
	Skills.Add(VictimDealWrong.SkillId, VictimDealWrong);
	Skills.Add(VictimTakeRight.SkillId, VictimTakeRight);

	const FHeroKillBattleStartRequest Request = MakePostDamageRequest(
		2031ULL,
		2031ULL,
		{ SourceSelfDraw.SkillId },
		{ VictimDealWrong.SkillId, VictimTakeRight.SkillId },
		Skills);

	FHeroKillBattle Battle;
	FString Error;
	int32 StrikeCard = 0;
	if (!TestTrue(TEXT("正式开局并出杀"), StartAndCommitStrike(Battle, Request, StrikeCard, Error)))
	{
		AddInfo(Error);
		return false;
	}

	const int32 Seat0HandBefore = Battle.GetZones().GetHandCards(0).Num();
	const int32 Seat1HandBefore = Battle.GetZones().GetHandCards(1).Num();

	TestTrue(TEXT("受伤者放弃防御"), SubmitOpenResponse(Battle, TEXT("Pass"), Error));
	TestEqual(TEXT("座位 1 扣血至 3"), Battle.FindPlayer(1)->CurrentHp, 3);
	TestEqual(TEXT("伤害后计数为 1"), Battle.GetPostDamageDispatchCount(), 1);
	TestEqual(TEXT("造成伤害者的 Self 锁定技自动给自己摸 1 张"), Battle.GetZones().GetHandCards(0).Num(), Seat0HandBefore + 1);

	const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
	TestNotNull(TEXT("受伤者的 AfterTakeDamage 可选技应打开 SkillConfirm"), Open);
	if (Open == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("应由受伤座位 1 确认"), Open->ResponderSeat, 1);
	TestEqual(TEXT("触发的应是 AfterTakeDamage 而非 AfterDealDamage"), Open->SkillDefId, VictimTakeRight.SkillId);
	TestEqual(TEXT("受伤者的 AfterDealDamage 技能次数保持为 0"),
		Battle.GetSkillRegistry().Find(FindInstId(Battle, 1, VictimDealWrong.SkillId))->UsedThisTurn, 0);

	TestTrue(TEXT("受伤者确认发动 AfterTakeDamage 自作用摸牌"), SubmitOpenResponse(Battle, TEXT("Activate"), Error));
	TestEqual(TEXT("受伤者手牌加 1"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 1);
	TestNull(TEXT("全部响应完成后无挂起请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("事件栈已清空"), Battle.GetEventCount(), 0);
	TestTrue(TEXT("杀牌正确进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(StrikeCard));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R3RescuePreservesDamageRolesTest,
	"HeroKill.S20.PostDamage.RescuePreservesSourceAndTargetRoles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R3RescuePreservesDamageRolesTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R3TestInternal;

	const FHeroKillSkillDefinition SourceSelfOpt = MakeDamageListener(
		TEXT("SKILL_S20_R3_RESCUE_DEAL_SELF"), TEXT("AfterDealDamage"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("Self"));
	const FHeroKillSkillDefinition VictimDealWrong = MakeDamageListener(
		TEXT("SKILL_S20_R3_RESCUE_VICTIM_DEAL"), TEXT("AfterDealDamage"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("None"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(SourceSelfOpt.SkillId, SourceSelfOpt);
	Skills.Add(VictimDealWrong.SkillId, VictimDealWrong);

	FHeroKillBattleStartRequest Request = MakePostDamageRequest(
		2032ULL,
		2032ULL,
		{ SourceSelfOpt.SkillId },
		{ VictimDealWrong.SkillId },
		Skills);
	Request.Seat1Hero.InitialHp = 1;

	FHeroKillCardDefinition RescueCardDef;
	RescueCardDef.CardId = TEXT("CARD_S20_R3_RESCUE");
	RescueCardDef.Name = TEXT("演武桃");
	RescueCardDef.Category = EHeroKillCardCategory::Basic;
	RescueCardDef.Timing = TEXT("PlayPhaseOrDying");
	RescueCardDef.bEnabled = true;
	RescueCardDef.Effects.Add(MakeHeal(1));
	Request.CardsById.Add(RescueCardDef.CardId, RescueCardDef);
	Request.Deck.Entries[1].CardId = RescueCardDef.CardId;

	FHeroKillBattle Battle;
	FString Error;
	int32 StrikeCard = 0;
	if (!TestTrue(TEXT("正式开局并出杀"), StartAndCommitStrike(Battle, Request, StrikeCard, Error)))
	{
		AddInfo(Error);
		return false;
	}

	const int32 Seat0HandBefore = Battle.GetZones().GetHandCards(0).Num();
	const int32 RescueEntityId = Battle.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("放弃防御进入濒死"), SubmitOpenResponse(Battle, TEXT("Pass"), Error) && Battle.IsDying());
	TestTrue(TEXT("座位 0 放弃救援"), SubmitOpenResponse(Battle, TEXT("Pass"), Error));
	TestTrue(TEXT("濒死者交桃救回"), SubmitOpenResponse(Battle, TEXT("Rescue"), Error, RescueEntityId));

	const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
	TestNotNull(TEXT("救回后应挂起造成伤害者的 SkillConfirm"), Open);
	if (Open == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("响应座位应为伤害来源 0"), Open->ResponderSeat, 0);
	TestEqual(TEXT("触发技能应为伤害来源的 Self 可选技"), Open->SkillDefId, SourceSelfOpt.SkillId);

	TestTrue(TEXT("伤害来源确认发动自作用摸牌"), SubmitOpenResponse(Battle, TEXT("Activate"), Error));
	TestEqual(TEXT("伤害来源手牌加 1"), Battle.GetZones().GetHandCards(0).Num(), Seat0HandBefore + 1);
	TestEqual(TEXT("只派发一次伤害后事件"), Battle.GetPostDamageDispatchCount(), 1);
	TestEqual(TEXT("濒死救回体力保持 1"), Battle.FindPlayer(1)->CurrentHp, 1);
	TestNull(TEXT("结算完毕无挂起请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("事件栈清空"), Battle.GetEventCount(), 0);
	TestTrue(TEXT("杀牌正确收尾入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(StrikeCard));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R3UnsupportedListenerIsolationTest,
	"HeroKill.S20.PostDamage.UnsupportedAndDisabledListenersAreIsolated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R3UnsupportedListenerIsolationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R3TestInternal;

	// 构造尚未实现的 EFF_MODIFY_DAMAGE 被动技 + 正常可执行的摸牌锁定技。
	FHeroKillSkillDefinition DeferredMod = MakeDamageListener(
		TEXT("SKILL_S20_R3_MOD_DMG"), TEXT("AfterDealDamage"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("Other"), 10);
	DeferredMod.Effects[0].HandlerId = TEXT("EFF_MODIFY_DAMAGE");
	DeferredMod.Effects[0].Params.Reset();
	DeferredMod.Effects[0].Params.Add(TEXT("DamageDelta"), FHeroKillEffectParamValue::MakeInt(1));
	DeferredMod.EffectHandlerIds = { TEXT("EFF_MODIFY_DAMAGE") };

	const FHeroKillSkillDefinition ValidDraw = MakeDamageListener(
		TEXT("SKILL_S20_R3_VALID_DRAW"), TEXT("AfterDealDamage"), EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("Other"), 5);

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(DeferredMod.SkillId, DeferredMod);
	Skills.Add(ValidDraw.SkillId, ValidDraw);

	// 场景 1：不可执行监听者已禁用，跳过且不影响正常伤害与其余合格监听者。
	{
		FHeroKillBattle Battle;
		FString Error;
		int32 StrikeCard = 0;
		const FHeroKillBattleStartRequest Request = MakePostDamageRequest(
			2033ULL, 2033ULL, { DeferredMod.SkillId, ValidDraw.SkillId }, {}, Skills);
		if (!TestTrue(TEXT("场景 1 开局并出杀"), StartAndCommitStrike(Battle, Request, StrikeCard, Error)))
		{
			AddInfo(Error);
			return false;
		}
		TestTrue(TEXT("禁用不可执行监听者"),
			FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle).TryDisable(
				FindInstId(Battle, 0, DeferredMod.SkillId), Error));

		const int32 Seat1HandBefore = Battle.GetZones().GetHandCards(1).Num();
		TestTrue(TEXT("放弃防御正常完成，不被已禁用监听者中断"), SubmitOpenResponse(Battle, TEXT("Pass"), Error));
		TestEqual(TEXT("其余合格锁定技正常给目标摸 1 张"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 1);
		TestFalse(TEXT("对局未进入内部故障"), Battle.IsInternalFaulted());
		TestTrue(TEXT("杀牌正常收尾"), Battle.GetZones().GetDiscardPile().Contains(StrikeCard));
	}

	// 场景 2：不可执行监听者处于启用态，单条隔离跳过（零损耗），不中断伤害结算与其他合格监听者。
	{
		FHeroKillBattle Battle;
		FString Error;
		int32 StrikeCard = 0;
		const FHeroKillBattleStartRequest Request = MakePostDamageRequest(
			2034ULL, 2034ULL, { DeferredMod.SkillId, ValidDraw.SkillId }, {}, Skills);
		if (!TestTrue(TEXT("场景 2 开局并出杀"), StartAndCommitStrike(Battle, Request, StrikeCard, Error)))
		{
			AddInfo(Error);
			return false;
		}

		const int32 Seat1HandBefore = Battle.GetZones().GetHandCards(1).Num();
		TestTrue(TEXT("放弃防御正常完成，启用态不可执行监听者单条隔离"), SubmitOpenResponse(Battle, TEXT("Pass"), Error));
		TestEqual(TEXT("其余合格锁定技仍正常给目标摸 1 张"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 1);
		TestFalse(TEXT("对局未进入内部故障"), Battle.IsInternalFaulted());
		TestTrue(TEXT("杀牌正常收尾"), Battle.GetZones().GetDiscardPile().Contains(StrikeCard));
		TestEqual(TEXT("不可执行监听者计次保持 0"),
			Battle.GetSkillRegistry().Find(FindInstId(Battle, 0, DeferredMod.SkillId))->UsedThisTurn, 0);

		bool bFoundIsolatedSkip = false;
		for (const FHeroKillSkillExecutionRecord& Rec : Battle.GetSkillExecutionLog())
		{
			if (Rec.DefId == DeferredMod.SkillId && Rec.bSkipped && !Rec.bEffectApplied)
			{
				bFoundIsolatedSkip = true;
				break;
			}
		}
		TestTrue(TEXT("执行日志记录了单条不可执行监听者的隔离跳过"), bFoundIsolatedSkip);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R3PostDamageBudgetBoundaryTest,
	"HeroKill.S20.PostDamage.BudgetBoundaryDisabledVsEligibleListener",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R3PostDamageBudgetBoundaryTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R3TestInternal;

	const FHeroKillSkillDefinition DrawListener = MakeDamageListener(
		TEXT("SKILL_S20_R3_BUDGET_DRAW"), TEXT("AfterDealDamage"), EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("Other"));
	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(DrawListener.SkillId, DrawListener);

	// 场景 1：预算恰为 1，杀占用唯一名额，唯一伤害后监听者已禁用 -> 不得分配空子事件，原事件正常收尾。
	{
		FHeroKillBattleStartRequest Request = MakePostDamageRequest(2035ULL, 2035ULL, { DrawListener.SkillId }, {}, Skills);
		Request.EventStackBudget = 1;

		FHeroKillBattle Battle;
		FString Error;
		int32 StrikeCard = 0;
		if (!TestTrue(TEXT("唯一预算用于正式杀事件"), StartAndCommitStrike(Battle, Request, StrikeCard, Error)))
		{
			AddInfo(Error);
			return false;
		}
		TestTrue(TEXT("禁用唯一监听者"),
			FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle).TryDisable(
				FindInstId(Battle, 0, DrawListener.SkillId), Error));

		TestTrue(TEXT("无合格监听者时不占子事件预算，杀正常收尾"), SubmitOpenResponse(Battle, TEXT("Pass"), Error));
		TestEqual(TEXT("不得触发预算异常"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::None);
		TestFalse(TEXT("不得触发内部故障"), Battle.IsInternalFaulted());
		TestEqual(TEXT("事件栈清空"), Battle.GetEventCount(), 0);
		TestTrue(TEXT("杀牌正确入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(StrikeCard));
	}

	// 场景 2：预算恰为 1，存在合格且可执行的监听者 -> 确需压入子事件，按既有预算契约拦截为 BudgetExceeded。
	{
		FHeroKillBattleStartRequest Request = MakePostDamageRequest(2036ULL, 2036ULL, { DrawListener.SkillId }, {}, Skills);
		Request.EventStackBudget = 1;

		FHeroKillBattle Battle;
		FString Error;
		int32 StrikeCard = 0;
		if (!TestTrue(TEXT("唯一预算用于正式杀事件"), StartAndCommitStrike(Battle, Request, StrikeCard, Error)))
		{
			AddInfo(Error);
			return false;
		}

		TestFalse(TEXT("确有合格子事件且超出预算时必须拦截"), SubmitOpenResponse(Battle, TEXT("Pass"), Error));
		TestEqual(TEXT("终局状态标记为 BudgetExceeded"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
		TestFalse(TEXT("预算超限不得误标内部故障"), Battle.IsInternalFaulted());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R4OptionalCostPrecheckSharedContextTest,
	"HeroKill.S20.PostDamage.OptionalCostPrecheckRejectsAndResubmitsAcrossTargetRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R4OptionalCostPrecheckSharedContextTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R3TestInternal;

	auto SubmitActivateWithCost = [](FHeroKillBattle& Battle, const TArray<int32>& CostCards, FString& OutError) -> bool
	{
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (Open == nullptr)
		{
			OutError = TEXT("当前没有待响应的 SkillConfirm 请求");
			return false;
		}
		FHeroKillResponse Response;
		Response.BattleId = Battle.GetBattleId();
		Response.RequestSeq = Open->RequestSeq;
		Response.ResponderSeat = Open->ResponderSeat;
		Response.Kind = Open->Kind;
		Response.ChosenAction = TEXT("Activate");
		Response.CostEntityCardIds = CostCards;
		return Battle.TrySubmitResponse(Response, OutError);
	};

	// 场景 1：攻击者（座位 0）AfterDealDamage + TargetRule=Self + 需 1 张弃牌费。
	{
		FHeroKillSkillDefinition SelfCostOpt = MakeDamageListener(
			TEXT("SKILL_S20_R4_DEAL_SELF_COST"), TEXT("AfterDealDamage"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("Self"));
		SelfCostOpt.Cost.DiscardCount = 1;
		SelfCostOpt.CostDiscardCount = 1;

		TMap<FString, FHeroKillSkillDefinition> Skills;
		Skills.Add(SelfCostOpt.SkillId, SelfCostOpt);
		const FHeroKillBattleStartRequest Request = MakePostDamageRequest(2041ULL, 2041ULL, { SelfCostOpt.SkillId }, {}, Skills);

		FHeroKillBattle Battle;
		FString Error;
		int32 StrikeCard = 0;
		if (!TestTrue(TEXT("场景 1 开局并出杀"), StartAndCommitStrike(Battle, Request, StrikeCard, Error)))
		{
			AddInfo(Error);
			return false;
		}
		TestTrue(TEXT("场景 1 放弃防御触发 SkillConfirm"), SubmitOpenResponse(Battle, TEXT("Pass"), Error));
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("场景 1 应挂起 SkillConfirm"), Open))
		{
			return false;
		}
		TestEqual(TEXT("场景 1 响应方为攻击者 0"), Open->ResponderSeat, 0);
		const uint64 SeqBefore = Open->RequestSeq;
		const TArray<int32> HandBefore = Battle.GetZones().GetHandCards(0);
		const TArray<int32> DiscardBefore = Battle.GetZones().GetDiscardPile();
		const uint64 InstId = FindInstId(Battle, 0, SelfCostOpt.SkillId);

		// 非法费用（空列表）必须在预检被拒、局面零变更、原请求保持打开。
		TestFalse(TEXT("场景 1 空费用应在预检被拒"), SubmitActivateWithCost(Battle, {}, Error));
		TestFalse(TEXT("场景 1 预检拒绝不得置内部故障"), Battle.IsInternalFaulted());
		TestNotNull(TEXT("场景 1 原请求保持打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("场景 1 原请求序号不变"), Battle.GetOpenRequest()->RequestSeq, SeqBefore);
		TestEqual(TEXT("场景 1 手牌零变更"), Battle.GetZones().GetHandCards(0), HandBefore);
		TestEqual(TEXT("场景 1 弃牌堆零变更"), Battle.GetZones().GetDiscardPile(), DiscardBefore);
		TestEqual(TEXT("场景 1 计次仍为 0"), Battle.GetSkillRegistry().Find(InstId)->UsedThisTurn, 0);

		// 重新提交合法费用牌：扣费、自摸 1 张、杀收尾。
		const int32 CostCard = HandBefore[0];
		TestTrue(TEXT("场景 1 重提合法费用应成功"), SubmitActivateWithCost(Battle, { CostCard }, Error));
		TestTrue(TEXT("场景 1 费用牌进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(CostCard));
		TestEqual(TEXT("场景 1 扣 1 张再摸 1 张手牌总数保持不变"), Battle.GetZones().GetHandCards(0).Num(), HandBefore.Num());
		TestEqual(TEXT("场景 1 计次变为 1"), Battle.GetSkillRegistry().Find(InstId)->UsedThisTurn, 1);
		TestNull(TEXT("场景 1 完成后无挂起请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("场景 1 事件栈清空"), Battle.GetEventCount(), 0);
		TestTrue(TEXT("场景 1 杀牌收尾入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(StrikeCard));
	}

	// 场景 2：受伤者（座位 1）AfterTakeDamage + TargetRule=Other + 需 1 张弃牌费。
	{
		FHeroKillSkillDefinition VictimOtherCostOpt = MakeDamageListener(
			TEXT("SKILL_S20_R4_TAKE_OTHER_COST"), TEXT("AfterTakeDamage"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("Other"));
		VictimOtherCostOpt.Cost.DiscardCount = 1;
		VictimOtherCostOpt.CostDiscardCount = 1;

		TMap<FString, FHeroKillSkillDefinition> Skills;
		Skills.Add(VictimOtherCostOpt.SkillId, VictimOtherCostOpt);
		const FHeroKillBattleStartRequest Request = MakePostDamageRequest(2042ULL, 2042ULL, {}, { VictimOtherCostOpt.SkillId }, Skills);

		FHeroKillBattle Battle;
		FString Error;
		int32 StrikeCard = 0;
		if (!TestTrue(TEXT("场景 2 开局并出杀"), StartAndCommitStrike(Battle, Request, StrikeCard, Error)))
		{
			AddInfo(Error);
			return false;
		}
		TestTrue(TEXT("场景 2 放弃防御触发 SkillConfirm"), SubmitOpenResponse(Battle, TEXT("Pass"), Error));
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("场景 2 应挂起 SkillConfirm"), Open))
		{
			return false;
		}
		TestEqual(TEXT("场景 2 响应方为受伤者 1"), Open->ResponderSeat, 1);
		const uint64 SeqBefore = Open->RequestSeq;
		const TArray<int32> Seat0HandBefore = Battle.GetZones().GetHandCards(0);
		const TArray<int32> Seat1HandBefore = Battle.GetZones().GetHandCards(1);
		const uint64 InstId = FindInstId(Battle, 1, VictimOtherCostOpt.SkillId);

		TestFalse(TEXT("场景 2 空费用应在预检被拒"), SubmitActivateWithCost(Battle, {}, Error));
		TestFalse(TEXT("场景 2 预检拒绝不得置内部故障"), Battle.IsInternalFaulted());
		TestNotNull(TEXT("场景 2 原请求保持打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("场景 2 原请求序号不变"), Battle.GetOpenRequest()->RequestSeq, SeqBefore);
		TestEqual(TEXT("场景 2 座位 1 手牌零变更"), Battle.GetZones().GetHandCards(1), Seat1HandBefore);
		TestEqual(TEXT("场景 2 计次仍为 0"), Battle.GetSkillRegistry().Find(InstId)->UsedThisTurn, 0);

		const int32 CostCard = Seat1HandBefore[0];
		TestTrue(TEXT("场景 2 重提合法费用应成功"), SubmitActivateWithCost(Battle, { CostCard }, Error));
		TestTrue(TEXT("场景 2 费用牌进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(CostCard));
		TestEqual(TEXT("场景 2 座位 1 支付 1 张牌"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore.Num() - 1);
		TestEqual(TEXT("场景 2 效果指向对侧攻击者座位 0 摸 1 张"), Battle.GetZones().GetHandCards(0).Num(), Seat0HandBefore.Num() + 1);
		TestNull(TEXT("场景 2 完成后无挂起请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("场景 2 事件栈清空"), Battle.GetEventCount(), 0);
		TestTrue(TEXT("场景 2 杀牌收尾入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(StrikeCard));
	}

	// 场景 3：攻击者（座位 0）AfterDealDamage + TargetRule=Other + RequireTargetChoice=true（无预绑目标延后选目标）+ 需 1 张弃牌费。
	{
		FHeroKillSkillDefinition DeferredCostOpt = MakeDamageListener(
			TEXT("SKILL_S20_R4_DEAL_DEFERRED_COST"), TEXT("AfterDealDamage"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("Other"));
		DeferredCostOpt.Cost.DiscardCount = 1;
		DeferredCostOpt.CostDiscardCount = 1;
		DeferredCostOpt.Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));

		TMap<FString, FHeroKillSkillDefinition> Skills;
		Skills.Add(DeferredCostOpt.SkillId, DeferredCostOpt);
		const FHeroKillBattleStartRequest Request = MakePostDamageRequest(2043ULL, 2043ULL, { DeferredCostOpt.SkillId }, {}, Skills);

		FHeroKillBattle Battle;
		FString Error;
		int32 StrikeCard = 0;
		if (!TestTrue(TEXT("场景 3 开局并出杀"), StartAndCommitStrike(Battle, Request, StrikeCard, Error)))
		{
			AddInfo(Error);
			return false;
		}
		TestTrue(TEXT("场景 3 放弃防御触发 SkillConfirm"), SubmitOpenResponse(Battle, TEXT("Pass"), Error));
		const FHeroKillDecisionRequest* ConfirmReq = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("场景 3 应挂起 SkillConfirm"), ConfirmReq))
		{
			return false;
		}
		TestEqual(TEXT("场景 3 延后选目标技能确认前未预绑目标"), ConfirmReq->TargetSeat, -1);
		const uint64 SeqBefore = ConfirmReq->RequestSeq;
		const TArray<int32> Seat0HandBefore = Battle.GetZones().GetHandCards(0);
		const int32 Seat1HandBefore = Battle.GetZones().GetHandCards(1).Num();

		TestFalse(TEXT("场景 3 空费用应在预检被拒"), SubmitActivateWithCost(Battle, {}, Error));
		TestFalse(TEXT("场景 3 预检拒绝不得置内部故障"), Battle.IsInternalFaulted());
		TestNotNull(TEXT("场景 3 原请求保持打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("场景 3 原请求序号不变"), Battle.GetOpenRequest()->RequestSeq, SeqBefore);
		TestEqual(TEXT("场景 3 座位 0 手牌零变更"), Battle.GetZones().GetHandCards(0), Seat0HandBefore);

		const int32 CostCard = Seat0HandBefore[0];
		TestTrue(TEXT("场景 3 重提合法费用后挂起 SkillEffectTarget"), SubmitActivateWithCost(Battle, { CostCard }, Error));
		TestTrue(TEXT("场景 3 费用牌进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(CostCard));

		const FHeroKillDecisionRequest* TargetReq = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("场景 3 判定成功后应打开 SkillEffectTarget"), TargetReq))
		{
			return false;
		}
		TestEqual(TEXT("场景 3 请求类型为 SkillEffectTarget"), TargetReq->Kind, EHeroKillRequestKind::SkillEffectTarget);
		TestTrue(TEXT("场景 3 候选目标包含座位 1"), TargetReq->AllowedTargetSeats.Contains(1));

		FHeroKillResponse ChooseTarget;
		ChooseTarget.BattleId = Battle.GetBattleId();
		ChooseTarget.RequestSeq = TargetReq->RequestSeq;
		ChooseTarget.ResponderSeat = TargetReq->ResponderSeat;
		ChooseTarget.Kind = TargetReq->Kind;
		ChooseTarget.ChosenAction = TEXT("SelectTarget");
		ChooseTarget.ChosenTargetSeat = 1;
		TestTrue(TEXT("场景 3 提交目标座位 1 应成功"), Battle.TrySubmitResponse(ChooseTarget, Error));
		TestEqual(TEXT("场景 3 座位 1 摸 1 张牌"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 1);
		TestNull(TEXT("场景 3 完成后无挂起请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("场景 3 事件栈清空"), Battle.GetEventCount(), 0);
		TestTrue(TEXT("场景 3 杀牌收尾入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(StrikeCard));
	}
	return true;
}
