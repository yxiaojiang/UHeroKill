// 版权与工程归属：HeroKill
// 职责：声明与槽位顺序无关的定点修正流水线，以及多来源独立判定。
// 依赖：Step 16 的技能流比较器。全程 int64，不用浮点。
// 生命周期边界：一次汇总的日志随结果返回。不持有随机流。

#pragma once

#include "CoreMinimal.h"
#include "Probability/HeroKillPermyriad.h"

class FHeroKillBattleRng;

/**
 * 一条概率修正。
 * 职责：描述固定增量、相对增量、取高、取低或覆盖。数值以万分之一为单位。
 * 依赖：无。
 * 生命周期边界：调用方持有的值。流水线只读它。
 */
struct HEROKILLCORE_API FHeroKillProbModifier
{
	/** 来源稳定键。同优先级覆盖时先比它。 */
	FString StableSourceKey;

	/** 修正自身的稳定 ID。来源键相同时再比它。 */
	FString ModifierId;

	/**
	 * 0 固定增量，1 相对增量，2 取高，3 取低，4 覆盖。
	 * 其他值在汇总时拒绝。
	 */
	uint8 Op = 0;

	/** 增量、取高下限、取低上限或覆盖值。可正可负。 */
	int32 Amount = 0;

	/** 只对覆盖有意义。越大越优先。 */
	int32 Priority = 0;
};

/**
 * 一次定点汇总的结果。
 * 职责：给出最终阈值、舍入后的中间值、冲突原因，以及按稳定键升序的日志。
 * 依赖：无。
 * 生命周期边界：返回值。
 */
struct HEROKILLCORE_API FHeroKillProbPipelineResult
{
	/** 汇总完成且没有冲突时为 true。 */
	bool bOk = false;

	/** 截断到 0..10000 之后的最终阈值。失败时无意义。 */
	int32 Final = 0;

	/** 除法四舍五入后、限幅和覆盖之前的值。用来核对正负半值。 */
	int64 Rounded = 0;

	/** 失败原因。成功时为空。 */
	FString Error;

	/** 先按稳定键列出每条修正，再写中间步骤。 */
	TArray<FString> Log;
};

/**
 * 一个要独立判定的来源。
 * 职责：自己带基础值和修正，单独变成阈值后再单独抽数。
 * 依赖：修正结构。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillIndependentSource
{
	/** 来源 ID。日志和记录都用它，不和另一个来源合并。 */
	FString SourceId;

	/** 该来源自己的基础万分比。 */
	int32 Base = 0;

	/** 只作用于这个来源的修正。 */
	TArray<FHeroKillProbModifier> Modifiers;

	/** 成功时要触发的效果 ID。失败时记录仍保留，但效果不算生效。 */
	FString EffectId;

	/** 交给 Step 16 比较器的测试注入。正式路径保持 None。 */
	EHeroKillPermyriadForce Force = EHeroKillPermyriadForce::None;

	/** Force 为 Sample 时的 u。 */
	int32 ForcedSample = 0;
};

/**
 * 一个来源的独立判定记录。
 * 职责：留下该来源自己的阈值、抽数结果和日志。
 * 依赖：无。
 * 生命周期边界：返回值。
 */
struct HEROKILLCORE_API FHeroKillIndependentRecord
{
	/** 来源 ID。 */
	FString SourceId;

	/** 这个来源算出来的最终阈值。 */
	int32 Threshold = 0;

	/** 比较器给出的成败。 */
	bool bSuccess = false;

	/** 只有成功时为 true。失败的来源记录仍在，但效果不生效。 */
	bool bEffectTriggered = false;

	/** 成功时等于来源上的效果 ID。 */
	FString EffectId;

	/** Step 16 的诊断。强制结果含 ForcedTest。 */
	FString Diagnostic;

	/** 这个来源自己的汇总日志。 */
	TArray<FString> Log;
};

/**
 * 定点修正流水线。
 * 职责：先把全部固定和相对增量加总，再做一次乘除和舍入，最后处理取高、取低和覆盖。
 * 依赖：无随机数。独立判定才调用 FHeroKillPermyriad。
 * 生命周期边界：静态入口。
 */
class HEROKILLCORE_API FHeroKillProbPipeline
{
public:
	/**
	 * 把基础值和一组修正汇总成最终阈值。
	 * 参数：Base - b；Modifiers - 当前有效修正，顺序不影响结果；OutResult - 最终值、舍入值和日志；OutError - 冲突或溢出原因。
	 * 返回值：汇总成功返回 true。Σr 小于 -10000、最坏中间积溢出或取高大于取低时返回 false。
	 */
	static bool TryEvaluate(int32 Base, const TArray<FHeroKillProbModifier>& Modifiers, FHeroKillProbPipelineResult& OutResult, FString& OutError);

	/**
	 * 对多个来源分别汇总、分别抽数，并各留一条记录。
	 * 参数：Rng - 只可能推进技能流；Sources - 独立来源；Stats - 只累加自然判定；OutRecords - 与来源一一对应；OutError - 某个来源汇总或抽数失败的原因。
	 * 返回值：每个来源都完成时返回 true。失败时不保证记录完整。
	 */
	static bool TryResolveIndependent(
		FHeroKillBattleRng& Rng,
		const TArray<FHeroKillIndependentSource>& Sources,
		FHeroKillNaturalRollStats& Stats,
		TArray<FHeroKillIndependentRecord>& OutRecords,
		FString& OutError);
};
