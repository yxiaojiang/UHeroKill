// 版权与工程归属：HeroKill
// 职责：实现正式群体锦囊（烽火狼烟、万箭齐发、休养生息）的完整逐目标结算、B76 阵亡即停、蝶魂钩子与玉如意防具判定联动。
// 依赖：HeroKillOfficialTrickPlay.h、HeroKillBattle.h、HeroKillTrickPlay.h、HeroKillDamagePlay.h、HeroKillJudgment.h、HeroKillZoneEffects.h。
// 生命周期边界：所有牌区变更经 MoveCardsWithEquipment，预检失败保持零副作用。

#include "Effects/HeroKillOfficialTrickPlay.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Events/HeroKillUnifiedResponse.h"
#include "Skills/HeroKillSkillInteraction.h"

bool FHeroKillOfficialTrickPlay::TryBeginAoeRespond(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	const TArray<FString>& RequiredCardIds,
	bool bIsDodge,
	int32 DamageAmount,
	FString& OutError)
{
	if (!Battle.EnsureCanAct(Battle.ActiveSeat, EHeroKillTurnPhase::Play, bIsDodge ? TEXT("万箭齐发") : TEXT("烽火狼烟"), OutError))
	{
		return false;
	}
	if (Battle.Trick.bActive || Battle.Dying.bActive)
	{
		OutError = TEXT("已有未结束的锦囊或濒死流程");
		return false;
	}
	if (RequiredCardIds.IsEmpty() || DamageAmount <= 0)
	{
		OutError = TEXT("群体响应锦囊缺少合法的响应牌白名单或正整数伤害参数");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(TrickCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("群体锦囊牌不在当前行动方手牌中");
		return false;
	}

	// 按回合归属者起逆时针收集除自身以外的全部存活目标。
	TArray<int32> Targets;
	const int32 SeatCount = Battle.GetSeatCount();
	for (int32 Step = 1; Step < SeatCount; ++Step)
	{
		const int32 Seat = (Battle.ActiveSeat + Step) % SeatCount;
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player != nullptr && Player->bAlive)
		{
			Targets.Add(Seat);
		}
	}
	if (Targets.IsEmpty())
	{
		OutError = TEXT("场上没有其他存活角色，禁止使用群体进攻锦囊");
		return false;
	}

	const FString TrickCardDefId = Card->CardId;
	const FString CommandTag = FString::Printf(
		TEXT("AoeTrick(Seat=%d,Card=%d,Def=%s,Dodge=%d,Dmg=%d)"),
		Battle.ActiveSeat,
		TrickCardId,
		*TrickCardDefId,
		bIsDodge ? 1 : 0,
		DamageAmount);
	Battle.BeginRootOperation(CommandTag);
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}
	if (!FHeroKillTrickPlay::MoveTrickCard(
		Battle,
		TrickCardId,
		Card->Location,
		FHeroKillCardLocation::MakeSettlement(EventId),
		EventId,
		bIsDodge ? TEXT("ArrowBarrageStart") : TEXT("BeaconFireStart"),
		OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::Trick;
	Frame.ParentEventId = Battle.EventStack.Num() > 0 ? Battle.EventStack.Last().EventId : 0ULL;
	Battle.EventStack.Add(Frame);

	Battle.Trick.Reset();
	Battle.Trick.bActive = true;
	Battle.Trick.EventId = EventId;
	Battle.Trick.SourceSeat = Battle.ActiveSeat;
	Battle.Trick.Mode = EHeroKillTrickMode::AoeRespond;
	Battle.Trick.BaseCardIds = { TrickCardId };
	Battle.Trick.TargetSeats = MoveTemp(Targets);
	Battle.Trick.Cursor = 0;
	Battle.Trick.StrikeCardIds = RequiredCardIds;
	Battle.Trick.EffectiveCardId = TrickCardDefId;
	Battle.Trick.UsageMode = EHeroKillUsageMode::Native;
	Battle.Trick.bRecordActivePlayOnFinish = true;
	Battle.Trick.bAoeIsDodge = bIsDodge;
	Battle.Trick.AoeDamage = DamageAmount;
	Battle.Trick.bAoeArmorJudgeConsumed = false;
	Battle.Trick.bAoeAwaitingArmorJudge = false;
	if (const FHeroKillCardDefinition* Definition = Battle.FindCardDefinition(TrickCardDefId))
	{
		Battle.Trick.NullifyCardIds = Definition->ResponseCardIds;
	}
	Battle.Trick.bEnableMultiLayerNullify = true;
	Battle.bRoundProgress = true;
	Battle.RecordCommittedInput(CommandTag, true);
	Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
	if (const FHeroKillCardDefinition* TrickDef = Battle.FindCardDefinition(TrickCardDefId))
	{
		FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(Battle, Battle.ActiveSeat, *TrickDef, EHeroKillUsageMode::Native, EventId);
	}

	if (!AdvanceAoeCursorOrFinish(Battle, OutError))
	{
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::BudgetExceeded && !Battle.bInternalFaulted)
		{
			Battle.MarkInternalFault(OutError);
		}
		return false;
	}
	Battle.EndRootOperation();
	return true;
}

bool FHeroKillOfficialTrickPlay::AdvanceAoeCursorOrFinish(FHeroKillBattle& Battle, FString& OutError)
{
	while (Battle.Trick.Cursor < Battle.Trick.TargetSeats.Num())
	{
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
		{
			Battle.Trick.Cursor = Battle.Trick.TargetSeats.Num();
			break;
		}
		// 修订版 B76：发起者中途阵亡则立即中止剩余未结算目标。
		if (!Battle.Trick.bContinueAfterActorDeath && Battle.Trick.SourceSeat >= 0)
		{
			const FHeroKillPlayerState* SourcePlayer = Battle.FindPlayer(Battle.Trick.SourceSeat);
			if (SourcePlayer == nullptr || !SourcePlayer->bAlive)
			{
				Battle.TrickSkipNotes.Add(FString::Printf(
					TEXT("群体锦囊发起者 %d 已阵亡，中止后续目标（修订版 B76）"),
					Battle.Trick.SourceSeat));
				Battle.Trick.Cursor = Battle.Trick.TargetSeats.Num();
				break;
			}
		}

		const int32 TargetSeat = Battle.Trick.TargetSeats[Battle.Trick.Cursor];
		const FHeroKillPlayerState* TargetPlayer = Battle.FindPlayer(TargetSeat);
		if (TargetPlayer == nullptr || !TargetPlayer->bAlive)
		{
			Battle.TrickSkipNotes.Add(FString::Printf(TEXT("群体锦囊目标 %d 已死亡，跳过"), TargetSeat));
			Battle.Trick.Cursor += 1;
			continue;
		}

		// 蝶魂预留钩子：免除当前群体锦囊效果并改暗摸 1 张牌。
		if (Battle.PhaseHookConfig.GroupTrickSkipDrawSeats.Contains(TargetSeat))
		{
			const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, TargetSeat, 1, Battle.Trick.EventId);
			if (!Drawn.bSuccess)
			{
				OutError = Drawn.ErrorReason;
				return false;
			}
			Battle.Trick.Cursor += 1;
			continue;
		}

		Battle.Trick.bAoeArmorJudgeConsumed = false;
		Battle.Trick.bAoeAwaitingArmorJudge = false;
		Battle.Trick.NullifyAskOrder.Reset();
		for (int32 Step = 0; Step < Battle.GetSeatCount(); ++Step)
		{
			const int32 Seat = (Battle.ActiveSeat + Step) % Battle.GetSeatCount();
			const FHeroKillPlayerState* Candidate = Battle.FindPlayer(Seat);
			if (Candidate != nullptr && Candidate->bAlive) { Battle.Trick.NullifyAskOrder.Add(Seat); }
		}
		Battle.Trick.NullifyAskIndex = 0;
		return Battle.TrySuspendForDecision(
			Battle.Trick.NullifyAskOrder[0],
			EHeroKillRequestKind::TrickNullify,
			Battle.Trick.EventId,
			{ TEXT("Nullify"), TEXT("Resolve") },
			OutError);
	}
	return FHeroKillTrickPlay::FinishTrick(Battle, OutError);
}

bool FHeroKillOfficialTrickPlay::ContinueAoeAfterNullify(FHeroKillBattle& Battle, bool bCanceled, FString& OutError)
{
	if (bCanceled)
	{
		++Battle.Trick.Cursor;
		return AdvanceAoeCursorOrFinish(Battle, OutError);
	}
	const int32 TargetSeat = Battle.Trick.TargetSeats[Battle.Trick.Cursor];
	return Battle.TrySuspendForDecision(TargetSeat, EHeroKillRequestKind::AoeTrickRespond,
		Battle.Trick.EventId, { TEXT("Respond"), TEXT("Pass") }, OutError);
}

bool FHeroKillOfficialTrickPlay::ContinueAfterAoeResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	const int32 TargetSeat = Battle.Trick.TargetSeats[Battle.Trick.Cursor];

	if (Response.ChosenAction == TEXT("Respond"))
	{
		Battle.S28B.LastUsageMode = Response.UsageMode;
		Battle.S28B.LastStrikeRole = TEXT("Response");
		const TArray<int32> Bases = FHeroKillUnifiedResponse::GetBaseCards(Response);
		if (Bases.Num() == 0)
		{
			// 万箭齐发中支持玉如意零底牌判定（B435）。
			Battle.Trick.bAoeAwaitingArmorJudge = true;
			Battle.Trick.bAoeArmorJudgeConsumed = true;
			FHeroKillJudgmentPredicate Pred;
			Pred.bMatchColor = true;
			Pred.Color = EHeroKillCardColor::Red;
			const int32 ArmorId = Battle.Zones.GetEquipmentCardInSlot(TargetSeat, EHeroKillEquipmentSlot::Armor);
			const FHeroKillEntityCard* ArmorCard = Battle.Zones.FindEntityCard(ArmorId);
			const FString SourceId = ArmorCard ? ArmorCard->CardId : TEXT("ARMOR");
			return FHeroKillJudgment::TryBeginInteractive(
				Battle,
				TargetSeat,
				EHeroKillJudgmentSourceKind::Armor,
				SourceId,
				Response.SourceInstanceId,
				Pred,
				{},
				{},
				EHeroKillCardSuit::None,
				false,
				0ULL,
				0ULL,
				OutError);
		}

		FHeroKillCardMoveBatchRequest Batch;
		Batch.BatchEventId = Battle.Trick.EventId;
		Batch.ReasonTag = Battle.Trick.bAoeIsDodge ? TEXT("ArrowBarrageDodge") : TEXT("BeaconFireStrike");
		for (const int32 CardId : Bases)
		{
			const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardId);
			if (Card == nullptr)
			{
				OutError = TEXT("群体响应底牌不存在");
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
		Battle.Trick.Cursor += 1;
		return AdvanceAoeCursorOrFinish(Battle, OutError);
	}

	// Pass：目标受到发起者造成的非杀伤害。
	FHeroKillDamageRequest Dmg;
	Dmg.SourceSeat = Battle.Trick.SourceSeat;
	Dmg.TargetSeat = TargetSeat;
	Dmg.BaseDamage = Battle.Trick.AoeDamage;
	if (!FHeroKillDamagePlay::Apply(Battle, Dmg, OutError))
	{
		return false;
	}
	if (Battle.IsDying() || Battle.SkillTrigger.bActive || Battle.GetOpenRequest() != nullptr)
	{
		Battle.Trick.bWaitingDamage = true;
		return true;
	}
	Battle.Trick.Cursor += 1;
	return AdvanceAoeCursorOrFinish(Battle, OutError);
}

bool FHeroKillOfficialTrickPlay::ContinueAoeAfterDamage(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.Trick.bActive || Battle.Trick.Mode != EHeroKillTrickMode::AoeRespond || !Battle.Trick.bWaitingDamage)
	{
		OutError = TEXT("没有等待伤害收尾的群体响应锦囊");
		return false;
	}
	Battle.Trick.bWaitingDamage = false;
	Battle.Trick.Cursor += 1;
	return AdvanceAoeCursorOrFinish(Battle, OutError);
}

bool FHeroKillOfficialTrickPlay::ContinueAoeAfterArmorJudge(FHeroKillBattle& Battle, uint8 JudgmentOutcome, FString& OutError)
{
	Battle.Trick.bAoeAwaitingArmorJudge = false;
	if (JudgmentOutcome == static_cast<uint8>(EHeroKillJudgmentStatus::Success))
	{
		// 玉如意判红视为出闪成功，推进至下一目标。
		Battle.Trick.Cursor += 1;
		return AdvanceAoeCursorOrFinish(Battle, OutError);
	}
	// 判黑失败或取消：本次万箭机会不可再判玉如意，但允许继续交手牌闪或放弃。
	const int32 TargetSeat = Battle.Trick.TargetSeats[Battle.Trick.Cursor];
	return Battle.TrySuspendForDecision(
		TargetSeat,
		EHeroKillRequestKind::AoeTrickRespond,
		Battle.Trick.EventId,
		{ TEXT("Respond"), TEXT("Pass") },
		OutError);
}

bool FHeroKillOfficialTrickPlay::TryExecuteRecuperate(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	int32 HealAmount,
	FString& OutError)
{
	if (!Battle.EnsureCanAct(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("休养生息"), OutError))
	{
		return false;
	}
	if (HealAmount <= 0)
	{
		OutError = TEXT("休养生息 Heal 参数必须为正整数");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(TrickCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("休养生息不在当前行动方手牌中");
		return false;
	}

	// B438：全场存活角色均满血时禁止使用休养生息（零副作用拒绝）。
	bool bAnyInjured = false;
	const int32 SeatCount = Battle.GetSeatCount();
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player != nullptr && Player->bAlive && Player->CurrentHp < Player->MaxHp)
		{
			bAnyInjured = true;
			break;
		}
	}
	if (!bAnyInjured)
	{
		OutError = TEXT("全场存活角色均已满血，禁止使用休养生息");
		return false;
	}

	const FString TrickCardDefId = Card->CardId;
	const FString CommandTag = FString::Printf(TEXT("Recuperate(Seat=%d,Card=%d,Heal=%d)"), Battle.ActiveSeat, TrickCardId, HealAmount);
	Battle.BeginRootOperation(CommandTag);
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}
	if (!FHeroKillTrickPlay::MoveTrickCard(
		Battle,
		TrickCardId,
		Card->Location,
		FHeroKillCardLocation::MakeSettlement(EventId),
		EventId,
		TEXT("RecuperateStart"),
		OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::Trick;
	Frame.ParentEventId = Battle.EventStack.Num() > 0 ? Battle.EventStack.Last().EventId : 0ULL;
	Battle.EventStack.Add(Frame);
	Battle.bRoundProgress = true;
	Battle.RecordCommittedInput(CommandTag, true);
	Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
	if (const FHeroKillCardDefinition* TrickDef = Battle.FindCardDefinition(TrickCardDefId))
	{
		FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(Battle, Battle.ActiveSeat, *TrickDef, EHeroKillUsageMode::Native, EventId);
	}

	Battle.Trick.Reset();
	Battle.Trick.bActive = true;
	Battle.Trick.EventId = EventId;
	Battle.Trick.SourceSeat = Battle.ActiveSeat;
	Battle.Trick.Mode = EHeroKillTrickMode::Recuperate;
	Battle.Trick.BaseCardIds = { TrickCardId };
	Battle.Trick.EffectiveCardId = TrickCardDefId;
	Battle.Trick.bRecordActivePlayOnFinish = true;
	Battle.Trick.EffectAmounts = { HealAmount };
	for (int32 Step = 0; Step < SeatCount; ++Step)
	{
		const int32 Seat = (Battle.ActiveSeat + Step) % SeatCount;
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player != nullptr && Player->bAlive) { Battle.Trick.TargetSeats.Add(Seat); }
	}
	const bool bOk = AdvanceRecuperate(Battle, OutError);
	if (bOk) { Battle.EndRootOperation(); }
	return bOk;
}

bool FHeroKillOfficialTrickPlay::AdvanceRecuperate(FHeroKillBattle& Battle, FString& OutError)
{
	while (Battle.Trick.Cursor < Battle.Trick.TargetSeats.Num())
	{
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::None) { break; }
		const FHeroKillPlayerState* Source = Battle.FindPlayer(Battle.Trick.SourceSeat);
		if (Source == nullptr || !Source->bAlive) { break; }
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
		return FHeroKillTrickPlay::StartSpecialNullify(Battle, OutError);
	}
	return FHeroKillTrickPlay::FinishTrick(Battle, OutError);
}

bool FHeroKillOfficialTrickPlay::ContinueRecuperateAfterNullify(FHeroKillBattle& Battle, bool bCanceled, FString& OutError)
{
	const int32 Seat = Battle.Trick.TargetSeats[Battle.Trick.Cursor];
	const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
	if (!bCanceled && Player != nullptr && Player->bAlive && Player->CurrentHp < Player->MaxHp)
	{
		const int32 NextHp = FMath::Min(Player->MaxHp, Player->CurrentHp + Battle.Trick.EffectAmounts[0]);
		if (!Battle.ApplyRecoverHp(Seat, NextHp, OutError)) { return false; }
	}
	++Battle.Trick.Cursor;
	return AdvanceRecuperate(Battle, OutError);
}
