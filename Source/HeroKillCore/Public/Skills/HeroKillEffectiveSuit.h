// 版权与工程归属：HeroKill
// 职责：按持有者计算有效花色与颜色；原始牌面保持不变。
// 依赖：HeroKillBattle.h、HeroKillCardAttributes.h。
// 生命周期边界：无状态只读查询。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"

class FHeroKillBattle;
struct FHeroKillEntityCard;

/**
 * 有效花色求解器（Step 28B）。
 * 职责：读取持有者当前有效的花色改写光环（如黑桃视为红桃），供转化、判定与颜色门槛使用。
 * 依赖：FHeroKillBattle、FHeroKillEntityCard。
 * 生命周期边界：无状态。
 */
class HEROKILLCORE_API FHeroKillEffectiveSuit
{
public:
	/**
	 * 计算指定座位持有该实体牌时的有效花色。
	 * 参数：Battle - 当前对局；HolderSeat - 持有者；Card - 实体牌。
	 * 返回值：改写后的花色；无改写时返回原始花色。
	 */
	static EHeroKillCardSuit ResolveSuit(const FHeroKillBattle& Battle, int32 HolderSeat, const FHeroKillEntityCard& Card);

	/**
	 * 由有效花色派生颜色。
	 * 参数：Battle、HolderSeat、Card 同上。
	 * 返回值：有效颜色。
	 */
	static EHeroKillCardColor ResolveColor(const FHeroKillBattle& Battle, int32 HolderSeat, const FHeroKillEntityCard& Card);
};
