// 版权与工程归属：HeroKill
// 职责：集中承载 FHKBattleFlowKernel 仅自动化测试可见的状态布场、授权注册与探针辅助入口。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：全部实现严格隔离于 #if WITH_DEV_AUTOMATION_TESTS，发布包零编译进入。

#include "Kernel/HKBattleFlowKernel.h"

#if WITH_DEV_AUTOMATION_TESTS
TArray<uint64> FHKBattleFlowKernel::TestOnly_GetNextIds() const
{
	return {NextEventId, NextFactId, NextBatchId, NextCommitSeq, RequestState.NextRequestSeq, NextDamageId, NextTargetItemId, RequestState.NextOpaqueToken};
}

TArray<EHKFlowFrameKind> FHKBattleFlowKernel::TestOnly_GetFrameStackKinds() const
{
	TArray<EHKFlowFrameKind> Kinds;
	for (const FFlowFrame& F : FrameStack) { Kinds.Add(F.Kind); }
	return Kinds;
}

bool FHKBattleFlowKernel::TestOnly_HasPendingChildResult() const
{
	for (const FFlowFrame& F : FrameStack) { if (F.bHasChildResult) return true; }
	return false;
}

bool FHKBattleFlowKernel::TestOnly_HasPendingContinuations() const
{
	return HasPendingRootContinuation() || RootCont.TurnResumeStep != EFlowTurnResumeStep::None;
}

void FHKBattleFlowKernel::TestOnly_SetFailAfterDecisionCommit(bool bEnable)
{
	bTestFailAfterDecisionCommit = bEnable;
}

void FHKBattleFlowKernel::TestOnly_SetFailAfterRecycle(bool bEnable)
{
	Zones.TestOnly_SetFailAfterRecycle(bEnable);
}

bool FHKBattleFlowKernel::TestOnly_AddTempStatusContributor(
	int32 Seat,
	const FString& SkillId,
	const FString& StatusId,
	EHeroKillSameNameConflictPolicy Policy,
	int32 BonusBp,
	uint64& OutSourceId,
	FString& OutError)
{
	OutSourceId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未运行，无法挂载临时状态贡献");
		return false;
	}
	FHKLoadoutRuntime ShadowLoadout = LoadoutRuntime;
	FHKSourceRegistry ShadowRegistry = Registry;
	TMap<uint64, FHKFlowListenerSpec> ShadowListeners = ListenersBySourceId;
	uint64 ShadowCommitSeq = NextCommitSeq;
	if (!ShadowLoadout.TestOnly_AddTempStatusContributor(Seat, SkillId, StatusId, Policy, BonusBp, ShadowRegistry, ShadowCommitSeq, OutSourceId, OutError)
		|| !SyncLoadoutListeners(ShadowLoadout, ShadowRegistry, ShadowListeners, OutError))
	{
		OutSourceId = 0ULL;
		return false;
	}
	LoadoutRuntime = MoveTemp(ShadowLoadout);
	Registry = MoveTemp(ShadowRegistry);
	ListenersBySourceId = MoveTemp(ShadowListeners);
	NextCommitSeq = ShadowCommitSeq;
	return true;
}

bool FHKBattleFlowKernel::TestOnly_RemoveTempStatusContributor(
	int32 Seat,
	const FString& SkillId,
	const FString& StatusId,
	FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未运行，无法撤销临时状态贡献");
		return false;
	}
	FHKLoadoutRuntime ShadowLoadout = LoadoutRuntime;
	FHKSourceRegistry ShadowRegistry = Registry;
	TMap<uint64, FHKFlowListenerSpec> ShadowListeners = ListenersBySourceId;
	uint64 ShadowCommitSeq = NextCommitSeq;
	if (!ShadowLoadout.TestOnly_RemoveTempStatusContributor(Seat, SkillId, StatusId, ShadowRegistry, ShadowCommitSeq, OutError)
		|| !SyncLoadoutListeners(ShadowLoadout, ShadowRegistry, ShadowListeners, OutError))
	{
		return false;
	}
	LoadoutRuntime = MoveTemp(ShadowLoadout);
	Registry = MoveTemp(ShadowRegistry);
	ListenersBySourceId = MoveTemp(ShadowListeners);
	NextCommitSeq = ShadowCommitSeq;
	return true;
}

bool FHKBattleFlowKernel::TestOnly_GetDiscardProgress(uint64& OutTargetItemId, int32& OutTargetIndex, int32& OutCompleted) const
{
	const FStrikeContext* Attack = nullptr;
	const FSeqDiscardContext* Discard = nullptr;
	for (const FHKFlowFrame& Frame : FrameStack)
	{
		if (Frame.Kind == EHKFlowFrameKind::StrikeAttack)
		{
			Attack = Pools.Strike.Find(Frame.PoolIndex, Frame.PoolGeneration);
			Discard = nullptr;
		}
		else if (Frame.Kind == EHKFlowFrameKind::SequentialDiscard)
		{
			Discard = Pools.SeqDiscard.Find(Frame.PoolIndex, Frame.PoolGeneration);
		}
	}
	if (!Attack || !Discard || !Attack->Targets.IsValidIndex(Attack->CurrentTargetIdx)) return false;
	OutTargetIndex = Attack->CurrentTargetIdx;
	OutTargetItemId = Attack->Targets[OutTargetIndex].TargetItemId;
	OutCompleted = Discard->CompletedCount;
	return true;
}

bool FHKBattleFlowKernel::TestOnly_CommitMoveBatch(FHKCardMoveWriteInput Move, FHKCardMoveWriteResult& Result, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || IsExternalMutationBlocked(OutError)) return false;
	if (!BeginFreshRootScope(TEXT("MoveBatch"), {}, true, OutError, false)) return false;
	Move.BattleId = BattleId;
	Move.TurnOwnerSeat = TurnOwnerSeat;
	Move.RootEventId = Move.ParentEventId = CurrentRootEventId;
	Move.EventId = NextEventId++;
	Move.BusinessBatchId = NextBatchId++;
	Move.CommitSeq = NextCommitSeq++;
	if (!CommitCardMove(MoveTemp(Move), true, Result, OutError)) return false;
	if (Advance() != EHKStepOutcome::Faulted) return true;
	OutError = Diagnostic.Reason;
	return false;
}

bool FHKBattleFlowKernel::TestOnly_ReplayFact(const FHKAtomicFactRecord& Fact, FString& OutError)
{
	if (Fact.RootEventId != CurrentRootEventId || !DispatchedFactIndices.Contains(Fact.FactId))
	{
		OutError = TEXT("仅允许重投本根已派发事实");
		return false;
	}
	return PublishAndPushWindow({Fact}, Fact.EventId, true, OutError);
}

bool FHKBattleFlowKernel::TestOnly_ChangeMaxHp(int32 Seat, int32 NewMax, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(Seat) || NewMax <= 0 || IsExternalMutationBlocked(OutError))
	{
		OutError = TEXT("上限调整要求空闲对局、存活席和正上限");
		return false;
	}
	auto& Player = Players[Seat];
	if (Player.MaxHp == NewMax) return true;
	if (!BeginFreshRootScope(TEXT("ChangeMaxHp"), {}, true, OutError, false)) return false;
	const int32 Old = Player.MaxHp;
	Player.MaxHp = NewMax;
	Player.CurrentHp = FMath::Min(Player.CurrentHp, NewMax);
	FHKFactParticipants P;
	P.ActorSeat = P.AffectedSeat = Seat;
	if (!PublishSingleFact(EHKAtomicMoment::H16, EHKUnitKind::PerOpportunity, CurrentRootEventId, P,
		NewMax - Old, TEXT("ChangeMaxHp"), CurrentRootEventId, 0, 0, true, true, OutError)) return false;
	return Advance() != EHKStepOutcome::Faulted;
}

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
	if (!ValidateListenerSpec(Spec, true, OutError))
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
	if (!SyncEquipmentListenersForCardMove(SyncIn, Registry, EquipBoundSourceIdsByEntityId, ListenersBySourceId, NextCommitSeq, OutError))
	{
		SealFault(EHKFaultCode::InternalWriteFailure, TEXT("Equipment"), OutError);
		return false;
	}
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
	Pools.Window.Acquire(PoolIdx, PoolGen);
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
	case EHKFlowFrameKind::StrikeAttack: return Pools.Strike.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::DamageApply:
	case EHKFlowFrameKind::VitalityLoseHp: return Pools.Damage.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::DyingRescue: return Pools.Dying.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::DeathFinalize: return Pools.Death.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::JudgmentFourStep: return Pools.Judgment.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::DelayedSettle: return Pools.Delayed.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::TrickResolve: return Pools.Trick.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::NullifyChain: return Pools.Nullify.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::SequentialDiscard: return Pools.SeqDiscard.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::PostEventWindow: return Pools.Window.Find(PoolIdx, Generation) != nullptr;
	case EHKFlowFrameKind::SpecialInteraction: return Pools.SpecialInter.Find(PoolIdx, Generation) != nullptr;
	default: return false;
	}
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TestOnly_RegisterAuthSource(const FHKSourceRegistrationSpec& Spec, uint64& OutSourceId, uint32& OutGeneration, FString& OutError)
{
	if (!bStarted)
	{
		OutError = TEXT("对局未开始，无法注册测试授权来源");
		return false;
	}
	FHKSourceRegistrationSpec LocalSpec = Spec;
	const bool bIsSpecialOpp = LocalSpec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialPindian)
		|| LocalSpec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialGongxin)
		|| LocalSpec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialDirectAssign);
	if (LocalSpec.bSingleUseOpportunity && bIsSpecialOpp && LocalSpec.BoundTurnNumber == 0)
	{
		LocalSpec.BoundTurnNumber = TurnNumber;
	}
	return Registry.TryRegisterSource(LocalSpec, NextCommitSeq++, OutSourceId, OutGeneration, OutError);
}

bool FHKBattleFlowKernel::TestOnly_DeactivateSource(uint64 SourceInstanceId, uint32 ExpectedGeneration, FString& OutError)
{
	if (!bStarted)
	{
		OutError = TEXT("对局未开始，无法注销来源");
		return false;
	}
	return Registry.TryDeactivateSource(SourceInstanceId, ExpectedGeneration, NextCommitSeq++, OutError);
}

bool FHKBattleFlowKernel::TestOnly_TriggerCounterStrikeOpportunity(
	int32 AttackerSeat,
	int32 TargetSeat,
	const FString& SourceKey,
	uint64 SourceInstanceId,
	uint32 SourceGeneration,
	uint64& OutRootEventId,
	FString& OutError)
{
	FHKStrikeActionInput CounterIn;
	CounterIn.AttackerSeat = AttackerSeat;
	CounterIn.UsageKind = EHKStrikeUsageKind::CounterStrike;
	CounterIn.TargetSeats = { TargetSeat };
	CounterIn.SourceKey = SourceKey;
	CounterIn.SourceInstanceId = SourceInstanceId;
	CounterIn.SourceGeneration = SourceGeneration;
	CounterIn.bIgnoreDistance = true;
	if (!BeginStrikeInternal(CounterIn, true, OutRootEventId, OutError))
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

void FHKBattleFlowKernel::TestOnly_SetNextPrivateRequestSeq(uint64 NewSeq)
{
	RequestState.NextPrivateRequestSeq = NewSeq;
}

void FHKBattleFlowKernel::TestOnly_ProbeOpenFlowRequest(EHKFlowRequestKind FlowKind, int32 OptionCount)
{
	TArray<FHKRequestOption> Opts;
	Opts.SetNum(FMath::Max(0, OptionCount));
	for (FHKRequestOption& Opt : Opts)
	{
		Opt.bPublicCard = false;
	}
	OpenFlowRequest(CurrentRootEventId, 0, FlowKind, true, TEXT("ProbeOpenFlowRequest"), MoveTemp(Opts));
}
#endif
