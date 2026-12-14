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
private:
	friend class FHeroKillBattle;
	friend class FHeroKillCardPlayDispatcher;
	friend class FHeroKillBattleTestAccessor;

	/**
	 * 内部延时牌放置入口（仅限 FHeroKillCardPlayDispatcher::TryPlayCard 与受控测试夹具调用，严禁绕过定义派发）。
	 * 在分配事件与移牌前，按判定规则严格预检目标、手牌、生效摸牌数与判定谓词合法性，预检失败保证零变更。
	 * 参数：Binding - 这张牌的谓词和效果；TargetSeat - 判定区所属座位；OutError - 失败原因。
	 * 返回值：牌已进入判定区返回 true。失败时牌区、预算和随机流零变更。
	 */
	static bool TryPlace(FHeroKillBattle& Battle, const FHeroKillDelayedBinding& Binding, int32 TargetSeat, FString& OutError);

	/**
	 * 内部阶段结算入口（仅限 FHeroKillBattle::TryAdvancePhase 与测试夹具调用）。
	 * 由外层持有完整根操作周期：先清掉上一阶段的“已结算”标记，再后入先判，全部结束后再统一归零根操作预算。
	 * 参数：OutError - 失败原因。
	 * 返回值：本阶段该结算的延时牌都已处理返回 true。没有延时牌也返回 true。
	 */
	static bool BeginJudgmentPhase(FHeroKillBattle& Battle, FString& OutError);

	/**
	 * 内部同阶段幂等重试入口（仅限 BeginJudgmentPhase 与测试夹具调用）。已经结算过的牌不会再翻一次。
	 * 参数：OutError - 失败原因。
	 * 返回值：没有新的未结算延时牌时返回 true，并且不再翻牌。
	 */
	static bool TryResolveJudgmentPhase(FHeroKillBattle& Battle, FString& OutError);
};
