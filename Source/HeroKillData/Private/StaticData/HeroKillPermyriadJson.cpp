// 版权与工程归属：HeroKill
// 职责：读取可选万分比字段。数字必须是 JSON 整数文本，范围交给 Core 校验。
// 依赖：HeroKillPermyriadJson.h、Json、HeroKillPermyriad.h。
// 生命周期边界：解析失败不修改输出技能数。

#include "StaticData/HeroKillPermyriadJson.h"

#include "Dom/JsonObject.h"
#include "Probability/HeroKillPermyriad.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace HeroKillPermyriadJsonInternal
{
	bool TryParseObject(const FString& JsonText, TSharedPtr<FJsonObject>& OutObject, FString& OutError)
	{
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (!FJsonSerializer::Deserialize(Reader, OutObject) || !OutObject.IsValid())
		{
			OutError = TEXT("万分比配置不是 JSON 对象");
			return false;
		}
		return true;
	}

	bool TryReadOptional(const FJsonObject& Object, const TCHAR* FieldName, FString& OutError)
	{
		const TSharedPtr<FJsonValue> Value = Object.TryGetField(FieldName);
		if (!Value.IsValid())
		{
			return true;
		}
		FString Raw;
		if (Value->Type != EJson::Number || !Value->TryGetString(Raw))
		{
			OutError = FString::Printf(TEXT("%s 必须是整数"), FieldName);
			return false;
		}
		if (Raw.Contains(TEXT(".")) || Raw.Contains(TEXT("e")) || Raw.Contains(TEXT("E")))
		{
			OutError = FString::Printf(TEXT("%s 不能是小数"), FieldName);
			return false;
		}
		int32 Parsed = 0;
		if (!LexTryParseString(Parsed, *Raw))
		{
			OutError = FString::Printf(TEXT("%s 不是可读取的整数"), FieldName);
			return false;
		}
		return FHeroKillPermyriad::TryAccept(Parsed, OutError);
	}

	bool TryReadObjectFields(const FJsonObject& Object, FString& OutError)
	{
		return TryReadOptional(Object, TEXT("baseProbBp"), OutError)
			&& TryReadOptional(Object, TEXT("minProbBp"), OutError)
			&& TryReadOptional(Object, TEXT("maxProbBp"), OutError)
			&& TryReadOptional(Object, TEXT("overrideProbBp"), OutError);
	}
}

bool FHeroKillPermyriadJson::TryValidateObject(const FString& JsonText, FString& OutError)
{
	TSharedPtr<FJsonObject> Object;
	if (!HeroKillPermyriadJsonInternal::TryParseObject(JsonText, Object, OutError))
	{
		return false;
	}
	return HeroKillPermyriadJsonInternal::TryReadObjectFields(*Object, OutError);
}

bool FHeroKillPermyriadJson::TryValidateSkillList(const FString& JsonText, int32& OutSkillCount, FString& OutError)
{
	OutSkillCount = 0;
	TSharedPtr<FJsonObject> Root;
	if (!HeroKillPermyriadJsonInternal::TryParseObject(JsonText, Root, OutError))
	{
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Skills = nullptr;
	if (!Root->TryGetArrayField(TEXT("skills"), Skills) || Skills == nullptr)
	{
		OutError = TEXT("技能清单缺少 skills 数组");
		return false;
	}
	for (const TSharedPtr<FJsonValue>& SkillValue : *Skills)
	{
		const TSharedPtr<FJsonObject>* Skill = nullptr;
		if (!SkillValue.IsValid() || !SkillValue->TryGetObject(Skill) || Skill == nullptr || !Skill->IsValid())
		{
			OutError = TEXT("技能条目必须是对象");
			return false;
		}
		if (!HeroKillPermyriadJsonInternal::TryReadObjectFields(**Skill, OutError))
		{
			return false;
		}
		OutSkillCount += 1;
	}
	OutError.Reset();
	return true;
}
