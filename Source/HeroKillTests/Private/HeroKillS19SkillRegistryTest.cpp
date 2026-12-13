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
#include "Skills/HeroKillSkillRegistry.h"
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

	FHeroKillSkillTrigger MakeTrigger(uint64 InstanceId, int32 Seat, int32 Phase, int32 Priority, const TCHAR* Category, const TCHAR* DefId, int32 EffectIndex)
	{
		FHeroKillSkillTrigger Trigger;
		Trigger.StableInstanceId = InstanceId;
		Trigger.OwnerSeat = Seat;
		Trigger.PhaseOrder = Phase;
		Trigger.Priority = Priority;
		Trigger.SourceCategoryName = Category;
		Trigger.DefId = DefId;
		Trigger.EffectIndex = EffectIndex;
		return Trigger;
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
 * 同一来源不能登记两次。同优先级的多座位顺序由稳定键决定，重复排序结果相同。
 */
bool FHeroKillS19RegistryTest::RunTest(const FString& Parameters)
{
	FHeroKillSkillRegistry Registry;
	FHeroKillSkillInstance First;
	FHeroKillSkillInstance Second;
	FString Error;
	TestTrue(TEXT("英雄技能应能登记"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_A"), First, Error));
	TestFalse(TEXT("同一来源不能再登记"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_A"), Second, Error));
	TestEqual(TEXT("重复登记后仍只有一份"), Registry.Num(), 1);
	TestEqual(TEXT("实例号不随槽位类别跳号"), First.StableInstanceId, static_cast<uint64>(1));
	TestTrue(TEXT("另一类来源应能登记"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Equipment, TEXT("SKILL_A"), Second, Error));
	TestEqual(TEXT("第二份实例号应为 2"), Second.StableInstanceId, static_cast<uint64>(2));

	FHeroKillSkillQueue Queue;
	Queue.Add(HeroKillS19TestInternal::MakeTrigger(2, 1, 1, 5, TEXT("Innate"), TEXT("SKILL_B"), 0));
	Queue.Add(HeroKillS19TestInternal::MakeTrigger(1, 0, 1, 5, TEXT("Innate"), TEXT("SKILL_A"), 1));
	Queue.Add(HeroKillS19TestInternal::MakeTrigger(1, 0, 1, 5, TEXT("Innate"), TEXT("SKILL_A"), 0));
	Queue.Add(HeroKillS19TestInternal::MakeTrigger(3, 1, 0, 1, TEXT("Equipment"), TEXT("SKILL_C"), 0));
	Queue.Add(HeroKillS19TestInternal::MakeTrigger(4, 1, 1, 9, TEXT("MainSeal"), TEXT("SKILL_D"), 0));
	Queue.Sort(0);
	FHeroKillSkillQueue Again;
	Again.Add(HeroKillS19TestInternal::MakeTrigger(4, 1, 1, 9, TEXT("MainSeal"), TEXT("SKILL_D"), 0));
	Again.Add(HeroKillS19TestInternal::MakeTrigger(3, 1, 0, 1, TEXT("Equipment"), TEXT("SKILL_C"), 0));
	Again.Add(HeroKillS19TestInternal::MakeTrigger(1, 0, 1, 5, TEXT("Innate"), TEXT("SKILL_A"), 0));
	Again.Add(HeroKillS19TestInternal::MakeTrigger(2, 1, 1, 5, TEXT("Innate"), TEXT("SKILL_B"), 0));
	Again.Add(HeroKillS19TestInternal::MakeTrigger(1, 0, 1, 5, TEXT("Innate"), TEXT("SKILL_A"), 1));
	Again.Sort(0);
	const TArray<uint64> Expected = { 3, 4, 1, 1, 2 };
	const TArray<int32> ExpectedEffects = { 0, 0, 0, 1, 0 };
	TestEqual(TEXT("排序长度应为 5"), Queue.GetOrdered().Num(), 5);
	for (int32 Index = 0; Index < Expected.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("第 %d 个实例号应稳定"), Index), Queue.GetOrdered()[Index].StableInstanceId, Expected[Index]);
		TestEqual(FString::Printf(TEXT("第 %d 个效果序号应稳定"), Index), Queue.GetOrdered()[Index].EffectIndex, ExpectedEffects[Index]);
		TestEqual(FString::Printf(TEXT("换放入顺序后第 %d 个仍相同"), Index), Again.GetOrdered()[Index].StableInstanceId, Queue.GetOrdered()[Index].StableInstanceId);
		TestEqual(FString::Printf(TEXT("换放入顺序后第 %d 个效果仍相同"), Index), Again.GetOrdered()[Index].EffectIndex, Queue.GetOrdered()[Index].EffectIndex);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19RecheckTest,
	"HeroKill.S19.Queue.SkipBrokenSuccessorWithZeroCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 前序拆装备、禁用技能或击杀持有者后，后序出队和确认都跳过，并且不扣费、不计次、不抽数。
 */
bool FHeroKillS19RecheckTest::RunTest(const FString& Parameters)
{
	FHeroKillBattleRng Rng(19ULL);
	const uint64 DrawsBefore = Rng.GetSkillStream().GetRawDrawsConsumed();

	FHeroKillSkillRegistry EquipmentRegistry;
	FHeroKillSkillInstance Leading;
	FHeroKillSkillInstance EquipmentSkill;
	FString Error;
	TestTrue(TEXT("前序技能应登记"), EquipmentRegistry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_LEAD"), Leading, Error));
	TestTrue(TEXT("装备技能应登记"), EquipmentRegistry.TryRegister(1, EHeroKillSkillInstanceSource::Equipment, TEXT("SKILL_EQUIP"), EquipmentSkill, Error));
	TestTrue(TEXT("应能拆掉后序装备"), EquipmentRegistry.TryDetach(EquipmentSkill.StableInstanceId, Error));
	FHeroKillSkillQueue EquipmentQueue;
	EquipmentQueue.Add(HeroKillS19TestInternal::MakeTrigger(Leading.StableInstanceId, 0, 0, 1, TEXT("Innate"), TEXT("SKILL_LEAD"), 0));
	EquipmentQueue.Add(HeroKillS19TestInternal::MakeTrigger(EquipmentSkill.StableInstanceId, 1, 0, 1, TEXT("Equipment"), TEXT("SKILL_EQUIP"), 0));
	EquipmentQueue.Sort(0);
	FHeroKillSkillSkip Skip;
	TestTrue(TEXT("前序出队应通过"), EquipmentQueue.TryPrepareExecute(0, EquipmentRegistry, Skip));
	TestFalse(TEXT("装备被拆后出队应跳过"), EquipmentQueue.TryPrepareExecute(1, EquipmentRegistry, Skip));
	TestTrue(TEXT("跳过原因应写明来源不在"), Skip.Reason.Contains(TEXT("不在")));
	TestFalse(TEXT("拆装备跳过不扣费"), Skip.bCharged);
	TestFalse(TEXT("拆装备跳过不计次"), Skip.bCounted);
	TestFalse(TEXT("拆装备跳过不抽数"), Skip.bRolled);

	FHeroKillSkillRegistry DisabledRegistry;
	FHeroKillSkillInstance DisabledSkill;
	TestTrue(TEXT("应登记将被禁用的技能"), DisabledRegistry.TryRegister(1, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_LATER"), DisabledSkill, Error));
	TestTrue(TEXT("应能禁用后序技能"), DisabledRegistry.TryDisable(DisabledSkill.StableInstanceId, Error));
	FHeroKillSkillQueue DisabledQueue;
	DisabledQueue.Add(HeroKillS19TestInternal::MakeTrigger(DisabledSkill.StableInstanceId, 1, 0, 1, TEXT("Innate"), TEXT("SKILL_LATER"), 0));
	DisabledQueue.Sort(0);
	TestFalse(TEXT("禁用后确认提交应跳过"), DisabledQueue.TryPrepareConfirm(0, DisabledRegistry, Skip));
	TestTrue(TEXT("禁用原因应写明禁用"), Skip.Reason.Contains(TEXT("禁用")));
	TestFalse(TEXT("禁用跳过不扣费"), Skip.bCharged);
	TestFalse(TEXT("禁用跳过不计次"), Skip.bCounted);
	TestFalse(TEXT("禁用跳过不抽数"), Skip.bRolled);

	FHeroKillSkillRegistry DeadRegistry;
	FHeroKillSkillInstance DeadSkill;
	TestTrue(TEXT("应登记被击杀持有者的技能"), DeadRegistry.TryRegister(1, EHeroKillSkillInstanceSource::Temporary, TEXT("SKILL_DEAD"), DeadSkill, Error));
	DeadRegistry.KillOwner(1);
	FHeroKillSkillQueue DeadQueue;
	DeadQueue.Add(HeroKillS19TestInternal::MakeTrigger(DeadSkill.StableInstanceId, 1, 0, 1, TEXT("Temporary"), TEXT("SKILL_DEAD"), 0));
	DeadQueue.Sort(0);
	TestFalse(TEXT("持有者阵亡后出队应跳过"), DeadQueue.TryPrepareExecute(0, DeadRegistry, Skip));
	TestTrue(TEXT("阵亡原因应写明阵亡"), Skip.Reason.Contains(TEXT("阵亡")));
	TestFalse(TEXT("阵亡跳过不扣费"), Skip.bCharged);
	TestFalse(TEXT("阵亡跳过不计次"), Skip.bCounted);
	TestFalse(TEXT("阵亡跳过不抽数"), Skip.bRolled);
	TestEqual(TEXT("三次跳过都没有推进技能流"), Rng.GetSkillStream().GetRawDrawsConsumed(), DrawsBefore);
	return true;
}
