// 版权与工程归属：HeroKill
// 职责：实现技能执行器的攻防命中/时点派发入口（TryTriggerTiming）与可执行性/费用只读校验委托。
// 依赖：HeroKillSkillExecutor.h、HeroKillBattle.h、HeroKillSkillEffects.h。
// 生命周期边界：纯静态无状态入口；整批受理拒绝时保证执行日志、漏斗与随机流零变更。

#include "Skills/HeroKillSkillExecutor.h"

#include "Battle/HeroKillBattle.h"
#include "Skills/HeroKillSkillEffects.h"

bool FHeroKillSkillExecutor::ValidateExecutableEffects(const FHeroKillSkillDefinition& Def, FString& OutError)
{
	return FHeroKillSkillEffects::ValidateExecutableEffects(Def, OutError);
}

bool FHeroKillSkillExecutor::ValidateSkillCostCards(
	const FHeroKillBattle& Battle,
	int32 OwnerSeat,
	const FHeroKillSkillDefinition& Def,
	const TArray<int32>& CostEntityCardIds,
	FString& OutError)
{
	return FHeroKillSkillEffects::ValidateSkillCostCards(Battle, OwnerSeat, Def, CostEntityCardIds, OutError);
}

bool FHeroKillSkillExecutor::TryTriggerTiming(
	FHeroKillBattle& Battle,
	const FString& TimingName,
	bool bHasTargetSeat,
	int32 TargetSeat,
	const TArray<FHeroKillProbModifier>& Modifiers,
	FString& OutError)
{
	if (Battle.bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障封口状态，拒绝触发时点 %s：%s"), *TimingName, *Battle.InternalFaultReason);
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，拒绝触发技能时点");
		return false;
	}
	if (Battle.OpenRequest.bOpen)
	{
		OutError = TEXT("当前存在未完成的决策请求，拒绝触发技能时点");
		return false;
	}
	if (Battle.SkillTrigger.bActive && Battle.SkillTrigger.bWaitingConfirm)
	{
		// S28A-R1-01：外层受伤技能确认已合法让位给嵌套子事件时，允许嵌套时点仅在产生新队列时压栈保存外层。
	}
	else if (Battle.SkillTrigger.bActive)
	{
		OutError = TEXT("当前存在未完成的活动技能触发队列");
		return false;
	}
	if (TimingName.IsEmpty())
	{
		OutError = TEXT("监听时点名称不能为空");
		return false;
	}

	// 1. 分配事件前先完成整批资格重验与受理判定，暂存单条不可执行跳过记录；
	//    若整批因不支持的强制技费用被拒绝，保证执行日志与漏斗均零变更。
	struct FPendingPassiveSkip
	{
		uint64 StableInstanceId = 0ULL;
		FString DefId;
		int32 OwnerSeat = -1;
		const FHeroKillSkillDefinition* Def = nullptr;
		FString Reason;
	};
	TArray<FPendingPassiveSkip> PendingSkips;
	FHeroKillSkillQueue Queue;
	for (const FHeroKillSkillInstance& Instance : Battle.SkillRegistry.GetAllInstances())
	{
		const FHeroKillSkillDefinition* Def = Battle.FindSkillDefinition(Instance.DefId);
		if (Def == nullptr || !Def->bEnabled)
		{
			continue;
		}
		if (Def->TriggerMode != EHeroKillSkillTriggerMode::MandatoryTrigger
			&& Def->TriggerMode != EHeroKillSkillTriggerMode::OptionalTrigger)
		{
			continue;
		}
		if (Def->ListenTiming != TimingName)
		{
			continue;
		}

		FHeroKillSkillRecheckContext PreContext{ &Battle, bHasTargetSeat, TargetSeat, 0ULL, TimingName, false };
		FHeroKillSkillSkip Skip;
		if (!Battle.SkillRegistry.TryRecheck(Instance.StableInstanceId, PreContext, Skip)) continue;

		FHeroKillSkillDefinition EffectiveDef;
		Battle.ResolveEffectiveSkillDefinition(Instance, *Def, bHasTargetSeat ? TargetSeat : INDEX_NONE, EffectiveDef, &TimingName);
		// 强制触发技被辅印加上选牌费用：已在正式结算事件栈内时隔离跳过，避免已提交响应进入内部故障；直接空栈调用时拒绝整批且零日志变更。
		if (EffectiveDef.TriggerMode == EHeroKillSkillTriggerMode::MandatoryTrigger
			&& (EffectiveDef.Cost.CardCount > 0 || EffectiveDef.Cost.DiscardCount > 0))
		{
			const FString CostErr = FString::Printf(TEXT("强制触发技能 %s 不支持需要玩家选牌的费用配置"), *Def->SkillId);
			if (!Battle.EventStack.IsEmpty())
			{
				PendingSkips.Add({ Instance.StableInstanceId, Instance.DefId, Instance.OwnerSeat, Def, CostErr });
				continue;
			}
			OutError = CostErr;
			return false;
		}

		FString EffectError;
		if (!FHeroKillSkillEffects::ValidateExecutableEffects(EffectiveDef, EffectError))
		{
			FPendingPassiveSkip Pending;
			Pending.StableInstanceId = Instance.StableInstanceId;
			Pending.DefId = Instance.DefId;
			Pending.OwnerSeat = Instance.OwnerSeat;
			Pending.Def = Def;
			Pending.Reason = EffectError;
			PendingSkips.Add(MoveTemp(Pending));
			continue;
		}

		FHeroKillSkillTrigger Trigger;
		Trigger.StableInstanceId = Instance.StableInstanceId;
		Trigger.OwnerSeat = Instance.OwnerSeat;
		Trigger.PhaseOrder = 0;
		Trigger.Priority = Def->Priority;
		Trigger.SourceCategoryName = Instance.SourceCategoryName;
		Trigger.DefId = Instance.DefId;
		Trigger.EffectIndex = 0;
		Trigger.ListenTiming = TimingName;
		Trigger.bHasEffectTargetSeat = bHasTargetSeat;
		Trigger.EffectTargetSeat = TargetSeat;
		Queue.Add(Trigger);
	}

	for (const FPendingPassiveSkip& Pending : PendingSkips)
	{
		FHeroKillSkillEffects::AppendSkippedPassiveRecord(
			Battle,
			Pending.StableInstanceId,
			Pending.DefId,
			Pending.OwnerSeat,
			TimingName,
			Pending.Def,
			Pending.Reason);
	}

	if (Queue.GetOrdered().Num() == 0)
	{
		OutError.Reset();
		return true;
	}

	Queue.Sort(Battle.ActiveSeat >= 0 ? Battle.ActiveSeat : 0, Battle.GetSeatCount());
	const bool bYieldedOuterSkill = Battle.SkillTrigger.bActive;
	uint64 PrevSkillTriggerEventId = 0ULL;
	if (bYieldedOuterSkill)
	{
		PrevSkillTriggerEventId = Battle.SkillTrigger.EventId;
		Battle.ParentSkillTriggerStack.Add(Battle.SkillTrigger);
		Battle.SkillTrigger.Reset();
	}
	if (!LaunchTriggerQueue(Battle, TimingName, MoveTemp(Queue), bHasTargetSeat, TargetSeat, Modifiers, OutError))
	{
		return false;
	}
	if (bYieldedOuterSkill && Battle.OpenRequest.bOpen && Battle.SkillTrigger.bActive)
	{
		// S28A-R1-01：仅当嵌套时点队列异步挂起时，标记收尾须恢复下方嵌套业务帧；同步完成的强制技由原调用者推进。
		FHeroKillSkillTriggerContinuation* NewGroupRoot = &Battle.SkillTrigger;
		for (int32 Idx = Battle.ParentSkillTriggerStack.Num() - 1; Idx >= 0; --Idx)
		{
			if (Battle.ParentSkillTriggerStack[Idx].EventId == PrevSkillTriggerEventId)
			{
				break;
			}
			NewGroupRoot = &Battle.ParentSkillTriggerStack[Idx];
		}
		NewGroupRoot->bResumeOuterFrameOnFinish = true;
	}
	return true;
}
