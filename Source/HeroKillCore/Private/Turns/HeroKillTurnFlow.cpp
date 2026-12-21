// 版权与工程归属：HeroKill
// 职责：实现双座位六阶段推进、统一顶层行动闸门、每回合一次摸牌、弃牌上限、死人跳过与结束阶段清理。
// 依赖：HeroKillBattle.h。摸牌只调用 DrawCards，弃牌只调用已有移牌入口。
// 生命周期边界：预检失败不改阶段、计数和牌区；部分提交摸牌失败时走统一内部故障封口。

#include "Battle/HeroKillBattle.h"
#include "Skills/HeroKillSkillAuras.h"

int32 FHeroKillBattle::ResolveHandLimit(const FHeroKillPlayerState& Player) const
{
	const int32 BaseLimit = (HandLimitOverride >= 0) ? HandLimitOverride : FMath::Max(0, Player.CurrentHp);
	// Step 21：实时叠加该座位有效被动光环的手牌上限修正，最终下限不低于 0。
	const FHeroKillSkillAuraSummary Aura = FHeroKillSkillAuras::DeriveSeatAura(*this, Player.Seat);
	return FMath::Max(0, BaseLimit + Aura.HandLimitDelta);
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

bool FHeroKillBattle::EnsureCanActCurrentPhase(const TCHAR* ActionName, FString& OutError) const
{
	if (bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障封口状态，拒绝%s：%s"), ActionName, *InternalFaultReason);
		return false;
	}
	if (MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = FString::Printf(TEXT("对局已终局或已暂停，拒绝%s"), ActionName);
		return false;
	}
	if (OpenRequest.bOpen)
	{
		OutError = FString::Printf(TEXT("存在未完成的待响应请求，拒绝%s"), ActionName);
		return false;
	}
	if (EventStack.Num() > 0)
	{
		OutError = FString::Printf(TEXT("当前仍有未收尾的活动事件，拒绝%s"), ActionName);
		return false;
	}
	if (ActiveSeat < 0 || Phase == EHeroKillTurnPhase::None)
	{
		OutError = TEXT("对局尚未进入回合");
		return false;
	}
	const FHeroKillPlayerState* Player = FindPlayer(ActiveSeat);
	if (Player == nullptr || !Player->bAlive)
	{
		OutError = FString::Printf(TEXT("当前行动座位 %d 已死亡，拒绝%s"), ActiveSeat, ActionName);
		return false;
	}
	return true;
}

bool FHeroKillBattle::EnsureCanAct(
	int32 Seat,
	EHeroKillTurnPhase ExpectedPhase,
	const TCHAR* ActionName,
	FString& OutError) const
{
	if (!EnsureCanActCurrentPhase(ActionName, OutError))
	{
		return false;
	}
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
	const int32 EndingSeat = ActiveSeat;
	if (FHeroKillPlayerState* Player = FindPlayerMutable(EndingSeat))
	{
		// 只删本回合有效的状态。跨回合状态和已完成回合数都留下来。
		Player->OngoingStatuses.RemoveAll([](const FHeroKillOngoingStatus& Status)
		{
			return Status.bExpiresAtTurnEnd;
		});
		Player->PerTurnCounter = 0;
		Player->CompletedTurnCount += 1;
	}
	PlayIntent = FHeroKillPlayIntent();
	ActiveSkillIntent = FHeroKillActiveSkillIntent();
	SkillRegistry.ResetTurnUsage(SkillsById);
	DisabledJudgmentSourcesThisTurn.Reset();
	StrikeUsesThisTurn = 0;
	S28B.ClearActivePlayRecord();
	RoundCount += 1;
	bDrawConsumedThisTurn = false;
	if (IsValidSeat(EndingSeat))
	{
		CompletedRoundSeats.Add(EndingSeat);
	}

	// 先检查是否已满足阵营全灭/真人阵亡/双人死亡终局，绝不把下一回合交给死人或已终局对局。
	const int32 SeatCount = Players.Num();
	bool bAnySideFinished = false;
	if (bTeamBattle)
	{
		const bool bHumanDead = (HumanSeat >= 0 && IsValidSeat(HumanSeat) && !Players[HumanSeat].bAlive);
		bool bAllyAlive = false;
		bool bEnemyAlive = false;
		for (const FHeroKillPlayerState& P : Players)
		{
			if (!P.bAlive) continue;
			if (P.Faction == EHeroKillBattleFaction::Ally) bAllyAlive = true;
			else bEnemyAlive = true;
		}
		bAnySideFinished = bHumanDead || !bAllyAlive || !bEnemyAlive;
	}
	else
	{
		for (int32 Seat = 0; Seat < SeatCount; ++Seat)
		{
			const FHeroKillPlayerState* P = FindPlayer(Seat);
			if (P == nullptr || !P->bAlive)
			{
				bAnySideFinished = true;
				break;
			}
		}
	}

	if (bAnySideFinished)
	{
		if (EventStack.Num() == 0 && MatchOutcome == EHeroKillMatchOutcome::None)
		{
			MatchOutcome = EvaluateRoundEnd();
		}
		bRoundProgress = false;
		return;
	}

	// 真实“全体存活各完一回合计 1 轮”：当所有当前存活座位均已完成本轮回合时递增 CompletedRounds。
	auto CheckAndCompleteRound = [this]()
	{
		bool bAllAliveDone = true;
		for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
		{
			if (Players[Seat].bAlive && !CompletedRoundSeats.Contains(Seat))
			{
				bAllAliveDone = false;
				break;
			}
		}
		if (bAllAliveDone)
		{
			CompletedRounds += 1;
			CompletedRoundSeats.Reset();
			if (EventStack.Num() == 0 && MatchOutcome == EHeroKillMatchOutcome::None)
			{
				MatchOutcome = EvaluateRoundEnd();
			}
			bRoundProgress = false;
		}
	};

	CheckAndCompleteRound();
	if (MatchOutcome != EHeroKillMatchOutcome::None)
	{
		return;
	}

	// 逆时针移交下一名存活座位；若目标安排了“跳过整回合”，仍结算过点到期时钟后继续顺延。
	int32 SearchFrom = EndingSeat;
	for (int32 Guard = 0; Guard < SeatCount; ++Guard)
	{
		const int32 NextSeat = FindNextAliveSeat(SearchFrom);
		if (NextSeat == INDEX_NONE)
		{
			if (EventStack.Num() == 0 && MatchOutcome == EHeroKillMatchOutcome::None)
			{
				MatchOutcome = EvaluateRoundEnd();
			}
			return;
		}
		FHeroKillPlayerState& NextPlayer = Players[NextSeat];
		if (!NextPlayer.bSkipFullTurn)
		{
			ActiveSeat = NextSeat;
			Phase = EHeroKillTurnPhase::Start;
			return;
		}

		// 跳整回合：不执行任何阶段效果，但必须结算过点到期状态时钟并计入本轮已过回合。
		NextPlayer.bSkipFullTurn = false;
		NextPlayer.OngoingStatuses.RemoveAll([](const FHeroKillOngoingStatus& Status)
		{
			return Status.bExpiresAtTurnEnd;
		});
		NextPlayer.PerTurnCounter = 0;
		NextPlayer.CompletedTurnCount += 1;
		RoundCount += 1;
		CompletedRoundSeats.Add(NextSeat);
		CheckAndCompleteRound();
		if (MatchOutcome != EHeroKillMatchOutcome::None)
		{
			ActiveSeat = NextSeat;
			Phase = EHeroKillTurnPhase::Start;
			return;
		}
		SearchFrom = NextSeat;
	}

	const int32 FallbackSeat = FindNextAliveSeat(EndingSeat);
	if (FallbackSeat != INDEX_NONE)
	{
		ActiveSeat = FallbackSeat;
		Phase = EHeroKillTurnPhase::Start;
	}
}

bool FHeroKillBattle::HandleTurnOwnerDeathCleanup(FString& OutError)
{
	// B132：回合归属者在自己回合内非终局死亡时，立即清理本回合状态、限次与待确认意图，并安全移交给下一存活座位。
	if (bInternalFaulted)
	{
		OutError = InternalFaultReason;
		return false;
	}
	if (MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError.Reset();
		return true;
	}
	const FHeroKillPlayerState* Owner = FindPlayer(ActiveSeat);
	if (Owner == nullptr || Owner->bAlive)
	{
		OutError = TEXT("当前回合归属者尚未死亡，无需执行 B132 中途死亡收尾");
		return false;
	}
	FinishTurn();
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryAdvancePhase(FString& OutError)
{
	if (!EnsureCanActCurrentPhase(TEXT("推进阶段"), OutError))
	{
		return false;
	}

	switch (Phase)
	{
	case EHeroKillTurnPhase::Start:
	{
		const int32 StartingSeat = ActiveSeat;
		const FString CommandTag = FString::Printf(TEXT("AdvancePhase(Seat=%d,Start->Judgment)"), ActiveSeat);
		if (!FHeroKillDelayedPlay::BeginJudgmentPhase(*this, OutError))
		{
			return false;
		}
		if (bInternalFaulted || MatchOutcome != EHeroKillMatchOutcome::None)
		{
			OutError = bInternalFaulted ? InternalFaultReason : TEXT("判定阶段期间对局已终局或已暂停");
			return false;
		}
		if (DelayedActive.bActive || OpenRequest.bOpen)
		{
			// 交互式四步判定已挂起等待响应，暂不提前切入 Judgment 阶段。
			OutError.Reset();
			return true;
		}
		if (ActiveSeat != StartingSeat)
		{
			// S28A-R2-01 (B132)：判定阶段内原回合归属者非终局阵亡并已完成移交，保持新回合 Start 阶段。
			OutError.Reset();
			return true;
		}
		Phase = EHeroKillTurnPhase::Judgment;
		RecordCommittedInput(CommandTag);
		OutError.Reset();
		return true;
	}
	case EHeroKillTurnPhase::Judgment:
	{
		if (bDrawConsumedThisTurn)
		{
			OutError = TEXT("本回合已经摸过牌，不能再摸第二次");
			return false;
		}
		if (PhaseHookConfig.bEnableDrawWindow)
		{
			PhaseHookConfig.bEnableDrawWindow = false;
			return FHeroKillDelayedPlay::TryOpenPhaseWindow(
				*this,
				EHeroKillTurnPhase::Judgment,
				{ TEXT("DrawReplace"), TEXT("DrawModify"), TEXT("NormalDraw") },
				{},
				OutError);
		}
		FHeroKillPlayerState* Player = FindPlayerMutable(ActiveSeat);
		if (Player == nullptr)
		{
			OutError = TEXT("当前行动座位不存在");
			return false;
		}
		// 摸牌阶段属于牌区移牌批次追踪，不消耗事件预算，使用独立 MoveSeq。
		const uint64 MoveSeq = NextMoveBatchSeq;
		const FHeroKillDrawResult Drawn = Zones.DrawCards(ActiveSeat, DrawPerTurn, Rng, MoveSeq);
		if (!Drawn.bSuccess)
		{
			if (Drawn.bStateMutated)
			{
				// 已执行第一段摸牌或弃牌回收后失败：立即内部故障封口，防止调用方重试导致二次摸牌。
				MarkInternalFault(Drawn.ErrorReason);
			}
			OutError = Drawn.ErrorReason;
			return false;
		}
		// 先确认摸牌成功，再记次数和阶段，避免失败路径留下半次摸牌。
		NextMoveBatchSeq = MoveSeq + 1ULL;
		if (Drawn.DrawnEntityIds.Num() > 0)
		{
			// 实得 0 张没有移牌。回合计数和阶段切换本身不算本轮进展。
			bRoundProgress = true;
		}
		Player->PerTurnCounter += 1;
		bDrawConsumedThisTurn = true;
		Phase = EHeroKillTurnPhase::Draw;
		RecordCommittedInput(FString::Printf(TEXT("AdvancePhase(Seat=%d,Judgment->Draw)"), ActiveSeat));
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
		RecordCommittedInput(FString::Printf(TEXT("AdvancePhase(Seat=%d,Draw->Next)"), ActiveSeat));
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
		if (PhaseHookConfig.bEnablePostDiscardWindow)
		{
			PhaseHookConfig.bEnablePostDiscardWindow = false;
			return FHeroKillDelayedPlay::TryOpenPhaseWindow(
				*this,
				EHeroKillTurnPhase::Discard,
				{ TEXT("Swap"), TEXT("Pass") },
				{},
				OutError);
		}
		Phase = EHeroKillTurnPhase::End;
		RecordCommittedInput(FString::Printf(TEXT("AdvancePhase(Seat=%d,Discard->End)"), ActiveSeat));
		OutError.Reset();
		return true;
	case EHeroKillTurnPhase::End:
	{
		if (PhaseHookConfig.bEnableEndWindow)
		{
			PhaseHookConfig.bEnableEndWindow = false;
			TArray<int32> AliveSeats;
			for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
			{
				if (Players[Seat].bAlive && Seat != ActiveSeat)
				{
					AliveSeats.Add(Seat);
				}
			}
			return FHeroKillDelayedPlay::TryOpenPhaseWindow(
				*this,
				EHeroKillTurnPhase::End,
				{ TEXT("EndDraw"), TEXT("EndSelect"), TEXT("Pass") },
				AliveSeats,
				OutError);
		}
		const int32 EndingSeat = ActiveSeat;
		FinishTurn();
		RecordCommittedInput(FString::Printf(TEXT("AdvancePhase(Seat=%d,End->NextTurn)"), EndingSeat));
		OutError.Reset();
		return true;
	}
	default:
		OutError = TEXT("当前阶段无法推进");
		return false;
	}
}

bool FHeroKillBattle::TryEndPlay(int32 Seat, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("结束出牌"), OutError))
	{
		return false;
	}
	PlayIntent = FHeroKillPlayIntent();
	ActiveSkillIntent = FHeroKillActiveSkillIntent();
	Phase = EHeroKillTurnPhase::Discard;
	RecordCommittedInput(FString::Printf(TEXT("EndPlay(Seat=%d)"), Seat));
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Discard, TEXT("弃牌"), OutError))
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

	const uint64 MoveSeq = NextMoveBatchSeq;
	FHeroKillCardMoveBatchRequest DiscardReq;
	DiscardReq.BatchEventId = MoveSeq;
	DiscardReq.ReasonTag = TEXT("TurnDiscard");
	for (const int32 CardId : EntityCardIds)
	{
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardId);
		if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Seat))
		{
			OutError = TEXT("弃牌阶段只能弃置当前手牌");
			return false;
		}
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = Card->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		DiscardReq.Items.Add(Item);
	}
	const FHeroKillCardMoveResult Discarded = MoveCardsWithEquipment(DiscardReq);
	if (!Discarded.bSuccess)
	{
		OutError = Discarded.ErrorReason;
		return false;
	}
	NextMoveBatchSeq = MoveSeq + 1ULL;
	bRoundProgress = true;
	Phase = EHeroKillTurnPhase::End;
	TArray<FString> DiscardIdStrings;
	DiscardIdStrings.Reserve(EntityCardIds.Num());
	for (const int32 CardId : EntityCardIds)
	{
		DiscardIdStrings.Add(FString::FromInt(CardId));
	}
	RecordCommittedInput(FString::Printf(
		TEXT("DiscardForTurn(Seat=%d,Cards=[%s])"),
		Seat,
		*FString::Join(DiscardIdStrings, TEXT(","))));
	OutError.Reset();
	return true;
}
