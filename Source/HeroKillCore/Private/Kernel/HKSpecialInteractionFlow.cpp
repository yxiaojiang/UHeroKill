// 版权与工程归属：HeroKill
// 职责：实现 Step M4 特殊交互子系统（暗拼点封存同时揭示、攻心猜色暂存与目标死后清理、舍身直接分配）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::TryBeginSpecialInteraction(const FHKSpecialInteractionInput& Input, uint64& OutRootEventId, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(Input.ActorSeat))
	{
		OutError = TEXT("无法启动特殊交互");
		return false;
	}

	const bool bIsNewRoot = (FrameStack.Num() == 0);
	const uint64 ParentEv = bIsNewRoot ? 0ULL : FrameStack.Last().EventId;
	if (bIsNewRoot)
	{
		ResetDiagnosticAndCommand(FString::Printf(TEXT("SpecialInter(Kind=%d,Actor=%d)"), static_cast<int32>(Input.Kind), Input.ActorSeat), {});
	}

	FSpecialInterContext Ctx;
	Ctx.bActive = true;
	Ctx.Input = Input;
	Ctx.GongxinHeldCardId = Input.GongxinHeldEntityId;
	const int32 PoolIdx = SpecialInterPool.Add(MoveTemp(Ctx));
	uint64 EvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::SpecialInteraction, ParentEv, PoolIdx, true, EvId, OutError))
	{
		return false;
	}
	OutRootEventId = EvId;

	if (bIsNewRoot)
	{
		const EHKStepOutcome Adv = Advance();
		if (Adv == EHKStepOutcome::Faulted)
		{
			OutError = Diagnostic.Reason;
			return false;
		}
	}
	return true;
}

EHKStepOutcome FHKBattleFlowKernel::StepSpecialInterFrame(FFlowFrame& Frame)
{
	FSpecialInterContext& Ctx = SpecialInterPool[Frame.PoolIndex];
	if (Ctx.bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (Frame.bHasChildResult)
	{
		Frame.bHasChildResult = false;
		if (Ctx.bWaitingGongxinDamage)
		{
			Ctx.bWaitingGongxinDamage = false;
			// 攻心致死后暂存牌退回/安全收尾（目标已死则弃置，存活则归还手牌）。
			FString IgnoredErr;
			if (Ctx.GongxinHeldCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				const FHeroKillEntityCard* C = Zones.FindEntityCard(Ctx.GongxinHeldCardId);
				if (C && C->Location.Zone == EHeroKillCardZone::Settlement)
				{
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx.Input.ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("GongxinReturnOrDiscard");
					FHeroKillCardMoveItem It; It.EntityCardId = Ctx.GongxinHeldCardId;
					It.FromLocation = C->Location;
					It.ToLocation = IsSeatAlive(Ctx.Input.TargetSeat)
						? FHeroKillCardLocation::MakeHand(Ctx.Input.TargetSeat)
						: FHeroKillCardLocation::MakeDiscardPile();
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
				}
			}
			return EHKStepOutcome::Completed;
		}
	}

	if (Ctx.Input.Kind == EHKSpecialInteractionKind::Pindian)
	{
		if (!Ctx.bActorSubmitted)
		{
			Ctx.bWaitingDecision = true;
			Ctx.WaitingSeat = Ctx.Input.ActorSeat;
			OpenFlowRequest(Frame.EventId, Ctx.Input.ActorSeat, EHKFlowRequestKind::PindianSubmitCard, false, TEXT("PindianActorSeal"), {});
			return EHKStepOutcome::WaitingInput;
		}
		if (!Ctx.bTargetSubmitted)
		{
			Ctx.bWaitingDecision = true;
			Ctx.WaitingSeat = Ctx.Input.TargetSeat;
			OpenFlowRequest(Frame.EventId, Ctx.Input.TargetSeat, EHKFlowRequestKind::PindianSubmitCard, false, TEXT("PindianTargetSeal"), {});
			return EHKStepOutcome::WaitingInput;
		}
		if (!Ctx.bRevealed)
		{
			Ctx.bRevealed = true;
			const FHeroKillEntityCard* ACard = Zones.FindEntityCard(Ctx.ActorSealedCardId);
			const FHeroKillEntityCard* TCard = Zones.FindEntityCard(Ctx.TargetSealedCardId);
			int32 ARank = 0;
			if (ACard) ACard->Rank.TryGetValue(ARank);
			int32 TRank = 0;
			if (TCard) TCard->Rank.TryGetValue(TRank);
			// 暗拼点同时揭示：严格大于才赢，平局未赢（WinnerSeat = INDEX_NONE）。
			LastPindianWinnerSeat = (ARank > TRank) ? Ctx.Input.ActorSeat : ((TRank > ARank) ? Ctx.Input.TargetSeat : INDEX_NONE);
			ExecutionLog.Add(FString::Printf(TEXT("PindianRevealed:ActorRank=%d:TargetRank=%d:Winner=%d"), ARank, TRank, LastPindianWinnerSeat));

			FString IgnoredErr;
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Ctx.Input.ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("PindianDiscard");
			if (ACard) { FHeroKillCardMoveItem It; It.EntityCardId = ACard->EntityCardId; It.FromLocation = ACard->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); MoveIn.BatchRequest.Items.Add(It); }
			if (TCard) { FHeroKillCardMoveItem It; It.EntityCardId = TCard->EntityCardId; It.FromLocation = TCard->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); MoveIn.BatchRequest.Items.Add(It); }
			FHKCardMoveWriteResult Res;
			CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
		}
		return EHKStepOutcome::Completed;
	}

	if (Ctx.Input.Kind == EHKSpecialInteractionKind::Gongxin)
	{
		if (Frame.Step == 0U)
		{
			Frame.Step = 1U;
			// 将目标选牌暂存结算区
			const FHeroKillEntityCard* C = Zones.FindEntityCard(Ctx.GongxinHeldCardId);
			if (!C || C->Location.OwnerSeat != Ctx.Input.TargetSeat)
			{
				return EHKStepOutcome::Completed;
			}
			FString Err;
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = Frame.EventId;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Ctx.Input.ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = TEXT("GongxinHoldSettlement");
			FHeroKillCardMoveItem It; It.EntityCardId = C->EntityCardId; It.FromLocation = C->Location; It.ToLocation = FHeroKillCardLocation::MakeSettlement(Frame.EventId);
			MoveIn.BatchRequest.Items.Add(It);
			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(MoveIn), false, Res, Err)) return EHKStepOutcome::Faulted;

			Ctx.bWaitingDecision = true;
			Ctx.WaitingSeat = Ctx.Input.ActorSeat;
			OpenFlowRequest(Frame.EventId, Ctx.Input.ActorSeat, EHKFlowRequestKind::GongxinGuessSuit, false, TEXT("GongxinGuess"), {});
			return EHKStepOutcome::WaitingInput;
		}
		return EHKStepOutcome::Completed;
	}

	if (Ctx.Input.Kind == EHKSpecialInteractionKind::DirectAssignDraw)
	{
		// 舍身直接分配：直接摸牌至实际获得者手牌（不中转发动者手牌、不触发发动者中途空手）。
		for (int32 RecvSeat : Ctx.Input.AssignTargetSeats)
		{
			if (!IsSeatAlive(RecvSeat)) continue;
			FHKDrawWriteInput DIn;
			DIn.BattleId = BattleId; DIn.RootEventId = CurrentRootEventId; DIn.ParentEventId = Frame.EventId; DIn.EventId = NextEventId++;
			DIn.BusinessBatchId = NextBatchId++; DIn.CommitSeq = NextCommitSeq++;
			DIn.ActorSeat = Ctx.Input.ActorSeat; DIn.BeneficiarySeat = RecvSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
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

bool FHKBattleFlowKernel::HandleSpecialInterDecision(FFlowFrame& Frame, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	FSpecialInterContext& Ctx = SpecialInterPool[Frame.PoolIndex];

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
		Ctx.bWaitingDecision = false;
		if (Sub.ResponderSeat == Ctx.Input.ActorSeat)
		{
			Ctx.ActorSealedCardId = C->EntityCardId;
			Ctx.bActorSubmitted = true;
		}
		else
		{
			Ctx.TargetSealedCardId = C->EntityCardId;
			Ctx.bTargetSubmitted = true;
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::GongxinGuessSuit)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingDecision = false;
		const FHeroKillEntityCard* C = Zones.FindEntityCard(Ctx.GongxinHeldCardId);
		const bool bHit = (C != nullptr && C->Suit == Sub.ChosenSuit);
		if (bHit)
		{
			// 猜中造成 1 点独立技能伤，伤后（含目标致死）在 StepSpecialInterFrame 退回或安全弃置暂存牌。
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Ctx.Input.ActorSeat; Dmg.TargetSeat = Ctx.Input.TargetSeat;
			Dmg.Category = EHKDamageCategory::IndependentSkill;
			Dmg.BaseAmount = 1;
			Dmg.ParentEventId = Frame.EventId;
			uint64 DmgEv = 0ULL;
			if (!TryBeginDamage(Dmg, DmgEv, OutError)) return false;
			Ctx.bWaitingGongxinDamage = true;
			return true;
		}
		// 未猜中：直接退回目标手牌
		if (C && IsSeatAlive(Ctx.Input.TargetSeat))
		{
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Ctx.Input.ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("GongxinMissReturn");
			FHeroKillCardMoveItem It; It.EntityCardId = C->EntityCardId; It.FromLocation = C->Location; It.ToLocation = FHeroKillCardLocation::MakeHand(Ctx.Input.TargetSeat);
			MoveIn.BatchRequest.Items.Add(It);
			FHKCardMoveWriteResult Res;
			CommitCardMove(MoveTemp(MoveIn), false, Res, OutError);
		}
		return true;
	}

	OutError = TEXT("特殊交互帧未识别的请求种类");
	return false;
}
