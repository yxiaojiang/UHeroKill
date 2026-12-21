// 版权与工程归属：HeroKill
// 职责：实现按观察者过滤的座位、请求、亮牌池、拼点揭示与战报视图。
// 依赖：HeroKillObserverView.h、HeroKillBattle.h。
// 生命周期边界：只读；不把他人手牌实体号写入可见列表。

#include "Events/HeroKillObserverView.h"

#include "Battle/HeroKillBattle.h"

FHeroKillObserverView FHeroKillObserverViews::Build(const FHeroKillBattle& Battle, int32 ObserverSeat)
{
	FHeroKillObserverView View;
	View.ObserverSeat = ObserverSeat;
	if (!Battle.IsValidSeat(ObserverSeat))
	{
		return View;
	}

	for (int32 Seat = 0; Seat < Battle.GetSeatCount(); ++Seat)
	{
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		FHeroKillObserverSeatView SeatView;
		SeatView.Seat = Seat;
		if (Player != nullptr)
		{
			SeatView.bAlive = Player->bAlive;
			SeatView.Hp = Player->CurrentHp;
		}
		const TArray<int32>& Hand = Battle.GetZones().GetHandCards(Seat);
		SeatView.HandCount = Hand.Num();
		if (Seat == ObserverSeat)
		{
			SeatView.VisibleHandCardIds = Hand;
		}
		SeatView.EquipmentCardIds = Battle.GetZones().GetAllEquipmentCards(Seat);
		SeatView.JudgmentCardIds = Battle.GetZones().GetJudgmentCards(Seat);
		View.Seats.Add(SeatView);
	}

	if (const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest())
	{
		View.VisibleRequest = *Open;
		if (Open->Kind == EHeroKillRequestKind::SelectTargetCard && Open->ResponderSeat != ObserverSeat)
		{
			// 非响应者看不到暗手牌令牌到实体的内部映射；候选本身已是不透明令牌。
			View.VisibleRequest.SelectCandidates = Open->SelectCandidates;
		}
		if (Open->Kind == EHeroKillRequestKind::PindianSeal)
		{
			View.VisibleRequest.PoolCardIds.Reset();
			View.VisibleRequest.SelectCandidates.Reset();
		}
		if (Open->Kind == EHeroKillRequestKind::GongxinGuess)
		{
			View.VisibleRequest.JudgmentEntityCardId = 0;
			View.VisibleRequest.PoolCardIds.Reset();
		}
		View.PublicPoolCardIds = Open->PoolCardIds;
	}

	const FHeroKillS28BBattleState& S28B = Battle.GetS28BState();
	if (S28B.Interaction.bPindianRevealed)
	{
		View.RevealedPindianCardIds.Add(S28B.Interaction.ActorSealedCardId);
		View.RevealedPindianCardIds.Add(S28B.Interaction.TargetSealedCardId);
	}
	else if (!S28B.Interaction.bActive && S28B.LastRevealedPindianCardIds.Num() > 0)
	{
		View.RevealedPindianCardIds = S28B.LastRevealedPindianCardIds;
	}
	if (S28B.Interaction.bActive && S28B.Interaction.RevealedCardId > 0 && S28B.Interaction.bGuessSubmitted)
	{
		View.GongxinSettlementCardId = S28B.Interaction.RevealedCardId;
	}

	for (const FString& Entry : Battle.GetInputHistory())
	{
		FString Filtered = Entry;
		if (Filtered.Contains(TEXT("Kind=16")) || Filtered.Contains(TEXT("Pindian")))
		{
			Filtered = Filtered.Replace(TEXT("Card="), TEXT("Hidden="));
		}
		View.VisibleLog.Add(Filtered);
	}
	return View;
}

bool FHeroKillObserverViews::VerifyNoHiddenLeak(const FHeroKillBattle& Battle, const FHeroKillObserverView& View, FString& OutError)
{
	if (!Battle.IsValidSeat(View.ObserverSeat))
	{
		OutError = TEXT("观察者座位非法");
		return false;
	}
	for (int32 Seat = 0; Seat < Battle.GetSeatCount(); ++Seat)
	{
		if (Seat == View.ObserverSeat)
		{
			continue;
		}
		const TArray<int32>& Hidden = Battle.GetZones().GetHandCards(Seat);
		if (!View.Seats.IsValidIndex(Seat))
		{
			OutError = TEXT("观察者视图缺少座位摘要");
			return false;
		}
		if (View.Seats[Seat].VisibleHandCardIds.Num() > 0)
		{
			OutError = TEXT("观察者视图泄露了他人手牌实体号");
			return false;
		}
		for (const int32 HiddenId : Hidden)
		{
			if (View.VisibleRequest.PoolCardIds.Contains(HiddenId) && View.VisibleRequest.Kind != EHeroKillRequestKind::PoolSelectCard)
			{
				OutError = TEXT("非亮牌池请求泄露了他人手牌");
				return false;
			}
			if (View.VisibleRequest.JudgmentEntityCardId == HiddenId)
			{
				OutError = TEXT("请求判定字段泄露了他人手牌");
				return false;
			}
			for (const FHeroKillSelectCandidate& Cand : View.VisibleRequest.SelectCandidates)
			{
				if (Cand.Zone == EHeroKillCardZone::Hand && Cand.PublicEntityCardId == HiddenId)
				{
					OutError = TEXT("暗手牌候选泄露了实体号");
					return false;
				}
			}
		}
	}

	const FHeroKillS28BBattleState& S28B = Battle.GetS28BState();
	if (S28B.Interaction.bActive && !S28B.Interaction.bPindianRevealed)
	{
		if (View.RevealedPindianCardIds.Num() > 0)
		{
			OutError = TEXT("拼点尚未同时揭示，观察者视图不得带出封存牌");
			return false;
		}
		const int32 SealedIds[] = { S28B.Interaction.ActorSealedCardId, S28B.Interaction.TargetSealedCardId };
		for (const int32 SealedId : SealedIds)
		{
			if (SealedId <= 0)
			{
				continue;
			}
			const FString Token = FString::Printf(TEXT("Card=%d"), SealedId);
			for (const FString& Line : View.VisibleLog)
			{
				if (Line.Contains(Token))
				{
					OutError = TEXT("拼点封存阶段战报泄露了暗牌实体号");
					return false;
				}
			}
		}
	}
	if (S28B.Interaction.bActive && S28B.Interaction.SkillDefId.Contains(TEXT("GONGXIN")) && !S28B.Interaction.bGuessSubmitted)
	{
		if (View.GongxinSettlementCardId != 0)
		{
			OutError = TEXT("攻心猜测完成前不得公开盲抽牌");
			return false;
		}
	}
	OutError.Reset();
	return true;
}
