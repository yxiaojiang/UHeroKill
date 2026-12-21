// 版权与工程归属：HeroKill
// 职责：实现受伤濒死与摸弃联动相关技能派发（TryDispatchPostDamage）及技能触发续体收尾（经统一栈顶路由恢复父帧）。
// 依赖：HeroKillSkillExecutor.h、HeroKillBattle.h、HeroKillDamagePlay.h、HeroKillSkillEffects.h。
// 生命周期边界：严格区分伤害来源与受伤座位；子队列收尾时优先经 ResumeTopFrame 恢复父帧，杜绝依赖全局标志猜测。

#include "Skills/HeroKillSkillExecutor.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Skills/HeroKillSkillEffects.h"

bool FHeroKillSkillExecutor::TryDispatchPostDamage(
	FHeroKillBattle& Battle,
	int32 DamageSourceSeat,
	int32 DamageTargetSeat,
	const TArray<FHeroKillProbModifier>& Modifiers,
	FString& OutError)
{
	if (Battle.bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障封口状态，拒绝派发伤害后技能：%s"), *Battle.InternalFaultReason);
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，拒绝派发伤害后技能");
		return false;
	}
	if (Battle.OpenRequest.bOpen)
	{
		OutError = TEXT("当前存在未完成的决策请求，拒绝派发伤害后技能");
		return false;
	}
	if (Battle.SkillTrigger.bActive && Battle.SkillTrigger.bWaitingConfirm)
	{
		// S28A-R1-01：外层受伤技能确认已合法让位给嵌套子事件时，仅当子事件产生新监听者时压栈保存外层。
	}
	else if (Battle.SkillTrigger.bActive)
	{
		OutError = TEXT("当前存在未完成的活动技能触发队列");
		return false;
	}

	// 1. 严格区分造成伤害后（AfterDealDamage）与受到伤害后（AfterTakeDamage）。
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

		bool bRoleMatched = false;
		int32 PhaseOrder = 0;
		if (Def->ListenTiming == TEXT("AfterDealDamage"))
		{
			bRoleMatched = (DamageSourceSeat >= 0 && Instance.OwnerSeat == DamageSourceSeat);
			PhaseOrder = 0;
		}
		else if (Def->ListenTiming == TEXT("AfterTakeDamage"))
		{
			bRoleMatched = (DamageTargetSeat >= 0 && Instance.OwnerSeat == DamageTargetSeat);
			PhaseOrder = 1;
		}
		if (!bRoleMatched)
		{
			continue;
		}

		bool bHasEffectTarget = false;
		int32 EffectTargetSeat = -1;
		FHeroKillSkillEffects::ResolveDamageSkillEffectTarget(
			*Def,
			Instance.OwnerSeat,
			Def->ListenTiming,
			DamageSourceSeat,
			DamageTargetSeat,
			bHasEffectTarget,
			EffectTargetSeat);

		FHeroKillSkillRecheckContext PreContext{ &Battle, bHasEffectTarget, EffectTargetSeat, 0ULL, Def->ListenTiming, false };
		FHeroKillSkillSkip Skip;
		if (!Battle.SkillRegistry.TryRecheck(Instance.StableInstanceId, PreContext, Skip)) continue;

		FHeroKillSkillDefinition EffectiveDef;
		Battle.ResolveEffectiveSkillDefinition(Instance, *Def, bHasEffectTarget ? EffectTargetSeat : INDEX_NONE, EffectiveDef, &Def->ListenTiming);
		if (EffectiveDef.TriggerMode == EHeroKillSkillTriggerMode::MandatoryTrigger
			&& (EffectiveDef.Cost.CardCount > 0 || EffectiveDef.Cost.DiscardCount > 0))
		{
			FHeroKillSkillEffects::AppendSkippedPassiveRecord(
				Battle, Instance.StableInstanceId, Instance.DefId, Instance.OwnerSeat, Def->ListenTiming, Def,
				FString::Printf(TEXT("强制触发技能 %s 不支持需要玩家选牌的费用配置"), *Def->SkillId));
			continue;
		}

		FString EffectError;
		if (!FHeroKillSkillEffects::ValidateExecutableEffects(EffectiveDef, EffectError))
		{
			FHeroKillSkillEffects::AppendSkippedPassiveRecord(
				Battle,
				Instance.StableInstanceId,
				Instance.DefId,
				Instance.OwnerSeat,
				Def->ListenTiming,
				Def,
				EffectError);
			continue;
		}

		FHeroKillSkillTrigger Trigger;
		Trigger.StableInstanceId = Instance.StableInstanceId;
		Trigger.OwnerSeat = Instance.OwnerSeat;
		Trigger.PhaseOrder = PhaseOrder;
		Trigger.Priority = Def->Priority;
		Trigger.SourceCategoryName = Instance.SourceCategoryName;
		Trigger.DefId = Instance.DefId;
		Trigger.EffectIndex = 0;
		Trigger.ListenTiming = Def->ListenTiming;
		Trigger.bHasEffectTargetSeat = bHasEffectTarget;
		Trigger.EffectTargetSeat = EffectTargetSeat;
		Queue.Add(Trigger);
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
	if (!LaunchTriggerQueue(Battle, TEXT("PostDamage"), MoveTemp(Queue), DamageTargetSeat >= 0, DamageTargetSeat, Modifiers, OutError))
	{
		return false;
	}
	if (bYieldedOuterSkill && Battle.OpenRequest.bOpen && Battle.SkillTrigger.bActive)
	{
		// S28A-R1-01：仅当新队列异步挂起时标记收尾须恢复其下方的嵌套业务帧（如反击 Strike）；同步完成的强制技由原调用者推进。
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

bool FHeroKillSkillExecutor::FinishSkillTriggerContinuation(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.SkillTrigger.bActive)
	{
		OutError.Reset();
		return true;
	}

	const bool bOwnsRoot = Battle.SkillTrigger.bOwnsRootEvent;
	const bool bReusedParentFrame = Battle.SkillTrigger.bReusedParentEventFrame;
	const uint64 EventId = Battle.SkillTrigger.EventId;
	const bool bResumeDamageParent = Battle.SkillTrigger.bResumeDamageParentOnFinish;
	const bool bResumeDamageRootOwned = Battle.SkillTrigger.bResumeDamageRootOwned;
	const uint64 ResumeDamageRootEventId = Battle.SkillTrigger.ResumeDamageRootEventId;
	const bool bResumeOuterFrame = Battle.SkillTrigger.bResumeOuterFrameOnFinish;
	Battle.SkillTrigger.Reset();

	if (bOwnsRoot)
	{
		if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
		{
			Battle.EventStack.Pop();
		}
		Battle.EndRootOperation();
		OutError.Reset();
		return true;
	}

	if (!bReusedParentFrame && Battle.EventStack.Num() >= 2 && Battle.EventStack.Last().EventId == EventId)
	{
		if (!Battle.TryPopChildEvent(OutError))
		{
			return false;
		}
	}

	// 同步子队列由原调用者推进；异步父子链由 bAsyncResume 推进；嵌套于已让位外层 SkillConfirm 上的异步队列由 bResumeOuterFrame 恢复下方业务帧。
	if (Battle.ParentSkillTriggerStack.Num() > 0)
	{
		Battle.SkillTrigger = Battle.ParentSkillTriggerStack.Pop();
		const bool bAsyncResume = Battle.SkillTrigger.bResumeParentOnChildFinish;
		Battle.SkillTrigger.bResumeParentOnChildFinish = false;
		Battle.SkillTrigger.ExecutingInstanceId = 0ULL;
		if (bAsyncResume)
		{
			if (Battle.SkillTrigger.bHasPendingAppendedEffects
				&& !FHeroKillSkillEffects::ResumePendingAppendedEffects(Battle, OutError))
			{
				return false;
			}
			Battle.SkillTrigger.Cursor += 1;
			return AdvanceTriggerQueue(Battle, OutError);
		}
		if (!bResumeOuterFrame)
		{
			OutError.Reset();
			return true;
		}
	}

	// S28A-R1-01：统一由栈顶 FrameKind + EventId + ResumeCursor 路由恢复父帧，不靠全局 Strike/Trick 标志兜底。
	if (bResumeDamageParent)
	{
		if (!FHeroKillDamagePlay::CompleteDeferredParent(Battle, bResumeDamageRootOwned, ResumeDamageRootEventId, OutError))
		{
			return false;
		}
	}
	else if (Battle.EventStack.Num() > 0 && !Battle.OpenRequest.bOpen && Battle.MatchOutcome == EHeroKillMatchOutcome::None)
	{
		if (!Battle.ResumeTopFrame(OutError))
		{
			return false;
		}
	}

	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}
