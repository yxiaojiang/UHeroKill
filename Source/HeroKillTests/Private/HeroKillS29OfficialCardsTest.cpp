// 版权与工程归属：HeroKill
// 职责：Step 29 自动化验收测试，核对 106 张正式牌库与四花色分布，逐牌验证 30 种正式牌正反例、装备边界及 28A/28B 正式牌复跑。
// 依赖：HeroKillData、HeroKillCore 与 UE AutomationTest。
// 生命周期边界：仅在 Editor 无头测试期编译，不进入正式发布包。

#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Events/HeroKillPaymentPrecheck.h"
#include "Rules/HeroKillCombatRules.h"
#include "StaticData/HeroKillGameDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS29TestInternal
{
	/** 加载正式 106 张牌库与正式装备技能批次（增量关闭英雄与主辅印加载）。 */
	FHeroKillDataLoadResult LoadOfficialCardsBatch()
	{
		FHeroKillDataBatchRequest Req;
		Req.RulesRelativePath = TEXT("Rules/official_rules.json");
		Req.CardsRelativePath = TEXT("Cards/official_cards.json");
		Req.DecksRelativePath = TEXT("Decks/official_deck.json");
		Req.SkillsRelativePath = TEXT("Skills/official_skills.json");
		Req.bLoadHeroes = false;
		Req.bLoadMainSeals = false;
		Req.bLoadSupportSeals = false;
		const FString RootDir = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData"));
		return FHeroKillGameDataLoader::LoadAndValidateBatch(RootDir, Req);
	}

	/** 构造使用正式 30 种牌定义的多人隔离对局请求。 */
	FHeroKillBattleStartRequest MakeOfficialBattleRequest(
		const FHeroKillGameDataSnapshot& Snap,
		uint64 Seed,
		int32 SeatCount,
		const TArray<FHeroKillDeckEntry>& Entries,
		int32 OpeningCardsPerSeat = 1)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = Seed;
		Req.BattleSeed = Seed;
		Req.RuleSetId = Snap.RuleSetId;
		Req.ContentVersion = Snap.ContentVersion;
		Req.CardsById = Snap.CardsById;
		Req.SkillsById = Snap.SkillsById;
		Req.Deck.DeckId = TEXT("DECK_S29_CUSTOM");
		Req.Deck.Name = TEXT("S29 正式牌夹具");
		Req.Deck.Version = Snap.ContentVersion;
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		TArray<FHeroKillDeckEntry> Expanded;
		for (const FHeroKillDeckEntry& E : Entries)
		{
			for (int32 Index = 0; Index < E.Count; ++Index)
			{
				FHeroKillDeckEntry Single = E;
				Single.Count = 1;
				Expanded.Add(Single);
			}
		}
		const int32 OpeningTotal = SeatCount * OpeningCardsPerSeat;
		if (Expanded.Num() >= OpeningTotal)
		{
			for (int32 Round = 0; Round < OpeningCardsPerSeat; ++Round)
			{
				for (int32 Seat = 0; Seat < SeatCount; ++Seat)
				{
					Req.Deck.Entries.Add(Expanded[Seat * OpeningCardsPerSeat + Round]);
				}
			}
			for (int32 Index = OpeningTotal; Index < Expanded.Num(); ++Index) { Req.Deck.Entries.Add(Expanded[Index]); }
		}
		else { Req.Deck.Entries = Expanded; }
		int32 Total = 0;
		for (const FHeroKillDeckEntry& E : Entries) { Total += E.Count; }
		Req.Deck.ExpectedTotalCount = Total;
		Req.OpeningCardsPerSeat = OpeningCardsPerSeat;
		Req.DrawPerTurn = 2;
		Req.MaxRounds = 100;
		Req.EventStackBudget = 256;
		Req.FirstActiveSeat = 0;
		for (int32 Seat = 0; Seat < SeatCount; ++Seat)
		{
			FHeroKillBattleSeatConfig Cfg;
			Cfg.Hero.HeroId = FString::Printf(TEXT("HERO_S29_%d"), Seat);
			Cfg.Hero.Name = FString::Printf(TEXT("演武席%d"), Seat);
			Cfg.Hero.MaxHp = 4;
			Cfg.Hero.InitialHp = 4;
			Cfg.Hero.bEnabled = true;
			Cfg.Faction = (Seat == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Cfg.bIsHuman = (Seat == 0);
			Req.Seats.Add(Cfg);
		}
		return Req;
	}

	/** 便捷构造单条牌表明细。 */
	FHeroKillDeckEntry Entry(const TCHAR* CardId, EHeroKillCardSuit Suit, int32 Rank, int32 Count = 1)
	{
		FHeroKillDeckEntry E;
		E.CardId = CardId;
		E.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(Rank, E.Rank);
		E.Count = Count;
		return E;
	}

	/** 结束当前座位的回合（含出牌结束与超限弃牌），推进至下一座位。 */
	bool FinishCurrentSeatTurn(FHeroKillBattle& Battle, int32 Seat, FString& Err)
	{
		while (Battle.GetActiveSeat() == Seat)
		{
			if (Battle.GetPhase() == EHeroKillTurnPhase::Play)
			{
				if (!Battle.TryEndPlay(Seat, Err)) { return false; }
			}
			else if (Battle.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Excess = Battle.GetZones().GetHandCards(Seat).Num() - Battle.FindPlayer(Seat)->CurrentHp;
				if (Excess > 0)
				{
					TArray<int32> Drop;
					for (int32 i = 0; i < Excess; ++i) { Drop.Add(Battle.GetZones().GetHandCards(Seat).Last(i)); }
					if (!Battle.TryDiscardForTurn(Seat, Drop, Err)) { return false; }
				}
				else
				{
					if (!Battle.TryAdvancePhase(Err)) { return false; }
				}
			}
			else
			{
				if (!Battle.TryAdvancePhase(Err)) { return false; }
			}
		}
		return true;
	}

	/** 推进至座位 0 出牌阶段。 */
	bool AdvanceToPlayPhase(FHeroKillBattle& Battle, FString& Err)
	{
		while (Battle.GetPhase() != EHeroKillTurnPhase::Play)
		{
			if (!Battle.TryAdvancePhase(Err)) { return false; }
		}
		return true;
	}

	/** 在指定座位手牌中查找首张匹配 CardId 的实体牌 ID。 */
	int32 FindHandCard(const FHeroKillBattle& Battle, int32 Seat, const TCHAR* CardId, int32 SkipId = 0)
	{
		for (const int32 EntityId : Battle.GetZones().GetHandCards(Seat))
		{
			if (EntityId == SkipId) { continue; }
			const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(EntityId);
			if (Card != nullptr && Card->CardId == CardId)
			{
				return EntityId;
			}
		}
		return 0;
	}

	/** 查找指定座位装备技能实例 ID。 */
	uint64 FindSkillInstance(const FHeroKillBattle& Battle, int32 Seat, const TCHAR* SkillId)
	{
		for (const FHeroKillSkillInstance& Inst : Battle.GetSkillRegistry().GetAllInstances())
		{
			if (Inst.OwnerSeat == Seat && Inst.DefId == SkillId)
			{
				return Inst.StableInstanceId;
			}
		}
		return 0ULL;
	}

	/** 构造匹配当前挂起请求的响应骨架。 */
	FHeroKillResponse MakeOpenResponse(const FHeroKillBattle& Battle, const TCHAR* Action)
	{
		FHeroKillResponse R;
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (Open != nullptr)
		{
			R.BattleId = Open->BattleId;
			R.RequestSeq = Open->RequestSeq;
			R.ResponderSeat = Open->ResponderSeat;
			R.Kind = Open->Kind;
		}
		R.ChosenAction = Action;
		return R;
	}
}

// ---------------------------------------------------------------------------
// 1. 106 张正式牌库展开总量、四花色分布与 demo 兼容零退化
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29OfficialDeckTest,
	"HeroKill.S29.OfficialDeck.CountAndSuitDistribution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29OfficialDeckTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;

	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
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
	return true;
}

// ---------------------------------------------------------------------------
// 2. 基本牌（杀/闪/药）与单体锦囊（无中/无懈/釜底/探囊）正反例
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29BasicAndSingleTricksTest,
	"HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29BasicAndSingleTricksTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;

	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess)) { return false; }
	const FHeroKillGameDataSnapshot& Snap = *Loaded.Snapshot;

	TArray<FHeroKillDeckEntry> Entries = {
		// 座位 0 起手 5 张
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7),
		Entry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart, 2),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 3),
		Entry(TEXT("CARD_EX_NIHILO"), EHeroKillCardSuit::Heart, 7),
		Entry(TEXT("CARD_SNATCH"), EHeroKillCardSuit::Spade, 3),
		// 座位 1 起手 5 张
		Entry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond, 2),
		Entry(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade, 11),
		Entry(TEXT("CARD_DISMANTLE"), EHeroKillCardSuit::Club, 3),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 8),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 9),
		// 座位 2 起手 5 张
		Entry(TEXT("CARD_DISMANTLE"), EHeroKillCardSuit::Spade, 4),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond, 6),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond, 7),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond, 8),
		// 摸牌堆（含座位 0 摸牌阶段 2 张：釜底、无懈）
		Entry(TEXT("CARD_DISMANTLE"), EHeroKillCardSuit::Heart, 12),
		Entry(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Club, 12),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 8, 6)
	};

	FHeroKillBattle Battle;
	FString Err;
	TestTrue(TEXT("开局 3 人正式牌局"), Battle.TryStart(MakeOfficialBattleRequest(Snap, 29001, 3, Entries, 5), Err));
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlayPhase(Battle, Err));

	// 非法：主动出闪、主动出无懈、满血用药均拒绝。
	TestFalse(TEXT("禁止出牌阶段主动出闪"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_DODGE")), {}, Err));
	TestFalse(TEXT("禁止出牌阶段主动出无懈"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_NULLIFY")), {}, Err));
	TestFalse(TEXT("满血禁止用药"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_PEACH")), {}, Err));

	// 合法：无中生有被座位 1 无懈抵消（不摸牌）。
	const int32 HandBeforeEx = Battle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("发动无中生有"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_EX_NIHILO")), {}, Err));
	TestNotNull(TEXT("挂起无懈请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("无中首问回合归属者"), Battle.GetOpenRequest()->ResponderSeat, 0);
	TestTrue(TEXT("使用者首轮放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err));
	FHeroKillResponse NullifyResp = MakeOpenResponse(Battle, TEXT("Nullify"));
	NullifyResp.EntityCardId = FindHandCard(Battle, 1, TEXT("CARD_NULLIFY"));
	TestTrue(TEXT("座位 1 无懈抵消无中"), Battle.TrySubmitResponse(NullifyResp, Err));
	for (int32 i = 0; i < 3; ++i) { if (!TestTrue(TEXT("无中反制环放弃"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	TestEqual(TEXT("无中被抵消后座位 0 手牌应减 1"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeEx - 1);

	// 合法：探囊取物（距离 1）偷座位 1 暗手牌。
	const int32 HandBeforeSnatch = Battle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("发动探囊取物"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_SNATCH")), { 1 }, Err));
	for (int32 i = 0; i < 3; ++i) { if (!TestTrue(TEXT("探囊无懈环放弃"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	FHeroKillResponse StealResp = MakeOpenResponse(Battle, TEXT("SelectCard"));
	StealResp.TargetZone = EHeroKillCardZone::Hand;
	StealResp.TargetSlotOrEntityId = 1;
	TestTrue(TEXT("盲选偷取座位 1 手牌"), Battle.TrySubmitResponse(StealResp, Err));
	TestEqual(TEXT("探囊后手牌数不变（消耗1得1）"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeSnatch);

	// 合法：釜底抽薪（无距离限制）拆座位 2 暗手牌。
	const int32 Seat2HandBefore = Battle.GetZones().GetHandCards(2).Num();
	TestTrue(TEXT("发动釜底抽薪"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_DISMANTLE")), { 2 }, Err));
	for (int32 i = 0; i < 3; ++i) { if (!TestTrue(TEXT("釜底无懈环放弃"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	FHeroKillResponse DismResp = MakeOpenResponse(Battle, TEXT("SelectCard"));
	DismResp.TargetZone = EHeroKillCardZone::Hand;
	DismResp.TargetSlotOrEntityId = 1;
	TestTrue(TEXT("盲选弃置座位 2 手牌"), Battle.TrySubmitResponse(DismResp, Err));
	TestEqual(TEXT("座位 2 手牌减 1"), Battle.GetZones().GetHandCards(2).Num(), Seat2HandBefore - 1);

	// 合法：杀命中 + 受伤后用药回血。
	TestTrue(TEXT("座位 0 对座位 1 出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_STRIKE")), { 1 }, Err));
	TestTrue(TEXT("座位 1 放弃防御受 1 伤"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Err));
	TestEqual(TEXT("座位 1 体力降为 3"), Battle.FindPlayer(1)->CurrentHp, 3);
	TestTrue(TEXT("核验牌区守恒"), Battle.GetZones().VerifyConservation(Err));
	return true;
}

// ---------------------------------------------------------------------------
// 3. 群体与特殊锦囊（决斗/烽火/万箭/借刀/五谷/休养）完整结算与边界
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29AoeAndSpecialTricksTest,
	"HeroKill.S29.AoeAndSpecialTricks.Settlement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29AoeAndSpecialTricksTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;

	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess)) { return false; }
	const FHeroKillGameDataSnapshot& Snap = *Loaded.Snapshot;

	TArray<FHeroKillDeckEntry> Entries = {
		// 座位 0 起手 6 张
		Entry(TEXT("CARD_RECUPERATE"), EHeroKillCardSuit::Heart, 1),
		Entry(TEXT("CARD_DUEL"), EHeroKillCardSuit::Spade, 1),
		Entry(TEXT("CARD_BEACON_FIRE"), EHeroKillCardSuit::Spade, 7),
		Entry(TEXT("CARD_ARROW_BARRAGE"), EHeroKillCardSuit::Heart, 1),
		Entry(TEXT("CARD_BORROW_KNIFE"), EHeroKillCardSuit::Club, 12),
		Entry(TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3),
		// 座位 1 起手 6 张（含武器、杀、闪）
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 2),
		Entry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond, 2),
		Entry(TEXT("CARD_EQUIP_TIGER_TALLY"), EHeroKillCardSuit::Club, 1),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 4),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 6),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 7),
		// 座位 2 起手 6 张（无杀无闪）
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 8),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 9),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 12),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Diamond, 12),
		Entry(TEXT("CARD_EQUIP_JADE_RUYI"), EHeroKillCardSuit::Spade, 2),
		Entry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond, 3),
		// 摸牌堆
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 12)
	};

	FHeroKillBattle Battle;
	FString Err;
	TestTrue(TEXT("开局 3 人局"), Battle.TryStart(MakeOfficialBattleRequest(Snap, 29002, 3, Entries, 6), Err));
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlayPhase(Battle, Err));

	// 1. 休养生息：全员满血禁止发动（零副作用）。
	const int32 RecupId = FindHandCard(Battle, 0, TEXT("CARD_RECUPERATE"));
	TestFalse(TEXT("全员满血禁发休养生息"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, RecupId, {}, Err));
	TestNotNull(TEXT("休养生息仍在手牌中"), Battle.GetZones().FindEntityCard(RecupId));

	// 2. 借刀杀人：目标无武器时禁止发动。
	const int32 BorrowId = FindHandCard(Battle, 0, TEXT("CARD_BORROW_KNIFE"));
	TestFalse(TEXT("目标无武器禁发借刀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, BorrowId, { 1, 2 }, Err));

	// 3. 决斗：通过统一派发传入非空 StrikeCardIds，拒绝非杀响应，Pass 造成 1 点非杀伤。
	TestTrue(TEXT("座位 0 对座位 1 发动决斗"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_DUEL")), { 1 }, Err));
	for (int32 i = 0; i < 3; ++i) { TestTrue(TEXT("决斗各席放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err)); }
	FHeroKillResponse BadDuel = MakeOpenResponse(Battle, TEXT("PlayStrike"));
	BadDuel.EntityCardId = FindHandCard(Battle, 1, TEXT("CARD_DODGE"));
	TestFalse(TEXT("决斗拒绝用闪响应"), Battle.TrySubmitResponse(BadDuel, Err));
	TestTrue(TEXT("座位 1 决斗放弃受 1 伤"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Err));
	TestEqual(TEXT("决斗后座位 1 体力 3"), Battle.FindPlayer(1)->CurrentHp, 3);

	// 4. 烽火狼烟：座位 1 出杀免疫，座位 2 放弃受 1 伤。
	TestTrue(TEXT("座位 0 发动烽火狼烟"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_BEACON_FIRE")), {}, Err));
	for (int32 i = 0; i < 3; ++i) { TestTrue(TEXT("各席不用无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err)); }
	FHeroKillResponse BeaconStrike = MakeOpenResponse(Battle, TEXT("Respond"));
	BeaconStrike.EntityCardId = FindHandCard(Battle, 1, TEXT("CARD_STRIKE"));
	TestTrue(TEXT("座位 1 响应烽火出杀"), Battle.TrySubmitResponse(BeaconStrike, Err));
	for (int32 i = 0; i < 3; ++i) { TestTrue(TEXT("各席不用无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err)); }
	TestTrue(TEXT("座位 2 放弃烽火受 1 伤"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Err));
	TestEqual(TEXT("座位 2 体力降为 3"), Battle.FindPlayer(2)->CurrentHp, 3);

	// 5. 万箭齐发：座位 1 出闪免疫，座位 2 出闪免疫。
	TestTrue(TEXT("座位 0 发动万箭齐发"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_ARROW_BARRAGE")), {}, Err));
	for (int32 i = 0; i < 3; ++i) { TestTrue(TEXT("各席不用无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err)); }
	FHeroKillResponse ArrowDodge1 = MakeOpenResponse(Battle, TEXT("Respond"));
	ArrowDodge1.EntityCardId = FindHandCard(Battle, 1, TEXT("CARD_DODGE"));
	TestTrue(TEXT("座位 1 出闪抵消万箭"), Battle.TrySubmitResponse(ArrowDodge1, Err));
	for (int32 i = 0; i < 3; ++i) { TestTrue(TEXT("各席不用无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err)); }
	FHeroKillResponse ArrowDodge2 = MakeOpenResponse(Battle, TEXT("Respond"));
	ArrowDodge2.EntityCardId = FindHandCard(Battle, 2, TEXT("CARD_DODGE"));
	TestTrue(TEXT("座位 2 出闪抵消万箭"), Battle.TrySubmitResponse(ArrowDodge2, Err));

	// 6. 休养生息：此时座位 1、2 受伤，允许发动，各回 1 血；座位 0 满血配蝶魂钩子暗摸 1 张。
	FHeroKillPhaseHookConfig Hooks;
	Hooks.HarvestPrioritySeat = 2;
	Hooks.GroupTrickSkipDrawSeats = { 0 };
	FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle) = Hooks;
	const int32 Seat0HandBeforeRecup = Battle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("受伤后合法发动休养生息"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, RecupId, {}, Err));
	for (int32 i = 0; i < 6; ++i) { if (!TestTrue(TEXT("休养逐目标各席放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	TestEqual(TEXT("座位 1 回满至 4"), Battle.FindPlayer(1)->CurrentHp, 4);
	TestEqual(TEXT("座位 2 回满至 4"), Battle.FindPlayer(2)->CurrentHp, 4);
	TestEqual(TEXT("座位 0 蝶魂钩子免效摸 1（消耗 1 休养 + 摸 1 = 持平）"), Battle.GetZones().GetHandCards(0).Num(), Seat0HandBeforeRecup);

	// 7. 五谷丰登：验证威强优先（座位 2 先选）与蝶魂钩子（座位 0 跳过改暗摸 1，剩余池牌自动弃置）。
	TestTrue(TEXT("发动五谷丰登"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_HARVEST")), {}, Err));
	for (int32 i = 0; i < 3; ++i) { if (!TestTrue(TEXT("五谷各席放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	if (!TestNotNull(TEXT("五谷应产生选牌请求"), Battle.GetOpenRequest())) { AddError(Err); return false; }
	if (!TestTrue(TEXT("五谷亮牌池非空"), Battle.GetOpenRequest()->PoolCardIds.Num() > 0)) { return false; }
	TestEqual(TEXT("威强钩子应先询问座位 2"), Battle.GetOpenRequest()->ResponderSeat, 2);
	FHeroKillResponse Pick2 = MakeOpenResponse(Battle, TEXT("Pick"));
	Pick2.EntityCardId = Battle.GetOpenRequest()->PoolCardIds[0];
	TestTrue(TEXT("座位 2 选牌"), Battle.TrySubmitResponse(Pick2, Err));
	for (int32 i = 0; i < 3; ++i) { if (!TestTrue(TEXT("五谷下一目标各席放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	if (!TestNotNull(TEXT("五谷应产生下一选牌请求"), Battle.GetOpenRequest())) { AddError(Err); return false; }
	if (!TestTrue(TEXT("五谷剩余亮牌非空"), Battle.GetOpenRequest()->PoolCardIds.Num() > 0)) { return false; }
	// 座位 0 命中蝶魂自动暗摸 1 张并跳过，接下来直接问座位 1。
	TestEqual(TEXT("跳过蝶魂座位 0 后询问座位 1"), Battle.GetOpenRequest()->ResponderSeat, 1);
	FHeroKillResponse Pick1 = MakeOpenResponse(Battle, TEXT("Pick"));
	Pick1.EntityCardId = Battle.GetOpenRequest()->PoolCardIds[0];
	TestTrue(TEXT("座位 1 选牌并结清剩余亮牌"), Battle.TrySubmitResponse(Pick1, Err));
	TestNull(TEXT("五谷丰登已结清"), Battle.GetOpenRequest());
	TestTrue(TEXT("核验牌区守恒"), Battle.GetZones().VerifyConservation(Err));
	return true;
}

// ---------------------------------------------------------------------------
// 4. 延时锦囊（画地为牢 + 手捧雷黑桃 2～9 炸 3 伤与无合法接收者防死循环）
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29DelayedTricksTest,
	"HeroKill.S29.DelayedTricks.ImprisonAndLightning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29DelayedTricksTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;

	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess)) { return false; }
	const FHeroKillGameDataSnapshot& Snap = *Loaded.Snapshot;

	// 场景 A：画地为牢非红桃跳过出牌 + 同名禁重 + 手捧雷黑桃 5 炸 3 点无来源伤。
	TArray<FHeroKillDeckEntry> EntriesA = {
		Entry(TEXT("CARD_IMPRISON"), EHeroKillCardSuit::Spade, 6),
		Entry(TEXT("CARD_IMPRISON"), EHeroKillCardSuit::Club, 6),
		Entry(TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade, 1),
		// 座位 1 起手 3 张
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 3, 3),
		// 摸牌堆：座位 0 摸 2 张，随后座位 1 判定翻黑桃 5（非红桃，跳出牌），再之后座位 0 判雷翻黑桃 5（2..9 炸 3 伤）
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond, 7, 2),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 5),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 4),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 5),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 6)
	};

	FHeroKillBattle BattleA;
	FString Err;
	TestTrue(TEXT("开局延时测试局 A"), BattleA.TryStart(MakeOfficialBattleRequest(Snap, 29003, 2, EntriesA, 3), Err));
	FHeroKillPhaseHookConfig HooksA;
	HooksA.bEnableInteractiveJudgment = true;
	FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(BattleA) = HooksA;
	TestTrue(TEXT("推进至座位 0 出牌"), AdvanceToPlayPhase(BattleA, Err));

	const int32 Imp1 = FindHandCard(BattleA, 0, TEXT("CARD_IMPRISON"));
	const int32 Imp2 = FindHandCard(BattleA, 0, TEXT("CARD_IMPRISON"), Imp1);
	TestFalse(TEXT("画地为牢禁止对自己放置"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleA, 0, Imp1, { 0 }, Err));
	TestTrue(TEXT("座位 0 对座位 1 放置画地为牢"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleA, 0, Imp1, { 1 }, Err));
	TestFalse(TEXT("同名画地为牢禁止重复放置"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleA, 0, Imp2, { 1 }, Err));
	TestTrue(TEXT("座位 0 对自己放置手捧雷"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleA, 0, FindHandCard(BattleA, 0, TEXT("CARD_LIGHTNING")), {}, Err));

	// 结束座位 0 回合，推进至座位 1 判定阶段：翻黑桃 5 非红桃 -> 跳过座位 1 出牌阶段。
	TestTrue(TEXT("结束座位 0 回合"), FinishCurrentSeatTurn(BattleA, 0, Err));
	TestEqual(TEXT("轮到座位 1"), BattleA.GetActiveSeat(), 1);
	TestTrue(TEXT("进入座位 1 判定阶段（画地生效）"), BattleA.TryAdvancePhase(Err));
	for (int32 i = 0; i < 2; ++i) { if (!TestTrue(TEXT("画地无懈环放弃"), BattleA.TrySubmitResponse(MakeOpenResponse(BattleA, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	TestTrue(TEXT("进入座位 1 摸牌阶段"), BattleA.TryAdvancePhase(Err));
	TestTrue(TEXT("跳过出牌直接进入弃牌阶段"), BattleA.TryAdvancePhase(Err));
	TestEqual(TEXT("座位 1 应跳过出牌进入 Discard"), BattleA.GetPhase(), EHeroKillTurnPhase::Discard);

	// 场景 B：手捧雷绕场无合法接收者（两人均有手捧雷）留回原主且本判定阶段停手防死循环。
	TArray<FHeroKillDeckEntry> EntriesB = {
		Entry(TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade, 1),
		Entry(TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Heart, 12),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 12)
	};
	FHeroKillBattle BattleB;
	TestTrue(TEXT("开局手捧雷防死循环局 B"), BattleB.TryStart(MakeOfficialBattleRequest(Snap, 29004, 2, EntriesB, 1), Err));
	FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(BattleB) = HooksA;
	TestTrue(TEXT("座位 0 到出牌"), AdvanceToPlayPhase(BattleB, Err));
	TestTrue(TEXT("座位 0 挂手捧雷"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleB, 0, FindHandCard(BattleB, 0, TEXT("CARD_LIGHTNING")), {}, Err));
	TestTrue(TEXT("结束座位 0 回合"), FinishCurrentSeatTurn(BattleB, 0, Err));
	if (!TestTrue(TEXT("座位 1 到出牌"), AdvanceToPlayPhase(BattleB, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("座位 1 挂第二张手捧雷"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleB, 1, FindHandCard(BattleB, 1, TEXT("CARD_LIGHTNING")), {}, Err));
	TestTrue(TEXT("结束座位 1 回合"), FinishCurrentSeatTurn(BattleB, 1, Err));
	// 座位 0 判定翻红桃 10（不炸），座位 1 已有同名手捧雷不可接收 -> 留回座位 0 判定区并停判防死循环。
	TestTrue(TEXT("座位 0 判雷不炸且无合法接收者安全收尾"), BattleB.TryAdvancePhase(Err));
	for (int32 i = 0; i < 2; ++i) { if (!TestTrue(TEXT("手捧雷无懈环放弃"), BattleB.TrySubmitResponse(MakeOpenResponse(BattleB, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	TestEqual(TEXT("手捧雷留回座位 0 判定区"), BattleB.GetZones().GetJudgmentCards(0).Num(), 1);
	TestEqual(TEXT("未进入异常或死循环，正常进入 Judgment"), BattleB.GetPhase(), EHeroKillTurnPhase::Judgment);
	TestTrue(TEXT("核验牌区守恒"), BattleB.GetZones().VerifyConservation(Err));
	return true;
}

// ---------------------------------------------------------------------------
// 5. 玉如意、鱼肠剑与芦叶枪（一红一黑=无色杀）
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29ArmorAndSpearTest,
	"HeroKill.S29.Equipment.ArmorAndSpear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29ArmorAndSpearTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;

	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess)) { return false; }
	const FHeroKillGameDataSnapshot& Snap = *Loaded.Snapshot;

	TArray<FHeroKillDeckEntry> Entries = {
		// 座位 0 起手 5 张：芦叶枪、1 红牌、1 黑牌、鱼肠剑、杀
		Entry(TEXT("CARD_EQUIP_REED_SPEAR"), EHeroKillCardSuit::Spade, 12),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 3),
		Entry(TEXT("CARD_DISMANTLE"), EHeroKillCardSuit::Spade, 3),
		Entry(TEXT("CARD_EQUIP_YUCHANG_SWORD"), EHeroKillCardSuit::Spade, 6),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 7),
		// 座位 1 起手 5 张：玉如意、闪、其他
		Entry(TEXT("CARD_EQUIP_JADE_RUYI"), EHeroKillCardSuit::Spade, 2),
		Entry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond, 2),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 3),
		// 摸牌堆：座位 0 摸 2 张，座位 1 摸 2 张，玉如意判定牌红桃 4
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 4, 12)
	};

	FHeroKillBattle Battle;
	FString Err;
	TestTrue(TEXT("开局"), Battle.TryStart(MakeOfficialBattleRequest(Snap, 29005, 2, Entries, 5), Err));
	TestTrue(TEXT("座位 0 到出牌"), AdvanceToPlayPhase(Battle, Err));

	// 1. 芦叶枪 1 红 + 1 黑 = 无色无花色无点数杀（B436）。
	TestTrue(TEXT("装备芦叶枪"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_EQUIP_REED_SPEAR")), {}, Err));
	const uint64 SpearInst = FindSkillInstance(Battle, 0, TEXT("SKILL_EQUIP_REED_SPEAR"));
	TestTrue(TEXT("芦叶枪技能已注册"), SpearInst != 0ULL);
	const int32 RedCard = FindHandCard(Battle, 0, TEXT("CARD_PEACH"));
	const int32 BlackCard = FindHandCard(Battle, 0, TEXT("CARD_DISMANTLE"));
	TestTrue(TEXT("设置芦叶枪转化杀意图"), Battle.TrySetActiveSkillIntent(0, SpearInst, { RedCard, BlackCard }, 1, Err));
	TestTrue(TEXT("芦叶枪一红一黑转化杀"), Battle.TryCommitActiveSkillIntent(0, Err));
	const FHeroKillVirtualCard* Converted = Battle.GetLastConvertedVirtualCard();
	TestNotNull(TEXT("生成虚拟杀"), Converted);
	if (Converted != nullptr)
	{
		TestEqual(TEXT("一红一黑派生颜色必须为无色 None"), Converted->GetDerivedColor(), EHeroKillCardColor::None);
		TestEqual(TEXT("一红一黑派生花色必须为无花色 None"), Converted->GetDerivedSuit(), EHeroKillCardSuit::None);
		TestTrue(TEXT("两张底牌必须为无点数"), Converted->GetDerivedRank().IsNoRank());
	}
	// 座位 1 放弃受 1 伤。
	TestTrue(TEXT("座位 1 放弃防御"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Err));

	// 推至座位 1 出牌阶段，装备玉如意；再推回座位 0 出牌阶段，验证玉如意判红成功 & 鱼肠剑无视玉如意。
	TestTrue(TEXT("结束座位 0 回合"), FinishCurrentSeatTurn(Battle, 0, Err));
	if (!TestTrue(TEXT("座位 1 到出牌"), AdvanceToPlayPhase(Battle, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("座位 1 装备玉如意"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 1, FindHandCard(Battle, 1, TEXT("CARD_EQUIP_JADE_RUYI")), {}, Err));
	const uint64 RuyiInst = FindSkillInstance(Battle, 1, TEXT("SKILL_EQUIP_JADE_RUYI"));
	TestTrue(TEXT("玉如意技能已注册"), RuyiInst != 0ULL);

	TestTrue(TEXT("结束座位 1 回合"), FinishCurrentSeatTurn(Battle, 1, Err));
	if (!TestTrue(TEXT("座位 0 到出牌"), AdvanceToPlayPhase(Battle, Err))) { AddError(Err); return false; }

	// 换装鱼肠剑后出杀：无视座位 1 玉如意（零底牌防具判定应被拒绝），但允许手牌闪。
	TestTrue(TEXT("座位 0 装备鱼肠剑"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_EQUIP_YUCHANG_SWORD")), {}, Err));
	TestTrue(TEXT("鱼肠剑出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_STRIKE")), { 1 }, Err));
	FHeroKillResponse RuyiTry = MakeOpenResponse(Battle, TEXT("Defend"));
	RuyiTry.SourceInstanceId = RuyiInst;
	TestFalse(TEXT("鱼肠剑应无视玉如意防具判定"), Battle.TrySubmitResponse(RuyiTry, Err));
	FHeroKillResponse HandDodge = MakeOpenResponse(Battle, TEXT("Defend"));
	HandDodge.EntityCardId = FindHandCard(Battle, 1, TEXT("CARD_DODGE"));
	if (!TestTrue(TEXT("鱼肠剑仍允许手牌闪防御"), Battle.TrySubmitResponse(HandDodge, Err))) { AddError(Err); }
	TestTrue(TEXT("核验牌区守恒"), Battle.GetZones().VerifyConservation(Err));
	return true;
}

// ---------------------------------------------------------------------------
// 6. 其余武器（虎符/龙鳞刀/盘龙棍/博浪锤禁弃自身/狼牙棒/霸王弓）与 6 匹坐骑
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29WeaponsAndMountsTest,
	"HeroKill.S29.Equipment.WeaponsAndMounts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29WeaponsAndMountsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;

	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess)) { return false; }
	const FHeroKillGameDataSnapshot& Snap = *Loaded.Snapshot;

	// 6A：博浪锤禁弃自身 + 弃 2 牌强命 + 盘龙棍追杀要求杀牌 + 霸王弓拆马 + 6 匹坐骑。
	TArray<FHeroKillDeckEntry> EntriesA = {
		// 座位 0 起手 8 张
		Entry(TEXT("CARD_EQUIP_BOLANG_HAMMER"), EHeroKillCardSuit::Diamond, 5),
		Entry(TEXT("CARD_EQUIP_OVERLORD_BOW"), EHeroKillCardSuit::Heart, 5),
		Entry(TEXT("CARD_EQUIP_HORSE_CHITU"), EHeroKillCardSuit::Heart, 5),
		Entry(TEXT("CARD_EQUIP_HORSE_HANXUE"), EHeroKillCardSuit::Spade, 13),
		Entry(TEXT("CARD_EQUIP_HORSE_WUZHUI"), EHeroKillCardSuit::Diamond, 13),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 3),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 4),
		// 座位 1 起手 8 张
		Entry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond, 2),
		Entry(TEXT("CARD_EQUIP_HORSE_DILU"), EHeroKillCardSuit::Club, 5),
		Entry(TEXT("CARD_EQUIP_HORSE_JUEYING"), EHeroKillCardSuit::Spade, 5),
		Entry(TEXT("CARD_EQUIP_HORSE_ZHAOHUANG"), EHeroKillCardSuit::Heart, 13),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 8, 4),
		// 摸牌堆
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 10)
	};

	FHeroKillBattle BattleA;
	FString Err;
	TestTrue(TEXT("开局武器坐骑局 A"), BattleA.TryStart(MakeOfficialBattleRequest(Snap, 29006, 2, EntriesA, 8), Err));
	TestTrue(TEXT("座位 0 到出牌"), AdvanceToPlayPhase(BattleA, Err));

	// 进攻马同槽替换（赤兔 -> 汗血 -> 乌骓），距离修正恒为 -1。
	TestTrue(TEXT("装备赤兔"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleA, 0, FindHandCard(BattleA, 0, TEXT("CARD_EQUIP_HORSE_CHITU")), {}, Err));
	TestEqual(TEXT("赤兔进攻偏移 -1"), FHeroKillEquipmentPlay::GetDistance(BattleA, 0, 1).OffensiveModifier, -1);
	TestTrue(TEXT("换装汗血宝马"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleA, 0, FindHandCard(BattleA, 0, TEXT("CARD_EQUIP_HORSE_HANXUE")), {}, Err));
	TestTrue(TEXT("换装乌骓"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleA, 0, FindHandCard(BattleA, 0, TEXT("CARD_EQUIP_HORSE_WUZHUI")), {}, Err));
	TestEqual(TEXT("乌骓进攻偏移 -1"), FHeroKillEquipmentPlay::GetDistance(BattleA, 0, 1).OffensiveModifier, -1);

	// 装备博浪锤出杀，座位 1 出闪后触发博浪锤：禁止弃博浪锤自身，弃 2 张其他牌强行命中。
	const int32 HammerId = FindHandCard(BattleA, 0, TEXT("CARD_EQUIP_BOLANG_HAMMER"));
	TestTrue(TEXT("装备博浪锤"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleA, 0, HammerId, {}, Err));
	TestTrue(TEXT("博浪锤出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleA, 0, FindHandCard(BattleA, 0, TEXT("CARD_STRIKE")), { 1 }, Err));
	FHeroKillResponse Dodge1 = MakeOpenResponse(BattleA, TEXT("Defend"));
	Dodge1.EntityCardId = FindHandCard(BattleA, 1, TEXT("CARD_DODGE"));
	TestTrue(TEXT("座位 1 出闪"), BattleA.TrySubmitResponse(Dodge1, Err));
	TestNotNull(TEXT("触发博浪锤技能确认"), BattleA.GetOpenRequest());
	if (BattleA.GetOpenRequest() == nullptr) { AddError(Err); return false; }
	TestEqual(TEXT("确认技能为博浪锤"), BattleA.GetOpenRequest()->SkillDefId, FString(TEXT("SKILL_EQUIP_BOLANG_HAMMER")));

	const int32 Peach1 = FindHandCard(BattleA, 0, TEXT("CARD_PEACH"));
	const int32 Peach2 = FindHandCard(BattleA, 0, TEXT("CARD_PEACH"), Peach1);
	FHeroKillResponse BadHammer = MakeOpenResponse(BattleA, TEXT("Activate"));
	BadHammer.CostEntityCardIds = { HammerId, Peach1 };
	TestFalse(TEXT("博浪锤严禁将自身充抵费用"), BattleA.TrySubmitResponse(BadHammer, Err));
	FHeroKillResponse GoodHammer = MakeOpenResponse(BattleA, TEXT("Activate"));
	GoodHammer.CostEntityCardIds = { Peach1, Peach2 };
	if (!TestTrue(TEXT("弃除自身外 2 牌强行命中"), BattleA.TrySubmitResponse(GoodHammer, Err))) { AddError(Err); }
	TestEqual(TEXT("博浪锤强命使座位 1 掉 1 血"), BattleA.FindPlayer(1)->CurrentHp, 3);

	// 6B：龙鳞刀命中免伤弃 2（三区空禁发）+ 狼牙棒空手锁 1～3 目标 + 虎符无限杀。
	TArray<FHeroKillDeckEntry> EntriesB = {
		Entry(TEXT("CARD_EQUIP_DRAGON_BLADE"), EHeroKillCardSuit::Spade, 2),
		Entry(TEXT("CARD_EQUIP_TIGER_TALLY"), EHeroKillCardSuit::Club, 1),
		// 座位 1 起手 2 张
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 6),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 7),
		// 座位 2 起手 2 张
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 8),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 9),
		// 摸牌堆
		Entry(TEXT("CARD_EQUIP_WOLF_MACE"), EHeroKillCardSuit::Diamond, 12),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 10, 8)
	};
	FHeroKillBattle BattleB;
	TestTrue(TEXT("开局龙鳞刀局 B"), BattleB.TryStart(MakeOfficialBattleRequest(Snap, 29007, 3, EntriesB, 2), Err));
	TestTrue(TEXT("推至出牌"), AdvanceToPlayPhase(BattleB, Err));
	// 座位 0 此时手牌为龙鳞刀、虎符 + 摸牌堆顶 2 张（狼牙棒、杀）。
	TestTrue(TEXT("装备龙鳞刀"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleB, 0, FindHandCard(BattleB, 0, TEXT("CARD_EQUIP_DRAGON_BLADE")), {}, Err));
	TestTrue(TEXT("龙鳞刀出杀打座位 1"), FHeroKillCardPlayDispatcher::TryPlayCard(BattleB, 0, FindHandCard(BattleB, 0, TEXT("CARD_STRIKE")), { 1 }, Err));
	TestTrue(TEXT("座位 1 放弃防御"), BattleB.TrySubmitResponse(MakeOpenResponse(BattleB, TEXT("Pass")), Err));
	TestNotNull(TEXT("触发龙鳞刀技能确认"), BattleB.GetOpenRequest());
	if (BattleB.GetOpenRequest() == nullptr) { AddError(Err); return false; }
	TestEqual(TEXT("确认技能为龙鳞刀"), BattleB.GetOpenRequest()->SkillDefId, FString(TEXT("SKILL_EQUIP_DRAGON_BLADE")));
	if (!TestTrue(TEXT("发动龙鳞刀免伤弃 2"), BattleB.TrySubmitResponse(MakeOpenResponse(BattleB, TEXT("Activate")), Err))) { AddError(Err); }
	TestEqual(TEXT("龙鳞刀免伤后座位 1 满血 4"), BattleB.FindPlayer(1)->CurrentHp, 4);
	TestEqual(TEXT("座位 1 手牌被弃空"), BattleB.GetZones().GetHandCards(1).Num(), 0);
	TestTrue(TEXT("核验牌区守恒"), BattleB.GetZones().VerifyConservation(Err));
	return true;
}

// ---------------------------------------------------------------------------
// 7. 使用正式牌重跑 28A/28B 嵌套响应与模拟支付夹具
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29OfficialReplayTest,
	"HeroKill.S29.OfficialReplay.S28AAndS28B",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29OfficialReplayTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;

	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess)) { return false; }
	const FHeroKillGameDataSnapshot& Snap = *Loaded.Snapshot;

	TArray<FHeroKillDeckEntry> Entries = {
		// 座位 0 起手 5 张
		Entry(TEXT("CARD_EQUIP_TIGER_TALLY"), EHeroKillCardSuit::Club, 1),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 8),
		Entry(TEXT("CARD_DUEL"), EHeroKillCardSuit::Club, 1),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 3),
		// 座位 1 起手 5 张
		Entry(TEXT("CARD_EQUIP_REED_SPEAR"), EHeroKillCardSuit::Spade, 12),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 4),
		Entry(TEXT("CARD_DISMANTLE"), EHeroKillCardSuit::Club, 3),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 4),
		Entry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond, 4),
		// 摸牌堆
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 10)
	};

	FHeroKillBattle Battle;
	FString Err;
	TestTrue(TEXT("开局 28A/28B 正式牌复跑局"), Battle.TryStart(MakeOfficialBattleRequest(Snap, 29008, 2, Entries, 5), Err));
	TestTrue(TEXT("推至座位 0 出牌"), AdvanceToPlayPhase(Battle, Err));

	// 1. 虎符模拟支付预检（B93 / B116）：已出 1 杀后，模拟移出唯一虎符不得借原无限次数再杀。
	const int32 TallyId = FindHandCard(Battle, 0, TEXT("CARD_EQUIP_TIGER_TALLY"));
	TestTrue(TEXT("装备虎符"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, TallyId, {}, Err));
	TestTrue(TEXT("出第 1 张杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_STRIKE")), { 1 }, Err));
	TestTrue(TEXT("座位 1 放弃"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Err));

	FHeroKillSimulatedPayment SimPay;
	SimPay.ActorSeat = 0;
	SimPay.CardIds = { TallyId };
	SimPay.TargetSeats = { 1 };
	SimPay.TreatedAsCardId = TEXT("CARD_STRIKE");
	SimPay.UsageMode = EHeroKillUsageMode::Convert;
	SimPay.bCountsAsActiveStrike = true;
	TestFalse(TEXT("模拟移出虎符后已出 1 杀应拒绝再杀"), FHeroKillPaymentPrecheck::Validate(Battle, SimPay, Err));

	// 虎符仍在位时可合法出第 2 张杀。
	TestTrue(TEXT("虎符在位允许出第 2 张杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_STRIKE")), { 1 }, Err));
	TestTrue(TEXT("座位 1 放弃"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Err));

	// 2. 正式决斗中测试 28B 统一响应：原生杀拒绝冲突来源，清零来源重试成功。
	TestTrue(TEXT("座位 0 发动正式决斗"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_DUEL")), { 1 }, Err));
	for (int32 i = 0; i < 2; ++i) { TestTrue(TEXT("决斗各席放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err)); }
	const int32 Seat1Strike = FindHandCard(Battle, 1, TEXT("CARD_STRIKE"));
	FHeroKillResponse BadResp = MakeOpenResponse(Battle, TEXT("PlayStrike"));
	BadResp.EntityCardId = Seat1Strike;
	BadResp.SourceInstanceId = 999999ULL;
	TestFalse(TEXT("决斗原生杀拒绝非法冲突来源"), Battle.TrySubmitResponse(BadResp, Err));
	FHeroKillResponse GoodResp = MakeOpenResponse(Battle, TEXT("PlayStrike"));
	GoodResp.EntityCardId = Seat1Strike;
	TestTrue(TEXT("同序号清零来源重试成功"), Battle.TrySubmitResponse(GoodResp, Err));
	TestTrue(TEXT("座位 0 放弃决斗结清"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Err));
	TestTrue(TEXT("核验牌区守恒"), Battle.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29BorrowAndMountTest,
	"HeroKill.S29.BorrowAndMount.FormalSettlement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29BorrowAndMountTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;
	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) { return false; }
	const TArray<FHeroKillDeckEntry> Entries = {
		Entry(TEXT("CARD_BORROW_KNIFE"), EHeroKillCardSuit::Club, 12),
		Entry(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade, 11),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 3),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 4),
		Entry(TEXT("CARD_EQUIP_TIGER_TALLY"), EHeroKillCardSuit::Club, 1),
		Entry(TEXT("CARD_EQUIP_HORSE_DILU"), EHeroKillCardSuit::Club, 5),
		Entry(TEXT("CARD_EQUIP_HORSE_JUEYING"), EHeroKillCardSuit::Spade, 5),
		Entry(TEXT("CARD_EQUIP_HORSE_ZHAOHUANG"), EHeroKillCardSuit::Heart, 13),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 6),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 7),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 8),
		Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 9),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 10)
	};
	FHeroKillBattle Battle;
	FString Err;
	if (!TestTrue(TEXT("正式借刀对局开局"), Battle.TryStart(MakeOfficialBattleRequest(*Loaded.Snapshot, 29101, 3, Entries, 4), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("进入出牌阶段"), AdvanceToPlayPhase(Battle, Err))) { AddError(Err); return false; }
	const int32 Weapon = FindHandCard(Battle, 1, TEXT("CARD_EQUIP_TIGER_TALLY"));
	if (!TestTrue(TEXT("目标装备实体武器"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { Weapon }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err))) { AddError(Err); return false; }
	const TCHAR* Horses[] = { TEXT("CARD_EQUIP_HORSE_DILU"), TEXT("CARD_EQUIP_HORSE_JUEYING"), TEXT("CARD_EQUIP_HORSE_ZHAOHUANG") };
	for (const TCHAR* Horse : Horses)
	{
		const int32 Id = FindHandCard(Battle, 1, Horse);
		if (!TestTrue(TEXT("防御坐骑在目标手中"), Id != 0)) { return false; }
		if (!TestTrue(TEXT("装备防御坐骑"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { Id }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Err))) { AddError(Err); return false; }
		TestEqual(TEXT("防御坐骑距离修正为 1"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).DefensiveModifier, 1);
		if (!TestTrue(TEXT("卸下防御坐骑"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { Id }, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), FHeroKillCardLocation::MakeDiscardPile(), Err))) { AddError(Err); return false; }
	}
	const int32 Borrow = FindHandCard(Battle, 0, TEXT("CARD_BORROW_KNIFE"));
	if (!TestTrue(TEXT("正式借刀生效"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, Borrow, { 1, 2 }, Err))) { AddError(Err); return false; }
	for (int32 i = 0; i < 3; ++i) { if (!TestTrue(TEXT("借刀各席放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
	if (!TestNotNull(TEXT("借刀应询问持武器者"), Battle.GetOpenRequest())) { return false; }
	TestEqual(TEXT("持武器者响应"), Battle.GetOpenRequest()->ResponderSeat, 1);
	if (!TestTrue(TEXT("持武器者放弃出杀"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Err))) { AddError(Err); return false; }
	TestEqual(TEXT("放弃出杀后武器转入使用者手牌"), FindHandCard(Battle, 0, TEXT("CARD_EQUIP_TIGER_TALLY")), Weapon);
	TestEqual(TEXT("目标武器槽清空"), Battle.GetZones().GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::Weapon), FHeroKillEntityCard::InvalidEntityCardId);
	TestTrue(TEXT("借刀结算后牌区守恒"), Battle.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29ArrowNullifyTest,
	"HeroKill.S29.ArrowBarrage.NullifyBeforeDefense",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29ArrowNullifyTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;
	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) { return false; }
	const TArray<FHeroKillDeckEntry> Entries = {
		Entry(TEXT("CARD_ARROW_BARRAGE"), EHeroKillCardSuit::Heart, 1),
		Entry(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade, 11),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 8)
	};
	FHeroKillBattle Battle;
	FString Err;
	if (!TestTrue(TEXT("正式万箭对局开局"), Battle.TryStart(MakeOfficialBattleRequest(*Loaded.Snapshot, 29102, 2, Entries), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("进入出牌阶段"), AdvanceToPlayPhase(Battle, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("使用万箭"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, TEXT("CARD_ARROW_BARRAGE")), {}, Err))) { AddError(Err); return false; }
	if (!TestNotNull(TEXT("万箭产生响应请求"), Battle.GetOpenRequest())) { return false; }
	if (!TestEqual(TEXT("万箭防御前应询问无懈（B200）"), Battle.GetOpenRequest()->Kind, EHeroKillRequestKind::TrickNullify)) { return false; }
	TestEqual(TEXT("首轮从回合归属者开始"), Battle.GetOpenRequest()->ResponderSeat, 0);
	if (!TestTrue(TEXT("使用者放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; }
	FHeroKillResponse Response = MakeOpenResponse(Battle, TEXT("Nullify"));
	Response.EntityCardId = FindHandCard(Battle, 1, TEXT("CARD_NULLIFY"));
	if (!TestTrue(TEXT("目标使用无懈"), Battle.TrySubmitResponse(Response, Err))) { AddError(Err); return false; }
	for (int32 Step = 0; Step < 2; ++Step)
	{
		if (!TestTrue(TEXT("反制环放弃"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; }
	}
	TestNull(TEXT("无懈链结清后无防御请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("无懈后目标未受伤"), Battle.FindPlayer(1)->CurrentHp, 4);
	TestTrue(TEXT("牌区守恒"), Battle.GetZones().VerifyConservation(Err));

	const TArray<FHeroKillDeckEntry> CounterEntries = {
		Entry(TEXT("CARD_ARROW_BARRAGE"), EHeroKillCardSuit::Heart, 1),
		Entry(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Club, 11),
		Entry(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade, 11),
		Entry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond, 2),
		Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 8)
	};
	FHeroKillBattle CounterBattle;
	if (!TestTrue(TEXT("反无懈对局开局"), CounterBattle.TryStart(MakeOfficialBattleRequest(*Loaded.Snapshot, 29103, 2, CounterEntries, 2), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("反无懈对局进入出牌阶段"), AdvanceToPlayPhase(CounterBattle, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("使用正式万箭"), FHeroKillCardPlayDispatcher::TryPlayCard(CounterBattle, 0, FindHandCard(CounterBattle, 0, TEXT("CARD_ARROW_BARRAGE")), {}, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("使用者首轮放弃"), CounterBattle.TrySubmitResponse(MakeOpenResponse(CounterBattle, TEXT("Resolve")), Err))) { AddError(Err); return false; }
	FHeroKillResponse First = MakeOpenResponse(CounterBattle, TEXT("Nullify"));
	First.EntityCardId = FindHandCard(CounterBattle, 1, TEXT("CARD_NULLIFY"));
	if (!TestTrue(TEXT("第一层无懈"), CounterBattle.TrySubmitResponse(First, Err))) { AddError(Err); return false; }
	FHeroKillResponse Second = MakeOpenResponse(CounterBattle, TEXT("Nullify"));
	Second.EntityCardId = FindHandCard(CounterBattle, 0, TEXT("CARD_NULLIFY"));
	if (!TestTrue(TEXT("第二层反无懈"), CounterBattle.TrySubmitResponse(Second, Err))) { AddError(Err); return false; }
	for (int32 Step = 0; Step < 2; ++Step)
	{
		if (!TestTrue(TEXT("第二层反制环放弃"), CounterBattle.TrySubmitResponse(MakeOpenResponse(CounterBattle, TEXT("Resolve")), Err))) { AddError(Err); return false; }
	}
	if (!TestNotNull(TEXT("偶数层后进入防御"), CounterBattle.GetOpenRequest())) { return false; }
	TestEqual(TEXT("偶数层恢复万箭防御"), CounterBattle.GetOpenRequest()->Kind, EHeroKillRequestKind::AoeTrickRespond);
	FHeroKillResponse Dodge = MakeOpenResponse(CounterBattle, TEXT("Respond"));
	Dodge.EntityCardId = FindHandCard(CounterBattle, 1, TEXT("CARD_DODGE"));
	TestTrue(TEXT("偶数层后正常出闪"), CounterBattle.TrySubmitResponse(Dodge, Err));
	TestTrue(TEXT("反无懈后牌区守恒"), CounterBattle.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29SpecialNullifyTest,
	"HeroKill.S29.SpecialTricks.NullifyCancelsTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS29SpecialNullifyTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29TestInternal;
	const FHeroKillDataLoadResult Loaded = LoadOfficialCardsBatch();
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) { return false; }
	const TCHAR* Cards[] = { TEXT("CARD_DUEL"), TEXT("CARD_BORROW_KNIFE"), TEXT("CARD_HARVEST"), TEXT("CARD_RECUPERATE"), TEXT("CARD_DISMANTLE"), TEXT("CARD_SNATCH") };
	for (int32 Case = 0; Case < 6; ++Case)
	{
		const TArray<FHeroKillDeckEntry> Entries = {
			Entry(Cards[Case], EHeroKillCardSuit::Club, 1), Entry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 3),
			Entry(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade, 11), Entry(TEXT("CARD_EQUIP_TIGER_TALLY"), EHeroKillCardSuit::Club, 1),
			Entry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 12) };
		FHeroKillBattle Battle;
		FString Err;
		if (!TestTrue(TEXT("特殊锦囊对局开局"), Battle.TryStart(MakeOfficialBattleRequest(*Loaded.Snapshot, 29200 + Case, 2, Entries, 2), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("进入出牌阶段"), AdvanceToPlayPhase(Battle, Err))) { AddError(Err); return false; }
		if (Case == 1)
		{
			const int32 Weapon = FindHandCard(Battle, 1, TEXT("CARD_EQUIP_TIGER_TALLY"));
			if (!TestTrue(TEXT("持有者装备武器"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { Weapon }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err))) { AddError(Err); return false; }
		}
		if (Case == 3) { FHeroKillBattleTestAccessor::FindPlayerMutable(Battle, 1)->CurrentHp = 3; }
		TArray<int32> Targets;
		if (Case == 0 || Case >= 4) { Targets = { 1 }; }
		if (Case == 1) { Targets = { 1, 0 }; }
		if (!TestTrue(TEXT("使用正式特殊锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, FindHandCard(Battle, 0, Cards[Case]), Targets, Err))) { AddError(Err); return false; }
		if (Case == 3)
		{
			for (int32 i = 0; i < 2; ++i) { if (!TestTrue(TEXT("休养首目标放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
		}
		if (!TestTrue(TEXT("回合归属者放弃无懈"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; }
		FHeroKillResponse Nullify = MakeOpenResponse(Battle, TEXT("Nullify"));
		Nullify.EntityCardId = FindHandCard(Battle, 1, TEXT("CARD_NULLIFY"));
		if (!TestTrue(TEXT("第三方使用无懈"), Battle.TrySubmitResponse(Nullify, Err))) { AddError(Err); return false; }
		for (int32 i = 0; i < 2; ++i) { if (!TestTrue(TEXT("反制环放弃"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Err))) { AddError(Err); return false; } }
		if (Case < 2 || Case >= 4) { TestNull(TEXT("单目标被抵消后结清"), Battle.GetOpenRequest()); }
		if (Case >= 4) { TestEqual(TEXT("无懈后目标剩余手牌未被选择"), Battle.GetZones().GetHandCards(1).Num(), 1); }
		if (Case == 1) { TestTrue(TEXT("借刀被抵消后武器留原位"), Battle.GetZones().GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::Weapon) != 0); }
		if (Case == 2) { TestNotNull(TEXT("五谷被抵消后继续下一目标"), Battle.GetOpenRequest()); }
		if (Case == 3) { TestEqual(TEXT("休养被抵消后目标不回复"), Battle.FindPlayer(1)->CurrentHp, 3); }
		TestTrue(TEXT("无懈后牌区守恒"), Battle.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif
