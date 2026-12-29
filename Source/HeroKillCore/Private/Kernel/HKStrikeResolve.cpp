// 版权与工程归属：HeroKill
// 职责：处理攻击目标、防御及应答，依赖战斗内核帧与来源状态，随攻击帧结清。
// 依赖：HKBattleFlowKernel.h、HKPrecheckService.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKStrikeFlowInternal
{
	static bool IsCardAllowedByWhitelist(const FString& CardId, const TArray<FString>& Whitelist, EHKCardRole NativeRole)
	{
		if (Whitelist.Num() == 0)
		{
			return NativeRole == EHKCardRole::Dodge;
		}
		for (const FString& Allowed : Whitelist)
		{
			if (Allowed.Len() == CardId.Len() && Allowed.Equals(CardId, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	}
}

EHKStepOutcome FHKBattleFlowKernel::StepStrikeFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const uint64 FrameParentId = FrameStack[FrameIdx].ParentEventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FStrikeContext* Ctx = StrikePool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepStrikeFrame"), TEXT("攻击帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		const uint64 ChildEv = FrameStack[FrameIdx].ChildResultEventId;
		const bool bChildOk = FrameStack[FrameIdx].bChildSucceeded;
		const int32 ChildVal = FrameStack[FrameIdx].ChildNumericValue;
		FrameStack[FrameIdx].bHasChildResult = false;
		if (Ctx->bWaitingArmorJudge && ChildEv == Ctx->ActiveArmorJudgeEventId)
		{
			Ctx->bWaitingArmorJudge = false;
			Ctx->ActiveArmorJudgeEventId = 0ULL;
			FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
			Item.bArmorTriedThisOpportunity = true;
			if (bChildOk && ChildVal == static_cast<int32>(EHKJudgmentOutcome::Matched))
			{
				++Item.ProvidedDodgeCount;
				Item.bArmorTriedThisOpportunity = false;
				ExecutionLog.Add(FString::Printf(TEXT("StrikeArmorDodgeSuccess:Target=%d:Count=%d"), Item.CurrentTargetSeat, Item.ProvidedDodgeCount));
			}
			else
			{
				ExecutionLog.Add(FString::Printf(TEXT("StrikeArmorDodgeFail:Target=%d:Outcome=%d"), Item.CurrentTargetSeat, ChildVal));
			}
		}
		else if (Ctx->ActivePreventDiscardEventId != 0ULL && ChildEv == Ctx->ActivePreventDiscardEventId)
		{
			Ctx->ActivePreventDiscardEventId = 0ULL;
			Ctx->FinishTarget(EHKStrikeTargetOutcome::HitPrevented);
		}
		else if (Ctx->ActiveDamageEventId != 0ULL && ChildEv == Ctx->ActiveDamageEventId)
		{
			Ctx->ActiveDamageEventId = 0ULL;
			if (Ctx->ConfirmedSealSnapshot.OrderedAppendedEffectIds.Num() > 0)
			{
				const FHKSealEffectiveSnapshot SnapCopy = Ctx->ConfirmedSealSnapshot;
				const int32 AttSeatVal = Ctx->Input.AttackerSeat;
				const int32 TgtSeatVal = Ctx->Targets[Ctx->CurrentTargetIdx].CurrentTargetSeat;
				bool bAppPushed = false;
				FString StopReason;
				ExecuteNextAppendedSubEffectInBattle(SnapCopy, Ctx->AppendedEffectCursor, AttSeatVal, TgtSeatVal, FrameEventId, bAppPushed, StopReason);
				if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
				if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
				if (bAppPushed || HasPushedChildAbove(FrameIdx, FrameEventId))
				{
					return EHKStepOutcome::PushedChild;
				}
				Ctx = StrikePool.Find(PoolIdx, PoolGen);
				if (!Ctx) return EHKStepOutcome::Faulted;
			}
			Ctx->FinishTarget(EHKStrikeTargetOutcome::HitDamaged);
		}
		else if (Ctx->AppendedEffectCursor > 0
			&& Ctx->AppendedEffectCursor < Ctx->ConfirmedSealSnapshot.OrderedAppendedEffectIds.Num()
			&& Ctx->Targets.IsValidIndex(Ctx->CurrentTargetIdx))
		{
			const FHKSealEffectiveSnapshot SnapCopy = Ctx->ConfirmedSealSnapshot;
			const int32 AttSeatVal = Ctx->Input.AttackerSeat;
			const int32 TgtSeatVal = Ctx->Targets[Ctx->CurrentTargetIdx].CurrentTargetSeat;
			bool bAppPushed = false;
			FString StopReason;
			ExecuteNextAppendedSubEffectInBattle(SnapCopy, Ctx->AppendedEffectCursor, AttSeatVal, TgtSeatVal, FrameEventId, bAppPushed, StopReason);
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (bAppPushed || HasPushedChildAbove(FrameIdx, FrameEventId))
			{
				return EHKStepOutcome::PushedChild;
			}
			Ctx = StrikePool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			Ctx->FinishTarget(EHKStrikeTargetOutcome::HitDamaged);
		}
		else if (Ctx->AppendedEffectCursor > 0
			&& Ctx->AppendedEffectCursor >= Ctx->ConfirmedSealSnapshot.OrderedAppendedEffectIds.Num()
			&& Ctx->Targets.IsValidIndex(Ctx->CurrentTargetIdx)
			&& Ctx->Targets[Ctx->CurrentTargetIdx].Outcome == EHKStrikeTargetOutcome::Pending)
		{
			Ctx->FinishTarget(EHKStrikeTargetOutcome::HitDamaged);
		}
	}
	if (!Ctx->bA02Dispatched && Ctx->A02Cursor < Ctx->Targets.Num())
	{
		Ctx->A02Cursor = Ctx->Targets.Num();
		const int32 AttSeatVal = Ctx->Input.AttackerSeat;
		const FString EffCardVal = Ctx->Input.EffectiveCardId;
		FHKFactParticipants AP;
		AP.ActorSeat = AttSeatVal;
		AP.AffectedSeat = Ctx->Targets.Num() == 1 ? Ctx->Targets[0].CurrentTargetSeat : INDEX_NONE;
		FString A02Err;
		if (!PublishSingleFact(EHKAtomicMoment::A02, EHKUnitKind::PerCard, FrameEventId, AP, Ctx->Targets.Num(), EffCardVal, FrameParentId, FrameEventId, 0ULL, true, true, A02Err))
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
	// 攻击号在首个目标进入防御前固定，追击与借刀各有独立攻击号。
	if (!Ctx->bA02Dispatched)
	{
		Ctx->bA02Dispatched = true;
		FHKFactParticipants P;
		P.ActorSeat = P.OriginalSourceSeat = Ctx->Input.AttackerSeat;
		P.AffectedSeat = Ctx->Targets.Num() == 1 ? Ctx->Targets[0].CurrentTargetSeat : INDEX_NONE;
		FString Error;
		if (!PublishSingleFact(EHKAtomicMoment::A07, EHKUnitKind::PerCard, FrameEventId, P,
			static_cast<int32>(Ctx->Input.UsageKind), Ctx->Input.EffectiveCardId,
			FrameParentId, FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
	}
	while (true)
	{
		if (Ctx->TargetEndCursor < Ctx->CurrentTargetIdx)
		{
			const auto& Finished = Ctx->Targets[Ctx->TargetEndCursor++];
			if (Finished.bTargetStarted)
			{
				FHKFactParticipants P;
				P.ActorSeat = Ctx->Input.AttackerSeat;
				P.AffectedSeat = Finished.CurrentTargetSeat;
				P.TargetItemId = Finished.TargetItemId;
				FString Error;
				if (!PublishSingleFact(EHKAtomicMoment::C11, EHKUnitKind::PerTargetItem, P.TargetItemId, P,
					1, Ctx->Input.EffectiveCardId, FrameParentId, FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
				if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			}
		}
		if (Ctx->CurrentTargetIdx >= Ctx->Targets.Num()) break;
		FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
		if (Item.bFullDodgeLocked && Item.bFullDodgeDispatched)
		{
			Ctx->FinishTarget(EHKStrikeTargetOutcome::FullyDodged);
			continue;
		}
		if (!IsSeatAlive(Ctx->Input.AttackerSeat) && !Item.bB289SurviveSourceDeath)
		{
			Ctx->FinishTarget(EHKStrikeTargetOutcome::SkippedByRule);
			continue;
		}
		if (!IsSeatAlive(Item.CurrentTargetSeat))
		{
			Ctx->FinishTarget(EHKStrikeTargetOutcome::SkippedByRule);
			continue;
		}
		if (!Item.bMenShenChecked)
		{
			Item.bMenShenChecked = true;
			int32 MenShenSeat = INDEX_NONE;
			for (int32 Off = 0; Off < SeatCount; ++Off)
			{
				const int32 S = GetSeatOffsetOrder(TurnOwnerSeat, Off);
				if (S == Item.CurrentTargetSeat || S == Ctx->Input.AttackerSeat || !IsSeatAlive(S))
				{
					continue;
				}
				const FHKSeatCombatProfile Prof = GetProfile(S);
				if (Prof.MenShenProtectedSeat == Item.CurrentTargetSeat)
				{
					MenShenSeat = S;
					break;
				}
			}
			if (MenShenSeat != INDEX_NONE)
			{
				Ctx->LastSpecifiedSeat = Item.CurrentTargetSeat;
				Item.CurrentTargetSeat = MenShenSeat;
				Item.TransferVisitedSeats.Add(MenShenSeat);
				const FHKSeatCombatProfile AttProfile = GetProfile(Ctx->Input.AttackerSeat);
				Item.bSnapshotForceHit = (AttProfile.bHasBaoTouSnapshot && Zones.GetHandCards(MenShenSeat).Num() <= AttProfile.BaoTouHandThreshold);
				EvaluateStrikeTargetDefenseMarks(*Ctx, Item);
				ExecutionLog.Add(FString::Printf(TEXT("MenShenMandatoryTakeover:Item=%llu:NewTarget=%d"), Item.TargetItemId, MenShenSeat));
				continue;
			}
		}
		if (Ctx->LastSpecifiedSeat != Item.CurrentTargetSeat)
		{
			const bool bChanged = Ctx->LastSpecifiedSeat != INDEX_NONE;
			const auto Moment = bChanged && Ctx->LastChangedSeat != Item.CurrentTargetSeat
				? EHKAtomicMoment::A05 : EHKAtomicMoment::A03;
			if (Moment == EHKAtomicMoment::A05) Ctx->LastChangedSeat = Item.CurrentTargetSeat;
			else Ctx->LastSpecifiedSeat = Item.CurrentTargetSeat;
			FHKFactParticipants AP;
			AP.ActorSeat = Ctx->Input.AttackerSeat;
			AP.AffectedSeat = Item.CurrentTargetSeat;
			AP.TargetItemId = Item.TargetItemId;
			FString Error;
			if (!PublishSingleFact(Moment, EHKUnitKind::PerTargetItem, Item.TargetItemId,
				AP, 1, Ctx->Input.EffectiveCardId, FrameParentId, FrameEventId, 0ULL, true, true, Error))
				return EHKStepOutcome::Faulted;
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			continue;
		}
		if (!Item.bTransferWindowPublished)
		{
			Item.bTransferWindowPublished = true;
			FHKFactParticipants P;
			P.ActorSeat = P.OriginalSourceSeat = Ctx->Input.AttackerSeat;
			P.AffectedSeat = Item.CurrentTargetSeat;
			P.TargetItemId = Item.TargetItemId;
			FString Error;
			if (!PublishSingleFact(EHKAtomicMoment::A04, EHKUnitKind::PerOpportunity, Item.TransferVisitedSeats.Num(),
				P, 1, Ctx->Input.EffectiveCardId, FrameParentId, FrameEventId, 0, true, true, Error))
				return EHKStepOutcome::Faulted;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			continue;
		}
		if (!Item.bChenYuChecked)
		{
			Item.bChenYuChecked = true;
			if (GetProfile(Item.CurrentTargetSeat).bHasChenYuTransfer)
			{
				Ctx->bWaitingDecision = true;
				OpenFlowRequest(FrameEventId, Item.CurrentTargetSeat, EHKFlowRequestKind::StrikeTargetTransfer, true, TEXT("ChenYuTransfer"), {});
				return EHKStepOutcome::WaitingInput;
			}
		}

		const bool bForceHit = Item.bSnapshotForceHit || Item.bPrecisionForceHit || Ctx->Input.bForceHitByCard;
		EHKAtomicMoment Pending = EHKAtomicMoment::None;
		int32 Amount = 1;
		if (Item.bFullDodgeLocked)
		{
			Item.bFullDodgeDispatched = true;
			Amount = Item.ProvidedDodgeCount;
			Pending = EHKAtomicMoment::A14;
		}
		else if (!Item.bTargetStarted) { Item.bTargetStarted = true; Pending = EHKAtomicMoment::C10; }
		else if (!Item.bTargetLockedPublished) { Item.bTargetLockedPublished = true; Pending = EHKAtomicMoment::A06; }
		else if (!Item.bForceCheckPublished) { Item.bForceCheckPublished = true; Pending = EHKAtomicMoment::A08; }
		else if (!bForceHit && !Item.bShieldCheckPublished) { Item.bShieldCheckPublished = true; Pending = EHKAtomicMoment::A09; }
		else if (Item.bNegatedByColorShield && !Item.bShieldResultPublished) { Item.bShieldResultPublished = true; Pending = EHKAtomicMoment::A10; }
		else if (Item.bNegatedByColorShield && !Item.bTargetNullified) { Item.bTargetNullified = true; Pending = EHKAtomicMoment::C12; }
		else if (!bForceHit && !Item.bNegatedByColorShield && !Item.bDefenseDeclared) { Item.bDefenseDeclared = true; Pending = EHKAtomicMoment::A18; }
		else if (Item.DodgeProvided < Item.ProvidedDodgeCount) { Amount = ++Item.DodgeProvided; Pending = EHKAtomicMoment::A12; }
		else if (Item.bDodgeFailed && !Item.bDodgeFailurePublished) { Item.bDodgeFailurePublished = true; Amount = Item.ProvidedDodgeCount; Pending = EHKAtomicMoment::A13; }
		else if (!bForceHit && !Item.bNegatedByColorShield && Item.DodgeAsked < Item.RequiredDodgeCount && Item.DodgeAsked == Item.ProvidedDodgeCount)
		{
			Amount = ++Item.DodgeAsked;
			Pending = EHKAtomicMoment::A11;
		}
		else if ((bForceHit || Item.bDodgeFailed) && !Item.bStrikeHitPublished)
		{
			Item.bStrikeHitPublished = true;
			Pending = EHKAtomicMoment::A15;
		}
		else if (Item.bStrikeHitPublished && Ctx->Input.bEnablePreventReplace && !Item.bDamageReplacePublished)
		{
			Item.bDamageReplacePublished = true;
			Pending = EHKAtomicMoment::A16;
		}
		if (Pending != EHKAtomicMoment::None)
		{
			FHKFactParticipants P;
			P.ActorSeat = P.OriginalSourceSeat = Ctx->Input.AttackerSeat;
			P.AffectedSeat = Item.CurrentTargetSeat;
			if (Pending == EHKAtomicMoment::A11 || Pending == EHKAtomicMoment::A12 || Pending == EHKAtomicMoment::A13)
				P.ResponderSeat = Item.CurrentTargetSeat;
			P.TargetItemId = Item.TargetItemId;
			FString Error;
			const bool bDodge = Pending == EHKAtomicMoment::A11 || Pending == EHKAtomicMoment::A12;
			if (!PublishSingleFact(Pending, bDodge ? EHKUnitKind::PerOpportunity : EHKUnitKind::PerTargetItem,
				bDodge ? static_cast<uint64>(Amount) : Item.TargetItemId, P, Amount, Ctx->Input.EffectiveCardId,
				FrameParentId, FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			continue;
		}
		if (Item.bNegatedByColorShield)
		{
			ExecutionLog.Add(FString::Printf(TEXT("StrikeNegatedByShield:Item=%llu:Target=%d"), Item.TargetItemId, Item.CurrentTargetSeat));
			Ctx->FinishTarget(EHKStrikeTargetOutcome::NegatedByShield);
			continue;
		}
		if (!bForceHit && Item.ProvidedDodgeCount < Item.RequiredDodgeCount)
		{
			Ctx->bWaitingDecision = true;
			return OpenResponseRequest(FrameEventId, Item.CurrentTargetSeat, EHKFlowRequestKind::StrikeDodge, TEXT("StrikeDodge"));
		}

		if (!bForceHit && Item.ProvidedDodgeCount >= Item.RequiredDodgeCount)
		{
			if (!Item.bAfterDodgeAsked && (Ctx->Input.bAllowFollowupOnFullDodge || Ctx->Input.bAllowForceHitOnFullDodge) && IsSeatAlive(Ctx->Input.AttackerSeat))
			{
				Item.bAfterDodgeAsked = true;
				Ctx->bWaitingDecision = true;
				OpenFlowRequest(FrameEventId, Ctx->Input.AttackerSeat, EHKFlowRequestKind::StrikeAfterDodgeChoice, true, TEXT("AfterFullDodgeChoice"), {});
				return EHKStepOutcome::WaitingInput;
			}
			Item.bFullDodgeLocked = true;
			continue;
		}

		if (Ctx->Input.bEnablePreventReplace && !Item.bPreventAsked && !Item.bDamagePreventedLocked && IsSeatAlive(Ctx->Input.AttackerSeat))
		{
			const int32 TotalTargetCards = Zones.GetHandCards(Item.CurrentTargetSeat).Num()
				+ Zones.GetAllEquipmentCards(Item.CurrentTargetSeat).Num()
				+ Zones.GetJudgmentCards(Item.CurrentTargetSeat).Num();
			if (TotalTargetCards > 0)
			{
				Item.bPreventAsked = true;
				Ctx->bWaitingDecision = true;
				OpenFlowRequest(FrameEventId, Ctx->Input.AttackerSeat, EHKFlowRequestKind::DamagePreventConfirm, true, TEXT("B437PreventReplace"), {});
				return EHKStepOutcome::WaitingInput;
			}
		}

		int32 FinalDmg = Item.BaseDamage + Item.SourceDamageBonus;
		if (Item.bIsThreeAxeStrike)
		{
			FinalDmg = FMath::Max(0, 2 - Item.ProvidedDodgeCount) + Item.SourceDamageBonus;
		}
		if (FinalDmg <= 0)
		{
			Item.bFullDodgeLocked = true;
			continue;
		}
		if (!Item.bDamagePreventedLocked && !Item.bEmpowerProbEvaluated)
		{
			int32 EmpowerBonus = 0;
			if (!EvaluateCombatStrikeEmpowerProb(*Ctx, Item, FrameEventId, EmpowerBonus))
			{
				return EHKStepOutcome::Faulted;
			}
			if (EmpowerBonus > 0)
			{
				Item.SourceDamageBonus += EmpowerBonus;
				FinalDmg += EmpowerBonus;
			}
		}

		FHKDamageInput DmgIn;
		DmgIn.SourceSeat = Ctx->Input.AttackerSeat;
		DmgIn.TargetSeat = Ctx->Targets[Ctx->CurrentTargetIdx].CurrentTargetSeat;
		DmgIn.Category = EHKDamageCategory::Strike;
		DmgIn.BaseAmount = FinalDmg;
		DmgIn.bIgnoreArmor = Item.bIgnoreArmor;
		DmgIn.BackingCardIds = Ctx->Input.BackingCardIds;
		DmgIn.ParentEventId = FrameEventId;
		uint64 DmgEvId = 0ULL;
		FString Err;
		if (!BeginDamageInternal(DmgIn, true, DmgEvId, Err))
		{
			return EHKStepOutcome::Faulted;
		}
		Ctx = StrikePool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
		Ctx->ActiveDamageEventId = DmgEvId;

		return EHKStepOutcome::PushedChild;
	}

	// N2 非终局底牌合法收尾：只回收仍归属本攻击 EventId 的结算区底牌（已被取走的不误弃）。
	if (!FrameStack[FrameIdx].bExitCleaned)
	{
		FrameStack[FrameIdx].bExitCleaned = true;
		const int32 AttSeatVal = Ctx->Input.AttackerSeat;
		FString Err;
		if (!RecycleSettlementCardsForEvent(FrameEventId, AttSeatVal, Err, true))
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
	while (!Ctx->bCardClosed)
	{
		const auto Moment = Ctx->bAttackClosed ? EHKAtomicMoment::C13 : EHKAtomicMoment::A17;
		Ctx->bCardClosed = Ctx->bAttackClosed;
		Ctx->bAttackClosed = true;
		FHKFactParticipants P;
		P.ActorSeat = Ctx->Input.AttackerSeat;
		FString Error;
		if (!PublishSingleFact(Moment, EHKUnitKind::PerCard, FrameEventId, P, Ctx->Targets.Num(),
			Ctx->Input.EffectiveCardId, FrameParentId, FrameEventId, 0, true, true, Error)) return EHKStepOutcome::Faulted;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
	}
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleStrikeDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("攻击帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FStrikeContext* Ctx = StrikePool.Find(PoolIdx, PoolGen);
	if (!Ctx || !Ctx->Targets.IsValidIndex(Ctx->CurrentTargetIdx)) { OutError = TEXT("攻击帧池槽或目标索引无效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::StrikeTargetTransfer)
	{
		if (Sub.bAccept)
		{
			const int32 NewTarget = Sub.ChosenTargetSeat;
			if (!IsSeatAlive(NewTarget) || NewTarget == Ctx->Input.AttackerSeat)
			{
				OutError = TEXT("目标转移对象非法或已阵亡");
				return false;
			}
			FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
			if (Item.TransferVisitedSeats.Contains(NewTarget))
			{
				OutError = TEXT("拒绝循环转移至已访问过的目标席位");
				return false;
			}
			for (int32 idx = 0; idx < Ctx->Targets.Num(); ++idx)
			{
				// B220/B274：禁止转入本牌原始目标或尚未结清的其他目标，但已结清的重叠项不影响下一项独立转移链。
				const bool bOtherPending = (idx > Ctx->CurrentTargetIdx && Ctx->Targets[idx].CurrentTargetSeat == NewTarget);
				const bool bOtherOriginal = (Ctx->Targets[idx].OriginalTargetSeat == NewTarget);
				if (idx != Ctx->CurrentTargetIdx && (bOtherPending || bOtherOriginal))
				{
					OutError = TEXT("沉鱼禁止将目标转入本攻击已锁定的其他目标席位");
					return false;
				}
			}

			const FHKSeatCombatProfile RespProf = GetProfile(Sub.ResponderSeat);
			TSet<int32> ExcludedPayCards;
			const FHeroKillEntityCard* PayCard = nullptr;
			if (RespProf.bChenYuRequiresCard || Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				PayCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
				if (!PayCard || PayCard->Location.OwnerSeat != Sub.ResponderSeat
					|| (PayCard->Location.Zone != EHeroKillCardZone::Hand && PayCard->Location.Zone != EHeroKillCardZone::Equipment))
				{
					OutError = TEXT("沉鱼转移必须支付本人一张合法手牌或装备牌，保留原请求");
					return false;
				}
				ExcludedPayCards.Add(PayCard->EntityCardId);
			}
			int32 EffRange = 1; bool bUnlim = false; int32 RemQ = 0;
			FHKPrecheckService::QueryAttackRangeAndStrikeQuota(Zones, EquipRulesByCardId, Sub.ResponderSeat, ExcludedPayCards, 1, 0, EffRange, bUnlim, RemQ);
			const int32 Dist = FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, EquipRulesByCardId, Sub.ResponderSeat, NewTarget, ExcludedPayCards,
				GetAura(Sub.ResponderSeat, ExcludedPayCards).Offensive + GetAura(NewTarget).Defensive);
			if (Dist == INDEX_NONE || Dist > FMath::Max(1, EffRange + GetAura(Sub.ResponderSeat, ExcludedPayCards).Range))
			{
				OutError = TEXT("沉鱼模拟支付后新目标不在沉鱼发动者真实攻击范围内，保留原请求");
				return false;
			}

			if (PayCard != nullptr)
			{
				FHKCardMoveWriteInput PayIn;
				PayIn.BattleId = BattleId;
				PayIn.RootEventId = CurrentRootEventId;
				PayIn.ParentEventId = FrameEventId;
				PayIn.EventId = NextEventId++;
				PayIn.BusinessBatchId = NextBatchId++;
				PayIn.CommitSeq = NextCommitSeq++;
				PayIn.ActorSeat = Sub.ResponderSeat;
				PayIn.TurnOwnerSeat = TurnOwnerSeat;
				PayIn.Reason = EHKCardMoveReason::CostPayment;
				PayIn.ReasonTag = TEXT("ChenYuTransferCost");
				FHeroKillCardMoveItem MIt;
				MIt.EntityCardId = PayCard->EntityCardId;
				MIt.FromLocation = PayCard->Location;
				MIt.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				PayIn.BatchRequest.Items.Add(MIt);
				FHKCardMoveWriteResult PayRes;
				if (!CommitCardMove(MoveTemp(PayIn), true, PayRes, OutError))
				{
					return false;
				}
				Ctx = StrikePool.Find(PoolIdx, PoolGen);
				if (!Ctx) return false;
			}

			FHKStrikeTargetItem& LiveItem = Ctx->Targets[Ctx->CurrentTargetIdx];
			LiveItem.CurrentTargetSeat = NewTarget;
			LiveItem.bTransferWindowPublished = false;
			LiveItem.bChenYuChecked = false;
			LiveItem.TransferVisitedSeats.Add(NewTarget);
			const FHKSeatCombatProfile AttProfile = GetProfile(Ctx->Input.AttackerSeat);
			LiveItem.bSnapshotForceHit = (AttProfile.bHasBaoTouSnapshot && Zones.GetHandCards(NewTarget).Num() <= AttProfile.BaoTouHandThreshold);
			EvaluateStrikeTargetDefenseMarks(*Ctx, LiveItem);

			ExecutionLog.Add(FString::Printf(TEXT("StrikeTargetTransferred:Item=%llu:NewTarget=%d"), LiveItem.TargetItemId, NewTarget));
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::StrikeDodge)
	{
		FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Item.bDodgeFailed = true;
			Item.RequiredDodgeCount = Item.ProvidedDodgeCount;
			Item.bSnapshotForceHit = true;
			return true;
		}

		if (Sub.bUseArmorZeroBacking)
		{
			if (Item.bIgnoreArmor)
			{
				OutError = TEXT("鱼肠剑无视防具，禁止发动防具判定");
				return false;
			}
			if (!GetProfile(Item.CurrentTargetSeat).bHasArmorDodgeJudge)
			{
				OutError = TEXT("目标未装备防具或国色来源");
				return false;
			}
			if (Item.bArmorTriedThisOpportunity)
			{
				OutError = TEXT("本次需闪机会已尝试过防具判定，禁止重复翻判");
				return false;
			}
			const int32 JudgeSeatVal = Item.CurrentTargetSeat;
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;

			FHKJudgmentInput JIn;
			JIn.JudgeSeat = JudgeSeatVal;
			JIn.ReasonTag = TEXT("ArmorDodgeJudge");
			JIn.RequiredColor = EHeroKillCardColor::Red;
			JIn.ParentEventId = FrameEventId;
			uint64 JudgeEv = 0ULL;
			if (!BeginJudgmentInternal(JIn, true, JudgeEv, OutError))
			{
				return false;
			}
			Ctx = StrikePool.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
			Ctx->bWaitingArmorJudge = true;
			Ctx->ActiveArmorJudgeEventId = JudgeEv;
			return true;
		}

		TArray<const FHeroKillEntityCard*> DodgeCards;
		uint64 MatchedDodgeAuthId = 0ULL;
		const TArray<FString>* DodgeWl = (Ctx->Input.AllowedResponseCardIds.Num() > 0) ? &Ctx->Input.AllowedResponseCardIds : nullptr;
		if (!TryCollectAuthorizedResponseBackingCards(
			Item.CurrentTargetSeat, Sub, EHKCardRole::Dodge, EHKSourceAuthPurpose::DodgeResponse,
			TEXT("CARD_DODGE"), true, DodgeCards, MatchedDodgeAuthId, OutError, 0ULL, DodgeWl))
		{
			return false;
		}

		const int32 TargetSeatVal = Item.CurrentTargetSeat;
		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId;
		MoveIn.RootEventId = CurrentRootEventId;
		MoveIn.ParentEventId = FrameEventId;
		MoveIn.EventId = NextEventId;
		MoveIn.BusinessBatchId = NextBatchId;
		MoveIn.CommitSeq = NextCommitSeq;
		MoveIn.ActorSeat = TargetSeatVal;
		MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::RespondCard;
		MoveIn.ReasonTag = TEXT("StrikeDodgeHand");
		FHKLogicalCardMeta DodgeMeta;
		DodgeMeta.LogicalCardId = MoveIn.EventId;
		DodgeMeta.EffectiveCardId = TEXT("CARD_DODGE");
		DodgeMeta.SourceKey = Sub.ChosenActionKey;
		DodgeMeta.bIsConversion = Sub.bUseVirtualConvert || (DodgeCards.Num() > 1);
		for (const FHeroKillEntityCard* DCard : DodgeCards)
		{
			DodgeMeta.OrderedBackingCardIds.Add(DCard->EntityCardId);
			FHeroKillCardMoveItem MItem;
			MItem.EntityCardId = DCard->EntityCardId;
			MItem.FromLocation = DCard->Location;
			MItem.ToLocation = FHeroKillCardLocation::MakeSettlement(MoveIn.EventId);
			MoveIn.BatchRequest.Items.Add(MItem);
		}
		MoveIn.LogicalCard = DodgeMeta;
		bool bDodgeWinNeeded = false;
		if (!PreviewCardMoveNeedsWindow(MoveIn, true, bDodgeWinNeeded, OutError))
		{
			return false;
		}
		if (bDodgeWinNeeded && !TryReserveBudgetSlots(1, TEXT("StrikeDodgeWindow"), OutError))
		{
			return false;
		}
		MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++;
		MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.LogicalCard->LogicalCardId = MoveIn.EventId;

		FHKCardMoveWriteResult MoveRes;
		if (!CommitCardMove(MoveTemp(MoveIn), true, MoveRes, OutError, bDodgeWinNeeded))
		{
			return false;
		}
		ConsumeSourceAuthorization(MatchedDodgeAuthId);
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx = StrikePool.Find(PoolIdx, PoolGen);
		if (!Ctx) return false;
		Ctx->bWaitingDecision = false;
		++Ctx->Targets[Ctx->CurrentTargetIdx].ProvidedDodgeCount;
		Ctx->Targets[Ctx->CurrentTargetIdx].bArmorTriedThisOpportunity = false;
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::StrikeAfterDodgeChoice)
	{
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			return true;
		}
		if (Sub.ChosenActionKey == TEXT("FollowupSlash") && Ctx->Input.bAllowFollowupOnFullDodge)
		{
			const uint64 FollowupOppSeq = OpenRequest.RequestSeq;
			FHKStrikeActionInput FollowIn;
			FollowIn.AttackerSeat = Ctx->Input.AttackerSeat;
			FollowIn.UsageKind = EHKStrikeUsageKind::FollowupSlash;
			FollowIn.TargetSeats = { Ctx->Targets[Ctx->CurrentTargetIdx].CurrentTargetSeat };
			FollowIn.bIgnoreDistance = true;
			const bool bHasFollowupCards = (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId) || (Sub.ChosenEntityCardIds.Num() > 0);
			if (bHasFollowupCards)
			{
				TArray<const FHeroKillEntityCard*> FollowCards;
				uint64 IgnFollowAuth = 0ULL;
				if (!TryCollectAuthorizedResponseBackingCards(
					Ctx->Input.AttackerSeat, Sub, EHKCardRole::Strike, EHKSourceAuthPurpose::StrikeFollowup,
					TEXT("CARD_STRIKE"), true, FollowCards, IgnFollowAuth, OutError, FollowupOppSeq))
				{
					return false;
				}
				for (const FHeroKillEntityCard* FCard : FollowCards)
				{
					FollowIn.BackingCardIds.Add(FCard->EntityCardId);
				}
				if (Sub.bUseVirtualConvert)
				{
					FollowIn.SourceKey = Sub.ChosenActionKey;
					FollowIn.SourceInstanceId = Sub.ChosenSourceInstanceId;
					FollowIn.SourceGeneration = Sub.ChosenSourceGeneration;
				}
			}
			else
			{
				if (!ValidateSourceAuthorization(Ctx->Input.AttackerSeat, TEXT("FollowupSlash"), Sub.ChosenSourceInstanceId, Sub.ChosenSourceGeneration,
					EHKSourceAuthPurpose::StrikeFollowup, EHKCardRole::Strike, TEXT("CARD_STRIKE"), true, FollowupOppSeq))
				{
					OutError = TEXT("追杀未提供实体杀牌且无授权零底牌来源，保留原请求");
					return false;
				}
				FollowIn.SourceKey = TEXT("FollowupSlash");
				FollowIn.SourceInstanceId = Sub.ChosenSourceInstanceId;
				FollowIn.SourceGeneration = Sub.ChosenSourceGeneration;
			}

			const FHKDecisionRequest SavedReq = OpenRequest;
			const EHKFlowRequestKind SavedFlowKind = OpenFlowRequestKind;
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;

			uint64 NewEv = 0ULL;
			if (!BeginStrikeInternal(FollowIn, true, NewEv, OutError, nullptr, FollowupOppSeq, false))
			{
				if (Outcome == EHKBattleOutcome::InProgress)
				{
					OpenRequest = SavedReq;
					OpenFlowRequestKind = SavedFlowKind;
					if (FStrikeContext* RefCtx = StrikePool.Find(PoolIdx, PoolGen))
					{
						RefCtx->bWaitingDecision = true;
					}
				}
				return false;
			}
				if (FStrikeContext* RefCtx = StrikePool.Find(PoolIdx, PoolGen))
			{
				RefCtx->Targets[RefCtx->CurrentTargetIdx].bFullDodgeLocked = true;
			}
			return true;
		}
		if (Sub.ChosenActionKey == TEXT("ForceHit") && Ctx->Input.bAllowForceHitOnFullDodge)
		{
			if (Sub.bUseVirtualConvert || Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId || HasExplicitSourceFields(Sub, true))
			{
				OutError = TEXT("闪避后强行命中禁止携带转化标志、实体牌或多余来源字段，保留原请求");
				return false;
			}
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
			Item.bSnapshotForceHit = true;
			Item.SourceDamageBonus += Ctx->Input.ForceHitExtraDamage;

			ExecutionLog.Add(FString::Printf(TEXT("StrikeForceHitSameAttack:Event=%llu:Bonus=%d"), FrameEventId, Item.SourceDamageBonus));
			return true;
		}
		OutError = TEXT("未知的闪避后动作选项，零副作用拒绝并保留原请求");
		return false;
	}

	if (Sub.Kind == EHKFlowRequestKind::DamagePreventConfirm)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		if (!Sub.bAccept)
		{
			return true;
		}
		FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
		Item.bDamagePreventedLocked = true;
		const int32 AttSeatVal = Ctx->Input.AttackerSeat;
		const int32 TgtSeatVal = Item.CurrentTargetSeat;
		const int32 MaxDiscVal = FMath::Max(1, Ctx->Input.PreventReplaceMaxDiscard);

		int32 SDIdx = INDEX_NONE;
		uint32 SDGen = 0U;
		FSeqDiscardContext& SD = SeqDiscardPool.Acquire(SDIdx, SDGen);
		SD.ActorSeat = AttSeatVal;
		SD.TargetSeat = TgtSeatVal;
		SD.MaxCount = MaxDiscVal;
		uint64 SDEv = 0ULL;
		if (!PushFrame(EHKFlowFrameKind::SequentialDiscard, FrameEventId, SDIdx, SDGen, true, SDEv, OutError))
		{
			return false;
		}
		if (FStrikeContext* RefCtx = StrikePool.Find(PoolIdx, PoolGen))
		{
			RefCtx->ActivePreventDiscardEventId = SDEv;
		}
		return true;
	}

	OutError = TEXT("攻击帧未识别的请求种类");
	return false;
}
