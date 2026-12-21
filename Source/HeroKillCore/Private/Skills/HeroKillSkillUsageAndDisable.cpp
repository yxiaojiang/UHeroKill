// 版权与工程归属：HeroKill
// 职责：实现技能注册表的限次累加、回合末重置、禁用/恢复封锁及持有者阵亡标记（自 HeroKillSkillRegistry.cpp 按生命周期拆分）。
// 依赖：HeroKillSkillRegistry.h。
// 生命周期边界：值类型成员方法；仅更新对应实例计数与状态标志，不修改对局牌区或随机流。

#include "Skills/HeroKillSkillRegistry.h"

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
