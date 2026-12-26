// 版权与工程归属：HeroKill
// 职责：实现配装装配层的印槽校验、来源注册、换槽提交、辅印匹配、有效定义求值与绑定诊断。
// 依赖：HKLoadoutAssembly.h、HKAtomicCatalog.h 与 HeroKillSkillCapabilityQuery.h。
// 生命周期边界：纯值计算，零 UObject、零浮点、零 I/O，不访问随机流与卡牌区域。

#include "Kernel/HKLoadoutAssembly.h"

#include "Kernel/HKAtomicCatalog.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

namespace HKLoadoutAssemblyInternal
{
	const TCHAR* const ConvertHandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");

	EHKSourceMergePolicy ToMergePolicy(EHeroKillSameNameConflictPolicy Policy)
	{
		switch (Policy)
		{
		case EHeroKillSameNameConflictPolicy::Merge: return EHKSourceMergePolicy::Merge;
		case EHeroKillSameNameConflictPolicy::Independent: return EHKSourceMergePolicy::Independent;
		default: return EHKSourceMergePolicy::Reject;
		}
	}

	/** 按时刻决定注册表初筛订阅关系：H02 与 A14 攻防双侧均可监听，由四角色解析器精确判别资格。 */
	EHKSubscriptionRelation GetRelationForMoment(EHKAtomicMoment Moment)
	{
		switch (Moment)
		{
		case EHKAtomicMoment::H02:
		case EHKAtomicMoment::A14:
			return EHKSubscriptionRelation::AnySeat;
		case EHKAtomicMoment::H08:
			return EHKSubscriptionRelation::OriginalSource;
		case EHKAtomicMoment::H09:
		case EHKAtomicMoment::L01:
		case EHKAtomicMoment::L09:
			return EHKSubscriptionRelation::FinalDamaged;
		case EHKAtomicMoment::H14:
		case EHKAtomicMoment::H15:
			return EHKSubscriptionRelation::Affected;
		default:
			return EHKSubscriptionRelation::Actor;
		}
	}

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

void FHKLoadoutRuntime::Reset()
{
	Catalog = FHKLoadoutCatalog();
	Seats.Reset();
	Skills.Reset();
}

const FHKLoadoutSkillInstance* FHKLoadoutRuntime::FindSkill(uint64 SourceInstanceId) const
{
	return Skills.FindByPredicate([SourceInstanceId](const FHKLoadoutSkillInstance& Skill)
	{
		return Skill.SourceInstanceId == SourceInstanceId;
	});
}

const FHKLoadoutSkillInstance* FHKLoadoutRuntime::FindActiveModeSkill(int32 Seat, const FString& SkillId, const FHKSourceRegistry& Registry) const
{
	const FHKLoadoutSkillInstance* Best = nullptr;
	int32 BestUsed = 0;
	for (const FHKLoadoutSkillInstance& Skill : Skills)
	{
		const FHKSourceInstance* Inst = Registry.FindInstance(Skill.SourceInstanceId);
		if (Skill.OwnerSeat != Seat || Skill.SkillId != SkillId || !Inst || !Inst->bActive
			|| Inst->Spec.Channel != EHKSourceChannel::Active)
		{
			continue;
		}
		if (!Best || Inst->UsedThisTurn < BestUsed)
		{
			Best = &Skill;
			BestUsed = Inst->UsedThisTurn;
		}
	}
	return Best;
}

bool FHKLoadoutRuntime::ValidateSlots(const FHKSeatLoadoutConfig& Config, FString& OutError, FHeroKillSealSlotError* OutSlotError) const
{
	FHeroKillSingleHeroLoadoutInput Input;
	Input.Mode = Config.Mode;
	Input.Hero = &Config.Hero;
	Input.HeroStar = Config.HeroStar;
	Input.HeroLevel = Config.HeroLevel;
	Input.Slots = Config.Slots;
	Input.CardsById = &Catalog.CardsById;
	Input.SkillsById = &Catalog.SkillsById;
	Input.MainSealsById = &Catalog.MainSealsById;
	Input.SupportSealsById = &Catalog.SupportSealsById;
	Input.bIncludeBindingDiagnostics = false;
	const FHeroKillSingleHeroLoadoutResult Result = FHeroKillSingleHeroLoadoutValidator::Validate(Input);
	if (Result.bValid)
	{
		return true;
	}
	if (Result.SlotIssues.Num() > 0)
	{
		const FHeroKillSingleHeroSlotIssue& Issue = Result.SlotIssues[0];
		OutError = Issue.Reason.IsEmpty() ? FString(TEXT("配装校验未通过")) : Issue.Reason;
		if (OutSlotError)
		{
			OutSlotError->Slot = Issue.Slot;
			OutSlotError->ConflictingSlot = Issue.ConflictingSlot;
			OutSlotError->Reason = OutError;
		}
	}
	else
	{
		OutError = Result.HeroIssueReason.IsEmpty() ? FString(TEXT("配装校验未通过")) : Result.HeroIssueReason;
		if (OutSlotError)
		{
			OutSlotError->Slot = FHeroKillSealSlot();
			OutSlotError->ConflictingSlot.Reset();
			OutSlotError->Reason = OutError;
		}
	}
	return false;
}

bool FHKLoadoutRuntime::ConfigureConvert(const FHeroKillSkillDefinition& Def, FHKSourceRegistrationSpec& OutSpec, FString& OutError) const
{
	FString CardId;
	const FHeroKillEffectParamValue* CardParam = Def.Effects[0].Params.Find(TEXT("VirtualCardId"));
	const FHeroKillCardDefinition* Card = (CardParam && CardParam->TryGetString(CardId)) ? Catalog.CardsById.Find(CardId) : nullptr;
	if (!Card || !Card->bEnabled || Def.Effects.Num() != 1)
	{
		OutError = FString::Printf(TEXT("转化技能 %s 必须只有一个转化效果并指向已启用的牌定义"), *Def.SkillId);
		return false;
	}
	if (Card->Category == EHeroKillCardCategory::Trick)
	{
		OutSpec.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::TrickUse);
		OutSpec.AllowedAuthRoles.Add(EHKCardRole::Trick);
	}
	else if (!Card->Effects.IsEmpty() && Card->Effects[0].HandlerId == TEXT("EFF_DEAL_DAMAGE"))
	{
		OutSpec.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::StrikeActive);
		OutSpec.AllowedAuthRoles.Add(EHKCardRole::Strike);
	}
	else
	{
		OutError = FString::Printf(TEXT("转化技能 %s 的目标牌 %s 既不是锦囊也不是攻击牌，当前不支持"), *Def.SkillId, *CardId);
		return false;
	}
	// 实际张数由有效费用决定，这里只放开静态上限；零底牌也要等有效费用为 0 才放行。
	OutSpec.bAllowVirtualConvert = true;
	OutSpec.bAllowZeroBacking = true;
	OutSpec.MaxBackingCards = MAX_int32;
	OutSpec.AllowedEffectiveCardIds.Add(CardId);
	OutSpec.RequiredBackingColor = Def.Cost.bHasRequiredColor ? Def.Cost.RequiredColor : EHeroKillCardColor::None;
	return true;
}

bool FHKLoadoutRuntime::RegisterGrant(
	int32 Seat,
	const FHeroKillSkillDefinition& Def,
	EHeroKillSameNameConflictPolicy Policy,
	int32 MainSlotIndex,
	const FString& SealId,
	FHKSourceRegistry& InOutRegistry,
	uint64 CommitSeq,
	FString& OutError)
{
	const bool bInnate = MainSlotIndex == INDEX_NONE;
	FHKSourceRegistrationSpec Spec;
	Spec.OwnerSeat = Seat;
	Spec.SkillId = Def.SkillId;
	Spec.HandlerId = TEXT("LOADOUT_SKILL");
	Spec.Category = bInnate ? EHKSourceCategory::Innate : EHKSourceCategory::MainSeal;
	Spec.SameNamePolicy = HKLoadoutAssemblyInternal::ToMergePolicy(Policy);
	Spec.ContributorId = bInnate ? FString(TEXT("Innate")) : FString::Printf(TEXT("MainSlot:%d:%s"), MainSlotIndex, *SealId);
	Spec.AnchorKey = FString::Printf(TEXT("Loadout:%d:%s"), Seat, *Spec.ContributorId);
	Spec.Priority = Def.Priority;
	Spec.EffectTargetRule = EHKEffectTargetRule::Self;
	Spec.bMandatory = Def.TriggerMode == EHeroKillSkillTriggerMode::MandatoryTrigger;
	// 限次随辅印变化，由有效定义统一把关；注册表只负责计次，因此静态上限保持 0。

	switch (Def.TriggerMode)
	{
	case EHeroKillSkillTriggerMode::Active:
		Spec.Channel = EHKSourceChannel::Active;
		if (!Def.Effects.IsEmpty() && Def.Effects[0].HandlerId == HKLoadoutAssemblyInternal::ConvertHandlerId
			&& !ConfigureConvert(Def, Spec, OutError))
		{
			return false;
		}
		break;
	case EHeroKillSkillTriggerMode::Passive:
		Spec.Channel = EHKSourceChannel::Aura;
		break;
	default:
	{
		bool bEmptyActive = false;
		if (!FHKAtomicCatalog::TryParseBusinessTiming(Def.ListenTiming, Spec.ListenMoment, bEmptyActive, OutError))
		{
			return false;
		}
		if (bEmptyActive)
		{
			OutError = FString::Printf(TEXT("触发技能 %s 没有指定监听时点"), *Def.SkillId);
			return false;
		}
		Spec.Channel = EHKSourceChannel::EventListener;
		Spec.SubscriptionRelation = HKLoadoutAssemblyInternal::GetRelationForMoment(Spec.ListenMoment);
		if (Def.JudgmentUnit == EHeroKillSkillJudgmentUnit::PerDamagePoint)
		{
			Spec.UnitKind = EHKUnitKind::PerDamagePoint;
		}
		break;
	}
	}

	uint64 SourceId = 0ULL;
	uint32 Generation = 0U;
	if (!InOutRegistry.TryRegisterSource(Spec, CommitSeq, SourceId, Generation, OutError))
	{
		return false;
	}
	FHKLoadoutSkillInstance* Skill = Skills.FindByPredicate([SourceId](const FHKLoadoutSkillInstance& Item)
	{
		return Item.SourceInstanceId == SourceId;
	});
	if (!Skill)
	{
		Skill = &Skills.AddDefaulted_GetRef();
		Skill->OwnerSeat = Seat;
		Skill->SkillId = Def.SkillId;
		Skill->SourceInstanceId = SourceId;
		Skill->SourceGeneration = Generation;
	}
	Skill->Contributors.Add({ bInnate, MainSlotIndex, Spec.ContributorId });
	return true;
}

bool FHKLoadoutRuntime::RegisterMainSeal(int32 Seat, const FHeroKillSealSlot& Slot, FHKSourceRegistry& InOutRegistry, uint64 CommitSeq, FString& OutError)
{
	const FHeroKillMainSealDefinition& Seal = Catalog.MainSealsById.FindChecked(Slot.SealId);
	for (const FString& SkillId : Seal.GrantedSkillIds)
	{
		const FHeroKillSkillDefinition* Def = Catalog.SkillsById.Find(SkillId);
		if (!Def || !Def->bEnabled || Def->SourceCategory != EHeroKillSkillDefSource::MainSeal)
		{
			OutError = FString::Printf(TEXT("主印 %s 授予的技能 %s 缺失、禁用或来源非法"), *Slot.SealId, *SkillId);
			return false;
		}
		if (!RegisterGrant(Seat, *Def, Seal.DuplicatePolicy, Slot.SlotIndex, Slot.SealId, InOutRegistry, CommitSeq, OutError))
		{
			return false;
		}
	}
	return true;
}

bool FHKLoadoutRuntime::TryInitialize(
	const FHKLoadoutCatalog& InCatalog,
	const TMap<int32, FHKSeatLoadoutConfig>& InSeats,
	int32 SeatCount,
	FHKSourceRegistry& InOutRegistry,
	uint64& InOutCommitSeq,
	FString& OutError)
{
	Reset();
	Catalog = InCatalog;
	// 按座位号装配，来源编号不受配置表遍历顺序影响。
	for (const TPair<int32, FHKSeatLoadoutConfig>& Pair : InSeats)
	{
		if (Pair.Key < 0 || Pair.Key >= SeatCount)
		{
			OutError = FString::Printf(TEXT("配装席位 %d 越界"), Pair.Key);
			return false;
		}
	}
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		const FHKSeatLoadoutConfig* Config = InSeats.Find(Seat);
		if (!Config)
		{
			continue;
		}
		FHKSeatLoadoutConfig Initial = *Config;
		Initial.Slots.Reset();
		if (!ValidateSlots(Initial, OutError))
		{
			return false;
		}
		Seats.Add(Seat, Initial);
		const uint64 CommitSeq = InOutCommitSeq++;
		for (const FString& SkillId : Initial.Hero.InnateSkillIds)
		{
			const FHeroKillSkillDefinition* Def = Catalog.SkillsById.Find(SkillId);
			if (!Def || !Def->bEnabled)
			{
				OutError = FString::Printf(TEXT("英雄 %s 的自带技能 %s 缺失或已禁用"), *Initial.Hero.HeroId, *SkillId);
				return false;
			}
			if (!RegisterGrant(Seat, *Def, Def->SameNamePolicy, INDEX_NONE, FString(), InOutRegistry, CommitSeq, OutError))
			{
				return false;
			}
		}
		if (!TrySetSlots(Seat, Config->Slots, InOutRegistry, InOutCommitSeq, OutError))
		{
			return false;
		}
	}
	return true;
}

bool FHKLoadoutRuntime::TrySetSlots(
	int32 Seat,
	const TArray<FHeroKillSealSlot>& NewSlots,
	FHKSourceRegistry& InOutRegistry,
	uint64& InOutCommitSeq,
	FString& OutError,
	FHeroKillSealSlotError* OutSlotError)
{
	const FHKSeatLoadoutConfig* Current = Seats.Find(Seat);
	if (!Current)
	{
		OutError = FString::Printf(TEXT("座位 %d 没有配装，无法修改印槽"), Seat);
		if (OutSlotError)
		{
			OutSlotError->ConflictingSlot.Reset();
			OutSlotError->Reason = OutError;
		}
		return false;
	}
	FHKSeatLoadoutConfig Next = *Current;
	Next.Slots = NewSlots;
	if (!ValidateSlots(Next, OutError, OutSlotError))
	{
		return false;
	}
	Next.Slots.RemoveAll([](const FHeroKillSealSlot& Slot) { return Slot.SealId.IsEmpty(); });
	Next.Slots.Sort([](const FHeroKillSealSlot& A, const FHeroKillSealSlot& B)
	{
		return A.Category == B.Category ? A.SlotIndex < B.SlotIndex : A.Category < B.Category;
	});

	const auto HasSameMain = [](const TArray<FHeroKillSealSlot>& Slots, const FHeroKillSealSlot& Wanted)
	{
		return Slots.ContainsByPredicate([&Wanted](const FHeroKillSealSlot& Slot)
		{
			return Slot.Category == EHeroKillSealCategory::Main && Slot.SlotIndex == Wanted.SlotIndex && Slot.SealId == Wanted.SealId;
		});
	};

	// 全部改动先落在副本上，任何一步失败都直接丢弃，不需要回滚。
	FHKLoadoutRuntime ShadowRuntime = *this;
	FHKSourceRegistry ShadowRegistry = InOutRegistry;
	const uint64 CommitSeq = InOutCommitSeq;
	for (const FHeroKillSealSlot& Old : Current->Slots)
	{
		if (Old.Category != EHeroKillSealCategory::Main || HasSameMain(Next.Slots, Old))
		{
			continue;
		}
		for (FHKLoadoutSkillInstance& Skill : ShadowRuntime.Skills)
		{
			const int32 Index = Skill.Contributors.IndexOfByPredicate([&Old](const FHKLoadoutContributor& Item)
			{
				return !Item.bInnate && Item.MainSlotIndex == Old.SlotIndex;
			});
			if (Skill.OwnerSeat != Seat || Index == INDEX_NONE)
			{
				continue;
			}
			// 持有者阵亡后来源已整体失活，此时只需要去掉配装侧的贡献记录。
			const FHKSourceInstance* Inst = ShadowRegistry.FindInstance(Skill.SourceInstanceId);
			bool bDeactivated = false;
			if (Inst && Inst->bActive
				&& !ShadowRegistry.TryRemoveContributor(Skill.SourceInstanceId, Skill.Contributors[Index].ContributorId, CommitSeq, bDeactivated, OutError))
			{
				return false;
			}
			Skill.Contributors.RemoveAt(Index);
		}
	}
	ShadowRuntime.Skills.RemoveAll([](const FHKLoadoutSkillInstance& Skill) { return Skill.Contributors.IsEmpty(); });
	for (const FHeroKillSealSlot& Slot : Next.Slots)
	{
		if (Slot.Category == EHeroKillSealCategory::Main && !HasSameMain(Current->Slots, Slot)
			&& !ShadowRuntime.RegisterMainSeal(Seat, Slot, ShadowRegistry, CommitSeq, OutError))
		{
			return false;
		}
	}
	ShadowRuntime.Seats.Add(Seat, MoveTemp(Next));
	*this = MoveTemp(ShadowRuntime);
	InOutRegistry = MoveTemp(ShadowRegistry);
	++InOutCommitSeq;
	return true;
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
			return IsAlive(CheckSeat) && HKLoadoutAssemblyInternal::IsTargetAllowed(Rule, Effective.OwnerSeat, CheckSeat);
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
	using namespace HKLoadoutAssemblyInternal;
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
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		if (Effect.HandlerId == HKLoadoutAssemblyInternal::ConvertHandlerId)
		{
			if (Def.TriggerMode != EHeroKillSkillTriggerMode::Active || Def.Effects.Num() != 1 || !Def.AppendedSealEffects.IsEmpty())
			{
				OutError = FString::Printf(TEXT("技能 %s 的 EFF_VIRTUAL_CARD_CONVERT 只能作为主动技能的唯一效果且不支持辅印追加子效果"), *Def.SkillId);
				return false;
			}
			continue;
		}
		if (!HKLoadoutAssemblyInternal::ValidateEffect(Def.SkillId, Effect, ListenMoment, OutError))
		{
			return false;
		}
	}
	for (const FHeroKillSealAppendedRuntimeEffect& Appended : Def.AppendedSealEffects)
	{
		if (!HKLoadoutAssemblyInternal::ValidateEffect(Def.SkillId, Appended.Effect, ListenMoment, OutError))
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
