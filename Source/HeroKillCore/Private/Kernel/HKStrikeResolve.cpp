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

void FHKBattleFlowKernel::LockStrikeTargetSnapshots(FStrikeContext& Ctx)
{
	Ctx.Targets.Reset();
	const FHKSeatCombatProfile AttProfile = GetProfile(Ctx.Input.AttackerSeat);
	for (int32 Seat : Ctx.Input.TargetSeats)
	{
		FHKStrikeTargetItem Item;
		Item.TargetItemId = NextTargetItemId++;
		Item.OriginalTargetSeat = Seat;
		Item.CurrentTargetSeat = Seat;
		Item.TransferVisitedSeats.Add(Seat);
		Item.RequiredDodgeCount = Ctx.Input.bIsThreeAxe ? 2 : FMath::Max(1, Ctx.Input.RequiredDodgeCount);
		Item.BaseDamage = Ctx.Input.bIsThreeAxe ? 2 : FMath::Max(1, Ctx.Input.BaseDamage);
		Item.bIsThreeAxeStrike = Ctx.Input.bIsThreeAxe;
		Item.bIgnoreArmor = Ctx.Input.bIgnoreArmor;
		Item.bB289SurviveSourceDeath = Ctx.Input.bB289SingleTargetExempt;
		// 首人响应前按指定时快照锁定所有目标的豹头结果，禁止轮到下一人时才读取其变化后的手牌数。
		if (AttProfile.bHasBaoTouSnapshot && Zones.GetHandCards(Seat).Num() <= AttProfile.BaoTouHandThreshold)
		{
			Item.bSnapshotForceHit = true;
		}
		EvaluateStrikeTargetDefenseMarks(Ctx, Item);
		Ctx.Targets.Add(MoveTemp(Item));
	}
	Ctx.bTargetsLocked = true;
}

void FHKBattleFlowKernel::EvaluateStrikeTargetDefenseMarks(FStrikeContext& Ctx, FHKStrikeTargetItem& Item)
{
	const FHKSeatCombatProfile AttProfile = GetProfile(Ctx.Input.AttackerSeat);
	const FHKSeatCombatProfile TgtProfile = GetProfile(Item.CurrentTargetSeat);

	Item.bPrecisionForceHit = false;
	Item.bNegatedByColorShield = false;

	// 强命优先序：豹头快照 / 按张强命（刺秦红/红杀反击）→ 精准 → 适用颜色盾（无色跳过双盾）。
	const bool bAlreadyForceHit = Item.bSnapshotForceHit || Ctx.Input.bForceHitByCard;
	if (bAlreadyForceHit)
	{
		return;
	}
	if (AttProfile.bHasPrecision)
	{
		if (AttProfile.bPrecisionSucceeds)
		{
			Item.bPrecisionForceHit = true;
			return;
		}
	}
	if (Ctx.EffectiveColor == EHeroKillCardColor::Red && TgtProfile.bHasRedStrikeShield)
	{
		Item.bNegatedByColorShield = true;
	}
	else if (Ctx.EffectiveColor == EHeroKillCardColor::Black && TgtProfile.bHasBlackStrikeShield)
	{
		Item.bNegatedByColorShield = true;
	}
	// 接入统一概率运行期：执行精准（先）与红/黑杀盾（后）的真实概率判定与批内条件推进。
	EvaluateCombatStrikeDefenseProb(Ctx, Item, LastAttackEventId);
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

	while (!Ctx->bA02Dispatched && Ctx->A02Cursor < Ctx->Targets.Num())
	{
		const FHKStrikeTargetItem TItem = Ctx->Targets[Ctx->A02Cursor++];
		const int32 AttSeatVal = Ctx->Input.AttackerSeat;
		const FString EffCardVal = Ctx->Input.EffectiveCardId;
		FHKFactParticipants AP;
		AP.ActorSeat = AttSeatVal;
		AP.AffectedSeat = TItem.CurrentTargetSeat;
		AP.TargetItemId = TItem.TargetItemId;
		FString A02Err;
		if (!PublishSingleFact(EHKAtomicMoment::A02, EHKUnitKind::PerTargetItem, TItem.TargetItemId, AP, 1, EffCardVal, FrameParentId, FrameEventId, 0ULL, true, true, A02Err))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
		Ctx = StrikePool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	Ctx->bA02Dispatched = true;

	while (Ctx->CurrentTargetIdx < Ctx->Targets.Num())
	{
		FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];

		// 完全闪避已最终确定（未改判命中）时发布一次 A14，子树结清后再收束本目标。
		if (Item.bFullDodgeLocked)
		{
			if (!Item.bFullDodgeDispatched)
			{
				Item.bFullDodgeDispatched = true;
				FHKFactParticipants DodgeP;
				DodgeP.ActorSeat = Ctx->Input.AttackerSeat;
				DodgeP.AffectedSeat = Item.CurrentTargetSeat;
				DodgeP.TargetItemId = Item.TargetItemId;
				FString DodgeErr;
				if (!PublishSingleFact(EHKAtomicMoment::A14, EHKUnitKind::PerTargetItem, Item.TargetItemId, DodgeP, Item.ProvidedDodgeCount,
					TEXT("StrikeFullyDodged"), FrameParentId, FrameEventId, 0ULL, true, true, DodgeErr))
				{
					return EHKStepOutcome::Faulted;
				}
				if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
				if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
				if (HasPushedChildAbove(FrameIdx, FrameEventId))
				{
					return EHKStepOutcome::PushedChild;
				}
				Ctx = StrikePool.Find(PoolIdx, PoolGen);
				if (!Ctx) return EHKStepOutcome::Faulted;
			}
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
				Item.CurrentTargetSeat = MenShenSeat;
				Item.TransferVisitedSeats.Add(MenShenSeat);
				const FHKSeatCombatProfile AttProfile = GetProfile(Ctx->Input.AttackerSeat);
				Item.bSnapshotForceHit = (AttProfile.bHasBaoTouSnapshot && Zones.GetHandCards(MenShenSeat).Num() <= AttProfile.BaoTouHandThreshold);
				EvaluateStrikeTargetDefenseMarks(*Ctx, Item);
				ExecutionLog.Add(FString::Printf(TEXT("MenShenMandatoryTakeover:Item=%llu:NewTarget=%d"), Item.TargetItemId, MenShenSeat));
			}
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

		if (Item.bNegatedByColorShield)
		{
			ExecutionLog.Add(FString::Printf(TEXT("StrikeNegatedByShield:Item=%llu:Target=%d"), Item.TargetItemId, Item.CurrentTargetSeat));
			Ctx->FinishTarget(EHKStrikeTargetOutcome::NegatedByShield);
			continue;
		}

		const bool bForceHit = Item.bSnapshotForceHit || Item.bPrecisionForceHit || Ctx->Input.bForceHitByCard;
		if (!bForceHit && Item.ProvidedDodgeCount < Item.RequiredDodgeCount)
		{
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, Item.CurrentTargetSeat, EHKFlowRequestKind::StrikeDodge, true, TEXT("StrikeDodge"), {});
			return EHKStepOutcome::WaitingInput;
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
		// 强化按每个有效命中目标（防伤替代之后、实伤之前）独立判定一次，原笔加伤。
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

		if (!Item.bHitDispatched)
		{
			Item.bHitDispatched = true;
			FHKFactParticipants HitP;
			HitP.ActorSeat = Ctx->Input.AttackerSeat;
			HitP.AffectedSeat = Item.CurrentTargetSeat;
			HitP.TargetItemId = Item.TargetItemId;
			FString HitErr;
			if (!PublishSingleFact(EHKAtomicMoment::A07, EHKUnitKind::PerTargetItem, Item.TargetItemId, HitP, FinalDmg, TEXT("StrikeHit"), FrameParentId, FrameEventId, 0ULL, true, true, HitErr))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId))
			{
				return EHKStepOutcome::PushedChild;
			}
			Ctx = StrikePool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
		FHKDamageInput DmgIn;
		DmgIn.SourceSeat = Ctx->Input.AttackerSeat;
		DmgIn.TargetSeat = Ctx->Targets[Ctx->CurrentTargetIdx].CurrentTargetSeat;
		DmgIn.Category = EHKDamageCategory::Strike;
		DmgIn.BaseAmount = FinalDmg;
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
				if (idx != Ctx->CurrentTargetIdx && Ctx->Targets[idx].CurrentTargetSeat == NewTarget)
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
			const int32 Dist = FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, EquipRulesByCardId, Sub.ResponderSeat, NewTarget, ExcludedPayCards);
			if (Dist == INDEX_NONE || Dist > EffRange)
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
			MItem.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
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
			// 追杀会向 StrikePool 申请槽位并可能扩容，必须按索引与世代重新获取上下文。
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
