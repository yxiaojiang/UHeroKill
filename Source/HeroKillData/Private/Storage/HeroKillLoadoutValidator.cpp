// 版权与工程归属：HeroKill
// 职责：实现持久化配装对照静态数据快照的逐槽重校验，定位失效英雄、印、等级、互斥及同名冲突。
// 依赖：HeroKillLoadoutValidator.h 与 HeroKillCore 对局绑定诊断入口。
// 生命周期边界：纯只读校验过程，仅使用局部对局预览对象生成绑定诊断，不产生任何持久化副作用。

#include "Storage/HeroKillLoadoutValidator.h"

#include "Battle/HeroKillBattle.h"

namespace HeroKillLoadoutValidatorInternal
{
	void AddSlotIssue(
		FHeroKillLoadoutValidationReport& Report,
		const FHeroKillSealSlot& Slot,
		const TOptional<FHeroKillSealSlot>& ConflictingSlot,
		const TCHAR* IssueCode,
		const FString& Reason)
	{
		FHeroKillLoadoutSlotIssue& Issue = Report.SlotIssues.AddDefaulted_GetRef();
		Issue.Slot = Slot;
		Issue.ConflictingSlot = ConflictingSlot;
		Issue.IssueCode = IssueCode;
		Issue.Reason = Reason;
	}

	template <typename SealType>
	bool CheckSealBasicRules(
		const SealType& Seal,
		const FHeroKillHeroDefinition* Hero,
		const FHeroKillSealSlot& Slot,
		FHeroKillLoadoutValidationReport& Report)
	{
		if (!Seal.bEnabled)
		{
			AddSlotIssue(
				Report,
				Slot,
				TOptional<FHeroKillSealSlot>(),
				TEXT("SealDisabled"),
				FString::Printf(TEXT("印 %s 已被禁用"), *Slot.SealId));
			return false;
		}
		if (Hero != nullptr)
		{
			if ((!Seal.ApplicableHeroIds.IsEmpty() && !Seal.ApplicableHeroIds.Contains(Hero->HeroId))
				|| Seal.ExcludedHeroIds.Contains(Hero->HeroId))
			{
				AddSlotIssue(
					Report,
					Slot,
					TOptional<FHeroKillSealSlot>(),
					TEXT("HeroNotApplicable"),
					FString::Printf(TEXT("印 %s 不适用于英雄 %s"), *Slot.SealId, *Hero->HeroId));
				return false;
			}
		}
		const FHeroKillSealLevelDefinition* LevelDef = nullptr;
		FString LevelReason;
		if (!Seal.TryGetLevelDefinition(Slot.Level, LevelDef, LevelReason))
		{
			AddSlotIssue(Report, Slot, TOptional<FHeroKillSealSlot>(), TEXT("InvalidLevel"), LevelReason);
			return false;
		}
		return true;
	}

	/** 构造最小合法对局快照以复用 HeroKillCore 的孤儿辅印与不支持参数诊断逻辑。 */
	void PopulateBindingDiagnostics(
		const FHeroKillSavedLoadout& Loadout,
		const FHeroKillHeroDefinition& Hero,
		const FHeroKillGameDataSnapshot& Snapshot,
		FHeroKillLoadoutValidationReport& Report)
	{
		FHeroKillBattleStartRequest PreviewRequest;
		PreviewRequest.BattleId = 1ULL;
		PreviewRequest.BattleSeed = 1ULL;
		PreviewRequest.RuleSetId = Snapshot.RuleSetId.IsEmpty() ? TEXT("PREVIEW_RULES") : Snapshot.RuleSetId;
		PreviewRequest.ContentVersion = Snapshot.ContentVersion.IsEmpty() ? TEXT("preview") : Snapshot.ContentVersion;
		PreviewRequest.OpeningCardsPerSeat = 1;
		PreviewRequest.DrawPerTurn = 1;
		PreviewRequest.CardsById = Snapshot.CardsById;
		PreviewRequest.SkillsById = Snapshot.SkillsById;
		PreviewRequest.MainSealsById = Snapshot.MainSealsById;
		PreviewRequest.SupportSealsById = Snapshot.SupportSealsById;
		PreviewRequest.Seat0Hero = Hero;
		PreviewRequest.Seat1Hero = Hero;
		PreviewRequest.Seat0Seals = Loadout.Slots;

		// 构造最小合法虚拟牌表即可完成对局开局绑定，避免受特定牌表张数限制。
		FHeroKillCardDefinition DummyCard;
		DummyCard.CardId = TEXT("__PREVIEW_DUMMY_CARD__");
		DummyCard.Name = TEXT("预览占位牌");
		DummyCard.Category = EHeroKillCardCategory::Basic;
		DummyCard.bEnabled = true;
		PreviewRequest.CardsById.Add(DummyCard.CardId, DummyCard);

		FHeroKillDeckEntry& DeckEntry = PreviewRequest.Deck.Entries.AddDefaulted_GetRef();
		DeckEntry.CardId = DummyCard.CardId;
		DeckEntry.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(1, DeckEntry.Rank);
		DeckEntry.Count = 4;
		PreviewRequest.Deck.DeckId = TEXT("__PREVIEW_DECK__");
		PreviewRequest.Deck.Name = TEXT("预览占位牌表");
		PreviewRequest.Deck.Version = PreviewRequest.ContentVersion;
		PreviewRequest.Deck.ExpectedTotalCount = 4;
		PreviewRequest.Deck.bShuffle = false;

		FHeroKillBattle PreviewBattle;
		FString StartError;
		if (PreviewBattle.TryStart(PreviewRequest, StartError))
		{
			Report.BindingDiagnostics = PreviewBattle.GetSealBindingDiagnostics(0);
		}
	}
}

FHeroKillLoadoutValidationReport FHeroKillLoadoutValidator::ValidateAgainstSnapshot(
	const FHeroKillSavedLoadout& Loadout,
	const FHeroKillGameDataSnapshot& Snapshot,
	bool bIncludeBindingDiagnostics)
{
	using namespace HeroKillLoadoutValidatorInternal;

	FHeroKillLoadoutValidationReport Report;
	const FHeroKillHeroDefinition* Hero = Snapshot.HeroesById.Find(Loadout.HeroId);
	if (Hero == nullptr)
	{
		Report.bHeroValid = false;
		Report.HeroIssueCode = TEXT("MissingHero");
		Report.HeroIssueReason = FString::Printf(TEXT("当前静态数据中找不到英雄 %s"), *Loadout.HeroId);
	}
	else if (!Hero->bEnabled)
	{
		Report.bHeroValid = false;
		Report.HeroIssueCode = TEXT("HeroDisabled");
		Report.HeroIssueReason = FString::Printf(TEXT("英雄 %s 已被禁用"), *Loadout.HeroId);
	}
	else
	{
		Report.bHeroValid = true;
	}

	struct FValidatedSlotEntry
	{
		FHeroKillSealSlot Slot;
		FString ExclusiveGroup;
		const FHeroKillMainSealDefinition* Main = nullptr;
		const FHeroKillSupportSealDefinition* Support = nullptr;
	};
	TArray<FValidatedSlotEntry> ValidSlots;
	TSet<int32> SeenMainSlots;
	TSet<int32> SeenSupportSlots;

	for (const FHeroKillSealSlot& Slot : Loadout.Slots)
	{
		if (Slot.Category != EHeroKillSealCategory::Main && Slot.Category != EHeroKillSealCategory::Support)
		{
			AddSlotIssue(Report, Slot, TOptional<FHeroKillSealSlot>(), TEXT("UnknownCategory"), TEXT("未知印槽类别"));
			continue;
		}
		const bool bMain = (Slot.Category == EHeroKillSealCategory::Main);
		TSet<int32>& Seen = bMain ? SeenMainSlots : SeenSupportSlots;
		if (Seen.Contains(Slot.SlotIndex))
		{
			AddSlotIssue(
				Report,
				Slot,
				TOptional<FHeroKillSealSlot>(),
				TEXT("DuplicateSlot"),
				FString::Printf(TEXT("%s槽 %d 重复出现"), bMain ? TEXT("主") : TEXT("辅"), Slot.SlotIndex));
			continue;
		}
		Seen.Add(Slot.SlotIndex);

		if (Hero != nullptr)
		{
			const int32 Capacity = bMain ? Hero->MainSealSlotCount : Hero->SupportSealSlotCount;
			if (Slot.SlotIndex < 0 || Slot.SlotIndex >= Capacity)
			{
				AddSlotIssue(
					Report,
					Slot,
					TOptional<FHeroKillSealSlot>(),
					TEXT("SlotOutOfRange"),
					FString::Printf(TEXT("%s槽位 %d 超出英雄容量 %d"), bMain ? TEXT("主") : TEXT("辅"), Slot.SlotIndex, Capacity));
				continue;
			}
		}
		else if (Slot.SlotIndex < 0)
		{
			AddSlotIssue(Report, Slot, TOptional<FHeroKillSealSlot>(), TEXT("SlotOutOfRange"), TEXT("槽位编号不能为负数"));
			continue;
		}

		// 空印 ID 代表主动留空的槽位，不参与冲突判定。
		if (Slot.SealId.IsEmpty())
		{
			continue;
		}

		const FHeroKillMainSealDefinition* Main = bMain ? Snapshot.MainSealsById.Find(Slot.SealId) : nullptr;
		const FHeroKillSupportSealDefinition* Support = bMain ? nullptr : Snapshot.SupportSealsById.Find(Slot.SealId);
		if (Main == nullptr && Support == nullptr)
		{
			const bool bExistsInOtherCategory = bMain
				? Snapshot.SupportSealsById.Contains(Slot.SealId)
				: Snapshot.MainSealsById.Contains(Slot.SealId);
			AddSlotIssue(
				Report,
				Slot,
				TOptional<FHeroKillSealSlot>(),
				bExistsInOtherCategory ? TEXT("SealCategoryMismatch") : TEXT("MissingSeal"),
				bExistsInOtherCategory
					? FString::Printf(TEXT("印 %s 类别与%s槽不匹配"), *Slot.SealId, bMain ? TEXT("主") : TEXT("辅"))
					: FString::Printf(TEXT("当前静态数据中找不到印 %s"), *Slot.SealId));
			continue;
		}

		const bool bBasicOk = bMain
			? CheckSealBasicRules(*Main, Hero, Slot, Report)
			: CheckSealBasicRules(*Support, Hero, Slot, Report);
		if (!bBasicOk)
		{
			continue;
		}

		FValidatedSlotEntry Entry;
		Entry.Slot = Slot;
		Entry.ExclusiveGroup = bMain ? Main->ExclusiveGroup : Support->ExclusiveGroup;
		Entry.Main = Main;
		Entry.Support = Support;

		bool bHasConflict = false;
		for (const FValidatedSlotEntry& Other : ValidSlots)
		{
			if (!Entry.ExclusiveGroup.IsEmpty() && Entry.ExclusiveGroup == Other.ExclusiveGroup)
			{
				AddSlotIssue(
					Report,
					Slot,
					Other.Slot,
					TEXT("ExclusiveGroupConflict"),
					FString::Printf(TEXT("互斥组 %s 与槽位 %d 的 %s 冲突"), *Entry.ExclusiveGroup, Other.Slot.SlotIndex, *Other.Slot.SealId));
				bHasConflict = true;
				break;
			}
			if (Support != nullptr && Other.Support != nullptr && Other.Slot.SealId == Slot.SealId
				&& Support->DuplicatePolicy == EHeroKillSameNameConflictPolicy::Reject)
			{
				AddSlotIssue(
					Report,
					Slot,
					Other.Slot,
					TEXT("DuplicatePolicyConflict"),
					FString::Printf(TEXT("同名策略拒绝同时装配槽位 %d 的 %s"), Other.Slot.SlotIndex, *Other.Slot.SealId));
				bHasConflict = true;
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
						AddSlotIssue(
							Report,
							Slot,
							Other.Slot,
							TEXT("DuplicatePolicyConflict"),
							FString::Printf(TEXT("同名技能 %s 与槽位 %d 的 %s 策略冲突"), *SkillId, Other.Slot.SlotIndex, *Other.Slot.SealId));
						bHasConflict = true;
						break;
					}
				}
				if (bHasConflict)
				{
					break;
				}
			}
		}

		if (!bHasConflict)
		{
			ValidSlots.Add(MoveTemp(Entry));
		}
	}

	Report.bValid = Report.bHeroValid && Report.SlotIssues.IsEmpty();
	if (bIncludeBindingDiagnostics && Report.bValid && Hero != nullptr)
	{
		PopulateBindingDiagnostics(Loadout, *Hero, Snapshot, Report);
	}
	return Report;
}
