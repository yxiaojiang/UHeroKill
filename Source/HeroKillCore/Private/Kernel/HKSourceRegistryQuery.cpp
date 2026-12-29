// 版权与工程归属：HeroKill
// 职责：实现 FHKSourceRegistry 的限次查询/扣次、候选匹配、参考全扫与候选冻结。
// 依赖：HKSourceRegistry.h、HKAtomicCatalog.h。
// 生命周期边界：纯 C++ 内存状态管理，零 UObject、零浮点、零 I/O。

#include "Kernel/HKSourceRegistry.h"

bool FHKSourceRegistry::HasAvailableQuota(uint64 SourceInstanceId) const
{
	const FHKSourceInstance* Inst = FindInstance(SourceInstanceId);
	if (Inst == nullptr)
	{
		return false;
	}
	if (Inst->Spec.LimitPerTurn > 0 && Inst->UsedThisTurn >= Inst->Spec.LimitPerTurn)
	{
		return false;
	}
	if (Inst->Spec.LimitPerMatch > 0 && Inst->UsedThisMatch >= Inst->Spec.LimitPerMatch)
	{
		return false;
	}
	return true;
}

bool FHKSourceRegistry::TryConsumeQuota(uint64 SourceInstanceId, FString& OutError)
{
	return TryConsumeQuotaWithLimit(SourceInstanceId, 0, OutError);
}

bool FHKSourceRegistry::TryConsumeQuotaWithLimit(uint64 SourceInstanceId, int32 EffectiveLimitPerTurn, FString& OutError)
{
	const FHKSourceInstance* Found = FindInstance(SourceInstanceId);
	if (Found == nullptr)
	{
		OutError = TEXT("未找到来源实例。");
		return false;
	}
	const int32 TurnCap = (EffectiveLimitPerTurn > 0) ? EffectiveLimitPerTurn : Found->Spec.LimitPerTurn;
	return TryConsumeQuotaWithPolicy(SourceInstanceId, TurnCap, false, Found->Spec.LimitPerMatch, false, false, OutError);
}

bool FHKSourceRegistry::TryConsumeQuotaWithPolicy(
	uint64 SourceInstanceId,
	int32 TurnCap,
	bool bTurnZeroed,
	int32 MatchCap,
	bool bMatchZeroed,
	bool bMatchResetTiming,
	FString& OutError)
{
	OutError.Reset();
	for (FHKSourceInstance& Inst : Instances)
	{
		if (Inst.SourceInstanceId != SourceInstanceId)
		{
			continue;
		}
		if (bTurnZeroed)
		{
			OutError = TEXT("本回合技能额度已被压零耗尽。");
			return false;
		}
		if (bMatchZeroed)
		{
			OutError = TEXT("整局技能额度已被压零耗尽。");
			return false;
		}
		const int32 UsedInWindow = bMatchResetTiming ? Inst.UsedThisMatch : Inst.UsedThisTurn;
		if (TurnCap > 0 && UsedInWindow >= TurnCap)
		{
			OutError = TEXT("本回合技能额度已耗尽。");
			return false;
		}
		if (MatchCap > 0 && Inst.UsedThisMatch >= MatchCap)
		{
			OutError = TEXT("整局技能额度已耗尽。");
			return false;
		}
		++Inst.UsedThisTurn;
		++Inst.UsedThisMatch;
		FHKSourceLifecycleRecord Rec;
		Rec.Moment = EHKAtomicMoment::S09;
		Rec.SourceInstanceId = Inst.SourceInstanceId;
		Rec.SourceGeneration = Inst.SourceGeneration;
		Rec.OwnerSeat = Inst.Spec.OwnerSeat;
		Rec.Detail = FString::Printf(TEXT("Turn=%d Match=%d"), Inst.UsedThisTurn, Inst.UsedThisMatch);
		LifecycleLog.Add(MoveTemp(Rec));
		return true;
	}
	OutError = TEXT("未找到来源实例。");
	return false;
}

void FHKSourceRegistry::ResetTurnQuotas()
{
	for (FHKSourceInstance& Inst : Instances)
	{
		if (Inst.UsedThisTurn > 0)
		{
			Inst.UsedThisTurn = 0;
			FHKSourceLifecycleRecord Rec;
			Rec.Moment = EHKAtomicMoment::S09;
			Rec.SourceInstanceId = Inst.SourceInstanceId;
			Rec.SourceGeneration = Inst.SourceGeneration;
			Rec.OwnerSeat = Inst.Spec.OwnerSeat;
			Rec.Detail = TEXT("TurnQuotaReset");
			LifecycleLog.Add(MoveTemp(Rec));
		}
	}
}

bool FHKSourceRegistry::EvaluateInstanceForFact(
	const FHKSourceInstance& Inst,
	const FHKAtomicFactRecord& Fact,
	TArray<FHKCandidateEntry>& OutExpandedCandidates,
	FString& OutExclusionReason) const
{
	OutExpandedCandidates.Reset();
	OutExclusionReason.Reset();
	if (Inst.Spec.Channel != EHKSourceChannel::EventListener)
	{
		OutExclusionReason = TEXT("NonEventChannel");
		return false;
	}
	if (Inst.Spec.ListenMoment != Fact.Moment)
	{
		OutExclusionReason = TEXT("MomentMismatch");
		return false;
	}
	if (Fact.Moment == EHKAtomicMoment::TestControlledFact && Inst.Spec.ControlledTestKind != Fact.ControlledTestKind)
	{
		OutExclusionReason = TEXT("ControlledTestKindMismatch");
		return false;
	}
	if (Inst.RegisteredCommitSeq > Fact.CommitSeq)
	{
		OutExclusionReason = TEXT("RegisteredAfterFact");
		return false;
	}
	if (!Inst.DisableTokens.IsEmpty())
	{
		OutExclusionReason = TEXT("Disabled");
		return false;
	}

	const bool bDeathFact = (Fact.Moment == EHKAtomicMoment::L09 || Fact.Moment == EHKAtomicMoment::L10);
	const bool bLeaveEquipFact = (Fact.Moment == EHKAtomicMoment::M13);
	const bool bEligibleViaDeathSnap = (!Inst.bActive && bDeathFact && Inst.Spec.bDeathExclusive
		&& Inst.bDeathSnapshotAvailable && !Inst.bDeathSnapshotConsumed
		&& Fact.Participants.AffectedSeat == Inst.Spec.OwnerSeat && Fact.CommitSeq == Inst.DeathSnapshotCommitSeq);
	const bool bEligibleViaLeaveSnap = (!Inst.bActive && bLeaveEquipFact && Inst.Spec.bLeaveZoneExclusive
		&& Inst.bLeaveSnapshotAvailable && !Inst.bLeaveSnapshotConsumed && Fact.CommitSeq <= Inst.LeaveSnapshotCommitSeq);

	if (!Inst.bActive && !bEligibleViaDeathSnap && !bEligibleViaLeaveSnap)
	{
		OutExclusionReason = Inst.bOwnerAlive ? TEXT("Inactive") : TEXT("OwnerDead");
		return false;
	}
	if (!Inst.bOwnerAlive && !bEligibleViaDeathSnap)
	{
		OutExclusionReason = TEXT("OwnerDead");
		return false;
	}
	if (!FHKAtomicFactBuilder::DoesOwnerMatchSubscription(Fact.Participants, Inst.Spec.OwnerSeat, Inst.Spec.SubscriptionRelation))
	{
		OutExclusionReason = TEXT("SubscriptionRelationMismatch");
		return false;
	}

	int32 ResolvedTarget = INDEX_NONE;
	bool bDeferred = false;
	if (!FHKAtomicFactBuilder::TryResolveEffectTarget(
		Fact.Participants, Inst.Spec.OwnerSeat, Inst.Spec.EffectTargetRule, ResolvedTarget, bDeferred))
	{
		OutExclusionReason = TEXT("EffectTargetUnavailable");
		return false;
	}

	// 按监听声明的判定单位展开（如两点伤害 PerDamagePoint 展开 2 个独立机会键，PerDamageEvent 仅 1 个）
	TArray<uint64> UnitIndices;
	FHKAtomicFactBuilder::ExpandUnitIndicesForFact(Fact, Inst.Spec.UnitKind, UnitIndices);
	for (uint64 UnitIdx : UnitIndices)
	{
		FHKCandidateEntry Cand;
		Cand.SourceInstanceId = Inst.SourceInstanceId;
		Cand.SourceGeneration = Inst.SourceGeneration;
		Cand.OwnerSeat = Inst.Spec.OwnerSeat;
		Cand.AnchorKey = Inst.Spec.AnchorKey;
		Cand.SkillId = Inst.Spec.SkillId;
		Cand.HandlerId = Inst.Spec.HandlerId;
		Cand.HandlerIndex = Inst.Spec.HandlerIndex;
		Cand.Category = Inst.Spec.Category;
		Cand.Relation = Inst.Spec.SubscriptionRelation;
		Cand.EffectTargetRule = Inst.Spec.EffectTargetRule;
		Cand.ResolvedEffectTargetSeat = ResolvedTarget;
		Cand.bDeferredTargetSelect = bDeferred;
		Cand.bHistoricalDeathException = bEligibleViaDeathSnap;
		Cand.bHistoricalLeaveException = bEligibleViaLeaveSnap;
		Cand.PhaseOrder = Inst.Spec.PhaseOrder;
		Cand.SpecialDepOrder = Inst.Spec.SpecialDepOrder;
		Cand.Priority = Inst.Spec.Priority;
		Cand.bMandatory = Inst.Spec.bMandatory;
		Cand.bRequiresPayment = Inst.Spec.bRequiresPayment;
		Cand.UnitKind = Inst.Spec.UnitKind;
		Cand.UnitIndex = UnitIdx;

		Cand.OpportunityKey.FactId = Fact.FactId;
		Cand.OpportunityKey.Moment = Fact.Moment;
		Cand.OpportunityKey.SourceInstanceId = Inst.SourceInstanceId;
		Cand.OpportunityKey.SourceGeneration = Inst.SourceGeneration;
		Cand.OpportunityKey.HandlerIndex = Inst.Spec.HandlerIndex;
		Cand.OpportunityKey.UnitKind = Inst.Spec.UnitKind;
		Cand.OpportunityKey.UnitIndex = UnitIdx;
		OutExpandedCandidates.Add(MoveTemp(Cand));
	}
	return true;
}

void FHKSourceRegistry::CollectCandidates(
	const FHKAtomicFactRecord& Fact,
	int32 SeatCount,
	TArray<FHKCandidateEntry>& OutCandidates,
	TArray<FHKCandidateExclusion>& OutExclusions) const
{
	OutCandidates.Reset();
	OutExclusions.Reset();
	TSet<FHKOpportunityKey> SeenKeys;

	for (const FHKSourceInstance& Inst : Instances)
	{
		if (Inst.Spec.OwnerSeat < 0 || Inst.Spec.OwnerSeat >= SeatCount)
		{
			continue;
		}
		TArray<FHKCandidateEntry> Expanded;
		FString Reason;
		if (EvaluateInstanceForFact(Inst, Fact, Expanded, Reason))
		{
			for (FHKCandidateEntry& Cand : Expanded)
			{
				if (!SeenKeys.Contains(Cand.OpportunityKey))
				{
					SeenKeys.Add(Cand.OpportunityKey);
					OutCandidates.Add(MoveTemp(Cand));
				}
			}
		}
		else
		{
			FHKCandidateExclusion Excl{ Inst.SourceInstanceId, Inst.SourceGeneration, Inst.Spec.OwnerSeat, Inst.Spec.SkillId, MoveTemp(Reason) };
			OutExclusions.Add(MoveTemp(Excl));
		}
	}
}

void FHKSourceRegistry::CollectCandidatesReferenceFullScan(
	const FHKAtomicFactRecord& Fact,
	int32 SeatCount,
	TArray<FHKCandidateEntry>& OutCandidates,
	TArray<FHKCandidateExclusion>& OutExclusions) const
{
	// 独立参照全扫：不调用 EvaluateInstanceForFact，逐席独立按规则重算资格、目标与排除原因
	OutCandidates.Reset();
	OutExclusions.Reset();
	TSet<FHKOpportunityKey> SeenKeys;

	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		for (const FHKSourceInstance& Inst : Instances)
		{
			if (Inst.Spec.OwnerSeat != Seat)
			{
				continue;
			}
			FString ExclReason;
			const bool bDeathOk = (!Inst.bActive && (Fact.Moment == EHKAtomicMoment::L09 || Fact.Moment == EHKAtomicMoment::L10)
				&& Inst.Spec.bDeathExclusive && Inst.bDeathSnapshotAvailable && !Inst.bDeathSnapshotConsumed
				&& Fact.Participants.AffectedSeat == Seat && Fact.CommitSeq == Inst.DeathSnapshotCommitSeq);
			const bool bLeaveOk = (!Inst.bActive && Fact.Moment == EHKAtomicMoment::M13
				&& Inst.Spec.bLeaveZoneExclusive && Inst.bLeaveSnapshotAvailable && !Inst.bLeaveSnapshotConsumed && Fact.CommitSeq <= Inst.LeaveSnapshotCommitSeq);

			if (Inst.Spec.Channel != EHKSourceChannel::EventListener) ExclReason = TEXT("NonEventChannel");
			else if (Inst.Spec.ListenMoment != Fact.Moment) ExclReason = TEXT("MomentMismatch");
			else if (Fact.Moment == EHKAtomicMoment::TestControlledFact && Inst.Spec.ControlledTestKind != Fact.ControlledTestKind) ExclReason = TEXT("ControlledTestKindMismatch");
			else if (Inst.RegisteredCommitSeq > Fact.CommitSeq) ExclReason = TEXT("RegisteredAfterFact");
			else if (!Inst.DisableTokens.IsEmpty()) ExclReason = TEXT("Disabled");
			else if (!Inst.bActive && !bDeathOk && !bLeaveOk) ExclReason = Inst.bOwnerAlive ? TEXT("Inactive") : TEXT("OwnerDead");
			else if (!Inst.bOwnerAlive && !bDeathOk) ExclReason = TEXT("OwnerDead");
			else if (!FHKAtomicFactBuilder::DoesOwnerMatchSubscription(Fact.Participants, Seat, Inst.Spec.SubscriptionRelation)) ExclReason = TEXT("SubscriptionRelationMismatch");

			int32 TargetSeat = INDEX_NONE;
			bool bDeferred = false;
			if (ExclReason.IsEmpty()
				&& !FHKAtomicFactBuilder::TryResolveEffectTarget(Fact.Participants, Seat, Inst.Spec.EffectTargetRule, TargetSeat, bDeferred))
			{
				ExclReason = TEXT("EffectTargetUnavailable");
			}

			if (!ExclReason.IsEmpty())
			{
				OutExclusions.Add({ Inst.SourceInstanceId, Inst.SourceGeneration, Seat, Inst.Spec.SkillId, MoveTemp(ExclReason) });
				continue;
			}

			TArray<uint64> UnitIndices;
			FHKAtomicFactBuilder::ExpandUnitIndicesForFact(Fact, Inst.Spec.UnitKind, UnitIndices);
			for (uint64 UnitIdx : UnitIndices)
			{
				FHKOpportunityKey Key{ Fact.FactId, Fact.Moment, Inst.SourceInstanceId, Inst.SourceGeneration, Inst.Spec.HandlerIndex, Inst.Spec.UnitKind, UnitIdx };
				if (SeenKeys.Contains(Key))
				{
					continue;
				}
				SeenKeys.Add(Key);
				FHKCandidateEntry Cand;
				Cand.SourceInstanceId = Inst.SourceInstanceId;
				Cand.SourceGeneration = Inst.SourceGeneration;
				Cand.OwnerSeat = Seat;
				Cand.AnchorKey = Inst.Spec.AnchorKey;
				Cand.SkillId = Inst.Spec.SkillId;
				Cand.HandlerId = Inst.Spec.HandlerId;
				Cand.HandlerIndex = Inst.Spec.HandlerIndex;
				Cand.Category = Inst.Spec.Category;
				Cand.Relation = Inst.Spec.SubscriptionRelation;
				Cand.EffectTargetRule = Inst.Spec.EffectTargetRule;
				Cand.ResolvedEffectTargetSeat = TargetSeat;
				Cand.bDeferredTargetSelect = bDeferred;
				Cand.bHistoricalDeathException = bDeathOk;
				Cand.bHistoricalLeaveException = bLeaveOk;
				Cand.PhaseOrder = Inst.Spec.PhaseOrder;
				Cand.SpecialDepOrder = Inst.Spec.SpecialDepOrder;
				Cand.Priority = Inst.Spec.Priority;
				Cand.bMandatory = Inst.Spec.bMandatory;
				Cand.bRequiresPayment = Inst.Spec.bRequiresPayment;
				Cand.UnitKind = Inst.Spec.UnitKind;
				Cand.UnitIndex = UnitIdx;
				Cand.OpportunityKey = Key;
				OutCandidates.Add(MoveTemp(Cand));
			}
		}
	}
}

void FHKSourceRegistry::FreezePackageCandidates(
	const TArray<FHKAtomicFactRecord>& PackageProjections,
	int32 SeatCount,
	TArray<TArray<FHKCandidateEntry>>& OutPerProjectionCandidates) const
{
	OutPerProjectionCandidates.Reset();
	OutPerProjectionCandidates.Reserve(PackageProjections.Num());
	for (const FHKAtomicFactRecord& Proj : PackageProjections)
	{
		TArray<FHKCandidateEntry> Cands;
		TArray<FHKCandidateExclusion> Excls;
		CollectCandidates(Proj, SeatCount, Cands, Excls);
		OutPerProjectionCandidates.Add(MoveTemp(Cands));
	}
}

const FHKSourceInstance* FHKSourceRegistry::FindInstance(uint64 SourceInstanceId) const
{
	for (const FHKSourceInstance& Inst : Instances)
	{
		if (Inst.SourceInstanceId == SourceInstanceId)
		{
			return &Inst;
		}
	}
	return nullptr;
}
