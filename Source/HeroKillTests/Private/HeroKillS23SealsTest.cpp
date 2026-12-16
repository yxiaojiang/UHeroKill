// 版权与工程归属：HeroKill
// 职责：验证 Step 23 主印/辅印静态模型、品质等级表、绑定作用域、四类修正解析与失败保旧快照。
// 依赖：HeroKillCore Seals、HeroKillData 静态加载器与 UE AutomationTest。
// 生命周期边界：仅在 Editor 无头自动化测试期间运行，临时目录结束后删除。

#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Seals/HeroKillSealDefinition.h"
#include "StaticData/HeroKillGameDataLoader.h"
#include "StaticData/HeroKillGameDataStore.h"

namespace HeroKillS23TestInternal
{
	static bool CopyDemoFiles(const FString& TempRoot)
	{
		const FString SourceRoot = FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir();
		const TArray<FString> Files = {
			TEXT("Rules/demo_rules.json"), TEXT("Cards/demo_cards.json"), TEXT("Decks/demo_deck.json"),
			TEXT("Heroes/demo_heroes.json"), TEXT("Skills/demo_skills.json"),
			TEXT("Seals/Main/demo_main_seals.json"), TEXT("Seals/Support/demo_support_seals.json")
		};
		for (const FString& Relative : Files)
		{
			const FString Destination = FPaths::Combine(TempRoot, Relative);
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(Destination), true);
			if (IFileManager::Get().Copy(*Destination, *FPaths::Combine(SourceRoot, Relative), true, true) != COPY_OK)
			{
				return false;
			}
		}
		return true;
	}

	static bool HasDiagnostic(
		const TArray<FHeroKillDataDiagnostic>& Diagnostics,
		const FString& FilePart,
		const FString& FieldPart,
		const FString& ReasonPart)
	{
		for (const FHeroKillDataDiagnostic& Diagnostic : Diagnostics)
		{
			if ((FilePart.IsEmpty() || Diagnostic.FilePath.Contains(FilePart))
				&& (FieldPart.IsEmpty() || Diagnostic.FieldName.Contains(FieldPart))
				&& (ReasonPart.IsEmpty() || Diagnostic.Reason.Contains(ReasonPart)))
			{
				return true;
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS23SealModelAndModifierLoadTest,
	"HeroKill.S23.Seals.ModelAndFourModifierKinds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** 核验演示主印、四种辅印修正、品质范围和五级连续等级表均进入只读快照。 */
bool FHeroKillS23SealModelAndModifierLoadTest::RunTest(const FString& Parameters)
{
	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult Result = Store.ReloadDefaultDemoBatch();
	TestTrue(TEXT("含主辅印的默认演示批次应加载成功"), Result.bSuccess);
	TestEqual(TEXT("主辅印加载不应产生诊断"), Result.Diagnostics.Num(), 0);
	const TSharedPtr<const FHeroKillGameDataSnapshot> Snapshot = Store.GetActiveSnapshot();
	if (!TestTrue(TEXT("主辅印测试需要有效只读快照"), Snapshot.IsValid())) return false;

	TestEqual(TEXT("应加载 1 个主印"), Snapshot->MainSealsById.Num(), 1);
	TestEqual(TEXT("应加载 4 个辅印"), Snapshot->SupportSealsById.Num(), 4);

	int32 MinLevel = 0;
	int32 MaxLevel = 0;
	TestTrue(TEXT("Rare 品质应存在固定等级表"), FHeroKillSealQualityTable::TryGetRange(EHeroKillSealQuality::Rare, MinLevel, MaxLevel));
	TestEqual(TEXT("Rare 最低等级应为 1"), MinLevel, 1);
	TestEqual(TEXT("Rare 最高等级应为 5"), MaxLevel, 5);

	const FHeroKillMainSealDefinition* MainSeal = Snapshot->MainSealsById.Find(TEXT("MSEAL_DEMO_AEGIS"));
	if (TestNotNull(TEXT("应加载演武护盾主印"), MainSeal))
	{
		TestEqual(TEXT("主印品质应为 Rare"), MainSeal->Quality, EHeroKillSealQuality::Rare);
		TestEqual(TEXT("主印等级表应覆盖 1..5"), MainSeal->Levels.Num(), 5);
		TestEqual(TEXT("主印应绑定演武先锋"), MainSeal->ApplicableHeroIds[0], FString(TEXT("HERO_DEMO_VANGUARD")));
		TestEqual(TEXT("主印应授予主印来源技能"), MainSeal->GrantedSkillIds[0], FString(TEXT("SKILL_DEMO_SEAL_GRANTED_SHIELD")));
		TestEqual(TEXT("主印 3 级应将授予技能升至 2 级"), MainSeal->Levels[2].SkillLevels.FindRef(TEXT("SKILL_DEMO_SEAL_GRANTED_SHIELD")), 2);
	}

	TSet<EHeroKillSealModifierKind> Kinds;
	const FHeroKillSupportSealDefinition* ProbSeal = Snapshot->SupportSealsById.Find(TEXT("SSEAL_DEMO_PROB_BOOST"));
	const FHeroKillSupportSealDefinition* ValueSeal = Snapshot->SupportSealsById.Find(TEXT("SSEAL_DEMO_VALUE_BOOST"));
	const FHeroKillSupportSealDefinition* LimitSeal = Snapshot->SupportSealsById.Find(TEXT("SSEAL_DEMO_LIMIT_BOOST"));
	const FHeroKillSupportSealDefinition* ExtraSeal = Snapshot->SupportSealsById.Find(TEXT("SSEAL_DEMO_EXTRA_EFFECT"));
	if (TestNotNull(TEXT("概率辅印应存在"), ProbSeal)) { Kinds.Add(ProbSeal->Modifiers[0].Kind); TestEqual(TEXT("概率辅印值应为 1500"), ProbSeal->Modifiers[0].Value.IntValue, 1500); }
	if (TestNotNull(TEXT("数值辅印应存在"), ValueSeal)) { Kinds.Add(ValueSeal->Modifiers[0].Kind); TestEqual(TEXT("数值辅印参数应为 DrawCount"), ValueSeal->Modifiers[0].Parameter, FString(TEXT("DrawCount"))); }
	if (TestNotNull(TEXT("限次辅印应存在"), LimitSeal)) { Kinds.Add(LimitSeal->Modifiers[0].Kind); TestEqual(TEXT("限次辅印操作应为 Add"), LimitSeal->Modifiers[0].Op, EHeroKillSealModifierOp::Add); }
	if (TestNotNull(TEXT("追加效果辅印应存在"), ExtraSeal))
	{
		Kinds.Add(ExtraSeal->Modifiers[0].Kind);
		TestEqual(TEXT("追加效果值类型应为 SubEffect"), ExtraSeal->Modifiers[0].Value.Type, FHeroKillSealModifierValue::EType::SubEffect);
		TestEqual(TEXT("追加效果处理器应为摸牌"), ExtraSeal->Modifiers[0].Value.SubEffect.Effect.HandlerId, FString(TEXT("EFF_DRAW_CARDS")));
	}
	TestEqual(TEXT("四类辅印修正应全部覆盖"), Kinds.Num(), 4);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS23SealQualityBoundaryTest,
	"HeroKill.S23.Seals.QualityAndLevelBoundaries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** 核验品质表四档边界与未知品质拒绝。 */
bool FHeroKillS23SealQualityBoundaryTest::RunTest(const FString& Parameters)
{
	const TArray<TTuple<EHeroKillSealQuality, int32>> Expected = {
		TTuple<EHeroKillSealQuality, int32>(EHeroKillSealQuality::Common, 3),
		TTuple<EHeroKillSealQuality, int32>(EHeroKillSealQuality::Rare, 5),
		TTuple<EHeroKillSealQuality, int32>(EHeroKillSealQuality::Epic, 7),
		TTuple<EHeroKillSealQuality, int32>(EHeroKillSealQuality::Legendary, 10)
	};
	for (const TTuple<EHeroKillSealQuality, int32>& Pair : Expected)
	{
		int32 MinLevel = 0;
		int32 MaxLevel = 0;
		TestTrue(TEXT("品质应能查到等级范围"), FHeroKillSealQualityTable::TryGetRange(Pair.Key, MinLevel, MaxLevel));
		TestEqual(TEXT("品质最低等级统一为 1"), MinLevel, 1);
		TestEqual(TEXT("品质最高等级应符合冻结表"), MaxLevel, Pair.Value);
	}
	EHeroKillSealQuality Unknown = EHeroKillSealQuality::Common;
	TestFalse(TEXT("未知品质文本必须拒绝"), FHeroKillSealQualityTable::TryParse(TEXT("Mythic"), Unknown));
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS23SealAtomicNegativeTest,
	"HeroKill.S23.Seals.AtomicNegativeAndSnapshotProtection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** 注入主印越界等级与辅印未知技能，核验精准诊断及失败保留旧快照。 */
bool FHeroKillS23SealAtomicNegativeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS23TestInternal;
	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult Baseline = Store.ReloadDefaultDemoBatch();
	if (!TestTrue(TEXT("负例前置基线加载应成功"), Baseline.bSuccess)) return false;
	const TSharedPtr<const FHeroKillGameDataSnapshot> OldSnapshot = Store.GetActiveSnapshot();
	const FString TempRoot = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Temp"), FString::Printf(TEXT("HeroKillS23_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
	IFileManager::Get().DeleteDirectory(*TempRoot, false, true);
	TestTrue(TEXT("应复制完整静态数据至隔离目录"), CopyDemoFiles(TempRoot));

	FString MainText;
	const FString MainPath = FPaths::Combine(TempRoot, TEXT("Seals/Main/demo_main_seals.json"));
	FFileHelper::LoadFileToString(MainText, *MainPath);
	MainText.ReplaceInline(TEXT("\"maxLevel\": 5"), TEXT("\"maxLevel\": 6"));
	FFileHelper::SaveStringToFile(MainText, *MainPath);
	const FHeroKillDataLoadResult BadLevel = Store.ReloadBatch(TempRoot, FHeroKillDataBatchRequest());
	TestFalse(TEXT("品质 maxLevel 越界必须失败"), BadLevel.bSuccess);
	TestTrue(TEXT("越界诊断应定位 maxLevel"), HasDiagnostic(BadLevel.Diagnostics, TEXT("demo_main_seals.json"), TEXT("maxLevel"), TEXT("超出品质")));
	TestTrue(TEXT("越界失败后应保留旧快照指针"), Store.GetActiveSnapshot() == OldSnapshot);

	TestTrue(TEXT("应重新复制干净静态数据"), CopyDemoFiles(TempRoot));
	FString SupportText;
	const FString SupportPath = FPaths::Combine(TempRoot, TEXT("Seals/Support/demo_support_seals.json"));
	FFileHelper::LoadFileToString(SupportText, *SupportPath);
	SupportText.ReplaceInline(TEXT("SKILL_DEMO_ONCE_DRAW"), TEXT("SKILL_UNKNOWN_S23"));
	FFileHelper::SaveStringToFile(SupportText, *SupportPath);
	const FHeroKillDataLoadResult BadReference = Store.ReloadBatch(TempRoot, FHeroKillDataBatchRequest());
	TestFalse(TEXT("未知目标技能引用必须失败"), BadReference.bSuccess);
	TestTrue(TEXT("未知目标技能诊断应定位 target"), HasDiagnostic(BadReference.Diagnostics, TEXT("demo_support_seals.json"), TEXT("target"), TEXT("不存在")));
	TestTrue(TEXT("未知引用失败后仍应保留旧快照"), Store.GetActiveSnapshot() == OldSnapshot);

	IFileManager::Get().DeleteDirectory(*TempRoot, false, true);
	return !HasAnyErrors();
}
