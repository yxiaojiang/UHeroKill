// 版权与工程归属：HeroKill
// 职责：验收 Step 20 主动技能取消零损耗与提交扣费、被动强制锁定技自动结算、被动可选概率技先确认与放弃零损耗、按发动/按成功计次差异，以及每回合/整局限次重置。
// 依赖：HeroKillBattle、HeroKillSkillExecutor、HeroKillBattleTestAccessor 与 AutomationTest。
// 生命周期边界：仅存在于 Editor 测试模块，每个用例使用独立对局实例，零 UObject 分配。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Skills/HeroKillSkillExecutor.h"

namespace HeroKillS20TestInternal
{
	/** 构造最小测试卡牌表与固定顺序牌表，便于精确核对牌区守恒与扣费/摸牌。 */
	FHeroKillBattleStartRequest MakeBaseRequest(
		uint64 BattleId,
		uint64 Seed,
		const TArray<FString>& Seat0InnateSkills,
		const TMap<FString, FHeroKillSkillDefinition>& SkillsById)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = BattleId;
		Req.BattleSeed = Seed;
		Req.RuleSetId = TEXT("RULE_S20_TEST");
		Req.ContentVersion = TEXT("0.20.0-test");
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;
		Req.MaxRounds = 50;
		Req.EventStackBudget = 128;

		FHeroKillCardDefinition BasicCard;
		BasicCard.CardId = TEXT("CARD_S20_BASIC");
		BasicCard.Name = TEXT("演武基础牌");
		BasicCard.Category = EHeroKillCardCategory::Basic;
		BasicCard.Timing = TEXT("PlayPhase");
		BasicCard.bEnabled = true;
		Req.CardsById.Add(BasicCard.CardId, BasicCard);

		Req.Deck.DeckId = TEXT("DECK_S20_TEST");
		Req.Deck.Name = TEXT("演武 S20 测试牌表");
		Req.Deck.Version = TEXT("0.20.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		Req.Deck.ExpectedTotalCount = 24;

		// 交替放红桃与黑桃共 24 张，便于覆盖颜色门槛与多回合摸牌。
		for (int32 Idx = 0; Idx < 24; ++Idx)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = BasicCard.CardId;
			Entry.Suit = (Idx % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical((Idx % 13) + 1, Entry.Rank);
			Entry.Count = 1;
			Req.Deck.Entries.Add(Entry);
		}

		Req.SkillsById = SkillsById;

		Req.Seat0Hero.HeroId = TEXT("HERO_S20_0");
		Req.Seat0Hero.Name = TEXT("演武甲");
		Req.Seat0Hero.Faction = TEXT("Demo");
		Req.Seat0Hero.MaxHp = 4;
		Req.Seat0Hero.InitialHp = 3;
		Req.Seat0Hero.InnateSkillIds = Seat0InnateSkills;

		Req.Seat1Hero.HeroId = TEXT("HERO_S20_1");
		Req.Seat1Hero.Name = TEXT("演武乙");
		Req.Seat1Hero.Faction = TEXT("Demo");
		Req.Seat1Hero.MaxHp = 4;
		Req.Seat1Hero.InitialHp = 3;

		return Req;
	}

	/** 将对局从起始阶段推进到当前行动方的出牌阶段。 */
	bool AdvanceToPlayPhase(FHeroKillBattle& Battle, FString& OutError)
	{
		return Battle.TryAdvancePhase(OutError) // Start -> Judgment
			&& Battle.TryAdvancePhase(OutError) // Judgment -> Draw
			&& Battle.TryAdvancePhase(OutError); // Draw -> Play
	}

	/** 结束当前行动方回合，进入下一座位起始阶段（若弃牌超限则自动弃掉超出部分）。 */
	bool CompleteTurnToNextSeat(FHeroKillBattle& Battle, FString& OutError)
	{
		if (Battle.GetPhase() == EHeroKillTurnPhase::Start)
		{
			if (!AdvanceToPlayPhase(Battle, OutError))
			{
				return false;
			}
		}
		if (Battle.GetPhase() == EHeroKillTurnPhase::Play)
		{
			if (!Battle.TryEndPlay(Battle.GetActiveSeat(), OutError))
			{
				return false;
			}
		}
		if (Battle.GetPhase() == EHeroKillTurnPhase::Discard)
		{
			const int32 Seat = Battle.GetActiveSeat();
			const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
			const TArray<int32>& Hand = Battle.GetZones().GetHandCards(Seat);
			const int32 Limit = (Player != nullptr) ? FMath::Max(0, Player->CurrentHp) : 0;
			if (Hand.Num() > Limit)
			{
				TArray<int32> ToDiscard;
				const int32 Excess = Hand.Num() - Limit;
				for (int32 i = 0; i < Excess; ++i)
				{
					ToDiscard.Add(Hand[i]);
				}
				if (!Battle.TryDiscardForTurn(Seat, ToDiscard, OutError))
				{
					return false;
				}
			}
			else if (!Battle.TryAdvancePhase(OutError))
			{
				return false;
			}
		}
		if (Battle.GetPhase() == EHeroKillTurnPhase::End)
		{
			return Battle.TryAdvancePhase(OutError);
		}
		return true;
	}

	/** 按技能定义 ID 在对局注册表中查找座位 0 的实例号。 */
	uint64 FindSeatInstanceId(const FHeroKillBattle& Battle, int32 Seat, const FString& DefId)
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

	/** 构造一条摸牌效果定义。 */
	FHeroKillEffectSpec MakeDrawEffect(int32 DrawCount, const FString& ChoiceBranches = FString(), bool bRequireTargetChoice = false)
	{
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = TEXT("EFF_DRAW_CARDS");
		Spec.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(DrawCount));
		if (!ChoiceBranches.IsEmpty())
		{
			Spec.Params.Add(TEXT("ChoiceBranches"), FHeroKillEffectParamValue::MakeString(ChoiceBranches));
		}
		if (bRequireTargetChoice)
		{
			Spec.Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
		}
		return Spec;
	}

	/** 构造一条回复体力效果定义。 */
	FHeroKillEffectSpec MakeHealEffect(int32 HealAmount)
	{
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = TEXT("EFF_HEAL_HP");
		Spec.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(HealAmount));
		return Spec;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20ActiveSkillCancelAndCommitTest,
	"HeroKill.S20.ActiveSkill.CancelZeroCostAndCommitConsumes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20ActiveSkillCancelAndCommitTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20TestInternal;

	FHeroKillSkillDefinition ActiveDef;
	ActiveDef.SkillId = TEXT("SKILL_S20_ACTIVE_DRAW");
	ActiveDef.Name = TEXT("演武主动蓄势");
	ActiveDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	ActiveDef.TriggerMode = EHeroKillSkillTriggerMode::Active;
	ActiveDef.TargetRule = TEXT("Self");
	ActiveDef.Cost.DiscardCount = 1;
	ActiveDef.CostDiscardCount = 1;
	ActiveDef.BaseProbBp = 10000;
	ActiveDef.LimitPerTurn = 1;
	ActiveDef.LimitPerMatch = 0;
	ActiveDef.CountPolicy = EHeroKillSkillCountPolicy::OnActivate;
	ActiveDef.ResetTiming = EHeroKillSkillResetTiming::Turn;
	ActiveDef.Effects.Add(MakeDrawEffect(2));
	ActiveDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(ActiveDef.SkillId, ActiveDef);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"), Battle.TryStart(MakeBaseRequest(2001ULL, 2001ULL, { ActiveDef.SkillId }, Skills), Error));

	const uint64 InstId = FindSeatInstanceId(Battle, 0, ActiveDef.SkillId);
	TestTrue(TEXT("开局应自动注册自带主动技"), InstId > 0ULL);

	// 起始阶段拒绝设置主动技能意图。
	TestFalse(TEXT("非出牌阶段应拒绝主动技能意图"),
		Battle.TrySetActiveSkillIntent(0, InstId, { Battle.GetZones().GetHandCards(0)[0] }, 0, Error));

	TestTrue(TEXT("推进到出牌阶段"), AdvanceToPlayPhase(Battle, Error));

	const TArray<int32> HandBefore = Battle.GetZones().GetHandCards(0);
	const TArray<int32> DiscardBefore = Battle.GetZones().GetDiscardPile();
	const uint64 SkillDrawsBefore = Battle.GetRng().GetSkillStream().GetRawDrawsConsumed();
	const int32 CostCard = HandBefore[0];

	// 1. 设置主动技能意图后取消：必须零扣费、零计次、零抽数。
	TestTrue(TEXT("设置主动技能意图应成功"), Battle.TrySetActiveSkillIntent(0, InstId, { CostCard }, 0, Error));
	TestTrue(TEXT("意图应处于激活态"), Battle.GetActiveSkillIntent().bActive);
	TestEqual(TEXT("设置意图期间手牌不得变化"), Battle.GetZones().GetHandCards(0), HandBefore);
	TestEqual(TEXT("设置意图期间弃牌堆不得变化"), Battle.GetZones().GetDiscardPile(), DiscardBefore);

	TestTrue(TEXT("取消主动技能意图应成功"), Battle.TryCancelActiveSkillIntent(0, Error));
	TestFalse(TEXT("取消后意图应清空"), Battle.GetActiveSkillIntent().bActive);
	TestEqual(TEXT("取消后手牌必须零损耗"), Battle.GetZones().GetHandCards(0), HandBefore);
	TestEqual(TEXT("取消后弃牌堆必须零变更"), Battle.GetZones().GetDiscardPile(), DiscardBefore);
	TestEqual(TEXT("取消后技能随机流必须零推进"), Battle.GetRng().GetSkillStream().GetRawDrawsConsumed(), SkillDrawsBefore);
	const FHeroKillSkillInstance* InstAfterCancel = Battle.GetSkillRegistry().Find(InstId);
	TestNotNull(TEXT("实例仍存在"), InstAfterCancel);
	if (InstAfterCancel != nullptr)
	{
		TestEqual(TEXT("取消后本回合已用次数仍为 0"), InstAfterCancel->UsedThisTurn, 0);
		TestEqual(TEXT("取消后整局已用次数仍为 0"), InstAfterCancel->UsedThisMatch, 0);
	}

	// 2. 重新设置并正式提交：扣 1 张费用牌、摸 2 张牌、计次 +1。
	TestTrue(TEXT("重新设置主动技能意图"), Battle.TrySetActiveSkillIntent(0, InstId, { CostCard }, 0, Error));
	TestTrue(TEXT("正式提交主动技能应成功"), Battle.TryCommitActiveSkillIntent(0, Error));
	TestFalse(TEXT("提交后意图应清空"), Battle.GetActiveSkillIntent().bActive);
	TestTrue(TEXT("费用牌应进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(CostCard));
	TestEqual(TEXT("扣 1 摸 2 后手牌净增 1 张"), Battle.GetZones().GetHandCards(0).Num(), HandBefore.Num() + 1);

	const FHeroKillSkillInstance* InstAfterCommit = Battle.GetSkillRegistry().Find(InstId);
	TestNotNull(TEXT("提交后实例存在"), InstAfterCommit);
	if (InstAfterCommit != nullptr)
	{
		TestEqual(TEXT("提交后本回合已用次数为 1"), InstAfterCommit->UsedThisTurn, 1);
		TestEqual(TEXT("提交后整局已用次数为 1"), InstAfterCommit->UsedThisMatch, 1);
	}
	TestEqual(TEXT("执行日志应记录 1 条"), Battle.GetSkillExecutionLog().Num(), 1);
	if (Battle.GetSkillExecutionLog().Num() == 1)
	{
		const FHeroKillSkillExecutionRecord& Rec = Battle.GetSkillExecutionLog()[0];
		TestTrue(TEXT("日志应标记已确认"), Rec.bConfirmed);
		TestTrue(TEXT("日志应标记效果已生效"), Rec.bEffectApplied);
		TestEqual(TEXT("派发效果前本回合计次已落账"), Rec.UsedThisTurnBeforeEffect, 1);
	}

	// 3. 同回合再次发动应被每回合上限拦截。
	TestFalse(TEXT("同回合超出 LimitPerTurn 应被拒绝"),
		Battle.TrySetActiveSkillIntent(0, InstId, { Battle.GetZones().GetHandCards(0)[0] }, 0, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20MandatoryTriggerAutoTest,
	"HeroKill.S20.MandatoryTrigger.AutoExecutesWithoutPromptOnlyOnListenTiming",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20MandatoryTriggerAutoTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20TestInternal;

	FHeroKillSkillDefinition LockDef;
	LockDef.SkillId = TEXT("SKILL_S20_MANDATORY_LOCK");
	LockDef.Name = TEXT("演武锁定补牌");
	LockDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	LockDef.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	LockDef.ListenTiming = TEXT("AfterDealDamage");
	LockDef.TargetRule = TEXT("Self");
	LockDef.BaseProbBp = 10000;
	LockDef.LimitPerTurn = 0;
	LockDef.CountPolicy = EHeroKillSkillCountPolicy::OnActivate;
	LockDef.Effects.Add(MakeDrawEffect(1));
	LockDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(LockDef.SkillId, LockDef);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"), Battle.TryStart(MakeBaseRequest(2002ULL, 2002ULL, { LockDef.SkillId }, Skills), Error));
	const uint64 InstId = FindSeatInstanceId(Battle, 0, LockDef.SkillId);
	const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();

	// 1. 派发非监听时点：绝对不得误触发。
	TestTrue(TEXT("派发无关时点应正常返回"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("BeforeDraw"), true, 0, {}, Error));
	TestEqual(TEXT("非监听时点不得产生执行记录"), Battle.GetSkillExecutionLog().Num(), 0);
	TestEqual(TEXT("非监听时点手牌数不变"), Battle.GetZones().GetHandCards(0).Num(), HandBefore);
	TestNull(TEXT("非监听时点不得弹出请求"), Battle.GetOpenRequest());

	// 2. 派发监听时点：强制锁定技自动生效，绝不弹确认提示。
	TestTrue(TEXT("派发监听时点应自动完成"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("AfterDealDamage"), true, 0, {}, Error));
	TestNull(TEXT("强制锁定技绝不挂起确认请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("强制锁定技应自动摸 1 张牌"), Battle.GetZones().GetHandCards(0).Num(), HandBefore + 1);
	TestEqual(TEXT("执行日志应记录 1 条"), Battle.GetSkillExecutionLog().Num(), 1);
	if (Battle.GetSkillExecutionLog().Num() == 1)
	{
		const FHeroKillSkillExecutionRecord& Rec = Battle.GetSkillExecutionLog()[0];
		TestTrue(TEXT("应自动确认"), Rec.bConfirmed);
		TestFalse(TEXT("不应标记放弃"), Rec.bDeclined);
		TestTrue(TEXT("效果应生效"), Rec.bEffectApplied);
		TestFalse(TEXT("阈值 10000 不消费技能随机流"), Rec.bConsumedSkillStream);
	}
	const FHeroKillSkillInstance* Inst = Battle.GetSkillRegistry().Find(InstId);
	TestNotNull(TEXT("锁定技实例存在"), Inst);
	if (Inst != nullptr)
	{
		TestEqual(TEXT("锁定技本回合已用次数为 1"), Inst->UsedThisTurn, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20OptionalProbDeclineAndConfirmTest,
	"HeroKill.S20.OptionalProbSkill.DeclineZeroLossAndConfirmFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20OptionalProbDeclineAndConfirmTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20TestInternal;

	FHeroKillSkillDefinition OptDef;
	OptDef.SkillId = TEXT("SKILL_S20_OPT_PROB");
	OptDef.Name = TEXT("演武可选概率技");
	OptDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	OptDef.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	OptDef.ListenTiming = TEXT("AfterDealDamage");
	OptDef.bAskBeforeRoll = true;
	OptDef.TargetRule = TEXT("Self");
	OptDef.Cost.DiscardCount = 1;
	OptDef.CostDiscardCount = 1;
	OptDef.BaseProbBp = 3500;
	OptDef.LimitPerTurn = 3;
	OptDef.CountPolicy = EHeroKillSkillCountPolicy::OnActivate;
	OptDef.Effects.Add(MakeDrawEffect(1, TEXT("Draw,Heal"), false));
	OptDef.Effects.Add(MakeHealEffect(1));
	OptDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));
	OptDef.EffectHandlerIds.Add(TEXT("EFF_HEAL_HP"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(OptDef.SkillId, OptDef);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"), Battle.TryStart(MakeBaseRequest(2003ULL, 2003ULL, { OptDef.SkillId }, Skills), Error));
	const uint64 InstId = FindSeatInstanceId(Battle, 0, OptDef.SkillId);

	FHeroKillFunnelKey Key3500;
	Key3500.SourceId = OptDef.SkillId;
	Key3500.Level = 0;
	Key3500.JudgmentUnit = TEXT("PerCard");
	Key3500.FinalThreshold = 3500;

	const TArray<int32> HandBefore = Battle.GetZones().GetHandCards(0);
	const uint64 SkillDrawsBefore = Battle.GetRng().GetSkillStream().GetRawDrawsConsumed();

	// 1. 触发可选概率技：第一步必须先发出 SkillConfirm，此时零抽数、零扣费、零计次。
	TestTrue(TEXT("触发可选概率技应挂起确认请求"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("AfterDealDamage"), true, 0, {}, Error));
	const FHeroKillDecisionRequest* Req1 = Battle.GetOpenRequest();
	TestNotNull(TEXT("必须弹出 SkillConfirm 请求"), Req1);
	if (Req1 == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("请求类型必须为 SkillConfirm"), Req1->Kind, EHeroKillRequestKind::SkillConfirm);
	TestEqual(TEXT("响应座位为持有者 0"), Req1->ResponderSeat, 0);
	TestEqual(TEXT("询问阶段不得提前抽技能随机流"), Battle.GetRng().GetSkillStream().GetRawDrawsConsumed(), SkillDrawsBefore);

	// 2. 玩家选择放弃：不扣费、不计次、不抽数、不进有效自然判定分母。
	FHeroKillResponse DeclineResp;
	DeclineResp.BattleId = Battle.GetBattleId();
	DeclineResp.RequestSeq = Req1->RequestSeq;
	DeclineResp.ResponderSeat = 0;
	DeclineResp.Kind = EHeroKillRequestKind::SkillConfirm;
	DeclineResp.ChosenAction = TEXT("Decline");
	TestTrue(TEXT("提交放弃响应应成功"), Battle.TrySubmitResponse(DeclineResp, Error));
	TestNull(TEXT("放弃后请求应关闭"), Battle.GetOpenRequest());
	TestEqual(TEXT("放弃后手牌不变"), Battle.GetZones().GetHandCards(0), HandBefore);
	TestEqual(TEXT("放弃后技能随机流零推进"), Battle.GetRng().GetSkillStream().GetRawDrawsConsumed(), SkillDrawsBefore);
	TestEqual(TEXT("放弃后自然判定分母必须为 0"), Battle.GetSkillRollStats().Attempts, 0);
	TestEqual(TEXT("放弃后自然触发率应为无有效判定"), Battle.GetSkillFunnel().FormatNaturalRate(Key3500), TEXT("无有效判定"));
	const FHeroKillFunnelCounts* FunnelAfterDecline = Battle.GetSkillFunnel().Find(Key3500);
	TestNotNull(TEXT("漏斗应有记录"), FunnelAfterDecline);
	if (FunnelAfterDecline != nullptr)
	{
		TestEqual(TEXT("漏斗放弃次数为 1"), FunnelAfterDecline->PlayerDeclines, int64(1));
		TestEqual(TEXT("漏斗有效自然判定数为 0"), FunnelAfterDecline->NaturalJudgments, int64(0));
	}
	const FHeroKillSkillInstance* InstAfterDecline = Battle.GetSkillRegistry().Find(InstId);
	if (InstAfterDecline != nullptr)
	{
		TestEqual(TEXT("放弃后本回合已用次数仍为 0"), InstAfterDecline->UsedThisTurn, 0);
	}

	// 3. 再次触发并确认发动（传入 +6500 固定修正，先验非自然测试；再测中间自然概率 5000）：
	// 先测自然中间阈值：在确认时锁定 +1500 固定修正 => FinalThreshold = 5000（中间自然概率，必然消费技能流）。
	FHeroKillProbModifier Plus1500;
	Plus1500.StableSourceKey = TEXT("MOD_S20");
	Plus1500.ModifierId = TEXT("ADD_1500");
	Plus1500.Op = 0;
	Plus1500.Amount = 1500;

	// 找一个在 5000 阈值下自然判定必然成功的固定流位置前，先验证确认提交非法费用牌被预检零变更拒绝。
	TestTrue(TEXT("再次触发可选概率技"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("AfterDealDamage"), true, 0, { Plus1500 }, Error));
	const FHeroKillDecisionRequest* Req2 = Battle.GetOpenRequest();
	TestNotNull(TEXT("第二次触发应打开 SkillConfirm"), Req2);
	if (Req2 == nullptr)
	{
		return false;
	}

	// 预检拒绝：零费用牌提交给需要弃 1 张牌的技能，必须零变更拒绝且保持请求打开。
	FHeroKillResponse BadCostResp;
	BadCostResp.BattleId = Battle.GetBattleId();
	BadCostResp.RequestSeq = Req2->RequestSeq;
	BadCostResp.ResponderSeat = 0;
	BadCostResp.Kind = EHeroKillRequestKind::SkillConfirm;
	BadCostResp.ChosenAction = TEXT("Activate");
	TestFalse(TEXT("缺少费用牌应在预检阶段拒绝"), Battle.TrySubmitResponse(BadCostResp, Error));
	TestNotNull(TEXT("预检拒绝后请求仍保持打开"), Battle.GetOpenRequest());
	TestEqual(TEXT("预检拒绝后手牌零变更"), Battle.GetZones().GetHandCards(0), HandBefore);

	// 正常提交费用牌并确认发动（自然判定 FinalThreshold = 5000）。
	FHeroKillResponse ConfirmResp = BadCostResp;
	ConfirmResp.CostEntityCardIds.Add(HandBefore[0]);
	TestTrue(TEXT("确认发动应成功"), Battle.TrySubmitResponse(ConfirmResp, Error));
	TestTrue(TEXT("费用牌已支付进弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(HandBefore[0]));
	TestTrue(TEXT("中间自然阈值必须真实推进技能随机流"),
		Battle.GetRng().GetSkillStream().GetRawDrawsConsumed() > SkillDrawsBefore);
	TestEqual(TEXT("自然判定分母应恰好为 1（不含之前的放弃）"), Battle.GetSkillRollStats().Attempts, 1);

	const FHeroKillSkillInstance* InstAfterConfirm = Battle.GetSkillRegistry().Find(InstId);
	TestNotNull(TEXT("确认后实例存在"), InstAfterConfirm);
	if (InstAfterConfirm != nullptr)
	{
		TestEqual(TEXT("按发动计次在确认后立即为 1（早于后续分支选择）"), InstAfterConfirm->UsedThisTurn, 1);
	}

	// 若本次自然判定成功，应挂起 SkillEffectTarget 请求分支选择；选择 Heal 分支后体力 +1。
	if (const FHeroKillDecisionRequest* ChoiceReq = Battle.GetOpenRequest())
	{
		TestEqual(TEXT("判定成功后才请求效果分支选择"), ChoiceReq->Kind, EHeroKillRequestKind::SkillEffectTarget);
		TestTrue(TEXT("允许分支包含 Heal"), ChoiceReq->AllowedBranches.Contains(TEXT("Heal")));
		const int32 HpBefore = Battle.FindPlayer(0)->CurrentHp;
		FHeroKillResponse BranchResp;
		BranchResp.BattleId = Battle.GetBattleId();
		BranchResp.RequestSeq = ChoiceReq->RequestSeq;
		BranchResp.ResponderSeat = 0;
		BranchResp.Kind = EHeroKillRequestKind::SkillEffectTarget;
		BranchResp.ChosenAction = TEXT("SelectTarget");
		BranchResp.ChosenTargetSeat = -1;
		BranchResp.ChosenBranch = TEXT("Heal");
		TestTrue(TEXT("提交分支选择应成功"), Battle.TrySubmitResponse(BranchResp, Error));
		TestEqual(TEXT("选择 Heal 分支后体力应回复 1 点"), Battle.FindPlayer(0)->CurrentHp, HpBefore + 1);
	}

	// 4. 补测判定成功后目标中途失效：不撤销已完成判定、费用与计次，漏斗记为 TargetLost。
	{
		FHeroKillSkillDefinition TargetChoiceDef;
		TargetChoiceDef.SkillId = TEXT("SKILL_S20_POST_ROLL_CHOICE");
		TargetChoiceDef.Name = TEXT("演武后选目标技");
		TargetChoiceDef.SourceCategory = EHeroKillSkillDefSource::Innate;
		TargetChoiceDef.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
		TargetChoiceDef.ListenTiming = TEXT("OnPostRollTest");
		TargetChoiceDef.bAskBeforeRoll = true;
		TargetChoiceDef.TargetRule = TEXT("Other");
		TargetChoiceDef.BaseProbBp = 10000;
		TargetChoiceDef.LimitPerTurn = 1;
		TargetChoiceDef.CountPolicy = EHeroKillSkillCountPolicy::OnSuccess;
		TargetChoiceDef.Effects.Add(MakeDrawEffect(1, FString(), true));
		TargetChoiceDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

		TMap<FString, FHeroKillSkillDefinition> Skills2;
		Skills2.Add(TargetChoiceDef.SkillId, TargetChoiceDef);

		FHeroKillBattle Battle2;
		TestTrue(TEXT("目标失效子局开局应成功"),
			Battle2.TryStart(MakeBaseRequest(2004ULL, 2004ULL, { TargetChoiceDef.SkillId }, Skills2), Error));
		const uint64 Inst2 = FindSeatInstanceId(Battle2, 0, TargetChoiceDef.SkillId);

		TestTrue(TEXT("触发后选目标技"),
			FHeroKillSkillExecutor::TryTriggerTiming(Battle2, TEXT("OnPostRollTest"), true, 1, {}, Error));
		const FHeroKillDecisionRequest* ConfirmReq = Battle2.GetOpenRequest();
		TestNotNull(TEXT("应先弹出确认请求"), ConfirmReq);
		if (ConfirmReq != nullptr)
		{
			FHeroKillResponse ActResp;
			ActResp.BattleId = Battle2.GetBattleId();
			ActResp.RequestSeq = ConfirmReq->RequestSeq;
			ActResp.ResponderSeat = 0;
			ActResp.Kind = EHeroKillRequestKind::SkillConfirm;
			ActResp.ChosenAction = TEXT("Activate");
			TestTrue(TEXT("确认发动进入判定成功并挂起选目标"), Battle2.TrySubmitResponse(ActResp, Error));
		}

		const FHeroKillDecisionRequest* TargetReq = Battle2.GetOpenRequest();
		TestNotNull(TEXT("判定成功后应挂起 SkillEffectTarget"), TargetReq);
		if (TargetReq != nullptr)
		{
			TestEqual(TEXT("挂起类型应为 SkillEffectTarget"), TargetReq->Kind, EHeroKillRequestKind::SkillEffectTarget);
			// 此时尚未提交目标选择，但按成功计次必须已经落账！
			const FHeroKillSkillInstance* InstBeforeTarget = Battle2.GetSkillRegistry().Find(Inst2);
			TestNotNull(TEXT("实例存在"), InstBeforeTarget);
			if (InstBeforeTarget != nullptr)
			{
				TestEqual(TEXT("按成功计次必须在请求目标前已落账"), InstBeforeTarget->UsedThisTurn, 1);
			}

			// 模拟目标座位 1 在判定成功后中途阵亡。
			FHeroKillPlayerState* TargetPlayer = FHeroKillBattleTestAccessor::FindPlayerMutable(Battle2, 1);
			if (TargetPlayer != nullptr)
			{
				TargetPlayer->bAlive = false;
				TargetPlayer->CurrentHp = 0;
			}

			FHeroKillResponse TargetResp;
			TargetResp.BattleId = Battle2.GetBattleId();
			TargetResp.RequestSeq = TargetReq->RequestSeq;
			TargetResp.ResponderSeat = 0;
			TargetResp.Kind = EHeroKillRequestKind::SkillEffectTarget;
			TargetResp.ChosenAction = TEXT("SelectTarget");
			TargetResp.ChosenTargetSeat = 1;
			TestTrue(TEXT("提交已失效目标应安全收尾不卡死"), Battle2.TrySubmitResponse(TargetResp, Error));
			TestNull(TEXT("收尾后无挂起请求"), Battle2.GetOpenRequest());
			TestEqual(TEXT("目标失效不撤销已完成判定"), Battle2.GetSkillRollStats().Successes, 1);
			TestEqual(TEXT("目标失效不撤销已落账计次"), Battle2.GetSkillRegistry().Find(Inst2)->UsedThisTurn, 1);
			TestEqual(TEXT("执行日志记录 1 条"), Battle2.GetSkillExecutionLog().Num(), 1);
			if (Battle2.GetSkillExecutionLog().Num() == 1)
			{
				TestTrue(TEXT("日志应标记目标中途失效"), Battle2.GetSkillExecutionLog()[0].bTargetLostAfterRoll);
				TestFalse(TEXT("目标失效时效果未生效"), Battle2.GetSkillExecutionLog()[0].bEffectApplied);
			}
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20CountPolicyDiffTest,
	"HeroKill.S20.CountPolicy.OnActivateVsOnSuccessDiff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20CountPolicyDiffTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20TestInternal;

	FHeroKillSkillDefinition OnActDef;
	OnActDef.SkillId = TEXT("SKILL_S20_COUNT_ON_ACTIVATE");
	OnActDef.Name = TEXT("演武按发动计次");
	OnActDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	OnActDef.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	OnActDef.ListenTiming = TEXT("OnCountPolicyTest");
	OnActDef.bAskBeforeRoll = true;
	OnActDef.TargetRule = TEXT("Self");
	OnActDef.BaseProbBp = 3500;
	OnActDef.LimitPerTurn = 1;
	OnActDef.Priority = 10;
	OnActDef.CountPolicy = EHeroKillSkillCountPolicy::OnActivate;
	OnActDef.Effects.Add(MakeDrawEffect(1));
	OnActDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	FHeroKillSkillDefinition OnSuccDef;
	OnSuccDef.SkillId = TEXT("SKILL_S20_COUNT_ON_SUCCESS");
	OnSuccDef.Name = TEXT("演武按成功计次");
	OnSuccDef.SourceCategory = EHeroKillSkillDefSource::Innate;
	OnSuccDef.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	OnSuccDef.ListenTiming = TEXT("OnCountPolicyTest");
	OnSuccDef.bAskBeforeRoll = true;
	OnSuccDef.TargetRule = TEXT("Self");
	OnSuccDef.BaseProbBp = 3500;
	OnSuccDef.LimitPerTurn = 1;
	OnSuccDef.Priority = 5;
	OnSuccDef.CountPolicy = EHeroKillSkillCountPolicy::OnSuccess;
	OnSuccDef.Effects.Add(MakeDrawEffect(1));
	OnSuccDef.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(OnActDef.SkillId, OnActDef);
	Skills.Add(OnSuccDef.SkillId, OnSuccDef);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"),
		Battle.TryStart(MakeBaseRequest(2005ULL, 2005ULL, { OnActDef.SkillId, OnSuccDef.SkillId }, Skills), Error));
	const uint64 ActInstId = FindSeatInstanceId(Battle, 0, OnActDef.SkillId);
	const uint64 SuccInstId = FindSeatInstanceId(Battle, 0, OnSuccDef.SkillId);

	// 第 1 次触发：两者都确认发动，但判定均失败（用测试态强制 Fail 精确验证失败路径计次差异，同时确认不进自然分母）。
	TestTrue(TEXT("触发计次对比时点"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnCountPolicyTest"), true, 0, {}, Error));

	// 先处理高优先级 OnActivate 技能：强制失败 -> 仍须计次 +1。
	const FHeroKillDecisionRequest* ReqAct = Battle.GetOpenRequest();
	TestNotNull(TEXT("先弹出 OnActivate 确认"), ReqAct);
	if (ReqAct == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("先弹出的是按发动计次技能"), ReqAct->SkillDefId, OnActDef.SkillId);
	FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Fail);
	{
		FHeroKillResponse Resp;
		Resp.BattleId = Battle.GetBattleId();
		Resp.RequestSeq = ReqAct->RequestSeq;
		Resp.ResponderSeat = 0;
		Resp.Kind = EHeroKillRequestKind::SkillConfirm;
		Resp.ChosenAction = TEXT("Activate");
		TestTrue(TEXT("确认发动 OnActivate"), Battle.TrySubmitResponse(Resp, Error));
	}
	TestEqual(TEXT("按发动计次即使判定失败也必须加 1"), Battle.GetSkillRegistry().Find(ActInstId)->UsedThisTurn, 1);

	// 接着处理低优先级 OnSuccess 技能：强制失败 -> 不得计次！
	const FHeroKillDecisionRequest* ReqSucc1 = Battle.GetOpenRequest();
	TestNotNull(TEXT("接着弹出 OnSuccess 确认"), ReqSucc1);
	if (ReqSucc1 == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("接着弹出的是按成功计次技能"), ReqSucc1->SkillDefId, OnSuccDef.SkillId);
	FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Fail);
	{
		FHeroKillResponse Resp;
		Resp.BattleId = Battle.GetBattleId();
		Resp.RequestSeq = ReqSucc1->RequestSeq;
		Resp.ResponderSeat = 0;
		Resp.Kind = EHeroKillRequestKind::SkillConfirm;
		Resp.ChosenAction = TEXT("Activate");
		TestTrue(TEXT("确认发动 OnSuccess（失败）"), Battle.TrySubmitResponse(Resp, Error));
	}
	TestNull(TEXT("首轮队列处理完毕"), Battle.GetOpenRequest());
	TestEqual(TEXT("按成功计次在判定失败后本回合次数仍为 0"), Battle.GetSkillRegistry().Find(SuccInstId)->UsedThisTurn, 0);
	TestEqual(TEXT("按成功计次在判定失败后整局次数仍为 0"), Battle.GetSkillRegistry().Find(SuccInstId)->UsedThisMatch, 0);
	TestEqual(TEXT("强制测试注入不得进入自然判定分母"), Battle.GetSkillRollStats().Attempts, 0);

	// 第 2 次触发同一时点：OnActivate 因限次耗尽自动跳过，OnSuccess 因上次失败未扣次仍可再次询问；本次判定成功 -> 计次 +1。
	TestTrue(TEXT("同回合第二次触发"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnCountPolicyTest"), true, 0, {}, Error));
	const FHeroKillDecisionRequest* ReqSucc2 = Battle.GetOpenRequest();
	TestNotNull(TEXT("OnActivate 被跳过后应直接弹出 OnSuccess"), ReqSucc2);
	if (ReqSucc2 == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("弹出的只能是 OnSuccess"), ReqSucc2->SkillDefId, OnSuccDef.SkillId);
	FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Success);
	{
		FHeroKillResponse Resp;
		Resp.BattleId = Battle.GetBattleId();
		Resp.RequestSeq = ReqSucc2->RequestSeq;
		Resp.ResponderSeat = 0;
		Resp.Kind = EHeroKillRequestKind::SkillConfirm;
		Resp.ChosenAction = TEXT("Activate");
		TestTrue(TEXT("确认发动 OnSuccess（成功）"), Battle.TrySubmitResponse(Resp, Error));
	}
	TestNull(TEXT("第二次队列处理完毕"), Battle.GetOpenRequest());
	TestEqual(TEXT("按成功计次在判定成功后加 1"), Battle.GetSkillRegistry().Find(SuccInstId)->UsedThisTurn, 1);
	TestEqual(TEXT("按成功计次整局次数加 1"), Battle.GetSkillRegistry().Find(SuccInstId)->UsedThisMatch, 1);

	// 第 3 次触发同一时点：两者均已耗尽本回合上限，均自动跳过且不弹窗。
	TestTrue(TEXT("同回合第三次触发应全部跳过"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnCountPolicyTest"), true, 0, {}, Error));
	TestNull(TEXT("两者上限均耗尽后不再弹窗"), Battle.GetOpenRequest());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS20LimitResetLifecycleTest,
	"HeroKill.S20.LimitReset.TurnResetVsMatchPersistAndNewMatchReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS20LimitResetLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS20TestInternal;

	FHeroKillSkillDefinition TurnSkill;
	TurnSkill.SkillId = TEXT("SKILL_S20_TURN_ONCE");
	TurnSkill.Name = TEXT("演武每回合一次");
	TurnSkill.SourceCategory = EHeroKillSkillDefSource::Innate;
	TurnSkill.TriggerMode = EHeroKillSkillTriggerMode::Active;
	TurnSkill.TargetRule = TEXT("Self");
	TurnSkill.BaseProbBp = 10000;
	TurnSkill.LimitPerTurn = 1;
	TurnSkill.LimitPerMatch = 0;
	TurnSkill.ResetTiming = EHeroKillSkillResetTiming::Turn;
	TurnSkill.Effects.Add(MakeDrawEffect(1));
	TurnSkill.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	FHeroKillSkillDefinition MatchSkill;
	MatchSkill.SkillId = TEXT("SKILL_S20_MATCH_ONCE");
	MatchSkill.Name = TEXT("演武整局限定一次");
	MatchSkill.SourceCategory = EHeroKillSkillDefSource::Innate;
	MatchSkill.TriggerMode = EHeroKillSkillTriggerMode::Active;
	MatchSkill.TargetRule = TEXT("Self");
	MatchSkill.BaseProbBp = 10000;
	MatchSkill.LimitPerTurn = 0;
	MatchSkill.LimitPerMatch = 1;
	MatchSkill.ResetTiming = EHeroKillSkillResetTiming::Match;
	MatchSkill.Effects.Add(MakeDrawEffect(1));
	MatchSkill.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(TurnSkill.SkillId, TurnSkill);
	Skills.Add(MatchSkill.SkillId, MatchSkill);

	const FHeroKillBattleStartRequest Req = MakeBaseRequest(2006ULL, 2006ULL, { TurnSkill.SkillId, MatchSkill.SkillId }, Skills);
	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("首局开局应成功"), Battle.TryStart(Req, Error));
	TestTrue(TEXT("首局推进到出牌阶段"), AdvanceToPlayPhase(Battle, Error));

	const uint64 TurnInstId = FindSeatInstanceId(Battle, 0, TurnSkill.SkillId);
	const uint64 MatchInstId = FindSeatInstanceId(Battle, 0, MatchSkill.SkillId);

	// Turn 1：两者各发动 1 次均成功，第二次均被拦截。
	TestTrue(TEXT("Turn 1 发动每回合技"),
		Battle.TrySetActiveSkillIntent(0, TurnInstId, {}, 0, Error) && Battle.TryCommitActiveSkillIntent(0, Error));
	TestTrue(TEXT("Turn 1 发动整局限定技"),
		Battle.TrySetActiveSkillIntent(0, MatchInstId, {}, 0, Error) && Battle.TryCommitActiveSkillIntent(0, Error));
	TestFalse(TEXT("Turn 1 再次发动每回合技应被拦截"), Battle.TrySetActiveSkillIntent(0, TurnInstId, {}, 0, Error));
	TestFalse(TEXT("Turn 1 再次发动整局限定技应被拦截"), Battle.TrySetActiveSkillIntent(0, MatchInstId, {}, 0, Error));

	// 推进完整一轮（座位 0 结束 -> 座位 1 回合 -> 回到座位 0 出牌阶段）。
	TestTrue(TEXT("结束座位 0 回合"), CompleteTurnToNextSeat(Battle, Error));
	TestEqual(TEXT("应切换到座位 1"), Battle.GetActiveSeat(), 1);
	TestEqual(TEXT("回合末每回合技 UsedThisTurn 应归零"), Battle.GetSkillRegistry().Find(TurnInstId)->UsedThisTurn, 0);
	TestEqual(TEXT("回合末每回合技 UsedThisMatch 应保留"), Battle.GetSkillRegistry().Find(TurnInstId)->UsedThisMatch, 1);
	TestEqual(TEXT("回合末整局技 UsedThisMatch 不得归零"), Battle.GetSkillRegistry().Find(MatchInstId)->UsedThisMatch, 1);

	TestTrue(TEXT("结束座位 1 回合"), CompleteTurnToNextSeat(Battle, Error));
	TestEqual(TEXT("回到座位 0"), Battle.GetActiveSeat(), 0);
	TestTrue(TEXT("Turn 2 推进到出牌阶段"), AdvanceToPlayPhase(Battle, Error));

	// Turn 2：每回合技可再次发动，整局限定技依然被拦截。
	TestTrue(TEXT("Turn 2 每回合技重置后应可再次发动"),
		Battle.TrySetActiveSkillIntent(0, TurnInstId, {}, 0, Error) && Battle.TryCommitActiveSkillIntent(0, Error));
	TestFalse(TEXT("Turn 2 整局限定技不得重置，仍应拦截"),
		Battle.TrySetActiveSkillIntent(0, MatchInstId, {}, 0, Error));

	// 新局重置：重新开局后整局限定技恢复可用。
	FHeroKillBattleStartRequest NewMatchReq = Req;
	NewMatchReq.BattleId = 2007ULL;
	TestTrue(TEXT("新局开局应成功"), Battle.TryStart(NewMatchReq, Error));
	TestTrue(TEXT("新局推进到出牌阶段"), AdvanceToPlayPhase(Battle, Error));
	const uint64 NewMatchInstId = FindSeatInstanceId(Battle, 0, MatchSkill.SkillId);
	TestEqual(TEXT("新局整局技已用次数归零"), Battle.GetSkillRegistry().Find(NewMatchInstId)->UsedThisMatch, 0);
	TestTrue(TEXT("新局整局限定技应可再次发动"),
		Battle.TrySetActiveSkillIntent(0, NewMatchInstId, {}, 0, Error) && Battle.TryCommitActiveSkillIntent(0, Error));

	return true;
}
