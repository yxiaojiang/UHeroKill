// 版权与工程归属：HeroKill
// 职责：定义目标合法性与双座位距离的纯计算接口。
// 依赖：仅 UE Core。不读 JSON，不移动牌。
// 生命周期边界：无状态函数。调用方传入本回合已用次数和距离修正。

#pragma once

#include "CoreMinimal.h"

/**
 * 一次目标校验的输入。
 * 职责：描述数量、存活、自身和每回合次数约束。
 * 依赖：无。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillTargetCheckInput
{
	/** 出牌座位。 */
	int32 ActorSeat = 0;

	/** 选中的目标座位。 */
	TArray<int32> TargetSeats;

	/** 每个目标是否存活。下标与 TargetSeats 对齐。 */
	TArray<bool> TargetAlive;

	/** 目标数量下限。 */
	int32 MinTargets = 1;

	/** 目标数量上限。 */
	int32 MaxTargets = 1;

	/** 为 false 时不能把自己当作目标。 */
	bool bAllowSelf = false;

	/** 本回合这个牌种已经成功使用的次数。 */
	int32 UsesThisTurn = 0;

	/** 每回合上限。0 表示不限次，与卡牌定义的约定一致。 */
	int32 LimitPerTurn = 0;
};

/**
 * 目标校验结果。
 * 职责：给出是否通过和中文原因。
 * 依赖：无。
 * 生命周期边界：返回值。
 */
struct HEROKILLCORE_API FHeroKillTargetCheckResult
{
	/** 通过时为 true。 */
	bool bOk = false;

	/** 失败原因。通过时为空。 */
	FString Error;
};

/**
 * 双座位距离输入。
 * 职责：基础距离、攻击范围，以及进攻/防御修正。
 * 依赖：无。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillDistanceInput
{
	/** 双座位基础距离。默认 1。 */
	int32 BaseDistance = 1;

	/** 攻击范围。默认 1，武器可以把它加大。 */
	int32 AttackRange = 1;

	/** 进攻修正。-1 马传 -1，表示把距离拉近。 */
	int32 OffensiveModifier = 0;

	/** 防御修正。+1 马传 +1，表示把距离推远。 */
	int32 DefensiveModifier = 0;
};

/**
 * 目标与距离规则。
 * 职责：只做判断，不改对局。
 * 依赖：上面的输入结构。
 * 生命周期边界：无状态。
 */
class HEROKILLCORE_API FHeroKillCombatRules
{
public:
	/**
	 * 校验目标数量、存活、自身和每回合次数。
	 * 参数：Input - 上述约束。
	 * 返回值：不通过时 bOk 为 false，并写明原因。
	 */
	static FHeroKillTargetCheckResult CheckTargets(const FHeroKillTargetCheckInput& Input);

	/**
	 * 计算座位距离。基础距离叠加进攻和防御修正，结果不低于 1。
	 * 参数：Input - 距离输入。
	 * 返回值：至少为 1 的距离。
	 */
	static int32 ComputeDistance(const FHeroKillDistanceInput& Input);

	/**
	 * 攻击范围是否够得到计算出的距离。
	 * 参数：Input - 同时含攻击范围和距离修正。
	 * 返回值：攻击范围大于等于距离时返回 true。
	 */
	static bool IsWithinAttackRange(const FHeroKillDistanceInput& Input);
};
