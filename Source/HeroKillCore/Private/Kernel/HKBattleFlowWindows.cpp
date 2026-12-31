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

void FHKBattleFlowKernel::LogIsolatedCandidate(const FHKCandidateEntry& Entry, const FHKAtomicFactRecord& Fact, const FString& Reason)
{
	if (Reason.IsEmpty())
	{
		return;
	}
	ExecutionLog.AddUnique(FString::Printf(TEXT("ListenerSkipped:Fact=%llu:Source=%llu:Skill=%s:Seat=%d:%s"),
		Fact.FactId, Entry.SourceInstanceId, *Entry.SkillId, Entry.OwnerSeat, *Reason));
}

bool FHKBattleFlowKernel::RevalidateListenerAnchorAndQuota(
	const FHKCandidateEntry& Entry,
	const FHKAtomicFactRecord& Fact,
	const FHKEffectiveSkill* LockedOverride,
	bool bCheckMandatoryAndCost,
	bool& bOutTransientShortage,
	FString& OutReason) const
{
	bOutTransientShortage = false;
	OutReason.Reset();
	const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Entry.SourceInstanceId);
	const FHKSourceInstance* Inst = Registry.FindInstance(Entry.SourceInstanceId);
	const bool bDeathExExempt = Entry.bHistoricalDeathException
		&& Inst && Inst->Spec.bDeathExclusive
		&& Inst->bDeathSnapshotAvailable && !Inst->bDeathSnapshotConsumed;

	// 阵亡同时注销来源，须先区分死亡和卸装，保留死亡专属快照的例外。
	if (Inst && !Inst->bOwnerAlive && !bDeathExExempt)
	{
		OutReason = TEXT("持有者已阵亡");
		return false;
	}

	// 1. 核对在位锚点：OwnerSeat + AnchorKey + SourceInstanceId + SourceGeneration，拦截跨席错锚与同名异槽顶替。
	bool bAnchorValid = (Spec != nullptr) && (Inst != nullptr)
		&& (Inst->bActive || bDeathExExempt)
		&& (Inst->bOwnerAlive || bDeathExExempt)
		&& (Inst->SourceGeneration == Entry.SourceGeneration)
		&& (Inst->Spec.OwnerSeat == Entry.OwnerSeat)
		&& (Entry.AnchorKey.IsEmpty() || Inst->Spec.AnchorKey == Entry.AnchorKey);
	if (bAnchorValid && Inst->Spec.AnchorKey.StartsWith(TEXT("Loadout:")))
	{
		const FString ExpectedPrefix = FString::Printf(TEXT("Loadout:%d:"), Entry.OwnerSeat);
		if (!Inst->Spec.AnchorKey.StartsWith(ExpectedPrefix))
		{
			bAnchorValid = false;
		}
	}
	if (bAnchorValid && Inst->Spec.Category == EHKSourceCategory::MainSeal && Inst->Spec.HandlerId == TEXT("LOADOUT_SKILL"))
	{
		const FHKLoadoutSkillInstance* LoadoutSkill = LoadoutRuntime.FindSkill(Inst->SourceInstanceId);
		if (!LoadoutSkill || LoadoutSkill->OwnerSeat != Entry.OwnerSeat)
		{
			bAnchorValid = false;
		}
	}
	if (!bAnchorValid)
	{
		OutReason = TEXT("来源已不在位");
		return false;
	}

	// 2. 核对来源封锁状态。
	if (Inst->DisableTokens.Num() > 0)
	{
		OutReason = TEXT("来源已被封锁");
		return false;
	}

	// 3. 核对唯一额度仲裁层。
	const int32 QuotaTargetSeat = LockedOverride ? LockedOverride->TargetSeat : INDEX_NONE;
	// 未锁定的配装技能由下方事件角色解析后检查额度，空目标会丢失目标席修正。
	if ((LockedOverride || Spec->Action != EHKFlowListenerAction::LoadoutSkill)
		&& !HasAvailableQuotaWithSeals(*Inst, LockedOverride, QuotaTargetSeat))
	{
		OutReason = TEXT("次数额度已耗尽");
		return false;
	}

	// 4. 核对强制加费、配装有效定义与临时费用牌是否足够。
	if (IsMandatoryListenerBlockedByCost(*Spec, *Inst, Fact, OutReason))
	{
		return false;
	}
	if (Spec->Action == EHKFlowListenerAction::LoadoutSkill && LockedOverride == nullptr)
	{
		FHKEffectiveSkill Effective;
		if (!EvaluateLoadoutTrigger(*Inst, Fact, Effective, OutReason))
		{
			if (OutReason.IsEmpty())
			{
				OutReason = TEXT("来源已不在位");
			}
			return false;
		}
	}
	if (bCheckMandatoryAndCost)
	{
		const int32 EffCost = GetEffectiveListenerCostCount(*Spec, *Inst, Fact);
		// 装备追击要先有足够的手牌才能发起询问，确认后才允许从装备区支付。
		const bool bHasCost = Spec->Action == EHKFlowListenerAction::FollowupBonusSlash
			? Zones.GetHandCards(Entry.OwnerSeat).Num() >= EffCost
			: CanSeatPayDiscardCost(Entry.OwnerSeat, EffCost);
		if (EffCost > 0 && !bHasCost)
		{
			bOutTransientShortage = true;
			OutReason = TEXT("当前无可用手牌或装备牌支付监听费用");
			return false;
		}
	}
	return true;
}

bool FHKBattleFlowKernel::IsListenerCandidateCurrentlyExecutable(const FHKCandidateEntry& Entry, const FHKAtomicFactRecord& Fact, bool& bOutTransientShortage, FString& OutReason) const
{
	return RevalidateListenerAnchorAndQuota(Entry, Fact, nullptr, true, bOutTransientShortage, OutReason);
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
		if (Fact.Moment == EHKAtomicMoment::S07 || Fact.Moment == EHKAtomicMoment::S08)
		{
			if (Fact.SkillSourceId == Cand.SourceInstanceId) continue;
			if (FrameStack.ContainsByPredicate([&](const auto& Frame)
			{
				if (Frame.Kind != EHKFlowFrameKind::PostEventWindow) return false;
				const auto* Window = Pools.Window.Find(Frame.PoolIndex, Frame.PoolGeneration);
				return Window && !Window->SettlingSkill.IsEmpty() && Window->SkillSourceId == Cand.SourceInstanceId;
			})) continue;
		}
		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
		const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
		const bool bDeathExExempt = Cand.bHistoricalDeathException
			&& Inst && Inst->Spec.bDeathExclusive
			&& Inst->bDeathSnapshotAvailable && !Inst->bDeathSnapshotConsumed;
		if (!Spec || !Inst || (!IsSeatAlive(Cand.OwnerSeat) && !bDeathExExempt))
		{
			continue;
		}
		if (Spec->Action != EHKFlowListenerAction::LoadoutSkill && !HasAvailableQuotaWithSeals(*Inst))
		{
			continue;
		}
		if (Spec->RequiredPhase.IsSet() && CurrentPhase != Spec->RequiredPhase.GetValue())
		{
			continue;
		}
		if (Spec->Action == EHKFlowListenerAction::DrawOnTrickUse
			&& ((Fact.ReasonTag != TEXT("TrickUse") && Fact.ReasonTag != TEXT("NullifyPlay"))
				|| (Fact.bIsVirtualCard && !Fact.bIsImitation)))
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

bool FHKBattleFlowKernel::PreviewCardMoveNeedsWindow(const FHKCardMoveWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError, bool* bOutDeferredUseNeedsWin) const
{
	bOutNeedsWindow = false;
	if (bOutDeferredUseNeedsWin) *bOutDeferredUseNeedsWin = false;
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
		if (bOutDeferredUseNeedsWin)
		{
			TArray<FHKAtomicFactRecord> ImmediateFacts;
			TArray<FHKAtomicFactRecord> DeferredUseFacts;
			for (const FHKAtomicFactRecord& F : PreviewRes.Projections)
			{
				// 群攻拆窗：C03 及其配对转化/仿用事实 C07/C08 延后至 N05 锁威力后统一投递。
				if (F.Moment == EHKAtomicMoment::C03 || F.Moment == EHKAtomicMoment::C07 || F.Moment == EHKAtomicMoment::C08)
				{
					DeferredUseFacts.Add(F);
				}
				else
				{
					ImmediateFacts.Add(F);
				}
			}
			bOutNeedsWindow = HasAnyExecutableListenerForProjections(ImmediateFacts);
			// 延迟 C03/C07/C08 与 CommitCardMove 冻结及 HKDamageResolve 共享 CollectFilteredCandidatesForFact 同源判定，
			// 防止带选牌费用瞬态缺牌的可选监听在写前漏预留延后格并在写后触发 BudgetExceeded 故障封口。
			bool bHasDeferredCand = false;
			TArray<FHKCandidateEntry> DeferredPreviewCands;
			for (const FHKAtomicFactRecord& DF : DeferredUseFacts)
			{
				CollectFilteredCandidatesForFact(DF, DeferredPreviewCands);
				if (DeferredPreviewCands.Num() > 0)
				{
					bHasDeferredCand = true;
					break;
				}
			}
			*bOutDeferredUseNeedsWin = bHasDeferredCand;
		}
		else
		{
			bOutNeedsWindow = HasAnyExecutableListenerForProjections(PreviewRes.Projections);
		}
		for (const auto& Item : Input.BatchRequest.Items)
		{
			if (Item.ToLocation.Zone != EHeroKillCardZone::Equipment) continue;
			const auto* Card = Zones.FindEntityCard(Item.EntityCardId);
			const auto* Specs = Card ? EquipListenersByCardId.Find(Card->CardId) : nullptr;
			if (!Specs) continue;
			for (const auto& Spec : *Specs)
			{
				if (PreviewRes.Projections.ContainsByPredicate([&Spec](const auto& Fact)
					{ return Fact.Moment == Spec.Registration.ListenMoment; }))
				{
					bOutNeedsWindow = true;
				}
			}
		}
	}
	return true;
}

bool FHKBattleFlowKernel::PreviewDrawNeedsWindow(const FHKDrawWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError) const
{
	bOutNeedsWindow = false;
	FHeroKillCardZoneManager PreviewZones = Zones;
#if WITH_DEV_AUTOMATION_TESTS
	// 预览副本严禁提前触发一次性故障注入，防止真牌堆尚未写入即吞掉故障标志。
	PreviewZones.TestOnly_SetFailAfterRecycle(false);
#endif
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

	// 冻结事实可能在濒死子树之后才首次投递，不能用事实号大小判断是否已执行。
	bool bHasReplay = false;
	TSet<uint64> BatchIds;
	for (const auto& Fact : Projections)
	{
		if (BatchIds.Contains(Fact.FactId))
		{
			OutError = TEXT("同一批内事实号重复");
			return false;
		}
		BatchIds.Add(Fact.FactId);
		if (const int32* Index = DispatchedFactIndices.Find(Fact.FactId))
		{
			if (!PublishedFacts[*Index].HasSamePayload(Fact))
			{
				OutError = TEXT("相同事实号的载荷不一致");
				return false;
			}
			bHasReplay = true;
		}
	}
	if (bHasReplay)
	{
		TArray<FHKAtomicFactRecord> NewFacts;
		TArray<TArray<FHKCandidateEntry>> NewCandidates;
		const bool bFrozen = FrozenCandidates && FrozenCandidates->Num() == Projections.Num();
		for (int32 Index = 0; Index < Projections.Num(); ++Index)
		{
			if (DispatchedFactIndices.Contains(Projections[Index].FactId))
			{
				ExecutionLog.AddUnique(FString::Printf(TEXT("FactReplaySkipped:Fact=%llu"), Projections[Index].FactId));
				continue;
			}
			NewFacts.Add(Projections[Index]);
			if (bFrozen) NewCandidates.Add((*FrozenCandidates)[Index]);
		}
		if (NewFacts.IsEmpty())
		{
			if (bUseReservedSlot) ReleaseReservedBudgetSlots(1);
			return true;
		}
		return PublishAndPushWindow(NewFacts, ParentEventId, bChargeBudget, OutError,
			bUseReservedSlot, bFrozen ? &NewCandidates : nullptr);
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
		DispatchedFactIndices.Add(P.FactId, PublishedFacts.Add(P));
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
	FWindowContext& Ctx = Pools.Window.Acquire(PoolIdx, PoolGen);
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
	uint64 ExplicitWindowParentEventId,
	uint64 ExplicitBusinessBatchId)
{
	FHKAtomicFactRecord Draft;
	Draft.BattleId = BattleId;
	Draft.RootEventId = CurrentRootEventId > 0ULL ? CurrentRootEventId : ExplicitEventId;
	Draft.ParentEventId = FactParentEventId;
	Draft.EventId = ExplicitEventId > 0ULL ? ExplicitEventId : NextEventId++;
	Draft.CommitSeq = NextCommitSeq++;
	Draft.FactId = NextFactId++;
	Draft.DamageId = ExplicitDamageId;
	Draft.BusinessBatchId = ExplicitBusinessBatchId;
	Draft.Moment = Moment;
	Draft.UnitKind = UnitKind;
	Draft.UnitIndex = UnitIndex;
	if (Moment == EHKAtomicMoment::S07 || Moment == EHKAtomicMoment::S08)
	{
		Draft.SkillSourceId = UnitIndex;
		Draft.UnitIndex = Draft.FactId;
	}
	Draft.TargetItemId = Participants.TargetItemId;
	Draft.Participants = Participants;
	Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
	Draft.Amount = Amount;
	if (Moment == EHKAtomicMoment::H14 && Players.IsValidIndex(Participants.AffectedSeat))
	{
		Draft.RecoveryHpLimit = Players[Participants.AffectedSeat].MaxHp;
	}
	Draft.ReasonTag = ReasonTag;

	FHKAtomicFactRecord Frozen;
	if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, OutError))
	{
		if (bUseReservedSlot) ReleaseReservedBudgetSlots(1);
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


bool FHKBattleFlowKernel::PublishActionPreflight(EHKAtomicMoment Moment, int32 Actor, int32 Target, const FString& Key,
	TFunction<bool(FHKBattleFlowKernel&, FString&)> Resume, bool& bDeferred, FString& Error)
{
	bDeferred = false;
	if (bResumingAction) return true;
	const int32 Depth = FrameStack.Num();
	const uint64 Parent = Depth ? FrameStack.Last().EventId : CurrentRootEventId;
	FHKFactParticipants P;
	P.ActorSeat = P.OriginalSourceSeat = Actor;
	P.AffectedSeat = Target;
	if (!PublishSingleFact(Moment, EHKUnitKind::PerOpportunity, NextFactId, P, 1, Key, Parent, 0, 0, true, true, Error))
		return false;
	bDeferred = FrameStack.Num() > Depth;
	if (!bDeferred) return true;
	// 费用窗预留由根主动技持有，恢复时会按当前牌区重新计算。
	if (Moment == EHKAtomicMoment::S06 && Depth == 0) ReleaseReservedBudgetSlots(Budget.ReservedCount);
	auto& Top = FrameStack.Last();
	auto* Window = Pools.Window.Find(Top.PoolIndex, Top.PoolGeneration);
	Window->ResumeAfterWindow = [Action = MoveTemp(Resume)](FHKBattleFlowKernel& Battle, FString& Reason)
	{
		TGuardValue<bool> Guard(Battle.bResumingAction, true);
		return Action(Battle, Reason);
	};
	if (Depth > 0 || Advance() != EHKStepOutcome::Faulted) return true;
	Error = Diagnostic.Reason;
	return false;
}

bool FHKBattleFlowKernel::PublishSkillMoment(EHKAtomicMoment Moment, int32 Actor, int32 Target, uint64 SourceId,
	const FString& Skill, uint64 Parent, int32 Result, FString& Error)
{
	FHKFactParticipants P;
	P.ActorSeat = P.OriginalSourceSeat = Actor;
	P.AffectedSeat = Target;
	return PublishSingleFact(Moment, EHKUnitKind::PerOpportunity, SourceId, P, Result, Skill, Parent, 0, 0, true, true, Error);
}

EHKStepOutcome FHKBattleFlowKernel::OpenResponseRequest(uint64 SourceEventId, int32 Seat, EHKFlowRequestKind Kind,
	const FString& Key)
{
	const int32 Depth = FrameStack.Num();
	FHKFactParticipants P;
	P.ResponderSeat = P.AffectedSeat = Seat;
	P.ActorSeat = Seat;
	FString Error;
	if (!PublishSingleFact(EHKAtomicMoment::C04, EHKUnitKind::PerOpportunity, NextFactId, P,
		static_cast<int32>(Kind), Key, SourceEventId, 0, 0, true, true, Error)) return EHKStepOutcome::Faulted;
	if (FrameStack.Num() == Depth)
	{
		if (!OpenResponseAfterC04(SourceEventId, Seat, Kind, Key, Error)) return EHKStepOutcome::Faulted;
		return RequestState.OpenRequest.bOpen ? EHKStepOutcome::WaitingInput : EHKStepOutcome::Progressed;
	}
	auto& Top = FrameStack.Last();
	auto* Window = Pools.Window.Find(Top.PoolIndex, Top.PoolGeneration);
	Window->ResumeAfterWindow = [SourceEventId, Seat, Kind, Key](FHKBattleFlowKernel& Battle, FString& Reason)
	{
		return Battle.OpenResponseAfterC04(SourceEventId, Seat, Kind, Key, Reason);
	};
	return EHKStepOutcome::PushedChild;
}

bool FHKBattleFlowKernel::OpenResponseAfterC04(uint64 SourceEventId, int32 Seat, EHKFlowRequestKind Kind,
	const FString& Key, FString& OutError)
{
	const auto& Parent = FrameStack.Last();
	const int32 Slot = Parent.PoolIndex;
	const uint32 Generation = Parent.PoolGeneration;
	TArray<FHKRequestOption> Options;
	if (Kind == EHKFlowRequestKind::NullifyRespond)
	{
		auto* Context = Pools.Nullify.Find(Slot, Generation);
		if (!IsSeatAlive(Seat) || (Zones.GetHandCards(Seat).IsEmpty() && !HasAnyNullifyAuthSource(Seat)
			&& Context->AllowedNullifyCardIds.IsEmpty()))
		{
			Context->bWaitingDecision = false;
			return true;
		}
		CollectNativeNullifyOptions(*Context, Seat, Options);
	}
	else if (!IsSeatAlive(Seat))
	{
		if (Kind == EHKFlowRequestKind::StrikeDodge) Pools.Strike.Find(Slot, Generation)->bWaitingDecision = false;
		else Pools.Trick.Find(Slot, Generation)->bWaitingDecision = false;
		return true;
	}
	OpenFlowRequest(SourceEventId, Seat, Kind, true, Key, MoveTemp(Options));
	if (Outcome != EHKBattleOutcome::Faulted) return true;
	OutError = Diagnostic.Reason;
	return false;
}
