// 版权与工程归属：HeroKill
// 职责：实现 Step M4 四步判定（翻前取消/翻牌/逐人改判旧牌立弃先等子树/有效花色求值/取牌唯一去向/双空 B112）与延时锦囊生命周期（同名禁重/后放先判/手捧雷绕场防死循环）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKJudgmentFlowInternal
{
	static bool DoesCardMatchJudgeCondition(
		const FHKJudgmentInput& Input,
		EHeroKillCardSuit EffectiveSuit,
		int32 RankNumber)
	{
		if (Input.RequiredSuit != EHeroKillCardSuit::None && EffectiveSuit != Input.RequiredSuit)
		{
			return false;
		}
		if (Input.RequiredColor != EHeroKillCardColor::None && FHeroKillCardAttributeRules::DeriveColorFromSuit(EffectiveSuit) != Input.RequiredColor)
		{
			return false;
		}
		if (Input.MinRank > 0 && RankNumber < Input.MinRank)
		{
			return false;
		}
		if (Input.MaxRank > 0 && RankNumber > Input.MaxRank)
		{
			return false;
		}
		return true;
	}
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TryBeginJudgment(const FHKJudgmentInput& Input, uint64& OutRootEventId, FString& OutError)
{
	return BeginJudgmentInternal(Input, false, OutRootEventId, OutError);
}
#endif

bool FHKBattleFlowKernel::BeginJudgmentInternal(const FHKJudgmentInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法发起判定");
		return false;
	}
	if (!bInternalCall && IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (!IsSeatAlive(Input.JudgeSeat))
	{
		OutError = TEXT("判定座位非法或已阵亡");
		return false;
	}

	const bool bIsNewRoot = !bInternalCall;
	const uint64 ParentEv = Input.ParentEventId > 0ULL ? Input.ParentEventId : (bIsNewRoot ? 0ULL : (FrameStack.Num() > 0 ? FrameStack.Last().EventId : CurrentRootEventId));
	if (bIsNewRoot)
	{
		if (!BeginFreshRootScope(FString::Printf(TEXT("BeginJudgment(Seat=%d,Reason=%s)"), Input.JudgeSeat, *Input.ReasonTag), {}, false, OutError, false))
		{
			return false;
		}
	}

	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FJudgmentContext& Ctx = JudgmentPool.Acquire(PoolIdx, PoolGen);
	Ctx.Input = Input;
	uint64 JudgeEv = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::JudgmentFourStep, ParentEv, PoolIdx, PoolGen, true, JudgeEv, OutError, false, bIsNewRoot))
	{
		return false;
	}
	OutRootEventId = JudgeEv;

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

bool FHKBattleFlowKernel::TryPlayJudgmentDrawCard(int32 ActorSeat, int32 EntityCardId, const TArray<int32>& TargetSeats, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法使用判定摸牌");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || ActorSeat != TurnOwnerSeat || !IsSeatAlive(ActorSeat))
	{
		OutError = TEXT("仅当前存活回合归属席在出牌阶段可使用判定摸牌");
		return false;
	}
	if (TargetSeats.Num() > 1 || (TargetSeats.Num() == 1 && TargetSeats[0] != ActorSeat))
	{
		OutError = TEXT("判定摸牌仅允许以行动席自身为目标，零副作用拒绝");
		return false;
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityCardId);
	if (!Card || Card->Location.OwnerSeat != ActorSeat || Card->Location.Zone != EHeroKillCardZone::Hand
		|| Card->CardId != TEXT("CARD_DEMO_JUDGMENT_DRAW"))
	{
		OutError = TEXT("判定摸牌实体不存在、不在手牌或牌名不匹配，零副作用拒绝");
		return false;
	}
	int32 DrawCnt = 2;
	if (const FHKCardEffectParamOverride* Override = CardEffectParamsByCardId.Find(Card->CardId))
	{
		if (!Override->bEnabled)
		{
			OutError = TEXT("判定摸牌定义已禁用，写前零副作用拒绝");
			return false;
		}
		if (Override->DrawCount > 0) DrawCnt = Override->DrawCount;
	}

	if (!BeginFreshRootScope(FString::Printf(TEXT("PlayJudgmentDraw(Seat=%d,Card=%s)"), ActorSeat, *Card->CardId), {}, true, OutError, false))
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
	const uint64 UseEvId = MoveIn.EventId;
	const FString ReasonTag = Card->CardId;
	FHKCardMoveWriteResult MoveRes;
	if (!CommitCardMove(MoveTemp(MoveIn), true, MoveRes, OutError))
	{
		return false;
	}
	// B74：通过同根续点驱动支付子树、四步判定与摸牌子树，恢复结清后统一完成用牌实体唯一去向回收。
	JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::AfterPayment;
	PendingJudgmentDrawActorSeat = ActorSeat;
	PendingJudgmentDrawCount = DrawCnt;
	PendingJudgmentDrawUseEventId = UseEvId;
	PendingJudgmentDrawReasonTag = ReasonTag;
	OutRootEventId = CurrentRootEventId;
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}

EHKStepOutcome FHKBattleFlowKernel::StepJudgmentFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const uint64 FrameParentId = FrameStack[FrameIdx].ParentEventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FJudgmentContext* Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepJudgmentFrame"), TEXT("判定帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		FrameStack[FrameIdx].bHasChildResult = false;
		if (Ctx->bWaitingDiscardSubtree)
		{
			Ctx->bWaitingDiscardSubtree = false;
		}
	}
	// 翻牌移牌子树结清后，顺次派发 J04 翻牌监听窗（绝不与移牌子窗重叠压栈）。
	if (Ctx->bPendingJ04AfterFlip)
	{
		Ctx->bPendingJ04AfterFlip = false;
		const bool bUseRes = Ctx->bHasReservedJ04;
		Ctx->bHasReservedJ04 = false;
		FHKAtomicFactRecord J04Draft;
		J04Draft.BattleId = BattleId;
		J04Draft.RootEventId = CurrentRootEventId;
		J04Draft.ParentEventId = FrameParentId;
		J04Draft.EventId = FrameEventId;
		J04Draft.CommitSeq = NextCommitSeq++;
		J04Draft.FactId = NextFactId++;
		J04Draft.Moment = EHKAtomicMoment::J04;
		J04Draft.UnitKind = EHKUnitKind::PerEntity;
		J04Draft.UnitIndex = static_cast<uint64>(Ctx->FlippedEntityCardId);
		J04Draft.Participants.ActorSeat = Ctx->Input.JudgeSeat;
		J04Draft.Participants.AffectedSeat = Ctx->Input.JudgeSeat;
		J04Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
		J04Draft.Amount = Ctx->FlippedEntityCardId;
		J04Draft.ReasonTag = Ctx->Input.ReasonTag;
		FHKAtomicFactRecord J04Frozen;
		FString J04Err;
		if (!FHKAtomicFactBuilder::TryBuildBusinessFact(J04Draft, J04Frozen, J04Err)
			|| !PublishAndPushWindow({ J04Frozen }, FrameEventId, true, J04Err, bUseRes))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
		Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}

	// 改判原子移牌子树结清后，再顺次派发 J06 改判完成监听窗（绝不与移牌子窗重叠压栈）。
	if (Ctx->bPendingJ06AfterModify && !Ctx->bWaitingDiscardSubtree)
	{
		Ctx->bPendingJ06AfterModify = false;
		const bool bUseRes = Ctx->bHasReservedJ06;
		Ctx->bHasReservedJ06 = false;
		FHKAtomicFactRecord J06Draft;
		J06Draft.BattleId = BattleId;
		J06Draft.RootEventId = CurrentRootEventId;
		J06Draft.ParentEventId = FrameParentId;
		J06Draft.EventId = FrameEventId;
		J06Draft.CommitSeq = NextCommitSeq++;
		J06Draft.FactId = NextFactId++;
		J06Draft.Moment = EHKAtomicMoment::J06;
		J06Draft.UnitKind = EHKUnitKind::PerOpportunity;
		J06Draft.Participants.ActorSeat = Ctx->PendingJ06ActorSeat;
		J06Draft.Participants.AffectedSeat = Ctx->Input.JudgeSeat;
		J06Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
		J06Draft.Amount = Ctx->PendingJ06NewCardId;
		J06Draft.ReasonTag = Ctx->Input.ReasonTag;
		FHKAtomicFactRecord J06Frozen;
		FString J06Err;
		if (!FHKAtomicFactBuilder::TryBuildBusinessFact(J06Draft, J06Frozen, J06Err)
			|| !PublishAndPushWindow({ J06Frozen }, FrameEventId, true, J06Err, bUseRes))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
		Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}

	// Step 0: 翻前取消窗口（从判定席起逆时针询问，首位支付即停止后问，取消不翻牌、不改判）。
	if (FrameStack[FrameIdx].Step == 0U)
	{
		if (Ctx->Input.bAllowBeforeCancel)
		{
			while (Ctx->CancelCursorOffset < SeatCount)
			{
				const int32 CandSeat = GetSeatOffsetOrder(Ctx->Input.JudgeSeat, Ctx->CancelCursorOffset);
				++Ctx->CancelCursorOffset;
				if (IsSeatAlive(CandSeat) && GetProfile(CandSeat).bHasBeforeJudgeCancel)
				{
					Ctx->bWaitingDecision = true;
					Ctx->WaitingResponderSeat = CandSeat;
					OpenFlowRequest(FrameEventId, CandSeat, EHKFlowRequestKind::JudgeBeforeCancel, true, TEXT("JudgeBeforeCancel"), {});
					return EHKStepOutcome::WaitingInput;
				}
			}
		}
		if (Ctx->bCancelledBeforeFlip)
		{
			Ctx->FinalOutcome = EHKJudgmentOutcome::CancelledBeforeFlip;
			FrameStack[FrameIdx].Step = 6U;
			const int32 JudgeSeatVal = Ctx->Input.JudgeSeat;
			const FString ReasonVal = Ctx->Input.ReasonTag;
			FHKFactParticipants P; P.ActorSeat = JudgeSeatVal; P.AffectedSeat = JudgeSeatVal;
			FString IgnErr;
			if (!PublishSingleFact(EHKAtomicMoment::J03, EHKUnitKind::PerOpportunity, 0ULL, P, 0, ReasonVal, FrameParentId, FrameEventId, 0ULL, true, true, IgnErr))
			{
				return EHKStepOutcome::Faulted;
			}
			ExecutionLog.Add(FString::Printf(TEXT("JudgmentCancelledBeforeFlip:Seat=%d"), JudgeSeatVal));
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			return EHKStepOutcome::Progressed;
		}
		FrameStack[FrameIdx].Step = 1U;
	}

	// Step 1: 翻牌入结算区（牌堆双空 B112 不改判、不算失败，返回 NoCardB112）。
	if (FrameStack[FrameIdx].Step == 1U)
	{
		if (Zones.GetDrawPile().Num() == 0 && Zones.GetDiscardPile().Num() > 0 && Zones.AllowsDiscardRecycle())
		{
			FHKCardMoveWriteInput RecIn;
			RecIn.BattleId = BattleId; RecIn.RootEventId = CurrentRootEventId; RecIn.ParentEventId = FrameEventId; RecIn.EventId = NextEventId++;
			RecIn.BusinessBatchId = NextBatchId++; RecIn.CommitSeq = NextCommitSeq++;
			RecIn.ActorSeat = Ctx->Input.JudgeSeat; RecIn.TurnOwnerSeat = TurnOwnerSeat;
			RecIn.Reason = EHKCardMoveReason::RecycleShuffle; RecIn.ReasonTag = TEXT("JudgeRecycle");
			for (int32 DCard : Zones.GetDiscardPile())
			{
				FHeroKillCardMoveItem It;
				It.EntityCardId = DCard;
				It.FromLocation = FHeroKillCardLocation::MakeDiscardPile();
				It.ToLocation = FHeroKillCardLocation::MakeDrawPile();
				RecIn.BatchRequest.Items.Add(It);
			}
			FHKCardMoveWriteResult RecRes;
			FString RecErr;
			if (!CommitCardMove(MoveTemp(RecIn), true, RecRes, RecErr))
			{
				return EHKStepOutcome::Faulted;
			}
			if (!Zones.ShuffleDrawPile(Rng, RecErr))
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("JudgeRecycleShuffle"), RecErr);
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId))
			{
				return EHKStepOutcome::PushedChild;
			}
			Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
		if (Zones.GetDrawPile().Num() == 0)
		{
			Ctx->bNoCardAvailable = true;
			Ctx->FinalOutcome = EHKJudgmentOutcome::NoCardB112;
			FrameStack[FrameIdx].Step = 6U;
			const int32 JudgeSeatVal = Ctx->Input.JudgeSeat;
			FHKFactParticipants P; P.ActorSeat = JudgeSeatVal; P.AffectedSeat = JudgeSeatVal;
			FString IgnErr;
			if (!PublishSingleFact(EHKAtomicMoment::J07, EHKUnitKind::PerOpportunity, 0ULL, P, static_cast<int32>(EHKJudgmentOutcome::NoCardB112), TEXT("NoCardB112"), FrameParentId, FrameEventId, 0ULL, true, true, IgnErr))
			{
				return EHKStepOutcome::Faulted;
			}
			ExecutionLog.Add(FString::Printf(TEXT("JudgmentNoCardB112:Seat=%d"), JudgeSeatVal));
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			return EHKStepOutcome::Progressed;
		}

		const int32 TopCardId = Zones.GetDrawPile()[0];
		const int32 JudgeSeatVal = Ctx->Input.JudgeSeat;
		const FString ReasonVal = Ctx->Input.ReasonTag;
		// 写前联合预演 J04 监听窗预算：若 J04 有可执行监听且预算不足，在动摸牌堆前拦截封口，原牌留堆。
		FHKAtomicFactRecord J04Draft;
		J04Draft.BattleId = BattleId;
		J04Draft.RootEventId = CurrentRootEventId;
		J04Draft.ParentEventId = FrameParentId;
		J04Draft.EventId = FrameEventId;
		J04Draft.CommitSeq = NextCommitSeq;
		J04Draft.FactId = NextFactId;
		J04Draft.Moment = EHKAtomicMoment::J04;
		J04Draft.UnitKind = EHKUnitKind::PerEntity;
		J04Draft.UnitIndex = static_cast<uint64>(TopCardId);
		J04Draft.Participants.ActorSeat = JudgeSeatVal;
		J04Draft.Participants.AffectedSeat = JudgeSeatVal;
		J04Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
		J04Draft.Amount = TopCardId;
		J04Draft.ReasonTag = ReasonVal;
		FHKAtomicFactRecord J04Preview;
		FString Err;
		bool bJ04NeedsWin = false;
		if (FHKAtomicFactBuilder::TryBuildBusinessFact(J04Draft, J04Preview, Err))
		{
			bJ04NeedsWin = HasAnyExecutableListenerForProjections({ J04Preview });
		}
		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId;
		MoveIn.RootEventId = CurrentRootEventId;
		MoveIn.ParentEventId = FrameParentId;
		MoveIn.EventId = FrameEventId;
		MoveIn.BusinessBatchId = NextBatchId++;
		MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.ActorSeat = JudgeSeatVal;
		MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::UseCard;
		MoveIn.ReasonTag = TEXT("JudgmentFlip");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = TopCardId;
		Item.FromLocation = FHeroKillCardLocation::MakeDrawPile();
		Item.ToLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
		MoveIn.BatchRequest.Items.Add(Item);

		bool bFlipMoveNeedsWin = false;
		if (!PreviewCardMoveNeedsWindow(MoveIn, true, bFlipMoveNeedsWin, Err))
		{
			SealFault(EHKFaultCode::InternalWriteFailure, TEXT("JudgmentFlipPreview"), Err);
			return EHKStepOutcome::Faulted;
		}
		const int32 TotalJudgeFlipSlots = (bFlipMoveNeedsWin ? 1 : 0) + (bJ04NeedsWin ? 1 : 0);
		if (TotalJudgeFlipSlots > 0 && !TryReserveBudgetSlots(TotalJudgeFlipSlots, TEXT("JudgmentFlipJointPreReserve"), Err))
		{
			return EHKStepOutcome::Faulted;
		}

		// 压栈前先保存续点，避免 CommitCardMove 内部 PushFrame 扩容后读写旧栈元素引用。
		Ctx->FlippedEntityCardId = TopCardId;
		Ctx->bPendingJ04AfterFlip = true;
		Ctx->bHasReservedJ04 = bJ04NeedsWin;
		FrameStack[FrameIdx].Step = 2U;

		FHKCardMoveWriteResult Res;
		if (!CommitCardMove(MoveTemp(MoveIn), true, Res, Err, bFlipMoveNeedsWin))
		{
			if (bJ04NeedsWin)
			{
				ReleaseReservedBudgetSlots(1);
			}
			if (Outcome != EHKBattleOutcome::Faulted)
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("JudgmentFlip"), Err);
			}
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
		Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
		Ctx->bPendingJ04AfterFlip = false;
		Ctx->bHasReservedJ04 = false;
		{
			J04Draft.CommitSeq = NextCommitSeq++;
			J04Draft.FactId = NextFactId++;
			FHKAtomicFactRecord J04Frozen;
			if (!FHKAtomicFactBuilder::TryBuildBusinessFact(J04Draft, J04Frozen, Err)
				|| !PublishAndPushWindow({ J04Frozen }, FrameEventId, true, Err, bJ04NeedsWin))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
	}

	// Step 2: 逐人改判（从实际判定席起逆时针，每来源默认一次；旧牌立弃并先等弃牌子树结清，后席看最新牌）。
	if (FrameStack[FrameIdx].Step == 2U)
	{
		if (Ctx->Input.bAllowModify)
		{
			while (Ctx->ModifyCursorOffset < SeatCount)
			{
				const int32 CandSeat = GetSeatOffsetOrder(Ctx->Input.JudgeSeat, Ctx->ModifyCursorOffset);
				++Ctx->ModifyCursorOffset;
				if (IsSeatAlive(CandSeat) && GetProfile(CandSeat).bHasJudgeModify && !Ctx->ModifiedSeats.Contains(CandSeat))
				{
					Ctx->bWaitingDecision = true;
					Ctx->WaitingResponderSeat = CandSeat;
					FHKRequestOption InfoOpt;
					InfoOpt.OpaqueToken = NextOpaqueToken++;
					InfoOpt.bPublicCard = true;
					InfoOpt.PublicEntityCardId = Ctx->FlippedEntityCardId;
					InfoOpt.PublicLabel = FString::Printf(TEXT("CurrentJudgeCard=%d"), Ctx->FlippedEntityCardId);
					OpenFlowRequest(FrameEventId, CandSeat, EHKFlowRequestKind::JudgeModifyCard, true, TEXT("JudgeModify"), { InfoOpt });
					return EHKStepOutcome::WaitingInput;
				}
			}
		}
		FrameStack[FrameIdx].Step = 3U;
	}

	// Step 3: 按实际判定者有效花色求值 + 可选取牌窗口 + 最终牌唯一去向（已被取走不再弃置）。
	if (FrameStack[FrameIdx].Step == 3U)
	{
		const FHeroKillEntityCard* FinalCard = Zones.FindEntityCard(Ctx->FlippedEntityCardId);
		EHeroKillCardSuit FinalEffSuit = EHeroKillCardSuit::None;
		int32 FinalRankNum = 0;
		FString FinalCardIdStr;
		if (FinalCard)
		{
			FinalEffSuit = QueryEffectiveSuit(Ctx->Input.JudgeSeat, *FinalCard);
			FinalCard->Rank.TryGetValue(FinalRankNum);
			FinalCardIdStr = FinalCard->CardId;
			Ctx->bMatched = HKJudgmentFlowInternal::DoesCardMatchJudgeCondition(Ctx->Input, FinalEffSuit, FinalRankNum);
		}
		Ctx->FinalOutcome = Ctx->bMatched ? EHKJudgmentOutcome::Matched : EHKJudgmentOutcome::Unmatched;
		FrameStack[FrameIdx].Step = 4U;

		const int32 JudgeSeatVal = Ctx->Input.JudgeSeat;
		const int32 FlippedIdVal = Ctx->FlippedEntityCardId;
		const bool bMatchedVal = Ctx->bMatched;
		{
			FHKAtomicFactRecord Draft;
			Draft.BattleId = BattleId;
			Draft.RootEventId = CurrentRootEventId;
			Draft.ParentEventId = FrameParentId;
			Draft.EventId = FrameEventId;
			Draft.CommitSeq = NextCommitSeq++;
			Draft.FactId = NextFactId++;
			Draft.Moment = EHKAtomicMoment::J07;
			Draft.UnitKind = EHKUnitKind::PerOpportunity;
			Draft.Participants.ActorSeat = JudgeSeatVal;
			Draft.Participants.AffectedSeat = JudgeSeatVal;
			Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
			Draft.EntityCardIds = { FlippedIdVal };
			Draft.EffectiveCardId = FinalCardIdStr;
			Draft.Amount = static_cast<int32>(Ctx->FinalOutcome.GetValue());
			Draft.ReasonTag = FString::Printf(TEXT("%s|Card=%d|Suit=%d|Rank=%d|Outcome=%d"),
				*Ctx->Input.ReasonTag, FlippedIdVal, static_cast<int32>(FinalEffSuit), FinalRankNum, static_cast<int32>(Ctx->FinalOutcome.GetValue()));
			FHKAtomicFactRecord Frozen;
			FString JErr;
			if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, JErr)
				|| !PublishAndPushWindow({ Frozen }, FrameEventId, true, JErr))
			{
				return EHKStepOutcome::Faulted;
			}
		}

		ExecutionLog.Add(FString::Printf(TEXT("JudgmentEvaluated:Seat=%d:Card=%d:Matched=%d"),
			JudgeSeatVal, FlippedIdVal, bMatchedVal ? 1 : 0));

		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}

	// Step 4: 可选最终判定牌取牌窗口（先推进至 Step 5 再签发，确保接受或放弃后均仅此一次）。
	if (FrameStack[FrameIdx].Step == 4U)
	{
		FrameStack[FrameIdx].Step = 5U;
		if (Ctx->Input.bAllowTakeFinalCard && !Ctx->bFinalCardTaken && IsSeatAlive(Ctx->Input.TakeFinalCardSeat)
			&& Zones.GetSettlementCardsByEvent(FrameEventId).Contains(Ctx->FlippedEntityCardId))
		{
			Ctx->bWaitingDecision = true;
			Ctx->WaitingResponderSeat = Ctx->Input.TakeFinalCardSeat;
			OpenFlowRequest(FrameEventId, Ctx->Input.TakeFinalCardSeat, EHKFlowRequestKind::JudgeTakeCard, true, TEXT("JudgeTakeFinalCard"), {});
			return EHKStepOutcome::WaitingInput;
		}
	}
	if (FrameStack[FrameIdx].Step == 5U)
	{
		if (!FrameStack[FrameIdx].bExitCleaned)
		{
			FrameStack[FrameIdx].bExitCleaned = true;
			if (!Ctx->bFinalCardTaken)
			{
				FString IgnoredErr;
				if (!RecycleSettlementCardsForEvent(FrameEventId, Ctx->Input.JudgeSeat, IgnoredErr, true))
				{
					return EHKStepOutcome::Faulted;
				}
				if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
				if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
				if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
				Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
				if (!Ctx) return EHKStepOutcome::Faulted;
			}
		}
		FrameStack[FrameIdx].Step = 6U;
		{
			FHKFactParticipants P; P.ActorSeat = Ctx->Input.JudgeSeat; P.AffectedSeat = Ctx->Input.JudgeSeat;
			FString IgnErr;
			if (!PublishSingleFact(EHKAtomicMoment::J08, EHKUnitKind::PerOpportunity, 0ULL, P, Ctx->bFinalCardTaken ? 1 : 0, Ctx->Input.ReasonTag, FrameParentId, FrameEventId, 0ULL, true, true, IgnErr))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
	}
	if (FrameStack[FrameIdx].Step == 6U && Ctx->bMatched && Ctx->Input.DrawOnMatchCount > 0 && IsSeatAlive(Ctx->Input.JudgeSeat))
	{
		FrameStack[FrameIdx].Step = 7U;
		FHKDrawWriteInput DIn;
		DIn.BattleId = BattleId; DIn.RootEventId = CurrentRootEventId; DIn.ParentEventId = FrameEventId; DIn.EventId = NextEventId++;
		DIn.BusinessBatchId = NextBatchId++; DIn.CommitSeq = NextCommitSeq++;
		DIn.ActorSeat = Ctx->Input.JudgeSeat; DIn.BeneficiarySeat = Ctx->Input.JudgeSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
		DIn.RequestedCount = Ctx->Input.DrawOnMatchCount; DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = Ctx->Input.ReasonTag;
		FHKCardMoveWriteResult DRes; FString DErr;
		if (!CommitDrawCards(MoveTemp(DIn), true, DRes, DErr))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
	}
	if (!Ctx->FinalOutcome.IsSet())
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("JudgmentResult"), TEXT("判定缺少最终结果"));
		return EHKStepOutcome::Faulted;
	}
	// 子窗共用回执字段，只有本帧退出时才能交付最终结果。
	LastJudgmentOutcome = Ctx->FinalOutcome.GetValue();
	FrameStack[FrameIdx].ChildNumericValue = static_cast<int32>(LastJudgmentOutcome);
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleJudgmentDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("判定帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const uint64 FrameParentId = FrameStack[FrameIdx].ParentEventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FJudgmentContext* Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("判定帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::JudgeBeforeCancel)
	{
		if (Sub.bAccept && GetProfile(Sub.ResponderSeat).bBeforeJudgeCancelRequiresCard)
		{
			// B183~185：翻前取消须支付本人 1 张手牌或装备牌，经唯一写点派发完整失装备/空手子树，失败保持原请求。
			const FHeroKillEntityCard* CostCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
			if (!CostCard || CostCard->Location.OwnerSeat != Sub.ResponderSeat
				|| (CostCard->Location.Zone != EHeroKillCardZone::Hand && CostCard->Location.Zone != EHeroKillCardZone::Equipment))
			{
				OutError = TEXT("翻前取消必须支付应答席 1 张合法手牌或装备牌费用，保留原请求");
				return false;
			}
			FHKCardMoveWriteInput CostIn;
			CostIn.BattleId = BattleId; CostIn.RootEventId = CurrentRootEventId; CostIn.ParentEventId = FrameEventId; CostIn.EventId = NextEventId++;
			CostIn.BusinessBatchId = NextBatchId++; CostIn.CommitSeq = NextCommitSeq++;
			CostIn.ActorSeat = Sub.ResponderSeat; CostIn.TurnOwnerSeat = TurnOwnerSeat;
			CostIn.Reason = EHKCardMoveReason::CostPayment; CostIn.ReasonTag = TEXT("JudgeBeforeCancelCost");
			FHeroKillCardMoveItem It; It.EntityCardId = CostCard->EntityCardId; It.FromLocation = CostCard->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			CostIn.BatchRequest.Items.Add(It);
			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(CostIn), true, Res, OutError))
			{
				return false;
			}
			Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		if (Sub.bAccept)
		{
			Ctx->bCancelledBeforeFlip = true;
			Ctx->CancelCursorOffset = SeatCount;
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::JudgeModifyCard)
	{
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			return true;
		}

		const FHeroKillEntityCard* NewCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
		if (!NewCard || (NewCard->Location.Zone != EHeroKillCardZone::Hand && NewCard->Location.Zone != EHeroKillCardZone::Equipment)
			|| NewCard->Location.OwnerSeat != Sub.ResponderSeat)
		{
			OutError = TEXT("改判牌不在应答席手牌或装备区中");
			return false;
		}

		const int32 OldCardId = Ctx->FlippedEntityCardId;
		const int32 NewCardId = NewCard->EntityCardId;
		FHKCardMoveWriteInput SwapIn;
		SwapIn.BattleId = BattleId;
		SwapIn.RootEventId = CurrentRootEventId;
		SwapIn.ParentEventId = FrameEventId;
		SwapIn.EventId = NextEventId++;
		SwapIn.BusinessBatchId = NextBatchId++;
		SwapIn.CommitSeq = NextCommitSeq++;
		SwapIn.ActorSeat = Sub.ResponderSeat;
		SwapIn.TurnOwnerSeat = TurnOwnerSeat;
		SwapIn.Reason = EHKCardMoveReason::RespondCard;
		SwapIn.ReasonTag = TEXT("JudgeModifyAtomicSwap");
		FHeroKillCardMoveItem PutItem;
		PutItem.EntityCardId = NewCardId;
		PutItem.FromLocation = NewCard->Location;
		PutItem.ToLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
		SwapIn.BatchRequest.Items.Add(PutItem);
		FHeroKillCardMoveItem OldItem;
		OldItem.EntityCardId = OldCardId;
		OldItem.FromLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
		OldItem.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		SwapIn.BatchRequest.Items.Add(OldItem);

		bool bSwapNeedsWin = false;
		if (!PreviewCardMoveNeedsWindow(SwapIn, true, bSwapNeedsWin, OutError))
		{
			return false;
		}
		FHKAtomicFactRecord J06Draft;
		J06Draft.BattleId = BattleId; J06Draft.RootEventId = CurrentRootEventId; J06Draft.ParentEventId = FrameParentId;
		J06Draft.EventId = FrameEventId; J06Draft.CommitSeq = NextCommitSeq; J06Draft.FactId = NextFactId;
		J06Draft.Moment = EHKAtomicMoment::J06; J06Draft.UnitKind = EHKUnitKind::PerOpportunity;
		J06Draft.Participants.ActorSeat = Sub.ResponderSeat; J06Draft.Participants.AffectedSeat = Ctx->Input.JudgeSeat; J06Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
		J06Draft.Amount = NewCardId; J06Draft.ReasonTag = Ctx->Input.ReasonTag;
		FHKAtomicFactRecord J06Preview;
		bool bJ06NeedsWin = false;
		if (FHKAtomicFactBuilder::TryBuildBusinessFact(J06Draft, J06Preview, OutError))
		{
			bJ06NeedsWin = HasAnyExecutableListenerForProjections({ J06Preview });
		}
		const int32 TotalModifySlots = (bSwapNeedsWin ? 1 : 0) + (bJ06NeedsWin ? 1 : 0);
		if (TotalModifySlots > 0 && !TryReserveBudgetSlots(TotalModifySlots, TEXT("JudgeModifyJointPreReserve"), OutError))
		{
			return false;
		}
		FHKCardMoveWriteResult SwapRes;
		if (!CommitCardMove(MoveTemp(SwapIn), true, SwapRes, OutError, bSwapNeedsWin))
		{
			if (bJ06NeedsWin)
			{
				ReleaseReservedBudgetSlots(1);
			}
			return false;
		}
		Ctx = JudgmentPool.Find(PoolIdx, PoolGen);
		if (!Ctx) return false;

		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->ModifiedSeats.Add(Sub.ResponderSeat);
		Ctx->FlippedEntityCardId = NewCardId;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			Ctx->bWaitingDiscardSubtree = true;
		}
		Ctx->bPendingJ06AfterModify = true;
		Ctx->PendingJ06ActorSeat = Sub.ResponderSeat;
		Ctx->PendingJ06NewCardId = NewCardId;
		Ctx->bHasReservedJ06 = bJ06NeedsWin;
		ExecutionLog.Add(FString::Printf(TEXT("JudgeModified:Seat=%d:Old=%d:New=%d"), Sub.ResponderSeat, OldCardId, NewCardId));
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::JudgeTakeCard)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		if (Sub.bAccept)
		{
			const int32 FlippedIdVal = Ctx->FlippedEntityCardId;
			Ctx->bFinalCardTaken = true;
			FHKCardMoveWriteInput TakeIn;
			TakeIn.BattleId = BattleId;
			TakeIn.RootEventId = CurrentRootEventId;
			TakeIn.ParentEventId = FrameEventId;
			TakeIn.EventId = NextEventId++;
			TakeIn.BusinessBatchId = NextBatchId++;
			TakeIn.CommitSeq = NextCommitSeq++;
			TakeIn.ActorSeat = Sub.ResponderSeat;
			TakeIn.TurnOwnerSeat = TurnOwnerSeat;
			TakeIn.Reason = EHKCardMoveReason::JudgmentTake;
			TakeIn.ReasonTag = TEXT("JudgeTakeFinal");
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = FlippedIdVal;
			Item.FromLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
			Item.ToLocation = FHeroKillCardLocation::MakeHand(Sub.ResponderSeat);
			TakeIn.BatchRequest.Items.Add(Item);
			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(TakeIn), true, Res, OutError))
			{
				return false;
			}
		}
		return true;
	}

	OutError = TEXT("判定帧未识别的请求种类");
	return false;
}
