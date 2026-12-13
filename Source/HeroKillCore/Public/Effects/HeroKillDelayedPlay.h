// 版权与工程归属：HeroKill
// 职责：声明延时牌的放入和判定阶段结算。每张延时牌在同一个判定阶段只结算一次。
// 依赖：判定翻牌。不实现万分比强制结果。
// 生命周期边界：延时牌的谓词记在对局里，弃置后不再结算。

#pragma once

#include "CoreMinimal.h"
#include "Effects/HeroKillJudgment.h"

class FHeroKillBattle;

/**
 * 一张延时牌的结算约定。
 * 职责：记住实体牌、判定谓词，以及生效或失效后要不要跳过出牌或摸牌。
 * 依赖：FHeroKillJudgmentPredicate。
 * 生命周期边界：放进判定区后由对局持有，牌离开判定区后不再使用。
 */
struct HEROKILLCORE_API FHeroKillDelayedBinding
{
	/** 延时牌的实体 ID。 */
	int32 EntityCardId = 0;

	/** 翻牌谓词。演示乐思用红桃为安全花色。 */
	FHeroKillJudgmentPredicate Predicate;

	/** 判定生效时为目标摸牌的张数。0 表示不摸。 */
	int32 DrawOnSuccess = 0;

	/** 判定失效时是否跳过该座位接下来的出牌阶段。 */
	bool bSkipPlayOnFail = false;
};

/**
 * 延时牌。
 * 职责：使用时进目标判定区；目标进入判定阶段时后入先判，然后无论结果都弃掉这张延时牌。
 * 依赖：FHeroKillBattle、FHeroKillJudgment。
 * 生命周期边界：静态入口。
 */
class HEROKILLCORE_API FHeroKillDelayedPlay
{
public:
	/**
	 * 把一张手牌放进目标判定区末尾。
	 * 参数：Binding - 这张牌的谓词和效果；TargetSeat - 判定区所属座位；OutError - 失败原因。
	 * 返回值：牌已进入判定区返回 true。失败时判定区不变。
	 */
	static bool TryPlace(FHeroKillBattle& Battle, const FHeroKillDelayedBinding& Binding, int32 TargetSeat, FString& OutError);

	/**
	 * 进入新的判定阶段。先清掉上一阶段的“已结算”标记，再后入先判。
	 * 参数：OutError - 移牌失败原因。
	 * 返回值：本阶段该结算的延时牌都已处理返回 true。没有延时牌也返回 true。
	 */
	static bool BeginJudgmentPhase(FHeroKillBattle& Battle, FString& OutError);

	/**
	 * 在同一个判定阶段里再请求结算。已经结算过的牌不会再翻一次。
	 * 参数：OutError - 移牌失败原因。
	 * 返回值：没有新的未结算延时牌时返回 true，并且不再翻牌。
	 */
	static bool TryResolveJudgmentPhase(FHeroKillBattle& Battle, FString& OutError);
};
