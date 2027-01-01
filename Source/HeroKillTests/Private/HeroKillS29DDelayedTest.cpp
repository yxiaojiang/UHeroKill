// 职责：验证 Step 29D 正式画地为牢与手捧雷判定生命周期矩阵 29D-01～12。
// 依赖：HeroKillData、统一战斗内核与 UE 自动化。仅在编辑器测试中运行。
#include "HeroKillS29OfficialData.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29D
{
	using M = EHKAtomicMoment;
	using R = EHKFlowRequestKind;
	constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* Strike = TEXT("CARD_STRIKE");
	const TCHAR* Peach = TEXT("CARD_PEACH");
	const TCHAR* Nullify = TEXT("CARD_NULLIFY");
	const TCHAR* Imprison = TEXT("CARD_IMPRISON");
	const TCHAR* Lightning = TEXT("CARD_LIGHTNING");

	struct FDeckCard
	{
		const TCHAR* Id;
		EHeroKillCardSuit Suit = EHeroKillCardSuit::Heart;
		int32 Rank = 10;
		int32 Count = 1;
	};

	bool LoadSnap(FHeroKillGameDataSnapshot& OutSnap)
	{
		const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
			FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), HeroKillS29OfficialData::OfficialRequest());
		if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid()) return false;
		OutSnap = *Loaded.Snapshot;
		return true;
	}

	bool MakeConfig(FHKBattleFlowStartConfig& Cfg, uint64 Seed, int32 Seats, int32 OpeningPerSeat,
		const TArray<FDeckCard>& DeckCards, bool bStartPlay = true)
	{
		FHeroKillGameDataSnapshot Snap;
		if (!LoadSnap(Snap)) return false;
		Cfg.BattleId = Cfg.BattleSeed = Seed;
		Cfg.RuleSetId = Snap.RuleSetId;
		Cfg.ContentVersion = Snap.ContentVersion;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningPerSeat;
		Cfg.bStartInPlayPhase = bStartPlay;
		Cfg.Deck = Snap.DecksById.FindChecked(TEXT("DECK_OFFICIAL_106_V1"));
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.Entries.Reset();
		int32 Total = 0;
		for (const FDeckCard& DC : DeckCards)
		{
			auto& E = Cfg.Deck.Entries.AddDefaulted_GetRef();
			E.CardId = DC.Id; E.Suit = DC.Suit; E.Count = DC.Count;
			if (!FHeroKillCardRank::TryCreatePhysical(DC.Rank, E.Rank)) return false;
			Total += DC.Count;
			Cfg.LoadoutCatalog.CardsById.Add(DC.Id, Snap.CardsById.FindChecked(DC.Id));
		}
		Cfg.Deck.ExpectedTotalCount = Total;
		for (const TCHAR* Id : {Strike, Peach, Nullify, Imprison, Lightning})
		{
			Cfg.LoadoutCatalog.CardsById.Add(Id, Snap.CardsById.FindChecked(Id));
		}
		for (int32 S = 0; S < Seats; ++S)
		{
			auto& P = Cfg.Seats.AddDefaulted_GetRef();
			P.Seat = S;
			P.bIsHuman = S == 0;
			P.Faction = S == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			P.InitialHp = P.MaxHp = 4;
		}
		return true;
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

	FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, bool bAccept, int32 CardId = 0)
	{
		const auto& Req = K.GetOpenRequest();
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = Req.BattleId;
		Sub.RequestSeq = Req.RequestSeq;
		Sub.ResponderSeat = Req.ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = bAccept;
		Sub.ChosenEntityCardId = CardId;
		return Sub;
	}

	void CheckUnchanged(FAutomationTestBase& Test, const FHKBattleFlowKernel& K, const FHKBattleFlowKernel& Before)
	{
		const auto& Z = K.GetZones();
		const auto& O = Before.GetZones();
		Test.TestTrue(TEXT("拒绝不改牌区与移动序号"), Z.GetLastMoveSeq() == O.GetLastMoveSeq()
			&& Z.GetDrawPile() == O.GetDrawPile() && Z.GetDiscardPile() == O.GetDiscardPile()
			&& Z.GetSettlementPile() == O.GetSettlementPile());
		for (int32 S = 0; S < Z.GetSeatCount(); ++S)
		{
			Test.TestTrue(TEXT("拒绝不改各席牌区与体力"), Z.GetHandCards(S) == O.GetHandCards(S)
				&& Z.GetJudgmentCards(S) == O.GetJudgmentCards(S)
				&& K.FindPlayer(S)->CurrentHp == Before.FindPlayer(S)->CurrentHp);
		}
		Test.TestTrue(TEXT("拒绝不改请求帧预算事实"), K.GetOpenRequest().RequestSeq == Before.GetOpenRequest().RequestSeq
			&& K.TestOnly_GetFrameStackSnapshot() == Before.TestOnly_GetFrameStackSnapshot()
			&& K.GetBudget().UsedCount == Before.GetBudget().UsedCount
			&& K.GetBudget().ReservedCount == Before.GetBudget().ReservedCount
			&& K.GetPublishedFacts().Num() == Before.GetPublishedFacts().Num());
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		{
			Test.TestEqual(TEXT("拒绝不耗随机流"), K.GetRng().GetStreamConsumedDraws(Stream),
				Before.GetRng().GetStreamConsumedDraws(Stream));
		}
	}

	bool DeclineAll(FHKBattleFlowKernel& K, FString& Err)
	{
		while (K.HasOpenRequest())
		{
			if (!K.SubmitDecision(Reply(K, false), Err)) return false;
		}
		return true;
	}

	bool FinishCurrentTurn(FHKBattleFlowKernel& K, FString& Err)
	{
		const int32 Seat = K.GetTurnOwnerSeat();
		for (int32 Guard = 0; Guard < 18 && K.GetTurnOwnerSeat() == Seat && K.GetOutcome() == EHKBattleOutcome::InProgress; ++Guard)
		{
			if (!DeclineAll(K, Err)) return false;
			if (K.GetTurnOwnerSeat() != Seat || K.GetOutcome() != EHKBattleOutcome::InProgress) break;
			if (K.GetPhase() == EHeroKillTurnPhase::Play)
			{
				if (!K.TryEndPlay(Seat, Err)) return false;
				continue;
			}
			if (K.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Excess = K.GetZones().GetHandCards(Seat).Num() - K.GetHandLimit(Seat);
				if (Excess > 0)
				{
					TArray<int32> Drops;
					for (int32 i = 0; i < Excess; ++i) Drops.Add(K.GetZones().GetHandCards(Seat)[i]);
					if (!K.TryDiscardForTurn(Seat, Drops, Err)) return false;
					continue;
				}
			}
			if (!K.TryAdvancePhase(Err)) return false;
		}
		return DeclineAll(K, Err) && (K.GetTurnOwnerSeat() != Seat || K.GetOutcome() != EHKBattleOutcome::InProgress);
	}

	bool AdvanceUntilSeatJudgment(FHKBattleFlowKernel& K, int32 TargetSeat, FString& Err)
	{
		for (int32 Guard = 0; Guard < 36 && !(K.GetTurnOwnerSeat() == TargetSeat && K.GetPhase() == EHeroKillTurnPhase::Judgment); ++Guard)
		{
			if (K.GetOutcome() != EHKBattleOutcome::InProgress) return false;
			const int32 Cur = K.GetTurnOwnerSeat();
			if (Cur != TargetSeat)
			{
				if (!FinishCurrentTurn(K, Err)) return false;
				continue;
			}
			if (!DeclineAll(K, Err)) return false;
			if (K.GetPhase() == EHeroKillTurnPhase::Play)
			{
				if (!K.TryEndPlay(Cur, Err)) return false;
			}
			else if (K.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Excess = K.GetZones().GetHandCards(Cur).Num() - K.GetHandLimit(Cur);
				if (Excess > 0)
				{
					TArray<int32> Drops;
					for (int32 i = 0; i < Excess; ++i) Drops.Add(K.GetZones().GetHandCards(Cur)[i]);
					if (!K.TryDiscardForTurn(Cur, Drops, Err)) return false;
				}
				else if (!K.TryAdvancePhase(Err)) return false;
			}
			else if (!K.TryAdvancePhase(Err)) return false;
		}
		return K.GetTurnOwnerSeat() == TargetSeat && K.GetPhase() == EHeroKillTurnPhase::Judgment;
	}

	bool AdvanceUntilSeatPlay(FHKBattleFlowKernel& K, int32 TargetSeat, FString& Err)
	{
		for (int32 Guard = 0; Guard < 36 && !(K.GetTurnOwnerSeat() == TargetSeat && K.GetPhase() == EHeroKillTurnPhase::Play); ++Guard)
		{
			if (K.GetOutcome() != EHKBattleOutcome::InProgress) return false;
			const int32 Cur = K.GetTurnOwnerSeat();
			if (Cur != TargetSeat)
			{
				if (!FinishCurrentTurn(K, Err)) return false;
				continue;
			}
			if (!DeclineAll(K, Err)) return false;
			if (K.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Excess = K.GetZones().GetHandCards(Cur).Num() - K.GetHandLimit(Cur);
				if (Excess > 0)
				{
					TArray<int32> Drops;
					for (int32 i = 0; i < Excess; ++i) Drops.Add(K.GetZones().GetHandCards(Cur)[i]);
					if (!K.TryDiscardForTurn(Cur, Drops, Err)) return false;
				}
				else if (!K.TryAdvancePhase(Err)) return false;
			}
			else if (!K.TryAdvancePhase(Err)) return false;
		}
		return DeclineAll(K, Err) && K.GetTurnOwnerSeat() == TargetSeat && K.GetPhase() == EHeroKillTurnPhase::Play;
	}

	int32 FindHandBySuitRank(const FHKBattleFlowKernel& K, int32 Seat, EHeroKillCardSuit Suit, int32 RankNum)
	{
		for (int32 Id : K.GetZones().GetHandCards(Seat))
		{
			const auto* C = K.GetZones().FindEntityCard(Id);
			int32 RVal = 0;
			if (C && C->Suit == Suit && C->Rank.TryGetValue(RVal) && RVal == RankNum) return Id;
		}
		return FHeroKillEntityCard::InvalidEntityCardId;
	}

	// 同回合严格从判定阶段逐步推进到摸牌与出牌，禁止跨回合。
	bool CheckSameTurnDrawToPlay(FAutomationTestBase& Test, FHKBattleFlowKernel& K, int32 ExpectedSeat, int32 ExpectedTurn, FString& Err)
	{
		if (!Test.TestTrue(TEXT("同回合仍处于判定阶段"), K.GetTurnOwnerSeat() == ExpectedSeat
			&& K.GetTurnNumber() == ExpectedTurn && K.GetPhase() == EHeroKillTurnPhase::Judgment)) return false;
		if (!Test.TestTrue(TEXT("推进至摸牌阶段"), K.TryAdvancePhase(Err)
			&& K.GetTurnOwnerSeat() == ExpectedSeat && K.GetTurnNumber() == ExpectedTurn
			&& K.GetPhase() == EHeroKillTurnPhase::Draw)) return false;
		return Test.TestTrue(TEXT("同回合进入出牌阶段未误跳"), K.TryAdvancePhase(Err)
			&& K.GetTurnOwnerSeat() == ExpectedSeat && K.GetTurnNumber() == ExpectedTurn
			&& K.GetPhase() == EHeroKillTurnPhase::Play);
	}

	int32 CountMoment(const FHKBattleFlowKernel& K, M Moment, int32 CardId = 0)
	{
		int32 Count = 0;
		for (const auto& F : K.GetPublishedFacts())
		{
			if (F.Moment == Moment && (CardId == 0 || F.UnitIndex == static_cast<uint64>(CardId))) ++Count;
		}
		return Count;
	}
}

// 29D-01：同名转化/原生重复放置拒绝、自身画地拒绝、官方雷仅自挂与坏配置写前拒绝。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DDuplicateTest,
	"HeroKill.S29D.Delayed.DuplicateAndBadConfig", HeroKillS29D::Flags)
bool FHeroKillS29DDuplicateTest::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;
	FHKBattleFlowStartConfig Cfg;
	if (!MakeConfig(Cfg, 29401, 2, 3, {
		{Strike, EHeroKillCardSuit::Diamond, 3}, {Strike, EHeroKillCardSuit::Club, 3},
		{Imprison, EHeroKillCardSuit::Spade, 6}, {Strike, EHeroKillCardSuit::Club, 4},
		{Lightning, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 5},
		{Strike, EHeroKillCardSuit::Heart, 8, 4}
	})) return false;
	FHKSourceRegistrationSpec ConvImp;
	ConvImp.Category = EHKSourceCategory::Innate; ConvImp.OwnerSeat = 0;
	ConvImp.SkillId = TEXT("SK_S29D_CONV_IMP"); ConvImp.HandlerId = TEXT("EFF_CONV_IMP");
	ConvImp.Channel = EHKSourceChannel::Active; ConvImp.bAllowVirtualConvert = true;
	ConvImp.MinBackingCards = ConvImp.MaxBackingCards = 1;
	ConvImp.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::DelayedPlace);
	ConvImp.AllowedAuthRoles.Add(EHKCardRole::Trick);
	ConvImp.AllowedEffectiveCardIds.Add(Imprison);
	Cfg.AuthSources.Add(ConvImp);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
	const int32 Strike0 = FindHand(K, 0, Strike);
	const int32 Imp0 = FindHand(K, 0, Imprison);
	const int32 Light0 = FindHand(K, 0, Lightning);
	uint64 ConvId = 0; uint32 ConvGen = 0;
	for (const auto& Inst : K.GetRegistry().GetAllInstances())
	{
		if (Inst.Spec.SkillId == TEXT("SK_S29D_CONV_IMP")) { ConvId = Inst.SourceInstanceId; ConvGen = Inst.SourceGeneration; }
	}

	auto Snap1 = K;
	TestFalse(TEXT("正式画地禁放自身"), K.TryPlaceDelayedTrick(0, 0, Imp0, Imprison, false, Err));
	CheckUnchanged(*this, K, Snap1);
	TestFalse(TEXT("正式手捧雷禁放他人"), K.TryPlaceDelayedTrick(0, 1, Light0, Lightning, true, Err));
	CheckUnchanged(*this, K, Snap1);

	TestTrue(TEXT("转化杀为画地放置席 1"), K.TryPlaceDelayedTrick(0, 1, Strike0, Imprison, false, Err, TEXT("SK_S29D_CONV_IMP"), ConvId, ConvGen));
	auto Snap2 = K;
	TestFalse(TEXT("原生同名画地重复放置拒绝"), K.TryPlaceDelayedTrick(0, 1, Imp0, Imprison, false, Err));
	CheckUnchanged(*this, K, Snap2);
	TestEqual(TEXT("席 1 判定区仍仅 1 张"), K.GetZones().GetJudgmentCards(1).Num(), 1);

	// 坏配置 5 例（禁用、画地响应白名单缺失、雷响应白名单缺失、雷点数错、雷伤害错）。
	for (int32 Case = 0; Case < 5; ++Case)
	{
		FHKBattleFlowStartConfig BadCfg;
		if (!MakeConfig(BadCfg, 29402 + Case, 2, 1, {
			{Case < 2 ? Imprison : Lightning, EHeroKillCardSuit::Spade, 6}, {Strike, EHeroKillCardSuit::Club, 3},
			{Strike, EHeroKillCardSuit::Heart, 8, 2}
		})) return false;
		if (Case == 0) BadCfg.LoadoutCatalog.CardsById.FindChecked(Imprison).bEnabled = false;
		if (Case == 1) BadCfg.LoadoutCatalog.CardsById.FindChecked(Imprison).ResponseCardIds.Reset();
		if (Case == 2) BadCfg.LoadoutCatalog.CardsById.FindChecked(Lightning).ResponseCardIds.Reset();
		if (Case == 3) BadCfg.LoadoutCatalog.CardsById.FindChecked(Lightning).Effects[0].Params.FindChecked(TEXT("RankMin")) = FHeroKillEffectParamValue::MakeInt(1);
		if (Case == 4) BadCfg.LoadoutCatalog.CardsById.FindChecked(Lightning).Effects[0].Params.FindChecked(TEXT("Damage")) = FHeroKillEffectParamValue::MakeInt(2);
		FHKBattleFlowKernel BK;
		if (!TestTrue(TEXT("坏配置开局"), BK.TryStart(BadCfg, Err))) { AddError(Err); return false; }
		const auto Before = BK;
		const int32 Cid = BK.GetZones().GetHandCards(0)[0];
		const bool bRes = Case < 2
			? BK.TryPlaceDelayedTrick(0, 1, Cid, Imprison, false, Err)
			: BK.TryPlaceDelayedTrick(0, 0, Cid, Lightning, true, Err);
		TestFalse(TEXT("坏配置延时写前拒绝"), bRes);
		CheckUnchanged(*this, BK, Before);
	}

	// 同席持两张正式手捧雷：先自挂，再拒第二张自挂并核绑定/手牌/预算/三流不变。
	FHKBattleFlowStartConfig DupLCfg;
	if (!MakeConfig(DupLCfg, 29408, 2, 2, {
		{Lightning, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 3},
		{Lightning, EHeroKillCardSuit::Heart, 12}, {Strike, EHeroKillCardSuit::Club, 4},
		{Strike, EHeroKillCardSuit::Heart, 8, 4}
	})) return false;
	FHKBattleFlowKernel LK;
	if (!TestTrue(TEXT("双雷自挂局开局"), LK.TryStart(DupLCfg, Err))) { AddError(Err); return false; }
	const int32 L0A = FindHandBySuitRank(LK, 0, EHeroKillCardSuit::Spade, 1);
	const int32 L0B = FindHandBySuitRank(LK, 0, EHeroKillCardSuit::Heart, 12);
	if (!TestTrue(TEXT("席 0 持有两张正式雷"), L0A > 0 && L0B > 0)) return false;
	TestTrue(TEXT("席 0 首次自挂手捧雷"), LK.TryPlaceDelayedTrick(0, 0, L0A, Lightning, true, Err));
	const auto BeforeDupL = LK;
	TestFalse(TEXT("席 0 同名手捧雷二次自挂拒绝"), LK.TryPlaceDelayedTrick(0, 0, L0B, Lightning, true, Err));
	CheckUnchanged(*this, LK, BeforeDupL);
	TestEqual(TEXT("原绑定保留且仍仅 1 张"), LK.GetZones().GetJudgmentCards(0), TArray<int32>{L0A});
	return true;
}

// 29D-02：两张不同延时后放先判（LIFO），首张挂起不漏第二张。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DLifoTest,
	"HeroKill.S29D.Delayed.LifoAndSuspend", HeroKillS29D::Flags)
bool FHeroKillS29DLifoTest::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;
	FHKBattleFlowStartConfig Cfg;
	if (!MakeConfig(Cfg, 29410, 2, 1, {
		{Lightning, EHeroKillCardSuit::Spade, 1}, {Imprison, EHeroKillCardSuit::Spade, 6},
		{Strike, EHeroKillCardSuit::Heart, 5, 2}, // 席 1 摸 2（席 0 首回合直入出牌未摸牌）
		{Strike, EHeroKillCardSuit::Heart, 7, 1}, // 画地判红桃 7 → 免跳
		{Strike, EHeroKillCardSuit::Heart, 8, 1}, // 雷判红桃 8 → 传席 1
		{Strike, EHeroKillCardSuit::Diamond, 4, 4}
	})) return false;
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
	const int32 L0 = FindHand(K, 0, Lightning);
	const int32 I1 = FindHand(K, 1, Imprison);
	TestTrue(TEXT("席 0 先放雷于自身"), K.TryPlaceDelayedTrick(0, 0, L0, Lightning, true, Err));
	if (!TestTrue(TEXT("切到席 1 出牌"), AdvanceUntilSeatPlay(K, 1, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("席 1 后放画地于席 0"), K.TryPlaceDelayedTrick(1, 0, I1, Imprison, false, Err));
	if (!TestTrue(TEXT("回到席 0 判定"), AdvanceUntilSeatJudgment(K, 0, Err))) { AddError(Err); return false; }

	// LIFO：后放的画地先问无懈，随后先放的手捧雷再问无懈。
	TestEqual(TEXT("首张进入无懈询问"), K.GetOpenFlowRequestKind(), R::NullifyRespond);
	int32 FirstCard = 0, SecondCard = 0;
	for (const auto& Line : K.GetExecutionLog())
	{
		if (Line.StartsWith(TEXT("DelayedStartLIFO:Card=")))
		{
			const int32 EqPos = Line.Find(TEXT(":Name="));
			const int32 Parsed = FCString::Atoi(*Line.Mid(22, EqPos - 22));
			if (FirstCard == 0) FirstCard = Parsed;
		}
	}
	TestEqual(TEXT("LIFO 首张为后放的画地"), FirstCard, I1);
	if (!TestTrue(TEXT("结清第一张并继续第二张"), DeclineAll(K, Err))) { AddError(Err); return false; }
	for (const auto& Line : K.GetExecutionLog())
	{
		if (Line.StartsWith(TEXT("DelayedStartLIFO:Card=")))
		{
			const int32 EqPos = Line.Find(TEXT(":Name="));
			const int32 Parsed = FCString::Atoi(*Line.Mid(22, EqPos - 22));
			if (Parsed != FirstCard && SecondCard == 0) SecondCard = Parsed;
		}
	}
	TestEqual(TEXT("LIFO 第二张为先放的手捧雷且未漏判"), SecondCard, L0);
	TestTrue(TEXT("画地已判弃置，雷已安全传给席 1"), K.GetZones().GetDiscardPile().Contains(I1)
		&& K.GetZones().GetJudgmentCards(1).Contains(L0) && K.GetZones().GetJudgmentCards(0).IsEmpty());
	TestEqual(TEXT("J09 两次"), CountMoment(K, M::J09), 2);
	TestEqual(TEXT("J10 两次"), CountMoment(K, M::J10), 2);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

// 29D-03：翻前 1 层、2 层无懈；翻开后及窗外普通无懈拒绝。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DNullifyWindowTest,
	"HeroKill.S29D.Delayed.NullifyLayersAndWindow", HeroKillS29D::Flags)
bool FHeroKillS29DNullifyWindowTest::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		for (int32 Layers = 1; Layers <= 2; ++Layers)
		{
			const TCHAR* Card = IsThunder ? Lightning : Imprison;
			FHKBattleFlowStartConfig Cfg;
			if (!MakeConfig(Cfg, 29420 + IsThunder * 10 + Layers, 2, 2, {
				{Card, EHeroKillCardSuit::Spade, 1}, {Nullify, EHeroKillCardSuit::Club, 12},
				{Nullify, EHeroKillCardSuit::Spade, 12}, {Strike, EHeroKillCardSuit::Club, 4},
				{Strike, EHeroKillCardSuit::Spade, 5, 8}
			})) return false;
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
			const int32 DelayId = FindHand(K, 0, Card);
			const int32 N0 = FindHand(K, 0, Nullify);
			const int32 N1 = FindHand(K, 1, Nullify);
			if (!TestTrue(TEXT("窗外持无懈"), N0 > 0 && N1 > 0)) return false;

			// 窗外无懈写前拒绝。
			FHKTrickActionInput OutWin;
			OutWin.ActorSeat = 0; OutWin.Kind = EHKTrickKind::NormalDraw;
			OutWin.EffectiveCardId = Nullify; OutWin.BackingCardIds = {N0};
			uint64 DummyEv = 0;
			const auto BeforeWin = K;
			TestFalse(TEXT("窗外打无懈拒绝"), K.TryBeginTrick(OutWin, DummyEv, Err));
			CheckUnchanged(*this, K, BeforeWin);

			TestTrue(TEXT("放置延时"), K.TryPlaceDelayedTrick(0, IsThunder ? 0 : 1, DelayId, Card, IsThunder != 0, Err));
			const int32 TargetSeat = IsThunder ? 0 : 1;
			if (!TestTrue(TEXT("进入目标判定"), AdvanceUntilSeatJudgment(K, TargetSeat, Err))) { AddError(Err); return false; }

			// 按 Layers 打出 1 层或 2 层无懈（1 层席 1，2 层席 1 再席 0）。
			int32 Paid = 0;
			while (K.GetOpenFlowRequestKind() == R::NullifyRespond)
			{
				const int32 Resp = K.GetOpenRequest().ResponderSeat;
				const int32 UseN = (Paid == 0 && Resp == 1) ? N1 : ((Paid == 1 && Layers == 2 && Resp == 0) ? N0 : 0);
				if (UseN > 0) ++Paid;
				if (!TestTrue(TEXT("提交无懈选择"), K.SubmitDecision(Reply(K, UseN > 0, UseN), Err))) { AddError(Err); return false; }
			}
			TestEqual(TEXT("实际支付无懈层数"), Paid, Layers);
			if (Layers == 1)
			{
				if (IsThunder)
				{
					TestTrue(TEXT("雷被 1 层抵消直接传递不扣血"), K.GetZones().GetJudgmentCards(1).Contains(DelayId)
						&& K.FindPlayer(0)->CurrentHp == 4);
				}
				else
				{
					TestTrue(TEXT("画地被 1 层抵消弃置"), K.GetZones().GetDiscardPile().Contains(DelayId));
					if (!CheckSameTurnDrawToPlay(*this, K, 1, K.GetTurnNumber(), Err)) return false;
				}
			}
			else
			{
				if (IsThunder) TestEqual(TEXT("雷 2 层继续并炸 3 血"), K.FindPlayer(0)->CurrentHp, 1);
				else
				{
					TestTrue(TEXT("画地 2 层继续判非红桃"), K.GetZones().GetDiscardPile().Contains(DelayId));
					TestTrue(TEXT("摸牌"), K.TryAdvancePhase(Err));
					TestTrue(TEXT("跳出牌直达弃牌"), K.TryAdvancePhase(Err));
					TestEqual(TEXT("处于弃牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Discard);
				}
			}
			TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
		}
	}

	// 翻牌后改判窗开放期间：普通无懈拒绝。
	FHKBattleFlowStartConfig PostCfg;
	if (!MakeConfig(PostCfg, 29439, 2, 1, {
		{Imprison, EHeroKillCardSuit::Spade, 6}, {Nullify, EHeroKillCardSuit::Club, 12},
		{Strike, EHeroKillCardSuit::Heart, 5, 2}, {Strike, EHeroKillCardSuit::Spade, 5, 2}
	})) return false;
	PostCfg.SeatProfiles.FindOrAdd(1).bHasJudgeModify = true;
	FHKBattleFlowKernel PK;
	if (!TestTrue(TEXT("开局"), PK.TryStart(PostCfg, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("放画地"), PK.TryPlaceDelayedTrick(0, 1, FindHand(PK, 0, Imprison), Imprison, false, Err));
	if (!TestTrue(TEXT("进席 1 判定"), AdvanceUntilSeatJudgment(PK, 1, Err))) return false;
	while (PK.GetOpenFlowRequestKind() == R::NullifyRespond)
	{
		if (!TestTrue(TEXT("翻前放弃无懈"), PK.SubmitDecision(Reply(PK, false), Err))) return false;
	}
	TestEqual(TEXT("翻后进入改判窗"), PK.GetOpenFlowRequestKind(), R::JudgeModifyCard);
	const auto SnapPost = PK;
	const auto OrigModifyReq = PK.GetOpenRequest();
	FHKTrickActionInput PostNull;
	PostNull.ActorSeat = 1; PostNull.Kind = EHKTrickKind::NormalDraw;
	PostNull.EffectiveCardId = Nullify; PostNull.BackingCardIds = {FindHand(PK, 1, Nullify)};
	uint64 DummyEv = 0;
	TestFalse(TEXT("翻牌后普通无懈入口拒绝"), PK.TryBeginTrick(PostNull, DummyEv, Err));
	CheckUnchanged(*this, PK, SnapPost);
	TestEqual(TEXT("拒绝后仍保留原改判请求"), PK.GetOpenRequest().RequestSeq, OrigModifyReq.RequestSeq);
	TestTrue(TEXT("原改判请求放弃并安全收尾"), PK.SubmitDecision(Reply(PK, false), Err));
	TestTrue(TEXT("收尾守恒且无残留请求"), !PK.HasOpenRequest() && PK.GetZones().GetSettlementPile().IsEmpty()
		&& PK.GetZones().VerifyConservation(Err));
	return true;
}

// 29D-04：画地红桃正常出牌，非红桃跳过出牌，其他阶段不误跳。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DImprisonOutcomeTest,
	"HeroKill.S29D.Delayed.ImprisonOutcomes", HeroKillS29D::Flags)
bool FHeroKillS29DImprisonOutcomeTest::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;
	for (int32 IsHeart = 0; IsHeart < 2; ++IsHeart)
	{
		FHKBattleFlowStartConfig Cfg;
		if (!MakeConfig(Cfg, 29440 + IsHeart, 2, 1, {
			{Imprison, EHeroKillCardSuit::Spade, 6}, {Strike, EHeroKillCardSuit::Club, 4},
			{Strike, IsHeart ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Club, 7},
			{Strike, EHeroKillCardSuit::Diamond, 8, 4}
		})) return false;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
		const int32 Imp = FindHand(K, 0, Imprison);
		TestTrue(TEXT("放画地"), K.TryPlaceDelayedTrick(0, 1, Imp, Imprison, false, Err));
		if (!TestTrue(TEXT("进席 1 判定"), AdvanceUntilSeatJudgment(K, 1, Err))) return false;
		if (!TestTrue(TEXT("放弃无懈"), DeclineAll(K, Err))) return false;
		TestTrue(TEXT("画地已入弃牌"), K.GetZones().GetDiscardPile().Contains(Imp));
		TestTrue(TEXT("进摸牌阶段未误跳"), K.TryAdvancePhase(Err) && K.GetPhase() == EHeroKillTurnPhase::Draw);
		TestTrue(TEXT("推进下一阶段"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("红桃进出牌、非红桃跳出牌进弃牌"), K.GetPhase(),
			IsHeart ? EHeroKillTurnPhase::Play : EHeroKillTurnPhase::Discard);
		if (IsHeart)
		{
			FHKStrikeActionInput SIn;
			SIn.AttackerSeat = 1; SIn.TargetSeats = {0};
			SIn.EffectiveCardId = Strike; SIn.BackingCardIds = {FindHand(K, 1, Strike)};
			uint64 Ev = 0;
			TestTrue(TEXT("红桃后出牌阶段可正常出杀"), K.TryBeginStrike(SIn, Ev, Err));
			TestTrue(TEXT("结清杀"), DeclineAll(K, Err));
		}
		else
		{
			TestTrue(TEXT("弃牌后进结束阶段未误跳"), K.TryAdvancePhase(Err) && K.GetPhase() == EHeroKillTurnPhase::End);
		}
		TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 29D-05：翻前取消原位留置、本阶段不重判、不伤害不传递，下回合仍可正常判。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DBeforeCancelTest,
	"HeroKill.S29D.Delayed.BeforeFlipCancel", HeroKillS29D::Flags)
bool FHeroKillS29DBeforeCancelTest::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		const TCHAR* Card = IsThunder ? Lightning : Imprison;
		FHKBattleFlowStartConfig Cfg;
		if (!MakeConfig(Cfg, 29450 + IsThunder, 2, 2, {
			{Card, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 4},
			{Strike, EHeroKillCardSuit::Club, 5}, {Strike, EHeroKillCardSuit::Club, 6},
			{Strike, EHeroKillCardSuit::Heart, 5, 2},
			{Strike, EHeroKillCardSuit::Spade, 5, 6}
		})) return false;
		const int32 Target = IsThunder ? 0 : 1;
		// 受限翻前取消能力标记，正式来源天香留 31D 复验。
		Cfg.SeatProfiles.FindOrAdd(Target).bHasBeforeJudgeCancel = true;
		Cfg.SeatProfiles.FindOrAdd(Target).bHasJudgeModify = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
		const int32 DelayId = FindHand(K, 0, Card);
		TestTrue(TEXT("放置延时"), K.TryPlaceDelayedTrick(0, Target, DelayId, Card, IsThunder != 0, Err));
		if (!TestTrue(TEXT("进目标判定"), AdvanceUntilSeatJudgment(K, Target, Err))) return false;
		while (K.GetOpenFlowRequestKind() == R::NullifyRespond)
		{
			if (!TestTrue(TEXT("跳过无懈"), K.SubmitDecision(Reply(K, false), Err))) return false;
		}
		TestEqual(TEXT("翻前询问取消"), K.GetOpenFlowRequestKind(), R::JudgeBeforeCancel);
		const int32 CancelTurn = K.GetTurnNumber();
		const int32 CancelCost = K.GetZones().GetHandCards(Target)[0];
		const auto BeforeBadCancel = K;
		TestFalse(TEXT("翻前取消不付费用被拒绝"), K.SubmitDecision(Reply(K, true, 0), Err));
		CheckUnchanged(*this, K, BeforeBadCancel);
		TestTrue(TEXT("原请求支付 1 张手牌费用并取消"), K.SubmitDecision(Reply(K, true, CancelCost), Err));
		TestTrue(TEXT("延时原位留置"), K.GetZones().GetJudgmentCards(Target).Contains(DelayId));
		TestEqual(TEXT("无翻牌 J04"), CountMoment(K, M::J04), 0);
		TestEqual(TEXT("无传递 J11"), CountMoment(K, M::J11), 0);
		TestEqual(TEXT("未伤害"), K.FindPlayer(Target)->CurrentHp, 4);
		TestTrue(TEXT("记录翻前取消留置"), K.GetExecutionLog().ContainsByPredicate([&](const FString& L)
		{
			return L.Contains(TEXT("DelayedKeptInZoneByCancel"));
		}));
		if (!IsThunder)
		{
			// 画地被取消后须在同一回合直接走过摸牌进入出牌阶段。
			if (!CheckSameTurnDrawToPlay(*this, K, Target, CancelTurn, Err)) return false;
		}
		// 下一轮再次进入判定阶段：本次不取消，真实翻出黑桃 5 生效。
		if (!TestTrue(TEXT("结束当前回合"), FinishCurrentTurn(K, Err))) return false;
		if (!TestTrue(TEXT("下轮再进判定"), AdvanceUntilSeatJudgment(K, Target, Err))) return false;
		if (!TestTrue(TEXT("放弃无懈与取消与改判"), DeclineAll(K, Err))) return false;
		if (IsThunder) TestEqual(TEXT("下轮雷正常爆炸扣 3 血"), K.FindPlayer(Target)->CurrentHp, 1);
		else
		{
			TestTrue(TEXT("下轮画地正常弃置"), K.GetZones().GetDiscardPile().Contains(DelayId));
			TestTrue(TEXT("摸牌"), K.TryAdvancePhase(Err));
			TestTrue(TEXT("跳出牌到弃牌"), K.TryAdvancePhase(Err));
			TestEqual(TEXT("跳过出牌"), K.GetPhase(), EHeroKillTurnPhase::Discard);
		}
		TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 29D-06：连续两人改判，两次替换命中结果相反，锁定最终实体、唯一 J07 与实际效果。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DSeqModifyTest,
	"HeroKill.S29D.Delayed.SequentialModify", HeroKillS29D::Flags)
bool FHeroKillS29DSeqModifyTest::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		const TCHAR* Card = IsThunder ? Lightning : Imprison;
		// 2 席逐轮发牌（每席 2 张）：席 0(Card, ♣8 或 ♠6)，席 1(♥9, ♥4)。
		// 画地：原翻 ♠5（非红）→ 首改 ♥9（红，不跳）→ 末改 ♣8（非红，跳出牌）。
		// 雷：原翻 ♠5（炸）→ 首改 ♥9（安全，不炸）→ 末改 ♠6（炸 3 无源伤）。
		const EHeroKillCardSuit Seat0ModSuit = IsThunder ? EHeroKillCardSuit::Spade : EHeroKillCardSuit::Club;
		const int32 Seat0ModRank = IsThunder ? 6 : 8;
		FHKBattleFlowStartConfig Cfg;
		if (!MakeConfig(Cfg, 29460 + IsThunder, 2, 2, {
			{Card, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Heart, 9},
			{Strike, Seat0ModSuit, Seat0ModRank}, {Strike, EHeroKillCardSuit::Heart, 4},
			{Strike, EHeroKillCardSuit::Heart, 3, 2}, // 席 1 首回合摸 2
			{Strike, EHeroKillCardSuit::Spade, 5, 4} // 翻牌 ♠5
		})) return false;
		// 受限连续改判来源，正式变法来源留 32F 复验。
		Cfg.SeatProfiles.FindOrAdd(0).bHasJudgeModify = true;
		Cfg.SeatProfiles.FindOrAdd(1).bHasJudgeModify = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
		const int32 DelayId = FindHand(K, 0, Card);
		const int32 Heart9Id = FindHandBySuitRank(K, 1, EHeroKillCardSuit::Heart, 9);
		const int32 FinalCardId = FindHandBySuitRank(K, 0, Seat0ModSuit, Seat0ModRank);
		if (!TestTrue(TEXT("锁定两张相反结果改判牌"), Heart9Id > 0 && FinalCardId > 0)) return false;
		const int32 Target = IsThunder ? 0 : 1;
		TestTrue(TEXT("放置延时"), K.TryPlaceDelayedTrick(0, Target, DelayId, Card, IsThunder != 0, Err));
		if (!TestTrue(TEXT("进目标判定"), AdvanceUntilSeatJudgment(K, Target, Err))) return false;
		const int32 JudgeTurn = K.GetTurnNumber();
		while (K.GetOpenFlowRequestKind() == R::NullifyRespond)
		{
			if (!TestTrue(TEXT("放弃无懈"), K.SubmitDecision(Reply(K, false), Err))) return false;
		}
		// 判定席先问：若席 1（画地）先改 ♥9，再由席 0 改 ♣8；若席 0（雷）先改 ♥9? 改为先由席 0 改 ♠6 → 席 1 改 ♥9，
		// 因此雷局改为席 0 持 ♥9、席 1 持 ♠6，确保两次结果必然相反！
		const int32 FirstSeat = K.GetOpenRequest().ResponderSeat;
		const int32 OrigJudge = K.GetOpenRequest().Options[0].PublicEntityCardId;
		int32 FirstSwap = 0;
		int32 SecondSwap = 0;
		if (IsThunder)
		{
			// 雷局 Target=0 先问席 0，改用席 0 的 ♠6 还是席 1 的 ♥9：把席 0 改判牌作为首改（♠6 炸）、
			// 再由席 1 末改为 ♥9（安全传递），这样首改与末改结果完全相反！
			FirstSwap = FirstSeat == 0 ? FinalCardId : Heart9Id;
			SecondSwap = FirstSeat == 0 ? Heart9Id : FinalCardId;
		}
		else
		{
			// 画地局 Target=1 先问席 1：首改 ♥9（红桃安全，若误用不会跳过出牌），末改 ♣8（非红桃，必须跳过出牌）！
			FirstSwap = FirstSeat == 1 ? Heart9Id : FinalCardId;
			SecondSwap = FirstSeat == 1 ? FinalCardId : Heart9Id;
		}
		TestTrue(TEXT("首位提交改判"), K.SubmitDecision(Reply(K, true, FirstSwap), Err));
		TestTrue(TEXT("旧判定牌立即入弃牌堆"), K.GetZones().GetDiscardPile().Contains(OrigJudge));
		TestEqual(TEXT("次位改判询问"), K.GetOpenFlowRequestKind(), R::JudgeModifyCard);
		TestEqual(TEXT("次位看到最新判定牌"), K.GetOpenRequest().Options[0].PublicEntityCardId, FirstSwap);
		TestTrue(TEXT("次位提交改判"), K.SubmitDecision(Reply(K, true, SecondSwap), Err));
		TestTrue(TEXT("前一次改判牌立即入弃牌堆"), K.GetZones().GetDiscardPile().Contains(FirstSwap));
		TestTrue(TEXT("最终判定牌已结算离开结算区"), K.GetZones().GetSettlementPile().IsEmpty());

		// 核验唯一 J07 记录严格绑定最终牌 SecondSwap 与对应结果。
		int32 J07Count = 0;
		const FHKAtomicFactRecord* OnlyJ07 = nullptr;
		for (const auto& F : K.GetPublishedFacts())
		{
			if (F.Moment == M::J07) { ++J07Count; OnlyJ07 = &F; }
		}
		TestEqual(TEXT("唯一 J07 事实"), J07Count, 1);
		TestTrue(TEXT("唯一 J07 绑定最终改判牌"), OnlyJ07 && OnlyJ07->EntityCardIds == TArray<int32>{SecondSwap});
		if (IsThunder)
		{
			// 雷局首改 ♠6（炸），末改 ♥9（安全不炸并传给席 1）。
			TestEqual(TEXT("J07 为 Unmatched"), OnlyJ07 ? OnlyJ07->Amount : -1, static_cast<int32>(EHKJudgmentOutcome::Unmatched));
			TestEqual(TEXT("按最终 ♥9 雷未炸"), K.FindPlayer(0)->CurrentHp, 4);
			TestTrue(TEXT("雷已传给席 1 且非弃置"), K.GetZones().GetJudgmentCards(1).Contains(DelayId)
				&& !K.GetZones().GetDiscardPile().Contains(DelayId));
		}
		else
		{
			// 画地局首改 ♥9（免跳），末改 ♣8（跳过出牌）。
			TestEqual(TEXT("J07 为 Unmatched"), OnlyJ07 ? OnlyJ07->Amount : -1, static_cast<int32>(EHKJudgmentOutcome::Unmatched));
			TestTrue(TEXT("画地弃置"), K.GetZones().GetDiscardPile().Contains(DelayId));
			TestTrue(TEXT("同回合摸牌"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Draw);
			TestTrue(TEXT("同回合按最终 ♣8 跳过出牌进入弃牌"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Discard);
		}
		TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 29D-07：手捧雷黑桃 2、9 爆炸 3 点无来源伤，黑桃 1、10 安全传递。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DLightningBoundaryTest,
	"HeroKill.S29D.Delayed.LightningBoundaries", HeroKillS29D::Flags)
bool FHeroKillS29DLightningBoundaryTest::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;
	const int32 Ranks[4] = {1, 2, 9, 10};
	for (int32 Rank : Ranks)
	{
		FHKBattleFlowStartConfig Cfg;
		if (!MakeConfig(Cfg, 29470 + Rank, 2, 1, {
			{Lightning, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 4},
			{Strike, EHeroKillCardSuit::Heart, 5, 2}, // 席 1 摸 2（席 0 首回合直入出牌未摸牌）
			{Strike, EHeroKillCardSuit::Spade, Rank}, {Strike, EHeroKillCardSuit::Diamond, 7, 4}
		})) return false;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
		const int32 LightId = FindHand(K, 0, Lightning);
		TestTrue(TEXT("挂雷"), K.TryPlaceDelayedTrick(0, 0, LightId, Lightning, true, Err));
		if (!TestTrue(TEXT("推进到席 0 下轮判定"), FinishCurrentTurn(K, Err) && AdvanceUntilSeatJudgment(K, 0, Err))) return false;
		if (!TestTrue(TEXT("放弃无懈"), DeclineAll(K, Err))) return false;
		const bool bExplode = (Rank >= 2 && Rank <= 9);
		TestEqual(TEXT("边界伤害验证"), K.FindPlayer(0)->CurrentHp, bExplode ? 1 : 4);
		if (bExplode)
		{
			TestTrue(TEXT("爆炸雷弃置且无来源（有 H09 无 H08）"), K.GetZones().GetDiscardPile().Contains(LightId)
				&& !K.GetPublishedFacts().ContainsByPredicate([](const FHKAtomicFactRecord& F)
				{
					return F.Moment == M::H08;
				})
				&& K.GetPublishedFacts().ContainsByPredicate([](const FHKAtomicFactRecord& F)
				{
					return F.Moment == M::H09 && F.Participants.bExplicitSourceless
						&& F.Participants.ActorSeat == INDEX_NONE && F.Amount == 3;
				}));
		}
		else
		{
			TestTrue(TEXT("非爆炸雷传给席 1"), K.GetZones().GetJudgmentCards(1).Contains(LightId));
			TestEqual(TEXT("记录 J11"), CountMoment(K, M::J11, LightId), 1);
		}
		TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 29D-08：双空无牌可判（B112）不问改判，画地不跳、雷尝试传递不伤。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DNoCardB112Test,
	"HeroKill.S29D.Delayed.NoCardB112", HeroKillS29D::Flags)
bool FHeroKillS29DNoCardB112Test::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		const TCHAR* Card = IsThunder ? Lightning : Imprison;
		FHKBattleFlowStartConfig Cfg;
		if (!MakeConfig(Cfg, 29480 + IsThunder, 2, 1, {
			{Card, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 4}
		})) return false;
		Cfg.SeatProfiles.FindOrAdd(0).bHasJudgeModify = true;
		Cfg.SeatProfiles.FindOrAdd(1).bHasJudgeModify = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
		const int32 DelayId = FindHand(K, 0, Card);
		const int32 Target = IsThunder ? 0 : 1;
		TestTrue(TEXT("挂延时"), K.TryPlaceDelayedTrick(0, Target, DelayId, Card, IsThunder != 0, Err));
		if (!TestTrue(TEXT("进目标判定"), AdvanceUntilSeatJudgment(K, Target, Err))) return false;
		TestTrue(TEXT("双空无牌"), K.GetZones().GetDrawPile().IsEmpty() && K.GetZones().GetDiscardPile().IsEmpty());
		while (K.GetOpenFlowRequestKind() == R::NullifyRespond)
		{
			if (!TestTrue(TEXT("放弃无懈"), K.SubmitDecision(Reply(K, false), Err))) return false;
		}
		TestFalse(TEXT("无牌可判不问改判"), K.HasOpenRequest());
		TestTrue(TEXT("发布 NoCardB112"), K.GetExecutionLog().ContainsByPredicate([](const FString& L)
		{
			return L.Contains(TEXT("JudgmentNoCardB112"));
		}));
		if (IsThunder)
		{
			TestEqual(TEXT("雷无牌不伤"), K.FindPlayer(0)->CurrentHp, 4);
			TestTrue(TEXT("雷无牌仍尝试传递给席 1"), K.GetZones().GetJudgmentCards(1).Contains(DelayId));
		}
		else
		{
			TestTrue(TEXT("画地无牌弃置"), K.GetZones().GetDiscardPile().Contains(DelayId));
			if (!CheckSameTurnDrawToPlay(*this, K, 1, K.GetTurnNumber(), Err)) return false;
		}
		TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 29D-09 & 29D-10：绕场跳死亡/已有雷/免疫；无人接收时自身合法留回、自身免疫弃置均不循环。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DPassAndNoLoopTest,
	"HeroKill.S29D.Delayed.PassSkipsAndNoLoop", HeroKillS29D::Flags)
bool FHeroKillS29DPassAndNoLoopTest::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;

	// 29D-09：五席环，席 0 传雷跳过死亡席 1、已有雷席 2、免疫席 3 → 交给席 4。
	FHKBattleFlowStartConfig Cfg;
	if (!MakeConfig(Cfg, 29490, 5, 1, {
		{Lightning, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 3},
		{Lightning, EHeroKillCardSuit::Heart, 2}, {Strike, EHeroKillCardSuit::Club, 4},
		{Strike, EHeroKillCardSuit::Club, 5},
		{Strike, EHeroKillCardSuit::Heart, 7, 10}
	})) return false;
	Cfg.SeatProfiles.FindOrAdd(3).bImmuneToThunder = true;
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
	const int32 L0 = FindHand(K, 0, Lightning);
	const int32 L2 = FindHand(K, 2, Lightning);
	TestTrue(TEXT("席 0 挂雷"), K.TryPlaceDelayedTrick(0, 0, L0, Lightning, true, Err));
	TestTrue(TEXT("受限击杀席 1"), K.TryLoseHp(1, 4, TEXT("S29D"), Err) && DeclineAll(K, Err) && !K.FindPlayer(1)->bAlive);
	TestTrue(TEXT("席 2 挂雷"), AdvanceUntilSeatPlay(K, 2, Err) && K.TryPlaceDelayedTrick(2, 2, L2, Lightning, true, Err));
	if (!TestTrue(TEXT("推进至席 0 判定"), AdvanceUntilSeatJudgment(K, 0, Err))) return false;
	if (!TestTrue(TEXT("放弃无懈"), DeclineAll(K, Err))) return false;
	TestTrue(TEXT("跳过 1/2/3 直达席 4"), K.GetZones().GetJudgmentCards(4).Contains(L0)
		&& K.GetZones().GetJudgmentCards(1).IsEmpty() && K.GetZones().GetJudgmentCards(3).IsEmpty());
	TestTrue(TEXT("J11 记录 0→4"), K.GetPublishedFacts().ContainsByPredicate([&](const FHKAtomicFactRecord& F)
	{
		return F.Moment == M::J11 && F.UnitIndex == static_cast<uint64>(L0)
			&& F.Participants.ActorSeat == 0 && F.Participants.AffectedSeat == 4;
	}));
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));

	// 29D-10：两席均免疫/无人可接，分别测自身合法（留回）与自身免疫（弃置）。
	for (int32 SelfImmune = 0; SelfImmune < 2; ++SelfImmune)
	{
		FHKBattleFlowStartConfig NoCfg;
		if (!MakeConfig(NoCfg, 29495 + SelfImmune, 2, 1, {
			{Lightning, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 3},
			{Strike, EHeroKillCardSuit::Heart, 7, 6}
		})) return false;
		NoCfg.SeatProfiles.FindOrAdd(1).bImmuneToThunder = true;
		NoCfg.SeatProfiles.FindOrAdd(0).bImmuneToThunder = SelfImmune != 0;
		FHKBattleFlowKernel NK;
		if (!TestTrue(TEXT("开局"), NK.TryStart(NoCfg, Err))) { AddError(Err); return false; }
		const int32 NL = FindHand(NK, 0, Lightning);
		TestTrue(TEXT("挂雷"), NK.TryPlaceDelayedTrick(0, 0, NL, Lightning, true, Err));
		if (!TestTrue(TEXT("进席 0 判定"), FinishCurrentTurn(NK, Err) && AdvanceUntilSeatJudgment(NK, 0, Err))) return false;
		if (!TestTrue(TEXT("放弃无懈"), DeclineAll(NK, Err))) return false;
		if (SelfImmune)
		{
			TestTrue(TEXT("自身亦免疫则弃置不循环"), NK.GetZones().GetDiscardPile().Contains(NL)
				&& NK.GetZones().GetJudgmentCards(0).IsEmpty() && !NK.HasOpenRequest());
		}
		else
		{
			TestTrue(TEXT("自身合法则留回不循环"), NK.GetZones().GetJudgmentCards(0).Contains(NL) && !NK.HasOpenRequest());
			TestTrue(TEXT("记录留回自身防循环"), NK.GetExecutionLog().ContainsByPredicate([](const FString& L)
			{
				return L.Contains(TEXT("ThunderStayedSelfNoLoop"));
			}));
		}
		TestTrue(TEXT("守恒"), NK.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 29D-11 & 29D-12：雷伤濒死救回后取得致伤雷（与判定牌分开、不二次弃置）；雷伤终局不再开取得或下张窗口。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DClaimAndTerminalTest,
	"HeroKill.S29D.Delayed.RescueClaimAndTerminal", HeroKillS29D::Flags)
bool FHeroKillS29DClaimAndTerminalTest::RunTest(const FString&)
{
	using namespace HeroKillS29D;
	FString Err;

	// 29D-11：席 1（非真人，Ally，2 血）挂雷，翻黑桃 5 爆 3 伤至 -1，连续吃 2 药救回后取得雷实体。
	FHKBattleFlowStartConfig Cfg;
	if (!MakeConfig(Cfg, 29510, 3, 1, {
		{Strike, EHeroKillCardSuit::Club, 3}, {Lightning, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 4},
		{Peach, EHeroKillCardSuit::Heart, 3}, {Peach, EHeroKillCardSuit::Heart, 4}, // 席 1 首回合摸 2（药×2）
		{Strike, EHeroKillCardSuit::Diamond, 6, 2}, // 席 2 首回合摸 2
		{Strike, EHeroKillCardSuit::Diamond, 7, 2}, // 席 0 次回合摸 2
		{Strike, EHeroKillCardSuit::Spade, 5}, // 席 1 次回合判雷 ♠5
		{Strike, EHeroKillCardSuit::Diamond, 8, 4}
	})) return false;
	Cfg.Seats[1].InitialHp = 2;
	Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
	// 受限监听模拟 H09 取得致伤底牌，正式集权来源留 32F 复验。
	FHKFlowListenerSpec Claim;
	Claim.Registration.Category = EHKSourceCategory::Innate; Claim.Registration.OwnerSeat = 1;
	Claim.Registration.SkillId = TEXT("SK_CLAIM_THUNDER"); Claim.Registration.HandlerId = TEXT("EFF_CLAIM");
	Claim.Registration.ListenMoment = M::H09;
	Claim.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	Claim.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Claim.Registration.bMandatory = true;
	Claim.Action = EHKFlowListenerAction::ClaimSettlementBaseCard;
	Cfg.Listeners.Add(Claim);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
	const int32 Light1 = FindHand(K, 1, Lightning);
	if (!TestTrue(TEXT("席 1 挂雷"), AdvanceUntilSeatPlay(K, 1, Err) && K.TryPlaceDelayedTrick(1, 1, Light1, Lightning, true, Err))) return false;
	if (!TestTrue(TEXT("回到席 1 判定"), AdvanceUntilSeatJudgment(K, 1, Err))) return false;
	while (K.GetOpenFlowRequestKind() == R::NullifyRespond)
	{
		if (!TestTrue(TEXT("跳过无懈"), K.SubmitDecision(Reply(K, false), Err))) return false;
	}
	TestEqual(TEXT("雷爆濒死求药"), K.GetOpenFlowRequestKind(), R::DyingRescue);
	int32 PeachesUsed = 0;
	while (K.GetOpenFlowRequestKind() == R::DyingRescue)
	{
		const int32 PId = FindHand(K, K.GetOpenRequest().ResponderSeat, Peach);
		if (!TestTrue(TEXT("交正式药救援"), K.SubmitDecision(Reply(K, PId > 0, PId), Err))) { AddError(Err); return false; }
		if (PId > 0) ++PeachesUsed;
	}
	TestEqual(TEXT("交出两张药从 -1 经 0 回 1"), PeachesUsed, 2);
	TestEqual(TEXT("席 1 存活 1 血"), K.FindPlayer(1)->CurrentHp, 1);
	TestTrue(TEXT("致伤雷牌入席 1 手牌且未入弃牌"), K.GetZones().GetHandCards(1).Contains(Light1)
		&& !K.GetZones().GetDiscardPile().Contains(Light1));
	// 弃牌堆含 2 张救援桃与 1 张独立弃置的判定牌（不含已被取得的致伤雷）。
	int32 NonPeachDiscard = 0;
	for (int32 DId : K.GetZones().GetDiscardPile())
	{
		const auto* DC = K.GetZones().FindEntityCard(DId);
		if (DC && DC->CardId != Peach)
		{
			NonPeachDiscard = DId;
		}
	}
	TestEqual(TEXT("弃牌堆含 2 张救援桃与 1 张判定牌"), K.GetZones().GetDiscardPile().Num(), 3);
	TestTrue(TEXT("判定牌独立入弃牌且不入席 1 手牌"), NonPeachDiscard > 0 && NonPeachDiscard != Light1
		&& !K.GetZones().GetHandCards(1).Contains(NonPeachDiscard));
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));

	// 29D-12：真人席 0（3 血）同时挂有画地与手捧雷，雷先炸死真人 → 立即 EnemyWin，不开取得或画地窗口。
	FHKBattleFlowStartConfig TCfg;
	if (!MakeConfig(TCfg, 29520, 2, 1, {
		{Lightning, EHeroKillCardSuit::Spade, 1}, {Imprison, EHeroKillCardSuit::Spade, 6},
		{Strike, EHeroKillCardSuit::Heart, 5, 2}, // 席 1 首回合摸 2
		{Strike, EHeroKillCardSuit::Spade, 5}, // 席 0 次回合判雷 ♠5 炸死
		{Strike, EHeroKillCardSuit::Diamond, 7, 4}
	})) return false;
	TCfg.Seats[0].InitialHp = 3;
	FHKFlowListenerSpec TermClaim = Claim;
	TermClaim.Registration.OwnerSeat = 0;
	TCfg.Listeners.Add(TermClaim);
	FHKBattleFlowKernel TK;
	if (!TestTrue(TEXT("开局"), TK.TryStart(TCfg, Err))) { AddError(Err); return false; }
	const int32 TL = FindHand(TK, 0, Lightning);
	const int32 TI = FindHand(TK, 1, Imprison);
	// 先受限预置底层画地，再正式放置顶层雷 → 席 0 判定阶段按 LIFO 先结算雷。
	TestTrue(TEXT("预置底层画地于席 0"), TK.TestOnly_PlaceDelayedTrickSetup(0, TI, Imprison, false, Err));
	TestTrue(TEXT("席 0 正式后放雷于自身"), TK.TryPlaceDelayedTrick(0, 0, TL, Lightning, true, Err));
	if (!TestTrue(TEXT("进席 0 判定"), FinishCurrentTurn(TK, Err) && AdvanceUntilSeatJudgment(TK, 0, Err))) return false;
	if (!TestTrue(TEXT("放弃无懈并拒绝求药"), DeclineAll(TK, Err))) return false;
	TestEqual(TEXT("真人雷死立即 EnemyWin"), TK.GetOutcome(), EHKBattleOutcome::EnemyWin);
	TestFalse(TEXT("终局无残留请求"), TK.HasOpenRequest());
	TestFalse(TEXT("终局未再取得雷牌"), TK.GetZones().GetHandCards(0).Contains(TL));
	TestEqual(TEXT("仅雷触发 J09，未开画地窗口"), CountMoment(TK, M::J09), 1);
	TestTrue(TEXT("守恒"), TK.GetZones().VerifyConservation(Err));
	return true;
}
#endif
