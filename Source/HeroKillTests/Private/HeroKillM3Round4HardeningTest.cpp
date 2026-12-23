// 版权与工程归属：HeroKill
// 职责：覆盖 REVIEW 第 4 轮剩余三项 P1 反例与正例：多层 D04 与 C02 子窗恢复时序（M3-R1-01）、真实 C03 子摸与子移牌同根/父号贯穿（M3-R1-02）、使用牌结算区事件归属锁定（M3-R1-03）。
// 依赖：AutomationTest、HKTurnPhaseKernel.h。
// 生命周期边界：纯内存无头测试，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "Kernel/HKTurnPhaseKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM3Round4Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHKTurnKernelStartConfig MakeCfg(uint64 Id, int32 Opening = 2, int32 DeckCards = 24, int32 BaseDraw = 1)
	{
		FHKTurnKernelStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.BaseDrawPerTurn = BaseDraw;
		Cfg.Deck.DeckId = TEXT("DECK_M3_R4");
		Cfg.Deck.Name = TEXT("M3 第 4 轮整改牌表");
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

	bool ConfirmOpen(FHKTurnPhaseKernel& K, FString& Err)
	{
		const FHKDecisionRequest Req = K.GetOpenRequest();
		return K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, 0ULL }, Err);
	}

	FHKTurnHookBehavior MakeDrawHook(const TCHAR* Name, EHKAtomicMoment Moment, int32 Priority)
	{
		FHKTurnHookBehavior H;
		H.Registration.OwnerSeat = 0;
		H.Registration.SkillId = Name;
		H.Registration.ListenMoment = Moment;
		H.Registration.Priority = Priority;
		H.Registration.bMandatory = true;
		H.Registration.LimitPerTurn = 1;
		H.ActionKind = EHKTurnHookActionKind::ExtraDrawCards;
		H.IntParam = 1;
		H.bAskConfirm = false;
		return H;
	}

	FHKTurnHookBehavior MakeHoldHook(const TCHAR* Name, EHKAtomicMoment Moment, int32 Priority)
	{
		FHKTurnHookBehavior H;
		H.Registration.OwnerSeat = 0;
		H.Registration.SkillId = Name;
		H.Registration.ListenMoment = Moment;
		H.Registration.Priority = Priority;
		H.Registration.bMandatory = false;
		H.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly;
		H.bAskConfirm = true;
		return H;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM3Round4NestedChildRootAndSettlementTest, "HeroKill.M3.Hardening.Round4NestedChildRootAndSettlementGates", HeroKillM3Round4Tests::Flags)
bool FHeroKillM3Round4NestedChildRootAndSettlementTest::RunTest(const FString& Parameters)
{
	FString Err;

	// M3-R1-01（1）：多层 D04 嵌套挂起，确认子 D04 后父窗仍开时只能完成子摸，确认父窗后才发布第二批 D05
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round4Tests::MakeCfg(4401ULL);
		Cfg.HookBehaviors = {
			HeroKillM3Round4Tests::MakeDrawHook(TEXT("EXTRA"), EHKAtomicMoment::D04, 10),
			HeroKillM3Round4Tests::MakeHoldHook(TEXT("HOLD"), EHKAtomicMoment::D04, 1)
		};
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("多层 D04 局开局"), K.TryStart(Cfg, Err));
		const int32 Before = K.GetZones().GetHandCards(0).Num();

		FHKDrawWriteInput In;
		In.ActorSeat = 0;
		In.BeneficiarySeat = 0;
		In.RequestedCount = 1;
		In.Reason = EHKCardMoveReason::ExtraDraw;
		FHKCardMoveWriteResult Res;
		TestTrue(TEXT("父摸触发子摸确认挂起"), K.TryCommitDraw(In, Res, Err) && K.HasOpenRequest());
		TestEqual(TEXT("确认子摸前尚未移牌"), K.GetZones().GetHandCards(0).Num(), Before);
		TestEqual(TEXT("确认子摸前无 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);

		TestTrue(TEXT("确认子摸后父 D04 仍待确认"), HeroKillM3Round4Tests::ConfirmOpen(K, Err) && K.HasOpenRequest());
		TestEqual(TEXT("父 D04 挂起时仅子摸完成"), K.GetZones().GetHandCards(0).Num(), Before + 1);
		TestEqual(TEXT("父 D04 挂起时仅有一批 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 1);

		TestTrue(TEXT("确认父 D04"), HeroKillM3Round4Tests::ConfirmOpen(K, Err));
		TestFalse(TEXT("父 D04 结清后无挂起请求"), K.HasOpenRequest());
		TestEqual(TEXT("两笔摸牌完整结清"), K.GetZones().GetHandCards(0).Num(), Before + 2);
		TestEqual(TEXT("父摸结清后发布第二批 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 2);
	}

	// M3-R1-01（2）：C02 含子摸确认窗及自身确认窗，子窗结清后父 C02 未确认前不得提前提交 C03
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round4Tests::MakeCfg(4402ULL, 2, 24, 1);
		Cfg.HookBehaviors = {
			HeroKillM3Round4Tests::MakeDrawHook(TEXT("C02_EXTRA"), EHKAtomicMoment::C02, 10),
			HeroKillM3Round4Tests::MakeHoldHook(TEXT("C02_HOLD"), EHKAtomicMoment::C02, 1),
			HeroKillM3Round4Tests::MakeHoldHook(TEXT("D04_HOLD"), EHKAtomicMoment::D04, 1)
		};
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("C02 子窗局开局"), K.TryStart(Cfg, Err));
		// 进入出牌阶段（摸牌阶段会触发一次 D04_HOLD，确认后进入出牌阶段）
		TestTrue(TEXT("到准备/判定/摸牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		TestTrue(TEXT("确认正常摸牌 D04"), !K.HasOpenRequest() || HeroKillM3Round4Tests::ConfirmOpen(K, Err));
		TestTrue(TEXT("进入出牌阶段"), K.TryAdvancePhase(Err));

		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		const int32 StrikeCard = K.GetZones().GetHandCards(0)[0];
		const int32 D05Before = K.CountFactsByMoment(EHKAtomicMoment::D05);
		uint64 Root = 0ULL;
		TestTrue(TEXT("出牌触发 C02 子摸 D04 挂起"),
			K.TrySetPlayIntent(0, { StrikeCard }, { 1 }, TEXT("CARD_STRIKE"), Err)
			&& K.TryCommitPlayIntent(0, Root, Err)
			&& K.HasOpenRequest());
		TestEqual(TEXT("子 D04 确认前无 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 0);
		TestTrue(TEXT("子 D04 确认前底牌仍在手"), K.GetZones().GetHandCards(0).Contains(StrikeCard));

		TestTrue(TEXT("确认子 D04 后 C02 自身仍待确认"), HeroKillM3Round4Tests::ConfirmOpen(K, Err) && K.HasOpenRequest());
		TestEqual(TEXT("子摸已完成 +1 手牌"), K.GetZones().GetHandCards(0).Num(), HandBefore + 1);
		TestEqual(TEXT("子摸发布 1 批 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), D05Before + 1);
		TestEqual(TEXT("父 C02 未确认前不得提前发布 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 0);
		TestTrue(TEXT("父 C02 未确认前底牌仍在手"), K.GetZones().GetHandCards(0).Contains(StrikeCard));

		TestTrue(TEXT("确认父 C02 后正式提交"), HeroKillM3Round4Tests::ConfirmOpen(K, Err));
		TestFalse(TEXT("C02 结清后无挂起请求"), K.HasOpenRequest());
		TestEqual(TEXT("父 C02 确认后发布 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
		const uint64 CommittedRoot = K.GetLastCommittedPlayRootEventId();
		TestTrue(TEXT("底牌进入对应根结算区"), K.GetZones().GetSettlementCardsByEvent(CommittedRoot).Contains(StrikeCard));
		TestTrue(TEXT("收尾成功"), K.TryFinishPlayEvent(CommittedRoot, Err));
	}

	// M3-R1-02（1）：真实 C03 触发额外摸，D04/D05/C02/C03/收尾事实同根且父事件号可追溯，预算连续累计
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round4Tests::MakeCfg(4403ULL);
		Cfg.HookBehaviors.Add(HeroKillM3Round4Tests::MakeDrawHook(TEXT("C03_EXTRA"), EHKAtomicMoment::C03, 10));
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("C03 子摸局开局并到出牌"),
			K.TryStart(Cfg, Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		uint64 Root = 0ULL;
		TestTrue(TEXT("正常出牌触发额外摸"),
			K.TrySetPlayIntent(0, { K.GetZones().GetHandCards(0)[0] }, { 1 }, TEXT("CARD_STRIKE"), Err)
			&& K.TryCommitPlayIntent(0, Root, Err));

		TestEqual(TEXT("诊断 ActiveRootEventId 与业务根一致"), K.GetBudget().ActiveRootEventId, Root);
		const int32 BudgetBeforeFinish = K.GetBudget().UsedCount;
		TestTrue(TEXT("出牌+移牌+钩子+子摸累计预算 >= 4"), BudgetBeforeFinish >= 4);

		bool bFoundD04 = false;
		bool bFoundD05 = false;
		for (const FHKAtomicFactRecord& Fact : K.GetPublishedFacts())
		{
			if (Fact.Moment == EHKAtomicMoment::C02 || Fact.Moment == EHKAtomicMoment::C03)
			{
				TestEqual(TEXT("C02/C03 归属同一业务根"), Fact.RootEventId, Root);
			}
			if (Fact.Moment == EHKAtomicMoment::D04 && Fact.ReasonTag == TEXT("ExtraDraw"))
			{
				bFoundD04 = true;
				TestEqual(TEXT("子摸 D04 同根"), Fact.RootEventId, Root);
				TestEqual(TEXT("子摸 D04 父号为 C03"), Fact.ParentEventId, Root);
			}
			if (Fact.Moment == EHKAtomicMoment::D05 && Fact.ReasonTag == TEXT("ExtraDraw"))
			{
				bFoundD05 = true;
				TestEqual(TEXT("子摸 D05 同根"), Fact.RootEventId, Root);
				TestEqual(TEXT("子摸 D05 父号为 C03"), Fact.ParentEventId, Root);
			}
		}
		TestTrue(TEXT("找到 C03 子摸 D04"), bFoundD04);
		TestTrue(TEXT("找到 C03 子摸 D05"), bFoundD05);
		TestTrue(TEXT("同根收尾成功"), K.TryFinishPlayEvent(Root, Err));
		TestEqual(TEXT("收尾在同一根预算内累计 +1"), K.GetBudget().UsedCount, BudgetBeforeFinish + 1);
	}

	// M3-R1-02（2）：同根子移牌正例（弃牌触发 M08 争抢，子 StealTake 事实与父弃牌同根且父号正确）
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round4Tests::MakeCfg(4404ULL);
		FHKTurnHookBehavior Claim;
		Claim.Registration.OwnerSeat = 1;
		Claim.Registration.SkillId = TEXT("CLAIM_ON_M08");
		Claim.Registration.ListenMoment = EHKAtomicMoment::M08;
		Claim.Registration.bMandatory = true;
		Claim.Registration.LimitPerTurn = 1;
		Claim.ActionKind = EHKTurnHookActionKind::ClaimDiscardedCard;
		Cfg.HookBehaviors.Add(Claim);

		FHKTurnPhaseKernel K;
		TestTrue(TEXT("同根子移牌局开局"), K.TryStart(Cfg, Err));
		const int32 Card0 = K.GetZones().GetHandCards(0)[0];
		FHKCardMoveWriteInput DiscIn;
		DiscIn.ActorSeat = 0;
		DiscIn.EventId = 500ULL;
		DiscIn.RootEventId = 500ULL;
		DiscIn.Reason = EHKCardMoveReason::DiscardEffect;
		DiscIn.ReasonTag = TEXT("RootDiscard");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = Card0;
		Item.FromLocation = FHeroKillCardLocation::MakeHand(0);
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		DiscIn.BatchRequest.Items.Add(Item);

		FHKCardMoveWriteResult DiscRes;
		TestTrue(TEXT("弃牌并触发同根子移牌争抢"), K.TryCommitMoveBatch(MoveTemp(DiscIn), DiscRes, Err));
		TestTrue(TEXT("席 1 已抢得弃牌"), K.GetZones().GetHandCards(1).Contains(Card0));

		bool bFoundChildMove = false;
		for (const FHKAtomicFactRecord& Fact : K.GetPublishedFacts())
		{
			if (Fact.Moment == EHKAtomicMoment::M02 && Fact.ReasonTag == TEXT("ClaimDiscard"))
			{
				bFoundChildMove = true;
				TestEqual(TEXT("子移牌归属父弃牌根号"), Fact.RootEventId, 500ULL);
				TestEqual(TEXT("子移牌父事件号为发起弃牌事件"), Fact.ParentEventId, 500ULL);
			}
		}
		TestTrue(TEXT("找到同根子移牌事实"), bFoundChildMove);
	}

	// M3-R1-03：使用牌结算区事件归属锁定（88->89 反例、同事件 88->88 正例、整批两底+另列费用正例）
	{
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("结算归属局开局"), K.TryStart(HeroKillM3Round4Tests::MakeCfg(4405ULL, 4, 24, 1), Err));
		const TArray<int32> Hand = K.GetZones().GetHandCards(0);
		const uint64 SeqBefore = K.GetZones().GetLastMoveSeq();
		const int32 FactsBefore = K.GetPublishedFacts().Num();

		// 反例：事件 88 底牌试图移入事件 89 结算区 -> 零写零事实拒绝
		FHKCardMoveWriteInput WrongSettle;
		WrongSettle.ActorSeat = 0;
		WrongSettle.EventId = 88ULL;
		WrongSettle.RootEventId = 88ULL;
		WrongSettle.Reason = EHKCardMoveReason::UseCard;
		FHeroKillCardMoveItem BadItem;
		BadItem.EntityCardId = Hand[0];
		BadItem.FromLocation = FHeroKillCardLocation::MakeHand(0);
		BadItem.ToLocation = FHeroKillCardLocation::MakeSettlement(89ULL);
		WrongSettle.BatchRequest.Items.Add(BadItem);
		FHKLogicalCardMeta BadMeta;
		BadMeta.LogicalCardId = 88ULL;
		BadMeta.EffectiveCardId = TEXT("CARD_STRIKE");
		BadMeta.OrderedBackingCardIds = { Hand[0] };
		WrongSettle.LogicalCard = BadMeta;
		FHKCardMoveWriteResult Res;
		TestFalse(TEXT("88->89 跨事件结算区拒绝"), K.TryCommitMoveBatch(MoveTemp(WrongSettle), Res, Err));
		TestEqual(TEXT("88->89 拒绝零 MoveSeq 变化"), K.GetZones().GetLastMoveSeq(), SeqBefore);
		TestEqual(TEXT("88->89 拒绝零事实变化"), K.GetPublishedFacts().Num(), FactsBefore);
		TestTrue(TEXT("88->89 拒绝后底牌仍在手"), K.GetZones().GetHandCards(0).Contains(Hand[0]));

		// 正例 1：事件 88 底牌移入事件 88 结算区
		FHKCardMoveWriteInput SameSettle;
		SameSettle.ActorSeat = 0;
		SameSettle.EventId = 88ULL;
		SameSettle.RootEventId = 88ULL;
		SameSettle.Reason = EHKCardMoveReason::UseCard;
		FHeroKillCardMoveItem GoodItem;
		GoodItem.EntityCardId = Hand[0];
		GoodItem.FromLocation = FHeroKillCardLocation::MakeHand(0);
		GoodItem.ToLocation = FHeroKillCardLocation::MakeSettlement(88ULL);
		SameSettle.BatchRequest.Items.Add(GoodItem);
		SameSettle.LogicalCard = BadMeta;
		TestTrue(TEXT("88->88 同事件结算区成功"), K.TryCommitMoveBatch(MoveTemp(SameSettle), Res, Err));
		TestTrue(TEXT("底牌归属事件 88 结算区"), K.GetZones().GetSettlementCardsByEvent(88ULL).Contains(Hand[0]));

		// 正例 2：整批两底牌入事件 90 结算区 + 1 张另列费用入弃牌堆
		FHKCardMoveWriteInput TwoBackPlusCost;
		TwoBackPlusCost.ActorSeat = 0;
		TwoBackPlusCost.EventId = 90ULL;
		TwoBackPlusCost.RootEventId = 90ULL;
		TwoBackPlusCost.Reason = EHKCardMoveReason::UseCard;
		FHeroKillCardMoveItem B0; B0.EntityCardId = Hand[1]; B0.FromLocation = FHeroKillCardLocation::MakeHand(0); B0.ToLocation = FHeroKillCardLocation::MakeSettlement(90ULL);
		FHeroKillCardMoveItem B1; B1.EntityCardId = Hand[2]; B1.FromLocation = FHeroKillCardLocation::MakeHand(0); B1.ToLocation = FHeroKillCardLocation::MakeSettlement(90ULL);
		FHeroKillCardMoveItem C0; C0.EntityCardId = Hand[3]; C0.FromLocation = FHeroKillCardLocation::MakeHand(0); C0.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		TwoBackPlusCost.BatchRequest.Items = { B0, B1, C0 };
		FHKLogicalCardMeta Meta90;
		Meta90.LogicalCardId = 90ULL;
		Meta90.EffectiveCardId = TEXT("CARD_STRIKE");
		Meta90.bIsConversion = true;
		Meta90.OrderedBackingCardIds = { Hand[1], Hand[2] };
		TwoBackPlusCost.LogicalCard = Meta90;
		TestTrue(TEXT("两底入同事件结算区+另列费用入弃牌堆成功"), K.TryCommitMoveBatch(MoveTemp(TwoBackPlusCost), Res, Err));
		TestEqual(TEXT("事件 90 结算区恰有两张底牌"), K.GetZones().GetSettlementCardsByEvent(90ULL).Num(), 2);
		TestTrue(TEXT("另列费用已入弃牌堆"), K.GetZones().GetDiscardPile().Contains(Hand[3]));
	}

	return true;
}

#endif
