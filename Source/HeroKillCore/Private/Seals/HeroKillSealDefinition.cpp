// 版权与工程归属：HeroKill
// 职责：实现主辅印品质等级表的固定解析、范围查询与定义查表。
// 依赖：HeroKillSealDefinition.h 与 UE Core。
// 生命周期边界：纯函数，无全局可变状态。

#include "Seals/HeroKillSealDefinition.h"

namespace
{
	bool TryFindSealLevel(
		int32 RequestedLevel,
		int32 MaxLevel,
		const TArray<FHeroKillSealLevelDefinition>& Levels,
		const FHeroKillSealLevelDefinition*& OutDefinition,
		FString& OutReason)
	{
		OutDefinition = nullptr;
		if (RequestedLevel < 1 || RequestedLevel > MaxLevel)
		{
			OutReason = FString::Printf(TEXT("等级 %d 不在合法范围 1..%d 内"), RequestedLevel, MaxLevel);
			return false;
		}

		// 值模型也可直接构造，按实际等级匹配可安全处理未排序或不完整的表。
		OutDefinition = Levels.FindByPredicate([RequestedLevel](const FHeroKillSealLevelDefinition& Definition)
		{
			return Definition.Level == RequestedLevel;
		});
		if (OutDefinition == nullptr)
		{
			OutReason = FString::Printf(TEXT("等级表缺少等级 %d"), RequestedLevel);
			return false;
		}

		OutReason.Reset();
		return true;
	}
}

bool FHeroKillMainSealDefinition::TryGetLevelDefinition(
	int32 RequestedLevel, const FHeroKillSealLevelDefinition*& OutDefinition, FString& OutReason) const
{
	return TryFindSealLevel(RequestedLevel, MaxLevel, Levels, OutDefinition, OutReason);
}

bool FHeroKillSupportSealDefinition::TryGetLevelDefinition(
	int32 RequestedLevel, const FHeroKillSealLevelDefinition*& OutDefinition, FString& OutReason) const
{
	return TryFindSealLevel(RequestedLevel, MaxLevel, Levels, OutDefinition, OutReason);
}

bool FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp(int32 Star, int32 Level, int32& OutBp, FString& OutReason)
{
	OutBp = 0;
	int32 BaseBp = 0;
	switch (Star)
	{
	case 1: BaseBp = 500; break;
	case 2: BaseBp = 1000; break;
	case 3: BaseBp = 1500; break;
	case 4: BaseBp = 2000; break;
	case 5: BaseBp = 3000; break;
	default:
		OutReason = FString::Printf(TEXT("正式辅印星级 %d 越界，合法范围为 1..5"), Star);
		return false;
	}
	if (Level < 1 || Level > 50)
	{
		OutReason = FString::Printf(TEXT("正式辅印等级 %d 越界，合法范围为 1..50"), Level);
		return false;
	}
	OutBp = BaseBp + (Level - 1) * 100;
	OutReason.Reset();
	return true;
}

bool FHeroKillSealQualityTable::TryParse(const FString& Text, EHeroKillSealQuality& OutQuality)
{
	if (Text == TEXT("Common")) { OutQuality = EHeroKillSealQuality::Common; return true; }
	if (Text == TEXT("Rare")) { OutQuality = EHeroKillSealQuality::Rare; return true; }
	if (Text == TEXT("Epic")) { OutQuality = EHeroKillSealQuality::Epic; return true; }
	if (Text == TEXT("Legendary")) { OutQuality = EHeroKillSealQuality::Legendary; return true; }
	return false;
}

bool FHeroKillSealQualityTable::TryGetRange(EHeroKillSealQuality Quality, int32& OutMinLevel, int32& OutMaxLevel)
{
	OutMinLevel = 1;
	switch (Quality)
	{
	case EHeroKillSealQuality::Common: OutMaxLevel = 3; return true;
	case EHeroKillSealQuality::Rare: OutMaxLevel = 5; return true;
	case EHeroKillSealQuality::Epic: OutMaxLevel = 7; return true;
	case EHeroKillSealQuality::Legendary: OutMaxLevel = 10; return true;
	default: OutMaxLevel = 0; return false;
	}
}

FString FHeroKillSealQualityTable::ToString(EHeroKillSealQuality Quality)
{
	switch (Quality)
	{
	case EHeroKillSealQuality::Common: return TEXT("Common");
	case EHeroKillSealQuality::Rare: return TEXT("Rare");
	case EHeroKillSealQuality::Epic: return TEXT("Epic");
	case EHeroKillSealQuality::Legendary: return TEXT("Legendary");
	default: return TEXT("Unknown");
	}
}
