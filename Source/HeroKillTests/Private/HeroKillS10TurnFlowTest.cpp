// 版权与工程归属：HeroKill
// 职责：Step 10 六阶段推进、座位轮转、单次摸牌、弃牌上限、结束清理与错席错阶段拒绝测试（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS10KernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 Opening, int32 DrawPerTurn, int32 InitialHp0 = 4, int32 DeckCount = 24)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.BaseDrawPerTurn = DrawPerTurn;
		Cfg.bStartInPlayPhase = false;
		Cfg.Deck.DeckId = TEXT("DECK_S10_NEW");
		Cfg.Deck.Name = TEXT("S10 新内核回合测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < DeckCount; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = TEXT("CARD_STRIKE");
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = (s == 0) ? InitialHp0 : 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS10PhaseOrderTest, "HeroKill.S10.Turn.PhaseOrderSeatRotationAndSingleDraw", HeroKillS10KernelTests::Flags)
bool FHeroKillS10PhaseOrderTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS10KernelTests::MakeConfig(1001ULL, 1, 2), Err))) return false;
	TestEqual(TEXT("初始阶段为 Start"), K.GetPhase(), EHeroKillTurnPhase::Start);
	TestEqual(TEXT("初始行动席为 0"), K.GetTurnOwnerSeat(), 0);

	TestTrue(TEXT("Start -> Judgment"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("进入 Judgment"), K.GetPhase(), EHeroKillTurnPhase::Judgment);
	const int32 HandBeforeDraw = K.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("Judgment -> Draw"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("进入 Draw"), K.GetPhase(), EHeroKillTurnPhase::Draw);
	TestEqual(TEXT("摸牌阶段恰好摸 2 张"), K.GetZones().GetHandCards(0).Num(), HandBeforeDraw + 2);
	TestEqual(TEXT("仅发 1 次 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 1);

	TestTrue(TEXT("Draw -> Play"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("进入 Play"), K.GetPhase(), EHeroKillTurnPhase::Play);
	TestEqual(TEXT("离开摸牌不重复摸牌"), K.GetZones().GetHandCards(0).Num(), HandBeforeDraw + 2);

	TestTrue(TEXT("结束出牌进入 Discard"), K.TryEndPlay(0, Err));
	TestEqual(TEXT("进入 Discard"), K.GetPhase(), EHeroKillTurnPhase::Discard);
	TestTrue(TEXT("未超手牌上限直接进 End"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("进入 End"), K.GetPhase(), EHeroKillTurnPhase::End);
	TestTrue(TEXT("End 轮转至席 1 Start"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("轮转后行动席为 1"), K.GetTurnOwnerSeat(), 1);
	TestEqual(TEXT("新回合从 Start 起步"), K.GetPhase(), EHeroKillTurnPhase::Start);
	TestEqual(TEXT("前半轮尚未计整轮"), K.GetCompletedRounds(), 0);
	const auto Hand = K.GetZones().GetHandCards(1);
	const auto DrawPile = K.GetZones().GetDrawPile();
	if (!TestTrue(TEXT("次席进判定与摸牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err))) return false;
	TestEqual(TEXT("次席仅摸二"), K.GetZones().GetHandCards(1).Num(), Hand.Num() + 2);
	TestTrue(TEXT("按序摸牌"), K.GetZones().GetHandCards(1).Contains(DrawPile[0]) && K.GetZones().GetHandCards(1).Contains(DrawPile[1]));
	TestTrue(TEXT("次席结束及整轮推进"), K.TryAdvancePhase(Err) && K.TryEndPlay(1, Err)
		&& K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
	TestEqual(TEXT("只计一个整轮"), K.GetCompletedRounds(), 1);
	TestEqual(TEXT("轮转到首席"), K.GetTurnOwnerSeat(), 0);
	TestEqual(TEXT("每席各一次摸牌"), K.CountFactsByMoment(EHKAtomicMoment::D05), 2);
	TestEqual(TEXT("次轮开始"), K.GetPhase(), EHeroKillTurnPhase::Start);
	TestTrue(TEXT("全程守恒"), K.GetZones().VerifyConservation(Err));
	FHKBattleFlowKernel Single;
	if (!TestTrue(TEXT("原单张摸牌配置"), Single.TryStart(HeroKillS10KernelTests::MakeConfig(1004, 1, 1), Err))) return false;
	const auto Pile = Single.GetZones().GetDrawPile();
	const auto Other = Single.GetZones().GetHandCards(1);
	if (!TestTrue(TEXT("首席摸牌"), Single.TryAdvancePhase(Err) && Single.TryAdvancePhase(Err))) return false;
	TestEqual(TEXT("牌堆少一张"), Single.GetZones().GetDrawPile().Num(), Pile.Num() - 1);
	TestEqual(TEXT("首席摸到原牌顶"), Single.GetZones().GetHandCards(0), TArray<int32>({1, Pile[0]}));
	TestEqual(TEXT("次席隔离"), Single.GetZones().GetHandCards(1), Other);
	TestEqual(TEXT("摸牌计数一次"), Single.FindPlayer(0)->PerTurnCounter, 1);
	TestTrue(TEXT("进出牌"), Single.TryAdvancePhase(Err));
	TestFalse(TEXT("禁止直接越过出牌"), Single.TryAdvancePhase(Err));
	FHKStrikeActionInput Strike;
	Strike.AttackerSeat = 0;
	Strike.BackingCardIds = {1};
	Strike.TargetSeats = {1};
	uint64 Root = 0;
	if (!TestTrue(TEXT("出杀并放弃防御"), Single.TryBeginStrike(Strike, Root, Err) && Single.HasOpenRequest())) return false;
	FHKFlowDecisionSubmission Pass;
	Pass.BattleId = Single.GetBattleId();
	Pass.RequestSeq = Single.GetOpenRequest().RequestSeq;
	Pass.ResponderSeat = 1;
	Pass.Kind = Single.GetOpenFlowRequestKind();
	TestTrue(TEXT("防御放弃"), Single.SubmitDecision(Pass, Err));
	TestEqual(TEXT("出杀一次"), Single.GetStrikesUsedThisTurn(), 1);
	TestTrue(TEXT("交接"), Single.TryEndPlay(0, Err) && Single.TryAdvancePhase(Err) && Single.TryAdvancePhase(Err));
	TestEqual(TEXT("已完成一回合"), Single.FindPlayer(0)->CompletedTurnCount, 1);
	TestEqual(TEXT("下一回合编号"), Single.GetTurnNumber(), 2);
	TestEqual(TEXT("尚未完成整轮"), Single.GetCompletedRounds(), 0);
	TestEqual(TEXT("首席计数清零"), Single.FindPlayer(0)->PerTurnCounter, 0);
	TestEqual(TEXT("杀次数清零"), Single.GetStrikesUsedThisTurn(), 0);
	const auto First = Single.GetZones().GetHandCards(0);
	TestTrue(TEXT("次席摸牌"), Single.TryAdvancePhase(Err) && Single.TryAdvancePhase(Err));
	TestEqual(TEXT("次席多一张"), Single.GetZones().GetHandCards(1).Num(), Other.Num() + 1);
	TestEqual(TEXT("首席手牌不变"), Single.GetZones().GetHandCards(0), First);
	TestEqual(TEXT("次席计数一次"), Single.FindPlayer(1)->PerTurnCounter, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS10DiscardLimitTest, "HeroKill.S10.Turn.DiscardLimitAndEndCleanup", HeroKillS10KernelTests::Flags)
bool FHeroKillS10DiscardLimitTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("开局（2血3起手+2摸=5手牌，超上限3）"), K.TryStart(HeroKillS10KernelTests::MakeConfig(1002ULL, 3, 2, 2), Err))) return false;
	FHKFlowTurnStatus TmpSt; TmpSt.StatusId = TEXT("ST_TURN_TMP"); TmpSt.OwnerSeat = 0; TmpSt.bClearAtTurnEnd = true;
	TestTrue(TEXT("添加回合末清理状态"), K.TryAddTurnStatus(TmpSt, Err));
	auto Persistent = TmpSt;
	Persistent.StatusId = TEXT("ST_PERSIST");
	Persistent.bPersistAcrossTurns = true;
	TestTrue(TEXT("添加跨回合状态"), K.TryAddTurnStatus(Persistent, Err));

	while (K.GetPhase() != EHeroKillTurnPhase::Play) { TestTrue(TEXT("推进至 Play"), K.TryAdvancePhase(Err)); }
	TestTrue(TEXT("结束出牌进入 Discard"), K.TryEndPlay(0, Err));
	TestEqual(TEXT("席 0 当前手牌 5 > 上限 2"), K.GetZones().GetHandCards(0).Num(), 5);
	const auto HandBefore = K.GetZones().GetHandCards(0);
	const auto Before = K.GetZones().GetLastMoveSeq();
	const auto Budget = K.GetBudget().UsedCount;
	TestFalse(TEXT("未弃足前禁止直接推进"), K.TryAdvancePhase(Err));
	TestFalse(TEXT("他席禁止弃牌"), K.TryDiscardForTurn(1, {1, 3, 5}, Err));
	TestFalse(TEXT("重复实体拒绝"), K.TryDiscardForTurn(0, {1, 1, 3}, Err));
	TestFalse(TEXT("混入他席牌拒绝"), K.TryDiscardForTurn(0, {1, 2, 3}, Err));
	TestFalse(TEXT("超量拒绝"), K.TryDiscardForTurn(0, HandBefore, Err));
	TestEqual(TEXT("所有拒绝均零移牌"), K.GetZones().GetLastMoveSeq(), Before);
	TestEqual(TEXT("拒绝保留牌序"), K.GetZones().GetHandCards(0), HandBefore);
	TestEqual(TEXT("拒绝保留预算"), K.GetBudget().UsedCount, Budget);
	TestFalse(TEXT("弃牌不足 3 张应拒绝"), K.TryDiscardForTurn(0, { K.GetZones().GetHandCards(0)[0], K.GetZones().GetHandCards(0)[1] }, Err));
	TestEqual(TEXT("拒绝后手牌零变更"), K.GetZones().GetHandCards(0).Num(), 5);

	TArray<int32> Three = { K.GetZones().GetHandCards(0)[0], K.GetZones().GetHandCards(0)[1], K.GetZones().GetHandCards(0)[2] };
	TestTrue(TEXT("足额弃置 3 张"), K.TryDiscardForTurn(0, Three, Err));
	TestTrue(TEXT("弃牌诊断保留实体及提交顺序"), K.GetDiagnostic().RootCommand.Contains(
		FString::Printf(TEXT("Cards=[%d,%d,%d]"), Three[0], Three[1], Three[2])));
	TestEqual(TEXT("弃后剩余 2 张"), K.GetZones().GetHandCards(0).Num(), 2);
	while (K.GetTurnOwnerSeat() == 0) { TestTrue(TEXT("结束本回合"), K.TryAdvancePhase(Err)); }
	TestEqual(TEXT("仅跨回合状态保留"), K.GetActiveTurnStatuses().Num(), 1);
	TestTrue(TEXT("回合末临时状态已清理"), K.GetActiveTurnStatuses().ContainsByPredicate([](const auto& S)
	{
		return S.StatusId == TEXT("ST_PERSIST");
	}));
	TestEqual(TEXT("只清理一次"), K.CountFactsByMoment(EHKAtomicMoment::S05), 1);
	TestEqual(TEXT("弃牌批次一次"), K.CountFactsByMoment(EHKAtomicMoment::T14), 1);
	TestEqual(TEXT("弃牌实体"), K.GetZones().GetDiscardPile(), Three);
	TestEqual(TEXT("完成一回合"), K.FindPlayer(0)->CompletedTurnCount, 1);
	TestEqual(TEXT("本回合计数清零"), K.FindPlayer(0)->PerTurnCounter, 0);
	FHKBattleFlowKernel Under;
	if (!TestTrue(TEXT("未超限独立开局"), Under.TryStart(HeroKillS10KernelTests::MakeConfig(1005, 1, 1), Err))) return false;
	TestTrue(TEXT("未超限直达结束"), Under.TryAdvancePhase(Err) && Under.TryAdvancePhase(Err)
		&& Under.TryAdvancePhase(Err) && Under.TryEndPlay(0, Err) && Under.TryAdvancePhase(Err));
	TestEqual(TEXT("结束阶段"), Under.GetPhase(), EHeroKillTurnPhase::End);
	TestEqual(TEXT("手牌保留"), Under.GetZones().GetHandCards(0).Num(), 2);
	TestTrue(TEXT("没有弃牌"), Under.GetZones().GetDiscardPile().IsEmpty());
	TestTrue(TEXT("全程守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS10RejectWrongTest, "HeroKill.S10.Turn.RejectWrongSeatOrPhase", HeroKillS10KernelTests::Flags)
bool FHeroKillS10RejectWrongTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS10KernelTests::MakeConfig(1003ULL, 2, 2), Err))) return false;
	const uint64 MoveSeq0 = K.GetZones().GetLastMoveSeq();
	FHKStrikeActionInput Strike;
	Strike.AttackerSeat = 0;
	Strike.BackingCardIds = {K.GetZones().GetHandCards(0)[0]};
	Strike.TargetSeats = {1};
	uint64 Root = 0;
	const auto Opening = K.GetZones().GetHandCards(0);
	TestFalse(TEXT("起始阶段不能出杀"), K.TryBeginStrike(Strike, Root, Err));
	TestEqual(TEXT("起始阶段保留手牌"), K.GetZones().GetHandCards(0), Opening);
	TestEqual(TEXT("起始阶段不计次"), K.GetStrikesUsedThisTurn(), 0);
	TestFalse(TEXT("Start 阶段拒绝 TryEndPlay"), K.TryEndPlay(0, Err));
	TestFalse(TEXT("非行动席拒绝 TryEndPlay"), K.TryEndPlay(1, Err));
	TestFalse(TEXT("Start 阶段拒绝 TryDiscardForTurn"), K.TryDiscardForTurn(0, { K.GetZones().GetHandCards(0)[0] }, Err));
	TestEqual(TEXT("非法拒绝零移牌"), K.GetZones().GetLastMoveSeq(), MoveSeq0);

	while (K.GetPhase() != EHeroKillTurnPhase::Play) { TestTrue(TEXT("推进至 Play"), K.TryAdvancePhase(Err)); }
	TestFalse(TEXT("Play 阶段非行动席拒绝结束出牌"), K.TryEndPlay(1, Err));
	TestEqual(TEXT("仍停在席 0 Play"), K.GetPhase(), EHeroKillTurnPhase::Play);
	TestEqual(TEXT("行动席不变"), K.GetTurnOwnerSeat(), 0);
	const auto Hand = K.GetZones().GetHandCards(0);
	const auto Before = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("出牌阶段不能越过结束操作"), K.TryAdvancePhase(Err));
	const auto Other = K.GetZones().GetHandCards(1);
	Strike.AttackerSeat = 1;
	Strike.BackingCardIds = {Other[0]};
	Strike.TargetSeats = {0};
	TestFalse(TEXT("非行动席不能出杀"), K.TryBeginStrike(Strike, Root, Err));
	TestEqual(TEXT("他席手牌保持"), K.GetZones().GetHandCards(1), Other);
	TestEqual(TEXT("不消耗杀次数"), K.GetStrikesUsedThisTurn(), 0);
	TestEqual(TEXT("不改变摸牌计数"), K.FindPlayer(0)->PerTurnCounter, 1);
	TestEqual(TEXT("他席计数为零"), K.FindPlayer(1)->PerTurnCounter, 0);
	TestFalse(TEXT("出牌阶段不能提交阶段弃牌"), K.TryDiscardForTurn(0, {Hand[0]}, Err));
	TestEqual(TEXT("无移牌"), K.GetZones().GetLastMoveSeq(), Before);
	TestEqual(TEXT("牌序保持"), K.GetZones().GetHandCards(0), Hand);
	TestTrue(TEXT("合法结束重试"), K.TryEndPlay(0, Err));
	TestEqual(TEXT("进入弃牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Discard);
	TestFalse(TEXT("不能重复结束出牌"), K.TryEndPlay(0, Err));
	TestTrue(TEXT("正常进入结束阶段"), K.TryAdvancePhase(Err) && K.GetPhase() == EHeroKillTurnPhase::End);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
