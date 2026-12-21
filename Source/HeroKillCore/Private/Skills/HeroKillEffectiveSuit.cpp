// 版权与工程归属：HeroKill
// 职责：实现按持有者改写有效花色，不改实体牌原始牌面。
// 依赖：HeroKillEffectiveSuit.h、HeroKillBattle.h。
// 生命周期边界：只读。

#include "Skills/HeroKillEffectiveSuit.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillRuntimeCards.h"

EHeroKillCardSuit FHeroKillEffectiveSuit::ResolveSuit(const FHeroKillBattle& Battle, int32 HolderSeat, const FHeroKillEntityCard& Card)
{
	EHeroKillCardSuit Suit = Card.Suit;
	const FHeroKillPlayerState* Player = Battle.FindPlayer(HolderSeat);
	if (Player == nullptr || !Player->bAlive)
	{
		return Suit;
	}

	for (const FHeroKillSkillInstance& Instance : Battle.GetSkillRegistry().GetAllInstances())
	{
		if (Instance.OwnerSeat != HolderSeat)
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
			if (Effect.HandlerId != TEXT("EFF_AURA_EFFECTIVE_SUIT"))
			{
				continue;
			}
			FString FromSuit;
			FString ToSuit;
			const FHeroKillEffectParamValue* FromParam = Effect.Params.Find(TEXT("FromSuit"));
			const FHeroKillEffectParamValue* ToParam = Effect.Params.Find(TEXT("ToSuit"));
			if (FromParam == nullptr || ToParam == nullptr
				|| !FromParam->TryGetString(FromSuit) || !ToParam->TryGetString(ToSuit))
			{
				continue;
			}
			if (FromSuit == TEXT("Spade") && Suit == EHeroKillCardSuit::Spade && ToSuit == TEXT("Heart"))
			{
				Suit = EHeroKillCardSuit::Heart;
			}
		}
	}
	return Suit;
}

EHeroKillCardColor FHeroKillEffectiveSuit::ResolveColor(const FHeroKillBattle& Battle, int32 HolderSeat, const FHeroKillEntityCard& Card)
{
	return FHeroKillCardAttributeRules::DeriveColorFromSuit(ResolveSuit(Battle, HolderSeat, Card));
}
