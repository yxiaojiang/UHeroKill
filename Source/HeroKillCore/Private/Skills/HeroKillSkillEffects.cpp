// 版权与工程归属：HeroKill
// 职责：实现技能效果可执行性预检、费用牌只读校验、目标/分支参数解析与判定后效果落地。
// 依赖：HeroKillSkillEffects.h、HeroKillBattle.h、HeroKillCardAttributes.h、HeroKillSkillExecutor.h、HeroKillZoneEffects.h。
// 生命周期边界：校验函数零副作用；效果落地严格走受控牌区与体力回复通道，目标中途失效绝不回退已完成判定与计次。

#include "Skills/HeroKillSkillEffects.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Skills/HeroKillSkillChain.h"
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
	for (int32 Index = 0; Index < Def.Effects.Num(); ++Index)
	{
		const FHeroKillEffectSpec& Effect = Def.Effects[Index];
		if (Effect.HandlerId == TEXT("EFF_VIRTUAL_CARD_CONVERT"))
		{
			// 转化独占主动提交入口和根事件，普通效果循环无法承接转化或执行伴生效果。
			if (Def.TriggerMode != EHeroKillSkillTriggerMode::Active || Def.Effects.Num() != 1)
			{
				OutError = FString::Printf(TEXT("技能 %s 的 EFF_VIRTUAL_CARD_CONVERT 只能作为主动技能的唯一效果"), *Def.SkillId);
				return false;
			}
		}
		else if (Effect.HandlerId == TEXT("EFF_FOLLOWUP_STRIKE") || Effect.HandlerId == TEXT("EFF_DISCARD_ON_HIT"))
		{
			if (Def.SourceCategory != EHeroKillSkillDefSource::Equipment || Def.ListenTiming != (Effect.HandlerId == TEXT("EFF_FOLLOWUP_STRIKE") ? TEXT("AfterStrikeDefended") : TEXT("AfterDealDamage"))
				|| Def.TargetRule != TEXT("Other") || Def.TriggerMode == EHeroKillSkillTriggerMode::Active)
			{
				OutError = TEXT("命中装备效果的监听时点或目标规则非法");
				return false;
			}
		}
		else if (Effect.HandlerId == TEXT("EFF_MODIFY_DAMAGE") && Def.ListenTiming == TEXT("BeforeStrikeDamage"))
		{
			const auto* Param = Effect.Params.Find(TEXT("DamageDelta"));
			int32 Delta = 0;
			if (Def.TargetRule != TEXT("Other") || Param == nullptr || !Param->TryGetInt(Delta))
			{
				OutError = TEXT("伤害修正需要指向受伤角色并指定整数增量");
				return false;
			}
		}
		else if (Effect.HandlerId == TEXT("EFF_JUDGMENT_DRAW"))
		{
			const auto* Param = Effect.Params.Find(TEXT("JudgmentColor"));
			FString Color;
			if (Param == nullptr || !Param->TryGetString(Color) || (Color != TEXT("Red") && Color != TEXT("Black")))
			{
				OutError = TEXT("判定摸牌效果需要指定红色或黑色");
				return false;
			}
		}
		else if (Effect.HandlerId == TEXT("EFF_TRIGGER_TIMING"))
		{
			// 异步续体只保存下一条技能的游标，因此派发子时点后不能再有同技能效果。
			if (Index != Def.Effects.Num() - 1)
			{
				OutError = FString::Printf(TEXT("技能 %s 的 EFF_TRIGGER_TIMING 必须位于效果序列末尾"), *Def.SkillId);
				return false;
			}
		}
		else if (Effect.HandlerId != TEXT("EFF_DRAW_CARDS") && Effect.HandlerId != TEXT("EFF_HEAL_HP"))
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

FHeroKillFunnelKey FHeroKillSkillEffects::MakeFunnelKey(const FHeroKillSkillDefinition& Def, int32 FinalThreshold, int32 SkillLevel)
{
	FHeroKillFunnelKey Key;
	Key.SourceId = Def.SkillId;
	Key.Level = SkillLevel;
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

void FHeroKillSkillEffects::AppendSkippedPassiveRecord(
	FHeroKillBattle& Battle,
	uint64 StableInstanceId,
	const FString& DefId,
	int32 OwnerSeat,
	const FString& ListenTiming,
	const FHeroKillSkillDefinition* Def,
	const FString& Reason)
{
	FHeroKillSkillExecutionRecord Record;
	Record.StableInstanceId = StableInstanceId;
	Record.DefId = DefId;
	Record.OwnerSeat = OwnerSeat;
	Record.ListenTiming = ListenTiming;
	Record.TriggerMode = Def != nullptr ? Def->TriggerMode : EHeroKillSkillTriggerMode::OptionalTrigger;
	Record.bSkipped = true;
	Record.SkipReason = Reason;
	Battle.SkillExecutionLog.Add(Record);

	if (Def != nullptr)
	{
		Battle.SkillFunnel.Record(
			MakeFunnelKey(*Def, Def->BaseProbBp),
			EHeroKillFunnelPath::ConditionSkipped);
	}
}

void FHeroKillSkillEffects::ResolveDamageSkillEffectTarget(
	const FHeroKillSkillDefinition& Def,
	int32 OwnerSeat,
	const FString& MatchedTiming,
	int32 DamageSourceSeat,
	int32 DamageTargetSeat,
	bool& bOutHasTargetSeat,
	int32& OutTargetSeat)
{
	bOutHasTargetSeat = false;
	OutTargetSeat = -1;
	if (Def.TargetRule == TEXT("None"))
	{
		return;
	}
	if (HasExplicitTargetChoiceParam(Def))
	{
		// 延后选目标技能留到概率判定成功后再由玩家在存活候选中选择。
		return;
	}
	if (Def.TargetRule == TEXT("Self"))
	{
		bOutHasTargetSeat = true;
		OutTargetSeat = OwnerSeat;
		return;
	}

	// 对侧角色：造成伤害后默认指向受伤者，受到伤害后默认指向伤害来源。
	const int32 CounterPartySeat = (MatchedTiming == TEXT("AfterDealDamage"))
		? DamageTargetSeat
		: DamageSourceSeat;
	if (Def.TargetRule == TEXT("Other"))
	{
		if (CounterPartySeat >= 0 && CounterPartySeat != OwnerSeat)
		{
			bOutHasTargetSeat = true;
			OutTargetSeat = CounterPartySeat;
		}
		return;
	}

	if (CounterPartySeat >= 0)
	{
		bOutHasTargetSeat = true;
		OutTargetSeat = CounterPartySeat;
	}
	else if (OwnerSeat >= 0)
	{
		bOutHasTargetSeat = true;
		OutTargetSeat = OwnerSeat;
	}
}

bool FHeroKillSkillEffects::ApplyEffectsAndFinishRecord(
	FHeroKillBattle& Battle,
	const FHeroKillSkillDefinition& Def,
	uint64 EventId,
	int32 TargetSeat,
	const FString& ChosenBranch,
	FHeroKillSkillExecutionRecord& InOutRecord,
	FString& OutError,
	bool* bOutChildSuspended)
{
	if (bOutChildSuspended != nullptr)
	{
		*bOutChildSuspended = false;
	}
	InOutRecord.ChosenTargetSeat = TargetSeat;
	InOutRecord.ChosenBranch = ChosenBranch;

	// 判定成功后目标若已失效：绝不撤销已完成判定、费用与计次，记为 NaturalSuccessTargetLost。
	if (!IsTargetStillValidForEffect(Battle, InOutRecord.OwnerSeat, Def.TargetRule, TargetSeat))
	{
		InOutRecord.bTargetLostAfterRoll = true;
		InOutRecord.bEffectApplied = false;
		Battle.SkillFunnel.Record(
			MakeFunnelKey(Def, InOutRecord.FinalThreshold, InOutRecord.SkillLevel),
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
		else if (Effect.HandlerId == TEXT("EFF_FOLLOWUP_STRIKE"))
		{
			FString CardId;
			Effect.Params.FindChecked(TEXT("FollowupCardId")).TryGetString(CardId);
			FHeroKillStrikePlay::ScheduleFollowup(Battle, CardId);
		}
		else if (Effect.HandlerId == TEXT("EFF_DISCARD_ON_HIT"))
		{
			// 演示机制弃置目标装备区第一张牌。固定槽序，不查看暗手牌。
			const TArray<int32> Equipment = Battle.Zones.GetAllEquipmentCards(EffectSeat);
			if (!Equipment.IsEmpty())
			{
				const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(Equipment[0]);
				FHeroKillCardMoveBatchRequest Request;
				Request.BatchEventId = EventId;
				Request.ReasonTag = TEXT("SkillDiscardOnHit");
				auto& Item = Request.Items.AddDefaulted_GetRef();
				Item.EntityCardId = Card->EntityCardId;
				Item.FromLocation = Card->Location;
				Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
				if (!Moved.bSuccess)
				{
					OutError = Moved.ErrorReason;
					return false;
				}
				Battle.bRoundProgress = true;
			}
		}
		else if (Effect.HandlerId == TEXT("EFF_MODIFY_DAMAGE"))
		{
			int32 Delta = 0;
			Effect.Params.FindChecked(TEXT("DamageDelta")).TryGetInt(Delta);
			Battle.Strike.SourceModifier = static_cast<int32>(FMath::Clamp<int64>(
				static_cast<int64>(Battle.Strike.SourceModifier) + Delta, MIN_int32, MAX_int32));
		}
		else if (Effect.HandlerId == TEXT("EFF_JUDGMENT_DRAW"))
		{
			FString Color;
			Effect.Params.FindChecked(TEXT("JudgmentColor")).TryGetString(Color);
			FHeroKillJudgmentPredicate Predicate;
			Predicate.bMatchColor = true;
			Predicate.Color = Color == TEXT("Red") ? EHeroKillCardColor::Red : EHeroKillCardColor::Black;
			FHeroKillJudgmentResult Judgment;
			if (!FHeroKillJudgment::TryFlip(Battle, Predicate, Judgment, OutError))
			{
				return false;
			}
			if (Judgment.Status == EHeroKillJudgmentStatus::Success)
			{
				const auto Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, EffectSeat, 1, EventId);
				if (!Drawn.bSuccess)
				{
					OutError = Drawn.ErrorReason;
					return false;
				}
			}
		}
		else if (Effect.HandlerId == TEXT("EFF_TRIGGER_TIMING"))
		{
			FString ChildTiming;
			if (const FHeroKillEffectParamValue* TimingParam = Effect.Params.Find(TEXT("ChildTiming")))
			{
				TimingParam->TryGetString(ChildTiming);
			}
			bool bReuseSameEventId = false;
			if (const FHeroKillEffectParamValue* ReuseParam = Effect.Params.Find(TEXT("SameEventDedupTest")))
			{
				ReuseParam->TryGetBool(bReuseSameEventId);
			}
			bool bChildSuspended = false;
			if (!FHeroKillSkillChain::TryTriggerNestedTiming(
				Battle,
				ChildTiming,
				EffectSeat >= 0,
				EffectSeat,
				bReuseSameEventId,
				EventId,
				bChildSuspended,
				OutError))
			{
				return false;
			}
			if (bChildSuspended && bOutChildSuspended != nullptr)
			{
				*bOutChildSuspended = true;
			}
		}
	}

	InOutRecord.bEffectApplied = true;
	Battle.SkillFunnel.Record(
		MakeFunnelKey(Def, InOutRecord.FinalThreshold, InOutRecord.SkillLevel),
		InOutRecord.bForcedTest ? EHeroKillFunnelPath::ForcedTest : EHeroKillFunnelPath::NaturalSuccessApplied);
	OutError.Reset();
	return true;
}
