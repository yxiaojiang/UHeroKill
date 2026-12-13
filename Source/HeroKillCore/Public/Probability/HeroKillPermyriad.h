// 版权与工程归属：HeroKill
// 职责：声明万分比阈值校验、技能流比较和测试态强制结果。全部使用整数，不用浮点。
// 依赖：对局技能随机流。不汇总槽位修正，也不做多次独立判定。
// 生命周期边界：统计由调用方持有。强制结果不写进自然统计。

#pragma once

#include "CoreMinimal.h"

class FHeroKillBattleRng;

/**
 * 一次判定是自然抽数还是测试注入。
 * 职责：把会计入口分开。ForcedTest 不进自然触发率。
 */
enum class EHeroKillPermyriadKind : uint8
{
	/** 走技能随机流，或 0 与 10000 的确定结果。计入自然分母。 */
	Natural,

	/** 测试夹具注入。不推进技能流，也不计入自然统计。 */
	ForcedTest
};

/**
 * 测试夹具可以指定的强制方式。
 * 职责：只描述这一次调用。不是正式对局 UI 的开关。
 */
enum class EHeroKillPermyriadForce : uint8
{
	/** 按阈值自然判定。 */
	None,

	/** 直接成功。 */
	Success,

	/** 直接失败。 */
	Fail,

	/** 使用调用方给出的样本 u，仍按 u < k 比较。 */
	Sample
};

/**
 * 自然判定统计。
 * 职责：记录有效自然判定次数和其中的成功次数。强制结果不写这里。
 * 依赖：无。
 * 生命周期边界：调用方持有，跨多次 TryRoll 累加。
 */
struct HEROKILLCORE_API FHeroKillNaturalRollStats
{
	/** 有效自然判定分母。含阈值为 0 和 10000 的确定结果。 */
	int32 Attempts = 0;

	/** 自然成功次数。 */
	int32 Successes = 0;
};

/**
 * 一次万分比判定的请求。
 * 职责：带上最终阈值、技能或事件标识，以及可选的测试注入。
 * 依赖：无。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillPermyriadRequest
{
	/** 最终阈值 k，合法范围 0..10000。 */
	int32 Threshold = 0;

	/** 这次判定对应的技能。测试注入按它定位，不接到正式 UI。 */
	FString SkillId;

	/** 这次判定对应的事件。可以和技能一起使用。 */
	FString EventId;

	/** 测试夹具的强制方式。正式调用保持 None。 */
	EHeroKillPermyriadForce Force = EHeroKillPermyriadForce::None;

	/** Force 为 Sample 时使用的 u，必须落在 0..9999。 */
	int32 ForcedSample = 0;
};

/**
 * 一次万分比判定的结果。
 * 职责：给出是否成功、有没有消耗技能流，以及诊断标签。
 * 依赖：无。
 * 生命周期边界：返回值。
 */
struct HEROKILLCORE_API FHeroKillPermyriadResult
{
	/** 这次判定是否成功。 */
	bool bSuccess = false;

	/** 自然中间阈值才会消耗技能流。0、10000 和强制结果都是 false。 */
	bool bConsumedSkillStream = false;

	/** 自然或 ForcedTest。 */
	EHeroKillPermyriadKind Kind = EHeroKillPermyriadKind::Natural;

	/** 实际比较用的 u。确定成功或确定失败时为 -1。 */
	int32 SampleU = -1;

	/** 强制结果时为 ForcedTest，自然结果为空。 */
	FString Diagnostic;
};

/**
 * 万分比比较器。
 * 职责：校验 0..10000，并用技能流做 u < k 的整数比较。
 * 依赖：FHeroKillBattleRng 的技能流。抽数只调用已有的无偏拒绝采样。
 * 生命周期边界：静态入口。不拥有随机流。
 */
class HEROKILLCORE_API FHeroKillPermyriad
{
public:
	/**
	 * 校验一个配置里的万分比。
	 * 参数：Value - 基础概率、下限、上限或覆盖值；OutError - 越界原因。
	 * 返回值：0..10000 返回 true。小于 0 或大于 10000 返回 false。
	 */
	static bool TryAccept(int32 Value, FString& OutError);

	/**
	 * 比较一个已经给定的样本。只用于 0 < k < 10000 且 u 在 0..9999。
	 * 参数：SampleU、Threshold、bSuccess - 严格 u < k 时为 true；OutError - 参数越界原因。
	 * 返回值：参数合法返回 true。这个函数不抽随机数。
	 */
	static bool TryCompareSample(int32 SampleU, int32 Threshold, bool& bSuccess, FString& OutError);

	/**
	 * 做一次判定。
	 * 参数：Rng - 只可能推进它的技能流；Request - 阈值和可选强制；Stats - 只累加自然判定；OutResult - 结果；OutError - 阈值或样本不合法时的原因。
	 * 返回值：判定完成返回 true。失败时不改随机流，也不改统计。
	 */
	static bool TryRoll(
		FHeroKillBattleRng& Rng,
		const FHeroKillPermyriadRequest& Request,
		FHeroKillNaturalRollStats& Stats,
		FHeroKillPermyriadResult& OutResult,
		FString& OutError);
};
