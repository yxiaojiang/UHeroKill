// 版权与工程归属：HeroKill
// 职责：验证 Step 23 主印/辅印静态模型、品质等级表、绑定作用域、四类修正解析与失败保旧快照。
// 依赖：HeroKillCore Seals、HeroKillData 静态加载器与 UE AutomationTest。
// 生命周期边界：仅在 Editor 无头自动化测试期间运行，临时目录结束后删除。

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonSerializer.h"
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
		const FString& File,
		const FString& Entry,
		const FString& Field,
		const FString& ReasonPart)
	{
		for (const FHeroKillDataDiagnostic& Diagnostic : Diagnostics)
		{
			if (Diagnostic.FilePath == File && Diagnostic.EntryId == Entry
				&& Diagnostic.FieldName == Field && Diagnostic.Reason.Contains(ReasonPart))
			{
				return true;
			}
		}
		return false;
	}

	static FString MakeTempRoot()
	{
		return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Temp"),
			FString::Printf(TEXT("HeroKillS23_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
	}

	template <typename SealDefinition>
	static void CheckLevelLookup(FAutomationTestBase& Test, const SealDefinition& Seal, const TCHAR* Param, int32 MinValue, int32 MaxValue)
	{
		const FHeroKillSealLevelDefinition* Level = nullptr;
		FString Reason = TEXT("旧错误");
		for (const int32 RequestedLevel : {1, Seal.MaxLevel})
		{
			if (Test.TestTrue(TEXT("应查到最低及最高等级"), Seal.TryGetLevelDefinition(RequestedLevel, Level, Reason))
				&& Test.TestNotNull(TEXT("查表成功应返回等级表项"), Level))
			{
				Test.TestEqual(TEXT("结果应对应请求等级"), Level->Level, RequestedLevel);
				const FHeroKillEffectParamValue* Value = Level->Parameters.Find(Param);
				if (Test.TestNotNull(TEXT("等级表项应包含指定参数"), Value))
				{
					int32 IntValue = 0;
					Test.TestTrue(TEXT("等级参数应为整数"), Value->TryGetInt(IntValue));
					Test.TestEqual(TEXT("等级参数应符合预期"), IntValue, RequestedLevel == 1 ? MinValue : MaxValue);
				}
			}
			Test.TestTrue(TEXT("成功时应清除旧错误"), Reason.IsEmpty());
		}
		for (const int32 RequestedLevel : {0, Seal.MaxLevel + 1})
		{
			Test.TestTrue(TEXT("越界前先取得有效表项"), Seal.TryGetLevelDefinition(1, Level, Reason));
			Test.TestFalse(TEXT("请求越界等级必须失败"), Seal.TryGetLevelDefinition(RequestedLevel, Level, Reason));
			Test.TestTrue(TEXT("失败时应清空上次的等级表项"), Level == nullptr);
			Test.TestTrue(TEXT("越界原因应包含请求等级与合法范围"),
				Reason.Contains(FString::Printf(TEXT("等级 %d"), RequestedLevel))
				&& Reason.Contains(FString::Printf(TEXT("1..%d"), Seal.MaxLevel)));
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS23SealModelAndModifierLoadTest,
	"HeroKill.S23.Seals.ModelAndFourModifierKinds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** 核验演示主印、四种辅印修正、品质范围和五级连续等级表均进入只读快照。 */
bool FHeroKillS23SealModelAndModifierLoadTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS23TestInternal;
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
		TestTrue(TEXT("主印应绑定演武先锋"), MainSeal->ApplicableHeroIds.Contains(TEXT("HERO_DEMO_VANGUARD")));
		TestTrue(TEXT("主印应授予主印来源技能"), MainSeal->GrantedSkillIds.Contains(TEXT("SKILL_DEMO_SEAL_GRANTED_SHIELD")));
		CheckLevelLookup(*this, *MainSeal, TEXT("ShieldAmount"), 1, 3);
		const FHeroKillSealLevelDefinition* Level = nullptr;
		FString Reason;
		if (TestTrue(TEXT("应查到主印 3 级"), MainSeal->TryGetLevelDefinition(3, Level, Reason))
			&& TestNotNull(TEXT("应返回主印 3 级表项"), Level))
		{
			TestEqual(TEXT("主印 3 级应将授予技能升至 2 级"), Level->SkillLevels.FindRef(TEXT("SKILL_DEMO_SEAL_GRANTED_SHIELD")), 2);
		}
	}

	TSet<EHeroKillSealModifierKind> Kinds;
	const FHeroKillSupportSealDefinition* ProbSeal = Snapshot->SupportSealsById.Find(TEXT("SSEAL_DEMO_PROB_BOOST"));
	const FHeroKillSupportSealDefinition* ValueSeal = Snapshot->SupportSealsById.Find(TEXT("SSEAL_DEMO_VALUE_BOOST"));
	const FHeroKillSupportSealDefinition* LimitSeal = Snapshot->SupportSealsById.Find(TEXT("SSEAL_DEMO_LIMIT_BOOST"));
	const FHeroKillSupportSealDefinition* ExtraSeal = Snapshot->SupportSealsById.Find(TEXT("SSEAL_DEMO_EXTRA_EFFECT"));
	if (TestNotNull(TEXT("概率辅印应存在"), ProbSeal))
	{
		Kinds.Add(ProbSeal->Modifiers[0].Kind);
		TestEqual(TEXT("概率辅印值应为 1500"), ProbSeal->Modifiers[0].Value.IntValue, 1500);
		CheckLevelLookup(*this, *ProbSeal, TEXT("BonusBp"), 1500, 3500);
	}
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
	FHeroKillS23SealNormalizedTablesTest,
	"HeroKill.S23.Seals.NormalizedTablesAndConditionModifiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** 加载乱序等级、已知英雄引用和追加/替换条件谓词，核验规范化后的强类型定义。 */
bool FHeroKillS23SealNormalizedTablesTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS23TestInternal;
	const FString TempRoot = MakeTempRoot();
	ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*TempRoot, false, true); };
	if (!TestTrue(TEXT("应复制演示数据"), CopyDemoFiles(TempRoot))) return false;

	const FHeroKillDataBatchRequest Request;
	for (const FString& File : {Request.MainSealsRelativePath, Request.SupportSealsRelativePath})
	{
		const bool bMain = File == Request.MainSealsRelativePath;
		const FString Path = FPaths::Combine(TempRoot, File);
		FString Json;
		TSharedPtr<FJsonObject> Root;
		if (!TestTrue(TEXT("应解析临时印文件"), FFileHelper::LoadFileToString(Json, *Path)
			&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) && Root.IsValid())) return false;

		const TArray<TSharedPtr<FJsonValue>>& Seals = Root->GetArrayField(bMain ? TEXT("mainSeals") : TEXT("supportSeals"));
		if (!TestTrue(TEXT("夹具应具备预期印数量"), Seals.Num() >= (bMain ? 1 : 3))) return false;
		const TSharedPtr<FJsonObject> Seal = Seals[bMain ? 0 : 2]->AsObject();
		TArray<TSharedPtr<FJsonValue>> Levels = Seal->GetArrayField(TEXT("levels"));
		if (!TestTrue(TEXT("夹具应具备五级参数"), Levels.Num() == 5)) return false;
		Levels.Swap(0, 4);
		Seal->SetArrayField(TEXT("levels"), MoveTemp(Levels));
		Seal->SetArrayField(TEXT("excludedHeroIds"), {MakeShared<FJsonValueString>(TEXT("HERO_DEMO_STRATEGIST"))});
		if (!bMain)
		{
			Seal->SetStringField(TEXT("duplicatePolicy"), TEXT("Merge"));
			TArray<TSharedPtr<FJsonValue>> Modifiers = Seal->GetArrayField(TEXT("modifiers"));
			const auto AddCondition = [&Modifiers](const TCHAR* Id, const TCHAR* Op, const TCHAR* Predicate, int32 Priority)
			{
				const TSharedRef<FJsonObject> Modifier = MakeShared<FJsonObject>();
				Modifier->SetStringField(TEXT("modifierId"), Id);
				Modifier->SetStringField(TEXT("scope"), TEXT("Owner"));
				Modifier->SetStringField(TEXT("target"), TEXT("SKILL_DEMO_ONCE_DRAW"));
				Modifier->SetStringField(TEXT("kind"), TEXT("QuotaCostCondition"));
				Modifier->SetStringField(TEXT("parameter"), TEXT("Conditions"));
				Modifier->SetStringField(TEXT("op"), Op);
				Modifier->SetStringField(TEXT("value"), Predicate);
				Modifier->SetNumberField(TEXT("priority"), Priority);
				Modifiers.Add(MakeShared<FJsonValueObject>(Modifier));
			};
			AddCondition(TEXT("MOD_S23_APPEND"), TEXT("AppendCondition"), TEXT("COND_OWNER_ALIVE"), 10);
			AddCondition(TEXT("MOD_S23_REPLACE"), TEXT("ReplaceCondition"), TEXT("COND_SOURCE_PRESENT"), 20);
			Seal->SetArrayField(TEXT("modifiers"), MoveTemp(Modifiers));
		}
		FString Updated;
		if (!TestTrue(TEXT("应写入乱序等级夹具"), FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<>::Create(&Updated))
			&& FFileHelper::SaveStringToFile(Updated, *Path))) return false;
	}

	const FHeroKillDataLoadResult Result = FHeroKillGameDataLoader::LoadAndValidateBatch(TempRoot, Request);
	if (!TestTrue(TEXT("乱序等级及合法条件修正应成功加载"), Result.bSuccess)
		|| !TestTrue(TEXT("应发布有效快照"), Result.Snapshot.IsValid())) return false;
	const FHeroKillMainSealDefinition* Main = Result.Snapshot->MainSealsById.Find(TEXT("MSEAL_DEMO_AEGIS"));
	const FHeroKillSupportSealDefinition* Support = Result.Snapshot->SupportSealsById.Find(TEXT("SSEAL_DEMO_LIMIT_BOOST"));
	if (!TestNotNull(TEXT("应加载乱序主印"), Main) || !TestNotNull(TEXT("应加载乱序辅印"), Support)) return false;
	const auto CheckOrder = [this](const TArray<FHeroKillSealLevelDefinition>& Levels)
	{
		TestEqual(TEXT("规范化后应保留五级表项"), Levels.Num(), 5);
		for (int32 Index = 0; Index < Levels.Num(); ++Index)
		{
			TestEqual(TEXT("等级表必须按等级升序"), Levels[Index].Level, Index + 1);
		}
	};
	CheckOrder(Main->Levels);
	CheckOrder(Support->Levels);
	CheckLevelLookup(*this, *Main, TEXT("ShieldAmount"), 1, 3);
	CheckLevelLookup(*this, *Support, TEXT("LimitPerTurn"), 1, 3);
	TestEqual(TEXT("辅印应读取 Merge 策略"), Support->DuplicatePolicy, EHeroKillSameNameConflictPolicy::Merge);

	const auto CheckCondition = [&](const TCHAR* Id, EHeroKillSealModifierOp Op, const TCHAR* Predicate, int32 Priority)
	{
		const FHeroKillSealModifierDefinition* Modifier = Support->Modifiers.FindByPredicate(
			[Id](const FHeroKillSealModifierDefinition& Candidate) { return Candidate.ModifierId == Id; });
		if (TestNotNull(TEXT("应读取指定条件修正"), Modifier))
		{
			TestEqual(TEXT("条件修正应保留运算符"), Modifier->Op, Op);
			TestEqual(TEXT("条件值应为字符串类型"), Modifier->Value.Type, FHeroKillSealModifierValue::EType::String);
			TestEqual(TEXT("应保留已注册谓词 ID"), Modifier->Value.StringValue, FString(Predicate));
			TestEqual(TEXT("应保留修正优先级"), Modifier->Priority, Priority);
		}
	};
	CheckCondition(TEXT("MOD_S23_APPEND"), EHeroKillSealModifierOp::AppendCondition, TEXT("COND_OWNER_ALIVE"), 10);
	CheckCondition(TEXT("MOD_S23_REPLACE"), EHeroKillSealModifierOp::ReplaceCondition, TEXT("COND_SOURCE_PRESENT"), 20);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS23SealAtomicNegativeTest,
	"HeroKill.S23.Seals.AtomicNegativeAndSnapshotProtection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** 独立注入评审负例，核验精确诊断、批次拒绝及旧快照保护。 */
bool FHeroKillS23SealAtomicNegativeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS23TestInternal;
	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult Baseline = Store.ReloadDefaultDemoBatch();
	if (!TestTrue(TEXT("负例前置基线加载应成功"), Baseline.bSuccess)) return false;
	const TSharedPtr<const FHeroKillGameDataSnapshot> OldSnapshot = Store.GetActiveSnapshot();
	const FString TempRoot = MakeTempRoot();
	ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*TempRoot, false, true); };
	if (!TestTrue(TEXT("应复制完整静态数据至隔离目录"), CopyDemoFiles(TempRoot))) return false;

	const FHeroKillDataBatchRequest Request;
	const auto CheckRejected = [&](const TCHAR* Name, const FHeroKillDataBatchRequest& Trial,
		const FString& File, const TCHAR* Entry, const TCHAR* Field, const TCHAR* Reason)
	{
		const FHeroKillDataLoadResult Result = Store.ReloadBatch(TempRoot, Trial);
		TestFalse(FString::Printf(TEXT("%s：批次必须失败"), Name), Result.bSuccess);
		TestFalse(FString::Printf(TEXT("%s：不得返回新快照"), Name), Result.Snapshot.IsValid());
		TestTrue(FString::Printf(TEXT("%s：诊断应定位文件、条目、字段和原因"), Name),
			HasDiagnostic(Result.Diagnostics, File, Entry, Field, Reason));
		TestTrue(FString::Printf(TEXT("%s：必须保留旧快照"), Name), Store.GetActiveSnapshot() == OldSnapshot);
	};

	// 每个负例从原始数据改动一个字段或条目，避免依赖同一批次的其他失败。
	const auto CheckMutation = [&](const TCHAR* Name, const FString& File, const TCHAR* From, const TCHAR* To,
		const TCHAR* Entry, const TCHAR* Field, const TCHAR* Reason)
	{
		const FString Path = FPaths::Combine(TempRoot, File);
		FString Original;
		if (!TestTrue(TEXT("应读取临时夹具"), FFileHelper::LoadFileToString(Original, *Path))) return;
		FString Modified = Original;
		Modified.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
		if (!TestTrue(Name, Modified.ReplaceInline(From, To, ESearchCase::CaseSensitive) > 0)) return;
		if (!TestTrue(TEXT("应写入负例夹具"), FFileHelper::SaveStringToFile(Modified, *Path))) return;
		CheckRejected(Name, Request, File, Entry, Field, Reason);
		TestTrue(TEXT("应恢复原始夹具"), FFileHelper::SaveStringToFile(Original, *Path));
	};

	const FString& MainFile = Request.MainSealsRelativePath;
	const FString& SupportFile = Request.SupportSealsRelativePath;
	const TCHAR* MainId = TEXT("MSEAL_DEMO_AEGIS");
	const TCHAR* ProbId = TEXT("SSEAL_DEMO_PROB_BOOST");
	const TCHAR* LimitMod = TEXT("MOD_DEMO_LIMIT_ADD_1");
	const TCHAR* EffectMod = TEXT("MOD_DEMO_ON_SHIELD_DRAW");
	CheckMutation(TEXT("极大 maxLevel"), MainFile, TEXT("\"maxLevel\": 5"), TEXT("\"maxLevel\": 2147483647"),
		MainId, TEXT("maxLevel"), TEXT("超出品质"));
	CheckMutation(TEXT("空等级表"), MainFile, TEXT("\"levels\": ["), TEXT("\"levels\": [], \"unusedLevels\": ["),
		MainId, TEXT("levels"), TEXT("不得为空"));
	CheckMutation(TEXT("等级表断层"), SupportFile, TEXT("{ \"level\": 3, \"parameters\": { \"BonusBp\": 2500 } },"),
		TEXT(""), ProbId, TEXT("levels"), TEXT("缺少连续等级 3"));
	CheckMutation(TEXT("已注册但未授予的技能覆写"), MainFile, TEXT("\"SKILL_DEMO_SEAL_GRANTED_SHIELD\": 1"), TEXT("\"SKILL_DEMO_ONCE_DRAW\": 1"),
		TEXT("MSEAL_DEMO_AEGIS.levels[0]"), TEXT("levels.skillLevels.SKILL_DEMO_ONCE_DRAW"), TEXT("grantedSkillIds"));
	CheckMutation(TEXT("未知技能等级覆写"), MainFile, TEXT("\"SKILL_DEMO_SEAL_GRANTED_SHIELD\": 1"), TEXT("\"SKILL_UNKNOWN_S23\": 1"),
		TEXT("MSEAL_DEMO_AEGIS.levels[0]"), TEXT("levels.skillLevels.SKILL_UNKNOWN_S23"), TEXT("grantedSkillIds"));
	CheckMutation(TEXT("授予非 MainSeal 来源技能"), MainFile, TEXT("\"SKILL_DEMO_SEAL_GRANTED_SHIELD\""), TEXT("\"SKILL_DEMO_ONCE_DRAW\""),
		MainId, TEXT("grantedSkillIds"), TEXT("来源不是 MainSeal"));
	CheckMutation(TEXT("未知授予技能"), MainFile, TEXT("\"SKILL_DEMO_SEAL_GRANTED_SHIELD\""), TEXT("\"SKILL_UNKNOWN_S23\""),
		MainId, TEXT("grantedSkillIds"), TEXT("SKILL_UNKNOWN_S23 不存在"));
	CheckMutation(TEXT("未知目标技能"), SupportFile, TEXT("\"SKILL_DEMO_ONCE_DRAW\""), TEXT("\"SKILL_UNKNOWN_S23\""),
		LimitMod, TEXT("target"), TEXT("SKILL_UNKNOWN_S23 不存在"));
	CheckMutation(TEXT("未知追加子效果处理器"), SupportFile, TEXT("\"EFF_DRAW_CARDS\""), TEXT("\"EFF_UNKNOWN_S23\""),
		EffectMod, TEXT("value.handlerId"), TEXT("EFF_UNKNOWN_S23"));
	CheckMutation(TEXT("未知追加子效果谓词"), SupportFile, TEXT("\"triggerTiming\": \"OnSuccess\","),
		TEXT("\"triggerTiming\": \"OnSuccess\", \"conditions\": [\"COND_UNKNOWN_S23\"],"),
		EffectMod, TEXT("value.conditions"), TEXT("COND_UNKNOWN_S23"));
	CheckMutation(TEXT("未知追加条件谓词"), SupportFile, TEXT("\"op\": \"Add\",\n          \"value\": 1"),
		TEXT("\"op\": \"AppendCondition\", \"value\": \"COND_UNKNOWN_S23\""), LimitMod, TEXT("value"), TEXT("COND_UNKNOWN_S23"));
	CheckMutation(TEXT("替换条件值为整数"), SupportFile, TEXT("\"op\": \"Add\",\n          \"value\": 1"),
		TEXT("\"op\": \"ReplaceCondition\", \"value\": 1"), LimitMod, TEXT("value"), TEXT("谓词 ID 字符串"));
	CheckMutation(TEXT("非法概率运算"), SupportFile, TEXT("\"op\": \"AddBp\""), TEXT("\"op\": \"Add\""),
		TEXT("MOD_DEMO_PROB_ADD_1500"), TEXT("op"), TEXT("Probability 不允许"));
	CheckMutation(TEXT("非法数值运算"), SupportFile, TEXT("\"op\": \"Add\""), TEXT("\"op\": \"AddRelativeBp\""),
		TEXT("MOD_DEMO_DRAW_ADD_1"), TEXT("op"), TEXT("NumericParam 不允许"));
	CheckMutation(TEXT("非法限次运算"), SupportFile, TEXT("\"op\": \"Add\""), TEXT("\"op\": \"Override\""),
		LimitMod, TEXT("op"), TEXT("QuotaCostCondition 不允许"));
	CheckMutation(TEXT("非法追加效果运算"), SupportFile, TEXT("\"op\": \"AppendEffect\""), TEXT("\"op\": \"ReplaceCondition\""),
		EffectMod, TEXT("op"), TEXT("AppendedSubEffect 不允许"));
	CheckMutation(TEXT("未知辅印同名策略"), SupportFile, TEXT("\"duplicatePolicy\": \"Reject\""), TEXT("\"duplicatePolicy\": \"Unknown\""),
		ProbId, TEXT("duplicatePolicy"), TEXT("Unknown"));
	CheckMutation(TEXT("缺少辅印同名策略"), SupportFile, TEXT("\"duplicatePolicy\": \"Reject\","), TEXT(""),
		ProbId, TEXT("duplicatePolicy"), TEXT("缺失"));

	for (const FString& File : {MainFile, SupportFile})
	{
		const bool bMain = File == MainFile;
		const TCHAR* Entry = bMain ? MainId : ProbId;
		CheckMutation(TEXT("未知白名单英雄"), File,
			bMain ? TEXT("\"applicableHeroIds\": [\"HERO_DEMO_VANGUARD\"]") : TEXT("\"applicableHeroIds\": []"),
			TEXT("\"applicableHeroIds\": [\"HERO_UNKNOWN_S23\"]"), Entry, TEXT("applicableHeroIds"), TEXT("HERO_UNKNOWN_S23"));
		CheckMutation(TEXT("未知黑名单英雄"), File, TEXT("\"excludedHeroIds\": []"),
			TEXT("\"excludedHeroIds\": [\"HERO_UNKNOWN_S23\"]"), Entry, TEXT("excludedHeroIds"), TEXT("HERO_UNKNOWN_S23"));
	}
	FHeroKillDataBatchRequest MissingMain = Request;
	MissingMain.MainSealsRelativePath = TEXT("Seals/Main/missing_main_seals.json");
	CheckRejected(TEXT("非默认主印路径缺失"), MissingMain, MissingMain.MainSealsRelativePath, TEXT("<root>"), TEXT("<file>"), TEXT("缺失"));
	FHeroKillDataBatchRequest MissingSupport = Request;
	MissingSupport.SupportSealsRelativePath = TEXT("Seals/Support/missing_support_seals.json");
	CheckRejected(TEXT("非默认辅印路径缺失"), MissingSupport, MissingSupport.SupportSealsRelativePath, TEXT("<root>"), TEXT("<file>"), TEXT("缺失"));

	TestTrue(TEXT("应移除默认主印文件"), IFileManager::Get().Delete(*FPaths::Combine(TempRoot, MainFile), true));
	TestTrue(TEXT("应移除默认辅印文件"), IFileManager::Get().Delete(*FPaths::Combine(TempRoot, SupportFile), true));
	const FHeroKillDataLoadResult Legacy = Store.ReloadBatch(TempRoot, Request);
	if (TestTrue(TEXT("旧版无印夹具应允许缺省默认印文件"), Legacy.bSuccess)
		&& TestTrue(TEXT("旧版夹具应发布快照"), Legacy.Snapshot.IsValid()))
	{
		TestEqual(TEXT("旧版无印夹具主印表为空"), Legacy.Snapshot->MainSealsById.Num(), 0);
		TestEqual(TEXT("旧版无印夹具辅印表为空"), Legacy.Snapshot->SupportSealsById.Num(), 0);
	}
	return !HasAnyErrors();
}
