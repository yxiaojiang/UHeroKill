// 版权与工程归属：HeroKill
// 职责：实现基础杀牌的正式开打、实时距离校验、跨挂起预算扣减与受控防御续体。
// 依赖：HeroKillBattle.h、HeroKillStrikePlay.h、HeroKillDamagePlay.h、HeroKillEquipmentPlay.h。
// 生命周期边界：预检失败零变更；已提交响应后的内部失败由调用方统一走故障封口。

#include "Effects/HeroKillStrikePlay.h"

#include "Battle/HeroKillBattle.h"
#include "Skills/HeroKillSkillInteraction.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Events/HeroKillUnifiedResponse.h"
#include "Skills/HeroKillSkillAuras.h"
#include "Skills/HeroKillSkillExecutor.h"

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
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	return true;
}

bool FHeroKillStrikePlay::FinishAttackCards(FHeroKillBattle& Battle, FString& OutError)
{
	const uint64 EventId = Battle.Strike.EventId;
	const bool bWasNested = Battle.Strike.bIsNested;
	const int32 AttackerSeat = Battle.Strike.AttackerSeat;
	const bool bRecordActivePlay = !bWasNested && Battle.Strike.ParentContextEventId == 0ULL
		&& Battle.ActiveSeat == AttackerSeat && Battle.GetPhase() == EHeroKillTurnPhase::Play;
	FString RecordedCardId = Battle.Strike.EffectiveCardId;
	if (RecordedCardId.IsEmpty() && Battle.Strike.CardId > 0)
	{
		if (const FHeroKillEntityCard* StrikeCard = Battle.Zones.FindEntityCard(Battle.Strike.CardId))
		{
			RecordedCardId = StrikeCard->CardId;
		}
	}
	const uint8 OutcomeCode = Battle.Strike.bWasDefended ? 1 : 0;
	const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(EventId);
	for (const int32 CardId : StillThere)
	{
		// 只弃仍挂在本事件结算区的进攻底牌。中途被拿走的牌不在这个列表里。
		if (!MoveOne(
			Battle,
			CardId,
			FHeroKillCardLocation::MakeSettlement(EventId),
			FHeroKillCardLocation::MakeDiscardPile(),
			EventId,
			TEXT("StrikeFinish"),
			OutError))
		{
			return false;
		}
	}
	Battle.Strike.Reset();
	if (Battle.SuspendedStrikes.Num() > 0)
	{
		Battle.Strike = Battle.SuspendedStrikes.Pop();
	}
	if (bWasNested && Battle.EventStack.Num() >= 2 && Battle.EventStack.Last().EventId == EventId)
	{
		if (!Battle.TryPopChildEventWithOutcome(OutcomeCode, OutError))
		{
			return false;
		}
		return Battle.ResumeTopFrame(OutError);
	}
	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}
	if (bRecordActivePlay && !RecordedCardId.IsEmpty())
	{
		FHeroKillSkillInteraction::RecordSettledActivePlay(Battle, AttackerSeat, RecordedCardId, false);
	}
	return true;
}

void FHeroKillStrikePlay::RecalculateTargetMarks(const FHeroKillBattle& Battle, FHeroKillStrikeContinuation& InOutStrike)
{
	// S28A-R1-03 (B222 / B273)：先完全清空旧目标标记，再仅基于当前攻守双方实时状态重新计算，严禁继承旧值。
	InOutStrike.TargetMarks.Reset();
	InOutStrike.TargetMarks.EvaluatedTargetSeat = InOutStrike.DefenderSeat;
	InOutStrike.TargetMarks.bEvaluated = true;

	auto HasStatus = [](const FHeroKillPlayerState* Player, const TCHAR* StatusId) -> bool
	{
		if (Player == nullptr) return false;
		return Player->OngoingStatuses.ContainsByPredicate([StatusId](const FHeroKillOngoingStatus& S)
		{
			return S.StatusId == StatusId && S.StackCount > 0;
		});
	};

	const FHeroKillPlayerState* Attacker = Battle.FindPlayer(InOutStrike.AttackerSeat);
	const FHeroKillPlayerState* Defender = Battle.FindPlayer(InOutStrike.DefenderSeat);
	const FHeroKillSkillAuraSummary AttackerAura = FHeroKillSkillAuras::DeriveSeatAura(Battle, InOutStrike.AttackerSeat);
	InOutStrike.TargetMarks.bIgnoreArmor = AttackerAura.bIgnoreArmor || HasStatus(Attacker, TEXT("ST_IGNORE_ARMOR"));

	// 按当前目标独立重算锁结果（豹头类规则）、精准与强命标记（零正式英雄 ID 硬编码）。
	const bool bTargetHasLockCondition = HasStatus(Defender, TEXT("ST_LOCK_RESULT_TARGET"));
	InOutStrike.TargetMarks.bStrongHitLocked = HasStatus(Attacker, TEXT("ST_STRONG_HIT_SOURCE")) && bTargetHasLockCondition;
	InOutStrike.TargetMarks.bPreciseActive = HasStatus(Attacker, TEXT("ST_PRECISE_SOURCE"))
		&& !HasStatus(Defender, TEXT("ST_PRECISE_IMMUNE_TARGET"))
		&& !InOutStrike.TargetMarks.bStrongHitLocked;
	InOutStrike.TargetMarks.bForceHit = HasStatus(Attacker, TEXT("ST_FORCE_HIT_SOURCE")) || InOutStrike.TargetMarks.bStrongHitLocked;

	const int32 ArmorEntityId = Battle.GetZones().GetEquipmentCardInSlot(InOutStrike.DefenderSeat, EHeroKillEquipmentSlot::Armor);
	InOutStrike.TargetMarks.bArmorJudgeAvailable = (ArmorEntityId > 0 && !InOutStrike.TargetMarks.bIgnoreArmor && !InOutStrike.TargetMarks.bStrongHitLocked);
	InOutStrike.TargetMarks.bArmorJudgeConsumedThisOpportunity = false;
}

bool FHeroKillStrikePlay::TryTransferTarget(FHeroKillBattle& Battle, int32 NewTargetSeat, FString& OutError)
{
	if (!Battle.Strike.bActive)
	{
		OutError = TEXT("没有正在进行的进攻可转移目标");
		return false;
	}
	// S28A-R1-03：拒绝回传或重复经过已历目标链（如 2→1→2），保持原目标、标记与请求序号零变更。
	if (Battle.Strike.VisitedTargetSeats.Contains(NewTargetSeat))
	{
		OutError = FString::Printf(TEXT("目标 %d 已在本击已历目标链中，禁止回传转移"), NewTargetSeat);
		return false;
	}
	const FHeroKillPlayerState* NewTarget = Battle.FindPlayer(NewTargetSeat);
	if (NewTarget == nullptr || !NewTarget->bAlive)
	{
		OutError = TEXT("转移目标不存在或已死亡");
		return false;
	}
	Battle.Strike.VisitedTargetSeats.Add(NewTargetSeat);
	Battle.Strike.DefenderSeat = NewTargetSeat;
	if (Battle.Strike.TargetItems.IsValidIndex(Battle.Strike.CurrentTargetIndex))
	{
		Battle.Strike.TargetItems[Battle.Strike.CurrentTargetIndex].TargetSeat = NewTargetSeat;
	}
	RecalculateTargetMarks(Battle, Battle.Strike);
	if (Battle.OpenRequest.bOpen && Battle.OpenRequest.Kind == EHeroKillRequestKind::StrikeDefend
		&& Battle.OpenRequest.SourceEventId == Battle.Strike.EventId)
	{
		// 重新签发新序号指向新目标，旧序号自动失效。
		Battle.OpenRequest.ResponderSeat = NewTargetSeat;
		Battle.OpenRequest.RequestSeq = Battle.NextRequestSeq++;
	}
	OutError.Reset();
	return true;
}

bool FHeroKillStrikePlay::TryBeginNestedStrike(
	FHeroKillBattle& Battle,
	int32 AttackerSeat,
	int32 DefenderSeat,
	int32 BaseDamage,
	const TArray<FString>& ResponseCardIds,
	uint64 ParentContextEventId,
	bool bContinueAfterActorDeath,
	FString& OutError)
{
	if (Battle.bInternalFaulted || Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已故障或终局，拒绝发起嵌套进攻");
		return false;
	}
	if (!Battle.IsValidSeat(AttackerSeat) || !Battle.IsValidSeat(DefenderSeat) || BaseDamage <= 0)
	{
		OutError = TEXT("嵌套进攻参数非法");
		return false;
	}
	const FHeroKillPlayerState* Defender = Battle.FindPlayer(DefenderSeat);
	if (Defender == nullptr || !Defender->bAlive)
	{
		OutError = TEXT("嵌套进攻目标已死亡");
		return false;
	}
	if (Battle.EventStack.Num() == 0)
	{
		OutError = TEXT("嵌套进攻必须拥有父事件帧");
		return false;
	}

	// S28A-R1-01：先检验当前父请求是否允许让位，不支持时拒绝且零变更；压子帧失败时回滚父请求。
	if (!Battle.YieldOpenRequestForChild(OutError))
	{
		return false;
	}
	if (Battle.Strike.bActive)
	{
		Battle.SuspendedStrikes.Add(Battle.Strike);
	}
	if (!Battle.TryPushChildEventWithKind(EHeroKillEventFrameKind::Strike, OutError))
	{
		if (Battle.SuspendedStrikes.Num() > 0)
		{
			Battle.Strike = Battle.SuspendedStrikes.Pop();
		}
		Battle.RestoreLastYieldedRequestOnFailure();
		return false;
	}
	const uint64 EventId = Battle.EventStack.Last().EventId;

	Battle.Strike.Reset();
	Battle.Strike.bActive = true;
	Battle.Strike.bIsNested = true;
	Battle.Strike.ParentContextEventId = ParentContextEventId;
	Battle.Strike.EventId = EventId;
	Battle.Strike.AttackerSeat = AttackerSeat;
	Battle.Strike.DefenderSeat = DefenderSeat;
	Battle.Strike.BaseDamage = BaseDamage;
	Battle.Strike.bContinueAfterActorDeath = bContinueAfterActorDeath;
	Battle.Strike.ResponseCardIds = ResponseCardIds;
	Battle.Strike.VisitedTargetSeats = { DefenderSeat };
	Battle.Strike.TargetItems = { { DefenderSeat, BaseDamage, false } };
	Battle.Strike.CurrentTargetIndex = 0;
	RecalculateTargetMarks(Battle, Battle.Strike);

	return Battle.TrySuspendForDecision(
		DefenderSeat,
		EHeroKillRequestKind::StrikeDefend,
		EventId,
		{ TEXT("Defend"), TEXT("Pass") },
		OutError);
}

bool FHeroKillStrikePlay::CanApplyHitEffect(
	const FHeroKillBattle& Battle, int32 OwnerSeat, int32 TargetSeat, const FString* FollowupCardId)
{
	const auto& Strike = Battle.Strike;
	if (!Strike.bActive || Strike.AttackerSeat != OwnerSeat || Strike.DefenderSeat != TargetSeat)
	{
		return false;
	}
	if (FollowupCardId == nullptr)
	{
		return Strike.bResolvingDamage;
	}
	const FHeroKillCardDefinition* Def = Battle.FindCardDefinition(*FollowupCardId);
	int32 Damage = 1;
	const auto* Param = Def && Def->Effects.Num() == 1 ? Def->Effects[0].Params.Find(TEXT("Damage")) : nullptr;
	return (Param == nullptr || (Param->TryGetInt(Damage) && Damage > 0)) && Strike.bWasDefended && !Strike.bFollowup && Strike.PendingFollowupCardId.IsEmpty()
		&& Def != nullptr && Def->bEnabled && Def->Effects.Num() == 1
		&& Def->Effects[0].HandlerId == TEXT("EFF_DEAL_DAMAGE")
		&& FHeroKillCombatRules::IsWithinAttackRange(FHeroKillEquipmentPlay::GetDistance(Battle, OwnerSeat, TargetSeat));
}

int32 FHeroKillStrikePlay::GetIgnoredArmor(const FHeroKillBattle& Battle, int32 DefenderSeat)
{
	const auto& Strike = Battle.Strike;
	if (!Strike.bActive || Strike.DefenderSeat != DefenderSeat
		|| !FHeroKillSkillAuras::DeriveSeatAura(Battle, Strike.AttackerSeat).bIgnoreArmor)
	{
		return 0;
	}
	return Battle.GetZones().GetEquipmentCardInSlot(DefenderSeat, EHeroKillEquipmentSlot::Armor);
}

bool FHeroKillStrikePlay::CanModifyPendingDamage(const FHeroKillBattle& Battle, int32 OwnerSeat, int32 TargetSeat)
{
	return Battle.Strike.bAwaitingDamage
		&& Battle.Strike.DefenderSeat == TargetSeat
		&& (Battle.Strike.AttackerSeat == OwnerSeat || Battle.Strike.DefenderSeat == OwnerSeat);
}

void FHeroKillStrikePlay::ScheduleFollowup(FHeroKillBattle& Battle, const FString& CardId)
{
	Battle.Strike.PendingFollowupCardId = CardId;
}

bool FHeroKillStrikePlay::TryBegin(
	FHeroKillBattle& Battle,
	int32 AttackCardId,
	int32 DefenderSeat,
	int32 BaseDamage,
	const TArray<FString>& ResponseCardIds,
	int32 LimitPerTurn,
	FString& OutError)
{
	if (!Battle.EnsureCanAct(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("进攻"), OutError))
	{
		return false;
	}
	if (Battle.Strike.bActive)
	{
		OutError = TEXT("已有未完成的进攻");
		return false;
	}
	if (BaseDamage <= 0)
	{
		OutError = TEXT("基础伤害必须大于 0");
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
	// Step 21：实时叠加行动方有效被动光环的出牌次数上限修正。
	TargetInput.LimitPerTurn = FHeroKillSkillAuras::ResolveEffectiveStrikeLimit(Battle, Battle.ActiveSeat, LimitPerTurn);
	const FHeroKillTargetCheckResult TargetResult = FHeroKillCombatRules::CheckTargets(TargetInput);
	if (!TargetResult.bOk)
	{
		OutError = TargetResult.Error;
		return false;
	}

	// 实时由双方当前装备区与 CardsById 派生距离，不再接受外部手传距离输入。
	const FHeroKillDistanceInput Distance = FHeroKillEquipmentPlay::GetDistance(Battle, Battle.ActiveSeat, DefenderSeat);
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

	// 先记根操作（保留全部影响结算的实际输入参数与白名单元素边界）并查预算、分配事件号，再执行移牌。
	const FString CommandTag = FString::Printf(
		TEXT("Strike(Seat=%d,Card=%d,Target=%d,BaseDamage=%d,Limit=%d,Responses=%s)"),
		Battle.ActiveSeat,
		AttackCardId,
		DefenderSeat,
		BaseDamage,
		LimitPerTurn,
		*FHeroKillBattle::FormatQuotedStringList(ResponseCardIds));
	Battle.BeginRootOperation(CommandTag);
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}

	Battle.Strike.LockedTargetSeats = { DefenderSeat };
	Battle.S28B.LastLockedStrikeTargets = Battle.Strike.LockedTargetSeats;
	Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
	Battle.S28B.LastStrikeRole = TEXT("Attack");

	if (!MoveOne(
		Battle,
		AttackCardId,
		FHeroKillCardLocation::MakeHand(Battle.ActiveSeat),
		FHeroKillCardLocation::MakeSettlement(EventId),
		EventId,
		TEXT("Strike"),
		OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::Strike;
	Frame.ParentEventId = Battle.EventStack.Num() > 0 ? Battle.EventStack.Last().EventId : 0ULL;
	Battle.EventStack.Add(Frame);
	Battle.bRoundProgress = true;
	Battle.StrikeUsesThisTurn += 1;
	Battle.Strike.bActive = true;
	Battle.Strike.EventId = EventId;
	Battle.Strike.AttackerSeat = Battle.ActiveSeat;
	Battle.Strike.DefenderSeat = DefenderSeat;
	Battle.Strike.CardId = AttackCardId;
	Battle.Strike.BaseDamage = BaseDamage;
	Battle.Strike.SourceModifier = 0;
	Battle.Strike.TargetModifier = 0;
	Battle.Strike.ResponseCardIds = ResponseCardIds;
	Battle.Strike.VisitedTargetSeats = { DefenderSeat };
	Battle.Strike.TargetItems = { { DefenderSeat, BaseDamage, false } };
	Battle.Strike.CurrentTargetIndex = 0;
	RecalculateTargetMarks(Battle, Battle.Strike);
	Battle.RecordCommittedInput(CommandTag, true);

	if (!Battle.TrySuspendForDecision(
		DefenderSeat,
		EHeroKillRequestKind::StrikeDefend,
		EventId,
		{ TEXT("Defend"), TEXT("Pass") },
		OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}
	return true;
}

bool FHeroKillStrikePlay::TryBeginMultiTarget(
	FHeroKillBattle& Battle,
	int32 AttackCardId,
	const TArray<int32>& TargetSeats,
	int32 BaseDamage,
	const TArray<FString>& ResponseCardIds,
	int32 LimitPerTurn,
	bool bContinueAfterActorDeath,
	FString& OutError)
{
	if (!Battle.EnsureCanAct(Battle.ActiveSeat, EHeroKillTurnPhase::Play, TEXT("进攻"), OutError))
	{
		return false;
	}
	if (Battle.Strike.bActive)
	{
		OutError = TEXT("已有未完成的进攻");
		return false;
	}
	if (BaseDamage <= 0)
	{
		OutError = TEXT("基础伤害必须大于 0");
		return false;
	}
	if (TargetSeats.Num() == 0)
	{
		OutError = TEXT("至少需要指定 1 个进攻目标");
		return false;
	}
	const int32 EffectiveLimit = FHeroKillSkillAuras::ResolveEffectiveStrikeLimit(Battle, Battle.ActiveSeat, LimitPerTurn);
	if (EffectiveLimit > 0 && Battle.StrikeUsesThisTurn >= EffectiveLimit)
	{
		OutError = TEXT("本回合出杀次数已达上限");
		return false;
	}
	// 逐项校验目标合法性与距离，但保留重复座位（支持门神接管重叠两刀绝不去重，B274）。
	for (const int32 TargetSeat : TargetSeats)
	{
		const FHeroKillPlayerState* TargetPlayer = Battle.FindPlayer(TargetSeat);
		if (TargetPlayer == nullptr || !TargetPlayer->bAlive || TargetSeat == Battle.ActiveSeat)
		{
			OutError = FString::Printf(TEXT("进攻目标座位 %d 不存在、已死亡或为自身"), TargetSeat);
			return false;
		}
		const FHeroKillDistanceInput Distance = FHeroKillEquipmentPlay::GetDistance(Battle, Battle.ActiveSeat, TargetSeat);
		if (!FHeroKillCombatRules::IsWithinAttackRange(Distance))
		{
			OutError = FString::Printf(TEXT("目标座位 %d 超出攻击距离"), TargetSeat);
			return false;
		}
	}
	const FHeroKillEntityCard* AttackCard = Battle.Zones.FindEntityCard(AttackCardId);
	if (AttackCard == nullptr || AttackCard->Location != FHeroKillCardLocation::MakeHand(Battle.ActiveSeat))
	{
		OutError = TEXT("进攻牌不在当前行动方手牌中");
		return false;
	}

	TArray<FString> TargetStrs;
	TargetStrs.Reserve(TargetSeats.Num());
	for (const int32 Seat : TargetSeats)
	{
		TargetStrs.Add(FString::FromInt(Seat));
	}
	const FString CommandTag = FString::Printf(
		TEXT("StrikeMulti(Seat=%d,Card=%d,Targets=[%s],BaseDamage=%d,Limit=%d,Responses=%s)"),
		Battle.ActiveSeat,
		AttackCardId,
		*FString::Join(TargetStrs, TEXT(",")),
		BaseDamage,
		LimitPerTurn,
		*FHeroKillBattle::FormatQuotedStringList(ResponseCardIds));
	Battle.BeginRootOperation(CommandTag);
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}

	Battle.Strike.LockedTargetSeats = TargetSeats;
	Battle.S28B.LastLockedStrikeTargets = TargetSeats;
	Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
	Battle.S28B.LastStrikeRole = TEXT("Attack");

	// 单张攻击底牌只移入结算区一次，所有有序目标项结束后才统一收尾弃置。
	if (!MoveOne(
		Battle,
		AttackCardId,
		FHeroKillCardLocation::MakeHand(Battle.ActiveSeat),
		FHeroKillCardLocation::MakeSettlement(EventId),
		EventId,
		TEXT("Strike"),
		OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::Strike;
	Frame.ParentEventId = Battle.EventStack.Num() > 0 ? Battle.EventStack.Last().EventId : 0ULL;
	Battle.EventStack.Add(Frame);
	Battle.bRoundProgress = true;
	Battle.StrikeUsesThisTurn += 1;

	Battle.Strike.Reset();
	Battle.Strike.bActive = true;
	Battle.Strike.EventId = EventId;
	Battle.Strike.AttackerSeat = Battle.ActiveSeat;
	Battle.Strike.DefenderSeat = TargetSeats[0];
	Battle.Strike.CardId = AttackCardId;
	Battle.Strike.BaseDamage = BaseDamage;
	Battle.Strike.bContinueAfterActorDeath = bContinueAfterActorDeath;
	Battle.Strike.ResponseCardIds = ResponseCardIds;
	Battle.Strike.TargetItems.Reserve(TargetSeats.Num());
	for (const int32 Seat : TargetSeats)
	{
		Battle.Strike.TargetItems.Add({ Seat, BaseDamage, false });
	}
	Battle.Strike.CurrentTargetIndex = 0;
	Battle.Strike.VisitedTargetSeats = { TargetSeats[0] };
	RecalculateTargetMarks(Battle, Battle.Strike);
	Battle.RecordCommittedInput(CommandTag, true);

	if (!Battle.TrySuspendForDecision(
		TargetSeats[0],
		EHeroKillRequestKind::StrikeDefend,
		EventId,
		{ TEXT("Defend"), TEXT("Pass") },
		OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}
	return true;
}

bool FHeroKillStrikePlay::TryCompleteAfterDamage(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.Strike.bActive || Battle.GetOpenRequest() != nullptr)
	{
		return true;
	}
	if (Battle.Strike.bAwaitingDamage)
	{
		Battle.Strike.bAwaitingDamage = false;
		if (Battle.Strike.bDamagePrevented)
		{
			// 龙鳞刀等命中免伤：跳过实际伤害流水线，不触发掉血收益与受伤技。
			Battle.Strike.bDamagePrevented = false;
			return TryCompleteAfterDamage(Battle, OutError);
		}
		Battle.Strike.bResolvingDamage = true;
		FHeroKillDamageRequest Damage;
		Damage.SourceSeat = Battle.Strike.AttackerSeat;
		Damage.TargetSeat = Battle.Strike.DefenderSeat;
		Damage.BaseDamage = Battle.Strike.BaseDamage;
		Damage.SourceModifier = Battle.Strike.SourceModifier;
		Damage.TargetModifier = Battle.Strike.TargetModifier;
		const uint64 PrevDyingEventId = Battle.Dying.bActive ? Battle.Dying.EventId : 0ULL;
		const uint64 PrevSkillTriggerEventId = Battle.SkillTrigger.bActive ? Battle.SkillTrigger.EventId : 0ULL;
		if (!FHeroKillDamagePlay::Apply(Battle, Damage, OutError))
		{
			return false;
		}
		// S28A-R1-01：仅在本次伤害新引发濒死/技能队列/请求时挂起，避免被外层已让位的 Dying 或 SkillTrigger 误卡住。
		const bool bNewDyingStarted = (Battle.Dying.bActive && Battle.Dying.EventId != PrevDyingEventId);
		const bool bNewSkillTriggerStarted = (Battle.SkillTrigger.bActive && Battle.SkillTrigger.EventId != PrevSkillTriggerEventId);
		return bNewDyingStarted || bNewSkillTriggerStarted || Battle.GetOpenRequest() != nullptr || TryCompleteAfterDamage(Battle, OutError);
	}
	const int32 Attacker = Battle.Strike.AttackerSeat;
	const int32 Defender = Battle.Strike.DefenderSeat;
	const bool bContinueAfterActorDeath = Battle.Strike.bContinueAfterActorDeath;
	const FHeroKillCardDefinition* Followup = Battle.FindCardDefinition(Battle.Strike.PendingFollowupCardId);

	// S28A-R1-03 (K19 / K21)：追击杀作为当前目标项的子帧压栈结算，先结清追击再恢复父攻击及后续目标，严禁提前弃置父底牌或重开父请求。
	if (Followup != nullptr && !Battle.Strike.bFollowup)
	{
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
		{
			return FinishAttackCards(Battle, OutError);
		}
		const FHeroKillPlayerState* AttackerPlayer = Battle.FindPlayer(Attacker);
		if (!bContinueAfterActorDeath && (AttackerPlayer == nullptr || !AttackerPlayer->bAlive))
		{
			Battle.Strike.PendingFollowupCardId.Reset();
			// B76：发起者已阵亡且无豁免，不再发起追击，继续走下方终止/收尾。
		}
		else
		{
			int32 FollowupDamage = Battle.Strike.BaseDamage;
			if (Followup->Effects.Num() > 0)
			{
				if (const FHeroKillEffectParamValue* Damage = Followup->Effects[0].Params.Find(TEXT("Damage")))
				{
					Damage->TryGetInt(FollowupDamage);
				}
			}
			const uint64 ParentEventId = Battle.Strike.EventId;
			const TArray<FString> FollowupResponses = Followup->ResponseCardIds;
			// 清除父项追击标记，防止追击子帧返回后重复发动。
			Battle.Strike.PendingFollowupCardId.Reset();
			Battle.SuspendedStrikes.Add(Battle.Strike);
			if (!Battle.TryPushChildEventWithKind(EHeroKillEventFrameKind::Strike, OutError))
			{
				if (Battle.SuspendedStrikes.Num() > 0)
				{
					Battle.Strike = Battle.SuspendedStrikes.Pop();
				}
				return false;
			}
			const uint64 ChildEventId = Battle.EventStack.Last().EventId;
			Battle.Strike.Reset();
			Battle.Strike.bActive = true;
			Battle.Strike.bFollowup = true;
			Battle.Strike.bIsNested = true;
			Battle.Strike.ParentContextEventId = ParentEventId;
			Battle.Strike.EventId = ChildEventId;
			Battle.Strike.AttackerSeat = Attacker;
			Battle.Strike.DefenderSeat = Defender;
			Battle.Strike.BaseDamage = FollowupDamage;
			Battle.Strike.bContinueAfterActorDeath = bContinueAfterActorDeath;
			Battle.Strike.ResponseCardIds = FollowupResponses;
			Battle.Strike.VisitedTargetSeats = { Defender };
			Battle.Strike.TargetItems = { { Defender, FollowupDamage, false } };
			Battle.Strike.CurrentTargetIndex = 0;
			RecalculateTargetMarks(Battle, Battle.Strike);
			return Battle.TrySuspendForDecision(
				Defender, EHeroKillRequestKind::StrikeDefend, ChildEventId, { TEXT("Defend"), TEXT("Pass") }, OutError);
		}
	}

	if (Battle.Strike.TargetItems.IsValidIndex(Battle.Strike.CurrentTargetIndex))
	{
		Battle.Strike.TargetItems[Battle.Strike.CurrentTargetIndex].bResolved = true;
	}

	// S28A-R1-03 (B274/B76/B289)：同一张攻击牌尚有后续有序目标项时，保留底牌在结算区并依序推进（每项独立转移链与标记重算）。
	if (Battle.Strike.CurrentTargetIndex + 1 < Battle.Strike.TargetItems.Num())
	{
		if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
		{
			return FinishAttackCards(Battle, OutError);
		}
		const FHeroKillPlayerState* AttackerPlayer = Battle.FindPlayer(Attacker);
		if (!bContinueAfterActorDeath && (AttackerPlayer == nullptr || !AttackerPlayer->bAlive))
		{
			Battle.TrickSkipNotes.Add(FString::Printf(
				TEXT("攻击发起者 %d 已阵亡，中止后续目标项索引 %d（修订版 B76）"),
				Attacker,
				Battle.Strike.CurrentTargetIndex + 1));
			return FinishAttackCards(Battle, OutError);
		}
		for (int32 NextIdx = Battle.Strike.CurrentTargetIndex + 1; NextIdx < Battle.Strike.TargetItems.Num(); ++NextIdx)
		{
			const int32 NextSeat = Battle.Strike.TargetItems[NextIdx].TargetSeat;
			const FHeroKillPlayerState* NextPlayer = Battle.FindPlayer(NextSeat);
			if (NextPlayer == nullptr || !NextPlayer->bAlive)
			{
				Battle.TrickSkipNotes.Add(FString::Printf(TEXT("攻击目标项 %d（座位 %d）已死亡，跳过"), NextIdx, NextSeat));
				Battle.Strike.TargetItems[NextIdx].bResolved = true;
				continue;
			}
			Battle.Strike.CurrentTargetIndex = NextIdx;
			Battle.Strike.DefenderSeat = NextSeat;
			Battle.Strike.BaseDamage = Battle.Strike.TargetItems[NextIdx].BaseDamage;
			Battle.Strike.SourceModifier = 0;
			Battle.Strike.TargetModifier = 0;
			Battle.Strike.bFollowup = false;
			Battle.Strike.bWasDefended = false;
			Battle.Strike.bAwaitingDamage = false;
			Battle.Strike.bResolvingDamage = false;
			Battle.Strike.bReopenDefendOnChildReturn = false;
			Battle.Strike.PendingFollowupCardId.Reset();
			// 每项独立转移链：重置 VisitedTargetSeats 并重新计算目标标记。
			Battle.Strike.VisitedTargetSeats = { NextSeat };
			RecalculateTargetMarks(Battle, Battle.Strike);
			return Battle.TrySuspendForDecision(
				NextSeat,
				EHeroKillRequestKind::StrikeDefend,
				Battle.Strike.EventId,
				{ TEXT("Defend"), TEXT("Pass") },
				OutError);
		}
		return FinishAttackCards(Battle, OutError);
	}

	return FinishAttackCards(Battle, OutError);
}

bool FHeroKillStrikePlay::ContinueAfterResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	const int32 DefenderSeat = Battle.Strike.DefenderSeat;
	if (Response.ChosenAction == TEXT("Pass"))
	{
		// 先结算伤害前的增伤技能。队列挂起时由技能续体返回本入口继续伤害。
		Battle.Strike.bAwaitingDamage = true;
		const uint64 PrevSkillTriggerEventId = Battle.SkillTrigger.bActive ? Battle.SkillTrigger.EventId : 0ULL;
		if (!FHeroKillSkillExecutor::TryTriggerTiming(
			Battle, TEXT("BeforeStrikeDamage"), true, DefenderSeat, {}, OutError))
		{
			return false;
		}
		const bool bNewSkillTriggerStarted = (Battle.SkillTrigger.bActive && Battle.SkillTrigger.EventId != PrevSkillTriggerEventId);
		return bNewSkillTriggerStarted || TryCompleteAfterDamage(Battle, OutError);
	}

	// 直接消费预检确认的使用分类，不再按 SourceInstanceId 效果二次重推。
	Battle.S28B.LastUsageMode = Response.UsageMode;
	Battle.S28B.LastStrikeRole = TEXT("Response");
	const TArray<int32> DefendCards = FHeroKillUnifiedResponse::GetBaseCards(Response);
	if (DefendCards.Num() == 0)
	{
		Battle.Strike.bAwaitingArmorJudge = true;
		FHeroKillJudgmentPredicate Pred;
		Pred.bMatchColor = true;
		Pred.Color = EHeroKillCardColor::Red;
		const int32 ArmorId = Battle.Zones.GetEquipmentCardInSlot(DefenderSeat, EHeroKillEquipmentSlot::Armor);
		const FHeroKillEntityCard* ArmorCard = Battle.Zones.FindEntityCard(ArmorId);
		const FString SourceId = ArmorCard ? ArmorCard->CardId : TEXT("ARMOR");
		return FHeroKillJudgment::TryBeginInteractive(
			Battle,
			DefenderSeat,
			EHeroKillJudgmentSourceKind::Armor,
			SourceId,
			Response.SourceInstanceId,
			Pred,
			{ DefenderSeat },
			{},
			EHeroKillCardSuit::None,
			false,
			0ULL,
			Battle.Strike.EventId,
			OutError);
	}

	// Defend：先为防御子事件检预算并压栈，再移防御牌入结算区与弃牌堆，最后收尾进攻底牌。
	if (!Battle.TryPushChildEvent(OutError))
	{
		return false;
	}
	const uint64 ChildEventId = Battle.EventStack.Last().EventId;
	for (const int32 DefendCardId : DefendCards)
	{
		const FHeroKillEntityCard* DefendCard = Battle.Zones.FindEntityCard(DefendCardId);
		if (DefendCard == nullptr)
		{
			OutError = TEXT("防御底牌不存在");
			return false;
		}
		if (!MoveOne(
			Battle,
			DefendCardId,
			DefendCard->Location,
			FHeroKillCardLocation::MakeSettlement(ChildEventId),
			ChildEventId,
			TEXT("Defend"),
			OutError))
		{
			return false;
		}
		if (!MoveOne(
			Battle,
			DefendCardId,
			FHeroKillCardLocation::MakeSettlement(ChildEventId),
			FHeroKillCardLocation::MakeDiscardPile(),
			ChildEventId,
			TEXT("DefendFinish"),
			OutError))
		{
			return false;
		}
	}
	if (!Battle.TryPopChildEvent(OutError))
	{
		return false;
	}
	Battle.Strike.DefendPaidCount += 1;
	if (Battle.Strike.DefendPaidCount < Battle.Strike.RequiredDefendCount)
	{
		Battle.Strike.TargetMarks.bArmorJudgeConsumedThisOpportunity = false;
		return Battle.TrySuspendForDecision(
			DefenderSeat,
			EHeroKillRequestKind::StrikeDefend,
			Battle.Strike.EventId,
			{ TEXT("Defend"), TEXT("Pass") },
			OutError);
	}
	Battle.Strike.bWasDefended = true;
	const uint64 PrevSkillTriggerEventId = Battle.SkillTrigger.bActive ? Battle.SkillTrigger.EventId : 0ULL;
	if (!FHeroKillSkillExecutor::TryTriggerTiming(
		Battle, TEXT("AfterStrikeDefended"), true, DefenderSeat, {}, OutError))
	{
		return false;
	}
	const bool bNewSkillTriggerStarted = (Battle.SkillTrigger.bActive && Battle.SkillTrigger.EventId != PrevSkillTriggerEventId);
	return bNewSkillTriggerStarted || TryCompleteAfterDamage(Battle, OutError);
}
