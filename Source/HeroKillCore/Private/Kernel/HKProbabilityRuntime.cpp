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
	RecordedSkipOrDeclineKeys.Reset();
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
	// 判定键绑定席位、来源实例号与世代、技能/处理器与业务机会单位，防止跨席同名冲突与重装误去重。
	return FString::Printf(TEXT("S%d#%llu#%u#%s#%d#%s#%s#%llu"),
		Spec.OwnerSeat, Spec.SourceInstanceId, Spec.SourceGeneration,
		*Spec.SkillId, Spec.HandlerIndex, *FormatUnitLabel(Spec.UnitKind), *Ctx.OpportunityKey, Ctx.UnitId);
}

FString FHKProbabilityRuntime::MakeStableLoadoutOpportunityKey(
	uint64 WindowEventId,
	uint64 SourceInstanceId,
	uint32 SourceGeneration,
	int32 HandlerIndex,
	uint64 FactId)
{
	// 严禁耦合发动递增计数器：使用稳定窗口与候选锚点确保放弃、跳过、发动与恢复重投共享同一防重键。
	return FString::Printf(TEXT("Loadout:%llu:%llu:%u:%d:%llu"),
		WindowEventId, SourceInstanceId, SourceGeneration, HandlerIndex, FactId);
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
	if (Ctx.bConditionFailed)
	{
		OutSkipReason = TEXT("本次机会条件不满足，跳过判定");
		return false;
	}

	switch (Spec.HookKind)
	{
	case EHKProbHookKind::Precision:
		if (Ctx.bAlreadyForceHit || Ctx.bPrecisionSucceeded)
		{
			OutSkipReason = TEXT("已有强命或精准已成功，屏蔽精准判定");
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
	case EHKProbHookKind::LoadoutSkill:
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
	return EvaluateHookBatch(
		Sources,
		Ctx,
		Rng,
		[](const FHKProbSourceSpec&) { return EHKProbQuotaLockResult::ConsumedOnActivate; },
		[](const FHKProbSourceSpec&, bool, FString&) { return true; },
		OutNewRecords,
		OutError);
}

bool FHKProbabilityRuntime::EvaluateHookBatch(
	const TArray<FHKProbSourceSpec>& Sources,
	const FHKProbOpportunityContext& Ctx,
	FHeroKillBattleRng& Rng,
	TFunctionRef<bool(const FHKProbSourceSpec&)> TryLockQuota,
	TArray<FHKProbJudgmentRecord>& OutNewRecords,
	FString& OutError)
{
	return EvaluateHookBatch(
		Sources,
		Ctx,
		Rng,
		[&TryLockQuota](const FHKProbSourceSpec& Spec)
		{
			return TryLockQuota(Spec) ? EHKProbQuotaLockResult::ConsumedOnActivate : EHKProbQuotaLockResult::Denied;
		},
		[](const FHKProbSourceSpec&, bool, FString&) { return true; },
		OutNewRecords,
		OutError);
}

bool FHKProbabilityRuntime::EvaluateHookBatch(
	const TArray<FHKProbSourceSpec>& Sources,
	const FHKProbOpportunityContext& Ctx,
	FHeroKillBattleRng& Rng,
	TFunctionRef<EHKProbQuotaLockResult(const FHKProbSourceSpec&)> TryLockBeforeRoll,
	TFunctionRef<bool(const FHKProbSourceSpec&, bool, FString&)> FinalizeAfterRoll,
	TArray<FHKProbJudgmentRecord>& OutNewRecords,
	FString& OutError)
{
	OutNewRecords.Reset();
	OutError.Reset();

	// 严格按因果钩子阶次与稳定业务键排序（严禁按注册顺序、实例号或辅印槽位排序，确保精准恒先于盾、换槽序列 100% 一致）。
	TArray<FHKProbSourceSpec> Sorted = Sources;
	Sorted.Sort([](const FHKProbSourceSpec& A, const FHKProbSourceSpec& B)
	{
		if (A.HookKind != B.HookKind) return static_cast<uint8>(A.HookKind) < static_cast<uint8>(B.HookKind);
		if (A.OwnerSeat != B.OwnerSeat) return A.OwnerSeat < B.OwnerSeat;
		if (A.SkillId != B.SkillId) return A.SkillId < B.SkillId;
		return A.HandlerIndex < B.HandlerIndex;
	});

	FHKProbOpportunityContext LiveCtx = Ctx;

	for (const FHKProbSourceSpec& Spec : Sorted)
	{
		const FString JKey = MakeJudgmentKey(Spec, LiveCtx);
		// 挂起恢复防重掷：同一来源实例在同一机会单位已存在记录时直接复用，并同步已成立的精准状态。
		if (const int32* ExistingIdx = RecordIndexByKey.Find(JKey))
		{
			if (Records.IsValidIndex(*ExistingIdx) && Spec.HookKind == EHKProbHookKind::Precision && Records[*ExistingIdx].bSuccess)
			{
				LiveCtx.bPrecisionSucceeded = true;
			}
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
		if (!CheckEligibility(Spec, LiveCtx, SkipReason))
		{
			// 预览、失效或无关印均不进自然分母、不消耗技能随机流；条件跳过按判定键去重防重入双计。
			if (!LiveCtx.bIsPreviewOnly && Spec.bActive && !Spec.bDisabled && Spec.HookKind != EHKProbHookKind::None)
			{
				if (!RecordedSkipOrDeclineKeys.Contains(JKey))
				{
					RecordedSkipOrDeclineKeys.Add(JKey);
					Funnel.Record(FunnelKey, EHeroKillFunnelPath::ConditionSkipped);
				}
			}
			continue;
		}

		if (LiveCtx.bPlayerDeclined)
		{
			if (!RecordedSkipOrDeclineKeys.Contains(JKey))
			{
				RecordedSkipOrDeclineKeys.Add(JKey);
				Funnel.Record(FunnelKey, EHeroKillFunnelPath::PlayerDeclined);
			}
			continue;
		}

		// 同批多条处理器可能共享同一来源实例额度：按发动在抽样前实扣，按成功在抽样前逻辑预占。
		const EHKProbQuotaLockResult LockResult = TryLockBeforeRoll(Spec);
		if (LockResult == EHKProbQuotaLockResult::Denied)
		{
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
			if (LockResult == EHKProbQuotaLockResult::ReservedOnSuccess)
			{
				FString ReleaseErr;
				FinalizeAfterRoll(Spec, false, ReleaseErr);
			}
			return false;
		}
		const uint64 DrawsAfter = Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const FHeroKillIndependentRecord& Res = IndepRecords[0];

		if (LockResult == EHKProbQuotaLockResult::ReservedOnSuccess)
		{
			if (!FinalizeAfterRoll(Spec, Res.bSuccess, OutError))
			{
				return false;
			}
		}

		FHKProbJudgmentRecord Rec;
		Rec.JudgmentKey = JKey;
		Rec.SourceId = Spec.SkillId;
		Rec.SourceInstanceId = Spec.SourceInstanceId;
		Rec.Level = Spec.Level;
		Rec.UnitLabel = UnitLabel;
		Rec.FinalThreshold = Res.Threshold;
		Rec.LockedModifierLog = PipeRes.Log;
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
		else if (LiveCtx.bDeferEffectFinalize)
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

		// 批内条件推进：精准成功后立即屏蔽后续红/黑杀盾判定。
		if (Spec.HookKind == EHKProbHookKind::Precision && Rec.bSuccess)
		{
			LiveCtx.bPrecisionSucceeded = true;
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

bool FHKProbabilityRuntime::RecordOpportunitySkipOrDecline(
	const FHKProbSourceSpec& Spec,
	const FHKProbOpportunityContext& Ctx,
	bool bPlayerDeclined,
	bool& bOutRecorded,
	int32& OutFinalThreshold,
	FString& OutSkipReason,
	FString& OutError)
{
	bOutRecorded = false;
	OutFinalThreshold = 0;
	OutSkipReason.Reset();
	OutError.Reset();

	const FString JKey = MakeJudgmentKey(Spec, Ctx);
	// 已有自然/强制判定记录或已登记跳过/放弃时幂等返回，绝不双计或覆盖既有发动记录。
	if (RecordIndexByKey.Contains(JKey) || RecordedSkipOrDeclineKeys.Contains(JKey))
	{
		return true;
	}

	FHeroKillProbPipelineResult PipeRes;
	if (!FHeroKillProbPipeline::TryEvaluate(Spec.BasePermyriad, Spec.Modifiers, PipeRes, OutError))
	{
		return false;
	}
	OutFinalThreshold = PipeRes.Final;

	FHeroKillFunnelKey FunnelKey;
	FunnelKey.SourceId = Spec.SkillId;
	FunnelKey.Level = Spec.Level;
	FunnelKey.JudgmentUnit = FormatUnitLabel(Spec.UnitKind);
	FunnelKey.FinalThreshold = PipeRes.Final;

	if (!CheckEligibility(Spec, Ctx, OutSkipReason))
	{
		// 预览、失效或无关印不进任何统计路径；条件跳过按判定键防重入账一次。
		if (!Ctx.bIsPreviewOnly && Spec.bActive && !Spec.bDisabled && Spec.HookKind != EHKProbHookKind::None)
		{
			RecordedSkipOrDeclineKeys.Add(JKey);
			Funnel.Record(FunnelKey, EHeroKillFunnelPath::ConditionSkipped);
			bOutRecorded = true;
		}
		return true;
	}

	if (bPlayerDeclined || Ctx.bPlayerDeclined)
	{
		RecordedSkipOrDeclineKeys.Add(JKey);
		Funnel.Record(FunnelKey, EHeroKillFunnelPath::PlayerDeclined);
		bOutRecorded = true;
	}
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
