// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28C-01 验收行 01.06～01.10，核验英雄技能主印、辅印分档、牌库装备、夹具边界与旧 30 行归属。
// 依赖：HeroKillS28C01Expected、AutomationTest、FileHelper。
// 生命周期边界：使用独立冻结名单，不读取未审正式 JSON，不把夹具写成正式定义。

#include "CoreMinimal.h"
#include "HeroKillS28C01Expected.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01HeroSkillGrantMatrixTest,
	"HeroKill.S28C01.Mapping.HeroesSkillsAndGrantFlags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.06：39 人 60 技能，55 可授、5 禁授；禁授技能不得出现主印测试正例。
 */
bool FHeroKillS28C01HeroSkillGrantMatrixTest::RunTest(const FString& Parameters)
{
	const TArray<FHeroKillS28C01HeroSkillExpect>& Rows = HeroKillS28C01_ExpectedHeroSkills();
	TSet<FString> Heroes;
	TSet<FString> Skills;
	int32 Grantable = 0;
	int32 Forbidden = 0;
	const TArray<FString> ForbiddenNames = { TEXT("门神"), TEXT("谪仙"), TEXT("鸩杀"), TEXT("变法"), TEXT("诀别") };
	for (const FHeroKillS28C01HeroSkillExpect& Row : Rows)
	{
		Heroes.Add(Row.HeroName);
		TestFalse(FString::Printf(TEXT("技能名不得重复：%s"), *Row.SkillName), Skills.Contains(Row.SkillName));
		Skills.Add(Row.SkillName);
		TestTrue(FString::Printf(TEXT("%s 应有正式复验步"), *Row.SkillName), !Row.FormalRetestStep.IsEmpty());
		if (Row.bGrantable)
		{
			++Grantable;
			TestFalse(FString::Printf(TEXT("可授技能不应落在禁授名单：%s"), *Row.SkillName), ForbiddenNames.Contains(Row.SkillName));
		}
		else
		{
			++Forbidden;
			TestTrue(FString::Printf(TEXT("禁授技能必须是五专属之一：%s"), *Row.SkillName), ForbiddenNames.Contains(Row.SkillName));
		}
	}
	TestEqual(TEXT("英雄数应为 39"), Heroes.Num(), 39);
	TestEqual(TEXT("技能数应为 60"), Rows.Num(), 60);
	TestEqual(TEXT("可授应为 55"), Grantable, 55);
	TestEqual(TEXT("禁授应为 5"), Forbidden, 5);

	// 禁授无主印测试正例：本步独立名单只保留原生行，不生成主印正例夹具。
	for (const FString& Name : ForbiddenNames)
	{
		bool bFoundNative = false;
		for (const FHeroKillS28C01HeroSkillExpect& Row : Rows)
		{
			if (Row.SkillName == Name)
			{
				bFoundNative = true;
				TestFalse(TEXT("禁授行不得标为可授"), Row.bGrantable);
			}
		}
		TestTrue(FString::Printf(TEXT("禁授技能应保留原生行：%s"), *Name), bFoundNative);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01SupportSealGroupsTest,
	"HeroKill.S28C01.Mapping.SupportSealFiveStarsEach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.07：11 组各五档，无同组双装假设。
 */
bool FHeroKillS28C01SupportSealGroupsTest::RunTest(const FString& Parameters)
{
	const TArray<FHeroKillS28C01SupportSealExpect>& Groups = HeroKillS28C01_ExpectedSupportSeals();
	TestEqual(TEXT("辅印组应为 11"), Groups.Num(), 11);
	TSet<FString> Keys;
	TSet<FString> ExpandedIds;
	for (const FHeroKillS28C01SupportSealExpect& Group : Groups)
	{
		TestFalse(FString::Printf(TEXT("组键不得为空：%s"), *Group.SealName), Group.GroupKey.IsEmpty());
		TestFalse(FString::Printf(TEXT("组键不得重复：%s"), *Group.GroupKey), Keys.Contains(Group.GroupKey));
		TestFalse(FString::Printf(TEXT("组键首尾不得为下划线：%s"), *Group.GroupKey),
			Group.GroupKey.StartsWith(TEXT("_")) || Group.GroupKey.EndsWith(TEXT("_")));
		TestTrue(FString::Printf(TEXT("%s 应有正式复验步"), *Group.SealName), !Group.FormalRetestStep.IsEmpty());
		for (const TCHAR Ch : Group.GroupKey)
		{
			TestTrue(FString::Printf(TEXT("组键应仅含大写字母或下划线：%s"), *Group.GroupKey),
				(Ch >= TEXT('A') && Ch <= TEXT('Z')) || Ch == TEXT('_'));
		}
		Keys.Add(Group.GroupKey);
		for (int32 Star = 1; Star <= 5; ++Star)
		{
			// S28C01-R1-02：核对 SUP_<组键>_S<星> 约定命名格式与唯一展开，不做恒真前缀判断。
			const FString SealId = FString::Printf(TEXT("SUP_%s_S%d"), *Group.GroupKey, Star);
			const FString ExpectedSuffix = FString::Printf(TEXT("_S%d"), Star);
			FString ParsedKey = SealId;
			TestTrue(FString::Printf(TEXT("展开 ID 应带 SUP_ 前缀：%s"), *SealId), ParsedKey.RemoveFromStart(TEXT("SUP_")));
			TestTrue(FString::Printf(TEXT("展开 ID 应带星级后缀 %s：%s"), *ExpectedSuffix, *SealId), ParsedKey.RemoveFromEnd(ExpectedSuffix));
			TestEqual(FString::Printf(TEXT("展开 ID 去除前后缀后应还原组键：%s"), *SealId), ParsedKey, Group.GroupKey);
			TestFalse(FString::Printf(TEXT("展开 ID 不得重复：%s"), *SealId), ExpandedIds.Contains(SealId));
			ExpandedIds.Add(SealId);
		}
	}
	TestEqual(TEXT("展开档数应为 55"), ExpandedIds.Num(), 55);
	TestEqual(TEXT("组键数应为 11"), Keys.Num(), 11);
	// 同组双装在正式规则中拒绝。本步只冻结组键与五档约定命名，不假设可以叠装。
	TestTrue(TEXT("精准组键应独立"), Keys.Contains(TEXT("PRECISION")));
	TestTrue(TEXT("伤之仇组键应独立"), Keys.Contains(TEXT("RETALIATE")));
	TestTrue(TEXT("精准 1 星展开 ID 应符合约定格式"), ExpandedIds.Contains(TEXT("SUP_PRECISION_S1")));
	TestTrue(TEXT("精准 5 星展开 ID 应符合约定格式"), ExpandedIds.Contains(TEXT("SUP_PRECISION_S5")));
	TestTrue(TEXT("伤之仇 5 星展开 ID 应符合约定格式"), ExpandedIds.Contains(TEXT("SUP_RETALIATE_S5")));
	TestFalse(TEXT("不得展开 0 星非法档"), ExpandedIds.Contains(TEXT("SUP_PRECISION_S0")));
	TestFalse(TEXT("不得展开 6 星非法档"), ExpandedIds.Contains(TEXT("SUP_PRECISION_S6")));
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01OfficialDeckCountsTest,
	"HeroKill.S28C01.Mapping.DeckDefinitionsAndEquipment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.08：30 种 106 张，装备 15 种 17 件，七项技能授予。
 */
bool FHeroKillS28C01OfficialDeckCountsTest::RunTest(const FString& Parameters)
{
	const TArray<FHeroKillS28C01CardExpect>& Cards = HeroKillS28C01_ExpectedCards();
	TestEqual(TEXT("牌定义应为 30"), Cards.Num(), 30);
	int32 Copies = 0;
	int32 EquipDefs = 0;
	int32 EquipCopies = 0;
	int32 Grants = 0;
	TSet<FString> Ids;
	for (const FHeroKillS28C01CardExpect& Card : Cards)
	{
		TestFalse(FString::Printf(TEXT("CardId 不得重复：%s"), *Card.CardId), Ids.Contains(Card.CardId));
		Ids.Add(Card.CardId);
		TestTrue(FString::Printf(TEXT("%s 份数应为正"), *Card.CardId), Card.Copies > 0);
		Copies += Card.Copies;
		if (Card.bEquipment)
		{
			++EquipDefs;
			EquipCopies += Card.Copies;
		}
		if (Card.bGrantsSkill)
		{
			++Grants;
			TestTrue(TEXT("授予技能的必须是装备"), Card.bEquipment);
		}
	}
	TestEqual(TEXT("实体牌总数应为 106"), Copies, 106);
	TestEqual(TEXT("装备定义应为 15"), EquipDefs, 15);
	TestEqual(TEXT("装备件数应为 17"), EquipCopies, 17);
	TestEqual(TEXT("装备授予技能应为 7"), Grants, 7);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01FixtureOnlyMomentsTest,
	"HeroKill.S28C01.Mapping.ReviveUndertakeAndGainHealAreFixtures",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.09：复活、承接、获得回血标为夹具并列出验证步，不列入正式定义。
 */
bool FHeroKillS28C01FixtureOnlyMomentsTest::RunTest(const FString& Parameters)
{
	const FHeroKillS28C01MomentExpect* Revive = nullptr;
	for (const FHeroKillS28C01MomentExpect& Item : HeroKillS28C01_ExpectedCatalog())
	{
		if (Item.Id == TEXT("L12"))
		{
			Revive = &Item;
			break;
		}
	}
	TestNotNull(TEXT("目录应包含 L12 复活"), Revive);
	if (Revive != nullptr)
	{
		TestTrue(TEXT("L12 必须标夹具"), Revive->bFixtureOnly);
		TestEqual(TEXT("L12 首验步应为 28C-09"), Revive->FirstVerifyStep, FString(TEXT("28C-09")));
		TestEqual(TEXT("L12 正式复验不得写成正式英雄步"), Revive->FormalRetestStep, FString(TEXT("28C-12")));
	}

	for (const FHeroKillS28C01HeroSkillExpect& Row : HeroKillS28C01_ExpectedHeroSkills())
	{
		TestFalse(TEXT("正式技能不得叫承接"), Row.SkillName == TEXT("承接"));
		TestFalse(TEXT("正式技能不得叫获得回血"), Row.SkillName == TEXT("获得回血"));
		TestFalse(TEXT("正式技能不得叫复活"), Row.SkillName == TEXT("复活"));
	}
	for (const FHeroKillS28C01CardExpect& Card : HeroKillS28C01_ExpectedCards())
	{
		TestFalse(TEXT("正式牌不得是承接夹具"), Card.Name.Contains(TEXT("承接")));
	}

	FString Guide;
	const FString GuidePath = FPaths::Combine(FPaths::ProjectDir(), TEXT("PlanDocs/HK-CORE-006/GUIDE.md"));
	TestTrue(TEXT("应能读取 GUIDE 以核对夹具验证步"), FFileHelper::LoadFileToString(Guide, *GuidePath));
	TestTrue(TEXT("GUIDE 应将承接标为验证夹具"), Guide.Contains(TEXT("承接")));
	TestTrue(TEXT("GUIDE 应将获牌回血标为验证夹具"), Guide.Contains(TEXT("获牌回血")));
	TestTrue(TEXT("夹具轨迹应指向后续 12 步验证"), Guide.Contains(TEXT("扩展局")));
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01OldThirtyRequirementsTest,
	"HeroKill.S28C01.Trace.OldThirtyRequirementsOwned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.10：005 原 30 行逐号查找，全部有主责步骤和再验点，无同号误认。
 */
bool FHeroKillS28C01OldThirtyRequirementsTest::RunTest(const FString& Parameters)
{
	const TArray<FHeroKillS28C01OldRequirement>& Rows = HeroKillS28C01_ExpectedOldRequirements();
	TestEqual(TEXT("旧要求应为 30 行"), Rows.Num(), 30);
	TSet<FString> Seen;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FHeroKillS28C01OldRequirement& Row = Rows[Index];
		const FString ExpectedId = FString::Printf(TEXT("28C-%02d"), Index + 1);
		TestEqual(FString::Printf(TEXT("旧行号应按序冻结：%s"), *ExpectedId), Row.OldId, ExpectedId);
		TestFalse(TEXT("旧行号不得重复"), Seen.Contains(Row.OldId));
		Seen.Add(Row.OldId);
		TestTrue(FString::Printf(TEXT("%s 应有主责步骤"), *Row.OldId), !Row.OwnerRow.IsEmpty());
		TestEqual(FString::Printf(TEXT("%s 再验点应为 12.12"), *Row.OldId), Row.RetestRow, FString(TEXT("12.12")));
		TestFalse(TEXT("旧 28C-01 不得误认成本步目录验收行 01.01"), Row.OwnerRow == TEXT("01.01"));
	}

	FString Trace;
	const FString TracePath = FPaths::Combine(FPaths::ProjectDir(), TEXT("PlanDocs/HK-CORE-006/TRACE.md"));
	TestTrue(TEXT("应能读取 TRACE 旧 30 行"), FFileHelper::LoadFileToString(Trace, *TracePath));
	TestTrue(TEXT("TRACE 应区分旧 28C-01 与新步骤"), Trace.Contains(TEXT("旧 28C-01 指一条用牌测试")));
	TestTrue(TEXT("TRACE 应保留 28C-30"), Trace.Contains(TEXT("28C-30")));

	const TArray<FString>& Baseline = HeroKillS28C01_Baseline174TestNames();
	TestEqual(TEXT("28B 基线测试名应为 174"), Baseline.Num(), 174);
	TestTrue(TEXT("必须保留 S19B 随机不变量"), Baseline.Contains(TEXT("HeroKill.S19B.Fuzz.RandomActionsInvariant")));
	return !HasAnyErrors();
}
