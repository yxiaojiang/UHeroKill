// 版权与工程归属：HeroKill
// 职责：实现 FHKCombatKernel 的决策路由、唯一移牌/摸牌/回复写点、规则效果执行、席位优先候选收集与双点资格重验。
// 依赖：HKCombatKernel.h 与 UE Core。复用真实 CardZoneManager / BattleRng / Permyriad。
// 生命周期边界：仅通过下标访问 FrameStack，禁止跨压栈持有帧引用；严禁递归调用推进循环。

#include "Kernel/HKCombatKernel.h"

bool FHKCombatKernel::HandleDecisionForTopFrame(const FHKDecisionSubmission& Submission, FString& OutError)
{
	const int32 TopIdx = FrameStack.Num() - 1;
	const uint64 TopRootId = FrameStack[TopIdx].RootEventId;
	const uint64 TopParentId = FrameStack[TopIdx].ParentEventId;
	const uint64 TopEventId = FrameStack[TopIdx].EventId;
	const int32 TopPoolIdx = FrameStack[TopIdx].ContextPoolIndex;

	if (OpenRequest.Kind == EHKRequestKind::BeforeReplaceConfirm)
	{
		FAttackStrikeContext& Ctx = AttackStrikePool[TopPoolIdx];
		if (!Submission.bAccept && !OpenRequest.bCanDecline)
		{
			OutError = TEXT("强制前置替代不可放弃。");
			return false;
		}
		OpenRequest.Reset();
		if (Submission.bAccept)
		{
			const FRuntimeSource* Src = FindSourceById(Ctx.ReplaceSourceInstanceId);
			if (Src != nullptr && Src->bPresent && Players[Src->Def.OwnerSeat].bAlive)
			{
				Ctx.bDamagePrevented = true;
				Ctx.PendingDiscardCount = FMath::Max(1, Src->Def.ParamValue);
				AppendTrace(TopRootId, TopParentId, TopEventId, TEXT("BeforeReplaceLocked"), Ctx.AttackerSeat, Ctx.TargetSeat, Ctx.PendingDiscardCount, Src->Def.SourceKey);
				AppendPublicLog(FString::Printf(TEXT("座位 %d 发动 %s，锁定防伤"), Ctx.AttackerSeat, *Src->Def.SourceKey));
			}
		}
		else
		{
			AppendTrace(TopRootId, TopParentId, TopEventId, TEXT("BeforeReplaceDeclined"), Ctx.AttackerSeat, Ctx.TargetSeat, 0, TEXT(""));
		}
		FrameStack[TopIdx].Step = 1U;
		return true;
	}

	if (OpenRequest.Kind == EHKRequestKind::SelectTargetCard)
	{
		const int32 ActorSeat = SequentialDiscardPool[TopPoolIdx].ActorSeat;
		const int32 TargetSeat = SequentialDiscardPool[TopPoolIdx].TargetSeat;
		if (!Submission.bAccept)
		{
			OutError = TEXT("强制选牌不可放弃。");
			return false;
		}
		const int32* FoundCardId = SequentialDiscardPool[TopPoolIdx].TokenToEntityId.Find(Submission.ChosenToken);
		if (FoundCardId == nullptr)
		{
			OutError = TEXT("所选令牌无效或已过期。");
			return false;
		}
		const int32 ChosenEntityId = *FoundCardId;
		const FHeroKillEntityCard* Entity = Zones.FindEntityCard(ChosenEntityId);
		if (Entity == nullptr || Entity->Location.OwnerSeat != TargetSeat
			|| (Entity->Location.Zone != EHeroKillCardZone::Hand
				&& Entity->Location.Zone != EHeroKillCardZone::Equipment
				&& Entity->Location.Zone != EHeroKillCardZone::Judgment))
		{
			OutError = TEXT("所选实体牌当前已不在目标合法三区内。");
			return false;
		}

		FHeroKillCardMoveBatchRequest Batch;
		Batch.BatchEventId = TopEventId;
		Batch.ReasonTag = TEXT("SequentialDiscard");
		FHeroKillCardMoveItem& Item = Batch.Items.AddDefaulted_GetRef();
		Item.EntityCardId = ChosenEntityId;
		Item.FromLocation = Entity->Location;
		Item.ToLocation.Zone = EHeroKillCardZone::DiscardPile;
		Item.ToLocation.OwnerSeat = INDEX_NONE;

		bool bPushedChild = false;
		uint64 ChildId = 0ULL;
		if (!TryCommitCardMoveAndEmitFacts(Batch, TargetSeat, ActorSeat, TopEventId, EHeroKillCardZone::DiscardPile, true, OutError, bPushedChild, ChildId))
		{
			return false;
		}

		OpenRequest.Reset();
		SequentialDiscardPool[TopPoolIdx].bWaitingDiscardChoice = false;
		SequentialDiscardPool[TopPoolIdx].TokenToEntityId.Reset();
		++SequentialDiscardPool[TopPoolIdx].CompletedDiscards;
		++FrameStack[TopIdx].Step;
		if (bPushedChild)
		{
			FrameStack[TopIdx].ExpectedChildEventId = ChildId;
		}
		return true;
	}

	if (OpenRequest.Kind == EHKRequestKind::SkillOrderChoice)
	{
		FAfterWindowContext& Ctx = AfterWindowPool[TopPoolIdx];
		if (!Submission.bAccept)
		{
			OutError = TEXT("同级可选技选序不可放弃。");
			return false;
		}
		const uint64* ChosenInstId = Ctx.TokenToInstanceId.Find(Submission.ChosenToken);
		if (ChosenInstId == nullptr)
		{
			OutError = TEXT("选序令牌无效或已过期。");
			return false;
		}
		const int32 FoundIdx = Ctx.CandidateInstanceIds.Find(*ChosenInstId);
		if (FoundIdx == INDEX_NONE || FoundIdx < Ctx.NextIndex)
		{
			OutError = TEXT("所选技能不在当前待排集合内。");
			return false;
		}
		if (FoundIdx != Ctx.NextIndex)
		{
			Ctx.CandidateInstanceIds.Swap(Ctx.NextIndex, FoundIdx);
			Ctx.CandidateGenerations.Swap(Ctx.NextIndex, FoundIdx);
		}
		OpenRequest.Reset();
		Ctx.bWaitingOrderChoice = false;
		Ctx.TokenToInstanceId.Reset();

		const uint64 SelectedId = Ctx.CandidateInstanceIds[Ctx.NextIndex];
		const uint32 SelectedGen = Ctx.CandidateGenerations[Ctx.NextIndex];
		const FRuntimeSource* Src = FindSourceById(SelectedId);
		if (Src != nullptr)
		{
			Ctx.bWaitingConfirm = true;
			Ctx.ActiveCandidateId = SelectedId;
			Ctx.ActiveCandidateGen = SelectedGen;
			OpenRequest.bOpen = true;
			OpenRequest.BattleId = BattleId;
			OpenRequest.RequestSeq = IssueNextRequestSeq();
			OpenRequest.ResponderSeat = Src->Def.OwnerSeat;
			OpenRequest.SourceEventId = TopEventId;
			OpenRequest.SourceFrameKind = EHKFrameKind::AfterWindow;
			OpenRequest.Kind = EHKRequestKind::SkillConfirm;
			OpenRequest.bCanDecline = true;
			OpenRequest.PromptKey = Src->Def.SourceKey;
			AppendTrace(TopRootId, TopParentId, TopEventId, TEXT("OrderChosen"), Src->Def.OwnerSeat, Ctx.GetCurrentFact().SubjectSeat, 0, Src->Def.SourceKey);
		}
		return true;
	}

	if (OpenRequest.Kind == EHKRequestKind::SkillConfirm)
	{
		FAfterWindowContext& Ctx = AfterWindowPool[TopPoolIdx];
		const uint64 CandId = Ctx.ActiveCandidateId;
		const uint32 CandGen = Ctx.ActiveCandidateGen;
		const FFactPayload FactCopy = Ctx.GetCurrentFact();
		OpenRequest.Reset();
		Ctx.bWaitingConfirm = false;

		if (!Submission.bAccept)
		{
			Ctx.ResolvedInstanceIds.Add(CandId);
			++Ctx.NextIndex;
			++FrameStack[TopIdx].Step;
			const FRuntimeSource* Src = FindSourceById(CandId);
			AppendTrace(TopRootId, TopParentId, TopEventId, TEXT("SkillDeclined"), Submission.ResponderSeat, FactCopy.SubjectSeat, 0, Src ? Src->Def.SourceKey : FString());
			return true;
		}

		if (!IsSourceEligibleNow(CandId, CandGen, FactCopy))
		{
			Ctx.ResolvedInstanceIds.Add(CandId);
			++Ctx.NextIndex;
			++FrameStack[TopIdx].Step;
			return true;
		}

		const FRuntimeSource* Src = FindSourceById(CandId);
		if (Src != nullptr && Src->Def.bRequiresPayment)
		{
			Ctx.bWaitingPayment = true;
			OpenRequest.bOpen = true;
			OpenRequest.BattleId = BattleId;
			OpenRequest.RequestSeq = IssueNextRequestSeq();
			OpenRequest.ResponderSeat = Src->Def.OwnerSeat;
			OpenRequest.SourceEventId = TopEventId;
			OpenRequest.SourceFrameKind = EHKFrameKind::AfterWindow;
			OpenRequest.Kind = EHKRequestKind::SkillPayment;
			OpenRequest.bCanDecline = true;
			OpenRequest.PromptKey = Src->Def.SourceKey;
			AppendTrace(TopRootId, TopParentId, TopEventId, TEXT("AskSkillPayment"), Src->Def.OwnerSeat, FactCopy.SubjectSeat, 0, Src->Def.SourceKey);
			return true;
		}

		Ctx.ResolvedInstanceIds.Add(CandId);
		++Ctx.NextIndex;
		++FrameStack[TopIdx].Step;
		if (Src != nullptr)
		{
			const FRuntimeSource SourceCopy = *Src;
			bool bPushedChild = false;
			uint64 ChildId = 0ULL;
			bool bFaulted = false;
			TryExecuteSourceEffect(SourceCopy, FactCopy, TopEventId, bPushedChild, ChildId, bFaulted);
			if (bPushedChild && FrameStack.IsValidIndex(TopIdx))
			{
				FrameStack[TopIdx].ExpectedChildEventId = ChildId;
			}
		}
		return true;
	}

	if (OpenRequest.Kind == EHKRequestKind::SkillPayment)
	{
		FAfterWindowContext& Ctx = AfterWindowPool[TopPoolIdx];
		const uint64 CandId = Ctx.ActiveCandidateId;
		const uint32 CandGen = Ctx.ActiveCandidateGen;
		const FFactPayload FactCopy = Ctx.GetCurrentFact();
		const FRuntimeSource* Src = FindSourceById(CandId);
		OpenRequest.Reset();
		Ctx.bWaitingPayment = false;
		Ctx.ResolvedInstanceIds.Add(CandId);
		++Ctx.NextIndex;
		++FrameStack[TopIdx].Step;

		if (!Submission.bAccept || Submission.bCancelPayment)
		{
			Ctx.CancelledOptionalSeatsThisOpportunity.Add(Submission.ResponderSeat);
			AppendTrace(TopRootId, TopParentId, TopEventId, TEXT("PayCancelledOpportunity"), Submission.ResponderSeat, FactCopy.SubjectSeat, 0, Src ? Src->Def.SourceKey : FString());
			return true;
		}

		// 支付返回产生真实效果前再次重验当前资格。
		if (!IsSourceEligibleNow(CandId, CandGen, FactCopy) || Src == nullptr)
		{
			return true;
		}

		const FRuntimeSource SourceCopy = *Src;
		bool bPushedChild = false;
		uint64 ChildId = 0ULL;
		bool bFaulted = false;
		TryExecuteSourceEffect(SourceCopy, FactCopy, TopEventId, bPushedChild, ChildId, bFaulted);
		if (bPushedChild && FrameStack.IsValidIndex(TopIdx))
		{
			FrameStack[TopIdx].ExpectedChildEventId = ChildId;
		}
		return true;
	}

	if (OpenRequest.Kind == EHKRequestKind::DyingRescue)
	{
		const int32 DyingSeat = DyingPool[TopPoolIdx].DyingSeat;
		const int32 RescueRound = DyingPool[TopPoolIdx].RescueRound;

		if (Submission.bAccept)
		{
			FString HealErr;
			bool bPushedChild = false;
			uint64 ChildId = 0ULL;
			if (!TryCommitHealAndEmitFacts(
				DyingSeat,
				1,
				TopEventId,
				FString::Printf(TEXT("Rescue_R%d"), RescueRound),
				HealErr,
				bPushedChild,
				ChildId))
			{
				if (Outcome == EHKBattleOutcome::Faulted)
				{
					return true;
				}
				OutError = HealErr;
				return false;
			}

			OpenRequest.Reset();
			DyingPool[TopPoolIdx].bWaitingRescue = false;
			DyingPool[TopPoolIdx].bAnyRecoverThisRound = true;
			++FrameStack[TopIdx].Step;
			if (bPushedChild)
			{
				FrameStack[TopIdx].ExpectedChildEventId = ChildId;
			}
			AppendTrace(TopRootId, TopParentId, TopEventId, TEXT("RescueApplied"), Submission.ResponderSeat, DyingSeat, Players[DyingSeat].CurrentHp, FString::Printf(TEXT("Round%d"), RescueRound));
			AppendPublicLog(FString::Printf(TEXT("座位 %d 救援座位 %d"), Submission.ResponderSeat, DyingSeat));
		}
		else
		{
			OpenRequest.Reset();
			DyingPool[TopPoolIdx].bWaitingRescue = false;
			++FrameStack[TopIdx].Step;
			AppendTrace(TopRootId, TopParentId, TopEventId, TEXT("RescueDeclined"), Submission.ResponderSeat, DyingSeat, RescueRound, TEXT(""));
		}
		return true;
	}

	OutError = TEXT("未处理的开放请求类型。");
	return false;
}

bool FHKCombatKernel::TryCommitCardMoveAndEmitFacts(
	const FHeroKillCardMoveBatchRequest& MoveReq,
	int32 SubjectSeat,
	int32 ActorSeat,
	uint64 ParentEventId,
	EHeroKillCardZone PrimaryToZone,
	bool bEmitFactWindow,
	FString& OutError,
	bool& bOutPushedChild,
	uint64& OutChildEventId)
{
	bOutPushedChild = false;
	OutChildEventId = 0ULL;

	int32 HandCardsInBatch = 0;
	TSet<int32> SeenIds;
	for (const FHeroKillCardMoveItem& Item : MoveReq.Items)
	{
		if (SeenIds.Contains(Item.EntityCardId))
		{
			OutError = TEXT("移牌批次包含重复实体牌 ID，整批原子拒绝。");
			return false;
		}
		SeenIds.Add(Item.EntityCardId);
		if (Item.FromLocation.Zone == EHeroKillCardZone::Hand && Item.FromLocation.OwnerSeat == SubjectSeat)
		{
			++HandCardsInBatch;
		}
	}
	const int32 HandCountBefore = Players.IsValidIndex(SubjectSeat)
		? Zones.GetHandCards(SubjectSeat).Num()
		: 0;

	// 单次独立移牌事实包仅占 1 格预算；同包多投影（如 HandEmpty + CardsMoved）零额外扣减。
	const int32 RequiredBudget = bEmitFactWindow ? 1 : 0;
	if (RequiredBudget > 0)
	{
		FString BudgetErr;
		if (!TryReserveBudget(RequiredBudget, BudgetErr))
		{
			SealFault(EHKFaultCode::BudgetExceeded, TEXT("CardMoveWritePoint"), BudgetErr);
			OutError = BudgetErr;
			return false;
		}
	}

	const FHeroKillCardMoveResult MoveRes = Zones.MoveCards(MoveReq);
	if (!MoveRes.bSuccess)
	{
		ReleaseBudgetReservation(RequiredBudget);
		OutError = MoveRes.ErrorReason;
		return false;
	}

	TArray<int32> MovedCardIds;
	MovedCardIds.Reserve(MoveRes.Records.Num());
	for (const FHeroKillCardMoveRecord& Rec : MoveRes.Records)
	{
		MovedCardIds.Add(Rec.EntityCardId);
	}

	const bool bActuallyEmptied = (HandCountBefore > 0) && Players.IsValidIndex(SubjectSeat) && Zones.GetHandCards(SubjectSeat).IsEmpty();
	uint64 CarrierRootId = Budget.ActiveRootEventId;
	uint64 CarrierParentId = 0ULL;
	TryGetFrameIdentity(ParentEventId, CarrierRootId, CarrierParentId);
	AppendTrace(CarrierRootId, CarrierParentId, ParentEventId, TEXT("CardsMovedCommit"), ActorSeat, SubjectSeat, MovedCardIds.Num(), MoveReq.ReasonTag);
	AppendPublicLog(FString::Printf(TEXT("座位 %d 发生 %d 张牌移动（%s）"), SubjectSeat, MovedCardIds.Num(), *MoveReq.ReasonTag));

	if (bEmitFactWindow)
	{
		uint32 WinGen = 0U;
		const int32 WinIdx = AllocAfterWindowContext(WinGen);
		FAfterWindowContext& WinCtx = AfterWindowPool[WinIdx];

		// 同一事实包内先派发空手投影（如强运补牌），再派发移牌投影（如第三方承接），共占 1 帧 1 预算。
		if (bActuallyEmptied)
		{
			FFactPayload& EmptyProj = WinCtx.Projections.AddDefaulted_GetRef();
			EmptyProj.FactEventId = MoveReq.BatchEventId;
			EmptyProj.Moment = EHKTriggerMoment::HandEmpty;
			EmptyProj.SubjectSeat = SubjectSeat;
			EmptyProj.ActorSeat = ActorSeat;
			EmptyProj.ToZone = PrimaryToZone;
			EmptyProj.NumericValue = HandCardsInBatch;
			EmptyProj.ReasonTag = MoveReq.ReasonTag;
		}
		FFactPayload& MoveProj = WinCtx.Projections.AddDefaulted_GetRef();
		MoveProj.FactEventId = MoveReq.BatchEventId;
		MoveProj.Moment = EHKTriggerMoment::CardsMoved;
		MoveProj.SubjectSeat = SubjectSeat;
		MoveProj.ActorSeat = ActorSeat;
		MoveProj.ToZone = PrimaryToZone;
		MoveProj.CardIds = MovedCardIds;
		MoveProj.ReasonTag = MoveReq.ReasonTag;

		uint64 WinId = 0ULL;
		if (!TryPushFrame(EHKFrameKind::AfterWindow, ParentEventId, WinIdx, WinGen, true, WinId))
		{
			OutError = FaultInfo.Reason;
			return false;
		}
		if (bActuallyEmptied)
		{
			AppendTrace(Budget.ActiveRootEventId, ParentEventId, WinId, TEXT("HandEmptyFact"), ActorSeat, SubjectSeat, HandCardsInBatch, MoveReq.ReasonTag);
		}
		bOutPushedChild = true;
		OutChildEventId = WinId;
	}

	return true;
}

bool FHKCombatKernel::TryCommitDrawAndEmitFacts(
	int32 Seat,
	int32 DrawCount,
	uint64 ParentEventId,
	FString& OutError,
	bool& bOutPushedChild,
	uint64& OutChildEventId)
{
	bOutPushedChild = false;
	OutChildEventId = 0ULL;

	if (!Players.IsValidIndex(Seat) || DrawCount <= 0)
	{
		OutError = TEXT("摸牌参数非法。");
		return false;
	}

	FString BudgetErr;
	if (!TryReserveBudget(1, BudgetErr))
	{
		SealFault(EHKFaultCode::BudgetExceeded, TEXT("DrawWritePoint"), BudgetErr);
		OutError = BudgetErr;
		return false;
	}

	const FHeroKillDrawResult DrawRes = Zones.DrawCards(Seat, DrawCount, Rng, ParentEventId);
	if (!DrawRes.bSuccess)
	{
		ReleaseBudgetReservation(1);
		OutError = DrawRes.ErrorReason;
		return false;
	}

	uint64 CarrierRootId = Budget.ActiveRootEventId;
	uint64 CarrierParentId = 0ULL;
	TryGetFrameIdentity(ParentEventId, CarrierRootId, CarrierParentId);
	AppendTrace(CarrierRootId, CarrierParentId, ParentEventId, TEXT("DrawCards"), Seat, Seat, DrawRes.DrawnEntityIds.Num(), TEXT(""));
	AppendPublicLog(FString::Printf(TEXT("座位 %d 摸了 %d 张牌"), Seat, DrawRes.DrawnEntityIds.Num()));

	if (DrawRes.DrawnEntityIds.IsEmpty())
	{
		ReleaseBudgetReservation(1);
		return true;
	}

	uint32 WinGen = 0U;
	const int32 WinIdx = AllocAfterWindowContext(WinGen);
	FAfterWindowContext& WinCtx = AfterWindowPool[WinIdx];
	FFactPayload& MoveProj = WinCtx.Projections.AddDefaulted_GetRef();
	MoveProj.FactEventId = ParentEventId;
	MoveProj.Moment = EHKTriggerMoment::CardsMoved;
	MoveProj.SubjectSeat = Seat;
	MoveProj.ActorSeat = Seat;
	MoveProj.ToZone = EHeroKillCardZone::Hand;
	MoveProj.CardIds = DrawRes.DrawnEntityIds;
	MoveProj.ReasonTag = TEXT("Draw");

	uint64 WinId = 0ULL;
	if (!TryPushFrame(EHKFrameKind::AfterWindow, ParentEventId, WinIdx, WinGen, true, WinId))
	{
		OutError = FaultInfo.Reason;
		return false;
	}
	bOutPushedChild = true;
	OutChildEventId = WinId;
	return true;
}

bool FHKCombatKernel::TryCommitHealAndEmitFacts(
	int32 Seat,
	int32 HealAmount,
	uint64 ParentEventId,
	const FString& SourceKey,
	FString& OutError,
	bool& bOutPushedChild,
	uint64& OutChildEventId)
{
	bOutPushedChild = false;
	OutChildEventId = 0ULL;

	if (!Players.IsValidIndex(Seat) || !Players[Seat].bAlive || HealAmount <= 0)
	{
		return true;
	}

	FHeroKillPlayerState& Player = Players[Seat];
	const int32 NewHp = FMath::Min(Player.MaxHp, Player.CurrentHp + HealAmount);
	const int32 ActualHeal = NewHp - Player.CurrentHp;
	if (ActualHeal <= 0)
	{
		return true;
	}

	// 统一识别目标席是否处于活跃濒死祖先子树内：濒死期间回至 <=0 仍保持在场，脱险至 >=1 前一次性预留尚未预留的父伤后窗额度。
	int32 ActiveDyingPoolIdx = INDEX_NONE;
	int32 UnreservedParentDamagePoolIdx = INDEX_NONE;
	for (int32 i = FrameStack.Num() - 1; i >= 0; --i)
	{
		if (FrameStack[i].Kind == EHKFrameKind::Dying)
		{
			const int32 DyingIdx = FrameStack[i].ContextPoolIndex;
			if (DyingPool.IsValidIndex(DyingIdx) && DyingPool[DyingIdx].DyingSeat == Seat)
			{
				ActiveDyingPoolIdx = DyingIdx;
				if (NewHp >= 1 && i > 0 && FrameStack[i - 1].Kind == EHKFrameKind::Damage)
				{
					const int32 DmgIdx = FrameStack[i - 1].ContextPoolIndex;
					if (DamagePool.IsValidIndex(DmgIdx)
						&& DamagePool[DmgIdx].TargetSeat == Seat
						&& !DamagePool[DmgIdx].bAfterDamageReserved)
					{
						UnreservedParentDamagePoolIdx = DmgIdx;
					}
				}
				break;
			}
		}
	}

	const bool bAllowNonPositiveHp = (ActiveDyingPoolIdx != INDEX_NONE);
	const int32 TotalRequired = 1 + ((UnreservedParentDamagePoolIdx != INDEX_NONE) ? 1 : 0);
	FString BudgetErr;
	if (!TryReserveBudget(TotalRequired, BudgetErr))
	{
		SealFault(EHKFaultCode::BudgetExceeded, TEXT("HealWritePoint"), BudgetErr);
		OutError = BudgetErr;
		return false;
	}

	if (UnreservedParentDamagePoolIdx != INDEX_NONE)
	{
		DamagePool[UnreservedParentDamagePoolIdx].bAfterDamageReserved = true;
	}
	if (ActiveDyingPoolIdx != INDEX_NONE)
	{
		DyingPool[ActiveDyingPoolIdx].bAnyRecoverThisRound = true;
	}

	Player.ApplyResolutionHp(NewHp, bAllowNonPositiveHp);
	uint64 CarrierRootId = Budget.ActiveRootEventId;
	uint64 CarrierParentId = 0ULL;
	TryGetFrameIdentity(ParentEventId, CarrierRootId, CarrierParentId);
	AppendTrace(CarrierRootId, CarrierParentId, ParentEventId, TEXT("HealCommitted"), Seat, Seat, NewHp, SourceKey);
	AppendPublicLog(FString::Printf(TEXT("座位 %d 回复 %d 点体力"), Seat, ActualHeal));

	uint32 WinGen = 0U;
	const int32 WinIdx = AllocAfterWindowContext(WinGen);
	FAfterWindowContext& WinCtx = AfterWindowPool[WinIdx];
	FFactPayload& RecoverProj = WinCtx.Projections.AddDefaulted_GetRef();
	RecoverProj.FactEventId = ParentEventId;
	RecoverProj.Moment = EHKTriggerMoment::AfterRecover;
	RecoverProj.SubjectSeat = Seat;
	RecoverProj.ActorSeat = Seat;
	RecoverProj.NumericValue = ActualHeal;
	RecoverProj.ReasonTag = SourceKey;

	uint64 WinId = 0ULL;
	if (!TryPushFrame(EHKFrameKind::AfterWindow, ParentEventId, WinIdx, WinGen, true, WinId))
	{
		OutError = FaultInfo.Reason;
		return false;
	}
	bOutPushedChild = true;
	OutChildEventId = WinId;
	return true;
}

bool FHKCombatKernel::TryExecuteSourceEffect(
	const FRuntimeSource& Source,
	const FFactPayload& Fact,
	uint64 WindowEventId,
	bool& bOutPushedChild,
	uint64& OutChildEventId,
	bool& bOutFaulted)
{
	bOutPushedChild = false;
	OutChildEventId = 0ULL;
	bOutFaulted = false;

	uint64 WinRootId = Budget.ActiveRootEventId;
	uint64 WinParentId = 0ULL;
	TryGetFrameIdentity(WindowEventId, WinRootId, WinParentId);

	if (Source.Def.bUseProbability)
	{
		FHeroKillPermyriadRequest ProbReq;
		ProbReq.Threshold = Source.Def.ProbThresholdBp;
		ProbReq.SkillId = Source.Def.SourceKey;
		ProbReq.EventId = FString::Printf(TEXT("%llu"), WindowEventId);
		FHeroKillPermyriadResult ProbRes;
		FString ProbErr;
		if (!FHeroKillPermyriad::TryRoll(Rng, ProbReq, NaturalRollStats, ProbRes, ProbErr))
		{
			SealFault(EHKFaultCode::InternalWriteFailure, Source.Def.SourceKey, ProbErr);
			bOutFaulted = true;
			return false;
		}
		AppendTrace(WinRootId, WinParentId, WindowEventId, TEXT("ProbRoll"), Source.Def.OwnerSeat, Fact.SubjectSeat, ProbRes.bSuccess ? 1 : 0, Source.Def.SourceKey);
		if (!ProbRes.bSuccess)
		{
			return true;
		}
	}

	if (Source.Def.EffectKind == EHKPilotEffectKind::DrawCards)
	{
		FString DrawErr;
		if (!TryCommitDrawAndEmitFacts(Source.Def.OwnerSeat, Source.Def.ParamValue, WindowEventId, DrawErr, bOutPushedChild, OutChildEventId))
		{
			if (Outcome != EHKBattleOutcome::Faulted)
			{
				SealFault(EHKFaultCode::InternalWriteFailure, Source.Def.SourceKey, DrawErr);
			}
			bOutFaulted = true;
			return false;
		}
		AppendTrace(WinRootId, WinParentId, WindowEventId, TEXT("EffectExecuted"), Source.Def.OwnerSeat, Fact.SubjectSeat, Source.Def.ParamValue, Source.Def.SourceKey);
		return true;
	}

	if (Source.Def.EffectKind == EHKPilotEffectKind::InheritDiscardedAndOptionalHeal)
	{
		FString BudgetErr;
		if (!TryReserveBudget(1, BudgetErr))
		{
			SealFault(EHKFaultCode::BudgetExceeded, Source.Def.SourceKey, BudgetErr);
			bOutFaulted = true;
			return false;
		}
		uint32 ChildGen = 0U;
		const int32 ChildIdx = AllocInheritAndHealContext(ChildGen);
		FInheritAndHealContext& ChildCtx = InheritAndHealPool[ChildIdx];
		ChildCtx.OwnerSeat = Source.Def.OwnerSeat;
		ChildCtx.HealAmount = FMath::Max(1, Source.Def.ParamValue);
		ChildCtx.SourceKey = Source.Def.SourceKey;
		ChildCtx.DiscardedCardIds = Fact.CardIds;

		uint64 ChildId = 0ULL;
		if (!TryPushFrame(EHKFrameKind::InheritAndHeal, WindowEventId, ChildIdx, ChildGen, true, ChildId))
		{
			bOutFaulted = true;
			return false;
		}
		AppendTrace(WinRootId, WindowEventId, ChildId, TEXT("InheritAndHealStarted"), Source.Def.OwnerSeat, Fact.SubjectSeat, ChildCtx.HealAmount, Source.Def.SourceKey);
		bOutPushedChild = true;
		OutChildEventId = ChildId;
		return true;
	}

	if (Source.Def.EffectKind == EHKPilotEffectKind::RecordOrHealSelf)
	{
		AppendTrace(WinRootId, WinParentId, WindowEventId, TEXT("EffectExecuted"), Source.Def.OwnerSeat, Fact.SubjectSeat, Source.Def.ParamValue, Source.Def.SourceKey);
		if (Source.Def.ParamValue > 0)
		{
			FString HealErr;
			if (!TryCommitHealAndEmitFacts(Source.Def.OwnerSeat, Source.Def.ParamValue, WindowEventId, Source.Def.SourceKey, HealErr, bOutPushedChild, OutChildEventId))
			{
				bOutFaulted = true;
				return false;
			}
		}
		return true;
	}

	if (Source.Def.EffectKind == EHKPilotEffectKind::EmitLoopFact)
	{
		AppendTrace(WinRootId, WinParentId, WindowEventId, TEXT("LoopFactObserved"), Source.Def.OwnerSeat, Fact.SubjectSeat, Fact.NumericValue, Source.Def.SourceKey);
		return true;
	}

	return true;
}

void FHKCombatKernel::CollectAndSortCandidates(FAfterWindowContext& Ctx) const
{
	const FFactPayload& CurFact = Ctx.GetCurrentFact();
	TArray<const FRuntimeSource*> Matched;
	for (const FRuntimeSource& Src : Sources)
	{
		if (IsSourceEligibleNow(Src.StableInstanceId, Src.Generation, CurFact))
		{
			Matched.Add(&Src);
		}
	}

	Matched.Sort([this](const FRuntimeSource& A, const FRuntimeSource& B)
	{
		if (A.Def.SpecialDepOrder != B.Def.SpecialDepOrder)
		{
			return A.Def.SpecialDepOrder > B.Def.SpecialDepOrder;
		}
		const int32 DistA = GetSeatOrderDistanceFromTurnOwner(A.Def.OwnerSeat);
		const int32 DistB = GetSeatOrderDistanceFromTurnOwner(B.Def.OwnerSeat);
		if (DistA != DistB)
		{
			return DistA < DistB;
		}
		if (A.Def.bMandatory != B.Def.bMandatory)
		{
			return A.Def.bMandatory && !B.Def.bMandatory;
		}
		if (A.Def.Priority != B.Def.Priority)
		{
			return A.Def.Priority > B.Def.Priority;
		}
		return A.Def.SourceKey < B.Def.SourceKey;
	});

	Ctx.CandidateInstanceIds.Reset(Matched.Num());
	Ctx.CandidateGenerations.Reset(Matched.Num());
	for (const FRuntimeSource* Src : Matched)
	{
		Ctx.CandidateInstanceIds.Add(Src->StableInstanceId);
		Ctx.CandidateGenerations.Add(Src->Generation);
	}
}

bool FHKCombatKernel::IsSourceEligibleNow(uint64 InstanceId, uint32 ExpectedGen, const FFactPayload& Fact) const
{
	const FRuntimeSource* Src = FindSourceById(InstanceId);
	if (Src == nullptr || !Src->bPresent || Src->Generation != ExpectedGen)
	{
		return false;
	}
	if (!Players.IsValidIndex(Src->Def.OwnerSeat) || !Players[Src->Def.OwnerSeat].bAlive)
	{
		return false;
	}
	if (Src->Def.Moment != Fact.Moment)
	{
		return false;
	}
	if (Src->Def.bOnlyWhenOwnerIsSubject && Src->Def.OwnerSeat != Fact.SubjectSeat)
	{
		return false;
	}
	// 承接弃牌仅响应进入弃牌堆的移动事实，避免自身承接进手牌的事实递归重触发。
	if (Src->Def.EffectKind == EHKPilotEffectKind::InheritDiscardedAndOptionalHeal)
	{
		if (Fact.ToZone != EHeroKillCardZone::DiscardPile || Fact.CardIds.IsEmpty())
		{
			return false;
		}
	}
	return true;
}

int32 FHKCombatKernel::GetSeatOrderDistanceFromTurnOwner(int32 Seat) const
{
	const int32 Count = Players.Num();
	if (Count <= 0)
	{
		return 0;
	}
	return (Seat - TurnOwnerSeat + Count) % Count;
}

const FHKCombatKernel::FRuntimeSource* FHKCombatKernel::FindSourceById(uint64 InstanceId) const
{
	for (const FRuntimeSource& Src : Sources)
	{
		if (Src.StableInstanceId == InstanceId)
		{
			return &Src;
		}
	}
	return nullptr;
}
