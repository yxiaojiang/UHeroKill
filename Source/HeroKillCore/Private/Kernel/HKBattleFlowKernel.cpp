// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的核心生命周期、唯一推进循环 Advance()、M2-D02 安全白名单诊断编码器、预算预留、统一请求校验、三分离监听窗与顺次多弃。
// 依赖：HKBattleFlowKernel.h、HKAtomicCatalog.h。
// 生命周期边界：纯 C++ 隔离战斗内核，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"
#include "HKFrameAdvance.h"

namespace HKBattleFlowInternal
{
	static EHKRequestKind MapToBaseRequestKind(EHKFlowRequestKind FlowKind)
	{
		switch (FlowKind)
		{
		case EHKFlowRequestKind::DamagePreventConfirm:
			return EHKRequestKind::BeforeReplaceConfirm;
		case EHKFlowRequestKind::SequentialDiscardSelect:
		case EHKFlowRequestKind::HarvestPickCard:
		case EHKFlowRequestKind::PindianSubmitCard:
		case EHKFlowRequestKind::DirectAssignSelect:
		case EHKFlowRequestKind::LoadoutEffectTargetSelect:
			return EHKRequestKind::SelectTargetCard;
		case EHKFlowRequestKind::DyingRescue:
		case EHKFlowRequestKind::DyingFarewell:
			return EHKRequestKind::DyingRescue;
		case EHKFlowRequestKind::WindowSkillOrder:
			return EHKRequestKind::SkillOrderChoice;
		case EHKFlowRequestKind::None:
			return EHKRequestKind::None;
		default:
			return EHKRequestKind::SkillConfirm;
		}
	}
}

bool FHKBattleFlowKernel::IsExternalMutationBlocked(FString& OutError) const
{
	if (OpenRequest.bOpen || FrameStack.Num() > 0 || TurnResumeStep != EFlowTurnResumeStep::None || HasPendingRootContinuation())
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
	TurnResumeStep = EFlowTurnResumeStep::None;
	bInTurnLifecycleRoot = false;
	bCurrentTurnInterruptedByDeath = false;
	bPendingDrawReplaced = false;
	PendingDrawModifierDelta = 0;
	PendingPhaseTarget = EHeroKillTurnPhase::Start;
	PendingRoundStartSeat = INDEX_NONE;
	bPendingActiveSkillStart = false;
	PendingActiveSource = 0;
	bPendingActiveSkillDraw = false;
	PendingActiveSkillActor = INDEX_NONE;
	PendingActiveSkillTarget = INDEX_NONE;
	PendingActiveSkillDrawCount = 0;
	PendingActiveSkillId.Reset();
	PendingActiveSkillAppendedCursor = PendingActiveSkillSnap.OrderedAppendedEffectIds.Num();
	PeachResumeStep = EFlowPeachResumeStep::None;
	PendingPeachActorSeat = INDEX_NONE;
	PendingPeachHealAmount = 0;
	PendingPeachUseEventId = 0ULL;
	PendingPeachReasonTag.Reset();
	JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::None;
	PendingJudgmentDrawActorSeat = INDEX_NONE;
	PendingJudgmentDrawCount = 0;
	PendingJudgmentDrawUseEventId = 0ULL;
	PendingJudgmentDrawReasonTag.Reset();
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
	if (OpenRequest.bOpen) RecordRequestMoment(EHKAtomicMoment::S11, OpenRequest.SourceEventId, OpenRequest.RequestSeq, OpenRequest.ResponderSeat, OpenFlowRequestKind, TEXT("AbortedFault"));
	RecordControlMoment(EHKAtomicMoment::Q05, CurrentRootEventId, Diagnostic.ParentEventId, static_cast<int32>(Diagnostic.FrameKind), static_cast<uint64>(Budget.UsedCount), FString::Printf(TEXT("Fault=%d:%s"), static_cast<int32>(Code), *LastSource));
	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	ClearAllPendingContinuations();
	for (int32 i = FrameStack.Num() - 1; i >= 0; --i)
	{
		ReleasePoolSlot(FrameStack[i].Kind, FrameStack[i].PoolIndex, FrameStack[i].PoolGeneration);
	}
	FrameStack.Reset();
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
	case EHKFlowFrameKind::StrikeAttack: StrikePool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DamageApply:
	case EHKFlowFrameKind::VitalityLoseHp: DamagePool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DyingRescue: DyingPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DeathFinalize: DeathPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::JudgmentFourStep: JudgmentPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DelayedSettle: DelayedPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::TrickResolve: TrickPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::NullifyChain: NullifyPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::SequentialDiscard: SeqDiscardPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::PostEventWindow:
		if (FWindowContext* Window = WindowPool.Find(PoolIdx, PoolGen))
		{
			FinishLoadoutEffects(*Window);
		}
		WindowPool.Release(PoolIdx, PoolGen);
		break;
	case EHKFlowFrameKind::SpecialInteraction: SpecialInterPool.Release(PoolIdx, PoolGen); break;
	default: break;
	}
}

void FHKBattleFlowKernel::AbortAllFramesForTerminal(EHKBattleOutcome NewOutcome)
{
	Outcome = NewOutcome;
	if (OpenRequest.bOpen) RecordRequestMoment(EHKAtomicMoment::S11, OpenRequest.SourceEventId, OpenRequest.RequestSeq, OpenRequest.ResponderSeat, OpenFlowRequestKind, TEXT("AbortedTerminal"));
	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	ClearAllPendingContinuations();
	// 终局 AbortClean 严禁派生任何新玩法事件或移牌，仅逆序释放内部池槽与栈帧。
	for (int32 i = FrameStack.Num() - 1; i >= 0; --i)
	{
		FrameStack[i].bAbortCleaned = true;
		ReleasePoolSlot(FrameStack[i].Kind, FrameStack[i].PoolIndex, FrameStack[i].PoolGeneration);
	}
	FrameStack.Reset();
	ActiveHarvestPool.Reset();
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

void FHKBattleFlowKernel::OpenFlowRequest(
	uint64 SourceEventId,
	int32 ResponderSeat,
	EHKFlowRequestKind FlowKind,
	bool bCanDecline,
	const FString& PromptKey,
	TArray<FHKRequestOption> Options)
{
	OpenRequest.Reset();
	OpenRequest.bOpen = true;
	OpenRequest.BattleId = BattleId;
	// 涉暗手牌窗口使用独立私密序号流，防止后续公开请求序号暴露此前私密询问次数（B4 零泄密）。
	OpenRequest.RequestSeq = IsSecretHandRequestKind(FlowKind) ? NextPrivateRequestSeq++ : NextRequestSeq++;
	OpenRequest.ResponderSeat = ResponderSeat;
	OpenRequest.SourceEventId = SourceEventId;
	OpenRequest.Kind = HKBattleFlowInternal::MapToBaseRequestKind(FlowKind);
	OpenRequest.bCanDecline = bCanDecline;
	OpenRequest.PromptKey = PromptKey;
	OpenRequest.Options = MoveTemp(Options);
	OpenFlowRequestKind = FlowKind;
	RecordRequestMoment(EHKAtomicMoment::S10, SourceEventId, OpenRequest.RequestSeq, ResponderSeat, FlowKind, PromptKey);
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
	if (OpenRequest.bOpen)
	{
		return EHKStepOutcome::WaitingInput;
	}

	int32 OuterGuard = 0;
	while (Outcome == EHKBattleOutcome::InProgress && !OpenRequest.bOpen
		&& (FrameStack.Num() > 0 || TurnResumeStep != EFlowTurnResumeStep::None || HasPendingRootContinuation()))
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
				OpenRequest,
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
						const auto* Interaction = SpecialInterPool.Find(Finished.PoolIndex, Finished.PoolGeneration);
						if (Interaction) Special = Interaction->Input;
					}
					TFunction<bool(FHKBattleFlowKernel&, FString&)> Resume;
					if (Finished.Kind == EHKFlowFrameKind::PostEventWindow)
					{
						auto* Window = WindowPool.Find(Finished.PoolIndex, Finished.PoolGeneration);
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
			if (StackOut == EHKStepOutcome::WaitingInput || OpenRequest.bOpen)
			{
				return EHKStepOutcome::WaitingInput;
			}
			continue;
		}

		// 主动技能费用移牌子树结清后，再执行主动技能本体摸牌（严格遵守 B74 先子树后本体）。
		if (bPendingActiveSkillStart)
		{
			bPendingActiveSkillStart = false;
			FString Error;
			if (!PublishSkillMoment(EHKAtomicMoment::S07, PendingActiveSkillActor, PendingActiveSkillTarget,
				PendingActiveSource, PendingActiveSkillId, CurrentRootEventId, 1, Error)) return EHKStepOutcome::Faulted;
			continue;
		}
		if (bPendingActiveSkillDraw)
		{
			bPendingActiveSkillDraw = false;
			const int32 ActSeat = PendingActiveSkillActor;
			const int32 TgtSeat = PendingActiveSkillTarget;
			const int32 DrawCnt = PendingActiveSkillDrawCount;
			const FString SkId = PendingActiveSkillId;
			if (IsSeatAlive(ActSeat) && IsSeatAlive(TgtSeat) && DrawCnt > 0)
			{
				FHKDrawWriteInput DIn;
				DIn.BattleId = BattleId; DIn.RootEventId = CurrentRootEventId; DIn.ParentEventId = CurrentRootEventId; DIn.EventId = NextEventId++;
				DIn.BusinessBatchId = NextBatchId++; DIn.CommitSeq = NextCommitSeq++;
				DIn.ActorSeat = ActSeat; DIn.BeneficiarySeat = TgtSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
				DIn.RequestedCount = DrawCnt; DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = SkId;
				FHKCardMoveWriteResult Res; FString Err;
				if (!CommitDrawCards(MoveTemp(DIn), true, Res, Err))
				{
					return EHKStepOutcome::Faulted;
				}
			}
			continue;
		}
		if (PendingActiveSkillAppendedCursor < PendingActiveSkillSnap.OrderedAppendedEffectIds.Num())
		{
			bool bAppPushed = false;
			FString StopReason;
			ExecuteNextAppendedSubEffectInBattle(
				PendingActiveSkillSnap, PendingActiveSkillAppendedCursor,
				PendingActiveSkillActor, PendingActiveSkillTarget, CurrentRootEventId, bAppPushed, StopReason);
			if (Outcome == EHKBattleOutcome::Faulted)
			{
				return EHKStepOutcome::Faulted;
			}
			if (bAppPushed || PendingActiveSkillAppendedCursor < PendingActiveSkillSnap.OrderedAppendedEffectIds.Num())
			{
				continue;
			}
		}

		if (PendingActiveSource != 0)
		{
			const uint64 Source = PendingActiveSource;
			PendingActiveSource = 0;
			FString Error;
			if (!PublishSkillMoment(EHKAtomicMoment::S08, PendingActiveSkillActor, PendingActiveSkillTarget,
				Source, PendingActiveSkillId, CurrentRootEventId, IsSeatAlive(PendingActiveSkillTarget), Error)) return EHKStepOutcome::Faulted;
			continue;
		}
		// 主动实体药同根续点：先等支付子树结清再回复体力，再等回复子树结清后统一回收底牌。
		if (PeachResumeStep != EFlowPeachResumeStep::None)
		{
			if (PeachResumeStep == EFlowPeachResumeStep::AfterPayment)
			{
				PeachResumeStep = EFlowPeachResumeStep::AfterRecover;
				if (IsSeatAlive(PendingPeachActorSeat) && Players[PendingPeachActorSeat].CurrentHp < Players[PendingPeachActorSeat].MaxHp)
				{
					int32 ActualRec = 0; FString RecErr;
					if (!ExecuteRecoverHpInCurrentRoot(PendingPeachActorSeat, PendingPeachHealAmount, PendingPeachReasonTag, PendingPeachUseEventId, ActualRec, RecErr))
					{
						if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("PeachRecoverResume"), RecErr);
						return EHKStepOutcome::Faulted;
					}
				}
				continue;
			}
			if (PeachResumeStep == EFlowPeachResumeStep::AfterRecover)
			{
				PeachResumeStep = EFlowPeachResumeStep::None;
				FString CleanErr;
				if (!RecycleSettlementCardsForEvent(PendingPeachUseEventId, PendingPeachActorSeat, CleanErr, true))
				{
					if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("PeachRecycleResume"), CleanErr);
					return EHKStepOutcome::Faulted;
				}
				continue;
			}
		}

		// 主动判定摸牌同根续点：先等支付子树结清再启动四步判定，判定与摸牌子树结清后统一回收底牌。
		if (JudgmentDrawResumeStep != EFlowJudgmentDrawResumeStep::None)
		{
			if (JudgmentDrawResumeStep == EFlowJudgmentDrawResumeStep::AfterPayment)
			{
				JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::AfterJudgment;
				if (IsSeatAlive(PendingJudgmentDrawActorSeat))
				{
					FHKJudgmentInput JIn;
					JIn.JudgeSeat = PendingJudgmentDrawActorSeat;
					JIn.ReasonTag = PendingJudgmentDrawReasonTag;
					JIn.RequiredColor = EHeroKillCardColor::Red;
					JIn.bAllowBeforeCancel = false;
					JIn.bAllowModify = true;
					JIn.bAllowTakeFinalCard = false;
					JIn.DrawOnMatchCount = PendingJudgmentDrawCount;
					JIn.ParentEventId = PendingJudgmentDrawUseEventId;
					uint64 JudgeEv = 0ULL; FString JErr;
					if (!BeginJudgmentInternal(JIn, true, JudgeEv, JErr))
					{
						if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("JudgmentDrawBeginResume"), JErr);
						return EHKStepOutcome::Faulted;
					}
				}
				continue;
			}
			if (JudgmentDrawResumeStep == EFlowJudgmentDrawResumeStep::AfterJudgment)
			{
				JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::None;
				FString CleanErr;
				if (!RecycleSettlementCardsForEvent(PendingJudgmentDrawUseEventId, PendingJudgmentDrawActorSeat, CleanErr, true))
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
		if (OpenRequest.bOpen)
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
		bInTurnLifecycleRoot = false;
		return EHKStepOutcome::Terminal;
	}
	if (!OpenRequest.bOpen && FrameStack.Num() == 0 && TurnResumeStep == EFlowTurnResumeStep::None && !HasPendingRootContinuation())
	{
		bInTurnLifecycleRoot = false;
		RecordControlMoment(EHKAtomicMoment::Q04, CurrentRootEventId, 0ULL, 0, static_cast<uint64>(Budget.UsedCount), TEXT("RootCompleted"));
	}
	FinishInterruptedTurnIfIdle();
	return OpenRequest.bOpen ? EHKStepOutcome::WaitingInput : EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::SubmitDecision(const FHKFlowDecisionSubmission& Submission, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !OpenRequest.bOpen)
	{
		OutError = TEXT("当前不存在可应答的开放请求");
		return false;
	}
	if (Submission.BattleId != BattleId
		|| Submission.RequestSeq != OpenRequest.RequestSeq
		|| Submission.ResponderSeat != OpenRequest.ResponderSeat
		|| Submission.Kind != OpenFlowRequestKind)
	{
		OutError = TEXT("请求身份五元组或种类不匹配，零副作用拒绝并保留原请求");
		return false;
	}
	if (!Submission.bAccept && !OpenRequest.bCanDecline)
	{
		OutError = TEXT("当前请求不允许放弃或取消");
		return false;
	}
	if (FrameStack.Num() == 0 || FrameStack.Last().EventId != OpenRequest.SourceEventId)
	{
		OutError = TEXT("请求所属帧不在栈顶，禁止跨帧越级提交");
		return false;
	}
	const int32 TopIdx = FrameStack.Num() - 1;
	const EHKFlowFrameKind TopKind = FrameStack[TopIdx].Kind;
	bool bAllowExplicitJudgeSource = false;
	if (Submission.Kind == EHKFlowRequestKind::JudgeModifyCard && TopKind == EHKFlowFrameKind::JudgmentFourStep)
	{
		const FJudgmentContext* JCtx = JudgmentPool.Find(FrameStack[TopIdx].PoolIndex, FrameStack[TopIdx].PoolGeneration);
		bAllowExplicitJudgeSource = JCtx != nullptr && JCtx->WaitingModifyCandidate.SourceInstanceId != 0ULL;
	}
	// 统一决策提交策略门禁：按请求种类集中拦截矛盾标志、跨请求特化声明与多余来源字段。
	if (!ValidateDecisionSubmissionPolicy(Submission, OutError, bAllowExplicitJudgeSource))
	{
		return false;
	}
	const uint64 PreSeq = OpenRequest.RequestSeq, PreEv = OpenRequest.SourceEventId;
	const int32 PreSeat = OpenRequest.ResponderSeat;
	const EHKFlowRequestKind PreKind = OpenFlowRequestKind;
	bool bHandled = false;
	switch (TopKind)
	{
	case EHKFlowFrameKind::StrikeAttack:       bHandled = HandleStrikeDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::DamageApply:        bHandled = HandleDamageDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::DyingRescue:        bHandled = HandleDyingDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::JudgmentFourStep:   bHandled = HandleJudgmentDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::TrickResolve:       bHandled = HandleTrickDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::NullifyChain:       bHandled = HandleNullifyDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::SequentialDiscard:  bHandled = HandleSeqDiscardDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::PostEventWindow:    bHandled = HandleWindowDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::SpecialInteraction: bHandled = HandleSpecialInterDecision(TopIdx, Submission, OutError); break;
	default:
		OutError = TEXT("当前栈顶帧不支持决策提交");
		return false;
	}
	if (!bHandled)
	{
		// 若合法载荷在提交期内因预算超限导致故障封口，仍须记录该触发操作以保证诊断输入序列完整。
		if (Outcome == EHKBattleOutcome::Faulted)
		{
			AppendDiagnosticInput(FString::Printf(TEXT("Decision(Seq=%llu,Seat=%d,Kind=%d,Accept=%d,Card=%d)"),
				Submission.RequestSeq, Submission.ResponderSeat, static_cast<int32>(Submission.Kind),
				Submission.bAccept ? 1 : 0, Submission.ChosenEntityCardId));
		}
		return false;
	}
	// 仅在载荷校验通过并成功受理后追加诊断输入，杜绝非法提交污染诊断序列。
	if (!OpenRequest.bOpen || OpenRequest.RequestSeq != PreSeq) RecordRequestMoment(EHKAtomicMoment::S11, PreEv, PreSeq, PreSeat, PreKind, Submission.bAccept ? TEXT("Accept") : (Submission.bCancelPayment ? TEXT("Cancel") : TEXT("Decline")));
	AppendDiagnosticInput(FString::Printf(TEXT("Decision(Seq=%llu,Seat=%d,Kind=%d,Accept=%d,Card=%d)"),
		Submission.RequestSeq, Submission.ResponderSeat, static_cast<int32>(Submission.Kind),
		Submission.bAccept ? 1 : 0, Submission.ChosenEntityCardId));
	if (!Submission.bAccept && (Submission.Kind == EHKFlowRequestKind::StrikeDodge
		|| Submission.Kind == EHKFlowRequestKind::NullifyRespond || Submission.Kind == EHKFlowRequestKind::DuelResponseSlash
		|| Submission.Kind == EHKFlowRequestKind::GroupTrickRespond))
	{
		FHKFactParticipants P;
		P.ResponderSeat = P.ActorSeat = P.AffectedSeat = Submission.ResponderSeat;
		const auto& Frame = FrameStack[TopIdx];
		if (!PublishSingleFact(EHKAtomicMoment::C14, EHKUnitKind::PerOpportunity, Submission.RequestSeq, P, 0,
			TEXT("ResponseDeclined"), Frame.ParentEventId, Frame.EventId, 0, true, true, OutError)) return false;
	}
#if WITH_DEV_AUTOMATION_TESTS
	if (bTestFailAfterDecisionCommit)
	{
		bTestFailAfterDecisionCommit = false;
		OutError = TEXT("测试注入：决策应答已提交但后续续体推进失败");
		SealFault(EHKFaultCode::InternalWriteFailure, TEXT("SubmitDecisionContinuation"), OutError);
		return false;
	}
#endif
	const EHKStepOutcome AdvOut = Advance();
	if (AdvOut == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}
