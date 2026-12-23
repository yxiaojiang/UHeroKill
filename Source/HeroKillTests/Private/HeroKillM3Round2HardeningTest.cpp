// 版权与工程归属：HeroKill
// 职责：覆盖 REVIEW 第 2 轮 M3-R1-01～05 常规挂起续点、根预算累计、令牌门禁、逻辑事实预检与基础出牌资格反例。
// 依赖：AutomationTest、HKTurnPhaseKernel.h。
// 生命周期边界：纯内存无头测试，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "Kernel/HKTurnPhaseKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM3Round2Tests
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
		Cfg.Deck.DeckId = TEXT("DECK_M3_R2");
		Cfg.Deck.Name = TEXT("M3 第 2 轮整改牌表");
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM3Round2ResumeBudgetAndPlayGateTest, "HeroKill.M3.Hardening.Round2ResumeBudgetPlayAndFactGates", HeroKillM3Round2Tests::Flags)
bool FHeroKillM3Round2ResumeBudgetAndPlayGateTest::RunTest(const FString& Parameters)
{
	FString Err;

	// R1-01: D04 挂起期间零摸牌，恢复后才写牌
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4201ULL);
		Cfg.HookBehaviors.Add(HeroKillM3Round2Tests::MakeConfirmHook(0, TEXT("D04_HOLD"), EHKAtomicMoment::D04));
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("D04 挂起局开局"), K.TryStart(Cfg, Err));
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		FHKDrawWriteInput DrawIn; DrawIn.ActorSeat = 0; DrawIn.BeneficiarySeat = 0; DrawIn.RequestedCount = 1; DrawIn.Reason = EHKCardMoveReason::ExtraDraw;
		FHKCardMoveWriteResult DrawRes;
		TestTrue(TEXT("D04 发布后挂起"), K.TryCommitDraw(DrawIn, DrawRes, Err) && K.HasOpenRequest());
		TestEqual(TEXT("D04 挂起期间手牌不变"), K.GetZones().GetHandCards(0).Num(), HandBefore);
		TestEqual(TEXT("D04 挂起期间无 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestTrue(TEXT("确认 D04 后恢复摸牌"), HeroKillM3Round2Tests::ConfirmOpen(K, Err));
		TestEqual(TEXT("恢复后摸 1 张"), K.GetZones().GetHandCards(0).Num(), HandBefore + 1);
		TestEqual(TEXT("恢复后 D05 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::D05), 1);
	}

	// R1-01: C02 挂起期间底牌仍在手，恢复后才入结算区
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4202ULL);
		Cfg.HookBehaviors.Add(HeroKillM3Round2Tests::MakeConfirmHook(0, TEXT("C02_HOLD"), EHKAtomicMoment::C02));
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("C02 挂起局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		const int32 CardId = K.GetZones().GetHandCards(0)[0];
		uint64 RootId = 0ULL;
		TestTrue(TEXT("设意图"), K.TrySetPlayIntent(0, { CardId }, { 1 }, TEXT("CARD_STRIKE"), Err));
		TestTrue(TEXT("提交后 C02 挂起"), K.TryCommitPlayIntent(0, RootId, Err) && K.HasOpenRequest());
		TestTrue(TEXT("C02 挂起底牌仍在手"), K.GetZones().GetHandCards(0).Contains(CardId));
		TestEqual(TEXT("C02 挂起无 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 0);
		TestTrue(TEXT("确认 C02"), HeroKillM3Round2Tests::ConfirmOpen(K, Err));
		TestEqual(TEXT("恢复后 C03 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
		TestFalse(TEXT("恢复后底牌离手"), K.GetZones().GetHandCards(0).Contains(CardId));
	}

	// R1-01: T14 挂起不得提前发 T05；G06 挂起不得提前开新轮
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4203ULL, 2, 2, 16, 1);
		Cfg.HandLimitOverride = 1;
		Cfg.HookBehaviors.Add(HeroKillM3Round2Tests::MakeConfirmHook(0, TEXT("T14_HOLD"), EHKAtomicMoment::T14));
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("T14 挂起局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("到弃牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryEndPlay(0, Err));
		const TArray<int32> Hand = K.GetZones().GetHandCards(0);
		const int32 T05BeforeDiscard = K.CountFactsByMoment(EHKAtomicMoment::T05);
		TestTrue(TEXT("超限弃牌触发 T14 挂起"), Hand.Num() >= 2 && K.TryDiscardForTurn(0, { Hand[0], Hand[1] }, Err));
		TestTrue(TEXT("T14 挂起"), K.HasOpenRequest());
		TestEqual(TEXT("T14 挂起仍在弃牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Discard);
		TestEqual(TEXT("T14 挂起未发新的 T05"), K.CountFactsByMoment(EHKAtomicMoment::T05), T05BeforeDiscard);
		TestTrue(TEXT("确认 T14"), HeroKillM3Round2Tests::ConfirmOpen(K, Err));
		TestEqual(TEXT("T14 结清后进入结束阶段"), K.GetPhase(), EHeroKillTurnPhase::End);
	}
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4204ULL, 2, 1, 16, 1);
		Cfg.HandLimitOverride = 10;
		Cfg.HookBehaviors.Add(HeroKillM3Round2Tests::MakeConfirmHook(0, TEXT("G06_HOLD"), EHKAtomicMoment::G06));
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("G06 挂起局开局"), K.TryStart(Cfg, Err));
		auto PassTurn = [&]()
		{
			return K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err)
				&& K.TryEndPlay(K.GetActiveSeat(), Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err);
		};
		TestTrue(TEXT("走完席 0"), PassTurn());
		TestTrue(TEXT("走完席 1 触发 G06 挂起"), PassTurn() && K.HasOpenRequest());
		TestEqual(TEXT("G06 挂起未开第 2 轮"), K.GetRoundNumber(), 1);
		TestEqual(TEXT("G06 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::G06), 1);
		TestTrue(TEXT("确认 G06"), HeroKillM3Round2Tests::ConfirmOpen(K, Err));
		TestEqual(TEXT("G06 结清后进入第 2 轮"), K.GetRoundNumber(), 2);
	}

	// R1-01: B132 按窗口归属清请求，而非仅按响应席
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4205ULL, 3, 1, 18, 1);
		Cfg.FirstActiveSeat = 1;
		Cfg.Seats[0].bIsHuman = false;
		Cfg.Seats[1].bIsHuman = false;
		FHKTurnHookBehavior OtherSeat = HeroKillM3Round2Tests::MakeConfirmHook(2, TEXT("OTHER_SEAT_T04"), EHKAtomicMoment::T04);
		OtherSeat.RequiredPhase = EHeroKillTurnPhase::Judgment;
		Cfg.HookBehaviors.Add(OtherSeat);
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("B132 他席响应局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("推进触发席 2 对 T04 确认"), K.TryAdvancePhase(Err) && K.HasOpenRequest());
		TestEqual(TEXT("死亡前应答席为 2"), K.GetOpenRequest().ResponderSeat, 2);
		TestTrue(TEXT("回合归属席 1 非终局死亡"), K.TryMarkSeatDead(1, Err));
		TestEqual(TEXT("B132 发出 T11"), K.CountFactsByMoment(EHKAtomicMoment::T11), 1);
		TestFalse(TEXT("死亡后不得残留席 2 旧确认请求"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 2);
		if (K.HasOpenRequest())
		{
			TestTrue(TEXT("结清死亡后窗口"), HeroKillM3Round2Tests::ConfirmOpen(K, Err));
		}
	}

	// R1-02: 顺次两弃同根累计；确认错令牌拒绝；自选序合法/非法载荷
	{
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("顺次预算局开局"), K.TryStart(HeroKillM3Round2Tests::MakeCfg(4206ULL, 2, 3, 16, 1), Err));
		TestTrue(TEXT("启动顺次弃 2"), K.TryStartSequentialDiscard(0, 1, 2, Err));
		const int32 UsedAfterStart = K.GetBudget().UsedCount;
		const FHKDecisionRequest Req1 = K.GetOpenRequest();
		TestTrue(TEXT("提交第一张"), K.SubmitDecision({ Req1.BattleId, Req1.RequestSeq, Req1.ResponderSeat, Req1.Kind, true, Req1.Options[0].OpaqueToken }, Err));
		const int32 UsedAfterFirst = K.GetBudget().UsedCount;
		TestTrue(TEXT("同根第一次弃牌后预算已累计"), UsedAfterFirst > UsedAfterStart);
		TestTrue(TEXT("第二笔选择仍开放"), K.HasOpenRequest());
		const FHKDecisionRequest Req2 = K.GetOpenRequest();
		TestTrue(TEXT("提交第二张"), K.SubmitDecision({ Req2.BattleId, Req2.RequestSeq, Req2.ResponderSeat, Req2.Kind, true, Req2.Options[0].OpaqueToken }, Err));
		TestTrue(TEXT("同根第二次弃牌继续累计不重置"), K.GetBudget().UsedCount > UsedAfterFirst);
	}
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4207ULL);
		FHKTurnHookBehavior Confirm = HeroKillM3Round2Tests::MakeConfirmHook(0, TEXT("TOKEN_CONFIRM"), EHKAtomicMoment::M08);
		Cfg.HookBehaviors.Add(Confirm);
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("确认令牌局开局"), K.TryStart(Cfg, Err));
		const int32 C0 = K.GetZones().GetHandCards(0)[0];
		FHKCardMoveWriteInput In; In.ActorSeat = 0; In.Reason = EHKCardMoveReason::DiscardEffect;
		FHeroKillCardMoveItem Item; Item.EntityCardId = C0; Item.FromLocation = FHeroKillCardLocation::MakeHand(0); Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		In.BatchRequest.Items.Add(Item);
		FHKCardMoveWriteResult Res;
		TestTrue(TEXT("弃牌弹出确认"), K.TryCommitMoveBatch(MoveTemp(In), Res, Err) && K.HasOpenRequest());
		const FHKDecisionRequest Req = K.GetOpenRequest();
		const int32 Used = K.GetBudget().UsedCount;
		const uint64 Seq = K.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("错误非零确认令牌拒绝"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, Req.Options[0].OpaqueToken + 99ULL }, Err));
		TestTrue(TEXT("错令牌后原请求保留"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == Req.RequestSeq);
		TestEqual(TEXT("错令牌预算不变"), K.GetBudget().UsedCount, Used);
		TestEqual(TEXT("错令牌牌区不变"), K.GetZones().GetLastMoveSeq(), Seq);
		TestTrue(TEXT("正确令牌通过"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, Req.Options[0].OpaqueToken }, Err));
	}
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4208ULL);
		FHKTurnHookBehavior A; A.Registration.OwnerSeat = 0; A.Registration.SkillId = TEXT("ORDER_A"); A.Registration.ListenMoment = EHKAtomicMoment::M08; A.Registration.Priority = 1;
		FHKTurnHookBehavior B; B.Registration.OwnerSeat = 0; B.Registration.SkillId = TEXT("ORDER_B"); B.Registration.ListenMoment = EHKAtomicMoment::M08; B.Registration.Priority = 1;
		Cfg.HookBehaviors = { A, B };
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("自选序局开局"), K.TryStart(Cfg, Err));
		const int32 C0 = K.GetZones().GetHandCards(0)[0];
		FHKCardMoveWriteInput In; In.ActorSeat = 0; In.Reason = EHKCardMoveReason::DiscardEffect;
		FHeroKillCardMoveItem Item; Item.EntityCardId = C0; Item.FromLocation = FHeroKillCardLocation::MakeHand(0); Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		In.BatchRequest.Items.Add(Item);
		FHKCardMoveWriteResult Res;
		TestTrue(TEXT("弃牌弹出选序"), K.TryCommitMoveBatch(MoveTemp(In), Res, Err) && K.HasOpenRequest());
		TestEqual(TEXT("请求种类为自选序"), K.GetOpenRequest().Kind, EHKRequestKind::SkillOrderChoice);
		const FHKDecisionRequest Req = K.GetOpenRequest();
		FHKTurnDecisionSubmission Bad{ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, 0ULL };
		Bad.OrderedInstanceIds = { 99991ULL, 99992ULL };
		TestFalse(TEXT("非法自选序拒绝"), K.SubmitDecision(Bad, Err));
		TestTrue(TEXT("非法自选序保留原请求"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == Req.RequestSeq);
		FHKTurnDecisionSubmission Ok = Bad;
		Ok.OrderedInstanceIds = { Req.Options[1].OpaqueToken, Req.Options[0].OpaqueToken };
		TestTrue(TEXT("令牌自选序闭环"), K.SubmitDecision(Ok, Err));
		TestEqual(TEXT("自选序后两项均执行"), K.GetExecutionLog().Num(), 2);
	}

	// R1-02: D04 必发监听在预算 1 时故障且零移牌
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4209ULL);
		FHKTurnHookBehavior D04Hook;
		D04Hook.Registration.OwnerSeat = 0; D04Hook.Registration.SkillId = TEXT("D04_MANDATORY");
		D04Hook.Registration.ListenMoment = EHKAtomicMoment::D04; D04Hook.Registration.bMandatory = true;
		D04Hook.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly;
		Cfg.HookBehaviors.Add(D04Hook);
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("D04 预算局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("预算设为 1"), K.TestOnly_SetMaxRootBudget(1, Err));
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		const uint64 SeqBefore = K.GetZones().GetLastMoveSeq();
		FHKDrawWriteInput DrawIn; DrawIn.ActorSeat = 0; DrawIn.BeneficiarySeat = 0; DrawIn.RequestedCount = 1; DrawIn.Reason = EHKCardMoveReason::ExtraDraw;
		FHKCardMoveWriteResult DrawRes;
		TestFalse(TEXT("D04 钩子耗尽预算"), K.TryCommitDraw(DrawIn, DrawRes, Err));
		TestEqual(TEXT("D04 故障后零摸牌"), K.GetZones().GetHandCards(0).Num(), HandBefore);
		TestEqual(TEXT("D04 故障后 MoveSeq 不变"), K.GetZones().GetLastMoveSeq(), SeqBefore);
		TestEqual(TEXT("D04 故障码 BudgetExceeded"), K.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
	}

	// R1-03: 物理批合法但逻辑底牌重复/不一致，写点前拒绝
	{
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("逻辑预检局开局"), K.TryStart(HeroKillM3Round2Tests::MakeCfg(4210ULL, 2, 2, 12, 1), Err));
		const int32 CardId = K.GetZones().GetHandCards(0)[0];
		const uint64 Seq = K.GetZones().GetLastMoveSeq();
		const int32 Facts = K.GetPublishedFacts().Num();
		FHKCardMoveWriteInput Dup; Dup.ActorSeat = 0; Dup.Reason = EHKCardMoveReason::UseCard; Dup.EventId = 77ULL; Dup.RootEventId = 77ULL;
		FHeroKillCardMoveItem Item; Item.EntityCardId = CardId; Item.FromLocation = FHeroKillCardLocation::MakeHand(0); Item.ToLocation = FHeroKillCardLocation::MakeSettlement(77ULL);
		Dup.BatchRequest.Items.Add(Item);
		FHKLogicalCardMeta Meta; Meta.LogicalCardId = 77ULL; Meta.EffectiveCardId = TEXT("CARD_STRIKE"); Meta.OrderedBackingCardIds = { CardId, CardId };
		Dup.LogicalCard = Meta;
		FHKCardMoveWriteResult Res;
		TestFalse(TEXT("重复逻辑底牌拒绝"), K.TryCommitMoveBatch(MoveTemp(Dup), Res, Err));
		TestEqual(TEXT("重复逻辑底牌零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
		TestEqual(TEXT("重复逻辑底牌零事实"), K.GetPublishedFacts().Num(), Facts);
		TestTrue(TEXT("底牌仍在手"), K.GetZones().GetHandCards(0).Contains(CardId));

		FHKCardMoveWriteInput Mis; Mis.ActorSeat = 0; Mis.Reason = EHKCardMoveReason::UseCard; Mis.EventId = 78ULL; Mis.RootEventId = 78ULL;
		Mis.BatchRequest.Items.Add(Item);
		FHKLogicalCardMeta MisMeta; MisMeta.LogicalCardId = 78ULL; MisMeta.EffectiveCardId = TEXT("CARD_STRIKE"); MisMeta.OrderedBackingCardIds = { CardId + 99 };
		Mis.LogicalCard = MisMeta;
		TestFalse(TEXT("逻辑/实体不一致拒绝"), K.TryCommitMoveBatch(MoveTemp(Mis), Res, Err));
		TestEqual(TEXT("不一致零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
	}

	// R1-04: 基础入口两连杀、跨距、缺目标、无效/禁用/合法零底牌来源
	{
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("基础杀局开局"), K.TryStart(HeroKillM3Round2Tests::MakeCfg(4211ULL, 2, 3, 16, 1), Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		const int32 S1 = K.GetZones().GetHandCards(0)[0];
		const int32 S2 = K.GetZones().GetHandCards(0)[1];
		uint64 Root1 = 0ULL;
		TestTrue(TEXT("基础入口第 1 杀"), K.TrySetPlayIntent(0, { S1 }, { 1 }, TEXT("CARD_STRIKE"), Err) && K.TryCommitPlayIntent(0, Root1, Err));
		TestEqual(TEXT("基础入口递增杀计数"), K.GetStrikesUsedThisTurn(), 1);
		TestTrue(TEXT("收尾第 1 杀"), K.TryFinishPlayEvent(Root1, Err));
		TestTrue(TEXT("设第 2 杀意图"), K.TrySetPlayIntent(0, { S2 }, { 1 }, TEXT("CARD_STRIKE"), Err));
		uint64 Root2 = 0ULL;
		const uint64 Seq = K.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("基础入口第 2 杀被次数拒绝"), K.TryCommitPlayIntent(0, Root2, Err));
		TestEqual(TEXT("第 2 杀零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
		TestTrue(TEXT("取消第 2 杀"), K.TryCancelPlayIntent(0, Err));
		TestTrue(TEXT("非杀缺目标仍允许记录意图"), K.TrySetPlayIntent(0, { S2 }, {}, TEXT("CARD_TRICK"), Err));
		TestTrue(TEXT("取消非杀意图"), K.TryCancelPlayIntent(0, Err));
	}
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4212ULL, 7, 1, 20, 1);
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("七席基础杀局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		const int32 Strike = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("设跨距杀意图"), K.TrySetPlayIntent(0, { Strike }, { 3 }, TEXT("CARD_STRIKE"), Err));
		uint64 Root = 0ULL;
		TestFalse(TEXT("基础入口跨距拒绝"), K.TryCommitPlayIntent(0, Root, Err));
		TestTrue(TEXT("取消跨距意图"), K.TryCancelPlayIntent(0, Err));
		TestTrue(TEXT("缺目标杀意图可设置但提交拒绝"), K.TrySetPlayIntent(0, { Strike }, {}, TEXT("CARD_STRIKE"), Err));
		TestFalse(TEXT("缺目标杀提交拒绝"), K.TryCommitPlayIntent(0, Root, Err));
	}
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4213ULL);
		FHKTurnHookBehavior Src;
		Src.Registration.OwnerSeat = 0; Src.Registration.SkillId = TEXT("ZERO_SRC");
		Src.Registration.ListenMoment = EHKAtomicMoment::T04;
		Src.bAllowZeroBacking = true;
		Cfg.HookBehaviors.Add(Src);
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("零底牌来源局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		FHKPlayIntentDraft Bad; Bad.ActorSeat = 0; Bad.SourceKey = TEXT("NOT_A_SOURCE"); Bad.EffectiveCardId = TEXT("CARD_VIRTUAL"); Bad.TargetSeats = { 1 };
		TestFalse(TEXT("任意非空无效来源拒绝"), K.TrySetPlayIntentWithPayment(Bad, Err));
		const uint64 SrcId = K.GetRegistry().GetAllInstances()[0].SourceInstanceId;
		TestTrue(TEXT("禁用来源"), K.TestOnly_AddDisableToken(SrcId, TEXT("OFF"), Err));
		FHKPlayIntentDraft Dis = Bad; Dis.SourceKey = TEXT("ZERO_SRC");
		TestFalse(TEXT("禁用来源拒绝"), K.TrySetPlayIntentWithPayment(Dis, Err));
	}
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3Round2Tests::MakeCfg(4214ULL);
		FHKTurnHookBehavior Src;
		Src.Registration.OwnerSeat = 0; Src.Registration.SkillId = TEXT("ZERO_SRC");
		Src.Registration.ListenMoment = EHKAtomicMoment::T04;
		Src.bAllowZeroBacking = true;
		Cfg.HookBehaviors.Add(Src);
		FHKTurnPhaseKernel K;
		TestTrue(TEXT("合法零底牌局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		FHKPlayIntentDraft Ok; Ok.ActorSeat = 0; Ok.SourceKey = TEXT("ZERO_SRC"); Ok.EffectiveCardId = TEXT("CARD_VIRTUAL"); Ok.TargetSeats = { 1 };
		uint64 Root = 0ULL;
		TestTrue(TEXT("合法零底牌提交"), K.TrySetPlayIntentWithPayment(Ok, Err) && K.TryCommitPlayIntent(0, Root, Err));
		TestEqual(TEXT("零底牌 C03 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
	}

	return true;
}

#endif
