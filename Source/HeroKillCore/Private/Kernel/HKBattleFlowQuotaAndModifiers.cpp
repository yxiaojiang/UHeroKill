// 版权与工程归属：HeroKill
// 职责：实现全内核唯一额度仲裁层（方案统一静态、手工主辅印与正式配装口径，区分按发动与按成功协同锁定）、
//       统一支付后动作修正视图 ResolveSeatActionModifiers 及手工主辅印的运行期按席互斥入口。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

FHKSourceQuotaPolicy FHKBattleFlowKernel::ResolveSourceQuotaPolicyWithState(
	const FHKSourceInstance& Inst,
	const FHKSourceRegistry& TargetRegistry,
	const FHKLoadoutRuntime& TargetLoadout,
	const FHKSealLinkageRuntime& TargetSealLinkage,
	const TMap<uint64, FHKFlowListenerSpec>& TargetListeners,
	FHKLoadoutRuntime::FIsSeatAlive IsAlive,
	const FHKEffectiveSkill* LockedOverride,
	int32 TargetSeat)
{
	FHKSourceQuotaPolicy Policy;
	if (LockedOverride != nullptr)
	{
		Policy.EffectiveTurnLimit = FMath::Max(0, LockedOverride->Definition.LimitPerTurn);
		Policy.EffectiveMatchLimit = FMath::Max(0, LockedOverride->Definition.LimitPerMatch);
		Policy.bTurnLimitZeroed = LockedOverride->bTurnLimitZeroed;
		Policy.bMatchLimitZeroed = LockedOverride->bMatchLimitZeroed;
		Policy.ResetTiming = LockedOverride->Definition.ResetTiming;
		Policy.CountPolicy = LockedOverride->Definition.CountPolicy;
		return Policy;
	}

	if (const FHKLoadoutSkillInstance* LoadoutSkill = TargetLoadout.FindSkill(Inst.SourceInstanceId))
	{
		FHKEffectiveSkill Effective;
		if (TargetLoadout.ResolveEffectiveSkill(Inst.SourceInstanceId, TargetSeat, TargetRegistry, IsAlive, Effective))
		{
			Policy.EffectiveTurnLimit = FMath::Max(0, Effective.Definition.LimitPerTurn);
			Policy.EffectiveMatchLimit = FMath::Max(0, Effective.Definition.LimitPerMatch);
			Policy.bTurnLimitZeroed = Effective.bTurnLimitZeroed;
			Policy.bMatchLimitZeroed = Effective.bMatchLimitZeroed;
			Policy.ResetTiming = Effective.Definition.ResetTiming;
			Policy.CountPolicy = Effective.Definition.CountPolicy;
			return Policy;
		}
		// 来源暂时失活或被封锁时退回基础定义限次，避免退化为静态 0（无限次）造成误判。
		if (const FHeroKillSkillDefinition* BaseDef = TargetLoadout.FindSkillDefinition(LoadoutSkill->SkillId))
		{
			Policy.EffectiveTurnLimit = FMath::Max(0, BaseDef->LimitPerTurn);
			Policy.EffectiveMatchLimit = FMath::Max(0, BaseDef->LimitPerMatch);
			Policy.ResetTiming = BaseDef->ResetTiming;
			Policy.CountPolicy = BaseDef->CountPolicy;
			return Policy;
		}
	}

	const int32 BaseTurnLimit = FMath::Max(0, Inst.Spec.LimitPerTurn);
	Policy.EffectiveMatchLimit = FMath::Max(0, Inst.Spec.LimitPerMatch);
	if (!Inst.Spec.SkillId.IsEmpty())
	{
		const FHKSealEffectiveSnapshot Snap = TargetSealLinkage.ResolveEffectiveSnapshot(
			Inst.Spec.OwnerSeat, Inst.Spec.SkillId, BaseTurnLimit, 0, Inst.Spec.bMandatory, TargetRegistry);
		Policy.EffectiveTurnLimit = FMath::Max(0, Snap.EffectiveLimitPerTurn);
		Policy.bTurnLimitZeroed = (BaseTurnLimit > 0 && Policy.EffectiveTurnLimit <= 0);
	}
	else
	{
		Policy.EffectiveTurnLimit = BaseTurnLimit;
	}
	if (const FHKFlowListenerSpec* ListenerSpec = TargetListeners.Find(Inst.SourceInstanceId))
	{
		if (ListenerSpec->bCountOnSuccessOnly)
		{
			Policy.CountPolicy = EHeroKillSkillCountPolicy::OnSuccess;
		}
	}
	return Policy;
}

FHKSourceQuotaPolicy FHKBattleFlowKernel::ResolveSourceQuotaPolicy(
	const FHKSourceInstance& Inst,
	const FHKEffectiveSkill* LockedOverride,
	int32 TargetSeat) const
{
	return ResolveSourceQuotaPolicyWithState(
		Inst,
		Registry,
		LoadoutRuntime,
		SealLinkage,
		ListenersBySourceId,
		[this](int32 Seat) { return IsSeatAlive(Seat); },
		LockedOverride,
		TargetSeat);
}

bool FHKBattleFlowKernel::HasAvailableQuotaForPolicy(
	const FHKSourceInstance& Inst,
	const FHKSourceQuotaPolicy& Policy,
	int32 PendingReservedCount)
{
	if (Policy.bTurnLimitZeroed || Policy.bMatchLimitZeroed)
	{
		return false;
	}
	const int32 SafePending = FMath::Max(0, PendingReservedCount);
	const int32 UsedInWindow = (Policy.ResetTiming == EHeroKillSkillResetTiming::Match)
		? Inst.UsedThisMatch
		: Inst.UsedThisTurn;
	if (Policy.EffectiveTurnLimit > 0 && (UsedInWindow + SafePending) >= Policy.EffectiveTurnLimit)
	{
		return false;
	}
	if (Policy.EffectiveMatchLimit > 0 && (Inst.UsedThisMatch + SafePending) >= Policy.EffectiveMatchLimit)
	{
		return false;
	}
	return true;
}

bool FHKBattleFlowKernel::HasAvailableQuotaWithSeals(
	const FHKSourceInstance& Inst,
	const FHKEffectiveSkill* LockedOverride,
	int32 TargetSeat) const
{
	const FHKSourceQuotaPolicy Policy = ResolveSourceQuotaPolicy(Inst, LockedOverride, TargetSeat);
	const int32 Pending = PendingOnSuccessQuotaReservations.FindRef(Inst.SourceInstanceId);
	return HasAvailableQuotaForPolicy(Inst, Policy, Pending);
}

bool FHKBattleFlowKernel::TryConsumeSourceQuotaUnified(
	uint64 SourceInstanceId,
	uint32 SourceGeneration,
	FString& OutError,
	const FHKEffectiveSkill* LockedOverride,
	int32 TargetSeat,
	bool bAllowHistoricalSnapshot)
{
	OutError.Reset();
	const FHKSourceInstance* Inst = Registry.FindInstance(SourceInstanceId);
	if (!Inst)
	{
		OutError = TEXT("来源实例不存在");
		return false;
	}
	const bool bDeathExExempt = bAllowHistoricalSnapshot
		&& Inst->Spec.bDeathExclusive && Inst->bDeathSnapshotAvailable && !Inst->bDeathSnapshotConsumed;
	const bool bLeaveExExempt = bAllowHistoricalSnapshot
		&& Inst->Spec.bLeaveZoneExclusive && Inst->bLeaveSnapshotAvailable && !Inst->bLeaveSnapshotConsumed;
	const bool bHistoricalExempt = bDeathExExempt || bLeaveExExempt;
	if ((!Inst->bActive && !bHistoricalExempt)
		|| (!Inst->bOwnerAlive && !bDeathExExempt)
		|| (SourceGeneration != 0U && Inst->SourceGeneration != SourceGeneration)
		|| !Inst->DisableTokens.IsEmpty())
	{
		OutError = TEXT("来源实例已失活、世代不匹配或被封锁");
		return false;
	}
	const FHKSourceQuotaPolicy Policy = ResolveSourceQuotaPolicy(*Inst, LockedOverride, TargetSeat);
	const int32 Pending = PendingOnSuccessQuotaReservations.FindRef(SourceInstanceId);
	if (!HasAvailableQuotaForPolicy(*Inst, Policy, Pending))
	{
		OutError = TEXT("来源本回合或整局次数额度已耗尽");
		return false;
	}
	return Registry.TryConsumeQuotaWithPolicy(
		SourceInstanceId,
		Policy.EffectiveTurnLimit,
		Policy.bTurnLimitZeroed,
		Policy.EffectiveMatchLimit,
		Policy.bMatchLimitZeroed,
		Policy.ResetTiming == EHeroKillSkillResetTiming::Match,
		OutError);
}

EHKProbQuotaLockResult FHKBattleFlowKernel::TryLockProbQuotaBeforeRoll(
	const FHKProbSourceSpec& Spec,
	const FHKEffectiveSkill* LockedOverride,
	int32 TargetSeat)
{
	if (Spec.SourceInstanceId == 0ULL)
	{
		return EHKProbQuotaLockResult::ConsumedOnActivate;
	}
	const FHKSourceInstance* Inst = Registry.FindInstance(Spec.SourceInstanceId);
	if (!Inst || !Inst->bActive || !Inst->bOwnerAlive
		|| (Spec.SourceGeneration != 0U && Inst->SourceGeneration != Spec.SourceGeneration)
		|| !Inst->DisableTokens.IsEmpty())
	{
		return EHKProbQuotaLockResult::Denied;
	}
	const FHKSourceQuotaPolicy Policy = ResolveSourceQuotaPolicy(*Inst, LockedOverride, TargetSeat);
	const int32 Pending = PendingOnSuccessQuotaReservations.FindRef(Spec.SourceInstanceId);
	if (!HasAvailableQuotaForPolicy(*Inst, Policy, Pending))
	{
		return EHKProbQuotaLockResult::Denied;
	}
	if (Policy.CountPolicy == EHeroKillSkillCountPolicy::OnSuccess)
	{
		PendingOnSuccessQuotaReservations.FindOrAdd(Spec.SourceInstanceId) += 1;
		return EHKProbQuotaLockResult::ReservedOnSuccess;
	}
	FString IgnoredErr;
	return Registry.TryConsumeQuotaWithPolicy(
		Spec.SourceInstanceId,
		Policy.EffectiveTurnLimit,
		Policy.bTurnLimitZeroed,
		Policy.EffectiveMatchLimit,
		Policy.bMatchLimitZeroed,
		Policy.ResetTiming == EHeroKillSkillResetTiming::Match,
		IgnoredErr)
		? EHKProbQuotaLockResult::ConsumedOnActivate
		: EHKProbQuotaLockResult::Denied;
}

bool FHKBattleFlowKernel::FinalizeProbQuotaAfterRoll(
	const FHKProbSourceSpec& Spec,
	bool bSuccess,
	FString& OutError,
	const FHKEffectiveSkill* LockedOverride,
	int32 TargetSeat)
{
	OutError.Reset();
	if (Spec.SourceInstanceId == 0ULL)
	{
		return true;
	}
	if (int32* Pending = PendingOnSuccessQuotaReservations.Find(Spec.SourceInstanceId))
	{
		if (*Pending <= 1)
		{
			PendingOnSuccessQuotaReservations.Remove(Spec.SourceInstanceId);
		}
		else
		{
			--(*Pending);
		}
	}
	if (!bSuccess)
	{
		return true;
	}
	return TryConsumeSourceQuotaUnified(Spec.SourceInstanceId, Spec.SourceGeneration, OutError, LockedOverride, TargetSeat);
}

FHKSeatActionModifiers FHKBattleFlowKernel::ResolveSeatActionModifiers(
	int32 ActorSeat,
	const FString& ActionSkillKey,
	uint64 SourceInstanceId,
	int32 TargetSeat,
	const TSet<int32>& ExcludedCardIds) const
{
	(void)ExcludedCardIds;
	FHKSeatActionModifiers Mods;
	if (SourceInstanceId != 0ULL && LoadoutRuntime.FindSkill(SourceInstanceId) != nullptr)
	{
		FHKEffectiveSkill Effective;
		if (LoadoutRuntime.ResolveEffectiveSkill(
			SourceInstanceId, TargetSeat, Registry, [this](int32 Seat) { return IsSeatAlive(Seat); }, Effective))
		{
			Mods.ExtraAttackRange = Effective.Definition.SealAttackRangeDelta;
			Mods.ExtraDistanceAllowance = Effective.Definition.SealAttackRangeDelta;
			Mods.TargetCountDelta = Effective.Definition.SealTargetCountDelta;
			Mods.EffectiveCostDiscardCount = Effective.GetTotalCostCount();
			Mods.LoadoutEffective = MoveTemp(Effective);
		}
		return Mods;
	}

	// 正式配装席位与手工主辅印互斥，未命中正式来源时按手工主辅印快照解析。
	FHKSealEffectiveSnapshot Snap = SealLinkage.ResolveEffectiveSnapshot(
		ActorSeat, ActionSkillKey, 1, 0, false, Registry);
	if (Snap.SortedModifierKeys.IsEmpty()
		&& ResolveNativeCardRole(ActionSkillKey) == EHKCardRole::Strike
		&& ActionSkillKey != TEXT("CARD_STRIKE"))
	{
		Snap = SealLinkage.ResolveEffectiveSnapshot(ActorSeat, TEXT("CARD_STRIKE"), 1, 0, false, Registry);
	}
	Mods.ExtraAttackRange = Snap.EffectiveExtraDistance;
	Mods.ExtraDistanceAllowance = Snap.EffectiveExtraDistance;
	Mods.TargetCountDelta = Snap.EffectiveExtraMaxTargets;
	Mods.BaseStrikeLimit = FMath::Max(1, Snap.EffectiveLimitPerTurn);
	Mods.DamageDelta = Snap.TotalNumericDelta;
	Mods.EffectiveCostDiscardCount = Snap.EffectiveCostDiscardCount;
	Mods.LegacySealSnapshot = MoveTemp(Snap);
	return Mods;
}

bool FHKBattleFlowKernel::TryBindSeatSealLoadout(
	int32 OwnerSeat,
	const TArray<FHKSealSlotBinding>& Bindings,
	FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法绑定主辅印");
		return false;
	}
	if (!Players.IsValidIndex(OwnerSeat))
	{
		OutError = TEXT("席位越界，拒绝主辅印装载");
		return false;
	}
	// 运行期按席双向写前原子互斥：已启用正式配装的席位严禁混用手工主辅印绑定。
	if (LoadoutRuntime.FindSeat(OwnerSeat) != nullptr)
	{
		OutError = FString::Printf(TEXT("座位 %d 已启用正式配装，禁止再通过手工主辅印接口绑定"), OwnerSeat);
		return false;
	}
	// 运行期换装同样校验独立辅印与本席活跃显式概率来源的同组冲突，冲突时写前零副作用拒绝。
	for (const FHKSealSlotBinding& B : Bindings)
	{
		if (B.Quadrant != EHKSealQuadrant::IndependentSupportSeal || B.IndependentHookKind == EHKProbHookKind::None)
		{
			continue;
		}
		for (const FHKProbSourceSpec& Existing : RegisteredProbSources)
		{
			if (Existing.OwnerSeat != OwnerSeat)
			{
				continue;
			}
			if (Existing.SourceInstanceId != 0ULL)
			{
				const FHKSourceInstance* ExInst = Registry.FindInstance(Existing.SourceInstanceId);
				if (!ExInst || !ExInst->bActive || !ExInst->bOwnerAlive || ExInst->SourceGeneration != Existing.SourceGeneration)
				{
					continue;
				}
			}
			if (FHKSealLinkageRuntime::AreProbHooksConflicting(Existing.HookKind, Existing.RequiredEffectiveCardId, B.IndependentHookKind, B.IndependentRequiredEffectiveCardId))
			{
				OutError = FString::Printf(TEXT("座位 %d 独立辅印与已有活跃概率来源同组冲突（Hook=%d，Seal=%s）"),
					OwnerSeat, static_cast<int32>(B.IndependentHookKind), *B.SealId);
				return false;
			}
		}
	}
	return SealLinkage.TryBindSeatLoadoutAtomic(OwnerSeat, Bindings, Registry, NextCommitSeq, OutError);
}

bool FHKBattleFlowKernel::TrySwapSeatSupportSlots(
	int32 OwnerSeat,
	int32 SlotA,
	int32 SlotB,
	FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法交换辅印槽位");
		return false;
	}
	if (!Players.IsValidIndex(OwnerSeat))
	{
		OutError = TEXT("席位越界，无法交换辅印槽位");
		return false;
	}
	if (LoadoutRuntime.FindSeat(OwnerSeat) != nullptr)
	{
		OutError = FString::Printf(TEXT("座位 %d 已启用正式配装，禁止调用手工辅印换槽接口"), OwnerSeat);
		return false;
	}
	return SealLinkage.TrySwapSupportSlots(OwnerSeat, SlotA, SlotB, OutError);
}

FHKSealEffectiveSnapshot FHKBattleFlowKernel::ResolveSeatSkillSnapshot(
	int32 OwnerSeat,
	const FString& SkillId,
	int32 BaseLimitPerTurn,
	int32 BaseCostDiscardCount,
	bool bIsMandatorySkill) const
{
	return SealLinkage.ResolveEffectiveSnapshot(
		OwnerSeat, SkillId, BaseLimitPerTurn, BaseCostDiscardCount, bIsMandatorySkill, Registry);
}


FHKAuraTotals FHKBattleFlowKernel::GetAura(int32 Seat, const TSet<int32>& Excluded) const
{
	FHKAuraTotals Result;
	if (!IsSeatAlive(Seat)) return Result;
	for (const auto& Source : Registry.GetAllInstances())
	{
		if (Source.Spec.OwnerSeat != Seat || Source.Spec.Channel != EHKSourceChannel::Aura
			|| !Source.bActive || !Source.bOwnerAlive || !Source.DisableTokens.IsEmpty()) continue;
		if (Source.Spec.Category == EHKSourceCategory::Equipment)
		{
			bool bRemoved = false;
			for (int32 Id : Excluded)
			{
				const auto* Bound = EquipBoundSourceIdsByEntityId.Find(Id);
				if (Bound && Bound->Contains(Source.SourceInstanceId)) bRemoved = true;
			}
			if (bRemoved) continue;
		}
		const auto* Def = LoadoutRuntime.FindSkillDefinition(Source.Spec.SkillId);
		if (!Def || !Def->bEnabled || Def->TriggerMode != EHeroKillSkillTriggerMode::Passive) continue;
		for (const auto& Effect : Def->Effects)
		{
			auto Read = [&Effect](const TCHAR* Name)
			{
				int32 Value = 0;
				if (const auto* Param = Effect.Params.Find(Name)) Param->TryGetInt(Value);
				return Value;
			};
			if (Effect.HandlerId == TEXT("EFF_AURA_ATTACK_RANGE")) Result.Range += Read(TEXT("AttackRangeDelta"));
			else if (Effect.HandlerId == TEXT("EFF_AURA_DISTANCE_OFFSET"))
			{
				Result.Offensive += Read(TEXT("OffensiveDelta"));
				Result.Defensive += Read(TEXT("DefensiveDelta"));
			}
			else if (Effect.HandlerId == TEXT("EFF_AURA_HAND_LIMIT")) Result.HandLimit += Read(TEXT("HandLimitDelta"));
			else if (Effect.HandlerId == TEXT("EFF_AURA_STRIKE_LIMIT")) Result.Strikes += Read(TEXT("StrikeLimitDelta"));
			else if (Effect.HandlerId == TEXT("EFF_AURA_DAMAGE_MOD"))
			{
				Result.DealDamage += Read(TEXT("DealDamageDelta"));
				Result.TakeDamage += Read(TEXT("TakeDamageDelta"));
			}
			else if (Effect.HandlerId == TEXT("EFF_AURA_IGNORE_ARMOR")) Result.bIgnoreArmor = true;
		}
	}
	return Result;
}

int32 FHKBattleFlowKernel::GetHandLimit(int32 Seat) const
{
	return IsSeatAlive(Seat) ? FMath::Max(0, Players[Seat].CurrentHp + GetAura(Seat).HandLimit) : 0;
}
