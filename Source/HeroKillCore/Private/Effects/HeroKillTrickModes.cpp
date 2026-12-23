// 版权与工程归属：HeroKill
// 职责：实现 Step 28A 扩展锦囊模式（决斗轮询、借刀杀人内嵌攻击与五谷丰登公共亮牌池）。
// 依赖：HeroKillTrickPlay.h、HeroKillBattle.h、HeroKillDamagePlay.h、HeroKillStrikePlay.h。
// 生命周期边界：均复用单一权威事件栈与 Trick 帧（FrameKind=Trick），底牌与剩余池牌在收尾时按事件号精确清理。

#include "Effects/HeroKillTrickPlay.h"
#include "Effects/HeroKillCardPlayDispatcher.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Skills/HeroKillSkillInteraction.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillZoneEffects.h"

bool FHeroKillTrickPlay::StartSpecialNullify(FHeroKillBattle& Battle, FString& OutError)
{
	const FHeroKillCardDefinition* Definition = Battle.FindCardDefinition(Battle.Trick.EffectiveCardId);
	if (Definition == nullptr || Definition->ResponseCardIds.IsEmpty())
	{
		OutError = TEXT("正式锦囊缺少无懈白名单");
		return false;
	}
	Battle.Trick.NullifyCardIds = Definition->ResponseCardIds;
	Battle.Trick.bEnableMultiLayerNullify = true;
	Battle.Trick.NullifyAskOrder.Reset();
	for (int32 Step = 0; Step < Battle.GetSeatCount(); ++Step)
	{
		const int32 Seat = (Battle.ActiveSeat + Step) % Battle.GetSeatCount();
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player != nullptr && Player->bAlive) { Battle.Trick.NullifyAskOrder.Add(Seat); }
	}
	Battle.Trick.NullifyAskIndex = 0;
	return Battle.TrySuspendForDecision(Battle.Trick.NullifyAskOrder[0], EHeroKillRequestKind::TrickNullify,
		Battle.Trick.EventId, { TEXT("Nullify"), TEXT("Resolve") }, OutError);
}

bool FHeroKillTrickPlay::ContinueSpecialAfterNullify(FHeroKillBattle& Battle, bool bCanceled, FString& OutError)
{
	if (Battle.Trick.Mode == EHeroKillTrickMode::FormalDraw)
	{
		const int32 Seat = Battle.Trick.TargetSeats[0];
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (!bCanceled && Player != nullptr && Player->bAlive)
		{
			const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, Seat, Battle.Trick.EffectAmounts[0], Battle.Trick.EventId);
			if (!Drawn.bSuccess) { OutError = Drawn.ErrorReason; return false; }
		}
		return FinishTrick(Battle, OutError);
	}
	if (Battle.Trick.Mode == EHeroKillTrickMode::SelectTarget)
	{
		const int32 Seat = Battle.SelectTarget.TargetSeat;
		const FHeroKillPlayerState* Target = Battle.FindPlayer(Seat);
		const bool bEmpty = Battle.Zones.GetHandCards(Seat).IsEmpty()
			&& Battle.Zones.GetAllEquipmentCards(Seat).IsEmpty() && Battle.Zones.GetJudgmentCards(Seat).IsEmpty();
		if (bCanceled || Target == nullptr || !Target->bAlive || bEmpty)
		{
			Battle.SelectTarget.Reset();
			return FinishTrick(Battle, OutError);
		}
		Battle.Trick.Reset();
		Battle.EventStack.Last().FrameKind = EHeroKillEventFrameKind::CardSelect;
		return FHeroKillCardPlayDispatcher::BeginTargetSelection(Battle, OutError);
	}
	if (Battle.Trick.Mode == EHeroKillTrickMode::HarvestPool)
	{
		if (bCanceled) { ++Battle.Trick.Cursor; return AdvanceHarvest(Battle, OutError); }
		const int32 Seat = Battle.Trick.TargetSeats[Battle.Trick.Cursor];
		if (!Battle.TrySuspendForDecision(Seat, EHeroKillRequestKind::PoolSelectCard, Battle.Trick.EventId, { TEXT("Pick") }, OutError)) { return false; }
		Battle.OpenRequest.PoolCardIds = Battle.Trick.PoolCardIds;
		return true;
	}
	if (bCanceled) { return FinishTrick(Battle, OutError); }
	if (Battle.Trick.Mode == EHeroKillTrickMode::Duel)
	{
		return Battle.TrySuspendForDecision(Battle.Trick.DuelSeats[1], EHeroKillRequestKind::DuelRespond,
			Battle.Trick.EventId, { TEXT("PlayStrike"), TEXT("Pass") }, OutError);
	}
	return Battle.TrySuspendForDecision(Battle.Trick.TargetSeats[0], EHeroKillRequestKind::BorrowAttackRespond,
		Battle.Trick.EventId, { TEXT("Attack"), TEXT("Pass") }, OutError);
}

bool FHeroKillTrickPlay::MoveTrickCard(
	FHeroKillBattle& Battle,
	int32 EntityCardId,
	const FHeroKillCardLocation& From,
	const FHeroKillCardLocation& To,
	uint64 EventId,
	const TCHAR* Reason,
	FString& OutError)
{
	FHeroKillCardMoveBatchRequest Req;
	Req.BatchEventId = EventId;
	Req.ReasonTag = Reason;
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = From;
	Item.ToLocation = To;
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Req.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Req);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	return true;
}

bool FHeroKillTrickPlay::TryBeginDuel(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	int32 TargetSeat,
	const TArray<FString>& StrikeCardIds,
	int32 InitiatorNeedStrikes,
	int32 TargetNeedStrikes,
	FString& OutError, bool bFormalNullify)
{
	if (!Battle.EnsureCanAct(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("决斗"), OutError))
	{
		return false;
	}
	const FHeroKillPlayerState* Target = Battle.FindPlayer(TargetSeat);
	if (Target == nullptr || !Target->bAlive || TargetSeat == Battle.ActiveSeat)
	{
		OutError = TEXT("决斗目标无效、已死亡或为自身");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(TrickCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("决斗牌不在当前行动方手牌中");
		return false;
	}
	const FString TrickCardDefId = Card->CardId;

	Battle.BeginRootOperation(FString::Printf(TEXT("Duel(Seat=%d,Target=%d)"), Battle.ActiveSeat, TargetSeat));
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}
	if (!MoveTrickCard(Battle, TrickCardId, Card->Location, FHeroKillCardLocation::MakeSettlement(EventId), EventId, TEXT("DuelStart"), OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::Trick;
	Battle.EventStack.Add(Frame);

	Battle.Trick.Reset();
	Battle.Trick.bActive = true;
	Battle.Trick.EventId = EventId;
	Battle.Trick.SourceSeat = Battle.ActiveSeat;
	Battle.Trick.Mode = EHeroKillTrickMode::Duel;
	Battle.Trick.TargetSeats = { TargetSeat };
	Battle.Trick.BaseCardIds = { TrickCardId };
	Battle.Trick.DuelSeats[0] = Battle.ActiveSeat;
	Battle.Trick.DuelSeats[1] = TargetSeat;
	Battle.Trick.DuelRequiredStrikes[0] = FMath::Max(1, InitiatorNeedStrikes);
	Battle.Trick.DuelRequiredStrikes[1] = FMath::Max(1, TargetNeedStrikes);
	Battle.Trick.DuelRemainingStrikes[0] = Battle.Trick.DuelRequiredStrikes[0];
	Battle.Trick.DuelRemainingStrikes[1] = Battle.Trick.DuelRequiredStrikes[1];
	Battle.Trick.DuelTurnIndex = 1; // 默认先由目标出杀。
	Battle.Trick.StrikeCardIds = StrikeCardIds;
	Battle.Trick.EffectiveCardId = TrickCardDefId;
	Battle.Trick.UsageMode = EHeroKillUsageMode::Native;
	Battle.Trick.bRecordActivePlayOnFinish = true;
	Battle.bRoundProgress = true;
	Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
	if (const FHeroKillCardDefinition* TrickDef = Battle.FindCardDefinition(TrickCardDefId))
	{
		FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(Battle, Battle.ActiveSeat, *TrickDef, EHeroKillUsageMode::Native, EventId);
	}

	if (bFormalNullify) { return StartSpecialNullify(Battle, OutError); }
	return Battle.TrySuspendForDecision(
		Battle.Trick.DuelSeats[1],
		EHeroKillRequestKind::DuelRespond,
		EventId,
		{ TEXT("PlayStrike"), TEXT("Pass") },
		OutError);
}

bool FHeroKillTrickPlay::ContinueAfterDuelResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	const int32 TurnIdx = Battle.Trick.DuelTurnIndex;
	const int32 OtherIdx = 1 - TurnIdx;
	const int32 ResponderSeat = Battle.Trick.DuelSeats[TurnIdx];
	const int32 OpponentSeat = Battle.Trick.DuelSeats[OtherIdx];

	if (Response.ChosenAction == TEXT("PlayStrike"))
	{
		// 直接消费预检确认的使用分类，不再按 SourceInstanceId 效果二次重推。
		Battle.S28B.LastUsageMode = Response.UsageMode;
		Battle.S28B.LastStrikeRole = TEXT("Response");
		const TArray<int32> Bases = Response.BaseEntityCardIds.Num() > 0
			? Response.BaseEntityCardIds
			: (Response.EntityCardId != 0 ? TArray<int32>{ Response.EntityCardId } : TArray<int32>());
		if (Bases.Num() == 0)
		{
			OutError = TEXT("决斗出杀缺少底牌");
			return false;
		}
		FHeroKillCardMoveBatchRequest Batch;
		Batch.BatchEventId = Battle.Trick.EventId;
		Batch.ReasonTag = TEXT("DuelStrike");
		for (const int32 CardId : Bases)
		{
			const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardId);
			if (Card == nullptr)
			{
				OutError = TEXT("决斗底牌不存在");
				return false;
			}
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = CardId;
			Item.FromLocation = Card->Location;
			Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			Batch.Items.Add(Item);
		}
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Batch);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		Battle.Trick.DuelRemainingStrikes[TurnIdx] -= 1;
		if (Battle.Trick.DuelRemainingStrikes[TurnIdx] > 0)
		{
			// 仍需补出杀（例如无双等双杀要求），保留原轮次继续询问。
			return Battle.TrySuspendForDecision(
				ResponderSeat,
				EHeroKillRequestKind::DuelRespond,
				Battle.Trick.EventId,
				{ TEXT("PlayStrike"), TEXT("Pass") },
				OutError);
		}
		// S28A-R1-04：按该席独立每轮需求重置剩余需出杀数（严禁硬编码重置为 1）。
		Battle.Trick.DuelRemainingStrikes[TurnIdx] = Battle.Trick.DuelRequiredStrikes[TurnIdx];
		Battle.Trick.DuelTurnIndex = OtherIdx;
		return Battle.TrySuspendForDecision(
			OpponentSeat,
			EHeroKillRequestKind::DuelRespond,
			Battle.Trick.EventId,
			{ TEXT("PlayStrike"), TEXT("Pass") },
			OutError);
	}

	// Pass：当前响应者受到对手 1 点非杀伤害，然后收尾决斗底牌。
	FHeroKillDamageRequest Dmg;
	Dmg.SourceSeat = OpponentSeat;
	Dmg.TargetSeat = ResponderSeat;
	Dmg.BaseDamage = 1;
	if (!FHeroKillDamagePlay::Apply(Battle, Dmg, OutError))
	{
		return false;
	}
	if (Battle.IsDying() || Battle.SkillTrigger.bActive || Battle.GetOpenRequest() != nullptr)
	{
		Battle.Trick.bWaitingDamage = true;
		Battle.Trick.Cursor = Battle.Trick.TargetSeats.Num();
		return true;
	}
	return FinishTrick(Battle, OutError);
}

bool FHeroKillTrickPlay::TryBeginBorrowKnife(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	int32 HolderSeat,
	int32 VictimSeat,
	const TArray<FString>& StrikeCardIds,
	FString& OutError, bool bFormalNullify)
{
	if (!Battle.EnsureCanAct(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("借刀杀人"), OutError))
	{
		return false;
	}
	const FHeroKillPlayerState* Holder = Battle.FindPlayer(HolderSeat);
	const FHeroKillPlayerState* Victim = Battle.FindPlayer(VictimSeat);
	if (Holder == nullptr || !Holder->bAlive || Victim == nullptr || !Victim->bAlive || HolderSeat == VictimSeat)
	{
		OutError = TEXT("借刀目标或受害者无效");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(TrickCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("借刀牌不在当前行动方手牌中");
		return false;
	}
	const FString TrickCardDefId = Card->CardId;

	Battle.BeginRootOperation(FString::Printf(TEXT("BorrowKnife(Seat=%d,Holder=%d,Victim=%d)"), Battle.ActiveSeat, HolderSeat, VictimSeat));
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}
	if (!MoveTrickCard(Battle, TrickCardId, Card->Location, FHeroKillCardLocation::MakeSettlement(EventId), EventId, TEXT("BorrowStart"), OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::Trick;
	Battle.EventStack.Add(Frame);

	Battle.Trick.Reset();
	Battle.Trick.bActive = true;
	Battle.Trick.EventId = EventId;
	Battle.Trick.SourceSeat = Battle.ActiveSeat;
	Battle.Trick.Mode = EHeroKillTrickMode::BorrowKnife;
	Battle.Trick.BaseCardIds = { TrickCardId };
	Battle.Trick.TargetSeats = { HolderSeat };
	Battle.Trick.BorrowVictimSeat = VictimSeat;
	Battle.Trick.StrikeCardIds = StrikeCardIds;
	Battle.Trick.EffectiveCardId = TrickCardDefId;
	Battle.Trick.UsageMode = EHeroKillUsageMode::Native;
	Battle.Trick.bRecordActivePlayOnFinish = true;
	Battle.bRoundProgress = true;
	Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
	if (const FHeroKillCardDefinition* TrickDef = Battle.FindCardDefinition(TrickCardDefId))
	{
		FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(Battle, Battle.ActiveSeat, *TrickDef, EHeroKillUsageMode::Native, EventId);
	}

	if (bFormalNullify) { return StartSpecialNullify(Battle, OutError); }
	return Battle.TrySuspendForDecision(
		HolderSeat,
		EHeroKillRequestKind::BorrowAttackRespond,
		EventId,
		{ TEXT("Attack"), TEXT("Pass") },
		OutError);
}

bool FHeroKillTrickPlay::ContinueAfterBorrowResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	const int32 HolderSeat = Battle.Trick.TargetSeats[0];
	const int32 InitiatorSeat = Battle.Trick.SourceSeat;
	const int32 VictimSeat = Battle.Trick.BorrowVictimSeat;

	if (Response.ChosenAction == TEXT("Attack"))
	{
		// 支付杀牌进入弃牌堆（费用只结一次），并压入内嵌嵌套进攻子帧。
		if (!MoveTrickCard(
			Battle,
			Response.EntityCardId,
			FHeroKillCardLocation::MakeHand(HolderSeat),
			FHeroKillCardLocation::MakeDiscardPile(),
			Battle.Trick.EventId,
			TEXT("BorrowAttackCost"),
			OutError))
		{
			return false;
		}
		Battle.Trick.bWaitingBorrowAttack = true;
		Battle.TrySetResumeCursor(Battle.Trick.EventId, 1, OutError);
		TArray<FString> DefendResponses = { TEXT("CARD_DODGE") };
		if (const FHeroKillEntityCard* PaidStrike = Battle.Zones.FindEntityCard(Response.EntityCardId))
		{
			if (const FHeroKillCardDefinition* StrikeDef = Battle.FindCardDefinition(PaidStrike->CardId))
			{
				if (!StrikeDef->ResponseCardIds.IsEmpty())
				{
					DefendResponses = StrikeDef->ResponseCardIds;
				}
			}
		}
		return FHeroKillStrikePlay::TryBeginNestedStrike(
			Battle,
			HolderSeat,
			VictimSeat,
			1,
			DefendResponses,
			Battle.Trick.EventId,
			false,
			OutError);
	}

	// Pass：目标将武器区装备交给借刀发起者。
	const int32 WeaponId = Battle.Zones.GetEquipmentCardInSlot(HolderSeat, EHeroKillEquipmentSlot::Weapon);
	if (WeaponId > 0)
	{
		if (!MoveTrickCard(
			Battle,
			WeaponId,
			FHeroKillCardLocation::MakeEquipment(HolderSeat, EHeroKillEquipmentSlot::Weapon),
			FHeroKillCardLocation::MakeHand(InitiatorSeat),
			Battle.Trick.EventId,
			TEXT("BorrowGiveWeapon"),
			OutError))
		{
			return false;
		}
	}
	return FinishTrick(Battle, OutError);
}

bool FHeroKillTrickPlay::ContinueBorrowAfterEmbeddedAttack(FHeroKillBattle& Battle, uint8 ChildOutcome, FString& OutError)
{
	Battle.Trick.bWaitingBorrowAttack = false;
	return FinishTrick(Battle, OutError);
}

bool FHeroKillTrickPlay::TryBeginHarvestPool(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	const TArray<int32>& TargetSeats,
	int32 PoolCount,
	FString& OutError, bool bFormalNullify)
{
	if (!Battle.EnsureCanAct(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("五谷丰登"), OutError))
	{
		return false;
	}
	if (TargetSeats.IsEmpty() || PoolCount <= 0)
	{
		OutError = TEXT("五谷目标列表或亮牌数量非法");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(TrickCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("五谷牌不在当前行动方手牌中");
		return false;
	}
	const FString TrickCardDefId = Card->CardId;

	Battle.BeginRootOperation(FString::Printf(TEXT("HarvestPool(Seat=%d,Count=%d)"), Battle.ActiveSeat, PoolCount));
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}
	if (!MoveTrickCard(Battle, TrickCardId, Card->Location, FHeroKillCardLocation::MakeSettlement(EventId), EventId, TEXT("HarvestStart"), OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	// 将公开亮牌从摸牌堆翻入本事件结算区（所有观察者仅见亮牌池）。
	TArray<int32> PoolIds;
	for (int32 i = 0; i < PoolCount && Battle.Zones.GetDrawPile().Num() > 0; ++i)
	{
		const int32 TopId = Battle.Zones.GetDrawPile()[0];
		if (!MoveTrickCard(Battle, TopId, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeSettlement(EventId), EventId, TEXT("HarvestReveal"), OutError))
		{
			Battle.MarkInternalFault(OutError);
			return false;
		}
		PoolIds.Add(TopId);
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::Trick;
	Battle.EventStack.Add(Frame);

	Battle.Trick.Reset();
	Battle.Trick.bActive = true;
	Battle.Trick.EventId = EventId;
	Battle.Trick.SourceSeat = Battle.ActiveSeat;
	Battle.Trick.Mode = EHeroKillTrickMode::HarvestPool;
	Battle.Trick.BaseCardIds = { TrickCardId };
	Battle.Trick.BaseCardIds.Append(PoolIds); // 收尾时仍留在结算区的未选池牌自动弃置。
	Battle.Trick.TargetSeats = TargetSeats;
	Battle.Trick.PoolCardIds = PoolIds;
	Battle.Trick.Cursor = 0;
	Battle.Trick.EffectiveCardId = TrickCardDefId;
	Battle.Trick.UsageMode = EHeroKillUsageMode::Native;
	Battle.Trick.bRecordActivePlayOnFinish = true;
	Battle.Trick.bEnableMultiLayerNullify = bFormalNullify;
	Battle.bRoundProgress = true;
	Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
	if (const FHeroKillCardDefinition* TrickDef = Battle.FindCardDefinition(TrickCardDefId))
	{
		FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(Battle, Battle.ActiveSeat, *TrickDef, EHeroKillUsageMode::Native, EventId);
	}

	return AdvanceHarvest(Battle, OutError);
}

bool FHeroKillTrickPlay::ContinueAfterPoolSelectResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	const int32 PickedId = Response.EntityCardId;
	if (!MoveTrickCard(
		Battle,
		PickedId,
		FHeroKillCardLocation::MakeSettlement(Battle.Trick.EventId),
		FHeroKillCardLocation::MakeHand(Response.ResponderSeat),
		Battle.Trick.EventId,
		TEXT("HarvestPick"),
		OutError))
	{
		return false;
	}
	Battle.Trick.PoolCardIds.Remove(PickedId);
	Battle.Trick.Cursor += 1;

	return AdvanceHarvest(Battle, OutError);
}

bool FHeroKillTrickPlay::AdvanceHarvest(FHeroKillBattle& Battle, FString& OutError)
{
	while (Battle.Trick.Cursor < Battle.Trick.TargetSeats.Num() && Battle.Trick.PoolCardIds.Num() > 0)
	{
		const FHeroKillPlayerState* Source = Battle.FindPlayer(Battle.Trick.SourceSeat);
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::None
			|| (!Battle.Trick.bContinueAfterActorDeath && (Source == nullptr || !Source->bAlive)))
		{
			break;
		}
		const int32 Seat = Battle.Trick.TargetSeats[Battle.Trick.Cursor];
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player == nullptr || !Player->bAlive) { ++Battle.Trick.Cursor; continue; }
		if (Battle.PhaseHookConfig.GroupTrickSkipDrawSeats.Contains(Seat))
		{
			const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, Seat, 1, Battle.Trick.EventId);
			if (!Drawn.bSuccess) { OutError = Drawn.ErrorReason; return false; }
			++Battle.Trick.Cursor;
			continue;
		}
		if (Battle.Trick.bEnableMultiLayerNullify) { return StartSpecialNullify(Battle, OutError); }
		if (!Battle.TrySuspendForDecision(Seat, EHeroKillRequestKind::PoolSelectCard, Battle.Trick.EventId, { TEXT("Pick") }, OutError)) { return false; }
		Battle.OpenRequest.PoolCardIds = Battle.Trick.PoolCardIds;
		return true;
	}
	return FinishTrick(Battle, OutError);
}
