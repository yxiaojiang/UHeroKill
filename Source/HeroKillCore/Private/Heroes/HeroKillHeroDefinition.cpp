// 版权与工程归属：HeroKill
// 职责：实现英雄定义的数值与技能 ID 格式校验。
// 依赖：HeroKillHeroDefinition.h。
// 生命周期边界：无状态函数，不修改除输出错误串以外的对象。

#include "Heroes/HeroKillHeroDefinition.h"

namespace HeroKillHeroInternal
{
	/**
	 * 技能稳定 ID 只允许字母、数字和下划线。
	 * 空串、空白和标点不能当作技能引用，否则后面的事件绑定无法稳定匹配。
	 */
	bool IsStableSkillId(const FString& SkillId)
	{
		if (SkillId.IsEmpty())
		{
			return false;
		}
		for (const TCHAR Char : SkillId)
		{
			const bool bDigit = Char >= TEXT('0') && Char <= TEXT('9');
			const bool bUpper = Char >= TEXT('A') && Char <= TEXT('Z');
			const bool bLower = Char >= TEXT('a') && Char <= TEXT('z');
			if (!bDigit && !bUpper && !bLower && Char != TEXT('_'))
			{
				return false;
			}
		}
		return true;
	}
}

bool FHeroKillHeroDefinition::Validate(FString& OutError) const
{
	if (HeroId.IsEmpty())
	{
		OutError = TEXT("英雄 ID 不得为空");
		return false;
	}
	if (Name.IsEmpty())
	{
		OutError = TEXT("英雄名称不得为空");
		return false;
	}
	if (MaxHp <= 0)
	{
		OutError = FString::Printf(TEXT("英雄 %s 的体力上限必须大于 0"), *HeroId);
		return false;
	}
	if (InitialHp < 1 || InitialHp > MaxHp)
	{
		OutError = FString::Printf(TEXT("英雄 %s 的初始体力必须落在 1 到体力上限之间"), *HeroId);
		return false;
	}
	if (MainSealSlotCount < 0 || SupportSealSlotCount < 0)
	{
		OutError = FString::Printf(TEXT("英雄 %s 的印槽数量不得为负数"), *HeroId);
		return false;
	}

	TSet<FString> SeenSkills;
	for (int32 Index = 0; Index < InnateSkillIds.Num(); ++Index)
	{
		const FString& SkillId = InnateSkillIds[Index];
		if (!HeroKillHeroInternal::IsStableSkillId(SkillId))
		{
			OutError = FString::Printf(TEXT("英雄 %s 的第 %d 个自带技能 ID 格式非法"), *HeroId, Index);
			return false;
		}
		bool bDuplicate = false;
		SeenSkills.Add(SkillId, &bDuplicate);
		if (bDuplicate)
		{
			OutError = FString::Printf(TEXT("英雄 %s 的自带技能 %s 重复"), *HeroId, *SkillId);
			return false;
		}
	}

	OutError.Reset();
	return true;
}

bool FHeroKillHeroDefinition::GetOfficialSealSlotsForStar(int32 Star, int32& OutMainSlots, int32& OutSupportSlots)
{
	switch (Star)
	{
	case 1: OutMainSlots = 0; OutSupportSlots = 0; return true;
	case 2: OutMainSlots = 0; OutSupportSlots = 1; return true;
	case 3: OutMainSlots = 1; OutSupportSlots = 1; return true;
	case 4: OutMainSlots = 1; OutSupportSlots = 2; return true;
	case 5: OutMainSlots = 2; OutSupportSlots = 2; return true;
	default:
		OutMainSlots = 0;
		OutSupportSlots = 0;
		return false;
	}
}
