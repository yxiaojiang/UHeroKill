// 版权与工程归属：HeroKill
// 职责：全量核销 HK-CORE-006 Step 28C-07（07.01～07.11 共 11 行）开局、轮次、六阶段、摸牌替代/修正、跨重洗、双空、跳阶段/跳整回合与 B132 归属者死亡契约。
// 依赖：AutomationTest、HKTurnPhaseKernel.h。
// 生命周期边界：纯内存无头测试，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "Kernel/HKTurnPhaseKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C07Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHeroKillDeckDefinition MakeDeck(int32 Count, bool bAllowRecycle = true)
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S28C07");
		Deck.Name = TEXT("S28C07 测试牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = bAllowRecycle;
		Deck.ExpectedTotalCount = Count;
		FHeroKillDeckEntry E;
		E.CardId = TEXT("CARD_TEST_07");
		E.Suit = EHeroKillCardSuit::Heart;
		FHeroKillCardRank::TryCreatePhysical(5, E.Rank);
		E.Count = Count;
		Deck.Entries.Add(E);
		return Deck;
	}

	FHKTurnKernelStartConfig MakeConfig(uint64 BattleId, int32 SeatCount, int32 FirstSeat = 0, int32 Opening = 2, int32 DeckCount = 30, bool bAllowRecycle = true)
	{
		FHKTurnKernelStartConfig Cfg;
		Cfg.BattleId = BattleId;
		Cfg.BattleSeed = BattleId;
		Cfg.FirstActiveSeat = FirstSeat;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.MaxRounds = 100;
		Cfg.Deck = MakeDeck(DeckCount, bAllowRecycle);
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == SeatCount - 1) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

// 07.01：坏配置与合法首局 -> 失败无首局通知，成功开局一次且先手正确
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_01Test, "HeroKill.S28C07.07_01.BadConfigNoEmitAndValidFirstSeat", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_01Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	FHKTurnKernelStartConfig Bad = HeroKillS28C07Tests::MakeConfig(701ULL, 2, 5); // 越界先手
	TestFalse(TEXT("坏配置拒绝开局"), K.TryStart(Bad, Err));
	TestFalse(TEXT("失败不暴露半局"), K.IsStarted());
	TestEqual(TEXT("失败无首局通知"), K.GetPublishedFacts().Num(), 0);

	FHKTurnKernelStartConfig Good = HeroKillS28C07Tests::MakeConfig(701ULL, 3, 2);
	TestTrue(TEXT("合法非零先手开局成功"), K.TryStart(Good, Err));
	TestEqual(TEXT("先手为座位 2"), K.GetActiveSeat(), 2);
	TestEqual(TEXT("G01 初始化恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::G01), 1);
	TestEqual(TEXT("G03 发牌恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::G03), 1);
	TestEqual(TEXT("G04 游戏开始恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::G04), 1);
	TestEqual(TEXT("起手发牌不发 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
	return true;
}

// 07.02：开局监听挂起 -> 首轮未提前启动，恢复不重发起手
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_02Test, "HeroKill.S28C07.07_02.OpeningListenSuspendNoPrematureRound", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_02Test::RunTest(const FString& Parameters)
{
	FHKTurnKernelStartConfig Cfg = HeroKillS28C07Tests::MakeConfig(702ULL, 2, 0, 2);
	FHKTurnHookBehavior StartHook;
	StartHook.Registration.OwnerSeat = 0; StartHook.Registration.SkillId = TEXT("OPENING_HOOK");
	StartHook.Registration.ListenMoment = EHKAtomicMoment::G04;
	StartHook.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly;
	StartHook.bAskConfirm = true;
	Cfg.HookBehaviors.Add(StartHook);

	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("带开局挂起开局成功"), K.TryStart(Cfg, Err));
	TestTrue(TEXT("处于开局挂起态"), K.IsWaitingForStartWindow() && K.HasOpenRequest());
	TestEqual(TEXT("首轮未提前启动 G05=0"), K.CountFactsByMoment(EHKAtomicMoment::G05), 0);
	TestEqual(TEXT("RoundNumber=0"), K.GetRoundNumber(), 0);
	const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();

	const FHKDecisionRequest Req = K.GetOpenRequest();
	TestTrue(TEXT("确认开局监听"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, 0ULL }, Err));
	TestFalse(TEXT("开局挂起解除"), K.IsWaitingForStartWindow());
	TestEqual(TEXT("恢复后启动第 1 轮 G05=1"), K.CountFactsByMoment(EHKAtomicMoment::G05), 1);
	TestEqual(TEXT("恢复绝不重发起手 G03=1"), K.CountFactsByMoment(EHKAtomicMoment::G03), 1);
	TestEqual(TEXT("席 0 手牌数保持不变"), K.GetZones().GetHandCards(0).Num(), Hand0Before);
	return true;
}

// 07.03：六阶段完整走一轮 -> 每实际阶段一进一出，轮末一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_03Test, "HeroKill.S28C07.07_03.SixPhasesFullRoundOnceEach", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_03Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	FHKTurnKernelStartConfig Cfg = HeroKillS28C07Tests::MakeConfig(703ULL, 2, 0, 1);
	Cfg.HandLimitOverride = 10;
	TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err));

	auto RunFullTurn = [&]()
	{
		TestTrue(TEXT("Start->Judgment"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("Judgment->Draw"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("Draw->Play"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("Play->Discard"), K.TryEndPlay(K.GetActiveSeat(), Err));
		TestTrue(TEXT("Discard->End"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("End->Next"), K.TryAdvancePhase(Err));
	};

	RunFullTurn(); // 席 0
	TestEqual(TEXT("席 0 完后未轮末"), K.CountFactsByMoment(EHKAtomicMoment::G06), 0);
	RunFullTurn(); // 席 1
	TestEqual(TEXT("2 人各完 1 回合轮末恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::G06), 1);
	// 2 个完整回合共 12 个实际阶段出入口（第 3 回合刚进 Start 多 1 个 T04）
	TestEqual(TEXT("12 个已结束阶段 T06=12"), K.CountFactsByMoment(EHKAtomicMoment::T06), 12);
	TestEqual(TEXT("12+1 个进入阶段 T04=13"), K.CountFactsByMoment(EHKAtomicMoment::T04), 13);
	return true;
}

// 07.04：普通摸与直接摸两分支 -> 正常基础二，无重复 D05
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_04Test, "HeroKill.S28C07.07_04.NormalDrawAndDirectDrawNoDupD05", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_04Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(HeroKillS28C07Tests::MakeConfig(704ULL, 2, 0, 1), Err));
	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();

	TestTrue(TEXT("进判定"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("进摸牌自动基础摸二"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("正常摸牌基础 2 张"), K.GetZones().GetHandCards(0).Num(), HandBefore + 2);
	TestEqual(TEXT("正常摸牌恰发 1 次 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 1);

	TestTrue(TEXT("离摸牌进出牌不重复摸"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("离摸牌 D05 仍为 1"), K.CountFactsByMoment(EHKAtomicMoment::D05), 1);

	FHKDrawWriteInput DirectIn;
	DirectIn.ActorSeat = 0; DirectIn.BeneficiarySeat = 0; DirectIn.RequestedCount = 1;
	DirectIn.Reason = EHKCardMoveReason::ExtraDraw; DirectIn.ReasonTag = TEXT("DirectDraw");
	FHKCardMoveWriteResult Res;
	TestTrue(TEXT("直接摸 1 张"), K.TryCommitDraw(DirectIn, Res, Err));
	TestEqual(TEXT("直接摸再发 1 次共 2 次 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 2);
	return true;
}

// 07.05：双替摸互斥且判定被取消 -> 首个成立后次项不问不扣额度，无正常摸，不开加减或补摸
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_05Test, "HeroKill.S28C07.07_05.DrawReplaceMutexCancelledNoFallback", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_05Test::RunTest(const FString& Parameters)
{
	FHKTurnKernelStartConfig Cfg = HeroKillS28C07Tests::MakeConfig(705ULL, 2, 0, 1);
	FHKTurnHookBehavior ReplaceA;
	ReplaceA.Registration.OwnerSeat = 0; ReplaceA.Registration.SkillId = TEXT("DOUSHEN_REPLACE_A");
	ReplaceA.Registration.ListenMoment = EHKAtomicMoment::D01; ReplaceA.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	ReplaceA.Registration.Priority = 10; ReplaceA.Registration.LimitPerTurn = 1;
	ReplaceA.ActionKind = EHKTurnHookActionKind::ReplaceNormalDraw;
	ReplaceA.bAskConfirm = true; ReplaceA.bCancelJudgeAfterReplace = true;

	FHKTurnHookBehavior ReplaceB;
	ReplaceB.Registration.OwnerSeat = 0; ReplaceB.Registration.SkillId = TEXT("QIYI_REPLACE_B");
	ReplaceB.Registration.ListenMoment = EHKAtomicMoment::D01; ReplaceB.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	ReplaceB.Registration.Priority = 5; ReplaceB.Registration.LimitPerTurn = 1;
	ReplaceB.ActionKind = EHKTurnHookActionKind::ReplaceNormalDraw;
	ReplaceB.bAskConfirm = true;
	Cfg.HookBehaviors = { ReplaceA, ReplaceB };

	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err));
	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("进判定"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("进摸牌挂起首个 D01"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("D01 挂起确认"), K.HasOpenRequest());

	const FHKDecisionRequest Req = K.GetOpenRequest();
	TestTrue(TEXT("确认首个替代摸牌（后续判定取消）"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, 0ULL }, Err));
	TestFalse(TEXT("双替摸互斥：次项绝不再弹出确认"), K.HasOpenRequest());
	TestFalse(TEXT("双替摸互斥：次项未写 Exec 日志"), K.GetExecutionLog().Contains(TEXT("Exec:QIYI_REPLACE_B:Seat0")));
	TestEqual(TEXT("次项额度未扣减"), K.GetRegistry().GetAllInstances()[1].UsedThisTurn, 0);
	TestEqual(TEXT("D02 替代成立恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::D02), 1);
	TestEqual(TEXT("不开正常摸数修正 D03=0"), K.CountFactsByMoment(EHKAtomicMoment::D03), 0);
	TestEqual(TEXT("无正常摸也不补摸 D05=0"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
	TestEqual(TEXT("手牌保持不变"), K.GetZones().GetHandCards(0).Num(), HandBefore);
	return true;
}

// 07.06：正常加一减一和额外摸二 -> 正常二，额外独立二，实际获得四
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_06Test, "HeroKill.S28C07.07_06.NormalDrawDeltaAndIndependentExtraDraw", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_06Test::RunTest(const FString& Parameters)
{
	FHKTurnKernelStartConfig Cfg = HeroKillS28C07Tests::MakeConfig(706ULL, 2, 0, 1);
	FHKTurnHookBehavior PlusOne;
	PlusOne.Registration.OwnerSeat = 0; PlusOne.Registration.SkillId = TEXT("DRAW_PLUS_1");
	PlusOne.Registration.ListenMoment = EHKAtomicMoment::D03; PlusOne.Registration.bMandatory = true;
	PlusOne.ActionKind = EHKTurnHookActionKind::ModifyNormalDrawDelta; PlusOne.IntParam = +1;

	FHKTurnHookBehavior MinusOne;
	MinusOne.Registration.OwnerSeat = 0; MinusOne.Registration.SkillId = TEXT("DRAW_MINUS_1");
	MinusOne.Registration.ListenMoment = EHKAtomicMoment::D03; MinusOne.Registration.bMandatory = true;
	MinusOne.ActionKind = EHKTurnHookActionKind::ModifyNormalDrawDelta; MinusOne.IntParam = -1;
	Cfg.HookBehaviors = { PlusOne, MinusOne };

	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err));
	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("进判定"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("进摸牌：基础 2+1-1=2"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("正常摸 2 张"), K.GetZones().GetHandCards(0).Num(), HandBefore + 2);

	FHKDrawWriteInput ExtraIn; ExtraIn.ActorSeat = 0; ExtraIn.BeneficiarySeat = 0; ExtraIn.RequestedCount = 2; ExtraIn.Reason = EHKCardMoveReason::ExtraDraw;
	FHKCardMoveWriteResult Res;
	TestTrue(TEXT("额外独立摸 2 张"), K.TryCommitDraw(ExtraIn, Res, Err));
	TestEqual(TEXT("合计实际获得 4 张"), K.GetZones().GetHandCards(0).Num(), HandBefore + 4);
	TestEqual(TEXT("M11 实际获得 4 张"), K.CountFactsByMoment(EHKAtomicMoment::M11), 4);
	TestEqual(TEXT("D05 恰 2 笔独立批"), K.CountFactsByMoment(EHKAtomicMoment::D05), 2);
	return true;
}

// 07.07：跨重洗及双空 -> 同一业务批，实得才记获得，缺口无债
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_07Test, "HeroKill.S28C07.07_07.CrossRecycleSingleBatchAndDualEmptyNoDebt", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_07Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	// 总计 5 张牌：开局 0 张，先把 3 张移去弃牌堆，摸牌堆剩 2 张；请求摸 4 张 -> 跨重洗实得 4 张，同一业务批
	TestTrue(TEXT("开局成功"), K.TryStart(HeroKillS28C07Tests::MakeConfig(707ULL, 2, 0, 0, 5, true), Err));
	const TArray<int32> DrawIds = K.GetZones().GetDrawPile();
	FHeroKillCardMoveBatchRequest ToDisc;
	for (int32 i = 2; i < 5; ++i)
	{
		FHeroKillCardMoveItem Item; Item.EntityCardId = DrawIds[i]; Item.FromLocation = FHeroKillCardLocation::MakeDrawPile(); Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		ToDisc.Items.Add(Item);
	}
	TestTrue(TEXT("布置 2 摸堆 + 3 弃堆"), K.TestOnly_MoveCardsDirect(ToDisc, Err));

	FHKDrawWriteInput Draw4; Draw4.ActorSeat = 0; Draw4.BeneficiarySeat = 0; Draw4.RequestedCount = 4; Draw4.Reason = EHKCardMoveReason::ExtraDraw;
	FHKCardMoveWriteResult Res4;
	TestTrue(TEXT("跨重洗摸 4"), K.TryCommitDraw(Draw4, Res4, Err));
	TestTrue(TEXT("触发重洗"), Res4.bRecycled);
	TestEqual(TEXT("实得 4 张"), Res4.DrawnEntityIds.Num(), 4);
	TestEqual(TEXT("跨重洗仍只发 1 次 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 1);
	TestEqual(TEXT("记 1 次 D06 与 1 次 D07"), K.CountFactsByMoment(EHKAtomicMoment::D06) + K.CountFactsByMoment(EHKAtomicMoment::D07), 2);

	// 此时摸堆剩 1、弃堆 0，请求摸 3 -> 实得 1，恰好抽空发 1 次 D06，双空缺口 2 记 D08 不挂账
	const int32 D06BeforeExact = K.CountFactsByMoment(EHKAtomicMoment::D06);
	FHKDrawWriteInput Draw3; Draw3.ActorSeat = 0; Draw3.BeneficiarySeat = 0; Draw3.RequestedCount = 3; Draw3.Reason = EHKCardMoveReason::ExtraDraw;
	FHKCardMoveWriteResult Res3;
	TestTrue(TEXT("缺牌摸 3 实得 1"), K.TryCommitDraw(Draw3, Res3, Err));
	TestEqual(TEXT("实得 1 张"), Res3.DrawnEntityIds.Num(), 1);
	TestEqual(TEXT("非空转空 D06 增 1"), K.CountFactsByMoment(EHKAtomicMoment::D06), D06BeforeExact + 1);
	TestEqual(TEXT("记 1 次 D08 牌不足"), K.CountFactsByMoment(EHKAtomicMoment::D08), 1);
	TestEqual(TEXT("总计实得 5 张 M11=5"), K.CountFactsByMoment(EHKAtomicMoment::M11), 5);

	// 另验：恰好抽空（剩 2 摸 2）必报 D06，随后空堆再摸不重复报 D06；非法摸牌零 D04 污染
	FHKTurnPhaseKernel KExact;
	TestTrue(TEXT("恰好抽空局开局"), KExact.TryStart(HeroKillS28C07Tests::MakeConfig(7072ULL, 2, 0, 0, 2, false), Err));
	FHKDrawWriteInput BadDraw; BadDraw.ActorSeat = 0; BadDraw.RequestedCount = 0;
	FHKCardMoveWriteResult BadRes;
	TestFalse(TEXT("0 张非法摸牌拒绝"), KExact.TryCommitDraw(BadDraw, BadRes, Err));
	TestEqual(TEXT("非法摸牌零 D04 污染"), KExact.CountFactsByMoment(EHKAtomicMoment::D04), 0);

	FHKDrawWriteInput Exact2; Exact2.ActorSeat = 0; Exact2.BeneficiarySeat = 0; Exact2.RequestedCount = 2; Exact2.Reason = EHKCardMoveReason::ExtraDraw;
	FHKCardMoveWriteResult ExactRes;
	TestTrue(TEXT("剩 2 摸 2 恰好抽空"), KExact.TryCommitDraw(Exact2, ExactRes, Err));
	TestEqual(TEXT("恰好抽空发 1 次 D06"), KExact.CountFactsByMoment(EHKAtomicMoment::D06), 1);
	TestTrue(TEXT("已空堆再摸 1"), KExact.TryCommitDraw(Exact2, ExactRes, Err));
	TestEqual(TEXT("持续空堆不重复发 D06"), KExact.CountFactsByMoment(EHKAtomicMoment::D06), 1);
	return true;
}

// 07.08：直分、五谷亮牌及普通进手 -> 前两种无中转持有，普通进手一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_08Test, "HeroKill.S28C07.07_08.DirectAssignHarvestPoolAndNormalHand", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_08Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(HeroKillS28C07Tests::MakeConfig(708ULL, 2, 0, 0, 12), Err));

	// 1. 舍身直分：席 0 发动直分给席 1，席 0 全程无中转持有
	FHKDrawWriteInput DirectAssign;
	DirectAssign.ActorSeat = 0; DirectAssign.BeneficiarySeat = 1; DirectAssign.RequestedCount = 2;
	DirectAssign.Reason = EHKCardMoveReason::DirectAssignDraw; DirectAssign.DestinationKind = EHKDrawDestinationKind::DirectAssignHand;
	FHKCardMoveWriteResult R1;
	TestTrue(TEXT("直分 2 张给席 1"), K.TryCommitDraw(DirectAssign, R1, Err));
	TestEqual(TEXT("席 0 无中转持有手牌为 0"), K.GetZones().GetHandCards(0).Num(), 0);
	TestEqual(TEXT("席 1 实得 2 张"), K.GetZones().GetHandCards(1).Num(), 2);

	// 2. 五谷亮牌进公开结算池：任何席手牌均不增，M11 不增
	const int32 M11BeforeHarvest = K.CountFactsByMoment(EHKAtomicMoment::M11);
	FHKDrawWriteInput Harvest;
	Harvest.ActorSeat = 0; Harvest.BeneficiarySeat = 0; Harvest.RequestedCount = 2;
	Harvest.Reason = EHKCardMoveReason::HarvestReveal; Harvest.DestinationKind = EHKDrawDestinationKind::SettlementPublicPool;
	Harvest.SettlementEventId = 888ULL;
	FHKCardMoveWriteResult R2;
	TestTrue(TEXT("五谷亮牌 2 张"), K.TryCommitDraw(Harvest, R2, Err));
	TestEqual(TEXT("亮牌在结算区"), K.GetZones().GetSettlementCardsByEvent(888ULL).Num(), 2);
	TestEqual(TEXT("五谷亮牌不算获得 M11 不增"), K.CountFactsByMoment(EHKAtomicMoment::M11), M11BeforeHarvest);

	// 3. 普通进手 1 次
	FHKDrawWriteInput Normal;
	Normal.ActorSeat = 0; Normal.BeneficiarySeat = 0; Normal.RequestedCount = 1;
	Normal.Reason = EHKCardMoveReason::ExtraDraw; Normal.DestinationKind = EHKDrawDestinationKind::OwnerHand;
	FHKCardMoveWriteResult R3;
	TestTrue(TEXT("普通进手 1 张"), K.TryCommitDraw(Normal, R3, Err));
	TestEqual(TEXT("席 0 普通进手 1 张"), K.GetZones().GetHandCards(0).Num(), 1);
	TestEqual(TEXT("普通进手 M11+1"), K.CountFactsByMoment(EHKAtomicMoment::M11), M11BeforeHarvest + 1);
	return true;
}

// 07.09：弃牌阶段弃空再结束摸三 -> T14 一次，无强运，不再要求弃牌
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_09Test, "HeroKill.S28C07.07_09.DiscardPhaseEmptyThenEndDrawThree", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_09Test::RunTest(const FString& Parameters)
{
	FHKTurnKernelStartConfig Cfg = HeroKillS28C07Tests::MakeConfig(709ULL, 2, 0, 2);
	Cfg.HandLimitOverride = 0; // 强制弃牌阶段弃空全部手牌
	FHKTurnHookBehavior Lucky;
	Lucky.Registration.OwnerSeat = 0; Lucky.Registration.SkillId = TEXT("LUCKY_EXCLUDED");
	Lucky.Registration.ListenMoment = EHKAtomicMoment::M07; Lucky.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
	Lucky.Registration.bMandatory = true; Lucky.ActionKind = EHKTurnHookActionKind::LuckyEmptyHandDrawTwo;
	Lucky.bFilterOutExcludedEmptyHand = true;

	// 真实结束阶段 T04（RequiredPhase = End）触发结束摸 3，绝不借弃牌阶段 T14
	FHKTurnHookBehavior EndDraw3;
	EndDraw3.Registration.OwnerSeat = 0; EndDraw3.Registration.SkillId = TEXT("END_DRAW_3");
	EndDraw3.Registration.ListenMoment = EHKAtomicMoment::T04; EndDraw3.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	EndDraw3.Registration.bMandatory = true; EndDraw3.ActionKind = EHKTurnHookActionKind::EndPhaseBonusDraw;
	EndDraw3.IntParam = 3; EndDraw3.Registration.LimitPerTurn = 1;
	EndDraw3.RequiredPhase = EHeroKillTurnPhase::End;
	Cfg.HookBehaviors = { Lucky, EndDraw3 };

	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err));
	TestTrue(TEXT("进判定"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("进摸牌"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("进出牌"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("进弃牌"), K.TryEndPlay(0, Err));

	const TArray<int32> AllHand = K.GetZones().GetHandCards(0);
	TestTrue(TEXT("弃牌阶段弃空全部手牌"), K.TryDiscardForTurn(0, AllHand, Err));
	TestEqual(TEXT("T14 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::T14), 1);
	TestFalse(TEXT("强运零次"), K.GetExecutionLog().Contains(TEXT("Exec:LUCKY_EXCLUDED:Seat0")));
	TestEqual(TEXT("进入 End 阶段且摸 3 张"), K.GetPhase(), EHeroKillTurnPhase::End);
	TestEqual(TEXT("手牌为 3 张"), K.GetZones().GetHandCards(0).Num(), 3);
	TestTrue(TEXT("结束阶段直接过，绝不倒回要求弃牌"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("席 0 保留 3 张手牌"), K.GetZones().GetHandCards(0).Num(), 3);
	return true;
}

// 07.10：跳出牌与跳整回合 -> 跳过无伪首尾，延时顺延，到点效果消失一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_10Test, "HeroKill.S28C07.07_10.SkipPhaseAndSkipFullTurnSemantics", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_10Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	FHKTurnKernelStartConfig Cfg = HeroKillS28C07Tests::MakeConfig(710ULL, 2, 0, 1);
	Cfg.HandLimitOverride = 10;
	TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err));

	// 1. 计划跳过席 0 出牌阶段 -> T07 恰 1 次，直接从摸牌进弃牌，无出牌阶段伪 T04/T06
	TestTrue(TEXT("计划跳出牌阶段"), K.ScheduleSkipPhase(0, EHeroKillTurnPhase::Play, TEXT("Jail"), Err));
	TestTrue(TEXT("进判定"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("进摸牌"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("离开摸牌跳过出牌直达弃牌"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("当前已是弃牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Discard);
	TestEqual(TEXT("T07 阶段跳过恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::T07), 1);

	// 2. 给席 1 挂到期状态 + 真实判定区延时牌，并计划跳过席 1 整回合
	const int32 DelayCardId = K.GetZones().GetDrawPile()[0];
	FHeroKillCardMoveBatchRequest PutDelay;
	FHeroKillCardMoveItem PD; PD.EntityCardId = DelayCardId; PD.FromLocation = FHeroKillCardLocation::MakeDrawPile(); PD.ToLocation = FHeroKillCardLocation::MakeJudgment(1);
	PutDelay.Items.Add(PD);
	TestTrue(TEXT("置入席 1 判定区延时牌"), K.TestOnly_MoveCardsDirect(PutDelay, Err));
	TestTrue(TEXT("登记席 1 延时绑定"), K.TryAddDelayedBinding(DelayCardId, 1, TEXT("CARD_DELAY_JAIL"), Err));

	FHKTurnScopedStatus ExpireSt; ExpireSt.StatusId = TEXT("EXPIRE_ON_S1"); ExpireSt.OwnerSeat = 1; ExpireSt.AnchorSeat = 1; ExpireSt.bExpireOnAnchorTurnArrive = true;
	TestTrue(TEXT("挂载到期状态"), K.TryAddStatus(ExpireSt, Err));
	TestTrue(TEXT("计划跳席 1 整回合"), K.ScheduleSkipFullTurn(1, TEXT("SkipFull"), Err));

	const int32 S05Before = K.CountFactsByMoment(EHKAtomicMoment::S05);
	TestTrue(TEXT("进结束"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("结束席 0 回合 -> 席 1 整回合跳过回到席 0"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("T10 整回合跳过恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::T10), 1);
	TestEqual(TEXT("到期状态在席 1 到点消失恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::S05) - S05Before, 1);
	TestTrue(TEXT("跳整回合延时牌仍原位留置在席 1 判定区"), K.GetZones().GetJudgmentCards(1).Contains(DelayCardId));
	TestTrue(TEXT("跳整回合延时绑定保持顺延有效"), K.GetDelayedBindings().Contains(DelayCardId));
	TestEqual(TEXT("跳整回合后已轮转回席 0"), K.GetActiveSeat(), 0);
	return true;
}

// 07.11：归属者非终局死 -> 原座起算收尾，无正常结束奖励，不提前换席
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C07_11Test, "HeroKill.S28C07.07_11.TurnOwnerNonTerminalDeathB132", HeroKillS28C07Tests::Flags)
bool FHeroKillS28C07_11Test::RunTest(const FString& Parameters)
{
	// 3 人局：席 0(Ally, Human)、席 1(Ally, AI)、席 2(Enemy, AI)，先手席 1，席 1 非终局阵亡
	FHKTurnKernelStartConfig Cfg = HeroKillS28C07Tests::MakeConfig(711ULL, 3, 1, 1);
	FHKTurnHookBehavior T11Hook;
	T11Hook.Registration.OwnerSeat = 0; T11Hook.Registration.SkillId = TEXT("B132_WINDOW");
	T11Hook.Registration.ListenMoment = EHKAtomicMoment::T11;
	T11Hook.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly;
	T11Hook.bAskConfirm = true;
	Cfg.HookBehaviors.Add(T11Hook);

	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("3 人局开局"), K.TryStart(Cfg, Err));
	FHKTurnScopedStatus TurnSt; TurnSt.StatusId = TEXT("S1_TURN_STATUS"); TurnSt.OwnerSeat = 1; TurnSt.bClearAtTurnEnd = true;
	TestTrue(TEXT("席 1 挂本回合状态"), K.TryAddStatus(TurnSt, Err));

	// 让席 1 先进入出牌阶段并设置悬空意图，再非终局阵亡 -> 悬空意图清理、重复死亡拒绝、T11 原座收尾
	TestTrue(TEXT("席 1 推进至出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
	TestTrue(TEXT("席 1 设置出牌意图"), K.TrySetPlayIntent(1, { K.GetZones().GetHandCards(1)[0] }, { 2 }, TEXT("CARD_TEST_07"), Err));
	TestTrue(TEXT("席 1 非终局死亡触发 B132"), K.TryMarkSeatDead(1, Err));
	TestFalse(TEXT("已死亡座位禁止重复结算死亡"), K.TryMarkSeatDead(1, Err));
	TestEqual(TEXT("发 T11 回合中断"), K.CountFactsByMoment(EHKAtomicMoment::T11), 1);
	TestEqual(TEXT("T11 挂起期间不提前换席，仍为原座 1"), K.GetActiveSeat(), 1);
	TestEqual(TEXT("不发正常回合结束 T08/T09"), K.CountFactsByMoment(EHKAtomicMoment::T08) + K.CountFactsByMoment(EHKAtomicMoment::T09), 0);

	const FHKDecisionRequest Req = K.GetOpenRequest();
	TestTrue(TEXT("结清 T11 收尾窗口"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, 0ULL }, Err));
	TestEqual(TEXT("结清后清理席 1 本回合状态"), K.GetActiveStatuses().Num(), 0);
	TestEqual(TEXT("结清后才轮转到下一存活席 2"), K.GetActiveSeat(), 2);
	TestEqual(TEXT("仍无正常 T08/T09"), K.CountFactsByMoment(EHKAtomicMoment::T08) + K.CountFactsByMoment(EHKAtomicMoment::T09), 0);
	return true;
}

#endif
