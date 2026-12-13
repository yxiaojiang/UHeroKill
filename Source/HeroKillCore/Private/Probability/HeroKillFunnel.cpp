// 版权与工程归属：HeroKill
// 职责：实现七级漏斗记账，以及复用同一块结果缓冲区的自然试验。
// 依赖：HeroKillFunnel.h、HeroKillPermyriad.h、HeroKillBattleRng.h。
// 生命周期边界：放弃和强制注入不增加自然判定分母。批量循环只改预留数组。

#include "Probability/HeroKillFunnel.h"

#include "Probability/HeroKillBattleRng.h"
#include "Probability/HeroKillPermyriad.h"

void FHeroKillFunnel::Record(const FHeroKillFunnelKey& Key, EHeroKillFunnelPath Path)
{
	FHeroKillFunnelCounts* Counts = nullptr;
	for (TPair<FHeroKillFunnelKey, FHeroKillFunnelCounts>& Group : Groups)
	{
		if (Group.Key == Key)
		{
			Counts = &Group.Value;
			break;
		}
	}
	if (Counts == nullptr)
	{
		Groups.Add(TPair<FHeroKillFunnelKey, FHeroKillFunnelCounts>(Key, FHeroKillFunnelCounts()));
		Counts = &Groups.Last().Value;
	}

	Counts->TotalEvents += 1;
	if (Path == EHeroKillFunnelPath::ConditionSkipped)
	{
		return;
	}
	Counts->ConditionMet += 1;
	Counts->PassedLimitAndCost += 1;
	if (Path == EHeroKillFunnelPath::PlayerDeclined)
	{
		// 放弃发生在确认之前，所以不能进入判定分母。
		Counts->PlayerDeclines += 1;
		return;
	}
	Counts->Confirmed += 1;
	if (Path == EHeroKillFunnelPath::ForcedTest)
	{
		Counts->ForcedInjections += 1;
		return;
	}
	Counts->NaturalJudgments += 1;
	if (Path == EHeroKillFunnelPath::NaturalFail)
	{
		return;
	}
	Counts->NaturalSuccesses += 1;
	if (Path == EHeroKillFunnelPath::NaturalSuccessTargetLost)
	{
		Counts->TargetLost += 1;
		return;
	}
	Counts->EffectsApplied += 1;
}

const FHeroKillFunnelCounts* FHeroKillFunnel::Find(const FHeroKillFunnelKey& Key) const
{
	for (const TPair<FHeroKillFunnelKey, FHeroKillFunnelCounts>& Group : Groups)
	{
		if (Group.Key == Key)
		{
			return &Group.Value;
		}
	}
	return nullptr;
}

FString FHeroKillFunnel::FormatNaturalRate(const FHeroKillFunnelKey& Key) const
{
	const FHeroKillFunnelCounts* Counts = Find(Key);
	if (Counts == nullptr || Counts->NaturalJudgments == 0)
	{
		return TEXT("无有效判定");
	}
	return FString::Printf(TEXT("%lld/%lld"), Counts->NaturalSuccesses, Counts->NaturalJudgments);
}

bool FHeroKillNaturalBatch::TryRun(uint64 Seed, int32 Threshold, int32 Trials, FHeroKillNaturalBatchResult& OutResult, FString& OutError)
{
	OutResult = FHeroKillNaturalBatchResult();
	if (Trials <= 0)
	{
		OutError = TEXT("试验次数必须大于 0");
		return false;
	}
	if (Threshold <= 0 || Threshold >= 10000)
	{
		OutError = TEXT("批量自然试验的阈值必须在 1 到 9999 之间");
		return false;
	}

	FHeroKillBattleRng Rng(Seed);
	FHeroKillNaturalRollStats Stats;
	FHeroKillPermyriadRequest Request;
	Request.Threshold = Threshold;
	Request.SkillId = TEXT("BATCH");
	Request.EventId = TEXT("BATCH");
	OutResult.Outcomes.SetNumUninitialized(Trials);
	for (int32 Index = 0; Index < Trials; ++Index)
	{
		FHeroKillPermyriadResult Rolled;
		if (!FHeroKillPermyriad::TryRoll(Rng, Request, Stats, Rolled, OutError))
		{
			return false;
		}
		OutResult.Outcomes[Index] = Rolled.bSuccess ? static_cast<uint8>(1) : static_cast<uint8>(0);
	}
	OutResult.Threshold = Threshold;
	OutResult.Trials = Trials;
	OutResult.Successes = Stats.Successes;
	OutResult.SkillDrawsConsumed = Rng.GetSkillStream().GetRawDrawsConsumed();
	OutError.Reset();
	return true;
}
