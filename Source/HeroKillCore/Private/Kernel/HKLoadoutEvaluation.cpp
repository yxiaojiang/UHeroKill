// 版权与工程归属：HeroKill
// 职责：实现配装运行期辅印匹配、修正收集、条件求值、有效技能解析与绑定诊断。
// 依赖：HKLoadoutAssembly.h、HKAtomicCatalog.h 与 HeroKillSkillCapabilityQuery.h。
// 生命周期边界：纯值计算，零 UObject、零浮点、零 I/O，不访问随机流与卡牌区域。

#include "Kernel/HKLoadoutAssembly.h"
#include "Kernel/HKAtomicCatalog.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

namespace HKLoadoutEvaluationInternal
{
	const TCHAR* const ConvertHandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");

	bool IsTargetAllowed(const FString& Rule, int32 OwnerSeat, int32 TargetSeat)
	{
		return !(Rule == TEXT("Self") && TargetSeat != OwnerSeat) && !(Rule == TEXT("Other") && TargetSeat == OwnerSeat);
	}

	/** 回复、摸牌、目标数、距离与伤害不能为负，其余参数只防溢出。 */
	int32 ClampNumericParam(const FString& Name, int64 Sum)
	{
		const bool bNonNegative = Name == TEXT("DrawCount") || Name == TEXT("Heal") || Name == TEXT("TargetCount")
			|| Name == TEXT("Distance") || Name == TEXT("Damage");
		return static_cast<int32>(FMath::Clamp<int64>(Sum, bNonNegative ? 0LL : static_cast<int64>(MIN_int32), MAX_int32));
	}

	/** 限次增量：有限次减到 0 视为耗尽；原本不限次时，正增量成为新的上限。 */
	void ApplyLimitDelta(int64 Delta, int32& InOutLimit, bool& bOutZeroed)
	{
		if (InOutLimit <= 0)
		{
			InOutLimit = static_cast<int32>(FMath::Clamp<int64>(Delta, 0, MAX_int32));
			return;
		}
		const int64 Sum = static_cast<int64>(InOutLimit) + Delta;
		bOutZeroed = Sum <= 0;
		InOutLimit = static_cast<int32>(FMath::Clamp<int64>(Sum, 0, MAX_int32));
	}

	int32 AddClamped(int32 Base, int64 Delta)
	{
		return static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(Base) + Delta, 0, MAX_int32));
	}

	bool IsNonNegativeIntOrMissing(const FHeroKillEffectSpec& Effect, const TCHAR* Name)
	{
		const FHeroKillEffectParamValue* Param = Effect.Params.Find(Name);
		int32 Value = 0;
		return Param == nullptr || (Param->TryGetInt(Value) && Value >= 0);
	}

	bool ValidateEffect(const FString& SkillId, const FHeroKillEffectSpec& Effect, EHKAtomicMoment ListenMoment, FString& OutError)
	{
		if (Effect.HandlerId == TEXT("EFF_DRAW_CARDS"))
		{
			if (IsNonNegativeIntOrMissing(Effect, TEXT("DrawCount"))) return true;
			OutError = TEXT("摸牌效果的 DrawCount 参数必须为非负整数");
			return false;
		}
		if (Effect.HandlerId == TEXT("EFF_HEAL_HP"))
		{
			if (IsNonNegativeIntOrMissing(Effect, TEXT("Heal"))) return true;
			OutError = TEXT("回复效果的 Heal 参数必须为非负整数");
			return false;
		}
		if (Effect.HandlerId == TEXT("EFF_MODIFY_DAMAGE"))
		{
			const FHeroKillEffectParamValue* Delta = Effect.Params.Find(TEXT("DamageDelta"));
			int32 Value = 0;
			if (ListenMoment == EHKAtomicMoment::H02 && Delta != nullptr && Delta->TryGetInt(Value)) return true;
			OutError = TEXT("伤害修正需要指向受伤角色并指定整数增量");
			return false;
		}
		if (Effect.HandlerId == TEXT("EFF_TRIGGER_TIMING"))
		{
			FString Timing;
			bool bEmpty = false;
			EHKAtomicMoment Child = EHKAtomicMoment::None;
			const auto* Param = Effect.Params.Find(TEXT("ChildTiming"));
			if (Param && Param->TryGetString(Timing) && FHKAtomicCatalog::TryParseBusinessTiming(Timing, Child, bEmpty, OutError)
				&& Child != ListenMoment && FHKAtomicCatalog::IsBusinessMoment(Child)
				&& FHKAtomicCatalog::FindByMoment(Child)->HasDispatchResponsibility()) return true;
			OutError = TEXT("子时点必须是独立可派发时刻");
			return false;
		}
		if (Effect.HandlerId == TEXT("EFF_JUDGMENT_DRAW"))
		{
			const FHeroKillEffectParamValue* Color = Effect.Params.Find(TEXT("JudgmentColor"));
			FString Text;
			if (Color == nullptr || !Color->TryGetString(Text) || (Text != TEXT("Red") && Text != TEXT("Black")))
			{
				OutError = TEXT("判定摸牌效果需要指定红色或黑色");
				return false;
			}
		}
		OutError = FString::Printf(TEXT("技能 %s 包含当前阶段尚未实现的效果处理器 %s，拒绝发动"), *SkillId, *Effect.HandlerId);
		return false;
	}
}

bool FHKLoadoutRuntime::MatchesModifier(
	int32 SealSeat,
	const FHeroKillSealModifierDefinition& Modifier,
	const FHKLoadoutSkillInstance& Skill,
	int32 TargetSeat,
	const FHKSourceRegistry& Registry,
	FIsSeatAlive IsAlive) const
{
	if (!IsAlive(SealSeat))
	{
		return false;
	}
	using EScope = EHeroKillSealBindingScope;
	const bool bOwnerScope = Modifier.Scope == EScope::Owner || Modifier.Scope == EScope::OwnerMainSeal;
	if ((bOwnerScope && Skill.OwnerSeat != SealSeat) || (Modifier.Scope == EScope::Target && SealSeat != TargetSeat))
	{
		return false;
	}
	const FHeroKillSkillDefinition* Def = FindSkillDefinition(Skill.SkillId);
	const FHKSourceInstance* Inst = Registry.FindInstance(Skill.SourceInstanceId);
	if (!Def || !Inst || !Inst->bActive || !Inst->bOwnerAlive || !Inst->DisableTokens.IsEmpty()
		|| (Modifier.TargetSkillTag.IsEmpty() ? Modifier.TargetSkillId != Skill.SkillId : !Def->Tags.Contains(Modifier.TargetSkillTag)))
	{
		return false;
	}
	return Skill.Contributors.ContainsByPredicate([&Modifier](const FHKLoadoutContributor& Item)
	{
		return Item.bInnate
			? Modifier.Scope != EScope::OwnerMainSeal
			: (Modifier.TargetMainSlotIndex == INDEX_NONE || Modifier.TargetMainSlotIndex == Item.MainSlotIndex);
	});
}

int32 FHKLoadoutRuntime::ApplyMainSealLevel(const FHKLoadoutSkillInstance& Skill, FHeroKillSkillDefinition& InOutDef) const
{
	const FHKSeatLoadoutConfig* Seat = Seats.Find(Skill.OwnerSeat);
	const FHeroKillSealLevelDefinition* Chosen = nullptr;
	int32 ChosenSkillLevel = 0;
	FString ChosenSealId;
	for (const FHeroKillSealSlot& Slot : Seat ? Seat->Slots : TArray<FHeroKillSealSlot>())
	{
		if (Slot.Category != EHeroKillSealCategory::Main || !Skill.Contributors.ContainsByPredicate([&Slot](const FHKLoadoutContributor& Item)
		{
			return !Item.bInnate && Item.MainSlotIndex == Slot.SlotIndex;
		}))
		{
			continue;
		}
		const FHeroKillSealLevelDefinition* Level = nullptr;
		FString IgnoredReason;
		if (!Catalog.MainSealsById.FindChecked(Slot.SealId).TryGetLevelDefinition(Slot.Level, Level, IgnoredReason))
		{
			continue;
		}
		const int32* Override = Level->SkillLevels.Find(Skill.SkillId);
		const int32 SkillLevel = Override ? *Override : 1;
		// 多个主印共享一个实例时取同一份等级：先比技能等级，再比印等级，最后按印 ID 稳定决胜。
		if (!Chosen || SkillLevel > ChosenSkillLevel || (SkillLevel == ChosenSkillLevel
			&& (Level->Level > Chosen->Level || (Level->Level == Chosen->Level && Slot.SealId < ChosenSealId))))
		{
			Chosen = Level;
			ChosenSkillLevel = SkillLevel;
			ChosenSealId = Slot.SealId;
		}
	}
	if (!Chosen)
	{
		return 0;
	}
	int32 BaseBp = 0;
	const FHeroKillEffectParamValue* BaseParam = Chosen->Parameters.Find(TEXT("BaseProbBp"));
	if (BaseParam && BaseParam->TryGetInt(BaseBp))
	{
		InOutDef.BaseProbBp = FMath::Clamp(BaseBp, 0, 10000);
	}
	for (FHeroKillEffectSpec& Effect : InOutDef.Effects)
	{
		for (TPair<FString, FHeroKillEffectParamValue>& Param : Effect.Params)
		{
			const FHeroKillEffectParamValue* Value = Chosen->Parameters.Find(Param.Key);
			if (Value && Param.Value.GetType() == EHeroKillEffectParamType::Int && Value->GetType() == EHeroKillEffectParamType::Int)
			{
				Param.Value = *Value;
			}
		}
	}
	return ChosenSkillLevel;
}

TArray<FHKLoadoutRuntime::FBoundModifier> FHKLoadoutRuntime::CollectModifiers(
	const FHKLoadoutSkillInstance& Skill,
	int32 TargetSeat,
	const FHKSourceRegistry& Registry,
	FIsSeatAlive IsAlive) const
{
	using EOp = EHeroKillSealModifierOp;
	using EKind = EHeroKillSealModifierKind;
	TArray<FBoundModifier> Result;
	for (const TPair<int32, FHKSeatLoadoutConfig>& SeatPair : Seats)
	{
		if (!IsAlive(SeatPair.Key))
		{
			continue;
		}
		const bool bOfficial = SeatPair.Value.Mode == EHeroKillLoadoutMode::Official;
		for (const FHeroKillSealSlot& Slot : SeatPair.Value.Slots)
		{
			if (Slot.Category != EHeroKillSealCategory::Support)
			{
				continue;
			}
			const FHeroKillSupportSealDefinition& Seal = Catalog.SupportSealsById.FindChecked(Slot.SealId);
			const FHeroKillSealLevelDefinition* Level = nullptr;
			int32 OfficialBp = 0;
			FString IgnoredReason;
			if (bOfficial ? !FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp(Seal.Star, Slot.Level, OfficialBp, IgnoredReason)
				: !Seal.TryGetLevelDefinition(Slot.Level, Level, IgnoredReason))
			{
				continue;
			}
			// 来源键不含槽位号，等价辅槽互换后排序与流水完全一致。
			const bool bMerge = Seal.DuplicatePolicy == EHeroKillSameNameConflictPolicy::Merge;
			const FString SourceKey = bMerge
				? FString::Printf(TEXT("Support:%d:%s"), SeatPair.Key, *Seal.SealId)
				: FString::Printf(TEXT("Support:%d:%s:%02d"), SeatPair.Key, *Seal.SealId, Slot.Level);
			for (const FHeroKillSealModifierDefinition& Modifier : Seal.Modifiers)
			{
				if (!MatchesModifier(SeatPair.Key, Modifier, Skill, TargetSeat, Registry, IsAlive))
				{
					continue;
				}
				FBoundModifier* Merged = bMerge ? Result.FindByPredicate([&](const FBoundModifier& Item)
				{
					return Item.SourceKey == SourceKey && Item.Modifier.ModifierId == Modifier.ModifierId;
				}) : nullptr;
				if (Merged && Merged->Level >= Slot.Level)
				{
					continue;
				}
				FBoundModifier& Bound = Merged ? *Merged : Result.AddDefaulted_GetRef();
				Bound.SourceKey = SourceKey;
				Bound.Level = Slot.Level;
				Bound.Modifier = Modifier;
				if (bOfficial)
				{
					if (Modifier.Kind == EKind::Probability && (Modifier.Op == EOp::AddBp || Modifier.Op == EOp::Override))
					{
						Bound.Modifier.Value = FHeroKillSealModifierValue::MakeInt(OfficialBp);
					}
					continue;
				}
				if (Modifier.Value.Type != FHeroKillSealModifierValue::EType::Int)
				{
					continue;
				}
				// 同一参数有多条操作时只按修正 ID 取等级值，避免把一份数值套给多条操作。
				const FHeroKillEffectParamValue* LevelValue = Level->Parameters.Find(Modifier.ModifierId);
				const bool bSharedParameter = Seal.Modifiers.ContainsByPredicate([&Modifier](const FHeroKillSealModifierDefinition& Other)
				{
					return &Other != &Modifier && Other.Parameter == Modifier.Parameter;
				});
				if (!LevelValue && !bSharedParameter)
				{
					LevelValue = Level->Parameters.Find(Modifier.Parameter);
					if (!LevelValue && Modifier.Kind == EKind::Probability && Modifier.Op == EOp::AddBp && Modifier.Parameter == TEXT("BaseProbBp"))
					{
						LevelValue = Level->Parameters.Find(TEXT("BonusBp"));
					}
				}
				if (LevelValue)
				{
					LevelValue->TryGetInt(Bound.Modifier.Value.IntValue);
				}
			}
		}
	}
	Result.StableSort([](const FBoundModifier& A, const FBoundModifier& B)
	{
		if (A.Modifier.Priority != B.Modifier.Priority) return A.Modifier.Priority > B.Modifier.Priority;
		if (A.SourceKey != B.SourceKey) return A.SourceKey < B.SourceKey;
		return A.Modifier.ModifierId < B.Modifier.ModifierId;
	});
	return Result;
}

bool FHKLoadoutRuntime::EvaluateCondition(
	const FHKEffectiveSkill& Effective,
	const FString& ConditionId,
	const FHKSourceRegistry& Registry,
	FIsSeatAlive IsAlive) const
{
	if (ConditionId == TEXT("COND_OWNER_ALIVE"))
	{
		return IsAlive(Effective.OwnerSeat);
	}
	if (ConditionId == TEXT("COND_SOURCE_PRESENT"))
	{
		const FHKSourceInstance* Inst = Registry.FindInstance(Effective.SourceInstanceId);
		return Inst && Inst->bActive && Inst->bOwnerAlive && Inst->DisableTokens.IsEmpty();
	}
	if (ConditionId == TEXT("COND_TARGET_LEGAL"))
	{
		const FString& Rule = Effective.Definition.TargetRule;
		if (Rule == TEXT("None"))
		{
			return true;
		}
		const int32 CheckSeat = Effective.EffectBeneficiarySeat != INDEX_NONE ? Effective.EffectBeneficiarySeat : Effective.TargetSeat;
		if (CheckSeat != INDEX_NONE)
		{
			return IsAlive(CheckSeat) && HKLoadoutEvaluationInternal::IsTargetAllowed(Rule, Effective.OwnerSeat, CheckSeat);
		}
		// 没有事件目标时效果落在持有者自身，只要求持有者存活；目标规则由受理入口另行核验。
		return IsAlive(Effective.OwnerSeat);
	}
	return false;
}

bool FHKLoadoutRuntime::ResolveEffectiveSkill(
	uint64 SourceInstanceId,
	int32 TargetSeat,
	const FHKSourceRegistry& Registry,
	FIsSeatAlive IsAlive,
	FHKEffectiveSkill& OutEffective) const
{
	using namespace HKLoadoutEvaluationInternal;
	using EOp = EHeroKillSealModifierOp;
	using EKind = EHeroKillSealModifierKind;
	using EType = FHeroKillSealModifierValue::EType;

	OutEffective = FHKEffectiveSkill();
	const FHKLoadoutSkillInstance* Skill = FindSkill(SourceInstanceId);
	const FHKSourceInstance* Inst = Registry.FindInstance(SourceInstanceId);
	const FHeroKillSkillDefinition* BaseDef = Skill ? FindSkillDefinition(Skill->SkillId) : nullptr;
	if (!BaseDef || !Inst || !Inst->bActive || !Inst->bOwnerAlive || !Inst->DisableTokens.IsEmpty())
	{
		return false;
	}
	OutEffective.OwnerSeat = Skill->OwnerSeat;
	OutEffective.TargetSeat = TargetSeat;
	OutEffective.SourceInstanceId = SourceInstanceId;
	OutEffective.SourceGeneration = Skill->SourceGeneration;
	OutEffective.Definition = *BaseDef;
	FHeroKillSkillDefinition& Def = OutEffective.Definition;
	OutEffective.SkillLevel = ApplyMainSealLevel(*Skill, Def);

	const TArray<FBoundModifier> Bound = CollectModifiers(*Skill, TargetSeat, Registry, IsAlive);
	TMap<FString, int64> NumericDeltas;
	TMap<FString, int64> QuotaDeltas;
	FString ReplacedCondition;
	TArray<FString> AppendedConditions;
	for (const FBoundModifier& Entry : Bound)
	{
		const FHeroKillSealModifierDefinition& Mod = Entry.Modifier;
		const bool bInt = Mod.Value.Type == EType::Int;
		if (Mod.Kind == EKind::Probability && bInt && Mod.Op <= EOp::Override)
		{
			FHeroKillProbModifier& Prob = OutEffective.ProbModifiers.AddDefaulted_GetRef();
			Prob.StableSourceKey = Entry.SourceKey;
			Prob.ModifierId = Mod.ModifierId;
			Prob.Op = static_cast<uint8>(Mod.Op); // 前五个算子的编号与概率流水线一致
			Prob.Amount = Mod.Value.IntValue;
			Prob.Priority = Mod.Priority;
		}
		else if (Mod.Kind == EKind::NumericParam && Mod.Op == EOp::Add && bInt)
		{
			NumericDeltas.FindOrAdd(Mod.Parameter) += Mod.Value.IntValue;
		}
		else if (Mod.Kind == EKind::QuotaCostCondition && Mod.Op == EOp::Add && bInt)
		{
			QuotaDeltas.FindOrAdd(Mod.Parameter) += Mod.Value.IntValue;
		}
		else if (Mod.Kind == EKind::QuotaCostCondition && Mod.Value.Type == EType::String && !Mod.Value.StringValue.IsEmpty())
		{
			if (Mod.Op == EOp::ReplaceCondition && ReplacedCondition.IsEmpty())
			{
				ReplacedCondition = Mod.Value.StringValue;
			}
			else if (Mod.Op == EOp::AppendCondition)
			{
				AppendedConditions.AddUnique(Mod.Value.StringValue);
			}
		}
	}
#if WITH_DEV_AUTOMATION_TESTS
	for (const FHKLoadoutContributor& Contrib : Skill->Contributors)
	{
		if (Contrib.bTestTempStatus && Contrib.TestBonusBp != 0)
		{
			FHeroKillProbModifier& Prob = OutEffective.ProbModifiers.AddDefaulted_GetRef();
			Prob.StableSourceKey = FString::Printf(TEXT("TempStatus:%d:%s"), Skill->OwnerSeat, *Contrib.ContributorId);
			Prob.ModifierId = TEXT("MOD_TEMP_STATUS_BP");
			Prob.Op = static_cast<uint8>(EOp::AddBp);
			Prob.Amount = Contrib.TestBonusBp;
			Prob.Priority = 0;
		}
	}
#endif

	const bool bConsumesDistance = FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(&Catalog.CardsById, Def, TEXT("Distance"))
		|| FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(&Catalog.CardsById, Def, TEXT("AttackRange"));
	Def.SealAttackRangeDelta = bConsumesDistance
		? static_cast<int32>(FMath::Clamp<int64>(NumericDeltas.FindRef(TEXT("Distance")) + NumericDeltas.FindRef(TEXT("AttackRange")), MIN_int32, MAX_int32))
		: 0;
	const bool bConsumesTargetCount = FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(&Catalog.CardsById, Def, TEXT("TargetCount"));
	Def.SealTargetCountDelta = bConsumesTargetCount
		? static_cast<int32>(FMath::Clamp<int64>(NumericDeltas.FindRef(TEXT("TargetCount")), MIN_int32, MAX_int32))
		: 0;
	for (FHeroKillEffectSpec& Effect : Def.Effects)
	{
		// 摸牌与回复缺省值为 1，先补出缺省参数再叠加增量。
		const TCHAR* DefaultParam = Effect.HandlerId == TEXT("EFF_DRAW_CARDS") ? TEXT("DrawCount")
			: (Effect.HandlerId == TEXT("EFF_HEAL_HP") ? TEXT("Heal") : nullptr);
		if (DefaultParam && NumericDeltas.Contains(DefaultParam) && !Effect.Params.Contains(DefaultParam))
		{
			Effect.Params.Add(DefaultParam, FHeroKillEffectParamValue::MakeInt(1));
		}
		for (TPair<FString, FHeroKillEffectParamValue>& Param : Effect.Params)
		{
			const int64* Delta = NumericDeltas.Find(Param.Key);
			int32 BaseValue = 0;
			// 只改处理器真正读取的参数，与绑定诊断口径一致。
			if (Delta && Param.Value.TryGetInt(BaseValue)
				&& FHeroKillSkillCapabilityQuery::DoesEffectConsumeNumericParamForCards(&Catalog.CardsById, Effect, Param.Key))
			{
				Param.Value = FHeroKillEffectParamValue::MakeInt(ClampNumericParam(Param.Key, static_cast<int64>(BaseValue) + *Delta));
			}
		}
	}

	if (const int64* Delta = QuotaDeltas.Find(TEXT("LimitPerTurn")))
	{
		ApplyLimitDelta(*Delta, Def.LimitPerTurn, OutEffective.bTurnLimitZeroed);
	}
	if (const int64* Delta = QuotaDeltas.Find(TEXT("LimitPerMatch")))
	{
		ApplyLimitDelta(*Delta, Def.LimitPerMatch, OutEffective.bMatchLimitZeroed);
	}
	Def.Cost.DiscardCount = AddClamped(Def.Cost.DiscardCount,
		QuotaDeltas.FindRef(TEXT("DiscardCount")) + QuotaDeltas.FindRef(TEXT("CostDiscardCount")));
	Def.Cost.CardCount = AddClamped(Def.Cost.CardCount, QuotaDeltas.FindRef(TEXT("CardCount")));
	Def.CostDiscardCount = Def.Cost.DiscardCount;
	Def.CostCardCount = Def.Cost.CardCount;

	if (!ReplacedCondition.IsEmpty())
	{
		Def.ConditionIds = { ReplacedCondition };
	}
	for (const FString& ConditionId : AppendedConditions)
	{
		Def.ConditionIds.AddUnique(ConditionId);
	}

	Def.AppendedSealEffects.Reset();
	const FString Timing = !Def.ListenTiming.IsEmpty() ? Def.ListenTiming
		: (Def.TriggerMode == EHeroKillSkillTriggerMode::Active ? FString(TEXT("ActivePlayPhase")) : FString());
	for (const FBoundModifier& Entry : Bound)
	{
		const FHeroKillSealModifierDefinition& Mod = Entry.Modifier;
		const FHeroKillSealAppendedSubEffect& Sub = Mod.Value.SubEffect;
		if (Mod.Kind != EKind::AppendedSubEffect || Mod.Op != EOp::AppendEffect || Mod.Value.Type != EType::SubEffect
			|| (!Sub.TriggerTiming.IsEmpty() && Sub.TriggerTiming != TEXT("OnSuccess") && Sub.TriggerTiming != Timing)
			|| Sub.ConditionIds.ContainsByPredicate([&](const FString& Id) { return !EvaluateCondition(OutEffective, Id, Registry, IsAlive); }))
		{
			continue;
		}
		FHeroKillSealAppendedRuntimeEffect& Added = Def.AppendedSealEffects.AddDefaulted_GetRef();
		Added.SourceKey = Entry.SourceKey;
		Added.ModifierId = Mod.ModifierId;
		Added.Effect = Sub.Effect;
	}
	return true;
}

bool FHKLoadoutRuntime::ValidateEffects(const FHKEffectiveSkill& Effective, EHKAtomicMoment ListenMoment, FString& OutError)
{
	const FHeroKillSkillDefinition& Def = Effective.Definition;
	if (!FHeroKillSkillCapabilityQuery::ValidateTriggerTimingTerminalConstraint(Def, OutError)) return false;
	if (Def.Effects.Num() == 1 && (Def.Effects[0].HandlerId == TEXT("EFF_GIVE_HAND")
		|| Def.Effects[0].HandlerId == TEXT("EFF_SWAP_HANDS")))
	{
		if (Def.TriggerMode == EHeroKillSkillTriggerMode::Active && Def.TargetRule == TEXT("Other")
			&& Effective.GetTotalCostCount() == 0 && Def.AppendedSealEffects.IsEmpty()
			&& Def.Effects[0].Params.IsEmpty()) return true;
		OutError = TEXT("整手转交或等量交换仅允许独立无费用的单目标主动效果");
		return false;
	}
	if (Def.Effects.Num() == 2 && Def.Effects[0].HandlerId == TEXT("EFF_LOSE_HP")
		&& Def.Effects[1].HandlerId == TEXT("EFF_DEAL_DAMAGE"))
	{
		// 自减与后续单项技能伤害必须锁在同一主动技能、同一目标下。
		int32 Loss = 0;
		int32 Damage = 0;
		const auto* Hp = Def.Effects[0].Params.Find(TEXT("HpLoss"));
		const auto* Amount = Def.Effects[1].Params.Find(TEXT("Damage"));
		if (Def.TriggerMode == EHeroKillSkillTriggerMode::Active && Def.TargetRule == TEXT("Other")
			&& Hp && Hp->TryGetInt(Loss) && Loss == 1 && Amount && Amount->TryGetInt(Damage) && Damage == 1
			&& !Def.Effects[0].Params.Contains(TEXT("RequireTargetChoice"))
			&& !Def.Effects[1].Params.Contains(TEXT("RequireTargetChoice"))
			&& Def.AppendedSealEffects.IsEmpty()) return true;
		OutError = TEXT("自减后独立伤害须为对其他单席的主动技，自减与伤害各一点");
		return false;
	}
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		if (Effect.HandlerId == HKLoadoutEvaluationInternal::ConvertHandlerId)
		{
			if (Def.TriggerMode != EHeroKillSkillTriggerMode::Active || Def.Effects.Num() != 1 || !Def.AppendedSealEffects.IsEmpty())
			{
				OutError = FString::Printf(TEXT("技能 %s 的 EFF_VIRTUAL_CARD_CONVERT 只能作为主动技能的唯一效果且不支持辅印追加子效果"), *Def.SkillId);
				return false;
			}
			continue;
		}
		if (!HKLoadoutEvaluationInternal::ValidateEffect(Def.SkillId, Effect, ListenMoment, OutError))
		{
			return false;
		}
	}
	for (const FHeroKillSealAppendedRuntimeEffect& Appended : Def.AppendedSealEffects)
	{
		if (!HKLoadoutEvaluationInternal::ValidateEffect(Def.SkillId, Appended.Effect, ListenMoment, OutError))
		{
			return false;
		}
	}
	return true;
}

TArray<FHeroKillSealBindingDiagnostic> FHKLoadoutRuntime::GetBindingDiagnostics(int32 Seat, int32 TargetSeat, const FHKSourceRegistry& Registry, FIsSeatAlive IsAlive) const
{
	TArray<FHeroKillSealBindingDiagnostic> Diagnostics;
	const FHKSeatLoadoutConfig* Config = Seats.Find(Seat);
	if (!Config)
	{
		return Diagnostics;
	}
	for (const FHeroKillSealSlot& Slot : Config->Slots)
	{
		if (Slot.Category != EHeroKillSealCategory::Support)
		{
			continue;
		}
		for (const FHeroKillSealModifierDefinition& Modifier : Catalog.SupportSealsById.FindChecked(Slot.SealId).Modifiers)
		{
			bool bMatched = false;
			bool bConsumed = Modifier.Kind != EHeroKillSealModifierKind::NumericParam;
			for (const FHKLoadoutSkillInstance& Skill : Skills)
			{
				if (!MatchesModifier(Seat, Modifier, Skill, TargetSeat, Registry, IsAlive))
				{
					continue;
				}
				bMatched = true;
				bConsumed = bConsumed || FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(
					&Catalog.CardsById, *FindSkillDefinition(Skill.SkillId), Modifier.Parameter);
			}
			if (bMatched && bConsumed)
			{
				continue;
			}
			FHeroKillSealBindingDiagnostic& Item = Diagnostics.AddDefaulted_GetRef();
			Item.OwnerSeat = Seat;
			Item.Slot = Slot;
			Item.ModifierId = Modifier.ModifierId;
			if (bMatched)
			{
				Item.Target = Modifier.Parameter;
				Item.Reason = TEXT("Inactive: UnsupportedNumericParam");
			}
			else
			{
				Item.Target = Modifier.TargetSkillTag.IsEmpty() ? Modifier.TargetSkillId : Modifier.TargetSkillTag;
			}
		}
	}
	return Diagnostics;
}
