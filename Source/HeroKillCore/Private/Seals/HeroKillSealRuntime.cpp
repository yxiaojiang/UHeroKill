// 版权与工程归属：HeroKill
// 职责：实现辅印三类非概率修正（数值参数、限次/费用/条件、追加子效果）的运行时确定性解析与合并。
// 依赖：对局印槽绑定、技能定义、技能注册表及效果参数模型。
// 生命周期边界：全程只读求值并输出本次生效的技能定义副本，绝不改写静态快照、已用次数或随机流。

#include "Battle/HeroKillBattle.h"
#include "Skills/HeroKillSkillEffects.h"

namespace HeroKillSealRuntimeInternal
{
	/** 判断技能子效果的单个已注册条件谓词在当前对局是否成立。 */
	bool EvaluateSubEffectCondition(
		const FHeroKillBattle& Battle,
		const FHeroKillSkillInstance& Instance,
		const FHeroKillSkillDefinition& EffectiveDef,
		int32 TargetSeat,
		const FString& ConditionId)
	{
		if (ConditionId == TEXT("COND_OWNER_ALIVE"))
		{
			const FHeroKillPlayerState* Owner = Battle.FindPlayer(Instance.OwnerSeat);
			return Owner != nullptr && Owner->bAlive;
		}
		if (ConditionId == TEXT("COND_SOURCE_PRESENT"))
		{
			return Battle.GetSkillRegistry().IsInstanceAnchoredAndEnabled(Battle, Instance);
		}
		if (ConditionId == TEXT("COND_TARGET_LEGAL"))
		{
			const FString& Rule = EffectiveDef.TargetRule;
			if (Rule == TEXT("None"))
			{
				return true;
			}
			if (TargetSeat == INDEX_NONE)
			{
				const int32 SeatCount = Battle.GetSeatCount();
				for (int32 Seat = 0; Seat < SeatCount; ++Seat)
				{
					const FHeroKillPlayerState* Candidate = Battle.FindPlayer(Seat);
					if (Candidate == nullptr || !Candidate->bAlive) continue;
					if (Rule == TEXT("Self") && Seat != Instance.OwnerSeat) continue;
					if (Rule == TEXT("Other") && Seat == Instance.OwnerSeat) continue;
					return true;
				}
				return false;
			}
			const FHeroKillPlayerState* Target = Battle.FindPlayer(TargetSeat);
			if (Target == nullptr || !Target->bAlive) return false;
			if (Rule == TEXT("Self") && TargetSeat != Instance.OwnerSeat) return false;
			if (Rule == TEXT("Other") && TargetSeat == Instance.OwnerSeat) return false;
			return true;
		}
		return false;
	}

	/** 按字段合法区间限幅数值参数累加结果，防止溢出或非法负值。 */
	int32 ClampNumericParamValue(const FString& ParamName, int64 Sum)
	{
		if (ParamName == TEXT("DrawCount")
			|| ParamName == TEXT("Heal")
			|| ParamName == TEXT("TargetCount")
			|| ParamName == TEXT("Distance")
			|| ParamName == TEXT("Damage"))
		{
			return static_cast<int32>(FMath::Clamp<int64>(Sum, 0, MAX_int32));
		}
		return static_cast<int32>(FMath::Clamp<int64>(Sum, MIN_int32, MAX_int32));
	}
}

int32 FHeroKillBattle::ResolveEffectiveSkillDefinition(
	const FHeroKillSkillInstance& Instance,
	const FHeroKillSkillDefinition& BaseDefinition,
	int32 TargetSeat,
	FHeroKillSkillDefinition& OutEffective,
	const FString* TriggerTiming,
	bool* bOutTurnLimitZeroed,
	bool* bOutMatchLimitZeroed) const
{
	if (bOutTurnLimitZeroed != nullptr) *bOutTurnLimitZeroed = false;
	if (bOutMatchLimitZeroed != nullptr) *bOutMatchLimitZeroed = false;

	OutEffective = BaseDefinition;
	const int32 SkillLevel = ApplyMainSealSkillLevel(Instance, OutEffective);

	// 1. 收集并按确定性顺序排序全部匹配辅印修正（优先级降序 -> 稳定来源键升序 -> 修正 ID 升序），
	//    确保等价辅槽交换后数值、条件与追加子效果顺序完全一致。
	TArray<FBoundSealModifier> Bound = CollectSealModifiers(Instance, TargetSeat);
	Bound.StableSort([](const FBoundSealModifier& Left, const FBoundSealModifier& Right)
	{
		if (Left.Modifier.Priority != Right.Modifier.Priority)
		{
			return Left.Modifier.Priority > Right.Modifier.Priority;
		}
		if (Left.SourceKey != Right.SourceKey)
		{
			return Left.SourceKey < Right.SourceKey;
		}
		return Left.Modifier.ModifierId < Right.Modifier.ModifierId;
	});

	// 2. 汇总 NumericParam（整数增量）与 QuotaCostCondition（限次、费用与条件）。
	TMap<FString, int64> NumericDeltas;
	bool bHasTurnLimitDelta = false;
	bool bHasMatchLimitDelta = false;
	int64 TurnLimitDelta = 0;
	int64 MatchLimitDelta = 0;
	int64 DiscardCostDelta = 0;
	int64 CardCostDelta = 0;
	bool bHasReplaceCondition = false;
	FString WinningReplaceCondition;
	TArray<FString> AppendedConditions;

	for (const FBoundSealModifier& Entry : Bound)
	{
		const FHeroKillSealModifierDefinition& Mod = Entry.Modifier;
		if (Mod.Kind == EHeroKillSealModifierKind::NumericParam
			&& Mod.Op == EHeroKillSealModifierOp::Add
			&& Mod.Value.Type == FHeroKillSealModifierValue::EType::Int)
		{
			NumericDeltas.FindOrAdd(Mod.Parameter) += static_cast<int64>(Mod.Value.IntValue);
		}
		else if (Mod.Kind == EHeroKillSealModifierKind::QuotaCostCondition)
		{
			if (Mod.Op == EHeroKillSealModifierOp::Add && Mod.Value.Type == FHeroKillSealModifierValue::EType::Int)
			{
				const int64 Delta = static_cast<int64>(Mod.Value.IntValue);
				if (Mod.Parameter == TEXT("LimitPerTurn"))
				{
					bHasTurnLimitDelta = true;
					TurnLimitDelta += Delta;
				}
				else if (Mod.Parameter == TEXT("LimitPerMatch"))
				{
					bHasMatchLimitDelta = true;
					MatchLimitDelta += Delta;
				}
				else if (Mod.Parameter == TEXT("DiscardCount") || Mod.Parameter == TEXT("CostDiscardCount"))
				{
					DiscardCostDelta += Delta;
				}
				else if (Mod.Parameter == TEXT("CardCount"))
				{
					CardCostDelta += Delta;
				}
			}
			else if (Mod.Op == EHeroKillSealModifierOp::ReplaceCondition
				&& Mod.Value.Type == FHeroKillSealModifierValue::EType::String
				&& !Mod.Value.StringValue.IsEmpty())
			{
				if (!bHasReplaceCondition)
				{
					bHasReplaceCondition = true;
					WinningReplaceCondition = Mod.Value.StringValue;
				}
			}
			else if (Mod.Op == EHeroKillSealModifierOp::AppendCondition
				&& Mod.Value.Type == FHeroKillSealModifierValue::EType::String
				&& !Mod.Value.StringValue.IsEmpty())
			{
				AppendedConditions.AddUnique(Mod.Value.StringValue);
			}
		}
	}

	// 3. 落地 NumericParam 到基础效果参数与规则增量字段（按字段合法区间限幅）。
	OutEffective.SealAttackRangeDelta = 0;
	OutEffective.SealTargetCountDelta = 0;
	if (!NumericDeltas.IsEmpty())
	{
		int64 RangeDelta = 0;
		if (const int64* DistDelta = NumericDeltas.Find(TEXT("Distance"))) RangeDelta += *DistDelta;
		if (const int64* AttackDelta = NumericDeltas.Find(TEXT("AttackRange"))) RangeDelta += *AttackDelta;
		OutEffective.SealAttackRangeDelta = static_cast<int32>(FMath::Clamp<int64>(RangeDelta, MIN_int32, MAX_int32));
		if (const int64* TargetDelta = NumericDeltas.Find(TEXT("TargetCount")))
		{
			OutEffective.SealTargetCountDelta = static_cast<int32>(FMath::Clamp<int64>(*TargetDelta, MIN_int32, MAX_int32));
		}

		for (FHeroKillEffectSpec& Effect : OutEffective.Effects)
		{
			for (auto& Param : Effect.Params)
			{
				// 仅改写该效果处理器实际读取的数值参数，与绑定诊断口径完全一致。
				if (!FHeroKillSkillEffects::DoesEffectConsumeNumericParam(*this, Effect, Param.Key))
				{
					continue;
				}
				const int64* Delta = NumericDeltas.Find(Param.Key);
				int32 BaseValue = 0;
				if (Delta != nullptr && Param.Value.TryGetInt(BaseValue))
				{
					const int64 Sum = static_cast<int64>(BaseValue) + *Delta;
					Param.Value = FHeroKillEffectParamValue::MakeInt(
						HeroKillSealRuntimeInternal::ClampNumericParamValue(Param.Key, Sum));
				}
			}
			if (Effect.HandlerId == TEXT("EFF_DRAW_CARDS") && !Effect.Params.Contains(TEXT("DrawCount")))
			{
				if (const int64* Delta = NumericDeltas.Find(TEXT("DrawCount")))
				{
					Effect.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(
						HeroKillSealRuntimeInternal::ClampNumericParamValue(TEXT("DrawCount"), 1LL + *Delta)));
				}
			}
			if (Effect.HandlerId == TEXT("EFF_HEAL_HP") && !Effect.Params.Contains(TEXT("Heal")))
			{
				if (const int64* Delta = NumericDeltas.Find(TEXT("Heal")))
				{
					Effect.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(
						HeroKillSealRuntimeInternal::ClampNumericParamValue(TEXT("Heal"), 1LL + *Delta)));
				}
			}
		}
	}

	// 4. 落地限次与费用增量（最低截断为 0，原有限次被减至 0 时显式标出避免误作无限制）。
	if (bHasTurnLimitDelta)
	{
		if (OutEffective.LimitPerTurn > 0)
		{
			const int64 Sum = static_cast<int64>(OutEffective.LimitPerTurn) + TurnLimitDelta;
			if (Sum <= 0)
			{
				OutEffective.LimitPerTurn = 0;
				if (bOutTurnLimitZeroed != nullptr) *bOutTurnLimitZeroed = true;
			}
			else
			{
				OutEffective.LimitPerTurn = static_cast<int32>(FMath::Clamp<int64>(Sum, 1, MAX_int32));
			}
		}
		else if (TurnLimitDelta > 0)
		{
			OutEffective.LimitPerTurn = static_cast<int32>(FMath::Clamp<int64>(TurnLimitDelta, 1, MAX_int32));
		}
	}
	if (bHasMatchLimitDelta)
	{
		if (OutEffective.LimitPerMatch > 0)
		{
			const int64 Sum = static_cast<int64>(OutEffective.LimitPerMatch) + MatchLimitDelta;
			if (Sum <= 0)
			{
				OutEffective.LimitPerMatch = 0;
				if (bOutMatchLimitZeroed != nullptr) *bOutMatchLimitZeroed = true;
			}
			else
			{
				OutEffective.LimitPerMatch = static_cast<int32>(FMath::Clamp<int64>(Sum, 1, MAX_int32));
			}
		}
		else if (MatchLimitDelta > 0)
		{
			OutEffective.LimitPerMatch = static_cast<int32>(FMath::Clamp<int64>(MatchLimitDelta, 1, MAX_int32));
		}
	}
	if (DiscardCostDelta != 0)
	{
		const int64 Sum = static_cast<int64>(OutEffective.Cost.DiscardCount) + DiscardCostDelta;
		OutEffective.Cost.DiscardCount = static_cast<int32>(FMath::Clamp<int64>(Sum, 0, MAX_int32));
		OutEffective.CostDiscardCount = OutEffective.Cost.DiscardCount;
	}
	if (CardCostDelta != 0)
	{
		const int64 Sum = static_cast<int64>(OutEffective.Cost.CardCount) + CardCostDelta;
		OutEffective.Cost.CardCount = static_cast<int32>(FMath::Clamp<int64>(Sum, 0, MAX_int32));
		OutEffective.CostCardCount = OutEffective.Cost.CardCount;
	}

	// 5. 落地条件谓词：先按决胜项替换，再按稳定顺序去重追加。
	if (bHasReplaceCondition)
	{
		OutEffective.ConditionIds.Reset();
		OutEffective.ConditionIds.Add(WinningReplaceCondition);
	}
	for (const FString& ConditionId : AppendedConditions)
	{
		OutEffective.ConditionIds.AddUnique(ConditionId);
	}

	// 6. 落地 AppendedSubEffect：按稳定顺序校验时点与附加条件后存入独立列表，执行时单独分配父子事件并计预算。
	OutEffective.AppendedSealEffects.Reset();
	const FString EffectiveTiming = (TriggerTiming != nullptr && !TriggerTiming->IsEmpty())
		? *TriggerTiming
		: (!OutEffective.ListenTiming.IsEmpty()
			? OutEffective.ListenTiming
			: (OutEffective.TriggerMode == EHeroKillSkillTriggerMode::Active ? FString(TEXT("ActivePlayPhase")) : FString()));
	for (const FBoundSealModifier& Entry : Bound)
	{
		const FHeroKillSealModifierDefinition& Mod = Entry.Modifier;
		if (Mod.Kind != EHeroKillSealModifierKind::AppendedSubEffect
			|| Mod.Op != EHeroKillSealModifierOp::AppendEffect
			|| Mod.Value.Type != FHeroKillSealModifierValue::EType::SubEffect)
		{
			continue;
		}
		const FHeroKillSealAppendedSubEffect& Sub = Mod.Value.SubEffect;
		if (!Sub.TriggerTiming.IsEmpty()
			&& Sub.TriggerTiming != TEXT("OnSuccess")
			&& Sub.TriggerTiming != EffectiveTiming)
		{
			continue;
		}
		bool bAllConditionsMet = true;
		for (const FString& CondId : Sub.ConditionIds)
		{
			if (!HeroKillSealRuntimeInternal::EvaluateSubEffectCondition(*this, Instance, OutEffective, TargetSeat, CondId))
			{
				bAllConditionsMet = false;
				break;
			}
		}
		if (!bAllConditionsMet)
		{
			continue;
		}
		FHeroKillSealAppendedRuntimeEffect& Added = OutEffective.AppendedSealEffects.AddDefaulted_GetRef();
		Added.SourceKey = Entry.SourceKey;
		Added.ModifierId = Mod.ModifierId;
		Added.Effect = Sub.Effect;
	}

	return SkillLevel;
}
