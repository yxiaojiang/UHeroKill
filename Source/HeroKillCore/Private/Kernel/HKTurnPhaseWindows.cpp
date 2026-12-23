// 版权与工程归属：HeroKill
// 职责：实现 FHKTurnPhaseKernel 的同包候选冻结、FHKWindowScheduler 完整接入（SpecialDependencies/自选序/双点重验/去重）、预算预留与决策门禁。
// 依赖：HKTurnPhaseKernel.h 与 UE Core。
// 生命周期边界：纯 C++ 窗口与决策单元，归属 FHKTurnPhaseKernel，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKTurnPhaseKernel.h"

void FHKTurnPhaseKernel::OpenRequestInternal(
	uint64 SourceEventId,
	int32 ResponderSeat,
	EHKRequestKind Kind,
	bool bCanDecline,
	const FString& PromptKey,
	TArray<FHKRequestOption> Options)
{
	OpenRequest.Reset();
	OpenRequest.bOpen = true;
	OpenRequest.BattleId = BattleId;
	OpenRequest.RequestSeq = NextRequestSeq++;
	OpenRequest.ResponderSeat = ResponderSeat;
	OpenRequest.SourceEventId = SourceEventId;
	OpenRequest.Kind = Kind;
	OpenRequest.bCanDecline = bCanDecline;
	OpenRequest.PromptKey = PromptKey;
	OpenRequest.Options = MoveTemp(Options);
}

bool FHKTurnPhaseKernel::DispatchSingleFact(
	EHKAtomicMoment Moment,
	EHKUnitKind UnitKind,
	uint64 UnitIndex,
	int32 ActorSeat,
	int32 AffectedSeat,
	int32 Amount,
	const FString& ReasonTag,
	bool bChargeBudget,
	uint64 ExplicitEventId,
	uint64 ExplicitRootEventId,
	uint64 ExplicitParentEventId)
{
	const uint64 EventId = (ExplicitEventId != 0ULL) ? ExplicitEventId : NextEventId++;
	const uint64 RootId = (ExplicitRootEventId != 0ULL)
		? ExplicitRootEventId
		: ((bRootBudgetOpen && Budget.ActiveRootEventId != 0ULL) ? Budget.ActiveRootEventId : EventId);

	FHKAtomicFactRecord Draft;
	Draft.BattleId = BattleId;
	Draft.RootEventId = RootId;
	Draft.ParentEventId = ExplicitParentEventId;
	Draft.EventId = EventId;
	Draft.CommitSeq = NextCommitSeq++;
	Draft.FactId = NextFactId++;
	Draft.Moment = Moment;
	Draft.UnitKind = UnitKind;
	Draft.UnitIndex = UnitIndex;
	Draft.Amount = Amount;
	Draft.ReasonTag = ReasonTag;
	Draft.Participants.ActorSeat = ActorSeat;
	Draft.Participants.AffectedSeat = AffectedSeat;
	Draft.Participants.TurnOwnerSeat = ActiveSeat;

	FHKAtomicFactRecord Frozen;
	FString BuildErr;
	if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, BuildErr))
	{
		SealFault(EHKFaultCode::InternalWriteFailure, TEXT("DispatchSingleFact"), BuildErr);
		return false;
	}
	return RecordAndDispatchFactPackage({ Frozen }, Draft.EventId, bChargeBudget);
}

bool FHKTurnPhaseKernel::RecordAndDispatchFactPackage(const TArray<FHKAtomicFactRecord>& Projections, uint64 ParentEventId, bool bChargeBudget)
{
	bool bAnyDispatchable = false;
	for (const FHKAtomicFactRecord& Fact : Projections)
	{
		const FHKAtomicMomentDescriptor* Desc = FHKAtomicCatalog::FindByMoment(Fact.Moment);
		if (Desc != nullptr && Desc->HasDispatchResponsibility())
		{
			bAnyDispatchable = true;
			break;
		}
	}

	if (bAnyDispatchable && bChargeBudget)
	{
		FString BudgetErr;
		if (!TryReserveAndConsumeBudgetSlot(TEXT("RecordAndDispatchFactPackage"), BudgetErr))
		{
			return false;
		}
	}

	for (const FHKAtomicFactRecord& Fact : Projections)
	{
		PublishedFacts.Add(Fact);
	}

	if (!bAnyDispatchable)
	{
		return true;
	}

	// 同包首个子效果执行前一次性冻结全部投影候选（确保同包中途新注册来源绝不追认）
	TArray<TArray<FHKCandidateEntry>> FrozenPerProj;
	Registry.FreezePackageCandidates(Projections, SeatCount, FrozenPerProj);

	FWindowWaitState Win;
	Win.bActive = true;
	Win.Projections = Projections;
	Win.FrozenCandidatesPerProjection = MoveTemp(FrozenPerProj);
	Win.ProjIdx = 0;
	Win.bSchedulerInitialized = false;
	WindowStack.Add(MoveTemp(Win));

	if (!bAdvancingWindows && !OpenRequest.bOpen)
	{
		TryAdvancePendingWindows();
	}
	return MatchEndKind != EHKMatchEndKind::Faulted;
}

bool FHKTurnPhaseKernel::RecheckHookCandidateRealtime(
	const FHKCandidateEntry& Cand,
	const FHKAtomicFactRecord& Fact,
	FString& OutReason) const
{
	OutReason.Reset();

	if (const EHKOpportunityStatus* GlobalSt = GlobalOpportunityStates.Find(Cand.OpportunityKey))
	{
		if (*GlobalSt != EHKOpportunityStatus::Pending && *GlobalSt != EHKOpportunityStatus::WaitingConfirm)
		{
			OutReason = TEXT("AlreadyHandledGlobally");
			return false;
		}
	}

	const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
	if (Inst == nullptr || Inst->SourceGeneration != Cand.SourceGeneration || !Inst->DisableTokens.IsEmpty())
	{
		OutReason = TEXT("SourceInvalidatedOrDisabled");
		return false;
	}

	const bool bDeathSnapOk = Cand.bHistoricalDeathException && Inst->bDeathSnapshotAvailable && !Inst->bDeathSnapshotConsumed;
	const bool bLeaveSnapOk = Cand.bHistoricalLeaveException && Inst->bLeaveSnapshotAvailable && !Inst->bLeaveSnapshotConsumed;
	const bool bAliveOk = Players.IsValidIndex(Cand.OwnerSeat) && Players[Cand.OwnerSeat].bAlive;
	if (!bDeathSnapOk && !bLeaveSnapOk)
	{
		if (!Inst->bActive || !bAliveOk)
		{
			OutReason = TEXT("InactiveOrDead");
			return false;
		}
	}

	if (!Registry.HasAvailableQuota(Cand.SourceInstanceId))
	{
		OutReason = TEXT("QuotaExhausted");
		return false;
	}

	const FHKTurnHookBehavior* BehaviorPtr = HookBehaviorBySourceId.Find(Cand.SourceInstanceId);
	if (BehaviorPtr == nullptr)
	{
		OutReason = TEXT("MissingBehavior");
		return false;
	}

	// 阶段定向过滤：若钩子限定了具体阶段，仅在匹配阶段可执行
	if (BehaviorPtr->RequiredPhase.IsSet() && CurrentPhase != BehaviorPtr->RequiredPhase.GetValue())
	{
		OutReason = TEXT("PhaseMismatch");
		return false;
	}

	// 强运过滤排除原因的 M07
	if (BehaviorPtr->bFilterOutExcludedEmptyHand && Fact.Moment == EHKAtomicMoment::M07
		&& Fact.ReasonTag.StartsWith(TEXT("Excluded:")))
	{
		OutReason = TEXT("ExcludedEmptyHandReason");
		return false;
	}

	// D01 替摸互斥：首个替摸一旦成立，同窗后续替摸候选全部跳过（零询问、零扣额度、零日志）
	if (Fact.Moment == EHKAtomicMoment::D01 && BehaviorPtr->ActionKind == EHKTurnHookActionKind::ReplaceNormalDraw
		&& bPendingDrawReplaced)
	{
		OutReason = TEXT("DrawAlreadyReplaced");
		return false;
	}

	// 争抢弃牌实时重验：目标牌必须仍在弃牌堆
	if (BehaviorPtr->ActionKind == EHKTurnHookActionKind::ClaimDiscardedCard)
	{
		const int32 TargetCardId = Fact.EntityCardIds.IsEmpty() ? 0 : Fact.EntityCardIds[0];
		const FHeroKillEntityCard* Entity = Zones.FindEntityCard(TargetCardId);
		if (Entity == nullptr || Entity->Location.Zone != EHeroKillCardZone::DiscardPile)
		{
			OutReason = TEXT("ClaimTargetNotInDiscard");
			return false;
		}
	}

	return true;
}

bool FHKTurnPhaseKernel::TryAdvancePendingWindows()
{
	if (bAdvancingWindows)
	{
		return false;
	}
	bAdvancingWindows = true;

	while (!WindowStack.IsEmpty())
	{
		if (OpenRequest.bOpen || MatchEndKind != EHKMatchEndKind::InProgress)
		{
			bAdvancingWindows = false;
			return false;
		}

		const int32 TopIdx = WindowStack.Num() - 1;
		if (WindowStack[TopIdx].ProjIdx >= WindowStack[TopIdx].Projections.Num())
		{
			WindowStack.Pop();
			TryCompletePendingBusiness();
			continue;
		}

		const int32 ProjIdx = WindowStack[TopIdx].ProjIdx;
		const FHKAtomicFactRecord CurrentFact = WindowStack[TopIdx].Projections[ProjIdx];

		if (!WindowStack[TopIdx].bSchedulerInitialized)
		{
			TArray<FHKCandidateEntry> Cands = WindowStack[TopIdx].FrozenCandidatesPerProjection[ProjIdx];
			if (!SpecialDependencies.IsEmpty() && Cands.Num() > 1)
			{
				// 按已通过无环校验的 SpecialDependencies 计算专项拓扑阶，确保前置技能先于后置技能
				TMap<FString, int32> RankBySkill;
				for (const FHKSpecialDepEdge& Edge : SpecialDependencies)
				{
					RankBySkill.FindOrAdd(Edge.BeforeSkillId, 0);
					RankBySkill.FindOrAdd(Edge.AfterSkillId, 0);
				}
				for (int32 Iter = 0; Iter < SpecialDependencies.Num(); ++Iter)
				{
					bool bChanged = false;
					for (const FHKSpecialDepEdge& Edge : SpecialDependencies)
					{
						// SortCandidatesB68 按 SpecialDepOrder 降序（大值优先），故前置技能须大于后置技能
						const int32 AfterRank = RankBySkill.FindRef(Edge.AfterSkillId);
						int32& BeforeRank = RankBySkill.FindOrAdd(Edge.BeforeSkillId);
						if (BeforeRank <= AfterRank)
						{
							BeforeRank = AfterRank + 1;
							bChanged = true;
						}
					}
					if (!bChanged) break;
				}
				for (FHKCandidateEntry& Cand : Cands)
				{
					if (const int32* DepRank = RankBySkill.Find(Cand.SkillId))
					{
						Cand.SpecialDepOrder = *DepRank;
					}
				}
			}
			WindowStack[TopIdx].Scheduler.OpenWindow(CurrentFact.FactId, ActiveSeat, SeatCount, MoveTemp(Cands));
			for (const FHKCandidateEntry& Cand : WindowStack[TopIdx].Scheduler.GetOrderedCandidates())
			{
				if (const EHKOpportunityStatus* PrevSt = GlobalOpportunityStates.Find(Cand.OpportunityKey))
				{
					if (*PrevSt != EHKOpportunityStatus::Pending)
					{
						WindowStack[TopIdx].Scheduler.SetOpportunityStatus(Cand.OpportunityKey, *PrevSt);
					}
				}
			}
			WindowStack[TopIdx].bSchedulerInitialized = true;
		}

		// 先按实时重验淘汰失效项（争抢弃牌失效记录日志，不扣额度）
		for (const FHKCandidateEntry& Cand : WindowStack[TopIdx].Scheduler.GetOrderedCandidates())
		{
			EHKOpportunityStatus St = EHKOpportunityStatus::Pending;
			if (WindowStack[TopIdx].Scheduler.IsOpportunityAlreadyHandled(Cand.OpportunityKey, St))
			{
				continue;
			}
			FString Reason;
			if (!RecheckHookCandidateRealtime(Cand, CurrentFact, Reason))
			{
				if (Reason == TEXT("ClaimTargetNotInDiscard"))
				{
					ExecutionLog.Add(FString::Printf(TEXT("ClaimSkipped:%s:Seat%d"), *Cand.SkillId, Cand.OwnerSeat));
				}
				WindowStack[TopIdx].Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
				GlobalOpportunityStates.FindOrAdd(Cand.OpportunityKey) = EHKOpportunityStatus::Invalidated;
			}
		}

		auto IsExecutableNow = [this, &CurrentFact](const FHKCandidateEntry& Entry) -> bool
		{
			FString Reason;
			return RecheckHookCandidateRealtime(Entry, CurrentFact, Reason);
		};

		int32 OrderSeat = INDEX_NONE;
		TArray<FHKCandidateEntry> TieGroup;
		if (WindowStack[TopIdx].Scheduler.NeedsOwnerOrderChoice(IsExecutableNow, OrderSeat, TieGroup))
		{
			WindowStack[TopIdx].bWaitingOrderChoice = true;
			WindowStack[TopIdx].TokenToInstanceId.Reset();
			TArray<FHKRequestOption> Options;
			for (const FHKCandidateEntry& Cand : TieGroup)
			{
				FHKRequestOption Opt;
				Opt.OpaqueToken = NextOpaqueToken++;
				Opt.OptionKey = Cand.SkillId;
				Opt.PublicLabel = Cand.SkillId;
				WindowStack[TopIdx].TokenToInstanceId.Add(Opt.OpaqueToken, Cand.SourceInstanceId);
				Options.Add(MoveTemp(Opt));
			}
			OpenRequestInternal(CurrentFact.EventId, OrderSeat, EHKRequestKind::SkillOrderChoice, false, TEXT("OrderChoice"), MoveTemp(Options));
			bAdvancingWindows = false;
			return false;
		}

		FHKCandidateEntry NextCand;
		bool bClosed = false;
		const bool bHasNext = WindowStack[TopIdx].Scheduler.TrySelectNextExecutable(
			[this, &CurrentFact](const FHKCandidateEntry& Entry, bool& bOutTransient, FString& OutReason) -> bool
			{
				bOutTransient = false;
				return RecheckHookCandidateRealtime(Entry, CurrentFact, OutReason);
			},
			NextCand,
			bClosed);

		if (!bHasNext || bClosed)
		{
			++WindowStack[TopIdx].ProjIdx;
			WindowStack[TopIdx].bSchedulerInitialized = false;
			continue;
		}

		const FHKTurnHookBehavior* BehaviorPtr = HookBehaviorBySourceId.Find(NextCand.SourceInstanceId);
		if (BehaviorPtr == nullptr)
		{
			WindowStack[TopIdx].Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::Invalidated);
			GlobalOpportunityStates.FindOrAdd(NextCand.OpportunityKey) = EHKOpportunityStatus::Invalidated;
			continue;
		}
		const FHKTurnHookBehavior Behavior = *BehaviorPtr;

		if (Behavior.bAskConfirm)
		{
			WindowStack[TopIdx].bWaitingConfirm = true;
			WindowStack[TopIdx].WaitingCand = NextCand;
			WindowStack[TopIdx].Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::WaitingConfirm);
			FHKRequestOption Opt;
			Opt.OpaqueToken = NextOpaqueToken++;
			Opt.OptionKey = NextCand.SkillId;
			Opt.PublicLabel = NextCand.SkillId;
			OpenRequestInternal(CurrentFact.EventId, NextCand.OwnerSeat, EHKRequestKind::SkillConfirm, !NextCand.bMandatory, NextCand.SkillId, { Opt });
			bAdvancingWindows = false;
			return false;
		}

		WindowStack[TopIdx].Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::Completed);
		GlobalOpportunityStates.FindOrAdd(NextCand.OpportunityKey) = EHKOpportunityStatus::Completed;
		ExecuteHookAction(NextCand, Behavior, CurrentFact);
	}

	bAdvancingWindows = false;
	ResumeAfterAllWindowsCleared();
	return MatchEndKind != EHKMatchEndKind::Faulted;
}

void FHKTurnPhaseKernel::ExecuteHookAction(
	const FHKCandidateEntry& Cand,
	const FHKTurnHookBehavior& Behavior,
	const FHKAtomicFactRecord& Fact)
{
	// 动作执行前预留预算，确保任何触发链（含强运循环）均受 256 根预算保护
	FString BudgetErr;
	if (!TryReserveAndConsumeBudgetSlot(Cand.SkillId, BudgetErr))
	{
		return;
	}

	// 执行前再次核对动作前置条件，失败零扣额度、零写 Exec 日志
	if (Behavior.ActionKind == EHKTurnHookActionKind::ClaimDiscardedCard)
	{
		const int32 TargetCardId = Fact.EntityCardIds.IsEmpty() ? 0 : Fact.EntityCardIds[0];
		const FHeroKillEntityCard* Entity = Zones.FindEntityCard(TargetCardId);
		if (Entity == nullptr || Entity->Location.Zone != EHeroKillCardZone::DiscardPile)
		{
			ExecutionLog.Add(FString::Printf(TEXT("ClaimSkipped:%s:Seat%d"), *Cand.SkillId, Cand.OwnerSeat));
			return;
		}
	}
	if (Behavior.ActionKind == EHKTurnHookActionKind::ReplaceNormalDraw && bPendingDrawReplaced)
	{
		return;
	}

	FString QuotaErr;
	if (!Registry.TryConsumeQuota(Cand.SourceInstanceId, QuotaErr))
	{
		return;
	}
	if (Cand.bHistoricalDeathException) Registry.MarkHistoricalSnapshotConsumed(Cand.SourceInstanceId, true);
	if (Cand.bHistoricalLeaveException) Registry.MarkHistoricalSnapshotConsumed(Cand.SourceInstanceId, false);
	ExecutionLog.Add(FString::Printf(TEXT("Exec:%s:Seat%d"), *Cand.SkillId, Cand.OwnerSeat));

	const uint64 TriggerRootId = (Fact.RootEventId != 0ULL)
		? Fact.RootEventId
		: ((bRootBudgetOpen && Budget.ActiveRootEventId != 0ULL) ? Budget.ActiveRootEventId : Fact.EventId);
	const uint64 TriggerParentId = Fact.EventId;

	switch (Behavior.ActionKind)
	{
	case EHKTurnHookActionKind::ReplaceNormalDraw:
	{
		bPendingDrawReplaced = true;
		DispatchSingleFact(EHKAtomicMoment::D02, EHKUnitKind::PerPhase, static_cast<uint64>(TurnNumber),
			Cand.OwnerSeat, Cand.OwnerSeat, 0,
			Behavior.bCancelJudgeAfterReplace ? TEXT("ReplaceCancelledJudge") : TEXT("ReplaceDraw"),
			false, 0ULL, TriggerRootId, TriggerParentId);
		break;
	}
	case EHKTurnHookActionKind::ModifyNormalDrawDelta:
	{
		PendingDrawModifierDelta += Behavior.IntParam;
		break;
	}
	case EHKTurnHookActionKind::ExtraDrawCards:
	case EHKTurnHookActionKind::EndPhaseBonusDraw:
	{
		const int32 DrawCount = FMath::Max(1, Behavior.IntParam);
		FHKDrawWriteInput DrawIn;
		DrawIn.RootEventId = TriggerRootId;
		DrawIn.ParentEventId = TriggerParentId;
		DrawIn.ActorSeat = Cand.OwnerSeat;
		DrawIn.BeneficiarySeat = Cand.OwnerSeat;
		DrawIn.RequestedCount = DrawCount;
		DrawIn.Reason = EHKCardMoveReason::ExtraDraw;
		DrawIn.DestinationKind = EHKDrawDestinationKind::OwnerHand;
		DrawIn.ReasonTag = (Behavior.ActionKind == EHKTurnHookActionKind::EndPhaseBonusDraw)
			? TEXT("EndPhaseBonusDraw") : TEXT("ExtraDraw");
		FHKCardMoveWriteResult DrawRes;
		FString DrawErr;
		TryCommitDraw(DrawIn, DrawRes, DrawErr);
		break;
	}
	case EHKTurnHookActionKind::LuckyEmptyHandDrawTwo:
	{
		FHKDrawWriteInput DrawIn;
		DrawIn.RootEventId = TriggerRootId;
		DrawIn.ParentEventId = TriggerParentId;
		DrawIn.ActorSeat = Cand.OwnerSeat;
		DrawIn.BeneficiarySeat = Cand.OwnerSeat;
		DrawIn.RequestedCount = (Behavior.IntParam > 0) ? Behavior.IntParam : 2;
		DrawIn.Reason = EHKCardMoveReason::ExtraDraw;
		DrawIn.DestinationKind = EHKDrawDestinationKind::OwnerHand;
		DrawIn.ReasonTag = TEXT("LuckyEmptyHandDraw");
		FHKCardMoveWriteResult DrawRes;
		FString DrawErr;
		TryCommitDraw(DrawIn, DrawRes, DrawErr);
		break;
	}
	case EHKTurnHookActionKind::ClaimDiscardedCard:
	{
		const int32 TargetCardId = Fact.EntityCardIds.IsEmpty() ? 0 : Fact.EntityCardIds[0];
		const FHeroKillEntityCard* Entity = Zones.FindEntityCard(TargetCardId);
		if (Entity != nullptr && Entity->Location.Zone == EHeroKillCardZone::DiscardPile)
		{
			FHKCardMoveWriteInput ClaimIn;
			ClaimIn.RootEventId = TriggerRootId;
			ClaimIn.ParentEventId = TriggerParentId;
			ClaimIn.ActorSeat = Cand.OwnerSeat;
			ClaimIn.Reason = EHKCardMoveReason::StealTake;
			ClaimIn.ReasonTag = TEXT("ClaimDiscard");
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = TargetCardId;
			Item.FromLocation = Entity->Location;
			Item.ToLocation = FHeroKillCardLocation::MakeHand(Cand.OwnerSeat);
			ClaimIn.BatchRequest.Items.Add(Item);
			FHKCardMoveWriteResult ClaimRes;
			FString ClaimErr;
			TryCommitMoveBatch(MoveTemp(ClaimIn), ClaimRes, ClaimErr);
		}
		break;
	}
	case EHKTurnHookActionKind::ScheduleSkipSeatFullTurn:
	{
		FString SkipErr;
		if (Behavior.TargetSeatParam != INDEX_NONE)
		{
			ScheduleSkipFullTurn(Behavior.TargetSeatParam, TEXT("EndPhaseSelectSkipTurn"), SkipErr);
		}
		break;
	}
	default:
		break;
	}
}

void FHKTurnPhaseKernel::ResumeAfterAllWindowsCleared()
{
	if (OpenRequest.bOpen || !WindowStack.IsEmpty() || MatchEndKind != EHKMatchEndKind::InProgress)
	{
		return;
	}

	TryCompletePendingBusiness();
	if (OpenRequest.bOpen || !WindowStack.IsEmpty() || MatchEndKind != EHKMatchEndKind::InProgress)
	{
		return;
	}

	if (SeqDiscard.bActive)
	{
		StepSequentialDiscard();
		return;
	}

	if (ResumeStep != EHKTurnResumeStep::None)
	{
		PumpTurnStateMachine();
	}
	CloseRootBudgetIfIdle();
}

bool FHKTurnPhaseKernel::SubmitDecision(const FHKTurnDecisionSubmission& Submission, FString& OutError)
{
	OutError.Reset();
	if (!bStarted || MatchEndKind != EHKMatchEndKind::InProgress || !OpenRequest.bOpen)
	{
		OutError = TEXT("当前无开放请求或对局非运行态。");
		return false;
	}
	if (Submission.BattleId != OpenRequest.BattleId
		|| Submission.RequestSeq != OpenRequest.RequestSeq
		|| Submission.ResponderSeat != OpenRequest.ResponderSeat
		|| Submission.Kind != OpenRequest.Kind)
	{
		OutError = TEXT("请求五元组身份不匹配，零副作用拒绝并保留原请求。");
		return false;
	}

	uint64 ExpectedSourceEventId = OpenRequest.SourceEventId;
	if (!WindowStack.IsEmpty())
	{
		const FWindowWaitState& TopWin = WindowStack.Last();
		if (TopWin.ProjIdx < TopWin.Projections.Num())
		{
			ExpectedSourceEventId = TopWin.Projections[TopWin.ProjIdx].EventId;
		}
	}
	else if (SeqDiscard.bActive)
	{
		ExpectedSourceEventId = SeqDiscard.RootEventId;
	}
	if (OpenRequest.SourceEventId != ExpectedSourceEventId)
	{
		OutError = TEXT("请求所属源事件与当前窗口不匹配，零副作用拒绝并保留原请求。");
		return false;
	}

	// 不可放弃的强制请求与选牌请求严格拒绝 bAccept == false（保留原请求零副作用）
	if (!OpenRequest.bCanDecline && !Submission.bAccept && OpenRequest.Kind != EHKRequestKind::SkillOrderChoice)
	{
		OutError = TEXT("当前请求不可放弃，必须提交合法接受决策。");
		return false;
	}

	if (OpenRequest.Kind == EHKRequestKind::SelectTargetCard && SeqDiscard.bActive)
	{
		if (!Submission.bAccept)
		{
			OutError = TEXT("选牌请求不可传入 bAccept=false。");
			return false;
		}
		const int32* EntityPtr = SeqDiscard.TokenToEntityId.Find(Submission.ChosenToken);
		if (EntityPtr == nullptr)
		{
			OutError = TEXT("选择令牌无效或已过期，拒绝提交并保留原请求。");
			return false;
		}
		const int32 ChosenEntityId = *EntityPtr;
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(ChosenEntityId);
		if (Card == nullptr)
		{
			OutError = TEXT("所选实体牌已不存在。");
			return false;
		}

		OpenRequest.Reset();
		SeqDiscard.TokenToEntityId.Reset();
		++SeqDiscard.CompletedCount;

		FHKCardMoveWriteInput DiscIn;
		DiscIn.RootEventId = SeqDiscard.RootEventId;
		DiscIn.ParentEventId = SeqDiscard.RootEventId;
		DiscIn.ActorSeat = SeqDiscard.ActorSeat;
		DiscIn.Reason = EHKCardMoveReason::DiscardEffect;
		DiscIn.ReasonTag = TEXT("SequentialDiscard");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = ChosenEntityId;
		Item.FromLocation = Card->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		DiscIn.BatchRequest.Items.Add(Item);

		FHKCardMoveWriteResult DiscRes;
		if (!TryCommitMoveBatch(MoveTemp(DiscIn), DiscRes, OutError))
		{
			return false;
		}

		if (!OpenRequest.bOpen && WindowStack.IsEmpty())
		{
			StepSequentialDiscard();
		}
		return true;
	}

	if (OpenRequest.Kind == EHKRequestKind::SkillOrderChoice && !WindowStack.IsEmpty())
	{
		const int32 TopIdx = WindowStack.Num() - 1;
		const FHKAtomicFactRecord CurrentFact = WindowStack[TopIdx].Projections[WindowStack[TopIdx].ProjIdx];
		auto IsExecutableNow = [this, &CurrentFact](const FHKCandidateEntry& Entry) -> bool
		{
			FString Reason;
			return RecheckHookCandidateRealtime(Entry, CurrentFact, Reason);
		};
		TArray<uint64> OrderedIds = Submission.OrderedInstanceIds;
		bool bAllTokens = !OrderedIds.IsEmpty();
		for (const uint64 MaybeToken : OrderedIds)
		{
			if (!WindowStack[TopIdx].TokenToInstanceId.Contains(MaybeToken))
			{
				bAllTokens = false;
				break;
			}
		}
		if (bAllTokens)
		{
			for (uint64& TokenOrId : OrderedIds)
			{
				TokenOrId = WindowStack[TopIdx].TokenToInstanceId.FindRef(TokenOrId);
			}
		}
		if (!WindowStack[TopIdx].Scheduler.TryApplyOwnerOrderChoice(
			Submission.ResponderSeat, OrderedIds, IsExecutableNow, OutError))
		{
			return false;
		}
		WindowStack[TopIdx].bWaitingOrderChoice = false;
		OpenRequest.Reset();
		TryAdvancePendingWindows();
		return true;
	}

	if (OpenRequest.Kind == EHKRequestKind::SkillConfirm && !WindowStack.IsEmpty())
	{
		if (Submission.bAccept && !OpenRequest.Options.IsEmpty() && Submission.ChosenToken != 0ULL
			&& Submission.ChosenToken != OpenRequest.Options[0].OpaqueToken)
		{
			OutError = TEXT("确认令牌不匹配，零副作用拒绝并保留原请求。");
			return false;
		}
		const int32 TopIdx = WindowStack.Num() - 1;
		const FHKCandidateEntry WaitingCand = WindowStack[TopIdx].WaitingCand;
		const FHKAtomicFactRecord CurrentFact = WindowStack[TopIdx].Projections[WindowStack[TopIdx].ProjIdx];
		WindowStack[TopIdx].bWaitingConfirm = false;
		OpenRequest.Reset();

		if (!Submission.bAccept)
		{
			WindowStack[TopIdx].Scheduler.MarkSingleItemDeclined(WaitingCand.OpportunityKey);
			GlobalOpportunityStates.FindOrAdd(WaitingCand.OpportunityKey) = EHKOpportunityStatus::Declined;
			TryAdvancePendingWindows();
			return true;
		}

		// 确认后第二次实时重验：若等待期间失效（如被禁用、离场、超额度或替摸已成立），直接跳过零扣额度
		FString RecheckReason;
		if (!RecheckHookCandidateRealtime(WaitingCand, CurrentFact, RecheckReason))
		{
			WindowStack[TopIdx].Scheduler.SetOpportunityStatus(WaitingCand.OpportunityKey, EHKOpportunityStatus::Invalidated);
			GlobalOpportunityStates.FindOrAdd(WaitingCand.OpportunityKey) = EHKOpportunityStatus::Invalidated;
			TryAdvancePendingWindows();
			return true;
		}

		FHKTurnHookBehavior HookCopy;
		if (const FHKTurnHookBehavior* Found = HookBehaviorBySourceId.Find(WaitingCand.SourceInstanceId))
		{
			HookCopy = *Found;
		}
		WindowStack[TopIdx].Scheduler.SetOpportunityStatus(WaitingCand.OpportunityKey, EHKOpportunityStatus::Completed);
		GlobalOpportunityStates.FindOrAdd(WaitingCand.OpportunityKey) = EHKOpportunityStatus::Completed;

		if (HookCopy.ActionKind != EHKTurnHookActionKind::None)
		{
			ExecuteHookAction(WaitingCand, HookCopy, CurrentFact);
		}
		TryAdvancePendingWindows();
		return true;
	}

	OutError = TEXT("未识别的活动请求类型。");
	return false;
}
