// 版权与工程归属：HeroKill
// 职责：实现不创建虚构双人局的单将双模式（正式/演示）配装校验与辅印绑定诊断。
// 依赖：HeroKillSingleHeroLoadout.h 与 UE Core。
// 生命周期边界：纯只读无状态计算，不修改任何输入对象或全局状态。

#include "Seals/HeroKillSingleHeroLoadout.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

namespace HeroKillSingleHeroLoadoutInternal
{
	void AddIssue(
		FHeroKillSingleHeroLoadoutResult& Result,
		const FHeroKillSealSlot& Slot,
		const TOptional<FHeroKillSealSlot>& ConflictingSlot,
		const TCHAR* IssueCode,
		const FString& Reason)
	{
		FHeroKillSingleHeroSlotIssue& Issue = Result.SlotIssues.AddDefaulted_GetRef();
		Issue.Slot = Slot;
		Issue.ConflictingSlot = ConflictingSlot;
		Issue.IssueCode = IssueCode;
		Issue.Reason = Reason;
	}

	FString GetSupportKindKey(const FHeroKillSupportSealDefinition& Seal)
	{
		return Seal.SupportGroupId.IsEmpty() ? Seal.SealId : Seal.SupportGroupId;
	}

	/** 仅根据单将自身技能与已装主印授予技能计算辅印绑定诊断（检查主槽编号、禁用技能、Target/Global 实际技能存在性），避免构造虚构双人局。 */
	void EvaluateBindingDiagnostics(
		const FHeroKillSingleHeroLoadoutInput& Input,
		const TArray<FHeroKillSealSlot>& ValidSlots,
		const TMap<int32, TArray<FString>>& MainSlotGrantedSkills,
		FHeroKillSingleHeroLoadoutResult& Result)
	{
		if (Input.Hero == nullptr || Input.SkillsById == nullptr || Input.SupportSealsById == nullptr)
		{
			return;
		}

		TSet<FString> InnateSkills;
		for (const FString& SkillId : Input.Hero->InnateSkillIds)
		{
			const FHeroKillSkillDefinition* Def = Input.SkillsById->Find(SkillId);
			if (Def != nullptr && Def->bEnabled)
			{
				InnateSkills.Add(SkillId);
			}
		}

		auto MatchesSkill = [](const FHeroKillSealModifierDefinition& Modifier, const FHeroKillSkillDefinition& Def) -> bool
		{
			if (!Def.bEnabled) return false;
			return Modifier.TargetSkillTag.IsEmpty()
				? (Modifier.TargetSkillId == Def.SkillId)
				: Def.Tags.Contains(Modifier.TargetSkillTag);
		};

		for (const FHeroKillSealSlot& Slot : ValidSlots)
		{
			if (Slot.Category != EHeroKillSealCategory::Support || Slot.SealId.IsEmpty())
			{
				continue;
			}
			const FHeroKillSupportSealDefinition* Support = Input.SupportSealsById->Find(Slot.SealId);
			if (Support == nullptr)
			{
				continue;
			}
			for (const FHeroKillSealModifierDefinition& Modifier : Support->Modifiers)
			{
				bool bMatched = false;
				bool bConsumedNumeric = (Modifier.Kind != EHeroKillSealModifierKind::NumericParam);
				auto ConsiderSkill = [&](const FHeroKillSkillDefinition& Def)
				{
					if (!MatchesSkill(Modifier, Def)) return;
					bMatched = true;
					if (!bConsumedNumeric
						&& FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(Input.CardsById, Def, Modifier.Parameter))
					{
						bConsumedNumeric = true;
					}
				};
				// S27-R1-01：Target/Global 不能仅因全局静态定义存在就宣称实际激活。
				// Global 先核验单将自身在位来源；Target 在单将预览中缺少目标座位上下文，仅核验静态定义是否存在以区分缺失与上下文依赖诊断。
				const bool bTargetScope = (Modifier.Scope == EHeroKillSealBindingScope::Target);
				const bool bGlobalScope = (Modifier.Scope == EHeroKillSealBindingScope::Global);
				if (!bTargetScope)
				{
					const bool bOnlyMain = (Modifier.Scope == EHeroKillSealBindingScope::OwnerMainSeal);
					if (!bOnlyMain)
					{
						for (const FString& SkillId : InnateSkills)
						{
							if (const FHeroKillSkillDefinition* Def = Input.SkillsById->Find(SkillId))
							{
								ConsiderSkill(*Def);
							}
						}
					}
					for (const TPair<int32, TArray<FString>>& MainPair : MainSlotGrantedSkills)
					{
						if (Modifier.TargetMainSlotIndex != INDEX_NONE && Modifier.TargetMainSlotIndex != MainPair.Key)
						{
							continue;
						}
						for (const FString& SkillId : MainPair.Value)
						{
							if (const FHeroKillSkillDefinition* Def = Input.SkillsById->Find(SkillId))
							{
								ConsiderSkill(*Def);
							}
						}
					}
				}

				if (bMatched && bConsumedNumeric)
				{
					++Result.ActiveSupportModifierCount;
				}
				else if (Input.bIncludeBindingDiagnostics)
				{
					FString Reason;
					if (bMatched)
					{
						Reason = TEXT("Inactive: UnsupportedNumericParam");
					}
					else if (bTargetScope || bGlobalScope)
					{
						// 跨作用域缺少实际目标座位或其他席位来源时，明确区分静态定义缺失与上下文依赖。
						bool bStaticDefExists = false;
						for (const TPair<FString, FHeroKillSkillDefinition>& Pair : *Input.SkillsById)
						{
							if (MatchesSkill(Modifier, Pair.Value))
							{
								bStaticDefExists = true;
								break;
							}
						}
						if (!bStaticDefExists)
						{
							Reason = TEXT("Inactive: TargetSkillMissing");
						}
						else
						{
							Reason = bTargetScope
								? TEXT("Inactive: TargetContextRequired")
								: TEXT("Inactive: GlobalSourceContextRequired");
						}
					}
					else
					{
						Reason = TEXT("Inactive: TargetSkillMissing");
					}

					FHeroKillSealBindingDiagnostic& Diagnostic = Result.BindingDiagnostics.AddDefaulted_GetRef();
					Diagnostic.OwnerSeat = 0;
					Diagnostic.Slot = Slot;
					Diagnostic.ModifierId = Modifier.ModifierId;
					Diagnostic.Target = !bMatched
						? (Modifier.TargetSkillTag.IsEmpty() ? Modifier.TargetSkillId : Modifier.TargetSkillTag)
						: Modifier.Parameter;
					Diagnostic.Reason = MoveTemp(Reason);
				}
			}
		}
	}
}

FHeroKillSingleHeroLoadoutResult FHeroKillSingleHeroLoadoutValidator::Validate(const FHeroKillSingleHeroLoadoutInput& Input)
{
	using namespace HeroKillSingleHeroLoadoutInternal;

	FHeroKillSingleHeroLoadoutResult Result;
	const bool bOfficial = (Input.Mode == EHeroKillLoadoutMode::Official);
	const FHeroKillHeroDefinition* Hero = Input.Hero;
	const FString DiagHeroId = Hero != nullptr ? Hero->HeroId : Input.HeroIdForDiagnostic;

	if (Hero == nullptr)
	{
		Result.bHeroValid = false;
		Result.HeroIssueCode = TEXT("MissingHero");
		Result.HeroIssueReason = FString::Printf(TEXT("当前静态数据中找不到英雄 %s"), *DiagHeroId);
	}
	else if (!Hero->bEnabled)
	{
		Result.bHeroValid = false;
		Result.HeroIssueCode = TEXT("HeroDisabled");
		Result.HeroIssueReason = FString::Printf(TEXT("英雄 %s 已被禁用"), *DiagHeroId);
	}
	else if (bOfficial)
	{
		if (!FHeroKillHeroDefinition::GetOfficialSealSlotsForStar(Input.HeroStar, Result.AllowedMainSlots, Result.AllowedSupportSlots))
		{
			Result.bHeroValid = false;
			Result.HeroIssueCode = TEXT("InvalidHeroStar");
			Result.HeroIssueReason = FString::Printf(TEXT("正式英雄 %s 星级 %d 越界（合法范围 1..5）"), *DiagHeroId, Input.HeroStar);
		}
		else if (Input.HeroLevel < 1 || Input.HeroLevel > 50)
		{
			Result.bHeroValid = false;
			Result.HeroIssueCode = TEXT("InvalidHeroLevel");
			Result.HeroIssueReason = FString::Printf(TEXT("正式英雄 %s 等级 %d 越界（合法范围 1..50）"), *DiagHeroId, Input.HeroLevel);
		}
		else
		{
			Result.bHeroValid = true;
		}
	}
	else
	{
		Result.AllowedMainSlots = Hero->MainSealSlotCount;
		Result.AllowedSupportSlots = Hero->SupportSealSlotCount;
		Result.bHeroValid = true;
	}

	struct FValidatedEntry
	{
		FHeroKillSealSlot Slot;
		FString ExclusiveGroup;
		FString SupportKindKey;
		const FHeroKillMainSealDefinition* Main = nullptr;
		const FHeroKillSupportSealDefinition* Support = nullptr;
	};

	TArray<FValidatedEntry> ValidEntries;
	TSet<int32> SeenMainSlots;
	TSet<int32> SeenSupportSlots;
	TMap<int32, TArray<FString>> MainSlotGrantedSkills;

	for (const FHeroKillSealSlot& Slot : Input.Slots)
	{
		if (Slot.Category != EHeroKillSealCategory::Main && Slot.Category != EHeroKillSealCategory::Support)
		{
			AddIssue(Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("UnknownCategory"), TEXT("未知印槽类别"));
			continue;
		}
		const bool bMain = (Slot.Category == EHeroKillSealCategory::Main);
		TSet<int32>& Seen = bMain ? SeenMainSlots : SeenSupportSlots;
		if (Seen.Contains(Slot.SlotIndex))
		{
			AddIssue(
				Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("DuplicateSlot"),
				FString::Printf(TEXT("%s槽 %d 重复出现"), bMain ? TEXT("主") : TEXT("辅"), Slot.SlotIndex));
			continue;
		}
		Seen.Add(Slot.SlotIndex);

		if (Hero != nullptr && Result.bHeroValid)
		{
			const int32 Capacity = bMain ? Result.AllowedMainSlots : Result.AllowedSupportSlots;
			if (Slot.SlotIndex < 0 || Slot.SlotIndex >= Capacity)
			{
				AddIssue(
					Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("SlotOutOfRange"),
					FString::Printf(TEXT("%s槽位 %d 超出当前允许容量 %d"), bMain ? TEXT("主") : TEXT("辅"), Slot.SlotIndex, Capacity));
				continue;
			}
		}
		else if (Slot.SlotIndex < 0)
		{
			AddIssue(Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("SlotOutOfRange"), TEXT("槽位编号不能为负数"));
			continue;
		}

		if (Slot.SealId.IsEmpty())
		{
			continue;
		}

		const FHeroKillMainSealDefinition* Main = (bMain && Input.MainSealsById != nullptr) ? Input.MainSealsById->Find(Slot.SealId) : nullptr;
		const FHeroKillSupportSealDefinition* Support = (!bMain && Input.SupportSealsById != nullptr) ? Input.SupportSealsById->Find(Slot.SealId) : nullptr;
		if (Main == nullptr && Support == nullptr)
		{
			const bool bExistsInOther = bMain
				? (Input.SupportSealsById != nullptr && Input.SupportSealsById->Contains(Slot.SealId))
				: (Input.MainSealsById != nullptr && Input.MainSealsById->Contains(Slot.SealId));
			AddIssue(
				Result, Slot, TOptional<FHeroKillSealSlot>(),
				bExistsInOther ? TEXT("SealCategoryMismatch") : TEXT("MissingSeal"),
				bExistsInOther
					? FString::Printf(TEXT("印 %s 类别与%s槽不匹配"), *Slot.SealId, bMain ? TEXT("主") : TEXT("辅"))
					: FString::Printf(TEXT("当前静态数据中找不到印 %s"), *Slot.SealId));
			continue;
		}

		const bool bEnabled = bMain ? Main->bEnabled : Support->bEnabled;
		if (!bEnabled)
		{
			AddIssue(Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("SealDisabled"), FString::Printf(TEXT("印 %s 已被禁用"), *Slot.SealId));
			continue;
		}
		if (Hero != nullptr)
		{
			const TArray<FString>& Applicable = bMain ? Main->ApplicableHeroIds : Support->ApplicableHeroIds;
			const TArray<FString>& Excluded = bMain ? Main->ExcludedHeroIds : Support->ExcludedHeroIds;
			if ((!Applicable.IsEmpty() && !Applicable.Contains(Hero->HeroId)) || Excluded.Contains(Hero->HeroId))
			{
				AddIssue(
					Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("HeroNotApplicable"),
					FString::Printf(TEXT("印 %s 不适用于英雄 %s"), *Slot.SealId, *Hero->HeroId));
				continue;
			}
		}

		if (bOfficial)
		{
			if (bMain)
			{
				if (Main->bInnateExclusive)
				{
					AddIssue(
						Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("InnateExclusiveForbidden"),
						FString::Printf(TEXT("主印 %s 为原生专属技能，正式模式禁止装备"), *Slot.SealId));
					continue;
				}
				if (Main->Star < 1 || Main->Star > 5)
				{
					AddIssue(
						Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("InvalidSealStar"),
						FString::Printf(TEXT("正式主印 %s 星级 %d 越界（合法范围 1..5）"), *Slot.SealId, Main->Star));
					continue;
				}
				if (Slot.Level != 1)
				{
					AddIssue(
						Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("InvalidLevel"),
						FString::Printf(TEXT("正式主印 %s 为固定星级无等级，等级必须为 1"), *Slot.SealId));
					continue;
				}
				if (Hero != nullptr)
				{
					FString DupSkill;
					for (const FString& SkillId : Main->GrantedSkillIds)
					{
						if (Hero->InnateSkillIds.Contains(SkillId))
						{
							DupSkill = SkillId;
							break;
						}
					}
					if (!DupSkill.IsEmpty())
					{
						AddIssue(
							Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("DuplicateInnateSkill"),
							FString::Printf(TEXT("主印 %s 授予的技能 %s 与英雄 %s 自带技能重复"), *Slot.SealId, *DupSkill, *Hero->HeroId));
						continue;
					}
				}
			}
			else
			{
				if (Support->Star < 1 || Support->Star > 5)
				{
					AddIssue(
						Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("InvalidSealStar"),
						FString::Printf(TEXT("正式辅印 %s 星级 %d 越界（合法范围 1..5）"), *Slot.SealId, Support->Star));
					continue;
				}
				if (Slot.Level < 1 || Slot.Level > 50)
				{
					AddIssue(
						Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("InvalidLevel"),
						FString::Printf(TEXT("正式辅印 %s 等级 %d 越界（合法范围 1..50）"), *Slot.SealId, Slot.Level));
					continue;
				}
				if (Result.bHeroValid && Slot.Level > Input.HeroLevel)
				{
					AddIssue(
						Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("SupportLevelExceedsHero"),
						FString::Printf(TEXT("辅印 %s 等级 %d 不得高于英雄等级 %d"), *Slot.SealId, Slot.Level, Input.HeroLevel));
					continue;
				}
			}
		}
		else
		{
			const FHeroKillSealLevelDefinition* LevelDef = nullptr;
			FString LevelReason;
			const bool bLevelOk = bMain
				? Main->TryGetLevelDefinition(Slot.Level, LevelDef, LevelReason)
				: Support->TryGetLevelDefinition(Slot.Level, LevelDef, LevelReason);
			if (!bLevelOk)
			{
				AddIssue(Result, Slot, TOptional<FHeroKillSealSlot>(), TEXT("InvalidLevel"), LevelReason);
				continue;
			}
		}

		FValidatedEntry Entry;
		Entry.Slot = Slot;
		Entry.ExclusiveGroup = bMain ? Main->ExclusiveGroup : Support->ExclusiveGroup;
		Entry.SupportKindKey = bMain ? FString() : GetSupportKindKey(*Support);
		Entry.Main = Main;
		Entry.Support = Support;

		bool bConflict = false;
		for (const FValidatedEntry& Other : ValidEntries)
		{
			if (!Entry.ExclusiveGroup.IsEmpty() && Entry.ExclusiveGroup == Other.ExclusiveGroup)
			{
				AddIssue(
					Result, Slot, Other.Slot, TEXT("ExclusiveGroupConflict"),
					FString::Printf(TEXT("互斥组 %s 与槽位 %d 的 %s 冲突"), *Entry.ExclusiveGroup, Other.Slot.SlotIndex, *Other.Slot.SealId));
				bConflict = true;
				break;
			}
			if (bOfficial)
			{
				if (Main != nullptr && Other.Main != nullptr)
				{
					if (Other.Slot.SealId == Slot.SealId)
					{
						AddIssue(
							Result, Slot, Other.Slot, TEXT("DuplicateMainSeal"),
							FString::Printf(TEXT("正式模式禁止重复装配主印 %s（与主槽 %d 冲突）"), *Slot.SealId, Other.Slot.SlotIndex));
						bConflict = true;
						break;
					}
					for (const FString& SkillId : Main->GrantedSkillIds)
					{
						if (Other.Main->GrantedSkillIds.Contains(SkillId))
						{
							AddIssue(
								Result, Slot, Other.Slot, TEXT("DuplicateMainSkill"),
								FString::Printf(TEXT("正式模式主印技能 %s 与主槽 %d 的 %s 重复"), *SkillId, Other.Slot.SlotIndex, *Other.Slot.SealId));
							bConflict = true;
							break;
						}
					}
					if (bConflict) break;
				}
				if (Support != nullptr && Other.Support != nullptr && Entry.SupportKindKey == Other.SupportKindKey)
				{
					AddIssue(
						Result, Slot, Other.Slot, TEXT("DuplicateSupportSealKind"),
						FString::Printf(TEXT("正式模式禁止跨星级叠装同种辅印 %s（与辅槽 %d 的 %s 冲突）"), *Entry.SupportKindKey, Other.Slot.SlotIndex, *Other.Slot.SealId));
					bConflict = true;
					break;
				}
			}
			else
			{
				if (Support != nullptr && Other.Support != nullptr && Other.Slot.SealId == Slot.SealId
					&& Support->DuplicatePolicy == EHeroKillSameNameConflictPolicy::Reject)
				{
					AddIssue(
						Result, Slot, Other.Slot, TEXT("DuplicatePolicyConflict"),
						FString::Printf(TEXT("同名策略拒绝同时装配槽位 %d 的 %s"), Other.Slot.SlotIndex, *Other.Slot.SealId));
					bConflict = true;
					break;
				}
				if (Main != nullptr && Other.Main != nullptr)
				{
					for (const FString& SkillId : Main->GrantedSkillIds)
					{
						if (Other.Main->GrantedSkillIds.Contains(SkillId)
							&& (Main->DuplicatePolicy == EHeroKillSameNameConflictPolicy::Reject
								|| Main->DuplicatePolicy != Other.Main->DuplicatePolicy))
						{
							AddIssue(
								Result, Slot, Other.Slot, TEXT("DuplicatePolicyConflict"),
								FString::Printf(TEXT("同名技能 %s 与槽位 %d 的 %s 策略冲突"), *SkillId, Other.Slot.SlotIndex, *Other.Slot.SealId));
							bConflict = true;
							break;
						}
					}
					if (bConflict) break;
				}
			}
		}

		if (!bConflict)
		{
			if (Main != nullptr)
			{
				++Result.ActiveMainSealCount;
				MainSlotGrantedSkills.FindOrAdd(Slot.SlotIndex).Append(Main->GrantedSkillIds);
			}
			else if (Support != nullptr)
			{
				++Result.ActiveSupportSealCount;
			}
			ValidEntries.Add(MoveTemp(Entry));
		}
	}

	Result.bValid = Result.bHeroValid && Result.SlotIssues.IsEmpty();
	if (Result.bValid)
	{
		TArray<FHeroKillSealSlot> ValidSlots;
		ValidSlots.Reserve(ValidEntries.Num());
		for (const FValidatedEntry& Entry : ValidEntries)
		{
			ValidSlots.Add(Entry.Slot);
		}
		EvaluateBindingDiagnostics(Input, ValidSlots, MainSlotGrantedSkills, Result);
	}
	return Result;
}
