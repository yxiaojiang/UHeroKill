// 版权与工程归属：HeroKill
// 职责：实现 FHKPrecheckService 的 2～7 席存活环形距离、模拟移出装备后的攻击范围/虎符重算、M01 拟移牌校验与 C01 0..N 支付前只读预检。
// 依赖：HKPrecheckService.h 与 UE Core。
// 生命周期边界：纯只读无状态函数实现，零状态写入、零 UObject、零浮点、零 I/O。

#include "Kernel/HKPrecheckService.h"

namespace HKPrecheckInternal
{
	const FHKCardEquipRuleInfo* FindEquipRule(
		const FHeroKillCardZoneManager& Zones,
		const TMap<FString, FHKCardEquipRuleInfo>& EquipRulesByCardId,
		int32 EntityCardId)
	{
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityCardId);
		if (Card == nullptr)
		{
			return nullptr;
		}
		return EquipRulesByCardId.Find(Card->CardId);
	}
}

int32 FHKPrecheckService::ComputeBaseAliveRingDistance(
	const TArray<FHeroKillPlayerState>& Players,
	int32 FromSeat,
	int32 ToSeat)
{
	if (!Players.IsValidIndex(FromSeat) || !Players.IsValidIndex(ToSeat))
	{
		return INDEX_NONE;
	}
	if (!Players[FromSeat].bAlive || !Players[ToSeat].bAlive)
	{
		return INDEX_NONE;
	}
	if (FromSeat == ToSeat)
	{
		return 0;
	}

	TArray<int32> AliveOrder;
	AliveOrder.Reserve(Players.Num());
	int32 FromIdx = INDEX_NONE;
	int32 ToIdx = INDEX_NONE;
	for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
	{
		if (Players[Seat].bAlive)
		{
			if (Seat == FromSeat) FromIdx = AliveOrder.Num();
			if (Seat == ToSeat) ToIdx = AliveOrder.Num();
			AliveOrder.Add(Seat);
		}
	}
	if (FromIdx == INDEX_NONE || ToIdx == INDEX_NONE || AliveOrder.Num() < 2)
	{
		return INDEX_NONE;
	}

	const int32 N = AliveOrder.Num();
	const int32 Diff = FMath::Abs(ToIdx - FromIdx);
	return FMath::Min(Diff, N - Diff);
}

int32 FHKPrecheckService::ComputeEffectiveDistance(
	const TArray<FHeroKillPlayerState>& Players,
	const FHeroKillCardZoneManager& Zones,
	const TMap<FString, FHKCardEquipRuleInfo>& EquipRulesByCardId,
	int32 FromSeat,
	int32 ToSeat,
	const TSet<int32>& ExcludedCardIds, int32 AuraDelta)
{
	const int32 BaseDist = ComputeBaseAliveRingDistance(Players, FromSeat, ToSeat);
	if (BaseDist == INDEX_NONE || BaseDist == 0)
	{
		return BaseDist;
	}

	int32 Delta = AuraDelta;
	const int32 OffHorseId = Zones.GetEquipmentCardInSlot(FromSeat, EHeroKillEquipmentSlot::OffensiveHorse);
	if (OffHorseId != FHeroKillEntityCard::InvalidEntityCardId && !ExcludedCardIds.Contains(OffHorseId))
	{
		if (const FHKCardEquipRuleInfo* Rule = HKPrecheckInternal::FindEquipRule(Zones, EquipRulesByCardId, OffHorseId))
		{
			Delta += Rule->OffensiveDistanceDelta;
		}
	}

	const int32 DefHorseId = Zones.GetEquipmentCardInSlot(ToSeat, EHeroKillEquipmentSlot::DefensiveHorse);
	if (DefHorseId != FHeroKillEntityCard::InvalidEntityCardId && !ExcludedCardIds.Contains(DefHorseId))
	{
		if (const FHKCardEquipRuleInfo* Rule = HKPrecheckInternal::FindEquipRule(Zones, EquipRulesByCardId, DefHorseId))
		{
			Delta += Rule->DefensiveDistanceDelta;
		}
	}

	return FMath::Max(1, BaseDist + Delta);
}

void FHKPrecheckService::QueryAttackRangeAndStrikeQuota(
	const FHeroKillCardZoneManager& Zones,
	const TMap<FString, FHKCardEquipRuleInfo>& EquipRulesByCardId,
	int32 Seat,
	const TSet<int32>& ExcludedCardIds,
	int32 BaseStrikeLimit,
	int32 StrikesUsedThisTurn,
	int32& OutAttackRange,
	bool& bOutUnlimitedStrike,
	int32& OutRemainingQuota)
{
	OutAttackRange = 1;
	bOutUnlimitedStrike = false;

	const TArray<int32> Equips = Zones.GetAllEquipmentCards(Seat);
	for (const int32 EquipId : Equips)
	{
		if (ExcludedCardIds.Contains(EquipId))
		{
			continue;
		}
		if (const FHKCardEquipRuleInfo* Rule = HKPrecheckInternal::FindEquipRule(Zones, EquipRulesByCardId, EquipId))
		{
			if (Rule->Slot == EHeroKillEquipmentSlot::Weapon && Rule->AttackRange > 0)
			{
				OutAttackRange = Rule->AttackRange;
			}
			if (Rule->bGrantsUnlimitedStrike)
			{
				bOutUnlimitedStrike = true;
			}
		}
	}

	if (bOutUnlimitedStrike)
	{
		OutRemainingQuota = TNumericLimits<int32>::Max();
	}
	else
	{
		OutRemainingQuota = FMath::Max(0, BaseStrikeLimit - StrikesUsedThisTurn);
	}
}

bool FHKPrecheckService::ValidateMoveBatch(
	const FHeroKillCardZoneManager& Zones,
	const FHeroKillCardMoveBatchRequest& Request,
	FString& OutError)
{
	OutError.Reset();
	if (Request.Items.IsEmpty())
	{
		OutError = TEXT("拟移牌批次不能为空。");
		return false;
	}

	TSet<int32> SeenEntityIds;
	TMap<TPair<int32, EHeroKillEquipmentSlot>, int32> IncomingEquipSlots;
	TSet<TPair<int32, EHeroKillEquipmentSlot>> VacatedEquipSlots;

	for (const FHeroKillCardMoveItem& Item : Request.Items)
	{
		if (Item.EntityCardId == FHeroKillEntityCard::InvalidEntityCardId || SeenEntityIds.Contains(Item.EntityCardId))
		{
			OutError = FString::Printf(TEXT("拟移牌批次包含非法或重复实体牌 ID(%d)。"), Item.EntityCardId);
			return false;
		}
		SeenEntityIds.Add(Item.EntityCardId);

		const FHeroKillEntityCard* Card = Zones.FindEntityCard(Item.EntityCardId);
		if (Card == nullptr)
		{
			OutError = FString::Printf(TEXT("实体牌 ID(%d) 不存在于当前对局牌区。"), Item.EntityCardId);
			return false;
		}
		if (!Item.FromLocation.Validate(Zones.GetSeatCount(), OutError))
		{
			return false;
		}
		if (!Item.ToLocation.Validate(Zones.GetSeatCount(), OutError))
		{
			return false;
		}
		if (Item.TargetInsertIndex < INDEX_NONE)
		{
			OutError = FString::Printf(TEXT("实体牌 ID(%d) 插入下标(%d)非法。"), Item.EntityCardId, Item.TargetInsertIndex);
			return false;
		}
		if (!(Card->Location == Item.FromLocation))
		{
			OutError = FString::Printf(TEXT("实体牌 ID(%d) 声明源位置与当前真实位置不匹配。"), Item.EntityCardId);
			return false;
		}
		if (Item.FromLocation == Item.ToLocation)
		{
			OutError = FString::Printf(TEXT("实体牌 ID(%d) 源位置与目标位置相同，禁止原地无效移牌。"), Item.EntityCardId);
			return false;
		}
		if (Item.FromLocation.Zone == EHeroKillCardZone::Equipment)
		{
			VacatedEquipSlots.Add(TPair<int32, EHeroKillEquipmentSlot>(Item.FromLocation.OwnerSeat, Item.FromLocation.EquipmentSlot));
		}
		if (Item.ToLocation.Zone == EHeroKillCardZone::Equipment)
		{
			const TPair<int32, EHeroKillEquipmentSlot> SlotKey(Item.ToLocation.OwnerSeat, Item.ToLocation.EquipmentSlot);
			if (IncomingEquipSlots.Contains(SlotKey))
			{
				OutError = TEXT("单批次禁止将两张装备同时移入同一装备子槽。");
				return false;
			}
			IncomingEquipSlots.Add(SlotKey, Item.EntityCardId);
		}
	}

	for (const auto& Pair : IncomingEquipSlots)
	{
		const int32 Existing = Zones.GetEquipmentCardInSlot(Pair.Key.Key, Pair.Key.Value);
		if (Existing != FHeroKillEntityCard::InvalidEntityCardId && !VacatedEquipSlots.Contains(Pair.Key))
		{
			OutError = TEXT("目标装备子槽已有装备且未在同批次移出，拒绝覆盖。");
			return false;
		}
	}
	return true;
}

FHKPaymentPrecheckResult FHKPrecheckService::CheckUseEligibility(
	const TArray<FHeroKillPlayerState>& Players,
	const FHeroKillCardZoneManager& Zones,
	const TMap<FString, FHKCardEquipRuleInfo>& EquipRulesByCardId,
	const FHKPaymentPrecheckInput& Input)
{
	FHKPaymentPrecheckResult Res;
	if (!Players.IsValidIndex(Input.ActorSeat) || !Players[Input.ActorSeat].bAlive)
	{
		Res.RejectReason = TEXT("行动席位非法或已阵亡。");
		return Res;
	}

	// 零底牌必须携带可核验的合法来源（不等同主动放弃）
	Res.bIsZeroBacking = Input.BackingCardIds.IsEmpty();
	if (Res.bIsZeroBacking && Input.SourceKey.IsEmpty())
	{
		Res.RejectReason = TEXT("零底牌动作缺少合法来源标识，不得等同放弃。");
		return Res;
	}
	if (Res.bIsZeroBacking && !Input.AllowedZeroBackingSourceKeys.Contains(Input.SourceKey))
	{
		Res.RejectReason = TEXT("零底牌来源不存在、不属于行动席、已禁用或不允许零底牌。");
		return Res;
	}

	// 校验底牌与费用牌均存在、归属行动席、区域合法且全局互异
	TSet<int32> SimulatedRemoved;
	auto ValidateCardList = [&](const TArray<int32>& CardIds, bool bIsCostList) -> bool
	{
		for (const int32 CardId : CardIds)
		{
			if (CardId == FHeroKillEntityCard::InvalidEntityCardId || SimulatedRemoved.Contains(CardId))
			{
				Res.RejectReason = FString::Printf(TEXT("底牌或费用牌包含非法或重复实体 ID(%d)。"), CardId);
				return false;
			}
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardId);
			if (Card == nullptr || Card->Location.OwnerSeat != Input.ActorSeat)
			{
				Res.RejectReason = FString::Printf(TEXT("实体牌 ID(%d) 不存在或不属于当前行动席。"), CardId);
				return false;
			}
			const bool bZoneOk = (Card->Location.Zone == EHeroKillCardZone::Hand)
				|| (Input.bAllowEquipmentZone && Card->Location.Zone == EHeroKillCardZone::Equipment);
			if (!bZoneOk)
			{
				Res.RejectReason = FString::Printf(TEXT("实体牌 ID(%d) 所在区域不允许作为本次底牌或费用。"), CardId);
				return false;
			}
			if (bIsCostList && Input.TriggeringEquipEntityId != FHeroKillEntityCard::InvalidEntityCardId
				&& CardId == Input.TriggeringEquipEntityId)
			{
				if (const FHKCardEquipRuleInfo* Rule = EquipRulesByCardId.Find(Card->CardId))
				{
					if (Rule->bForbidDiscardSelf)
					{
						Res.RejectReason = TEXT("该装备禁止弃置自身作为发动费用。");
						return false;
					}
				}
			}
			SimulatedRemoved.Add(CardId);
		}
		return true;
	};

	if (!ValidateCardList(Input.BackingCardIds, false) || !ValidateCardList(Input.CostCardIds, true))
	{
		return Res;
	}

	// 在模拟排除拟移走手牌与装备后的临时视图中，重算剩余攻击范围与虎符无限杀次数
	QueryAttackRangeAndStrikeQuota(
		Zones,
		EquipRulesByCardId,
		Input.ActorSeat,
		SimulatedRemoved,
		Input.BaseStrikeLimit,
		Input.StrikesUsedThisTurn,
		Res.EffectiveAttackRange,
		Res.bHasUnlimitedStrikeAfterPay,
		Res.RemainingStrikeQuota);
	Res.EffectiveAttackRange = FMath::Max(1, Res.EffectiveAttackRange + Input.ExtraAttackRange);

	if (Input.bIsStrikeIntent && Input.bIsPlayPhase && Res.RemainingStrikeQuota <= 0)
	{
		Res.RejectReason = TEXT("支付后失去无限出杀许可或本回合出杀次数已用尽，拒绝提交。");
		return Res;
	}

	// 校验目标人数、去重、存活性以及支付后距离/攻击范围
	if (Input.TargetSeats.Num() < Input.MinTargets || Input.TargetSeats.Num() > Input.MaxTargets)
	{
		Res.RejectReason = TEXT("目标数量不满足当前牌/技能要求。");
		return Res;
	}
	TSet<int32> SeenTargets;
	for (const int32 TargetSeat : Input.TargetSeats)
	{
		if (!Players.IsValidIndex(TargetSeat) || !Players[TargetSeat].bAlive || SeenTargets.Contains(TargetSeat))
		{
			Res.RejectReason = TEXT("目标席位非法、已阵亡或重复指定。");
			return Res;
		}
		SeenTargets.Add(TargetSeat);

		const int32 Dist = ComputeEffectiveDistance(
			Players, Zones, EquipRulesByCardId, Input.ActorSeat, TargetSeat, SimulatedRemoved,
			Input.OffensiveAura + Input.DefensiveAuras.FindRef(TargetSeat));
		Res.ComputedTargetDistances.Add(Dist);

		if (Input.bRequireAttackRange && (TargetSeat == Input.ActorSeat || Dist > Res.EffectiveAttackRange))
		{
			Res.RejectReason = TEXT("支付移出装备后目标超出剩余攻击范围，拒绝提交。");
			return Res;
		}
		if (Input.bRequireDistance && (TargetSeat == Input.ActorSeat || Dist > FMath::Max(1, Input.MaxAllowedDistance + Input.ExtraDistanceAllowance)))
		{
			Res.RejectReason = TEXT("支付移出装备后目标超出有效距离限制，拒绝提交。");
			return Res;
		}
	}

	Res.bValid = true;
	return Res;
}
