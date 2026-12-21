// 版权与工程归属：HeroKill
// 职责：实现技能注册、同名冲突策略、来源贡献者维护、装备注销与实时锚点在位判断（限次/封锁与重验/排序已按生命周期拆分）。
// 依赖：HeroKillSkillRegistry.h、HeroKillSkillRegistryInternal.h 与 HeroKillBattle.h（只读访问）。
// 生命周期边界：值类型注册表方法；非法座位或重复锚点拒绝时保持容器零变更。

#include "Skills/HeroKillSkillRegistry.h"
#include "Skills/HeroKillSkillRegistryInternal.h"

#include "Battle/HeroKillBattle.h"

bool HeroKillSkillRegistryInternal::IsSingleAnchorPresent(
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

bool HeroKillSkillRegistryInternal::IsSourceAnchoredAndPresent(
	const FHeroKillBattle& Battle,
	const FHeroKillSkillInstance& Instance,
	const FHeroKillPlayerState& Owner,
	int32 IgnoredEquipmentId)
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
	if (OwnerSeat < 0 || OwnerSeat >= MaxSupportedSeats)
	{
		OutError = FString::Printf(TEXT("技能持有者座位 %d 越界（有效范围 0..%d）"), OwnerSeat, MaxSupportedSeats - 1);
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
	Created.SourceCategoryName = HeroKillSkillRegistryInternal::CategoryNameOf(Source);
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
	if (OwnerSeat < 0 || OwnerSeat >= MaxSupportedSeats)
	{
		OutError = FString::Printf(TEXT("技能持有者座位 %d 越界（有效范围 0..%d）"), OwnerSeat, MaxSupportedSeats - 1);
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
		Contrib.SourceCategoryName = HeroKillSkillRegistryInternal::CategoryNameOf(Source);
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
	Created.SourceCategoryName = HeroKillSkillRegistryInternal::CategoryNameOf(Source);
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
	return HeroKillSkillRegistryInternal::IsSourceAnchoredAndPresent(Battle, Instance, *Owner, IgnoredEquipmentId);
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
			&& HeroKillSkillRegistryInternal::IsSingleAnchorPresent(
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
