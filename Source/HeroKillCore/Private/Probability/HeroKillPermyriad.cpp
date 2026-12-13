// 版权与工程归属：HeroKill
// 职责：实现万分比比较。中间阈值只从技能流抽取 [0, 9999]，成功条件是严格小于阈值。
// 依赖：HeroKillPermyriad.h、HeroKillBattleRng.h。不使用浮点，也不新造随机源。
// 生命周期边界：参数不合法时随机流和自然统计都保持原样。

#include "Probability/HeroKillPermyriad.h"

#include "Probability/HeroKillBattleRng.h"

bool FHeroKillPermyriad::TryAccept(int32 Value, FString& OutError)
{
	if (Value < 0 || Value > 10000)
	{
		OutError = FString::Printf(TEXT("万分比 %d 超出 0 到 10000"), Value);
		return false;
	}
	OutError.Reset();
	return true;
}

bool FHeroKillPermyriad::TryCompareSample(int32 SampleU, int32 Threshold, bool& bSuccess, FString& OutError)
{
	if (SampleU < 0 || SampleU > 9999)
	{
		OutError = FString::Printf(TEXT("样本 u=%d 不在 0 到 9999"), SampleU);
		return false;
	}
	if (Threshold <= 0 || Threshold >= 10000)
	{
		OutError = TEXT("样本比较只用于 0 和 10000 之间的阈值");
		return false;
	}
	// 闭区间里的 u 必须严格小于 k。u == k 算失败。
	bSuccess = SampleU < Threshold;
	OutError.Reset();
	return true;
}

bool FHeroKillPermyriad::TryRoll(
	FHeroKillBattleRng& Rng,
	const FHeroKillPermyriadRequest& Request,
	FHeroKillNaturalRollStats& Stats,
	FHeroKillPermyriadResult& OutResult,
	FString& OutError)
{
	OutResult = FHeroKillPermyriadResult();
	if (!TryAccept(Request.Threshold, OutError))
	{
		return false;
	}

	if (Request.Force != EHeroKillPermyriadForce::None)
	{
		OutResult.Kind = EHeroKillPermyriadKind::ForcedTest;
		OutResult.Diagnostic = TEXT("ForcedTest");
		OutResult.bConsumedSkillStream = false;
		if (Request.Force == EHeroKillPermyriadForce::Success)
		{
			OutResult.bSuccess = true;
			OutError.Reset();
			return true;
		}
		if (Request.Force == EHeroKillPermyriadForce::Fail)
		{
			OutResult.bSuccess = false;
			OutError.Reset();
			return true;
		}
		if (Request.Force != EHeroKillPermyriadForce::Sample)
		{
			OutError = TEXT("未知的测试注入方式");
			return false;
		}
		bool bSuccess = false;
		if (Request.Threshold == 0)
		{
			bSuccess = false;
		}
		else if (Request.Threshold == 10000)
		{
			if (Request.ForcedSample < 0 || Request.ForcedSample > 9999)
			{
				OutError = FString::Printf(TEXT("样本 u=%d 不在 0 到 9999"), Request.ForcedSample);
				return false;
			}
			bSuccess = true;
		}
		else if (!TryCompareSample(Request.ForcedSample, Request.Threshold, bSuccess, OutError))
		{
			return false;
		}
		OutResult.bSuccess = bSuccess;
		OutResult.SampleU = Request.ForcedSample;
		OutError.Reset();
		return true;
	}

	if (Request.Threshold == 0 || Request.Threshold == 10000)
	{
		// 两端是确定结果。仍然算一次自然判定，但不抽技能流。
		OutResult.bSuccess = Request.Threshold == 10000;
		OutResult.bConsumedSkillStream = false;
		OutResult.Kind = EHeroKillPermyriadKind::Natural;
		Stats.Attempts += 1;
		if (OutResult.bSuccess)
		{
			Stats.Successes += 1;
		}
		OutError.Reset();
		return true;
	}

	uint32 Sample = 0u;
	if (!Rng.GetSkillStream().TryNextUniform(10000ULL, Sample))
	{
		OutError = TEXT("技能流无法抽出 0 到 9999 的样本");
		return false;
	}
	bool bSuccess = false;
	if (!TryCompareSample(static_cast<int32>(Sample), Request.Threshold, bSuccess, OutError))
	{
		return false;
	}
	OutResult.bSuccess = bSuccess;
	OutResult.bConsumedSkillStream = true;
	OutResult.Kind = EHeroKillPermyriadKind::Natural;
	OutResult.SampleU = static_cast<int32>(Sample);
	Stats.Attempts += 1;
	if (bSuccess)
	{
		Stats.Successes += 1;
	}
	OutError.Reset();
	return true;
}
