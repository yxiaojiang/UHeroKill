// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的出牌阶段主动技能入口，含手工配置技能与配装技能两条受理路径。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，零 UObject、零浮点、零 I/O；受理前全部只读预检，拒绝时零副作用。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::PreviewActiveSkillEligibility(int32 ActorSeat, const FString& SkillId, const TArray<int32>& CostCardIds, int32 TargetSeat, FString& OutError) const
{
	OutError.Reset();
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法发动主动技能");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || ActorSeat != TurnOwnerSeat || !IsSeatAlive(ActorSeat))
	{
		OutError = TEXT("仅当前存活回合归属席在出牌阶段可发动主动技能");
		return false;
	}
	if (const FHKLoadoutSkillInstance* LoadoutSkill = LoadoutRuntime.FindActiveModeSkill(ActorSeat, SkillId, Registry))
	{
		const FHKSourceInstance* Inst = Registry.FindInstance(LoadoutSkill->SourceInstanceId);
		if (!Inst)
		{
			OutError = TEXT("主动技能未注册、已失效或被封锁");
			return false;
		}
		const FHKSeatActionModifiers ActionMods = ResolveSeatActionModifiers(
			ActorSeat, Inst->Spec.SkillId, Inst->SourceInstanceId, TargetSeat, TSet<int32>(CostCardIds));
		if (ActionMods.LoadoutEffective.IsSet()
			&& ActionMods.LoadoutEffective->Definition.TargetRule != TEXT("None")
			&& 1LL + static_cast<int64>(ActionMods.TargetCountDelta) <= 0LL)
		{
			OutError = TEXT("目标数量修正后无合法目标");
			return false;
		}
		FHKEffectiveSkill Effective;
		if (!EvaluateLoadoutSkill(*Inst, TargetSeat, Effective, OutError))
		{
			return false;
		}
		const FHeroKillSkillDefinition& Def = Effective.Definition;
		if (Inst->Spec.bAllowVirtualConvert)
		{
			OutError = FString::Printf(TEXT("转化技能 %s 须通过用牌入口发动"), *Def.SkillId);
			return false;
		}
		if (CostCardIds.Num() != Effective.GetTotalCostCount())
		{
			OutError = FString::Printf(TEXT("主动技能费用张数不匹配（需 %d 张，实际 %d 张），零副作用拒绝"), Effective.GetTotalCostCount(), CostCardIds.Num());
			return false;
		}
		if (!ValidateLoadoutCostCards(ActorSeat, Def, CostCardIds, OutError))
		{
			return false;
		}
		if (CostCardIds.Num() > 0)
		{
			FHKCardMoveWriteInput CostIn;
			CostIn.BattleId = BattleId;
			CostIn.RootEventId = NextEventId;
			CostIn.ParentEventId = NextEventId;
			CostIn.EventId = NextEventId + 1ULL;
			CostIn.BusinessBatchId = NextBatchId;
			CostIn.CommitSeq = NextCommitSeq;
			CostIn.ActorSeat = ActorSeat;
			CostIn.TurnOwnerSeat = TurnOwnerSeat;
			CostIn.Reason = EHKCardMoveReason::CostPayment;
			CostIn.ReasonTag = Def.SkillId;
			for (int32 CardId : CostCardIds)
			{
				FHeroKillCardMoveItem Item;
				Item.EntityCardId = CardId;
				Item.FromLocation = Zones.FindEntityCard(CardId)->Location;
				Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				CostIn.BatchRequest.Items.Add(Item);
			}
			bool bCostNeedsWindow = false;
			if (!PreviewCardMoveNeedsWindow(CostIn, true, bCostNeedsWindow, OutError))
			{
				return false;
			}
		}
		return true;
	}

	const FString Key = FString::Printf(TEXT("%d:%s"), ActorSeat, *SkillId);
	FHKActiveSkillSpec ResolvedSpec;
	uint64 ResolvedSrcId = 0ULL;
	if (const FHKActiveSkillSpec* NativeSpec = ActiveSkillsByKey.Find(Key))
	{
		const uint64* SrcIdPtr = ActiveSkillSourceIdsByKey.Find(Key);
		if (!SrcIdPtr)
		{
			OutError = TEXT("主动技能未注册、已失效或被封锁");
			return false;
		}
		ResolvedSpec = *NativeSpec;
		ResolvedSrcId = *SrcIdPtr;
	}
	else
	{
		FHKSealSlotBinding GrantedMain;
		if (!SealLinkage.TryFindGrantedMainSealActiveSkill(ActorSeat, SkillId, Registry, GrantedMain, ResolvedSrcId))
		{
			OutError = TEXT("主动技能未注册、已失效或被封锁");
			return false;
		}
		ResolvedSpec.SkillId = SkillId;
		ResolvedSpec.OwnerSeat = ActorSeat;
		ResolvedSpec.LimitPerTurn = GrantedMain.GrantedActiveLimitPerTurn;
		ResolvedSpec.CostDiscardCount = GrantedMain.GrantedActiveCostDiscardCount;
		ResolvedSpec.DrawCount = GrantedMain.GrantedActiveDrawCount;
		ResolvedSpec.bSelfTargetOnly = GrantedMain.bGrantedActiveSelfTargetOnly;
		ResolvedSpec.bMandatory = GrantedMain.bGrantedActiveMandatory;
	}
	const FHKSourceInstance* Inst = Registry.FindInstance(ResolvedSrcId);
	if (!Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->DisableTokens.Num() > 0)
	{
		OutError = TEXT("主动技能未注册、已失效或被封锁");
		return false;
	}
	const FHKSealEffectiveSnapshot ActiveSnap = SealLinkage.ResolveEffectiveSnapshot(
		ActorSeat, SkillId, ResolvedSpec.LimitPerTurn, ResolvedSpec.CostDiscardCount, ResolvedSpec.bMandatory, Registry);
	const FHKSeatActionModifiers ActionMods = ResolveSeatActionModifiers(ActorSeat, SkillId, ResolvedSrcId, TargetSeat, TSet<int32>(CostCardIds));
	if (!HasAvailableQuotaWithSeals(*Inst))
	{
		OutError = TEXT("主动技能次数额度已用尽");
		return false;
	}
	if (1LL + static_cast<int64>(ActionMods.TargetCountDelta) <= 0LL)
	{
		OutError = TEXT("目标数量修正后无合法目标");
		return false;
	}
	if (!IsSeatAlive(TargetSeat) || (ResolvedSpec.bSelfTargetOnly && TargetSeat != ActorSeat))
	{
		OutError = TEXT("主动技能目标非法，零副作用拒绝");
		return false;
	}
	if (ResolvedSpec.bMandatory && ActiveSnap.EffectiveCostDiscardCount > 0)
	{
		OutError = FString::Printf(TEXT("强制触发技能 %s 不支持需要玩家选牌的费用配置"), *SkillId);
		return false;
	}
	if (CostCardIds.Num() != ActiveSnap.EffectiveCostDiscardCount)
	{
		OutError = TEXT("主动技能费用张数不匹配，零副作用拒绝");
		return false;
	}
	TSet<int32> SeenCost;
	for (int32 CId : CostCardIds)
	{
		if (SeenCost.Contains(CId))
		{
			OutError = TEXT("主动技能费用包含重复牌");
			return false;
		}
		SeenCost.Add(CId);
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CId);
		if (!Card || Card->Location.OwnerSeat != ActorSeat
			|| (Card->Location.Zone != EHeroKillCardZone::Hand && Card->Location.Zone != EHeroKillCardZone::Equipment))
		{
			OutError = TEXT("主动技能费用牌不属于行动席手牌或装备区，零副作用拒绝");
			return false;
		}
	}
	if (CostCardIds.Num() > 0)
	{
		FHKCardMoveWriteInput CostIn;
		CostIn.BattleId = BattleId;
		CostIn.RootEventId = NextEventId;
		CostIn.ParentEventId = NextEventId;
		CostIn.EventId = NextEventId + 1ULL;
		CostIn.BusinessBatchId = NextBatchId;
		CostIn.CommitSeq = NextCommitSeq;
		CostIn.ActorSeat = ActorSeat;
		CostIn.TurnOwnerSeat = TurnOwnerSeat;
		CostIn.Reason = EHKCardMoveReason::CostPayment;
		CostIn.ReasonTag = SkillId;
		for (int32 CId : CostCardIds)
		{
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(CId);
			FHeroKillCardMoveItem It;
			It.EntityCardId = CId;
			It.FromLocation = Card->Location;
			It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			CostIn.BatchRequest.Items.Add(It);
		}
		bool bCostNeedsWin = false;
		if (!PreviewCardMoveNeedsWindow(CostIn, true, bCostNeedsWin, OutError))
		{
			return false;
		}
	}
	return true;
}

bool FHKBattleFlowKernel::TrySetActiveSkillIntent(const FHKActiveSkillIntent& Input, FString& OutError)
{
	if (!PreviewActiveSkillEligibility(Input.ActorSeat, Input.SkillId, Input.CostCardIds, Input.TargetSeat, OutError))
	{
		return false;
	}
	ActiveSkillIntent = Input;
	return true;
}

bool FHKBattleFlowKernel::TryCancelActiveSkillIntent(int32 Seat, FString& OutError)
{
	if (!ActiveSkillIntent.IsSet() || ActiveSkillIntent->ActorSeat != Seat)
	{
		OutError = TEXT("本席没有待确认的主动技能意图");
		return false;
	}
	ActiveSkillIntent.Reset();
	return true;
}

bool FHKBattleFlowKernel::TryCommitActiveSkillIntent(int32 Seat, FString& OutError)
{
	if (!ActiveSkillIntent.IsSet() || ActiveSkillIntent->ActorSeat != Seat)
	{
		OutError = TEXT("本席没有待确认的主动技能意图");
		return false;
	}
	const FHKActiveSkillIntent Saved = ActiveSkillIntent.GetValue();
	if (!TryActivateActiveSkill(Saved.ActorSeat, Saved.SkillId, Saved.CostCardIds, Saved.TargetSeat, OutError))
	{
		return false;
	}
	ActiveSkillIntent.Reset();
	return true;
}

bool FHKBattleFlowKernel::TryActivateActiveSkill(int32 ActorSeat, const FString& SkillId, const TArray<int32>& CostCardIds, int32 TargetSeat, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法发动主动技能");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || ActorSeat != TurnOwnerSeat || !IsSeatAlive(ActorSeat))
	{
		OutError = TEXT("仅当前存活回合归属席在出牌阶段可发动主动技能");
		return false;
	}
	if (const FHKLoadoutSkillInstance* LoadoutSkill = LoadoutRuntime.FindActiveModeSkill(ActorSeat, SkillId, Registry))
	{
		return TryActivateLoadoutSkill(ActorSeat, *Registry.FindInstance(LoadoutSkill->SourceInstanceId), CostCardIds, TargetSeat, OutError);
	}
	const FString Key = FString::Printf(TEXT("%d:%s"), ActorSeat, *SkillId);
	FHKActiveSkillSpec ResolvedSpec;
	uint64 ResolvedSrcId = 0ULL;
	bool bScaleByMainSealLevel = false;
	if (const FHKActiveSkillSpec* NativeSpec = ActiveSkillsByKey.Find(Key))
	{
		const uint64* SrcIdPtr = ActiveSkillSourceIdsByKey.Find(Key);
		if (!SrcIdPtr)
		{
			OutError = TEXT("主动技能未注册、已失效或被封锁");
			return false;
		}
		ResolvedSpec = *NativeSpec;
		ResolvedSrcId = *SrcIdPtr;
	}
	else
	{
		FHKSealSlotBinding GrantedMain;
		if (!SealLinkage.TryFindGrantedMainSealActiveSkill(ActorSeat, SkillId, Registry, GrantedMain, ResolvedSrcId))
		{
			OutError = TEXT("主动技能未注册、已失效或被封锁");
			return false;
		}
		ResolvedSpec.SkillId = SkillId;
		ResolvedSpec.OwnerSeat = ActorSeat;
		ResolvedSpec.LimitPerTurn = GrantedMain.GrantedActiveLimitPerTurn;
		ResolvedSpec.CostDiscardCount = GrantedMain.GrantedActiveCostDiscardCount;
		ResolvedSpec.DrawCount = GrantedMain.GrantedActiveDrawCount;
		ResolvedSpec.bSelfTargetOnly = GrantedMain.bGrantedActiveSelfTargetOnly;
		ResolvedSpec.bMandatory = GrantedMain.bGrantedActiveMandatory;
		bScaleByMainSealLevel = GrantedMain.bScaleDrawByMainSealLevel;
	}
	const FHKSourceInstance* Inst = Registry.FindInstance(ResolvedSrcId);
	if (!Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->DisableTokens.Num() > 0)
	{
		OutError = TEXT("主动技能未注册、已失效或被封锁");
		return false;
	}
	const FHKSealEffectiveSnapshot ActiveSnap = SealLinkage.ResolveEffectiveSnapshot(
		ActorSeat, SkillId, ResolvedSpec.LimitPerTurn, ResolvedSpec.CostDiscardCount, ResolvedSpec.bMandatory, Registry);
	const FHKSeatActionModifiers ActionMods = ResolveSeatActionModifiers(ActorSeat, SkillId, ResolvedSrcId, TargetSeat, TSet<int32>(CostCardIds));
	if (!HasAvailableQuotaWithSeals(*Inst))
	{
		OutError = TEXT("主动技能次数额度已用尽");
		return false;
	}
	if (1LL + static_cast<int64>(ActionMods.TargetCountDelta) <= 0LL)
	{
		OutError = TEXT("目标数量修正后无合法目标");
		return false;
	}
	if (!IsSeatAlive(TargetSeat) || (ResolvedSpec.bSelfTargetOnly && TargetSeat != ActorSeat))
	{
		OutError = TEXT("主动技能目标非法，零副作用拒绝");
		return false;
	}
	if (ResolvedSpec.bMandatory && ActiveSnap.EffectiveCostDiscardCount > 0)
	{
		OutError = FString::Printf(TEXT("强制触发技能 %s 不支持需要玩家选牌的费用配置"), *SkillId);
		return false;
	}
	if (CostCardIds.Num() != ActiveSnap.EffectiveCostDiscardCount)
	{
		OutError = TEXT("主动技能费用张数不匹配，零副作用拒绝");
		return false;
	}
	TSet<int32> SeenCost;
	for (int32 CId : CostCardIds)
	{
		if (SeenCost.Contains(CId))
		{
			OutError = TEXT("主动技能费用包含重复牌");
			return false;
		}
		SeenCost.Add(CId);
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CId);
		if (!Card || Card->Location.OwnerSeat != ActorSeat
			|| (Card->Location.Zone != EHeroKillCardZone::Hand && Card->Location.Zone != EHeroKillCardZone::Equipment))
		{
			OutError = TEXT("主动技能费用牌不属于行动席手牌或装备区，零副作用拒绝");
			return false;
		}
	}

	// 写前只读预演费用移牌并探测是否会触发费用监听窗，再与根槽联合预留预算，防止超限时提前消耗限次或进展标记。
	const uint64 PreviewRootEv = NextEventId;
	bool bCostNeedsWin = false;
	FHKCardMoveWriteInput CostIn;
	if (CostCardIds.Num() > 0)
	{
		CostIn.BattleId = BattleId;
		CostIn.RootEventId = PreviewRootEv;
		CostIn.ParentEventId = PreviewRootEv;
		CostIn.EventId = PreviewRootEv + 1ULL;
		CostIn.BusinessBatchId = NextBatchId;
		CostIn.CommitSeq = NextCommitSeq;
		CostIn.ActorSeat = ActorSeat;
		CostIn.TurnOwnerSeat = TurnOwnerSeat;
		CostIn.Reason = EHKCardMoveReason::CostPayment;
		CostIn.ReasonTag = SkillId;
		for (int32 CId : CostCardIds)
		{
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(CId);
			FHeroKillCardMoveItem It;
			It.EntityCardId = CId;
			It.FromLocation = Card->Location;
			It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			CostIn.BatchRequest.Items.Add(It);
		}
		if (!PreviewCardMoveNeedsWindow(CostIn, true, bCostNeedsWin, OutError))
		{
			return false;
		}
	}

	if (!BeginFreshRootScope(FString::Printf(TEXT("ActiveSkill(Seat=%d,Skill=%s)"), ActorSeat, *SkillId), {}, false, OutError, false))
	{
		return false;
	}
	const int32 TotalNeededSlots = 1 + (bCostNeedsWin ? 1 : 0);
	if (!TryReserveBudgetSlots(TotalNeededSlots, TEXT("ActiveSkillRootAndCostWindow"), OutError))
	{
		return false;
	}
	bool bDeferred = false;
	if (!PublishActionPreflight(EHKAtomicMoment::S06, ActorSeat, TargetSeat, SkillId,
		[ActorSeat, Skill = SkillId, CostCardIds, TargetSeat](FHKBattleFlowKernel& Battle, FString& Error)
		{
			return Battle.TryActivateActiveSkill(ActorSeat, Skill, CostCardIds, TargetSeat, Error);
		}, bDeferred, OutError)) return false;
	if (bDeferred) return true;
	ConsumeReservedBudgetSlots(1);
	if (!TryConsumeSourceQuotaUnified(ResolvedSrcId, Inst->SourceGeneration, OutError))
	{
		if (bCostNeedsWin)
		{
			ReleaseReservedBudgetSlots(1);
		}
		return false;
	}
	bAnyProgressThisRound = true;
	if (CostCardIds.Num() > 0)
	{
		CostIn.RootEventId = CurrentRootEventId;
		CostIn.ParentEventId = CurrentRootEventId;
		CostIn.EventId = NextEventId++;
		CostIn.BusinessBatchId = NextBatchId++;
		CostIn.CommitSeq = NextCommitSeq++;
		FHKCardMoveWriteResult CostRes;
		if (!CommitCardMove(MoveTemp(CostIn), true, CostRes, OutError, bCostNeedsWin))
		{
			return false;
		}
	}
	const int32 LevelScaledDraw = bScaleByMainSealLevel ? (ResolvedSpec.DrawCount * FMath::Max(1, ActiveSnap.EffectiveLevel)) : ResolvedSpec.DrawCount;
	RootCont.PendingActiveSource = ResolvedSrcId;
	RootCont.bPendingActiveSkillStart = true;
	RootCont.bPendingActiveSkillDraw = true;
	RootCont.PendingActiveSkillActor = ActorSeat;
	RootCont.PendingActiveSkillTarget = TargetSeat;
	RootCont.PendingActiveSkillDrawCount = FMath::Max(0, LevelScaledDraw + ActiveSnap.TotalNumericDelta);
	RootCont.PendingActiveSkillId = SkillId;
	RootCont.PendingActiveSkillSnap = ActiveSnap;
	RootCont.PendingActiveSkillAppendedCursor = 0;
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}

bool FHKBattleFlowKernel::TryActivateLoadoutSkill(int32 ActorSeat, const FHKSourceInstance& Inst, const TArray<int32>& CostCardIds, int32 TargetSeat, FString& OutError)
{
	const FHKSeatActionModifiers ActionMods = ResolveSeatActionModifiers(
		ActorSeat, Inst.Spec.SkillId, Inst.SourceInstanceId, TargetSeat, TSet<int32>(CostCardIds));
	if (ActionMods.LoadoutEffective.IsSet()
		&& ActionMods.LoadoutEffective->Definition.TargetRule != TEXT("None")
		&& 1LL + static_cast<int64>(ActionMods.TargetCountDelta) <= 0LL)
	{
		OutError = TEXT("目标数量修正后无合法目标");
		return false;
	}
	FHKEffectiveSkill Effective;
	if (!EvaluateLoadoutSkill(Inst, TargetSeat, Effective, OutError))
	{
		return false;
	}
	const FHeroKillSkillDefinition& Def = Effective.Definition;
	if (Inst.Spec.bAllowVirtualConvert)
	{
		OutError = FString::Printf(TEXT("转化技能 %s 须通过用牌入口发动"), *Def.SkillId);
		return false;
	}
	if (CostCardIds.Num() != Effective.GetTotalCostCount())
	{
		OutError = FString::Printf(TEXT("主动技能费用张数不匹配（需 %d 张，实际 %d 张），零副作用拒绝"), Effective.GetTotalCostCount(), CostCardIds.Num());
		return false;
	}
	if (!ValidateLoadoutCostCards(ActorSeat, Def, CostCardIds, OutError))
	{
		return false;
	}

	FHKCardMoveWriteInput CostIn;
	bool bCostNeedsWindow = false;
	if (CostCardIds.Num() > 0)
	{
		CostIn.BattleId = BattleId;
		CostIn.RootEventId = NextEventId;
		CostIn.ParentEventId = NextEventId;
		CostIn.EventId = NextEventId + 1ULL;
		CostIn.BusinessBatchId = NextBatchId;
		CostIn.CommitSeq = NextCommitSeq;
		CostIn.ActorSeat = ActorSeat;
		CostIn.TurnOwnerSeat = TurnOwnerSeat;
		CostIn.Reason = EHKCardMoveReason::CostPayment;
		CostIn.ReasonTag = Def.SkillId;
		for (int32 CardId : CostCardIds)
		{
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = CardId;
			Item.FromLocation = Zones.FindEntityCard(CardId)->Location;
			Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			CostIn.BatchRequest.Items.Add(Item);
		}
		if (!PreviewCardMoveNeedsWindow(CostIn, true, bCostNeedsWindow, OutError))
		{
			return false;
		}
	}
	if (!BeginFreshRootScope(FString::Printf(TEXT("LoadoutSkill(Seat=%d,Skill=%s)"), ActorSeat, *Def.SkillId), {}, false, OutError, false))
	{
		return false;
	}

	if (!TryReserveBudgetSlots(1 + (bCostNeedsWindow ? 1 : 0), TEXT("LoadoutSkillRootAndCostWindow"), OutError)) return false;
	bool bDeferred = false;
	if (!PublishActionPreflight(EHKAtomicMoment::S06, ActorSeat, TargetSeat, Def.SkillId,
		[ActorSeat, Skill = Def.SkillId, CostCardIds, TargetSeat](FHKBattleFlowKernel& Battle, FString& Error)
		{
			return Battle.TryActivateActiveSkill(ActorSeat, Skill, CostCardIds, TargetSeat, Error);
		}, bDeferred, OutError)) return false;
	if (bDeferred) return true;
	// 技能本体用无事实的窗口帧承载，费用子树压在其上，结清后由该帧继续判定与效果队列。
	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FWindowContext& Ctx = Pools.Window.Acquire(PoolIdx, PoolGen);
	Ctx.LockedLoadout = MoveTemp(Effective);
	Ctx.bPendingActiveLoadout = true;
	uint64 FrameEventId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::PostEventWindow, 0ULL, PoolIdx, PoolGen, true, FrameEventId, OutError, true, true))
	{
		return false;
	}
	bAnyProgressThisRound = true;
	if (CostCardIds.Num() > 0)
	{
		CostIn.RootEventId = CurrentRootEventId;
		CostIn.ParentEventId = CurrentRootEventId;
		CostIn.EventId = NextEventId++;
		CostIn.BusinessBatchId = NextBatchId++;
		CostIn.CommitSeq = NextCommitSeq++;
		FHKCardMoveWriteResult CostResult;
		if (!CommitCardMove(MoveTemp(CostIn), true, CostResult, OutError, bCostNeedsWindow))
		{
			if (Outcome != EHKBattleOutcome::Faulted)
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("LoadoutSkillCost"), OutError);
			}
			return false;
		}
	}
	if (Advance() == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}
