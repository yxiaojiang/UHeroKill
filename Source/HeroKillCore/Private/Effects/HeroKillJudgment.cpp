// 版权与工程归属：HeroKill
// 职责：实现兼容同步 TryFlip 与 Step 28A 四步真实翻牌判定（翻前取消、翻牌入结算区、逐独立来源改判、重算有效花色与去向）。
// 依赖：HeroKillJudgment.h、HeroKillBattle.h。跨区移动只走 MoveCards / MoveCardsWithEquipment。
// 生命周期边界：实际翻牌计入轮内进展与事件预算；双堆空或禁回收返回 NoJudgmentCard 且不改判、不计失败。

#include "Effects/HeroKillJudgment.h"

#include "Battle/HeroKillBattle.h"

namespace
{
	bool PredicateMatchesWithSuit(
		const FHeroKillEntityCard& Card,
		const FHeroKillJudgmentPredicate& Predicate,
		EHeroKillCardSuit EffectiveSuitOverride)
	{
		const EHeroKillCardSuit Suit = (EffectiveSuitOverride != EHeroKillCardSuit::None) ? EffectiveSuitOverride : Card.Suit;
		EHeroKillCardColor Color = Card.GetColor();
		if (EffectiveSuitOverride != EHeroKillCardSuit::None)
		{
			Color = (Suit == EHeroKillCardSuit::Heart || Suit == EHeroKillCardSuit::Diamond)
				? EHeroKillCardColor::Red
				: EHeroKillCardColor::Black;
		}
		if (Predicate.bMatchSuit && !FHeroKillCardAttributeRules::MatchesConcreteSuit(Suit, Predicate.Suit))
		{
			return false;
		}
		if (Predicate.bMatchColor && !FHeroKillCardAttributeRules::MatchesConcreteColor(Color, Predicate.Color))
		{
			return false;
		}
		if (Predicate.bMatchRank)
		{
			int32 RankValue = 0;
			if (!Card.Rank.TryGetValue(RankValue) || RankValue < Predicate.RankMin || RankValue > Predicate.RankMax)
			{
				return false;
			}
		}
		return true;
	}

	TArray<int32> BuildCounterclockwiseEligible(const FHeroKillBattle& Battle, int32 StartSeat, const TArray<int32>& Eligible)
	{
		TArray<int32> Order;
		const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
		const int32 Origin = Battle.IsValidSeat(StartSeat) ? StartSeat : 0;
		for (int32 Step = 0; Step < SeatCount; ++Step)
		{
			const int32 Seat = (Origin + Step) % SeatCount;
			const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
			if (Player != nullptr && Player->bAlive && Eligible.Contains(Seat))
			{
				Order.Add(Seat);
			}
		}
		return Order;
	}

	/** S28A-R1-06：按逆时针构建改判来源队列，保留同一持有者的多个独立来源顺序与重复席位次数。 */
	TArray<FHeroKillJudgmentModifySource> BuildCounterclockwiseModifyOrder(
		const FHeroKillBattle& Battle,
		int32 StartSeat,
		bool bHasExplicitSources,
		const TArray<FHeroKillJudgmentModifySource>& ExplicitSources,
		const TArray<int32>& SeatList)
	{
		TArray<FHeroKillJudgmentModifySource> Order;
		const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
		const int32 Origin = Battle.IsValidSeat(StartSeat) ? StartSeat : 0;
		for (int32 Step = 0; Step < SeatCount; ++Step)
		{
			const int32 Seat = (Origin + Step) % SeatCount;
			const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
			if (Player == nullptr || !Player->bAlive)
			{
				continue;
			}
			if (bHasExplicitSources)
			{
				for (const FHeroKillJudgmentModifySource& Src : ExplicitSources)
				{
					if (Src.OwnerSeat == Seat)
					{
						Order.Add(Src);
					}
				}
			}
			else
			{
				for (const int32 EligibleSeat : SeatList)
				{
					if (EligibleSeat == Seat)
					{
						FHeroKillJudgmentModifySource Entry;
						Entry.OwnerSeat = Seat;
						Order.Add(MoveTemp(Entry));
					}
				}
			}
		}
		return Order;
	}
}

bool FHeroKillJudgment::ValidatePredicate(const FHeroKillJudgmentPredicate& Predicate, FString& OutError)
{
	if (!Predicate.bMatchSuit && !Predicate.bMatchColor && !Predicate.bMatchRank)
	{
		OutError = TEXT("判定谓词至少要限制花色、颜色或点数");
		return false;
	}
	if (Predicate.bMatchSuit && Predicate.Suit == EHeroKillCardSuit::None)
	{
		OutError = TEXT("启用花色判定时必须指定具体花色");
		return false;
	}
	if (Predicate.bMatchColor && Predicate.Color == EHeroKillCardColor::None)
	{
		OutError = TEXT("启用颜色判定时必须指定具体颜色");
		return false;
	}
	if (Predicate.bMatchRank && (Predicate.RankMin < 1 || Predicate.RankMax > 13 || Predicate.RankMin > Predicate.RankMax))
	{
		OutError = TEXT("启用点数判定时区间必须落在 1~13 且下限不大于上限");
		return false;
	}
	OutError.Reset();
	return true;
}

bool FHeroKillJudgment::MoveOne(
	FHeroKillBattle& Battle,
	int32 EntityCardId,
	const FHeroKillCardLocation& From,
	const FHeroKillCardLocation& To,
	uint64 EventId,
	const TCHAR* Reason,
	FString& OutError)
{
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = EventId;
	Request.ReasonTag = Reason;
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = From;
	Item.ToLocation = To;
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	return true;
}

bool FHeroKillJudgment::TryFlip(
	FHeroKillBattle& Battle,
	const FHeroKillJudgmentPredicate& Predicate,
	FHeroKillJudgmentResult& OutResult,
	FString& OutError)
{
	OutResult = FHeroKillJudgmentResult();
	if (Battle.bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障状态，拒绝判定翻牌：%s"), *Battle.InternalFaultReason);
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，拒绝判定翻牌");
		return false;
	}
	if (!ValidatePredicate(Predicate, OutError))
	{
		return false;
	}

	const bool bStartedRootOp = !Battle.bOperationActive && Battle.EventStack.Num() == 0;
	const bool bNeedRecycle = (Battle.Zones.GetDrawPile().Num() == 0);
	if (bNeedRecycle)
	{
		if (Battle.Zones.GetDiscardPile().Num() == 0)
		{
			OutResult.Status = EHeroKillJudgmentStatus::NoJudgmentCard;
			OutResult.Reason = TEXT("摸牌堆和弃牌堆都空，无牌可翻");
			OutResult.bCountedAsFailure = false;
			Battle.LastJudgmentStatus = static_cast<uint8>(OutResult.Status);
			Battle.LastJudgmentReason = OutResult.Reason;
			OutError.Reset();
			return true;
		}
		if (!Battle.Zones.AllowsDiscardRecycle())
		{
			OutResult.Status = EHeroKillJudgmentStatus::NoJudgmentCard;
			OutResult.Reason = TEXT("摸牌堆已空且规则禁止回收弃牌堆，无牌可翻");
			OutResult.bCountedAsFailure = false;
			Battle.LastJudgmentStatus = static_cast<uint8>(OutResult.Status);
			Battle.LastJudgmentReason = OutResult.Reason;
			OutError.Reset();
			return true;
		}
	}

	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}

	if (bNeedRecycle)
	{
		const TArray<int32>& DiscardPile = Battle.Zones.GetDiscardPile();
		FHeroKillCardMoveBatchRequest RecycleRequest;
		RecycleRequest.BatchEventId = EventId;
		RecycleRequest.ReasonTag = TEXT("JudgmentRecycle");
		RecycleRequest.Items.Reserve(DiscardPile.Num());
		for (const int32 EntityCardId : DiscardPile)
		{
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = EntityCardId;
			Item.FromLocation = FHeroKillCardLocation::MakeDiscardPile();
			Item.ToLocation = FHeroKillCardLocation::MakeDrawPile();
			Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
			RecycleRequest.Items.Add(Item);
		}
		const FHeroKillCardMoveResult Recycled = Battle.MoveCardsWithEquipment(RecycleRequest);
		if (!Recycled.bSuccess)
		{
			OutError = Recycled.ErrorReason;
			Battle.MarkInternalFault(OutError);
			return false;
		}
		if (!Battle.Zones.ShuffleDrawPile(Battle.Rng, OutError))
		{
			Battle.MarkInternalFault(OutError);
			return false;
		}
	}

	const int32 FlippedId = Battle.Zones.GetDrawPile()[0];
	if (!MoveOne(Battle, FlippedId, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeSettlement(EventId), EventId, TEXT("JudgmentFlip"), OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}
	Battle.bRoundProgress = true;

	const FHeroKillEntityCard* Flipped = Battle.Zones.FindEntityCard(FlippedId);
	const bool bMatched = Flipped != nullptr && PredicateMatchesWithSuit(*Flipped, Predicate, EHeroKillCardSuit::None);
	const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(EventId);
	for (const int32 CardId : StillThere)
	{
		if (!MoveOne(Battle, CardId, FHeroKillCardLocation::MakeSettlement(EventId), FHeroKillCardLocation::MakeDiscardPile(), EventId, TEXT("JudgmentFinish"), OutError))
		{
			Battle.MarkInternalFault(OutError);
			return false;
		}
	}

	OutResult.FlippedEntityId = FlippedId;
	OutResult.Status = bMatched ? EHeroKillJudgmentStatus::Success : EHeroKillJudgmentStatus::Fail;
	OutResult.bCountedAsFailure = OutResult.Status == EHeroKillJudgmentStatus::Fail;
	if (OutResult.bCountedAsFailure)
	{
		Battle.JudgmentFailureCount += 1;
	}
	Battle.LastJudgmentStatus = static_cast<uint8>(OutResult.Status);
	Battle.LastJudgmentReason.Reset();
	if (bStartedRootOp)
	{
		Battle.EndRootOperation();
	}
	OutError.Reset();
	return true;
}

bool FHeroKillJudgment::TryBeginInteractive(
	FHeroKillBattle& Battle,
	int32 JudgeSeat,
	EHeroKillJudgmentSourceKind SourceKind,
	const FString& SourceId,
	uint64 SkillInstanceId,
	const FHeroKillJudgmentPredicate& Predicate,
	const TArray<int32>& CancelEligibleSeats,
	const TArray<int32>& ModifyEligibleSeats,
	EHeroKillCardSuit EffectiveSuitOverride,
	bool bAllowTakeFinalCard,
	uint64 ParentDelayedEventId,
	uint64 ParentStrikeEventId,
	FString& OutError)
{
	if (Battle.bInternalFaulted || Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已故障或终局，拒绝启动四步判定");
		return false;
	}
	if (!ValidatePredicate(Predicate, OutError))
	{
		return false;
	}
	// S28A-R1-06 (B191)：Skill 来源本回合已被翻前取消封锁时拒绝再次启动，零栈/零状态变更。
	if (SourceKind == EHeroKillJudgmentSourceKind::Skill
		&& Battle.IsJudgmentSourceDisabledThisTurn(JudgeSeat, SourceId))
	{
		OutError = FString::Printf(TEXT("技能来源 %s 在座位 %d 本回合已被翻前取消封锁，禁止再次判定"), *SourceId, JudgeSeat);
		return false;
	}
	// 防具同一次防御机会已取消则禁重判（B192）。
	if (SourceKind == EHeroKillJudgmentSourceKind::Armor
		&& Battle.Strike.bActive
		&& Battle.Strike.TargetMarks.bArmorJudgeConsumedThisOpportunity)
	{
		OutError = TEXT("本次防御机会防具判定已被取消，禁止重判");
		return false;
	}

	// S28A-R1-01：先检验当前父请求是否允许让位，不支持时拒绝且零变更。
	if (!Battle.YieldOpenRequestForChild(OutError))
	{
		return false;
	}
	// 支持嵌套判定：保存已有活动判定至 SuspendedJudgments。
	if (Battle.Judgment.bActive)
	{
		Battle.SuspendedJudgments.Add(Battle.Judgment);
	}

	uint64 EventId = 0ULL;
	if (Battle.EventStack.Num() == 0)
	{
		Battle.BeginRootOperation(FString::Printf(TEXT("Judgment(Seat=%d,Source=%s)"), JudgeSeat, *SourceId));
		if (!Battle.TryAllocateEventId(EventId, OutError))
		{
			if (Battle.SuspendedJudgments.Num() > 0)
			{
				Battle.Judgment = Battle.SuspendedJudgments.Pop();
			}
			Battle.RestoreLastYieldedRequestOnFailure();
			return false;
		}
		FHeroKillEventFrame Frame;
		Frame.EventId = EventId;
		Frame.FrameKind = EHeroKillEventFrameKind::Judgment;
		Battle.EventStack.Add(Frame);
	}
	else
	{
		if (!Battle.TryPushChildEventWithKind(EHeroKillEventFrameKind::Judgment, OutError))
		{
			if (Battle.SuspendedJudgments.Num() > 0)
			{
				Battle.Judgment = Battle.SuspendedJudgments.Pop();
			}
			Battle.RestoreLastYieldedRequestOnFailure();
			return false;
		}
		EventId = Battle.EventStack.Last().EventId;
	}

	Battle.Judgment.Reset();
	Battle.Judgment.bActive = true;
	Battle.Judgment.EventId = EventId;
	Battle.Judgment.JudgeSeat = JudgeSeat;
	Battle.Judgment.SourceKind = SourceKind;
	Battle.Judgment.SourceId = SourceId;
	Battle.Judgment.SkillInstanceId = SkillInstanceId;
	Battle.Judgment.Predicate = Predicate;
	Battle.Judgment.Step = 0;
	Battle.Judgment.AskOrder = BuildCounterclockwiseEligible(Battle, JudgeSeat, CancelEligibleSeats);
	Battle.Judgment.AskIndex = 0;
	// S28A-R1-06：随本判定帧独立保存改判候选座位，禁止读取全局配置导致嵌套跨帧污染。
	Battle.Judgment.ModifyEligibleSeats = ModifyEligibleSeats;
	Battle.Judgment.EffectiveSuitOverride = EffectiveSuitOverride;
	Battle.Judgment.bAllowTakeFinalCard = bAllowTakeFinalCard;
	Battle.Judgment.TakeTargetSeat = JudgeSeat;
	Battle.Judgment.ParentDelayedEventId = ParentDelayedEventId;
	Battle.Judgment.ParentStrikeEventId = ParentStrikeEventId;

	if (Battle.Judgment.AskOrder.IsEmpty())
	{
		Battle.Judgment.Step = 1;
	}
	return ResumeInteractiveJudgment(Battle, OutError);
}

bool FHeroKillJudgment::TryBeginInteractiveWithSources(
	FHeroKillBattle& Battle,
	int32 JudgeSeat,
	EHeroKillJudgmentSourceKind SourceKind,
	const FString& SourceId,
	uint64 SkillInstanceId,
	const FHeroKillJudgmentPredicate& Predicate,
	const TArray<int32>& CancelEligibleSeats,
	const TArray<FHeroKillJudgmentModifySource>& ModifyEligibleSources,
	EHeroKillCardSuit EffectiveSuitOverride,
	bool bAllowTakeFinalCard,
	uint64 ParentDelayedEventId,
	uint64 ParentStrikeEventId,
	FString& OutError)
{
	// 先校验前置条件与封锁标记，再让位父请求，避免无效调用触碰父挂起状态。
	if (Battle.bInternalFaulted || Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已故障或终局，拒绝启动四步判定");
		return false;
	}
	if (!ValidatePredicate(Predicate, OutError))
	{
		return false;
	}
	if (SourceKind == EHeroKillJudgmentSourceKind::Skill
		&& Battle.IsJudgmentSourceDisabledThisTurn(JudgeSeat, SourceId))
	{
		OutError = FString::Printf(TEXT("技能来源 %s 在座位 %d 本回合已被翻前取消封锁，禁止再次判定"), *SourceId, JudgeSeat);
		return false;
	}
	if (SourceKind == EHeroKillJudgmentSourceKind::Armor
		&& Battle.Strike.bActive
		&& Battle.Strike.TargetMarks.bArmorJudgeConsumedThisOpportunity)
	{
		OutError = TEXT("本次防御机会防具判定已被取消，禁止重判");
		return false;
	}
	TArray<int32> DummySeats;
	if (!Battle.YieldOpenRequestForChild(OutError))
	{
		return false;
	}

	if (Battle.Judgment.bActive)
	{
		Battle.SuspendedJudgments.Add(Battle.Judgment);
	}
	uint64 EventId = 0ULL;
	if (Battle.EventStack.Num() == 0)
	{
		Battle.BeginRootOperation(FString::Printf(TEXT("Judgment(Seat=%d,Source=%s)"), JudgeSeat, *SourceId));
		if (!Battle.TryAllocateEventId(EventId, OutError))
		{
			if (Battle.SuspendedJudgments.Num() > 0)
			{
				Battle.Judgment = Battle.SuspendedJudgments.Pop();
			}
			Battle.RestoreLastYieldedRequestOnFailure();
			return false;
		}
		FHeroKillEventFrame Frame;
		Frame.EventId = EventId;
		Frame.FrameKind = EHeroKillEventFrameKind::Judgment;
		Battle.EventStack.Add(Frame);
	}
	else
	{
		if (!Battle.TryPushChildEventWithKind(EHeroKillEventFrameKind::Judgment, OutError))
		{
			if (Battle.SuspendedJudgments.Num() > 0)
			{
				Battle.Judgment = Battle.SuspendedJudgments.Pop();
			}
			Battle.RestoreLastYieldedRequestOnFailure();
			return false;
		}
		EventId = Battle.EventStack.Last().EventId;
	}

	Battle.Judgment.Reset();
	Battle.Judgment.bActive = true;
	Battle.Judgment.EventId = EventId;
	Battle.Judgment.JudgeSeat = JudgeSeat;
	Battle.Judgment.SourceKind = SourceKind;
	Battle.Judgment.SourceId = SourceId;
	Battle.Judgment.SkillInstanceId = SkillInstanceId;
	Battle.Judgment.Predicate = Predicate;
	Battle.Judgment.Step = 0;
	Battle.Judgment.AskOrder = BuildCounterclockwiseEligible(Battle, JudgeSeat, CancelEligibleSeats);
	Battle.Judgment.AskIndex = 0;
	Battle.Judgment.ModifyEligibleSeats = DummySeats;
	Battle.Judgment.bHasExplicitModifySources = true;
	Battle.Judgment.ModifyEligibleSources = ModifyEligibleSources;
	Battle.Judgment.EffectiveSuitOverride = EffectiveSuitOverride;
	Battle.Judgment.bAllowTakeFinalCard = bAllowTakeFinalCard;
	Battle.Judgment.TakeTargetSeat = JudgeSeat;
	Battle.Judgment.ParentDelayedEventId = ParentDelayedEventId;
	Battle.Judgment.ParentStrikeEventId = ParentStrikeEventId;
	if (Battle.Judgment.AskOrder.IsEmpty())
	{
		Battle.Judgment.Step = 1;
	}
	return ResumeInteractiveJudgment(Battle, OutError);
}

bool FHeroKillJudgment::ResumeInteractiveJudgment(FHeroKillBattle& Battle, FString& OutError)
{
	while (Battle.Judgment.bActive)
	{
		Battle.TrySetResumeCursor(Battle.Judgment.EventId, Battle.Judgment.Step, OutError);

		// 第 1 步：翻牌前取消询问（首次支付立即停止，不翻牌、不改判）。
		if (Battle.Judgment.Step == 0)
		{
			while (Battle.Judgment.AskIndex < Battle.Judgment.AskOrder.Num())
			{
				const int32 Seat = Battle.Judgment.AskOrder[Battle.Judgment.AskIndex];
				const FHeroKillPlayerState* P = Battle.FindPlayer(Seat);
				if (P == nullptr || !P->bAlive)
				{
					Battle.Judgment.AskIndex += 1;
					continue;
				}
				if (!Battle.TrySuspendForDecision(
					Seat,
					EHeroKillRequestKind::JudgmentBeforeCancel,
					Battle.Judgment.EventId,
					{ TEXT("Cancel"), TEXT("Pass") },
					OutError))
				{
					return false;
				}
				Battle.OpenRequest.JudgmentSourceKind = Battle.Judgment.SourceKind;
				Battle.OpenRequest.JudgmentSourceId = Battle.Judgment.SourceId;
				return true;
			}
			Battle.Judgment.Step = 1;
			continue;
		}

		// 第 2 步：翻牌入本判定事件结算区（双堆空/禁回收则返回 NoJudgmentCard 且不开改判）。
		if (Battle.Judgment.Step == 1)
		{
			if (Battle.Judgment.bCancelledBeforeFlip)
			{
				Battle.Judgment.OutcomeStatus = 3; // 翻牌前已取消（Cancelled）
				Battle.Judgment.Step = 4;
				continue;
			}
			const bool bNeedRecycle = (Battle.Zones.GetDrawPile().Num() == 0);
			if (bNeedRecycle && (Battle.Zones.GetDiscardPile().Num() == 0 || !Battle.Zones.AllowsDiscardRecycle()))
			{
				Battle.Judgment.OutcomeStatus = static_cast<uint8>(EHeroKillJudgmentStatus::NoJudgmentCard);
				Battle.LastJudgmentStatus = static_cast<uint8>(EHeroKillJudgmentStatus::NoJudgmentCard);
				Battle.LastJudgmentReason = TEXT("摸牌堆与弃牌堆无可翻判定牌，不计失败、不开改判");
				Battle.Judgment.Step = 4;
				continue;
			}
			if (bNeedRecycle)
			{
				const TArray<int32>& DiscardPile = Battle.Zones.GetDiscardPile();
				FHeroKillCardMoveBatchRequest RecycleRequest;
				RecycleRequest.BatchEventId = Battle.Judgment.EventId;
				RecycleRequest.ReasonTag = TEXT("JudgmentRecycle");
				for (const int32 EntityCardId : DiscardPile)
				{
					FHeroKillCardMoveItem Item;
					Item.EntityCardId = EntityCardId;
					Item.FromLocation = FHeroKillCardLocation::MakeDiscardPile();
					Item.ToLocation = FHeroKillCardLocation::MakeDrawPile();
					Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
					RecycleRequest.Items.Add(Item);
				}
				const FHeroKillCardMoveResult Recycled = Battle.MoveCardsWithEquipment(RecycleRequest);
				if (!Recycled.bSuccess || !Battle.Zones.ShuffleDrawPile(Battle.Rng, OutError))
				{
					OutError = Recycled.bSuccess ? OutError : Recycled.ErrorReason;
					return false;
				}
			}

			const int32 FlippedId = Battle.Zones.GetDrawPile()[0];
			if (!MoveOne(Battle, FlippedId, FHeroKillCardLocation::MakeDrawPile(),
				FHeroKillCardLocation::MakeSettlement(Battle.Judgment.EventId),
				Battle.Judgment.EventId, TEXT("JudgmentFlip"), OutError))
			{
				return false;
			}
			Battle.bRoundProgress = true;
			Battle.Judgment.CurrentFlippedEntityId = FlippedId;
			// S28A-R1-06：严格使用本判定帧自身保存的来源/座位列表构建逆时针改判队列，杜绝嵌套跨帧串席与漏问同席多来源。
			Battle.Judgment.ModifyAskOrder = BuildCounterclockwiseModifyOrder(
				Battle,
				Battle.Judgment.JudgeSeat,
				Battle.Judgment.bHasExplicitModifySources,
				Battle.Judgment.ModifyEligibleSources,
				Battle.Judgment.ModifyEligibleSeats);
			Battle.Judgment.AskIndex = 0;
			Battle.Judgment.Step = 2;
			continue;
		}

		// 第 3 步：翻后逆时针逐独立来源改判（同席多来源依序询问，每独立来源至多一次，后者见最新牌）。
		if (Battle.Judgment.Step == 2)
		{
			while (Battle.Judgment.AskIndex < Battle.Judgment.ModifyAskOrder.Num())
			{
				const FHeroKillJudgmentModifySource& Entry = Battle.Judgment.ModifyAskOrder[Battle.Judgment.AskIndex];
				const FHeroKillPlayerState* P = Battle.FindPlayer(Entry.OwnerSeat);
				if (P == nullptr || !P->bAlive)
				{
					Battle.Judgment.AskIndex += 1;
					continue;
				}
				if (!Battle.TrySuspendForDecision(
					Entry.OwnerSeat,
					EHeroKillRequestKind::JudgmentModify,
					Battle.Judgment.EventId,
					{ TEXT("Modify"), TEXT("Pass") },
					OutError))
				{
					return false;
				}
				Battle.OpenRequest.JudgmentEntityCardId = Battle.Judgment.CurrentFlippedEntityId;
				Battle.OpenRequest.JudgmentSourceKind = Battle.Judgment.SourceKind;
				Battle.OpenRequest.JudgmentSourceId = Battle.Judgment.SourceId;
				Battle.OpenRequest.JudgmentModifySourceId = Entry.SourceId;
				return true;
			}
			Battle.Judgment.Step = 3;
			continue;
		}

		// 第 4 步：按实际判定者有效花色求值（不改实体牌面），并处理最终牌去向。
		if (Battle.Judgment.Step == 3)
		{
			const FHeroKillEntityCard* FinalCard = Battle.Zones.FindEntityCard(Battle.Judgment.CurrentFlippedEntityId);
			const bool bMatched = FinalCard != nullptr
				&& PredicateMatchesWithSuit(*FinalCard, Battle.Judgment.Predicate, Battle.Judgment.EffectiveSuitOverride);
			Battle.Judgment.OutcomeStatus = static_cast<uint8>(
				bMatched ? EHeroKillJudgmentStatus::Success : EHeroKillJudgmentStatus::Fail);
			if (!bMatched)
			{
				Battle.JudgmentFailureCount += 1;
			}
			Battle.LastJudgmentStatus = Battle.Judgment.OutcomeStatus;
			Battle.LastJudgmentReason.Reset();

			const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(Battle.Judgment.EventId);
			if (Battle.Judgment.bAllowTakeFinalCard && Battle.IsValidSeat(Battle.Judgment.TakeTargetSeat)
				&& StillThere.Contains(Battle.Judgment.CurrentFlippedEntityId))
			{
				// 支持直接将最终判定牌收入手牌（B201/B327/B407/B408），取走后跳过默认弃置。
				if (!MoveOne(Battle, Battle.Judgment.CurrentFlippedEntityId,
					FHeroKillCardLocation::MakeSettlement(Battle.Judgment.EventId),
					FHeroKillCardLocation::MakeHand(Battle.Judgment.TakeTargetSeat),
					Battle.Judgment.EventId, TEXT("JudgmentTakeFinal"), OutError))
				{
					return false;
				}
			}
			else
			{
				for (const int32 CardId : StillThere)
				{
					if (!MoveOne(Battle, CardId,
						FHeroKillCardLocation::MakeSettlement(Battle.Judgment.EventId),
						FHeroKillCardLocation::MakeDiscardPile(),
						Battle.Judgment.EventId, TEXT("JudgmentFinish"), OutError))
					{
						return false;
					}
				}
			}
			Battle.Judgment.Step = 4;
			continue;
		}

		// Step == 4：收尾并弹出判定帧。
		return FinishInteractiveJudgment(Battle, OutError);
	}
	OutError.Reset();
	return true;
}

bool FHeroKillJudgment::ContinueAfterBeforeCancelResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	if (Response.ChosenAction == TEXT("Cancel"))
	{
		Battle.Judgment.bCancelledBeforeFlip = true;
		Battle.Judgment.OutcomeStatus = 3; // 翻牌前已取消（Cancelled）
		// 按来源类型应用取消语义：延时牌留置、技能来源封锁至回合末、防具仅本次机会禁重判。
		if (Battle.Judgment.SourceKind == EHeroKillJudgmentSourceKind::Skill)
		{
			const FString Key = FString::Printf(TEXT("%d:%s"), Battle.Judgment.JudgeSeat, *Battle.Judgment.SourceId);
			Battle.DisabledJudgmentSourcesThisTurn.Add(Key);
		}
		else if (Battle.Judgment.SourceKind == EHeroKillJudgmentSourceKind::Armor)
		{
			if (Battle.Strike.bActive)
			{
				Battle.Strike.TargetMarks.bArmorJudgeConsumedThisOpportunity = true;
			}
			Battle.ArmorJudgeCancelCount += 1;
		}
		Battle.Judgment.Step = 4;
		return FinishInteractiveJudgment(Battle, OutError);
	}

	Battle.Judgment.AskIndex += 1;
	return ResumeInteractiveJudgment(Battle, OutError);
}

bool FHeroKillJudgment::ContinueAfterModifyResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	if (Response.ChosenAction == TEXT("Modify"))
	{
		const int32 OldCardId = Battle.Judgment.CurrentFlippedEntityId;
		const int32 NewCardId = Response.EntityCardId;
		const FHeroKillEntityCard* NewCard = Battle.Zones.FindEntityCard(NewCardId);
		if (NewCard == nullptr)
		{
			OutError = TEXT("改判实体牌不存在");
			return false;
		}
		// 1. 旧牌立即弃置。
		if (OldCardId > 0)
		{
			const FHeroKillEntityCard* OldCard = Battle.Zones.FindEntityCard(OldCardId);
			if (OldCard != nullptr && OldCard->Location == FHeroKillCardLocation::MakeSettlement(Battle.Judgment.EventId))
			{
				if (!MoveOne(Battle, OldCardId, OldCard->Location, FHeroKillCardLocation::MakeDiscardPile(),
					Battle.Judgment.EventId, TEXT("JudgmentReplaceDiscard"), OutError))
				{
					return false;
				}
			}
		}
		// 2. 新牌从手牌或装备区进入本判定结算区（装备区离区走 MoveCardsWithEquipment 立即失效）。
		if (!MoveOne(Battle, NewCardId, NewCard->Location,
			FHeroKillCardLocation::MakeSettlement(Battle.Judgment.EventId),
			Battle.Judgment.EventId, TEXT("JudgmentModifyPlace"), OutError))
		{
			return false;
		}
		Battle.Judgment.CurrentFlippedEntityId = NewCardId;
		// S28A-R1-06：以“持有者座位 + 独立来源标识”记录已用来源（支持同席双来源与异席同名来源）。
		FString EffectiveSourceId = Response.ChosenBranch;
		if (EffectiveSourceId.IsEmpty() && Battle.Judgment.ModifyAskOrder.IsValidIndex(Battle.Judgment.AskIndex))
		{
			EffectiveSourceId = Battle.Judgment.ModifyAskOrder[Battle.Judgment.AskIndex].SourceId;
		}
		const FString SourceKey = MakeJudgmentModifySourceKey(Response.ResponderSeat, EffectiveSourceId);
		Battle.Judgment.ModifiedSources.Add(SourceKey);
		Battle.bRoundProgress = true;
	}

	Battle.Judgment.AskIndex += 1;
	return ResumeInteractiveJudgment(Battle, OutError);
}

bool FHeroKillJudgment::FinishInteractiveJudgment(FHeroKillBattle& Battle, FString& OutError)
{
	const uint64 EventId = Battle.Judgment.EventId;
	const uint8 Outcome = Battle.Judgment.OutcomeStatus;
	const int32 ResultCardId = Battle.Judgment.CurrentFlippedEntityId;
	const uint64 ParentDelayedEventId = Battle.Judgment.ParentDelayedEventId;
	const bool bHasParentDelayed = (ParentDelayedEventId != 0ULL && Battle.DelayedActive.bActive && Battle.DelayedActive.EventId == ParentDelayedEventId);

	if (bHasParentDelayed)
	{
		Battle.DelayedActive.JudgmentStatus = Outcome;
		Battle.DelayedActive.JudgmentResultCardId = ResultCardId;
	}

	Battle.Judgment.Reset();
	if (Battle.SuspendedJudgments.Num() > 0)
	{
		Battle.Judgment = Battle.SuspendedJudgments.Pop();
	}

	if (Battle.EventStack.Num() >= 2 && Battle.EventStack.Last().EventId == EventId)
	{
		if (!Battle.TryPopChildEventWithOutcome(Outcome, OutError))
		{
			return false;
		}
		return Battle.ResumeTopFrame(OutError);
	}
	if (Battle.EventStack.Num() == 1 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}
