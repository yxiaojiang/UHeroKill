// 版权与工程归属：HeroKill
// 职责：实现 Step 18 无头用例 HeroKill.S18.*。核对七级漏斗不串账，
//       并对 1500、3000、5000 三组各跑真实 10 万次自然试验。
// 依赖：漏斗、技能流比较器。UObject 计数只在本测试模块读取。
// 生命周期边界：Editor 测试运行期执行。循环内不创建 UObject。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Probability/HeroKillFunnel.h"
#include "UObject/UObjectArray.h"

namespace HeroKillS18TestInternal
{
	/** 每组试验次数。必须是 10 万，不能用更少的次数代替。 */
	constexpr int32 TrialsPerThreshold = 100000;

	constexpr uint64 BatchSeed = 180018ULL;

	bool WithinFiveSigma(int32 Successes, int32 Trials, int32 Threshold)
	{
		const double Probability = static_cast<double>(Threshold) / 10000.0;
		const double SampleCount = static_cast<double>(Trials);
		const double Bound = 5.0 * FMath::Sqrt(Probability * (1.0 - Probability) / SampleCount);
		const double Observed = static_cast<double>(Successes) / SampleCount;
		return FMath::Abs(Observed - Probability) <= Bound;
	}

	int32 CountMismatches(const TArray<uint8>& Left, const TArray<uint8>& Right)
	{
		if (Left.Num() != Right.Num())
		{
			return FMath::Max(Left.Num(), Right.Num());
		}
		int32 Mismatches = 0;
		for (int32 Index = 0; Index < Left.Num(); ++Index)
		{
			if (Left[Index] != Right[Index])
			{
				Mismatches += 1;
			}
		}
		return Mismatches;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS18FunnelTest,
	"HeroKill.S18.Funnel.FivePathsDoNotMixDenominators",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 条件跳过、放弃、失败、成功但目标失效、成功生效，外加一次强制注入。自然分母只含真正的自然判定。
 */
bool FHeroKillS18FunnelTest::RunTest(const FString& Parameters)
{
	FHeroKillFunnelKey Key;
	Key.SourceId = TEXT("SRC_FUNNEL");
	Key.Level = 1;
	Key.JudgmentUnit = TEXT("按次");
	Key.FinalThreshold = 3000;
	FHeroKillFunnel Funnel;
	TestEqual(TEXT("空分组应没有有效判定"), Funnel.FormatNaturalRate(Key), FString(TEXT("无有效判定")));

	Funnel.Record(Key, EHeroKillFunnelPath::ConditionSkipped);
	Funnel.Record(Key, EHeroKillFunnelPath::PlayerDeclined);
	Funnel.Record(Key, EHeroKillFunnelPath::NaturalFail);
	Funnel.Record(Key, EHeroKillFunnelPath::NaturalSuccessTargetLost);
	Funnel.Record(Key, EHeroKillFunnelPath::NaturalSuccessApplied);
	Funnel.Record(Key, EHeroKillFunnelPath::ForcedTest);
	const FHeroKillFunnelCounts* Counts = Funnel.Find(Key);
	TestNotNull(TEXT("分组应存在"), Counts);
	if (Counts == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("总事件应为 6"), Counts->TotalEvents, static_cast<int64>(6));
	TestEqual(TEXT("条件满足应排除条件跳过"), Counts->ConditionMet, static_cast<int64>(5));
	TestEqual(TEXT("通过限次应与条件满足一致"), Counts->PassedLimitAndCost, static_cast<int64>(5));
	TestEqual(TEXT("确认发动应排除放弃"), Counts->Confirmed, static_cast<int64>(4));
	TestEqual(TEXT("自然分母应只有三次真正判定"), Counts->NaturalJudgments, static_cast<int64>(3));
	TestEqual(TEXT("自然成功应是目标失效和生效这两次"), Counts->NaturalSuccesses, static_cast<int64>(2));
	TestEqual(TEXT("最终生效只有一次"), Counts->EffectsApplied, static_cast<int64>(1));
	TestEqual(TEXT("放弃应单独计数"), Counts->PlayerDeclines, static_cast<int64>(1));
	TestEqual(TEXT("目标失效应单独计数"), Counts->TargetLost, static_cast<int64>(1));
	TestEqual(TEXT("强制注入应单独计数"), Counts->ForcedInjections, static_cast<int64>(1));
	TestTrue(TEXT("后一级不应超过前一级"),
		Counts->TotalEvents >= Counts->ConditionMet
		&& Counts->ConditionMet >= Counts->PassedLimitAndCost
		&& Counts->PassedLimitAndCost >= Counts->Confirmed
		&& Counts->Confirmed >= Counts->NaturalJudgments
		&& Counts->NaturalJudgments >= Counts->NaturalSuccesses
		&& Counts->NaturalSuccesses >= Counts->EffectsApplied);
	TestEqual(TEXT("自然触发率应是 2/3"), Funnel.FormatNaturalRate(Key), FString(TEXT("2/3")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS18BatchTest,
	"HeroKill.S18.Batch.HundredThousandWithinFiveSigma",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 三组各 10 万次必须落在 5σ 内。同种子再跑，计数和逐次序列都相同，并且不增加 UObject。
 */
bool FHeroKillS18BatchTest::RunTest(const FString& Parameters)
{
	const int32 Thresholds[] = { 1500, 3000, 5000 };
	const int32 LiveBefore = GUObjectArray.GetObjectArrayNumMinusAvailable();
	const int32 SlotsBefore = GUObjectArray.GetObjectArrayNum();
	for (const int32 Threshold : Thresholds)
	{
		FHeroKillNaturalBatchResult First;
		FHeroKillNaturalBatchResult Second;
		FString Error;
		TestTrue(FString::Printf(TEXT("阈值 %d 的第一次 10 万次应完成"), Threshold), FHeroKillNaturalBatch::TryRun(HeroKillS18TestInternal::BatchSeed, Threshold, HeroKillS18TestInternal::TrialsPerThreshold, First, Error));
		TestTrue(FString::Printf(TEXT("阈值 %d 的同种子复跑应完成"), Threshold), FHeroKillNaturalBatch::TryRun(HeroKillS18TestInternal::BatchSeed, Threshold, HeroKillS18TestInternal::TrialsPerThreshold, Second, Error));
		TestEqual(TEXT("试验次数应为 10 万"), First.Trials, HeroKillS18TestInternal::TrialsPerThreshold);
		TestEqual(TEXT("序列长度应为 10 万"), First.Outcomes.Num(), HeroKillS18TestInternal::TrialsPerThreshold);
		TestEqual(TEXT("复跑成功次数应相同"), First.Successes, Second.Successes);
		TestEqual(TEXT("复跑技能流消费应相同"), First.SkillDrawsConsumed, Second.SkillDrawsConsumed);
		TestEqual(TEXT("复跑序列应逐项相同"), HeroKillS18TestInternal::CountMismatches(First.Outcomes, Second.Outcomes), 0);
		TestTrue(FString::Printf(TEXT("阈值 %d 的偏差应落在 5σ 内"), Threshold), HeroKillS18TestInternal::WithinFiveSigma(First.Successes, First.Trials, Threshold));
	}
	TestEqual(TEXT("批量试验后已占用 UObject 数应不变"), GUObjectArray.GetObjectArrayNumMinusAvailable(), LiveBefore);
	TestEqual(TEXT("批量试验后 UObject 槽位数应不变"), GUObjectArray.GetObjectArrayNum(), SlotsBefore);
	return true;
}
