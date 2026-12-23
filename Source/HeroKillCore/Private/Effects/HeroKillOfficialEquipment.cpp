// 版权与工程归属：HeroKill
// 职责：实现龙鳞刀、博浪锤与霸王弓三件正式触发武器的前置条件判定与受控移牌/状态执行。
// 依赖：HeroKillOfficialEquipment.h、HeroKillBattle.h。
// 生命周期边界：所有移牌统一走 FHeroKillBattle::MoveCardsWithEquipment，保证装备技能注销与空手事实同步触发。

#include "Effects/HeroKillOfficialEquipment.h"

#include "Battle/HeroKillBattle.h"

bool FHeroKillOfficialEquipment::HasAnyCardInThreeZones(const FHeroKillBattle& Battle, int32 TargetSeat)
{
	return Battle.GetZones().GetHandCards(TargetSeat).Num()
		+ Battle.GetZones().GetAllEquipmentCards(TargetSeat).Num()
		+ Battle.GetZones().GetJudgmentCards(TargetSeat).Num() > 0;
}

bool FHeroKillOfficialEquipment::HasAnyEntityMount(const FHeroKillBattle& Battle, int32 TargetSeat)
{
	return Battle.GetZones().GetEquipmentCardInSlot(TargetSeat, EHeroKillEquipmentSlot::OffensiveHorse) != FHeroKillEntityCard::InvalidEntityCardId
		|| Battle.GetZones().GetEquipmentCardInSlot(TargetSeat, EHeroKillEquipmentSlot::DefensiveHorse) != FHeroKillEntityCard::InvalidEntityCardId;
}

bool FHeroKillOfficialEquipment::CanTriggerBolangHammer(const FHeroKillBattle& Battle, int32 OwnerSeat, int32 TargetSeat)
{
	return Battle.Strike.bActive
		&& Battle.Strike.bWasDefended
		&& Battle.Strike.AttackerSeat == OwnerSeat
		&& Battle.Strike.DefenderSeat == TargetSeat;
}

bool FHeroKillOfficialEquipment::ExecuteDragonBlade(
	FHeroKillBattle& Battle,
	int32 TargetSeat,
	uint64 CurrentEventId,
	const FHeroKillEffectSpec& Effect,
	FString& OutError)
{
	if (!Battle.Strike.bActive || !Battle.Strike.bAwaitingDamage)
	{
		OutError = TEXT("龙鳞刀仅能在进攻杀命中即将算伤前发动");
		return false;
	}
	if (!HasAnyCardInThreeZones(Battle, TargetSeat))
	{
		OutError = TEXT("目标手牌、装备与判定三区全空，禁止发动龙鳞刀");
		return false;
	}

	int32 MaxDiscardCount = 2;
	if (const FHeroKillEffectParamValue* Param = Effect.Params.Find(TEXT("MaxDiscardCount")))
	{
		Param->TryGetInt(MaxDiscardCount);
	}
	MaxDiscardCount = FMath::Max(1, MaxDiscardCount);

	// 防止本次伤害（最终实际伤害视为 0，不进入 FHeroKillDamagePlay::Apply）。
	Battle.Strike.bDamagePrevented = true;

	// 按固定确定性顺序依次弃置目标三区至多 MaxDiscardCount 张牌（每次单独移牌以正确联动装备注销与空手事件）。
	for (int32 Step = 0; Step < MaxDiscardCount; ++Step)
	{
		int32 ChosenId = FHeroKillEntityCard::InvalidEntityCardId;
		const TArray<int32>& Hand = Battle.Zones.GetHandCards(TargetSeat);
		const TArray<int32> Equips = Battle.Zones.GetAllEquipmentCards(TargetSeat);
		const TArray<int32>& Judges = Battle.Zones.GetJudgmentCards(TargetSeat);
		if (Hand.Num() > 0)
		{
			ChosenId = Hand[0];
		}
		else if (Equips.Num() > 0)
		{
			ChosenId = Equips[0];
		}
		else if (Judges.Num() > 0)
		{
			ChosenId = Judges[0];
		}
		if (ChosenId == FHeroKillEntityCard::InvalidEntityCardId)
		{
			break;
		}

		const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(ChosenId);
		if (Card == nullptr)
		{
			break;
		}
		const bool bWasJudgment = (Card->Location.Zone == EHeroKillCardZone::Judgment);
		FHeroKillCardMoveBatchRequest Req;
		Req.BatchEventId = CurrentEventId;
		Req.ReasonTag = TEXT("DragonBladeDiscard");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = ChosenId;
		Item.FromLocation = Card->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Req.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Req);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		if (bWasJudgment)
		{
			Battle.CleanupDelayedBinding(ChosenId);
		}
		Battle.bRoundProgress = true;
	}

	OutError.Reset();
	return true;
}

bool FHeroKillOfficialEquipment::ExecuteBolangHammer(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.Strike.bActive || !Battle.Strike.bWasDefended)
	{
		OutError = TEXT("博浪锤仅能在攻击杀被闪避后发动");
		return false;
	}
	// 撤销被闪避标志并切回待算伤状态，保留已叠加的增伤修正。
	Battle.Strike.bWasDefended = false;
	Battle.Strike.bAwaitingDamage = true;
	Battle.bRoundProgress = true;
	OutError.Reset();
	return true;
}

bool FHeroKillOfficialEquipment::ExecuteOverlordBow(
	FHeroKillBattle& Battle,
	int32 TargetSeat,
	uint64 CurrentEventId,
	const FString& ChosenBranch,
	FString& OutError)
{
	const int32 OffId = Battle.Zones.GetEquipmentCardInSlot(TargetSeat, EHeroKillEquipmentSlot::OffensiveHorse);
	const int32 DefId = Battle.Zones.GetEquipmentCardInSlot(TargetSeat, EHeroKillEquipmentSlot::DefensiveHorse);

	int32 ChosenMountId = FHeroKillEntityCard::InvalidEntityCardId;
	if (ChosenBranch.Equals(TEXT("DefensiveHorse"), ESearchCase::IgnoreCase) && DefId != FHeroKillEntityCard::InvalidEntityCardId)
	{
		ChosenMountId = DefId;
	}
	else if (ChosenBranch.Equals(TEXT("OffensiveHorse"), ESearchCase::IgnoreCase) && OffId != FHeroKillEntityCard::InvalidEntityCardId)
	{
		ChosenMountId = OffId;
	}
	else if (OffId != FHeroKillEntityCard::InvalidEntityCardId)
	{
		ChosenMountId = OffId;
	}
	else if (DefId != FHeroKillEntityCard::InvalidEntityCardId)
	{
		ChosenMountId = DefId;
	}

	if (ChosenMountId == FHeroKillEntityCard::InvalidEntityCardId)
	{
		OutError.Reset();
		return true;
	}

	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(ChosenMountId);
	if (Card == nullptr)
	{
		OutError.Reset();
		return true;
	}
	FHeroKillCardMoveBatchRequest Req;
	Req.BatchEventId = CurrentEventId;
	Req.ReasonTag = TEXT("OverlordBowDiscardMount");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = ChosenMountId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Req.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Req);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	Battle.bRoundProgress = true;
	OutError.Reset();
	return true;
}
