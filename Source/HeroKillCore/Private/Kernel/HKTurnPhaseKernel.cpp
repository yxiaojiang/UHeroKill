// 版权与工程归属：HeroKill
// 职责：实现 FHKTurnPhaseKernel 开局校验与快照深拷贝、C01/C02/C03 出牌意图提交、预算预留门禁、唯一移牌/摸牌接入、双弃三区选择与观察者脱敏视图。
// 依赖：HKTurnPhaseKernel.h、HeroKillSkillCapabilityQuery.h 与 UE Core。
// 生命周期边界：纯 C++ 内核实现单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKTurnPhaseKernel.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

void FHKTurnPhaseKernel::BeginRootBudgetScope(uint64 RootEventId)
{
	if (bRootBudgetOpen)
	{
		return;
	}
	Budget.ActiveRootEventId = RootEventId;
	Budget.UsedCount = 0;
	Budget.ReservedCount = 0;
	bRootBudgetOpen = true;
}

void FHKTurnPhaseKernel::CloseRootBudgetIfIdle()
{
	if (bRootBudgetOpen
		&& !OpenRequest.bOpen
		&& WindowStack.IsEmpty()
		&& !SeqDiscard.bActive
		&& ResumeStep == EHKTurnResumeStep::None
		&& PendingDrawStack.IsEmpty()
		&& !PendingPlay.bActive
		&& !PendingDiscard.bActive
		&& ActivePlayEventIds.IsEmpty()
		&& MatchEndKind == EHKMatchEndKind::InProgress)
	{
		bRootBudgetOpen = false;
	}
}

bool FHKTurnPhaseKernel::HasBlockingWindow() const
{
	return OpenRequest.bOpen || !WindowStack.IsEmpty();
}

bool FHKTurnPhaseKernel::IsFactWindowStillOpen(uint64 EventId) const
{
	if (EventId == 0ULL)
	{
		return false;
	}
	for (const FWindowWaitState& Win : WindowStack)
	{
		for (const FHKAtomicFactRecord& Fact : Win.Projections)
		{
			if (Fact.EventId == EventId)
			{
				return true;
			}
		}
	}
	return false;
}

void FHKTurnPhaseKernel::ResetPendingBusiness()
{
	PendingDrawStack.Reset();
	PendingPlay = FPendingPlayCommit();
	PendingDiscard = FPendingDiscardTurn();
}

bool FHKTurnPhaseKernel::TryReserveAndConsumeBudgetSlot(const FString& SourceTag, FString& OutError)
{
	OutError.Reset();
	if (!Budget.TryReserve(1, OutError))
	{
		SealFault(EHKFaultCode::BudgetExceeded, SourceTag, OutError);
		return false;
	}
	Budget.ReservedCount = FMath::Max(0, Budget.ReservedCount - 1);
	++Budget.UsedCount;
	return true;
}

void FHKTurnPhaseKernel::SealFault(EHKFaultCode Code, const FString& LastSource, const FString& Reason)
{
	MatchEndKind = EHKMatchEndKind::Faulted;
	FaultInfo.Code = Code;
	FaultInfo.BattleSeed = Rng.GetBattleSeed();
	FaultInfo.RootEventId = Budget.ActiveRootEventId;
	FaultInfo.EventId = (NextEventId > 1ULL) ? (NextEventId - 1ULL) : 0ULL;
	FaultInfo.BudgetUsed = Budget.UsedCount;
	FaultInfo.BudgetMax = Budget.MaxBudget;
	FaultInfo.LastSourceKey = LastSource;
	FaultInfo.Reason = Reason;
	OpenRequest.Reset();
	WindowStack.Reset();
	SeqDiscard = FSequentialDiscardState();
	ResetPendingBusiness();
	ResumeStep = EHKTurnResumeStep::None;
	PlayIntent = FHKPlayIntentDraft();
	bRootBudgetOpen = false;
}

bool FHKTurnPhaseKernel::TryStart(const FHKTurnKernelStartConfig& Config, FString& OutError)
{
	OutError.Reset();
	if (bStarted && MatchEndKind == EHKMatchEndKind::InProgress)
	{
		OutError = TEXT("对局正在进行中，禁止重开。");
		return false;
	}
	if (Config.BattleId == 0ULL || Config.Seats.Num() < 2 || Config.Seats.Num() > 7)
	{
		OutError = TEXT("开局配置非法：BattleId 须非零且座位数须在 2..7 之间。");
		return false;
	}
	if (Config.FirstActiveSeat < 0 || Config.FirstActiveSeat >= Config.Seats.Num())
	{
		OutError = TEXT("开局配置非法：先手座位 FirstActiveSeat 越界。");
		return false;
	}
	if (Config.MaxRounds <= 0 || Config.OpeningCardsPerSeat < 0 || Config.BaseDrawPerTurn < 0)
	{
		OutError = TEXT("开局配置非法：轮限、起手数或每回合摸牌数非法。");
		return false;
	}
	if (Config.MaxRootBudget != FHKBudgetState::DefaultMaxRootBudget)
	{
		OutError = TEXT("公开开局禁止修改默认 256 根预算上限。");
		return false;
	}
	if (!Config.SeatHeroes.IsEmpty() && Config.SeatHeroes.Num() != Config.Seats.Num())
	{
		OutError = TEXT("开局英雄快照数组长度必须与座位数一致。");
		return false;
	}

	bool bHasAlly = false;
	bool bHasEnemy = false;
	for (int32 s = 0; s < Config.Seats.Num(); ++s)
	{
		const FHKSeatStartConfig& SC = Config.Seats[s];
		if (SC.Seat != s || SC.MaxHp <= 0 || SC.InitialHp <= 0 || SC.InitialHp > SC.MaxHp)
		{
			OutError = TEXT("开局座位号或体力配置非法。");
			return false;
		}
		if (SC.Faction == EHeroKillBattleFaction::Ally) bHasAlly = true;
		if (SC.Faction == EHeroKillBattleFaction::Enemy) bHasEnemy = true;
	}
	if (!bHasAlly || !bHasEnemy)
	{
		OutError = TEXT("开局配置非法：我方与敌方双阵营必须均至少有 1 人。");
		return false;
	}
	if (!Config.SpecialDependencies.IsEmpty()
		&& !FHKWindowScheduler::ValidateSpecialDependencies(Config.SpecialDependencies, OutError))
	{
		return false;
	}

	FHeroKillCardZoneManager LocalZones;
	if (!LocalZones.InitializeFromDeck(Config.Deck, Config.Seats.Num(), OutError))
	{
		return false;
	}
	if (Config.OpeningCardsPerSeat * Config.Seats.Num() > LocalZones.GetDrawPile().Num())
	{
		OutError = TEXT("摸牌堆牌数不足以完成开局发牌。");
		return false;
	}

	FHKSourceRegistry LocalRegistry;
	TMap<uint64, FHKTurnHookBehavior> LocalHooks;
	for (const FHKTurnHookBehavior& Hook : Config.HookBehaviors)
	{
		if (Hook.Registration.OwnerSeat < 0 || Hook.Registration.OwnerSeat >= Config.Seats.Num())
		{
			OutError = TEXT("触发监听来源持有席位越界。");
			return false;
		}
		if (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(Hook.Registration.HandlerId))
		{
			OutError = TEXT("普通开局拒绝测试保留处理器。");
			return false;
		}
		uint64 SrcId = 0ULL;
		uint32 SrcGen = 0U;
		if (!LocalRegistry.TryRegisterSource(Hook.Registration, 0ULL, SrcId, SrcGen, OutError))
		{
			return false;
		}
		LocalHooks.Add(SrcId, Hook);
	}

	// 全部预检通过后一次性原子提交开局状态与深拷贝快照
	bStarted = true;
	BattleId = Config.BattleId;
	RuleSetId = Config.RuleSetId;
	ContentVersion = Config.ContentVersion;
	SeatCount = Config.Seats.Num();
	FirstActiveSeat = Config.FirstActiveSeat;
	ActiveSeat = Config.FirstActiveSeat;
	CurrentPhase = EHeroKillTurnPhase::Start;
	MatchEndKind = EHKMatchEndKind::InProgress;
	ResumeStep = EHKTurnResumeStep::None;
	OpeningCardsPerSeat = Config.OpeningCardsPerSeat;
	BaseDrawPerTurn = Config.BaseDrawPerTurn;
	HandLimitOverride = Config.HandLimitOverride;
	MaxRounds = Config.MaxRounds;
	RoundNumber = 0;
	CompletedRounds = 0;
	TurnNumber = 0;
	StrikesUsedThisTurn = 0;
	bAnyProgressThisRound = false;
	bWaitingOpeningWindow = true;
	bPendingDrawReplaced = false;
	PendingDrawModifierDelta = 0;
	bCurrentTurnInterruptedByDeath = false;
	bDrawPhaseDoneThisTurn = false;
	bAdvancingWindows = false;
	bPumpingStateMachine = false;
	PendingRoundStartSeat = INDEX_NONE;

	NextEventId = 1ULL;
	NextFactId = 1ULL;
	NextBatchId = 1ULL;
	NextCommitSeq = 1ULL;
	NextRequestSeq = 1ULL;
	NextOpaqueToken = 5001ULL;
	LastCommittedPlayParentEventId = 0ULL;
	LastCommittedPlayRootEventId = 0ULL;
	LastSequentialDiscardSuccessCount = 0;
	bRootBudgetOpen = false;
	bLastPlayCommitSuccess = false;
	LastPlayCommitError.Reset();
	LastCompletedDrawResult = FHKCardMoveWriteResult();
	LastCompletedDrawError.Reset();

	Zones = MoveTemp(LocalZones);
	Rng.Reset(Config.BattleSeed);
	if (Config.Deck.bShuffle)
	{
		FString ShufErr;
		Zones.ShuffleDrawPile(Rng, ShufErr);
	}

	Players.Reset();
	Players.Reserve(SeatCount);
	for (int32 s = 0; s < SeatCount; ++s)
	{
		FHeroKillPlayerState P;
		P.Seat = s;
		P.Faction = Config.Seats[s].Faction;
		P.bIsHuman = Config.Seats[s].bIsHuman;
		P.MaxHp = Config.Seats[s].MaxHp;
		P.CurrentHp = Config.Seats[s].InitialHp;
		P.bAlive = true;
		if (Config.SeatHeroes.IsValidIndex(s))
		{
			P.Hero = Config.SeatHeroes[s];
		}
		Players.Add(MoveTemp(P));
	}

	Registry = MoveTemp(LocalRegistry);
	SpecialDependencies = Config.SpecialDependencies;
	GlobalOpportunityStates.Reset();
	EquipRulesByCardId = Config.EquipRulesByCardId;
	HookBehaviorBySourceId = MoveTemp(LocalHooks);
	EquipEntityToSourceId.Reset();
	DelayedBindings.Reset();
	ActiveStatuses.Reset();
	ScheduledSkipPhases.Reset();
	ScheduledSkipFullTurns.Reset();
	PendingSeatsThisRound.Reset();
	ActivePlayEventIds.Reset();
	PlayIntent = FHKPlayIntentDraft();
	WindowStack.Reset();
	SeqDiscard = FSequentialDiscardState();
	ResetPendingBusiness();
	OpenRequest.Reset();
	Budget = FHKBudgetState();
	Budget.MaxBudget = Config.MaxRootBudget;
	FaultInfo = FHKFaultInfo();
	PublishedFacts.Reset();
	SettlementSkipNotes.Reset();
	ExecutionLog.Reset();

	// 显式开局状态机：G01(记) -> G02(前) -> G03(后) -> G04(后) -> 首轮 G05（任一可挂起窗均停在精确续点）
	BeginRootBudgetScope(NextEventId);
	DispatchSingleFact(EHKAtomicMoment::G01, EHKUnitKind::PerMatch, 0ULL, FirstActiveSeat, FirstActiveSeat, 0, TEXT("InitComplete"), false);
	ResumeStep = EHKTurnResumeStep::Opening_AfterG02;
	DispatchSingleFact(EHKAtomicMoment::G02, EHKUnitKind::PerMatch, 0ULL, FirstActiveSeat, FirstActiveSeat, OpeningCardsPerSeat, TEXT("BeforeOpeningDeal"), false);
	PumpTurnStateMachine();
	CloseRootBudgetIfIdle();
	return MatchEndKind != EHKMatchEndKind::Faulted;
}

int32 FHKTurnPhaseKernel::QueryHandLimit(int32 Seat) const
{
	if (!Players.IsValidIndex(Seat))
	{
		return 0;
	}
	if (HandLimitOverride != INDEX_NONE)
	{
		return FMath::Max(0, HandLimitOverride);
	}
	return FMath::Max(0, Players[Seat].CurrentHp);
}

bool FHKTurnPhaseKernel::TrySetPlayIntent(
	int32 Seat,
	const TArray<int32>& BackingCardIds,
	const TArray<int32>& TargetSeats,
	const FString& EffectiveCardId,
	FString& OutError)
{
	FHKPlayIntentDraft Draft;
	Draft.ActorSeat = Seat;
	Draft.BackingCardIds = BackingCardIds;
	Draft.TargetSeats = TargetSeats;
	Draft.EffectiveCardId = EffectiveCardId;
	Draft.bAllowEquipmentZone = false;
	return TrySetPlayIntentWithPayment(Draft, OutError);
}

bool FHKTurnPhaseKernel::TrySetPlayIntentWithPayment(const FHKPlayIntentDraft& Draft, FString& OutError)
{
	OutError.Reset();
	if (!bStarted || MatchEndKind != EHKMatchEndKind::InProgress || OpenRequest.bOpen)
	{
		OutError = TEXT("对局非运行态或存在挂起请求，禁止设置出牌意图。");
		return false;
	}
	if (Draft.ActorSeat != ActiveSeat || CurrentPhase != EHeroKillTurnPhase::Play)
	{
		OutError = TEXT("仅当前行动席在出牌阶段允许设置出牌意图。");
		return false;
	}
	if (Draft.BackingCardIds.IsEmpty() && Draft.SourceKey.IsEmpty())
	{
		OutError = TEXT("出牌意图至少需要一张合法底牌或合法零底牌来源。");
		return false;
	}
	if (Draft.BackingCardIds.IsEmpty())
	{
		TArray<FString> Allowed;
		CollectAllowedZeroBackingSources(Draft.ActorSeat, Allowed);
		if (!Allowed.Contains(Draft.SourceKey))
		{
			OutError = TEXT("零底牌来源不存在、不属于行动席、已禁用或不允许零底牌。");
			return false;
		}
	}

	// 去重校验底牌与费用牌，并校验归属、区域与目标合法性
	TSet<int32> SeenCards;
	auto CheckCardList = [&](const TArray<int32>& List) -> bool
	{
		for (const int32 CardId : List)
		{
			if (CardId == FHeroKillEntityCard::InvalidEntityCardId || SeenCards.Contains(CardId))
			{
				OutError = TEXT("出牌意图包含非法或重复实体牌。");
				return false;
			}
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardId);
			const bool bZoneOk = Card != nullptr && Card->Location.OwnerSeat == Draft.ActorSeat
				&& (Card->Location.Zone == EHeroKillCardZone::Hand
					|| (Draft.bAllowEquipmentZone && Card->Location.Zone == EHeroKillCardZone::Equipment));
			if (!bZoneOk)
			{
				OutError = TEXT("意图实体牌不存在、不属于行动席或不在允许区域。");
				return false;
			}
			SeenCards.Add(CardId);
		}
		return true;
	};
	if (!CheckCardList(Draft.BackingCardIds) || !CheckCardList(Draft.CostCardIds))
	{
		return false;
	}

	TSet<int32> SeenTargets;
	for (const int32 TargetSeat : Draft.TargetSeats)
	{
		if (!Players.IsValidIndex(TargetSeat) || !Players[TargetSeat].bAlive || SeenTargets.Contains(TargetSeat))
		{
			OutError = TEXT("出牌意图包含非法、已阵亡或重复目标座位。");
			return false;
		}
		SeenTargets.Add(TargetSeat);
	}

	PlayIntent = Draft;
	NormalizePlayIntentRules(PlayIntent);
	PlayIntent.bActive = true;
	return true;
}

bool FHKTurnPhaseKernel::TryCancelPlayIntent(int32 Seat, FString& OutError)
{
	OutError.Reset();
	if (!PlayIntent.bActive || PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("当前不存在属于该席位的活动出牌意图。");
		return false;
	}
	PlayIntent = FHKPlayIntentDraft();
	return true;
}

bool FHKTurnPhaseKernel::TryCommitPlayIntent(int32 Seat, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	OutError.Reset();
	if (PendingPlay.bActive)
	{
		OutError = TEXT("出牌提交仍在等待 C02 窗口结清。");
		return false;
	}
	if (!PlayIntent.bActive || PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("无已确认的活动出牌意图，拒绝提交。");
		return false;
	}
	if (Seat != ActiveSeat || CurrentPhase != EHeroKillTurnPhase::Play || OpenRequest.bOpen)
	{
		OutError = TEXT("当前阶段或席位不允许提交出牌意图。");
		return false;
	}

	NormalizePlayIntentRules(PlayIntent);

	// 1. C01 只读模拟支付预检（失败零 ID 消耗、零 C02 发射、零移牌）
	FHKPaymentPrecheckInput PreIn;
	BuildPlayPrecheckInput(Seat, PreIn);
	const FHKPaymentPrecheckResult PreRes = RunPaymentPrecheck(PreIn);
	if (!PreRes.bValid)
	{
		OutError = PreRes.RejectReason;
		return false;
	}

	// 2. 先校验全部底牌/费用牌仍存在并预留预算，确保失败零序号消耗
	for (const int32 CardId : PlayIntent.BackingCardIds)
	{
		if (Zones.FindEntityCard(CardId) == nullptr)
		{
			OutError = TEXT("出牌底牌已失效。");
			return false;
		}
	}
	for (const int32 CardId : PlayIntent.CostCardIds)
	{
		if (Zones.FindEntityCard(CardId) == nullptr)
		{
			OutError = TEXT("出牌费用牌已失效。");
			return false;
		}
	}

	const uint64 PlayRootId = NextEventId++;
	BeginRootBudgetScope(PlayRootId);
	if (!TryReserveAndConsumeBudgetSlot(TEXT("TryCommitPlayIntent"), OutError))
	{
		return false;
	}

	// 3. 派发前先绑定 C02 精确事件号，前置窗及其全部子窗结清前禁止移牌
	const uint64 BeforeEventId = NextEventId++;
	PendingPlay.bActive = true;
	PendingPlay.Seat = Seat;
	PendingPlay.RootEventId = PlayRootId;
	PendingPlay.BeforeEventId = BeforeEventId;
	bLastPlayCommitSuccess = false;
	LastPlayCommitError.Reset();
	const int32 PrimaryTarget = PlayIntent.TargetSeats.IsEmpty() ? Seat : PlayIntent.TargetSeats[0];
	if (!DispatchSingleFact(
		EHKAtomicMoment::C02,
		EHKUnitKind::PerCard,
		BeforeEventId,
		Seat,
		PrimaryTarget,
		PlayIntent.BackingCardIds.Num(),
		TEXT("BeforeCommitUse"),
		false,
		BeforeEventId,
		PlayRootId,
		0ULL))
	{
		PendingPlay = FPendingPlayCommit();
		CloseRootBudgetIfIdle();
		OutError = FaultInfo.Reason;
		return false;
	}
	if (MatchEndKind != EHKMatchEndKind::InProgress)
	{
		PendingPlay = FPendingPlayCommit();
		OutError = FaultInfo.Reason;
		return false;
	}
	if (PendingPlay.bActive)
	{
		if (HasBlockingWindow())
		{
			return true;
		}
		return FinishPlayCommit(Seat, OutRootEventId, OutError);
	}
	if (!bLastPlayCommitSuccess)
	{
		OutError = LastPlayCommitError;
		return false;
	}
	OutRootEventId = PlayRootId;
	return true;
}

bool FHKTurnPhaseKernel::TryCommitMoveBatch(
	FHKCardMoveWriteInput Input,
	FHKCardMoveWriteResult& OutResult,
	FString& OutError)
{
	OutError.Reset();
	if (!bStarted || MatchEndKind != EHKMatchEndKind::InProgress)
	{
		OutError = TEXT("对局未启动或已结束，拒绝移牌。");
		return false;
	}

	const uint64 ScopeRootId = (Input.RootEventId != 0ULL)
		? Input.RootEventId
		: ((Input.EventId != 0ULL) ? Input.EventId : NextEventId);
	BeginRootBudgetScope(ScopeRootId);
	// 写入前预留预算：若预算不足，必须在 Zones.MoveCards 之前原子拒绝并置 Faulted(BudgetExceeded)
	if (!Budget.TryReserve(1, OutError))
	{
		SealFault(EHKFaultCode::BudgetExceeded, TEXT("TryCommitMoveBatch"), OutError);
		return false;
	}

	if (Input.BattleId == 0ULL) Input.BattleId = BattleId;
	if (Input.EventId == 0ULL) Input.EventId = NextEventId++;
	if (Input.RootEventId == 0ULL)
	{
		Input.RootEventId = (bRootBudgetOpen && Budget.ActiveRootEventId != 0ULL)
			? Budget.ActiveRootEventId
			: Input.EventId;
	}
	if (Input.BusinessBatchId == 0ULL) Input.BusinessBatchId = NextBatchId++;
	if (Input.CommitSeq == 0ULL) Input.CommitSeq = NextCommitSeq++;
	if (Input.TurnOwnerSeat == INDEX_NONE) Input.TurnOwnerSeat = ActiveSeat;

	OutResult = FHKCardMoveWritePoint::CommitMoveBatch(
		Zones, Registry, EquipEntityToSourceId, DelayedBindings, NextFactId, Input);
	if (!OutResult.bSuccess)
	{
		Budget.ReservedCount = FMath::Max(0, Budget.ReservedCount - 1);
		OutError = OutResult.ErrorReason;
		CloseRootBudgetIfIdle();
		return false;
	}

	bAnyProgressThisRound |= OutResult.bStateMutated;
	Budget.ReservedCount = FMath::Max(0, Budget.ReservedCount - 1);
	++Budget.UsedCount;
	if (!OutResult.Projections.IsEmpty())
	{
		RecordAndDispatchFactPackage(OutResult.Projections, Input.EventId, false);
	}
	CloseRootBudgetIfIdle();
	return MatchEndKind != EHKMatchEndKind::Faulted;
}

bool FHKTurnPhaseKernel::TryCommitDraw(
	FHKDrawWriteInput Input,
	FHKCardMoveWriteResult& OutResult,
	FString& OutError)
{
	OutError.Reset();
	OutResult = FHKCardMoveWriteResult();
	if (!bStarted || MatchEndKind != EHKMatchEndKind::InProgress)
	{
		OutError = TEXT("对局未启动或已结束，拒绝摸牌。");
		return false;
	}
	// 参数预检严格前置至 D04 发布之前，失败零 D04 事实与零预算污染
	if (Input.RequestedCount <= 0)
	{
		OutError = TEXT("摸牌请求张数必须大于 0。");
		return false;
	}
	const int32 TargetSeat = (Input.DestinationKind == EHKDrawDestinationKind::DirectAssignHand)
		? Input.BeneficiarySeat
		: Input.ActorSeat;
	if (TargetSeat < 0 || TargetSeat >= Zones.GetSeatCount())
	{
		OutError = TEXT("摸牌目标席位越界。");
		return false;
	}

	const uint64 ScopeRootId = (Input.RootEventId != 0ULL)
		? Input.RootEventId
		: ((Input.EventId != 0ULL) ? Input.EventId : NextEventId);
	BeginRootBudgetScope(ScopeRootId);
	if (!TryReserveAndConsumeBudgetSlot(TEXT("TryCommitDraw"), OutError))
	{
		return false;
	}

	if (Input.BattleId == 0ULL) Input.BattleId = BattleId;
	if (Input.EventId == 0ULL) Input.EventId = NextEventId++;
	if (Input.RootEventId == 0ULL)
	{
		Input.RootEventId = (bRootBudgetOpen && Budget.ActiveRootEventId != 0ULL)
			? Budget.ActiveRootEventId
			: Input.EventId;
	}
	if (Input.BusinessBatchId == 0ULL) Input.BusinessBatchId = NextBatchId++;
	if (Input.CommitSeq == 0ULL) Input.CommitSeq = NextCommitSeq++;
	if (Input.TurnOwnerSeat == INDEX_NONE) Input.TurnOwnerSeat = ActiveSeat;

	// 派发前精确绑定本笔待摸对应的 D04 事件号，避免嵌套子业务污染父摸恢复条件
	const uint64 BeforeEventId = NextEventId++;
	FPendingDrawCommit Pending;
	Pending.bActive = true;
	Pending.bBudgetConsumed = true;
	Pending.bCountTurnDraw = (Input.Reason == EHKCardMoveReason::NormalDraw);
	Pending.BeforeEventId = BeforeEventId;
	Pending.Input = Input;
	PendingDrawStack.Add(Pending);

	if (!DispatchSingleFact(
		EHKAtomicMoment::D04,
		EHKUnitKind::PerBatch,
		Input.BusinessBatchId,
		Input.ActorSeat,
		TargetSeat,
		Input.RequestedCount,
		Input.ReasonTag,
		false,
		BeforeEventId,
		Input.RootEventId,
		Input.ParentEventId))
	{
		for (int32 i = PendingDrawStack.Num() - 1; i >= 0; --i)
		{
			if (PendingDrawStack[i].Input.EventId == Input.EventId)
			{
				PendingDrawStack.RemoveAt(i);
				break;
			}
		}
		CloseRootBudgetIfIdle();
		OutError = FaultInfo.Reason;
		return false;
	}
	if (MatchEndKind != EHKMatchEndKind::InProgress)
	{
		for (int32 i = PendingDrawStack.Num() - 1; i >= 0; --i)
		{
			if (PendingDrawStack[i].Input.EventId == Input.EventId)
			{
				PendingDrawStack.RemoveAt(i);
				break;
			}
		}
		OutError = FaultInfo.Reason;
		return false;
	}

	auto IsStillPending = [&]() -> bool
	{
		for (const FPendingDrawCommit& Left : PendingDrawStack)
		{
			if (Left.Input.EventId == Input.EventId)
			{
				return true;
			}
		}
		return false;
	};
	if (IsStillPending())
	{
		TryCompletePendingBusiness();
		if (IsStillPending())
		{
			return true;
		}
	}
	OutResult = LastCompletedDrawResult;
	OutError = LastCompletedDrawError;
	return MatchEndKind != EHKMatchEndKind::Faulted && OutResult.bSuccess;
}

int32 FHKTurnPhaseKernel::CountFactsByMoment(EHKAtomicMoment Moment) const
{
	int32 Cnt = 0;
	for (const FHKAtomicFactRecord& Fact : PublishedFacts)
	{
		if (Fact.Moment == Moment)
		{
			++Cnt;
		}
	}
	return Cnt;
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKTurnPhaseKernel::TestOnly_SetSeatHp(int32 Seat, int32 NewHp, FString& OutError)
{
	OutError.Reset();
	if (!Players.IsValidIndex(Seat))
	{
		OutError = TEXT("座位越界。");
		return false;
	}
	Players[Seat].CurrentHp = NewHp;
	if (NewHp <= 0)
	{
		Players[Seat].bAlive = false;
	}
	return true;
}

bool FHKTurnPhaseKernel::TestOnly_SetMaxRootBudget(int32 NewBudget, FString& OutError)
{
	OutError.Reset();
	if (NewBudget <= 0)
	{
		OutError = TEXT("预算必须大于 0。");
		return false;
	}
	Budget.MaxBudget = NewBudget;
	return true;
}

bool FHKTurnPhaseKernel::TestOnly_MoveCardsDirect(const FHeroKillCardMoveBatchRequest& Req, FString& OutError)
{
	OutError.Reset();
	const FHeroKillCardMoveResult Res = Zones.MoveCards(Req);
	if (!Res.bSuccess)
	{
		OutError = Res.ErrorReason;
		return false;
	}
	return true;
}

bool FHKTurnPhaseKernel::TestOnly_RegisterMidMatchSource(const FHKTurnHookBehavior& Hook, uint64& OutSourceId, FString& OutError)
{
	uint32 Gen = 0U;
	if (!Registry.TryRegisterSource(Hook.Registration, NextCommitSeq++, OutSourceId, Gen, OutError))
	{
		return false;
	}
	HookBehaviorBySourceId.Add(OutSourceId, Hook);
	return true;
}

bool FHKTurnPhaseKernel::TestOnly_AddDisableToken(uint64 SourceId, const FString& Token, FString& OutError)
{
	bool bChg = false;
	return Registry.TryAddDisableToken(SourceId, Token, bChg, OutError);
}
#endif
