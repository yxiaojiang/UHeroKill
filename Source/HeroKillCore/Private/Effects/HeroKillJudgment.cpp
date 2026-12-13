// 版权与工程归属：HeroKill
// 职责：实现判定翻牌。双堆皆空直接返回 NoJudgmentCard，不回收、不重试。
// 依赖：HeroKillJudgment.h、HeroKillBattle.h。跨区移动只走 MoveCards。
// 生命周期边界：失败的移牌不留下半张判定牌。无牌时局面不变。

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
	if (!Predicate.bMatchSuit && !Predicate.bMatchColor && !Predicate.bMatchRank)
	{
		OutError = TEXT("判定谓词至少要限制花色、颜色或点数");
		return false;
	}
	if (Battle.Zones.GetDrawPile().Num() == 0 && Battle.Zones.GetDiscardPile().Num() == 0)
	{
		// 双堆皆空。这次不是判定失败，也不再翻第二张。
		OutResult.Status = EHeroKillJudgmentStatus::NoJudgmentCard;
		OutResult.Reason = TEXT("摸牌堆和弃牌堆都空，无牌可翻");
		OutResult.bCountedAsFailure = false;
		Battle.LastJudgmentStatus = static_cast<uint8>(OutResult.Status);
		Battle.LastJudgmentReason = OutResult.Reason;
		OutError.Reset();
		return true;
	}
	if (Battle.Zones.GetDrawPile().Num() == 0)
	{
		// 弃牌堆还有牌，但判定不回收、不重试。仍然没有牌堆顶可翻。
		OutResult.Status = EHeroKillJudgmentStatus::NoJudgmentCard;
		OutResult.Reason = TEXT("摸牌堆没有可翻的牌，判定不回收弃牌堆也不重试");
		OutResult.bCountedAsFailure = false;
		Battle.LastJudgmentStatus = static_cast<uint8>(OutResult.Status);
		Battle.LastJudgmentReason = OutResult.Reason;
		OutError.Reset();
		return true;
	}

	const int32 FlippedId = Battle.Zones.GetDrawPile()[0];
	const uint64 EventId = Battle.NextEventId;
	if (!MoveOne(Battle, FlippedId, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeSettlement(EventId), EventId, TEXT("JudgmentFlip"), OutError))
	{
		return false;
	}
	Battle.NextEventId = EventId + 1ULL;
	const FHeroKillEntityCard* Flipped = Battle.Zones.FindEntityCard(FlippedId);
	const bool bMatched = Flipped != nullptr && PredicateMatches(*Flipped, Predicate);
	const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(EventId);
	for (const int32 CardId : StillThere)
	{
		if (!MoveOne(Battle, CardId, FHeroKillCardLocation::MakeSettlement(EventId), FHeroKillCardLocation::MakeDiscardPile(), EventId, TEXT("JudgmentFinish"), OutError))
		{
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
	OutError.Reset();
	return true;
}
