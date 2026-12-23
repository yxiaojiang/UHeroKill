// 版权与工程归属：HeroKill
// 职责：实现 FHKCombatKernel 开局校验、唯一外层推进循环、256 根预算写入前预留、帧上下文池、终局无副作用释放与观察者零泄密投影。
// 依赖：HKCombatKernel.h 与 UE Core。仅纯整数运算，热路径零 UObject、零 I/O。
// 生命周期边界：所有状态归属 FHKCombatKernel 实例本身，与旧 FHeroKillBattle 完全隔离。

#include "Kernel/HKCombatKernel.h"

FString FHKTraceEntry::ToCanonicalString() const
{
	return FString::Printf(
		TEXT("r=%llu|p=%llu|e=%llu|tag=%s|a=%d|t=%d|v=%d|d=%s"),
		RootEventId,
		ParentEventId,
		EventId,
		*Tag,
		ActorSeat,
		TargetSeat,
		Value,
		*Detail);
}

bool FHKCombatKernel::IsReservedTestHandlerId(const FString& HandlerId)
{
	return HandlerId.StartsWith(TEXT("EFF_TEST_"))
		|| HandlerId.StartsWith(TEXT("TEST_"))
		|| HandlerId.StartsWith(TEXT("PILOT_TEST_"));
}

bool FHKCombatKernel::TryStart(const FHKStartConfig& Config, FString& OutError)
{
	return TryStartInternal(Config, false, OutError);
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKCombatKernel::TryStartWithTestPrivilege(
	const FHKStartConfig& Config,
	const FHKTestPrivilegeToken& Privilege,
	FString& OutError)
{
	if (!Privilege.IsGranted())
	{
		OutError = TEXT("测试开局许可无效。");
		return false;
	}
	return TryStartInternal(Config, true, OutError);
}

bool FHKCombatKernel::TestOnly_MoveCard(
	int32 EntityCardId,
	const FHeroKillCardLocation& ToLocation,
	const FString& ReasonTag,
	FString& OutError)
{
	if (!bTestPrivilegesGranted)
	{
		OutError = TEXT("普通模式禁止调用测试移牌访问器。");
		return false;
	}
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未在进行中，禁止测试移牌。");
		return false;
	}
	const FHeroKillEntityCard* Entity = Zones.FindEntityCard(EntityCardId);
	if (Entity == nullptr)
	{
		OutError = TEXT("找不到目标实体牌。");
		return false;
	}
	FHeroKillCardMoveBatchRequest Req;
	Req.BatchEventId = NextEventId++;
	Req.ReasonTag = ReasonTag;
	FHeroKillCardMoveItem& Item = Req.Items.AddDefaulted_GetRef();
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = Entity->Location;
	Item.ToLocation = ToLocation;
	const FHeroKillCardMoveResult Res = Zones.MoveCards(Req);
	if (!Res.bSuccess)
	{
		OutError = Res.ErrorReason;
		return false;
	}
	// 牌区变化后使受影响的开放选牌请求失效并重读实时集合，重签序号/令牌或按规则空集关闭。
	InvalidateAndRefreshOpenRequest();
	OutError.Reset();
	return true;
}

bool FHKCombatKernel::TestOnly_SetMaxRootBudget(int32 NewMaxBudget, FString& OutError)
{
	if (!bTestPrivilegesGranted)
	{
		OutError = TEXT("普通模式禁止修改根事件预算上限。");
		return false;
	}
	if (NewMaxBudget <= 0)
	{
		OutError = TEXT("预算上限必须大于 0。");
		return false;
	}
	Budget.MaxBudget = NewMaxBudget;
	OutError.Reset();
	return true;
}
#endif

bool FHKCombatKernel::TryStartInternal(
	const FHKStartConfig& Config,
	bool bAllowTestPrivileges,
	FString& OutError)
{
	if (Config.BattleId == 0ULL)
	{
		OutError = TEXT("对局 ID 必须大于 0。");
		return false;
	}
	if (Config.Seats.Num() < 2 || Config.Seats.Num() > 7)
	{
		OutError = TEXT("座位数必须落在 2..7 之间。");
		return false;
	}
	if (Config.TurnOwnerSeat < 0 || Config.TurnOwnerSeat >= Config.Seats.Num())
	{
		OutError = TEXT("回合归属席越界。");
		return false;
	}
	if (Config.MaxRootBudget <= 0)
	{
		OutError = TEXT("根事件预算上限必须大于 0。");
		return false;
	}
	if (!bAllowTestPrivileges && Config.MaxRootBudget != FHKBudgetState::DefaultMaxRootBudget)
	{
		OutError = TEXT("普通开局禁止覆盖默认 256 根事件预算上限。");
		return false;
	}

	bool bHasAlly = false;
	bool bHasEnemy = false;
	int32 HumanCount = 0;
	for (int32 Index = 0; Index < Config.Seats.Num(); ++Index)
	{
		const FHKSeatStartConfig& SeatCfg = Config.Seats[Index];
		if (SeatCfg.Seat != Index)
		{
			OutError = TEXT("座位配置序号必须与数组下标一致。");
			return false;
		}
		if (SeatCfg.MaxHp <= 0 || SeatCfg.InitialHp <= 0 || SeatCfg.InitialHp > SeatCfg.MaxHp)
		{
			OutError = TEXT("座位初始体力或体力上限非法。");
			return false;
		}
		if (SeatCfg.Faction == EHeroKillBattleFaction::Ally)
		{
			bHasAlly = true;
		}
		else
		{
			bHasEnemy = true;
		}
		if (SeatCfg.bIsHuman)
		{
			++HumanCount;
		}
	}
	if (!bHasAlly || !bHasEnemy)
	{
		OutError = TEXT("双阵营必须均至少包含一名座位。");
		return false;
	}
	if (HumanCount > 1)
	{
		OutError = TEXT("单局最多允许一名真人座位。");
		return false;
	}

	// 严格落实 006-05.26：普通公开开局禁止注册任何测试保留处理号或受限测试效果。
	for (const FHKPilotSourceDef& Src : Config.Sources)
	{
		if (Src.SourceKey.IsEmpty() || Src.OwnerSeat < 0 || Src.OwnerSeat >= Config.Seats.Num())
		{
			OutError = TEXT("来源定义缺少标识或座位越界。");
			return false;
		}
		if (Src.bUseProbability)
		{
			FString ProbErr;
			if (!FHeroKillPermyriad::TryAccept(Src.ProbThresholdBp, ProbErr))
			{
				OutError = ProbErr;
				return false;
			}
		}
		const bool bUsesTestOnly = IsReservedTestHandlerId(Src.HandlerId)
			|| Src.EffectKind == EHKPilotEffectKind::EmitLoopFact;
		if (bUsesTestOnly && !bAllowTestPrivileges)
		{
			OutError = FString::Printf(TEXT("普通开局拒绝测试保留处理号或测试效果：%s"), *Src.HandlerId);
			return false;
		}
	}

	FHeroKillCardZoneManager CandidateZones;
	if (!CandidateZones.InitializeFromDeck(Config.Deck, Config.Seats.Num(), OutError))
	{
		return false;
	}
	if (!Config.FixedDrawOrder.IsEmpty())
	{
		if (!CandidateZones.TryInjectFixedDrawOrder(Config.FixedDrawOrder, OutError))
		{
			return false;
		}
	}

	// 预置初始手牌、装备、判定牌全部经唯一原子移牌入口提交，任一非法整局拒绝。
	auto ApplyInitialMap = [&](
		const TMap<int32, TArray<int32>>& MapBySeat,
		EHeroKillCardZone TargetZone,
		const TCHAR* Reason) -> bool
	{
		for (const TPair<int32, TArray<int32>>& Pair : MapBySeat)
		{
			const int32 Seat = Pair.Key;
			if (Seat < 0 || Seat >= Config.Seats.Num())
			{
				OutError = TEXT("初始牌配置座位越界。");
				return false;
			}
			if (Pair.Value.IsEmpty())
			{
				continue;
			}
			FHeroKillCardMoveBatchRequest Batch;
			Batch.BatchEventId = 0ULL;
			Batch.ReasonTag = Reason;
			for (int32 idx = 0; idx < Pair.Value.Num(); ++idx)
			{
				const int32 CardId = Pair.Value[idx];
				const FHeroKillEntityCard* Entity = CandidateZones.FindEntityCard(CardId);
				if (Entity == nullptr)
				{
					OutError = FString::Printf(TEXT("初始牌实体不存在：%d"), CardId);
					return false;
				}
				FHeroKillCardMoveItem& Item = Batch.Items.AddDefaulted_GetRef();
				Item.EntityCardId = CardId;
				Item.FromLocation = Entity->Location;
				Item.ToLocation.Zone = TargetZone;
				Item.ToLocation.OwnerSeat = Seat;
				if (TargetZone == EHeroKillCardZone::Equipment)
				{
					Item.ToLocation.EquipmentSlot = static_cast<EHeroKillEquipmentSlot>(1 + (idx % 4));
				}
			}
			const FHeroKillCardMoveResult Res = CandidateZones.MoveCards(Batch);
			if (!Res.bSuccess)
			{
				OutError = Res.ErrorReason;
				return false;
			}
		}
		return true;
	};

	if (!ApplyInitialMap(Config.InitialHandBySeat, EHeroKillCardZone::Hand, TEXT("InitHand"))
		|| !ApplyInitialMap(Config.InitialEquipBySeat, EHeroKillCardZone::Equipment, TEXT("InitEquip"))
		|| !ApplyInitialMap(Config.InitialJudgmentBySeat, EHeroKillCardZone::Judgment, TEXT("InitJudgment")))
	{
		return false;
	}

	// 全部校验通过后再原子替换内核状态，失败时绝不污染既有实例。
	bStarted = true;
	bTestPrivilegesGranted = bAllowTestPrivileges;
	BattleId = Config.BattleId;
	TurnOwnerSeat = Config.TurnOwnerSeat;
	Outcome = EHKBattleOutcome::InProgress;
	NextEventId = 1ULL;
	NextRequestSeq = 1ULL;
	NextOpaqueToken = 1001ULL;
	NextTraceSeq = 1ULL;
	NextContextGen = 1U;
	MaxObservedFrameDepth = 0;
	PeakBudgetUsed = 0;

	Zones = MoveTemp(CandidateZones);
	Rng.Reset(Config.BattleSeed);
	NaturalRollStats = FHeroKillNaturalRollStats();

	Players.Reset(Config.Seats.Num());
	for (const FHKSeatStartConfig& SeatCfg : Config.Seats)
	{
		FHeroKillPlayerState& Player = Players.AddDefaulted_GetRef();
		Player.Seat = SeatCfg.Seat;
		Player.Faction = SeatCfg.Faction;
		Player.bIsHuman = SeatCfg.bIsHuman;
		Player.MaxHp = SeatCfg.MaxHp;
		Player.CurrentHp = SeatCfg.InitialHp;
		Player.bAlive = true;
	}

	Sources.Reset(Config.Sources.Num());
	// 按业务主键排序后分配稳定实例号，保证反序注册与同源换槽后实例编号语义稳定。
	TArray<FHKPilotSourceDef> SortedSources = Config.Sources;
	SortedSources.Sort([](const FHKPilotSourceDef& A, const FHKPilotSourceDef& B)
	{
		if (A.OwnerSeat != B.OwnerSeat)
		{
			return A.OwnerSeat < B.OwnerSeat;
		}
		if (A.Moment != B.Moment)
		{
			return A.Moment < B.Moment;
		}
		return A.SourceKey < B.SourceKey;
	});
	uint64 NextSourceId = 1ULL;
	for (const FHKPilotSourceDef& SrcDef : SortedSources)
	{
		FRuntimeSource& Runtime = Sources.AddDefaulted_GetRef();
		Runtime.StableInstanceId = NextSourceId++;
		Runtime.Generation = 1U;
		Runtime.bPresent = true;
		Runtime.Def = SrcDef;
	}

	FrameStack.Reset();
	AttackStrikePool.Reset();
	BatchDiscardPool.Reset();
	SequentialDiscardPool.Reset();
	AfterWindowPool.Reset();
	InheritAndHealPool.Reset();
	DamagePool.Reset();
	DyingPool.Reset();
	SettlementTestPool.Reset();
	LoopBudgetPool.Reset();
	OpenRequest.Reset();
	Budget = FHKBudgetState();
	Budget.MaxBudget = Config.MaxRootBudget;
	FaultInfo = FHKFaultInfo();
	TraceLog.Reset();
	PublicLogs.Reset();

	OutError.Reset();
	return true;
}

bool FHKCombatKernel::SubmitAction(const FHKActionRequest& Action, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未启动或已结束。");
		return false;
	}
	if (Action.BattleId != BattleId)
	{
		OutError = TEXT("对局 ID 不匹配。");
		return false;
	}
	if (OpenRequest.bOpen || !FrameStack.IsEmpty())
	{
		OutError = TEXT("存在未结清事件或开放请求，禁止发起新根行动。");
		return false;
	}

	// 先完成全部权限与参数合法性预检，任何拒绝不得改写预算或 ActiveRootEventId（零副作用拒绝）。
	if (Action.Kind == EHKActionKind::BatchDiscard)
	{
		if (!Players.IsValidIndex(Action.ActorSeat) || !Players[Action.ActorSeat].bAlive || Action.EntityCardIds.IsEmpty())
		{
			OutError = TEXT("整批弃牌参数非法或行动席已阵亡。");
			return false;
		}
		TSet<int32> SeenIds;
		for (int32 CardId : Action.EntityCardIds)
		{
			if (SeenIds.Contains(CardId))
			{
				OutError = TEXT("整批弃牌包含重复实体牌 ID，整批原子拒绝。");
				return false;
			}
			SeenIds.Add(CardId);
			const FHeroKillEntityCard* Entity = Zones.FindEntityCard(CardId);
			if (Entity == nullptr)
			{
				OutError = TEXT("弃牌包含不存在的实体牌。");
				return false;
			}
			if (Entity->Location.Zone != EHeroKillCardZone::Hand || Entity->Location.OwnerSeat != Action.ActorSeat)
			{
				OutError = TEXT("主动整批弃牌仅允许弃置行动席本人手牌。");
				return false;
			}
		}
	}
	else if (Action.Kind == EHKActionKind::AttackHit)
	{
		if (!Players.IsValidIndex(Action.ActorSeat) || !Players[Action.ActorSeat].bAlive
			|| !Players.IsValidIndex(Action.TargetSeat) || !Players[Action.TargetSeat].bAlive
			|| Action.Amount <= 0)
		{
			OutError = TEXT("攻击参数非法或座位已阵亡。");
			return false;
		}
	}
	else if (Action.Kind == EHKActionKind::DirectDamage)
	{
		if (!Players.IsValidIndex(Action.TargetSeat) || !Players[Action.TargetSeat].bAlive
			|| (Action.ActorSeat != INDEX_NONE && !Players.IsValidIndex(Action.ActorSeat))
			|| Action.Amount <= 0)
		{
			OutError = TEXT("直接伤害参数非法或目标已阵亡。");
			return false;
		}
	}
	else if (Action.Kind == EHKActionKind::TriggerLoopRoot
		|| Action.Kind == EHKActionKind::NormalCleanupRoot
		|| Action.Kind == EHKActionKind::NonTerminalAbortRoot
		|| Action.Kind == EHKActionKind::FaultNoProgressRoot)
	{
		if (!bTestPrivilegesGranted)
		{
			OutError = TEXT("普通模式禁止发起测试保留根操作。");
			return false;
		}
		if ((Action.Kind == EHKActionKind::NormalCleanupRoot || Action.Kind == EHKActionKind::NonTerminalAbortRoot))
		{
			if (!Players.IsValidIndex(Action.ActorSeat))
			{
				OutError = TEXT("收尾测试根操作行动席越界。");
				return false;
			}
			for (int32 CardId : Action.EntityCardIds)
			{
				if (Zones.FindEntityCard(CardId) == nullptr)
				{
					OutError = TEXT("收尾测试根操作包含不存在的实体牌。");
					return false;
				}
			}
		}
	}
	else
	{
		OutError = TEXT("未知的根行动类型。");
		return false;
	}

	// 全部预检通过后再开启新根预算账本，跨挂起累计直至根栈完全清空。
	Budget.ActiveRootEventId = NextEventId;
	Budget.UsedCount = 0;
	Budget.ReservedCount = 0;

	FString BudgetErr;
	if (!TryReserveBudget(1, BudgetErr))
	{
		SealFault(EHKFaultCode::BudgetExceeded, TEXT("RootAction"), BudgetErr);
		OutError = BudgetErr;
		return false;
	}

	uint64 RootId = 0ULL;
	bool bPushedOk = false;
	if (Action.Kind == EHKActionKind::BatchDiscard)
	{
		uint32 Gen = 0U;
		const int32 PoolIdx = AllocBatchDiscardContext(Gen);
		FBatchDiscardContext& Ctx = BatchDiscardPool[PoolIdx];
		Ctx.ActorSeat = Action.ActorSeat;
		Ctx.EntityCardIds = Action.EntityCardIds;
		bPushedOk = TryPushFrame(EHKFrameKind::BatchDiscard, 0ULL, PoolIdx, Gen, true, RootId);
	}
	else if (Action.Kind == EHKActionKind::AttackHit)
	{
		uint32 Gen = 0U;
		const int32 PoolIdx = AllocAttackStrikeContext(Gen);
		FAttackStrikeContext& Ctx = AttackStrikePool[PoolIdx];
		Ctx.AttackerSeat = Action.ActorSeat;
		Ctx.TargetSeat = Action.TargetSeat;
		Ctx.DamageAmount = Action.Amount;
		bPushedOk = TryPushFrame(EHKFrameKind::AttackStrike, 0ULL, PoolIdx, Gen, true, RootId);
	}
	else if (Action.Kind == EHKActionKind::DirectDamage)
	{
		uint32 Gen = 0U;
		const int32 PoolIdx = AllocDamageContext(Gen);
		FDamageContext& Ctx = DamagePool[PoolIdx];
		Ctx.SourceSeat = Action.ActorSeat;
		Ctx.TargetSeat = Action.TargetSeat;
		Ctx.Amount = Action.Amount;
		bPushedOk = TryPushFrame(EHKFrameKind::Damage, 0ULL, PoolIdx, Gen, true, RootId);
	}
	else if (Action.Kind == EHKActionKind::TriggerLoopRoot)
	{
		uint32 Gen = 0U;
		const int32 PoolIdx = AllocLoopBudgetContext(Gen);
		FLoopBudgetContext& Ctx = LoopBudgetPool[PoolIdx];
		Ctx.ActorSeat = FMath::Clamp(Action.ActorSeat, 0, Players.Num() - 1);
		Ctx.RemainingSteps = FMath::Max(1, Action.Amount);
		bPushedOk = TryPushFrame(EHKFrameKind::LoopBudgetTest, 0ULL, PoolIdx, Gen, true, RootId);
	}
	else if (Action.Kind == EHKActionKind::NormalCleanupRoot || Action.Kind == EHKActionKind::NonTerminalAbortRoot)
	{
		uint32 Gen = 0U;
		const int32 PoolIdx = AllocSettlementTestContext(Gen);
		FSettlementTestContext& Ctx = SettlementTestPool[PoolIdx];
		Ctx.ActorSeat = Action.ActorSeat;
		Ctx.bAbortNonTerminal = (Action.Kind == EHKActionKind::NonTerminalAbortRoot);
		bPushedOk = TryPushFrame(EHKFrameKind::SettlementCleanup, 0ULL, PoolIdx, Gen, true, RootId);
		if (bPushedOk && !Action.EntityCardIds.IsEmpty())
		{
			// 仅受限测试将指定牌置入归属本 EventId 的结算区，严格校验移牌返回结果。
			FHeroKillCardMoveBatchRequest Batch;
			Batch.BatchEventId = RootId;
			Batch.ReasonTag = TEXT("ToSettlement");
			for (int32 CardId : Action.EntityCardIds)
			{
				const FHeroKillEntityCard* Entity = Zones.FindEntityCard(CardId);
				if (Entity != nullptr)
				{
					FHeroKillCardMoveItem& Item = Batch.Items.AddDefaulted_GetRef();
					Item.EntityCardId = CardId;
					Item.FromLocation = Entity->Location;
					Item.ToLocation.Zone = EHeroKillCardZone::Settlement;
					Item.ToLocation.OwnerSeat = INDEX_NONE;
					Item.ToLocation.SettlementEventId = RootId;
				}
			}
			const FHeroKillCardMoveResult MoveRes = Zones.MoveCards(Batch);
			if (!MoveRes.bSuccess)
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("ToSettlement"), MoveRes.ErrorReason);
				OutError = MoveRes.ErrorReason;
				return false;
			}
		}
	}
	else if (Action.Kind == EHKActionKind::FaultNoProgressRoot)
	{
		bPushedOk = TryPushFrame(EHKFrameKind::FaultNoProgressProbe, 0ULL, INDEX_NONE, 0U, true, RootId);
	}

	if (!bPushedOk)
	{
		OutError = TEXT("压入根事件帧失败。");
		return false;
	}

	Advance();
	OutError.Reset();
	return true;
}

bool FHKCombatKernel::SubmitDecision(const FHKDecisionSubmission& Submission, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未在进行中。");
		return false;
	}
	if (!OpenRequest.bOpen)
	{
		OutError = TEXT("当前不存在开放请求。");
		return false;
	}
	if (Submission.BattleId != BattleId)
	{
		OutError = TEXT("应答对局 ID 不匹配。");
		return false;
	}
	if (Submission.RequestSeq != OpenRequest.RequestSeq)
	{
		OutError = TEXT("应答请求序号过期或不匹配。");
		return false;
	}
	if (Submission.ResponderSeat != OpenRequest.ResponderSeat)
	{
		OutError = TEXT("应答座位不匹配。");
		return false;
	}
	if (Submission.Kind != OpenRequest.Kind)
	{
		OutError = TEXT("应答请求种类不匹配。");
		return false;
	}
	if (FrameStack.IsEmpty()
		|| FrameStack.Last().EventId != OpenRequest.SourceEventId
		|| FrameStack.Last().Kind != OpenRequest.SourceFrameKind)
	{
		OutError = TEXT("开放请求与当前栈顶帧归属不一致。");
		return false;
	}

	if (!HandleDecisionForTopFrame(Submission, OutError))
	{
		return false;
	}

	Advance();
	OutError.Reset();
	return true;
}

EHKStepOutcome FHKCombatKernel::Advance()
{
	if (!bStarted)
	{
		return EHKStepOutcome::Faulted;
	}
	if (Outcome == EHKBattleOutcome::Faulted)
	{
		return EHKStepOutcome::Faulted;
	}
	if (Outcome != EHKBattleOutcome::InProgress)
	{
		return EHKStepOutcome::Terminal;
	}
	// 等待外部输入期间重复调用 Advance() 必须零副作用直接返回 WaitingInput。
	if (OpenRequest.bOpen)
	{
		return EHKStepOutcome::WaitingInput;
	}

	while (!FrameStack.IsEmpty())
	{
		if (Outcome != EHKBattleOutcome::InProgress)
		{
			return (Outcome == EHKBattleOutcome::Faulted) ? EHKStepOutcome::Faulted : EHKStepOutcome::Terminal;
		}
		if (OpenRequest.bOpen)
		{
			return EHKStepOutcome::WaitingInput;
		}

		const uint64 BeforeEventId = FrameStack.Last().EventId;
		const uint16 BeforeStep = FrameStack.Last().Step;
		const int32 BeforeDepth = FrameStack.Num();

		const EHKStepOutcome StepResult = StepTopFrame();

		if (StepResult == EHKStepOutcome::WaitingInput)
		{
			if (!OpenRequest.bOpen)
			{
				SealFault(EHKFaultCode::NoProgressStall, TEXT("Advance"), TEXT("帧返回 WaitingInput 但未签发开放请求。"));
				return EHKStepOutcome::Faulted;
			}
			return EHKStepOutcome::WaitingInput;
		}
		if (StepResult == EHKStepOutcome::PushedChild)
		{
			continue;
		}
		if (StepResult == EHKStepOutcome::Progressed)
		{
			// 强制检查实质推进：若无开放请求且帧标识/深度/游标均未变化，立即故障封口防死循环。
			const bool bSubstantial = !FrameStack.IsEmpty()
				&& (FrameStack.Num() != BeforeDepth
					|| FrameStack.Last().EventId != BeforeEventId
					|| FrameStack.Last().Step != BeforeStep
					|| OpenRequest.bOpen);
			if (!bSubstantial)
			{
				SealFault(EHKFaultCode::NoProgressStall, TEXT("Advance"), TEXT("栈顶帧返回 Progressed 但游标与状态均未实质推进。"));
				return EHKStepOutcome::Faulted;
			}
			continue;
		}
		if (StepResult == EHKStepOutcome::Completed)
		{
			const int32 TopIdx = FrameStack.Num() - 1;
			if (!FrameStack[TopIdx].bExitCleaned)
			{
				const EHKStepOutcome CleanRes = TryRunExitClean(TopIdx);
				if (CleanRes == EHKStepOutcome::PushedChild || CleanRes == EHKStepOutcome::WaitingInput)
				{
					if (CleanRes == EHKStepOutcome::WaitingInput)
					{
						return EHKStepOutcome::WaitingInput;
					}
					continue;
				}
				if (CleanRes == EHKStepOutcome::Faulted)
				{
					return EHKStepOutcome::Faulted;
				}
				FrameStack[TopIdx].bExitCleaned = true;
			}

			const FHKEventFrame Popped = FrameStack.Pop(EAllowShrinking::No);
			ReleaseFrameContext(Popped);
			if (!FrameStack.IsEmpty())
			{
				if (FrameStack.Last().EventId != Popped.ParentEventId)
				{
					SealFault(EHKFaultCode::InvalidFrameState, TEXT("Advance"), TEXT("子帧弹栈时父事件号与物理栈顶不一致。"));
					return EHKStepOutcome::Faulted;
				}
				FHKChildResult& ParentPending = FrameStack.Last().PendingChildResult;
				ParentPending.bValid = true;
				ParentPending.ChildEventId = Popped.EventId;
				ParentPending.ChildKind = Popped.Kind;
				ParentPending.bSucceeded = true;
				ParentPending.bAborted = false;
			}
			continue;
		}
		if (StepResult == EHKStepOutcome::Aborted)
		{
			FHKEventFrame Popped = FrameStack.Pop(EAllowShrinking::No);
			Popped.bAbortCleaned = true;
			ReleaseFrameContext(Popped);
			if (!FrameStack.IsEmpty())
			{
				if (FrameStack.Last().EventId != Popped.ParentEventId)
				{
					SealFault(EHKFaultCode::InvalidFrameState, TEXT("Advance"), TEXT("中止子帧弹栈时父事件号与物理栈顶不一致。"));
					return EHKStepOutcome::Faulted;
				}
				FHKChildResult& ParentPending = FrameStack.Last().PendingChildResult;
				ParentPending.bValid = true;
				ParentPending.ChildEventId = Popped.EventId;
				ParentPending.ChildKind = Popped.Kind;
				ParentPending.bSucceeded = false;
				ParentPending.bAborted = true;
			}
			continue;
		}
		if (StepResult == EHKStepOutcome::Terminal)
		{
			return EHKStepOutcome::Terminal;
		}
		return EHKStepOutcome::Faulted;
	}

	return EHKStepOutcome::Completed;
}

FHKObserverView FHKCombatKernel::BuildObserverView(int32 ViewerSeat) const
{
	FHKObserverView View;
	View.ViewerSeat = ViewerSeat;
	View.Outcome = Outcome;
	View.bHasOpenRequest = OpenRequest.bOpen;
	View.OpenRequestResponderSeat = OpenRequest.ResponderSeat;
	View.OpenRequestKind = OpenRequest.Kind;
	View.OpenRequestSeq = OpenRequest.RequestSeq;

	// 仅应答席本人可见完整请求与不透明令牌；非应答席零泄露暗牌与盲选选项。
	if (OpenRequest.bOpen && ViewerSeat == OpenRequest.ResponderSeat)
	{
		View.VisibleRequest = OpenRequest;
	}

	View.HandCountsBySeat.Reserve(Players.Num());
	View.PublicEquipIdsBySeat.Reserve(Players.Num());
	View.PublicJudgmentIdsBySeat.Reserve(Players.Num());
	for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
	{
		const TArray<int32>& Hand = Zones.GetHandCards(Seat);
		View.HandCountsBySeat.Add(Hand.Num());
		if (Seat == ViewerSeat)
		{
			View.ViewerHandEntityIds = Hand;
		}
		View.PublicEquipIdsBySeat.Add(Zones.GetAllEquipmentCards(Seat));
		View.PublicJudgmentIdsBySeat.Add(Zones.GetJudgmentCards(Seat));
	}
	View.VisibleLogs = PublicLogs;
	return View;
}

void FHKCombatKernel::InvalidateAndRefreshOpenRequest()
{
	if (!OpenRequest.bOpen || FrameStack.IsEmpty() || Outcome != EHKBattleOutcome::InProgress)
	{
		return;
	}
	if (OpenRequest.Kind == EHKRequestKind::SelectTargetCard
		&& FrameStack.Last().Kind == EHKFrameKind::SequentialDiscard)
	{
		FSequentialDiscardContext& Ctx = SequentialDiscardPool[FrameStack.Last().ContextPoolIndex];
		OpenRequest.Reset();
		Ctx.bWaitingDiscardChoice = false;
		Ctx.TokenToEntityId.Reset();
		// 立即重进推进循环：按实时三区重签新序号/全套新令牌，若三区已空则按规则合法收尾。
		Advance();
	}
}
