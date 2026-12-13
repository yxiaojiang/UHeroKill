// 版权与工程归属：HeroKill
// 职责：声明伤害修正、濒死求救和死亡离场。最终伤害为 0 时不扣血、不派发伤害后事件。
// 依赖：对局事件栈和唯一移牌入口。不实现摸牌、弃置或无懈。
// 生命周期边界：一次伤害的求救状态记在对局里，救回或离场后清除。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"

class FHeroKillBattle;

/**
 * 一次伤害的输入。
 * 职责：带上基础值、来源修正、目标修正，以及可以用来求救的牌种。
 * 依赖：无。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillDamageRequest
{
	/** 伤害来源座位。 */
	int32 SourceSeat = -1;

	/** 受伤座位。 */
	int32 TargetSeat = -1;

	/** 基础伤害。流水线的第一段。 */
	int32 BaseDamage = 0;

	/** 来源侧增减伤。正数增伤，负数减伤。 */
	int32 SourceModifier = 0;

	/** 目标侧增减伤。在来源修正之后再加。 */
	int32 TargetModifier = 0;

	/** 允许当作救援牌的牌种 ID。 */
	TArray<FString> RescueCardIds;
};

/**
 * 伤害、濒死和死亡终局。
 * 职责：按基础、来源、目标的顺序算出最终伤害，必要时进入求救，救不回才离场。
 * 依赖：FHeroKillBattle。杀牌放弃防御也调用 Apply，避免另写一套扣血。
 * 生命周期边界：静态入口。不拥有对局。
 */
class HEROKILLCORE_API FHeroKillDamagePlay
{
public:
	/**
	 * 计算最终伤害。
	 * 参数：BaseDamage、SourceModifier、TargetModifier 按这个顺序相加。
	 * 返回值：不低于 0。为 0 时调用方不得扣血，也不得派发伤害后事件。
	 */
	static int32 ComputeFinalDamage(int32 BaseDamage, int32 SourceModifier, int32 TargetModifier);

	/**
	 * 结算一次伤害。
	 * 参数：Request - 伤害输入；OutError - 失败原因。
	 * 返回值：结算已处理返回 true。最终伤害为 0 时体力不变。降到 0 及以下时改成濒死请求，而不是立刻离场。
	 */
	static bool Apply(FHeroKillBattle& Battle, const FHeroKillDamageRequest& Request, FString& OutError);

	/**
	 * 给进行中的杀牌装上增减伤和救援牌种。必须在放弃防御之前调用。
	 * 参数：SourceModifier、TargetModifier、RescueCardIds 会记到这次进攻上。
	 * 返回值：进攻仍在等防御时返回 true。
	 */
	static bool TryArmStrike(
		FHeroKillBattle& Battle,
		int32 SourceModifier,
		int32 TargetModifier,
		const TArray<FString>& RescueCardIds,
		FString& OutError);

	/**
	 * 响应濒死求救。
	 * 参数：ChosenAction 为 Rescue 或 Pass；RescueCardId 只在 Rescue 时使用。
	 * 返回值：救回后父事件继续并派发伤害后事件。无人救回则离场并只结算一次终局。
	 * 失败时请求仍开着，同一张救援牌不会被扣第二次。
	 */
	static bool TryAnswerRescue(FHeroKillBattle& Battle, const FString& ChosenAction, int32 RescueCardId, FString& OutError);

	/**
	 * 在已经有人死亡离场、且还没有终局时写入胜负。
	 * 参数：OutError - 还没死人，或终局已经写过时的原因。
	 * 返回值：这次新写入了终局返回 true。再调用不会改结局，也不会把次数再加一。
	 */
	static bool TrySettleDeathOutcome(FHeroKillBattle& Battle, FString& OutError);

private:
	static bool MoveOne(
		FHeroKillBattle& Battle,
		int32 EntityCardId,
		const FHeroKillCardLocation& From,
		const FHeroKillCardLocation& To,
		uint64 EventId,
		const TCHAR* Reason,
		FString& OutError);

	static void DispatchPostDamage(FHeroKillBattle& Battle);
	static bool EnsureDamageParent(FHeroKillBattle& Battle, FString& OutError);
	static bool AskRescue(FHeroKillBattle& Battle, FString& OutError);
	static bool FinishParent(FHeroKillBattle& Battle, bool bDispatchPostDamage, FString& OutError);
	static bool ClearSeatZones(FHeroKillBattle& Battle, int32 Seat, FString& OutError);
};
