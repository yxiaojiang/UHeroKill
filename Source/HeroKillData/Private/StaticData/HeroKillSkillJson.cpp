// 版权与工程归属：HeroKill
// 职责：把技能 JSON 强类型校验进技能定义（含 TryGetObjectField 费用校验与强类型效果参数校验）。未知条件、未知效果、非法费用/参数或越界概率整批不发布。
// 依赖：HeroKillGameDataReader.h、HeroKillPermyriad 与 HeroKillSkillDefinition。
// 生命周期边界：有诊断时不改调用方已经持有的技能表。

#include "HeroKillGameDataReader.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

#include "Probability/HeroKillPermyriad.h"
#include "Skills/HeroKillSkillDefinition.h"

namespace HeroKillDataLoaderInternal
{
	/** 校验条件谓词是否在核心已注册集合中。 */
	static bool IsKnownCondition(const FString& ConditionId)
	{
		return ConditionId == TEXT("COND_OWNER_ALIVE")
			|| ConditionId == TEXT("COND_SOURCE_PRESENT")
			|| ConditionId == TEXT("COND_TARGET_LEGAL");
	}

	/** 严格区分大小写匹配枚举词元。 */
	static bool TryParseToken(const FString& Text, const TArray<FString>& Allowed, int32& OutIndex)
	{
		for (int32 Index = 0; Index < Allowed.Num(); ++Index)
		{
			if (Allowed[Index].Equals(Text, ESearchCase::CaseSensitive))
			{
				OutIndex = Index;
				return true;
			}
		}
		return false;
	}

	/**
	 * 强类型解析技能 cost 对象：
	 * 仅允许非负整数 CardCount / DiscardCount 与可选颜色 RequiredColor（仅限 Red / Black）。
	 */
	static void ParseSkillCostObject(
		const TSharedPtr<FJsonObject>& SkillObj,
		const FString& LogicalPath,
		const FString& SkillId,
		FHeroKillSkillDefinition& InOutSkill,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		const TSharedPtr<FJsonObject>* CostObjPtr = nullptr;
		if (!SkillObj->TryGetObjectField(TEXT("cost"), CostObjPtr) || CostObjPtr == nullptr || !(*CostObjPtr).IsValid())
		{
			AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("cost"), TEXT("费用 cost 必须为 JSON 对象"));
			return;
		}
		const TSharedPtr<FJsonObject>& CostObj = *CostObjPtr;

		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : CostObj->Values)
		{
			if (Pair.Key == TEXT("CardCount"))
			{
				if (ReadIntField(CostObj, TEXT("CardCount"), LogicalPath, SkillId, Diagnostics, InOutSkill.Cost.CardCount)
					&& InOutSkill.Cost.CardCount < 0)
				{
					AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("cost.CardCount"), TEXT("费用 CardCount 不能小于 0"));
				}
			}
			else if (Pair.Key == TEXT("DiscardCount"))
			{
				if (ReadIntField(CostObj, TEXT("DiscardCount"), LogicalPath, SkillId, Diagnostics, InOutSkill.Cost.DiscardCount)
					&& InOutSkill.Cost.DiscardCount < 0)
				{
					AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("cost.DiscardCount"), TEXT("费用 DiscardCount 不能小于 0"));
				}
			}
			else if (Pair.Key == TEXT("RequiredColor"))
			{
				FString ColorStr;
				if (ReadStringField(CostObj, TEXT("RequiredColor"), LogicalPath, SkillId, Diagnostics, ColorStr, false))
				{
					if (ColorStr.Equals(TEXT("Red"), ESearchCase::CaseSensitive))
					{
						InOutSkill.Cost.bHasRequiredColor = true;
						InOutSkill.Cost.RequiredColor = EHeroKillCardColor::Red;
					}
					else if (ColorStr.Equals(TEXT("Black"), ESearchCase::CaseSensitive))
					{
						InOutSkill.Cost.bHasRequiredColor = true;
						InOutSkill.Cost.RequiredColor = EHeroKillCardColor::Black;
					}
					else
					{
						AddDiagnostic(
							Diagnostics,
							LogicalPath,
							SkillId,
							TEXT("cost.RequiredColor"),
							FString::Printf(TEXT("非法颜色要求 %s（仅允许 Red 或 Black）"), *ColorStr));
					}
				}
			}
			else
			{
				AddDiagnostic(
					Diagnostics,
					LogicalPath,
					SkillId,
					FString::Printf(TEXT("cost.%s"), *Pair.Key),
					FString::Printf(TEXT("未知费用字段 %s"), *Pair.Key));
			}
		}

		if (InOutSkill.Cost.CardCount >= 0 && InOutSkill.Cost.DiscardCount >= 0)
		{
			const int64 TotalCost = static_cast<int64>(InOutSkill.Cost.CardCount) + static_cast<int64>(InOutSkill.Cost.DiscardCount);
			if (TotalCost > MAX_int32)
			{
				AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("cost"), TEXT("费用 CardCount 与 DiscardCount 合计超出 32 位整数上限"));
			}
		}

		InOutSkill.CostCardCount = InOutSkill.Cost.CardCount;
		InOutSkill.CostDiscardCount = InOutSkill.Cost.DiscardCount;
	}

	/** 强类型解析技能效果 params 对象（仅允许精确整数与字符串参数）。 */
	static void ParseSkillEffectParams(
		const TSharedPtr<FJsonObject>& EffectObj,
		const FString& LogicalPath,
		const FString& SkillId,
		FHeroKillEffectSpec& OutSpec,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		if (!EffectObj->HasField(TEXT("params")))
		{
			return;
		}
		const TSharedPtr<FJsonObject>* ParamsObjPtr = nullptr;
		if (!EffectObj->TryGetObjectField(TEXT("params"), ParamsObjPtr) || ParamsObjPtr == nullptr || !(*ParamsObjPtr).IsValid())
		{
			AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("effects.params"), TEXT("技能效果 params 必须为 JSON 对象"));
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*ParamsObjPtr)->Values)
		{
			if (Pair.Key.IsEmpty() || !Pair.Value.IsValid())
			{
				AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("effects.params"), TEXT("技能效果参数名或参数值为空"));
				continue;
			}
			if (Pair.Value->Type == EJson::Number)
			{
				int32 StrictInt = 0;
				FString Reason;
				if (!TryExtractStrictInt32(Pair.Value, StrictInt, Reason))
				{
					AddDiagnostic(Diagnostics, LogicalPath, SkillId, FString::Printf(TEXT("effects.params.%s"), *Pair.Key), Reason);
					continue;
				}
				OutSpec.Params.Add(Pair.Key, FHeroKillEffectParamValue::MakeInt(StrictInt));
			}
			else if (Pair.Value->Type == EJson::String)
			{
				FString StrVal;
				Pair.Value->TryGetString(StrVal);
				OutSpec.Params.Add(Pair.Key, FHeroKillEffectParamValue::MakeString(MoveTemp(StrVal)));
			}
			else
			{
				AddDiagnostic(
					Diagnostics,
					LogicalPath,
					SkillId,
					FString::Printf(TEXT("effects.params.%s"), *Pair.Key),
					TEXT("技能效果参数类型非法（仅允许精确整数或字符串）"));
			}
		}
	}

	void LoadSkillDefinitions(
		const FString& SkillsFullPath,
		const FString& LogicalPath,
		FHeroKillGameDataSnapshot& Snapshot,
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

		if (!ContentVersion.Equals(Snapshot.ContentVersion, ESearchCase::CaseSensitive))
		{
			AddDiagnostic(Diagnostics, LogicalPath, TEXT("<root>"), TEXT("contentVersion"), TEXT("技能文件版本与规则批次不一致"));
		}
		if (!DataScope.Equals(Snapshot.DataScope, ESearchCase::CaseSensitive))
		{
			AddDiagnostic(Diagnostics, LogicalPath, TEXT("<root>"), TEXT("dataScope"), TEXT("技能文件作用域与规则批次不一致"));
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
				if (ReadStringField(*Obj, TEXT("listenTiming"), LogicalPath, SkillId, Diagnostics, Skill.ListenTiming, false)
					&& FHeroKillSkillCapabilityQuery::IsReservedTestTiming(Skill.ListenTiming))
				{
					AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("listenTiming"), FString::Printf(TEXT("技能禁止订阅测试保留时机 %s"), *Skill.ListenTiming));
				}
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
			if ((*Obj)->HasField(TEXT("sameNamePolicy")))
			{
				FString PolicyText;
				if (ReadStringField(*Obj, TEXT("sameNamePolicy"), LogicalPath, SkillId, Diagnostics, PolicyText, false))
				{
					int32 PolicyIndex = 0;
					if (!TryParseToken(PolicyText, { TEXT("Reject"), TEXT("Merge"), TEXT("Independent") }, PolicyIndex))
					{
						AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("sameNamePolicy"), FString::Printf(TEXT("未知同名冲突策略 %s"), *PolicyText));
					}
					else
					{
						Skill.SameNamePolicy = static_cast<EHeroKillSameNameConflictPolicy>(PolicyIndex);
					}
				}
			}

			// 使用 TryGetObjectField 强类型解析费用对象，避免非对象 cost 崩溃或放行非法值。
			ParseSkillCostObject(*Obj, LogicalPath, SkillId, Skill, Diagnostics);
			if (Skill.TriggerMode == EHeroKillSkillTriggerMode::MandatoryTrigger
				&& (Skill.Cost.CardCount > 0 || Skill.Cost.DiscardCount > 0))
			{
				AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("cost"), TEXT("强制触发技能不支持需要玩家选牌的费用配置"));
			}

			if ((*Obj)->HasField(TEXT("tags")))
			{
				const TArray<TSharedPtr<FJsonValue>>* Tags = nullptr;
				if (ReadArrayField(*Obj, TEXT("tags"), LogicalPath, SkillId, Diagnostics, Tags, false))
				{
					for (const TSharedPtr<FJsonValue>& Value : *Tags)
					{
						FString Tag;
						if (!Value.IsValid() || Value->Type != EJson::String || !Value->TryGetString(Tag)
							|| Tag.TrimStartAndEnd().IsEmpty() || Skill.Tags.Contains(Tag))
						{
							AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("tags"), TEXT("技能标签必须为非空且不重复的字符串"));
						}
						else Skill.Tags.Add(MoveTemp(Tag));
					}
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
					FHeroKillEffectSpec EffectSpec;
					if (ReadStringField(*EffectObj, TEXT("handlerId"), LogicalPath, SkillId, Diagnostics, EffectSpec.HandlerId, false))
					{
						if (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(EffectSpec.HandlerId))
						{
							AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("handlerId"), FString::Printf(TEXT("技能禁止引用测试保留效果处理器 %s"), *EffectSpec.HandlerId));
						}
						else if (!Snapshot.RegisteredEffectHandlers.Contains(EffectSpec.HandlerId))
						{
							AddDiagnostic(Diagnostics, LogicalPath, SkillId, TEXT("handlerId"), FString::Printf(TEXT("未知效果 %s"), *EffectSpec.HandlerId));
						}
					}
					ParseSkillEffectParams(*EffectObj, LogicalPath, SkillId, EffectSpec, Diagnostics);
					if (!EffectSpec.HandlerId.IsEmpty())
					{
						Skill.EffectHandlerIds.Add(EffectSpec.HandlerId);
						Skill.Effects.Add(MoveTemp(EffectSpec));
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
		Snapshot.SkillsById = MoveTemp(Parsed);
	}
}
