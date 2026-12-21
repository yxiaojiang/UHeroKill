// 版权与工程归属：HeroKill
// 职责：实现待确认意图、跨挂起操作级事件预算、异常封口、事件栈压弹（带 FrameKind 与一次性结果传递）及轮末终局。
// 依赖：HeroKillBattle.h、杀/锦囊/技能执行器头文件。预检与恢复路由已拆分至 HeroKillDecisionPrecheck.cpp 与 HeroKillEventResumeRouter.cpp。
// 生命周期边界：预检失败零变更；提交后不可恢复失败立即内部故障封口；预算超限置 BudgetExceeded。

#include "Battle/HeroKillBattle.h"

#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Skills/HeroKillSkillExecutor.h"
#include "Skills/HeroKillVirtualCardConvert.h"

const FHeroKillEventFrame* FHeroKillBattle::GetEventFrame(int32 Index) const
{
	if (Index < 0 || Index >= EventStack.Num())
	{
		return nullptr;
	}
	return &EventStack[Index];
}

const FHeroKillDecisionRequest* FHeroKillBattle::GetOpenRequest() const
{
	return OpenRequest.bOpen ? &OpenRequest : nullptr;
}

bool FHeroKillBattle::TrySetPlayIntent(int32 Seat, int32 CardEntityId, int32 TargetSeat, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("选择出牌意图"), OutError))
	{
		return false;
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardEntityId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Seat))
	{
		OutError = TEXT("选中的实体牌不在当前行动方手牌中");
		return false;
	}
	PlayIntent.bActive = true;
	PlayIntent.ActorSeat = Seat;
	PlayIntent.CardEntityId = CardEntityId;
	PlayIntent.TargetSeat = TargetSeat;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryCancelPlayIntent(int32 Seat, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("取消出牌意图"), OutError))
	{
		return false;
	}
	if (!PlayIntent.bActive || PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可取消的出牌意图");
		return false;
	}
	PlayIntent = FHeroKillPlayIntent();
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryCommitPlayIntent(int32 Seat, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("正式提交出牌意图"), OutError))
	{
		return false;
	}
	if (!PlayIntent.bActive || PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可提交的出牌意图");
		return false;
	}
	const int32 CardEntityId = PlayIntent.CardEntityId;
	TArray<int32> TargetSeats;
	if (PlayIntent.TargetSeat >= 0)
	{
		TargetSeats.Add(PlayIntent.TargetSeat);
	}
	if (!FHeroKillCardPlayDispatcher::TryPlayCard(*this, Seat, CardEntityId, TargetSeats, OutError))
	{
		return false;
	}
	PlayIntent = FHeroKillPlayIntent();
	return true;
}

bool FHeroKillBattle::TrySetActiveSkillIntent(
	int32 Seat,
	uint64 StableInstanceId,
	const TArray<int32>& CostEntityCardIds,
	int32 TargetSeat,
	FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("选择主动技能意图"), OutError))
	{
		return false;
	}
	const FHeroKillSkillInstance* Instance = SkillRegistry.Find(StableInstanceId);
	if (Instance == nullptr || Instance->OwnerSeat != Seat)
	{
		OutError = TEXT("选中的技能实例不存在或不属于当前行动方");
		return false;
	}
	const FHeroKillSkillDefinition* Def = FindSkillDefinition(Instance->DefId);
	if (Def == nullptr || !Def->bEnabled)
	{
		OutError = TEXT("选中的技能定义缺失或未启用");
		return false;
	}
	if (Def->TriggerMode != EHeroKillSkillTriggerMode::Active)
	{
		OutError = TEXT("只有主动技能可以在出牌阶段设置发动意图");
		return false;
	}
	FHeroKillSkillDefinition EffectiveDef;
	// 显式目标座位仅允许 INDEX_NONE（-1，表示无目标）或本局有效座位号，拒绝 -2 / 越界座位。
	if (TargetSeat != INDEX_NONE && !IsValidSeat(TargetSeat))
	{
		OutError = FString::Printf(TEXT("主动技能目标座位 %d 越界（允许 -1 表示无目标或 0..%d）"), TargetSeat, Players.Num() - 1);
		return false;
	}
	const FString ActiveTiming = TEXT("ActivePlayPhase");
	ResolveEffectiveSkillDefinition(*Instance, *Def, TargetSeat >= 0 ? TargetSeat : INDEX_NONE, EffectiveDef, &ActiveTiming);
	if (!FHeroKillSkillExecutor::ValidateExecutableEffects(EffectiveDef, OutError))
	{
		return false;
	}
	FHeroKillSkillRecheckContext Context;
	Context.Battle = this;
	Context.bHasTargetSeat = (TargetSeat >= 0);
	Context.TargetSeat = TargetSeat;
	Context.TriggerTiming = ActiveTiming;
	FHeroKillSkillSkip Skip;
	if (!SkillRegistry.TryRecheck(StableInstanceId, Context, Skip))
	{
		OutError = Skip.Reason.IsEmpty() ? TEXT("主动技能发动条件、限次或费用不满足") : Skip.Reason;
		return false;
	}
	if (FHeroKillVirtualCardConvert::IsConversionSkill(EffectiveDef))
	{
		if (!FHeroKillVirtualCardConvert::ValidatePrecheck(*this, Seat, EffectiveDef, CostEntityCardIds, TargetSeat, OutError))
		{
			return false;
		}
	}
	else if (!FHeroKillSkillExecutor::ValidateSkillCostCards(*this, Seat, EffectiveDef, CostEntityCardIds, OutError))
	{
		return false;
	}

	ActiveSkillIntent.bActive = true;
	ActiveSkillIntent.ActorSeat = Seat;
	ActiveSkillIntent.StableInstanceId = StableInstanceId;
	ActiveSkillIntent.CostEntityCardIds = CostEntityCardIds;
	ActiveSkillIntent.TargetSeat = TargetSeat;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryCancelActiveSkillIntent(int32 Seat, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("取消主动技能意图"), OutError))
	{
		return false;
	}
	if (!ActiveSkillIntent.bActive || ActiveSkillIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可取消的主动技能意图");
		return false;
	}
	ActiveSkillIntent = FHeroKillActiveSkillIntent();
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryCommitActiveSkillIntent(int32 Seat, FString& OutError)
{
	const TArray<FHeroKillProbModifier> EmptyModifiers;
	return TryCommitActiveSkillIntent(Seat, EmptyModifiers, OutError);
}

bool FHeroKillBattle::TryCommitActiveSkillIntent(
	int32 Seat,
	const TArray<FHeroKillProbModifier>& Modifiers,
	FString& OutError)
{
	return FHeroKillSkillExecutor::TryCommitActiveSkill(*this, Seat, Modifiers, OutError);
}

void FHeroKillBattle::BeginRootOperation(const FString& RootCommand)
{
	if (!bOperationActive)
	{
		bOperationActive = true;
		CurrentOperationRootCommand = RootCommand;
		bCurrentRootCommandRecorded = false;
		CurrentOperationEventChain.Reset();
		CurrentOperationTriggerTrace.Reset();
		CurrentOperationInputs.Reset();
		TriggeredSkillDedupKeys.Reset();
		if (!RootCommand.IsEmpty())
		{
			CurrentOperationInputs.Add(RootCommand);
		}
	}
}

void FHeroKillBattle::RecordCommittedInput(const FString& Entry, bool bIsRootCommand)
{
	if (Entry.IsEmpty())
	{
		return;
	}
	BattleInputHistory.Add(Entry);
	if (bIsRootCommand)
	{
		bCurrentRootCommandRecorded = true;
		if (bOperationActive && CurrentOperationInputs.Num() == 0)
		{
			CurrentOperationInputs.Add(Entry);
		}
		return;
	}
	if (bOperationActive)
	{
		CurrentOperationInputs.Add(Entry);
	}
}

FString FHeroKillBattle::FormatQuotedStringList(const TArray<FString>& Items)
{
	FString Result;
	Result.AppendInt(Items.Num());
	Result.Append(TEXT(":["));
	for (int32 ItemIdx = 0; ItemIdx < Items.Num(); ++ItemIdx)
	{
		if (ItemIdx > 0)
		{
			Result.AppendChar(TEXT(','));
		}
		Result.AppendChar(TEXT('"'));
		const FString& Item = Items[ItemIdx];
		const int32 Length = Item.Len();
		for (int32 CharIdx = 0; CharIdx < Length; ++CharIdx)
		{
			const TCHAR Ch = Item[CharIdx];
			switch (Ch)
			{
			case TEXT('\\'): Result.Append(TEXT("\\\\")); break;
			case TEXT('"'): Result.Append(TEXT("\\\"")); break;
			case TEXT('\r'): Result.Append(TEXT("\\r")); break;
			case TEXT('\n'): Result.Append(TEXT("\\n")); break;
			case TCHAR(0): Result.Append(TEXT("\\u0000")); break;
			default: Result.AppendChar(Ch); break;
			}
		}
		Result.AppendChar(TEXT('"'));
	}
	Result.AppendChar(TEXT(']'));
	return Result;
}

bool FHeroKillBattle::CheckEventBudget(int32 NeededEvents, FString& OutError)
{
	if (bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障封口状态：%s"), *InternalFaultReason);
		return false;
	}
	if (MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停");
		return false;
	}
	if (NeededEvents <= 0)
	{
		return true;
	}
	if (OperationEventCount + NeededEvents > EventStackBudget)
	{
		MatchOutcome = EHeroKillMatchOutcome::BudgetExceeded;
		OpenRequest.bOpen = false;
		SuspendedRequests.Reset();

		BudgetDiagnostic = FHeroKillBudgetDiagnostic();
		BudgetDiagnostic.bValid = true;
		BudgetDiagnostic.BattleId = BattleId;
		BudgetDiagnostic.BattleSeed = BattleSeed;
		BudgetDiagnostic.ShuffleRngDraws = Rng.GetShuffleStream().GetRawDrawsConsumed();
		BudgetDiagnostic.SkillRngDraws = Rng.GetSkillStream().GetRawDrawsConsumed();
		BudgetDiagnostic.AiRngDraws = Rng.GetAiStream().GetRawDrawsConsumed();
		BudgetDiagnostic.ActiveSeat = ActiveSeat;
		BudgetDiagnostic.Phase = static_cast<uint8>(Phase);
		BudgetDiagnostic.OperationEventCount = OperationEventCount;
		BudgetDiagnostic.NeededEvents = NeededEvents;
		BudgetDiagnostic.EventStackBudget = EventStackBudget;
		BudgetDiagnostic.RootCommand = CurrentOperationRootCommand;
		BudgetDiagnostic.OperationEventChain = CurrentOperationEventChain;
		BudgetDiagnostic.TriggerEventTrace = CurrentOperationTriggerTrace;
		BudgetDiagnostic.OperationInputs = CurrentOperationInputs;
		BudgetDiagnostic.InputSequence = BattleInputHistory;
		if (const FHeroKillPlayerState* P0 = FindPlayer(0))
		{
			BudgetDiagnostic.Seat0Hp = P0->CurrentHp;
		}
		if (const FHeroKillPlayerState* P1 = FindPlayer(1))
		{
			BudgetDiagnostic.Seat1Hp = P1->CurrentHp;
		}
		BudgetDiagnostic.Seat0HandCount = Zones.GetHandCards(0).Num();
		BudgetDiagnostic.Seat1HandCount = Zones.GetHandCards(1).Num();
		BudgetDiagnostic.SeatHps.Reset(Players.Num());
		BudgetDiagnostic.SeatHandCounts.Reset(Players.Num());
		for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
		{
			BudgetDiagnostic.SeatHps.Add(Players[Seat].CurrentHp);
			BudgetDiagnostic.SeatHandCounts.Add(Zones.GetHandCards(Seat).Num());
		}
		BudgetDiagnostic.DrawPileCount = Zones.GetDrawPile().Num();
		BudgetDiagnostic.DiscardPileCount = Zones.GetDiscardPile().Num();
		if (!CurrentOperationRootCommand.IsEmpty() && !bCurrentRootCommandRecorded)
		{
			BudgetDiagnostic.InputSequence.Add(CurrentOperationRootCommand);
		}

		OutError = FString::Printf(
			TEXT("单次操作累计事件数（%d + %d）超过预算 %d，已暂停"),
			OperationEventCount,
			NeededEvents,
			EventStackBudget);
		return false;
	}
	return true;
}

bool FHeroKillBattle::TryAllocateEventId(uint64& OutEventId, FString& OutError)
{
	if (!CheckEventBudget(1, OutError))
	{
		return false;
	}
	bOperationActive = true;
	OperationEventCount += 1;
	OutEventId = NextEventId;
	NextEventId += 1ULL;
	CurrentOperationEventChain.Add(OutEventId);
	OutError.Reset();
	return true;
}

void FHeroKillBattle::EndRootOperation()
{
	if (EventStack.Num() == 0 && !OpenRequest.bOpen && MatchOutcome == EHeroKillMatchOutcome::None && !bInternalFaulted)
	{
		bOperationActive = false;
		bCurrentRootCommandRecorded = false;
		OperationEventCount = 0;
		CurrentOperationRootCommand.Reset();
		CurrentOperationEventChain.Reset();
		CurrentOperationTriggerTrace.Reset();
		CurrentOperationInputs.Reset();
		TriggeredSkillDedupKeys.Reset();
	}
}

void FHeroKillBattle::MarkInternalFault(const FString& Reason)
{
	bInternalFaulted = true;
	if (InternalFaultReason.IsEmpty())
	{
		InternalFaultReason = Reason.IsEmpty() ? TEXT("未命名内部故障") : Reason;
	}
	OpenRequest.bOpen = false;
	SuspendedRequests.Reset();
	PlayIntent = FHeroKillPlayIntent();
	ActiveSkillIntent = FHeroKillActiveSkillIntent();
	if (EventStack.Num() > 0)
	{
		EventStack.Last().bSuspended = false;
	}
}

void FHeroKillBattle::CleanupDelayedBinding(int32 EntityCardId)
{
	DelayedBindings.RemoveAll([EntityCardId](const FHeroKillDelayedBinding& Item)
	{
		return Item.EntityCardId == EntityCardId;
	});
}

bool FHeroKillBattle::TrySuspendForDecision(
	int32 ResponderSeat,
	EHeroKillRequestKind Kind,
	uint64 SourceEventId,
	const TArray<FString>& AllowedActions,
	FString& OutError)
{
	if (bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障状态，不能挂起请求：%s"), *InternalFaultReason);
		return false;
	}
	if (MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，不能挂起请求");
		return false;
	}
	if (EventStack.Num() == 0)
	{
		OutError = TEXT("没有可挂起的事件帧");
		return false;
	}
	if (OpenRequest.bOpen)
	{
		OutError = TEXT("已有未完成的决策请求");
		return false;
	}
	if (!IsValidSeat(ResponderSeat))
	{
		OutError = FString::Printf(TEXT("响应座位 %d 不存在（有效范围 0..%d）"), ResponderSeat, Players.Num() - 1);
		return false;
	}
	if (SourceEventId == 0ULL || EventStack.Last().EventId != SourceEventId)
	{
		OutError = TEXT("挂起请求绑定的源事件号与栈顶事件不一致");
		return false;
	}
	EventStack.Last().bSuspended = true;
	OpenRequest = FHeroKillDecisionRequest();
	OpenRequest.bOpen = true;
	OpenRequest.BattleId = BattleId;
	OpenRequest.RequestSeq = NextRequestSeq;
	OpenRequest.ResponderSeat = ResponderSeat;
	OpenRequest.Kind = Kind;
	OpenRequest.SourceEventId = SourceEventId;
	OpenRequest.AllowedActions = AllowedActions;
	NextRequestSeq += 1ULL;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryPushChildEvent(FString& OutError)
{
	return TryPushChildEventWithKind(EHeroKillEventFrameKind::Generic, OutError);
}

bool FHeroKillBattle::TryPushChildEventWithKind(EHeroKillEventFrameKind Kind, FString& OutError)
{
	if (EventStack.Num() == 0)
	{
		OutError = TEXT("没有父事件，不能压入子事件");
		return false;
	}
	uint64 ChildEventId = 0ULL;
	if (!TryAllocateEventId(ChildEventId, OutError))
	{
		return false;
	}
	FHeroKillEventFrame& Parent = EventStack.Last();
	Parent.WaitingChildEventId = ChildEventId;
	FHeroKillEventFrame Child;
	Child.EventId = ChildEventId;
	Child.ParentEventId = Parent.EventId;
	Child.FrameKind = Kind;
	Child.SavedParentCursor = Parent.ResumeCursor;
	Child.bRestoreParentOnPop = true;
	EventStack.Add(Child);
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryPopChildEvent(FString& OutError)
{
	return TryPopChildEventWithOutcome(0, OutError);
}

bool FHeroKillBattle::YieldOpenRequestForChild(FString& OutError)
{
	if (!OpenRequest.bOpen)
	{
		OutError.Reset();
		return true;
	}
	if (EventStack.Num() == 0 || EventStack.Last().EventId != OpenRequest.SourceEventId)
	{
		OutError = TEXT("当前挂起请求与栈顶事件不一致，拒绝让位给子事件");
		return false;
	}
	// S28A-R1-01：仅允许受支持的父请求类型让位，否则在关闭父请求前直接拒绝。
	switch (OpenRequest.Kind)
	{
	case EHeroKillRequestKind::StrikeDefend:
	case EHeroKillRequestKind::DyingRescue:
	case EHeroKillRequestKind::TrickNullify:
	case EHeroKillRequestKind::DuelRespond:
	case EHeroKillRequestKind::BorrowAttackRespond:
	case EHeroKillRequestKind::PoolSelectCard:
	case EHeroKillRequestKind::PhaseChoice:
	case EHeroKillRequestKind::JudgmentBeforeCancel:
	case EHeroKillRequestKind::JudgmentModify:
	case EHeroKillRequestKind::TransferDamageRespond:
	case EHeroKillRequestKind::TakeSettlementCard:
	case EHeroKillRequestKind::SkillConfirm:
		break;
	default:
		OutError = TEXT("当前挂起请求类型不支持嵌套子事件抢占，拒绝关闭父请求");
		return false;
	}

	SuspendedRequests.Add(OpenRequest);
	if (Strike.bActive && Strike.EventId == OpenRequest.SourceEventId
		&& OpenRequest.Kind == EHeroKillRequestKind::StrikeDefend)
	{
		Strike.bReopenDefendOnChildReturn = true;
	}
	EventStack.Last().bSuspended = false;
	OpenRequest.bOpen = false;
	OutError.Reset();
	return true;
}

void FHeroKillBattle::RestoreLastYieldedRequestOnFailure()
{
	if (bInternalFaulted || MatchOutcome != EHeroKillMatchOutcome::None)
	{
		// S28A-R1-01：终局、预算超限或内部故障后严禁回滚重开任何暂存请求。
		SuspendedRequests.Reset();
		OpenRequest.bOpen = false;
		return;
	}
	if (SuspendedRequests.Num() == 0)
	{
		return;
	}
	const FHeroKillDecisionRequest Saved = SuspendedRequests.Pop();
	const FHeroKillPlayerState* Responder = FindPlayer(Saved.ResponderSeat);
	if (EventStack.Num() > 0 && EventStack.Last().EventId == Saved.SourceEventId
		&& Responder != nullptr && Responder->bAlive)
	{
		OpenRequest = Saved;
		OpenRequest.bOpen = true;
		EventStack.Last().bSuspended = true;
		if (Strike.bActive && Strike.EventId == Saved.SourceEventId
			&& Saved.Kind == EHeroKillRequestKind::StrikeDefend)
		{
			Strike.bReopenDefendOnChildReturn = false;
		}
	}
}

bool FHeroKillBattle::TryPopChildEventWithOutcome(uint8 OutcomeCode, FString& OutError)
{
	if (EventStack.Num() < 2)
	{
		OutError = TEXT("没有可出栈的子事件");
		return false;
	}
	const FHeroKillEventFrame Child = EventStack.Last();
	FHeroKillEventFrame& Parent = EventStack[EventStack.Num() - 2];
	// S28A-R1-01：严格核对父子事件号及 WaitingChildEventId，禁止吞帧或错配弹出。
	if (Child.ParentEventId != Parent.EventId)
	{
		OutError = TEXT("子帧 ParentEventId 与父帧 EventId 不一致，拒绝弹出");
		return false;
	}
	if (Parent.WaitingChildEventId != 0ULL && Parent.WaitingChildEventId != Child.EventId)
	{
		OutError = TEXT("父帧等待的子事件号与当前栈顶子帧不一致，拒绝弹出");
		return false;
	}

	EventStack.Pop();
	FHeroKillEventFrame& NewTop = EventStack.Last();
	if (Child.bRestoreParentOnPop)
	{
		// 只按压栈时保存的游标写回一次。子帧弹出后标志随之消失，不能再恢复第二遍。
		NewTop.ResumeCursor = Child.SavedParentCursor;
	}
	NewTop.WaitingChildEventId = 0ULL;
	NewTop.bChildResultPending = true;
	NewTop.LastChildOutcome = OutcomeCode;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TrySetResumeCursor(uint64 EventId, int32 Cursor, FString& OutError)
{
	for (FHeroKillEventFrame& Frame : EventStack)
	{
		if (Frame.EventId == EventId)
		{
			Frame.ResumeCursor = Cursor;
			OutError.Reset();
			return true;
		}
	}
	OutError = TEXT("找不到要改游标的事件");
	return false;
}

bool FHeroKillBattle::ApplyRecoverHp(int32 Seat, int32 NextHp, FString& OutError)
{
	FHeroKillPlayerState* Player = FindPlayerMutable(Seat);
	if (Player == nullptr)
	{
		OutError = TEXT("座位不存在");
		return false;
	}
	const int32 OldHp = Player->CurrentHp;
	if (!Player->TrySetCurrentHp(NextHp, OutError))
	{
		return false;
	}
	if (Player->CurrentHp != OldHp)
	{
		bRoundProgress = true;
	}
	return true;
}

EHeroKillMatchOutcome FHeroKillBattle::EvaluateRoundEnd() const
{
	if (MatchOutcome == EHeroKillMatchOutcome::BudgetExceeded)
	{
		return EHeroKillMatchOutcome::BudgetExceeded;
	}

	if (bTeamBattle)
	{
		// B83/C6：真人席阵亡立即判我方失败（优先于其余阵营全灭判定）。
		if (HumanSeat >= 0 && IsValidSeat(HumanSeat) && !Players[HumanSeat].bAlive)
		{
			return EHeroKillMatchOutcome::EnemyWin;
		}
		bool bAllyAlive = false;
		bool bEnemyAlive = false;
		for (const FHeroKillPlayerState& P : Players)
		{
			if (!P.bAlive) continue;
			if (P.Faction == EHeroKillBattleFaction::Ally) bAllyAlive = true;
			else bEnemyAlive = true;
		}
		if (!bAllyAlive && !bEnemyAlive)
		{
			return EHeroKillMatchOutcome::TieDeath;
		}
		if (bAllyAlive && !bEnemyAlive)
		{
			return EHeroKillMatchOutcome::AllyWin;
		}
		if (!bAllyAlive && bEnemyAlive)
		{
			return EHeroKillMatchOutcome::EnemyWin;
		}
	}
	else
	{
		int32 DeadCount = 0;
		int32 AliveSeat = -1;
		for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
		{
			const FHeroKillPlayerState* Player = FindPlayer(Seat);
			if (Player == nullptr || !Player->bAlive)
			{
				DeadCount += 1;
			}
			else
			{
				AliveSeat = Seat;
			}
		}
		if (DeadCount == Players.Num())
		{
			return EHeroKillMatchOutcome::TieDeath;
		}
		if (Players.Num() == 2 && DeadCount == 1)
		{
			return AliveSeat == 0 ? EHeroKillMatchOutcome::Seat0Win : EHeroKillMatchOutcome::Seat1Win;
		}
	}

	const bool bBothPilesEmpty = Zones.GetDrawPile().Num() == 0 && Zones.GetDiscardPile().Num() == 0;
	if (bBothPilesEmpty && !bRoundProgress)
	{
		return EHeroKillMatchOutcome::DrawExhausted;
	}
	if (CompletedRounds >= MaxRounds)
	{
		return EHeroKillMatchOutcome::DrawRoundLimit;
	}
	return EHeroKillMatchOutcome::None;
}
