// 版权与工程归属：HeroKill
// 职责：实现 Step M4 伤害、体力流失、体力支付、回复、濒死多轮求药（B81/诀别/吕雉鸩杀）与死亡终局（B83/先专属后清余牌）子系统（覆盖 28C-09 全部 12 行）。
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

#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TryBeginDamage(const FHKDamageInput& Input, uint64& OutRootEventId, FString& OutError)
{
	return BeginDamageInternal(Input, false, OutRootEventId, OutError);
}
#endif

bool FHKBattleFlowKernel::BeginDamageInternal(const FHKDamageInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法发起伤害");
		return false;
	}
	if (!bInternalCall && IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (OpenRequest.bOpen)
	{
		OutError = TEXT("存在未结清开放请求，禁止发起伤害绕过当前唯一续点");
		return false;
	}
	if (!IsSeatAlive(Input.TargetSeat))
	{
		OutError = TEXT("伤害目标座位非法或已阵亡");
		return false;
	}
	if (!Input.bExplicitSourceless && !Players.IsValidIndex(Input.SourceSeat))
	{
		OutError = TEXT("有源伤害必须提供合法来源席位");
		return false;
	}

	const bool bIsNewRoot = !bInternalCall;
	const uint64 ParentEv = Input.ParentEventId > 0ULL ? Input.ParentEventId : (bIsNewRoot ? 0ULL : (FrameStack.Num() > 0 ? FrameStack.Last().EventId : CurrentRootEventId));
	if (bIsNewRoot)
	{
		if (!BeginFreshRootScope(FString::Printf(TEXT("BeginDamage(Src=%d,Tgt=%d,Amt=%d)"),
			Input.SourceSeat, Input.TargetSeat, Input.BaseAmount + Input.SourceBonus), {}, false, OutError, false))
		{
			return false;
		}
	}

	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FDamageContext& Ctx = DamagePool.Acquire(PoolIdx, PoolGen);
	Ctx.DamageId = NextDamageId++;
	Ctx.Input = Input;
	Ctx.CurrentTargetSeat = Input.TargetSeat;
	Ctx.FinalAmount = Input.BaseAmount;
	Ctx.TransferChainSeats.Add(Input.TargetSeat);

	uint64 DmgEvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::DamageApply, ParentEv, PoolIdx, PoolGen, true, DmgEvId, OutError, false, bIsNewRoot))
	{
		return false;
	}
	OutRootEventId = DmgEvId;

	if (bIsNewRoot)
	{
		const EHKStepOutcome Adv = Advance();
		if (Adv == EHKStepOutcome::Faulted)
		{
			OutError = Diagnostic.Reason;
			return false;
		}
	}
	return true;
}


#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TryLoseHp(int32 TargetSeat, int32 Amount, const FString& ReasonTag, FString& OutError)
{
	return LoseHpInternal(TargetSeat, Amount, ReasonTag, false, OutError);
}
#endif

bool FHKBattleFlowKernel::LoseHpInternal(int32 TargetSeat, int32 Amount, const FString& ReasonTag, bool bInternalCall, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束");
		return false;
	}
	if (!bInternalCall && IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (!IsSeatAlive(TargetSeat) || Amount <= 0)
	{
		OutError = TEXT("体力流失目标非法或点数非正");
		return false;
	}

	const bool bIsNewRoot = !bInternalCall;
	const uint64 ParentEv = bIsNewRoot ? 0ULL : (FrameStack.Num() > 0 ? FrameStack.Last().EventId : CurrentRootEventId);
	if (bIsNewRoot)
	{
		if (!BeginFreshRootScope(FString::Printf(TEXT("LoseHp(Tgt=%d,Amt=%d)"), TargetSeat, Amount), {}, false, OutError, false))
		{
			return false;
		}
	}

	FHKFactParticipants P;
	P.ActorSeat = TargetSeat;
	P.AffectedSeat = TargetSeat;
	P.FinalDamagedSeat = TargetSeat;
	P.bExplicitSourceless = true;

	const uint64 EvId = bIsNewRoot ? CurrentRootEventId : NextEventId++;
	const uint64 PreviewCommitSeq = NextCommitSeq;
	uint64 PreviewFactId = NextFactId;
	TArray<FHKAtomicFactRecord> LoseProjections;
	{
		FHKAtomicFactRecord D11;
		D11.BattleId = BattleId; D11.RootEventId = CurrentRootEventId;
		D11.ParentEventId = ParentEv; D11.EventId = EvId; D11.CommitSeq = PreviewCommitSeq; D11.FactId = PreviewFactId++;
		D11.Moment = EHKAtomicMoment::H11; D11.UnitKind = EHKUnitKind::PerOpportunity; D11.Participants = P; D11.Participants.TurnOwnerSeat = TurnOwnerSeat;
		D11.Amount = Amount; D11.ReasonTag = ReasonTag;
		FHKAtomicFactRecord F11;
		if (!FHKAtomicFactBuilder::TryBuildBusinessFact(D11, F11, OutError)) return false;
		LoseProjections.Add(MoveTemp(F11));

		for (int32 pt = 0; pt < Amount; ++pt)
		{
			FHKAtomicFactRecord D13 = D11;
			D13.FactId = PreviewFactId++;
			D13.Moment = EHKAtomicMoment::H13;
			D13.UnitKind = EHKUnitKind::PerDamagePoint;
			D13.UnitIndex = static_cast<uint64>(pt);
			D13.Amount = -1;
			FHKAtomicFactRecord F13;
			if (!FHKAtomicFactBuilder::TryBuildBusinessFact(D13, F13, OutError)) return false;
			LoseProjections.Add(MoveTemp(F13));
		}
	}

	// 写前联合预留根槽、濒死帧及 H11/H13 监听窗所需预算，超限零扣血拒绝。
	const bool bWillDie = (Players[TargetSeat].CurrentHp - Amount <= 0);
	const bool bNeedWin = HasAnyExecutableListenerForProjections(LoseProjections);
	const int32 NeededSlots = (bIsNewRoot ? 1 : 0) + (bWillDie ? 1 : 0) + (bNeedWin ? 1 : 0);
	if (NeededSlots > 0 && !TryReserveBudgetSlots(NeededSlots, TEXT("LoseHpPreReserve"), OutError))
	{
		return false;
	}
	if (bIsNewRoot)
	{
		ConsumeReservedBudgetSlots(1);
	}

	// 唯一生命写点：直接扣血（允许负血），发 H11 与按点 H13，不产生 H07～H10 伤害事实。
	Players[TargetSeat].CurrentHp -= Amount;
	bAnyProgressThisRound = true;
	++NextCommitSeq;
	NextFactId = PreviewFactId;

	const uint64 WinParentEv = EvId;
	if (!PublishAndPushWindow(LoseProjections, WinParentEv, true, OutError, bNeedWin))
	{
		if (bWillDie)
		{
			ReleaseReservedBudgetSlots(1);
		}
		return false;
	}

	if (Players[TargetSeat].CurrentHp <= 0)
	{
		int32 DIdx = INDEX_NONE;
		uint32 DGen = 0U;
		FDyingContext& Dying = DyingPool.Acquire(DIdx, DGen);
		Dying.DyingSeat = TargetSeat;
		Dying.OriginalSourceSeat = INDEX_NONE;
		Dying.bExplicitSourceless = true;
		uint64 DyingEv = 0ULL;
		if (!PushFrame(EHKFlowFrameKind::DyingRescue, WinParentEv, DIdx, DGen, true, DyingEv, OutError, bWillDie))
		{
			return false;
		}
	}
	else if (bWillDie)
	{
		ReleaseReservedBudgetSlots(1);
	}

	if (bIsNewRoot)
	{
		const EHKStepOutcome Adv = Advance();
		if (Adv == EHKStepOutcome::Faulted)
		{
			OutError = Diagnostic.Reason;
			return false;
		}
	}
	return true;
}


#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TryPayHp(int32 ActorSeat, int32 Amount, const FString& ReasonTag, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (!IsSeatAlive(ActorSeat) || Amount <= 0)
	{
		OutError = TEXT("支付体力席位非法或点数非正");
		return false;
	}
	// 体力支付铁律：支付后体力必须仍 > 0，禁止减至 0 或负值。
	if (Players[ActorSeat].CurrentHp - Amount <= 0)
	{
		OutError = TEXT("体力不足，支付体力不得将体力减至 0 或以下");
		return false;
	}

	// 体力支付统一写点：初始化全新根作用域并写前联合预留根槽与 H12 监听窗预算，再扣血、开窗并推进子树。
	if (!BeginFreshRootScope(FString::Printf(TEXT("PayHp(Actor=%d,Amt=%d)"), ActorSeat, Amount), {}, false, OutError, false))
	{
		return false;
	}
	FHKFactParticipants P;
	P.ActorSeat = ActorSeat;
	P.AffectedSeat = ActorSeat;
	P.bExplicitSourceless = true;
	FHKAtomicFactRecord H12Draft;
	H12Draft.BattleId = BattleId; H12Draft.RootEventId = CurrentRootEventId; H12Draft.ParentEventId = 0ULL;
	H12Draft.EventId = CurrentRootEventId; H12Draft.CommitSeq = NextCommitSeq; H12Draft.FactId = NextFactId;
	H12Draft.Moment = EHKAtomicMoment::H12; H12Draft.UnitKind = EHKUnitKind::PerOpportunity;
	H12Draft.Participants = P; H12Draft.Participants.TurnOwnerSeat = TurnOwnerSeat; H12Draft.Amount = Amount; H12Draft.ReasonTag = ReasonTag;
	FHKAtomicFactRecord H12Preview; FString H12PreviewError;
	const bool bNeedWin = FHKAtomicFactBuilder::TryBuildBusinessFact(H12Draft, H12Preview, H12PreviewError)
		&& HasAnyExecutableListenerForProjections({ H12Preview });
	const int32 TotalSlots = 1 + (bNeedWin ? 1 : 0);
	if (!TryReserveBudgetSlots(TotalSlots, TEXT("PayHpRootAndH12Window"), OutError))
	{
		return false;
	}
	ConsumeReservedBudgetSlots(1);
	Players[ActorSeat].CurrentHp -= Amount;
	bAnyProgressThisRound = true;
	if (!PublishSingleFact(EHKAtomicMoment::H12, EHKUnitKind::PerOpportunity, 0ULL, P, Amount, ReasonTag, 0ULL, CurrentRootEventId, 0ULL, true, true, OutError, bNeedWin))
	{
		return false;
	}
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}
#endif


bool FHKBattleFlowKernel::ExecuteRecoverHpInCurrentRoot(int32 TargetSeat, int32 Amount, const FString& ReasonTag, uint64 ParentEventId, int32& OutActualRecovered, FString& OutError)
{
	OutActualRecovered = 0;
	if (!IsSeatAlive(TargetSeat) || Amount <= 0)
	{
		OutError = TEXT("回复目标非法或点数非正");
		return false;
	}
	FHeroKillPlayerState& Pl = Players[TargetSeat];
	if (Pl.CurrentHp >= Pl.MaxHp)
	{
		OutError = TEXT("目标已满血，禁止回复体力");
		return false;
	}
	FHKFactParticipants H15Participants;
	H15Participants.ActorSeat = TargetSeat; H15Participants.AffectedSeat = TargetSeat; H15Participants.FinalDamagedSeat = TargetSeat;
	FHKAtomicFactRecord H15Draft;
	H15Draft.BattleId = BattleId; H15Draft.RootEventId = CurrentRootEventId; H15Draft.ParentEventId = ParentEventId;
	H15Draft.EventId = NextEventId; H15Draft.CommitSeq = NextCommitSeq; H15Draft.FactId = NextFactId;
	H15Draft.Moment = EHKAtomicMoment::H15; H15Draft.UnitKind = EHKUnitKind::PerOpportunity;
	H15Draft.Participants = H15Participants; H15Draft.Participants.TurnOwnerSeat = TurnOwnerSeat; H15Draft.Amount = FMath::Min(Amount, Pl.MaxHp - Pl.CurrentHp); H15Draft.ReasonTag = ReasonTag;
	FHKAtomicFactRecord H15Preview; FString H15PreviewError;
	const bool bNeedWin = FHKAtomicFactBuilder::TryBuildBusinessFact(H15Draft, H15Preview, H15PreviewError)
		&& HasAnyExecutableListenerForProjections({ H15Preview });
	if (bNeedWin && !TryReserveBudgetSlots(1, TEXT("RecoverHpH15Window"), OutError))
	{
		return false;
	}
	const int32 Missing = Pl.MaxHp - Pl.CurrentHp;
	const int32 Actual = FMath::Min(Amount, Missing);
	Pl.CurrentHp += Actual;
	OutActualRecovered = Actual;
	bAnyProgressThisRound = true;
	FHKFactParticipants P;
	P.ActorSeat = TargetSeat;
	P.AffectedSeat = TargetSeat;
	P.FinalDamagedSeat = TargetSeat;
	return PublishSingleFact(EHKAtomicMoment::H15, EHKUnitKind::PerOpportunity, 0ULL, P, Actual, ReasonTag, ParentEventId, 0ULL, 0ULL, true, true, OutError, bNeedWin);
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TryRecoverHp(int32 TargetSeat, int32 Amount, const FString& ReasonTag, int32& OutActualRecovered, FString& OutError)
{
	OutActualRecovered = 0;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (!IsSeatAlive(TargetSeat) || Amount <= 0)
	{
		OutError = TEXT("回复目标非法或点数非正");
		return false;
	}
	if (Players[TargetSeat].CurrentHp >= Players[TargetSeat].MaxHp)
	{
		OutError = TEXT("目标已满血，禁止回复体力");
		return false;
	}
	if (!BeginFreshRootScope(FString::Printf(TEXT("RecoverHp(Target=%d,Amt=%d)"), TargetSeat, Amount), {}, false, OutError, false))
	{
		return false;
	}
	FHKFactParticipants H15P;
	H15P.ActorSeat = TargetSeat; H15P.AffectedSeat = TargetSeat; H15P.FinalDamagedSeat = TargetSeat;
	const int32 ActualPreview = FMath::Min(Amount, Players[TargetSeat].MaxHp - Players[TargetSeat].CurrentHp);
	FHKAtomicFactRecord H15Draft;
	H15Draft.BattleId = BattleId; H15Draft.RootEventId = CurrentRootEventId; H15Draft.ParentEventId = 0ULL;
	H15Draft.EventId = CurrentRootEventId; H15Draft.CommitSeq = NextCommitSeq; H15Draft.FactId = NextFactId;
	H15Draft.Moment = EHKAtomicMoment::H15; H15Draft.UnitKind = EHKUnitKind::PerOpportunity;
	H15Draft.Participants = H15P; H15Draft.Participants.TurnOwnerSeat = TurnOwnerSeat; H15Draft.Amount = ActualPreview; H15Draft.ReasonTag = ReasonTag;
	FHKAtomicFactRecord H15Preview; FString H15PreviewErr;
	const bool bNeedWin = FHKAtomicFactBuilder::TryBuildBusinessFact(H15Draft, H15Preview, H15PreviewErr)
		&& HasAnyExecutableListenerForProjections({ H15Preview });
	const int32 TotalSlots = 1 + (bNeedWin ? 1 : 0);
	if (!TryReserveBudgetSlots(TotalSlots, TEXT("RecoverHpRootAndH15Window"), OutError))
	{
		return false;
	}
	ConsumeReservedBudgetSlots(1);
	Players[TargetSeat].CurrentHp += ActualPreview;
	OutActualRecovered = ActualPreview;
	bAnyProgressThisRound = true;
	if (!PublishSingleFact(EHKAtomicMoment::H15, EHKUnitKind::PerOpportunity, 0ULL, H15P, ActualPreview, ReasonTag, 0ULL, CurrentRootEventId, 0ULL, true, true, OutError, bNeedWin))
	{
		return false;
	}
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}
#endif

bool FHKBattleFlowKernel::TryPlayPeachCard(int32 ActorSeat, int32 EntityCardId, const TArray<int32>& TargetSeats, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法主动用药");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || ActorSeat != TurnOwnerSeat || !IsSeatAlive(ActorSeat))
	{
		OutError = TEXT("仅当前存活回合归属席在出牌阶段可主动用药");
		return false;
	}
	if (TargetSeats.Num() > 1 || (TargetSeats.Num() == 1 && TargetSeats[0] != ActorSeat))
	{
		OutError = TEXT("出牌阶段主动用药仅允许以行动席自身为目标，零副作用拒绝");
		return false;
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityCardId);
	if (!Card || Card->Location.OwnerSeat != ActorSeat || Card->Location.Zone != EHeroKillCardZone::Hand)
	{
		OutError = TEXT("主动用药实体牌不存在或不在行动席手牌中，零副作用拒绝");
		return false;
	}
	// 空定义表允许开局兼容，但主动用药必须命中明确登记且已启用的合法回复定义，严禁按牌名默认回退。
	const FHKCardEffectParamOverride* Override = CardEffectParamsByCardId.Find(Card->CardId);
	if (!Override || !Override->bEnabled || Override->Heal <= 0)
	{
		OutError = TEXT("该牌未登记已启用的合法回复定义，写前零副作用拒绝");
		return false;
	}
	const int32 HealAmt = Override->Heal;
	if (Players[ActorSeat].CurrentHp >= Players[ActorSeat].MaxHp)
	{
		OutError = TEXT("行动席已满血，主动用药写前零副作用拒绝");
		return false;
	}

	if (!BeginFreshRootScope(FString::Printf(TEXT("PlayPeach(Seat=%d,Card=%s)"), ActorSeat, *Card->CardId), {}, true, OutError, false))
	{
		return false;
	}
	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = CurrentRootEventId; MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = Card->CardId;
	FHKLogicalCardMeta Meta;
	Meta.LogicalCardId = MoveIn.EventId; Meta.EffectiveCardId = Card->CardId; Meta.OrderedBackingCardIds = { EntityCardId };
	MoveIn.LogicalCard = Meta;
	FHeroKillCardMoveItem Item; Item.EntityCardId = EntityCardId; Item.FromLocation = Card->Location; Item.ToLocation = FHeroKillCardLocation::MakeSettlement(MoveIn.EventId);
	MoveIn.BatchRequest.Items.Add(Item);
	const uint64 PeachUseEv = MoveIn.EventId;
	const FString ReasonTag = Card->CardId;
	FHKCardMoveWriteResult MoveRes;
	if (!CommitCardMove(MoveTemp(MoveIn), true, MoveRes, OutError))
	{
		return false;
	}
	// B74：底牌支付移牌若推入子树（如末手 M07 空手确认窗），必须待子树完整结清后再回复体力与收尾。
	PeachResumeStep = EFlowPeachResumeStep::AfterPayment;
	PendingPeachActorSeat = ActorSeat;
	PendingPeachHealAmount = HealAmt;
	PendingPeachUseEventId = PeachUseEv;
	PendingPeachReasonTag = ReasonTag;
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}

EHKStepOutcome FHKBattleFlowKernel::StepDamageFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const uint64 FrameParentId = FrameStack[FrameIdx].ParentEventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FDamageContext* Ctx = DamagePool.Find(PoolIdx, PoolGen);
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
		JIn.ParentEventId = FrameEventId;
		uint64 JEv = 0ULL;
		FString JErr;
		if (!BeginJudgmentInternal(JIn, true, JEv, JErr))
		{
			return EHKStepOutcome::Faulted;
		}
		return EHKStepOutcome::PushedChild;
	}
	if (Ctx->bPrevented)
	{
		return EHKStepOutcome::Completed;
	}

	// Step 0: 防伤与来源修正（只算一次，不因转移重复增伤）
	if (!Ctx->bSourceBonusApplied)
	{
		Ctx->bSourceBonusApplied = true;
		if (Ctx->Input.bEnablePreventBeforeDamage)
		{
			Ctx->bPrevented = true;
			Ctx->FinalAmount = 0;
			return EHKStepOutcome::Completed;
		}
		Ctx->FinalAmount += Ctx->Input.SourceBonus;
		if (Ctx->FinalAmount <= 0)
		{
			return EHKStepOutcome::Completed;
		}
	}

	// Step 0.5: 伤害修正时刻 H02，每笔伤害只发布一次；修正直接作用于本笔伤害，不另发一笔。
	if (!Ctx->bModifyDispatched)
	{
		Ctx->bModifyDispatched = true;
		FHKFactParticipants ModP;
		ModP.ActorSeat = Ctx->Input.bExplicitSourceless ? INDEX_NONE : Ctx->Input.SourceSeat;
		ModP.OriginalSourceSeat = ModP.ActorSeat;
		ModP.AffectedSeat = Ctx->Input.TargetSeat;
		ModP.FinalDamagedSeat = Ctx->CurrentTargetSeat;
		ModP.TurnOwnerSeat = TurnOwnerSeat;
		ModP.bExplicitSourceless = Ctx->Input.bExplicitSourceless;
		FString ModErr;
		if (!PublishSingleFact(EHKAtomicMoment::H02, EHKUnitKind::PerDamageEvent, Ctx->DamageId, ModP, Ctx->FinalAmount,
			HKVitalityFlowInternal::CategoryToTag(Ctx->Input.Category), FrameParentId, FrameEventId, Ctx->DamageId, true, true, ModErr))
		{
			if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, TEXT("DamageModifyH02"), ModErr);
			return EHKStepOutcome::Faulted;
		}
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
		Ctx = DamagePool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	if (!Ctx->bHpCommitted && Ctx->FinalAmount <= 0)
	{
		return EHKStepOutcome::Completed;
	}

	// Step 1: 正数伤害允许按 B87 连续转移（含转回），最终对象不重开闪
	if (!Ctx->bTransferAsked && Ctx->Input.AllowedTransferTargets.Num() > 0 && IsSeatAlive(Ctx->CurrentTargetSeat))
	{
		Ctx->bTransferAsked = true;
		Ctx->bWaitingDecision = true;
		OpenFlowRequest(FrameEventId, Ctx->CurrentTargetSeat, EHKFlowRequestKind::DamageTransferChoice, true, TEXT("DamageTransfer"), {});
		return EHKStepOutcome::WaitingInput;
	}

	// Step 2: 写前预算预留 + 最终受伤方防御重验 + 唯一生命写点一次性扣血并立即冻结 H07/H08/H09/H10 历史资格与候选列表
	if (!Ctx->bHpCommitted)
	{
		if (!IsSeatAlive(Ctx->CurrentTargetSeat) || Ctx->FinalAmount <= 0)
		{
			return EHKStepOutcome::Completed;
		}
		if (GetProfile(Ctx->CurrentTargetSeat).bHasFinalDamagePrevent)
		{
			Ctx->bPrevented = true;
			Ctx->FinalAmount = 0;
			ExecutionLog.Add(FString::Printf(TEXT("FinalTargetDefensePreventedDamage:Seat=%d"), Ctx->CurrentTargetSeat));
			return EHKStepOutcome::Completed;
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
			FDyingContext& Dying = DyingPool.Acquire(DIdx, DGen);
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
		Ctx = DamagePool.Find(PoolIdx, PoolGen);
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

	return EHKStepOutcome::Completed;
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
		FDamageContext* Damage = DamagePool.Find(Frame.PoolIndex, Frame.PoolGeneration);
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
	FDamageContext* Ctx = DamagePool.Find(PoolIdx, PoolGen);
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
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Ctx->bWaitingRevengeChoice = false;
			Ctx->bPrevented = true;
			Ctx->FinalAmount = 0;
			FHKCardMoveWriteResult Res;
			return CommitCardMove(MoveTemp(DiscIn), true, Res, OutError);
		}
		if (Sub.ChosenActionKey == TEXT("TakeDamage"))
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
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
			if (!IsSeatAlive(NewSeat) || NewSeat == Ctx->CurrentTargetSeat || !Ctx->Input.AllowedTransferTargets.Contains(NewSeat))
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
			Ctx->CurrentTargetSeat = NewSeat;
			Ctx->TransferChainSeats.Add(NewSeat);
			Ctx->bTransferAsked = false;
			ExecutionLog.Add(FString::Printf(TEXT("DamageTransferred:DmgId=%llu:NewTgt=%d:Depth=%d"),
				Ctx->DamageId, NewSeat, Ctx->TransferChainSeats.Num()));

			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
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
			return true;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		return true;
	}
	OutError = TEXT("伤害帧未识别的请求种类");
	return false;
}
