// 版权与工程归属：HeroKill
// 职责：实现父子技能连锁压栈恢复、四元组去重拦截、禁止重入检查与超预算触发链追踪。
// 依赖：HeroKillSkillChain.h、HeroKillBattle.h、HeroKillSkillEffects.h、HeroKillSkillExecutor.h。
// 生命周期边界：子事件出栈后恰好恢复父事件下一游标一次；超预算时保持 BudgetExceeded 而不误标内部故障。

#include "Skills/HeroKillSkillChain.h"

#include "Battle/HeroKillBattle.h"
#include "Skills/HeroKillSkillEffects.h"
#include "Skills/HeroKillSkillExecutor.h"

FString FHeroKillSkillChain::MakeDedupKey(
	uint64 EventId,
	uint64 StableInstanceId,
	int32 EffectIndex,
	EHeroKillSkillJudgmentUnit JudgmentUnit)
{
	return FString::Printf(
		TEXT("%llu:%llu:%d:%u"),
		EventId,
		StableInstanceId,
		EffectIndex,
		static_cast<uint32>(JudgmentUnit));
}

bool FHeroKillSkillChain::CanExecuteWithoutDedupOrReentry(
	const FHeroKillBattle& Battle,
	uint64 EventId,
	const FHeroKillSkillTrigger& Trigger,
	const FHeroKillSkillDefinition& Def,
	FString& OutSkipReason)
{
	const FString Key = MakeDedupKey(EventId, Trigger.StableInstanceId, Trigger.EffectIndex, Def.JudgmentUnit);
	if (Battle.TriggeredSkillDedupKeys.Contains(Key))
	{
		OutSkipReason = TEXT("同一事件已触发过该技能效果，按四元组去重跳过");
		return false;
	}

	if (Def.ReentryPolicy == EHeroKillSkillReentryPolicy::Deny)
	{
		for (const FHeroKillSkillTriggerContinuation& Parent : Battle.ParentSkillTriggerStack)
		{
			if (Parent.ExecutingInstanceId == Trigger.StableInstanceId)
			{
				OutSkipReason = TEXT("技能重入策略为禁止重入，跳过嵌套重复触发");
				return false;
			}
		}
	}

	OutSkipReason.Reset();
	return true;
}

void FHeroKillSkillChain::MarkExecutedDedup(
	FHeroKillBattle& Battle,
	uint64 EventId,
	const FHeroKillSkillTrigger& Trigger,
	const FHeroKillSkillDefinition& Def)
{
	const FString Key = MakeDedupKey(EventId, Trigger.StableInstanceId, Trigger.EffectIndex, Def.JudgmentUnit);
	Battle.TriggeredSkillDedupKeys.Add(Key);
}

void FHeroKillSkillChain::AppendTriggerTrace(
	FHeroKillBattle& Battle,
	uint64 EventId,
	const FString& TimingName,
	const FString& DefId,
	int32 OwnerSeat)
{
	Battle.CurrentOperationTriggerTrace.Add(FString::Printf(
		TEXT("Event=%llu|Timing=%s|Skill=%s|Seat=%d"),
		EventId,
		*TimingName,
		*DefId,
		OwnerSeat));
}

bool FHeroKillSkillChain::TryTriggerNestedTiming(
	FHeroKillBattle& Battle,
	const FString& TimingName,
	bool bHasTargetSeat,
	int32 TargetSeat,
	bool bReuseSameEventId,
	uint64 ParentEventId,
	bool& bOutChildSuspended,
	FString& OutError)
{
	bOutChildSuspended = false;
	if (Battle.bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障状态，拒绝嵌套触发 %s：%s"), *TimingName, *Battle.InternalFaultReason);
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，拒绝嵌套触发技能");
		return false;
	}
	if (TimingName.IsEmpty())
	{
		OutError = TEXT("嵌套监听时点名称不能为空");
		return false;
	}

	// 1. 收集当前时点下通过资格重验且可执行的候选技能。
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

		FHeroKillSkillRecheckContext PreContext;
		PreContext.Battle = &Battle;
		PreContext.bHasTargetSeat = bHasTargetSeat;
		PreContext.TargetSeat = TargetSeat;
		PreContext.EventId = ParentEventId;
		PreContext.TriggerTiming = TimingName;
		PreContext.bEnforceExecutableAndMandatoryCost = false;
		FHeroKillSkillSkip Skip;
		if (!Battle.SkillRegistry.TryRecheck(Instance.StableInstanceId, PreContext, Skip))
		{
			continue;
		}

		FHeroKillSkillDefinition EffectiveDef;
		Battle.ResolveEffectiveSkillDefinition(Instance, *Def, bHasTargetSeat ? TargetSeat : INDEX_NONE, EffectiveDef, &TimingName);
		if (EffectiveDef.TriggerMode == EHeroKillSkillTriggerMode::MandatoryTrigger
			&& (EffectiveDef.Cost.CardCount > 0 || EffectiveDef.Cost.DiscardCount > 0))
		{
			FHeroKillSkillEffects::AppendSkippedPassiveRecord(
				Battle, Instance.StableInstanceId, Instance.DefId, Instance.OwnerSeat, TimingName, Def,
				FString::Printf(TEXT("强制触发技能 %s 不支持需要玩家选牌的费用配置"), *Def->SkillId));
			continue;
		}
		FString EffectError;
		if (!FHeroKillSkillEffects::ValidateExecutableEffects(EffectiveDef, EffectError))
		{
			FHeroKillSkillEffects::AppendSkippedPassiveRecord(
				Battle, Instance.StableInstanceId, Instance.DefId, Instance.OwnerSeat, TimingName, Def, EffectError);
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

	if (Queue.GetOrdered().Num() == 0)
	{
		OutError.Reset();
		return true;
	}

	Queue.Sort(Battle.ActiveSeat >= 0 ? Battle.ActiveSeat : 0, Battle.GetSeatCount());

	// 2. 压栈保存父技能续体，并在父事件帧记下“下一游标 = Cursor + 1”。
	int32 SavedParentIndex = INDEX_NONE;
	if (Battle.SkillTrigger.bActive)
	{
		if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == Battle.SkillTrigger.EventId)
		{
			Battle.TrySetResumeCursor(Battle.SkillTrigger.EventId, Battle.SkillTrigger.Cursor + 1, OutError);
		}
		SavedParentIndex = Battle.ParentSkillTriggerStack.Add(Battle.SkillTrigger);
	}

	// 3. 只有新建子事件才扣预算。同事件去重测试复用父帧和事件号，不另计一次。
	uint64 ChildEventId = ParentEventId;
	if (!bReuseSameEventId)
	{
		if (!Battle.TryPushChildEvent(OutError))
		{
			// 预算超限时直接返回 false，不误标内部故障，保留 BudgetDiagnostic。
			if (SavedParentIndex != INDEX_NONE)
			{
				Battle.SkillTrigger = Battle.ParentSkillTriggerStack.Pop();
			}
			return false;
		}
		ChildEventId = Battle.EventStack.Last().EventId;
	}

	Battle.SkillTrigger.Reset();
	Battle.SkillTrigger.bActive = true;
	Battle.SkillTrigger.bOwnsRootEvent = false;
	Battle.SkillTrigger.bReusedParentEventFrame = bReuseSameEventId;
	Battle.SkillTrigger.EventId = ChildEventId;
	Battle.SkillTrigger.ListenTiming = TimingName;
	Battle.SkillTrigger.Queue = MoveTemp(Queue);
	Battle.SkillTrigger.Cursor = 0;
	Battle.SkillTrigger.bHasBaseTargetSeat = bHasTargetSeat;
	Battle.SkillTrigger.BaseTargetSeat = TargetSeat;
	Battle.SkillTrigger.BaseContextEventId = ChildEventId;

	if (!FHeroKillSkillExecutor::AdvanceTriggerQueue(Battle, OutError))
	{
		return false;
	}

	// 4. 若子队列挂起等待玩家响应，标记父续体在子队列异步收尾后自动恢复。
	if (Battle.OpenRequest.bOpen && Battle.SkillTrigger.bActive)
	{
		bOutChildSuspended = true;
		// 深层子队列可能继续压栈并触发数组扩容，只能按本层压栈时的下标回写。
		if (Battle.ParentSkillTriggerStack.IsValidIndex(SavedParentIndex))
		{
			Battle.ParentSkillTriggerStack[SavedParentIndex].bResumeParentOnChildFinish = true;
		}
	}

	OutError.Reset();
	return true;
}
