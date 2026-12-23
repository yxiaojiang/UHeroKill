// 版权与工程归属：HeroKill
// 职责：覆盖 REVIEW 第 3 轮剩余反例：D04 有限子摸、S05 清理续点、C03 收尾守卫、出牌根预算贯穿、逻辑底牌目的区、C02 后资格重验与只读来源真值。
// 依赖：AutomationTest、HKTurnPhaseKernel.h。
// 生命周期边界：纯内存无头测试，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "Kernel/HKTurnPhaseKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM3Round3Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHKTurnKernelStartConfig MakeCfg(uint64 Id, int32 Seats = 2, int32 Opening = 2, int32 DeckCards = 24, int32 BaseDraw = 2)
	{
		FHKTurnKernelStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.BaseDrawPerTurn = BaseDraw;
		Cfg.Deck.DeckId = TEXT("DECK_M3_R3");
		Cfg.Deck.Name = TEXT("M3 第 3 轮整改牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = false;
		Cfg.Deck.ExpectedTotalCount = DeckCards;
		FHeroKillDeckEntry E;
		E.CardId = TEXT("CARD_STRIKE");
		E.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
		E.Count = DeckCards;
		Cfg.Deck.Entries.Add(E);
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == Seats - 1) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}

	bool ConfirmOpen(FHKTurnPhaseKernel& K, FString& Err)
	{
		const FHKDecisionRequest Req = K.GetOpenRequest();
		return K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, 0ULL }, Err);
	}

	FHKTurnHookBehavior MakeConfirmHook(int32 Seat, const TCHAR* SkillId, EHKAtomicMoment Moment)
	{
		FHKTurnHookBehavior Hook;
		Hook.Registration.OwnerSeat = Seat;
		Hook.Registration.SkillId = SkillId;
		Hook.Registration.ListenMoment = Moment;
		Hook.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly;
		Hook.bAskConfirm = true;
		return Hook;
	}

	uint64 FindFactRoot(const FHKTurnPhaseKernel& K, EHKAtomicMoment Moment)
	{
		for (const FHKAtomicFactRecord& Fact : K.GetPublishedFacts())
		{
			if (Fact.Moment == Moment)
			{
				return Fact.RootEventId;
			}
		}
		return 0ULL;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM3Round3NestedRootAndEligibilityTest, "HeroKill.M3.Hardening.Round3NestedRootAndEligibilityGates", HeroKillM3Round3Tests::Flags)
bool FHeroKillM3Round3NestedRootAndEligibilityTest::RunTest(const FString& Parameters)
{
	FString Err;

	// R1-01: D04 必发额外摸必须真正发生，父摸 + 子摸共 2 张
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round3Tests::MakeCfg(4301ULL);
		FHKTurnHookBehavior Extra;
		Extra.Registration.OwnerSeat = 0; Extra.Registration.SkillId = TEXT("D04_EXTRA");
		Extra.Registration.ListenMoment = EHKAtomicMoment::D04; Extra.Registration.bMandatory = true;
		Extra.Registration.LimitPerTurn = 1;
		Extra.ActionKind = EHKTurnHookActionKind::ExtraDrawCards; Extra.IntParam = 1;
		Cfg.HookBehaviors.Add(Extra);
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("D04 子摸局开局"), K.TryStart(Cfg, Err));
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		FHKDrawWriteInput DrawIn; DrawIn.ActorSeat = 0; DrawIn.BeneficiarySeat = 0; DrawIn.RequestedCount = 1; DrawIn.Reason = EHKCardMoveReason::ExtraDraw;
		FHKCardMoveWriteResult DrawRes;
		TestTrue(TEXT("提交父摸"), K.TryCommitDraw(DrawIn, DrawRes, Err));
		TestEqual(TEXT("父摸与 D04 子摸合计 +2"), K.GetZones().GetHandCards(0).Num(), HandBefore + 2);
		TestEqual(TEXT("D05 恰 2 批"), K.CountFactsByMoment(EHKAtomicMoment::D05), 2);
		TestTrue(TEXT("子摸已执行"), K.GetExecutionLog().Contains(TEXT("Exec:D04_EXTRA:Seat0")));
	}

	// R1-01: 两个到期状态的 S05 必须逐个结清，挂起期间不发 T02
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round3Tests::MakeCfg(4302ULL, 2, 1, 16, 1);
		Cfg.HandLimitOverride = 10;
		Cfg.HookBehaviors.Add(HeroKillM3Round3Tests::MakeConfirmHook(0, TEXT("S05_HOLD"), EHKAtomicMoment::S05));
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("S05 到期局开局"), K.TryStart(Cfg, Err));
		FHKTurnScopedStatus A; A.StatusId = TEXT("EXP_A"); A.OwnerSeat = 1; A.AnchorSeat = 1; A.bExpireOnAnchorTurnArrive = true;
		FHKTurnScopedStatus B; B.StatusId = TEXT("EXP_B"); B.OwnerSeat = 1; B.AnchorSeat = 1; B.bExpireOnAnchorTurnArrive = true;
		TestTrue(TEXT("挂两个到期状态"), K.TryAddStatus(A, Err) && K.TryAddStatus(B, Err));
		auto PassTurn = [&]()
		{
			return K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err)
				&& K.TryEndPlay(K.GetActiveSeat(), Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err);
		};
		TestTrue(TEXT("走完席 0 并在席 1 到点触发首个 S05"), PassTurn() && K.HasOpenRequest());
		TestEqual(TEXT("首个 S05 挂起时仍剩 1 个到期状态"), K.GetActiveStatuses().Num(), 1);
		const int32 T02Before = K.CountFactsByMoment(EHKAtomicMoment::T02);
		TestTrue(TEXT("确认首个 S05"), HeroKillM3Round3Tests::ConfirmOpen(K, Err));
		TestTrue(TEXT("第二个 S05 继续挂起"), K.HasOpenRequest());
		TestEqual(TEXT("两个 S05 结清前不发席 1 的 T02"), K.CountFactsByMoment(EHKAtomicMoment::T02), T02Before);
		TestTrue(TEXT("确认第二个 S05"), HeroKillM3Round3Tests::ConfirmOpen(K, Err));
		TestEqual(TEXT("到期状态已清空"), K.GetActiveStatuses().Num(), 0);
		TestEqual(TEXT("S05 结清后才发 T02"), K.CountFactsByMoment(EHKAtomicMoment::T02), T02Before + 1);
	}

	// R1-01: C03 挂起期间禁止收尾，恢复后恰一次收尾
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round3Tests::MakeCfg(4303ULL);
		Cfg.HookBehaviors.Add(HeroKillM3Round3Tests::MakeConfirmHook(0, TEXT("C03_HOLD"), EHKAtomicMoment::C03));
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("C03 挂起局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		const int32 CardId = K.GetZones().GetHandCards(0)[0];
		uint64 RootId = 0ULL;
		TestTrue(TEXT("提交出牌"), K.TrySetPlayIntent(0, { CardId }, { 1 }, TEXT("CARD_STRIKE"), Err) && K.TryCommitPlayIntent(0, RootId, Err));
		TestTrue(TEXT("C03 挂起"), K.HasOpenRequest());
		TestTrue(TEXT("挂起期间底牌仍在结算区"), K.GetZones().GetSettlementCardsByEvent(RootId).Contains(CardId));
		TestFalse(TEXT("C03 未结清禁止收尾"), K.TryFinishPlayEvent(RootId, Err));
		TestTrue(TEXT("拒绝收尾后底牌仍在结算区"), K.GetZones().GetSettlementCardsByEvent(RootId).Contains(CardId));
		TestTrue(TEXT("确认 C03"), HeroKillM3Round3Tests::ConfirmOpen(K, Err));
		TestTrue(TEXT("恢复后收尾成功"), K.TryFinishPlayEvent(RootId, Err));
		TestFalse(TEXT("收尾后结算区不再持有底牌"), K.GetZones().GetSettlementCardsByEvent(RootId).Contains(CardId));
	}

	// R1-02: 真实出牌根号贯穿 C02/C03/结算，预算恰足与缺一
	{
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("根预算恰足局开局"), K.TryStart(HeroKillM3Round3Tests::MakeCfg(4304ULL, 2, 2, 16, 1), Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		TestTrue(TEXT("预算设为 3"), K.TestOnly_SetMaxRootBudget(3, Err));
		const int32 CardId = K.GetZones().GetHandCards(0)[0];
		uint64 RootId = 0ULL;
		TestTrue(TEXT("预算恰足提交"), K.TrySetPlayIntent(0, { CardId }, { 1 }, TEXT("CARD_STRIKE"), Err) && K.TryCommitPlayIntent(0, RootId, Err));
		TestEqual(TEXT("C02 根号等于结算根号"), HeroKillM3Round3Tests::FindFactRoot(K, EHKAtomicMoment::C02), RootId);
		TestEqual(TEXT("C03 根号等于结算根号"), HeroKillM3Round3Tests::FindFactRoot(K, EHKAtomicMoment::C03), RootId);
		TestTrue(TEXT("结算区归属该根"), K.GetZones().GetSettlementCardsByEvent(RootId).Contains(CardId));
		TestEqual(TEXT("提交后根预算已累计 2"), K.GetBudget().UsedCount, 2);
		TestTrue(TEXT("预算恰足收尾"), K.TryFinishPlayEvent(RootId, Err));
		TestEqual(TEXT("收尾后同根累计 3"), K.GetBudget().UsedCount, 3);
	}
	{
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("根预算缺一局开局"), K.TryStart(HeroKillM3Round3Tests::MakeCfg(4305ULL, 2, 2, 16, 1), Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		TestTrue(TEXT("预算设为 2"), K.TestOnly_SetMaxRootBudget(2, Err));
		const int32 CardId = K.GetZones().GetHandCards(0)[0];
		uint64 RootId = 0ULL;
		TestTrue(TEXT("预算 2 可完成提交"), K.TrySetPlayIntent(0, { CardId }, { 1 }, TEXT("CARD_STRIKE"), Err) && K.TryCommitPlayIntent(0, RootId, Err));
		const uint64 Seq = K.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("收尾缺一原子拒绝"), K.TryFinishPlayEvent(RootId, Err));
		TestEqual(TEXT("缺一收尾零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
		TestTrue(TEXT("缺一后底牌仍在结算区"), K.GetZones().GetSettlementCardsByEvent(RootId).Contains(CardId));
		TestEqual(TEXT("缺一故障 BudgetExceeded"), K.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
	}

	// R1-03: 使用牌底牌进弃牌堆、费用冒充底牌均须写前拒绝
	{
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("语义预检局开局"), K.TryStart(HeroKillM3Round3Tests::MakeCfg(4306ULL, 2, 3, 16, 1), Err));
		const TArray<int32> Hand = K.GetZones().GetHandCards(0);
		const uint64 Seq = K.GetZones().GetLastMoveSeq();
		const int32 Facts = K.GetPublishedFacts().Num();
		FHKCardMoveWriteInput ToDiscard; ToDiscard.ActorSeat = 0; ToDiscard.Reason = EHKCardMoveReason::UseCard; ToDiscard.EventId = 88ULL; ToDiscard.RootEventId = 88ULL;
		FHeroKillCardMoveItem D; D.EntityCardId = Hand[0]; D.FromLocation = FHeroKillCardLocation::MakeHand(0); D.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		ToDiscard.BatchRequest.Items.Add(D);
		FHKLogicalCardMeta Meta; Meta.LogicalCardId = 88ULL; Meta.EffectiveCardId = TEXT("CARD_STRIKE"); Meta.OrderedBackingCardIds = { Hand[0] };
		ToDiscard.LogicalCard = Meta;
		FHKCardMoveWriteResult Res;
		TestFalse(TEXT("使用牌底牌进弃牌堆拒绝"), K.TryCommitMoveBatch(MoveTemp(ToDiscard), Res, Err));
		TestEqual(TEXT("语义失败零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
		TestEqual(TEXT("语义失败零事实"), K.GetPublishedFacts().Num(), Facts);

		FHKCardMoveWriteInput SwapRole; SwapRole.ActorSeat = 0; SwapRole.Reason = EHKCardMoveReason::UseCard; SwapRole.EventId = 89ULL; SwapRole.RootEventId = 89ULL;
		FHeroKillCardMoveItem Back; Back.EntityCardId = Hand[0]; Back.FromLocation = FHeroKillCardLocation::MakeHand(0); Back.ToLocation = FHeroKillCardLocation::MakeSettlement(89ULL);
		FHeroKillCardMoveItem Cost; Cost.EntityCardId = Hand[1]; Cost.FromLocation = FHeroKillCardLocation::MakeHand(0); Cost.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		SwapRole.BatchRequest.Items = { Back, Cost };
		FHKLogicalCardMeta SwapMeta; SwapMeta.LogicalCardId = 89ULL; SwapMeta.EffectiveCardId = TEXT("CARD_STRIKE"); SwapMeta.OrderedBackingCardIds = { Hand[1] };
		SwapRole.LogicalCard = SwapMeta;
		TestFalse(TEXT("费用实体冒充底牌拒绝"), K.TryCommitMoveBatch(MoveTemp(SwapRole), Res, Err));
		TestEqual(TEXT("角色互换零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
	}

	// R1-04: C02 挂起期间目标阵亡或来源禁用，恢复后不得提交
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round3Tests::MakeCfg(4307ULL, 3, 2, 18, 1);
		Cfg.Seats[0].bIsHuman = false;
		Cfg.HookBehaviors.Add(HeroKillM3Round3Tests::MakeConfirmHook(0, TEXT("C02_HOLD"), EHKAtomicMoment::C02));
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("C02 目标失效局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		const int32 CardId = K.GetZones().GetHandCards(0)[0];
		uint64 RootId = 0ULL;
		TestTrue(TEXT("提交后 C02 挂起"), K.TrySetPlayIntent(0, { CardId }, { 1 }, TEXT("CARD_STRIKE"), Err) && K.TryCommitPlayIntent(0, RootId, Err) && K.HasOpenRequest());
		TestTrue(TEXT("挂起期间目标非终局死亡"), K.TryMarkSeatDead(1, Err));
		TestTrue(TEXT("确认 C02"), HeroKillM3Round3Tests::ConfirmOpen(K, Err));
		TestEqual(TEXT("目标失效后无 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 0);
		TestTrue(TEXT("目标失效后底牌仍在手"), K.GetZones().GetHandCards(0).Contains(CardId));
		TestEqual(TEXT("目标失效后杀次数不变"), K.GetStrikesUsedThisTurn(), 0);
	}
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round3Tests::MakeCfg(4308ULL);
		FHKTurnHookBehavior Src;
		Src.Registration.OwnerSeat = 0; Src.Registration.SkillId = TEXT("ZERO_SRC");
		Src.Registration.ListenMoment = EHKAtomicMoment::T04; Src.bAllowZeroBacking = true;
		Cfg.HookBehaviors.Add(Src);
		Cfg.HookBehaviors.Add(HeroKillM3Round3Tests::MakeConfirmHook(0, TEXT("C02_HOLD_ZERO"), EHKAtomicMoment::C02));
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("零底牌 C02 局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		FHKPlayIntentDraft Ok; Ok.ActorSeat = 0; Ok.SourceKey = TEXT("ZERO_SRC"); Ok.EffectiveCardId = TEXT("CARD_VIRTUAL"); Ok.TargetSeats = { 1 };
		uint64 RootId = 0ULL;
		TestTrue(TEXT("零底牌提交后 C02 挂起"), K.TrySetPlayIntentWithPayment(Ok, Err) && K.TryCommitPlayIntent(0, RootId, Err) && K.HasOpenRequest());
		uint64 SrcId = 0ULL;
		for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == TEXT("ZERO_SRC")) { SrcId = Inst.SourceInstanceId; break; }
		}
		TestTrue(TEXT("挂起期间禁用来源"), K.TestOnly_AddDisableToken(SrcId, TEXT("OFF"), Err));
		TestTrue(TEXT("确认 C02"), HeroKillM3Round3Tests::ConfirmOpen(K, Err));
		TestEqual(TEXT("来源禁用后无 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 0);
	}
	{
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("只读来源真值局开局"), K.TryStart(HeroKillM3Round3Tests::MakeCfg(4309ULL), Err));
		FHKPaymentPrecheckInput Fake;
		Fake.ActorSeat = 0; Fake.SourceKey = TEXT("NOT_REGISTERED"); Fake.EffectiveCardId = TEXT("CARD_VIRTUAL"); Fake.TargetSeats = { 1 };
		Fake.AllowedZeroBackingSourceKeys = { TEXT("NOT_REGISTERED") };
		TestFalse(TEXT("公开只读查询忽略伪造来源白名单"), K.RunPaymentPrecheck(Fake).bValid);
	}

	return true;
}

#endif
