// 版权与工程归属：HeroKill
// 职责：实现 Step 05 无头自动化回归用例 HeroKill.S05.*，核验固定版本纯整数 PCG32 黄金输出向量、
//       无偏拒绝采样 [0, n) 边界（L-1 / L / 2^32-1 与越界拦截）及对局三路随机流（Shuffle/Skill/AI）严格隔离。
// 依赖：HeroKillCore 概率模块（HeroKillPcg32、HeroKillBattleRng）与 UE Core AutomationTest 框架。
// 生命周期边界：仅在 Editor / UnrealEditor-Cmd 无头测试运行期注册与执行，纯内存无外部文件副作用。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Probability/HeroKillBattleRng.h"
#include "Probability/HeroKillPcg32.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS05Pcg32GoldenVectorTest,
	"HeroKill.S05.Pcg32.GoldenVectorAndReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 锁定固定种子与流 ID 的前若干原始 PCG32 输出作为跨编译黄金回归基线，并核验 Reset 与流隔离增量。
 */
bool FHeroKillS05Pcg32GoldenVectorTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("PCG32 固定算法版本号应为 1"), FHeroKillPcg32::AlgorithmVersion, 1u);
	TestEqual(TEXT("PCG32 算法名称应为 PCG32-XSH-RR-v1"), FString(FHeroKillPcg32::AlgorithmName), FString(TEXT("PCG32-XSH-RR-v1")));

	// 1. 对照标准 PCG32-XSH-RR 官方参考种子 (seed=42, stream=54) 的前 6 个原始 uint32 输出
	{
		FHeroKillPcg32 Rng(42ULL, 54ULL);
		TestEqual(TEXT("初始化热身不应计入业务消费步数"), Rng.GetRawDrawsConsumed(), 0ULL);
		TestEqual(TEXT("流增量应为 (54 << 1) | 1 = 109"), Rng.GetIncrement(), 109ULL);

		const uint32 ExpectedOfficial[6] = {
			0xa15c02b7u,
			0x7b47f409u,
			0xba1d3330u,
			0x83d2f293u,
			0xbfa4784bu,
			0xcbed606eu
		};

		for (int32 i = 0; i < 6; ++i)
		{
			const uint32 Actual = Rng.NextUInt32();
			TestEqual(FString::Printf(TEXT("官方向量 (42, 54) 第 %d 项应精确匹配"), i), Actual, ExpectedOfficial[i]);
			TestEqual(FString::Printf(TEXT("消费步数应精确递增至 %d"), i + 1), Rng.GetRawDrawsConsumed(), static_cast<uint64>(i + 1));
		}

		// Reset 后消费步数归零且输出序列 100% 复现
		Rng.Reset(42ULL, 54ULL);
		TestEqual(TEXT("Reset 后消费步数应归零"), Rng.GetRawDrawsConsumed(), 0ULL);
		for (int32 i = 0; i < 6; ++i)
		{
			TestEqual(FString::Printf(TEXT("Reset 后第 %d 项应与黄金基线一致"), i), Rng.NextUInt32(), ExpectedOfficial[i]);
		}
	}

	// 2. 锁定 HeroKill 工程基线向量 (seed=20261213, stream=1)
	{
		FHeroKillPcg32 Rng(20261213ULL, 1ULL);
		const uint32 ExpectedHeroKill[6] = {
			0x611f348eu,
			0x60032be6u,
			0xcf7a653fu,
			0xd9b15e87u,
			0xdd3d5318u,
			0x624d4894u
		};

		for (int32 i = 0; i < 6; ++i)
		{
			TestEqual(FString::Printf(TEXT("HeroKill 基线向量 (20261213, 1) 第 %d 项应精确匹配"), i), Rng.NextUInt32(), ExpectedHeroKill[i]);
		}
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS05RejectionSamplingBoundsTest,
	"HeroKill.S05.RejectionSampling.BoundsAndConsumption",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验无偏拒绝采样阈值 L 公式、非法上界零消费拦截，以及注入 L-1（接受）、L（拒绝重抽）、2^32-1（拒绝重抽）的边界行为与消费计数。
 */
bool FHeroKillS05RejectionSamplingBoundsTest::RunTest(const FString& Parameters)
{
	// 1. 核验阈值 L = 2^32 - (2^32 mod n) 精确值与越界拒绝
	uint64 ThresholdL = 0ULL;
	TestTrue(TEXT("Bound=10000 应成功计算阈值"), FHeroKillPcg32::TryComputeRejectionThreshold(10000ULL, ThresholdL));
	TestEqual(TEXT("Bound=10000 时阈值 L 应精确等于 4294960000"), ThresholdL, 4294960000ULL);
	TestEqual(TEXT("Bound=10000 时每桶原像数应为 429496"), ThresholdL / 10000ULL, 429496ULL);

	TestTrue(TEXT("Bound=1 应成功计算阈值"), FHeroKillPcg32::TryComputeRejectionThreshold(1ULL, ThresholdL));
	TestEqual(TEXT("Bound=1 时阈值 L 应为 2^32"), ThresholdL, 4294967296ULL);

	TestTrue(TEXT("Bound=2^32 应成功计算阈值"), FHeroKillPcg32::TryComputeRejectionThreshold(4294967296ULL, ThresholdL));
	TestEqual(TEXT("Bound=2^32 时阈值 L 应为 2^32"), ThresholdL, 4294967296ULL);

	TestTrue(TEXT("Bound=3 应成功计算阈值"), FHeroKillPcg32::TryComputeRejectionThreshold(3ULL, ThresholdL));
	TestEqual(TEXT("Bound=3 时阈值 L 应为 4294967295"), ThresholdL, 4294967295ULL);

	TestFalse(TEXT("Bound=0 必须拒绝"), FHeroKillPcg32::TryComputeRejectionThreshold(0ULL, ThresholdL));
	TestFalse(TEXT("Bound=2^32+1 必须拒绝"), FHeroKillPcg32::TryComputeRejectionThreshold(4294967297ULL, ThresholdL));

	// 非法 Bound 通过 TryNextUniform 调用时绝不推进底层随机流
	{
		FHeroKillPcg32 Rng(999ULL, 1ULL);
		uint32 OutVal = 777u;
		FHeroKillUniformDrawResult Detail;
		TestFalse(TEXT("TryNextUniform(0) 必须返回 false"), Rng.TryNextUniform(0ULL, OutVal, &Detail));
		TestEqual(TEXT("非法 Bound=0 不得消费底层流"), Rng.GetRawDrawsConsumed(), 0ULL);
		TestEqual(TEXT("非法 Bound=0 详情消费步数应为 0"), Detail.RawDrawsUsed, 0u);

		TestFalse(TEXT("TryNextUniform(2^32+1) 必须返回 false"), Rng.TryNextUniform(4294967297ULL, OutVal, &Detail));
		TestEqual(TEXT("非法 Bound=2^32+1 不得消费底层流"), Rng.GetRawDrawsConsumed(), 0ULL);
	}

	// 2. 注入精确边界样本验证 Bound=10000（L = 4294960000）的接受与拒绝重抽
	constexpr uint64 Bound10000 = 10000ULL;
	constexpr uint32 BoundaryLMinus1 = 4294959999u; // L - 1：应直接接受，mod 10000 == 9999
	constexpr uint32 BoundaryL = 4294960000u;       // L：必须拒绝重抽
	constexpr uint32 BoundaryMaxU32 = 4294967295u;  // 2^32 - 1：必须拒绝重抽

	auto RunInjectedDraw = [](uint64 Bound, const TArray<uint32>& Samples, FHeroKillUniformDrawResult& OutRes) -> bool
	{
		int32 Cursor = 0;
		return FHeroKillPcg32::TryDrawUniformFromSource(
			Bound,
			[&Samples, &Cursor](uint32& OutRaw) -> bool
			{
				if (Cursor >= Samples.Num())
				{
					return false;
				}
				OutRaw = Samples[Cursor++];
				return true;
			},
			OutRes);
	};

	// 2a. 注入 L-1：单次接受、0 次拒绝
	{
		FHeroKillUniformDrawResult Res;
		TestTrue(TEXT("注入 L-1 应立即接受"), RunInjectedDraw(Bound10000, { BoundaryLMinus1 }, Res));
		TestEqual(TEXT("L-1 映射结果应为 9999"), Res.Value, 9999u);
		TestEqual(TEXT("L-1 消费步数应为 1"), Res.RawDrawsUsed, 1u);
		TestEqual(TEXT("L-1 拒绝次数应为 0"), Res.RejectedCount, 0u);
		TestEqual(TEXT("阈值应记录为 4294960000"), Res.ThresholdL, 4294960000ULL);
	}

	// 2b. 注入 L 后跟合法样本 12345：第 1 次拒绝重抽，第 2 次接受
	{
		FHeroKillUniformDrawResult Res;
		TestTrue(TEXT("注入 [L, 12345] 应在重抽后接受"), RunInjectedDraw(Bound10000, { BoundaryL, 12345u }, Res));
		TestEqual(TEXT("重抽后 12345 mod 10000 应为 2345"), Res.Value, 2345u);
		TestEqual(TEXT("消费步数应为 2"), Res.RawDrawsUsed, 2u);
		TestEqual(TEXT("拒绝次数应为 1"), Res.RejectedCount, 1u);
	}

	// 2c. 连续注入 2^32-1、L、L-1：前两次均拒绝，第 3 次接受
	{
		FHeroKillUniformDrawResult Res;
		TestTrue(TEXT("注入 [2^32-1, L, L-1] 应在前两次拒绝后第 3 次接受"), RunInjectedDraw(Bound10000, { BoundaryMaxU32, BoundaryL, BoundaryLMinus1 }, Res));
		TestEqual(TEXT("第 3 次 L-1 映射结果应为 9999"), Res.Value, 9999u);
		TestEqual(TEXT("消费步数应为 3"), Res.RawDrawsUsed, 3u);
		TestEqual(TEXT("拒绝次数应为 2"), Res.RejectedCount, 2u);
	}

	// 2d. 仅注入被拒绝样本直至源耗尽：安全中止不死循环且如实记录消费与拒绝次数
	{
		FHeroKillUniformDrawResult Res;
		TestFalse(TEXT("仅提供 [L, 2^32-1] 时源耗尽应返回 false"), RunInjectedDraw(Bound10000, { BoundaryL, BoundaryMaxU32 }, Res));
		TestEqual(TEXT("源耗尽时消费步数应如实记录为 2"), Res.RawDrawsUsed, 2u);
		TestEqual(TEXT("源耗尽时拒绝次数应如实记录为 2"), Res.RejectedCount, 2u);
	}

	// 3. 验证实际 PCG32 实例在 Bound=1、Bound=10000、Bound=2^32 下的采样与消费计数一致性
	{
		FHeroKillPcg32 Rng(13579ULL, 2ULL);
		uint64 ExpectedTotalDraws = 0ULL;

		uint32 Val1 = 99u;
		FHeroKillUniformDrawResult Detail1;
		TestTrue(TEXT("Bound=1 采样应成功"), Rng.TryNextUniform(1ULL, Val1, &Detail1));
		TestEqual(TEXT("Bound=1 结果必为 0"), Val1, 0u);
		ExpectedTotalDraws += Detail1.RawDrawsUsed;
		TestEqual(TEXT("Bound=1 后累计消费步数应吻合"), Rng.GetRawDrawsConsumed(), ExpectedTotalDraws);

		uint32 ValFull = 0u;
		FHeroKillUniformDrawResult DetailFull;
		TestTrue(TEXT("Bound=2^32 采样应成功"), Rng.TryNextUniform(4294967296ULL, ValFull, &DetailFull));
		TestEqual(TEXT("Bound=2^32 不应发生拒绝"), DetailFull.RejectedCount, 0u);
		ExpectedTotalDraws += DetailFull.RawDrawsUsed;
		TestEqual(TEXT("Bound=2^32 后累计消费步数应吻合"), Rng.GetRawDrawsConsumed(), ExpectedTotalDraws);

		for (int32 i = 0; i < 64; ++i)
		{
			uint32 V = 0u;
			FHeroKillUniformDrawResult D;
			TestTrue(TEXT("Bound=10000 采样应成功"), Rng.TryNextUniform(Bound10000, V, &D));
			TestTrue(TEXT("Bound=10000 结果应严格小于 10000"), V < 10000u);
			ExpectedTotalDraws += D.RawDrawsUsed;
		}
		TestEqual(TEXT("64 次采样后累计消费步数应精确等于每次 RawDrawsUsed 之和"), Rng.GetRawDrawsConsumed(), ExpectedTotalDraws);
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS05BattleRngStreamIsolationTest,
	"HeroKill.S05.BattleRng.ThreeStreamIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验对局随机管理器三路固定流（Shuffle/Skill/AI）拥有互异 StreamId 与增量，
 * 且单独高频抽取任意两路绝不改变第三路的消费偏移与后续输出序列。
 */
bool FHeroKillS05BattleRngStreamIsolationTest::RunTest(const FString& Parameters)
{
	constexpr uint64 BattleSeed = 20261213ULL;

	FHeroKillBattleRng BaselineRng(BattleSeed);
	FHeroKillBattleRng InterleavedRng(BattleSeed);

	TestEqual(TEXT("对局随机管理器算法版本应与 PCG32 一致"), FHeroKillBattleRng::GetAlgorithmVersion(), FHeroKillPcg32::AlgorithmVersion);
	TestEqual(TEXT("BattleSeed 应正确记录"), BaselineRng.GetBattleSeed(), BattleSeed);

	// 校验三路 StreamId 与派生增量互不相同且均为奇数
	const uint64 ShuffleId = FHeroKillBattleRng::GetFixedStreamId(EHeroKillRngStream::Shuffle);
	const uint64 SkillId = FHeroKillBattleRng::GetFixedStreamId(EHeroKillRngStream::Skill);
	const uint64 AiId = FHeroKillBattleRng::GetFixedStreamId(EHeroKillRngStream::AI);
	TestTrue(TEXT("三路 StreamId 必须两两互异"), ShuffleId != SkillId && ShuffleId != AiId && SkillId != AiId);

	const uint64 ShuffleInc = BaselineRng.GetShuffleStream().GetIncrement();
	const uint64 SkillInc = BaselineRng.GetSkillStream().GetIncrement();
	const uint64 AiInc = BaselineRng.GetAiStream().GetIncrement();
	TestTrue(TEXT("三路 LCG 增量必须两两互异"), ShuffleInc != SkillInc && ShuffleInc != AiInc && SkillInc != AiInc);
	TestTrue(TEXT("三路 LCG 增量必须均为奇数"), (ShuffleInc & 1ULL) == 1ULL && (SkillInc & 1ULL) == 1ULL && (AiInc & 1ULL) == 1ULL);

	// 在 InterleavedRng 中大量抽取技能流与 AI 流，验证洗牌流消费偏移为 0 且后续序列 100% 不变
	uint64 ExpectedSkillDraws = 0ULL;
	uint64 ExpectedAiDraws = 0ULL;
	for (int32 i = 0; i < 100; ++i)
	{
		uint32 SkillRoll = 0u;
		FHeroKillUniformDrawResult SkillDetail;
		TestTrue(TEXT("技能流万分比采样应成功"), InterleavedRng.GetSkillStream().TryNextUniform(10000ULL, SkillRoll, &SkillDetail));
		ExpectedSkillDraws += SkillDetail.RawDrawsUsed;

		uint32 AiChoice = 0u;
		FHeroKillUniformDrawResult AiDetail;
		TestTrue(TEXT("AI 流决策采样应成功"), InterleavedRng.GetAiStream().TryNextUniform(7ULL, AiChoice, &AiDetail));
		ExpectedAiDraws += AiDetail.RawDrawsUsed;
	}

	TestEqual(TEXT("技能流消费偏移应精确匹配"), InterleavedRng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), ExpectedSkillDraws);
	TestEqual(TEXT("AI 流消费偏移应精确匹配"), InterleavedRng.GetStreamConsumedDraws(EHeroKillRngStream::AI), ExpectedAiDraws);
	TestEqual(TEXT("抽取技能流与 AI 流后，洗牌流消费偏移必须仍为 0"), InterleavedRng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);

	for (int32 i = 0; i < 32; ++i)
	{
		const uint32 BaseRaw = BaselineRng.GetShuffleStream().NextUInt32();
		const uint32 InterRaw = InterleavedRng.GetShuffleStream().NextUInt32();
		TestEqual(FString::Printf(TEXT("洗牌流第 %d 次原始输出不得受技能/AI 流影响"), i), InterRaw, BaseRaw);

		uint32 BaseCardIdx = 0u;
		uint32 InterCardIdx = 0u;
		TestTrue(TEXT("基线洗牌流范围采样应成功"), BaselineRng.GetShuffleStream().TryNextUniform(52ULL, BaseCardIdx));
		TestTrue(TEXT("交错洗牌流范围采样应成功"), InterleavedRng.GetShuffleStream().TryNextUniform(52ULL, InterCardIdx));
		TestEqual(FString::Printf(TEXT("洗牌流第 %d 次范围输出不得受技能/AI 流影响"), i), InterCardIdx, BaseCardIdx);
	}

	// 反向隔离验证：先单独抽取洗牌流与 AI 流，验证技能流序列与干净基线 100% 一致
	FHeroKillBattleRng SkillBaseline(BattleSeed);
	FHeroKillBattleRng SkillIsolated(BattleSeed);
	for (int32 i = 0; i < 50; ++i)
	{
		SkillIsolated.GetShuffleStream().NextUInt32();
		SkillIsolated.GetAiStream().NextUInt32();
	}
	TestEqual(TEXT("技能流消费偏移应仍为 0"), SkillIsolated.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);
	for (int32 i = 0; i < 16; ++i)
	{
		TestEqual(
			FString::Printf(TEXT("技能流第 %d 次输出不得受洗牌/AI 流影响"), i),
			SkillIsolated.GetSkillStream().NextUInt32(),
			SkillBaseline.GetSkillStream().NextUInt32());
	}

	// 验证同种子下三路流的起始输出互不相同（防误用相同 StreamId）
	FHeroKillBattleRng DistinctCheck(BattleSeed);
	const uint32 S0 = DistinctCheck.GetShuffleStream().NextUInt32();
	const uint32 K0 = DistinctCheck.GetSkillStream().NextUInt32();
	const uint32 A0 = DistinctCheck.GetAiStream().NextUInt32();
	TestTrue(TEXT("同种子三路流的首个输出应互异"), S0 != K0 && S0 != A0 && K0 != A0);

	// Reset 后三路消费计数归零并完全复现
	DistinctCheck.Reset(BattleSeed);
	TestEqual(TEXT("Reset 后洗牌流消费偏移应为 0"), DistinctCheck.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
	TestEqual(TEXT("Reset 后技能流消费偏移应为 0"), DistinctCheck.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);
	TestEqual(TEXT("Reset 后 AI 流消费偏移应为 0"), DistinctCheck.GetStreamConsumedDraws(EHeroKillRngStream::AI), 0ULL);
	TestEqual(TEXT("Reset 后洗牌流首输出应复现"), DistinctCheck.GetShuffleStream().NextUInt32(), S0);
	TestEqual(TEXT("Reset 后技能流首输出应复现"), DistinctCheck.GetSkillStream().NextUInt32(), K0);
	TestEqual(TEXT("Reset 后 AI 流首输出应复现"), DistinctCheck.GetAiStream().NextUInt32(), A0);

	return !HasAnyErrors();
}
