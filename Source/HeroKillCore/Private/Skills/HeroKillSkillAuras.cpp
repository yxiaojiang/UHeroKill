// 版权与工程归属：HeroKill
// 职责：实现被动光环持续修正的实时汇总（距离、攻击范围、手牌上限、出牌次数与增减伤），无任何状态缓存。
// 依赖：HeroKillSkillAuras.h、HeroKillBattle.h、HeroKillSkillRegistry.h。
// 生命周期边界：全程只读，禁用/离区后立即不再计入，恢复后重新计入一次。

#include "Skills/HeroKillSkillAuras.h"

#include "Battle/HeroKillBattle.h"

namespace HeroKillSkillAurasInternal
{
	/** 从效果参数读取可选整数增量；未配置时返回 0。 */
	int32 ReadOptionalIntParam(const FHeroKillEffectSpec& Effect, const TCHAR* Key)
	{
		int32 Value = 0;
		if (const FHeroKillEffectParamValue* Param = Effect.Params.Find(Key))
		{
			Param->TryGetInt(Value);
		}
		return Value;
	}
}

FHeroKillSkillAuraSummary FHeroKillSkillAuras::DeriveSeatAura(const FHeroKillBattle& Battle, int32 Seat, int32 IgnoredEquipmentId)
{
	TArray<int32> Ignored;
	if (IgnoredEquipmentId != 0)
	{
		Ignored.Add(IgnoredEquipmentId);
	}
	return DeriveSeatAuraIgnoring(Battle, Seat, Ignored);
}

FHeroKillSkillAuraSummary FHeroKillSkillAuras::DeriveSeatAuraIgnoring(
	const FHeroKillBattle& Battle,
	int32 Seat,
	const TArray<int32>& IgnoredEquipmentIds)
{
	using namespace HeroKillSkillAurasInternal;

	FHeroKillSkillAuraSummary Summary;
	const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
	if (Player == nullptr || !Player->bAlive)
	{
		return Summary;
	}

	// 实时遍历技能注册表，仅汇总属于该座位、未禁用、来源在位且定义为启用 Passive 模式的实例。
	for (const FHeroKillSkillInstance& Instance : Battle.GetSkillRegistry().GetAllInstances())
	{
		if (Instance.OwnerSeat != Seat)
		{
			continue;
		}
		if (Instance.BoundEntityCardId != 0 && IgnoredEquipmentIds.Contains(Instance.BoundEntityCardId))
		{
			continue;
		}
		if (!Battle.GetSkillRegistry().IsInstanceAnchoredAndEnabled(Battle, Instance, 0))
		{
			continue;
		}
		const FHeroKillSkillDefinition* Def = Battle.FindSkillDefinition(Instance.DefId);
		if (Def == nullptr || !Def->bEnabled || Def->TriggerMode != EHeroKillSkillTriggerMode::Passive)
		{
			continue;
		}

		for (const FHeroKillEffectSpec& Effect : Def->Effects)
		{
			if (Effect.HandlerId == TEXT("EFF_AURA_ATTACK_RANGE"))
			{
				Summary.AttackRangeDelta += ReadOptionalIntParam(Effect, TEXT("AttackRangeDelta"));
			}
			else if (Effect.HandlerId == TEXT("EFF_AURA_DISTANCE_OFFSET"))
			{
				Summary.OffensiveDistanceDelta += ReadOptionalIntParam(Effect, TEXT("OffensiveDelta"));
				Summary.DefensiveDistanceDelta += ReadOptionalIntParam(Effect, TEXT("DefensiveDelta"));
			}
			else if (Effect.HandlerId == TEXT("EFF_AURA_HAND_LIMIT"))
			{
				Summary.HandLimitDelta += ReadOptionalIntParam(Effect, TEXT("HandLimitDelta"));
			}
			else if (Effect.HandlerId == TEXT("EFF_AURA_STRIKE_LIMIT"))
			{
				Summary.StrikeLimitDelta += ReadOptionalIntParam(Effect, TEXT("StrikeLimitDelta"));
			}
			else if (Effect.HandlerId == TEXT("EFF_AURA_IGNORE_ARMOR"))
			{
				Summary.bIgnoreArmor = true;
			}
			else if (Effect.HandlerId == TEXT("EFF_AURA_DAMAGE_MOD"))
			{
				Summary.DealDamageDelta += ReadOptionalIntParam(Effect, TEXT("DealDamageDelta"));
				Summary.TakeDamageDelta += ReadOptionalIntParam(Effect, TEXT("TakeDamageDelta"));
			}
			else if (Effect.HandlerId == TEXT("EFF_AURA_UNLIMITED_STRIKE"))
			{
				Summary.bUnlimitedStrike = true;
			}
		}
	}

	return Summary;
}

int32 FHeroKillSkillAuras::ResolveEffectiveStrikeLimit(const FHeroKillBattle& Battle, int32 Seat, int32 BaseLimitPerTurn)
{
	return ResolveEffectiveStrikeLimitIgnoring(Battle, Seat, BaseLimitPerTurn, TArray<int32>());
}

int32 FHeroKillSkillAuras::ResolveEffectiveStrikeLimitIgnoring(
	const FHeroKillBattle& Battle,
	int32 Seat,
	int32 BaseLimitPerTurn,
	const TArray<int32>& IgnoredEquipmentIds)
{
	if (BaseLimitPerTurn <= 0)
	{
		return 0;
	}
	const FHeroKillSkillAuraSummary Aura = DeriveSeatAuraIgnoring(Battle, Seat, IgnoredEquipmentIds);
	if (Aura.bUnlimitedStrike)
	{
		return 0;
	}
	const int32 WeaponId = Battle.GetZones().GetEquipmentCardInSlot(Seat, EHeroKillEquipmentSlot::Weapon);
	if (WeaponId != FHeroKillEntityCard::InvalidEntityCardId && !IgnoredEquipmentIds.Contains(WeaponId))
	{
		const FHeroKillEntityCard* Weapon = Battle.GetZones().FindEntityCard(WeaponId);
		const FHeroKillCardDefinition* WeaponDef = Weapon ? Battle.FindCardDefinition(Weapon->CardId) : nullptr;
		if (WeaponDef != nullptr)
		{
			for (const FHeroKillEffectSpec& Effect : WeaponDef->Effects)
			{
				if (Effect.HandlerId == TEXT("EFF_STAT_UNLIMITED_STRIKE"))
				{
					return 0;
				}
			}
		}
	}
	return FMath::Max(1, BaseLimitPerTurn + Aura.StrikeLimitDelta);
}
