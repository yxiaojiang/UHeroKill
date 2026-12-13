// 版权与工程归属：HeroKill
// 职责：实现 Step 03 无头自动化回归用例 HeroKill.S03.*，全面核验花色→颜色确定性映射、
//       无色/无花色隔离匹配、1..13 点数边界与越界拒绝、无点数比较语义隔离，以及卡牌/牌表纯 C++ 静态定义构造与自检。
// 依赖：HeroKillCore（纯 C++ 模型）与 UE Core AutomationTest 框架。
// 生命周期边界：仅在 Editor / UnrealEditor-Cmd 无头测试运行期注册与执行，不进入正式客户端发布包。

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Decks/HeroKillDeckDefinition.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS03SuitColorAndMatchingTest,
	"HeroKill.S03.SuitColorAndMatching",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验四花色至颜色确定性映射、无花色→无色映射，以及无花色/无色绝不匹配任何具体花色或颜色。
 */
bool FHeroKillS03SuitColorAndMatchingTest::RunTest(const FString& Parameters)
{
	// 1. 四花色与无花色到颜色的确定性映射
	TestEqual(TEXT("红桃应映射为红色"), FHeroKillCardAttributeRules::DeriveColorFromSuit(EHeroKillCardSuit::Heart), EHeroKillCardColor::Red);
	TestEqual(TEXT("方块应映射为红色"), FHeroKillCardAttributeRules::DeriveColorFromSuit(EHeroKillCardSuit::Diamond), EHeroKillCardColor::Red);
	TestEqual(TEXT("黑桃应映射为黑色"), FHeroKillCardAttributeRules::DeriveColorFromSuit(EHeroKillCardSuit::Spade), EHeroKillCardColor::Black);
	TestEqual(TEXT("梅花应映射为黑色"), FHeroKillCardAttributeRules::DeriveColorFromSuit(EHeroKillCardSuit::Club), EHeroKillCardColor::Black);
	TestEqual(TEXT("无花色应映射为无色"), FHeroKillCardAttributeRules::DeriveColorFromSuit(EHeroKillCardSuit::None), EHeroKillCardColor::None);

	// 2. 具体花色/颜色判定
	TestTrue(TEXT("黑桃应为具体花色"), FHeroKillCardAttributeRules::IsConcreteSuit(EHeroKillCardSuit::Spade));
	TestTrue(TEXT("红桃应为具体花色"), FHeroKillCardAttributeRules::IsConcreteSuit(EHeroKillCardSuit::Heart));
	TestTrue(TEXT("梅花应为具体花色"), FHeroKillCardAttributeRules::IsConcreteSuit(EHeroKillCardSuit::Club));
	TestTrue(TEXT("方块应为具体花色"), FHeroKillCardAttributeRules::IsConcreteSuit(EHeroKillCardSuit::Diamond));
	TestFalse(TEXT("无花色不应为具体花色"), FHeroKillCardAttributeRules::IsConcreteSuit(EHeroKillCardSuit::None));

	TestTrue(TEXT("红色应为具体颜色"), FHeroKillCardAttributeRules::IsConcreteColor(EHeroKillCardColor::Red));
	TestTrue(TEXT("黑色应为具体颜色"), FHeroKillCardAttributeRules::IsConcreteColor(EHeroKillCardColor::Black));
	TestFalse(TEXT("无色不应为具体颜色"), FHeroKillCardAttributeRules::IsConcreteColor(EHeroKillCardColor::None));

	// 3. 无花色/无色匹配语义隔离
	TestTrue(TEXT("红桃应匹配红桃"), FHeroKillCardAttributeRules::MatchesConcreteSuit(EHeroKillCardSuit::Heart, EHeroKillCardSuit::Heart));
	TestFalse(TEXT("红桃不应匹配方块"), FHeroKillCardAttributeRules::MatchesConcreteSuit(EHeroKillCardSuit::Heart, EHeroKillCardSuit::Diamond));
	TestFalse(TEXT("无花色绝不匹配黑桃"), FHeroKillCardAttributeRules::MatchesConcreteSuit(EHeroKillCardSuit::None, EHeroKillCardSuit::Spade));
	TestFalse(TEXT("无花色绝不匹配红桃"), FHeroKillCardAttributeRules::MatchesConcreteSuit(EHeroKillCardSuit::None, EHeroKillCardSuit::Heart));
	TestFalse(TEXT("无花色绝不匹配梅花"), FHeroKillCardAttributeRules::MatchesConcreteSuit(EHeroKillCardSuit::None, EHeroKillCardSuit::Club));
	TestFalse(TEXT("无花色绝不匹配方块"), FHeroKillCardAttributeRules::MatchesConcreteSuit(EHeroKillCardSuit::None, EHeroKillCardSuit::Diamond));
	TestFalse(TEXT("无花色与无花色不应通过具体花色匹配"), FHeroKillCardAttributeRules::MatchesConcreteSuit(EHeroKillCardSuit::None, EHeroKillCardSuit::None));

	TestTrue(TEXT("红色应匹配红色"), FHeroKillCardAttributeRules::MatchesConcreteColor(EHeroKillCardColor::Red, EHeroKillCardColor::Red));
	TestFalse(TEXT("红色不应匹配黑色"), FHeroKillCardAttributeRules::MatchesConcreteColor(EHeroKillCardColor::Red, EHeroKillCardColor::Black));
	TestFalse(TEXT("无色绝不匹配红色"), FHeroKillCardAttributeRules::MatchesConcreteColor(EHeroKillCardColor::None, EHeroKillCardColor::Red));
	TestFalse(TEXT("无色绝不匹配黑色"), FHeroKillCardAttributeRules::MatchesConcreteColor(EHeroKillCardColor::None, EHeroKillCardColor::Black));
	TestFalse(TEXT("无色与无色不应通过具体颜色匹配"), FHeroKillCardAttributeRules::MatchesConcreteColor(EHeroKillCardColor::None, EHeroKillCardColor::None));

	// 4. 花色字符串解析（供 Step 04 数据加载层复用）
	EHeroKillCardSuit ParsedSuit = EHeroKillCardSuit::None;
	TestTrue(TEXT("应成功解析 Spade"), FHeroKillCardAttributeRules::TryParseConcreteSuit(TEXT("Spade"), ParsedSuit) && ParsedSuit == EHeroKillCardSuit::Spade);
	TestTrue(TEXT("应成功解析 Heart"), FHeroKillCardAttributeRules::TryParseConcreteSuit(TEXT("Heart"), ParsedSuit) && ParsedSuit == EHeroKillCardSuit::Heart);
	TestTrue(TEXT("应成功解析 Club"), FHeroKillCardAttributeRules::TryParseConcreteSuit(TEXT("Club"), ParsedSuit) && ParsedSuit == EHeroKillCardSuit::Club);
	TestTrue(TEXT("应成功解析 Diamond"), FHeroKillCardAttributeRules::TryParseConcreteSuit(TEXT("Diamond"), ParsedSuit) && ParsedSuit == EHeroKillCardSuit::Diamond);
	TestFalse(TEXT("应拒绝非法花色字符串 None"), FHeroKillCardAttributeRules::TryParseConcreteSuit(TEXT("None"), ParsedSuit));
	TestEqual(TEXT("解析失败后输出花色应重置为 None"), ParsedSuit, EHeroKillCardSuit::None);
	TestFalse(TEXT("应拒绝大小写不符的花色字符串 heart"), FHeroKillCardAttributeRules::TryParseConcreteSuit(TEXT("heart"), ParsedSuit));

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS03RankBoundsAndNoRankIsolationTest,
	"HeroKill.S03.RankBoundsAndNoRankIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验 1..13 合法实体点数构造、0/14/负数等越界点数拒绝，以及无点数与数字 0 和大小比较的严格语义隔离。
 */
bool FHeroKillS03RankBoundsAndNoRankIsolationTest::RunTest(const FString& Parameters)
{
	// 1. 1..13 全边界合法构造
	for (int32 RankNum = FHeroKillCardRank::MinPhysicalRank; RankNum <= FHeroKillCardRank::MaxPhysicalRank; ++RankNum)
	{
		FHeroKillCardRank Rank;
		TestTrue(FString::Printf(TEXT("实体点数 %d 应合法构造"), RankNum), FHeroKillCardRank::TryCreatePhysical(RankNum, Rank));
		TestTrue(FString::Printf(TEXT("实体点数 %d 的 HasRank 应为 true"), RankNum), Rank.HasRank());
		TestFalse(FString::Printf(TEXT("实体点数 %d 的 IsNoRank 应为 false"), RankNum), Rank.IsNoRank());

		int32 OutValue = -999;
		TestTrue(FString::Printf(TEXT("实体点数 %d 应成功读取数值"), RankNum), Rank.TryGetValue(OutValue));
		TestEqual(FString::Printf(TEXT("实体点数 %d 读取值应一致"), RankNum), OutValue, RankNum);
		TestTrue(FString::Printf(TEXT("实体点数 %d EqualsPhysicalRank 应命中自身"), RankNum), Rank.EqualsPhysicalRank(RankNum));
	}

	// 2. 越界点数拒绝（0、负数、14、极大值）
	const TArray<int32> InvalidRanks = { 0, -1, -13, 14, 15, 999, TNumericLimits<int32>::Min(), TNumericLimits<int32>::Max() };
	for (const int32 BadRank : InvalidRanks)
	{
		FHeroKillCardRank Rank;
		// 先初始化为合法点数 7，确认构造失败后会安全重置为 NoRank
		TestTrue(TEXT("前置构造合法点数 7"), FHeroKillCardRank::TryCreatePhysical(7, Rank));
		TestFalse(FString::Printf(TEXT("越界点数 %d 必须被拒绝"), BadRank), FHeroKillCardRank::TryCreatePhysical(BadRank, Rank));
		TestTrue(FString::Printf(TEXT("越界点数 %d 拒绝后输出应重置为无点数"), BadRank), Rank.IsNoRank());
	}

	// 3. 无点数语义隔离（无点数 != 0，且不参与大小比较）
	const FHeroKillCardRank NoRankA = FHeroKillCardRank::NoRank();
	const FHeroKillCardRank NoRankB;
	FHeroKillCardRank Rank1;
	FHeroKillCardRank Rank7;
	FHeroKillCardRank Rank13;
	TestTrue(TEXT("构造最小实体点数 1"), FHeroKillCardRank::TryCreatePhysical(1, Rank1));
	TestTrue(TEXT("构造中间实体点数 7"), FHeroKillCardRank::TryCreatePhysical(7, Rank7));
	TestTrue(TEXT("构造最大实体点数 13"), FHeroKillCardRank::TryCreatePhysical(13, Rank13));

	int32 SentinelValue = 42;
	TestTrue(TEXT("NoRank 工厂应返回无点数"), NoRankA.IsNoRank());
	TestFalse(TEXT("无点数 TryGetValue 应返回 false"), NoRankA.TryGetValue(SentinelValue));
	TestEqual(TEXT("无点数 TryGetValue 失败时不得篡改输出变量"), SentinelValue, 42);
	TestFalse(TEXT("无点数绝不等于数字 0"), NoRankA.EqualsPhysicalRank(0));
	TestFalse(TEXT("无点数绝不等于实体点数 1"), NoRankA.EqualsPhysicalRank(1));

	TestEqual(TEXT("无点数与实体点数比较应为 Incomparable"), FHeroKillCardRank::Compare(NoRankA, Rank1), EHeroKillRankCompareResult::Incomparable);
	TestEqual(TEXT("实体点数与无点数比较应为 Incomparable"), FHeroKillCardRank::Compare(Rank13, NoRankA), EHeroKillRankCompareResult::Incomparable);
	TestEqual(TEXT("无点数与无点数比较应为 Incomparable"), FHeroKillCardRank::Compare(NoRankA, NoRankB), EHeroKillRankCompareResult::Incomparable);

	TestFalse(TEXT("无点数 < 1 必须为 false"), FHeroKillCardRank::IsLess(NoRankA, Rank1));
	TestFalse(TEXT("无点数 <= 1 必须为 false"), FHeroKillCardRank::IsLessOrEqual(NoRankA, Rank1));
	TestFalse(TEXT("无点数 > 1 必须为 false"), FHeroKillCardRank::IsGreater(NoRankA, Rank1));
	TestFalse(TEXT("无点数 >= 1 必须为 false"), FHeroKillCardRank::IsGreaterOrEqual(NoRankA, Rank1));
	TestFalse(TEXT("1 > 无点数 必须为 false"), FHeroKillCardRank::IsGreater(Rank1, NoRankA));
	TestFalse(TEXT("无点数与无点数不得视为数值相等"), FHeroKillCardRank::HasEqualNumericRank(NoRankA, NoRankB));
	TestTrue(TEXT("两个无点数结构状态应一致"), FHeroKillCardRank::HasSameState(NoRankA, NoRankB));
	TestFalse(TEXT("无点数与实体点数结构状态不同"), FHeroKillCardRank::HasSameState(NoRankA, Rank1));

	// 4. 实体点数正常大小比较
	TestEqual(TEXT("1 与 13 比较应为 Less"), FHeroKillCardRank::Compare(Rank1, Rank13), EHeroKillRankCompareResult::Less);
	TestEqual(TEXT("13 与 1 比较应为 Greater"), FHeroKillCardRank::Compare(Rank13, Rank1), EHeroKillRankCompareResult::Greater);
	TestEqual(TEXT("7 与 7 比较应为 Equal"), FHeroKillCardRank::Compare(Rank7, Rank7), EHeroKillRankCompareResult::Equal);
	TestTrue(TEXT("1 < 7 应为 true"), FHeroKillCardRank::IsLess(Rank1, Rank7));
	TestTrue(TEXT("7 <= 7 应为 true"), FHeroKillCardRank::IsLessOrEqual(Rank7, Rank7));
	TestTrue(TEXT("13 > 7 应为 true"), FHeroKillCardRank::IsGreater(Rank13, Rank7));
	TestTrue(TEXT("7 >= 7 应为 true"), FHeroKillCardRank::IsGreaterOrEqual(Rank7, Rank7));
	TestTrue(TEXT("7 与 7 数值相等应为 true"), FHeroKillCardRank::HasEqualNumericRank(Rank7, Rank7));

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS03CardAndDeckStaticDefinitionsTest,
	"HeroKill.S03.CardAndDeckStaticDefinitions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验纯 C++ 卡牌静态定义（含效果引用与强类型参数）及牌表静态定义的完整构造与非法字段拦截。
 */
bool FHeroKillS03CardAndDeckStaticDefinitionsTest::RunTest(const FString& Parameters)
{
	// 1. 卡牌主类型枚举解析
	EHeroKillCardCategory ParsedCategory = EHeroKillCardCategory::Basic;
	TestTrue(TEXT("应成功解析 Basic"), FHeroKillCardDefinition::TryParseCategory(TEXT("Basic"), ParsedCategory) && ParsedCategory == EHeroKillCardCategory::Basic);
	TestTrue(TEXT("应成功解析 Trick"), FHeroKillCardDefinition::TryParseCategory(TEXT("Trick"), ParsedCategory) && ParsedCategory == EHeroKillCardCategory::Trick);
	TestTrue(TEXT("应成功解析 Equipment"), FHeroKillCardDefinition::TryParseCategory(TEXT("Equipment"), ParsedCategory) && ParsedCategory == EHeroKillCardCategory::Equipment);
	TestFalse(TEXT("应拒绝未知主类型"), FHeroKillCardDefinition::TryParseCategory(TEXT("Spell"), ParsedCategory));

	// 2. 构造完整的带效果引用与参数卡牌静态定义
	FHeroKillCardDefinition StrikeCard;
	StrikeCard.CardId = TEXT("CARD_DEMO_STRIKE");
	StrikeCard.Name = TEXT("演武杀");
	StrikeCard.Category = EHeroKillCardCategory::Basic;
	StrikeCard.SubCategory = TEXT("Attack");
	StrikeCard.Timing = TEXT("PlayPhase");
	StrikeCard.MinTargets = 1;
	StrikeCard.MaxTargets = 1;
	StrikeCard.BaseDistance = 1;
	StrikeCard.LimitPerTurn = 1;
	StrikeCard.ResponseCardIds = { TEXT("CARD_DEMO_DODGE") };
	StrikeCard.GrantedSkillId = TEXT("");
	StrikeCard.bEnabled = true;

	FHeroKillEffectSpec DamageEffect;
	DamageEffect.HandlerId = TEXT("EFF_DEAL_DAMAGE");
	DamageEffect.Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(1));
	DamageEffect.Params.Add(TEXT("Element"), FHeroKillEffectParamValue::MakeString(TEXT("Normal")));
	DamageEffect.Params.Add(TEXT("CanBeDodged"), FHeroKillEffectParamValue::MakeBool(true));
	StrikeCard.Effects.Add(DamageEffect);

	FString ValidationError;
	TestTrue(TEXT("合法卡牌静态定义应通过自检"), StrikeCard.Validate(ValidationError));

	// 验证强类型参数读取与跨类型隔离
	int32 DamageVal = 0;
	FString ElementVal;
	bool bCanBeDodged = false;
	FString WrongTypeStr;
	TestTrue(TEXT("整数参数 Damage 应准确读回 1"), StrikeCard.Effects[0].Params[TEXT("Damage")].TryGetInt(DamageVal) && DamageVal == 1);
	TestFalse(TEXT("整数参数不得按字符串读出"), StrikeCard.Effects[0].Params[TEXT("Damage")].TryGetString(WrongTypeStr));
	TestTrue(TEXT("字符串参数 Element 应准确读回 Normal"), StrikeCard.Effects[0].Params[TEXT("Element")].TryGetString(ElementVal) && ElementVal == TEXT("Normal"));
	TestTrue(TEXT("布尔参数 CanBeDodged 应准确读回 true"), StrikeCard.Effects[0].Params[TEXT("CanBeDodged")].TryGetBool(bCanBeDodged) && bCanBeDodged);

	// 3. 卡牌非法字段拦截
	FHeroKillCardDefinition BadCard = StrikeCard;
	BadCard.MaxTargets = 0;
	TestFalse(TEXT("MaxTargets < MinTargets 时卡牌自检必须失败"), BadCard.Validate(ValidationError));

	BadCard = StrikeCard;
	BadCard.Effects.Empty();
	TestFalse(TEXT("Effects 为空时卡牌自检必须失败"), BadCard.Validate(ValidationError));

	BadCard = StrikeCard;
	BadCard.Effects[0].Params.Add(TEXT("Uninitialized"), FHeroKillEffectParamValue());
	TestFalse(TEXT("包含未初始化 None 类型参数时卡牌自检必须失败"), BadCard.Validate(ValidationError));

	// 4. 构造完整的牌表静态定义并核对展开总数
	FHeroKillCardRank Rank7;
	FHeroKillCardRank Rank2;
	TestTrue(TEXT("构造点数 7"), FHeroKillCardRank::TryCreatePhysical(7, Rank7));
	TestTrue(TEXT("构造点数 2"), FHeroKillCardRank::TryCreatePhysical(2, Rank2));

	FHeroKillDeckDefinition DemoDeck;
	DemoDeck.DeckId = TEXT("DECK_DEMO_V1");
	DemoDeck.Name = TEXT("演武最小基准牌表");
	DemoDeck.Version = TEXT("0.1.0-demo");
	DemoDeck.bShuffle = true;
	DemoDeck.bAllowDiscardRecycle = true;
	DemoDeck.ExpectedTotalCount = 6;
	DemoDeck.Entries = {
		{ TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, Rank7, 4 },
		{ TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, Rank2, 2 }
	};

	int32 ComputedTotal = 0;
	TestTrue(TEXT("合法牌表应通过自检"), DemoDeck.Validate(ValidationError));
	TestTrue(TEXT("合法牌表份数汇总应成功"), DemoDeck.TryComputeTotalCardCount(ComputedTotal));
	TestEqual(TEXT("合法牌表展开总牌数应为 6"), ComputedTotal, 6);

	// 5. 牌表非法明细拦截（无花色、无点数、份数 <= 0、预期总数不符）
	FHeroKillDeckDefinition BadDeck = DemoDeck;
	BadDeck.Entries[0].Suit = EHeroKillCardSuit::None;
	TestFalse(TEXT("实体牌表包含无花色明细时必须失败"), BadDeck.Validate(ValidationError));

	BadDeck = DemoDeck;
	BadDeck.Entries[0].Rank = FHeroKillCardRank::NoRank();
	TestFalse(TEXT("实体牌表包含无点数明细时必须失败"), BadDeck.Validate(ValidationError));

	BadDeck = DemoDeck;
	BadDeck.Entries[1].Count = 0;
	TestFalse(TEXT("牌表明细份数为 0 时必须失败"), BadDeck.Validate(ValidationError));

	BadDeck = DemoDeck;
	BadDeck.ExpectedTotalCount = 10;
	TestFalse(TEXT("预期总牌数与实际展开份数不符时必须失败"), BadDeck.Validate(ValidationError));

	return !HasAnyErrors();
}
