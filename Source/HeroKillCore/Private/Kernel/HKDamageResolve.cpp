// 版权与工程归属：HeroKill
// 职责：实现伤害帧状态机推进（StepDamageFrame）、伤害修正写回与伤害转移决策处理。
// 依赖：HKBattleFlowKernel.h、HKAtomicEventModel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKVitalityFlowInternal
{
	static FString CategoryToTag(EHKDamageCategory Cat)
	{
		switch (Cat)
		{
		case EHKDamageCategory::Strike:           return TEXT("Cat=Strike");
		case EHKDamageCategory::Duel:             return TEXT("Cat=Duel");
		case EHKDamageCategory::GroupTrick:       return TEXT("Cat=GroupTrick");
		case EHKDamageCategory::IndependentSkill: return TEXT("Cat=IndependentSkill");
		case EHKDamageCategory::DelayedThunder:   return TEXT("Cat=DelayedThunder");
		default:                                  return TEXT("Cat=Unknown");
		}
	}
}

EHKStepOutcome FHKBattleFlowKernel::StepDamageFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const uint64 FrameParentId = FrameStack[FrameIdx].ParentEventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FDamageContext* Ctx = Pools.Damage.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepDamageFrame"), TEXT("伤害帧池槽已失效或世代不匹配"));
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
		if (Ctx->bWaitingRevengeJudge)
		{
			Ctx->bWaitingRevengeJudge = false;
			if (ChildVal != static_cast<int32>(EHKJudgmentOutcome::Matched))
			{
				// 复仇判定未成立，直接结束不造伤。
				return EHKStepOutcome::Completed;
			}
			// 复仇判定成立：询问来源二选一（受 1 点独立技能伤害 或 整批弃 2 张手牌）。
			Ctx->bWaitingRevengeChoice = true;
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, Ctx->RevengeTargetSeat, EHKFlowRequestKind::DamageRevengeChoice, false, TEXT("RevengeChoice"), {});
			return EHKStepOutcome::WaitingInput;
		}
		if (Ctx->bWaitingDying)
		{
			Ctx->bWaitingDying = false;
		}
	}

	// 复仇前导判定分支：先走真实四步判定，再进入二选一。
	if (Ctx->bWaitingRevengeJudge)
	{
		FHKJudgmentInput JIn;
		JIn.JudgeSeat = Ctx->RevengeActorSeat;
		JIn.ReasonTag = TEXT("RevengeJudge");
		JIn.RequiredColor = EHeroKillCardColor::Red;
		JIn.SourceInstanceId = Ctx->RevengeSourceInstanceId;
		JIn.ParentEventId = FrameEventId;
		uint64 JEv = 0ULL;
		FString JErr;
		if (!BeginJudgmentInternal(JIn, true, JEv, JErr))
		{
			return EHKStepOutcome::Faulted;
		}
		return EHKStepOutcome::PushedChild;
	}
	auto PublishDamageMoment = [&](EHKAtomicMoment Moment)
	{
		FHKFactParticipants P;
		P.ActorSeat = P.OriginalSourceSeat = Ctx->Input.bExplicitSourceless ? INDEX_NONE : Ctx->Input.SourceSeat;
		P.AffectedSeat = Ctx->Input.TargetSeat;
		P.FinalDamagedSeat = Ctx->CurrentTargetSeat;
		P.bExplicitSourceless = Ctx->Input.bExplicitSourceless;
		FString Error;
		if (!PublishSingleFact(Moment, EHKUnitKind::PerDamageEvent, Ctx->DamageId, P, Ctx->FinalAmount,
			HKVitalityFlowInternal::CategoryToTag(Ctx->Input.Category), FrameParentId, FrameEventId, Ctx->DamageId, true, true, Error))
		{
			if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("DamageMoment"), Error);
			return EHKStepOutcome::Faulted;
		}
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = Pools.Damage.Find(PoolIdx, PoolGen);
		return Ctx ? EHKStepOutcome::Progressed : EHKStepOutcome::Faulted;
	};
	if (!Ctx->bCreatedPublished && !Ctx->bPrevented && Ctx->FinalAmount > 0)
	{
		Ctx->bCreatedPublished = true;
		const auto Result = PublishDamageMoment(EHKAtomicMoment::H01);
		if (Result != EHKStepOutcome::Progressed) return Result;
	}
	auto FinishDamage = [&]()
	{
		if (!Ctx->bFinishedPublished && Ctx->bCreatedPublished)
		{
			Ctx->bFinishedPublished = true;
			const auto Result = PublishDamageMoment(EHKAtomicMoment::H17);
			if (Result != EHKStepOutcome::Progressed) return Result;
		}
		return EHKStepOutcome::Completed;
	};
	if (Ctx->bFinishedPublished) return EHKStepOutcome::Completed;
	auto PreventDamage = [&]()
	{
		if (!Ctx->bPrevented)
		{
			Ctx->bPrevented = true;
			Ctx->FinalAmount = 0;
			const auto Result = PublishDamageMoment(EHKAtomicMoment::H05);
			if (Result != EHKStepOutcome::Progressed) return Result;
		}
		return FinishDamage();
	};
	if (Ctx->bPrevented) return FinishDamage();

	// Step 0: 防伤与来源修正（只算一次，不因转移重复增伤）
	if (!Ctx->bSourceBonusApplied)
	{
		Ctx->bSourceBonusApplied = true;
		if (Ctx->Input.bEnablePreventBeforeDamage) return PreventDamage();
		Ctx->FinalAmount += Ctx->Input.SourceBonus + GetAura(Ctx->Input.SourceSeat).DealDamage;
		if (Ctx->FinalAmount <= 0) return Ctx->bCreatedPublished ? PreventDamage() : EHKStepOutcome::Completed;
	}

	// Step 0.5: 伤害修正时刻 H02，每笔伤害只发布一次；修正直接作用于本笔伤害，不另发一笔。
	if (!Ctx->bModifyDispatched)
	{
		Ctx->bModifyDispatched = true;
		const auto Result = PublishDamageMoment(EHKAtomicMoment::H02);
		if (Result != EHKStepOutcome::Progressed) return Result;
	}
	if (!Ctx->bHpCommitted && Ctx->FinalAmount <= 0) return PreventDamage();
	if (!Ctx->bHpCommitted && Ctx->CheckedTargetCount < Ctx->TransferChainSeats.Num())
	{
		Ctx->CheckedTargetCount = Ctx->TransferChainSeats.Num();
		const auto Result = PublishDamageMoment(EHKAtomicMoment::H03);
		if (Result != EHKStepOutcome::Progressed) return Result;
	}

	// Step 1: 正数伤害允许按 B87 连续转移（含转回），最终对象不重开闪
	// 由攻击、锦囊和技能进入的伤害没有外部目标表，按当前受击者逐次重验转移能力。
	const auto Profile = GetProfile(Ctx->CurrentTargetSeat);
	const bool bCanTransfer = Ctx->Input.AllowedTransferTargets.IsEmpty()
		? Profile.bHasDamageTransfer && (!Profile.bDamageTransferRequiresCard || CanSeatPayDiscardCost(Ctx->CurrentTargetSeat))
		: Ctx->Input.AllowedTransferTargets.ContainsByPredicate([&](int32 Seat)
			{ return Seat != Ctx->CurrentTargetSeat && IsSeatAlive(Seat); });
	if (!Ctx->bHpCommitted && !Ctx->bFinalAmountLocked && !Ctx->bTransferAsked && bCanTransfer && IsSeatAlive(Ctx->CurrentTargetSeat))
	{
		Ctx->bTransferAsked = true;
		Ctx->bWaitingDecision = true;
		OpenFlowRequest(FrameEventId, Ctx->CurrentTargetSeat, EHKFlowRequestKind::DamageTransferChoice, true, TEXT("DamageTransfer"), {});
		return EHKStepOutcome::WaitingInput;
	}

	// Step 2: 写前预算预留 + 最终受伤方防御重验 + 唯一生命写点一次性扣血并立即冻结 H07/H08/H09/H10 历史资格与候选列表
	if (!Ctx->bHpCommitted)
	{
		if (!IsSeatAlive(Ctx->CurrentTargetSeat)) return FinishDamage();
		if (!Ctx->bFinalAmountLocked)
		{
			if (!Ctx->Input.bIgnoreArmor) Ctx->FinalAmount += GetAura(Ctx->CurrentTargetSeat).TakeDamage;
			if (Ctx->FinalAmount <= 0) return PreventDamage();
			if (GetProfile(Ctx->CurrentTargetSeat).bHasFinalDamagePrevent)
			{
				ExecutionLog.Add(FString::Printf(TEXT("FinalTargetDefensePreventedDamage:Seat=%d"), Ctx->CurrentTargetSeat));
				return PreventDamage();
			}
			Ctx->bFinalAmountLocked = true;
			const auto Result = PublishDamageMoment(EHKAtomicMoment::H06);
			if (Result != EHKStepOutcome::Progressed) return Result;
			if (!IsSeatAlive(Ctx->CurrentTargetSeat)) return FinishDamage();
		}

		FHKFactParticipants P;
		P.ActorSeat = Ctx->Input.bExplicitSourceless ? INDEX_NONE : Ctx->Input.SourceSeat;
		P.OriginalSourceSeat = Ctx->Input.bExplicitSourceless ? INDEX_NONE : Ctx->Input.SourceSeat;
		P.AffectedSeat = Ctx->Input.TargetSeat;
		P.FinalDamagedSeat = Ctx->CurrentTargetSeat;
		P.TurnOwnerSeat = TurnOwnerSeat;
		P.bExplicitSourceless = Ctx->Input.bExplicitSourceless;

		TArray<FHKAtomicFactRecord> DraftProjections;
		FString ProjErr;
		if (!FHKAtomicFactBuilder::TryBuildMultiPointDamageProjections(
			BattleId, CurrentRootEventId, FrameParentId, FrameEventId,
			Ctx->DamageId, NextFactId, P, Ctx->FinalAmount, DraftProjections, ProjErr))
		{
			SealFault(EHKFaultCode::InternalWriteFailure, TEXT("DamageProjections"), ProjErr);
			return EHKStepOutcome::Faulted;
		}
		for (int32 Point = 0; Point < Ctx->FinalAmount; ++Point)
		{
			FHKAtomicFactRecord Loss = DraftProjections[0];
			Loss.Moment = EHKAtomicMoment::H13;
			Loss.FactId = NextFactId + DraftProjections.Num();
			Loss.UnitKind = EHKUnitKind::PerDamagePoint;
			Loss.UnitIndex = Point;
			Loss.PointIndices = {Point};
			Loss.Participants.AffectedSeat = Ctx->CurrentTargetSeat;
			Loss.Amount = -1;
			DraftProjections.Add(MoveTemp(Loss));
		}
		const FString CatTag = HKVitalityFlowInternal::CategoryToTag(Ctx->Input.Category);
		const uint64 DamageCommitSeq = NextCommitSeq;
		const bool bCardCausedDamage = (Ctx->Input.Category == EHKDamageCategory::Strike
			|| Ctx->Input.Category == EHKDamageCategory::Duel
			|| Ctx->Input.Category == EHKDamageCategory::GroupTrick);
		for (FHKAtomicFactRecord& Rec : DraftProjections)
		{
			Rec.CommitSeq = DamageCommitSeq;
			Rec.ReasonTag = CatTag;
			if (Ctx->Input.Category == EHKDamageCategory::DelayedThunder && Ctx->Input.BackingCardIds.Num() == 1)
			{
				const auto* Thunder = Zones.FindEntityCard(Ctx->Input.BackingCardIds[0]);
				if (Thunder && Thunder->Location.Zone == EHeroKillCardZone::Settlement)
				{
					Rec.LogicalCardId = Thunder->Location.SettlementEventId;
				}
			}
			else if (bCardCausedDamage && FrameParentId > 0ULL)
			{
				// 致伤牌伤害事实显式绑定致伤牌事件号，使伤害后取底牌与按剩余底牌摸牌不依赖结算区是否为空。
				Rec.LogicalCardId = FrameParentId;
			}
		}
		TArray<TArray<FHKCandidateEntry>> FrozenCandsByProj;
		bool bHasPostWin = false;
		FrozenCandsByProj.SetNum(DraftProjections.Num());
		for (int32 i = 0; i < DraftProjections.Num(); ++i)
		{
			CollectFilteredCandidatesForFact(DraftProjections[i], FrozenCandsByProj[i]);
			if (FrozenCandsByProj[i].Num() > 0)
			{
				bHasPostWin = true;
			}
		}

		const bool bWillDie = (Players[Ctx->CurrentTargetSeat].CurrentHp - Ctx->FinalAmount <= 0);
		const int32 NeededSlots = (bWillDie ? 1 : 0) + (bHasPostWin ? 1 : 0);
		FString ReserveErr;
		if (NeededSlots > 0 && !TryReserveBudgetSlots(NeededSlots, TEXT("DamageCommitPreReserve"), ReserveErr))
		{
			return EHKStepOutcome::Faulted;
		}
		Ctx->bHasReservedDying = bWillDie;
		Ctx->bHasReservedPostWindow = bHasPostWin;

		Ctx->bHpCommitted = true;
		Ctx->ActualHpLoss = Ctx->FinalAmount;
		Players[Ctx->CurrentTargetSeat].CurrentHp -= Ctx->ActualHpLoss;
		bAnyProgressThisRound = true;
		NextFactId += static_cast<uint64>(DraftProjections.Num());
		++NextCommitSeq;
		Ctx->LockedPostDamageProjections = MoveTemp(DraftProjections);
		Ctx->FrozenPostDamageCandidatesByProj = MoveTemp(FrozenCandsByProj);

		ExecutionLog.Add(FString::Printf(TEXT("DamageCommit:DmgId=%llu:Src=%d:Tgt=%d:Amt=%d:%s"),
			Ctx->DamageId, Ctx->Input.bExplicitSourceless ? -1 : Ctx->Input.SourceSeat,
			Ctx->CurrentTargetSeat, Ctx->ActualHpLoss, *CatTag));

		if (Players[Ctx->CurrentTargetSeat].CurrentHp <= 0)
		{
			const int32 DyingSeatVal = Ctx->CurrentTargetSeat;
			const int32 OrigSrcVal = Ctx->Input.bExplicitSourceless ? INDEX_NONE : Ctx->Input.SourceSeat;
			const bool bSourcelessVal = Ctx->Input.bExplicitSourceless;
			const bool bUseDyingRes = Ctx->bHasReservedDying;
			Ctx->bHasReservedDying = false;
			Ctx->bWaitingDying = true;

			int32 DIdx = INDEX_NONE;
			uint32 DGen = 0U;
			FDyingContext& Dying = Pools.Dying.Acquire(DIdx, DGen);
			Dying.DyingSeat = DyingSeatVal;
			Dying.OriginalSourceSeat = OrigSrcVal;
			Dying.bExplicitSourceless = bSourcelessVal;
			uint64 DyingEv = 0ULL;
			FString Err;
			if (!PushFrame(EHKFlowFrameKind::DyingRescue, FrameEventId, DIdx, DGen, true, DyingEv, Err, bUseDyingRes))
			{
				return EHKStepOutcome::Faulted;
			}
			return EHKStepOutcome::PushedChild;
		}
	}

	// Step 3: 濒死结清后按 B79 派发已冻结的历史资格快照（执行前逐项实时重验）
	if (!Ctx->bPostDamageDispatched)
	{
		Ctx->bPostDamageDispatched = true;
		const bool bUseReserved = Ctx->bHasReservedPostWindow;
		Ctx->bHasReservedPostWindow = false;
		TArray<FHKAtomicFactRecord> ProjsCopy = Ctx->LockedPostDamageProjections;
		TArray<TArray<FHKCandidateEntry>> FrozenCopy = Ctx->FrozenPostDamageCandidatesByProj;
		FString Err;
		if (!PublishAndPushWindow(ProjsCopy, FrameEventId, true, Err, bUseReserved, &FrozenCopy))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
		Ctx = Pools.Damage.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}

	// Step 4: 伤后统一概率运行期结算（杀之贪、吸血、杀之卸、霸王弓、伤之仇、伤之卸逐阶实时重查）。
	if (!Ctx->bPostDamageProbEvaluated)
	{
		bool bProbPushed = false;
		if (!EvaluateCombatPostDamageProb(FrameIdx, PoolIdx, PoolGen, FrameEventId, bProbPushed))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (bProbPushed || HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
	}

	return FinishDamage();
}

bool FHKBattleFlowKernel::ApplyPendingDamageDelta(const FHKAtomicFactRecord& Fact, int32 Delta, const FString& SkillId)
{
	if (Fact.Moment != EHKAtomicMoment::H02)
	{
		return false;
	}
	for (int32 Idx = FrameStack.Num() - 1; Idx >= 0; --Idx)
	{
		const FFlowFrame& Frame = FrameStack[Idx];
		if (Frame.Kind != EHKFlowFrameKind::DamageApply || Frame.EventId != Fact.EventId)
		{
			continue;
		}
		FDamageContext* Damage = Pools.Damage.Find(Frame.PoolIndex, Frame.PoolGeneration);
		if (!Damage || Damage->DamageId != Fact.DamageId || Damage->bHpCommitted)
		{
			return false;
		}
		Damage->FinalAmount = static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(Damage->FinalAmount) + Delta, 0, MAX_int32));
		ExecutionLog.Add(FString::Printf(TEXT("DamageModified:DmgId=%llu:Skill=%s:Delta=%d:Amt=%d"),
			Damage->DamageId, *SkillId, Delta, Damage->FinalAmount));
		return true;
	}
	return false;
}

bool FHKBattleFlowKernel::HandleDamageDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("伤害帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FDamageContext* Ctx = Pools.Damage.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("伤害帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::DamageRevengeChoice)
	{
		if (Sub.ChosenActionKey == TEXT("DiscardTwo"))
		{
			if (Sub.ChosenEntityCardIds.Num() != 2 || Sub.ChosenEntityCardIds[0] == Sub.ChosenEntityCardIds[1])
			{
				OutError = TEXT("复仇弃牌选项必须整批选择 2 张不同手牌，保留原请求");
				return false;
			}
			FHKCardMoveWriteInput DiscIn;
			DiscIn.BattleId = BattleId; DiscIn.RootEventId = CurrentRootEventId; DiscIn.ParentEventId = FrameEventId; DiscIn.EventId = NextEventId++;
			DiscIn.BusinessBatchId = NextBatchId++; DiscIn.CommitSeq = NextCommitSeq++;
			DiscIn.ActorSeat = Sub.ResponderSeat; DiscIn.TurnOwnerSeat = TurnOwnerSeat;
			DiscIn.Reason = EHKCardMoveReason::DiscardEffect; DiscIn.ReasonTag = TEXT("RevengeBatchDiscardTwo");
			for (int32 CId : Sub.ChosenEntityCardIds)
			{
				const FHeroKillEntityCard* C = Zones.FindEntityCard(CId);
				if (!C || C->Location.Zone != EHeroKillCardZone::Hand || C->Location.OwnerSeat != Sub.ResponderSeat)
				{
					OutError = TEXT("复仇所选弃牌不在本人手牌中，保留原请求");
					return false;
				}
				FHeroKillCardMoveItem It; It.EntityCardId = CId; It.FromLocation = C->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				DiscIn.BatchRequest.Items.Add(It);
			}
			RequestState.OpenRequest.Reset();
			RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Ctx->bWaitingRevengeChoice = false;
			Ctx->bPrevented = true;
			Ctx->FinalAmount = 0;
			FHKCardMoveWriteResult Res;
			return CommitCardMove(MoveTemp(DiscIn), true, Res, OutError);
		}
		if (Sub.ChosenActionKey == TEXT("TakeDamage"))
		{
			RequestState.OpenRequest.Reset();
			RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Ctx->bWaitingRevengeChoice = false;
			return true;
		}
		OutError = TEXT("复仇二选一未知选项，仅支持 DiscardTwo 或 TakeDamage");
		return false;
	}
	if (Sub.Kind == EHKFlowRequestKind::DamageTransferChoice)
	{
		if (Sub.bAccept)
		{
			const int32 NewSeat = Sub.ChosenTargetSeat;
			if (!IsSeatAlive(NewSeat) || NewSeat == Ctx->CurrentTargetSeat || (!Ctx->Input.AllowedTransferTargets.IsEmpty() && !Ctx->Input.AllowedTransferTargets.Contains(NewSeat)))
			{
				OutError = TEXT("伤害转移目标非法、不在合法转移目标列表内或与当前受击席相同");
				return false;
			}
			const FHKSeatCombatProfile TProf = GetProfile(Ctx->CurrentTargetSeat);
			const FHeroKillEntityCard* PayCard = nullptr;
			if (TProf.bDamageTransferRequiresCard || Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				PayCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
				if (!PayCard || PayCard->Location.OwnerSeat != Sub.ResponderSeat
					|| (PayCard->Location.Zone != EHeroKillCardZone::Hand && PayCard->Location.Zone != EHeroKillCardZone::Equipment))
				{
					OutError = TEXT("伤害转移必须支付本人一张合法手牌或装备牌，保留原请求");
					return false;
				}
			}
			// B87：每次合法转移消耗 1 点根预算受 256 异常预算保护，不设硬编码 3 次上限，支持连续转回与再转。
			if (!TryReserveAndConsumeBudget(1, TEXT("DamageTransferB87"), OutError))
			{
				return false;
			}
			const int32 Previous = Ctx->CurrentTargetSeat;
			Ctx->CurrentTargetSeat = NewSeat;
			Ctx->TransferChainSeats.Add(NewSeat);
			Ctx->bTransferAsked = false;
			ExecutionLog.Add(FString::Printf(TEXT("DamageTransferred:DmgId=%llu:NewTgt=%d:Depth=%d"),
				Ctx->DamageId, NewSeat, Ctx->TransferChainSeats.Num()));

			RequestState.OpenRequest.Reset();
			RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			if (PayCard != nullptr)
			{
				FHKCardMoveWriteInput PayIn;
				PayIn.BattleId = BattleId; PayIn.RootEventId = CurrentRootEventId; PayIn.ParentEventId = FrameEventId; PayIn.EventId = NextEventId++;
				PayIn.BusinessBatchId = NextBatchId++; PayIn.CommitSeq = NextCommitSeq++;
				PayIn.ActorSeat = Sub.ResponderSeat; PayIn.TurnOwnerSeat = TurnOwnerSeat;
				PayIn.Reason = EHKCardMoveReason::CostPayment; PayIn.ReasonTag = TEXT("DamageTransferCost");
				FHeroKillCardMoveItem It; It.EntityCardId = PayCard->EntityCardId; It.FromLocation = PayCard->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				PayIn.BatchRequest.Items.Add(It);
				FHKCardMoveWriteResult PayRes;
				if (!CommitCardMove(MoveTemp(PayIn), true, PayRes, OutError))
				{
					return false;
				}
			}
			if (Outcome != EHKBattleOutcome::InProgress) return true;
			Ctx = Pools.Damage.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
			FHKFactParticipants Transfer;
			Transfer.ActorSeat = Previous;
			Transfer.AffectedSeat = Ctx->Input.TargetSeat;
			Transfer.FinalDamagedSeat = NewSeat;
			Transfer.OriginalSourceSeat = Ctx->Input.SourceSeat;
			Transfer.bExplicitSourceless = Ctx->Input.bExplicitSourceless;
			if (!PublishSingleFact(EHKAtomicMoment::H04, EHKUnitKind::PerOpportunity, Ctx->TransferChainSeats.Num() - 1,
				Transfer, Ctx->FinalAmount, TEXT("DamageTransfer"), FrameStack[FrameIdx].ParentEventId,
				FrameEventId, Ctx->DamageId, true, true, OutError)) return false;
			return true;
		}
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		return true;
	}
	OutError = TEXT("伤害帧未识别的请求种类");
	return false;
}
