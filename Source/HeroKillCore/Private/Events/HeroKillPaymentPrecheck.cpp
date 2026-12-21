// 版权与工程归属：HeroKill
// 职责：实现支付前模拟移出后的距离、攻击范围、出杀次数与禁弃自身校验。
// 依赖：HeroKillPaymentPrecheck.h、HeroKillBattle.h、HeroKillEquipmentPlay.h、HeroKillSkillAuras.h。
// 生命周期边界：只读；失败零变更。

#include "Events/HeroKillPaymentPrecheck.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Rules/HeroKillCombatRules.h"
#include "Skills/HeroKillSkillAuras.h"

namespace HeroKillPaymentPrecheckInternal
{
	bool CardOwnedByActor(const FHeroKillBattle& Battle, int32 ActorSeat, int32 CardId, FString& OutError)
	{
		const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(CardId);
		if (Card == nullptr)
		{
			OutError = TEXT("拟支付的实体牌不存在");
			return false;
		}
		const bool bInHand = Card->Location == FHeroKillCardLocation::MakeHand(ActorSeat);
		const bool bInEquip = Card->Location.Zone == EHeroKillCardZone::Equipment && Card->Location.OwnerSeat == ActorSeat;
		if (!bInHand && !bInEquip)
		{
			OutError = TEXT("拟支付的牌不在行动方手牌区或装备区");
			return false;
		}
		return true;
	}

	bool WeaponHasUnlimitedStrike(const FHeroKillBattle& Battle, int32 Seat, const TArray<int32>& Ignored)
	{
		const int32 WeaponId = Battle.GetZones().GetEquipmentCardInSlot(Seat, EHeroKillEquipmentSlot::Weapon);
		if (WeaponId == FHeroKillEntityCard::InvalidEntityCardId || Ignored.Contains(WeaponId))
		{
			return false;
		}
		const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(WeaponId);
		const FHeroKillCardDefinition* Def = Card ? Battle.FindCardDefinition(Card->CardId) : nullptr;
		if (Def == nullptr)
		{
			return false;
		}
		for (const FHeroKillEffectSpec& Effect : Def->Effects)
		{
			if (Effect.HandlerId == TEXT("EFF_STAT_UNLIMITED_STRIKE"))
			{
				return true;
			}
		}
		return false;
	}
}

bool FHeroKillPaymentPrecheck::ForbidsDiscardSelf(const FHeroKillBattle& Battle, int32 EntityCardId)
{
	const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(EntityCardId);
	const FHeroKillCardDefinition* Def = Card ? Battle.FindCardDefinition(Card->CardId) : nullptr;
	if (Def == nullptr)
	{
		return false;
	}
	for (const FHeroKillEffectSpec& Effect : Def->Effects)
	{
		if (Effect.HandlerId == TEXT("EFF_STAT_FORBID_DISCARD_SELF"))
		{
			return true;
		}
	}
	return false;
}

bool FHeroKillPaymentPrecheck::HasUnlimitedStrike(const FHeroKillBattle& Battle, int32 Seat, const TArray<int32>& IgnoredEquipmentIds)
{
	if (HeroKillPaymentPrecheckInternal::WeaponHasUnlimitedStrike(Battle, Seat, IgnoredEquipmentIds))
	{
		return true;
	}
	for (const FHeroKillSkillInstance& Instance : Battle.GetSkillRegistry().GetAllInstances())
	{
		if (Instance.OwnerSeat != Seat)
		{
			continue;
		}
		if (IgnoredEquipmentIds.Contains(Instance.BoundEntityCardId) && Instance.BoundEntityCardId != 0)
		{
			continue;
		}
		if (!Battle.GetSkillRegistry().IsInstanceAnchoredAndEnabled(Battle, Instance))
		{
			continue;
		}
		const FHeroKillSkillDefinition* Def = Battle.FindSkillDefinition(Instance.DefId);
		if (Def == nullptr || !Def->bEnabled)
		{
			continue;
		}
		for (const FHeroKillEffectSpec& Effect : Def->Effects)
		{
			if (Effect.HandlerId == TEXT("EFF_AURA_UNLIMITED_STRIKE"))
			{
				return true;
			}
		}
	}
	return false;
}

bool FHeroKillPaymentPrecheck::Validate(const FHeroKillBattle& Battle, const FHeroKillSimulatedPayment& Payment, FString& OutError)
{
	if (!Battle.IsValidSeat(Payment.ActorSeat))
	{
		OutError = TEXT("支付座位非法");
		return false;
	}

	TSet<int32> Seen;
	TArray<int32> IgnoredEquipment;
	for (const int32 CardId : Payment.CardIds)
	{
		bool bDup = false;
		Seen.Add(CardId, &bDup);
		if (bDup)
		{
			OutError = TEXT("支付牌列表包含重复实体牌");
			return false;
		}
		if (!HeroKillPaymentPrecheckInternal::CardOwnedByActor(Battle, Payment.ActorSeat, CardId, OutError))
		{
			return false;
		}
		const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(CardId);
		if (Card != nullptr && Card->Location.Zone == EHeroKillCardZone::Equipment)
		{
			IgnoredEquipment.Add(CardId);
		}
		if (ForbidsDiscardSelf(Battle, CardId) && Payment.UsageMode == EHeroKillUsageMode::Cost)
		{
			OutError = TEXT("该装备禁止将自身充抵费用");
			return false;
		}
	}

	if (Payment.TreatedAsCardId.IsEmpty())
	{
		OutError.Reset();
		return true;
	}

	const FHeroKillCardDefinition* Treated = Battle.FindCardDefinition(Payment.TreatedAsCardId);
	if (Treated == nullptr || !Treated->bEnabled)
	{
		OutError = TEXT("视为牌定义缺失或未启用");
		return false;
	}

	const bool bIsStrike = Treated->Effects.Num() > 0 && Treated->Effects[0].HandlerId == TEXT("EFF_DEAL_DAMAGE");
	if (bIsStrike && Payment.bCountsAsActiveStrike)
	{
		const bool bUnlimited = HasUnlimitedStrike(Battle, Payment.ActorSeat, IgnoredEquipment);
		int32 Limit = Treated->LimitPerTurn;
		if (!bUnlimited)
		{
			Limit = FHeroKillSkillAuras::ResolveEffectiveStrikeLimitIgnoring(
				Battle, Payment.ActorSeat, Limit, IgnoredEquipment);
			if (Limit > 0 && Battle.GetStrikeUsesThisTurn() >= Limit)
			{
				OutError = TEXT("模拟移出后已失去无限出杀，且本回合已用次数达到上限");
				return false;
			}
		}

		if (Payment.TargetSeats.Num() < Treated->MinTargets || (Treated->MaxTargets > 0 && Payment.TargetSeats.Num() > Treated->MaxTargets))
		{
			OutError = TEXT("模拟支付后目标数量不合法");
			return false;
		}
		for (const int32 TargetSeat : Payment.TargetSeats)
		{
			const FHeroKillPlayerState* Target = Battle.FindPlayer(TargetSeat);
			if (Target == nullptr || !Target->bAlive || TargetSeat == Payment.ActorSeat)
			{
				OutError = TEXT("模拟支付后目标不存在、已死亡或为自身");
				return false;
			}
			FHeroKillDistanceInput Distance = FHeroKillEquipmentPlay::GetDistanceIgnoring(
				Battle, Payment.ActorSeat, TargetSeat, IgnoredEquipment);
			if (Payment.AttackRangeDelta != 0)
			{
				Distance.AttackRange = static_cast<int32>(FMath::Clamp<int64>(
					static_cast<int64>(Distance.AttackRange) + Payment.AttackRangeDelta, 1, MAX_int32));
			}
			if (!FHeroKillCombatRules::IsWithinAttackRange(Distance))
			{
				OutError = TEXT("模拟支付后目标超出攻击距离");
				return false;
			}
		}
	}

	OutError.Reset();
	return true;
}
