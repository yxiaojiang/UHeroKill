// 版权与工程归属：HeroKill
// 职责：实现摸牌、分区弃置和易主。跨区移动只走现成入口。
// 依赖：HeroKillZoneEffects.h、HeroKillBattle.h。
// 生命周期边界：非法请求在移牌前返回。

#include "Effects/HeroKillZoneEffects.h"

#include "Battle/HeroKillBattle.h"

FHeroKillDrawResult FHeroKillZoneEffects::TryDrawForSeat(FHeroKillBattle& Battle, int32 Seat, int32 Count, uint64 BatchEventId)
{
	const FHeroKillDrawResult Drawn = Battle.Zones.DrawCards(Seat, Count, Battle.Rng, BatchEventId);
	if (Drawn.bSuccess && Drawn.DrawnEntityIds.Num() > 0)
	{
		// 实得 0 张没有移牌，不算本轮进展。
		Battle.bRoundProgress = true;
	}
	return Drawn;
}

bool FHeroKillZoneEffects::TryDiscardOne(
	FHeroKillBattle& Battle,
	int32 Seat,
	EHeroKillCardZone Zone,
	int32 EntityCardId,
	uint64 BatchEventId,
	FString& OutError)
{
	if (Zone != EHeroKillCardZone::Hand && Zone != EHeroKillCardZone::Equipment && Zone != EHeroKillCardZone::Judgment)
	{
		OutError = TEXT("只能弃置手牌、装备或判定区的牌");
		return false;
	}
	const bool bEmpty = Zone == EHeroKillCardZone::Hand
		? Battle.Zones.GetHandCards(Seat).Num() == 0
		: Zone == EHeroKillCardZone::Judgment
			? Battle.Zones.GetJudgmentCards(Seat).Num() == 0
			: Battle.Zones.GetAllEquipmentCards(Seat).Num() == 0;
	if (bEmpty)
	{
		OutError = TEXT("目标区域是空的，不能弃牌");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(EntityCardId);
	if (Card == nullptr || Card->Location.Zone != Zone || Card->Location.OwnerSeat != Seat)
	{
		OutError = TEXT("这张牌不在指定区域");
		return false;
	}
	const FHeroKillDiscardResult Discarded = Battle.Zones.DiscardCards(Seat, { EntityCardId }, BatchEventId);
	if (!Discarded.bSuccess)
	{
		OutError = Discarded.ErrorReason;
		return false;
	}
	Battle.bRoundProgress = true;
	OutError.Reset();
	return true;
}

bool FHeroKillZoneEffects::TryTransfer(FHeroKillBattle& Battle, int32 EntityCardId, const FHeroKillCardLocation& To, FString& OutError)
{
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(EntityCardId);
	if (Card == nullptr)
	{
		OutError = TEXT("要转移的实体牌不存在");
		return false;
	}
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = Card->Location.SettlementEventId > 0ULL ? Card->Location.SettlementEventId : 1ULL;
	Request.ReasonTag = TEXT("Transfer");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = To;
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	Battle.bRoundProgress = true;
	OutError.Reset();
	return true;
}
