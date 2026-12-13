// 版权与工程归属：HeroKill
// 职责：实现体力回复的正数校验和上限截断。
// 依赖：HeroKillVitality.h、HeroKillBattle.h。
// 生命周期边界：失败不改体力。

#include "Effects/HeroKillVitality.h"

#include "Battle/HeroKillBattle.h"

bool FHeroKillVitality::TryRecover(FHeroKillBattle& Battle, int32 Seat, int32 Amount, FString& OutError)
{
	if (Amount <= 0)
	{
		OutError = TEXT("回复量必须为正数");
		return false;
	}
	const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
	if (Player == nullptr)
	{
		OutError = TEXT("座位不存在");
		return false;
	}
	if (Player->CurrentHp >= Player->MaxHp)
	{
		// 满血不能再吃纯回复。调用方也可以用这次失败表示卡牌条件拦截。
		OutError = TEXT("体力已满，不能使用回复");
		return false;
	}
	const int32 NextHp = FMath::Min(Player->MaxHp, Player->CurrentHp + Amount);
	return Battle.TrySetSeatHp(Seat, NextHp, OutError);
}
