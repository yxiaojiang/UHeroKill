// 版权与工程归属：HeroKill
// 职责：Step 19A 核心加固 6 项（开局/重入、部分提交封口与预检重试、跨挂起浅循环预算、锦囊濒死恢复与单次死亡、装备实时派生、判定优先级与回收隔离）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS19AKernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 SeatCount = 2, int32 Opening = 2, int32 DeckCount = 12, int32 MaxBudget = 256)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening; Cfg.MaxRootBudget = MaxBudget; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S19A"); Cfg.Deck.Name = TEXT("S19A 新内核加固牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < DeckCount; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i % 3 == 0) ? TEXT("CARD_STRIKE") : (i % 3 == 1 ? TEXT("CARD_PEACH") : TEXT("CARD_DODGE"));
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19AGateTest, "HeroKill.S19A.Gate.StartClosureAndReentryGuards", HeroKillS19AKernelTests::Flags)
bool FHeroKillS19AGateTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	// 1. 坏配置开局零副作用拒绝
	FHKBattleFlowStartConfig Bad = HeroKillS19AKernelTests::MakeConfig(19101ULL); Bad.Seats.SetNum(1);
	TestFalse(TEXT("少于 2 席拒绝开局"), K.TryStart(Bad, Err));
	TestFalse(TEXT("失败不置已开始"), K.IsStarted());

	// 2. 挂起期间禁止外部重入
	if (!TestTrue(TEXT("合法开局"), K.TryStart(HeroKillS19AKernelTests::MakeConfig(19102ULL), Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestFalse(TEXT("失败开局保留原局"), K.TryStart(Bad, Err));
	TestEqual(TEXT("局号保持"), K.GetBattleId(), 19102ULL);
	TestEqual(TEXT("原局保留手牌"), K.GetZones().GetHandCards(0).Num(), 2);
	if (!TestTrue(TEXT("出杀挂起"), K.TryBeginStrike(In, Ev, Err) && K.HasOpenRequest())) return false;
	const auto Request = K.GetOpenRequest();
	const auto Before = K.GetZones().GetLastMoveSeq();
	const auto Budget = K.GetBudget();
	const auto Ids = K.TestOnly_GetNextIds();
	const auto Rng = K.GetRng();
	const auto Progress = K.TestOnly_GetTopProgress();
	const auto Hand = K.GetZones().GetHandCards(1);
	const auto Facts = K.GetPublishedFacts().Num();
	TestEqual(TEXT("防御请求"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
	TestFalse(TEXT("禁止挂起时选意图"), K.TrySetStrikeIntent(In, Err));
	auto Reply = HKLoadoutParity::Reply(K, false);
	++Reply.BattleId;
	TestFalse(TEXT("错局拒绝"), K.SubmitDecision(Reply, Err));
	Reply.BattleId = Request.BattleId;
	++Reply.RequestSeq;
	TestFalse(TEXT("过期序号拒绝"), K.SubmitDecision(Reply, Err));
	Reply.RequestSeq = Request.RequestSeq;
	Reply.ResponderSeat = 0;
	TestFalse(TEXT("错席拒绝"), K.SubmitDecision(Reply, Err));
	Reply.ResponderSeat = 1;
	Reply.Kind = EHKFlowRequestKind::DyingRescue;
	TestFalse(TEXT("错类拒绝"), K.SubmitDecision(Reply, Err));
	Reply.Kind = EHKFlowRequestKind::StrikeDodge;
	Reply.bAccept = true;
	Reply.ChosenEntityCardId = Hand[0];
	TestFalse(TEXT("非闪拒绝"), K.SubmitDecision(Reply, Err));
	TestEqual(TEXT("零移牌"), K.GetZones().GetLastMoveSeq(), Before);
	TestEqual(TEXT("原号"), K.GetOpenRequest().RequestSeq, Request.RequestSeq);
	TestEqual(TEXT("原帧进度"), K.TestOnly_GetTopProgress(), Progress);
	TestEqual(TEXT("无新事件"), K.TestOnly_GetNextIds(), Ids);
	TestEqual(TEXT("无新事实"), K.GetPublishedFacts().Num(), Facts);
	TestEqual(TEXT("原手牌"), K.GetZones().GetHandCards(1), Hand);
	TestEqual(TEXT("预算保持"), K.GetBudget().UsedCount, Budget.UsedCount);
	TestEqual(TEXT("预留保持"), K.GetBudget().ReservedCount, Budget.ReservedCount);
	for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		TestEqual(TEXT("无抽样"), K.GetRng().GetStreamConsumedDraws(Stream), Rng.GetStreamConsumedDraws(Stream));
	TestFalse(TEXT("挂起期禁止 TryEndPlay 重入"), K.TryEndPlay(0, Err));
	TestFalse(TEXT("挂起期禁止 TryAdvancePhase 重入"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("结清请求"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestFalse(TEXT("无剩余请求"), K.HasOpenRequest());
	TestEqual(TEXT("事件栈归零"), K.GetFrameStackDepth(), 0);
	TestTrue(TEXT("杀已回收"), K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().GetDiscardPile().Contains(1));
	TestEqual(TEXT("仅扣一点"), K.FindPlayer(1)->CurrentHp, 3);
	TestTrue(TEXT("结清后允许 TryEndPlay"), K.TryEndPlay(0, Err));
	auto Terminal = HeroKillS19AKernelTests::MakeConfig(19109);
	Terminal.Seats[1].InitialHp = 1;
	FHKBattleFlowKernel B;
	if (!TestTrue(TEXT("终局局开局"), B.TryStart(Terminal, Err) && B.TryBeginStrike(In, Ev, Err))) return false;
	const auto Old = HKLoadoutParity::Reply(B, false);
	if (!TestTrue(TEXT("结清至终局"), HKLoadoutParity::DeclineAll(B, Err))) return false;
	TestEqual(TEXT("获胜"), B.GetOutcome(), EHKBattleOutcome::AllyWin);
	const auto Final = B.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("终局禁止推进"), B.TryAdvancePhase(Err));
	TestFalse(TEXT("终局拒绝应答"), B.SubmitDecision(Old, Err));
	TestEqual(TEXT("终局牌区冻结"), B.GetZones().GetLastMoveSeq(), Final);
	TestEqual(TEXT("只写一次胜负"), B.CountFactsByMoment(EHKAtomicMoment::G07), 1);
	TestTrue(TEXT("再次开局"), B.TryStart(Terminal, Err));
	TestEqual(TEXT("新局清除胜负"), B.GetOutcome(), EHKBattleOutcome::InProgress);
	TestEqual(TEXT("重新发牌"), B.GetZones().GetHandCards(0).Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19AFaultPrecheckTest, "HeroKill.S19A.Fault.PartialCommitSealsAndPrecheckRetries", HeroKillS19AKernelTests::Flags)
bool FHeroKillS19AFaultPrecheckTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS19AKernelTests::MakeConfig(19103ULL), Err))) return false;
	const uint64 SeqBefore = K.GetZones().GetLastMoveSeq();
	FHKStrikeActionInput BadIn; BadIn.AttackerSeat = 0; BadIn.BackingCardIds = { K.GetZones().GetHandCards(0)[1] }; BadIn.TargetSeats = { 1 }; // 非杀牌
	uint64 Ev = 0ULL;
	TestFalse(TEXT("预检拒绝非杀牌"), K.TryBeginStrike(BadIn, Ev, Err));
	TestEqual(TEXT("预检失败零移牌"), K.GetZones().GetLastMoveSeq(), SeqBefore);
	// 随后可合法重试
	FHKStrikeActionInput GoodIn; GoodIn.AttackerSeat = 0; GoodIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; GoodIn.TargetSeats = { 1 };
	TestTrue(TEXT("预检失败后可合法重试"), K.TryBeginStrike(GoodIn, Ev, Err));
	const auto Original = K.GetOpenRequest();
	const auto Pending = K.GetZones().GetLastMoveSeq();
	auto Invalid = HKLoadoutParity::Reply(K, true);
	Invalid.ChosenEntityCardId = 999;
	TestFalse(TEXT("不存在的防御牌不能支付"), K.SubmitDecision(Invalid, Err));
	TestEqual(TEXT("预检不封口"), K.GetOutcome(), EHKBattleOutcome::InProgress);
	TestEqual(TEXT("错误防御不移牌"), K.GetZones().GetLastMoveSeq(), Pending);
	TestEqual(TEXT("原号可重试"), K.GetOpenRequest().RequestSeq, Original.RequestSeq);
	TestTrue(TEXT("结清"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	for (bool bEmpty : {true, false})
	{
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("故障局开局"), B.TryStart(HeroKillS19AKernelTests::MakeConfig(19130 + bEmpty), Err))) return false;
		TestTrue(TEXT("注入推进故障"), B.TestOnly_PushFaultProbeFrame(bEmpty, Err));
		TestEqual(TEXT("停止推进"), B.Advance(), EHKStepOutcome::Faulted);
		TestEqual(TEXT("故障独立于平局"), B.GetOutcome(), EHKBattleOutcome::Faulted);
		TestTrue(TEXT("可诊断"), !B.GetDiagnostic().Reason.IsEmpty());
		TestTrue(TEXT("故障清栈与请求"), B.GetFrameStackDepth() == 0 && !B.HasOpenRequest());
		const auto Move = B.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("封口后不再推进"), B.TryAdvancePhase(Err));
		TestFalse(TEXT("封口后不再出杀"), B.TryBeginStrike(GoodIn, Ev, Err));
		TestEqual(TEXT("封口后不再移牌"), B.GetZones().GetLastMoveSeq(), Move);
	}
	// 1) 真实防御请求：先交错牌保号零变，再用原号合法放弃；提交受理并发布 C14 后、续体推进前注入一次性故障。
	{
		FHKBattleFlowKernel C;
		if (!TestTrue(TEXT("续体故障局开局"), C.TryStart(HeroKillS19AKernelTests::MakeConfig(19132ULL), Err))) return false;
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { C.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		if (!TestTrue(TEXT("发起杀并挂起防御"), C.TryBeginStrike(SIn, Ev, Err) && C.HasOpenRequest())) return false;
		const auto OpenBefore = C.GetOpenRequest();
		const uint64 SeqBeforeBad = C.GetZones().GetLastMoveSeq();
		auto WrongReply = HKLoadoutParity::Reply(C, true);
		WrongReply.ChosenEntityCardId = 999;
		TestFalse(TEXT("错牌拒绝保号"), C.SubmitDecision(WrongReply, Err));
		TestEqual(TEXT("错牌未移牌"), C.GetZones().GetLastMoveSeq(), SeqBeforeBad);
		TestEqual(TEXT("错牌保留原号"), C.GetOpenRequest().RequestSeq, OpenBefore.RequestSeq);
		TestEqual(TEXT("错牌不封口"), C.GetOutcome(), EHKBattleOutcome::InProgress);

		const auto ValidPass = HKLoadoutParity::Reply(C, false);
		C.TestOnly_SetFailAfterDecisionCommit(true);
		TestFalse(TEXT("提交后续体故障返回 false"), C.SubmitDecision(ValidPass, Err));
		TestEqual(TEXT("进入 Faulted 封口"), C.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码 InternalWriteFailure"), C.GetDiagnostic().Code, EHKFaultCode::InternalWriteFailure);
		TestTrue(TEXT("故障原因非空"), !C.GetDiagnostic().Reason.IsEmpty());
		TestFalse(TEXT("原请求已关闭"), C.HasOpenRequest());
		TestEqual(TEXT("无规则胜负写入"), C.CountFactsByMoment(EHKAtomicMoment::G07), 0);
		TestEqual(TEXT("已提交放弃事实 C14 保留一次"), C.CountFactsByMoment(EHKAtomicMoment::C14), 1);
		const FString DecisionTag = FString::Printf(TEXT("Decision(Seq=%llu,Seat=%d,Kind=%d,Accept=0"),
			ValidPass.RequestSeq, ValidPass.ResponderSeat, static_cast<int32>(ValidPass.Kind));
		int32 RecordedCount = 0;
		for (const FString& Line : C.GetDiagnostic().InputSequence)
		{
			if (Line.Contains(DecisionTag)) ++RecordedCount;
		}
		TestEqual(TEXT("受理输入恰记录一次"), RecordedCount, 1);
		const int32 InputCountAfterFault = C.GetDiagnostic().InputSequence.Num();
		TestFalse(TEXT("原号再答被拒"), C.SubmitDecision(ValidPass, Err));
		TestFalse(TEXT("故障后拒绝推进"), C.TryAdvancePhase(Err));
		TestEqual(TEXT("拒绝后输入序列不变"), C.GetDiagnostic().InputSequence.Num(), InputCountAfterFault);
		TestTrue(TEXT("守恒"), C.GetZones().VerifyConservation(Err));
	}
	// 2) 正常摸牌：重洗补摸故障封口（对照正常回收与合法空堆）。
	{
		auto MakeDrawCfg = [](uint64 Id, bool bAllowRecycle)
		{
			auto Cfg = HeroKillS19AKernelTests::MakeConfig(Id, 2, 1, 4, 256);
			Cfg.bStartInPlayPhase = false;
			Cfg.BaseDrawPerTurn = 1;
			Cfg.Deck.bAllowDiscardRecycle = bAllowRecycle;
			return Cfg;
		};
		// 2a. 回收完成但补摸失败 -> 必须封口且真牌堆已回收、手牌未增、禁重试
		FHKBattleFlowKernel D;
		if (!TestTrue(TEXT("正常摸牌故障局开局"), D.TryStart(MakeDrawCfg(19133ULL, true), Err))) return false;
		const TArray<int32> DrawIds = D.GetZones().GetDrawPile();
		for (int32 CardId : DrawIds)
		{
			if (!TestTrue(TEXT("移摸牌堆入弃堆"), D.TestOnly_MoveCardDirect(CardId, FHeroKillCardLocation::MakeDiscardPile(), Err))) return false;
		}
		if (!TestTrue(TEXT("进判定阶段"), D.TryAdvancePhase(Err))) return false;
		const TArray<int32> HandBefore = D.GetZones().GetHandCards(0);
		const uint64 ShuffleBeforeFault = D.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		D.TestOnly_SetFailAfterRecycle(true);
		TestFalse(TEXT("正常摸牌回收后补摸失败返回 false"), D.TryAdvancePhase(Err));
		TestEqual(TEXT("正常摸牌进入 Faulted"), D.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码 InternalWriteFailure"), D.GetDiagnostic().Code, EHKFaultCode::InternalWriteFailure);
		TestEqual(TEXT("手牌未增加"), D.GetZones().GetHandCards(0), HandBefore);
		TestEqual(TEXT("弃牌已回收进摸牌堆"), D.GetZones().GetDrawPile().Num(), DrawIds.Num());
		TestEqual(TEXT("弃牌堆已空"), D.GetZones().GetDiscardPile().Num(), 0);
		const uint64 ShuffleAfterFault = D.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		TestTrue(TEXT("回收已推进洗牌流"), ShuffleAfterFault > ShuffleBeforeFault);
		TestFalse(TEXT("封口后禁再推进"), D.TryAdvancePhase(Err));
		TestEqual(TEXT("重试被拒后手牌不变"), D.GetZones().GetHandCards(0), HandBefore);
		TestEqual(TEXT("封口后不再重洗"), D.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleAfterFault);
		TestTrue(TEXT("守恒"), D.GetZones().VerifyConservation(Err));

		// 2d. 挂载 D07/D05 监听触发 bNeedReserve==true，验证重洗补摸失败时预留槽必须归零
		auto ReserveCfg = MakeDrawCfg(19137ULL, true);
		FHKFlowListenerSpec DrawHook;
		DrawHook.Registration.OwnerSeat = 0; DrawHook.Registration.SkillId = TEXT("SK_S19A_DRAW_RESV");
		DrawHook.Registration.HandlerId = TEXT("EFF_DRAW_CARDS"); DrawHook.Registration.ListenMoment = EHKAtomicMoment::D07;
		DrawHook.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		DrawHook.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		DrawHook.Action = EHKFlowListenerAction::DrawCards; DrawHook.IntParam = 1;
		ReserveCfg.Listeners.Add(DrawHook);
		FHKBattleFlowKernel Resv;
		if (!TestTrue(TEXT("预留释放对照局开局"), Resv.TryStart(ReserveCfg, Err))) return false;
		const TArray<int32> ResvDrawIds = Resv.GetZones().GetDrawPile();
		for (int32 CardId : ResvDrawIds)
		{
			if (!TestTrue(TEXT("移摸牌堆入弃堆"), Resv.TestOnly_MoveCardDirect(CardId, FHeroKillCardLocation::MakeDiscardPile(), Err))) return false;
		}
		if (!TestTrue(TEXT("进判定阶段"), Resv.TryAdvancePhase(Err))) return false;
		Resv.TestOnly_SetFailAfterRecycle(true);
		TestFalse(TEXT("有监听预留时重洗补摸失败返回 false"), Resv.TryAdvancePhase(Err));
		TestEqual(TEXT("进入 Faulted"), Resv.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("失败后预留槽归零"), Resv.GetBudget().ReservedCount, 0);
		TestTrue(TEXT("守恒"), Resv.GetZones().VerifyConservation(Err));

		// 2b. 正常回收成功对照
		FHKBattleFlowKernel OkRecycle;
		if (!TestTrue(TEXT("正常回收对照局开局"), OkRecycle.TryStart(MakeDrawCfg(19134ULL, true), Err))) return false;
		const TArray<int32> OkDrawIds = OkRecycle.GetZones().GetDrawPile();
		for (int32 CardId : OkDrawIds)
		{
			if (!TestTrue(TEXT("移摸牌堆入弃堆"), OkRecycle.TestOnly_MoveCardDirect(CardId, FHeroKillCardLocation::MakeDiscardPile(), Err))) return false;
		}
		if (!TestTrue(TEXT("进判定阶段"), OkRecycle.TryAdvancePhase(Err))) return false;
		const int32 OkHandBefore = OkRecycle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("正常回收成功"), OkRecycle.TryAdvancePhase(Err));
		TestEqual(TEXT("回收成功保持进行中"), OkRecycle.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("正常摸到 1 张"), OkRecycle.GetZones().GetHandCards(0).Num(), OkHandBefore + 1);
		TestEqual(TEXT("记录 D07 回收"), OkRecycle.CountFactsByMoment(EHKAtomicMoment::D07), 1);
		TestTrue(TEXT("守恒"), OkRecycle.GetZones().VerifyConservation(Err));

		// 2c. 合法空堆对照（双空不故障）
		FHKBattleFlowKernel EmptyOk;
		if (!TestTrue(TEXT("合法空堆对照局开局"), EmptyOk.TryStart(MakeDrawCfg(19135ULL, true), Err))) return false;
		const TArray<int32> EmptyIds = EmptyOk.GetZones().GetDrawPile();
		for (int32 CardId : EmptyIds)
		{
			if (!TestTrue(TEXT("移摸牌堆入移出区"), EmptyOk.TestOnly_MoveCardDirect(CardId, FHeroKillCardLocation::MakeRemoved(), Err))) return false;
		}
		if (!TestTrue(TEXT("进判定阶段"), EmptyOk.TryAdvancePhase(Err))) return false;
		const int32 EmptyHandBefore = EmptyOk.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("合法双空不故障"), EmptyOk.TryAdvancePhase(Err));
		TestEqual(TEXT("合法双空保持进行中"), EmptyOk.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("双空手牌不变"), EmptyOk.GetZones().GetHandCards(0).Num(), EmptyHandBefore);
		TestTrue(TEXT("守恒"), EmptyOk.GetZones().VerifyConservation(Err));
	}
	// 3) 概率摸牌（StrikeGreed）重洗补摸故障封口
	{
		auto ProbCfg = HeroKillS19AKernelTests::MakeConfig(19136ULL, 2, 1, 4, 256);
		FHKProbSourceSpec Greed;
		Greed.OwnerSeat = 0; Greed.SkillId = TEXT("SK_S19A_GREED");
		Greed.HookKind = EHKProbHookKind::StrikeGreed;
		Greed.UnitKind = EHKProbUnitGranularity::PerTargetItem;
		Greed.BasePermyriad = 10000;
		ProbCfg.ProbSources = { Greed };
		FHKBattleFlowKernel P;
		if (!TestTrue(TEXT("概率摸牌故障局开局"), P.TryStart(ProbCfg, Err))) return false;
		const TArray<int32> ProbDrawIds = P.GetZones().GetDrawPile();
		for (int32 CardId : ProbDrawIds)
		{
			if (!TestTrue(TEXT("移摸牌堆入弃堆"), P.TestOnly_MoveCardDirect(CardId, FHeroKillCardLocation::MakeDiscardPile(), Err))) return false;
		}
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { P.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		if (!TestTrue(TEXT("出杀挂起防御"), P.TryBeginStrike(SIn, Ev, Err) && P.HasOpenRequest())) return false;
		const TArray<int32> ProbHandBefore = P.GetZones().GetHandCards(0);
		P.TestOnly_SetFailAfterRecycle(true);
		TestFalse(TEXT("概率摸牌回收后补摸失败返回 false"), P.SubmitDecision(HKLoadoutParity::Reply(P, false), Err));
		TestEqual(TEXT("概率摸牌进入 Faulted"), P.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码 InternalWriteFailure"), P.GetDiagnostic().Code, EHKFaultCode::InternalWriteFailure);
		TestEqual(TEXT("概率摸牌手牌未增"), P.GetZones().GetHandCards(0), ProbHandBefore);
		TestEqual(TEXT("弃牌已回收进摸牌堆"), P.GetZones().GetDrawPile().Num(), ProbDrawIds.Num());
		TestFalse(TEXT("封口后禁再推进"), P.TryAdvancePhase(Err));
		TestTrue(TEXT("守恒"), P.GetZones().VerifyConservation(Err));
	}
	// 4) 1A 延时补摸弃牌后、补摸前故障注入：已弃延时牌留弃堆、未补摸、Faulted 封口不可重试/推进，附正常补摸对照
	{
		auto MakeDelayDrawCfg = [](uint64 Seed)
		{
			auto DCfg = HeroKillS19AKernelTests::MakeConfig(Seed, 2, 1, 8, 256);
			DCfg.BaseDrawPerTurn = 0;
			DCfg.Deck.Entries[2].Suit = EHeroKillCardSuit::Heart; // 席 1 判定翻红桃命中
			FHeroKillCardRank::TryCreatePhysical(7, DCfg.Deck.Entries[2].Rank);
			return DCfg;
		};
		FHKTestDelayedSpec Spec;
		Spec.EffectiveCardId = TEXT("DELAY_TEST_DRAW_ON_MATCH");
		Spec.bHasSuit = true;
		Spec.MatchSuit = EHeroKillCardSuit::Heart;
		Spec.DrawOnSuccess = 1;

		// 4a. 故障注入：弃延时牌完成、补摸前封口
		FHKBattleFlowKernel FaultD;
		if (!TestTrue(TEXT("延时补摸故障局开局"), FaultD.TryStart(MakeDelayDrawCfg(19137ULL), Err))) return false;
		const int32 DelayedCard = FaultD.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("放置自定义补摸延时到席 1"), FaultD.TestOnly_ValidateAndPlaceCustomDelayed(0, 1, DelayedCard, Spec, Err))) return false;
		if (!TestTrue(TEXT("轮转至席 1 起始阶段"), FaultD.TryEndPlay(0, Err) && FaultD.TryAdvancePhase(Err) && FaultD.TryAdvancePhase(Err))) return false;
		TestEqual(TEXT("当前为席 1 起始阶段"), FaultD.GetTurnOwnerSeat(), 1);
		const TArray<int32> Hand1Before = FaultD.GetZones().GetHandCards(1);
		FaultD.TestOnly_SetFailBeforeDelayedDraw(true);
		const bool bStepOk = FaultD.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(FaultD, Err);
		TestFalse(TEXT("补摸前注入故障导致失败"), bStepOk);
		TestEqual(TEXT("延时补摸故障进入 Faulted"), FaultD.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码为 InternalWriteFailure"), FaultD.GetDiagnostic().Code, EHKFaultCode::InternalWriteFailure);
		TestTrue(TEXT("已弃置延时牌留在弃牌堆"), FaultD.GetZones().GetDiscardPile().Contains(DelayedCard));
		TestFalse(TEXT("延时牌已离开判定区"), FaultD.GetZones().GetJudgmentCards(1).Contains(DelayedCard));
		TestEqual(TEXT("未发生补摸，席 1 手牌不变"), FaultD.GetZones().GetHandCards(1), Hand1Before);
		TestFalse(TEXT("Faulted 封口后禁止继续推进"), FaultD.TryAdvancePhase(Err));
		TestFalse(TEXT("Faulted 封口后禁止结束出牌"), FaultD.TryEndPlay(1, Err));
		TestTrue(TEXT("延时补摸故障守恒"), FaultD.GetZones().VerifyConservation(Err));

		// 4b. 正常补摸对照
		FHKBattleFlowKernel OkD;
		if (!TestTrue(TEXT("延时补摸正例局开局"), OkD.TryStart(MakeDelayDrawCfg(19138ULL), Err))) return false;
		const int32 OkDelayedCard = OkD.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("放置正例补摸延时到席 1"), OkD.TestOnly_ValidateAndPlaceCustomDelayed(0, 1, OkDelayedCard, Spec, Err))) return false;
		if (!TestTrue(TEXT("正例轮转至席 1 起始阶段"), OkD.TryEndPlay(0, Err) && OkD.TryAdvancePhase(Err) && OkD.TryAdvancePhase(Err))) return false;
		const int32 OkHand1Before = OkD.GetZones().GetHandCards(1).Num();
		TestTrue(TEXT("正例判定命中并正常补摸"), OkD.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(OkD, Err));
		TestEqual(TEXT("正例保持进行中"), OkD.GetOutcome(), EHKBattleOutcome::InProgress);
		TestTrue(TEXT("正例延时牌入弃牌堆"), OkD.GetZones().GetDiscardPile().Contains(OkDelayedCard));
		TestEqual(TEXT("正例席 1 手牌加 1"), OkD.GetZones().GetHandCards(1).Num(), OkHand1Before + 1);
		TestTrue(TEXT("正例守恒"), OkD.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19ABudgetTest, "HeroKill.S19A.Budget.CrossSuspendShallowLoopAndReset", HeroKillS19AKernelTests::Flags)
bool FHeroKillS19ABudgetTest::RunTest(const FString& Parameters)
{
	for (int32 Limit : {1, 2})
	{
		auto Config = HeroKillS19AKernelTests::MakeConfig(19140 + Limit, 2, 2, 12, Limit);
		Config.BaseDrawPerTurn = 1;
		Config.Deck.Entries[4].CardId = TEXT("CARD_STRIKE");
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("紧预算开局"), B.TryStart(Config, Error))) return false;
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {1};
		uint64 Root = 0;
		if (!TestTrue(TEXT("出杀挂起"), B.TryBeginStrike(Attack, Root, Error) && B.HasOpenRequest())) return false;
		TestEqual(TEXT("挂起消耗一格"), B.GetBudget().UsedCount, 1);
		TestEqual(TEXT("同根"), B.GetBudget().ActiveRootEventId, Root);
		auto Pass = HKLoadoutParity::Reply(B, false);
		TestEqual(TEXT("放弃防御后按预算推进"), B.SubmitDecision(Pass, Error), Limit == 2);
		TestEqual(TEXT("超限应在扣血前拦截"), B.FindPlayer(1)->CurrentHp, Limit == 2 ? 3 : 4);
		TestFalse(TEXT("无悬挂请求"), B.HasOpenRequest());
		TestEqual(TEXT("无剩余预留"), B.GetBudget().ReservedCount, 0);
		if (Limit == 1)
		{
			TestEqual(TEXT("超限故障"), B.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
			TestEqual(TEXT("故障根号"), B.GetDiagnostic().RootEventId, Root);
			TestFalse(TEXT("不得重复响应"), B.SubmitDecision(Pass, Error));
			TestFalse(TEXT("故障禁止推进"), B.TryAdvancePhase(Error));
			continue;
		}
		TestEqual(TEXT("两格恰足"), B.GetBudget().UsedCount, 2);
		TestTrue(TEXT("同局开启下一根"), B.TryEndPlay(0, Error) && B.TryAdvancePhase(Error)
			&& B.TryAdvancePhase(Error) && HKLoadoutParity::AdvanceToPlay(B, Error));
		Attack.AttackerSeat = 1;
		Attack.TargetSeats = {0};
		Attack.BackingCardIds = {B.GetZones().GetHandCards(1).Last()};
		uint64 Next = 0;
		if (!TestTrue(TEXT("新根可出杀"), B.TryBeginStrike(Attack, Next, Error))) return false;
		TestTrue(TEXT("根号更新"), Next != Root && B.GetBudget().ActiveRootEventId == Next);
		TestEqual(TEXT("新根重新计费"), B.GetBudget().UsedCount, 1);
		TestTrue(TEXT("再结清"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error));
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Error));
	}
	FHKBattleFlowStartConfig Cfg = HeroKillS19AKernelTests::MakeConfig(19104ULL, 2, 2, 16, 10);
	FHKFlowListenerSpec Loop;
	Loop.Registration.Category = EHKSourceCategory::Innate; Loop.Registration.OwnerSeat = 0;
	Loop.Registration.SkillId = TEXT("SK_S19A_LOOP"); Loop.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	Loop.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; Loop.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Loop.Registration.ListenMoment = EHKAtomicMoment::D05; Loop.Registration.bMandatory = true;
	Loop.Action = EHKFlowListenerAction::DrawCards; Loop.IntParam = 1;
	Cfg.Listeners.Add(Loop);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKFlowListenerSpec Start = Loop; Start.Registration.SkillId = TEXT("SK_S19A_START"); Start.Registration.ListenMoment = EHKAtomicMoment::H08;
	uint64 Sid = 0ULL; TestTrue(TEXT("挂启动"), K.TestOnly_AddListener(Start, Sid, Err));
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL; K.TryBeginDamage(Dmg, Ev, Err);
	TestEqual(TEXT("浅循环预算耗尽置 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
	TestEqual(TEXT("故障码为 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
	auto Limit = HeroKillS19AKernelTests::MakeConfig(19141, 2, 1, 12, 3);
	for (int32 Count : {2, 3})
	{
		auto Shallow = HeroKillS19AKernelTests::MakeConfig(19142, 4, 1, 12, 3);
		auto& Profile = Shallow.SeatProfiles.FindOrAdd(0);
		Profile.MaxStrikeTargets = 3;
		Profile.bStrikeIgnoreDistance = true;
		FHKBattleFlowKernel Live;
		if (!TestTrue(TEXT("三格预算局"), Live.TryStart(Shallow, Err))) return false;
		FHKStrikeActionInput Group;
		Group.AttackerSeat = 0;
		Group.BackingCardIds = {1};
		for (int32 Seat = 1; Seat <= Count; ++Seat) Group.TargetSeats.Add(Seat);
		if (!TestTrue(TEXT("浅栈多目标杀"), Live.TryBeginStrike(Group, Ev, Err))) return false;
		for (int32 Seat = 1; Seat <= Count; ++Seat)
		{
			TestEqual(TEXT("挂起仅保留父攻击"), Live.GetFrameStackDepth(), 1);
			TestEqual(TEXT("累计按事件计费"), Live.GetBudget().UsedCount, Seat);
			TestEqual(TEXT("依次防御"), Live.GetOpenRequest().ResponderSeat, Seat);
			TestEqual(TEXT("第四格写前拒绝"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, false), Err), Seat < 3);
		}
		TestEqual(TEXT("三格恰足或超限"), Live.GetOutcome(), Count == 2 ? EHKBattleOutcome::InProgress : EHKBattleOutcome::Faulted);
		TestEqual(TEXT("首伤保留"), Live.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("次伤保留"), Live.FindPlayer(2)->CurrentHp, 3);
		TestEqual(TEXT("第三席未扣血"), Live.FindPlayer(3)->CurrentHp, 4);
		TestTrue(TEXT("结清或封口均无悬挂"), !Live.HasOpenRequest() && Live.GetZones().VerifyConservation(Err));
	}
	Limit.MaxRounds = 1;
	Limit.bStartInPlayPhase = false;
	Limit.BaseDrawPerTurn = 1;
	FHKBattleFlowKernel Round;
	if (!TestTrue(TEXT("一轮上限"), Round.TryStart(Limit, Err))) return false;
	for (int32 Seat : {0, 1})
	{
		TestTrue(TEXT("正常回合"), Round.TryAdvancePhase(Err) && Round.TryAdvancePhase(Err)
			&& Round.TryAdvancePhase(Err) && Round.TryEndPlay(Seat, Err)
			&& Round.TryAdvancePhase(Err) && Round.TryAdvancePhase(Err));
	}
	TestEqual(TEXT("正常满轮非预算故障"), Round.GetOutcome(), EHKBattleOutcome::DrawRoundLimit);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19ADyingTest, "HeroKill.S19A.Dying.TrickRescueRestoresParentAndDeathOnce", HeroKillS19AKernelTests::Flags)
bool FHeroKillS19ADyingTest::RunTest(const FString& Parameters)
{
	for (bool bRescue : {false, true})
	{
		auto Config = HeroKillS19AKernelTests::MakeConfig(19150 + bRescue, 3, 2, 12);
		Config.Deck.Entries[0].CardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		Config.Deck.Entries[4].CardId = TEXT("CARD_DEMO_PEACH");
		Config.Seats[1].InitialHp = 1;
		Config.CardEffectParamsByCardId.Add(TEXT("CARD_PEACH")).bEnabled = false;
		Config.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH")).Heal = 1;
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("双目标开局"), B.TryStart(Config, Error))) return false;
		FHKTrickActionInput Trick;
		Trick.ActorSeat = 0;
		Trick.TargetSeats = {1, 2};
		Trick.Kind = EHKTrickKind::NormalDamage;
		Trick.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		Trick.BackingCardIds = {1};
		Trick.Amount = 1;
		uint64 Root = 0;
		if (!TestTrue(TEXT("双目标锦囊"), B.TryBeginTrick(Trick, Root, Error))) return false;
		const FString Targets = FString::Printf(TEXT("Targets=[Seat=1,Kind=%d,Amount=1][Seat=2,Kind=%d,Amount=1],CanNullify=1,Nullify="),
			static_cast<int32>(Trick.Kind), static_cast<int32>(Trick.Kind));
		TestTrue(TEXT("逐目标效果及无懈白名单进入根命令"), B.GetDiagnostic().RootCommand.Contains(Targets));
		auto DeclineNullify = [&]()
		{
			for (int32 i = 0; i < 3 && B.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond; ++i)
				if (!B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error)) return false;
			return true;
		};
		if (!TestTrue(TEXT("首项求药"), DeclineNullify() && B.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)) return false;
		TestEqual(TEXT("首项零血"), B.FindPlayer(1)->CurrentHp, 0);
		TestEqual(TEXT("次项未提前扣血"), B.FindPlayer(2)->CurrentHp, 4);
		TestEqual(TEXT("同阵营先问濒死席"), B.GetOpenRequest().ResponderSeat, 1);
		TestTrue(TEXT("父锦囊保留"), B.TestOnly_GetFrameStackKinds().Contains(EHKFlowFrameKind::TrickResolve)
			&& B.GetZones().GetSettlementCardsByEvent(Root).Contains(1));
		const auto Request = B.GetOpenRequest();
		const auto Before = B.GetZones().GetLastMoveSeq();
		auto Reply = HKLoadoutParity::Reply(B, true);
		Reply.ChosenEntityCardId = 2;
		TestFalse(TEXT("禁用药拒绝"), B.SubmitDecision(Reply, Error));
		TestEqual(TEXT("保留原号"), B.GetOpenRequest().RequestSeq, Request.RequestSeq);
		TestEqual(TEXT("未消费药"), B.GetZones().GetLastMoveSeq(), Before);
		if (bRescue)
		{
			Reply.ChosenEntityCardId = 5;
			if (!TestTrue(TEXT("合法自救"), B.SubmitDecision(Reply, Error))) return false;
			TestEqual(TEXT("恢复一血"), B.FindPlayer(1)->CurrentHp, 1);
			TestEqual(TEXT("首项伤后一次"), B.CountFactsByMoment(EHKAtomicMoment::H08), 1);
		}
		else
		{
			TestTrue(TEXT("放弃自救"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error));
			if (!TestTrue(TEXT("同阵营次席求药"), B.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue
				&& B.GetOpenRequest().ResponderSeat == 2)) return false;
			TestTrue(TEXT("放弃救援"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error));
		}
		TestEqual(TEXT("首项存活"), B.FindPlayer(1)->bAlive, bRescue);
		TestEqual(TEXT("死亡次数"), B.CountFactsByMoment(EHKAtomicMoment::L09), bRescue ? 0 : 1);
		TestTrue(TEXT("恢复次项无懈"), B.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond);
		TestEqual(TEXT("仍属原根"), B.GetBudget().ActiveRootEventId, Root);
		TestTrue(TEXT("次项结清"), DeclineNullify());
		TestEqual(TEXT("次项仅受一次伤害"), B.FindPlayer(2)->CurrentHp, 3);
		TestTrue(TEXT("无重复支付及残留"), B.CountFactsByMoment(EHKAtomicMoment::C03) == 1
			&& B.GetFrameStackDepth() == 0 && !B.HasOpenRequest() && B.GetZones().GetSettlementPile().IsEmpty());
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Error));
	}
	FHKBattleFlowStartConfig CfgT = HeroKillS19AKernelTests::MakeConfig(19105ULL, 3, 2, 12);
	for (bool bRescue : {false, true})
	{
		auto Mix = HeroKillS19AKernelTests::MakeConfig(19109, 2, 2, 12);
		Mix.FirstActiveSeat = 1;
		Mix.Seats[0].InitialHp = 1;
		Mix.Deck.Entries[0].CardId = TEXT("CARD_PEACH");
		Mix.Deck.Entries[1].CardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		Mix.Deck.Entries[2].CardId = TEXT("CARD_DEMO_PEACH");
		Mix.CardEffectParamsByCardId.Add(TEXT("CARD_PEACH")).bEnabled = false;
		Mix.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH")).Heal = 1;
		auto& Def = Mix.LoadoutCatalog.CardsById.Add(TEXT("CARD_DEMO_TRICK_DAMAGE"));
		Def.CardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		Def.bEnabled = true;
		Def.Category = EHeroKillCardCategory::Trick;
		Def.Effects.Add(HKLoadoutParity::MakeEffect(TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1));
		auto& Draw = Def.Effects.Add_GetRef(HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Draw.Params.Add(TEXT("TargetIndex"), FHeroKillEffectParamValue::MakeInt(1));
		FHKBattleFlowKernel Live;
		FString Error;
		if (!TestTrue(TEXT("混合锦囊开局"), Live.TryStart(Mix, Error))) return false;
		FHKTrickActionInput Mixed;
		Mixed.Kind = EHKTrickKind::NormalDamage;
		Mixed.EffectiveCardId = Def.CardId;
		Mixed.ActorSeat = 1;
		Mixed.BackingCardIds = {2};
		Mixed.TargetSeats = {0};
		Mixed.Amount = 1;
		uint64 Root = 0;
		const auto Seq = Live.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("缺少牌定义所需的次项"), Live.TryBeginTrick(Mixed, Root, Error));
		TestEqual(TEXT("缺项目标不移牌"), Live.GetZones().GetLastMoveSeq(), Seq);
		Mixed.TargetSeats = {0, 1};
		if (!TestTrue(TEXT("伤害后自摸"), Live.TryBeginTrick(Mixed, Root, Error))) { AddError(Error); return false; }
		for (int32 N = 0; N < 2 && Live.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond; ++N)
			if (!Live.SubmitDecision(HKLoadoutParity::Reply(Live, false), Error)) return false;
		if (!TestEqual(TEXT("首项进入求药"), Live.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue)) return false;
		const int32 Hand = Live.GetZones().GetHandCards(1).Num();
		const auto Top = Live.GetZones().GetDrawPile()[0];
		auto Save = HKLoadoutParity::Reply(Live, true);
		Save.ChosenEntityCardId = 1;
		TestFalse(TEXT("禁用药原号拒绝"), Live.SubmitDecision(Save, Error));
		TestEqual(TEXT("保留原号"), Live.GetOpenRequest().RequestSeq, Save.RequestSeq);
		Save.bAccept = bRescue;
		Save.ChosenEntityCardId = bRescue ? 3 : FHeroKillEntityCard::InvalidEntityCardId;
		if (!TestTrue(TEXT("交合法药或放弃"), Live.SubmitDecision(Save, Error))) return false;
		if (bRescue)
		{
			TestEqual(TEXT("次项重新询问抵消"), Live.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
			TestEqual(TEXT("父根保留"), Live.GetBudget().ActiveRootEventId, Root);
		}
		TestTrue(TEXT("混合锦囊收尾"), HKLoadoutParity::DeclineAll(Live, Error));
		TestEqual(TEXT("终局阻断后项"), Live.GetOutcome(), bRescue ? EHKBattleOutcome::InProgress : EHKBattleOutcome::EnemyWin);
		TestEqual(TEXT("救回只摸一张"), Live.GetZones().GetHandCards(1).Num(), Hand + (bRescue ? 1 : 0));
		TestEqual(TEXT("牌顶实体去向"), Live.GetZones().GetHandCards(1).Contains(Top), bRescue);
		TestEqual(TEXT("死亡仅一次"), Live.CountFactsByMoment(EHKAtomicMoment::L09), bRescue ? 0 : 1);
		TestTrue(TEXT("混合链结清"), !Live.HasOpenRequest() && Live.GetZones().VerifyConservation(Error));
	}
	CfgT.Seats[1].InitialHp = 1;
	CfgT.Deck.Entries[0].CardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("3席锦囊局开局"), K.TryStart(CfgT, Err))) return false;
	FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDamage; TIn.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
	TIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; TIn.TargetSeats = { 1 }; TIn.Amount = 1;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("锦囊伤害致濒死"), K.TryBeginTrick(TIn, Ev, Err));
	while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
	{
		TestTrue(TEXT("放弃无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	}
	TestEqual(TEXT("进入濒死求药"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
	while (K.HasOpenRequest()) { TestTrue(TEXT("放弃求药致死"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err)); }
	TestFalse(TEXT("席 1 阵亡"), K.FindPlayer(1)->bAlive);
	TestEqual(TEXT("单次死亡确认"), K.CountFactsByMoment(EHKAtomicMoment::L09), 1);
	TestEqual(TEXT("非终局"), K.GetOutcome(), EHKBattleOutcome::InProgress);
	TestEqual(TEXT("未写胜负"), K.CountFactsByMoment(EHKAtomicMoment::G07), 0);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19AEquipmentTest, "HeroKill.S19A.Equipment.RealtimeDerivationAcrossAllMutations", HeroKillS19AKernelTests::Flags)
bool FHeroKillS19AEquipmentTest::RunTest(const FString& Parameters)
{
	{
		auto Config = HeroKillS19AKernelTests::MakeConfig(19160, 3, 4, 18);
		Config.Seats[1].InitialHp = 1;
		auto AddEquip = [&](int32 Id, const TCHAR* Key, EHeroKillEquipmentSlot Slot, int32 Range, int32 Off, int32 Def)
		{
			Config.Deck.Entries[Id - 1].CardId = Key;
			auto& Rule = Config.EquipRulesByCardId.Add(Key);
			Rule.CardId = Key;
			Rule.Slot = Slot;
			Rule.bIsEquipment = true;
			Rule.AttackRange = Range;
			Rule.OffensiveDistanceDelta = Off;
			Rule.DefensiveDistanceDelta = Def;
		};
		AddEquip(1, TEXT("CARD_W2"), EHeroKillEquipmentSlot::Weapon, 2, 0, 0);
		AddEquip(4, TEXT("CARD_W3"), EHeroKillEquipmentSlot::Weapon, 3, 0, 0);
		AddEquip(7, TEXT("CARD_OFF"), EHeroKillEquipmentSlot::OffensiveHorse, 1, -1, 0);
		AddEquip(2, TEXT("CARD_DEF"), EHeroKillEquipmentSlot::DefensiveHorse, 1, 0, 1);
		Config.Deck.Entries[9].CardId = TEXT("CARD_STRIKE");
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("装备变化局开局"), B.TryStart(Config, Error))) return false;
		const auto Def = FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse);
		const auto Discard = FHeroKillCardLocation::MakeDiscardPile();
		TestTrue(TEXT("布置防御马"), B.TestOnly_MoveCardDirect(2, Def, Error));
		auto Check = [&](int32 Range, int32 Distance)
		{
			int32 Actual = 0;
			int32 Remaining = 0;
			bool bUnlimited = false;
			FHKPrecheckService::QueryAttackRangeAndStrikeQuota(B.GetZones(), B.TestOnly_GetEquipRules(), 0, {}, 1, 0, Actual, bUnlimited, Remaining);
			TestEqual(TEXT("实时射程"), Actual, Range);
			const TArray<FHeroKillPlayerState> Players = {*B.FindPlayer(0), *B.FindPlayer(1), *B.FindPlayer(2)};
			TestEqual(TEXT("实时距离"), FHKPrecheckService::ComputeEffectiveDistance(Players, B.GetZones(), B.TestOnly_GetEquipRules(), 0, 1, {}), Distance);
		};
		Check(1, 2);
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {10};
		TestFalse(TEXT("防御马使距离超限"), B.PreviewStrikeEligibility(Attack, Error));
		TestTrue(TEXT("两格武器"), B.TryPlayEquipment(0, 1, Error) && B.PreviewStrikeEligibility(Attack, Error));
		Check(2, 2);
		TestTrue(TEXT("替换三格武器"), B.TryPlayEquipment(0, 4, Error));
		Check(3, 2);
		TestEqual(TEXT("旧武器入弃堆"), B.GetZones().FindEntityCard(1)->Location, Discard);
		TestEqual(TEXT("新武器入槽"), B.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), 4);
		TestTrue(TEXT("装进攻马"), B.TryPlayEquipment(0, 7, Error));
		Check(3, 1);
		TestTrue(TEXT("弃防御马"), B.TestOnly_MoveCardDirect(2, Discard, Error));
		TestTrue(TEXT("转移进攻马"), B.TestOnly_MoveCardDirect(7, FHeroKillCardLocation::MakeHand(1), Error));
		TestTrue(TEXT("重新布置防御马"), B.TestOnly_MoveCardDirect(2, Def, Error));
		TestTrue(TEXT("移除武器"), B.TestOnly_MoveCardDirect(4, Discard, Error));
		Check(1, 2);
		TestFalse(TEXT("转移后即时恢复超距"), B.PreviewStrikeEligibility(Attack, Error));
		TestTrue(TEXT("恢复三格武器"), B.TestOnly_MoveCardDirect(4, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Error));
		Check(3, 2);
		uint64 Root = 0;
		if (!TestTrue(TEXT("重新出杀"), B.TryBeginStrike(Attack, Root, Error) && HKLoadoutParity::DeclineAll(B, Error))) return false;
		TestTrue(TEXT("非终局死亡清区"), !B.FindPlayer(1)->bAlive && B.GetOutcome() == EHKBattleOutcome::InProgress);
		TestTrue(TEXT("死亡后装备清空"), B.GetZones().GetAllEquipmentCards(1).IsEmpty() && B.GetZones().GetDiscardPile().Contains(2));
		TestTrue(TEXT("存活方武器仍在"), B.GetZones().GetAllEquipmentCards(0).Contains(4));
		TestEqual(TEXT("死亡席防御修正归零"), B.GetAura(1).Defensive, 0);
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Error));
	}
	FHKBattleFlowStartConfig Cfg = HeroKillS19AKernelTests::MakeConfig(19106ULL, 4, 2, 12);
	FHKCardEquipRuleInfo Horse; Horse.CardId = TEXT("CARD_PEACH"); Horse.Slot = EHeroKillEquipmentSlot::OffensiveHorse; Horse.OffensiveDistanceDelta = -1; Horse.bIsEquipment = true;
	Cfg.EquipRulesByCardId.Add(Horse.CardId, Horse);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("4席开局"), K.TryStart(Cfg, Err))) return false;
	const int32 Strike0 = K.GetZones().GetHandCards(0)[0];
	const int32 Horse0 = K.GetZones().GetHandCards(0)[1];
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { Strike0 }; In.TargetSeats = { 2 }; // 基础距离 2
	TestFalse(TEXT("无马时席 0 够不到席 2"), K.PreviewStrikeEligibility(In, Err));
	TestTrue(TEXT("装进攻马实时拉近距离至 1"), K.TestOnly_MoveCardDirect(Horse0, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::OffensiveHorse), Err));
	TestTrue(TEXT("装马后席 0 可杀席 2"), K.PreviewStrikeEligibility(In, Err));
	TestTrue(TEXT("卸马后实时恢复超距"), K.TestOnly_MoveCardDirect(Horse0, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestFalse(TEXT("卸马后再次拒绝"), K.PreviewStrikeEligibility(In, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19AJudgmentTest, "HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes", HeroKillS19AKernelTests::Flags)
bool FHeroKillS19AJudgmentTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS19AKernelTests::MakeConfig(19107ULL, 2, 1, 8);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const TArray<FHeroKillCardLocation> Sentinels = {
		FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor),
		FHeroKillCardLocation::MakeJudgment(1),
		FHeroKillCardLocation::MakeSettlement(19001),
		FHeroKillCardLocation::MakeRemoved()
	};
	for (int32 i = 0; i < Sentinels.Num(); ++i)
	{
		if (!TestTrue(TEXT("布置非弃堆哨兵"), K.TestOnly_MoveCardDirect(5 + i, Sentinels[i], Err))) return false;
	}
	FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red;
	uint64 Ev = 0ULL;
	const auto Before = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
	TestTrue(TEXT("第一次判定消耗牌顶"), K.TryBeginJudgment(JIn, Ev, Err));
	TestTrue(TEXT("原牌顶实体三"), K.GetPublishedFacts().ContainsByPredicate([](const auto& F)
	{
		return F.Moment == EHKAtomicMoment::J04 && F.Amount == 3;
	}));
	TestEqual(TEXT("非空不洗牌"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), Before);
	TestTrue(TEXT("第二次判定消耗牌顶"), K.TryBeginJudgment(JIn, Ev, Err));
	FHKFlowListenerSpec Recycle;
	Recycle.Registration.OwnerSeat = 0;
	Recycle.Registration.SkillId = TEXT("SK_RECYCLE");
	Recycle.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	Recycle.Registration.ListenMoment = EHKAtomicMoment::D07;
	Recycle.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	Recycle.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Recycle.Action = EHKFlowListenerAction::DrawCards;
	Recycle.bAskConfirm = true;
	Recycle.IntParam = 1;
	uint64 Id = 0;
	if (!TestTrue(TEXT("登记重洗监听"), K.TestOnly_AddListener(Recycle, Id, Err))) return false;
	TestTrue(TEXT("第三次触发回收重洗弃牌堆，不回收手牌"), K.TryBeginJudgment(JIn, Ev, Err));
	if (!TestTrue(TEXT("重洗后翻牌前挂起"), K.HasOpenRequest() && K.GetOpenRequest().PromptKey == Recycle.Registration.SkillId)) return false;
	TestEqual(TEXT("两张原弃牌已回收"), K.GetZones().GetDrawPile().Num(), 2);
	FHeroKillBattleRng Expected(Cfg.BattleSeed);
	uint32 Pick = 0;
	TestTrue(TEXT("独立种子抽取交换下标"), Expected.GetShuffleStream().TryNextUniform(2, Pick));
	TArray<int32> Order = {3, 4};
	Order.Swap(1, Pick);
	TestEqual(TEXT("固定种子回收次序"), K.GetZones().GetDrawPile(), Order);
	TestEqual(TEXT("尚未翻第三张"), K.CountFactsByMoment(EHKAtomicMoment::J04), 2);
	const auto Shuffled = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
	const auto Top = K.GetZones().GetDrawPile()[0];
	TestTrue(TEXT("放弃后恢复判定"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("恢复不再次洗牌"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), Shuffled);
	for (int32 Slots : {1, 2})
	{
		auto RetryCfg = HeroKillS19AKernelTests::MakeConfig(19171, 2, 1, 4, Slots);
		RetryCfg.Deck.Entries[3].Suit = EHeroKillCardSuit::Heart;
		auto AfterDraw = Recycle;
		AfterDraw.Registration.ListenMoment = EHKAtomicMoment::D05;
		AfterDraw.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		RetryCfg.Listeners.Add(AfterDraw);
		FHKBattleFlowKernel Live;
		if (!TestTrue(TEXT("重洗后补摸预算局"), Live.TryStart(RetryCfg, Err))) return false;
		for (int32 Card : {3, 4})
			if (!TestTrue(TEXT("准备双弃牌"), Live.TestOnly_MoveCardDirect(Card, FHeroKillCardLocation::MakeDiscardPile(), Err))) return false;
		auto Reward = JIn;
		Reward.DrawOnMatchCount = 1;
		const auto Initial = Live.GetZones().GetHandCards(0);
		TestEqual(TEXT("补摸窗口预算"), Live.TryBeginJudgment(Reward, Ev, Err), Slots == 2);
		TestEqual(TEXT("重洗已提交"), Live.CountFactsByMoment(EHKAtomicMoment::D07), 1);
		TestEqual(TEXT("判定已生效"), Live.CountFactsByMoment(EHKAtomicMoment::J04), 1);
		TestEqual(TEXT("判定实体已弃置"), Live.GetZones().GetDiscardPile().Num(), 1);
		if (Slots == 1)
		{
			TestEqual(TEXT("补摸前封口"), Live.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
			TestEqual(TEXT("无补摸"), Live.GetZones().GetHandCards(0), Initial);
			TestEqual(TEXT("洗回的剩余牌仍在堆中"), Live.GetZones().GetDrawPile().Num(), 1);
			TestFalse(TEXT("故障后不能再判"), Live.TryBeginJudgment(Reward, Ev, Err));
		}
		else
		{
			TestEqual(TEXT("补摸一张"), Live.GetZones().GetHandCards(0).Num(), Initial.Num() + 1);
			TestTrue(TEXT("放弃补摸后监听"), HKLoadoutParity::DeclineAll(Live, Err));
		}
		TestTrue(TEXT("补摸与故障均守恒"), Live.GetZones().VerifyConservation(Err));
	}
	TestTrue(TEXT("原重洗牌顶入弃堆"), K.GetZones().GetDiscardPile().Contains(Top));
	TestEqual(TEXT("仅第三次重洗"), K.CountFactsByMoment(EHKAtomicMoment::D07), 1);
	TestTrue(TEXT("重洗推进洗牌流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle) > Before);
	TestEqual(TEXT("手牌严格隔离未被动用"), K.GetZones().GetHandCards(0).Num(), 1);
	for (int32 i = 0; i < Sentinels.Num(); ++i)
	{
		TestEqual(TEXT("装备、判定、结算、移出区原位不动"), K.GetZones().FindEntityCard(5 + i)->Location, Sentinels[i]);
	}
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	for (bool bRecycle : {false, true})
	{
		auto Config = HeroKillS19AKernelTests::MakeConfig(19170 + bRecycle, 2, 1, 3);
		Config.Deck.bAllowDiscardRecycle = bRecycle;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("空堆局开局"), B.TryStart(Config, Err))) return false;
		const auto Hand = B.GetZones().GetHandCards(0);
		const auto Pile = B.GetZones().GetDrawPile();
		if (!TestTrue(TEXT("仅剩一张待判"), Pile.Num() == 1)) return false;
		if (!TestTrue(TEXT("移出牌顶"), B.TestOnly_MoveCardDirect(Pile[0], bRecycle
			? FHeroKillCardLocation::MakeRemoved() : FHeroKillCardLocation::MakeDiscardPile(), Err))) return false;
		const auto Rng = B.GetRng();
		TestTrue(TEXT("空堆正常结清"), B.TryBeginJudgment(JIn, Ev, Err));
		TestEqual(TEXT("双空或禁回收无牌"), B.GetLastJudgmentOutcome(), EHKJudgmentOutcome::NoCardB112);
		TestEqual(TEXT("不翻牌"), B.CountFactsByMoment(EHKAtomicMoment::J04), 0);
		TestEqual(TEXT("不重洗"), B.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle));
		TestEqual(TEXT("不动手牌"), B.GetZones().GetHandCards(0), Hand);
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Err));
	}
	// 延时重绑：手捧雷判定未命中时从席 1 判定区传递至席 0 判定区并重绑归属，下一回合在席 0 触发黑桃 5 命中扣 3 血
	{
		auto RebindCfg = HeroKillS19AKernelTests::MakeConfig(19175ULL, 2, 1, 8);
		RebindCfg.BaseDrawPerTurn = 0;
		RebindCfg.Deck.Entries[0].CardId = TEXT("CARD_THUNDER");
		RebindCfg.Deck.Entries[2].Suit = EHeroKillCardSuit::Heart;
		FHeroKillCardRank::TryCreatePhysical(7, RebindCfg.Deck.Entries[2].Rank);
		RebindCfg.Deck.Entries[3].Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(5, RebindCfg.Deck.Entries[3].Rank);
		FHKBattleFlowKernel T;
		if (!TestTrue(TEXT("延时重绑局开局"), T.TryStart(RebindCfg, Err))) return false;
		const int32 ThunderId = T.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("放置手捧雷到席 1 判定区"), T.TryPlaceDelayedTrick(0, 1, ThunderId, TEXT("CARD_THUNDER"), true, Err))) return false;
		TestTrue(TEXT("席 1 判定区持有手捧雷"), T.GetZones().GetJudgmentCards(1).Contains(ThunderId));
		// 推进至席 1 判定阶段：翻红桃 7 不命中 -> 传递并重绑到席 0 判定区
		if (!TestTrue(TEXT("结束席 0 回合并进入席 1 判定"), T.TryEndPlay(0, Err) && T.TryAdvancePhase(Err) && T.TryAdvancePhase(Err)
			&& T.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(T, Err))) return false;
		TestEqual(TEXT("手捧雷未命中后重绑移入席 0 判定区"), T.GetZones().FindEntityCard(ThunderId)->Location, FHeroKillCardLocation::MakeJudgment(0));
		TestFalse(TEXT("重绑传递不落入弃牌堆"), T.GetZones().GetDiscardPile().Contains(ThunderId));
		TestEqual(TEXT("席 1 未受雷击伤"), T.FindPlayer(1)->CurrentHp, 4);
		// 推进至席 0 判定阶段：翻黑桃 5 命中重绑归属席 0 造成 3 点雷击伤害
		if (!TestTrue(TEXT("推进至席 0 判定结算"), HKLoadoutParity::AdvanceToPlay(T, Err) && T.TryEndPlay(1, Err)
			&& T.TryAdvancePhase(Err) && T.TryAdvancePhase(Err) && T.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(T, Err))) return false;
		TestEqual(TEXT("重绑后在席 0 命中扣 3 血"), T.FindPlayer(0)->CurrentHp, 1);
		TestTrue(TEXT("雷击结清后手捧雷入弃牌堆"), T.GetZones().GetDiscardPile().Contains(ThunderId));
		TestTrue(TEXT("延时重绑后实体守恒"), T.GetZones().VerifyConservation(Err));
	}
	// 原例 58 补漏：1) 开局 bShuffle=false/true 双对照；2) 死人回复体力拒绝
	{
		FHKBattleFlowStartConfig BaseCfg = HeroKillS19AKernelTests::MakeConfig(19010ULL, 2, 2, 12, 256);
		BaseCfg.BattleSeed = 20261213ULL;
		BaseCfg.Deck.bAllowDiscardRecycle = false;
		BaseCfg.Deck.bShuffle = false;
		FHKBattleFlowKernel NoShuffle;
		if (!TestTrue(TEXT("bShuffle=false 开局"), NoShuffle.TryStart(BaseCfg, Err))) return false;
		TestEqual(TEXT("bShuffle=false 洗牌流零消耗"), NoShuffle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
		TestEqual(TEXT("bShuffle=false 席 0 首牌为实体 1"), NoShuffle.GetZones().GetHandCards(0)[0], 1);

		BaseCfg.Deck.bShuffle = true;
		FHKBattleFlowKernel ShufA, ShufB;
		if (!TestTrue(TEXT("bShuffle=true 局 A 开局"), ShufA.TryStart(BaseCfg, Err))) return false;
		if (!TestTrue(TEXT("bShuffle=true 局 B 开局"), ShufB.TryStart(BaseCfg, Err))) return false;
		const uint64 DrawA = ShufA.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		TestTrue(TEXT("bShuffle=true 推进洗牌流"), DrawA > 0ULL);
		TestEqual(TEXT("同种子双开洗牌流一致"), ShufB.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), DrawA);
		TestEqual(TEXT("同种子双开席 0 手牌一致"), ShufA.GetZones().GetHandCards(0), ShufB.GetZones().GetHandCards(0));
		TestEqual(TEXT("同种子双开席 1 手牌一致"), ShufA.GetZones().GetHandCards(1), ShufB.GetZones().GetHandCards(1));
		TestEqual(TEXT("同种子双开余牌堆一致"), ShufA.GetZones().GetDrawPile(), ShufB.GetZones().GetDrawPile());
		TestTrue(TEXT("洗牌后余牌堆异于未洗牌原序"), ShufA.GetZones().GetDrawPile() != NoShuffle.GetZones().GetDrawPile());

		// 死人回复必须拒绝且保持死亡/0 血
		if (!TestTrue(TEXT("置席 1 死亡 0 血"), NoShuffle.TestOnly_SetSeatAliveTransition(1, false, Err) && NoShuffle.TestOnly_SetSeatHp(1, 0, Err))) return false;
		int32 ActualRec = 0;
		TestFalse(TEXT("已死亡角色不得回复体力"), NoShuffle.TryRecoverHp(1, 1, TEXT("DeadRecoverReject"), ActualRec, Err));
		TestEqual(TEXT("死人回复实际量为 0"), ActualRec, 0);
		TestFalse(TEXT("死人回复拒绝后仍死亡"), NoShuffle.FindPlayer(1)->bAlive);
		TestEqual(TEXT("死人回复拒绝后仍 0 血"), NoShuffle.FindPlayer(1)->CurrentHp, 0);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
