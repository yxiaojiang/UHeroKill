// 版权与工程归属：HeroKill
// 职责：实现 Step 16 无头用例 HeroKill.S16.*。核验万分比越界、确定结果不耗技能流、
//       阈值 3000 的全量比较，以及强制结果不进入自然统计。
// 依赖：技能随机流和可选配置读取。不覆盖定点修正流水线。
// 生命周期边界：Editor 测试运行期执行，纯内存。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Probability/HeroKillBattleRng.h"
#include "Probability/HeroKillPermyriad.h"
#include "StaticData/HeroKillPermyriadJson.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS16ConfigTest,
	"HeroKill.S16.Config.RejectOutOfRangeAndKeepLegacy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 越界万分比报错。演示技能文件没有下限、上限和覆盖值时仍然通过。
 */
bool FHeroKillS16ConfigTest::RunTest(const FString& Parameters)
{
	FString Error;
	TestFalse(TEXT("小于 0 应被拒绝"), FHeroKillPermyriad::TryAccept(-1, Error));
	TestFalse(TEXT("大于 10000 应被拒绝"), FHeroKillPermyriad::TryAccept(10001, Error));
	TestTrue(TEXT("0 应被接受"), FHeroKillPermyriad::TryAccept(0, Error));
	TestTrue(TEXT("10000 应被接受"), FHeroKillPermyriad::TryAccept(10000, Error));
	TestFalse(TEXT("配置里的基础概率越界应报错"), FHeroKillPermyriadJson::TryValidateObject(TEXT("{\"baseProbBp\":10001}"), Error));
	TestFalse(TEXT("配置里的下限越界应报错"), FHeroKillPermyriadJson::TryValidateObject(TEXT("{\"minProbBp\":-1}"), Error));
	TestFalse(TEXT("配置里的覆盖值越界应报错"), FHeroKillPermyriadJson::TryValidateObject(TEXT("{\"overrideProbBp\":10001}"), Error));
	TestTrue(TEXT("没有这些字段的对象应通过"), FHeroKillPermyriadJson::TryValidateObject(TEXT("{}"), Error));

	FString SkillText;
	const FString SkillPath = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData/Skills/demo_skills.json"));
	TestTrue(TEXT("应能读到演示技能文件"), FFileHelper::LoadFileToString(SkillText, *SkillPath));
	TestFalse(TEXT("演示文件没有下限字段"), SkillText.Contains(TEXT("minProbBp")));
	TestFalse(TEXT("演示文件没有上限字段"), SkillText.Contains(TEXT("maxProbBp")));
	TestFalse(TEXT("演示文件没有覆盖值字段"), SkillText.Contains(TEXT("overrideProbBp")));
	int32 SkillCount = 0;
	TestTrue(TEXT("旧演示技能清单应仍能通过万分比校验"), FHeroKillPermyriadJson::TryValidateSkillList(SkillText, SkillCount, Error));
	TestEqual(TEXT("演示技能应为 5 条"), SkillCount, 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS16RollTest,
	"HeroKill.S16.Roll.BoundsZeroConsumeAndExhaustiveCompare",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 0 和 10000 不消耗技能流。u=2999 成功，u=3000 失败。0..9999 全部比较后恰好 3000 次成功。
 */
bool FHeroKillS16RollTest::RunTest(const FString& Parameters)
{
	bool bSuccess = false;
	FString Error;
	TestTrue(TEXT("2999 应小于 3000"), FHeroKillPermyriad::TryCompareSample(2999, 3000, bSuccess, Error) && bSuccess);
	TestTrue(TEXT("3000 的比较应完成"), FHeroKillPermyriad::TryCompareSample(3000, 3000, bSuccess, Error));
	TestFalse(TEXT("3000 不小于 3000，应失败"), bSuccess);

	int32 SuccessCount = 0;
	int32 CompareFailures = 0;
	for (int32 Sample = 0; Sample <= 9999; ++Sample)
	{
		bool bOne = false;
		if (!FHeroKillPermyriad::TryCompareSample(Sample, 3000, bOne, Error))
		{
			CompareFailures += 1;
			continue;
		}
		if (bOne)
		{
			SuccessCount += 1;
		}
	}
	TestEqual(TEXT("穷举中的每个样本都应可比较"), CompareFailures, 0);
	TestEqual(TEXT("10000 个样本里应恰好成功 3000 次"), SuccessCount, 3000);

	FHeroKillBattleRng Rng(16ULL);
	const uint64 SkillBefore = Rng.GetSkillStream().GetRawDrawsConsumed();
	const uint64 ShuffleBefore = Rng.GetShuffleStream().GetRawDrawsConsumed();
	const uint64 AiBefore = Rng.GetAiStream().GetRawDrawsConsumed();
	FHeroKillNaturalRollStats Stats;
	FHeroKillPermyriadRequest FailSure;
	FailSure.Threshold = 0;
	FailSure.SkillId = TEXT("SKILL_DEMO_PROB_EXTRA_DMG");
	FHeroKillPermyriadResult FailResult;
	TestTrue(TEXT("阈值 0 应完成"), FHeroKillPermyriad::TryRoll(Rng, FailSure, Stats, FailResult, Error));
	TestFalse(TEXT("阈值 0 应失败"), FailResult.bSuccess);
	TestFalse(TEXT("阈值 0 不消耗技能流"), FailResult.bConsumedSkillStream);
	FHeroKillPermyriadRequest PassSure = FailSure;
	PassSure.Threshold = 10000;
	FHeroKillPermyriadResult PassResult;
	TestTrue(TEXT("阈值 10000 应完成"), FHeroKillPermyriad::TryRoll(Rng, PassSure, Stats, PassResult, Error));
	TestTrue(TEXT("阈值 10000 应成功"), PassResult.bSuccess);
	TestFalse(TEXT("阈值 10000 不消耗技能流"), PassResult.bConsumedSkillStream);
	TestEqual(TEXT("两端都计入自然分母"), Stats.Attempts, 2);
	TestEqual(TEXT("只有 10000 计入自然成功"), Stats.Successes, 1);
	TestEqual(TEXT("技能流消费不变"), Rng.GetSkillStream().GetRawDrawsConsumed(), SkillBefore);
	TestEqual(TEXT("洗牌流不被概率判定推进"), Rng.GetShuffleStream().GetRawDrawsConsumed(), ShuffleBefore);
	TestEqual(TEXT("电脑流不被概率判定推进"), Rng.GetAiStream().GetRawDrawsConsumed(), AiBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS16ForceTest,
	"HeroKill.S16.Force.DoesNotTouchNaturalStreamOrStats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 强制成功、强制失败和指定样本都不推进自然技能流，也不写入自然统计。
 */
bool FHeroKillS16ForceTest::RunTest(const FString& Parameters)
{
	FHeroKillBattleRng Rng(32ULL);
	FHeroKillNaturalRollStats Stats;
	FHeroKillPermyriadRequest Natural;
	Natural.Threshold = 3000;
	Natural.SkillId = TEXT("SKILL_DEMO_PROB_EXTRA_DMG");
	Natural.EventId = TEXT("EVT_NATURAL");
	FString Error;
	FHeroKillPermyriadResult NaturalResult;
	TestTrue(TEXT("先做一次自然判定以建立统计"), FHeroKillPermyriad::TryRoll(Rng, Natural, Stats, NaturalResult, Error));
	TestTrue(TEXT("自然判定应消耗技能流"), NaturalResult.bConsumedSkillStream);
	TestEqual(TEXT("自然判定标签应为空"), NaturalResult.Diagnostic, FString());
	const uint64 SkillAfterNatural = Rng.GetSkillStream().GetRawDrawsConsumed();
	const int32 Attempts = Stats.Attempts;
	const int32 Successes = Stats.Successes;

	FHeroKillPermyriadRequest Forced = Natural;
	Forced.EventId = TEXT("EVT_FORCED");
	Forced.Force = EHeroKillPermyriadForce::Success;
	FHeroKillPermyriadResult ForcedResult;
	TestTrue(TEXT("强制成功应完成"), FHeroKillPermyriad::TryRoll(Rng, Forced, Stats, ForcedResult, Error));
	TestTrue(TEXT("强制成功的结果为成功"), ForcedResult.bSuccess);
	TestEqual(TEXT("强制结果带 ForcedTest"), ForcedResult.Diagnostic, FString(TEXT("ForcedTest")));
	TestEqual(TEXT("强制成功不增加自然分母"), Stats.Attempts, Attempts);
	TestEqual(TEXT("强制成功不增加自然成功数"), Stats.Successes, Successes);
	TestEqual(TEXT("强制成功不推进技能流"), Rng.GetSkillStream().GetRawDrawsConsumed(), SkillAfterNatural);

	Forced.Force = EHeroKillPermyriadForce::Fail;
	TestTrue(TEXT("强制失败应完成"), FHeroKillPermyriad::TryRoll(Rng, Forced, Stats, ForcedResult, Error));
	TestFalse(TEXT("强制失败的结果为失败"), ForcedResult.bSuccess);
	TestEqual(TEXT("强制失败后分母仍不变"), Stats.Attempts, Attempts);

	Forced.Force = EHeroKillPermyriadForce::Sample;
	Forced.ForcedSample = 2999;
	TestTrue(TEXT("指定 2999 应完成"), FHeroKillPermyriad::TryRoll(Rng, Forced, Stats, ForcedResult, Error));
	TestTrue(TEXT("指定 2999 在阈值 3000 下应成功"), ForcedResult.bSuccess);
	Forced.ForcedSample = 3000;
	TestTrue(TEXT("指定 3000 应完成"), FHeroKillPermyriad::TryRoll(Rng, Forced, Stats, ForcedResult, Error));
	TestFalse(TEXT("指定 3000 在阈值 3000 下应失败"), ForcedResult.bSuccess);
	TestEqual(TEXT("指定样本后技能流仍不被推进"), Rng.GetSkillStream().GetRawDrawsConsumed(), SkillAfterNatural);
	TestEqual(TEXT("指定样本不进入自然分母"), Stats.Attempts, Attempts);
	TestEqual(TEXT("指定样本不进入自然成功数"), Stats.Successes, Successes);
	return true;
}
