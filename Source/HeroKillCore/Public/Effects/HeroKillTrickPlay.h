// 版权与工程归属：HeroKill
// 职责：声明多目标锦囊的抵消询问、死亡跳过，以及结算底牌的防误弃收尾。
// 依赖：区域效果和伤害流水线。不实现判定翻牌或装备替换。
// 生命周期边界：一局锦囊的进度记在对局里，收尾后清除。

#pragma once

#include "CoreMinimal.h"

class FHeroKillBattle;

/**
 * 单个目标上的效果。
 * 职责：说明问完这个目标后，若没被抵消，要对谁做什么。
 * 依赖：无。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillTrickTarget
{
	/** 被询问抵消的座位。 */
	int32 Seat = -1;

	/** 0 表示摸牌，1 表示伤害。其他值在开打时拒绝。 */
	uint8 EffectKind = 0;

	/** 摸牌张数或基础伤害。必须大于 0。 */
	int32 Amount = 1;

	/** 效果落到的座位。小于 0 时就是被询问的那个座位。 */
	int32 EffectSeat = -1;
};

/**
 * 多目标锦囊。
 * 职责：按行动者座次逐个询问抵消；死人跳过；收尾只弃仍留在本事件结算区的底牌。
 * 依赖：FHeroKillBattle、FHeroKillZoneEffects、FHeroKillDamagePlay。
 * 生命周期边界：静态入口。不拥有对局。
 */
class HEROKILLCORE_API FHeroKillTrickPlay
{
public:
	/**
	 * 开始一张多目标锦囊。
	 * 参数：
	 *   TrickCardId - 行动者手牌中的费用牌，会锁进新事件的结算区；
	 *   Targets - 待询问目标，会按当前行动者座次重排；
	 *   NullifyCardIds - 可以用来抵消的牌种，空表示没有牌能抵消；
	 *   OutError - 失败原因。失败时不移牌。
	 * 返回值：费用牌已进结算区，且已向第一个仍合法的目标发出询问时返回 true。
	 */
	static bool TryBegin(
		FHeroKillBattle& Battle,
		int32 TrickCardId,
		const TArray<FHeroKillTrickTarget>& Targets,
		const TArray<FString>& NullifyCardIds,
		FString& OutError);

	/**
	 * 回答当前目标的抵消询问。
	 * 参数：ChosenAction 为 Nullify 或 Resolve；NullifyCardId 只在 Nullify 时使用。
	 * 返回值：抵消则跳过该目标效果。Resolve 才摸牌或造成伤害。死人不会被询问。
	 * 失败时请求仍开着，抵消牌不会被扣走。
	 */
	static bool TryAnswer(FHeroKillBattle& Battle, const FString& ChosenAction, int32 NullifyCardId, FString& OutError);

	/**
	 * 伤害引起的濒死已经结束后，继续问下一个目标。
	 * 参数：OutError - 当前并没有在等伤害收尾时的原因。
	 * 返回值：已继续或已经收尾返回 true。
	 */
	static bool ContinueAfterDamage(FHeroKillBattle& Battle, FString& OutError);

	/**
	 * 按事件号收尾底牌。
	 * 参数：OriginalBaseCardIds - 开打时锁进结算区的实体牌。
	 * 返回值：仍在该事件结算区的牌进入弃牌堆。已经不在的牌不被动回弃牌堆，并写下跳过原因。
	 */
	static bool TryFinishSettlement(
		FHeroKillBattle& Battle,
		uint64 EventId,
		const TArray<int32>& OriginalBaseCardIds,
		FString& OutError);

private:
	/** 从当前游标起询问下一个活人，都问完就收尾。 */
	static bool AskOrFinish(FHeroKillBattle& Battle, FString& OutError);

	/** 只弃仍在本事件结算区的费用牌，然后卸下锦囊帧。 */
	static bool FinishTrick(FHeroKillBattle& Battle, FString& OutError);
};
