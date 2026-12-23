// 版权与工程归属：HeroKill
// 职责：实现 FHeroKillSkillCapabilityQuery 中立只读能力查询与安全命名校验。
// 依赖：HeroKillSkillCapabilityQuery.h 与 UE Core。
// 生命周期边界：纯只读无状态函数，零副作用、零 UObject、零 I/O。

#include "Skills/HeroKillSkillCapabilityQuery.h"

bool FHeroKillSkillCapabilityQuery::DoesEffectConsumeNumericParam(
	TFunctionRef<const FHeroKillCardDefinition*(const FString&)> FindCardById,
	const FHeroKillEffectSpec& Effect,
	const FString& ParamName)
{
	if (Effect.HandlerId == TEXT("EFF_DRAW_CARDS") && ParamName == TEXT("DrawCount"))
	{
		return true;
	}
	if (Effect.HandlerId == TEXT("EFF_HEAL_HP") && ParamName == TEXT("Heal"))
	{
		return true;
	}
	if (Effect.HandlerId == TEXT("EFF_MODIFY_DAMAGE") && ParamName == TEXT("DamageDelta"))
	{
		return true;
	}
	// 距离/射程修正仅在转化牌定义存在且首效果为造成伤害时真实生效，严禁降级为普通 handler 白名单。
	if (Effect.HandlerId == TEXT("EFF_VIRTUAL_CARD_CONVERT")
		&& (ParamName == TEXT("Distance") || ParamName == TEXT("AttackRange")))
	{
		FString VirtualId;
		const FHeroKillEffectParamValue* IdParam = Effect.Params.Find(TEXT("VirtualCardId"));
		const FHeroKillCardDefinition* CardDef = (IdParam != nullptr && IdParam->TryGetString(VirtualId))
			? FindCardById(VirtualId)
			: nullptr;
		if (CardDef != nullptr && !CardDef->Effects.IsEmpty() && CardDef->Effects[0].HandlerId == TEXT("EFF_DEAL_DAMAGE"))
		{
			return true;
		}
	}
	return false;
}

bool FHeroKillSkillCapabilityQuery::DoesEffectConsumeNumericParamForCards(
	const TMap<FString, FHeroKillCardDefinition>* CardsById,
	const FHeroKillEffectSpec& Effect,
	const FString& ParamName)
{
	return DoesEffectConsumeNumericParam(
		[CardsById](const FString& CardId) -> const FHeroKillCardDefinition*
		{
			return (CardsById != nullptr) ? CardsById->Find(CardId) : nullptr;
		},
		Effect,
		ParamName);
}

bool FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(
	const TMap<FString, FHeroKillCardDefinition>* CardsById,
	const FHeroKillSkillDefinition& Def,
	const FString& ParamName)
{
	if (ParamName == TEXT("TargetCount"))
	{
		return Def.TargetRule != TEXT("None");
	}
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		if (DoesEffectConsumeNumericParamForCards(CardsById, Effect, ParamName))
		{
			return true;
		}
	}
	return false;
}

bool FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(const FString& HandlerId)
{
	const FString Trimmed = HandlerId.TrimStartAndEnd();
	return Trimmed.StartsWith(TEXT("EFF_TEST_"), ESearchCase::IgnoreCase)
		|| Trimmed.StartsWith(TEXT("TEST_"), ESearchCase::IgnoreCase)
		|| Trimmed.StartsWith(TEXT("PILOT_TEST_"), ESearchCase::IgnoreCase);
}

bool FHeroKillSkillCapabilityQuery::IsReservedTestTiming(const FString& Timing)
{
	const FString Trimmed = Timing.TrimStartAndEnd();
	return Trimmed.StartsWith(TEXT("TEST_"), ESearchCase::IgnoreCase)
		|| Trimmed.StartsWith(TEXT("TIMING_TEST_"), ESearchCase::IgnoreCase)
		|| Trimmed.StartsWith(TEXT("ON_TEST_"), ESearchCase::IgnoreCase);
}

bool FHeroKillSkillCapabilityQuery::ValidateTriggerTimingTerminalConstraint(
	const FHeroKillSkillDefinition& Def,
	FString& OutError)
{
	OutError.Reset();
	int32 TriggerTimingCount = 0;
	const int32 EffectCount = Def.Effects.Num();
	for (int32 Index = 0; Index < EffectCount; ++Index)
	{
		if (Def.Effects[Index].HandlerId != TEXT("EFF_TRIGGER_TIMING"))
		{
			continue;
		}
		++TriggerTimingCount;
		if (TriggerTimingCount > 1)
		{
			OutError = FString::Printf(
				TEXT("技能 %s 禁止重复串联多个 EFF_TRIGGER_TIMING 效果。"),
				*Def.SkillId);
			return false;
		}
		if (Index != EffectCount - 1)
		{
			OutError = FString::Printf(
				TEXT("技能 %s 的 EFF_TRIGGER_TIMING 必须位于效果列表末项（当前索引 %d/%d）。"),
				*Def.SkillId,
				Index,
				EffectCount);
			return false;
		}
	}
	return true;
}
