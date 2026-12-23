// 版权与工程归属：HeroKill
// 职责：实现 D04/C02 前置窗结清后的摸牌与出牌写点续跑，以及弃牌/阶段业务在子树结束后的显式恢复。
// 依赖：HKTurnPhaseKernel.h 与 UE Core。
// 生命周期边界：纯 C++ 续点单元，归属 FHKTurnPhaseKernel，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKTurnPhaseKernel.h"

bool FHKTurnPhaseKernel::FinishDrawWrite(FHKCardMoveWriteResult& OutResult, FString& OutError)
{
	OutError.Reset();
	if (PendingDrawStack.IsEmpty())
	{
		OutError = TEXT("当前没有待完成的摸牌写点。");
		return false;
	}
	if (MatchEndKind != EHKMatchEndKind::InProgress)
	{
		OutError = FaultInfo.Reason;
		PendingDrawStack.Reset();
		return false;
	}

	const FPendingDrawCommit Pending = PendingDrawStack.Last();
	PendingDrawStack.Pop();
	const FHKDrawWriteInput Input = Pending.Input;
	const bool bCountTurnDraw = Pending.bCountTurnDraw;

	OutResult = FHKCardMoveWritePoint::CommitDraw(Zones, Rng, NextFactId, Input);
	LastCompletedDrawResult = OutResult;
	if (!OutResult.bSuccess)
	{
		OutError = OutResult.ErrorReason;
		LastCompletedDrawError = OutError;
		CloseRootBudgetIfIdle();
		return false;
	}
	LastCompletedDrawError.Reset();
	if (!OutResult.DrawnEntityIds.IsEmpty())
	{
		bAnyProgressThisRound = true;
	}
	if (bCountTurnDraw && Players.IsValidIndex(Input.ActorSeat))
	{
		++Players[Input.ActorSeat].PerTurnCounter;
	}
	if (!OutResult.Projections.IsEmpty())
	{
		RecordAndDispatchFactPackage(OutResult.Projections, Input.EventId, false);
	}
	CloseRootBudgetIfIdle();
	return MatchEndKind != EHKMatchEndKind::Faulted;
}

bool FHKTurnPhaseKernel::FinishPlayCommit(int32 Seat, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	OutError.Reset();
	const uint64 RootId = PendingPlay.RootEventId;
	PendingPlay = FPendingPlayCommit();
	bLastPlayCommitSuccess = false;
	LastPlayCommitError.Reset();
	if (!PlayIntent.bActive || PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("无已确认的活动出牌意图，拒绝提交。");
		LastPlayCommitError = OutError;
		CloseRootBudgetIfIdle();
		return false;
	}
	if (MatchEndKind != EHKMatchEndKind::InProgress)
	{
		OutError = FaultInfo.Reason;
		LastPlayCommitError = OutError;
		return false;
	}
	if (RootId == 0ULL)
	{
		OutError = TEXT("出牌根事件号尚未分配。");
		LastPlayCommitError = OutError;
		CloseRootBudgetIfIdle();
		return false;
	}

	NormalizePlayIntentRules(PlayIntent);
	FHKPaymentPrecheckInput RecheckIn;
	BuildPlayPrecheckInput(Seat, RecheckIn);
	const FHKPaymentPrecheckResult RecheckRes = RunPaymentPrecheck(RecheckIn);
	if (!RecheckRes.bValid)
	{
		PlayIntent = FHKPlayIntentDraft();
		OutError = RecheckRes.RejectReason;
		LastPlayCommitError = OutError;
		CloseRootBudgetIfIdle();
		return false;
	}
	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = RootId;
	MoveIn.ParentEventId = 0ULL;
	MoveIn.EventId = RootId;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = Seat;
	MoveIn.TurnOwnerSeat = ActiveSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard;
	MoveIn.ReasonTag = TEXT("PlayCardUse");
	MoveIn.BatchRequest.BatchEventId = RootId;
	MoveIn.BatchRequest.ReasonTag = TEXT("PlayCardUse");

	for (const int32 CardId : PlayIntent.BackingCardIds)
	{
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardId);
		if (Card == nullptr)
		{
			OutError = TEXT("出牌底牌已失效。");
			return false;
		}
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = Card->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeSettlement(RootId);
		MoveIn.BatchRequest.Items.Add(Item);
	}
	for (const int32 CostId : PlayIntent.CostCardIds)
	{
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CostId);
		if (Card == nullptr)
		{
			OutError = TEXT("出牌费用牌已失效。");
			return false;
		}
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CostId;
		Item.FromLocation = Card->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveIn.BatchRequest.Items.Add(Item);
	}

	FHKLogicalCardMeta Meta;
	Meta.LogicalCardId = RootId;
	Meta.EffectiveCardId = PlayIntent.EffectiveCardId;
	Meta.SourceKey = PlayIntent.SourceKey;
	Meta.bIsZeroBacking = PlayIntent.BackingCardIds.IsEmpty();
	Meta.OrderedBackingCardIds = PlayIntent.BackingCardIds;
	MoveIn.LogicalCard = Meta;

	const bool bCommittedStrike = PlayIntent.bIsStrikeIntent;
	ActivePlayEventIds.Add(RootId);
	FHKCardMoveWriteResult MoveRes;
	if (!TryCommitMoveBatch(MoveTemp(MoveIn), MoveRes, OutError))
	{
		ActivePlayEventIds.Remove(RootId);
		LastPlayCommitError = OutError;
		CloseRootBudgetIfIdle();
		return false;
	}

	if (bCommittedStrike)
	{
		++StrikesUsedThisTurn;
	}
	PlayIntent = FHKPlayIntentDraft();
	LastCommittedPlayRootEventId = RootId;
	LastCommittedPlayParentEventId = 0ULL;
	for (const FHKAtomicFactRecord& Fact : PublishedFacts)
	{
		if (Fact.Moment == EHKAtomicMoment::C03 && Fact.RootEventId == RootId)
		{
			LastCommittedPlayParentEventId = Fact.ParentEventId;
			break;
		}
	}
	OutRootEventId = RootId;
	bLastPlayCommitSuccess = true;
	bAnyProgressThisRound = true;
	CloseRootBudgetIfIdle();
	return true;
}

bool FHKTurnPhaseKernel::TryFinishPlayEvent(uint64 RootEventId, FString& OutError)
{
	OutError.Reset();
	if (!ActivePlayEventIds.Contains(RootEventId))
	{
		OutError = TEXT("指定出牌根事件不存在或已结清。");
		return false;
	}
	if (HasBlockingWindow() || PendingPlay.bActive || !PendingDrawStack.IsEmpty())
	{
		OutError = TEXT("出牌根所属窗口或子树尚未结清，禁止提前收尾。");
		return false;
	}

	const TArray<int32> RemainingSettlement = Zones.GetSettlementCardsByEvent(RootEventId);
	if (RemainingSettlement.IsEmpty())
	{
		SettlementSkipNotes.Add(FString::Printf(TEXT("事件 %llu 底牌已离结算区，跳过默认弃置。"), RootEventId));
	}
	else
	{
		FHKCardMoveWriteInput FinishIn;
		FinishIn.BattleId = BattleId;
		FinishIn.RootEventId = RootEventId;
		FinishIn.ParentEventId = RootEventId;
		FinishIn.EventId = NextEventId++;
		FinishIn.BusinessBatchId = NextBatchId++;
		FinishIn.CommitSeq = NextCommitSeq++;
		FinishIn.ActorSeat = ActiveSeat;
		FinishIn.TurnOwnerSeat = ActiveSeat;
		FinishIn.Reason = EHKCardMoveReason::SettlementFinish;
		FinishIn.ReasonTag = TEXT("SettlementFinish");
		FinishIn.BatchRequest.BatchEventId = FinishIn.EventId;
		FinishIn.BatchRequest.ReasonTag = TEXT("SettlementFinish");
		for (const int32 CardId : RemainingSettlement)
		{
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = CardId;
			Item.FromLocation = FHeroKillCardLocation::MakeSettlement(RootEventId);
			Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			FinishIn.BatchRequest.Items.Add(Item);
		}
		FHKCardMoveWriteResult FinishRes;
		if (!TryCommitMoveBatch(MoveTemp(FinishIn), FinishRes, OutError))
		{
			return false;
		}
	}

	ActivePlayEventIds.Remove(RootEventId);
	CloseRootBudgetIfIdle();
	return true;
}

void FHKTurnPhaseKernel::TryCompletePendingBusiness()
{
	if (MatchEndKind != EHKMatchEndKind::InProgress || OpenRequest.bOpen)
	{
		return;
	}

	while (!PendingDrawStack.IsEmpty()
		&& PendingDrawStack.Last().BeforeEventId != 0ULL
		&& !IsFactWindowStillOpen(PendingDrawStack.Last().BeforeEventId))
	{
		FHKCardMoveWriteResult DrawRes;
		FString DrawErr;
		FinishDrawWrite(DrawRes, DrawErr);
		if (MatchEndKind != EHKMatchEndKind::InProgress || OpenRequest.bOpen || !WindowStack.IsEmpty())
		{
			return;
		}
	}

	if (PendingDrawStack.IsEmpty()
		&& PendingPlay.bActive
		&& PendingPlay.BeforeEventId != 0ULL
		&& !IsFactWindowStillOpen(PendingPlay.BeforeEventId))
	{
		uint64 RootId = 0ULL;
		FString PlayErr;
		FinishPlayCommit(PendingPlay.Seat, RootId, PlayErr);
		if (MatchEndKind != EHKMatchEndKind::InProgress || OpenRequest.bOpen || !WindowStack.IsEmpty())
		{
			return;
		}
	}

	if (PendingDiscard.bActive && WindowStack.IsEmpty() && !OpenRequest.bOpen)
	{
		PendingDiscard = FPendingDiscardTurn();
		PendingPhaseTarget = EHeroKillTurnPhase::End;
		ExitPhase(EHeroKillTurnPhase::Discard);
	}
}

void FHKTurnPhaseKernel::CollectAllowedZeroBackingSources(int32 ActorSeat, TArray<FString>& OutKeys) const
{
	OutKeys.Reset();
	for (const FHKSourceInstance& Inst : Registry.GetAllInstances())
	{
		if (!Inst.bActive || Inst.Spec.OwnerSeat != ActorSeat || !Inst.DisableTokens.IsEmpty())
		{
			continue;
		}
		const FHKTurnHookBehavior* Behavior = HookBehaviorBySourceId.Find(Inst.SourceInstanceId);
		if (Behavior != nullptr && Behavior->bAllowZeroBacking && !Inst.Spec.SkillId.IsEmpty())
		{
			OutKeys.AddUnique(Inst.Spec.SkillId);
		}
	}
}

void FHKTurnPhaseKernel::NormalizePlayIntentRules(FHKPlayIntentDraft& Draft) const
{
	bool bStrikeCard = (Draft.EffectiveCardId == TEXT("CARD_STRIKE"));
	for (const int32 CardId : Draft.BackingCardIds)
	{
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardId);
		if (Card != nullptr && Card->CardId == TEXT("CARD_STRIKE"))
		{
			bStrikeCard = true;
			break;
		}
	}
	if (bStrikeCard)
	{
		Draft.bIsStrikeIntent = true;
		Draft.bRequireAttackRange = true;
	}
}

bool FHKTurnPhaseKernel::BuildPlayPrecheckInput(int32 Seat, FHKPaymentPrecheckInput& OutInput) const
{
	OutInput = FHKPaymentPrecheckInput();
	OutInput.ActorSeat = Seat;
	OutInput.bIsPlayPhase = true;
	OutInput.bIsStrikeIntent = PlayIntent.bIsStrikeIntent;
	OutInput.bRequireAttackRange = PlayIntent.bRequireAttackRange;
	OutInput.StrikesUsedThisTurn = StrikesUsedThisTurn;
	OutInput.BaseStrikeLimit = 1;
	OutInput.MinTargets = PlayIntent.bIsStrikeIntent ? 1 : 0;
	OutInput.MaxTargets = PlayIntent.bIsStrikeIntent ? 1 : FMath::Max(1, PlayIntent.TargetSeats.Num());
	OutInput.TargetSeats = PlayIntent.TargetSeats;
	OutInput.BackingCardIds = PlayIntent.BackingCardIds;
	OutInput.CostCardIds = PlayIntent.CostCardIds;
	OutInput.SourceKey = PlayIntent.SourceKey;
	OutInput.EffectiveCardId = PlayIntent.EffectiveCardId;
	OutInput.bAllowEquipmentZone = PlayIntent.bAllowEquipmentZone;
	OutInput.TriggeringEquipEntityId = PlayIntent.TriggeringEquipEntityId;
	return PlayIntent.bActive && PlayIntent.ActorSeat == Seat;
}

FHKPaymentPrecheckResult FHKTurnPhaseKernel::RunPaymentPrecheck(const FHKPaymentPrecheckInput& Input) const
{
	FHKPaymentPrecheckInput Filled = Input;
	CollectAllowedZeroBackingSources(Filled.ActorSeat, Filled.AllowedZeroBackingSourceKeys);
	if (Filled.EffectiveCardId == TEXT("CARD_STRIKE"))
	{
		Filled.bIsStrikeIntent = true;
		Filled.bRequireAttackRange = true;
		if (Filled.MinTargets <= 0)
		{
			Filled.MinTargets = 1;
		}
		if (Filled.MaxTargets <= 0 || Filled.MaxTargets > 1)
		{
			Filled.MaxTargets = 1;
		}
	}
	return FHKPrecheckService::CheckUseEligibility(Players, Zones, EquipRulesByCardId, Filled);
}

bool FHKTurnPhaseKernel::TryStartSequentialDiscard(
	int32 ActorSeat,
	int32 TargetSeat,
	int32 MaxDiscardCount,
	FString& OutError)
{
	OutError.Reset();
	if (!bStarted || MatchEndKind != EHKMatchEndKind::InProgress || OpenRequest.bOpen || SeqDiscard.bActive)
	{
		OutError = TEXT("对局状态不允许启动顺次多弃。");
		return false;
	}
	if (!Players.IsValidIndex(ActorSeat) || !Players.IsValidIndex(TargetSeat) || MaxDiscardCount <= 0)
	{
		OutError = TEXT("顺次多弃参数非法。");
		return false;
	}

	SeqDiscard = FSequentialDiscardState();
	SeqDiscard.bActive = true;
	SeqDiscard.ActorSeat = ActorSeat;
	SeqDiscard.TargetSeat = TargetSeat;
	SeqDiscard.MaxCount = MaxDiscardCount;
	SeqDiscard.CompletedCount = 0;
	SeqDiscard.RootEventId = NextEventId++;
	LastSequentialDiscardSuccessCount = 0;
	BeginRootBudgetScope(SeqDiscard.RootEventId);

	StepSequentialDiscard();
	return true;
}

void FHKTurnPhaseKernel::StepSequentialDiscard()
{
	if (!SeqDiscard.bActive || OpenRequest.bOpen || !WindowStack.IsEmpty())
	{
		return;
	}

	if (SeqDiscard.CompletedCount >= SeqDiscard.MaxCount)
	{
		LastSequentialDiscardSuccessCount = SeqDiscard.CompletedCount;
		SeqDiscard = FSequentialDiscardState();
		CloseRootBudgetIfIdle();
		return;
	}

	TArray<int32> RealCards;
	RealCards.Append(Zones.GetHandCards(SeqDiscard.TargetSeat));
	RealCards.Append(Zones.GetAllEquipmentCards(SeqDiscard.TargetSeat));
	RealCards.Append(Zones.GetJudgmentCards(SeqDiscard.TargetSeat));

	if (RealCards.IsEmpty())
	{
		LastSequentialDiscardSuccessCount = SeqDiscard.CompletedCount;
		SeqDiscard = FSequentialDiscardState();
		CloseRootBudgetIfIdle();
		return;
	}

	SeqDiscard.TokenToEntityId.Reset();
	TArray<FHKRequestOption> Options;
	Options.Reserve(RealCards.Num());
	for (const int32 CardId : RealCards)
	{
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardId);
		const bool bBlind = (Card != nullptr && Card->Location.Zone == EHeroKillCardZone::Hand);
		FHKRequestOption Opt;
		Opt.OpaqueToken = NextOpaqueToken++;
		Opt.OptionKey = bBlind ? TEXT("BlindHand") : (Card ? Card->CardId : TEXT("PublicCard"));
		Opt.PublicLabel = bBlind ? TEXT("暗手牌") : (Card ? Card->CardId : TEXT("公开牌"));
		SeqDiscard.TokenToEntityId.Add(Opt.OpaqueToken, CardId);
		Options.Add(MoveTemp(Opt));
	}

	OpenRequestInternal(
		SeqDiscard.RootEventId,
		SeqDiscard.ActorSeat,
		EHKRequestKind::SelectTargetCard,
		false,
		FString::Printf(TEXT("SeqDiscard_%d"), SeqDiscard.CompletedCount + 1),
		MoveTemp(Options));
}

TArray<FHKMaskedSelectCandidate> FHKTurnPhaseKernel::BuildMaskedSelectCandidates(int32 ViewerSeat) const
{
	TArray<FHKMaskedSelectCandidate> Out;
	if (!SeqDiscard.bActive || !OpenRequest.bOpen || OpenRequest.Kind != EHKRequestKind::SelectTargetCard)
	{
		return Out;
	}

	for (const FHKRequestOption& Opt : OpenRequest.Options)
	{
		const int32* EntityPtr = SeqDiscard.TokenToEntityId.Find(Opt.OpaqueToken);
		if (EntityPtr == nullptr) continue;
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(*EntityPtr);
		if (Card == nullptr) continue;

		FHKMaskedSelectCandidate Cand;
		Cand.OpaqueToken = Opt.OpaqueToken;
		Cand.Zone = Card->Location.Zone;
		Cand.OwnerSeat = Card->Location.OwnerSeat;
		const bool bIsHand = (Card->Location.Zone == EHeroKillCardZone::Hand);
		Cand.bIsBlind = bIsHand && (ViewerSeat != Card->Location.OwnerSeat);
		if (!Cand.bIsBlind)
		{
			Cand.PublicEntityCardId = Card->EntityCardId;
			Cand.PublicCardId = Card->CardId;
		}
		Out.Add(MoveTemp(Cand));
	}
	return Out;
}
