// 版权与工程归属：HeroKill
// 职责：实现 Step M4 延时锦囊生命周期（同名禁重放置、判定阶段后放先判、先无懈后判定、天香留置与手捧雷绕场防死循环）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::TryPlaceDelayedTrick(int32 ActorSeat, int32 TargetSeat, int32 EntityCardId, const FString& EffectiveCardId, bool bIsThunder, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(TargetSeat))
	{
		OutError = TEXT("对局未开始或目标席非法");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (EffectiveCardId.IsEmpty())
	{
		OutError = TEXT("延时锦囊必须提供生效牌名");
		return false;
	}
	// 按生效牌名禁重（实体与同名转化延时统一禁重）。
	for (int32 ExistingId : Zones.GetJudgmentCards(TargetSeat))
	{
		if (const FHKDelayedCardBinding* Bind = DelayedBindings.Find(ExistingId))
		{
			if (Bind->bActive && Bind->EffectiveCardId.Equals(EffectiveCardId, ESearchCase::CaseSensitive))
			{
				OutError = TEXT("目标判定区已存在同名生效延时锦囊，禁止重复放置");
				return false;
			}
		}
	}

	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityCardId);
	if (!Card)
	{
		OutError = TEXT("延时实体牌不存在");
		return false;
	}

	if (!BeginFreshRootScope(FString::Printf(TEXT("PlaceDelayed(Actor=%d,Target=%d,Card=%s)"), ActorSeat, TargetSeat, *EffectiveCardId), {}, true, OutError, false))
	{
		return false;
	}

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = 0ULL;
	MoveIn.EventId = CurrentRootEventId;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard;
	MoveIn.ReasonTag = TEXT("PlaceDelayedTrick");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeJudgment(TargetSeat);
	MoveIn.BatchRequest.Items.Add(Item);

	FHKCardMoveWriteResult Res;
	if (!CommitCardMove(MoveTemp(MoveIn), false, Res, OutError))
	{
		return false;
	}

	FHKDelayedCardBinding Binding;
	Binding.EntityCardId = EntityCardId;
	Binding.OwnerSeat = TargetSeat;
	Binding.EffectiveCardId = EffectiveCardId;
	Binding.bActive = true;
	DelayedBindings.Add(EntityCardId, Binding);
	DelayedIsThunderByEntityId.Add(EntityCardId, bIsThunder);
	return true;
}

bool FHKBattleFlowKernel::TryBeginDelayedJudgmentPhase(int32 OwnerSeat, uint64& OutRootEventId, FString& OutError)
{
	return BeginDelayedJudgmentPhaseInternal(OwnerSeat, false, OutRootEventId, OutError);
}

bool FHKBattleFlowKernel::BeginDelayedJudgmentPhaseInternal(int32 OwnerSeat, bool bInternalCall, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(OwnerSeat))
	{
		OutError = TEXT("无法启动判定阶段延时结算");
		return false;
	}
	if (!bInternalCall && IsExternalMutationBlocked(OutError))
	{
		return false;
	}

	const bool bIsNewRoot = !bInternalCall;
	const uint64 ParentEv = bIsNewRoot ? 0ULL : ((FrameStack.Num() > 0) ? FrameStack.Last().EventId : CurrentRootEventId);
	if (bIsNewRoot)
	{
		if (!BeginFreshRootScope(FString::Printf(TEXT("DelayedJudgmentPhase(Seat=%d)"), OwnerSeat), {}, false, OutError, false))
		{
			return false;
		}
	}

	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FDelayedSettleContext& Ctx = DelayedPool.Acquire(PoolIdx, PoolGen);
	Ctx.OwnerSeat = OwnerSeat;
	uint64 EvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::DelayedSettle, ParentEv, PoolIdx, PoolGen, true, EvId, OutError, false, bIsNewRoot))
	{
		return false;
	}
	OutRootEventId = EvId;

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

EHKStepOutcome FHKBattleFlowKernel::StepDelayedSettleFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FDelayedSettleContext* Ctx = DelayedPool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepDelayedSettleFrame"), TEXT("延时结算帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}

	if (FrameStack[FrameIdx].bHasChildResult)
	{
		const int32 Val = FrameStack[FrameIdx].ChildNumericValue;
		FrameStack[FrameIdx].bHasChildResult = false;

		if (Ctx->bWaitingNullify)
		{
			Ctx->bWaitingNullify = false;
			Ctx->bCurrentNegated = (Val != 0);
			if (Ctx->bCurrentNegated)
			{
				Ctx->ProcessedEntityIds.Add(Ctx->CurrentDelayedEntityId);
				if (Ctx->bCurrentIsThunder)
				{
					int32 PassSeat = INDEX_NONE;
					for (int32 Off = 1; Off <= SeatCount; ++Off)
					{
						const int32 Cand = GetSeatOffsetOrder(Ctx->OwnerSeat, Off);
						if (!IsSeatAlive(Cand)) continue;
						bool bHasSame = false;
						for (int32 DId : Zones.GetJudgmentCards(Cand))
						{
							if (DId != Ctx->CurrentDelayedEntityId && DelayedBindings.Contains(DId)
								&& DelayedBindings[DId].EffectiveCardId == Ctx->CurrentEffectiveCardId)
							{
								bHasSame = true;
								break;
							}
						}
						if (!bHasSame)
						{
							PassSeat = Cand;
							break;
						}
					}
					FString IgnoredErr;
					if (PassSeat != INDEX_NONE && PassSeat != Ctx->OwnerSeat)
					{
						FHKCardMoveWriteInput MoveIn;
						MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
						MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
						MoveIn.ActorSeat = Ctx->OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
						MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = TEXT("ThunderPass");
						FHeroKillCardMoveItem It; It.EntityCardId = Ctx->CurrentDelayedEntityId;
						It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx->OwnerSeat);
						It.ToLocation = FHeroKillCardLocation::MakeJudgment(PassSeat);
						MoveIn.BatchRequest.Items.Add(It);
						FHKCardMoveWriteResult Res;
						CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
						DelayedBindings[Ctx->CurrentDelayedEntityId].OwnerSeat = PassSeat;
					}
					else if (PassSeat == INDEX_NONE)
					{
						FHKCardMoveWriteInput MoveIn;
						MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
						MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
						MoveIn.ActorSeat = Ctx->OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
						MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("ThunderDiscardNoTarget");
						FHeroKillCardMoveItem It; It.EntityCardId = Ctx->CurrentDelayedEntityId;
						It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx->OwnerSeat);
						It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
						MoveIn.BatchRequest.Items.Add(It);
						FHKCardMoveWriteResult Res;
						CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
						DelayedBindings.Remove(Ctx->CurrentDelayedEntityId);
					}
				}
				else
				{
					FString IgnoredErr;
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx->OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("DelayedNegatedDiscard");
					FHeroKillCardMoveItem It; It.EntityCardId = Ctx->CurrentDelayedEntityId;
					It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx->OwnerSeat);
					It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
					DelayedBindings.Remove(Ctx->CurrentDelayedEntityId);
				}
				Ctx->CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;
			}
			else
			{
				FHKJudgmentInput JIn;
				JIn.JudgeSeat = Ctx->OwnerSeat;
				JIn.ReasonTag = Ctx->CurrentEffectiveCardId;
				JIn.bIsDelayedTrick = true;
				JIn.DelayedEntityCardId = Ctx->CurrentDelayedEntityId;
				JIn.ParentEventId = FrameEventId;
				if (Ctx->bCurrentIsThunder)
				{
					JIn.RequiredSuit = EHeroKillCardSuit::Spade;
					JIn.MinRank = 2;
					JIn.MaxRank = 9;
				}
				else
				{
					JIn.RequiredSuit = EHeroKillCardSuit::Heart;
				}
				Ctx->bWaitingJudge = true;
				uint64 JEv = 0ULL;
				FString Err;
				if (!BeginJudgmentInternal(JIn, true, JEv, Err))
				{
					return EHKStepOutcome::Faulted;
				}
				return EHKStepOutcome::PushedChild;
			}
		}
		else if (Ctx->bWaitingJudge)
		{
			Ctx->bWaitingJudge = false;
			Ctx->ProcessedEntityIds.Add(Ctx->CurrentDelayedEntityId);
			const int32 JudgeCode = Val;

			if (JudgeCode == 2)
			{
				ExecutionLog.Add(FString::Printf(TEXT("DelayedKeptInZoneByCancel:Card=%d"), Ctx->CurrentDelayedEntityId));
				Ctx->CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;
			}
			else if (Ctx->bCurrentIsThunder && JudgeCode == 1)
			{
				const int32 DelayedIdVal = Ctx->CurrentDelayedEntityId;
				const int32 OwnerSeatVal = Ctx->OwnerSeat;
				Ctx->bWaitingThunderDamage = true;
				Ctx->CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;

				FString IgnoredErr;
				FHKCardMoveWriteInput MoveIn;
				MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
				MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
				MoveIn.ActorSeat = OwnerSeatVal; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
				MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("ThunderExplodeDiscard");
				FHeroKillCardMoveItem It; It.EntityCardId = DelayedIdVal;
				It.FromLocation = FHeroKillCardLocation::MakeJudgment(OwnerSeatVal);
				It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				MoveIn.BatchRequest.Items.Add(It);
				FHKCardMoveWriteResult Res;
				CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
				DelayedBindings.Remove(DelayedIdVal);

				FHKDamageInput Dmg;
				Dmg.bExplicitSourceless = true;
				Dmg.TargetSeat = OwnerSeatVal;
				Dmg.Category = EHKDamageCategory::DelayedThunder;
				Dmg.BaseAmount = 3;
				Dmg.ParentEventId = FrameEventId;
				uint64 DmgEv = 0ULL;
				if (!BeginDamageInternal(Dmg, true, DmgEv, IgnoredErr))
				{
					return EHKStepOutcome::Faulted;
				}
				return EHKStepOutcome::PushedChild;
			}
			else if (Ctx->bCurrentIsThunder)
			{
				int32 PassSeat = INDEX_NONE;
				for (int32 Off = 1; Off <= SeatCount; ++Off)
				{
					const int32 Cand = GetSeatOffsetOrder(Ctx->OwnerSeat, Off);
					if (!IsSeatAlive(Cand)) continue;
					bool bBlocked = false;
					for (int32 DId : Zones.GetJudgmentCards(Cand))
					{
						if (DId != Ctx->CurrentDelayedEntityId && DelayedBindings.Contains(DId)
							&& DelayedBindings[DId].EffectiveCardId == Ctx->CurrentEffectiveCardId)
						{
							bBlocked = true;
							break;
						}
					}
					if (!bBlocked)
					{
						PassSeat = Cand;
						break;
					}
				}
				FString IgnoredErr;
				if (PassSeat != INDEX_NONE && PassSeat != Ctx->OwnerSeat)
				{
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx->OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = TEXT("ThunderPassNext");
					FHeroKillCardMoveItem It; It.EntityCardId = Ctx->CurrentDelayedEntityId;
					It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx->OwnerSeat);
					It.ToLocation = FHeroKillCardLocation::MakeJudgment(PassSeat);
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
					DelayedBindings[Ctx->CurrentDelayedEntityId].OwnerSeat = PassSeat;
				}
				else if (PassSeat == INDEX_NONE)
				{
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx->OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("ThunderDiscardImmune");
					FHeroKillCardMoveItem It; It.EntityCardId = Ctx->CurrentDelayedEntityId;
					It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx->OwnerSeat);
					It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
					DelayedBindings.Remove(Ctx->CurrentDelayedEntityId);
				}
				else
				{
					ExecutionLog.Add(FString::Printf(TEXT("ThunderStayedSelfNoLoop:Card=%d"), Ctx->CurrentDelayedEntityId));
				}
				Ctx->CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;
			}
			else
			{
				FString IgnoredErr;
				FHKCardMoveWriteInput MoveIn;
				MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
				MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
				MoveIn.ActorSeat = Ctx->OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
				MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("DelayedFinishDiscard");
				FHeroKillCardMoveItem It; It.EntityCardId = Ctx->CurrentDelayedEntityId;
				It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx->OwnerSeat);
				It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				MoveIn.BatchRequest.Items.Add(It);
				FHKCardMoveWriteResult Res;
				CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
				DelayedBindings.Remove(Ctx->CurrentDelayedEntityId);
				Ctx->CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;
			}
		}
		else if (Ctx->bWaitingThunderDamage)
		{
			Ctx->bWaitingThunderDamage = false;
		}
	}

	// 后放先判：从判定区尾部向前寻找第一张本阶段尚未处理的延时牌。
	if (!IsSeatAlive(Ctx->OwnerSeat))
	{
		return EHKStepOutcome::Completed;
	}
	const TArray<int32> DelayedList = Zones.GetJudgmentCards(Ctx->OwnerSeat);
	for (int32 i = DelayedList.Num() - 1; i >= 0; --i)
	{
		const int32 CardId = DelayedList[i];
		if (Ctx->ProcessedEntityIds.Contains(CardId))
		{
			continue;
		}
		Ctx->CurrentDelayedEntityId = CardId;
		Ctx->CurrentEffectiveCardId = DelayedBindings.Contains(CardId) ? DelayedBindings[CardId].EffectiveCardId : TEXT("DELAYED_UNKNOWN");
		Ctx->bCurrentIsThunder = DelayedIsThunderByEntityId.Contains(CardId) ? DelayedIsThunderByEntityId[CardId] : false;
		Ctx->bWaitingNullify = true;
		const int32 OwnerSeatVal = Ctx->OwnerSeat;
		const FString EffCardVal = Ctx->CurrentEffectiveCardId;
		ExecutionLog.Add(FString::Printf(TEXT("DelayedStartLIFO:Card=%d:Name=%s"), CardId, *EffCardVal));

		int32 NIdx = INDEX_NONE;
		uint32 NGen = 0U;
		FNullifyContext& NCtx = NullifyPool.Acquire(NIdx, NGen);
		NCtx.OriginActorSeat = OwnerSeatVal;
		NCtx.TargetSeat = OwnerSeatVal;
		NCtx.TargetCardId = EffCardVal;
		uint64 NEv = 0ULL;
		FString Err;
		if (!PushFrame(EHKFlowFrameKind::NullifyChain, FrameEventId, NIdx, NGen, true, NEv, Err))
		{
			return EHKStepOutcome::Faulted;
		}
		return EHKStepOutcome::PushedChild;
	}

	return EHKStepOutcome::Completed;
}
