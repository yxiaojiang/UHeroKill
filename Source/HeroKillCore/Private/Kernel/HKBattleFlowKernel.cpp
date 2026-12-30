// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的核心生命周期、唯一推进循环 Advance()、M2-D02 安全白名单诊断编码器、预算预留、统一请求校验、三分离监听窗与顺次多弃。
// 依赖：HKBattleFlowKernel.h、HKAtomicCatalog.h。
// 生命周期边界：纯 C++ 隔离战斗内核，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"
#include "HKFrameAdvance.h"

bool FHKBattleFlowKernel::IsExternalMutationBlocked(FString& OutError) const
{
	if (RequestState.OpenRequest.bOpen || FrameStack.Num() > 0 || RootCont.TurnResumeStep != EFlowTurnResumeStep::None || HasPendingRootContinuation())
	{
		OutError = TEXT("当前存在挂起的开放请求、未结清事件帧或续点，禁止插入外部操作");
		return true;
	}
	return false;
}

bool FHKBattleFlowKernel::IsFrameAlive(int32 FrameIdx, uint64 ExpectedEventId) const
{
	return Outcome == EHKBattleOutcome::InProgress
		&& FrameStack.IsValidIndex(FrameIdx)
		&& FrameStack[FrameIdx].EventId == ExpectedEventId;
}

bool FHKBattleFlowKernel::HasPushedChildAbove(int32 FrameIdx, uint64 ExpectedEventId) const
{
	return IsFrameAlive(FrameIdx, ExpectedEventId) && FrameStack.Num() > FrameIdx + 1;
}

bool FHKBattleFlowKernel::TryReserveBudgetSlots(int32 Slots, const FString& SourceTag, FString& OutError)
{
	if (Slots <= 0)
	{
		return true;
	}
	if (!Budget.TryReserve(Slots, OutError))
	{
		OutError = FString::Printf(TEXT("根预算写前预留失败（已用 %d + 已预留 %d + 需要 %d > 上限 %d），来源：%s"),
			Budget.UsedCount, Budget.ReservedCount, Slots, Budget.MaxBudget, *SourceTag);
		SealFault(EHKFaultCode::BudgetExceeded, SourceTag, OutError);
		return false;
	}
	return true;
}

void FHKBattleFlowKernel::ReleaseReservedBudgetSlots(int32 Slots)
{
	if (Slots > 0)
	{
		Budget.ReservedCount = FMath::Max(0, Budget.ReservedCount - Slots);
	}
}

void FHKBattleFlowKernel::ConsumeReservedBudgetSlots(int32 Slots)
{
	if (Slots > 0)
	{
		const int32 FromReserved = FMath::Min(Slots, Budget.ReservedCount);
		Budget.ReservedCount -= FromReserved;
		Budget.UsedCount += Slots;
	}
}

bool FHKBattleFlowKernel::TryReserveAndConsumeBudget(int32 Slots, const FString& SourceTag, FString& OutError)
{
	if (Slots <= 0)
	{
		return true;
	}
	if (!TryReserveBudgetSlots(Slots, SourceTag, OutError))
	{
		return false;
	}
	ConsumeReservedBudgetSlots(Slots);
	return true;
}

bool FHKBattleFlowKernel::HasAnyListenerForMoment(EHKAtomicMoment Moment) const
{
	for (const FHKSourceInstance& Inst : Registry.GetAllInstances())
	{
		if (Inst.bActive && Inst.bOwnerAlive && Inst.DisableTokens.Num() == 0 && Inst.Spec.ListenMoment == Moment)
		{
			return true;
		}
	}
	return false;
}

bool FHKBattleFlowKernel::HasAnyListenerForAnyMoment(const TArray<EHKAtomicMoment>& Moments) const
{
	for (EHKAtomicMoment M : Moments)
	{
		if (HasAnyListenerForMoment(M))
		{
			return true;
		}
	}
	return false;
}

void FHKBattleFlowKernel::ClearAllPendingContinuations()
{
	RootCont.Reset();
}

void FHKBattleFlowKernel::SealFault(EHKFaultCode Code, const FString& LastSource, const FString& Reason)
{
	Outcome = EHKBattleOutcome::Faulted;
	Diagnostic.bValid = true;
	Diagnostic.BattleId = BattleId;
	Diagnostic.DrawPileCount = Zones.GetDrawPile().Num();
	for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
	{
		Diagnostic.SeatHp.Add(Players[Seat].CurrentHp);
		Diagnostic.HandCounts.Add(Zones.GetHandCards(Seat).Num());
	}
	Diagnostic.Code = Code;
	Diagnostic.BattleSeed = BattleSeed;
	Diagnostic.RootEventId = CurrentRootEventId;
	Diagnostic.UsedBudget = Budget.UsedCount;
	Diagnostic.MaxBudget = Budget.MaxBudget;
	Diagnostic.LastSource = LastSource;
	Diagnostic.Reason = Reason;
	if (FrameStack.Num() > 0)
	{
		const FFlowFrame& Top = FrameStack.Last();
		Diagnostic.ParentEventId = Top.ParentEventId;
		Diagnostic.EventId = Top.EventId;
		Diagnostic.FrameKind = Top.Kind;
		Diagnostic.FrameStep = Top.Step;
	}
	if (RequestState.OpenRequest.bOpen) RecordRequestMoment(EHKAtomicMoment::S11, RequestState.OpenRequest.SourceEventId, RequestState.OpenRequest.RequestSeq, RequestState.OpenRequest.ResponderSeat, RequestState.OpenFlowRequestKind, TEXT("AbortedFault"));
	RecordControlMoment(EHKAtomicMoment::Q05, CurrentRootEventId, Diagnostic.ParentEventId, static_cast<int32>(Diagnostic.FrameKind), static_cast<uint64>(Budget.UsedCount), FString::Printf(TEXT("Fault=%d:%s"), static_cast<int32>(Code), *LastSource));
	RequestState.OpenRequest.Reset();
	RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
	ClearAllPendingContinuations();
	for (int32 i = FrameStack.Num() - 1; i >= 0; --i)
	{
		ReleasePoolSlot(FrameStack[i].Kind, FrameStack[i].PoolIndex, FrameStack[i].PoolGeneration);
	}
	FrameStack.Reset();
	Budget.ReservedCount = 0;
}

bool FHKBattleFlowKernel::PushFrame(EHKFlowFrameKind Kind, uint64 ParentEventId, int32 PoolIdx, uint32 PoolGen, bool bChargeBudget, uint64& OutEventId, FString& OutError, bool bUseReservedSlot, bool bUseCurrentRootAsEventId)
{
	if (bChargeBudget)
	{
		if (bUseReservedSlot)
		{
			ConsumeReservedBudgetSlots(1);
		}
		else if (!TryReserveAndConsumeBudget(1, FString::Printf(TEXT("FrameKind=%d"), static_cast<int32>(Kind)), OutError))
		{
			ReleasePoolSlot(Kind, PoolIdx, PoolGen);
			return false;
		}
	}
	const uint64 EvId = (bUseCurrentRootAsEventId && CurrentRootEventId > 0ULL) ? CurrentRootEventId : NextEventId++;
	if (FrameStack.Num() == 0 && CurrentRootEventId == 0ULL)
	{
		CurrentRootEventId = EvId;
		Budget.ActiveRootEventId = EvId;
	}
	FFlowFrame F;
	F.RootEventId = CurrentRootEventId;
	F.ParentEventId = ParentEventId;
	F.EventId = EvId;
	F.Kind = Kind;
	F.PoolIndex = PoolIdx;
	F.PoolGeneration = PoolGen;
	F.Step = 0U;
	if (FrameStack.Num() > 0)
	{
		FrameStack.Last().ExpectedChildEventId = EvId;
	}
	if (bChargeBudget)
	{
		Diagnostic.ChargedEvents.Add(EvId);
		Diagnostic.ParentEvents.Add(ParentEventId);
	}
	if (FrameStack.Num() > 0) RecordControlMoment(EHKAtomicMoment::Q02, EvId, ParentEventId, static_cast<int32>(Kind), static_cast<uint64>(FrameStack.Last().Step), TEXT("PushChild"));
	FrameStack.Add(F);
	OutEventId = EvId;
	return true;
}

void FHKBattleFlowKernel::ReleasePoolSlot(EHKFlowFrameKind Kind, int32 PoolIdx, uint32 PoolGen)
{
	switch (Kind)
	{
	case EHKFlowFrameKind::StrikeAttack: Pools.Strike.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DamageApply:
	case EHKFlowFrameKind::VitalityLoseHp: Pools.Damage.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DyingRescue: Pools.Dying.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DeathFinalize: Pools.Death.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::JudgmentFourStep: Pools.Judgment.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DelayedSettle: Pools.Delayed.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::TrickResolve:
		if (FTrickContext* TC = Pools.Trick.Find(PoolIdx, PoolGen))
		{
			if (TC->bHasReservedDeferredC03)
			{
				TC->bHasReservedDeferredC03 = false;
				ReleaseReservedBudgetSlots(1);
			}
		}
		Pools.Trick.Release(PoolIdx, PoolGen);
		break;
	case EHKFlowFrameKind::NullifyChain: Pools.Nullify.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::SequentialDiscard: Pools.SeqDiscard.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::PostEventWindow:
		if (FWindowContext* Window = Pools.Window.Find(PoolIdx, PoolGen))
		{
			ReleasePendingDrawQuotaIfReserved(*Window);
			FinishLoadoutEffects(*Window);
		}
		Pools.Window.Release(PoolIdx, PoolGen);
		break;
	case EHKFlowFrameKind::SpecialInteraction: Pools.SpecialInter.Release(PoolIdx, PoolGen); break;
	default: break;
	}
}

void FHKBattleFlowKernel::AbortAllFramesForTerminal(EHKBattleOutcome NewOutcome)
{
	Outcome = NewOutcome;
	if (RequestState.OpenRequest.bOpen) RecordRequestMoment(EHKAtomicMoment::S11, RequestState.OpenRequest.SourceEventId, RequestState.OpenRequest.RequestSeq, RequestState.OpenRequest.ResponderSeat, RequestState.OpenFlowRequestKind, TEXT("AbortedTerminal"));
	RequestState.OpenRequest.Reset();
	RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
	ClearAllPendingContinuations();
	// 终局 AbortClean 严禁派生任何新玩法事件或移牌，仅逆序释放内部池槽与栈帧。
	for (int32 i = FrameStack.Num() - 1; i >= 0; --i)
	{
		FrameStack[i].bAbortCleaned = true;
		ReleasePoolSlot(FrameStack[i].Kind, FrameStack[i].PoolIndex, FrameStack[i].PoolGeneration);
	}
	FrameStack.Reset();
	Budget.ReservedCount = 0;
}

bool FHKBattleFlowKernel::CheckAndTriggerImmediateTerminal()
{
	if (Outcome != EHKBattleOutcome::InProgress)
	{
		return true;
	}
	bool bHumanDead = false;
	bool bAnyAllyAlive = false;
	bool bAnyEnemyAlive = false;
	for (const FHeroKillPlayerState& P : Players)
	{
		if (P.bIsHuman && !P.bAlive)
		{
			bHumanDead = true;
		}
		if (P.bAlive)
		{
			if (P.Faction == EHeroKillBattleFaction::Ally) bAnyAllyAlive = true;
			else bAnyEnemyAlive = true;
		}
	}
	if (bAnyAllyAlive && bAnyEnemyAlive && !bHumanDead) return false;
	const auto Result = !bAnyAllyAlive && !bAnyEnemyAlive ? EHKBattleOutcome::TieDeath
		: bHumanDead || !bAnyAllyAlive ? EHKBattleOutcome::EnemyWin : EHKBattleOutcome::AllyWin;
	FHKFactParticipants P;
	P.ActorSeat = TurnOwnerSeat;
	FString Error;
	for (const auto Moment : {EHKAtomicMoment::G07, EHKAtomicMoment::G08})
	{
		PublishSingleFact(Moment, EHKUnitKind::PerMatch, 0, P, static_cast<int32>(Result), TEXT("DeathOutcome"),
			CurrentRootEventId, 0, 0, false, false, Error);
	}
	AbortAllFramesForTerminal(Result);
	return true;
}

int32 FHKBattleFlowKernel::GetSeatOffsetOrder(int32 StartSeat, int32 Offset) const
{
	if (SeatCount <= 0)
	{
		return INDEX_NONE;
	}
	const int32 Base = Players.IsValidIndex(StartSeat) ? StartSeat : 0;
	return (Base + (Offset % SeatCount) + SeatCount) % SeatCount;
}

bool FHKBattleFlowKernel::IsSeatAlive(int32 Seat) const
{
	return Players.IsValidIndex(Seat) && Players[Seat].bAlive;
}

FHKSeatCombatProfile FHKBattleFlowKernel::GetProfile(int32 Seat) const
{
	if (const FHKSeatCombatProfile* Found = SeatProfiles.Find(Seat))
	{
		return *Found;
	}
	return FHKSeatCombatProfile();
}

EHKStepOutcome FHKBattleFlowKernel::Advance()
{
	if (!bStarted || Outcome == EHKBattleOutcome::Faulted)
	{
		return EHKStepOutcome::Faulted;
	}
	if (Outcome != EHKBattleOutcome::InProgress)
	{
		return EHKStepOutcome::Terminal;
	}
	if (bResumingAction) return EHKStepOutcome::Progressed;
	if (RequestState.OpenRequest.bOpen)
	{
		return EHKStepOutcome::WaitingInput;
	}

	int32 OuterGuard = 0;
	while (Outcome == EHKBattleOutcome::InProgress && !RequestState.OpenRequest.bOpen
		&& (FrameStack.Num() > 0 || RootCont.TurnResumeStep != EFlowTurnResumeStep::None || HasPendingRootContinuation()))
	{
		if (++OuterGuard > 4096)
		{
			SealFault(EHKFaultCode::NoProgressStall, TEXT("Advance"), TEXT("推进循环超出安全迭代上限"));
			return EHKStepOutcome::Faulted;
		}
		if (CheckAndTriggerImmediateTerminal())
		{
			return EHKStepOutcome::Terminal;
		}

		if (FrameStack.Num() > 0)
		{
			const EHKStepOutcome StackOut = HKFrameAdvance::RunWithProgress(
				bStarted,
				Outcome,
				RequestState.OpenRequest,
				FrameStack,
				[this]() -> uint64 { return ComputeTopFrameProgressFingerprint(); },
				[this]() -> EHKStepOutcome
				{
					if (CheckAndTriggerImmediateTerminal())
					{
						return EHKStepOutcome::Terminal;
					}
					const int32 TopIdx = FrameStack.Num() - 1;
					if (FrameStack[TopIdx].FaultProbeMode == 1U)
					{
						return EHKStepOutcome::Progressed;
					}
					if (FrameStack[TopIdx].FaultProbeMode == 2U)
					{
						return EHKStepOutcome::WaitingInput;
					}
					EHKStepOutcome StepOut = EHKStepOutcome::Faulted;
					switch (FrameStack[TopIdx].Kind)
					{
					case EHKFlowFrameKind::StrikeAttack:       StepOut = StepStrikeFrame(TopIdx); break;
					case EHKFlowFrameKind::DamageApply:        StepOut = StepDamageFrame(TopIdx); break;
					case EHKFlowFrameKind::DyingRescue:        StepOut = StepDyingFrame(TopIdx); break;
					case EHKFlowFrameKind::DeathFinalize:      StepOut = StepDeathFrame(TopIdx); break;
					case EHKFlowFrameKind::JudgmentFourStep:   StepOut = StepJudgmentFrame(TopIdx); break;
					case EHKFlowFrameKind::DelayedSettle:      StepOut = StepDelayedSettleFrame(TopIdx); break;
					case EHKFlowFrameKind::TrickResolve:       StepOut = StepTrickFrame(TopIdx); break;
					case EHKFlowFrameKind::NullifyChain:       StepOut = StepNullifyFrame(TopIdx); break;
					case EHKFlowFrameKind::SequentialDiscard:  StepOut = StepSeqDiscardFrame(TopIdx); break;
					case EHKFlowFrameKind::PostEventWindow:    StepOut = StepWindowFrame(TopIdx); break;
					case EHKFlowFrameKind::SpecialInteraction: StepOut = StepSpecialInterFrame(TopIdx); break;
					default:
						SealFault(EHKFaultCode::InvalidFrameState, TEXT("Advance"), TEXT("未知帧类型"));
						return EHKStepOutcome::Faulted;
					}
					if (Outcome == EHKBattleOutcome::Faulted || StepOut == EHKStepOutcome::Faulted)
					{
						if (Outcome != EHKBattleOutcome::Faulted)
						{
							SealFault(EHKFaultCode::InternalWriteFailure, TEXT("AdvanceFrameFault"), TEXT("子帧推进返回故障态，强制封口清理"));
						}
						return EHKStepOutcome::Faulted;
					}
					return StepOut;
				},
				[this](EHKStepOutcome DoneOutcome) -> EHKStepOutcome
				{
					const FFlowFrame Finished = FrameStack.Pop();
					if (Finished.ParentEventId > 0ULL || FrameStack.Num() > 0) RecordControlMoment(EHKAtomicMoment::Q03, Finished.EventId, Finished.ParentEventId, static_cast<int32>(Finished.Kind), static_cast<uint64>(Finished.Step), DoneOutcome == EHKStepOutcome::Completed ? TEXT("Completed") : (DoneOutcome == EHKStepOutcome::Aborted ? TEXT("Aborted") : TEXT("Skipped")));
					TOptional<FHKSpecialInteractionInput> Special;
					if (Finished.Kind == EHKFlowFrameKind::SpecialInteraction && Finished.ParentEventId == 0)
					{
						const auto* Interaction = Pools.SpecialInter.Find(Finished.PoolIndex, Finished.PoolGeneration);
						if (Interaction) Special = Interaction->Input;
					}
					TFunction<bool(FHKBattleFlowKernel&, FString&)> Resume;
					if (Finished.Kind == EHKFlowFrameKind::PostEventWindow)
					{
						auto* Window = Pools.Window.Find(Finished.PoolIndex, Finished.PoolGeneration);
						if (Window) Resume = MoveTemp(Window->ResumeAfterWindow);
					}
					ReleasePoolSlot(Finished.Kind, Finished.PoolIndex, Finished.PoolGeneration);
					if (FrameStack.Num() > 0)
					{
						FFlowFrame& Parent = FrameStack.Last();
						if (Parent.bHasChildResult || (Parent.ExpectedChildEventId != 0ULL && Parent.ExpectedChildEventId != Finished.EventId))
						{
							SealFault(EHKFaultCode::InvalidFrameState, TEXT("ChildResultDelivery"), TEXT("子帧返回事件号不匹配或父帧上一子结果尚未消费"));
							return EHKStepOutcome::Faulted;
						}
						Parent.ExpectedChildEventId = 0ULL;
						Parent.bHasChildResult = !Resume;
						Parent.ChildResultEventId = Finished.EventId;
						Parent.bChildSucceeded = (DoneOutcome == EHKStepOutcome::Completed);
						Parent.bChildAborted = (DoneOutcome == EHKStepOutcome::Aborted);
						Parent.ChildNumericValue = Finished.ChildNumericValue;
					}
					if (Special.IsSet())
					{
						const auto& Input = Special.GetValue();
						FString Error;
						if (!PublishSkillMoment(EHKAtomicMoment::S08, Input.ActorSeat, Input.TargetSeat, Input.SourceInstanceId,
							Input.SourceKey, Finished.EventId, DoneOutcome == EHKStepOutcome::Completed, Error))
							return EHKStepOutcome::Faulted;
					}
					if (Resume)
					{
						FString Error;
						const bool bAccepted = Resume(*this, Error);
						if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
						if (!bAccepted)
						{
							ExecutionLog.Add(FString::Printf(TEXT("ActionCancelled:%s"), *Error));
							if (!FrameStack.IsEmpty() && FrameStack.Last().EventId == Finished.ParentEventId)
							{
								FrameStack.Last().bHasChildResult = true;
								FrameStack.Last().bChildAborted = true;
								FrameStack.Last().bChildSucceeded = false;
							}
						}
					}
					return DoneOutcome;
				},
				[this](const FString& FaultReason)
				{
					if (Outcome != EHKBattleOutcome::Faulted)
					{
						SealFault(EHKFaultCode::NoProgressStall, TEXT("AdvanceContract"), FaultReason);
					}
				});

			if (StackOut == EHKStepOutcome::Faulted || Outcome == EHKBattleOutcome::Faulted)
			{
				return EHKStepOutcome::Faulted;
			}
			if (StackOut == EHKStepOutcome::Terminal || Outcome != EHKBattleOutcome::InProgress)
			{
				return EHKStepOutcome::Terminal;
			}
			if (StackOut == EHKStepOutcome::WaitingInput || RequestState.OpenRequest.bOpen)
			{
				return EHKStepOutcome::WaitingInput;
			}
			continue;
		}

		// 非回合正常摸的根级摸牌续点（普通主动技与根级追加摸牌）先于 S08 与后续追加消费回执。
		if (RootCont.PendingDraw.bActive && RootCont.TurnResumeStep != EFlowTurnResumeStep::Draw_AfterD04)
		{
			FString DrawErr;
			if (!ContinueSuspendableDraw(RootCont.PendingDraw, false, DrawErr))
			{
				if (Outcome == EHKBattleOutcome::InProgress)
				{
					RootCont.PendingDraw.Reset();
				}
				return Outcome == EHKBattleOutcome::Faulted ? EHKStepOutcome::Faulted : EHKStepOutcome::Completed;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (FrameStack.Num() > 0 || RequestState.OpenRequest.bOpen) continue;
		}
		if (RootCont.PendingDraw.bHasReceipt && RootCont.TurnResumeStep != EFlowTurnResumeStep::Draw_AfterD04)
		{
			RootCont.PendingDraw.Reset();
			continue;
		}

		// 主动技能费用移牌子树结清后，再执行主动技能本体摸牌（严格遵守 B74 先子树后本体）。
		if (RootCont.bPendingActiveSkillStart)
		{
			RootCont.bPendingActiveSkillStart = false;
			FString Error;
			if (!PublishSkillMoment(EHKAtomicMoment::S07, RootCont.PendingActiveSkillActor, RootCont.PendingActiveSkillTarget,
				RootCont.PendingActiveSource, RootCont.PendingActiveSkillId, CurrentRootEventId, 1, Error)) return EHKStepOutcome::Faulted;
			continue;
		}
		if (RootCont.bPendingActiveSkillDraw)
		{
			RootCont.bPendingActiveSkillDraw = false;
			const int32 ActSeat = RootCont.PendingActiveSkillActor;
			const int32 TgtSeat = RootCont.PendingActiveSkillTarget;
			const int32 DrawCnt = RootCont.PendingActiveSkillDrawCount;
			const FString SkId = RootCont.PendingActiveSkillId;
			if (IsSeatAlive(ActSeat) && IsSeatAlive(TgtSeat) && DrawCnt > 0)
			{
				FHKDrawWriteInput DIn;
				DIn.ParentEventId = CurrentRootEventId;
				DIn.ActorSeat = ActSeat; DIn.BeneficiarySeat = TgtSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
				DIn.RequestedCount = DrawCnt; DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = SkId;
				FString Err;
				if (!BeginSuspendableDraw(RootCont.PendingDraw, MoveTemp(DIn), true, CurrentRootEventId, EHKFlowFrameKind::None, INDEX_NONE, 0U, Err, false))
				{
					if (Outcome == EHKBattleOutcome::InProgress) RootCont.PendingDraw.Reset();
					return EHKStepOutcome::Faulted;
				}
				if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
				if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
				if (FrameStack.Num() == 0 && RootCont.PendingDraw.bHasReceipt) RootCont.PendingDraw.Reset();
			}
			continue;
		}
		if (RootCont.PendingActiveSkillAppendedCursor < RootCont.PendingActiveSkillSnap.OrderedAppendedEffectIds.Num())
		{
			bool bAppPushed = false;
			FString StopReason;
			ExecuteNextAppendedSubEffectInBattle(
				RootCont.PendingActiveSkillSnap, RootCont.PendingActiveSkillAppendedCursor,
				RootCont.PendingActiveSkillActor, RootCont.PendingActiveSkillTarget, CurrentRootEventId, bAppPushed, StopReason);
			if (Outcome == EHKBattleOutcome::Faulted)
			{
				return EHKStepOutcome::Faulted;
			}
			if (bAppPushed || RootCont.PendingActiveSkillAppendedCursor < RootCont.PendingActiveSkillSnap.OrderedAppendedEffectIds.Num())
			{
				continue;
			}
		}

		if (RootCont.PendingActiveSource != 0)
		{
			const uint64 Source = RootCont.PendingActiveSource;
			RootCont.PendingActiveSource = 0;
			FString Error;
			if (!PublishSkillMoment(EHKAtomicMoment::S08, RootCont.PendingActiveSkillActor, RootCont.PendingActiveSkillTarget,
				Source, RootCont.PendingActiveSkillId, CurrentRootEventId, IsSeatAlive(RootCont.PendingActiveSkillTarget), Error)) return EHKStepOutcome::Faulted;
			continue;
		}
		// 主动实体药同根续点：先等支付子树结清再回复体力，再等回复子树结清后统一回收底牌。
		if (RootCont.PeachResumeStep != EFlowPeachResumeStep::None)
		{
			if (RootCont.PeachResumeStep == EFlowPeachResumeStep::AfterPayment)
			{
				RootCont.PeachResumeStep = EFlowPeachResumeStep::AfterRecover;
				if (IsSeatAlive(RootCont.PendingPeachActorSeat) && Players[RootCont.PendingPeachActorSeat].CurrentHp < Players[RootCont.PendingPeachActorSeat].MaxHp)
				{
					int32 ActualRec = 0; FString RecErr;
					if (!ExecuteRecoverHpInCurrentRoot(RootCont.PendingPeachActorSeat, RootCont.PendingPeachHealAmount, RootCont.PendingPeachReasonTag, RootCont.PendingPeachUseEventId, ActualRec, RecErr))
					{
						if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("PeachRecoverResume"), RecErr);
						return EHKStepOutcome::Faulted;
					}
				}
				continue;
			}
			if (RootCont.PeachResumeStep == EFlowPeachResumeStep::AfterRecover)
			{
				RootCont.PeachResumeStep = EFlowPeachResumeStep::None;
				FString CleanErr;
				if (!RecycleSettlementCardsForEvent(RootCont.PendingPeachUseEventId, RootCont.PendingPeachActorSeat, CleanErr, true))
				{
					if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("PeachRecycleResume"), CleanErr);
					return EHKStepOutcome::Faulted;
				}
				continue;
			}
		}

		// 主动判定摸牌同根续点：先等支付子树结清再启动四步判定，判定与摸牌子树结清后统一回收底牌。
		if (RootCont.JudgmentDrawResumeStep != EFlowJudgmentDrawResumeStep::None)
		{
			if (RootCont.JudgmentDrawResumeStep == EFlowJudgmentDrawResumeStep::AfterPayment)
			{
				RootCont.JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::AfterJudgment;
				if (IsSeatAlive(RootCont.PendingJudgmentDrawActorSeat))
				{
					FHKJudgmentInput JIn;
					JIn.JudgeSeat = RootCont.PendingJudgmentDrawActorSeat;
					JIn.ReasonTag = RootCont.PendingJudgmentDrawReasonTag;
					JIn.RequiredColor = EHeroKillCardColor::Red;
					JIn.bAllowBeforeCancel = false;
					JIn.bAllowModify = true;
					JIn.bAllowTakeFinalCard = false;
					JIn.DrawOnMatchCount = RootCont.PendingJudgmentDrawCount;
					JIn.ParentEventId = RootCont.PendingJudgmentDrawUseEventId;
					uint64 JudgeEv = 0ULL; FString JErr;
					if (!BeginJudgmentInternal(JIn, true, JudgeEv, JErr))
					{
						if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("JudgmentDrawBeginResume"), JErr);
						return EHKStepOutcome::Faulted;
					}
				}
				continue;
			}
			if (RootCont.JudgmentDrawResumeStep == EFlowJudgmentDrawResumeStep::AfterJudgment)
			{
				RootCont.JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::None;
				FString CleanErr;
				if (!RecycleSettlementCardsForEvent(RootCont.PendingJudgmentDrawUseEventId, RootCont.PendingJudgmentDrawActorSeat, CleanErr, true))
				{
					if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("JudgmentDrawRecycleResume"), CleanErr);
					return EHKStepOutcome::Faulted;
				}
				continue;
			}
		}

		// 当帧栈为空但存在回合/阶段显式续点时，推进回合生命周期状态机。
		PumpTurnLifecycle();
		if (Outcome == EHKBattleOutcome::Faulted)
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome != EHKBattleOutcome::InProgress)
		{
			return EHKStepOutcome::Terminal;
		}
		if (RequestState.OpenRequest.bOpen)
		{
			return EHKStepOutcome::WaitingInput;
		}
	}

	if (Outcome == EHKBattleOutcome::Faulted)
	{
		return EHKStepOutcome::Faulted;
	}
	if (Outcome != EHKBattleOutcome::InProgress)
	{
		RootCont.bInTurnLifecycleRoot = false;
		return EHKStepOutcome::Terminal;
	}
	if (!RequestState.OpenRequest.bOpen && FrameStack.Num() == 0 && RootCont.TurnResumeStep == EFlowTurnResumeStep::None && !HasPendingRootContinuation())
	{
		RootCont.bInTurnLifecycleRoot = false;
		RecordControlMoment(EHKAtomicMoment::Q04, CurrentRootEventId, 0ULL, 0, static_cast<uint64>(Budget.UsedCount), TEXT("RootCompleted"));
	}
	FinishInterruptedTurnIfIdle();
	return RequestState.OpenRequest.bOpen ? EHKStepOutcome::WaitingInput : EHKStepOutcome::Completed;
}
