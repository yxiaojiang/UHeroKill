// 版权与工程归属：HeroKill
// 职责：Step 19A R2/R3 回归 5 项（延时预检封口、判定预算生命周期、挂起零写入与正式回复、预算诊断保真、回复需启用定义）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS19ARegTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S19AR"); Cfg.Deck.Name = TEXT("S19A R2/R3 牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 10; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i % 2 == 0) ? TEXT("CARD_PEACH") : TEXT("CARD_DEMO_DELAY_SKIP");
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		FHKCardEffectParamOverride PeachDef; PeachDef.bEnabled = true; PeachDef.Heal = 1;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_PEACH"), PeachDef);
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19AR2DelayedTest, "HeroKill.S19A.R2.DelayedPredicatePrecheckAndPhaseFaultSeal", HeroKillS19ARegTests::Flags)
bool FHeroKillS19AR2DelayedTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS19ARegTests::MakeConfig(19201ULL);
	Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DELAY_SKIP");
	Cfg.Deck.Entries[2].CardId = TEXT("CARD_DEMO_DELAY_SKIP");
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 C0 = K.GetZones().GetHandCards(0)[0];
	const auto BeforePlace = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("空牌名不能放置"), K.TryPlaceDelayedTrick(0, 1, C0, TEXT(""), false, Err));
	TestFalse(TEXT("判定区为空也拒绝错误类型"), K.TryPlaceDelayedTrick(0, 1, C0, TEXT("CARD_DEMO_DELAY_SKIP"), true, Err));
	TestTrue(TEXT("错误由类型矛盾引起"), Err.Contains(TEXT("类型与实体牌定义矛盾")));
	TestEqual(TEXT("原牌未移动"), K.GetZones().GetLastMoveSeq(), BeforePlace);
	TestTrue(TEXT("首次放画地"), K.TryPlaceDelayedTrick(0, 1, C0, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
	const int32 C1 = K.GetZones().GetHandCards(0)[0];
	const uint64 Seq = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("同名延时禁重拒绝"), K.TryPlaceDelayedTrick(0, 1, C1, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
	TestEqual(TEXT("拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
	const auto Hand = K.GetZones().GetHandCards(0);
	const auto Pending = K.GetZones().GetJudgmentCards(1);
	const auto Used = K.GetBudget().UsedCount;
	const auto Ids = K.TestOnly_GetNextIds();
	const auto Rng = K.GetRng();
	TestFalse(TEXT("错误延时类型"), K.TryPlaceDelayedTrick(0, 1, C1, TEXT("CARD_DEMO_DELAY_SKIP"), true, Err));
	TestFalse(TEXT("错误生效名"), K.TryPlaceDelayedTrick(0, 1, C1, TEXT("CARD_MISSING"), false, Err));
	TestFalse(TEXT("错误目标"), K.TryPlaceDelayedTrick(0, 0, C1, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
	TestEqual(TEXT("手牌保持"), K.GetZones().GetHandCards(0), Hand);
	TestEqual(TEXT("判定区保持"), K.GetZones().GetJudgmentCards(1), Pending);
	TestEqual(TEXT("无新事件"), K.TestOnly_GetNextIds(), Ids);
	TestEqual(TEXT("预算不变"), K.GetBudget().UsedCount, Used);
	TestEqual(TEXT("无移牌"), K.GetZones().GetLastMoveSeq(), Seq);
	for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		TestEqual(TEXT("拒绝不抽样"), K.GetRng().GetStreamConsumedDraws(Stream), Rng.GetStreamConsumedDraws(Stream));
	TestTrue(TEXT("合法牌正常结算"), K.TryEndPlay(0, Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err)
		&& HKLoadoutParity::AdvanceToPlay(K, Err));
	TestEqual(TEXT("次席行动"), K.GetTurnOwnerSeat(), 1);
	TestEqual(TEXT("判定结清"), K.GetZones().GetJudgmentCards(1).Num(), 0);
	TestTrue(TEXT("对局进行中"), K.GetOutcome() == EHKBattleOutcome::InProgress);
	// 原例 59 第二段：部分提交后遇无绑定坏牌必须 InvalidFrameState 封口并保留前序已弃置与后牌原位。
	{
		auto PartialCfg = HeroKillS19ARegTests::MakeConfig(19211ULL);
		PartialCfg.BattleSeed = 2026121304ULL;
		PartialCfg.OpeningCardsPerSeat = 1;
		PartialCfg.BaseDrawPerTurn = 1;
		PartialCfg.Deck.Entries.SetNum(8);
		PartialCfg.Deck.ExpectedTotalCount = 8;
		for (int32 i = 0; i < 8; ++i)
		{
			auto& Card = PartialCfg.Deck.Entries[i];
			Card.CardId = (i == 0) ? TEXT("CARD_DEMO_DELAY_SKIP") : TEXT("CARD_DEMO_STRIKE");
			Card.Suit = (i == 0) ? EHeroKillCardSuit::Club : (i == 1 ? EHeroKillCardSuit::Spade : EHeroKillCardSuit::Heart);
			FHeroKillCardRank::TryCreatePhysical(i == 0 ? 4 : (i == 1 ? 5 : 8), Card.Rank);
		}
		FHKBattleFlowKernel P;
		if (!TestTrue(TEXT("部分提交故障局开局"), P.TryStart(PartialCfg, Err))) return false;
		if (!TestTrue(TEXT("布场放入无绑定坏牌 2"), P.TestOnly_MoveCardDirect(2, FHeroKillCardLocation::MakeJudgment(1), Err))) return false;
		if (!TestTrue(TEXT("正式放入合法延时牌 1"), P.TryPlaceDelayedTrick(0, 1, 1, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err))) return false;
		if (!TestTrue(TEXT("轮转至席 1 起始阶段"), P.TryEndPlay(0, Err) && P.TryAdvancePhase(Err) && P.TryAdvancePhase(Err))) return false;
		TestEqual(TEXT("轮到席 1"), P.GetTurnOwnerSeat(), 1);
		const int32 Top = P.GetZones().GetDrawPile()[0];
		AddInfo(FString::Printf(TEXT("原例 59 部分提交故障：实际牌顶=%d"), Top));
		TestFalse(TEXT("前牌结清后遇无绑定坏牌失败"), P.TryAdvancePhase(Err));
		TestEqual(TEXT("进入 Faulted 封口"), P.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码 InvalidFrameState"), P.GetDiagnostic().Code, EHKFaultCode::InvalidFrameState);
		TestTrue(TEXT("前牌 1 与实际牌顶已弃置"), P.GetZones().GetDiscardPile().Contains(1) && P.GetZones().GetDiscardPile().Contains(Top));
		TestTrue(TEXT("无绑定坏牌 2 原位保留"), P.GetZones().GetJudgmentCards(1).Contains(2));
		TestFalse(TEXT("封口后禁止继续推进"), P.TryAdvancePhase(Err));
		TestTrue(TEXT("实体守恒"), P.GetZones().VerifyConservation(Err));
	}
	// 2A：验证五种旧自定义延时谓词/效果非法参数写前全拒绝、零状态/三流/预算/移牌污染且后续可正常推进
	{
		auto ParamCfg = HeroKillS19ARegTests::MakeConfig(19212ULL);
		FHKBattleFlowKernel V;
		if (!TestTrue(TEXT("五参数校验局开局"), V.TryStart(ParamCfg, Err))) return false;
		const int32 Card0 = V.GetZones().GetHandCards(0)[0];
		const auto HandSnap = V.GetZones().GetHandCards(0);
		const auto JudgeSnap = V.GetZones().GetJudgmentCards(1);
		const auto DiscardSnap = V.GetZones().GetDiscardPile();
		const uint64 SeqSnap = V.GetZones().GetLastMoveSeq();
		const auto IdsSnap = V.TestOnly_GetNextIds();
		const int32 BudgetSnap = V.GetBudget().UsedCount;
		const auto RngSnap = V.GetRng();

		TArray<TPair<FString, FHKTestDelayedSpec>> BadSpecs;
		{
			FHKTestDelayedSpec EmptyPred; EmptyPred.EffectiveCardId = TEXT("DELAY_EMPTY_PRED");
			BadSpecs.Add({ TEXT("空谓词拒绝"), EmptyPred });
		}
		{
			FHKTestDelayedSpec BadSuit; BadSuit.EffectiveCardId = TEXT("DELAY_BAD_SUIT");
			BadSuit.bHasSuit = true; BadSuit.MatchSuit = EHeroKillCardSuit::None;
			BadSpecs.Add({ TEXT("Suit=None 拒绝"), BadSuit });
		}
		{
			FHKTestDelayedSpec BadColor; BadColor.EffectiveCardId = TEXT("DELAY_BAD_COLOR");
			BadColor.bHasColor = true; BadColor.MatchColor = EHeroKillCardColor::None;
			BadSpecs.Add({ TEXT("Color=None 拒绝"), BadColor });
		}
		{
			FHKTestDelayedSpec BadRank; BadRank.EffectiveCardId = TEXT("DELAY_BAD_RANK");
			BadRank.bHasRankRange = true; BadRank.MinRank = 9; BadRank.MaxRank = 2;
			BadSpecs.Add({ TEXT("RankMin>RankMax 拒绝"), BadRank });
		}
		{
			FHKTestDelayedSpec BadDraw; BadDraw.EffectiveCardId = TEXT("DELAY_BAD_DRAW");
			BadDraw.bHasSuit = true; BadDraw.MatchSuit = EHeroKillCardSuit::Heart; BadDraw.DrawOnSuccess = -1;
			BadSpecs.Add({ TEXT("DrawOnSuccess<0 拒绝"), BadDraw });
		}
		for (const auto& Pair : BadSpecs)
		{
			Err.Reset();
			TestFalse(*Pair.Key, V.TestOnly_ValidateAndPlaceCustomDelayed(0, 1, Card0, Pair.Value, Err));
			TestTrue(TEXT("非法延时参数返回明确错误原因"), !Err.IsEmpty());
			TestEqual(TEXT("手牌零变更"), V.GetZones().GetHandCards(0), HandSnap);
			TestEqual(TEXT("判定区零变更"), V.GetZones().GetJudgmentCards(1), JudgeSnap);
			TestEqual(TEXT("弃牌堆零变更"), V.GetZones().GetDiscardPile(), DiscardSnap);
			TestEqual(TEXT("移牌序号零变更"), V.GetZones().GetLastMoveSeq(), SeqSnap);
			TestEqual(TEXT("编号序列零变更"), V.TestOnly_GetNextIds(), IdsSnap);
			TestEqual(TEXT("预算零变更"), V.GetBudget().UsedCount, BudgetSnap);
			for (auto Stream : { EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI })
			{
				TestEqual(TEXT("三路随机流零推进"), V.GetRng().GetStreamConsumedDraws(Stream), RngSnap.GetStreamConsumedDraws(Stream));
			}
		}
		TestEqual(TEXT("五种参数拒绝后对局仍进行中"), V.GetOutcome(), EHKBattleOutcome::InProgress);
		TestTrue(TEXT("拒绝后仍可正常结束回合推进至席 1 出牌"), V.TryEndPlay(0, Err) && V.TryAdvancePhase(Err)
			&& V.TryAdvancePhase(Err) && HKLoadoutParity::AdvanceToPlay(V, Err) && V.GetTurnOwnerSeat() == 1);
		TestTrue(TEXT("五参数校验后守恒"), V.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19AR2JudgeBudgetTest, "HeroKill.S19A.R2.JudgmentBudgetLifecycleAndDiagnostics", HeroKillS19ARegTests::Flags)
bool FHeroKillS19AR2JudgeBudgetTest::RunTest(const FString& Parameters)
{
	// 阶段根、延时帧各占一格，每项无懈与判定各占一格，按实际新建事件计费。
	// 第三档耗尽于无懈，空堆分支必须在尝试回收前封口。
	// 原牌序含两张同名延时。先验禁重，再仅改第二张生效名以保留两次红桃判定。
	for (int32 Limit : {2, 3, 4, 5, 6})
	{
		auto Config = HeroKillS19ARegTests::MakeConfig(19202 + Limit);
		Config.MaxRootBudget = Limit;
		Config.BattleSeed = 2026121302ULL;
		Config.bStartInPlayPhase = false;
		Config.BaseDrawPerTurn = 1;
		Config.Deck.Entries.SetNum(5);
		Config.Deck.ExpectedTotalCount = 12;
		auto& Entries = Config.Deck.Entries;
		for (int32 i = 0; i < 5; ++i)
		{
			Entries[i].CardId = i == 0 || i == 2 ? TEXT("CARD_DEMO_DELAY_SKIP") : TEXT("CARD_DEMO_STRIKE");
			Entries[i].Suit = i == 4 ? EHeroKillCardSuit::Heart : (i % 2 ? EHeroKillCardSuit::Spade : EHeroKillCardSuit::Club);
			FHeroKillCardRank::TryCreatePhysical(4 + i, Entries[i].Rank);
		}
		Entries[4].Count = 8;
		FHKBattleFlowKernel B;
		FString Error;
		if (Limit == 2)
		{
			FHKBattleFlowKernel Duplicate;
			if (!TestTrue(TEXT("原牌序同名对照"), Duplicate.TryStart(Config, Error) && HKLoadoutParity::AdvanceToPlay(Duplicate, Error)
				&& Duplicate.TryPlaceDelayedTrick(0, 1, 1, Entries[0].CardId, false, Error))) return false;
			const auto Seq = Duplicate.GetZones().GetLastMoveSeq();
			TestFalse(TEXT("同名延时禁止重复放置"), Duplicate.TryPlaceDelayedTrick(0, 1, 3, Entries[2].CardId, false, Error));
			TestTrue(TEXT("同名拒绝原因"), Error.Contains(TEXT("同名")));
			TestEqual(TEXT("拒绝不移牌"), Duplicate.GetZones().GetLastMoveSeq(), Seq);
			TestTrue(TEXT("第二张仍在手"), Duplicate.GetZones().GetHandCards(0).Contains(3));
			AddInfo(Error);
		}
		Entries[2].CardId = TEXT("CARD_IMPRISON");
		if (!TestTrue(TEXT("不同名延时开局"), B.TryStart(Config, Error) && HKLoadoutParity::AdvanceToPlay(B, Error)
			&& B.TryPlaceDelayedTrick(0, 1, 1, Entries[0].CardId, false, Error)
			&& B.TryPlaceDelayedTrick(0, 1, 3, Entries[2].CardId, false, Error))) return false;
		if (!TestTrue(TEXT("推进至次席"), B.TryEndPlay(0, Error) && B.TryAdvancePhase(Error) && B.TryAdvancePhase(Error))) return false;
		TestEqual(TEXT("原牌序七张待摸"), B.GetZones().GetDrawPile(), TArray<int32>({6, 7, 8, 9, 10, 11, 12}));
		TestEqual(TEXT("原判定区两张"), B.GetZones().GetJudgmentCards(1), TArray<int32>({1, 3}));
		const int32 Before = B.GetZones().GetDrawPile().Num();
		const auto Rng = B.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		const bool Started = B.TryAdvancePhase(Error);
		const bool Finished = Started && HKLoadoutParity::DeclineAll(B, Error);
		const int32 Flips = (Limit - 2) / 2;
		TestEqual(TEXT("判定预算边界"), Finished, Limit == 6);
		TestEqual(TEXT("已消耗所有可用事件额度"), B.GetBudget().UsedCount, Limit);
		TestEqual(TEXT("翻牌张数"), Before - B.GetZones().GetDrawPile().Num(), Flips);
		TestEqual(TEXT("剩余延时"), B.GetZones().GetJudgmentCards(1).Num(), 2 - Flips);
		TestEqual(TEXT("不触发回收"), B.CountFactsByMoment(EHKAtomicMoment::D07), 0);
		const auto& Diag = B.GetDiagnostic();
		const auto& Charges = Diag.ChargedEvents;
		const auto& Parents = Diag.ParentEvents;
		if (!TestEqual(TEXT("实际分配事件"), Charges.Num(), Limit) || !TestEqual(TEXT("父号数量"), Parents.Num(), Limit)) return false;
		TestEqual(TEXT("阶段根无父"), Parents[0], 0ULL);
		TestEqual(TEXT("延时归阶段根"), Parents[1], Charges[0]);
		FString Trace;
		for (int32 i = 0; i < Limit; ++i)
		{
			TestEqual(TEXT("每个事件只扣一次"), Charges.Find(Charges[i]), i);
			if (i >= 2) TestEqual(TEXT("无懈及判定归延时帧"), Parents[i], Charges[1]);
			Trace += FString::Printf(TEXT(" %llu/%llu"), Charges[i], Parents[i]);
		}
		TestEqual(TEXT("翻牌事实"), B.CountFactsByMoment(EHKAtomicMoment::J04), Flips);
		TestEqual(TEXT("结算事实"), B.CountFactsByMoment(EHKAtomicMoment::J10), Flips);
		for (int32 i = 0; i < Flips; ++i)
		{
			TestTrue(TEXT("翻出原牌顶并弃置"), B.GetZones().GetDiscardPile().Contains(6 + i));
			TestTrue(TEXT("已结延时弃置"), B.GetZones().GetDiscardPile().Contains(3 - 2 * i));
		}
		AddInfo(FString::Printf(TEXT("原序预算%d，翻牌%d，余牌%d，完成%d，事件/父号%s，原因%s"),
			Limit, Flips, B.GetZones().GetDrawPile().Num(), Finished, *Trace, *Diag.Reason));
		TestEqual(TEXT("不洗牌"), B.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), Rng);
		TestEqual(TEXT("无剩余预留"), B.GetBudget().ReservedCount, 0);
		TestEqual(TEXT("结清或封口均清栈"), B.GetFrameStackDepth(), 0);
		if (Limit < 6)
		{
			TestEqual(TEXT("超限定位"), B.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
			TestTrue(TEXT("未结项原位保留"), B.GetZones().GetJudgmentCards(1).Contains(1));
			TestEqual(TEXT("后入先判"), B.GetZones().GetJudgmentCards(1).Contains(3), Flips == 0);
			TestEqual(TEXT("超限诊断预算"), B.GetDiagnostic().MaxBudget, Limit);
			TestEqual(TEXT("预算事件数"), B.GetDiagnostic().ChargedEvents.Num(), Limit);
			TestEqual(TEXT("诊断种子"), B.GetDiagnostic().BattleSeed, Config.BattleSeed);
			TestTrue(TEXT("保留根号与失败原因"), B.GetDiagnostic().RootEventId != 0 && !B.GetDiagnostic().Reason.IsEmpty());
			TestFalse(TEXT("禁止继续推进"), B.TryAdvancePhase(Error));
			const auto Seq = B.GetZones().GetLastMoveSeq();
			const auto Discard = B.GetZones().GetDiscardPile();
			TestFalse(TEXT("封口后拒绝出牌"), B.TryEndPlay(1, Error));
			TestEqual(TEXT("已提交的弃牌保留"), B.GetZones().GetDiscardPile(), Discard);
			TestEqual(TEXT("故障后零移牌"), B.GetZones().GetLastMoveSeq(), Seq);
		}
		else
		{
			TestEqual(TEXT("完成判定阶段"), B.GetPhase(), EHeroKillTurnPhase::Judgment);
			TestTrue(TEXT("正常局继续"), B.GetOutcome() == EHKBattleOutcome::InProgress);
		}
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Error));
	}
	// 保留不同名的正式放置入口，单列首张翻完即空堆的回收边界。
	{
		auto Config = HeroKillS19ARegTests::MakeConfig(19224);
		Config.MaxRootBudget = 4;
		Config.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DELAY_SKIP");
		Config.Deck.Entries[2].CardId = TEXT("CARD_IMPRISON");
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("空堆局开局"), B.TryStart(Config, Error)
			&& B.TryPlaceDelayedTrick(0, 1, 1, TEXT("CARD_DEMO_DELAY_SKIP"), false, Error)
			&& B.TryPlaceDelayedTrick(0, 1, 3, TEXT("CARD_IMPRISON"), false, Error)
			&& B.TryEndPlay(0, Error) && B.TryAdvancePhase(Error) && B.TryAdvancePhase(Error))) return false;
		const auto Pile = B.GetZones().GetDrawPile();
		for (int32 i = 1; i < Pile.Num(); ++i)
		{
			if (!TestTrue(TEXT("仅留一张可判"), B.TestOnly_MoveCardDirect(Pile[i], FHeroKillCardLocation::MakeRemoved(), Error))) return false;
		}
		const auto Rng = B.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		TestFalse(TEXT("第二张前超限"), B.TryAdvancePhase(Error) && HKLoadoutParity::DeclineAll(B, Error));
		TestEqual(TEXT("超限诊断"), B.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
		TestEqual(TEXT("首张翻后空堆"), B.GetZones().GetDrawPile().Num(), 0);
		TestTrue(TEXT("首张仍在弃牌堆"), B.GetZones().GetDiscardPile().Contains(5));
		TestTrue(TEXT("第二张仍在判定区"), B.GetZones().GetJudgmentCards(1).Contains(1));
		TestEqual(TEXT("不触发回收"), B.CountFactsByMoment(EHKAtomicMoment::D07), 0);
		TestEqual(TEXT("不洗牌"), B.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), Rng);
		TestTrue(TEXT("空堆守恒"), B.GetZones().VerifyConservation(Error));
	}
	FHKBattleFlowStartConfig Cfg = HeroKillS19ARegTests::MakeConfig(19202ULL);
	Cfg.MaxRootBudget = 256;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("正常判定完成"), K.TryBeginJudgment(JIn, Ev, Err));
	TestEqual(TEXT("根操作结束后栈清空"), K.GetFrameStackDepth(), 0);
	TestTrue(TEXT("预算合理消耗且未泄漏"), K.GetBudget().UsedCount <= 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19AR2PendingRecoverTest, "HeroKill.S19A.R2.PendingZeroMutationAndFormalRecover", HeroKillS19ARegTests::Flags)
bool FHeroKillS19AR2PendingRecoverTest::RunTest(const FString& Parameters)
{
	{
		auto Cfg = HeroKillS19ARegTests::MakeConfig(19203);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_PEACH");
		Cfg.Deck.Entries[3].CardId = TEXT("CARD_DODGE");
		Cfg.Deck.Entries[4].CardId = TEXT("CARD_WEAPON");
		Cfg.Deck.Entries[6].CardId = TEXT("CARD_DEMO_DELAY_SKIP");
		Cfg.OpeningCardsPerSeat = 4;
		Cfg.Seats[0].InitialHp = Cfg.Seats[1].InitialHp = 2;
		auto& Rule = Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"));
		Rule.CardId = TEXT("CARD_WEAPON");
		Rule.bIsEquipment = true;
		Rule.Slot = EHeroKillEquipmentSlot::Weapon;
		Rule.AttackRange = 2;
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("挂起局开局"), B.TryStart(Cfg, Error))) return false;
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.BackingCardIds = {1};
		Attack.TargetSeats = {1};
		uint64 Root = 0;
		if (!TestTrue(TEXT("进入防御"), B.TryBeginStrike(Attack, Root, Error) && B.HasOpenRequest())) return false;
		const auto Seq = B.GetOpenRequest().RequestSeq;
		const auto Progress = B.TestOnly_GetTopProgress();
		const auto Before = B.GetZones().GetLastMoveSeq();
		const auto Hand0 = B.GetZones().GetHandCards(0);
		const auto Hand1 = B.GetZones().GetHandCards(1);
		const auto Discard = B.GetZones().GetDiscardPile();
		const auto Budget = B.GetBudget();
		const auto Ids = B.TestOnly_GetNextIds();
		const auto Rng = B.GetRng();
		const auto Facts = B.GetPublishedFacts().Num();
		TestFalse(TEXT("行动方用药拒绝"), B.TryPlayPeachCard(0, 3, {0}, Error));
		TestFalse(TEXT("响应方用药拒绝"), B.TryPlayPeachCard(1, 2, {1}, Error));
		TestFalse(TEXT("装备拒绝"), B.TryPlayEquipment(0, 5, Error));
		TestFalse(TEXT("挂起期放置合法延时牌被拒"), B.TryPlaceDelayedTrick(0, 1, 7, TEXT("CARD_DEMO_DELAY_SKIP"), false, Error));
		TestTrue(TEXT("挂起拒放原因明确"), !Error.IsEmpty() && Error.Contains(TEXT("挂起")));
		TestTrue(TEXT("拒绝后判定区为空"), B.GetZones().GetJudgmentCards(1).IsEmpty());
		TestFalse(TEXT("结束出牌拒绝"), B.TryEndPlay(0, Error));
		TestFalse(TEXT("阶段推进拒绝"), B.TryAdvancePhase(Error));
		TestFalse(TEXT("不能再起攻击"), B.TryBeginStrike(Attack, Root, Error));
		TestEqual(TEXT("原号不变"), B.GetOpenRequest().RequestSeq, Seq);
		TestEqual(TEXT("原进度不变"), B.TestOnly_GetTopProgress(), Progress);
		TestEqual(TEXT("无移牌"), B.GetZones().GetLastMoveSeq(), Before);
		TestEqual(TEXT("手牌零变更"), B.GetZones().GetHandCards(0), Hand0);
		TestEqual(TEXT("响应席手牌零变更"), B.GetZones().GetHandCards(1), Hand1);
		TestEqual(TEXT("弃牌零变更"), B.GetZones().GetDiscardPile(), Discard);
		TestEqual(TEXT("预算不变"), B.GetBudget().UsedCount, Budget.UsedCount);
		TestEqual(TEXT("预留不变"), B.GetBudget().ReservedCount, Budget.ReservedCount);
		TestEqual(TEXT("未分配序号"), B.TestOnly_GetNextIds(), Ids);
		TestEqual(TEXT("未增加事实"), B.GetPublishedFacts().Num(), Facts);
		TestEqual(TEXT("出杀次数不变"), B.GetStrikesUsedThisTurn(), 1);
		TestEqual(TEXT("行动方体力不变"), B.FindPlayer(0)->CurrentHp, 2);
		TestEqual(TEXT("响应方体力不变"), B.FindPlayer(1)->CurrentHp, 2);
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
			TestEqual(TEXT("无抽样"), B.GetRng().GetStreamConsumedDraws(Stream), Rng.GetStreamConsumedDraws(Stream));
		auto Defend = HKLoadoutParity::Reply(B, true);
		Defend.ChosenEntityCardId = 4;
		if (!TestTrue(TEXT("原号交闪"), B.SubmitDecision(Defend, Error))) return false;
		TestTrue(TEXT("结清后可用药"), B.TryPlayPeachCard(0, 3, {0}, Error));
		TestEqual(TEXT("正常回复"), B.FindPlayer(0)->CurrentHp, 3);
		TestTrue(TEXT("结清后可装武器"), B.TryPlayEquipment(0, 5, Error));
		TestTrue(TEXT("解除挂起后原延时牌同目标放置成功"), B.TryPlaceDelayedTrick(0, 1, 7, TEXT("CARD_DEMO_DELAY_SKIP"), false, Error));
		TestTrue(TEXT("延时实体入席 1 判定区"), B.GetZones().GetJudgmentCards(1).Contains(7));
		auto Horse = Cfg;
		Horse.Deck.Entries[4].CardId = TEXT("CARD_HORSE");
		auto& Mount = Horse.EquipRulesByCardId.Add(TEXT("CARD_HORSE"));
		Mount.CardId = TEXT("CARD_HORSE");
		Mount.bIsEquipment = true;
		Mount.Slot = EHeroKillEquipmentSlot::OffensiveHorse;
		Mount.AttackRange = 1;
		Mount.OffensiveDistanceDelta = -1;
		Horse.Seats[0].InitialHp = 4;
		FHKBattleFlowKernel Full;
		if (!TestTrue(TEXT("满血进攻马局"), Full.TryStart(Horse, Error))) return false;
		const auto Move = Full.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("满血拒绝药"), Full.TryPlayPeachCard(0, 3, {0}, Error));
		TestEqual(TEXT("药未消耗"), Full.GetZones().GetLastMoveSeq(), Move);
		TestTrue(TEXT("装入进攻马"), Full.TryPlayEquipment(0, 5, Error));
		TestEqual(TEXT("进攻马实体入槽"), Full.GetZones().FindEntityCard(5)->Location,
			FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::OffensiveHorse));
		TestTrue(TEXT("装马后可结束出牌"), Full.TryEndPlay(0, Error));
		TestTrue(TEXT("出杀、交闪和药均已弃置"), B.GetZones().GetDiscardPile().Contains(1)
			&& B.GetZones().GetDiscardPile().Contains(4) && B.GetZones().GetDiscardPile().Contains(3));
		TestTrue(TEXT("结束出牌"), B.TryEndPlay(0, Error));
		TestEqual(TEXT("进入弃牌"), B.GetPhase(), EHeroKillTurnPhase::Discard);
		TestTrue(TEXT("牌区守恒"), B.GetZones().VerifyConservation(Error));
	}
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS19ARegTests::MakeConfig(19203ULL), Err))) return false;
	TestTrue(TEXT("降席 0 血至 2"), K.TestOnly_SetSeatHp(0, 2, Err));
	const int32 Peach0 = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("正式用实体药回 1 血"), K.TryPlayPeachCard(0, Peach0, { 0 }, Err));
	TestTrue(TEXT("实体药入弃牌堆"), K.GetZones().GetDiscardPile().Contains(Peach0));
	TestEqual(TEXT("席 0 血量回到 3"), K.FindPlayer(0)->CurrentHp, 3);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19AR3BudgetDiagTest, "HeroKill.S19A.R3.BudgetDiagnosticInputFidelityAndOrder", HeroKillS19ARegTests::Flags)
bool FHeroKillS19AR3BudgetDiagTest::RunTest(const FString& Parameters)
{
	FString Previous;
	for (int32 Value : {3, 4})
	{
		auto Config = HeroKillS19ARegTests::MakeConfig(19300);
		Config.MaxRootBudget = 1;
		Config.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Config.CardEffectParamsByCardId.Add(TEXT("CARD_STRIKE")).Damage = Value;
		Config.Seats[1].InitialHp = 3;
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("相同种子开局"), B.TryStart(Config, Error))) return false;
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {1};
		uint64 Root = 0;
		if (!TestTrue(TEXT("挂起防御"), B.TryBeginStrike(Attack, Root, Error) && B.HasOpenRequest())) return false;
		const auto Pass = HKLoadoutParity::Reply(B, false);
		auto Invalid = Pass;
		++Invalid.RequestSeq;
		TestFalse(TEXT("过期响应"), B.SubmitDecision(Invalid, Error));
		TestFalse(TEXT("放弃时预算拦截"), B.SubmitDecision(Pass, Error));
		TestEqual(TEXT("扣血前停止"), B.FindPlayer(1)->CurrentHp, 3);
		const auto& Diag = B.GetDiagnostic();
		TestEqual(TEXT("故障码"), Diag.Code, EHKFaultCode::BudgetExceeded);
		TestEqual(TEXT("根号"), Diag.RootEventId, Root);
		TestEqual(TEXT("同种子"), Diag.BattleSeed, 19300ULL);
		TestTrue(TEXT("实际牌定义伤害"), Diag.RootCommand.Contains(FString::Printf(TEXT("BaseDamage=%d"), Value)));
		TestTrue(TEXT("限次和响应白名单"), Diag.RootCommand.Contains(TEXT("StrikeLimit=")) && Diag.RootCommand.Contains(TEXT("Responses=")));
		TestTrue(TEXT("不同伤害根命令可区分"), Previous != Diag.RootCommand);
		Previous = Diag.RootCommand;
		if (!TestEqual(TEXT("仅记根命令和触发超限的应答"), Diag.InputSequence.Num(), 2)) return false;
		TestEqual(TEXT("根命令在前"), Diag.InputSequence[0], Diag.RootCommand);
		TestTrue(TEXT("响应紧随根命令"), Diag.InputSequence[1].Contains(FString::Printf(TEXT("Seq=%llu"), Pass.RequestSeq))
			&& Diag.InputSequence[1].Contains(TEXT("Accept=0")));
		TestFalse(TEXT("故障后禁止重复应答"), B.SubmitDecision(Pass, Error));
		TestEqual(TEXT("拒绝不追加记录"), Diag.InputSequence.Num(), 2);
	}
	FHKBattleFlowStartConfig Cfg = HeroKillS19ARegTests::MakeConfig(19301ULL);
	Cfg.MaxRootBudget = 4;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKFlowListenerSpec L;
	L.Registration.Category = EHKSourceCategory::Innate; L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_R3_LOOP"); L.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	L.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; L.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	L.Registration.ListenMoment = EHKAtomicMoment::D05; L.Registration.bMandatory = true; L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 1;
	uint64 Sid = 0ULL; TestTrue(TEXT("挂循环"), K.TestOnly_AddListener(L, Sid, Err));
	L.Registration.SkillId = TEXT("SK_R3_START"); L.Registration.ListenMoment = EHKAtomicMoment::H08;
	TestTrue(TEXT("挂启动"), K.TestOnly_AddListener(L, Sid, Err));
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL; K.TryBeginDamage(Dmg, Ev, Err);
	TestEqual(TEXT("触发 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
	TestTrue(TEXT("诊断包含种子与原因"), K.GetDiagnostic().BattleSeed == 19301ULL && !K.GetDiagnostic().Reason.IsEmpty());

	// 补证：多目标锦囊逐目标效果与白名单诊断 + 弃牌阶段实体序号顺序 + 跨轮阶段序列保真
	{
		auto MultiCfg = HeroKillS19ARegTests::MakeConfig(19305ULL);
		MultiCfg.Seats.Add({ 2, EHeroKillBattleFaction::Enemy, false, 4, 4 });
		MultiCfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		MultiCfg.MaxRootBudget = 2;
		FHKBattleFlowKernel M;
		if (!TestTrue(TEXT("多目标锦囊诊断局开局"), M.TryStart(MultiCfg, Err))) return false;
		FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDamage;
		TIn.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE"); TIn.BackingCardIds = { M.GetZones().GetHandCards(0)[0] };
		TIn.TargetSeats = { 1, 2 }; TIn.Amount = 1;
		uint64 TEv = 0ULL;
		TestTrue(TEXT("发起多目标锦囊挂起无懈"), M.TryBeginTrick(TIn, TEv, Err) && M.HasOpenRequest());
		const FString ExpectTargets = FString::Printf(TEXT("Targets=[Seat=1,Kind=%d,Amount=1][Seat=2,Kind=%d,Amount=1],CanNullify=1,Nullify="),
			static_cast<int32>(TIn.Kind), static_cast<int32>(TIn.Kind));
		TestTrue(TEXT("锦囊根命令保真逐目标效果与无懈白名单"), M.GetDiagnostic().RootCommand.Contains(ExpectTargets));
		TestEqual(TEXT("输入序列首项为锦囊根命令"), M.GetDiagnostic().InputSequence[0], M.GetDiagnostic().RootCommand);
		const uint64 FirstSeq = M.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("席 0 放弃无懈写入输入序列"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		TestTrue(TEXT("无懈回复按顺序追加"), M.GetDiagnostic().InputSequence.Num() >= 2
			&& M.GetDiagnostic().InputSequence[1].Contains(FString::Printf(TEXT("Seq=%llu"), FirstSeq)));
	}
	{
		auto DiscCfg = HeroKillS19ARegTests::MakeConfig(19306ULL);
		DiscCfg.OpeningCardsPerSeat = 4;
		DiscCfg.Seats[0].InitialHp = 2;
		FHKBattleFlowKernel D;
		if (!TestTrue(TEXT("弃牌序列与跨轮诊断局开局"), D.TryStart(DiscCfg, Err))) return false;
		const TArray<int32> Hand0 = D.GetZones().GetHandCards(0);
		if (!TestTrue(TEXT("进入弃牌阶段"), D.TryEndPlay(0, Err) && D.GetPhase() == EHeroKillTurnPhase::Discard)) return false;
		const TArray<int32> DiscOrder = { Hand0[2], Hand0[0] };
		if (!TestTrue(TEXT("按指定实体顺序弃置 2 张"), D.TryDiscardForTurn(0, DiscOrder, Err))) return false;
		const FString ExpectDisc = FString::Printf(TEXT("DiscardForTurn(Seat=0,Count=2,Cards=[%d,%d])"), DiscOrder[0], DiscOrder[1]);
		TestEqual(TEXT("弃牌根命令精确保留提交实体序"), D.GetDiagnostic().RootCommand, ExpectDisc);
		TestTrue(TEXT("推进至席 1 回合刷新阶段记录"), D.TryAdvancePhase(Err) && D.GetTurnOwnerSeat() == 1);
		TestTrue(TEXT("跨轮阶段推进后实体守恒"), D.GetZones().VerifyConservation(Err));
		// 原例 62 补漏：新内核 Diagnostic.InputSequence 按根作用域重置（异于旧版全局 InputHistory）；
		// 验证同一席位跨两轮独立提交相同参数 AdvancePhase(Seat=0,Phase=0) 时，每轮根诊断均独立保留 1 条、不误去重。
		auto RoundCfg = HeroKillS19ARegTests::MakeConfig(19307ULL);
		RoundCfg.bStartInPlayPhase = false;
		FHKBattleFlowKernel TwoR;
		if (!TestTrue(TEXT("跨两轮同参数诊断局开局"), TwoR.TryStart(RoundCfg, Err))) return false;
		const FString ExpectStartCmd = FString::Printf(TEXT("AdvancePhase(Seat=0,Phase=%d)"), static_cast<int32>(EHeroKillTurnPhase::Start));
		TestTrue(TEXT("第 1 轮席 0 Start->Judgment"), TwoR.TryAdvancePhase(Err));
		TestEqual(TEXT("第 1 轮根命令独立记录"), TwoR.GetDiagnostic().RootCommand, ExpectStartCmd);
		TestTrue(TEXT("第 1 轮 InputSequence 首项匹配"), TwoR.GetDiagnostic().InputSequence.Num() >= 1 && TwoR.GetDiagnostic().InputSequence[0] == ExpectStartCmd);
		const uint64 Round1Root = TwoR.GetBudget().ActiveRootEventId;
		// 完成第 1 轮剩余阶段与席 1 回合，回到第 2 轮席 0 Start
		for (int32 Guard = 0; Guard < 24 && !(TwoR.GetTurnOwnerSeat() == 0 && TwoR.GetPhase() == EHeroKillTurnPhase::Start && TwoR.GetCompletedRounds() >= 1); ++Guard)
		{
			if (TwoR.GetPhase() == EHeroKillTurnPhase::Play) TestTrue(TEXT("结束出牌"), TwoR.TryEndPlay(TwoR.GetTurnOwnerSeat(), Err));
			else if (TwoR.GetPhase() == EHeroKillTurnPhase::Discard && TwoR.GetZones().GetHandCards(TwoR.GetTurnOwnerSeat()).Num() > TwoR.GetHandLimit(TwoR.GetTurnOwnerSeat()))
			{
				const auto H = TwoR.GetZones().GetHandCards(TwoR.GetTurnOwnerSeat());
				const int32 Excess = H.Num() - TwoR.GetHandLimit(TwoR.GetTurnOwnerSeat());
				TArray<int32> Drop; for (int32 i = 0; i < Excess; ++i) Drop.Add(H[i]);
				TestTrue(TEXT("弃超限牌"), TwoR.TryDiscardForTurn(TwoR.GetTurnOwnerSeat(), Drop, Err));
			}
			else TestTrue(TEXT("推进阶段"), TwoR.TryAdvancePhase(Err));
		}
		TestEqual(TEXT("回到第 2 轮席 0 Start"), TwoR.GetTurnOwnerSeat(), 0);
		TestEqual(TEXT("已完成 1 轮"), TwoR.GetCompletedRounds(), 1);
		TestTrue(TEXT("第 2 轮席 0 Start->Judgment"), TwoR.TryAdvancePhase(Err));
		TestTrue(TEXT("第 2 轮生成独立根号"), TwoR.GetBudget().ActiveRootEventId != Round1Root);
		TestEqual(TEXT("第 2 轮同参数独立记录不误去重"), TwoR.GetDiagnostic().RootCommand, ExpectStartCmd);
		TestTrue(TEXT("第 2 轮 InputSequence 首项匹配"), TwoR.GetDiagnostic().InputSequence.Num() >= 1 && TwoR.GetDiagnostic().InputSequence[0] == ExpectStartCmd);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19AR3RecoverDefTest, "HeroKill.S19A.R3.RecoverRequiresEnabledHealDefinition", HeroKillS19ARegTests::Flags)
bool FHeroKillS19AR3RecoverDefTest::RunTest(const FString& Parameters)
{
	for (int32 Mode : {0, 1, 2})
	{
		auto Config = HeroKillS19ARegTests::MakeConfig(19310 + Mode);
		Config.Seats[0].InitialHp = 2;
		Config.Deck.Entries[2].CardId = TEXT("CARD_STRIKE");
		if (Mode == 0) Config.CardEffectParamsByCardId.Reset();
		if (Mode == 1) Config.CardEffectParamsByCardId[TEXT("CARD_PEACH")].Heal = 0;
		if (Mode == 2) Config.CardEffectParamsByCardId[TEXT("CARD_PEACH")].Heal = -1;
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("回复定义重验局"), B.TryStart(Config, Error))) return false;
		const auto Hand = B.GetZones().GetHandCards(0);
		const auto Discard = B.GetZones().GetDiscardPile();
		const int32 Hp1Before = B.FindPlayer(1)->CurrentHp;
		const int32 DepthBefore = B.GetFrameStackDepth();
		const auto BudgetBefore = B.GetBudget();
		const auto RngBefore = B.GetRng();
		const auto Before = B.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("杀不能当药"), B.TryPlayPeachCard(0, 3, {0}, Error));
		const auto History = B.GetDiagnostic().InputSequence;
		TestFalse(TEXT("无有效回复定义"), B.TryPlayPeachCard(0, 1, {0}, Error));
		TestTrue(TEXT("拒绝原因非空"), !Error.IsEmpty());
		TestEqual(TEXT("手牌不变"), B.GetZones().GetHandCards(0), Hand);
		TestEqual(TEXT("弃牌堆不变"), B.GetZones().GetDiscardPile(), Discard);
		TestEqual(TEXT("席 1 体力不变"), B.FindPlayer(1)->CurrentHp, Hp1Before);
		TestEqual(TEXT("移牌序号不变"), B.GetZones().GetLastMoveSeq(), Before);
		TestEqual(TEXT("体力不变"), B.FindPlayer(0)->CurrentHp, 2);
		TestEqual(TEXT("栈深不变"), B.GetFrameStackDepth(), DepthBefore);
		TestEqual(TEXT("预算已用不变"), B.GetBudget().UsedCount, BudgetBefore.UsedCount);
		TestEqual(TEXT("预算预留不变"), B.GetBudget().ReservedCount, BudgetBefore.ReservedCount);
		for (auto Stream : { EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI })
			TestEqual(TEXT("三随机流零消耗"), B.GetRng().GetStreamConsumedDraws(Stream), RngBefore.GetStreamConsumedDraws(Stream));
		TestTrue(TEXT("拒绝后无挂起和故障"), !B.HasOpenRequest() && B.GetOutcome() == EHKBattleOutcome::InProgress);
		TestEqual(TEXT("无新输入记录"), B.GetDiagnostic().InputSequence, History);
	}
	FHKBattleFlowStartConfig Cfg = HeroKillS19ARegTests::MakeConfig(19302ULL);
	FHKCardEffectParamOverride DisabledPeach; DisabledPeach.bEnabled = false; DisabledPeach.Heal = 1;
	Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_PEACH"), DisabledPeach);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	TestTrue(TEXT("扣血至 2"), K.TestOnly_SetSeatHp(0, 2, Err));
	const int32 Peach0 = K.GetZones().GetHandCards(0)[0];
	const uint64 Seq = K.GetZones().GetLastMoveSeq();
	const auto DisDiscard = K.GetZones().GetDiscardPile();
	const int32 DisHp1 = K.FindPlayer(1)->CurrentHp;
	const auto DisHistory = K.GetDiagnostic().InputSequence;
	const auto DisRng = K.GetRng();
	const auto DisBudget = K.GetBudget();
	TestFalse(TEXT("禁用药定义拒绝使用"), K.TryPlayPeachCard(0, Peach0, { 0 }, Err));
	TestEqual(TEXT("拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
	TestEqual(TEXT("拒绝后体力不变"), K.FindPlayer(0)->CurrentHp, 2);
	TestEqual(TEXT("禁用药拒绝后席 1 体力不变"), K.FindPlayer(1)->CurrentHp, DisHp1);
	TestEqual(TEXT("禁用药拒绝后弃堆不变"), K.GetZones().GetDiscardPile(), DisDiscard);
	TestEqual(TEXT("禁用药拒绝后输入序列不变"), K.GetDiagnostic().InputSequence, DisHistory);
	TestEqual(TEXT("禁用药拒绝后预算不变"), K.GetBudget().UsedCount, DisBudget.UsedCount);
	TestEqual(TEXT("禁用药拒绝后预留不变"), K.GetBudget().ReservedCount, DisBudget.ReservedCount);
	for (auto Stream : { EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI })
		TestEqual(TEXT("禁用药拒绝后三随机流零消耗"), K.GetRng().GetStreamConsumedDraws(Stream), DisRng.GetStreamConsumedDraws(Stream));
	FHKBattleFlowKernel Legal;
	auto Valid = HeroKillS19ARegTests::MakeConfig(19320);
	Valid.Seats[0].InitialHp = 2;
	if (!TestTrue(TEXT("有效药开局"), Legal.TryStart(Valid, Err))) return false;
	TestTrue(TEXT("使用有效药"), Legal.TryPlayPeachCard(0, 1, {0}, Err));
	TestEqual(TEXT("回复一点"), Legal.FindPlayer(0)->CurrentHp, 3);
	TestTrue(TEXT("药牌归弃堆"), Legal.GetZones().GetDiscardPile().Contains(1));
	TestTrue(TEXT("结算清零"), Legal.GetZones().GetSettlementPile().IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
