// 版权与工程归属：HeroKill
// 职责：用第 24、27 步原夹具的配装请求驱动新内核，对照原断言复验槽位绑定、换级、换槽、目标作用域、同名策略与正式养成阈值。
// 依赖：HeroKillLoadoutParityFixture.h、HeroKillS27TestFixture.h、Seals/HeroKillSingleHeroLoadout.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行；原用例的自定义测试时点不在业务映射内，这里改挂真实时点，其余配置不变。

#include "Misc/AutomationTest.h"
#include "HeroKillLoadoutParityFixture.h"
#include "HeroKillS27TestFixture.h"
#include "Seals/HeroKillSingleHeroLoadout.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5R7Loadout
{
	using namespace HKLoadoutParity;
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	static const TCHAR* const SealSkill = TEXT("SKILL_S24_MAIN");
	static const TCHAR* const MainId = TEXT("MAIN_S24");
	static const TCHAR* const SupportId = TEXT("SUPPORT_S24");

	/** 与第 24 步原夹具同值；唯一差异是监听时点。 */
	static FHeroKillBattleStartRequest MakeSealRequest(EHeroKillSameNameConflictPolicy Policy, const TCHAR* Timing = TEXT("OnPhaseStart"))
	{
		FHeroKillSkillDefinition Skill = MakeSkill(SealSkill, EHeroKillSkillTriggerMode::OptionalTrigger, Timing, TEXT("Self"), 3000,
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

	static FHeroKillSealSlot MainSlot(int32 Index, const TCHAR* Id, int32 Level = 1) { return { EHeroKillSealCategory::Main, Index, Id, Level }; }
	static FHeroKillSealSlot SupportSlot(int32 Index, const TCHAR* Id, int32 Level = 1) { return { EHeroKillSealCategory::Support, Index, Id, Level }; }
	static FString RollLog(const FHKBattleFlowKernel& K) { return FString::Join(K.GetProbabilityRuntime().GetRecords().Last().LockedModifierLog, TEXT(" ")); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7SlotsAndLevelTest, "HeroKill.M5.R7.Loadout.SlotsBindingsAndSupportLevel", HeroKillM5R7Loadout::Flags)
bool FHKM5R7SlotsAndLevelTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Loadout;
	FString Err;
	FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Reject);
	Request.Seat0Seals.Add(SupportSlot(0, TEXT("SUPPORT_S24_CONFLICT")));
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("孤儿辅印可以随方案入局"), K.TryStart(MakeConfig(Request, false), Err))) { AddError(Err); return false; }
	const auto Diagnostics = K.GetSeatLoadoutDiagnostics(0);
	if (!TestEqual(TEXT("目标缺失时产生一条诊断"), Diagnostics.Num(), 1)) return false;
	TestEqual(TEXT("孤儿诊断携带状态"), Diagnostics[0].Reason, FString(TEXT("Inactive: TargetSkillMissing")));
	TestEqual(TEXT("孤儿诊断携带槽位"), Diagnostics[0].Slot.SlotIndex, 0);
	TestEqual(TEXT("孤儿诊断携带标签"), Diagnostics[0].Target, FString(TEXT("TestSeal")));

	const auto CheckRejected = [&](const FHeroKillSealSlot& Slot, const TCHAR* Reason, bool bExpectConflictSupport = false)
	{
		FHeroKillSealSlotError SlotErr;
		TestFalse(FString::Printf(TEXT("非法印槽改动应拒绝：%s"), Reason), K.TrySetSeatLoadoutSlot(0, Slot, SlotErr));
		TestTrue(FString::Printf(TEXT("拒绝原因含“%s”，实际：%s"), Reason, *SlotErr.Reason), SlotErr.Reason.Contains(Reason));
		if (bExpectConflictSupport)
		{
			TestTrue(TEXT("互斥错误回指原辅槽"), SlotErr.ConflictingSlot.IsSet()
				&& SlotErr.ConflictingSlot->Category == EHeroKillSealCategory::Support
				&& SlotErr.ConflictingSlot->SlotIndex == 0);
		}
		const auto& Slots = K.GetLoadoutRuntime().FindSeat(0)->Slots;
		TestTrue(TEXT("原辅印槽保存完整"), Slots.Num() == 1 && Slots[0].SealId == TEXT("SUPPORT_S24_CONFLICT"));
		TestTrue(TEXT("拒绝后没有新增技能来源"), K.GetLoadoutRuntime().GetSkills().IsEmpty());
	};
	CheckRejected(MainSlot(2, MainId), TEXT("容量"));
	CheckRejected(SupportSlot(1, MainId), TEXT("类别"));
	CheckRejected(MainSlot(0, MainId, 2), TEXT("等级"));
	CheckRejected(MainSlot(0, TEXT("MAIN_S24_FORBIDDEN")), TEXT("不适用"));
	CheckRejected(MainSlot(0, TEXT("MAIN_S24_CONFLICT")), TEXT("互斥"), true);

	if (!TestTrue(TEXT("主槽装配后辅印自动绑定"), K.TrySetSeatLoadoutSlot(0, MainSlot(0, MainId), Err))) return false;
	TestTrue(TEXT("目标出现后清除孤儿诊断"), K.GetSeatLoadoutDiagnostics(0).IsEmpty());
	const FHKSourceInstance* Inst = FindSource(K, 0, SealSkill);
	if (!TestNotNull(TEXT("主印技能已注册"), Inst)) return false;
	const uint64 InstanceId = Inst->SourceInstanceId;
	for (const int32 Level : { 1, 2 })
	{
		if (!TestTrue(TEXT("辅印换级"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, SupportId, Level), Err))
			|| !TestTrue(TEXT("发出主印技能确认"), AdvanceToSkillAsk(K, Err))) return false;
		K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		if (!TestTrue(TEXT("确认按新等级结算"), K.SubmitDecision(Reply(K, true), Err))) return false;
		TestEqual(TEXT("运行时判定阈值随等级刷新"), K.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 3000 + 1000 * Level);
		TestTrue(TEXT("运行时锁定日志保留修正来源"), RollLog(K).Contains(TEXT("S24_PROB")));
		TestEqual(TEXT("换级沿用原实例"), K.GetProbabilityRuntime().GetRecords().Last().SourceInstanceId, InstanceId);
	}
	TestTrue(TEXT("卸主印后辅印恢复孤儿诊断"), K.TrySetSeatLoadoutSlot(0, MainSlot(0, TEXT("")), Err) && K.GetSeatLoadoutDiagnostics(0).Num() == 1);
	TestFalse(TEXT("卸主印后来源失活"), K.GetRegistry().FindInstance(InstanceId) && K.GetRegistry().FindInstance(InstanceId)->bActive);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7MainLevelTest, "HeroKill.M5.R7.Loadout.MainSealLevelAndSourceAtConfirmation", HeroKillM5R7Loadout::Flags)
bool FHKM5R7MainLevelTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Loadout;
	FString Err;
	// 117 真实效果前挂起：确认期间升级按新等级锁定，判定成功后在效果队列执行前挂起选目标；挂起期降级不改写已锁定定义，另一同名主槽保持独立。
	{
		FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
		Request.SkillsById.FindChecked(SealSkill).Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
		FHeroKillMainSealDefinition& Main = Request.MainSealsById.FindChecked(MainId);
		Main.MaxLevel = 2;
		FHeroKillSealLevelDefinition& Upgraded = Main.Levels.AddDefaulted_GetRef();
		Upgraded.Level = 2;
		Upgraded.SkillLevels.Add(SealSkill, 3);
		Upgraded.Parameters.Add(TEXT("BaseProbBp"), FHeroKillEffectParamValue::MakeInt(6000));
		Upgraded.Parameters.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(2));
		Request.Seat0Seals = { MainSlot(0, MainId), MainSlot(1, MainId) };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("两个主槽同时入局"), K.TryStart(MakeConfig(Request, false), Err))) { AddError(Err); return false; }
		const FHKSourceInstance* Slot0 = FindSource(K, 0, SealSkill, 0);
		const FHKSourceInstance* Slot1 = FindSource(K, 0, SealSkill, 1);
		if (!TestTrue(TEXT("两个主槽各有实例"), Slot0 && Slot1 && Slot0->SourceInstanceId != Slot1->SourceInstanceId)) return false;
		const uint64 FirstId = Slot0->SourceInstanceId;
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		for (int32 Guard = 0; Guard < 12 && !K.HasOpenRequest(); ++Guard) { if (!K.TryAdvancePhase(Err)) return false; }
		// 两个同级可选实例先由持有者选序，把第一个主槽排在前面。
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillOrder)
		{
			TArray<uint64> Tokens;
			for (const FHKRequestOption& Option : K.GetOpenRequest().Options) Tokens.Add(Option.OpaqueToken);
			if (!TestEqual(TEXT("选序请求含两个实例"), Tokens.Num(), 2)) return false;
			FHKFlowDecisionSubmission Order = Reply(K, true);
			Order.OrderedTokens = Tokens;
			if (!TestTrue(TEXT("提交选序"), K.SubmitDecision(Order, Err))) { AddError(Err); return false; }
		}
		if (!TestTrue(TEXT("按原等级发出确认请求"), IsSkillAsk(K))
			|| !TestTrue(TEXT("等待确认期间只升第一个主槽"), K.TrySetSeatLoadoutSlot(0, MainSlot(0, MainId, 2), Err))) return false;
		K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		if (!TestTrue(TEXT("原实例确认后按新等级判定并在效果前挂起"), K.SubmitDecision(Reply(K, true), Err))) return false;
		TestTrue(TEXT("判定成功后挂起于 LoadoutEffectTargetSelect"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::LoadoutEffectTargetSelect);
		TestEqual(TEXT("挂起选目标前尚未摸牌"), K.GetZones().GetHandCards(0).Num(), HandBefore);
		const uint64 TargetReqSeq = K.GetOpenRequest().RequestSeq;
		// 非法目标与放弃均被零副作用拒绝，原请求号保留。
		{
			FHKFlowDecisionSubmission BadTarget = Reply(K, true);
			BadTarget.ChosenTargetSeat = 1;
			TestFalse(TEXT("Self 技能选他席被拒"), K.SubmitDecision(BadTarget, Err));
			TestTrue(TEXT("拒绝后原选目标请求仍打开"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == TargetReqSeq);
		}
		// 挂起期间降级不改写已锁定定义（实例、世代、锁级 3、阈值 6000、摸 2 张）。
		if (!TestTrue(TEXT("挂起期间降级第一主槽"), K.TrySetSeatLoadoutSlot(0, MainSlot(0, MainId, 1), Err))) return false;
		FHKFlowDecisionSubmission PickSelf = Reply(K, true);
		PickSelf.ChosenTargetSeat = 0;
		if (!TestTrue(TEXT("提交合法目标恢复执行锁定效果"), K.SubmitDecision(PickSelf, Err))) { AddError(Err); return false; }
		const FHKProbJudgmentRecord First = K.GetProbabilityRuntime().GetRecords().Last();
		TestEqual(TEXT("换级沿用原技能实例"), First.SourceInstanceId, FirstId);
		TestEqual(TEXT("按等级表锁定授予技能等级"), First.Level, 3);
		TestEqual(TEXT("确认使用新等级基础万分比"), First.FinalThreshold, 6000);
		TestEqual(TEXT("恢复后按锁级只摸 2 张"), K.GetZones().GetHandCards(0).Num(), HandBefore + 2);
		if (!TestTrue(TEXT("第二个主槽仍待确认"), IsSkillAsk(K))) return false;
		K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		if (!TestTrue(TEXT("确认第二个主槽的技能并在效果前挂起"), K.SubmitDecision(Reply(K, true), Err))) return false;
		TestTrue(TEXT("第二主槽同样挂起于 LoadoutEffectTargetSelect"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::LoadoutEffectTargetSelect);
		FHKFlowDecisionSubmission PickSelf2 = Reply(K, true);
		PickSelf2.ChosenTargetSeat = 0;
		if (!TestTrue(TEXT("提交第二主槽效果目标"), K.SubmitDecision(PickSelf2, Err))) { AddError(Err); return false; }
		const FHKProbJudgmentRecord& Second = K.GetProbabilityRuntime().GetRecords().Last();
		TestNotEqual(TEXT("另一主槽仍是独立实例"), Second.SourceInstanceId, FirstId);
		TestEqual(TEXT("另一主槽等级仍为 1"), Second.Level, 1);
		TestEqual(TEXT("另一主槽基础万分比未被改写"), Second.FinalThreshold, 3000);
		TestEqual(TEXT("另一主槽仍独立只摸一张"), K.GetZones().GetHandCards(0).Num(), HandBefore + 3);
	}
	// 确认前原主槽被替换：同名来源仍在位也不能顶替，费用、计次、随机流全部不动，并记录明确失效原因。
	{
		FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
		FHeroKillSkillDefinition& Skill = Request.SkillsById.FindChecked(SealSkill);
		Skill.Cost.DiscardCount = Skill.CostDiscardCount = 1;
		Request.Seat0Seals = { MainSlot(0, MainId) };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("主印入局"), K.TryStart(MakeConfig(Request, false), Err)) || !TestTrue(TEXT("进入确认请求"), AdvanceToSkillAsk(K, Err))) return false;
		const uint64 OldId = FindSource(K, 0, SealSkill)->SourceInstanceId;
		TestTrue(TEXT("其他主槽装配同名"), K.TrySetSeatLoadoutSlot(0, MainSlot(1, MainId), Err));
		TestTrue(TEXT("其他座位装配同名"), K.TrySetSeatLoadoutSlot(1, MainSlot(0, MainId), Err));
		TestTrue(TEXT("替换挂起技能的原主槽"), K.TrySetSeatLoadoutSlot(0, MainSlot(0, TEXT("MAIN_S24_CONFLICT")), Err));
		const TArray<int32> Hand = K.GetZones().GetHandCards(0);
		const uint64 Draws = SkillDraws(K);
		TestTrue(TEXT("带有效费用牌确认旧请求仍正常跳过"), K.SubmitDecision(Reply(K, true, { Hand[0] }), Err));
		TestTrue(TEXT("来源失效时手牌零变更"), K.GetZones().GetHandCards(0) == Hand);
		TestEqual(TEXT("旧请求不消耗随机流"), SkillDraws(K), Draws);
		TestTrue(TEXT("旧来源不计次"), !K.GetRegistry().FindInstance(OldId) || K.GetRegistry().FindInstance(OldId)->UsedThisMatch == 0);
		TestTrue(TEXT("旧请求没有执行"), LogLines(K, TEXT("WindowExec:")).IsEmpty());
		TestTrue(TEXT("确认日志记录来源已不在位"), LogHas(K, SealSkill, TEXT("来源已不在位")));
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7IsolationTest, "HeroKill.M5.R7.Loadout.SkillAndSlotIsolation", HeroKillM5R7Loadout::Flags)
bool FHKM5R7IsolationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Loadout;
	const TCHAR* InnateId = TEXT("SKILL_S24_INNATE");
	const TCHAR* OtherId = TEXT("SKILL_S24_OTHER_INNATE");
	const TCHAR* InnateSupport = TEXT("SUPPORT_S24_INNATE");
	FString Err;
	FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent, TEXT("OnTurnEnd"));
	FHeroKillSkillDefinition Innate = Request.SkillsById.FindChecked(SealSkill);
	Innate.SourceCategory = EHeroKillSkillDefSource::Innate;
	Innate.SkillId = InnateId;
	Innate.ListenTiming = TEXT("OnPhaseStart"); // 只让这一技能先被问到，用真实发动记一次使用次数。
	Request.SkillsById.Add(InnateId, Innate);
	Innate.SkillId = OtherId;
	Innate.ListenTiming = TEXT("OnTurnEnd");
	Request.SkillsById.Add(OtherId, Innate);
	Request.Seat0Hero.InnateSkillIds = { InnateId, OtherId };
	FHeroKillSupportSealDefinition Sup = Request.SupportSealsById.FindChecked(SupportId);
	Sup.SealId = InnateSupport;
	Sup.Modifiers[0].Scope = EHeroKillSealBindingScope::Owner;
	Sup.Modifiers[0].TargetMainSlotIndex = INDEX_NONE;
	Sup.Modifiers[0].TargetSkillTag.Reset();
	Sup.Modifiers[0].TargetSkillId = InnateId;
	Request.SupportSealsById.Add(InnateSupport, Sup);
	FHeroKillSealModifierDefinition& MainMod = Request.SupportSealsById.FindChecked(SupportId).Modifiers[0];
	MainMod.TargetSkillTag.Reset();
	MainMod.TargetSkillId = SealSkill;
	MainMod.TargetMainSlotIndex = 1;
	Request.Seat0Seals = { MainSlot(0, MainId), SupportSlot(0, InnateSupport), SupportSlot(1, SupportId, 2) };
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("初始配装含自带技能及异槽主印"), K.TryStart(MakeConfig(Request, false), Err))
		|| !TestTrue(TEXT("装上指定主槽的同名技能"), K.TrySetSeatLoadoutSlot(0, MainSlot(1, MainId), Err))) { AddError(Err); return false; }

	const auto CheckBinding = [&](const TCHAR* SkillId, int32 Slot, int32 Expected)
	{
		const TOptional<FHKEffectiveSkill> Eff = Resolve(K, FindSource(K, 0, SkillId, Slot), 0);
		if (!TestTrue(TEXT("绑定检查需要技能实例"), Eff.IsSet())) return;
		TestEqual(TEXT("修正只命中指定技能与槽位"), Eff->ProbModifiers.Num(), Expected == 0 ? 0 : 1);
		if (Expected != 0 && Eff->ProbModifiers.Num() == 1) TestEqual(TEXT("单槽修正值保持独立"), Eff->ProbModifiers[0].Amount, Expected);
	};
	TestTrue(TEXT("双主槽在位时指定槽匹配"), K.GetSeatLoadoutDiagnostics(0).IsEmpty());
	CheckBinding(InnateId, INDEX_NONE, 1000);
	CheckBinding(OtherId, INDEX_NONE, 0);
	CheckBinding(SealSkill, 0, 0);
	CheckBinding(SealSkill, 1, 2000);

	if (!TestTrue(TEXT("自带技能进入确认"), AdvanceToSkillAsk(K, Err)) || !TestTrue(TEXT("真实发动一次"), K.SubmitDecision(Reply(K, true), Err))) return false;
	TestEqual(TEXT("自带技能按辅印阈值判定"), K.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 4000);
	TestTrue(TEXT("卸下仅修正英雄自带技的辅槽"), K.TrySetSeatLoadoutSlot(0, SupportSlot(0, TEXT("")), Err));
	CheckBinding(InnateId, INDEX_NONE, 0);
	CheckBinding(SealSkill, 1, 2000);
	const FHKSourceInstance* After = FindSource(K, 0, InnateId);
	TestTrue(TEXT("自带技能仍在位且保留计次"), After && After->bActive && After->UsedThisMatch == 1);
	TestTrue(TEXT("卸下指定主槽"), K.TrySetSeatLoadoutSlot(0, MainSlot(1, TEXT("")), Err));
	const auto Diagnostics = K.GetSeatLoadoutDiagnostics(0);
	if (TestEqual(TEXT("另一个同名主槽在位仍报告孤儿"), Diagnostics.Num(), 1))
	{
		TestEqual(TEXT("孤儿原因"), Diagnostics[0].Reason, FString(TEXT("Inactive: TargetSkillMissing")));
		TestEqual(TEXT("只有保留辅槽报告孤儿"), Diagnostics[0].Slot.SlotIndex, 1);
	}
	CheckBinding(SealSkill, 0, 0);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7TargetScopeTest, "HeroKill.M5.R7.Loadout.TargetScopePreviewAndSettlement", HeroKillM5R7Loadout::Flags)
bool FHKM5R7TargetScopeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Loadout;
	FString Err;
	// 有目标的两种情形由席 0 真实造成伤害触发；没有目标的情形由阶段开始触发。
	for (const int32 TargetSeat : { 1, 0, static_cast<int32>(INDEX_NONE) })
	{
		FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent,
			TargetSeat == INDEX_NONE ? TEXT("OnPhaseStart") : TEXT("AfterDealDamage"));
		Request.SkillsById.FindChecked(SealSkill).TargetRule = TEXT("Any");
		FHeroKillSealModifierDefinition& Modifier = Request.SupportSealsById.FindChecked(SupportId).Modifiers[0];
		Modifier.Scope = EHeroKillSealBindingScope::Target;
		Modifier.TargetMainSlotIndex = INDEX_NONE;
		Modifier.TargetSkillTag.Reset();
		Modifier.TargetSkillId = SealSkill;
		Request.Seat1Hero.SupportSealSlotCount = 1;
		Request.Seat0Seals = { MainSlot(0, MainId), SupportSlot(0, SupportId, 1) };
		Request.Seat1Seals = { SupportSlot(0, SupportId, 2) };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("双方辅印开局"), K.TryStart(MakeConfig(Request, TargetSeat != INDEX_NONE), Err))) { AddError(Err); return false; }
		for (const int32 SealSeat : { 0, 1 })
		{
			const auto Diagnostics = K.GetSeatLoadoutDiagnostics(SealSeat, TargetSeat);
			TestEqual(TEXT("预览只激活事件目标座位的印"), Diagnostics.Num(), SealSeat == TargetSeat ? 0 : 1);
			if (!Diagnostics.IsEmpty())
			{
				TestEqual(TEXT("未命中诊断保留技能 ID"), Diagnostics[0].Target, FString(SealSkill));
				TestEqual(TEXT("未命中诊断保留印持有者"), Diagnostics[0].OwnerSeat, SealSeat);
			}
		}
		if (TargetSeat == INDEX_NONE)
		{
			if (!TestTrue(TEXT("无目标触发"), AdvanceToSkillAsk(K, Err))) return false;
		}
		else
		{
			FHKDamageInput Damage;
			Damage.SourceSeat = 0;
			Damage.TargetSeat = TargetSeat;
			uint64 Ev = 0ULL;
			if (!TestTrue(TEXT("造成真实伤害"), K.TryBeginDamage(Damage, Ev, Err)) || !TestTrue(TEXT("伤后进入确认"), IsSkillAsk(K))) { AddError(Err); return false; }
		}
		K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Fail);
		if (!TestTrue(TEXT("完成技能确认"), K.SubmitDecision(Reply(K, true), Err))) return false;
		TestEqual(TEXT("运行阈值仅包含事件目标持有的辅印"), K.GetProbabilityRuntime().GetRecords().Last().FinalThreshold,
			TargetSeat == 1 ? 5000 : (TargetSeat == 0 ? 4000 : 3000));
		for (const int32 SealSeat : { 0, 1 })
		{
			TestEqual(TEXT("判定日志与目标座位预览一致"), RollLog(K).Contains(FString::Printf(TEXT("Support:%d:%s:"), SealSeat, SupportId)), SealSeat == TargetSeat);
		}
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7StableKeysTest, "HeroKill.M5.R7.Loadout.StableModifierKeysAndSlotSwap", HeroKillM5R7Loadout::Flags)
bool FHKM5R7StableKeysTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Loadout;
	FString Err;
	FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	FHeroKillSupportSealDefinition& Support = Request.SupportSealsById.FindChecked(SupportId);
	Support.Modifiers[0].Op = EHeroKillSealModifierOp::Override;
	Support.Modifiers[0].Value = FHeroKillSealModifierValue::MakeInt(4000);
	FHeroKillSealModifierDefinition Extra = Support.Modifiers[0];
	Extra.ModifierId = TEXT("S24_CLAMP");
	Extra.Op = EHeroKillSealModifierOp::ClampMin;
	Extra.Value = FHeroKillSealModifierValue::MakeInt(1000);
	Support.Modifiers.Add(Extra);
	Extra.ModifierId = TEXT("S24_ADD");
	Extra.Op = EHeroKillSealModifierOp::AddBp;
	Extra.Value = FHeroKillSealModifierValue::MakeInt(250);
	Support.Modifiers.Add(Extra);
	Support.Levels[0].Parameters.Add(TEXT("S24_PROB"), FHeroKillEffectParamValue::MakeInt(4500));
	Support.Levels[1].Parameters.Add(TEXT("S24_PROB"), FHeroKillEffectParamValue::MakeInt(5500));
	Support.Levels[1].Parameters.Add(TEXT("BonusBp"), FHeroKillEffectParamValue::MakeInt(9000));

	TArray<FString> FirstLog;
	for (const bool bSwap : { false, true })
	{
		Request.Seat0Seals = { MainSlot(0, MainId), SupportSlot(0, SupportId, bSwap ? 2 : 1), SupportSlot(1, SupportId, bSwap ? 1 : 2) };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("装配不同等级的同名辅印"), K.TryStart(MakeConfig(Request, false), Err))) { AddError(Err); return false; }
		const TOptional<FHKEffectiveSkill> Eff = Resolve(K, FindSource(K, 0, SealSkill), 0);
		if (!TestTrue(TEXT("存在主槽授予技能"), Eff.IsSet())) return false;
		TestEqual(TEXT("独立策略保留每枚印的三项修正"), Eff->ProbModifiers.Num(), 6);
		for (const int32 ExpectedAmt : { 4500, 5500 })
		{
			TestTrue(TEXT("两级 S24_PROB 覆盖值 4500/5500 均保留，未误回退 9000"),
				Eff->ProbModifiers.ContainsByPredicate([ExpectedAmt](const FHeroKillProbModifier& M)
				{
					return M.ModifierId == TEXT("S24_PROB") && M.Amount == ExpectedAmt;
				}));
		}
		for (const FHeroKillProbModifier& Mod : Eff->ProbModifiers)
		{
			if (Mod.ModifierId == TEXT("S24_CLAMP")) TestEqual(TEXT("限幅操作仅按自身 ID 取等级值"), Mod.Amount, 1000);
			if (Mod.ModifierId == TEXT("S24_ADD")) TestEqual(TEXT("多项同参数时不回退到 BonusBp"), Mod.Amount, 250);
		}
		if (!TestTrue(TEXT("进入确认"), AdvanceToSkillAsk(K, Err)) || !TestTrue(TEXT("真实判定"), K.SubmitDecision(Reply(K, true), Err))) return false;
		const FHKProbJudgmentRecord& Rec = K.GetProbabilityRuntime().GetRecords().Last();
		TestEqual(TEXT("覆盖按等级稳定键决胜"), Rec.FinalThreshold, 4500);
		TestFalse(TEXT("判定流水非空"), Rec.LockedModifierLog.IsEmpty());
		if (bSwap) TestTrue(TEXT("交换辅槽前后的概率日志一致"), Rec.LockedModifierLog == FirstLog);
		else FirstLog = Rec.LockedModifierLog;
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7OfficialDemoTest, "HeroKill.M5.R7.Loadout.OfficialAndDemoProgression", HeroKillM5R7Loadout::Flags)
bool FHKM5R7OfficialDemoTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Loadout;
	using namespace HeroKillS27TestInternal;
	FString Err;
	FHeroKillGameDataSnapshot Snap = MakeS27Snapshot();
	Snap.SkillsById.FindChecked(TEXT("SKILL_INNATE_A")).ListenTiming = TEXT("OnPhaseStart");
	FHeroKillSupportSealDefinition Unsupported = Snap.SupportSealsById.FindChecked(TEXT("SSEAL_ORPHAN"));
	Unsupported.SealId = TEXT("SSEAL_UNSUP_NUM");
	Unsupported.Modifiers[0].TargetSkillId = TEXT("SKILL_INNATE_A");
	Unsupported.Modifiers[0].Kind = EHeroKillSealModifierKind::NumericParam;
	Unsupported.Modifiers[0].Parameter = TEXT("ReviewNotConsumed");
	Snap.SupportSealsById.Add(Unsupported.SealId, Unsupported);

	const auto Preview = [&Snap](EHeroKillLoadoutMode Mode, int32 Star, int32 Level, const TArray<FHeroKillSealSlot>& Slots)
	{
		FHeroKillSingleHeroLoadoutInput In;
		In.Mode = Mode;
		In.Hero = Snap.HeroesById.Find(TEXT("HERO_S27_A"));
		In.HeroStar = Star;
		In.HeroLevel = Level;
		In.Slots = Slots;
		In.CardsById = &Snap.CardsById;
		In.SkillsById = &Snap.SkillsById;
		In.MainSealsById = &Snap.MainSealsById;
		In.SupportSealsById = &Snap.SupportSealsById;
		return FHeroKillSingleHeroLoadoutValidator::Validate(In);
	};

	for (const int32 SeatCount : { 2, 3 })
	{
		const TArray<FHeroKillSealSlot> Slots = { SupportSlot(0, TEXT("SSEAL_OFFICIAL_ACT"), 10) };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("正式五星十级无主印开局"), K.TryStart(MakeConfig(MakeS27BattleRequest(Snap, EHeroKillLoadoutMode::Official, 5, 10, Slots), false, SeatCount), Err))) { AddError(Err); return false; }
		TestTrue(TEXT("预览与对局均无诊断"), Preview(EHeroKillLoadoutMode::Official, 5, 10, Slots).BindingDiagnostics.IsEmpty() && K.GetSeatLoadoutDiagnostics(0).IsEmpty());
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		if (!TestTrue(TEXT("进入自带技能确认"), AdvanceToSkillAsk(K, Err))) return false;
		K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		if (!TestTrue(TEXT("确认发动自带技能"), K.SubmitDecision(Reply(K, true), Err))) return false;
		if (!TestEqual(TEXT("同一次确认只产生一条判定"), K.GetProbabilityRuntime().GetRecords().Num(), 1)) return false;
		TestEqual(TEXT("实际阈值为 1000+3900=4900"), K.GetProbabilityRuntime().GetRecords()[0].FinalThreshold, 4900);
		TestTrue(TEXT("锁定修正日志包含 MOD_OFF_ACT_PROB"), RollLog(K).Contains(TEXT("MOD_OFF_ACT_PROB")));
		if (!TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlay(K, Err))) return false;
		TestEqual(TEXT("摸牌阶段 1 张加技能 1 张"), K.GetZones().GetHandCards(0).Num(), HandBefore + 2);
		TestEqual(TEXT("其余确认均放弃，不再判定"), K.GetProbabilityRuntime().GetRecords().Num(), 1);

		// 正式模式运行期换级与卸印对照（M2-D04）：换为 5 级即时重算阈值，卸印后回落至基础阈值 1000。
		int32 Level5Bp = 0;
		const FHeroKillSupportSealDefinition& OffSeal = Snap.SupportSealsById.FindChecked(TEXT("SSEAL_OFFICIAL_ACT"));
		if (!TestTrue(TEXT("计算正式模式 5 级概率加成"), FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp(OffSeal.Star, 5, Level5Bp, Err))) { AddError(Err); return false; }

		FHKBattleFlowKernel KLevel;
		if (!TestTrue(TEXT("正式换级对照开局"), KLevel.TryStart(MakeConfig(MakeS27BattleRequest(Snap, EHeroKillLoadoutMode::Official, 5, 10, Slots), false, SeatCount), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("正式运行期换级为 5 级"), KLevel.TrySetSeatLoadoutSlot(0, SupportSlot(0, TEXT("SSEAL_OFFICIAL_ACT"), 5), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("换级后进入确认"), AdvanceToSkillAsk(KLevel, Err))) return false;
		KLevel.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		if (!TestTrue(TEXT("换级后确认发动"), KLevel.SubmitDecision(Reply(KLevel, true), Err))) return false;
		TestEqual(TEXT("换级后阈值按 5 级实时重算"), KLevel.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 1000 + Level5Bp);

		FHKBattleFlowKernel KUnload;
		if (!TestTrue(TEXT("正式卸印对照开局"), KUnload.TryStart(MakeConfig(MakeS27BattleRequest(Snap, EHeroKillLoadoutMode::Official, 5, 10, Slots), false, SeatCount), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("正式运行期卸空辅印槽"), KUnload.TrySetSeatLoadoutSlots(0, {}, Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("卸印后进入确认"), AdvanceToSkillAsk(KUnload, Err))) return false;
		KUnload.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		if (!TestTrue(TEXT("卸印后确认发动"), KUnload.SubmitDecision(Reply(KUnload, true), Err))) return false;
		TestEqual(TEXT("卸印后阈值回落至基础值 1000"), KUnload.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 1000);
		TestFalse(TEXT("卸印后不再记录已卸辅印修正"), RollLog(KUnload).Contains(TEXT("MOD_OFF_ACT_PROB")));
	}

	const auto CheckDemo = [&](const TArray<FHeroKillSealSlot>& Slots, int32 Expected, const TCHAR* Reason)
	{
		const auto PreviewResult = Preview(EHeroKillLoadoutMode::Demo, 1, 1, Slots);
		TestTrue(TEXT("演示配装预览通过"), PreviewResult.bValid);
		for (const int32 SeatCount : { 2, 3 })
		{
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("演示配装开局"), K.TryStart(MakeConfig(MakeS27BattleRequest(Snap, EHeroKillLoadoutMode::Demo, 1, 1, Slots), false, SeatCount), Err))) { AddError(Err); return; }
			const auto Diagnostics = K.GetSeatLoadoutDiagnostics(0);
			TestEqual(TEXT("预览诊断数量"), PreviewResult.BindingDiagnostics.Num(), Expected);
			if (!TestEqual(TEXT("对局诊断数量"), Diagnostics.Num(), Expected)) return;
			for (int32 i = 0; i < Expected; ++i)
			{
				TestEqual(TEXT("诊断理由"), Diagnostics[i].Reason, FString(Reason));
				TestEqual(TEXT("预览与对局逐字一致"), Diagnostics[i].Reason, PreviewResult.BindingDiagnostics[i].Reason);
				TestEqual(TEXT("预览与对局槽位一致"), Diagnostics[i].Slot.SlotIndex, PreviewResult.BindingDiagnostics[i].Slot.SlotIndex);
			}
			if (!TestTrue(TEXT("无效辅印不阻断技能"), AdvanceToSkillAsk(K, Err)) || !TestTrue(TEXT("确认发动"), K.SubmitDecision(Reply(K, true), Err))) return;
			TestEqual(TEXT("无效辅印不改变阈值"), K.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 1000);
		}
	};
	CheckDemo({ SupportSlot(0, TEXT("SSEAL_ORPHAN")), SupportSlot(1, TEXT("SSEAL_ORPHAN")) }, 2, TEXT("Inactive: TargetSkillMissing"));
	CheckDemo({ SupportSlot(0, TEXT("SSEAL_UNSUP_NUM")) }, 1, TEXT("Inactive: UnsupportedNumericParam"));

	FHKBattleFlowKernel Bad;
	TestFalse(TEXT("正式模式拒绝原生专属主印"), Bad.TryStart(MakeConfig(MakeS27BattleRequest(Snap, EHeroKillLoadoutMode::Official, 5, 10, { MainSlot(0, TEXT("MSEAL_EX")) }), false), Err));
	TestEqual(TEXT("拒绝后没有产生事实"), Bad.GetPublishedFacts().Num(), 0);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7BeforeStrikeNonStrikeTest, "HeroKill.M5.R7.Loadout.BeforeStrikeDamageIgnoresNonStrike", HeroKillM5R7Loadout::Flags)
bool FHKM5R7BeforeStrikeNonStrikeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Loadout;
	const TCHAR* SkillId = TEXT("SKILL_R7_BEFORE_STRIKE_ONLY");
	FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2701ULL, 2701001ULL, { SkillId }, {}, {
		{ SkillId, MakeSkill(SkillId, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("BeforeStrikeDamage"), TEXT("Other"), 10000, MakeEffect(TEXT("EFF_MODIFY_DAMAGE"), TEXT("DamageDelta"), 1)) } });
	FHKBattleFlowStartConfig Cfg = MakeConfig(Req, true);
	Cfg.Seats[1].MaxHp = 6;
	Cfg.Seats[1].InitialHp = 6;

	FString Err;
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }

	// 非杀伤害（独立技能伤与决斗伤）必须发布 H02（且补填 TurnOwnerSeat），但绝不触发 BeforeStrikeDamage 配装监听。
	for (const EHKDamageCategory NonStrikeCat : { EHKDamageCategory::IndependentSkill, EHKDamageCategory::Duel })
	{
		const int32 HpBefore = K.FindPlayer(1)->CurrentHp;
		FHKDamageInput Dmg;
		Dmg.SourceSeat = 0;
		Dmg.TargetSeat = 1;
		Dmg.Category = NonStrikeCat;
		Dmg.BaseAmount = 1;
		uint64 DmgEv = 0ULL;
		if (!TestTrue(TEXT("发起非杀伤害"), K.TryBeginDamage(Dmg, DmgEv, Err))) { AddError(Err); return false; }
		TestEqual(TEXT("非杀伤害不触发杀伤前增伤"), K.FindPlayer(1)->CurrentHp, HpBefore - 1);
	}
	const FHKSourceInstance* InstAfterNonStrike = FindSource(K, 0, SkillId);
	if (!TestNotNull(TEXT("技能来源存在"), InstAfterNonStrike)) return false;
	TestEqual(TEXT("非杀伤害后计次仍为 0"), InstAfterNonStrike->UsedThisMatch, 0);
	TestFalse(TEXT("非杀伤害不误写 ListenerSkipped"), K.GetExecutionLog().ContainsByPredicate([&](const FString& Line)
	{
		return Line.Contains(TEXT("ListenerSkipped")) && Line.Contains(SkillId);
	}));
	bool bCheckedH02TurnOwner = false;
	for (const FHKAtomicFactRecord& Fact : K.GetPublishedFacts())
	{
		if (Fact.Moment == EHKAtomicMoment::H02)
		{
			bCheckedH02TurnOwner = true;
			TestEqual(TEXT("H02 事实补填 TurnOwnerSeat"), Fact.Participants.TurnOwnerSeat, K.GetTurnOwnerSeat());
		}
	}
	TestTrue(TEXT("确实发布了 H02 事实"), bCheckedH02TurnOwner);

	// 实杀伤害命中时正常触发 BeforeStrikeDamage 增伤。
	const int32 HpBeforeStrike = K.FindPlayer(1)->CurrentHp;
	FHKStrikeActionInput Strike;
	Strike.AttackerSeat = 0;
	Strike.BackingCardIds = { FindCard(K, 0, TEXT("CARD_STRIKE")) };
	Strike.TargetSeats = { 1 };
	uint64 StrikeEv = 0ULL;
	if (!TestTrue(TEXT("正式出杀"), K.TryBeginStrike(Strike, StrikeEv, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("席 1 放弃出闪"), DeclineAll(K, Err))) return false;
	TestEqual(TEXT("实杀命中正常触发增伤 +1"), K.FindPlayer(1)->CurrentHp, HpBeforeStrike - 2);
	TestEqual(TEXT("实杀命中后计次为 1"), FindSource(K, 0, SkillId)->UsedThisMatch, 1);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7DeadSeatGlobalSealTest, "HeroKill.M5.R7.Loadout.DeadSeatGlobalSupportSealInactive", HeroKillM5R7Loadout::Flags)
bool FHKM5R7DeadSeatGlobalSealTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Loadout;
	const TCHAR* SkillId = TEXT("SKILL_R7_GLOBAL_TARGET");
	FHeroKillSkillDefinition Skill = MakeSkill(SkillId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 1000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Skill.LimitPerTurn = 0;
	FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2702ULL, 2702001ULL, { SkillId }, {}, { { SkillId, Skill } });
	Req.Seat1Hero.SupportSealSlotCount = 1;
	FHeroKillSupportSealDefinition GlobalSeal = MakeIntSeal(TEXT("SEAL_R7_GLOBAL_PROB"), SkillId, EHeroKillSealModifierKind::Probability, EHeroKillSealModifierOp::AddBp, TEXT("BaseProbBp"), 3000);
	GlobalSeal.Modifiers[0].Scope = EHeroKillSealBindingScope::Global;
	Req.SupportSealsById.Add(GlobalSeal.SealId, GlobalSeal);
	Req.Seat1Seals = { SupportSlot(0, TEXT("SEAL_R7_GLOBAL_PROB")) };

	// 三人局：击杀席 1 后席 2 仍存活，对局继续，验证阵亡席位的 Global 辅印立即失活。
	FHKBattleFlowStartConfig Cfg = MakeConfig(Req, false, 3);
	Cfg.Seats[1].MaxHp = 1;
	Cfg.Seats[1].InitialHp = 1;
	Cfg.Seats[2].MaxHp = 4;
	Cfg.Seats[2].InitialHp = 4;

	FString Err;
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("三人局开局成功"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("席 1 存活时全局辅印诊断为空"), K.GetSeatLoadoutDiagnostics(1).IsEmpty());

	if (!TestTrue(TEXT("席 1 存活时进入第一次技能确认"), AdvanceToSkillAsk(K, Err))) return false;
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	if (!TestTrue(TEXT("确认发动吃到全局辅印"), K.SubmitDecision(Reply(K, true), Err))) return false;
	TestEqual(TEXT("席 1 存活时阈值吃到 Global +3000"), K.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 4000);

	// 推进至出牌阶段并击杀席 1。
	if (!TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlay(K, Err))) return false;
	FHKDamageInput KillSeat1;
	KillSeat1.SourceSeat = 0;
	KillSeat1.TargetSeat = 1;
	KillSeat1.Category = EHKDamageCategory::IndependentSkill;
	KillSeat1.BaseAmount = 1;
	uint64 KillEv = 0ULL;
	if (!TestTrue(TEXT("发起致命伤击杀席 1"), K.TryBeginDamage(KillSeat1, KillEv, Err)) || !TestTrue(TEXT("放弃濒死救援"), DeclineAll(K, Err))) { AddError(Err); return false; }
	TestFalse(TEXT("席 1 已阵亡"), K.FindPlayer(1)->bAlive);
	TestEqual(TEXT("席 2 存活，对局仍在进行"), K.GetOutcome(), EHKBattleOutcome::InProgress);
	TestFalse(TEXT("席 1 阵亡后诊断同步体现辅印失活"), K.GetSeatLoadoutDiagnostics(1).IsEmpty());

	// 结束出牌进入后续阶段开始，席 0 再次发动同一技能，不再吃到已阵亡席 1 的 Global 辅印。
	if (!TestTrue(TEXT("结束出牌阶段"), K.TryEndPlay(0, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("席 1 阵亡后进入下一次技能确认"), AdvanceToSkillAsk(K, Err))) return false;
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	if (!TestTrue(TEXT("席 1 阵亡后确认发动"), K.SubmitDecision(Reply(K, true), Err))) return false;
	TestEqual(TEXT("席 1 阵亡后 Global 辅印失活，阈值回到 1000"), K.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 1000);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R7InvalidatedCostNextSkillTest, "HeroKill.M5.R7.Loadout.InvalidatedCostDoesNotSwallowNextSkill", HeroKillM5R7Loadout::Flags)
bool FHKM5R7InvalidatedCostNextSkillTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R7Loadout;
	const TCHAR* SkillAId = TEXT("SKILL_R7_COST_A");
	const TCHAR* SkillBId = TEXT("SKILL_R7_NOASK_B");
	FHeroKillSkillDefinition SkillA = MakeSkill(SkillAId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
	SkillA.bAskBeforeRoll = true;
	SkillA.Cost.DiscardCount = SkillA.CostDiscardCount = 1;
	SkillA.Priority = 10;
	FHeroKillSkillDefinition SkillB = MakeSkill(SkillBId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	SkillB.bAskBeforeRoll = false;

	FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2703ULL, 2703001ULL, { SkillAId, SkillBId }, {}, {
		{ SkillAId, SkillA },
		{ SkillBId, SkillB } });
	FHKBattleFlowStartConfig Cfg = MakeConfig(Req, false);

	FString Err;
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }

	// 在费用移牌 C04 子窗挂起，以便在费用子树执行期间封锁 SkillA，触发 StepWindowFrame 的 Invalidated 分支。
	FHKFlowListenerSpec SuspendSpec;
	SuspendSpec.Registration.OwnerSeat = 1;
	SuspendSpec.Registration.SkillId = TEXT("PROBE_COST_SUSPEND");
	SuspendSpec.Registration.HandlerId = TEXT("H_PROBE_COST_SUSPEND");
	SuspendSpec.Registration.Channel = EHKSourceChannel::EventListener;
	SuspendSpec.Registration.ListenMoment = EHKAtomicMoment::C09;
	SuspendSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	SuspendSpec.Action = EHKFlowListenerAction::SuspendConfirmOnly;
	SuspendSpec.bAskConfirm = true;
	uint64 ProbeId = 0ULL;
	if (!TestTrue(TEXT("注册 C04 挂起探针"), K.TestOnly_AddListener(SuspendSpec, ProbeId, Err))) { AddError(Err); return false; }

	if (!TestTrue(TEXT("推进至 SkillA 确认"), AdvanceToSkillAsk(K, Err))) return false;
	const FHKSourceInstance* SrcA = FindSource(K, 0, SkillAId);
	const FHKSourceInstance* SrcB = FindSource(K, 0, SkillBId);
	if (!TestNotNull(TEXT("SkillA 来源存在"), SrcA) || !TestNotNull(TEXT("SkillB 来源存在"), SrcB)) return false;
	TestEqual(TEXT("SkillA 确认前 SkillB 尚未执行"), SrcB->UsedThisMatch, 0);

	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
	if (!TestTrue(TEXT("席 0 有足够手牌支付费用"), HandBefore >= 1)) return false;
	const int32 CostCardId = K.GetZones().GetHandCards(0)[0];
	if (!TestTrue(TEXT("接受 SkillA 并支付 1 张弃牌费用"), K.SubmitDecision(Reply(K, true, { CostCardId }), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("费用子树在 C04 挂起"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 1)) return false;

	// 在费用子树中封锁 SkillA，使返回父监听窗后命中 Invalidated 分支。
	if (!TestTrue(TEXT("费用子树期间封锁 SkillA"), K.TryDisableSourceByToken(SrcA->SourceInstanceId, TEXT("LOCK_COST_CHILD"), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("结束 C04 子窗挂起"), K.SubmitDecision(Reply(K, false), Err))) { AddError(Err); return false; }

	TestEqual(TEXT("SkillA 失效后不执行"), FindSource(K, 0, SkillAId)->UsedThisMatch, 0);
	TestEqual(TEXT("同窗后续无询问 SkillB 不被吞噬且正常执行"), FindSource(K, 0, SkillBId)->UsedThisMatch, 1);
	TestEqual(TEXT("手牌变化为 -1(费用)+1(SkillB摸牌)=原数"), K.GetZones().GetHandCards(0).Num(), HandBefore);
	if (TestTrue(TEXT("产生 SkillB 的概率判定记录"), K.GetProbabilityRuntime().GetRecords().Num() >= 1))
	{
		TestEqual(TEXT("最后一条判定记录属于 SkillB"), K.GetProbabilityRuntime().GetRecords().Last().SourceId, FString(SkillBId));
	}
	return !HasAnyErrors();
}
#endif
