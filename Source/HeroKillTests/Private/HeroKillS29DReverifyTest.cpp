// 职责：对正式画地为牢与手捧雷逐牌复跑 Step 29B-01～11 适用行（含 0～3 层、七席跨零、正式自挂 N02 死亡、真人 N02 终局、跨挂起预算超限与 C03/M02/N03/N04 共 14 条挂起恢复）。
// 依赖：HeroKillData、统一战斗内核与 UE 自动化。仅在编辑器测试中运行。
#include "HeroKillS29OfficialData.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29DReverify
{
	using M = EHKAtomicMoment;
	using R = EHKFlowRequestKind;
	constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* Strike = TEXT("CARD_STRIKE");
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

	bool MakeCfg(FHKBattleFlowStartConfig& Cfg, uint64 Seed, int32 Seats, int32 OpeningPerSeat,
		const TArray<FDeckCard>& DeckCards)
	{
		const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
			FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), HeroKillS29OfficialData::OfficialRequest());
		if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid()) return false;
		const auto& Snap = *Loaded.Snapshot;
		Cfg.BattleId = Cfg.BattleSeed = Seed;
		Cfg.RuleSetId = Snap.RuleSetId;
		Cfg.ContentVersion = Snap.ContentVersion;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningPerSeat;
		Cfg.bStartInPlayPhase = true;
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
		for (const TCHAR* Id : {Strike, Nullify, Imprison, Lightning})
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

	int32 FindHand(const FHKBattleFlowKernel& K, int32 Seat, const TCHAR* CardId, int32 Exclude = 0)
	{
		for (int32 Id : K.GetZones().GetHandCards(Seat))
		{
			const auto* C = K.GetZones().FindEntityCard(Id);
			if (C && C->CardId == CardId && Id != Exclude) return Id;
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
		Test.TestTrue(TEXT("拒绝不改牌区与序号"), Z.GetLastMoveSeq() == O.GetLastMoveSeq()
			&& Z.GetDrawPile() == O.GetDrawPile() && Z.GetDiscardPile() == O.GetDiscardPile()
			&& Z.GetSettlementPile() == O.GetSettlementPile());
		for (int32 S = 0; S < Z.GetSeatCount(); ++S)
		{
			Test.TestTrue(TEXT("拒绝不改各席手牌判定和体力"), Z.GetHandCards(S) == O.GetHandCards(S)
				&& Z.GetJudgmentCards(S) == O.GetJudgmentCards(S)
				&& K.FindPlayer(S)->CurrentHp == Before.FindPlayer(S)->CurrentHp);
		}
		Test.TestTrue(TEXT("拒绝不改请求帧预算与事实"), K.GetOpenRequest().RequestSeq == Before.GetOpenRequest().RequestSeq
			&& K.TestOnly_GetFrameStackSnapshot() == Before.TestOnly_GetFrameStackSnapshot()
			&& K.GetBudget().UsedCount == Before.GetBudget().UsedCount
			&& K.GetBudget().ReservedCount == Before.GetBudget().ReservedCount
			&& K.GetPublishedFacts().Num() == Before.GetPublishedFacts().Num());
		for (const auto& Inst : Before.GetRegistry().GetAllInstances())
		{
			const auto* Cur = K.GetRegistry().FindInstance(Inst.SourceInstanceId);
			Test.TestTrue(TEXT("拒绝不改来源次数"), Cur && Cur->UsedThisTurn == Inst.UsedThisTurn
				&& Cur->UsedThisMatch == Inst.UsedThisMatch);
		}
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

	bool AdvanceToSeatPhase(FHKBattleFlowKernel& K, int32 TargetSeat, EHeroKillTurnPhase TargetPhase, FString& Err, bool bStopOnRequest = false)
	{
		for (int32 Guard = 0; Guard < 60 && !(K.GetTurnOwnerSeat() == TargetSeat && K.GetPhase() == TargetPhase); ++Guard)
		{
			if (K.GetOutcome() != EHKBattleOutcome::InProgress) return false;
			if (!bStopOnRequest && !DeclineAll(K, Err)) return false;
			if (K.HasOpenRequest()) return true;
			const int32 Cur = K.GetTurnOwnerSeat();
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
		return K.GetTurnOwnerSeat() == TargetSeat && K.GetPhase() == TargetPhase;
	}

	int32 CountMoment(const FHKBattleFlowKernel& K, M Moment)
	{
		int32 N = 0;
		for (const auto& F : K.GetPublishedFacts()) if (F.Moment == Moment) ++N;
		return N;
	}

	FHKFlowListenerSpec MakeListener(int32 Seat, M Moment, EHKFlowListenerAction Action, int32 Param = 1)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = Seat;
		Spec.Registration.SkillId = TEXT("SK_S29D_REV");
		Spec.Registration.HandlerId = TEXT("EFF_S29D_REV");
		Spec.Registration.ListenMoment = Moment;
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.LimitPerTurn = 1;
		Spec.bAskConfirm = true;
		Spec.Action = Action;
		Spec.IntParam = Param;
		return Spec;
	}

	void LogResumeState(FAutomationTestBase& Test, const FHKBattleFlowKernel& K, const TCHAR* Card, M Moment, int32 Layer)
	{
		Test.AddInfo(FString::Printf(TEXT("29D-13[%s:%d/L%d] top=%llu parent=%llu req=%llu seat=%d used=%d res=%d stack=%s"),
			Card, static_cast<int32>(Moment), Layer, K.GetOpenRequestOwnerEventId(), K.GetTopFrameParentEventId(),
			K.GetOpenRequest().RequestSeq, K.GetOpenRequest().ResponderSeat,
			K.GetBudget().UsedCount, K.GetBudget().ReservedCount, *K.TestOnly_GetFrameStackSnapshot()));
	}
}

// 29D-13A（29B-01/03/04）：画地、雷各跑 0～3 层无懈，席 1 首弃次付，席 2 两付，并核画地同回合阶段。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DReverifyThreeLayerTest,
	"HeroKill.S29D.Reverify29B.ThreeLayerAndRedecide", HeroKillS29DReverify::Flags)
bool FHeroKillS29DReverifyThreeLayerTest::RunTest(const FString&)
{
	using namespace HeroKillS29DReverify;
	FString Err;
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		const TCHAR* Card = IsThunder ? Lightning : Imprison;
		for (int32 TargetLayers = 0; TargetLayers <= 3; ++TargetLayers)
		{
			FHKBattleFlowStartConfig Cfg;
			if (!MakeCfg(Cfg, 29600 + IsThunder * 10 + TargetLayers, 3, 2, {
				// 3 席各 2 张：席 0(延时, 杀)、席 1(杀, 无懈)、席 2(无懈, 无懈)
				{Card, EHeroKillCardSuit::Spade, 1}, {Strike, EHeroKillCardSuit::Club, 2}, {Nullify, EHeroKillCardSuit::Club, 12},
				{Strike, EHeroKillCardSuit::Club, 3}, {Nullify, EHeroKillCardSuit::Spade, 12}, {Nullify, EHeroKillCardSuit::Diamond, 12},
				{Strike, EHeroKillCardSuit::Spade, 5, 10}
			})) return false;
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
			const int32 DelayId = FindHand(K, 0, Card);
			const int32 Target = IsThunder ? 0 : 1;
			TestTrue(TEXT("挂延时"), K.TryPlaceDelayedTrick(0, Target, DelayId, Card, IsThunder != 0, Err));
			const int32 BaseN02 = CountMoment(K, M::N02);
			const int32 BaseN03 = CountMoment(K, M::N03);
			const int32 BaseN04 = CountMoment(K, M::N04);
			const int32 BaseJ04 = CountMoment(K, M::J04);
			if (!TestTrue(TEXT("进入目标判定"), AdvanceToSeatPhase(K, Target, EHeroKillTurnPhase::Judgment, Err))) return false;
			const int32 JudgeTurn = K.GetTurnNumber();

			int32 Paid = 0;
			bool bSeat1DeclinedFirst = false;
			while (K.GetOpenFlowRequestKind() == R::NullifyRespond)
			{
				const int32 Seat = K.GetOpenRequest().ResponderSeat;
				int32 PayCard = 0;
				if (Paid == 0 && TargetLayers >= 1)
				{
					if (Seat == 1 && !bSeat1DeclinedFirst) { bSeat1DeclinedFirst = true; }
					else if (Seat == 2) PayCard = FindHand(K, 2, Nullify);
				}
				else if (Paid == 1 && TargetLayers >= 2 && Seat == 1)
				{
					PayCard = FindHand(K, 1, Nullify);
				}
				else if (Paid == 2 && TargetLayers >= 3 && Seat == 2)
				{
					PayCard = FindHand(K, 2, Nullify);
				}
				if (PayCard > 0) ++Paid;
				if (!TestTrue(TEXT("提交无懈"), K.SubmitDecision(Reply(K, PayCard > 0, PayCard), Err))) { AddError(Err); return false; }
			}
			// 雷局席 2 经过自身回合摸牌后仍持手牌，因此第 3 层仍询问席 2（3/6/8/11）；画地局第 3 层席 2 已空手跳过（3/5/6/7）。
			const int32 ExpectedN02[4] = {3, IsThunder ? 6 : 5, IsThunder ? 8 : 6, IsThunder ? 11 : 7};
			TestEqual(TEXT("实际付款层数"), Paid, TargetLayers);
			TestEqual(TEXT("N02 询问次数"), CountMoment(K, M::N02) - BaseN02, ExpectedN02[TargetLayers]);
			TestEqual(TEXT("N03 逐张发布"), CountMoment(K, M::N03) - BaseN03, TargetLayers);
			TestEqual(TEXT("N04 仅发一次"), CountMoment(K, M::N04) - BaseN04, 1);
			TestEqual(TEXT("奇数层不翻牌、偶数层恰翻一次"), CountMoment(K, M::J04) - BaseJ04, (TargetLayers % 2 == 1) ? 0 : 1);
			if (TargetLayers % 2 == 1)
			{
				if (IsThunder) TestTrue(TEXT("奇数层雷传递不炸"), K.FindPlayer(0)->CurrentHp == 4 && K.GetZones().GetJudgmentCards(1).Contains(DelayId));
				else
				{
					TestTrue(TEXT("奇数层画地弃置"), K.GetZones().GetDiscardPile().Contains(DelayId));
					TestTrue(TEXT("同回合摸牌"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Draw);
					TestTrue(TEXT("同回合正常进入出牌未跳过"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Play);
				}
			}
			else
			{
				if (IsThunder) TestEqual(TEXT("偶数层雷爆扣 3 血"), K.FindPlayer(0)->CurrentHp, 1);
				else
				{
					TestTrue(TEXT("偶数层画地弃置"), K.GetZones().GetDiscardPile().Contains(DelayId));
					TestTrue(TEXT("同回合摸牌"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Draw);
					TestTrue(TEXT("同回合跳过出牌直达弃牌"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Discard);
				}
			}
			TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
		}
	}
	return true;
}

// 29D-13B（29B-02/07/10/11）：七席跨零、正式自挂非终局 N02 死亡、真人 N02 死亡终局、跨挂起预算超限。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DReverifySeatsDeathTest,
	"HeroKill.S29D.Reverify29B.SeatsDeathAndBudget", HeroKillS29DReverify::Flags)
bool FHeroKillS29DReverifySeatsDeathTest::RunTest(const FString&)
{
	using namespace HeroKillS29DReverify;
	FString Err;

	// 29B-02：七席跨零（席 1 死亡；画地由席 5 挂席 6，雷由席 6 自挂，均从 6 起跨 6->0 并跳过席 1）。
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		const TCHAR* Card = IsThunder ? Lightning : Imprison;
		FHKBattleFlowStartConfig Cfg;
		if (!MakeCfg(Cfg, 29620 + IsThunder, 7, 1, {
			{Strike, EHeroKillCardSuit::Club, 2}, {Strike, EHeroKillCardSuit::Club, 3},
			{Strike, EHeroKillCardSuit::Club, 4}, {Strike, EHeroKillCardSuit::Club, 5},
			{Strike, EHeroKillCardSuit::Club, 6},
			{IsThunder ? Strike : Card, EHeroKillCardSuit::Club, 7},
			{IsThunder ? Card : Strike, EHeroKillCardSuit::Spade, 1},
			{Strike, EHeroKillCardSuit::Heart, 5, 18}
		})) return false;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("七席开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
		TestTrue(TEXT("受限击杀席 1"), K.TryLoseHp(1, 4, TEXT("S29DR"), Err) && DeclineAll(K, Err) && !K.FindPlayer(1)->bAlive);
		const int32 Placer = IsThunder ? 6 : 5;
		if (!TestTrue(TEXT("到达放牌席出牌"), AdvanceToSeatPhase(K, Placer, EHeroKillTurnPhase::Play, Err))) return false;
		const int32 DelayId = FindHand(K, Placer, Card);
		TestTrue(TEXT("放置延时于席 6"), K.TryPlaceDelayedTrick(Placer, 6, DelayId, Card, IsThunder != 0, Err));
		if (!TestTrue(TEXT("进入席 6 判定"), AdvanceToSeatPhase(K, 6, EHeroKillTurnPhase::Judgment, Err))) return false;
		TArray<int32> Order;
		while (K.GetOpenFlowRequestKind() == R::NullifyRespond)
		{
			Order.Add(K.GetOpenRequest().ResponderSeat);
			if (!TestTrue(TEXT("放弃"), K.SubmitDecision(Reply(K, false), Err))) return false;
		}
		TestEqual(TEXT("两牌均从席 6 跨零跳死席 1"), Order, TArray<int32>({6, 0, 2, 3, 4, 5}));
		TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 29B-07：两牌均走正式放置 + 自然轮转，非终局宿主席 1 在 N02 死亡 → 停问、无 J04、原实体入弃牌、不退款继续。
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		const TCHAR* Card = IsThunder ? Lightning : Imprison;
		FHKBattleFlowStartConfig DCfg;
		if (!MakeCfg(DCfg, 29630 + IsThunder, 3, 1, {
			{IsThunder ? Strike : Card, EHeroKillCardSuit::Spade, 1},
			{IsThunder ? Card : Strike, EHeroKillCardSuit::Club, 3},
			{Strike, EHeroKillCardSuit::Club, 4},
			{Strike, EHeroKillCardSuit::Heart, 5, 10}
		})) return false;
		DCfg.Seats[1].InitialHp = 1;
		auto KillSpec = MakeListener(2, M::N02, EHKFlowListenerAction::DealSkillDamage, 1);
		KillSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		KillSpec.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
		KillSpec.Registration.bMandatory = true;
		KillSpec.bAskConfirm = false;
		DCfg.Listeners.Add(KillSpec);
		FHKBattleFlowKernel DK;
		if (!TestTrue(TEXT("开局"), DK.TryStart(DCfg, Err))) { AddError(Err); return false; }
		int32 DelayId = 0;
		if (IsThunder)
		{
			if (!TestTrue(TEXT("席 1 进入出牌正式自挂雷"), AdvanceToSeatPhase(DK, 1, EHeroKillTurnPhase::Play, Err))) return false;
			DelayId = FindHand(DK, 1, Lightning);
			TestTrue(TEXT("席 1 正式自挂手捧雷"), DK.TryPlaceDelayedTrick(1, 1, DelayId, Lightning, true, Err));
		}
		else
		{
			DelayId = FindHand(DK, 0, Imprison);
			TestTrue(TEXT("席 0 正式放画地于席 1"), DK.TryPlaceDelayedTrick(0, 1, DelayId, Imprison, false, Err));
		}
		if (!TestTrue(TEXT("自然推进至席 1 判定"), AdvanceToSeatPhase(DK, 1, EHeroKillTurnPhase::Judgment, Err))) return false;
		while (DK.GetOpenFlowRequestKind() == R::DyingRescue)
		{
			if (!TestTrue(TEXT("拒绝救援使宿主死亡"), DK.SubmitDecision(Reply(DK, false), Err))) return false;
		}
		TestTrue(TEXT("宿主阵亡后停问且未故障"), DK.GetOutcome() == EHKBattleOutcome::InProgress
			&& !DK.FindPlayer(1)->bAlive && !DK.HasOpenRequest());
		TestEqual(TEXT("未继续翻牌 J04"), CountMoment(DK, M::J04), 0);
		TestTrue(TEXT("死亡清理原延时实体入弃牌且无滞留"), DK.GetZones().GetDiscardPile().Contains(DelayId)
			&& DK.GetZones().GetJudgmentCards(1).IsEmpty() && DK.GetZones().GetSettlementPile().IsEmpty());
		TestTrue(TEXT("对局可继续推进到席 2"), AdvanceToSeatPhase(DK, 2, EHeroKillTurnPhase::Play, Err));
		TestTrue(TEXT("守恒"), DK.GetZones().VerifyConservation(Err));
	}

	// 29B-11：两牌反制 N02 期间真人宿主（席 0，1 血）阵亡 → EnemyWin、停问、无 J04/J11。
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		const TCHAR* Card = IsThunder ? Lightning : Imprison;
		FHKBattleFlowStartConfig HCfg;
		if (!MakeCfg(HCfg, 29635 + IsThunder, 3, 1, {
			{IsThunder ? Card : Strike, EHeroKillCardSuit::Spade, 1},
			{IsThunder ? Strike : Card, EHeroKillCardSuit::Club, 3},
			{Strike, EHeroKillCardSuit::Club, 4},
			{Strike, EHeroKillCardSuit::Heart, 5, 10}
		})) return false;
		HCfg.Seats[0].InitialHp = 1;
		auto KillHuman = MakeListener(2, M::N02, EHKFlowListenerAction::DealSkillDamage, 1);
		KillHuman.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		KillHuman.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
		KillHuman.Registration.bMandatory = true;
		KillHuman.bAskConfirm = false;
		HCfg.Listeners.Add(KillHuman);
		FHKBattleFlowKernel HK;
		if (!TestTrue(TEXT("真人 N02 死亡局开局"), HK.TryStart(HCfg, Err))) { AddError(Err); return false; }
		if (IsThunder)
		{
			TestTrue(TEXT("真人席 0 自挂雷"), HK.TryPlaceDelayedTrick(0, 0, FindHand(HK, 0, Lightning), Lightning, true, Err));
		}
		else
		{
			if (!TestTrue(TEXT("席 1 进入出牌"), AdvanceToSeatPhase(HK, 1, EHeroKillTurnPhase::Play, Err))) return false;
			TestTrue(TEXT("席 1 放画地于真人席 0"), HK.TryPlaceDelayedTrick(1, 0, FindHand(HK, 1, Imprison), Imprison, false, Err));
		}
		if (!TestTrue(TEXT("自然进入真人席 0 判定"), AdvanceToSeatPhase(HK, 0, EHeroKillTurnPhase::Judgment, Err))) return false;
		while (HK.GetOpenFlowRequestKind() == R::DyingRescue)
		{
			if (!TestTrue(TEXT("拒绝救援真人阵亡"), HK.SubmitDecision(Reply(HK, false), Err))) return false;
		}
		TestEqual(TEXT("反制期真人死亡立即 EnemyWin"), HK.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestFalse(TEXT("终局立即停问无残留"), HK.HasOpenRequest());
		TestEqual(TEXT("终局无翻牌 J04"), CountMoment(HK, M::J04), 0);
		TestEqual(TEXT("终局无传递 J11"), CountMoment(HK, M::J11), 0);
		TestTrue(TEXT("守恒"), HK.GetZones().VerifyConservation(Err));
	}

	// 29B-10：两牌在真实无懈提交后跨挂起累计预算超限 → BudgetExceeded、核实已付/未付实体、N03 与预留归零。
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		const TCHAR* Card = IsThunder ? Lightning : Imprison;
		FHKBattleFlowStartConfig BCfg;
		if (!MakeCfg(BCfg, 29640 + IsThunder, 3, 2, {
			{Card, EHeroKillCardSuit::Spade, 1}, {Nullify, EHeroKillCardSuit::Club, 12}, {Strike, EHeroKillCardSuit::Club, 2},
			{Strike, EHeroKillCardSuit::Club, 3}, {Nullify, EHeroKillCardSuit::Spade, 12}, {Strike, EHeroKillCardSuit::Club, 4},
			{Strike, EHeroKillCardSuit::Heart, 5, 10}
		})) return false;
		BCfg.MaxRootBudget = 5;
		auto BC03 = MakeListener(2, M::C03, EHKFlowListenerAction::DrawCards); BC03.Registration.SkillId = TEXT("SK_S29D_B_C03");
		auto BM02 = MakeListener(2, M::M02, EHKFlowListenerAction::DrawCards); BM02.Registration.SkillId = TEXT("SK_S29D_B_M02");
		auto BN03 = MakeListener(2, M::N03, EHKFlowListenerAction::DrawCards); BN03.Registration.SkillId = TEXT("SK_S29D_B_N03");
		BCfg.Listeners.Add(BC03);
		BCfg.Listeners.Add(BM02);
		BCfg.Listeners.Add(BN03);
		FHKBattleFlowKernel BK;
		if (!TestTrue(TEXT("预算超限局开局"), BK.TryStart(BCfg, Err))) { AddError(Err); return false; }
		const int32 DelayId = FindHand(BK, 0, Card);
		const int32 N1 = FindHand(BK, 1, Nullify);
		const int32 Target = IsThunder ? 0 : 1;
		TestTrue(TEXT("挂延时"), BK.TryPlaceDelayedTrick(0, Target, DelayId, Card, IsThunder != 0, Err));
		if (!TestTrue(TEXT("进目标判定"), AdvanceToSeatPhase(BK, Target, EHeroKillTurnPhase::Judgment, Err))) return false;
		bool bHitFault = false;
		int32 Paid = 0;
		for (int32 Step = 0; Step < 20 && BK.HasOpenRequest(); ++Step)
		{
			const auto Kind = BK.GetOpenFlowRequestKind();
			const bool bPay = (Kind == R::NullifyRespond && Paid == 0 && BK.GetOpenRequest().ResponderSeat == 1);
			const int32 PayId = bPay ? N1 : 0;
			const bool bAccept = bPay || (Kind == R::WindowSkillConfirm);
			if (!BK.SubmitDecision(Reply(BK, bAccept, PayId), Err))
			{
				bHitFault = (BK.GetOutcome() == EHKBattleOutcome::Faulted);
				break;
			}
			if (bPay) ++Paid;
		}
		TestTrue(TEXT("真实无懈跨挂起触发预算超限封口"), bHitFault);
		TestEqual(TEXT("故障码为 BudgetExceeded"), BK.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
		TestEqual(TEXT("预算封口后无挂起预留"), BK.GetBudget().ReservedCount, 0);
		// 未支付成功则 N1 必在手牌，已支付则 N1 必离开手牌且 N03 不超过 Paid。
		TestTrue(TEXT("无懈实体状态与 N03 一致"), Paid == 0
			? (BK.GetZones().GetHandCards(1).Contains(N1) && CountMoment(BK, M::N03) == 0)
			: (!BK.GetZones().GetHandCards(1).Contains(N1) && CountMoment(BK, M::N03) <= Paid));
	}
	return true;
}

// 29D-13C（29B-05/06）：画地与雷各跑 C03/L1、M02/L1,2、N03/L1,2、N04/L0,1 共 14 条挂起恢复分支。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS29DReverifyResumeTest,
	"HeroKill.S29D.Reverify29B.PublishResume", HeroKillS29DReverify::Flags)
bool FHeroKillS29DReverifyResumeTest::RunTest(const FString&)
{
	using namespace HeroKillS29DReverify;
	FString Err;
	struct FCase { M Moment; int32 Layers; };
	const FCase Cases[] = {
		{M::C03, 1}, {M::M02, 1}, {M::M02, 2}, {M::N03, 1}, {M::N03, 2}, {M::N04, 0}, {M::N04, 1}
	};
	for (int32 IsThunder = 0; IsThunder < 2; ++IsThunder)
	{
		const TCHAR* Card = IsThunder ? Lightning : Imprison;
		for (int32 Ci = 0; Ci < UE_ARRAY_COUNT(Cases); ++Ci)
		{
			const FCase C = Cases[Ci];
			FHKBattleFlowStartConfig Cfg;
			if (!MakeCfg(Cfg, 29700 + IsThunder * 20 + Ci, 3, 2, {
				// 3 席轮转：席 0(Card, N0)、席 1(N1, Strike)、席 2(Strike, Strike)
				{Card, EHeroKillCardSuit::Spade, 1}, {Nullify, EHeroKillCardSuit::Club, 12}, {Strike, EHeroKillCardSuit::Club, 2},
				{Nullify, EHeroKillCardSuit::Spade, 12}, {Strike, EHeroKillCardSuit::Club, 3}, {Strike, EHeroKillCardSuit::Club, 4},
				{Strike, EHeroKillCardSuit::Spade, 5, 12}
			})) return false;
			Cfg.Listeners.Add(MakeListener(2, C.Moment, EHKFlowListenerAction::DrawCards));
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
			const int32 DelayId = FindHand(K, 0, Card);
			const int32 N0 = FindHand(K, 0, Nullify);
			const int32 N1 = FindHand(K, 1, Nullify);
			const int32 Target = IsThunder ? 0 : 1;
			TestTrue(TEXT("放延时"), K.TryPlaceDelayedTrick(0, Target, DelayId, Card, IsThunder != 0, Err));
			const int32 BaseN02 = CountMoment(K, M::N02);
			const int32 BaseN03 = CountMoment(K, M::N03);
			const int32 BaseN04 = CountMoment(K, M::N04);
			const int32 BaseJ04 = CountMoment(K, M::J04);
			if (!TestTrue(TEXT("进目标判定"), AdvanceToSeatPhase(K, Target, EHeroKillTurnPhase::Judgment, Err))) return false;
			const int32 JudgeTurn = K.GetTurnNumber();

			FHKFlowDecisionSubmission LastNullify;
			uint64 Chain = 0;
			int32 Paid = 0;
			bool bSawChild = false;
			while (K.HasOpenRequest())
			{
				const auto Kind = K.GetOpenFlowRequestKind();
				if (Kind == R::NullifyRespond)
				{
					if (Chain == 0) Chain = K.GetOpenRequestOwnerEventId();
					const int32 Seat = K.GetOpenRequest().ResponderSeat;
					int32 Use = 0;
					if (Paid == 0 && C.Layers >= 1 && Seat == 1) Use = N1;
					else if (Paid == 1 && C.Layers >= 2 && Seat == 0) Use = N0;
					LastNullify = Reply(K, Use > 0, Use);
					if (Use > 0) ++Paid;
					if (!TestTrue(TEXT("无懈选择"), K.SubmitDecision(LastNullify, Err))) { AddError(Err); return false; }
				}
				else if (Kind == R::WindowSkillConfirm)
				{
					const bool bIsTarget = !bSawChild && Chain != 0 && (
						C.Moment == M::C03 ? (K.GetPublishedFacts().FindByPredicate([](const FHKAtomicFactRecord& F){ return F.Moment == M::C03 && F.EffectiveCardId == Nullify; }) != nullptr) :
						C.Moment == M::M02 ? (K.GetZones().GetDiscardPile().Contains(N1) && CountMoment(K, M::N03) - BaseN03 == 0) :
						K.GetPublishedFacts().Last().Moment == C.Moment);
					if (!bIsTarget)
					{
						if (!TestTrue(TEXT("跳过非目标确认"), K.SubmitDecision(Reply(K, false), Err))) { AddError(Err); return false; }
						continue;
					}
					bSawChild = true;
					LogResumeState(*this, K, Card, C.Moment, C.Layers);
					const auto Child = Reply(K, true);
					const int32 AskedBefore = CountMoment(K, M::N02);
					const int32 Hand2Before = K.GetZones().GetHandCards(2).Num();
					const int32 NullifyPaidBefore = Paid;

					// 挂起期拒原始旧无懈号与错席，严格核对零副作用。
					const auto BeforeBad = K;
					TestFalse(TEXT("挂起期拒原始旧无懈号"), K.SubmitDecision(LastNullify, Err));
					auto BadSeat = Child; BadSeat.ResponderSeat = 0;
					TestFalse(TEXT("挂起期拒错席"), K.SubmitDecision(BadSeat, Err));
					CheckUnchanged(*this, K, BeforeBad);

					// 原号接受子窗，并立即拒旧子窗号（零副作用）。
					if (!TestTrue(TEXT("接受子窗"), K.SubmitDecision(Child, Err))) { AddError(Err); return false; }
					TestEqual(TEXT("监听仅执行一次摸 1"), K.GetZones().GetHandCards(2).Num(), Hand2Before + 1);
					const auto BeforeStaleChild = K;
					TestFalse(TEXT("拒旧子窗号"), K.SubmitDecision(Child, Err));
					CheckUnchanged(*this, K, BeforeStaleChild);

					// 校验恢复点：C03/M02/N03 从回合宿主席重问；N04 不重开询问。
					if (C.Moment == M::N04)
					{
						TestEqual(TEXT("N04 恢复不重开询问"), CountMoment(K, M::N02), AskedBefore);
					}
					else
					{
						TestTrue(TEXT("C03/M02/N03 恢复从宿主重问"), K.GetOpenFlowRequestKind() == R::NullifyRespond
							&& K.GetOpenRequest().ResponderSeat == Target
							&& K.GetOpenRequestOwnerEventId() == Chain
							&& K.GetOpenRequest().RequestSeq > Child.RequestSeq);
						TestEqual(TEXT("恢复不重复付款"), Paid, NullifyPaidBefore);
					}
				}
				else
				{
					if (!TestTrue(TEXT("后续跳过"), K.SubmitDecision(Reply(K, false), Err))) { AddError(Err); return false; }
				}
			}
			TestTrue(TEXT("命中目标挂起子窗"), bSawChild);
			TestEqual(TEXT("最终实际付款层数"), Paid, C.Layers);
			TestEqual(TEXT("N03 逐张发布"), CountMoment(K, M::N03) - BaseN03, C.Layers);
			TestEqual(TEXT("N04 关闭仅发一次"), CountMoment(K, M::N04) - BaseN04, 1);
			TestEqual(TEXT("奇数不翻牌、偶数恰翻一次"), CountMoment(K, M::J04) - BaseJ04, (C.Layers % 2 == 1) ? 0 : 1);
			if (C.Layers >= 1) TestTrue(TEXT("首张无懈恰入弃牌且离手"), K.GetZones().GetDiscardPile().Contains(N1) && !K.GetZones().GetHandCards(1).Contains(N1));
			if (C.Layers >= 2) TestTrue(TEXT("次张无懈恰入弃牌且离手"), K.GetZones().GetDiscardPile().Contains(N0) && !K.GetZones().GetHandCards(0).Contains(N0));
			if (C.Layers % 2 == 1)
			{
				if (IsThunder) TestTrue(TEXT("奇数雷传递且不伤不弃"), K.GetZones().GetJudgmentCards(1).Contains(DelayId) && !K.GetZones().GetDiscardPile().Contains(DelayId) && K.FindPlayer(0)->CurrentHp == 4);
				else
				{
					TestTrue(TEXT("奇数画地弃置"), K.GetZones().GetDiscardPile().Contains(DelayId));
					TestTrue(TEXT("奇数画地同回合摸牌"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Draw);
					TestTrue(TEXT("奇数画地同回合正常进出牌"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Play);
				}
			}
			else
			{
				if (IsThunder) TestTrue(TEXT("偶数雷炸 3 血且弃置"), K.FindPlayer(0)->CurrentHp == 1 && K.GetZones().GetDiscardPile().Contains(DelayId) && K.GetZones().GetJudgmentCards(0).IsEmpty());
				else
				{
					TestTrue(TEXT("偶数画地弃置"), K.GetZones().GetDiscardPile().Contains(DelayId));
					TestTrue(TEXT("偶数画地同回合摸牌"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Draw);
					TestTrue(TEXT("偶数画地同回合跳出牌直达弃牌"), K.TryAdvancePhase(Err) && K.GetTurnNumber() == JudgeTurn && K.GetPhase() == EHeroKillTurnPhase::Discard);
				}
			}
			TestTrue(TEXT("无残留且守恒"), !K.HasOpenRequest() && K.GetBudget().ReservedCount == 0 && K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Err));
		}
	}
	return true;
}
#endif
