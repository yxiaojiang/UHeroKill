// 版权与工程归属：HeroKill
// 职责：实现 Step M4 特殊交互子系统（暗拼点封存同时揭示、攻心猜色暂存与目标死后清理、舍身直接分配）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::TryBeginSpecialInteraction(const FHKSpecialInteractionInput& Input, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(Input.ActorSeat))
	{
		OutError = TEXT("无法启动特殊交互");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}

	if (!BeginFreshRootScope(FString::Printf(TEXT("SpecialInter(Kind=%d,Actor=%d)"), static_cast<int32>(Input.Kind), Input.ActorSeat), {}, false, OutError, false))
	{
		return false;
	}

	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FSpecialInterContext& Ctx = SpecialInterPool.Acquire(PoolIdx, PoolGen);
	Ctx.Input = Input;
	Ctx.GongxinHeldCardId = Input.GongxinHeldEntityId;
	uint64 EvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::SpecialInteraction, 0ULL, PoolIdx, PoolGen, true, EvId, OutError, false, true))
	{
		return false;
	}
	OutRootEventId = EvId;

	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}

EHKStepOutcome FHKBattleFlowKernel::StepSpecialInterFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const uint64 FrameParentId = FrameStack[FrameIdx].ParentEventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FSpecialInterContext* Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepSpecialInterFrame"), TEXT("特殊交互帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		FrameStack[FrameIdx].bHasChildResult = false;
		if (Ctx->bWaitingGongxinDamage)
		{
			Ctx->bWaitingGongxinDamage = false;
			FString IgnoredErr;
			if (Ctx->GongxinHeldCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				const FHeroKillEntityCard* C = Zones.FindEntityCard(Ctx->GongxinHeldCardId);
				if (C && C->Location.Zone == EHeroKillCardZone::Settlement)
				{
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx->Input.ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("GongxinReturnOrDiscard");
					FHeroKillCardMoveItem It; It.EntityCardId = Ctx->GongxinHeldCardId;
					It.FromLocation = C->Location;
					It.ToLocation = IsSeatAlive(Ctx->Input.TargetSeat)
						? FHeroKillCardLocation::MakeHand(Ctx->Input.TargetSeat)
						: FHeroKillCardLocation::MakeDiscardPile();
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
				}
			}
			return EHKStepOutcome::Completed;
		}
	}

	if (Ctx->Input.Kind == EHKSpecialInteractionKind::Pindian)
	{
		if (!Ctx->bActorSubmitted)
		{
			Ctx->bWaitingDecision = true;
			Ctx->WaitingSeat = Ctx->Input.ActorSeat;
			OpenFlowRequest(FrameEventId, Ctx->Input.ActorSeat, EHKFlowRequestKind::PindianSubmitCard, false, TEXT("PindianActorSeal"), {});
			return EHKStepOutcome::WaitingInput;
		}
		if (!Ctx->bTargetSubmitted)
		{
			Ctx->bWaitingDecision = true;
			Ctx->WaitingSeat = Ctx->Input.TargetSeat;
			OpenFlowRequest(FrameEventId, Ctx->Input.TargetSeat, EHKFlowRequestKind::PindianSubmitCard, false, TEXT("PindianTargetSeal"), {});
			return EHKStepOutcome::WaitingInput;
		}
		if (!Ctx->bRevealed)
		{
			Ctx->bRevealed = true;
			const FHeroKillEntityCard* ACard = Zones.FindEntityCard(Ctx->ActorSealedCardId);
			const FHeroKillEntityCard* TCard = Zones.FindEntityCard(Ctx->TargetSealedCardId);
			int32 ARank = 0;
			if (ACard) ACard->Rank.TryGetValue(ARank);
			int32 TRank = 0;
			if (TCard) TCard->Rank.TryGetValue(TRank);
			LastPindianWinnerSeat = (ARank > TRank) ? Ctx->Input.ActorSeat : ((TRank > ARank) ? Ctx->Input.TargetSeat : INDEX_NONE);
			ExecutionLog.Add(FString::Printf(TEXT("PindianRevealed:ActorRank=%d:TargetRank=%d:Winner=%d"), ARank, TRank, LastPindianWinnerSeat));

			FString IgnoredErr;
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Ctx->Input.ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("PindianDiscard");
			if (ACard) { FHeroKillCardMoveItem It; It.EntityCardId = ACard->EntityCardId; It.FromLocation = ACard->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); MoveIn.BatchRequest.Items.Add(It); }
			if (TCard) { FHeroKillCardMoveItem It; It.EntityCardId = TCard->EntityCardId; It.FromLocation = TCard->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); MoveIn.BatchRequest.Items.Add(It); }
			FHKCardMoveWriteResult Res;
			CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
		}
		return EHKStepOutcome::Completed;
	}

	if (Ctx->Input.Kind == EHKSpecialInteractionKind::Gongxin)
	{
		if (FrameStack[FrameIdx].Step == 0U)
		{
			FrameStack[FrameIdx].Step = 1U;
			const FHeroKillEntityCard* C = Zones.FindEntityCard(Ctx->GongxinHeldCardId);
			if (!C || C->Location.OwnerSeat != Ctx->Input.TargetSeat)
			{
				return EHKStepOutcome::Completed;
			}
			const int32 ActorSeatVal = Ctx->Input.ActorSeat;
			FString Err;
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameParentId; MoveIn.EventId = FrameEventId;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = ActorSeatVal; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = TEXT("GongxinHoldSettlement");
			FHeroKillCardMoveItem It; It.EntityCardId = C->EntityCardId; It.FromLocation = C->Location; It.ToLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
			MoveIn.BatchRequest.Items.Add(It);
			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(MoveIn), false, Res, Err)) return EHKStepOutcome::Faulted;

			Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			Ctx->bWaitingDecision = true;
			Ctx->WaitingSeat = ActorSeatVal;
			OpenFlowRequest(FrameEventId, ActorSeatVal, EHKFlowRequestKind::GongxinGuessSuit, false, TEXT("GongxinGuess"), {});
			return EHKStepOutcome::WaitingInput;
		}
		return EHKStepOutcome::Completed;
	}

	if (Ctx->Input.Kind == EHKSpecialInteractionKind::DirectAssignDraw)
	{
		const int32 ActorSeatVal = Ctx->Input.ActorSeat;
		const TArray<int32> AssignSeats = Ctx->Input.AssignTargetSeats;
		for (int32 RecvSeat : AssignSeats)
		{
			if (!IsSeatAlive(RecvSeat)) continue;
			FHKDrawWriteInput DIn;
			DIn.BattleId = BattleId; DIn.RootEventId = CurrentRootEventId; DIn.ParentEventId = FrameEventId; DIn.EventId = NextEventId++;
			DIn.BusinessBatchId = NextBatchId++; DIn.CommitSeq = NextCommitSeq++;
			DIn.ActorSeat = ActorSeatVal; DIn.BeneficiarySeat = RecvSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
			DIn.RequestedCount = 1;
			DIn.Reason = EHKCardMoveReason::DirectAssignDraw;
			DIn.DestinationKind = EHKDrawDestinationKind::DirectAssignHand;
			DIn.ReasonTag = TEXT("DirectAssign");
			FHKCardMoveWriteResult Res;
			FString Err;
			CommitDrawCards(MoveTemp(DIn), false, Res, Err);
		}
		return EHKStepOutcome::Completed;
	}

	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleSpecialInterDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("特殊交互帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FSpecialInterContext* Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("特殊交互帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::PindianSubmitCard)
	{
		const FHeroKillEntityCard* C = Zones.FindEntityCard(Sub.ChosenEntityCardId);
		if (!C || C->Location.Zone != EHeroKillCardZone::Hand || C->Location.OwnerSeat != Sub.ResponderSeat)
		{
			OutError = TEXT("拼点封存牌不在应答席手牌中");
			return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		if (Sub.ResponderSeat == Ctx->Input.ActorSeat)
		{
			Ctx->ActorSealedCardId = C->EntityCardId;
			Ctx->bActorSubmitted = true;
		}
		else
		{
			Ctx->TargetSealedCardId = C->EntityCardId;
			Ctx->bTargetSubmitted = true;
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::GongxinGuessSuit)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		const FHeroKillEntityCard* C = Zones.FindEntityCard(Ctx->GongxinHeldCardId);
		const bool bHit = (C != nullptr && C->Suit == Sub.ChosenSuit);
		if (bHit)
		{
			Ctx->bWaitingGongxinDamage = true;
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Ctx->Input.ActorSeat; Dmg.TargetSeat = Ctx->Input.TargetSeat;
			Dmg.Category = EHKDamageCategory::IndependentSkill;
			Dmg.BaseAmount = 1;
			Dmg.ParentEventId = FrameEventId;
			uint64 DmgEv = 0ULL;
			return BeginDamageInternal(Dmg, true, DmgEv, OutError);
		}
		if (C && IsSeatAlive(Ctx->Input.TargetSeat))
		{
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Ctx->Input.ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("GongxinMissReturn");
			FHeroKillCardMoveItem It; It.EntityCardId = C->EntityCardId; It.FromLocation = C->Location; It.ToLocation = FHeroKillCardLocation::MakeHand(Ctx->Input.TargetSeat);
			MoveIn.BatchRequest.Items.Add(It);
			FHKCardMoveWriteResult Res;
			CommitCardMove(MoveTemp(MoveIn), false, Res, OutError);
		}
		return true;
	}

	OutError = TEXT("特殊交互帧未识别的请求种类");
	return false;
}
