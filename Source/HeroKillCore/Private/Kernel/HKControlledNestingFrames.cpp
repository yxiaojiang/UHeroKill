// 版权与工程归属：HeroKill
// 职责：实现 FHKAtomicKernel 各强类型帧单步推进（全下标访问零悬空引用）、双点实时重验、支付令牌校验与受限测试访问器。
// 依赖：HKControlledNestingKernel.h 与 UE Core。
// 生命周期边界：纯 C++ 帧处理器单元，归属 FHKAtomicKernel，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKControlledNestingKernel.h"

bool FHKAtomicKernel::ConsumePendingChildAt(int32 StackIdx)
{
	if (!FrameStack.IsValidIndex(StackIdx))
	{
		return false;
	}
	if (!FrameStack[StackIdx].bPendingChildValid)
	{
		return true;
	}
	if (FrameStack[StackIdx].ExpectedChildEventId == 0ULL
		|| FrameStack[StackIdx].PendingChildEventId != FrameStack[StackIdx].ExpectedChildEventId)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("ConsumePendingChildAt"), TEXT("待消费子结果与父帧期望子事件号不匹配。"));
		return false;
	}
	FrameStack[StackIdx].bPendingChildValid = false;
	FrameStack[StackIdx].bPendingChildConsumed = true;
	FrameStack[StackIdx].ExpectedChildEventId = 0ULL;
	return true;
}

bool FHKAtomicKernel::RecheckCandidateRealtime(
	const FHKCandidateEntry& Entry,
	bool& bOutTransientShortage,
	FString& OutReason) const
{
	bOutTransientShortage = false;
	OutReason.Reset();

	if (const EHKOpportunityStatus* GlobalSt = GlobalOpportunityStates.Find(Entry.OpportunityKey))
	{
		if (*GlobalSt != EHKOpportunityStatus::Pending && *GlobalSt != EHKOpportunityStatus::WaitingConfirm)
		{
			OutReason = TEXT("AlreadyHandledGlobally");
			return false;
		}
	}

	const FHKSourceInstance* Inst = Registry.FindInstance(Entry.SourceInstanceId);
	if (Inst == nullptr || Inst->SourceGeneration != Entry.SourceGeneration || !Inst->DisableTokens.IsEmpty())
	{
		OutReason = TEXT("SourceInvalidatedOrDisabled");
		return false;
	}

	const bool bDeathSnapOk = Entry.bHistoricalDeathException && Inst->bDeathSnapshotAvailable && !Inst->bDeathSnapshotConsumed;
	const bool bLeaveSnapOk = Entry.bHistoricalLeaveException && Inst->bLeaveSnapshotAvailable && !Inst->bLeaveSnapshotConsumed;
	const bool bAliveOk = Players.IsValidIndex(Entry.OwnerSeat) && Players[Entry.OwnerSeat].bAlive;
	if (!bDeathSnapOk && !bLeaveSnapOk)
	{
		if (!Inst->bActive || !bAliveOk)
		{
			OutReason = TEXT("InactiveOrDead");
			return false;
		}
	}

	if (!Registry.HasAvailableQuota(Entry.SourceInstanceId))
	{
		OutReason = TEXT("QuotaExhausted");
		return false;
	}

	const FHKAtomicSourceBehavior* Behavior = BehaviorByInstanceId.Find(Entry.SourceInstanceId);
	if (Behavior == nullptr || !Behavior->bConditionMet)
	{
		OutReason = TEXT("ConditionNotMet");
		return false;
	}

	if (Behavior->RequiredCostCards > 0)
	{
		const int32 HandCount = Zones.GetHandCards(Entry.OwnerSeat).Num();
		if (HandCount < Behavior->RequiredCostCards)
		{
			// 费用暂缺保留为 Pending，待更靠前项补足手牌后重新核验
			bOutTransientShortage = true;
			OutReason = TEXT("TransientCostShortage");
			return false;
		}
	}
	return true;
}

bool FHKAtomicKernel::TryBeginCandidateExecution(int32 StackIdx, const FHKCandidateEntry& Candidate, bool bPaid, FString& OutError)
{
	if (!TryReserveBudget(1, OutError))
	{
		SealFault(EHKFaultCode::BudgetExceeded, Candidate.SkillId, OutError);
		return false;
	}
	if (!Registry.TryConsumeQuota(Candidate.SourceInstanceId, OutError))
	{
		SealFault(EHKFaultCode::InternalWriteFailure, Candidate.SkillId, OutError);
		return false;
	}
	if (Candidate.bHistoricalDeathException) Registry.MarkHistoricalSnapshotConsumed(Candidate.SourceInstanceId, true);
	if (Candidate.bHistoricalLeaveException) Registry.MarkHistoricalSnapshotConsumed(Candidate.SourceInstanceId, false);
	const int32 WindowIdx = FrameStack[StackIdx].ContextIndex;
	WindowPool[WindowIdx].Scheduler.SetOpportunityStatus(Candidate.OpportunityKey, EHKOpportunityStatus::Executing);
	GlobalOpportunityStates.FindOrAdd(Candidate.OpportunityKey) = EHKOpportunityStatus::Executing;
	const int32 ExecIdx = SkillExecPool.AddDefaulted();
	SkillExecPool[ExecIdx].bActive = true;
	SkillExecPool[ExecIdx].SourceInstanceId = Candidate.SourceInstanceId;
	SkillExecPool[ExecIdx].SourceGeneration = Candidate.SourceGeneration;
	SkillExecPool[ExecIdx].OwnerSeat = Candidate.OwnerSeat;
	SkillExecPool[ExecIdx].SkillId = Candidate.SkillId;
	SkillExecPool[ExecIdx].PaidCount = bPaid ? 1 : 0;
	SkillExecPool[ExecIdx].bHistoricalDeathException = Candidate.bHistoricalDeathException;
	uint64 ChildEventId = 0ULL;
	if (!TryPushFrame(EHKAtomicFrameKind::SkillTrigger, FrameStack[StackIdx].EventId, ExecIdx, Candidate.OwnerSeat, true, ChildEventId))
	{
		SkillExecPool[ExecIdx].bActive = false;
		return false;
	}
	++FrameStack[StackIdx].Step;
	return true;
}

EHKStepOutcome FHKAtomicKernel::StepAtomicWindow(int32 StackIdx)
{
	if (!ConsumePendingChildAt(StackIdx))
	{
		return EHKStepOutcome::Faulted;
	}

	const int32 CtxIdx = FrameStack[StackIdx].ContextIndex;
	const uint64 FrameEventId = FrameStack[StackIdx].EventId;

	if (WindowPool[CtxIdx].bSchedulerInitialized && WindowPool[CtxIdx].ActiveCandidate.SourceInstanceId != 0ULL)
	{
		const FHKOpportunityKey DoneKey = WindowPool[CtxIdx].ActiveCandidate.OpportunityKey;
		WindowPool[CtxIdx].Scheduler.SetOpportunityStatus(DoneKey, EHKOpportunityStatus::Completed);
		GlobalOpportunityStates.FindOrAdd(DoneKey) = EHKOpportunityStatus::Completed;
		WindowPool[CtxIdx].ActiveCandidate = FHKCandidateEntry();
	}

	while (WindowPool[CtxIdx].CurrentProjectionIdx < WindowPool[CtxIdx].Projections.Num())
	{
		if (!WindowPool[CtxIdx].bSchedulerInitialized)
		{
			const int32 ProjIdx = WindowPool[CtxIdx].CurrentProjectionIdx;
			const uint64 FactId = WindowPool[CtxIdx].Projections[ProjIdx].FactId;
			TArray<FHKCandidateEntry> Cands = WindowPool[CtxIdx].FrozenCandidatesPerProjection[ProjIdx];
			WindowPool[CtxIdx].Scheduler.OpenWindow(FactId, TurnOwnerSeat, SeatCount, MoveTemp(Cands));
			// 同步跨入口持久化机会终态（04.09/04.13 同机会二次进入不重复执行或询问）
			for (const FHKCandidateEntry& Cand : WindowPool[CtxIdx].Scheduler.GetOrderedCandidates())
			{
				if (const EHKOpportunityStatus* PrevSt = GlobalOpportunityStates.Find(Cand.OpportunityKey))
				{
					if (*PrevSt != EHKOpportunityStatus::Pending)
					{
						WindowPool[CtxIdx].Scheduler.SetOpportunityStatus(Cand.OpportunityKey, *PrevSt);
					}
				}
			}
			WindowPool[CtxIdx].bSchedulerInitialized = true;
		}

		// 先按实时重验淘汰永久失效项，再检查是否需要弹出同席同级可选自选菜单
		for (const FHKCandidateEntry& Cand : WindowPool[CtxIdx].Scheduler.GetOrderedCandidates())
		{
			EHKOpportunityStatus St = EHKOpportunityStatus::Pending;
			if (WindowPool[CtxIdx].Scheduler.IsOpportunityAlreadyHandled(Cand.OpportunityKey, St))
			{
				continue;
			}
			bool bTransient = false;
			FString Reason;
			if (!RecheckCandidateRealtime(Cand, bTransient, Reason) && !bTransient)
			{
				WindowPool[CtxIdx].Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
				GlobalOpportunityStates.FindOrAdd(Cand.OpportunityKey) = EHKOpportunityStatus::Invalidated;
			}
		}

		auto IsCurrentlyExecutable = [this](const FHKCandidateEntry& Entry) -> bool
		{
			bool bTransient = false;
			FString Reason;
			return RecheckCandidateRealtime(Entry, bTransient, Reason);
		};
		int32 OrderSeat = INDEX_NONE;
		TArray<FHKCandidateEntry> TieGroup;
		if (WindowPool[CtxIdx].Scheduler.NeedsOwnerOrderChoice(IsCurrentlyExecutable, OrderSeat, TieGroup))
		{
			WindowPool[CtxIdx].bWaitingOrderChoice = true;
			WindowPool[CtxIdx].TokenToInstanceId.Reset();
			TArray<FHKRequestOption> Options;
			for (const FHKCandidateEntry& Cand : TieGroup)
			{
				FHKRequestOption Opt;
				Opt.OpaqueToken = NextOpaqueToken++;
				Opt.OptionKey = Cand.SkillId;
				Opt.PublicLabel = Cand.SkillId;
				WindowPool[CtxIdx].TokenToInstanceId.Add(Opt.OpaqueToken, Cand.SourceInstanceId);
				Options.Add(MoveTemp(Opt));
			}
			OpenRequestForFrame(FrameEventId, EHKAtomicFrameKind::AtomicWindow, OrderSeat, EHKRequestKind::SkillOrderChoice, false, TEXT("OrderChoice"), MoveTemp(Options));
			return EHKStepOutcome::WaitingInput;
		}

		FHKCandidateEntry NextCand;
		bool bClosed = false;
		const bool bHasNext = WindowPool[CtxIdx].Scheduler.TrySelectNextExecutable(
			[this](const FHKCandidateEntry& Entry, bool& bOutTransient, FString& OutReason) -> bool
			{
				return RecheckCandidateRealtime(Entry, bOutTransient, OutReason);
			},
			NextCand,
			bClosed);

		if (!bHasNext || bClosed)
		{
			++WindowPool[CtxIdx].CurrentProjectionIdx;
			WindowPool[CtxIdx].bSchedulerInitialized = false;
			continue;
		}

		WindowPool[CtxIdx].ActiveCandidate = NextCand;
		const FHKAtomicSourceBehavior* Behavior = BehaviorByInstanceId.Find(NextCand.SourceInstanceId);
		if (Behavior == nullptr)
		{
			WindowPool[CtxIdx].Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::Invalidated);
			GlobalOpportunityStates.FindOrAdd(NextCand.OpportunityKey) = EHKOpportunityStatus::Invalidated;
			WindowPool[CtxIdx].ActiveCandidate = FHKCandidateEntry();
			++FrameStack[StackIdx].Step;
			return EHKStepOutcome::Progressed;
		}

		if (!NextCand.bMandatory && Behavior->bAskConfirm)
		{
			WindowPool[CtxIdx].bWaitingConfirm = true;
			WindowPool[CtxIdx].Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::WaitingConfirm);
			FHKRequestOption Opt;
			Opt.OpaqueToken = NextOpaqueToken++;
			Opt.OptionKey = NextCand.SkillId;
			Opt.PublicLabel = NextCand.SkillId;
			OpenRequestForFrame(FrameEventId, EHKAtomicFrameKind::AtomicWindow, NextCand.OwnerSeat, EHKRequestKind::SkillConfirm, true, NextCand.SkillId, { Opt });
			return EHKStepOutcome::WaitingInput;
		}

		// 强制项或免确认项若要求支付，同样必须进入 SkillPayment（强制项禁止取消）
		if (Behavior->bRequiresPayment)
		{
			WindowPool[CtxIdx].bWaitingPayment = true;
			FHKRequestOption PayOpt;
			PayOpt.OpaqueToken = NextOpaqueToken++;
			PayOpt.OptionKey = NextCand.SkillId;
			PayOpt.PublicLabel = TEXT("Pay");
			OpenRequestForFrame(FrameEventId, EHKAtomicFrameKind::AtomicWindow, NextCand.OwnerSeat, EHKRequestKind::SkillPayment, !NextCand.bMandatory, NextCand.SkillId, { PayOpt });
			return EHKStepOutcome::WaitingInput;
		}

		FString ExecutionError;
		if (!TryBeginCandidateExecution(StackIdx, NextCand, false, ExecutionError))
		{
			return EHKStepOutcome::Faulted;
		}
		return EHKStepOutcome::PushedChild;
	}
	return EHKStepOutcome::Completed;
}

EHKStepOutcome FHKAtomicKernel::StepSkillTrigger(int32 StackIdx)
{
	if (!ConsumePendingChildAt(StackIdx))
	{
		return EHKStepOutcome::Faulted;
	}

	const int32 CtxIdx = FrameStack[StackIdx].ContextIndex;
	const uint64 FrameRootId = FrameStack[StackIdx].RootEventId;
	const uint64 FrameParentId = FrameStack[StackIdx].ParentEventId;
	const uint64 FrameEventId = FrameStack[StackIdx].EventId;
	const uint64 SrcInstId = SkillExecPool[CtxIdx].SourceInstanceId;
	const int32 OwnerSeat = SkillExecPool[CtxIdx].OwnerSeat;
	const FString SkillId = SkillExecPool[CtxIdx].SkillId;

	const FHKAtomicSourceBehavior* Behavior = BehaviorByInstanceId.Find(SrcInstId);
	if (Behavior == nullptr)
	{
		return EHKStepOutcome::Completed;
	}

	if (SkillExecPool[CtxIdx].bWaitingChildReturn)
	{
		SkillExecPool[CtxIdx].bWaitingChildReturn = false;
		if (!SkillExecPool[CtxIdx].bInAppendedPhase) ++SkillExecPool[CtxIdx].MainEffectIndex;
		else ++SkillExecPool[CtxIdx].AppendedEffectIndex;
		++FrameStack[StackIdx].Step;
		return EHKStepOutcome::Progressed;
	}

	if (!SkillExecPool[CtxIdx].bInAppendedPhase && SkillExecPool[CtxIdx].MainEffectIndex >= Behavior->MainEffects.Num())
	{
		SkillExecPool[CtxIdx].bInAppendedPhase = true;
		++FrameStack[StackIdx].Step;
		return EHKStepOutcome::Progressed;
	}
	if (SkillExecPool[CtxIdx].bInAppendedPhase && SkillExecPool[CtxIdx].AppendedEffectIndex >= Behavior->AppendedEffects.Num())
	{
		return EHKStepOutcome::Completed;
	}

	const bool bInAppended = SkillExecPool[CtxIdx].bInAppendedPhase;
	const int32 CurIdx = bInAppended ? SkillExecPool[CtxIdx].AppendedEffectIndex : SkillExecPool[CtxIdx].MainEffectIndex;
	const FHKAtomicEffectStep Eff = bInAppended ? Behavior->AppendedEffects[CurIdx] : Behavior->MainEffects[CurIdx];

	if (Players.IsValidIndex(OwnerSeat) && !Players[OwnerSeat].bAlive && !Eff.bExemptSourceDeathB289 && !SkillExecPool[CtxIdx].bHistoricalDeathException)
	{
		return EHKStepOutcome::Aborted;
	}

	if (Eff.bAskChoiceBeforeFinish && !SkillExecPool[CtxIdx].bChoiceAccepted)
	{
		SkillExecPool[CtxIdx].bWaitingChoice = true;
		FHKRequestOption Opt;
		Opt.OpaqueToken = NextOpaqueToken++;
		Opt.OptionKey = SkillId;
		Opt.PublicLabel = SkillId;
		OpenRequestForFrame(FrameEventId, EHKAtomicFrameKind::SkillTrigger, OwnerSeat, EHKRequestKind::SkillConfirm, true, SkillId, { Opt });
		return EHKStepOutcome::WaitingInput;
	}
	SkillExecPool[CtxIdx].bChoiceAccepted = false;

	const FString CountKey = FString::Printf(TEXT("%s:%s:%d"), *SkillId, bInAppended ? TEXT("App") : TEXT("Main"), CurIdx);

	// 先完成子帧/受控事实预检与预算压栈，成功后再计入 EffectExecCounts 与 EFF_EXEC 轨迹
	if (Eff.PushChildFrameKind != EHKAtomicFrameKind::None)
	{
		const int32 BizIdx = TypedBusinessPool.AddDefaulted();
		TypedBusinessPool[BizIdx].bActive = true;
		TypedBusinessPool[BizIdx].Kind = Eff.PushChildFrameKind;
		TypedBusinessPool[BizIdx].ActorSeat = OwnerSeat;
		TypedBusinessPool[BizIdx].TargetSeat = (OwnerSeat + 1) % SeatCount;
		TypedBusinessPool[BizIdx].ControlledTestKindToEmit = Eff.PublishTestKind;
		uint64 ChildId = 0ULL;
		if (!TryPushFrame(Eff.PushChildFrameKind, FrameEventId, BizIdx, OwnerSeat, false, ChildId))
		{
			TypedBusinessPool[BizIdx].bActive = false;
			return EHKStepOutcome::Faulted;
		}
		EffectExecCounts.FindOrAdd(CountKey) += 1;
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("EFF_EXEC"), OwnerSeat, INDEX_NONE, CurIdx, CountKey);
		SkillExecPool[CtxIdx].bWaitingChildReturn = true;
		++FrameStack[StackIdx].Step;
		return EHKStepOutcome::PushedChild;
	}

	if (Eff.HandlerId == TEXT("EFF_TEST_PUBLISH_FACT"))
	{
		FHKFactParticipants Parts;
		Parts.ActorSeat = OwnerSeat;
		Parts.AffectedSeat = (OwnerSeat + 1) % SeatCount;
		Parts.TurnOwnerSeat = TurnOwnerSeat;
		uint64 ChildWinId = 0ULL;
		FString Err;
		if (!TryPushControlledFactWindow(FrameEventId, Eff.PublishTestKind, Eff.IntTag, Parts, ChildWinId, Err, true))
		{
			if (Outcome != EHKBattleOutcome::Faulted)
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("EFF_TEST_PUBLISH_FACT"), Err);
			}
			return EHKStepOutcome::Faulted;
		}
		EffectExecCounts.FindOrAdd(CountKey) += 1;
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("EFF_EXEC"), OwnerSeat, INDEX_NONE, CurIdx, CountKey);
		SkillExecPool[CtxIdx].bWaitingChildReturn = true;
		++FrameStack[StackIdx].Step;
		return EHKStepOutcome::PushedChild;
	}

	EffectExecCounts.FindOrAdd(CountKey) += 1;
	AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("EFF_EXEC"), OwnerSeat, INDEX_NONE, CurIdx, CountKey);

	if (!bInAppended) ++SkillExecPool[CtxIdx].MainEffectIndex;
	else ++SkillExecPool[CtxIdx].AppendedEffectIndex;
	++FrameStack[StackIdx].Step;
	return EHKStepOutcome::Progressed;
}

EHKStepOutcome FHKAtomicKernel::StepTypedBusiness(int32 StackIdx)
{
	if (!ConsumePendingChildAt(StackIdx))
	{
		return EHKStepOutcome::Faulted;
	}

	const int32 CtxIdx = FrameStack[StackIdx].ContextIndex;
	const uint64 FrameRootId = FrameStack[StackIdx].RootEventId;
	const uint64 FrameParentId = FrameStack[StackIdx].ParentEventId;
	const uint64 FrameEventId = FrameStack[StackIdx].EventId;
	const EHKAtomicFrameKind FrameKind = FrameStack[StackIdx].Kind;

	if (TypedBusinessPool[CtxIdx].bChildEmitted)
	{
		++TypedBusinessPool[CtxIdx].ResumeCount;
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("BIZ_RESUME"), TypedBusinessPool[CtxIdx].ActorSeat, TypedBusinessPool[CtxIdx].TargetSeat, TypedBusinessPool[CtxIdx].ResumeCount, TEXT("Resumed"));
		++FrameStack[StackIdx].Step;
		return EHKStepOutcome::Completed;
	}

	if (TypedBusinessPool[CtxIdx].ControlledTestKindToEmit > 0)
	{
		const int32 EmitKind = TypedBusinessPool[CtxIdx].ControlledTestKindToEmit;
		FHKFactParticipants Parts;
		Parts.ActorSeat = TypedBusinessPool[CtxIdx].ActorSeat;
		Parts.AffectedSeat = TypedBusinessPool[CtxIdx].TargetSeat;
		Parts.TurnOwnerSeat = TurnOwnerSeat;
		uint64 ChildWinId = 0ULL;
		FString Err;
		if (!TryPushControlledFactWindow(FrameEventId, EmitKind, 0, Parts, ChildWinId, Err, true))
		{
			if (Outcome != EHKBattleOutcome::Faulted)
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("TypedBusiness"), Err);
			}
			return EHKStepOutcome::Faulted;
		}
		TypedBusinessPool[CtxIdx].bChildEmitted = true;
		++FrameStack[StackIdx].Step;
		return EHKStepOutcome::PushedChild;
	}

	if (!TypedBusinessPool[CtxIdx].bWaitingConfirm && FrameStack[StackIdx].Step == 0U)
	{
		TypedBusinessPool[CtxIdx].bWaitingConfirm = true;
		FHKRequestOption Opt;
		Opt.OpaqueToken = NextOpaqueToken++;
		Opt.OptionKey = TEXT("TypedBiz");
		Opt.PublicLabel = TEXT("TypedBiz");
		OpenRequestForFrame(FrameEventId, FrameKind, TypedBusinessPool[CtxIdx].ActorSeat, EHKRequestKind::SkillConfirm, true, TEXT("TypedBiz"), { Opt });
		return EHKStepOutcome::WaitingInput;
	}
	return EHKStepOutcome::Completed;
}

bool FHKAtomicKernel::RebuildCardSelectRequest(int32 StackIdx)
{
	const int32 CtxIdx = FrameStack[StackIdx].ContextIndex;
	const uint64 FrameEventId = FrameStack[StackIdx].EventId;
	SuspendedRequestFrameIds.RemoveSingle(FrameEventId);
	CardSelectPool[CtxIdx].TokenToEntityId.Reset();
	const TArray<int32>& TargetHand = Zones.GetHandCards(CardSelectPool[CtxIdx].TargetSeat);
	if (TargetHand.IsEmpty())
	{
		return false;
	}
	TArray<FHKRequestOption> Options;
	for (int32 Idx = 0; Idx < TargetHand.Num(); ++Idx)
	{
		FHKRequestOption Opt;
		Opt.OpaqueToken = NextOpaqueToken++;
		Opt.Zone = EHeroKillCardZone::Hand;
		Opt.bPublicCard = false;
		Opt.PublicEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
		Opt.PublicLabel = FString::Printf(TEXT("HandSlot_%d"), Idx);
		CardSelectPool[CtxIdx].TokenToEntityId.Add(Opt.OpaqueToken, TargetHand[Idx]);
		Options.Add(MoveTemp(Opt));
	}
	OpenRequestForFrame(FrameEventId, EHKAtomicFrameKind::CardSelect, CardSelectPool[CtxIdx].ResponderSeat, EHKRequestKind::SelectTargetCard, false, TEXT("SelectTargetCard"), MoveTemp(Options));
	return true;
}

EHKStepOutcome FHKAtomicKernel::StepCardSelect(int32 StackIdx)
{
	if (!ConsumePendingChildAt(StackIdx))
	{
		return EHKStepOutcome::Faulted;
	}
	const int32 CtxIdx = FrameStack[StackIdx].ContextIndex;
	if (FrameStack[StackIdx].Step == 0U || CardSelectPool[CtxIdx].bNeedRefresh)
	{
		CardSelectPool[CtxIdx].bNeedRefresh = false;
		++FrameStack[StackIdx].Step;
		if (!RebuildCardSelectRequest(StackIdx))
		{
			return EHKStepOutcome::Completed;
		}
		return EHKStepOutcome::WaitingInput;
	}
	return EHKStepOutcome::Completed;
}
