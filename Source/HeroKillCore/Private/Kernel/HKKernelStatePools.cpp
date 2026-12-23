// 版权与工程归属：HeroKill
// 职责：实现 FHKCombatKernel 的 256 根预算预留与压帧、类型分池分配释放、终局无副作用清理、故障封口与规范轨迹记录。
// 依赖：HKCombatKernel.h 与 UE Core。仅纯整数运算，热路径零 UObject、零 I/O。
// 生命周期边界：归属单局 FHKCombatKernel 实例，随对局创建与销毁。

#include "Kernel/HKCombatKernel.h"

const FHeroKillPlayerState* FHKCombatKernel::FindPlayer(int32 Seat) const
{
	return Players.IsValidIndex(Seat) ? &Players[Seat] : nullptr;
}

int32 FHKCombatKernel::GetActiveContextCount() const
{
	int32 Count = 0;
	for (const FAttackStrikeContext& C : AttackStrikePool) { if (C.bActive) ++Count; }
	for (const FBatchDiscardContext& C : BatchDiscardPool) { if (C.bActive) ++Count; }
	for (const FSequentialDiscardContext& C : SequentialDiscardPool) { if (C.bActive) ++Count; }
	for (const FAfterWindowContext& C : AfterWindowPool) { if (C.bActive) ++Count; }
	for (const FInheritAndHealContext& C : InheritAndHealPool) { if (C.bActive) ++Count; }
	for (const FDamageContext& C : DamagePool) { if (C.bActive) ++Count; }
	for (const FDyingContext& C : DyingPool) { if (C.bActive) ++Count; }
	for (const FSettlementTestContext& C : SettlementTestPool) { if (C.bActive) ++Count; }
	for (const FLoopBudgetContext& C : LoopBudgetPool) { if (C.bActive) ++Count; }
	return Count;
}

bool FHKCombatKernel::TryReserveBudget(int32 RequiredSlots, FString& OutReason)
{
	if (RequiredSlots <= 0)
	{
		return true;
	}
	if (Budget.GetRemaining() < RequiredSlots)
	{
		OutReason = FString::Printf(
			TEXT("根事件预算不足：需要 %d，剩余 %d（已用 %d，上限 %d）。"),
			RequiredSlots,
			Budget.GetRemaining(),
			Budget.UsedCount,
			Budget.MaxBudget);
		return false;
	}
	Budget.ReservedCount += RequiredSlots;
	return true;
}

void FHKCombatKernel::ReleaseBudgetReservation(int32 Slots)
{
	if (Slots > 0)
	{
		Budget.ReservedCount = FMath::Max(0, Budget.ReservedCount - Slots);
	}
}

bool FHKCombatKernel::TryPushFrame(
	EHKFrameKind Kind,
	uint64 ParentEventId,
	int32 PoolIndex,
	uint32 PoolGeneration,
	bool bConsumeReserved,
	uint64& OutEventId)
{
	if (bConsumeReserved)
	{
		if (Budget.ReservedCount <= 0)
		{
			SealFault(EHKFaultCode::BudgetExceeded, TEXT("PushFrame"), TEXT("未预留预算即尝试压帧。"));
			return false;
		}
		--Budget.ReservedCount;
		++Budget.UsedCount;
	}
	else
	{
		FString BudgetErr;
		if (!TryReserveBudget(1, BudgetErr))
		{
			SealFault(EHKFaultCode::BudgetExceeded, TEXT("PushFrame"), BudgetErr);
			return false;
		}
		--Budget.ReservedCount;
		++Budget.UsedCount;
	}

	PeakBudgetUsed = FMath::Max(PeakBudgetUsed, Budget.UsedCount);

	FHKEventFrame& Frame = FrameStack.AddDefaulted_GetRef();
	Frame.EventId = NextEventId++;
	Frame.ParentEventId = ParentEventId;
	Frame.RootEventId = (ParentEventId == 0ULL) ? Frame.EventId : Budget.ActiveRootEventId;
	Frame.Kind = Kind;
	Frame.ContextPoolIndex = PoolIndex;
	Frame.ContextGeneration = PoolGeneration;
	Frame.Step = 0U;
	OutEventId = Frame.EventId;

	MaxObservedFrameDepth = FMath::Max(MaxObservedFrameDepth, FrameStack.Num());
	return true;
}

void FHKCombatKernel::ReleaseFrameContext(const FHKEventFrame& Frame)
{
	const int32 Idx = Frame.ContextPoolIndex;
	if (Idx == INDEX_NONE)
	{
		return;
	}
	switch (Frame.Kind)
	{
	case EHKFrameKind::AttackStrike:
		if (AttackStrikePool.IsValidIndex(Idx)) { AttackStrikePool[Idx].bActive = false; }
		break;
	case EHKFrameKind::BatchDiscard:
		if (BatchDiscardPool.IsValidIndex(Idx)) { BatchDiscardPool[Idx].bActive = false; BatchDiscardPool[Idx].EntityCardIds.Reset(); }
		break;
	case EHKFrameKind::SequentialDiscard:
		if (SequentialDiscardPool.IsValidIndex(Idx)) { SequentialDiscardPool[Idx].bActive = false; SequentialDiscardPool[Idx].TokenToEntityId.Reset(); }
		break;
	case EHKFrameKind::AfterWindow:
		if (AfterWindowPool.IsValidIndex(Idx))
		{
			AfterWindowPool[Idx].bActive = false;
			AfterWindowPool[Idx].TokenToInstanceId.Reset();
			AfterWindowPool[Idx].Projections.Reset();
		}
		break;
	case EHKFrameKind::InheritAndHeal:
		if (InheritAndHealPool.IsValidIndex(Idx)) { InheritAndHealPool[Idx].bActive = false; InheritAndHealPool[Idx].DiscardedCardIds.Reset(); }
		break;
	case EHKFrameKind::Damage:
		if (DamagePool.IsValidIndex(Idx)) { DamagePool[Idx].bActive = false; }
		break;
	case EHKFrameKind::Dying:
		if (DyingPool.IsValidIndex(Idx)) { DyingPool[Idx].bActive = false; }
		break;
	case EHKFrameKind::SettlementCleanup:
		if (SettlementTestPool.IsValidIndex(Idx)) { SettlementTestPool[Idx].bActive = false; }
		break;
	case EHKFrameKind::LoopBudgetTest:
		if (LoopBudgetPool.IsValidIndex(Idx)) { LoopBudgetPool[Idx].bActive = false; }
		break;
	default:
		break;
	}
}

void FHKCombatKernel::ExecuteTerminalAbortClean(EHKBattleOutcome TerminalOutcome, const FString& Reason)
{
	Outcome = TerminalOutcome;
	OpenRequest.Reset();
	Budget.ReservedCount = 0;

	// B83 终局冻结最高优先：逆序弹空全栈，仅释放内部上下文与待消费结果，严禁派生任何新玩法或移动牌区。
	while (!FrameStack.IsEmpty())
	{
		FHKEventFrame Popped = FrameStack.Pop(EAllowShrinking::No);
		Popped.PendingChildResult.Reset();
		Popped.bAbortCleaned = true;
		ReleaseFrameContext(Popped);
	}

	AppendTrace(Budget.ActiveRootEventId, 0ULL, 0ULL, TEXT("Terminal"), INDEX_NONE, INDEX_NONE, static_cast<int32>(TerminalOutcome), Reason);
	AppendPublicLog(FString::Printf(TEXT("终局：%s"), *Reason));
}

void FHKCombatKernel::SealFault(EHKFaultCode Code, const FString& LastSourceKey, const FString& Reason)
{
	Outcome = EHKBattleOutcome::Faulted;
	FaultInfo.Code = Code;
	FaultInfo.BattleSeed = Rng.GetBattleSeed();
	FaultInfo.RootEventId = Budget.ActiveRootEventId;
	FaultInfo.ParentEventId = FrameStack.IsEmpty() ? 0ULL : FrameStack.Last().ParentEventId;
	FaultInfo.EventId = FrameStack.IsEmpty() ? 0ULL : FrameStack.Last().EventId;
	FaultInfo.FrameKind = FrameStack.IsEmpty() ? EHKFrameKind::None : FrameStack.Last().Kind;
	FaultInfo.FrameStep = FrameStack.IsEmpty() ? 0U : FrameStack.Last().Step;
	FaultInfo.BudgetUsed = Budget.UsedCount;
	FaultInfo.BudgetMax = Budget.MaxBudget;
	FaultInfo.LastSourceKey = LastSourceKey;
	FaultInfo.Reason = Reason;

	OpenRequest.Reset();
	Budget.ReservedCount = 0;
	while (!FrameStack.IsEmpty())
	{
		const FHKEventFrame Popped = FrameStack.Pop(EAllowShrinking::No);
		ReleaseFrameContext(Popped);
	}
	AppendTrace(FaultInfo.RootEventId, FaultInfo.ParentEventId, FaultInfo.EventId, TEXT("Faulted"), INDEX_NONE, INDEX_NONE, static_cast<int32>(Code), Reason);
}

uint64 FHKCombatKernel::IssueNextOpaqueToken()
{
	return NextOpaqueToken++;
}

uint64 FHKCombatKernel::IssueNextRequestSeq()
{
	return NextRequestSeq++;
}

bool FHKCombatKernel::TryGetFrameIdentity(uint64 EventId, uint64& OutRootId, uint64& OutParentId) const
{
	for (int32 i = FrameStack.Num() - 1; i >= 0; --i)
	{
		if (FrameStack[i].EventId == EventId)
		{
			OutRootId = FrameStack[i].RootEventId;
			OutParentId = FrameStack[i].ParentEventId;
			return true;
		}
	}
	OutRootId = Budget.ActiveRootEventId;
	OutParentId = 0ULL;
	return false;
}

void FHKCombatKernel::AppendTrace(
	uint64 RootEventId,
	uint64 ParentEventId,
	uint64 EventId,
	const FString& Tag,
	int32 ActorSeat,
	int32 TargetSeat,
	int32 Value,
	const FString& Detail)
{
	FHKTraceEntry& Entry = TraceLog.AddDefaulted_GetRef();
	Entry.Seq = NextTraceSeq++;
	Entry.RootEventId = RootEventId;
	Entry.ParentEventId = ParentEventId;
	Entry.EventId = EventId;
	Entry.Tag = Tag;
	Entry.ActorSeat = ActorSeat;
	Entry.TargetSeat = TargetSeat;
	Entry.Value = Value;
	Entry.Detail = Detail;
}

void FHKCombatKernel::AppendPublicLog(const FString& Line)
{
	PublicLogs.Add(Line);
}

bool FHKCombatKernel::CheckFactionWipeOutcome(EHKBattleOutcome& OutOutcome) const
{
	bool bAnyAllyAlive = false;
	bool bAnyEnemyAlive = false;
	for (const FHeroKillPlayerState& Player : Players)
	{
		if (Player.bAlive)
		{
			if (Player.Faction == EHeroKillBattleFaction::Ally) { bAnyAllyAlive = true; }
			else { bAnyEnemyAlive = true; }
		}
	}
	if (!bAnyAllyAlive)
	{
		OutOutcome = EHKBattleOutcome::EnemyWin;
		return true;
	}
	if (!bAnyEnemyAlive)
	{
		OutOutcome = EHKBattleOutcome::AllyWin;
		return true;
	}
	return false;
}

int32 FHKCombatKernel::AllocAttackStrikeContext(uint32& OutGen)
{
	for (int32 i = 0; i < AttackStrikePool.Num(); ++i)
	{
		if (!AttackStrikePool[i].bActive)
		{
			AttackStrikePool[i] = FAttackStrikeContext();
			AttackStrikePool[i].bActive = true;
			AttackStrikePool[i].Generation = NextContextGen++;
			OutGen = AttackStrikePool[i].Generation;
			return i;
		}
	}
	FAttackStrikeContext& NewCtx = AttackStrikePool.AddDefaulted_GetRef();
	NewCtx.bActive = true;
	NewCtx.Generation = NextContextGen++;
	OutGen = NewCtx.Generation;
	return AttackStrikePool.Num() - 1;
}

int32 FHKCombatKernel::AllocBatchDiscardContext(uint32& OutGen)
{
	for (int32 i = 0; i < BatchDiscardPool.Num(); ++i)
	{
		if (!BatchDiscardPool[i].bActive)
		{
			BatchDiscardPool[i] = FBatchDiscardContext();
			BatchDiscardPool[i].bActive = true;
			BatchDiscardPool[i].Generation = NextContextGen++;
			OutGen = BatchDiscardPool[i].Generation;
			return i;
		}
	}
	FBatchDiscardContext& NewCtx = BatchDiscardPool.AddDefaulted_GetRef();
	NewCtx.bActive = true;
	NewCtx.Generation = NextContextGen++;
	OutGen = NewCtx.Generation;
	return BatchDiscardPool.Num() - 1;
}

int32 FHKCombatKernel::AllocSequentialDiscardContext(uint32& OutGen)
{
	for (int32 i = 0; i < SequentialDiscardPool.Num(); ++i)
	{
		if (!SequentialDiscardPool[i].bActive)
		{
			SequentialDiscardPool[i] = FSequentialDiscardContext();
			SequentialDiscardPool[i].bActive = true;
			SequentialDiscardPool[i].Generation = NextContextGen++;
			OutGen = SequentialDiscardPool[i].Generation;
			return i;
		}
	}
	FSequentialDiscardContext& NewCtx = SequentialDiscardPool.AddDefaulted_GetRef();
	NewCtx.bActive = true;
	NewCtx.Generation = NextContextGen++;
	OutGen = NewCtx.Generation;
	return SequentialDiscardPool.Num() - 1;
}

int32 FHKCombatKernel::AllocAfterWindowContext(uint32& OutGen)
{
	for (int32 i = 0; i < AfterWindowPool.Num(); ++i)
	{
		if (!AfterWindowPool[i].bActive)
		{
			AfterWindowPool[i] = FAfterWindowContext();
			AfterWindowPool[i].bActive = true;
			AfterWindowPool[i].Generation = NextContextGen++;
			OutGen = AfterWindowPool[i].Generation;
			return i;
		}
	}
	FAfterWindowContext& NewCtx = AfterWindowPool.AddDefaulted_GetRef();
	NewCtx.bActive = true;
	NewCtx.Generation = NextContextGen++;
	OutGen = NewCtx.Generation;
	return AfterWindowPool.Num() - 1;
}

int32 FHKCombatKernel::AllocInheritAndHealContext(uint32& OutGen)
{
	for (int32 i = 0; i < InheritAndHealPool.Num(); ++i)
	{
		if (!InheritAndHealPool[i].bActive)
		{
			InheritAndHealPool[i] = FInheritAndHealContext();
			InheritAndHealPool[i].bActive = true;
			InheritAndHealPool[i].Generation = NextContextGen++;
			OutGen = InheritAndHealPool[i].Generation;
			return i;
		}
	}
	FInheritAndHealContext& NewCtx = InheritAndHealPool.AddDefaulted_GetRef();
	NewCtx.bActive = true;
	NewCtx.Generation = NextContextGen++;
	OutGen = NewCtx.Generation;
	return InheritAndHealPool.Num() - 1;
}

int32 FHKCombatKernel::AllocDamageContext(uint32& OutGen)
{
	for (int32 i = 0; i < DamagePool.Num(); ++i)
	{
		if (!DamagePool[i].bActive)
		{
			DamagePool[i] = FDamageContext();
			DamagePool[i].bActive = true;
			DamagePool[i].Generation = NextContextGen++;
			OutGen = DamagePool[i].Generation;
			return i;
		}
	}
	FDamageContext& NewCtx = DamagePool.AddDefaulted_GetRef();
	NewCtx.bActive = true;
	NewCtx.Generation = NextContextGen++;
	OutGen = NewCtx.Generation;
	return DamagePool.Num() - 1;
}

int32 FHKCombatKernel::AllocDyingContext(uint32& OutGen)
{
	for (int32 i = 0; i < DyingPool.Num(); ++i)
	{
		if (!DyingPool[i].bActive)
		{
			DyingPool[i] = FDyingContext();
			DyingPool[i].bActive = true;
			DyingPool[i].Generation = NextContextGen++;
			OutGen = DyingPool[i].Generation;
			return i;
		}
	}
	FDyingContext& NewCtx = DyingPool.AddDefaulted_GetRef();
	NewCtx.bActive = true;
	NewCtx.Generation = NextContextGen++;
	OutGen = NewCtx.Generation;
	return DyingPool.Num() - 1;
}

int32 FHKCombatKernel::AllocSettlementTestContext(uint32& OutGen)
{
	for (int32 i = 0; i < SettlementTestPool.Num(); ++i)
	{
		if (!SettlementTestPool[i].bActive)
		{
			SettlementTestPool[i] = FSettlementTestContext();
			SettlementTestPool[i].bActive = true;
			SettlementTestPool[i].Generation = NextContextGen++;
			OutGen = SettlementTestPool[i].Generation;
			return i;
		}
	}
	FSettlementTestContext& NewCtx = SettlementTestPool.AddDefaulted_GetRef();
	NewCtx.bActive = true;
	NewCtx.Generation = NextContextGen++;
	OutGen = NewCtx.Generation;
	return SettlementTestPool.Num() - 1;
}

int32 FHKCombatKernel::AllocLoopBudgetContext(uint32& OutGen)
{
	for (int32 i = 0; i < LoopBudgetPool.Num(); ++i)
	{
		if (!LoopBudgetPool[i].bActive)
		{
			LoopBudgetPool[i] = FLoopBudgetContext();
			LoopBudgetPool[i].bActive = true;
			LoopBudgetPool[i].Generation = NextContextGen++;
			OutGen = LoopBudgetPool[i].Generation;
			return i;
		}
	}
	FLoopBudgetContext& NewCtx = LoopBudgetPool.AddDefaulted_GetRef();
	NewCtx.bActive = true;
	NewCtx.Generation = NextContextGen++;
	OutGen = NewCtx.Generation;
	return LoopBudgetPool.Num() - 1;
}
