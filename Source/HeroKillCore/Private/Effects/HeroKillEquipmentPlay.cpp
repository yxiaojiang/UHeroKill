// 版权与工程归属：HeroKill
// 职责：实现装备同槽原子替换。修正只在移牌成功后整组替换，避免残留或叠两次。
// 依赖：HeroKillEquipmentPlay.h、HeroKillBattle.h。
// 生命周期边界：移牌失败时不改攻击范围和距离修正。

#include "Effects/HeroKillEquipmentPlay.h"

#include "Battle/HeroKillBattle.h"

bool FHeroKillEquipmentPlay::TryReplace(
	FHeroKillBattle& Battle,
	int32 Seat,
	int32 EntityCardId,
	const FHeroKillEquipBonus& Bonus,
	FString& OutError)
{
	if (Seat != 0 && Seat != 1)
	{
		OutError = TEXT("装备座位不存在");
		return false;
	}
	if (Bonus.Slot == EHeroKillEquipmentSlot::None)
	{
		OutError = TEXT("装备子槽不能为空");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(EntityCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Seat))
	{
		OutError = TEXT("新装备不在该座位手牌中");
		return false;
	}
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = Battle.NextEventId;
	Request.ReasonTag = TEXT("EquipReplace");
	const int32 OldId = Battle.Zones.GetEquipmentCardInSlot(Seat, Bonus.Slot);
	if (OldId != 0)
	{
		FHeroKillCardMoveItem Unequip;
		Unequip.EntityCardId = OldId;
		Unequip.FromLocation = FHeroKillCardLocation::MakeEquipment(Seat, Bonus.Slot);
		Unequip.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		Unequip.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Request.Items.Add(Unequip);
	}
	FHeroKillCardMoveItem Equip;
	Equip.EntityCardId = EntityCardId;
	Equip.FromLocation = Card->Location;
	Equip.ToLocation = FHeroKillCardLocation::MakeEquipment(Seat, Bonus.Slot);
	Equip.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Equip);
	const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	Battle.NextEventId += 1ULL;
	Battle.bRoundProgress = true;
	// 移牌已经成功。这里整组替换，不把旧修正加到新修正上。
	switch (Bonus.Slot)
	{
	case EHeroKillEquipmentSlot::Weapon:
		Battle.SeatAttackRange[Seat] = Bonus.AttackRange > 0 ? Bonus.AttackRange : 1;
		break;
	case EHeroKillEquipmentSlot::OffensiveHorse:
		Battle.SeatOffensiveMod[Seat] = Bonus.OffensiveDelta;
		break;
	case EHeroKillEquipmentSlot::DefensiveHorse:
		Battle.SeatDefensiveMod[Seat] = Bonus.DefensiveDelta;
		break;
	case EHeroKillEquipmentSlot::Armor:
		break;
	default:
		break;
	}
	OutError.Reset();
	return true;
}

FHeroKillDistanceInput FHeroKillEquipmentPlay::GetDistance(const FHeroKillBattle& Battle, int32 ActorSeat, int32 TargetSeat)
{
	FHeroKillDistanceInput Distance;
	const bool bActorOk = ActorSeat == 0 || ActorSeat == 1;
	const bool bTargetOk = TargetSeat == 0 || TargetSeat == 1;
	Distance.BaseDistance = 1;
	Distance.AttackRange = bActorOk ? Battle.SeatAttackRange[ActorSeat] : 1;
	Distance.OffensiveModifier = bActorOk ? Battle.SeatOffensiveMod[ActorSeat] : 0;
	Distance.DefensiveModifier = bTargetOk ? Battle.SeatDefensiveMod[TargetSeat] : 0;
	return Distance;
}
