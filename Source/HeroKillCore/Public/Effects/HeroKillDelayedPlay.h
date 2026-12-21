// 版权与工程归属：HeroKill
// 职责：声明延时牌的放入和判定阶段结算。每张延时牌在同一个判定阶段只结算一次。
// 依赖：判定翻牌。不实现万分比强制结果。
// 生命周期边界：延时牌的谓词记在对局里，弃置后不再结算。

#pragma once

#include "CoreMinimal.h"
#include "Effects/HeroKillJudgment.h"
#include "Turns/HeroKillTurnPhase.h"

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

	/** Step 28A：延时牌生效牌名（非空时对实体/转化/仿用统一禁重）。 */
	FString CardName;

	/** Step 28A：为 true 时判定失败或无牌可判尝试逆时针传递（如手捧雷）。 */
	bool bTransferOnFailOrNoCard = false;

	/** Step 28A：传递型延时牌的初始放置者或防死循环原始持有者。 */
	int32 OriginSeat = -1;

	/** Step 28A：判定生效时是否造成延时伤害（例如手捧雷 3 点无来源伤）。 */
	bool bDamageDelayed = false;

	/** Step 28A：延时伤害点数（仅 bDamageDelayed 为 true 时生效）。 */
	int32 DamageAmount = 0;

	/** Step 28A：救回后是否开放取得致伤延时牌窗口。 */
	bool bAllowTakeAfterRescue = false;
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
	 */
	static bool TryPlace(FHeroKillBattle& Battle, const FHeroKillDelayedBinding& Binding, int32 TargetSeat, FString& OutError);

	/**
	 * 内部阶段结算入口（仅限 FHeroKillBattle::TryAdvancePhase 与测试夹具调用）。
	 */
	static bool BeginJudgmentPhase(FHeroKillBattle& Battle, FString& OutError);

	/**
	 * 内部同阶段幂等重试入口（仅限 BeginJudgmentPhase 与测试夹具调用）。
	 */
	static bool TryResolveJudgmentPhase(FHeroKillBattle& Battle, FString& OutError);

	/** Step 28A：交互式逐张延时牌推进与无懈/取牌/阶段挂起续体。 */
	static bool StartNextInteractiveDelayed(FHeroKillBattle& Battle, FString& OutError);
	static bool ResumeDelayedCardFrame(FHeroKillBattle& Battle, uint8 ChildOutcome, FString& OutError);
	static bool ContinueAfterNullifyResponse(FHeroKillBattle& Battle, const struct FHeroKillResponse& Response, FString& OutError);
	static bool ContinueAfterTakeCardResponse(FHeroKillBattle& Battle, const struct FHeroKillResponse& Response, FString& OutError);
	static bool FinalizeDelayedCardDestination(FHeroKillBattle& Battle, FString& OutError);

	/** Step 28A：六阶段挂起窗口（摸牌替代/修正、弃牌后换牌、结束摸牌/选人）。 */
	static bool TryOpenPhaseWindow(FHeroKillBattle& Battle, EHeroKillTurnPhase PendingPhase, const TArray<FString>& AllowedActions, const TArray<int32>& AllowedSeats, FString& OutError);
	static bool ContinueAfterPhaseChoice(FHeroKillBattle& Battle, const struct FHeroKillResponse& Response, FString& OutError);
	static bool ResumeTurnPhaseWindow(FHeroKillBattle& Battle, FString& OutError);
};
