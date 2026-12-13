// 版权与工程归属：HeroKill
// 职责：实现固定版本纯整数 PCG32（XSH-RR）状态推进、无偏拒绝采样阈值计算与采样循环。
// 依赖：HeroKillPcg32.h。
// 生命周期边界：纯无状态计算与值语义成员函数，零堆分配、零浮点运算。

#include "Probability/HeroKillPcg32.h"

FHeroKillPcg32::FHeroKillPcg32(uint64 InSeed, uint64 InStreamId)
{
	Reset(InSeed, InStreamId);
}

void FHeroKillPcg32::Reset(uint64 InSeed, uint64 InStreamId)
{
	Seed = InSeed;
	StreamId = InStreamId;
	State = 0ULL;
	// 增量必须为奇数以保证完整 2^64 周期；使用 StreamId 低 63 位左移 1 位再置最低位为 1
	Increment = (InStreamId << 1ULL) | 1ULL;
	RawDrawsConsumed = 0ULL;

	// 标准 PCG32 两步热身（pcg32_srandom_r）：先推进一次再混入 Seed，最后再推进一次消除初始偏差
	AdvanceStateOnly();
	State += InSeed;
	AdvanceStateOnly();
}

void FHeroKillPcg32::AdvanceStateOnly()
{
	State = State * LcgMultiplier + Increment;
}

uint32 FHeroKillPcg32::NextUInt32()
{
	const uint64 OldState = State;
	State = OldState * LcgMultiplier + Increment;
	++RawDrawsConsumed;

	// XSH-RR 输出置换：先异或右移压缩为 32 位，再按高 5 位做无符号循环右移
	const uint32 XorShifted = static_cast<uint32>(((OldState >> 18ULL) ^ OldState) >> 27ULL);
	const uint32 Rot = static_cast<uint32>(OldState >> 59ULL);
	// 使用 (0u - Rot) & 31u 替代 -Rot，避免 MSVC C4146 无符号一元负号告警并保持完全等价
	const uint32 LeftShift = (0u - Rot) & 31u;
	return (XorShifted >> Rot) | (XorShifted << LeftShift);
}

bool FHeroKillPcg32::TryComputeRejectionThreshold(uint64 Bound, uint64& OutThresholdL)
{
	if (Bound == 0ULL || Bound > RawSpaceSize)
	{
		OutThresholdL = 0ULL;
		return false;
	}

	// 使用纯 uint64 计算 L = 2^32 - (2^32 mod n)，避免 32 位溢出与任何浮点误差
	OutThresholdL = RawSpaceSize - (RawSpaceSize % Bound);
	return true;
}

bool FHeroKillPcg32::TryDrawUniformFromSource(
	uint64 Bound,
	TFunctionRef<bool(uint32&)> NextRawFn,
	FHeroKillUniformDrawResult& OutResult)
{
	OutResult = FHeroKillUniformDrawResult();

	uint64 ThresholdL = 0ULL;
	if (!TryComputeRejectionThreshold(Bound, ThresholdL))
	{
		return false;
	}
	OutResult.ThresholdL = ThresholdL;

	while (true)
	{
		uint32 RawSample = 0u;
		if (!NextRawFn(RawSample))
		{
			return false;
		}
		++OutResult.RawDrawsUsed;

		// 仅接受严格小于阈值 L 的样本，确保 [0, Bound) 内每个桶的原像数量完全相等
		if (static_cast<uint64>(RawSample) < ThresholdL)
		{
			OutResult.Value = static_cast<uint32>(static_cast<uint64>(RawSample) % Bound);
			return true;
		}
		++OutResult.RejectedCount;
	}
}

bool FHeroKillPcg32::TryNextUniform(uint64 Bound, uint32& OutValue, FHeroKillUniformDrawResult* OutDetail)
{
	FHeroKillUniformDrawResult LocalResult;
	const bool bOk = TryDrawUniformFromSource(
		Bound,
		[this](uint32& OutRaw) -> bool
		{
			OutRaw = NextUInt32();
			return true;
		},
		LocalResult);

	if (OutDetail != nullptr)
	{
		*OutDetail = LocalResult;
	}
	if (!bOk)
	{
		OutValue = 0u;
		return false;
	}
	OutValue = LocalResult.Value;
	return true;
}
