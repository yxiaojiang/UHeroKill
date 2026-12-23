// 版权与工程归属：HeroKill
// 职责：实现 FHKCombatKernel 栈顶帧派发以及攻击命中、批量弃牌、连续三区弃牌、单包多投影后置窗与承接回血帧推进。
// 依赖：HKCombatKernel.h 与 UE Core。仅纯整数运算，复用真实 CardZoneManager / PlayerState / BattleRng / Permyriad。
// 生命周期边界：所有帧逻辑仅通过下标访问 FrameStack，禁止跨压栈持有帧引用；仅返回七态 EHKStepOutcome 与唯一外层循环 Advance() 协作。

#include "Kernel/HKCombatKernel.h"

namespace
{
	bool ConsumeExpectedChildResultInFrames(FHKEventFrame& Frame)
	{
		if (!Frame.PendingChildResult.bValid)
		{
			return true;
		}
		if (Frame.ExpectedChildEventId != 0ULL && Frame.PendingChildResult.ChildEventId != Frame.ExpectedChildEventId)
		{
			return false;
		}
		Frame.PendingChildResult.Reset();
		Frame.ExpectedChildEventId = 0ULL;
		return true;
	}
}

EHKStepOutcome FHKCombatKernel::StepTopFrame()
{
	if (FrameStack.IsEmpty())
	{
		return EHKStepOutcome::Completed;
	}
	const int32 TopIndex = FrameStack.Num() - 1;
	switch (FrameStack[TopIndex].Kind)
	{
	case EHKFrameKind::AttackStrike:
		return StepAttackStrike(TopIndex);
	case EHKFrameKind::BatchDiscard:
		return StepBatchDiscard(TopIndex);
	case EHKFrameKind::SequentialDiscard:
		return StepSequentialDiscard(TopIndex);
	case EHKFrameKind::AfterWindow:
		return StepAfterWindow(TopIndex);
	case EHKFrameKind::InheritAndHeal:
		return StepInheritAndHeal(TopIndex);
	case EHKFrameKind::Damage:
		return StepDamage(TopIndex);
	case EHKFrameKind::Dying:
		return StepDying(TopIndex);
	case EHKFrameKind::SettlementCleanup:
		return StepSettlementTest(TopIndex);
	case EHKFrameKind::LoopBudgetTest:
		return StepLoopBudgetTest(TopIndex);
	case EHKFrameKind::FaultNoProgressProbe:
		return EHKStepOutcome::Progressed;
	default:
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepTopFrame"), TEXT("未知事件帧类型。"));
		return EHKStepOutcome::Faulted;
	}
}

EHKStepOutcome FHKCombatKernel::StepAttackStrike(int32 FrameIndex)
{
	if (!ConsumeExpectedChildResultInFrames(FrameStack[FrameIndex]))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("AttackStrike"), TEXT("子帧结果事件号与父帧期望不匹配。"));
		return EHKStepOutcome::Faulted;
	}

	const uint64 FrameRootId = FrameStack[FrameIndex].RootEventId;
	const uint64 FrameParentId = FrameStack[FrameIndex].ParentEventId;
	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	const int32 PoolIdx = FrameStack[FrameIndex].ContextPoolIndex;
	const uint16 CurStep = FrameStack[FrameIndex].Step;

	FAttackStrikeContext& Ctx = AttackStrikePool[PoolIdx];
	if (CurStep == 0U)
	{
		if (!Ctx.bBeforeWindowAsked)
		{
			Ctx.bBeforeWindowAsked = true;
			const int32 TargetTotalCards = Zones.GetHandCards(Ctx.TargetSeat).Num()
				+ Zones.GetAllEquipmentCards(Ctx.TargetSeat).Num()
				+ Zones.GetJudgmentCards(Ctx.TargetSeat).Num();

			for (const FRuntimeSource& Src : Sources)
			{
				if (!Src.bPresent || !Players[Src.Def.OwnerSeat].bAlive)
				{
					continue;
				}
				if (Src.Def.Moment == EHKTriggerMoment::BeforeAttackHitDamage
					&& Src.Def.OwnerSeat == Ctx.AttackerSeat
					&& Src.Def.EffectKind == EHKPilotEffectKind::LockPreventDamageAndSequentialDiscard
					&& TargetTotalCards > 0)
				{
					Ctx.ReplaceSourceInstanceId = Src.StableInstanceId;
					OpenRequest.Reset();
					OpenRequest.bOpen = true;
					OpenRequest.BattleId = BattleId;
					OpenRequest.RequestSeq = IssueNextRequestSeq();
					OpenRequest.ResponderSeat = Ctx.AttackerSeat;
					OpenRequest.SourceEventId = FrameEventId;
					OpenRequest.SourceFrameKind = EHKFrameKind::AttackStrike;
					OpenRequest.Kind = EHKRequestKind::BeforeReplaceConfirm;
					OpenRequest.bCanDecline = !Src.Def.bMandatory;
					OpenRequest.PromptKey = Src.Def.SourceKey;
					AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("AskBeforeReplace"), Ctx.AttackerSeat, Ctx.TargetSeat, 0, Src.Def.SourceKey);
					return EHKStepOutcome::WaitingInput;
				}
			}
		}

		FrameStack[FrameIndex].Step = 1U;
		return EHKStepOutcome::Progressed;
	}

	if (CurStep == 1U)
	{
		if (Ctx.bDamagePrevented && Ctx.PendingDiscardCount > 0)
		{
			FString BudgetErr;
			if (!TryReserveBudget(1, BudgetErr))
			{
				SealFault(EHKFaultCode::BudgetExceeded, TEXT("AttackStrike"), BudgetErr);
				return EHKStepOutcome::Faulted;
			}
			const int32 Attacker = Ctx.AttackerSeat;
			const int32 Target = Ctx.TargetSeat;
			const int32 DiscardCount = Ctx.PendingDiscardCount;
			uint32 ChildGen = 0U;
			const int32 ChildIdx = AllocSequentialDiscardContext(ChildGen);
			FSequentialDiscardContext& ChildCtx = SequentialDiscardPool[ChildIdx];
			ChildCtx.ActorSeat = Attacker;
			ChildCtx.TargetSeat = Target;
			ChildCtx.MaxDiscardCount = DiscardCount;
			FrameStack[FrameIndex].Step = 2U;
			uint64 ChildId = 0ULL;
			if (!TryPushFrame(EHKFrameKind::SequentialDiscard, FrameEventId, ChildIdx, ChildGen, true, ChildId))
			{
				return EHKStepOutcome::Faulted;
			}
			FrameStack[FrameIndex].ExpectedChildEventId = ChildId;
			return EHKStepOutcome::PushedChild;
		}
		if (!Ctx.bDamagePrevented)
		{
			FString BudgetErr;
			if (!TryReserveBudget(1, BudgetErr))
			{
				SealFault(EHKFaultCode::BudgetExceeded, TEXT("AttackStrike"), BudgetErr);
				return EHKStepOutcome::Faulted;
			}
			const int32 Attacker = Ctx.AttackerSeat;
			const int32 Target = Ctx.TargetSeat;
			const int32 Amount = Ctx.DamageAmount;
			uint32 ChildGen = 0U;
			const int32 ChildIdx = AllocDamageContext(ChildGen);
			FDamageContext& ChildCtx = DamagePool[ChildIdx];
			ChildCtx.SourceSeat = Attacker;
			ChildCtx.TargetSeat = Target;
			ChildCtx.Amount = Amount;
			FrameStack[FrameIndex].Step = 2U;
			uint64 ChildId = 0ULL;
			if (!TryPushFrame(EHKFrameKind::Damage, FrameEventId, ChildIdx, ChildGen, true, ChildId))
			{
				return EHKStepOutcome::Faulted;
			}
			FrameStack[FrameIndex].ExpectedChildEventId = ChildId;
			return EHKStepOutcome::PushedChild;
		}
		FrameStack[FrameIndex].Step = 2U;
		return EHKStepOutcome::Progressed;
	}

	AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("AttackStrikeDone"), Ctx.AttackerSeat, Ctx.TargetSeat, Ctx.bDamagePrevented ? 0 : Ctx.DamageAmount, TEXT(""));
	return EHKStepOutcome::Completed;
}

EHKStepOutcome FHKCombatKernel::StepBatchDiscard(int32 FrameIndex)
{
	if (!ConsumeExpectedChildResultInFrames(FrameStack[FrameIndex]))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("BatchDiscard"), TEXT("子帧结果事件号与父帧期望不匹配。"));
		return EHKStepOutcome::Faulted;
	}

	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	const int32 PoolIdx = FrameStack[FrameIndex].ContextPoolIndex;
	const uint16 CurStep = FrameStack[FrameIndex].Step;

	if (CurStep == 0U)
	{
		const int32 ActorSeat = BatchDiscardPool[PoolIdx].ActorSeat;
		const TArray<int32> CardIds = BatchDiscardPool[PoolIdx].EntityCardIds;
		FHeroKillCardMoveBatchRequest Batch;
		Batch.BatchEventId = FrameEventId;
		Batch.ReasonTag = TEXT("Discard");
		for (int32 CardId : CardIds)
		{
			const FHeroKillEntityCard* Entity = Zones.FindEntityCard(CardId);
			if (Entity == nullptr || Entity->Location.Zone != EHeroKillCardZone::Hand || Entity->Location.OwnerSeat != ActorSeat)
			{
				return EHKStepOutcome::Aborted;
			}
			FHeroKillCardMoveItem& Item = Batch.Items.AddDefaulted_GetRef();
			Item.EntityCardId = CardId;
			Item.FromLocation = Entity->Location;
			Item.ToLocation.Zone = EHeroKillCardZone::DiscardPile;
			Item.ToLocation.OwnerSeat = INDEX_NONE;
		}

		FrameStack[FrameIndex].Step = 1U;
		FString MoveErr;
		bool bPushedChild = false;
		uint64 ChildId = 0ULL;
		if (!TryCommitCardMoveAndEmitFacts(Batch, ActorSeat, ActorSeat, FrameEventId, EHeroKillCardZone::DiscardPile, true, MoveErr, bPushedChild, ChildId))
		{
			return (Outcome == EHKBattleOutcome::Faulted) ? EHKStepOutcome::Faulted : EHKStepOutcome::Aborted;
		}
		if (bPushedChild)
		{
			FrameStack[FrameIndex].ExpectedChildEventId = ChildId;
			return EHKStepOutcome::PushedChild;
		}
		return EHKStepOutcome::Progressed;
	}

	return EHKStepOutcome::Completed;
}

EHKStepOutcome FHKCombatKernel::StepSequentialDiscard(int32 FrameIndex)
{
	if (!ConsumeExpectedChildResultInFrames(FrameStack[FrameIndex]))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("SequentialDiscard"), TEXT("子帧结果事件号与父帧期望不匹配。"));
		return EHKStepOutcome::Faulted;
	}

	const uint64 FrameRootId = FrameStack[FrameIndex].RootEventId;
	const uint64 FrameParentId = FrameStack[FrameIndex].ParentEventId;
	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	FSequentialDiscardContext& Ctx = SequentialDiscardPool[FrameStack[FrameIndex].ContextPoolIndex];

	if (Ctx.CompletedDiscards >= Ctx.MaxDiscardCount)
	{
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("SeqDiscardDone"), Ctx.ActorSeat, Ctx.TargetSeat, Ctx.CompletedDiscards, TEXT("ReachedMax"));
		return EHKStepOutcome::Completed;
	}

	const TArray<int32>& HandCards = Zones.GetHandCards(Ctx.TargetSeat);
	const TArray<int32> EquipCards = Zones.GetAllEquipmentCards(Ctx.TargetSeat);
	const TArray<int32>& JudgeCards = Zones.GetJudgmentCards(Ctx.TargetSeat);

	if (HandCards.IsEmpty() && EquipCards.IsEmpty() && JudgeCards.IsEmpty())
	{
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("SeqDiscardEndEmpty"), Ctx.ActorSeat, Ctx.TargetSeat, Ctx.CompletedDiscards, TEXT("LiveThreeZonesEmpty"));
		return EHKStepOutcome::Completed;
	}

	Ctx.TokenToEntityId.Reset();
	OpenRequest.Reset();
	OpenRequest.bOpen = true;
	OpenRequest.BattleId = BattleId;
	OpenRequest.RequestSeq = IssueNextRequestSeq();
	OpenRequest.ResponderSeat = Ctx.ActorSeat;
	OpenRequest.SourceEventId = FrameEventId;
	OpenRequest.SourceFrameKind = EHKFrameKind::SequentialDiscard;
	OpenRequest.Kind = EHKRequestKind::SelectTargetCard;
	OpenRequest.bCanDecline = false;
	OpenRequest.PromptKey = FString::Printf(TEXT("Discard_%d"), Ctx.CompletedDiscards + 1);

	for (int32 idx = 0; idx < HandCards.Num(); ++idx)
	{
		const uint64 Token = IssueNextOpaqueToken();
		Ctx.TokenToEntityId.Add(Token, HandCards[idx]);
		FHKRequestOption& Opt = OpenRequest.Options.AddDefaulted_GetRef();
		Opt.OpaqueToken = Token;
		Opt.PublicLabel = FString::Printf(TEXT("BlindHand_%d"), idx);
		Opt.Zone = EHeroKillCardZone::Hand;
		Opt.bPublicCard = false;
		Opt.PublicEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
	}
	for (int32 CardId : EquipCards)
	{
		const uint64 Token = IssueNextOpaqueToken();
		Ctx.TokenToEntityId.Add(Token, CardId);
		FHKRequestOption& Opt = OpenRequest.Options.AddDefaulted_GetRef();
		Opt.OpaqueToken = Token;
		Opt.PublicLabel = TEXT("PublicEquip");
		Opt.Zone = EHeroKillCardZone::Equipment;
		Opt.bPublicCard = true;
		Opt.PublicEntityCardId = CardId;
	}
	for (int32 CardId : JudgeCards)
	{
		const uint64 Token = IssueNextOpaqueToken();
		Ctx.TokenToEntityId.Add(Token, CardId);
		FHKRequestOption& Opt = OpenRequest.Options.AddDefaulted_GetRef();
		Opt.OpaqueToken = Token;
		Opt.PublicLabel = TEXT("PublicJudgment");
		Opt.Zone = EHeroKillCardZone::Judgment;
		Opt.bPublicCard = true;
		Opt.PublicEntityCardId = CardId;
	}

	Ctx.bWaitingDiscardChoice = true;
	AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("AskDiscard"), Ctx.ActorSeat, Ctx.TargetSeat, OpenRequest.Options.Num(), OpenRequest.PromptKey);
	return EHKStepOutcome::WaitingInput;
}

EHKStepOutcome FHKCombatKernel::StepAfterWindow(int32 FrameIndex)
{
	if (!ConsumeExpectedChildResultInFrames(FrameStack[FrameIndex]))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("AfterWindow"), TEXT("子帧结果事件号与父帧期望不匹配。"));
		return EHKStepOutcome::Faulted;
	}

	const uint64 FrameRootId = FrameStack[FrameIndex].RootEventId;
	const uint64 FrameParentId = FrameStack[FrameIndex].ParentEventId;
	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	const int32 PoolIdx = FrameStack[FrameIndex].ContextPoolIndex;

	if (AfterWindowPool[PoolIdx].CurrentProjectionIndex >= AfterWindowPool[PoolIdx].Projections.Num())
	{
		return EHKStepOutcome::Completed;
	}

	if (!AfterWindowPool[PoolIdx].bProjectionCandidatesCollected)
	{
		CollectAndSortCandidates(AfterWindowPool[PoolIdx]);
		AfterWindowPool[PoolIdx].bProjectionCandidatesCollected = true;
		++FrameStack[FrameIndex].Step;
		return EHKStepOutcome::Progressed;
	}

	while (AfterWindowPool[PoolIdx].NextIndex < AfterWindowPool[PoolIdx].CandidateInstanceIds.Num())
	{
		FAfterWindowContext& Ctx = AfterWindowPool[PoolIdx];
		const FFactPayload& CurFact = Ctx.GetCurrentFact();
		const uint64 InstId = Ctx.CandidateInstanceIds[Ctx.NextIndex];
		const uint32 InstGen = Ctx.CandidateGenerations[Ctx.NextIndex];

		if (Ctx.ResolvedInstanceIds.Contains(InstId))
		{
			++Ctx.NextIndex;
			continue;
		}

		if (!IsSourceEligibleNow(InstId, InstGen, CurFact))
		{
			Ctx.ResolvedInstanceIds.Add(InstId);
			++Ctx.NextIndex;
			continue;
		}

		const FRuntimeSource* Src = FindSourceById(InstId);
		if (Src == nullptr)
		{
			++Ctx.NextIndex;
			continue;
		}

		if (!Src->Def.bMandatory && Ctx.CancelledOptionalSeatsThisOpportunity.Contains(Src->Def.OwnerSeat))
		{
			Ctx.ResolvedInstanceIds.Add(InstId);
			++Ctx.NextIndex;
			continue;
		}

		if (!Src->Def.bMandatory)
		{
			TArray<uint64> SameGroup;
			for (int32 j = Ctx.NextIndex; j < Ctx.CandidateInstanceIds.Num(); ++j)
			{
				const uint64 PeerId = Ctx.CandidateInstanceIds[j];
				if (Ctx.ResolvedInstanceIds.Contains(PeerId))
				{
					continue;
				}
				const FRuntimeSource* Peer = FindSourceById(PeerId);
				if (Peer == nullptr || Peer->Def.bMandatory)
				{
					break;
				}
				if (Peer->Def.OwnerSeat == Src->Def.OwnerSeat
					&& Peer->Def.SpecialDepOrder == Src->Def.SpecialDepOrder
					&& Peer->Def.Priority == Src->Def.Priority)
				{
					if (IsSourceEligibleNow(PeerId, Ctx.CandidateGenerations[j], CurFact))
					{
						SameGroup.Add(PeerId);
					}
				}
				else
				{
					break;
				}
			}

			if (SameGroup.Num() > 1)
			{
				Ctx.bWaitingOrderChoice = true;
				Ctx.OrderChoiceSeat = Src->Def.OwnerSeat;
				Ctx.OrderChoicePriority = Src->Def.Priority;
				Ctx.TokenToInstanceId.Reset();
				OpenRequest.Reset();
				OpenRequest.bOpen = true;
				OpenRequest.BattleId = BattleId;
				OpenRequest.RequestSeq = IssueNextRequestSeq();
				OpenRequest.ResponderSeat = Src->Def.OwnerSeat;
				OpenRequest.SourceEventId = FrameEventId;
				OpenRequest.SourceFrameKind = EHKFrameKind::AfterWindow;
				OpenRequest.Kind = EHKRequestKind::SkillOrderChoice;
				OpenRequest.bCanDecline = false;
				OpenRequest.PromptKey = TEXT("ChooseOptionalOrder");
				for (uint64 GroupId : SameGroup)
				{
					const FRuntimeSource* Peer = FindSourceById(GroupId);
					const uint64 Token = IssueNextOpaqueToken();
					Ctx.TokenToInstanceId.Add(Token, GroupId);
					FHKRequestOption& Opt = OpenRequest.Options.AddDefaulted_GetRef();
					Opt.OpaqueToken = Token;
					Opt.OptionKey = Peer ? Peer->Def.SourceKey : FString();
					Opt.PublicLabel = Opt.OptionKey;
				}
				AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("AskOrderChoice"), Src->Def.OwnerSeat, CurFact.SubjectSeat, SameGroup.Num(), TEXT(""));
				return EHKStepOutcome::WaitingInput;
			}
		}

		if (Src->Def.bMandatory)
		{
			const FRuntimeSource SourceCopy = *Src;
			const FFactPayload FactCopy = CurFact;
			Ctx.ResolvedInstanceIds.Add(InstId);
			++Ctx.NextIndex;
			++FrameStack[FrameIndex].Step;
			bool bPushedChild = false;
			uint64 ChildId = 0ULL;
			bool bFaulted = false;
			TryExecuteSourceEffect(SourceCopy, FactCopy, FrameEventId, bPushedChild, ChildId, bFaulted);
			if (bFaulted)
			{
				return EHKStepOutcome::Faulted;
			}
			if (bPushedChild)
			{
				FrameStack[FrameIndex].ExpectedChildEventId = ChildId;
				return EHKStepOutcome::PushedChild;
			}
			return EHKStepOutcome::Progressed;
		}

		Ctx.bWaitingConfirm = true;
		Ctx.ActiveCandidateId = InstId;
		Ctx.ActiveCandidateGen = InstGen;
		OpenRequest.Reset();
		OpenRequest.bOpen = true;
		OpenRequest.BattleId = BattleId;
		OpenRequest.RequestSeq = IssueNextRequestSeq();
		OpenRequest.ResponderSeat = Src->Def.OwnerSeat;
		OpenRequest.SourceEventId = FrameEventId;
		OpenRequest.SourceFrameKind = EHKFrameKind::AfterWindow;
		OpenRequest.Kind = EHKRequestKind::SkillConfirm;
		OpenRequest.bCanDecline = true;
		OpenRequest.PromptKey = Src->Def.SourceKey;
		AppendTrace(FrameRootId, FrameParentId, FrameEventId, TEXT("AskSkillConfirm"), Src->Def.OwnerSeat, CurFact.SubjectSeat, 0, Src->Def.SourceKey);
		return EHKStepOutcome::WaitingInput;
	}

	// 同事实包下一投影（如 HandEmpty 结清后进入 CardsMoved）：零额外预算扣减。
	FAfterWindowContext& CtxAfter = AfterWindowPool[PoolIdx];
	if (CtxAfter.CurrentProjectionIndex + 1 < CtxAfter.Projections.Num())
	{
		++CtxAfter.CurrentProjectionIndex;
		CtxAfter.bProjectionCandidatesCollected = false;
		CtxAfter.CandidateInstanceIds.Reset();
		CtxAfter.CandidateGenerations.Reset();
		CtxAfter.NextIndex = 0;
		CtxAfter.CancelledOptionalSeatsThisOpportunity.Reset();
		CtxAfter.ResolvedInstanceIds.Reset();
		++FrameStack[FrameIndex].Step;
		return EHKStepOutcome::Progressed;
	}

	return EHKStepOutcome::Completed;
}

EHKStepOutcome FHKCombatKernel::StepInheritAndHeal(int32 FrameIndex)
{
	if (!ConsumeExpectedChildResultInFrames(FrameStack[FrameIndex]))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("InheritAndHeal"), TEXT("子帧结果事件号与父帧期望不匹配。"));
		return EHKStepOutcome::Faulted;
	}

	const uint64 FrameEventId = FrameStack[FrameIndex].EventId;
	const int32 PoolIdx = FrameStack[FrameIndex].ContextPoolIndex;
	const uint16 CurStep = FrameStack[FrameIndex].Step;

	if (CurStep == 0U)
	{
		const int32 OwnerSeat = InheritAndHealPool[PoolIdx].OwnerSeat;
		const TArray<int32> CardIds = InheritAndHealPool[PoolIdx].DiscardedCardIds;
		FrameStack[FrameIndex].Step = 1U;

		FHeroKillCardMoveBatchRequest Batch;
		Batch.BatchEventId = FrameEventId;
		Batch.ReasonTag = TEXT("InheritDiscarded");
		for (int32 CardId : CardIds)
		{
			const FHeroKillEntityCard* Entity = Zones.FindEntityCard(CardId);
			if (Entity != nullptr && Entity->Location.Zone == EHeroKillCardZone::DiscardPile)
			{
				FHeroKillCardMoveItem& Item = Batch.Items.AddDefaulted_GetRef();
				Item.EntityCardId = CardId;
				Item.FromLocation = Entity->Location;
				Item.ToLocation.Zone = EHeroKillCardZone::Hand;
				Item.ToLocation.OwnerSeat = OwnerSeat;
			}
		}
		if (!Batch.Items.IsEmpty())
		{
			FString MoveErr;
			bool bPushedChild = false;
			uint64 ChildId = 0ULL;
			if (!TryCommitCardMoveAndEmitFacts(Batch, OwnerSeat, OwnerSeat, FrameEventId, EHeroKillCardZone::Hand, true, MoveErr, bPushedChild, ChildId))
			{
				return EHKStepOutcome::Faulted;
			}
			if (bPushedChild)
			{
				FrameStack[FrameIndex].ExpectedChildEventId = ChildId;
				return EHKStepOutcome::PushedChild;
			}
		}
		return EHKStepOutcome::Progressed;
	}

	if (CurStep == 1U)
	{
		const int32 OwnerSeat = InheritAndHealPool[PoolIdx].OwnerSeat;
		const int32 HealAmount = InheritAndHealPool[PoolIdx].HealAmount;
		const FString SourceKey = InheritAndHealPool[PoolIdx].SourceKey;
		FrameStack[FrameIndex].Step = 2U;

		FString HealErr;
		bool bPushedChild = false;
		uint64 ChildId = 0ULL;
		if (!TryCommitHealAndEmitFacts(OwnerSeat, HealAmount, FrameEventId, SourceKey, HealErr, bPushedChild, ChildId))
		{
			return EHKStepOutcome::Faulted;
		}
		if (bPushedChild)
		{
			FrameStack[FrameIndex].ExpectedChildEventId = ChildId;
			return EHKStepOutcome::PushedChild;
		}
		return EHKStepOutcome::Progressed;
	}

	return EHKStepOutcome::Completed;
}
