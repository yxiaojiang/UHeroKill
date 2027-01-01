// 职责：恢复旧聚合用例 HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal 原名与完整断言，对接统一战斗内核与盲选令牌。
// 依赖：HeroKillData、统一内核及 UE 自动化。只在编辑器测试中构造对局。
#include "HeroKillS29OfficialData.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29Legacy
{
	using R = EHKFlowRequestKind;
	constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	FHeroKillDeckEntry MakeEntry(const TCHAR* CardId, EHeroKillCardSuit Suit, int32 Rank, int32 Count = 1)
	{
		FHeroKillDeckEntry Entry;
		Entry.CardId = CardId;
		Entry.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(Rank, Entry.Rank);
		Entry.Count = Count;
		return Entry;
	}

	int32 FindHandCard(const FHKBattleFlowKernel& K, int32 Seat, const TCHAR* CardId)
	{
		for (int32 Id : K.GetZones().GetHandCards(Seat))
		{
			const auto* Card = K.GetZones().FindEntityCard(Id);
			if (Card && Card->CardId == CardId) return Id;
		}
		return FHeroKillEntityCard::InvalidEntityCardId;
	}

	FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, int32 CardId = 0, uint64 Token = 0)
	{
		const auto& Req = K.GetOpenRequest();
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = Req.BattleId;
		Sub.RequestSeq = Req.RequestSeq;
		Sub.ResponderSeat = Req.ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = CardId != 0 || Token != 0;
		Sub.ChosenEntityCardId = CardId;
		Sub.ChosenToken = Token;
		return Sub;
	}

	FHKTrickActionInput MakeTrick(int32 Actor, EHKTrickKind Kind, const TCHAR* CardId, int32 Entity,
		const TArray<int32>& Targets, int32 Amount)
	{
		FHKTrickActionInput In;
		In.ActorSeat = Actor;
		In.Kind = Kind;
		In.EffectiveCardId = CardId;
		In.BackingCardIds = {Entity};
		In.TargetSeats = Targets;
		In.Amount = Amount;
		return In;
	}

	uint64 FindHandToken(const FHKBattleFlowKernel& K)
	{
		for (const auto& Opt : K.GetOpenRequest().Options)
		{
			if (Opt.Zone == EHeroKillCardZone::Hand) return Opt.OpaqueToken;
		}
		return 0ULL;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS29BasicAndSingleTricksTest,
	"HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal",
	HeroKillS29Legacy::Flags)

bool FHeroKillS29BasicAndSingleTricksTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29Legacy;

	const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
		FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), HeroKillS29OfficialData::OfficialRequest());
	if (!TestTrue(TEXT("加载正式牌库"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) return false;
	const FHeroKillGameDataSnapshot& Snap = *Loaded.Snapshot;

	// 与 0ea266e 保持相同的三席各五张起手与牌堆顶（釜底、无懈），按当前内核逐轮发牌顺序交错排布。
	const TArray<FHeroKillDeckEntry> Seat0 = {
		MakeEntry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7),
		MakeEntry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart, 2),
		MakeEntry(TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 3),
		MakeEntry(TEXT("CARD_EX_NIHILO"), EHeroKillCardSuit::Heart, 7),
		MakeEntry(TEXT("CARD_SNATCH"), EHeroKillCardSuit::Spade, 3)
	};
	const TArray<FHeroKillDeckEntry> Seat1 = {
		MakeEntry(TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond, 2),
		MakeEntry(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade, 11),
		MakeEntry(TEXT("CARD_DISMANTLE"), EHeroKillCardSuit::Club, 3),
		MakeEntry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 8),
		MakeEntry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 9)
	};
	const TArray<FHeroKillDeckEntry> Seat2 = {
		MakeEntry(TEXT("CARD_DISMANTLE"), EHeroKillCardSuit::Spade, 4),
		MakeEntry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10),
		MakeEntry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond, 6),
		MakeEntry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond, 7),
		MakeEntry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond, 8)
	};

	FHKBattleFlowStartConfig Config;
	Config.BattleId = Config.BattleSeed = 29001;
	Config.RuleSetId = Snap.RuleSetId;
	Config.ContentVersion = Snap.ContentVersion;
	Config.FirstActiveSeat = 0;
	Config.OpeningCardsPerSeat = 5;
	Config.bStartInPlayPhase = false;
	Config.Deck = Snap.DecksById.FindChecked(TEXT("DECK_OFFICIAL_106_V1"));
	Config.Deck.bShuffle = false;
	Config.Deck.Entries.Reset();
	for (int32 Round = 0; Round < 5; ++Round)
	{
		Config.Deck.Entries.Add(Seat0[Round]);
		Config.Deck.Entries.Add(Seat1[Round]);
		Config.Deck.Entries.Add(Seat2[Round]);
	}
	Config.Deck.Entries.Add(MakeEntry(TEXT("CARD_DISMANTLE"), EHeroKillCardSuit::Heart, 12));
	Config.Deck.Entries.Add(MakeEntry(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Club, 12));
	Config.Deck.Entries.Add(MakeEntry(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 8, 6));
	Config.Deck.ExpectedTotalCount = 23;
	for (const TCHAR* Id : {TEXT("CARD_STRIKE"), TEXT("CARD_DODGE"), TEXT("CARD_PEACH"),
		TEXT("CARD_DISMANTLE"), TEXT("CARD_SNATCH"), TEXT("CARD_EX_NIHILO"), TEXT("CARD_NULLIFY")})
	{
		Config.LoadoutCatalog.CardsById.Add(Id, Snap.CardsById.FindChecked(Id));
	}
	for (int32 Seat = 0; Seat < 3; ++Seat)
	{
		auto& Player = Config.Seats.AddDefaulted_GetRef();
		Player.Seat = Seat;
		Player.bIsHuman = Seat == 0;
		Player.Faction = Seat == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		Player.InitialHp = Player.MaxHp = 4;
	}

	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("开局 3 人正式牌局"), K.TryStart(Config, Err))) { AddError(Err); return false; }
	for (int32 Guard = 0; Guard < 6 && K.GetPhase() != EHeroKillTurnPhase::Play; ++Guard)
	{
		if (!TestTrue(TEXT("推进至出牌阶段"), K.TryAdvancePhase(Err))) { AddError(Err); return false; }
	}
	if (!TestEqual(TEXT("当前为出牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Play)) return false;

	// 非法：主动出闪、主动出无懈、满血用药均须持有真实实体并拒绝。
	const int32 Dodge0 = FindHandCard(K, 0, TEXT("CARD_DODGE"));
	const int32 Nullify0 = FindHandCard(K, 0, TEXT("CARD_NULLIFY"));
	const int32 Peach0 = FindHandCard(K, 0, TEXT("CARD_PEACH"));
	if (!TestTrue(TEXT("席 0 持有闪、无懈、药实体"), Dodge0 > 0 && Nullify0 > 0 && Peach0 > 0)) return false;
	uint64 Root = 0;
	FHKStrikeActionInput FakeStrike;
	FakeStrike.AttackerSeat = 0;
	FakeStrike.TargetSeats = {1};
	FakeStrike.EffectiveCardId = TEXT("CARD_DODGE");
	FakeStrike.BackingCardIds = {Dodge0};
	TestFalse(TEXT("禁止出牌阶段主动出闪"), K.TryBeginStrike(FakeStrike, Root, Err));
	TestFalse(TEXT("禁止出牌阶段主动出无懈"), K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDraw, TEXT("CARD_NULLIFY"), Nullify0, {}, 1), Root, Err));
	TestFalse(TEXT("满血禁止用药"), K.TryPlayPeachCard(0, Peach0, {0}, Err));

	// 合法：无中生有首问回合归属者，被座位 1 无懈抵消（不摸牌，手牌减 1）。
	const int32 HandBeforeEx = K.GetZones().GetHandCards(0).Num();
	const int32 Ex0 = FindHandCard(K, 0, TEXT("CARD_EX_NIHILO"));
	const int32 Nullify1 = FindHandCard(K, 1, TEXT("CARD_NULLIFY"));
	if (!TestTrue(TEXT("发动无中生有"), Ex0 > 0 && Nullify1 > 0
		&& K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDraw, TEXT("CARD_EX_NIHILO"), Ex0, {}, 2), Root, Err)))
	{
		AddError(Err);
		return false;
	}
	TestTrue(TEXT("挂起无懈请求"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == R::NullifyRespond);
	TestEqual(TEXT("无中首问回合归属者"), K.GetOpenRequest().ResponderSeat, 0);
	TestTrue(TEXT("使用者首轮放弃无懈"), K.SubmitDecision(Reply(K), Err));
	TestTrue(TEXT("座位 1 无懈抵消无中"), K.SubmitDecision(Reply(K, Nullify1), Err));
	for (int32 i = 0; i < 3; ++i)
	{
		if (!TestTrue(TEXT("无中反制环放弃"), K.SubmitDecision(Reply(K), Err))) { AddError(Err); return false; }
	}
	TestEqual(TEXT("无中被抵消后座位 0 手牌应减 1"), K.GetZones().GetHandCards(0).Num(), HandBeforeEx - 1);

	// 合法：探囊取物（距离 1）用盲选令牌偷座位 1 暗手牌，手牌净数不变。
	const int32 HandBeforeSnatch = K.GetZones().GetHandCards(0).Num();
	const int32 Snatch0 = FindHandCard(K, 0, TEXT("CARD_SNATCH"));
	if (!TestTrue(TEXT("发动探囊取物"), Snatch0 > 0
		&& K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, TEXT("CARD_SNATCH"), Snatch0, {1}, 1), Root, Err)))
	{
		AddError(Err);
		return false;
	}
	for (int32 i = 0; i < 3; ++i)
	{
		if (!TestTrue(TEXT("探囊无懈环放弃"), K.SubmitDecision(Reply(K), Err))) { AddError(Err); return false; }
	}
	const uint64 StealTok = FindHandToken(K);
	TestTrue(TEXT("盲选偷取座位 1 手牌"), StealTok != 0ULL && K.SubmitDecision(Reply(K, 0, StealTok), Err));
	TestEqual(TEXT("探囊后手牌数不变（消耗1得1）"), K.GetZones().GetHandCards(0).Num(), HandBeforeSnatch);

	// 合法：釜底抽薪（无距离限制）用盲选令牌拆座位 2 暗手牌，席 2 手牌减 1。
	const int32 Seat2HandBefore = K.GetZones().GetHandCards(2).Num();
	const int32 Dism0 = FindHandCard(K, 0, TEXT("CARD_DISMANTLE"));
	if (!TestTrue(TEXT("发动釜底抽薪"), Dism0 > 0
		&& K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, TEXT("CARD_DISMANTLE"), Dism0, {2}, 1), Root, Err)))
	{
		AddError(Err);
		return false;
	}
	for (int32 i = 0; i < 3; ++i)
	{
		if (!TestTrue(TEXT("釜底无懈环放弃"), K.SubmitDecision(Reply(K), Err))) { AddError(Err); return false; }
	}
	const uint64 DismTok = FindHandToken(K);
	TestTrue(TEXT("盲选弃置座位 2 手牌"), DismTok != 0ULL && K.SubmitDecision(Reply(K, 0, DismTok), Err));
	TestEqual(TEXT("座位 2 手牌减 1"), K.GetZones().GetHandCards(2).Num(), Seat2HandBefore - 1);

	// 合法：杀命中后席 1 体力降为 3 且牌区守恒。
	const int32 Strike0 = FindHandCard(K, 0, TEXT("CARD_STRIKE"));
	FHKStrikeActionInput StrikeIn;
	StrikeIn.AttackerSeat = 0;
	StrikeIn.TargetSeats = {1};
	StrikeIn.EffectiveCardId = TEXT("CARD_STRIKE");
	StrikeIn.BackingCardIds = {Strike0};
	TestTrue(TEXT("座位 0 对座位 1 出杀"), Strike0 > 0 && K.TryBeginStrike(StrikeIn, Root, Err));
	TestTrue(TEXT("座位 1 放弃防御受 1 伤"), K.SubmitDecision(Reply(K), Err));
	TestEqual(TEXT("座位 1 体力降为 3"), K.FindPlayer(1)->CurrentHp, 3);
	TestTrue(TEXT("核验牌区守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif
