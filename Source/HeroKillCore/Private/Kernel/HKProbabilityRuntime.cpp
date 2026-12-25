// 版权与工程归属：HeroKill
// 职责：实现 M5 统一概率判定、11 组资格门禁、防重掷去重与七级漏斗统计。
// 依赖：HKProbabilityRuntime.h、HeroKillBattleRng.h、HeroKillProbPipeline.h。
// 生命周期边界：纯 C++ 值对象，零 UObject、零浮点、零 I/O。

#include "Kernel/HKProbabilityRuntime.h"
#include "Probability/HeroKillBattleRng.h"

void FHKProbabilityRuntime::Reset()
{
	Funnel = FHeroKillFunnel();
	Records.Reset();
	RecordIndexByKey.Reset();
}

FString FHKProbabilityRuntime::FormatUnitLabel(EHKProbUnitGranularity UnitKind)
{
	switch (UnitKind)
	{
	case EHKProbUnitGranularity::PerCard:        return TEXT("PerCard");
	case EHKProbUnitGranularity::PerTargetItem:  return TEXT("PerTargetItem");
	case EHKProbUnitGranularity::PerHit:         return TEXT("PerHit");
	case EHKProbUnitGranularity::PerDamageEvent: return TEXT("PerDamageEvent");
	case EHKProbUnitGranularity::PerPointOrder:  return TEXT("PerPointOrder");
	case EHKProbUnitGranularity::PerResponse:    return TEXT("PerResponse");
	default:                                     return TEXT("Unknown");
	}
}

FString FHKProbabilityRuntime::MakeJudgmentKey(const FHKProbSourceSpec& Spec, const FHKProbOpportunityContext& Ctx)
{
	return FString::Printf(TEXT("%s#%d#%s#%s#%llu"),
		*Spec.SkillId, Spec.HandlerIndex, *FormatUnitLabel(Spec.UnitKind), *Ctx.OpportunityKey, Ctx.UnitId);
}

bool FHKProbabilityRuntime::CheckEligibility(const FHKProbSourceSpec& Spec, const FHKProbOpportunityContext& Ctx, FString& OutSkipReason)
{
	OutSkipReason.Reset();
	if (!Spec.bActive || Spec.bDisabled || Spec.HookKind == EHKProbHookKind::None)
	{
		OutSkipReason = TEXT("来源未激活、被封锁或为无关印");
		return false;
	}
	if (Ctx.bIsPreviewOnly)
	{
		OutSkipReason = TEXT("只读预览不进入自然判定");
		return false;
	}

	switch (Spec.HookKind)
	{
	case EHKProbHookKind::Precision:
		if (Ctx.bAlreadyForceHit)
		{
			OutSkipReason = TEXT("已有强命屏蔽精准判定");
			return false;
		}
		return true;

	case EHKProbHookKind::RedShield:
		if (Ctx.bAlreadyForceHit || Ctx.bPrecisionSucceeded)
		{
			OutSkipReason = TEXT("已有强命或精准成功，屏蔽红杀盾判定");
			return false;
		}
		if (Ctx.CardColor != EHeroKillCardColor::Red)
		{
			OutSkipReason = TEXT("非红杀（含黑杀与无色杀）跳过红杀盾");
			return false;
		}
		return true;

	case EHKProbHookKind::BlackShield:
		if (Ctx.bAlreadyForceHit || Ctx.bPrecisionSucceeded)
		{
			OutSkipReason = TEXT("已有强命或精准成功，屏蔽黑杀盾判定");
			return false;
		}
		if (Ctx.CardColor != EHeroKillCardColor::Black)
		{
			OutSkipReason = TEXT("非黑杀（含红杀与无色杀）跳过黑杀盾");
			return false;
		}
		return true;

	case EHKProbHookKind::Empower:
	case EHKProbHookKind::StrikeGreed:
		if (!Ctx.bIsStrikeDamage)
		{
			OutSkipReason = TEXT("非杀伤害跳过杀系增益判定");
			return false;
		}
		return true;

	case EHKProbHookKind::Leech:
		if (Ctx.bAttackerFullHp)
		{
			OutSkipReason = TEXT("满血跳过吸血判定");
			return false;
		}
		return true;

	case EHKProbHookKind::StrikeDisarm:
		if (!Ctx.bIsStrikeDamage)
		{
			OutSkipReason = TEXT("非杀伤害跳过杀之卸");
			return false;
		}
		if (!Ctx.bDefenderHasEquipment)
		{
			OutSkipReason = TEXT("目标空装备跳过杀之卸");
			return false;
		}
		return true;

	case EHKProbHookKind::OverlordBow:
		if (!Ctx.bIsStrikeDamage || !Ctx.bDefenderHasHorse)
		{
			OutSkipReason = TEXT("非杀伤或目标无坐骑，跳过霸王弓");
			return false;
		}
		return true;

	case EHKProbHookKind::DamageRevenge:
		if (!Ctx.bIsStrikeDamage)
		{
			OutSkipReason = TEXT("非杀伤害跳过伤之仇");
			return false;
		}
		// B274：自伤时按攻受分离不触发反击自身；正常杀伤要求来源存活。
		if (Ctx.bIsSelfDamage || !Ctx.bSourceAlive)
		{
			OutSkipReason = TEXT("自伤或伤害来源已阵亡，跳过伤之仇");
			return false;
		}
		return true;

	case EHKProbHookKind::DamageDisarm:
		if (!Ctx.bIsStrikeDamage)
		{
			OutSkipReason = TEXT("非杀伤害跳过伤之卸");
			return false;
		}
		if (Ctx.bIsSelfDamage || !Ctx.bSourceAlive || !Ctx.bSourceHasEquipment)
		{
			OutSkipReason = TEXT("来源已阵亡、无装备或自伤，跳过伤之卸");
			return false;
		}
		return true;

	case EHKProbHookKind::GroupCardTrigger:
		return true;

	default:
		OutSkipReason = TEXT("未知钩子类型");
		return false;
	}
}

bool FHKProbabilityRuntime::EvaluateHookBatch(
	const TArray<FHKProbSourceSpec>& Sources,
	const FHKProbOpportunityContext& Ctx,
	FHeroKillBattleRng& Rng,
	TArray<FHKProbJudgmentRecord>& OutNewRecords,
	FString& OutError)
{
	OutNewRecords.Reset();
	OutError.Reset();

	// 严格按稳定业务键排序（严禁按注册顺序或辅印槽位排序，确保交换等价槽时序列 100% 一致）。
	TArray<FHKProbSourceSpec> Sorted = Sources;
	Sorted.Sort([](const FHKProbSourceSpec& A, const FHKProbSourceSpec& B)
	{
		if (A.OwnerSeat != B.OwnerSeat) return A.OwnerSeat < B.OwnerSeat;
		if (A.HookKind != B.HookKind) return static_cast<uint8>(A.HookKind) < static_cast<uint8>(B.HookKind);
		if (A.SkillId != B.SkillId) return A.SkillId < B.SkillId;
		return A.HandlerIndex < B.HandlerIndex;
	});

	for (const FHKProbSourceSpec& Spec : Sorted)
	{
		const FString JKey = MakeJudgmentKey(Spec, Ctx);
		// 挂起恢复防重掷：同一机会单位已存在记录时直接复用，绝不重抽或重复入账。
		if (RecordIndexByKey.Contains(JKey))
		{
			continue;
		}

		// 先按稳定键汇总阈值（纯计算，不消耗随机流）。
		FHeroKillProbPipelineResult PipeRes;
		if (!FHeroKillProbPipeline::TryEvaluate(Spec.BasePermyriad, Spec.Modifiers, PipeRes, OutError))
		{
			return false;
		}

		const FString UnitLabel = FormatUnitLabel(Spec.UnitKind);
		FHeroKillFunnelKey FunnelKey;
		FunnelKey.SourceId = Spec.SkillId;
		FunnelKey.Level = Spec.Level;
		FunnelKey.JudgmentUnit = UnitLabel;
		FunnelKey.FinalThreshold = PipeRes.Final;

		FString SkipReason;
		if (!CheckEligibility(Spec, Ctx, SkipReason))
		{
			// 预览、失效或无关印均不进自然分母、不消耗技能随机流。
			if (!Ctx.bIsPreviewOnly && Spec.bActive && !Spec.bDisabled && Spec.HookKind != EHKProbHookKind::None)
			{
				Funnel.Record(FunnelKey, EHeroKillFunnelPath::ConditionSkipped);
			}
			continue;
		}

		if (Ctx.bPlayerDeclined)
		{
			Funnel.Record(FunnelKey, EHeroKillFunnelPath::PlayerDeclined);
			continue;
		}

		const uint64 DrawsBefore = Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		FHeroKillIndependentSource IndepSrc;
		IndepSrc.SourceId = Spec.SkillId;
		IndepSrc.Base = Spec.BasePermyriad;
		IndepSrc.Modifiers = Spec.Modifiers;
		IndepSrc.EffectId = Spec.SkillId;
		IndepSrc.Force = Spec.Force;
		IndepSrc.ForcedSample = Spec.ForcedSample;

		FHeroKillNaturalRollStats TempStats;
		TArray<FHeroKillIndependentRecord> IndepRecords;
		if (!FHeroKillProbPipeline::TryResolveIndependent(Rng, { IndepSrc }, TempStats, IndepRecords, OutError) || IndepRecords.Num() != 1)
		{
			return false;
		}
		const uint64 DrawsAfter = Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const FHeroKillIndependentRecord& Res = IndepRecords[0];

		FHKProbJudgmentRecord Rec;
		Rec.JudgmentKey = JKey;
		Rec.SourceId = Spec.SkillId;
		Rec.Level = Spec.Level;
		Rec.UnitLabel = UnitLabel;
		Rec.FinalThreshold = Res.Threshold;
		Rec.bForced = (Spec.Force != EHeroKillPermyriadForce::None);
		Rec.bNatural = !Rec.bForced;
		Rec.bSuccess = Res.bSuccess;
		Rec.SkillDrawsBefore = DrawsBefore;
		Rec.SkillDrawsAfter = DrawsAfter;

		if (Rec.bForced)
		{
			Rec.bEffectFinalized = true;
			Rec.bEffectApplied = Res.bSuccess;
			Rec.FunnelPath = EHeroKillFunnelPath::ForcedTest;
			Funnel.Record(FunnelKey, EHeroKillFunnelPath::ForcedTest);
		}
		else if (!Res.bSuccess)
		{
			Rec.bEffectFinalized = true;
			Rec.bEffectApplied = false;
			Rec.FunnelPath = EHeroKillFunnelPath::NaturalFail;
			Funnel.Record(FunnelKey, EHeroKillFunnelPath::NaturalFail);
		}
		else if (Ctx.bDeferEffectFinalize)
		{
			// 判后挂起时暂不提前记最终生效，留待恢复阶段 FinalizeDeferredEffect 唯一结清一次。
			Rec.bEffectFinalized = false;
			Rec.bEffectApplied = false;
			Rec.FunnelPath = EHeroKillFunnelPath::NaturalSuccessApplied;
		}
		else
		{
			Rec.bEffectFinalized = true;
			Rec.bEffectApplied = true;
			Rec.FunnelPath = EHeroKillFunnelPath::NaturalSuccessApplied;
			Funnel.Record(FunnelKey, EHeroKillFunnelPath::NaturalSuccessApplied);
		}

		const int32 NewIdx = Records.Add(Rec);
		RecordIndexByKey.Add(JKey, NewIdx);
		OutNewRecords.Add(Rec);
	}

	return true;
}

bool FHKProbabilityRuntime::FinalizeDeferredEffect(const FString& JudgmentKey, bool bTargetStillValid, FString& OutError)
{
	OutError.Reset();
	const int32* FoundIdx = RecordIndexByKey.Find(JudgmentKey);
	if (!FoundIdx || !Records.IsValidIndex(*FoundIdx))
	{
		OutError = TEXT("未找到对应的挂起概率判定记录");
		return false;
	}
	FHKProbJudgmentRecord& Rec = Records[*FoundIdx];
	if (Rec.bEffectFinalized)
	{
		// 幂等保护：恢复路径禁止二次结清或重复入账。
		return true;
	}

	Rec.bEffectFinalized = true;
	Rec.bEffectApplied = (Rec.bSuccess && bTargetStillValid);
	Rec.FunnelPath = Rec.bEffectApplied
		? EHeroKillFunnelPath::NaturalSuccessApplied
		: EHeroKillFunnelPath::NaturalSuccessTargetLost;

	FHeroKillFunnelKey FunnelKey;
	FunnelKey.SourceId = Rec.SourceId;
	FunnelKey.Level = Rec.Level;
	FunnelKey.JudgmentUnit = Rec.UnitLabel;
	FunnelKey.FinalThreshold = Rec.FinalThreshold;
	Funnel.Record(FunnelKey, Rec.FunnelPath);
	return true;
}

const FHKProbJudgmentRecord* FHKProbabilityRuntime::FindRecordByKey(const FString& JudgmentKey) const
{
	const int32* FoundIdx = RecordIndexByKey.Find(JudgmentKey);
	return (FoundIdx && Records.IsValidIndex(*FoundIdx)) ? &Records[*FoundIdx] : nullptr;
}

FString FHKProbabilityRuntime::FormatNaturalRate(const FHeroKillFunnelKey& Key) const
{
	return Funnel.FormatNaturalRate(Key);
}
