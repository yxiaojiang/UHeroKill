// 版权与工程归属：HeroKill
// 职责：实现目标合法性与距离下限。失败只返回原因，不改任何对局状态。
// 依赖：HeroKillCombatRules.h。
// 生命周期边界：无状态静态函数。

#include "Rules/HeroKillCombatRules.h"

FHeroKillTargetCheckResult FHeroKillCombatRules::CheckTargets(const FHeroKillTargetCheckInput& Input)
{
	FHeroKillTargetCheckResult Result;
	if (Input.LimitPerTurn > 0 && Input.UsesThisTurn >= Input.LimitPerTurn)
	{
		Result.Error = TEXT("本回合该牌种的使用次数已用完");
		return Result;
	}
	if (Input.TargetSeats.Num() < Input.MinTargets || Input.TargetSeats.Num() > Input.MaxTargets)
	{
		Result.Error = FString::Printf(
			TEXT("目标数量 %d 不在 %d 到 %d 之间"),
			Input.TargetSeats.Num(),
			Input.MinTargets,
			Input.MaxTargets);
		return Result;
	}
	if (Input.TargetAlive.Num() != Input.TargetSeats.Num())
	{
		Result.Error = TEXT("目标存活标记数量与目标座位数量不一致");
		return Result;
	}
	for (int32 Index = 0; Index < Input.TargetSeats.Num(); ++Index)
	{
		if (!Input.bAllowSelf && Input.TargetSeats[Index] == Input.ActorSeat)
		{
			Result.Error = TEXT("这张牌不能指定自己");
			return Result;
		}
		if (!Input.TargetAlive[Index])
		{
			Result.Error = TEXT("目标已经死亡");
			return Result;
		}
	}
	Result.bOk = true;
	return Result;
}

int32 FHeroKillCombatRules::ComputeDistance(const FHeroKillDistanceInput& Input)
{
	// 进攻修正为负、防御修正为正。两者相加后仍不能小于 1，避免 -1 马把距离打成 0。
	return FMath::Max(1, Input.BaseDistance + Input.OffensiveModifier + Input.DefensiveModifier);
}

bool FHeroKillCombatRules::IsWithinAttackRange(const FHeroKillDistanceInput& Input)
{
	return Input.AttackRange >= ComputeDistance(Input);
}
