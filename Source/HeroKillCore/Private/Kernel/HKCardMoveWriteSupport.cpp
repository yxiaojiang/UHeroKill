// 版权与工程归属：HeroKill
// 职责：实现唯一移牌写点在 Zones.MoveCards 之前的逻辑事实元数据、弃置来源区与装备来源同步预检。
// 依赖：HKCardMoveWriteInternal.h 与 UE Core。
// 生命周期边界：纯 C++ 写点预检单元，失败零牌区/来源/日志副作用，热路径零 UObject、零浮点、零 I/O。

#include "HKCardMoveWriteInternal.h"

namespace HKCardMoveWriteInternal
{
	FHKSourceRegistrationSpec NormalizeEquipSpec(
		const FHKSourceRegistrationSpec& RawSpec,
		int32 EntityCardId,
		const FHeroKillCardLocation& ToLocation)
	{
		FHKSourceRegistrationSpec SpecCopy = RawSpec;
		SpecCopy.OwnerSeat = ToLocation.OwnerSeat;
		SpecCopy.Category = EHKSourceCategory::Equipment;
		SpecCopy.ContributorId = FString::Printf(TEXT("EQUIP_%d"), EntityCardId);
		if (SpecCopy.AnchorKey.TrimStartAndEnd().IsEmpty())
		{
			SpecCopy.AnchorKey = FString::Printf(TEXT("EQUIP_SLOT_%d_%d"), ToLocation.OwnerSeat, static_cast<int32>(ToLocation.EquipmentSlot));
		}
		return SpecCopy;
	}

	bool PrecheckLogicalCardAndDiscardSources(
		const FHKCardMoveWriteInput& Input,
		FString& OutError)
	{
		OutError.Reset();
		if (Input.Reason == EHKCardMoveReason::DiscardEffect || Input.Reason == EHKCardMoveReason::DiscardPhase)
		{
			for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
			{
				if (Item.ToLocation.Zone != EHeroKillCardZone::DiscardPile)
				{
					OutError = TEXT("弃置移牌批次的所有目标区域必须为弃牌堆。");
					return false;
				}
				const bool bLegalFrom = Item.FromLocation.Zone == EHeroKillCardZone::Hand
					|| Item.FromLocation.Zone == EHeroKillCardZone::Equipment
					|| Item.FromLocation.Zone == EHeroKillCardZone::Judgment;
				if (!bLegalFrom)
				{
					OutError = TEXT("弃置仅允许来自手牌、装备或判定区，摸牌堆不是可弃区域。");
					return false;
				}
			}
		}

		if (Input.Reason == EHKCardMoveReason::UseCard)
		{
			for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
			{
				if (Item.ToLocation.Zone == EHeroKillCardZone::Settlement
					&& (Input.EventId == 0ULL || Item.ToLocation.SettlementEventId != Input.EventId))
				{
					OutError = TEXT("使用牌进入结算区的实体牌必须归属当前用牌事件。");
					return false;
				}
			}
		}

		if (!Input.LogicalCard.IsSet())
		{
			return true;
		}

		const FHKLogicalCardMeta& Meta = Input.LogicalCard.GetValue();
		if (Meta.LogicalCardId == 0ULL || Meta.EffectiveCardId.TrimStartAndEnd().IsEmpty())
		{
			OutError = TEXT("逻辑牌事实缺少合法 LogicalCardId 或 EffectiveCardId。");
			return false;
		}

		TSet<int32> SeenBacking;
		for (const int32 CardId : Meta.OrderedBackingCardIds)
		{
			if (CardId == FHeroKillEntityCard::InvalidEntityCardId || SeenBacking.Contains(CardId))
			{
				OutError = TEXT("逻辑底牌存在非法或重复实体牌 ID。");
				return false;
			}
			SeenBacking.Add(CardId);
		}

		TMap<int32, const FHeroKillCardMoveItem*> ItemById;
		for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
		{
			ItemById.Add(Item.EntityCardId, &Item);
		}

		auto IsActorSourceZone = [&](const FHeroKillCardLocation& Loc) -> bool
		{
			return Loc.OwnerSeat == Input.ActorSeat
				&& (Loc.Zone == EHeroKillCardZone::Hand || Loc.Zone == EHeroKillCardZone::Equipment);
		};

		if (Input.Reason == EHKCardMoveReason::EquipInstall || Input.Reason == EHKCardMoveReason::EquipReplace)
		{
			const auto& Items = Input.BatchRequest.Items;
			const bool bReplace = Input.Reason == EHKCardMoveReason::EquipReplace;
			if (Meta.bIsZeroBacking || Items.Num() != (bReplace ? 2 : 1) || Meta.OrderedBackingCardIds.Num() != 1
				|| Items.Last().EntityCardId != Meta.OrderedBackingCardIds[0]
				|| Items.Last().FromLocation != FHeroKillCardLocation::MakeHand(Input.ActorSeat)
				|| Items.Last().ToLocation.Zone != EHeroKillCardZone::Equipment || Items.Last().ToLocation.OwnerSeat != Input.ActorSeat
				|| (bReplace && (Items[0].FromLocation != Items.Last().ToLocation || Items[0].ToLocation.Zone != EHeroKillCardZone::DiscardPile)))
			{
				OutError = TEXT("装备底牌与同槽移牌批次不一致");
				return false;
			}
		}
		if (Meta.bIsZeroBacking)
		{
			if (!Meta.OrderedBackingCardIds.IsEmpty() || Meta.SourceKey.IsEmpty())
			{
				OutError = TEXT("零底牌逻辑牌不得携带实体底牌，且必须提供合法来源。");
				return false;
			}
			for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
			{
				if (Item.ToLocation.Zone != EHeroKillCardZone::DiscardPile || !IsActorSourceZone(Item.FromLocation))
				{
					OutError = TEXT("零底牌附带费用必须由行动席手牌或装备移入弃牌堆。");
					return false;
				}
			}
		}
		else
		{
			if (Meta.OrderedBackingCardIds.IsEmpty())
			{
				OutError = TEXT("非零底牌逻辑牌必须绑定实际移牌实体。");
				return false;
			}
			TSet<int32> BackingSet;
			for (const int32 CardId : Meta.OrderedBackingCardIds)
			{
				const FHeroKillCardMoveItem* const* Found = ItemById.Find(CardId);
				if (Found == nullptr || *Found == nullptr)
				{
					OutError = TEXT("逻辑底牌与实际移牌实体不一致。");
					return false;
				}
				const FHeroKillCardMoveItem& Item = **Found;
				if (!IsActorSourceZone(Item.FromLocation))
				{
					OutError = TEXT("逻辑底牌必须来自行动席手牌或装备区。");
					return false;
				}
				if (Input.Reason == EHKCardMoveReason::UseCard)
				{
					if (Input.EventId == 0ULL
						|| Item.ToLocation.Zone != EHeroKillCardZone::Settlement
						|| Item.ToLocation.SettlementEventId != Input.EventId)
					{
						OutError = TEXT("使用牌的逻辑底牌必须移入归属当前用牌事件的结算区。");
						return false;
					}
				}
				BackingSet.Add(CardId);
			}
			if (Input.Reason == EHKCardMoveReason::UseCard)
			{
				for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
				{
					if (!BackingSet.Contains(Item.EntityCardId)
						&& (Item.ToLocation.Zone != EHeroKillCardZone::DiscardPile || !IsActorSourceZone(Item.FromLocation)))
					{
						OutError = TEXT("使用牌批次中的非底牌只能作为行动席费用移入弃牌堆。");
						return false;
					}
				}
			}
		}

		EHKAtomicMoment LogicalMoment = EHKAtomicMoment::None;
		if (Input.Reason == EHKCardMoveReason::UseCard || Input.Reason == EHKCardMoveReason::EquipInstall
			|| Input.Reason == EHKCardMoveReason::EquipReplace) LogicalMoment = EHKAtomicMoment::C03;
		else if (Input.Reason == EHKCardMoveReason::RespondCard) LogicalMoment = EHKAtomicMoment::C05;
		else if (Input.Reason == EHKCardMoveReason::ProvideCard) LogicalMoment = EHKAtomicMoment::C06;
		else if (Input.Reason == EHKCardMoveReason::CostPayment) LogicalMoment = EHKAtomicMoment::C09;
		if (LogicalMoment != EHKAtomicMoment::None)
		{
			FHKAtomicFactRecord Draft;
			Draft.BattleId = (Input.BattleId != 0ULL) ? Input.BattleId : 1ULL;
			Draft.RootEventId = (Input.RootEventId != 0ULL) ? Input.RootEventId : 1ULL;
			Draft.ParentEventId = Input.ParentEventId;
			Draft.EventId = (Input.EventId != 0ULL) ? Input.EventId : 1ULL;
			Draft.CommitSeq = (Input.CommitSeq != 0ULL) ? Input.CommitSeq : 1ULL;
			Draft.FactId = 1ULL;
			Draft.BusinessBatchId = Input.BusinessBatchId;
			Draft.Moment = LogicalMoment;
			Draft.UnitKind = EHKUnitKind::PerCard;
			Draft.UnitIndex = Meta.LogicalCardId;
			Draft.Participants.ActorSeat = Input.ActorSeat;
			Draft.Participants.TurnOwnerSeat = Input.TurnOwnerSeat;
			Draft.ReasonTag = Input.ReasonTag;
			Draft.LogicalCardId = Meta.LogicalCardId;
			Draft.EffectiveCardId = Meta.EffectiveCardId;
			Draft.BackingCardIds = Meta.OrderedBackingCardIds;
			Draft.EntityCardIds = Meta.OrderedBackingCardIds;
			Draft.bIsVirtualCard = Meta.bIsConversion || Meta.bIsImitation || Meta.bIsZeroBacking;
			Draft.bIsImitation = Meta.bIsImitation;
			Draft.Amount = Meta.OrderedBackingCardIds.Num();
			FHKAtomicFactRecord Frozen;
			if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, OutError))
			{
				return false;
			}
		}
		return true;
	}

	bool PrecheckEquipmentSourceSync(
		const FHKSourceRegistry& Registry,
		const TMap<int32, uint64>& EquipEntityToSourceId,
		const FHKCardMoveWriteInput& Input,
		FString& OutError)
	{
		OutError.Reset();
		bool bHasAnyEquipSourceOp = false;
		for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
		{
			if (Item.FromLocation.Zone == EHeroKillCardZone::Equipment && EquipEntityToSourceId.Contains(Item.EntityCardId))
			{
				bHasAnyEquipSourceOp = true;
			}
			if (Item.ToLocation.Zone == EHeroKillCardZone::Equipment && Input.EquipSourceSpecsByEntityId.Contains(Item.EntityCardId))
			{
				bHasAnyEquipSourceOp = true;
			}
		}
		if (!bHasAnyEquipSourceOp)
		{
			return true;
		}

		FHKSourceRegistry DryRunRegistry = Registry;
		for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
		{
			if (Item.FromLocation.Zone == EHeroKillCardZone::Equipment)
			{
				if (const uint64* OldSourceId = EquipEntityToSourceId.Find(Item.EntityCardId))
				{
					bool bDeact = false;
					if (!DryRunRegistry.TryRemoveContributor(*OldSourceId, FString::Printf(TEXT("EQUIP_%d"), Item.EntityCardId), Input.CommitSeq, bDeact, OutError))
					{
						return false;
					}
				}
			}
		}
		for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
		{
			if (Item.ToLocation.Zone == EHeroKillCardZone::Equipment)
			{
				if (const FHKSourceRegistrationSpec* RawSpec = Input.EquipSourceSpecsByEntityId.Find(Item.EntityCardId))
				{
					const FHKSourceRegistrationSpec SpecCopy = NormalizeEquipSpec(*RawSpec, Item.EntityCardId, Item.ToLocation);
					uint64 DummyId = 0ULL;
					uint32 DummyGen = 0U;
					if (!DryRunRegistry.TryRegisterSource(SpecCopy, Input.CommitSeq, DummyId, DummyGen, OutError))
					{
						return false;
					}
				}
			}
		}
		return true;
	}
}
