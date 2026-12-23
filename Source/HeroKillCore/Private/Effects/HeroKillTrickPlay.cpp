// 版权与工程归属：HeroKill
// 职责：实现多目标锦囊的统一行动闸门、跨挂起预算扣减、抵消续体、死亡终局停止询问与防误弃收尾。
// 依赖：HeroKillTrickPlay.h、HeroKillBattle.h、区域效果与伤害流水线。
// 生命周期边界：预检失败零变更；已死目标或已写死亡终局后严禁继续发起后续询问。

#include "Effects/HeroKillTrickPlay.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillOfficialTrickPlay.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Skills/HeroKillSkillInteraction.h"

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
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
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
	if (!Battle.EnsureCanAct(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("锦囊"), OutError))
	{
		return false;
	}
	if (Battle.Trick.bActive || Battle.Dying.bActive)
	{
		OutError = TEXT("已有未结束的锦囊或濒死");
		return false;
	}
	if (Targets.Num() == 0)
	{
		OutError = TEXT("至少要有一个目标");
		return false;
	}
	for (const FHeroKillTrickTarget& Target : Targets)
	{
		if (!Battle.IsValidSeat(Target.Seat) || (Target.EffectKind != 0 && Target.EffectKind != 1) || Target.Amount <= 0)
		{
			OutError = TEXT("目标、效果或数量不合法");
			return false;
		}
		if (Target.EffectSeat >= 0 && !Battle.IsValidSeat(Target.EffectSeat))
		{
			OutError = TEXT("效果承受座位越界");
			return false;
		}
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(TrickCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("锦囊不在当前行动方手牌中");
		return false;
	}
	const FString TrickCardDefId = Card->CardId;

	// 先记根操作（保留完整目标效果明细与抵消白名单）并检预算、分配事件号，再移动锦囊费用牌。
	TArray<FString> TargetParts;
	TargetParts.Reserve(Targets.Num());
	for (const FHeroKillTrickTarget& Target : Targets)
	{
		TargetParts.Add(FString::Printf(
			TEXT("(Seat=%d,Kind=%u,Amount=%d,EffectSeat=%d)"),
			Target.Seat,
			static_cast<uint32>(Target.EffectKind),
			Target.Amount,
			Target.EffectSeat));
	}
	const FString CommandTag = FString::Printf(
		TEXT("Trick(Seat=%d,Card=%d,Targets=[%s],Nullify=%s)"),
		Battle.ActiveSeat,
		TrickCardId,
		*FString::Join(TargetParts, TEXT(";")),
		*FHeroKillBattle::FormatQuotedStringList(NullifyCardIds));
	Battle.BeginRootOperation(CommandTag);
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}

	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = EventId;
	Request.ReasonTag = TEXT("Trick");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = TrickCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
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
	const FHeroKillCardDefinition* TrickDef = Battle.FindCardDefinition(TrickCardDefId);
	if (TrickDef != nullptr)
	{
		FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(
			Battle, Battle.ActiveSeat, *TrickDef, EHeroKillUsageMode::Native, EventId);
	}
	return TryBeginLocked(
		Battle, EventId, { TrickCardId }, Targets, NullifyCardIds, OutError, TrickCardDefId, EHeroKillUsageMode::Native, true);
}

bool FHeroKillTrickPlay::TryExecuteLockedDrawTrick(
	FHeroKillBattle& Battle,
	uint64 EventId,
	int32 ActorSeat,
	const FHeroKillCardDefinition& EffectiveDef,
	EHeroKillUsageMode UsageMode,
	const TArray<int32>& BaseCardIds,
	int32 EffectSeat,
	int32 DefaultResponderSeat,
	int32 DrawCount,
	bool bRecordActivePlay,
	FString& OutError, bool bFormalNullify)
{
	Battle.S28B.LastUsageMode = UsageMode;
	FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(Battle, ActorSeat, EffectiveDef, UsageMode, EventId);
	if (!EffectiveDef.ResponseCardIds.IsEmpty())
	{
		if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
		{
			Battle.EventStack.Last().FrameKind = EHeroKillEventFrameKind::Trick;
		}
		if (bFormalNullify)
		{
			Battle.Trick.Reset();
			Battle.Trick.bActive = true;
			Battle.Trick.EventId = EventId;
			Battle.Trick.SourceSeat = ActorSeat;
			Battle.Trick.Mode = EHeroKillTrickMode::FormalDraw;
			Battle.Trick.BaseCardIds = BaseCardIds;
			Battle.Trick.TargetSeats = { EffectSeat };
			Battle.Trick.EffectAmounts = { DrawCount };
			Battle.Trick.EffectiveCardId = EffectiveDef.CardId;
			Battle.Trick.UsageMode = UsageMode;
			Battle.Trick.bRecordActivePlayOnFinish = bRecordActivePlay;
			return StartSpecialNullify(Battle, OutError);
		}
		FHeroKillTrickTarget Target;
		Target.Seat = DefaultResponderSeat;
		Target.EffectKind = 0;
		Target.Amount = DrawCount;
		Target.EffectSeat = EffectSeat;
		return TryBeginLocked(
			Battle,
			EventId,
			BaseCardIds,
			{ Target },
			EffectiveDef.ResponseCardIds,
			OutError,
			EffectiveDef.CardId,
			UsageMode,
			bRecordActivePlay);
	}

	const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, EffectSeat, DrawCount, EventId);
	if (!Drawn.bSuccess)
	{
		OutError = Drawn.ErrorReason;
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::BudgetExceeded && !Battle.bInternalFaulted)
		{
			Battle.MarkInternalFault(OutError);
		}
		return false;
	}
	if (!TryFinishSettlement(Battle, EventId, BaseCardIds, OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}
	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}
	if (bRecordActivePlay)
	{
		FHeroKillSkillInteraction::RecordSettledActivePlay(Battle, ActorSeat, EffectiveDef.CardId, false);
	}
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}

bool FHeroKillTrickPlay::TryBeginLocked(
	FHeroKillBattle& Battle,
	uint64 EventId,
	const TArray<int32>& BaseCardIds,
	const TArray<FHeroKillTrickTarget>& Targets,
	const TArray<FString>& NullifyCardIds,
	FString& OutError,
	const FString& EffectiveCardId,
	EHeroKillUsageMode UsageMode,
	bool bRecordActivePlay)
{
	Battle.Trick.Reset();
	Battle.Trick.bActive = true;
	Battle.Trick.bWaitingDamage = false;
	Battle.Trick.EventId = EventId;
	Battle.Trick.SourceSeat = Battle.ActiveSeat;
	Battle.Trick.bContinueAfterActorDeath = false;
	Battle.Trick.BaseCardIds = BaseCardIds;
	Battle.Trick.Cursor = 0;
	Battle.Trick.NullifyCardIds = NullifyCardIds;
	Battle.Trick.EffectiveCardId = EffectiveCardId;
	Battle.Trick.UsageMode = UsageMode;
	Battle.Trick.bRecordActivePlayOnFinish = bRecordActivePlay;
	Battle.TrickSkipNotes.Reset();
	Battle.SettlementSkipNotes.Reset();
	const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
	const int32 StartSeat = Battle.IsValidSeat(Battle.ActiveSeat) ? Battle.ActiveSeat : 0;
	for (int32 Step = 0; Step < SeatCount; ++Step)
	{
		const int32 Seat = (StartSeat + Step) % SeatCount;
		for (const FHeroKillTrickTarget& Target : Targets)
		{
			if (Target.Seat != Seat)
			{
				continue;
			}
			Battle.Trick.TargetSeats.Add(Target.Seat);
			Battle.Trick.EffectKinds.Add(Target.EffectKind);
			Battle.Trick.EffectAmounts.Add(Target.Amount);
			Battle.Trick.EffectSeats.Add(Target.EffectSeat);
		}
	}
	if (!AskOrFinish(Battle, OutError))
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

bool FHeroKillTrickPlay::AskOrFinish(FHeroKillBattle& Battle, FString& OutError)
{
	while (Battle.Trick.Cursor < Battle.Trick.TargetSeats.Num())
	{
		const int32 Seat = Battle.Trick.TargetSeats[Battle.Trick.Cursor];
		// 修订版 B76：发起者中途阵亡时立即停止剩余未结算目标（单技能豁免标志除外）。
		if (!Battle.Trick.bContinueAfterActorDeath && Battle.Trick.SourceSeat >= 0)
		{
			const FHeroKillPlayerState* SourcePlayer = Battle.FindPlayer(Battle.Trick.SourceSeat);
			if (SourcePlayer == nullptr || !SourcePlayer->bAlive)
			{
				Battle.TrickSkipNotes.Add(FString::Printf(TEXT("发起者 %d 已阵亡，中止后续目标 %d（修订版 B76）"), Battle.Trick.SourceSeat, Seat));
				Battle.Trick.Cursor = Battle.Trick.TargetSeats.Num();
				break;
			}
		}
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player == nullptr || !Player->bAlive)
		{
			// 前一个目标的结算可能已经让后面的人离场。不再询问，也不执行他的效果。
			Battle.TrickSkipNotes.Add(FString::Printf(TEXT("目标 %d 已死亡或不再合法，跳过"), Seat));
			Battle.Trick.Cursor += 1;
			continue;
		}
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
		{
			// 已有死亡终局或预算暂停时，立即停止任何后续询问并收尾底牌。
			Battle.TrickSkipNotes.Add(FString::Printf(TEXT("对局已终局，跳过目标 %d 的后续询问"), Seat));
			Battle.Trick.Cursor += 1;
			continue;
		}
		return Battle.TrySuspendForDecision(
			Seat,
			EHeroKillRequestKind::TrickNullify,
			Battle.Trick.EventId,
			{ TEXT("Nullify"), TEXT("Resolve") },
			OutError);
	}
	return FinishTrick(Battle, OutError);
}

bool FHeroKillTrickPlay::FinishTrick(FHeroKillBattle& Battle, FString& OutError)
{
	const uint64 EventId = Battle.Trick.EventId;
	if (!TryFinishSettlement(Battle, EventId, Battle.Trick.BaseCardIds, OutError))
	{
		return false;
	}
	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}
	if (Battle.Trick.bRecordActivePlayOnFinish)
	{
		FString RecordedCardId = Battle.Trick.EffectiveCardId;
		if (RecordedCardId.IsEmpty() && Battle.Trick.BaseCardIds.Num() > 0)
		{
			const FHeroKillEntityCard* Settled = Battle.Zones.FindEntityCard(Battle.Trick.BaseCardIds[0]);
			if (Settled != nullptr)
			{
				RecordedCardId = Settled->CardId;
			}
		}
		if (!RecordedCardId.IsEmpty())
		{
			FHeroKillSkillInteraction::RecordSettledActivePlay(
				Battle, Battle.Trick.SourceSeat, RecordedCardId, false);
		}
	}
	Battle.Trick.Reset();
	return true;
}

bool FHeroKillTrickPlay::ContinueAfterDamage(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.Trick.bActive || !Battle.Trick.bWaitingDamage)
	{
		OutError = TEXT("没有等待伤害收尾的锦囊");
		return false;
	}
	Battle.Trick.bWaitingDamage = false;
	Battle.Trick.Cursor += 1;
	return AskOrFinish(Battle, OutError);
}

bool FHeroKillTrickPlay::ContinueAfterResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	const int32 Index = Battle.Trick.Cursor;
	const int32 AskedSeat = Battle.Trick.TargetSeats[Index];

	if (Response.ChosenAction == TEXT("Nullify"))
	{
		if (!Battle.TryPushChildEvent(OutError))
		{
			return false;
		}
		const uint64 ChildEventId = Battle.EventStack.Last().EventId;
		const FHeroKillEntityCard* NullifyEntity = Battle.Zones.FindEntityCard(Response.EntityCardId);
		const FString NullifyCardDefId = NullifyEntity != nullptr ? NullifyEntity->CardId : FString();
		FHeroKillCardMoveBatchRequest MoveRequest;
		MoveRequest.BatchEventId = ChildEventId;
		MoveRequest.ReasonTag = TEXT("Nullify");
		FHeroKillCardMoveItem ToSettlement;
		ToSettlement.EntityCardId = Response.EntityCardId;
		// 多层无懈时反制者可能是发起方或第三方，必须从实际响应者手牌移出。
		ToSettlement.FromLocation = FHeroKillCardLocation::MakeHand(Response.ResponderSeat);
		ToSettlement.ToLocation = FHeroKillCardLocation::MakeSettlement(ChildEventId);
		ToSettlement.InsertPosition = EHeroKillZoneInsertPosition::Back;
		MoveRequest.Items.Add(ToSettlement);
		FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(MoveRequest);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		// 无懈入结算区后按响应者统一触发妙计，且不覆盖主动出牌记录。
		const FHeroKillCardDefinition* NullifyDef = Battle.FindCardDefinition(NullifyCardDefId);
		if (NullifyDef != nullptr)
		{
			FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(
				Battle, Response.ResponderSeat, *NullifyDef, EHeroKillUsageMode::Native, ChildEventId);
		}
		MoveRequest.Items[0].FromLocation = FHeroKillCardLocation::MakeSettlement(ChildEventId);
		MoveRequest.Items[0].ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveRequest.ReasonTag = TEXT("NullifyFinish");
		Moved = Battle.MoveCardsWithEquipment(MoveRequest);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		if (!Battle.TryPopChildEvent(OutError))
		{
			return false;
		}
		// 群体响应锦囊每层从回合归属者开始，其他既有流程保留原有询问顺序。
		if (Battle.Trick.bEnableMultiLayerNullify)
		{
			Battle.Trick.CurrentNullifyLayer += 1;
			Battle.Trick.bNullifyPlayedThisRound = true;
			Battle.Trick.NullifyAskOrder.Reset();
			const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
			for (int32 Step = 0; Step < SeatCount; ++Step)
			{
				const int32 Start = Battle.Trick.Mode != EHeroKillTrickMode::Standard ? Battle.ActiveSeat : (Response.ResponderSeat + 1) % SeatCount;
				const int32 Cand = (Start + Step) % SeatCount;
				const FHeroKillPlayerState* P = Battle.FindPlayer(Cand);
				if (P != nullptr && P->bAlive)
				{
					Battle.Trick.NullifyAskOrder.Add(Cand);
				}
			}
			Battle.Trick.NullifyAskIndex = 0;
			if (Battle.Trick.NullifyAskOrder.Num() > 0)
			{
				const int32 NextCounter = Battle.Trick.NullifyAskOrder[0];
				return Battle.TrySuspendForDecision(
					NextCounter,
					EHeroKillRequestKind::TrickNullify,
					Battle.Trick.EventId,
					{ TEXT("Nullify"), TEXT("Resolve") },
					OutError);
			}
		}
		Battle.Trick.CurrentNullifyLayer = 0;
		Battle.Trick.NullifyAskOrder.Reset();
		Battle.Trick.NullifyAskIndex = 0;
		Battle.Trick.bNullifyPlayedThisRound = false;
		Battle.Trick.Cursor += 1;
		return AskOrFinish(Battle, OutError);
	}

	// 整轮所有存活席位放弃后才按奇偶结算本目标。
	if (Battle.Trick.bEnableMultiLayerNullify && (Battle.Trick.CurrentNullifyLayer > 0 || Battle.Trick.Mode != EHeroKillTrickMode::Standard))
	{
		Battle.Trick.NullifyAskIndex += 1;
		if (Battle.Trick.NullifyAskIndex < Battle.Trick.NullifyAskOrder.Num())
		{
			const int32 NextCounter = Battle.Trick.NullifyAskOrder[Battle.Trick.NullifyAskIndex];
			return Battle.TrySuspendForDecision(
				NextCounter,
				EHeroKillRequestKind::TrickNullify,
				Battle.Trick.EventId,
				{ TEXT("Nullify"), TEXT("Resolve") },
				OutError);
		}
		if ((Battle.Trick.CurrentNullifyLayer % 2) == 1)
		{
			Battle.TrickSkipNotes.Add(FString::Printf(TEXT("目标 %d 被 %d 层无懈最终抵消"), AskedSeat, Battle.Trick.CurrentNullifyLayer));
			Battle.Trick.CurrentNullifyLayer = 0;
			Battle.Trick.NullifyAskOrder.Reset();
			Battle.Trick.NullifyAskIndex = 0;
			Battle.Trick.bNullifyPlayedThisRound = false;
			if (Battle.Trick.Mode == EHeroKillTrickMode::AoeRespond)
			{
				return FHeroKillOfficialTrickPlay::ContinueAoeAfterNullify(Battle, true, OutError);
			}
			if (Battle.Trick.Mode == EHeroKillTrickMode::Recuperate)
			{
				return FHeroKillOfficialTrickPlay::ContinueRecuperateAfterNullify(Battle, true, OutError);
			}
			if (Battle.Trick.Mode == EHeroKillTrickMode::Duel || Battle.Trick.Mode == EHeroKillTrickMode::BorrowKnife || Battle.Trick.Mode == EHeroKillTrickMode::HarvestPool || Battle.Trick.Mode == EHeroKillTrickMode::SelectTarget || Battle.Trick.Mode == EHeroKillTrickMode::FormalDraw)
			{
				return ContinueSpecialAfterNullify(Battle, true, OutError);
			}
			Battle.Trick.Cursor += 1;
			return AskOrFinish(Battle, OutError);
		}
	}
	Battle.Trick.CurrentNullifyLayer = 0;
	Battle.Trick.NullifyAskOrder.Reset();
	Battle.Trick.NullifyAskIndex = 0;
	Battle.Trick.bNullifyPlayedThisRound = false;
	if (Battle.Trick.Mode == EHeroKillTrickMode::AoeRespond)
	{
		return FHeroKillOfficialTrickPlay::ContinueAoeAfterNullify(Battle, false, OutError);
	}
	if (Battle.Trick.Mode == EHeroKillTrickMode::Recuperate)
	{
		return FHeroKillOfficialTrickPlay::ContinueRecuperateAfterNullify(Battle, false, OutError);
	}
	if (Battle.Trick.Mode == EHeroKillTrickMode::Duel || Battle.Trick.Mode == EHeroKillTrickMode::BorrowKnife || Battle.Trick.Mode == EHeroKillTrickMode::HarvestPool || Battle.Trick.Mode == EHeroKillTrickMode::SelectTarget || Battle.Trick.Mode == EHeroKillTrickMode::FormalDraw)
	{
		return ContinueSpecialAfterNullify(Battle, false, OutError);
	}

	// Resolve：若效果目标已死亡则跳过；否则执行摸牌或伤害。
	const int32 EffectSeat = EffectSeatOf(AskedSeat, Battle.Trick.EffectSeats[Index]);
	const FHeroKillPlayerState* EffectPlayer = Battle.FindPlayer(EffectSeat);
	if (EffectPlayer == nullptr || !EffectPlayer->bAlive)
	{
		Battle.TrickSkipNotes.Add(FString::Printf(TEXT("目标 %d 的效果座位已死亡，跳过效果"), AskedSeat));
		Battle.Trick.Cursor += 1;
		return AskOrFinish(Battle, OutError);
	}

	if (Battle.Trick.EffectKinds[Index] == 0)
	{
		const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(
			Battle,
			EffectSeat,
			Battle.Trick.EffectAmounts[Index],
			Battle.Trick.EventId);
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
		Damage.BaseDamage = Battle.Trick.EffectAmounts[Index];
		if (!FHeroKillDamagePlay::Apply(Battle, Damage, OutError))
		{
			return false;
		}
		if (Battle.IsDying() || Battle.SkillTrigger.bActive)
		{
			// 等求救或伤害后被动技能触发队列收尾再问下一家，避免游标提前推进。
			Battle.Trick.bWaitingDamage = true;
			return true;
		}
	}
	Battle.Trick.Cursor += 1;
	return AskOrFinish(Battle, OutError);
}

bool FHeroKillTrickPlay::TryBeginMultiLayerNullify(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	const TArray<FHeroKillTrickTarget>& Targets,
	const TArray<FString>& NullifyCardIds,
	FString& OutError)
{
	if (!TryBegin(Battle, TrickCardId, Targets, NullifyCardIds, OutError))
	{
		return false;
	}
	if (Battle.Trick.bActive)
	{
		Battle.Trick.bEnableMultiLayerNullify = true;
		Battle.Trick.CurrentNullifyLayer = 0;
	}
	return true;
}
