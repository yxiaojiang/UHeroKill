// 版权与工程归属：HeroKill
// 职责：按对局来源解析辅印目标、生成孤儿诊断并转换万分比修正。
// 依赖：对局印槽、技能注册表及概率修正模型。
// 生命周期边界：从当前快照实时求值，不缓存槽位或实例引用，不抽随机数。

#include "Battle/HeroKillBattle.h"
#include "Probability/HeroKillProbPipeline.h"
#include "Skills/HeroKillSkillEffects.h"

bool FHeroKillBattle::MatchesSealModifier(int32 SealSeat, const FHeroKillSealModifierDefinition& Modifier,
	const FHeroKillSkillInstance& Instance, int32 TargetSeat) const
{
	const bool bOwnerScope = Modifier.Scope == EHeroKillSealBindingScope::Owner
		|| Modifier.Scope == EHeroKillSealBindingScope::OwnerMainSeal;
	if ((bOwnerScope && Instance.OwnerSeat != SealSeat)
		// 目标作用域从事件目标的辅槽取印，再按施术技能的 ID 或标签匹配。
		|| (Modifier.Scope == EHeroKillSealBindingScope::Target && SealSeat != TargetSeat))
	{
		return false;
	}
	const FHeroKillSkillDefinition* Def = FindSkillDefinition(Instance.DefId);
	if (Def == nullptr || !Def->bEnabled
		|| (Modifier.TargetSkillTag.IsEmpty() ? Modifier.TargetSkillId != Instance.DefId : !Def->Tags.Contains(Modifier.TargetSkillTag))
		|| !SkillRegistry.IsInstanceAnchoredAndEnabled(*this, Instance))
	{
		return false;
	}
	const FHeroKillPlayerState* Player = FindPlayer(Instance.OwnerSeat);
	const bool bHasInnate = Player->Hero.InnateSkillIds.Contains(Instance.DefId)
		&& (Instance.Contributors.IsEmpty() ? Instance.Source == EHeroKillSkillInstanceSource::Innate
			: Instance.Contributors.ContainsByPredicate([](const FHeroKillSkillContributor& Contributor)
			{
				return Contributor.bPresent && Contributor.Source == EHeroKillSkillInstanceSource::Innate;
			}));
	if (Modifier.Scope != EHeroKillSealBindingScope::OwnerMainSeal && bHasInnate) return true;

	return EquippedSeals[Instance.OwnerSeat].ContainsByPredicate([&](const FEquippedSeal& Slot)
	{
		const uint64* ContributorId = Slot.Grants.Find(Instance.StableInstanceId);
		return ContributorId != nullptr
			&& (Modifier.TargetMainSlotIndex == INDEX_NONE || Modifier.TargetMainSlotIndex == Slot.Slot.SlotIndex)
			&& Instance.Contributors.ContainsByPredicate([&](const FHeroKillSkillContributor& Contributor)
			{
				return Contributor.bPresent && Contributor.ContributorId == *ContributorId;
			});
	});
}

TArray<FHeroKillSealBindingDiagnostic> FHeroKillBattle::GetSealBindingDiagnostics(int32 Seat, int32 TargetSeat) const
{
	TArray<FHeroKillSealBindingDiagnostic> Diagnostics;
	if (FindPlayer(Seat) == nullptr) return Diagnostics;
	for (const FEquippedSeal& Entry : EquippedSeals[Seat])
	{
		if (Entry.Slot.Category != EHeroKillSealCategory::Support) continue;
		for (const FHeroKillSealModifierDefinition& Modifier : SupportSealsById.FindChecked(Entry.Slot.SealId).Modifiers)
		{
			bool bMatchedSkill = false;
			bool bConsumedNumeric = (Modifier.Kind != EHeroKillSealModifierKind::NumericParam);
			for (const FHeroKillSkillInstance& Instance : SkillRegistry.GetAllInstances())
			{
				if (!MatchesSealModifier(Seat, Modifier, Instance, TargetSeat)) continue;
				bMatchedSkill = true;
				if (!bConsumedNumeric)
				{
					const FHeroKillSkillDefinition* Def = FindSkillDefinition(Instance.DefId);
					// 与运行时解析共用实际效果处理器消费规则，避免存在但无人读取的参数误报生效。
					if (Def != nullptr && FHeroKillSkillEffects::DoesSkillConsumeNumericParam(*this, *Def, Modifier.Parameter))
					{
						bConsumedNumeric = true;
					}
				}
			}
			if (!bMatchedSkill || !bConsumedNumeric)
			{
				FHeroKillSealBindingDiagnostic& Diagnostic = Diagnostics.AddDefaulted_GetRef();
				Diagnostic.OwnerSeat = Seat;
				Diagnostic.Slot = Entry.Slot;
				Diagnostic.ModifierId = Modifier.ModifierId;
				Diagnostic.Target = !bMatchedSkill
					? (Modifier.TargetSkillTag.IsEmpty() ? Modifier.TargetSkillId : Modifier.TargetSkillTag)
					: Modifier.Parameter;
				if (bMatchedSkill && !bConsumedNumeric)
				{
					Diagnostic.Reason = TEXT("Inactive: UnsupportedNumericParam");
				}
			}
		}
	}
	return Diagnostics;
}

TArray<FHeroKillBattle::FBoundSealModifier> FHeroKillBattle::CollectSealModifiers(
	const FHeroKillSkillInstance& Instance, int32 TargetSeat) const
{
	TArray<FBoundSealModifier> Result;
	for (int32 Seat = 0; Seat < UE_ARRAY_COUNT(EquippedSeals); ++Seat)
	{
		for (const FEquippedSeal& Entry : EquippedSeals[Seat])
		{
			if (Entry.Slot.Category != EHeroKillSealCategory::Support) continue;
			const FHeroKillSupportSealDefinition& Seal = SupportSealsById.FindChecked(Entry.Slot.SealId);
			const FHeroKillSealLevelDefinition* Level = nullptr;
			int32 OfficialProbBp = 0;
			FString Reason;
			if (LoadoutMode == EHeroKillLoadoutMode::Official)
			{
				if (!FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp(Seal.Star, Entry.Slot.Level, OfficialProbBp, Reason))
				{
					continue;
				}
			}
			else if (!Seal.TryGetLevelDefinition(Entry.Slot.Level, Level, Reason))
			{
				continue;
			}
			const bool bMerge = Seal.DuplicatePolicy == EHeroKillSameNameConflictPolicy::Merge;
			const FString SourceKey = bMerge ? FString::Printf(TEXT("Support:%d:%s"), Seat, *Seal.SealId)
				: FString::Printf(TEXT("Support:%d:%s:%02d"), Seat, *Seal.SealId, Entry.Slot.Level);
			for (const FHeroKillSealModifierDefinition& Modifier : Seal.Modifiers)
			{
				if (!MatchesSealModifier(Seat, Modifier, Instance, TargetSeat)) continue;
				FBoundSealModifier* Merged = bMerge ? Result.FindByPredicate([&](const FBoundSealModifier& Bound)
				{
					return Bound.SourceKey == SourceKey && Bound.Modifier.ModifierId == Modifier.ModifierId;
				}) : nullptr;
				if (Merged != nullptr && Merged->Level >= Entry.Slot.Level) continue;

				FBoundSealModifier& Bound = Merged != nullptr ? *Merged : Result.AddDefaulted_GetRef();
				Bound.SourceKey = SourceKey;
				Bound.Modifier = Modifier;
				Bound.Level = Entry.Slot.Level;
				if (LoadoutMode == EHeroKillLoadoutMode::Official)
				{
					// 正式模式辅印万分比统一由星级×等级公式给出，不再回退旧品质等级表。
					if (Modifier.Kind == EHeroKillSealModifierKind::Probability
						&& (Modifier.Op == EHeroKillSealModifierOp::AddBp || Modifier.Op == EHeroKillSealModifierOp::Override))
					{
						Bound.Modifier.Value = FHeroKillSealModifierValue::MakeInt(OfficialProbBp);
					}
				}
				else if (Modifier.Value.Type == FHeroKillSealModifierValue::EType::Int && Level != nullptr)
				{
					// 同参数有多个操作时按修正 ID 分别覆盖，避免把一份等级值应用到多条操作。
					const FHeroKillEffectParamValue* Override = Level->Parameters.Find(Modifier.ModifierId);
					if (Override == nullptr && !Seal.Modifiers.ContainsByPredicate([&Modifier](const FHeroKillSealModifierDefinition& Other)
					{
						return &Other != &Modifier && Other.Parameter == Modifier.Parameter;
					}))
					{
						Override = Level->Parameters.Find(Modifier.Parameter);
						if (Override == nullptr && Modifier.Kind == EHeroKillSealModifierKind::Probability
							&& Modifier.Op == EHeroKillSealModifierOp::AddBp && Modifier.Parameter == TEXT("BaseProbBp"))
						{
							Override = Level->Parameters.Find(TEXT("BonusBp"));
						}
					}
					if (Override != nullptr) Override->TryGetInt(Bound.Modifier.Value.IntValue);
				}
			}
		}
	}
	return Result;
}

void FHeroKillBattle::AppendSealProbabilityModifiers(
	const FHeroKillSkillInstance& Instance, int32 TargetSeat, TArray<FHeroKillProbModifier>& OutModifiers) const
{
	for (const FBoundSealModifier& Bound : CollectSealModifiers(Instance, TargetSeat))
	{
		using EOp = EHeroKillSealModifierOp;
		const FHeroKillSealModifierDefinition& Modifier = Bound.Modifier;
		if (Modifier.Kind != EHeroKillSealModifierKind::Probability || Modifier.Value.Type != FHeroKillSealModifierValue::EType::Int) continue;
		FHeroKillProbModifier Value;
		switch (Modifier.Op)
		{
		case EOp::AddBp: Value.Op = 0; break;
		case EOp::AddRelativeBp: Value.Op = 1; break;
		case EOp::ClampMin: Value.Op = 2; break;
		case EOp::ClampMax: Value.Op = 3; break;
		case EOp::Override: Value.Op = 4; break;
		default: continue;
		}
		Value.StableSourceKey = Bound.SourceKey;
		Value.ModifierId = Modifier.ModifierId;
		Value.Amount = Modifier.Value.IntValue;
		Value.Priority = Modifier.Priority;
		OutModifiers.Add(MoveTemp(Value));
	}
}
