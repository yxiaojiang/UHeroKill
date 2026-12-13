// 版权与工程归属：HeroKill
// 职责：声明四个装备子槽的替换，以及由装备得出的距离和攻击范围。
// 依赖：装备槽枚举。同槽替换先撤销旧修正，再只登记一次新修正。
// 生命周期边界：修正记在对局座位上，牌本身仍由区域管理器持有。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Rules/HeroKillCombatRules.h"

class FHeroKillBattle;

/**
 * 一件纯属性装备的修正。
 * 职责：描述装上后要登记的攻击范围或距离修正。同槽替换时整组替换，不相加。
 * 依赖：装备子槽。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillEquipBonus
{
	/** 目标子槽。 */
	EHeroKillEquipmentSlot Slot = EHeroKillEquipmentSlot::None;

	/** 武器攻击范围。大于 0 时替换该座位的攻击范围。 */
	int32 AttackRange = 0;

	/** 进攻坐骑的距离修正。负数表示拉近。替换后只保留这一次。 */
	int32 OffensiveDelta = 0;

	/** 防御坐骑的距离修正。正数表示推远。 */
	int32 DefensiveDelta = 0;
};

/**
 * 装备替换。
 * 职责：同槽已有旧装备时，一次移牌里先卸旧牌再装新牌，然后只登记新修正。
 * 依赖：FHeroKillBattle 的 MoveCards。
 * 生命周期边界：静态入口。移牌失败时修正保持原样。
 */
class HEROKILLCORE_API FHeroKillEquipmentPlay
{
public:
	/**
	 * 把一张手牌装进指定子槽。槽里已有牌时原子替换。
	 * 参数：Seat - 装备所属座位；EntityCardId - 手牌中的新装备；Bonus - 新修正；OutError - 失败原因。
	 * 返回值：新牌在槽里、旧牌在弃牌堆、修正已按新值替换时返回 true。
	 */
	static bool TryReplace(FHeroKillBattle& Battle, int32 Seat, int32 EntityCardId, const FHeroKillEquipBonus& Bonus, FString& OutError);

	/**
	 * 读取两个座位之间当前的距离输入。
	 * 参数：ActorSeat - 进攻方；TargetSeat - 防御方。
	 * 返回值：基础距离 1，加上进攻方的攻击范围和进攻修正，以及防御方的防御修正。
	 */
	static FHeroKillDistanceInput GetDistance(const FHeroKillBattle& Battle, int32 ActorSeat, int32 TargetSeat);
};
