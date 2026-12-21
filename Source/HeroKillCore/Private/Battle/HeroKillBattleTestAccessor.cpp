// 版权与工程归属：HeroKill
// 职责：实现仅测试夹具使用的对局辅助入口，保证正式对外命令路径干净收口。
// 依赖：HeroKillBattleTestAccessor.h。
// 生命周期边界：同步静态方法，仅在测试夹具中调用。

#include "Battle/HeroKillBattleTestAccessor.h"

#include "Effects/HeroKillDelayedPlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Effects/HeroKillVitality.h"

bool FHeroKillBattleTestAccessor::TryPlayFromHand(FHeroKillBattle& Battle, int32 Seat, int32 EntityCardId, FString& OutError)
{
	if (!Battle.EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("测试骨架出牌"), OutError))
	{
		return false;
	}

	const uint64 MoveSeq = Battle.NextMoveBatchSeq;
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = MoveSeq;
	Request.ReasonTag = TEXT("TestPlay");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = FHeroKillCardLocation::MakeHand(Seat);
	Item.ToLocation = FHeroKillCardLocation::MakeSettlement(MoveSeq);
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);

	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	Battle.NextMoveBatchSeq = MoveSeq + 1ULL;
	Battle.bRoundProgress = true;
	OutError.Reset();
	return true;
}

bool FHeroKillBattleTestAccessor::TryCommitPlayIntent(FHeroKillBattle& Battle, int32 Seat, FString& OutError)
{
	if (!Battle.PlayIntent.bActive || Battle.PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可提交的出牌意图");
		return false;
	}
	if (!Battle.EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("提交出牌意图"), OutError))
	{
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(Battle.PlayIntent.CardEntityId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Seat))
	{
		OutError = TEXT("意图选中的实体牌已不在手牌中");
		return false;
	}

	// 先检预算并分配事件号，再执行移牌。
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}

	const uint64 ParentId = Battle.EventStack.Num() > 0 ? Battle.EventStack.Last().EventId : 0ULL;
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = EventId;
	Request.ReasonTag = TEXT("CommitPlay");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = Battle.PlayIntent.CardEntityId;
	Item.FromLocation = FHeroKillCardLocation::MakeHand(Seat);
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
	Frame.ParentEventId = ParentId;
	Battle.EventStack.Add(Frame);
	Battle.PlayIntent = FHeroKillPlayIntent();
	Battle.bRoundProgress = true;
	OutError.Reset();
	return true;
}

bool FHeroKillBattleTestAccessor::TryFinishRootEventForTest(FHeroKillBattle& Battle, uint64 EventId, FString& OutError)
{
	if (Battle.OpenRequest.bOpen)
	{
		OutError = TEXT("仍有未关闭的挂起请求，不能收尾根事件");
		return false;
	}
	if (Battle.EventStack.Num() != 1 || Battle.EventStack[0].EventId != EventId)
	{
		OutError = TEXT("事件栈顶不是指定的唯一根事件");
		return false;
	}
	const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(EventId);
	for (const int32 CardId : StillThere)
	{
		FHeroKillCardMoveBatchRequest MoveReq;
		MoveReq.BatchEventId = EventId;
		MoveReq.ReasonTag = TEXT("TestRootFinish");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		MoveReq.Items.Add(Item);
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(MoveReq);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			return false;
		}
	}
	Battle.EventStack.Pop();
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}

bool FHeroKillBattleTestAccessor::TrySuspendForDecision(
	FHeroKillBattle& Battle,
	int32 ResponderSeat,
	const TArray<FString>& AllowedActions,
	FString& OutError)
{
	if (Battle.EventStack.Num() == 0)
	{
		OutError = TEXT("没有可挂起的事件帧");
		return false;
	}
	return Battle.TrySuspendForDecision(
		ResponderSeat,
		EHeroKillRequestKind::None,
		Battle.EventStack.Last().EventId,
		AllowedActions,
		OutError);
}

bool FHeroKillBattleTestAccessor::TrySubmitSkeletonDecision(
	FHeroKillBattle& Battle,
	uint64 InBattleId,
	uint64 RequestSeq,
	int32 ResponderSeat,
	const FString& ChosenAction,
	FString& OutError)
{
	if (Battle.bInternalFaulted)
	{
		OutError = TEXT("对局已进入内部故障状态");
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停");
		return false;
	}
	if (!Battle.OpenRequest.bOpen)
	{
		OutError = TEXT("没有待响应的请求，拒绝重复提交");
		return false;
	}
	if (InBattleId != Battle.BattleId || InBattleId != Battle.OpenRequest.BattleId)
	{
		OutError = TEXT("对局号不匹配，拒绝旧局或他局回调");
		return false;
	}
	if (RequestSeq != Battle.OpenRequest.RequestSeq)
	{
		OutError = TEXT("请求序号不匹配，拒绝过期或串号响应");
		return false;
	}
	if (ResponderSeat != Battle.OpenRequest.ResponderSeat)
	{
		OutError = TEXT("不是指定响应方");
		return false;
	}
	if (!Battle.OpenRequest.AllowedActions.Contains(ChosenAction))
	{
		OutError = TEXT("该动作不在允许列表中");
		return false;
	}
	Battle.OpenRequest.bOpen = false;
	if (Battle.EventStack.Num() > 0)
	{
		Battle.EventStack.Last().bSuspended = false;
	}
	OutError.Reset();
	return true;
}

bool FHeroKillBattleTestAccessor::TryPushChildEvent(FHeroKillBattle& Battle, FString& OutError)
{
	return Battle.TryPushChildEvent(OutError);
}

bool FHeroKillBattleTestAccessor::TryPopChildEvent(FHeroKillBattle& Battle, FString& OutError)
{
	return Battle.TryPopChildEvent(OutError);
}

bool FHeroKillBattleTestAccessor::TrySetResumeCursor(FHeroKillBattle& Battle, uint64 EventId, int32 Cursor, FString& OutError)
{
	return Battle.TrySetResumeCursor(EventId, Cursor, OutError);
}

bool FHeroKillBattleTestAccessor::TrySetSeatHp(FHeroKillBattle& Battle, int32 Seat, int32 NewHp, FString& OutError)
{
	FHeroKillPlayerState* Player = Battle.FindPlayerMutable(Seat);
	if (Player == nullptr)
	{
		OutError = TEXT("座位不存在");
		return false;
	}
	const int32 OldHp = Player->CurrentHp;
	if (!Player->TrySetCurrentHp(NewHp, OutError))
	{
		return false;
	}
	if (Player->CurrentHp != OldHp)
	{
		Battle.bRoundProgress = true;
	}
	return true;
}

bool FHeroKillBattleTestAccessor::TryAddSeatStatus(
	FHeroKillBattle& Battle,
	int32 Seat,
	const FString& StatusId,
	int32 StackCount,
	bool bExpiresAtTurnEnd,
	FString& OutError)
{
	FHeroKillPlayerState* Player = Battle.FindPlayerMutable(Seat);
	if (Player == nullptr)
	{
		OutError = TEXT("座位不存在");
		return false;
	}
	if (!Player->TryAddOngoingStatus(StatusId, StackCount, OutError, bExpiresAtTurnEnd))
	{
		return false;
	}
	Battle.bRoundProgress = true;
	return true;
}

void FHeroKillBattleTestAccessor::BeginRoundProgressWindow(FHeroKillBattle& Battle)
{
	Battle.bRoundProgress = false;
}

bool FHeroKillBattleTestAccessor::TryDispatchEvents(FHeroKillBattle& Battle, int32 EventCount, FString& OutError)
{
	if (Battle.bInternalFaulted)
	{
		OutError = TEXT("对局已进入内部故障状态");
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停");
		return false;
	}
	if (EventCount <= 0)
	{
		OutError = TEXT("派发事件数必须大于 0");
		return false;
	}
	for (int32 Index = 0; Index < EventCount; ++Index)
	{
		uint64 EventId = 0ULL;
		if (!Battle.TryAllocateEventId(EventId, OutError))
		{
			return false;
		}
		FHeroKillEventFrame Frame;
		Frame.EventId = EventId;
		Frame.ParentEventId = Battle.EventStack.Num() > 0 ? Battle.EventStack.Last().EventId : 0ULL;
		Battle.EventStack.Add(Frame);
	}
	OutError.Reset();
	return true;
}

void FHeroKillBattleTestAccessor::EndRootOperationForTest(FHeroKillBattle& Battle)
{
	Battle.EndRootOperation();
}

bool FHeroKillBattleTestAccessor::TryArrangeCards(
	FHeroKillBattle& Battle,
	const TArray<int32>& EntityCardIds,
	const FHeroKillCardLocation& From,
	const FHeroKillCardLocation& To,
	FString& OutError)
{
	if (EntityCardIds.Num() == 0)
	{
		OutError = TEXT("摆牌列表不得为空");
		return false;
	}
	FHeroKillCardMoveBatchRequest Request;
	Request.ReasonTag = TEXT("Arrange");
	Request.Items.Reserve(EntityCardIds.Num());
	for (const int32 EntityCardId : EntityCardIds)
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = EntityCardId;
		Item.FromLocation = From;
		Item.ToLocation = To;
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Request.Items.Add(Item);
	}
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	if (From.Zone == EHeroKillCardZone::Judgment && To.Zone != EHeroKillCardZone::Judgment)
	{
		for (const int32 EntityCardId : EntityCardIds)
		{
			Battle.CleanupDelayedBinding(EntityCardId);
		}
	}
	OutError.Reset();
	return true;
}

bool FHeroKillBattleTestAccessor::TryMoveCardsWithReasonForTest(
	FHeroKillBattle& Battle,
	const TArray<int32>& EntityCardIds,
	const FHeroKillCardLocation& From,
	const FHeroKillCardLocation& To,
	const FString& ReasonTag,
	FString& OutError)
{
	if (EntityCardIds.Num() == 0)
	{
		OutError = TEXT("移牌列表不得为空");
		return false;
	}
	FHeroKillCardMoveBatchRequest Request;
	Request.ReasonTag = ReasonTag;
	for (const int32 EntityCardId : EntityCardIds)
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = EntityCardId;
		Item.FromLocation = From;
		Item.ToLocation = To;
		if (To.Zone == EHeroKillCardZone::DrawPile)
		{
			Item.InsertPosition = EHeroKillZoneInsertPosition::Front;
		}
		Request.Items.Add(Item);
	}
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	OutError.Reset();
	return true;
}

EHeroKillMatchOutcome FHeroKillBattleTestAccessor::EvaluateRoundEnd(const FHeroKillBattle& Battle)
{
	return Battle.EvaluateRoundEnd();
}

void FHeroKillBattleTestAccessor::SetFaultInjection(FHeroKillBattle& Battle, EHeroKillFaultInjectionPoint Point)
{
	Battle.FaultInjection = Point;
	Battle.Zones.TestOnly_SetFailAfterRecycle(Point == EHeroKillFaultInjectionPoint::DrawAfterRecycleBeforeSecondTake);
}

FHeroKillPlayerState* FHeroKillBattleTestAccessor::FindPlayerMutable(FHeroKillBattle& Battle, int32 Seat)
{
	return Battle.FindPlayerMutable(Seat);
}

bool FHeroKillBattleTestAccessor::ApplyDamageForTest(FHeroKillBattle& Battle, const FHeroKillDamageRequest& Request, FString& OutError)
{
	return FHeroKillDamagePlay::Apply(Battle, Request, OutError);
}

bool FHeroKillBattleTestAccessor::TryArmStrikeModifiers(FHeroKillBattle& Battle, int32 SourceModifier, int32 TargetModifier, FString& OutError)
{
	return FHeroKillDamagePlay::TryArmStrikeModifiers(Battle, SourceModifier, TargetModifier, OutError);
}

bool FHeroKillBattleTestAccessor::TrySettleDeathOutcome(FHeroKillBattle& Battle, FString& OutError)
{
	return FHeroKillDamagePlay::TrySettleDeathOutcome(Battle, OutError);
}

bool FHeroKillBattleTestAccessor::TryRecoverHpForTest(FHeroKillBattle& Battle, int32 Seat, int32 Amount, FString& OutError)
{
	return FHeroKillVitality::TryRecover(Battle, Seat, Amount, OutError);
}

bool FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(
	FHeroKillBattle& Battle,
	const FHeroKillJudgmentPredicate& Predicate,
	FHeroKillJudgmentResult& OutResult,
	FString& OutError)
{
	return FHeroKillJudgment::TryFlip(Battle, Predicate, OutResult, OutError);
}

bool FHeroKillBattleTestAccessor::TryResolveJudgmentPhaseForTest(FHeroKillBattle& Battle, FString& OutError)
{
	return FHeroKillDelayedPlay::TryResolveJudgmentPhase(Battle, OutError);
}

FHeroKillDrawResult FHeroKillBattleTestAccessor::TryDrawForSeatForTest(FHeroKillBattle& Battle, int32 Seat, int32 Count, uint64 BatchEventId)
{
	return FHeroKillZoneEffects::TryDrawForSeat(Battle, Seat, Count, BatchEventId);
}

bool FHeroKillBattleTestAccessor::TryDiscardOneForTest(
	FHeroKillBattle& Battle,
	int32 Seat,
	EHeroKillCardZone Zone,
	int32 EntityCardId,
	uint64 BatchEventId,
	FString& OutError)
{
	return FHeroKillZoneEffects::TryDiscardOne(Battle, Seat, Zone, EntityCardId, BatchEventId, OutError);
}

bool FHeroKillBattleTestAccessor::TryTransferForTest(FHeroKillBattle& Battle, int32 EntityCardId, const FHeroKillCardLocation& To, FString& OutError)
{
	return FHeroKillZoneEffects::TryTransfer(Battle, EntityCardId, To, OutError);
}

bool FHeroKillBattleTestAccessor::TryBeginStrikeForTest(
	FHeroKillBattle& Battle,
	int32 AttackCardId,
	int32 DefenderSeat,
	int32 BaseDamage,
	const TArray<FString>& ResponseCardIds,
	int32 LimitPerTurn,
	FString& OutError)
{
	return FHeroKillStrikePlay::TryBegin(Battle, AttackCardId, DefenderSeat, BaseDamage, ResponseCardIds, LimitPerTurn, OutError);
}

bool FHeroKillBattleTestAccessor::TryBeginTrickForTest(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	const TArray<FHeroKillTrickTarget>& Targets,
	const TArray<FString>& NullifyCardIds,
	FString& OutError)
{
	return FHeroKillTrickPlay::TryBegin(Battle, TrickCardId, Targets, NullifyCardIds, OutError);
}

FHeroKillSkillRegistry& FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(FHeroKillBattle& Battle)
{
	return Battle.SkillRegistry;
}

#if WITH_DEV_AUTOMATION_TESTS
void FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(
	FHeroKillBattle& Battle,
	EHeroKillPermyriadForce Force,
	int32 ForcedSample)
{
	Battle.bHasTestSkillRollOverride = (Force != EHeroKillPermyriadForce::None);
	Battle.TestSkillRollForce = Force;
	Battle.TestSkillRollSample = ForcedSample;
}
#endif

bool FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(
	FHeroKillBattle& Battle,
	int32 Seat,
	int32 EntityCardId,
	EHeroKillEquipmentSlot Slot,
	FString& OutError)
{
	return FHeroKillEquipmentPlay::TryReplace(Battle, Seat, EntityCardId, Slot, OutError);
}

bool FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(
	FHeroKillBattle& Battle,
	const FHeroKillDelayedBinding& Binding,
	int32 TargetSeat,
	FString& OutError)
{
	return FHeroKillDelayedPlay::TryPlace(Battle, Binding, TargetSeat, OutError);
}

bool FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(
	FHeroKillBattle& Battle,
	int32 Seat,
	int32 EntityCardId,
	int32 Amount,
	FString& OutError)
{
	return FHeroKillVitality::TryUseRecoverCard(Battle, Seat, EntityCardId, Amount, OutError);
}

FHeroKillPhaseHookConfig& FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(FHeroKillBattle& Battle)
{
	return Battle.PhaseHookConfig;
}

bool FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(
	FHeroKillBattle& Battle,
	int32 AttackerSeat,
	int32 DefenderSeat,
	int32 BaseDamage,
	const TArray<FString>& ResponseCardIds,
	uint64 ParentContextEventId,
	bool bContinueAfterActorDeath,
	FString& OutError)
{
	return FHeroKillStrikePlay::TryBeginNestedStrike(
		Battle, AttackerSeat, DefenderSeat, BaseDamage, ResponseCardIds, ParentContextEventId, bContinueAfterActorDeath, OutError);
}

bool FHeroKillBattleTestAccessor::TryTransferStrikeTargetForTest(FHeroKillBattle& Battle, int32 NewTargetSeat, FString& OutError)
{
	return FHeroKillStrikePlay::TryTransferTarget(Battle, NewTargetSeat, OutError);
}

bool FHeroKillBattleTestAccessor::TryApplyDamageWithTransferForTest(
	FHeroKillBattle& Battle,
	const FHeroKillDamageRequest& Request,
	bool bAllowWholeTransfer,
	bool bContinueAfterActorDeath,
	FString& OutError)
{
	return FHeroKillDamagePlay::TryApplyWithTransfer(Battle, Request, bAllowWholeTransfer, bContinueAfterActorDeath, OutError);
}

bool FHeroKillBattleTestAccessor::TryBeginMultiLayerNullifyForTest(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	const TArray<FHeroKillTrickTarget>& Targets,
	const TArray<FString>& NullifyCardIds,
	FString& OutError)
{
	return FHeroKillTrickPlay::TryBeginMultiLayerNullify(Battle, TrickCardId, Targets, NullifyCardIds, OutError);
}

bool FHeroKillBattleTestAccessor::TryBeginDuelForTest(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	int32 TargetSeat,
	const TArray<FString>& StrikeCardIds,
	int32 InitiatorNeedStrikes,
	int32 TargetNeedStrikes,
	FString& OutError)
{
	return FHeroKillTrickPlay::TryBeginDuel(Battle, TrickCardId, TargetSeat, StrikeCardIds, InitiatorNeedStrikes, TargetNeedStrikes, OutError);
}

bool FHeroKillBattleTestAccessor::TryBeginBorrowKnifeForTest(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	int32 HolderSeat,
	int32 VictimSeat,
	const TArray<FString>& StrikeCardIds,
	FString& OutError)
{
	return FHeroKillTrickPlay::TryBeginBorrowKnife(Battle, TrickCardId, HolderSeat, VictimSeat, StrikeCardIds, OutError);
}

bool FHeroKillBattleTestAccessor::TryBeginHarvestPoolForTest(
	FHeroKillBattle& Battle,
	int32 TrickCardId,
	const TArray<int32>& TargetSeats,
	int32 PoolCount,
	FString& OutError)
{
	return FHeroKillTrickPlay::TryBeginHarvestPool(Battle, TrickCardId, TargetSeats, PoolCount, OutError);
}

bool FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
	FHeroKillBattle& Battle,
	int32 JudgeSeat,
	EHeroKillJudgmentSourceKind SourceKind,
	const FString& SourceId,
	const FHeroKillJudgmentPredicate& Predicate,
	const TArray<int32>& CancelEligibleSeats,
	const TArray<int32>& ModifyEligibleSeats,
	EHeroKillCardSuit EffectiveSuitOverride,
	bool bAllowTakeFinalCard,
	FString& OutError)
{
	// S28A-R1-06：不再预写全局 PhaseHookConfig，完全随本判定帧传递改判候选。
	return FHeroKillJudgment::TryBeginInteractive(
		Battle,
		JudgeSeat,
		SourceKind,
		SourceId,
		0ULL,
		Predicate,
		CancelEligibleSeats,
		ModifyEligibleSeats,
		EffectiveSuitOverride,
		bAllowTakeFinalCard,
		0ULL,
		0ULL,
		OutError);
}

void FHeroKillBattleTestAccessor::SetStrikeActorDeathExemptionForTest(FHeroKillBattle& Battle, bool bContinueAfterActorDeath)
{
	Battle.Strike.bContinueAfterActorDeath = bContinueAfterActorDeath;
}

void FHeroKillBattleTestAccessor::SetRequiredDefendCountForTest(FHeroKillBattle& Battle, int32 Count)
{
	Battle.Strike.RequiredDefendCount = FMath::Max(1, Count);
	Battle.Strike.DefendPaidCount = 0;
}

bool FHeroKillBattleTestAccessor::TryBeginMultiTargetStrikeForTest(
	FHeroKillBattle& Battle,
	int32 AttackCardId,
	const TArray<int32>& TargetSeats,
	int32 BaseDamage,
	const TArray<FString>& ResponseCardIds,
	int32 LimitPerTurn,
	bool bContinueAfterActorDeath,
	FString& OutError)
{
	return FHeroKillStrikePlay::TryBeginMultiTarget(
		Battle, AttackCardId, TargetSeats, BaseDamage, ResponseCardIds, LimitPerTurn, bContinueAfterActorDeath, OutError);
}

bool FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentWithSourcesForTest(
	FHeroKillBattle& Battle,
	int32 JudgeSeat,
	EHeroKillJudgmentSourceKind SourceKind,
	const FString& SourceId,
	const FHeroKillJudgmentPredicate& Predicate,
	const TArray<int32>& CancelEligibleSeats,
	const TArray<FHeroKillJudgmentModifySource>& ModifyEligibleSources,
	EHeroKillCardSuit EffectiveSuitOverride,
	bool bAllowTakeFinalCard,
	FString& OutError)
{
	return FHeroKillJudgment::TryBeginInteractiveWithSources(
		Battle,
		JudgeSeat,
		SourceKind,
		SourceId,
		0ULL,
		Predicate,
		CancelEligibleSeats,
		ModifyEligibleSources,
		EffectiveSuitOverride,
		bAllowTakeFinalCard,
		0ULL,
		0ULL,
		OutError);
}

void FHeroKillBattleTestAccessor::ScheduleStrikeFollowupForTest(FHeroKillBattle& Battle, const FString& FollowupCardId)
{
	FHeroKillStrikePlay::ScheduleFollowup(Battle, FollowupCardId);
}

bool FHeroKillBattleTestAccessor::TrySelfLossThenSkillDamageForTest(
	FHeroKillBattle& Battle,
	int32 ActorSeat,
	int32 LossAmount,
	int32 TargetSeat,
	int32 SkillDamageAmount,
	bool bContinueAfterActorDeath,
	FString& OutError)
{
	return FHeroKillDamagePlay::TrySelfLossThenSkillDamage(
		Battle, ActorSeat, LossAmount, TargetSeat, SkillDamageAmount, bContinueAfterActorDeath, OutError);
}
