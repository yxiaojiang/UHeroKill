// 版权与工程归属：HeroKill
// 职责：实现 Step M4 濒死多轮求药（B81/诀别/吕雉鸩杀/支付子树先结清再回血）与死亡终局确认（B83/先专属交接子树后清余牌与来源）。
// 依赖：HKBattleFlowKernel.h、HKAtomicEventModel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

EHKStepOutcome FHKBattleFlowKernel::StepDyingFrame(FFlowFrame& Frame)
{
	FDyingContext& Ctx = DyingPool[Frame.PoolIndex];
	if (Ctx.bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (Frame.bHasChildResult)
	{
		Frame.bHasChildResult = false;
		// 若是从死亡确认帧返回则直接结束；若是从支付子树或 H15 子窗返回则继续推进濒死帧。
		if (!Ctx.bPendingRecoverAfterPay && !IsSeatAlive(Ctx.DyingSeat))
		{
			return EHKStepOutcome::Completed;
		}
	}

	// 救援支付子树结清后再做实时资格重验并执行实际回血与 H15 子窗（保证支付子树 -> 回血 -> H15 严格有序）。
	if (Ctx.bPendingRecoverAfterPay)
	{
		Ctx.bPendingRecoverAfterPay = false;
		Ctx.PendingRecoverRescuerSeat = INDEX_NONE;
		const int32 HealAmt = FMath::Max(1, Ctx.PendingRecoverAmount);
		Ctx.PendingRecoverAmount = 1;
		if (IsSeatAlive(Ctx.DyingSeat) && Players[Ctx.DyingSeat].CurrentHp <= 0)
		{
			int32 Actual = 0;
			FString RecErr;
			if (!TryRecoverHp(Ctx.DyingSeat, HealAmt, TEXT("DyingRescue"), Actual, RecErr))
			{
				if (Outcome == EHKBattleOutcome::Faulted)
				{
					return EHKStepOutcome::Faulted;
				}
			}
			else if (Actual > 0)
			{
				Ctx.bAnyRecoverThisRound = true;
			}
			if (FrameStack.Last().EventId != Frame.EventId)
			{
				return EHKStepOutcome::PushedChild;
			}
		}
	}

	// 恢复为正即退出濒死，返回父伤害帧恢复延期收益。
	if (Players[Ctx.DyingSeat].CurrentHp > 0)
	{
		ExecutionLog.Add(FString::Printf(TEXT("DyingRecovered:Seat=%d:Hp=%d"), Ctx.DyingSeat, Players[Ctx.DyingSeat].CurrentHp));
		return EHKStepOutcome::Completed;
	}

	// 求药前诀别窗口（若触发诀别则直接跳至死亡确认，不再询问后续求药或谪仙）。
	if (!Ctx.bFarewellAsked && GetProfile(Ctx.DyingSeat).bHasFarewellBeforeRescue)
	{
		Ctx.bFarewellAsked = true;
		Ctx.bWaitingDecision = true;
		OpenFlowRequest(Frame.EventId, Ctx.DyingSeat, EHKFlowRequestKind::DyingFarewell, true, TEXT("DyingFarewell"), {});
		return EHKStepOutcome::WaitingInput;
	}
	if (Ctx.bFarewellTriggered || Ctx.bPoisonKilled)
	{
		FDeathContext DCtx;
		DCtx.bActive = true;
		DCtx.DyingSeat = Ctx.DyingSeat;
		DCtx.KillerSeat = Ctx.bExplicitSourceless ? INDEX_NONE : Ctx.OriginalSourceSeat;
		const int32 DIdx = DeathPool.Add(MoveTemp(DCtx));
		uint64 DeathEv = 0ULL;
		FString Err;
		if (!PushFrame(EHKFlowFrameKind::DeathFinalize, Frame.EventId, DIdx, true, DeathEv, Err))
		{
			return EHKStepOutcome::Faulted;
		}
		return EHKStepOutcome::PushedChild;
	}

	// B81 多轮求药：从回合归属席起逆时针询问（同阵营盟友或吕雉鸩杀破例席）。
	while (Ctx.CursorOffset < SeatCount)
	{
		const int32 CandSeat = GetSeatOffsetOrder(TurnOwnerSeat, Ctx.CursorOffset);
		++Ctx.CursorOffset;
		if (!IsSeatAlive(CandSeat))
		{
			continue;
		}
		const bool bSameFaction = (Players[CandSeat].Faction == Players[Ctx.DyingSeat].Faction);
		const bool bLvZhiException = (CandSeat != Ctx.DyingSeat && GetProfile(CandSeat).bHasLvZhiPoisonKill);
		if (!bSameFaction && !bLvZhiException)
		{
			continue;
		}

		Ctx.bWaitingDecision = true;
		Ctx.WaitingResponderSeat = CandSeat;
		const FString Prompt = bLvZhiException && !bSameFaction ? TEXT("LvZhiPoisonKill")
			: (CandSeat == Ctx.DyingSeat && GetProfile(CandSeat).bHasZheXianSelfRescue ? TEXT("ZheXianOrRescue") : TEXT("DyingRescue"));
		OpenFlowRequest(Frame.EventId, CandSeat, EHKFlowRequestKind::DyingRescue, true, Prompt, {});
		return EHKStepOutcome::WaitingInput;
	}

	// 本轮全部可问席位结束：若本轮存在实际回复且仍 <= 0，按 B81 重开新一轮并清放弃集。
	if (Ctx.bAnyRecoverThisRound && Players[Ctx.DyingSeat].CurrentHp <= 0)
	{
		++Ctx.RescueRound;
		Ctx.CursorOffset = 0;
		Ctx.bAnyRecoverThisRound = false;
		Ctx.DeclinedThisRound.Reset();
		ExecutionLog.Add(FString::Printf(TEXT("DyingNewRound:Seat=%d:Round=%d"), Ctx.DyingSeat, Ctx.RescueRound));
		return EHKStepOutcome::Progressed;
	}

	// 无人救回：进入唯一死亡确认帧。
	FDeathContext DCtx;
	DCtx.bActive = true;
	DCtx.DyingSeat = Ctx.DyingSeat;
	DCtx.KillerSeat = Ctx.bExplicitSourceless ? INDEX_NONE : Ctx.OriginalSourceSeat;
	const int32 DIdx = DeathPool.Add(MoveTemp(DCtx));
	uint64 DeathEv = 0ULL;
	FString Err;
	if (!PushFrame(EHKFlowFrameKind::DeathFinalize, Frame.EventId, DIdx, true, DeathEv, Err))
	{
		return EHKStepOutcome::Faulted;
	}
	return EHKStepOutcome::PushedChild;
}

bool FHKBattleFlowKernel::HandleDyingDecision(FFlowFrame& Frame, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	FDyingContext& Ctx = DyingPool[Frame.PoolIndex];
	if (Sub.Kind == EHKFlowRequestKind::DyingFarewell)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingDecision = false;
		if (Sub.bAccept)
		{
			Ctx.bFarewellTriggered = true;
			ExecutionLog.Add(FString::Printf(TEXT("DyingFarewellTriggered:Seat=%d"), Ctx.DyingSeat));
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::DyingRescue)
	{
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx.bWaitingDecision = false;
			Ctx.DeclinedThisRound.Add(Sub.ResponderSeat);
			return true;
		}

		// 吕雉鸩杀分支：仅收原生实体药，拒绝普通牌与转化；立即打断求药与谪仙且保留原伤害来源。
		if (Sub.bIsLvZhiPoisonKill)
		{
			if (!GetProfile(Sub.ResponderSeat).bHasLvZhiPoisonKill)
			{
				OutError = TEXT("当前应答席不具备鸩杀能力");
				return false;
			}
			if (Sub.bUseVirtualConvert)
			{
				OutError = TEXT("鸩杀仅收原生实体药，拒绝回春转化");
				return false;
			}
			const FHeroKillEntityCard* Peach = Zones.FindEntityCard(Sub.ChosenEntityCardId);
			if (!Peach || Peach->Location.Zone != EHeroKillCardZone::Hand || Peach->Location.OwnerSeat != Sub.ResponderSeat
				|| !IsCardAuthorizedForRole(Sub.ResponderSeat, *Peach, TEXT("Peach"), TEXT(""), false))
			{
				OutError = TEXT("鸩杀必须支付手牌中的原生实体药，非药牌拒绝并保留原请求");
				return false;
			}
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx.bWaitingDecision = false;
			Ctx.bPoisonKilled = true;

			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId;
			MoveIn.RootEventId = CurrentRootEventId;
			MoveIn.ParentEventId = Frame.EventId;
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

		// 普通求药/回春/谪仙回复：实体牌须验原生药或授权转化，零底牌须验谪仙或授权零底牌来源。
		const FHKSeatCombatProfile RespProf = GetProfile(Sub.ResponderSeat);
		if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
		{
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(Sub.ChosenEntityCardId);
			if (!Card || Card->Location.Zone != EHeroKillCardZone::Hand || Card->Location.OwnerSeat != Sub.ResponderSeat)
			{
				OutError = TEXT("救援用药不在应答席手牌中，保留原请求");
				return false;
			}
			if (!IsCardAuthorizedForRole(Sub.ResponderSeat, *Card, TEXT("Peach"), Sub.ChosenActionKey, Sub.bUseVirtualConvert))
			{
				OutError = TEXT("救援所选牌非合法药牌且未获转化授权，保留原请求");
				return false;
			}
			// 核验局内药牌回复定义：Heal<=0 为非法回复定义，在支付前零副作用拒绝并保留原请求。
			int32 DerivedHeal = 1;
			if (const FHKCardEffectParamOverride* HealParam = CardEffectParamsByCardId.Find(Card->CardId))
			{
				if (HealParam->Heal == 0)
				{
					OutError = TEXT("药牌局内回复定义 Heal<=0 非法，写前零副作用拒绝并保留原请求");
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
			MoveIn.ParentEventId = Frame.EventId;
			MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++;
			MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Sub.ResponderSeat;
			MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::UseCard;
			MoveIn.ReasonTag = TEXT("DyingRescuePeach");
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = Card->EntityCardId;
			Item.FromLocation = Card->Location;
			Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			MoveIn.BatchRequest.Items.Add(Item);
			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError))
			{
				return false;
			}
		}
		else
		{
			const bool bZheXianOk = (Sub.ResponderSeat == Ctx.DyingSeat && RespProf.bHasZheXianSelfRescue);
			const bool bZeroSourceOk = !Sub.ChosenActionKey.IsEmpty() && RespProf.AuthorizedZeroBackingSources.Contains(Sub.ChosenActionKey);
			if (!bZheXianOk && !bZeroSourceOk)
			{
				OutError = TEXT("普通求药未提供合法药牌且无谪仙/零底牌救援授权，保留原请求");
				return false;
			}
		}

		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingDecision = false;
		// 仅登记待支付子树结清后的回血续点，不在支付子窗尚未执行时提前调用 TryRecoverHp。
		Ctx.bPendingRecoverAfterPay = true;
		Ctx.PendingRecoverRescuerSeat = Sub.ResponderSeat;
		Ctx.PendingRecoverAmount = 1;
		if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
		{
			if (const FHeroKillEntityCard* PaidCard = Zones.FindEntityCard(Sub.ChosenEntityCardId))
			{
				if (const FHKCardEffectParamOverride* HealParam = CardEffectParamsByCardId.Find(PaidCard->CardId))
				{
					if (HealParam->Heal > 0) Ctx.PendingRecoverAmount = HealParam->Heal;
				}
			}
		}
		return true;
	}

	OutError = TEXT("濒死帧未识别的请求种类");
	return false;
}

EHKStepOutcome FHKBattleFlowKernel::StepDeathFrame(FFlowFrame& Frame)
{
	FDeathContext& Ctx = DeathPool[Frame.PoolIndex];
	if (Frame.bHasChildResult)
	{
		Frame.bHasChildResult = false;
	}

	// Step 0: 唯一死亡确认、发 L09、先判 B83 终局并登记 B132。
	if (Frame.Step == 0U)
	{
		if (Ctx.bConfirmed || !Players.IsValidIndex(Ctx.DyingSeat) || !Players[Ctx.DyingSeat].bAlive)
		{
			return EHKStepOutcome::Completed;
		}
		Ctx.bConfirmed = true;
		Players[Ctx.DyingSeat].bAlive = false;
		CleanupDeadSeatFromRound(Ctx.DyingSeat);

		FHKFactParticipants P;
		P.ActorSeat = Ctx.KillerSeat;
		P.OriginalSourceSeat = Ctx.KillerSeat;
		P.AffectedSeat = Ctx.DyingSeat;
		P.FinalDamagedSeat = Ctx.DyingSeat;
		P.bExplicitSourceless = (Ctx.KillerSeat == INDEX_NONE);
		FString IgnoredErr;
		PublishSingleFact(EHKAtomicMoment::L09, EHKUnitKind::PerOpportunity, 0ULL, P, 0, TEXT("DeathConfirmed"), Frame.EventId, Frame.EventId, 0ULL, false, false, IgnoredErr);

		// 死亡确认先判终局（B83）：真人死亡或阵营全灭立即 AbortClean 截断一切（不专属交接、不清余牌）。
		if (CheckAndTriggerImmediateTerminal())
		{
			return EHKStepOutcome::Terminal;
		}
		if (Ctx.DyingSeat == TurnOwnerSeat)
		{
			bCurrentTurnInterruptedByDeath = true;
		}
		Frame.Step = 1U;
	}

	// Step 1: 非终局先执行专属交接并等待其子树完整结清，绝不在专属子树未结时提前清余牌。
	if (Frame.Step == 1U)
	{
		Frame.Step = 2U;
		if (const int32* Receiver = SpecialDeathTransferTargetBySeat.Find(Ctx.DyingSeat))
		{
			if (IsSeatAlive(*Receiver))
			{
				const TArray<int32> HandCards = Zones.GetHandCards(Ctx.DyingSeat);
				if (HandCards.Num() > 0)
				{
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId;
					MoveIn.RootEventId = CurrentRootEventId;
					MoveIn.ParentEventId = Frame.EventId;
					MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++;
					MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx.DyingSeat;
					MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::GiveGift;
					MoveIn.ReasonTag = TEXT("DeathSpecialTransfer");
					for (int32 CId : HandCards)
					{
						FHeroKillCardMoveItem Item;
						Item.EntityCardId = CId;
						Item.FromLocation = FHeroKillCardLocation::MakeHand(Ctx.DyingSeat);
						Item.ToLocation = FHeroKillCardLocation::MakeHand(*Receiver);
						MoveIn.BatchRequest.Items.Add(Item);
					}
					FHKCardMoveWriteResult Res;
					FString Err;
					if (!CommitCardMove(MoveTemp(MoveIn), true, Res, Err))
					{
						return EHKStepOutcome::Faulted;
					}
					ExecutionLog.Add(FString::Printf(TEXT("DeathSpecialTransfer:From=%d:To=%d:Count=%d"), Ctx.DyingSeat, *Receiver, HandCards.Num()));
					if (FrameStack.Last().EventId != Frame.EventId)
					{
						return EHKStepOutcome::PushedChild;
					}
				}
			}
		}
	}

	// Step 2: 专属子树结清后清理剩余三区全部牌并注销来源。
	if (Frame.Step == 2U)
	{
		Frame.Step = 3U;
		TArray<FHeroKillCardMoveItem> ClearMoves;
		for (int32 CId : Zones.GetHandCards(Ctx.DyingSeat))
		{
			FHeroKillCardMoveItem It; It.EntityCardId = CId; It.FromLocation = FHeroKillCardLocation::MakeHand(Ctx.DyingSeat); It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); ClearMoves.Add(It);
		}
		for (int32 CId : Zones.GetAllEquipmentCards(Ctx.DyingSeat))
		{
			if (const FHeroKillEntityCard* C = Zones.FindEntityCard(CId))
			{
				FHeroKillCardMoveItem It; It.EntityCardId = CId; It.FromLocation = C->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); ClearMoves.Add(It);
			}
		}
		for (int32 CId : Zones.GetJudgmentCards(Ctx.DyingSeat))
		{
			FHeroKillCardMoveItem It; It.EntityCardId = CId; It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx.DyingSeat); It.ToLocation = FHeroKillCardLocation::MakeDiscardPile(); ClearMoves.Add(It);
		}
		if (ClearMoves.Num() > 0)
		{
			FHKCardMoveWriteInput ClearIn;
			ClearIn.BattleId = BattleId;
			ClearIn.RootEventId = CurrentRootEventId;
			ClearIn.ParentEventId = Frame.EventId;
			ClearIn.EventId = NextEventId++;
			ClearIn.BusinessBatchId = NextBatchId++;
			ClearIn.CommitSeq = NextCommitSeq++;
			ClearIn.ActorSeat = Ctx.DyingSeat;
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
		Registry.MarkOwnerDead(Ctx.DyingSeat, NextCommitSeq++);
		if (FrameStack.Last().EventId != Frame.EventId)
		{
			return EHKStepOutcome::PushedChild;
		}
	}

	return EHKStepOutcome::Completed;
}
