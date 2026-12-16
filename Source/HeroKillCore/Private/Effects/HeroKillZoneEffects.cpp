// 版权与工程归属：HeroKill
// 职责：实现摸牌、分区弃置与易主。跨区移动只走唯一移牌入口；部分提交摸牌失败走内部故障封口；
//       离开判定区的牌同步清理延时绑定。
// 依赖：HeroKillZoneEffects.h、HeroKillBattle.h。
// 生命周期边界：非法请求在移牌前返回，零变更。

#include "Effects/HeroKillZoneEffects.h"

#include "Battle/HeroKillBattle.h"

FHeroKillDrawResult FHeroKillZoneEffects::TryDrawForSeat(FHeroKillBattle& Battle, int32 Seat, int32 Count, uint64 BatchEventId)
{
	FHeroKillDrawResult Drawn;
	if (Battle.bInternalFaulted)
	{
		Drawn.ErrorReason = FString::Printf(TEXT("对局已进入内部故障状态，拒绝摸牌：%s"), *Battle.InternalFaultReason);
		return Drawn;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		Drawn.ErrorReason = TEXT("对局已终局或已暂停，拒绝摸牌");
		return Drawn;
	}
	const uint64 EffectiveBatchId = BatchEventId > 0ULL ? BatchEventId : Battle.NextMoveBatchSeq++;
	Drawn = Battle.Zones.DrawCards(Seat, Count, Battle.Rng, EffectiveBatchId);
	if (!Drawn.bSuccess && Drawn.bStateMutated)
	{
		// 回收已移牌或第一段已摸牌后失败：立即内部故障封口，禁止重试二次摸牌。
		Battle.MarkInternalFault(Drawn.ErrorReason);
		return Drawn;
	}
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
	if (Battle.bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障状态，拒绝弃牌：%s"), *Battle.InternalFaultReason);
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，拒绝弃牌");
		return false;
	}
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
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = BatchEventId > 0ULL ? BatchEventId : Battle.NextMoveBatchSeq;
	Request.ReasonTag = TEXT("Discard");
	auto& Item = Request.Items.AddDefaulted_GetRef();
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	const auto Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	if (BatchEventId == 0)
	{
		++Battle.NextMoveBatchSeq;
	}
	if (Zone == EHeroKillCardZone::Judgment)
	{
		// 判定区延时牌被拆离区时同步清理绑定。
		Battle.CleanupDelayedBinding(EntityCardId);
	}
	Battle.bRoundProgress = true;
	OutError.Reset();
	return true;
}

bool FHeroKillZoneEffects::TryTransfer(FHeroKillBattle& Battle, int32 EntityCardId, const FHeroKillCardLocation& To, FString& OutError)
{
	if (Battle.bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障状态，拒绝转移牌：%s"), *Battle.InternalFaultReason);
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，拒绝转移牌");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(EntityCardId);
	if (Card == nullptr)
	{
		OutError = TEXT("要转移的实体牌不存在");
		return false;
	}
	const bool bLeavingJudgment = (Card->Location.Zone == EHeroKillCardZone::Judgment && To.Zone != EHeroKillCardZone::Judgment);
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = Card->Location.SettlementEventId > 0ULL ? Card->Location.SettlementEventId : Battle.NextMoveBatchSeq++;
	Request.ReasonTag = TEXT("Transfer");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = To;
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	if (bLeavingJudgment)
	{
		// 判定区延时牌被转移离区时同步清理绑定。
		Battle.CleanupDelayedBinding(EntityCardId);
	}
	Battle.bRoundProgress = true;
	OutError.Reset();
	return true;
}
