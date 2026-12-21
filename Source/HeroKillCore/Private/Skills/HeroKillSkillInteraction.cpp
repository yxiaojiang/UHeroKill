// 版权与工程归属：HeroKill
// 职责：实现暗拼点封存揭示、攻心猜花色暂驻结算区、舍身直接分配，以及同级自选顺序提交。
// 依赖：HeroKillSkillInteraction.h、HeroKillBattle.h。
// 生命周期边界：非法提交在预检阶段拒绝；提交后失败走故障封口。

#include "Skills/HeroKillSkillInteraction.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Skills/HeroKillEffectiveSuit.h"
#include "Skills/HeroKillSkillExecutor.h"

namespace HeroKillSkillInteractionInternal
{
	bool HasHandler(const FHeroKillSkillDefinition& Def, const TCHAR* HandlerId)
	{
		for (const FHeroKillEffectSpec& Effect : Def.Effects)
		{
			if (Effect.HandlerId == HandlerId)
			{
				return true;
			}
		}
		return false;
	}

	int32 RankValue(const FHeroKillEntityCard& Card)
	{
		int32 Rank = 0;
		return Card.Rank.TryGetValue(Rank) ? Rank : 0;
	}
}

bool FHeroKillSkillInteraction::IsInteractionSkill(const FHeroKillSkillDefinition& Def)
{
	using namespace HeroKillSkillInteractionInternal;
	return HasHandler(Def, TEXT("EFF_PINDIAN"))
		|| HasHandler(Def, TEXT("EFF_GONGXIN"))
		|| HasHandler(Def, TEXT("EFF_SHESHEN"));
}

bool FHeroKillSkillInteraction::TryCommit(
	FHeroKillBattle& Battle,
	const FHeroKillSkillInstance& Instance,
	const FHeroKillSkillDefinition& Def,
	int32 TargetSeat,
	FString& OutError)
{
	using namespace HeroKillSkillInteractionInternal;
	if (!Battle.EnsureCanAct(Instance.OwnerSeat, EHeroKillTurnPhase::Play, TEXT("主动交互技"), OutError))
	{
		return false;
	}
	const FHeroKillPlayerState* Target = Battle.FindPlayer(TargetSeat);
	if (Target == nullptr || !Target->bAlive || TargetSeat == Instance.OwnerSeat)
	{
		OutError = TEXT("交互目标不存在、已死亡或为自身");
		return false;
	}
	if (HasHandler(Def, TEXT("EFF_PINDIAN"))
		&& (Battle.GetZones().GetHandCards(Instance.OwnerSeat).Num() <= 0
			|| Battle.GetZones().GetHandCards(TargetSeat).Num() <= 0))
	{
		OutError = TEXT("拼点双方都必须有手牌");
		return false;
	}
	if (HasHandler(Def, TEXT("EFF_GONGXIN"))
		&& (Battle.GetZones().GetHandCards(Instance.OwnerSeat).Num() <= 0
			|| Battle.GetZones().GetHandCards(TargetSeat).Num() <= 0))
	{
		OutError = TEXT("攻心发动者与目标都必须有手牌");
		return false;
	}

	Battle.BeginRootOperation(FString::Printf(TEXT("Interaction(Seat=%d,Def=%s,Target=%d)"), Instance.OwnerSeat, *Def.SkillId, TargetSeat));
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}
	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::Interaction;
	Battle.EventStack.Add(Frame);
	Battle.ActiveSkillIntent = FHeroKillActiveSkillIntent();

	Battle.S28B.Interaction.Reset();
	Battle.S28B.Interaction.bActive = true;
	Battle.S28B.Interaction.EventId = EventId;
	Battle.S28B.Interaction.ActorSeat = Instance.OwnerSeat;
	Battle.S28B.Interaction.TargetSeat = TargetSeat;
	Battle.S28B.Interaction.SkillDefId = Def.SkillId;
	Battle.S28B.Interaction.SkillInstanceId = Instance.StableInstanceId;

	if (HasHandler(Def, TEXT("EFF_PINDIAN")))
	{
		return Battle.TrySuspendForDecision(
			Instance.OwnerSeat,
			EHeroKillRequestKind::PindianSeal,
			EventId,
			{ TEXT("Seal"), TEXT("Pass") },
			OutError);
	}

	if (HasHandler(Def, TEXT("EFF_GONGXIN")))
	{
		const int32 FrozenId = Battle.GetZones().GetHandCards(TargetSeat)[0];
		FHeroKillCardMoveBatchRequest Freeze;
		Freeze.BatchEventId = EventId;
		Freeze.ReasonTag = TEXT("GongxinFreeze");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = FrozenId;
		Item.FromLocation = FHeroKillCardLocation::MakeHand(TargetSeat);
		Item.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		Freeze.Items.Add(Item);
		const FHeroKillCardMoveResult Frozen = Battle.MoveCardsWithEquipment(Freeze);
		if (!Frozen.bSuccess)
		{
			OutError = Frozen.ErrorReason;
			return false;
		}
		Battle.S28B.Interaction.RevealedCardId = FrozenId;
		return Battle.TrySuspendForDecision(
			Instance.OwnerSeat,
			EHeroKillRequestKind::GongxinGuess,
			EventId,
			{ TEXT("Guess") },
			OutError);
	}

	if (HasHandler(Def, TEXT("EFF_SHESHEN")))
	{
		OutError = TEXT("舍身由掉血窗口触发，不能在出牌阶段直接提交");
		return false;
	}

	OutError = TEXT("未知交互技能");
	return false;
}

bool FHeroKillSkillInteraction::TryBeginSheshen(FHeroKillBattle& Battle, int32 ActorSeat, int32 LostHp, FString& OutError)
{
	if (LostHp <= 0)
	{
		OutError = TEXT("舍身掉血点数必须为正");
		return false;
	}
	const FHeroKillPlayerState* Actor = Battle.FindPlayer(ActorSeat);
	if (Actor == nullptr || !Actor->bAlive)
	{
		OutError = TEXT("舍身发动者已死亡或不存在");
		return false;
	}

	Battle.BeginRootOperation(FString::Printf(TEXT("Sheshen(Seat=%d,Lost=%d)"), ActorSeat, LostHp));
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}
	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.FrameKind = EHeroKillEventFrameKind::Interaction;
	Battle.EventStack.Add(Frame);

	Battle.S28B.Interaction.Reset();
	Battle.S28B.Interaction.bActive = true;
	Battle.S28B.Interaction.EventId = EventId;
	Battle.S28B.Interaction.ActorSeat = ActorSeat;
	Battle.S28B.Interaction.LostHp = LostHp;
	Battle.S28B.LastVitalityKind = TEXT("HpLoss");

	const int32 DrawCount = LostHp * 2;
	const FHeroKillDrawResult Drawn = Battle.Zones.DrawCardsToSettlement(
		ActorSeat, DrawCount, Battle.Rng, EventId, EventId);
	if (!Drawn.bSuccess)
	{
		OutError = Drawn.ErrorReason;
		return false;
	}
	Battle.S28B.Interaction.DrawnCardIds = Drawn.DrawnEntityIds;
	if (Drawn.DrawnEntityIds.Num() == 0)
	{
		Battle.S28B.Interaction.Reset();
		if (Battle.EventStack.Num() > 0)
		{
			Battle.EventStack.Pop();
		}
		Battle.EndRootOperation();
		OutError.Reset();
		return true;
	}
	return Battle.TrySuspendForDecision(
		ActorSeat,
		EHeroKillRequestKind::SheshenAssign,
		EventId,
		{ TEXT("Assign") },
		OutError);
}

bool FHeroKillSkillInteraction::ContinueAfterPindian(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	FHeroKillInteractionContinuation& Interaction = Battle.S28B.Interaction;
	if (!Interaction.bActive || Interaction.EventId == 0ULL)
	{
		OutError = TEXT("没有进行中的拼点");
		return false;
	}
	if (Response.ChosenAction == TEXT("Pass"))
	{
		Interaction.Reset();
		if (Battle.EventStack.Num() > 0)
		{
			Battle.EventStack.Pop();
		}
		Battle.EndRootOperation();
		OutError.Reset();
		return true;
	}

	const TArray<int32> Bases = Response.BaseEntityCardIds.Num() > 0
		? Response.BaseEntityCardIds
		: (Response.EntityCardId != 0 ? TArray<int32>{ Response.EntityCardId } : TArray<int32>());
	if (Bases.Num() != 1)
	{
		OutError = TEXT("拼点必须封存恰好一张手牌");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(Bases[0]);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Response.ResponderSeat))
	{
		OutError = TEXT("拼点封存牌不在响应者手牌中");
		return false;
	}

	if (Response.ResponderSeat == Interaction.ActorSeat)
	{
		Interaction.ActorSealedCardId = Bases[0];
		Interaction.bActorSealed = true;
		return Battle.TrySuspendForDecision(
			Interaction.TargetSeat,
			EHeroKillRequestKind::PindianSeal,
			Interaction.EventId,
			{ TEXT("Seal") },
			OutError);
	}

	Interaction.TargetSealedCardId = Bases[0];
	Interaction.bTargetSealed = true;
	Interaction.bPindianRevealed = true;

	FHeroKillCardMoveBatchRequest Move;
	Move.BatchEventId = Interaction.EventId;
	Move.ReasonTag = TEXT("PindianReveal");
	for (const int32 CardId : { Interaction.ActorSealedCardId, Interaction.TargetSealedCardId })
	{
		const FHeroKillEntityCard* Sealed = Battle.Zones.FindEntityCard(CardId);
		if (Sealed == nullptr)
		{
			OutError = TEXT("拼点封存牌已离开手牌");
			return false;
		}
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = Sealed->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeSettlement(Interaction.EventId);
		Move.Items.Add(Item);
	}
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Move);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}

	const FHeroKillEntityCard* ActorCard = Battle.Zones.FindEntityCard(Interaction.ActorSealedCardId);
	const FHeroKillEntityCard* TargetCard = Battle.Zones.FindEntityCard(Interaction.TargetSealedCardId);
	const int32 ActorRank = ActorCard ? HeroKillSkillInteractionInternal::RankValue(*ActorCard) : 0;
	const int32 TargetRank = TargetCard ? HeroKillSkillInteractionInternal::RankValue(*TargetCard) : 0;
	Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
	(void)ActorRank;
	(void)TargetRank;

	FHeroKillCardMoveBatchRequest Discard;
	Discard.BatchEventId = Interaction.EventId;
	Discard.ReasonTag = TEXT("PindianFinish");
	for (const int32 CardId : { Interaction.ActorSealedCardId, Interaction.TargetSealedCardId })
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = FHeroKillCardLocation::MakeSettlement(Interaction.EventId);
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		Discard.Items.Add(Item);
	}
	const FHeroKillCardMoveResult Discarded = Battle.MoveCardsWithEquipment(Discard);
	if (!Discarded.bSuccess)
	{
		OutError = Discarded.ErrorReason;
		return false;
	}

	Battle.S28B.LastRevealedPindianCardIds = { Interaction.ActorSealedCardId, Interaction.TargetSealedCardId };
	Interaction.Reset();
	if (Battle.EventStack.Num() > 0)
	{
		Battle.EventStack.Pop();
	}
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}

bool FHeroKillSkillInteraction::ContinueAfterGongxin(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	FHeroKillInteractionContinuation& Interaction = Battle.S28B.Interaction;
	if (!Interaction.bActive)
	{
		OutError = TEXT("没有进行中的攻心");
		return false;
	}
	if (Response.GuessedSuit == EHeroKillCardSuit::None)
	{
		OutError = TEXT("攻心必须提交具体花色猜测");
		return false;
	}
	const int32 DrawnId = Interaction.RevealedCardId;
	const FHeroKillEntityCard* FrozenCard = Battle.Zones.FindEntityCard(DrawnId);
	if (FrozenCard == nullptr || FrozenCard->Location != FHeroKillCardLocation::MakeSettlement(Interaction.EventId))
	{
		OutError = TEXT("攻心冻结牌已离开结算区");
		return false;
	}
	Interaction.GuessedSuit = Response.GuessedSuit;
	Interaction.bGuessSubmitted = true;

	const EHeroKillCardSuit Actual = FHeroKillEffectiveSuit::ResolveSuit(Battle, Interaction.TargetSeat, *FrozenCard);
	if (Actual != Interaction.GuessedSuit)
	{
		FHeroKillDamageRequest Damage;
		Damage.SourceSeat = Interaction.ActorSeat;
		Damage.TargetSeat = Interaction.TargetSeat;
		Damage.BaseDamage = 1;
		Battle.S28B.LastVitalityKind = TEXT("Damage");
		Battle.S28B.bLastDamageFromAttackStrike = false;
		Interaction.bWaitingGongxinReturn = true;
		if (!FHeroKillDamagePlay::Apply(Battle, Damage, OutError))
		{
			return false;
		}
		if (Battle.Dying.bActive || Battle.GetOpenRequest() != nullptr)
		{
			OutError.Reset();
			return true;
		}
	}
	return ResumeGongxinAfterDamage(Battle, OutError);
}

bool FHeroKillSkillInteraction::ResumeGongxinAfterDamage(FHeroKillBattle& Battle, FString& OutError)
{
	FHeroKillInteractionContinuation& Interaction = Battle.S28B.Interaction;
	if (!Interaction.bActive || Interaction.RevealedCardId <= 0)
	{
		OutError = TEXT("没有待归还的攻心冻结牌");
		return false;
	}
	Interaction.bWaitingGongxinReturn = false;
	const int32 DrawnId = Interaction.RevealedCardId;
	const FHeroKillEntityCard* FrozenCard = Battle.Zones.FindEntityCard(DrawnId);
	if (FrozenCard == nullptr)
	{
		OutError = TEXT("攻心冻结牌不存在");
		return false;
	}
	if (FrozenCard->Location == FHeroKillCardLocation::MakeSettlement(Interaction.EventId))
	{
		const FHeroKillPlayerState* TargetNow = Battle.FindPlayer(Interaction.TargetSeat);
		FHeroKillCardMoveBatchRequest Return;
		Return.BatchEventId = Interaction.EventId;
		Return.ReasonTag = TEXT("GongxinReturn");
		FHeroKillCardMoveItem Back;
		Back.EntityCardId = DrawnId;
		Back.FromLocation = FrozenCard->Location;
		Back.ToLocation = (TargetNow != nullptr && TargetNow->bAlive)
			? FHeroKillCardLocation::MakeHand(Interaction.TargetSeat)
			: FHeroKillCardLocation::MakeHand(Interaction.ActorSeat);
		Return.Items.Add(Back);
		const FHeroKillCardMoveResult Returned = Battle.MoveCardsWithEquipment(Return);
		if (!Returned.bSuccess)
		{
			OutError = Returned.ErrorReason;
			return false;
		}
	}

	Interaction.Reset();
	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().FrameKind == EHeroKillEventFrameKind::Interaction)
	{
		Battle.EventStack.Pop();
	}
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}

bool FHeroKillSkillInteraction::ContinueAfterSheshen(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	FHeroKillInteractionContinuation& Interaction = Battle.S28B.Interaction;
	if (!Interaction.bActive)
	{
		OutError = TEXT("没有进行中的舍身分配");
		return false;
	}
	if (Response.ChosenTargetSeats.Num() != Interaction.DrawnCardIds.Num()
		&& Response.ChosenTargetSeat < 0)
	{
		OutError = TEXT("舍身必须为每张摸牌指定合法存活目标");
		return false;
	}

	TArray<int32> Targets = Response.ChosenTargetSeats;
	if (Targets.Num() == 0 && Response.ChosenTargetSeat >= 0)
	{
		Targets.Init(Response.ChosenTargetSeat, Interaction.DrawnCardIds.Num());
	}
	if (Targets.Num() != Interaction.DrawnCardIds.Num())
	{
		OutError = TEXT("舍身分配目标数与摸牌数不一致");
		return false;
	}

	if (Interaction.DrawnCardIds.Num() == 0)
	{
		Interaction.Reset();
		if (Battle.EventStack.Num() > 0)
		{
			Battle.EventStack.Pop();
		}
		OutError.Reset();
		return true;
	}

	FHeroKillCardMoveBatchRequest Assign;
	Assign.BatchEventId = Interaction.EventId;
	Assign.ReasonTag = TEXT("SheshenAssign");
	for (int32 Index = 0; Index < Interaction.DrawnCardIds.Num(); ++Index)
	{
		const FHeroKillPlayerState* Target = Battle.FindPlayer(Targets[Index]);
		if (Target == nullptr || !Target->bAlive)
		{
			OutError = TEXT("舍身分配目标非法或已死亡");
			return false;
		}
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = Interaction.DrawnCardIds[Index];
		Item.FromLocation = FHeroKillCardLocation::MakeSettlement(Interaction.EventId);
		Item.ToLocation = FHeroKillCardLocation::MakeHand(Targets[Index]);
		Assign.Items.Add(Item);
	}
	const FHeroKillCardMoveResult Assigned = Battle.MoveCardsWithEquipment(Assign);
	if (!Assigned.bSuccess)
	{
		OutError = Assigned.ErrorReason;
		return false;
	}

	Interaction.Reset();
	if (Battle.EventStack.Num() > 0)
	{
		Battle.EventStack.Pop();
	}
	OutError.Reset();
	return true;
}

bool FHeroKillSkillInteraction::ContinueAfterSkillOrder(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	if (!Battle.S28B.bWaitingSkillOrder)
	{
		OutError = TEXT("没有等待自选顺序的技能窗口");
		return false;
	}
	const int32 Begin = Battle.S28B.SkillOrderBeginIndex;
	const int32 End = Battle.S28B.SkillOrderEndIndex;
	TArray<FHeroKillSkillTrigger> Ordered = Battle.SkillTrigger.Queue.GetOrdered();
	if (Response.OrderedSkillInstanceIds.Num() != (End - Begin))
	{
		OutError = TEXT("自选顺序必须覆盖本次全部同级可选技能");
		return false;
	}
	TSet<uint64> Expected;
	for (int32 Index = Begin; Index < End; ++Index)
	{
		Expected.Add(Ordered[Index].StableInstanceId);
	}
	TArray<FHeroKillSkillTrigger> Reordered;
	for (const uint64 Id : Response.OrderedSkillInstanceIds)
	{
		if (!Expected.Contains(Id))
		{
			OutError = TEXT("自选顺序包含不属于本次窗口的技能实例");
			return false;
		}
		Expected.Remove(Id);
		for (const FHeroKillSkillTrigger& Trigger : Ordered)
		{
			if (Trigger.StableInstanceId == Id)
			{
				Reordered.Add(Trigger);
				break;
			}
		}
	}
	if (Expected.Num() != 0)
	{
		OutError = TEXT("自选顺序遗漏了本次窗口中的技能");
		return false;
	}
	for (int32 Index = 0; Index < Reordered.Num(); ++Index)
	{
		Ordered[Begin + Index] = Reordered[Index];
	}
	Battle.SkillTrigger.Queue.ReplaceOrdered(Ordered);
	Battle.S28B.bWaitingSkillOrder = false;
	Battle.S28B.bSkillOrderResolved = true;
	Battle.S28B.ResolvedSkillOrderGroups.AddUnique(FHeroKillS28BBattleState::MakeSkillOrderGroupKey(
		Battle.S28B.SkillOrderEventId, Battle.S28B.SkillOrderOwnerSeat, Battle.S28B.SkillOrderPriority));
	OutError.Reset();
	return FHeroKillSkillExecutor::AdvanceTriggerQueue(Battle, OutError);
}

void FHeroKillSkillInteraction::TriggerNativeMiaojiBeforeTrick(FHeroKillBattle& Battle, int32 Seat, uint64 EventId)
{
	Battle.S28B.bLastMiaojiTriggered = false;
	Battle.S28B.LastMiaojiDrawCount = 0;
	Battle.S28B.LastMiaojiSeat = -1;
	for (const FHeroKillSkillInstance& MiaojiInst : Battle.SkillRegistry.GetAllInstances())
	{
		if (MiaojiInst.OwnerSeat != Seat || !Battle.SkillRegistry.IsInstanceAnchoredAndEnabled(Battle, MiaojiInst))
		{
			continue;
		}
		const FHeroKillSkillDefinition* MiaojiDef = Battle.FindSkillDefinition(MiaojiInst.DefId);
		if (MiaojiDef == nullptr)
		{
			continue;
		}
		bool bMiaoji = false;
		for (const FHeroKillEffectSpec& Effect : MiaojiDef->Effects)
		{
			if (Effect.HandlerId == TEXT("EFF_MIAOJI_NATIVE"))
			{
				bMiaoji = true;
				break;
			}
		}
		if (!bMiaoji)
		{
			continue;
		}
		FString DrawError;
		if (Battle.DrawCardsForS28B(Seat, 1, EventId, DrawError))
		{
			Battle.S28B.bLastMiaojiTriggered = true;
			Battle.S28B.LastMiaojiDrawCount += 1;
			Battle.S28B.LastMiaojiSeat = Seat;
		}
	}
}

void FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(
	FHeroKillBattle& Battle,
	int32 Seat,
	const FHeroKillCardDefinition& EffectiveDef,
	EHeroKillUsageMode UsageMode,
	uint64 EventId)
{
	const bool bNonDelayedTrick = EffectiveDef.Category == EHeroKillCardCategory::Trick
		&& EffectiveDef.SubCategory != TEXT("Delayed");
	const bool bEligibleSource = UsageMode == EHeroKillUsageMode::Native
		|| UsageMode == EHeroKillUsageMode::Imitate
		|| UsageMode == EHeroKillUsageMode::Respond;
	if (!bNonDelayedTrick || !bEligibleSource)
	{
		Battle.S28B.bLastMiaojiTriggered = false;
		Battle.S28B.LastMiaojiDrawCount = 0;
		Battle.S28B.LastMiaojiSeat = -1;
		return;
	}
	TriggerNativeMiaojiBeforeTrick(Battle, Seat, EventId);
}

void FHeroKillSkillInteraction::RecordSettledActivePlay(
	FHeroKillBattle& Battle,
	int32 Seat,
	const FString& CardId,
	bool bEquipment)
{
	Battle.S28B.LastActivePlayCardId = CardId;
	Battle.S28B.LastActivePlaySeat = Seat;
	Battle.S28B.bLastActivePlayWasEquipment = bEquipment;
	Battle.S28B.LastActivePlayRoundCount = Battle.RoundCount;
}
