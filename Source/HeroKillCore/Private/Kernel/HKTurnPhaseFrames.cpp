// 版权与工程归属：HeroKill
// 职责：实现 FHKTurnPhaseKernel 的显式步进续点状态机（开局/轮/回合/六阶段/摸牌/跳过/B132/终局），确保任意可派发窗口挂起后均可无损按序恢复。
// 依赖：HKTurnPhaseKernel.h 与 UE Core。
// 生命周期边界：纯 C++ 阶段与轮次状态机单元，归属 FHKTurnPhaseKernel，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKTurnPhaseKernel.h"

void FHKTurnPhaseKernel::PumpTurnStateMachine()
{
	if (bPumpingStateMachine)
	{
		return;
	}
	bPumpingStateMachine = true;

	while (ResumeStep != EHKTurnResumeStep::None
		&& MatchEndKind == EHKMatchEndKind::InProgress
		&& !OpenRequest.bOpen
		&& WindowStack.IsEmpty()
		&& !SeqDiscard.bActive)
	{
		const EHKTurnResumeStep Step = ResumeStep;
		ResumeStep = EHKTurnResumeStep::None;

		switch (Step)
		{
		case EHKTurnResumeStep::Opening_AfterG02:
		{
			ResumeStep = EHKTurnResumeStep::Opening_AfterG03;
			if (OpeningCardsPerSeat > 0)
			{
				const uint64 DealEventId = NextEventId++;
				const uint64 DealBatchId = NextBatchId++;
				const uint64 DealCommitSeq = NextCommitSeq++;
				const FHKCardMoveWriteResult DealRes = FHKCardMoveWritePoint::CommitOpeningDeal(
					Zones, OpeningCardsPerSeat, BattleId, DealEventId, DealBatchId, DealCommitSeq, FirstActiveSeat, NextFactId);
				if (!DealRes.bSuccess)
				{
					SealFault(EHKFaultCode::InternalWriteFailure, TEXT("CommitOpeningDeal"), DealRes.ErrorReason);
					break;
				}
				RecordAndDispatchFactPackage(DealRes.Projections, 0ULL, false);
			}
			break;
		}
		case EHKTurnResumeStep::Opening_AfterG03:
		{
			ResumeStep = EHKTurnResumeStep::Opening_AfterG04;
			DispatchSingleFact(EHKAtomicMoment::G04, EHKUnitKind::PerMatch, 0ULL, FirstActiveSeat, FirstActiveSeat, 0, TEXT("GameStart"), false);
			break;
		}
		case EHKTurnResumeStep::Opening_AfterG04:
		{
			bWaitingOpeningWindow = false;
			BeginNewRound();
			break;
		}
		case EHKTurnResumeStep::Round_AfterG05:
		{
			const int32 StartSeat = PendingRoundStartSeat;
			PendingRoundStartSeat = INDEX_NONE;
			if (StartSeat != INDEX_NONE)
			{
				ArriveTurnForSeat(StartSeat);
			}
			break;
		}
		case EHKTurnResumeStep::Turn_AfterT01:
		{
			if (ExpireStatusesOnTurnArrive(ActiveSeat))
			{
				ResumeStep = EHKTurnResumeStep::Turn_AfterT01;
				break;
			}
			if (ScheduledSkipFullTurns.Remove(ActiveSeat) > 0)
			{
				bAnyProgressThisRound = true;
				ResumeStep = EHKTurnResumeStep::Turn_AfterT10;
				DispatchSingleFact(EHKAtomicMoment::T10, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber + 1), ActiveSeat, ActiveSeat, 0, TEXT("SkipFullTurn"), false);
			}
			else
			{
				++TurnNumber;
				ResumeStep = EHKTurnResumeStep::Turn_AfterT02;
				DispatchSingleFact(EHKAtomicMoment::T02, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), ActiveSeat, ActiveSeat, TurnNumber, TEXT("TurnStart"), false);
			}
			break;
		}
		case EHKTurnResumeStep::Turn_AfterT10:
		{
			PendingSeatsThisRound.Remove(ActiveSeat);
			if (PendingSeatsThisRound.IsEmpty())
			{
				EvaluateRoundEndAndOutcome();
			}
			else
			{
				const int32 NextSeat = FindNextAliveSeatAfter(ActiveSeat);
				if (NextSeat != INDEX_NONE)
				{
					ArriveTurnForSeat(NextSeat);
				}
			}
			break;
		}
		case EHKTurnResumeStep::Turn_AfterT02:
		{
			EnterPhase(EHeroKillTurnPhase::Start);
			break;
		}
		case EHKTurnResumeStep::Phase_AfterT03:
		{
			if (TSet<EHeroKillTurnPhase>* SkipSet = ScheduledSkipPhases.Find(ActiveSeat))
			{
				if (SkipSet->Remove(CurrentPhase) > 0)
				{
					bAnyProgressThisRound = true;
					ResumeStep = EHKTurnResumeStep::Phase_AfterT07;
					DispatchSingleFact(EHKAtomicMoment::T07, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), ActiveSeat, ActiveSeat, static_cast<int32>(CurrentPhase), TEXT("SkipPhase"), false);
					break;
				}
			}
			ResumeStep = EHKTurnResumeStep::Phase_AfterT04;
			DispatchSingleFact(EHKAtomicMoment::T04, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), ActiveSeat, ActiveSeat, static_cast<int32>(CurrentPhase), TEXT("PhaseStart"), false);
			break;
		}
		case EHKTurnResumeStep::Phase_AfterT07:
		{
			if (CurrentPhase == EHeroKillTurnPhase::End)
			{
				FinishCurrentTurnAndRotate();
			}
			else
			{
				const EHeroKillTurnPhase NextP = static_cast<EHeroKillTurnPhase>(static_cast<uint8>(CurrentPhase) + 1U);
				EnterPhase(NextP);
			}
			break;
		}
		case EHKTurnResumeStep::Phase_AfterT04:
		{
			if (CurrentPhase == EHeroKillTurnPhase::Draw && !bDrawPhaseDoneThisTurn)
			{
				bDrawPhaseDoneThisTurn = true;
				bPendingDrawReplaced = false;
				PendingDrawModifierDelta = 0;
				ResumeStep = EHKTurnResumeStep::Draw_AfterD01;
				DispatchSingleFact(EHKAtomicMoment::D01, EHKUnitKind::PerPhase, static_cast<uint64>(TurnNumber), ActiveSeat, ActiveSeat, BaseDrawPerTurn, TEXT("AskDrawReplace"), false);
			}
			else if (CurrentPhase == EHeroKillTurnPhase::Discard)
			{
				const int32 Limit = QueryHandLimit(ActiveSeat);
				const int32 HandNum = Zones.GetHandCards(ActiveSeat).Num();
				if (HandNum > Limit)
				{
					DispatchSingleFact(EHKAtomicMoment::T13, EHKUnitKind::PerPhase, static_cast<uint64>(TurnNumber), ActiveSeat, ActiveSeat, HandNum - Limit, TEXT("AskDiscardPhase"), false);
				}
			}
			break;
		}
		case EHKTurnResumeStep::Draw_AfterD01:
		{
			if (!bPendingDrawReplaced)
			{
				ResumeStep = EHKTurnResumeStep::Draw_AfterD03;
				DispatchSingleFact(EHKAtomicMoment::D03, EHKUnitKind::PerPhase, static_cast<uint64>(TurnNumber), ActiveSeat, ActiveSeat, BaseDrawPerTurn, TEXT("ModifyNormalDraw"), false);
			}
			break;
		}
		case EHKTurnResumeStep::Draw_AfterD03:
		{
			const int32 FinalDraw = FMath::Max(0, BaseDrawPerTurn + PendingDrawModifierDelta);
			if (FinalDraw > 0)
			{
				FHKDrawWriteInput DrawIn;
				DrawIn.ActorSeat = ActiveSeat;
				DrawIn.BeneficiarySeat = ActiveSeat;
				DrawIn.RequestedCount = FinalDraw;
				DrawIn.Reason = EHKCardMoveReason::NormalDraw;
				DrawIn.DestinationKind = EHKDrawDestinationKind::OwnerHand;
				DrawIn.ReasonTag = TEXT("NormalDrawPhase");
				FHKCardMoveWriteResult DrawRes;
				FString DrawErr;
				TryCommitDraw(DrawIn, DrawRes, DrawErr);
			}
			break;
		}
		case EHKTurnResumeStep::Draw_AfterD04:
		{
			FHKCardMoveWriteResult DrawRes;
			FString DrawErr;
			FinishDrawWrite(DrawRes, DrawErr);
			break;
		}
		case EHKTurnResumeStep::Play_AfterC02:
		{
			uint64 RootId = 0ULL;
			FString PlayErr;
			FinishPlayCommit(PendingPlay.Seat, RootId, PlayErr);
			break;
		}
		case EHKTurnResumeStep::Discard_AfterMove:
		{
			PendingDiscard = FPendingDiscardTurn();
			PendingPhaseTarget = EHeroKillTurnPhase::End;
			ExitPhase(EHeroKillTurnPhase::Discard);
			break;
		}
		case EHKTurnResumeStep::Phase_AfterT05:
		{
			ResumeStep = EHKTurnResumeStep::Phase_AfterT06;
			DispatchSingleFact(EHKAtomicMoment::T06, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), ActiveSeat, ActiveSeat, static_cast<int32>(CurrentPhase), TEXT("PhaseEnd"), false);
			break;
		}
		case EHKTurnResumeStep::Phase_AfterT06:
		{
			if (CurrentPhase == EHeroKillTurnPhase::End)
			{
				FinishCurrentTurnAndRotate();
			}
			else
			{
				EnterPhase(PendingPhaseTarget);
			}
			break;
		}
		case EHKTurnResumeStep::Turn_AfterT08:
		{
			ResumeStep = EHKTurnResumeStep::Turn_AfterT09;
			DispatchSingleFact(EHKAtomicMoment::T09, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), ActiveSeat, ActiveSeat, 0, TEXT("TurnEnd"), false);
			break;
		}
		case EHKTurnResumeStep::Turn_AfterT09:
		case EHKTurnResumeStep::Turn_AfterT11:
		{
			if (ClearTurnEndStatuses(ActiveSeat))
			{
				ResumeStep = Step;
				break;
			}
			Registry.ResetTurnQuotas();
			ResumeStep = EHKTurnResumeStep::Turn_AfterS09;
			DispatchSingleFact(EHKAtomicMoment::S09, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), ActiveSeat, ActiveSeat, 0, TEXT("ResetTurnQuota"), false);
			break;
		}
		case EHKTurnResumeStep::Turn_AfterS09:
		{
			if (Players.IsValidIndex(ActiveSeat))
			{
				Players[ActiveSeat].PerTurnCounter = 0;
				++Players[ActiveSeat].CompletedTurnCount;
			}

			PendingSeatsThisRound.Remove(ActiveSeat);
			if (CheckImmediateDeathOutcome())
			{
				break;
			}

			if (PendingSeatsThisRound.IsEmpty())
			{
				EvaluateRoundEndAndOutcome();
			}
			else
			{
				const int32 NextSeat = FindNextAliveSeatAfter(ActiveSeat);
				if (NextSeat == INDEX_NONE)
				{
					EvaluateRoundEndAndOutcome();
				}
				else
				{
					ArriveTurnForSeat(NextSeat);
				}
			}
			break;
		}
		case EHKTurnResumeStep::Round_AfterG06:
		{
			const bool bBothPilesEmpty = Zones.GetDrawPile().IsEmpty() && Zones.GetDiscardPile().IsEmpty();
			if (bBothPilesEmpty && !bAnyProgressThisRound)
			{
				MatchEndKind = EHKMatchEndKind::DrawExhausted;
				DispatchSingleFact(EHKAtomicMoment::G07, EHKUnitKind::PerMatch, 0ULL, ActiveSeat, ActiveSeat, static_cast<int32>(MatchEndKind), TEXT("DrawExhausted"), false);
				DispatchSingleFact(EHKAtomicMoment::G08, EHKUnitKind::PerMatch, 0ULL, ActiveSeat, ActiveSeat, static_cast<int32>(MatchEndKind), TEXT("MatchEnded"), false);
				break;
			}
			if (CompletedRounds >= MaxRounds)
			{
				MatchEndKind = EHKMatchEndKind::DrawRoundLimit;
				DispatchSingleFact(EHKAtomicMoment::G07, EHKUnitKind::PerMatch, 0ULL, ActiveSeat, ActiveSeat, static_cast<int32>(MatchEndKind), TEXT("DrawRoundLimit"), false);
				DispatchSingleFact(EHKAtomicMoment::G08, EHKUnitKind::PerMatch, 0ULL, ActiveSeat, ActiveSeat, static_cast<int32>(MatchEndKind), TEXT("MatchEnded"), false);
				break;
			}
			BeginNewRound();
			break;
		}
		default:
			break;
		}
	}

	bPumpingStateMachine = false;
}

void FHKTurnPhaseKernel::BeginNewRound()
{
	if (MatchEndKind != EHKMatchEndKind::InProgress)
	{
		return;
	}
	++RoundNumber;
	bAnyProgressThisRound = false;
	PendingSeatsThisRound.Reset();
	for (int32 s = 0; s < SeatCount; ++s)
	{
		if (Players[s].bAlive)
		{
			PendingSeatsThisRound.Add(s);
		}
	}

	const int32 StartSeat = Players[FirstActiveSeat].bAlive ? FirstActiveSeat : FindNextAliveSeatAfter(FirstActiveSeat);
	if (StartSeat == INDEX_NONE)
	{
		EvaluateRoundEndAndOutcome();
		return;
	}

	PendingRoundStartSeat = StartSeat;
	ResumeStep = EHKTurnResumeStep::Round_AfterG05;
	DispatchSingleFact(EHKAtomicMoment::G05, EHKUnitKind::PerRound, static_cast<uint64>(RoundNumber), StartSeat, StartSeat, RoundNumber, TEXT("RoundStart"), false);
	PumpTurnStateMachine();
}

void FHKTurnPhaseKernel::ArriveTurnForSeat(int32 Seat)
{
	if (MatchEndKind != EHKMatchEndKind::InProgress)
	{
		return;
	}
	ActiveSeat = Seat;
	CurrentPhase = EHeroKillTurnPhase::Start;
	bCurrentTurnInterruptedByDeath = false;
	bDrawPhaseDoneThisTurn = false;
	StrikesUsedThisTurn = 0;

	ResumeStep = EHKTurnResumeStep::Turn_AfterT01;
	DispatchSingleFact(EHKAtomicMoment::T01, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber + 1), Seat, Seat, 0, TEXT("TurnArrive"), false);
	PumpTurnStateMachine();
}

void FHKTurnPhaseKernel::EnterPhase(EHeroKillTurnPhase Phase)
{
	if (MatchEndKind != EHKMatchEndKind::InProgress || bCurrentTurnInterruptedByDeath)
	{
		return;
	}
	CurrentPhase = Phase;
	ResumeStep = EHKTurnResumeStep::Phase_AfterT03;
	DispatchSingleFact(EHKAtomicMoment::T03, EHKUnitKind::PerPhase, static_cast<uint64>(Phase), ActiveSeat, ActiveSeat, static_cast<int32>(Phase), TEXT("BeforePhaseEnter"), false);
	PumpTurnStateMachine();
}

void FHKTurnPhaseKernel::ExitPhase(EHeroKillTurnPhase Phase)
{
	ResumeStep = EHKTurnResumeStep::Phase_AfterT05;
	DispatchSingleFact(EHKAtomicMoment::T05, EHKUnitKind::PerPhase, static_cast<uint64>(Phase), ActiveSeat, ActiveSeat, static_cast<int32>(Phase), TEXT("BeforePhaseExit"), false);
	PumpTurnStateMachine();
}

bool FHKTurnPhaseKernel::TryAdvancePhase(FString& OutError)
{
	OutError.Reset();
	if (!bStarted || MatchEndKind != EHKMatchEndKind::InProgress)
	{
		OutError = TEXT("对局未启动或已终局，禁止推进阶段。");
		return false;
	}
	if (OpenRequest.bOpen || bWaitingOpeningWindow || ResumeStep != EHKTurnResumeStep::None)
	{
		OutError = TEXT("存在挂起请求或开局/阶段续点未结清，禁止推进阶段。");
		return false;
	}
	if (!Players.IsValidIndex(ActiveSeat) || !Players[ActiveSeat].bAlive)
	{
		OutError = TEXT("当前行动席已死亡，禁止推进阶段。");
		return false;
	}
	if (CurrentPhase == EHeroKillTurnPhase::Play)
	{
		OutError = TEXT("出牌阶段须调用 TryEndPlay 主动结束，禁止普通推进。");
		return false;
	}
	if (CurrentPhase == EHeroKillTurnPhase::Discard)
	{
		if (Zones.GetHandCards(ActiveSeat).Num() > QueryHandLimit(ActiveSeat))
		{
			OutError = TEXT("手牌仍超过手牌上限，必须先弃置超出张数。");
			return false;
		}
	}

	BeginRootBudgetScope(NextEventId);
	if (CurrentPhase != EHeroKillTurnPhase::End)
	{
		PendingPhaseTarget = static_cast<EHeroKillTurnPhase>(static_cast<uint8>(CurrentPhase) + 1U);
	}
	ExitPhase(CurrentPhase);
	CloseRootBudgetIfIdle();
	return MatchEndKind != EHKMatchEndKind::Faulted;
}

bool FHKTurnPhaseKernel::TryEndPlay(int32 Seat, FString& OutError)
{
	OutError.Reset();
	if (!bStarted || MatchEndKind != EHKMatchEndKind::InProgress || OpenRequest.bOpen)
	{
		OutError = TEXT("对局非运行态或存在挂起请求。");
		return false;
	}
	if (Seat != ActiveSeat || CurrentPhase != EHeroKillTurnPhase::Play)
	{
		OutError = TEXT("仅当前行动席在出牌阶段可主动结束出牌。");
		return false;
	}
	BeginRootBudgetScope(NextEventId);
	PendingPhaseTarget = EHeroKillTurnPhase::Discard;
	ExitPhase(EHeroKillTurnPhase::Play);
	CloseRootBudgetIfIdle();
	return MatchEndKind != EHKMatchEndKind::Faulted;
}

bool FHKTurnPhaseKernel::TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError)
{
	OutError.Reset();
	if (!bStarted || MatchEndKind != EHKMatchEndKind::InProgress || OpenRequest.bOpen)
	{
		OutError = TEXT("对局非运行态或存在挂起请求。");
		return false;
	}
	if (Seat != ActiveSeat || CurrentPhase != EHeroKillTurnPhase::Discard)
	{
		OutError = TEXT("仅当前行动席在弃牌阶段可提交弃牌。");
		return false;
	}
	const int32 HandNum = Zones.GetHandCards(Seat).Num();
	const int32 Limit = QueryHandLimit(Seat);
	const int32 Required = FMath::Max(0, HandNum - Limit);
	if (Required <= 0 || EntityCardIds.Num() != Required)
	{
		OutError = FString::Printf(TEXT("弃牌阶段须恰好弃置 %d 张超出上限的手牌。"), Required);
		return false;
	}

	FHKCardMoveWriteInput DiscIn;
	DiscIn.ActorSeat = Seat;
	DiscIn.Reason = EHKCardMoveReason::DiscardPhase;
	DiscIn.ReasonTag = TEXT("DiscardPhase");
	for (const int32 CardId : EntityCardIds)
	{
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardId);
		if (Card == nullptr || Card->Location.OwnerSeat != Seat || Card->Location.Zone != EHeroKillCardZone::Hand)
		{
			OutError = TEXT("弃牌阶段仅允许弃置本人手牌区的实体牌。");
			return false;
		}
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = Card->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		DiscIn.BatchRequest.Items.Add(Item);
	}

	BeginRootBudgetScope(NextEventId);
	FHKCardMoveWriteResult DiscRes;
	if (!TryCommitMoveBatch(MoveTemp(DiscIn), DiscRes, OutError))
	{
		return false;
	}
	if (HasBlockingWindow())
	{
		PendingDiscard.bActive = true;
		PendingDiscard.Seat = Seat;
		ResumeStep = EHKTurnResumeStep::Discard_AfterMove;
		return true;
	}
	PendingPhaseTarget = EHeroKillTurnPhase::End;
	ExitPhase(EHeroKillTurnPhase::Discard);
	CloseRootBudgetIfIdle();
	return MatchEndKind != EHKMatchEndKind::Faulted;
}

void FHKTurnPhaseKernel::FinishCurrentTurnAndRotate()
{
	if (MatchEndKind != EHKMatchEndKind::InProgress)
	{
		return;
	}

	if (!bCurrentTurnInterruptedByDeath)
	{
		ResumeStep = EHKTurnResumeStep::Turn_AfterT08;
		DispatchSingleFact(EHKAtomicMoment::T08, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), ActiveSeat, ActiveSeat, 0, TEXT("BeforeTurnEnd"), false);
		PumpTurnStateMachine();
	}
	else
	{
		ResumeStep = EHKTurnResumeStep::Turn_AfterT11;
		PumpTurnStateMachine();
	}
}

bool FHKTurnPhaseKernel::TryMarkSeatDead(int32 Seat, FString& OutError)
{
	OutError.Reset();
	if (!bStarted || !Players.IsValidIndex(Seat))
	{
		OutError = TEXT("座位越界或对局未启动。");
		return false;
	}
	if (!Players[Seat].bAlive)
	{
		OutError = TEXT("该座位已死亡，禁止重复结算死亡。");
		return false;
	}

	Players[Seat].bAlive = false;
	Players[Seat].CurrentHp = FMath::Min(0, Players[Seat].CurrentHp);
	Registry.MarkOwnerDead(Seat, NextCommitSeq++);
	PendingSeatsThisRound.Remove(Seat);

	if (CheckImmediateDeathOutcome())
	{
		return true;
	}

	// B132：回合归属者非终局死亡，先清理其悬空开放请求与出牌意图，再发 T11 按显式续点收尾，绝不提前换席
	if (Seat == ActiveSeat)
	{
		bCurrentTurnInterruptedByDeath = true;
		PlayIntent = FHKPlayIntentDraft();
		OpenRequest.Reset();
		WindowStack.Reset();
		SeqDiscard = FSequentialDiscardState();
		ResetPendingBusiness();
		ResumeStep = EHKTurnResumeStep::Turn_AfterT11;
		DispatchSingleFact(EHKAtomicMoment::T11, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), Seat, Seat, 0, TEXT("TurnInterruptedByDeath"), false);
		PumpTurnStateMachine();
	}
	return true;
}

bool FHKTurnPhaseKernel::CheckImmediateDeathOutcome()
{
	bool bAnyAllyAlive = false;
	bool bAnyEnemyAlive = false;
	bool bHumanDead = false;

	for (const FHeroKillPlayerState& P : Players)
	{
		if (P.bAlive)
		{
			if (P.Faction == EHeroKillBattleFaction::Ally) bAnyAllyAlive = true;
			if (P.Faction == EHeroKillBattleFaction::Enemy) bAnyEnemyAlive = true;
		}
		else if (P.bIsHuman)
		{
			bHumanDead = true;
		}
	}

	if (!bAnyAllyAlive && !bAnyEnemyAlive)
	{
		MatchEndKind = EHKMatchEndKind::TieDeath;
	}
	else if (bHumanDead || !bAnyAllyAlive)
	{
		MatchEndKind = EHKMatchEndKind::EnemyWin;
	}
	else if (!bAnyEnemyAlive)
	{
		MatchEndKind = EHKMatchEndKind::AllyWin;
	}
	else
	{
		return false;
	}

	OpenRequest.Reset();
	WindowStack.Reset();
	SeqDiscard = FSequentialDiscardState();
	ResetPendingBusiness();
	ResumeStep = EHKTurnResumeStep::None;
	DispatchSingleFact(EHKAtomicMoment::G07, EHKUnitKind::PerMatch, 0ULL, ActiveSeat, ActiveSeat, static_cast<int32>(MatchEndKind), TEXT("OutcomeDecided"), false);
	DispatchSingleFact(EHKAtomicMoment::G08, EHKUnitKind::PerMatch, 0ULL, ActiveSeat, ActiveSeat, static_cast<int32>(MatchEndKind), TEXT("MatchEnded"), false);
	return true;
}

void FHKTurnPhaseKernel::EvaluateRoundEndAndOutcome()
{
	if (CheckImmediateDeathOutcome())
	{
		return;
	}

	++CompletedRounds;
	ResumeStep = EHKTurnResumeStep::Round_AfterG06;
	DispatchSingleFact(EHKAtomicMoment::G06, EHKUnitKind::PerRound, static_cast<uint64>(CompletedRounds), ActiveSeat, ActiveSeat, CompletedRounds, TEXT("RoundEnd"), false);
	if (!bPumpingStateMachine)
	{
		PumpTurnStateMachine();
	}
}

int32 FHKTurnPhaseKernel::FindNextAliveSeatAfter(int32 Seat) const
{
	for (int32 Offset = 1; Offset <= SeatCount; ++Offset)
	{
		const int32 Candidate = (Seat + Offset) % SeatCount;
		if (Players.IsValidIndex(Candidate) && Players[Candidate].bAlive)
		{
			return Candidate;
		}
	}
	return INDEX_NONE;
}

bool FHKTurnPhaseKernel::ScheduleSkipPhase(int32 Seat, EHeroKillTurnPhase Phase, const FString& Reason, FString& OutError)
{
	OutError.Reset();
	if (!Players.IsValidIndex(Seat))
	{
		OutError = TEXT("跳过阶段目标席位越界。");
		return false;
	}
	bool bAlreadyScheduled = false;
	ScheduledSkipPhases.FindOrAdd(Seat).Add(Phase, &bAlreadyScheduled);
	bAnyProgressThisRound |= !bAlreadyScheduled;
	return true;
}

bool FHKTurnPhaseKernel::ScheduleSkipFullTurn(int32 Seat, const FString& Reason, FString& OutError)
{
	OutError.Reset();
	if (!Players.IsValidIndex(Seat))
	{
		OutError = TEXT("跳整回合目标席位越界。");
		return false;
	}
	bool bAlreadyScheduled = false;
	ScheduledSkipFullTurns.Add(Seat, &bAlreadyScheduled);
	bAnyProgressThisRound |= !bAlreadyScheduled;
	return true;
}

bool FHKTurnPhaseKernel::TryAddStatus(const FHKTurnScopedStatus& Status, FString& OutError)
{
	OutError.Reset();
	if (Status.StatusId.IsEmpty() || !Players.IsValidIndex(Status.OwnerSeat))
	{
		OutError = TEXT("状态定义或持有席非法。");
		return false;
	}
	ActiveStatuses.Add(Status);
	bAnyProgressThisRound = true;
	DispatchSingleFact(EHKAtomicMoment::S04, EHKUnitKind::PerOpportunity, static_cast<uint64>(ActiveStatuses.Num()), Status.OwnerSeat, Status.OwnerSeat, 1, Status.StatusId, false);
	return true;
}

bool FHKTurnPhaseKernel::TryAddDelayedBinding(int32 EntityCardId, int32 OwnerSeat, const FString& EffectiveCardId, FString& OutError)
{
	OutError.Reset();
	if (!Players.IsValidIndex(OwnerSeat) || EffectiveCardId.IsEmpty())
	{
		OutError = TEXT("延时绑定参数非法。");
		return false;
	}
	FHKDelayedCardBinding B;
	B.EntityCardId = EntityCardId;
	B.OwnerSeat = OwnerSeat;
	B.EffectiveCardId = EffectiveCardId;
	B.bActive = true;
	DelayedBindings.Add(EntityCardId, MoveTemp(B));
	return true;
}

bool FHKTurnPhaseKernel::ExpireStatusesOnTurnArrive(int32 Seat)
{
	for (int32 i = ActiveStatuses.Num() - 1; i >= 0; --i)
	{
		if (ActiveStatuses[i].bExpireOnAnchorTurnArrive && ActiveStatuses[i].AnchorSeat == Seat)
		{
			const FHKTurnScopedStatus Removed = ActiveStatuses[i];
			ActiveStatuses.RemoveAt(i);
			bAnyProgressThisRound = true;
			DispatchSingleFact(EHKAtomicMoment::S05, EHKUnitKind::PerOpportunity, static_cast<uint64>(i + 1), Removed.OwnerSeat, Removed.OwnerSeat, 0, Removed.StatusId, false);
			if (HasBlockingWindow() || MatchEndKind != EHKMatchEndKind::InProgress)
			{
				return true;
			}
		}
	}
	return false;
}

bool FHKTurnPhaseKernel::ClearTurnEndStatuses(int32 Seat)
{
	for (int32 i = ActiveStatuses.Num() - 1; i >= 0; --i)
	{
		if (ActiveStatuses[i].OwnerSeat == Seat && ActiveStatuses[i].bClearAtTurnEnd && !ActiveStatuses[i].bPersistAcrossTurns)
		{
			const FHKTurnScopedStatus Removed = ActiveStatuses[i];
			ActiveStatuses.RemoveAt(i);
			bAnyProgressThisRound = true;
			DispatchSingleFact(EHKAtomicMoment::S05, EHKUnitKind::PerOpportunity, static_cast<uint64>(i + 1), Removed.OwnerSeat, Removed.OwnerSeat, 0, Removed.StatusId, false);
			if (HasBlockingWindow() || MatchEndKind != EHKMatchEndKind::InProgress)
			{
				return true;
			}
		}
	}
	return false;
}
