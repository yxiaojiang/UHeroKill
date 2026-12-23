// 版权与工程归属：HeroKill
// 职责：实现 FHKCombatKernel 生命伤害写入前预算预留、B81/B83 濒死多轮救援与终局截断、结算收尾（ExitClean/N2 中止）与 256 预算测试帧。
// 依赖：HKCombatKernel.h 与 UE Core。仅纯整数运算，复用真实 CardZoneManager / PlayerState。
// 生命周期边界：所有帧逻辑仅通过下标访问 FrameStack，禁止跨压栈持有帧引用。

#include "Kernel/HKCombatKernel.h"

namespace
{
	bool ConsumeExpectedChildResultInVitality(FHKEventFrame& Frame)
	{
		if (!Frame.PendingChildResult.bValid)
		{
			return true;
		}
		if (Frame.ExpectedChildEventId != 0ULL && Frame.PendingChildResult.ChildEventId != Frame.ExpectedChildEventId)
		{
			return false;
		}
		Frame.PendingChildResult.Reset();
		Frame.ExpectedChildEventId = 0ULL;
		return true;
	}
}

EHKStepOutcome FHKCombatKernel::StepDamage(int32 FrameIndex)
{
	if (!ConsumeExpectedChildResultInVitality(FrameStack[FrameIndex]))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("Damage"), TEXT("子帧结果事件号与父帧期望不匹配。"));
		return EHKStepOutcome::Faulted;
	}

	const uint64 FrameRootId = FrameStack[FrameIndex].RootEventId;
	const uint64 FrameParentId = FrameStack[FrameIndex].ParentEventId;
	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	const int32 PoolIdx = FrameStack[FrameIndex].ContextPoolIndex;
	const uint16 CurStep = FrameStack[FrameIndex].Step;

	if (CurStep == 0U)
	{
		const int32 SourceSeat = DamagePool[PoolIdx].SourceSeat;
		const int32 TargetSeat = DamagePool[PoolIdx].TargetSeat;
		const int32 Amount = DamagePool[PoolIdx].Amount;
		FHeroKillPlayerState& Target = Players[TargetSeat];
		if (!Target.bAlive)
		{
			return EHKStepOutcome::Completed;
		}
		const int32 NewHp = Target.CurrentHp - Amount;

		// 生命写点写入前预留必需承载帧（濒死或伤后窗）：预算不足时在扣血前原子拒绝，绝不部分提交。
		FString BudgetErr;
		if (!TryReserveBudget(1, BudgetErr))
		{
			SealFault(EHKFaultCode::BudgetExceeded, NewHp <= 0 ? TEXT("DamageDying") : TEXT("AfterDamage"), BudgetErr);
			return EHKStepOutcome::Faulted;
		}

		Target.ApplyResolutionHp(NewHp, true);
		DamagePool[PoolIdx].bHpCommitted = true;
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("DamageCommitted"), SourceSeat, TargetSeat, NewHp, TEXT(""));
		AppendPublicLog(FString::Printf(TEXT("座位 %d 受到 %d 点伤害"), TargetSeat, Amount));

		if (NewHp <= 0)
		{
			FrameStack[FrameIndex].Step = 1U;
			uint32 DyingGen = 0U;
			const int32 DyingIdx = AllocDyingContext(DyingGen);
			FDyingContext& DyingCtx = DyingPool[DyingIdx];
			DyingCtx.SourceSeat = SourceSeat;
			DyingCtx.DyingSeat = TargetSeat;
			DyingCtx.RescueRound = 1;
			DyingCtx.CursorOffset = 0;
			uint64 ChildId = 0ULL;
			if (!TryPushFrame(EHKFrameKind::Dying, FrameEventId, DyingIdx, DyingGen, true, ChildId))
			{
				return EHKStepOutcome::Faulted;
			}
			FrameStack[FrameIndex].ExpectedChildEventId = ChildId;
			return EHKStepOutcome::PushedChild;
		}

		FrameStack[FrameIndex].Step = 2U;
		uint32 WinGen = 0U;
		const int32 WinIdx = AllocAfterWindowContext(WinGen);
		FAfterWindowContext& WinCtx = AfterWindowPool[WinIdx];
		FFactPayload& Payload = WinCtx.Projections.AddDefaulted_GetRef();
		Payload.FactEventId = FrameEventId;
		Payload.Moment = EHKTriggerMoment::AfterDamage;
		Payload.SubjectSeat = TargetSeat;
		Payload.ActorSeat = SourceSeat;
		Payload.NumericValue = Amount;
		uint64 WinId = 0ULL;
		if (!TryPushFrame(EHKFrameKind::AfterWindow, FrameEventId, WinIdx, WinGen, true, WinId))
		{
			return EHKStepOutcome::Faulted;
		}
		FrameStack[FrameIndex].ExpectedChildEventId = WinId;
		return EHKStepOutcome::PushedChild;
	}

	if (CurStep == 1U)
	{
		const int32 SourceSeat = DamagePool[PoolIdx].SourceSeat;
		const int32 TargetSeat = DamagePool[PoolIdx].TargetSeat;
		const int32 Amount = DamagePool[PoolIdx].Amount;
		const bool bPreReserved = DamagePool[PoolIdx].bAfterDamageReserved;
		DamagePool[PoolIdx].bAfterDamageReserved = false;
		FrameStack[FrameIndex].Step = 2U;
		if (Players[TargetSeat].bAlive)
		{
			if (!bPreReserved)
			{
				FString BudgetErr;
				if (!TryReserveBudget(1, BudgetErr))
				{
					SealFault(EHKFaultCode::BudgetExceeded, TEXT("AfterDamage"), BudgetErr);
					return EHKStepOutcome::Faulted;
				}
			}
			uint32 WinGen = 0U;
			const int32 WinIdx = AllocAfterWindowContext(WinGen);
			FAfterWindowContext& WinCtx = AfterWindowPool[WinIdx];
			FFactPayload& Payload = WinCtx.Projections.AddDefaulted_GetRef();
			Payload.FactEventId = FrameEventId;
			Payload.Moment = EHKTriggerMoment::AfterDamage;
			Payload.SubjectSeat = TargetSeat;
			Payload.ActorSeat = SourceSeat;
			Payload.NumericValue = Amount;
			uint64 WinId = 0ULL;
			if (!TryPushFrame(EHKFrameKind::AfterWindow, FrameEventId, WinIdx, WinGen, true, WinId))
			{
				return EHKStepOutcome::Faulted;
			}
			FrameStack[FrameIndex].ExpectedChildEventId = WinId;
			return EHKStepOutcome::PushedChild;
		}
		if (bPreReserved)
		{
			ReleaseBudgetReservation(1);
		}
		return EHKStepOutcome::Progressed;
	}

	return EHKStepOutcome::Completed;
}

EHKStepOutcome FHKCombatKernel::StepDying(int32 FrameIndex)
{
	if (!ConsumeExpectedChildResultInVitality(FrameStack[FrameIndex]))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("Dying"), TEXT("子帧结果事件号与父帧期望不匹配。"));
		return EHKStepOutcome::Faulted;
	}

	const uint64 FrameRootId = FrameStack[FrameIndex].RootEventId;
	const uint64 FrameParentId = FrameStack[FrameIndex].ParentEventId;
	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	FDyingContext& Ctx = DyingPool[FrameStack[FrameIndex].ContextPoolIndex];
	FHeroKillPlayerState& DyingPlayer = Players[Ctx.DyingSeat];

	if (DyingPlayer.CurrentHp >= 1)
	{
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("DyingRescued"), Ctx.DyingSeat, Ctx.DyingSeat, DyingPlayer.CurrentHp, FString::Printf(TEXT("Round%d"), Ctx.RescueRound));
		AppendPublicLog(FString::Printf(TEXT("座位 %d 濒死脱险"), Ctx.DyingSeat));
		return EHKStepOutcome::Completed;
	}

	const int32 SeatCount = Players.Num();
	while (Ctx.CursorOffset < SeatCount)
	{
		const int32 SaverSeat = (TurnOwnerSeat + Ctx.CursorOffset) % SeatCount;
		++Ctx.CursorOffset;
		const FHeroKillPlayerState& Saver = Players[SaverSeat];
		if (!Saver.bAlive || Saver.Faction != DyingPlayer.Faction)
		{
			continue;
		}

		Ctx.bWaitingRescue = true;
		Ctx.WaitingSaverSeat = SaverSeat;
		OpenRequest.Reset();
		OpenRequest.bOpen = true;
		OpenRequest.BattleId = BattleId;
		OpenRequest.RequestSeq = IssueNextRequestSeq();
		OpenRequest.ResponderSeat = SaverSeat;
		OpenRequest.SourceEventId = FrameEventId;
		OpenRequest.SourceFrameKind = EHKFrameKind::Dying;
		OpenRequest.Kind = EHKRequestKind::DyingRescue;
		OpenRequest.bCanDecline = true;
		OpenRequest.PromptKey = FString::Printf(TEXT("Rescue_R%d"), Ctx.RescueRound);
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("AskRescue"), SaverSeat, Ctx.DyingSeat, Ctx.RescueRound, OpenRequest.PromptKey);
		return EHKStepOutcome::WaitingInput;
	}

	if (Ctx.bAnyRecoverThisRound && DyingPlayer.CurrentHp <= 0)
	{
		++Ctx.RescueRound;
		Ctx.CursorOffset = 0;
		Ctx.bAnyRecoverThisRound = false;
		++FrameStack[FrameIndex].Step;
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("RescueNewRound"), TurnOwnerSeat, Ctx.DyingSeat, Ctx.RescueRound, TEXT(""));
		return EHKStepOutcome::Progressed;
	}

	DyingPlayer.bAlive = false;
	AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("PlayerDied"), Ctx.SourceSeat, Ctx.DyingSeat, 0, DyingPlayer.bIsHuman ? TEXT("Human") : TEXT("AI"));

	if (DyingPlayer.bIsHuman)
	{
		ExecuteTerminalAbortClean(EHKBattleOutcome::EnemyWin, TEXT("HumanSeatDied"));
		return EHKStepOutcome::Terminal;
	}

	EHKBattleOutcome WipeOutcome = EHKBattleOutcome::InProgress;
	if (CheckFactionWipeOutcome(WipeOutcome))
	{
		ExecuteTerminalAbortClean(WipeOutcome, TEXT("FactionWiped"));
		return EHKStepOutcome::Terminal;
	}

	return EHKStepOutcome::Completed;
}

EHKStepOutcome FHKCombatKernel::StepSettlementTest(int32 FrameIndex)
{
	if (!ConsumeExpectedChildResultInVitality(FrameStack[FrameIndex]))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("SettlementCleanup"), TEXT("子帧结果事件号与父帧期望不匹配。"));
		return EHKStepOutcome::Faulted;
	}

	const uint64 FrameRootId = FrameStack[FrameIndex].RootEventId;
	const uint64 FrameParentId = FrameStack[FrameIndex].ParentEventId;
	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	const int32 PoolIdx = FrameStack[FrameIndex].ContextPoolIndex;
	const uint16 CurStep = FrameStack[FrameIndex].Step;

	if (CurStep == 0U)
	{
		FrameStack[FrameIndex].Step = 1U;
		if (SettlementTestPool[PoolIdx].bAbortNonTerminal)
		{
			const int32 ActorSeat = SettlementTestPool[PoolIdx].ActorSeat;
			const TArray<int32> OwnedCards = Zones.GetSettlementCardsByEvent(FrameEventId);
			if (!OwnedCards.IsEmpty())
			{
				FHeroKillCardMoveBatchRequest Batch;
				Batch.BatchEventId = FrameEventId;
				Batch.ReasonTag = TEXT("NonTerminalAbortCleanup");
				for (int32 CardId : OwnedCards)
				{
					const FHeroKillEntityCard* Entity = Zones.FindEntityCard(CardId);
					if (Entity != nullptr)
					{
						FHeroKillCardMoveItem& Item = Batch.Items.AddDefaulted_GetRef();
						Item.EntityCardId = CardId;
						Item.FromLocation = Entity->Location;
						Item.ToLocation.Zone = EHeroKillCardZone::DiscardPile;
						Item.ToLocation.OwnerSeat = INDEX_NONE;
					}
				}
				FString Err;
				bool bPushed = false;
				uint64 ChildId = 0ULL;
				// N2 非终局中止仅经受控写点收回归属底牌，严禁派生新玩法窗。
				if (!TryCommitCardMoveAndEmitFacts(Batch, ActorSeat, ActorSeat, FrameEventId, EHeroKillCardZone::DiscardPile, false, Err, bPushed, ChildId))
				{
					return EHKStepOutcome::Faulted;
				}
				AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("NonTerminalCleanupCards"), ActorSeat, INDEX_NONE, OwnedCards.Num(), TEXT(""));
			}
			return EHKStepOutcome::Aborted;
		}
		return EHKStepOutcome::Completed;
	}
	return EHKStepOutcome::Completed;
}

EHKStepOutcome FHKCombatKernel::StepLoopBudgetTest(int32 FrameIndex)
{
	if (!ConsumeExpectedChildResultInVitality(FrameStack[FrameIndex]))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("LoopBudgetTest"), TEXT("子帧结果事件号与父帧期望不匹配。"));
		return EHKStepOutcome::Faulted;
	}

	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	const int32 PoolIdx = FrameStack[FrameIndex].ContextPoolIndex;
	if (LoopBudgetPool[PoolIdx].RemainingSteps <= 0)
	{
		return EHKStepOutcome::Completed;
	}

	FString BudgetErr;
	if (!TryReserveBudget(1, BudgetErr))
	{
		SealFault(EHKFaultCode::BudgetExceeded, TEXT("LoopBudgetTest"), BudgetErr);
		return EHKStepOutcome::Faulted;
	}

	--LoopBudgetPool[PoolIdx].RemainingSteps;
	const int32 ActorSeat = LoopBudgetPool[PoolIdx].ActorSeat;
	const int32 RemSteps = LoopBudgetPool[PoolIdx].RemainingSteps;
	++FrameStack[FrameIndex].Step;

	uint32 WinGen = 0U;
	const int32 WinIdx = AllocAfterWindowContext(WinGen);
	FAfterWindowContext& WinCtx = AfterWindowPool[WinIdx];
	FFactPayload& Payload = WinCtx.Projections.AddDefaulted_GetRef();
	Payload.FactEventId = FrameEventId;
	Payload.Moment = EHKTriggerMoment::LoopFact;
	Payload.SubjectSeat = ActorSeat;
	Payload.ActorSeat = ActorSeat;
	Payload.NumericValue = RemSteps;
	uint64 WinId = 0ULL;
	if (!TryPushFrame(EHKFrameKind::AfterWindow, FrameEventId, WinIdx, WinGen, true, WinId))
	{
		return EHKStepOutcome::Faulted;
	}
	FrameStack[FrameIndex].ExpectedChildEventId = WinId;
	return EHKStepOutcome::PushedChild;
}

EHKStepOutcome FHKCombatKernel::TryRunExitClean(int32 FrameIndex)
{
	if (FrameStack[FrameIndex].Kind != EHKFrameKind::SettlementCleanup)
	{
		return EHKStepOutcome::Completed;
	}
	const uint64 FrameRootId = FrameStack[FrameIndex].RootEventId;
	const uint64 FrameParentId = FrameStack[FrameIndex].ParentEventId;
	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	const int32 PoolIdx = FrameStack[FrameIndex].ContextPoolIndex;

	if (SettlementTestPool[PoolIdx].bCleanupDispatched)
	{
		return EHKStepOutcome::Completed;
	}
	SettlementTestPool[PoolIdx].bCleanupDispatched = true;
	const int32 ActorSeat = SettlementTestPool[PoolIdx].ActorSeat;

	const TArray<int32> OwnedCards = Zones.GetSettlementCardsByEvent(FrameEventId);
	if (OwnedCards.IsEmpty())
	{
		return EHKStepOutcome::Completed;
	}

	FHeroKillCardMoveBatchRequest Batch;
	Batch.BatchEventId = FrameEventId;
	Batch.ReasonTag = TEXT("NormalExitCleanup");
	for (int32 CardId : OwnedCards)
	{
		const FHeroKillEntityCard* Entity = Zones.FindEntityCard(CardId);
		if (Entity != nullptr)
		{
			FHeroKillCardMoveItem& Item = Batch.Items.AddDefaulted_GetRef();
			Item.EntityCardId = CardId;
			Item.FromLocation = Entity->Location;
			Item.ToLocation.Zone = EHeroKillCardZone::DiscardPile;
			Item.ToLocation.OwnerSeat = INDEX_NONE;
		}
	}
	FString Err;
	bool bPushedChild = false;
	uint64 ChildId = 0ULL;
	if (!TryCommitCardMoveAndEmitFacts(Batch, ActorSeat, ActorSeat, FrameEventId, EHeroKillCardZone::DiscardPile, true, Err, bPushedChild, ChildId))
	{
		return EHKStepOutcome::Faulted;
	}
	if (bPushedChild)
	{
		FrameStack[FrameIndex].ExpectedChildEventId = ChildId;
	}
	AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("ExitCleanMoved"), ActorSeat, INDEX_NONE, OwnedCards.Num(), TEXT(""));
	return bPushedChild ? EHKStepOutcome::PushedChild : EHKStepOutcome::Completed;
}
