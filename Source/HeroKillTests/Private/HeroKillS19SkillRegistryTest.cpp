// 版权与工程归属：HeroKill
// 职责：实现 Step 19 无头用例 HeroKill.S19.*。核验非法技能 JSON、来源不重复注册、
//       同优先级排序稳定，以及出队前三种失效都零消耗跳过。
// 依赖：技能加载、注册表和队列。不覆盖主动取消或锁定技自动生效。
// 生命周期边界：Editor 测试运行期执行。失败加载不替换已有快照。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Probability/HeroKillBattleRng.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKSourceRegistry.h"
#include "Kernel/HKWindowScheduler.h"
#include "StaticData/HeroKillGameDataStore.h"

namespace HeroKillS19TestInternal
{
	bool CopyDemo(const FString& TempRoot)
	{
		const FString SrcRoot = FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir();
		const TArray<FString> RelFiles = {
			TEXT("Rules/demo_rules.json"),
			TEXT("Cards/demo_cards.json"),
			TEXT("Decks/demo_deck.json"),
			TEXT("Heroes/demo_heroes.json"),
			TEXT("Skills/demo_skills.json")
		};
		IFileManager& Files = IFileManager::Get();
		for (const FString& Rel : RelFiles)
		{
			const FString Src = FPaths::Combine(SrcRoot, Rel);
			const FString Dst = FPaths::Combine(TempRoot, Rel);
			Files.MakeDirectory(*FPaths::GetPath(Dst), true);
			if (Files.Copy(*Dst, *Src, true, true) != COPY_OK)
			{
				return false;
			}
		}
		return true;
	}

	bool ReplaceSkillText(const FString& TempRoot, const FString& From, const FString& To)
	{
		const FString Path = FPaths::Combine(TempRoot, TEXT("Skills/demo_skills.json"));
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path) || Text.ReplaceInline(*From, *To) != 1)
		{
			return false;
		}
		return FFileHelper::SaveStringToFile(Text, *Path);
	}

	bool HasField(const TArray<FHeroKillDataDiagnostic>& Diagnostics, const FString& Field)
	{
		for (const FHeroKillDataDiagnostic& Diagnostic : Diagnostics)
		{
			if (Diagnostic.FieldName == Field)
			{
				return true;
			}
		}
		return false;
	}

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19JsonTest,
	"HeroKill.S19.Json.RejectIllegalAndKeepSnapshot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 演示技能仍能整批加载。越界概率、未知效果和未知条件都报在对应字段上，且不替换旧快照。
 */
bool FHeroKillS19JsonTest::RunTest(const FString& Parameters)
{
	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult Good = Store.ReloadDefaultDemoBatch();
	TestTrue(TEXT("含演示技能的默认批次应通过"), Good.bSuccess);
	const TSharedPtr<const FHeroKillGameDataSnapshot> Kept = Store.GetActiveSnapshot();
	TestTrue(TEXT("快照应有效"), Kept.IsValid());
	if (!Kept.IsValid())
	{
		return false;
	}
	TestEqual(TEXT("演示技能应为 5 条"), Kept->SkillsById.Num(), 5);
	TestTrue(TEXT("应读到演武暴击"), Kept->SkillsById.Contains(TEXT("SKILL_DEMO_PROB_EXTRA_DMG")));

	const FString TempRoot = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("HeroKillS19BadSkills"));
	TestTrue(TEXT("应准备临时批次"), HeroKillS19TestInternal::CopyDemo(TempRoot));
	TestTrue(TEXT("应把概率改成越界"), HeroKillS19TestInternal::ReplaceSkillText(TempRoot, TEXT("\"baseProbBp\": 3500"), TEXT("\"baseProbBp\": 10001")));
	const FHeroKillDataLoadResult BadProb = Store.ReloadBatch(TempRoot, FHeroKillDataBatchRequest());
	TestFalse(TEXT("越界概率应整批失败"), BadProb.bSuccess);
	TestTrue(TEXT("越界概率应报在 baseProbBp"), HeroKillS19TestInternal::HasField(BadProb.Diagnostics, TEXT("baseProbBp")));
	TestEqual(TEXT("失败后旧快照技能数不变"), Store.GetActiveSnapshot()->SkillsById.Num(), 5);

	TestTrue(TEXT("应恢复临时技能文件"), HeroKillS19TestInternal::CopyDemo(TempRoot));
	TestTrue(TEXT("应换成未知效果"), HeroKillS19TestInternal::ReplaceSkillText(TempRoot, TEXT("EFF_MODIFY_DAMAGE"), TEXT("EFF_NOT_A_REAL_EFFECT")));
	const FHeroKillDataLoadResult BadEffect = Store.ReloadBatch(TempRoot, FHeroKillDataBatchRequest());
	TestFalse(TEXT("未知效果应整批失败"), BadEffect.bSuccess);
	TestTrue(TEXT("未知效果应报在 handlerId"), HeroKillS19TestInternal::HasField(BadEffect.Diagnostics, TEXT("handlerId")));

	TestTrue(TEXT("应再次恢复临时技能文件"), HeroKillS19TestInternal::CopyDemo(TempRoot));
	TestTrue(TEXT("应插入未知条件"), HeroKillS19TestInternal::ReplaceSkillText(TempRoot, TEXT("\"skillId\": \"SKILL_DEMO_PROB_EXTRA_DMG\""), TEXT("\"skillId\": \"SKILL_DEMO_PROB_EXTRA_DMG\", \"conditionIds\": [\"COND_NOPE\"]")));
	const FHeroKillDataLoadResult BadCondition = Store.ReloadBatch(TempRoot, FHeroKillDataBatchRequest());
	TestFalse(TEXT("未知条件应整批失败"), BadCondition.bSuccess);
	TestTrue(TEXT("未知条件应报在 conditionIds"), HeroKillS19TestInternal::HasField(BadCondition.Diagnostics, TEXT("conditionIds")));
	TestEqual(TEXT("连续失败后旧快照仍是原来的 5 条"), Store.GetActiveSnapshot()->SkillsById.Num(), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19RegistryTest,
	"HeroKill.S19.Registry.UniqueSourceAndStableOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 同一来源不能登记两次；按已采纳 B68 席位优先 + 个人强制先于可选稳定排序，换输入顺序结果一致（M6 切流至 FHKSourceRegistry + FHKWindowScheduler）。
 */
bool FHeroKillS19RegistryTest::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Registry;
	uint64 Id1 = 0ULL, Id2 = 0ULL;
	uint32 Gen1 = 0U, Gen2 = 0U;
	FString Error;
	FHKSourceRegistrationSpec SpecA;
	SpecA.OwnerSeat = 0; SpecA.Category = EHKSourceCategory::Innate; SpecA.SkillId = TEXT("SKILL_A"); SpecA.HandlerId = TEXT("EFF_A");
	SpecA.ListenMoment = EHKAtomicMoment::H08; SpecA.SameNamePolicy = EHKSourceMergePolicy::Reject;
	TestTrue(TEXT("英雄技能应能登记"), Registry.TryRegisterSource(SpecA, 1ULL, Id1, Gen1, Error));
	TestFalse(TEXT("同一来源不能再登记"), Registry.TryRegisterSource(SpecA, 2ULL, Id2, Gen2, Error));
	TestEqual(TEXT("重复登记后仍只有一份"), Registry.GetAllInstances().Num(), 1);
	TestEqual(TEXT("实例号从 1 起步"), Id1, 1ULL);

	FHKSourceRegistrationSpec SpecEq = SpecA;
	SpecEq.Category = EHKSourceCategory::Equipment;
	SpecEq.SkillId = TEXT("SKILL_A_EQUIP");
	SpecEq.AnchorKey = TEXT("Equip:Weapon:1");
	SpecEq.SameNamePolicy = EHKSourceMergePolicy::Independent;
	TestTrue(TEXT("另一类独立来源应能登记"), Registry.TryRegisterSource(SpecEq, 3ULL, Id2, Gen2, Error));
	TestEqual(TEXT("第二份实例号应为 2"), Id2, 2ULL);

	// 对照 006-04：原布局 5 项（阶段 0 实例 3 先行，阶段 1 席 0 实例 1:0/1:1 -> 席 1 优先级 9 实例 4 -> 席 1 优先级 2 实例 2），B68 席序优先且正反入队一致
	auto MakeCandEx = [](uint64 InstId, int32 PhaseOrd, int32 Seat, bool bMand, int32 Prio, int32 EffIdx, const TCHAR* Key)
	{
		FHKCandidateEntry C;
		C.SourceInstanceId = InstId;
		C.SourceGeneration = 1U;
		C.PhaseOrder = PhaseOrd;
		C.OwnerSeat = Seat;
		C.bMandatory = bMand;
		C.Priority = Prio;
		C.HandlerIndex = EffIdx;
		C.SkillId = Key;
		C.OpportunityKey.Moment = EHKAtomicMoment::H08;
		C.OpportunityKey.FactId = 1ULL;
		C.OpportunityKey.SourceInstanceId = InstId;
		C.OpportunityKey.SourceGeneration = 1U;
		C.OpportunityKey.UnitIndex = static_cast<uint64>(EffIdx);
		return C;
	};
	TArray<FHKCandidateEntry> ListA = {
		MakeCandEx(3, 0, 1, true, 1, 0, TEXT("SKILL_3")),
		MakeCandEx(1, 1, 0, true, 5, 0, TEXT("SKILL_1")),
		MakeCandEx(1, 1, 0, true, 5, 1, TEXT("SKILL_1")),
		MakeCandEx(4, 1, 1, true, 9, 0, TEXT("SKILL_4")),
		MakeCandEx(2, 1, 1, true, 2, 0, TEXT("SKILL_2"))
	};
	TArray<FHKCandidateEntry> ListB = { ListA[4], ListA[3], ListA[2], ListA[1], ListA[0] };
	FHKWindowScheduler SchedA, SchedB;
	SchedA.OpenWindow(1ULL, 0, 2, ListA);
	SchedB.OpenWindow(1ULL, 0, 2, ListB);
	auto AlwaysOk = [](const FHKCandidateEntry&, bool& bT, FString&) { bT = false; return true; };
	TArray<FString> OrderA, OrderB;
	FHKCandidateEntry Pick; bool bClosed = false;
	while (SchedA.TrySelectNextExecutable(AlwaysOk, Pick, bClosed))
	{
		OrderA.Add(FString::Printf(TEXT("%llu:%d"), Pick.SourceInstanceId, Pick.HandlerIndex));
		SchedA.SetOpportunityStatus(Pick.OpportunityKey, EHKOpportunityStatus::Completed);
	}
	while (SchedB.TrySelectNextExecutable(AlwaysOk, Pick, bClosed))
	{
		OrderB.Add(FString::Printf(TEXT("%llu:%d"), Pick.SourceInstanceId, Pick.HandlerIndex));
		SchedB.SetOpportunityStatus(Pick.OpportunityKey, EHKOpportunityStatus::Completed);
	}
	// 严格按 006-04 批准变化（B68）：实例序列 3,1,1,4,2 与效果序号 0,0,1,0,0
	const TArray<FString> ExpectedOrder = { TEXT("3:0"), TEXT("1:0"), TEXT("1:1"), TEXT("4:0"), TEXT("2:0") };
	TestEqual(TEXT("五项实例与效果序号按 006-04 与 B68 排序精确为 3:0,1:0,1:1,4:0,2:0"), OrderA, ExpectedOrder);
	TestEqual(TEXT("反序放入结果完全一致"), OrderB, OrderA);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19RecheckTest,
	"HeroKill.S19.Queue.SkipBrokenSuccessorWithZeroCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 在真实伤后窗口挂起首项，分别核验后项卸装、确认时封锁、嵌套伤害致死及同窗后续。
 */
bool FHeroKillS19RecheckTest::RunTest(const FString& Parameters)
{
	enum class EChange { Unequip, Disable, Death };
	for (const EChange Change : {EChange::Unequip, EChange::Disable, EChange::Death})
	{
		auto Cfg = HKLoadoutParity::MakeConfig(HeroKillS21TestInternal::MakeBaseRequest(19051, 19, {}, {}, {}), true, 4);
		Cfg.SeatLoadouts.Reset();
		Cfg.Seats[0].bIsHuman = true;
		Cfg.Seats[2].InitialHp = 2;
		FHKFlowListenerSpec First;
		First.Registration.OwnerSeat = 0;
		First.Registration.SkillId = TEXT("SK_FIRST");
		First.Registration.HandlerId = TEXT("EFF_FIRST");
		First.Registration.ListenMoment = EHKAtomicMoment::H08;
		First.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
		First.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		First.bAskConfirm = true;
		First.Action = EHKFlowListenerAction::DrawCards;
		First.IntParam = 1;
		FHKFlowListenerSpec Later = First;
		Later.Registration.OwnerSeat = 2;
		Later.Registration.SkillId = TEXT("SK_LATER");
		Later.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Later.bRequireDiscardCost = true;
		FHKFlowListenerSpec Last = Later;
		Last.Registration.OwnerSeat = 3;
		Last.Registration.SkillId = TEXT("SK_LAST");
		Last.bRequireDiscardCost = false;
		if (Change == EChange::Death)
		{
			First.Action = EHKFlowListenerAction::DealSkillDamage;
			First.Registration.EffectTargetRule = EHKEffectTargetRule::FactFinalDamaged;
			First.Registration.LimitPerTurn = 1;
		}
		Cfg.Listeners.Add(First);
		Cfg.Listeners.Add(Last);
		if (Change == EChange::Unequip)
		{
			Cfg.Deck.Entries[2].CardId = TEXT("CARD_WEAPON");
			Cfg.Deck.Entries[8].CardId = TEXT("CARD_WEAPON");
			Cfg.EquipListenersByCardId.Add(TEXT("CARD_WEAPON"), {Later});
		}
		else
		{
			Cfg.Listeners.Add(Later);
		}
		FHKBattleFlowKernel Battle;
		FString Error;
		if (!TestTrue(TEXT("开局"), Battle.TryStart(Cfg, Error))) return false;
		int32 Weapon = INDEX_NONE;
		if (Change == EChange::Unequip)
		{
			for (int32 Id : Battle.GetZones().GetHandCards(2))
			{
				if (Battle.GetZones().FindEntityCard(Id)->CardId == TEXT("CARD_WEAPON")) Weapon = Id;
			}
			if (!TestTrue(TEXT("装备布场"), Weapon != INDEX_NONE && Battle.TestOnly_MoveCardDirect(Weapon,
				FHeroKillCardLocation::MakeEquipment(2, EHeroKillEquipmentSlot::Weapon), Error))) return false;
		}
		const auto* Inst = Battle.GetRegistry().GetAllInstances().FindByPredicate([](const FHKSourceInstance& V)
		{
			return V.Spec.SkillId == TEXT("SK_LATER");
		});
		if (!TestNotNull(TEXT("后项已登记"), Inst)) return false;
		const uint64 LaterId = Inst->SourceInstanceId;
		const uint64 Before = Battle.GetRng().GetSkillStream().GetRawDrawsConsumed();
		FHKDamageInput Damage;
		Damage.SourceSeat = 0;
		Damage.TargetSeat = Change == EChange::Death ? 2 : 1;
		Damage.BaseAmount = 1;
		uint64 Root = 0;
		if (!TestTrue(TEXT("真实受伤窗口"), Battle.TryBeginDamage(Damage, Root, Error))) return false;
		if (!TestEqual(TEXT("先询问前项"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_FIRST")))) return false;
		if (Change == EChange::Unequip)
		{
			TestTrue(TEXT("入队后卸装"), Battle.TestOnly_MoveCardDirect(Weapon, FHeroKillCardLocation::MakeDiscardPile(), Error));
		}
		TestTrue(TEXT("前项提交"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, true), Error));
		if (Change == EChange::Disable)
		{
			if (!TestEqual(TEXT("真实后项确认请求"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_LATER")))) return false;
			const auto Confirm = HKLoadoutParity::Reply(Battle, true, {Battle.GetZones().GetHandCards(2)[0]});
			TestTrue(TEXT("确认中禁用"), Battle.TryDisableSourceByToken(LaterId, TEXT("Silence"), Error));
			TestTrue(TEXT("失效请求结清"), Battle.SubmitDecision(Confirm, Error));
		}
		if (Change == EChange::Death)
		{
			for (int32 i = 0; i < 16 && Battle.HasOpenRequest() && Battle.GetOpenRequest().PromptKey != TEXT("SK_LAST"); ++i)
			{
				if (!TestTrue(TEXT("放弃救援"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, false), Error))) return false;
			}
			TestFalse(TEXT("前项子树使后项持有者阵亡"), Battle.FindPlayer(2)->bAlive);
		}
		const FString Reason = Change == EChange::Disable ? TEXT("来源已被封锁") :
			Change == EChange::Death ? TEXT("持有者已阵亡") : TEXT("来源已不在位");
		TestTrue(TEXT("生产日志标明失效原因"), Battle.GetExecutionLog().ContainsByPredicate([&](const FString& Entry)
		{
			return Entry.Contains(TEXT("ListenerSkipped")) && Entry.Contains(TEXT("SK_LATER")) && Entry.Contains(Reason);
		}));
		const auto* Skipped = Battle.GetRegistry().FindInstance(LaterId);
		if (!TestNotNull(TEXT("保留失效来源记录"), Skipped)) return false;
		TestEqual(TEXT("跳过零回合计次"), Skipped->UsedThisTurn, 0);
		TestEqual(TEXT("跳过零整局计次"), Skipped->UsedThisMatch, 0);
		TestEqual(TEXT("跳过零技能抽数"), Battle.GetRng().GetSkillStream().GetRawDrawsConsumed(), Before);
		if (Change != EChange::Death) TestEqual(TEXT("未扣费用"), Battle.GetZones().GetHandCards(2).Num(), Change == EChange::Disable ? 4 : 3);
		if (!TestEqual(TEXT("同窗后续仍询问"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_LAST")))) return false;
		TestTrue(TEXT("同窗后续结清"), HKLoadoutParity::DeclineAll(Battle, Error));
		TestTrue(TEXT("牌区守恒"), Battle.GetZones().VerifyConservation(Error));
	}
	return true;
}
