// 版权与工程归属：HeroKill
// 职责：覆盖 Step M5 第 8 轮第 1 批（底座与求值统一）主工程常驻回归：
//       1) 全内核唯一额度仲裁（Cross 全 5 分支、同批 OnSuccess 竞争、Hold 挂起不重扣、转化杀限次与压零）；
//       2) 正式配装与手工主辅印绑定运行期双向写前原子互斥（Mix 双向与异席共存）；
//       3) 四角色分离解析器与 125 原五例及无来源/自伤/转伤/0 伤/A14/Target 作用域边界；
//       4) 127 支付后数值消费（转化杀距离含取消与支付后失距、主动技 TargetCount 压零拒绝/卸印恢复、不适用诊断与未读原值不变）。
// 依赖：HeroKillLoadoutParityFixture.h、HeroKillS25CrossSourceAndSwapTest.cpp 原夹具 MakeFourQuadrantRequest。
// 生命周期边界：仅在 Editor 无头自动化测试编译单元内执行，零改动旧核与 174 项既有批准测试。

#include "Misc/AutomationTest.h"
#include "HeroKillLoadoutParityFixture.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS25TestInternal
{
	FHeroKillBattleStartRequest MakeFourQuadrantRequest(int32 MainAmpProbBp, int32 DefMitigateProbBp, int32 DefenderInitialHp);
}

namespace HKM5R8Batch1Internal
{
	constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** 读取三路随机流总消耗次数快照，用于拒绝零副作用守恒断言。 */
	static TArray<uint64> CaptureRngDraws(const FHKBattleFlowKernel& Kernel)
	{
		return {
			Kernel.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle),
			Kernel.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill),
			Kernel.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI)
		};
	}

	/** 构造单条整数修正辅印（默认 Owner 作用域、Add 算子）。 */
	static FHeroKillSupportSealDefinition MakeNumericSeal(const TCHAR* SealId, const TCHAR* TargetSkillId, const TCHAR* ParamName, int32 Delta)
	{
		FHeroKillSupportSealDefinition Seal;
		Seal.SealId = SealId;
		Seal.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition& Mod = Seal.Modifiers.AddDefaulted_GetRef();
		Mod.ModifierId = SealId;
		Mod.Scope = EHeroKillSealBindingScope::Owner;
		Mod.TargetSkillId = TargetSkillId;
		Mod.Kind = EHeroKillSealModifierKind::NumericParam;
		Mod.Op = EHeroKillSealModifierOp::Add;
		Mod.Parameter = ParamName;
		Mod.Value = FHeroKillSealModifierValue::MakeInt(Delta);
		return Seal;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8CrossQuotaTest, "HeroKill.M5.R8.Quota.CrossChannelAndOnSuccessPolicy", HKM5R8Batch1Internal::Flags)
bool FHKM5R8CrossQuotaTest::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;

	// 1. Cross 全 5 分支：同实例跨主动技与战斗概率来源共享唯一额度仲裁。
	for (int32 Branch = 0; Branch < 5; ++Branch)
	{
		const TCHAR* SkillId = TEXT("SK_R8_CROSS");
		FHeroKillSkillDefinition Skill = MakeSkill(
			SkillId,
			EHeroKillSkillTriggerMode::Active,
			TEXT("ActivePlayPhase"),
			TEXT("Self"),
			(Branch == 1 || Branch == 2) ? 1 : 9999,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Skill.LimitPerTurn = 1;
		Skill.LimitPerMatch = 1;
		Skill.CountPolicy = (Branch == 2) ? EHeroKillSkillCountPolicy::OnSuccess : EHeroKillSkillCountPolicy::OnActivate;

		const FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8840ULL, 8840ULL, { SkillId }, {}, { { SkillId, Skill } });
		FHKBattleFlowKernel Kernel;
		FString Err;
		if (!TestTrue(TEXT("Cross 开局"), Kernel.TryStart(MakeConfig(Req, true), Err))) { AddError(Err); return false; }

		const FHKSourceInstance* Inst = FindSource(Kernel, 0, SkillId);
		if (!TestNotNull(TEXT("找到配装来源"), Inst)) return false;

		FHKProbSourceSpec ProbSpec;
		ProbSpec.OwnerSeat = 0;
		ProbSpec.SkillId = SkillId;
		ProbSpec.HookKind = (Branch == 3) ? EHKProbHookKind::Leech : EHKProbHookKind::StrikeGreed;
		ProbSpec.UnitKind = EHKProbUnitGranularity::PerTargetItem;
		ProbSpec.BasePermyriad = 9999;
		ProbSpec.SourceInstanceId = Inst->SourceInstanceId;
		ProbSpec.SourceGeneration = Inst->SourceGeneration;
		uint64 BoundSrcId = 0ULL;
		uint32 BoundGen = 0U;
		if (!TestTrue(TEXT("同实例注册概率来源"), Kernel.TryRegisterCombatProbSource(ProbSpec, BoundSrcId, BoundGen, Err))) { AddError(Err); return false; }

		if (Branch != 4)
		{
			if (!TestTrue(TEXT("先发动主动技"), Kernel.TryActivateActiveSkill(0, SkillId, {}, 0, Err))) { AddError(Err); return false; }
		}

		const int32 HandBeforeStrike = Kernel.GetZones().GetHandCards(0).Num();
		FHKStrikeActionInput StrikeIn;
		StrikeIn.AttackerSeat = 0;
		StrikeIn.BackingCardIds = { FindCard(Kernel, 0, TEXT("CARD_STRIKE")) };
		StrikeIn.TargetSeats = { 1 };
		uint64 StrikeEv = 0ULL;
		if (!TestTrue(TEXT("随后实杀命中"), Kernel.TryBeginStrike(StrikeIn, StrikeEv, Err) && DeclineAll(Kernel, Err))) { AddError(Err); return false; }

		if (Branch == 4)
		{
			const auto DrawsBeforeReject = HKM5R8Batch1Internal::CaptureRngDraws(Kernel);
			const int32 HandBeforeReject = Kernel.GetZones().GetHandCards(0).Num();
			TestFalse(TEXT("先概率耗尽后主动技应被拒绝"), Kernel.TryActivateActiveSkill(0, SkillId, {}, 0, Err));
			TestEqual(TEXT("被拒后手牌守恒"), Kernel.GetZones().GetHandCards(0).Num(), HandBeforeReject);
			TestEqual(TEXT("被拒后三流守恒"), HKM5R8Batch1Internal::CaptureRngDraws(Kernel), DrawsBeforeReject);
		}

		const FString Tag = FString::Printf(TEXT("Cross分支%d "), Branch);
		const FHKSourceInstance* FinalInst = Kernel.GetRegistry().FindInstance(BoundSrcId);
		TestEqual(Tag + TEXT("整局计次"), FinalInst->UsedThisMatch, 1);
		TestEqual(Tag + TEXT("回合计次"), FinalInst->UsedThisTurn, 1);
		TestEqual(Tag + TEXT("技能流"), SkillDraws(Kernel), static_cast<uint64>(Branch == 2 ? 2 : 1));
		TestEqual(Tag + TEXT("自然漏斗分母"), static_cast<int64>(SumFunnel(Kernel).NaturalJudgments), static_cast<int64>(Branch == 2 ? 2 : 1));
		TestEqual(Tag + TEXT("手牌净变化"), Kernel.GetZones().GetHandCards(0).Num() - HandBeforeStrike, (Branch == 2 || Branch == 4) ? 0 : -1);
		const int32 NaturalSuccessCount = Kernel.GetProbabilityRuntime().GetRecords().FilterByPredicate(
			[](const FHKProbJudgmentRecord& Rec) { return Rec.bNatural && Rec.bSuccess; }).Num();
		TestEqual(Tag + TEXT("自然成功次数"), NaturalSuccessCount, Branch == 1 ? 0 : 1);
	}

	// 2. 同批多处理器共享 OnSuccess 额度竞争：前项自然失败释放预占给后项，前项成功则后项零抽样。
	for (const bool bFirstSucceeds : { false, true })
	{
		const TCHAR* SharedId = TEXT("SK_R8_BATCH_ONSUCCESS");
		FHeroKillSkillDefinition Skill = MakeSkill(
			SharedId,
			EHeroKillSkillTriggerMode::Active,
			TEXT("ActivePlayPhase"),
			TEXT("Self"),
			9999,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Skill.LimitPerTurn = 1;
		Skill.LimitPerMatch = 1;
		Skill.CountPolicy = EHeroKillSkillCountPolicy::OnSuccess;

		const FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8842ULL, 8842ULL, { SharedId }, {}, { { SharedId, Skill } });
		FHKBattleFlowStartConfig Cfg = MakeConfig(Req, true);
		Cfg.Seats[0].InitialHp = 3;
		FHKBattleFlowKernel Kernel;
		FString Err;
		if (!TestTrue(TEXT("同批OnSuccess开局"), Kernel.TryStart(Cfg, Err))) { AddError(Err); return false; }

		const FHKSourceInstance* Inst = FindSource(Kernel, 0, SharedId);
		FHKProbSourceSpec Greed;
		Greed.OwnerSeat = 0; Greed.SkillId = SharedId; Greed.HandlerIndex = 0;
		Greed.HookKind = EHKProbHookKind::StrikeGreed; Greed.UnitKind = EHKProbUnitGranularity::PerTargetItem;
		Greed.BasePermyriad = bFirstSucceeds ? 9999 : 1;
		Greed.SourceInstanceId = Inst->SourceInstanceId; Greed.SourceGeneration = Inst->SourceGeneration;

		FHKProbSourceSpec Leech;
		Leech.OwnerSeat = 0; Leech.SkillId = SharedId; Leech.HandlerIndex = 1;
		Leech.HookKind = EHKProbHookKind::Leech; Leech.UnitKind = EHKProbUnitGranularity::PerTargetItem;
		Leech.BasePermyriad = 9999;
		Leech.SourceInstanceId = Inst->SourceInstanceId; Leech.SourceGeneration = Inst->SourceGeneration;

		uint64 SrcA = 0ULL, SrcB = 0ULL, Ev = 0ULL;
		uint32 GenA = 0U, GenB = 0U;
		if (!TestTrue(TEXT("注册杀之贪"), Kernel.TryRegisterCombatProbSource(Greed, SrcA, GenA, Err))
			|| !TestTrue(TEXT("注册吸血"), Kernel.TryRegisterCombatProbSource(Leech, SrcB, GenB, Err)))
		{
			AddError(Err);
			return false;
		}
		const int32 HandBefore = Kernel.GetZones().GetHandCards(0).Num();
		FHKStrikeActionInput StrikeIn;
		StrikeIn.AttackerSeat = 0;
		StrikeIn.BackingCardIds = { FindCard(Kernel, 0, TEXT("CARD_STRIKE")) };
		StrikeIn.TargetSeats = { 1 };
		if (!TestTrue(TEXT("执行实杀触发同批竞争"), Kernel.TryBeginStrike(StrikeIn, Ev, Err) && DeclineAll(Kernel, Err))) { AddError(Err); return false; }

		const FHKSourceInstance* LiveInst = Kernel.GetRegistry().FindInstance(Inst->SourceInstanceId);
		TestEqual(TEXT("共享实例整局只扣1次"), LiveInst->UsedThisMatch, 1);
		TestEqual(TEXT("共享实例回合只扣1次"), LiveInst->UsedThisTurn, 1);
		TestEqual(TEXT("前项成败决定是否跳过后项抽样"), SkillDraws(Kernel), static_cast<uint64>(bFirstSucceeds ? 1 : 2));
		TestEqual(TEXT("前项成功摸牌且不吸血，前项失败释放预占由后项吸血"), Kernel.FindPlayer(0)->CurrentHp, bFirstSucceeds ? 3 : 4);
		TestEqual(TEXT("手牌变化匹配获胜处理器"), Kernel.GetZones().GetHandCards(0).Num() - HandBefore, bFirstSucceeds ? 0 : -1);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8HoldQuotaTest, "HeroKill.M5.R8.Quota.HoldSuspendNoDoubleConsume", HKM5R8Batch1Internal::Flags)
bool FHKM5R8HoldQuotaTest::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;

	const TCHAR* SkillId = TEXT("SK_R8_HOLD_CROSS");
	FHeroKillSkillDefinition Skill = MakeSkill(
		SkillId,
		EHeroKillSkillTriggerMode::OptionalTrigger,
		TEXT("OnPhaseStart"),
		TEXT("Self"),
		9999,
		MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Skill.LimitPerTurn = 1;
	Skill.LimitPerMatch = 1;

	const FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8840ULL, 8840ULL, { SkillId }, {}, { { SkillId, Skill } });
	FHKBattleFlowStartConfig Cfg = MakeConfig(Req, false);
	Cfg.Seats[0].InitialHp = 3;

	FHKProbSourceSpec Greed;
	Greed.OwnerSeat = 0; Greed.SkillId = TEXT("SK_GREED_Q"); Greed.HookKind = EHKProbHookKind::StrikeGreed;
	Greed.UnitKind = EHKProbUnitGranularity::PerTargetItem; Greed.BasePermyriad = 9999;
	Cfg.ProbSources = { Greed };

	FHKFlowListenerSpec HoldListener;
	HoldListener.Registration.OwnerSeat = 0;
	HoldListener.Registration.SkillId = TEXT("SK_HOLD_Q");
	HoldListener.Registration.HandlerId = TEXT("H_HQ");
	HoldListener.Registration.ListenMoment = EHKAtomicMoment::M06;
	HoldListener.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	HoldListener.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	HoldListener.Registration.bMandatory = false;
	HoldListener.Action = EHKFlowListenerAction::SuspendConfirmOnly;
	HoldListener.bAskConfirm = true;
	Cfg.Listeners.Add(HoldListener);

	FHKBattleFlowKernel Kernel;
	FString Err;
	if (!TestTrue(TEXT("Hold 开局"), Kernel.TryStart(Cfg, Err))) { AddError(Err); return false; }

	const FHKSourceInstance* Inst = FindSource(Kernel, 0, SkillId);
	FHKProbSourceSpec Leech;
	Leech.OwnerSeat = 0; Leech.SkillId = SkillId; Leech.HookKind = EHKProbHookKind::Leech;
	Leech.UnitKind = EHKProbUnitGranularity::PerTargetItem; Leech.BasePermyriad = 9999;
	Leech.SourceInstanceId = Inst->SourceInstanceId; Leech.SourceGeneration = Inst->SourceGeneration;
	uint64 SrcId = 0ULL, StrikeEv = 0ULL;
	uint32 Gen = 0U;
	if (!TestTrue(TEXT("注册吸血同实例"), Kernel.TryRegisterCombatProbSource(Leech, SrcId, Gen, Err))
		|| !TestTrue(TEXT("推进至配装确认"), AdvanceToSkillAsk(Kernel, Err))
		|| !TestTrue(TEXT("放弃配装确认"), Kernel.SubmitDecision(Reply(Kernel, false), Err))
		|| !TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlay(Kernel, Err)))
	{
		AddError(Err);
		return false;
	}
	TestEqual(TEXT("放弃确认零计次"), Kernel.GetRegistry().FindInstance(SrcId)->UsedThisMatch, 0);
	TestEqual(TEXT("放弃确认零技能流"), SkillDraws(Kernel), 0ULL);

	FHKStrikeActionInput StrikeIn;
	StrikeIn.AttackerSeat = 0;
	StrikeIn.BackingCardIds = { FindCard(Kernel, 0, TEXT("CARD_STRIKE")) };
	StrikeIn.TargetSeats = { 1 };
	if (!TestTrue(TEXT("发起实杀"), Kernel.TryBeginStrike(StrikeIn, StrikeEv, Err))) { AddError(Err); return false; }
	for (int32 Guard = 0; Guard < 16 && Kernel.HasOpenRequest() && Kernel.GetRegistry().FindInstance(SrcId)->UsedThisMatch == 0; ++Guard)
	{
		if (!Kernel.SubmitDecision(Reply(Kernel, false), Err)) { AddError(Err); return false; }
	}
	TestTrue(TEXT("挂起于 M06 窗时吸血已锁扣 1 且尚未回血"),
		IsSkillAsk(Kernel) && Kernel.GetRegistry().FindInstance(SrcId)->UsedThisMatch == 1 && Kernel.FindPlayer(0)->CurrentHp == 3);
	if (!TestTrue(TEXT("放弃 M06 窗完成恢复"), DeclineAll(Kernel, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("挂起恢复凭许可执行不重扣"), Kernel.GetRegistry().FindInstance(SrcId)->UsedThisMatch, 1);
	TestEqual(TEXT("恢复后完成吸血至 4 血"), Kernel.FindPlayer(0)->CurrentHp, 4);
	TestEqual(TEXT("两来源共抽 2 次技能流"), SkillDraws(Kernel), 2ULL);
	TestEqual(TEXT("自然分母为 2"), static_cast<int64>(SumFunnel(Kernel).NaturalJudgments), 2LL);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8ConvertQuotaTest, "HeroKill.M5.R8.Quota.ConvertStrikeLimitAndZeroSideEffect", HKM5R8Batch1Internal::Flags)
bool FHKM5R8ConvertQuotaTest::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;

	const TCHAR* ConvId = TEXT("SK_R8_CONV_LIMIT");
	FHeroKillSkillDefinition Conv;
	Conv.SkillId = ConvId;
	Conv.Name = TEXT("限次转化杀");
	Conv.SourceCategory = EHeroKillSkillDefSource::Innate;
	Conv.TriggerMode = EHeroKillSkillTriggerMode::Active;
	Conv.TargetRule = TEXT("Other");
	Conv.BaseProbBp = 10000;
	Conv.LimitPerTurn = 1;
	Conv.LimitPerMatch = 1;
	Conv.Cost.CardCount = Conv.CostCardCount = 1;
	FHeroKillEffectSpec ConvEff;
	ConvEff.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
	ConvEff.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
	Conv.Effects.Add(ConvEff);

	FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8845ULL, 8845ULL, { ConvId }, {}, { { ConvId, Conv } });
	Req.Seat0Hero.SupportSealSlotCount = 1;
	Req.SupportSealsById.Add(TEXT("SEAL_CONV_ZERO_LIM"), MakeIntSeal(
		TEXT("SEAL_CONV_ZERO_LIM"), ConvId, EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("LimitPerTurn"), -2));
	FHKBattleFlowStartConfig Cfg = MakeConfig(Req, true);
	// 给予无限出杀装备规则并放宽回合基础出杀上限，确保拦截的是转化来源自身限次。
	Cfg.Seats[1].MaxHp = 5;
	Cfg.Seats[1].InitialHp = 5;
	FHKSealSlotBinding DummyTiger;
	FHKBattleFlowKernel Kernel;
	FString Err;
	if (!TestTrue(TEXT("转化杀限次开局"), Kernel.TryStart(Cfg, Err))) { AddError(Err); return false; }

	const FHKSourceInstance* Inst = FindSource(Kernel, 0, ConvId);
	if (!TestNotNull(TEXT("找到转化杀来源"), Inst)) return false;
	const uint64 ConvSrcId = Inst->SourceInstanceId;
	const uint32 ConvSrcGen = Inst->SourceGeneration;

	// 1. 辅印压零回合限次：首发即拒且零副作用。
	TestTrue(TEXT("装配限次压零辅印"), Kernel.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, TEXT("SEAL_CONV_ZERO_LIM"), 1 }, Err));
	FHKStrikeActionInput StrikeIn;
	StrikeIn.AttackerSeat = 0;
	StrikeIn.BackingCardIds = { Kernel.GetZones().GetHandCards(0)[0] };
	StrikeIn.TargetSeats = { 1 };
	StrikeIn.SourceKey = ConvId;
	StrikeIn.SourceInstanceId = ConvSrcId;
	StrikeIn.SourceGeneration = ConvSrcGen;
	uint64 Ev = 0ULL;
	const auto HandBeforeZero = Kernel.GetZones().GetHandCards(0);
	const auto DrawsBeforeZero = HKM5R8Batch1Internal::CaptureRngDraws(Kernel);
	TestFalse(TEXT("压零限次转化杀被拒"), Kernel.TryBeginStrike(StrikeIn, Ev, Err));
	TestEqual(TEXT("压零被拒手牌不变"), Kernel.GetZones().GetHandCards(0), HandBeforeZero);
	TestEqual(TEXT("压零被拒计次为0"), FindSource(Kernel, 0, ConvId)->UsedThisMatch, 0);
	TestEqual(TEXT("压零被拒三流不变"), HKM5R8Batch1Internal::CaptureRngDraws(Kernel), DrawsBeforeZero);

	// 2. 卸印恢复后首次转化杀合法扣 1；换回合刷新普通杀额度后，受整局限次 1 约束第二次转化杀被拒且零副作用。
	TestTrue(TEXT("卸下限次压零辅印"), Kernel.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, TEXT(""), 1 }, Err));
	if (!TestTrue(TEXT("首次转化杀成功"), Kernel.TryBeginStrike(StrikeIn, Ev, Err) && DeclineAll(Kernel, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("首次转化杀扣整局1次"), FindSource(Kernel, 0, ConvId)->UsedThisMatch, 1);
	TestEqual(TEXT("目标掉1血"), Kernel.FindPlayer(1)->CurrentHp, 4);

	// 推进到下一自己的出牌阶段（重置普通杀额度与回合限次，仅整局限次仍为 1）。
	TestTrue(TEXT("结束席0出牌"), Kernel.TryEndPlay(0, Err));
	for (int32 Guard = 0; Guard < 24 && !(Kernel.GetTurnOwnerSeat() == 0 && Kernel.GetPhase() == EHeroKillTurnPhase::Play); ++Guard)
	{
		if (Kernel.GetPhase() == EHeroKillTurnPhase::Play) { Kernel.TryEndPlay(Kernel.GetTurnOwnerSeat(), Err); }
		else if (Kernel.GetPhase() == EHeroKillTurnPhase::Discard)
		{
			const int32 S = Kernel.GetTurnOwnerSeat();
			const TArray<int32> H = Kernel.GetZones().GetHandCards(S);
			const int32 Excess = FMath::Max(0, H.Num() - Kernel.FindPlayer(S)->CurrentHp);
			if (Excess > 0)
			{
				TArray<int32> Disc;
				for (int32 k = 0; k < Excess; ++k) Disc.Add(H[k]);
				Kernel.TryDiscardForTurn(S, Disc, Err);
			}
			else { Kernel.TryAdvancePhase(Err); }
		}
		else { Kernel.TryAdvancePhase(Err); }
		DeclineAll(Kernel, Err);
	}
	TestTrue(TEXT("回到席0出牌阶段"), Kernel.GetTurnOwnerSeat() == 0 && Kernel.GetPhase() == EHeroKillTurnPhase::Play);
	StrikeIn.BackingCardIds = { Kernel.GetZones().GetHandCards(0)[0] };
	const auto HandBeforeSecond = Kernel.GetZones().GetHandCards(0);
	const auto DrawsBeforeSecond = HKM5R8Batch1Internal::CaptureRngDraws(Kernel);
	TestFalse(TEXT("整局限次已满第二次转化杀被拒"), Kernel.TryBeginStrike(StrikeIn, Ev, Err));
	TestEqual(TEXT("二次被拒手牌不变"), Kernel.GetZones().GetHandCards(0), HandBeforeSecond);
	TestEqual(TEXT("二次被拒整局计次不变"), FindSource(Kernel, 0, ConvId)->UsedThisMatch, 1);
	TestEqual(TEXT("二次被拒三流不变"), HKM5R8Batch1Internal::CaptureRngDraws(Kernel), DrawsBeforeSecond);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8BidirectionalExclusionTest, "HeroKill.M5.R8.Loadout.BidirectionalMutualExclusion", HKM5R8Batch1Internal::Flags)
bool FHKM5R8BidirectionalExclusionTest::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;

	// 方向 A：正式配装席（且挂起于真实确认窗）拒绝运行期手工绑定与手工换槽，零副作用且原确认继续生效。
	{
		const TCHAR* MixSkillId = TEXT("SK_R8_MIX");
		const FHeroKillSkillDefinition Skill = MakeSkill(
			MixSkillId,
			EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("OnPhaseStart"),
			TEXT("Self"),
			9999,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		const FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8840ULL, 8840ULL, { MixSkillId }, {}, { { MixSkillId, Skill } });
		FHKBattleFlowKernel Kernel;
		FString Err;
		if (!TestTrue(TEXT("正式席开局"), Kernel.TryStart(MakeConfig(Req, false), Err))
			|| !TestTrue(TEXT("推进至确认窗"), AdvanceToSkillAsk(Kernel, Err)))
		{
			AddError(Err);
			return false;
		}
		const FHKFlowDecisionSubmission SavedReply = Reply(Kernel, true);
		const int32 InstCountBefore = Kernel.GetRegistry().GetAllInstances().Num();
		const uint64 ReqSeqBefore = Kernel.GetOpenRequest().RequestSeq;
		const auto DrawsBefore = HKM5R8Batch1Internal::CaptureRngDraws(Kernel);
		const int32 HandBefore = Kernel.GetZones().GetHandCards(0).Num();
		const FHKSourceInstance* MixInstBefore = FindSource(Kernel, 0, MixSkillId);
		const uint32 GenBefore = MixInstBefore->SourceGeneration;

		FHKSealSlotBinding ManualBinding;
		ManualBinding.SlotIndex = 0;
		ManualBinding.SealId = TEXT("SUP_PREC");
		ManualBinding.Quadrant = EHKSealQuadrant::IndependentSupportSeal;
		ManualBinding.IndependentHookKind = EHKProbHookKind::Precision;
		ManualBinding.IndependentBasePermyriad = 9999;
		ManualBinding.IndependentUnitKind = EHKProbUnitGranularity::PerTargetItem;

		TestFalse(TEXT("正式席拒绝手工绑定"), Kernel.TryBindSeatSealLoadout(0, { ManualBinding }, Err));
		TestFalse(TEXT("正式席拒绝手工换槽"), Kernel.TrySwapSeatSupportSlots(0, 0, 1, Err));
		TestEqual(TEXT("拒绝后实例数不变"), Kernel.GetRegistry().GetAllInstances().Num(), InstCountBefore);
		TestEqual(TEXT("拒绝后原来源世代不变"), FindSource(Kernel, 0, MixSkillId)->SourceGeneration, GenBefore);
		TestEqual(TEXT("拒绝后原来源计次不变"), FindSource(Kernel, 0, MixSkillId)->UsedThisMatch, 0);
		TestEqual(TEXT("拒绝后三流零消耗"), HKM5R8Batch1Internal::CaptureRngDraws(Kernel), DrawsBefore);
		TestTrue(TEXT("拒绝后原开放请求不变"), Kernel.HasOpenRequest() && Kernel.GetOpenRequest().RequestSeq == ReqSeqBefore);
		TestTrue(TEXT("原确认仍可正常提交并摸牌"), Kernel.SubmitDecision(SavedReply, Err));
		TestEqual(TEXT("原确认生效后手牌+1"), Kernel.GetZones().GetHandCards(0).Num(), HandBefore + 1);
	}

	// 方向 B：手工绑定席拒绝正式印槽修改，且异席（席 0 手工、席 1 正式）可按席独立共存。
	{
		const TCHAR* FormalSkillId = TEXT("SK_R8_SEAT1_FORMAL");
		const FHeroKillSkillDefinition FormalSkill = MakeSkill(
			FormalSkillId,
			EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("OnPhaseStart"),
			TEXT("Self"),
			9999,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8846ULL, 8846ULL, {}, { FormalSkillId }, { { FormalSkillId, FormalSkill } });
		Req.Seat1Hero.SupportSealSlotCount = 1;
		Req.SupportSealsById.Add(TEXT("SEAL_S1_DRAW"), HKM5R8Batch1Internal::MakeNumericSeal(TEXT("SEAL_S1_DRAW"), FormalSkillId, TEXT("DrawCount"), 1));

		FHKBattleFlowStartConfig Cfg = MakeConfig(Req, false);
		// 移除席 0 正式配装，改由手工主辅印绑定接管；保留席 1 正式配装，并给席 0 加一个 T03 监听窗验证开放请求不受破坏。
		Cfg.SeatLoadouts.Remove(0);
		FHKSealSlotBinding Seat0Manual;
		Seat0Manual.SlotIndex = 0;
		Seat0Manual.SealId = TEXT("SUP_MANUAL_A");
		Seat0Manual.TargetSkillId = TEXT("CARD_STRIKE");
		Seat0Manual.Quadrant = EHKSealQuadrant::NumericParam;
		Seat0Manual.ExtraDistance = 1;
		Cfg.SeatSealLoadouts.Add(0, { Seat0Manual });

		FHKFlowListenerSpec Seat0Ask;
		Seat0Ask.Registration.OwnerSeat = 0;
		Seat0Ask.Registration.SkillId = TEXT("SK_MANUAL_ASK");
		Seat0Ask.Registration.HandlerId = TEXT("H_MAN_ASK");
		Seat0Ask.Registration.ListenMoment = EHKAtomicMoment::T03;
		Seat0Ask.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		Seat0Ask.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Seat0Ask.Registration.bMandatory = false;
		Seat0Ask.Action = EHKFlowListenerAction::DrawCards;
		Seat0Ask.IntParam = 1;
		Seat0Ask.bAskConfirm = true;
		Cfg.Listeners.Add(Seat0Ask);

		FHKBattleFlowKernel Kernel;
		FString Err;
		if (!TestTrue(TEXT("异席分用两套配置开局"), Kernel.TryStart(Cfg, Err))
			|| !TestTrue(TEXT("推进至席0确认窗"), AdvanceToSkillAsk(Kernel, Err)))
		{
			AddError(Err);
			return false;
		}
		const FHKFlowDecisionSubmission SavedReply = Reply(Kernel, true);
		const int32 InstCountBefore = Kernel.GetRegistry().GetAllInstances().Num();
		const uint64 ReqSeqBefore = Kernel.GetOpenRequest().RequestSeq;
		const auto DrawsBefore = HKM5R8Batch1Internal::CaptureRngDraws(Kernel);
		const int32 HandBefore = Kernel.GetZones().GetHandCards(0).Num();

		const FHeroKillSealSlot FormalSlot{ EHeroKillSealCategory::Support, 0, TEXT("SEAL_S1_DRAW"), 1 };
		TestFalse(TEXT("手工席拒绝正式单槽接口"), Kernel.TrySetSeatLoadoutSlot(0, FormalSlot, Err));
		TestFalse(TEXT("手工席拒绝正式整席接口"), Kernel.TrySetSeatLoadoutSlots(0, { FormalSlot }, Err));
		TestEqual(TEXT("拒绝后实例数不变"), Kernel.GetRegistry().GetAllInstances().Num(), InstCountBefore);
		TestEqual(TEXT("拒绝后三流不变"), HKM5R8Batch1Internal::CaptureRngDraws(Kernel), DrawsBefore);
		TestTrue(TEXT("拒绝后手工绑定仍在"), Kernel.GetSealLinkage().FindSeatBindings(0) != nullptr && Kernel.GetSealLinkage().FindSeatBindings(0)->Num() == 1);
		TestTrue(TEXT("拒绝后开放请求不变"), Kernel.HasOpenRequest() && Kernel.GetOpenRequest().RequestSeq == ReqSeqBefore);
		// 异席操作：席 1 正式改槽成功，互不干扰。
		TestTrue(TEXT("席1正式配装可正常改槽"), Kernel.TrySetSeatLoadoutSlot(1, FormalSlot, Err));
		TestTrue(TEXT("席0原监听确认仍可提交"), Kernel.SubmitDecision(SavedReply, Err));
		TestEqual(TEXT("席0原监听生效摸1牌"), Kernel.GetZones().GetHandCards(0).Num(), HandBefore + 1);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8FourQuadrantFiveTest, "HeroKill.M5.R8.Roles.FourQuadrantFiveScenarios", HKM5R8Batch1Internal::Flags)
bool FHKM5R8FourQuadrantFiveTest::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;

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
		int32 ExpectedSkillDraws;
		int32 ExpectedInnateUsed;
	};

	const FScenario Scenarios[] = {
		{ TEXT("都失败_1伤触发摸牌"), 1, 1, false, false, 4, 3, false, 3, 1 },
		{ TEXT("仅攻成_2伤触发摸牌"), 9999, 1, true, false, 4, 2, false, 3, 1 },
		{ TEXT("仅防成_0伤无后续摸牌"), 1, 9999, false, true, 4, 4, false, 2, 0 },
		{ TEXT("都成功_1伤触发摸牌"), 9999, 9999, true, true, 4, 3, false, 3, 1 },
		{ TEXT("目标阵亡_无后续摸牌"), 9999, 1, true, false, 2, 0, true, 2, 0 }
	};

	for (const FScenario& Case : Scenarios)
	{
		FHKBattleFlowKernel Kernel;
		FString Err;
		const FHeroKillBattleStartRequest Req = HeroKillS25TestInternal::MakeFourQuadrantRequest(Case.MainProbBp, Case.DefProbBp, Case.DefenderInitHp);
		if (!TestTrue(FString(Case.Name) + TEXT(" 开局"), Kernel.TryStart(MakeConfig(Req, false), Err))
			|| !TestTrue(FString(Case.Name) + TEXT(" 进出牌"), AdvanceToPlay(Kernel, Err)))
		{
			AddError(Err);
			return false;
		}
		const int32 HandBefore = Kernel.GetZones().GetHandCards(0).Num();
		FHKStrikeActionInput StrikeIn;
		StrikeIn.AttackerSeat = 0;
		StrikeIn.BackingCardIds = { FindCard(Kernel, 0, TEXT("CARD_STRIKE")) };
		StrikeIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(FString(Case.Name) + TEXT(" 出杀结算"), Kernel.TryBeginStrike(StrikeIn, Ev, Err) && DeclineAll(Kernel, Err)))
		{
			AddError(Err);
			continue;
		}

		const FString Tag = FString(Case.Name) + TEXT(" ");
		TestEqual(Tag + TEXT("防方余血"), Kernel.FindPlayer(1)->CurrentHp, Case.ExpectedDefHp);
		TestEqual(Tag + TEXT("防方死亡"), !Kernel.FindPlayer(1)->bAlive, Case.bExpectDeath);
		TestEqual(Tag + TEXT("攻方手牌"), Kernel.GetZones().GetHandCards(0).Num(), HandBefore - 1 + Case.ExpectedInnateUsed);
		TestEqual(Tag + TEXT("技能流"), SkillDraws(Kernel), static_cast<uint64>(Case.ExpectedSkillDraws));
		TestEqual(Tag + TEXT("自然漏斗分母"), static_cast<int64>(SumFunnel(Kernel).NaturalJudgments), static_cast<int64>(Case.ExpectedSkillDraws));
		TestEqual(Tag + TEXT("防方追加减伤日志"), LogLines(Kernel, TEXT(":Appended=S25_DEF_SUB_MITIGATE")).Num(), Case.bExpectDefSuccess ? 1 : 0);

		const TCHAR* Keys[] = { TEXT("SKILL_S25_MAIN_AMP"), TEXT("SKILL_S25_DEF_BASE"), TEXT("SKILL_S25_INNATE_DRAW") };
		const TArray<FHKProbJudgmentRecord>& Recs = Kernel.GetProbabilityRuntime().GetRecords();
		for (int32 i = 0; i < 3; ++i)
		{
			const FHKSourceInstance* Src = FindSource(Kernel, i == 1 ? 1 : 0, Keys[i]);
			if (!TestNotNull(Tag + Keys[i], Src)) continue;
			TestEqual(Tag + Keys[i] + TEXT("回合"), Src->UsedThisTurn, i == 2 ? Case.ExpectedInnateUsed : 1);
			TestEqual(Tag + Keys[i] + TEXT("整局"), Src->UsedThisMatch, i == 2 ? Case.ExpectedInnateUsed : 1);
			if (i < Case.ExpectedSkillDraws)
			{
				const bool bExpectOk = (i == 0) ? Case.bExpectMainSuccess : (i == 1 ? Case.bExpectDefSuccess : true);
				TestTrue(Tag + Keys[i] + TEXT("判定记录"), Recs.IsValidIndex(i) && Recs[i].SourceId == Keys[i] && Recs[i].bSuccess == bExpectOk);
			}
		}
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8RolesEdgesTest, "HeroKill.M5.R8.Roles.DamageEdgesAndTargetScope", HKM5R8Batch1Internal::Flags)
bool FHKM5R8RolesEdgesTest::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;

	// 1. 无来源伤害 + 自伤：校验 H02/H08/H09 对 Self/Other 的精确角色区分。
	{
		const TCHAR* H02SelfId = TEXT("SK_H02_SELF");
		const TCHAR* H02OtherId = TEXT("SK_H02_OTHER");
		const TCHAR* H08SelfId = TEXT("SK_H08_SELF");
		const TCHAR* H08OtherId = TEXT("SK_H08_OTHER");
		const TCHAR* H09SelfId = TEXT("SK_H09_SELF");
		const TCHAR* H09OtherId = TEXT("SK_H09_OTHER");

		TMap<FString, FHeroKillSkillDefinition> Skills;
		Skills.Add(H02SelfId, MakeSkill(H02SelfId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("BeforeStrikeDamage"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), 0)));
		Skills.Add(H02OtherId, MakeSkill(H02OtherId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("BeforeStrikeDamage"), TEXT("Other"), 10000, MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), 1)));
		Skills.Add(H08SelfId, MakeSkill(H08SelfId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterDealDamage"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)));
		Skills.Add(H08OtherId, MakeSkill(H08OtherId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterDealDamage"), TEXT("Other"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)));
		Skills.Add(H09SelfId, MakeSkill(H09SelfId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterTakeDamage"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)));
		Skills.Add(H09OtherId, MakeSkill(H09OtherId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterTakeDamage"), TEXT("Other"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)));

		// 1A. 无来源杀伤打席 1：仅席 1 的 H02_SELF 与 H09_SELF 触发，席 0 的 H02_OTHER/H08 与席 1 的 H09_OTHER 均不触发。
		{
			const FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(
				8850ULL, 8850ULL, { H02OtherId, H08SelfId, H08OtherId }, { H02SelfId, H09SelfId, H09OtherId }, Skills);
			FHKBattleFlowKernel Kernel;
			FString Err;
			if (!TestTrue(TEXT("无源伤开局"), Kernel.TryStart(MakeConfig(Req, true), Err))) { AddError(Err); return false; }
			const int32 Seat0Hand = Kernel.GetZones().GetHandCards(0).Num();
			const int32 Seat1Hand = Kernel.GetZones().GetHandCards(1).Num();
			FHKDamageInput Dmg;
			Dmg.bExplicitSourceless = true;
			Dmg.SourceSeat = INDEX_NONE;
			Dmg.TargetSeat = 1;
			Dmg.Category = EHKDamageCategory::Strike;
			Dmg.BaseAmount = 1;
			uint64 Ev = 0ULL;
			if (!TestTrue(TEXT("无源伤害执行"), Kernel.TryBeginDamage(Dmg, Ev, Err))) { AddError(Err); return false; }
			TestEqual(TEXT("无源伤H02防方Self触发"), FindSource(Kernel, 1, H02SelfId)->UsedThisMatch, 1);
			TestEqual(TEXT("无源伤H02攻方Other不触发"), FindSource(Kernel, 0, H02OtherId)->UsedThisMatch, 0);
			TestEqual(TEXT("无源伤H08不触发"), FindSource(Kernel, 0, H08SelfId)->UsedThisMatch, 0);
			TestEqual(TEXT("无源伤H09防方Self触发"), FindSource(Kernel, 1, H09SelfId)->UsedThisMatch, 1);
			TestEqual(TEXT("无源伤H09防方Other不触发"), FindSource(Kernel, 1, H09OtherId)->UsedThisMatch, 0);
			TestEqual(TEXT("无源伤席0手牌不变"), Kernel.GetZones().GetHandCards(0).Num(), Seat0Hand);
			TestEqual(TEXT("无源伤席1自摸1牌"), Kernel.GetZones().GetHandCards(1).Num(), Seat1Hand + 1);
		}

		// 1B. 自伤（席 0 伤自己）：仅 H02_SELF、H08_SELF、H09_SELF 触发，全部 Other 技能均不触发。
		{
			const FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(
				8851ULL, 8851ULL, { H02SelfId, H02OtherId, H08SelfId, H08OtherId, H09SelfId, H09OtherId }, {}, Skills);
			FHKBattleFlowKernel Kernel;
			FString Err;
			if (!TestTrue(TEXT("自伤开局"), Kernel.TryStart(MakeConfig(Req, true), Err))) { AddError(Err); return false; }
			const int32 Seat0Hand = Kernel.GetZones().GetHandCards(0).Num();
			FHKDamageInput SelfDmg;
			SelfDmg.SourceSeat = 0;
			SelfDmg.TargetSeat = 0;
			SelfDmg.Category = EHKDamageCategory::Strike;
			SelfDmg.BaseAmount = 1;
			uint64 Ev = 0ULL;
			if (!TestTrue(TEXT("自伤执行"), Kernel.TryBeginDamage(SelfDmg, Ev, Err))) { AddError(Err); return false; }
			TestEqual(TEXT("自伤H02_Self触发"), FindSource(Kernel, 0, H02SelfId)->UsedThisMatch, 1);
			TestEqual(TEXT("自伤H02_Other不触发"), FindSource(Kernel, 0, H02OtherId)->UsedThisMatch, 0);
			TestEqual(TEXT("自伤H08_Self触发"), FindSource(Kernel, 0, H08SelfId)->UsedThisMatch, 1);
			TestEqual(TEXT("自伤H08_Other不触发"), FindSource(Kernel, 0, H08OtherId)->UsedThisMatch, 0);
			TestEqual(TEXT("自伤H09_Self触发"), FindSource(Kernel, 0, H09SelfId)->UsedThisMatch, 1);
			TestEqual(TEXT("自伤H09_Other不触发"), FindSource(Kernel, 0, H09OtherId)->UsedThisMatch, 0);
			TestEqual(TEXT("自伤仅扣1血未受Other增伤"), Kernel.FindPlayer(0)->CurrentHp, 3);
			TestEqual(TEXT("自伤H08+H09各摸1张"), Kernel.GetZones().GetHandCards(0).Num(), Seat0Hand + 2);
		}
	}

	// 2. 伤害转移（3 人局）：席 0 伤席 1，席 1 转移至席 2；H08 指向新受伤者席 2 且激活席 2 的 Target 辅印，H09 仅席 2 触发。
	{
		const TCHAR* DealId = TEXT("SK_TR_DEAL");
		const TCHAR* TakeId = TEXT("SK_TR_TAKE");
		TMap<FString, FHeroKillSkillDefinition> Skills;
		Skills.Add(DealId, MakeSkill(DealId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterDealDamage"), TEXT("Self"), 5000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)));
		Skills.Add(TakeId, MakeSkill(TakeId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterTakeDamage"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)));

		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8852ULL, 8852ULL, { DealId }, { TakeId }, Skills);
		FHeroKillSupportSealDefinition TargetBoost = MakeIntSeal(TEXT("SEAL_TR_TGT"), DealId, EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::AddBp, TEXT("BaseProbBp"), 2500);
		TargetBoost.Modifiers[0].Scope = EHeroKillSealBindingScope::Target;
		Req.SupportSealsById.Add(TEXT("SEAL_TR_TGT"), TargetBoost);

		FHKBattleFlowStartConfig Cfg = MakeConfig(Req, true, 3);
		Cfg.SeatProfiles.FindOrAdd(1).bHasDamageTransfer = true;
		// 给席 2 配正式配装（带 TakeId 与 Target 作用域辅印），验证转伤后四角色指向席 2 而非原目标席 1。
		FHKSeatLoadoutConfig Seat2Loadout;
		Seat2Loadout.Mode = EHeroKillLoadoutMode::Demo;
		Seat2Loadout.Hero = Req.Seat1Hero;
		Seat2Loadout.Hero.HeroId = TEXT("HERO_SEAT2");
		Seat2Loadout.Hero.InnateSkillIds = { TakeId };
		Seat2Loadout.Hero.SupportSealSlotCount = 1;
		Seat2Loadout.Slots = { { EHeroKillSealCategory::Support, 0, TEXT("SEAL_TR_TGT"), 1 } };
		Cfg.SeatLoadouts.Add(2, Seat2Loadout);

		FHKBattleFlowKernel Kernel;
		FString Err;
		if (!TestTrue(TEXT("转伤3人局开局"), Kernel.TryStart(Cfg, Err))) { AddError(Err); return false; }
		FHKDamageInput Dmg;
		Dmg.SourceSeat = 0;
		Dmg.TargetSeat = 1;
		Dmg.Category = EHKDamageCategory::IndependentSkill;
		Dmg.BaseAmount = 1;
		Dmg.AllowedTransferTargets = { 2 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("发起可转移伤害"), Kernel.TryBeginDamage(Dmg, Ev, Err))) { AddError(Err); return false; }
		TestTrue(TEXT("进入伤害转移决策"), Kernel.HasOpenRequest() && Kernel.GetOpenFlowRequestKind() == EHKFlowRequestKind::DamageTransferChoice);
		FHKFlowDecisionSubmission TransferSub = Reply(Kernel, true);
		TransferSub.ChosenTargetSeat = 2;
		if (!TestTrue(TEXT("席1转移伤害至席2并完成结算"), Kernel.SubmitDecision(TransferSub, Err) && DeclineAll(Kernel, Err))) { AddError(Err); return false; }

		TestEqual(TEXT("原目标席1未掉血"), Kernel.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("新目标席2掉1血"), Kernel.FindPlayer(2)->CurrentHp, 3);
		TestEqual(TEXT("原目标席1受伤后不触发"), FindSource(Kernel, 1, TakeId)->UsedThisMatch, 0);
		TestEqual(TEXT("最终受伤席2受伤后触发"), FindSource(Kernel, 2, TakeId)->UsedThisMatch, 1);
		const TArray<FHKProbJudgmentRecord>& Recs = Kernel.GetProbabilityRuntime().GetRecords();
		const FHKProbJudgmentRecord* DealRec = Recs.FindByPredicate([&](const FHKProbJudgmentRecord& R) { return R.SourceId == DealId; });
		TestTrue(TEXT("H08激活最终受伤席2的Target作用域辅印(5000+2500=7500)"), DealRec != nullptr && DealRec->FinalThreshold == 7500);
	}

	// 2B. 0 伤反例：H02 减伤将 1 伤压至 0 后不扣血、不发 H08/H09，伤后双方零触发。
	{
		const TCHAR* MitId = TEXT("SK_ZERO_MIT");
		const TCHAR* DealId = TEXT("SK_ZERO_DEAL");
		const TCHAR* TakeId = TEXT("SK_ZERO_TAKE");
		TMap<FString, FHeroKillSkillDefinition> Skills;
		Skills.Add(MitId, MakeSkill(MitId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("BeforeStrikeDamage"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), -1)));
		Skills.Add(DealId, MakeSkill(DealId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterDealDamage"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)));
		Skills.Add(TakeId, MakeSkill(TakeId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterTakeDamage"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)));
		const FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8854ULL, 8854ULL, { DealId }, { MitId, TakeId }, Skills);
		FHKBattleFlowKernel Kernel;
		FString Err;
		if (!TestTrue(TEXT("0伤反例开局"), Kernel.TryStart(MakeConfig(Req, true), Err))) { AddError(Err); return false; }
		FHKDamageInput Dmg;
		Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.Category = EHKDamageCategory::Strike; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("0伤结算"), Kernel.TryBeginDamage(Dmg, Ev, Err))) { AddError(Err); return false; }
		TestEqual(TEXT("0伤防方满血"), Kernel.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("0伤不发H08"), Kernel.CountFactsByMoment(EHKAtomicMoment::H08), 0);
		TestEqual(TEXT("0伤不发H09"), Kernel.CountFactsByMoment(EHKAtomicMoment::H09), 0);
		TestEqual(TEXT("0伤攻方伤后零计次"), FindSource(Kernel, 0, DealId)->UsedThisMatch, 0);
		TestEqual(TEXT("0伤防方伤后零计次"), FindSource(Kernel, 1, TakeId)->UsedThisMatch, 0);
	}

	// 3. A14 杀被完全闪避：攻方与防方均可按四角色触发，旁观席 2 零触发。
	{
		const TCHAR* A14Id = TEXT("SK_A14_DRAW");
		FHeroKillSkillDefinition A14Skill = MakeSkill(A14Id, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterStrikeDefended"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8853ULL, 8853ULL, { A14Id }, { A14Id }, { { A14Id, A14Skill } });
		FHeroKillDeckEntry DodgeEntry;
		DodgeEntry.CardId = TEXT("CARD_DODGE");
		DodgeEntry.Suit = EHeroKillCardSuit::Diamond;
		FHeroKillCardRank::TryCreatePhysical(2, DodgeEntry.Rank);
		DodgeEntry.Count = 2;
		Req.Deck.Entries.Add(DodgeEntry);
		Req.Deck.ExpectedTotalCount += 2;

		FHKBattleFlowStartConfig Cfg = MakeConfig(Req, true, 3);
		FHKSeatLoadoutConfig Seat2Cfg;
		Seat2Cfg.Mode = EHeroKillLoadoutMode::Demo;
		Seat2Cfg.Hero = Req.Seat1Hero;
		Seat2Cfg.Hero.HeroId = TEXT("HERO_BYSTANDER");
		Seat2Cfg.Hero.InnateSkillIds = { A14Id };
		Cfg.SeatLoadouts.Add(2, Seat2Cfg);

		FHKBattleFlowKernel Kernel;
		FString Err;
		if (!TestTrue(TEXT("A14三人局开局"), Kernel.TryStart(Cfg, Err))) { AddError(Err); return false; }
		int32 DodgeId = FindCard(Kernel, 1, TEXT("CARD_DODGE"));
		if (DodgeId == FHeroKillEntityCard::InvalidEntityCardId)
		{
			for (int32 CId : Kernel.GetZones().GetDrawPile())
			{
				if (Kernel.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_DODGE")) { DodgeId = CId; break; }
			}
			TestTrue(TEXT("给席1发闪"), Kernel.TestOnly_MoveCardDirect(DodgeId, FHeroKillCardLocation::MakeHand(1), Err));
		}
		FHKStrikeActionInput StrikeIn;
		StrikeIn.AttackerSeat = 0;
		StrikeIn.BackingCardIds = { FindCard(Kernel, 0, TEXT("CARD_STRIKE")) };
		StrikeIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("出杀待闪"), Kernel.TryBeginStrike(StrikeIn, Ev, Err))) { AddError(Err); return false; }
		FHKFlowDecisionSubmission DodgeSub = Reply(Kernel, true);
		DodgeSub.ChosenEntityCardId = DodgeId;
		if (!TestTrue(TEXT("席1出闪触发A14"), Kernel.SubmitDecision(DodgeSub, Err))) { AddError(Err); return false; }

		TestEqual(TEXT("A14攻方触发1次"), FindSource(Kernel, 0, A14Id)->UsedThisMatch, 1);
		TestEqual(TEXT("A14防方触发1次"), FindSource(Kernel, 1, A14Id)->UsedThisMatch, 1);
		TestEqual(TEXT("A14旁观席2零触发"), FindSource(Kernel, 2, A14Id)->UsedThisMatch, 0);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8NumericConsumptionTest, "HeroKill.M5.R8.Numeric.ConvertStrikeAndActiveTargetZero", HKM5R8Batch1Internal::Flags)
bool FHKM5R8NumericConsumptionTest::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;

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

	FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(
		2514ULL, 2514001ULL, { ConvStrikeId, SimpleDrawId }, {}, { { ConvStrikeId, ConvStrike }, { SimpleDrawId, SimpleDraw } });
	Req.Seat0Hero.SupportSealSlotCount = 2;
	Req.SupportSealsById.Add(TEXT("SEAL_DIST_PLUS"), HKM5R8Batch1Internal::MakeNumericSeal(TEXT("SEAL_DIST_PLUS"), ConvStrikeId, TEXT("Distance"), 1));
	Req.SupportSealsById.Add(TEXT("SEAL_DIST_MINUS"), HKM5R8Batch1Internal::MakeNumericSeal(TEXT("SEAL_DIST_MINUS"), ConvStrikeId, TEXT("Distance"), -1));
	Req.SupportSealsById.Add(TEXT("SEAL_TARGET_ZERO"), HKM5R8Batch1Internal::MakeNumericSeal(TEXT("SEAL_TARGET_ZERO"), SimpleDrawId, TEXT("TargetCount"), -1));
	Req.SupportSealsById.Add(TEXT("SEAL_UNSUP_DIST"), HKM5R8Batch1Internal::MakeNumericSeal(TEXT("SEAL_UNSUP_DIST"), SimpleDrawId, TEXT("Distance"), 1));
	Req.SupportSealsById.Add(TEXT("SEAL_UNREAD_DMG"), HKM5R8Batch1Internal::MakeNumericSeal(TEXT("SEAL_UNREAD_DMG"), SimpleDrawId, TEXT("Damage"), 1));

	FHKBattleFlowStartConfig Cfg = MakeConfig(Req, false);
	FHKCardEquipRuleInfo& HorseRule = Cfg.EquipRulesByCardId.FindOrAdd(TEXT("CARD_HORSE_DEF"));
	HorseRule.bIsEquipment = true;
	HorseRule.Slot = EHeroKillEquipmentSlot::DefensiveHorse;
	HorseRule.DefensiveDistanceDelta = 1;
	FHKCardEquipRuleInfo& WeaponRule = Cfg.EquipRulesByCardId.FindOrAdd(TEXT("CARD_WEAPON_R2"));
	WeaponRule.bIsEquipment = true;
	WeaponRule.Slot = EHeroKillEquipmentSlot::Weapon;
	WeaponRule.AttackRange = 2;
	FHeroKillDeckEntry WeaponEntry;
	WeaponEntry.CardId = TEXT("CARD_WEAPON_R2");
	WeaponEntry.Suit = EHeroKillCardSuit::Spade;
	FHeroKillCardRank::TryCreatePhysical(5, WeaponEntry.Rank);
	WeaponEntry.Count = 1;
	Cfg.Deck.Entries.Add(WeaponEntry);
	Cfg.Deck.ExpectedTotalCount += 1;

	FHKBattleFlowKernel Kernel;
	FString Err;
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

	// 1. 主动技 TargetCount 压零拒绝与卸印恢复。
	TestTrue(TEXT("装TargetCount-1辅印"), EquipSupport(0, TEXT("SEAL_TARGET_ZERO")));
	const TOptional<FHKEffectiveSkill> ResolvedZero = Resolve(Kernel, FindSource(Kernel, 0, SimpleDrawId), 0);
	TestTrue(TEXT("解析出TargetCount=-1"), ResolvedZero.IsSet() && ResolvedZero->Definition.SealTargetCountDelta == -1);
	const int32 HandBeforeZero = Kernel.GetZones().GetHandCards(0).Num();
	const auto DrawsBeforeZero = HKM5R8Batch1Internal::CaptureRngDraws(Kernel);
	TestFalse(TEXT("TargetCount压零拒绝发动"), Kernel.TryActivateActiveSkill(0, SimpleDrawId, {}, 0, Err));
	TestTrue(TEXT("报错指明目标数量修正后无合法目标"), Err.Contains(TEXT("目标数量修正后无合法目标")));
	TestEqual(TEXT("拒绝后手牌不变"), Kernel.GetZones().GetHandCards(0).Num(), HandBeforeZero);
	TestEqual(TEXT("拒绝后计次不变"), FindSource(Kernel, 0, SimpleDrawId)->UsedThisMatch, 0);
	TestEqual(TEXT("拒绝后三流不变"), HKM5R8Batch1Internal::CaptureRngDraws(Kernel), DrawsBeforeZero);

	// 2. 不适用 Distance 与未读 Damage 诊断及原值 1 不变。
	for (const TCHAR* BadSeal : { TEXT("SEAL_UNSUP_DIST"), TEXT("SEAL_UNREAD_DMG") })
	{
		TestTrue(TEXT("装不适用数值辅印"), EquipSupport(1, BadSeal));
		const TArray<FHeroKillSealBindingDiagnostic> Diags = Kernel.GetSeatLoadoutDiagnostics(0);
		TestTrue(TEXT("产出UnsupportedNumericParam诊断"), Diags.ContainsByPredicate([&](const FHeroKillSealBindingDiagnostic& D)
		{
			return D.ModifierId == BadSeal && D.Reason == TEXT("Inactive: UnsupportedNumericParam");
		}));
		const TOptional<FHKEffectiveSkill> DrawEffResolved = Resolve(Kernel, FindSource(Kernel, 0, SimpleDrawId), 0);
		int32 DmgVal = 0;
		TestTrue(TEXT("未读Damage参数保持原值1"),
			DrawEffResolved.IsSet() && DrawEffResolved->Definition.Effects[0].Params.FindChecked(TEXT("Damage")).TryGetInt(DmgVal) && DmgVal == 1);
	}
	TestTrue(TEXT("卸下TargetCount-1与诊断印"), EquipSupport(0, TEXT("")) && EquipSupport(1, TEXT("")));
	TestTrue(TEXT("卸印后简摸恢复合法"), Kernel.TryActivateActiveSkill(0, SimpleDrawId, {}, 0, Err));
	TestEqual(TEXT("卸印恢复摸1牌"), Kernel.GetZones().GetHandCards(0).Num(), HandBeforeZero + 1);

	// 3. 转化杀距离消费：无印超距 -> +1 预检合法不扣牌不扣次（可取消）-> 叠 -1 再超距 -> 支付后失距 -> 卸 -1 真实出杀命中。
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
	const int32 HandBeforePreview = Kernel.GetZones().GetHandCards(0).Num();
	// 意图由调用方持有，取消丢弃草稿。提交仍须使用同一来源及底牌重新预检。
	const auto BeforeIds = Kernel.TestOnly_GetNextIds();
	const auto BeforeStreams = HKM5R8Batch1Internal::CaptureRngDraws(Kernel);
	TOptional<FHKStrikeActionInput> Draft(ConvStrikeIn);
	TestTrue(TEXT("建立合法意图"), Kernel.PreviewStrikeEligibility(Draft.GetValue(), Err));
	Draft.Reset();
	TestTrue(TEXT("取消无残留"), !Draft.IsSet() && !Kernel.HasOpenRequest() && Kernel.TestOnly_GetFrameStackKinds().IsEmpty()
		&& BeforeIds == Kernel.TestOnly_GetNextIds() && BeforeStreams == HKM5R8Batch1Internal::CaptureRngDraws(Kernel));
	Draft = ConvStrikeIn;
	TestTrue(TEXT("同一底牌重新建立意图"), Kernel.PreviewStrikeEligibility(Draft.GetValue(), Err));
	TestEqual(TEXT("预检取消手牌不变"), Kernel.GetZones().GetHandCards(0).Num(), HandBeforePreview);
	TestEqual(TEXT("预检取消转化未扣次"), FindSource(Kernel, 0, ConvStrikeId)->UsedThisMatch, 0);

	TestTrue(TEXT("再叠Distance-1抵消回0"), EquipSupport(1, TEXT("SEAL_DIST_MINUS")));
	TestFalse(TEXT("抵消后预览再次超距被拒"), Kernel.PreviewStrikeEligibility(ConvStrikeIn, Err));
	TestFalse(TEXT("抵消后提交再次超距被拒"), Kernel.TryBeginStrike(Draft.GetValue(), StrikeEv, Err));
	TestEqual(TEXT("抵消被拒仍未扣次"), FindSource(Kernel, 0, ConvStrikeId)->UsedThisMatch, 0);

	// 支付后失距：装备射程2武器，但把武器本身作为转化底牌支付出去 -> 无 Distance+1 时失距拒绝；加回 Distance+1 后仍合法。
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
	TestFalse(TEXT("卸去距离增益后以武器作底牌支付后失距被拒"), Kernel.TryBeginStrike(PayWeaponStrike, StrikeEv, Err));
	TestTrue(TEXT("明确因支付后失距拒绝且三流不变"), Err.Contains(TEXT("支付移出装备后目标超出剩余攻击范围")) && BeforeStreams == HKM5R8Batch1Internal::CaptureRngDraws(Kernel));
	TestEqual(TEXT("支付后失距被拒武器仍在装备槽"), Kernel.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), WeaponId);
	TestEqual(TEXT("支付后失距被拒未扣次"), FindSource(Kernel, 0, ConvStrikeId)->UsedThisMatch, 0);

	// 卸去 Distance-1 保留 Distance+1，真实提交转化杀并命中扣血。
	TestTrue(TEXT("卸下Distance-1"), EquipSupport(1, TEXT("")));
	if (!TestTrue(TEXT("保留Distance+1真实出转化杀命中"), Kernel.TryBeginStrike(PayWeaponStrike, StrikeEv, Err) && DeclineAll(Kernel, Err)))
	{
		AddError(Err);
		return false;
	}
	TestTrue(TEXT("同一武器实际支付，手牌底牌未动"), Kernel.GetZones().FindEntityCard(WeaponId)->Location.Zone == EHeroKillCardZone::DiscardPile
		&& Kernel.GetZones().GetHandCards(0).Contains(ConvStrikeIn.BackingCardIds[0]));
	TestEqual(TEXT("转化杀真实生效后目标掉1血"), Kernel.FindPlayer(1)->CurrentHp, 3);
	TestEqual(TEXT("转化杀真实生效后计次为1"), FindSource(Kernel, 0, ConvStrikeId)->UsedThisMatch, 1);
	return !HasAnyErrors();
}

#endif
