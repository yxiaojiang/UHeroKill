// 版权与工程归属：HeroKill
// 职责：实现技能离线/实时双点重验、目标规则校验与 N 人环形逆时针稳定触发队列排序（自 HeroKillSkillRegistry.cpp 按生命周期拆分）。
// 依赖：HeroKillSkillRegistry.h、HeroKillSkillRegistryInternal.h 与 HeroKillBattle.h（只读访问）。
// 生命周期边界：全程只读求值，绝不扣费、不累加次数、不推进随机流。

#include "Skills/HeroKillSkillRegistry.h"
#include "Skills/HeroKillSkillRegistryInternal.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Effects/HeroKillOfficialEquipment.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Skills/HeroKillSkillEffects.h"
#include "Skills/HeroKillVirtualCardConvert.h"

namespace
{
	/** 计算从 ActiveSeat 出发沿逆时针方向到 Seat 的环形步距（支持 2..N 人）。 */
	int32 SeatDistance(int32 Seat, int32 ActiveSeat, int32 SeatCount)
	{
		const int32 Mod = FMath::Max(2, SeatCount);
		return ((Seat - ActiveSeat) % Mod + Mod) % Mod;
	}

	bool TriggerLess(const FHeroKillSkillTrigger& Left, const FHeroKillSkillTrigger& Right, int32 ActiveSeat, int32 SeatCount)
	{
		if (Left.PhaseOrder != Right.PhaseOrder)
		{
			return Left.PhaseOrder < Right.PhaseOrder;
		}
		if (Left.Priority != Right.Priority)
		{
			return Left.Priority > Right.Priority;
		}
		const int32 LeftDistance = SeatDistance(Left.OwnerSeat, ActiveSeat, SeatCount);
		const int32 RightDistance = SeatDistance(Right.OwnerSeat, ActiveSeat, SeatCount);
		if (LeftDistance != RightDistance)
		{
			return LeftDistance < RightDistance;
		}
		if (Left.OwnerSeat != Right.OwnerSeat)
		{
			return Left.OwnerSeat < Right.OwnerSeat;
		}
		if (Left.SourceCategoryName != Right.SourceCategoryName)
		{
			return Left.SourceCategoryName < Right.SourceCategoryName;
		}
		if (Left.DefId != Right.DefId)
		{
			return Left.DefId < Right.DefId;
		}
		if (Left.StableInstanceId != Right.StableInstanceId)
		{
			return Left.StableInstanceId < Right.StableInstanceId;
		}
		return Left.EffectIndex < Right.EffectIndex;
	}

	/** 判断技能是否声明了判定成功后延后选择目标。 */
	bool HasDeferredTargetChoice(const FHeroKillSkillDefinition& Def)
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
}

bool HeroKillSkillRegistryInternal::ValidateTargetRule(
	const FHeroKillBattle& Battle,
	int32 OwnerSeat,
	const FHeroKillSkillDefinition& Def,
	const FHeroKillSkillRecheckContext& Context,
	FString& OutSkipReason)
{
	const FString& TargetRule = Def.TargetRule;
	if (TargetRule == TEXT("None"))
	{
		return true;
	}
	if (1LL + static_cast<int64>(Def.SealTargetCountDelta) <= 0)
	{
		OutSkipReason = TEXT("目标数量修正后无合法目标");
		return false;
	}
	if (!Context.bHasTargetSeat)
	{
		// 若技能声明在判定成功后才选择目标（RequireTargetChoice=true），则出队与确认阶段不要求事件预绑目标，
		// 只需核对当前场上至少存在一个满足 TargetRule 的存活目标即可放行。
		if (HasDeferredTargetChoice(Def))
		{
			const int32 SeatCount = Battle.GetSeatCount();
			for (int32 Seat = 0; Seat < SeatCount; ++Seat)
			{
				const FHeroKillPlayerState* Candidate = Battle.FindPlayer(Seat);
				if (Candidate == nullptr || !Candidate->bAlive)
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
				return true;
			}
			OutSkipReason = TEXT("没有满足目标规则的存活目标");
			return false;
		}
		OutSkipReason = TEXT("缺少目标上下文");
		return false;
	}
	const FHeroKillPlayerState* Target = Battle.FindPlayer(Context.TargetSeat);
	if (Target == nullptr || !Target->bAlive)
	{
		OutSkipReason = TEXT("目标不存在或已阵亡");
		return false;
	}
	if (TargetRule == TEXT("Self") && Context.TargetSeat != OwnerSeat)
	{
		OutSkipReason = TEXT("目标规则仅允许指向自身");
		return false;
	}
	if (TargetRule == TEXT("Other") && Context.TargetSeat == OwnerSeat)
	{
		OutSkipReason = TEXT("目标规则不允许指向自身");
		return false;
	}
	return true;
}

bool FHeroKillSkillRegistry::TryRecheck(uint64 StableInstanceId, FHeroKillSkillSkip& OutSkip) const
{
	OutSkip = FHeroKillSkillSkip();
	const FHeroKillSkillInstance* Instance = Find(StableInstanceId);
	if (Instance == nullptr || !Instance->bPresent)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("来源已不在");
		return false;
	}
	if (!Instance->bOwnerAlive)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("持有者已阵亡");
		return false;
	}
	if (Instance->bDisabled)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("技能已被禁用");
		return false;
	}
	if (!Instance->bConditionMet)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("条件不再满足");
		return false;
	}
	if (!Instance->bTargetLegal)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("目标不再合法");
		return false;
	}
	if (!Instance->bCostOk || !Instance->bLimitOk)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("费用或限次不足");
		return false;
	}
	OutSkip.bSkipped = false;
	return true;
}

bool FHeroKillSkillRegistry::TryRecheck(uint64 StableInstanceId, const FHeroKillSkillRecheckContext& Context, FHeroKillSkillSkip& OutSkip) const
{
	OutSkip = FHeroKillSkillSkip();
	if (Context.Battle == nullptr)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("缺少对局上下文");
		return false;
	}
	const FHeroKillSkillInstance* Instance = Find(StableInstanceId);
	if (Instance == nullptr)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("技能实例不存在");
		return false;
	}
	const FHeroKillSkillDefinition* BaseDef = Context.Battle->FindSkillDefinition(Instance->DefId);
	if (BaseDef == nullptr)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("局内缺少技能定义");
		return false;
	}
	FHeroKillSkillDefinition ResolvedDef;
	bool bTurnLimitZeroed = false, bMatchLimitZeroed = false;
	Context.Battle->ResolveEffectiveSkillDefinition(*Instance, *BaseDef, Context.bHasTargetSeat ? Context.TargetSeat : INDEX_NONE,
		ResolvedDef, Context.TriggerTiming.IsEmpty() ? nullptr : &Context.TriggerTiming, &bTurnLimitZeroed, &bMatchLimitZeroed);
	const FHeroKillSkillDefinition* Def = &ResolvedDef;
	if (!Def->bEnabled || Instance->bDisabled)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("技能已被禁用");
		return false;
	}
	const FHeroKillPlayerState* Owner = Context.Battle->FindPlayer(Instance->OwnerSeat);
	if (Owner == nullptr || !Owner->bAlive)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("持有者已阵亡");
		return false;
	}
	if (!HeroKillSkillRegistryInternal::IsSourceAnchoredAndPresent(*Context.Battle, *Instance, *Owner))
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("来源已不在位");
		return false;
	}

	const int32 IgnoredArmor = FHeroKillStrikePlay::GetIgnoredArmor(*Context.Battle, Instance->OwnerSeat);
	if (IgnoredArmor != 0 && !HeroKillSkillRegistryInternal::IsSourceAnchoredAndPresent(*Context.Battle, *Instance, *Owner, IgnoredArmor))
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("本次进攻无视该防具来源");
		return false;
	}

	// 真实杀的上下文在初筛、出队和确认三个位置共用，避免旁路派发或已结束的杀消费费用（含辅印追加子效果）。
	auto CheckCombatEffect = [&](const FHeroKillEffectSpec& Effect) -> bool
	{
		if (Effect.HandlerId == TEXT("EFF_FOLLOWUP_STRIKE"))
		{
			const auto* Param = Effect.Params.Find(TEXT("FollowupCardId"));
			FString CardId;
			return Context.bHasTargetSeat && Param != nullptr && Param->TryGetString(CardId)
				&& FHeroKillStrikePlay::CanApplyHitEffect(*Context.Battle, Instance->OwnerSeat, Context.TargetSeat, &CardId);
		}
		if (Effect.HandlerId == TEXT("EFF_DISCARD_ON_HIT"))
		{
			return Context.bHasTargetSeat && FHeroKillStrikePlay::CanApplyHitEffect(*Context.Battle, Instance->OwnerSeat, Context.TargetSeat, nullptr)
				&& !Context.Battle->GetZones().GetAllEquipmentCards(Context.TargetSeat).IsEmpty();
		}
		if (Effect.HandlerId == TEXT("EFF_MODIFY_DAMAGE") && Def->ListenTiming == TEXT("BeforeStrikeDamage"))
		{
			return Context.bHasTargetSeat && FHeroKillStrikePlay::CanModifyPendingDamage(*Context.Battle, Instance->OwnerSeat, Context.TargetSeat);
		}
		if (Effect.HandlerId == TEXT("EFF_PREVENT_DAMAGE_DISCARD_TWO"))
		{
			return Context.bHasTargetSeat
				&& FHeroKillStrikePlay::CanModifyPendingDamage(*Context.Battle, Instance->OwnerSeat, Context.TargetSeat)
				&& FHeroKillOfficialEquipment::HasAnyCardInThreeZones(*Context.Battle, Context.TargetSeat);
		}
		if (Effect.HandlerId == TEXT("EFF_FORCE_HIT_ON_DEFEND"))
		{
			return Context.bHasTargetSeat
				&& FHeroKillOfficialEquipment::CanTriggerBolangHammer(*Context.Battle, Instance->OwnerSeat, Context.TargetSeat);
		}
		if (Effect.HandlerId == TEXT("EFF_DISCARD_TARGET_MOUNT"))
		{
			return Context.bHasTargetSeat
				&& FHeroKillStrikePlay::CanApplyHitEffect(*Context.Battle, Instance->OwnerSeat, Context.TargetSeat, nullptr)
				&& FHeroKillOfficialEquipment::HasAnyEntityMount(*Context.Battle, Context.TargetSeat);
		}
		return true;
	};
	for (const FHeroKillEffectSpec& Effect : Def->Effects)
	{
		if (!CheckCombatEffect(Effect)) { OutSkip = { true, TEXT("当前进攻不满足技能触发条件") }; return false; }
	}
	for (const FHeroKillSealAppendedRuntimeEffect& Appended : Def->AppendedSealEffects)
	{
		if (!CheckCombatEffect(Appended.Effect)) { OutSkip = { true, TEXT("当前进攻不满足技能触发条件") }; return false; }
	}

	// 逐条执行已登记条件谓词。
	for (const FString& CondId : Def->ConditionIds)
	{
		if (CondId == TEXT("COND_OWNER_ALIVE"))
		{
			if (!Owner->bAlive)
			{
				OutSkip.bSkipped = true;
				OutSkip.Reason = TEXT("持有者已阵亡");
				return false;
			}
		}
		else if (CondId == TEXT("COND_SOURCE_PRESENT"))
		{
			if (!HeroKillSkillRegistryInternal::IsSourceAnchoredAndPresent(*Context.Battle, *Instance, *Owner))
			{
				OutSkip.bSkipped = true;
				OutSkip.Reason = TEXT("来源已不在位");
				return false;
			}
		}
		else if (CondId == TEXT("COND_TARGET_LEGAL"))
		{
			FString TargetReason;
			if (!HeroKillSkillRegistryInternal::ValidateTargetRule(*Context.Battle, Instance->OwnerSeat, *Def, Context, TargetReason))
			{
				OutSkip.bSkipped = true;
				OutSkip.Reason = TargetReason;
				return false;
			}
		}
	}

	// 无论是否显式配置 COND_TARGET_LEGAL，均校验技能声明的 TargetRule（TargetRule == None 时放行）。
	{
		FString TargetReason;
		if (!HeroKillSkillRegistryInternal::ValidateTargetRule(*Context.Battle, Instance->OwnerSeat, *Def, Context, TargetReason))
		{
			OutSkip.bSkipped = true;
			OutSkip.Reason = TargetReason;
			return false;
		}
	}

	// 校验实时手牌数量与可选颜色门槛（零消耗：只读手牌区，绝不移动或扣牌；使用 int64 合计防止有符号溢出）。
	if (Def->Cost.CardCount < 0 || Def->Cost.DiscardCount < 0)
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("技能费用配置非法");
		return false;
	}
	const int64 TotalNeededCards = static_cast<int64>(Def->Cost.CardCount) + static_cast<int64>(Def->Cost.DiscardCount);
	if (TotalNeededCards > 0)
	{
		const bool bAllowsEquip = FHeroKillVirtualCardConvert::AllowsEquipmentSourceZone(*Def);
		TArray<int32> AvailableCards = Context.Battle->GetZones().GetHandCards(Instance->OwnerSeat);
		// Step 21：若转化技允许从装备区选取来源底牌，重验时同步纳入持有者装备区牌。
		if (bAllowsEquip)
		{
			AvailableCards.Append(Context.Battle->GetZones().GetAllEquipmentCards(Instance->OwnerSeat));
		}
		if (static_cast<int64>(AvailableCards.Num()) < TotalNeededCards)
		{
			OutSkip.bSkipped = true;
			OutSkip.Reason = bAllowsEquip
				? TEXT("手牌或装备区牌张数不足以支付费用")
				: TEXT("手牌张数不足以支付费用");
			return false;
		}
		if (Def->Cost.bHasRequiredColor)
		{
			int64 ColorMatched = 0;
			for (const int32 CardEntityId : AvailableCards)
			{
				const FHeroKillEntityCard* Card = Context.Battle->GetZones().FindEntityCard(CardEntityId);
				if (Card != nullptr && FHeroKillCardAttributeRules::DeriveColorFromSuit(Card->Suit) == Def->Cost.RequiredColor)
				{
					++ColorMatched;
				}
			}
			if (ColorMatched < TotalNeededCards)
			{
				OutSkip.bSkipped = true;
				OutSkip.Reason = bAllowsEquip
					? TEXT("满足颜色要求的手牌或装备牌张数不足")
					: TEXT("满足颜色要求的手牌张数不足");
				return false;
			}
		}
	}

	// 严格遵守零值不限契约：仅当 LimitPerTurn > 0 / LimitPerMatch > 0 时比较已用次数；若原有限次被辅印压至 0 则视为已耗尽。
	if (bTurnLimitZeroed || (Def->LimitPerTurn > 0 && Instance->UsedThisTurn >= Def->LimitPerTurn))
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("本回合技能使用次数已耗尽");
		return false;
	}
	if (bMatchLimitZeroed || (Def->LimitPerMatch > 0 && Instance->UsedThisMatch >= Def->LimitPerMatch))
	{
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("整局技能使用次数已耗尽");
		return false;
	}

	if (Context.bEnforceExecutableAndMandatoryCost)
	{
		if (Def->TriggerMode == EHeroKillSkillTriggerMode::MandatoryTrigger && TotalNeededCards > 0)
		{
			OutSkip = { true, TEXT("强制触发技能不支持需要玩家选牌的费用配置") };
			return false;
		}
		if (!Def->AppendedSealEffects.IsEmpty())
		{
			FString EffectError;
			if (!FHeroKillSkillEffects::ValidateExecutableEffects(*Def, EffectError))
			{
				OutSkip = { true, EffectError };
				return false;
			}
		}
	}

	OutSkip.bSkipped = false;
	return true;
}

void FHeroKillSkillQueue::Add(const FHeroKillSkillTrigger& Trigger)
{
	Ordered.Add(Trigger);
}

void FHeroKillSkillQueue::Sort(int32 ActiveSeat)
{
	int32 MaxSeat = FMath::Max(1, ActiveSeat);
	for (const FHeroKillSkillTrigger& Trigger : Ordered)
	{
		MaxSeat = FMath::Max(MaxSeat, Trigger.OwnerSeat);
	}
	Sort(ActiveSeat, MaxSeat + 1);
}

void FHeroKillSkillQueue::Sort(int32 ActiveSeat, int32 SeatCount)
{
	const int32 SafeCount = FMath::Max(2, SeatCount);
	Ordered.StableSort([ActiveSeat, SafeCount](const FHeroKillSkillTrigger& Left, const FHeroKillSkillTrigger& Right)
	{
		return TriggerLess(Left, Right, ActiveSeat, SafeCount);
	});
}

bool FHeroKillSkillQueue::Recheck(const FHeroKillSkillTrigger& Trigger, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const
{
	return Registry.TryRecheck(Trigger.StableInstanceId, OutSkip);
}

bool FHeroKillSkillQueue::RecheckRealtime(
	const FHeroKillSkillTrigger& Trigger,
	const FHeroKillSkillRegistry& Registry,
	const FHeroKillSkillRecheckContext& Context,
	FHeroKillSkillSkip& OutSkip) const
{
	return Registry.TryRecheck(Trigger.StableInstanceId, Context, OutSkip);
}

bool FHeroKillSkillQueue::TryPrepareExecute(int32 Index, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const
{
	if (!Ordered.IsValidIndex(Index))
	{
		OutSkip = FHeroKillSkillSkip();
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("出队下标不存在");
		return false;
	}
	return Recheck(Ordered[Index], Registry, OutSkip);
}

bool FHeroKillSkillQueue::TryPrepareConfirm(int32 Index, const FHeroKillSkillRegistry& Registry, FHeroKillSkillSkip& OutSkip) const
{
	if (!Ordered.IsValidIndex(Index))
	{
		OutSkip = FHeroKillSkillSkip();
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("确认下标不存在");
		return false;
	}
	return Recheck(Ordered[Index], Registry, OutSkip);
}

bool FHeroKillSkillQueue::TryPrepareExecute(
	int32 Index,
	const FHeroKillSkillRegistry& Registry,
	const FHeroKillSkillRecheckContext& Context,
	FHeroKillSkillSkip& OutSkip) const
{
	if (!Ordered.IsValidIndex(Index))
	{
		OutSkip = FHeroKillSkillSkip();
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("出队下标不存在");
		return false;
	}
	return RecheckRealtime(Ordered[Index], Registry, Context, OutSkip);
}

bool FHeroKillSkillQueue::TryPrepareConfirm(
	int32 Index,
	const FHeroKillSkillRegistry& Registry,
	const FHeroKillSkillRecheckContext& Context,
	FHeroKillSkillSkip& OutSkip) const
{
	if (!Ordered.IsValidIndex(Index))
	{
		OutSkip = FHeroKillSkillSkip();
		OutSkip.bSkipped = true;
		OutSkip.Reason = TEXT("确认下标不存在");
		return false;
	}
	// 等待玩家确认返回提交前再独立重验一次。
	return RecheckRealtime(Ordered[Index], Registry, Context, OutSkip);
}
