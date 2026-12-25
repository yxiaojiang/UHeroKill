// 版权与工程归属：HeroKill
// 职责：实现 M5 主辅印四象限联动运行期管理，确保槽位顺序无关、原子装载、确认期等级锁定与追加子效果预算守恒。
// 依赖：HKSealLinkage.h、HeroKillSkillCapabilityQuery.h。
// 生命周期边界：纯 C++ 值语义对象，零 UObject、零浮点、零 I/O。

#include "Kernel/HKSealLinkage.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

void FHKSealLinkageRuntime::Reset()
{
	BindingsBySeat.Reset();
	RecordsBySeat.Reset();
}

bool FHKSealLinkageRuntime::TryBindSeatLoadoutAtomic(
	int32 OwnerSeat,
	const TArray<FHKSealSlotBinding>& Bindings,
	FHKSourceRegistry& Registry,
	uint64& InOutCommitSeq,
	FString& OutError)
{
	OutError.Reset();
	if (OwnerSeat < 0)
	{
		OutError = TEXT("席位号非法，拒绝主辅印装载");
		return false;
	}

	// 1. 整批原子预检：唯一主印、槽位不重、等级 >= 1、Reject 策略不冲突。
	int32 MainSealCount = 0;
	TSet<int32> SeenSlots;
	TMap<FString, EHKSourceMergePolicy> SeenPolicyByKey;
	for (const FHKSealSlotBinding& B : Bindings)
	{
		if (B.SealId.IsEmpty() || B.SealLevel <= 0)
		{
			OutError = TEXT("印记 ID 为空或等级非法（须 >= 1），整批原子拒绝");
			return false;
		}
		if (SeenSlots.Contains(B.SlotIndex))
		{
			OutError = TEXT("同一席位存在重复印记槽位索引，整批原子拒绝");
			return false;
		}
		SeenSlots.Add(B.SlotIndex);
		if (B.bIsMainSeal)
		{
			++MainSealCount;
			if (MainSealCount > 1)
			{
				OutError = TEXT("单将配装仅允许绑定 1 枚主印，整批原子拒绝");
				return false;
			}
		}
		const FString DupKey = FString::Printf(TEXT("%s::%s::%d"),
			*B.TargetSkillId, *B.SealId, static_cast<int32>(B.Quadrant));
		if (const EHKSourceMergePolicy* Prev = SeenPolicyByKey.Find(DupKey))
		{
			if (*Prev == EHKSourceMergePolicy::Reject || B.SameNamePolicy == EHKSourceMergePolicy::Reject)
			{
				OutError = FString::Printf(TEXT("同主同名印记 %s 违反 Reject 策略，整批原子拒绝"), *B.SealId);
				return false;
			}
		}
		else
		{
			SeenPolicyByKey.Add(DupKey, B.SameNamePolicy);
		}
	}

	// 2. 先注销该席位旧绑定，再按新配置统一登记到 FHKSourceRegistry。
	if (const TArray<FSeatSlotRecord>* OldRecs = RecordsBySeat.Find(OwnerSeat))
	{
		for (const FSeatSlotRecord& OldRec : *OldRecs)
		{
			if (OldRec.SourceInstanceId != 0ULL)
			{
				FString IgnErr;
				Registry.TryDeactivateSource(OldRec.SourceInstanceId, OldRec.SourceGeneration, InOutCommitSeq++, IgnErr);
			}
		}
	}

	TArray<FSeatSlotRecord> NewRecords;
	NewRecords.Reserve(Bindings.Num());
	for (const FHKSealSlotBinding& B : Bindings)
	{
		FHKSourceRegistrationSpec Spec;
		Spec.OwnerSeat = OwnerSeat;
		Spec.SkillId = B.TargetSkillId.IsEmpty() ? B.SealId : B.TargetSkillId;
		Spec.HandlerId = FString::Printf(TEXT("%s_Slot%d"), *B.SealId, B.SlotIndex);
		Spec.Category = B.bIsMainSeal
			? EHKSourceCategory::MainSeal
			: (B.Quadrant == EHKSealQuadrant::IndependentSupportSeal
				? EHKSourceCategory::IndependentSupportSeal
				: EHKSourceCategory::MainSeal);
		if (B.Quadrant == EHKSealQuadrant::AppendedSubEffect)
		{
			Spec.Channel = EHKSourceChannel::AppendedSubEffect;
		}
		else if (B.Quadrant == EHKSealQuadrant::IndependentSupportSeal)
		{
			Spec.Channel = EHKSourceChannel::ProbModifier;
		}
		else
		{
			Spec.Channel = EHKSourceChannel::Aura;
		}
		Spec.SameNamePolicy = EHKSourceMergePolicy::Independent;
		Spec.ContributorId = B.StableModifierKey.IsEmpty() ? B.SealId : B.StableModifierKey;
		Spec.AnchorKey = FString::Printf(TEXT("SealSlot:%d:%s"), B.SlotIndex, *B.SealId);
		Spec.LogicalSlotIndex = B.SlotIndex;

		uint64 SrcId = 0ULL;
		uint32 SrcGen = 0U;
		if (!Registry.TryRegisterSource(Spec, InOutCommitSeq++, SrcId, SrcGen, OutError))
		{
			// 失败时回滚本次已注册实例，保持原子性。
			for (const FSeatSlotRecord& Added : NewRecords)
			{
				FString IgnErr;
				Registry.TryDeactivateSource(Added.SourceInstanceId, Added.SourceGeneration, InOutCommitSeq++, IgnErr);
			}
			return false;
		}

		FSeatSlotRecord Rec;
		Rec.Binding = B;
		Rec.SourceInstanceId = SrcId;
		Rec.SourceGeneration = SrcGen;
		NewRecords.Add(MoveTemp(Rec));
	}

	BindingsBySeat.Add(OwnerSeat, Bindings);
	RecordsBySeat.Add(OwnerSeat, MoveTemp(NewRecords));
	return true;
}

bool FHKSealLinkageRuntime::TrySwapSupportSlots(int32 OwnerSeat, int32 SlotA, int32 SlotB, FString& OutError)
{
	OutError.Reset();
	TArray<FHKSealSlotBinding>* Bindings = BindingsBySeat.Find(OwnerSeat);
	TArray<FSeatSlotRecord>* Records = RecordsBySeat.Find(OwnerSeat);
	if (!Bindings || !Records)
	{
		OutError = TEXT("席位未绑定任何主辅印");
		return false;
	}
	int32 IdxA = INDEX_NONE;
	int32 IdxB = INDEX_NONE;
	for (int32 i = 0; i < Bindings->Num(); ++i)
	{
		if ((*Bindings)[i].SlotIndex == SlotA) IdxA = i;
		if ((*Bindings)[i].SlotIndex == SlotB) IdxB = i;
	}
	if (IdxA == INDEX_NONE || IdxB == INDEX_NONE)
	{
		OutError = TEXT("待交换的辅印槽位不存在");
		return false;
	}
	if ((*Bindings)[IdxA].bIsMainSeal || (*Bindings)[IdxB].bIsMainSeal)
	{
		OutError = TEXT("禁止将主印槽位与辅印槽位互换");
		return false;
	}
	Swap((*Bindings)[IdxA].SlotIndex, (*Bindings)[IdxB].SlotIndex);
	Swap((*Records)[IdxA].Binding.SlotIndex, (*Records)[IdxB].Binding.SlotIndex);
	Swap((*Bindings)[IdxA], (*Bindings)[IdxB]);
	Swap((*Records)[IdxA], (*Records)[IdxB]);
	return true;
}

FHKSealEffectiveSnapshot FHKSealLinkageRuntime::ResolveEffectiveSnapshot(
	int32 OwnerSeat,
	const FString& SkillId,
	int32 BaseLimitPerTurn,
	int32 BaseCostDiscardCount,
	bool bIsMandatorySkill,
	const FHKSourceRegistry& Registry) const
{
	FHKSealEffectiveSnapshot Snap;
	Snap.OwnerSeat = OwnerSeat;
	Snap.SkillId = SkillId;
	Snap.EffectiveLevel = 1;
	Snap.EffectiveLimitPerTurn = BaseLimitPerTurn;
	Snap.EffectiveCostDiscardCount = BaseCostDiscardCount;
	Snap.bNumericParamConsumed = !SkillId.IsEmpty();

	const TArray<FSeatSlotRecord>* Recs = RecordsBySeat.Find(OwnerSeat);
	if (!Recs)
	{
		return Snap;
	}

	// 收集本技能对应的所有活跃且未被封锁的来源，严格按稳定业务键排序（绝不依赖 SlotIndex 或注册序）。
	TArray<const FSeatSlotRecord*> ActiveMatches;
	for (const FSeatSlotRecord& Rec : *Recs)
	{
		const FHKSourceInstance* Inst = Registry.FindInstance(Rec.SourceInstanceId);
		if (!Inst || !Inst->bActive || Inst->SourceGeneration != Rec.SourceGeneration || Inst->DisableTokens.Num() > 0)
		{
			continue;
		}
		const bool bMatchesSkill = Rec.Binding.TargetSkillId.IsEmpty() || Rec.Binding.TargetSkillId == SkillId;
		if (!bMatchesSkill)
		{
			continue;
		}
		ActiveMatches.Add(&Rec);
	}

	ActiveMatches.Sort([](const FSeatSlotRecord& A, const FSeatSlotRecord& B)
	{
		const FString& KeyA = A.Binding.StableModifierKey.IsEmpty() ? A.Binding.SealId : A.Binding.StableModifierKey;
		const FString& KeyB = B.Binding.StableModifierKey.IsEmpty() ? B.Binding.SealId : B.Binding.StableModifierKey;
		if (A.Binding.Quadrant != B.Binding.Quadrant)
		{
			return static_cast<uint8>(A.Binding.Quadrant) < static_cast<uint8>(B.Binding.Quadrant);
		}
		if (A.Binding.AppendedEffectPriority != B.Binding.AppendedEffectPriority)
		{
			return A.Binding.AppendedEffectPriority > B.Binding.AppendedEffectPriority;
		}
		return KeyA < KeyB;
	});

	for (const FSeatSlotRecord* RecPtr : ActiveMatches)
	{
		const FHKSealSlotBinding& B = RecPtr->Binding;
		const FString ModKey = B.StableModifierKey.IsEmpty() ? B.SealId : B.StableModifierKey;
		Snap.SortedModifierKeys.Add(ModKey);

		if (B.bIsMainSeal)
		{
			Snap.EffectiveLevel = FMath::Max(Snap.EffectiveLevel, B.SealLevel);
		}

		switch (B.Quadrant)
		{
		case EHKSealQuadrant::NumericParam:
			Snap.TotalNumericDelta += B.NumericDelta;
			Snap.EffectiveExtraDistance += B.ExtraDistance;
			Snap.EffectiveExtraMaxTargets += B.ExtraMaxTargets;
			if (!Snap.bNumericParamConsumed && B.NumericDelta != 0)
			{
				Snap.DiagnosticNotes.Add(FString::Printf(TEXT("UnconsumedNumericParam:%s:%s"), *SkillId, *ModKey));
			}
			break;

		case EHKSealQuadrant::QuotaCostCondition:
			Snap.EffectiveLimitPerTurn += B.ExtraLimitPerTurn;
			// 强制技能禁止外部辅印为其强加选牌费用（隔离实杀强制成本契约）。
			if (!bIsMandatorySkill || B.CostDiscardDelta <= 0)
			{
				Snap.EffectiveCostDiscardCount = FMath::Max(0, Snap.EffectiveCostDiscardCount + B.CostDiscardDelta);
			}
			else
			{
				Snap.DiagnosticNotes.Add(FString::Printf(TEXT("MandatoryCostIsolated:%s:%s"), *SkillId, *ModKey));
			}
			break;

		case EHKSealQuadrant::AppendedSubEffect:
			if (!B.AppendedEffectId.IsEmpty())
			{
				Snap.OrderedAppendedEffectIds.Add(B.AppendedEffectId);
			}
			break;

		case EHKSealQuadrant::IndependentSupportSeal:
			if (B.IndependentHookKind != EHKProbHookKind::None)
			{
				FHKProbSourceSpec PSpec;
				PSpec.SourceInstanceId = RecPtr->SourceInstanceId;
				PSpec.SourceGeneration = RecPtr->SourceGeneration;
				PSpec.OwnerSeat = OwnerSeat;
				PSpec.SkillId = B.SealId;
				PSpec.Level = B.SealLevel;
				PSpec.HandlerIndex = 0;
				PSpec.HookKind = B.IndependentHookKind;
				PSpec.UnitKind = B.IndependentUnitKind;
				PSpec.BasePermyriad = B.IndependentBasePermyriad;
				PSpec.bIsIndependentSupportSeal = true;
				PSpec.bActive = true;
				PSpec.bDisabled = false;
				Snap.IndependentSources.Add(MoveTemp(PSpec));
			}
			break;

		default:
			break;
		}
	}

	return Snap;
}

bool FHKSealLinkageRuntime::ExecuteAppendedSubEffects(
	const FHKSealEffectiveSnapshot& Snapshot,
	int32& InOutRemainingBudget,
	bool bTargetStillAlive,
	TArray<FString>& OutExecutedEffects,
	FString& OutStopReason) const
{
	OutExecutedEffects.Reset();
	OutStopReason.Reset();

	for (const FString& EffectId : Snapshot.OrderedAppendedEffectIds)
	{
		if (!bTargetStillAlive)
		{
			OutStopReason = TEXT("目标已阵亡，中止剩余追加子效果");
			return false;
		}
		if (InOutRemainingBudget <= 0)
		{
			OutStopReason = TEXT("事件预算耗尽，中止剩余追加子效果");
			return false;
		}
		--InOutRemainingBudget;
		OutExecutedEffects.Add(EffectId);
	}
	return true;
}

const TArray<FHKSealSlotBinding>* FHKSealLinkageRuntime::FindSeatBindings(int32 OwnerSeat) const
{
	return BindingsBySeat.Find(OwnerSeat);
}
