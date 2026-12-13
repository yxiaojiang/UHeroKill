// 版权与工程归属：HeroKill
// 职责：实现延时牌的放入、后入先判和一次结算。
// 依赖：HeroKillDelayedPlay.h、HeroKillBattle.h、判定翻牌和摸牌入口。
// 生命周期边界：NoJudgmentCard 也要把延时牌弃掉，但不执行依赖翻牌的效果。

#include "Effects/HeroKillDelayedPlay.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillZoneEffects.h"

bool FHeroKillDelayedPlay::TryPlace(FHeroKillBattle& Battle, const FHeroKillDelayedBinding& Binding, int32 TargetSeat, FString& OutError)
{
	if (TargetSeat != 0 && TargetSeat != 1)
	{
		OutError = TEXT("延时牌目标座位不存在");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(Binding.EntityCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("延时牌不在当前行动方手牌中");
		return false;
	}
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = Battle.NextEventId;
	Request.ReasonTag = TEXT("DelayPlace");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = Binding.EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeJudgment(TargetSeat);
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	Battle.NextEventId += 1ULL;
	FHeroKillDelayedBinding Stored = Binding;
	Battle.DelayedBindings.Add(Stored);
	Battle.bRoundProgress = true;
	OutError.Reset();
	return true;
}

bool FHeroKillDelayedPlay::BeginJudgmentPhase(FHeroKillBattle& Battle, FString& OutError)
{
	// 新的判定阶段才允许这些牌再结算。同一次阶段里的重复调用不能清标记。
	Battle.SettledDelayedIds.Reset();
	return TryResolveJudgmentPhase(Battle, OutError);
}

bool FHeroKillDelayedPlay::TryResolveJudgmentPhase(FHeroKillBattle& Battle, FString& OutError)
{
	const TArray<int32>& Zone = Battle.Zones.GetJudgmentCards(Battle.ActiveSeat);
	TArray<int32> LastInFirst;
	for (int32 Index = Zone.Num() - 1; Index >= 0; --Index)
	{
		LastInFirst.Add(Zone[Index]);
	}
	for (const int32 CardId : LastInFirst)
	{
		if (Battle.SettledDelayedIds.Contains(CardId))
		{
			continue;
		}
		const FHeroKillDelayedBinding* Binding = Battle.DelayedBindings.FindByPredicate([CardId](const FHeroKillDelayedBinding& Item)
		{
			return Item.EntityCardId == CardId;
		});
		if (Binding == nullptr)
		{
			OutError = TEXT("判定区里的牌没有延时结算约定");
			return false;
		}
		FHeroKillJudgmentResult Flip;
		if (!FHeroKillJudgment::TryFlip(Battle, Binding->Predicate, Flip, OutError))
		{
			return false;
		}
		const FHeroKillEntityCard* Delayed = Battle.Zones.FindEntityCard(CardId);
		if (Delayed == nullptr || Delayed->Location != FHeroKillCardLocation::MakeJudgment(Battle.ActiveSeat))
		{
			OutError = TEXT("延时牌已不在判定区，不能收尾");
			return false;
		}
		FHeroKillCardMoveBatchRequest Request;
		Request.BatchEventId = Battle.NextEventId;
		Request.ReasonTag = TEXT("DelayFinish");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = Delayed->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Request.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		Battle.NextEventId += 1ULL;
		Battle.SettledDelayedIds.Add(CardId);
		if (Flip.Status == EHeroKillJudgmentStatus::NoJudgmentCard)
		{
			// 没有翻牌结果可用。跳过乐思或摸牌，不能把无牌记成判定失败。
			continue;
		}
		if (Flip.Status == EHeroKillJudgmentStatus::Success && Binding->DrawOnSuccess > 0)
		{
			const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, Battle.ActiveSeat, Binding->DrawOnSuccess, Battle.NextEventId);
			if (!Drawn.bSuccess)
			{
				OutError = Drawn.ErrorReason;
				return false;
			}
		}
		if (Flip.Status == EHeroKillJudgmentStatus::Fail && Binding->bSkipPlayOnFail)
		{
			Battle.bSkipPlayThisTurn = true;
		}
	}
	OutError.Reset();
	return true;
}
