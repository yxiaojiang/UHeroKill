// 版权与工程归属：HeroKill
// 职责：实现 Step 04 无头自动化回归用例 HeroKill.S04.*，核验 HeroKillData 模块的 GameData 防路径穿越解析、
//       正常加载 Step 02 最小夹具并核对展开牌量与花色点数分布，以及 9 类负例的精确定位与旧快照零污染保护。
// 依赖：HeroKillCore、HeroKillData 与 UE Core AutomationTest 框架。
// 生命周期边界：仅在 Editor / UnrealEditor-Cmd 无头测试运行期注册与执行，临时目录在测试结束时自动清理。

#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "StaticData/HeroKillGameDataLoader.h"
#include "StaticData/HeroKillGameDataStore.h"

namespace HeroKillS04TestInternal
{
	/**
	 * 检查诊断列表中是否存在匹配指定文件路径、条目 ID、字段名及可选原因子串列表的诊断条目。
	 */
	bool HasDiagnosticMatch(
		const TArray<FHeroKillDataDiagnostic>& Diagnostics,
		const FString& ExpectedFileSubstr,
		const FString& ExpectedEntryId,
		const FString& ExpectedFieldName,
		const TArray<FString>& ExpectedReasonSubstrs = {})
	{
		for (const FHeroKillDataDiagnostic& Diag : Diagnostics)
		{
			const bool bFileMatch = ExpectedFileSubstr.IsEmpty() || Diag.FilePath.Contains(ExpectedFileSubstr);
			const bool bEntryMatch = ExpectedEntryId.IsEmpty() || Diag.EntryId == ExpectedEntryId;
			const bool bFieldMatch = ExpectedFieldName.IsEmpty() || Diag.FieldName == ExpectedFieldName;
			if (bFileMatch && bEntryMatch && bFieldMatch && !Diag.Reason.IsEmpty())
			{
				bool bAllReasonsMatch = true;
				for (const FString& Sub : ExpectedReasonSubstrs)
				{
					if (!Sub.IsEmpty() && !Diag.Reason.Contains(Sub, ESearchCase::CaseSensitive))
					{
						bAllReasonsMatch = false;
						break;
					}
				}
				if (bAllReasonsMatch)
				{
					return true;
				}
			}
		}
		return false;
	}

	/**
	 * 将默认 GameData 中的规则、卡牌、牌表和英雄演示 JSON 复制至隔离临时目录，便于注入负例。
	 */
	bool CopyDemoTripletToTempDir(const FString& TempRootDir)
	{
		const FString SrcRoot = FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir();
		const TArray<FString> RelFiles = {
			TEXT("Rules/demo_rules.json"),
			TEXT("Cards/demo_cards.json"),
			TEXT("Decks/demo_deck.json"),
			TEXT("Heroes/demo_heroes.json"),
			TEXT("Skills/demo_skills.json")
		};

		IFileManager& FileManager = IFileManager::Get();
		for (const FString& Rel : RelFiles)
		{
			const FString SrcPath = FPaths::Combine(SrcRoot, Rel);
			const FString DstPath = FPaths::Combine(TempRootDir, Rel);
			FileManager.MakeDirectory(*FPaths::GetPath(DstPath), true);
			if (FileManager.Copy(*DstPath, *SrcPath, true, true) != COPY_OK)
			{
				return false;
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS04LoadDefaultDemoBatchTest,
	"HeroKill.S04.LoadDefaultDemoBatchAndDistribution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验 HeroKillData 正常加载 Step 02 最小夹具，精确核对 10 张卡牌、24 张牌表展开量及四花色/点数分布。
 */
bool FHeroKillS04LoadDefaultDemoBatchTest::RunTest(const FString& Parameters)
{
	FHeroKillGameDataStore Store;
	TestFalse(TEXT("初始状态不应存在生效快照"), Store.HasActiveSnapshot());

	const FHeroKillDataLoadResult LoadResult = Store.ReloadDefaultDemoBatch();
	TestTrue(TEXT("默认 Step 02 演示批次应整批校验通过"), LoadResult.bSuccess);
	TestEqual(TEXT("成功加载时诊断列表应为空"), LoadResult.Diagnostics.Num(), 0);
	TestTrue(TEXT("加载成功后存储器应持有有效只读快照"), Store.HasActiveSnapshot());

	const TSharedPtr<const FHeroKillGameDataSnapshot> Snapshot = Store.GetActiveSnapshot();
	if (!TestTrue(TEXT("生效快照指针应有效"), Snapshot.IsValid()))
	{
		return false;
	}

	TestEqual(TEXT("formatVersion 应为 1"), Snapshot->FormatVersion, 1);
	TestEqual(TEXT("contentVersion 应为 0.1.0-demo"), Snapshot->ContentVersion, FString(TEXT("0.1.0-demo")));
	TestEqual(TEXT("dataScope 应为 DEMO"), Snapshot->DataScope, FString(TEXT("DEMO")));
	TestEqual(TEXT("ruleSetId 应为 RULE_V1_DEMO"), Snapshot->RuleSetId, FString(TEXT("RULE_V1_DEMO")));
	TestEqual(TEXT("已注册效果处理器数应为 14"), Snapshot->RegisteredEffectHandlers.Num(), 14);
	TestEqual(TEXT("卡牌静态定义数应为 10"), Snapshot->CardsById.Num(), 10);
	TestEqual(TEXT("牌表定义数应为 1"), Snapshot->DecksById.Num(), 1);

	// 核对典型卡牌强类型效果参数解析结果
	const FHeroKillCardDefinition* StrikeCard = Snapshot->CardsById.Find(TEXT("CARD_DEMO_STRIKE"));
	if (TestNotNull(TEXT("应加载到演武杀 CARD_DEMO_STRIKE"), StrikeCard))
	{
		int32 DamageVal = 0;
		TestEqual(TEXT("演武杀主类型应为 Basic"), StrikeCard->Category, EHeroKillCardCategory::Basic);
		TestTrue(TEXT("演武杀 Damage 参数应解析为整数 1"), StrikeCard->Effects.Num() == 1 && StrikeCard->Effects[0].Params.Contains(TEXT("Damage")) && StrikeCard->Effects[0].Params[TEXT("Damage")].TryGetInt(DamageVal) && DamageVal == 1);
	}

	const FHeroKillCardDefinition* DelayCard = Snapshot->CardsById.Find(TEXT("CARD_DEMO_DELAY_SKIP"));
	if (TestNotNull(TEXT("应加载到演武乐思 CARD_DEMO_DELAY_SKIP"), DelayCard))
	{
		FString SafeSuitVal;
		TestTrue(TEXT("演武乐思 SafeSuit 参数应解析为 Heart"), DelayCard->Effects.Num() == 1 && DelayCard->Effects[0].Params.Contains(TEXT("SafeSuit")) && DelayCard->Effects[0].Params[TEXT("SafeSuit")].TryGetString(SafeSuitVal) && SafeSuitVal == TEXT("Heart"));
	}

	// 核对牌表展开总牌量与花色/点数分布
	const FHeroKillDeckDistributionSummary* Summary = Snapshot->DeckSummariesById.Find(TEXT("DECK_DEMO_V1"));
	if (TestNotNull(TEXT("应生成 DECK_DEMO_V1 分布摘要"), Summary))
	{
		TestEqual(TEXT("DECK_DEMO_V1 展开总牌数应为 24"), Summary->TotalExpandedCards, 24);
		TestEqual(TEXT("黑桃展开数应为 6"), Summary->SuitCounts.FindRef(EHeroKillCardSuit::Spade), 6);
		TestEqual(TEXT("红桃展开数应为 8"), Summary->SuitCounts.FindRef(EHeroKillCardSuit::Heart), 8);
		TestEqual(TEXT("梅花展开数应为 3"), Summary->SuitCounts.FindRef(EHeroKillCardSuit::Club), 3);
		TestEqual(TEXT("方块展开数应为 7"), Summary->SuitCounts.FindRef(EHeroKillCardSuit::Diamond), 7);

		TestEqual(TEXT("点数 1 展开数应为 1"), Summary->RankCounts.FindRef(1), 1);
		TestEqual(TEXT("点数 2 展开数应为 6"), Summary->RankCounts.FindRef(2), 6);
		TestEqual(TEXT("点数 3 展开数应为 4"), Summary->RankCounts.FindRef(3), 4);
		TestEqual(TEXT("点数 7 展开数应为 6"), Summary->RankCounts.FindRef(7), 6);
		TestEqual(TEXT("点数 13 展开数应为 1"), Summary->RankCounts.FindRef(13), 1);
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS04PathTraversalProtectionTest,
	"HeroKill.S04.PathTraversalProtection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验 GameData 路径解析器拦截一切越界相对路径、绝对路径与盘符路径，同时允许合法子路径通过。
 */
bool FHeroKillS04PathTraversalProtectionTest::RunTest(const FString& Parameters)
{
	const FString RootDir = FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir();
	FString ResolvedPath;
	FHeroKillDataDiagnostic Diag;

	TestTrue(
		TEXT("合法相对路径 Cards/demo_cards.json 应解析通过"),
		FHeroKillGameDataPathResolver::TryResolveSafePath(RootDir, TEXT("Cards/demo_cards.json"), ResolvedPath, Diag));
	TestTrue(TEXT("解析结果应位于 GameData 根目录内"), ResolvedPath.StartsWith(RootDir + TEXT("/"), ESearchCase::IgnoreCase));

	const TArray<FString> UnsafePaths = {
		TEXT(""),
		TEXT("../Config/DefaultGame.ini"),
		TEXT("Cards/../../HeroKill.uproject"),
		TEXT("..\\Config\\DefaultGame.ini"),
		TEXT("C:/Windows/win.ini"),
		TEXT("/etc/passwd"),
		TEXT("\\Windows\\win.ini"),
		TEXT(".")
	};

	for (const FString& Unsafe : UnsafePaths)
	{
		FString OutPath;
		FHeroKillDataDiagnostic OutDiag;
		TestFalse(
			FString::Printf(TEXT("越界或非法路径 '%s' 必须被拒绝"), *Unsafe),
			FHeroKillGameDataPathResolver::TryResolveSafePath(RootDir, Unsafe, OutPath, OutDiag));
		TestTrue(FString::Printf(TEXT("拒绝 '%s' 时输出路径应为空"), *Unsafe), OutPath.IsEmpty());
		TestEqual(FString::Printf(TEXT("拒绝 '%s' 时诊断字段名应为 relativePath"), *Unsafe), OutDiag.FieldName, FString(TEXT("relativePath")));
		TestFalse(FString::Printf(TEXT("拒绝 '%s' 时诊断原因不得为空"), *Unsafe), OutDiag.Reason.IsEmpty());
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS04AtomicNegativesAndSnapshotProtectionTest,
	"HeroKill.S04.AtomicValidationNegativesAndSnapshotProtection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 逐项注入缺文件、坏 JSON、不支持版本、重号、未知效果 ID、悬空卡牌引用、非法份数、总牌数不符与越界路径，
 * 验证错误精确定位且已加载的旧版只读快照零污染。
 */
bool FHeroKillS04AtomicNegativesAndSnapshotProtectionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS04TestInternal;

	// 1. 先加载一份合法快照作为基线，后续全部负例必须保持该快照指针与内容 100% 不变
	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult BaselineResult = Store.ReloadDefaultDemoBatch();
	if (!TestTrue(TEXT("前置加载合法基线快照应成功"), BaselineResult.bSuccess && Store.HasActiveSnapshot()))
	{
		return false;
	}
	const TSharedPtr<const FHeroKillGameDataSnapshot> OldSnapshot = Store.GetActiveSnapshot();

	const FString TempRootDir = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Temp"), FString::Printf(TEXT("HeroKillS04_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));

	auto VerifyOldSnapshotIntact = [&]()
	{
		TestTrue(TEXT("负例失败后旧快照指针必须保持同一实例（零污染）"), Store.GetActiveSnapshot() == OldSnapshot);
		TestEqual(TEXT("旧快照卡牌数应仍为 10"), Store.GetActiveSnapshot()->CardsById.Num(), 10);
		TestEqual(TEXT("旧快照牌表展开数应仍为 24"), Store.GetActiveSnapshot()->DeckSummariesById[TEXT("DECK_DEMO_V1")].TotalExpandedCards, 24);
	};

	auto ResetTempDir = [&]() -> bool
	{
		IFileManager::Get().DeleteDirectory(*TempRootDir, false, true);
		return CopyDemoTripletToTempDir(TempRootDir);
	};

	// 负例 1：缺文件
	{
		TestTrue(TEXT("准备负例临时目录（缺文件）"), ResetTempDir());
		FHeroKillDataBatchRequest Req;
		Req.CardsRelativePath = TEXT("Cards/missing_cards.json");
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, Req);
		TestFalse(TEXT("缺文件时必须加载失败"), Res.bSuccess);
		TestFalse(TEXT("失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(TEXT("缺文件诊断应定位至 Cards/missing_cards.json 的 <file>"), HasDiagnosticMatch(Res.Diagnostics, TEXT("missing_cards.json"), TEXT("<root>"), TEXT("<file>")));
		VerifyOldSnapshotIntact();
	}

	// 负例 2：坏 JSON 语法
	{
		TestTrue(TEXT("准备负例临时目录（坏 JSON）"), ResetTempDir());
		FFileHelper::SaveStringToFile(TEXT("{ \"formatVersion\": 1, broken_json "), *FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json")));
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("坏 JSON 时必须加载失败"), Res.bSuccess);
		TestTrue(TEXT("坏 JSON 诊断应定位至 demo_cards.json 的 <json>"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_cards.json"), TEXT("<root>"), TEXT("<json>")));
		VerifyOldSnapshotIntact();
	}

	// 负例 3：不支持的格式版本
	{
		TestTrue(TEXT("准备负例临时目录（版本不支持）"), ResetTempDir());
		const FString RulesPath = FPaths::Combine(TempRootDir, TEXT("Rules/demo_rules.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *RulesPath);
		Text.ReplaceInline(TEXT("\"formatVersion\": 1"), TEXT("\"formatVersion\": 99"));
		FFileHelper::SaveStringToFile(Text, *RulesPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("不支持的 formatVersion 必须失败"), Res.bSuccess);
		TestTrue(TEXT("版本诊断应定位至 demo_rules.json 的 formatVersion"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_rules.json"), TEXT("<root>"), TEXT("formatVersion")));
		VerifyOldSnapshotIntact();
	}

	// 负例 4：重复卡牌定义 ID
	{
		TestTrue(TEXT("准备负例临时目录（重复 ID）"), ResetTempDir());
		const FString CardsPath = FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *CardsPath);
		Text.ReplaceInline(TEXT("\"cardId\": \"CARD_DEMO_DODGE\""), TEXT("\"cardId\": \"CARD_DEMO_STRIKE\""));
		FFileHelper::SaveStringToFile(Text, *CardsPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("重复卡牌 ID 必须失败"), Res.bSuccess);
		TestTrue(TEXT("重号诊断应定位至 CARD_DEMO_STRIKE 的 cardId"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_cards.json"), TEXT("CARD_DEMO_STRIKE"), TEXT("cardId")));
		VerifyOldSnapshotIntact();
	}

	// 负例 5：未知/未注册效果处理器 ID
	{
		TestTrue(TEXT("准备负例临时目录（未知效果 ID）"), ResetTempDir());
		const FString CardsPath = FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *CardsPath);
		Text.ReplaceInline(TEXT("\"handlerId\": \"EFF_DEAL_DAMAGE\""), TEXT("\"handlerId\": \"EFF_UNKNOWN_HANDLER\""));
		FFileHelper::SaveStringToFile(Text, *CardsPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("未知效果处理器 ID 必须失败"), Res.bSuccess);
		TestTrue(TEXT("未知处理器诊断应定位至 CARD_DEMO_STRIKE 的 handlerId"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_cards.json"), TEXT("CARD_DEMO_STRIKE"), TEXT("handlerId")));
		VerifyOldSnapshotIntact();
	}

	// 负例 6：牌表引用不存在的卡牌 ID
	{
		TestTrue(TEXT("准备负例临时目录（悬空卡牌引用）"), ResetTempDir());
		const FString DecksPath = FPaths::Combine(TempRootDir, TEXT("Decks/demo_deck.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *DecksPath);
		Text.ReplaceInline(TEXT("\"cardId\": \"CARD_DEMO_STRIKE\", \"suit\": \"Spade\""), TEXT("\"cardId\": \"CARD_NOT_EXIST\", \"suit\": \"Spade\""));
		FFileHelper::SaveStringToFile(Text, *DecksPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("牌表悬空卡牌引用必须失败"), Res.bSuccess);
		TestTrue(TEXT("悬空引用诊断应定位至 DECK_DEMO_V1.entries[0] 的 cardId"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_deck.json"), TEXT("DECK_DEMO_V1.entries[0]"), TEXT("cardId")));
		VerifyOldSnapshotIntact();
	}

	// 负例 7：单条目份数 <= 0
	{
		TestTrue(TEXT("准备负例临时目录（非法份数）"), ResetTempDir());
		const FString DecksPath = FPaths::Combine(TempRootDir, TEXT("Decks/demo_deck.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *DecksPath);
		Text.ReplaceInline(TEXT("\"rank\": 7, \"count\": 4"), TEXT("\"rank\": 7, \"count\": 0"));
		FFileHelper::SaveStringToFile(Text, *DecksPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("牌表份数 <= 0 必须失败"), Res.bSuccess);
		TestTrue(TEXT("非法份数诊断应定位至 DECK_DEMO_V1.entries[0] 的 count"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_deck.json"), TEXT("DECK_DEMO_V1.entries[0]"), TEXT("count")));
		VerifyOldSnapshotIntact();
	}

	// 负例 8：总牌数异常（expectedTotalCount 不一致）
	{
		TestTrue(TEXT("准备负例临时目录（总牌数异常）"), ResetTempDir());
		const FString DecksPath = FPaths::Combine(TempRootDir, TEXT("Decks/demo_deck.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *DecksPath);
		Text.ReplaceInline(TEXT("\"expectedTotalCount\": 24"), TEXT("\"expectedTotalCount\": 99"));
		FFileHelper::SaveStringToFile(Text, *DecksPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("牌表总牌数异常必须失败"), Res.bSuccess);
		TestTrue(TEXT("总牌数异常诊断应定位至 DECK_DEMO_V1 的 expectedTotalCount"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_deck.json"), TEXT("DECK_DEMO_V1"), TEXT("expectedTotalCount")));
		VerifyOldSnapshotIntact();
	}

	// 负例 9：越界相对路径（路径穿越）
	{
		FHeroKillDataBatchRequest Req;
		Req.RulesRelativePath = TEXT("../HeroKill.uproject");
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, Req);
		TestFalse(TEXT("越界相对路径必须被拒绝"), Res.bSuccess);
		TestFalse(TEXT("越界路径失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(TEXT("越界路径诊断应定位至 relativePath"), HasDiagnosticMatch(Res.Diagnostics, TEXT("../HeroKill.uproject"), TEXT("<root>"), TEXT("relativePath")));
		VerifyOldSnapshotIntact();
	}

	// 负例 10（S04-01）：批次内容版本 contentVersion 混批
	{
		TestTrue(TEXT("准备负例临时目录（混批 contentVersion）"), ResetTempDir());
		const FString CardsPath = FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *CardsPath);
		Text.ReplaceInline(TEXT("\"contentVersion\": \"0.1.0-demo\""), TEXT("\"contentVersion\": \"0.2.0-demo\""));
		FFileHelper::SaveStringToFile(Text, *CardsPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("混批 contentVersion 必须失败"), Res.bSuccess);
		TestFalse(TEXT("混批 contentVersion 失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(TEXT("混批版本诊断应定位至 demo_cards.json 的 contentVersion"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_cards.json"), TEXT("<root>"), TEXT("contentVersion")));
		VerifyOldSnapshotIntact();
	}

	// 负例 11（S04-01）：批次作用域 dataScope 混批
	{
		TestTrue(TEXT("准备负例临时目录（混批 dataScope）"), ResetTempDir());
		const FString DecksPath = FPaths::Combine(TempRootDir, TEXT("Decks/demo_deck.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *DecksPath);
		Text.ReplaceInline(TEXT("\"dataScope\": \"DEMO\""), TEXT("\"dataScope\": \"OFFICIAL\""));
		FFileHelper::SaveStringToFile(Text, *DecksPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("混批 dataScope 必须失败"), Res.bSuccess);
		TestFalse(TEXT("混批 dataScope 失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(TEXT("混批作用域诊断应定位至 demo_deck.json 的 dataScope"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_deck.json"), TEXT("<root>"), TEXT("dataScope")));
		VerifyOldSnapshotIntact();
	}

	// 负例 12（S04-02）：牌表份数传入接近整数的小数 4.000000001
	{
		TestTrue(TEXT("准备负例临时目录（牌表非整数份数）"), ResetTempDir());
		const FString DecksPath = FPaths::Combine(TempRootDir, TEXT("Decks/demo_deck.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *DecksPath);
		Text.ReplaceInline(TEXT("\"rank\": 7, \"count\": 4"), TEXT("\"rank\": 7, \"count\": 4.000000001"));
		FFileHelper::SaveStringToFile(Text, *DecksPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("牌表小数份数 4.000000001 必须被拒绝"), Res.bSuccess);
		TestFalse(TEXT("牌表小数份数失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(TEXT("牌表小数份数诊断应定位至 DECK_DEMO_V1.entries[0] 的 count"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_deck.json"), TEXT("DECK_DEMO_V1.entries[0]"), TEXT("count")));
		VerifyOldSnapshotIntact();
	}

	// 负例 13（S04-02）：效果参数传入接近整数的小数 1.000000001
	{
		TestTrue(TEXT("准备负例临时目录（效果参数非整数）"), ResetTempDir());
		const FString CardsPath = FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *CardsPath);
		Text.ReplaceInline(TEXT("\"Damage\": 1"), TEXT("\"Damage\": 1.000000001"));
		FFileHelper::SaveStringToFile(Text, *CardsPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("效果小数参数 1.000000001 必须被拒绝"), Res.bSuccess);
		TestFalse(TEXT("效果小数参数失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(TEXT("效果小数参数诊断应定位至 CARD_DEMO_STRIKE 的 params.Damage"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_cards.json"), TEXT("CARD_DEMO_STRIKE"), TEXT("params.Damage")));
		VerifyOldSnapshotIntact();
	}

	// 负例 14（S04-03）：卡牌目标上下限倒置（maxTargets < minTargets）
	{
		TestTrue(TEXT("准备负例临时目录（目标上下限倒置）"), ResetTempDir());
		const FString CardsPath = FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *CardsPath);
		Text.ReplaceInline(TEXT("\"minTargets\": 1,\n      \"maxTargets\": 1,"), TEXT("\"minTargets\": 2,\n      \"maxTargets\": 1,"));
		// 兼容 CRLF 行尾
		Text.ReplaceInline(TEXT("\"minTargets\": 1,\r\n      \"maxTargets\": 1,"), TEXT("\"minTargets\": 2,\r\n      \"maxTargets\": 1,"));
		FFileHelper::SaveStringToFile(Text, *CardsPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("目标上下限倒置必须失败"), Res.bSuccess);
		TestFalse(TEXT("目标上下限倒置失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(TEXT("目标上下限倒置诊断应精确定位至 CARD_DEMO_STRIKE 的 maxTargets"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_cards.json"), TEXT("CARD_DEMO_STRIKE"), TEXT("maxTargets")));
		VerifyOldSnapshotIntact();
	}

	// 负例 15（S04-03）：卡牌负距离 baseDistance = -1
	{
		TestTrue(TEXT("准备负例临时目录（负距离）"), ResetTempDir());
		const FString CardsPath = FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *CardsPath);
		Text.ReplaceInline(TEXT("\"baseDistance\": 1,\n      \"limitPerTurn\": 1,"), TEXT("\"baseDistance\": -1,\n      \"limitPerTurn\": 1,"));
		Text.ReplaceInline(TEXT("\"baseDistance\": 1,\r\n      \"limitPerTurn\": 1,"), TEXT("\"baseDistance\": -1,\r\n      \"limitPerTurn\": 1,"));
		FFileHelper::SaveStringToFile(Text, *CardsPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("负距离 baseDistance 必须失败"), Res.bSuccess);
		TestFalse(TEXT("负距离失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(TEXT("负距离诊断应精确定位至 CARD_DEMO_STRIKE 的 baseDistance"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_cards.json"), TEXT("CARD_DEMO_STRIKE"), TEXT("baseDistance")));
		VerifyOldSnapshotIntact();
	}

	// 负例 16（S04-03）：卡牌负限次 limitPerTurn = -1
	{
		TestTrue(TEXT("准备负例临时目录（负限次）"), ResetTempDir());
		const FString CardsPath = FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *CardsPath);
		Text.ReplaceInline(TEXT("\"limitPerTurn\": 1,\n      \"responseCardIds\": [\"CARD_DEMO_DODGE\"]"), TEXT("\"limitPerTurn\": -1,\n      \"responseCardIds\": [\"CARD_DEMO_DODGE\"]"));
		Text.ReplaceInline(TEXT("\"limitPerTurn\": 1,\r\n      \"responseCardIds\": [\"CARD_DEMO_DODGE\"]"), TEXT("\"limitPerTurn\": -1,\r\n      \"responseCardIds\": [\"CARD_DEMO_DODGE\"]"));
		FFileHelper::SaveStringToFile(Text, *CardsPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("负限次 limitPerTurn 必须失败"), Res.bSuccess);
		TestFalse(TEXT("负限次失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(TEXT("负限次诊断应精确定位至 CARD_DEMO_STRIKE 的 limitPerTurn"), HasDiagnosticMatch(Res.Diagnostics, TEXT("demo_cards.json"), TEXT("CARD_DEMO_STRIKE"), TEXT("limitPerTurn")));
		VerifyOldSnapshotIntact();
	}

	// 负例 17（S04-01 复测）：仅大小写不同的 contentVersion（0.1.0-DEMO vs 0.1.0-demo）
	{
		TestTrue(TEXT("准备负例临时目录（contentVersion 大小写不一致）"), ResetTempDir());
		const FString CardsPath = FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *CardsPath);
		Text.ReplaceInline(TEXT("\"contentVersion\": \"0.1.0-demo\""), TEXT("\"contentVersion\": \"0.1.0-DEMO\""));
		FFileHelper::SaveStringToFile(Text, *CardsPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("仅大小写不同的 contentVersion 必须失败"), Res.bSuccess);
		TestFalse(TEXT("contentVersion 大小写不一致时不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(
			TEXT("contentVersion 大小写不一致诊断应定位至 Cards/demo_cards.json 的 <root>/contentVersion 并包含实际值与规则文件值"),
			HasDiagnosticMatch(Res.Diagnostics, TEXT("Cards/demo_cards.json"), TEXT("<root>"), TEXT("contentVersion"), { TEXT("0.1.0-DEMO"), TEXT("0.1.0-demo") }));
		VerifyOldSnapshotIntact();
	}

	// 负例 18（S04-02 复测）：牌表份数传入在 double 下会舍入成整数的高精度小数 4.0000000000000001
	{
		TestTrue(TEXT("准备负例临时目录（牌表高精度非整数份数）"), ResetTempDir());
		const FString DecksPath = FPaths::Combine(TempRootDir, TEXT("Decks/demo_deck.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *DecksPath);
		Text.ReplaceInline(TEXT("\"rank\": 7, \"count\": 4"), TEXT("\"rank\": 7, \"count\": 4.0000000000000001"));
		FFileHelper::SaveStringToFile(Text, *DecksPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("牌表高精度小数份数 4.0000000000000001 必须被拒绝"), Res.bSuccess);
		TestFalse(TEXT("牌表高精度小数份数失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(
			TEXT("牌表高精度小数份数诊断应定位至 Decks/demo_deck.json 的 DECK_DEMO_V1.entries[0]/count 并包含原始非整数值"),
			HasDiagnosticMatch(Res.Diagnostics, TEXT("Decks/demo_deck.json"), TEXT("DECK_DEMO_V1.entries[0]"), TEXT("count"), { TEXT("4.0000000000000001") }));
		VerifyOldSnapshotIntact();
	}

	// 负例 19（S04-02 复测）：效果参数传入在 double 下会舍入成整数的高精度小数 1.00000000000000001
	{
		TestTrue(TEXT("准备负例临时目录（效果参数高精度非整数）"), ResetTempDir());
		const FString CardsPath = FPaths::Combine(TempRootDir, TEXT("Cards/demo_cards.json"));
		FString Text;
		FFileHelper::LoadFileToString(Text, *CardsPath);
		Text.ReplaceInline(TEXT("\"Damage\": 1"), TEXT("\"Damage\": 1.00000000000000001"));
		FFileHelper::SaveStringToFile(Text, *CardsPath);
		const FHeroKillDataLoadResult Res = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(TEXT("效果高精度小数参数 1.00000000000000001 必须被拒绝"), Res.bSuccess);
		TestFalse(TEXT("效果高精度小数参数失败结果不应返回新快照"), Res.Snapshot.IsValid());
		TestTrue(
			TEXT("效果高精度小数参数诊断应定位至 Cards/demo_cards.json 的 CARD_DEMO_STRIKE/params.Damage 并包含原始非整数值"),
			HasDiagnosticMatch(Res.Diagnostics, TEXT("Cards/demo_cards.json"), TEXT("CARD_DEMO_STRIKE"), TEXT("params.Damage"), { TEXT("1.00000000000000001") }));
		VerifyOldSnapshotIntact();
	}

	// 清理隔离临时目录
	IFileManager::Get().DeleteDirectory(*TempRootDir, false, true);

	return !HasAnyErrors();
}
