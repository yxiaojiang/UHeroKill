// 版权与工程归属：HeroKill
// 职责：实现技能注册、稳定排序和出队前重验。
// 依赖：HeroKillSkillRegistry.h。失败路径不修改随机流，因为这里根本不接收随机流。
// 生命周期边界：重复登记不分配新实例号。

#include "Skills/HeroKillSkillRegistry.h"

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
	NextInstanceId += 1;
	Instances.Add(Created);
	OutInstance = Created;
	OutError.Reset();
	return true;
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
	// 确认提交前再查一次。前序触发已经改过的状态在这里同样生效。
	return Recheck(Ordered[Index], Registry, OutSkip);
}
