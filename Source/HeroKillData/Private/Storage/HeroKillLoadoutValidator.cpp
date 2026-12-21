// 版权与工程归属：HeroKill
// 职责：实现持久化配装与单将双模式配装校验器，直接复用 HeroKillCore 的 FHeroKillSingleHeroLoadoutValidator。
// 依赖：HeroKillLoadoutValidator.h 与 HeroKillSingleHeroLoadout.h（不再构造虚构双人局）。
// 生命周期边界：纯只读无状态转换，不产生任何持久化副作用。

#include "Storage/HeroKillLoadoutValidator.h"

FHeroKillLoadoutValidationReport FHeroKillLoadoutValidator::ValidateSingleHero(
	EHeroKillLoadoutMode Mode,
	const FString& HeroId,
	int32 HeroStar,
	int32 HeroLevel,
	const TArray<FHeroKillSealSlot>& Slots,
	const FHeroKillGameDataSnapshot& Snapshot,
	bool bIncludeBindingDiagnostics)
{
	FHeroKillSingleHeroLoadoutInput Input;
	Input.Mode = Mode;
	Input.Hero = Snapshot.HeroesById.Find(HeroId);
	Input.HeroIdForDiagnostic = HeroId;
	Input.HeroStar = HeroStar;
	Input.HeroLevel = HeroLevel;
	Input.Slots = Slots;
	Input.CardsById = &Snapshot.CardsById;
	Input.SkillsById = &Snapshot.SkillsById;
	Input.MainSealsById = &Snapshot.MainSealsById;
	Input.SupportSealsById = &Snapshot.SupportSealsById;
	Input.bIncludeBindingDiagnostics = bIncludeBindingDiagnostics;

	const FHeroKillSingleHeroLoadoutResult CoreResult = FHeroKillSingleHeroLoadoutValidator::Validate(Input);

	FHeroKillLoadoutValidationReport Report;
	Report.bValid = CoreResult.bValid;
	Report.bHeroValid = CoreResult.bHeroValid;
	Report.HeroIssueCode = CoreResult.HeroIssueCode;
	Report.HeroIssueReason = CoreResult.HeroIssueReason;
	Report.BindingDiagnostics = CoreResult.BindingDiagnostics;
	Report.SlotIssues.Reserve(CoreResult.SlotIssues.Num());
	for (const FHeroKillSingleHeroSlotIssue& CoreIssue : CoreResult.SlotIssues)
	{
		FHeroKillLoadoutSlotIssue& Issue = Report.SlotIssues.AddDefaulted_GetRef();
		Issue.Slot = CoreIssue.Slot;
		Issue.ConflictingSlot = CoreIssue.ConflictingSlot;
		Issue.IssueCode = CoreIssue.IssueCode;
		Issue.Reason = CoreIssue.Reason;
	}
	return Report;
}

FHeroKillLoadoutValidationReport FHeroKillLoadoutValidator::ValidateAgainstSnapshot(
	const FHeroKillSavedLoadout& Loadout,
	const FHeroKillGameDataSnapshot& Snapshot,
	bool bIncludeBindingDiagnostics)
{
	return ValidateSingleHero(
		EHeroKillLoadoutMode::Demo,
		Loadout.HeroId,
		1,
		1,
		Loadout.Slots,
		Snapshot,
		bIncludeBindingDiagnostics);
}
