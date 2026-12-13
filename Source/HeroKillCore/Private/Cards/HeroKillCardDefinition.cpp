// 版权与工程归属：HeroKill
// 职责：实现卡牌效果参数值容器、效果引用及卡牌静态定义结构体的自检逻辑。
// 依赖：HeroKillCardDefinition.h（UE Core）。
// 生命周期边界：纯 C++ 同步校验，无状态副作用、无 UObject 分配。

#include "Cards/HeroKillCardDefinition.h"

FHeroKillEffectParamValue FHeroKillEffectParamValue::MakeInt(int32 InValue)
{
	FHeroKillEffectParamValue Result;
	Result.Type = EHeroKillEffectParamType::Int;
	Result.IntValue = InValue;
	return Result;
}

FHeroKillEffectParamValue FHeroKillEffectParamValue::MakeString(FString InValue)
{
	FHeroKillEffectParamValue Result;
	Result.Type = EHeroKillEffectParamType::String;
	Result.StringValue = MoveTemp(InValue);
	return Result;
}

FHeroKillEffectParamValue FHeroKillEffectParamValue::MakeBool(bool bInValue)
{
	FHeroKillEffectParamValue Result;
	Result.Type = EHeroKillEffectParamType::Bool;
	Result.bBoolValue = bInValue;
	return Result;
}

bool FHeroKillEffectParamValue::TryGetInt(int32& OutValue) const
{
	if (Type != EHeroKillEffectParamType::Int)
	{
		return false;
	}
	OutValue = IntValue;
	return true;
}

bool FHeroKillEffectParamValue::TryGetString(FString& OutValue) const
{
	if (Type != EHeroKillEffectParamType::String)
	{
		return false;
	}
	OutValue = StringValue;
	return true;
}

bool FHeroKillEffectParamValue::TryGetBool(bool& OutValue) const
{
	if (Type != EHeroKillEffectParamType::Bool)
	{
		return false;
	}
	OutValue = bBoolValue;
	return true;
}

bool FHeroKillEffectSpec::Validate(FString& OutError) const
{
	if (HandlerId.IsEmpty())
	{
		OutError = TEXT("效果定义缺少必填字段 HandlerId");
		return false;
	}

	for (const TPair<FString, FHeroKillEffectParamValue>& Pair : Params)
	{
		if (Pair.Key.IsEmpty())
		{
			OutError = FString::Printf(TEXT("效果 %s 的参数表包含空参数名"), *HandlerId);
			return false;
		}
		if (Pair.Value.GetType() == EHeroKillEffectParamType::None)
		{
			OutError = FString::Printf(TEXT("效果 %s 的参数 %s 未设置有效值类型"), *HandlerId, *Pair.Key);
			return false;
		}
	}

	return true;
}

bool FHeroKillCardDefinition::Validate(FString& OutError) const
{
	if (CardId.IsEmpty())
	{
		OutError = TEXT("卡牌定义缺少必填字段 CardId");
		return false;
	}
	if (Name.IsEmpty())
	{
		OutError = FString::Printf(TEXT("卡牌 %s 缺少必填字段 Name"), *CardId);
		return false;
	}
	if (SubCategory.IsEmpty())
	{
		OutError = FString::Printf(TEXT("卡牌 %s 缺少必填字段 SubCategory"), *CardId);
		return false;
	}
	if (Timing.IsEmpty())
	{
		OutError = FString::Printf(TEXT("卡牌 %s 缺少必填字段 Timing"), *CardId);
		return false;
	}
	if (MinTargets < 0)
	{
		OutError = FString::Printf(TEXT("卡牌 %s 的 MinTargets(%d) 不得小于 0"), *CardId, MinTargets);
		return false;
	}
	if (MaxTargets < MinTargets)
	{
		OutError = FString::Printf(TEXT("卡牌 %s 的 MaxTargets(%d) 不得小于 MinTargets(%d)"), *CardId, MaxTargets, MinTargets);
		return false;
	}
	if (BaseDistance < 0)
	{
		OutError = FString::Printf(TEXT("卡牌 %s 的 BaseDistance(%d) 不得小于 0"), *CardId, BaseDistance);
		return false;
	}
	if (LimitPerTurn < 0)
	{
		OutError = FString::Printf(TEXT("卡牌 %s 的 LimitPerTurn(%d) 不得小于 0"), *CardId, LimitPerTurn);
		return false;
	}
	for (int32 RespIdx = 0; RespIdx < ResponseCardIds.Num(); ++RespIdx)
	{
		if (ResponseCardIds[RespIdx].IsEmpty())
		{
			OutError = FString::Printf(TEXT("卡牌 %s 的 ResponseCardIds[%d] 不得为空"), *CardId, RespIdx);
			return false;
		}
	}
	if (Effects.Num() == 0)
	{
		OutError = FString::Printf(TEXT("卡牌 %s 至少应包含一条效果定义（Effects 为空）"), *CardId);
		return false;
	}
	for (int32 EffIdx = 0; EffIdx < Effects.Num(); ++EffIdx)
	{
		FString EffErr;
		if (!Effects[EffIdx].Validate(EffErr))
		{
			OutError = FString::Printf(TEXT("卡牌 %s.Effects[%d] 非法：%s"), *CardId, EffIdx, *EffErr);
			return false;
		}
	}

	return true;
}

bool FHeroKillCardDefinition::TryParseCategory(const FString& CategoryText, EHeroKillCardCategory& OutCategory)
{
	if (CategoryText.Equals(TEXT("Basic"), ESearchCase::CaseSensitive))
	{
		OutCategory = EHeroKillCardCategory::Basic;
		return true;
	}
	if (CategoryText.Equals(TEXT("Trick"), ESearchCase::CaseSensitive))
	{
		OutCategory = EHeroKillCardCategory::Trick;
		return true;
	}
	if (CategoryText.Equals(TEXT("Equipment"), ESearchCase::CaseSensitive))
	{
		OutCategory = EHeroKillCardCategory::Equipment;
		return true;
	}
	return false;
}
