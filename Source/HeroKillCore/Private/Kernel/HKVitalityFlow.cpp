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
	if (RequestState.OpenRequest.bOpen)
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
	FDamageContext& Ctx = Pools.Damage.Acquire(PoolIdx, PoolGen);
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
		FDyingContext& Dying = Pools.Dying.Acquire(DIdx, DGen);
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
	FHKFactParticipants P;
	P.ActorSeat = P.AffectedSeat = P.FinalDamagedSeat = TargetSeat;
	const int32 Depth = FrameStack.Num();
	if (!PublishSingleFact(EHKAtomicMoment::H14, EHKUnitKind::PerOpportunity, NextFactId, P, Amount,
		ReasonTag, ParentEventId, 0, 0, true, true, OutError)) return false;
	if (FrameStack.Num() > Depth)
	{
		const auto& Top = FrameStack.Last();
		auto* Window = Pools.Window.Find(Top.PoolIndex, Top.PoolGeneration);
		Window->ResumeAfterWindow = [TargetSeat, Amount, ReasonTag, ParentEventId](FHKBattleFlowKernel& Battle, FString& Error)
		{
			int32 Actual = 0;
			if (!Battle.IsSeatAlive(TargetSeat) || Battle.Players[TargetSeat].CurrentHp >= Battle.Players[TargetSeat].MaxHp) return true;
			return Battle.CommitRecovery(TargetSeat, Amount, ReasonTag, ParentEventId, Actual, Error);
		};
		return true;
	}
	return CommitRecovery(TargetSeat, Amount, ReasonTag, ParentEventId, OutActualRecovered, OutError);
}

bool FHKBattleFlowKernel::CommitRecovery(int32 TargetSeat, int32 Amount, const FString& ReasonTag, uint64 ParentEventId, int32& OutActualRecovered, FString& OutError)
{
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
	const bool bIndependent = ParentEventId == CurrentRootEventId && FrameStack.IsEmpty();
	return PublishSingleFact(EHKAtomicMoment::H15, EHKUnitKind::PerOpportunity, 0ULL, P, Actual, ReasonTag,
		bIndependent ? 0ULL : ParentEventId, bIndependent ? CurrentRootEventId : 0ULL, 0ULL, true, true, OutError, bNeedWin);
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
	if (!TryReserveAndConsumeBudget(1, TEXT("RecoverHpRoot"), OutError)) return false;
	if (!ExecuteRecoverHpInCurrentRoot(TargetSeat, Amount, ReasonTag, CurrentRootEventId, OutActualRecovered, OutError)) return false;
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
	bool bDeferred = false;
	if (!PublishActionPreflight(EHKAtomicMoment::C02, ActorSeat, ActorSeat, Card->CardId,
		[ActorSeat, EntityCardId, TargetSeats](FHKBattleFlowKernel& Battle, FString& Error)
		{
			return Battle.TryPlayPeachCard(ActorSeat, EntityCardId, TargetSeats, Error);
		}, bDeferred, OutError)) return false;
	if (bDeferred)
	{
		return true;
	}

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = CurrentRootEventId; MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = Card->CardId;
	FHKLogicalCardMeta Meta;
	Meta.LogicalCardId = MoveIn.EventId; Meta.EffectiveCardId = Card->CardId; Meta.OrderedBackingCardIds = { EntityCardId };
	MoveIn.LogicalCard = Meta;
	MoveIn.bActiveCardUse = true;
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
	RootCont.PeachResumeStep = EFlowPeachResumeStep::AfterPayment;
	RootCont.PendingPeachActorSeat = ActorSeat;
	RootCont.PendingPeachHealAmount = HealAmt;
	RootCont.PendingPeachUseEventId = PeachUseEv;
	RootCont.PendingPeachReasonTag = ReasonTag;
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}
