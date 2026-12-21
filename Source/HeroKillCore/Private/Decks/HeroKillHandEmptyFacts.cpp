// 版权与工程归属：HeroKill
// 职责：实现整批移牌后的空手事实收集、排除原因判定与强运摸 2。
// 依赖：HeroKillHandEmptyFacts.h、HeroKillBattle.h。
// 生命周期边界：同一批次同一座位只派发一次。

#include "Decks/HeroKillHandEmptyFacts.h"

#include "Battle/HeroKillBattle.h"

bool FHeroKillHandEmptyFacts::IsExcludedReason(const FString& ReasonTag, FString& OutExcludeReason)
{
	if (ReasonTag == TEXT("TurnDiscard") || ReasonTag == TEXT("Discard"))
	{
		OutExcludeReason = TEXT("正常弃牌阶段弃空");
		return ReasonTag == TEXT("TurnDiscard");
	}
	if (ReasonTag == TEXT("DeathLeave"))
	{
		OutExcludeReason = TEXT("死亡清区");
		return true;
	}
	if (ReasonTag == TEXT("RuiDeSwap"))
	{
		OutExcludeReason = TEXT("睿德换牌");
		return true;
	}
	if (ReasonTag == TEXT("ShuCaiGive"))
	{
		OutExcludeReason = TEXT("疏财送空");
		return true;
	}
	if (ReasonTag == TEXT("SheshenHold") || ReasonTag == TEXT("SheshenAssign") || ReasonTag == TEXT("SheshenDraw"))
	{
		OutExcludeReason = TEXT("舍身直接分配不经过发动者手牌");
		return true;
	}
	if (ReasonTag == TEXT("TuQiangDraw") || ReasonTag == TEXT("DieHunDraw") || ReasonTag == TEXT("YuRenDraw"))
	{
		OutExcludeReason = TEXT("关联技能后续摸牌不重复派发空手");
		return true;
	}
	OutExcludeReason.Reset();
	return false;
}

void FHeroKillHandEmptyFacts::Collect(
	const FHeroKillBattle& Battle,
	const FHeroKillCardMoveBatchRequest& Request,
	const TArray<int32>& HandCountsBefore,
	TArray<FHeroKillHandEmptyFact>& OutFacts)
{
	OutFacts.Reset();
	const int32 SeatCount = Battle.GetSeatCount();
	FString ExcludeReason;
	const bool bExcluded = IsExcludedReason(Request.ReasonTag, ExcludeReason);
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		const int32 Before = HandCountsBefore.IsValidIndex(Seat) ? HandCountsBefore[Seat] : 0;
		const int32 After = Battle.GetZones().GetHandCards(Seat).Num();
		if (Before > 0 && After == 0)
		{
			FHeroKillHandEmptyFact Fact;
			Fact.HolderSeat = Seat;
			Fact.BatchEventId = Request.BatchEventId;
			Fact.ReasonTag = Request.ReasonTag;
			Fact.bExcluded = bExcluded;
			Fact.ExcludeReason = ExcludeReason;
			OutFacts.Add(Fact);
		}
	}
}

bool FHeroKillHandEmptyFacts::Dispatch(FHeroKillBattle& Battle, const TArray<FHeroKillHandEmptyFact>& Facts, FString& OutError)
{
	Battle.S28B.LastHandEmptyFacts = Facts;
	TSet<int32> DrawnSeats;
	for (const FHeroKillHandEmptyFact& Fact : Facts)
	{
		if (Fact.bExcluded || DrawnSeats.Contains(Fact.HolderSeat))
		{
			continue;
		}
		bool bHasLuckyDraw = false;
		for (const FHeroKillSkillInstance& Instance : Battle.GetSkillRegistry().GetAllInstances())
		{
			if (Instance.OwnerSeat != Fact.HolderSeat)
			{
				continue;
			}
			if (!Battle.GetSkillRegistry().IsInstanceAnchoredAndEnabled(Battle, Instance))
			{
				continue;
			}
			const FHeroKillSkillDefinition* Def = Battle.FindSkillDefinition(Instance.DefId);
			if (Def == nullptr || !Def->bEnabled)
			{
				continue;
			}
			for (const FHeroKillEffectSpec& Effect : Def->Effects)
			{
				if (Effect.HandlerId == TEXT("EFF_HAND_EMPTY_DRAW"))
				{
					bHasLuckyDraw = true;
					break;
				}
			}
			if (bHasLuckyDraw)
			{
				break;
			}
		}
		if (!bHasLuckyDraw)
		{
			continue;
		}
		DrawnSeats.Add(Fact.HolderSeat);
		if (!Battle.DrawCardsForS28B(Fact.HolderSeat, 2, Fact.BatchEventId, OutError))
		{
			return false;
		}
	}
	OutError.Reset();
	return true;
}
