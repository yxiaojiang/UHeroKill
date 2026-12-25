// 版权与工程归属：HeroKill
// 职责：实现 Step M4 特殊交互子系统（暗拼点封存同时揭示、攻心猜色暂存与目标死后清理、舍身直接分配）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

void FHKBattleFlowKernel::ExpireSpecialInteractionOpportunities()
{
	TArray<TPair<uint64, uint32>> ToExpire;
	for (const FHKSourceInstance& Inst : Registry.GetAllInstances())
	{
		if (!Inst.bActive || !Inst.Spec.bSingleUseOpportunity)
		{
			continue;
		}
		const bool bIsSpecialOpp = Inst.Spec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialPindian)
			|| Inst.Spec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialGongxin)
			|| Inst.Spec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialDirectAssign);
		if (bIsSpecialOpp && (Inst.Spec.BoundTurnNumber == 0 || Inst.Spec.BoundTurnNumber <= TurnNumber))
		{
			ToExpire.Emplace(Inst.SourceInstanceId, Inst.SourceGeneration);
		}
	}
	FString IgnoredErr;
	for (const TPair<uint64, uint32>& Pair : ToExpire)
	{
		Registry.TryDeactivateSource(Pair.Key, Pair.Value, NextCommitSeq++, IgnoredErr);
	}
}

bool FHKBattleFlowKernel::CanStartPindian(const FHKSpecialInteractionInput& Input) const
{
	return Input.ActorSeat != Input.TargetSeat && IsSeatAlive(Input.ActorSeat) && IsSeatAlive(Input.TargetSeat)
		&& !Zones.GetHandCards(Input.ActorSeat).IsEmpty() && !Zones.GetHandCards(Input.TargetSeat).IsEmpty();
}

bool FHKBattleFlowKernel::TryBeginSpecialInteraction(const FHKSpecialInteractionInput& Input, uint64& OutRootEventId, FString& OutError)
{
	return BeginSpecialInteractionInternal(Input, false, OutRootEventId, OutError);
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TestOnly_BeginGongxinWithHeldCard(const FHKSpecialInteractionInput& Input, uint64& OutRootEventId, FString& OutError)
{
	return BeginSpecialInteractionInternal(Input, true, OutRootEventId, OutError);
}
#endif

bool FHKBattleFlowKernel::BeginSpecialInteractionInternal(const FHKSpecialInteractionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(Input.ActorSeat))
	{
		OutError = TEXT("无法启动特殊交互");
		return false;
	}
	if (!bInternalCall && IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (OpenRequest.bOpen)
	{
		OutError = TEXT("存在未结清开放请求，禁止并发发起特殊交互");
		return false;
	}
	if (!bInternalCall && (CurrentPhase != EHeroKillTurnPhase::Play || Input.ActorSeat != TurnOwnerSeat))
	{
		OutError = TEXT("非当前回合归属席出牌阶段，禁止发起特殊交互");
		return false;
	}

	EHKSourceAuthPurpose RequiredPurpose = EHKSourceAuthPurpose::None;
	if (Input.Kind == EHKSpecialInteractionKind::Pindian) RequiredPurpose = EHKSourceAuthPurpose::SpecialPindian;
	else if (Input.Kind == EHKSpecialInteractionKind::Gongxin) RequiredPurpose = EHKSourceAuthPurpose::SpecialGongxin;
	else if (Input.Kind == EHKSpecialInteractionKind::DirectAssignDraw) RequiredPurpose = EHKSourceAuthPurpose::SpecialDirectAssign;

	uint64 MatchedAuthId = 0ULL;
	if (!ValidateSourceAuthorization(Input.ActorSeat, Input.SourceKey, Input.SourceInstanceId, Input.SourceGeneration,
		RequiredPurpose, EHKCardRole::None, TEXT(""), true, 0ULL, &MatchedAuthId))
	{
		OutError = TEXT("特殊交互缺少合法发动机会或来源实例与世代校验未通过");
		return false;
	}

	const FHKSourceInstance* AuthInst = Registry.FindInstance(MatchedAuthId);
	if (!AuthInst || !AuthInst->Spec.bSingleUseOpportunity)
	{
		OutError = TEXT("特殊交互须由规则签发单次机会");
		return false;
	}
	if (AuthInst->Spec.BoundTurnNumber <= 0 || AuthInst->Spec.BoundTurnNumber != TurnNumber)
	{
		OutError = TEXT("特殊交互单次机会已过期或不属于当前回合有效窗口");
		return false;
	}

	if (Input.Kind == EHKSpecialInteractionKind::Pindian && !CanStartPindian(Input))
	{
		OutError = TEXT("拼点须由两名不同的存活持牌者参与");
		return false;
	}

	int32 DerivedGongxinCardId = FHeroKillEntityCard::InvalidEntityCardId;
	if (Input.Kind == EHKSpecialInteractionKind::Gongxin)
	{
		if (Input.TargetSeat == Input.ActorSeat || !IsSeatAlive(Input.TargetSeat))
		{
			OutError = TEXT("攻心须指定其他存活席位");
			return false;
		}
		const TArray<int32>& TargetHand = Zones.GetHandCards(Input.TargetSeat);
		if (TargetHand.IsEmpty())
		{
			OutError = TEXT("目标席无手牌，无法发起攻心");
			return false;
		}
		if (!bInternalCall)
		{
			if (Input.GongxinHeldEntityId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				OutError = TEXT("玩家路径攻心禁止自报目标暗手牌 ID，必须由受信规则封存");
				return false;
			}
			DerivedGongxinCardId = TargetHand[0];
		}
		else if (Input.GongxinHeldEntityId != FHeroKillEntityCard::InvalidEntityCardId)
		{
			const FHeroKillEntityCard* Held = Zones.FindEntityCard(Input.GongxinHeldEntityId);
			if (!Held || Held->Location.Zone != EHeroKillCardZone::Hand || Held->Location.OwnerSeat != Input.TargetSeat)
			{
				OutError = TEXT("攻心暂存牌必须位于目标席实时手牌区，禁止自报他人非手牌或非法牌号");
				return false;
			}
			DerivedGongxinCardId = Input.GongxinHeldEntityId;
		}
		else
		{
			DerivedGongxinCardId = TargetHand[0];
		}
	}
	if (Input.Kind == EHKSpecialInteractionKind::DirectAssignDraw)
	{
		if (Input.AssignTargetSeats.IsEmpty())
		{
			OutError = TEXT("直接分配摸牌目标列表不能为空");
			return false;
		}
		const int32 MaxAssign = AuthInst->Spec.MaxAssignDrawCount;
		if (MaxAssign <= 0 || Input.AssignTargetSeats.Num() > MaxAssign)
		{
			OutError = FString::Printf(TEXT("直接分配摸牌数量 %d 超过规则授权上限 %d"), Input.AssignTargetSeats.Num(), MaxAssign);
			return false;
		}
		for (int32 RecvSeat : Input.AssignTargetSeats)
		{
			if (!IsSeatAlive(RecvSeat))
			{
				OutError = TEXT("直接分配摸牌包含非法或已阵亡目标席");
				return false;
			}
		}
	}

	const bool bIsNewRoot = !bInternalCall || (FrameStack.Num() == 0);
	const uint64 ParentEv = bIsNewRoot ? 0ULL : FrameStack.Last().EventId;
	if (bIsNewRoot)
	{
		if (!BeginFreshRootScope(FString::Printf(TEXT("SpecialInter(Kind=%d,Actor=%d)"), static_cast<int32>(Input.Kind), Input.ActorSeat), {}, false, OutError, false))
		{
			return false;
		}
	}

	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FSpecialInterContext& Ctx = SpecialInterPool.Acquire(PoolIdx, PoolGen);
	Ctx.Input = Input;
	Ctx.GongxinHeldCardId = DerivedGongxinCardId;
	uint64 EvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::SpecialInteraction, ParentEv, PoolIdx, PoolGen, true, EvId, OutError, false, bIsNewRoot))
	{
		return false;
	}
	ConsumeSourceAuthorization(MatchedAuthId);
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
		// 仅在尚未封存并移入结算区（Step == 0 且双方未完成提交）时复验启动资格；已提交移牌后的空手恢复必须继续完成共同揭示与回收。
		if (FrameStack[FrameIdx].Step == 0U && (!Ctx->bActorSubmitted || !Ctx->bTargetSubmitted) && !CanStartPindian(Ctx->Input))
		{
			ExecutionLog.Add(TEXT("PindianUnavailable"));
			return EHKStepOutcome::Completed;
		}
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
		if (FrameStack[FrameIdx].Step == 0U)
		{
			const FHeroKillEntityCard* ACard = Zones.FindEntityCard(Ctx->ActorSealedCardId);
			const FHeroKillEntityCard* TCard = Zones.FindEntityCard(Ctx->TargetSealedCardId);
			if (!ACard || !TCard || ACard->Location != FHeroKillCardLocation::MakeHand(Ctx->Input.ActorSeat)
				|| TCard->Location != FHeroKillCardLocation::MakeHand(Ctx->Input.TargetSeat))
			{
				ExecutionLog.Add(TEXT("PindianSealInvalidated"));
				return EHKStepOutcome::Completed;
			}
			const int32 ActorSeatVal = Ctx->Input.ActorSeat;
			const int32 TargetSeatVal = Ctx->Input.TargetSeat;
			const int32 ACardId = ACard->EntityCardId;
			const int32 TCardId = TCard->EntityCardId;
			FString Err;

			// 先预演整批移牌与监听窗预算，预留成功后再发 S12 并单批原子移入拼点结算区（按席产 M06 与空手 M07）。
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId;
			MoveIn.BusinessBatchId = NextBatchId; MoveIn.CommitSeq = NextCommitSeq;
			MoveIn.ActorSeat = ActorSeatVal; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::ProvideCard; MoveIn.ReasonTag = TEXT("PindianJointRevealMove");
			FHeroKillCardMoveItem ItA; ItA.EntityCardId = ACardId; ItA.FromLocation = ACard->Location; ItA.ToLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
			FHeroKillCardMoveItem ItT; ItT.EntityCardId = TCardId; ItT.FromLocation = TCard->Location; ItT.ToLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
			MoveIn.BatchRequest.Items.Add(ItA);
			MoveIn.BatchRequest.Items.Add(ItT);

			bool bMoveWinNeeded = false;
			if (!FHKPrecheckService::ValidateMoveBatch(Zones, MoveIn.BatchRequest, Err)
				|| !PreviewCardMoveNeedsWindow(MoveIn, true, bMoveWinNeeded, Err))
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("PindianJointMovePrecheck"), Err);
				return EHKStepOutcome::Faulted;
			}
			if (bMoveWinNeeded && !TryReserveBudgetSlots(1, TEXT("PindianJointMoveWindow"), Err))
			{
				return EHKStepOutcome::Faulted;
			}

			FHKFactParticipants P12;
			P12.ActorSeat = ActorSeatVal;
			P12.AffectedSeat = TargetSeatVal;
			if (!PublishSingleFact(EHKAtomicMoment::S12, EHKUnitKind::PerOpportunity, 0ULL, P12, 2, TEXT("PindianBothSealed"), FrameParentId, FrameEventId, 0ULL, false, false, Err))
			{
				if (bMoveWinNeeded) ReleaseReservedBudgetSlots(1);
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("PindianS12Publish"), Err);
				return EHKStepOutcome::Faulted;
			}

			MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++;
			MoveIn.CommitSeq = NextCommitSeq++;
			FHKCardMoveWriteResult Res;
			FrameStack[FrameIdx].Step = 1U;
			if (!CommitCardMove(MoveTemp(MoveIn), true, Res, Err, bMoveWinNeeded))
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("PindianJointMove"), Err);
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
		if (FrameStack[FrameIdx].Step == 1U)
		{
			const FHeroKillEntityCard* ACard = Zones.FindEntityCard(Ctx->ActorSealedCardId);
			const FHeroKillEntityCard* TCard = Zones.FindEntityCard(Ctx->TargetSealedCardId);
			int32 ARank = 0; int32 TRank = 0;
			if (ACard) ACard->Rank.TryGetValue(ARank);
			if (TCard) TCard->Rank.TryGetValue(TRank);
			Ctx->bRevealed = true;
			LastPindianWinnerSeat = (ARank > TRank) ? Ctx->Input.ActorSeat : ((TRank > ARank) ? Ctx->Input.TargetSeat : INDEX_NONE);
			ExecutionLog.Add(FString::Printf(TEXT("PindianRevealed:ActorRank=%d:TargetRank=%d:Winner=%d"), ARank, TRank, LastPindianWinnerSeat));

			// S13：共同揭示并给出结果，开启后置窗以支持挂起或取走结算区拼点牌。
			FHKFactParticipants P13;
			P13.ActorSeat = Ctx->Input.ActorSeat;
			P13.AffectedSeat = Ctx->Input.TargetSeat;
			FString Err;
			FrameStack[FrameIdx].Step = 2U;
			if (!PublishSingleFact(EHKAtomicMoment::S13, EHKUnitKind::PerOpportunity, 0ULL, P13, LastPindianWinnerSeat, TEXT("PindianJointReveal"), FrameParentId, FrameEventId, 0ULL, true, true, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
		if (FrameStack[FrameIdx].Step == 2U)
		{
			// 仅清理仍留在结算区的拼点牌，检查回收失败并封口；已被监听取走的牌绝不重复移动或再记失手。
			FString RecycleErr;
			if (!RecycleSettlementCardsForEvent(FrameEventId, Ctx->Input.ActorSeat, RecycleErr, false))
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("PindianSettlementRecycle"), RecycleErr);
				return EHKStepOutcome::Faulted;
			}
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
		if (!Sub.bAccept || !C || C->Location.Zone != EHeroKillCardZone::Hand || C->Location.OwnerSeat != Sub.ResponderSeat)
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
		const bool bHit = (C != nullptr && ResolveEffectiveSuitForSeat(C->Suit, Ctx->Input.TargetSeat) == Sub.ChosenSuit);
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
