// 版权与工程归属：HeroKill
// 职责：实现 Step 09 无头用例 HeroKill.S09.*，核验英雄 JSON 加载、非法字段整批拒绝、
//       双座位英雄快照互不串扰，以及开局发牌后的实体牌守恒。
// 依赖：HeroKillCore 对局与英雄模型、HeroKillData 整批加载。
// 生命周期边界：Editor 测试运行期执行。临时目录在结束时删除。不推进回合阶段。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "HAL/FileManager.h"
#include "Heroes/HeroKillHeroDefinition.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "StaticData/HeroKillGameDataLoader.h"
#include "StaticData/HeroKillGameDataStore.h"

namespace HeroKillS09TestInternal
{
	bool HasDiagnostic(
		const TArray<FHeroKillDataDiagnostic>& Diagnostics,
		const FString& FieldName,
		const FString& ReasonPiece)
	{
		for (const FHeroKillDataDiagnostic& Diag : Diagnostics)
		{
			if (Diag.FieldName == FieldName && Diag.Reason.Contains(ReasonPiece))
			{
				return true;
			}
		}
		return false;
	}

	bool CopyDemoBatch(const FString& TempRootDir)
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

	bool ReplaceInHeroFile(const FString& TempRootDir, const FString& From, const FString& To)
	{
		const FString Path = FPaths::Combine(TempRootDir, TEXT("Heroes/demo_heroes.json"));
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			return false;
		}
		const int32 Index = Text.Find(From, ESearchCase::CaseSensitive);
		if (Index == INDEX_NONE)
		{
			return false;
		}
		// 只替换第一处，避免两个英雄的相同字段被一起改掉。
		Text = Text.Left(Index) + To + Text.Mid(Index + From.Len());
		return FFileHelper::SaveStringToFile(Text, *Path);
	}

	FHeroKillDeckDefinition BuildSmallDeck()
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S09_TEST");
		Deck.Name = TEXT("Step09测试牌表");
		Deck.Version = TEXT("0.1.0-test");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = false;
		Deck.ExpectedTotalCount = 8;
		FHeroKillDeckEntry Entry;
		Entry.CardId = TEXT("CARD_DEMO_STRIKE");
		Entry.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
		Entry.Count = 8;
		Deck.Entries.Add(MoveTemp(Entry));
		return Deck;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS09HeroJsonTest,
	"HeroKill.S09.HeroJson.LoadAndRejectIllegalFields",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 冻结演示英雄必须能加载。体力上限、负数印槽和非法技能格式任一条失败时整批拒绝，旧快照不变。
 */
bool FHeroKillS09HeroJsonTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS09TestInternal;

	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult Loaded = Store.ReloadDefaultDemoBatch();
	TestTrue(TEXT("默认演示批次应能加载冻结英雄文件"), Loaded.bSuccess);
	const TSharedPtr<const FHeroKillGameDataSnapshot> OldSnapshot = Store.GetActiveSnapshot();
	if (!TestTrue(TEXT("成功后应持有快照"), OldSnapshot.IsValid()))
	{
		return false;
	}

	const FHeroKillHeroDefinition* Vanguard = OldSnapshot->HeroesById.Find(TEXT("HERO_DEMO_VANGUARD"));
	const FHeroKillHeroDefinition* Strategist = OldSnapshot->HeroesById.Find(TEXT("HERO_DEMO_STRATEGIST"));
	if (!TestNotNull(TEXT("应加载演武先锋"), Vanguard) || !TestNotNull(TEXT("应加载演武谋士"), Strategist))
	{
		return false;
	}
	TestEqual(TEXT("先锋体力上限应为 4"), Vanguard->MaxHp, 4);
	TestEqual(TEXT("先锋初始体力应为 4"), Vanguard->InitialHp, 4);
	TestEqual(TEXT("先锋自带技能应为 2 个"), Vanguard->InnateSkillIds.Num(), 2);
	TestEqual(TEXT("先锋第一项技能应与演示文件一致"), Vanguard->InnateSkillIds[0], FString(TEXT("SKILL_DEMO_CONVERT_STRIKE")));
	TestEqual(TEXT("未写阵营时缺省为空"), Vanguard->Faction, FString());
	TestEqual(TEXT("未写主印槽时缺省为 0"), Vanguard->MainSealSlotCount, 0);
	TestEqual(TEXT("未写辅印槽时缺省为 0"), Vanguard->SupportSealSlotCount, 0);
	TestEqual(TEXT("未写资源路径时缺省为空"), Vanguard->ResourcePath, FString());
	TestEqual(TEXT("谋士体力上限应为 3"), Strategist->MaxHp, 3);
	TestEqual(TEXT("谋士自带技能应为 1 个"), Strategist->InnateSkillIds.Num(), 1);

	const FString TempRootDir = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Temp"), FString::Printf(TEXT("HeroKillS09_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));

	auto RejectAndKeepOld = [&](const FString& From, const FString& To, const FString& FieldName, const FString& ReasonPiece, const TCHAR* CaseName)
	{
		IFileManager::Get().DeleteDirectory(*TempRootDir, false, true);
		TestTrue(FString::Printf(TEXT("%s 应准备好临时批次"), CaseName), CopyDemoBatch(TempRootDir));
		TestTrue(FString::Printf(TEXT("%s 应改到目标字段"), CaseName), ReplaceInHeroFile(TempRootDir, From, To));
		const FHeroKillDataLoadResult Result = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
		TestFalse(FString::Printf(TEXT("%s 必须整批失败"), CaseName), Result.bSuccess);
		TestFalse(FString::Printf(TEXT("%s 不得返回新快照"), CaseName), Result.Snapshot.IsValid());
		TestTrue(FString::Printf(TEXT("%s 应定位到字段"), CaseName), HasDiagnostic(Result.Diagnostics, FieldName, ReasonPiece));
		TestTrue(FString::Printf(TEXT("%s 后旧快照指针不变"), CaseName), Store.GetActiveSnapshot() == OldSnapshot);
		TestEqual(FString::Printf(TEXT("%s 后旧快照仍是两名英雄"), CaseName), Store.GetActiveSnapshot()->HeroesById.Num(), 2);
	};

	RejectAndKeepOld(TEXT("\"maxHp\": 4"), TEXT("\"maxHp\": 0"), TEXT("maxHp"), TEXT("体力上限"), TEXT("体力上限为 0"));
	RejectAndKeepOld(
		TEXT("\"enabled\": true"),
		TEXT("\"enabled\": true, \"mainSealSlotCount\": -1"),
		TEXT("mainSealSlotCount"),
		TEXT("印槽"),
		TEXT("主印槽为负数"));
	RejectAndKeepOld(
		TEXT("\"SKILL_DEMO_CONVERT_STRIKE\""),
		TEXT("\"SKILL BAD\""),
		TEXT("innateSkillIds"),
		TEXT("格式非法"),
		TEXT("技能 ID 含空白"));

	IFileManager::Get().DeleteDirectory(*TempRootDir, false, true);
	TestTrue(TEXT("可选字段用例应准备临时批次"), CopyDemoBatch(TempRootDir));
	TestTrue(
		TEXT("应为先锋补上冻结 Schema 之外的可选字段"),
		ReplaceInHeroFile(
			TempRootDir,
			TEXT("\"enabled\": true"),
			TEXT("\"enabled\": true, \"faction\": \"Wei\", \"mainSealSlotCount\": 1, \"supportSealSlotCount\": 2, \"resourcePath\": \"Heroes/Vanguard\"")));
	const FHeroKillDataLoadResult OptionalLoad = Store.ReloadBatch(TempRootDir, FHeroKillDataBatchRequest());
	TestTrue(TEXT("补上可选字段后的演示批次仍应通过"), OptionalLoad.bSuccess);
	if (OptionalLoad.Snapshot.IsValid())
	{
		const FHeroKillHeroDefinition* OptionalVanguard = OptionalLoad.Snapshot->HeroesById.Find(TEXT("HERO_DEMO_VANGUARD"));
		if (TestNotNull(TEXT("可选字段批次仍应有先锋"), OptionalVanguard))
		{
			TestEqual(TEXT("显式阵营应被读入"), OptionalVanguard->Faction, FString(TEXT("Wei")));
			TestEqual(TEXT("显式主印槽应为 1"), OptionalVanguard->MainSealSlotCount, 1);
			TestEqual(TEXT("显式辅印槽应为 2"), OptionalVanguard->SupportSealSlotCount, 2);
			TestEqual(TEXT("显式资源路径应被读入"), OptionalVanguard->ResourcePath, FString(TEXT("Heroes/Vanguard")));
		}
		const FHeroKillHeroDefinition* OptionalStrategist = OptionalLoad.Snapshot->HeroesById.Find(TEXT("HERO_DEMO_STRATEGIST"));
		if (TestNotNull(TEXT("谋士不应被先锋的可选字段改掉"), OptionalStrategist))
		{
			TestEqual(TEXT("未写可选字段的谋士主印槽仍为 0"), OptionalStrategist->MainSealSlotCount, 0);
		}
	}
	IFileManager::Get().DeleteDirectory(*TempRootDir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS09DualSeatBattleTest,
	"HeroKill.S09.Battle.DualSeatIsolationAndDealConservation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 双座位绑定后体力、技能和印槽与各自定义一致。改一方或局外定义不影响另一方，开局发牌后实体牌总数不变。
 */
bool FHeroKillS09DualSeatBattleTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS09TestInternal;

	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult Loaded = Store.ReloadDefaultDemoBatch();
	if (!TestTrue(TEXT("对局用例应先加载演示英雄"), Loaded.bSuccess && Loaded.Snapshot.IsValid()))
	{
		return false;
	}

	FHeroKillHeroDefinition Seat0 = Loaded.Snapshot->HeroesById[TEXT("HERO_DEMO_VANGUARD")];
	FHeroKillHeroDefinition Seat1 = Loaded.Snapshot->HeroesById[TEXT("HERO_DEMO_STRATEGIST")];
	Seat0.MainSealSlotCount = 1;
	Seat0.SupportSealSlotCount = 2;
	Seat1.MainSealSlotCount = 0;
	Seat1.SupportSealSlotCount = 1;

	FHKBattleFlowStartConfig Cfg;
	Cfg.BattleId = 9001ULL;
	Cfg.ContentVersion = Loaded.Snapshot->ContentVersion;
	Cfg.BattleSeed = 9ULL;
	Cfg.OpeningCardsPerSeat = 2;
	Cfg.bStartInPlayPhase = false;
	Cfg.Deck = BuildSmallDeck();
	Cfg.LoadoutCatalog.CardsById = Loaded.Snapshot->CardsById;
	Cfg.LoadoutCatalog.SkillsById = Loaded.Snapshot->SkillsById;
	Cfg.LoadoutCatalog.MainSealsById = Loaded.Snapshot->MainSealsById;
	Cfg.LoadoutCatalog.SupportSealsById = Loaded.Snapshot->SupportSealsById;
	for (int32 s = 0; s < 2; ++s)
	{
		const FHeroKillHeroDefinition& H = (s == 0) ? Seat0 : Seat1;
		FHKSeatStartConfig S;
		S.Seat = s;
		S.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		S.bIsHuman = (s == 0);
		S.MaxHp = H.MaxHp;
		S.InitialHp = H.InitialHp;
		Cfg.Seats.Add(S);
		FHKSeatLoadoutConfig L;
		L.Mode = EHeroKillLoadoutMode::Demo;
		L.Hero = H;
		Cfg.SeatLoadouts.Add(s, L);
	}

	FHKBattleFlowKernel Battle;
	FString Error;
	TestTrue(TEXT("双座位对局应开局成功"), Battle.TryStart(Cfg, Error));
	TestEqual(TEXT("对局 ID 应被复制"), Battle.GetBattleId(), 9001ULL);
	TestEqual(TEXT("内容版本复制"), Battle.GetContentVersion(), Loaded.Snapshot->ContentVersion);
	TestEqual(TEXT("整局计数开局后仍为 0"), Battle.GetCompletedRounds(), 0);

	const FHeroKillPlayerState* Player0 = Battle.FindPlayer(0);
	const FHeroKillPlayerState* Player1 = Battle.FindPlayer(1);
	if (!TestNotNull(TEXT("应有座位 0"), Player0) || !TestNotNull(TEXT("应有座位 1"), Player1))
	{
		return false;
	}
	TestEqual(TEXT("座位 0 体力应与先锋定义一致"), Player0->CurrentHp, Seat0.InitialHp);
	TestEqual(TEXT("座位 0 上限应与先锋定义一致"), Player0->MaxHp, Seat0.MaxHp);
	TestEqual(TEXT("座位 1 体力应与谋士定义一致"), Player1->CurrentHp, Seat1.InitialHp);
	for (int32 Seat : {0, 1})
	{
		const auto& Hero = Battle.FindPlayer(Seat)->Hero;
		const auto& Expected = Cfg.SeatLoadouts[Seat].Hero;
		TestEqual(TEXT("英雄身份"), Hero.HeroId, Expected.HeroId);
		TestEqual(TEXT("英雄技能"), Hero.InnateSkillIds, Expected.InnateSkillIds);
		TestEqual(TEXT("主印槽数"), Hero.MainSealSlotCount, Expected.MainSealSlotCount);
		TestEqual(TEXT("辅印槽数"), Hero.SupportSealSlotCount, Expected.SupportSealSlotCount);
	}
	Cfg.SeatLoadouts[0].Hero.InnateSkillIds.Reset();
	Cfg.ContentVersion.Reset();
	TestEqual(TEXT("局外修改不影响技能"), Player0->Hero.InnateSkillIds, Seat0.InnateSkillIds);
	TestEqual(TEXT("局外修改不影响版本"), Battle.GetContentVersion(), Loaded.Snapshot->ContentVersion);
	TestEqual(TEXT("双方回合计数都还没推进"), Player0->CompletedTurnCount + Player1->CompletedTurnCount, 0);

	const int32 TotalCards = Battle.GetZones().GetTotalEntityCardCount();
	TestEqual(TEXT("展开后实体牌应为 8"), TotalCards, 8);
	TestEqual(TEXT("座位 0 开局手牌应为 2"), Player0->GetHandView(Battle.GetZones()).Num(), 2);
	TestEqual(TEXT("座位 1 开局手牌应为 2"), Player1->GetHandView(Battle.GetZones()).Num(), 2);
	TestEqual(TEXT("发牌后全场实体牌总数不变"), Battle.GetZones().GetTotalEntityCardCount(), TotalCards);
	TestTrue(TEXT("发牌后守恒应成立"), Battle.GetZones().VerifyConservation(Error));

	TestTrue(TEXT("座位 0 体力应能改成 1"), Battle.TestOnly_SetSeatHp(0, 1, Error));
	TestEqual(TEXT("局内读回席0现有体力"), Battle.FindPlayer(0)->CurrentHp, 1);
	FHKFlowTurnStatus Status;
	Status.StatusId = TEXT("STATUS_DEMO");
	Status.OwnerSeat = 0;
	Status.bPersistAcrossTurns = true;
	TestTrue(TEXT("席0添加持续状态"), Battle.TryAddTurnStatus(Status, Error));
	const auto& Statuses = Battle.GetActiveTurnStatuses();
	TestEqual(TEXT("持续状态仅在席0"), Statuses.Num(), 1);
	TestTrue(TEXT("席0状态可见"), Statuses.ContainsByPredicate([](const auto& S)
	{
		return S.OwnerSeat == 0 && S.StatusId == TEXT("STATUS_DEMO");
	}));
	TestFalse(TEXT("席1无持续状态"), Statuses.ContainsByPredicate([](const auto& S){return S.OwnerSeat == 1;}));
	TestEqual(TEXT("座位 1 体力不被座位 0 改动"), Battle.FindPlayer(1)->CurrentHp, Seat1.InitialHp);
	TestEqual(TEXT("座位 0 手牌视图仍只看自己的牌"), Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num(), 2);

	Seat0.MaxHp = 1;
	Seat0.InitialHp = 1;
	TestEqual(TEXT("开局后改局外英雄定义不影响对局快照"), Battle.FindPlayer(0)->MaxHp, 4);
	return true;
}
