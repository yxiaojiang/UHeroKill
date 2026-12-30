// 版权与工程归属：HeroKill
// 职责：实现 FHKCardMoveWritePoint 的摸牌写点 CommitDraw 及其受检事实投影（D05～D08、M03/04/06/11/12/18）。
// 依赖：HKCardMoveWritePoint.h 与 UE Core。
// 生命周期边界：纯 C++ 写点逻辑，所有牌区变动严格经 FHeroKillCardZoneManager 唯一入口，零 UObject、零浮点、零 I/O。

#include "Kernel/HKCardMoveWritePoint.h"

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

	// 普通入手严格排在真实移牌与 M11→M12→M06 之后发布 D05（含双空零张批）。
	if (!bToSettlement)
	{
		EmitDrawFact(EHKAtomicMoment::D05, EHKUnitKind::PerBatch, Input.BusinessBatchId, [&](FHKAtomicFactRecord& F)
		{
			F.EntityCardIds = RawDraw.DrawnEntityIds;
			F.Amount = RawDraw.DrawnEntityIds.Num();
			F.ToZone = EHeroKillCardZone::Hand;
			F.ToOwnerSeat = TargetSeat;
		});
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
