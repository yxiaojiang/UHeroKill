#include "HeroKill008Fixture.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008DeathClose, "HeroKill.HK008.DeathClose", HK008::Flags)
bool FHK008DeathClose::RunTest(const FString&)
{
	using namespace HK008;
	using M = EHKAtomicMoment;
	for (int32 Mode = 0; Mode < 4; ++Mode)
	{
		FString Err;
		const bool bTerminal = Mode == 3;
		const bool bHang = Mode == 1 || Mode == 2;
		const int32 Owner = bTerminal ? 0 : 1;
		const int32 Seats = bTerminal ? 2 : 3;
		FCards Cards = {{TEXT("CARD_X"), S}, {TEXT("CARD_X"), H}};
		if (!bTerminal) Cards.Add({TEXT("CARD_X"), H});
		Cards.Add({TEXT("CARD_J"), S});
		Cards.Add({TEXT("CARD_X"), H});
		Cards.Add({TEXT("CARD_X"), H});
		auto Cfg = Make(8102 + Mode, Seats, 1, Cards);
		Cfg.Seats[Owner].InitialHp = 3;
		if (bHang)
		{
			auto L = Listener(0, M::J10, EHKFlowListenerAction::SuspendConfirmOnly, 1, EHKEffectTargetRule::Self, TEXT("SK_CLOSE"));
			L.bAskConfirm = true;
			L.Registration.bMandatory = false;
			Cfg.Listeners.Add(L);
		}
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Thunder = K.GetZones().GetHandCards(0)[0];
		if (Mode == 2)
		{
			const int32 Older = K.GetZones().GetHandCards(1)[0];
			TestTrue(TEXT("先置画地"), K.TestOnly_PlaceDelayedTrickSetup(1, Older, TEXT("CARD_IMPRISON"), false, Err));
		}
		TestTrue(TEXT("后置雷"), K.TestOnly_PlaceDelayedTrickSetup(Owner, Thunder, TEXT("CARD_LIGHTNING"), true, Err));
		if (bTerminal)
		{
			uint64 Event = 0;
			TestTrue(TEXT("真人判雷"), K.TryBeginDelayedJudgmentPhase(Owner, Event, Err));
			HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		}
		else
		{
			TestTrue(TEXT("自然轮转至判定"), K.TryEndPlay(0, Err) && K.TryAdvancePhase(Err)
				&& K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
			HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		}
		for (int32 i = 0; i < 8 && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue; ++i)
		{
			TestTrue(TEXT("放弃救援"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestFalse(TEXT("雷伤致死"), K.FindPlayer(Owner)->bAlive);
		TestEqual(TEXT("只判雷"), K.CountFactsByMoment(M::J07), 1);
		TestEqual(TEXT("逐项开始"), K.CountFactsByMoment(M::J09), 1);
		if (bTerminal)
		{
			TestTrue(TEXT("终局截断"), K.GetOutcome() != EHKBattleOutcome::InProgress);
			TestEqual(TEXT("终局无收尾窗"), K.CountFactsByMoment(M::J10), 0);
			TestFalse(TEXT("终局无请求"), K.HasOpenRequest());
			continue;
		}
		TestEqual(TEXT("非终局收尾"), K.CountFactsByMoment(M::J10), 1);
		TestEqual(TEXT("挂起对照"), K.HasOpenRequest(), bHang);
		if (bHang && K.HasOpenRequest())
		{
			TestEqual(TEXT("真正签发确认"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
			TestEqual(TEXT("收尾前不轮转"), K.GetTurnOwnerSeat(), Owner);
			TestEqual(TEXT("收尾前不发中断"), K.CountFactsByMoment(M::T11), 0);
			TestTrue(TEXT("恢复"), K.SubmitDecision(Reply(K, true), Err));
		}
		uint64 ItemEvent = 0;
		int32 Recycles = 0;
		for (const auto& F : K.GetPublishedFacts())
		{
			if (F.Moment == M::J09) ItemEvent = F.EventId;
			if (F.Moment == M::J10)
			{
				TestTrue(TEXT("同号且回收后派发"), F.EventId == ItemEvent && ItemEvent != 0 && Recycles == 1);
			}
			if (F.Moment == M::M03 && F.EntityCardIds.Contains(Thunder) && F.FromZone == EHeroKillCardZone::Settlement
				&& F.ToZone == EHeroKillCardZone::DiscardPile) ++Recycles;
		}
		TestEqual(TEXT("回收一次"), Recycles, 1);
		TestTrue(TEXT("雷在弃牌堆"), K.GetZones().GetDiscardPile().Contains(Thunder));
		TestEqual(TEXT("恢复不重发"), K.CountFactsByMoment(M::J10), 1);
		TestEqual(TEXT("中断一次"), K.CountFactsByMoment(M::T11), 1);
		TestEqual(TEXT("过点一次"), K.FindPlayer(Owner)->CompletedTurnCount, 1);
		TestEqual(TEXT("下一席"), K.GetTurnOwnerSeat(), 2);
		TestFalse(TEXT("请求结清"), K.HasOpenRequest());
		TestEqual(TEXT("栈空"), K.GetFrameStackDepth(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008SkipReason, "HeroKill.HK008.SkipReason", HK008::Flags)
bool FHK008SkipReason::RunTest(const FString&)
{
	using namespace HK008;
	using M = EHKAtomicMoment;
	using Phase = EHeroKillTurnPhase;
	for (int32 Mode = 0; Mode < 4; ++Mode)
	{
		FString Err;
		FCards Cards = {{TEXT("CARD_X"), S}, {TEXT("CARD_X"), H}, {TEXT("CARD_X"), H}, {TEXT("CARD_J"), S}};
		for (int32 i = 0; i < 12; ++i) Cards.Add({TEXT("CARD_X"), H});
		auto Cfg = Make(Mode < 2 ? 8100 + Mode : 8120 + Mode, 3, 1, Cards);
		Cfg.Seats[1].InitialHp = 3;
		if (Mode >= 2)
		{
			auto L = Listener(0, M::T07, EHKFlowListenerAction::SuspendConfirmOnly, 1, EHKEffectTargetRule::Self, TEXT("SK_SKIP"));
			L.bAskConfirm = true;
			L.Registration.bMandatory = false;
			Cfg.Listeners.Add(L);
		}
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		const bool bDirect = Mode != 1;
		const bool bImprison = Mode != 0;
		if (bDirect)
		{
			TestTrue(TEXT("重复预约"), K.ScheduleSkipPhase(1, Phase::Play, Err) && K.ScheduleSkipPhase(1, Phase::Play, Err));
		}
		if (bImprison)
		{
			TestTrue(TEXT("画地"), K.TestOnly_PlaceDelayedTrickSetup(1, K.GetZones().GetHandCards(0)[0], TEXT("CARD_IMPRISON"), false, Err));
		}
		if (Mode == 3) TestTrue(TEXT("预约弃牌"), K.ScheduleSkipPhase(1, Phase::Discard, Err));
		TestTrue(TEXT("自然推进"), K.TryEndPlay(0, Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err)
			&& K.TryAdvancePhase(Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestTrue(TEXT("判定后继续推进"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		TestEqual(TEXT("确认挂起"), K.HasOpenRequest(), Mode >= 2);
		if (K.HasOpenRequest())
		{
			TestEqual(TEXT("T07 确认"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
			TestTrue(TEXT("恢复"), K.SubmitDecision(Reply(K, true), Err));
		}
		if (Mode == 3 && K.HasOpenRequest()) TestTrue(TEXT("连续跳过恢复"), K.SubmitDecision(Reply(K, true), Err));
		TestEqual(TEXT("跳过次数"), K.CountFactsByMoment(M::T07), Mode == 3 ? 2 : 1);
		TestEqual(TEXT("到达下一阶段"), K.GetPhase(), Mode == 3 ? Phase::End : Phase::Discard);
		for (const auto& F : K.GetPublishedFacts())
		{
			if (F.Participants.AffectedSeat != 1 || F.UnitIndex != static_cast<uint64>(Phase::Play)) continue;
			TestFalse(TEXT("跳过无进入或退出"), F.Moment == M::T04 || F.Moment == M::T05 || F.Moment == M::T06);
			if (F.Moment == M::T07)
			{
				TestEqual(TEXT("直接预约原因"), F.ReasonTag.Contains(TEXT("SkipPhase")), bDirect);
				TestEqual(TEXT("画地原因"), F.ReasonTag.Contains(TEXT("CARD_IMPRISON")), bImprison);
				TestEqual(TEXT("原因去重"), F.ReasonTag, Mode == 0 ? FString(TEXT("SkipPhase")) :
					Mode == 1 ? FString(TEXT("CARD_IMPRISON")) : FString(TEXT("SkipPhase|CARD_IMPRISON")));
			}
		}
		if (Mode == 3)
		{
			TestTrue(TEXT("轮转至席二"), K.TryAdvancePhase(Err));
			TestEqual(TEXT("下一席"), K.GetTurnOwnerSeat(), 2);
			TestTrue(TEXT("下一席正常推进"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
			TestEqual(TEXT("不泄漏跳过"), K.GetPhase(), Phase::Play);
			TestEqual(TEXT("无额外跳过"), K.CountFactsByMoment(M::T07), 2);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008SkipInterrupted, "HeroKill.HK008.SkipInterrupted", HK008::Flags)
bool FHK008SkipInterrupted::RunTest(const FString&)
{
	using namespace HK008;
	using M = EHKAtomicMoment;
	using Phase = EHeroKillTurnPhase;
	FCards Cards;
	for (int32 i = 0; i < 20; ++i) Cards.Add({TEXT("CARD_X"), S});
	auto Cfg = Make(8124, 3, 1, Cards);
	Cfg.Seats[1].InitialHp = 1;
	Cfg.Listeners.Add(Listener(0, M::T07, EHKFlowListenerAction::DealSkillDamage, 1, EHKEffectTargetRule::FactAffected, TEXT("SK_INTERRUPT")));
	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	TestTrue(TEXT("预约起始与出牌"), K.ScheduleSkipPhase(1, Phase::Start, Err) && K.ScheduleSkipPhase(1, Phase::Play, Err));
	TestTrue(TEXT("进入下家"), K.TryEndPlay(0, Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
	for (int32 i = 0; K.HasOpenRequest() && i < 5; ++i) TestTrue(TEXT("放弃救援"), K.SubmitDecision(Reply(K, false), Err));
	TestEqual(TEXT("死亡中断"), K.CountFactsByMoment(M::T11), 1);
	TestEqual(TEXT("仅跳起始"), K.CountFactsByMoment(M::T07), 1);
	TestEqual(TEXT("下一席"), K.GetTurnOwnerSeat(), 2);
	TestTrue(TEXT("复活原席"), K.TestOnly_SetSeatAliveTransition(1, true, Err) && K.TestOnly_SetSeatHp(1, 4, Err));
	for (int32 i = 0; i < 2; ++i)
	{
		TestTrue(TEXT("自然轮转"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err)
			&& K.TryEndPlay(K.GetTurnOwnerSeat(), Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
	}
	TestEqual(TEXT("原席下一回合"), K.GetTurnOwnerSeat(), 1);
	TestTrue(TEXT("正常推进"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
	TestEqual(TEXT("出牌预约已清"), K.GetPhase(), Phase::Play);
	TestEqual(TEXT("无泄漏"), K.CountFactsByMoment(M::T07), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK008Batch, "HeroKill.HK008.DelayedBatch", HK008::Flags)
bool FHK008Batch::RunTest(const FString&)
{
	using namespace HK008;
	for (int32 Mode = 0; Mode < 6; ++Mode)
	{
		FString Err;
		const uint64 Seed = 8110 + Mode;
		auto Cfg = Make(Seed, 3, 2, {{TEXT("CARD_X"), S}, {TEXT("CARD_X"), S}, {TEXT("CARD_X"), S},
			{TEXT("CARD_X"), H}, {TEXT("CARD_X"), H}, {TEXT("CARD_X"), H}});
		Cfg.Listeners.Add(Listener(0, EHKAtomicMoment::J10, EHKFlowListenerAction::DrawCards, 1, EHKEffectTargetRule::Self, TEXT("SK_SOURCE")));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		auto Zones = K.GetZones();
		auto Registry = K.GetRegistry();
		TMap<int32, uint64> Equipment;
		TMap<int32, FHKDelayedCardBinding> Bindings;
		uint64 NextFact = 1;
		FHKCardMoveWriteInput Move;
		Move.BattleId = Seed;
		Move.ActorSeat = 0;
		Move.TurnOwnerSeat = 0;
		Move.RootEventId = 1;
		Move.EventId = 2;
		Move.CommitSeq = 1;
		Move.BusinessBatchId = 1;
		Move.Reason = EHKCardMoveReason::UseCard;
		Move.ReasonTag = TEXT("DelayedBatch");
		auto Commit = [&]()
		{
			return FHKCardMoveWritePoint::CommitMoveBatch(Zones, Registry, Equipment, Bindings, NextFact, Move);
		};
		auto Place = [&](int32 Seat, int32 Target, bool bThunder)
		{
			Move.BatchRequest.Items.Reset();
			auto& Item = Move.BatchRequest.Items.AddDefaulted_GetRef();
			Item.EntityCardId = Zones.GetHandCards(Seat)[0];
			Item.FromLocation = FHeroKillCardLocation::MakeHand(Seat);
			Item.ToLocation = FHeroKillCardLocation::MakeJudgment(Target);
			FHKDelayedCardBinding B;
			B.OwnerSeat = Target;
			B.EntityCardId = Item.EntityCardId;
			B.EffectiveCardId = bThunder ? TEXT("CARD_LIGHTNING") : TEXT("CARD_IMPRISON");
			B.bIsThunder = bThunder;
			Move.NewDelayedBinding = B;
		};
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			Place(Seat, Seat, Seat == 0 || Mode != 2);
			if (!TestTrue(TEXT("初始放置"), Commit().bSuccess)) return false;
			++Move.EventId;
			++Move.CommitSeq;
			++Move.BusinessBatchId;
		}
		const int32 First = Zones.GetJudgmentCards(0)[0];
		const int32 Second = Zones.GetJudgmentCards(1)[0];
		Move.BatchRequest.Items.Reset();
		Move.NewDelayedBinding.Reset();
		auto Transfer = [&](int32 From, int32 To)
		{
			auto& Item = Move.BatchRequest.Items.AddDefaulted_GetRef();
			Item.EntityCardId = Zones.GetJudgmentCards(From)[0];
			Item.FromLocation = FHeroKillCardLocation::MakeJudgment(From);
			Item.ToLocation = FHeroKillCardLocation::MakeJudgment(To);
		};
		if (Mode == 5) Place(2, 0, true);
		else
		{
			Transfer(0, Mode >= 3 ? 1 : 2);
			if (Mode != 1) Transfer(1, Mode == 3 ? 2 : Mode == 4 ? 0 : 2);
		}
		const uint64 Before = NextFact;
		const uint64 BeforeMove = Zones.GetLastMoveSeq();
		const auto OldZones = Zones;
		const auto OldBindings = Bindings;
		const auto OldSources = Registry.GetAllInstances();
		const int32 LogSize = Registry.GetLifecycleLog().Num();
		const auto Result = Commit();
		if (Mode == 0 || Mode == 5)
		{
			TestFalse(TEXT("同名整批拒绝"), Result.bSuccess);
			TestTrue(TEXT("零事实"), Result.Projections.IsEmpty() && NextFact == Before && Zones.GetLastMoveSeq() == BeforeMove);
			for (int32 Seat = 0; Seat < 3; ++Seat)
			{
				TestTrue(TEXT("原区序"), Zones.GetJudgmentCards(Seat) == OldZones.GetJudgmentCards(Seat)
					&& Zones.GetHandCards(Seat) == OldZones.GetHandCards(Seat));
			}
			TestEqual(TEXT("绑定数量"), Bindings.Num(), OldBindings.Num());
			for (const auto& Pair : OldBindings)
			{
				const auto* B = Bindings.Find(Pair.Key);
				TestTrue(TEXT("原绑定"), B && B->OwnerSeat == Pair.Value.OwnerSeat && B->EntityCardId == Pair.Key
					&& B->bActive == Pair.Value.bActive && B->EffectiveCardId == Pair.Value.EffectiveCardId && B->bIsThunder == Pair.Value.bIsThunder);
			}
			TestTrue(TEXT("来源不变"), Registry.GetLifecycleLog().Num() == LogSize && Registry.GetAllInstances().Num() == OldSources.Num()
				&& Equipment.IsEmpty());
			for (const auto& Source : OldSources)
			{
				const auto* Current = Registry.FindInstance(Source.SourceInstanceId);
				TestTrue(TEXT("来源世代及计次"), Current && Current->SourceGeneration == Source.SourceGeneration
					&& Current->bActive == Source.bActive && Current->Contributors == Source.Contributors
					&& Current->UsedThisTurn == Source.UsedThisTurn && Current->UsedThisMatch == Source.UsedThisMatch);
			}
			continue;
		}
		if (!TestTrue(TEXT("合法迁入"), Result.bSuccess)) continue;
		TestTrue(TEXT("产生事实"), NextFact > Before && !Result.Projections.IsEmpty());
		TestEqual(TEXT("迁移后绑定数"), Bindings.Num(), 2);
		const int32 FirstOwner = Mode >= 3 ? 1 : 2;
		const int32 SecondOwner = Mode == 1 ? 1 : Mode == 4 ? 0 : 2;
		TestTrue(TEXT("第一张归属"), Zones.GetJudgmentCards(FirstOwner).Contains(First) && Bindings[First].OwnerSeat == FirstOwner);
		TestTrue(TEXT("第二张归属"), Zones.GetJudgmentCards(SecondOwner).Contains(Second) && Bindings[Second].OwnerSeat == SecondOwner);
		if (Mode == 2) TestTrue(TEXT("异名按项入区"), Zones.GetJudgmentCards(2) == TArray<int32>{First, Second});
	}
	return true;
}
#endif
