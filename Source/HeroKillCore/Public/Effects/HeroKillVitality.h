// 版权与工程归属：HeroKill
// 职责：声明体力回复。回复量必须为正，结果不能超过当前体力上限。
// 依赖：对局的体力写入。不处理伤害和濒死。
// 生命周期边界：无自己的状态。调用结束时体力要么没变，要么已经截断。

#pragma once

#include "CoreMinimal.h"

class FHeroKillBattle;

/**
 * 体力回复。
 * 职责：拒绝非正数和满血纯回复，并把结果截到该英雄当前上限。
 * 依赖：FHeroKillBattle::TrySetSeatHp。
 * 生命周期边界：静态入口。
 */
class HEROKILLCORE_API FHeroKillVitality
{
public:
	/**
	 * 回复体力。
	 * 参数：
	 *   Battle - 当前对局；
	 *   Seat - 回复目标；
	 *   Amount - 回复量，必须大于 0；
	 *   OutError - 失败原因。失败时体力不变。
	 * 返回值：已写入截断后的体力返回 true。满血时拒绝，避免纯回复牌空耗。
	 */
	static bool TryRecover(FHeroKillBattle& Battle, int32 Seat, int32 Amount, FString& OutError);
};
