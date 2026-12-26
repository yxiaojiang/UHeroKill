// 版权与工程归属：HeroKill
// 职责：实现特殊交互子系统（暗拼点封存同时揭示、攻心先猜盲抽暂存与按生死归还、舍身私密暂存直接分配选择）。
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

	int32 FixedGongxinCardId = FHeroKillEntityCard::InvalidEntityCardId;
	if (Input.Kind == EHKSpecialInteractionKind::Gongxin)
	{
		if (Input.TargetSeat == Input.ActorSeat || !IsSeatAlive(Input.TargetSeat))
		{
			OutError = TEXT("攻心须指定其他存活席位");
			return false;
		}
		const TArray<int32>& ActorHand = Zones.GetHandCards(Input.ActorSeat);
		if (ActorHand.IsEmpty())
		{
			OutError = TEXT("发动者无手牌，无法发起攻心");
			return false;
		}
		if (!bInternalCall)
		{
			if (Input.GongxinHeldEntityId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				OutError = TEXT("玩家路径攻心禁止自报暗手牌 ID，必须由受信规则盲抽封存");
				return false;
			}
		}
		else if (Input.GongxinHeldEntityId != FHeroKillEntityCard::InvalidEntityCardId)
		{
			const FHeroKillEntityCard* Held = Zones.FindEntityCard(Input.GongxinHeldEntityId);
			if (!Held || Held->Location.Zone != EHeroKillCardZone::Hand || Held->Location.OwnerSeat != Input.ActorSeat)
			{
				OutError = TEXT("攻心指定牌必须位于发动者实时手牌区");
				return false;
			}
			FixedGongxinCardId = Input.GongxinHeldEntityId;
		}
	}

	int32 RequestedAssignCount = 0;
	if (Input.Kind == EHKSpecialInteractionKind::DirectAssignDraw)
	{
		// 兼容旧测试通过 AssignTargetSeats 长度表达张数，也支持直接传入 DrawCount；实际去处一律由 S16 + DirectAssignSelect 决定。
		RequestedAssignCount = !Input.AssignTargetSeats.IsEmpty() ? Input.AssignTargetSeats.Num() : Input.DrawCount;
		const int32 MaxAssign = AuthInst->Spec.MaxAssignDrawCount;
		if (RequestedAssignCount <= 0)
		{
			OutError = TEXT("直接分配摸牌数量必须大于 0");
			return false;
		}
		if (MaxAssign <= 0 || RequestedAssignCount > MaxAssign)
		{
			OutError = FString::Printf(TEXT("直接分配摸牌数量 %d 超过规则授权上限 %d"), RequestedAssignCount, MaxAssign);
			return false;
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
	Ctx.GongxinHeldCardId = FixedGongxinCardId;
	Ctx.DirectAssignRequestedCount = RequestedAssignCount;
	uint64 EvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::SpecialInteraction, ParentEv, PoolIdx, PoolGen, true, EvId, OutError, false, bIsNewRoot))
	{
		return false;
	}
	if (Input.Kind == EHKSpecialInteractionKind::Pindian)
	{
		LastRevealedPindianCardIds.Reset();
	}
	else if (Input.Kind == EHKSpecialInteractionKind::Gongxin)
	{
		LastRevealedGongxinCardId = FHeroKillEntityCard::InvalidEntityCardId;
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
			LastRevealedPindianCardIds = { Ctx->ActorSealedCardId, Ctx->TargetSealedCardId };
			LastPindianWinnerSeat = (ARank > TRank) ? Ctx->Input.ActorSeat : ((TRank > ARank) ? Ctx->Input.TargetSeat : INDEX_NONE);
			ExecutionLog.Add(FString::Printf(TEXT("PindianRevealed:ActorCard=%d:TargetCard=%d:ActorRank=%d:TargetRank=%d:Winner=%d"),
				Ctx->ActorSealedCardId, Ctx->TargetSealedCardId, ARank, TRank, LastPindianWinnerSeat));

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
		// Step 0：目标先猜花色并锁定发布唯一 S14（猜前严禁移动发动者手牌或暴露任何花色信息）。
		if (FrameStack[FrameIdx].Step == 0U)
		{
			if (!Ctx->bGongxinGuessed)
			{
				if (!IsSeatAlive(Ctx->Input.ActorSeat) || !IsSeatAlive(Ctx->Input.TargetSeat)
					|| Zones.GetHandCards(Ctx->Input.ActorSeat).IsEmpty())
				{
					return EHKStepOutcome::Completed;
				}
				Ctx->bWaitingDecision = true;
				Ctx->WaitingSeat = Ctx->Input.TargetSeat;
				OpenFlowRequest(FrameEventId, Ctx->Input.TargetSeat, EHKFlowRequestKind::GongxinGuessSuit, false, TEXT("GongxinGuess"), {});
				return EHKStepOutcome::WaitingInput;
			}

			FHKFactParticipants P14;
			P14.ActorSeat = Ctx->Input.TargetSeat;
			P14.AffectedSeat = Ctx->Input.ActorSeat;
			P14.TurnOwnerSeat = TurnOwnerSeat;
			FString Err;
			FrameStack[FrameIdx].Step = 1U;
			if (!PublishSingleFact(EHKAtomicMoment::S14, EHKUnitKind::PerOpportunity, 0ULL, P14,
				static_cast<int32>(Ctx->GongxinGuessedSuit), TEXT("GongxinGuessLocked"), FrameParentId, FrameEventId, 0ULL, true, true, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}

		// Step 1：从发动者手牌盲抽 1 张暂存至结算区；先存游标再派移牌窗，交出最后手牌触强运补牌后不得换牌。
		if (FrameStack[FrameIdx].Step == 1U)
		{
			const TArray<int32>& ActorHand = Zones.GetHandCards(Ctx->Input.ActorSeat);
			if (ActorHand.IsEmpty())
			{
				return EHKStepOutcome::Completed;
			}
			int32 PickedId = Ctx->GongxinHeldCardId;
			if (PickedId == FHeroKillEntityCard::InvalidEntityCardId || !ActorHand.Contains(PickedId))
			{
				if (ActorHand.Num() == 1)
				{
					PickedId = ActorHand[0];
				}
				else
				{
					uint32 RandIdx = 0U;
					if (!Rng.GetShuffleStream().TryNextUniform(static_cast<uint64>(ActorHand.Num()), RandIdx))
					{
						SealFault(EHKFaultCode::InternalWriteFailure, TEXT("GongxinBlindPick"), TEXT("攻心盲抽随机采样失败"));
						return EHKStepOutcome::Faulted;
					}
					PickedId = ActorHand[static_cast<int32>(RandIdx)];
				}
			}
			const FHeroKillEntityCard* PickedCard = Zones.FindEntityCard(PickedId);
			if (!PickedCard || PickedCard->Location.Zone != EHeroKillCardZone::Hand || PickedCard->Location.OwnerSeat != Ctx->Input.ActorSeat)
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("GongxinBlindPick"), TEXT("攻心盲抽实体牌不在发动者手牌区"));
				return EHKStepOutcome::Faulted;
			}
			Ctx->GongxinHeldCardId = PickedId;
			const int32 ActorSeatVal = Ctx->Input.ActorSeat;
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = ActorSeatVal; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::ProvideCard; MoveIn.ReasonTag = TEXT("GongxinHoldSettlement");
			FHeroKillCardMoveItem It; It.EntityCardId = PickedId; It.FromLocation = PickedCard->Location; It.ToLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
			MoveIn.BatchRequest.Items.Add(It);
			FHKCardMoveWriteResult Res;
			FString Err;
			FrameStack[FrameIdx].Step = 2U;
			if (!CommitCardMove(MoveTemp(MoveIn), true, Res, Err))
			{
				if (Outcome != EHKBattleOutcome::Faulted)
				{
					SealFault(EHKFaultCode::InternalWriteFailure, TEXT("GongxinHoldMove"), Err);
				}
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}

		// Step 2：按发动者有效花色揭示并发布唯一 S15，同时向全席观察者公开暂存牌。
		if (FrameStack[FrameIdx].Step == 2U)
		{
			const FHeroKillEntityCard* C = Zones.FindEntityCard(Ctx->GongxinHeldCardId);
			const EHeroKillCardSuit EffSuit = C ? ResolveEffectiveSuitForSeat(C->Suit, Ctx->Input.ActorSeat) : EHeroKillCardSuit::None;
			Ctx->bGongxinRevealed = true;
			LastRevealedGongxinCardId = Ctx->GongxinHeldCardId;
			Ctx->bGongxinGuessMatched = (C != nullptr && EffSuit == Ctx->GongxinGuessedSuit);
			ExecutionLog.Add(FString::Printf(TEXT("GongxinRevealed:Card=%d:EffectiveSuit=%d:GuessedSuit=%d:Matched=%d"),
				Ctx->GongxinHeldCardId, static_cast<int32>(EffSuit), static_cast<int32>(Ctx->GongxinGuessedSuit), Ctx->bGongxinGuessMatched ? 1 : 0));

			FHKFactParticipants P15;
			P15.ActorSeat = Ctx->Input.ActorSeat;
			P15.AffectedSeat = Ctx->Input.TargetSeat;
			P15.TurnOwnerSeat = TurnOwnerSeat;
			FString Err;
			FrameStack[FrameIdx].Step = 3U;
			if (!PublishSingleFact(EHKAtomicMoment::S15, EHKUnitKind::PerOpportunity, 0ULL, P15,
				Ctx->bGongxinGuessMatched ? 1 : 0,
				Ctx->bGongxinGuessMatched ? TEXT("GongxinRevealMatched") : TEXT("GongxinRevealMissed"),
				FrameParentId, FrameEventId, 0ULL, true, true, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}

		// Step 3：猜对无伤；猜错造成 1 点 IndependentSkill 独立伤（暂存牌不作为致伤底牌）。
		if (FrameStack[FrameIdx].Step == 3U)
		{
			FrameStack[FrameIdx].Step = 4U;
			if (!Ctx->bGongxinGuessMatched && IsSeatAlive(Ctx->Input.TargetSeat))
			{
				Ctx->bWaitingGongxinDamage = true;
				FHKDamageInput Dmg;
				Dmg.SourceSeat = Ctx->Input.ActorSeat;
				Dmg.TargetSeat = Ctx->Input.TargetSeat;
				Dmg.Category = EHKDamageCategory::IndependentSkill;
				Dmg.BaseAmount = 1;
				Dmg.ParentEventId = FrameEventId;
				uint64 DmgEv = 0ULL;
				FString DmgErr;
				if (!BeginDamageInternal(Dmg, true, DmgEv, DmgErr))
				{
					if (Outcome != EHKBattleOutcome::Faulted)
					{
						SealFault(EHKFaultCode::InternalWriteFailure, TEXT("GongxinDamage"), DmgErr);
					}
					return EHKStepOutcome::Faulted;
				}
				if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
				if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
				if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
				Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
				if (!Ctx) return EHKStepOutcome::Faulted;
			}
		}

		// Step 4：终局优先停派；非终局时目标存活（含濒死救回）交目标手牌，目标死亡退发动者手牌。
		if (FrameStack[FrameIdx].Step == 4U)
		{
			if (Outcome != EHKBattleOutcome::InProgress)
			{
				return EHKStepOutcome::Terminal;
			}
			FrameStack[FrameIdx].Step = 5U;
			if (Ctx->GongxinHeldCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				const FHeroKillEntityCard* C = Zones.FindEntityCard(Ctx->GongxinHeldCardId);
				if (C && C->Location.Zone == EHeroKillCardZone::Settlement)
				{
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx->Input.ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::SettlementFinish;
					FHeroKillCardMoveItem It;
					It.EntityCardId = Ctx->GongxinHeldCardId;
					It.FromLocation = C->Location;
					if (IsSeatAlive(Ctx->Input.TargetSeat))
					{
						MoveIn.ReasonTag = TEXT("GongxinGrantToTarget");
						It.ToLocation = FHeroKillCardLocation::MakeHand(Ctx->Input.TargetSeat);
					}
					else if (IsSeatAlive(Ctx->Input.ActorSeat))
					{
						MoveIn.ReasonTag = TEXT("GongxinReturnToActor");
						It.ToLocation = FHeroKillCardLocation::MakeHand(Ctx->Input.ActorSeat);
					}
					else
					{
						MoveIn.ReasonTag = TEXT("GongxinDiscardBothDead");
						It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
					}
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					FString MoveErr;
					if (!CommitCardMove(MoveTemp(MoveIn), true, Res, MoveErr))
					{
						if (Outcome != EHKBattleOutcome::Faulted)
						{
							SealFault(EHKFaultCode::InternalWriteFailure, TEXT("GongxinFinalMove"), MoveErr);
						}
						return EHKStepOutcome::Faulted;
					}
					if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
					if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
					if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
				}
			}
		}
		return EHKStepOutcome::Completed;
	}

	if (Ctx->Input.Kind == EHKSpecialInteractionKind::DirectAssignDraw)
	{
		// Step 0：按 DrawCount 直接摸入私密暂存区（不中转发动者手牌，不产假 M07，支持跨弃牌堆回收）。
		if (FrameStack[FrameIdx].Step == 0U)
		{
			const int32 ActorSeatVal = Ctx->Input.ActorSeat;
			const int32 ReqCount = Ctx->DirectAssignRequestedCount;
			FHKDrawWriteInput DIn;
			DIn.BattleId = BattleId; DIn.RootEventId = CurrentRootEventId; DIn.ParentEventId = FrameEventId; DIn.EventId = NextEventId++;
			DIn.BusinessBatchId = NextBatchId++; DIn.CommitSeq = NextCommitSeq++;
			DIn.ActorSeat = ActorSeatVal; DIn.BeneficiarySeat = ActorSeatVal; DIn.TurnOwnerSeat = TurnOwnerSeat;
			DIn.RequestedCount = ReqCount;
			DIn.Reason = EHKCardMoveReason::DirectAssignDraw;
			DIn.DestinationKind = EHKDrawDestinationKind::SettlementPrivateAssign;
			DIn.SettlementEventId = FrameEventId;
			DIn.ReasonTag = TEXT("DirectAssignPrivateDraw");
			FHKCardMoveWriteResult Res;
			FString DrawErr;
			FrameStack[FrameIdx].Step = 1U;
			if (!CommitDrawCards(MoveTemp(DIn), true, Res, DrawErr))
			{
				if (Outcome != EHKBattleOutcome::Faulted)
				{
					SealFault(EHKFaultCode::InternalWriteFailure, TEXT("DirectAssignPrivateDraw"), DrawErr);
				}
				return EHKStepOutcome::Faulted;
			}
			Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			Ctx->PendingDrawnIds = Res.DrawnEntityIds;
			Ctx->bDirectAssignDrawn = true;
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		}

		// Step 1：双堆耗尽 0 张不故障、不挂起、不发 S16/S17；实得 K>=1 张时发布唯一 S16。
		if (FrameStack[FrameIdx].Step == 1U)
		{
			if (Ctx->PendingDrawnIds.IsEmpty())
			{
				return EHKStepOutcome::Completed;
			}
			FHKFactParticipants P16;
			P16.ActorSeat = Ctx->Input.ActorSeat;
			P16.AffectedSeat = Ctx->Input.ActorSeat;
			P16.TurnOwnerSeat = TurnOwnerSeat;
			FString Err;
			FrameStack[FrameIdx].Step = 2U;
			if (!PublishSingleFact(EHKAtomicMoment::S16, EHKUnitKind::PerOpportunity, 0ULL, P16,
				Ctx->PendingDrawnIds.Num(), TEXT("DirectAssignSelect"), FrameParentId, FrameEventId, 0ULL, true, true, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}

		// Step 2：挂起等待发动者提交合法分配目标数组。
		if (FrameStack[FrameIdx].Step == 2U)
		{
			if (!Ctx->bDirectAssignChosen)
			{
				TArray<FHKRequestOption> Options;
				Options.Reserve(Ctx->PendingDrawnIds.Num());
				for (int32 CardId : Ctx->PendingDrawnIds)
				{
					FHKRequestOption Opt;
					Opt.OpaqueToken = NextPrivateOpaqueToken++;
					Opt.PublicLabel = TEXT("PrivateAssignCard");
					Opt.Zone = EHeroKillCardZone::Settlement;
					Opt.bPublicCard = false;
					Opt.OptionKey = FString::Printf(TEXT("Card:%d"), CardId);
					Options.Add(MoveTemp(Opt));
				}
				Ctx->bWaitingDecision = true;
				Ctx->WaitingSeat = Ctx->Input.ActorSeat;
				OpenFlowRequest(FrameEventId, Ctx->Input.ActorSeat, EHKFlowRequestKind::DirectAssignSelect, false, TEXT("DirectAssignSelect"), MoveTemp(Options));
				return EHKStepOutcome::WaitingInput;
			}
			FrameStack[FrameIdx].Step = 3U;
		}

		// Step 3：按实际去处整批直入目标手牌（产 M11/M12/M06，不经发动者手牌中转，不产假 M07）。
		if (FrameStack[FrameIdx].Step == 3U)
		{
			const int32 ActorSeatVal = Ctx->Input.ActorSeat;
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = ActorSeatVal; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::DirectAssignDraw;
			MoveIn.ReasonTag = TEXT("DirectAssignDeliver");
			for (int32 i = 0; i < Ctx->PendingDrawnIds.Num(); ++i)
			{
				const int32 CardId = Ctx->PendingDrawnIds[i];
				const int32 RecvSeat = Ctx->ChosenAssignTargets[i];
				const FHeroKillEntityCard* C = Zones.FindEntityCard(CardId);
				if (!C || C->Location.Zone != EHeroKillCardZone::Settlement || !IsSeatAlive(RecvSeat))
				{
					SealFault(EHKFaultCode::InternalWriteFailure, TEXT("DirectAssignDeliver"), TEXT("直接分配暂存牌已失效或目标席已阵亡"));
					return EHKStepOutcome::Faulted;
				}
				FHeroKillCardMoveItem It;
				It.EntityCardId = CardId;
				It.FromLocation = C->Location;
				It.ToLocation = FHeroKillCardLocation::MakeHand(RecvSeat);
				MoveIn.BatchRequest.Items.Add(It);
			}
			FHKCardMoveWriteResult Res;
			FString MoveErr;
			FrameStack[FrameIdx].Step = 4U;
			if (!CommitCardMove(MoveTemp(MoveIn), true, Res, MoveErr))
			{
				if (Outcome != EHKBattleOutcome::Faulted)
				{
					SealFault(EHKFaultCode::InternalWriteFailure, TEXT("DirectAssignDeliver"), MoveErr);
				}
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = SpecialInterPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}

		// Step 4：每批发布唯一一次 S17（分配完成）。
		if (FrameStack[FrameIdx].Step == 4U)
		{
			FHKFactParticipants P17;
			P17.ActorSeat = Ctx->Input.ActorSeat;
			P17.AffectedSeat = (Ctx->ChosenAssignTargets.Num() == 1) ? Ctx->ChosenAssignTargets[0] : INDEX_NONE;
			P17.TurnOwnerSeat = TurnOwnerSeat;
			FString Err;
			FrameStack[FrameIdx].Step = 5U;
			if (!PublishSingleFact(EHKAtomicMoment::S17, EHKUnitKind::PerBatch, 0ULL, P17,
				Ctx->PendingDrawnIds.Num(), TEXT("DirectAssignCompleted"), FrameParentId, FrameEventId, 0ULL, true, true, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		}
		return EHKStepOutcome::Completed;
	}

	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleSpecialInterDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("特殊交互帧索引无效"); return false; }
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
		if (!Sub.bAccept || !FHeroKillCardAttributeRules::IsConcreteSuit(Sub.ChosenSuit))
		{
			OutError = TEXT("攻心猜花色必须选择合法花色，保留原请求");
			return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->GongxinGuessedSuit = Sub.ChosenSuit;
		Ctx->bGongxinGuessed = true;
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::DirectAssignSelect)
	{
		if (!Sub.bAccept)
		{
			OutError = TEXT("直接分配选择禁止放弃，必须提交合法分配目标，保留原请求");
			return false;
		}
		TArray<int32> Targets = Sub.ChosenTargetSeats;
		if (Targets.IsEmpty() && Sub.ChosenTargetSeat != INDEX_NONE && Ctx->PendingDrawnIds.Num() == 1)
		{
			Targets.Add(Sub.ChosenTargetSeat);
		}
		if (Targets.Num() != Ctx->PendingDrawnIds.Num())
		{
			OutError = FString::Printf(TEXT("直接分配目标数量不符（需要 %d，实际 %d），保留原请求"), Ctx->PendingDrawnIds.Num(), Targets.Num());
			return false;
		}
		for (int32 RecvSeat : Targets)
		{
			if (!IsSeatAlive(RecvSeat))
			{
				OutError = FString::Printf(TEXT("直接分配包含越界或已阵亡目标席 %d，保留原请求"), RecvSeat);
				return false;
			}
		}
		for (int32 CardId : Ctx->PendingDrawnIds)
		{
			const FHeroKillEntityCard* C = Zones.FindEntityCard(CardId);
			if (!C || C->Location.Zone != EHeroKillCardZone::Settlement)
			{
				OutError = TEXT("直接分配暂存牌不在结算区，保留原请求");
				return false;
			}
		}
		Ctx->ChosenAssignTargets = MoveTemp(Targets);
		Ctx->bDirectAssignChosen = true;
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		return true;
	}

	OutError = TEXT("特殊交互帧未识别的请求种类");
	return false;
}
