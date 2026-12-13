// 版权与工程归属：HeroKill
// 职责：声明基础进攻牌的开打与防御响应。伤害只扣基础值，不做增减伤和濒死。
// 依赖：对局、目标规则。跨区移动由对局里的 MoveCards 完成。
// 生命周期边界：无自己的牌库。一次进攻的中间状态记在对局里，收尾后清除。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Rules/HeroKillCombatRules.h"

class FHeroKillBattle;

/**
 * 基础杀牌结算。
 * 职责：校验通过后把进攻牌锁进当前事件的结算区，等目标防御或放弃，再按事件号收尾弃牌。
 * 依赖：FHeroKillBattle、FHeroKillCombatRules。
 * 生命周期边界：静态入口。不拥有对局。
 */
class HEROKILLCORE_API FHeroKillStrikePlay
{
public:
	/**
	 * 开始一次进攻。
	 * 参数：
	 *   Battle - 当前对局；
	 *   AttackCardId - 进攻方手牌中的实体牌；
	 *   DefenderSeat - 唯一目标；
	 *   BaseDamage - 放弃防御时扣除的基础伤害，必须大于 0；
	 *   ResponseCardIds - 允许用来防御的牌种 ID，空表示不限制牌种；
	 *   Distance - 这次攻击使用的距离和攻击范围；
	 *   LimitPerTurn - 0 表示不限次；
	 *   OutError - 失败原因。失败时不移牌、不入栈。
	 * 返回值：进攻牌已进结算区且防御请求已发出返回 true。
	 */
	static bool TryBegin(
		FHeroKillBattle& Battle,
		int32 AttackCardId,
		int32 DefenderSeat,
		int32 BaseDamage,
		const TArray<FString>& ResponseCardIds,
		const FHeroKillDistanceInput& Distance,
		int32 LimitPerTurn,
		FString& OutError);

	/**
	 * 响应防御请求。
	 * 参数：
	 *   ChosenAction - Defend 或 Pass；
	 *   DefenseCardId - Defend 时必须是目标手牌中的实体牌，Pass 时忽略。
	 * 返回值：放弃则扣基础伤害；防御成功则免伤。两张牌的去向在返回前已经收尾。
	 * 失败时请求仍开着，体力不变。
	 */
	static bool TryRespond(FHeroKillBattle& Battle, const FString& ChosenAction, int32 DefenseCardId, FString& OutError);

	/**
	 * 伤害或濒死已经结束时，收尾仍挂在本次进攻上的牌。
	 * 参数：Battle - 当前对局；OutError - 移牌失败原因。
	 * 返回值：没有进行中的进攻，或进攻牌已按事件号弃掉时返回 true。
	 */
	static bool TryCompleteAfterDamage(FHeroKillBattle& Battle, FString& OutError);

private:
	/** 单张牌走唯一移牌入口。失败时不继续后续步骤。 */
	static bool MoveOne(
		FHeroKillBattle& Battle,
		int32 EntityCardId,
		const FHeroKillCardLocation& From,
		const FHeroKillCardLocation& To,
		uint64 EventId,
		const TCHAR* Reason,
		FString& OutError);

	/** 只弃仍属于本次进攻事件的结算牌，然后卸下进攻事件帧。 */
	static bool FinishAttackCards(FHeroKillBattle& Battle, FString& OutError);
};
