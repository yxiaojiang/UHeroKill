// 版权与工程归属：HeroKill
// 职责：实现伤害修正流水线、濒死求救和死亡离场。
// 依赖：HeroKillDamagePlay.h、HeroKillBattle.h、HeroKillStrikePlay.h。移牌只走 MoveCards。
// 生命周期边界：最终伤害为 0 时不改体力和伤害后计数。濒死结束前不派发伤害后事件。

#include "Effects/HeroKillDamagePlay.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillTrickPlay.h"

bool FHeroKillDamagePlay::MoveOne(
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

	void FHeroKillDamagePlay::DispatchPostDamage(FHeroKillBattle& Battle)
	{
		Battle.PostDamageDispatchCount += 1;
	}

	bool FHeroKillDamagePlay::EnsureDamageParent(FHeroKillBattle& Battle, FString& OutError)
	{
		if (Battle.EventStack.Num() > 0)
		{
			return true;
		}
		// 没有父事件时先放一根伤害帧，濒死子流程才有地方挂，也才能在救回后续上。
		FHeroKillEventFrame Frame;
		Frame.EventId = Battle.NextEventId;
		Frame.ParentEventId = 0ULL;
		Battle.EventStack.Add(Frame);
		Battle.NextEventId += 1ULL;
		Battle.bDamageRootOwned = true;
		Battle.DamageRootEventId = Frame.EventId;
		OutError.Reset();
		return true;
	}

	bool FHeroKillDamagePlay::AskRescue(FHeroKillBattle& Battle, FString& OutError)
	{
		return Battle.TrySuspendForDecision(Battle.DyingAskSeat, { TEXT("Rescue"), TEXT("Pass") }, OutError);
	}

	bool FHeroKillDamagePlay::FinishParent(FHeroKillBattle& Battle, bool bDispatchPostDamage, FString& OutError)
	{
		if (!Battle.TryPopChildEvent(OutError))
		{
			return false;
		}
		Battle.bDyingActive = false;
		if (bDispatchPostDamage)
		{
			// 子事件已经把父游标还回去。伤害后事件属于父事件的后续，死亡离场不走这里。
			DispatchPostDamage(Battle);
		}
		if (!FHeroKillStrikePlay::TryCompleteAfterDamage(Battle, OutError))
		{
			return false;
		}
		if (Battle.bDamageRootOwned && Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == Battle.DamageRootEventId)
		{
			Battle.EventStack.Pop();
		}
		Battle.bDamageRootOwned = false;
		if (Battle.bTrickWaitingDamage && !FHeroKillTrickPlay::ContinueAfterDamage(Battle, OutError))
		{
			return false;
		}
		return true;
	}

	bool FHeroKillDamagePlay::ClearSeatZones(FHeroKillBattle& Battle, int32 Seat, FString& OutError)
	{
		TArray<int32> CardIds;
		CardIds.Append(Battle.Zones.GetHandCards(Seat));
		CardIds.Append(Battle.Zones.GetJudgmentCards(Seat));
		CardIds.Append(Battle.Zones.GetAllEquipmentCards(Seat));
		for (const int32 CardId : CardIds)
		{
			const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardId);
			if (Card == nullptr)
			{
				continue;
			}
			if (!MoveOne(Battle, CardId, Card->Location, FHeroKillCardLocation::MakeDiscardPile(), Battle.DyingEventId, TEXT("DeathLeave"), OutError))
			{
				return false;
			}
		}
		return true;
	}

int32 FHeroKillDamagePlay::ComputeFinalDamage(int32 BaseDamage, int32 SourceModifier, int32 TargetModifier)
{
	// 顺序固定：基础，然后来源侧，然后目标侧。减伤可以把结果打到 0 以下，这里再托住。
	return FMath::Max(0, BaseDamage + SourceModifier + TargetModifier);
}

bool FHeroKillDamagePlay::TryArmStrike(
	FHeroKillBattle& Battle,
	int32 SourceModifier,
	int32 TargetModifier,
	const TArray<FString>& RescueCardIds,
	FString& OutError)
{
	if (!Battle.bStrikeActive || Battle.bDyingActive || Battle.GetOpenRequest() == nullptr)
	{
		OutError = TEXT("没有正在等待防御的进攻");
		return false;
	}
	Battle.StrikeSourceModifier = SourceModifier;
	Battle.StrikeTargetModifier = TargetModifier;
	Battle.StrikeRescueCardIds = RescueCardIds;
	OutError.Reset();
	return true;
}

bool FHeroKillDamagePlay::TrySettleDeathOutcome(FHeroKillBattle& Battle, FString& OutError)
{
	bool bSomeoneDead = false;
	for (int32 Seat = 0; Seat < 2; ++Seat)
	{
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player == nullptr || !Player->bAlive)
		{
			bSomeoneDead = true;
		}
	}
	if (!bSomeoneDead)
	{
		OutError = TEXT("还没有人死亡离场");
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("终局已经结算过");
		return false;
	}
	Battle.MatchOutcome = Battle.EvaluateRoundEnd();
	Battle.DeathOutcomeAssignmentCount += 1;
	OutError.Reset();
	return true;
}

bool FHeroKillDamagePlay::Apply(FHeroKillBattle& Battle, const FHeroKillDamageRequest& Request, FString& OutError)
{
	if (Battle.bDyingActive)
	{
		OutError = TEXT("已有未结束的濒死求救");
		return false;
	}
	FHeroKillPlayerState* Target = Battle.FindPlayerMutable(Request.TargetSeat);
	if (Target == nullptr)
	{
		OutError = TEXT("受伤座位不存在");
		return false;
	}
	if (!Target->bAlive)
	{
		OutError = TEXT("目标已经死亡");
		return false;
	}
	const int32 FinalDamage = ComputeFinalDamage(Request.BaseDamage, Request.SourceModifier, Request.TargetModifier);
	if (FinalDamage == 0)
	{
		// 减到 0 就停。不扣血，也不派发造成或受到伤害后的事件。
		OutError.Reset();
		return true;
	}
	const int32 NextHp = Target->CurrentHp - FinalDamage;
	Target->ApplyResolutionHp(NextHp, true);
	Battle.bRoundProgress = true;
	if (NextHp > 0)
	{
		DispatchPostDamage(Battle);
		OutError.Reset();
		return true;
	}

	if (!EnsureDamageParent(Battle, OutError))
	{
		return false;
	}
	if (!Battle.TrySetResumeCursor(Battle.EventStack.Last().EventId, 1, OutError))
	{
		return false;
	}
	if (!Battle.TryPushChildEvent(OutError))
	{
		return false;
	}
	Battle.bDyingActive = true;
	Battle.DyingSeat = Request.TargetSeat;
	Battle.DyingEventId = Battle.EventStack.Last().EventId;
	Battle.DyingConsecutivePasses = 0;
	Battle.StrikeRescueCardIds = Request.RescueCardIds;
	Battle.DyingAskSeat = Battle.ActiveSeat == 0 || Battle.ActiveSeat == 1 ? Battle.ActiveSeat : 0;
	return AskRescue(Battle, OutError);
}

bool FHeroKillDamagePlay::TryAnswerRescue(FHeroKillBattle& Battle, const FString& ChosenAction, int32 RescueCardId, FString& OutError)
{
	if (!Battle.bDyingActive || Battle.GetOpenRequest() == nullptr)
	{
		OutError = TEXT("没有正在进行的濒死求救");
		return false;
	}
	const FHeroKillDecisionRequest& Request = *Battle.GetOpenRequest();
	const int32 Responder = Request.ResponderSeat;
	FHeroKillPlayerState* DyingPlayer = Battle.FindPlayerMutable(Battle.DyingSeat);
	if (DyingPlayer == nullptr)
	{
		OutError = TEXT("濒死座位不存在");
		return false;
	}

	if (ChosenAction == TEXT("Rescue"))
	{
		const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(RescueCardId);
		if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Responder))
		{
			OutError = TEXT("救援牌不在当前响应者手牌中");
			return false;
		}
		if (Battle.StrikeRescueCardIds.Num() == 0 || !Battle.StrikeRescueCardIds.Contains(Card->CardId))
		{
			OutError = TEXT("这张牌不能用于求救");
			return false;
		}
		if (!MoveOne(
			Battle,
			RescueCardId,
			Card->Location,
			FHeroKillCardLocation::MakeSettlement(Battle.DyingEventId),
			Battle.DyingEventId,
			TEXT("Rescue"),
			OutError))
		{
			return false;
		}
		if (!MoveOne(
			Battle,
			RescueCardId,
			FHeroKillCardLocation::MakeSettlement(Battle.DyingEventId),
			FHeroKillCardLocation::MakeDiscardPile(),
			Battle.DyingEventId,
			TEXT("RescueFinish"),
			OutError))
		{
			return false;
		}
		if (!Battle.TrySubmitDecision(Battle.BattleId, Request.RequestSeq, Responder, TEXT("Rescue"), OutError))
		{
			return false;
		}
		const int32 NextHp = FMath::Min(DyingPlayer->MaxHp, DyingPlayer->CurrentHp + 1);
		DyingPlayer->ApplyResolutionHp(NextHp, true);
		Battle.bRoundProgress = true;
		Battle.DyingConsecutivePasses = 0;
		if (NextHp > 0)
		{
			return FinishParent(Battle, true, OutError);
		}
		Battle.DyingAskSeat = (Responder + 1) % 2;
		return AskRescue(Battle, OutError);
	}

	if (ChosenAction != TEXT("Pass"))
	{
		OutError = TEXT("求救响应只能是 Rescue 或 Pass");
		return false;
	}
	if (!Battle.TrySubmitDecision(Battle.BattleId, Request.RequestSeq, Responder, TEXT("Pass"), OutError))
	{
		return false;
	}
	Battle.DyingConsecutivePasses += 1;
	if (Battle.DyingConsecutivePasses >= 2)
	{
		// 从当前行动者数起的一圈都放弃了，才算无人救回。
		if (!ClearSeatZones(Battle, Battle.DyingSeat, OutError))
		{
			return false;
		}
		DyingPlayer->ApplyResolutionHp(0, false);
		Battle.bRoundProgress = true;
		const bool bFinished = FinishParent(Battle, false, OutError);
		if (!bFinished)
		{
			return false;
		}
		FString SettleError;
		if (Battle.MatchOutcome == EHeroKillMatchOutcome::None)
		{
			TrySettleDeathOutcome(Battle, SettleError);
		}
		return true;
	}
	Battle.DyingAskSeat = (Responder + 1) % 2;
	return AskRescue(Battle, OutError);
}
