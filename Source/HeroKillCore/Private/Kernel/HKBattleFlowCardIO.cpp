// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的唯一移牌/摸牌/结算回收写点包装、强类型牌种角色与转化授权校验及顺次三区脱敏选牌帧。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::RecycleSettlementCardsForEvent(uint64 OwnerEventId, int32 ActorSeat, FString& OutError, bool bPushWindow)
{
	const TArray<int32> StillOwned = Zones.GetSettlementCardsByEvent(OwnerEventId);
	if (StillOwned.Num() == 0)
	{
		return true;
	}

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = OwnerEventId;
	MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::SettlementFinish;
	MoveIn.ReasonTag = TEXT("SettlementFinish");
	for (int32 CardId : StillOwned)
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = FHeroKillCardLocation::MakeSettlement(OwnerEventId);
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveIn.BatchRequest.Items.Add(Item);
	}
	FHKCardMoveWriteResult Res;
	return CommitCardMove(MoveTemp(MoveIn), bPushWindow, Res, OutError);
}

bool FHKBattleFlowKernel::CommitCardMove(FHKCardMoveWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError, bool bUsePreReservedSlot)
{
	bool bNeedReserve = false;
	if (!PreviewCardMoveNeedsWindow(Input, bPushWindow, bNeedReserve, OutError))
	{
		return false;
	}
	bool bHasReservedSlot = false;
	if (bNeedReserve)
	{
		if (bUsePreReservedSlot)
		{
			bHasReservedSlot = true;
		}
		else
		{
			if (!TryReserveBudgetSlots(1, TEXT("CommitCardMoveWindow"), OutError))
			{
				return false;
			}
			bHasReservedSlot = true;
		}
	}
	else if (bUsePreReservedSlot)
	{
		ReleaseReservedBudgetSlots(1);
	}

	OutResult = FHKCardMoveWritePoint::CommitMoveBatch(Zones, Registry, EquipEntityToSourceId, DelayedBindings, NextFactId, Input);
	if (!OutResult.bSuccess)
	{
		if (bHasReservedSlot)
		{
			ReleaseReservedBudgetSlots(1);
		}
		OutError = OutResult.ErrorReason;
		return false;
	}
	if (bPushWindow)
	{
		return PublishAndPushWindow(OutResult.Projections, Input.EventId, true, OutError, bHasReservedSlot);
	}
	for (const FHKAtomicFactRecord& P : OutResult.Projections)
	{
		PublishedFacts.Add(P);
	}
	return true;
}

bool FHKBattleFlowKernel::CommitDrawCards(FHKDrawWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError)
{
	bool bNeedReserve = false;
	if (!PreviewDrawNeedsWindow(Input, bPushWindow, bNeedReserve, OutError))
	{
		return false;
	}
	if (bNeedReserve && !TryReserveBudgetSlots(1, TEXT("CommitDrawWindow"), OutError))
	{
		return false;
	}

	OutResult = FHKCardMoveWritePoint::CommitDraw(Zones, Rng, NextFactId, Input);
	if (!OutResult.bSuccess)
	{
		if (bNeedReserve)
		{
			ReleaseReservedBudgetSlots(1);
		}
		OutError = OutResult.ErrorReason;
		return false;
	}
	if (bPushWindow)
	{
		return PublishAndPushWindow(OutResult.Projections, Input.EventId, true, OutError, bNeedReserve);
	}
	for (const FHKAtomicFactRecord& P : OutResult.Projections)
	{
		PublishedFacts.Add(P);
	}
	return true;
}

EHKCardRole FHKBattleFlowKernel::ResolveNativeCardRole(const FString& CardId) const
{
	if (const FHKCardEffectParamOverride* Override = CardEffectParamsByCardId.Find(CardId))
	{
		if (Override->Role != EHKCardRole::None)
		{
			return Override->Role;
		}
	}
	if (CardId == TEXT("CARD_STRIKE") || CardId == TEXT("CARD_DEMO_STRIKE") || CardId == TEXT("CARD_SHA"))
	{
		return EHKCardRole::Strike;
	}
	if (CardId == TEXT("CARD_DODGE") || CardId == TEXT("CARD_DEMO_DODGE") || CardId == TEXT("CARD_SHAN"))
	{
		return EHKCardRole::Dodge;
	}
	if (CardId == TEXT("CARD_PEACH") || CardId == TEXT("CARD_DEMO_PEACH") || CardId == TEXT("CARD_YAO") || CardId == TEXT("CARD_HEAL"))
	{
		return EHKCardRole::Peach;
	}
	if (CardId == TEXT("CARD_NULLIFY") || CardId == TEXT("CARD_DEMO_NULLIFY") || CardId == TEXT("CARD_WUXIE"))
	{
		return EHKCardRole::Nullify;
	}
	return EHKCardRole::None;
}

bool FHKBattleFlowKernel::IsConvertSourceAuthorizedForRole(int32 Seat, const FString& SourceKey, EHKCardRole RequiredRole) const
{
	if (SourceKey.IsEmpty() || RequiredRole == EHKCardRole::None)
	{
		return false;
	}
	const FHKSeatCombatProfile Prof = GetProfile(Seat);
	// 显式角色限制表优先于旧版通用来源集合，避免同时登记时旧集合绕过角色边界。
	if (const TArray<EHKCardRole>* AllowedRoles = Prof.AuthorizedConvertRolesBySource.Find(SourceKey))
	{
		return AllowedRoles->Contains(RequiredRole);
	}
	return Prof.AuthorizedConvertSources.Contains(SourceKey);
}

bool FHKBattleFlowKernel::IsCardAuthorizedForRole(int32 Seat, const FHeroKillEntityCard& Card, EHKCardRole RequiredRole, const FString& SourceKey, bool bUseVirtualConvert) const
{
	if (RequiredRole == EHKCardRole::None)
	{
		return false;
	}
	if (bUseVirtualConvert)
	{
		return IsConvertSourceAuthorizedForRole(Seat, SourceKey, RequiredRole);
	}
	return ResolveNativeCardRole(Card.CardId) == RequiredRole;
}

EHKStepOutcome FHKBattleFlowKernel::StepSeqDiscardFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FSeqDiscardContext* Ctx = SeqDiscardPool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepSeqDiscardFrame"), TEXT("选牌弃置帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		FrameStack[FrameIdx].bHasChildResult = false;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (Ctx->CompletedCount >= Ctx->MaxCount || !IsSeatAlive(Ctx->TargetSeat))
	{
		FrameStack[FrameIdx].ChildNumericValue = Ctx->CompletedCount;
		return EHKStepOutcome::Completed;
	}

	// 每次选牌前均重读目标实时三区（手牌暗牌仅给不透明令牌，装备/判定公开实体 ID）。
	TArray<FHKRequestOption> Options;
	Ctx->TokenToEntityId.Reset();
	for (int32 CardId : Zones.GetHandCards(Ctx->TargetSeat))
	{
		const uint64 Tok = NextOpaqueToken++;
		Ctx->TokenToEntityId.Add(Tok, CardId);
		FHKRequestOption Opt;
		Opt.OpaqueToken = Tok;
		Opt.PublicLabel = TEXT("HandCard");
		Opt.Zone = EHeroKillCardZone::Hand;
		Opt.bPublicCard = false;
		Options.Add(Opt);
	}
	for (int32 CardId : Zones.GetAllEquipmentCards(Ctx->TargetSeat))
	{
		const uint64 Tok = NextOpaqueToken++;
		Ctx->TokenToEntityId.Add(Tok, CardId);
		FHKRequestOption Opt;
		Opt.OpaqueToken = Tok;
		Opt.PublicLabel = TEXT("EquipCard");
		Opt.Zone = EHeroKillCardZone::Equipment;
		Opt.bPublicCard = true;
		Opt.PublicEntityCardId = CardId;
		Options.Add(Opt);
	}
	for (int32 CardId : Zones.GetJudgmentCards(Ctx->TargetSeat))
	{
		const uint64 Tok = NextOpaqueToken++;
		Ctx->TokenToEntityId.Add(Tok, CardId);
		FHKRequestOption Opt;
		Opt.OpaqueToken = Tok;
		Opt.PublicLabel = TEXT("DelayedCard");
		Opt.Zone = EHeroKillCardZone::Judgment;
		Opt.bPublicCard = true;
		Opt.PublicEntityCardId = CardId;
		Options.Add(Opt);
	}
	if (Options.Num() == 0)
	{
		FrameStack[FrameIdx].ChildNumericValue = Ctx->CompletedCount;
		return EHKStepOutcome::Completed;
	}

	Ctx->bWaitingDecision = true;
	OpenFlowRequest(FrameEventId, Ctx->ActorSeat, EHKFlowRequestKind::SequentialDiscardSelect, false, TEXT("SeqDiscardSelect"), MoveTemp(Options));
	return EHKStepOutcome::WaitingInput;
}

bool FHKBattleFlowKernel::HandleSeqDiscardDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("选牌弃置帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FSeqDiscardContext* Ctx = SeqDiscardPool.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("选牌弃置帧池槽已失效"); return false; }

	if (Sub.ChosenToken == 0ULL)
	{
		OutError = TEXT("三区选牌必须提供当前开放请求签发的不透明令牌，禁止裸实体 ID 绕过");
		return false;
	}
	const int32* Found = Ctx->TokenToEntityId.Find(Sub.ChosenToken);
	if (!Found)
	{
		OutError = TEXT("所选不透明令牌无效或已过期，保留原请求");
		return false;
	}
	const int32 EntityId = *Found;
	if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId && Sub.ChosenEntityCardId != EntityId)
	{
		OutError = TEXT("令牌与实体牌号双重声明冲突，拒绝提交");
		return false;
	}
	TOptional<EHeroKillCardZone> ExpectedZone;
	for (const FHKRequestOption& Opt : OpenRequest.Options)
	{
		if (Opt.OpaqueToken == Sub.ChosenToken)
		{
			ExpectedZone = Opt.Zone;
			break;
		}
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityId);
	if (!Card || Card->Location.OwnerSeat != Ctx->TargetSeat
		|| (ExpectedZone.IsSet() && Card->Location.Zone != ExpectedZone.GetValue()))
	{
		OutError = TEXT("所选弃牌已不在目标实时原选牌区域，保留原请求");
		return false;
	}

	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	Ctx->bWaitingDecision = false;
	++Ctx->CompletedCount;
	const int32 ActorSeatVal = Ctx->ActorSeat;
	const bool bStealVal = Ctx->bStealToActor;

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = FrameEventId;
	MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeatVal;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = bStealVal ? EHKCardMoveReason::StealTake : EHKCardMoveReason::DiscardEffect;
	MoveIn.ReasonTag = bStealVal ? TEXT("SeqSteal") : TEXT("SeqDiscard");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = bStealVal ? FHeroKillCardLocation::MakeHand(ActorSeatVal) : FHeroKillCardLocation::MakeDiscardPile();
	MoveIn.BatchRequest.Items.Add(Item);

	FHKCardMoveWriteResult Res;
	return CommitCardMove(MoveTemp(MoveIn), true, Res, OutError);
}
