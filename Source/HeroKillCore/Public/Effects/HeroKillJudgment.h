// 版权与工程归属：HeroKill
// 职责：声明判定翻牌的谓词和三种结果。双堆皆空不是判定失败。
// 依赖：花色、颜色和点数。不读取 JSON，也不做万分比比较。
// 生命周期边界：结果是一次翻牌的返回值，不自己持有牌。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Events/HeroKillEventTypes.h"

class FHeroKillBattle;

/**
 * 判定谓词。
 * 职责：描述花色、颜色或点数区间。写上的条件必须同时满足。
 * 依赖：花色和颜色枚举。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillJudgmentPredicate
{
	/** 为 true 时要求翻出的牌是指定花色。 */
	bool bMatchSuit = false;

	/** 要求的花色。仅 bMatchSuit 为 true 时使用。 */
	EHeroKillCardSuit Suit = EHeroKillCardSuit::None;

	/** 为 true 时要求翻出的牌是指定颜色。 */
	bool bMatchColor = false;

	/** 要求的颜色。仅 bMatchColor 为 true 时使用。 */
	EHeroKillCardColor Color = EHeroKillCardColor::None;

	/** 为 true 时要求点数落在闭区间里。 */
	bool bMatchRank = false;

	/** 点数下限，含本数。 */
	int32 RankMin = 1;

	/** 点数上限，含本数。 */
	int32 RankMax = 13;
};

/**
 * 一次判定的三种结局。
 * 职责：把生效、失效和没有牌可翻分开。后者不是失败。
 */
enum class EHeroKillJudgmentStatus : uint8
{
	/** 翻牌满足谓词。 */
	Success,

	/** 翻到了牌，但谓词不满足。 */
	Fail,

	/** 没有牌可翻。不计入失败，也不在同一次调用里重试。 */
	NoJudgmentCard
};

/**
 * 判定结果。
 * 职责：带回结局、翻到的实体牌和原因。
 * 依赖：无。
 * 生命周期边界：返回值。
 */
struct HEROKILLCORE_API FHeroKillJudgmentResult
{
	/** 三种结局之一。 */
	EHeroKillJudgmentStatus Status = EHeroKillJudgmentStatus::Fail;

	/** 翻到的实体牌。没有牌时为 0。 */
	int32 FlippedEntityId = 0;

	/** NoJudgmentCard 或非法谓词时的中文原因。 */
	FString Reason;

	/** 只有 Status 为 Fail 时为 true。无牌可翻不算失败。 */
	bool bCountedAsFailure = false;
};

/**
 * 判定翻牌。
 * 职责：从摸牌堆顶翻一张牌进本次判定的结算区，按谓词给出结果，再把仍在结算区的那张牌弃掉。
 * 依赖：FHeroKillBattle 的唯一移牌入口。
 * 生命周期边界：静态入口。不拥有对局。
 */
class HEROKILLCORE_API FHeroKillJudgment
{
public:
	/**
	 * 只读校验判定谓词是否合法（供延时牌放置预检与翻牌共用，无状态变更）。
	 * 规则：至少启用花色、颜色或点数之一；启用花色时不得为 None；启用颜色时不得为 None；启用点数时须满足 1 <= RankMin <= RankMax <= 13。
	 * 参数：Predicate - 待校验的判定谓词；OutError - 不合法时的中文原因。
	 * 返回值：谓词合法返回 true。
	 */
	static bool ValidatePredicate(const FHeroKillJudgmentPredicate& Predicate, FString& OutError);

private:
	friend class FHeroKillDelayedPlay;
	friend class FHeroKillSkillEffects;
	friend class FHeroKillCardPlayDispatcher;
	friend class FHeroKillStrikePlay;
	friend class FHeroKillBattle;
	friend class FHeroKillBattleTestAccessor;
	friend class FHeroKillOfficialTrickPlay;

	/**
	 * 内部翻牌入口（仅限延时判定续体与测试夹具调用，严禁作为外部顶层命令绕过行动闸门）。
	 */
	static bool TryFlip(
		FHeroKillBattle& Battle,
		const FHeroKillJudgmentPredicate& Predicate,
		FHeroKillJudgmentResult& OutResult,
		FString& OutError);

	/**
	 * Step 28A：启动四步真实翻牌判定（翻前取消→翻牌入结算区→逐人改判→重算有效花色与去向）。
	 */
	static bool TryBeginInteractive(
		FHeroKillBattle& Battle,
		int32 JudgeSeat,
		EHeroKillJudgmentSourceKind SourceKind,
		const FString& SourceId,
		uint64 SkillInstanceId,
		const FHeroKillJudgmentPredicate& Predicate,
		const TArray<int32>& CancelEligibleSeats,
		const TArray<int32>& ModifyEligibleSeats,
		EHeroKillCardSuit EffectiveSuitOverride,
		bool bAllowTakeFinalCard,
		uint64 ParentDelayedEventId,
		uint64 ParentStrikeEventId,
		FString& OutError);

	/**
	 * S28A-R1-06：以显式“持有者 + 独立来源标识”列表启动四步真实判定，支持同席多来源与异席同名来源。
	 */
	static bool TryBeginInteractiveWithSources(
		FHeroKillBattle& Battle,
		int32 JudgeSeat,
		EHeroKillJudgmentSourceKind SourceKind,
		const FString& SourceId,
		uint64 SkillInstanceId,
		const FHeroKillJudgmentPredicate& Predicate,
		const TArray<int32>& CancelEligibleSeats,
		const TArray<struct FHeroKillJudgmentModifySource>& ModifyEligibleSources,
		EHeroKillCardSuit EffectiveSuitOverride,
		bool bAllowTakeFinalCard,
		uint64 ParentDelayedEventId,
		uint64 ParentStrikeEventId,
		FString& OutError);

	/** Step 28A：继续推进当前活动四步判定状态机。 */
	static bool ResumeInteractiveJudgment(FHeroKillBattle& Battle, FString& OutError);

	/** Step 28A：处理翻牌前取消响应。 */
	static bool ContinueAfterBeforeCancelResponse(FHeroKillBattle& Battle, const struct FHeroKillResponse& Response, FString& OutError);

	/** Step 28A：处理翻牌后改判响应。 */
	static bool ContinueAfterModifyResponse(FHeroKillBattle& Battle, const struct FHeroKillResponse& Response, FString& OutError);

	/** Step 28A：收尾当前四步判定，弹出 Judgment 帧并经栈顶路由恢复父帧。 */
	static bool FinishInteractiveJudgment(FHeroKillBattle& Battle, FString& OutError);

	static bool MoveOne(
		FHeroKillBattle& Battle,
		int32 EntityCardId,
		const FHeroKillCardLocation& From,
		const FHeroKillCardLocation& To,
		uint64 EventId,
		const TCHAR* Reason,
		FString& OutError);
};
