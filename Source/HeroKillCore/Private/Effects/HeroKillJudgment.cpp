// 版权与工程归属：HeroKill
// 职责：实现判定翻牌。摸牌堆非空时优先直翻原牌顶且不消费洗牌流；摸空且允许回收时仅回收弃牌堆重洗再翻；
//       双空或禁回收返回 NoJudgmentCard 且不计失败。
// 依赖：HeroKillJudgment.h、HeroKillBattle.h。跨区移动只走 MoveCards。
// 生命周期边界：实际翻牌计入轮内进展与事件预算；已写状态后移牌失败走内部故障封口。

#include "Effects/HeroKillJudgment.h"

#include "Battle/HeroKillBattle.h"

namespace
{
	bool PredicateMatches(const FHeroKillEntityCard& Card, const FHeroKillJudgmentPredicate& Predicate)
	{
		if (Predicate.bMatchSuit && !FHeroKillCardAttributeRules::MatchesConcreteSuit(Card.Suit, Predicate.Suit))
		{
			return false;
		}
		if (Predicate.bMatchColor && !FHeroKillCardAttributeRules::MatchesConcreteColor(Card.GetColor(), Predicate.Color))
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
	const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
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
			// 双堆皆空：返回 NoJudgmentCard，不计入失败，也不重试。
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
			// 摸牌堆已空且规则禁止回收：不触碰弃牌堆，直接返回 NoJudgmentCard。
			OutResult.Status = EHeroKillJudgmentStatus::NoJudgmentCard;
			OutResult.Reason = TEXT("摸牌堆已空且规则禁止回收弃牌堆，无牌可翻");
			OutResult.bCountedAsFailure = false;
			Battle.LastJudgmentStatus = static_cast<uint8>(OutResult.Status);
			Battle.LastJudgmentReason = OutResult.Reason;
			OutError.Reset();
			return true;
		}
	}

	// 先检事件预算并分配 EventId，再执行回收、洗牌或翻牌移牌。
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}

	if (bNeedRecycle)
	{
		// 仅回收弃牌堆并重洗转入摸牌堆，手牌/结算/装备/判定/移出五区严格隔离。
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
		const FHeroKillCardMoveResult Recycled = Battle.Zones.MoveCards(RecycleRequest);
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
	// 实际翻牌属于有效移牌，必须计入本轮进展。
	Battle.bRoundProgress = true;

	const FHeroKillEntityCard* Flipped = Battle.Zones.FindEntityCard(FlippedId);
	const bool bMatched = Flipped != nullptr && PredicateMatches(*Flipped, Predicate);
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
