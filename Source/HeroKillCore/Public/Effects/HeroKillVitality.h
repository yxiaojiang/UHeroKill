// 版权与工程归属：HeroKill
// 职责：声明普通用药的正式对外命令入口，以及仅供内部续体与测试夹具使用的底层回复入口。
// 依赖：对局的统一行动闸门、事件预算与唯一移牌入口。
// 生命周期边界：正式用药一次完成手牌消费、体力回复、底牌入弃与根操作收尾；预检拒绝零变更。

#pragma once

#include "CoreMinimal.h"

class FHeroKillBattle;

/**
 * 体力回复与普通用药。
 * 职责：对外仅提供经统一行动闸门闭环消费实体牌并回复体力的正式入口；拒绝满血、死人、挂起、错座位与非回复牌。
 * 依赖：FHeroKillBattle。
 * 生命周期边界：无状态静态入口。
 */
class HEROKILLCORE_API FHeroKillVitality
{
private:
	friend class FHeroKillCardPlayDispatcher;
	friend class FHeroKillBattleTestAccessor;

	/**
	 * 内部主动用药入口（仅限 FHeroKillCardPlayDispatcher::TryPlayCard 与受控测试夹具调用，严禁绕过定义派发）。
	 * 经统一行动闸门、本局已启用回复牌定义（EFF_HEAL_HP）预检与事件预算预检，一次调用完成「手牌→结算区→体力回复→弃牌堆→根事件收尾」闭环。
	 * 空定义表、缺失定义、已禁用定义或非回复牌均在分配事件前拒绝并保证零变更。
	 * 参数：
	 *   Battle - 当前对局；
	 *   Seat - 使用者座位（必须为当前行动方且存活）；
	 *   EntityCardId - 使用者手牌中的回复牌实体 ID；
	 *   Amount - 回复量，必须大于 0；
	 *   OutError - 失败原因。预检失败时体力、牌区、请求与栈 100% 零变更。
	 * 返回值：已消费实体牌、写入截断后体力并完成根事件收尾返回 true。
	 */
	static bool TryUseRecoverCard(
		FHeroKillBattle& Battle,
		int32 Seat,
		int32 EntityCardId,
		int32 Amount,
		FString& OutError);

	/**
	 * 内部底层体力回复（仅限受控测试夹具调用，严禁作为外部顶层命令绕过行动闸门与卡牌消费）。
	 * 参数：
	 *   Battle - 当前对局；
	 *   Seat - 回复目标；
	 *   Amount - 回复量，必须大于 0；
	 *   OutError - 失败原因。失败时体力不变。
	 * 返回值：已写入截断后的体力返回 true。满血或死人时拒绝。
	 */
	static bool TryRecover(FHeroKillBattle& Battle, int32 Seat, int32 Amount, FString& OutError);
};
