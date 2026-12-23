// 版权与工程归属：HeroKill
// 职责：实现正式装备触发效果（龙鳞刀命中免伤弃二、博浪锤弃二强命、霸王弓杀伤拆实体坐骑）的条件预检与执行。
// 依赖：HeroKillBattle.h、HeroKillSkillEffects.h。
// 生命周期边界：纯静态无状态函数，全部移牌走 MoveCardsWithEquipment，严禁绕过牌区守恒。

#pragma once

#include "CoreMinimal.h"

class FHeroKillBattle;
struct FHeroKillEffectSpec;

/**
 * 正式装备专属触发效果执行器。
 * 职责：将龙鳞刀、博浪锤、霸王弓的触发前置条件与结算逻辑独立成高内聚单元，避免主技能执行器膨胀。
 * 依赖：FHeroKillBattle。
 * 生命周期边界：无状态静态工具类。
 */
class HEROKILLCORE_API FHeroKillOfficialEquipment
{
public:
	/** 检查目标手牌/装备/判定三区是否至少有 1 张实体牌（龙鳞刀前置条件，三区全空禁止发动）。 */
	static bool HasAnyCardInThreeZones(const FHeroKillBattle& Battle, int32 TargetSeat);

	/** 检查目标装备区是否至少有 1 匹实体坐骑（霸王弓前置条件，无实体马跳过）。 */
	static bool HasAnyEntityMount(const FHeroKillBattle& Battle, int32 TargetSeat);

	/** 检查当前是否处于博浪锤合法触发窗口（攻击杀刚被闪避且攻守座位匹配）。 */
	static bool CanTriggerBolangHammer(const FHeroKillBattle& Battle, int32 OwnerSeat, int32 TargetSeat);

	/** 执行龙鳞刀效果：标记本次进攻杀免伤，并依次弃置目标三区至多 MaxDiscardCount（默认 2）张牌。 */
	static bool ExecuteDragonBlade(
		FHeroKillBattle& Battle,
		int32 TargetSeat,
		uint64 CurrentEventId,
		const FHeroKillEffectSpec& Effect,
		FString& OutError);

	/** 执行博浪锤效果：取消本次进攻杀的已防御状态并重新进入伤害结算（保留增伤修正）。 */
	static bool ExecuteBolangHammer(FHeroKillBattle& Battle, FString& OutError);

	/** 执行霸王弓效果：弃置目标装备区 1 匹实体坐骑（双马并存时按 ChosenBranch 选 OffensiveHorse / DefensiveHorse）。 */
	static bool ExecuteOverlordBow(
		FHeroKillBattle& Battle,
		int32 TargetSeat,
		uint64 CurrentEventId,
		const FString& ChosenBranch,
		FString& OutError);
};
