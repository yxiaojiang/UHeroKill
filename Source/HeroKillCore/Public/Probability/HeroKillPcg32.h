// 版权与工程归属：HeroKill
// 职责：定义固定算法版本的纯整数 PCG32（XSH-RR）确定性随机数生成器及无偏拒绝采样 [0, n) 接口。
// 依赖：仅依赖 UE Core 基础类型与 TFunctionRef，严禁调用 FRandomStream::RandHelper 或 std::uniform_int_distribution。
// 生命周期边界：纯 C++ 值类型，无 UObject 与堆内存分配，可按值拷贝或嵌入对局随机管理器。

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

/**
 * 单次无偏范围采样 [0, Bound) 的结构化结果。
 * 职责：向调用方与诊断日志暴露采样输出值、本次底层流消费次数、拒绝重抽次数与阈值 L。
 * 依赖：纯无符号整数 POD 字段。
 * 生命周期边界：值语义，随栈或日志对象自动销毁。
 */
struct HEROKILLCORE_API FHeroKillUniformDrawResult
{
	/** 映射到 [0, Bound) 的无偏随机整数结果。 */
	uint32 Value = 0u;

	/** 本次范围采样实际消耗底层 uint32 流的步数（成功时至少为 1）。 */
	uint32 RawDrawsUsed = 0u;

	/** 本次采样中因落入 [L, 2^32) 而被拒绝重抽的次数（成功时等于 RawDrawsUsed - 1）。 */
	uint32 RejectedCount = 0u;

	/** 本次使用的拒绝阈值 L = 2^32 - (2^32 mod Bound)。 */
	uint64 ThresholdL = 0ULL;
};

/**
 * 固定版本纯整数 PCG32（PCG-XSH-RR）确定性随机数生成器。
 * 职责：以显式无符号位宽（uint64 状态、uint32 输出）提供跨平台/跨编译一致的伪随机序列、精确消费计数与无偏拒绝采样。
 * 依赖：仅依赖 UE Core 基础整型定义，零外部库与浮点运算。
 * 生命周期边界：纯 C++ 值类型，构造即完成标准两步热身，生命周期由持有者管理。
 */
class HEROKILLCORE_API FHeroKillPcg32
{
public:
	/** 固定算法版本号（变更算法或常量时必须递增）。 */
	static constexpr uint32 AlgorithmVersion = 1u;

	/** 固定算法名称标识。 */
	static constexpr const TCHAR* AlgorithmName = TEXT("PCG32-XSH-RR-v1");

	/** 标准 PCG32 线性同余乘数。 */
	static constexpr uint64 LcgMultiplier = 6364136223846793005ULL;

	/** uint32 原始输出空间大小 2^32（4294967296）。 */
	static constexpr uint64 RawSpaceSize = 1ULL << 32;

	/**
	 * 构造并初始化 PCG32 实例。
	 * @param InSeed 初始种子（uint64）。
	 * @param InStreamId 流序列标识（使用低 63 位派生奇数增量，互异流拥有独立序列）。
	 */
	explicit FHeroKillPcg32(uint64 InSeed = 0ULL, uint64 InStreamId = 1ULL);

	/**
	 * 以新的种子与流标识重置内部状态，并将消费计数归零。
	 * @param InSeed 新种子。
	 * @param InStreamId 新流序列标识（低 63 位有效）。
	 */
	void Reset(uint64 InSeed, uint64 InStreamId);

	/**
	 * 推进状态一步并输出下一个原始 uint32 随机数，同时将 RawDrawsConsumed 加 1。
	 * @return 均匀分布于 [0, 2^32 - 1] 的原始无符号 32 位整数。
	 */
	uint32 NextUInt32();

	/**
	 * 使用无偏拒绝采样抽取 [0, Bound) 内的均匀整数（1 <= Bound <= 2^32）。
	 * @param Bound 上界（开区间，合法范围为 1..4294967296；非法时返回 false 且不推进随机流）。
	 * @param OutValue 成功时输出采样值。
	 * @param OutDetail 可选输出本次采样的消费步数、拒绝次数与阈值 L。
	 * @return 参数合法且采样成功返回 true；Bound 越界返回 false。
	 */
	bool TryNextUniform(uint64 Bound, uint32& OutValue, FHeroKillUniformDrawResult* OutDetail = nullptr);

	/**
	 * 计算 [0, Bound) 无偏拒绝采样的阈值 L = 2^32 - (2^32 mod Bound)。
	 * @param Bound 上界（合法范围为 1..2^32）。
	 * @param OutThresholdL 成功时输出阈值 L（例如 Bound=10000 时 L=4294960000）。
	 * @return Bound 在 [1, 2^32] 内返回 true，否则返回 false。
	 */
	static bool TryComputeRejectionThreshold(uint64 Bound, uint64& OutThresholdL);

	/**
	 * 基于外部原始 uint32 供给回调执行无偏拒绝采样（便于测试注入边界样本验证 L-1 / L / 2^32-1 行为）。
	 * @param Bound 上界（合法范围为 1..2^32）。
	 * @param NextRawFn 每次调用产出下一个 uint32；若返回 false 表示外部样本源耗尽，立即中止并返回 false。
	 * @param OutResult 输出本次采样结果（即使外部源耗尽也会如实保留已消费与已拒绝计数）。
	 * @return 采样成功返回 true；Bound 非法或外部源耗尽返回 false。
	 */
	static bool TryDrawUniformFromSource(
		uint64 Bound,
		TFunctionRef<bool(uint32&)> NextRawFn,
		FHeroKillUniformDrawResult& OutResult);

	/** 获取初始化时传入的种子。 */
	uint64 GetSeed() const { return Seed; }

	/** 获取初始化时传入的流标识。 */
	uint64 GetStreamId() const { return StreamId; }

	/** 获取当前已实际消费的底层 uint32 步数（不含初始化热身步）。 */
	uint64 GetRawDrawsConsumed() const { return RawDrawsConsumed; }

	/** 获取当前内部 LCG 状态（供确定性快照与诊断核对）。 */
	uint64 GetInternalState() const { return State; }

	/** 获取由 StreamId 派生的奇数 LCG 增量（供流隔离核对）。 */
	uint64 GetIncrement() const { return Increment; }

private:
	/** 仅推进内部 LCG 状态一步（不计入业务消费步数，仅用于标准两步热身）。 */
	void AdvanceStateOnly();

	uint64 Seed = 0ULL;
	uint64 StreamId = 1ULL;
	uint64 State = 0ULL;
	uint64 Increment = 3ULL;
	uint64 RawDrawsConsumed = 0ULL;
};
