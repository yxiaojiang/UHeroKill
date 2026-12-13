// 版权与工程归属：HeroKill
// 职责：实现基础杀牌的校验、锁定结算、防御响应和按事件号收尾。
// 依赖：HeroKillBattle.h、HeroKillStrikePlay.h。牌的移动只走 MoveCards。
// 生命周期边界：校验失败不改牌和栈。放弃防御只扣基础伤害，不进入濒死或增减伤。

#include "Effects/HeroKillStrikePlay.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillDamagePlay.h"

bool FHeroKillStrikePlay::MoveOne(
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

bool FHeroKillStrikePlay::FinishAttackCards(FHeroKillBattle& Battle, FString& OutError)
{
	const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(Battle.StrikeEventId);
	for (const int32 CardId : StillThere)
	{
		// 只弃仍挂在本事件结算区的进攻底牌。中途被拿走的牌不在这个列表里。
		if (!MoveOne(
			Battle,
			CardId,
			FHeroKillCardLocation::MakeSettlement(Battle.StrikeEventId),
			FHeroKillCardLocation::MakeDiscardPile(),
			Battle.StrikeEventId,
			TEXT("StrikeFinish"),
			OutError))
		{
			return false;
		}
	}
	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == Battle.StrikeEventId)
	{
		Battle.EventStack.Pop();
	}
	Battle.bStrikeActive = false;
	return true;
}

bool FHeroKillStrikePlay::TryBegin(
	FHeroKillBattle& Battle,
	int32 AttackCardId,
	int32 DefenderSeat,
	int32 BaseDamage,
	const TArray<FString>& ResponseCardIds,
	const FHeroKillDistanceInput& Distance,
	int32 LimitPerTurn,
	FString& OutError)
{
	if (Battle.bStrikeActive)
	{
		OutError = TEXT("已有未完成的进攻");
		return false;
	}
	if (BaseDamage <= 0)
	{
		OutError = TEXT("基础伤害必须大于 0");
		return false;
	}
	if (!Battle.EnsureActivePlay(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("进攻"), OutError))
	{
		return false;
	}

	const FHeroKillPlayerState* Defender = Battle.FindPlayer(DefenderSeat);
	FHeroKillTargetCheckInput TargetInput;
	TargetInput.ActorSeat = Battle.ActiveSeat;
	TargetInput.TargetSeats.Add(DefenderSeat);
	TargetInput.TargetAlive.Add(Defender != nullptr && Defender->bAlive);
	TargetInput.MinTargets = 1;
	TargetInput.MaxTargets = 1;
	TargetInput.bAllowSelf = false;
	TargetInput.UsesThisTurn = Battle.StrikeUsesThisTurn;
	TargetInput.LimitPerTurn = LimitPerTurn;
	const FHeroKillTargetCheckResult TargetResult = FHeroKillCombatRules::CheckTargets(TargetInput);
	if (!TargetResult.bOk)
	{
		OutError = TargetResult.Error;
		return false;
	}
	if (!FHeroKillCombatRules::IsWithinAttackRange(Distance))
	{
		OutError = TEXT("目标超出攻击距离");
		return false;
	}

	const FHeroKillEntityCard* AttackCard = Battle.Zones.FindEntityCard(AttackCardId);
	if (AttackCard == nullptr || AttackCard->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("进攻牌不在当前行动方手牌中");
		return false;
	}

	const uint64 EventId = Battle.NextEventId;
	if (!FHeroKillStrikePlay::MoveOne(
		Battle,
		AttackCardId,
		FHeroKillCardLocation::MakeHand(Battle.ActiveSeat),
		FHeroKillCardLocation::MakeSettlement(EventId),
		EventId,
		TEXT("Strike"),
		OutError))
	{
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.ParentEventId = Battle.EventStack.Num() > 0 ? Battle.EventStack.Last().EventId : 0ULL;
	Battle.EventStack.Add(Frame);
	Battle.NextEventId = EventId + 1ULL;
	Battle.bRoundProgress = true;
	Battle.StrikeUsesThisTurn += 1;
	Battle.bStrikeActive = true;
	Battle.StrikeEventId = EventId;
	Battle.StrikeAttackerSeat = Battle.ActiveSeat;
	Battle.StrikeDefenderSeat = DefenderSeat;
	Battle.StrikeCardId = AttackCardId;
	Battle.StrikeBaseDamage = BaseDamage;
	Battle.StrikeSourceModifier = 0;
	Battle.StrikeTargetModifier = 0;
	Battle.StrikeResponseCardIds = ResponseCardIds;
	Battle.StrikeRescueCardIds.Reset();

	if (!Battle.TrySuspendForDecision(DefenderSeat, { TEXT("Defend"), TEXT("Pass") }, OutError))
	{
		return false;
	}
	return true;
}

bool FHeroKillStrikePlay::TryCompleteAfterDamage(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.bStrikeActive)
	{
		return true;
	}
	return FinishAttackCards(Battle, OutError);
}

bool FHeroKillStrikePlay::TryRespond(FHeroKillBattle& Battle, const FString& ChosenAction, int32 DefenseCardId, FString& OutError)
{
	if (!Battle.bStrikeActive || Battle.GetOpenRequest() == nullptr)
	{
		OutError = TEXT("没有等待防御的进攻");
		return false;
	}
	const int32 DefenderSeat = Battle.StrikeDefenderSeat;
	const FHeroKillPlayerState* Defender = Battle.FindPlayer(DefenderSeat);
	if (Defender == nullptr)
	{
		OutError = TEXT("防御座位不存在");
		return false;
	}

	if (ChosenAction == TEXT("Pass"))
	{
		if (!Battle.TrySubmitDecision(Battle.BattleId, Battle.GetOpenRequest()->RequestSeq, DefenderSeat, TEXT("Pass"), OutError))
		{
			return false;
		}
		// 放弃防御走同一条伤害流水线。这里不再直接扣基础伤害，避免和增减伤、濒死各算一次。
		FHeroKillDamageRequest Damage;
		Damage.SourceSeat = Battle.StrikeAttackerSeat;
		Damage.TargetSeat = DefenderSeat;
		Damage.BaseDamage = Battle.StrikeBaseDamage;
		Damage.SourceModifier = Battle.StrikeSourceModifier;
		Damage.TargetModifier = Battle.StrikeTargetModifier;
		Damage.RescueCardIds = Battle.StrikeRescueCardIds;
		if (!FHeroKillDamagePlay::Apply(Battle, Damage, OutError))
		{
			return false;
		}
		if (Battle.IsDying())
		{
			return true;
		}
		return FHeroKillStrikePlay::FinishAttackCards(Battle, OutError);
	}

	if (ChosenAction != TEXT("Defend"))
	{
		OutError = TEXT("防御响应只能是 Defend 或 Pass");
		return false;
	}

	const FHeroKillEntityCard* DefenseCard = Battle.Zones.FindEntityCard(DefenseCardId);
	if (DefenseCard == nullptr || DefenseCard->Location != FHeroKillCardLocation::MakeHand(DefenderSeat))
	{
		OutError = TEXT("防御牌不在目标手牌中");
		return false;
	}
	if (Battle.StrikeResponseCardIds.Num() > 0 && !Battle.StrikeResponseCardIds.Contains(DefenseCard->CardId))
	{
		OutError = TEXT("这张牌不能响应该次进攻");
		return false;
	}

	const uint64 RequestSeq = Battle.GetOpenRequest()->RequestSeq;
	if (!Battle.TryPushChildEvent(OutError))
	{
		return false;
	}
	const uint64 ChildEventId = Battle.EventStack.Last().EventId;
	if (!FHeroKillStrikePlay::MoveOne(
		Battle,
		DefenseCardId,
		FHeroKillCardLocation::MakeHand(DefenderSeat),
		FHeroKillCardLocation::MakeSettlement(ChildEventId),
		ChildEventId,
		TEXT("Defend"),
		OutError))
	{
		return false;
	}
	if (!FHeroKillStrikePlay::MoveOne(
		Battle,
		DefenseCardId,
		FHeroKillCardLocation::MakeSettlement(ChildEventId),
		FHeroKillCardLocation::MakeDiscardPile(),
		ChildEventId,
		TEXT("DefendFinish"),
		OutError))
	{
		return false;
	}
	if (!Battle.TryPopChildEvent(OutError))
	{
		return false;
	}
	if (!Battle.TrySubmitDecision(Battle.BattleId, RequestSeq, DefenderSeat, TEXT("Defend"), OutError))
	{
		return false;
	}
	return FHeroKillStrikePlay::FinishAttackCards(Battle, OutError);
}
