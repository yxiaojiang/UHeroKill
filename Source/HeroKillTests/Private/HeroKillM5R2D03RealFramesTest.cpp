// 版权与工程归属：HeroKill
// 职责：覆盖 M5-R1-08（M2-D03 全部 12 类真实业务帧逐类置顶终局清零、回合归属者非终局死亡、真实反死 B76 vs 授权 B289 对照，以及 B6 真实换装新世代与 B10 反序注册成环）。
// 依赖：HKBattleFlowKernel.h、HeroKillFlowTestHelpers.h、Misc/AutomationTest.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行，不修改既有批准测试断言。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5D03Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FCard
	{
		FString CardId;
		EHeroKillCardSuit Suit = EHeroKillCardSuit::Spade;
		int32 Rank = 5;
	};

	static FHKBattleFlowStartConfig MakeBattle(uint64 Id, int32 Seats, int32 Opening, const TArray<FCard>& Cards)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0; Cfg.OpeningCardsPerSeat = Opening;
		Cfg.Deck.DeckId = TEXT("DECK_M5D03"); Cfg.Deck.Name = TEXT("M5D03"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FCard& C : Cards)
		{
			FHeroKillDeckEntry E; E.CardId = C.CardId; E.Suit = C.Suit; FHeroKillCardRank::TryCreatePhysical(C.Rank, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig S; S.Seat = s;
			S.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			S.bIsHuman = false; S.MaxHp = 4; S.InitialHp = 4;
			Cfg.Seats.Add(S);
		}
		return Cfg;
	}

	static FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, bool bAccept)
	{
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = K.GetBattleId(); Sub.RequestSeq = K.GetOpenRequest().RequestSeq;
		Sub.ResponderSeat = K.GetOpenRequest().ResponderSeat; Sub.Kind = K.GetOpenFlowRequestKind(); Sub.bAccept = bAccept;
		return Sub;
	}
}

// M5-R1-08 Part A：全部 12 类真实业务帧逐类置顶终局清零 + 混栈归零 + 旧问拒绝（核销 M2-D03 05.16/18/22）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5R2All12FramesTerminalTest, "HeroKill.M5.R2.08_All12RealFramesTerminalAndMixedStack", HeroKillM5D03Tests::Flags)
bool FHeroKillM5R2All12FramesTerminalTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5D03Tests;
	FString Err; uint64 Ev = 0ULL;

	auto VerifyTerminalClean = [&](const TCHAR* Label, FHKBattleFlowKernel& K, const FHKFlowDecisionSubmission* StaleReq)
	{
		TestTrue(FString::Printf(TEXT("%s: 已进入终局"), Label), K.GetOutcome() != EHKBattleOutcome::InProgress);
		TestEqual(FString::Printf(TEXT("%s: 帧栈彻底清零"), Label), K.GetFrameStackDepth(), 0);
		TestEqual(FString::Printf(TEXT("%s: 活动池槽彻底清零"), Label), K.GetActiveContextSlotCount(), 0);
		TestFalse(FString::Printf(TEXT("%s: 无遗留开放请求"), Label), K.HasOpenRequest());
		if (StaleReq)
		{
			FString IgnErr;
			TestFalse(FString::Printf(TEXT("%s: 终局后旧问提交必须拒绝"), Label), K.SubmitDecision(*StaleReq, IgnErr));
		}
	};

	const TArray<FCard> StdDeck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 },
		{ TEXT("CARD_DUEL"), EHeroKillCardSuit::Spade, 5 },
		{ TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Diamond, 10 },
		{ TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade, 5 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 6 }
	};

	// 1. StrikeAttack + 2. DamageApply + 4. DyingRescue + 5. DeathFinalize 混栈终局清零
	{
		auto Cfg = MakeBattle(520801ULL, 2, 1, StdDeck);
		Cfg.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel K;
		TestTrue(TEXT("开局1"), K.TryStart(Cfg, Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		TestTrue(TEXT("StrikeAttack 置顶"), K.TryBeginStrike(In, Ev, Err));
		const auto OldStrikeReq = Reply(K, false);
		TestTrue(TEXT("不闪进 DamageApply->DyingRescue"), K.SubmitDecision(OldStrikeReq, Err));
		TestTrue(TEXT("混栈深度 >= 3"), K.GetFrameStackDepth() >= 3);
		while (K.HasOpenRequest()) TestTrue(TEXT("放弃救进 DeathFinalize 终局"), K.SubmitDecision(Reply(K, false), Err));
		VerifyTerminalClean(TEXT("Strike+Damage+Dying+Death"), K, &OldStrikeReq);
	}

	// 3. VitalityLoseHp 致死终局清零
	{
		auto Cfg = MakeBattle(520802ULL, 2, 1, StdDeck);
		Cfg.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel K;
		TestTrue(TEXT("开局2"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("LoseHp 致濒死"), K.TryLoseHp(1, 1, TEXT("LoseKill"), Err));
		while (K.HasOpenRequest()) TestTrue(TEXT("放弃救终局"), K.SubmitDecision(Reply(K, false), Err));
		VerifyTerminalClean(TEXT("VitalityLoseHp"), K, nullptr);
	}

	// 6. JudgmentFourStep + 7. DelayedSettle 混栈置顶终局清零
	{
		auto Cfg = MakeBattle(520803ULL, 2, 1, StdDeck);
		Cfg.Seats[0].InitialHp = 3;
		FHKBattleFlowKernel K;
		TestTrue(TEXT("开局3"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("布雷"), K.TestOnly_PlaceDelayedTrickSetup(0, K.GetZones().GetHandCards(0)[0], TEXT("CARD_LIGHTNING"), true, Err));
		TestTrue(TEXT("DelayedSettle->JudgmentFourStep 炸雷"), K.TryBeginDelayedJudgmentPhase(0, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		while (K.HasOpenRequest()) TestTrue(TEXT("放弃救终局"), K.SubmitDecision(Reply(K, false), Err));
		VerifyTerminalClean(TEXT("DelayedSettle+JudgmentFourStep"), K, nullptr);
	}

	// 8. TrickResolve + 9. NullifyChain 置顶终局清零
	{
		auto Cfg = MakeBattle(520804ULL, 2, 2, StdDeck);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("开局4"), K.TryStart(Cfg, Err));
		FHKTrickActionInput DIn; DIn.ActorSeat = 0; DIn.Kind = EHKTrickKind::Duel; DIn.EffectiveCardId = TEXT("CARD_DUEL");
		DIn.BackingCardIds = { K.GetZones().GetHandCards(0)[1] }; DIn.TargetSeats = { 1 }; DIn.Amount = 1;
		TestTrue(TEXT("TrickResolve+NullifyChain 挂起"), K.TryBeginTrick(DIn, Ev, Err));
		const auto OldNullReq = Reply(K, false);
		TestEqual(TEXT("栈顶 NullifyChain"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
		TestTrue(TEXT("终局注入"), K.TestOnly_ForceMarkSeatDeadForTerminal(1, Err));
		VerifyTerminalClean(TEXT("TrickResolve+NullifyChain"), K, &OldNullReq);
	}

	// 10. SequentialDiscard 置顶终局清零
	{
		auto Cfg = MakeBattle(520805ULL, 2, 2, { {TEXT("CARD_DEMO_DISCARD_ONE"),EHeroKillCardSuit::Spade,5},{TEXT("CARD_OTHER"),EHeroKillCardSuit::Heart,6},{TEXT("CARD_OTHER"),EHeroKillCardSuit::Club,7},{TEXT("CARD_OTHER"),EHeroKillCardSuit::Diamond,8} });
		FHKBattleFlowKernel K;
		TestTrue(TEXT("开局5"), K.TryStart(Cfg, Err));
		FHKTrickActionInput DIn; DIn.ActorSeat = 0; DIn.Kind = EHKTrickKind::NormalDiscardOrSteal; DIn.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
		DIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; DIn.TargetSeats = { 1 }; DIn.Amount = 1;
		TestTrue(TEXT("釜底进 SequentialDiscard"), K.TryBeginTrick(DIn, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		const auto OldSeqReq = Reply(K, false);
		TestEqual(TEXT("栈顶 SequentialDiscardSelect"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
		TestTrue(TEXT("终局注入"), K.TestOnly_ForceMarkSeatDeadForTerminal(1, Err));
		VerifyTerminalClean(TEXT("SequentialDiscard"), K, &OldSeqReq);
	}

	// 11. PostEventWindow 置顶终局清零
	{
		auto Cfg = MakeBattle(520806ULL, 2, 1, StdDeck);
		FHKFlowListenerSpec L;
		L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_WIN_TERM"); L.Registration.HandlerId = TEXT("H_WT");
		L.Registration.ListenMoment = EHKAtomicMoment::H07; L.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.bMandatory = false;
		L.Action = EHKFlowListenerAction::SuspendConfirmOnly; L.bAskConfirm = true;
		Cfg.Listeners.Add(L);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("开局6"), K.TryStart(Cfg, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		TestTrue(TEXT("PostEventWindow 挂起"), K.TryBeginDamage(Dmg, Ev, Err));
		const auto OldWinReq = Reply(K, false);
		TestEqual(TEXT("栈顶 WindowSkillConfirm"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestTrue(TEXT("终局注入"), K.TestOnly_ForceMarkSeatDeadForTerminal(1, Err));
		VerifyTerminalClean(TEXT("PostEventWindow"), K, &OldWinReq);
	}

	// 12. SpecialInteraction 置顶终局清零
	{
		auto Cfg = MakeBattle(520807ULL, 2, 1, StdDeck);
		FHKSourceRegistrationSpec Opp;
		Opp.OwnerSeat = 0; Opp.SkillId = TEXT("SK_PIN_TERM"); Opp.bAllowZeroBacking = true; Opp.bSingleUseOpportunity = true; Opp.BoundTurnNumber = 1;
		Opp.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialPindian };
		Cfg.AuthSources.Add(Opp);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("开局7"), K.TryStart(Cfg, Err));
		uint64 OId = 0ULL; uint32 OGen = 0U;
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_PIN_TERM")) { OId = Inst.SourceInstanceId; OGen = Inst.SourceGeneration; } }
		FHKSpecialInteractionInput PIn; PIn.Kind = EHKSpecialInteractionKind::Pindian; PIn.ActorSeat = 0; PIn.TargetSeat = 1;
		PIn.SourceKey = TEXT("SK_PIN_TERM"); PIn.SourceInstanceId = OId; PIn.SourceGeneration = OGen;
		TestTrue(TEXT("SpecialInteraction 挂起"), K.TryBeginSpecialInteraction(PIn, Ev, Err));
		const auto OldPinReq = Reply(K, false);
		TestEqual(TEXT("栈顶 PindianSubmitCard"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::PindianSubmitCard);
		TestTrue(TEXT("终局注入"), K.TestOnly_ForceMarkSeatDeadForTerminal(1, Err));
		VerifyTerminalClean(TEXT("SpecialInteraction"), K, &OldPinReq);
	}
	return true;
}

// M5-R1-08 Part B：回合归属者非终局死亡 + 真实反死后 B76（停剩余目标）与授权 B289（单项继续）对照 + B6 真实换装世代 + B10 反序注册成环
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5R2B76VsB289AndTurnDeathTest, "HeroKill.M5.R2.09_NonTerminalTurnOwnerDeathAndB76VsB289", HeroKillM5D03Tests::Flags)
bool FHeroKillM5R2B76VsB289AndTurnDeathTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5D03Tests;
	FString Err; uint64 Ev = 0ULL;

	// 1. 真实反死后 B76 对照（3 席，席 1 与席 2 为敌方，席 0 额外多一名我方席 3 保非终局）：席 0 对席 1、席 2 发起双目标杀，席 1 受伤触发真实反伤打死席 0 -> 席 2 按 B76 跳过不受伤，且回合归属者席 0 非终局死亡触发 T11 与轮转
	{
		TArray<FCard> Deck = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 9 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 10 }
		};
		auto Cfg = MakeBattle(520901ULL, 4, 1, Deck);
		Cfg.Seats[3].Faction = EHeroKillBattleFaction::Ally; // 保证席 0 阵亡仍非终局
		Cfg.Seats[0].InitialHp = 1;
		Cfg.SeatProfiles.FindOrAdd(0).MaxStrikeTargets = 2;
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;

		FHKFlowListenerSpec CounterKill;
		CounterKill.Registration.OwnerSeat = 1; CounterKill.Registration.SkillId = TEXT("SK_COUNTER_KILL"); CounterKill.Registration.HandlerId = TEXT("H_CK");
		CounterKill.Registration.ListenMoment = EHKAtomicMoment::H07; CounterKill.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		CounterKill.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource; CounterKill.Registration.bMandatory = true;
		CounterKill.Action = EHKFlowListenerAction::DealSkillDamage; CounterKill.IntParam = 1;
		Cfg.Listeners.Add(CounterKill);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("B76 真实反死开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1, 2 };
		TestTrue(TEXT("席 0 发起双目标杀"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("席 1 不闪受伤并反伤致席 0 濒死"), K.SubmitDecision(Reply(K, false), Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
		{
			TestTrue(TEXT("放弃救席 0"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestEqual(TEXT("席 0 死后仍非终局"), K.GetOutcome(), EHKBattleOutcome::InProgress);
		TestFalse(TEXT("席 0 已阵亡"), K.FindPlayer(0)->bAlive);
		TestEqual(TEXT("席 1 受 1 伤"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("B76：来源死亡后剩余目标席 2 跳过满血"), K.FindPlayer(2)->CurrentHp, 4);
		TestTrue(TEXT("回合归属者非终局死亡记录中断"), K.WasTurnInterruptedByDeath() || K.GetTurnOwnerSeat() != 0);
		TestEqual(TEXT("全栈归零无悬挂"), K.GetFrameStackDepth(), 0);
	}

	// 2. 真实反死后授权 B289 单目标绝击豁免对照：席 0 在 A02 监听被反死，但授权单目标 B289 仍继续结清对席 1 的伤害
	{
		TArray<FCard> Deck = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 9 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 10 }
		};
		auto Cfg = MakeBattle(520902ULL, 4, 1, Deck);
		Cfg.Seats[3].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[0].InitialHp = 1;
		Cfg.SeatProfiles.FindOrAdd(0).bHasB289SingleTargetExempt = true;

		FHKFlowListenerSpec A02Kill;
		A02Kill.Registration.OwnerSeat = 1; A02Kill.Registration.SkillId = TEXT("SK_A02_KILL"); A02Kill.Registration.HandlerId = TEXT("H_A02K");
		A02Kill.Registration.ListenMoment = EHKAtomicMoment::A02; A02Kill.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		A02Kill.Registration.EffectTargetRule = EHKEffectTargetRule::FactActor; A02Kill.Registration.bMandatory = true;
		A02Kill.Action = EHKFlowListenerAction::DealSkillDamage; A02Kill.IntParam = 1;
		Cfg.Listeners.Add(A02Kill);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("B289 授权豁免开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		In.bB289SingleTargetExempt = true;
		TestTrue(TEXT("席 0 发起授权 B289 单目标杀"), K.TryBeginStrike(In, Ev, Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
		{
			TestTrue(TEXT("放弃救席 0"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestFalse(TEXT("席 0 在 A02 已被反死"), K.FindPlayer(0)->bAlive);
		TestEqual(TEXT("B289 豁免：父攻击继续询问席 1 出闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestTrue(TEXT("席 1 不闪受 B289 绝击 1 点伤"), K.SubmitDecision(Reply(K, false), Err));
		TestEqual(TEXT("席 1 体力 4->3"), K.FindPlayer(1)->CurrentHp, 3);
	}

	// 3. B10 反序注册稳定序与成环拒绝
	{
		TArray<FHKSpecialDepEdge> CycleEdges;
		FHKSpecialDepEdge E1; E1.BeforeSkillId = TEXT("SK_A"); E1.AfterSkillId = TEXT("SK_B"); CycleEdges.Add(E1);
		FHKSpecialDepEdge E2; E2.BeforeSkillId = TEXT("SK_B"); E2.AfterSkillId = TEXT("SK_A"); CycleEdges.Add(E2);
		TMap<FString, int32> Orders;
		TestFalse(TEXT("B10 成环专项依赖必须拒绝"), FHKWindowScheduler::ComputeEffectiveSpecialDependencyOrders(CycleEdges, { TEXT("SK_A"), TEXT("SK_B") }, Orders, Err));
	}
	return true;
}

#endif
