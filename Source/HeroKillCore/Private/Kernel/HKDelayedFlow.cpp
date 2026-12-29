// 版权与工程归属：HeroKill
// 职责：实现 Step M4 延时锦囊生命周期（同名禁重放置、判定阶段后放先判、先无懈后判定、天香留置与手捧雷绕场防死循环）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

#if WITH_DEV_AUTOMATION_TESTS
void FHKBattleFlowKernel::TestOnly_SetFailBeforeDelayedDraw(bool bEnable)
{
	bTestFailBeforeDelayedDraw = bEnable;
}

bool FHKBattleFlowKernel::TestOnly_ValidateAndPlaceCustomDelayed(int32 ActorSeat, int32 TargetSeat, int32 EntityCardId, const FHKTestDelayedSpec& Spec, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(ActorSeat) || !IsSeatAlive(TargetSeat))
	{
		OutError = TEXT("对局未开始或发起/目标席非法");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || ActorSeat != TurnOwnerSeat)
	{
		OutError = TEXT("非当前回合归属席出牌阶段，禁止放置自定义延时");
		return false;
	}
	if (Spec.EffectiveCardId.IsEmpty())
	{
		OutError = TEXT("延时定义缺少生效牌名，零副作用拒绝");
		return false;
	}
	if (!Spec.bHasSuit && !Spec.bHasColor && !Spec.bHasRankRange)
	{
		OutError = TEXT("延时定义谓词为空（未配置花色/颜色/点数），零副作用拒绝");
		return false;
	}
	if (Spec.bHasSuit && !FHeroKillCardAttributeRules::IsConcreteSuit(Spec.MatchSuit))
	{
		OutError = TEXT("延时定义花色谓词非法（Suit=None），零副作用拒绝");
		return false;
	}
	if (Spec.bHasColor && Spec.MatchColor == EHeroKillCardColor::None)
	{
		OutError = TEXT("延时定义颜色谓词非法（Color=None），零副作用拒绝");
		return false;
	}
	if (Spec.bHasRankRange && (Spec.MinRank <= 0 || Spec.MaxRank <= 0 || Spec.MinRank > Spec.MaxRank || Spec.MaxRank > 13))
	{
		OutError = TEXT("延时定义点数区间非法（RankMin>RankMax 或越界），零副作用拒绝");
		return false;
	}
	if (Spec.DrawOnSuccess < 0)
	{
		OutError = TEXT("延时定义成功补摸张数非法（DrawOnSuccess<0），零副作用拒绝");
		return false;
	}
	for (int32 ExistingId : Zones.GetJudgmentCards(TargetSeat))
	{
		if (const FHKDelayedCardBinding* Bind = DelayedBindings.Find(ExistingId))
		{
			if (Bind->bActive && Bind->EffectiveCardId.Equals(Spec.EffectiveCardId, ESearchCase::CaseSensitive))
			{
				OutError = TEXT("目标判定区已存在同名生效延时锦囊，禁止重复放置");
				return false;
			}
		}
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityCardId);
	if (!Card || Card->Location.OwnerSeat != ActorSeat || Card->Location.Zone != EHeroKillCardZone::Hand)
	{
		OutError = TEXT("自定义延时实体牌不在行动席手牌中，零副作用拒绝");
		return false;
	}
	if (!BeginFreshRootScope(FString::Printf(TEXT("PlaceCustomDelayed(Actor=%d,Target=%d,Card=%s)"), ActorSeat, TargetSeat, *Spec.EffectiveCardId), {}, true, OutError, false))
	{
		return false;
	}
	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = 0ULL; MoveIn.EventId = CurrentRootEventId;
	MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = TEXT("PlaceCustomDelayed");
	MoveIn.bActiveCardUse = true;
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId; Item.FromLocation = Card->Location; Item.ToLocation = FHeroKillCardLocation::MakeJudgment(TargetSeat);
	MoveIn.BatchRequest.Items.Add(Item);

	FHKDelayedCardBinding Binding;
	Binding.EntityCardId = EntityCardId;
	Binding.OwnerSeat = TargetSeat;
	Binding.EffectiveCardId = Spec.EffectiveCardId;
	Binding.bIsThunder = false;
	Binding.bTestCustomPredicate = true;
	Binding.TestMatchSuit = Spec.bHasSuit ? Spec.MatchSuit : EHeroKillCardSuit::None;
	Binding.TestMatchColor = Spec.bHasColor ? Spec.MatchColor : EHeroKillCardColor::None;
	Binding.TestMinRank = Spec.bHasRankRange ? Spec.MinRank : 0;
	Binding.TestMaxRank = Spec.bHasRankRange ? Spec.MaxRank : 0;
	Binding.TestDrawOnSuccess = Spec.DrawOnSuccess;
	Binding.bTestSkipPlayOnFail = Spec.bSkipPlayOnFail;
	MoveIn.NewDelayedBinding = Binding;

	FHKCardMoveWriteResult Res;
	if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError))
	{
		return false;
	}
	if (FrameStack.Num() > 0 && Advance() == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}
#endif

bool FHKBattleFlowKernel::TryResolveDelayedCardDefinition(const FString& CardId, bool& bOutIsThunder) const
{
	bOutIsThunder = false;
	if (CardId.IsEmpty())
	{
		return false;
	}
	if (const FHKCardEffectParamOverride* Override = CardEffectParamsByCardId.Find(CardId))
	{
		if (!Override->bEnabled)
		{
			return false;
		}
		if (Override->bIsDelayedTrick)
		{
			bOutIsThunder = Override->bIsDelayedThunder;
			return true;
		}
	}
	if (CardId == TEXT("CARD_LIGHTNING") || CardId == TEXT("CARD_THUNDER") || CardId == TEXT("CARD_SHOUPENGLEI")
		|| CardId == TEXT("DELAY_THUNDER") || CardId == TEXT("CARD_DEMO_DELAY_THUNDER"))
	{
		bOutIsThunder = true;
		return true;
	}
	if (CardId == TEXT("CARD_IMPRISON") || CardId == TEXT("CARD_HUADI")
		|| CardId == TEXT("CARD_DEMO_DELAY_SKIP") || CardId == TEXT("DELAY_SKIP"))
	{
		bOutIsThunder = false;
		return true;
	}
	return false;
}

bool FHKBattleFlowKernel::TryPlaceDelayedTrick(int32 ActorSeat, int32 TargetSeat, int32 EntityCardId, const FString& EffectiveCardId, bool bIsThunder, FString& OutError,
	const FString& SourceKey, uint64 SourceInstanceId, uint32 SourceGeneration)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(ActorSeat) || !IsSeatAlive(TargetSeat))
	{
		OutError = TEXT("对局未开始或发起/目标席非法");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || ActorSeat != TurnOwnerSeat)
	{
		OutError = TEXT("非当前回合归属席出牌阶段，禁止放置延时锦囊");
		return false;
	}
	if (EffectiveCardId.IsEmpty())
	{
		OutError = TEXT("延时锦囊必须提供生效牌名");
		return false;
	}
	if (EffectiveCardId == TEXT("CARD_DEMO_DELAY_SKIP") && ActorSeat == TargetSeat)
	{
		OutError = TEXT("乐思须指定其他角色");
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
	if (Card->Location.OwnerSeat != ActorSeat)
	{
		OutError = TEXT("延时实体牌不属于发起席，禁止使用他人手牌或牌区牌放置延时锦囊");
		return false;
	}
	const bool bHasExplicitConvert = !SourceKey.IsEmpty() || SourceInstanceId != 0ULL || SourceGeneration != 0U;
	uint64 MatchedAuthId = 0ULL;
	bool bDerivedIsThunder = false;
	if (bHasExplicitConvert)
	{
		if (!ValidateSourceAuthorization(ActorSeat, SourceKey, SourceInstanceId, SourceGeneration,
			EHKSourceAuthPurpose::DelayedPlace, EHKCardRole::Trick, EffectiveCardId, false, 0ULL, &MatchedAuthId))
		{
			OutError = TEXT("延时转化来源未获 DelayedPlace 授权或实例/世代不匹配");
			return false;
		}
		if (!TryResolveDelayedCardDefinition(EffectiveCardId, bDerivedIsThunder))
		{
			OutError = TEXT("转化目标生效牌不是合法延时锦囊定义，写前零副作用拒绝");
			return false;
		}
		if (bIsThunder != bDerivedIsThunder)
		{
			OutError = TEXT("转化延时锦囊类型与目标生效牌定义矛盾，写前零副作用拒绝");
			return false;
		}
		if (!ValidateAuthorizedBackingCardConstraints(ActorSeat, MatchedAuthId, { Card }, OutError))
		{
			return false;
		}
	}
	else
	{
		if (!TryResolveDelayedCardDefinition(Card->CardId, bDerivedIsThunder))
		{
			OutError = TEXT("实体牌不是原生延时锦囊且未提供合法转化来源，禁止冒充延时牌");
			return false;
		}
		if (!Card->CardId.Equals(EffectiveCardId, ESearchCase::CaseSensitive))
		{
			OutError = TEXT("原生延时锦囊生效牌名必须与实体牌定义一致，禁止冒充他牌");
			return false;
		}
		if (bIsThunder != bDerivedIsThunder)
		{
			OutError = TEXT("原生延时锦囊类型与实体牌定义矛盾，写前零副作用拒绝");
			return false;
		}
	}
	if (Card->Location.Zone != EHeroKillCardZone::Hand && !(bHasExplicitConvert && Card->Location.Zone == EHeroKillCardZone::Equipment))
	{
		OutError = TEXT("延时实体牌不在发起席合法手牌或授权装备区");
		return false;
	}

	if (!BeginFreshRootScope(FString::Printf(TEXT("PlaceDelayed(Actor=%d,Target=%d,Card=%s)"), ActorSeat, TargetSeat, *EffectiveCardId), {}, true, OutError, false))
	{
		return false;
	}

	bool bDeferred = false;
	if (!PublishActionPreflight(EHKAtomicMoment::C02, ActorSeat, TargetSeat, EffectiveCardId,
		[ActorSeat, TargetSeat, EntityCardId, EffectiveCardId, bIsThunder, SourceKey, SourceInstanceId, SourceGeneration](FHKBattleFlowKernel& Battle, FString& Error)
		{
			return Battle.TryPlaceDelayedTrick(ActorSeat, TargetSeat, EntityCardId, EffectiveCardId, bIsThunder, Error, SourceKey, SourceInstanceId, SourceGeneration);
		}, bDeferred, OutError)) return false;
	if (bDeferred)
	{
		return true;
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
	MoveIn.bActiveCardUse = true;
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeJudgment(TargetSeat);
	MoveIn.BatchRequest.Items.Add(Item);

	FHKDelayedCardBinding Binding;
	Binding.EntityCardId = EntityCardId;
	Binding.OwnerSeat = TargetSeat;
	Binding.EffectiveCardId = EffectiveCardId;
	Binding.bIsThunder = bDerivedIsThunder;
	MoveIn.NewDelayedBinding = Binding;

	FHKCardMoveWriteResult Res;
	bool bPlaceWinNeeded = false;
	if (!PreviewCardMoveNeedsWindow(MoveIn, true, bPlaceWinNeeded, OutError))
	{
		return false;
	}
	if (bPlaceWinNeeded && !TryReserveBudgetSlots(1, TEXT("PlaceDelayedWindow"), OutError))
	{
		return false;
	}
	if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError, bPlaceWinNeeded))
	{
		return false;
	}
	ConsumeSourceAuthorization(MatchedAuthId);
	if (FrameStack.Num() > 0)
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
bool FHKBattleFlowKernel::TestOnly_PlaceDelayedTrickSetup(int32 OwnerSeat, int32 EntityCardId, const FString& EffectiveCardId, bool bIsThunder, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(OwnerSeat))
	{
		OutError = TEXT("对局未开始或目标席非法");
		return false;
	}
	if (EffectiveCardId.IsEmpty())
	{
		OutError = TEXT("测试布场延时锦囊必须提供生效牌名");
		return false;
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityCardId);
	if (!Card)
	{
		OutError = TEXT("延时实体牌不存在");
		return false;
	}
	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId > 0ULL ? CurrentRootEventId : NextEventId;
	MoveIn.ParentEventId = 0ULL;
	MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = OwnerSeat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard;
	MoveIn.ReasonTag = TEXT("TestOnlyPlaceDelayed");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeJudgment(OwnerSeat);
	MoveIn.BatchRequest.Items.Add(Item);

	FHKDelayedCardBinding Binding;
	Binding.EntityCardId = EntityCardId;
	Binding.OwnerSeat = OwnerSeat;
	Binding.EffectiveCardId = EffectiveCardId;
	Binding.bIsThunder = bIsThunder;
	MoveIn.NewDelayedBinding = Binding;

	FHKCardMoveWriteResult Res;
	return CommitCardMove(MoveTemp(MoveIn), false, Res, OutError);
}

bool FHKBattleFlowKernel::TryBeginDelayedJudgmentPhase(int32 OwnerSeat, uint64& OutRootEventId, FString& OutError)
{
	return BeginDelayedJudgmentPhaseInternal(OwnerSeat, false, OutRootEventId, OutError);
}
#endif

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

bool FHKBattleFlowKernel::PassThunder(FDelayedSettleContext& Ctx, uint64 EventId)
{
	const int32 CardId = Ctx.CurrentBinding.EntityCardId;
	int32 Receiver = INDEX_NONE;
	for (int32 Offset = 1; Offset <= SeatCount; ++Offset)
	{
		const int32 Seat = GetSeatOffsetOrder(Ctx.OwnerSeat, Offset);
		if (!IsSeatAlive(Seat) || GetProfile(Seat).bImmuneToThunder) continue;
		const bool bDuplicate = Zones.GetJudgmentCards(Seat).ContainsByPredicate([&](int32 Id)
		{
			const auto* Other = DelayedBindings.Find(Id);
			return Id != CardId && Other && Other->bActive && Other->EffectiveCardId == Ctx.CurrentBinding.EffectiveCardId;
		});
		if (!bDuplicate)
		{
			Receiver = Seat;
			break;
		}
	}
	Ctx.bThunderPassPending = Receiver != INDEX_NONE;
	if (Receiver == Ctx.OwnerSeat)
	{
		Ctx.ProcessedEntityIds.Add(CardId);
		ExecutionLog.Add(FString::Printf(TEXT("ThunderStayedSelfNoLoop:Card=%d"), CardId));
		return true;
	}
	FHKCardMoveWriteInput Move;
	Move.BattleId = BattleId;
	Move.RootEventId = CurrentRootEventId;
	Move.ParentEventId = EventId;
	Move.EventId = NextEventId++;
	Move.BusinessBatchId = NextBatchId++;
	Move.CommitSeq = NextCommitSeq++;
	Move.ActorSeat = Ctx.OwnerSeat;
	Move.TurnOwnerSeat = TurnOwnerSeat;
	Move.Reason = Receiver == INDEX_NONE ? EHKCardMoveReason::SettlementFinish : EHKCardMoveReason::UseCard;
	Move.ReasonTag = TEXT("ThunderPass");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = CardId;
	Item.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx.OwnerSeat);
	Item.ToLocation = Receiver == INDEX_NONE ? FHeroKillCardLocation::MakeDiscardPile() : FHeroKillCardLocation::MakeJudgment(Receiver);
	Move.BatchRequest.Items.Add(Item);
	FHKCardMoveWriteResult Result;
	FString Error;
	// 先记录已处理，避免派发 M 族移牌窗挂起恢复后重复传递同一张手捧雷。
	Ctx.ProcessedEntityIds.Add(CardId);
	if (!CommitCardMove(MoveTemp(Move), true, Result, Error))
	{
		SealFault(EHKFaultCode::InternalWriteFailure, TEXT("ThunderPass"), Error);
		return false;
	}
	return true;
}

bool FHKBattleFlowKernel::PublishDelayedMoment(const FDelayedSettleContext& Ctx, EHKAtomicMoment Moment, uint64 FrameEvent, uint64 ItemEvent)
{
	FHKFactParticipants P;
	P.ActorSeat = Ctx.OwnerSeat;
	P.AffectedSeat = Ctx.OwnerSeat;
	FString Error;
	return PublishSingleFact(Moment, EHKUnitKind::PerEntity, Ctx.CurrentBinding.EntityCardId, P,
		Ctx.CurrentBinding.EntityCardId, Ctx.CurrentBinding.EffectiveCardId, FrameEvent, ItemEvent, 0ULL, true, true, Error);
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
			if (Val != 0)
			{

				if (Ctx->CurrentBinding.bIsThunder)
				{
					if (!PassThunder(*Ctx, FrameEventId)) return EHKStepOutcome::Faulted;
				}
				else
				{
					FString IgnoredErr;
					FHKCardMoveWriteInput MoveIn;
					MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
					MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
					MoveIn.ActorSeat = Ctx->OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
					MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("DelayedNegatedDiscard");
					FHeroKillCardMoveItem It; It.EntityCardId = Ctx->CurrentBinding.EntityCardId;
					It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx->OwnerSeat);
					It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
					MoveIn.BatchRequest.Items.Add(It);
					FHKCardMoveWriteResult Res;
					if (!CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr)) return EHKStepOutcome::Faulted;

				}

			}
			else
			{
				FHKJudgmentInput JIn;
				JIn.JudgeSeat = Ctx->OwnerSeat;
				JIn.ReasonTag = Ctx->CurrentBinding.EffectiveCardId;
				JIn.bIsDelayedTrick = true;
				JIn.DelayedEntityCardId = Ctx->CurrentBinding.EntityCardId;
				JIn.ParentEventId = FrameEventId;
#if WITH_DEV_AUTOMATION_TESTS
				if (Ctx->CurrentBinding.bTestCustomPredicate)
				{
					JIn.RequiredSuit = Ctx->CurrentBinding.TestMatchSuit;
					JIn.RequiredColor = Ctx->CurrentBinding.TestMatchColor;
					JIn.MinRank = Ctx->CurrentBinding.TestMinRank;
					JIn.MaxRank = Ctx->CurrentBinding.TestMaxRank;
				}
				else
#endif
				if (Ctx->CurrentBinding.bIsThunder)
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

			const auto JudgeCode = static_cast<EHKJudgmentOutcome>(Val);

			if (JudgeCode == EHKJudgmentOutcome::CancelledBeforeFlip)
			{
				Ctx->ProcessedEntityIds.Add(Ctx->CurrentBinding.EntityCardId);
				ExecutionLog.Add(FString::Printf(TEXT("DelayedKeptInZoneByCancel:Card=%d"), Ctx->CurrentBinding.EntityCardId));

			}
			else if (Ctx->CurrentBinding.bIsThunder && JudgeCode == EHKJudgmentOutcome::Matched)
			{
				const int32 DelayedIdVal = Ctx->CurrentBinding.EntityCardId;
				const int32 OwnerSeatVal = Ctx->OwnerSeat;
				Ctx->bWaitingThunderDamage = true;

				FString IgnoredErr;
				FHKCardMoveWriteInput MoveIn;
				MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId;
				MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
				MoveIn.ActorSeat = OwnerSeatVal; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
				MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = TEXT("ThunderExplode");
				MoveIn.EventId = Ctx->ItemEventId;
				FHeroKillCardMoveItem It; It.EntityCardId = DelayedIdVal;
				It.FromLocation = FHeroKillCardLocation::MakeJudgment(OwnerSeatVal);
				It.ToLocation = FHeroKillCardLocation::MakeSettlement(Ctx->ItemEventId);
				MoveIn.BatchRequest.Items.Add(It);
				FHKCardMoveWriteResult Res;
				if (!CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr)) return EHKStepOutcome::Faulted;

				FHKDamageInput Dmg;
				Dmg.bExplicitSourceless = true;
				Dmg.TargetSeat = OwnerSeatVal;
				Dmg.Category = EHKDamageCategory::DelayedThunder;
				Dmg.BaseAmount = 3;
				Dmg.ParentEventId = FrameEventId;
				Dmg.BackingCardIds = {DelayedIdVal};
				uint64 DmgEv = 0ULL;
				if (!BeginDamageInternal(Dmg, true, DmgEv, IgnoredErr))
				{
					return EHKStepOutcome::Faulted;
				}
				return EHKStepOutcome::PushedChild;
			}
			else if (Ctx->CurrentBinding.bIsThunder)
			{
				if (!PassThunder(*Ctx, FrameEventId)) return EHKStepOutcome::Faulted;
				if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
				if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
				if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			}
			else
			{
				FString IgnoredErr;
				FHKCardMoveWriteInput MoveIn;
				MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
				MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
				MoveIn.ActorSeat = Ctx->OwnerSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
				MoveIn.Reason = EHKCardMoveReason::SettlementFinish; MoveIn.ReasonTag = TEXT("DelayedFinishDiscard");
				FHeroKillCardMoveItem It; It.EntityCardId = Ctx->CurrentBinding.EntityCardId;
				It.FromLocation = FHeroKillCardLocation::MakeJudgment(Ctx->OwnerSeat);
				It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				MoveIn.BatchRequest.Items.Add(It);
				FHKCardMoveWriteResult Res;
				if (!CommitCardMove(MoveTemp(MoveIn), false, Res, IgnoredErr)) return EHKStepOutcome::Faulted;
				if ((Ctx->CurrentBinding.EffectiveCardId == TEXT("CARD_IMPRISON")
					|| Ctx->CurrentBinding.EffectiveCardId == TEXT("CARD_DEMO_DELAY_SKIP")) &&
					JudgeCode == EHKJudgmentOutcome::Unmatched &&
					Ctx->OwnerSeat == TurnOwnerSeat && CurrentPhase == EHeroKillTurnPhase::Judgment && !bCurrentTurnInterruptedByDeath)
				{
					ScheduledSkipPhases.FindOrAdd(TurnOwnerSeat).FindOrAdd(EHeroKillTurnPhase::Play).AddUnique(Ctx->CurrentBinding.EffectiveCardId);
				}
#if WITH_DEV_AUTOMATION_TESTS
				if (Ctx->CurrentBinding.bTestCustomPredicate && Ctx->CurrentBinding.bTestSkipPlayOnFail
					&& JudgeCode == EHKJudgmentOutcome::Unmatched
					&& Ctx->OwnerSeat == TurnOwnerSeat && CurrentPhase == EHeroKillTurnPhase::Judgment && !bCurrentTurnInterruptedByDeath)
				{
					ScheduledSkipPhases.FindOrAdd(TurnOwnerSeat).FindOrAdd(EHeroKillTurnPhase::Play).AddUnique(Ctx->CurrentBinding.EffectiveCardId);
				}
				if (Ctx->CurrentBinding.bTestCustomPredicate && JudgeCode == EHKJudgmentOutcome::Matched
					&& Ctx->CurrentBinding.TestDrawOnSuccess > 0 && IsSeatAlive(Ctx->OwnerSeat))
				{
					if (bTestFailBeforeDelayedDraw)
					{
						bTestFailBeforeDelayedDraw = false;
						SealFault(EHKFaultCode::InternalWriteFailure, TEXT("DelayedDrawReward"), TEXT("测试注入：延时弃置完成但补摸前发生故障"));
						return EHKStepOutcome::Faulted;
					}
					FHKDrawWriteInput DIn;
					DIn.BattleId = BattleId; DIn.RootEventId = CurrentRootEventId; DIn.ParentEventId = FrameEventId; DIn.EventId = NextEventId++;
					DIn.BusinessBatchId = NextBatchId++; DIn.CommitSeq = NextCommitSeq++;
					DIn.ActorSeat = Ctx->OwnerSeat; DIn.BeneficiarySeat = Ctx->OwnerSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
					DIn.RequestedCount = Ctx->CurrentBinding.TestDrawOnSuccess; DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = Ctx->CurrentBinding.EffectiveCardId;
					FHKCardMoveWriteResult DRes;
					if (!CommitDrawCards(MoveTemp(DIn), true, DRes, IgnoredErr))
					{
						return EHKStepOutcome::Faulted;
					}
					if (HasPushedChildAbove(FrameIdx, FrameEventId))
					{
						return EHKStepOutcome::PushedChild;
					}
					Ctx = DelayedPool.Find(PoolIdx, PoolGen);
					if (!Ctx) return EHKStepOutcome::Faulted;
				}
#endif

			}
		}
		else if (Ctx->bWaitingThunderDamage)
		{
			Ctx->bWaitingThunderDamage = false;
			FString Error;
			if (!RecycleSettlementCardsForEvent(Ctx->ItemEventId, Ctx->OwnerSeat, Error, false))
			{
				SealFault(EHKFaultCode::InternalWriteFailure, TEXT("ThunderFinish"), Error);
				return EHKStepOutcome::Faulted;
			}
		}
	}

	// 非终局死亡仍须结清已开始的延时项，存活检查只限制下一项。
	if (!IsSeatAlive(Ctx->OwnerSeat)) Ctx->bPendingNullify = false;
	if (Ctx->ItemEventId != 0 && !Ctx->bPendingNullify)
	{
		const auto* Card = Zones.FindEntityCard(Ctx->CurrentBinding.EntityCardId);
		if (Ctx->bThunderPassPending && Card && Card->Location.Zone == EHeroKillCardZone::Judgment)
		{
			// 留回本席也要结清传递窗，已处理标记留至判定阶段结束。
			Ctx->bThunderPassPending = false;
			FHKFactParticipants P;
			P.ActorSeat = Ctx->OwnerSeat;
			P.AffectedSeat = Card->Location.OwnerSeat;
			FString Error;
			if (!PublishSingleFact(EHKAtomicMoment::J11, EHKUnitKind::PerEntity, Card->EntityCardId, P,
				Card->EntityCardId, Ctx->CurrentBinding.EffectiveCardId, FrameEventId, Ctx->ItemEventId, 0, true, true, Error))
				return EHKStepOutcome::Faulted;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		}
		const uint64 ItemEvent = Ctx->ItemEventId;
		Ctx->bThunderPassPending = false;
		Ctx->ItemEventId = 0;
		if (!PublishDelayedMoment(*Ctx, EHKAtomicMoment::J10, FrameEventId, ItemEvent))
		{
			return EHKStepOutcome::Faulted;
		}
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = DelayedPool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	// 后放先判：从判定区尾部向前寻找第一张本阶段尚未处理的延时牌。
	if (!IsSeatAlive(Ctx->OwnerSeat))
	{
		return EHKStepOutcome::Completed;
	}
	if (!Ctx->bPendingNullify)
	{
		const TArray<int32> DelayedList = Zones.GetJudgmentCards(Ctx->OwnerSeat);
		for (int32 i = DelayedList.Num() - 1; i >= 0; --i)
		{
			const int32 CardId = DelayedList[i];
			if (Ctx->ProcessedEntityIds.Contains(CardId)) continue;
			const auto* Binding = DelayedBindings.Find(CardId);
			if (!Binding || !Binding->bActive || Binding->OwnerSeat != Ctx->OwnerSeat)
			{
				SealFault(EHKFaultCode::InvalidFrameState, TEXT("DelayedBinding"), TEXT("延时实体与判定区归属不一致"));
				return EHKStepOutcome::Faulted;
			}
			Ctx->CurrentBinding = *Binding;
			Ctx->ItemEventId = NextEventId++;
			Ctx->bPendingNullify = true;
			ExecutionLog.Add(FString::Printf(TEXT("DelayedStartLIFO:Card=%d:Name=%s"), CardId, *Binding->EffectiveCardId));
			if (!PublishDelayedMoment(*Ctx, EHKAtomicMoment::J09, FrameEventId, Ctx->ItemEventId))
			{
				return EHKStepOutcome::Faulted;
			}
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = DelayedPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			break;
		}
	}
	if (Ctx->bPendingNullify)
	{
		Ctx->bPendingNullify = false;
		Ctx->bWaitingNullify = true;
		if (!Zones.GetJudgmentCards(Ctx->OwnerSeat).Contains(Ctx->CurrentBinding.EntityCardId))
		{
			Ctx->bWaitingNullify = false;
			return EHKStepOutcome::Progressed;
		}
		int32 NIdx = INDEX_NONE;
		uint32 NGen = 0U;
		FNullifyContext& NCtx = NullifyPool.Acquire(NIdx, NGen);
		NCtx.OriginActorSeat = Ctx->OwnerSeat;
		NCtx.TargetSeat = Ctx->OwnerSeat;
		NCtx.TargetCardId = Ctx->CurrentBinding.EffectiveCardId;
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
