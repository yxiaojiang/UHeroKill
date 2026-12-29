// 版权与工程归属：HeroKill
// 职责：实现 FHKCardMoveWritePoint 唯一牌区写点、装备来源预检与原子同步、延时绑定解绑与整批严格受检事实投影（M02～M19、C03/05/06/07/09、D05～D08、G03、T14）。
// 依赖：HKCardMoveWritePoint.h 与 UE Core。
// 生命周期边界：纯 C++ 写点逻辑，所有牌区变动严格经 FHeroKillCardZoneManager 唯一入口，全部事实必须通过 TryBuildBusinessFact，零 UObject、零浮点、零 I/O。

#include "Kernel/HKCardMoveWritePoint.h"
#include "HKCardMoveWriteInternal.h"

bool FHKCardMoveWritePoint::IsReasonExcludedFromLuckyDraw(EHKCardMoveReason Reason)
{
	return Reason == EHKCardMoveReason::DiscardPhase
		|| Reason == EHKCardMoveReason::DeathZoneClear
		|| Reason == EHKCardMoveReason::BatchSwap
		|| Reason == EHKCardMoveReason::GiveGift;
}

bool FHKCardMoveWritePoint::IsNonDrawAcquireReason(EHKCardMoveReason Reason)
{
	return Reason == EHKCardMoveReason::StealTake
		|| Reason == EHKCardMoveReason::GiveGift
		|| Reason == EHKCardMoveReason::JudgmentTake;
}

FHKCardMoveWriteResult FHKCardMoveWritePoint::CommitMoveBatch(
	FHeroKillCardZoneManager& Zones,
	FHKSourceRegistry& Registry,
	TMap<int32, uint64>& EquipEntityToSourceId,
	TMap<int32, FHKDelayedCardBinding>& DelayedBindings,
	uint64& InOutNextFactId,
	const FHKCardMoveWriteInput& Input)
{
	FHKCardMoveWriteResult Res;

	const bool bIsZeroBackingLogical = Input.LogicalCard.IsSet() && Input.LogicalCard->bIsZeroBacking
		&& Input.BatchRequest.Items.IsEmpty();

	if (!HKCardMoveWriteInternal::PrecheckLogicalCardAndDiscardSources(Input, Res.ErrorReason))
	{
		return Res;
	}

	if (!bIsZeroBackingLogical)
	{
		if (!FHKPrecheckService::ValidateMoveBatch(Zones, Input.BatchRequest, Res.ErrorReason))
		{
			return Res;
		}
		// 在真实改牌区前原子预演装备来源同步，任意非法来源均零副作用拒绝
		if (!HKCardMoveWriteInternal::PrecheckEquipmentSourceSync(Registry, EquipEntityToSourceId, Input, Res.ErrorReason))
		{
			return Res;
		}
	}

	// 先扣除本批所有离区项，再逐项计入迁入名，允许换位且与条目顺序无关。
	const auto& Items = Input.BatchRequest.Items;
	const auto* NewBinding = Input.NewDelayedBinding.IsSet() ? &Input.NewDelayedBinding.GetValue() : nullptr;
	if (NewBinding)
	{
		const auto* Placement = Items.FindByPredicate([&](const FHeroKillCardMoveItem& Item)
		{
			return Item.EntityCardId == NewBinding->EntityCardId;
		});
		if (!Placement || Placement->ToLocation != FHeroKillCardLocation::MakeJudgment(NewBinding->OwnerSeat)
			|| Placement->FromLocation.Zone == EHeroKillCardZone::Judgment || !NewBinding->bActive
			|| NewBinding->EffectiveCardId.IsEmpty() || DelayedBindings.Contains(NewBinding->EntityCardId))
		{
			Res.ErrorReason = TEXT("延时绑定与放置不匹配");
			return Res;
		}
	}
	TSet<int32> Leaving;
	for (const auto& Item : Items)
	{
		if (Item.FromLocation.Zone == EHeroKillCardZone::Judgment) Leaving.Add(Item.EntityCardId);
	}
	TMap<int32, TSet<FString>> NamesBySeat;
	for (const auto& Item : Items)
	{
		if (Item.ToLocation.Zone != EHeroKillCardZone::Judgment) continue;
		const FHKDelayedCardBinding* Binding = nullptr;
		if (Item.FromLocation.Zone == EHeroKillCardZone::Judgment)
		{
			Binding = DelayedBindings.Find(Item.EntityCardId);
			if (!Binding || !Binding->bActive || Binding->OwnerSeat != Item.FromLocation.OwnerSeat)
			{
				Res.ErrorReason = TEXT("传递缺少原主有效绑定");
				return Res;
			}
		}
		else if (NewBinding && NewBinding->EntityCardId == Item.EntityCardId)
		{
			Binding = NewBinding;
		}
		if (!Binding) continue;
		const int32 Target = Item.ToLocation.OwnerSeat;
		if (!NamesBySeat.Contains(Target))
		{
			auto& Names = NamesBySeat.Add(Target);
			for (int32 Id : Zones.GetJudgmentCards(Target))
			{
				const auto* Other = DelayedBindings.Find(Id);
				if (Other && Other->bActive && !Leaving.Contains(Id)) Names.Add(Other->EffectiveCardId);
			}
		}
		bool bDuplicate = false;
		NamesBySeat.FindChecked(Target).Add(Binding->EffectiveCardId, &bDuplicate);
		if (bDuplicate)
		{
			Res.ErrorReason = TEXT("目标已有同名延时");
			return Res;
		}
	}

	const int32 SeatCount = Zones.GetSeatCount();
	TArray<int32> HandBefore;
	HandBefore.SetNum(SeatCount);
	for (int32 s = 0; s < SeatCount; ++s)
	{
		HandBefore[s] = Zones.GetHandCards(s).Num();
	}

	FHeroKillCardMoveResult MoveRes;
	if (!bIsZeroBackingLogical)
	{
		MoveRes = Zones.MoveCards(Input.BatchRequest);
		if (!MoveRes.bSuccess)
		{
			Res.ErrorReason = MoveRes.ErrorReason;
			return Res;
		}
	}
	else
	{
		MoveRes.bSuccess = true;
	}

	if (NewBinding)
	{
		DelayedBindings.Add(NewBinding->EntityCardId, *NewBinding);
	}

	// 严格按“先离槽后入槽”应用已通过预演的装备来源同步，不依赖批次条目书写顺序
	for (const FHeroKillCardMoveRecord& Rec : MoveRes.Records)
	{
		if (Rec.FromLocation.Zone == EHeroKillCardZone::Equipment)
		{
			if (const uint64* OldSourceId = EquipEntityToSourceId.Find(Rec.EntityCardId))
			{
				bool bDeact = false;
				FString RemErr;
				if (!Registry.TryRemoveContributor(*OldSourceId, FString::Printf(TEXT("EQUIP_%d"), Rec.EntityCardId), Input.CommitSeq, bDeact, RemErr))
				{
					Res.ErrorReason = RemErr;
					return Res;
				}
				EquipEntityToSourceId.Remove(Rec.EntityCardId);
			}
		}
	}
	for (const FHeroKillCardMoveRecord& Rec : MoveRes.Records)
	{
		if (Rec.ToLocation.Zone == EHeroKillCardZone::Equipment)
		{
			if (const FHKSourceRegistrationSpec* RawSpec = Input.EquipSourceSpecsByEntityId.Find(Rec.EntityCardId))
			{
				const FHKSourceRegistrationSpec SpecCopy = HKCardMoveWriteInternal::NormalizeEquipSpec(*RawSpec, Rec.EntityCardId, Rec.ToLocation);
				uint64 NewSrcId = 0ULL;
				uint32 NewGen = 0U;
				FString RegErr;
				if (!Registry.TryRegisterSource(SpecCopy, Input.CommitSeq, NewSrcId, NewGen, RegErr))
				{
					Res.ErrorReason = RegErr;
					return Res;
				}
				EquipEntityToSourceId.Add(Rec.EntityCardId, NewSrcId);
			}
		}
	}

	bool bFactBuildFailed = false;
	FString FactBuildError;
	auto Emit = [&](EHKAtomicMoment Moment, EHKUnitKind UnitKind, uint64 UnitIndex, const FHKFactParticipants& Parts,
		TFunctionRef<void(FHKAtomicFactRecord&)> Fill)
	{
		if (bFactBuildFailed)
		{
			return;
		}
		FHKAtomicFactRecord Draft;
		Draft.BattleId = Input.BattleId;
		Draft.RootEventId = Input.RootEventId;
		Draft.ParentEventId = Input.ParentEventId;
		Draft.EventId = Input.EventId;
		Draft.CommitSeq = Input.CommitSeq;
		Draft.FactId = InOutNextFactId++;
		Draft.BusinessBatchId = Input.BusinessBatchId;
		Draft.Moment = Moment;
		Draft.UnitKind = UnitKind;
		Draft.UnitIndex = UnitIndex;
		Draft.Participants = Parts;
		Draft.ReasonTag = Input.ReasonTag;
		Fill(Draft);

		FHKAtomicFactRecord Frozen;
		if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, FactBuildError))
		{
			bFactBuildFailed = true;
			return;
		}
		Res.Projections.Add(MoveTemp(Frozen));
	};

	FHKFactParticipants BatchParts;
	BatchParts.ActorSeat = Input.ActorSeat;
	BatchParts.TurnOwnerSeat = Input.TurnOwnerSeat;

	TArray<int32> AllMovedIds;
	for (const FHeroKillCardMoveRecord& Rec : MoveRes.Records)
	{
		AllMovedIds.Add(Rec.EntityCardId);
	}
	if (!AllMovedIds.IsEmpty())
	{
		Emit(EHKAtomicMoment::M02, EHKUnitKind::PerBatch, Input.BusinessBatchId, BatchParts,
			[&](FHKAtomicFactRecord& F) { F.EntityCardIds = AllMovedIds; F.Amount = AllMovedIds.Num(); });
	}

	if (Input.LogicalCard.IsSet())
	{
		const FHKLogicalCardMeta& Meta = Input.LogicalCard.GetValue();
		EHKAtomicMoment LogicalMoment = EHKAtomicMoment::None;
		if (Input.Reason == EHKCardMoveReason::UseCard || Input.Reason == EHKCardMoveReason::EquipInstall
			|| Input.Reason == EHKCardMoveReason::EquipReplace) LogicalMoment = EHKAtomicMoment::C03;
		else if (Input.Reason == EHKCardMoveReason::RespondCard) LogicalMoment = EHKAtomicMoment::C05;
		else if (Input.Reason == EHKCardMoveReason::ProvideCard) LogicalMoment = EHKAtomicMoment::C06;
		else if (Input.Reason == EHKCardMoveReason::CostPayment) LogicalMoment = EHKAtomicMoment::C09;

		if (LogicalMoment != EHKAtomicMoment::None)
		{
			Emit(LogicalMoment, EHKUnitKind::PerCard, Meta.LogicalCardId, BatchParts, [&](FHKAtomicFactRecord& F)
			{
				F.LogicalCardId = Meta.LogicalCardId;
				F.EffectiveCardId = Meta.EffectiveCardId;
				F.BackingCardIds = Meta.OrderedBackingCardIds;
				F.EntityCardIds = Meta.OrderedBackingCardIds;
				F.bIsVirtualCard = Meta.bIsConversion || Meta.bIsImitation || Meta.bIsZeroBacking;
				F.bIsImitation = Meta.bIsImitation;
				F.Amount = Meta.OrderedBackingCardIds.Num();
			});
		}
		if (Meta.bIsConversion || Meta.bIsImitation || Meta.bIsZeroBacking)
		{
			Emit(Meta.bIsImitation ? EHKAtomicMoment::C08 : EHKAtomicMoment::C07, EHKUnitKind::PerCard, Meta.LogicalCardId, BatchParts, [&](FHKAtomicFactRecord& F)
			{
				F.LogicalCardId = Meta.LogicalCardId;
				F.EffectiveCardId = Meta.EffectiveCardId;
				F.BackingCardIds = Meta.OrderedBackingCardIds;
				F.bIsVirtualCard = true;
			});
		}
	}
	else if (Input.Reason == EHKCardMoveReason::CostPayment && !AllMovedIds.IsEmpty())
	{
		Emit(EHKAtomicMoment::C09, EHKUnitKind::PerBatch, Input.BusinessBatchId, BatchParts, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = AllMovedIds;
			F.Amount = AllMovedIds.Num();
		});
	}

	TMap<int32, TArray<int32>> AcquiredBySeat;
	bool bEquipReplaced = false;
	for (const FHeroKillCardMoveRecord& Rec : MoveRes.Records)
	{
		FHKFactParticipants ItemParts = BatchParts;
		ItemParts.AffectedSeat = (Rec.FromLocation.OwnerSeat != INDEX_NONE) ? Rec.FromLocation.OwnerSeat : Rec.ToLocation.OwnerSeat;

		Emit(EHKAtomicMoment::M03, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), ItemParts, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = { Rec.EntityCardId };
			F.FromZone = Rec.FromLocation.Zone;
			F.FromOwnerSeat = Rec.FromLocation.OwnerSeat;
			F.ToZone = Rec.ToLocation.Zone;
			F.ToOwnerSeat = Rec.ToLocation.OwnerSeat;
		});

		Emit(EHKAtomicMoment::M04, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), ItemParts, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = { Rec.EntityCardId };
			F.FromZone = Rec.FromLocation.Zone;
			F.FromOwnerSeat = Rec.FromLocation.OwnerSeat;
			F.ToZone = Rec.ToLocation.Zone;
			F.ToOwnerSeat = Rec.ToLocation.OwnerSeat;
		});

		if (Rec.ToLocation.Zone == EHeroKillCardZone::Judgment)
		{
			FHKFactParticipants Entry = ItemParts;
			Entry.AffectedSeat = Rec.ToLocation.OwnerSeat;
			Emit(EHKAtomicMoment::M16, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), Entry, [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = {Rec.EntityCardId};
				F.FromZone = Rec.FromLocation.Zone;
				F.FromOwnerSeat = Rec.FromLocation.OwnerSeat;
				F.ToZone = Rec.ToLocation.Zone;
				F.ToOwnerSeat = Rec.ToLocation.OwnerSeat;
			});
		}

		const bool bLeftSeatZone = (Rec.FromLocation.Zone == EHeroKillCardZone::Hand
			|| Rec.FromLocation.Zone == EHeroKillCardZone::Equipment
			|| Rec.FromLocation.Zone == EHeroKillCardZone::Judgment)
			&& Rec.FromLocation.OwnerSeat != INDEX_NONE;
		const bool bSameOwnerTransfer = bLeftSeatZone && (Rec.ToLocation.OwnerSeat == Rec.FromLocation.OwnerSeat)
			&& (Rec.ToLocation.Zone == EHeroKillCardZone::Hand || Rec.ToLocation.Zone == EHeroKillCardZone::Equipment);

		if (bLeftSeatZone && !bSameOwnerTransfer)
		{
			Emit(EHKAtomicMoment::M05, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), ItemParts, [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = { Rec.EntityCardId };
				F.FromZone = Rec.FromLocation.Zone;
				F.FromOwnerSeat = Rec.FromLocation.OwnerSeat;
			});
		}

		if (Input.Reason == EHKCardMoveReason::StealTake && Rec.FromLocation.OwnerSeat != Rec.ToLocation.OwnerSeat)
		{
			Emit(EHKAtomicMoment::M09, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), ItemParts, [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = { Rec.EntityCardId };
				F.FromZone = Rec.FromLocation.Zone;
				F.FromOwnerSeat = Rec.FromLocation.OwnerSeat;
				F.ToZone = Rec.ToLocation.Zone;
				F.ToOwnerSeat = Rec.ToLocation.OwnerSeat;
			});
		}

		if (Rec.FromLocation.Zone == EHeroKillCardZone::Equipment)
		{
			Emit(EHKAtomicMoment::M13, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), ItemParts, [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = { Rec.EntityCardId };
				F.FromZone = EHeroKillCardZone::Equipment;
				F.FromOwnerSeat = Rec.FromLocation.OwnerSeat;
			});
		}

		if (Rec.ToLocation.Zone == EHeroKillCardZone::Equipment)
		{
			FHKFactParticipants EquipInParts = BatchParts;
			EquipInParts.AffectedSeat = Rec.ToLocation.OwnerSeat;
			Emit(EHKAtomicMoment::M14, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), EquipInParts, [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = { Rec.EntityCardId };
				F.ToZone = EHeroKillCardZone::Equipment;
				F.ToOwnerSeat = Rec.ToLocation.OwnerSeat;
			});
			if (Input.Reason == EHKCardMoveReason::EquipReplace)
			{
				bEquipReplaced = true;
			}
		}

		if (Rec.FromLocation.Zone == EHeroKillCardZone::Judgment)
		{
			if (Rec.ToLocation.Zone == EHeroKillCardZone::Judgment)
			{
				DelayedBindings.FindChecked(Rec.EntityCardId).OwnerSeat = Rec.ToLocation.OwnerSeat;
			}
			else
			{
				DelayedBindings.Remove(Rec.EntityCardId);
			}
			Emit(EHKAtomicMoment::M17, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), ItemParts, [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = { Rec.EntityCardId };
				F.FromZone = EHeroKillCardZone::Judgment;
				F.FromOwnerSeat = Rec.FromLocation.OwnerSeat;
			});
		}

		if (Rec.ToLocation.Zone == EHeroKillCardZone::Settlement)
		{
			Emit(EHKAtomicMoment::M18, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), ItemParts, [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = { Rec.EntityCardId };
				F.ToZone = EHeroKillCardZone::Settlement;
			});
		}

		if (Rec.ToLocation.Zone == EHeroKillCardZone::Hand && Rec.ToLocation.OwnerSeat != INDEX_NONE
			&& !(Rec.FromLocation.Zone == EHeroKillCardZone::Hand && Rec.FromLocation.OwnerSeat == Rec.ToLocation.OwnerSeat)
			&& Input.Reason != EHKCardMoveReason::BatchSwap)
		{
			AcquiredBySeat.FindOrAdd(Rec.ToLocation.OwnerSeat).Add(Rec.EntityCardId);
			FHKFactParticipants AcqParts = BatchParts;
			AcqParts.AffectedSeat = Rec.ToLocation.OwnerSeat;
			Emit(EHKAtomicMoment::M11, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), AcqParts, [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = { Rec.EntityCardId };
				F.ToZone = EHeroKillCardZone::Hand;
				F.ToOwnerSeat = Rec.ToLocation.OwnerSeat;
				F.bIsPublicCard = false;
			});
		}
	}

	if (bEquipReplaced)
	{
		Emit(EHKAtomicMoment::M15, EHKUnitKind::PerBatch, Input.BusinessBatchId, BatchParts, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = AllMovedIds;
		});
	}

	if (Input.Reason == EHKCardMoveReason::GiveGift && !AllMovedIds.IsEmpty())
	{
		Emit(EHKAtomicMoment::M10, EHKUnitKind::PerBatch, Input.BusinessBatchId, BatchParts, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = AllMovedIds;
			F.Amount = AllMovedIds.Num();
		});
	}

	if (Input.Reason == EHKCardMoveReason::BatchSwap && !AllMovedIds.IsEmpty())
	{
		Emit(EHKAtomicMoment::M19, EHKUnitKind::PerBatch, Input.BusinessBatchId, BatchParts, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = AllMovedIds;
			F.Amount = AllMovedIds.Num();
		});
	}

	for (const auto& Pair : AcquiredBySeat)
	{
		FHKFactParticipants SeatParts = BatchParts;
		SeatParts.AffectedSeat = Pair.Key;
		Emit(EHKAtomicMoment::M12, EHKUnitKind::PerBatch, static_cast<uint64>(Pair.Key), SeatParts, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = Pair.Value;
			F.ToZone = EHeroKillCardZone::Hand;
			F.ToOwnerSeat = Pair.Key;
			F.Amount = Pair.Value.Num();
		});
	}

	if (Input.Reason == EHKCardMoveReason::DiscardPhase && !AllMovedIds.IsEmpty())
	{
		FHKFactParticipants DiscParts = BatchParts;
		DiscParts.AffectedSeat = Input.ActorSeat;
		Emit(EHKAtomicMoment::T14, EHKUnitKind::PerBatch, Input.BusinessBatchId, DiscParts, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = AllMovedIds;
			F.Amount = AllMovedIds.Num();
		});
	}

	const bool bExcludedForLucky = IsReasonExcludedFromLuckyDraw(Input.Reason);
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		const int32 Prev = HandBefore[Seat];
		const int32 Now = Zones.GetHandCards(Seat).Num();
		if (Prev != Now)
		{
			FHKFactParticipants HandParts = BatchParts;
			HandParts.AffectedSeat = Seat;
			Emit(EHKAtomicMoment::M06, EHKUnitKind::PerBatch, static_cast<uint64>(Seat), HandParts, [&](FHKAtomicFactRecord& F)
			{
				F.PrevCount = Prev;
				F.NewCount = Now;
				F.Amount = Now - Prev;
			});

			if (Prev > 0 && Now == 0)
			{
				Res.EmptiedHandSeats.Add(Seat);
				if (!bExcludedForLucky)
				{
					Res.LuckyEligibleEmptySeats.Add(Seat);
				}
				Emit(EHKAtomicMoment::M07, EHKUnitKind::PerBatch, static_cast<uint64>(Seat), HandParts, [&](FHKAtomicFactRecord& F)
				{
					F.PrevCount = Prev;
					F.NewCount = 0;
					F.ReasonTag = bExcludedForLucky ? FString::Printf(TEXT("Excluded:%s"), *Input.ReasonTag) : Input.ReasonTag;
				});
			}
		}
	}

	if (Input.Reason == EHKCardMoveReason::RecycleShuffle && !AllMovedIds.IsEmpty())
	{
		Emit(EHKAtomicMoment::D07, EHKUnitKind::PerBatch, Input.BusinessBatchId, BatchParts, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = AllMovedIds;
			F.Amount = AllMovedIds.Num();
		});
	}

	// 空手的立即效果及其子树先于同批弃牌的承接机会结清。
	if (Input.Reason == EHKCardMoveReason::DiscardEffect || Input.Reason == EHKCardMoveReason::DiscardPhase)
	{
		for (const FHeroKillCardMoveRecord& Rec : MoveRes.Records)
		{
			if (Rec.ToLocation.Zone != EHeroKillCardZone::DiscardPile) continue;
			FHKFactParticipants ItemParts = BatchParts;
			ItemParts.AffectedSeat = Rec.FromLocation.OwnerSeat;
			Emit(EHKAtomicMoment::M08, EHKUnitKind::PerEntity, static_cast<uint64>(Rec.EntityCardId), ItemParts, [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = { Rec.EntityCardId };
				F.FromZone = Rec.FromLocation.Zone;
				F.FromOwnerSeat = Rec.FromLocation.OwnerSeat;
				F.ToZone = Rec.ToLocation.Zone;
			});
		}
	}

	if (bFactBuildFailed)
	{
		Res.bStateMutated = true;
		Res.ErrorReason = FactBuildError;
		Res.Projections.Reset();
		return Res;
	}
	Res.bSuccess = true;
	return Res;
}

FHKCardMoveWriteResult FHKCardMoveWritePoint::CommitDraw(
	FHeroKillCardZoneManager& Zones,
	FHeroKillBattleRng& Rng,
	uint64& InOutNextFactId,
	const FHKDrawWriteInput& Input)
{
	FHKCardMoveWriteResult Res;
	if (Input.RequestedCount <= 0)
	{
		Res.ErrorReason = TEXT("摸牌请求张数必须大于 0。");
		return Res;
	}

	const int32 TargetSeat = (Input.DestinationKind == EHKDrawDestinationKind::DirectAssignHand)
		? Input.BeneficiarySeat
		: Input.ActorSeat;
	if (TargetSeat < 0 || TargetSeat >= Zones.GetSeatCount())
	{
		Res.ErrorReason = TEXT("摸牌目标席位越界。");
		return Res;
	}

	const int32 DrawBefore = Zones.GetDrawPile().Num();
	const int32 DiscardBefore = Zones.GetDiscardPile().Num();
	const int32 HandBefore = Zones.GetHandCards(TargetSeat).Num();

	const bool bToSettlement = (Input.DestinationKind == EHKDrawDestinationKind::SettlementPublicPool
		|| Input.DestinationKind == EHKDrawDestinationKind::SettlementPrivateAssign);
	FHeroKillDrawResult RawDraw;
	if (bToSettlement)
	{
		const uint64 SettleId = (Input.SettlementEventId != 0ULL) ? Input.SettlementEventId : Input.EventId;
		RawDraw = Zones.DrawCardsToSettlement(Input.ActorSeat, Input.RequestedCount, Rng, Input.BusinessBatchId, SettleId);
	}
	else
	{
		RawDraw = Zones.DrawCards(TargetSeat, Input.RequestedCount, Rng, Input.BusinessBatchId);
	}

	if (!RawDraw.bSuccess)
	{
		Res.bStateMutated = RawDraw.bStateMutated;
		Res.ErrorReason = RawDraw.ErrorReason;
		return Res;
	}

	Res.DrawnEntityIds = RawDraw.DrawnEntityIds;
	Res.DrawAvailability = RawDraw.Availability;
	// 摸牌堆非空且恰好抽空（RequestedCount >= DrawBefore）即视为本次由非空转空，发布一次 D06
	const bool bNeedMoreThanInitial = Input.RequestedCount > DrawBefore;
	const bool bWasNonEmptyAndDepleted = (DrawBefore > 0 && Input.RequestedCount >= DrawBefore);
	const bool bDidRecycle = bNeedMoreThanInitial && Zones.AllowsDiscardRecycle() && DiscardBefore > 0;
	Res.bRecycled = bDidRecycle;
	Res.bDrawPileExhausted = (Zones.GetDrawPile().Num() == 0);

	FHKFactParticipants Parts;
	Parts.ActorSeat = Input.ActorSeat;
	Parts.AffectedSeat = TargetSeat;
	Parts.TurnOwnerSeat = Input.TurnOwnerSeat;

	bool bFactBuildFailed = false;
	FString FactBuildError;
	auto EmitDrawFact = [&](EHKAtomicMoment Moment, EHKUnitKind UnitKind, uint64 UnitIndex, TFunctionRef<void(FHKAtomicFactRecord&)> Fill)
	{
		if (bFactBuildFailed)
		{
			return;
		}
		FHKAtomicFactRecord Draft;
		Draft.BattleId = Input.BattleId;
		Draft.RootEventId = Input.RootEventId;
		Draft.ParentEventId = Input.ParentEventId;
		Draft.EventId = Input.EventId;
		Draft.CommitSeq = Input.CommitSeq;
		Draft.FactId = InOutNextFactId++;
		Draft.BusinessBatchId = Input.BusinessBatchId;
		Draft.Moment = Moment;
		Draft.UnitKind = UnitKind;
		Draft.UnitIndex = UnitIndex;
		Draft.Participants = Parts;
		Draft.ReasonTag = Input.ReasonTag;
		Fill(Draft);

		FHKAtomicFactRecord Frozen;
		if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, FactBuildError))
		{
			bFactBuildFailed = true;
			return;
		}
		Res.Projections.Add(MoveTemp(Frozen));
	};

	if (bWasNonEmptyAndDepleted)
	{
		EmitDrawFact(EHKAtomicMoment::D06, EHKUnitKind::PerBatch, Input.BusinessBatchId, [&](FHKAtomicFactRecord& F)
		{
			F.Amount = FMath::Max(0, Input.RequestedCount - DrawBefore);
		});
	}

	if (bDidRecycle)
	{
		EmitDrawFact(EHKAtomicMoment::D07, EHKUnitKind::PerBatch, Input.BusinessBatchId, [&](FHKAtomicFactRecord& F)
		{
			F.Amount = DiscardBefore;
		});
	}

	EmitDrawFact(EHKAtomicMoment::D05, EHKUnitKind::PerBatch, Input.BusinessBatchId, [&](FHKAtomicFactRecord& F)
	{
		F.EntityCardIds = RawDraw.DrawnEntityIds;
		F.Amount = RawDraw.DrawnEntityIds.Num();
		F.ToZone = bToSettlement
			? EHeroKillCardZone::Settlement
			: EHeroKillCardZone::Hand;
		F.ToOwnerSeat = bToSettlement ? INDEX_NONE : TargetSeat;
	});

	for (const int32 CardId : RawDraw.DrawnEntityIds)
	{
		const auto FillDrawMove = [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = {CardId};
			F.FromZone = EHeroKillCardZone::DrawPile;
			F.FromOwnerSeat = INDEX_NONE;
			F.ToZone = bToSettlement ? EHeroKillCardZone::Settlement : EHeroKillCardZone::Hand;
			F.ToOwnerSeat = bToSettlement ? INDEX_NONE : TargetSeat;
			F.bIsPublicCard = Input.DestinationKind == EHKDrawDestinationKind::SettlementPublicPool;
			if (bToSettlement) F.LogicalCardId = Input.SettlementEventId ? Input.SettlementEventId : Input.EventId;
		};
		EmitDrawFact(EHKAtomicMoment::M03, EHKUnitKind::PerEntity, CardId, FillDrawMove);
		EmitDrawFact(EHKAtomicMoment::M04, EHKUnitKind::PerEntity, CardId, FillDrawMove);
		if (bToSettlement) EmitDrawFact(EHKAtomicMoment::M18, EHKUnitKind::PerEntity, CardId, FillDrawMove);
	}
	if (!RawDraw.DrawnEntityIds.IsEmpty() && !bToSettlement)
	{
		for (const int32 CardId : RawDraw.DrawnEntityIds)
		{
			EmitDrawFact(EHKAtomicMoment::M11, EHKUnitKind::PerEntity, static_cast<uint64>(CardId), [&](FHKAtomicFactRecord& F)
			{
				F.EntityCardIds = { CardId };
				F.ToZone = EHeroKillCardZone::Hand;
				F.ToOwnerSeat = TargetSeat;
				F.bIsPublicCard = false;
			});
		}
		EmitDrawFact(EHKAtomicMoment::M12, EHKUnitKind::PerBatch, static_cast<uint64>(TargetSeat), [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = RawDraw.DrawnEntityIds;
			F.ToZone = EHeroKillCardZone::Hand;
			F.ToOwnerSeat = TargetSeat;
			F.Amount = RawDraw.DrawnEntityIds.Num();
		});
		const int32 HandNow = Zones.GetHandCards(TargetSeat).Num();
		if (HandNow != HandBefore)
		{
			EmitDrawFact(EHKAtomicMoment::M06, EHKUnitKind::PerBatch, static_cast<uint64>(TargetSeat), [&](FHKAtomicFactRecord& F)
			{
				F.PrevCount = HandBefore;
				F.NewCount = HandNow;
				F.Amount = HandNow - HandBefore;
			});
		}
	}

	if (RawDraw.DrawnEntityIds.Num() < Input.RequestedCount)
	{
		EmitDrawFact(EHKAtomicMoment::D08, EHKUnitKind::PerBatch, Input.BusinessBatchId, [&](FHKAtomicFactRecord& F)
		{
			F.Amount = Input.RequestedCount - RawDraw.DrawnEntityIds.Num();
		});
	}

	if (bFactBuildFailed)
	{
		Res.bStateMutated = RawDraw.bStateMutated;
		Res.ErrorReason = FactBuildError;
		Res.Projections.Reset();
		return Res;
	}
	Res.bSuccess = true;
	return Res;
}

FHKCardMoveWriteResult FHKCardMoveWritePoint::CommitOpeningDeal(
	FHeroKillCardZoneManager& Zones,
	int32 CardsPerSeat,
	uint64 BattleId,
	uint64 EventId,
	uint64 BusinessBatchId,
	uint64 CommitSeq,
	int32 FirstActiveSeat,
	uint64& InOutNextFactId)
{
	FHKCardMoveWriteResult Res;
	const FHeroKillOpeningDealResult DealRes = Zones.DealOpeningHands(CardsPerSeat, BusinessBatchId);
	if (!DealRes.bSuccess)
	{
		Res.ErrorReason = DealRes.ErrorReason;
		return Res;
	}

	TArray<int32> DealtIds;
	for (const FHeroKillCardMoveRecord& Rec : DealRes.MoveResult.Records)
	{
		DealtIds.Add(Rec.EntityCardId);
	}

	FHKFactParticipants Parts;
	Parts.ActorSeat = FirstActiveSeat;
	Parts.TurnOwnerSeat = FirstActiveSeat;

	FHKAtomicFactRecord Draft;
	Draft.BattleId = BattleId;
	Draft.RootEventId = EventId;
	Draft.ParentEventId = 0ULL;
	Draft.EventId = EventId;
	Draft.CommitSeq = CommitSeq;
	Draft.FactId = InOutNextFactId++;
	Draft.BusinessBatchId = BusinessBatchId;
	Draft.Moment = EHKAtomicMoment::G03;
	Draft.UnitKind = EHKUnitKind::PerMatch;
	Draft.UnitIndex = 0ULL;
	Draft.Participants = Parts;
	Draft.EntityCardIds = DealtIds;
	Draft.Amount = DealtIds.Num();
	Draft.ReasonTag = TEXT("OpeningDeal");

	FHKAtomicFactRecord Frozen;
	if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, Res.ErrorReason))
	{
		return Res;
	}
	Res.Projections.Add(MoveTemp(Frozen));
	Res.DrawnEntityIds = MoveTemp(DealtIds);
	Res.bSuccess = true;
	return Res;
}
