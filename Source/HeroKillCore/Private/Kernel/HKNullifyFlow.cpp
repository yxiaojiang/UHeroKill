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
	FNullifyContext* Ctx = NullifyPool.Find(PoolIdx, PoolGen);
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

	// 每层自回合归属席起逆时针询问全部存活席（前层放弃者在新层可再入）。
	while (Ctx->CursorOffset < SeatCount)
	{
		const int32 CandSeat = GetSeatOffsetOrder(TurnOwnerSeat, Ctx->CursorOffset);
		++Ctx->CursorOffset;
		if (!IsSeatAlive(CandSeat) || Ctx->DeclinedCurrentLayer.Contains(CandSeat))
		{
			continue;
		}
		bool bHasNullifyOrTestWl = (Ctx->AllowedNullifyCardIds.Num() > 0);
		if (!bHasNullifyOrTestWl)
		{
			for (int32 CId : Zones.GetHandCards(CandSeat))
			{
				if (const FHeroKillEntityCard* C = Zones.FindEntityCard(CId))
				{
					if (HKNullifyFlowInternal::IsNullifyCardAllowed(C->CardId, Ctx->AllowedNullifyCardIds, ResolveNativeCardRole(C->CardId)))
					{
						bHasNullifyOrTestWl = true;
						break;
					}
				}
			}
		}
		if (!bHasNullifyOrTestWl)
		{
			continue;
		}

		Ctx->bWaitingDecision = true;
		Ctx->WaitingResponderSeat = CandSeat;
		OpenFlowRequest(FrameEventId, CandSeat, EHKFlowRequestKind::NullifyRespond, true,
			FString::Printf(TEXT("NullifyLayer=%d"), Ctx->LayerCount), {});
		return EHKStepOutcome::WaitingInput;
	}

	// 整圈无新增反制：按奇偶层数回传原目标项（奇数=失效，偶数=有效）。
	bLastNullifyNegated = ((Ctx->LayerCount % 2) == 1);
	FrameStack[FrameIdx].ChildNumericValue = bLastNullifyNegated ? 1 : 0;
	ExecutionLog.Add(FString::Printf(TEXT("NullifyResolved:Layers=%d:Negated=%d"), Ctx->LayerCount, bLastNullifyNegated ? 1 : 0));
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleNullifyDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("无懈帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FNullifyContext* Ctx = NullifyPool.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("无懈帧池槽已失效"); return false; }

	if (!Sub.bAccept)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->DeclinedCurrentLayer.Add(Sub.ResponderSeat);
		return true;
	}

	const FHeroKillEntityCard* Card = Zones.FindEntityCard(Sub.ChosenEntityCardId);
	if (!Card || Card->Location.Zone != EHeroKillCardZone::Hand || Card->Location.OwnerSeat != Sub.ResponderSeat)
	{
		OutError = TEXT("所选无懈牌不在应答席手牌中");
		return false;
	}
	if (!HKNullifyFlowInternal::IsNullifyCardAllowed(Card->CardId, Ctx->AllowedNullifyCardIds, ResolveNativeCardRole(Card->CardId)))
	{
		OutError = TEXT("所选牌不满足本次无懈白名单，保持请求挂起");
		return false;
	}

	// 先预算检查再移牌，核销 M2-D02 预算为 1 时交牌超限断言
	if (!TryReserveAndConsumeBudget(1, TEXT("NullifyPlayCard"), OutError))
	{
		return false;
	}

	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	Ctx->bWaitingDecision = false;
	++Ctx->LayerCount;
	Ctx->CursorOffset = 0;
	Ctx->DeclinedCurrentLayer.Reset();
	const int32 NewLayer = Ctx->LayerCount;

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = FrameEventId;
	MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = Sub.ResponderSeat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard;
	MoveIn.ReasonTag = TEXT("NullifyPlay");
	FHeroKillCardMoveItem It;
	It.EntityCardId = Card->EntityCardId;
	It.FromLocation = Card->Location;
	It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	MoveIn.BatchRequest.Items.Add(It);
	FHKCardMoveWriteResult Res;
	if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError))
	{
		return false;
	}

	ExecutionLog.Add(FString::Printf(TEXT("NullifyLayerPushed:Seat=%d:Layer=%d"), Sub.ResponderSeat, NewLayer));
	return true;
}
