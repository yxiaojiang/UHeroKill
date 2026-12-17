// 版权与工程归属：HeroKill
// 职责：覆盖印槽校验与旧配装保护、运行时绑定、换级、同名策略和待确认来源撤销。
// 依赖：对局、印静态值模型及共用技能测试夹具。
// 生命周期边界：仅在 Editor 自动化测试内使用合成印及技能。

#include "Misc/AutomationTest.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "HeroKillS21Fixture.h"

namespace
{
	const TCHAR* SealSkill = TEXT("SKILL_S24_MAIN");
	const TCHAR* MainId = TEXT("MAIN_S24");
	const TCHAR* SupportId = TEXT("SUPPORT_S24");

	FHeroKillBattleStartRequest MakeSealRequest(EHeroKillSameNameConflictPolicy Policy)
	{
		FHeroKillSkillDefinition Skill;
		Skill.SkillId = SealSkill;
		Skill.Name = TEXT("印技");
		Skill.SourceCategory = EHeroKillSkillDefSource::MainSeal;
		Skill.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
		Skill.ListenTiming = TEXT("OnSealTest");
		Skill.TargetRule = TEXT("Self");
		Skill.bAskBeforeRoll = true;
		Skill.BaseProbBp = 3000;
		Skill.Tags.Add(TEXT("TestSeal"));
		FHeroKillEffectSpec Effect;
		Effect.HandlerId = TEXT("EFF_DRAW_CARDS");
		Effect.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		Skill.Effects.Add(Effect);
		FHeroKillBattleStartRequest Request = HeroKillS21TestInternal::MakeBaseRequest(2401, 2401, {}, {}, {{SealSkill, Skill}});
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealBindingsTest, "HeroKill.S24.Seals.AtomicSlotsBindingsAndLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS24SealBindingsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	FHeroKillBattle Battle;
	FString Error;
	FHeroKillSealSlotError SlotError;
	FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Reject);
	Request.Seat0Seals.Add({EHeroKillSealCategory::Support, 0, TEXT("SUPPORT_S24_CONFLICT"), 1});
	if (!TestTrue(TEXT("孤儿辅印可以随方案入局"), Battle.TryStart(Request, Error))) return false;
	const auto Diagnostics = Battle.GetSealBindingDiagnostics(0);
	if (!TestEqual(TEXT("目标缺失时产生一条诊断"), Diagnostics.Num(), 1)) return false;
	TestEqual(TEXT("孤儿诊断携带状态"), Diagnostics[0].Reason, FString(TEXT("Inactive: TargetSkillMissing")));
	TestEqual(TEXT("孤儿诊断携带槽位"), Diagnostics[0].Slot.SlotIndex, 0);
	TestEqual(TEXT("孤儿诊断携带标签"), Diagnostics[0].Target, FString(TEXT("TestSeal")));

	const auto CheckRejected = [&](const FHeroKillSealSlot& Slot, const TCHAR* Reason)
	{
		TestFalse(TEXT("非法印槽改动应拒绝"), Battle.TrySetSealSlot(0, Slot, SlotError));
		TestTrue(TEXT("拒绝时返回具体原因"), SlotError.Reason.Contains(Reason));
		const auto Slots = Battle.GetSealLoadout(0);
		TestTrue(TEXT("原辅印槽保存完整"), Slots.Num() == 1 && Slots[0].SealId == TEXT("SUPPORT_S24_CONFLICT"));
	};
	CheckRejected({EHeroKillSealCategory::Main, 2, MainId, 1}, TEXT("超出容量"));
	CheckRejected({EHeroKillSealCategory::Support, 1, MainId, 1}, TEXT("类别"));
	CheckRejected({EHeroKillSealCategory::Main, 0, MainId, 2}, TEXT("等级"));
	CheckRejected({EHeroKillSealCategory::Main, 0, TEXT("MAIN_S24_FORBIDDEN"), 1}, TEXT("不适用"));
	CheckRejected({EHeroKillSealCategory::Main, 0, TEXT("MAIN_S24_CONFLICT"), 1}, TEXT("互斥"));
	TestTrue(TEXT("互斥错误定位原辅槽"), SlotError.ConflictingSlot.IsSet()
		&& SlotError.ConflictingSlot->Category == EHeroKillSealCategory::Support);

	if (!TestTrue(TEXT("主槽装配后辅印自动绑定"),
		Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Main, 0, MainId, 1}, SlotError))) return false;
	TestTrue(TEXT("目标出现后清除孤儿诊断"), Battle.GetSealBindingDiagnostics(0).IsEmpty());
	const uint64 InstanceId = FindInstId(Battle, 0, SealSkill);
	if (!TestTrue(TEXT("主印技能已注册"), InstanceId != 0)
		|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error))) return false;
	for (const int32 Level : {1, 2})
	{
		if (!TestTrue(TEXT("辅印换级"), Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Support, 0, SupportId, Level}, SlotError))) return false;
		TArray<FHeroKillProbModifier> Mods;
		Battle.AppendSealProbabilityModifiers(*Battle.GetSkillRegistry().Find(InstanceId), 0, Mods);
		FHeroKillProbPipelineResult Pipeline;
		TestTrue(TEXT("印修正可经流水线计算"), FHeroKillProbPipeline::TryEvaluate(3000, Mods, Pipeline, Error));
		TestEqual(TEXT("换级实时更新阈值"), Pipeline.Final, 3000 + 1000 * Level);
		TestTrue(TEXT("概率日志包含辅印修正 ID"), FString::Join(Pipeline.Log, TEXT(" ")).Contains(TEXT("S24_PROB")));
		FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Success);
		if (!TestTrue(TEXT("发出主印技能确认"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnSealTest"), true, 0, {}, Error))
			|| !TestTrue(TEXT("确认按新等级结算"), SubmitSimpleResponse(Battle, TEXT("Activate"), Error))) return false;
		const FHeroKillSkillExecutionRecord& Record = Battle.GetSkillExecutionLog().Last();
		TestEqual(TEXT("运行时判定阈值随等级刷新"), Record.FinalThreshold, Pipeline.Final);
		TestTrue(TEXT("运行时锁定日志保留修正来源"), FString::Join(Record.LockedModifierLog, TEXT(" ")).Contains(TEXT("S24_PROB")));
	}
	TestTrue(TEXT("卸主印后辅印恢复孤儿诊断"), Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Main, 0, FString(), 1}, SlotError)
		&& Battle.GetSealBindingDiagnostics(0).Num() == 1);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealAnchorsTest, "HeroKill.S24.Seals.MainSourceDequeueAndConfirm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS24SealAnchorsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	FHeroKillBattle Battle;
	FString Error;
	FHeroKillSealSlotError SlotError;
	FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	FHeroKillSkillDefinition& CostSkill = Request.SkillsById.FindChecked(SealSkill);
	CostSkill.Cost.DiscardCount = CostSkill.CostDiscardCount = 1;
	Request.Seat0Seals.Add({EHeroKillSealCategory::Main, 0, MainId, 1});
	if (!TestTrue(TEXT("主印入局"), Battle.TryStart(Request, Error))
		|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error))) return false;
	const uint64 OldId = FindInstId(Battle, 0, SealSkill);
	FHeroKillSkillQueue Queue;
	FHeroKillSkillTrigger Trigger;
	Trigger.StableInstanceId = OldId;
	Queue.Add(Trigger);
	FHeroKillSkillRecheckContext Context;
	Context.Battle = &Battle;
	Context.bHasTargetSeat = true;
	Context.TargetSeat = 0;
	FHeroKillSkillSkip Skip;
	TestTrue(TEXT("在位主印通过出队重验"), Queue.TryPrepareExecute(0, Battle.GetSkillRegistry(), Context, Skip));
	if (!TestTrue(TEXT("主印技能进入确认请求"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnSealTest"), true, 0, {}, Error))) return false;

	TestTrue(TEXT("其他主槽装配同名"), Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Main, 1, MainId, 1}, SlotError));
	TestTrue(TEXT("其他座位装配同名"), Battle.TrySetSealSlot(1, {EHeroKillSealCategory::Main, 0, MainId, 1}, SlotError));
	TestTrue(TEXT("替换挂起技能的原主槽"), Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Main, 0, TEXT("MAIN_S24_CONFLICT"), 1}, SlotError));
	TestFalse(TEXT("旧实例出队不能借同名来源通过"), Queue.TryPrepareExecute(0, Battle.GetSkillRegistry(), Context, Skip));
	TestEqual(TEXT("出队定位来源已不在位"), Skip.Reason, FString(TEXT("来源已不在位")));
	const TArray<int32> Hand = Battle.GetZones().GetHandCards(0);
	const uint64 Before = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
	if (!TestNotNull(TEXT("旧确认仍可递交给重验点"), Open) || !TestTrue(TEXT("有可用于支付的牌"), !Hand.IsEmpty())) return false;
	FHeroKillResponse Response;
	Response.BattleId = Battle.GetBattleId();
	Response.RequestSeq = Open->RequestSeq;
	Response.ResponderSeat = Open->ResponderSeat;
	Response.Kind = Open->Kind;
	Response.ChosenAction = TEXT("Activate");
	Response.CostEntityCardIds.Add(Hand[0]);
	TestTrue(TEXT("带有效费用牌确认旧请求仍正常跳过"), Battle.TrySubmitResponse(Response, Error));
	TestTrue(TEXT("确认前来源失效时手牌零变更"), Battle.GetZones().GetHandCards(0) == Hand);
	TestEqual(TEXT("旧请求不消耗随机流"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), Before);
	TestEqual(TEXT("旧请求不消耗次数"), Battle.GetSkillRegistry().Find(OldId)->UsedThisMatch, 0);
	TestTrue(TEXT("确认日志记录失效原因"), Battle.GetSkillExecutionLog().ContainsByPredicate([OldId](const FHeroKillSkillExecutionRecord& Record)
	{
		return Record.StableInstanceId == OldId && Record.SkipReason == TEXT("来源已不在位");
	}));

	// 即使注册表条目仍标记在位，来自其他座位的主槽锚点也不能通过重验。
	const uint64 OtherId = FindInstId(Battle, 1, SealSkill);
	const auto* Other = Battle.GetSkillRegistry().Find(OtherId);
	if (!TestNotNull(TEXT("另一个座位有真实同名授予"), Other)) return false;
	auto& Registry = FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle);
	FHeroKillSkillDefinition Policy = CostSkill;
	Policy.SameNamePolicy = EHeroKillSameNameConflictPolicy::Independent;
	FHeroKillSkillInstance Misbound;
	uint64 ContributorId = 0;
	if (!TestTrue(TEXT("注入注册状态在位但锚点属于另一座位的条目"), Registry.TryRegisterWithPolicy(0,
		EHeroKillSkillInstanceSource::MainSeal, Policy, 0, FString(), 0, Misbound, ContributorId, Error, Other->BoundMainSealId)))
	{
		return false;
	}
	TestFalse(TEXT("实时重验拒绝跨座位锚点"), Registry.TryRecheck(Misbound.StableInstanceId, Context, Skip));
	TestEqual(TEXT("跨座位锚点报告来源已不在位"), Skip.Reason, FString(TEXT("来源已不在位")));
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealDuplicatePolicyTest, "HeroKill.S24.Seals.DuplicatePoliciesAndIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS24SealDuplicatePolicyTest::RunTest(const FString& Parameters)
{
	for (const EHeroKillSameNameConflictPolicy Policy : {EHeroKillSameNameConflictPolicy::Reject,
		EHeroKillSameNameConflictPolicy::Merge, EHeroKillSameNameConflictPolicy::Independent})
	{
		FHeroKillBattle Battle;
		FString Error;
		FHeroKillSealSlotError SlotError;
		FHeroKillBattleStartRequest Request = MakeSealRequest(Policy);
		Request.Seat0Seals.Add({EHeroKillSealCategory::Main, 0, MainId, 1});
		Request.Seat0Seals.Add({EHeroKillSealCategory::Support, 0, SupportId, 1});
		if (!TestTrue(TEXT("初始槽位入局"), Battle.TryStart(Request, Error))) return false;
		const uint64 OriginalId = HeroKillS21TestInternal::FindInstId(Battle, 0, SealSkill);
		const bool bReject = Policy == EHeroKillSameNameConflictPolicy::Reject;
		TestEqual(TEXT("主印同名策略"), Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Main, 1, MainId, 1}, SlotError), !bReject);
		TestEqual(TEXT("辅印同名策略"), Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Support, 1, SupportId, 2}, SlotError), !bReject);
		const auto* Instance = Battle.GetSkillRegistry().Find(OriginalId);
		if (!TestNotNull(TEXT("保留原主印实例"), Instance)) return false;
		TArray<FHeroKillProbModifier> Modifiers;
		Battle.AppendSealProbabilityModifiers(*Instance, 0, Modifiers);
		TestEqual(TEXT("合并辅印对实例只应用一份"), Modifiers.Num(), Policy == EHeroKillSameNameConflictPolicy::Independent ? 2 : 1);
		const int32 ExpectedInstances = Policy == EHeroKillSameNameConflictPolicy::Independent ? 2 : 1;
		TestEqual(TEXT("合并共享实例，独立策略拆开实例"), Battle.GetSkillRegistry().Num(), ExpectedInstances);
		auto& Registry = FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle);
		TestTrue(TEXT("记录原主印计次"), Registry.TryIncrementUsage(OriginalId, Error));
		TestTrue(TEXT("卸下另一主槽"), Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Main, 1, FString(), 1}, SlotError));
		TestTrue(TEXT("原主印仍在位"), Battle.GetSkillRegistry().Find(OriginalId)->bPresent);
		TestEqual(TEXT("另一槽卸除保留原技能计次"), Battle.GetSkillRegistry().Find(OriginalId)->UsedThisMatch, 1);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealTargetScopeTest, "HeroKill.S24.Seals.TargetScopePreviewAndSettlement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS24SealTargetScopeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	FHeroKillSkillDefinition& Skill = Request.SkillsById.FindChecked(SealSkill);
	Skill.TargetRule = TEXT("Any");
	Skill.Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
	FHeroKillSealModifierDefinition& Modifier = Request.SupportSealsById.FindChecked(SupportId).Modifiers[0];
	Modifier.Scope = EHeroKillSealBindingScope::Target;
	Modifier.TargetMainSlotIndex = INDEX_NONE;
	Modifier.TargetSkillTag.Reset();
	Modifier.TargetSkillId = SealSkill;
	Request.Seat1Hero.SupportSealSlotCount = 1;
	Request.Seat0Seals = {{EHeroKillSealCategory::Main, 0, MainId, 1}, {EHeroKillSealCategory::Support, 0, SupportId, 1}};
	Request.Seat1Seals = {{EHeroKillSealCategory::Support, 0, SupportId, 2}};
	FHeroKillBattle Battle;
	FString Error;
	if (!TestTrue(TEXT("双方辅印开局"), Battle.TryStart(Request, Error))
		|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error))) return false;

	const int32 TargetSeats[] = {1, 0, INDEX_NONE};
	for (const int32 TargetSeat : TargetSeats)
	{
		for (const int32 SealSeat : {0, 1})
		{
			const auto Diagnostics = Battle.GetSealBindingDiagnostics(SealSeat, TargetSeat);
			TestEqual(TEXT("预览只激活事件目标座位的印"), Diagnostics.Num(), SealSeat == TargetSeat ? 0 : 1);
			if (!Diagnostics.IsEmpty())
			{
				TestEqual(TEXT("未命中诊断保留技能 ID"), Diagnostics[0].Target, FString(SealSkill));
				TestEqual(TEXT("未命中诊断保留印持有者"), Diagnostics[0].OwnerSeat, SealSeat);
			}
		}
		FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Fail);
		if (!TestTrue(TEXT("触发目标作用域夹具技能"), FHeroKillSkillExecutor::TryTriggerTiming(
			Battle, Skill.ListenTiming, TargetSeat != INDEX_NONE, TargetSeat, {}, Error))
			|| !TestTrue(TEXT("完成技能确认"), SubmitSimpleResponse(Battle, TEXT("Activate"), Error))) return false;

		const FHeroKillSkillExecutionRecord& Record = Battle.GetSkillExecutionLog().Last();
		const int32 Expected = TargetSeat == 1 ? 5000 : (TargetSeat == 0 ? 4000 : 3000);
		TestEqual(TEXT("运行阈值仅包含事件目标持有的辅印"), Record.FinalThreshold, Expected);
		for (const int32 SealSeat : {0, 1})
		{
			const FString Key = FString::Printf(TEXT("Support:%d:%s:"), SealSeat, SupportId);
			TestEqual(TEXT("判定日志与目标座位预览一致"),
				FString::Join(Record.LockedModifierLog, TEXT(" ")).Contains(Key), SealSeat == TargetSeat);
		}
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealBindingIsolationTest, "HeroKill.S24.Seals.SkillIdAndSlotIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS24SealBindingIsolationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	const TCHAR* InnateId = TEXT("SKILL_S24_INNATE");
	const TCHAR* OtherInnateId = TEXT("SKILL_S24_OTHER_INNATE");
	const TCHAR* InnateSupportId = TEXT("SUPPORT_S24_INNATE");
	FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	FHeroKillSkillDefinition Innate = Request.SkillsById.FindChecked(SealSkill);
	Innate.SourceCategory = EHeroKillSkillDefSource::Innate;
	Innate.SkillId = InnateId;
	Request.SkillsById.Add(InnateId, Innate);
	Innate.SkillId = OtherInnateId;
	Request.SkillsById.Add(OtherInnateId, Innate);
	Request.Seat0Hero.InnateSkillIds = {InnateId, OtherInnateId};
	FHeroKillSupportSealDefinition InnateSupport = Request.SupportSealsById.FindChecked(SupportId);
	InnateSupport.SealId = InnateSupportId;
	InnateSupport.Modifiers[0].Scope = EHeroKillSealBindingScope::Owner;
	InnateSupport.Modifiers[0].TargetMainSlotIndex = INDEX_NONE;
	InnateSupport.Modifiers[0].TargetSkillTag.Reset();
	InnateSupport.Modifiers[0].TargetSkillId = InnateId;
	Request.SupportSealsById.Add(InnateSupportId, InnateSupport);
	FHeroKillSealModifierDefinition& MainModifier = Request.SupportSealsById.FindChecked(SupportId).Modifiers[0];
	MainModifier.TargetSkillTag.Reset();
	MainModifier.TargetSkillId = SealSkill;
	MainModifier.TargetMainSlotIndex = 1;
	Request.Seat0Seals = {{EHeroKillSealCategory::Main, 0, MainId, 1},
		{EHeroKillSealCategory::Support, 0, InnateSupportId, 1}, {EHeroKillSealCategory::Support, 1, SupportId, 2}};

	FHeroKillBattle Battle;
	FString Error;
	FHeroKillSealSlotError SlotError;
	if (!TestTrue(TEXT("初始配装含自带技能及异槽主印"), Battle.TryStart(Request, Error))) return false;
	const uint64 InnateInstance = FindInstId(Battle, 0, InnateId);
	const uint64 OtherInnate = FindInstId(Battle, 0, OtherInnateId);
	const uint64 MainSlot0 = FindInstId(Battle, 0, SealSkill);
	if (!TestTrue(TEXT("装上指定主槽的同名技能"), Battle.TrySetSealSlot(0,
		{EHeroKillSealCategory::Main, 1, MainId, 1}, SlotError))) return false;
	const FHeroKillSkillInstance* Slot1 = Battle.GetSkillRegistry().GetAllInstances().FindByPredicate([MainSlot0](const FHeroKillSkillInstance& Instance)
	{
		return Instance.DefId == SealSkill && Instance.StableInstanceId != MainSlot0;
	});
	if (!TestNotNull(TEXT("同名技能有独立主槽实例"), Slot1)) return false;
	const uint64 MainSlot1 = Slot1->StableInstanceId;
	const auto CheckBinding = [&](uint64 Id, int32 Expected)
	{
		const FHeroKillSkillInstance* Instance = Battle.GetSkillRegistry().Find(Id);
		if (!TestNotNull(TEXT("绑定检查需要技能实例"), Instance)) return;
		TArray<FHeroKillProbModifier> Mods;
		Battle.AppendSealProbabilityModifiers(*Instance, 0, Mods);
		if (TestEqual(TEXT("修正只命中指定技能与槽位"), Mods.Num(), Expected == 0 ? 0 : 1) && Expected != 0)
		{
			TestEqual(TEXT("单槽修正值保持独立"), Mods[0].Amount, Expected);
		}
	};
	TestTrue(TEXT("双主槽在位时指定槽匹配"), Battle.GetSealBindingDiagnostics(0).IsEmpty());
	CheckBinding(InnateInstance, 1000);
	CheckBinding(OtherInnate, 0);
	CheckBinding(MainSlot0, 0);
	CheckBinding(MainSlot1, 2000);

	auto& Registry = FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle);
	TestTrue(TEXT("记录自带技能计次"), Registry.TryIncrementUsage(InnateInstance, Error));
	TestTrue(TEXT("卸下仅修正英雄自带技的辅槽"), Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Support, 0, FString(), 1}, SlotError));
	CheckBinding(InnateInstance, 0);
	CheckBinding(MainSlot1, 2000);
	const auto* InnateAfter = Battle.GetSkillRegistry().Find(InnateInstance);
	TestTrue(TEXT("自带技能仍在位且保留计次"), InnateAfter != nullptr && InnateAfter->bPresent && InnateAfter->UsedThisMatch == 1);
	TestTrue(TEXT("卸下指定主槽"), Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Main, 1, FString(), 1}, SlotError));
	const auto Diagnostics = Battle.GetSealBindingDiagnostics(0);
	if (TestEqual(TEXT("另一个同名主槽在位仍报告孤儿"), Diagnostics.Num(), 1))
	{
		TestEqual(TEXT("孤儿原因"), Diagnostics[0].Reason, FString(TEXT("Inactive: TargetSkillMissing")));
		TestEqual(TEXT("只有保留辅槽报告孤儿"), Diagnostics[0].Slot.SlotIndex, 1);
	}
	CheckBinding(MainSlot0, 0);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24MainSealLevelTest, "HeroKill.S24.Seals.MainSealLevelAtConfirmation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS24MainSealLevelTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;
	FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	Request.SkillsById.FindChecked(SealSkill).Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
	FHeroKillMainSealDefinition& Main = Request.MainSealsById.FindChecked(MainId);
	Main.MaxLevel = 2;
	FHeroKillSealLevelDefinition& Upgraded = Main.Levels.AddDefaulted_GetRef();
	Upgraded.Level = 2;
	Upgraded.SkillLevels.Add(SealSkill, 3);
	Upgraded.Parameters.Add(TEXT("BaseProbBp"), FHeroKillEffectParamValue::MakeInt(6000));
	Upgraded.Parameters.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(2));
	Request.Seat0Seals = {{EHeroKillSealCategory::Main, 0, MainId, 1}, {EHeroKillSealCategory::Main, 1, MainId, 1}};
	FHeroKillBattle Battle;
	FString Error;
	FHeroKillSealSlotError SlotError;
	if (!TestTrue(TEXT("两个主槽同时入局"), Battle.TryStart(Request, Error))
		|| !TestTrue(TEXT("进入出牌阶段"), AdvanceToPlay(Battle, Error))) return false;
	const uint64 FirstId = FindInstId(Battle, 0, SealSkill);
	const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
	if (!TestTrue(TEXT("按原等级发出确认请求"), FHeroKillSkillExecutor::TryTriggerTiming(
		Battle, TEXT("OnSealTest"), true, 0, {}, Error))
		|| !TestTrue(TEXT("等待确认期间只升第一个主槽"),
			Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Main, 0, MainId, 2}, SlotError))) return false;

	FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Success);
	if (!TestTrue(TEXT("原实例确认后按新等级发动"), SubmitSimpleResponse(Battle, TEXT("Activate"), Error))) return false;
	const auto ConfirmEffectTarget = [&]()
	{
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (!TestTrue(TEXT("成功判定后挂起选目标"), Open != nullptr && Open->Kind == EHeroKillRequestKind::SkillEffectTarget)) return false;
		FHeroKillResponse Response;
		Response.BattleId = Battle.GetBattleId();
		Response.RequestSeq = Open->RequestSeq;
		Response.ResponderSeat = Open->ResponderSeat;
		Response.Kind = Open->Kind;
		Response.ChosenAction = TEXT("SelectTarget");
		Response.ChosenTargetSeat = 0;
		return TestTrue(TEXT("提交技能效果目标"), Battle.TrySubmitResponse(Response, Error));
	};
	if (!TestTrue(TEXT("确认后降级不改变已锁定效果"),
		Battle.TrySetSealSlot(0, {EHeroKillSealCategory::Main, 0, MainId, 1}, SlotError)) || !ConfirmEffectTarget()) return false;
	const FHeroKillSkillExecutionRecord& First = Battle.GetSkillExecutionLog().Last();
	TestEqual(TEXT("换级沿用原技能实例"), First.StableInstanceId, FirstId);
	TestEqual(TEXT("按等级表锁定授予技能等级"), First.SkillLevel, 3);
	TestEqual(TEXT("确认使用新等级基础万分比"), First.FinalThreshold, 6000);
	TestEqual(TEXT("只增加当前主槽的摸牌数"), Battle.GetZones().GetHandCards(0).Num(), HandBefore + 2);
	FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Success);
	if (!TestTrue(TEXT("确认第二个主槽的技能"), SubmitSimpleResponse(Battle, TEXT("Activate"), Error))
		|| !ConfirmEffectTarget()) return false;
	const FHeroKillSkillExecutionRecord& Second = Battle.GetSkillExecutionLog().Last();
	TestNotEqual(TEXT("另一主槽仍是独立实例"), Second.StableInstanceId, FirstId);
	TestEqual(TEXT("另一主槽等级仍为 1"), Second.SkillLevel, 1);
	TestEqual(TEXT("另一主槽基础万分比未被改写"), Second.FinalThreshold, 3000);
	TestEqual(TEXT("另一主槽仍只摸一张"), Battle.GetZones().GetHandCards(0).Num(), HandBefore + 3);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS24SealModifierKeysTest, "HeroKill.S24.Seals.StableModifierKeysAndLevelOverrides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS24SealModifierKeysTest::RunTest(const FString& Parameters)
{
	FHeroKillBattleStartRequest Request = MakeSealRequest(EHeroKillSameNameConflictPolicy::Independent);
	FHeroKillSupportSealDefinition& Support = Request.SupportSealsById.FindChecked(SupportId);
	Support.Modifiers[0].Op = EHeroKillSealModifierOp::Override;
	Support.Modifiers[0].Value = FHeroKillSealModifierValue::MakeInt(4000);
	FHeroKillSealModifierDefinition Clamp = Support.Modifiers[0];
	Clamp.ModifierId = TEXT("S24_CLAMP");
	Clamp.Op = EHeroKillSealModifierOp::ClampMin;
	Clamp.Value = FHeroKillSealModifierValue::MakeInt(1000);
	Support.Modifiers.Add(Clamp);
	FHeroKillSealModifierDefinition Added = Clamp;
	Added.ModifierId = TEXT("S24_ADD");
	Added.Op = EHeroKillSealModifierOp::AddBp;
	Added.Value = FHeroKillSealModifierValue::MakeInt(250);
	Support.Modifiers.Add(Added);
	Support.Levels[0].Parameters.Add(TEXT("S24_PROB"), FHeroKillEffectParamValue::MakeInt(4500));
	Support.Levels[1].Parameters.Add(TEXT("S24_PROB"), FHeroKillEffectParamValue::MakeInt(5500));
	Support.Levels[1].Parameters.Add(TEXT("BonusBp"), FHeroKillEffectParamValue::MakeInt(9000));

	FHeroKillProbPipelineResult FirstRun;
	for (const bool bSwap : {false, true})
	{
		FHeroKillBattle Battle;
		FString Error;
		Request.Seat0Seals = {{EHeroKillSealCategory::Main, 0, MainId, 1},
			{EHeroKillSealCategory::Support, 0, SupportId, bSwap ? 2 : 1},
			{EHeroKillSealCategory::Support, 1, SupportId, bSwap ? 1 : 2}};
		if (!TestTrue(TEXT("装配不同等级的同名辅印"), Battle.TryStart(Request, Error))) return false;
		const auto* Instance = Battle.GetSkillRegistry().Find(HeroKillS21TestInternal::FindInstId(Battle, 0, SealSkill));
		if (!TestNotNull(TEXT("存在主槽授予技能"), Instance)) return false;
		TArray<FHeroKillProbModifier> Mods;
		Battle.AppendSealProbabilityModifiers(*Instance, 0, Mods);
		TestEqual(TEXT("独立策略保留每枚印的三项修正"), Mods.Num(), 6);
		for (const FHeroKillProbModifier& Mod : Mods)
		{
			if (Mod.ModifierId == TEXT("S24_CLAMP"))
			{
				TestEqual(TEXT("同参数的限幅操作仅按自身 ID 取等级值"), Mod.Amount, 1000);
			}
			if (Mod.ModifierId == TEXT("S24_ADD")) TestEqual(TEXT("多项同参数时不回退到 BonusBp"), Mod.Amount, 250);
		}
		FHeroKillProbPipelineResult Pipeline;
		if (!TestTrue(TEXT("同优先级覆盖可结算"), FHeroKillProbPipeline::TryEvaluate(3000, Mods, Pipeline, Error))) return false;
		TestEqual(TEXT("覆盖按等级稳定键决胜"), Pipeline.Final, 4500);
		if (bSwap) TestTrue(TEXT("交换辅槽前后的概率日志一致"), Pipeline.Log == FirstRun.Log);
		else FirstRun = MoveTemp(Pipeline);
	}
	return !HasAnyErrors();
}
