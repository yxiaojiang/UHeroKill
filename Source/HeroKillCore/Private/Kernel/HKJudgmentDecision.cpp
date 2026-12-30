// 版权与工程归属：HeroKill
// 职责：实现四步判定翻前取消与逐人改判的决策提交处理（HandleJudgmentDecision）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::HandleJudgmentDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("判定帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const uint64 FrameParentId = FrameStack[FrameIdx].ParentEventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FJudgmentContext* Ctx = Pools.Judgment.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("判定帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::JudgeBeforeCancel)
	{
		if (Sub.bAccept && GetProfile(Sub.ResponderSeat).bBeforeJudgeCancelRequiresCard)
		{
			// B183~185：翻前取消须支付本人 1 张手牌或装备牌，经唯一写点派发完整失装备/空手子树，失败保持原请求。
			const FHeroKillEntityCard* CostCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
			if (!CostCard || CostCard->Location.OwnerSeat != Sub.ResponderSeat
				|| (CostCard->Location.Zone != EHeroKillCardZone::Hand && CostCard->Location.Zone != EHeroKillCardZone::Equipment))
			{
				OutError = TEXT("翻前取消必须支付应答席 1 张合法手牌或装备牌费用，保留原请求");
				return false;
			}
			FHKCardMoveWriteInput CostIn;
			CostIn.BattleId = BattleId; CostIn.RootEventId = CurrentRootEventId; CostIn.ParentEventId = FrameEventId; CostIn.EventId = NextEventId++;
			CostIn.BusinessBatchId = NextBatchId++; CostIn.CommitSeq = NextCommitSeq++;
			CostIn.ActorSeat = Sub.ResponderSeat; CostIn.TurnOwnerSeat = TurnOwnerSeat;
			CostIn.Reason = EHKCardMoveReason::CostPayment; CostIn.ReasonTag = TEXT("JudgeBeforeCancelCost");
			FHeroKillCardMoveItem It; It.EntityCardId = CostCard->EntityCardId; It.FromLocation = CostCard->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			CostIn.BatchRequest.Items.Add(It);
			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(CostIn), true, Res, OutError))
			{
				return false;
			}
			Ctx = Pools.Judgment.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
		}
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		if (Sub.bAccept)
		{
			Ctx->bCancelledBeforeFlip = true;
			Ctx->CancelCursorOffset = SeatCount;
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::JudgeModifyCard)
	{
		if (!Sub.bAccept)
		{
			RequestState.OpenRequest.Reset();
			RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Ctx->WaitingModifyCandidate = FHKJudgeModifyCandidate();
			return true;
		}
		const FHKJudgeModifyCandidate ActiveCand = Ctx->WaitingModifyCandidate;
		if (ActiveCand.SourceInstanceId != 0ULL)
		{
			if (Sub.ChosenSourceInstanceId != 0ULL && Ctx->ModifiedSourceIds.Contains(Sub.ChosenSourceInstanceId))
			{
				OutError = TEXT("该改判来源本次判定已使用，禁止重复提交，保留原请求");
				return false;
			}
			if ((!Sub.ChosenActionKey.IsEmpty() && Sub.ChosenActionKey != ActiveCand.SourceKey)
				|| (Sub.ChosenSourceInstanceId != 0ULL && Sub.ChosenSourceInstanceId != ActiveCand.SourceInstanceId)
				|| (Sub.ChosenSourceGeneration != 0U && Sub.ChosenSourceGeneration != ActiveCand.SourceGeneration))
			{
				OutError = TEXT("改判来源键、实例号或世代与当前询问来源不匹配，保留原请求");
				return false;
			}
			const FHKSourceInstance* SrcInst = Registry.FindInstance(ActiveCand.SourceInstanceId);
			if (!SrcInst || !SrcInst->bActive || !SrcInst->bOwnerAlive || !SrcInst->DisableTokens.IsEmpty()
				|| SrcInst->SourceGeneration != ActiveCand.SourceGeneration || !HasAvailableQuotaWithSeals(*SrcInst)
				|| Ctx->ModifiedSourceIds.Contains(ActiveCand.SourceInstanceId))
			{
				OutError = TEXT("当前改判来源已失活、换代、耗尽或已用，保留原请求");
				return false;
			}
		}

		const FHeroKillEntityCard* NewCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
		if (!NewCard || (NewCard->Location.Zone != EHeroKillCardZone::Hand && NewCard->Location.Zone != EHeroKillCardZone::Equipment)
			|| NewCard->Location.OwnerSeat != Sub.ResponderSeat)
		{
			OutError = TEXT("改判牌不在应答席手牌或装备区中");
			return false;
		}

		const int32 OldCardId = Ctx->FlippedEntityCardId;
		const int32 NewCardId = NewCard->EntityCardId;
		FHKCardMoveWriteInput SwapIn;
		SwapIn.BattleId = BattleId;
		SwapIn.RootEventId = CurrentRootEventId;
		SwapIn.ParentEventId = FrameEventId;
		SwapIn.EventId = NextEventId++;
		SwapIn.BusinessBatchId = NextBatchId++;
		SwapIn.CommitSeq = NextCommitSeq++;
		SwapIn.ActorSeat = Sub.ResponderSeat;
		SwapIn.TurnOwnerSeat = TurnOwnerSeat;
		SwapIn.Reason = EHKCardMoveReason::RespondCard;
		SwapIn.ReasonTag = TEXT("JudgeModifyAtomicSwap");
		FHeroKillCardMoveItem PutItem;
		PutItem.EntityCardId = NewCardId;
		PutItem.FromLocation = NewCard->Location;
		PutItem.ToLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
		SwapIn.BatchRequest.Items.Add(PutItem);
		FHeroKillCardMoveItem OldItem;
		OldItem.EntityCardId = OldCardId;
		OldItem.FromLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
		OldItem.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		SwapIn.BatchRequest.Items.Add(OldItem);

		bool bSwapNeedsWin = false;
		if (!PreviewCardMoveNeedsWindow(SwapIn, true, bSwapNeedsWin, OutError))
		{
			return false;
		}
		FHKAtomicFactRecord J06Draft;
		J06Draft.BattleId = BattleId; J06Draft.RootEventId = CurrentRootEventId; J06Draft.ParentEventId = FrameParentId;
		J06Draft.EventId = FrameEventId; J06Draft.CommitSeq = NextCommitSeq; J06Draft.FactId = NextFactId;
		J06Draft.Moment = EHKAtomicMoment::J06; J06Draft.UnitKind = EHKUnitKind::PerOpportunity;
		J06Draft.Participants.ActorSeat = Sub.ResponderSeat; J06Draft.Participants.AffectedSeat = Ctx->Input.JudgeSeat; J06Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
		J06Draft.Amount = NewCardId; J06Draft.ReasonTag = Ctx->Input.ReasonTag;
		FHKAtomicFactRecord J06Preview;
		bool bJ06NeedsWin = false;
		if (FHKAtomicFactBuilder::TryBuildBusinessFact(J06Draft, J06Preview, OutError))
		{
			bJ06NeedsWin = HasAnyExecutableListenerForProjections({ J06Preview });
		}
		const int32 TotalModifySlots = (bSwapNeedsWin ? 1 : 0) + (bJ06NeedsWin ? 1 : 0);
		if (TotalModifySlots > 0 && !TryReserveBudgetSlots(TotalModifySlots, TEXT("JudgeModifyJointPreReserve"), OutError))
		{
			return false;
		}
		FHKCardMoveWriteResult SwapRes;
		if (!CommitCardMove(MoveTemp(SwapIn), true, SwapRes, OutError, bSwapNeedsWin))
		{
			if (bJ06NeedsWin)
			{
				ReleaseReservedBudgetSlots(1);
			}
			return false;
		}
		Ctx = Pools.Judgment.Find(PoolIdx, PoolGen);
		if (!Ctx) return false;

		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->WaitingModifyCandidate = FHKJudgeModifyCandidate();
		if (ActiveCand.SourceInstanceId != 0ULL)
		{
			Ctx->ModifiedSourceIds.Add(ActiveCand.SourceInstanceId);
			ConsumeSourceAuthorization(ActiveCand.SourceInstanceId);
		}
		else
		{
			Ctx->ModifiedSeats.Add(Sub.ResponderSeat);
		}
		Ctx->FlippedEntityCardId = NewCardId;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			Ctx->bWaitingDiscardSubtree = true;
		}
		Ctx->bPendingJ06AfterModify = true;
		Ctx->PendingJ06ActorSeat = Sub.ResponderSeat;
		Ctx->PendingJ06NewCardId = NewCardId;
		Ctx->bHasReservedJ06 = bJ06NeedsWin;
		ExecutionLog.Add(ActiveCand.SourceInstanceId != 0ULL
			? FString::Printf(TEXT("JudgeModified:Seat=%d:Old=%d:New=%d:Source=%s"), Sub.ResponderSeat, OldCardId, NewCardId, *ActiveCand.SourceKey)
			: FString::Printf(TEXT("JudgeModified:Seat=%d:Old=%d:New=%d"), Sub.ResponderSeat, OldCardId, NewCardId));
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::JudgeTakeCard)
	{
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		if (Sub.bAccept)
		{
			const int32 FlippedIdVal = Ctx->FlippedEntityCardId;
			Ctx->bFinalCardTaken = true;
			FHKCardMoveWriteInput TakeIn;
			TakeIn.BattleId = BattleId;
			TakeIn.RootEventId = CurrentRootEventId;
			TakeIn.ParentEventId = FrameEventId;
			TakeIn.EventId = NextEventId++;
			TakeIn.BusinessBatchId = NextBatchId++;
			TakeIn.CommitSeq = NextCommitSeq++;
			TakeIn.ActorSeat = Sub.ResponderSeat;
			TakeIn.TurnOwnerSeat = TurnOwnerSeat;
			TakeIn.Reason = EHKCardMoveReason::JudgmentTake;
			TakeIn.ReasonTag = TEXT("JudgeTakeFinal");
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = FlippedIdVal;
			Item.FromLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
			Item.ToLocation = FHeroKillCardLocation::MakeHand(Sub.ResponderSeat);
			TakeIn.BatchRequest.Items.Add(Item);
			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(TakeIn), true, Res, OutError))
			{
				return false;
			}
		}
		return true;
	}

	OutError = TEXT("判定帧未识别的请求种类");
	return false;
}
