// 版权与工程归属：HeroKill
// 职责：定义 Step 28B 支付预检、空手事实、主动交互与观察者视图所需的轻量值类型。
// 依赖：UE Core、HeroKillEventTypes.h、HeroKillCardAttributes.h。
// 生命周期边界：均由 FHeroKillBattle 持有或作为只读返回值；禁止动态字典、堆分配脚本节点与整局复制。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Events/HeroKillEventTypes.h"

/**
 * 一次整批移牌后的空手事实。
 * 职责：记录持有者、批次号、原因，以及该空手是否因规则排除而不触发强运类效果。
 * 依赖：无。
 * 生命周期边界：值类型，随最近一次成功批次刷新。
 */
struct HEROKILLCORE_API FHeroKillHandEmptyFact
{
	/** 手牌由正变零的座位。 */
	int32 HolderSeat = -1;

	/** 触发该事实的移牌批次事件号。 */
	uint64 BatchEventId = 0ULL;

	/** 移牌原因标签。 */
	FString ReasonTag;

	/** 为 true 时属于正常弃牌阶段弃空、死亡清区、睿德换牌或疏财送空，不触发强运。 */
	bool bExcluded = false;

	/** 排除原因；未排除时为空。 */
	FString ExcludeReason;
};

/**
 * 模拟支付时拟移走的牌。
 * 职责：声明本次许可检查需要暂时排除的手牌或装备，不真正改牌区。
 * 依赖：无。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillSimulatedPayment
{
	/** 支付座位。 */
	int32 ActorSeat = -1;

	/** 拟移走的实体牌。 */
	TArray<int32> CardIds;

	/** 拟指定的目标座位。 */
	TArray<int32> TargetSeats;

	/** 本次视为的牌定义 ID；空表示只做费用合法性检查。 */
	FString TreatedAsCardId;

	/** 使用方式。 */
	EHeroKillUsageMode UsageMode = EHeroKillUsageMode::Native;

	/** 是否按主动出杀占用次数。响应杀为 false。 */
	bool bCountsAsActiveStrike = false;

	/** 辅印等对攻击范围的额外增量，模拟支付后仍须计入。 */
	int32 AttackRangeDelta = 0;
};

/**
 * 主动交互续体（拼点 / 攻心 / 舍身）。
 * 职责：保存封存牌、猜测花色、亮牌与分配进度，不把暗牌写入公开请求。
 * 依赖：EHeroKillCardSuit。
 * 生命周期边界：由对局持有，交互收尾后 Reset。
 */
struct HEROKILLCORE_API FHeroKillInteractionContinuation
{
	bool bActive = false;
	uint64 EventId = 0ULL;
	int32 ActorSeat = -1;
	int32 TargetSeat = -1;
	FString SkillDefId;
	uint64 SkillInstanceId = 0ULL;

	/** 拼点：双方已封存的实体牌；未封存为 0。揭示前观察者视图不得带出对方牌号。 */
	int32 ActorSealedCardId = 0;
	int32 TargetSealedCardId = 0;
	bool bActorSealed = false;
	bool bTargetSealed = false;
	bool bPindianRevealed = false;

	/** 攻心：猜测花色、盲抽实体与是否已归还。 */
	EHeroKillCardSuit GuessedSuit = EHeroKillCardSuit::None;
	int32 RevealedCardId = 0;
	bool bGuessSubmitted = false;
	bool bWaitingGongxinReturn = false;

	/** 舍身：待分配的摸牌实体，直接发给目标，不进入发动者手牌。 */
	TArray<int32> DrawnCardIds;
	int32 AssignCursor = 0;
	int32 LostHp = 0;

	void Reset()
	{
		bActive = false;
		EventId = 0ULL;
		ActorSeat = -1;
		TargetSeat = -1;
		SkillDefId.Reset();
		SkillInstanceId = 0ULL;
		ActorSealedCardId = 0;
		TargetSealedCardId = 0;
		bActorSealed = false;
		bTargetSealed = false;
		bPindianRevealed = false;
		GuessedSuit = EHeroKillCardSuit::None;
		RevealedCardId = 0;
		bGuessSubmitted = false;
		bWaitingGongxinReturn = false;
		DrawnCardIds.Reset();
		AssignCursor = 0;
		LostHp = 0;
	}
};

/**
 * 对局上的 Step 28B 附加状态。
 * 职责：集中保存空手事实、交互续体、最近使用方式与伤害分类，避免继续膨胀对局头文件。
 * 依赖：上面的值类型。
 * 生命周期边界：随对局创建与销毁。
 */
struct HEROKILLCORE_API FHeroKillS28BBattleState
{
	TArray<FHeroKillHandEmptyFact> LastHandEmptyFacts;
	FHeroKillInteractionContinuation Interaction;
	TArray<int32> LastRevealedPindianCardIds;
	TArray<uint64> ResolvedSkillOrderGroups;
	EHeroKillUsageMode LastUsageMode = EHeroKillUsageMode::Native;
	FString LastTreatedAsCardId;
	/** 最近一次体力变化分类：Damage / HpLoss / PayHp / Recover。 */
	FString LastVitalityKind;
	bool bLastDamageFromAttackStrike = false;
	/** 最近一次杀的角色：Attack / Response。 */
	FString LastStrikeRole;
	TArray<int32> LastLockedStrikeTargets;
	bool bLastMiaojiTriggered = false;
	int32 LastMiaojiDrawCount = 0;
	int32 LastMiaojiSeat = -1;
	FString LastActivePlayCardId;
	int32 LastActivePlaySeat = -1;
	bool bLastActivePlayWasEquipment = false;
	/** 记录写入时的已结束回合数。换回合后与当前 RoundCount 不一致即失效。 */
	int32 LastActivePlayRoundCount = -1;

	/** 换回合时清空主动出牌记录，避免跨回合仿用。 */
	void ClearActivePlayRecord()
	{
		LastActivePlayCardId.Reset();
		LastActivePlaySeat = -1;
		bLastActivePlayWasEquipment = false;
		LastActivePlayRoundCount = -1;
	}
	TSet<int32> CancelledOptionalSeatsThisOpportunity;
	bool bWaitingSkillOrder = false;
	bool bSkillOrderResolved = false;
	int32 SkillOrderOwnerSeat = -1;
	int32 SkillOrderPriority = 0;
	int32 SkillOrderBeginIndex = 0;
	int32 SkillOrderEndIndex = 0;
	uint64 SkillOrderEventId = 0ULL;

	void ResetOpportunityCancel()
	{
		CancelledOptionalSeatsThisOpportunity.Reset();
		ResolvedSkillOrderGroups.Reset();
		bSkillOrderResolved = false;
		bWaitingSkillOrder = false;
	}

	static uint64 MakeSkillOrderGroupKey(uint64 EventId, int32 OwnerSeat, int32 Priority)
	{
		return (EventId << 16) ^ (static_cast<uint64>(OwnerSeat + 1) << 8) ^ static_cast<uint64>(Priority + 128);
	}
};
