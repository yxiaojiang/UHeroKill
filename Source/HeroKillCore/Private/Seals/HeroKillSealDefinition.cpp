// 版权与工程归属：HeroKill
// 职责：实现主辅印品质等级表的固定解析与范围查询。
// 依赖：HeroKillSealDefinition.h 与 UE Core。
// 生命周期边界：纯函数，无全局可变状态。

#include "Seals/HeroKillSealDefinition.h"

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
