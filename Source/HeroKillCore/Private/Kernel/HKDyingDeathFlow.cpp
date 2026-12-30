// 版权与工程归属：HeroKill
// 职责：实现 Step M4 濒死多轮求药（B81/诀别/吕雉鸩杀/支付子树先结清再回血）与死亡终局确认（B83/先专属交接子树后清余牌与来源）。
// 依赖：HKBattleFlowKernel.h、HKAtomicEventModel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::CanSeatLvZhiPoisonKill(int32 ResponderSeat, int32 DyingSeat) const
{
	return IsSeatAlive(ResponderSeat)
		&& IsSeatAlive(DyingSeat)
		&& ResponderSeat != DyingSeat
		&& GetProfile(ResponderSeat).bHasLvZhiPoisonKill
		&& IsInAttackRange(ResponderSeat, DyingSeat, {});
}

bool FHKBattleFlowKernel::CanSeatNormalRescue(int32 ResponderSeat, int32 DyingSeat) const
{
	return IsSeatAlive(ResponderSeat)
		&& IsSeatAlive(DyingSeat)
		&& Players[ResponderSeat].Faction == Players[DyingSeat].Faction;
}

EHKStepOutcome FHKBattleFlowKernel::StepDyingFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FDyingContext* Ctx = Pools.Dying.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepDyingFrame"), TEXT("濒死帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		FrameStack[FrameIdx].bHasChildResult = false;
		// 若是从死亡确认帧返回则直接结束；若是从支付子树或 H15 子窗返回则继续推进濒死帧。
		if (!Ctx->bPendingRecoverAfterPay && !IsSeatAlive(Ctx->DyingSeat))
		{
			return EHKStepOutcome::Completed;
		}
	}

	auto PublishRescueMoment = [&](EHKAtomicMoment Moment, int32 Responder = INDEX_NONE, int32 Amount = 0)
	{
		FHKFactParticipants P;
		P.ActorSeat = Responder == INDEX_NONE ? Ctx->DyingSeat : Responder;
		P.ResponderSeat = Responder;
		P.AffectedSeat = P.FinalDamagedSeat = Ctx->DyingSeat;
		P.OriginalSourceSeat = Ctx->OriginalSourceSeat;
		P.bExplicitSourceless = Ctx->bExplicitSourceless;
		FString Error;
		if (!PublishSingleFact(Moment, EHKUnitKind::PerOpportunity, Ctx->RescueRound, P, Amount,
			TEXT("DyingRescue"), FrameStack[FrameIdx].ParentEventId, FrameEventId, 0, true, true, Error))
		{
			if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("RescueMoment"), Error);
			return EHKStepOutcome::Faulted;
		}
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = Pools.Dying.Find(PoolIdx, PoolGen);
		return Ctx ? EHKStepOutcome::Progressed : EHKStepOutcome::Faulted;
	};

	// 救援支付子树结清后再做实时资格重验并执行实际回血与 H15 子窗（保证支付子树 -> 回血 -> H15 严格有序）。
	if (Ctx->bPendingRecoverAfterPay)
	{
		Ctx->bPendingRecoverAfterPay = false;
		const int32 Rescuer = Ctx->PendingRecoverRescuerSeat;
		Ctx->PendingRecoverRescuerSeat = INDEX_NONE;
		const int32 HealAmt = FMath::Max(1, Ctx->PendingRecoverAmount);
		const int32 DyingSeatVal = Ctx->DyingSeat;
		Ctx->PendingRecoverAmount = 1;
		if (IsSeatAlive(DyingSeatVal) && Players[DyingSeatVal].CurrentHp <= 0)
		{
			int32 Actual = 0;
			FString RecErr;
			if (!ExecuteRecoverHpInCurrentRoot(DyingSeatVal, HealAmt, TEXT("DyingRescue"), FrameEventId, Actual, RecErr))
			{
				if (Outcome == EHKBattleOutcome::Faulted)
				{
					return EHKStepOutcome::Faulted;
				}
			}
			else if (Actual > 0 || HasPushedChildAbove(FrameIdx, FrameEventId))
			{
				if (FDyingContext* Refreshed = Pools.Dying.Find(PoolIdx, PoolGen))
				{
					if (Actual > 0) Refreshed->bAnyRecoverThisRound = true;
					Refreshed->LastHealer = Rescuer;
					Refreshed->LastRecovery = Actual;
					if (!Actual) Refreshed->LastRecovery = -1;
				}
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId))
			{
				return EHKStepOutcome::PushedChild;
			}
			Ctx = Pools.Dying.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
	}

	if (Ctx->LastRecovery < 0)
	{
		Ctx->LastRecovery = 0;
		for (int32 Index = PublishedFacts.Num() - 1; Index >= 0; --Index)
		{
			const auto& Fact = PublishedFacts[Index];
			if (Fact.ParentEventId != FrameEventId) continue;
			if (Fact.Moment == EHKAtomicMoment::H14) break;
			if (Fact.Moment == EHKAtomicMoment::H15)
			{
				Ctx->LastRecovery = Fact.Amount;
				break;
			}
		}
		Ctx->bAnyRecoverThisRound = Ctx->LastRecovery > 0 || Ctx->bAnyRecoverThisRound;
	}
	if (Ctx->LastRecovery > 0)
	{
		const int32 Actual = Ctx->LastRecovery;
		Ctx->LastRecovery = 0;
		const auto Result = PublishRescueMoment(EHKAtomicMoment::L05, Ctx->LastHealer, Actual);
		if (Result != EHKStepOutcome::Progressed) return Result;
	}
	if (Ctx->bRoundStarted && !Ctx->bRoundEnded && (Players[Ctx->DyingSeat].CurrentHp > 0
		|| Ctx->bPoisonKilled || Ctx->CursorOffset >= SeatCount))
	{
		Ctx->bRoundEnded = true;
		const auto Result = PublishRescueMoment(EHKAtomicMoment::L06);
		if (Result != EHKStepOutcome::Progressed) return Result;
	}

	// 恢复为正即退出濒死，返回父伤害帧恢复延期收益。
	if (Players[Ctx->DyingSeat].CurrentHp > 0)
	{
		if (!Ctx->bRescueSucceeded)
		{
			Ctx->bRescueSucceeded = true;
			const auto Result = PublishRescueMoment(EHKAtomicMoment::L07);
			if (Result != EHKStepOutcome::Progressed) return Result;
		}
		ExecutionLog.Add(FString::Printf(TEXT("DyingRecovered:Seat=%d:Hp=%d"), Ctx->DyingSeat, Players[Ctx->DyingSeat].CurrentHp));
		return EHKStepOutcome::Completed;
	}

	// 进入濒死：先发布 L01 事实窗（无监听时零预算开销），再进入诀别与 B81 多轮求药。
	if (FrameStack[FrameIdx].Step == 0U)
	{
		FrameStack[FrameIdx].Step = 1U;
		FHKFactParticipants P01;
		P01.ActorSeat = Ctx->DyingSeat;
		P01.AffectedSeat = Ctx->DyingSeat;
		P01.FinalDamagedSeat = Ctx->DyingSeat;
		P01.OriginalSourceSeat = Ctx->bExplicitSourceless ? INDEX_NONE : Ctx->OriginalSourceSeat;
		P01.TurnOwnerSeat = TurnOwnerSeat;
		FString L01Err;
		if (!PublishSingleFact(EHKAtomicMoment::L01, EHKUnitKind::PerOpportunity, 0ULL, P01, 1,
			TEXT("EnterDying"), FrameStack[FrameIdx].ParentEventId, FrameEventId, 0ULL, true, true, L01Err))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = Pools.Dying.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
		if (Players[Ctx->DyingSeat].CurrentHp > 0)
		{
			ExecutionLog.Add(FString::Printf(TEXT("DyingRecovered:Seat=%d:Hp=%d"), Ctx->DyingSeat, Players[Ctx->DyingSeat].CurrentHp));
			return EHKStepOutcome::Completed;
		}
	}

	if (!Ctx->bRescuePrepared)
	{
		Ctx->bRescuePrepared = true;
		const auto Result = PublishRescueMoment(EHKAtomicMoment::L02);
		if (Result != EHKStepOutcome::Progressed) return Result;
		if (Players[Ctx->DyingSeat].CurrentHp > 0) return EHKStepOutcome::Progressed;
	}

	// 求药前诀别窗口（若触发诀别则直接跳至死亡确认，不再询问后续求药或谪仙）。
	if (!Ctx->bFarewellAsked && GetProfile(Ctx->DyingSeat).bHasFarewellBeforeRescue)
	{
		Ctx->bFarewellAsked = true;
		Ctx->bWaitingDecision = true;
		OpenFlowRequest(FrameEventId, Ctx->DyingSeat, EHKFlowRequestKind::DyingFarewell, true, TEXT("DyingFarewell"), {});
		return EHKStepOutcome::WaitingInput;
	}
	if (!Ctx->bFarewellTriggered && !Ctx->bPoisonKilled && !Ctx->bRoundStarted)
	{
		Ctx->bRoundStarted = true;
		const auto Result = PublishRescueMoment(EHKAtomicMoment::L03);
		if (Result != EHKStepOutcome::Progressed) return Result;
		if (Players[Ctx->DyingSeat].CurrentHp > 0) return EHKStepOutcome::Progressed;
	}

	// B81 多轮求药：从回合归属席起逆时针询问（同阵营盟友或吕雉鸩杀破例席）。
	while (!Ctx->bFarewellTriggered && !Ctx->bPoisonKilled && Ctx->CursorOffset < SeatCount)
	{
		const int32 CandSeat = GetSeatOffsetOrder(TurnOwnerSeat, Ctx->CursorOffset);
		++Ctx->CursorOffset;
		if (!IsSeatAlive(CandSeat))
		{
			continue;
		}
		const bool bCanRescue = CanSeatNormalRescue(CandSeat, Ctx->DyingSeat);
		const bool bLvZhiException = CanSeatLvZhiPoisonKill(CandSeat, Ctx->DyingSeat);
		if (!bCanRescue && !bLvZhiException)
		{
			continue;
		}

		if (Ctx->LastAskedOffset != Ctx->CursorOffset - 1)
		{
			Ctx->LastAskedOffset = --Ctx->CursorOffset;
			const auto Result = PublishRescueMoment(EHKAtomicMoment::L04, CandSeat);
			if (Result != EHKStepOutcome::Progressed) return Result;
			++Ctx->CursorOffset;
		}
		Ctx->bWaitingDecision = true;
		Ctx->WaitingResponderSeat = CandSeat;
		const FString Prompt = bLvZhiException && !bCanRescue ? TEXT("LvZhiPoisonKill")
			: (CandSeat == Ctx->DyingSeat && GetProfile(CandSeat).bHasZheXianSelfRescue ? TEXT("ZheXianOrRescue") : TEXT("DyingRescue"));
		OpenFlowRequest(FrameEventId, CandSeat, EHKFlowRequestKind::DyingRescue, true, Prompt, {});
		return EHKStepOutcome::WaitingInput;
	}

	// 本轮全部可问席位结束：若本轮存在实际回复且仍 <= 0，按 B81 重开新一轮并清放弃集。
	if (Ctx->bRoundStarted && !Ctx->bRoundEnded)
	{
		Ctx->bRoundEnded = true;
		const auto Result = PublishRescueMoment(EHKAtomicMoment::L06);
		if (Result != EHKStepOutcome::Progressed) return Result;
	}
	if (!Ctx->bPoisonKilled && !Ctx->bFarewellTriggered && Ctx->bAnyRecoverThisRound && Players[Ctx->DyingSeat].CurrentHp <= 0)
	{
		++Ctx->RescueRound;
		Ctx->bRoundStarted = Ctx->bRoundEnded = false;
		Ctx->LastAskedOffset = INDEX_NONE;
		Ctx->CursorOffset = 0;
		Ctx->bAnyRecoverThisRound = false;
		Ctx->DeclinedThisRound.Reset();
		ExecutionLog.Add(FString::Printf(TEXT("DyingNewRound:Seat=%d:Round=%d"), Ctx->DyingSeat, Ctx->RescueRound));
		return EHKStepOutcome::Progressed;
	}

	if (!Ctx->bRescueFailed)
	{
		Ctx->bRescueFailed = true;
		const auto Result = PublishRescueMoment(EHKAtomicMoment::L08);
		if (Result != EHKStepOutcome::Progressed) return Result;
	}

	// 无人救回：进入唯一死亡确认帧。
	const int32 DyingSeatVal = Ctx->DyingSeat;
	const int32 KillerSeatVal = Ctx->bExplicitSourceless ? INDEX_NONE : Ctx->OriginalSourceSeat;
	int32 DIdx = INDEX_NONE;
	uint32 DGen = 0U;
	FDeathContext& DCtx = Pools.Death.Acquire(DIdx, DGen);
	DCtx.DyingSeat = DyingSeatVal;
	DCtx.KillerSeat = KillerSeatVal;
	uint64 DeathEv = 0ULL;
	FString Err;
	if (!PushFrame(EHKFlowFrameKind::DeathFinalize, FrameEventId, DIdx, DGen, true, DeathEv, Err))
	{
		return EHKStepOutcome::Faulted;
	}
	return EHKStepOutcome::PushedChild;
}

bool FHKBattleFlowKernel::HandleDyingDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("濒死帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FDyingContext* Ctx = Pools.Dying.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("濒死帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::DyingFarewell)
	{
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		if (Sub.bAccept)
		{
			Ctx->bFarewellTriggered = true;
			ExecutionLog.Add(FString::Printf(TEXT("DyingFarewellTriggered:Seat=%d"), Ctx->DyingSeat));
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::DyingRescue)
	{
		if (!Sub.bAccept)
		{
			RequestState.OpenRequest.Reset();
			RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Ctx->DeclinedThisRound.Add(Sub.ResponderSeat);
			return true;
		}

		// 吕雉鸩杀分支：仅限攻击范围内其他人、仅收原生实体药，拒绝普通牌与转化；立即打断求药与谪仙且保留原伤害来源。
		if (Sub.bIsLvZhiPoisonKill)
		{
			if (!CanSeatLvZhiPoisonKill(Sub.ResponderSeat, Ctx->DyingSeat))
			{
				OutError = TEXT("鸩杀仅限具备能力且攻击范围内包含其他濒死目标时发动，保留原请求");
				return false;
			}
			const FHeroKillEntityCard* Peach = Zones.FindEntityCard(Sub.ChosenEntityCardId);
			if (!Peach || Peach->Location.Zone != EHeroKillCardZone::Hand || Peach->Location.OwnerSeat != Sub.ResponderSeat
				|| !IsCardAuthorizedForRole(Sub.ResponderSeat, *Peach, EHKCardRole::Peach, TEXT(""), false))
			{
				OutError = TEXT("鸩杀必须支付手牌中的原生实体药，非药牌拒绝并保留原请求");
				return false;
			}
			RequestState.OpenRequest.Reset();
			RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Ctx->bPoisonKilled = true;

			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId;
			MoveIn.RootEventId = CurrentRootEventId;
			MoveIn.ParentEventId = FrameEventId;
			MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++;
			MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Sub.ResponderSeat;
			MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::UseCard;
			MoveIn.ReasonTag = TEXT("LvZhiPoisonKill");
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = Peach->EntityCardId;
			Item.FromLocation = Peach->Location;
			Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			MoveIn.BatchRequest.Items.Add(Item);
			FHKCardMoveWriteResult Res;
			return CommitCardMove(MoveTemp(MoveIn), true, Res, OutError);
		}

		// 普通求药/回春/谪仙回复：严格限自救或同阵营友救，禁止敌方借鸩杀窗口冒充普通救援。
		if (!CanSeatNormalRescue(Sub.ResponderSeat, Ctx->DyingSeat))
		{
			OutError = TEXT("敌方席位禁止对濒死目标执行普通救援，保留原请求");
			return false;
		}
		const FHKSeatCombatProfile RespProf = GetProfile(Sub.ResponderSeat);
		int32 DerivedHeal = 1;
		uint64 MatchedRescueAuthId = 0ULL;
		const bool bHasRescueCards = (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId) || (Sub.ChosenEntityCardIds.Num() > 0);
		if (bHasRescueCards)
		{
			TArray<const FHeroKillEntityCard*> RescueCards;
			if (!TryCollectAuthorizedResponseBackingCards(
				Sub.ResponderSeat, Sub, EHKCardRole::Peach, EHKSourceAuthPurpose::DyingRescue,
				TEXT("CARD_PEACH"), false, RescueCards, MatchedRescueAuthId, OutError))
			{
				return false;
			}
			// 原生药按实体牌定义、转化药按生效药（CARD_PEACH）定义统一预检，禁用或 Heal<=0 在支付与扣次前零副作用拒绝。
			const FString& EffectivePeachId = Sub.bUseVirtualConvert ? FString(TEXT("CARD_PEACH")) : RescueCards[0]->CardId;
			if (const FHKCardEffectParamOverride* HealParam = CardEffectParamsByCardId.Find(EffectivePeachId))
			{
				if (!HealParam->bEnabled || HealParam->Heal == 0)
				{
					OutError = TEXT("药牌生效定义已禁用或回复量非法，写前零副作用拒绝并保留原请求");
					return false;
				}
				if (HealParam->Heal > 0)
				{
					DerivedHeal = HealParam->Heal;
				}
			}
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId;
			MoveIn.RootEventId = CurrentRootEventId;
			MoveIn.ParentEventId = FrameEventId;
			MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++;
			MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Sub.ResponderSeat;
			MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::UseCard;
			MoveIn.ReasonTag = TEXT("DyingRescuePeach");
			for (const FHeroKillEntityCard* RCard : RescueCards)
			{
				FHeroKillCardMoveItem Item;
				Item.EntityCardId = RCard->EntityCardId;
				Item.FromLocation = RCard->Location;
				Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				MoveIn.BatchRequest.Items.Add(Item);
			}
			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError))
			{
				return false;
			}
			Ctx = Pools.Dying.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
		}
		else
		{
			const bool bHasSource = HasExplicitSourceFields(Sub);
			if (bHasSource)
			{
				if (!ValidateSourceAuthorization(
					Sub.ResponderSeat, Sub.ChosenActionKey, Sub.ChosenSourceInstanceId, Sub.ChosenSourceGeneration,
					EHKSourceAuthPurpose::DyingRescue, EHKCardRole::Peach, TEXT("CARD_PEACH"), true, RequestState.OpenRequest.RequestSeq, &MatchedRescueAuthId))
				{
					OutError = TEXT("零底牌救援来源未通过授权校验，保留原请求");
					return false;
				}
				if (const FHKCardEffectParamOverride* HealParam = CardEffectParamsByCardId.Find(TEXT("CARD_PEACH")))
				{
					if (!HealParam->bEnabled || HealParam->Heal == 0)
					{
						OutError = TEXT("生效药牌定义已禁用或回复量非法，写前零副作用拒绝并保留原请求");
						return false;
					}
					if (HealParam->Heal > 0)
					{
						DerivedHeal = HealParam->Heal;
					}
				}
			}
			else
			{
				const bool bZheXianOk = (Sub.ResponderSeat == Ctx->DyingSeat && RespProf.bHasZheXianSelfRescue);
				if (!bZheXianOk)
				{
					OutError = TEXT("普通求药未提供合法药牌且无谪仙自救能力，保留原请求");
					return false;
				}
			}
		}
		ConsumeSourceAuthorization(MatchedRescueAuthId);

		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->bPendingRecoverAfterPay = true;
		Ctx->PendingRecoverRescuerSeat = Sub.ResponderSeat;
		Ctx->PendingRecoverAmount = DerivedHeal;
		return true;
	}

	OutError = TEXT("濒死帧未识别的请求种类");
	return false;
}

EHKStepOutcome FHKBattleFlowKernel::StepDeathFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const uint64 FrameParentId = FrameStack[FrameIdx].ParentEventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FDeathContext* Ctx = Pools.Death.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepDeathFrame"), TEXT("死亡帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		FrameStack[FrameIdx].bHasChildResult = false;
	}

	// Step 0: 唯一死亡确认、发 L09、先判 B83 终局并登记 B132。
	if (FrameStack[FrameIdx].Step == 0U)
	{
		if (Ctx->bConfirmed || !Players.IsValidIndex(Ctx->DyingSeat) || !Players[Ctx->DyingSeat].bAlive)
		{
			return EHKStepOutcome::Completed;
		}
		Ctx->bConfirmed = true;
		Players[Ctx->DyingSeat].bAlive = false;
		CleanupDeadSeatFromRound(Ctx->DyingSeat);

		FHKFactParticipants P;
		P.ActorSeat = Ctx->KillerSeat;
		P.OriginalSourceSeat = Ctx->KillerSeat;
		P.AffectedSeat = Ctx->DyingSeat;
		P.FinalDamagedSeat = Ctx->DyingSeat;
		P.bExplicitSourceless = (Ctx->KillerSeat == INDEX_NONE);
		FString IgnoredErr;
		// 死亡确认先判终局（B83）：真人死亡或阵营全灭立即 AbortClean 截断一切（不派 L09 业务窗、不专属交接、不清余牌）。
		if (CheckAndTriggerImmediateTerminal())
		{
			PublishSingleFact(EHKAtomicMoment::L09, EHKUnitKind::PerOpportunity, 0ULL, P, 0, TEXT("DeathConfirmed"), FrameParentId, FrameEventId, 0ULL, false, false, IgnoredErr);
			return EHKStepOutcome::Terminal;
		}
		if (Ctx->DyingSeat == TurnOwnerSeat)
		{
			RootCont.bCurrentTurnInterruptedByDeath = true;
		}
		// 非终局：先标记该席来源离世以生成与 L09 同提交序号的死亡专属快照，再派发 L09 监听窗（仅死亡专属来源豁免存活过滤，普通第三方仍须存活）。
		Registry.MarkOwnerDead(Ctx->DyingSeat, NextCommitSeq);
		FrameStack[FrameIdx].Step = 1U;
		if (!PublishSingleFact(EHKAtomicMoment::L09, EHKUnitKind::PerOpportunity, 0ULL, P, 0, TEXT("DeathConfirmed"), FrameParentId, FrameEventId, 0ULL, true, true, IgnoredErr))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
		Ctx = Pools.Death.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}

	if (FrameStack[FrameIdx].Step == 1U)
	{
		FrameStack[FrameIdx].Step = 2U;
		FHKFactParticipants P;
		P.ActorSeat = P.AffectedSeat = Ctx->DyingSeat;
		P.OriginalSourceSeat = Ctx->KillerSeat;
		P.bExplicitSourceless = Ctx->KillerSeat == INDEX_NONE;
		FString Error;
		if (!PublishSingleFact(EHKAtomicMoment::L10, EHKUnitKind::PerOpportunity, 0, P, 0,
			TEXT("BeforeDeathClear"), FrameParentId, FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = Pools.Death.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}

	// Step 1: 非终局先执行专属交接并等待其子树完整结清，绝不在专属子树未结时提前清余牌。
	if (FrameStack[FrameIdx].Step == 2U)
	{
		FrameStack[FrameIdx].Step = 3U;
		const int32 DyingSeatVal = Ctx->DyingSeat;
		if (const int32* Receiver = SpecialDeathTransferTargetBySeat.Find(DyingSeatVal))
		{
			if (IsSeatAlive(*Receiver))
			{
				const TArray<int32> HandCards = Zones.GetHandCards(DyingSeatVal);
				if (HandCards.Num() > 0)
				{
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId;
					MoveIn.RootEventId = CurrentRootEventId;
					MoveIn.ParentEventId = FrameEventId;
					MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++;
					MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = DyingSeatVal;
					MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::GiveGift;
					MoveIn.ReasonTag = TEXT("DeathSpecialTransfer");
					for (int32 CId : HandCards)
					{
						FHeroKillCardMoveItem Item;
						Item.EntityCardId = CId;
						Item.FromLocation = FHeroKillCardLocation::MakeHand(DyingSeatVal);
						Item.ToLocation = FHeroKillCardLocation::MakeHand(*Receiver);
						MoveIn.BatchRequest.Items.Add(Item);
					}
					const int32 RecvSeatVal = *Receiver;
					FHKCardMoveWriteResult Res;
					FString Err;
					if (!CommitCardMove(MoveTemp(MoveIn), true, Res, Err))
					{
						return EHKStepOutcome::Faulted;
					}
					ExecutionLog.Add(FString::Printf(TEXT("DeathSpecialTransfer:From=%d:To=%d:Count=%d"), DyingSeatVal, RecvSeatVal, HandCards.Num()));
					if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
					if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
					if (HasPushedChildAbove(FrameIdx, FrameEventId))
					{
						return EHKStepOutcome::PushedChild;
					}
					Ctx = Pools.Death.Find(PoolIdx, PoolGen);
					if (!Ctx) return EHKStepOutcome::Faulted;
				}
			}
		}
	}

	// Step 2: 专属子树结清后清理剩余三区全部牌并注销来源。
	if (FrameStack[FrameIdx].Step == 3U)
	{
		FrameStack[FrameIdx].Step = 4U;
		const int32 DyingSeatVal = Ctx->DyingSeat;
		TArray<FHeroKillCardMoveItem> ClearMoves;
		for (int32 CId : Zones.GetHandCards(DyingSeatVal))
		{
			FHeroKillCardMoveItem It; It.EntityCardId = CId; It.FromLocation = FHeroKillCardLocation::MakeHand(DyingSeatVal); It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); ClearMoves.Add(It);
		}
		for (int32 CId : Zones.GetAllEquipmentCards(DyingSeatVal))
		{
			if (const FHeroKillEntityCard* C = Zones.FindEntityCard(CId))
			{
				FHeroKillCardMoveItem It; It.EntityCardId = CId; It.FromLocation = C->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); ClearMoves.Add(It);
			}
		}
		for (int32 CId : Zones.GetJudgmentCards(DyingSeatVal))
		{
			FHeroKillCardMoveItem It; It.EntityCardId = CId; It.FromLocation = FHeroKillCardLocation::MakeJudgment(DyingSeatVal); It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); ClearMoves.Add(It);
		}
		if (ClearMoves.Num() > 0)
		{
			FHKCardMoveWriteInput ClearIn;
			ClearIn.BattleId = BattleId;
			ClearIn.RootEventId = CurrentRootEventId;
			ClearIn.ParentEventId = FrameEventId;
			ClearIn.EventId = NextEventId++;
			ClearIn.BusinessBatchId = NextBatchId++;
			ClearIn.CommitSeq = NextCommitSeq++;
			ClearIn.ActorSeat = DyingSeatVal;
			ClearIn.TurnOwnerSeat = TurnOwnerSeat;
			ClearIn.Reason = EHKCardMoveReason::DeathZoneClear;
			ClearIn.ReasonTag = TEXT("DeathZoneClear");
			ClearIn.BatchRequest.Items = MoveTemp(ClearMoves);
			FHKCardMoveWriteResult Res;
			FString Err;
			if (!CommitCardMove(MoveTemp(ClearIn), true, Res, Err))
			{
				return EHKStepOutcome::Faulted;
			}
		}
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
	}
	if (FrameStack[FrameIdx].Step == 4U)
	{
		FrameStack[FrameIdx].Step = 5U;
		const int32 DyingSeatVal = Ctx->DyingSeat;
		// 非终局死亡清区完成，发布 L11 事实供观测与对账。
		FHKFactParticipants L11Part;
		L11Part.ActorSeat = DyingSeatVal;
		L11Part.AffectedSeat = DyingSeatVal;
		FString L11Err;
		if (!PublishSingleFact(EHKAtomicMoment::L11, EHKUnitKind::PerBatch, static_cast<uint64>(DyingSeatVal), L11Part, 0, TEXT("DeathCleanupComplete"), FrameEventId, 0ULL, 0ULL, true, true, L11Err)) return EHKStepOutcome::Faulted;
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
	}

	return EHKStepOutcome::Completed;
}
