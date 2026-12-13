// 版权与工程归属：HeroKill
// 职责：实现 FHeroKillCardZoneManager 的牌表展开实例化、原子唯一移牌入口与七大区域实体牌守恒自检。
// 依赖：HeroKillCardZoneManager.h。
// 生命周期边界：纯 C++ 同步方法，无 UObject 分配；所有失败路径保证零状态副作用。

#include "Decks/HeroKillCardZoneManager.h"

namespace HeroKillZoneManagerInternal
{
	/** 装备区四子槽固定遍历顺序，保证只读查询与守恒检查输出确定性。 */
	const TArray<EHeroKillEquipmentSlot>& GetOrderedEquipmentSlots()
	{
		static const TArray<EHeroKillEquipmentSlot> Slots = {
			EHeroKillEquipmentSlot::Weapon,
			EHeroKillEquipmentSlot::Armor,
			EHeroKillEquipmentSlot::OffensiveHorse,
			EHeroKillEquipmentSlot::DefensiveHorse
		};
		return Slots;
	}

	/** 越界座位只读查询返回的安全空数组引用。 */
	const TArray<int32>& GetEmptyCardList()
	{
		static const TArray<int32> EmptyList;
		return EmptyList;
	}

	/** 将 (Seat, EquipmentSlot) 编码为唯一键，便于整批移牌校验阶段统计装备子槽冲突。 */
	uint64 MakeEquipmentSlotKey(int32 Seat, EHeroKillEquipmentSlot Slot)
	{
		return (static_cast<uint64>(static_cast<uint32>(Seat)) << 8ULL) | static_cast<uint64>(static_cast<uint8>(Slot));
	}
}

bool FHeroKillCardZoneManager::InitializeFromDeck(const FHeroKillDeckDefinition& DeckDef, int32 InSeatCount, FString& OutError)
{
	if (InSeatCount <= 0)
	{
		OutError = TEXT("初始化区域管理器失败：座位数必须大于 0");
		return false;
	}

	if (!DeckDef.Validate(OutError))
	{
		return false;
	}

	// 先在临时对象中完整展开并自检，全部成功后再原子替换当前状态，防止半成品污染
	FHeroKillCardZoneManager Candidate;
	Candidate.SeatCount = InSeatCount;
	Candidate.SeatZones.SetNum(InSeatCount);
	Candidate.NextEntityCardId = 1;
	Candidate.NextMoveSeq = 1ULL;

	int32 ExpectedTotal = 0;
	if (!DeckDef.TryComputeTotalCardCount(ExpectedTotal))
	{
		OutError = TEXT("初始化区域管理器失败：牌表总牌数计算异常");
		return false;
	}
	Candidate.EntityCardsById.Reserve(ExpectedTotal);
	Candidate.DrawPile.Reserve(ExpectedTotal);

	for (const FHeroKillDeckEntry& Entry : DeckDef.Entries)
	{
		for (int32 CopyIdx = 0; CopyIdx < Entry.Count; ++CopyIdx)
		{
			FHeroKillEntityCard Card;
			Card.EntityCardId = Candidate.NextEntityCardId++;
			Card.CardId = Entry.CardId;
			Card.Suit = Entry.Suit;
			Card.Rank = Entry.Rank;
			Card.Location = FHeroKillCardLocation::MakeDrawPile();
			Card.ZoneOrderIndex = Candidate.DrawPile.Num();

			Candidate.DrawPile.Add(Card.EntityCardId);
			Candidate.EntityCardsById.Add(Card.EntityCardId, MoveTemp(Card));
		}
	}

	if (!Candidate.VerifyConservation(OutError))
	{
		return false;
	}

	*this = MoveTemp(Candidate);
	return true;
}

TArray<int32>* FHeroKillCardZoneManager::GetMutableListForLocation(const FHeroKillCardLocation& Location)
{
	switch (Location.Zone)
	{
	case EHeroKillCardZone::DrawPile:
		return &DrawPile;
	case EHeroKillCardZone::Settlement:
		return &SettlementPile;
	case EHeroKillCardZone::DiscardPile:
		return &DiscardPile;
	case EHeroKillCardZone::Removed:
		return &RemovedPile;
	case EHeroKillCardZone::Hand:
		return (Location.OwnerSeat >= 0 && Location.OwnerSeat < SeatCount) ? &SeatZones[Location.OwnerSeat].HandCards : nullptr;
	case EHeroKillCardZone::Judgment:
		return (Location.OwnerSeat >= 0 && Location.OwnerSeat < SeatCount) ? &SeatZones[Location.OwnerSeat].JudgmentCards : nullptr;
	case EHeroKillCardZone::Equipment:
	default:
		return nullptr;
	}
}

void FHeroKillCardZoneManager::RefreshOrderIndices(const TArray<int32>& CardList)
{
	for (int32 Idx = 0; Idx < CardList.Num(); ++Idx)
	{
		if (FHeroKillEntityCard* Card = EntityCardsById.Find(CardList[Idx]))
		{
			Card->ZoneOrderIndex = Idx;
		}
	}
}

void FHeroKillCardZoneManager::RemoveFromLocationInternal(int32 EntityCardId, const FHeroKillCardLocation& Location)
{
	if (Location.Zone == EHeroKillCardZone::Equipment)
	{
		SeatZones[Location.OwnerSeat].EquipmentSlots.Remove(Location.EquipmentSlot);
		return;
	}

	TArray<int32>* List = GetMutableListForLocation(Location);
	check(List != nullptr);
	const int32 RemovedCount = List->RemoveSingle(EntityCardId);
	check(RemovedCount == 1);
	RefreshOrderIndices(*List);
}

void FHeroKillCardZoneManager::InsertIntoLocationInternal(
	int32 EntityCardId,
	const FHeroKillCardLocation& Location,
	EHeroKillZoneInsertPosition InsertPos)
{
	if (Location.Zone == EHeroKillCardZone::Equipment)
	{
		SeatZones[Location.OwnerSeat].EquipmentSlots.Add(Location.EquipmentSlot, EntityCardId);
		if (FHeroKillEntityCard* Card = EntityCardsById.Find(EntityCardId))
		{
			Card->Location = Location;
			Card->ZoneOrderIndex = 0;
		}
		return;
	}

	TArray<int32>* List = GetMutableListForLocation(Location);
	check(List != nullptr);
	if (InsertPos == EHeroKillZoneInsertPosition::Front)
	{
		List->Insert(EntityCardId, 0);
	}
	else
	{
		// 前置校验已保证此处必为 Back
		check(InsertPos == EHeroKillZoneInsertPosition::Back);
		List->Add(EntityCardId);
	}

	if (FHeroKillEntityCard* Card = EntityCardsById.Find(EntityCardId))
	{
		Card->Location = Location;
	}
	RefreshOrderIndices(*List);
}

FHeroKillCardMoveResult FHeroKillCardZoneManager::MoveCards(const FHeroKillCardMoveBatchRequest& Request)
{
	using namespace HeroKillZoneManagerInternal;

	FHeroKillCardMoveResult Result;

	if (SeatCount <= 0)
	{
		Result.ErrorReason = TEXT("区域管理器尚未初始化，拒绝移牌");
		return Result;
	}
	if (Request.Items.Num() == 0)
	{
		Result.ErrorReason = TEXT("移牌请求批次不得为空");
		return Result;
	}

	// 阶段 1：全量原子前置校验（此阶段绝不修改任何状态）
	TSet<int32> SeenEntityIds;
	SeenEntityIds.Reserve(Request.Items.Num());

	// 统计装备子槽在本次移牌后的占用净变化：先记录当前已占用的子槽，再扣减本批移出、加上本批移入
	TMap<uint64, int32> ProjectedEquipSlotOccupancy;
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		for (const TPair<EHeroKillEquipmentSlot, int32>& Pair : SeatZones[Seat].EquipmentSlots)
		{
			ProjectedEquipSlotOccupancy.Add(MakeEquipmentSlotKey(Seat, Pair.Key), 1);
		}
	}

	for (int32 Idx = 0; Idx < Request.Items.Num(); ++Idx)
	{
		const FHeroKillCardMoveItem& Item = Request.Items[Idx];

		bool bDuplicate = false;
		SeenEntityIds.Add(Item.EntityCardId, &bDuplicate);
		if (bDuplicate)
		{
			Result.ErrorReason = FString::Printf(TEXT("移牌批次第 %d 项包含重复的实体牌 ID %d，整批已原子拒绝"), Idx, Item.EntityCardId);
			return Result;
		}

		const FHeroKillEntityCard* Card = EntityCardsById.Find(Item.EntityCardId);
		if (Card == nullptr)
		{
			Result.ErrorReason = FString::Printf(TEXT("移牌批次第 %d 项引用了不存在的实体牌 ID %d，整批已原子拒绝"), Idx, Item.EntityCardId);
			return Result;
		}

		FString LocError;
		if (!Item.FromLocation.Validate(SeatCount, LocError))
		{
			Result.ErrorReason = FString::Printf(TEXT("移牌批次第 %d 项源位置非法：%s"), Idx, *LocError);
			return Result;
		}
		if (!Item.ToLocation.Validate(SeatCount, LocError))
		{
			Result.ErrorReason = FString::Printf(TEXT("移牌批次第 %d 项目标位置非法：%s"), Idx, *LocError);
			return Result;
		}

		// 强制核对每张牌当前真实位置与请求声明的源位置完全一致
		if (Card->Location != Item.FromLocation)
		{
			Result.ErrorReason = FString::Printf(
				TEXT("移牌批次第 %d 项实体牌 %d 的当前真实区域/归属与声明源位置不符，整批已原子拒绝"),
				Idx,
				Item.EntityCardId);
			return Result;
		}

		if (Item.FromLocation == Item.ToLocation)
		{
			Result.ErrorReason = FString::Printf(
				TEXT("移牌批次第 %d 项实体牌 %d 的源位置与目标位置完全相同，拒绝无意义移牌"),
				Idx,
				Item.EntityCardId);
			return Result;
		}

		// 严格校验插入位置枚举值，禁止未定义底层值落入默认追加分支
		if (Item.InsertPosition != EHeroKillZoneInsertPosition::Back &&
			Item.InsertPosition != EHeroKillZoneInsertPosition::Front)
		{
			Result.ErrorReason = FString::Printf(
				TEXT("移牌批次第 %d 项包含未定义的插入位置枚举值 %u，整批已原子拒绝"),
				Idx,
				static_cast<uint32>(Item.InsertPosition));
			return Result;
		}

		if (Item.FromLocation.Zone == EHeroKillCardZone::Equipment)
		{
			ProjectedEquipSlotOccupancy.FindOrAdd(MakeEquipmentSlotKey(Item.FromLocation.OwnerSeat, Item.FromLocation.EquipmentSlot)) -= 1;
		}
		if (Item.ToLocation.Zone == EHeroKillCardZone::Equipment)
		{
			ProjectedEquipSlotOccupancy.FindOrAdd(MakeEquipmentSlotKey(Item.ToLocation.OwnerSeat, Item.ToLocation.EquipmentSlot)) += 1;
		}
	}

	// 检查任意装备子槽是否出现超过 1 张装备的占用冲突
	for (const TPair<uint64, int32>& Pair : ProjectedEquipSlotOccupancy)
	{
		if (Pair.Value > 1)
		{
			Result.ErrorReason = TEXT("目标装备子槽已有装备占用（或同批次多张牌争抢同一子槽），整批已原子拒绝");
			return Result;
		}
	}

	// 阶段 2：全量校验已通过，先统一从源位置移除，再按序插入目标位置（避免同批次装备换槽临时冲突）
	TArray<int32> SavedFromOrderIndices;
	SavedFromOrderIndices.Reserve(Request.Items.Num());
	for (const FHeroKillCardMoveItem& Item : Request.Items)
	{
		SavedFromOrderIndices.Add(EntityCardsById[Item.EntityCardId].ZoneOrderIndex);
	}

	for (const FHeroKillCardMoveItem& Item : Request.Items)
	{
		RemoveFromLocationInternal(Item.EntityCardId, Item.FromLocation);
	}

	Result.Records.Reserve(Request.Items.Num());
	for (int32 Idx = 0; Idx < Request.Items.Num(); ++Idx)
	{
		const FHeroKillCardMoveItem& Item = Request.Items[Idx];
		InsertIntoLocationInternal(Item.EntityCardId, Item.ToLocation, Item.InsertPosition);

		const FHeroKillEntityCard& UpdatedCard = EntityCardsById[Item.EntityCardId];
		FHeroKillCardMoveRecord Rec;
		Rec.MoveSeq = NextMoveSeq++;
		Rec.BatchEventId = Request.BatchEventId;
		Rec.ReasonTag = Request.ReasonTag;
		Rec.EntityCardId = UpdatedCard.EntityCardId;
		Rec.CardId = UpdatedCard.CardId;
		Rec.FromLocation = Item.FromLocation;
		Rec.FromOrderIndex = SavedFromOrderIndices[Idx];
		Rec.ToLocation = UpdatedCard.Location;
		Rec.ToOrderIndex = UpdatedCard.ZoneOrderIndex;
		Result.Records.Add(MoveTemp(Rec));
	}

	// 若同批次中既有插入也有后续 Front 插入影响了前序条目的最终下标，同步更新记录的 ToOrderIndex 反映批次最终态
	for (FHeroKillCardMoveRecord& Rec : Result.Records)
	{
		Rec.ToOrderIndex = EntityCardsById[Rec.EntityCardId].ZoneOrderIndex;
	}

	Result.bSuccess = true;
	return Result;
}

bool FHeroKillCardZoneManager::VerifyConservation(FString& OutError) const
{
	using namespace HeroKillZoneManagerInternal;

	TSet<int32> VisitedIds;
	VisitedIds.Reserve(EntityCardsById.Num());

	auto CheckCardList = [&](const TArray<int32>& List, const FHeroKillCardLocation& ExpectedLoc, bool bIgnoreEventId) -> bool
	{
		for (int32 Idx = 0; Idx < List.Num(); ++Idx)
		{
			const int32 CardId = List[Idx];
			bool bDuplicate = false;
			VisitedIds.Add(CardId, &bDuplicate);
			if (bDuplicate)
			{
				OutError = FString::Printf(TEXT("守恒破坏：实体牌 %d 在多个区域或同区域内重复出现"), CardId);
				return false;
			}

			const FHeroKillEntityCard* Card = EntityCardsById.Find(CardId);
			if (Card == nullptr)
			{
				OutError = FString::Printf(TEXT("守恒破坏：区域容器中出现未注册实体牌 ID %d"), CardId);
				return false;
			}

			const bool bLocMatch = bIgnoreEventId
				? (Card->Location.Zone == ExpectedLoc.Zone &&
					Card->Location.OwnerSeat == ExpectedLoc.OwnerSeat &&
					Card->Location.EquipmentSlot == ExpectedLoc.EquipmentSlot &&
					Card->Location.SettlementEventId > 0ULL)
				: (Card->Location == ExpectedLoc);
			if (!bLocMatch)
			{
				OutError = FString::Printf(TEXT("守恒破坏：实体牌 %d 的记录位置与实际所在容器不符"), CardId);
				return false;
			}
			if (Card->ZoneOrderIndex != Idx)
			{
				OutError = FString::Printf(TEXT("守恒破坏：实体牌 %d 的 ZoneOrderIndex(%d) 与实际下标(%d)不符"), CardId, Card->ZoneOrderIndex, Idx);
				return false;
			}
		}
		return true;
	};

	if (!CheckCardList(DrawPile, FHeroKillCardLocation::MakeDrawPile(), false)) return false;
	if (!CheckCardList(SettlementPile, FHeroKillCardLocation::MakeSettlement(1ULL), true)) return false;
	if (!CheckCardList(DiscardPile, FHeroKillCardLocation::MakeDiscardPile(), false)) return false;
	if (!CheckCardList(RemovedPile, FHeroKillCardLocation::MakeRemoved(), false)) return false;

	if (SeatZones.Num() != SeatCount)
	{
		OutError = TEXT("守恒破坏：SeatZones 数组长度与 SeatCount 不一致");
		return false;
	}

	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		if (!CheckCardList(SeatZones[Seat].HandCards, FHeroKillCardLocation::MakeHand(Seat), false)) return false;
		if (!CheckCardList(SeatZones[Seat].JudgmentCards, FHeroKillCardLocation::MakeJudgment(Seat), false)) return false;

		for (const TPair<EHeroKillEquipmentSlot, int32>& Pair : SeatZones[Seat].EquipmentSlots)
		{
			const int32 CardId = Pair.Value;
			bool bDuplicate = false;
			VisitedIds.Add(CardId, &bDuplicate);
			if (bDuplicate)
			{
				OutError = FString::Printf(TEXT("守恒破坏：装备区实体牌 %d 重复出现"), CardId);
				return false;
			}

			const FHeroKillEntityCard* Card = EntityCardsById.Find(CardId);
			if (Card == nullptr)
			{
				OutError = FString::Printf(TEXT("守恒破坏：装备区出现未注册实体牌 ID %d"), CardId);
				return false;
			}
			const FHeroKillCardLocation ExpectedEquipLoc = FHeroKillCardLocation::MakeEquipment(Seat, Pair.Key);
			if (Card->Location != ExpectedEquipLoc || Card->ZoneOrderIndex != 0)
			{
				OutError = FString::Printf(TEXT("守恒破坏：装备区实体牌 %d 的归属或顺序索引不符"), CardId);
				return false;
			}
		}
	}

	if (VisitedIds.Num() != EntityCardsById.Num())
	{
		OutError = FString::Printf(TEXT("守恒破坏：七大区域实存牌数(%d)与局内总实体牌数(%d)不一致"), VisitedIds.Num(), EntityCardsById.Num());
		return false;
	}

	return true;
}

TArray<int32> FHeroKillCardZoneManager::GetSettlementCardsByEvent(uint64 EventId) const
{
	TArray<int32> OutIds;
	for (const int32 CardId : SettlementPile)
	{
		if (const FHeroKillEntityCard* Card = EntityCardsById.Find(CardId))
		{
			if (Card->Location.SettlementEventId == EventId)
			{
				OutIds.Add(CardId);
			}
		}
	}
	return OutIds;
}

const TArray<int32>& FHeroKillCardZoneManager::GetHandCards(int32 Seat) const
{
	if (Seat < 0 || Seat >= SeatCount)
	{
		return HeroKillZoneManagerInternal::GetEmptyCardList();
	}
	return SeatZones[Seat].HandCards;
}

const TArray<int32>& FHeroKillCardZoneManager::GetJudgmentCards(int32 Seat) const
{
	if (Seat < 0 || Seat >= SeatCount)
	{
		return HeroKillZoneManagerInternal::GetEmptyCardList();
	}
	return SeatZones[Seat].JudgmentCards;
}

int32 FHeroKillCardZoneManager::GetEquipmentCardInSlot(int32 Seat, EHeroKillEquipmentSlot Slot) const
{
	if (Seat < 0 || Seat >= SeatCount)
	{
		return FHeroKillEntityCard::InvalidEntityCardId;
	}
	const int32* Found = SeatZones[Seat].EquipmentSlots.Find(Slot);
	return Found != nullptr ? *Found : FHeroKillEntityCard::InvalidEntityCardId;
}

TArray<int32> FHeroKillCardZoneManager::GetAllEquipmentCards(int32 Seat) const
{
	TArray<int32> OutIds;
	if (Seat < 0 || Seat >= SeatCount)
	{
		return OutIds;
	}
	for (const EHeroKillEquipmentSlot Slot : HeroKillZoneManagerInternal::GetOrderedEquipmentSlots())
	{
		if (const int32* Found = SeatZones[Seat].EquipmentSlots.Find(Slot))
		{
			OutIds.Add(*Found);
		}
	}
	return OutIds;
}
