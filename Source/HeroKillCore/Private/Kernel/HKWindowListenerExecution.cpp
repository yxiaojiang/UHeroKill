// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 监听窗候选动作执行与结算归属事件解析。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"
bool FHKBattleFlowKernel::ExecuteWindowListenerAction(const FHKCandidateEntry& Cand, const FHKFlowListenerSpec& Spec, const FHKAtomicFactRecord& Fact, uint64 WindowEventId)
{
	const int32 FrameIdx = FrameStack.Num() - 1;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	auto* Window = Pools.Window.Find(PoolIdx, PoolGen);
	if (Window->SettlingSkill.IsEmpty())
	{
		Window->SettlingSkill = Cand.SkillId;
		Window->SkillSourceId = Cand.SourceInstanceId;
		Window->SkillParticipants.ActorSeat = Cand.OwnerSeat;
		Window->SkillParticipants.AffectedSeat = Fact.Participants.AffectedSeat;
		FString Error;
		if (!PublishSkillMoment(EHKAtomicMoment::S07, Cand.OwnerSeat, Fact.Participants.AffectedSeat,
			Cand.SourceInstanceId, Cand.SkillId, WindowEventId, 1, Error)) return false;
		if (HasPushedChildAbove(FrameIdx, WindowEventId))
		{
			Window = Pools.Window.Find(PoolIdx, PoolGen);
			Window->PendingCostCand = Cand;
			Window->bPendingExecuteAfterCost = true;
			return true;
		}
	}
	if (Spec.Action == EHKFlowListenerAction::LoadoutSkill)
	{
		return BeginLoadoutTrigger(Cand, Fact, WindowEventId);
	}
	int32 TargetSeat = Cand.OwnerSeat;
	bool bDeferred = false;
	if (!FHKAtomicFactBuilder::TryResolveEffectTarget(Fact.Participants, Cand.OwnerSeat, Spec.Registration.EffectTargetRule, TargetSeat, bDeferred))
	{
		return true;
	}
	if (bDeferred)
	{
		TargetSeat = Cand.OwnerSeat;
	}

	FString IgnoredErr;
	const bool bAllowTestConfirm =
#if WITH_DEV_AUTOMATION_TESTS
		true;
#else
		false;
#endif
	if (!IsSupportedListenerAction(Spec.Action, bAllowTestConfirm, IgnoredErr))
	{
		return true;
	}
	const FHKSourceInstance* QuotaInst = Registry.FindInstance(Cand.SourceInstanceId);
	const bool bAllowHistSnap = Cand.bHistoricalDeathException || Cand.bHistoricalLeaveException;
	if (!Spec.bCountOnSuccessOnly)
	{
		if (!TryConsumeSourceQuotaUnified(Cand.SourceInstanceId, Cand.SourceGeneration, IgnoredErr, nullptr, INDEX_NONE, bAllowHistSnap))
		{
			return true;
		}
	}
	else if (!QuotaInst || !HasAvailableQuotaWithSeals(*QuotaInst))
	{
		return true;
	}

	Diagnostic.TriggerTrace.Add(FString::Printf(TEXT("%s:Fact=%llu:Event=%llu"), *Cand.SkillId, Fact.FactId, Fact.EventId));
	ExecutionLog.Add(FString::Printf(TEXT("WindowExec:%s:Seat=%d:Fact=%llu"), *Cand.SkillId, Cand.OwnerSeat, Fact.FactId));
	bool bActionSucceeded = false;
	if (Spec.Action == EHKFlowListenerAction::SuspendConfirmOnly)
	{
		bActionSucceeded = true;
	}
	else if (Spec.Action == EHKFlowListenerAction::DrawCards || Spec.Action == EHKFlowListenerAction::DrawOnTrickUse)
	{
		int32 Count = Spec.IntParam;
		if (Spec.bScaleByMissingHp && Players.IsValidIndex(TargetSeat))
		{
			Count = FMath::Max(0, Players[TargetSeat].MaxHp - Players[TargetSeat].CurrentHp);
		}
		else if (Spec.bScaleByRemainingBaseCards)
		{
			const uint64 SettleEv = ResolveSettlementOwnerEventId(Fact);
			Count = (SettleEv > 0ULL) ? Zones.GetSettlementCardsByEvent(SettleEv).Num() : 0;
		}
		bActionSucceeded = false;
		if (Count > 0)
		{
			FHKDrawWriteInput DrawIn;
			DrawIn.ParentEventId = WindowEventId;
			DrawIn.ActorSeat = Cand.OwnerSeat;
			DrawIn.BeneficiarySeat = TargetSeat;
			if (TargetSeat != Cand.OwnerSeat)
			{
				DrawIn.DestinationKind = EHKDrawDestinationKind::DirectAssignHand;
			}
			DrawIn.TurnOwnerSeat = TurnOwnerSeat;
			DrawIn.RequestedCount = Count;
			DrawIn.Reason = EHKCardMoveReason::ExtraDraw;
			DrawIn.ReasonTag = Spec.Tag.IsEmpty() ? Cand.SkillId : Spec.Tag;
			Window = Pools.Window.Find(PoolIdx, PoolGen);
			if (!Window) return false;
			Window->bPendingDrawIsLoadout = false;
			Window->PendingDrawListenerCand = Cand;
			Window->bPendingDrawCountOnSuccessOnly = Spec.bCountOnSuccessOnly;
			Window->bPendingDrawQuotaReserved = Spec.bCountOnSuccessOnly;
			if (Spec.bCountOnSuccessOnly)
			{
				// 成功计次在发起 D04 前先逻辑预占，实得扣一次、零张或中止释放，防同来源最后额度嵌套竞争。
				PendingOnSuccessQuotaReservations.FindOrAdd(Cand.SourceInstanceId) += 1;
			}
			const bool bOk = BeginSuspendableDraw(Window->PendingDraw, MoveTemp(DrawIn), true, WindowEventId, EHKFlowFrameKind::PostEventWindow, PoolIdx, PoolGen, IgnoredErr, false);
			if (!bOk)
			{
				if (Outcome == EHKBattleOutcome::InProgress)
				{
					if (FWindowContext* FailWin = Pools.Window.Find(PoolIdx, PoolGen))
					{
						ReleasePendingDrawQuotaIfReserved(*FailWin);
						FailWin->bPendingDrawCountOnSuccessOnly = false;
						FailWin->PendingDrawListenerCand = FHKCandidateEntry();
						FailWin->PendingDraw.Reset();
					}
				}
				return false;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return false;
			if (Outcome != EHKBattleOutcome::InProgress) return true;
			if (HasPushedChildAbove(FrameIdx, WindowEventId)) return true;
			Window = Pools.Window.Find(PoolIdx, PoolGen);
			if (!Window) return false;
			if (Window->PendingDraw.bActive) return true;
			FinalizeWindowPendingDraw(PoolIdx, PoolGen);
			return true;
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::JudgmentDraw)
	{
		FHKJudgmentInput Judge;
		Judge.JudgeSeat = Cand.OwnerSeat;
		Judge.ReasonTag = Cand.SkillId;
		Judge.RequiredColor = Spec.JudgmentColor;
		Judge.DrawOnMatchCount = 1;
		Judge.SourceInstanceId = Cand.SourceInstanceId;
		Judge.ParentEventId = WindowEventId;
		uint64 Ev = 0;
		bActionSucceeded = BeginJudgmentInternal(Judge, true, Ev, IgnoredErr);
	}
	else if (Spec.Action == EHKFlowListenerAction::DiscardHitEquipment)
	{
		const auto Equip = Zones.GetAllEquipmentCards(TargetSeat);
		if (!Equip.IsEmpty())
		{
			FHKCardMoveWriteInput Move;
			Move.BattleId = BattleId;
			Move.RootEventId = CurrentRootEventId;
			Move.ParentEventId = WindowEventId;
			Move.EventId = NextEventId++;
			Move.BusinessBatchId = NextBatchId++;
			Move.CommitSeq = NextCommitSeq++;
			Move.ActorSeat = Cand.OwnerSeat;
			Move.TurnOwnerSeat = TurnOwnerSeat;
			Move.Reason = EHKCardMoveReason::DiscardEffect;
			Move.ReasonTag = Cand.SkillId;
			Move.BatchRequest.Items.Add({Equip[0], Zones.FindEntityCard(Equip[0])->Location, FHeroKillCardLocation::MakeDiscardPile()});
			FHKCardMoveWriteResult Result;
			bActionSucceeded = CommitCardMove(MoveTemp(Move), true, Result, IgnoredErr);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::RecoverHp)
	{
		int32 Actual = 0;
		bActionSucceeded = ExecuteRecoverHpInCurrentRoot(TargetSeat, FMath::Max(1, Spec.IntParam), Spec.Tag, WindowEventId, Actual, IgnoredErr) && Actual > 0;
	}
	else if (Spec.Action == EHKFlowListenerAction::DealSkillDamage)
	{
		bActionSucceeded = false;
		if (IsSeatAlive(TargetSeat))
		{
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Cand.OwnerSeat;
			Dmg.TargetSeat = TargetSeat;
			Dmg.Category = EHKDamageCategory::IndependentSkill;
			Dmg.BaseAmount = FMath::Max(1, Spec.IntParam);
			Dmg.ParentEventId = WindowEventId;
			uint64 DmgEvId = 0ULL;
			bActionSucceeded = BeginDamageInternal(Dmg, true, DmgEvId, IgnoredErr);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::CounterStrikeBack || Spec.Action == EHKFlowListenerAction::FollowupBonusSlash)
	{
		bActionSucceeded = false;
		if (IsSeatAlive(Cand.OwnerSeat) && IsSeatAlive(TargetSeat))
		{
			FHKStrikeActionInput StrikeIn;
			StrikeIn.AttackerSeat = Cand.OwnerSeat;
			StrikeIn.UsageKind = (Spec.Action == EHKFlowListenerAction::CounterStrikeBack) ? EHKStrikeUsageKind::CounterStrike : EHKStrikeUsageKind::FollowupSlash;
			StrikeIn.TargetSeats = { TargetSeat };
			StrikeIn.bIgnoreDistance = (Spec.Action == EHKFlowListenerAction::CounterStrikeBack);
			StrikeIn.bForceHitByCard = Spec.bIsRedStrongHitCounter;
			StrikeIn.SourceKey = Cand.SkillId;
			StrikeIn.SourceInstanceId = Cand.SourceInstanceId;
			StrikeIn.SourceGeneration = Cand.SourceGeneration;
			uint64 StrikeEv = 0ULL;
			bActionSucceeded = BeginStrikeInternal(StrikeIn, true, StrikeEv, IgnoredErr, nullptr, 0ULL, true);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::ModifyDamageDelta)
	{
		bActionSucceeded = ApplyPendingDamageDelta(Fact, Spec.IntParam, Cand.SkillId);
	}
	else if (Spec.Action == EHKFlowListenerAction::ReplaceNormalDraw)
	{
		bActionSucceeded = false;
		if (!RootCont.bPendingDrawReplaced)
		{
			RootCont.bPendingDrawReplaced = true;
			bActionSucceeded = true;
			ExecutionLog.Add(FString::Printf(TEXT("NormalDrawReplaced:Seat=%d:Skill=%s"), Cand.OwnerSeat, *Cand.SkillId));
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::ScheduleSkipSeatFullTurn)
	{
		ScheduledSkipFullTurns.Add(Spec.IntParam);
		bActionSucceeded = true;
	}
	else if (Spec.Action == EHKFlowListenerAction::ModifyNormalDrawDelta)
	{
		RootCont.PendingDrawModifierDelta += Spec.IntParam;
		bActionSucceeded = true;
		ExecutionLog.Add(FString::Printf(TEXT("NormalDrawModified:Seat=%d:Delta=%d"), Cand.OwnerSeat, Spec.IntParam));
	}
	else if (Spec.Action == EHKFlowListenerAction::RevengeChoiceOrDamage)
	{
		bActionSucceeded = false;
		if (IsSeatAlive(Cand.OwnerSeat) && IsSeatAlive(TargetSeat))
		{
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Cand.OwnerSeat;
			Dmg.TargetSeat = TargetSeat;
			Dmg.Category = EHKDamageCategory::IndependentSkill;
			Dmg.BaseAmount = FMath::Max(1, Spec.IntParam);
			Dmg.ParentEventId = WindowEventId;
			uint64 DmgEvId = 0ULL;
			if (BeginDamageInternal(Dmg, true, DmgEvId, IgnoredErr))
			{
				bActionSucceeded = true;
				if (FrameStack.Num() > 0 && FrameStack.Last().Kind == EHKFlowFrameKind::DamageApply)
				{
					if (FDamageContext* DC = Pools.Damage.Find(FrameStack.Last().PoolIndex, FrameStack.Last().PoolGeneration))
					{
						DC->bWaitingRevengeJudge = true;
						DC->RevengeActorSeat = Cand.OwnerSeat;
						DC->RevengeTargetSeat = TargetSeat;
						DC->RevengeSourceInstanceId = Cand.SourceInstanceId;
					}
				}
			}
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::ClaimSettlementBaseCard)
	{
		bActionSucceeded = false;
		const uint64 SettleEv = ResolveSettlementOwnerEventId(Fact);
		const TArray<int32> Owned = (SettleEv > 0ULL) ? Zones.GetSettlementCardsByEvent(SettleEv) : TArray<int32>();
		if (Owned.Num() > 0 && IsSeatAlive(TargetSeat))
		{
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId;
			MoveIn.RootEventId = CurrentRootEventId;
			MoveIn.ParentEventId = WindowEventId;
			MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++;
			MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Cand.OwnerSeat;
			MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::StealTake;
			MoveIn.ReasonTag = TEXT("ClaimSettlementBase");
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = Owned[0];
			Item.FromLocation = FHeroKillCardLocation::MakeSettlement(SettleEv);
			Item.ToLocation = FHeroKillCardLocation::MakeHand(TargetSeat);
			MoveIn.BatchRequest.Items.Add(Item);
			FHKCardMoveWriteResult Res;
			bActionSucceeded = CommitCardMove(MoveTemp(MoveIn), true, Res, IgnoredErr);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::InheritDiscardedCards)
	{
		// 仅承接当前仍滞留在弃牌堆中的对应弃牌实体，已被他人取走或重洗离堆者绝不复制或追回。
		TArray<int32> StillInDiscard;
		for (int32 CId : Fact.EntityCardIds)
		{
			if (const FHeroKillEntityCard* C = Zones.FindEntityCard(CId))
			{
				if (C->Location.Zone == EHeroKillCardZone::DiscardPile)
				{
					StillInDiscard.Add(CId);
				}
			}
		}
		if (StillInDiscard.Num() > 0 && IsSeatAlive(Cand.OwnerSeat))
		{
			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId;
			MoveIn.RootEventId = CurrentRootEventId;
			MoveIn.ParentEventId = WindowEventId;
			MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++;
			MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Cand.OwnerSeat;
			MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::StealTake;
			MoveIn.ReasonTag = TEXT("InheritDiscardedCards");
			for (int32 CId : StillInDiscard)
			{
				FHeroKillCardMoveItem It;
				It.EntityCardId = CId;
				It.FromLocation = FHeroKillCardLocation::MakeDiscardPile();
				It.ToLocation = FHeroKillCardLocation::MakeHand(Cand.OwnerSeat);
				MoveIn.BatchRequest.Items.Add(It);
			}
			FHKCardMoveWriteResult Res;
			bActionSucceeded = CommitCardMove(MoveTemp(MoveIn), true, Res, IgnoredErr);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::BeginTrick)
	{
		FHKTrickActionInput TIn;
		TIn.ActorSeat = Cand.OwnerSeat;
		TIn.Kind = Spec.NestedTrickKind;
		TIn.EffectiveCardId = Spec.NestedEffectiveCardId.IsEmpty() ? TEXT("CARD_DEMO_DRAW_TWO") : Spec.NestedEffectiveCardId;
		TIn.SourceKey = Cand.SkillId;
		TIn.TargetSeats = (Spec.NestedTrickKind == EHKTrickKind::Harvest) ? TArray<int32>{} : TArray<int32>{ TargetSeat };
		TIn.Amount = FMath::Max(1, Spec.IntParam);
		uint64 TrickEv = 0ULL;
		bActionSucceeded = BeginTrickInternal(TIn, true, TrickEv, IgnoredErr);
	}
	else if (Spec.Action == EHKFlowListenerAction::BeginSpecialInteraction)
	{
		// 由规则签发单次机会授权并传递给嵌套特殊交互子帧，失败时回收未用授权且保持父窗口游标单次推进。
		EHKSourceAuthPurpose NestedPurpose = EHKSourceAuthPurpose::SpecialPindian;
		if (Spec.NestedSpecialKind == EHKSpecialInteractionKind::Gongxin) NestedPurpose = EHKSourceAuthPurpose::SpecialGongxin;
		else if (Spec.NestedSpecialKind == EHKSpecialInteractionKind::DirectAssignDraw) NestedPurpose = EHKSourceAuthPurpose::SpecialDirectAssign;

		const int32 AssignCount = FMath::Max(1, Spec.IntParam);
		FHKSourceRegistrationSpec OppSpec;
		OppSpec.OwnerSeat = Cand.OwnerSeat;
		OppSpec.SkillId = FString::Printf(TEXT("%s_Opp_%llu"), Cand.SkillId.IsEmpty() ? TEXT("NestedSpecial") : *Cand.SkillId, WindowEventId);
		OppSpec.HandlerId = FString::Printf(TEXT("NestedSpecial_%llu"), WindowEventId);
		OppSpec.Category = EHKSourceCategory::Status;
		OppSpec.Channel = EHKSourceChannel::Active;
		OppSpec.SameNamePolicy = EHKSourceMergePolicy::Independent;
		OppSpec.AnchorKey = FString::Printf(TEXT("NestedSpecialOpp:%llu:%d"), WindowEventId, Cand.OwnerSeat);
		OppSpec.bAllowZeroBacking = true;
		OppSpec.bSingleUseOpportunity = true;
		OppSpec.BoundTurnNumber = TurnNumber;
		OppSpec.MaxAssignDrawCount = AssignCount;
		OppSpec.AllowedAuthPurposes.Add(NestedPurpose);

		uint64 MintedAuthId = 0ULL;
		uint32 MintedAuthGen = 0U;
		if (Registry.TryRegisterSource(OppSpec, NextCommitSeq++, MintedAuthId, MintedAuthGen, IgnoredErr))
		{
			FHKSpecialInteractionInput SIn;
			SIn.Kind = Spec.NestedSpecialKind;
			SIn.ActorSeat = Cand.OwnerSeat;
			SIn.TargetSeat = TargetSeat;
			SIn.SourceKey = OppSpec.SkillId;
			SIn.SourceInstanceId = MintedAuthId;
			SIn.SourceGeneration = MintedAuthGen;
			if (Spec.NestedSpecialKind == EHKSpecialInteractionKind::DirectAssignDraw)
			{
				SIn.DrawCount = AssignCount;
			}
			uint64 SpecEv = 0ULL;
			bActionSucceeded = BeginSpecialInteractionInternal(SIn, true, SpecEv, IgnoredErr);
			if (!bActionSucceeded)
			{
				FString DeactErr;
				Registry.TryDeactivateSource(MintedAuthId, MintedAuthGen, NextCommitSeq++, DeactErr);
			}
		}
		else
		{
			bActionSucceeded = false;
		}
	}
	if (Outcome == EHKBattleOutcome::Faulted)
	{
		return false;
	}
	if (auto* Live = Pools.Window.Find(PoolIdx, PoolGen)) Live->bSkillApplied = bActionSucceeded;
	if (Spec.bCountOnSuccessOnly && bActionSucceeded)
	{
		TryConsumeSourceQuotaUnified(Cand.SourceInstanceId, Cand.SourceGeneration, IgnoredErr, nullptr, INDEX_NONE, bAllowHistSnap);
	}
	return true;
}

uint64 FHKBattleFlowKernel::ResolveSettlementOwnerEventId(const FHKAtomicFactRecord& Fact)
{
	// 1. 显式绑定逻辑牌事件号（如用牌 C03 与致伤牌伤害 H07～H10 指向的致伤牌事件）时，仅查该归属事件。
	if (Fact.LogicalCardId > 0ULL)
	{
		return Fact.LogicalCardId;
	}
	// 2. 未绑定致伤牌事件的伤害子事件（独立技能伤、无源雷伤、独立发起伤害）无对应结算底牌，绝不回溯父事件。
	if (Fact.DamageId > 0ULL)
	{
		return 0ULL;
	}
	// 3. 攻击与命中（A02/A07/A15）、翻牌等事件严格只查自身 EventId，底牌已取尽或零底牌时保持为空，绝不误读外层父事件。
	return Fact.EventId;
}
