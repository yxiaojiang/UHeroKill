// 版权与工程归属：HeroKill
// 职责：实现基础杀牌的正式开打、实时距离校验、跨挂起预算扣减与受控防御续体。
// 依赖：HeroKillBattle.h、HeroKillStrikePlay.h、HeroKillDamagePlay.h、HeroKillEquipmentPlay.h。
// 生命周期边界：预检失败零变更；已提交响应后的内部失败由调用方统一走故障封口。

#include "Effects/HeroKillStrikePlay.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Skills/HeroKillSkillAuras.h"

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
	const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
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
	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}
	Battle.Strike.Reset();
	return true;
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

bool FHeroKillStrikePlay::TryCompleteAfterDamage(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.Strike.bActive)
	{
		return true;
	}
	return FinishAttackCards(Battle, OutError);
}

bool FHeroKillStrikePlay::ContinueAfterResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	const int32 DefenderSeat = Battle.Strike.DefenderSeat;
	if (Response.ChosenAction == TEXT("Pass"))
	{
		// 放弃防御走同一条伤害流水线，救援名单由局内 CardsById 统一生成。
		FHeroKillDamageRequest Damage;
		Damage.SourceSeat = Battle.Strike.AttackerSeat;
		Damage.TargetSeat = DefenderSeat;
		Damage.BaseDamage = Battle.Strike.BaseDamage;
		Damage.SourceModifier = Battle.Strike.SourceModifier;
		Damage.TargetModifier = Battle.Strike.TargetModifier;
		if (!FHeroKillDamagePlay::Apply(Battle, Damage, OutError))
		{
			return false;
		}
		if (Battle.IsDying() || Battle.SkillTrigger.bActive)
		{
			return true;
		}
		return FinishAttackCards(Battle, OutError);
	}

	// Defend：先为防御子事件检预算并压栈，再移防御牌入结算区与弃牌堆，最后收尾进攻底牌。
	if (!Battle.TryPushChildEvent(OutError))
	{
		return false;
	}
	const uint64 ChildEventId = Battle.EventStack.Last().EventId;
	if (!MoveOne(
		Battle,
		Response.EntityCardId,
		FHeroKillCardLocation::MakeHand(DefenderSeat),
		FHeroKillCardLocation::MakeSettlement(ChildEventId),
		ChildEventId,
		TEXT("Defend"),
		OutError))
	{
		return false;
	}
	if (!MoveOne(
		Battle,
		Response.EntityCardId,
		FHeroKillCardLocation::MakeSettlement(ChildEventId),
		FHeroKillCardLocation::MakeDiscardPile(),
		ChildEventId,
		TEXT("DefendFinish"),
		OutError))
	{
		return false;
	}
	if (!Battle.TryPopChildEvent(OutError))
	{
		return false;
	}
	return FinishAttackCards(Battle, OutError);
}
