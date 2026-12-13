// 版权与工程归属：HeroKill
// 职责：实现 Step 17 无头用例 HeroKill.S17.*。精确复验定点算例、槽位顺序无关、
//       半值舍入、冲突和覆盖决胜，以及两次独立判定的四组合成败。
// 依赖：定点流水线和 Step 16 比较器。不覆盖七级漏斗或 10 万次模拟。
// 生命周期边界：Editor 测试运行期执行，纯内存。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Probability/HeroKillBattleRng.h"
#include "Probability/HeroKillProbPipeline.h"

namespace HeroKillS17TestInternal
{
	FHeroKillProbModifier Make(const TCHAR* Key, const TCHAR* Id, uint8 Op, int32 Amount, int32 Priority = 0)
	{
		FHeroKillProbModifier Modifier;
		Modifier.StableSourceKey = Key;
		Modifier.ModifierId = Id;
		Modifier.Op = Op;
		Modifier.Amount = Amount;
		Modifier.Priority = Priority;
		return Modifier;
	}

	int32 Evaluate(FAutomationTestBase& Test, int32 Base, const TArray<FHeroKillProbModifier>& Modifiers, FHeroKillProbPipelineResult* OutResult = nullptr)
	{
		FHeroKillProbPipelineResult Result;
		FString Error;
		Test.TestTrue(TEXT("汇总应成功"), FHeroKillProbPipeline::TryEvaluate(Base, Modifiers, Result, Error));
		if (OutResult != nullptr)
		{
			*OutResult = Result;
		}
		return Result.Final;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS17PipelineTest,
	"HeroKill.S17.Pipeline.CanonicalCasesAndTieBreak",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * b=3000 的定稿算例，外加半值舍入、冲突和同优先级覆盖的字典序。
 */
bool FHeroKillS17PipelineTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS17TestInternal;
	TestEqual(TEXT("单加 2000 应为 5000"), Evaluate(*this, 3000, { Make(TEXT("A"), TEXT("d"), 0, 2000) }), 5000);
	TestEqual(TEXT("单相对 +2000 应为 3600"), Evaluate(*this, 3000, { Make(TEXT("A"), TEXT("r"), 1, 2000) }), 3600);
	TestEqual(TEXT("取高 2000 仍应为 3000"), Evaluate(*this, 3000, { Make(TEXT("A"), TEXT("floor"), 2, 2000) }), 3000);
	TestEqual(TEXT("覆盖 2000 应为 2000"), Evaluate(*this, 3000, { Make(TEXT("A"), TEXT("over"), 4, 2000, 1) }), 2000);
	TestEqual(TEXT("双相对各 +2000 应为 4200"), Evaluate(*this, 3000, { Make(TEXT("A"), TEXT("r1"), 1, 2000), Make(TEXT("B"), TEXT("r2"), 1, 2000) }), 4200);

	const TArray<FHeroKillProbModifier> FlatThenRelative = { Make(TEXT("B"), TEXT("flat"), 0, 2000), Make(TEXT("A"), TEXT("rel"), 1, 2000) };
	const TArray<FHeroKillProbModifier> RelativeThenFlat = { Make(TEXT("A"), TEXT("rel"), 1, 2000), Make(TEXT("B"), TEXT("flat"), 0, 2000) };
	FHeroKillProbPipelineResult FirstOrder;
	FHeroKillProbPipelineResult SecondOrder;
	TestEqual(TEXT("先固定后相对应为 6000"), Evaluate(*this, 3000, FlatThenRelative, &FirstOrder), 6000);
	TestEqual(TEXT("先相对后固定也应为 6000"), Evaluate(*this, 3000, RelativeThenFlat, &SecondOrder), 6000);
	int32 IndexA = INDEX_NONE;
	int32 IndexB = INDEX_NONE;
	for (int32 Index = 0; Index < FirstOrder.Log.Num(); ++Index)
	{
		if (FirstOrder.Log[Index].Contains(TEXT("键=A/rel")))
		{
			IndexA = Index;
		}
		if (FirstOrder.Log[Index].Contains(TEXT("键=B/flat")))
		{
			IndexB = Index;
		}
	}
	TestTrue(TEXT("日志应按稳定键把 A 排在 B 前"), IndexA != INDEX_NONE && IndexB != INDEX_NONE && IndexA < IndexB);
	TestEqual(TEXT("两种放入顺序的日志应相同"), FirstOrder.Log.Num(), SecondOrder.Log.Num());
	for (int32 Index = 0; Index < FirstOrder.Log.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("第 %d 行日志应与顺序无关"), Index), FirstOrder.Log[Index], SecondOrder.Log[Index]);
	}

	FHeroKillProbPipelineResult PositiveHalf;
	FString Error;
	TestTrue(TEXT("正半值应能汇总"), FHeroKillProbPipeline::TryEvaluate(1, { Make(TEXT("A"), TEXT("r"), 1, -5000) }, PositiveHalf, Error));
	TestEqual(TEXT("正 0.5 应远离零舍入为 1"), PositiveHalf.Rounded, static_cast<int64>(1));
	TestEqual(TEXT("正半值最终仍是 1"), PositiveHalf.Final, 1);
	FHeroKillProbPipelineResult NegativeHalf;
	TestTrue(TEXT("负半值应能汇总"), FHeroKillProbPipeline::TryEvaluate(-1, { Make(TEXT("A"), TEXT("r"), 1, -5000) }, NegativeHalf, Error));
	TestEqual(TEXT("负 0.5 应远离零舍入为 -1"), NegativeHalf.Rounded, static_cast<int64>(-1));
	TestEqual(TEXT("负半值截断后最终为 0"), NegativeHalf.Final, 0);

	FHeroKillProbPipelineResult Conflict;
	TestFalse(TEXT("取高大于取低应报错"), FHeroKillProbPipeline::TryEvaluate(3000, { Make(TEXT("A"), TEXT("floor"), 2, 5000), Make(TEXT("B"), TEXT("cap"), 3, 2000) }, Conflict, Error));
	TestTrue(TEXT("冲突原因应写明取高大于取低"), Error.Contains(TEXT("冲突")));
	FHeroKillProbPipelineResult RelativeTooLow;
	TestFalse(TEXT("相对和小于 -10000 应报错"), FHeroKillProbPipeline::TryEvaluate(3000, { Make(TEXT("A"), TEXT("r"), 1, -10001) }, RelativeTooLow, Error));

	FHeroKillProbPipelineResult Tie;
	TestTrue(TEXT("同优先级覆盖应能汇总"), FHeroKillProbPipeline::TryEvaluate(3000, {
		Make(TEXT("B"), TEXT("z"), 4, 111, 7),
		Make(TEXT("A"), TEXT("m"), 4, 222, 7)
	}, Tie, Error));
	TestEqual(TEXT("同优先级应取来源键较小的覆盖值"), Tie.Final, 222);
	TestTrue(TEXT("日志应写明选中 A/m"), Tie.Log.Contains(TEXT("覆盖=A/m")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS17IndependentTest,
	"HeroKill.S17.Independent.FourOutcomePairs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 两个来源各自算阈值、各自抽数。四组合成败都留下两条来源记录。
 */
bool FHeroKillS17IndependentTest::RunTest(const FString& Parameters)
{
	const TArray<TPair<int32, int32>> Samples = {
		TPair<int32, int32>(0, 0),
		TPair<int32, int32>(0, 2000),
		TPair<int32, int32>(3000, 0),
		TPair<int32, int32>(3000, 2000)
	};
	const TArray<TPair<bool, bool>> Expected = {
		TPair<bool, bool>(true, true),
		TPair<bool, bool>(true, false),
		TPair<bool, bool>(false, true),
		TPair<bool, bool>(false, false)
	};
	for (int32 Index = 0; Index < Samples.Num(); ++Index)
	{
		FHeroKillIndependentSource First;
		First.SourceId = TEXT("SRC_A");
		First.Base = 3000;
		First.EffectId = TEXT("EFF_A");
		First.Force = EHeroKillPermyriadForce::Sample;
		First.ForcedSample = Samples[Index].Key;
		FHeroKillIndependentSource Second;
		Second.SourceId = TEXT("SRC_B");
		Second.Base = 2000;
		Second.EffectId = TEXT("EFF_B");
		Second.Force = EHeroKillPermyriadForce::Sample;
		Second.ForcedSample = Samples[Index].Value;
		FHeroKillBattleRng Rng(17ULL);
		const uint64 SkillBefore = Rng.GetSkillStream().GetRawDrawsConsumed();
		FHeroKillNaturalRollStats Stats;
		TArray<FHeroKillIndependentRecord> Records;
		FString Error;
		TestTrue(FString::Printf(TEXT("第 %d 组独立判定应完成"), Index), FHeroKillProbPipeline::TryResolveIndependent(Rng, { First, Second }, Stats, Records, Error));
		TestEqual(TEXT("应保留两条来源记录"), Records.Num(), 2);
		TestEqual(TEXT("第一条来源应是 A"), Records[0].SourceId, FString(TEXT("SRC_A")));
		TestEqual(TEXT("第二条来源应是 B"), Records[1].SourceId, FString(TEXT("SRC_B")));
		TestEqual(TEXT("A 的阈值应为 3000"), Records[0].Threshold, 3000);
		TestEqual(TEXT("B 的阈值应为 2000"), Records[1].Threshold, 2000);
		TestEqual(TEXT("A 的成败应符合样本"), Records[0].bSuccess, Expected[Index].Key);
		TestEqual(TEXT("B 的成败应符合样本"), Records[1].bSuccess, Expected[Index].Value);
		TestEqual(TEXT("A 的效果只在成功时生效"), Records[0].bEffectTriggered, Expected[Index].Key);
		TestEqual(TEXT("B 的效果只在成功时生效"), Records[1].bEffectTriggered, Expected[Index].Value);
		TestNotEqual(TEXT("两条日志不应是同一条记录"), Records[0].Log.Num() > 0 && Records[1].Log.Num() > 0, false);
		TestEqual(TEXT("指定样本不推进技能流"), Rng.GetSkillStream().GetRawDrawsConsumed(), SkillBefore);
		TestEqual(TEXT("指定样本不进入自然分母"), Stats.Attempts, 0);
	}

	FHeroKillIndependentSource NaturalA;
	NaturalA.SourceId = TEXT("SRC_NAT_A");
	NaturalA.Base = 5000;
	NaturalA.EffectId = TEXT("EFF_NAT_A");
	FHeroKillIndependentSource NaturalB;
	NaturalB.SourceId = TEXT("SRC_NAT_B");
	NaturalB.Base = 5000;
	NaturalB.EffectId = TEXT("EFF_NAT_B");
	FHeroKillBattleRng NaturalRng(18ULL);
	const uint64 Before = NaturalRng.GetSkillStream().GetRawDrawsConsumed();
	FHeroKillNaturalRollStats NaturalStats;
	TArray<FHeroKillIndependentRecord> NaturalRecords;
	FString Error;
	TestTrue(TEXT("两次自然独立判定应完成"), FHeroKillProbPipeline::TryResolveIndependent(NaturalRng, { NaturalA, NaturalB }, NaturalStats, NaturalRecords, Error));
	TestEqual(TEXT("自然路径也应留下两条记录"), NaturalRecords.Num(), 2);
	TestTrue(TEXT("两次自然抽数应推进技能流"), NaturalRng.GetSkillStream().GetRawDrawsConsumed() > Before);
	TestEqual(TEXT("两次自然判定计入分母"), NaturalStats.Attempts, 2);
	return true;
}
