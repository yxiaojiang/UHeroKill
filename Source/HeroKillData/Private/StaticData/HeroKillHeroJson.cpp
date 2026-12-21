// 版权与工程归属：HeroKill
// 职责：把英雄 JSON 解析进只读快照。必填字段沿用冻结 Schema，阵营、印槽和资源路径缺省时不失败。
// 依赖：与规则加载器相同的严格整数和诊断函数，以及 HeroKillCore 的英雄定义校验。
// 生命周期边界：无状态解析。诊断非空时调用方不得发布快照。

#include "StaticData/HeroKillGameDataLoader.h"

#include "Dom/JsonObject.h"
#include "Heroes/HeroKillHeroDefinition.h"
#include "Serialization/JsonSerializer.h"

namespace HeroKillDataLoaderInternal
{
	void AddDiagnostic(
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		const FString& FilePath,
		const FString& EntryId,
		const FString& FieldName,
		const FString& Reason);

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

	bool LoadAndValidateJsonFile(
		const FString& FullPath,
		const FString& LogicalFilePath,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		TSharedPtr<FJsonObject>& OutRoot,
		int32& OutFormatVersion,
		FString& OutContentVersion,
		FString& OutDataScope);

	/**
	 * 可选整数字段。文件没写时保留缺省值，写了就必须是严格整数。
	 * 这样旧演示英雄不必补印槽字段。
	 */
	bool ReadOptionalIntField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		int32& InOutValue)
	{
		if (!Obj.IsValid() || !Obj->HasField(FieldName))
		{
			return true;
		}
		return ReadIntField(Obj, FieldName, FilePath, EntryId, OutDiagnostics, InOutValue);
	}

	bool ReadOptionalStringField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		FString& InOutValue)
	{
		if (!Obj.IsValid() || !Obj->HasField(FieldName))
		{
			return true;
		}
		return ReadStringField(Obj, FieldName, FilePath, EntryId, OutDiagnostics, InOutValue, true);
	}

	void LoadHeroDefinitions(
		const FString& HeroesFullPath,
		const FString& LogicalPath,
		const FString& ExpectedContentVersion,
		const FString& ExpectedScope,
		TMap<FString, FHeroKillHeroDefinition>& OutHeroes,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		TSharedPtr<FJsonObject> Root;
		int32 FormatVersion = 0;
		FString ContentVersion;
		FString DataScope;
		if (!LoadAndValidateJsonFile(HeroesFullPath, LogicalPath, Diagnostics, Root, FormatVersion, ContentVersion, DataScope))
		{
			return;
		}

		if (!ContentVersion.Equals(ExpectedContentVersion, ESearchCase::CaseSensitive))
		{
			AddDiagnostic(
				Diagnostics,
				LogicalPath,
				TEXT("<root>"),
				TEXT("contentVersion"),
				FString::Printf(TEXT("批次内容版本不一致：英雄文件为 %s，与规则文件 %s 不匹配"), *ContentVersion, *ExpectedContentVersion));
		}
		if (!DataScope.Equals(ExpectedScope, ESearchCase::CaseSensitive))
		{
			AddDiagnostic(
				Diagnostics,
				LogicalPath,
				TEXT("<root>"),
				TEXT("dataScope"),
				FString::Printf(TEXT("批次数据作用域不一致：英雄文件为 %s，与规则文件 %s 不匹配"), *DataScope, *ExpectedScope));
		}

		const TArray<TSharedPtr<FJsonValue>>* HeroesArray = nullptr;
		if (!ReadArrayField(Root, TEXT("heroes"), LogicalPath, TEXT("<root>"), Diagnostics, HeroesArray, true))
		{
			return;
		}

		for (int32 Index = 0; Index < HeroesArray->Num(); ++Index)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*HeroesArray)[Index].IsValid() || (*HeroesArray)[Index]->Type != EJson::Object || !(*HeroesArray)[Index]->TryGetObject(Obj) || Obj == nullptr)
			{
				AddDiagnostic(Diagnostics, LogicalPath, FString::Printf(TEXT("heroes[%d]"), Index), TEXT("heroes"), TEXT("英雄条目必须是对象"));
				continue;
			}

			FHeroKillHeroDefinition Hero;
			const FString EntryTag = FString::Printf(TEXT("heroes[%d]"), Index);
			ReadStringField(*Obj, TEXT("heroId"), LogicalPath, EntryTag, Diagnostics, Hero.HeroId, false);
			const FString EntryId = Hero.HeroId.IsEmpty() ? EntryTag : Hero.HeroId;
			if (!Hero.HeroId.IsEmpty() && OutHeroes.Contains(Hero.HeroId))
			{
				AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("heroId"), TEXT("英雄 ID 重复"));
			}

			ReadStringField(*Obj, TEXT("name"), LogicalPath, EntryId, Diagnostics, Hero.Name, false);
			ReadIntField(*Obj, TEXT("maxHp"), LogicalPath, EntryId, Diagnostics, Hero.MaxHp);
			ReadIntField(*Obj, TEXT("initialHp"), LogicalPath, EntryId, Diagnostics, Hero.InitialHp);
			ReadBoolField(*Obj, TEXT("enabled"), LogicalPath, EntryId, Diagnostics, Hero.bEnabled);

			// 冻结文件没有这些字段。缺省保持模型初值，只有写出来才覆盖。
			ReadOptionalStringField(*Obj, TEXT("faction"), LogicalPath, EntryId, Diagnostics, Hero.Faction);
			FString GenderText;
			if (ReadOptionalStringField(*Obj, TEXT("gender"), LogicalPath, EntryId, Diagnostics, GenderText) && !GenderText.IsEmpty())
			{
				if (GenderText.Equals(TEXT("Male"), ESearchCase::IgnoreCase) || GenderText == TEXT("男"))
				{
					Hero.Gender = EHeroKillGender::Male;
				}
				else if (GenderText.Equals(TEXT("Female"), ESearchCase::IgnoreCase) || GenderText == TEXT("女"))
				{
					Hero.Gender = EHeroKillGender::Female;
				}
				else if (GenderText.Equals(TEXT("Unspecified"), ESearchCase::IgnoreCase))
				{
					Hero.Gender = EHeroKillGender::Unspecified;
				}
				else
				{
					AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("gender"), FString::Printf(TEXT("未知英雄性别标识 %s"), *GenderText));
				}
			}
			ReadOptionalIntField(*Obj, TEXT("mainSealSlotCount"), LogicalPath, EntryId, Diagnostics, Hero.MainSealSlotCount);
			ReadOptionalIntField(*Obj, TEXT("supportSealSlotCount"), LogicalPath, EntryId, Diagnostics, Hero.SupportSealSlotCount);
			ReadOptionalStringField(*Obj, TEXT("resourcePath"), LogicalPath, EntryId, Diagnostics, Hero.ResourcePath);

			const TArray<TSharedPtr<FJsonValue>>* SkillArray = nullptr;
			if (ReadArrayField(*Obj, TEXT("innateSkillIds"), LogicalPath, EntryId, Diagnostics, SkillArray, false))
			{
				for (int32 SkillIndex = 0; SkillIndex < SkillArray->Num(); ++SkillIndex)
				{
					FString SkillId;
					const TSharedPtr<FJsonValue>& SkillValue = (*SkillArray)[SkillIndex];
					if (!SkillValue.IsValid() || SkillValue->Type != EJson::String || !SkillValue->TryGetString(SkillId))
					{
						AddDiagnostic(
							Diagnostics,
							LogicalPath,
							EntryId,
							TEXT("innateSkillIds"),
							FString::Printf(TEXT("第 %d 个自带技能必须是字符串"), SkillIndex));
						continue;
					}
					Hero.InnateSkillIds.Add(MoveTemp(SkillId));
				}
			}

			FString CoreError;
			if (!Hero.HeroId.IsEmpty() && !Hero.Validate(CoreError))
			{
				const TCHAR* FieldName = TEXT("<hero>");
				if (CoreError.Contains(TEXT("体力上限")))
				{
					FieldName = TEXT("maxHp");
				}
				else if (CoreError.Contains(TEXT("初始体力")))
				{
					FieldName = TEXT("initialHp");
				}
				else if (CoreError.Contains(TEXT("印槽")))
				{
					FieldName = (Hero.SupportSealSlotCount < 0 && Hero.MainSealSlotCount >= 0)
						? TEXT("supportSealSlotCount")
						: TEXT("mainSealSlotCount");
				}
				else if (CoreError.Contains(TEXT("技能")))
				{
					FieldName = TEXT("innateSkillIds");
				}
				AddDiagnostic(Diagnostics, LogicalPath, EntryId, FieldName, CoreError);
			}

			if (!Hero.HeroId.IsEmpty() && !OutHeroes.Contains(Hero.HeroId))
			{
				OutHeroes.Add(Hero.HeroId, MoveTemp(Hero));
			}
		}
	}
}
