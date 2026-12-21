// 版权与工程归属：HeroKill
// 职责：支付前只读预检。用临时视图排除拟移走的手牌与装备后，重核距离、范围、次数与禁弃自身。
// 依赖：HeroKillS28BTypes.h。
// 生命周期边界：全程只读；失败不移牌、不消费次数、费用或随机数。

#pragma once

#include "CoreMinimal.h"
#include "Events/HeroKillS28BTypes.h"

class FHeroKillBattle;

/**
 * 支付前模拟预检（Step 28B，B93 / B116 / B437）。
 * 职责：锁定本次许可前，按模拟支付后的剩余装备重算攻击合法性。
 * 依赖：FHeroKillBattle、FHeroKillEquipmentPlay、FHeroKillSkillAuras。
 * 生命周期边界：无状态静态入口。
 */
class HEROKILLCORE_API FHeroKillPaymentPrecheck
{
public:
	/**
	 * 只读校验一笔拟支付。
	 * 参数：Battle - 当前对局；Payment - 拟移走的牌与目标；OutError - 拒绝原因。
	 * 返回值：许可成立返回 true；失败时对局零变更。
	 */
	static bool Validate(const FHeroKillBattle& Battle, const FHeroKillSimulatedPayment& Payment, FString& OutError);

	/**
	 * 判断指定装备是否带有“禁止将自身充抵费用”标记。
	 * 参数：Battle - 当前对局；EntityCardId - 装备实体。
	 * 返回值：禁止弃自身返回 true。
	 */
	static bool ForbidsDiscardSelf(const FHeroKillBattle& Battle, int32 EntityCardId);

	/**
	 * 判断指定座位在忽略若干装备后是否仍拥有无限主动出杀。
	 * 参数：Battle、Seat、IgnoredEquipmentIds。
	 * 返回值：仍无限次返回 true。
	 */
	static bool HasUnlimitedStrike(const FHeroKillBattle& Battle, int32 Seat, const TArray<int32>& IgnoredEquipmentIds);
};
