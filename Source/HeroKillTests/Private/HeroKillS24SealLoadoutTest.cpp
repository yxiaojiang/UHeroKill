// 版权与工程归属：HeroKill
// 职责：覆盖 Step 24 印槽原子校验、运行时绑定/诊断、同名策略隔离、目标范围、确认时主印等级锁定与稳定修正键（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，7 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS24KernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	static const TCHAR* SealSkill = TEXT("SKILL_S24_MAIN");
	static const TCHAR* MainId = TEXT("MAIN_S24");
	static const TCHAR* SupportId = TEXT("SUPPORT_S24");

	static FHKLoadoutTestRequest MakeSealRequest(EHeroKillSameNameConflictPolicy Policy)
	{
		FHeroKillSkillDefinition Skill = HKLoadoutParity::MakeSkill(
			SealSkill, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 3000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Skill.SourceCategory = EHeroKillSkillDefSource::MainSeal;
		Skill.Tags.Add(TEXT("TestSeal"));

		FHKLoadoutTestRequest Request = HeroKillS21TestInternal::MakeBaseRequest(2401ULL, 2401ULL, {}, {}, { { SealSkill, Skill } });
		Request.Seat0Hero.MainSealSlotCount = 2;
		Request.Seat1Hero.MainSealSlotCount = 1;
		Request.Seat0Hero.SupportSealSlotCount = 2;

		FHeroKillMainSealDefinition Main;
		Main.SealId = MainId; Main.DuplicatePolicy = Policy; Main.GrantedSkillIds.Add(SealSkill);
		Main.MaxLevel = 2;
		Main.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealLevelDefinition& M2 = Main.Levels.AddDefaulted_GetRef();
		M2.Level = 2;
		M2.Parameters.Add(TEXT("BaseProbBp"), FHeroKillEffectParamValue::MakeInt(6000));
		M2.Parameters.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(2));
		Request.MainSealsById.Add(MainId, Main);

		FHeroKillMainSealDefinition Conflict = Main;
		Conflict.SealId = TEXT("MAIN_S24_CONFLICT"); Conflict.ExclusiveGroup = TEXT("S24_PARTITION");
		Request.MainSealsById.Add(Conflict.SealId, Conflict);

		FHeroKillMainSealDefinition Forbidden = Main;
		Forbidden.SealId = TEXT("MAIN_S24_FORBIDDEN"); Forbidden.ExcludedHeroIds.Add(Request.Seat0Hero.HeroId);
		Request.MainSealsById.Add(Forbidden.SealId, Forbidden);

		FHeroKillSupportSealDefinition Support;
		Support.SealId = SupportId; Support.DuplicatePolicy = Policy; Support.MaxLevel = 2;
		Support.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealLevelDefinition& L2 = Support.Levels.AddDefaulted_GetRef();
		L2.Level = 2;
		L2.Parameters.Add(TEXT("BaseProbBp"), FHeroKillEffectParamValue::MakeInt(2000));
		FHeroKillSealModifierDefinition& Mod = Support.Modifiers.AddDefaulted_GetRef();
		Mod.ModifierId = TEXT("S24_PROB");
		Mod.Scope = EHeroKillSealBindingScope::OwnerMainSeal;
		Mod.TargetMainSlotIndex = 0;
		Mod.TargetSkillTag = TEXT("TestSeal");
		Mod.Kind = EHeroKillSealModifierKind::Probability;
		Mod.Op = EHeroKillSealModifierOp::AddBp;
		Mod.Parameter = TEXT("BaseProbBp");
		Mod.Value = FHeroKillSealModifierValue::MakeInt(1000);
		Request.SupportSealsById.Add(SupportId, Support);

		FHeroKillSupportSealDefinition SupConf = Support;
		SupConf.SealId = TEXT("SUPPORT_S24_CONFLICT"); SupConf.ExclusiveGroup = TEXT("S24_PARTITION");
		Request.SupportSealsById.Add(SupConf.SealId, SupConf);
		return Request;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealBindingsTest, "HeroKill.S24.Seals.AtomicSlotsBindingsAndLevel", HeroKillS24KernelTests::Flags)
bool FHeroKillS24SealBindingsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS24KernelTests;
	FHKLoadoutTestRequest Req = MakeSealRequest(EHeroKillSameNameConflictPolicy::Reject);
	Req.Seat0Seals.Add({ EHeroKillSealCategory::Support, 0, TEXT("SUPPORT_S24_CONFLICT"), 1 });
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("孤儿辅印随方案入局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	const auto IsAlive = [&K](int32 Seat) { return K.FindPlayer(Seat) && K.FindPlayer(Seat)->bAlive; };
	const auto EvalProb = [&](const TOptional<FHKEffectiveSkill>& Eff, FString* OutLog = nullptr) -> int32
	{
		if (!Eff.IsSet()) return -1;
		FHeroKillProbPipelineResult Res; FString PErr;
		if (!FHeroKillProbPipeline::TryEvaluate(Eff->Definition.BaseProbBp, Eff->ProbModifiers, Res, PErr)) return -1;
		if (OutLog) *OutLog = FString::Join(Res.Log, TEXT(" "));
		return Res.Final;
	};
	const auto Diags = K.GetLoadoutRuntime().GetBindingDiagnostics(0, 0, K.GetRegistry(), IsAlive);
	TestEqual(TEXT("目标缺失产生 1 条孤儿诊断"), Diags.Num(), 1);
	if (Diags.Num() == 1)
	{
		TestEqual(TEXT("孤儿诊断槽位类别为辅印"), Diags[0].Slot.Category, EHeroKillSealCategory::Support);
		TestEqual(TEXT("孤儿诊断槽位编号为 0"), Diags[0].Slot.SlotIndex, 0);
		TestEqual(TEXT("孤儿诊断印标识匹配"), Diags[0].Slot.SealId, FString(TEXT("SUPPORT_S24_CONFLICT")));
		TestEqual(TEXT("孤儿诊断原因一致"), Diags[0].Reason, FString(TEXT("Inactive: TargetSkillMissing")));
	}

	TestFalse(TEXT("超容量槽位拒绝"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 2, MainId, 1 }, Err));
	TestFalse(TEXT("错类别拒绝"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 1, MainId, 1 }, Err));
	TestFalse(TEXT("超等级拒绝"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, MainId, 3 }, Err));
	TestFalse(TEXT("禁用英雄主印拒绝"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, TEXT("MAIN_S24_FORBIDDEN"), 1 }, Err));
	FHeroKillSealSlotError ConflictErr;
	TestFalse(TEXT("互斥组主印拒绝"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, TEXT("MAIN_S24_CONFLICT"), 1 }, ConflictErr));
	TestTrue(TEXT("互斥失败回指原冲突辅槽 0"), ConflictErr.ConflictingSlot.IsSet()
		&& ConflictErr.ConflictingSlot->Category == EHeroKillSealCategory::Support
		&& ConflictErr.ConflictingSlot->SlotIndex == 0
		&& ConflictErr.ConflictingSlot->SealId == TEXT("SUPPORT_S24_CONFLICT"));

	if (!TestTrue(TEXT("装主印后辅印自动绑定"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, MainId, 1 }, Err))) return false;
	TestTrue(TEXT("绑定后清除孤儿诊断"), K.GetLoadoutRuntime().GetBindingDiagnostics(0, 0, K.GetRegistry(), IsAlive).IsEmpty());
	const FHKSourceInstance* Src = HKLoadoutParity::FindSource(K, 0, SealSkill, 0);
	if (!TestNotNull(TEXT("主印来源已注册"), Src)) return false;

	TestTrue(TEXT("辅印换 1 级"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, SupportId, 1 }, Err));
	TestEqual(TEXT("1 级阈值 3000+1000=4000"), EvalProb(HKLoadoutParity::Resolve(K, HKLoadoutParity::FindSource(K, 0, SealSkill, 0), 0)), 4000);
	TestTrue(TEXT("辅印换 2 级"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, SupportId, 2 }, Err));
	TestEqual(TEXT("2 级阈值 3000+2000=5000"), EvalProb(HKLoadoutParity::Resolve(K, HKLoadoutParity::FindSource(K, 0, SealSkill, 0), 0)), 5000);
	// 确认后锁定概率日志保留辅印修正来源，后续卸印不改写历史记录
	if (!TestTrue(TEXT("推进至主印技能确认"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("确认发动并锁定修正日志"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	if (TestEqual(TEXT("产生 1 条锁定概率记录"), K.GetProbabilityRuntime().GetRecords().Num(), 1))
	{
		const auto& LockedRec = K.GetProbabilityRuntime().GetRecords()[0];
		TestEqual(TEXT("锁定阈值 5000"), LockedRec.FinalThreshold, 5000);
		TestTrue(TEXT("锁定修正流水包含辅印修正来源 S24_PROB"), FString::Join(LockedRec.LockedModifierLog, TEXT(" ")).Contains(TEXT("S24_PROB")));
	}

	TestTrue(TEXT("卸主印恢复孤儿诊断"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, FString(), 1 }, Err));
	TestEqual(TEXT("恢复 1 条孤儿诊断"), K.GetLoadoutRuntime().GetBindingDiagnostics(0, 0, K.GetRegistry(), IsAlive).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealAnchorsTest, "HeroKill.S24.Seals.MainSourceDequeueAndConfirm", HeroKillS24KernelTests::Flags)
bool FHeroKillS24SealAnchorsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS24KernelTests;
	FHKLoadoutTestRequest Req = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	Req.SkillsById.FindChecked(SealSkill).Cost.DiscardCount = 1;
	Req.SkillsById.FindChecked(SealSkill).CostDiscardCount = 1;
	Req.Seat0Seals.Add({ EHeroKillSealCategory::Main, 0, MainId, 1 });
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("主印入局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	if (!TestTrue(TEXT("推进至主印技能确认"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	// 挂起期间：另装同名他槽与他席，并替换原主槽；原请求再提交须因“来源已不在位”安全跳过且零随机消耗
	TestTrue(TEXT("同席主槽 1 装同名"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 1, MainId, 1 }, Err));
	TestTrue(TEXT("他席装同名"), K.TrySetSeatLoadoutSlot(1, { EHeroKillSealCategory::Main, 0, MainId, 1 }, Err));
	TestTrue(TEXT("替换原主槽 0"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, TEXT("MAIN_S24_CONFLICT"), 1 }, Err));
	const TArray<int32> HandBefore = K.GetZones().GetHandCards(0);
	const uint64 Draws0 = HKLoadoutParity::SkillDraws(K);
	FHKFlowDecisionSubmission StaleConfirm = HKLoadoutParity::Reply(K, true, !HandBefore.IsEmpty() ? TArray<int32>{ HandBefore[0] } : TArray<int32>{});
	TestTrue(TEXT("存在可用于支付的费用牌"), !HandBefore.IsEmpty());
	TestTrue(TEXT("带有效费用牌确认旧请求仍安全跳过"), K.SubmitDecision(StaleConfirm, Err));
	TestEqual(TEXT("旧请求失效时手牌零变更"), K.GetZones().GetHandCards(0), HandBefore);
	TestEqual(TEXT("旧请求跳过零随机消耗"), HKLoadoutParity::SkillDraws(K), Draws0);
	TestTrue(TEXT("不同锚点不接管"), K.GetProbabilityRuntime().GetRecords().IsEmpty());
	TestEqual(TEXT("新槽未扣次"), HKLoadoutParity::FindSource(K, 0, SealSkill, 1)->UsedThisMatch, 0);
	TestEqual(TEXT("他席未扣次"), HKLoadoutParity::FindSource(K, 1, SealSkill, 0)->UsedThisMatch, 0);
	TestTrue(TEXT("取消日志记录来源已不在位"), K.GetExecutionLog().ContainsByPredicate([](const FString& Line)
	{
		return (Line.Contains(TEXT("ListenerSkipped:")) || Line.Contains(TEXT("LoadoutSkillCancelled:")))
			&& Line.Contains(TEXT("来源已不在位"));
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealDuplicatePolicyTest, "HeroKill.S24.Seals.DuplicatePoliciesAndIsolation", HeroKillS24KernelTests::Flags)
bool FHeroKillS24SealDuplicatePolicyTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS24KernelTests;
	FString Err;
	// 1. Reject 拒绝同席双装
	{
		FHKLoadoutTestRequest Req = MakeSealRequest(EHeroKillSameNameConflictPolicy::Reject);
		Req.Seat0Seals = { { EHeroKillSealCategory::Main, 0, MainId, 1 }, { EHeroKillSealCategory::Main, 1, MainId, 1 } };
		FHKBattleFlowKernel K;
		TestFalse(TEXT("Reject 策略拒绝同席同名双主印"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err));
	}
	// 2. Independent 同席双装独立两实例
	{
		FHKLoadoutTestRequest Req = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
		Req.Seat0Seals = { { EHeroKillSealCategory::Main, 0, MainId, 1 }, { EHeroKillSealCategory::Main, 1, MainId, 1 } };
		FHKBattleFlowKernel K;
		TestTrue(TEXT("Independent 策略允许双主印"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err));
		const FHKSourceInstance* S0 = HKLoadoutParity::FindSource(K, 0, SealSkill, 0);
		const FHKSourceInstance* S1 = HKLoadoutParity::FindSource(K, 0, SealSkill, 1);
		TestTrue(TEXT("独立两实例 ID 不同"), S0 && S1 && S0->SourceInstanceId != S1->SourceInstanceId);
		// 补证 116：独立双槽先耗用槽 0 一次再卸除槽 0，槽 1 保持原实例且独立计次保留
		const uint64 Id0 = S0->SourceInstanceId;
		const uint64 Id1 = S1->SourceInstanceId;
		for (int32 Guard = 0; Guard < 12 && !K.HasOpenRequest(); ++Guard) { if (!K.TryAdvancePhase(Err)) return false; }
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillOrder)
		{
			TArray<uint64> Tokens;
			for (const auto& O : K.GetOpenRequest().Options) Tokens.Add(O.OpaqueToken);
			auto Ord = HKLoadoutParity::Reply(K, true); Ord.OrderedTokens = Tokens;
			TestTrue(TEXT("提交独立双槽顺序"), K.SubmitDecision(Ord, Err));
		}
		K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("主槽 0 发动一次"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("主槽 1 发动一次"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		TestTrue(TEXT("卸除独立主槽 0"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, FString(), 1 }, Err));
		const FHKSourceInstance* Remain1 = HKLoadoutParity::FindSource(K, 0, SealSkill, 1);
		TestTrue(TEXT("独立主槽 0 已注销"), !K.GetRegistry().FindInstance(Id0) || !K.GetRegistry().FindInstance(Id0)->bActive);
		TestTrue(TEXT("独立主槽 1 保持原实例与既有计次 1"), Remain1 && Remain1->SourceInstanceId == Id1 && Remain1->UsedThisMatch == 1);
	}
	// 3. Merge 同席双装合并单实例 + 辅印 Merge 双槽仅生效一次
	{
		FHKLoadoutTestRequest ReqSupM = MakeSealRequest(EHeroKillSameNameConflictPolicy::Merge);
		ReqSupM.Seat0Seals = {
			{ EHeroKillSealCategory::Main, 0, MainId, 1 },
			{ EHeroKillSealCategory::Support, 0, SupportId, 1 },
			{ EHeroKillSealCategory::Support, 1, SupportId, 2 }
		};
		FHKBattleFlowKernel KM;
		if (!TestTrue(TEXT("辅印 Merge 双槽开局"), KM.TryStart(HKLoadoutParity::MakeConfig(ReqSupM, false), Err))) return false;
		auto EffM = HKLoadoutParity::Resolve(KM, HKLoadoutParity::FindSource(KM, 0, SealSkill, 0), 0);
		FHeroKillProbPipelineResult ResM; FString PErr;
		TestTrue(TEXT("辅印 Merge 取高等级单次叠加(3000+2000=5000而非6000)"), EffM.IsSet()
			&& FHeroKillProbPipeline::TryEvaluate(EffM->Definition.BaseProbBp, EffM->ProbModifiers, ResM, PErr) && ResM.Final == 5000);
	}
	{
		FHKLoadoutTestRequest Req = MakeSealRequest(EHeroKillSameNameConflictPolicy::Merge);
		Req.Seat0Seals = { { EHeroKillSealCategory::Main, 0, MainId, 1 }, { EHeroKillSealCategory::Main, 1, MainId, 1 } };
		FHKBattleFlowKernel K;
		TestTrue(TEXT("Merge 策略允许双主印"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err));
		const FHKSourceInstance* S0 = HKLoadoutParity::FindSource(K, 0, SealSkill, 0);
		const FHKSourceInstance* S1 = HKLoadoutParity::FindSource(K, 0, SealSkill, 1);
		TestTrue(TEXT("合并为单实例"), S0 && S1 && S0->SourceInstanceId == S1->SourceInstanceId);
		Req.MainSealsById.FindChecked(MainId).Levels[1].Parameters.Add(TEXT("BaseProbBp"), FHeroKillEffectParamValue::MakeInt(5000));
		Req.Seat0Seals[1].Level = 2;
		FHKBattleFlowKernel Live;
		if (!TestTrue(TEXT("合并贡献局"), Live.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
		const auto* Source = HKLoadoutParity::FindSource(Live, 0, SealSkill, 0);
		if (!TestNotNull(TEXT("合并来源"), Source)) return false;
		const uint64 Instance = Source->SourceInstanceId;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			if (Index && !TestTrue(TEXT("仅卸第二贡献者"), Live.TrySetSeatLoadoutSlot(0, {EHeroKillSealCategory::Main, 1, TEXT(""), 1}, Err))) return false;
			const auto* Current = Live.GetRegistry().FindInstance(Instance);
			TestTrue(TEXT("同一实例保留既有次数"), Current && Current->bActive && Current->UsedThisMatch == Index
				&& Current->Contributors.Num() == 2 - Index);
			if (!TestTrue(TEXT("推进至真实确认"), HKLoadoutParity::AdvanceToSkillAsk(Live, Err))) return false;
			Live.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
			if (!TestTrue(TEXT("确认合并来源"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, true), Err))) return false;
			const auto& R = Live.GetProbabilityRuntime().GetRecords();
			if (!TestEqual(TEXT("每次仅一次判定"), R.Num(), Index + 1)) return false;
			TestEqual(TEXT("撤高等级贡献者后降档"), R.Last().FinalThreshold, Index ? 3000 : 5000);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealTargetScopeTest, "HeroKill.S24.Seals.TargetScopePreviewAndSettlement", HeroKillS24KernelTests::Flags)
bool FHeroKillS24SealTargetScopeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS24KernelTests;
	FHKLoadoutTestRequest Req = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	FHeroKillSupportSealDefinition TargetSup;
	TargetSup.SealId = TEXT("SUP_TARGET_SUB"); TargetSup.Levels.AddDefaulted_GetRef().Level = 1;
	FHeroKillSealModifierDefinition M;
	M.ModifierId = TEXT("M_TGT_SUB"); M.Scope = EHeroKillSealBindingScope::Target;
	M.TargetSkillId = SealSkill; M.Kind = EHeroKillSealModifierKind::Probability;
	M.Op = EHeroKillSealModifierOp::AddBp; M.Parameter = TEXT("BaseProbBp"); M.Value = FHeroKillSealModifierValue::MakeInt(-500);
	TargetSup.Modifiers.Add(M);
	Req.SupportSealsById.Add(TargetSup.SealId, TargetSup);
	Req.Seat0Seals = { { EHeroKillSealCategory::Main, 0, MainId, 1 } };
	Req.Seat1Seals = { { EHeroKillSealCategory::Support, 0, TargetSup.SealId, 1 } };
	Req.Seat1Hero.SupportSealSlotCount = 1;

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	const FHKSourceInstance* Src = HKLoadoutParity::FindSource(K, 0, SealSkill, 0);
	auto EffSelf = HKLoadoutParity::Resolve(K, Src, 0);
	auto EffSeat1 = HKLoadoutParity::Resolve(K, Src, 1);
	auto EffNone = HKLoadoutParity::Resolve(K, Src, INDEX_NONE);
	FHeroKillProbPipelineResult R0, R1, RN; FString PErr;
	TestTrue(TEXT("无目标时保持 3000"), EffNone.IsSet() && FHeroKillProbPipeline::TryEvaluate(EffNone->Definition.BaseProbBp, EffNone->ProbModifiers, RN, PErr) && RN.Final == 3000);
	TestTrue(TEXT("对席 0 保持 3000"), EffSelf.IsSet() && FHeroKillProbPipeline::TryEvaluate(EffSelf->Definition.BaseProbBp, EffSelf->ProbModifiers, R0, PErr) && R0.Final == 3000);
	TestTrue(TEXT("对席 1 受目标辅印降为 2500"), EffSeat1.IsSet() && FHeroKillProbPipeline::TryEvaluate(EffSeat1->Definition.BaseProbBp, EffSeat1->ProbModifiers, R1, PErr) && R1.Final == 2500);

	// 补证 121：事件目标真实结算生效（AfterDealDamage 命中席 1 时判定日志锁定 2500）、无匹配事件目标时产出诊断
	{
		FHKLoadoutTestRequest EvReq = Req;
		auto& SkDef = EvReq.SkillsById.FindChecked(SealSkill);
		SkDef.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
		SkDef.ListenTiming = TEXT("AfterDealDamage");
		SkDef.TargetRule = TEXT("Other");
		SkDef.bAskBeforeRoll = false;
		FHKBattleFlowKernel E;
		if (!TestTrue(TEXT("目标作用域事件局开局"), E.TryStart(HKLoadoutParity::MakeConfig(EvReq, true), Err))) return false;
		// 对未匹配目标（席 0 或无目标）查询席 1 辅印诊断 -> 产出 TargetSkillMissing 诊断；对事件目标席 1 则正常匹配
		const auto UnmatchedDiags = E.GetSeatLoadoutDiagnostics(1, 0);
		TestTrue(TEXT("非匹配目标下席 1 辅印产出未命中诊断"), UnmatchedDiags.ContainsByPredicate([](const auto& D)
		{
			return D.ModifierId == TEXT("M_TGT_SUB");
		}));
		FHKDamageInput Hit; Hit.SourceSeat = 0; Hit.TargetSeat = 1; Hit.BaseAmount = 1; Hit.Category = EHKDamageCategory::Strike;
		uint64 Ev = 0ULL;
		E.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("实伤命中席 1 触发目标作用域结算"), E.TryBeginDamage(Hit, Ev, Err));
		const auto& Recs = E.GetProbabilityRuntime().GetRecords();
		if (TestEqual(TEXT("实伤产生 1 条概率判定记录"), Recs.Num(), 1))
		{
			TestEqual(TEXT("事件目标实际结算阈值降至 2500"), Recs[0].FinalThreshold, 2500);
			TestTrue(TEXT("实际判定锁定日志包含目标辅印 M_TGT_SUB"), FString::Join(Recs[0].LockedModifierLog, TEXT(" ")).Contains(TEXT("M_TGT_SUB")));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealBindingIsolationTest, "HeroKill.S24.Seals.SkillIdAndSlotIsolation", HeroKillS24KernelTests::Flags)
bool FHeroKillS24SealBindingIsolationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS24KernelTests;
	FHKLoadoutTestRequest Req = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	Req.Seat0Seals = {
		{ EHeroKillSealCategory::Main, 0, MainId, 1 },
		{ EHeroKillSealCategory::Main, 1, MainId, 1 },
		{ EHeroKillSealCategory::Support, 0, SupportId, 1 } // 只绑定主槽 0
	};
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	auto Eff0 = HKLoadoutParity::Resolve(K, HKLoadoutParity::FindSource(K, 0, SealSkill, 0), 0);
	auto Eff1 = HKLoadoutParity::Resolve(K, HKLoadoutParity::FindSource(K, 0, SealSkill, 1), 0);
	FHeroKillProbPipelineResult R0, R1; FString PErr;
	TestTrue(TEXT("主槽 0 受辅印加成为 4000"), Eff0.IsSet() && FHeroKillProbPipeline::TryEvaluate(Eff0->Definition.BaseProbBp, Eff0->ProbModifiers, R0, PErr) && R0.Final == 4000);
	TestTrue(TEXT("主槽 1 严格隔离保持 3000"), Eff1.IsSet() && FHeroKillProbPipeline::TryEvaluate(Eff1->Definition.BaseProbBp, Eff1->ProbModifiers, R1, PErr) && R1.Final == 3000);
	const auto Id = HKLoadoutParity::FindSource(K, 0, SealSkill, 1)->SourceInstanceId;
	TestTrue(TEXT("移除目标主槽"), K.TrySetSeatLoadoutSlot(0, {EHeroKillSealCategory::Main, 0, FString(), 1}, Err));
	TestEqual(TEXT("另一槽仍为原实例"), HKLoadoutParity::FindSource(K, 0, SealSkill, 1)->SourceInstanceId, Id);
	TestEqual(TEXT("辅印恢复孤儿状态"), K.GetSeatLoadoutDiagnostics(0).Num(), 1);
	auto Other = HKLoadoutParity::Resolve(K, HKLoadoutParity::FindSource(K, 0, SealSkill, 1), 0);
	TestTrue(TEXT("同名另一槽不接管"), Other.IsSet() && FHeroKillProbPipeline::TryEvaluate(Other->Definition.BaseProbBp, Other->ProbModifiers, R1, PErr) && R1.Final == 3000);
	// 补证 119：自带技能与专属辅印隔离，卸除自带专属辅印后自带技能仍在位并保留既有计次
	{
		FHKLoadoutTestRequest InReq = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
		const TCHAR* InnateSkId = TEXT("SKILL_S24_INNATE_ISO");
		FHeroKillSkillDefinition InSk = InReq.SkillsById.FindChecked(SealSkill);
		InSk.SkillId = InnateSkId; InSk.SourceCategory = EHeroKillSkillDefSource::Innate; InSk.Tags.Reset();
		InReq.SkillsById.Add(InnateSkId, InSk);
		InReq.Seat0Hero.InnateSkillIds = { InnateSkId };
		InReq.SupportSealsById.Add(TEXT("SUP_INNATE_ONLY"), HKLoadoutParity::MakeIntSeal(
			TEXT("SUP_INNATE_ONLY"), InnateSkId, EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::AddBp, TEXT("BaseProbBp"), 1000));
		InReq.Seat0Seals = { { EHeroKillSealCategory::Support, 0, TEXT("SUP_INNATE_ONLY"), 1 } };
		FHKBattleFlowKernel InK;
		if (!TestTrue(TEXT("自带技能隔离局开局"), InK.TryStart(HKLoadoutParity::MakeConfig(InReq, false), Err))) return false;
		const FHKSourceInstance* InSrc = HKLoadoutParity::FindSource(InK, 0, InnateSkId);
		if (!TestNotNull(TEXT("自带技能已注册"), InSrc)) return false;
		const uint64 InId = InSrc->SourceInstanceId;
		if (!TestTrue(TEXT("推进至自带技能确认"), HKLoadoutParity::AdvanceToSkillAsk(InK, Err))) return false;
		InK.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("发动自带技能记次 1"), InK.SubmitDecision(HKLoadoutParity::Reply(InK, true), Err));
		TestTrue(TEXT("卸除自带专属辅印"), InK.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, FString(), 1 }, Err));
		const FHKSourceInstance* InAfter = InK.GetRegistry().FindInstance(InId);
		TestTrue(TEXT("自带技能仍在位且保留计次 1"), InAfter && InAfter->bActive && InAfter->UsedThisMatch == 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24MainSealLevelTest, "HeroKill.S24.Seals.MainSealLevelAtConfirmation", HeroKillS24KernelTests::Flags)
bool FHeroKillS24MainSealLevelTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS24KernelTests;
	// 同局双主槽（Independent）：挂起确认前只升主槽 0 至 2 级（6000bp/摸2），主槽 1 保持 1 级（3000bp/摸1）独立结算
	FHKLoadoutTestRequest Req = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	Req.SkillsById.FindChecked(SealSkill).Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
	Req.Seat0Seals = {
		{ EHeroKillSealCategory::Main, 0, MainId, 1 },
		{ EHeroKillSealCategory::Main, 1, MainId, 1 }
	};
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("双主槽开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	const auto* First = HKLoadoutParity::FindSource(K, 0, SealSkill, 0);
	const auto* Second = HKLoadoutParity::FindSource(K, 0, SealSkill, 1);
	if (!TestTrue(TEXT("两槽独立实例"), First && Second && First->SourceInstanceId != Second->SourceInstanceId)) return false;
	const auto FirstId = First->SourceInstanceId;
	const auto SecondId = Second->SourceInstanceId;
	for (int32 Guard = 0; Guard < 12 && !K.HasOpenRequest(); ++Guard) { if (!K.TryAdvancePhase(Err)) return false; }
	if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillOrder)
	{
		TArray<uint64> Tokens;
		for (const FHKRequestOption& Opt : K.GetOpenRequest().Options) Tokens.Add(Opt.OpaqueToken);
		FHKFlowDecisionSubmission Ord = HKLoadoutParity::Reply(K, true); Ord.OrderedTokens = Tokens;
		if (!TestTrue(TEXT("提交双主槽自选序"), K.SubmitDecision(Ord, Err))) return false;
	}
	TestEqual(TEXT("停在主槽 0 确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	// 确认前将主槽 0 升至 2 级
	TestTrue(TEXT("确认前主槽 0 升至 2 级"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, MainId, 2 }, Err));
	TestEqual(TEXT("升级保持实例"), HKLoadoutParity::FindSource(K, 0, SealSkill, 0)->SourceInstanceId, FirstId);
	const int32 HandBefore0 = K.GetZones().GetHandCards(0).Num();
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("主槽 0 确认后按 2 级锁定并挂起选目标"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("挂起于效果前选目标"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::LoadoutEffectTargetSelect);
	// 效果前挂起期降级不影响已锁定的 2 级定义
	TestTrue(TEXT("效果前挂起期降主槽 0 回 1 级"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, MainId, 1 }, Err));
	TestEqual(TEXT("降级保持实例"), HKLoadoutParity::FindSource(K, 0, SealSkill, 0)->SourceInstanceId, FirstId);
	TestEqual(TEXT("另一槽实例保持"), HKLoadoutParity::FindSource(K, 0, SealSkill, 1)->SourceInstanceId, SecondId);
	FHKFlowDecisionSubmission Pick0 = HKLoadoutParity::Reply(K, true); Pick0.ChosenTargetSeat = 0;
	TestTrue(TEXT("主槽 0 选目标完成结算"), K.SubmitDecision(Pick0, Err));
	TestEqual(TEXT("主槽 0 仍按锁定 2 级摸 2 张"), K.GetZones().GetHandCards(0).Num(), HandBefore0 + 2);
	TestEqual(TEXT("主槽 0 概率记录锁定 6000bp"), K.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 6000);

	// 另一主槽（主槽 1）独立按 1 级（3000bp/摸 1）结算
	TestEqual(TEXT("随后独立进入主槽 1 确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	const int32 HandBefore1 = K.GetZones().GetHandCards(0).Num();
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("主槽 1 确认"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	FHKFlowDecisionSubmission Pick1 = HKLoadoutParity::Reply(K, true); Pick1.ChosenTargetSeat = 0;
	TestTrue(TEXT("主槽 1 选目标完成"), K.SubmitDecision(Pick1, Err));
	TestEqual(TEXT("主槽 1 按 1 级摸 1 张"), K.GetZones().GetHandCards(0).Num(), HandBefore1 + 1);
	TestEqual(TEXT("主槽 1 概率记录锁定 3000bp"), K.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 3000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealModifierKeysTest, "HeroKill.S24.Seals.StableModifierKeysAndLevelOverrides", HeroKillS24KernelTests::Flags)
bool FHeroKillS24SealModifierKeysTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS24KernelTests;
	FHKLoadoutTestRequest Req = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	Req.Seat0Seals = {
		{ EHeroKillSealCategory::Main, 0, MainId, 1 },
		{ EHeroKillSealCategory::Support, 0, SupportId, 2 }
	};
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	auto Eff = HKLoadoutParity::Resolve(K, HKLoadoutParity::FindSource(K, 0, SealSkill, 0), 0);
	FHeroKillProbPipelineResult Res; FString PErr;
	TestTrue(TEXT("稳定修正键覆盖等级 2 生效（3000+2000=5000）"), Eff.IsSet() && FHeroKillProbPipeline::TryEvaluate(Eff->Definition.BaseProbBp, Eff->ProbModifiers, Res, PErr) && Res.Final == 5000);
	TestTrue(TEXT("日志保留稳定修正 ID S24_PROB"), FString::Join(Res.Log, TEXT(" ")).Contains(TEXT("S24_PROB")));
	if (!TestTrue(TEXT("确认窗口"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("确认实际发动"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	const auto& Rolls = K.GetProbabilityRuntime().GetRecords();
	if (!TestEqual(TEXT("实际判定一次"), Rolls.Num(), 1)) return false;
	TestEqual(TEXT("结算阈值同预览"), Rolls[0].FinalThreshold, Res.Final);

	// 补证 120：同参数限幅（两项加值叠加封顶 10000）、覆盖优先级决胜与辅槽互换后完整概率日志一致
	{
		FHKLoadoutTestRequest ClampReq = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
		FHeroKillSupportSealDefinition AddA = HKLoadoutParity::MakeIntSeal(TEXT("SUP_ADD_A"), SealSkill, EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::AddBp, TEXT("BaseProbBp"), 5000);
		AddA.Modifiers[0].Priority = 10;
		FHeroKillSupportSealDefinition AddB = HKLoadoutParity::MakeIntSeal(TEXT("SUP_ADD_B"), SealSkill, EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::AddBp, TEXT("BaseProbBp"), 4000);
		AddB.Modifiers[0].Priority = 5;
		FHeroKillSupportSealDefinition OvrHi = HKLoadoutParity::MakeIntSeal(TEXT("SUP_OVR_HI"), SealSkill, EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::Override, TEXT("BaseProbBp"), 8000);
		OvrHi.Modifiers[0].Priority = 10;
		FHeroKillSupportSealDefinition OvrLo = HKLoadoutParity::MakeIntSeal(TEXT("SUP_OVR_LO"), SealSkill, EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::Override, TEXT("BaseProbBp"), 6500);
		OvrLo.Modifiers[0].Priority = 5;
		ClampReq.SupportSealsById.Add(AddA.SealId, AddA);
		ClampReq.SupportSealsById.Add(AddB.SealId, AddB);
		ClampReq.SupportSealsById.Add(OvrHi.SealId, OvrHi);
		ClampReq.SupportSealsById.Add(OvrLo.SealId, OvrLo);

		auto EvalOrder = [&](const FString& Seal0, const FString& Seal1) -> TPair<int32, TArray<FString>>
		{
			ClampReq.Seat0Seals = {
				{ EHeroKillSealCategory::Main, 0, MainId, 1 },
				{ EHeroKillSealCategory::Support, 0, Seal0, 1 },
				{ EHeroKillSealCategory::Support, 1, Seal1, 1 }
			};
			FHKBattleFlowKernel C; FString E;
			if (!C.TryStart(HKLoadoutParity::MakeConfig(ClampReq, false), E)) return TPair<int32, TArray<FString>>(-1, TArray<FString>{});
			if (!HKLoadoutParity::AdvanceToSkillAsk(C, E)) return TPair<int32, TArray<FString>>(-1, TArray<FString>{});
			C.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
			if (!C.SubmitDecision(HKLoadoutParity::Reply(C, true), E)) return TPair<int32, TArray<FString>>(-1, TArray<FString>{});
			const auto& Recs = C.GetProbabilityRuntime().GetRecords();
			return Recs.Num() == 1 ? TPair<int32, TArray<FString>>(Recs[0].FinalThreshold, Recs[0].LockedModifierLog) : TPair<int32, TArray<FString>>(-1, TArray<FString>{});
		};
		const auto ClampA = EvalOrder(AddA.SealId, AddB.SealId);
		const auto ClampB = EvalOrder(AddB.SealId, AddA.SealId);
		TestEqual(TEXT("3000+5000+4000 限幅封顶 10000"), ClampA.Key, 10000);
		TestEqual(TEXT("限幅换槽后阈值与锁定日志逐条一致"), ClampA.Key, ClampB.Key);
		TestEqual(TEXT("限幅换槽后完整概率锁定日志逐条一致"), ClampA.Value, ClampB.Value);

		const auto TieA = EvalOrder(OvrHi.SealId, OvrLo.SealId);
		const auto TieB = EvalOrder(OvrLo.SealId, OvrHi.SealId);
		TestEqual(TEXT("覆盖优先级决胜与换槽一致"), TieA.Key, TieB.Key);
		TestEqual(TEXT("覆盖换槽后完整概率锁定日志逐条一致"), TieA.Value, TieB.Value);
	}
	// 补证 120：同枚辅印三项修正同参（BaseProbBp），不回退 BonusBp=9000，按等级与稳定键决胜且换槽日志逐条一致
	{
		FHKLoadoutTestRequest TriReq = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
		FHeroKillSupportSealDefinition& Support = TriReq.SupportSealsById.FindChecked(SupportId);
		Support.Modifiers[0].Op = EHeroKillSealModifierOp::Override;
		Support.Modifiers[0].Value = FHeroKillSealModifierValue::MakeInt(4000);
		FHeroKillSealModifierDefinition ClampMod = Support.Modifiers[0];
		ClampMod.ModifierId = TEXT("S24_CLAMP"); ClampMod.Op = EHeroKillSealModifierOp::ClampMin; ClampMod.Value = FHeroKillSealModifierValue::MakeInt(1000);
		Support.Modifiers.Add(ClampMod);
		FHeroKillSealModifierDefinition AddMod = ClampMod;
		AddMod.ModifierId = TEXT("S24_ADD"); AddMod.Op = EHeroKillSealModifierOp::AddBp; AddMod.Value = FHeroKillSealModifierValue::MakeInt(250);
		Support.Modifiers.Add(AddMod);
		Support.Levels[0].Parameters.Add(TEXT("S24_PROB"), FHeroKillEffectParamValue::MakeInt(4500));
		Support.Levels[1].Parameters.Add(TEXT("S24_PROB"), FHeroKillEffectParamValue::MakeInt(5500));
		Support.Levels[1].Parameters.Add(TEXT("BonusBp"), FHeroKillEffectParamValue::MakeInt(9000));
		FHeroKillProbPipelineResult FirstPipe;
		for (const bool bSwap : { false, true })
		{
			TriReq.Seat0Seals = {
				{ EHeroKillSealCategory::Main, 0, MainId, 1 },
				{ EHeroKillSealCategory::Support, 0, SupportId, bSwap ? 2 : 1 },
				{ EHeroKillSealCategory::Support, 1, SupportId, bSwap ? 1 : 2 }
			};
			FHKBattleFlowKernel T; FString TErr;
			if (!TestTrue(TEXT("三修正同参局开局"), T.TryStart(HKLoadoutParity::MakeConfig(TriReq, false), TErr))) return false;
			auto TEff = HKLoadoutParity::Resolve(T, HKLoadoutParity::FindSource(T, 0, SealSkill, 0), 0);
			if (!TestTrue(TEXT("独立策略保留每枚印三项修正共 6 项"), TEff.IsSet() && TEff->ProbModifiers.Num() == 6)) return false;
			for (const FHeroKillProbModifier& Mod : TEff->ProbModifiers)
			{
				if (Mod.ModifierId == TEXT("S24_CLAMP")) TestEqual(TEXT("限幅操作仅按自身 ID 取等级值 1000"), Mod.Amount, 1000);
				if (Mod.ModifierId == TEXT("S24_ADD")) TestEqual(TEXT("多项同参不回退 BonusBp=9000"), Mod.Amount, 250);
			}
			FHeroKillProbPipelineResult Pipe;
			if (!TestTrue(TEXT("同优先级覆盖结算"), FHeroKillProbPipeline::TryEvaluate(TEff->Definition.BaseProbBp, TEff->ProbModifiers, Pipe, TErr))) return false;
			TestEqual(TEXT("按等级稳定键决胜为 4500"), Pipe.Final, 4500);
			if (bSwap) TestEqual(TEXT("交换辅槽前后三修正概率日志一致"), Pipe.Log, FirstPipe.Log);
			else FirstPipe = MoveTemp(Pipe);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
