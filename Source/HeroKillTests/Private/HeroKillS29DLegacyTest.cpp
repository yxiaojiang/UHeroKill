// 职责：恢复 Step 29D 要求的两个 0ea266e 旧原名回归用例（ImprisonAndLightning 与 DefaultJudgmentAndNullify）。
// 依赖：HeroKillData、统一战斗内核与 UE 自动化。仅在编辑器测试中运行。
#include "HeroKillS29OfficialData.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29DLegacy
{
	constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* Strike = TEXT("CARD_STRIKE");
	const TCHAR* Peach = TEXT("CARD_PEACH");
	const TCHAR* Imprison = TEXT("CARD_IMPRISON");
	const TCHAR* Lightning = TEXT("CARD_LIGHTNING");

	struct FDeckItem
	{
		const TCHAR* CardId;
		EHeroKillCardSuit Suit;
		int32 Rank;
		int32 Count = 1;
	};

	bool StartExactDeck(FHKBattleFlowKernel& K, uint64 Seed, int32 Seats, int32 OpeningPerSeat,
		const TArray<FDeckItem>& Items, FString& OutErr)
	{
		const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
			FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), HeroKillS29OfficialData::OfficialRequest());
		if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid()) { OutErr = TEXT("正式四表加载失败"); return false; }
		const auto& Snap = *Loaded.Snapshot;
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Cfg.BattleSeed = Seed;
		Cfg.RuleSetId = Snap.RuleSetId;
		Cfg.ContentVersion = Snap.ContentVersion;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningPerSeat;
		Cfg.bStartInPlayPhase = false;
		Cfg.Deck = Snap.DecksById.FindChecked(TEXT("DECK_OFFICIAL_106_V1"));
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.Entries.Reset();
		int32 Total = 0;
		for (const FDeckItem& It : Items)
		{
			auto& Entry = Cfg.Deck.Entries.AddDefaulted_GetRef();
			Entry.CardId = It.CardId;
			Entry.Suit = It.Suit;
			if (!FHeroKillCardRank::TryCreatePhysical(It.Rank, Entry.Rank)) { OutErr = TEXT("测试牌点数非法"); return false; }
			Entry.Count = It.Count;
			Total += It.Count;
			Cfg.LoadoutCatalog.CardsById.Add(It.CardId, Snap.CardsById.FindChecked(It.CardId));
		}
		Cfg.Deck.ExpectedTotalCount = Total;
		Cfg.LoadoutCatalog.CardsById.Add(TEXT("CARD_NULLIFY"), Snap.CardsById.FindChecked(TEXT("CARD_NULLIFY")));
		for (int32 S = 0; S < Seats; ++S)
		{
			auto& P = Cfg.Seats.AddDefaulted_GetRef();
			P.Seat = S;
			P.bIsHuman = S == 0;
			P.Faction = S == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			P.InitialHp = P.MaxHp = 4;
		}
		return K.TryStart(Cfg, OutErr);
	}

	int32 FindHand(const FHKBattleFlowKernel& K, int32 Seat, const TCHAR* CardId, int32 ExcludeId = 0)
	{
		for (int32 Id : K.GetZones().GetHandCards(Seat))
		{
			const auto* C = K.GetZones().FindEntityCard(Id);
			if (C && C->CardId == CardId && Id != ExcludeId) return Id;
		}
		return FHeroKillEntityCard::InvalidEntityCardId;
	}

	bool DeclineAll(FHKBattleFlowKernel& K, FString& Err)
	{
		while (K.HasOpenRequest())
		{
			const auto& Req = K.GetOpenRequest();
			FHKFlowDecisionSubmission Sub;
			Sub.BattleId = Req.BattleId;
			Sub.RequestSeq = Req.RequestSeq;
			Sub.ResponderSeat = Req.ResponderSeat;
			Sub.Kind = K.GetOpenFlowRequestKind();
			Sub.bAccept = false;
			if (!K.SubmitDecision(Sub, Err)) return false;
		}
		return true;
	}

	bool AdvanceToPlay(FHKBattleFlowKernel& K, FString& Err)
	{
		for (int32 Guard = 0; Guard < 12 && K.GetPhase() != EHeroKillTurnPhase::Play; ++Guard)
		{
			if (!DeclineAll(K, Err) || !K.TryAdvancePhase(Err)) return false;
		}
		return DeclineAll(K, Err) && K.GetPhase() == EHeroKillTurnPhase::Play;
	}

	bool FinishTurn(FHKBattleFlowKernel& K, int32 Seat, FString& Err)
	{
		if (K.GetPhase() == EHeroKillTurnPhase::Play && !K.TryEndPlay(Seat, Err)) return false;
		for (int32 Guard = 0; Guard < 12 && K.GetTurnOwnerSeat() == Seat; ++Guard)
		{
			if (!DeclineAll(K, Err)) return false;
			if (K.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Excess = K.GetZones().GetHandCards(Seat).Num() - K.GetHandLimit(Seat);
				if (Excess > 0)
				{
					TArray<int32> Drops;
					const auto& Hand = K.GetZones().GetHandCards(Seat);
					for (int32 i = 0; i < Excess; ++i) Drops.Add(Hand[i]);
					if (!K.TryDiscardForTurn(Seat, Drops, Err)) return false;
					continue;
				}
			}
			if (!K.TryAdvancePhase(Err)) return false;
		}
		return DeclineAll(K, Err) && K.GetTurnOwnerSeat() != Seat;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DelayedTricksLegacyTest,
	"HeroKill.S29.DelayedTricks.ImprisonAndLightning", HeroKillS29DLegacy::Flags)
bool FHeroKillS29DelayedTricksLegacyTest::RunTest(const FString&)
{
	using namespace HeroKillS29DLegacy;
	FString Err;

	// 场景 A：默认路径（无开关）画地非红桃跳过出牌 + 同名禁重 + 自身禁放 + 雷黑桃 5 炸 3 点无来源伤。
	// 按两席逐轮发牌：席 0 起手（画地1、画地2、雷），席 1 起手（杀×3）。
	const TArray<FDeckItem> DeckA = {
		{Imprison, EHeroKillCardSuit::Spade, 6}, {Strike, EHeroKillCardSuit::Club, 3},
		{Imprison, EHeroKillCardSuit::Club, 6}, {Strike, EHeroKillCardSuit::Club, 4},
		{Lightning, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 5},
		// 摸牌堆：席 0 摸 2 → 席 1 判画地翻黑桃 5（非红桃）→ 席 1 摸 2 → 席 0 判雷翻黑桃 5（2..9 炸 3）
		{Strike, EHeroKillCardSuit::Diamond, 7, 2},
		{Strike, EHeroKillCardSuit::Spade, 5},
		{Strike, EHeroKillCardSuit::Heart, 10, 2},
		{Strike, EHeroKillCardSuit::Spade, 5},
		{Strike, EHeroKillCardSuit::Heart, 10, 6}
	};
	FHKBattleFlowKernel KA;
	if (!TestTrue(TEXT("开局延时局 A"), StartExactDeck(KA, 29003, 2, 3, DeckA, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("推进至席 0 出牌"), AdvanceToPlay(KA, Err))) { AddError(Err); return false; }
	const int32 Imp1 = FindHand(KA, 0, Imprison);
	const int32 Imp2 = FindHand(KA, 0, Imprison, Imp1);
	const int32 Light0 = FindHand(KA, 0, Lightning);
	if (!TestTrue(TEXT("起手实体齐全"), Imp1 > 0 && Imp2 > 0 && Light0 > 0)) return false;

	TestFalse(TEXT("画地为牢禁止对自己放置"), KA.TryPlaceDelayedTrick(0, 0, Imp1, Imprison, false, Err));
	TestTrue(TEXT("席 0 对席 1 放画地"), KA.TryPlaceDelayedTrick(0, 1, Imp1, Imprison, false, Err));
	TestFalse(TEXT("同名画地禁止重复放置"), KA.TryPlaceDelayedTrick(0, 1, Imp2, Imprison, false, Err));
	TestTrue(TEXT("席 0 对自己放手捧雷"), KA.TryPlaceDelayedTrick(0, 0, Light0, Lightning, true, Err));

	if (!TestTrue(TEXT("结束席 0 回合"), FinishTurn(KA, 0, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("轮到席 1"), KA.GetTurnOwnerSeat(), 1);
	TestTrue(TEXT("进入席 1 判定阶段自然触发画地"), KA.TryAdvancePhase(Err));
	TestEqual(TEXT("默认路径产生画地无懈询问"), KA.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
	int32 ImpAsked = 0;
	while (KA.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
	{
		const auto& Req = KA.GetOpenRequest();
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = Req.BattleId; Sub.RequestSeq = Req.RequestSeq;
		Sub.ResponderSeat = Req.ResponderSeat; Sub.Kind = KA.GetOpenFlowRequestKind(); Sub.bAccept = false;
		if (!TestTrue(TEXT("画地无懈环放弃"), KA.SubmitDecision(Sub, Err))) { AddError(Err); return false; }
		++ImpAsked;
	}
	TestEqual(TEXT("画地两席均被询问无懈"), ImpAsked, 2);
	TestTrue(TEXT("进入席 1 摸牌阶段"), KA.TryAdvancePhase(Err));
	TestEqual(TEXT("席 1 处于摸牌阶段"), KA.GetPhase(), EHeroKillTurnPhase::Draw);
	TestTrue(TEXT("跳过出牌直接进入弃牌阶段"), KA.TryAdvancePhase(Err));
	TestEqual(TEXT("席 1 跳过出牌进入弃牌阶段"), KA.GetPhase(), EHeroKillTurnPhase::Discard);

	if (!TestTrue(TEXT("结束席 1 回合"), FinishTurn(KA, 1, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("回到席 0"), KA.GetTurnOwnerSeat(), 0);
	TestTrue(TEXT("进入席 0 判定阶段自然触发雷"), KA.TryAdvancePhase(Err));
	TestEqual(TEXT("默认路径产生雷无懈询问"), KA.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
	int32 LightAsked = 0;
	while (KA.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
	{
		const auto& Req = KA.GetOpenRequest();
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = Req.BattleId; Sub.RequestSeq = Req.RequestSeq;
		Sub.ResponderSeat = Req.ResponderSeat; Sub.Kind = KA.GetOpenFlowRequestKind(); Sub.bAccept = false;
		if (!TestTrue(TEXT("雷无懈环放弃"), KA.SubmitDecision(Sub, Err))) { AddError(Err); return false; }
		++LightAsked;
	}
	TestEqual(TEXT("雷两席均被询问无懈"), LightAsked, 2);
	TestEqual(TEXT("黑桃 5 造成 3 点无来源雷伤"), KA.FindPlayer(0)->CurrentHp, 1);
	TestTrue(TEXT("雷爆后弃置且判定区清空"), KA.GetZones().GetJudgmentCards(0).IsEmpty()
		&& KA.GetZones().GetDiscardPile().Contains(Light0));
	TestTrue(TEXT("核验局 A 守恒"), KA.GetZones().VerifyConservation(Err));

	// 场景 B：两人均挂手捧雷，翻红桃 10 不炸且无合法接收者 → 留回原席判定区停判不循环。
	const TArray<FDeckItem> DeckB = {
		{Lightning, EHeroKillCardSuit::Spade, 1}, {Lightning, EHeroKillCardSuit::Heart, 12},
		{Strike, EHeroKillCardSuit::Heart, 10, 12}
	};
	FHKBattleFlowKernel KB;
	if (!TestTrue(TEXT("开局防死循环局 B"), StartExactDeck(KB, 29004, 2, 1, DeckB, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("席 0 到出牌"), AdvanceToPlay(KB, Err))) { AddError(Err); return false; }
	const int32 L0 = FindHand(KB, 0, Lightning);
	TestTrue(TEXT("席 0 挂雷"), KB.TryPlaceDelayedTrick(0, 0, L0, Lightning, true, Err));
	if (!TestTrue(TEXT("结束席 0 回合"), FinishTurn(KB, 0, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("席 1 到出牌"), AdvanceToPlay(KB, Err))) { AddError(Err); return false; }
	const int32 L1 = FindHand(KB, 1, Lightning);
	TestTrue(TEXT("席 1 挂第二张雷"), KB.TryPlaceDelayedTrick(1, 1, L1, Lightning, true, Err));
	if (!TestTrue(TEXT("结束席 1 回合"), FinishTurn(KB, 1, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("席 0 判雷不炸且无合法接收者"), KB.TryAdvancePhase(Err));
	if (!TestTrue(TEXT("雷无懈环放弃"), DeclineAll(KB, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("雷留回席 0 判定区"), KB.GetZones().GetJudgmentCards(0).Num(), 1);
	TestTrue(TEXT("留回原席且无开放请求无循环"), KB.GetZones().GetJudgmentCards(0).Contains(L0) && !KB.HasOpenRequest());
	TestEqual(TEXT("停留在正常判定阶段"), KB.GetPhase(), EHeroKillTurnPhase::Judgment);
	TestTrue(TEXT("核验局 B 守恒"), KB.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DefaultLightningLegacyTest,
	"HeroKill.S29.Lightning.DefaultJudgmentAndNullify", HeroKillS29DLegacy::Flags)
bool FHeroKillS29DefaultLightningLegacyTest::RunTest(const FString&)
{
	using namespace HeroKillS29DLegacy;
	FString Err;
	// 严格对应 0ea266e DefaultJudgmentAndNullify：两席各 1 张起手（席 0 雷，席 1 药），
	// 席 0 摸 2（♥10），席 1 摸 2（♥10），席 0 判雷翻 ♠5 炸 3 点。
	const TArray<FDeckItem> Deck = {
		{Lightning, EHeroKillCardSuit::Spade, 1}, {Peach, EHeroKillCardSuit::Heart, 3},
		{Strike, EHeroKillCardSuit::Heart, 10, 4},
		{Strike, EHeroKillCardSuit::Spade, 5},
		{Strike, EHeroKillCardSuit::Heart, 11, 6}
	};
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("默认对局开局"), StartExactDeck(K, 29211, 2, 1, Deck, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("席 0 进入出牌"), AdvanceToPlay(K, Err))) { AddError(Err); return false; }
	const int32 LightId = FindHand(K, 0, Lightning);
	if (!TestTrue(TEXT("持有手捧雷"), LightId > 0)) return false;
	TestTrue(TEXT("挂手捧雷"), K.TryPlaceDelayedTrick(0, 0, LightId, Lightning, true, Err));
	if (!TestTrue(TEXT("结束席 0"), FinishTurn(K, 0, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("席 1 进入出牌"), AdvanceToPlay(K, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("结束席 1"), FinishTurn(K, 1, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("启动手捧雷判定"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("默认路径产生无懈请求"), K.HasOpenRequest());
	TestEqual(TEXT("无懈请求种类"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
	int32 Asked = 0;
	while (K.HasOpenRequest())
	{
		const auto& Req = K.GetOpenRequest();
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = Req.BattleId; Sub.RequestSeq = Req.RequestSeq;
		Sub.ResponderSeat = Req.ResponderSeat; Sub.Kind = K.GetOpenFlowRequestKind(); Sub.bAccept = false;
		if (!TestTrue(TEXT("无懈环放弃"), K.SubmitDecision(Sub, Err))) { AddError(Err); return false; }
		++Asked;
	}
	TestEqual(TEXT("两席均被询问无懈"), Asked, 2);
	TestEqual(TEXT("黑桃 5 造成 3 点雷伤"), K.FindPlayer(0)->CurrentHp, 1);
	TestTrue(TEXT("牌区守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}
#endif
