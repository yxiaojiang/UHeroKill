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

bool FHKBattleFlowKernel::TryStart(const FHKBattleFlowStartConfig& Config, FString& OutError)
{
	if (Config.Seats.Num() < 2 || Config.Seats.Num() > 7)
	{
		OutError = TEXT("M4 开局失败：座位数必须在 2..7 范围内");
		return false;
	}
	if (!Config.Seats.IsValidIndex(Config.FirstActiveSeat))
	{
		OutError = TEXT("M4 开局失败：先手座位越界");
		return false;
	}

	bool bHasAlly = false;
	bool bHasEnemy = false;
	for (int32 i = 0; i < Config.Seats.Num(); ++i)
	{
		if (Config.Seats[i].Seat != i || Config.Seats[i].MaxHp <= 0 || Config.Seats[i].InitialHp <= 0 || Config.Seats[i].InitialHp > Config.Seats[i].MaxHp)
		{
			OutError = TEXT("M4 开局失败：座位号连续性或体力配置非法");
			return false;
		}
		bHasAlly |= (Config.Seats[i].Faction == EHeroKillBattleFaction::Ally);
		bHasEnemy |= (Config.Seats[i].Faction == EHeroKillBattleFaction::Enemy);
	}
	if (!bHasAlly || !bHasEnemy)
	{
		OutError = TEXT("M4 开局失败：我方与敌方双阵营必须均至少有 1 席");
		return false;
	}

	FHeroKillCardZoneManager LocalZones;
	if (!LocalZones.InitializeFromDeck(Config.Deck, Config.Seats.Num(), OutError))
	{
		return false;
	}
	FHeroKillBattleRng LocalRng(Config.BattleSeed);
	if (Config.Deck.bShuffle)
	{
		if (!LocalZones.ShuffleDrawPile(LocalRng, OutError))
		{
			return false;
		}
	}

	TArray<FHeroKillPlayerState> LocalPlayers;
	LocalPlayers.SetNum(Config.Seats.Num());
	for (int32 i = 0; i < Config.Seats.Num(); ++i)
	{
		LocalPlayers[i].Seat = i;
		LocalPlayers[i].Faction = Config.Seats[i].Faction;
		LocalPlayers[i].bIsHuman = Config.Seats[i].bIsHuman;
		LocalPlayers[i].Hero.MaxHp = Config.Seats[i].MaxHp;
		LocalPlayers[i].Hero.InitialHp = Config.Seats[i].InitialHp;
		LocalPlayers[i].MaxHp = Config.Seats[i].MaxHp;
		LocalPlayers[i].CurrentHp = Config.Seats[i].InitialHp;
		LocalPlayers[i].bAlive = true;
	}

	TMap<FString, int32> LocalDepOrders;
	if (!FHKWindowScheduler::ComputeSpecialDependencyOrders(Config.SpecialDependencies, LocalDepOrders, OutError))
	{
		return false;
	}

	FHKSourceRegistry LocalRegistry;
	TMap<uint64, FHKFlowListenerSpec> LocalListeners;
	const bool bAllowTestConfirmOnly =
#if WITH_DEV_AUTOMATION_TESTS
		true;
#else
		false;
#endif
	for (const FHKFlowListenerSpec& ConfigSpec : Config.Listeners)
	{
		if (!IsSupportedListenerAction(ConfigSpec.Action, bAllowTestConfirmOnly, OutError))
		{
			return false;
		}
		FHKFlowListenerSpec Spec = ConfigSpec;
		if (const int32* Order = LocalDepOrders.Find(Spec.Registration.SkillId))
		{
			Spec.Registration.SpecialDepOrder = *Order;
		}
		if (Spec.Action == EHKFlowListenerAction::CounterStrikeBack && Spec.Registration.AllowedAuthPurposes.IsEmpty())
		{
			Spec.Registration.bAllowZeroBacking = true;
			Spec.Registration.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::StrikeCounter);
			Spec.Registration.AllowedAuthRoles.Add(EHKCardRole::Strike);
		}
		else if (Spec.Action == EHKFlowListenerAction::FollowupBonusSlash && Spec.Registration.AllowedAuthPurposes.IsEmpty())
		{
			Spec.Registration.bAllowZeroBacking = true;
			Spec.Registration.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::StrikeFollowup);
			Spec.Registration.AllowedAuthRoles.Add(EHKCardRole::Strike);
		}
		uint64 SourceId = 0ULL;
		uint32 SourceGen = 0U;
		if (!LocalRegistry.TryRegisterSource(Spec.Registration, 1ULL, SourceId, SourceGen, OutError))
		{
			return false;
		}
		LocalListeners.Add(SourceId, MoveTemp(Spec));
	}
	for (const FHKSourceRegistrationSpec& AuthSpec : Config.AuthSources)
	{
		uint64 SourceId = 0ULL;
		uint32 SourceGen = 0U;
		if (!LocalRegistry.TryRegisterSource(AuthSpec, 1ULL, SourceId, SourceGen, OutError))
		{
			return false;
		}
	}
	for (const TPair<int32, FHKSeatCombatProfile>& Pair : Config.SeatProfiles)
	{
		for (const TPair<FString, TArray<EHKCardRole>>& RolePair : Pair.Value.AuthorizedConvertRolesBySource)
		{
			if (RolePair.Key.IsEmpty() || RolePair.Value.IsEmpty()) continue;
			FHKSourceRegistrationSpec ConvSpec;
			ConvSpec.OwnerSeat = Pair.Key;
			ConvSpec.SkillId = RolePair.Key;
			ConvSpec.HandlerId = TEXT("AUTH_CONVERT_ROLE");
			ConvSpec.Category = EHKSourceCategory::Innate;
			ConvSpec.Channel = EHKSourceChannel::Active;
			ConvSpec.SameNamePolicy = EHKSourceMergePolicy::Independent;
			ConvSpec.bAllowVirtualConvert = true;
			ConvSpec.AllowedAuthRoles = RolePair.Value;
			for (EHKCardRole R : RolePair.Value)
			{
				if (R == EHKCardRole::Strike)
				{
					ConvSpec.AllowedAuthPurposes.AddUnique(EHKSourceAuthPurpose::StrikeActive);
					ConvSpec.AllowedAuthPurposes.AddUnique(EHKSourceAuthPurpose::StrikeCollateral);
					ConvSpec.AllowedAuthPurposes.AddUnique(EHKSourceAuthPurpose::StrikeResponse);
				}
				else if (R == EHKCardRole::Dodge) { ConvSpec.AllowedAuthPurposes.AddUnique(EHKSourceAuthPurpose::DodgeResponse); }
				else if (R == EHKCardRole::Trick) { ConvSpec.AllowedAuthPurposes.AddUnique(EHKSourceAuthPurpose::TrickUse); }
				else if (R == EHKCardRole::Peach) { ConvSpec.AllowedAuthPurposes.AddUnique(EHKSourceAuthPurpose::DyingRescue); }
				else if (R == EHKCardRole::Nullify) { ConvSpec.AllowedAuthPurposes.AddUnique(EHKSourceAuthPurpose::NullifyResponse); }
			}
			uint64 SrcId = 0ULL; uint32 Gen = 0U; FString IgnErr;
			LocalRegistry.TryRegisterSource(ConvSpec, 1ULL, SrcId, Gen, IgnErr);
		}
	}

	uint64 LocalNextFactId = 1ULL;
	if (Config.OpeningCardsPerSeat > 0)
	{
		const FHKCardMoveWriteResult DealRes = FHKCardMoveWritePoint::CommitOpeningDeal(
			LocalZones, Config.OpeningCardsPerSeat, Config.BattleId, 1ULL, 1ULL, 1ULL, Config.FirstActiveSeat, LocalNextFactId);
		if (!DealRes.bSuccess)
		{
			OutError = DealRes.ErrorReason;
			return false;
		}
	}

	// 所有校验均通过后再一次性提交至内核成员，保证失败零副作用。
	bStarted = true;
	BattleId = Config.BattleId;
	BattleSeed = Config.BattleSeed;
	SeatCount = Config.Seats.Num();
	FirstActiveSeat = Config.FirstActiveSeat;
	TurnOwnerSeat = Config.FirstActiveSeat;
	CurrentPhase = Config.bStartInPlayPhase ? EHeroKillTurnPhase::Play : EHeroKillTurnPhase::Start;
	BaseDrawPerTurn = FMath::Max(0, Config.BaseDrawPerTurn);
	MaxRounds = FMath::Max(1, Config.MaxRounds);
	RoundNumber = 1;
	CompletedRounds = 0;
	TurnNumber = 1;
	StrikesUsedThisTurn = 0;
	bCurrentTurnInterruptedByDeath = false;
	bInTurnLifecycleRoot = false;
	bAnyProgressThisRound = false;
	bPendingDrawReplaced = false;
	PendingDrawModifierDelta = 0;
	TurnResumeStep = EFlowTurnResumeStep::None;
	PendingPhaseTarget = EHeroKillTurnPhase::Start;
	PendingRoundStartSeat = INDEX_NONE;
	ActiveTurnStatuses.Reset();
	ScheduledSkipPhases.Reset();
	ScheduledSkipFullTurns.Reset();
	PendingSeatsThisRound.Reset();
	for (int32 s = 0; s < SeatCount; ++s)
	{
		PendingSeatsThisRound.Add(s);
	}
	Outcome = EHKBattleOutcome::InProgress;

	NextEventId = 2ULL;
	NextFactId = LocalNextFactId;
	NextBatchId = 2ULL;
	NextCommitSeq = 2ULL;
	NextRequestSeq = 1ULL;
	NextDamageId = 1ULL;
	NextTargetItemId = 1ULL;
	NextOpaqueToken = 9001ULL;
	CurrentRootEventId = 0ULL;
	LastAttackEventId = 0ULL;
	LastJudgmentOutcome = EHKJudgmentOutcome::Unmatched;
	LastPindianWinnerSeat = INDEX_NONE;
	bLastNullifyNegated = false;

	Zones = MoveTemp(LocalZones);
	Rng = MoveTemp(LocalRng);
	Players = MoveTemp(LocalPlayers);
	Registry = MoveTemp(LocalRegistry);
	EquipRulesByCardId = Config.EquipRulesByCardId;
	CardEffectParamsByCardId = Config.CardEffectParamsByCardId;
	ActiveSkillsByKey.Reset();
	ActiveSkillSourceIdsByKey.Reset();
	bPendingActiveSkillDraw = false;
	PendingActiveSkillActor = INDEX_NONE;
	PendingActiveSkillTarget = INDEX_NONE;
	PendingActiveSkillDrawCount = 0;
	PendingActiveSkillId.Reset();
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
	for (const FHKActiveSkillSpec& ASpec : Config.ActiveSkills)
	{
		if (ASpec.SkillId.IsEmpty() || !Players.IsValidIndex(ASpec.OwnerSeat))
		{
			continue;
		}
		FHKSourceRegistrationSpec RegSpec;
		RegSpec.Category = EHKSourceCategory::Innate;
		RegSpec.OwnerSeat = ASpec.OwnerSeat;
		RegSpec.SkillId = ASpec.SkillId;
		RegSpec.HandlerId = TEXT("EFF_ACTIVE_SKILL");
		RegSpec.ListenMoment = EHKAtomicMoment::None;
		RegSpec.LimitPerTurn = FMath::Max(0, ASpec.LimitPerTurn);
		uint64 SrcId = 0ULL; uint32 Gen = 0U; FString IgnErr;
		if (Registry.TryRegisterSource(RegSpec, NextEventId++, SrcId, Gen, IgnErr))
		{
			const FString Key = FString::Printf(TEXT("%d:%s"), ASpec.OwnerSeat, *ASpec.SkillId);
			ActiveSkillsByKey.Add(Key, ASpec);
			ActiveSkillSourceIdsByKey.Add(Key, SrcId);
		}
	}
	SeatProfiles = Config.SeatProfiles;
	ListenersBySourceId = MoveTemp(LocalListeners);
	SpecialDependencies = Config.SpecialDependencies;
	SpecialDepOrderBySkillId = MoveTemp(LocalDepOrders);
	EquipEntityToSourceId.Reset();
	DelayedBindings.Reset();
	SpecialDeathTransferTargetBySeat.Reset();
	GlobalOpportunityStates.Reset();
	ActiveHarvestPool.Reset();

	FrameStack.Reset();
	StrikePool.Reset();
	DamagePool.Reset();
	DyingPool.Reset();
	DeathPool.Reset();
	JudgmentPool.Reset();
	DelayedPool.Reset();
	TrickPool.Reset();
	NullifyPool.Reset();
	SeqDiscardPool.Reset();
	WindowPool.Reset();
	SpecialInterPool.Reset();

	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	Budget = FHKBudgetState();
	Budget.MaxBudget = FMath::Max(1, Config.MaxRootBudget);
	Diagnostic = FHKFlowDiagnostic();
	PublishedFacts.Reset();
	ExecutionLog.Reset();
	return true;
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

int32 FHKBattleFlowKernel::CountFactsByMoment(EHKAtomicMoment Moment) const
{
	int32 Count = 0;
	for (const FHKAtomicFactRecord& Fact : PublishedFacts)
	{
		if (Fact.Moment == Moment)
		{
			++Count;
		}
	}
	return Count;
}

EHeroKillCardSuit FHKBattleFlowKernel::QueryEffectiveSuit(int32 HolderSeat, const FHeroKillEntityCard& Card) const
{
	const FHKSeatCombatProfile Profile = GetProfile(HolderSeat);
	if (Profile.EffectiveSuitOverride != EHeroKillCardSuit::None)
	{
		return Profile.EffectiveSuitOverride;
	}
	return Card.Suit;
}

void FHKBattleFlowKernel::ResetDiagnosticAndCommand(const FString& CommandStr, const TArray<FString>& Inputs)
{
	Diagnostic = FHKFlowDiagnostic();
	Diagnostic.BattleSeed = BattleSeed;
	Diagnostic.MaxBudget = Budget.MaxBudget;
	Diagnostic.RootCommand = CommandStr;
	Diagnostic.OperationInputs = Inputs;
	Diagnostic.InputSequence.Reset();
	Diagnostic.InputSequence.Add(CommandStr);
	Budget.ActiveRootEventId = CurrentRootEventId;
	Budget.UsedCount = 0;
	Budget.ReservedCount = 0;
}

void FHKBattleFlowKernel::AppendDiagnosticInput(const FString& StepInput)
{
	Diagnostic.InputSequence.Add(StepInput);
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

void FHKBattleFlowKernel::SealFault(EHKFaultCode Code, const FString& LastSource, const FString& Reason)
{
	Outcome = EHKBattleOutcome::Faulted;
	Diagnostic.bValid = true;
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
	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	bPendingActiveSkillDraw = false;
	PeachResumeStep = EFlowPeachResumeStep::None;
	JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::None;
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
	FrameStack.Add(F);
	OutEventId = EvId;
	return true;
}

void FHKBattleFlowKernel::ReleasePoolSlot(EHKFlowFrameKind Kind, int32 PoolIdx, uint32 PoolGen)
{
	switch (Kind)
	{
	case EHKFlowFrameKind::StrikeAttack: StrikePool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DamageApply: DamagePool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DyingRescue: DyingPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DeathFinalize: DeathPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::JudgmentFourStep: JudgmentPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::DelayedSettle: DelayedPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::TrickResolve: TrickPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::NullifyChain: NullifyPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::SequentialDiscard: SeqDiscardPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::PostEventWindow: WindowPool.Release(PoolIdx, PoolGen); break;
	case EHKFlowFrameKind::SpecialInteraction: SpecialInterPool.Release(PoolIdx, PoolGen); break;
	default: break;
	}
}

void FHKBattleFlowKernel::AbortAllFramesForTerminal(EHKBattleOutcome NewOutcome)
{
	Outcome = NewOutcome;
	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	bPendingActiveSkillDraw = false;
	PeachResumeStep = EFlowPeachResumeStep::None;
	JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::None;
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
	if (bHumanDead || !bAnyAllyAlive)
	{
		AbortAllFramesForTerminal(EHKBattleOutcome::EnemyWin);
		return true;
	}
	if (!bAnyEnemyAlive)
	{
		AbortAllFramesForTerminal(EHKBattleOutcome::AllyWin);
		return true;
	}
	return false;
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
	OpenRequest.RequestSeq = NextRequestSeq++;
	OpenRequest.ResponderSeat = ResponderSeat;
	OpenRequest.SourceEventId = SourceEventId;
	OpenRequest.Kind = HKBattleFlowInternal::MapToBaseRequestKind(FlowKind);
	OpenRequest.bCanDecline = bCanDecline;
	OpenRequest.PromptKey = PromptKey;
	OpenRequest.Options = MoveTemp(Options);
	OpenFlowRequestKind = FlowKind;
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
						Parent.bHasChildResult = true;
						Parent.ChildResultEventId = Finished.EventId;
						Parent.bChildSucceeded = (DoneOutcome == EHKStepOutcome::Completed);
						Parent.bChildAborted = (DoneOutcome == EHKStepOutcome::Aborted);
						Parent.ChildNumericValue = Finished.ChildNumericValue;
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
	// 统一载荷互斥预检：禁止防具虚闪与实体牌/令牌同时声明，禁止令牌序列与裸实例序列同时声明。
	if (Submission.bAccept && Submission.bUseArmorZeroBacking
		&& (Submission.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId || Submission.ChosenToken != 0ULL))
	{
		OutError = TEXT("防具零底牌判定禁止同时声明实体牌或令牌，保留原请求");
		return false;
	}
	if (Submission.OrderedTokens.Num() > 0 && Submission.OrderedInstanceIds.Num() > 0)
	{
		OutError = TEXT("禁止同时提交令牌序列与裸实例序列，保留原请求");
		return false;
	}
	if (Submission.bIsLvZhiPoisonKill && Submission.bUseVirtualConvert)
	{
		OutError = TEXT("鸩杀仅收原生实体药，禁止与转化同时声明");
		return false;
	}

	const int32 TopIdx = FrameStack.Num() - 1;
	const EHKFlowFrameKind TopKind = FrameStack[TopIdx].Kind;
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
	AppendDiagnosticInput(FString::Printf(TEXT("Decision(Seq=%llu,Seat=%d,Kind=%d,Accept=%d,Card=%d)"),
		Submission.RequestSeq, Submission.ResponderSeat, static_cast<int32>(Submission.Kind),
		Submission.bAccept ? 1 : 0, Submission.ChosenEntityCardId));
	const EHKStepOutcome AdvOut = Advance();
	if (AdvOut == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}
