// 版权与工程归属：HeroKill
// 职责：实现技能注册、真实来源锚点、稳定排序和基于实时对局的双点重验。
// 依赖：HeroKillSkillRegistry.h 与 HeroKillBattle.h（只读访问）。
// 生命周期边界：重验全程只读，绝不扣费、不累加次数、不推进随机流。

#include "Skills/HeroKillSkillRegistry.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Skills/HeroKillSkillEffects.h"
#include "Skills/HeroKillVirtualCardConvert.h"

namespace
{
	FString CategoryNameOf(EHeroKillSkillInstanceSource Source)
	{
		switch (Source)
		{
		case EHeroKillSkillInstanceSource::Innate: return TEXT("Innate");
		case EHeroKillSkillInstanceSource::MainSeal: return TEXT("MainSeal");
		case EHeroKillSkillInstanceSource::Equipment: return TEXT("Equipment");
		case EHeroKillSkillInstanceSource::Temporary: return TEXT("Temporary");
		default: return TEXT("Unknown");
		}
	}

	int32 SeatDistance(int32 Seat, int32 ActiveSeat)
	{
		return (Seat - ActiveSeat + 2) % 2;
	}

	bool TriggerLess(const FHeroKillSkillTrigger& Left, const FHeroKillSkillTrigger& Right, int32 ActiveSeat)
	{
		if (Left.PhaseOrder != Right.PhaseOrder)
		{
			return Left.PhaseOrder < Right.PhaseOrder;
		}
		if (Left.Priority != Right.Priority)
		{
			return Left.Priority > Right.Priority;
		}
		const int32 LeftDistance = SeatDistance(Left.OwnerSeat, ActiveSeat);
		const int32 RightDistance = SeatDistance(Right.OwnerSeat, ActiveSeat);
		if (LeftDistance != RightDistance)
		{
			return LeftDistance < RightDistance;
		}
		if (Left.OwnerSeat != Right.OwnerSeat)
		{
			return Left.OwnerSeat < Right.OwnerSeat;
		}
		if (Left.SourceCategoryName != Right.SourceCategoryName)
		{
			return Left.SourceCategoryName < Right.SourceCategoryName;
		}
		if (Left.DefId != Right.DefId)
		{
			return Left.DefId < Right.DefId;
		}
		if (Left.StableInstanceId != Right.StableInstanceId)
		{
			return Left.StableInstanceId < Right.StableInstanceId;
		}
		return Left.EffectIndex < Right.EffectIndex;
	}

	/** 判断技能是否声明了判定成功后延后选择目标。 */
	bool HasDeferredTargetChoice(const FHeroKillSkillDefinition& Def)
	{
		for (const FHeroKillEffectSpec& Effect : Def.Effects)
		{
			if (const FHeroKillEffectParamValue* Param = Effect.Params.Find(TEXT("RequireTargetChoice")))
			{
				bool bRequire = false;
				if (Param->TryGetBool(bRequire) && bRequire)
				{
					return true;
				}
			}
		}
		return false;
	}

	/** 校验目标规则与实时目标存活状态（对延后选目标技能，在未预绑目标时仅校验存在至少一个合法存活目标）。 */
	bool ValidateTargetRule(
		const FHeroKillBattle& Battle,
		int32 OwnerSeat,
		const FHeroKillSkillDefinition& Def,
		const FHeroKillSkillRecheckContext& Context,
		FString& OutSkipReason)
	{
		const FString& TargetRule = Def.TargetRule;
		if (TargetRule == TEXT("None"))
		{
			return true;
		}
		if (1LL + static_cast<int64>(Def.SealTargetCountDelta) <= 0)
		{
			OutSkipReason = TEXT("目标数量修正后无合法目标");
			return false;
		}
		if (!Context.bHasTargetSeat)
		{
			// 若技能声明在判定成功后才选择目标（RequireTargetChoice=true），则出队与确认阶段不要求事件预绑目标，
			// 只需核对当前场上至少存在一个满足 TargetRule 的存活目标即可放行。
			if (HasDeferredTargetChoice(Def))
			{
				for (int32 Seat = 0; Seat < 2; ++Seat)
				{
					const FHeroKillPlayerState* Candidate = Battle.FindPlayer(Seat);
					if (Candidate == nullptr || !Candidate->bAlive)
					{
						continue;
					}
					if (TargetRule == TEXT("Self") && Seat != OwnerSeat)
					{
						continue;
					}
					if (TargetRule == TEXT("Other") && Seat == OwnerSeat)
					{
						continue;
					}
					return true;
				}
				OutSkipReason = TEXT("没有满足目标规则的存活目标");
				return false;
			}
			OutSkipReason = TEXT("缺少目标上下文");
			return false;
		}
		const FHeroKillPlayerState* Target = Battle.FindPlayer(Context.TargetSeat);
		if (Target == nullptr || !Target->bAlive)
		{
			OutSkipReason = TEXT("目标不存在或已阵亡");
			return false;
		}
		if (TargetRule == TEXT("Self") && Context.TargetSeat != OwnerSeat)
		{
			OutSkipReason = TEXT("目标规则仅允许指向自身");
			return false;
		}
		if (TargetRule == TEXT("Other") && Context.TargetSeat == OwnerSeat)
		{
			OutSkipReason = TEXT("目标规则不允许指向自身");
			return false;
		}
		return true;
	}

	/** 校验单个来源锚点在实时对局中是否仍在位。 */
	bool IsSingleAnchorPresent(
		const FHeroKillBattle& Battle,
		int32 OwnerSeat,
		EHeroKillSkillInstanceSource Source,
		const FString& DefId,
		int32 BoundEntityCardId,
		const FString& BoundStatusId,
		uint64 BoundMainSealId,
		const FHeroKillPlayerState& Owner)
	{
		if (Source == EHeroKillSkillInstanceSource::Equipment)
		{
			return BoundEntityCardId > 0
				&& Battle.GetZones().GetAllEquipmentCards(OwnerSeat).Contains(BoundEntityCardId);
		}
		if (Source == EHeroKillSkillInstanceSource::Temporary)
		{
			return !BoundStatusId.IsEmpty()
				&& Owner.OngoingStatuses.ContainsByPredicate([&BoundStatusId](const FHeroKillOngoingStatus& Status)
				{
					return Status.StatusId == BoundStatusId && Status.StackCount > 0;
				});
		}
		if (Source == EHeroKillSkillInstanceSource::Innate)
		{
			return Owner.Hero.InnateSkillIds.Contains(DefId);
		}
		if (Source == EHeroKillSkillInstanceSource::MainSeal)
		{
			return Battle.IsMainSealGrantPresent(OwnerSeat, BoundMainSealId, DefId);
		}
		return false;
	}

	/** 校验来源锚点在实时对局中是否仍在位（兼容合并贡献者集合）。 */
	bool IsSourceAnchoredAndPresent(
		const FHeroKillBattle& Battle,
		const FHeroKillSkillInstance& Instance,
		const FHeroKillPlayerState& Owner, int32 IgnoredEquipmentId = 0)
	{
		if (!Instance.bPresent)
		{
			return false;
		}
		if (Instance.Contributors.Num() > 0)
		{
			for (const FHeroKillSkillContributor& Contributor : Instance.Contributors)
			{
				if (Contributor.bPresent && (IgnoredEquipmentId == 0 || Contributor.BoundEntityCardId != IgnoredEquipmentId)
					&& IsSingleAnchorPresent(
						Battle,
						Instance.OwnerSeat,
						Contributor.Source,
						Instance.DefId,
						Contributor.BoundEntityCardId,
						Contributor.BoundStatusId,
						Contributor.BoundMainSealId,
						Owner))
				{
					return true;
				}
			}
			return false;
		}
		return (IgnoredEquipmentId == 0 || Instance.BoundEntityCardId != IgnoredEquipmentId) && IsSingleAnchorPresent(
			Battle,
			Instance.OwnerSeat,
			Instance.Source,
			Instance.DefId,
			Instance.BoundEntityCardId,
			Instance.BoundStatusId,
			Instance.BoundMainSealId,
			Owner);
	}
}

bool FHeroKillSkillRegistry::ContainsSource(int32 OwnerSeat, EHeroKillSkillInstanceSource Source, const FString& DefId) const
{
	for (const FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.OwnerSeat == OwnerSeat && Instance.Source == Source && Instance.DefId == DefId)
		{
			return true;
		}
	}
	return false;
}

bool FHeroKillSkillRegistry::TryRegister(int32 OwnerSeat, EHeroKillSkillInstanceSource Source, const FString& DefId, FHeroKillSkillInstance& OutInstance, FString& OutError)
{
	return TryRegisterWithAnchor(OwnerSeat, Source, DefId, 0, FString(), OutInstance, OutError);
}

bool FHeroKillSkillRegistry::TryRegisterWithAnchor(
	int32 OwnerSeat,
	EHeroKillSkillInstanceSource Source,
	const FString& DefId,
	int32 BoundEntityCardId,
	const FString& BoundStatusId,
	FHeroKillSkillInstance& OutInstance,
	FString& OutError)
{
	if (OwnerSeat != 0 && OwnerSeat != 1)
	{
		OutError = TEXT("技能持有者座位不存在");
		return false;
	}
	if (DefId.IsEmpty())
	{
		OutError = TEXT("技能定义 ID 不能为空");
		return false;
	}
	if (ContainsSource(OwnerSeat, Source, DefId))
	{
		OutError = TEXT("同一来源已经注册过");
		return false;
	}
	FHeroKillSkillInstance Created;
	Created.StableInstanceId = NextInstanceId;
	Created.OwnerSeat = OwnerSeat;
	Created.Source = Source;
	Created.DefId = DefId;
	Created.SourceCategoryName = CategoryNameOf(Source);
	Created.BoundEntityCardId = BoundEntityCardId;
	Created.BoundStatusId = BoundStatusId;
	NextInstanceId += 1;
	Instances.Add(Created);
	OutInstance = Created;
	OutError.Reset();
	return true;
}

void FHeroKillSkillRegistry::UnregisterEquipment(int32 OwnerSeat, int32 EntityCardId)
{
	Instances.RemoveAll([OwnerSeat, EntityCardId](FHeroKillSkillInstance& Instance)
	{
		if (Instance.OwnerSeat != OwnerSeat)
		{
			return false;
		}
		if (Instance.Contributors.IsEmpty())
		{
			return Instance.Source == EHeroKillSkillInstanceSource::Equipment && Instance.BoundEntityCardId == EntityCardId;
		}
		const int32 Removed = Instance.Contributors.RemoveAll([EntityCardId](const FHeroKillSkillContributor& Contributor)
		{
			return Contributor.Source == EHeroKillSkillInstanceSource::Equipment && Contributor.BoundEntityCardId == EntityCardId;
		});
		return Removed > 0 && !Instance.Contributors.ContainsByPredicate([](const FHeroKillSkillContributor& Contributor)
		{
			return Contributor.bPresent;
		});
	});
}

const FHeroKillSkillInstance* FHeroKillSkillRegistry::Find(uint64 StableInstanceId) const
{
	for (const FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.StableInstanceId == StableInstanceId)
		{
			return &Instance;
		}
	}
	return nullptr;
}

bool FHeroKillSkillRegistry::TryIncrementUsage(uint64 StableInstanceId, FString& OutError)
{
	for (FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.StableInstanceId == StableInstanceId)
		{
			Instance.UsedThisTurn += 1;
			Instance.UsedThisMatch += 1;
			OutError.Reset();
			return true;
		}
	}
	OutError = TEXT("找不到要累加已用次数的技能实例");
	return false;
}

void FHeroKillSkillRegistry::ResetTurnUsage(const TMap<FString, FHeroKillSkillDefinition>& SkillsById)
{
	for (FHeroKillSkillInstance& Instance : Instances)
	{
		const FHeroKillSkillDefinition* Def = SkillsById.Find(Instance.DefId);
		// 仅当重置时点为 Turn（或无定义兜底）时清零本回合计数；Match 级重置与 UsedThisMatch 均保留至新局。
		if (Def == nullptr || Def->ResetTiming == EHeroKillSkillResetTiming::Turn)
		{
			Instance.UsedThisTurn = 0;
		}
	}
}

bool FHeroKillSkillRegistry::TryDisable(uint64 StableInstanceId, FString& OutError)
{
	for (FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.StableInstanceId == StableInstanceId)
		{
			Instance.bDisabled = true;
			OutError.Reset();
			return true;
		}
	}
	OutError = TEXT("找不到要禁用的技能实例");
	return false;
}

bool FHeroKillSkillRegistry::TryEnable(uint64 StableInstanceId, FString& OutError)
{
	for (FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.StableInstanceId == StableInstanceId)
		{
			Instance.bDisabled = false;
			OutError.Reset();
			return true;
		}
	}
	OutError = TEXT("找不到要恢复启用的技能实例");
	return false;
}

bool FHeroKillSkillRegistry::TryRegisterWithPolicy(
	int32 OwnerSeat,
	EHeroKillSkillInstanceSource Source,
	const FHeroKillSkillDefinition& Def,
	int32 BoundEntityCardId,
	const FString& BoundStatusId,
	int32 ContributorProbBonusBp,
	FHeroKillSkillInstance& OutInstance,
	uint64& OutContributorId,
	FString& OutError,
	uint64 BoundMainSealId)
{
	OutContributorId = 0ULL;
	if (OwnerSeat != 0 && OwnerSeat != 1)
	{
		OutError = TEXT("技能持有者座位不存在");
		return false;
	}
	if (Def.SkillId.IsEmpty())
	{
		OutError = TEXT("技能定义 ID 不能为空");
		return false;
	}

	auto MakeContributor = [this, Source, BoundEntityCardId, &BoundStatusId, ContributorProbBonusBp, BoundMainSealId]() -> FHeroKillSkillContributor
	{
		FHeroKillSkillContributor Contrib;
		Contrib.ContributorId = NextContributorId;
		NextContributorId += 1ULL;
		Contrib.Source = Source;
		Contrib.SourceCategoryName = CategoryNameOf(Source);
		Contrib.BoundEntityCardId = BoundEntityCardId;
		Contrib.BoundStatusId = BoundStatusId;
		Contrib.BoundMainSealId = BoundMainSealId;
		Contrib.ProbBonusBp = ContributorProbBonusBp;
		Contrib.bPresent = true;
		return Contrib;
	};

	// 查找当前持有者已存在的同定义 ID 在位实例。
	FHeroKillSkillInstance* Existing = nullptr;
	for (FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.OwnerSeat == OwnerSeat && Instance.DefId == Def.SkillId && Instance.bPresent)
		{
			Existing = &Instance;
			break;
		}
	}

	if (Def.SameNamePolicy == EHeroKillSameNameConflictPolicy::Reject)
	{
		if (Existing != nullptr)
		{
			OutError = FString::Printf(TEXT("同名技能 %s 策略为拒绝装配，已存在有效实例"), *Def.SkillId);
			return false;
		}
	}
	else if (Def.SameNamePolicy == EHeroKillSameNameConflictPolicy::Merge)
	{
		if (Existing != nullptr)
		{
			// 兼容先前通过 TryRegister 创建、尚未填充 Contributors 的实例：先补齐原始贡献者。
			if (Existing->Contributors.Num() == 0)
			{
				FHeroKillSkillContributor Initial;
				Initial.ContributorId = NextContributorId;
				NextContributorId += 1ULL;
				Initial.Source = Existing->Source;
				Initial.SourceCategoryName = Existing->SourceCategoryName;
				Initial.BoundEntityCardId = Existing->BoundEntityCardId;
				Initial.BoundStatusId = Existing->BoundStatusId;
				Initial.BoundMainSealId = Existing->BoundMainSealId;
				Initial.bPresent = Existing->bPresent;
				Existing->Contributors.Add(Initial);
			}
			// 防止完全相同的来源锚点重复追加为同一贡献者。
			const bool bDupAnchor = Existing->Contributors.ContainsByPredicate(
				[Source, BoundEntityCardId, &BoundStatusId, BoundMainSealId](const FHeroKillSkillContributor& C)
				{
					return C.bPresent && C.Source == Source
						&& C.BoundEntityCardId == BoundEntityCardId
						&& C.BoundMainSealId == BoundMainSealId
						&& C.BoundStatusId == BoundStatusId;
				});
			if (bDupAnchor)
			{
				OutError = TEXT("合并技能中已存在完全相同的在位来源贡献者");
				return false;
			}
			const FHeroKillSkillContributor Added = MakeContributor();
			Existing->Contributors.Add(Added);
			OutInstance = *Existing;
			OutContributorId = Added.ContributorId;
			OutError.Reset();
			return true;
		}
	}
	else if (Def.SameNamePolicy == EHeroKillSameNameConflictPolicy::Independent)
	{
		// 独立判定策略：允许不同锚点/来源注册多份独立实例，但拦截完全相同的来源锚点重复注册。
		for (const FHeroKillSkillInstance& Instance : Instances)
		{
			if (Instance.OwnerSeat == OwnerSeat
				&& Instance.DefId == Def.SkillId
				&& Instance.bPresent
				&& Instance.Source == Source
				&& Instance.BoundEntityCardId == BoundEntityCardId
				&& Instance.BoundMainSealId == BoundMainSealId
				&& Instance.BoundStatusId == BoundStatusId)
			{
				OutError = TEXT("独立判定技能已存在完全相同的在位来源实例");
				return false;
			}
		}
	}

	FHeroKillSkillInstance Created;
	Created.StableInstanceId = NextInstanceId;
	NextInstanceId += 1ULL;
	Created.OwnerSeat = OwnerSeat;
	Created.Source = Source;
	Created.DefId = Def.SkillId;
	Created.SourceCategoryName = CategoryNameOf(Source);
	Created.BoundEntityCardId = BoundEntityCardId;
	Created.BoundStatusId = BoundStatusId;
	Created.BoundMainSealId = BoundMainSealId;
	const FHeroKillSkillContributor Initial = MakeContributor();
	Created.Contributors.Add(Initial);
	Instances.Add(Created);
	OutInstance = Created;
	OutContributorId = Initial.ContributorId;
	OutError.Reset();
	return true;
}

bool FHeroKillSkillRegistry::TryRemoveContributor(uint64 StableInstanceId, uint64 ContributorId, FString& OutError)
{
	for (FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.StableInstanceId != StableInstanceId)
		{
			continue;
		}
		bool bFound = false;
		for (FHeroKillSkillContributor& Contributor : Instance.Contributors)
		{
			if (Contributor.ContributorId == ContributorId && Contributor.bPresent)
			{
				Contributor.bPresent = false;
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			OutError = TEXT("找不到对应的在位技能贡献者");
			return false;
		}
		bool bAnyPresent = false;
		for (const FHeroKillSkillContributor& Contributor : Instance.Contributors)
		{
			if (Contributor.bPresent)
			{
				bAnyPresent = true;
				break;
			}
		}
		Instance.bPresent = bAnyPresent;
		OutError.Reset();
		return true;
	}
	OutError = TEXT("找不到目标技能实例");
	return false;
}

bool FHeroKillSkillRegistry::IsInstanceAnchoredAndEnabled(const FHeroKillBattle& Battle, const FHeroKillSkillInstance& Instance, int32 IgnoredEquipmentId) const
{
	if (Instance.bDisabled || !Instance.bPresent)
	{
		return false;
	}
	const FHeroKillPlayerState* Owner = Battle.FindPlayer(Instance.OwnerSeat);
	if (Owner == nullptr || !Owner->bAlive)
	{
		return false;
	}
	return IsSourceAnchoredAndPresent(Battle, Instance, *Owner, IgnoredEquipmentId);
}

int32 FHeroKillSkillRegistry::GetMergedActiveProbBonusBp(const FHeroKillBattle& Battle, const FHeroKillSkillInstance& Instance) const
{
	const FHeroKillPlayerState* Owner = Battle.FindPlayer(Instance.OwnerSeat);
	if (Owner == nullptr || !Owner->bAlive || !Instance.bPresent)
	{
		return 0;
	}
	int32 TotalBonusBp = 0;
	for (const FHeroKillSkillContributor& Contributor : Instance.Contributors)
	{
		if (Contributor.bPresent
			&& IsSingleAnchorPresent(
				Battle,
				Instance.OwnerSeat,
				Contributor.Source,
				Instance.DefId,
				Contributor.BoundEntityCardId,
				Contributor.BoundStatusId,
				Contributor.BoundMainSealId,
				*Owner))
		{
			TotalBonusBp += Contributor.ProbBonusBp;
		}
	}
	return TotalBonusBp;
}

bool FHeroKillSkillRegistry::TryDetach(uint64 StableInstanceId, FString& OutError)
{
	for (FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.StableInstanceId == StableInstanceId)
		{
			Instance.bPresent = false;
			OutError.Reset();
			return true;
		}
	}
	OutError = TEXT("找不到要拆掉的技能实例");
	return false;
}

void FHeroKillSkillRegistry::KillOwner(int32 OwnerSeat)
{
	for (FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.OwnerSeat == OwnerSeat)
		{
			Instance.bOwnerAlive = false;
		}
	}
}

bool FHeroKillSkillRegistry::TestOnly_SetUsageCount(uint64 StableInstanceId, int32 InUsedThisTurn, int32 InUsedThisMatch, FString& OutError)
{
	if (InUsedThisTurn < 0 || InUsedThisMatch < 0)
	{
		OutError = TEXT("技能已用次数不能为负数");
		return false;
	}
	for (FHeroKillSkillInstance& Instance : Instances)
	{
		if (Instance.StableInstanceId == StableInstanceId)
		{
			Instance.UsedThisTurn = InUsedThisTurn;
			Instance.UsedThisMatch = InUsedThisMatch;
			OutError.Reset();
			return true;
		}
	}
	OutError = TEXT("找不到要设置已用次数的技能实例");
	return false;
}

bool FHeroKillSkillRegistry::TryRecheck(uint64 StableInstanceId, FHeroKillSkillSkip& OutSkip) const
{
	OutSkip = FHeroKillSkillSkip();
	const FHeroKillSkillInstance* Instance = Find(StableInstanceId);
	if (Instance == nullptr || !Instance->bPresent)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("来源已不在");
		return false;
	}
	if (!Instance->bOwnerAlive)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("持有者已阵亡");
		return false;
	}
	if (Instance->bDisabled)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("技能已被禁用");
		return false;
	}
	if (!Instance->bConditionMet)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("条件不再满足");
		return false;
	}
	if (!Instance->bTargetLegal)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("目标不再合法");
		return false;
	}
	if (!Instance->bCostOk || !Instance->bLimitOk)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("费用或限次不足");
		return false;
	}
	OutSkip.bSkipped = false;
	return true;
}

bool FHeroKillSkillRegistry::TryRecheck(uint64 StableInstanceId, const FHeroKillSkillRecheckContext& Context, FHeroKillSkillSkip& OutSkip) const
{
	OutSkip = FHeroKillSkillSkip();
	if (Context.Battle == nullptr)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("缺少对局上下文");
		return false;
	}
	const FHeroKillSkillInstance* Instance = Find(StableInstanceId);
	if (Instance == nullptr)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("技能实例不存在");
		return false;
	}
	const FHeroKillSkillDefinition* BaseDef = Context.Battle->FindSkillDefinition(Instance->DefId);
	if (BaseDef == nullptr)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("局内缺少技能定义");
		return false;
	}
	FHeroKillSkillDefinition ResolvedDef;
	bool bTurnLimitZeroed = false, bMatchLimitZeroed = false;
	Context.Battle->ResolveEffectiveSkillDefinition(*Instance, *BaseDef, Context.bHasTargetSeat ? Context.TargetSeat : INDEX_NONE,
		ResolvedDef, Context.TriggerTiming.IsEmpty() ? nullptr : &Context.TriggerTiming, &bTurnLimitZeroed, &bMatchLimitZeroed);
	const FHeroKillSkillDefinition* Def = &ResolvedDef;
	if (!Def->bEnabled || Instance->bDisabled)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("技能已被禁用");
		return false;
	}
	const FHeroKillPlayerState* Owner = Context.Battle->FindPlayer(Instance->OwnerSeat);
	if (Owner == nullptr || !Owner->bAlive)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("持有者已阵亡");
		return false;
	}
	if (!IsSourceAnchoredAndPresent(*Context.Battle, *Instance, *Owner))
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("来源已不在位");
		return false;
	}

	const int32 IgnoredArmor = FHeroKillStrikePlay::GetIgnoredArmor(*Context.Battle, Instance->OwnerSeat);
	if (IgnoredArmor != 0 && !IsSourceAnchoredAndPresent(*Context.Battle, *Instance, *Owner, IgnoredArmor))
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("本次进攻无视该防具来源");
		return false;
	}

	// 真实杀的上下文在初筛、出队和确认三个位置共用，避免旁路派发或已结束的杀消费费用（含辅印追加子效果）。
	auto CheckCombatEffect = [&](const FHeroKillEffectSpec& Effect) -> bool
	{
		if (Effect.HandlerId == TEXT("EFF_FOLLOWUP_STRIKE"))
		{
			const auto* Param = Effect.Params.Find(TEXT("FollowupCardId"));
			FString CardId;
			return Context.bHasTargetSeat && Param != nullptr && Param->TryGetString(CardId)
				&& FHeroKillStrikePlay::CanApplyHitEffect(*Context.Battle, Instance->OwnerSeat, Context.TargetSeat, &CardId);
		}
		if (Effect.HandlerId == TEXT("EFF_DISCARD_ON_HIT"))
		{
			return Context.bHasTargetSeat && FHeroKillStrikePlay::CanApplyHitEffect(*Context.Battle, Instance->OwnerSeat, Context.TargetSeat, nullptr)
				&& !Context.Battle->GetZones().GetAllEquipmentCards(Context.TargetSeat).IsEmpty();
		}
		if (Effect.HandlerId == TEXT("EFF_MODIFY_DAMAGE") && Def->ListenTiming == TEXT("BeforeStrikeDamage"))
		{
			return Context.bHasTargetSeat && FHeroKillStrikePlay::CanModifyPendingDamage(*Context.Battle, Instance->OwnerSeat, Context.TargetSeat);
		}
		return true;
	};
	for (const FHeroKillEffectSpec& Effect : Def->Effects)
	{
		if (!CheckCombatEffect(Effect)) { OutSkip = { true, TEXT("当前进攻不满足技能触发条件") }; return false; }
	}
	for (const FHeroKillSealAppendedRuntimeEffect& Appended : Def->AppendedSealEffects)
	{
		if (!CheckCombatEffect(Appended.Effect)) { OutSkip = { true, TEXT("当前进攻不满足技能触发条件") }; return false; }
	}

	// 逐条执行已登记条件谓词。
	for (const FString& CondId : Def->ConditionIds)
	{
		if (CondId == TEXT("COND_OWNER_ALIVE"))
		{
			if (!Owner->bAlive)
			{
				OutSkip.bSkipped = true;
				OutSkip.Reason = TEXT("持有者已阵亡");
				return false;
			}
		}
		else if (CondId == TEXT("COND_SOURCE_PRESENT"))
		{
			if (!IsSourceAnchoredAndPresent(*Context.Battle, *Instance, *Owner))
			{
				OutSkip.bSkipped = true;
				OutSkip.Reason = TEXT("来源已不在位");
				return false;
			}
		}
		else if (CondId == TEXT("COND_TARGET_LEGAL"))
		{
			FString TargetReason;
			if (!ValidateTargetRule(*Context.Battle, Instance->OwnerSeat, *Def, Context, TargetReason))
			{
				OutSkip.bSkipped = true;
				OutSkip.Reason = TargetReason;
				return false;
			}
		}
	}

	// 无论是否显式配置 COND_TARGET_LEGAL，均校验技能声明的 TargetRule（TargetRule == None 时放行）。
	{
		FString TargetReason;
		if (!ValidateTargetRule(*Context.Battle, Instance->OwnerSeat, *Def, Context, TargetReason))
		{
			OutSkip.bSkipped = true;
			OutSkip.Reason = TargetReason;
			return false;
		}
	}

	// 校验实时手牌数量与可选颜色门槛（零消耗：只读手牌区，绝不移动或扣牌；使用 int64 合计防止有符号溢出）。
	if (Def->Cost.CardCount < 0 || Def->Cost.DiscardCount < 0)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("技能费用配置非法");
		return false;
	}
	const int64 TotalNeededCards = static_cast<int64>(Def->Cost.CardCount) + static_cast<int64>(Def->Cost.DiscardCount);
	if (TotalNeededCards > 0)
	{
		const bool bAllowsEquip = FHeroKillVirtualCardConvert::AllowsEquipmentSourceZone(*Def);
		TArray<int32> AvailableCards = Context.Battle->GetZones().GetHandCards(Instance->OwnerSeat);
		// Step 21：若转化技允许从装备区选取来源底牌，重验时同步纳入持有者装备区牌。
		if (bAllowsEquip)
		{
			AvailableCards.Append(Context.Battle->GetZones().GetAllEquipmentCards(Instance->OwnerSeat));
		}
		if (static_cast<int64>(AvailableCards.Num()) < TotalNeededCards)
		{
			OutSkip.bSkipped = true;
			OutSkip.Reason = bAllowsEquip
				? TEXT("手牌或装备区牌张数不足以支付费用")
				: TEXT("手牌张数不足以支付费用");
			return false;
		}
		if (Def->Cost.bHasRequiredColor)
		{
			int64 ColorMatched = 0;
			for (const int32 CardEntityId : AvailableCards)
			{
				const FHeroKillEntityCard* Card = Context.Battle->GetZones().FindEntityCard(CardEntityId);
				if (Card != nullptr && FHeroKillCardAttributeRules::DeriveColorFromSuit(Card->Suit) == Def->Cost.RequiredColor)
				{
					++ColorMatched;
				}
			}
			if (ColorMatched < TotalNeededCards)
			{
				OutSkip.bSkipped = true;
				OutSkip.Reason = bAllowsEquip
					? TEXT("满足颜色要求的手牌或装备牌张数不足")
					: TEXT("满足颜色要求的手牌张数不足");
				return false;
			}
		}
	}

	// 严格遵守零值不限契约：仅当 LimitPerTurn > 0 / LimitPerMatch > 0 时比较已用次数；若原有限次被辅印压至 0 则视为已耗尽。
	if (bTurnLimitZeroed || (Def->LimitPerTurn > 0 && Instance->UsedThisTurn >= Def->LimitPerTurn))
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("本回合技能使用次数已耗尽");
		return false;
	}
	if (bMatchLimitZeroed || (Def->LimitPerMatch > 0 && Instance->UsedThisMatch >= Def->LimitPerMatch))
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("整局技能使用次数已耗尽");
		return false;
	}

	if (Context.bEnforceExecutableAndMandatoryCost)
	{
		if (Def->TriggerMode == EHeroKillSkillTriggerMode::MandatoryTrigger && TotalNeededCards > 0)
		{
			OutSkip = { true, TEXT("强制触发技能不支持需要玩家选牌的费用配置") };
			return false;
		}
		if (!Def->AppendedSealEffects.IsEmpty())
		{
			FString EffectError;
			if (!FHeroKillSkillEffects::ValidateExecutableEffects(*Def, EffectError))
			{
				OutSkip = { true, EffectError };
				return false;
			}
		}
	}

	OutSkip.bSkipped = false;
	return true;
}

void FHeroKillSkillQueue::Add(const FHeroKillSkillTrigger& Trigger)
{
	Ordered.Add(Trigger);
}

void FHeroKillSkillQueue::Sort(int32 ActiveSeat)
{
	Ordered.StableSort([ActiveSeat](const FHeroKillSkillTrigger& Left, const FHeroKillSkillTrigger& Right)
	{
		return TriggerLess(Left, Right, ActiveSeat);
	});
}

bool FHeroKillSkillQueue::Recheck(const FHeroKillSkillTrigger& Trigger, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const
{
	return Registry.TryRecheck(Trigger.StableInstanceId, OutSkip);
}

bool FHeroKillSkillQueue::RecheckRealtime(
	const FHeroKillSkillTrigger& Trigger,
	const FHeroKillSkillRegistry& Registry,
	const FHeroKillSkillRecheckContext& Context,
	FHeroKillSkillSkip& OutSkip) const
{
	return Registry.TryRecheck(Trigger.StableInstanceId, Context, OutSkip);
}

bool FHeroKillSkillQueue::TryPrepareExecute(int32 Index, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const
{
	if (!Ordered.IsValidIndex(Index))
	{
		OutSkip = FHeroKillSkillSkip();
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("出队下标不存在");
		return false;
	}
	return Recheck(Ordered[Index], Registry, OutSkip);
}

bool FHeroKillSkillQueue::TryPrepareConfirm(int32 Index, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const
{
	if (!Ordered.IsValidIndex(Index))
	{
		OutSkip = FHeroKillSkillSkip();
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("确认下标不存在");
		return false;
	}
	return Recheck(Ordered[Index], Registry, OutSkip);
}

bool FHeroKillSkillQueue::TryPrepareExecute(
	int32 Index,
	const FHeroKillSkillRegistry& Registry,
	const FHeroKillSkillRecheckContext& Context,
	FHeroKillSkillSkip& OutSkip) const
{
	if (!Ordered.IsValidIndex(Index))
	{
		OutSkip = FHeroKillSkillSkip();
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("出队下标不存在");
		return false;
	}
	return RecheckRealtime(Ordered[Index], Registry, Context, OutSkip);
}

bool FHeroKillSkillQueue::TryPrepareConfirm(
	int32 Index,
	const FHeroKillSkillRegistry& Registry,
	const FHeroKillSkillRecheckContext& Context,
	FHeroKillSkillSkip& OutSkip) const
{
	if (!Ordered.IsValidIndex(Index))
	{
		OutSkip = FHeroKillSkillSkip();
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("确认下标不存在");
		return false;
	}
	// 等待玩家确认返回提交前再独立重验一次。
	return RecheckRealtime(Ordered[Index], Registry, Context, OutSkip);
}
