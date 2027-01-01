// 版权与工程归属：HeroKill
// 职责：处理锦囊逐项结算及应答，依赖战斗内核帧与牌区，随锦囊帧结清。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

int32 FHKBattleFlowKernel::ComputeDuelRequiredSlash(int32 OpponentSeat) const
{
	return GetProfile(OpponentSeat).bHasDuelDoubleSlash ? 2 : 1;
}

bool FHKBattleFlowKernel::IsInAttackRange(int32 Holder, int32 Victim, const TSet<int32>& Excluded) const
{
	int32 Range = 1;
	bool bUnlimited = false;
	int32 Quota = 0;
	FHKPrecheckService::QueryAttackRangeAndStrikeQuota(Zones, EquipRulesByCardId, Holder, Excluded, 1, 0, Range, bUnlimited, Quota);
	const int32 Distance = FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, EquipRulesByCardId, Holder, Victim, Excluded,
		GetAura(Holder, Excluded).Offensive + GetAura(Victim, Excluded).Defensive);
	return Distance > 0 && Distance <= FMath::Max(1, Range + GetAura(Holder, Excluded).Range);
}

bool FHKBattleFlowKernel::IsCollateralStillValid(const FTrickContext& Ctx) const
{
	return IsSeatAlive(Ctx.Input.ActorSeat) && IsSeatAlive(Ctx.CollateralTargetSeat) && IsSeatAlive(Ctx.CollateralVictimSeat)
		&& Zones.GetEquipmentCardInSlot(Ctx.CollateralTargetSeat, EHeroKillEquipmentSlot::Weapon) == Ctx.CollateralWeaponId;
}

bool FHKBattleFlowKernel::FinishCollateral(FTrickContext& Ctx, int32 FrameIdx, bool bYield, FString& OutError)
{
	const uint64 EventId = FrameStack[FrameIdx].EventId;
	if (Ctx.bWaitingDecision)
	{
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingDecision = false;
	}
	++Ctx.CurrentTargetIdx;
	FrameStack[FrameIdx].Step = 0U;
	if (!bYield || !IsCollateralStillValid(Ctx)) return true;

	FHKCardMoveWriteInput Move;
	Move.BattleId = BattleId;
	Move.RootEventId = CurrentRootEventId;
	Move.ParentEventId = EventId;
	Move.EventId = NextEventId++;
	Move.BusinessBatchId = NextBatchId++;
	Move.CommitSeq = NextCommitSeq++;
	Move.ActorSeat = Ctx.Input.ActorSeat;
	Move.TurnOwnerSeat = TurnOwnerSeat;
	Move.Reason = EHKCardMoveReason::StealTake;
	Move.ReasonTag = TEXT("CollateralTakeWeapon");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = Ctx.CollateralWeaponId;
	Item.FromLocation = FHeroKillCardLocation::MakeEquipment(Ctx.CollateralTargetSeat, EHeroKillEquipmentSlot::Weapon);
	Item.ToLocation = FHeroKillCardLocation::MakeHand(Ctx.Input.ActorSeat);
	Move.BatchRequest.Items.Add(Item);
	FHKCardMoveWriteResult Result;
	if (CommitCardMove(MoveTemp(Move), true, Result, OutError)) return true;
	if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("CollateralTakeWeapon"), OutError);
	return false;
}

const TArray<int32>& FHKBattleFlowKernel::GetActiveHarvestPool() const
{
	// 从帧栈顶向下取最近仍公开且未关闭的五谷帧，确保嵌套普通/五谷锦囊退出后自动恢复父池。
	for (int32 i = FrameStack.Num() - 1; i >= 0; --i)
	{
		if (FrameStack[i].Kind != EHKFlowFrameKind::TrickResolve) continue;
		const FTrickContext* TC = Pools.Trick.Find(FrameStack[i].PoolIndex, FrameStack[i].PoolGeneration);
		if (TC && TC->Input.Kind == EHKTrickKind::Harvest && TC->bHarvestRevealed && !TC->bHarvestClosed)
		{
			return TC->HarvestPoolCardIds;
		}
	}
	static const TArray<int32> Empty;
	return Empty;
}

EHKStepOutcome FHKBattleFlowKernel::StepTrickFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FTrickContext* Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepTrickFrame"), TEXT("锦囊帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}

	if (FrameStack[FrameIdx].bHasChildResult)
	{
		const int32 ChildVal = FrameStack[FrameIdx].ChildNumericValue;
		FrameStack[FrameIdx].bHasChildResult = false;
		if (Ctx->bWaitingNullify)
		{
			Ctx->bWaitingNullify = false;
			Ctx->bCurrentTargetNegated = (ChildVal != 0);
			if (Ctx->bCurrentTargetNegated)
			{
				++Ctx->CurrentTargetIdx;
			}
			else
			{
				FrameStack[FrameIdx].Step = 1U;
			}
		}
		else if (Ctx->bWaitingSubFrame)
		{
			Ctx->bWaitingSubFrame = false;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
		}
	}

	if (Ctx->PendingDraw.bActive)
	{
		FString DrawErr;
		if (!ContinueSuspendableDraw(Ctx->PendingDraw, false, DrawErr))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	if (Ctx->PendingDraw.bHasReceipt)
	{
		// 仅在 D04 与后窗整棵子树结清交回执后才推进目标游标，确保不重复开无懈。
		Ctx->PendingDraw.Reset();
		++Ctx->CurrentTargetIdx;
		FrameStack[FrameIdx].Step = 0U;
	}

	const bool bGroupAttack = Ctx->Input.Kind == EHKTrickKind::GroupSavage || Ctx->Input.Kind == EHKTrickKind::GroupArrows;
	auto PublishTarget = [&](EHKAtomicMoment Moment, int32 Seat, uint64 ItemId)
	{
		FHKFactParticipants P;
		P.ActorSeat = P.OriginalSourceSeat = Ctx->Input.ActorSeat;
		P.AffectedSeat = Seat;
		P.TargetItemId = ItemId;
		P.ResponderSeat = Moment == EHKAtomicMoment::N07 ? Seat : INDEX_NONE;
		FString Error;
		const int32 Index = static_cast<int32>(ItemId) - 1;
		const int32 Draw = Ctx->TargetDrawCounts.IsValidIndex(Index) ? Ctx->TargetDrawCounts[Index] : 0;
		if (!PublishSingleFact(Moment, ItemId ? EHKUnitKind::PerTargetItem : EHKUnitKind::PerCard,
			ItemId ? ItemId : FrameEventId, P, Draw ? Draw : Ctx->DerivedAmount, Ctx->ResolvedEffectiveCardId,
			FrameStack[FrameIdx].ParentEventId, FrameEventId, 0, true, true, Error))
			return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		return EHKStepOutcome::Completed;
	};
	while (Ctx->RewrittenTargets.IsValidIndex(Ctx->RewriteCursor))
	{
		const auto& Rewrite = Ctx->RewrittenTargets[Ctx->RewriteCursor++];
		FHKFactParticipants P;
		P.ActorSeat = Ctx->Input.ActorSeat;
		P.AffectedSeat = Rewrite.Key;
		P.FinalDamagedSeat = Rewrite.Value;
		P.TargetItemId = Ctx->RewriteCursor;
		FString Error;
		if (!PublishSingleFact(EHKAtomicMoment::N15, EHKUnitKind::PerTargetItem, P.TargetItemId, P, 1,
			Ctx->ResolvedEffectiveCardId, FrameStack[FrameIdx].ParentEventId, FrameEventId, 0, true, true, Error))
			return EHKStepOutcome::Faulted;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
	}
	if (FrameStack[FrameIdx].Step == 2U)
	{
		FrameStack[FrameIdx].Step = 3U;
		FHKFactParticipants P;
		P.ActorSeat = P.OriginalSourceSeat = Ctx->DuelOtherSeat;
		P.AffectedSeat = P.ResponderSeat = Ctx->DuelTurnSeat;
		FString Error;
		if (!PublishSingleFact(EHKAtomicMoment::N09, EHKUnitKind::PerOpportunity, Ctx->DuelRound, P,
			Ctx->DuelProvidedSlash, Ctx->ResolvedEffectiveCardId, FrameStack[FrameIdx].ParentEventId,
			FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
	}
	if (FrameStack[FrameIdx].Step == 3U)
	{
		FHKDamageInput Dmg;
		Dmg.SourceSeat = Ctx->DuelOtherSeat;
		Dmg.TargetSeat = Ctx->DuelTurnSeat;
		Dmg.Category = EHKDamageCategory::Duel;
		Dmg.BaseAmount = 1;
		Dmg.BackingCardIds = Ctx->Input.BackingCardIds;
		Dmg.ParentEventId = FrameEventId;
		Ctx->DuelTurnSeat = INDEX_NONE;
		Ctx->bWaitingSubFrame = true;
		uint64 DamageEvent = 0;
		FString Error;
		if (!BeginDamageInternal(Dmg, true, DamageEvent, Error)) return EHKStepOutcome::Faulted;
		return EHKStepOutcome::PushedChild;
	}
	if (Ctx->Input.Kind == EHKTrickKind::Harvest && !Ctx->bHarvestPoolDrawn)
	{
		// 前序用牌子树（含被动妙计）结清后才按存活人数取池，避免提前摸走牌顶并防止未结清先公开。
		Ctx->bHarvestPoolDrawn = true;
		int32 AliveCount = 0;
		for (int32 S = 0; S < SeatCount; ++S)
		{
			if (IsSeatAlive(S)) ++AliveCount;
		}
		Ctx->HarvestOrderSeats.Reset();
		for (int32 S : Ctx->ResolvedTargets)
		{
			if (GetProfile(S).bHasHarvestPriority && !Ctx->HarvestOrderSeats.Contains(S)) Ctx->HarvestOrderSeats.Add(S);
		}
		for (int32 S : Ctx->ResolvedTargets)
		{
			if (!Ctx->HarvestOrderSeats.Contains(S)) Ctx->HarvestOrderSeats.Add(S);
		}
		Ctx->ResolvedTargets = Ctx->HarvestOrderSeats;
		if (AliveCount > 0)
		{
			FHKDrawWriteInput DrawIn;
			DrawIn.BattleId = BattleId;
			DrawIn.RootEventId = CurrentRootEventId;
			DrawIn.ParentEventId = FrameEventId;
			DrawIn.EventId = NextEventId++;
			DrawIn.BusinessBatchId = NextBatchId++;
			DrawIn.CommitSeq = NextCommitSeq++;
			DrawIn.ActorSeat = Ctx->Input.ActorSeat;
			DrawIn.BeneficiarySeat = INDEX_NONE;
			DrawIn.TurnOwnerSeat = TurnOwnerSeat;
			DrawIn.RequestedCount = AliveCount;
			DrawIn.Reason = EHKCardMoveReason::HarvestReveal;
			DrawIn.DestinationKind = EHKDrawDestinationKind::SettlementPublicPool;
			DrawIn.SettlementEventId = FrameEventId;
			DrawIn.ReasonTag = TEXT("HarvestPoolReveal");
			FHKCardMoveWriteResult DrawRes;
			FString DrawErr;
			if (!CommitDrawCards(MoveTemp(DrawIn), true, DrawRes, DrawErr))
			{
				return EHKStepOutcome::Faulted;
			}
			Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			Ctx->HarvestPoolCardIds = MoveTemp(DrawRes.DrawnEntityIds);
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		}
	}
	if (Ctx->Input.Kind == EHKTrickKind::Harvest && !Ctx->bHarvestRevealed)
	{
		Ctx->bHarvestRevealed = true;
		FHKFactParticipants P;
		P.ActorSeat = Ctx->Input.ActorSeat;
		FString Error;
		if (!PublishSingleFact(EHKAtomicMoment::N12, EHKUnitKind::PerCard, FrameEventId, P, Ctx->HarvestPoolCardIds.Num(),
			Ctx->ResolvedEffectiveCardId, FrameStack[FrameIdx].ParentEventId, FrameEventId, 0, true, true, Error))
			return EHKStepOutcome::Faulted;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
	}
	if (bGroupAttack && !Ctx->bGroupPowerPublished)
	{
		Ctx->bGroupPowerPublished = true;
		const auto Result = PublishTarget(EHKAtomicMoment::N05, INDEX_NONE, 0);
		if (Result != EHKStepOutcome::Completed) return Result;
	}
	if (!Ctx->bGroupProbEvaluated && bGroupAttack)
	{
		Ctx->bGroupProbEvaluated = true;
		if (!EvaluateCombatGroupTrickProb(*Ctx, FrameEventId))
		{
			return EHKStepOutcome::Faulted;
		}
	}
	if (bGroupAttack && !Ctx->bDeferredUseDispatched)
	{
		// 必要移牌 -> N05 锁威力 -> 统一投递提交时冻结的 C03/C07/C08 延迟窗。
		Ctx->bDeferredUseDispatched = true;
		TArray<FHKAtomicFactRecord> DeferredFacts = MoveTemp(Ctx->DeferredUseCardProjections);
		TArray<TArray<FHKCandidateEntry>> DeferredCands = MoveTemp(Ctx->DeferredUseCardCandidates);
		const bool bUseDeferredSlot = Ctx->bHasReservedDeferredC03;
		Ctx->bHasReservedDeferredC03 = false;
		if (DeferredFacts.Num() > 0)
		{
			FString DispErr;
			if (!PublishAndPushWindow(DeferredFacts, FrameEventId, true, DispErr, bUseDeferredSlot, &DeferredCands))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
		else if (bUseDeferredSlot)
		{
			ReleaseReservedBudgetSlots(1);
		}
	}

	while (true)
	{
		if (Ctx->TargetEndCursor < Ctx->CurrentTargetIdx && Ctx->TargetEndCursor < Ctx->TargetStartCursor)
		{
			const int32 Seat = Ctx->ResolvedTargets[Ctx->TargetEndCursor];
			if (Ctx->bCurrentTargetNegated)
			{
				Ctx->bCurrentTargetNegated = false;
				const auto Result = PublishTarget(EHKAtomicMoment::C12, Seat, Ctx->TargetEndCursor + 1);
				if (Result != EHKStepOutcome::Completed) return Result;
			}
			const auto Result = PublishTarget(EHKAtomicMoment::C11, Seat, ++Ctx->TargetEndCursor);
			if (Result != EHKStepOutcome::Completed) return Result;
		}
		if (Ctx->CurrentTargetIdx >= Ctx->ResolvedTargets.Num()) break;
		if (!IsSeatAlive(Ctx->Input.ActorSeat))
		{
			ExecutionLog.Add(FString::Printf(TEXT("TrickStoppedByActorDeathB76:Actor=%d:Remaining=%d"),
				Ctx->Input.ActorSeat, Ctx->ResolvedTargets.Num() - Ctx->CurrentTargetIdx));
			break;
		}
		const int32 TargetSeat = Ctx->ResolvedTargets[Ctx->CurrentTargetIdx];
		if (!IsSeatAlive(TargetSeat))
		{
			ExecutionLog.Add(FString::Printf(TEXT("TrickSkippedDeadTarget:Seat=%d"), TargetSeat));
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			continue;
		}

		if (Ctx->TargetStartCursor <= Ctx->CurrentTargetIdx)
		{
			Ctx->TargetStartCursor = Ctx->CurrentTargetIdx + 1;
			Ctx->TargetEndCursor = Ctx->CurrentTargetIdx;
			const auto Result = PublishTarget(EHKAtomicMoment::C10, TargetSeat, Ctx->TargetStartCursor);
			if (Result != EHKStepOutcome::Completed) return Result;
		}
		// 审查与无懈按目标项串行。恢复先重验存活，已审查的项目不再派发。
		if (Ctx->N01Cursor <= Ctx->CurrentTargetIdx)
		{
			Ctx->N01Cursor = Ctx->CurrentTargetIdx + 1;
			FHKFactParticipants NP;
			NP.ActorSeat = Ctx->Input.ActorSeat;
			NP.AffectedSeat = TargetSeat;
			NP.TargetItemId = static_cast<uint64>(Ctx->N01Cursor);
			FString Error;
			if (!PublishSingleFact(EHKAtomicMoment::N01, EHKUnitKind::PerTargetItem, NP.TargetItemId,
				NP, 1, Ctx->ResolvedEffectiveCardId, FrameStack[FrameIdx].ParentEventId, FrameEventId, 0ULL, true, true, Error))
				return EHKStepOutcome::Faulted;
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			continue;
		}

		if (FrameStack[FrameIdx].Step == 0U)
		{
			if (Ctx->bDerivedCanBeNullified)
			{
				const int32 ActorSeatVal = Ctx->Input.ActorSeat;
				const FString TargetCardVal = Ctx->ResolvedEffectiveCardId;
				const TArray<FString> AllowedNullifyVal = Ctx->Input.AllowedNullifyCardIds;
				const bool bAskEmptyHand = Ctx->bAskEmptyHand;
				Ctx->bWaitingNullify = true;

				int32 NIdx = INDEX_NONE;
				uint32 NGen = 0U;
				FNullifyContext& NCtx = Pools.Nullify.Acquire(NIdx, NGen);
				NCtx.OriginActorSeat = ActorSeatVal;
				NCtx.TargetSeat = TargetSeat;
				NCtx.TargetCardId = TargetCardVal;
				NCtx.AllowedNullifyCardIds = AllowedNullifyVal;
				NCtx.bAskEmptyHand = bAskEmptyHand;
				uint64 NEv = 0ULL;
				FString Err;
				if (!PushFrame(EHKFlowFrameKind::NullifyChain, FrameEventId, NIdx, NGen, true, NEv, Err))
				{
					return EHKStepOutcome::Faulted;
				}
				return EHKStepOutcome::PushedChild;
			}
			FrameStack[FrameIdx].Step = 1U;
		}

		if ((bGroupAttack || Ctx->Input.Kind == EHKTrickKind::PeachGarden) && Ctx->N06Cursor <= Ctx->CurrentTargetIdx)
		{
			Ctx->N06Cursor = Ctx->CurrentTargetIdx + 1;
			const auto Result = PublishTarget(EHKAtomicMoment::N06, TargetSeat, Ctx->N06Cursor);
			if (Result != EHKStepOutcome::Completed) return Result;
			continue;
		}
		if (bGroupAttack && Ctx->N07Cursor <= Ctx->CurrentTargetIdx)
		{
			Ctx->N07Cursor = Ctx->CurrentTargetIdx + 1;
			const auto Result = PublishTarget(EHKAtomicMoment::N07, TargetSeat, Ctx->N07Cursor);
			if (Result != EHKStepOutcome::Completed) return Result;
			continue;
		}
		const int32 Draw = Ctx->TargetDrawCounts.IsValidIndex(Ctx->CurrentTargetIdx) ? Ctx->TargetDrawCounts[Ctx->CurrentTargetIdx] : 0;
		if (Ctx->Input.Kind == EHKTrickKind::NormalDraw || Draw > 0)
		{
			// 保持 CurrentTargetIdx 未递增且 Step=1，防止 D04 恢复后重开无懈或跳目标。
			FrameStack[FrameIdx].Step = 1U;
			FHKDrawWriteInput DIn;
			DIn.ParentEventId = FrameEventId;
			DIn.ActorSeat = Ctx->Input.ActorSeat; DIn.BeneficiarySeat = TargetSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
			DIn.RequestedCount = Draw ? Draw : Ctx->DerivedAmount;
			DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = Ctx->ResolvedEffectiveCardId;
			FString Err;
			if (!BeginSuspendableDraw(Ctx->PendingDraw, MoveTemp(DIn), true, FrameEventId, EHKFlowFrameKind::TrickResolve, PoolIdx, PoolGen, Err, false))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			if (Ctx->PendingDraw.bHasReceipt)
			{
				Ctx->PendingDraw.Reset();
				++Ctx->CurrentTargetIdx;
				FrameStack[FrameIdx].Step = 0U;
			}
			continue;
		}

		if (Ctx->Input.Kind == EHKTrickKind::NormalDamage)
		{
			Ctx->bWaitingSubFrame = true;
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Ctx->Input.ActorSeat; Dmg.TargetSeat = TargetSeat;
			Dmg.Category = EHKDamageCategory::GroupTrick;
			Dmg.BaseAmount = Ctx->DerivedAmount;
			Dmg.BackingCardIds = Ctx->Input.BackingCardIds;
			Dmg.ParentEventId = FrameEventId;
			uint64 DmgEv = 0ULL; FString Err;
			if (!BeginDamageInternal(Dmg, true, DmgEv, Err)) return EHKStepOutcome::Faulted;
			return EHKStepOutcome::PushedChild;
		}

		if (Ctx->Input.Kind == EHKTrickKind::NormalDiscardOrSteal)
		{
			const int32 ActorSeatVal = Ctx->Input.ActorSeat;
			const int32 DerivedAmtVal = Ctx->DerivedAmount;
			const bool bStealVal = Ctx->bDerivedStealToActor;
			Ctx->bWaitingSubFrame = true;

			int32 SDIdx = INDEX_NONE;
			uint32 SDGen = 0U;
			FSeqDiscardContext& SD = Pools.SeqDiscard.Acquire(SDIdx, SDGen);
			SD.ActorSeat = ActorSeatVal;
			SD.TargetSeat = TargetSeat;
			SD.MaxCount = DerivedAmtVal;
			SD.bStealToActor = bStealVal;
			uint64 SDEv = 0ULL;
			FString Err;
			if (!PushFrame(EHKFlowFrameKind::SequentialDiscard, FrameEventId, SDIdx, SDGen, true, SDEv, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			return EHKStepOutcome::PushedChild;
		}

		if (Ctx->Input.Kind == EHKTrickKind::PeachGarden)
		{
			const int32 DerivedAmtVal = Ctx->DerivedAmount;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			int32 Actual = 0; FString IgnoredErr;
			ExecuteRecoverHpInCurrentRoot(TargetSeat, DerivedAmtVal, TEXT("PeachGarden"), FrameEventId, Actual, IgnoredErr);
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			continue;
		}

		if (Ctx->Input.Kind == EHKTrickKind::Duel)
		{
			if (Ctx->DuelTurnSeat == INDEX_NONE)
			{
				Ctx->DuelRound = 1;
				Ctx->DuelTurnSeat = TargetSeat;
				Ctx->DuelOtherSeat = Ctx->Input.ActorSeat;
				Ctx->DuelRequiredSlash = ComputeDuelRequiredSlash(Ctx->DuelOtherSeat);
				Ctx->DuelProvidedSlash = 0;
			}
			if (Ctx->PublishedDuelRound < Ctx->DuelRound)
			{
				Ctx->PublishedDuelRound = Ctx->DuelRound;
				FHKFactParticipants P;
				P.ActorSeat = Ctx->DuelOtherSeat;
				P.ResponderSeat = P.AffectedSeat = Ctx->DuelTurnSeat;
				FString Error;
				if (!PublishSingleFact(EHKAtomicMoment::N08, EHKUnitKind::PerOpportunity, Ctx->DuelRound, P,
					Ctx->DuelRequiredSlash, Ctx->ResolvedEffectiveCardId, FrameStack[FrameIdx].ParentEventId,
					FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
				if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
				continue;
			}
			Ctx->bWaitingDecision = true;
			return OpenResponseRequest(FrameEventId, Ctx->DuelTurnSeat, EHKFlowRequestKind::DuelResponseSlash, TEXT("DuelSlash"));
		}

		if (Ctx->Input.Kind == EHKTrickKind::Collateral)
		{
			if (!Ctx->bCollateralAsked)
			{
				Ctx->bCollateralAsked = true;
				const auto Result = PublishTarget(EHKAtomicMoment::N10, TargetSeat, Ctx->CurrentTargetIdx + 1);
				if (Result != EHKStepOutcome::Completed) return Result;
				continue;
			}
			const bool bValid = IsCollateralStillValid(*Ctx);
			// 省问只看公开状态，暗手牌是否能出杀必须由持刀者自行应答。
			if (!bValid || GetProfile(TargetSeat).bStrikeForbidden || !IsInAttackRange(TargetSeat, Ctx->CollateralVictimSeat, {}))
			{
				FString Error;
				if (!FinishCollateral(*Ctx, FrameIdx, bValid, Error)) return EHKStepOutcome::Faulted;
				if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
				continue;
			}
			Ctx->bWaitingDecision = true;
			return OpenResponseRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::CollateralStrikeOrYield, TEXT("CollateralChoice"));
		}

		if (Ctx->Input.Kind == EHKTrickKind::GroupSavage || Ctx->Input.Kind == EHKTrickKind::GroupArrows)
		{
			Ctx->bWaitingDecision = true;
			return OpenResponseRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::GroupTrickRespond, Ctx->Input.Kind == EHKTrickKind::GroupSavage ? TEXT("SavageRespondSlash") : TEXT("ArrowsRespondDodge"));
		}

		if (Ctx->Input.Kind == EHKTrickKind::Harvest)
		{
			if (Ctx->HarvestPoolCardIds.Num() == 0)
			{
				++Ctx->CurrentTargetIdx;
				FrameStack[FrameIdx].Step = 0U;
				continue;
			}
			if (Ctx->HarvestPickCursor <= Ctx->CurrentTargetIdx)
			{
				Ctx->HarvestPickCursor = Ctx->CurrentTargetIdx + 1;
				const auto Result = PublishTarget(EHKAtomicMoment::N13, TargetSeat, Ctx->HarvestPickCursor);
				if (Result != EHKStepOutcome::Completed) return Result;
				continue;
			}
			TArray<FHKRequestOption> Opts;
			for (int32 CId : Ctx->HarvestPoolCardIds)
			{
				FHKRequestOption Opt;
				Opt.OpaqueToken = RequestState.NextOpaqueToken++;
				Opt.bPublicCard = true;
				Opt.PublicEntityCardId = CId;
				Opt.PublicLabel = FString::Printf(TEXT("HarvestCard=%d"), CId);
				Opts.Add(Opt);
			}
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::HarvestPickCard, false, TEXT("HarvestPick"), MoveTemp(Opts));
			return EHKStepOutcome::WaitingInput;
		}

		++Ctx->CurrentTargetIdx;
		FrameStack[FrameIdx].Step = 0U;
	}

	Ctx->HarvestPoolCardIds.Reset();
	if (!FrameStack[FrameIdx].bExitCleaned)
	{
		FrameStack[FrameIdx].bExitCleaned = true;
		const int32 ActorSeatVal = Ctx->Input.ActorSeat;
		FString IgnoredErr;
		if (!RecycleSettlementCardsForEvent(FrameEventId, ActorSeatVal, IgnoredErr, true))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
	}
	// 无懈全抵消也算结清。回收子树可能已令池扩容，重新取上下文。
	Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
	if (Ctx && Ctx->Input.Kind == EHKTrickKind::Harvest && !Ctx->bHarvestClosed)
	{
		Ctx->bHarvestClosed = true;
		const auto Result = PublishTarget(EHKAtomicMoment::N14, INDEX_NONE, 0);
		if (Result != EHKStepOutcome::Completed) return Result;
	}
	if (Ctx && Ctx->bCollateralAsked && !Ctx->bCollateralClosed)
	{
		Ctx->bCollateralClosed = true;
		const auto Result = PublishTarget(EHKAtomicMoment::N11, Ctx->CollateralTargetSeat, 1);
		if (Result != EHKStepOutcome::Completed) return Result;
	}
	if (Ctx && !Ctx->bCardClosed)
	{
		Ctx->bCardClosed = true;
		const auto Result = PublishTarget(EHKAtomicMoment::C13, INDEX_NONE, 0);
		if (Result != EHKStepOutcome::Completed) return Result;
	}
	if (Ctx && FrameStack[FrameIdx].ParentEventId == 0ULL && Ctx->Input.ActorSeat == TurnOwnerSeat
		&& (Ctx->Input.Kind == EHKTrickKind::GroupSavage || Ctx->Input.Kind == EHKTrickKind::GroupArrows || Ctx->Input.Kind == EHKTrickKind::NormalDraw))
	{
		LastSummary.LastSettledGroupCard = Ctx->ResolvedEffectiveCardId;
		LastSummary.LastGroupActor = TurnOwnerSeat;
		LastSummary.LastGroupTurn = TurnNumber;
	}
	return EHKStepOutcome::Completed;
}
