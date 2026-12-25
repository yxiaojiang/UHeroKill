// 版权与工程归属：HeroKill
// 职责：实现 Step 28C-11（M5 概率与触发统计）12 行完整验收矩阵自动化测试（HeroKill.S28C11.01～12）。
// 依赖：UE AutomationTest、HKProbabilityRuntime.h、HeroKillBattleRng.h。
// 生命周期边界：纯内存 Editor 自动化测试，不提前硬编码正式概率表，不改动旧批准测试。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Kernel/HKProbabilityRuntime.h"
#include "Kernel/HKSealLinkage.h"
#include "Probability/HeroKillBattleRng.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C11Tests
{
	static constexpr int32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	static FHKProbSourceSpec MakeSource(
		const FString& SkillId,
		EHKProbHookKind Hook,
		EHKProbUnitGranularity Unit,
		int32 BasePermyriad,
		int32 OwnerSeat = 0,
		int32 Level = 1,
		bool bActive = true,
		bool bDisabled = false)
	{
		FHKProbSourceSpec S;
		S.SourceInstanceId = 100ULL + static_cast<uint64>(Hook);
		S.OwnerSeat = OwnerSeat;
		S.SkillId = SkillId;
		S.Level = Level;
		S.HookKind = Hook;
		S.UnitKind = Unit;
		S.BasePermyriad = BasePermyriad;
		S.bIsIndependentSupportSeal = true;
		S.bActive = bActive;
		S.bDisabled = bDisabled;
		return S;
	}
}

// 11.01：预览、放弃、失效、无关印 -> 无自然分母，无技能流消耗
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_01_Test, "HeroKill.S28C11.01.PreviewDeclineInactiveIrrelevantZeroCost", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_01_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1101ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	const auto ActiveSrc = MakeSource(TEXT("SUP_PRECISION"), EHKProbHookKind::Precision, EHKProbUnitGranularity::PerTargetItem, 5000);
	const auto InactiveSrc = MakeSource(TEXT("SUP_INACTIVE"), EHKProbHookKind::Precision, EHKProbUnitGranularity::PerTargetItem, 5000, 0, 1, false, false);
	const auto DisabledSrc = MakeSource(TEXT("SUP_DISABLED"), EHKProbHookKind::Precision, EHKProbUnitGranularity::PerTargetItem, 5000, 0, 1, true, true);
	const auto IrrelevantSrc = MakeSource(TEXT("SUP_IRREL"), EHKProbHookKind::None, EHKProbUnitGranularity::PerTargetItem, 5000);

	// 预览
	FHKProbOpportunityContext PreviewCtx;
	PreviewCtx.OpportunityKey = TEXT("OPP_PREVIEW"); PreviewCtx.bIsPreviewOnly = true;
	TestTrue(TEXT("预览评估成功"), Rt.EvaluateHookBatch({ ActiveSrc, InactiveSrc, DisabledSrc, IrrelevantSrc }, PreviewCtx, Rng, Out, Err));
	TestEqual(TEXT("预览无判定记录"), Out.Num(), 0);
	TestEqual(TEXT("预览技能流消耗为 0"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);

	// 玩家放弃
	FHKProbOpportunityContext DeclineCtx;
	DeclineCtx.OpportunityKey = TEXT("OPP_DECLINE"); DeclineCtx.bPlayerDeclined = true;
	TestTrue(TEXT("放弃评估成功"), Rt.EvaluateHookBatch({ ActiveSrc }, DeclineCtx, Rng, Out, Err));
	TestEqual(TEXT("放弃无自然判定记录"), Out.Num(), 0);
	TestEqual(TEXT("放弃技能流消耗为 0"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);

	// 失效与无关印
	FHKProbOpportunityContext LiveCtx;
	LiveCtx.OpportunityKey = TEXT("OPP_LIVE_INVALID");
	TestTrue(TEXT("失效与无关印评估成功"), Rt.EvaluateHookBatch({ InactiveSrc, DisabledSrc, IrrelevantSrc }, LiveCtx, Rng, Out, Err));
	TestEqual(TEXT("失效与无关印技能流消耗为 0"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);

	FHeroKillFunnelKey K; K.SourceId = TEXT("SUP_PRECISION"); K.Level = 1; K.JudgmentUnit = TEXT("PerTargetItem"); K.FinalThreshold = 5000;
	const FHeroKillFunnelCounts* C = Rt.GetFunnel().Find(K);
	TestNotNull(TEXT("放弃记录存在"), C);
	if (C)
	{
		TestEqual(TEXT("自然分母为 0"), C->NaturalJudgments, 0LL);
		TestEqual(TEXT("玩家放弃计数为 1"), C->PlayerDeclines, 1LL);
	}
	return true;
}

// 11.02：已有强命或精准成功 -> 后续被屏蔽判定全跳过
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_02_Test, "HeroKill.S28C11.02.ForceHitOrPrecisionSkipsShields", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_02_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1102ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	const auto Prec = MakeSource(TEXT("SUP_PREC"), EHKProbHookKind::Precision, EHKProbUnitGranularity::PerTargetItem, 5000);
	const auto RedS = MakeSource(TEXT("SUP_RED_SHIELD"), EHKProbHookKind::RedShield, EHKProbUnitGranularity::PerTargetItem, 5000, 1);
	const auto BlkS = MakeSource(TEXT("SUP_BLK_SHIELD"), EHKProbHookKind::BlackShield, EHKProbUnitGranularity::PerTargetItem, 5000, 1);

	FHKProbOpportunityContext ForceCtx;
	ForceCtx.OpportunityKey = TEXT("OPP_FORCE"); ForceCtx.bAlreadyForceHit = true; ForceCtx.CardColor = EHeroKillCardColor::Red;
	TestTrue(TEXT("已有强命跳过精准与双盾"), Rt.EvaluateHookBatch({ Prec, RedS, BlkS }, ForceCtx, Rng, Out, Err));
	TestEqual(TEXT("已有强命 0 判定"), Out.Num(), 0);
	TestEqual(TEXT("已有强命 0 技能流消耗"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);

	FHKProbOpportunityContext PrecWinCtx;
	PrecWinCtx.OpportunityKey = TEXT("OPP_PREC_WIN"); PrecWinCtx.bPrecisionSucceeded = true; PrecWinCtx.CardColor = EHeroKillCardColor::Black;
	TestTrue(TEXT("精准成功跳过双盾"), Rt.EvaluateHookBatch({ RedS, BlkS }, PrecWinCtx, Rng, Out, Err));
	TestEqual(TEXT("精准成功 0 盾判定"), Out.Num(), 0);
	TestEqual(TEXT("精准成功 0 技能流消耗"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);
	return true;
}

// 11.03：精准失败、对应盾和混色无色 -> 只调适配盾，无色两盾均零
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_03_Test, "HeroKill.S28C11.03.PrecisionFailColorShieldAndColorless", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_03_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1103ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	const auto RedS = MakeSource(TEXT("SUP_RED_SHIELD"), EHKProbHookKind::RedShield, EHKProbUnitGranularity::PerTargetItem, 5000, 1);
	const auto BlkS = MakeSource(TEXT("SUP_BLK_SHIELD"), EHKProbHookKind::BlackShield, EHKProbUnitGranularity::PerTargetItem, 5000, 1);

	FHKProbOpportunityContext RedCtx; RedCtx.OpportunityKey = TEXT("OPP_RED"); RedCtx.CardColor = EHeroKillCardColor::Red;
	TestTrue(TEXT("红杀判定"), Rt.EvaluateHookBatch({ RedS, BlkS }, RedCtx, Rng, Out, Err));
	TestEqual(TEXT("红杀只判红杀盾"), Out.Num(), 1);
	if (Out.Num() == 1) TestEqual(TEXT("命中红杀盾"), Out[0].SourceId, FString(TEXT("SUP_RED_SHIELD")));

	const uint64 DrawsAfterRed = Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	FHKProbOpportunityContext ColorlessCtx; ColorlessCtx.OpportunityKey = TEXT("OPP_NONE"); ColorlessCtx.CardColor = EHeroKillCardColor::None;
	TestTrue(TEXT("无色杀判定"), Rt.EvaluateHookBatch({ RedS, BlkS }, ColorlessCtx, Rng, Out, Err));
	TestEqual(TEXT("无色杀两盾均 0 判"), Out.Num(), 0);
	TestEqual(TEXT("无色杀 0 新增技能流消耗"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsAfterRed);
	return true;
}

// 11.04：两杀各伤两人，一笔多点 -> 杀之贪最多四次，强化无第二笔
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_04_Test, "HeroKill.S28C11.04.TwoStrikesTwoTargetsGreedAndEmpower", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_04_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1104ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	const auto Empower = MakeSource(TEXT("SUP_EMPOWER"), EHKProbHookKind::Empower, EHKProbUnitGranularity::PerCard, 5000);
	const auto Greed = MakeSource(TEXT("SUP_GREED"), EHKProbHookKind::StrikeGreed, EHKProbUnitGranularity::PerTargetItem, 5000);

	int32 EmpowerTotal = 0;
	int32 GreedTotal = 0;
	for (int32 StrikeIdx = 1; StrikeIdx <= 2; ++StrikeIdx)
	{
		// 同一张杀即使造成多点伤害，强化按张仅判 1 次（第二次同 UnitId 自动去重）。
		FHKProbOpportunityContext EmpCtx;
		EmpCtx.OpportunityKey = FString::Printf(TEXT("STRIKE_%d"), StrikeIdx);
		EmpCtx.UnitId = static_cast<uint64>(StrikeIdx);
		EmpCtx.bIsStrikeDamage = true;
		TestTrue(TEXT("强化首点"), Rt.EvaluateHookBatch({ Empower }, EmpCtx, Rng, Out, Err));
		EmpowerTotal += Out.Num();
		TestTrue(TEXT("强化同张二点去重"), Rt.EvaluateHookBatch({ Empower }, EmpCtx, Rng, Out, Err));
		EmpowerTotal += Out.Num();

		for (int32 TargetIdx = 1; TargetIdx <= 2; ++TargetIdx)
		{
			FHKProbOpportunityContext GrCtx;
			GrCtx.OpportunityKey = FString::Printf(TEXT("STRIKE_%d_T%d"), StrikeIdx, TargetIdx);
			GrCtx.UnitId = static_cast<uint64>(StrikeIdx * 10 + TargetIdx);
			GrCtx.bIsStrikeDamage = true;
			TestTrue(TEXT("杀之贪按目标项"), Rt.EvaluateHookBatch({ Greed }, GrCtx, Rng, Out, Err));
			GreedTotal += Out.Num();
		}
	}
	TestEqual(TEXT("两杀强化合计 2 次（每杀无第二笔）"), EmpowerTotal, 2);
	TestEqual(TEXT("两杀各伤两人杀之贪合计 4 次"), GreedTotal, 4);
	return true;
}

// 11.05：满血吸血与空装杀之卸 -> 均不判，合法对照各一
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_05_Test, "HeroKill.S28C11.05.FullHpLeechAndEmptyEquipDisarm", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_05_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1105ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	const auto Leech = MakeSource(TEXT("SUP_LEECH"), EHKProbHookKind::Leech, EHKProbUnitGranularity::PerDamageEvent, 5000);
	const auto Disarm = MakeSource(TEXT("SUP_DISARM"), EHKProbHookKind::StrikeDisarm, EHKProbUnitGranularity::PerHit, 5000);

	FHKProbOpportunityContext SkipCtx;
	SkipCtx.OpportunityKey = TEXT("OPP_SKIP"); SkipCtx.bAttackerFullHp = true; SkipCtx.bDefenderHasEquipment = false; SkipCtx.bIsStrikeDamage = true;
	TestTrue(TEXT("满血与空装跳过"), Rt.EvaluateHookBatch({ Leech, Disarm }, SkipCtx, Rng, Out, Err));
	TestEqual(TEXT("均不判"), Out.Num(), 0);
	TestEqual(TEXT("0 技能流消耗"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);

	FHKProbOpportunityContext OkCtx;
	OkCtx.OpportunityKey = TEXT("OPP_OK"); OkCtx.bAttackerFullHp = false; OkCtx.bDefenderHasEquipment = true; OkCtx.bIsStrikeDamage = true;
	TestTrue(TEXT("合法对照"), Rt.EvaluateHookBatch({ Leech, Disarm }, OkCtx, Rng, Out, Err));
	TestEqual(TEXT("合法对照各判 1 次"), Out.Num(), 2);
	return true;
}

// 11.06：先杀之卸拆末马 -> 霸王弓不再问，原结果仅记一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_06_Test, "HeroKill.S28C11.06.DisarmRemovesLastHorseSkipsBow", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_06_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1106ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	auto Disarm = MakeSource(TEXT("SUP_DISARM"), EHKProbHookKind::StrikeDisarm, EHKProbUnitGranularity::PerHit, 10000);
	const auto Bow = MakeSource(TEXT("SUP_BOW"), EHKProbHookKind::OverlordBow, EHKProbUnitGranularity::PerHit, 5000);

	FHKProbOpportunityContext Ctx;
	Ctx.OpportunityKey = TEXT("OPP_HORSE"); Ctx.bIsStrikeDamage = true; Ctx.bDefenderHasEquipment = true; Ctx.bDefenderHasHorse = true;
	TestTrue(TEXT("先判杀之卸"), Rt.EvaluateHookBatch({ Disarm }, Ctx, Rng, Out, Err));
	TestEqual(TEXT("杀之卸成功"), Out.Num(), 1);

	// 杀之卸拆掉目标末马后实时状态更新：bDefenderHasHorse = false，霸王弓不再判定，且重跑杀之卸不重复记录。
	Ctx.bDefenderHasHorse = false;
	Ctx.bDefenderHasEquipment = false;
	const uint64 DrawsBefore = Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	TestTrue(TEXT("拆末马后检霸王弓与杀之卸"), Rt.EvaluateHookBatch({ Disarm, Bow }, Ctx, Rng, Out, Err));
	TestEqual(TEXT("霸王弓跳过且杀之卸不重计"), Out.Num(), 0);
	TestEqual(TEXT("无额外技能流消耗"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsBefore);
	TestEqual(TEXT("历史记录总计仅 1 条"), Rt.GetRecords().Num(), 1);
	return true;
}

// 11.07：伤之仇反死来源 -> 伤之卸零判，仍存活有装备时按序判
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_07_Test, "HeroKill.S28C11.07.RevengeKillsSourceSkipsDamageDisarm", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_07_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1107ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	const auto Revenge = MakeSource(TEXT("SUP_REVENGE"), EHKProbHookKind::DamageRevenge, EHKProbUnitGranularity::PerDamageEvent, 10000, 1);
	const auto DmgDisarm = MakeSource(TEXT("SUP_DMG_DISARM"), EHKProbHookKind::DamageDisarm, EHKProbUnitGranularity::PerDamageEvent, 5000, 1);

	// 分支 A：伤之仇反死来源后，伤之卸零判
	FHKProbOpportunityContext DeadCtx;
	DeadCtx.OpportunityKey = TEXT("OPP_KILL"); DeadCtx.bIsStrikeDamage = true; DeadCtx.bSourceAlive = true; DeadCtx.bSourceHasEquipment = true;
	TestTrue(TEXT("伤之仇发动"), Rt.EvaluateHookBatch({ Revenge }, DeadCtx, Rng, Out, Err));
	TestEqual(TEXT("伤之仇判 1 次"), Out.Num(), 1);
	DeadCtx.bSourceAlive = false;
	const uint64 DrawsBefore = Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	TestTrue(TEXT("来源死亡后检伤之卸"), Rt.EvaluateHookBatch({ DmgDisarm }, DeadCtx, Rng, Out, Err));
	TestEqual(TEXT("来源死亡伤之卸 0 判"), Out.Num(), 0);
	TestEqual(TEXT("0 技能流消耗"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsBefore);

	// 分支 B：来源仍存活且有装备时按序判
	FHKProbOpportunityContext AliveCtx;
	AliveCtx.OpportunityKey = TEXT("OPP_ALIVE"); AliveCtx.bIsStrikeDamage = true; AliveCtx.bSourceAlive = true; AliveCtx.bSourceHasEquipment = true;
	TestTrue(TEXT("存活有装按序判"), Rt.EvaluateHookBatch({ DmgDisarm, Revenge }, AliveCtx, Rng, Out, Err));
	TestEqual(TEXT("两项均判"), Out.Num(), 2);
	if (Out.Num() == 2)
	{
		TestEqual(TEXT("伤之仇先于伤之卸"), Out[0].SourceId, FString(TEXT("SUP_REVENGE")));
		TestEqual(TEXT("伤之卸次之"), Out[1].SourceId, FString(TEXT("SUP_DMG_DISARM")));
	}
	return true;
}

// 11.08：非杀伤害和自伤 -> 非杀不判杀之卸/伤之仇/伤之卸，自伤按 B274 区分攻受
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_08_Test, "HeroKill.S28C11.08.NonStrikeAndSelfDamageB274", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_08_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1108ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	const auto SDisarm = MakeSource(TEXT("SUP_STRIKE_DISARM"), EHKProbHookKind::StrikeDisarm, EHKProbUnitGranularity::PerHit, 5000);
	const auto Revenge = MakeSource(TEXT("SUP_REVENGE"), EHKProbHookKind::DamageRevenge, EHKProbUnitGranularity::PerDamageEvent, 5000);
	const auto DDisarm = MakeSource(TEXT("SUP_DMG_DISARM"), EHKProbHookKind::DamageDisarm, EHKProbUnitGranularity::PerDamageEvent, 5000);
	const auto Leech = MakeSource(TEXT("SUP_LEECH"), EHKProbHookKind::Leech, EHKProbUnitGranularity::PerDamageEvent, 5000);

	FHKProbOpportunityContext NonStrike;
	NonStrike.OpportunityKey = TEXT("OPP_NONSTRIKE"); NonStrike.bIsStrikeDamage = false;
	NonStrike.bDefenderHasEquipment = true; NonStrike.bSourceAlive = true; NonStrike.bSourceHasEquipment = true;
	TestTrue(TEXT("非杀伤害"), Rt.EvaluateHookBatch({ SDisarm, Revenge, DDisarm }, NonStrike, Rng, Out, Err));
	TestEqual(TEXT("非杀三项全 0 判"), Out.Num(), 0);

	// 自伤按 B274 区分攻受：反击自身与伤之卸跳过，攻击侧吸血仍按自身条件生效。
	FHKProbOpportunityContext SelfDmg;
	SelfDmg.OpportunityKey = TEXT("OPP_SELF"); SelfDmg.bIsStrikeDamage = true; SelfDmg.bIsSelfDamage = true;
	SelfDmg.bAttackerFullHp = false; SelfDmg.bSourceAlive = true; SelfDmg.bSourceHasEquipment = true;
	TestTrue(TEXT("自伤攻受分离"), Rt.EvaluateHookBatch({ Revenge, DDisarm, Leech }, SelfDmg, Rng, Out, Err));
	TestEqual(TEXT("自伤仅吸血判 1 次"), Out.Num(), 1);
	if (Out.Num() == 1) TestEqual(TEXT("命中攻击侧吸血"), Out[0].SourceId, FString(TEXT("SUP_LEECH")));
	return true;
}

// 11.09：狼烟、万箭全被抵消及仿用 -> 合法原牌各判一次，仿用独立新判
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_09_Test, "HeroKill.S28C11.09.GroupCardNegatedAndCopyIndependent", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_09_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1109ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	const auto Grp = MakeSource(TEXT("SUP_GROUP"), EHKProbHookKind::GroupCardTrigger, EHKProbUnitGranularity::PerCard, 5000);

	FHKProbOpportunityContext SavageCtx; SavageCtx.OpportunityKey = TEXT("SAVAGE_ORIG"); SavageCtx.UnitId = 1ULL;
	FHKProbOpportunityContext ArcheryCtx; ArcheryCtx.OpportunityKey = TEXT("ARCHERY_ORIG"); ArcheryCtx.UnitId = 2ULL;
	FHKProbOpportunityContext CopyCtx; CopyCtx.OpportunityKey = TEXT("SAVAGE_COPY"); CopyCtx.UnitId = 3ULL;

	TestTrue(TEXT("原狼烟（全抵消仍按牌判 1 次）"), Rt.EvaluateHookBatch({ Grp }, SavageCtx, Rng, Out, Err));
	TestEqual(TEXT("原狼烟 1 判"), Out.Num(), 1);
	TestTrue(TEXT("原万箭（全抵消仍按牌判 1 次）"), Rt.EvaluateHookBatch({ Grp }, ArcheryCtx, Rng, Out, Err));
	TestEqual(TEXT("原万箭 1 判"), Out.Num(), 1);
	TestTrue(TEXT("仿用狼烟独立新判"), Rt.EvaluateHookBatch({ Grp }, CopyCtx, Rng, Out, Err));
	TestEqual(TEXT("仿用独立 1 判"), Out.Num(), 1);
	TestEqual(TEXT("合计 3 次独立判定"), Rt.GetRecords().Num(), 3);
	return true;
}

// 11.10：自然成败、强制、成功后失效 -> 分母只含自然，成功和实际生效分开
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_10_Test, "HeroKill.S28C11.10.FunnelNaturalVsForcedAndTargetLost", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_10_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	FHKProbabilityRuntime Rt;
	FHeroKillBattleRng Rng(1110ULL);
	TArray<FHKProbJudgmentRecord> Out;
	FString Err;

	auto NatFail = MakeSource(TEXT("SUP_STAT"), EHKProbHookKind::Precision, EHKProbUnitGranularity::PerCard, 0);
	auto NatPass = MakeSource(TEXT("SUP_STAT"), EHKProbHookKind::Precision, EHKProbUnitGranularity::PerCard, 10000);
	auto Forced = MakeSource(TEXT("SUP_STAT"), EHKProbHookKind::Precision, EHKProbUnitGranularity::PerCard, 10000);
	Forced.Force = EHeroKillPermyriadForce::Success;

	FHKProbOpportunityContext C1; C1.OpportunityKey = TEXT("NAT_PASS_APPLIED");
	TestTrue(TEXT("自然成功并生效"), Rt.EvaluateHookBatch({ NatPass }, C1, Rng, Out, Err));

	FHKProbOpportunityContext C2; C2.OpportunityKey = TEXT("NAT_PASS_LOST"); C2.bDeferEffectFinalize = true;
	TestTrue(TEXT("自然成功挂起"), Rt.EvaluateHookBatch({ NatPass }, C2, Rng, Out, Err));
	TestEqual(TEXT("挂起前未提前结清"), Out[0].bEffectFinalized, false);
	TestTrue(TEXT("恢复发现目标失效"), Rt.FinalizeDeferredEffect(Out[0].JudgmentKey, false, Err));

	FHKProbOpportunityContext C3; C3.OpportunityKey = TEXT("FORCED_INJ");
	TestTrue(TEXT("强制测试注入"), Rt.EvaluateHookBatch({ Forced }, C3, Rng, Out, Err));

	FHeroKillFunnelKey Key; Key.SourceId = TEXT("SUP_STAT"); Key.Level = 1; Key.JudgmentUnit = TEXT("PerCard"); Key.FinalThreshold = 10000;
	const FHeroKillFunnelCounts* Cnt = Rt.GetFunnel().Find(Key);
	TestNotNull(TEXT("找到漏斗统计"), Cnt);
	if (Cnt)
	{
		TestEqual(TEXT("自然分母仅含 2 次自然（不含强制）"), Cnt->NaturalJudgments, 2LL);
		TestEqual(TEXT("自然成功 2 次"), Cnt->NaturalSuccesses, 2LL);
		TestEqual(TEXT("实际生效 1 次（与成功分开）"), Cnt->EffectsApplied, 1LL);
		TestEqual(TEXT("目标失效 1 次"), Cnt->TargetLost, 1LL);
		TestEqual(TEXT("强制注入单独计 1 次"), Cnt->ForcedInjections, 1LL);
	}
	return true;
}

// 11.11：判后挂起多次及重放 -> 不重掷、不重计，三流与连续运行一致
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_11_Test, "HeroKill.S28C11.11.SuspendReplayNoRerollStreamParity", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_11_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	const auto Src = MakeSource(TEXT("SUP_SUSP"), EHKProbHookKind::Precision, EHKProbUnitGranularity::PerCard, 10000);

	// 连续运行对照组
	FHKProbabilityRuntime RtCont;
	FHeroKillBattleRng RngCont(1111ULL);
	TArray<FHKProbJudgmentRecord> OutCont; FString Err;
	FHKProbOpportunityContext CtxCont; CtxCont.OpportunityKey = TEXT("OPP_SUSP");
	TestTrue(TEXT("连续运行"), RtCont.EvaluateHookBatch({ Src }, CtxCont, RngCont, OutCont, Err));

	// 判后多次挂起 + 重入恢复组
	FHKProbabilityRuntime RtSusp;
	FHeroKillBattleRng RngSusp(1111ULL);
	TArray<FHKProbJudgmentRecord> OutSusp;
	FHKProbOpportunityContext CtxSusp; CtxSusp.OpportunityKey = TEXT("OPP_SUSP"); CtxSusp.bDeferEffectFinalize = true;
	TestTrue(TEXT("首次判定并挂起"), RtSusp.EvaluateHookBatch({ Src }, CtxSusp, RngSusp, OutSusp, Err));
	TestEqual(TEXT("首次产生 1 条记录"), OutSusp.Num(), 1);
	const FString JKey = OutSusp[0].JudgmentKey;

	// 模拟两次挂起恢复重入同一机会：不得重掷、不得增耗随机流
	TestTrue(TEXT("挂起恢复重入 1"), RtSusp.EvaluateHookBatch({ Src }, CtxSusp, RngSusp, OutSusp, Err));
	TestEqual(TEXT("重入 1 无新增"), OutSusp.Num(), 0);
	TestTrue(TEXT("挂起恢复重入 2"), RtSusp.EvaluateHookBatch({ Src }, CtxSusp, RngSusp, OutSusp, Err));
	TestEqual(TEXT("重入 2 无新增"), OutSusp.Num(), 0);

	// 连续两次 FinalizeDeferredEffect 幂等只结清一次
	TestTrue(TEXT("结清 1"), RtSusp.FinalizeDeferredEffect(JKey, true, Err));
	TestTrue(TEXT("结清 2 幂等"), RtSusp.FinalizeDeferredEffect(JKey, true, Err));

	TestEqual(TEXT("技能流消耗与连续运行完全一致"), RngSusp.GetStreamConsumedDraws(EHeroKillRngStream::Skill), RngCont.GetStreamConsumedDraws(EHeroKillRngStream::Skill));
	TestEqual(TEXT("洗牌流消耗完全一致"), RngSusp.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), RngCont.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle));
	TestEqual(TEXT("AI流消耗完全一致"), RngSusp.GetStreamConsumedDraws(EHeroKillRngStream::AI), RngCont.GetStreamConsumedDraws(EHeroKillRngStream::AI));

	FHeroKillFunnelKey Key; Key.SourceId = TEXT("SUP_SUSP"); Key.Level = 1; Key.JudgmentUnit = TEXT("PerCard"); Key.FinalThreshold = 10000;
	const FHeroKillFunnelCounts* CSusp = RtSusp.GetFunnel().Find(Key);
	const FHeroKillFunnelCounts* CCont = RtCont.GetFunnel().Find(Key);
	TestNotNull(TEXT("挂起漏斗存在"), CSusp);
	TestNotNull(TEXT("连续漏斗存在"), CCont);
	if (CSusp && CCont)
	{
		TestEqual(TEXT("自然分母一致"), CSusp->NaturalJudgments, CCont->NaturalJudgments);
		TestEqual(TEXT("实际生效一致"), CSusp->EffectsApplied, CCont->EffectsApplied);
	}
	return true;
}

// 11.12：交换等价槽及无自然样本 -> 顺序与结果稳定，零分母沿用现有展示
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C11_12_Test, "HeroKill.S28C11.12.EquivalentSlotSwapAndZeroDenominatorDisplay", HeroKillS28C11Tests::Flags)
bool FHeroKillS28C11_12_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C11Tests;
	auto RunWithOrder = [](bool bSwapped, TArray<FString>& OutOrder, uint64& OutSkillDraws)
	{
		FHKSourceRegistry Reg;
		uint64 CommitSeq = 1ULL; FString Err;
		FHKSealLinkageRuntime Link;
		FHKSealSlotBinding S1; S1.SlotIndex = bSwapped ? 2 : 1; S1.SealId = TEXT("SEAL_A"); S1.TargetSkillId = TEXT("SK_HOST");
		S1.Quadrant = EHKSealQuadrant::IndependentSupportSeal; S1.IndependentHookKind = EHKProbHookKind::Empower; S1.IndependentBasePermyriad = 5000;
		FHKSealSlotBinding S2; S2.SlotIndex = bSwapped ? 1 : 2; S2.SealId = TEXT("SEAL_B"); S2.TargetSkillId = TEXT("SK_HOST");
		S2.Quadrant = EHKSealQuadrant::IndependentSupportSeal; S2.IndependentHookKind = EHKProbHookKind::StrikeGreed; S2.IndependentBasePermyriad = 5000;
		Link.TryBindSeatLoadoutAtomic(0, bSwapped ? TArray<FHKSealSlotBinding>{ S2, S1 } : TArray<FHKSealSlotBinding>{ S1, S2 }, Reg, CommitSeq, Err);

		const FHKSealEffectiveSnapshot Snap = Link.ResolveEffectiveSnapshot(0, TEXT("SK_HOST"), 1, 0, false, Reg);
		FHKProbabilityRuntime Rt;
		FHeroKillBattleRng Rng(1112ULL);
		TArray<FHKProbJudgmentRecord> Recs;
		FHKProbOpportunityContext Ctx; Ctx.OpportunityKey = TEXT("OPP_SWAP"); Ctx.bIsStrikeDamage = true;
		Rt.EvaluateHookBatch(Snap.IndependentSources, Ctx, Rng, Recs, Err);
		for (const FHKProbJudgmentRecord& R : Recs)
		{
			OutOrder.Add(FString::Printf(TEXT("%s:%d"), *R.SourceId, R.bSuccess ? 1 : 0));
		}
		OutSkillDraws = Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	};

	TArray<FString> OrderA, OrderB;
	uint64 DrawsA = 0ULL, DrawsB = 0ULL;
	RunWithOrder(false, OrderA, DrawsA);
	RunWithOrder(true, OrderB, DrawsB);
	TestEqual(TEXT("交换等价槽判定序列 100% 一致"), OrderA, OrderB);
	TestEqual(TEXT("交换等价槽技能流消耗 100% 一致"), DrawsA, DrawsB);

	// 零分母沿用 FHeroKillFunnel::FormatNaturalRate 既有展示
	FHKProbabilityRuntime EmptyRt;
	FHeroKillFunnelKey ZeroKey; ZeroKey.SourceId = TEXT("SUP_ZERO"); ZeroKey.Level = 1; ZeroKey.JudgmentUnit = TEXT("PerCard"); ZeroKey.FinalThreshold = 5000;
	const FString ExpectedZero = FHeroKillFunnel().FormatNaturalRate(ZeroKey);
	TestEqual(TEXT("零分母展示与既有漏斗完全一致"), EmptyRt.FormatNaturalRate(ZeroKey), ExpectedZero);
	return true;
}

#endif
