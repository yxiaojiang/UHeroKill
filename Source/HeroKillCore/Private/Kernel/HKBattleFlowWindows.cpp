// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的事实发布与写点包装、三分离全场监听窗、顺次三区多弃、观察者视图与测试受限入口。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::CanSeatPayDiscardCost(int32 Seat, int32 RequiredCount) const
{
	if (RequiredCount <= 0)
	{
		return true;
	}
	return (Zones.GetHandCards(Seat).Num() + Zones.GetAllEquipmentCards(Seat).Num()) >= RequiredCount;
}

int32 FHKBattleFlowKernel::GetEffectiveListenerCostCount(const FHKFlowListenerSpec& Spec, const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact) const
{
	if (Spec.Action == EHKFlowListenerAction::LoadoutSkill)
	{
		FHKEffectiveSkill Effective;
		FString IgnoredReason;
		return EvaluateLoadoutTrigger(Inst, Fact, Effective, IgnoredReason) ? Effective.GetTotalCostCount() : 0;
	}
	const int32 BaseCost = Spec.bRequireDiscardCost ? 1 : 0;
	if (Inst.Spec.SkillId.IsEmpty())
	{
		return BaseCost;
	}
	const FHKSealEffectiveSnapshot Snap = SealLinkage.ResolveEffectiveSnapshot(
		Inst.Spec.OwnerSeat, Inst.Spec.SkillId, Inst.Spec.LimitPerTurn, BaseCost, Spec.Registration.bMandatory, Registry);
	return FMath::Max(0, Snap.EffectiveCostDiscardCount);
}

bool FHKBattleFlowKernel::IsMandatoryListenerBlockedByCost(const FHKFlowListenerSpec& Spec, const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact, FString& OutReason) const
{
	if (!Spec.Registration.bMandatory || Spec.Action == EHKFlowListenerAction::LoadoutSkill || GetEffectiveListenerCostCount(Spec, Inst, Fact) <= 0)
	{
		return false;
	}
	OutReason = FString::Printf(TEXT("强制触发技能 %s 不支持需要玩家选牌的费用配置"), *Inst.Spec.SkillId);
	return true;
}

void FHKBattleFlowKernel::LogIsolatedListener(const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact, const FString& Reason)
{
	if (Reason.IsEmpty())
	{
		return;
	}
	ExecutionLog.AddUnique(FString::Printf(TEXT("ListenerSkipped:Fact=%llu:Source=%llu:Skill=%s:Seat=%d:%s"),
		Fact.FactId, Inst.SourceInstanceId, *Inst.Spec.SkillId, Inst.Spec.OwnerSeat, *Reason));
}

bool FHKBattleFlowKernel::IsListenerCandidateCurrentlyExecutable(const FHKCandidateEntry& Entry, const FHKAtomicFactRecord& Fact, bool& bOutTransientShortage, FString& OutReason) const
{
	bOutTransientShortage = false;
	const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Entry.SourceInstanceId);
	const FHKSourceInstance* Inst = Registry.FindInstance(Entry.SourceInstanceId);
	const bool bDeathExExempt = Entry.bHistoricalDeathException
		&& Inst && Inst->Spec.bDeathExclusive
		&& Inst->bDeathSnapshotAvailable && !Inst->bDeathSnapshotConsumed;
	if (!Spec || !Inst || (!Inst->bActive && !bDeathExExempt) || (!Inst->bOwnerAlive && !bDeathExExempt)
		|| Inst->SourceGeneration != Entry.SourceGeneration || Inst->DisableTokens.Num() > 0)
	{
		OutReason = TEXT("来源已离场/封锁/阵亡");
		return false;
	}
	if (IsMandatoryListenerBlockedByCost(*Spec, *Inst, Fact, OutReason))
	{
		return false;
	}
	if (Spec->Action == EHKFlowListenerAction::LoadoutSkill)
	{
		FHKEffectiveSkill Effective;
		if (!EvaluateLoadoutTrigger(*Inst, Fact, Effective, OutReason))
		{
			return false;
		}
	}
	if (!HasAvailableQuotaWithSeals(*Inst))
	{
		OutReason = TEXT("来源本回合或整局限次已耗尽");
		return false;
	}
	const int32 EffCost = GetEffectiveListenerCostCount(*Spec, *Inst, Fact);
	if (EffCost > 0 && !CanSeatPayDiscardCost(Entry.OwnerSeat, EffCost))
	{
		bOutTransientShortage = true;
		OutReason = TEXT("当前无可用手牌或装备牌支付监听费用");
		return false;
	}
	return true;
}

void FHKBattleFlowKernel::CollectFilteredCandidatesForFact(
	const FHKAtomicFactRecord& Fact,
	TArray<FHKCandidateEntry>& OutFiltered,
	TArray<TPair<uint64, FString>>* OutIsolated) const
{
	OutFiltered.Reset();
	TArray<FHKCandidateEntry> RawCands;
	TArray<FHKCandidateExclusion> Excls;
	Registry.CollectCandidates(Fact, SeatCount, RawCands, Excls);
	for (const FHKCandidateEntry& Cand : RawCands)
	{
		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
		const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
		const bool bDeathExExempt = Cand.bHistoricalDeathException
			&& Inst && Inst->Spec.bDeathExclusive
			&& Inst->bDeathSnapshotAvailable && !Inst->bDeathSnapshotConsumed;
		if (!Spec || !Inst || (!IsSeatAlive(Cand.OwnerSeat) && !bDeathExExempt))
		{
			continue;
		}
		if (!HasAvailableQuotaWithSeals(*Inst))
		{
			continue;
		}
		if (Spec->RequiredPhase.IsSet() && CurrentPhase != Spec->RequiredPhase.GetValue())
		{
			continue;
		}
		if (Spec->bNeedEmptyHandNonExcluded
			&& (Fact.ReasonTag.Contains(TEXT("ExcludedFromLucky")) || Fact.ReasonTag.StartsWith(TEXT("Excluded:"))))
		{
			continue;
		}
		if (Spec->bExcludeSelfDamage && Fact.Participants.OriginalSourceSeat == Fact.Participants.FinalDamagedSeat)
		{
			continue;
		}
		if (Spec->bAllowOnStrikeDamageOnly && !Fact.ReasonTag.Contains(TEXT("Cat=Strike")))
		{
			continue;
		}
		if (Spec->bAllowOnStrikeOrDuelOnly && !Fact.ReasonTag.Contains(TEXT("Cat=Strike")) && !Fact.ReasonTag.Contains(TEXT("Cat=Duel")))
		{
			continue;
		}
		if (Spec->bRequireSourceAlive && (Fact.Participants.bExplicitSourceless || !IsSeatAlive(Fact.Participants.OriginalSourceSeat)))
		{
			continue;
		}
		// 强制技能带选牌费用，或配装技能当前定义不可执行时整项隔离：零消耗、零计次、零抽样，父流程继续。
		FString IsolateReason;
		bool bIsolated = IsMandatoryListenerBlockedByCost(*Spec, *Inst, Fact, IsolateReason);
		if (!bIsolated && Spec->Action == EHKFlowListenerAction::LoadoutSkill)
		{
			FHKEffectiveSkill Effective;
			bIsolated = !EvaluateLoadoutTrigger(*Inst, Fact, Effective, IsolateReason);
		}
		if (bIsolated)
		{
			if (OutIsolated)
			{
				OutIsolated->Emplace(Cand.SourceInstanceId, IsolateReason);
			}
			continue;
		}
		OutFiltered.Add(Cand);
	}
}

bool FHKBattleFlowKernel::HasAnyExecutableListenerForProjections(const TArray<FHKAtomicFactRecord>& Projections) const
{
	TArray<FHKCandidateEntry> Cands;
	for (const FHKAtomicFactRecord& Fact : Projections)
	{
		CollectFilteredCandidatesForFact(Fact, Cands);
		for (const FHKCandidateEntry& Cand : Cands)
		{
			bool bTransient = false;
			FString Reason;
			if (IsListenerCandidateCurrentlyExecutable(Cand, Fact, bTransient, Reason))
			{
				return true;
			}
		}
	}
	return false;
}

bool FHKBattleFlowKernel::PreviewCardMoveNeedsWindow(const FHKCardMoveWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError) const
{
	bOutNeedsWindow = false;
	FHeroKillCardZoneManager PreviewZones = Zones;
	FHKSourceRegistry PreviewRegistry = Registry;
	TMap<int32, uint64> PreviewEquip = EquipEntityToSourceId;
	TMap<int32, FHKDelayedCardBinding> PreviewDelayed = DelayedBindings;
	uint64 PreviewFactId = NextFactId;
	const FHKCardMoveWriteResult PreviewRes = FHKCardMoveWritePoint::CommitMoveBatch(
		PreviewZones, PreviewRegistry, PreviewEquip, PreviewDelayed, PreviewFactId, Input);
	if (!PreviewRes.bSuccess)
	{
		OutError = PreviewRes.ErrorReason;
		return false;
	}
	if (bPushWindow)
	{
		bOutNeedsWindow = HasAnyExecutableListenerForProjections(PreviewRes.Projections);
	}
	return true;
}

bool FHKBattleFlowKernel::PreviewDrawNeedsWindow(const FHKDrawWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError) const
{
	bOutNeedsWindow = false;
	FHeroKillCardZoneManager PreviewZones = Zones;
	FHeroKillBattleRng PreviewRng = Rng;
	uint64 PreviewFactId = NextFactId;
	const FHKCardMoveWriteResult PreviewRes = FHKCardMoveWritePoint::CommitDraw(
		PreviewZones, PreviewRng, PreviewFactId, Input);
	if (!PreviewRes.bSuccess)
	{
		OutError = PreviewRes.ErrorReason;
		return false;
	}
	if (bPushWindow)
	{
		bOutNeedsWindow = HasAnyExecutableListenerForProjections(PreviewRes.Projections);
	}
	return true;
}

bool FHKBattleFlowKernel::PublishAndPushWindow(
	const TArray<FHKAtomicFactRecord>& Projections,
	uint64 ParentEventId,
	bool bChargeBudget,
	FString& OutError,
	bool bUseReservedSlot,
	const TArray<TArray<FHKCandidateEntry>>* FrozenCandidates)
{
	if (Projections.Num() == 0)
	{
		return true;
	}

	bool bHasAnyMatchingListener = false;
	if (FrozenCandidates && FrozenCandidates->Num() == Projections.Num())
	{
		for (const TArray<FHKCandidateEntry>& List : *FrozenCandidates)
		{
			if (List.Num() > 0)
			{
				bHasAnyMatchingListener = true;
				break;
			}
		}
	}
	else
	{
		bHasAnyMatchingListener = HasAnyExecutableListenerForProjections(Projections);
	}

	if (bHasAnyMatchingListener && bChargeBudget && !bUseReservedSlot)
	{
		if (Budget.UsedCount + Budget.ReservedCount + 1 > Budget.MaxBudget)
		{
			OutError = FString::Printf(TEXT("根预算超限（已用 %d + 已预留 %d + 需要 1 > 上限 %d），来源：PostEventWindow"),
				Budget.UsedCount, Budget.ReservedCount, Budget.MaxBudget);
			SealFault(EHKFaultCode::BudgetExceeded, TEXT("PostEventWindow"), OutError);
			return false;
		}
	}

	for (const FHKAtomicFactRecord& P : Projections)
	{
		PublishedFacts.Add(P);
		TArray<FHKCandidateEntry> IgnoredCandidates;
		TArray<TPair<uint64, FString>> Isolated;
		CollectFilteredCandidatesForFact(P, IgnoredCandidates, &Isolated);
		for (const TPair<uint64, FString>& Item : Isolated)
		{
			if (const FHKSourceInstance* Inst = Registry.FindInstance(Item.Key))
			{
				LogIsolatedListener(*Inst, P, Item.Value);
			}
		}
	}

	if (!bHasAnyMatchingListener)
	{
		if (bUseReservedSlot)
		{
			ReleaseReservedBudgetSlots(1);
		}
		return true;
	}

	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FWindowContext& Ctx = WindowPool.Acquire(PoolIdx, PoolGen);
	Ctx.Projections = Projections;
	if (FrozenCandidates && FrozenCandidates->Num() == Projections.Num())
	{
		Ctx.FrozenCandidatesByProj = *FrozenCandidates;
		Ctx.bUseFrozenCandidates = true;
	}
	uint64 WinEventId = 0ULL;
	return PushFrame(EHKFlowFrameKind::PostEventWindow, ParentEventId, PoolIdx, PoolGen, bChargeBudget, WinEventId, OutError, bUseReservedSlot);
}

bool FHKBattleFlowKernel::PublishSingleFact(
	EHKAtomicMoment Moment,
	EHKUnitKind UnitKind,
	uint64 UnitIndex,
	const FHKFactParticipants& Participants,
	int32 Amount,
	const FString& ReasonTag,
	uint64 FactParentEventId,
	uint64 ExplicitEventId,
	uint64 ExplicitDamageId,
	bool bPushWindow,
	bool bChargeBudget,
	FString& OutError,
	bool bUseReservedSlot,
	uint64 ExplicitWindowParentEventId)
{
	FHKAtomicFactRecord Draft;
	Draft.BattleId = BattleId;
	Draft.RootEventId = CurrentRootEventId > 0ULL ? CurrentRootEventId : ExplicitEventId;
	Draft.ParentEventId = FactParentEventId;
	Draft.EventId = ExplicitEventId > 0ULL ? ExplicitEventId : NextEventId++;
	Draft.CommitSeq = NextCommitSeq++;
	Draft.FactId = NextFactId++;
	Draft.DamageId = ExplicitDamageId;
	Draft.Moment = Moment;
	Draft.UnitKind = UnitKind;
	Draft.UnitIndex = UnitIndex;
	Draft.Participants = Participants;
	Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
	Draft.Amount = Amount;
	Draft.ReasonTag = ReasonTag;

	FHKAtomicFactRecord Frozen;
	if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, OutError))
	{
		return false;
	}
	if (!bPushWindow)
	{
		PublishedFacts.Add(Frozen);
		return true;
	}
	// 监听窗默认挂在刚发布的事实事件号之下，与事实自身的父事件号严格分离，避免根事实自指。
	const uint64 WinParentEv = ExplicitWindowParentEventId > 0ULL ? ExplicitWindowParentEventId : Frozen.EventId;
	return PublishAndPushWindow({ Frozen }, WinParentEv, bChargeBudget, OutError, bUseReservedSlot);
}

EHKStepOutcome FHKBattleFlowKernel::StepWindowFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FWindowContext* Ctx = WindowPool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepWindowFrame"), TEXT("监听窗帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		FrameStack[FrameIdx].bHasChildResult = false;
	}
	if (Ctx->bWaitingConfirm || Ctx->bWaitingOrder)
	{
		return EHKStepOutcome::WaitingInput;
	}
	// 配装技能的主动结算与未完成效果队列：子树结清后从原游标继续，绝不重掷或重复已提交的效果。
	if (Ctx->bPendingActiveLoadout || Ctx->LoadoutCursor < Ctx->LoadoutQueue.Num())
	{
		const bool bStartActive = Ctx->bPendingActiveLoadout;
		Ctx->bPendingActiveLoadout = false;
		if (!(bStartActive ? ExecuteLockedLoadoutSkill(FrameEventId) : RunLoadoutEffects(FrameEventId)) || Outcome == EHKBattleOutcome::Faulted)
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = WindowPool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	// B74：技能选牌费用移牌子树结清后，复核来源活跃态与双限额（防子树抢占额度），再执行本体效果。
	if (Ctx->bPendingExecuteAfterCost)
	{
		Ctx->bPendingExecuteAfterCost = false;
		const FHKCandidateEntry Cand = Ctx->PendingCostCand;
		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
		const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
		if (!Spec || !Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->SourceGeneration != Cand.SourceGeneration
			|| Inst->DisableTokens.Num() > 0 || !HasAvailableQuotaWithSeals(*Inst)
			|| (Spec->Registration.bMandatory && GetEffectiveListenerCostCount(*Spec, *Inst, Ctx->Projections[Ctx->ProjIdx]) > 0))
		{
			Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
		}
		else
		{
			Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Completed);
			const FHKFlowListenerSpec SpecCopy = *Spec;
			const FHKAtomicFactRecord FactCopy = Ctx->Projections[Ctx->ProjIdx];
			if (!ExecuteWindowListenerAction(Cand, SpecCopy, FactCopy, FrameEventId) || Outcome == EHKBattleOutcome::Faulted)
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			if (OpenRequest.bOpen) return EHKStepOutcome::WaitingInput;
			Ctx = WindowPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
	}

	FHKAtomicFactRecord LiveFact;
	auto IsExecPred = [this, &LiveFact](const FHKCandidateEntry& Entry) -> bool
	{
		bool bTransient = false;
		FString IgnReason;
		return IsListenerCandidateCurrentlyExecutable(Entry, LiveFact, bTransient, IgnReason);
	};
	auto RecheckFn = [this, &LiveFact](const FHKCandidateEntry& Entry, bool& bOutTransient, FString& OutReason) -> bool
	{
		if (IsListenerCandidateCurrentlyExecutable(Entry, LiveFact, bOutTransient, OutReason))
		{
			return true;
		}
		const FHKSourceInstance* Inst = Registry.FindInstance(Entry.SourceInstanceId);
		if (Inst && !bOutTransient)
		{
			LogIsolatedListener(*Inst, LiveFact, OutReason);
		}
		return false;
	};

	while (Ctx->ProjIdx < Ctx->Projections.Num())
	{
		const FHKAtomicFactRecord FactCopy = Ctx->Projections[Ctx->ProjIdx];
		LiveFact = FactCopy;
		if (!Ctx->bSchedulerInit)
		{
			TArray<FHKCandidateEntry> Filtered;
			if (Ctx->bUseFrozenCandidates && Ctx->FrozenCandidatesByProj.IsValidIndex(Ctx->ProjIdx))
			{
				Filtered = Ctx->FrozenCandidatesByProj[Ctx->ProjIdx];
			}
			else
			{
				CollectFilteredCandidatesForFact(FactCopy, Filtered);
			}
			// 按当前窗口实际可执行候选集合计算有效专项依赖分层，防止缺席依赖把无关后席提级到早席之前。
			if (!SpecialDependencies.IsEmpty() && Filtered.Num() > 0)
			{
				TSet<FString> ActiveSkillIds;
				for (const FHKCandidateEntry& CandItem : Filtered)
				{
					ActiveSkillIds.Add(CandItem.SkillId);
				}
				TMap<FString, int32> EffectiveOrders;
				FString IgnDepErr;
				if (FHKWindowScheduler::ComputeEffectiveSpecialDependencyOrders(SpecialDependencies, ActiveSkillIds, EffectiveOrders, IgnDepErr))
				{
					for (FHKCandidateEntry& CandItem : Filtered)
					{
						CandItem.SpecialDepOrder = EffectiveOrders.FindRef(CandItem.SkillId);
					}
				}
			}
			Ctx->Scheduler.OpenWindow(FactCopy.FactId, TurnOwnerSeat, SeatCount, MoveTemp(Filtered));
			Ctx->bSchedulerInit = true;
		}

		int32 TieSeat = INDEX_NONE;
		TArray<FHKCandidateEntry> TieGroup;
		if (Ctx->Scheduler.NeedsOwnerOrderChoice(IsExecPred, TieSeat, TieGroup))
		{
			TArray<FHKRequestOption> Opts;
			Ctx->TokenToInstanceId.Reset();
			for (const FHKCandidateEntry& C : TieGroup)
			{
				const uint64 Tok = NextOpaqueToken++;
				Ctx->TokenToInstanceId.Add(Tok, C.SourceInstanceId);
				FHKRequestOption Opt;
				Opt.OpaqueToken = Tok;
				Opt.OptionKey = C.SkillId;
				Opt.PublicLabel = C.SkillId;
				Opts.Add(Opt);
			}
			Ctx->bWaitingOrder = true;
			OpenFlowRequest(FrameEventId, TieSeat, EHKFlowRequestKind::WindowSkillOrder, false, TEXT("WindowOrderChoice"), MoveTemp(Opts));
			return EHKStepOutcome::WaitingInput;
		}

		FHKCandidateEntry NextCand;
		bool bWinClosed = false;
		if (!Ctx->Scheduler.TrySelectNextExecutable(RecheckFn, NextCand, bWinClosed))
		{
			++Ctx->ProjIdx;
			Ctx->bSchedulerInit = false;
			continue;
		}

		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(NextCand.SourceInstanceId);
		const FHKSourceInstance* NextInst = Registry.FindInstance(NextCand.SourceInstanceId);
		if (!Spec || !NextInst)
		{
			Ctx->Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::Invalidated);
			continue;
		}
		const int32 EffNextCost = GetEffectiveListenerCostCount(*Spec, *NextInst, FactCopy);
		// 带选牌费用的可选监听即使配置关闭确认，也必须强制进入支付确认流程，严禁绕过选牌费用。
		if ((Spec->bAskConfirm || EffNextCost > 0) && !NextCand.bMandatory)
		{
			Ctx->bWaitingConfirm = true;
			Ctx->WaitingCand = NextCand;
			Ctx->Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::WaitingConfirm);
			OpenFlowRequest(FrameEventId, NextCand.OwnerSeat, EHKFlowRequestKind::WindowSkillConfirm, true, Spec->Tag.IsEmpty() ? NextCand.SkillId : Spec->Tag, {});
			return EHKStepOutcome::WaitingInput;
		}
		Ctx->Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::Completed);
		const FHKFlowListenerSpec SpecCopy = *Spec;
		if (!ExecuteWindowListenerAction(NextCand, SpecCopy, FactCopy, FrameEventId) || Outcome == EHKBattleOutcome::Faulted)
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		if (OpenRequest.bOpen) return EHKStepOutcome::WaitingInput;
		Ctx = WindowPool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleWindowDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("监听窗帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FWindowContext* Ctx = WindowPool.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("监听窗帧池槽已失效"); return false; }

	if (Ctx->bWaitingOrder)
	{
		TArray<uint64> Ordered;
		if (Sub.OrderedTokens.Num() > 0)
		{
			if (Sub.OrderedInstanceIds.Num() > 0)
			{
				OutError = TEXT("选序请求禁止同时提供 OrderedTokens 与 OrderedInstanceIds 双重声明");
				return false;
			}
			for (uint64 Tok : Sub.OrderedTokens)
			{
				const uint64* Id = Ctx->TokenToInstanceId.Find(Tok);
				if (!Id)
				{
					OutError = TEXT("选序包含无效或过期令牌，保留原请求");
					return false;
				}
				Ordered.Add(*Id);
			}
		}
		else if (Sub.ChosenToken != 0ULL)
		{
			const uint64* Id = Ctx->TokenToInstanceId.Find(Sub.ChosenToken);
			if (!Id)
			{
				OutError = TEXT("所选令牌无效或已过期");
				return false;
			}
			Ordered.Add(*Id);
		}
		else
		{
			OutError = TEXT("同席同级自选序必须提供当前签发的令牌序列");
			return false;
		}
		const FHKAtomicFactRecord OrderFact = Ctx->Projections[Ctx->ProjIdx];
		auto IsExecPred = [this, &OrderFact](const FHKCandidateEntry& Entry) -> bool
		{
			bool bTransient = false;
			FString IgnReason;
			return IsListenerCandidateCurrentlyExecutable(Entry, OrderFact, bTransient, IgnReason);
		};
		if (!Ctx->Scheduler.TryApplyOwnerOrderChoice(Sub.ResponderSeat, Ordered, IsExecPred, OutError))
		{
			return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingOrder = false;
		return true;
	}
	if (Ctx->bWaitingConfirm)
	{
		const FHKCandidateEntry Cand = Ctx->WaitingCand;
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingConfirm = false;
			if (Sub.bCancelPayment)
			{
				FString IgnoredErr;
				Ctx->Scheduler.TryCancelAfterEnteringPayment(Cand.OpportunityKey, Cand.bMandatory, Cand.OwnerSeat, IgnoredErr);
			}
			else
			{
				Ctx->Scheduler.MarkSingleItemDeclined(Cand.OpportunityKey);
			}
			return true;
		}
		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
		const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
		if (!Spec || !Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->SourceGeneration != Cand.SourceGeneration
			|| Inst->DisableTokens.Num() > 0 || !HasAvailableQuotaWithSeals(*Inst))
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingConfirm = false;
			Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
			return true;
		}
		const FHKFlowListenerSpec SpecCopy = *Spec;
		const FHKAtomicFactRecord FactCopy = Ctx->Projections[Ctx->ProjIdx];
		// 配装技能在确认这一刻锁定唯一有效定义：费用、阈值、修正流水与收益全部取自同一份结果，之后换槽不再改写。
		const bool bLoadoutSkill = SpecCopy.Action == EHKFlowListenerAction::LoadoutSkill;
		FHKEffectiveSkill LockedSkill;
		if (bLoadoutSkill)
		{
			FString SkipReason;
			if (!EvaluateLoadoutTrigger(*Inst, FactCopy, LockedSkill, SkipReason))
			{
				LogIsolatedListener(*Inst, FactCopy, SkipReason);
				OpenRequest.Reset();
				OpenFlowRequestKind = EHKFlowRequestKind::None;
				Ctx->bWaitingConfirm = false;
				Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
				return true;
			}
		}
		const int32 EffCostCount = bLoadoutSkill ? LockedSkill.GetTotalCostCount() : GetEffectiveListenerCostCount(SpecCopy, *Inst, FactCopy);
		const bool bAllowTestConfirm =
#if WITH_DEV_AUTOMATION_TESTS
			true;
#else
			false;
#endif
		if (!bLoadoutSkill && !IsSupportedListenerAction(SpecCopy.Action, bAllowTestConfirm, OutError))
		{
			return false;
		}
		if (EffCostCount > 0)
		{
			TArray<int32> CostIds;
			if (Sub.ChosenEntityCardIds.Num() > 0)
			{
				CostIds = Sub.ChosenEntityCardIds;
			}
			else if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				CostIds.Add(Sub.ChosenEntityCardId);
			}
			if (CostIds.Num() != EffCostCount)
			{
				OutError = FString::Printf(TEXT("技能发动费用张数不匹配（需 %d 张，实际 %d 张），保留原请求"), EffCostCount, CostIds.Num());
				return false;
			}
			if (bLoadoutSkill && !ValidateLoadoutCostCards(Sub.ResponderSeat, LockedSkill.Definition, CostIds, OutError))
			{
				return false;
			}
			// 写前完成全部张数、去重、归属与区域校验，通过后才递增事件/批次/提交序号，确保拒绝零副作用。
			TArray<FHeroKillCardMoveItem> CostItems;
			CostItems.Reserve(CostIds.Num());
			TSet<int32> SeenCostIds;
			for (int32 CostId : CostIds)
			{
				if (SeenCostIds.Contains(CostId))
				{
					OutError = TEXT("技能发动费用包含重复牌，保留原请求");
					return false;
				}
				SeenCostIds.Add(CostId);
				const FHeroKillEntityCard* CostCard = Zones.FindEntityCard(CostId);
				if (!CostCard || CostCard->Location.OwnerSeat != Sub.ResponderSeat
					|| (CostCard->Location.Zone != EHeroKillCardZone::Hand && CostCard->Location.Zone != EHeroKillCardZone::Equipment))
				{
					OutError = TEXT("技能发动费用必须为应答席本人手牌或装备牌，保留原请求");
					return false;
				}
				FHeroKillCardMoveItem CostItem;
				CostItem.EntityCardId = CostCard->EntityCardId;
				CostItem.FromLocation = CostCard->Location;
				CostItem.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				CostItems.Add(CostItem);
			}
			FHKCardMoveWriteInput CostIn;
			CostIn.BattleId = BattleId; CostIn.RootEventId = CurrentRootEventId; CostIn.ParentEventId = FrameEventId; CostIn.EventId = NextEventId++;
			CostIn.BusinessBatchId = NextBatchId++; CostIn.CommitSeq = NextCommitSeq++;
			CostIn.ActorSeat = Sub.ResponderSeat; CostIn.TurnOwnerSeat = TurnOwnerSeat;
			CostIn.Reason = EHKCardMoveReason::CostPayment; CostIn.ReasonTag = Cand.SkillId;
			CostIn.BatchRequest.Items = MoveTemp(CostItems);
			FHKCardMoveWriteResult CostRes;
			if (!CommitCardMove(MoveTemp(CostIn), true, CostRes, OutError))
			{
				return false;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return false;
			if (Outcome != EHKBattleOutcome::InProgress) return true;
			Ctx = WindowPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
		}
		else if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId || Sub.ChosenEntityCardIds.Num() > 0)
		{
			OutError = TEXT("当前监听发动无需选牌费用，禁止附加费用牌，保留原请求");
			return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingConfirm = false;
		if (bLoadoutSkill)
		{
			Ctx->LockedLoadout = MoveTemp(LockedSkill);
		}
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			Ctx->bPendingExecuteAfterCost = true;
			Ctx->PendingCostCand = Cand;
			return true;
		}
		Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Completed);
		if (!ExecuteWindowListenerAction(Cand, SpecCopy, FactCopy, FrameEventId) || Outcome == EHKBattleOutcome::Faulted)
		{
			OutError = Diagnostic.Reason;
			return false;
		}
		return true;
	}
	OutError = TEXT("监听窗未处于等待决策状态");
	return false;
}

bool FHKBattleFlowKernel::ExecuteWindowListenerAction(const FHKCandidateEntry& Cand, const FHKFlowListenerSpec& Spec, const FHKAtomicFactRecord& Fact, uint64 WindowEventId)
{
	if (Spec.Action == EHKFlowListenerAction::LoadoutSkill)
	{
		return BeginLoadoutTrigger(Cand, Fact, WindowEventId);
	}
	int32 TargetSeat = Cand.OwnerSeat;
	bool bDeferred = false;
	if (!FHKAtomicFactBuilder::TryResolveEffectTarget(Fact.Participants, Cand.OwnerSeat, Spec.Registration.EffectTargetRule, TargetSeat, bDeferred))
	{
		return true;
	}
	if (bDeferred)
	{
		TargetSeat = Cand.OwnerSeat;
	}

	FString IgnoredErr;
	const bool bAllowTestConfirm =
#if WITH_DEV_AUTOMATION_TESTS
		true;
#else
		false;
#endif
	if (!IsSupportedListenerAction(Spec.Action, bAllowTestConfirm, IgnoredErr))
	{
		return true;
	}
	const FHKSourceInstance* QuotaInst = Registry.FindInstance(Cand.SourceInstanceId);
	const int32 EffListenerLimit = QuotaInst ? GetEffectiveTurnLimitForInstance(*QuotaInst) : 0;
	if (!Spec.bCountOnSuccessOnly)
	{
		if (!Registry.TryConsumeQuotaWithLimit(Cand.SourceInstanceId, EffListenerLimit, IgnoredErr))
		{
			return true;
		}
	}
	else if (!QuotaInst || !HasAvailableQuotaWithSeals(*QuotaInst))
	{
		return true;
	}

	ExecutionLog.Add(FString::Printf(TEXT("WindowExec:%s:Seat=%d:Fact=%llu"), *Cand.SkillId, Cand.OwnerSeat, Fact.FactId));
	bool bActionSucceeded = false;
	if (Spec.Action == EHKFlowListenerAction::SuspendConfirmOnly)
	{
		bActionSucceeded = true;
	}
	else if (Spec.Action == EHKFlowListenerAction::DrawCards)
	{
		int32 Count = Spec.IntParam;
		if (Spec.bScaleByMissingHp && Players.IsValidIndex(TargetSeat))
		{
			Count = FMath::Max(0, Players[TargetSeat].MaxHp - Players[TargetSeat].CurrentHp);
		}
		else if (Spec.bScaleByRemainingBaseCards)
		{
			const uint64 SettleEv = ResolveSettlementOwnerEventId(Fact);
			Count = (SettleEv > 0ULL) ? Zones.GetSettlementCardsByEvent(SettleEv).Num() : 0;
		}
		bActionSucceeded = false;
		if (Count > 0)
		{
			FHKDrawWriteInput DrawIn;
			DrawIn.BattleId = BattleId;
			DrawIn.RootEventId = CurrentRootEventId;
			DrawIn.ParentEventId = WindowEventId;
			DrawIn.EventId = NextEventId++;
			DrawIn.BusinessBatchId = NextBatchId++;
			DrawIn.CommitSeq = NextCommitSeq++;
			DrawIn.ActorSeat = Cand.OwnerSeat;
			DrawIn.BeneficiarySeat = TargetSeat;
			if (TargetSeat != Cand.OwnerSeat)
			{
				DrawIn.DestinationKind = EHKDrawDestinationKind::DirectAssignHand;
			}
			DrawIn.TurnOwnerSeat = TurnOwnerSeat;
			DrawIn.RequestedCount = Count;
			DrawIn.Reason = EHKCardMoveReason::ExtraDraw;
			DrawIn.ReasonTag = Spec.Tag.IsEmpty() ? Cand.SkillId : Spec.Tag;
			FHKCardMoveWriteResult Res;
			bActionSucceeded = CommitDrawCards(MoveTemp(DrawIn), true, Res, IgnoredErr) && Res.DrawnEntityIds.Num() > 0;
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::RecoverHp)
	{
		int32 Actual = 0;
		bActionSucceeded = ExecuteRecoverHpInCurrentRoot(TargetSeat, FMath::Max(1, Spec.IntParam), Spec.Tag, WindowEventId, Actual, IgnoredErr) && Actual > 0;
	}
	else if (Spec.Action == EHKFlowListenerAction::DealSkillDamage)
	{
		bActionSucceeded = false;
		if (IsSeatAlive(TargetSeat))
		{
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Cand.OwnerSeat;
			Dmg.TargetSeat = TargetSeat;
			Dmg.Category = EHKDamageCategory::IndependentSkill;
			Dmg.BaseAmount = FMath::Max(1, Spec.IntParam);
			Dmg.ParentEventId = WindowEventId;
			uint64 DmgEvId = 0ULL;
			bActionSucceeded = BeginDamageInternal(Dmg, true, DmgEvId, IgnoredErr);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::CounterStrikeBack || Spec.Action == EHKFlowListenerAction::FollowupBonusSlash)
	{
		bActionSucceeded = false;
		if (IsSeatAlive(Cand.OwnerSeat) && IsSeatAlive(TargetSeat))
		{
			FHKStrikeActionInput StrikeIn;
			StrikeIn.AttackerSeat = Cand.OwnerSeat;
			StrikeIn.UsageKind = (Spec.Action == EHKFlowListenerAction::CounterStrikeBack) ? EHKStrikeUsageKind::CounterStrike : EHKStrikeUsageKind::FollowupSlash;
			StrikeIn.TargetSeats = { TargetSeat };
			StrikeIn.bIgnoreDistance = (Spec.Action == EHKFlowListenerAction::CounterStrikeBack);
			StrikeIn.bForceHitByCard = Spec.bIsRedStrongHitCounter;
			StrikeIn.SourceKey = Cand.SkillId;
			StrikeIn.SourceInstanceId = Cand.SourceInstanceId;
			StrikeIn.SourceGeneration = Cand.SourceGeneration;
			uint64 StrikeEv = 0ULL;
			bActionSucceeded = BeginStrikeInternal(StrikeIn, true, StrikeEv, IgnoredErr, nullptr, 0ULL, true);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::ModifyDamageDelta)
	{
		bActionSucceeded = ApplyPendingDamageDelta(Fact, Spec.IntParam, Cand.SkillId);
	}
	else if (Spec.Action == EHKFlowListenerAction::ReplaceNormalDraw)
	{
		bActionSucceeded = false;
		if (!bPendingDrawReplaced)
		{
			bPendingDrawReplaced = true;
			bActionSucceeded = true;
			ExecutionLog.Add(FString::Printf(TEXT("NormalDrawReplaced:Seat=%d:Skill=%s"), Cand.OwnerSeat, *Cand.SkillId));
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::ModifyNormalDrawDelta)
	{
		PendingDrawModifierDelta += Spec.IntParam;
		bActionSucceeded = true;
		ExecutionLog.Add(FString::Printf(TEXT("NormalDrawModified:Seat=%d:Delta=%d"), Cand.OwnerSeat, Spec.IntParam));
	}
	else if (Spec.Action == EHKFlowListenerAction::RevengeChoiceOrDamage)
	{
		bActionSucceeded = false;
		if (IsSeatAlive(Cand.OwnerSeat) && IsSeatAlive(TargetSeat))
		{
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Cand.OwnerSeat;
			Dmg.TargetSeat = TargetSeat;
			Dmg.Category = EHKDamageCategory::IndependentSkill;
			Dmg.BaseAmount = FMath::Max(1, Spec.IntParam);
			Dmg.ParentEventId = WindowEventId;
			uint64 DmgEvId = 0ULL;
			if (BeginDamageInternal(Dmg, true, DmgEvId, IgnoredErr))
			{
				bActionSucceeded = true;
				if (FrameStack.Num() > 0 && FrameStack.Last().Kind == EHKFlowFrameKind::DamageApply)
				{
					if (FDamageContext* DC = DamagePool.Find(FrameStack.Last().PoolIndex, FrameStack.Last().PoolGeneration))
					{
						DC->bWaitingRevengeJudge = true;
						DC->RevengeActorSeat = Cand.OwnerSeat;
						DC->RevengeTargetSeat = TargetSeat;
					}
				}
			}
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::ClaimSettlementBaseCard)
	{
		bActionSucceeded = false;
		const uint64 SettleEv = ResolveSettlementOwnerEventId(Fact);
		const TArray<int32> Owned = (SettleEv > 0ULL) ? Zones.GetSettlementCardsByEvent(SettleEv) : TArray<int32>();
		if (Owned.Num() > 0 && IsSeatAlive(TargetSeat))
		{
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId;
			MoveIn.RootEventId = CurrentRootEventId;
			MoveIn.ParentEventId = WindowEventId;
			MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++;
			MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Cand.OwnerSeat;
			MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::StealTake;
			MoveIn.ReasonTag = TEXT("ClaimSettlementBase");
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = Owned[0];
			Item.FromLocation = FHeroKillCardLocation::MakeSettlement(SettleEv);
			Item.ToLocation = FHeroKillCardLocation::MakeHand(TargetSeat);
			MoveIn.BatchRequest.Items.Add(Item);
			FHKCardMoveWriteResult Res;
			bActionSucceeded = CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::BeginTrick)
	{
		FHKTrickActionInput TIn;
		TIn.ActorSeat = Cand.OwnerSeat;
		TIn.Kind = Spec.NestedTrickKind;
		TIn.EffectiveCardId = Spec.NestedEffectiveCardId.IsEmpty() ? TEXT("CARD_DEMO_DRAW_TWO") : Spec.NestedEffectiveCardId;
		TIn.SourceKey = Cand.SkillId;
		TIn.TargetSeats = { TargetSeat };
		TIn.Amount = FMath::Max(1, Spec.IntParam);
		uint64 TrickEv = 0ULL;
		bActionSucceeded = BeginTrickInternal(TIn, true, TrickEv, IgnoredErr);
	}
	else if (Spec.Action == EHKFlowListenerAction::BeginSpecialInteraction)
	{
		// 由规则签发单次机会授权并传递给嵌套特殊交互子帧，失败时回收未用授权且保持父窗口游标单次推进。
		EHKSourceAuthPurpose NestedPurpose = EHKSourceAuthPurpose::SpecialPindian;
		if (Spec.NestedSpecialKind == EHKSpecialInteractionKind::Gongxin) NestedPurpose = EHKSourceAuthPurpose::SpecialGongxin;
		else if (Spec.NestedSpecialKind == EHKSpecialInteractionKind::DirectAssignDraw) NestedPurpose = EHKSourceAuthPurpose::SpecialDirectAssign;

		const int32 AssignCount = FMath::Max(1, Spec.IntParam);
		FHKSourceRegistrationSpec OppSpec;
		OppSpec.OwnerSeat = Cand.OwnerSeat;
		OppSpec.SkillId = FString::Printf(TEXT("%s_Opp_%llu"), Cand.SkillId.IsEmpty() ? TEXT("NestedSpecial") : *Cand.SkillId, WindowEventId);
		OppSpec.HandlerId = FString::Printf(TEXT("NestedSpecial_%llu"), WindowEventId);
		OppSpec.Category = EHKSourceCategory::Status;
		OppSpec.Channel = EHKSourceChannel::Active;
		OppSpec.SameNamePolicy = EHKSourceMergePolicy::Independent;
		OppSpec.AnchorKey = FString::Printf(TEXT("NestedSpecialOpp:%llu:%d"), WindowEventId, Cand.OwnerSeat);
		OppSpec.bAllowZeroBacking = true;
		OppSpec.bSingleUseOpportunity = true;
		OppSpec.BoundTurnNumber = TurnNumber;
		OppSpec.MaxAssignDrawCount = AssignCount;
		OppSpec.AllowedAuthPurposes.Add(NestedPurpose);

		uint64 MintedAuthId = 0ULL;
		uint32 MintedAuthGen = 0U;
		if (Registry.TryRegisterSource(OppSpec, NextCommitSeq++, MintedAuthId, MintedAuthGen, IgnoredErr))
		{
			FHKSpecialInteractionInput SIn;
			SIn.Kind = Spec.NestedSpecialKind;
			SIn.ActorSeat = Cand.OwnerSeat;
			SIn.TargetSeat = TargetSeat;
			SIn.SourceKey = OppSpec.SkillId;
			SIn.SourceInstanceId = MintedAuthId;
			SIn.SourceGeneration = MintedAuthGen;
			if (Spec.NestedSpecialKind == EHKSpecialInteractionKind::DirectAssignDraw)
			{
				for (int32 i = 0; i < AssignCount; ++i)
				{
					SIn.AssignTargetSeats.Add(TargetSeat);
				}
			}
			uint64 SpecEv = 0ULL;
			bActionSucceeded = BeginSpecialInteractionInternal(SIn, true, SpecEv, IgnoredErr);
			if (!bActionSucceeded)
			{
				FString DeactErr;
				Registry.TryDeactivateSource(MintedAuthId, MintedAuthGen, NextCommitSeq++, DeactErr);
			}
		}
		else
		{
			bActionSucceeded = false;
		}
	}
	if (Outcome == EHKBattleOutcome::Faulted)
	{
		return false;
	}
	if (Spec.bCountOnSuccessOnly && bActionSucceeded)
	{
		const FHKSourceInstance* PostQuotaInst = Registry.FindInstance(Cand.SourceInstanceId);
		const int32 PostEffLimit = PostQuotaInst ? GetEffectiveTurnLimitForInstance(*PostQuotaInst) : 0;
		Registry.TryConsumeQuotaWithLimit(Cand.SourceInstanceId, PostEffLimit, IgnoredErr);
	}
	return true;
}

uint64 FHKBattleFlowKernel::ResolveSettlementOwnerEventId(const FHKAtomicFactRecord& Fact)
{
	// 1. 显式绑定逻辑牌事件号（如用牌 C03 与致伤牌伤害 H07～H10 指向的致伤牌事件）时，仅查该归属事件。
	if (Fact.LogicalCardId > 0ULL)
	{
		return Fact.LogicalCardId;
	}
	// 2. 未绑定致伤牌事件的伤害子事件（独立技能伤、无源雷伤、独立发起伤害）无对应结算底牌，绝不回溯父事件。
	if (Fact.DamageId > 0ULL)
	{
		return 0ULL;
	}
	// 3. 攻击命中（A02/A07）、翻牌等事件严格只查自身 EventId，底牌已取尽或零底牌时保持为空，绝不误读外层父事件。
	return Fact.EventId;
}
