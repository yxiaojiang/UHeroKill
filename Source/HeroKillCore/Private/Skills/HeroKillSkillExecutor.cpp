// 版权与工程归属：HeroKill
// 职责：实现 Step 20 技能执行器：主动技提交、被动强制/可选触发队列编排、正式伤害角色与目标解耦、失败隔离、概率判定与双模式计次落账。
// 依赖：HeroKillSkillExecutor.h、HeroKillBattle.h、HeroKillDamagePlay.h、HeroKillSkillEffects.h。
// 生命周期边界：所有状态变更严格走对局内部受控通道；预检失败或玩家放弃保证零扣费、零计次、零抽数，无合格监听者时零事件分配。

#include "Skills/HeroKillSkillExecutor.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Skills/HeroKillSkillChain.h"
#include "Skills/HeroKillSkillEffects.h"
#include "Skills/HeroKillVirtualCardConvert.h"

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

bool FHeroKillSkillExecutor::TryCommitActiveSkill(
	FHeroKillBattle& Battle,
	int32 Seat,
	const TArray<FHeroKillProbModifier>& Modifiers,
	FString& OutError)
{
	// 1. 统一行动闸门与意图归属校验。
	if (!Battle.EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("正式提交主动技能"), OutError))
	{
		return false;
	}
	if (!Battle.ActiveSkillIntent.bActive || Battle.ActiveSkillIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可提交的主动技能意图");
		return false;
	}

	const uint64 InstanceId = Battle.ActiveSkillIntent.StableInstanceId;
	const TArray<int32> CostCards = Battle.ActiveSkillIntent.CostEntityCardIds;
	const int32 TargetSeat = Battle.ActiveSkillIntent.TargetSeat;

	const FHeroKillSkillInstance* Instance = Battle.SkillRegistry.Find(InstanceId);
	if (Instance == nullptr || Instance->OwnerSeat != Seat)
	{
		OutError = TEXT("主动技能实例不存在或不属于当前行动方");
		return false;
	}
	const FHeroKillSkillDefinition* Def = Battle.FindSkillDefinition(Instance->DefId);
	if (Def == nullptr || !Def->bEnabled)
	{
		OutError = TEXT("主动技能定义缺失或未启用");
		return false;
	}
	if (Def->TriggerMode != EHeroKillSkillTriggerMode::Active)
	{
		OutError = TEXT("该技能不是主动技能，不能通过主动意图提交");
		return false;
	}
	FHeroKillSkillDefinition EffectiveDef;
	const FString ActiveTiming = TEXT("ActivePlayPhase");
	Battle.ResolveEffectiveSkillDefinition(*Instance, *Def, TargetSeat >= 0 ? TargetSeat : INDEX_NONE, EffectiveDef, &ActiveTiming);
	if (!FHeroKillSkillEffects::ValidateExecutableEffects(EffectiveDef, OutError)) return false;

	// 2. 提交确认点实时重验（只读，失败零变更）。
	FHeroKillSkillRecheckContext Context{ &Battle, TargetSeat >= 0, TargetSeat, 0ULL, ActiveTiming, true };
	FHeroKillSkillSkip Skip;
	if (!Battle.SkillRegistry.TryRecheck(InstanceId, Context, Skip))
	{
		OutError = Skip.Reason.IsEmpty() ? TEXT("主动技能确认重验未通过") : Skip.Reason;
		return false;
	}
	// Step 21：若为转化技（EFF_VIRTUAL_CARD_CONVERT），交由专用转化结算模块执行底牌锁定与目标牌派发。
	if (FHeroKillVirtualCardConvert::IsConversionSkill(EffectiveDef))
	{
		return FHeroKillVirtualCardConvert::TryCommitConversion(
			Battle, *Instance, EffectiveDef, CostCards, TargetSeat, Modifiers, OutError);
	}
	if (!FHeroKillSkillEffects::ValidateSkillCostCards(Battle, Seat, EffectiveDef, CostCards, OutError)) return false;

	// 3. 正式开启根操作并分配根事件帧。
	const FString CommandTag = FString::Printf(
		TEXT("CommitActiveSkill(Seat=%d,Inst=%llu,Def=%s,Target=%d)"),
		Seat,
		InstanceId,
		*Def->SkillId,
		TargetSeat);
	Battle.BeginRootOperation(CommandTag);
	uint64 RootEventId = 0ULL;
	if (!Battle.TryAllocateEventId(RootEventId, OutError))
	{
		return false;
	}
	FHeroKillEventFrame RootFrame;
	RootFrame.EventId = RootEventId;
	RootFrame.ParentEventId = 0ULL;
	Battle.EventStack.Add(RootFrame);
	Battle.RecordCommittedInput(CommandTag, true);

	// 正式提交后清空意图，避免重复提交。
	Battle.ActiveSkillIntent = FHeroKillActiveSkillIntent();

	// 准备好续体以承接可能出现的 SkillEffectTarget 挂起。
	Battle.SkillTrigger.Reset();
	Battle.SkillTrigger.bActive = true;
	Battle.SkillTrigger.bOwnsRootEvent = true;
	Battle.SkillTrigger.EventId = RootEventId;
	Battle.SkillTrigger.ListenTiming = TEXT("ActivePlayPhase");
	Battle.SkillTrigger.bHasBaseTargetSeat = (TargetSeat >= 0);
	Battle.SkillTrigger.BaseTargetSeat = TargetSeat;
	Battle.SkillTrigger.Modifiers = Modifiers;

	bool bSuspended = false;
	if (!ExecuteConfirmedSkill(
		Battle,
		*Instance,
		*Def,
		TEXT("ActivePlayPhase"),
		RootEventId,
		CostCards,
		TargetSeat >= 0,
		TargetSeat,
		Modifiers,
		bSuspended,
		OutError))
	{
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::BudgetExceeded && !Battle.bInternalFaulted)
		{
			Battle.MarkInternalFault(OutError);
		}
		return false;
	}

	if (bSuspended)
	{
		OutError.Reset();
		return true;
	}

	return FinishSkillTriggerContinuation(Battle, OutError);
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
	if (Battle.OpenRequest.bOpen || Battle.SkillTrigger.bActive)
	{
		OutError = TEXT("当前存在未完成的决策请求或活动技能触发队列");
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
		// 强制触发技被辅印加上选牌费用：已在正式结算事件栈内（如杀响应后时点）时隔离跳过，避免已提交响应进入内部故障；直接空栈调用时拒绝整批且零日志变更。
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

		// 单个尚不可执行的被动技能先暂存隔离记录，待整批受理通过后再落盘。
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

	// 整批受理已通过，此时再将单条不可执行监听者的隔离跳过记录写入日志与漏斗。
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
	return LaunchTriggerQueue(Battle, TimingName, MoveTemp(Queue), bHasTargetSeat, TargetSeat, Modifiers, OutError);
}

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
	if (Battle.OpenRequest.bOpen || Battle.SkillTrigger.bActive)
	{
		OutError = TEXT("当前存在未完成的决策请求或活动技能触发队列");
		return false;
	}

	// 1. 严格区分造成伤害后（AfterDealDamage，仅匹配伤害来源座位）与受到伤害后（AfterTakeDamage，仅匹配受伤座位）。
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

		// 2. 为该监听技能独立解析效果目标（避免把受伤座位强行塞给 Self 技能或延后选目标技能）。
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

		// 3. 在分配子事件前先执行资格重验：已禁用、不在位、阵亡或条件不满足的实例直接跳过，不占事件预算。
		FHeroKillSkillRecheckContext PreContext{ &Battle, bHasEffectTarget, EffectTargetSeat, 0ULL, Def->ListenTiming, false };
		FHeroKillSkillSkip Skip;
		if (!Battle.SkillRegistry.TryRecheck(Instance.StableInstanceId, PreContext, Skip)) continue;

		FHeroKillSkillDefinition EffectiveDef;
		Battle.ResolveEffectiveSkillDefinition(Instance, *Def, bHasEffectTarget ? EffectTargetSeat : INDEX_NONE, EffectiveDef, &Def->ListenTiming);
		// 4. 正式已提交伤害结算中的错误隔离：单个不支持费用或尚不可执行的监听者仅跳过自身，不中断伤害结算与其他合格技能。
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
	return LaunchTriggerQueue(Battle, TEXT("PostDamage"), MoveTemp(Queue), DamageTargetSeat >= 0, DamageTargetSeat, Modifiers, OutError);
}

bool FHeroKillSkillExecutor::LaunchTriggerQueue(
	FHeroKillBattle& Battle,
	const FString& SummaryTiming,
	FHeroKillSkillQueue&& Queue,
	bool bHasBaseTargetSeat,
	int32 BaseTargetSeat,
	const TArray<FHeroKillProbModifier>& Modifiers,
	FString& OutError)
{
	const bool bOwnsRoot = (Battle.EventStack.Num() == 0);
	uint64 TriggerEventId = 0ULL;
	if (bOwnsRoot)
	{
		const FString CommandTag = FString::Printf(TEXT("TriggerTiming(%s,Target=%d)"), *SummaryTiming, BaseTargetSeat);
		Battle.BeginRootOperation(CommandTag);
		if (!Battle.TryAllocateEventId(TriggerEventId, OutError))
		{
			return false;
		}
		FHeroKillEventFrame Frame;
		Frame.EventId = TriggerEventId;
		Frame.ParentEventId = 0ULL;
		Battle.EventStack.Add(Frame);
		Battle.RecordCommittedInput(CommandTag, true);
	}
	else
	{
		if (!Battle.TryPushChildEvent(OutError))
		{
			return false;
		}
		TriggerEventId = Battle.EventStack.Last().EventId;
	}

	Battle.SkillTrigger.Reset();
	Battle.SkillTrigger.bActive = true;
	Battle.SkillTrigger.bOwnsRootEvent = bOwnsRoot;
	Battle.SkillTrigger.EventId = TriggerEventId;
	Battle.SkillTrigger.ListenTiming = SummaryTiming;
	Battle.SkillTrigger.Queue = MoveTemp(Queue);
	Battle.SkillTrigger.Cursor = 0;
	Battle.SkillTrigger.bHasBaseTargetSeat = bHasBaseTargetSeat;
	Battle.SkillTrigger.BaseTargetSeat = BaseTargetSeat;
	Battle.SkillTrigger.BaseContextEventId = TriggerEventId;
	Battle.SkillTrigger.Modifiers = Modifiers;

	return AdvanceTriggerQueue(Battle, OutError);
}

bool FHeroKillSkillExecutor::TryBuildTriggerRecheckContext(
	const FHeroKillBattle& Battle,
	int32 TriggerIndex,
	FHeroKillSkillRecheckContext& OutContext)
{
	OutContext = FHeroKillSkillRecheckContext();
	const TArray<FHeroKillSkillTrigger>& Ordered = Battle.SkillTrigger.Queue.GetOrdered();
	if (!Ordered.IsValidIndex(TriggerIndex))
	{
		return false;
	}
	const FHeroKillSkillTrigger& Trigger = Ordered[TriggerIndex];
	OutContext.Battle = &Battle;
	OutContext.bHasTargetSeat = Trigger.bHasEffectTargetSeat;
	OutContext.TargetSeat = Trigger.EffectTargetSeat;
	OutContext.EventId = Battle.SkillTrigger.BaseContextEventId;
	OutContext.TriggerTiming = !Trigger.ListenTiming.IsEmpty() ? Trigger.ListenTiming : Battle.SkillTrigger.ListenTiming;
	return true;
}

bool FHeroKillSkillExecutor::AdvanceTriggerQueue(FHeroKillBattle& Battle, FString& OutError)
{
	while (Battle.SkillTrigger.bActive && Battle.SkillTrigger.Cursor < Battle.SkillTrigger.Queue.GetOrdered().Num())
	{
		const int32 Index = Battle.SkillTrigger.Cursor;
		const FHeroKillSkillTrigger& Trigger = Battle.SkillTrigger.Queue.GetOrdered()[Index];
		const FHeroKillSkillInstance* Instance = Battle.SkillRegistry.Find(Trigger.StableInstanceId);
		const FHeroKillSkillDefinition* Def = (Instance != nullptr) ? Battle.FindSkillDefinition(Instance->DefId) : nullptr;
		const FString EffectiveTiming = !Trigger.ListenTiming.IsEmpty() ? Trigger.ListenTiming : Battle.SkillTrigger.ListenTiming;

		// 1. 出队即将执行前重验（使用与预检/确认一致的共用上下文，失败跳过且零消耗）。
		FHeroKillSkillRecheckContext Context;
		FHeroKillSkillSkip Skip;
		if (!TryBuildTriggerRecheckContext(Battle, Index, Context)
			|| !Battle.SkillTrigger.Queue.TryPrepareExecute(Index, Battle.SkillRegistry, Context, Skip)
			|| Instance == nullptr || Def == nullptr)
		{
			FHeroKillSkillEffects::AppendSkippedPassiveRecord(
				Battle,
				Trigger.StableInstanceId,
				Trigger.DefId,
				Trigger.OwnerSeat,
				EffectiveTiming,
				Def,
				Skip.Reason.IsEmpty() ? TEXT("出队重验未通过") : Skip.Reason);
			Battle.SkillTrigger.Cursor += 1;
			continue;
		}

		// 1.5 Step 21：四元组去重防同事件重复触发 + 禁止重入策略校验。
		FString DedupSkipReason;
		if (!FHeroKillSkillChain::CanExecuteWithoutDedupOrReentry(Battle, Battle.SkillTrigger.EventId, Trigger, *Def, DedupSkipReason))
		{
			FHeroKillSkillEffects::AppendSkippedPassiveRecord(
				Battle,
				Trigger.StableInstanceId,
				Trigger.DefId,
				Trigger.OwnerSeat,
				EffectiveTiming,
				Def,
				DedupSkipReason);
			Battle.SkillTrigger.Cursor += 1;
			continue;
		}

		// 2. 被动可选技能（含概率可选技）：第一步必须先发出「是否发动技能」请求，不提前抽随机数。
		if (Def->TriggerMode == EHeroKillSkillTriggerMode::OptionalTrigger)
		{
			Battle.SkillTrigger.bWaitingConfirm = true;
			Battle.SkillTrigger.bWaitingEffectTarget = false;
			if (!Battle.TrySuspendForDecision(
				Instance->OwnerSeat,
				EHeroKillRequestKind::SkillConfirm,
				Battle.SkillTrigger.EventId,
				{ TEXT("Activate"), TEXT("Decline") },
				OutError))
			{
				return false;
			}
			Battle.OpenRequest.SkillInstanceId = Instance->StableInstanceId;
			Battle.OpenRequest.SkillDefId = Def->SkillId;
			Battle.OpenRequest.TargetSeat = Trigger.bHasEffectTargetSeat ? Trigger.EffectTargetSeat : -1;
			Battle.OpenRequest.AllowedTargetSeats.Reset();
			Battle.OpenRequest.AllowedBranches.Reset();
			OutError.Reset();
			return true;
		}

		// 3. 被动强制技能（锁定技）：不弹确认提示，直接进入锁定修正、计次、判定与结算。
		FHeroKillSkillChain::MarkExecutedDedup(Battle, Battle.SkillTrigger.EventId, Trigger, *Def);
		FHeroKillSkillChain::AppendTriggerTrace(Battle, Battle.SkillTrigger.EventId, EffectiveTiming, Trigger.DefId, Trigger.OwnerSeat);
		Battle.SkillTrigger.ExecutingInstanceId = Trigger.StableInstanceId;
		TArray<int32> AutoCostCards;
		bool bSuspendedForChoice = false;
		if (!ExecuteConfirmedSkill(
			Battle,
			*Instance,
			*Def,
			EffectiveTiming,
			Battle.SkillTrigger.EventId,
			AutoCostCards,
			Trigger.bHasEffectTargetSeat,
			Trigger.EffectTargetSeat,
			Battle.SkillTrigger.Modifiers,
			bSuspendedForChoice,
			OutError))
		{
			// 防御性兜底：若执行中发生异常，确保不遗留孤立的触发事件帧。
			if (Battle.MatchOutcome != EHeroKillMatchOutcome::BudgetExceeded && !Battle.bInternalFaulted)
			{
				FString CleanupError;
				FinishSkillTriggerContinuation(Battle, CleanupError);
			}
			return false;
		}

		if (bSuspendedForChoice)
		{
			OutError.Reset();
			return true;
		}

		Battle.SkillTrigger.Cursor += 1;
	}

	return FinishSkillTriggerContinuation(Battle, OutError);
}

bool FHeroKillSkillExecutor::ContinueAfterConfirmResponse(
	FHeroKillBattle& Battle,
	const FHeroKillResponse& Response,
	FString& OutError)
{
	if (!Battle.SkillTrigger.bActive || !Battle.SkillTrigger.bWaitingConfirm)
	{
		OutError = TEXT("没有正在等待确认的技能触发器");
		return false;
	}
	Battle.SkillTrigger.bWaitingConfirm = false;

	const int32 Index = Battle.SkillTrigger.Cursor;
	if (!Battle.SkillTrigger.Queue.GetOrdered().IsValidIndex(Index))
	{
		OutError = TEXT("技能触发队列游标越界");
		return false;
	}

	const FHeroKillSkillTrigger& Trigger = Battle.SkillTrigger.Queue.GetOrdered()[Index];
	const FHeroKillSkillInstance* Instance = Battle.SkillRegistry.Find(Trigger.StableInstanceId);
	const FHeroKillSkillDefinition* Def = (Instance != nullptr) ? Battle.FindSkillDefinition(Instance->DefId) : nullptr;
	const FString EffectiveTiming = !Trigger.ListenTiming.IsEmpty() ? Trigger.ListenTiming : Battle.SkillTrigger.ListenTiming;

	// 1. 玩家选择放弃发动：零扣费、零计次、零抽随机数、不进有效自然判定分母。
	if (Response.ChosenAction == TEXT("Decline"))
	{
		FHeroKillSkillExecutionRecord Record;
		Record.StableInstanceId = Trigger.StableInstanceId;
		Record.DefId = Trigger.DefId;
		Record.OwnerSeat = Trigger.OwnerSeat;
		Record.ListenTiming = EffectiveTiming;
		Record.TriggerMode = Def != nullptr ? Def->TriggerMode : EHeroKillSkillTriggerMode::OptionalTrigger;
		Record.bDeclined = true;
		Battle.SkillExecutionLog.Add(Record);

		if (Def != nullptr)
		{
			Battle.SkillFunnel.Record(
				FHeroKillSkillEffects::MakeFunnelKey(*Def, Def->BaseProbBp),
				EHeroKillFunnelPath::PlayerDeclined);
		}

		Battle.SkillTrigger.Cursor += 1;
		return AdvanceTriggerQueue(Battle, OutError);
	}

	// 2. 玩家确认发动：与 ValidateDecision 共用同一份当前触发器重验上下文执行确认前重验
	//    （若等待期间装备被拆/角色死亡/技能禁用/限次耗尽则安全跳过且零消耗）。
	FHeroKillSkillRecheckContext Context;
	FHeroKillSkillSkip Skip;
	if (!TryBuildTriggerRecheckContext(Battle, Index, Context)
		|| !Battle.SkillTrigger.Queue.TryPrepareConfirm(Index, Battle.SkillRegistry, Context, Skip)
		|| Instance == nullptr || Def == nullptr)
	{
		FHeroKillSkillEffects::AppendSkippedPassiveRecord(
			Battle,
			Trigger.StableInstanceId,
			Trigger.DefId,
			Trigger.OwnerSeat,
			EffectiveTiming,
			Def,
			Skip.Reason.IsEmpty() ? TEXT("确认前重验未通过") : Skip.Reason);

		Battle.SkillTrigger.Cursor += 1;
		return AdvanceTriggerQueue(Battle, OutError);
	}

	// 3. 复验通过：锁定修正、扣费、按策略落账计次、执行概率判定、成功后结算或挂起选目标。
	FHeroKillSkillChain::MarkExecutedDedup(Battle, Battle.SkillTrigger.EventId, Trigger, *Def);
	FHeroKillSkillChain::AppendTriggerTrace(Battle, Battle.SkillTrigger.EventId, EffectiveTiming, Trigger.DefId, Trigger.OwnerSeat);
	Battle.SkillTrigger.ExecutingInstanceId = Trigger.StableInstanceId;
	bool bSuspendedForChoice = false;
	if (!ExecuteConfirmedSkill(
		Battle,
		*Instance,
		*Def,
		EffectiveTiming,
		Battle.SkillTrigger.EventId,
		Response.CostEntityCardIds,
		Trigger.bHasEffectTargetSeat,
		Trigger.EffectTargetSeat,
		Battle.SkillTrigger.Modifiers,
		bSuspendedForChoice,
		OutError))
	{
		return false;
	}

	if (bSuspendedForChoice)
	{
		OutError.Reset();
		return true;
	}

	Battle.SkillTrigger.Cursor += 1;
	return AdvanceTriggerQueue(Battle, OutError);
}

bool FHeroKillSkillExecutor::ExecuteConfirmedSkill(
	FHeroKillBattle& Battle,
	const FHeroKillSkillInstance& Instance,
	const FHeroKillSkillDefinition& BaseDefinition,
	const FString& ListenTiming,
	uint64 EventId,
	const TArray<int32>& CostEntityCardIds,
	bool bHasPreboundTarget,
	int32 PreboundTargetSeat,
	const TArray<FHeroKillProbModifier>& Modifiers,
	bool& bOutSuspendedForChoice,
	FString& OutError)
{
	bOutSuspendedForChoice = false;

	// 1. 立即锁定本次修正并汇总最终阈值（槽位顺序无关定点 int64 流水线；含主印等级、辅印三类修正与合并同名贡献者加成）。
	FHeroKillSkillDefinition Def;
	const int32 SkillLevel = Battle.ResolveEffectiveSkillDefinition(
		Instance, BaseDefinition, bHasPreboundTarget ? PreboundTargetSeat : INDEX_NONE, Def, &ListenTiming);
	TArray<FHeroKillProbModifier> EffectiveModifiers = Modifiers;
	Battle.AppendSealProbabilityModifiers(Instance, bHasPreboundTarget ? PreboundTargetSeat : INDEX_NONE, EffectiveModifiers);
	const int32 MergedBonusBp = Battle.SkillRegistry.GetMergedActiveProbBonusBp(Battle, Instance);
	if (MergedBonusBp != 0)
	{
		FHeroKillProbModifier BonusMod;
		BonusMod.StableSourceKey = FString::Printf(TEXT("MergedSkill:%llu"), Instance.StableInstanceId);
		BonusMod.ModifierId = TEXT("MERGED_CONTRIBUTOR_BONUS");
		BonusMod.Op = 0;
		BonusMod.Amount = MergedBonusBp;
		EffectiveModifiers.Add(BonusMod);
	}
	FHeroKillProbPipelineResult PipelineResult;
	if (!FHeroKillProbPipeline::TryEvaluate(Def.BaseProbBp, EffectiveModifiers, PipelineResult, OutError))
	{
		return false;
	}

	// 2. 校验并支付费用牌（若配置了费用）。
	if (!FHeroKillSkillEffects::ValidateSkillCostCards(Battle, Instance.OwnerSeat, Def, CostEntityCardIds, OutError))
	{
		return false;
	}
	if (CostEntityCardIds.Num() > 0)
	{
		const uint64 MoveSeq = Battle.NextMoveBatchSeq;
		const FHeroKillDiscardResult Discarded = Battle.Zones.DiscardCards(Instance.OwnerSeat, CostEntityCardIds, MoveSeq);
		if (!Discarded.bSuccess)
		{
			OutError = Discarded.ErrorReason;
			return false;
		}
		Battle.NextMoveBatchSeq = MoveSeq + 1ULL;
		Battle.bRoundProgress = true;
	}

	// 3. 按发动计次（OnActivate）在确认扣费后、概率判定与子事件之前立即加 1。
	if (Def.CountPolicy == EHeroKillSkillCountPolicy::OnActivate)
	{
		if (!Battle.SkillRegistry.TryIncrementUsage(Instance.StableInstanceId, OutError))
		{
			return false;
		}
	}

	// 4. 执行万分比概率判定（支持测试夹具一次性强制注入；正式路径恒为自然判定）。
	FHeroKillPermyriadRequest RollRequest;
	RollRequest.Threshold = PipelineResult.Final;
	RollRequest.SkillId = Def.SkillId;
	RollRequest.EventId = FString::Printf(TEXT("%llu"), EventId);
#if WITH_DEV_AUTOMATION_TESTS
	if (Battle.bHasTestSkillRollOverride)
	{
		RollRequest.Force = Battle.TestSkillRollForce;
		RollRequest.ForcedSample = Battle.TestSkillRollSample;
		Battle.bHasTestSkillRollOverride = false;
		Battle.TestSkillRollForce = EHeroKillPermyriadForce::None;
		Battle.TestSkillRollSample = 0;
	}
#endif

	FHeroKillPermyriadResult RollResult;
	if (!FHeroKillPermyriad::TryRoll(Battle.Rng, RollRequest, Battle.SkillRollStats, RollResult, OutError))
	{
		return false;
	}

	// 5. 按成功计次（OnSuccess）仅在判定成功时加 1，且仍在派发后续子事件/目标选择前完成落账。
	if (RollResult.bSuccess && Def.CountPolicy == EHeroKillSkillCountPolicy::OnSuccess)
	{
		if (!Battle.SkillRegistry.TryIncrementUsage(Instance.StableInstanceId, OutError))
		{
			return false;
		}
	}

	const FHeroKillSkillInstance* UpdatedInstance = Battle.SkillRegistry.Find(Instance.StableInstanceId);

	FHeroKillSkillExecutionRecord Record;
	Record.StableInstanceId = Instance.StableInstanceId;
	Record.DefId = Def.SkillId;
	Record.OwnerSeat = Instance.OwnerSeat;
	Record.ListenTiming = ListenTiming;
	Record.TriggerMode = Def.TriggerMode;
	Record.bConfirmed = true;
	Record.FinalThreshold = PipelineResult.Final;
	Record.SkillLevel = SkillLevel;
	Record.bRollSuccess = RollResult.bSuccess;
	Record.bConsumedSkillStream = RollResult.bConsumedSkillStream;
	Record.bForcedTest = (RollResult.Kind == EHeroKillPermyriadKind::ForcedTest);
	Record.UsedThisTurnBeforeEffect = UpdatedInstance != nullptr ? UpdatedInstance->UsedThisTurn : 0;
	Record.UsedThisMatchBeforeEffect = UpdatedInstance != nullptr ? UpdatedInstance->UsedThisMatch : 0;
	Record.PaidCostCardIds = CostEntityCardIds;
	Record.LockedModifierLog = PipelineResult.Log;

	// 6. 判定失败：写入漏斗并结束本触发器，不请求后续目标或分支。
	if (!RollResult.bSuccess)
	{
		Battle.SkillFunnel.Record(
			FHeroKillSkillEffects::MakeFunnelKey(Def, PipelineResult.Final, Record.SkillLevel),
			Record.bForcedTest ? EHeroKillFunnelPath::ForcedTest : EHeroKillFunnelPath::NaturalFail);
		Battle.SkillExecutionLog.Add(Record);
		OutError.Reset();
		return true;
	}

	// 7. 判定成功：检查是否需要请求后续效果目标或分支选择（仅在判定成功后才请求）。
	const TArray<FString> AllowedBranches = FHeroKillSkillEffects::ExtractAllowedBranches(Def);
	const bool bNeedTargetSelection = FHeroKillSkillEffects::HasExplicitTargetChoiceParam(Def)
		|| (!bHasPreboundTarget && Def.TargetRule != TEXT("None"));
	const TArray<int32> AllowedTargets = bNeedTargetSelection
		? FHeroKillSkillEffects::CollectAllowedTargetSeats(Battle, Instance.OwnerSeat, Def.TargetRule)
		: TArray<int32>();

	const int32 LockedTarget = bHasPreboundTarget
		? PreboundTargetSeat
		: (Def.TargetRule == TEXT("Self") ? Instance.OwnerSeat : -1);

	if (AllowedBranches.Num() > 0 || (bNeedTargetSelection && AllowedTargets.Num() > 0))
	{
		Battle.SkillTrigger.bWaitingEffectTarget = true;
		Battle.SkillTrigger.bWaitingConfirm = false;
		Battle.SkillTrigger.bWaitingTargetSelection = (bNeedTargetSelection && AllowedTargets.Num() > 0);
		Battle.SkillTrigger.bWaitingBranchSelection = (AllowedBranches.Num() > 0);
		Record.ChosenTargetSeat = LockedTarget;
		Battle.SkillTrigger.PendingEffectRecord = Record;
		Battle.SkillTrigger.PendingEffectDefinition = MoveTemp(Def);
		if (!Battle.TrySuspendForDecision(
			Instance.OwnerSeat,
			EHeroKillRequestKind::SkillEffectTarget,
			EventId,
			{ TEXT("SelectTarget") },
			OutError))
		{
			return false;
		}
		Battle.OpenRequest.SkillInstanceId = Instance.StableInstanceId;
		Battle.OpenRequest.SkillDefId = Record.DefId;
		Battle.OpenRequest.AllowedTargetSeats = AllowedTargets;
		Battle.OpenRequest.AllowedBranches = AllowedBranches;
		bOutSuspendedForChoice = true;
		OutError.Reset();
		return true;
	}

	// 8. 无需后续交互选择：交由技能效果模块落地并写入漏斗（支持嵌套子时点挂起传播）。
	bool bChildSuspended = false;
	if (!FHeroKillSkillEffects::ApplyEffectsAndFinishRecord(Battle, Def, EventId, LockedTarget, FString(), Record, OutError, &bChildSuspended))
	{
		return false;
	}
	Battle.SkillExecutionLog.Add(Record);
	if (bChildSuspended)
	{
		bOutSuspendedForChoice = true;
	}
	OutError.Reset();
	return true;
}

bool FHeroKillSkillExecutor::ContinueAfterTargetResponse(
	FHeroKillBattle& Battle,
	const FHeroKillResponse& Response,
	FString& OutError)
{
	if (!Battle.SkillTrigger.bActive || !Battle.SkillTrigger.bWaitingEffectTarget)
	{
		OutError = TEXT("没有正在等待效果目标或分支选择的技能");
		return false;
	}
	const bool bUseResponseTarget = Battle.SkillTrigger.bWaitingTargetSelection;
	const bool bUseResponseBranch = Battle.SkillTrigger.bWaitingBranchSelection;
	Battle.SkillTrigger.bWaitingEffectTarget = false;
	Battle.SkillTrigger.bWaitingTargetSelection = false;
	Battle.SkillTrigger.bWaitingBranchSelection = false;

	FHeroKillSkillExecutionRecord Record = Battle.SkillTrigger.PendingEffectRecord;
	Battle.SkillTrigger.PendingEffectRecord = FHeroKillSkillExecutionRecord();

	TOptional<FHeroKillSkillDefinition> Def = MoveTemp(Battle.SkillTrigger.PendingEffectDefinition);
	Battle.SkillTrigger.PendingEffectDefinition.Reset();
	if (!Def.IsSet())
	{
		OutError = TEXT("局内缺少正在结算的技能定义");
		return false;
	}

	// 仅在请求显式开放对应字段时才读取响应字段，杜绝未开放字段改写已锁定目标或分支。
	const int32 ChosenTarget = bUseResponseTarget ? Response.ChosenTargetSeat : Record.ChosenTargetSeat;
	const FString ChosenBranch = bUseResponseBranch ? Response.ChosenBranch : FString();
	bool bChildSuspended = false;
	if (!FHeroKillSkillEffects::ApplyEffectsAndFinishRecord(
		Battle, *Def, Battle.SkillTrigger.EventId, ChosenTarget, ChosenBranch, Record, OutError, &bChildSuspended))
	{
		return false;
	}
	Battle.SkillExecutionLog.Add(Record);
	if (bChildSuspended)
	{
		OutError.Reset();
		return true;
	}

	// 主动技的队列为空，直接收尾；被动触发队列则推进下一条。
	if (Battle.SkillTrigger.Queue.GetOrdered().Num() == 0)
	{
		return FinishSkillTriggerContinuation(Battle, OutError);
	}
	Battle.SkillTrigger.Cursor += 1;
	return AdvanceTriggerQueue(Battle, OutError);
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

	// 同步子队列由原调用者推进；异步返回时由本层续体接管推进，二者只执行其一。
	if (Battle.ParentSkillTriggerStack.Num() > 0)
	{
		Battle.SkillTrigger = Battle.ParentSkillTriggerStack.Pop();
		const bool bAsyncResume = Battle.SkillTrigger.bResumeParentOnChildFinish;
		Battle.SkillTrigger.bResumeParentOnChildFinish = false;
		Battle.SkillTrigger.ExecutingInstanceId = 0ULL;
		if (bAsyncResume)
		{
			// 若父技能因嵌套子时点挂起而延后了辅印追加子效果，先在恢复后的原父事件栈顶完成执行与预算校验。
			if (Battle.SkillTrigger.bHasPendingAppendedEffects
				&& !FHeroKillSkillEffects::ResumePendingAppendedEffects(Battle, OutError))
			{
				return false;
			}
			// 同事件去重可能让多层队列共用事件帧，只有各自保存的队列游标不会被内层覆盖。
			// 主动技的空队列也由推进入口统一收尾。
			Battle.SkillTrigger.Cursor += 1;
			return AdvanceTriggerQueue(Battle, OutError);
		}
		OutError.Reset();
		return true;
	}

	// 若本次触发由正式伤害后事件挂起发起，子事件弹栈后统一交回伤害模块收尾杀/伤害父帧/锦囊流程。
	if (bResumeDamageParent || Battle.Strike.bActive || Battle.Trick.bWaitingDamage)
	{
		if (!FHeroKillDamagePlay::CompleteDeferredParent(Battle, bResumeDamageRootOwned, ResumeDamageRootEventId, OutError))
		{
			return false;
		}
	}

	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}
