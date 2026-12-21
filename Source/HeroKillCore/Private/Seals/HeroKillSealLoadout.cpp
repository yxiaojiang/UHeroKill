// 版权与工程归属：HeroKill
// 职责：校验并原子更新对局印槽，按装配身份登记和撤销主印授予。
// 依赖：对局内的英雄、印定义及技能注册表。
// 生命周期边界：只修改当前对局，失败时保留原槽位、技能实例及计次。

#include "Seals/HeroKillSealLoadout.h"

#include "Battle/HeroKillBattle.h"

namespace
{
	template <typename SealType>
	bool ValidateSeal(const SealType& Seal, const FHeroKillHeroDefinition& Hero, int32 Level, FString& OutReason)
	{
		if (!Seal.bEnabled)
		{
			OutReason = TEXT("印已禁用");
			return false;
		}
		if ((!Seal.ApplicableHeroIds.IsEmpty() && !Seal.ApplicableHeroIds.Contains(Hero.HeroId))
			|| Seal.ExcludedHeroIds.Contains(Hero.HeroId))
		{
			OutReason = FString::Printf(TEXT("印不适用于英雄 %s"), *Hero.HeroId);
			return false;
		}
		const FHeroKillSealLevelDefinition* LevelDefinition = nullptr;
		return Seal.TryGetLevelDefinition(Level, LevelDefinition, OutReason);
	}
}

bool FHeroKillBattle::TrySetSealSlot(int32 Seat, const FHeroKillSealSlot& Slot, FHeroKillSealSlotError& Error)
{
	Error = {};
	Error.Slot = Slot;
	const auto Fail = [&](const FString& Reason)
	{
		Error.Reason = FString::Printf(TEXT("座位 %d %s槽 %d（%s）：%s"), Seat,
			Slot.Category == EHeroKillSealCategory::Main ? TEXT("主") : TEXT("辅"),
			Slot.SlotIndex, *Slot.SealId, *Reason);
		return false;
	};
	const FHeroKillPlayerState* Player = FindPlayer(Seat);
	if (Player == nullptr)
	{
		return Fail(TEXT("座位不存在"));
	}
	const bool bMain = Slot.Category == EHeroKillSealCategory::Main;
	if (!bMain && Slot.Category != EHeroKillSealCategory::Support)
	{
		return Fail(TEXT("未知印槽类别"));
	}
	const int32 Capacity = (LoadoutMode == EHeroKillLoadoutMode::Official)
		? [this, Seat, bMain]() -> int32 {
			int32 M = 0, S = 0;
			FHeroKillHeroDefinition::GetOfficialSealSlotsForStar(SeatHeroStars[Seat], M, S);
			return bMain ? M : S;
		}()
		: (bMain ? Player->Hero.MainSealSlotCount : Player->Hero.SupportSealSlotCount);
	if (Slot.SlotIndex < 0 || Slot.SlotIndex >= Capacity)
	{
		return Fail(FString::Printf(TEXT("槽位超出容量 %d"), Capacity));
	}

	TArray<FEquippedSeal>& Loadout = EquippedSeals[Seat];
	const int32 Existing = Loadout.IndexOfByPredicate([&Slot](const FEquippedSeal& Entry)
	{
		return Entry.Slot.Category == Slot.Category && Entry.Slot.SlotIndex == Slot.SlotIndex;
	});
	const FHeroKillMainSealDefinition* Main = nullptr;
	const FHeroKillSupportSealDefinition* Support = nullptr;
	FString Reason;
	if (!Slot.SealId.IsEmpty())
	{
		Main = bMain ? MainSealsById.Find(Slot.SealId) : nullptr;
		Support = bMain ? nullptr : SupportSealsById.Find(Slot.SealId);
		if (Main == nullptr && Support == nullptr)
		{
			return Fail(MainSealsById.Contains(Slot.SealId) || SupportSealsById.Contains(Slot.SealId)
				? TEXT("印类别与槽位不匹配") : TEXT("找不到指定印"));
		}
		if (LoadoutMode == EHeroKillLoadoutMode::Official)
		{
			// 正式模式复用统一单将校验器，避免与预览/Data/AI 结论分叉。
			TArray<FHeroKillSealSlot> CandidateSlots;
			for (int32 Idx = 0; Idx < Loadout.Num(); ++Idx)
			{
				if (Idx != Existing) CandidateSlots.Add(Loadout[Idx].Slot);
			}
			CandidateSlots.Add(Slot);
			FHeroKillSingleHeroLoadoutInput Input;
			Input.Mode = EHeroKillLoadoutMode::Official;
			Input.Hero = &Player->Hero;
			Input.HeroStar = SeatHeroStars[Seat];
			Input.HeroLevel = SeatHeroLevels[Seat];
			Input.Slots = MoveTemp(CandidateSlots);
			Input.CardsById = &CardsById;
			Input.SkillsById = &SkillsById;
			Input.MainSealsById = &MainSealsById;
			Input.SupportSealsById = &SupportSealsById;
			Input.bIncludeBindingDiagnostics = false;
			const FHeroKillSingleHeroLoadoutResult Validation = FHeroKillSingleHeroLoadoutValidator::Validate(Input);
			if (!Validation.bValid)
			{
				if (Validation.SlotIssues.Num() > 0 && Validation.SlotIssues[0].ConflictingSlot.IsSet())
				{
					Error.ConflictingSlot = Validation.SlotIssues[0].ConflictingSlot;
				}
				return Fail(Validation.SlotIssues.Num() > 0 ? Validation.SlotIssues[0].Reason : Validation.HeroIssueReason);
			}
		}
		else if (!(bMain ? ValidateSeal(*Main, Player->Hero, Slot.Level, Reason)
			: ValidateSeal(*Support, Player->Hero, Slot.Level, Reason)))
		{
			return Fail(Reason);
		}

		const FString& Group = bMain ? Main->ExclusiveGroup : Support->ExclusiveGroup;
		for (int32 Index = 0; Index < Loadout.Num(); ++Index)
		{
			if (Index == Existing) continue;
			const FHeroKillSealSlot& Other = Loadout[Index].Slot;
			const FHeroKillMainSealDefinition* OtherMain = Other.Category == EHeroKillSealCategory::Main
				? MainSealsById.Find(Other.SealId) : nullptr;
			const FString& OtherGroup = OtherMain != nullptr ? OtherMain->ExclusiveGroup
				: SupportSealsById.FindChecked(Other.SealId).ExclusiveGroup;
			if (!Group.IsEmpty() && OtherGroup == Group)
			{
				Error.ConflictingSlot = Other;
				return Fail(FString::Printf(TEXT("互斥组 %s 与槽位 %d 的 %s 冲突"), *Group, Other.SlotIndex, *Other.SealId));
			}
			if (Support != nullptr && Other.Category == Slot.Category && Other.SealId == Slot.SealId
				&& Support->DuplicatePolicy == EHeroKillSameNameConflictPolicy::Reject)
			{
				Error.ConflictingSlot = Other;
				return Fail(FString::Printf(TEXT("同名策略拒绝同时装配槽位 %d 的 %s"), Other.SlotIndex, *Other.SealId));
			}
			if (Main != nullptr && OtherMain != nullptr)
			{
				for (const FString& SkillId : Main->GrantedSkillIds)
				{
					if (OtherMain->GrantedSkillIds.Contains(SkillId)
						&& (Main->DuplicatePolicy == EHeroKillSameNameConflictPolicy::Reject
							|| Main->DuplicatePolicy != OtherMain->DuplicatePolicy))
					{
						Error.ConflictingSlot = Other;
						return Fail(FString::Printf(TEXT("同名技能 %s 与槽位 %d 的 %s 策略冲突"),
							*SkillId, Other.SlotIndex, *Other.SealId));
					}
				}
			}
		}
	}

	// 换级沿用当前装配身份与贡献者，旧技能实例的使用次数和待确认请求继续有效。
	if (Loadout.IsValidIndex(Existing) && Loadout[Existing].Slot.SealId == Slot.SealId)
	{
		Loadout[Existing].Slot.Level = Slot.Level;
		return true;
	}
	if (!Loadout.IsValidIndex(Existing) && Slot.SealId.IsEmpty())
	{
		return true;
	}

	FHeroKillSkillRegistry Candidate = SkillRegistry;
	if (Loadout.IsValidIndex(Existing))
	{
		for (const TPair<uint64, uint64>& Grant : Loadout[Existing].Grants)
		{
			const FHeroKillSkillInstance* Instance = Candidate.Find(Grant.Key);
			if (Instance != nullptr && Instance->Contributors.ContainsByPredicate([&Grant](const FHeroKillSkillContributor& Contributor)
			{
				return Contributor.ContributorId == Grant.Value && Contributor.bPresent;
			}) && !Candidate.TryRemoveContributor(Grant.Key, Grant.Value, Reason))
			{
				return Fail(Reason);
			}
		}
	}

	FEquippedSeal Equipped;
	Equipped.Slot = Slot;
	Equipped.AnchorId = NextSealAnchorId;
	if (Main != nullptr)
	{
		for (const FString& SkillId : Main->GrantedSkillIds)
		{
			const FHeroKillSkillDefinition* Def = FindSkillDefinition(SkillId);
			if (Def == nullptr || Def->SourceCategory != EHeroKillSkillDefSource::MainSeal || !Def->bEnabled)
			{
				return Fail(FString::Printf(TEXT("主印授予技能 %s 缺失、禁用或来源非法"), *SkillId));
			}
			FHeroKillSkillDefinition Policy = *Def;
			Policy.SameNamePolicy = Main->DuplicatePolicy;
			FHeroKillSkillInstance Instance;
			uint64 ContributorId = 0;
			if (!Candidate.TryRegisterWithPolicy(Seat, EHeroKillSkillInstanceSource::MainSeal, Policy,
				0, FString(), 0, Instance, ContributorId, Reason, Equipped.AnchorId))
			{
				return Fail(Reason);
			}
			Equipped.Grants.Add(Instance.StableInstanceId, ContributorId);
		}
	}

	SkillRegistry = MoveTemp(Candidate);
	if (Loadout.IsValidIndex(Existing)) Loadout.RemoveAt(Existing);
	if (!Slot.SealId.IsEmpty())
	{
		++NextSealAnchorId;
		Loadout.Add(MoveTemp(Equipped));
		Loadout.Sort([](const FEquippedSeal& A, const FEquippedSeal& B)
		{
			return A.Slot.Category == B.Slot.Category ? A.Slot.SlotIndex < B.Slot.SlotIndex
				: A.Slot.Category < B.Slot.Category;
		});
	}
	return true;
}

TArray<FHeroKillSealSlot> FHeroKillBattle::GetSealLoadout(int32 Seat) const
{
	TArray<FHeroKillSealSlot> Slots;
	if (FindPlayer(Seat) != nullptr)
	{
		for (const FEquippedSeal& Entry : EquippedSeals[Seat]) Slots.Add(Entry.Slot);
	}
	return Slots;
}

bool FHeroKillBattle::IsMainSealGrantPresent(int32 Seat, uint64 AnchorId, const FString& SkillId) const
{
	if (AnchorId == 0 || FindPlayer(Seat) == nullptr) return false;
	const FEquippedSeal* Active = EquippedSeals[Seat].FindByPredicate([AnchorId](const FEquippedSeal& Entry)
	{
		return Entry.Slot.Category == EHeroKillSealCategory::Main && Entry.AnchorId == AnchorId;
	});
	return Active != nullptr && MainSealsById.FindChecked(Active->Slot.SealId).GrantedSkillIds.Contains(SkillId);
}

int32 FHeroKillBattle::ApplyMainSealSkillLevel(const FHeroKillSkillInstance& Instance, FHeroKillSkillDefinition& InOutDefinition) const
{
	if (FindPlayer(Instance.OwnerSeat) == nullptr) return 0;
	const FHeroKillSealLevelDefinition* Chosen = nullptr;
	int32 ChosenSkillLevel = 0;
	FString ChosenSealId;
	FString Reason;
	for (const FEquippedSeal& Entry : EquippedSeals[Instance.OwnerSeat])
	{
		const uint64* ContributorId = Entry.Grants.Find(Instance.StableInstanceId);
		if (ContributorId == nullptr || !Instance.Contributors.ContainsByPredicate([&](const FHeroKillSkillContributor& Contributor)
		{
			return Contributor.bPresent && Contributor.ContributorId == *ContributorId
				&& Contributor.BoundMainSealId == Entry.AnchorId;
		})) continue;

		const FHeroKillSealLevelDefinition* Level = nullptr;
		if (!MainSealsById.FindChecked(Entry.Slot.SealId).TryGetLevelDefinition(Entry.Slot.Level, Level, Reason)) continue;
		const int32* SkillLevelOverride = Level->SkillLevels.Find(Instance.DefId);
		const int32 SkillLevel = SkillLevelOverride != nullptr ? *SkillLevelOverride : 1;
		// 多个主印合并时，共享一个等级快照：先看授予技能等级，再看印等级，最后按印 ID 稳定决胜。
		if (Chosen == nullptr || SkillLevel > ChosenSkillLevel
			|| (SkillLevel == ChosenSkillLevel && (Level->Level > Chosen->Level
				|| (Level->Level == Chosen->Level && Entry.Slot.SealId < ChosenSealId))))
		{
			Chosen = Level;
			ChosenSkillLevel = SkillLevel;
			ChosenSealId = Entry.Slot.SealId;
		}
	}
	if (Chosen == nullptr) return 0;

	if (const FHeroKillEffectParamValue* BaseProbability = Chosen->Parameters.Find(TEXT("BaseProbBp")))
	{
		int32 Bp = 0;
		if (BaseProbability->TryGetInt(Bp)) InOutDefinition.BaseProbBp = FMath::Clamp(Bp, 0, 10000);
	}
	for (FHeroKillEffectSpec& Effect : InOutDefinition.Effects)
	{
		for (auto& Param : Effect.Params)
		{
			const FHeroKillEffectParamValue* Value = Chosen->Parameters.Find(Param.Key);
			if (Value != nullptr && Param.Value.GetType() == EHeroKillEffectParamType::Int
				&& Value->GetType() == EHeroKillEffectParamType::Int)
			{
				Param.Value = *Value;
			}
		}
	}
	return ChosenSkillLevel;
}
