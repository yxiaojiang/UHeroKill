// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的同局六阶段显式续点状态机（对标 M3 完整契约：T01～T14/D01/D03/D04/G05～G08/S05/S09、轮限与双空平局、非归属席死亡清理、门神到期清理与 B132 收尾）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，与 M4 全部战斗帧共享同一对局状态、预算、事件号与请求序列。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::BeginFreshRootScope(const FString& CommandStr, const TArray<FString>& Inputs, bool bChargeInitialRootBudget, FString& OutError, bool bMarkTurnLifecycle)
{
	CurrentRootEventId = NextEventId++;
	bInTurnLifecycleRoot = bMarkTurnLifecycle;
	ResetDiagnosticAndCommand(CommandStr, Inputs);
	if (bChargeInitialRootBudget)
	{
		return TryReserveAndConsumeBudget(1, CommandStr, OutError);
	}
	return true;
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::ScheduleSkipPhase(int32 Seat, EHeroKillTurnPhase Phase, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !Players.IsValidIndex(Seat))
	{
		OutError = TEXT("计划跳过阶段失败：对局未运行或座位越界");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	ScheduledSkipPhases.FindOrAdd(Seat).FindOrAdd(Phase).AddUnique(TEXT("SkipPhase"));
	return true;
}

bool FHKBattleFlowKernel::ScheduleSkipFullTurn(int32 Seat, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !Players.IsValidIndex(Seat))
	{
		OutError = TEXT("计划跳过整回合失败：对局未运行或座位越界");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	ScheduledSkipFullTurns.Add(Seat);
	return true;
}

bool FHKBattleFlowKernel::TryAddTurnStatus(const FHKFlowTurnStatus& Status, FString& OutError)
{
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || Status.StatusId.IsEmpty() || !Players.IsValidIndex(Status.OwnerSeat))
	{
		OutError = TEXT("状态定义或持有席非法");
		return false;
	}
	ActiveTurnStatuses.Add(Status);
	FHKFactParticipants P;
	P.ActorSeat = Status.OwnerSeat;
	P.AffectedSeat = Status.OwnerSeat;
	return PublishSingleFact(EHKAtomicMoment::S04, EHKUnitKind::PerOpportunity, static_cast<uint64>(ActiveTurnStatuses.Num()),
		P, 1, Status.StatusId, 0ULL, 0ULL, 0ULL, false, false, OutError);
}
#endif

bool FHKBattleFlowKernel::TryBindMenShenProtection(int32 ProtectorSeat, int32 ProtectedSeat, int32 BinderSeat, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(ProtectorSeat) || !IsSeatAlive(ProtectedSeat) || !IsSeatAlive(BinderSeat))
	{
		OutError = TEXT("门神绑定失败：席位非法或已阵亡");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (ProtectorSeat == ProtectedSeat)
	{
		OutError = TEXT("门神保护者与被保护对象不能相同");
		return false;
	}
	const FHKSeatCombatProfile Existing = GetProfile(ProtectorSeat);
	if (!Existing.bHasMenShenTakeover)
	{
		OutError = TEXT("门神绑定失败：保护席未具备真实门神能力来源");
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || BinderSeat != TurnOwnerSeat)
	{
		OutError = TEXT("门神绑定失败：仅限出牌阶段由当前行动席指定保护对象");
		return false;
	}
	FHKSeatCombatProfile& Prof = SeatProfiles.FindOrAdd(ProtectorSeat);
	Prof.MenShenProtectedSeat = ProtectedSeat;
	Prof.MenShenBoundBySeat = BinderSeat;
	return true;
}

bool FHKBattleFlowKernel::TryActivateActiveSkill(int32 ActorSeat, const FString& SkillId, const TArray<int32>& CostCardIds, int32 TargetSeat, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法发动主动技能");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || ActorSeat != TurnOwnerSeat || !IsSeatAlive(ActorSeat))
	{
		OutError = TEXT("仅当前存活回合归属席在出牌阶段可发动主动技能");
		return false;
	}
	const FString Key = FString::Printf(TEXT("%d:%s"), ActorSeat, *SkillId);
	const FHKActiveSkillSpec* Spec = ActiveSkillsByKey.Find(Key);
	const uint64* SrcIdPtr = ActiveSkillSourceIdsByKey.Find(Key);
	const FHKSourceInstance* Inst = SrcIdPtr ? Registry.FindInstance(*SrcIdPtr) : nullptr;
	if (!Spec || !Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->DisableTokens.Num() > 0)
	{
		OutError = TEXT("主动技能未注册、已失效或被封锁");
		return false;
	}
	if (!Registry.HasAvailableQuota(*SrcIdPtr))
	{
		OutError = TEXT("主动技能次数额度已用尽");
		return false;
	}
	if (!IsSeatAlive(TargetSeat) || (Spec->bSelfTargetOnly && TargetSeat != ActorSeat))
	{
		OutError = TEXT("主动技能目标非法，零副作用拒绝");
		return false;
	}
	if (CostCardIds.Num() != Spec->CostDiscardCount)
	{
		OutError = TEXT("主动技能费用张数不匹配，零副作用拒绝");
		return false;
	}
	TSet<int32> SeenCost;
	for (int32 CId : CostCardIds)
	{
		if (SeenCost.Contains(CId))
		{
			OutError = TEXT("主动技能费用包含重复牌");
			return false;
		}
		SeenCost.Add(CId);
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CId);
		if (!Card || Card->Location.OwnerSeat != ActorSeat
			|| (Card->Location.Zone != EHeroKillCardZone::Hand && Card->Location.Zone != EHeroKillCardZone::Equipment))
		{
			OutError = TEXT("主动技能费用牌不属于行动席手牌或装备区，零副作用拒绝");
			return false;
		}
	}

	// 写前只读预演费用移牌并探测是否会触发费用监听窗，再与根槽联合预留预算，防止超限时提前消耗限次或进展标记。
	const uint64 PreviewRootEv = NextEventId;
	bool bCostNeedsWin = false;
	FHKCardMoveWriteInput CostIn;
	if (CostCardIds.Num() > 0)
	{
		CostIn.BattleId = BattleId;
		CostIn.RootEventId = PreviewRootEv;
		CostIn.ParentEventId = PreviewRootEv;
		CostIn.EventId = PreviewRootEv + 1ULL;
		CostIn.BusinessBatchId = NextBatchId;
		CostIn.CommitSeq = NextCommitSeq;
		CostIn.ActorSeat = ActorSeat;
		CostIn.TurnOwnerSeat = TurnOwnerSeat;
		CostIn.Reason = EHKCardMoveReason::CostPayment;
		CostIn.ReasonTag = SkillId;
		for (int32 CId : CostCardIds)
		{
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(CId);
			FHeroKillCardMoveItem It;
			It.EntityCardId = CId;
			It.FromLocation = Card->Location;
			It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			CostIn.BatchRequest.Items.Add(It);
		}
		if (!PreviewCardMoveNeedsWindow(CostIn, true, bCostNeedsWin, OutError))
		{
			return false;
		}
	}

	if (!BeginFreshRootScope(FString::Printf(TEXT("ActiveSkill(Seat=%d,Skill=%s)"), ActorSeat, *SkillId), {}, false, OutError, false))
	{
		return false;
	}
	const int32 TotalNeededSlots = 1 + (bCostNeedsWin ? 1 : 0);
	if (!TryReserveBudgetSlots(TotalNeededSlots, TEXT("ActiveSkillRootAndCostWindow"), OutError))
	{
		return false;
	}
	ConsumeReservedBudgetSlots(1);
	if (!Registry.TryConsumeQuota(*SrcIdPtr, OutError))
	{
		if (bCostNeedsWin)
		{
			ReleaseReservedBudgetSlots(1);
		}
		return false;
	}
	bAnyProgressThisRound = true;
	if (CostCardIds.Num() > 0)
	{
		CostIn.RootEventId = CurrentRootEventId;
		CostIn.ParentEventId = CurrentRootEventId;
		CostIn.EventId = NextEventId++;
		CostIn.BusinessBatchId = NextBatchId++;
		CostIn.CommitSeq = NextCommitSeq++;
		FHKCardMoveWriteResult CostRes;
		if (!CommitCardMove(MoveTemp(CostIn), true, CostRes, OutError, bCostNeedsWin))
		{
			return false;
		}
	}
	bPendingActiveSkillDraw = true;
	PendingActiveSkillActor = ActorSeat;
	PendingActiveSkillTarget = TargetSeat;
	PendingActiveSkillDrawCount = Spec->DrawCount;
	PendingActiveSkillId = SkillId;
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}

void FHKBattleFlowKernel::ClearMenShenBindingsForSeat(int32 Seat)
{
	for (auto& Pair : SeatProfiles)
	{
		FHKSeatCombatProfile& Prof = Pair.Value;
		if (Pair.Key == Seat || Prof.MenShenProtectedSeat == Seat || Prof.MenShenBoundBySeat == Seat)
		{
			Prof.MenShenProtectedSeat = INDEX_NONE;
			Prof.MenShenBoundBySeat = INDEX_NONE;
		}
	}
}

void FHKBattleFlowKernel::CleanupDeadSeatFromRound(int32 DeadSeat)
{
	PendingSeatsThisRound.Remove(DeadSeat);
	ClearMenShenBindingsForSeat(DeadSeat);
}

void FHKBattleFlowKernel::PumpTurnLifecycle()
{
	if (Outcome != EHKBattleOutcome::InProgress || OpenRequest.bOpen || FrameStack.Num() > 0)
	{
		return;
	}
	if (bCurrentTurnInterruptedByDeath)
	{
		TurnResumeStep = EFlowTurnResumeStep::None;
		FinishInterruptedTurnIfIdle();
		return;
	}
	const EFlowTurnResumeStep Step = TurnResumeStep;
	TurnResumeStep = EFlowTurnResumeStep::None;

	FString IgnErr;
	auto EmitPhaseFact = [&](EHKAtomicMoment Moment, EHKUnitKind UnitKind, uint64 UnitIndex, int32 Seat, int32 Amt, const FString& Tag, bool bPushWin) -> bool
	{
		FHKFactParticipants P;
		P.ActorSeat = Seat;
		P.AffectedSeat = Seat;
		return PublishSingleFact(Moment, UnitKind, UnitIndex, P, Amt, Tag, CurrentRootEventId, 0ULL, 0ULL, bPushWin, bPushWin, IgnErr);
	};

	switch (Step)
	{
	case EFlowTurnResumeStep::Phase_AfterT05:
	{
		TurnResumeStep = EFlowTurnResumeStep::Phase_AfterT06;
		EmitPhaseFact(EHKAtomicMoment::T06, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), TurnOwnerSeat, static_cast<int32>(CurrentPhase), TEXT("PhaseEnd"), true);
		break;
	}
	case EFlowTurnResumeStep::Phase_AfterT07:
	case EFlowTurnResumeStep::Phase_AfterT06:
	{
		if (CurrentPhase == EHeroKillTurnPhase::End)
		{
			TurnResumeStep = EFlowTurnResumeStep::Turn_AfterT08;
			EmitPhaseFact(EHKAtomicMoment::T08, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), TurnOwnerSeat, 0, TEXT("BeforeTurnEnd"), true);
		}
		else
		{
			CurrentPhase = PendingPhaseTarget;
			TurnResumeStep = EFlowTurnResumeStep::Phase_AfterT03;
			EmitPhaseFact(EHKAtomicMoment::T03, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), TurnOwnerSeat, static_cast<int32>(CurrentPhase), TEXT("BeforePhaseEnter"), true);
		}
		break;
	}
	case EFlowTurnResumeStep::Phase_AfterT03:
	{
		auto* Pending = ScheduledSkipPhases.Find(TurnOwnerSeat);
		TArray<FString> Reasons;
		if (Pending && Pending->RemoveAndCopyValue(CurrentPhase, Reasons))
		{
			ExecutionLog.Add(FString::Printf(TEXT("TurnSkipPhase:Seat=%d:Phase=%d"), TurnOwnerSeat, static_cast<int32>(CurrentPhase)));
			// T07 监听可能挂起，恢复时直接进入下一阶段或回合收尾。
			if (CurrentPhase != EHeroKillTurnPhase::End)
			{
				PendingPhaseTarget = static_cast<EHeroKillTurnPhase>(static_cast<uint8>(CurrentPhase) + 1U);
			}
			TurnResumeStep = EFlowTurnResumeStep::Phase_AfterT07;
			EmitPhaseFact(EHKAtomicMoment::T07, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), TurnOwnerSeat, static_cast<int32>(CurrentPhase), FString::Join(Reasons, TEXT("|")), true);
			break;
		}
		TurnResumeStep = EFlowTurnResumeStep::Phase_AfterT04;
		EmitPhaseFact(EHKAtomicMoment::T04, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), TurnOwnerSeat, static_cast<int32>(CurrentPhase), TEXT("PhaseStart"), true);
		break;
	}
	case EFlowTurnResumeStep::Phase_AfterT04:
	{
		if (CurrentPhase == EHeroKillTurnPhase::Judgment)
		{
			if (Zones.GetJudgmentCards(TurnOwnerSeat).Num() > 0 && IsSeatAlive(TurnOwnerSeat))
			{
				uint64 DelayEv = 0ULL;
				FString DelayErr;
				BeginDelayedJudgmentPhaseInternal(TurnOwnerSeat, true, DelayEv, DelayErr);
			}
		}
		else if (CurrentPhase == EHeroKillTurnPhase::Draw)
		{
			if (IsSeatAlive(TurnOwnerSeat))
			{
				bPendingDrawReplaced = false;
				PendingDrawModifierDelta = 0;
				TurnResumeStep = EFlowTurnResumeStep::Draw_AfterD01;
				EmitPhaseFact(EHKAtomicMoment::D01, EHKUnitKind::PerPhase, static_cast<uint64>(TurnNumber), TurnOwnerSeat, BaseDrawPerTurn, TEXT("AskDrawReplace"), true);
			}
		}
		else if (CurrentPhase == EHeroKillTurnPhase::Discard)
		{
			const int32 HandLimit = FMath::Max(0, Players[TurnOwnerSeat].CurrentHp);
			const int32 HandNum = Zones.GetHandCards(TurnOwnerSeat).Num();
			if (HandNum > HandLimit)
			{
				EmitPhaseFact(EHKAtomicMoment::T13, EHKUnitKind::PerPhase, static_cast<uint64>(TurnNumber), TurnOwnerSeat, HandNum - HandLimit, TEXT("AskDiscardPhase"), true);
			}
		}
		break;
	}
	case EFlowTurnResumeStep::Draw_AfterD01:
	{
		if (!bPendingDrawReplaced)
		{
			TurnResumeStep = EFlowTurnResumeStep::Draw_AfterD03;
			EmitPhaseFact(EHKAtomicMoment::D03, EHKUnitKind::PerPhase, static_cast<uint64>(TurnNumber), TurnOwnerSeat, BaseDrawPerTurn, TEXT("ModifyNormalDraw"), true);
		}
		break;
	}
	case EFlowTurnResumeStep::Draw_AfterD03:
	{
		const int32 FinalDraw = FMath::Max(0, BaseDrawPerTurn + PendingDrawModifierDelta);
		if (FinalDraw > 0 && IsSeatAlive(TurnOwnerSeat))
		{
			TurnResumeStep = EFlowTurnResumeStep::Draw_AfterD04;
			EmitPhaseFact(EHKAtomicMoment::D04, EHKUnitKind::PerPhase, static_cast<uint64>(TurnNumber), TurnOwnerSeat, FinalDraw, TEXT("BeforeDrawWrite"), true);
		}
		break;
	}
	case EFlowTurnResumeStep::Draw_AfterD04:
	{
		const int32 FinalDraw = FMath::Max(0, BaseDrawPerTurn + PendingDrawModifierDelta);
		if (FinalDraw > 0 && IsSeatAlive(TurnOwnerSeat))
		{
			FHKDrawWriteInput DIn;
			DIn.BattleId = BattleId;
			DIn.RootEventId = CurrentRootEventId;
			DIn.ParentEventId = 0ULL;
			DIn.EventId = NextEventId++;
			DIn.BusinessBatchId = NextBatchId++;
			DIn.CommitSeq = NextCommitSeq++;
			DIn.ActorSeat = TurnOwnerSeat;
			DIn.BeneficiarySeat = TurnOwnerSeat;
			DIn.TurnOwnerSeat = TurnOwnerSeat;
			DIn.RequestedCount = FinalDraw;
			DIn.Reason = EHKCardMoveReason::NormalDraw;
			DIn.ReasonTag = TEXT("TurnNormalDraw");
			FHKCardMoveWriteResult Res;
			FString DrawErr;
			if (CommitDrawCards(MoveTemp(DIn), true, Res, DrawErr) && Res.DrawnEntityIds.Num() > 0)
			{
				bAnyProgressThisRound = true;
			}
		}
		break;
	}
	case EFlowTurnResumeStep::Turn_AfterT08:
	{
		TurnResumeStep = EFlowTurnResumeStep::Turn_AfterT09;
		EmitPhaseFact(EHKAtomicMoment::T09, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), TurnOwnerSeat, 0, TEXT("TurnEnd"), true);
		break;
	}
	case EFlowTurnResumeStep::Turn_AfterT09:
	case EFlowTurnResumeStep::Turn_AfterT11:
	{
		for (int32 i = ActiveTurnStatuses.Num() - 1; i >= 0; --i)
		{
			if (ActiveTurnStatuses[i].OwnerSeat == TurnOwnerSeat && ActiveTurnStatuses[i].bClearAtTurnEnd && !ActiveTurnStatuses[i].bPersistAcrossTurns)
			{
				const FHKFlowTurnStatus Removed = ActiveTurnStatuses[i];
				ActiveTurnStatuses.RemoveAt(i);
				EmitPhaseFact(EHKAtomicMoment::S05, EHKUnitKind::PerOpportunity, static_cast<uint64>(i + 1), Removed.OwnerSeat, 0, Removed.StatusId, true);
				if (OpenRequest.bOpen || FrameStack.Num() > 0 || Outcome != EHKBattleOutcome::InProgress)
				{
					TurnResumeStep = Step;
					return;
				}
			}
		}
		Registry.ResetTurnQuotas();
		TurnResumeStep = EFlowTurnResumeStep::Turn_AfterS09;
		EmitPhaseFact(EHKAtomicMoment::S09, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), TurnOwnerSeat, 0, TEXT("ResetTurnQuota"), true);
		break;
	}
	case EFlowTurnResumeStep::Turn_AfterS09:
	{
		RotateToNextAliveTurnOwner();
		break;
	}
	case EFlowTurnResumeStep::Round_AfterG06:
	{
		const bool bBothPilesEmpty = Zones.GetDrawPile().IsEmpty() && Zones.GetDiscardPile().IsEmpty();
		if (bBothPilesEmpty && !bAnyProgressThisRound)
		{
			EmitPhaseFact(EHKAtomicMoment::G07, EHKUnitKind::PerMatch, 0ULL, TurnOwnerSeat, static_cast<int32>(EHKBattleOutcome::DrawExhausted), TEXT("DrawExhausted"), false);
			EmitPhaseFact(EHKAtomicMoment::G08, EHKUnitKind::PerMatch, 0ULL, TurnOwnerSeat, static_cast<int32>(EHKBattleOutcome::DrawExhausted), TEXT("MatchEnded"), false);
			AbortAllFramesForTerminal(EHKBattleOutcome::DrawExhausted);
			break;
		}
		if (CompletedRounds >= MaxRounds)
		{
			EmitPhaseFact(EHKAtomicMoment::G07, EHKUnitKind::PerMatch, 0ULL, TurnOwnerSeat, static_cast<int32>(EHKBattleOutcome::DrawRoundLimit), TEXT("DrawRoundLimit"), false);
			EmitPhaseFact(EHKAtomicMoment::G08, EHKUnitKind::PerMatch, 0ULL, TurnOwnerSeat, static_cast<int32>(EHKBattleOutcome::DrawRoundLimit), TEXT("MatchEnded"), false);
			AbortAllFramesForTerminal(EHKBattleOutcome::DrawRoundLimit);
			break;
		}
		++RoundNumber;
		bAnyProgressThisRound = false;
		PendingSeatsThisRound.Reset();
		for (int32 s = 0; s < SeatCount; ++s)
		{
			if (IsSeatAlive(s))
			{
				PendingSeatsThisRound.Add(s);
			}
		}
		PendingRoundStartSeat = IsSeatAlive(FirstActiveSeat) ? FirstActiveSeat : INDEX_NONE;
		if (PendingRoundStartSeat == INDEX_NONE)
		{
			for (int32 Off = 1; Off <= SeatCount; ++Off)
			{
				const int32 Cand = GetSeatOffsetOrder(FirstActiveSeat, Off);
				if (IsSeatAlive(Cand)) { PendingRoundStartSeat = Cand; break; }
			}
		}
		TurnResumeStep = EFlowTurnResumeStep::Round_AfterG05;
		EmitPhaseFact(EHKAtomicMoment::G05, EHKUnitKind::PerRound, static_cast<uint64>(RoundNumber),
			PendingRoundStartSeat != INDEX_NONE ? PendingRoundStartSeat : TurnOwnerSeat, RoundNumber, TEXT("RoundStart"), true);
		break;
	}
	case EFlowTurnResumeStep::Round_AfterG05:
	{
		if (PendingRoundStartSeat != INDEX_NONE)
		{
			TurnOwnerSeat = PendingRoundStartSeat;
			PendingRoundStartSeat = INDEX_NONE;
			CurrentPhase = EHeroKillTurnPhase::Start;
			TurnResumeStep = EFlowTurnResumeStep::Turn_AfterT01;
			EmitPhaseFact(EHKAtomicMoment::T01, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber + 1), TurnOwnerSeat, 0, TEXT("TurnArrive"), true);
		}
		break;
	}
	case EFlowTurnResumeStep::Turn_AfterT01:
	{
		// 到点过期：清理以本席回合开始为锚点的状态与门神绑定。
		for (auto& Pair : SeatProfiles)
		{
			if (Pair.Value.MenShenBoundBySeat == TurnOwnerSeat)
			{
				Pair.Value.MenShenProtectedSeat = INDEX_NONE;
				Pair.Value.MenShenBoundBySeat = INDEX_NONE;
			}
		}
		for (int32 i = ActiveTurnStatuses.Num() - 1; i >= 0; --i)
		{
			if (ActiveTurnStatuses[i].bExpireOnAnchorTurnArrive && ActiveTurnStatuses[i].AnchorSeat == TurnOwnerSeat)
			{
				const FHKFlowTurnStatus Removed = ActiveTurnStatuses[i];
				ActiveTurnStatuses.RemoveAt(i);
				EmitPhaseFact(EHKAtomicMoment::S05, EHKUnitKind::PerOpportunity, static_cast<uint64>(i + 1), Removed.OwnerSeat, 0, Removed.StatusId, true);
				if (OpenRequest.bOpen || FrameStack.Num() > 0 || Outcome != EHKBattleOutcome::InProgress)
				{
					TurnResumeStep = EFlowTurnResumeStep::Turn_AfterT01;
					return;
				}
			}
		}
		if (ScheduledSkipFullTurns.Remove(TurnOwnerSeat) > 0)
		{
			ExecutionLog.Add(FString::Printf(TEXT("TurnSkippedFull:Seat=%d"), TurnOwnerSeat));
			TurnResumeStep = EFlowTurnResumeStep::Turn_AfterT10;
			EmitPhaseFact(EHKAtomicMoment::T10, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber + 1), TurnOwnerSeat, 0, TEXT("SkipFullTurn"), true);
		}
		else
		{
			++TurnNumber;
			TurnResumeStep = EFlowTurnResumeStep::Turn_AfterT02;
			EmitPhaseFact(EHKAtomicMoment::T02, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), TurnOwnerSeat, TurnNumber, TEXT("TurnStart"), true);
		}
		break;
	}
	case EFlowTurnResumeStep::Turn_AfterT10:
	{
		RotateToNextAliveTurnOwner();
		break;
	}
	case EFlowTurnResumeStep::Turn_AfterT02:
	{
		CurrentPhase = EHeroKillTurnPhase::Start;
		TurnResumeStep = EFlowTurnResumeStep::Phase_AfterT03;
		EmitPhaseFact(EHKAtomicMoment::T03, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), TurnOwnerSeat, static_cast<int32>(CurrentPhase), TEXT("BeforePhaseEnter"), true);
		break;
	}
	default:
		break;
	}
}

bool FHKBattleFlowKernel::TryAdvancePhase(FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法推进阶段");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (!IsSeatAlive(TurnOwnerSeat))
	{
		OutError = TEXT("当前回合归属席已死亡，无法推进阶段");
		return false;
	}
	if (CurrentPhase == EHeroKillTurnPhase::Play)
	{
		OutError = TEXT("出牌阶段请使用 TryEndPlay 结束出牌");
		return false;
	}
	if (CurrentPhase == EHeroKillTurnPhase::Discard)
	{
		const int32 HandLimit = FMath::Max(0, Players[TurnOwnerSeat].CurrentHp);
		if (Zones.GetHandCards(TurnOwnerSeat).Num() > HandLimit)
		{
			OutError = FString::Printf(TEXT("手牌超出上限（当前 %d > 上限 %d），必须先弃牌"),
				Zones.GetHandCards(TurnOwnerSeat).Num(), HandLimit);
			return false;
		}
	}

	// 每次独立阶段推进均初始化全新根事件与独立根预算作用域，绝不沿用上一业务根预算。
	if (!BeginFreshRootScope(FString::Printf(TEXT("AdvancePhase(Seat=%d,Phase=%d)"), TurnOwnerSeat, static_cast<int32>(CurrentPhase)), {}, true, OutError, true))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::End)
	{
		PendingPhaseTarget = static_cast<EHeroKillTurnPhase>(static_cast<uint8>(CurrentPhase) + 1U);
	}
	TurnResumeStep = EFlowTurnResumeStep::Phase_AfterT05;
	FHKFactParticipants P;
	P.ActorSeat = TurnOwnerSeat;
	P.AffectedSeat = TurnOwnerSeat;
	if (!PublishSingleFact(EHKAtomicMoment::T05, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), P, static_cast<int32>(CurrentPhase), TEXT("BeforePhaseExit"), CurrentRootEventId, 0ULL, 0ULL, true, true, OutError))
	{
		return false;
	}
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}

bool FHKBattleFlowKernel::TryEndPlay(int32 Seat, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || Seat != TurnOwnerSeat)
	{
		OutError = TEXT("仅回合归属席在出牌阶段可结束出牌");
		return false;
	}

	if (!BeginFreshRootScope(FString::Printf(TEXT("EndPlay(Seat=%d)"), Seat), {}, true, OutError, true))
	{
		return false;
	}
	ExpireSpecialInteractionOpportunities();
	PendingPhaseTarget = EHeroKillTurnPhase::Discard;
	TurnResumeStep = EFlowTurnResumeStep::Phase_AfterT05;
	FHKFactParticipants P;
	P.ActorSeat = Seat;
	P.AffectedSeat = Seat;
	if (!PublishSingleFact(EHKAtomicMoment::T05, EHKUnitKind::PerPhase, static_cast<uint64>(CurrentPhase), P, static_cast<int32>(CurrentPhase), TEXT("BeforePhaseExit"), CurrentRootEventId, 0ULL, 0ULL, true, true, OutError))
	{
		return false;
	}
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}

bool FHKBattleFlowKernel::TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Discard || Seat != TurnOwnerSeat)
	{
		OutError = TEXT("仅回合归属席在弃牌阶段可提交弃牌");
		return false;
	}
	const int32 HandLimit = FMath::Max(0, Players[Seat].CurrentHp);
	const int32 Excess = Zones.GetHandCards(Seat).Num() - HandLimit;
	if (Excess <= 0 || EntityCardIds.Num() != Excess)
	{
		OutError = FString::Printf(TEXT("弃牌张数必须精确等于超额手牌数 %d"), FMath::Max(0, Excess));
		return false;
	}

	TSet<int32> Seen;
	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.ParentEventId = 0ULL;
	MoveIn.ActorSeat = Seat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::DiscardPhase;
	MoveIn.ReasonTag = TEXT("TurnDiscardPhase_ExcludedFromLucky");
	for (int32 CId : EntityCardIds)
	{
		if (Seen.Contains(CId))
		{
			OutError = TEXT("弃牌列表包含重复实体 ID");
			return false;
		}
		Seen.Add(CId);
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CId);
		if (!Card || Card->Location.Zone != EHeroKillCardZone::Hand || Card->Location.OwnerSeat != Seat)
		{
			OutError = TEXT("所选弃牌不在回合归属席手牌中");
			return false;
		}
		FHeroKillCardMoveItem It;
		It.EntityCardId = CId;
		It.FromLocation = Card->Location;
		It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveIn.BatchRequest.Items.Add(It);
	}

	// 写前初始化全新独立根预算作用域，防止沿用上个业务根预算。
	if (!BeginFreshRootScope(FString::Printf(TEXT("DiscardForTurn(Seat=%d,Count=%d)"), Seat, EntityCardIds.Num()), {}, true, OutError, true))
	{
		return false;
	}
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.EventId = CurrentRootEventId;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;

	FHKCardMoveWriteResult Res;
	if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError))
	{
		return false;
	}
	bAnyProgressThisRound = true;
	PendingPhaseTarget = EHeroKillTurnPhase::End;
	TurnResumeStep = EFlowTurnResumeStep::Phase_AfterT05;
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}

void FHKBattleFlowKernel::FinishInterruptedTurnIfIdle()
{
	if (!bCurrentTurnInterruptedByDeath || Outcome != EHKBattleOutcome::InProgress || FrameStack.Num() > 0 || OpenRequest.bOpen || TurnResumeStep != EFlowTurnResumeStep::None)
	{
		return;
	}
	// B132：回合归属者非终局死亡后，待在途帧结清立即发布 T11 并按显式续点清理状态/额度后轮转。
	bCurrentTurnInterruptedByDeath = false;
	ExecutionLog.Add(FString::Printf(TEXT("B132TurnOwnerDeathCleanup:Seat=%d"), TurnOwnerSeat));
	FHKFactParticipants P;
	P.ActorSeat = TurnOwnerSeat;
	P.AffectedSeat = TurnOwnerSeat;
	FString IgnErr;
	PublishSingleFact(EHKAtomicMoment::T11, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber), P, 0, TEXT("TurnInterruptedByDeath"), 0ULL, 0ULL, 0ULL, false, false, IgnErr);
	TurnResumeStep = EFlowTurnResumeStep::Turn_AfterT11;
	Advance();
}

void FHKBattleFlowKernel::RotateToNextAliveTurnOwner()
{
	ExpireSpecialInteractionOpportunities();
	if (Players.IsValidIndex(TurnOwnerSeat))
	{
		++Players[TurnOwnerSeat].CompletedTurnCount;
		Players[TurnOwnerSeat].PerTurnCounter = 0;
	}
	ScheduledSkipPhases.Remove(TurnOwnerSeat);
	StrikesUsedThisTurn = 0;
	bCurrentTurnInterruptedByDeath = false;
	PendingSeatsThisRound.Remove(TurnOwnerSeat);
	// 同步剔除本轮内任何已死亡的非归属席，避免轮末计数迟滞。
	for (int32 s = 0; s < SeatCount; ++s)
	{
		if (!IsSeatAlive(s))
		{
			PendingSeatsThisRound.Remove(s);
		}
	}

	if (CheckAndTriggerImmediateTerminal())
	{
		return;
	}

	if (PendingSeatsThisRound.Num() == 0)
	{
		++CompletedRounds;
		TurnResumeStep = EFlowTurnResumeStep::Round_AfterG06;
		FHKFactParticipants P;
		P.ActorSeat = TurnOwnerSeat;
		P.AffectedSeat = TurnOwnerSeat;
		FString IgnErr;
		PublishSingleFact(EHKAtomicMoment::G06, EHKUnitKind::PerRound, static_cast<uint64>(CompletedRounds), P, CompletedRounds, TEXT("RoundEnd"), 0ULL, 0ULL, 0ULL, true, true, IgnErr);
		return;
	}

	int32 NextSeat = INDEX_NONE;
	for (int32 Off = 1; Off <= SeatCount; ++Off)
	{
		const int32 Cand = GetSeatOffsetOrder(TurnOwnerSeat, Off);
		if (IsSeatAlive(Cand))
		{
			NextSeat = Cand;
			break;
		}
	}
	if (NextSeat == INDEX_NONE)
	{
		++CompletedRounds;
		TurnResumeStep = EFlowTurnResumeStep::Round_AfterG06;
		return;
	}

	TurnOwnerSeat = NextSeat;
	CurrentPhase = EHeroKillTurnPhase::Start;
	TurnResumeStep = EFlowTurnResumeStep::Turn_AfterT01;
	FHKFactParticipants P;
	P.ActorSeat = TurnOwnerSeat;
	P.AffectedSeat = TurnOwnerSeat;
	FString IgnErr;
	PublishSingleFact(EHKAtomicMoment::T01, EHKUnitKind::PerTurn, static_cast<uint64>(TurnNumber + 1), P, 0, TEXT("TurnArrive"), 0ULL, 0ULL, 0ULL, true, true, IgnErr);
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TestOnly_SetSeatHp(int32 Seat, int32 NewHp, FString& OutError)
{
	if (!Players.IsValidIndex(Seat)) { OutError = TEXT("座位越界"); return false; }
	Players[Seat].CurrentHp = NewHp;
	return true;
}

bool FHKBattleFlowKernel::TestOnly_SetTurnOwnerSeat(int32 Seat, FString& OutError)
{
	if (!Players.IsValidIndex(Seat)) { OutError = TEXT("座位越界"); return false; }
	TurnOwnerSeat = Seat;
	return true;
}

bool FHKBattleFlowKernel::TestOnly_SetSeatAliveTransition(int32 Seat, bool bAlive, FString& OutError)
{
	if (!Players.IsValidIndex(Seat)) { OutError = TEXT("座位越界"); return false; }
	const bool bPrevAlive = Players[Seat].bAlive;
	if (bPrevAlive == bAlive) { return true; }
	Players[Seat].bAlive = bAlive;
	if (!bAlive)
	{
		CleanupDeadSeatFromRound(Seat);
	}
	else
	{
		if (Players[Seat].CurrentHp <= 0) { Players[Seat].CurrentHp = 1; }
		FHKFactParticipants P; P.ActorSeat = Seat; P.AffectedSeat = Seat;
		return PublishSingleFact(EHKAtomicMoment::L12, EHKUnitKind::PerOpportunity, 0ULL, P, Players[Seat].CurrentHp, TEXT("TestRevive"), 0ULL, 0ULL, 0ULL, true, false, OutError);
	}
	return true;
}

bool FHKBattleFlowKernel::TestOnly_SetMaxRootBudget(int32 NewBudget, FString& OutError)
{
	if (NewBudget < 1) { OutError = TEXT("预算上限至少为 1"); return false; }
	Budget.MaxBudget = NewBudget;
	return true;
}

bool FHKBattleFlowKernel::TestOnly_SetSeatProfile(int32 Seat, const FHKSeatCombatProfile& Profile, FString& OutError)
{
	if (!Players.IsValidIndex(Seat)) { OutError = TEXT("座位越界"); return false; }
	SeatProfiles.Add(Seat, Profile);
	return true;
}

bool FHKBattleFlowKernel::TestOnly_AddListener(const FHKFlowListenerSpec& Spec, uint64& OutSourceId, FString& OutError)
{
	if (!IsSupportedListenerAction(Spec.Action, true, OutError))
	{
		return false;
	}
	FHKFlowListenerSpec EffectiveSpec = Spec;
	if (const int32* Order = SpecialDepOrderBySkillId.Find(EffectiveSpec.Registration.SkillId))
	{
		EffectiveSpec.Registration.SpecialDepOrder = *Order;
	}
	if (EffectiveSpec.Action == EHKFlowListenerAction::CounterStrikeBack && EffectiveSpec.Registration.AllowedAuthPurposes.IsEmpty())
	{
		EffectiveSpec.Registration.bAllowZeroBacking = true;
		EffectiveSpec.Registration.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::StrikeCounter);
		EffectiveSpec.Registration.AllowedAuthRoles.Add(EHKCardRole::Strike);
	}
	else if (EffectiveSpec.Action == EHKFlowListenerAction::FollowupBonusSlash && EffectiveSpec.Registration.AllowedAuthPurposes.IsEmpty())
	{
		EffectiveSpec.Registration.bAllowZeroBacking = true;
		EffectiveSpec.Registration.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::StrikeFollowup);
		EffectiveSpec.Registration.AllowedAuthRoles.Add(EHKCardRole::Strike);
	}
	uint32 Gen = 0U;
	if (!Registry.TryRegisterSource(EffectiveSpec.Registration, NextCommitSeq++, OutSourceId, Gen, OutError)) { return false; }
	ListenersBySourceId.Add(OutSourceId, MoveTemp(EffectiveSpec));
	return true;
}

bool FHKBattleFlowKernel::TestOnly_MoveCardDirect(int32 EntityCardId, const FHeroKillCardLocation& ToLoc, FString& OutError)
{
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityCardId);
	if (!Card) { OutError = TEXT("实体牌不存在"); return false; }
	FHeroKillCardMoveBatchRequest Req;
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = ToLoc;
	Req.Items.Add(Item);
	const FHeroKillCardMoveResult Res = Zones.MoveCards(Req);
	if (!Res.bSuccess) { OutError = Res.ErrorReason; return false; }
	FHKCardMoveWriteInput SyncIn;
	SyncIn.BatchRequest = Req;
	SyncEquipmentListenersForCardMove(SyncIn);
	return true;
}

bool FHKBattleFlowKernel::TestOnly_ForceMarkSeatDeadForTerminal(int32 Seat, FString& OutError)
{
	if (!Players.IsValidIndex(Seat)) { OutError = TEXT("座位越界"); return false; }
	Players[Seat].bAlive = false;
	Players[Seat].CurrentHp = 0;
	CleanupDeadSeatFromRound(Seat);
	CheckAndTriggerImmediateTerminal();
	return true;
}

bool FHKBattleFlowKernel::TestOnly_SetSeatSpecialDeathTransfer(int32 DyingSeat, int32 ReceiverSeat, FString& OutError)
{
	if (!Players.IsValidIndex(DyingSeat) || !Players.IsValidIndex(ReceiverSeat)) { OutError = TEXT("座位越界"); return false; }
	SpecialDeathTransferTargetBySeat.Add(DyingSeat, ReceiverSeat);
	return true;
}

bool FHKBattleFlowKernel::TestOnly_PushFaultProbeFrame(bool bEmptyWaitingInput, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未处于进行中，无法注入推进探针");
		return false;
	}
	if (!BeginFreshRootScope(bEmptyWaitingInput ? TEXT("ProbeEmptyWait") : TEXT("ProbeStall"), {}, false, OutError, false))
	{
		return false;
	}
	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	WindowPool.Acquire(PoolIdx, PoolGen);
	uint64 EvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::PostEventWindow, 0ULL, PoolIdx, PoolGen, true, EvId, OutError, false, true))
	{
		return false;
	}
	FrameStack.Last().FaultProbeMode = bEmptyWaitingInput ? 2U : 1U;
	return true;
}

bool FHKBattleFlowKernel::TestOnly_IsPoolSlotValid(EHKFlowFrameKind Kind, int32 PoolIdx, uint32 Generation) const
{
	switch (Kind)
	{
	case EHKFlowFrameKind::StrikeAttack: return StrikePool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::DamageApply: return DamagePool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::DyingRescue: return DyingPool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::DeathFinalize: return DeathPool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::JudgmentFourStep: return JudgmentPool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::DelayedSettle: return DelayedPool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::TrickResolve: return TrickPool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::NullifyChain: return NullifyPool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::SequentialDiscard: return SeqDiscardPool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::PostEventWindow: return WindowPool.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::SpecialInteraction: return SpecialInterPool.Find(PoolIdx, Generation) != nullptr;
	default: return false;
	}
}
#endif
