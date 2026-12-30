// 版权与工程归属：HeroKill
// 职责：实现 Step M4 多层无懈可击反制链（每层从回合归属席重开清放弃集、白名单保真、奇偶结算与旧层序号拒绝）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKNullifyFlowInternal
{
	static bool IsNullifyCardAllowed(const FString& CardId, const TArray<FString>& Whitelist, EHKCardRole NativeRole)
	{
		if (Whitelist.Num() == 0) { return NativeRole == EHKCardRole::Nullify; }
		for (const FString& Allowed : Whitelist) { if (Allowed.Len() == CardId.Len() && Allowed.Equals(CardId, ESearchCase::CaseSensitive)) return true; }
		return false;
	}
}

EHKStepOutcome FHKBattleFlowKernel::StepNullifyFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FNullifyContext* Ctx = Pools.Nullify.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepNullifyFrame"), TEXT("无懈帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		FrameStack[FrameIdx].bHasChildResult = false;
	}
	if (Ctx->PendingRecycleNullifyEventId > 0ULL)
	{
		const uint64 RecycleEv = Ctx->PendingRecycleNullifyEventId;
		const int32 RecycleSeat = Ctx->PendingRecycleNullifySeat;
		Ctx->PendingRecycleNullifyEventId = 0ULL;
		Ctx->PendingRecycleNullifySeat = INDEX_NONE;
		FString RecycleErr;
		if (!RecycleSettlementCardsForEvent(RecycleEv, RecycleSeat, RecycleErr, true))
		{
			if (Outcome != EHKBattleOutcome::Faulted)
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("NullifyRecycle"), RecycleErr);
			}
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = Pools.Nullify.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}

	FHKFactParticipants Parts;
	Parts.ActorSeat = Ctx->OriginActorSeat;
	Parts.AffectedSeat = Ctx->TargetSeat;
	const uint64 Parent = FrameStack[FrameIdx].ParentEventId;
	FString Error;
	if (Ctx->PublishedLayer < Ctx->LayerCount)
	{
		Parts.ResponderSeat = Ctx->LastResponder;
		Ctx->PublishedLayer = Ctx->LayerCount;
		if (!PublishSingleFact(EHKAtomicMoment::N03, EHKUnitKind::PerCard, Ctx->LayerCount, Parts, 1,
			Ctx->TargetCardId, Parent, FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
	}

	// B4 零泄密轮询：仅依据公开状态（存活、手牌数 > 0 或存在公开无懈转化授权/测试白名单）决定是否询问，绝不窥探暗手牌内容跳过无牌席。
	while (Ctx->PendingResponder != INDEX_NONE || Ctx->CursorOffset < SeatCount)
	{
		const bool bRecheck = Ctx->PendingResponder != INDEX_NONE;
		const int32 CandSeat = bRecheck ? Ctx->PendingResponder : GetSeatOffsetOrder(TurnOwnerSeat, Ctx->CursorOffset++);
		Ctx->PendingResponder = INDEX_NONE;
		if (!IsSeatAlive(CandSeat) || Ctx->DeclinedCurrentLayer.Contains(CandSeat))
		{
			continue;
		}
		const bool bPublicCanPotentiallyRespond = (Zones.GetHandCards(CandSeat).Num() > 0)
			|| HasAnyNullifyAuthSource(CandSeat)
			|| (Ctx->AllowedNullifyCardIds.Num() > 0);
		if (!bPublicCanPotentiallyRespond)
		{
			continue;
		}

		if (!bRecheck)
		{
			Parts.ResponderSeat = CandSeat;
			Ctx->PendingResponder = CandSeat;
			if (!PublishSingleFact(EHKAtomicMoment::N02, EHKUnitKind::PerOpportunity,
				static_cast<uint64>(Ctx->LayerCount) * SeatCount + Ctx->CursorOffset, Parts, Ctx->LayerCount,
				Ctx->TargetCardId, Parent, FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			continue;
		}

		// 私密选项仅下发给当前应答席自身（旁观者视图脱敏清空），不暴露给其他席位。
		TArray<FHKRequestOption> PrivateOpts;
		for (int32 CId : Zones.GetHandCards(CandSeat))
		{
			if (const FHeroKillEntityCard* C = Zones.FindEntityCard(CId))
			{
				if (HKNullifyFlowInternal::IsNullifyCardAllowed(C->CardId, Ctx->AllowedNullifyCardIds, ResolveNativeCardRole(C->CardId)))
				{
					FHKRequestOption Opt;
					Opt.OpaqueToken = RequestState.NextPrivateOpaqueToken++;
					Opt.bPublicCard = false;
					Opt.PublicEntityCardId = CId;
					Opt.PublicLabel = C->CardId;
					PrivateOpts.Add(MoveTemp(Opt));
				}
			}
		}

		Ctx->bWaitingDecision = true;
		Ctx->WaitingResponderSeat = CandSeat;
		return OpenResponseRequest(FrameEventId, CandSeat, EHKFlowRequestKind::NullifyRespond, FString::Printf(TEXT("NullifyLayer=%d"), Ctx->LayerCount), MoveTemp(PrivateOpts));
	}

	if (!Ctx->bClosePublished)
	{
		Ctx->bClosePublished = true;
		Parts.ResponderSeat = INDEX_NONE;
		if (!PublishSingleFact(EHKAtomicMoment::N04, EHKUnitKind::PerOpportunity, FrameEventId, Parts, Ctx->LayerCount,
			Ctx->TargetCardId, Parent, FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
	}

	// 整圈无新增反制：按奇偶层数回传原目标项（奇数=失效，偶数=有效）。
	LastSummary.bLastNullifyNegated = ((Ctx->LayerCount % 2) == 1);
	FrameStack[FrameIdx].ChildNumericValue = LastSummary.bLastNullifyNegated ? 1 : 0;
	ExecutionLog.Add(FString::Printf(TEXT("NullifyResolved:Layers=%d:Negated=%d"), Ctx->LayerCount, LastSummary.bLastNullifyNegated ? 1 : 0));
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleNullifyDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("无懈帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FNullifyContext* Ctx = Pools.Nullify.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("无懈帧池槽已失效"); return false; }

	if (!Sub.bAccept)
	{
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->DeclinedCurrentLayer.Add(Sub.ResponderSeat);
		return true;
	}

	TArray<const FHeroKillEntityCard*> NullifyCards;
	uint64 MatchedNullifyAuthId = 0ULL;
	const TArray<FString>* NullifyWl = (Ctx->AllowedNullifyCardIds.Num() > 0) ? &Ctx->AllowedNullifyCardIds : nullptr;
	if (!TryCollectAuthorizedResponseBackingCards(
		Sub.ResponderSeat, Sub, EHKCardRole::Nullify, EHKSourceAuthPurpose::NullifyResponse,
		TEXT("CARD_NULLIFY"), true, NullifyCards, MatchedNullifyAuthId, OutError, 0ULL, NullifyWl))
	{
		return false;
	}

	// 先构建移牌并联合预留预算，移牌原子成功后再扣授权、清问并推进无懈层数。
	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = FrameEventId;
	MoveIn.EventId = NextEventId;
	MoveIn.BusinessBatchId = NextBatchId;
	MoveIn.CommitSeq = NextCommitSeq;
	MoveIn.ActorSeat = Sub.ResponderSeat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard;
	MoveIn.ReasonTag = TEXT("NullifyPlay");
	FHKLogicalCardMeta NullifyMeta;
	NullifyMeta.LogicalCardId = MoveIn.EventId;
	NullifyMeta.EffectiveCardId = TEXT("CARD_NULLIFY");
	NullifyMeta.SourceKey = Sub.ChosenActionKey;
	NullifyMeta.bIsConversion = Sub.bUseVirtualConvert || MatchedNullifyAuthId != 0ULL;
	NullifyMeta.bIsZeroBacking = NullifyCards.IsEmpty();
	for (const FHeroKillEntityCard* NCard : NullifyCards)
	{
		FHeroKillCardMoveItem It;
		It.EntityCardId = NCard->EntityCardId;
		It.FromLocation = NCard->Location;
		It.ToLocation = FHeroKillCardLocation::MakeSettlement(MoveIn.EventId);
		MoveIn.BatchRequest.Items.Add(It);
		NullifyMeta.OrderedBackingCardIds.Add(NCard->EntityCardId);
	}
	MoveIn.LogicalCard = MoveTemp(NullifyMeta);
	bool bNullifyWinNeeded = false;
	if (!PreviewCardMoveNeedsWindow(MoveIn, true, bNullifyWinNeeded, OutError))
	{
		return false;
	}
	if (!TryReserveBudgetSlots(1 + (bNullifyWinNeeded ? 1 : 0), TEXT("NullifyPlayCard"), OutError))
	{
		return false;
	}
	ConsumeReservedBudgetSlots(1);
	MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.LogicalCard->LogicalCardId = MoveIn.EventId;
	for (FHeroKillCardMoveItem& It : MoveIn.BatchRequest.Items)
	{
		It.ToLocation = FHeroKillCardLocation::MakeSettlement(MoveIn.EventId);
	}
	const uint64 CommittedNullifyEv = MoveIn.EventId;

	FHKCardMoveWriteResult Res;
	if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError, bNullifyWinNeeded))
	{
		return false;
	}
	ConsumeSourceAuthorization(MatchedNullifyAuthId);
	RequestState.OpenRequest.Reset();
	RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
	Ctx = Pools.Nullify.Find(PoolIdx, PoolGen);
	if (!Ctx) return false;
	Ctx->bWaitingDecision = false;
	Ctx->LastResponder = Sub.ResponderSeat;
	Ctx->PendingRecycleNullifyEventId = CommittedNullifyEv;
	Ctx->PendingRecycleNullifySeat = Sub.ResponderSeat;
	++Ctx->LayerCount;
	Ctx->CursorOffset = 0;
	Ctx->DeclinedCurrentLayer.Reset();

	ExecutionLog.Add(FString::Printf(TEXT("NullifyLayerPushed:Seat=%d:Layer=%d"), Sub.ResponderSeat, Ctx->LayerCount));
	return true;
}
