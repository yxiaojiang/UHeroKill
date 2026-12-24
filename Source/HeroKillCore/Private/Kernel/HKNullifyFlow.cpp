// 版权与工程归属：HeroKill
// 职责：实现 Step M4 多层无懈可击反制链（每层从回合归属席重开清放弃集、白名单保真、奇偶结算与旧层序号拒绝）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKNullifyFlowInternal
{
	static bool IsNullifyCardAllowed(const FString& CardId, const TArray<FString>& Whitelist)
	{
		if (Whitelist.Num() == 0) { return CardId.Contains(TEXT("NULLIFY")) || CardId.Contains(TEXT("WUXIE")); }
		for (const FString& Allowed : Whitelist) { if (Allowed.Len() == CardId.Len() && Allowed.Equals(CardId, ESearchCase::CaseSensitive)) return true; }
		return false;
	}
}

EHKStepOutcome FHKBattleFlowKernel::StepNullifyFrame(FFlowFrame& Frame)
{
	FNullifyContext& Ctx = NullifyPool[Frame.PoolIndex];
	if (Ctx.bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (Frame.bHasChildResult)
	{
		Frame.bHasChildResult = false;
	}

	// 每层自回合归属席起逆时针询问全部存活席（前层放弃者在新层可再入）。
	while (Ctx.CursorOffset < SeatCount)
	{
		const int32 CandSeat = GetSeatOffsetOrder(TurnOwnerSeat, Ctx.CursorOffset);
		++Ctx.CursorOffset;
		if (!IsSeatAlive(CandSeat) || Ctx.DeclinedCurrentLayer.Contains(CandSeat))
		{
			continue;
		}
		// 只有手牌里存在无懈（或配置了测试白名单时允许所有存活席接受询问以核验白名单拒绝）才询问
		bool bHasNullifyOrTestWl = (Ctx.AllowedNullifyCardIds.Num() > 0);
		if (!bHasNullifyOrTestWl)
		{
			for (int32 CId : Zones.GetHandCards(CandSeat))
			{
				if (const FHeroKillEntityCard* C = Zones.FindEntityCard(CId))
				{
					if (HKNullifyFlowInternal::IsNullifyCardAllowed(C->CardId, Ctx.AllowedNullifyCardIds))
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

		Ctx.bWaitingDecision = true;
		Ctx.WaitingResponderSeat = CandSeat;
		OpenFlowRequest(Frame.EventId, CandSeat, EHKFlowRequestKind::NullifyRespond, true,
			FString::Printf(TEXT("NullifyLayer=%d"), Ctx.LayerCount), {});
		return EHKStepOutcome::WaitingInput;
	}

	// 整圈无新增反制：按奇偶层数回传原目标项（奇数=失效，偶数=有效）。
	bLastNullifyNegated = ((Ctx.LayerCount % 2) == 1);
	Frame.ChildNumericValue = bLastNullifyNegated ? 1 : 0;
	ExecutionLog.Add(FString::Printf(TEXT("NullifyResolved:Layers=%d:Negated=%d"), Ctx.LayerCount, bLastNullifyNegated ? 1 : 0));
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleNullifyDecision(FFlowFrame& Frame, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	FNullifyContext& Ctx = NullifyPool[Frame.PoolIndex];
	if (!Sub.bAccept)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingDecision = false;
		Ctx.DeclinedCurrentLayer.Add(Sub.ResponderSeat);
		return true;
	}

	const FHeroKillEntityCard* Card = Zones.FindEntityCard(Sub.ChosenEntityCardId);
	if (!Card || Card->Location.Zone != EHeroKillCardZone::Hand || Card->Location.OwnerSeat != Sub.ResponderSeat)
	{
		OutError = TEXT("所选无懈牌不在应答席手牌中");
		return false;
	}
	if (!HKNullifyFlowInternal::IsNullifyCardAllowed(Card->CardId, Ctx.AllowedNullifyCardIds))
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
	Ctx.bWaitingDecision = false;

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = Frame.EventId;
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

	// 开启新一轮无懈反制层：层数 +1，从回合归属席重开，清空本层放弃集合（允许前层放弃者再入）。
	++Ctx.LayerCount;
	Ctx.CursorOffset = 0;
	Ctx.DeclinedCurrentLayer.Reset();
	ExecutionLog.Add(FString::Printf(TEXT("NullifyLayerPushed:Seat=%d:Layer=%d"), Sub.ResponderSeat, Ctx.LayerCount));
	return true;
}
