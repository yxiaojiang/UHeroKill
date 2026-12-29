// 版权与工程归属：HeroKill
// 职责：实现强类型原子事实受检构造器、多点实伤共享投影、三分离匹配与目标解析、观察者零泄密投影及受限测试事实构造。
// 依赖：HKAtomicEventModel.h、HKAtomicCatalog.h 与 UE Core。
// 生命周期边界：纯只读无状态构造与投影逻辑，零副作用、零 UObject。

#include "Kernel/HKAtomicEventModel.h"

FString FHKAtomicFactRecord::ToCanonicalString() const
{
	const FHKAtomicMomentDescriptor* Desc = FHKAtomicCatalog::FindByMoment(Moment);
	const FString CodeStr = (Desc != nullptr)
		? Desc->Code
		: (Moment == EHKAtomicMoment::TestControlledFact
			? FString::Printf(TEXT("TEST_%d"), ControlledTestKind)
			: TEXT("NONE"));
	return FString::Printf(
		TEXT("f=%llu|e=%llu|r=%llu|p=%llu|m=%s|u=%u:%llu|act=%d|aff=%d|src=%d|fin=%d|amt=%d|cnt=%d|limit=%d|skill=%llu"),
		FactId,
		EventId,
		RootEventId,
		ParentEventId,
		*CodeStr,
		static_cast<uint32>(UnitKind),
		UnitIndex,
		Participants.ActorSeat,
		Participants.AffectedSeat,
		Participants.OriginalSourceSeat,
		Participants.FinalDamagedSeat,
		Amount,
		EntityCardIds.Num(), RecoveryHpLimit, SkillSourceId);
}

bool FHKAtomicFactRecord::HasSamePayload(const FHKAtomicFactRecord& Other) const
{
	return BattleId == Other.BattleId && RootEventId == Other.RootEventId && ParentEventId == Other.ParentEventId
		&& EventId == Other.EventId && CommitSeq == Other.CommitSeq && FactId == Other.FactId
		&& LogicalCardId == Other.LogicalCardId && BusinessBatchId == Other.BusinessBatchId
		&& TargetItemId == Other.TargetItemId && RequestSeq == Other.RequestSeq && DamageId == Other.DamageId
		&& Moment == Other.Moment && Family == Other.Family && Category == Other.Category
		&& UnitKind == Other.UnitKind && UnitIndex == Other.UnitIndex
		&& Participants.ActorSeat == Other.Participants.ActorSeat && Participants.ResponderSeat == Other.Participants.ResponderSeat
		&& Participants.AffectedSeat == Other.Participants.AffectedSeat && Participants.OriginalSourceSeat == Other.Participants.OriginalSourceSeat
		&& Participants.FinalDamagedSeat == Other.Participants.FinalDamagedSeat && Participants.TurnOwnerSeat == Other.Participants.TurnOwnerSeat
		&& Participants.TargetItemId == Other.Participants.TargetItemId && Participants.bExplicitSourceless == Other.Participants.bExplicitSourceless
		&& EntityCardIds == Other.EntityCardIds && BackingCardIds == Other.BackingCardIds
		&& FromZone == Other.FromZone && ToZone == Other.ToZone && FromOwnerSeat == Other.FromOwnerSeat && ToOwnerSeat == Other.ToOwnerSeat
		&& SkillSourceId == Other.SkillSourceId && RecoveryHpLimit == Other.RecoveryHpLimit
		&& PrevCount == Other.PrevCount && NewCount == Other.NewCount && Amount == Other.Amount && PointIndices == Other.PointIndices
		&& EffectiveCardId == Other.EffectiveCardId && ReasonTag == Other.ReasonTag
		&& bIsVirtualCard == Other.bIsVirtualCard && bIsImitation == Other.bIsImitation && bIsPublicCard == Other.bIsPublicCard
		&& ControlledTestKind == Other.ControlledTestKind && ControlledIntTag == Other.ControlledIntTag;
}

bool FHKAtomicFactBuilder::TryBuildBusinessFact(
	const FHKAtomicFactRecord& Draft,
	FHKAtomicFactRecord& OutFrozen,
	FString& OutError)
{
	OutError.Reset();
	if (Draft.Moment == EHKAtomicMoment::TestControlledFact)
	{
		OutError = TEXT("业务事实构造入口禁止构造隔离测试事实类别。");
		return false;
	}
	const FHKAtomicMomentDescriptor* Desc = FHKAtomicCatalog::FindByMoment(Draft.Moment);
	if (Desc == nullptr)
	{
		OutError = TEXT("原子事实缺少合法的 164 项业务时刻编号。");
		return false;
	}
	if (Draft.EventId == 0ULL || Draft.FactId == 0ULL)
	{
		OutError = TEXT("原子事实必须具备非零 EventId 与 FactId。");
		return false;
	}
	if (Draft.ParentEventId == Draft.EventId)
	{
		OutError = TEXT("原子事实父事件号不得等于自身事件号，禁止自指环路。");
		return false;
	}

	// 实体牌与底牌去重校验
	TSet<int32> SeenEntities;
	for (int32 CardId : Draft.EntityCardIds)
	{
		if (CardId == FHeroKillEntityCard::InvalidEntityCardId || SeenEntities.Contains(CardId))
		{
			OutError = FString::Printf(TEXT("事实 %s 存在非法或重复实体牌 ID(%d)。"), *Desc->Code, CardId);
			return false;
		}
		SeenEntities.Add(CardId);
	}
	TSet<int32> SeenBacking;
	for (int32 CardId : Draft.BackingCardIds)
	{
		if (CardId == FHeroKillEntityCard::InvalidEntityCardId || SeenBacking.Contains(CardId))
		{
			OutError = FString::Printf(TEXT("事实 %s 存在非法或重复底牌 ID(%d)。"), *Desc->Code, CardId);
			return false;
		}
		SeenBacking.Add(CardId);
	}

	// 攻击/出牌类必须显式来源，不得借座位 0 兜底
	if (Draft.Moment == EHKAtomicMoment::A07 || Draft.Moment == EHKAtomicMoment::A15 || Draft.Moment == EHKAtomicMoment::C03)
	{
		if (Draft.Participants.ActorSeat < 0 || Draft.Participants.bExplicitSourceless)
		{
			OutError = FString::Printf(TEXT("时刻 %s 缺少合法发起者座位，禁止借座位 0 兜底。"), *Desc->Code);
			return false;
		}
	}

	// 伤害类允许显式无源（如手捧雷），但未显式无源时必须给出合法 OriginalSourceSeat
	if (Draft.Moment == EHKAtomicMoment::H01 || Draft.Moment == EHKAtomicMoment::H07)
	{
		if (!Draft.Participants.bExplicitSourceless && Draft.Participants.OriginalSourceSeat < 0)
		{
			OutError = FString::Printf(TEXT("伤害时刻 %s 未声明显式无源且缺少合法来源座位。"), *Desc->Code);
			return false;
		}
		if (Draft.Participants.bExplicitSourceless && Draft.Participants.OriginalSourceSeat != INDEX_NONE)
		{
			OutError = FString::Printf(TEXT("伤害时刻 %s 声明无源时 OriginalSourceSeat 必须为 INDEX_NONE。"), *Desc->Code);
			return false;
		}
		if (Draft.Amount <= 0)
		{
			OutError = FString::Printf(TEXT("伤害时刻 %s 伤害值必须为正整数。"), *Desc->Code);
			return false;
		}
	}

	// 实际回血必须为正差值
	if (Draft.Moment == EHKAtomicMoment::H15 && Draft.Amount <= 0)
	{
		OutError = TEXT("实际回血 H15 的回复量必须大于 0。");
		return false;
	}

	// 移牌源与目的归属一致性校验（公共区必须为 INDEX_NONE，个人区必须为非负合法席位）
	if (Desc->Family == EHKAtomicFamily::M)
	{
		const bool bFromSeatZone = (Draft.FromZone == EHeroKillCardZone::Hand
			|| Draft.FromZone == EHeroKillCardZone::Equipment
			|| Draft.FromZone == EHeroKillCardZone::Judgment);
		const bool bToSeatZone = (Draft.ToZone == EHeroKillCardZone::Hand
			|| Draft.ToZone == EHeroKillCardZone::Equipment
			|| Draft.ToZone == EHeroKillCardZone::Judgment);
		if (bFromSeatZone && Draft.FromOwnerSeat < 0)
		{
			OutError = FString::Printf(TEXT("移牌时刻 %s 源个人区缺少合法原归属座位。"), *Desc->Code);
			return false;
		}
		if (!bFromSeatZone && Draft.FromOwnerSeat != INDEX_NONE)
		{
			OutError = FString::Printf(TEXT("移牌时刻 %s 源公共区不得携带个人归属座位。"), *Desc->Code);
			return false;
		}
		if (bToSeatZone && Draft.ToOwnerSeat < 0)
		{
			OutError = FString::Printf(TEXT("移牌时刻 %s 目的个人区缺少合法目的归属座位。"), *Desc->Code);
			return false;
		}
		if (!bToSeatZone && Draft.ToOwnerSeat != INDEX_NONE)
		{
			OutError = FString::Printf(TEXT("移牌时刻 %s 目的公共区不得携带个人归属座位。"), *Desc->Code);
			return false;
		}
	}
	if (Draft.Moment == EHKAtomicMoment::M07 && !(Draft.PrevCount > 0 && Draft.NewCount == 0))
	{
		OutError = TEXT("空手投影 M07 仅允许在手牌数由正变零时构造。");
		return false;
	}

	OutFrozen = Draft;
	OutFrozen.Family = Desc->Family;
	OutFrozen.Category = Desc->Category;
	OutFrozen.ControlledTestKind = 0;
	OutFrozen.ControlledIntTag = 0;
	OutFrozen.bFrozen = true;
	return true;
}

bool FHKAtomicFactBuilder::TryFreezeBusinessFact(
	const FHKAtomicFactRecord& Draft,
	FHKFrozenAtomicFact& OutFrozen,
	FString& OutError)
{
	FHKAtomicFactRecord Built;
	if (!TryBuildBusinessFact(Draft, Built, OutError))
	{
		OutFrozen = FHKFrozenAtomicFact();
		return false;
	}
	OutFrozen = FHKFrozenAtomicFact(MoveTemp(Built));
	return true;
}

void FHKAtomicFactBuilder::ExpandUnitIndicesForFact(
	const FHKAtomicFactRecord& Fact,
	EHKUnitKind RequestedUnitKind,
	TArray<uint64>& OutUnitIndices)
{
	OutUnitIndices.Reset();
	if (RequestedUnitKind == EHKUnitKind::PerDamagePoint && !Fact.PointIndices.IsEmpty())
	{
		for (int32 PtIdx : Fact.PointIndices)
		{
			OutUnitIndices.Add(static_cast<uint64>(PtIdx));
		}
		return;
	}
	if (RequestedUnitKind == EHKUnitKind::PerEntity && !Fact.EntityCardIds.IsEmpty())
	{
		for (int32 EntityId : Fact.EntityCardIds)
		{
			OutUnitIndices.Add(static_cast<uint64>(EntityId));
		}
		return;
	}
	if (RequestedUnitKind == EHKUnitKind::PerTargetItem && Fact.TargetItemId != 0ULL)
	{
		OutUnitIndices.Add(Fact.TargetItemId);
		return;
	}
	if (RequestedUnitKind == EHKUnitKind::PerDamageEvent && Fact.DamageId != 0ULL)
	{
		OutUnitIndices.Add(Fact.DamageId);
		return;
	}
	if (RequestedUnitKind == EHKUnitKind::PerBatch && Fact.BusinessBatchId != 0ULL)
	{
		OutUnitIndices.Add(Fact.BusinessBatchId);
		return;
	}
	OutUnitIndices.Add(Fact.UnitIndex);
}

bool FHKAtomicFactBuilder::TryBuildMultiPointDamageProjections(
	uint64 BattleId,
	uint64 RootEventId,
	uint64 ParentEventId,
	uint64 EventId,
	uint64 DamageId,
	uint64 BaseFactId,
	const FHKFactParticipants& Participants,
	int32 DamageAmount,
	TArray<FHKAtomicFactRecord>& OutProjections,
	FString& OutError)
{
	OutProjections.Reset();
	OutError.Reset();
	if (DamageId == 0ULL || EventId == 0ULL || BaseFactId == 0ULL || DamageAmount <= 0)
	{
		OutError = TEXT("多点伤害投影缺少合法 DamageId/EventId/BaseFactId 或正伤害值。");
		return false;
	}
	if (Participants.FinalDamagedSeat < 0)
	{
		OutError = TEXT("多点伤害投影缺少最终受伤座位。");
		return false;
	}

	TArray<int32> Points;
	Points.Reserve(DamageAmount);
	for (int32 PointIdx = 0; PointIdx < DamageAmount; ++PointIdx)
	{
		Points.Add(PointIdx);
	}

	auto MakeDamageDraft = [&](EHKAtomicMoment Moment, uint64 FactId) -> FHKAtomicFactRecord
	{
		FHKAtomicFactRecord Rec;
		Rec.BattleId = BattleId;
		Rec.RootEventId = RootEventId;
		Rec.ParentEventId = ParentEventId;
		Rec.EventId = EventId;
		Rec.DamageId = DamageId;
		Rec.FactId = FactId;
		Rec.Moment = Moment;
		Rec.UnitKind = EHKUnitKind::PerDamageEvent;
		Rec.UnitIndex = DamageId;
		Rec.Participants = Participants;
		Rec.Amount = DamageAmount;
		Rec.PointIndices = Points;
		return Rec;
	};

	const EHKAtomicMoment Moments[4] = {
		EHKAtomicMoment::H07,
		EHKAtomicMoment::H08,
		EHKAtomicMoment::H09,
		EHKAtomicMoment::H10
	};
	for (int32 Idx = 0; Idx < 4; ++Idx)
	{
		if (Moments[Idx] == EHKAtomicMoment::H08 && Participants.bExplicitSourceless)
		{
			continue;
		}
		FHKAtomicFactRecord Frozen;
		if (!TryBuildBusinessFact(MakeDamageDraft(Moments[Idx], BaseFactId + static_cast<uint64>(OutProjections.Num())), Frozen, OutError))
		{
			OutProjections.Reset();
			return false;
		}
		OutProjections.Add(MoveTemp(Frozen));
	}
	return true;
}

bool FHKAtomicFactBuilder::DoesOwnerMatchSubscription(
	const FHKFactParticipants& Participants,
	int32 OwnerSeat,
	EHKSubscriptionRelation Relation)
{
	if (OwnerSeat < 0)
	{
		return false;
	}
	switch (Relation)
	{
	case EHKSubscriptionRelation::Actor:
		return Participants.ActorSeat == OwnerSeat;
	case EHKSubscriptionRelation::Responder:
		return Participants.ResponderSeat == OwnerSeat;
	case EHKSubscriptionRelation::Affected:
		return Participants.AffectedSeat == OwnerSeat;
	case EHKSubscriptionRelation::OriginalSource:
		return !Participants.bExplicitSourceless && Participants.OriginalSourceSeat == OwnerSeat;
	case EHKSubscriptionRelation::FinalDamaged:
		return Participants.FinalDamagedSeat == OwnerSeat;
	case EHKSubscriptionRelation::Bystander:
	{
		const bool bIsSource = !Participants.bExplicitSourceless && Participants.OriginalSourceSeat == OwnerSeat;
		const bool bIsDamaged = (Participants.FinalDamagedSeat == OwnerSeat) || (Participants.AffectedSeat == OwnerSeat);
		return !bIsSource && !bIsDamaged;
	}
	case EHKSubscriptionRelation::AnySeat:
		return true;
	default:
		return false;
	}
}

bool FHKAtomicFactBuilder::TryResolveEffectTarget(
	const FHKFactParticipants& Participants,
	int32 OwnerSeat,
	EHKEffectTargetRule Rule,
	int32& OutTargetSeat,
	bool& bOutDeferredSelect)
{
	OutTargetSeat = INDEX_NONE;
	bOutDeferredSelect = false;
	switch (Rule)
	{
	case EHKEffectTargetRule::None:
		return true;
	case EHKEffectTargetRule::Self:
		if (OwnerSeat < 0)
		{
			return false;
		}
		OutTargetSeat = OwnerSeat;
		return true;
	case EHKEffectTargetRule::FactActor:
		if (Participants.ActorSeat < 0)
		{
			return false;
		}
		OutTargetSeat = Participants.ActorSeat;
		return true;
	case EHKEffectTargetRule::FactResponder:
		if (Participants.ResponderSeat < 0)
		{
			return false;
		}
		OutTargetSeat = Participants.ResponderSeat;
		return true;
	case EHKEffectTargetRule::FactAffected:
		if (Participants.AffectedSeat < 0)
		{
			return false;
		}
		OutTargetSeat = Participants.AffectedSeat;
		return true;
	case EHKEffectTargetRule::FactOriginalSource:
		if (Participants.bExplicitSourceless || Participants.OriginalSourceSeat < 0)
		{
			return false;
		}
		OutTargetSeat = Participants.OriginalSourceSeat;
		return true;
	case EHKEffectTargetRule::FactFinalDamaged:
		if (Participants.FinalDamagedSeat < 0)
		{
			return false;
		}
		OutTargetSeat = Participants.FinalDamagedSeat;
		return true;
	case EHKEffectTargetRule::DeferredSelect:
		bOutDeferredSelect = true;
		return true;
	default:
		return false;
	}
}

FHKMaskedFactView FHKAtomicFactBuilder::ProjectForObserver(
	const FHKAtomicFactRecord& Fact,
	int32 ViewerSeat)
{
	FHKMaskedFactView View;
	View.FactId = Fact.FactId;
	View.EventId = Fact.EventId;
	View.Moment = Fact.Moment;
	View.ViewerSeat = ViewerSeat;
	View.CardCount = Fact.EntityCardIds.Num();

	const bool bCanSeeEntities = Fact.bIsPublicCard
		|| (ViewerSeat >= 0 && (ViewerSeat == Fact.FromOwnerSeat || ViewerSeat == Fact.ToOwnerSeat));
	if (bCanSeeEntities)
	{
		View.VisibleEntityCardIds = Fact.EntityCardIds;
	}

	const FHKAtomicMomentDescriptor* Desc = FHKAtomicCatalog::FindByMoment(Fact.Moment);
	const FString CodeStr = (Desc != nullptr) ? Desc->Code : TEXT("FACT");
	View.PublicSummary = FString::Printf(
		TEXT("Moment=%s Actor=%d Affected=%d Count=%d"),
		*CodeStr,
		Fact.Participants.ActorSeat,
		Fact.Participants.AffectedSeat,
		View.CardCount);
	return View;
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKAtomicFactBuilder::TryBuildControlledTestFact(
	const FHKTestPrivilegeToken& Privilege,
	int32 TestKind,
	int32 IntTag,
	uint64 BattleId,
	uint64 RootEventId,
	uint64 ParentEventId,
	uint64 EventId,
	uint64 FactId,
	const FHKFactParticipants& Participants,
	FHKAtomicFactRecord& OutFrozen,
	FString& OutError)
{
	OutError.Reset();
	if (!Privilege.IsGranted())
	{
		OutError = TEXT("缺少受限自动化测试许可，拒绝构造受控测试事实。");
		return false;
	}
	if (TestKind < MinControlledTestKind || TestKind > MaxControlledTestKind)
	{
		OutError = FString::Printf(TEXT("受控测试事实种类号 %d 超出封闭范围 [%d..%d]。"), TestKind, MinControlledTestKind, MaxControlledTestKind);
		return false;
	}
	if (EventId == 0ULL || FactId == 0ULL)
	{
		OutError = TEXT("受控测试事实缺少非零 EventId 或 FactId。");
		return false;
	}
	if (Participants.bExplicitSourceless && Participants.OriginalSourceSeat != INDEX_NONE)
	{
		OutError = TEXT("受控测试事实声明显式无源时 OriginalSourceSeat 必须为 INDEX_NONE。");
		return false;
	}
	if (Participants.ActorSeat < INDEX_NONE || Participants.AffectedSeat < INDEX_NONE
		|| Participants.ResponderSeat < INDEX_NONE || Participants.FinalDamagedSeat < INDEX_NONE)
	{
		OutError = TEXT("受控测试事实包含非法负座位编号。");
		return false;
	}

	FHKAtomicFactRecord Rec;
	Rec.BattleId = BattleId;
	Rec.RootEventId = RootEventId;
	Rec.ParentEventId = ParentEventId;
	Rec.EventId = EventId;
	Rec.FactId = FactId;
	Rec.Moment = EHKAtomicMoment::TestControlledFact;
	Rec.Family = EHKAtomicFamily::None;
	Rec.Category = EHKAtomicCategory::After;
	Rec.UnitKind = EHKUnitKind::PerOpportunity;
	Rec.UnitIndex = FactId;
	Rec.Participants = Participants;
	Rec.ControlledTestKind = TestKind;
	Rec.ControlledIntTag = IntTag;
	Rec.bFrozen = true;
	OutFrozen = MoveTemp(Rec);
	return true;
}
#endif
