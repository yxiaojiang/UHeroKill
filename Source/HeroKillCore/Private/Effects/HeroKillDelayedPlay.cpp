// 版权与工程归属：HeroKill
// 职责：实现延时牌放入（含生效牌名统一禁重）、同步与交互式四步判定结算、结算区驻留/取牌/留置/传递与六阶段挂起窗口。
// 依赖：HeroKillDelayedPlay.h、HeroKillBattle.h、HeroKillDamagePlay.h、HeroKillJudgment.h、HeroKillZoneEffects.h。
// 生命周期边界：NoJudgmentCard 也要按规则收尾且不计失败；手捧雷无合法接收者留回原主并停判防死循环。

#include "Effects/HeroKillDelayedPlay.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Skills/HeroKillSkillInteraction.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillZoneEffects.h"

namespace
{
	bool SeatHasDelayedCardName(const FHeroKillBattle& Battle, int32 Seat, const FString& CardName)
	{
		if (CardName.IsEmpty())
		{
			return false;
		}
		for (const int32 ExistingId : Battle.GetZones().GetJudgmentCards(Seat))
		{
			for (const FHeroKillDelayedBinding& Binding : Battle.GetDelayedBindings())
			{
				if (Binding.EntityCardId == ExistingId && Binding.CardName == CardName)
				{
					return true;
				}
			}
		}
		return false;
	}
}

bool FHeroKillDelayedPlay::TryPlace(FHeroKillBattle& Battle, const FHeroKillDelayedBinding& Binding, int32 TargetSeat, FString& OutError)
{
	if (!Battle.EnsureCanAct(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("放置延时牌"), OutError))
	{
		return false;
	}
	const FHeroKillPlayerState* TargetPlayer = Battle.FindPlayer(TargetSeat);
	if (TargetPlayer == nullptr || !TargetPlayer->bAlive)
	{
		OutError = TEXT("延时牌目标座位不存在或已死亡");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(Binding.EntityCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("延时牌不在当前行动方手牌中");
		return false;
	}
	const FString PlacedCardId = !Binding.CardName.IsEmpty() ? Binding.CardName : Card->CardId;
	// S28A-R1-07：按显式生效牌名对目标判定区统一禁重（正式派发入口已必填 Def->CardId）；
	// 低层历史 S19A 夹具未填 CardName 时保持兼容，不误拦截旧预算测试。
	if (!Binding.CardName.IsEmpty() && SeatHasDelayedCardName(Battle, TargetSeat, Binding.CardName))
	{
		OutError = FString::Printf(TEXT("目标座位 %d 判定区已存在同名延时牌 %s，禁止重复放置"), TargetSeat, *Binding.CardName);
		return false;
	}
	if (Binding.DrawOnSuccess < 0)
	{
		OutError = TEXT("延时牌判定生效摸牌数不能为负数");
		return false;
	}
	if (!FHeroKillJudgment::ValidatePredicate(Binding.Predicate, OutError))
	{
		return false;
	}

	const FString CommandTag = FString::Printf(
		TEXT("DelayPlace(Seat=%d,Card=%d,Target=%d,MatchSuit=%d,Suit=%u,MatchColor=%d,Color=%u,MatchRank=%d,Rank=%d..%d,SkipPlay=%d,Draw=%d)"),
		Battle.ActiveSeat,
		Binding.EntityCardId,
		TargetSeat,
		Binding.Predicate.bMatchSuit ? 1 : 0,
		static_cast<uint32>(Binding.Predicate.Suit),
		Binding.Predicate.bMatchColor ? 1 : 0,
		static_cast<uint32>(Binding.Predicate.Color),
		Binding.Predicate.bMatchRank ? 1 : 0,
		Binding.Predicate.RankMin,
		Binding.Predicate.RankMax,
		Binding.bSkipPlayOnFail ? 1 : 0,
		Binding.DrawOnSuccess);
	Battle.BeginRootOperation(CommandTag);
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}

	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = EventId;
	Request.ReasonTag = TEXT("DelayPlace");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = Binding.EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeJudgment(TargetSeat);
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		Battle.MarkInternalFault(OutError);
		return false;
	}

	Battle.CleanupDelayedBinding(Binding.EntityCardId);
	Battle.DelayedBindings.Add(Binding);
	Battle.bRoundProgress = true;
	Battle.RecordCommittedInput(CommandTag, true);
	FHeroKillSkillInteraction::RecordSettledActivePlay(Battle, Battle.ActiveSeat, PlacedCardId, false);
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}

bool FHeroKillDelayedPlay::BeginJudgmentPhase(FHeroKillBattle& Battle, FString& OutError)
{
	Battle.SettledDelayedIds.Reset();
	const FString CommandTag = FString::Printf(TEXT("AdvancePhase(Seat=%d,Start->Judgment)"), Battle.ActiveSeat);
	Battle.BeginRootOperation(CommandTag);

	bool bNeedsInteractive = Battle.PhaseHookConfig.bEnableInteractiveJudgment;
	for (const int32 CardId : Battle.Zones.GetJudgmentCards(Battle.ActiveSeat))
	{
		const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardId);
		const FHeroKillCardDefinition* Def = Card ? Battle.FindCardDefinition(Card->CardId) : nullptr;
		if (Def != nullptr && !Def->ResponseCardIds.IsEmpty()) { bNeedsInteractive = true; break; }
	}
	if (bNeedsInteractive)
	{
		const TArray<int32>& Zone = Battle.Zones.GetJudgmentCards(Battle.ActiveSeat);
		TArray<int32> Queue;
		for (int32 Index = Zone.Num() - 1; Index >= 0; --Index)
		{
			Queue.Add(Zone[Index]);
		}
		if (Queue.IsEmpty())
		{
			Battle.EndRootOperation();
			OutError.Reset();
			return true;
		}
		Battle.DelayedActive.Reset();
		Battle.DelayedActive.InitialJudgmentOrder = Zone;
		Battle.DelayedActive.PendingDelayedQueue = MoveTemp(Queue);
		Battle.DelayedActive.PendingQueueIndex = 0;
		return StartNextInteractiveDelayed(Battle, OutError);
	}

	const bool bOk = TryResolveJudgmentPhase(Battle, OutError);
	Battle.EndRootOperation();
	return bOk;
}

bool FHeroKillDelayedPlay::StartNextInteractiveDelayed(FHeroKillBattle& Battle, FString& OutError)
{
	while (Battle.DelayedActive.PendingQueueIndex < Battle.DelayedActive.PendingDelayedQueue.Num())
	{
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
		{
			Battle.DelayedActive.Reset();
			OutError.Reset();
			return true;
		}
		// S28A-R2-01 (B132)：回合归属者已阵亡则立即停止后续延时牌并转入统一死亡收尾。
		const FHeroKillPlayerState* ActivePlayer = Battle.FindPlayer(Battle.ActiveSeat);
		if (ActivePlayer == nullptr || !ActivePlayer->bAlive)
		{
			break;
		}
		const int32 CardId = Battle.DelayedActive.PendingDelayedQueue[Battle.DelayedActive.PendingQueueIndex];
		Battle.DelayedActive.PendingQueueIndex += 1;

		if (Battle.SettledDelayedIds.Contains(CardId))
		{
			continue;
		}
		const FHeroKillEntityCard* DelayedCard = Battle.Zones.FindEntityCard(CardId);
		if (DelayedCard == nullptr || DelayedCard->Location != FHeroKillCardLocation::MakeJudgment(Battle.ActiveSeat))
		{
			continue;
		}
		const FHeroKillDelayedBinding* BindingPtr = Battle.DelayedBindings.FindByPredicate([CardId](const FHeroKillDelayedBinding& Item)
		{
			return Item.EntityCardId == CardId;
		});
		if (BindingPtr == nullptr)
		{
			OutError = TEXT("判定区里的牌没有延时结算约定");
			return false;
		}
		const FHeroKillDelayedBinding Copy = *BindingPtr;
		const FString EffectiveName = Copy.CardName.IsEmpty() ? DelayedCard->CardId : Copy.CardName;
		// S28A-R1-07：若本阶段已有一张同名传递型延时牌无合法接收者留回原主，仅跳过后续同名传递牌，不截断其他非同名延时牌。
		if (Copy.bTransferOnFailOrNoCard && Battle.DelayedActive.StoppedTransferCardNames.Contains(EffectiveName))
		{
			continue;
		}

		uint64 EventId = 0ULL;
		if (!Battle.TryAllocateEventId(EventId, OutError))
		{
			return false;
		}
		FHeroKillEventFrame Frame;
		Frame.EventId = EventId;
		Frame.ParentEventId = Battle.EventStack.Num() > 0 ? Battle.EventStack.Last().EventId : 0ULL;
		Frame.FrameKind = EHeroKillEventFrameKind::DelayedCard;
		Battle.EventStack.Add(Frame);

		// 保留队列进度、原始判定区顺序快照与已停手同名传递牌集合，只刷新单牌运行字段。
		const TArray<int32> SavedQueue = Battle.DelayedActive.PendingDelayedQueue;
		const int32 SavedIndex = Battle.DelayedActive.PendingQueueIndex;
		const TArray<int32> SavedInitialOrder = Battle.DelayedActive.InitialJudgmentOrder;
		const TSet<FString> SavedStoppedNames = Battle.DelayedActive.StoppedTransferCardNames;
		Battle.DelayedActive.Reset();
		Battle.DelayedActive.PendingDelayedQueue = SavedQueue;
		Battle.DelayedActive.PendingQueueIndex = SavedIndex;
		Battle.DelayedActive.InitialJudgmentOrder = SavedInitialOrder;
		Battle.DelayedActive.StoppedTransferCardNames = SavedStoppedNames;

		Battle.DelayedActive.bActive = true;
		Battle.DelayedActive.EventId = EventId;
		Battle.DelayedActive.HolderSeat = Battle.ActiveSeat;
		Battle.DelayedActive.EntityCardId = CardId;
		Battle.DelayedActive.CardName = EffectiveName;
		Battle.DelayedActive.Predicate = Copy.Predicate;
		Battle.DelayedActive.DrawOnSuccess = Copy.DrawOnSuccess;
		Battle.DelayedActive.bSkipPlayOnFail = Copy.bSkipPlayOnFail;
		Battle.DelayedActive.bTransferOnFailOrNoCard = Copy.bTransferOnFailOrNoCard;
		Battle.DelayedActive.OriginSeat = Copy.OriginSeat >= 0 ? Copy.OriginSeat : Battle.ActiveSeat;
		Battle.DelayedActive.bDamageDelayed = Copy.bDamageDelayed;
		Battle.DelayedActive.DamageAmount = Copy.DamageAmount;
		Battle.DelayedActive.bAllowTakeAfterRescue = Copy.bAllowTakeAfterRescue;
		Battle.DelayedActive.TakeCardSeat = Battle.ActiveSeat;
		Battle.DelayedActive.Stage = 0;
		const FHeroKillCardDefinition* DelayedDef = Battle.FindCardDefinition(DelayedCard->CardId);
		const bool bFormalNullify = DelayedDef != nullptr && !DelayedDef->ResponseCardIds.IsEmpty();
		Battle.DelayedActive.NullifyCardIds = bFormalNullify ? DelayedDef->ResponseCardIds
			: (Battle.PhaseHookConfig.DelayedNullifyCardIds.Num() > 0
				? Battle.PhaseHookConfig.DelayedNullifyCardIds : TArray<FString>{ TEXT("CARD_NULLIFY") });

		// 生效期间延时牌暂驻本延时事件的结算区，救回后取牌窗口结束再决定归宿。
		FHeroKillCardMoveBatchRequest MoveReq;
		MoveReq.BatchEventId = EventId;
		MoveReq.ReasonTag = TEXT("DelayedActivate");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = DelayedCard->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		MoveReq.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(MoveReq);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		Battle.bRoundProgress = true;

		// 构建无懈链逆时针询问序。
		Battle.DelayedActive.NullifyAskOrder.Reset();
		if (bFormalNullify || Battle.PhaseHookConfig.DelayedNullifyEligibleSeats.Num() > 0)
		{
			const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
			for (int32 Step = 0; Step < SeatCount; ++Step)
			{
				const int32 Seat = (Battle.ActiveSeat + Step) % SeatCount;
				const FHeroKillPlayerState* P = Battle.FindPlayer(Seat);
				if (P != nullptr && P->bAlive && (bFormalNullify || Battle.PhaseHookConfig.DelayedNullifyEligibleSeats.Contains(Seat)))
				{
					Battle.DelayedActive.NullifyAskOrder.Add(Seat);
				}
			}
		}
		Battle.DelayedActive.NullifyAskIndex = 0;
		return ResumeDelayedCardFrame(Battle, 0, OutError);
	}

	// 全部延时牌结算完成：若回合归属者已非终局阵亡，执行 B132 死亡收尾移交；否则切换 Judgment 阶段。
	Battle.DelayedActive.Reset();
	if (Battle.MatchOutcome == EHeroKillMatchOutcome::None
		&& !Battle.bInternalFaulted
		&& Battle.EventStack.Num() == 0
		&& !Battle.OpenRequest.bOpen)
	{
		const FHeroKillPlayerState* TurnOwner = Battle.FindPlayer(Battle.ActiveSeat);
		if (TurnOwner != nullptr && !TurnOwner->bAlive)
		{
			// S28A-R2-01 (B132)：结清合法效果与延时牌后执行一次死亡收尾（无普通末奖，直接移交下一活席 Start）。
			if (!Battle.HandleTurnOwnerDeathCleanup(OutError))
			{
				return false;
			}
			Battle.EndRootOperation();
			OutError.Reset();
			return true;
		}
		if (Battle.Phase == EHeroKillTurnPhase::Start)
		{
			Battle.Phase = EHeroKillTurnPhase::Judgment;
		}
	}
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}

bool FHeroKillDelayedPlay::ResumeDelayedCardFrame(FHeroKillBattle& Battle, uint8 ChildOutcome, FString& OutError)
{
	while (Battle.DelayedActive.bActive)
	{
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
		{
			// 终局优先：立即停止后续结算与传递。
			const uint64 EventId = Battle.DelayedActive.EventId;
			if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
			{
				Battle.EventStack.Pop();
			}
			Battle.DelayedActive.Reset();
			OutError.Reset();
			return true;
		}

		// Stage 0：延时牌先结无懈链（奇数层抵消）。
		if (Battle.DelayedActive.Stage == 0)
		{
			if (Battle.DelayedActive.NullifyAskIndex < Battle.DelayedActive.NullifyAskOrder.Num())
			{
				const int32 Seat = Battle.DelayedActive.NullifyAskOrder[Battle.DelayedActive.NullifyAskIndex];
				return Battle.TrySuspendForDecision(
					Seat,
					EHeroKillRequestKind::TrickNullify,
					Battle.DelayedActive.EventId,
					{ TEXT("Nullify"), TEXT("Resolve") },
					OutError);
			}
			if ((Battle.DelayedActive.NullifyCount % 2) == 1)
			{
				// 被无懈抵消：按未生效结果收尾（传递型尝试传递，否则弃置）。
				Battle.DelayedActive.JudgmentStatus = static_cast<uint8>(EHeroKillJudgmentStatus::Fail);
				Battle.DelayedActive.Stage = 4;
				continue;
			}
			Battle.DelayedActive.Stage = 1;
			Battle.TrySetResumeCursor(Battle.DelayedActive.EventId, 1, OutError);
			if (!FHeroKillJudgment::TryBeginInteractive(
				Battle,
				Battle.DelayedActive.HolderSeat,
				EHeroKillJudgmentSourceKind::Delayed,
				Battle.DelayedActive.CardName.IsEmpty() ? FString::FromInt(Battle.DelayedActive.EntityCardId) : Battle.DelayedActive.CardName,
				0ULL,
				Battle.DelayedActive.Predicate,
				Battle.PhaseHookConfig.JudgmentCancelEligibleSeats,
				Battle.PhaseHookConfig.JudgmentModifyEligibleSeats,
				Battle.PhaseHookConfig.EffectiveSuitOverride,
				Battle.PhaseHookConfig.bAllowTakeJudgmentCard,
				Battle.DelayedActive.EventId,
				0ULL,
				OutError))
			{
				return false;
			}
			if (Battle.GetOpenRequest() != nullptr || Battle.Judgment.bActive)
			{
				return true;
			}
			continue;
		}

		// Stage 1：判定子帧刚返回（JudgmentStatus 已写入）。
		if (Battle.DelayedActive.Stage == 1)
		{
			const uint8 Status = Battle.DelayedActive.JudgmentStatus;
			if (Status == 3)
			{
				// 翻牌前取消：原位留置、本阶段跳过且不传递（B187～B192）。
				Battle.DelayedActive.Stage = 4;
				continue;
			}
			if (Status == static_cast<uint8>(EHeroKillJudgmentStatus::NoJudgmentCard))
			{
				// 无牌可判不计失败；传递型尝试传递。
				Battle.DelayedActive.Stage = 4;
				continue;
			}
			if (Status == static_cast<uint8>(EHeroKillJudgmentStatus::Success) && Battle.DelayedActive.bDamageDelayed && Battle.DelayedActive.DamageAmount > 0)
			{
				Battle.DelayedActive.Stage = 2;
				Battle.TrySetResumeCursor(Battle.DelayedActive.EventId, 2, OutError);
				FHeroKillDamageRequest Dmg;
				Dmg.SourceSeat = INDEX_NONE; // 手捧雷为无来源伤害。
				Dmg.TargetSeat = Battle.DelayedActive.HolderSeat;
				Dmg.BaseDamage = Battle.DelayedActive.DamageAmount;
				if (!FHeroKillDamagePlay::Apply(Battle, Dmg, OutError))
				{
					return false;
				}
				if (Battle.IsDying() || Battle.SkillTrigger.bActive || Battle.GetOpenRequest() != nullptr)
				{
					return true;
				}
				continue;
			}
			if (Status == static_cast<uint8>(EHeroKillJudgmentStatus::Success) && Battle.DelayedActive.DrawOnSuccess > 0)
			{
				const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(
					Battle, Battle.DelayedActive.HolderSeat, Battle.DelayedActive.DrawOnSuccess, Battle.DelayedActive.EventId);
				if (!Drawn.bSuccess)
				{
					OutError = Drawn.ErrorReason;
					return false;
				}
			}
			if (Status == static_cast<uint8>(EHeroKillJudgmentStatus::Fail) && Battle.DelayedActive.bSkipPlayOnFail)
			{
				Battle.bSkipPlayThisTurn = true;
			}
			Battle.DelayedActive.Stage = 4;
			continue;
		}

		// Stage 2：延时伤害及濒死救回已结清；存活且配置取牌窗口时开放取牌。
		if (Battle.DelayedActive.Stage == 2)
		{
			const FHeroKillPlayerState* Holder = Battle.FindPlayer(Battle.DelayedActive.HolderSeat);
			const TArray<int32> StillInSettlement = Battle.Zones.GetSettlementCardsByEvent(Battle.DelayedActive.EventId);
			if (Holder != nullptr && Holder->bAlive && Battle.DelayedActive.bAllowTakeAfterRescue
				&& StillInSettlement.Contains(Battle.DelayedActive.EntityCardId))
			{
				Battle.DelayedActive.Stage = 3;
				return Battle.TrySuspendForDecision(
					Battle.DelayedActive.TakeCardSeat,
					EHeroKillRequestKind::TakeSettlementCard,
					Battle.DelayedActive.EventId,
					{ TEXT("TakeCard"), TEXT("Pass") },
					OutError);
			}
			Battle.DelayedActive.Stage = 4;
			continue;
		}

		// Stage 3：取牌窗口完成，转入最终归宿。
		if (Battle.DelayedActive.Stage == 3)
		{
			Battle.DelayedActive.Stage = 4;
			continue;
		}

		// Stage 4：处理最终牌去向并弹出 DelayedCard 帧。
		return FinalizeDelayedCardDestination(Battle, OutError);
	}
	OutError.Reset();
	return true;
}

bool FHeroKillDelayedPlay::ContinueAfterNullifyResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	if (Response.ChosenAction == TEXT("Nullify"))
	{
		const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(Response.EntityCardId);
		if (Card != nullptr)
		{
			const FString NullifyCardDefId = Card->CardId;
			FHeroKillCardMoveBatchRequest Req;
			Req.BatchEventId = Battle.DelayedActive.EventId;
			Req.ReasonTag = TEXT("DelayedNullify");
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = Response.EntityCardId;
			Item.FromLocation = Card->Location;
			Item.ToLocation = FHeroKillCardLocation::MakeSettlement(Battle.DelayedActive.EventId);
			Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
			Req.Items.Add(Item);
			FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Req);
			if (!Moved.bSuccess)
			{
				OutError = Moved.ErrorReason;
				return false;
			}
			const FHeroKillCardDefinition* NullifyDef = Battle.FindCardDefinition(NullifyCardDefId);
			if (NullifyDef != nullptr)
			{
				FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(
					Battle, Response.ResponderSeat, *NullifyDef, EHeroKillUsageMode::Native, Battle.DelayedActive.EventId);
			}
			Req.Items[0].FromLocation = FHeroKillCardLocation::MakeSettlement(Battle.DelayedActive.EventId);
			Req.Items[0].ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			Req.ReasonTag = TEXT("DelayedNullifyFinish");
			Moved = Battle.MoveCardsWithEquipment(Req);
			if (!Moved.bSuccess)
			{
				OutError = Moved.ErrorReason;
				return false;
			}
		}
		Battle.DelayedActive.NullifyCount += 1;
		// S28A-R1-05：每次打出无懈后，从出牌者下家起重新开启完整合法反制环，保证前席也有反制机会。
		Battle.DelayedActive.NullifyAskOrder.Reset();
		const FHeroKillEntityCard* DelayedCard = Battle.Zones.FindEntityCard(Battle.DelayedActive.EntityCardId);
		const FHeroKillCardDefinition* DelayedDef = DelayedCard ? Battle.FindCardDefinition(DelayedCard->CardId) : nullptr;
		const bool bFormalNullify = DelayedDef != nullptr && !DelayedDef->ResponseCardIds.IsEmpty();
		if (bFormalNullify || Battle.PhaseHookConfig.DelayedNullifyEligibleSeats.Num() > 0)
		{
			const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
			for (int32 Step = 0; Step < SeatCount; ++Step)
			{
				const int32 Start = bFormalNullify ? Battle.ActiveSeat : (Response.ResponderSeat + 1) % SeatCount;
				const int32 Cand = (Start + Step) % SeatCount;
				const FHeroKillPlayerState* P = Battle.FindPlayer(Cand);
				if (P != nullptr && P->bAlive && (bFormalNullify || Battle.PhaseHookConfig.DelayedNullifyEligibleSeats.Contains(Cand)))
				{
					Battle.DelayedActive.NullifyAskOrder.Add(Cand);
				}
			}
		}
		Battle.DelayedActive.NullifyAskIndex = 0;
		return ResumeDelayedCardFrame(Battle, 0, OutError);
	}
	Battle.DelayedActive.NullifyAskIndex += 1;
	return ResumeDelayedCardFrame(Battle, 0, OutError);
}

bool FHeroKillDelayedPlay::ContinueAfterTakeCardResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	if (Response.ChosenAction == TEXT("TakeCard"))
	{
		FHeroKillCardMoveBatchRequest Req;
		Req.BatchEventId = Battle.DelayedActive.EventId;
		Req.ReasonTag = TEXT("TakeDelayedCard");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = Response.EntityCardId;
		Item.FromLocation = FHeroKillCardLocation::MakeSettlement(Battle.DelayedActive.EventId);
		Item.ToLocation = FHeroKillCardLocation::MakeHand(Response.ResponderSeat);
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Req.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Req);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		Battle.bRoundProgress = true;
	}
	Battle.DelayedActive.Stage = 4;
	return ResumeDelayedCardFrame(Battle, 0, OutError);
}

bool FHeroKillDelayedPlay::FinalizeDelayedCardDestination(FHeroKillBattle& Battle, FString& OutError)
{
	const uint64 EventId = Battle.DelayedActive.EventId;
	const int32 CardId = Battle.DelayedActive.EntityCardId;
	const int32 HolderSeat = Battle.DelayedActive.HolderSeat;
	const uint8 Status = Battle.DelayedActive.JudgmentStatus;
	const bool bTransfer = Battle.DelayedActive.bTransferOnFailOrNoCard;
	const int32 OriginSeat = Battle.DelayedActive.OriginSeat;
	const FString CardName = Battle.DelayedActive.CardName;
	TArray<int32> SavedQueue = Battle.DelayedActive.PendingDelayedQueue;
	const int32 SavedIndex = Battle.DelayedActive.PendingQueueIndex;
	TArray<int32> SavedInitialOrder = Battle.DelayedActive.InitialJudgmentOrder;
	TSet<FString> SavedStoppedNames = Battle.DelayedActive.StoppedTransferCardNames;
	bool bStopSameName = false;

	const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(EventId);
	if (StillThere.Contains(CardId))
	{
		FHeroKillCardLocation Dest = FHeroKillCardLocation::MakeDiscardPile();
		bool bKeepBinding = false;

		if (Status == 3)
		{
			// 翻前取消：原位留置，本阶段跳过且不传递。
			Dest = FHeroKillCardLocation::MakeJudgment(HolderSeat);
			bKeepBinding = true;
		}
		else if (bTransfer && (Status == static_cast<uint8>(EHeroKillJudgmentStatus::Fail)
			|| Status == static_cast<uint8>(EHeroKillJudgmentStatus::NoJudgmentCard)))
		{
			// 传递型延时牌：逆时针寻找下一合法（存活且无同名延时牌）接收者。
			const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
			int32 Receiver = INDEX_NONE;
			for (int32 Step = 1; Step < SeatCount; ++Step)
			{
				const int32 Candidate = (HolderSeat + Step) % SeatCount;
				const FHeroKillPlayerState* P = Battle.FindPlayer(Candidate);
				if (P != nullptr && P->bAlive && !SeatHasDelayedCardName(Battle, Candidate, CardName))
				{
					Receiver = Candidate;
					break;
				}
			}
			if (Receiver != INDEX_NONE)
			{
				Dest = FHeroKillCardLocation::MakeJudgment(Receiver);
				bKeepBinding = true;
			}
			else
			{
				// S28A-R1-07：绕场无合法接收者时留回当前持有者 HolderSeat（非初始 OriginSeat），
				// 仅标记本阶段跳过后续同名传递牌防死循环，继续结算队列中其他非同名延时牌。
				Dest = FHeroKillCardLocation::MakeJudgment(HolderSeat);
				bKeepBinding = true;
				bStopSameName = true;
				SavedStoppedNames.Add(CardName);
				Battle.TrickSkipNotes.Add(FString::Printf(TEXT("传递型延时牌 %s 绕场无合法接收者，留回当前持有者 %d 并跳过本阶段后续同名牌"), *CardName, HolderSeat));
			}
		}

		FHeroKillCardMoveBatchRequest Req;
		Req.BatchEventId = EventId;
		Req.ReasonTag = bKeepBinding ? TEXT("DelayedKeepOrTransfer") : TEXT("DelayedDiscard");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		Item.ToLocation = Dest;
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		// S28A-R1-07：延时牌原位留置回原持有者判定区时，按阶段初快照恢复相对顺序（杜绝 [A,B] 取消后变成 [B,A]）。
		if (bKeepBinding && Dest == FHeroKillCardLocation::MakeJudgment(HolderSeat))
		{
			const int32 OrigPos = SavedInitialOrder.IndexOfByKey(CardId);
			if (OrigPos != INDEX_NONE)
			{
				const TArray<int32>& CurrentZone = Battle.Zones.GetJudgmentCards(HolderSeat);
				int32 RestoreIdx = CurrentZone.Num();
				for (int32 CurIdx = 0; CurIdx < CurrentZone.Num(); ++CurIdx)
				{
					const int32 OtherOrigPos = SavedInitialOrder.IndexOfByKey(CurrentZone[CurIdx]);
					if (OtherOrigPos != INDEX_NONE && OtherOrigPos > OrigPos)
					{
						RestoreIdx = CurIdx;
						break;
					}
				}
				Item.TargetInsertIndex = RestoreIdx;
			}
		}
		Req.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Req);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
		if (!bKeepBinding)
		{
			Battle.CleanupDelayedBinding(CardId);
		}
	}
	else
	{
		// 延时牌已被救回后取牌等窗口取走：跳过弃置并清理旧绑定。
		Battle.SettlementSkipNotes.Add(FString::Printf(TEXT("延时牌 %d 已被取走，跳过默认弃置/传递"), CardId));
		Battle.CleanupDelayedBinding(CardId);
	}

	Battle.SettledDelayedIds.Add(CardId);
	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}

	Battle.DelayedActive.Reset();
	(void)bStopSameName;
	(void)OriginSeat;
	Battle.DelayedActive.PendingDelayedQueue = MoveTemp(SavedQueue);
	Battle.DelayedActive.PendingQueueIndex = SavedIndex;
	Battle.DelayedActive.InitialJudgmentOrder = MoveTemp(SavedInitialOrder);
	Battle.DelayedActive.StoppedTransferCardNames = MoveTemp(SavedStoppedNames);
	return StartNextInteractiveDelayed(Battle, OutError);
}

bool FHeroKillDelayedPlay::TryResolveJudgmentPhase(FHeroKillBattle& Battle, FString& OutError)
{
	if (Battle.bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障状态，拒绝延时判定：%s"), *Battle.InternalFaultReason);
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，拒绝延时判定");
		return false;
	}

	const TArray<int32>& Zone = Battle.Zones.GetJudgmentCards(Battle.ActiveSeat);
	TArray<int32> LastInFirst;
	for (int32 Index = Zone.Num() - 1; Index >= 0; --Index)
	{
		LastInFirst.Add(Zone[Index]);
	}
	bool bPhaseMutated = false;
	for (const int32 CardId : LastInFirst)
	{
		if (Battle.SettledDelayedIds.Contains(CardId))
		{
			continue;
		}
		const FHeroKillDelayedBinding* BindingPtr = Battle.DelayedBindings.FindByPredicate([CardId](const FHeroKillDelayedBinding& Item)
		{
			return Item.EntityCardId == CardId;
		});
		if (BindingPtr == nullptr)
		{
			OutError = TEXT("判定区里的牌没有延时结算约定");
			if (bPhaseMutated)
			{
				Battle.MarkInternalFault(OutError);
			}
			return false;
		}
		const FHeroKillDelayedBinding BindingCopy = *BindingPtr;

		FHeroKillJudgmentResult Flip;
		if (!FHeroKillJudgment::TryFlip(Battle, BindingCopy.Predicate, Flip, OutError))
		{
			if (Battle.MatchOutcome != EHeroKillMatchOutcome::BudgetExceeded && !Battle.bInternalFaulted && bPhaseMutated)
			{
				Battle.MarkInternalFault(OutError);
			}
			return false;
		}
		if (Flip.Status != EHeroKillJudgmentStatus::NoJudgmentCard)
		{
			bPhaseMutated = true;
		}

		const FHeroKillEntityCard* Delayed = Battle.Zones.FindEntityCard(CardId);
		if (Delayed == nullptr || Delayed->Location != FHeroKillCardLocation::MakeJudgment(Battle.ActiveSeat))
		{
			OutError = TEXT("延时牌已不在判定区，不能收尾");
			Battle.MarkInternalFault(OutError);
			return false;
		}

		uint64 FinishEventId = 0ULL;
		if (!Battle.TryAllocateEventId(FinishEventId, OutError))
		{
			return false;
		}

		FHeroKillCardMoveBatchRequest Request;
		Request.BatchEventId = FinishEventId;
		Request.ReasonTag = TEXT("DelayFinish");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = Delayed->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Request.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			Battle.MarkInternalFault(OutError);
			return false;
		}

		bPhaseMutated = true;
		Battle.bRoundProgress = true;
		Battle.CleanupDelayedBinding(CardId);
		Battle.SettledDelayedIds.Add(CardId);

		if (Flip.Status == EHeroKillJudgmentStatus::NoJudgmentCard)
		{
			continue;
		}
		if (Flip.Status == EHeroKillJudgmentStatus::Success && BindingCopy.DrawOnSuccess > 0)
		{
			if (Battle.FaultInjection == EHeroKillFaultInjectionPoint::DelayedAfterDiscardBeforeDraw)
			{
				Battle.FaultInjection = EHeroKillFaultInjectionPoint::None;
				OutError = TEXT("测试注入：延时判定已翻牌并弃置延时牌，但后续摸牌步骤发生不可恢复失败");
				Battle.MarkInternalFault(OutError);
				return false;
			}
			const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(
				Battle,
				Battle.ActiveSeat,
				BindingCopy.DrawOnSuccess,
				FinishEventId);
			if (!Drawn.bSuccess)
			{
				OutError = Drawn.ErrorReason;
				Battle.MarkInternalFault(OutError);
				return false;
			}
		}
		if (Flip.Status == EHeroKillJudgmentStatus::Fail && BindingCopy.bSkipPlayOnFail)
		{
			Battle.bSkipPlayThisTurn = true;
		}
	}
	OutError.Reset();
	return true;
}

bool FHeroKillDelayedPlay::TryOpenPhaseWindow(
	FHeroKillBattle& Battle,
	EHeroKillTurnPhase PendingPhase,
	const TArray<FString>& AllowedActions,
	const TArray<int32>& AllowedSeats,
	FString& OutError)
{
	Battle.BeginRootOperation(FString::Printf(TEXT("PhaseWindow(Seat=%d,Phase=%u)"), Battle.ActiveSeat, static_cast<uint32>(PendingPhase)));
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}
	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::TurnPhase;
	Frame.ResumeCursor = static_cast<int32>(PendingPhase);
	Battle.EventStack.Add(Frame);

	Battle.TurnPhaseCont.Reset();
	Battle.TurnPhaseCont.bActive = true;
	Battle.TurnPhaseCont.EventId = EventId;
	Battle.TurnPhaseCont.TurnSeat = Battle.ActiveSeat;
	Battle.TurnPhaseCont.PendingPhase = PendingPhase;

	if (!Battle.TrySuspendForDecision(Battle.ActiveSeat, EHeroKillRequestKind::PhaseChoice, EventId, AllowedActions, OutError))
	{
		return false;
	}
	Battle.OpenRequest.AllowedTargetSeats = AllowedSeats;
	return true;
}

bool FHeroKillDelayedPlay::ContinueAfterPhaseChoice(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	if (!Battle.TurnPhaseCont.bActive)
	{
		OutError = TEXT("没有活跃的阶段挂起窗口");
		return false;
	}
	const EHeroKillTurnPhase P = Battle.TurnPhaseCont.PendingPhase;
	if (P == EHeroKillTurnPhase::Judgment)
	{
		if (Response.ChosenAction == TEXT("DrawReplace"))
		{
			// 替代摸牌成立后不再补常规摸牌。
			Battle.TurnPhaseCont.bDrawReplaced = true;
			Battle.bDrawConsumedThisTurn = true;
			Battle.bRoundProgress = true;
		}
		else if (Response.ChosenAction == TEXT("DrawModify"))
		{
			Battle.TurnPhaseCont.DrawDelta = 1;
		}
	}
	else if (P == EHeroKillTurnPhase::Discard)
	{
		if (Response.ChosenAction == TEXT("Swap") && Battle.Zones.GetDrawPile().Num() > 0)
		{
			const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, Battle.TurnPhaseCont.TurnSeat, 1, Battle.TurnPhaseCont.EventId);
			if (!Drawn.bSuccess)
			{
				OutError = Drawn.ErrorReason;
				return false;
			}
		}
	}
	else if (P == EHeroKillTurnPhase::End)
	{
		if (Response.ChosenAction == TEXT("EndDraw"))
		{
			const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, Battle.TurnPhaseCont.TurnSeat, 1, Battle.TurnPhaseCont.EventId);
			if (!Drawn.bSuccess)
			{
				OutError = Drawn.ErrorReason;
				return false;
			}
		}
		else if (Response.ChosenAction == TEXT("EndSelect") && Battle.IsValidSeat(Response.ChosenTargetSeat))
		{
			Battle.ScheduleSkipFullTurn(Response.ChosenTargetSeat);
		}
	}
	Battle.TurnPhaseCont.bWindowResolved = true;
	return ResumeTurnPhaseWindow(Battle, OutError);
}

bool FHeroKillDelayedPlay::ResumeTurnPhaseWindow(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.TurnPhaseCont.bActive)
	{
		OutError.Reset();
		return true;
	}
	const uint64 EventId = Battle.TurnPhaseCont.EventId;
	const EHeroKillTurnPhase P = Battle.TurnPhaseCont.PendingPhase;
	const bool bReplaced = Battle.TurnPhaseCont.bDrawReplaced;
	const int32 DrawDelta = Battle.TurnPhaseCont.DrawDelta;
	const int32 Seat = Battle.TurnPhaseCont.TurnSeat;

	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}
	Battle.TurnPhaseCont.Reset();

	if (P == EHeroKillTurnPhase::Judgment)
	{
		if (!bReplaced && !Battle.bDrawConsumedThisTurn)
		{
			const int32 DrawCount = FMath::Max(0, Battle.DrawPerTurn + DrawDelta);
			if (DrawCount > 0)
			{
				const uint64 MoveSeq = Battle.NextMoveBatchSeq;
				const FHeroKillDrawResult Drawn = Battle.Zones.DrawCards(Seat, DrawCount, Battle.Rng, MoveSeq);
				if (!Drawn.bSuccess)
				{
					OutError = Drawn.ErrorReason;
					return false;
				}
				Battle.NextMoveBatchSeq = MoveSeq + 1ULL;
				if (Drawn.DrawnEntityIds.Num() > 0)
				{
					Battle.bRoundProgress = true;
				}
			}
			if (FHeroKillPlayerState* Player = Battle.FindPlayerMutable(Seat))
			{
				Player->PerTurnCounter += 1;
			}
			Battle.bDrawConsumedThisTurn = true;
		}
		Battle.Phase = EHeroKillTurnPhase::Draw;
	}
	else if (P == EHeroKillTurnPhase::Discard)
	{
		Battle.Phase = EHeroKillTurnPhase::End;
	}
	else if (P == EHeroKillTurnPhase::End)
	{
		Battle.FinishTurn();
	}
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}
