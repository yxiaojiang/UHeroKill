// 版权与工程归属：HeroKill
// 职责：Step 11 请求护栏、单次父恢复、意图取消重提交、终局优先级与事件预算门禁测试（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "StaticData/HeroKillGameDataStore.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS11KernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 MaxBudget = 256)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.MaxRootBudget = MaxBudget;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S11_NEW");
		Cfg.Deck.Name = TEXT("S11 新内核事件测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 16; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i % 2 == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_DODGE");
			E.Suit = EHeroKillCardSuit::Spade;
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
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS11RequestGuardTest, "HeroKill.S11.Event.RequestGuardAndSingleParentRestore", HeroKillS11KernelTests::Flags)
bool FHeroKillS11RequestGuardTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS11KernelTests::MakeConfig(1101ULL), Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	if (!TestTrue(TEXT("出杀挂起防御请求"), K.TryBeginStrike(In, Ev, Err))) return false;
	const uint64 Seq = K.GetOpenRequest().RequestSeq;
	const auto Before = K.GetZones().GetLastMoveSeq();
	const auto Progress = K.TestOnly_GetTopProgress();
	const auto Root = K.GetBudget().ActiveRootEventId;
	const auto Used = K.GetBudget().UsedCount;
	const auto Facts = K.GetPublishedFacts().Num();
	TestEqual(TEXT("防御挂在攻击根"), K.GetOpenRequestOwnerEventId(), Ev);
	TestEqual(TEXT("根无父帧"), K.GetTopFrameParentEventId(), 0ULL);

	// 错局号、错序号、错席位全部零副作用拒绝并保留原请求
	FHKFlowDecisionSubmission BadBattle = HKLoadoutParity::Reply(K, false); BadBattle.BattleId = 9999ULL;
	TestFalse(TEXT("错局号拒绝"), K.SubmitDecision(BadBattle, Err));
	FHKFlowDecisionSubmission BadSeq = HKLoadoutParity::Reply(K, false); BadSeq.RequestSeq = Seq + 10ULL;
	TestFalse(TEXT("错序号拒绝"), K.SubmitDecision(BadSeq, Err));
	FHKFlowDecisionSubmission BadSeat = HKLoadoutParity::Reply(K, false); BadSeat.ResponderSeat = 0;
	TestFalse(TEXT("错应答席拒绝"), K.SubmitDecision(BadSeat, Err));
	TestEqual(TEXT("原请求号不变"), K.GetOpenRequest().RequestSeq, Seq);
	TestEqual(TEXT("原父帧进度"), K.TestOnly_GetTopProgress(), Progress);
	TestEqual(TEXT("原根"), K.GetBudget().ActiveRootEventId, Root);
	TestEqual(TEXT("预算保持"), K.GetBudget().UsedCount, Used);
	TestEqual(TEXT("牌区保持"), K.GetZones().GetLastMoveSeq(), Before);
	TestEqual(TEXT("事实保持"), K.GetPublishedFacts().Num(), Facts);

	// 合法放弃一次恢复父流程并结清，重复提交旧请求必须拒绝
	FHKFlowDecisionSubmission Good = HKLoadoutParity::Reply(K, false);
	TestTrue(TEXT("合法响应结清父流程"), K.SubmitDecision(Good, Err));
	TestEqual(TEXT("仅扣 1 血，单次父恢复"), K.FindPlayer(1)->CurrentHp, 3);
	TestFalse(TEXT("重复提交旧序号拒绝"), K.SubmitDecision(Good, Err));
	TestEqual(TEXT("重复提交不二次扣血"), K.FindPlayer(1)->CurrentHp, 3);
	TestEqual(TEXT("仅一笔伤害"), K.CountFactsByMoment(EHKAtomicMoment::H01), 1);
	TestEqual(TEXT("父攻击仅完成一次"), K.CountFactsByMoment(EHKAtomicMoment::A17), 1);
	TestEqual(TEXT("子帧结清后父项只处理一次"), K.CountFactsByMoment(EHKAtomicMoment::A15), 1);
	const auto* Damage = K.GetPublishedFacts().FindByPredicate([](const auto& F){return F.Moment == EHKAtomicMoment::H01;});
	if (!TestNotNull(TEXT("实际伤害子事件"), Damage)) return false;
	TestEqual(TEXT("伤害父号"), Damage->ParentEventId, Ev);
	TestTrue(TEXT("伤害子号独立"), Damage->EventId != Ev);
	TestEqual(TEXT("栈清空"), K.GetFrameStackDepth(), 0);
	TestFalse(TEXT("无子结果残留"), K.TestOnly_HasPendingChildResult());
	TestFalse(TEXT("无遗留请求"), K.HasOpenRequest());
	TestTrue(TEXT("底牌归还弃堆"), K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().GetDiscardPile().Contains(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS11IntentCancelTest, "HeroKill.S11.Intent.CancelThenCommit", HeroKillS11KernelTests::Flags)
bool FHeroKillS11IntentCancelTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	FHeroKillGameDataStore Store;
	const auto Loaded = Store.ReloadDefaultDemoBatch();
	if (!TestTrue(TEXT("加载演示规则"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) return false;
	TestEqual(TEXT("最大轮数"), Loaded.Snapshot->MaxRounds, 200);
	TestEqual(TEXT("事件预算"), Loaded.Snapshot->EventStackBudget, 256);
	auto Config = HeroKillS11KernelTests::MakeConfig(1102, Loaded.Snapshot->EventStackBudget);
	Config.MaxRounds = Loaded.Snapshot->MaxRounds;
	if (!TestTrue(TEXT("开局"), K.TryStart(Config, Err))) return false;
	// 预检只读不消耗任何额度与手牌，随后正式提交成功
	FHKStrikeActionInput BadIn; BadIn.AttackerSeat = 0; BadIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; BadIn.TargetSeats = { 0 }; // 杀自己非法
	TestFalse(TEXT("非法意图预检拒绝"), K.PreviewStrikeEligibility(BadIn, Err));
	uint64 Ev0 = 0ULL;
	TestFalse(TEXT("非法意图提交拒绝"), K.TryBeginStrike(BadIn, Ev0, Err));
	TestEqual(TEXT("失败不耗出杀额度"), K.GetStrikesUsedThisTurn(), 0);

	FHKStrikeActionInput GoodIn; GoodIn.AttackerSeat = 0; GoodIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; GoodIn.TargetSeats = { 1 };
	TestTrue(TEXT("合法意图预检通过"), K.PreviewStrikeEligibility(GoodIn, Err));
	TestEqual(TEXT("只读预检不扣额度"), K.GetStrikesUsedThisTurn(), 0);
	uint64 Ev1 = 0ULL;
	const auto Before = K.GetZones().GetLastMoveSeq();
	const auto Hand = K.GetZones().GetHandCards(0);
	const auto Ids = K.TestOnly_GetNextIds();
	const auto Rng = K.GetRng();
	TestTrue(TEXT("设意图"), K.TrySetStrikeIntent(GoodIn, Err));
	TestFalse(TEXT("错席不能取消"), K.TryCancelStrikeIntent(1, Err));
	TestTrue(TEXT("取消意图"), K.TryCancelStrikeIntent(0, Err));
	TestFalse(TEXT("取消后不能提交"), K.TryCommitStrikeIntent(0, Ev1, Err));
	TestEqual(TEXT("未移牌"), K.GetZones().GetLastMoveSeq(), Before);
	TestEqual(TEXT("保留手牌"), K.GetZones().GetHandCards(0), Hand);
	TestEqual(TEXT("未分配事件号"), K.TestOnly_GetNextIds(), Ids);
	TestEqual(TEXT("未扣次数"), K.GetStrikesUsedThisTurn(), 0);
	TestEqual(TEXT("取消后清栈"), K.GetFrameStackDepth(), 0);
	TestFalse(TEXT("取消后无请求"), K.HasOpenRequest());
	TestTrue(TEXT("取消后结算区为空"), K.GetZones().GetSettlementPile().IsEmpty());
	for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		TestEqual(TEXT("未抽样"), K.GetRng().GetStreamConsumedDraws(Stream), Rng.GetStreamConsumedDraws(Stream));
	TestTrue(TEXT("重设并正式提交"), K.TrySetStrikeIntent(GoodIn, Err) && K.TryCommitStrikeIntent(0, Ev1, Err));
	TestEqual(TEXT("正式提交扣 1 次额度"), K.GetStrikesUsedThisTurn(), 1);
	TestEqual(TEXT("开局占用一号，首个攻击根号"), Ev1, 2ULL);
	TestEqual(TEXT("根预算归属"), K.GetBudget().ActiveRootEventId, Ev1);
	TestEqual(TEXT("手牌少一"), K.GetZones().GetHandCards(0).Num(), Hand.Num() - 1);
	TestEqual(TEXT("结算区归根"), K.GetZones().GetSettlementCardsByEvent(Ev1), GoodIn.BackingCardIds);
	const auto* Root = K.GetPublishedFacts().FindByPredicate([Ev1](const auto& F){return F.EventId == Ev1;});
	if (!TestNotNull(TEXT("根事实"), Root)) return false;
	TestEqual(TEXT("根父号为零"), Root->ParentEventId, 0ULL);
	TestTrue(TEXT("结清出杀"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("根结清后清栈"), K.GetFrameStackDepth(), 0);
	TestEqual(TEXT("结算牌入弃堆"), K.GetZones().GetDiscardPile(), GoodIn.BackingCardIds);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS11OutcomePriorityTest, "HeroKill.S11.Outcome.PriorityAndBudget", HeroKillS11KernelTests::Flags)
bool FHeroKillS11OutcomePriorityTest::RunTest(const FString& Parameters)
{
	for (int32 Cards : {2, 8})
	{
		auto Cfg = HeroKillS11KernelTests::MakeConfig(11030 + Cards);
		Cfg.MaxRounds = Cfg.OpeningCardsPerSeat = Cfg.BaseDrawPerTurn = 1;
		Cfg.bStartInPlayPhase = false;
		Cfg.Deck.Entries.SetNum(Cards);
		Cfg.Deck.ExpectedTotalCount = Cards;
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("满轮竞争局开局"), B.TryStart(Cfg, Error))) return false;
		for (int32 Seat : {0, 1})
		{
			if (!TestTrue(TEXT("完成回合"), B.TryAdvancePhase(Error) && B.TryAdvancePhase(Error)
				&& B.TryAdvancePhase(Error) && B.TryEndPlay(Seat, Error) && B.TryAdvancePhase(Error) && B.TryAdvancePhase(Error))) return false;
		}
		TestEqual(TEXT("双空优先于满轮"), B.GetOutcome(), Cards == 2 ? EHKBattleOutcome::DrawExhausted : EHKBattleOutcome::DrawRoundLimit);
		TestEqual(TEXT("仅一次胜负判定"), B.CountFactsByMoment(EHKAtomicMoment::G07), 1);
		TestFalse(TEXT("终局拒绝推进"), B.TryAdvancePhase(Error));
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Error));
	}
	{
		auto Cfg = HeroKillS11KernelTests::MakeConfig(11039);
		Cfg.MaxRounds = Cfg.OpeningCardsPerSeat = 1;
		Cfg.Deck.Entries.SetNum(2);
		Cfg.Deck.ExpectedTotalCount = 2;
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("双空同死局开局"), B.TryStart(Cfg, Error))) return false;
		TestTrue(TEXT("同死布场"), B.TestOnly_SetSeatAliveTransition(1, false, Error) && B.TestOnly_ForceMarkSeatDeadForTerminal(0, Error));
		TestEqual(TEXT("同死优先"), B.GetOutcome(), EHKBattleOutcome::TieDeath);
		TestFalse(TEXT("死亡席不得推进"), B.TryAdvancePhase(Error));
	}
	// 1. 预算超限单列为 Faulted(BudgetExceeded)，绝不误判平局
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS11KernelTests::MakeConfig(11031ULL, 6);
		FHKFlowListenerSpec Loop;
		Loop.Registration.Category = EHKSourceCategory::Innate; Loop.Registration.OwnerSeat = 0;
		Loop.Registration.SkillId = TEXT("SK_S11_LOOP"); Loop.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
		Loop.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; Loop.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Loop.Registration.ListenMoment = EHKAtomicMoment::D05; Loop.Registration.bMandatory = true;
		Loop.Action = EHKFlowListenerAction::DrawCards; Loop.IntParam = 1;
		Cfg.Listeners.Add(Loop);
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKFlowListenerSpec Start = Loop; Start.Registration.SkillId = TEXT("SK_S11_START"); Start.Registration.ListenMoment = EHKAtomicMoment::H08;
		uint64 Sid = 0ULL; TestTrue(TEXT("挂启动"), K.TestOnly_AddListener(Start, Sid, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
		uint64 Ev = 0ULL; K.TryBeginDamage(Dmg, Ev, Err);
		TestEqual(TEXT("预算越界置 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("故障码为 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
	}
	// 2. 真人死亡优先级最高，立即终局
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS11KernelTests::MakeConfig(11032ULL, 256);
		Cfg.Seats[0].InitialHp = 1;
		Cfg.OpeningCardsPerSeat = Cfg.MaxRounds = 1;
		Cfg.Deck.Entries.SetNum(2);
		Cfg.Deck.ExpectedTotalCount = 2;
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
		uint64 Ev = 0ULL; TestTrue(TEXT("击杀真人"), K.TryBeginDamage(Dmg, Ev, Err));
		while (K.HasOpenRequest()) { TestTrue(TEXT("放弃救援"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err)); }
		TestEqual(TEXT("真人死亡立即判敌胜"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestTrue(TEXT("单死同时双空"), K.GetZones().GetDrawPile().IsEmpty() && K.GetZones().GetDiscardPile().IsEmpty());
		TestFalse(TEXT("终局后不能再次判定"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("胜负只写一次"), K.CountFactsByMoment(EHKAtomicMoment::G07), 1);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
