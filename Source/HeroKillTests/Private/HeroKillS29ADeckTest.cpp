// 版权与工程归属：HeroKill
// 职责：核对正式牌库、实体与装备授予，保留旧牌表和演示加载断言。
// 依赖：HeroKillData、HeroKillCore 与 UE AutomationTest。
// 生命周期边界：仅在 Editor 无头测试期编译，不进入正式发布包。

#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "StaticData/HeroKillGameDataStore.h"

#include "Decks/HeroKillCardZoneManager.h"
#include "StaticData/HeroKillGameDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS29ADeck
{
	/** 加载正式 106 张牌库与正式装备技能批次（增量关闭英雄与主辅印加载）。 */
	FHeroKillDataBatchRequest OfficialRequest()
	{
		FHeroKillDataBatchRequest Req;
		Req.RulesRelativePath = TEXT("Rules/official_rules.json");
		Req.CardsRelativePath = TEXT("Cards/official_cards.json");
		Req.DecksRelativePath = TEXT("Decks/official_deck.json");
		Req.SkillsRelativePath = TEXT("Skills/official_skills.json");

		Req.bLoadHeroes = false;
		Req.bLoadMainSeals = false;
		Req.bLoadSupportSeals = false;
		return Req;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29OfficialDeckTest,
	"HeroKill.S29.OfficialDeck.CountAndSuitDistribution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29OfficialDeckTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29ADeck;

	const FHeroKillDataLoadResult Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
		FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), OfficialRequest());
	TestTrue(TEXT("正式 106 张牌库整批原子加载应成功"), Loaded.bSuccess && Loaded.Snapshot.IsValid());
	if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid())
	{
		for (const FHeroKillDataDiagnostic& D : Loaded.Diagnostics)
		{
			AddError(FString::Printf(TEXT("%s [%s.%s]: %s"), *D.FilePath, *D.EntryId, *D.FieldName, *D.Reason));
		}
		return false;
	}

	const FHeroKillGameDataSnapshot& Snap = *Loaded.Snapshot;
	TestEqual(TEXT("DataScope 为 OFFICIAL"), Snap.DataScope, FString(TEXT("OFFICIAL")));
	TestEqual(TEXT("正式牌种数应为 30"), Snap.CardsById.Num(), 30);
	TestEqual(TEXT("正式装备技能数应为 7"), Snap.SkillsById.Num(), 7);

	const FHeroKillDeckDistributionSummary* Summary = Snap.DeckSummariesById.Find(TEXT("DECK_OFFICIAL_106_V1"));
	TestNotNull(TEXT("应存在 DECK_OFFICIAL_106_V1 摘要"), Summary);
	if (Summary == nullptr) { return false; }

	TestEqual(TEXT("展开总牌数应精确为 106"), Summary->TotalExpandedCards, 106);
	TestEqual(TEXT("黑桃 26 张"), Summary->SuitCounts.FindRef(EHeroKillCardSuit::Spade), 26);
	TestEqual(TEXT("梅花 26 张"), Summary->SuitCounts.FindRef(EHeroKillCardSuit::Club), 26);
	TestEqual(TEXT("红桃 27 张"), Summary->SuitCounts.FindRef(EHeroKillCardSuit::Heart), 27);
	TestEqual(TEXT("方块 27 张"), Summary->SuitCounts.FindRef(EHeroKillCardSuit::Diamond), 27);

	// 核对三大类与逐牌份数。
	const FHeroKillDeckDefinition& Deck = Snap.DecksById.FindChecked(TEXT("DECK_OFFICIAL_106_V1"));
	TMap<FString, int32> CardCounts;
	int32 BasicTotal = 0, TrickTotal = 0, EquipTotal = 0;
	for (const FHeroKillDeckEntry& E : Deck.Entries)
	{
		CardCounts.FindOrAdd(E.CardId) += E.Count;
		const FHeroKillCardDefinition& Def = Snap.CardsById.FindChecked(E.CardId);
		if (Def.Category == EHeroKillCardCategory::Basic) { BasicTotal += E.Count; }
		else if (Def.Category == EHeroKillCardCategory::Trick) { TrickTotal += E.Count; }
		else if (Def.Category == EHeroKillCardCategory::Equipment) { EquipTotal += E.Count; }
	}
	TestEqual(TEXT("基本牌 53 张"), BasicTotal, 53);
	TestEqual(TEXT("锦囊牌 36 张"), TrickTotal, 36);
	TestEqual(TEXT("装备牌 17 张"), EquipTotal, 17);
	TestEqual(TEXT("杀 30"), CardCounts.FindRef(TEXT("CARD_STRIKE")), 30);
	TestEqual(TEXT("闪 15"), CardCounts.FindRef(TEXT("CARD_DODGE")), 15);
	TestEqual(TEXT("药 8"), CardCounts.FindRef(TEXT("CARD_PEACH")), 8);
	TestEqual(TEXT("釜底 6"), CardCounts.FindRef(TEXT("CARD_DISMANTLE")), 6);
	TestEqual(TEXT("探囊 5"), CardCounts.FindRef(TEXT("CARD_SNATCH")), 5);
	TestEqual(TEXT("无中 4"), CardCounts.FindRef(TEXT("CARD_EX_NIHILO")), 4);
	TestEqual(TEXT("无懈 4"), CardCounts.FindRef(TEXT("CARD_NULLIFY")), 4);
	TestEqual(TEXT("决斗 3"), CardCounts.FindRef(TEXT("CARD_DUEL")), 3);
	TestEqual(TEXT("画地 3"), CardCounts.FindRef(TEXT("CARD_IMPRISON")), 3);
	TestEqual(TEXT("烽火 3"), CardCounts.FindRef(TEXT("CARD_BEACON_FIRE")), 3);
	TestEqual(TEXT("借刀 2"), CardCounts.FindRef(TEXT("CARD_BORROW_KNIFE")), 2);
	TestEqual(TEXT("五谷 2"), CardCounts.FindRef(TEXT("CARD_HARVEST")), 2);
	TestEqual(TEXT("手捧雷 2"), CardCounts.FindRef(TEXT("CARD_LIGHTNING")), 2);
	TestEqual(TEXT("万箭 1"), CardCounts.FindRef(TEXT("CARD_ARROW_BARRAGE")), 1);
	TestEqual(TEXT("休养 1"), CardCounts.FindRef(TEXT("CARD_RECUPERATE")), 1);
	TestEqual(TEXT("虎符 2"), CardCounts.FindRef(TEXT("CARD_EQUIP_TIGER_TALLY")), 2);
	TestEqual(TEXT("玉如意 2"), CardCounts.FindRef(TEXT("CARD_EQUIP_JADE_RUYI")), 2);

	// 核对 demo_* 夹具零退化。
	const FString RootDir = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData"));
	const FHeroKillDataLoadResult DemoLoaded = FHeroKillGameDataLoader::LoadAndValidateBatch(RootDir, FHeroKillDataBatchRequest());
	TestTrue(TEXT("demo_* 默认批次保持零退化"), DemoLoaded.bSuccess && DemoLoaded.Snapshot.IsValid());
	if (!DemoLoaded.Snapshot.IsValid()) { return false; }
	TestEqual(TEXT("演示独立分域"), DemoLoaded.Snapshot->DataScope, FString(TEXT("DEMO")));
	for (const auto& Pair : DemoLoaded.Snapshot->CardsById)
	{
		TestFalse(TEXT("演示牌不计入正式牌种"), Snap.CardsById.Contains(Pair.Key));
	}
	TestTrue(TEXT("四表不含英雄和主辅印"), Snap.HeroesById.IsEmpty()
		&& Snap.MainSealsById.IsEmpty() && Snap.SupportSealsById.IsEmpty());
	return true;
}


namespace HeroKillS29ADeck
{
	// 以 B438 的独立份数表检查实体分布，正例与同总量换牌共用这一判定。
	TArray<FString> DistributionErrors(const FHeroKillGameDataSnapshot& Snap, const FHeroKillCardZoneManager& Zones)
	{
		const TMap<FString, int32> Expected = {
			{TEXT("CARD_STRIKE"), 30}, {TEXT("CARD_DODGE"), 15}, {TEXT("CARD_PEACH"), 8},
			{TEXT("CARD_DISMANTLE"), 6}, {TEXT("CARD_SNATCH"), 5}, {TEXT("CARD_EX_NIHILO"), 4},
			{TEXT("CARD_NULLIFY"), 4}, {TEXT("CARD_DUEL"), 3}, {TEXT("CARD_IMPRISON"), 3},
			{TEXT("CARD_BEACON_FIRE"), 3}, {TEXT("CARD_BORROW_KNIFE"), 2}, {TEXT("CARD_HARVEST"), 2},
			{TEXT("CARD_LIGHTNING"), 2}, {TEXT("CARD_ARROW_BARRAGE"), 1}, {TEXT("CARD_RECUPERATE"), 1},
			{TEXT("CARD_EQUIP_TIGER_TALLY"), 2}, {TEXT("CARD_EQUIP_JADE_RUYI"), 2},
			{TEXT("CARD_EQUIP_YUCHANG_SWORD"), 1}, {TEXT("CARD_EQUIP_DRAGON_BLADE"), 1},
			{TEXT("CARD_EQUIP_PANLONG_STAFF"), 1}, {TEXT("CARD_EQUIP_BOLANG_HAMMER"), 1},
			{TEXT("CARD_EQUIP_WOLF_MACE"), 1}, {TEXT("CARD_EQUIP_OVERLORD_BOW"), 1},
			{TEXT("CARD_EQUIP_REED_SPEAR"), 1}, {TEXT("CARD_EQUIP_HORSE_CHITU"), 1},
			{TEXT("CARD_EQUIP_HORSE_HANXUE"), 1}, {TEXT("CARD_EQUIP_HORSE_WUZHUI"), 1},
			{TEXT("CARD_EQUIP_HORSE_DILU"), 1}, {TEXT("CARD_EQUIP_HORSE_JUEYING"), 1},
			{TEXT("CARD_EQUIP_HORSE_ZHAOHUANG"), 1}
		};
		TArray<FString> Errors;
		TMap<FString, int32> Counts;
		for (const auto& Pair : Zones.GetAllEntityCards())
		{
			++Counts.FindOrAdd(Pair.Value.CardId);
		}
		for (const auto& Pair : Expected)
		{
			if (!Snap.CardsById.Contains(Pair.Key) || Counts.FindRef(Pair.Key) != Pair.Value)
			{
				Errors.Add(Pair.Key);
			}
		}
		if (Counts.Num() != Expected.Num() || Snap.CardsById.Num() != Expected.Num())
		{
			Errors.Add(TEXT("牌种数"));
		}
		return Errors;
	}

	// 固定七对取自 GUIDE，独立于牌表与技能表。
	TArray<FString> GrantErrors(const FHeroKillGameDataSnapshot& Snap)
	{
		const TCHAR* Suffixes[] = {
			TEXT("YUCHANG_SWORD"), TEXT("DRAGON_BLADE"), TEXT("PANLONG_STAFF"),
			TEXT("BOLANG_HAMMER"), TEXT("OVERLORD_BOW"), TEXT("REED_SPEAR"), TEXT("JADE_RUYI")
		};
		TMap<FString, FString> Expected;
		TArray<FString> Errors;
		for (const TCHAR* Suffix : Suffixes)
		{
			const FString CardId = FString(TEXT("CARD_EQUIP_")) + Suffix;
			const FString SkillId = FString(TEXT("SKILL_EQUIP_")) + Suffix;
			Expected.Add(CardId, SkillId);
			const auto* Skill = Snap.SkillsById.Find(SkillId);
			if (!Skill || !Skill->bEnabled || Skill->SourceCategory != EHeroKillSkillDefSource::Equipment)
			{
				Errors.Add(SkillId);
			}
		}
		for (const auto& Pair : Snap.CardsById)
		{
			if (Pair.Value.GrantedSkillId != Expected.FindRef(Pair.Key))
			{
				Errors.Add(Pair.Key);
			}
		}
		if (Snap.SkillsById.Num() != Expected.Num())
		{
			Errors.Add(TEXT("技能总数"));
		}
		return Errors;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29AEntitiesTest,
	"HeroKill.S29A.OfficialDeck.Entities",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29AEntitiesTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29ADeck;
	const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
		FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), OfficialRequest());
	if (!TestTrue(TEXT("正式四表装载"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) { return false; }
	const auto& Snap = *Loaded.Snapshot;
	const auto* Deck = Snap.DecksById.Find(TEXT("DECK_OFFICIAL_106_V1"));
	if (!TestNotNull(TEXT("正式牌堆"), Deck)) { return false; }

	FHeroKillCardZoneManager Zones;
	FString Error;
	if (!TestTrue(TEXT("按份数展开"), Zones.InitializeFromDeck(*Deck, 2, Error))) { return false; }
	TestEqual(TEXT("独立实体"), Zones.GetTotalEntityCardCount(), 106);
	TestTrue(TEXT("七区守恒"), Zones.VerifyConservation(Error));
	for (const FString& Id : DistributionErrors(Snap, Zones)) { AddError(TEXT("份数偏差 ") + Id); }
	for (const FString& Id : GrantErrors(Snap)) { AddError(TEXT("授予偏差 ") + Id); }

	TMap<EHeroKillCardCategory, int32> Categories;
	TMap<EHeroKillCardSuit, int32> Suits;
	TMap<EHeroKillCardSuit, TMap<int32, int32>> Faces;
	TSet<FString> Equipment;
	TMap<FString, int32> Mechanisms;
	int32 EntityId = 0;
	int32 FirstCopy = 0;
	for (const auto& Entry : Deck->Entries)
	{
		if (Entry.Count > 1 && !FirstCopy) { FirstCopy = EntityId + 1; }
		for (int32 Copy = 0; Copy < Entry.Count; ++Copy)
		{
			const auto* Card = Zones.FindEntityCard(++EntityId);
			if (!TestNotNull(TEXT("连续实体号"), Card)) { return false; }
			TestEqual(TEXT("实体定义"), Card->CardId, Entry.CardId);
			TestTrue(TEXT("实体花色"), Card->Suit == Entry.Suit);
			int32 Rank = 0;
			int32 ExpectedRank = 0;
			TestTrue(TEXT("实体点数"), Card->Rank.TryGetValue(Rank) && Entry.Rank.TryGetValue(ExpectedRank)
				&& Rank == ExpectedRank && Rank >= 1 && Rank <= 13);
			++Suits.FindOrAdd(Card->Suit);
			++Faces.FindOrAdd(Card->Suit).FindOrAdd(Rank);
			const auto* Def = Snap.CardsById.Find(Card->CardId);
			if (!TestNotNull(TEXT("实体引用"), Def)) { return false; }
			++Categories.FindOrAdd(Def->Category);
			if (Def->Category == EHeroKillCardCategory::Equipment)
			{
				Equipment.Add(Card->CardId);
				const bool bMount = Card->CardId.StartsWith(TEXT("CARD_EQUIP_HORSE_"));
				++Mechanisms.FindOrAdd(bMount ? Def->SubCategory : Card->CardId);
			}
		}
	}
	TestEqual(TEXT("基本"), Categories.FindRef(EHeroKillCardCategory::Basic), 53);
	TestEqual(TEXT("锦囊"), Categories.FindRef(EHeroKillCardCategory::Trick), 36);
	TestEqual(TEXT("装备"), Categories.FindRef(EHeroKillCardCategory::Equipment), 17);
	TestEqual(TEXT("黑桃"), Suits.FindRef(EHeroKillCardSuit::Spade), 26);
	TestEqual(TEXT("梅花"), Suits.FindRef(EHeroKillCardSuit::Club), 26);
	TestEqual(TEXT("红桃"), Suits.FindRef(EHeroKillCardSuit::Heart), 27);
	TestEqual(TEXT("方块"), Suits.FindRef(EHeroKillCardSuit::Diamond), 27);
	// B439 暂用表的四处差异留给手游逐张核对。
	TestEqual(TEXT("黑桃二"), Faces.FindOrAdd(EHeroKillCardSuit::Spade).FindRef(2), 2);
	TestEqual(TEXT("梅花二"), Faces.FindOrAdd(EHeroKillCardSuit::Club).FindRef(2), 2);
	TestEqual(TEXT("红桃 Q"), Faces.FindOrAdd(EHeroKillCardSuit::Heart).FindRef(12), 3);
	TestEqual(TEXT("方块 Q"), Faces.FindOrAdd(EHeroKillCardSuit::Diamond).FindRef(12), 3);
	TestEqual(TEXT("装备 ID"), Equipment.Num(), 15);
	TestEqual(TEXT("装备机制"), Mechanisms.Num(), 11);
	TestEqual(TEXT("进攻马"), Mechanisms.FindRef(TEXT("OffensiveMount")), 3);
	TestEqual(TEXT("防御马"), Mechanisms.FindRef(TEXT("DefensiveMount")), 3);

	FHeroKillDeckDefinition Changed = *Deck;
	auto* Trick = Changed.Entries.FindByPredicate([](const FHeroKillDeckEntry& Entry)
	{
		return Entry.CardId == TEXT("CARD_DISMANTLE") && Entry.Count == 1;
	});
	if (!TestNotNull(TEXT("釜底单份"), Trick)) { return false; }
	Trick->CardId = TEXT("CARD_SNATCH");
	FHeroKillCardZoneManager Swapped;
	if (!TestTrue(TEXT("同总量换一份"), Swapped.InitializeFromDeck(Changed, 2, Error))) { return false; }
	TestEqual(TEXT("总数仍为 106"), Swapped.GetTotalEntityCardCount(), 106);
	const auto Differences = DistributionErrors(Snap, Swapped);
	TestTrue(TEXT("仅两项锦囊份数失配"), Differences.Num() == 2
		&& Differences.Contains(TEXT("CARD_DISMANTLE")) && Differences.Contains(TEXT("CARD_SNATCH")));

	if (!TestTrue(TEXT("有同牌面副本"), FirstCopy > 0)) { return false; }
	FHeroKillCardMoveBatchRequest Move;
	Move.ReasonTag = TEXT("Deal");
	auto& Item = Move.Items.AddDefaulted_GetRef();
	Item.EntityCardId = FirstCopy;
	Item.FromLocation = FHeroKillCardLocation::MakeDrawPile();
	Item.ToLocation = FHeroKillCardLocation::MakeHand(0);
	TestTrue(TEXT("第一张独立移入"), Zones.MoveCards(Move).bSuccess);
	TestTrue(TEXT("同面第二张仍在堆中"), Zones.GetDrawPile().Contains(FirstCopy + 1));
	const auto Before = Zones.GetDrawPile();
	TestFalse(TEXT("旧来源拒绝"), Zones.MoveCards(Move).bSuccess);
	TestTrue(TEXT("拒绝后牌区与序号不变"), Zones.GetDrawPile() == Before && Zones.GetLastMoveSeq() == 1
		&& Zones.GetHandCards(0) == TArray<int32>{FirstCopy} && Zones.GetHandCards(1).IsEmpty());
	Item.EntityCardId = FirstCopy + 1;
	Item.ToLocation = FHeroKillCardLocation::MakeHand(1);
	TestTrue(TEXT("第二张独立移入"), Zones.MoveCards(Move).bSuccess);
	TestTrue(TEXT("两席各持一张且守恒"), Zones.GetHandCards(0) == TArray<int32>{FirstCopy}
		&& Zones.GetHandCards(1) == TArray<int32>{FirstCopy + 1} && Zones.VerifyConservation(Error));
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29ABatchTest,
	"HeroKill.S29A.OfficialDeck.AtomicReload",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29ABatchTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29ADeck;
	const FString Root = FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir();
	const FString Temp = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("S29A"), FGuid::NewGuid().ToString());
	const auto Request = OfficialRequest();
	const FString Files[] = {Request.RulesRelativePath, Request.CardsRelativePath,
		Request.DecksRelativePath, Request.SkillsRelativePath};
	TMap<FString, FString> Originals;
	IFileManager& Manager = IFileManager::Get();
	for (const FString& File : Files)
	{
		const FString Path = FPaths::Combine(Temp, File);
		if (!TestTrue(File, FFileHelper::LoadFileToString(Originals.Add(File), *FPaths::Combine(Root, File))
			&& Manager.MakeDirectory(*FPaths::GetPath(Path), true)
			&& FFileHelper::SaveStringToFile(Originals[File], *Path))) { return false; }
	}

	FHeroKillGameDataStore Store;
	const auto Initial = Store.ReloadBatch(Temp, Request);
	if (!TestTrue(TEXT("仅四表可独立发布"), Initial.bSuccess && Initial.Snapshot.IsValid())) { return false; }
	const auto Old = Initial.Snapshot;
	const auto Reject = [&](const FString& File, const TCHAR* Field, const TCHAR* Entry, const FString& DiagnosticFile)
	{
		const auto Result = Store.ReloadBatch(Temp, Request);
		TestTrue(File + TEXT(" 拒载且无部分结果"), !Result.bSuccess && !Result.Snapshot.IsValid());
		TestTrue(FString::Printf(TEXT("%s [%s.%s] 定位诊断"), *File, Entry, Field), Result.Diagnostics.ContainsByPredicate(
			[&](const FHeroKillDataDiagnostic& D)
			{
				return D.FilePath == DiagnosticFile && D.FieldName == Field && D.EntryId == Entry;
			}));
		TestTrue(TEXT("保留旧快照及完整引用"), Store.GetActiveSnapshot() == Old
			&& Old->CardsById.Num() == 30 && Old->SkillsById.Num() == 7
			&& Old->DeckSummariesById.FindChecked(TEXT("DECK_OFFICIAL_106_V1")).TotalExpandedCards == 106
			&& GrantErrors(*Old).IsEmpty());
		TestTrue(TEXT("恢复隔离副本"), FFileHelper::SaveStringToFile(Originals[File], *FPaths::Combine(Temp, File)));
	};
	for (const FString& File : Files)
	{
		if (!TestTrue(TEXT("单独缺表"), Manager.Delete(*FPaths::Combine(Temp, File), true))) { return false; }
		Reject(File, TEXT("<file>"), TEXT("<root>"), File);
	}
	const FString& Cards = Request.CardsRelativePath;
	const FString& Decks = Request.DecksRelativePath;
	const FString& Skills = Request.SkillsRelativePath;
	const TCHAR* FirstEntry = TEXT("DECK_OFFICIAL_106_V1.entries[0]");
	const auto Mutate = [&](const FString& File, const TCHAR* From, const TCHAR* To,
		const TCHAR* Field, const TCHAR* Entry, const FString* DiagnosticFile = nullptr)
	{
		FString Changed = Originals[File];
		if (!TestTrue(TEXT("命中原字段"), Changed.ReplaceInline(From, To, ESearchCase::CaseSensitive) > 0
			&& FFileHelper::SaveStringToFile(Changed, *FPaths::Combine(Temp, File)))) { return; }
		Reject(File, Field, Entry, DiagnosticFile ? *DiagnosticFile : File);
	};
	Mutate(Cards, TEXT("\"cardId\": \"CARD_DODGE\""), TEXT("\"cardId\": \"CARD_STRIKE\""),
		TEXT("cardId"), TEXT("CARD_STRIKE"));
	Mutate(Skills, TEXT("SKILL_EQUIP_JADE_RUYI"), TEXT("SKILL_EQUIP_YUCHANG_SWORD"),
		TEXT("skillId"), TEXT("SKILL_EQUIP_YUCHANG_SWORD"));
	Mutate(Cards, TEXT("SKILL_EQUIP_YUCHANG_SWORD"), TEXT("SKILL_UNKNOWN"),
		TEXT("grantedSkillId"), TEXT("CARD_EQUIP_YUCHANG_SWORD"));
	Mutate(Decks, TEXT("CARD_STRIKE"), TEXT("CARD_UNKNOWN"), TEXT("cardId"), FirstEntry);
	Mutate(Skills, TEXT("EFF_AURA_IGNORE_ARMOR"), TEXT("EFF_UNKNOWN"),
		TEXT("handlerId"), TEXT("SKILL_EQUIP_YUCHANG_SWORD"));
	Mutate(Skills, TEXT("\"Equipment\""), TEXT("\"Innate\""), TEXT("grantedSkillId"), TEXT("CARD_EQUIP_YUCHANG_SWORD"), &Cards);
	Mutate(Skills, TEXT("\"enabled\": true"), TEXT("\"enabled\": false"),
		TEXT("grantedSkillId"), TEXT("CARD_EQUIP_YUCHANG_SWORD"), &Cards);
	Mutate(Skills, TEXT("\"OFFICIAL\""), TEXT("\"DEMO\""), TEXT("dataScope"), TEXT("<root>"));
	Mutate(Skills, TEXT("\"1.0.0\""), TEXT("\"1.0.1\""), TEXT("contentVersion"), TEXT("<root>"));
	for (const TCHAR* Bad : {TEXT("\"rank\": 0"), TEXT("\"rank\": 14")})
	{
		Mutate(Decks, TEXT("\"rank\": 7"), Bad, TEXT("rank"), FirstEntry);
	}
	for (const TCHAR* Bad : {TEXT("\"count\": 0"), TEXT("\"count\": -1")})
	{
		Mutate(Decks, TEXT("\"count\": 1"), Bad, TEXT("count"), FirstEntry);
	}

	const auto CheckGrant = [&](const TCHAR* From, const TCHAR* To, const TCHAR* Id)
	{
		FString Changed = Originals[Cards];
		if (!TestEqual(TEXT("只改一处授予"), Changed.ReplaceInline(From, To, ESearchCase::CaseSensitive), 1)
			|| !TestTrue(TEXT("写入授予对照"), FFileHelper::SaveStringToFile(Changed, *FPaths::Combine(Temp, Cards)))) { return; }
		const auto Result = FHeroKillGameDataLoader::LoadAndValidateBatch(Temp, Request);
		TestTrue(TEXT("独立七对校验定位差异"), Result.bSuccess && Result.Snapshot.IsValid()
			&& GrantErrors(*Result.Snapshot).Contains(Id));
	};
	CheckGrant(TEXT("SKILL_EQUIP_YUCHANG_SWORD"), TEXT(""), TEXT("CARD_EQUIP_YUCHANG_SWORD"));
	CheckGrant(TEXT("SKILL_EQUIP_YUCHANG_SWORD"), TEXT("SKILL_EQUIP_JADE_RUYI"), TEXT("CARD_EQUIP_YUCHANG_SWORD"));
	const int32 TigerOffset = Originals[Cards].Find(TEXT("\"cardId\": \"CARD_EQUIP_TIGER_TALLY\""));
	if (!TestTrue(TEXT("找到虎符"), TigerOffset != INDEX_NONE)) { return false; }
	const FString Tiger = Originals[Cards].Mid(TigerOffset);
	const FString EmptyGrant = TEXT("\"grantedSkillId\": \"\"");
	const int32 Offset = Tiger.Find(EmptyGrant);
	if (!TestTrue(TEXT("找到虎符空授予"), Offset != INDEX_NONE)) { return false; }
	const FString TigerPrefix = Tiger.Left(Offset);
	CheckGrant(*(TigerPrefix + EmptyGrant), *(TigerPrefix + TEXT("\"grantedSkillId\": \"SKILL_EQUIP_JADE_RUYI\"")),
		TEXT("CARD_EQUIP_TIGER_TALLY"));
	TestTrue(TEXT("恢复原表"), FFileHelper::SaveStringToFile(Originals[Cards], *FPaths::Combine(Temp, Cards)));
	const auto Reload = Store.ReloadBatch(Temp, Request);
	TestTrue(TEXT("合法重载后才切换"), Reload.bSuccess && Reload.Snapshot != Old && Store.GetActiveSnapshot() == Reload.Snapshot);
	for (const FString& File : Files)
	{
		TestTrue(TEXT("清理本轮副本"), Manager.Delete(*FPaths::Combine(Temp, File), true));
	}
	return true;
}

#endif
