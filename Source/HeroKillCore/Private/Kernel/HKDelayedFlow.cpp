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

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = 0ULL;
	MoveIn.EventId = NextEventId++;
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
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(OwnerSeat))
	{
		OutError = TEXT("无法启动判定阶段延时结算");
		return false;
	}

	// 阶段生命周期内部调用判定阶段延时结算时复用当前阶段根与预算，不重置诊断也不递归调用 Advance。
	const bool bIsNewRoot = (FrameStack.Num() == 0 && !bInTurnLifecycleRoot);
	const uint64 ParentEv = (FrameStack.Num() > 0) ? FrameStack.Last().EventId : (bInTurnLifecycleRoot ? CurrentRootEventId : 0ULL);
	if (bIsNewRoot)
	{
		ResetDiagnosticAndCommand(FString::Printf(TEXT("DelayedJudgmentPhase(Seat=%d)"), OwnerSeat), {});
	}

	FDelayedSettleContext Ctx;
	Ctx.bActive = true;
	Ctx.OwnerSeat = OwnerSeat;
	const int32 PoolIdx = DelayedPool.Add(MoveTemp(Ctx));
	uint64 EvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::DelayedSettle, ParentEv, PoolIdx, true, EvId, OutError))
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

EHKStepOutcome FHKBattleFlowKernel::StepDelayedSettleFrame(FFlowFrame& Frame)
{
	FDelayedSettleContext& Ctx = DelayedPool[Frame.PoolIndex];

	if (Frame.bHasChildResult)
	{
		const int32 Val = Frame.ChildNumericValue;
		Frame.bHasChildResult = false;

		if (Ctx.bWaitingNullify)
		{
			Ctx.bWaitingNullify = false;
			Ctx.bCurrentNegated = (Val != 0);
			if (Ctx.bCurrentNegated)
			{
				// 被无懈抵消：手捧雷尝试传给下家，其他延时直接弃置。
				Ctx.ProcessedEntityIds.Add(Ctx.CurrentDelayedEntityId);
				if (Ctx.bCurrentIsThunder)
				{
					// 查找下一个无同名延时的合法存活席
					int32 PassSeat = INDEX_NONE;
					for (int32 Off = 1; Off <= SeatCount; ++Off)
					{
						const int32 Cand = GetSeatOffsetOrder(Ctx.OwnerSeat, Off);
						if (!IsSeatAlive(Cand)) continue;
						bool bHasSame = false;
						for (int32 DId : Zones.GetJudgmentCards(Cand))
						{
							if (DId != Ctx.CurrentDelayedEntityId && DelayedBindings.Contains(DId)
								&& DelayedBindings[DId].EffectiveCardId == Ctx.CurrentEffectiveCardId)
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
					if (PassSeat != INDEX_NONE && PassSeat != Ctx.OwnerSeat)
					{
						FHKCardMoveWriteInput MoveIn;
						MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
						MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
						MoveIn.ActorSeat = Ctx.OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
						MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = TEXT("ThunderPass");
						FHeroKillCardMoveItem It; It.EntityCardId = Ctx.CurrentDelayedEntityId;
						It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx.OwnerSeat);
						It.ToLocation = FHeroKillCardLocation::MakeJudgment(PassSeat);
						MoveIn.BatchRequest.Items.Add(It);
						FHKCardMoveWriteResult Res;
						CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
						DelayedBindings[Ctx.CurrentDelayedEntityId].OwnerSeat = PassSeat;
					}
					else if (PassSeat == INDEX_NONE)
					{
						// 自身亦免疫/无处可传则弃置
						FHKCardMoveWriteInput MoveIn;
						MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
						MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
						MoveIn.ActorSeat = Ctx.OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
						MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("ThunderDiscardNoTarget");
						FHeroKillCardMoveItem It; It.EntityCardId = Ctx.CurrentDelayedEntityId;
						It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx.OwnerSeat);
						It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
						MoveIn.BatchRequest.Items.Add(It);
						FHKCardMoveWriteResult Res;
						CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
						DelayedBindings.Remove(Ctx.CurrentDelayedEntityId);
					}
					// 若 PassSeat == Ctx.OwnerSeat：留回自身，但因已记入 ProcessedEntityIds 本阶段绝不重判！
				}
				else
				{
					FString IgnoredErr;
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx.OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("DelayedNegatedDiscard");
					FHeroKillCardMoveItem It; It.EntityCardId = Ctx.CurrentDelayedEntityId;
					It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx.OwnerSeat);
					It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
					DelayedBindings.Remove(Ctx.CurrentDelayedEntityId);
				}
				Ctx.CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;
			}
			else
			{
				// 未被无懈：进入四步判定
				FHKJudgmentInput JIn;
				JIn.JudgeSeat = Ctx.OwnerSeat;
				JIn.ReasonTag = Ctx.CurrentEffectiveCardId;
				JIn.bIsDelayedTrick = true;
				JIn.DelayedEntityCardId = Ctx.CurrentDelayedEntityId;
				JIn.ParentEventId = Frame.EventId;
				if (Ctx.bCurrentIsThunder)
				{
					JIn.RequiredSuit = EHeroKillCardSuit::Spade;
					JIn.MinRank = 2;
					JIn.MaxRank = 9;
				}
				else
				{
					JIn.RequiredSuit = EHeroKillCardSuit::Heart; // 画地：非红桃中招，测试按 Suit 匹配
				}
				uint64 JEv = 0ULL;
				FString Err;
				if (!TryBeginJudgment(JIn, JEv, Err))
				{
					return EHKStepOutcome::Faulted;
				}
				Ctx.bWaitingJudge = true;
				return EHKStepOutcome::PushedChild;
			}
		}
		else if (Ctx.bWaitingJudge)
		{
			Ctx.bWaitingJudge = false;
			Ctx.ProcessedEntityIds.Add(Ctx.CurrentDelayedEntityId);
			const int32 JudgeCode = Val; // 1=Matched, 0=Unmatched, 2=CancelledBeforeFlip, 3=NoCardB112

			if (JudgeCode == 2)
			{
				// 翻前取消（天香）：延时牌原位留置，不弃置不传递。
				ExecutionLog.Add(FString::Printf(TEXT("DelayedKeptInZoneByCancel:Card=%d"), Ctx.CurrentDelayedEntityId));
				Ctx.CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;
			}
			else if (Ctx.bCurrentIsThunder && JudgeCode == 1)
			{
				// 手捧雷命中：先弃置延时牌，再造成 3 点无源雷伤。
				FString IgnoredErr;
				FHKCardMoveWriteInput MoveIn;
				MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
				MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
				MoveIn.ActorSeat = Ctx.OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
				MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("ThunderExplodeDiscard");
				FHeroKillCardMoveItem It; It.EntityCardId = Ctx.CurrentDelayedEntityId;
				It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx.OwnerSeat);
				It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				MoveIn.BatchRequest.Items.Add(It);
				FHKCardMoveWriteResult Res;
				CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
				DelayedBindings.Remove(Ctx.CurrentDelayedEntityId);

				FHKDamageInput Dmg;
				Dmg.bExplicitSourceless = true;
				Dmg.TargetSeat = Ctx.OwnerSeat;
				Dmg.Category = EHKDamageCategory::DelayedThunder;
				Dmg.BaseAmount = 3;
				Dmg.ParentEventId = Frame.EventId;
				uint64 DmgEv = 0ULL;
				if (!TryBeginDamage(Dmg, DmgEv, IgnoredErr))
				{
					return EHKStepOutcome::Faulted;
				}
				Ctx.bWaitingThunderDamage = true;
				Ctx.CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;
				return EHKStepOutcome::PushedChild;
			}
			else if (Ctx.bCurrentIsThunder)
			{
				// 未炸（含 B112 无牌可判）：尝试传递给下家；若绕场仅自身合法则留回且本阶段不重判，若自身亦免疫则弃置。
				int32 PassSeat = INDEX_NONE;
				for (int32 Off = 1; Off <= SeatCount; ++Off)
				{
					const int32 Cand = GetSeatOffsetOrder(Ctx.OwnerSeat, Off);
					if (!IsSeatAlive(Cand)) continue;
					bool bBlocked = false;
					for (int32 DId : Zones.GetJudgmentCards(Cand))
					{
						if (DId != Ctx.CurrentDelayedEntityId && DelayedBindings.Contains(DId)
							&& DelayedBindings[DId].EffectiveCardId == Ctx.CurrentEffectiveCardId)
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
				if (PassSeat != INDEX_NONE && PassSeat != Ctx.OwnerSeat)
				{
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx.OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = TEXT("ThunderPassNext");
					FHeroKillCardMoveItem It; It.EntityCardId = Ctx.CurrentDelayedEntityId;
					It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx.OwnerSeat);
					It.ToLocation = FHeroKillCardLocation::MakeJudgment(PassSeat);
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
					DelayedBindings[Ctx.CurrentDelayedEntityId].OwnerSeat = PassSeat;
				}
				else if (PassSeat == INDEX_NONE)
				{
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx.OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("ThunderDiscardImmune");
					FHeroKillCardMoveItem It; It.EntityCardId = Ctx.CurrentDelayedEntityId;
					It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx.OwnerSeat);
					It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
					DelayedBindings.Remove(Ctx.CurrentDelayedEntityId);
				}
				else
				{
					ExecutionLog.Add(FString::Printf(TEXT("ThunderStayedSelfNoLoop:Card=%d"), Ctx.CurrentDelayedEntityId));
				}
				Ctx.CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;
			}
			else
			{
				// 非传递型延时牌：判定结束后弃置
				FString IgnoredErr;
				FHKCardMoveWriteInput MoveIn;
				MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = Frame.EventId; MoveIn.EventId = NextEventId++;
				MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
				MoveIn.ActorSeat = Ctx.OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
				MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("DelayedFinishDiscard");
				FHeroKillCardMoveItem It; It.EntityCardId = Ctx.CurrentDelayedEntityId;
				It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx.OwnerSeat);
				It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				MoveIn.BatchRequest.Items.Add(It);
				FHKCardMoveWriteResult Res;
				CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr);
				DelayedBindings.Remove(Ctx.CurrentDelayedEntityId);
				Ctx.CurrentDelayedEntityId = FHeroKillEntityCard::InvalidEntityCardId;
			}
		}
		else if (Ctx.bWaitingThunderDamage)
		{
			Ctx.bWaitingThunderDamage = false;
		}
	}

	// 后放先判：从判定区尾部向前寻找第一张本阶段尚未处理的延时牌。
	if (!IsSeatAlive(Ctx.OwnerSeat))
	{
		return EHKStepOutcome::Completed;
	}
	const TArray<int32> DelayedList = Zones.GetJudgmentCards(Ctx.OwnerSeat);
	for (int32 i = DelayedList.Num() - 1; i >= 0; --i)
	{
		const int32 CardId = DelayedList[i];
		if (Ctx.ProcessedEntityIds.Contains(CardId))
		{
			continue;
		}
		Ctx.CurrentDelayedEntityId = CardId;
		Ctx.CurrentEffectiveCardId = DelayedBindings.Contains(CardId) ? DelayedBindings[CardId].EffectiveCardId : TEXT("DELAYED_UNKNOWN");
		Ctx.bCurrentIsThunder = DelayedIsThunderByEntityId.Contains(CardId) ? DelayedIsThunderByEntityId[CardId] : false;
		ExecutionLog.Add(FString::Printf(TEXT("DelayedStartLIFO:Card=%d:Name=%s"), CardId, *Ctx.CurrentEffectiveCardId));

		// 先走无懈反制链
		FNullifyContext NCtx;
		NCtx.bActive = true;
		NCtx.OriginActorSeat = Ctx.OwnerSeat;
		NCtx.TargetSeat = Ctx.OwnerSeat;
		NCtx.TargetCardId = Ctx.CurrentEffectiveCardId;
		const int32 NIdx = NullifyPool.Add(MoveTemp(NCtx));
		uint64 NEv = 0ULL;
		FString Err;
		if (!PushFrame(EHKFlowFrameKind::NullifyChain, Frame.EventId, NIdx, true, NEv, Err))
		{
			return EHKStepOutcome::Faulted;
		}
		Ctx.bWaitingNullify = true;
		return EHKStepOutcome::PushedChild;
	}

	return EHKStepOutcome::Completed;
}
