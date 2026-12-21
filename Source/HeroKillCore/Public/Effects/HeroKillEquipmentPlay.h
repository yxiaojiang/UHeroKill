// 版权与工程归属：HeroKill
// 职责：声明四个装备子槽的原子替换，以及基于当前装备区与局内卡牌定义实时派生的距离输入。
// 依赖：装备槽枚举、距离输入结构。不维护任何额外装备属性缓存。
// 生命周期边界：静态入口，牌由区域管理器持有，属性每次实时查 CardsById 派生。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Rules/HeroKillCombatRules.h"

class FHeroKillBattle;

/**
 * 装备替换与实时距离派生。
 * 职责：同槽已有旧装备时原子卸旧装新；查询距离时实时读取双方装备槽并按局内 CardsById 推导属性。
 * 依赖：FHeroKillBattle、FHeroKillCardDefinition。
 * 生命周期边界：无状态静态入口。装备弃置、转移、同槽替换或死亡清区后属性立即同步变化。
 */
class HEROKILLCORE_API FHeroKillEquipmentPlay
{
public:
	/**
	 * 实时读取两个座位之间当前的距离与攻击范围输入。
	 * 每次实时查询双方装备区槽位实体牌并查 Battle.CardsById 推导攻击范围与攻防距离修正。
	 * 参数：Battle - 当前对局；ActorSeat - 进攻方；TargetSeat - 防御方。
	 * 返回值：基础距离 1，加上实时派生的进攻方攻击范围/进攻修正与防御方防御修正。
	 */
	static FHeroKillDistanceInput GetDistance(const FHeroKillBattle& Battle, int32 ActorSeat, int32 TargetSeat);

	/**
	 * 在模拟支付视图下计算距离：IgnoredEquipmentIds 中的装备视为已离区。
	 * 参数：Battle、ActorSeat、TargetSeat 同 GetDistance；IgnoredEquipmentIds - 拟移走的装备实体。
	 * 返回值：排除指定装备后的距离输入。
	 */
	static FHeroKillDistanceInput GetDistanceIgnoring(
		const FHeroKillBattle& Battle,
		int32 ActorSeat,
		int32 TargetSeat,
		const TArray<int32>& IgnoredEquipmentIds);

private:
	friend class FHeroKillCardPlayDispatcher;
	friend class FHeroKillBattleTestAccessor;

	/**
	 * 内部装备替换入口（仅限 FHeroKillCardPlayDispatcher::TryPlayCard 与受控测试夹具调用，严禁绕过定义派发）。
	 * 把一张手牌装进指定子槽。槽里已有牌时在一次移牌批次内原子替换。
	 * 参数：
	 *   Battle - 当前对局；
	 *   Seat - 装备所属座位（须为当前行动方且处于出牌阶段）；
	 *   EntityCardId - 手牌中的新装备实体牌；
	 *   Slot - 目标装备子槽；
	 *   OutError - 失败时的中文原因。
	 * 返回值：新牌入槽、旧牌入弃牌堆时返回 true；失败时不改牌区。
	 */
	static bool TryReplace(
		FHeroKillBattle& Battle,
		int32 Seat,
		int32 EntityCardId,
		EHeroKillEquipmentSlot Slot,
		FString& OutError);
};
