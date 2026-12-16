// 版权与工程归属：HeroKill
// 职责：回归第 21 步首轮审核发现的多层异步恢复、效果组合预检和转化锦囊响应。
// 依赖：固定牌序夹具、技能执行器和对局正式响应接口。
// 生命周期边界：仅在编辑器自动化期间运行，每个场景使用独立对局。

#include "Misc/AutomationTest.h"

#include "HeroKillS21Fixture.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Skills/HeroKillSkillEffects.h"
#include "Skills/HeroKillSkillExecutor.h"

namespace HeroKillS21TestInternal
{
	/** 构造默认必定成功的摸牌监听者，优先级控制同一时点的先后顺序。 */
	FHeroKillSkillDefinition MakeListener(const TCHAR* Id, const TCHAR* Timing, int32 Priority = 0)
	{
		FHeroKillSkillDefinition Def;
		Def.SkillId = Id;
		Def.Name = Id;
		Def.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
		Def.ListenTiming = Timing;
		Def.TargetRule = TEXT("Self");
		Def.Priority = Priority;
		FHeroKillEffectSpec Draw;
		Draw.HandlerId = TEXT("EFF_DRAW_CARDS");
		Draw.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		Def.Effects.Add(Draw);
		return Def;
	}

	/** 构造子时点派发效果，可选择复用事件帧验证游标隔离。 */
	FHeroKillEffectSpec ChildTiming(const TCHAR* Timing, bool bReuse = false)
	{
		FHeroKillEffectSpec Effect;
		Effect.HandlerId = TEXT("EFF_TRIGGER_TIMING");
		Effect.Params.Add(TEXT("ChildTiming"), FHeroKillEffectParamValue::MakeString(Timing));
		Effect.Params.Add(TEXT("SameEventDedupTest"), FHeroKillEffectParamValue::MakeBool(bReuse));
		return Effect;
	}

	/** 构造转化摸牌锦囊的单条效果。 */
	FHeroKillEffectSpec ConvertDraw()
	{
		FHeroKillEffectSpec Effect;
		Effect.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
		Effect.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
		return Effect;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21NestedResumeTest,
	"HeroKill.S21.Chain.ThreeLevelsResumeInOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21NestedResumeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;

	// 祖父和父的下一游标分别为 1 和 2，即使复用同一帧也不能互相覆盖。
	for (const bool bReuse : { false, true })
	{
		auto Grand = MakeListener(TEXT("Grand"), TEXT("Outer"), 10);
		Grand.Effects = { ChildTiming(TEXT("Middle"), bReuse) };
		auto Parent = MakeListener(TEXT("Parent"), TEXT("Middle"), 10);
		Parent.Effects = { ChildTiming(TEXT("Inner"), bReuse) };
		auto Child = MakeListener(TEXT("Child"), TEXT("Inner"));
		Child.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
		Child.bAskBeforeRoll = true;
		TMap<FString, FHeroKillSkillDefinition> Skills;
		for (const auto& Def : { Grand, Parent, Child, MakeListener(TEXT("Before"), TEXT("Middle"), 20),
			MakeListener(TEXT("ParentTail"), TEXT("Middle")), MakeListener(TEXT("GrandTail"), TEXT("Outer")) })
		{
			Skills.Add(Def.SkillId, Def);
		}
		TArray<FString> Ids;
		Skills.GetKeys(Ids);
		FHeroKillBattle Battle;
		FString Error;
		if (!TestTrue(TEXT("连锁对局开局"), Battle.TryStart(MakeBaseRequest(2110, 2110, Ids, {}, Skills), Error))
			|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error)))
		{
			return false;
		}
		const int32 Initial = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("触发三层连锁"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("Outer"), true, 0, {}, Error));
		const auto* Request = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("等待孙技能确认"), Request))
		{
			return false;
		}
		TestEqual(TEXT("请求归孙技能"), Request->SkillDefId, Child.SkillId);
		TestEqual(TEXT("只给新事件记预算"), Battle.GetOperationEventCount(), bReuse ? 1 : 3);
		TestEqual(TEXT("挂起前仅父队列前项摸牌"), Battle.GetZones().GetHandCards(0).Num(), Initial + 1);
		const int32 LogStart = Battle.GetSkillExecutionLog().Num();
		TestTrue(TEXT("响应孙技能"), SubmitSimpleResponse(Battle, bReuse ? TEXT("Decline") : TEXT("Activate"), Error));
		TArray<FString> Completed;
		for (int32 Index = LogStart; Index < Battle.GetSkillExecutionLog().Num(); ++Index)
		{
			Completed.Add(Battle.GetSkillExecutionLog()[Index].DefId);
		}
		TestEqual(TEXT("先孙后父再祖父，尾项各执行一次"), FString::Join(Completed, TEXT(",")), TEXT("Child,ParentTail,GrandTail"));
		TestEqual(TEXT("按确认或放弃核对实得牌数"), Battle.GetZones().GetHandCards(0).Num(), Initial + (bReuse ? 3 : 4));
		TestNull(TEXT("请求已关闭"), Battle.GetOpenRequest());
		TestEqual(TEXT("事件栈已清空"), Battle.GetEventCount(), 0);
		TestEqual(TEXT("根操作预算已关闭"), Battle.GetOperationEventCount(), 0);
		TestTrue(TEXT("技能队列允许下一次派发"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("Empty"), true, 0, {}, Error));
		TestTrue(TEXT("可以继续结束出牌"), Battle.TryEndPlay(0, Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21RescueQueueTest,
	"HeroKill.S21.Chain.RescueResumesDamageAfterNestedChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21RescueQueueTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	auto Parent = MakeListener(TEXT("DamageParent"), TEXT("AfterDealDamage"));
	Parent.Effects = { ChildTiming(TEXT("AfterRescue")) };
	auto Child = MakeListener(TEXT("RescueChild"), TEXT("AfterRescue"));
	Child.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	Child.bAskBeforeRoll = true;
	auto Invalid = MakeListener(TEXT("BadChild"), TEXT("AfterRescue"));
	Invalid.Effects = { ConvertDraw() };
	FHeroKillBattle Battle;
	FString Error;
	if (!TestTrue(TEXT("救援对局开局"), Battle.TryStart(MakeBaseRequest(2114, 2114,
		{ Parent.SkillId, Child.SkillId, Invalid.SkillId }, {},
		{ { Parent.SkillId, Parent }, { Child.SkillId, Child }, { Invalid.SkillId, Invalid } }), Error)))
	{
		return false;
	}
	// 夹具直接施加伤害，让伤害流程自行持有根事件，避免进攻牌收尾掩盖根帧残留。
	FHeroKillDamageRequest Damage;
	Damage.SourceSeat = 0;
	Damage.TargetSeat = 1;
	Damage.BaseDamage = 4;
	TestTrue(TEXT("伤害进入濒死"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Damage, Error));
	TestTrue(TEXT("座位零用第五张实体牌救回"), SubmitSimpleResponse(Battle, TEXT("Rescue"), Error, 5));
	TestTrue(TEXT("嵌套转化被隔离且有原因"), Battle.GetSkillExecutionLog().ContainsByPredicate([&Invalid](const auto& Item)
	{
		return Item.DefId == Invalid.SkillId && Item.bSkipped && Item.SkipReason.Contains(TEXT("EFF_VIRTUAL_CARD_CONVERT"));
	}));
	TestTrue(TEXT("等待合法子技能"), Battle.GetOpenRequest() && Battle.GetOpenRequest()->SkillDefId == Child.SkillId);
	TestTrue(TEXT("放弃子技能"), SubmitSimpleResponse(Battle, TEXT("Decline"), Error));
	TestEqual(TEXT("救回后根伤害帧如期收尾"), Battle.GetEventCount(), 0);
	TestEqual(TEXT("预算归零"), Battle.GetOperationEventCount(), 0);
	TestTrue(TEXT("可继续推进阶段"), Battle.TryAdvancePhase(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21InvalidConvertTest,
	"HeroKill.S21.VirtualConvert.PassiveAndMixedRejectedBeforeCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21InvalidConvertTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	auto Forced = MakeListener(TEXT("Forced"), TEXT("Convert"), 10);
	Forced.Effects = { ConvertDraw() };
	Forced.BaseProbBp = 5000;
	auto Optional = Forced;
	Optional.SkillId = TEXT("Optional");
	Optional.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	Optional.bAskBeforeRoll = true;
	Optional.Cost.CardCount = Optional.CostCardCount = 1;
	auto Mixed = Optional;
	Mixed.SkillId = TEXT("Mixed");
	Mixed.TriggerMode = EHeroKillSkillTriggerMode::Active;
	Mixed.Effects.Add(MakeListener(TEXT("Draw"), TEXT("Convert")).Effects[0]);

	TMap<FString, FHeroKillSkillDefinition> Skills;
	for (const auto& Def : { Forced, Optional, Mixed })
	{
		Skills.Add(Def.SkillId, Def);
	}
	FHeroKillBattle Battle;
	FString Error;
	if (!TestTrue(TEXT("转化对局开局"), Battle.TryStart(MakeBaseRequest(2111, 2111,
		{ Forced.SkillId, Optional.SkillId, Mixed.SkillId }, {}, Skills), Error)) || !AdvanceToPlay(Battle, Error))
	{
		return false;
	}
	const TArray<int32> Hand = Battle.GetZones().GetHandCards(0);
	const uint64 Draws = Battle.GetRng().GetSkillStream().GetRawDrawsConsumed();
	TestFalse(TEXT("伴生效果在设置意图时拒绝"), Battle.TrySetActiveSkillIntent(0, FindInstId(Battle, 0, Mixed.SkillId), { Hand[0] }, 0, Error));
	TestTrue(TEXT("明确指出转化配置错误"), Error.Contains(TEXT("EFF_VIRTUAL_CARD_CONVERT")));
	TestFalse(TEXT("不留下主动意图"), Battle.GetActiveSkillIntent().bActive);
	TestTrue(TEXT("被动转化只隔离自身"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("Convert"), true, 0, {}, Error));
	TestNull(TEXT("可选转化不发确认请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("未分配事件"), Battle.GetOperationEventCount(), 0);
	TestEqual(TEXT("没有移牌"), Battle.GetZones().GetHandCards(0), Hand);
	TestEqual(TEXT("没有随机抽数"), Battle.GetRng().GetSkillStream().GetRawDrawsConsumed(), Draws);
	TestEqual(TEXT("没有自然判定"), Battle.GetSkillRollStats().Attempts, 0);
	TestEqual(TEXT("两条被动均有隔离记录"), Battle.GetSkillExecutionLog().Num(), 2);
	for (const auto& Record : Battle.GetSkillExecutionLog())
	{
		TestTrue(TEXT("记录原因且无扣费或生效"), Record.bSkipped && !Record.bEffectApplied && !Record.bConfirmed
			&& Record.PaidCostCardIds.IsEmpty() && Record.SkipReason.Contains(TEXT("EFF_VIRTUAL_CARD_CONVERT")));
	}
	for (const auto& Instance : Battle.GetSkillRegistry().GetAllInstances())
	{
		TestTrue(TEXT("回合和整局均未计次"), Instance.UsedThisTurn == 0 && Instance.UsedThisMatch == 0);
	}
	for (const auto& Def : { Forced, Optional })
	{
		const auto* Counts = Battle.GetSkillFunnel().Find(FHeroKillSkillEffects::MakeFunnelKey(Def, Def.BaseProbBp));
		TestTrue(TEXT("只记跳过，不记判定和生效"), Counts && Counts->TotalEvents == 1 && Counts->NaturalJudgments == 0 && Counts->EffectsApplied == 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21TimingOrderTest,
	"HeroKill.S21.Chain.RejectNonterminalTimingBeforeDispatch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21TimingOrderTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	auto Early = MakeListener(TEXT("Early"), TEXT("Root"), 20);
	Early.Effects.Insert(ChildTiming(TEXT("Choice")), 0);
	auto Twice = MakeListener(TEXT("Twice"), TEXT("Root"), 10);
	Twice.Effects = { ChildTiming(TEXT("Choice")), ChildTiming(TEXT("Choice")) };
	auto Valid = MakeListener(TEXT("Valid"), TEXT("Root"));
	Valid.Effects.Add(ChildTiming(TEXT("Choice")));
	auto Choice = MakeListener(TEXT("Choice"), TEXT("Choice"));
	Choice.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	Choice.bAskBeforeRoll = true;
	TMap<FString, FHeroKillSkillDefinition> Skills;
	for (const auto& Def : { Early, Twice, Valid, Choice })
	{
		Skills.Add(Def.SkillId, Def);
	}
	FHeroKillBattle Battle;
	FString Error;
	if (!TestTrue(TEXT("顺序对局开局"), Battle.TryStart(MakeBaseRequest(2112, 2112,
		{ Early.SkillId, Twice.SkillId, Valid.SkillId, Choice.SkillId }, {}, Skills), Error)))
	{
		return false;
	}
	const int32 Initial = Battle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("保留末项派发的合法技能"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("Root"), true, 0, {}, Error));
	for (const auto& Def : { Early, Twice })
	{
		const auto* Record = Battle.GetSkillExecutionLog().FindByPredicate([&Def](const auto& Item) { return Item.DefId == Def.SkillId; });
		TestTrue(TEXT("非末项触发记录跳过原因"), Record && Record->bSkipped && Record->SkipReason.Contains(TEXT("EFF_TRIGGER_TIMING")));
		const auto* Instance = Battle.GetSkillRegistry().Find(FindInstId(Battle, 0, Def.SkillId));
		TestTrue(TEXT("非法序列不计次"), Instance && Instance->UsedThisMatch == 0);
	}
	TestEqual(TEXT("仅合法父技判定"), Battle.GetSkillRollStats().Attempts, 1);
	TestEqual(TEXT("仅合法前置摸牌落地"), Battle.GetZones().GetHandCards(0).Num(), Initial + 1);
	TestEqual(TEXT("根事件只派发一次子时点"), Battle.GetOperationEventCount(), 2);
	TestTrue(TEXT("一次确认完成子技"), SubmitSimpleResponse(Battle, TEXT("Activate"), Error));
	TestEqual(TEXT("子技摸牌一次"), Battle.GetZones().GetHandCards(0).Num(), Initial + 2);
	TestNull(TEXT("无第二个请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("无残留事件"), Battle.GetEventCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21ConvertedTrickTest,
	"HeroKill.S21.VirtualConvert.DrawNullifyAndResolve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21ConvertedTrickTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	for (const bool bNullify : { true, false })
	{
		auto Def = MakeListener(TEXT("ConvertDraw"), TEXT("ActivePlayPhase"));
		Def.TriggerMode = EHeroKillSkillTriggerMode::Active;
		Def.TargetRule = TEXT("None");
		Def.Cost.CardCount = Def.CostCardCount = bNullify ? 2 : 0;
		Def.Effects = { ConvertDraw() };
		auto Req = MakeBaseRequest(2113, 2113, { Def.SkillId }, {}, { { Def.SkillId, Def } });
		Req.CardsById[TEXT("CARD_DRAW")].ResponseCardIds = { TEXT("CARD_NULLIFY") };
		Req.CardsById.Add(TEXT("CARD_NULLIFY"), MakeCardDef(TEXT("CARD_NULLIFY"), EHeroKillCardCategory::Trick,
			TEXT("Immediate"), TEXT("ResponseToTrick"), TEXT("EFF_NULLIFY")));
		Req.Deck.Entries[1].CardId = TEXT("CARD_NULLIFY");
		FHeroKillBattle Battle;
		FString Error;
		if (!TestTrue(TEXT("抵消对局开局"), Battle.TryStart(Req, Error)) || !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error)))
		{
			return false;
		}
		const TArray<int32> Hand = Battle.GetZones().GetHandCards(0);
		const TArray<int32> Bases = bNullify ? TArray<int32>{ Hand[0], Hand[1] } : TArray<int32>{};
		TestTrue(TEXT("设置转化意图"), Battle.TrySetActiveSkillIntent(0, FindInstId(Battle, 0, Def.SkillId), Bases, -1, Error));
		TestTrue(TEXT("提交带抵消名单的转化锦囊"), Battle.TryCommitActiveSkillIntent(0, Error));
		const auto* Request = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("必须先询问抵消"), Request))
		{
			return false;
		}
		TestEqual(TEXT("询问对手"), Request->ResponderSeat, 1);
		TestEqual(TEXT("沿用正式锦囊请求"), Request->Kind, EHeroKillRequestKind::TrickNullify);
		TestEqual(TEXT("不重复开启根操作"), Battle.GetOperationEventCount(), 1);
		TestEqual(TEXT("底牌只锁入当前事件"), Battle.GetZones().GetSettlementCardsByEvent(Request->SourceEventId), Bases);
		TestEqual(TEXT("询问前没有摸牌"), Battle.GetZones().GetHandCards(0).Num(), Hand.Num() - Bases.Num());
		TestFalse(TEXT("白名单外手牌不能抵消"), SubmitSimpleResponse(Battle, TEXT("Nullify"), Error, 4));
		if (bNullify)
		{
			TestTrue(TEXT("交抵消牌"), SubmitSimpleResponse(Battle, TEXT("Nullify"), Error, 2));
			TestTrue(TEXT("底牌和抵消牌均已弃置"), Battle.GetZones().GetDiscardPile().Contains(Bases[0])
				&& Battle.GetZones().GetDiscardPile().Contains(Bases[1]) && Battle.GetZones().GetDiscardPile().Contains(2));
		}
		else
		{
			TestTrue(TEXT("放行摸牌"), SubmitSimpleResponse(Battle, TEXT("Resolve"), Error));
			TestTrue(TEXT("零底牌无弃牌"), Battle.GetZones().GetDiscardPile().IsEmpty());
		}
		TestEqual(TEXT("仅放行时行动者摸牌"), Battle.GetZones().GetHandCards(0).Num(), Hand.Num() - Bases.Num() + (bNullify ? 0 : 1));
		TestNull(TEXT("抵消请求关闭"), Battle.GetOpenRequest());
		TestEqual(TEXT("锦囊收尾清栈"), Battle.GetEventCount(), 0);
		TestEqual(TEXT("操作预算归零"), Battle.GetOperationEventCount(), 0);
	}
	return true;
}
