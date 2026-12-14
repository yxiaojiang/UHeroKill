// 版权与工程归属：HeroKill
// 职责：实现技能效果可执行性预检、费用牌只读校验、目标/分支参数解析与判定后效果落地。
// 依赖：HeroKillSkillEffects.h、HeroKillBattle.h、HeroKillCardAttributes.h、HeroKillSkillExecutor.h、HeroKillZoneEffects.h。
// 生命周期边界：校验函数零副作用；效果落地严格走受控牌区与体力回复通道，目标中途失效绝不回退已完成判定与计次。

#include "Skills/HeroKillSkillEffects.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Skills/HeroKillSkillExecutor.h"

namespace HeroKillSkillEffectsInternal
{
	/** 将判定单位枚举映射为漏斗分组键字符串。 */
	FString JudgmentUnitToString(EHeroKillSkillJudgmentUnit Unit)
	{
		switch (Unit)
		{
		case EHeroKillSkillJudgmentUnit::PerCard: return TEXT("PerCard");
		case EHeroKillSkillJudgmentUnit::PerTarget: return TEXT("PerTarget");
		case EHeroKillSkillJudgmentUnit::PerDamageEvent: return TEXT("PerDamageEvent");
		case EHeroKillSkillJudgmentUnit::PerDamagePoint: return TEXT("PerDamagePoint");
		default: return TEXT("PerCard");
		}
	}
}

bool FHeroKillSkillEffects::ValidateExecutableEffects(const FHeroKillSkillDefinition& Def, FString& OutError)
{
	if (Def.Effects.Num() == 0)
	{
		OutError = FString::Printf(TEXT("技能 %s 缺少可执行的效果定义"), *Def.SkillId);
		return false;
	}
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		// 当前阶段（Step 20）仅放行已具备真实状态落地处理器的效果；转化技（Step 21）与装备/伤害修正（Step 21~22）明确拒绝。
		const bool bExecutable = (Effect.HandlerId == TEXT("EFF_DRAW_CARDS")
			|| Effect.HandlerId == TEXT("EFF_HEAL_HP"));
		if (!bExecutable)
		{
			OutError = FString::Printf(
				TEXT("技能 %s 包含当前阶段尚未实现的效果处理器 %s，拒绝发动"),
				*Def.SkillId,
				*Effect.HandlerId);
			return false;
		}
	}
	OutError.Reset();
	return true;
}

bool FHeroKillSkillEffects::ValidateSkillCostCards(
	const FHeroKillBattle& Battle,
	int32 OwnerSeat,
	const FHeroKillSkillDefinition& Def,
	const TArray<int32>& CostEntityCardIds,
	FString& OutError)
{
	if (Def.Cost.CardCount < 0 || Def.Cost.DiscardCount < 0)
	{
		OutError = TEXT("技能费用配置非法");
		return false;
	}
	const int64 TotalNeeded = static_cast<int64>(Def.Cost.CardCount) + static_cast<int64>(Def.Cost.DiscardCount);
	if (static_cast<int64>(CostEntityCardIds.Num()) != TotalNeeded)
	{
		OutError = FString::Printf(
			TEXT("技能 %s 需要提交 %lld 张费用牌，实际提交了 %d 张"),
			*Def.SkillId,
			TotalNeeded,
			CostEntityCardIds.Num());
		return false;
	}
	if (TotalNeeded == 0)
	{
		OutError.Reset();
		return true;
	}

	TSet<int32> Seen;
	for (const int32 CardEntityId : CostEntityCardIds)
	{
		if (Seen.Contains(CardEntityId))
		{
			OutError = TEXT("费用牌列表中包含重复实体牌");
			return false;
		}
		Seen.Add(CardEntityId);

		const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(CardEntityId);
		if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(OwnerSeat))
		{
			OutError = TEXT("费用牌不在技能持有者手牌区中");
			return false;
		}
		if (Def.Cost.bHasRequiredColor)
		{
			const EHeroKillCardColor CardColor = FHeroKillCardAttributeRules::DeriveColorFromSuit(Card->Suit);
			if (CardColor != Def.Cost.RequiredColor)
			{
				OutError = TEXT("费用牌颜色不满足技能要求");
				return false;
			}
		}
	}

	OutError.Reset();
	return true;
}

FHeroKillFunnelKey FHeroKillSkillEffects::MakeFunnelKey(const FHeroKillSkillDefinition& Def, int32 FinalThreshold)
{
	FHeroKillFunnelKey Key;
	Key.SourceId = Def.SkillId;
	Key.Level = 0;
	Key.JudgmentUnit = HeroKillSkillEffectsInternal::JudgmentUnitToString(Def.JudgmentUnit);
	Key.FinalThreshold = FinalThreshold;
	return Key;
}

TArray<FString> FHeroKillSkillEffects::ExtractAllowedBranches(const FHeroKillSkillDefinition& Def)
{
	TArray<FString> Branches;
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		if (const FHeroKillEffectParamValue* Param = Effect.Params.Find(TEXT("ChoiceBranches")))
		{
			FString Raw;
			if (Param->TryGetString(Raw) && !Raw.IsEmpty())
			{
				TArray<FString> Parts;
				Raw.ParseIntoArray(Parts, TEXT(","), true);
				for (FString& Part : Parts)
				{
					Part.TrimStartAndEndInline();
					if (!Part.IsEmpty())
					{
						Branches.AddUnique(Part);
					}
				}
			}
		}
	}
	return Branches;
}

bool FHeroKillSkillEffects::HasExplicitTargetChoiceParam(const FHeroKillSkillDefinition& Def)
{
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		if (const FHeroKillEffectParamValue* Param = Effect.Params.Find(TEXT("RequireTargetChoice")))
		{
			bool bRequire = false;
			if (Param->TryGetBool(bRequire) && bRequire)
			{
				return true;
			}
		}
	}
	return false;
}

TArray<int32> FHeroKillSkillEffects::CollectAllowedTargetSeats(const FHeroKillBattle& Battle, int32 OwnerSeat, const FString& TargetRule)
{
	TArray<int32> Result;
	if (TargetRule == TEXT("None"))
	{
		return Result;
	}
	for (int32 Seat = 0; Seat < 2; ++Seat)
	{
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player == nullptr || !Player->bAlive)
		{
			continue;
		}
		if (TargetRule == TEXT("Self") && Seat != OwnerSeat)
		{
			continue;
		}
		if (TargetRule == TEXT("Other") && Seat == OwnerSeat)
		{
			continue;
		}
		Result.Add(Seat);
	}
	return Result;
}

bool FHeroKillSkillEffects::IsTargetStillValidForEffect(const FHeroKillBattle& Battle, int32 OwnerSeat, const FString& TargetRule, int32 TargetSeat)
{
	if (TargetRule == TEXT("None"))
	{
		return true;
	}
	const FHeroKillPlayerState* Target = Battle.FindPlayer(TargetSeat);
	if (Target == nullptr || !Target->bAlive)
	{
		return false;
	}
	if (TargetRule == TEXT("Self") && TargetSeat != OwnerSeat)
	{
		return false;
	}
	if (TargetRule == TEXT("Other") && TargetSeat == OwnerSeat)
	{
		return false;
	}
	return true;
}

bool FHeroKillSkillEffects::ApplyEffectsAndFinishRecord(
	FHeroKillBattle& Battle,
	const FHeroKillSkillDefinition& Def,
	uint64 EventId,
	int32 TargetSeat,
	const FString& ChosenBranch,
	FHeroKillSkillExecutionRecord& InOutRecord,
	FString& OutError)
{
	InOutRecord.ChosenTargetSeat = TargetSeat;
	InOutRecord.ChosenBranch = ChosenBranch;

	// 判定成功后目标若已失效：绝不撤销已完成判定、费用与计次，记为 NaturalSuccessTargetLost。
	if (!IsTargetStillValidForEffect(Battle, InOutRecord.OwnerSeat, Def.TargetRule, TargetSeat))
	{
		InOutRecord.bTargetLostAfterRoll = true;
		InOutRecord.bEffectApplied = false;
		Battle.SkillFunnel.Record(
			MakeFunnelKey(Def, InOutRecord.FinalThreshold),
			InOutRecord.bForcedTest ? EHeroKillFunnelPath::ForcedTest : EHeroKillFunnelPath::NaturalSuccessTargetLost);
		OutError.Reset();
		return true;
	}

	const int32 EffectSeat = (TargetSeat >= 0) ? TargetSeat : InOutRecord.OwnerSeat;
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		if (Effect.HandlerId == TEXT("EFF_DRAW_CARDS"))
		{
			// 若玩家选了分支且不是 Draw 分支（例如 Heal），跳过摸牌效果。
			if (!ChosenBranch.IsEmpty() && ChosenBranch.Equals(TEXT("Heal"), ESearchCase::IgnoreCase))
			{
				continue;
			}
			int32 DrawCount = 1;
			if (const FHeroKillEffectParamValue* Param = Effect.Params.Find(TEXT("DrawCount")))
			{
				Param->TryGetInt(DrawCount);
			}
			if (DrawCount > 0)
			{
				const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, EffectSeat, DrawCount, EventId);
				if (!Drawn.bSuccess)
				{
					OutError = Drawn.ErrorReason;
					return false;
				}
			}
		}
		else if (Effect.HandlerId == TEXT("EFF_HEAL_HP"))
		{
			if (!ChosenBranch.IsEmpty() && ChosenBranch.Equals(TEXT("Draw"), ESearchCase::IgnoreCase))
			{
				continue;
			}
			int32 HealAmount = 1;
			if (const FHeroKillEffectParamValue* Param = Effect.Params.Find(TEXT("Heal")))
			{
				Param->TryGetInt(HealAmount);
			}
			const FHeroKillPlayerState* Player = Battle.FindPlayer(EffectSeat);
			if (Player != nullptr && Player->bAlive && HealAmount > 0)
			{
				const int32 NextHp = static_cast<int32>(FMath::Min<int64>(
					static_cast<int64>(Player->MaxHp),
					static_cast<int64>(Player->CurrentHp) + static_cast<int64>(HealAmount)));
				if (!Battle.ApplyRecoverHp(EffectSeat, NextHp, OutError))
				{
					return false;
				}
			}
		}
	}

	InOutRecord.bEffectApplied = true;
	Battle.SkillFunnel.Record(
		MakeFunnelKey(Def, InOutRecord.FinalThreshold),
		InOutRecord.bForcedTest ? EHeroKillFunnelPath::ForcedTest : EHeroKillFunnelPath::NaturalSuccessApplied);
	OutError.Reset();
	return true;
}
