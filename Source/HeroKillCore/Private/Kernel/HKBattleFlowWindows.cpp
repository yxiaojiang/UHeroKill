// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的事实发布与写点包装、三分离全场监听窗、顺次三区多弃、观察者视图与测试受限入口。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

void FHKBattleFlowKernel::CollectFilteredCandidatesForFact(const FHKAtomicFactRecord& Fact, TArray<FHKCandidateEntry>& OutFiltered) const
{
	OutFiltered.Reset();
	TArray<FHKCandidateEntry> RawCands;
	TArray<FHKCandidateExclusion> Excls;
	Registry.CollectCandidates(Fact, SeatCount, RawCands, Excls);
	for (const FHKCandidateEntry& Cand : RawCands)
	{
		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
		const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
		if (!Spec || !Inst || !IsSeatAlive(Cand.OwnerSeat))
		{
			continue;
		}
		if (Inst->Spec.LimitPerTurn > 0 && Inst->UsedThisTurn >= Inst->Spec.LimitPerTurn)
		{
			continue;
		}
		// 带选牌费用的强制触发定义违反交互契约，受理阶段直接排除（零消耗零计次零收益，战斗继续）。
		if (Spec->Registration.bMandatory && Spec->bRequireDiscardCost)
		{
			continue;
		}
		if (Spec->RequiredPhase.IsSet() && CurrentPhase != Spec->RequiredPhase.GetValue())
		{
			continue;
		}
		if (Spec->bNeedEmptyHandNonExcluded
			&& (Fact.ReasonTag.Contains(TEXT("ExcludedFromLucky")) || Fact.ReasonTag.StartsWith(TEXT("Excluded:"))))
		{
			continue;
		}
		if (Spec->bExcludeSelfDamage && Fact.Participants.OriginalSourceSeat == Fact.Participants.FinalDamagedSeat)
		{
			continue;
		}
		if (Spec->bAllowOnStrikeDamageOnly && !Fact.ReasonTag.Contains(TEXT("Cat=Strike")))
		{
			continue;
		}
		if (Spec->bAllowOnStrikeOrDuelOnly && !Fact.ReasonTag.Contains(TEXT("Cat=Strike")) && !Fact.ReasonTag.Contains(TEXT("Cat=Duel")))
		{
			continue;
		}
		if (Spec->bRequireSourceAlive && (Fact.Participants.bExplicitSourceless || !IsSeatAlive(Fact.Participants.OriginalSourceSeat)))
		{
			continue;
		}
		OutFiltered.Add(Cand);
	}
}

bool FHKBattleFlowKernel::HasAnyExecutableListenerForProjections(const TArray<FHKAtomicFactRecord>& Projections) const
{
	TArray<FHKCandidateEntry> Cands;
	for (const FHKAtomicFactRecord& Fact : Projections)
	{
		CollectFilteredCandidatesForFact(Fact, Cands);
		if (Cands.Num() > 0)
		{
			return true;
		}
	}
	return false;
}

bool FHKBattleFlowKernel::PreviewCardMoveNeedsWindow(const FHKCardMoveWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError) const
{
	bOutNeedsWindow = false;
	FHeroKillCardZoneManager PreviewZones = Zones;
	FHKSourceRegistry PreviewRegistry = Registry;
	TMap<int32, uint64> PreviewEquip = EquipEntityToSourceId;
	TMap<int32, FHKDelayedCardBinding> PreviewDelayed = DelayedBindings;
	uint64 PreviewFactId = NextFactId;
	const FHKCardMoveWriteResult PreviewRes = FHKCardMoveWritePoint::CommitMoveBatch(
		PreviewZones, PreviewRegistry, PreviewEquip, PreviewDelayed, PreviewFactId, Input);
	if (!PreviewRes.bSuccess)
	{
		OutError = PreviewRes.ErrorReason;
		return false;
	}
	if (bPushWindow)
	{
		bOutNeedsWindow = HasAnyExecutableListenerForProjections(PreviewRes.Projections);
	}
	return true;
}

bool FHKBattleFlowKernel::PreviewDrawNeedsWindow(const FHKDrawWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError) const
{
	bOutNeedsWindow = false;
	FHeroKillCardZoneManager PreviewZones = Zones;
	FHeroKillBattleRng PreviewRng = Rng;
	uint64 PreviewFactId = NextFactId;
	const FHKCardMoveWriteResult PreviewRes = FHKCardMoveWritePoint::CommitDraw(
		PreviewZones, PreviewRng, PreviewFactId, Input);
	if (!PreviewRes.bSuccess)
	{
		OutError = PreviewRes.ErrorReason;
		return false;
	}
	if (bPushWindow)
	{
		bOutNeedsWindow = HasAnyExecutableListenerForProjections(PreviewRes.Projections);
	}
	return true;
}

bool FHKBattleFlowKernel::PublishAndPushWindow(
	const TArray<FHKAtomicFactRecord>& Projections,
	uint64 ParentEventId,
	bool bChargeBudget,
	FString& OutError,
	bool bUseReservedSlot,
	const TArray<TArray<FHKCandidateEntry>>* FrozenCandidates)
{
	if (Projections.Num() == 0)
	{
		return true;
	}

	bool bHasAnyMatchingListener = false;
	if (FrozenCandidates && FrozenCandidates->Num() == Projections.Num())
	{
		for (const TArray<FHKCandidateEntry>& List : *FrozenCandidates)
		{
			if (List.Num() > 0)
			{
				bHasAnyMatchingListener = true;
				break;
			}
		}
	}
	else
	{
		bHasAnyMatchingListener = HasAnyExecutableListenerForProjections(Projections);
	}

	if (bHasAnyMatchingListener && bChargeBudget && !bUseReservedSlot)
	{
		if (Budget.UsedCount + Budget.ReservedCount + 1 > Budget.MaxBudget)
		{
			OutError = FString::Printf(TEXT("根预算超限（已用 %d + 已预留 %d + 需要 1 > 上限 %d），来源：PostEventWindow"),
				Budget.UsedCount, Budget.ReservedCount, Budget.MaxBudget);
			SealFault(EHKFaultCode::BudgetExceeded, TEXT("PostEventWindow"), OutError);
			return false;
		}
	}

	for (const FHKAtomicFactRecord& P : Projections)
	{
		PublishedFacts.Add(P);
	}

	if (!bHasAnyMatchingListener)
	{
		if (bUseReservedSlot)
		{
			ReleaseReservedBudgetSlots(1);
		}
		return true;
	}

	FWindowContext Ctx;
	Ctx.bActive = true;
	Ctx.Projections = Projections;
	if (FrozenCandidates && FrozenCandidates->Num() == Projections.Num())
	{
		Ctx.FrozenCandidatesByProj = *FrozenCandidates;
		Ctx.bUseFrozenCandidates = true;
	}
	const int32 PoolIdx = WindowPool.Add(MoveTemp(Ctx));
	uint64 WinEventId = 0ULL;
	return PushFrame(EHKFlowFrameKind::PostEventWindow, ParentEventId, PoolIdx, bChargeBudget, WinEventId, OutError, bUseReservedSlot);
}

bool FHKBattleFlowKernel::PublishSingleFact(
	EHKAtomicMoment Moment,
	EHKUnitKind UnitKind,
	uint64 UnitIndex,
	const FHKFactParticipants& Participants,
	int32 Amount,
	const FString& ReasonTag,
	uint64 ParentEventId,
	uint64 ExplicitEventId,
	uint64 ExplicitDamageId,
	bool bPushWindow,
	bool bChargeBudget,
	FString& OutError,
	bool bUseReservedSlot)
{
	FHKAtomicFactRecord Draft;
	Draft.BattleId = BattleId;
	Draft.RootEventId = CurrentRootEventId > 0ULL ? CurrentRootEventId : ExplicitEventId;
	Draft.ParentEventId = ParentEventId;
	Draft.EventId = ExplicitEventId > 0ULL ? ExplicitEventId : NextEventId++;
	Draft.CommitSeq = NextCommitSeq++;
	Draft.FactId = NextFactId++;
	Draft.DamageId = ExplicitDamageId;
	Draft.Moment = Moment;
	Draft.UnitKind = UnitKind;
	Draft.UnitIndex = UnitIndex;
	Draft.Participants = Participants;
	Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
	Draft.Amount = Amount;
	Draft.ReasonTag = ReasonTag;

	FHKAtomicFactRecord Frozen;
	if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, OutError))
	{
		return false;
	}
	if (!bPushWindow)
	{
		PublishedFacts.Add(Frozen);
		return true;
	}
	return PublishAndPushWindow({ Frozen }, ParentEventId, bChargeBudget, OutError, bUseReservedSlot);
}

bool FHKBattleFlowKernel::RecycleSettlementCardsForEvent(uint64 OwnerEventId, int32 ActorSeat, FString& OutError, bool bPushWindow)
{
	const TArray<int32> StillOwned = Zones.GetSettlementCardsByEvent(OwnerEventId);
	if (StillOwned.Num() == 0)
	{
		return true;
	}

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = OwnerEventId;
	MoveIn.EventId = OwnerEventId;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::SettlementFinish;
	MoveIn.ReasonTag = TEXT("SettlementFinish");
	for (int32 CardId : StillOwned)
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = FHeroKillCardLocation::MakeSettlement(OwnerEventId);
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveIn.BatchRequest.Items.Add(Item);
	}
	FHKCardMoveWriteResult Res;
	return CommitCardMove(MoveTemp(MoveIn), bPushWindow, Res, OutError);
}

bool FHKBattleFlowKernel::CommitCardMove(FHKCardMoveWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError, bool bUsePreReservedSlot)
{
	// 写前真实批次预演与精确匹配候选预算预留：杜绝漏列 M06/M12/C06/T14 等时刻，也杜绝无匹配候选误拒。
	bool bNeedReserve = false;
	if (!PreviewCardMoveNeedsWindow(Input, bPushWindow, bNeedReserve, OutError))
	{
		return false;
	}
	bool bHasReservedSlot = false;
	if (bNeedReserve)
	{
		if (bUsePreReservedSlot)
		{
			bHasReservedSlot = true;
		}
		else
		{
			if (!TryReserveBudgetSlots(1, TEXT("CommitCardMoveWindow"), OutError))
			{
				return false;
			}
			bHasReservedSlot = true;
		}
	}
	else if (bUsePreReservedSlot)
	{
		ReleaseReservedBudgetSlots(1);
	}

	OutResult = FHKCardMoveWritePoint::CommitMoveBatch(Zones, Registry, EquipEntityToSourceId, DelayedBindings, NextFactId, Input);
	if (!OutResult.bSuccess)
	{
		if (bHasReservedSlot)
		{
			ReleaseReservedBudgetSlots(1);
		}
		OutError = OutResult.ErrorReason;
		return false;
	}
	if (bPushWindow)
	{
		return PublishAndPushWindow(OutResult.Projections, Input.EventId, true, OutError, bHasReservedSlot);
	}
	for (const FHKAtomicFactRecord& P : OutResult.Projections)
	{
		PublishedFacts.Add(P);
	}
	return true;
}

bool FHKBattleFlowKernel::CommitDrawCards(FHKDrawWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError)
{
	bool bNeedReserve = false;
	if (!PreviewDrawNeedsWindow(Input, bPushWindow, bNeedReserve, OutError))
	{
		return false;
	}
	if (bNeedReserve && !TryReserveBudgetSlots(1, TEXT("CommitDrawWindow"), OutError))
	{
		return false;
	}

	OutResult = FHKCardMoveWritePoint::CommitDraw(Zones, Rng, NextFactId, Input);
	if (!OutResult.bSuccess)
	{
		if (bNeedReserve)
		{
			ReleaseReservedBudgetSlots(1);
		}
		OutError = OutResult.ErrorReason;
		return false;
	}
	if (bPushWindow)
	{
		return PublishAndPushWindow(OutResult.Projections, Input.EventId, true, OutError, bNeedReserve);
	}
	for (const FHKAtomicFactRecord& P : OutResult.Projections)
	{
		PublishedFacts.Add(P);
	}
	return true;
}

bool FHKBattleFlowKernel::IsCardAuthorizedForRole(int32 Seat, const FHeroKillEntityCard& Card, const FString& RoleTag, const FString& SourceKey, bool bUseVirtualConvert) const
{
	if (bUseVirtualConvert || !SourceKey.IsEmpty())
	{
		const FHKSeatCombatProfile Prof = GetProfile(Seat);
		if (Prof.AuthorizedConvertSources.Contains(SourceKey))
		{
			return true;
		}
	}
	if (RoleTag == TEXT("Strike"))
	{
		return Card.CardId.Contains(TEXT("STRIKE")) || Card.CardId.Contains(TEXT("SHA"));
	}
	if (RoleTag == TEXT("Dodge"))
	{
		return Card.CardId.Contains(TEXT("DODGE")) || Card.CardId.Contains(TEXT("SHAN"));
	}
	if (RoleTag == TEXT("Nullify"))
	{
		return Card.CardId.Contains(TEXT("NULLIFY")) || Card.CardId.Contains(TEXT("WUXIE"));
	}
	if (RoleTag == TEXT("Peach"))
	{
		return Card.CardId.Contains(TEXT("PEACH")) || Card.CardId.Contains(TEXT("YAO")) || Card.CardId.Contains(TEXT("HEAL"));
	}
	return false;
}


EHKStepOutcome FHKBattleFlowKernel::StepSeqDiscardFrame(FFlowFrame& Frame)
{
	FSeqDiscardContext& Ctx = SeqDiscardPool[Frame.PoolIndex];
	if (Frame.bHasChildResult)
	{
		Frame.bHasChildResult = false;
	}
	if (Ctx.bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (Ctx.CompletedCount >= Ctx.MaxCount || !IsSeatAlive(Ctx.TargetSeat))
	{
		Frame.ChildNumericValue = Ctx.CompletedCount;
		return EHKStepOutcome::Completed;
	}

	// 每次选牌前均重读目标实时三区（手牌暗牌仅给不透明令牌，装备/判定公开实体 ID）。
	TArray<FHKRequestOption> Options;
	Ctx.TokenToEntityId.Reset();
	for (int32 CardId : Zones.GetHandCards(Ctx.TargetSeat))
	{
		const uint64 Tok = NextOpaqueToken++;
		Ctx.TokenToEntityId.Add(Tok, CardId);
		FHKRequestOption Opt;
		Opt.OpaqueToken = Tok;
		Opt.PublicLabel = TEXT("HandCard");
		Opt.Zone = EHeroKillCardZone::Hand;
		Opt.bPublicCard = false;
		Options.Add(Opt);
	}
	for (int32 CardId : Zones.GetAllEquipmentCards(Ctx.TargetSeat))
	{
		const uint64 Tok = NextOpaqueToken++;
		Ctx.TokenToEntityId.Add(Tok, CardId);
		FHKRequestOption Opt;
		Opt.OpaqueToken = Tok;
		Opt.PublicLabel = TEXT("EquipCard");
		Opt.Zone = EHeroKillCardZone::Equipment;
		Opt.bPublicCard = true;
		Opt.PublicEntityCardId = CardId;
		Options.Add(Opt);
	}
	for (int32 CardId : Zones.GetJudgmentCards(Ctx.TargetSeat))
	{
		const uint64 Tok = NextOpaqueToken++;
		Ctx.TokenToEntityId.Add(Tok, CardId);
		FHKRequestOption Opt;
		Opt.OpaqueToken = Tok;
		Opt.PublicLabel = TEXT("DelayedCard");
		Opt.Zone = EHeroKillCardZone::Judgment;
		Opt.bPublicCard = true;
		Opt.PublicEntityCardId = CardId;
		Options.Add(Opt);
	}
	if (Options.Num() == 0)
	{
		Frame.ChildNumericValue = Ctx.CompletedCount;
		return EHKStepOutcome::Completed;
	}

	Ctx.bWaitingDecision = true;
	OpenFlowRequest(Frame.EventId, Ctx.ActorSeat, EHKFlowRequestKind::SequentialDiscardSelect, false, TEXT("SeqDiscardSelect"), MoveTemp(Options));
	return EHKStepOutcome::WaitingInput;
}

bool FHKBattleFlowKernel::HandleSeqDiscardDecision(FFlowFrame& Frame, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	FSeqDiscardContext& Ctx = SeqDiscardPool[Frame.PoolIndex];
	// 严格令牌契约（R1-03）：暗手牌严禁裸实体 ID 回退，禁止令牌与实体 ID 双重冲突声明。
	if (Sub.ChosenToken == 0ULL)
	{
		OutError = TEXT("三区选牌必须提供当前开放请求签发的不透明令牌，禁止裸实体 ID 绕过");
		return false;
	}
	const int32* Found = Ctx.TokenToEntityId.Find(Sub.ChosenToken);
	if (!Found)
	{
		OutError = TEXT("所选不透明令牌无效或已过期，保留原请求");
		return false;
	}
	const int32 EntityId = *Found;
	if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId && Sub.ChosenEntityCardId != EntityId)
	{
		OutError = TEXT("令牌与实体牌号双重声明冲突，拒绝提交");
		return false;
	}
	TOptional<EHeroKillCardZone> ExpectedZone;
	for (const FHKRequestOption& Opt : OpenRequest.Options)
	{
		if (Opt.OpaqueToken == Sub.ChosenToken)
		{
			ExpectedZone = Opt.Zone;
			break;
		}
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityId);
	if (!Card || Card->Location.OwnerSeat != Ctx.TargetSeat
		|| (ExpectedZone.IsSet() && Card->Location.Zone != ExpectedZone.GetValue()))
	{
		OutError = TEXT("所选弃牌已不在目标实时原选牌区域，保留原请求");
		return false;
	}

	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	Ctx.bWaitingDecision = false;
	++Ctx.CompletedCount;

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = Frame.EventId;
	MoveIn.EventId = Frame.EventId;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = Ctx.ActorSeat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = Ctx.bStealToActor ? EHKCardMoveReason::StealTake : EHKCardMoveReason::DiscardEffect;
	MoveIn.ReasonTag = Ctx.bStealToActor ? TEXT("SeqSteal") : TEXT("SeqDiscard");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = Ctx.bStealToActor ? FHeroKillCardLocation::MakeHand(Ctx.ActorSeat) : FHeroKillCardLocation::MakeDiscardPile();
	MoveIn.BatchRequest.Items.Add(Item);

	FHKCardMoveWriteResult Res;
	return CommitCardMove(MoveTemp(MoveIn), true, Res, OutError);
}

EHKStepOutcome FHKBattleFlowKernel::StepWindowFrame(FFlowFrame& Frame)
{
	FWindowContext& Ctx = WindowPool[Frame.PoolIndex];
	if (Frame.bHasChildResult)
	{
		Frame.bHasChildResult = false;
	}
	if (Ctx.bWaitingConfirm || Ctx.bWaitingOrder)
	{
		return EHKStepOutcome::WaitingInput;
	}
	// B74：技能选牌费用移牌子树（如末手触发 M07 空手挂起）必须完整结清后，再重验资格并执行本体效果。
	if (Ctx.bPendingExecuteAfterCost)
	{
		Ctx.bPendingExecuteAfterCost = false;
		const FHKCandidateEntry Cand = Ctx.PendingCostCand;
		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
		const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
		if (!Spec || !Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->SourceGeneration != Cand.SourceGeneration || Inst->DisableTokens.Num() > 0)
		{
			Ctx.Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
		}
		else
		{
			Ctx.Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Completed);
			const FHKAtomicFactRecord& Fact = Ctx.Projections[Ctx.ProjIdx];
			ExecuteWindowListenerAction(Cand, *Spec, Fact, Frame.EventId);
			if (FrameStack.Last().EventId != Frame.EventId || OpenRequest.bOpen)
			{
				return FrameStack.Last().EventId != Frame.EventId ? EHKStepOutcome::PushedChild : EHKStepOutcome::WaitingInput;
			}
		}
	}

	while (Ctx.ProjIdx < Ctx.Projections.Num())
	{
		const FHKAtomicFactRecord& Fact = Ctx.Projections[Ctx.ProjIdx];
		if (!Ctx.bSchedulerInit)
		{
			TArray<FHKCandidateEntry> Filtered;
			if (Ctx.bUseFrozenCandidates && Ctx.FrozenCandidatesByProj.IsValidIndex(Ctx.ProjIdx))
			{
				// B79 历史资格冻结：直接使用扣血瞬间锁定的候选列表，并在逐项执行前经 RecheckFn 实时重验。
				Filtered = Ctx.FrozenCandidatesByProj[Ctx.ProjIdx];
			}
			else
			{
				CollectFilteredCandidatesForFact(Fact, Filtered);
			}
			Ctx.Scheduler.OpenWindow(Fact.FactId, TurnOwnerSeat, SeatCount, MoveTemp(Filtered));
			Ctx.bSchedulerInit = true;
		}

		int32 TieSeat = INDEX_NONE;
		TArray<FHKCandidateEntry> TieGroup;
		if (Ctx.Scheduler.NeedsOwnerOrderChoice(TieSeat, TieGroup))
		{
			TArray<FHKRequestOption> Opts;
			Ctx.TokenToInstanceId.Reset();
			for (const FHKCandidateEntry& C : TieGroup)
			{
				const uint64 Tok = NextOpaqueToken++;
				Ctx.TokenToInstanceId.Add(Tok, C.SourceInstanceId);
				FHKRequestOption Opt;
				Opt.OpaqueToken = Tok;
				Opt.OptionKey = C.SkillId;
				Opt.PublicLabel = C.SkillId;
				Opts.Add(Opt);
			}
			Ctx.bWaitingOrder = true;
			OpenFlowRequest(Frame.EventId, TieSeat, EHKFlowRequestKind::WindowSkillOrder, false, TEXT("WindowOrderChoice"), MoveTemp(Opts));
			return EHKStepOutcome::WaitingInput;
		}

		FHKCandidateEntry NextCand;
		bool bWinClosed = false;
		auto RecheckFn = [this](const FHKCandidateEntry& Entry, bool& bOutTransient, FString& OutReason) -> bool
		{
			bOutTransient = false;
			const FHKSourceInstance* Inst = Registry.FindInstance(Entry.SourceInstanceId);
			if (!Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->SourceGeneration != Entry.SourceGeneration || Inst->DisableTokens.Num() > 0)
			{
				OutReason = TEXT("来源已离场/封锁/阵亡");
				return false;
			}
			return true;
		};
		if (!Ctx.Scheduler.TrySelectNextExecutable(RecheckFn, NextCand, bWinClosed))
		{
			++Ctx.ProjIdx;
			Ctx.bSchedulerInit = false;
			continue;
		}

		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(NextCand.SourceInstanceId);
		if (!Spec || (Spec->Registration.bMandatory && Spec->bRequireDiscardCost))
		{
			Ctx.Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::Invalidated);
			continue;
		}
		if (Spec->bAskConfirm && !NextCand.bMandatory)
		{
			Ctx.bWaitingConfirm = true;
			Ctx.WaitingCand = NextCand;
			Ctx.Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::WaitingConfirm);
			OpenFlowRequest(Frame.EventId, NextCand.OwnerSeat, EHKFlowRequestKind::WindowSkillConfirm, true, Spec->Tag.IsEmpty() ? NextCand.SkillId : Spec->Tag, {});
			return EHKStepOutcome::WaitingInput;
		}
		Ctx.Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::Completed);
		ExecuteWindowListenerAction(NextCand, *Spec, Fact, Frame.EventId);
		if (FrameStack.Last().EventId != Frame.EventId || OpenRequest.bOpen)
		{
			return FrameStack.Last().EventId != Frame.EventId ? EHKStepOutcome::PushedChild : EHKStepOutcome::WaitingInput;
		}
	}
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleWindowDecision(FFlowFrame& Frame, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	FWindowContext& Ctx = WindowPool[Frame.PoolIndex];
	if (Ctx.bWaitingOrder)
	{
		// 严格令牌映射校验（R1-03）：拒绝裸实例 ID 绕过当前令牌表。
		TArray<uint64> Ordered;
		if (Sub.OrderedTokens.Num() > 0)
		{
			if (Sub.OrderedInstanceIds.Num() > 0)
			{
				OutError = TEXT("选序请求禁止同时提供 OrderedTokens 与 OrderedInstanceIds 双重声明");
				return false;
			}
			for (uint64 Tok : Sub.OrderedTokens)
			{
				const uint64* Id = Ctx.TokenToInstanceId.Find(Tok);
				if (!Id)
				{
					OutError = TEXT("选序包含无效或过期令牌，保留原请求");
					return false;
				}
				Ordered.Add(*Id);
			}
		}
		else if (Sub.ChosenToken != 0ULL)
		{
			const uint64* Id = Ctx.TokenToInstanceId.Find(Sub.ChosenToken);
			if (!Id)
			{
				OutError = TEXT("所选令牌无效或已过期");
				return false;
			}
			Ordered.Add(*Id);
		}
		else
		{
			OutError = TEXT("同席同级自选序必须提供当前签发的令牌序列");
			return false;
		}
		if (!Ctx.Scheduler.TryApplyOwnerOrderChoice(Sub.ResponderSeat, Ordered, OutError))
		{
			return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingOrder = false;
		return true;
	}
	if (Ctx.bWaitingConfirm)
	{
		const FHKCandidateEntry Cand = Ctx.WaitingCand;
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx.bWaitingConfirm = false;
			if (Sub.bCancelPayment)
			{
				FString IgnoredErr;
				Ctx.Scheduler.TryCancelAfterEnteringPayment(Cand.OpportunityKey, Cand.bMandatory, Cand.OwnerSeat, IgnoredErr);
			}
			else
			{
				Ctx.Scheduler.MarkSingleItemDeclined(Cand.OpportunityKey);
			}
			return true;
		}
		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
		const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
		if (!Spec || !Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->SourceGeneration != Cand.SourceGeneration || Inst->DisableTokens.Num() > 0)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx.bWaitingConfirm = false;
			Ctx.Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
			return true;
		}
		if (Spec->bRequireDiscardCost)
		{
			const FHeroKillEntityCard* CostCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
			if (!CostCard || CostCard->Location.OwnerSeat != Sub.ResponderSeat
				|| (CostCard->Location.Zone != EHeroKillCardZone::Hand && CostCard->Location.Zone != EHeroKillCardZone::Equipment))
			{
				OutError = TEXT("技能发动费用必须为应答席本人手牌或装备牌，保留原请求");
				return false;
			}
			FHKCardMoveWriteInput CostIn;
			CostIn.BattleId = BattleId; CostIn.RootEventId = CurrentRootEventId; CostIn.ParentEventId = Frame.EventId; CostIn.EventId = NextEventId++;
			CostIn.BusinessBatchId = NextBatchId++; CostIn.CommitSeq = NextCommitSeq++;
			CostIn.ActorSeat = Sub.ResponderSeat; CostIn.TurnOwnerSeat = TurnOwnerSeat;
			CostIn.Reason = EHKCardMoveReason::CostPayment; CostIn.ReasonTag = Cand.SkillId;
			FHeroKillCardMoveItem CostItem; CostItem.EntityCardId = CostCard->EntityCardId; CostItem.FromLocation = CostCard->Location; CostItem.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			CostIn.BatchRequest.Items.Add(CostItem);
			FHKCardMoveWriteResult CostRes;
			if (!CommitCardMove(MoveTemp(CostIn), true, CostRes, OutError))
			{
				return false;
			}
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingConfirm = false;
		// 若费用移牌压入了子窗（如末手 M07 空手挂起），先暂停本窗口待子树结清后再执行本体效果。
		if (FrameStack.Last().EventId != Frame.EventId)
		{
			Ctx.bPendingExecuteAfterCost = true;
			Ctx.PendingCostCand = Cand;
			return true;
		}
		Ctx.Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Completed);
		const FHKAtomicFactRecord& Fact = Ctx.Projections[Ctx.ProjIdx];
		ExecuteWindowListenerAction(Cand, *Spec, Fact, Frame.EventId);
		return true;
	}
	OutError = TEXT("监听窗未处于等待决策状态");
	return false;
}

void FHKBattleFlowKernel::ExecuteWindowListenerAction(const FHKCandidateEntry& Cand, const FHKFlowListenerSpec& Spec, const FHKAtomicFactRecord& Fact, uint64 WindowEventId)
{
	ExecutionLog.Add(FString::Printf(TEXT("WindowExec:%s:Seat=%d:Fact=%llu"), *Cand.SkillId, Cand.OwnerSeat, Fact.FactId));
	int32 TargetSeat = Cand.OwnerSeat;
	bool bDeferred = false;
	if (!FHKAtomicFactBuilder::TryResolveEffectTarget(Fact.Participants, Cand.OwnerSeat, Spec.Registration.EffectTargetRule, TargetSeat, bDeferred))
	{
		return;
	}
	if (bDeferred)
	{
		TargetSeat = Cand.OwnerSeat;
	}

	FString IgnoredErr;
	if (!Spec.bCountOnSuccessOnly)
	{
		Registry.TryConsumeQuota(Cand.SourceInstanceId, IgnoredErr);
	}
	bool bActionSucceeded = true;
	if (Spec.Action == EHKFlowListenerAction::DrawCards)
	{
		int32 Count = Spec.IntParam;
		if (Spec.bScaleByMissingHp && Players.IsValidIndex(TargetSeat))
		{
			Count = FMath::Max(0, Players[TargetSeat].MaxHp - Players[TargetSeat].CurrentHp);
		}
		else if (Spec.bScaleByRemainingBaseCards)
		{
			const TArray<int32> StillOwned = Zones.GetSettlementCardsByEvent(Fact.ParentEventId > 0ULL ? Fact.ParentEventId : Fact.EventId);
			Count = StillOwned.Num();
		}
		bActionSucceeded = false;
		if (Count > 0)
		{
			FHKDrawWriteInput DrawIn;
			DrawIn.BattleId = BattleId;
			DrawIn.RootEventId = CurrentRootEventId;
			DrawIn.ParentEventId = WindowEventId;
			DrawIn.EventId = NextEventId++;
			DrawIn.BusinessBatchId = NextBatchId++;
			DrawIn.CommitSeq = NextCommitSeq++;
			DrawIn.ActorSeat = Cand.OwnerSeat;
			DrawIn.BeneficiarySeat = TargetSeat;
			DrawIn.TurnOwnerSeat = TurnOwnerSeat;
			DrawIn.RequestedCount = Count;
			DrawIn.Reason = EHKCardMoveReason::ExtraDraw;
			DrawIn.ReasonTag = Spec.Tag.IsEmpty() ? Cand.SkillId : Spec.Tag;
			FHKCardMoveWriteResult Res;
			bActionSucceeded = CommitDrawCards(MoveTemp(DrawIn), true, Res, IgnoredErr) && Res.DrawnEntityIds.Num() > 0;
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::RecoverHp)
	{
		int32 Actual = 0;
		bActionSucceeded = TryRecoverHp(TargetSeat, FMath::Max(1, Spec.IntParam), Spec.Tag, Actual, IgnoredErr) && Actual > 0;
	}
	else if (Spec.Action == EHKFlowListenerAction::DealSkillDamage)
	{
		if (IsSeatAlive(TargetSeat))
		{
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Cand.OwnerSeat;
			Dmg.TargetSeat = TargetSeat;
			Dmg.Category = EHKDamageCategory::IndependentSkill;
			Dmg.BaseAmount = FMath::Max(1, Spec.IntParam);
			Dmg.ParentEventId = WindowEventId;
			uint64 DmgEvId = 0ULL;
			TryBeginDamage(Dmg, DmgEvId, IgnoredErr);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::CounterStrikeBack || Spec.Action == EHKFlowListenerAction::FollowupBonusSlash)
	{
		if (IsSeatAlive(Cand.OwnerSeat) && IsSeatAlive(TargetSeat))
		{
			FHKStrikeActionInput StrikeIn;
			StrikeIn.AttackerSeat = Cand.OwnerSeat;
			StrikeIn.UsageKind = (Spec.Action == EHKFlowListenerAction::CounterStrikeBack) ? EHKStrikeUsageKind::CounterStrike : EHKStrikeUsageKind::FollowupSlash;
			StrikeIn.TargetSeats = { TargetSeat };
			StrikeIn.bIgnoreDistance = (Spec.Action == EHKFlowListenerAction::CounterStrikeBack);
			StrikeIn.bForceHitByCard = Spec.bIsRedStrongHitCounter;
			StrikeIn.SourceKey = Cand.SkillId;
			uint64 StrikeEv = 0ULL;
			TryBeginStrike(StrikeIn, StrikeEv, IgnoredErr);
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::ReplaceNormalDraw)
	{
		// D01 摸牌替代全局互斥：首位成立即置位，同窗其余替摸自动跳过。
		if (!bPendingDrawReplaced)
		{
			bPendingDrawReplaced = true;
			ExecutionLog.Add(FString::Printf(TEXT("NormalDrawReplaced:Seat=%d:Skill=%s"), Cand.OwnerSeat, *Cand.SkillId));
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::ModifyNormalDrawDelta)
	{
		// D03 修正正常摸牌张数（可正可负，叠加计算）。
		PendingDrawModifierDelta += Spec.IntParam;
		ExecutionLog.Add(FString::Printf(TEXT("NormalDrawModified:Seat=%d:Delta=%d"), Cand.OwnerSeat, Spec.IntParam));
	}
	else if (Spec.Action == EHKFlowListenerAction::RevengeChoiceOrDamage)
	{
		// 复仇：先执行真实四步判定，判定成立后由来源选择受 1 点独立伤害或整批弃 2 手牌。
		if (IsSeatAlive(Cand.OwnerSeat) && IsSeatAlive(TargetSeat))
		{
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Cand.OwnerSeat;
			Dmg.TargetSeat = TargetSeat;
			Dmg.Category = EHKDamageCategory::IndependentSkill;
			Dmg.BaseAmount = FMath::Max(1, Spec.IntParam);
			Dmg.ParentEventId = WindowEventId;
			uint64 DmgEvId = 0ULL;
			if (TryBeginDamage(Dmg, DmgEvId, IgnoredErr))
			{
				// 将刚压入的伤害帧标记为复仇判定+二选一模式
				if (FrameStack.Num() > 0 && FrameStack.Last().Kind == EHKFlowFrameKind::DamageApply)
				{
					FDamageContext& DC = DamagePool[FrameStack.Last().PoolIndex];
					DC.bWaitingRevengeJudge = true;
					DC.RevengeActorSeat = Cand.OwnerSeat;
					DC.RevengeTargetSeat = TargetSeat;
				}
			}
		}
	}
	else if (Spec.Action == EHKFlowListenerAction::ClaimSettlementBaseCard)
	{
		const uint64 SettleEv = Fact.ParentEventId > 0ULL ? Fact.ParentEventId : Fact.EventId;
		const TArray<int32> Owned = Zones.GetSettlementCardsByEvent(SettleEv);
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
			CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
		}
	}
	if (Spec.bCountOnSuccessOnly && bActionSucceeded)
	{
		Registry.TryConsumeQuota(Cand.SourceInstanceId, IgnoredErr);
	}
}

FHKObserverView FHKBattleFlowKernel::BuildObserverView(int32 ViewerSeat) const
{
	FHKObserverView View;
	View.ViewerSeat = ViewerSeat;
	View.Outcome = Outcome;
	View.bHasOpenRequest = OpenRequest.bOpen;
	View.OpenRequestResponderSeat = OpenRequest.ResponderSeat;
	View.OpenRequestKind = OpenRequest.Kind;
	View.OpenRequestSeq = OpenRequest.RequestSeq;
	if (OpenRequest.bOpen && OpenRequest.ResponderSeat == ViewerSeat)
	{
		View.VisibleRequest = OpenRequest;
	}
	View.HandCountsBySeat.SetNum(SeatCount);
	for (int32 s = 0; s < SeatCount; ++s)
	{
		View.HandCountsBySeat[s] = Zones.GetHandCards(s).Num();
	}
	if (Players.IsValidIndex(ViewerSeat))
	{
		View.ViewerHandEntityIds = Zones.GetHandCards(ViewerSeat);
	}
	return View;
}
