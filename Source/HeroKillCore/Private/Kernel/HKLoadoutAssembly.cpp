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

#if WITH_DEV_AUTOMATION_TESTS
bool FHKLoadoutRuntime::TestOnly_AddTempStatusContributor(
	int32 Seat,
	const FString& SkillId,
	const FString& StatusId,
	EHeroKillSameNameConflictPolicy Policy,
	int32 BonusBp,
	FHKSourceRegistry& InOutRegistry,
	uint64& InOutCommitSeq,
	uint64& OutSourceId,
	FString& OutError)
{
	OutSourceId = 0ULL;
	const FHKSeatLoadoutConfig* SeatCfg = Seats.Find(Seat);
	if (!SeatCfg)
	{
		OutError = FString::Printf(TEXT("座位 %d 未装配配装，无法挂载临时状态贡献"), Seat);
		return false;
	}
	if (SeatCfg->Mode == EHeroKillLoadoutMode::Official)
	{
		OutError = TEXT("正式模式禁止挂载测试临时状态来源（严格执行 B37~40）");
		return false;
	}
	if (StatusId.IsEmpty())
	{
		OutError = TEXT("临时状态标识不可为空");
		return false;
	}
	const FHeroKillSkillDefinition* Def = Catalog.SkillsById.Find(SkillId);
	if (!Def || !Def->bEnabled)
	{
		OutError = FString::Printf(TEXT("临时状态指向的技能 %s 缺失或已禁用"), *SkillId);
		return false;
	}
	const FString ContribId = FString::Printf(TEXT("TempStatus:%s"), *StatusId);
	for (const FHKLoadoutSkillInstance& Existing : Skills)
	{
		if (Existing.OwnerSeat == Seat && Existing.SkillId == SkillId
			&& Existing.Contributors.ContainsByPredicate([&ContribId](const FHKLoadoutContributor& Item) { return Item.ContributorId == ContribId; }))
		{
			OutError = FString::Printf(TEXT("临时状态 %s 已挂载至技能 %s，禁止重复添加"), *StatusId, *SkillId);
			return false;
		}
	}

	FHKSourceRegistrationSpec Spec;
	Spec.OwnerSeat = Seat;
	Spec.SkillId = Def->SkillId;
	Spec.HandlerId = TEXT("LOADOUT_SKILL");
	Spec.Category = EHKSourceCategory::Status;
	Spec.SameNamePolicy = HKLoadoutAssemblyInternal::ToMergePolicy(Policy);
	Spec.ContributorId = ContribId;
	Spec.AnchorKey = FString::Printf(TEXT("Loadout:%d:%s"), Seat, *ContribId);
	Spec.Priority = Def->Priority;
	Spec.EffectTargetRule = EHKEffectTargetRule::Self;
	Spec.bMandatory = Def->TriggerMode == EHeroKillSkillTriggerMode::MandatoryTrigger;
	switch (Def->TriggerMode)
	{
	case EHeroKillSkillTriggerMode::Active:
		Spec.Channel = EHKSourceChannel::Active;
		if (!Def->Effects.IsEmpty() && Def->Effects[0].HandlerId == HKLoadoutAssemblyInternal::ConvertHandlerId
			&& !ConfigureConvert(*Def, Spec, OutError))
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
		if (!FHKAtomicCatalog::TryParseBusinessTiming(Def->ListenTiming, Spec.ListenMoment, bEmptyActive, OutError) || bEmptyActive)
		{
			if (OutError.IsEmpty()) OutError = TEXT("临时状态触发技能缺少监听时点");
			return false;
		}
		Spec.Channel = EHKSourceChannel::EventListener;
		Spec.SubscriptionRelation = HKLoadoutAssemblyInternal::GetRelationForMoment(Spec.ListenMoment);
		if (Def->JudgmentUnit == EHeroKillSkillJudgmentUnit::PerDamagePoint)
		{
			Spec.UnitKind = EHKUnitKind::PerDamagePoint;
		}
		break;
	}
	}

	FHKLoadoutRuntime ShadowRuntime = *this;
	FHKSourceRegistry ShadowRegistry = InOutRegistry;
	const uint64 CommitSeq = InOutCommitSeq;
	uint64 SourceId = 0ULL;
	uint32 Generation = 0U;
	if (!ShadowRegistry.TryRegisterSource(Spec, CommitSeq, SourceId, Generation, OutError))
	{
		return false;
	}
	FHKLoadoutSkillInstance* Skill = ShadowRuntime.Skills.FindByPredicate([SourceId](const FHKLoadoutSkillInstance& Item)
	{
		return Item.SourceInstanceId == SourceId;
	});
	if (!Skill)
	{
		Skill = &ShadowRuntime.Skills.AddDefaulted_GetRef();
		Skill->OwnerSeat = Seat;
		Skill->SkillId = Def->SkillId;
		Skill->SourceInstanceId = SourceId;
		Skill->SourceGeneration = Generation;
	}
	FHKLoadoutContributor Added;
	Added.bInnate = false;
	Added.MainSlotIndex = INDEX_NONE;
	Added.ContributorId = ContribId;
	Added.bTestTempStatus = true;
	Added.TestBonusBp = BonusBp;
	Skill->Contributors.Add(Added);

	*this = MoveTemp(ShadowRuntime);
	InOutRegistry = MoveTemp(ShadowRegistry);
	++InOutCommitSeq;
	OutSourceId = SourceId;
	return true;
}

bool FHKLoadoutRuntime::TestOnly_RemoveTempStatusContributor(
	int32 Seat,
	const FString& SkillId,
	const FString& StatusId,
	FHKSourceRegistry& InOutRegistry,
	uint64& InOutCommitSeq,
	FString& OutError)
{
	const FString ContribId = FString::Printf(TEXT("TempStatus:%s"), *StatusId);
	FHKLoadoutRuntime ShadowRuntime = *this;
	FHKSourceRegistry ShadowRegistry = InOutRegistry;
	const uint64 CommitSeq = InOutCommitSeq;
	bool bFound = false;
	for (FHKLoadoutSkillInstance& Skill : ShadowRuntime.Skills)
	{
		if (Skill.OwnerSeat != Seat || Skill.SkillId != SkillId)
		{
			continue;
		}
		const int32 Idx = Skill.Contributors.IndexOfByPredicate([&ContribId](const FHKLoadoutContributor& Item)
		{
			return Item.bTestTempStatus && Item.ContributorId == ContribId;
		});
		if (Idx == INDEX_NONE)
		{
			continue;
		}
		const FHKSourceInstance* Inst = ShadowRegistry.FindInstance(Skill.SourceInstanceId);
		bool bDeactivated = false;
		if (Inst && Inst->bActive
			&& !ShadowRegistry.TryRemoveContributor(Skill.SourceInstanceId, ContribId, CommitSeq, bDeactivated, OutError))
		{
			return false;
		}
		Skill.Contributors.RemoveAt(Idx);
		bFound = true;
		break;
	}
	if (!bFound)
	{
		OutError = FString::Printf(TEXT("未找到座位 %d 技能 %s 的临时状态贡献 %s"), Seat, *SkillId, *StatusId);
		return false;
	}
	ShadowRuntime.Skills.RemoveAll([](const FHKLoadoutSkillInstance& Skill) { return Skill.Contributors.IsEmpty(); });
	*this = MoveTemp(ShadowRuntime);
	InOutRegistry = MoveTemp(ShadowRegistry);
	++InOutCommitSeq;
	return true;
}
#endif
