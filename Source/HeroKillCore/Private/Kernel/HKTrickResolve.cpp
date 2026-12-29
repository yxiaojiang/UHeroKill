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
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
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

EHKStepOutcome FHKBattleFlowKernel::StepTrickFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FTrickContext* Ctx = TrickPool.Find(PoolIdx, PoolGen);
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
			Ctx = TrickPool.Find(PoolIdx, PoolGen);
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
				Ctx->bWaitingNullify = true;

				int32 NIdx = INDEX_NONE;
				uint32 NGen = 0U;
				FNullifyContext& NCtx = NullifyPool.Acquire(NIdx, NGen);
				NCtx.OriginActorSeat = ActorSeatVal;
				NCtx.TargetSeat = TargetSeat;
				NCtx.TargetCardId = TargetCardVal;
				NCtx.AllowedNullifyCardIds = AllowedNullifyVal;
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
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			FHKDrawWriteInput DIn;
			DIn.BattleId = BattleId; DIn.RootEventId = CurrentRootEventId; DIn.ParentEventId = FrameEventId; DIn.EventId = NextEventId++;
			DIn.BusinessBatchId = NextBatchId++; DIn.CommitSeq = NextCommitSeq++;
			DIn.ActorSeat = Ctx->Input.ActorSeat; DIn.BeneficiarySeat = TargetSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
			DIn.RequestedCount = Draw ? Draw : Ctx->DerivedAmount;
			DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = Ctx->ResolvedEffectiveCardId;
			FHKCardMoveWriteResult Res;
			FString Err;
			if (!CommitDrawCards(MoveTemp(DIn), true, Res, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = TrickPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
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
			FSeqDiscardContext& SD = SeqDiscardPool.Acquire(SDIdx, SDGen);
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
			Ctx = TrickPool.Find(PoolIdx, PoolGen);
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
			return OpenResponseRequest(FrameEventId, Ctx->DuelTurnSeat, EHKFlowRequestKind::DuelResponseSlash, TEXT("DuelSlash"), {});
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
			return OpenResponseRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::CollateralStrikeOrYield, TEXT("CollateralChoice"), {});
		}

		if (Ctx->Input.Kind == EHKTrickKind::GroupSavage || Ctx->Input.Kind == EHKTrickKind::GroupArrows)
		{
			Ctx->bWaitingDecision = true;
			return OpenResponseRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::GroupTrickRespond, Ctx->Input.Kind == EHKTrickKind::GroupSavage ? TEXT("SavageRespondSlash") : TEXT("ArrowsRespondDodge"), {});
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
				Opt.OpaqueToken = NextOpaqueToken++;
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

	ActiveHarvestPool.Reset();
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
	Ctx = TrickPool.Find(PoolIdx, PoolGen);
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
		LastSettledGroupCard = Ctx->ResolvedEffectiveCardId;
		LastGroupActor = TurnOwnerSeat;
		LastGroupTurn = TurnNumber;
	}
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleTrickDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("锦囊帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FTrickContext* Ctx = TrickPool.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("锦囊帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::DuelResponseSlash)
	{
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			FrameStack[FrameIdx].Step = 2U;
			return true;
		}

		TArray<const FHeroKillEntityCard*> BackingCards;
		uint64 MatchedDuelAuthId = 0ULL;
		if (!TryCollectAuthorizedResponseBackingCards(
			Sub.ResponderSeat, Sub, EHKCardRole::Strike, EHKSourceAuthPurpose::StrikeResponse,
			TEXT("CARD_STRIKE"), false, BackingCards, MatchedDuelAuthId, OutError))
		{
			return false;
		}

		// 先构建并预演移牌与预算，确认移牌原子成功后再扣授权、清问并推进决斗计数（防失败半提交）。
		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId;
		MoveIn.BusinessBatchId = NextBatchId; MoveIn.CommitSeq = NextCommitSeq;
		MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::RespondCard; MoveIn.ReasonTag = TEXT("DuelSlash");
		FHKLogicalCardMeta SlashMeta;
		SlashMeta.LogicalCardId = MoveIn.EventId;
		SlashMeta.EffectiveCardId = TEXT("CARD_STRIKE");
		SlashMeta.SourceKey = Sub.ChosenActionKey;
		SlashMeta.bIsConversion = Sub.bUseVirtualConvert || (BackingCards.Num() > 1);
		for (const FHeroKillEntityCard* BCard : BackingCards)
		{
			SlashMeta.OrderedBackingCardIds.Add(BCard->EntityCardId);
			FHeroKillCardMoveItem It; It.EntityCardId = BCard->EntityCardId; It.FromLocation = BCard->Location; It.ToLocation = FHeroKillCardLocation::MakeSettlement(MoveIn.EventId);
			MoveIn.BatchRequest.Items.Add(It);
		}
		MoveIn.LogicalCard = SlashMeta;
		bool bDuelWinNeeded = false;
		if (!PreviewCardMoveNeedsWindow(MoveIn, true, bDuelWinNeeded, OutError))
		{
			return false;
		}
		if (bDuelWinNeeded && !TryReserveBudgetSlots(1, TEXT("DuelSlashWindow"), OutError))
		{
			return false;
		}
		MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++;
		MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.LogicalCard->LogicalCardId = MoveIn.EventId;

		FHKCardMoveWriteResult Res;
		if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError, bDuelWinNeeded))
		{
			return false;
		}
		ConsumeSourceAuthorization(MatchedDuelAuthId);
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx = TrickPool.Find(PoolIdx, PoolGen);
		if (!Ctx) return false;
		Ctx->bWaitingDecision = false;
		++Ctx->DuelProvidedSlash;
		if (Ctx->DuelProvidedSlash >= Ctx->DuelRequiredSlash)
		{
			++Ctx->DuelRound;
			Swap(Ctx->DuelTurnSeat, Ctx->DuelOtherSeat);
			Ctx->DuelProvidedSlash = 0;
			Ctx->DuelRequiredSlash = ComputeDuelRequiredSlash(Ctx->DuelOtherSeat);
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::CollateralStrikeOrYield)
	{
		if (Sub.bAccept)
		{
			if (!IsCollateralStillValid(*Ctx)) return FinishCollateral(*Ctx, FrameIdx, false, OutError);
			if (GetProfile(Ctx->CollateralTargetSeat).bStrikeForbidden ||
				!IsInAttackRange(Ctx->CollateralTargetSeat, Ctx->CollateralVictimSeat, {}))
			{
				return FinishCollateral(*Ctx, FrameIdx, true, OutError);
			}
			FHKStrikeActionInput StrikeIn;
			StrikeIn.AttackerSeat = Ctx->CollateralTargetSeat;
			StrikeIn.UsageKind = EHKStrikeUsageKind::CollateralEmbed;
			StrikeIn.TargetSeats = { Ctx->CollateralVictimSeat };
			StrikeIn.bIgnoreDistance = false;
			const bool bHasBackingCards = (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId) || (Sub.ChosenEntityCardIds.Num() > 0);
			if (bHasBackingCards)
			{
				TArray<const FHeroKillEntityCard*> BackingCards;
				uint64 IgnMatchedAuth = 0ULL;
				if (!TryCollectAuthorizedResponseBackingCards(
					Ctx->CollateralTargetSeat, Sub, EHKCardRole::Strike, EHKSourceAuthPurpose::StrikeCollateral,
					TEXT("CARD_STRIKE"), true, BackingCards, IgnMatchedAuth, OutError, OpenRequest.RequestSeq))
				{
					return false;
				}
				TSet<int32> SimExcluded;
				for (const FHeroKillEntityCard* BCard : BackingCards)
				{
					StrikeIn.BackingCardIds.Add(BCard->EntityCardId);
					SimExcluded.Add(BCard->EntityCardId);
				}
				if (!IsInAttackRange(Ctx->CollateralTargetSeat, Ctx->CollateralVictimSeat, SimExcluded))
				{
					OutError = TEXT("支付底牌后目标超出借刀攻击范围，保留原请求");
					return false;
				}
				if (Sub.bUseVirtualConvert)
				{
					StrikeIn.SourceKey = Sub.ChosenActionKey;
					StrikeIn.SourceInstanceId = Sub.ChosenSourceInstanceId;
					StrikeIn.SourceGeneration = Sub.ChosenSourceGeneration;
				}
			}
			else
			{
				const FString CollKey = Sub.ChosenActionKey.IsEmpty() ? TEXT("CollateralSlash") : Sub.ChosenActionKey;
				if (!ValidateSourceAuthorization(Ctx->CollateralTargetSeat, CollKey, Sub.ChosenSourceInstanceId, Sub.ChosenSourceGeneration,
					EHKSourceAuthPurpose::StrikeCollateral, EHKCardRole::Strike, TEXT("CARD_STRIKE"), true, OpenRequest.RequestSeq))
				{
					OutError = TEXT("借刀内嵌出杀未提供杀牌且无授权零底牌来源，保留原请求");
					return false;
				}
				StrikeIn.SourceKey = CollKey;
				StrikeIn.SourceInstanceId = Sub.ChosenSourceInstanceId;
				StrikeIn.SourceGeneration = Sub.ChosenSourceGeneration;
			}

			uint64 StrikeEv = 0ULL;
			return BeginStrikeInternal(StrikeIn, true, StrikeEv, OutError, Ctx);
		}
		return FinishCollateral(*Ctx, FrameIdx, true, OutError);
	}

	if (Sub.Kind == EHKFlowRequestKind::GroupTrickRespond)
	{
		if (Sub.bAccept)
		{
			const bool bIsSavage = (Ctx->Input.Kind == EHKTrickKind::GroupSavage);
			const EHKCardRole RequiredRole = bIsSavage ? EHKCardRole::Strike : EHKCardRole::Dodge;
			const EHKSourceAuthPurpose GroupPurpose = bIsSavage ? EHKSourceAuthPurpose::StrikeResponse : EHKSourceAuthPurpose::DodgeResponse;
			const FString RequiredEffectiveCardId = bIsSavage ? TEXT("CARD_STRIKE") : TEXT("CARD_DODGE");
			TArray<const FHeroKillEntityCard*> BackingCards;
			uint64 MatchedGroupAuthId = 0ULL;
			if (!TryCollectAuthorizedResponseBackingCards(
				Sub.ResponderSeat, Sub, RequiredRole, GroupPurpose,
				RequiredEffectiveCardId, false, BackingCards, MatchedGroupAuthId, OutError))
			{
				return false;
			}

			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId;
			MoveIn.BusinessBatchId = NextBatchId; MoveIn.CommitSeq = NextCommitSeq;
			MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::RespondCard; MoveIn.ReasonTag = TEXT("GroupTrickRespond");
			FHKLogicalCardMeta RespMeta;
			RespMeta.LogicalCardId = MoveIn.EventId;
			RespMeta.EffectiveCardId = RequiredEffectiveCardId;
			RespMeta.SourceKey = Sub.ChosenActionKey;
			RespMeta.bIsConversion = Sub.bUseVirtualConvert || (BackingCards.Num() > 1);
			for (const FHeroKillEntityCard* BCard : BackingCards)
			{
				RespMeta.OrderedBackingCardIds.Add(BCard->EntityCardId);
				FHeroKillCardMoveItem It; It.EntityCardId = BCard->EntityCardId; It.FromLocation = BCard->Location; It.ToLocation = FHeroKillCardLocation::MakeSettlement(MoveIn.EventId);
				MoveIn.BatchRequest.Items.Add(It);
			}
			MoveIn.LogicalCard = RespMeta;
			bool bGrpWinNeeded = false;
			if (!PreviewCardMoveNeedsWindow(MoveIn, true, bGrpWinNeeded, OutError))
			{
				return false;
			}
			if (bGrpWinNeeded && !TryReserveBudgetSlots(1, TEXT("GroupRespondWindow"), OutError))
			{
				return false;
			}
			MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++;
			MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.LogicalCard->LogicalCardId = MoveIn.EventId;

			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError, bGrpWinNeeded))
			{
				return false;
			}
			ConsumeSourceAuthorization(MatchedGroupAuthId);
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx = TrickPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
			Ctx->bWaitingDecision = false;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			return true;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->bWaitingSubFrame = true;
		FHKDamageInput Dmg;
		Dmg.SourceSeat = Ctx->Input.ActorSeat; Dmg.TargetSeat = Sub.ResponderSeat;
		Dmg.Category = EHKDamageCategory::GroupTrick;
		Dmg.BaseAmount = FMath::Max(1, Ctx->DerivedAmount);
		Dmg.BackingCardIds = Ctx->Input.BackingCardIds;
		Dmg.ParentEventId = FrameEventId;
		uint64 DmgEv = 0ULL;
		return BeginDamageInternal(Dmg, true, DmgEv, OutError);
	}

	if (Sub.Kind == EHKFlowRequestKind::HarvestPickCard)
	{
		if (!Ctx->HarvestPoolCardIds.Contains(Sub.ChosenEntityCardId))
		{
			OutError = TEXT("五谷所选牌不在当前公开亮牌池中");
			return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->HarvestPoolCardIds.Remove(Sub.ChosenEntityCardId);
		ActiveHarvestPool = Ctx->HarvestPoolCardIds;
		++Ctx->CurrentTargetIdx;
		FrameStack[FrameIdx].Step = 0U;

		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::StealTake; MoveIn.ReasonTag = TEXT("HarvestPick");
		FHeroKillCardMoveItem It; It.EntityCardId = Sub.ChosenEntityCardId;
		It.FromLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
		It.ToLocation = FHeroKillCardLocation::MakeHand(Sub.ResponderSeat);
		MoveIn.BatchRequest.Items.Add(It);
		FHKCardMoveWriteResult Res;
		if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError)) return false;

		ExecutionLog.Add(FString::Printf(TEXT("HarvestPicked:Seat=%d:Card=%d"), Sub.ResponderSeat, Sub.ChosenEntityCardId));
		return true;
	}

	OutError = TEXT("锦囊帧未识别的请求种类");
	return false;
}
