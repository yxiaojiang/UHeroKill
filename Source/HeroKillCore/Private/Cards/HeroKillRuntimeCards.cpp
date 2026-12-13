// 版权与工程归属：HeroKill
// 职责：实现位置描述符校验与虚拟牌 0..N 底牌严格属性派生逻辑。
// 依赖：HeroKillRuntimeCards.h。
// 生命周期边界：纯无状态规则函数与值语义方法，零 UObject 与堆外副作用。

#include "Cards/HeroKillRuntimeCards.h"

FHeroKillCardLocation FHeroKillCardLocation::MakeDrawPile()
{
	FHeroKillCardLocation Loc;
	Loc.Zone = EHeroKillCardZone::DrawPile;
	return Loc;
}

FHeroKillCardLocation FHeroKillCardLocation::MakeHand(int32 InSeat)
{
	FHeroKillCardLocation Loc;
	Loc.Zone = EHeroKillCardZone::Hand;
	Loc.OwnerSeat = InSeat;
	return Loc;
}

FHeroKillCardLocation FHeroKillCardLocation::MakeSettlement(uint64 InEventId)
{
	FHeroKillCardLocation Loc;
	Loc.Zone = EHeroKillCardZone::Settlement;
	Loc.SettlementEventId = InEventId;
	return Loc;
}

FHeroKillCardLocation FHeroKillCardLocation::MakeEquipment(int32 InSeat, EHeroKillEquipmentSlot InSlot)
{
	FHeroKillCardLocation Loc;
	Loc.Zone = EHeroKillCardZone::Equipment;
	Loc.OwnerSeat = InSeat;
	Loc.EquipmentSlot = InSlot;
	return Loc;
}

FHeroKillCardLocation FHeroKillCardLocation::MakeJudgment(int32 InSeat)
{
	FHeroKillCardLocation Loc;
	Loc.Zone = EHeroKillCardZone::Judgment;
	Loc.OwnerSeat = InSeat;
	return Loc;
}

FHeroKillCardLocation FHeroKillCardLocation::MakeDiscardPile()
{
	FHeroKillCardLocation Loc;
	Loc.Zone = EHeroKillCardZone::DiscardPile;
	return Loc;
}

FHeroKillCardLocation FHeroKillCardLocation::MakeRemoved()
{
	FHeroKillCardLocation Loc;
	Loc.Zone = EHeroKillCardZone::Removed;
	return Loc;
}

bool FHeroKillCardLocation::Validate(int32 SeatCount, FString& OutError) const
{
	if (SeatCount <= 0)
	{
		OutError = TEXT("座位数必须大于 0");
		return false;
	}

	switch (Zone)
	{
	case EHeroKillCardZone::DrawPile:
	case EHeroKillCardZone::DiscardPile:
	case EHeroKillCardZone::Removed:
		if (OwnerSeat != InvalidSeat)
		{
			OutError = TEXT("公共牌区（摸牌堆/弃牌堆/移出区）不得指定持有者座位");
			return false;
		}
		if (EquipmentSlot != EHeroKillEquipmentSlot::None)
		{
			OutError = TEXT("非装备区域不得指定装备子槽位");
			return false;
		}
		if (SettlementEventId != InvalidEventId)
		{
			OutError = TEXT("非结算区域不得绑定结算事件 ID");
			return false;
		}
		return true;

	case EHeroKillCardZone::Settlement:
		if (OwnerSeat != InvalidSeat)
		{
			OutError = TEXT("结算区为公共结算池，不得指定持有者座位");
			return false;
		}
		if (EquipmentSlot != EHeroKillEquipmentSlot::None)
		{
			OutError = TEXT("结算区不得指定装备子槽位");
			return false;
		}
		if (SettlementEventId == InvalidEventId)
		{
			OutError = TEXT("结算区必须绑定有效的结算事件 ID（> 0）");
			return false;
		}
		return true;

	case EHeroKillCardZone::Hand:
	case EHeroKillCardZone::Judgment:
		if (OwnerSeat < 0 || OwnerSeat >= SeatCount)
		{
			OutError = FString::Printf(TEXT("私有区域持有者座位 %d 越界（合法范围 0..%d）"), OwnerSeat, SeatCount - 1);
			return false;
		}
		if (EquipmentSlot != EHeroKillEquipmentSlot::None)
		{
			OutError = TEXT("手牌区与判定区不得指定装备子槽位");
			return false;
		}
		if (SettlementEventId != InvalidEventId)
		{
			OutError = TEXT("非结算区域不得绑定结算事件 ID");
			return false;
		}
		return true;

	case EHeroKillCardZone::Equipment:
		if (OwnerSeat < 0 || OwnerSeat >= SeatCount)
		{
			OutError = FString::Printf(TEXT("装备区持有者座位 %d 越界（合法范围 0..%d）"), OwnerSeat, SeatCount - 1);
			return false;
		}
		if (EquipmentSlot != EHeroKillEquipmentSlot::Weapon &&
			EquipmentSlot != EHeroKillEquipmentSlot::Armor &&
			EquipmentSlot != EHeroKillEquipmentSlot::OffensiveHorse &&
			EquipmentSlot != EHeroKillEquipmentSlot::DefensiveHorse)
		{
			OutError = TEXT("装备区必须指定合法的具体子槽位（武器/防具/进攻坐骑/防御坐骑）");
			return false;
		}
		if (SettlementEventId != InvalidEventId)
		{
			OutError = TEXT("装备区不得绑定结算事件 ID");
			return false;
		}
		return true;

	default:
		OutError = TEXT("未知的牌区枚举值");
		return false;
	}
}

bool FHeroKillCardLocation::operator==(const FHeroKillCardLocation& Other) const
{
	return Zone == Other.Zone &&
		OwnerSeat == Other.OwnerSeat &&
		EquipmentSlot == Other.EquipmentSlot &&
		SettlementEventId == Other.SettlementEventId;
}

bool FHeroKillVirtualCard::TryCreate(
	const FString& InTreatedAsCardId,
	const FString& InSourceSkillId,
	uint64 InBoundEventId,
	const TArray<int32>& InBackingEntityCardIds,
	const TMap<int32, FHeroKillEntityCard>& EntityCardRegistry,
	FHeroKillVirtualCard& OutVirtualCard,
	FString& OutError)
{
	OutVirtualCard = FHeroKillVirtualCard();

	if (InTreatedAsCardId.IsEmpty())
	{
		OutError = TEXT("虚拟牌视为的卡牌定义 ID 不得为空");
		return false;
	}
	if (InSourceSkillId.IsEmpty())
	{
		OutError = TEXT("虚拟牌来源技能 ID 不得为空");
		return false;
	}
	if (InBoundEventId == 0ULL)
	{
		OutError = TEXT("虚拟牌必须绑定有效的结算事件 ID（> 0）");
		return false;
	}

	// 校验所有实体底牌 ID 存在且互不重复，同时收集底牌指针用于属性派生
	TSet<int32> SeenIds;
	SeenIds.Reserve(InBackingEntityCardIds.Num());
	TArray<const FHeroKillEntityCard*> BackingCards;
	BackingCards.Reserve(InBackingEntityCardIds.Num());

	for (const int32 BackingId : InBackingEntityCardIds)
	{
		bool bDuplicate = false;
		SeenIds.Add(BackingId, &bDuplicate);
		if (bDuplicate)
		{
			OutError = FString::Printf(TEXT("虚拟牌底牌列表中包含重复的实体牌 ID %d"), BackingId);
			return false;
		}
		const FHeroKillEntityCard* FoundCard = EntityCardRegistry.Find(BackingId);
		if (FoundCard == nullptr)
		{
			OutError = FString::Printf(TEXT("虚拟牌引用的实体底牌 ID %d 不存在"), BackingId);
			return false;
		}
		BackingCards.Add(FoundCard);
	}

	OutVirtualCard.TreatedAsCardId = InTreatedAsCardId;
	OutVirtualCard.SourceSkillId = InSourceSkillId;
	OutVirtualCard.BoundEventId = InBoundEventId;
	OutVirtualCard.BackingEntityCardIds = InBackingEntityCardIds;

	// 按 0 / 1 / 2+ 底牌派生表确定性计算花色、颜色与点数
	if (BackingCards.Num() == 0)
	{
		// 0 底牌：无花色、无色、无点数，不产生任何实体移牌
		OutVirtualCard.DerivedSuit = EHeroKillCardSuit::None;
		OutVirtualCard.DerivedColor = EHeroKillCardColor::None;
		OutVirtualCard.DerivedRank = FHeroKillCardRank::NoRank();
	}
	else if (BackingCards.Num() == 1)
	{
		// 1 底牌：完全继承该底牌的花色、颜色与点数
		OutVirtualCard.DerivedSuit = BackingCards[0]->Suit;
		OutVirtualCard.DerivedColor = BackingCards[0]->GetColor();
		OutVirtualCard.DerivedRank = BackingCards[0]->Rank;
	}
	else
	{
		// 2+ 底牌：全同花色才继承花色否则无花色；全同颜色才继承红/黑否则无色；一律无点数
		const EHeroKillCardSuit FirstSuit = BackingCards[0]->Suit;
		const EHeroKillCardColor FirstColor = BackingCards[0]->GetColor();
		bool bAllSameSuit = FHeroKillCardAttributeRules::IsConcreteSuit(FirstSuit);
		bool bAllSameColor = FHeroKillCardAttributeRules::IsConcreteColor(FirstColor);

		for (int32 i = 1; i < BackingCards.Num(); ++i)
		{
			if (BackingCards[i]->Suit != FirstSuit)
			{
				bAllSameSuit = false;
			}
			if (BackingCards[i]->GetColor() != FirstColor)
			{
				bAllSameColor = false;
			}
		}

		OutVirtualCard.DerivedSuit = bAllSameSuit ? FirstSuit : EHeroKillCardSuit::None;
		OutVirtualCard.DerivedColor = bAllSameColor ? FirstColor : EHeroKillCardColor::None;
		OutVirtualCard.DerivedRank = FHeroKillCardRank::NoRank();
	}

	return true;
}
