// 版权与工程归属：HeroKill
// 职责：实现待确认意图、事件栈、决策请求和轮末终局。移牌仍交给 MoveCards。
// 依赖：HeroKillBattle.h。不实现攻防伤害，那是下一步。
// 生命周期边界：失败返回前不改栈、牌和随机流。预算异常只暂停，不写成平局。

#include "Battle/HeroKillBattle.h"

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
	if (!EnsureActivePlay(Seat, EHeroKillTurnPhase::Play, TEXT("选择出牌意图"), OutError))
	{
		return false;
	}
	if (Zones.FindEntityCard(CardEntityId) == nullptr)
	{
		OutError = TEXT("选中的实体牌不存在");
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
	if (!PlayIntent.bActive || PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可取消的出牌意图");
		return false;
	}
	// 取消只清掉意图本身。牌、次数和三路随机流都留在原处。
	PlayIntent = FHeroKillPlayIntent();
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryCommitPlayIntent(int32 Seat, FString& OutError)
{
	if (MatchOutcome == EHeroKillMatchOutcome::BudgetExceeded)
	{
		OutError = TEXT("对局已因事件预算暂停");
		return false;
	}
	if (!PlayIntent.bActive || PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可提交的出牌意图");
		return false;
	}
	if (!EnsureActivePlay(Seat, EHeroKillTurnPhase::Play, TEXT("提交出牌"), OutError))
	{
		return false;
	}
	if (1 > EventStackBudget)
	{
		MatchOutcome = EHeroKillMatchOutcome::BudgetExceeded;
		OutError = TEXT("单次操作派发事件数超过预算，已暂停");
		return false;
	}

	const uint64 EventId = NextEventId;
	const uint64 ParentId = EventStack.Num() > 0 ? EventStack.Last().EventId : 0ULL;
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = EventId;
	Request.ReasonTag = TEXT("CommitPlay");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = PlayIntent.CardEntityId;
	Item.FromLocation = FHeroKillCardLocation::MakeHand(Seat);
	Item.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Zones.MoveCards(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.ParentEventId = ParentId;
	EventStack.Add(Frame);
	NextEventId = EventId + 1ULL;
	PlayIntent = FHeroKillPlayIntent();
	bRoundProgress = true;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TrySuspendForDecision(int32 ResponderSeat, const TArray<FString>& AllowedActions, FString& OutError)
{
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
	if (ResponderSeat != 0 && ResponderSeat != 1)
	{
		OutError = TEXT("响应座位必须是 0 或 1");
		return false;
	}
	EventStack.Last().bSuspended = true;
	OpenRequest.bOpen = true;
	OpenRequest.BattleId = BattleId;
	OpenRequest.RequestSeq = NextRequestSeq;
	OpenRequest.ResponderSeat = ResponderSeat;
	OpenRequest.AllowedActions = AllowedActions;
	NextRequestSeq += 1ULL;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TrySubmitDecision(
	uint64 InBattleId,
	uint64 RequestSeq,
	int32 ResponderSeat,
	const FString& ChosenAction,
	FString& OutError)
{
	if (!OpenRequest.bOpen)
	{
		OutError = TEXT("没有待响应的请求，拒绝重复提交");
		return false;
	}
	if (InBattleId != BattleId || InBattleId != OpenRequest.BattleId)
	{
		OutError = TEXT("对局号不匹配，拒绝旧局或他局回调");
		return false;
	}
	if (RequestSeq != OpenRequest.RequestSeq)
	{
		OutError = TEXT("请求序号不匹配，拒绝过期或串号响应");
		return false;
	}
	if (ResponderSeat != OpenRequest.ResponderSeat)
	{
		OutError = TEXT("不是指定响应方");
		return false;
	}
	if (!OpenRequest.AllowedActions.Contains(ChosenAction))
	{
		OutError = TEXT("该动作不在允许列表中");
		return false;
	}
	OpenRequest.bOpen = false;
	if (EventStack.Num() > 0)
	{
		EventStack.Last().bSuspended = false;
	}
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryPushChildEvent(FString& OutError)
{
	if (MatchOutcome == EHeroKillMatchOutcome::BudgetExceeded)
	{
		OutError = TEXT("对局已因事件预算暂停");
		return false;
	}
	if (EventStack.Num() == 0)
	{
		OutError = TEXT("没有父事件，不能压入子事件");
		return false;
	}
	if (EventStack.Num() + 1 > EventStackBudget)
	{
		MatchOutcome = EHeroKillMatchOutcome::BudgetExceeded;
		OutError = TEXT("单次操作派发事件数超过预算，已暂停");
		return false;
	}
	FHeroKillEventFrame& Parent = EventStack.Last();
	FHeroKillEventFrame Child;
	Child.EventId = NextEventId;
	Child.ParentEventId = Parent.EventId;
	Child.SavedParentCursor = Parent.ResumeCursor;
	Child.bRestoreParentOnPop = true;
	EventStack.Add(Child);
	NextEventId += 1ULL;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryPopChildEvent(FString& OutError)
{
	if (EventStack.Num() < 2)
	{
		OutError = TEXT("没有可出栈的子事件");
		return false;
	}
	const FHeroKillEventFrame Child = EventStack.Last();
	EventStack.Pop();
	if (Child.bRestoreParentOnPop)
	{
		// 只按压栈时保存的游标写回一次。子帧弹出后标志随之消失，不能再恢复第二遍。
		EventStack.Last().ResumeCursor = Child.SavedParentCursor;
	}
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

bool FHeroKillBattle::TrySetSeatHp(int32 Seat, int32 NewHp, FString& OutError)
{
	FHeroKillPlayerState* Player = FindPlayerMutable(Seat);
	if (Player == nullptr)
	{
		OutError = TEXT("座位不存在");
		return false;
	}
	const int32 OldHp = Player->CurrentHp;
	if (!Player->TrySetCurrentHp(NewHp, OutError))
	{
		return false;
	}
	if (Player->CurrentHp != OldHp)
	{
		bRoundProgress = true;
	}
	return true;
}

bool FHeroKillBattle::TryAddSeatStatus(
	int32 Seat,
	const FString& StatusId,
	int32 StackCount,
	bool bExpiresAtTurnEnd,
	FString& OutError)
{
	FHeroKillPlayerState* Player = FindPlayerMutable(Seat);
	if (Player == nullptr)
	{
		OutError = TEXT("座位不存在");
		return false;
	}
	if (!Player->TryAddOngoingStatus(StatusId, StackCount, OutError, bExpiresAtTurnEnd))
	{
		return false;
	}
	bRoundProgress = true;
	return true;
}

void FHeroKillBattle::BeginRoundProgressWindow()
{
	bRoundProgress = false;
}

bool FHeroKillBattle::TryDispatchEvents(int32 EventCount, FString& OutError)
{
	if (MatchOutcome == EHeroKillMatchOutcome::BudgetExceeded)
	{
		OutError = TEXT("对局已因事件预算暂停");
		return false;
	}
	if (EventCount <= 0)
	{
		OutError = TEXT("派发事件数必须大于 0");
		return false;
	}
	for (int32 Index = 0; Index < EventCount; ++Index)
	{
		if (Index + 1 > EventStackBudget)
		{
			// 这一次操作已经越过预算。停在这里，结局保持异常，不能改判成平局。
			MatchOutcome = EHeroKillMatchOutcome::BudgetExceeded;
			OutError = TEXT("单次操作派发事件数超过预算，已暂停");
			return false;
		}
		FHeroKillEventFrame Frame;
		Frame.EventId = NextEventId;
		Frame.ParentEventId = EventStack.Num() > 0 ? EventStack.Last().EventId : 0ULL;
		EventStack.Add(Frame);
		NextEventId += 1ULL;
	}
	OutError.Reset();
	return true;
}

EHeroKillMatchOutcome FHeroKillBattle::EvaluateRoundEnd() const
{
	if (MatchOutcome == EHeroKillMatchOutcome::BudgetExceeded)
	{
		return EHeroKillMatchOutcome::BudgetExceeded;
	}

	int32 DeadCount = 0;
	int32 AliveSeat = -1;
	for (int32 Seat = 0; Seat < 2; ++Seat)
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
	if (DeadCount == 2)
	{
		return EHeroKillMatchOutcome::TieDeath;
	}
	if (DeadCount == 1)
	{
		return AliveSeat == 0 ? EHeroKillMatchOutcome::Seat0Win : EHeroKillMatchOutcome::Seat1Win;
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

bool FHeroKillBattle::TryArrangeCards(
	const TArray<int32>& EntityCardIds,
	const FHeroKillCardLocation& From,
	const FHeroKillCardLocation& To,
	FString& OutError)
{
	if (EntityCardIds.Num() == 0)
	{
		OutError = TEXT("摆牌列表不得为空");
		return false;
	}
	FHeroKillCardMoveBatchRequest Request;
	Request.ReasonTag = TEXT("Arrange");
	Request.Items.Reserve(EntityCardIds.Num());
	for (const int32 EntityCardId : EntityCardIds)
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = EntityCardId;
		Item.FromLocation = From;
		Item.ToLocation = To;
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Request.Items.Add(Item);
	}
	const FHeroKillCardMoveResult Moved = Zones.MoveCards(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	OutError.Reset();
	return true;
}
