// 版权与工程归属：HeroKill
// 职责：实现玩家体力、持续状态写入，以及指向共享牌区的只读视图。
// 依赖：HeroKillPlayerState.h。
// 生命周期边界：不拥有牌区容器，视图函数只转发查询。

#include "Players/HeroKillPlayerState.h"

bool FHeroKillPlayerState::TrySetCurrentHp(int32 NewHp, FString& OutError)
{
	if (NewHp < 0 || NewHp > MaxHp)
	{
		OutError = FString::Printf(TEXT("座位 %d 的体力 %d 超出 0 到上限 %d"), Seat, NewHp, MaxHp);
		return false;
	}
	CurrentHp = NewHp;
	// 体力降到 0 只改存活标志。胜负判定留在后续步骤，这里不遍历另一座位。
	bAlive = CurrentHp > 0;
	OutError.Reset();
	return true;
}

void FHeroKillPlayerState::ApplyResolutionHp(int32 NewHp, bool bRemainAliveAtZeroOrBelow)
{
	if (NewHp > MaxHp)
	{
		NewHp = MaxHp;
	}
	CurrentHp = NewHp;
	if (NewHp > 0)
	{
		bAlive = true;
		return;
	}
	// 负体力或 0 点只在濒死求救期间保持在场。死亡离场会再写一次并关掉存活标志。
	bAlive = bRemainAliveAtZeroOrBelow;
}

bool FHeroKillPlayerState::TryAddOngoingStatus(
	const FString& StatusId,
	int32 StackCount,
	FString& OutError,
	bool bExpiresAtTurnEnd)
{
	if (StatusId.IsEmpty() || StackCount <= 0)
	{
		OutError = TEXT("持续状态 ID 不得为空，层数必须大于 0");
		return false;
	}
	for (FHeroKillOngoingStatus& Status : OngoingStatuses)
	{
		if (Status.StatusId == StatusId)
		{
			// 已有条目的到期标志保持第一次写入的值，避免后一次调用把跨回合状态改成本回合状态。
			Status.StackCount += StackCount;
			OutError.Reset();
			return true;
		}
	}
	FHeroKillOngoingStatus Created;
	Created.StatusId = StatusId;
	Created.StackCount = StackCount;
	Created.bExpiresAtTurnEnd = bExpiresAtTurnEnd;
	OngoingStatuses.Add(MoveTemp(Created));
	OutError.Reset();
	return true;
}

const TArray<int32>& FHeroKillPlayerState::GetHandView(const FHeroKillCardZoneManager& Zones) const
{
	return Zones.GetHandCards(Seat);
}

const TArray<int32>& FHeroKillPlayerState::GetJudgmentView(const FHeroKillCardZoneManager& Zones) const
{
	return Zones.GetJudgmentCards(Seat);
}

TArray<int32> FHeroKillPlayerState::GetEquipmentView(const FHeroKillCardZoneManager& Zones) const
{
	return Zones.GetAllEquipmentCards(Seat);
}
