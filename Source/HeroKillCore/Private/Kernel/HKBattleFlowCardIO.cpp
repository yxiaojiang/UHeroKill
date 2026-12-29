// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的唯一移牌/摸牌/结算回收写点包装、强类型牌种角色与转化授权校验及顺次三区脱敏选牌帧。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::TryPlayEquipment(int32 ActorSeat, int32 EntityCardId, FString& OutError)
{
	if (IsExternalMutationBlocked(OutError)) return false;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || CurrentPhase != EHeroKillTurnPhase::Play
		|| ActorSeat != TurnOwnerSeat || !IsSeatAlive(ActorSeat))
	{
		OutError = TEXT("仅当前存活出牌席可装备");
		return false;
	}
	const auto* Card = Zones.FindEntityCard(EntityCardId);
	const auto* Rule = Card ? EquipRulesByCardId.Find(Card->CardId) : nullptr;
	const auto* Definition = Card ? CardEffectParamsByCardId.Find(Card->CardId) : nullptr;
	if (!Card || Card->Location != FHeroKillCardLocation::MakeHand(ActorSeat)
		|| !Rule || !Rule->bIsEquipment || (Definition && !Definition->bEnabled)
		|| Rule->Slot < EHeroKillEquipmentSlot::Weapon || Rule->Slot > EHeroKillEquipmentSlot::DefensiveHorse)
	{
		OutError = TEXT("须选择本席手牌中已启用且有合法槽位的装备");
		return false;
	}
	const auto Slot = FHeroKillCardLocation::MakeEquipment(ActorSeat, Rule->Slot);
	const int32 Old = Zones.GetEquipmentCardInSlot(ActorSeat, Rule->Slot);
	FHKCardMoveWriteInput Move;
	Move.ActorSeat = ActorSeat;
	Move.TurnOwnerSeat = TurnOwnerSeat;
	Move.Reason = EHKCardMoveReason::EquipInstall;
	Move.ReasonTag = Card->CardId;
	if (Old != FHeroKillEntityCard::InvalidEntityCardId)
	{
		Move.Reason = EHKCardMoveReason::EquipReplace;
		Move.BatchRequest.Items.Add({Old, Slot, FHeroKillCardLocation::MakeDiscardPile()});
	}
	Move.BatchRequest.Items.Add({EntityCardId, Card->Location, Slot});
	// 同槽同名技能须先撤销旧实例，再校验新实例。失败时连根事件也不能开启。
	if (EquipListenersByCardId.Contains(Card->CardId))
	{
		auto Sources = Registry;
		auto Bound = EquipBoundSourceIdsByEntityId;
		auto Listeners = ListenersBySourceId;
		uint64 Seq = NextCommitSeq;
		if (!SyncEquipmentListenersForCardMove(Move, Sources, Bound, Listeners, Seq, OutError)) return false;
	}
	if (!BeginFreshRootScope(FString::Printf(TEXT("Equip(Seat=%d,Entity=%d)"), ActorSeat, EntityCardId), {}, true, OutError, false))
	{
		return false;
	}
	bool bDeferred = false;
	if (!PublishActionPreflight(EHKAtomicMoment::C02, ActorSeat, ActorSeat, Card->CardId,
		[ActorSeat, EntityCardId](FHKBattleFlowKernel& Battle, FString& Error)
		{
			return Battle.TryPlayEquipment(ActorSeat, EntityCardId, Error);
		}, bDeferred, OutError)) return false;
	if (bDeferred)
	{
		return true;
	}

	Move.BattleId = BattleId;
	Move.RootEventId = CurrentRootEventId;
	Move.ParentEventId = CurrentRootEventId;
	Move.EventId = NextEventId++;
	Move.BusinessBatchId = NextBatchId++;
	Move.CommitSeq = NextCommitSeq++;
	FHKLogicalCardMeta Meta;
	Meta.LogicalCardId = Move.EventId;
	Meta.EffectiveCardId = Card->CardId;
	Meta.OrderedBackingCardIds = {EntityCardId};
	Move.LogicalCard = MoveTemp(Meta);
	Move.bActiveCardUse = true;
	FHKCardMoveWriteResult Result;
	if (!CommitCardMove(MoveTemp(Move), true, Result, OutError)) return false;
	if (Advance() != EHKStepOutcome::Faulted) return true;
	OutError = Diagnostic.Reason;
	return false;
}

bool FHKBattleFlowKernel::RecycleSettlementCardsForEvent(uint64 OwnerEventId, int32 ActorSeat, FString& OutError, bool bPushWindow)
{
	const TArray<int32> StillOwned = Zones.GetSettlementCardsByEvent(OwnerEventId);
	if (StillOwned.Num() == 0)
	{
		// 仅当本事件确曾有牌进入结算区（M18），收尾却已离区时记录跳过默认弃置，避免无底牌虚化产生噪声。
		if (OwnerEventId > 0ULL && PublishedFacts.ContainsByPredicate([OwnerEventId](const FHKAtomicFactRecord& F)
			{
				return F.Moment == EHKAtomicMoment::M18 && F.ToZone == EHeroKillCardZone::Settlement && F.EventId == OwnerEventId;
			}))
		{
			ExecutionLog.AddUnique(FString::Printf(TEXT("SettlementSkipDiscard:Event=%llu:底牌已离结算区，跳过默认弃置"), OwnerEventId));
		}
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
		// 整批移牌已落盘后若后续投影构建失败不可回滚，必须与摸牌写点对称封口。
		if (OutResult.bStateMutated && Outcome != EHKBattleOutcome::Faulted)
		{
			SealFault(EHKFaultCode::InternalWriteFailure, TEXT("CommitCardMove"), OutError);
		}
		return false;
	}
	// 判定重洗与移牌共用一次预算预检，完整洗牌后才允许监听读取新牌堆。
	if (Input.Reason == EHKCardMoveReason::RecycleShuffle && !Zones.ShuffleDrawPile(Rng, OutError))
	{
		SealFault(EHKFaultCode::InternalWriteFailure, TEXT("RecycleShuffle"), OutError);
		return false;
	}
	if (!SyncEquipmentListenersForCardMove(Input, Registry, EquipBoundSourceIdsByEntityId, ListenersBySourceId, NextCommitSeq, OutError))
	{
		SealFault(EHKFaultCode::InternalWriteFailure, TEXT("Equipment"), OutError);
		return false;
	}
	if (Input.bActiveCardUse && Input.ActorSeat == TurnOwnerSeat)
	{
		LastSettledGroupCard.Reset();
	}
	if (bPushWindow)
	{
		const int32 Depth = FrameStack.Num();
		if (!PublishAndPushWindow(OutResult.Projections, Input.EventId, true, OutError, bHasReservedSlot)) return false;
		// 响应底牌应在支付子树结清后按本次响应号回收。期间可能已被监听取走。
		if (Input.Reason != EHKCardMoveReason::RespondCard || !Input.LogicalCard.IsSet()
			|| Zones.GetSettlementCardsByEvent(Input.EventId).IsEmpty()) return true;
		if (FrameStack.Num() == Depth)
			return RecycleSettlementCardsForEvent(Input.EventId, Input.ActorSeat, OutError, true);
		const auto& Top = FrameStack.Last();
		auto* Window = WindowPool.Find(Top.PoolIndex, Top.PoolGeneration);
		if (!Window || Top.Kind != EHKFlowFrameKind::PostEventWindow || Window->ResumeAfterWindow)
		{
			SealFault(EHKFaultCode::InvalidFrameState, TEXT("ResponseSettlement"), TEXT("响应结算续点冲突"));
			return false;
		}
		Window->ResumeAfterWindow = [Event = Input.EventId, Seat = Input.ActorSeat](FHKBattleFlowKernel& Battle, FString& Error)
		{
			return Battle.RecycleSettlementCardsForEvent(Event, Seat, Error, true);
		};
		return true;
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
		// 回收已改写牌区后补摸失败不可回滚，必须立即故障封口防止继续摸牌或推进。
		if (OutResult.bStateMutated && Outcome != EHKBattleOutcome::Faulted)
		{
			SealFault(EHKFaultCode::InternalWriteFailure, TEXT("CommitDrawCards"), OutError);
		}
		return false;
	}
	if (Input.Reason == EHKCardMoveReason::NormalDraw && Players.IsValidIndex(Input.ActorSeat))
	{
		++Players[Input.ActorSeat].PerTurnCounter;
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
