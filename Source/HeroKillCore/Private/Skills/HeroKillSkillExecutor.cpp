// 版权与工程归属：HeroKill
// 职责：实现技能执行器核心调度（主动技提交、触发队列启动/推进、可选确认、效果目标选择与单条已确认技能执行）。
// 依赖：HeroKillSkillExecutor.h、HeroKillBattle.h、HeroKillSkillEffects.h。时点派发与伤害/收尾钩子已拆至独立单元。
// 生命周期边界：所有状态变更严格走对局内部受控通道；预检失败或放弃保证零扣费、零计次、零抽数。

#include "Skills/HeroKillSkillExecutor.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Skills/HeroKillSkillChain.h"
#include "Skills/HeroKillSkillEffects.h"
#include "Skills/HeroKillSkillInteraction.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Skills/HeroKillVirtualCardConvert.h"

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
	if (FHeroKillSkillInteraction::IsInteractionSkill(EffectiveDef))
	{
		return FHeroKillSkillInteraction::TryCommit(Battle, *Instance, EffectiveDef, TargetSeat, OutError);
	}
	bool bPayHp = false;
	bool bImitate = false;
	for (const FHeroKillEffectSpec& Effect : EffectiveDef.Effects)
	{
		bPayHp = bPayHp || Effect.HandlerId == TEXT("EFF_PAY_HP");
		bImitate = bImitate || Effect.HandlerId == TEXT("EFF_JIANXIONG_IMITATE");
	}
	if (bPayHp)
	{
		FHeroKillPlayerState* Actor = Battle.FindPlayerMutable(Seat);
		if (Actor == nullptr || Actor->CurrentHp < 2)
		{
			OutError = TEXT("支付体力后必须至少保留 1 点");
			return false;
		}
		Actor->ApplyResolutionHp(Actor->CurrentHp - 1, true);
		Battle.S28B.LastVitalityKind = TEXT("PayHp");
		Battle.S28B.bLastDamageFromAttackStrike = false;
		Battle.ActiveSkillIntent = FHeroKillActiveSkillIntent();
		if (!Battle.SkillRegistry.TryIncrementUsage(InstanceId, OutError))
		{
			return false;
		}
		OutError.Reset();
		return true;
	}
	if (bImitate)
	{
		if (Battle.S28B.LastActivePlaySeat != Seat || Battle.S28B.LastActivePlayCardId.IsEmpty()
			|| Battle.S28B.bLastActivePlayWasEquipment
			|| Battle.S28B.LastActivePlayRoundCount != Battle.RoundCount)
		{
			OutError = TEXT("没有可仿用的本回合主动出牌记录");
			return false;
		}
		if (CostCards.Num() != 1)
		{
			OutError = TEXT("仿用必须提交一张新底牌");
			return false;
		}
		const FHeroKillEntityCard* CostCard = Battle.Zones.FindEntityCard(CostCards[0]);
		if (CostCard == nullptr
			|| (CostCard->Location != FHeroKillCardLocation::MakeHand(Seat)
				&& !(CostCard->Location.Zone == EHeroKillCardZone::Equipment && CostCard->Location.OwnerSeat == Seat)))
		{
			OutError = TEXT("仿用底牌必须来自手牌或装备区");
			return false;
		}
		const FHeroKillCardDefinition* ImitatedDef = Battle.FindCardDefinition(Battle.S28B.LastActivePlayCardId);
		if (ImitatedDef == nullptr)
		{
			OutError = TEXT("被仿用的牌定义缺失");
			return false;
		}
		int32 DrawCount = 0;
		int32 EffectSeat = Seat;
		int32 DefaultResponder = INDEX_NONE;
		const bool bDrawTrick = ImitatedDef->Effects.Num() > 0
			&& ImitatedDef->Effects[0].HandlerId == TEXT("EFF_DRAW_CARDS");
		if (!bDrawTrick)
		{
			OutError = TEXT("最近主动结清的牌暂不支持仿用");
			return false;
		}
		if (bDrawTrick)
		{
			const FHeroKillEffectParamValue* DrawParam = ImitatedDef->Effects[0].Params.Find(TEXT("DrawCount"));
			if (DrawParam == nullptr || !DrawParam->TryGetInt(DrawCount) || DrawCount <= 0)
			{
				OutError = TEXT("被仿用摸牌锦囊缺少合法 DrawCount");
				return false;
			}
			if (ImitatedDef->MaxTargets == 0 && TargetSeat >= 0 && TargetSeat != Seat)
			{
				OutError = TEXT("自用摸牌锦囊不能指定其他座位为目标");
				return false;
			}
			if (ImitatedDef->MinTargets > 0 && TargetSeat < 0)
			{
				OutError = TEXT("被仿用锦囊必须指定合法目标座位");
				return false;
			}
			if (TargetSeat >= 0 && TargetSeat != Seat && !Battle.IsValidSeat(TargetSeat))
			{
				OutError = TEXT("仿用目标座位越界");
				return false;
			}
			EffectSeat = (TargetSeat >= 0) ? TargetSeat : Seat;
			const FHeroKillPlayerState* EffectPlayer = Battle.FindPlayer(EffectSeat);
			if (EffectPlayer == nullptr || !EffectPlayer->bAlive)
			{
				OutError = TEXT("摸牌目标不存在或已死亡");
				return false;
			}
			if (!ImitatedDef->ResponseCardIds.IsEmpty())
			{
				if (Battle.Trick.bActive || Battle.Dying.bActive)
				{
					OutError = TEXT("已有未结束的锦囊或濒死");
					return false;
				}
				DefaultResponder = (TargetSeat >= 0 && TargetSeat != Seat && ImitatedDef->MaxTargets > 0)
					? TargetSeat
					: Battle.FindDefaultOpponentSeat(Seat);
				if (!Battle.IsValidSeat(DefaultResponder))
				{
					OutError = TEXT("找不到可用的默认抵消响应座位");
					return false;
				}
			}
		}

		const FString CommandTag = FString::Printf(
			TEXT("Imitate(Seat=%d,Inst=%llu,Card=%s)"), Seat, InstanceId, *ImitatedDef->CardId);
		Battle.BeginRootOperation(CommandTag);
		uint64 EventId = 0ULL;
		if (!Battle.TryAllocateEventId(EventId, OutError))
		{
			return false;
		}

		FHeroKillCardMoveBatchRequest Consume;
		Consume.BatchEventId = EventId;
		Consume.ReasonTag = TEXT("ImitateCost");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CostCards[0];
		Item.FromLocation = CostCard->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Consume.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Consume);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			Battle.MarkInternalFault(OutError);
			return false;
		}

		FHeroKillEventFrame Frame;
		Frame.EventId = EventId;
		Frame.FrameKind = EHeroKillEventFrameKind::Trick;
		Frame.ParentEventId = 0ULL;
		Battle.EventStack.Add(Frame);
		Battle.bRoundProgress = true;
		Battle.RecordCommittedInput(CommandTag, true);
		Battle.ActiveSkillIntent = FHeroKillActiveSkillIntent();
		if (!Battle.SkillRegistry.TryIncrementUsage(InstanceId, OutError))
		{
			Battle.MarkInternalFault(OutError);
			return false;
		}
		return FHeroKillTrickPlay::TryExecuteLockedDrawTrick(
			Battle,
			EventId,
			Seat,
			*ImitatedDef,
			EHeroKillUsageMode::Imitate,
			{ CostCards[0] },
			EffectSeat,
			DefaultResponder,
			DrawCount,
			true,
			OutError);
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
	Battle.S28B.ResetOpportunityCancel();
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
			if (Battle.SkillTrigger.CancelledOptionalOwners.Contains(Instance->OwnerSeat)
				|| Battle.S28B.CancelledOptionalSeatsThisOpportunity.Contains(Instance->OwnerSeat))
			{
				Battle.SkillTrigger.Cursor += 1;
				continue;
			}

			int32 SameBegin = Index;
			int32 SameEnd = Index + 1;
			while (SameEnd < Battle.SkillTrigger.Queue.GetOrdered().Num())
			{
				const FHeroKillSkillTrigger& Next = Battle.SkillTrigger.Queue.GetOrdered()[SameEnd];
				const FHeroKillSkillInstance* NextInst = Battle.SkillRegistry.Find(Next.StableInstanceId);
				const FHeroKillSkillDefinition* NextDef = NextInst ? Battle.FindSkillDefinition(NextInst->DefId) : nullptr;
				if (Next.OwnerSeat != Trigger.OwnerSeat || Next.Priority != Trigger.Priority
					|| NextDef == nullptr || NextDef->TriggerMode != EHeroKillSkillTriggerMode::OptionalTrigger)
				{
					break;
				}
				SameEnd += 1;
			}
			const uint64 GroupKey = FHeroKillS28BBattleState::MakeSkillOrderGroupKey(
				Battle.SkillTrigger.EventId, Trigger.OwnerSeat, Trigger.Priority);
			if (!Battle.S28B.bWaitingSkillOrder
				&& !Battle.S28B.ResolvedSkillOrderGroups.Contains(GroupKey)
				&& SameEnd - SameBegin > 1)
			{
				Battle.S28B.bWaitingSkillOrder = true;
				Battle.S28B.SkillOrderOwnerSeat = Trigger.OwnerSeat;
				Battle.S28B.SkillOrderPriority = Trigger.Priority;
				Battle.S28B.SkillOrderEventId = Battle.SkillTrigger.EventId;
				Battle.S28B.SkillOrderBeginIndex = SameBegin;
				Battle.S28B.SkillOrderEndIndex = SameEnd;
				if (!Battle.TrySuspendForDecision(
					Trigger.OwnerSeat,
					EHeroKillRequestKind::SkillOrderChoice,
					Battle.SkillTrigger.EventId,
					{ TEXT("SubmitOrder") },
					OutError))
				{
					return false;
				}
				Battle.OpenRequest.PendingSkillInstanceIds.Reset();
				for (int32 OrderIndex = SameBegin; OrderIndex < SameEnd; ++OrderIndex)
				{
					Battle.OpenRequest.PendingSkillInstanceIds.Add(
						Battle.SkillTrigger.Queue.GetOrdered()[OrderIndex].StableInstanceId);
				}
				OutError.Reset();
				return true;
			}

			Battle.SkillTrigger.bWaitingConfirm = true;
			Battle.SkillTrigger.bWaitingEffectTarget = false;
			if (!Battle.TrySuspendForDecision(
				Instance->OwnerSeat,
				EHeroKillRequestKind::SkillConfirm,
				Battle.SkillTrigger.EventId,
				{ TEXT("Activate"), TEXT("Decline"), TEXT("Cancel") },
				OutError))
			{
				return false;
			}
			Battle.OpenRequest.SkillInstanceId = Instance->StableInstanceId;
			Battle.OpenRequest.SkillDefId = Def->SkillId;
			Battle.OpenRequest.DeclineConsequence = TEXT("仅放弃本项，继续询问其余可选技能");
			Battle.OpenRequest.CancelConsequence = TEXT("关闭本人本次机会全部剩余可选项，不影响他人、强制项或新机会");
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
	if (Response.ChosenAction == TEXT("Cancel"))
	{
		Battle.SkillTrigger.CancelledOptionalOwners.Add(Response.ResponderSeat);
		Battle.S28B.CancelledOptionalSeatsThisOpportunity.Add(Response.ResponderSeat);
		Battle.SkillTrigger.Cursor += 1;
		return AdvanceTriggerQueue(Battle, OutError);
	}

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
		FHeroKillCardMoveBatchRequest CostMove;
		CostMove.BatchEventId = MoveSeq;
		CostMove.ReasonTag = TEXT("SkillCost");
		for (const int32 CardId : CostEntityCardIds)
		{
			const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardId);
			if (Card == nullptr)
			{
				OutError = TEXT("费用牌不存在");
				return false;
			}
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = CardId;
			Item.FromLocation = Card->Location;
			Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			CostMove.Items.Add(Item);
		}
		const FHeroKillCardMoveResult Discarded = Battle.MoveCardsWithEquipment(CostMove);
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
	TArray<FString> AllowedBranches = FHeroKillSkillEffects::ExtractAllowedBranches(Def);
	const bool bNeedTargetSelection = FHeroKillSkillEffects::HasExplicitTargetChoiceParam(Def)
		|| (!bHasPreboundTarget && Def.TargetRule != TEXT("None"));
	const TArray<int32> AllowedTargets = bNeedTargetSelection
		? FHeroKillSkillEffects::CollectAllowedTargetSeats(Battle, Instance.OwnerSeat, Def.TargetRule)
		: TArray<int32>();

	const int32 LockedTarget = bHasPreboundTarget
		? PreboundTargetSeat
		: (Def.TargetRule == TEXT("Self") ? Instance.OwnerSeat : -1);
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		if (Effect.HandlerId == TEXT("EFF_DISCARD_TARGET_MOUNT") && Battle.IsValidSeat(LockedTarget))
		{
			const int32 Offensive = Battle.Zones.GetEquipmentCardInSlot(LockedTarget, EHeroKillEquipmentSlot::OffensiveHorse);
			const int32 Defensive = Battle.Zones.GetEquipmentCardInSlot(LockedTarget, EHeroKillEquipmentSlot::DefensiveHorse);
			if (Offensive != FHeroKillEntityCard::InvalidEntityCardId && Defensive != FHeroKillEntityCard::InvalidEntityCardId)
			{
				AllowedBranches.AddUnique(TEXT("OffensiveHorse"));
				AllowedBranches.AddUnique(TEXT("DefensiveHorse"));
			}
		}
	}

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
