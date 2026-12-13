// 版权与工程归属：HeroKill
// 职责：实现双座位六阶段推进、每回合一次摸牌、出牌权限、弃牌上限和结束阶段清理。
// 依赖：HeroKillBattle.h。摸牌只调用 DrawCards，弃牌和出牌只调用已有移牌入口。
// 生命周期边界：失败返回前不改阶段、计数和牌区。不处理意图取消、事件栈或终局。

#include "Battle/HeroKillBattle.h"

int32 FHeroKillBattle::ResolveHandLimit(const FHeroKillPlayerState& Player) const
{
	if (HandLimitOverride >= 0)
	{
		return HandLimitOverride;
	}
	// 冻结规则没有单独的手牌上限字段，所以缺省等于当前体力，并且不允许出现负数上限。
	return FMath::Max(0, Player.CurrentHp);
}

int32 FHeroKillBattle::CountExcessHandCards(int32 Seat) const
{
	const FHeroKillPlayerState* Player = FindPlayer(Seat);
	if (Player == nullptr)
	{
		return 0;
	}
	const int32 HandCount = Zones.GetHandCards(Seat).Num();
	return FMath::Max(0, HandCount - ResolveHandLimit(*Player));
}

bool FHeroKillBattle::EnsureActivePlay(
	int32 Seat,
	EHeroKillTurnPhase ExpectedPhase,
	const TCHAR* ActionName,
	FString& OutError) const
{
	if (Seat != ActiveSeat)
	{
		OutError = FString::Printf(TEXT("座位 %d 不是当前行动方，拒绝%s"), Seat, ActionName);
		return false;
	}
	if (Phase != ExpectedPhase)
	{
		OutError = FString::Printf(TEXT("当前阶段不允许%s"), ActionName);
		return false;
	}
	return true;
}

void FHeroKillBattle::FinishTurn()
{
	if (FHeroKillPlayerState* Player = FindPlayerMutable(ActiveSeat))
	{
		// 只删本回合有效的状态。跨回合状态和已完成回合数都留下来。
		Player->OngoingStatuses.RemoveAll([](const FHeroKillOngoingStatus& Status)
		{
			return Status.bExpiresAtTurnEnd;
		});
		Player->PerTurnCounter = 0;
		Player->CompletedTurnCount += 1;
	}
	StrikeUsesThisTurn = 0;
	RoundCount += 1;
	bDrawConsumedThisTurn = false;
	const bool bRoundComplete = (ActiveSeat == 1);
	ActiveSeat = bRoundComplete ? 0 : 1;
	Phase = EHeroKillTurnPhase::Start;
	if (bRoundComplete)
	{
		CompletedRounds += 1;
		// 限次归零和阶段切回起始已经做完。它们不算进展，所以在判定前不改 bRoundProgress。
		if (EventStack.Num() == 0 && MatchOutcome == EHeroKillMatchOutcome::None)
		{
			MatchOutcome = EvaluateRoundEnd();
		}
		bRoundProgress = false;
	}
}

bool FHeroKillBattle::TryAdvancePhase(FString& OutError)
{
	if (ActiveSeat < 0 || Phase == EHeroKillTurnPhase::None)
	{
		OutError = TEXT("对局尚未进入回合");
		return false;
	}

	switch (Phase)
	{
	case EHeroKillTurnPhase::Start:
		if (!FHeroKillDelayedPlay::BeginJudgmentPhase(*this, OutError))
		{
			return false;
		}
		Phase = EHeroKillTurnPhase::Judgment;
		OutError.Reset();
		return true;
	case EHeroKillTurnPhase::Judgment:
	{
		if (bDrawConsumedThisTurn)
		{
			OutError = TEXT("本回合已经摸过牌，不能再摸第二次");
			return false;
		}
		FHeroKillPlayerState* Player = FindPlayerMutable(ActiveSeat);
		if (Player == nullptr)
		{
			OutError = TEXT("当前行动座位不存在");
			return false;
		}
		const uint64 ActionId = NextActionSeq;
		const FHeroKillDrawResult Drawn = Zones.DrawCards(ActiveSeat, DrawPerTurn, Rng, ActionId);
		if (!Drawn.bSuccess)
		{
			OutError = Drawn.ErrorReason;
			return false;
		}
		// 先确认摸牌成功，再记次数和阶段，避免失败路径留下半次摸牌。
		NextActionSeq = ActionId + 1ULL;
		if (Drawn.DrawnEntityIds.Num() > 0)
		{
			// 实得 0 张没有移牌。回合计数和阶段切换本身不算本轮进展。
			bRoundProgress = true;
		}
		Player->PerTurnCounter += 1;
		bDrawConsumedThisTurn = true;
		Phase = EHeroKillTurnPhase::Draw;
		OutError.Reset();
		return true;
	}
	case EHeroKillTurnPhase::Draw:
		// 乐思判定失效时跳过出牌。标记只消费一次，避免下回合还被跳过。
		if (bSkipPlayThisTurn)
		{
			bSkipPlayThisTurn = false;
			Phase = EHeroKillTurnPhase::Discard;
		}
		else
		{
			Phase = EHeroKillTurnPhase::Play;
		}
		OutError.Reset();
		return true;
	case EHeroKillTurnPhase::Play:
		OutError = TEXT("出牌阶段必须由当前行动方主动结束");
		return false;
	case EHeroKillTurnPhase::Discard:
		if (CountExcessHandCards(ActiveSeat) > 0)
		{
			OutError = FString::Printf(TEXT("仍需弃置 %d 张超出手牌上限的牌"), CountExcessHandCards(ActiveSeat));
			return false;
		}
		Phase = EHeroKillTurnPhase::End;
		OutError.Reset();
		return true;
	case EHeroKillTurnPhase::End:
		FinishTurn();
		OutError.Reset();
		return true;
	default:
		OutError = TEXT("当前阶段无法推进");
		return false;
	}
}

bool FHeroKillBattle::TryPlayFromHand(int32 Seat, int32 EntityCardId, FString& OutError)
{
	if (!EnsureActivePlay(Seat, EHeroKillTurnPhase::Play, TEXT("出牌"), OutError))
	{
		return false;
	}

	const uint64 ActionId = NextActionSeq;
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = ActionId;
	Request.ReasonTag = TEXT("Play");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = FHeroKillCardLocation::MakeHand(Seat);
	Item.ToLocation = FHeroKillCardLocation::MakeSettlement(ActionId);
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);

	const FHeroKillCardMoveResult Moved = Zones.MoveCards(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	NextActionSeq = ActionId + 1ULL;
	bRoundProgress = true;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryEndPlay(int32 Seat, FString& OutError)
{
	if (!EnsureActivePlay(Seat, EHeroKillTurnPhase::Play, TEXT("结束出牌"), OutError))
	{
		return false;
	}
	Phase = EHeroKillTurnPhase::Discard;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError)
{
	if (!EnsureActivePlay(Seat, EHeroKillTurnPhase::Discard, TEXT("弃牌"), OutError))
	{
		return false;
	}

	const int32 Excess = CountExcessHandCards(Seat);
	if (Excess <= 0)
	{
		OutError = TEXT("手牌未超限，不需要弃牌");
		return false;
	}
	if (EntityCardIds.Num() != Excess)
	{
		OutError = FString::Printf(TEXT("只应弃置超出上限的 %d 张"), Excess);
		return false;
	}

	const uint64 ActionId = NextActionSeq;
	const FHeroKillDiscardResult Discarded = Zones.DiscardCards(Seat, EntityCardIds, ActionId);
	if (!Discarded.bSuccess)
	{
		OutError = Discarded.ErrorReason;
		return false;
	}
	NextActionSeq = ActionId + 1ULL;
	bRoundProgress = true;
	Phase = EHeroKillTurnPhase::End;
	OutError.Reset();
	return true;
}
