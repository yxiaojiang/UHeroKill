// 版权与工程归属：HeroKill
// 职责：实现有效花色与有效颜色的纯值派生逻辑。
// 依赖：HKEffectiveSuit.h。
// 生命周期边界：纯函数，零状态、零副作用。

#include "Kernel/HKEffectiveSuit.h"

EHeroKillCardSuit FHKEffectiveSuitResolver::ResolveEffectiveSuit(
	EHeroKillCardSuit RawSuit,
	int32 OwnerSeat,
	const TArray<FHKEffectiveSuitRule>& Rules)
{
	if (RawSuit == EHeroKillCardSuit::None)
	{
		return EHeroKillCardSuit::None;
	}

	const FHKEffectiveSuitRule* BestRule = nullptr;
	for (const FHKEffectiveSuitRule& Rule : Rules)
	{
		if (Rule.ToSuit == EHeroKillCardSuit::None)
		{
			continue;
		}
		if (Rule.OwnerSeat != INDEX_NONE && Rule.OwnerSeat != OwnerSeat)
		{
			continue;
		}
		if (Rule.FromSuit != EHeroKillCardSuit::None && Rule.FromSuit != RawSuit)
		{
			continue;
		}
		if (!BestRule
			|| Rule.Priority > BestRule->Priority
			|| (Rule.Priority == BestRule->Priority && Rule.StableRuleKey < BestRule->StableRuleKey))
		{
			BestRule = &Rule;
		}
	}

	return BestRule ? BestRule->ToSuit : RawSuit;
}

EHeroKillCardColor FHKEffectiveSuitResolver::ResolveEffectiveColor(EHeroKillCardSuit EffectiveSuit)
{
	switch (EffectiveSuit)
	{
	case EHeroKillCardSuit::Heart:
	case EHeroKillCardSuit::Diamond:
		return EHeroKillCardColor::Red;
	case EHeroKillCardSuit::Spade:
	case EHeroKillCardSuit::Club:
		return EHeroKillCardColor::Black;
	default:
		return EHeroKillCardColor::None;
	}
}

EHeroKillCardColor FHKEffectiveSuitResolver::ResolveEffectiveColorForSeat(
	EHeroKillCardSuit RawSuit,
	int32 OwnerSeat,
	const TArray<FHKEffectiveSuitRule>& Rules)
{
	return ResolveEffectiveColor(ResolveEffectiveSuit(RawSuit, OwnerSeat, Rules));
}
