// 版权与工程归属：HeroKill
// 职责：实现 M5 主辅印四象限联动运行期管理，确保槽位顺序无关、原子装载、确认期等级锁定与追加子效果预算守恒。
// 依赖：HKSealLinkage.h、HeroKillSkillCapabilityQuery.h。
// 生命周期边界：纯 C++ 值语义对象，零 UObject、零浮点、零 I/O。

#include "Kernel/HKSealLinkage.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

bool FHKSealLinkageRuntime::AreProbHooksConflicting(
	EHKProbHookKind HookA,
	const FString& CardA,
	EHKProbHookKind HookB,
	const FString& CardB)
{
	if (HookA == EHKProbHookKind::None || HookB == EHKProbHookKind::None || HookA != HookB)
	{
		return false;
	}
	if (HookA == EHKProbHookKind::GroupCardTrigger
		&& !CardA.IsEmpty() && !CardB.IsEmpty()
		&& !CardA.Equals(CardB, ESearchCase::CaseSensitive))
	{
		return false;
	}
	return true;
}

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

	// 1. 整批基础预检：席位合法、唯一主印、槽位非负且不重、等级 >= 1、独立辅印同组禁止重复。
	int32 MainSealCount = 0;
	TSet<int32> SeenSlots;
	TArray<TPair<EHKProbHookKind, FString>> SeenIndependentHooks;
	for (const FHKSealSlotBinding& B : Bindings)
	{
		if (B.SealId.IsEmpty() || B.SealLevel <= 0 || B.SlotIndex < 0)
		{
			OutError = TEXT("印记 ID 为空、槽位非法或等级非法（须 >= 1），整批原子拒绝");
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
		if (B.Quadrant == EHKSealQuadrant::IndependentSupportSeal && B.IndependentHookKind != EHKProbHookKind::None)
		{
			if (B.IndependentBasePermyriad < 0 || B.IndependentBasePermyriad > 10000)
			{
				OutError = TEXT("独立辅印基础万分比非法，整批原子拒绝");
				return false;
			}
			for (const TPair<EHKProbHookKind, FString>& Seen : SeenIndependentHooks)
			{
				if (AreProbHooksConflicting(Seen.Key, Seen.Value, B.IndependentHookKind, B.IndependentRequiredEffectiveCardId))
				{
					OutError = FString::Printf(TEXT("座位 %d 禁止在配装中重复绑定同组独立辅印（Hook=%d，Seal=%s）"),
						OwnerSeat, static_cast<int32>(B.IndependentHookKind), *B.SealId);
					return false;
				}
			}
			SeenIndependentHooks.Emplace(B.IndependentHookKind, B.IndependentRequiredEffectiveCardId);
		}
	}

	// 2. 在影子注册表上执行完整卸载旧绑定 + 登记新批次（沿用 FHKSourceRegistry 统一同名策略与锚点规则），任一失败零副作用回退。
	FHKSourceRegistry ScratchRegistry = Registry;
	uint64 ScratchCommitSeq = InOutCommitSeq;
	if (const TArray<FSeatSlotRecord>* OldRecs = RecordsBySeat.Find(OwnerSeat))
	{
		for (const FSeatSlotRecord& OldRec : *OldRecs)
		{
			if (OldRec.SourceInstanceId == 0ULL)
			{
				continue;
			}
			FString IgnErr;
			if (OldRec.bMergedIntoExisting)
			{
				bool bDeactivated = false;
				ScratchRegistry.TryRemoveContributor(OldRec.SourceInstanceId, OldRec.ContributorId, ScratchCommitSeq++, bDeactivated, IgnErr);
			}
			else
			{
				ScratchRegistry.TryDeactivateSource(OldRec.SourceInstanceId, OldRec.SourceGeneration, ScratchCommitSeq++, IgnErr);
			}
		}
	}

	TArray<FSeatSlotRecord> NewRecords;
	NewRecords.Reserve(Bindings.Num());
	for (const FHKSealSlotBinding& B : Bindings)
	{
		FHKSourceRegistrationSpec Spec;
		Spec.OwnerSeat = OwnerSeat;
		// 主印与独立辅印以宿主/目标技能名入表（便于与同席原生 Reject 来源统一冲突校验）；附着辅印以自身 SealId 入表避免误撞宿主。
		const bool bUseTargetSkillIdentity = B.bIsMainSeal || (B.Quadrant == EHKSealQuadrant::IndependentSupportSeal);
		Spec.SkillId = (bUseTargetSkillIdentity && !B.TargetSkillId.IsEmpty()) ? B.TargetSkillId : B.SealId;
		Spec.HandlerId = FString::Printf(TEXT("%s_Slot%d"), *B.SealId, B.SlotIndex);
		Spec.Category = B.bIsMainSeal
			? EHKSourceCategory::MainSeal
			: (B.Quadrant == EHKSealQuadrant::IndependentSupportSeal
				? EHKSourceCategory::IndependentSupportSeal
				: EHKSourceCategory::MainSeal);
		if (B.bIsMainSeal && B.bGrantsActiveSkill)
		{
			Spec.Channel = EHKSourceChannel::Active;
			Spec.LimitPerTurn = FMath::Max(0, B.GrantedActiveLimitPerTurn);
			Spec.bMandatory = B.bGrantedActiveMandatory;
		}
		else if (B.Quadrant == EHKSealQuadrant::AppendedSubEffect)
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
		Spec.SameNamePolicy = B.SameNamePolicy;
		Spec.ContributorId = B.StableModifierKey.IsEmpty()
			? FString::Printf(TEXT("%s_Slot%d"), *B.SealId, B.SlotIndex)
			: B.StableModifierKey;
		Spec.AnchorKey = FString::Printf(TEXT("SealSlot:%d:%s"), B.SlotIndex, *B.SealId);
		Spec.LogicalSlotIndex = B.SlotIndex;

		const int32 PrevInstCount = ScratchRegistry.GetAllInstances().Num();
		uint64 SrcId = 0ULL;
		uint32 SrcGen = 0U;
		if (!ScratchRegistry.TryRegisterSource(Spec, ScratchCommitSeq++, SrcId, SrcGen, OutError))
		{
			// 影子注册表直接丢弃，原 Registry、CommitSeq、旧绑定及世代完全不变。
			return false;
		}

		FSeatSlotRecord Rec;
		Rec.Binding = B;
		Rec.SourceInstanceId = SrcId;
		Rec.SourceGeneration = SrcGen;
		Rec.ContributorId = Spec.ContributorId;
		Rec.bMergedIntoExisting = (ScratchRegistry.GetAllInstances().Num() == PrevInstCount);
		NewRecords.Add(MoveTemp(Rec));
	}

	// 3. 整批全部通过后一次性原子提交。
	Registry = MoveTemp(ScratchRegistry);
	InOutCommitSeq = ScratchCommitSeq;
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

	// 检查该席位对某自定义宿主技能是否存在合法宿主（主印或注册表中的其他活跃来源，内置牌名如 CARD_STRIKE 默认视为存在）。
	auto HasActiveHostForSkill = [&](const FString& HostSkillId) -> bool
	{
		if (HostSkillId.IsEmpty() || HostSkillId.StartsWith(TEXT("CARD_")))
		{
			return true;
		}
		for (const FSeatSlotRecord& R : *Recs)
		{
			if (R.Binding.bIsMainSeal && (R.Binding.TargetSkillId == HostSkillId || R.Binding.SealId == HostSkillId))
			{
				const FHKSourceInstance* MInst = Registry.FindInstance(R.SourceInstanceId);
				if (MInst && MInst->bActive && MInst->SourceGeneration == R.SourceGeneration && MInst->DisableTokens.IsEmpty())
				{
					return true;
				}
			}
		}
		for (const FHKSourceInstance& Inst : Registry.GetAllInstances())
		{
			if (Inst.bActive && Inst.bOwnerAlive && Inst.DisableTokens.IsEmpty()
				&& Inst.Spec.OwnerSeat == OwnerSeat && Inst.Spec.SkillId == HostSkillId)
			{
				return true;
			}
		}
		return false;
	};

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
		const bool bIsAttachedSupport = !Rec.Binding.bIsMainSeal && Rec.Binding.Quadrant != EHKSealQuadrant::IndependentSupportSeal;
		if (bIsAttachedSupport && !Rec.Binding.TargetSkillId.IsEmpty() && !HasActiveHostForSkill(Rec.Binding.TargetSkillId))
		{
			Snap.DiagnosticNotes.Add(FString::Printf(TEXT("InactiveOrphan:Slot=%d:Seal=%s:Target=%s"),
				Rec.Binding.SlotIndex, *Rec.Binding.SealId, *Rec.Binding.TargetSkillId));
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
			// 费用按真实增量汇总；强制技能带选牌费用时由受理入口整项拒绝，绝不把加费当作不存在而免费生效。
			Snap.EffectiveCostDiscardCount = FMath::Max(0, Snap.EffectiveCostDiscardCount + B.CostDiscardDelta);
			if (bIsMandatorySkill && B.CostDiscardDelta > 0)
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
				PSpec.RequiredEffectiveCardId = B.IndependentRequiredEffectiveCardId;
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

TArray<FString> FHKSealLinkageRuntime::GetSeatOrphanDiagnostics(int32 OwnerSeat, const FHKSourceRegistry& Registry) const
{
	TArray<FString> Result;
	const TArray<FSeatSlotRecord>* Recs = RecordsBySeat.Find(OwnerSeat);
	if (!Recs)
	{
		return Result;
	}
	for (const FSeatSlotRecord& Rec : *Recs)
	{
		const bool bIsAttachedSupport = !Rec.Binding.bIsMainSeal && Rec.Binding.Quadrant != EHKSealQuadrant::IndependentSupportSeal;
		if (!bIsAttachedSupport || Rec.Binding.TargetSkillId.IsEmpty() || Rec.Binding.TargetSkillId.StartsWith(TEXT("CARD_")))
		{
			continue;
		}
		bool bHasHost = false;
		for (const FSeatSlotRecord& Other : *Recs)
		{
			if (Other.Binding.bIsMainSeal && (Other.Binding.TargetSkillId == Rec.Binding.TargetSkillId || Other.Binding.SealId == Rec.Binding.TargetSkillId))
			{
				const FHKSourceInstance* MInst = Registry.FindInstance(Other.SourceInstanceId);
				if (MInst && MInst->bActive && MInst->SourceGeneration == Other.SourceGeneration && MInst->DisableTokens.IsEmpty())
				{
					bHasHost = true;
					break;
				}
			}
		}
		if (!bHasHost)
		{
			for (const FHKSourceInstance& Inst : Registry.GetAllInstances())
			{
				if (Inst.bActive && Inst.bOwnerAlive && Inst.DisableTokens.IsEmpty()
					&& Inst.Spec.OwnerSeat == OwnerSeat && Inst.Spec.SkillId == Rec.Binding.TargetSkillId)
				{
					bHasHost = true;
					break;
				}
			}
		}
		if (!bHasHost)
		{
			Result.Add(FString::Printf(TEXT("InactiveOrphan:Slot=%d:Seal=%s:Target=%s"),
				Rec.Binding.SlotIndex, *Rec.Binding.SealId, *Rec.Binding.TargetSkillId));
		}
	}
	return Result;
}

bool FHKSealLinkageRuntime::TryFindGrantedMainSealActiveSkill(
	int32 OwnerSeat,
	const FString& SkillId,
	const FHKSourceRegistry& Registry,
	FHKSealSlotBinding& OutBinding,
	uint64& OutSourceInstanceId) const
{
	OutSourceInstanceId = 0ULL;
	const TArray<FSeatSlotRecord>* Recs = RecordsBySeat.Find(OwnerSeat);
	if (!Recs || SkillId.IsEmpty())
	{
		return false;
	}
	for (const FSeatSlotRecord& Rec : *Recs)
	{
		if (!Rec.Binding.bIsMainSeal || !Rec.Binding.bGrantsActiveSkill)
		{
			continue;
		}
		const FString GrantedId = !Rec.Binding.TargetSkillId.IsEmpty() ? Rec.Binding.TargetSkillId : Rec.Binding.SealId;
		if (!GrantedId.Equals(SkillId, ESearchCase::CaseSensitive))
		{
			continue;
		}
		const FHKSourceInstance* Inst = Registry.FindInstance(Rec.SourceInstanceId);
		if (!Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->SourceGeneration != Rec.SourceGeneration || !Inst->DisableTokens.IsEmpty())
		{
			return false;
		}
		OutBinding = Rec.Binding;
		OutSourceInstanceId = Rec.SourceInstanceId;
		return true;
	}
	return false;
}

void FHKSealLinkageRuntime::CollectActiveIndependentProbSources(
	int32 OwnerSeat,
	const FHKSourceRegistry& Registry,
	TArray<FHKProbSourceSpec>& OutSources) const
{
	const TArray<FSeatSlotRecord>* Recs = RecordsBySeat.Find(OwnerSeat);
	if (!Recs)
	{
		return;
	}
	for (const FSeatSlotRecord& Rec : *Recs)
	{
		if (Rec.Binding.Quadrant != EHKSealQuadrant::IndependentSupportSeal
			|| Rec.Binding.IndependentHookKind == EHKProbHookKind::None)
		{
			continue;
		}
		const FHKSourceInstance* Inst = Registry.FindInstance(Rec.SourceInstanceId);
		if (!Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->SourceGeneration != Rec.SourceGeneration || !Inst->DisableTokens.IsEmpty())
		{
			continue;
		}
		FHKProbSourceSpec PSpec;
		PSpec.SourceInstanceId = Rec.SourceInstanceId;
		PSpec.SourceGeneration = Rec.SourceGeneration;
		PSpec.OwnerSeat = OwnerSeat;
		PSpec.SkillId = Rec.Binding.SealId;
		PSpec.Level = Rec.Binding.SealLevel;
		PSpec.HandlerIndex = 0;
		PSpec.HookKind = Rec.Binding.IndependentHookKind;
		PSpec.UnitKind = Rec.Binding.IndependentUnitKind;
		PSpec.BasePermyriad = Rec.Binding.IndependentBasePermyriad;
		PSpec.RequiredEffectiveCardId = Rec.Binding.IndependentRequiredEffectiveCardId;
		PSpec.bIsIndependentSupportSeal = true;
		PSpec.bActive = true;
		PSpec.bDisabled = false;
		OutSources.Add(MoveTemp(PSpec));
	}
}
