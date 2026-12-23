// 版权与工程归属：HeroKill
// 职责：解析主印与辅印 JSON，校验品质等级、绑定范围、跨文件技能/效果/谓词引用与四类修正结构。
// 依赖：HeroKillGameDataReader.h、HeroKillSealDefinition.h、UE Json。
// 生命周期边界：仅在一次整批加载期间构造临时值表；任一诊断存在时不发布到快照。

#include "HeroKillGameDataReader.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

#include "Seals/HeroKillSealDefinition.h"

namespace HeroKillDataLoaderInternal
{
	static bool IsKnownCondition(const FString& Id)
	{
		return Id == TEXT("COND_OWNER_ALIVE") || Id == TEXT("COND_SOURCE_PRESENT") || Id == TEXT("COND_TARGET_LEGAL");
	}

	static bool TryParseScope(const FString& Text, EHeroKillSealBindingScope& OutValue)
	{
		if (Text == TEXT("Owner")) { OutValue = EHeroKillSealBindingScope::Owner; return true; }
		if (Text == TEXT("OwnerMainSeal")) { OutValue = EHeroKillSealBindingScope::OwnerMainSeal; return true; }
		if (Text == TEXT("Target")) { OutValue = EHeroKillSealBindingScope::Target; return true; }
		if (Text == TEXT("Global")) { OutValue = EHeroKillSealBindingScope::Global; return true; }
		return false;
	}

	static bool TryParseKind(const FString& Text, EHeroKillSealModifierKind& OutValue)
	{
		if (Text == TEXT("Probability")) { OutValue = EHeroKillSealModifierKind::Probability; return true; }
		if (Text == TEXT("NumericParam")) { OutValue = EHeroKillSealModifierKind::NumericParam; return true; }
		if (Text == TEXT("QuotaCostCondition")) { OutValue = EHeroKillSealModifierKind::QuotaCostCondition; return true; }
		if (Text == TEXT("AppendedSubEffect")) { OutValue = EHeroKillSealModifierKind::AppendedSubEffect; return true; }
		return false;
	}

	static bool TryParseOp(const FString& Text, EHeroKillSealModifierOp& OutValue)
	{
		if (Text == TEXT("AddBp")) { OutValue = EHeroKillSealModifierOp::AddBp; return true; }
		if (Text == TEXT("AddRelativeBp")) { OutValue = EHeroKillSealModifierOp::AddRelativeBp; return true; }
		if (Text == TEXT("ClampMin")) { OutValue = EHeroKillSealModifierOp::ClampMin; return true; }
		if (Text == TEXT("ClampMax")) { OutValue = EHeroKillSealModifierOp::ClampMax; return true; }
		if (Text == TEXT("Override")) { OutValue = EHeroKillSealModifierOp::Override; return true; }
		if (Text == TEXT("Add")) { OutValue = EHeroKillSealModifierOp::Add; return true; }
		if (Text == TEXT("AppendEffect")) { OutValue = EHeroKillSealModifierOp::AppendEffect; return true; }
		if (Text == TEXT("AppendCondition")) { OutValue = EHeroKillSealModifierOp::AppendCondition; return true; }
		if (Text == TEXT("ReplaceCondition")) { OutValue = EHeroKillSealModifierOp::ReplaceCondition; return true; }
		return false;
	}

	static bool IsAllowedModifierOp(EHeroKillSealModifierKind Kind, EHeroKillSealModifierOp Op)
	{
		using EKind = EHeroKillSealModifierKind;
		using EOp = EHeroKillSealModifierOp;
		switch (Kind)
		{
		case EKind::Probability:
			return Op == EOp::AddBp || Op == EOp::AddRelativeBp || Op == EOp::ClampMin
				|| Op == EOp::ClampMax || Op == EOp::Override;
		case EKind::NumericParam:
			return Op == EOp::Add;
		case EKind::QuotaCostCondition:
			return Op == EOp::Add || Op == EOp::AppendCondition || Op == EOp::ReplaceCondition;
		case EKind::AppendedSubEffect:
			return Op == EOp::AppendEffect;
		default:
			return false;
		}
	}

	static bool TryParseDuplicatePolicy(const FString& Text, EHeroKillSameNameConflictPolicy& OutValue)
	{
		if (Text == TEXT("Reject")) { OutValue = EHeroKillSameNameConflictPolicy::Reject; return true; }
		if (Text == TEXT("Merge")) { OutValue = EHeroKillSameNameConflictPolicy::Merge; return true; }
		if (Text == TEXT("Independent")) { OutValue = EHeroKillSameNameConflictPolicy::Independent; return true; }
		return false;
	}

	static void ParseStringArray(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& Path,
		const FString& EntryId,
		TArray<FString>& OutValues,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		if (!Obj->HasField(FieldName))
		{
			return;
		}
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!ReadArrayField(Obj, FieldName, Path, EntryId, Diagnostics, Values, false))
		{
			return;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			FString Text;
			if (!Value.IsValid() || !Value->TryGetString(Text) || Text.IsEmpty())
			{
				AddDiagnostic(Diagnostics, Path, EntryId, FieldName, TEXT("数组成员必须是非空字符串"));
				continue;
			}
			if (OutValues.Contains(Text))
			{
				AddDiagnostic(Diagnostics, Path, EntryId, FieldName, FString::Printf(TEXT("数组中存在重复引用 %s"), *Text));
				continue;
			}
			OutValues.Add(Text);
		}
	}

	static void ParseLevelTable(
		const TSharedPtr<FJsonObject>& Obj,
		const FString& Path,
		const FString& EntryId,
		EHeroKillSealQuality Quality,
		int32 MaxLevel,
		const TArray<FString>* GrantedSkillIds,
		TArray<FHeroKillSealLevelDefinition>& OutLevels,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		int32 QualityMin = 0;
		int32 QualityMax = 0;
		if (!FHeroKillSealQualityTable::TryGetRange(Quality, QualityMin, QualityMax))
		{
			return;
		}
		if (MaxLevel < QualityMin || MaxLevel > QualityMax)
		{
			AddDiagnostic(Diagnostics, Path, EntryId, TEXT("maxLevel"), FString::Printf(TEXT("maxLevel %d 超出品质 %s 的合法范围 %d..%d"), MaxLevel, *FHeroKillSealQualityTable::ToString(Quality), QualityMin, QualityMax));
			return;
		}

		const TArray<TSharedPtr<FJsonValue>>* Levels = nullptr;
		if (!ReadArrayField(Obj, TEXT("levels"), Path, EntryId, Diagnostics, Levels, true))
		{
			return;
		}
		TSet<int32> SeenLevels;
		for (int32 Index = 0; Index < Levels->Num(); ++Index)
		{
			const FString LevelEntry = FString::Printf(TEXT("%s.levels[%d]"), *EntryId, Index);
			const TSharedPtr<FJsonObject>* LevelObj = nullptr;
			if (!(*Levels)[Index].IsValid() || !(*Levels)[Index]->TryGetObject(LevelObj) || LevelObj == nullptr)
			{
				AddDiagnostic(Diagnostics, Path, LevelEntry, TEXT("levels"), TEXT("等级条目必须是对象"));
				continue;
			}
			FHeroKillSealLevelDefinition Level;
			if (!ReadIntField(*LevelObj, TEXT("level"), Path, LevelEntry, Diagnostics, Level.Level))
			{
				continue;
			}
			if (Level.Level < QualityMin || Level.Level > MaxLevel)
			{
				AddDiagnostic(Diagnostics, Path, EntryId, TEXT("levels.level"), FString::Printf(TEXT("等级 %d 不在 %d..%d 内"), Level.Level, QualityMin, MaxLevel));
			}
			if (SeenLevels.Contains(Level.Level))
			{
				AddDiagnostic(Diagnostics, Path, EntryId, TEXT("levels"), FString::Printf(TEXT("等级表存在重复等级 %d"), Level.Level));
			}
			SeenLevels.Add(Level.Level);

			if ((*LevelObj)->HasField(TEXT("parameters")))
			{
				const TSharedPtr<FJsonObject>* Params = nullptr;
				if ((*LevelObj)->TryGetObjectField(TEXT("parameters"), Params) && Params != nullptr && Params->IsValid())
				{
					ParseEffectParams(*Params, Path, EntryId, Diagnostics, Level.Parameters);
				}
				else
				{
					AddDiagnostic(Diagnostics, Path, EntryId, TEXT("levels.parameters"), TEXT("等级 parameters 必须为对象"));
				}
			}
			if (GrantedSkillIds != nullptr && (*LevelObj)->HasField(TEXT("skillLevels")))
			{
				const TSharedPtr<FJsonObject>* SkillLevels = nullptr;
				if ((*LevelObj)->TryGetObjectField(TEXT("skillLevels"), SkillLevels) && SkillLevels != nullptr && SkillLevels->IsValid())
				{
					for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*SkillLevels)->Values)
					{
						const FString Field = FString::Printf(TEXT("levels.skillLevels.%s"), *Pair.Key);
						if (!GrantedSkillIds->Contains(Pair.Key))
						{
							AddDiagnostic(Diagnostics, Path, LevelEntry, Field, TEXT("技能不在该主印的 grantedSkillIds 中"));
							continue;
						}
						int32 SkillLevel = 0;
						FString Reason;
						if (!TryExtractStrictInt32(Pair.Value, SkillLevel, Reason) || SkillLevel < 1)
						{
							AddDiagnostic(Diagnostics, Path, LevelEntry, Field, Reason.IsEmpty() ? TEXT("技能等级必须为正整数") : Reason);
						}
						else
						{
							Level.SkillLevels.Add(Pair.Key, SkillLevel);
						}
					}
				}
				else
				{
					AddDiagnostic(Diagnostics, Path, EntryId, TEXT("levels.skillLevels"), TEXT("技能等级表必须为对象"));
				}
			}
			OutLevels.Add(MoveTemp(Level));
		}
		for (int32 Expected = QualityMin; Expected <= MaxLevel; ++Expected)
		{
			if (!SeenLevels.Contains(Expected))
			{
				AddDiagnostic(Diagnostics, Path, EntryId, TEXT("levels"), FString::Printf(TEXT("等级表缺少连续等级 %d"), Expected));
			}
		}
		OutLevels.Sort([](const FHeroKillSealLevelDefinition& A, const FHeroKillSealLevelDefinition& B)
		{
			return A.Level < B.Level;
		});
	}

	static bool ReadSealHeader(
		const FString& FullPath,
		const FString& LogicalPath,
		const FString& ExpectedContentVersion,
		const FString& ExpectedScope,
		TSharedPtr<FJsonObject>& OutRoot,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		int32 FormatVersion = 0;
		FString ContentVersion;
		FString DataScope;
		if (!LoadAndValidateJsonFile(FullPath, LogicalPath, Diagnostics, OutRoot, FormatVersion, ContentVersion, DataScope))
		{
			return false;
		}
		if (!ContentVersion.Equals(ExpectedContentVersion, ESearchCase::CaseSensitive))
		{
			AddDiagnostic(Diagnostics, LogicalPath, TEXT("<root>"), TEXT("contentVersion"), TEXT("印文件 contentVersion 与规则批次不一致"));
		}
		if (!DataScope.Equals(ExpectedScope, ESearchCase::CaseSensitive))
		{
			AddDiagnostic(Diagnostics, LogicalPath, TEXT("<root>"), TEXT("dataScope"), TEXT("印文件 dataScope 与规则批次不一致"));
		}
		return true;
	}

	static void ParseCommonFields(
		const TSharedPtr<FJsonObject>& Obj,
		const FString& Path,
		const FString& SealId,
		const TMap<FString, FHeroKillHeroDefinition>& Heroes,
		EHeroKillSealQuality& OutQuality,
		int32& OutLevel,
		int32& OutMaxLevel,
		EHeroKillSealBindingScope& OutScope,
		TArray<FString>& OutApplicable,
		TArray<FString>& OutExcluded,
		EHeroKillSameNameConflictPolicy& OutDuplicatePolicy,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		FString QualityText;
		if (ReadStringField(Obj, TEXT("quality"), Path, SealId, Diagnostics, QualityText, false) && !FHeroKillSealQualityTable::TryParse(QualityText, OutQuality))
		{
			AddDiagnostic(Diagnostics, Path, SealId, TEXT("quality"), FString::Printf(TEXT("未知印品质 %s"), *QualityText));
		}
		ReadIntField(Obj, TEXT("level"), Path, SealId, Diagnostics, OutLevel);
		ReadIntField(Obj, TEXT("maxLevel"), Path, SealId, Diagnostics, OutMaxLevel);
		if (OutLevel < 1 || OutLevel > OutMaxLevel)
		{
			AddDiagnostic(Diagnostics, Path, SealId, TEXT("level"), TEXT("当前等级必须位于 1..maxLevel"));
		}
		FString ScopeText;
		if (ReadStringField(Obj, TEXT("bindingScope"), Path, SealId, Diagnostics, ScopeText, false) && !TryParseScope(ScopeText, OutScope))
		{
			AddDiagnostic(Diagnostics, Path, SealId, TEXT("bindingScope"), FString::Printf(TEXT("未知绑定作用域 %s"), *ScopeText));
		}
		ParseStringArray(Obj, TEXT("applicableHeroIds"), Path, SealId, OutApplicable, Diagnostics);
		ParseStringArray(Obj, TEXT("excludedHeroIds"), Path, SealId, OutExcluded, Diagnostics);
		for (const FString& HeroId : OutApplicable)
		{
			if (!Heroes.Contains(HeroId))
			{
				AddDiagnostic(Diagnostics, Path, SealId, TEXT("applicableHeroIds"), FString::Printf(TEXT("未知英雄 %s"), *HeroId));
			}
			if (OutExcluded.Contains(HeroId))
			{
				AddDiagnostic(Diagnostics, Path, SealId, TEXT("heroScope"), FString::Printf(TEXT("英雄 %s 同时出现在白名单和黑名单"), *HeroId));
			}
		}
		for (const FString& HeroId : OutExcluded)
		{
			if (!Heroes.Contains(HeroId))
			{
				AddDiagnostic(Diagnostics, Path, SealId, TEXT("excludedHeroIds"), FString::Printf(TEXT("未知英雄 %s"), *HeroId));
			}
		}
		FString PolicyText;
		if (ReadStringField(Obj, TEXT("duplicatePolicy"), Path, SealId, Diagnostics, PolicyText, false)
			&& !TryParseDuplicatePolicy(PolicyText, OutDuplicatePolicy))
		{
			AddDiagnostic(Diagnostics, Path, SealId, TEXT("duplicatePolicy"), FString::Printf(TEXT("未知同名叠加策略 %s"), *PolicyText));
		}
	}

	void LoadMainSealDefinitions(
		const FString& MainSealsFullPath,
		const FString& LogicalPath,
		const FString& ExpectedContentVersion,
		const FString& ExpectedScope,
		const TMap<FString, FHeroKillHeroDefinition>& Heroes,
		const TMap<FString, FHeroKillSkillDefinition>& Skills,
		TMap<FString, FHeroKillMainSealDefinition>& OutMainSeals,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		TSharedPtr<FJsonObject> Root;
		if (!ReadSealHeader(MainSealsFullPath, LogicalPath, ExpectedContentVersion, ExpectedScope, Root, Diagnostics)) return;
		const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
		if (!ReadArrayField(Root, TEXT("mainSeals"), LogicalPath, TEXT("<root>"), Diagnostics, Entries, true)) return;
		TMap<FString, FHeroKillMainSealDefinition> Parsed;
		for (int32 Index = 0; Index < Entries->Num(); ++Index)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*Entries)[Index].IsValid() || !(*Entries)[Index]->TryGetObject(Obj) || Obj == nullptr)
			{
				AddDiagnostic(Diagnostics, LogicalPath, FString::Printf(TEXT("mainSeals[%d]"), Index), TEXT("mainSeals"), TEXT("主印条目必须是对象"));
				continue;
			}
			FHeroKillMainSealDefinition Seal;
			FString SealId;
			if (!ReadStringField(*Obj, TEXT("sealId"), LogicalPath, FString::Printf(TEXT("mainSeals[%d]"), Index), Diagnostics, SealId, false)) continue;
			if (Parsed.Contains(SealId)) { AddDiagnostic(Diagnostics, LogicalPath, SealId, TEXT("sealId"), TEXT("存在重复的主印 ID")); continue; }
			Seal.SealId = SealId;
			ReadStringField(*Obj, TEXT("name"), LogicalPath, SealId, Diagnostics, Seal.Name, false);
			ParseCommonFields(*Obj, LogicalPath, SealId, Heroes, Seal.Quality, Seal.Level, Seal.MaxLevel, Seal.BindingScope,
				Seal.ApplicableHeroIds, Seal.ExcludedHeroIds, Seal.DuplicatePolicy, Diagnostics);
			ReadStringField(*Obj, TEXT("exclusiveGroup"), LogicalPath, SealId, Diagnostics, Seal.ExclusiveGroup, true);
			ReadBoolField(*Obj, TEXT("enabled"), LogicalPath, SealId, Diagnostics, Seal.bEnabled);
			if ((*Obj)->HasField(TEXT("star")))
			{
				ReadIntField(*Obj, TEXT("star"), LogicalPath, SealId, Diagnostics, Seal.Star);
				if (Seal.Star < 1 || Seal.Star > 5)
				{
					AddDiagnostic(Diagnostics, LogicalPath, SealId, TEXT("star"), FString::Printf(TEXT("主印星级 %d 越界（合法范围 1..5）"), Seal.Star));
				}
			}
			if ((*Obj)->HasField(TEXT("bInnateExclusive")))
			{
				ReadBoolField(*Obj, TEXT("bInnateExclusive"), LogicalPath, SealId, Diagnostics, Seal.bInnateExclusive);
			}
			ParseStringArray(*Obj, TEXT("grantedSkillIds"), LogicalPath, SealId, Seal.GrantedSkillIds, Diagnostics);
			if (Seal.GrantedSkillIds.Num() == 0) AddDiagnostic(Diagnostics, LogicalPath, SealId, TEXT("grantedSkillIds"), TEXT("主印至少需要授予一个技能"));
			for (const FString& SkillId : Seal.GrantedSkillIds)
			{
				const FHeroKillSkillDefinition* Skill = Skills.Find(SkillId);
				if (Skill == nullptr) AddDiagnostic(Diagnostics, LogicalPath, SealId, TEXT("grantedSkillIds"), FString::Printf(TEXT("授予技能 %s 不存在"), *SkillId));
				else if (Skill->SourceCategory != EHeroKillSkillDefSource::MainSeal) AddDiagnostic(Diagnostics, LogicalPath, SealId, TEXT("grantedSkillIds"), FString::Printf(TEXT("技能 %s 来源不是 MainSeal"), *SkillId));
			}
			ParseLevelTable(*Obj, LogicalPath, SealId, Seal.Quality, Seal.MaxLevel, &Seal.GrantedSkillIds, Seal.Levels, Diagnostics);
			Parsed.Add(SealId, MoveTemp(Seal));
		}
		if (Diagnostics.Num() == 0) OutMainSeals = MoveTemp(Parsed);
	}

	static void ParseModifier(
		const TSharedPtr<FJsonObject>& Obj,
		const FString& Path,
		const FString& SealId,
		const TMap<FString, FHeroKillSkillDefinition>& Skills,
		const TSet<FString>& KnownHandlers,
		FHeroKillSealModifierDefinition& OutModifier,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		ReadStringField(Obj, TEXT("modifierId"), Path, SealId, Diagnostics, OutModifier.ModifierId, false);
		const FString EntryId = OutModifier.ModifierId.IsEmpty() ? SealId : OutModifier.ModifierId;
		FString ScopeText, KindText, OpText;
		if (ReadStringField(Obj, TEXT("scope"), Path, EntryId, Diagnostics, ScopeText, false) && !TryParseScope(ScopeText, OutModifier.Scope)) AddDiagnostic(Diagnostics, Path, EntryId, TEXT("scope"), TEXT("未知修正绑定作用域"));
		FString Target;
		if (ReadStringField(Obj, TEXT("target"), Path, EntryId, Diagnostics, Target, false))
		{
			if (Target.RemoveFromStart(TEXT("Tag:"), ESearchCase::CaseSensitive))
			{
				bool bKnown = false;
				for (const auto& Skill : Skills)
				{
					if (Skill.Value.Tags.Contains(Target)) { bKnown = true; break; }
				}
				if (!bKnown) AddDiagnostic(Diagnostics, Path, EntryId, TEXT("target"), FString::Printf(TEXT("目标技能标签 %s 不存在"), *Target));
				OutModifier.TargetSkillTag = MoveTemp(Target);
			}
			else
			{
				if (!Skills.Contains(Target)) AddDiagnostic(Diagnostics, Path, EntryId, TEXT("target"), FString::Printf(TEXT("目标技能 %s 不存在"), *Target));
				OutModifier.TargetSkillId = MoveTemp(Target);
			}
		}
		if (Obj->HasField(TEXT("mainSlotIndex"))
			&& ReadIntField(Obj, TEXT("mainSlotIndex"), Path, EntryId, Diagnostics, OutModifier.TargetMainSlotIndex)
			&& (OutModifier.Scope != EHeroKillSealBindingScope::OwnerMainSeal || OutModifier.TargetMainSlotIndex < 0))
		{
			AddDiagnostic(Diagnostics, Path, EntryId, TEXT("mainSlotIndex"), TEXT("仅 OwnerMainSeal 可指定非负主槽编号"));
		}
		const bool bKindRead = ReadStringField(Obj, TEXT("kind"), Path, EntryId, Diagnostics, KindText, false);
		const bool bKindValid = bKindRead && TryParseKind(KindText, OutModifier.Kind);
		if (bKindRead && !bKindValid) AddDiagnostic(Diagnostics, Path, EntryId, TEXT("kind"), TEXT("未知四类修正 kind"));
		ReadStringField(Obj, TEXT("parameter"), Path, EntryId, Diagnostics, OutModifier.Parameter, false);
		const bool bOpRead = ReadStringField(Obj, TEXT("op"), Path, EntryId, Diagnostics, OpText, false);
		const bool bOpValid = bOpRead && TryParseOp(OpText, OutModifier.Op);
		if (bOpRead && !bOpValid) AddDiagnostic(Diagnostics, Path, EntryId, TEXT("op"), TEXT("未知修正运算符"));
		if (!bKindValid || !bOpValid) return;
		if (!IsAllowedModifierOp(OutModifier.Kind, OutModifier.Op))
		{
			AddDiagnostic(Diagnostics, Path, EntryId, TEXT("op"), FString::Printf(TEXT("修正类型 %s 不允许使用运算符 %s"), *KindText, *OpText));
			return;
		}
		if (Obj->HasField(TEXT("priority"))) ReadIntField(Obj, TEXT("priority"), Path, EntryId, Diagnostics, OutModifier.Priority);
		const TSharedPtr<FJsonValue> Value = Obj->TryGetField(TEXT("value"));
		if (!Value.IsValid()) { AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value"), TEXT("修正 value 缺失")); return; }
		if (OutModifier.Kind == EHeroKillSealModifierKind::AppendedSubEffect)
		{
			const TSharedPtr<FJsonObject>* ValueObj = nullptr;
			if (Value->Type != EJson::Object || !Value->TryGetObject(ValueObj) || ValueObj == nullptr || !ValueObj->IsValid())
			{
				AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value"), TEXT("AppendedSubEffect 的 value 必须为对象"));
				return;
			}
			FHeroKillSealAppendedSubEffect SubEffect;
			if (ReadStringField(*ValueObj, TEXT("triggerTiming"), Path, EntryId, Diagnostics, SubEffect.TriggerTiming, false)
				&& FHeroKillSkillCapabilityQuery::IsReservedTestTiming(SubEffect.TriggerTiming))
			{
				AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value.triggerTiming"), FString::Printf(TEXT("追加子效果禁止使用测试保留时机 %s"), *SubEffect.TriggerTiming));
			}
			if ((*ValueObj)->HasField(TEXT("conditions")))
			{
				ParseStringArray(*ValueObj, TEXT("conditions"), Path, EntryId, SubEffect.ConditionIds, Diagnostics);
				for (const FString& Condition : SubEffect.ConditionIds) if (!IsKnownCondition(Condition)) AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value.conditions"), FString::Printf(TEXT("未知条件 %s"), *Condition));
			}
			ReadStringField(*ValueObj, TEXT("handlerId"), Path, EntryId, Diagnostics, SubEffect.Effect.HandlerId, false);
			if (!SubEffect.Effect.HandlerId.IsEmpty())
			{
				if (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(SubEffect.Effect.HandlerId))
				{
					AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value.handlerId"), FString::Printf(TEXT("追加子效果禁止引用测试保留处理器 %s"), *SubEffect.Effect.HandlerId));
				}
				else if (!KnownHandlers.Contains(SubEffect.Effect.HandlerId))
				{
					AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value.handlerId"), FString::Printf(TEXT("未知效果处理器 %s"), *SubEffect.Effect.HandlerId));
				}
			}
			const TSharedPtr<FJsonObject>* Params = nullptr;
			if (!(*ValueObj)->TryGetObjectField(TEXT("params"), Params) || Params == nullptr || !Params->IsValid()) AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value.params"), TEXT("追加子效果 params 必须为对象"));
			else ParseEffectParams(*Params, Path, EntryId, Diagnostics, SubEffect.Effect.Params);
			OutModifier.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
			OutModifier.Value.SubEffect = MoveTemp(SubEffect);
		}
		else if (OutModifier.Op == EHeroKillSealModifierOp::AppendCondition || OutModifier.Op == EHeroKillSealModifierOp::ReplaceCondition)
		{
			FString ConditionId;
			if (Value->Type != EJson::String || !Value->TryGetString(ConditionId) || ConditionId.IsEmpty())
			{
				AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value"), TEXT("条件修正的 value 必须为非空谓词 ID 字符串"));
			}
			else if (!IsKnownCondition(ConditionId))
			{
				AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value"), FString::Printf(TEXT("未知条件 %s"), *ConditionId));
			}
			else
			{
				OutModifier.Value.Type = FHeroKillSealModifierValue::EType::String;
				OutModifier.Value.StringValue = MoveTemp(ConditionId);
			}
		}
		else
		{
			int32 IntValue = 0;
			FString Reason;
			if (!TryExtractStrictInt32(Value, IntValue, Reason)) AddDiagnostic(Diagnostics, Path, EntryId, TEXT("value"), Reason);
			else OutModifier.Value = FHeroKillSealModifierValue::MakeInt(IntValue);
		}
	}

	void LoadSupportSealDefinitions(
		const FString& SupportSealsFullPath,
		const FString& LogicalPath,
		const FString& ExpectedContentVersion,
		const FString& ExpectedScope,
		const TMap<FString, FHeroKillHeroDefinition>& Heroes,
		const TMap<FString, FHeroKillSkillDefinition>& Skills,
		const TSet<FString>& KnownHandlers,
		TMap<FString, FHeroKillSupportSealDefinition>& OutSupportSeals,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		TSharedPtr<FJsonObject> Root;
		if (!ReadSealHeader(SupportSealsFullPath, LogicalPath, ExpectedContentVersion, ExpectedScope, Root, Diagnostics)) return;
		const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
		if (!ReadArrayField(Root, TEXT("supportSeals"), LogicalPath, TEXT("<root>"), Diagnostics, Entries, true)) return;
		TMap<FString, FHeroKillSupportSealDefinition> Parsed;
		for (int32 Index = 0; Index < Entries->Num(); ++Index)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*Entries)[Index].IsValid() || !(*Entries)[Index]->TryGetObject(Obj) || Obj == nullptr) { AddDiagnostic(Diagnostics, LogicalPath, FString::Printf(TEXT("supportSeals[%d]"), Index), TEXT("supportSeals"), TEXT("辅印条目必须是对象")); continue; }
			FHeroKillSupportSealDefinition Seal;
			FString SealId;
			if (!ReadStringField(*Obj, TEXT("sealId"), LogicalPath, FString::Printf(TEXT("supportSeals[%d]"), Index), Diagnostics, SealId, false)) continue;
			if (Parsed.Contains(SealId)) { AddDiagnostic(Diagnostics, LogicalPath, SealId, TEXT("sealId"), TEXT("存在重复的辅印 ID")); continue; }
			Seal.SealId = SealId;
			ReadStringField(*Obj, TEXT("name"), LogicalPath, SealId, Diagnostics, Seal.Name, false);
			ParseCommonFields(*Obj, LogicalPath, SealId, Heroes, Seal.Quality, Seal.Level, Seal.MaxLevel, Seal.BindingScope,
				Seal.ApplicableHeroIds, Seal.ExcludedHeroIds, Seal.DuplicatePolicy, Diagnostics);
			ReadStringField(*Obj, TEXT("exclusiveGroup"), LogicalPath, SealId, Diagnostics, Seal.ExclusiveGroup, true);
			ReadBoolField(*Obj, TEXT("enabled"), LogicalPath, SealId, Diagnostics, Seal.bEnabled);
			if ((*Obj)->HasField(TEXT("star")))
			{
				ReadIntField(*Obj, TEXT("star"), LogicalPath, SealId, Diagnostics, Seal.Star);
				if (Seal.Star < 1 || Seal.Star > 5)
				{
					AddDiagnostic(Diagnostics, LogicalPath, SealId, TEXT("star"), FString::Printf(TEXT("辅印星级 %d 越界（合法范围 1..5）"), Seal.Star));
				}
			}
			if ((*Obj)->HasField(TEXT("supportGroupId")))
			{
				ReadStringField(*Obj, TEXT("supportGroupId"), LogicalPath, SealId, Diagnostics, Seal.SupportGroupId, true);
			}
			ParseLevelTable(*Obj, LogicalPath, SealId, Seal.Quality, Seal.MaxLevel, nullptr, Seal.Levels, Diagnostics);
			const TArray<TSharedPtr<FJsonValue>>* Modifiers = nullptr;
			if (ReadArrayField(*Obj, TEXT("modifiers"), LogicalPath, SealId, Diagnostics, Modifiers, true))
			{
				TSet<FString> ModifierIds;
				for (int32 ModifierIndex = 0; ModifierIndex < Modifiers->Num(); ++ModifierIndex)
				{
					const TSharedPtr<FJsonObject>* ModifierObj = nullptr;
					if (!(*Modifiers)[ModifierIndex].IsValid() || !(*Modifiers)[ModifierIndex]->TryGetObject(ModifierObj) || ModifierObj == nullptr) { AddDiagnostic(Diagnostics, LogicalPath, SealId, TEXT("modifiers"), TEXT("修正条目必须是对象")); continue; }
					FHeroKillSealModifierDefinition Modifier;
					ParseModifier(*ModifierObj, LogicalPath, SealId, Skills, KnownHandlers, Modifier, Diagnostics);
					if (!Modifier.ModifierId.IsEmpty() && ModifierIds.Contains(Modifier.ModifierId)) AddDiagnostic(Diagnostics, LogicalPath, SealId, TEXT("modifierId"), FString::Printf(TEXT("存在重复修正 ID %s"), *Modifier.ModifierId));
					if (!Modifier.ModifierId.IsEmpty()) ModifierIds.Add(Modifier.ModifierId);
					Seal.Modifiers.Add(MoveTemp(Modifier));
				}
			}
			Parsed.Add(SealId, MoveTemp(Seal));
		}
		if (Diagnostics.Num() == 0) OutSupportSeals = MoveTemp(Parsed);
	}
}
