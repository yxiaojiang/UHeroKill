// 版权与工程归属：HeroKill
// 职责：验收 Step 20 第 2 轮整改（S20-R1-01 至 S20-R1-05）：正式出牌伤害链触发被动技、未预绑目标的后选目标技、响应开放字段严格边界、带费用强制技拒载且不留孤帧，以及不可执行主动转化技扣费前零损耗拒绝。
// 依赖：HeroKillBattle、HeroKillSkillExecutor、HeroKillBattleTestAccessor 与 AutomationTest。
// 生命周期边界：仅存在于 Editor 测试模块，零 UObject 分配。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Skills/HeroKillSkillExecutor.h"

namespace HeroKillS20R2TestInternal
{
	/** 构造含杀牌定义与固定顺序牌表的对局开局请求。 */
	FHeroKillBattleStartRequest MakeStrikeAndSkillRequest(
		uint64 BattleId,
		uint64 Seed,
		const TArray<FString>& Seat0Skills,
		const TMap<FString, FHeroKillSkillDefinition>& SkillsById)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = BattleId;
		Req.BattleSeed = Seed;
		Req.RuleSetId = TEXT("RULE_S20_R2");
		Req.ContentVersion = TEXT("0.20.2-test");
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;
		Req.MaxRounds = 50;
		Req.EventStackBudget = 128;

		FHeroKillCardDefinition StrikeDef;
		StrikeDef.CardId = TEXT("CARD_DEMO_STRIKE");
		StrikeDef.Name = TEXT("演武杀");
		StrikeDef.Category = EHeroKillCardCategory::Basic;
		StrikeDef.Timing = TEXT("PlayPhase");
		StrikeDef.MinTargets = 1;
		StrikeDef.MaxTargets = 1;
		StrikeDef.BaseDistance = 1;
		StrikeDef.LimitPerTurn = 1;
		StrikeDef.ResponseCardIds.Add(TEXT("CARD_DEMO_DODGE"));
		FHeroKillEffectSpec DmgSpec;
		DmgSpec.HandlerId = TEXT("EFF_DEAL_DAMAGE");
		DmgSpec.Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(1));
		StrikeDef.Effects.Add(DmgSpec);
		StrikeDef.bEnabled = true;
		Req.CardsById.Add(StrikeDef.CardId, StrikeDef);

		Req.Deck.DeckId = TEXT("DECK_S20_R2");
		Req.Deck.Name = TEXT("演武 S20 R2 牌表");
		Req.Deck.Version = TEXT("0.20.2-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		Req.Deck.ExpectedTotalCount = 24;

		for (int32 Idx = 0; Idx < 24; ++Idx)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = StrikeDef.CardId;
			Entry.Suit = (Idx % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical((Idx % 13) + 1, Entry.Rank);
			Entry.Count = 1;
			Req.Deck.Entries.Add(Entry);
		}

		Req.SkillsById = SkillsById;

		Req.Seat0Hero.HeroId = TEXT("HERO_S20_R2_0");
		Req.Seat0Hero.Name = TEXT("演武甲");
		Req.Seat0Hero.Faction = TEXT("Demo");
		Req.Seat0Hero.MaxHp = 4;
		Req.Seat0Hero.InitialHp = 4;
		Req.Seat0Hero.InnateSkillIds = Seat0Skills;

		Req.Seat1Hero.HeroId = TEXT("HERO_S20_R2_1");
		Req.Seat1Hero.Name = TEXT("演武乙");
		Req.Seat1Hero.Faction = TEXT("Demo");
		Req.Seat1Hero.MaxHp = 4;
		Req.Seat1Hero.InitialHp = 4;
		return Req;
	}

	/** 推进至出牌阶段。 */
	bool AdvanceToPlayPhase(FHeroKillBattle& Battle, FString& OutError)
	{
		return Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError);
	}

	/** 查找指定座位与定义 ID 的实例号。 */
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

	/** 构造摸牌效果定义。 */
	FHeroKillEffectSpec MakeDraw(int32 Count, const FString& Branches = FString(), bool bRequireTargetChoice = false)
	{
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = TEXT("EFF_DRAW_CARDS");
		Spec.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(Count));
		if (!Branches.IsEmpty())
		{
			Spec.Params.Add(TEXT("ChoiceBranches"), FHeroKillEffectParamValue::MakeString(Branches));
		}
		if (bRequireTargetChoice)
		{
			Spec.Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
		}
		return Spec;
	}

	/** 构造回复体力效果定义。 */
	FHeroKillEffectSpec MakeHeal(int32 Amount)
	{
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = TEXT("EFF_HEAL_HP");
		Spec.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(Amount));
		return Spec;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R2FormalDamageChainTest,
	"HeroKill.S20.FormalChain.StrikeDamageTriggersMandatoryOptionalAndUnmatched",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R2FormalDamageChainTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R2TestInternal;

	// 1. 监听 AfterDealDamage 的强制技（高优先级，自动摸 1 张）；
	FHeroKillSkillDefinition LockDef;
	LockDef.SkillId = TEXT("SKILL_S20_R2_LOCK_DMG");
	LockDef.Name = TEXT("演武伤害后锁定摸牌");
	LockDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	LockDef.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	LockDef.ListenTiming = TEXT("AfterDealDamage");
	LockDef.TargetRule = TEXT("Other");
	LockDef.Priority = 10;
	LockDef.BaseProbBp = 10000;
	LockDef.Effects.Add(MakeDraw(1));
	LockDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	// 2. 监听 AfterDealDamage 的可选技（低优先级，先弹 SkillConfirm，确认后摸 1 张）；
	FHeroKillSkillDefinition OptDef;
	OptDef.SkillId = TEXT("SKILL_S20_R2_OPT_DMG");
	OptDef.Name = TEXT("演武伤害后可选补牌");
	OptDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	OptDef.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	OptDef.ListenTiming = TEXT("AfterDealDamage");
	OptDef.bAskBeforeRoll = true;
	OptDef.TargetRule = TEXT("Other");
	OptDef.Priority = 5;
	OptDef.BaseProbBp = 10000;
	OptDef.Effects.Add(MakeDraw(1));
	OptDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	// 3. 监听 BeforeDraw 的强制技（不匹配 AfterDealDamage，绝不触发）。
	FHeroKillSkillDefinition UnmatchedDef;
	UnmatchedDef.SkillId = TEXT("SKILL_S20_R2_UNMATCHED");
	UnmatchedDef.Name = TEXT("演武无关时点技");
	UnmatchedDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	UnmatchedDef.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	UnmatchedDef.ListenTiming = TEXT("BeforeDraw");
	UnmatchedDef.TargetRule = TEXT("None");
	UnmatchedDef.BaseProbBp = 10000;
	UnmatchedDef.Effects.Add(MakeDraw(1));
	UnmatchedDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(LockDef.SkillId, LockDef);
	Skills.Add(OptDef.SkillId, OptDef);
	Skills.Add(UnmatchedDef.SkillId, UnmatchedDef);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"),
		Battle.TryStart(MakeStrikeAndSkillRequest(2021ULL, 2021ULL, { LockDef.SkillId, OptDef.SkillId, UnmatchedDef.SkillId }, Skills), Error));
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlayPhase(Battle, Error));

	const int32 StrikeCard = Battle.GetZones().GetHandCards(0)[0];
	const int32 Seat1HandBefore = Battle.GetZones().GetHandCards(1).Num();

	// 走正式出牌意图 -> 杀 -> 对手 Pass 承受 1 点伤害。
	TestTrue(TEXT("设置出杀意图"), Battle.TrySetPlayIntent(0, StrikeCard, 1, Error));
	TestTrue(TEXT("提交出杀意图"), Battle.TryCommitPlayIntent(0, Error));
	const FHeroKillDecisionRequest* DefendReq = Battle.GetOpenRequest();
	TestNotNull(TEXT("应挂起 StrikeDefend"), DefendReq);
	if (DefendReq == nullptr)
	{
		return false;
	}
	FHeroKillResponse PassDefend;
	PassDefend.BattleId = Battle.GetBattleId();
	PassDefend.RequestSeq = DefendReq->RequestSeq;
	PassDefend.ResponderSeat = 1;
	PassDefend.Kind = EHeroKillRequestKind::StrikeDefend;
	PassDefend.ChosenAction = TEXT("Pass");
	TestTrue(TEXT("提交放弃防御"), Battle.TrySubmitResponse(PassDefend, Error));

	// 伤害后计数应 +1；强制锁定技已自动摸 1 张；可选技正挂起等待 SkillConfirm；无关时点技未触发。
	TestEqual(TEXT("伤害后计数为 1"), Battle.GetPostDamageDispatchCount(), 1);
	TestEqual(TEXT("目标座位 1 体力扣至 3"), Battle.FindPlayer(1)->CurrentHp, 3);
	TestEqual(TEXT("强制锁定技已自动给目标摸 1 张"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 1);
	TestEqual(TEXT("未匹配时点技能次数仍为 0"), Battle.GetSkillRegistry().Find(FindInstId(Battle, 0, UnmatchedDef.SkillId))->UsedThisTurn, 0);

	const FHeroKillDecisionRequest* ConfirmReq = Battle.GetOpenRequest();
	TestNotNull(TEXT("可选技应挂起 SkillConfirm"), ConfirmReq);
	if (ConfirmReq == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("请求类型为 SkillConfirm"), ConfirmReq->Kind, EHeroKillRequestKind::SkillConfirm);
	TestEqual(TEXT("请求技能为可选技"), ConfirmReq->SkillDefId, OptDef.SkillId);

	// 确认发动可选技后，可选技结算，且原杀牌事件正确收尾（杀牌入弃牌堆、栈空、可继续结束出牌）。
	FHeroKillResponse ActivateOpt;
	ActivateOpt.BattleId = Battle.GetBattleId();
	ActivateOpt.RequestSeq = ConfirmReq->RequestSeq;
	ActivateOpt.ResponderSeat = 0;
	ActivateOpt.Kind = EHeroKillRequestKind::SkillConfirm;
	ActivateOpt.ChosenAction = TEXT("Activate");
	TestTrue(TEXT("确认发动伤害后可选技"), Battle.TrySubmitResponse(ActivateOpt, Error));

	TestNull(TEXT("全部响应完成后无挂起请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("原杀牌事件与子事件已彻底清栈"), Battle.GetEventCount(), 0);
	TestTrue(TEXT("杀底牌已正确进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(StrikeCard));
	TestEqual(TEXT("可选技生效后再给目标摸 1 张"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 2);
	TestTrue(TEXT("原事件收尾后顶层命令 TryEndPlay 可正常继续"), Battle.TryEndPlay(0, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R2DeferredTargetNoPreboundTest,
	"HeroKill.S20.DeferredTarget.NoPreboundTargetConfirmDeclineFailAndSuccess",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R2DeferredTargetNoPreboundTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R2TestInternal;

	FHeroKillSkillDefinition Def;
	Def.SkillId = TEXT("SKILL_S20_R2_DEFERRED_TARGET");
	Def.Name = TEXT("演武无预绑后选目标技");
	Def.SourceCategory = EHeroKillSkillDefSource::Innate;
	Def.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	Def.ListenTiming = TEXT("OnDeferredTargetTest");
	Def.bAskBeforeRoll = true;
	Def.TargetRule = TEXT("Other");
	Def.BaseProbBp = 3500;
	Def.LimitPerTurn = 0;
	Def.CountPolicy = EHeroKillSkillCountPolicy::OnSuccess;
	Def.Effects.Add(MakeDraw(1, FString(), true));
	Def.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(Def.SkillId, Def);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"),
		Battle.TryStart(MakeStrikeAndSkillRequest(2022ULL, 2022ULL, { Def.SkillId }, Skills), Error));
	const uint64 InstId = FindInstId(Battle, 0, Def.SkillId);
	const uint64 Draws0 = Battle.GetRng().GetSkillStream().GetRawDrawsConsumed();

	// 1. 事件不预绑目标（bHasTargetSeat=false, TargetSeat=-1）：必须打开 SkillConfirm，不能被提前跳过。
	TestTrue(TEXT("无预绑目标触发应挂起确认"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnDeferredTargetTest"), false, -1, {}, Error));
	const FHeroKillDecisionRequest* ReqDecline = Battle.GetOpenRequest();
	TestNotNull(TEXT("无预绑目标必须打开 SkillConfirm"), ReqDecline);
	if (ReqDecline == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("请求类型为 SkillConfirm"), ReqDecline->Kind, EHeroKillRequestKind::SkillConfirm);
	FHeroKillResponse DeclineResp;
	DeclineResp.BattleId = Battle.GetBattleId();
	DeclineResp.RequestSeq = ReqDecline->RequestSeq;
	DeclineResp.ResponderSeat = 0;
	DeclineResp.Kind = EHeroKillRequestKind::SkillConfirm;
	DeclineResp.ChosenAction = TEXT("Decline");
	TestTrue(TEXT("放弃无预绑目标技能"), Battle.TrySubmitResponse(DeclineResp, Error));
	TestEqual(TEXT("放弃零抽数"), Battle.GetRng().GetSkillStream().GetRawDrawsConsumed(), Draws0);
	TestEqual(TEXT("放弃不进自然分母"), Battle.GetSkillRollStats().Attempts, 0);

	// 2. 确认但判定失败：不打开选目标请求、不计次（OnSuccess）。
	TestTrue(TEXT("无预绑目标第二次触发"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnDeferredTargetTest"), false, -1, {}, Error));
	const FHeroKillDecisionRequest* ReqFail = Battle.GetOpenRequest();
	TestNotNull(TEXT("打开第二次 SkillConfirm"), ReqFail);
	if (ReqFail == nullptr)
	{
		return false;
	}
	FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Fail);
	FHeroKillResponse ActFail;
	ActFail.BattleId = Battle.GetBattleId();
	ActFail.RequestSeq = ReqFail->RequestSeq;
	ActFail.ResponderSeat = 0;
	ActFail.Kind = EHeroKillRequestKind::SkillConfirm;
	ActFail.ChosenAction = TEXT("Activate");
	TestTrue(TEXT("确认发动并判定失败"), Battle.TrySubmitResponse(ActFail, Error));
	TestNull(TEXT("判定失败不得打开 SkillEffectTarget"), Battle.GetOpenRequest());
	TestEqual(TEXT("判定失败 OnSuccess 不计次"), Battle.GetSkillRegistry().Find(InstId)->UsedThisTurn, 0);

	// 3. 确认且判定成功：此时才打开 SkillEffectTarget，选座位 1 后给座位 1 摸 1 张牌。
	const int32 Seat1HandBefore = Battle.GetZones().GetHandCards(1).Num();
	TestTrue(TEXT("无预绑目标第三次触发"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnDeferredTargetTest"), false, -1, {}, Error));
	const FHeroKillDecisionRequest* ReqSucc = Battle.GetOpenRequest();
	TestNotNull(TEXT("打开第三次 SkillConfirm"), ReqSucc);
	if (ReqSucc == nullptr)
	{
		return false;
	}
	FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Success);
	FHeroKillResponse ActSucc;
	ActSucc.BattleId = Battle.GetBattleId();
	ActSucc.RequestSeq = ReqSucc->RequestSeq;
	ActSucc.ResponderSeat = 0;
	ActSucc.Kind = EHeroKillRequestKind::SkillConfirm;
	ActSucc.ChosenAction = TEXT("Activate");
	TestTrue(TEXT("确认发动并判定成功"), Battle.TrySubmitResponse(ActSucc, Error));

	const FHeroKillDecisionRequest* TargetReq = Battle.GetOpenRequest();
	TestNotNull(TEXT("判定成功后打开 SkillEffectTarget"), TargetReq);
	if (TargetReq == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("类型为 SkillEffectTarget"), TargetReq->Kind, EHeroKillRequestKind::SkillEffectTarget);
	TestEqual(TEXT("合法目标仅含对手座位 1"), TargetReq->AllowedTargetSeats.Num(), 1);
	if (TargetReq->AllowedTargetSeats.Num() == 1)
	{
		TestEqual(TEXT("候选座位为 1"), TargetReq->AllowedTargetSeats[0], 1);
	}
	FHeroKillResponse PickSeat1;
	PickSeat1.BattleId = Battle.GetBattleId();
	PickSeat1.RequestSeq = TargetReq->RequestSeq;
	PickSeat1.ResponderSeat = 0;
	PickSeat1.Kind = EHeroKillRequestKind::SkillEffectTarget;
	PickSeat1.ChosenAction = TEXT("SelectTarget");
	PickSeat1.ChosenTargetSeat = 1;
	TestTrue(TEXT("提交选中目标座位 1"), Battle.TrySubmitResponse(PickSeat1, Error));
	TestNull(TEXT("选目标完成后无挂起请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("座位 1 摸到 1 张牌"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 1);
	TestEqual(TEXT("OnSuccess 计次为 1"), Battle.GetSkillRegistry().Find(InstId)->UsedThisTurn, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R2ResponseFieldBoundaryTest,
	"HeroKill.S20.ResponseBoundary.StrictOpenFieldsGuard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R2ResponseFieldBoundaryTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R2TestInternal;

	// A. 仅选分支（已预绑自身目标，AllowedTargetSeats 为空，AllowedBranches = Draw/Heal）。
	FHeroKillSkillDefinition BranchOnlyDef;
	BranchOnlyDef.SkillId = TEXT("SKILL_S20_R2_BRANCH_ONLY");
	BranchOnlyDef.Name = TEXT("演武仅选分支技");
	BranchOnlyDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	BranchOnlyDef.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	BranchOnlyDef.ListenTiming = TEXT("OnBranchOnlyTest");
	BranchOnlyDef.bAskBeforeRoll = true;
	BranchOnlyDef.TargetRule = TEXT("Self");
	BranchOnlyDef.BaseProbBp = 10000;
	BranchOnlyDef.Effects.Add(MakeDraw(1, TEXT("Draw,Heal"), false));
	BranchOnlyDef.Effects.Add(MakeHeal(1));
	BranchOnlyDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));
	BranchOnlyDef.EffectHandlerIds.Add(TEXT("EFF_HEAL_HP"));

	// B. 仅选目标（AllowedTargetSeats = {1}，AllowedBranches 为空）。
	FHeroKillSkillDefinition TargetOnlyDef;
	TargetOnlyDef.SkillId = TEXT("SKILL_S20_R2_TARGET_ONLY");
	TargetOnlyDef.Name = TEXT("演武仅选目标技");
	TargetOnlyDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	TargetOnlyDef.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	TargetOnlyDef.ListenTiming = TEXT("OnTargetOnlyTest");
	TargetOnlyDef.bAskBeforeRoll = true;
	TargetOnlyDef.TargetRule = TEXT("Other");
	TargetOnlyDef.BaseProbBp = 10000;
	TargetOnlyDef.Effects.Add(MakeDraw(1, FString(), true));
	TargetOnlyDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(BranchOnlyDef.SkillId, BranchOnlyDef);
	Skills.Add(TargetOnlyDef.SkillId, TargetOnlyDef);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"),
		Battle.TryStart(MakeStrikeAndSkillRequest(2023ULL, 2023ULL, { BranchOnlyDef.SkillId, TargetOnlyDef.SkillId }, Skills), Error));

	// 测试 A：仅选分支时，携带 ChosenTargetSeat=1 必须被预检拒绝且不关闭请求；改为 -1 后成功摸牌。
	const int32 Seat0HandBefore = Battle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("触发仅选分支技"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnBranchOnlyTest"), true, 0, {}, Error));
	const FHeroKillDecisionRequest* ConfirmA = Battle.GetOpenRequest();
	TestNotNull(TEXT("打开确认 A"), ConfirmA);
	if (ConfirmA == nullptr)
	{
		return false;
	}
	// 先测 Decline 带费用牌被拒绝。
	{
		FHeroKillResponse BadDecline;
		BadDecline.BattleId = Battle.GetBattleId();
		BadDecline.RequestSeq = ConfirmA->RequestSeq;
		BadDecline.ResponderSeat = 0;
		BadDecline.Kind = EHeroKillRequestKind::SkillConfirm;
		BadDecline.ChosenAction = TEXT("Decline");
		BadDecline.CostEntityCardIds.Add(Battle.GetZones().GetHandCards(0)[0]);
		TestFalse(TEXT("放弃发动时禁止携带费用牌"), Battle.TrySubmitResponse(BadDecline, Error));
		TestNotNull(TEXT("预检拒绝后确认请求仍保持打开"), Battle.GetOpenRequest());
	}
	{
		FHeroKillResponse ActA;
		ActA.BattleId = Battle.GetBattleId();
		ActA.RequestSeq = ConfirmA->RequestSeq;
		ActA.ResponderSeat = 0;
		ActA.Kind = EHeroKillRequestKind::SkillConfirm;
		ActA.ChosenAction = TEXT("Activate");
		TestTrue(TEXT("确认发动仅选分支技"), Battle.TrySubmitResponse(ActA, Error));
	}
	const FHeroKillDecisionRequest* BranchReq = Battle.GetOpenRequest();
	TestNotNull(TEXT("打开仅选分支请求"), BranchReq);
	if (BranchReq == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("仅选分支时 AllowedTargetSeats 应为空"), BranchReq->AllowedTargetSeats.Num(), 0);
	{
		FHeroKillResponse BadBranchResp;
		BadBranchResp.BattleId = Battle.GetBattleId();
		BadBranchResp.RequestSeq = BranchReq->RequestSeq;
		BadBranchResp.ResponderSeat = 0;
		BadBranchResp.Kind = EHeroKillRequestKind::SkillEffectTarget;
		BadBranchResp.ChosenAction = TEXT("SelectTarget");
		BadBranchResp.ChosenTargetSeat = 1;
		BadBranchResp.ChosenBranch = TEXT("Draw");
		TestFalse(TEXT("仅选分支请求禁止通过 ChosenTargetSeat 改写已锁定目标"), Battle.TrySubmitResponse(BadBranchResp, Error));
		TestNotNull(TEXT("预检拒绝后分支请求仍保持打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("预检拒绝后手牌零变更"), Battle.GetZones().GetHandCards(0).Num(), Seat0HandBefore);
	}
	{
		FHeroKillResponse GoodBranchResp;
		GoodBranchResp.BattleId = Battle.GetBattleId();
		GoodBranchResp.RequestSeq = BranchReq->RequestSeq;
		GoodBranchResp.ResponderSeat = 0;
		GoodBranchResp.Kind = EHeroKillRequestKind::SkillEffectTarget;
		GoodBranchResp.ChosenAction = TEXT("SelectTarget");
		GoodBranchResp.ChosenTargetSeat = -1;
		GoodBranchResp.ChosenBranch = TEXT("Draw");
		TestTrue(TEXT("合法分支响应应成功"), Battle.TrySubmitResponse(GoodBranchResp, Error));
		TestEqual(TEXT("原锁定自身目标摸 1 张牌生效"), Battle.GetZones().GetHandCards(0).Num(), Seat0HandBefore + 1);
	}

	// 测试 B：仅选目标时，携带额外 ChosenBranch 必须被预检拒绝且不关闭请求；清空后成功。
	const int32 Seat1HandBefore = Battle.GetZones().GetHandCards(1).Num();
	TestTrue(TEXT("触发仅选目标技"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnTargetOnlyTest"), false, -1, {}, Error));
	const FHeroKillDecisionRequest* ConfirmB = Battle.GetOpenRequest();
	TestNotNull(TEXT("打开确认 B"), ConfirmB);
	if (ConfirmB == nullptr)
	{
		return false;
	}
	{
		FHeroKillResponse ActB;
		ActB.BattleId = Battle.GetBattleId();
		ActB.RequestSeq = ConfirmB->RequestSeq;
		ActB.ResponderSeat = 0;
		ActB.Kind = EHeroKillRequestKind::SkillConfirm;
		ActB.ChosenAction = TEXT("Activate");
		TestTrue(TEXT("确认发动仅选目标技"), Battle.TrySubmitResponse(ActB, Error));
	}
	const FHeroKillDecisionRequest* TargetReq = Battle.GetOpenRequest();
	TestNotNull(TEXT("打开仅选目标请求"), TargetReq);
	if (TargetReq == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("仅选目标时 AllowedBranches 应为空"), TargetReq->AllowedBranches.Num(), 0);
	{
		FHeroKillResponse BadTargetResp;
		BadTargetResp.BattleId = Battle.GetBattleId();
		BadTargetResp.RequestSeq = TargetReq->RequestSeq;
		BadTargetResp.ResponderSeat = 0;
		BadTargetResp.Kind = EHeroKillRequestKind::SkillEffectTarget;
		BadTargetResp.ChosenAction = TEXT("SelectTarget");
		BadTargetResp.ChosenTargetSeat = 1;
		BadTargetResp.ChosenBranch = TEXT("Heal");
		TestFalse(TEXT("仅选目标请求禁止传入额外分支"), Battle.TrySubmitResponse(BadTargetResp, Error));
		TestNotNull(TEXT("预检拒绝后选目标请求仍保持打开"), Battle.GetOpenRequest());
	}
	{
		FHeroKillResponse GoodTargetResp;
		GoodTargetResp.BattleId = Battle.GetBattleId();
		GoodTargetResp.RequestSeq = TargetReq->RequestSeq;
		GoodTargetResp.ResponderSeat = 0;
		GoodTargetResp.Kind = EHeroKillRequestKind::SkillEffectTarget;
		GoodTargetResp.ChosenAction = TEXT("SelectTarget");
		GoodTargetResp.ChosenTargetSeat = 1;
		TestTrue(TEXT("清空额外分支后选目标应成功"), Battle.TrySubmitResponse(GoodTargetResp, Error));
		TestEqual(TEXT("目标座位 1 摸 1 张牌生效"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R2MandatoryCostRejectedTest,
	"HeroKill.S20.MandatoryCost.RejectedBeforeEventAndBattleContinues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R2MandatoryCostRejectedTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R2TestInternal;

	// 在带费用强制技之前先登记一条尚不可执行的同事件监听者，验证整批受理前拒绝不会残留前序跳过日志与漏斗计数（S20-R3-02）。
	FHeroKillSkillDefinition PrecedingUnimplemented;
	PrecedingUnimplemented.SkillId = TEXT("SKILL_S20_R2_PRECEDING_UNIMPL");
	PrecedingUnimplemented.Name = TEXT("演武前序不可执行技");
	PrecedingUnimplemented.SourceCategory = EHeroKillSkillDefSource::Innate;
	PrecedingUnimplemented.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	PrecedingUnimplemented.ListenTiming = TEXT("OnMandatoryCostTest");
	PrecedingUnimplemented.TargetRule = TEXT("Self");
	PrecedingUnimplemented.BaseProbBp = 10000;
	FHeroKillEffectSpec UnimplSpec;
	UnimplSpec.HandlerId = TEXT("EFF_MODIFY_DAMAGE");
	UnimplSpec.Params.Add(TEXT("DamageDelta"), FHeroKillEffectParamValue::MakeInt(1));
	PrecedingUnimplemented.Effects.Add(UnimplSpec);
	PrecedingUnimplemented.EffectHandlerIds.Add(TEXT("EFF_MODIFY_DAMAGE"));

	FHeroKillSkillDefinition BadLockDef;
	BadLockDef.SkillId = TEXT("SKILL_S20_R2_MANDATORY_COST");
	BadLockDef.Name = TEXT("演武带费强制技");
	BadLockDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	BadLockDef.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	BadLockDef.ListenTiming = TEXT("OnMandatoryCostTest");
	BadLockDef.TargetRule = TEXT("Self");
	BadLockDef.Cost.DiscardCount = 1;
	BadLockDef.CostDiscardCount = 1;
	BadLockDef.BaseProbBp = 10000;
	BadLockDef.Effects.Add(MakeDraw(1));
	BadLockDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(PrecedingUnimplemented.SkillId, PrecedingUnimplemented);
	Skills.Add(BadLockDef.SkillId, BadLockDef);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"),
		Battle.TryStart(MakeStrikeAndSkillRequest(2024ULL, 2024ULL, { PrecedingUnimplemented.SkillId, BadLockDef.SkillId }, Skills), Error));
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlayPhase(Battle, Error));

	const TArray<int32> HandBefore = Battle.GetZones().GetHandCards(0);
	const uint64 InstId = FindInstId(Battle, 0, BadLockDef.SkillId);
	const int32 LogNumBefore = Battle.GetSkillExecutionLog().Num();

	FHeroKillFunnelKey UnimplFunnelKey;
	UnimplFunnelKey.SourceId = PrecedingUnimplemented.SkillId;
	UnimplFunnelKey.Level = 0;
	UnimplFunnelKey.JudgmentUnit = TEXT("PerCard");
	UnimplFunnelKey.FinalThreshold = 10000;

	// 正式受理前直接拒绝带选牌费用的强制技：不推帧、不扣费、不故障、不写执行日志与漏斗，后续顶层行动可正常继续。
	TestFalse(TEXT("带费用的强制技应在受理前明确拒绝"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnMandatoryCostTest"), true, 0, {}, Error));
	TestEqual(TEXT("拒绝后事件栈必须为空，不能遗留未收尾事件帧"), Battle.GetEventCount(), 0);
	TestNull(TEXT("拒绝后无挂起请求"), Battle.GetOpenRequest());
	TestFalse(TEXT("拒绝后不得误置内部故障"), Battle.IsInternalFaulted());
	TestEqual(TEXT("拒绝后手牌零损耗"), Battle.GetZones().GetHandCards(0), HandBefore);
	TestEqual(TEXT("拒绝后计次仍为 0"), Battle.GetSkillRegistry().Find(InstId)->UsedThisTurn, 0);
	TestEqual(TEXT("受理前拒绝后执行日志条数不变"), Battle.GetSkillExecutionLog().Num(), LogNumBefore);
	TestNull(TEXT("受理前拒绝后前序监听者漏斗计数保持为空"), Battle.GetSkillFunnel().Find(UnimplFunnelKey));
	TestTrue(TEXT("拒绝后后续顶层行动 TryEndPlay 可正常继续"), Battle.TryEndPlay(0, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20R2UnimplementedActiveEffectRejectedTest,
	"HeroKill.S20.UnimplementedEffect.ActiveConvertRejectedZeroLoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20R2UnimplementedActiveEffectRejectedTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20R2TestInternal;

	// Step 21 已落地 EFF_VIRTUAL_CARD_CONVERT；此处改用 Step 22 才落地的 EFF_FOLLOWUP_STRIKE 验证未实现主动效果仍零损耗拒绝。
	FHeroKillSkillDefinition ConvertDef;
	ConvertDef.SkillId = TEXT("SKILL_DEMO_UNIMPL_ACTIVE");
	ConvertDef.Name = TEXT("演武未实现主动技");
	ConvertDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	ConvertDef.TriggerMode = EHeroKillSkillTriggerMode::Active;
	ConvertDef.TargetRule = TEXT("Other");
	ConvertDef.Cost.CardCount = 1;
	ConvertDef.Cost.bHasRequiredColor = true;
	ConvertDef.Cost.RequiredColor = EHeroKillCardColor::Red;
	ConvertDef.CostCardCount = 1;
	ConvertDef.BaseProbBp = 10000;
	FHeroKillEffectSpec ConvertSpec;
	ConvertSpec.HandlerId = TEXT("EFF_FOLLOWUP_STRIKE");
	ConvertSpec.Params.Add(TEXT("FollowupCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DEMO_STRIKE")));
	ConvertDef.Effects.Add(ConvertSpec);
	ConvertDef.EffectHandlerIds.Add(TEXT("EFF_FOLLOWUP_STRIKE"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(ConvertDef.SkillId, ConvertDef);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"),
		Battle.TryStart(MakeStrikeAndSkillRequest(2025ULL, 2025ULL, { ConvertDef.SkillId }, Skills), Error));
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlayPhase(Battle, Error));

	// 找一张红牌作为费用牌。
	int32 RedCardId = 0;
	for (const int32 CardId : Battle.GetZones().GetHandCards(0))
	{
		const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(CardId);
		if (Card != nullptr && FHeroKillCardAttributeRules::DeriveColorFromSuit(Card->Suit) == EHeroKillCardColor::Red)
		{
			RedCardId = CardId;
			break;
		}
	}
	TestTrue(TEXT("座位 0 手牌含红色牌"), RedCardId > 0);

	const TArray<int32> HandBefore = Battle.GetZones().GetHandCards(0);
	const TArray<int32> DiscardBefore = Battle.GetZones().GetDiscardPile();
	const uint64 InstId = FindInstId(Battle, 0, ConvertDef.SkillId);

	// 扣费前明确拒绝本阶段尚不可执行的效果处理器，手牌、计次、判定与执行日志均零消费。
	TestFalse(TEXT("尚不可执行的主动转化技应在设置意图时即拒绝"),
		Battle.TrySetActiveSkillIntent(0, InstId, { RedCardId }, 1, Error));
	TestFalse(TEXT("意图未被激活"), Battle.GetActiveSkillIntent().bActive);
	TestEqual(TEXT("手牌未被扣费"), Battle.GetZones().GetHandCards(0), HandBefore);
	TestEqual(TEXT("弃牌堆零变更"), Battle.GetZones().GetDiscardPile(), DiscardBefore);
	TestEqual(TEXT("本回合已用次数为 0"), Battle.GetSkillRegistry().Find(InstId)->UsedThisTurn, 0);
	TestEqual(TEXT("整局已用次数为 0"), Battle.GetSkillRegistry().Find(InstId)->UsedThisMatch, 0);
	TestEqual(TEXT("自然判定次数为 0"), Battle.GetSkillRollStats().Attempts, 0);
	TestEqual(TEXT("不得写入已生效执行日志"), Battle.GetSkillExecutionLog().Num(), 0);
	return true;
}
