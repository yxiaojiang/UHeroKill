// 版权与工程归属：HeroKill
// 职责：声明七级概率漏斗和复用缓冲区的自然试验批量执行。
// 依赖：Step 16 的技能流比较器。不创建 UObject，不用浮点计算触发率。
// 生命周期边界：漏斗分组由对象持有。批量结果由调用方持有。

#pragma once

#include "CoreMinimal.h"

class FHeroKillBattleRng;

/**
 * 漏斗分组键。
 * 职责：用来源、等级、判定单位和最终阈值把计数分开。
 * 依赖：无。
 * 生命周期边界：值类型，放在分组里。
 */
struct HEROKILLCORE_API FHeroKillFunnelKey
{
	/** 来源 ID。 */
	FString SourceId;

	/** 技能或效果等级。 */
	int32 Level = 0;

	/** 判定单位，例如按次、按目标。 */
	FString JudgmentUnit;

	/** 这一组使用的最终阈值。 */
	int32 FinalThreshold = 0;

	/** 四个字段都相同才是同一组。 */
	bool operator==(const FHeroKillFunnelKey& Other) const
	{
		return SourceId == Other.SourceId && Level == Other.Level && JudgmentUnit == Other.JudgmentUnit && FinalThreshold == Other.FinalThreshold;
	}
};

/**
 * 一条漏斗路径。
 * 职责：标明这次事件停在哪一级，避免把放弃和强制注入算进自然分母。
 */
enum class EHeroKillFunnelPath : uint8
{
	/** 条件不满足。只计入总事件。 */
	ConditionSkipped,

	/** 玩家在确认发动前放弃。不抽数，不进自然分母。 */
	PlayerDeclined,

	/** 已确认并发动，自然判定失败。 */
	NaturalFail,

	/** 自然判定成功，但目标中途失效，效果没有生效。 */
	NaturalSuccessTargetLost,

	/** 自然判定成功并且效果生效。 */
	NaturalSuccessApplied,

	/** 测试注入。计入强制次数，不进自然分母。 */
	ForcedTest
};

/**
 * 一组七级计数和三项旁路计数。
 * 职责：保证后一级不超过前一级里真正走到那一步的事件。
 * 依赖：无。
 * 生命周期边界：随分组对象存在。
 */
struct HEROKILLCORE_API FHeroKillFunnelCounts
{
	/** 第 1 级：总事件数。 */
	int64 TotalEvents = 0;

	/** 第 2 级：条件满足数。 */
	int64 ConditionMet = 0;

	/** 第 3 级：通过限次和费用数。 */
	int64 PassedLimitAndCost = 0;

	/** 第 4 级：确认发动，或强制自动发动。 */
	int64 Confirmed = 0;

	/** 第 5 级：有效自然判定数。这是自然触发率的分母。 */
	int64 NaturalJudgments = 0;

	/** 第 6 级：自然判定成功数。 */
	int64 NaturalSuccesses = 0;

	/** 第 7 级：最终效果生效数。 */
	int64 EffectsApplied = 0;

	/** 发动前放弃的次数。不进入第 5 级。 */
	int64 PlayerDeclines = 0;

	/** 判定成功但目标失效的次数。不进入第 7 级。 */
	int64 TargetLost = 0;

	/** 强制测试注入次数。不进入第 5 级。 */
	int64 ForcedInjections = 0;
};

/**
 * 七级漏斗。
 * 职责：按分组累加路径，并给出不含放弃和强制注入的自然触发率。
 * 依赖：无随机数。
 * 生命周期边界：值对象。调用方持有。
 */
class HEROKILLCORE_API FHeroKillFunnel
{
public:
	/**
	 * 记一条路径。
	 * 参数：Key - 分组；Path - 事件停在哪一级。
	 * 返回值：无。同一分组会累加，不会另开矛盾的分母。
	 */
	void Record(const FHeroKillFunnelKey& Key, EHeroKillFunnelPath Path);

	/**
	 * 查找分组。
	 * 参数：Key - 分组键。
	 * 返回值：没有记录时返回空。
	 */
	const FHeroKillFunnelCounts* Find(const FHeroKillFunnelKey& Key) const;

	/**
	 * 写出自然触发率。
	 * 参数：Key - 分组键。
	 * 返回值：分母为 0 时是「无有效判定」，否则是「成功数/判定数」。
	 */
	FString FormatNaturalRate(const FHeroKillFunnelKey& Key) const;

private:
	/** 已出现的分组。数量少，按键线性查找。 */
	TArray<TPair<FHeroKillFunnelKey, FHeroKillFunnelCounts>> Groups;
};

/**
 * 一批自然试验的结果。
 * 职责：留下成功次数、技能流消费和逐次成败序列，供同种子复跑比对。
 * 依赖：无。
 * 生命周期边界：调用方持有。序列缓冲区由本结构复用。
 */
struct HEROKILLCORE_API FHeroKillNaturalBatchResult
{
	/** 使用的阈值。 */
	int32 Threshold = 0;

	/** 试验次数。 */
	int32 Trials = 0;

	/** 自然成功次数。 */
	int32 Successes = 0;

	/** 这批试验消耗的技能流步数。 */
	uint64 SkillDrawsConsumed = 0;

	/** 逐次结果。1 为成功，0 为失败。长度等于试验次数。 */
	TArray<uint8> Outcomes;
};

/**
 * 自然试验批量执行。
 * 职责：用固定种子把同一阈值重复交给 Step 16 比较器。循环内不分配 UObject。
 * 依赖：FHeroKillBattleRng 的技能流。
 * 生命周期边界：静态入口。结果写进调用方提供的结构，并先按次数预留缓冲区。
 */
class HEROKILLCORE_API FHeroKillNaturalBatch
{
public:
	/**
	 * 跑一批独立自然试验。
	 * 参数：Seed - 技能流种子；Threshold - 1..9999；Trials - 次数，必须大于 0；OutResult - 计数和序列；OutError - 参数不合法或抽数失败的原因。
	 * 返回值：全部试验完成返回 true。
	 */
	static bool TryRun(uint64 Seed, int32 Threshold, int32 Trials, FHeroKillNaturalBatchResult& OutResult, FString& OutError);
};
