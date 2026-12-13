// 版权与工程归属：HeroKill
// 职责：把技能 JSON 校验进技能定义。未知条件、未知效果或越界概率整批不发布。
// 依赖：与主加载器相同的严格字段读取，以及 Core 的万分比校验。
// 生命周期边界：有诊断时不改调用方已经持有的技能表。

#include "StaticData/HeroKillGameDataLoader.h"

#include "Dom/JsonObject.h"
#include "Probability/HeroKillPermyriad.h"
#include "Serialization/JsonSerializer.h"
#include "Skills/HeroKillSkillDefinition.h"

namespace HeroKillDataLoaderInternal
{
	void AddDiagnostic(
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		const FString& FilePath,
		const FString& EntryId,
		const FString& FieldName,
		const FString& Reason);

	bool LoadAndValidateJsonFile(
		const FString& FullPath,
		const FString& LogicalPath,
		TArray<FHeroKillDataDiagnostic>& Diagnostics,
		TSharedPtr<FJsonObject>& OutRoot,
		int32& OutFormatVersion,
		FString& OutContentVersion,
		FString& OutDataScope);

	bool ReadStringField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		FString& OutValue,
		bool bAllowEmpty);

	bool ReadIntField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		int32& OutValue);

	bool ReadBoolField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		bool& OutValue);

	bool ReadArrayField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		const TArray<TSharedPtr<FJsonValue>>*& OutArray,
		bool bRequireNonEmpty);

	bool IsKnownCondition(const FString& ConditionId)
	{
		return ConditionId == TEXT("COND_OWNER_ALIVE")
			|| ConditionId == TEXT("COND_SOURCE_PRESENT")
			|| ConditionId == TEXT("COND_TARGET_LEGAL");
	}

	bool TryParseToken(const FString& Text, const TArray<FString>& Allowed, int32& OutIndex)
	{
		for (int32 Index = 0; Index < Allowed.Num(); ++Index)
		{
			if (Allowed[Index] == Text)
			{
				OutIndex = Index;
				return true;
			}
		}
		return false;
	}

	void LoadSkillDefinitions(
		const FString& SkillsFullPath,
		const FString& LogicalPath,
		const TSet<FString>& KnownHandlers,
		TMap<FString, FHeroKillSkillDefinition>& InOutSkills,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		const int32 DiagnosticsBefore = Diagnostics.Num();
		TSharedPtr<FJsonObject> Root;
		int32 FormatVersion = 0;
		FString ContentVersion;
		FString DataScope;
		if (!LoadAndValidateJsonFile(SkillsFullPath, LogicalPath, Diagnostics, Root, FormatVersion, ContentVersion, DataScope))
		{
			return;
		}

		TMap<FString, FHeroKillSkillDefinition> Parsed;
		const TArray<TSharedPtr<FJsonValue>>* Skills = nullptr;
		if (!ReadArrayField(Root, TEXT("skills"), LogicalPath, TEXT("<root>"), Diagnostics, Skills, true))
		{
			return;
		}
		for (int32 Index = 0; Index < Skills->Num(); ++Index)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			const FString EntryTag = FString::Printf(TEXT("skills[%d]"), Index);
			if (!(*Skills)[Index].IsValid() || !(*Skills)[Index]->TryGetObject(Obj) || Obj == nullptr)
			{
				AddDiagnostic(Diagnostics, LogicalPath, EntryTag, TEXT("skills"), TEXT("技能条目必须是对象"));
				continue;
			}
			FHeroKillSkillDefinition Skill;
			FString SkillId;
			if (!ReadStringField(*Obj, TEXT("skillId"), LogicalPath, EntryTag, Diagnostics, SkillId, false))
			{
				continue;
			}
			if (Parsed.Contains(SkillId))
			{
				AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("skillId"), TEXT("存在重复的技能 ID"));
				continue;
			}
			Skill.SkillId = SkillId;
			ReadStringField(*Obj, TEXT("name"), LogicalPath, SkillId, Diagnostics, Skill.Name, false);

			FString SourceText;
			if (ReadStringField(*Obj, TEXT("sourceCategory"), LogicalPath, SkillId, Diagnostics, SourceText, false))
			{
				int32 SourceIndex = 0;
				if (!TryParseToken(SourceText, { TEXT("Innate"), TEXT("MainSeal"), TEXT("Equipment") }, SourceIndex))
				{
					AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("sourceCategory"), FString::Printf(TEXT("未知技能来源 %s"), *SourceText));
				}
				else
				{
					Skill.SourceCategory = static_cast<EHeroKillSkillDefSource>(SourceIndex);
				}
			}
			FString TriggerText;
			if (ReadStringField(*Obj, TEXT("triggerMode"), LogicalPath, SkillId, Diagnostics, TriggerText, false))
			{
				int32 TriggerIndex = 0;
				if (!TryParseToken(TriggerText, { TEXT("Active"), TEXT("OptionalTrigger"), TEXT("MandatoryTrigger"), TEXT("Passive") }, TriggerIndex))
				{
					AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("triggerMode"), FString::Printf(TEXT("未知发动方式 %s"), *TriggerText));
				}
				else
				{
					Skill.TriggerMode = static_cast<EHeroKillSkillTriggerMode>(TriggerIndex);
				}
			}
			ReadBoolField(*Obj, TEXT("askBeforeRoll"), LogicalPath, SkillId, Diagnostics, Skill.bAskBeforeRoll);
			ReadBoolField(*Obj, TEXT("enabled"), LogicalPath, SkillId, Diagnostics, Skill.bEnabled);
			if (ReadIntField(*Obj, TEXT("baseProbBp"), LogicalPath, SkillId, Diagnostics, Skill.BaseProbBp))
			{
				FString ProbError;
				if (!FHeroKillPermyriad::TryAccept(Skill.BaseProbBp, ProbError))
				{
					AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("baseProbBp"), ProbError);
				}
			}
			if (ReadIntField(*Obj, TEXT("limitPerTurn"), LogicalPath, SkillId, Diagnostics, Skill.LimitPerTurn) && Skill.LimitPerTurn < 0)
			{
				AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("limitPerTurn"), TEXT("每回合上限不能小于 0"));
			}
			if ((*Obj)->HasField(TEXT("limitPerMatch")))
			{
				if (ReadIntField(*Obj, TEXT("limitPerMatch"), LogicalPath, SkillId, Diagnostics, Skill.LimitPerMatch) && Skill.LimitPerMatch < 0)
				{
					AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("limitPerMatch"), TEXT("整局上限不能小于 0"));
				}
			}
			if ((*Obj)->HasField(TEXT("priority")))
			{
				ReadIntField(*Obj, TEXT("priority"), LogicalPath, SkillId, Diagnostics, Skill.Priority);
			}
			if ((*Obj)->HasField(TEXT("listenTiming")))
			{
				ReadStringField(*Obj, TEXT("listenTiming"), LogicalPath, SkillId, Diagnostics, Skill.ListenTiming, false);
			}
			if ((*Obj)->HasField(TEXT("targetRule")))
			{
				FString TargetRule;
				if (ReadStringField(*Obj, TEXT("targetRule"), LogicalPath, SkillId, Diagnostics, TargetRule, false))
				{
					int32 TargetIndex = 0;
					if (!TryParseToken(TargetRule, { TEXT("None"), TEXT("Self"), TEXT("Other"), TEXT("Any") }, TargetIndex))
					{
						AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("targetRule"), FString::Printf(TEXT("未知目标规则 %s"), *TargetRule));
					}
					else
					{
						Skill.TargetRule = TargetRule;
					}
				}
			}
			if ((*Obj)->HasField(TEXT("judgmentUnit")))
			{
				FString UnitText;
				if (ReadStringField(*Obj, TEXT("judgmentUnit"), LogicalPath, SkillId, Diagnostics, UnitText, false))
				{
					int32 UnitIndex = 0;
					if (!TryParseToken(UnitText, { TEXT("PerCard"), TEXT("PerTarget"), TEXT("PerDamageEvent"), TEXT("PerDamagePoint") }, UnitIndex))
					{
						AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("judgmentUnit"), FString::Printf(TEXT("未知判定单位 %s"), *UnitText));
					}
					else
					{
						Skill.JudgmentUnit = static_cast<EHeroKillSkillJudgmentUnit>(UnitIndex);
					}
				}
			}
			if ((*Obj)->HasField(TEXT("countPolicy")))
			{
				FString CountText;
				if (ReadStringField(*Obj, TEXT("countPolicy"), LogicalPath, SkillId, Diagnostics, CountText, false))
				{
					int32 CountIndex = 0;
					if (!TryParseToken(CountText, { TEXT("OnActivate"), TEXT("OnSuccess") }, CountIndex))
					{
						AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("countPolicy"), FString::Printf(TEXT("未知计次策略 %s"), *CountText));
					}
					else
					{
						Skill.CountPolicy = static_cast<EHeroKillSkillCountPolicy>(CountIndex);
					}
				}
			}
			if ((*Obj)->HasField(TEXT("resetTiming")))
			{
				FString ResetText;
				if (ReadStringField(*Obj, TEXT("resetTiming"), LogicalPath, SkillId, Diagnostics, ResetText, false))
				{
					int32 ResetIndex = 0;
					if (!TryParseToken(ResetText, { TEXT("Turn"), TEXT("Match") }, ResetIndex))
					{
						AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("resetTiming"), FString::Printf(TEXT("未知重置时点 %s"), *ResetText));
					}
					else
					{
						Skill.ResetTiming = static_cast<EHeroKillSkillResetTiming>(ResetIndex);
					}
				}
			}
			if ((*Obj)->HasField(TEXT("reentryPolicy")))
			{
				FString ReentryText;
				if (ReadStringField(*Obj, TEXT("reentryPolicy"), LogicalPath, SkillId, Diagnostics, ReentryText, false))
				{
					int32 ReentryIndex = 0;
					if (!TryParseToken(ReentryText, { TEXT("Allow"), TEXT("Deny") }, ReentryIndex))
					{
						AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("reentryPolicy"), FString::Printf(TEXT("未知重入策略 %s"), *ReentryText));
					}
					else
					{
						Skill.ReentryPolicy = static_cast<EHeroKillSkillReentryPolicy>(ReentryIndex);
					}
				}
			}

			const TSharedPtr<FJsonObject>* Cost = nullptr;
			if (!(*Obj)->HasField(TEXT("cost")) || !(*Obj)->GetObjectField(TEXT("cost")).IsValid())
			{
				AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("cost"), TEXT("费用必须是对象"));
			}
			else
			{
				Cost = nullptr;
				const TSharedPtr<FJsonObject> CostObj = (*Obj)->GetObjectField(TEXT("cost"));
				if (CostObj->HasField(TEXT("CardCount")))
				{
					ReadIntField(CostObj, TEXT("CardCount"), LogicalPath, SkillId, Diagnostics, Skill.CostCardCount);
				}
				if (CostObj->HasField(TEXT("DiscardCount")))
				{
					ReadIntField(CostObj, TEXT("DiscardCount"), LogicalPath, SkillId, Diagnostics, Skill.CostDiscardCount);
				}
			}

			if ((*Obj)->HasField(TEXT("conditionIds")))
			{
				const TArray<TSharedPtr<FJsonValue>>* Conditions = nullptr;
				if (ReadArrayField(*Obj, TEXT("conditionIds"), LogicalPath, SkillId, Diagnostics, Conditions, false))
				{
					for (const TSharedPtr<FJsonValue>& Value : *Conditions)
					{
						FString ConditionId;
						if (!Value.IsValid() || !Value->TryGetString(ConditionId) || !IsKnownCondition(ConditionId))
						{
							AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("conditionIds"), FString::Printf(TEXT("未知条件 %s"), *ConditionId));
						}
						else
						{
							Skill.ConditionIds.Add(ConditionId);
						}
					}
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* Effects = nullptr;
			if (ReadArrayField(*Obj, TEXT("effects"), LogicalPath, SkillId, Diagnostics, Effects, true))
			{
				for (int32 EffectIndex = 0; EffectIndex < Effects->Num(); ++EffectIndex)
				{
					const TSharedPtr<FJsonObject>* EffectObj = nullptr;
					if (!(*Effects)[EffectIndex].IsValid() || !(*Effects)[EffectIndex]->TryGetObject(EffectObj) || EffectObj == nullptr)
					{
						AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("effects"), TEXT("效果条目必须是对象"));
						continue;
					}
					FString HandlerId;
					if (ReadStringField(*EffectObj, TEXT("handlerId"), LogicalPath, SkillId, Diagnostics, HandlerId, false) && !KnownHandlers.Contains(HandlerId))
					{
						AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("handlerId"), FString::Printf(TEXT("未知效果 %s"), *HandlerId));
					}
					else if (!HandlerId.IsEmpty())
					{
						Skill.EffectHandlerIds.Add(HandlerId);
					}
				}
			}
			if (!Skill.SkillId.IsEmpty() && !Parsed.Contains(Skill.SkillId))
			{
				Parsed.Add(Skill.SkillId, MoveTemp(Skill));
			}
		}

		if (Diagnostics.Num() != DiagnosticsBefore)
		{
			// 整批失败时不替换调用方已有的技能表。
			return;
		}
		InOutSkills = MoveTemp(Parsed);
	}
}
