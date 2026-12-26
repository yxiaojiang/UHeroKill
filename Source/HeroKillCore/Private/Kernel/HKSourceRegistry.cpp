// 版权与工程归属：HeroKill
// 职责：实现 FHKSourceRegistry 原子替换、查/记禁订阅校验、锚定历史快照、多单位展开与独立全扫参考收集。
// 依赖：HKSourceRegistry.h、HKAtomicCatalog.h 与 HeroKillSkillCapabilityQuery.h。
// 生命周期边界：纯 C++ 内存状态管理，零 UObject、零浮点、零 I/O。

#include "Kernel/HKSourceRegistry.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

void FHKSourceRegistry::Reset()
{
	NextInstanceId = 1ULL;
	AnchorGenerationMap.Reset();
	Instances.Reset();
	LifecycleLog.Reset();
}

bool FHKSourceRegistry::ValidateRegistrationSpec(
	const FHKSourceRegistrationSpec& Spec,
	bool bAllowTestPrivilege,
	FString& OutError) const
{
	OutError.Reset();
	if (Spec.OwnerSeat < 0)
	{
		OutError = TEXT("来源注册失败：OwnerSeat 不能为负。");
		return false;
	}
	if (Spec.SkillId.TrimStartAndEnd().IsEmpty())
	{
		OutError = TEXT("来源注册失败：SkillId 不能为空。");
		return false;
	}
	const bool bNeedsAnchor = (Spec.Category == EHKSourceCategory::Equipment
		|| Spec.Category == EHKSourceCategory::MainSeal
		|| Spec.Category == EHKSourceCategory::Status);
	if (bNeedsAnchor && Spec.AnchorKey.TrimStartAndEnd().IsEmpty())
	{
		OutError = FString::Printf(TEXT("来源 %s 缺少必填锚点 AnchorKey。"), *Spec.SkillId);
		return false;
	}
	if (!bAllowTestPrivilege)
	{
		if (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(Spec.HandlerId))
		{
			OutError = FString::Printf(TEXT("普通注册拒绝测试保留处理器 %s。"), *Spec.HandlerId);
			return false;
		}
		if (Spec.ListenMoment == EHKAtomicMoment::TestControlledFact || Spec.ControlledTestKind != 0)
		{
			OutError = TEXT("普通注册拒绝订阅受限测试事实类别。");
			return false;
		}
	}
	else if (Spec.ListenMoment == EHKAtomicMoment::TestControlledFact)
	{
		if (Spec.ControlledTestKind < FHKAtomicFactBuilder::MinControlledTestKind
			|| Spec.ControlledTestKind > FHKAtomicFactBuilder::MaxControlledTestKind)
		{
			OutError = TEXT("受控测试订阅的 ControlledTestKind 必须在 1..16 之间。");
			return false;
		}
	}

	// 查(Query)/记(Record)类原子时刻严格零发动，禁止事件监听通道订阅
	if (Spec.Channel == EHKSourceChannel::EventListener && FHKAtomicCatalog::IsBusinessMoment(Spec.ListenMoment))
	{
		const FHKAtomicMomentDescriptor* Desc = FHKAtomicCatalog::FindByMoment(Spec.ListenMoment);
		if (Desc == nullptr || !Desc->HasDispatchResponsibility())
		{
			OutError = FString::Printf(TEXT("来源 %s 禁止以事件监听订阅查/记类时刻。"), *Spec.SkillId);
			return false;
		}
	}
	return true;
}

bool FHKSourceRegistry::TryRegisterSource(
	const FHKSourceRegistrationSpec& Spec,
	uint64 CurrentCommitSeq,
	uint64& OutInstanceId,
	uint32& OutGeneration,
	FString& OutError)
{
	return TryRegisterInternal(Spec, false, CurrentCommitSeq, OutInstanceId, OutGeneration, OutError);
}

bool FHKSourceRegistry::TryReplaceAnchorSource(
	int32 OwnerSeat,
	const FString& AnchorKey,
	const FHKSourceRegistrationSpec& NewSpec,
	uint64 CurrentCommitSeq,
	uint64& OutOldInstanceId,
	uint64& OutNewInstanceId,
	uint32& OutNewGeneration,
	FString& OutError)
{
	return TryReplaceAnchorInternal(OwnerSeat, AnchorKey, NewSpec, false, CurrentCommitSeq, OutOldInstanceId, OutNewInstanceId, OutNewGeneration, OutError);
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKSourceRegistry::TryRegisterSourceWithTestPrivilege(
	const FHKSourceRegistrationSpec& Spec,
	const FHKTestPrivilegeToken& Privilege,
	uint64 CurrentCommitSeq,
	uint64& OutInstanceId,
	uint32& OutGeneration,
	FString& OutError)
{
	if (!Privilege.IsGranted())
	{
		OutError = TEXT("受限测试注册许可无效。");
		return false;
	}
	return TryRegisterInternal(Spec, true, CurrentCommitSeq, OutInstanceId, OutGeneration, OutError);
}

bool FHKSourceRegistry::TryReplaceAnchorSourceWithTestPrivilege(
	int32 OwnerSeat,
	const FString& AnchorKey,
	const FHKSourceRegistrationSpec& NewSpec,
	const FHKTestPrivilegeToken& Privilege,
	uint64 CurrentCommitSeq,
	uint64& OutOldInstanceId,
	uint64& OutNewInstanceId,
	uint32& OutNewGeneration,
	FString& OutError)
{
	if (!Privilege.IsGranted())
	{
		OutError = TEXT("受限测试替换许可无效。");
		return false;
	}
	return TryReplaceAnchorInternal(OwnerSeat, AnchorKey, NewSpec, true, CurrentCommitSeq, OutOldInstanceId, OutNewInstanceId, OutNewGeneration, OutError);
}
#endif

bool FHKSourceRegistry::TryRegisterInternal(
	const FHKSourceRegistrationSpec& Spec,
	bool bAllowTestPrivilege,
	uint64 CurrentCommitSeq,
	uint64& OutInstanceId,
	uint32& OutGeneration,
	FString& OutError)
{
	OutInstanceId = 0ULL;
	OutGeneration = 0U;
	if (!ValidateRegistrationSpec(Spec, bAllowTestPrivilege, OutError))
	{
		return false;
	}

	for (FHKSourceInstance& Existing : Instances)
	{
		if (!Existing.bActive || Existing.Spec.OwnerSeat != Spec.OwnerSeat || Existing.Spec.SkillId != Spec.SkillId)
		{
			continue;
		}
		if (Existing.Spec.SameNamePolicy == EHKSourceMergePolicy::Reject || Spec.SameNamePolicy == EHKSourceMergePolicy::Reject)
		{
			OutError = FString::Printf(TEXT("座位 %d 禁止重复注册同名来源 %s。"), Spec.OwnerSeat, *Spec.SkillId);
			return false;
		}
		if (Existing.Spec.SameNamePolicy != Spec.SameNamePolicy)
		{
			OutError = FString::Printf(TEXT("座位 %d 同名来源 %s 的合并策略冲突。"), Spec.OwnerSeat, *Spec.SkillId);
			return false;
		}
		if (Spec.SameNamePolicy == EHKSourceMergePolicy::Merge)
		{
			const FString Contrib = Spec.ContributorId.IsEmpty() ? Spec.AnchorKey : Spec.ContributorId;
			if (Contrib.IsEmpty() || Existing.Contributors.Contains(Contrib))
			{
				OutError = FString::Printf(TEXT("座位 %d 的合并来源 %s 存在重复或空贡献者。"), Spec.OwnerSeat, *Spec.SkillId);
				return false;
			}
			Existing.Contributors.Add(Contrib);
			OutInstanceId = Existing.SourceInstanceId;
			OutGeneration = Existing.SourceGeneration;
			return true;
		}
	}

	const FString GenKey = FString::Printf(TEXT("%d:%s:%s"), Spec.OwnerSeat, *Spec.AnchorKey, *Spec.SkillId);
	uint32& GenRef = AnchorGenerationMap.FindOrAdd(GenKey);
	++GenRef;

	FHKSourceInstance NewInst;
	NewInst.SourceInstanceId = NextInstanceId++;
	NewInst.SourceGeneration = GenRef;
	NewInst.RegisteredCommitSeq = CurrentCommitSeq;
	NewInst.Spec = Spec;
	const FString InitContrib = Spec.ContributorId.IsEmpty()
		? (Spec.AnchorKey.IsEmpty() ? TEXT("PRIMARY") : Spec.AnchorKey)
		: Spec.ContributorId;
	NewInst.Contributors.Add(InitContrib);
	NewInst.bActive = true;
	NewInst.bOwnerAlive = true;

	OutInstanceId = NewInst.SourceInstanceId;
	OutGeneration = NewInst.SourceGeneration;
	Instances.Add(MoveTemp(NewInst));

	FHKSourceLifecycleRecord Rec;
	Rec.Moment = EHKAtomicMoment::S01;
	Rec.SourceInstanceId = OutInstanceId;
	Rec.SourceGeneration = OutGeneration;
	Rec.OwnerSeat = Spec.OwnerSeat;
	Rec.Detail = Spec.SkillId;
	LifecycleLog.Add(MoveTemp(Rec));
	return true;
}

bool FHKSourceRegistry::TryReplaceAnchorInternal(
	int32 OwnerSeat,
	const FString& AnchorKey,
	const FHKSourceRegistrationSpec& NewSpec,
	bool bAllowTestPrivilege,
	uint64 CurrentCommitSeq,
	uint64& OutOldInstanceId,
	uint64& OutNewInstanceId,
	uint32& OutNewGeneration,
	FString& OutError)
{
	OutOldInstanceId = 0ULL;
	OutNewInstanceId = 0ULL;
	OutNewGeneration = 0U;
	OutError.Reset();

	if (AnchorKey.TrimStartAndEnd().IsEmpty())
	{
		OutError = TEXT("同槽替换要求非空 AnchorKey。");
		return false;
	}
	if (NewSpec.OwnerSeat != OwnerSeat || NewSpec.AnchorKey != AnchorKey)
	{
		OutError = TEXT("同槽替换失败：新来源的 OwnerSeat 或 AnchorKey 与待替换槽位不一致。");
		return false;
	}
	// 先全量预检新来源，任一失败零副作用返回，严禁提前撤销旧来源或写入 S02 日志
	if (!ValidateRegistrationSpec(NewSpec, bAllowTestPrivilege, OutError))
	{
		return false;
	}
	for (const FHKSourceInstance& Existing : Instances)
	{
		if (!Existing.bActive || Existing.Spec.OwnerSeat != NewSpec.OwnerSeat
			|| Existing.Spec.AnchorKey == AnchorKey || Existing.Spec.SkillId != NewSpec.SkillId)
		{
			continue;
		}
		if (Existing.Spec.SameNamePolicy == EHKSourceMergePolicy::Reject || NewSpec.SameNamePolicy == EHKSourceMergePolicy::Reject)
		{
			OutError = FString::Printf(TEXT("同槽替换失败：座位 %d 其他槽位已存在同名禁止重复技能 %s。"), OwnerSeat, *NewSpec.SkillId);
			return false;
		}
		if (Existing.Spec.SameNamePolicy != NewSpec.SameNamePolicy)
		{
			OutError = FString::Printf(TEXT("同槽替换失败：座位 %d 同名来源 %s 的合并策略冲突。"), OwnerSeat, *NewSpec.SkillId);
			return false;
		}
		if (NewSpec.SameNamePolicy == EHKSourceMergePolicy::Merge)
		{
			const FString Contributor = NewSpec.ContributorId.IsEmpty() ? NewSpec.AnchorKey : NewSpec.ContributorId;
			if (Contributor.IsEmpty() || Existing.Contributors.Contains(Contributor))
			{
				OutError = TEXT("同槽替换失败：合并贡献者重复或为空。");
				return false;
			}
			break;
		}
	}

	// 预检全部通过后原子撤销旧槽位来源并注册新来源
	for (FHKSourceInstance& Inst : Instances)
	{
		if (Inst.bActive && Inst.Spec.OwnerSeat == OwnerSeat && Inst.Spec.AnchorKey == AnchorKey)
		{
			OutOldInstanceId = Inst.SourceInstanceId;
			Inst.bActive = false;
			if (Inst.Spec.bLeaveZoneExclusive)
			{
				Inst.bLeaveSnapshotAvailable = true;
				Inst.LeaveSnapshotCommitSeq = CurrentCommitSeq;
			}
			FHKSourceLifecycleRecord Rec;
			Rec.Moment = EHKAtomicMoment::S02;
			Rec.SourceInstanceId = Inst.SourceInstanceId;
			Rec.SourceGeneration = Inst.SourceGeneration;
			Rec.OwnerSeat = OwnerSeat;
			Rec.Detail = TEXT("AnchorReplaced");
			LifecycleLog.Add(MoveTemp(Rec));
		}
	}

	return TryRegisterInternal(NewSpec, bAllowTestPrivilege, CurrentCommitSeq, OutNewInstanceId, OutNewGeneration, OutError);
}

bool FHKSourceRegistry::TryDeactivateSource(
	uint64 SourceInstanceId,
	uint32 ExpectedGeneration,
	uint64 CurrentCommitSeq,
	FString& OutError)
{
	OutError.Reset();
	for (FHKSourceInstance& Inst : Instances)
	{
		if (Inst.SourceInstanceId == SourceInstanceId)
		{
			if (!Inst.bActive)
			{
				OutError = TEXT("来源实例已失活，禁止重复注销。");
				return false;
			}
			if (ExpectedGeneration != 0U && Inst.SourceGeneration != ExpectedGeneration)
			{
				OutError = TEXT("来源世代不匹配，拒绝注销。");
				return false;
			}
			Inst.bActive = false;
			if (Inst.Spec.bLeaveZoneExclusive)
			{
				Inst.bLeaveSnapshotAvailable = true;
				Inst.LeaveSnapshotCommitSeq = CurrentCommitSeq;
			}
			FHKSourceLifecycleRecord Rec;
			Rec.Moment = EHKAtomicMoment::S02;
			Rec.SourceInstanceId = Inst.SourceInstanceId;
			Rec.SourceGeneration = Inst.SourceGeneration;
			Rec.OwnerSeat = Inst.Spec.OwnerSeat;
			Rec.Detail = TEXT("SourceDeactivated");
			LifecycleLog.Add(MoveTemp(Rec));
			return true;
		}
	}
	OutError = TEXT("目标来源实例不存在。");
	return false;
}

bool FHKSourceRegistry::TryRemoveContributor(
	uint64 SourceInstanceId,
	const FString& ContributorId,
	uint64 CurrentCommitSeq,
	bool& bOutDeactivated,
	FString& OutError)
{
	bOutDeactivated = false;
	OutError.Reset();
	for (FHKSourceInstance& Inst : Instances)
	{
		if (Inst.SourceInstanceId != SourceInstanceId || !Inst.bActive)
		{
			continue;
		}
		const int32 Removed = Inst.Contributors.Remove(ContributorId);
		if (Removed == 0)
		{
			OutError = FString::Printf(TEXT("来源 %llu 不存在贡献者 %s。"), SourceInstanceId, *ContributorId);
			return false;
		}
		if (Inst.Contributors.IsEmpty())
		{
			Inst.bActive = false;
			if (Inst.Spec.bLeaveZoneExclusive)
			{
				Inst.bLeaveSnapshotAvailable = true;
				Inst.LeaveSnapshotCommitSeq = CurrentCommitSeq;
			}
			bOutDeactivated = true;
			FHKSourceLifecycleRecord Rec;
			Rec.Moment = EHKAtomicMoment::S02;
			Rec.SourceInstanceId = Inst.SourceInstanceId;
			Rec.SourceGeneration = Inst.SourceGeneration;
			Rec.OwnerSeat = Inst.Spec.OwnerSeat;
			Rec.Detail = FString::Printf(TEXT("Deactivated@%llu"), CurrentCommitSeq);
			LifecycleLog.Add(MoveTemp(Rec));
		}
		return true;
	}
	OutError = FString::Printf(TEXT("未找到活跃来源实例 %llu。"), SourceInstanceId);
	return false;
}

bool FHKSourceRegistry::TryAddDisableToken(
	uint64 SourceInstanceId,
	const FString& Token,
	bool& bOutStateChanged,
	FString& OutError)
{
	bOutStateChanged = false;
	OutError.Reset();
	if (Token.TrimStartAndEnd().IsEmpty())
	{
		OutError = TEXT("封锁令牌不能为空。");
		return false;
	}
	for (FHKSourceInstance& Inst : Instances)
	{
		if (Inst.SourceInstanceId != SourceInstanceId)
		{
			continue;
		}
		if (Inst.DisableTokens.Contains(Token))
		{
			return true;
		}
		const bool bWasEnabled = Inst.DisableTokens.IsEmpty();
		Inst.DisableTokens.Add(Token);
		bOutStateChanged = bWasEnabled;
		if (bOutStateChanged)
		{
			FHKSourceLifecycleRecord Rec;
			Rec.Moment = EHKAtomicMoment::S03;
			Rec.SourceInstanceId = Inst.SourceInstanceId;
			Rec.SourceGeneration = Inst.SourceGeneration;
			Rec.OwnerSeat = Inst.Spec.OwnerSeat;
			Rec.Detail = FString::Printf(TEXT("Disabled:%s"), *Token);
			LifecycleLog.Add(MoveTemp(Rec));
		}
		return true;
	}
	OutError = FString::Printf(TEXT("未找到来源实例 %llu。"), SourceInstanceId);
	return false;
}

bool FHKSourceRegistry::TryRemoveDisableToken(
	uint64 SourceInstanceId,
	const FString& Token,
	bool& bOutRestored,
	FString& OutError)
{
	bOutRestored = false;
	OutError.Reset();
	for (FHKSourceInstance& Inst : Instances)
	{
		if (Inst.SourceInstanceId != SourceInstanceId)
		{
			continue;
		}
		if (Inst.DisableTokens.Remove(Token) == 0)
		{
			return true;
		}
		if (Inst.DisableTokens.IsEmpty())
		{
			bOutRestored = true;
			FHKSourceLifecycleRecord Rec;
			Rec.Moment = EHKAtomicMoment::S03;
			Rec.SourceInstanceId = Inst.SourceInstanceId;
			Rec.SourceGeneration = Inst.SourceGeneration;
			Rec.OwnerSeat = Inst.Spec.OwnerSeat;
			Rec.Detail = FString::Printf(TEXT("Restored:%s"), *Token);
			LifecycleLog.Add(MoveTemp(Rec));
		}
		return true;
	}
	OutError = FString::Printf(TEXT("未找到来源实例 %llu。"), SourceInstanceId);
	return false;
}

void FHKSourceRegistry::MarkOwnerDead(int32 OwnerSeat, uint64 CurrentCommitSeq)
{
	for (FHKSourceInstance& Inst : Instances)
	{
		if (Inst.Spec.OwnerSeat != OwnerSeat)
		{
			continue;
		}
		Inst.bOwnerAlive = false;
		if (Inst.bActive)
		{
			Inst.bActive = false;
			if (Inst.Spec.bDeathExclusive)
			{
				Inst.bDeathSnapshotAvailable = true;
				Inst.DeathSnapshotCommitSeq = CurrentCommitSeq;
			}
			FHKSourceLifecycleRecord Rec;
			Rec.Moment = EHKAtomicMoment::S02;
			Rec.SourceInstanceId = Inst.SourceInstanceId;
			Rec.SourceGeneration = Inst.SourceGeneration;
			Rec.OwnerSeat = OwnerSeat;
			Rec.Detail = FString::Printf(TEXT("OwnerDead@%llu"), CurrentCommitSeq);
			LifecycleLog.Add(MoveTemp(Rec));
		}
	}
}

void FHKSourceRegistry::MarkHistoricalSnapshotConsumed(uint64 SourceInstanceId, bool bDeathSnapshot)
{
	for (FHKSourceInstance& Inst : Instances)
	{
		if (Inst.SourceInstanceId == SourceInstanceId)
		{
			if (bDeathSnapshot)
			{
				Inst.bDeathSnapshotConsumed = true;
			}
			else
			{
				Inst.bLeaveSnapshotConsumed = true;
			}
			return;
		}
	}
}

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
