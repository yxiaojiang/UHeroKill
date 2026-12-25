// 版权与工程归属：HeroKill
// 职责：声明有效花色与有效颜色的纯值派生规则，供判定、拼点、攻心、出杀及锦囊结算统一调用，不修改实体牌原始牌面。
// 依赖：仅依赖 UE Core 与 HeroKillCardTypes.h。零 UObject、零浮点、零 I/O。
// 生命周期边界：纯函数与值结构体，不持有任何对局状态。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"

/**
 * 席位有效花色改写规则（如红颜将黑桃视为红桃，支持按原花色精确映射，不改实体牌原值）。
 */
struct HEROKILLCORE_API FHKEffectiveSuitRule
{
	/** 规则归属席位（INDEX_NONE 表示全局规则）。 */
	int32 OwnerSeat = INDEX_NONE;

	/** 来源实例号（0 表示静态规则，>0 时与来源生命周期联动）。 */
	uint64 SourceInstanceId = 0ULL;

	/** 匹配的原始花色（None 表示匹配任意有效花色）。 */
	EHeroKillCardSuit FromSuit = EHeroKillCardSuit::None;

	/** 派生后的有效花色。 */
	EHeroKillCardSuit ToSuit = EHeroKillCardSuit::None;

	/** 优先级（数值越大越优先，同优先级按稳定规则键排序）。 */
	int32 Priority = 0;

	/** 稳定业务键，用于跨槽排序稳定性。 */
	FString StableRuleKey;
};

/**
 * 有效花色与颜色纯派生服务。
 */
struct HEROKILLCORE_API FHKEffectiveSuitResolver
{
	/**
	 * 派生指定席位视作某张牌时的有效花色（不修改原牌面）。
	 * 参数：RawSuit - 实体牌原始花色；OwnerSeat - 实际判定或使用席位；Rules - 当前生效的活跃规则集合。
	 * 返回值：派生后的有效花色。
	 */
	static EHeroKillCardSuit ResolveEffectiveSuit(
		EHeroKillCardSuit RawSuit,
		int32 OwnerSeat,
		const TArray<FHKEffectiveSuitRule>& Rules);

	/**
	 * 根据有效花色派生有效颜色（红桃/方块为红，黑桃/梅花为黑，其余无色）。
	 */
	static EHeroKillCardColor ResolveEffectiveColor(EHeroKillCardSuit EffectiveSuit);

	/**
	 * 直接派生指定席位视作某张牌时的有效颜色。
	 */
	static EHeroKillCardColor ResolveEffectiveColorForSeat(
		EHeroKillCardSuit RawSuit,
		int32 OwnerSeat,
		const TArray<FHKEffectiveSuitRule>& Rules);
};
