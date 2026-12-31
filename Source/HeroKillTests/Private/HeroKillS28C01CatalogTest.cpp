// 版权与工程归属：HeroKill
// 职责：全量核销 HK-CORE-006 Step 28C-01（01.01～01.10 共 10 行）原子时刻 13 族 164 项唯一归属与写点目录契约。
// 依赖：AutomationTest、HKAtomicCatalog.h。
// 生命周期边界：只读独立定稿表做自动化对账，零修改既有生产状态。

#include "CoreMinimal.h"
#include "Kernel/HKAtomicCatalog.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C01Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	bool ReadSection(const TCHAR* FileName, const TCHAR* Section, TArray<TArray<FString>>& OutRows)
	{
		FString Contents;
		if (!FFileHelper::LoadFileToString(Contents, *FPaths::Combine(FPaths::ProjectDir(), TEXT("PlanDocs/HK-CORE-006"), FileName))) return false;
		TArray<FString> Lines;
		Contents.ParseIntoArrayLines(Lines);
		bool bInSection = false;
		for (const FString& Line : Lines)
		{
			if (Line.StartsWith(TEXT("## ")))
			{
				if (bInSection) break;
				bInSection = Line.Contains(Section);
			}
			if (!bInSection || !Line.StartsWith(TEXT("| ")) || Line.StartsWith(TEXT("| ---"))) continue;
			TArray<FString> Cells;
			Line.ParseIntoArray(Cells, TEXT("|"), true);
			for (FString& Cell : Cells) Cell.TrimStartAndEndInline();
			OutRows.Add(MoveTemp(Cells));
		}
		return bInSection && !OutRows.IsEmpty();
	}

	bool CheckMomentLinks(const FString& Cell)
	{
		int32 SearchFrom = 0;
		int32 Found = 0;
		for (;;)
		{
			const int32 Start = Cell.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromStart, SearchFrom);
			if (Start == INDEX_NONE) break;
			const int32 End = Cell.Find(TEXT("](CATALOG.md#"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Start);
			if (End != Start + 4 || FHKAtomicCatalog::FindByCode(Cell.Mid(Start + 1, 3)) == nullptr) return false;
			++Found;
			SearchFrom = End + 1;
		}
		return Found > 0;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_01Test, "HeroKill.S28C01.01_01.CatalogCompletenessAndMissingDetection", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_01Test::RunTest(const FString& Parameters)
{
	const TArray<FHKAtomicMomentDescriptor>& Full = FHKAtomicCatalog::GetAllEntries();
	TestEqual(TEXT("完整目录精确为 164 项"), Full.Num(), 164);
	FString CatalogText;
	if (!TestTrue(TEXT("读取已批准独立时刻目录"), FFileHelper::LoadFileToString(CatalogText, *FPaths::Combine(FPaths::ProjectDir(), TEXT("PlanDocs/HK-CORE-006/CATALOG.md"))))) return false;
	TArray<FString> CatalogLines; CatalogText.ParseIntoArrayLines(CatalogLines);
	TSet<FString> ExpectedCodes;
	for (const FString& Line : CatalogLines)
	{
		if (!Line.StartsWith(TEXT("| <a id="))) continue;
		TArray<FString> Cells; Line.ParseIntoArray(Cells, TEXT("|"), true);
		if (!TestTrue(TEXT("目录行包含编号分类与单位"), Cells.Num() >= 4)) continue;
		Cells[0].TrimStartAndEndInline(); Cells[1].TrimStartAndEndInline(); Cells[3].TrimStartAndEndInline();
		const FString Code = Cells[0].Right(3);
		const FHKAtomicMomentDescriptor* Entry = FHKAtomicCatalog::FindByCode(Code);
		TestFalse(Code + TEXT("独立编号不重复"), ExpectedCodes.Contains(Code)); ExpectedCodes.Add(Code);
		if (!TestNotNull(Code + TEXT("实现目录存在"), Entry)) continue;
		const EHKAtomicCategory ExpectedCategory = Cells[1] == TEXT("前") ? EHKAtomicCategory::Before
			: Cells[1] == TEXT("后") ? EHKAtomicCategory::After : Cells[1] == TEXT("查") ? EHKAtomicCategory::Query : EHKAtomicCategory::Record;
		TestEqual(Code + TEXT("单位与定稿一致"), Entry->Unit, Cells[3]);
		TestEqual(Code + TEXT("类别与定稿一致"), Entry->Category, ExpectedCategory);
	}
	TestEqual(TEXT("独立目录编号精确 164"), ExpectedCodes.Num(), 164);

	TArray<FString> Errors;
	TestTrue(TEXT("完整 164 项目录校验应通过"), FHKAtomicCatalog::ValidateCatalogEntries(Full, Errors));
	TestEqual(TEXT("完整目录无错误"), Errors.Num(), 0);

	// 删除 M07 后必须按编号精准报错
	TArray<FHKAtomicMomentDescriptor> Reduced = Full;
	const int32 Removed = Reduced.RemoveAll([](const FHKAtomicMomentDescriptor& D) { return D.Code == TEXT("M07"); });
	TestEqual(TEXT("精准移除 M07"), Removed, 1);
	TestFalse(TEXT("缺项目录必须校验失败"), FHKAtomicCatalog::ValidateCatalogEntries(Reduced, Errors));
	const bool bMentionsM07 = Errors.ContainsByPredicate([](const FString& E) { return E.Contains(TEXT("M07")); });
	TestTrue(TEXT("缺项错误必须指明缺失编号 M07"), bMentionsM07);

	// 篡改分类（After->Record）与互换两项枚举必须被独立基准校验拦截（M2-R1-01）
	TArray<FHKAtomicMomentDescriptor> BadCat = Full;
	BadCat[2].Category = EHKAtomicCategory::Record;
	TestFalse(TEXT("篡改分类 After->Record 必须失败"), FHKAtomicCatalog::ValidateCatalogEntries(BadCat, Errors));

	TArray<FHKAtomicMomentDescriptor> Swapped = Full;
	Swap(Swapped[0].Moment, Swapped[1].Moment);
	TestFalse(TEXT("互换两项枚举值必须失败"), FHKAtomicCatalog::ValidateCatalogEntries(Swapped, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_02Test, "HeroKill.S28C01.01_02.DuplicateUnitAndDanglingReference", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_02Test::RunTest(const FString& Parameters)
{
	TArray<FHKAtomicMomentDescriptor> Dup = FHKAtomicCatalog::GetAllEntries();
	FHKAtomicMomentDescriptor Conflict = Dup[0];
	Conflict.Unit = TEXT("冲突单位");
	Dup.Add(Conflict);

	TArray<FString> Errors;
	TestFalse(TEXT("同号不同单位必须报错且禁止后写覆盖"), FHKAtomicCatalog::ValidateCatalogEntries(Dup, Errors));
	TestTrue(TEXT("错误应指出重复编号 G01"), Errors.ContainsByPredicate([](const FString& E) { return E.Contains(TEXT("G01")); }));

	TArray<FString> RefErrors;
	TestFalse(TEXT("悬空时刻编号必须报错"), FHKAtomicCatalog::ValidateMomentReferences({ TEXT("G01"), TEXT("Z99") }, RefErrors));
	TestTrue(TEXT("错误应指出悬空编号 Z99"), RefErrors.ContainsByPredicate([](const FString& E) { return E.Contains(TEXT("Z99")); }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_03Test, "HeroKill.S28C01.01_03.FourCategoriesDispatchResponsibility", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_03Test::RunTest(const FString& Parameters)
{
	int32 BeforeCount = 0, AfterCount = 0, QueryCount = 0, RecordCount = 0;
	for (const FHKAtomicMomentDescriptor& Desc : FHKAtomicCatalog::GetAllEntries())
	{
		switch (Desc.Category)
		{
		case EHKAtomicCategory::Before:
			++BeforeCount;
			TestTrue(TEXT("前类必须有派发职责"), Desc.HasDispatchResponsibility());
			break;
		case EHKAtomicCategory::After:
			++AfterCount;
			TestTrue(TEXT("后类必须有派发职责"), Desc.HasDispatchResponsibility());
			break;
		case EHKAtomicCategory::Query:
			++QueryCount;
			TestFalse(TEXT("查类必须零发动"), Desc.HasDispatchResponsibility());
			break;
		case EHKAtomicCategory::Record:
			++RecordCount;
			TestFalse(TEXT("记类必须零发动"), Desc.HasDispatchResponsibility());
			break;
		}
	}
	TestTrue(TEXT("四类均非空"), BeforeCount > 0 && AfterCount > 0 && QueryCount > 0 && RecordCount > 0);
	TestEqual(TEXT("四类之和等于 164"), BeforeCount + AfterCount + QueryCount + RecordCount, 164);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_04Test, "HeroKill.S28C01.01_04.UniqueWritePointNoResumeDuplicate", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_04Test::RunTest(const FString& Parameters)
{
	int32 ImplementedCnt = 0, PlannedCnt = 0, FixtureCnt = 0;
	for (const FHKAtomicMomentDescriptor& Desc : FHKAtomicCatalog::GetAllEntries())
	{
		TestFalse(TEXT("每项必须有非空唯一写点归属"), Desc.WritePointOwner.IsEmpty());
		TestFalse(TEXT("恢复路由不得作为重复发布者"), Desc.WritePointOwner.Contains(TEXT("ResumeTopFrame")));
		if (Desc.WritePointStatus == EHKWritePointStatus::ImplementedInKernel) ++ImplementedCnt;
		else if (Desc.WritePointStatus == EHKWritePointStatus::FixtureOnly) ++FixtureCnt;
		else ++PlannedCnt;
	}
	// M6 全量落实后，除仅夹具预留项（如 L12 复活、H16 上限变化）外全部 164 项均已在新内核实现，无悬空待接入项。
	TestTrue(TEXT("M6 全量落实：已接入与仅夹具均非空且无待接入项"), ImplementedCnt > 0 && FixtureCnt > 0 && PlannedCnt == 0);
	TestEqual(TEXT("三类之和精确等于 164"), ImplementedCnt + PlannedCnt + FixtureCnt, 164);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_05Test, "HeroKill.S28C01.01_05.FourCardMoveRoutesHaveSingleOwner", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_05Test::RunTest(const FString& Parameters)
{
	const FHKAtomicMomentDescriptor* Draw = FHKAtomicCatalog::FindByCode(TEXT("D05"));
	const FHKAtomicMomentDescriptor* Deal = FHKAtomicCatalog::FindByCode(TEXT("G03"));
	const FHKAtomicMomentDescriptor* Replace = FHKAtomicCatalog::FindByCode(TEXT("M15"));
	const FHKAtomicMomentDescriptor* DeathClear = FHKAtomicCatalog::FindByCode(TEXT("L11"));
	TestNotNull(TEXT("直接摸牌 D05 有归属"), Draw);
	TestNotNull(TEXT("开局发牌 G03 有归属"), Deal);
	TestNotNull(TEXT("装备替换 M15 有归属"), Replace);
	TestNotNull(TEXT("死亡清区 L11 有归属"), DeathClear);
	if (Draw && Deal && Replace && DeathClear)
	{
		// 按 HK-CORE-012 E 项已采纳决定：补齐完整 F 类名前缀，且死亡清区完成 L11 实际由 StepDeathFrame 发布（即使空区亦发出）。
		TestTrue(TEXT("三路移牌写点均归属 FHKCardMoveWritePoint，L11 归属 StepDeathFrame"),
			Draw->WritePointOwner.StartsWith(TEXT("FHKCardMoveWritePoint::"))
			&& Deal->WritePointOwner.StartsWith(TEXT("FHKCardMoveWritePoint::"))
			&& Replace->WritePointOwner.StartsWith(TEXT("FHKCardMoveWritePoint::"))
			&& DeathClear->WritePointOwner == TEXT("FHKBattleFlowKernel::StepDeathFrame"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_06Test, "HeroKill.S28C01.01_06.HeroesSkillsAndMainSealGrantBaseline", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_06Test::RunTest(const FString& Parameters)
{
	TArray<TArray<FString>> Rows;
	if (!TestTrue(TEXT("读取冻结英雄及主印对象表"), HeroKillS28C01Tests::ReadSection(TEXT("MAPPING.md"), TEXT("英雄与主印"), Rows))) return false;
	TSet<FString> Heroes, Skills, Forbidden;
	int32 Grantable = 0;
	for (const auto& Row : Rows)
	{
		if (Row.Num() != 7 || Row[0] == TEXT("英雄")) continue;
		Heroes.Add(Row[0]); Skills.Add(Row[1]);
		if (Row[2] == TEXT("禁授")) Forbidden.Add(Row[1]);
		else if (Row[2].StartsWith(TEXT("★"))) ++Grantable;
		TestTrue(Row[1] + TEXT("时刻引用可达"), HeroKillS28C01Tests::CheckMomentLinks(Row[4]));
		TestTrue(Row[1] + TEXT("有正式复验步骤"), Row[6].Contains(TEXT("Steps/")));
	}
	TestEqual(TEXT("正式英雄总数"), Heroes.Num(), 39);
	TestEqual(TEXT("原生技能总数"), Skills.Num(), 60);
	TestEqual(TEXT("可授主印数"), Grantable, 55);
	const TSet<FString> ExpectedForbidden = { TEXT("门神"), TEXT("谪仙"), TEXT("变法"), TEXT("鸩杀"), TEXT("诀别") };
	TestEqual(TEXT("禁授原生技能数"), Forbidden.Num(), ExpectedForbidden.Num());
	for (const FString& Skill : ExpectedForbidden) TestTrue(Skill + TEXT("禁止授印"), Forbidden.Contains(Skill));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_07Test, "HeroKill.S28C01.01_07.SupportSealsElevenGroupsFiveStars", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_07Test::RunTest(const FString& Parameters)
{
	TArray<TArray<FString>> Rows;
	if (!TestTrue(TEXT("读取冻结辅印对象表"), HeroKillS28C01Tests::ReadSection(TEXT("MAPPING.md"), TEXT("独立辅印"), Rows))) return false;
	TSet<FString> Groups, Grades;
	for (const auto& Row : Rows)
	{
		if (Row.Num() != 6 || Row[0] == TEXT("辅印")) continue;
		TestFalse(TEXT("组键不重复"), Groups.Contains(Row[1])); Groups.Add(Row[1]);
		for (int32 Star = 1; Star <= 5; ++Star) Grades.Add(FString::Printf(TEXT("%s_S%d"), *Row[1], Star));
		TestTrue(Row[0] + TEXT("时刻引用可达"), HeroKillS28C01Tests::CheckMomentLinks(Row[3]));
		TestTrue(Row[0] + TEXT("有正式复验步骤"), Row[5].Contains(TEXT("Steps/")));
	}
	TestEqual(TEXT("独立辅印组数"), Groups.Num(), 11);
	TestEqual(TEXT("独立辅印逐档展开数"), Grades.Num(), 55);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_08Test, "HeroKill.S28C01.01_08.DeckThirtyKinds106CardsAndEquipBaseline", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_08Test::RunTest(const FString& Parameters)
{
	TArray<TArray<FString>> Rows;
	if (!TestTrue(TEXT("读取冻结牌库对象表"), HeroKillS28C01Tests::ReadSection(TEXT("MAPPING.md"), TEXT("基本牌、锦囊与全部装备"), Rows))) return false;
	TSet<FString> CardIds;
	int32 TotalCards = 0, EquipKinds = 0, EquipCards = 0, SkillGrantingEquipKinds = 0;
	for (const auto& Row : Rows)
	{
		if (Row.Num() != 6 || !Row[0].StartsWith(TEXT("CARD_"))) continue;
		TestFalse(TEXT("牌定义 ID 不重复"), CardIds.Contains(Row[0])); CardIds.Add(Row[0]);
		const int32 Copies = FCString::Atoi(*Row[2]); TotalCards += Copies;
		TestTrue(Row[0] + TEXT("份数合法"), Copies > 0);
		if (Row[0].StartsWith(TEXT("CARD_EQUIP_")))
		{
			++EquipKinds; EquipCards += Copies;
			if (!Row[0].StartsWith(TEXT("CARD_EQUIP_HORSE_")) && Row[0] != TEXT("CARD_EQUIP_TIGER_TALLY") && Row[0] != TEXT("CARD_EQUIP_WOLF_MACE")) ++SkillGrantingEquipKinds;
		}
		TestTrue(Row[0] + TEXT("时刻引用可达"), HeroKillS28C01Tests::CheckMomentLinks(Row[3]));
		TestTrue(Row[0] + TEXT("有正式复验步骤"), Row[5].Contains(TEXT("Steps/")));
	}
	TestEqual(TEXT("牌种数"), CardIds.Num(), 30);
	TestEqual(TEXT("实体牌数"), TotalCards, 106);
	TestEqual(TEXT("装备种数"), EquipKinds, 15);
	TestEqual(TEXT("装备件数"), EquipCards, 17);
	TestEqual(TEXT("技能授予装备种数"), SkillGrantingEquipKinds, 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_09Test, "HeroKill.S28C01.01_09.FixtureOnlyMomentsNotFormalDefinitions", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_09Test::RunTest(const FString& Parameters)
{
	const FHKAtomicMomentDescriptor* Revive = FHKAtomicCatalog::FindByCode(TEXT("L12"));
	const FHKAtomicMomentDescriptor* MaxHp = FHKAtomicCatalog::FindByCode(TEXT("H16"));
	TestNotNull(TEXT("L12 复活在目录中"), Revive);
	TestNotNull(TEXT("H16 上限变化在目录中"), MaxHp);
	if (Revive && MaxHp)
	{
		TestTrue(TEXT("L12 标记为仅夹具，不列正式定义"), Revive->bFixtureOnly && Revive->FormalReverifyStep == TEXT("Fixture"));
		TestTrue(TEXT("H16 标记为仅夹具，不列正式定义"), MaxHp->bFixtureOnly && MaxHp->FormalReverifyStep == TEXT("Fixture"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C01_10Test, "HeroKill.S28C01.01_10.AllMomentsHaveVerifyAndReverifyOwner", HeroKillS28C01Tests::Flags)
bool FHeroKillS28C01_10Test::RunTest(const FString& Parameters)
{
	FString TraceText;
	TestTrue(TEXT("读取 005 原 30 行反查表"), FFileHelper::LoadFileToString(TraceText, *FPaths::Combine(FPaths::ProjectDir(), TEXT("PlanDocs/HK-CORE-006/TRACE.md"))));
	TArray<FString> Lines; TraceText.ParseIntoArrayLines(Lines);
	TSet<int32> OldRows;
	for (const FString& Line : Lines)
	{
		if (!Line.StartsWith(TEXT("| 28C-"))) continue;
		const int32 OldRow = FCString::Atoi(*Line.Mid(6, 2));
		TestTrue(TEXT("旧行号在批准范围且唯一"), OldRow >= 1 && OldRow <= 30 && !OldRows.Contains(OldRow));
		OldRows.Add(OldRow);
		TestTrue(TEXT("旧行具有新子步验收链接"), Line.Contains(TEXT("Steps/28C-")));
	}
	TestEqual(TEXT("005 原 30 行全部反查"), OldRows.Num(), 30);
	const TSet<FString> ValidMilestones = { TEXT("M2"), TEXT("M3"), TEXT("M4"), TEXT("M5"), TEXT("M6") };
	for (const FHKAtomicMomentDescriptor& Desc : FHKAtomicCatalog::GetAllEntries())
	{
		TestTrue(FString::Printf(TEXT("%s 首次验收里程碑有效"), *Desc.Code), ValidMilestones.Contains(Desc.FirstVerifyMilestone));
		TestFalse(FString::Printf(TEXT("%s 正式复验步非空"), *Desc.Code), Desc.FormalReverifyStep.IsEmpty());
	}
	return true;
}

#endif
