// 版权与工程归属：HeroKill
// 职责：实现多目标抵消、死亡跳过和结算底牌防误弃。
// 依赖：HeroKillTrickPlay.h、HeroKillBattle.h、区域效果和伤害流水线。
// 生命周期边界：询问失败不关请求、不扣抵消牌。收尾不抢回已经离开结算区的牌。

#include "Effects/HeroKillTrickPlay.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillZoneEffects.h"

namespace
{
	int32 EffectSeatOf(const int32 AskedSeat, const int32 StoredSeat)
	{
		return StoredSeat < 0 ? AskedSeat : StoredSeat;
	}
}

bool FHeroKillTrickPlay::TryFinishSettlement(
	FHeroKillBattle& Battle,
	uint64 EventId,
	const TArray<int32>& OriginalBaseCardIds,
	FString& OutError)
{
	const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(EventId);
	for (const int32 CardId : OriginalBaseCardIds)
	{
		if (!StillThere.Contains(CardId))
		{
			// 子事件已经把底牌拿走。这里不能再按事件号把它弃掉。
			Battle.SettlementSkipNotes.Add(FString::Printf(
				TEXT("实体牌 %d 已不在事件 %llu 的结算区，跳过默认弃置"),
				CardId,
				EventId));
			continue;
		}
		FHeroKillCardMoveBatchRequest Request;
		Request.BatchEventId = EventId;
		Request.ReasonTag = TEXT("TrickFinish");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Request.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
	}
	OutError.Reset();
	return true;
}

bool FHeroKillTrickPlay::TryBegin(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	const TArray<FHeroKillTrickTarget>& Targets,
	const TArray<FString>& NullifyCardIds,
	FString& OutError)
{
	if (Battle.bTrickActive || Battle.bDyingActive)
	{
		OutError = TEXT("已有未结束的锦囊或濒死");
		return false;
	}
	if (Targets.Num() == 0)
	{
		OutError = TEXT("至少要有一个目标");
		return false;
	}
	if (!Battle.EnsureActivePlay(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("锦囊"), OutError))
	{
		return false;
	}
	for (const FHeroKillTrickTarget& Target : Targets)
	{
		if ((Target.Seat != 0 && Target.Seat != 1) || (Target.EffectKind != 0 && Target.EffectKind != 1) || Target.Amount <= 0)
		{
			OutError = TEXT("目标、效果或数量不合法");
			return false;
		}
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(TrickCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("锦囊不在当前行动方手牌中");
		return false;
	}

	const uint64 EventId = Battle.NextEventId;
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = EventId;
	Request.ReasonTag = TEXT("Trick");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = TrickCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.ParentEventId = Battle.EventStack.Num() > 0 ? Battle.EventStack.Last().EventId : 0ULL;
	Battle.EventStack.Add(Frame);
	Battle.NextEventId = EventId + 1ULL;
	Battle.bRoundProgress = true;
	Battle.bTrickActive = true;
	Battle.bTrickWaitingDamage = false;
	Battle.TrickEventId = EventId;
	Battle.TrickCardId = TrickCardId;
	Battle.TrickCursor = 0;
	Battle.TrickNullifyCardIds = NullifyCardIds;
	Battle.TrickSkipNotes.Reset();
	Battle.SettlementSkipNotes.Reset();
	Battle.TrickTargetSeats.Reset();
	Battle.TrickEffectSeats.Reset();
	Battle.TrickEffectAmounts.Reset();
	Battle.TrickEffectKinds.Reset();
	for (int32 Step = 0; Step < 2; ++Step)
	{
		const int32 Seat = (Battle.ActiveSeat + Step) % 2;
		for (const FHeroKillTrickTarget& Target : Targets)
		{
			if (Target.Seat != Seat)
			{
				continue;
			}
			Battle.TrickTargetSeats.Add(Target.Seat);
			Battle.TrickEffectKinds.Add(Target.EffectKind);
			Battle.TrickEffectAmounts.Add(Target.Amount);
			Battle.TrickEffectSeats.Add(Target.EffectSeat);
		}
	}
	return AskOrFinish(Battle, OutError);
}

bool FHeroKillTrickPlay::AskOrFinish(FHeroKillBattle& Battle, FString& OutError)
{
	while (Battle.TrickCursor < Battle.TrickTargetSeats.Num())
	{
		const int32 Seat = Battle.TrickTargetSeats[Battle.TrickCursor];
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player == nullptr || !Player->bAlive)
		{
			// 前一个目标的结算可能已经让后面的人离场。不再询问，也不执行他的效果。
			Battle.TrickSkipNotes.Add(FString::Printf(TEXT("目标 %d 已死亡或不再合法，跳过"), Seat));
			Battle.TrickCursor += 1;
			continue;
		}
		return Battle.TrySuspendForDecision(Seat, { TEXT("Nullify"), TEXT("Resolve") }, OutError);
	}
	return FinishTrick(Battle, OutError);
}

bool FHeroKillTrickPlay::FinishTrick(FHeroKillBattle& Battle, FString& OutError)
{
	if (!TryFinishSettlement(Battle, Battle.TrickEventId, { Battle.TrickCardId }, OutError))
	{
		return false;
	}
	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == Battle.TrickEventId)
	{
		Battle.EventStack.Pop();
	}
	Battle.bTrickActive = false;
	Battle.bTrickWaitingDamage = false;
	return true;
}

bool FHeroKillTrickPlay::ContinueAfterDamage(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.bTrickActive || !Battle.bTrickWaitingDamage)
	{
		OutError = TEXT("没有等待伤害收尾的锦囊");
		return false;
	}
	Battle.bTrickWaitingDamage = false;
	Battle.TrickCursor += 1;
	return AskOrFinish(Battle, OutError);
}

bool FHeroKillTrickPlay::TryAnswer(FHeroKillBattle& Battle, const FString& ChosenAction, int32 NullifyCardId, FString& OutError)
{
	if (!Battle.bTrickActive || Battle.bTrickWaitingDamage || Battle.GetOpenRequest() == nullptr)
	{
		OutError = TEXT("没有正在等待抵消的锦囊");
		return false;
	}
	if (Battle.TrickCursor < 0 || Battle.TrickCursor >= Battle.TrickTargetSeats.Num())
	{
		OutError = TEXT("锦囊目标游标已经越界");
		return false;
	}
	const FHeroKillDecisionRequest& Request = *Battle.GetOpenRequest();
	const int32 Index = Battle.TrickCursor;
	const int32 AskedSeat = Battle.TrickTargetSeats[Index];

	if (ChosenAction == TEXT("Nullify"))
	{
		const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(NullifyCardId);
		if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(AskedSeat))
		{
			OutError = TEXT("抵消牌不在当前目标手牌中");
			return false;
		}
		if (Battle.TrickNullifyCardIds.Num() == 0 || !Battle.TrickNullifyCardIds.Contains(Card->CardId))
		{
			OutError = TEXT("这张牌不能抵消该锦囊");
			return false;
		}
		if (!Battle.TryPushChildEvent(OutError))
		{
			return false;
		}
		const uint64 ChildEventId = Battle.EventStack.Last().EventId;
		FHeroKillCardMoveBatchRequest MoveRequest;
		MoveRequest.BatchEventId = ChildEventId;
		MoveRequest.ReasonTag = TEXT("Nullify");
		FHeroKillCardMoveItem ToSettlement;
		ToSettlement.EntityCardId = NullifyCardId;
		ToSettlement.FromLocation = Card->Location;
		ToSettlement.ToLocation = FHeroKillCardLocation::MakeSettlement(ChildEventId);
		ToSettlement.InsertPosition = EHeroKillZoneInsertPosition::Back;
		MoveRequest.Items.Add(ToSettlement);
		FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(MoveRequest);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		MoveRequest.Items[0].FromLocation = FHeroKillCardLocation::MakeSettlement(ChildEventId);
		MoveRequest.Items[0].ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveRequest.ReasonTag = TEXT("NullifyFinish");
		Moved = Battle.Zones.MoveCards(MoveRequest);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		if (!Battle.TryPopChildEvent(OutError))
		{
			return false;
		}
		if (!Battle.TrySubmitDecision(Battle.BattleId, Request.RequestSeq, AskedSeat, TEXT("Nullify"), OutError))
		{
			return false;
		}
		// 被抵消的目标不做摸牌或伤害。费用牌和抵消牌都在收尾或上面的子结算里进弃牌堆。
		Battle.TrickCursor += 1;
		return AskOrFinish(Battle, OutError);
	}

	if (ChosenAction != TEXT("Resolve"))
	{
		OutError = TEXT("锦囊响应只能是 Nullify 或 Resolve");
		return false;
	}
	if (!Battle.TrySubmitDecision(Battle.BattleId, Request.RequestSeq, AskedSeat, TEXT("Resolve"), OutError))
	{
		return false;
	}

	const int32 EffectSeat = EffectSeatOf(AskedSeat, Battle.TrickEffectSeats[Index]);
	const FHeroKillPlayerState* EffectPlayer = Battle.FindPlayer(EffectSeat);
	if (EffectPlayer == nullptr || !EffectPlayer->bAlive)
	{
		Battle.TrickSkipNotes.Add(FString::Printf(TEXT("目标 %d 的效果座位已死亡，跳过效果"), AskedSeat));
		Battle.TrickCursor += 1;
		return AskOrFinish(Battle, OutError);
	}
	if (Battle.TrickEffectKinds[Index] == 0)
	{
		const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(
			Battle,
			EffectSeat,
			Battle.TrickEffectAmounts[Index],
			Battle.TrickEventId);
		if (!Drawn.bSuccess)
		{
			OutError = Drawn.ErrorReason;
			return false;
		}
	}
	else
	{
		FHeroKillDamageRequest Damage;
		Damage.SourceSeat = Battle.ActiveSeat;
		Damage.TargetSeat = EffectSeat;
		Damage.BaseDamage = Battle.TrickEffectAmounts[Index];
		if (!FHeroKillDamagePlay::Apply(Battle, Damage, OutError))
		{
			return false;
		}
		if (Battle.IsDying())
		{
			// 等求救结束再问下一家。现在不能把游标拨过去，否则死人判定会提前发生。
			Battle.bTrickWaitingDamage = true;
			return true;
		}
	}
	Battle.TrickCursor += 1;
	return AskOrFinish(Battle, OutError);
}
