// 版权与工程归属：HeroKill
// 职责：实现濒死诀别、谪仙与鸩杀，全部按技能效果识别，禁止正式英雄 ID 硬编码。
// 依赖：HeroKillDyingExclusive.h、HeroKillBattle.h、HeroKillDamagePlay.h。
// 生命周期边界：非法提交由预检拒绝；鸩杀只收原生实体药并保留原伤害来源。

#include "Effects/HeroKillDyingExclusive.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Rules/HeroKillCombatRules.h"

bool FHeroKillDyingExclusive::SeatHasDyingEffect(const FHeroKillBattle& Battle, int32 Seat, const TCHAR* HandlerId)
{
	for (const FHeroKillSkillInstance& Instance : Battle.GetSkillRegistry().GetAllInstances())
	{
		if (Instance.OwnerSeat != Seat)
		{
			continue;
		}
		if (!Battle.GetSkillRegistry().IsInstanceAnchoredAndEnabled(Battle, Instance))
		{
			continue;
		}
		const FHeroKillSkillDefinition* Def = Battle.FindSkillDefinition(Instance.DefId);
		if (Def == nullptr || !Def->bEnabled)
		{
			continue;
		}
		for (const FHeroKillEffectSpec& Effect : Def->Effects)
		{
			if (Effect.HandlerId == HandlerId)
			{
				return true;
			}
		}
	}
	return false;
}

void FHeroKillDyingExclusive::AppendPoisonAskSeats(FHeroKillBattle& Battle)
{
	BuildDyingAskOrder(Battle);
}

void FHeroKillDyingExclusive::BuildDyingAskOrder(FHeroKillBattle& Battle)
{
	const FHeroKillPlayerState* DyingPlayer = Battle.FindPlayer(Battle.Dying.DyingSeat);
	if (DyingPlayer == nullptr)
	{
		return;
	}
	Battle.Dying.AskOrder.Reset();
	const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
	const int32 StartSeat = Battle.IsValidSeat(Battle.Dying.RoundStartSeat) ? Battle.Dying.RoundStartSeat : 0;
	for (int32 Step = 0; Step < SeatCount; ++Step)
	{
		const int32 Seat = (StartSeat + Step) % SeatCount;
		const FHeroKillPlayerState* Candidate = Battle.FindPlayer(Seat);
		if (Candidate == nullptr || !Candidate->bAlive)
		{
			continue;
		}
		const bool bAlly = !Battle.IsTeamBattle() || Battle.IsAlliesWith(Seat, Battle.Dying.DyingSeat);
		if (bAlly)
		{
			Battle.Dying.AskOrder.Add(Seat);
			continue;
		}
		if (!SeatHasDyingEffect(Battle, Seat, TEXT("EFF_DYING_POISON")) || Seat == Battle.Dying.DyingSeat)
		{
			continue;
		}
		const FHeroKillDistanceInput Distance = FHeroKillEquipmentPlay::GetDistance(Battle, Seat, Battle.Dying.DyingSeat);
		if (!FHeroKillCombatRules::IsWithinAttackRange(Distance))
		{
			continue;
		}
		Battle.Dying.AskOrder.Add(Seat);
		Battle.Dying.bAskEnemiesInRange = true;
	}
	if (Battle.Dying.AskOrder.IsEmpty())
	{
		Battle.Dying.AskOrder.Add(Battle.Dying.DyingSeat);
	}
}

bool FHeroKillDyingExclusive::TryAskFarewell(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.Dying.bActive || Battle.Dying.bFarewellAsked)
	{
		return false;
	}
	if (!SeatHasDyingEffect(Battle, Battle.Dying.DyingSeat, TEXT("EFF_DYING_FAREWELL")))
	{
		Battle.Dying.bFarewellAsked = true;
		return false;
	}
	Battle.Dying.bFarewellAsked = true;
	return Battle.TrySuspendForDecision(
		Battle.Dying.DyingSeat,
		EHeroKillRequestKind::DyingFarewell,
		Battle.Dying.EventId,
		{ TEXT("Farewell"), TEXT("Pass") },
		OutError);
}

void FHeroKillDyingExclusive::AppendAskActions(const FHeroKillBattle& Battle, TArray<FString>& InOutActions)
{
	if (Battle.Dying.AskSeat == Battle.Dying.DyingSeat
		&& SeatHasDyingEffect(Battle, Battle.Dying.AskSeat, TEXT("EFF_DYING_REVIVE")))
	{
		InOutActions.AddUnique(TEXT("Revive"));
	}
	if (Battle.Dying.AskSeat != Battle.Dying.DyingSeat
		&& SeatHasDyingEffect(Battle, Battle.Dying.AskSeat, TEXT("EFF_DYING_POISON")))
	{
		const FHeroKillDistanceInput Distance = FHeroKillEquipmentPlay::GetDistance(
			Battle, Battle.Dying.AskSeat, Battle.Dying.DyingSeat);
		if (FHeroKillCombatRules::IsWithinAttackRange(Distance))
		{
			InOutActions.AddUnique(TEXT("Poison"));
		}
	}
	const FHeroKillPlayerState* DyingPlayer = Battle.FindPlayer(Battle.Dying.DyingSeat);
	const FHeroKillPlayerState* AskPlayer = Battle.FindPlayer(Battle.Dying.AskSeat);
	if (Battle.IsTeamBattle() && DyingPlayer != nullptr && AskPlayer != nullptr
		&& Battle.Dying.AskSeat != Battle.Dying.DyingSeat
		&& !Battle.IsAlliesWith(Battle.Dying.AskSeat, Battle.Dying.DyingSeat))
	{
		InOutActions.Remove(TEXT("Rescue"));
	}
}

bool FHeroKillDyingExclusive::ContinueFarewell(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	if (Response.ChosenAction == TEXT("Pass"))
	{
		return FHeroKillDamagePlay::ResumeDyingRescue(Battle, OutError);
	}
	const FHeroKillPlayerState* Target = Battle.FindPlayer(Response.ChosenTargetSeat);
	if (Target == nullptr || !Target->bAlive || Response.ChosenTargetSeat == Battle.Dying.DyingSeat)
	{
		OutError = TEXT("诀别目标不存在、已死亡或为自身");
		return false;
	}
	if (Target->Hero.Gender != EHeroKillGender::Male)
	{
		OutError = TEXT("诀别只能指定存活男性");
		return false;
	}

	const int32 DyingSeat = Battle.Dying.DyingSeat;
	FHeroKillPlayerState* DyingPlayer = Battle.FindPlayerMutable(DyingSeat);
	if (DyingPlayer == nullptr)
	{
		OutError = TEXT("濒死座位不存在");
		return false;
	}

	DyingPlayer->bAlive = false;
	DyingPlayer->ApplyResolutionHp(0, false);
	if (Battle.IsTeamBattle() && Battle.EvaluateRoundEnd() != EHeroKillMatchOutcome::None)
	{
		return FHeroKillDamagePlay::AdvanceOrFinalizeDyingRound(Battle, DyingPlayer, OutError);
	}

	if (Battle.MatchOutcome == EHeroKillMatchOutcome::None)
	{
		TArray<int32> GiveIds = Battle.Zones.GetHandCards(DyingSeat);
		GiveIds.Append(Battle.Zones.GetAllEquipmentCards(DyingSeat));
		if (GiveIds.Num() > 0)
		{
			FHeroKillCardMoveBatchRequest Give;
			Give.BatchEventId = Battle.Dying.EventId;
			Give.ReasonTag = TEXT("FarewellGive");
			for (const int32 CardId : GiveIds)
			{
				const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardId);
				if (Card == nullptr)
				{
					continue;
				}
				FHeroKillCardMoveItem Item;
				Item.EntityCardId = CardId;
				Item.FromLocation = Card->Location;
				Item.ToLocation = FHeroKillCardLocation::MakeHand(Response.ChosenTargetSeat);
				Give.Items.Add(Item);
			}
			if (Give.Items.Num() > 0)
			{
				const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Give);
				if (!Moved.bSuccess)
				{
					OutError = Moved.ErrorReason;
					return false;
				}
			}
		}
	}

	return FHeroKillDamagePlay::AdvanceOrFinalizeDyingRound(Battle, DyingPlayer, OutError);
}

bool FHeroKillDyingExclusive::TryHandleRescueAction(
	FHeroKillBattle& Battle,
	const FHeroKillResponse& Response,
	bool& bOutHandled,
	FString& OutError)
{
	bOutHandled = false;
	if (Response.ChosenAction == TEXT("Revive"))
	{
		bOutHandled = true;
		if (Response.ResponderSeat != Battle.Dying.DyingSeat)
		{
			OutError = TEXT("谪仙只能在轮到濒死者本人时发动");
			return false;
		}
		FHeroKillPlayerState* DyingPlayer = Battle.FindPlayerMutable(Battle.Dying.DyingSeat);
		if (DyingPlayer == nullptr)
		{
			OutError = TEXT("濒死座位不存在");
			return false;
		}
		TArray<int32> All = Battle.Zones.GetHandCards(Battle.Dying.DyingSeat);
		All.Append(Battle.Zones.GetAllEquipmentCards(Battle.Dying.DyingSeat));
		All.Append(Battle.Zones.GetJudgmentCards(Battle.Dying.DyingSeat));
		if (All.Num() > 0)
		{
			FHeroKillCardMoveBatchRequest Discard;
			Discard.BatchEventId = Battle.Dying.EventId;
			Discard.ReasonTag = TEXT("ReviveDiscard");
			for (const int32 CardId : All)
			{
				const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardId);
				if (Card == nullptr)
				{
					continue;
				}
				FHeroKillCardMoveItem Item;
				Item.EntityCardId = CardId;
				Item.FromLocation = Card->Location;
				Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				Discard.Items.Add(Item);
			}
			if (Discard.Items.Num() > 0)
			{
				const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Discard);
				if (!Moved.bSuccess)
				{
					OutError = Moved.ErrorReason;
					return false;
				}
			}
		}
		const int32 NextHp = FMath::Min(3, DyingPlayer->MaxHp);
		DyingPlayer->ApplyResolutionHp(NextHp, true);
		Battle.S28B.LastVitalityKind = TEXT("Recover");
		if (!Battle.DrawCardsForS28B(Battle.Dying.DyingSeat, 3, Battle.Dying.EventId, OutError))
		{
			return false;
		}
		return FHeroKillDamagePlay::FinishParent(Battle, !Battle.Dying.bIsHpLoss, OutError);
	}

	if (Response.ChosenAction == TEXT("Poison"))
	{
		bOutHandled = true;
		if (Response.UsageMode == EHeroKillUsageMode::Convert)
		{
			OutError = TEXT("鸩杀只接受原生实体药，拒绝转化药");
			return false;
		}
		const int32 CardId = Response.EntityCardId != 0
			? Response.EntityCardId
			: (Response.BaseEntityCardIds.Num() == 1 ? Response.BaseEntityCardIds[0] : 0);
		const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardId);
		if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Response.ResponderSeat))
		{
			OutError = TEXT("鸩杀药不在响应者手牌中");
			return false;
		}
		if (!Battle.Dying.RescueCardIds.Contains(Card->CardId))
		{
			OutError = TEXT("鸩杀只接受原生实体药");
			return false;
		}
		FHeroKillCardMoveBatchRequest Move;
		Move.BatchEventId = Battle.Dying.EventId;
		Move.ReasonTag = TEXT("Poison");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = Card->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		Move.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Move);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		FHeroKillPlayerState* DyingPlayer = Battle.FindPlayerMutable(Battle.Dying.DyingSeat);
		if (DyingPlayer == nullptr)
		{
			OutError = TEXT("濒死座位不存在");
			return false;
		}
		DyingPlayer->bAlive = false;
		DyingPlayer->ApplyResolutionHp(0, false);
		Battle.Dying.bHealedThisRound = false;
		return FHeroKillDamagePlay::AdvanceOrFinalizeDyingRound(Battle, DyingPlayer, OutError);
	}

	return true;
}
