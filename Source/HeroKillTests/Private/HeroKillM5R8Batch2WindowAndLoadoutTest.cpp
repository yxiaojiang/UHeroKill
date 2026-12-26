// 版权与工程归属：HeroKill
// 职责：集中验证 Step M5 第 8 轮第 2 批窗口挂起与配装台账补证（118 统一锚点重验与三类明确失效原因、115 结构化冲突槽回指、116/129/142(D04) 副本收编与 131/132/125 联验）。
// 依赖：HeroKillLoadoutParityFixture.h、HeroKillS27TestFixture.h、Seals/HeroKillSingleHeroLoadout.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行。

#include "Misc/AutomationTest.h"
#include "HeroKillLoadoutParityFixture.h"
#include "HeroKillS27TestFixture.h"
#include "Seals/HeroKillSingleHeroLoadout.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS25TestInternal
{
	FHeroKillBattleStartRequest MakeFourQuadrantRequest(int32 MainProbBp, int32 DefProbBp, int32 DefenderInitHp);
}

namespace HKM5R8Batch2
{
	using namespace HKLoadoutParity;
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	static const TCHAR* const SealSkill = TEXT("SKILL_S24_MAIN");
	static const TCHAR* const MainId = TEXT("MAIN_S24");
	static const TCHAR* const SupportId = TEXT("SUPPORT_S24");

	static FHeroKillSealSlot MainSlot(int32 Index, const TCHAR* Id, int32 Level = 1) { return { EHeroKillSealCategory::Main, Index, Id, Level }; }
	static FHeroKillSealSlot SupportSlot(int32 Index, const TCHAR* Id, int32 Level = 1) { return { EHeroKillSealCategory::Support, Index, Id, Level }; }

	static FHeroKillBattleStartRequest MakeS24StyleRequest(EHeroKillSameNameConflictPolicy Policy)
	{
		FHeroKillSkillDefinition Skill = MakeSkill(SealSkill, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 3000,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Skill.SourceCategory = EHeroKillSkillDefSource::MainSeal;
		Skill.Tags.Add(TEXT("TestSeal"));
		FHeroKillBattleStartRequest Request = HeroKillS21TestInternal::MakeBaseRequest(2401, 2401, {}, {}, { { SealSkill, Skill } });
		Request.Seat0Hero.MainSealSlotCount = 2;
		Request.Seat1Hero.MainSealSlotCount = 1;
		Request.Seat0Hero.SupportSealSlotCount = 2;

		FHeroKillMainSealDefinition Main;
		Main.SealId = MainId;
		Main.DuplicatePolicy = Policy;
		Main.GrantedSkillIds.Add(SealSkill);
		Main.Levels.AddDefaulted_GetRef().Level = 1;
		Request.MainSealsById.Add(MainId, Main);
		Main.SealId = TEXT("MAIN_S24_CONFLICT");
		Main.ExclusiveGroup = TEXT("S24_PARTITION");
		Request.MainSealsById.Add(Main.SealId, Main);
		Main.SealId = TEXT("MAIN_S24_FORBIDDEN");
		Main.ExcludedHeroIds.Add(Request.Seat0Hero.HeroId);
		Request.MainSealsById.Add(Main.SealId, Main);

		FHeroKillSupportSealDefinition Support;
		Support.SealId = SupportId;
		Support.DuplicatePolicy = Policy;
		Support.MaxLevel = 2;
		Support.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealLevelDefinition& Level2 = Support.Levels.AddDefaulted_GetRef();
		Level2.Level = 2;
		Level2.Parameters.Add(TEXT("BaseProbBp"), FHeroKillEffectParamValue::MakeInt(2000));
		FHeroKillSealModifierDefinition& Modifier = Support.Modifiers.AddDefaulted_GetRef();
		Modifier.ModifierId = TEXT("S24_PROB");
		Modifier.Scope = EHeroKillSealBindingScope::OwnerMainSeal;
		Modifier.TargetMainSlotIndex = 0;
		Modifier.TargetSkillTag = TEXT("TestSeal");
		Modifier.Kind = EHeroKillSealModifierKind::Probability;
		Modifier.Op = EHeroKillSealModifierOp::AddBp;
		Modifier.Parameter = TEXT("BaseProbBp");
		Modifier.Value = FHeroKillSealModifierValue::MakeInt(1000);
		Request.SupportSealsById.Add(SupportId, Support);
		Support.SealId = TEXT("SUPPORT_S24_CONFLICT");
		Support.ExclusiveGroup = TEXT("S24_PARTITION");
		Request.SupportSealsById.Add(Support.SealId, Support);
		return Request;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8B2AnchorRevalidationTest, "HeroKill.M5.R8.Batch2.118.AnchorRevalidationReasonsAndCrossSeat", HKM5R8Batch2::Flags)
bool FHKM5R8B2AnchorRevalidationTest::RunTest(const FString& Parameters)
{
	using namespace HKM5R8Batch2;
	FString Err;

	// 1. 出队重验拒绝跨席错锚（OwnerSeat=0 但 AnchorKey 指向席 1），明确记录“来源已不在位”，零扣牌/零计次/零随机流，同窗后续正常执行。
	{
		const TCHAR* SiblingId = TEXT("SKILL_R8_SIBLING_OK");
		FHeroKillSkillDefinition Sibling = MakeSkill(SiblingId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 10000,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Sibling.bAskBeforeRoll = false;
		Sibling.Priority = 1;
		FHeroKillBattleStartRequest Req = MakeS24StyleRequest(EHeroKillSameNameConflictPolicy::Independent);
		Req.SkillsById.Add(SiblingId, Sibling);
		Req.Seat0Hero.InnateSkillIds.Add(SiblingId);
		Req.Seat1Seals = { MainSlot(0, MainId) };

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("跨席错锚对照开局"), K.TryStart(MakeConfig(Req, false), Err))) { AddError(Err); return false; }

		// 注入一个状态活跃但锚点属于席 1 的跨席错锚监听，优先级高于同窗后续技能 Sibling。
		FHKFlowListenerSpec Misbound;
		Misbound.Registration.OwnerSeat = 0;
		Misbound.Registration.SkillId = TEXT("SKILL_R8_MISBOUND_ANCHOR");
		Misbound.Registration.HandlerId = TEXT("H_R8_MISBOUND");
		Misbound.Registration.Category = EHKSourceCategory::MainSeal;
		Misbound.Registration.Channel = EHKSourceChannel::EventListener;
		Misbound.Registration.AnchorKey = TEXT("Loadout:1:MainSlot:0:MAIN_S24");
		Misbound.Registration.ListenMoment = EHKAtomicMoment::T04;
		Misbound.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		Misbound.Registration.Priority = 20;
		Misbound.Action = EHKFlowListenerAction::DrawCards;
		Misbound.IntParam = 2;
		Misbound.bAskConfirm = false;
		uint64 MisboundId = 0ULL;
		if (!TestTrue(TEXT("注入跨席错锚监听"), K.TestOnly_AddListener(Misbound, MisboundId, Err))) { AddError(Err); return false; }

		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		const uint64 DrawsBefore = SkillDraws(K);
		if (!TestTrue(TEXT("推进进入阶段开始窗"), K.TryAdvancePhase(Err))) { AddError(Err); return false; }
		const FHKSourceInstance* MisInst = K.GetRegistry().FindInstance(MisboundId);
		const FHKSourceInstance* SibInst = FindSource(K, 0, SiblingId);
		TestTrue(TEXT("跨席错锚零计次"), MisInst && MisInst->UsedThisMatch == 0);
		TestTrue(TEXT("跨席错锚出队记录来源已不在位"), LogHas(K, TEXT("SKILL_R8_MISBOUND_ANCHOR"), TEXT("来源已不在位")));
		TestTrue(TEXT("同窗后续正常执行且计次 1"), SibInst && SibInst->UsedThisMatch == 1);
		TestEqual(TEXT("手牌仅增加同窗后续摸牌 1 张（错锚零副作用）"), K.GetZones().GetHandCards(0).Num(), HandBefore + 1);
		TestEqual(TEXT("随机流未因错锚额外消耗"), SkillDraws(K), DrawsBefore);
	}

	// 2. 确认提交与费用子树恢复：分别核验“来源已被封锁”与“次数额度已耗尽”明确日志，且同窗后续正常执行。
	{
		const TCHAR* SkillAId = TEXT("SKILL_R8_COST_LOCK");
		const TCHAR* SkillBId = TEXT("SKILL_R8_NEXT_OK");
		FHeroKillSkillDefinition SkillA = MakeSkill(SkillAId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 10000,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
		SkillA.bAskBeforeRoll = true;
		SkillA.Cost.DiscardCount = SkillA.CostDiscardCount = 1;
		SkillA.Priority = 10;
		FHeroKillSkillDefinition SkillB = MakeSkill(SkillBId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 10000,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		SkillB.bAskBeforeRoll = false;
		SkillB.Priority = 1;

		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2818ULL, 2818001ULL, { SkillAId, SkillBId }, {}, {
			{ SkillAId, SkillA },
			{ SkillBId, SkillB } });
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("费用子树封锁对照开局"), K.TryStart(MakeConfig(Req, false), Err))) { AddError(Err); return false; }

		FHKFlowListenerSpec SuspendSpec;
		SuspendSpec.Registration.OwnerSeat = 1;
		SuspendSpec.Registration.SkillId = TEXT("PROBE_R8_C09");
		SuspendSpec.Registration.HandlerId = TEXT("H_PROBE_R8_C09");
		SuspendSpec.Registration.Channel = EHKSourceChannel::EventListener;
		SuspendSpec.Registration.ListenMoment = EHKAtomicMoment::C09;
		SuspendSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		SuspendSpec.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		SuspendSpec.bAskConfirm = true;
		uint64 ProbeId = 0ULL;
		if (!TestTrue(TEXT("注册 C09 挂起探针"), K.TestOnly_AddListener(SuspendSpec, ProbeId, Err))) { AddError(Err); return false; }

		if (!TestTrue(TEXT("进入 SkillA 确认"), AdvanceToSkillAsk(K, Err))) return false;
		const FHKSourceInstance* SrcA = FindSource(K, 0, SkillAId);
		const int32 CostCard = K.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("支付费用进入 C09 子窗"), K.SubmitDecision(Reply(K, true, { CostCard }), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("费用子树期间封锁 SkillA"), K.TryDisableSourceByToken(SrcA->SourceInstanceId, TEXT("LOCK_R8_B2"), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("关闭 C09 子窗恢复父窗"), K.SubmitDecision(Reply(K, false), Err))) { AddError(Err); return false; }
		TestTrue(TEXT("费用恢复日志明确记录来源已被封锁"), LogHas(K, SkillAId, TEXT("来源已被封锁")));
		TestEqual(TEXT("SkillA 零计次"), FindSource(K, 0, SkillAId)->UsedThisMatch, 0);
		TestEqual(TEXT("同窗后续 SkillB 正常计次 1"), FindSource(K, 0, SkillBId)->UsedThisMatch, 1);
	}

	// 3. 确认前次数额度被耗尽（将限次辅印压到 0），确认提交零扣牌、零计次、零随机流，明确记录“次数额度已耗尽”，同窗后续正常执行。
	{
		const TCHAR* SkillAId = TEXT("SKILL_R8_QUOTA_A");
		const TCHAR* SkillBId = TEXT("SKILL_R8_QUOTA_B");
		FHeroKillSkillDefinition SkillA = MakeSkill(SkillAId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 10000,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
		SkillA.LimitPerTurn = 1;
		SkillA.Cost.DiscardCount = SkillA.CostDiscardCount = 1;
		SkillA.Priority = 10;
		FHeroKillSkillDefinition SkillB = MakeSkill(SkillBId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 10000,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		SkillB.bAskBeforeRoll = false;
		SkillB.Priority = 1;

		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2819ULL, 2819001ULL, { SkillAId, SkillBId }, {}, {
			{ SkillAId, SkillA },
			{ SkillBId, SkillB } });
		Req.Seat0Hero.SupportSealSlotCount = 1;
		FHeroKillSupportSealDefinition ZeroLimit = MakeIntSeal(TEXT("SUP_R8_ZERO_LIMIT"), SkillAId,
			EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("LimitPerTurn"), -1);
		Req.SupportSealsById.Add(ZeroLimit.SealId, ZeroLimit);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("确认前额度耗尽对照开局"), K.TryStart(MakeConfig(Req, false), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("进入 SkillA 确认"), AdvanceToSkillAsk(K, Err))) return false;
		const TArray<int32> HandBefore = K.GetZones().GetHandCards(0);
		const uint64 DrawsBefore = SkillDraws(K);
		if (!TestTrue(TEXT("确认前装入减限次辅印使额度耗尽"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, TEXT("SUP_R8_ZERO_LIMIT")), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("带有效费用牌提交旧确认正常跳过"), K.SubmitDecision(Reply(K, true, { HandBefore[0] }), Err))) { AddError(Err); return false; }
		TestTrue(TEXT("确认日志明确记录次数额度已耗尽"), LogHas(K, SkillAId, TEXT("次数额度已耗尽")));
		TestEqual(TEXT("SkillA 零计次"), FindSource(K, 0, SkillAId)->UsedThisMatch, 0);
		TestEqual(TEXT("SkillA 零随机流消耗"), SkillDraws(K), DrawsBefore);
		TestEqual(TEXT("SkillA 零扣牌且同窗后续 SkillB 正常摸 1 张"), K.GetZones().GetHandCards(0).Num(), HandBefore.Num() + 1);
		TestEqual(TEXT("同窗后续 SkillB 正常计次 1"), FindSource(K, 0, SkillBId)->UsedThisMatch, 1);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8B2StructuredSlotErrorTest, "HeroKill.M5.R8.Batch2.115.StructuredSlotErrorAndPreviewParity", HKM5R8Batch2::Flags)
bool FHKM5R8B2StructuredSlotErrorTest::RunTest(const FString& Parameters)
{
	using namespace HKM5R8Batch2;
	FString Err;
	FHeroKillBattleStartRequest Req = MakeS24StyleRequest(EHeroKillSameNameConflictPolicy::Reject);
	Req.Seat0Seals = { SupportSlot(0, TEXT("SUPPORT_S24_CONFLICT")) };

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("冲突槽回指开局"), K.TryStart(MakeConfig(Req, false), Err))) { AddError(Err); return false; }

	const auto PreviewSingle = [&](const TArray<FHeroKillSealSlot>& CandidateSlots)
	{
		FHeroKillSingleHeroLoadoutInput In;
		In.Mode = EHeroKillLoadoutMode::Demo;
		In.Hero = &Req.Seat0Hero;
		In.Slots = CandidateSlots;
		In.CardsById = &Req.CardsById;
		In.SkillsById = &Req.SkillsById;
		In.MainSealsById = &Req.MainSealsById;
		In.SupportSealsById = &Req.SupportSealsById;
		return FHeroKillSingleHeroLoadoutValidator::Validate(In);
	};

	const FHeroKillSealSlot ConflictMain = MainSlot(0, TEXT("MAIN_S24_CONFLICT"));
	const FHeroKillSingleHeroLoadoutResult PreviewRes = PreviewSingle({ SupportSlot(0, TEXT("SUPPORT_S24_CONFLICT")), ConflictMain });
	FHeroKillSealSlotError SlotErr;
	TestFalse(TEXT("结构化重载拒绝互斥主印"), K.TrySetSeatLoadoutSlot(0, ConflictMain, SlotErr));
	TestFalse(TEXT("FString 重载委托同样拒绝"), K.TrySetSeatLoadoutSlot(0, ConflictMain, Err));
	TestEqual(TEXT("FString 与结构化重载报错一致"), Err, SlotErr.Reason);
	if (TestTrue(TEXT("单将预览与运行时均携带冲突槽回指"), PreviewRes.SlotIssues.Num() > 0 && PreviewRes.SlotIssues[0].ConflictingSlot.IsSet() && SlotErr.ConflictingSlot.IsSet()))
	{
		TestEqual(TEXT("冲突槽类别与单将预览一致"), SlotErr.ConflictingSlot->Category, PreviewRes.SlotIssues[0].ConflictingSlot->Category);
		TestEqual(TEXT("冲突槽序号与单将预览一致"), SlotErr.ConflictingSlot->SlotIndex, PreviewRes.SlotIssues[0].ConflictingSlot->SlotIndex);
		TestEqual(TEXT("冲突槽印 ID 与单将预览一致"), SlotErr.ConflictingSlot->SealId, PreviewRes.SlotIssues[0].ConflictingSlot->SealId);
	}

	// 校验 MissingSeal 与 InvalidLevel 同样零副作用拒绝并返回结构化错误。
	FHeroKillSealSlotError MissingErr;
	TestFalse(TEXT("缺失印定义拒绝"), K.TrySetSeatLoadoutSlot(0, MainSlot(0, TEXT("MAIN_NOT_EXIST")), MissingErr));
	TestFalse(TEXT("缺失印返回具体原因"), MissingErr.Reason.IsEmpty());
	FHeroKillSealSlotError LevelErr;
	TestFalse(TEXT("越界等级拒绝"), K.TrySetSeatLoadoutSlot(0, MainSlot(0, MainId, 9), LevelErr));
	TestTrue(TEXT("越界等级报错含等级"), LevelErr.Reason.Contains(TEXT("等级")));
	TestEqual(TEXT("全部拒绝后原槽位不变"), K.GetLoadoutRuntime().FindSeat(0)->Slots.Num(), 1);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8B2DuplicateConsolidatedTest, "HeroKill.M5.R8.Batch2.116.DuplicatePoliciesConsolidated", HKM5R8Batch2::Flags)
bool FHKM5R8B2DuplicateConsolidatedTest::RunTest(const FString& Parameters)
{
	using namespace HKM5R8Batch2;
	using Policy = EHeroKillSameNameConflictPolicy;
	for (const Policy P : { Policy::Reject, Policy::Merge, Policy::Independent })
	{
		FHeroKillBattleStartRequest Req = MakeS24StyleRequest(P);
		Req.Seat0Seals = { MainSlot(0, MainId), SupportSlot(0, SupportId) };
		FHKBattleFlowKernel K;
		FString Err;
		if (!TestTrue(TEXT("同名策略开局"), K.TryStart(MakeConfig(Req, false), Err))) { AddError(Err); return false; }
		const uint64 Id = FindSource(K, 0, SealSkill)->SourceInstanceId;
		TestEqual(TEXT("双主槽策略"), K.TrySetSeatLoadoutSlot(0, MainSlot(1, MainId), Err), P != Policy::Reject);
		TestEqual(TEXT("双辅槽策略"), K.TrySetSeatLoadoutSlot(0, SupportSlot(1, SupportId, 2), Err), P != Policy::Reject);
		const TOptional<FHKEffectiveSkill> Eff = Resolve(K, K.GetRegistry().FindInstance(Id), 0);
		TestTrue(TEXT("修正数量按策略区分"), Eff.IsSet() && Eff->ProbModifiers.Num() == (P == Policy::Independent ? 2 : 1));
		TestEqual(TEXT("实例数量按策略区分"), K.GetLoadoutRuntime().GetSkills().Num(), P == Policy::Independent ? 2 : 1);
		for (int32 Guard = 0; Guard < 12 && !K.HasOpenRequest(); ++Guard)
		{
			if (!K.TryAdvancePhase(Err)) { AddError(Err); return false; }
		}
		if (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillOrder)
		{
			FHKFlowDecisionSubmission Order = Reply(K, true);
			for (const FHKRequestOption& Opt : K.GetOpenRequest().Options) { Order.OrderedTokens.Add(Opt.OpaqueToken); }
			if (!K.SubmitDecision(Order, Err)) { AddError(Err); return false; }
		}
		if (!TestTrue(TEXT("确认发动一次"), AdvanceToSkillAsk(K, Err) && K.SubmitDecision(Reply(K, true), Err))) { AddError(Err); return false; }
		TestTrue(TEXT("卸下另一主槽"), K.TrySetSeatLoadoutSlot(0, MainSlot(1, TEXT("")), Err));
		const FHKSourceInstance* Inst = K.GetRegistry().FindInstance(Id);
		TestTrue(TEXT("原实例仍在位且保留计次 1"), Inst && Inst->bActive && Inst->UsedThisTurn == 1);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8B2EdgesConsolidatedTest, "HeroKill.M5.R8.Batch2.129.EdgesConsolidated", HKM5R8Batch2::Flags)
bool FHKM5R8B2EdgesConsolidatedTest::RunTest(const FString& Parameters)
{
	using namespace HKM5R8Batch2;
	using namespace HeroKillS21TestInternal;
	const TCHAR* SkillId = TEXT("SKILL_S25_EDGE");
	const TCHAR* ZeroLimitSealId = TEXT("SUPPORT_S25_ZERO_LIMIT");
	const TCHAR* FreeCostSealId = TEXT("SUPPORT_S25_FREE_COST");

	FHeroKillSkillDefinition Skill = MakeSkill(SkillId, EHeroKillSkillTriggerMode::Active, TEXT("ActivePlayPhase"), TEXT("Self"), 10000,
		MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Skill.LimitPerTurn = 1;
	Skill.Cost.DiscardCount = Skill.CostDiscardCount = 1;
	FHeroKillBattleStartRequest Request = MakeBaseRequest(2503ULL, 2503001ULL, { SkillId }, {}, { { SkillId, Skill } });
	Request.Seat0Hero.SupportSealSlotCount = 2;

	Request.SupportSealsById.Add(ZeroLimitSealId, MakeIntSeal(TEXT("EDGE_LIMIT_MINUS"), SkillId,
		EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("LimitPerTurn"), -2));
	Request.SupportSealsById.FindChecked(ZeroLimitSealId).SealId = ZeroLimitSealId;

	FHeroKillSupportSealDefinition FreeCostSeal;
	FreeCostSeal.SealId = FreeCostSealId;
	FreeCostSeal.Levels.AddDefaulted_GetRef().Level = 1;
	FreeCostSeal.Modifiers.Add(MakeIntSeal(TEXT("EDGE_COST_MINUS"), SkillId, EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("DiscardCount"), -3).Modifiers[0]);
	FreeCostSeal.Modifiers.Add(MakeIntSeal(TEXT("EDGE_DRAW_CLAMP"), SkillId, EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("DrawCount"), -5).Modifiers[0]);
	AddSubEffect(FreeCostSeal, TEXT("EDGE_WRONG_TIMING_SUB"), SkillId, TEXT("AfterTakeDamage"), MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 3));
	Request.SupportSealsById.Add(FreeCostSealId, FreeCostSeal);
	Request.Seat0Seals = { SupportSlot(0, ZeroLimitSealId) };

	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("边界用例开局"), K.TryStart(MakeConfig(Request, false), Err)) || !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(K, Err))) { AddError(Err); return false; }
	const TArray<int32> Hand = K.GetZones().GetHandCards(0);
	TestFalse(TEXT("限次减零按耗尽拒绝"), K.TryActivateActiveSkill(0, SkillId, { Hand[0] }, 0, Err));
	TestTrue(TEXT("拒绝原因为耗尽"), Err.Contains(TEXT("耗尽")) || Err.Contains(TEXT("用尽")));
	TestTrue(TEXT("拒绝后手牌零变更"), K.GetZones().GetHandCards(0) == Hand);
	TestTrue(TEXT("换入免返截零辅印"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, FreeCostSealId), Err));
	if (!TestTrue(TEXT("零费提交成功"), K.TryActivateActiveSkill(0, SkillId, {}, 0, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("摸牌截零手牌不变"), K.GetZones().GetHandCards(0) == Hand);
	TestEqual(TEXT("只计次一次"), FindSource(K, 0, SkillId)->UsedThisTurn, 1);
	TestEqual(TEXT("错时点追加子效果不执行"), LogLines(K, TEXT(":Appended=")).Num(), 0);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8B2GlobalAndD04Test, "HeroKill.M5.R8.Batch2.142D04.GlobalAndOfficialRuntimeParity", HKM5R8Batch2::Flags)
bool FHKM5R8B2GlobalAndD04Test::RunTest(const FString& Parameters)
{
	using namespace HKM5R8Batch2;
	using namespace HeroKillS27TestInternal;
	FString Err;

	// 1. Global 无源（1 条 TargetSkillMissing 诊断）与补 MSEAL_B（0 条诊断）常驻对照。
	{
		FHeroKillGameDataSnapshot ScopeSnap = MakeS27Snapshot();
		ScopeSnap.SkillsById.FindChecked(TEXT("SKILL_INNATE_A")).ListenTiming = TEXT("OnPhaseStart");
		FHeroKillSupportSealDefinition GlobalSup = *ScopeSnap.SupportSealsById.Find(TEXT("SSEAL_ORPHAN"));
		GlobalSup.SealId = TEXT("SSEAL_GLOBAL_NO_SRC");
		GlobalSup.Modifiers[0].Scope = EHeroKillSealBindingScope::Global;
		GlobalSup.Modifiers[0].Kind = EHeroKillSealModifierKind::Probability;
		GlobalSup.Modifiers[0].TargetSkillId = TEXT("SKILL_MAIN_B");
		ScopeSnap.SupportSealsById.Add(GlobalSup.SealId, GlobalSup);
		const TArray<FHeroKillSealSlot> GlobalSlots = { SupportSlot(0, TEXT("SSEAL_GLOBAL_NO_SRC")) };

		for (int32 CaseIdx = 0; CaseIdx < 2; ++CaseIdx)
		{
			TArray<FHeroKillSealSlot> Slots = GlobalSlots;
			if (CaseIdx == 1) { Slots.Add(MainSlot(0, TEXT("MSEAL_B"))); }
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("Global 诊断对照开局"), K.TryStart(MakeConfig(MakeS27BattleRequest(ScopeSnap, EHeroKillLoadoutMode::Official, 2 + CaseIdx, 1, Slots), false), Err))) { AddError(Err); return false; }
			const auto Diags = K.GetSeatLoadoutDiagnostics(0);
			TestEqual(TEXT("Global 无源 1 条、补 MSEAL_B 后 0 条"), Diags.Num(), 1 - CaseIdx);
			if (CaseIdx == 0 && Diags.Num() == 1)
			{
				TestEqual(TEXT("运行期 Global 无源诊断为 TargetSkillMissing"), Diags[0].Reason, FString(TEXT("Inactive: TargetSkillMissing")));
			}
		}
	}

	// 2. 125 四象限联验闭环（确认与 D04 运行期同口径全通）。
	{
		FHKBattleFlowKernel K;
		FHeroKillBattleStartRequest Req = HeroKillS25TestInternal::MakeFourQuadrantRequest(9999, 9999, 4);
		if (!TestTrue(TEXT("125 四象限联验开局"), K.TryStart(MakeConfig(Req, false), Err)) || !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(K, Err))) { AddError(Err); return false; }
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.BackingCardIds = { FindCard(K, 0, TEXT("CARD_STRIKE")) };
		Strike.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("四象限实杀结算"), K.TryBeginStrike(Strike, Ev, Err) && DeclineAll(K, Err))) { AddError(Err); return false; }
		TestEqual(TEXT("攻防均成：2-1=1 伤后防方余血 3"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("伤后攻方自摸 1 张"), K.GetZones().GetHandCards(0).Num(), HandBefore);
		TestEqual(TEXT("三来源自然分母为 3"), SumFunnel(K).NaturalJudgments, 3LL);
	}
	return !HasAnyErrors();
}

#endif
