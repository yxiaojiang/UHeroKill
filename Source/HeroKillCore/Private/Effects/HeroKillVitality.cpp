// 版权与工程归属：HeroKill
// 职责：实现普通用药的正式闭环（统一行动闸门、预算分配、单次消费底牌、体力回复与根事件收尾）及内部回复校验。
// 依赖：HeroKillVitality.h、HeroKillBattle.h。
// 生命周期边界：预检失败零变更；已移牌后若后续步骤失败立即内部故障封口；严格拒绝死人回复。

#include "Effects/HeroKillVitality.h"

#include "Battle/HeroKillBattle.h"
#include "Skills/HeroKillSkillInteraction.h"

bool FHeroKillVitality::TryUseRecoverCard(
	FHeroKillBattle& Battle,
	int32 Seat,
	int32 EntityCardId,
	int32 Amount,
	FString& OutError)
{
	// 第一步：统一顶层行动闸门（校验未故障、未终局、无挂起请求、栈空、座位匹配、行动方存活与出牌阶段）。
	if (!Battle.EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("使用回复牌"), OutError))
	{
		return false;
	}
	if (Amount <= 0)
	{
		OutError = TEXT("回复量必须为正数");
		return false;
	}
	const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
	if (Player == nullptr || !Player->bAlive)
	{
		OutError = TEXT("使用者座位不存在或已死亡");
		return false;
	}
	if (Player->CurrentHp >= Player->MaxHp)
	{
		OutError = TEXT("体力已满，不能使用回复牌");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(EntityCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Seat))
	{
		OutError = TEXT("回复牌不在当前行动方手牌中");
		return false;
	}

	// 在分配事件与移牌前，必须确认该实体牌具有本局已启用的回复牌定义（含 EFF_HEAL_HP）。
	// 即使对局以空 CardsById 兼容开局，正式用药也必须明确拒绝空定义表、查不到定义、已禁用定义或非回复牌。
	if (Battle.GetCardDefinitions().Num() == 0)
	{
		OutError = TEXT("本局未载入卡牌定义表，无法验证回复牌");
		return false;
	}
	const FHeroKillCardDefinition* Def = Battle.FindCardDefinition(Card->CardId);
	if (Def == nullptr)
	{
		OutError = FString::Printf(TEXT("本局卡牌定义表中找不到卡牌 %s 的定义"), *Card->CardId);
		return false;
	}
	if (!Def->bEnabled)
	{
		OutError = FString::Printf(TEXT("卡牌定义 %s 已禁用，不能作为回复牌使用"), *Card->CardId);
		return false;
	}
	const bool bHasHealEffect = Def->Effects.ContainsByPredicate([](const FHeroKillEffectSpec& Effect)
	{
		return Effect.HandlerId == TEXT("EFF_HEAL_HP");
	});
	if (!bHasHealEffect)
	{
		OutError = TEXT("选中的手牌不具备回复效果，不是合法的回复牌");
		return false;
	}

	// 第二步：记录根操作并在移牌和改血前先检查事件预算并分配 EventId。
	const FString CommandTag = FString::Printf(TEXT("RecoverPlay(Seat=%d,Card=%d,Amount=%d)"), Seat, EntityCardId, Amount);
	Battle.BeginRootOperation(CommandTag);
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}

	// 第三步：压入根事件帧，把回复牌从手牌移入本事件结算区。
	FHeroKillCardMoveBatchRequest ToSettlementReq;
	ToSettlementReq.BatchEventId = EventId;
	ToSettlementReq.ReasonTag = TEXT("RecoverPlay");
	FHeroKillCardMoveItem ToSettlementItem;
	ToSettlementItem.EntityCardId = EntityCardId;
	ToSettlementItem.FromLocation = FHeroKillCardLocation::MakeHand(Seat);
	ToSettlementItem.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
	ToSettlementItem.InsertPosition = EHeroKillZoneInsertPosition::Back;
	ToSettlementReq.Items.Add(ToSettlementItem);
	const FHeroKillCardMoveResult MovedToSettlement = Battle.MoveCardsWithEquipment(ToSettlementReq);
	if (!MovedToSettlement.bSuccess)
	{
		OutError = MovedToSettlement.ErrorReason;
		Battle.MarkInternalFault(OutError);
		return false;
	}

	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.ParentEventId = 0ULL;
	Battle.EventStack.Add(Frame);

	// 第四步：执行体力回复并截断至上限。
	const int32 NextHp = FMath::Min(Player->MaxHp, Player->CurrentHp + Amount);
	if (!Battle.ApplyRecoverHp(Seat, NextHp, OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	// 第五步：将仍在本事件结算区的底牌移入弃牌堆（共用同一 EventId，不重复扣预算），弹出根帧并收尾。
	const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(EventId);
	for (const int32 CardId : StillThere)
	{
		FHeroKillCardMoveBatchRequest ToDiscardReq;
		ToDiscardReq.BatchEventId = EventId;
		ToDiscardReq.ReasonTag = TEXT("RecoverFinish");
		FHeroKillCardMoveItem ToDiscardItem;
		ToDiscardItem.EntityCardId = CardId;
		ToDiscardItem.FromLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		ToDiscardItem.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		ToDiscardItem.InsertPosition = EHeroKillZoneInsertPosition::Back;
		ToDiscardReq.Items.Add(ToDiscardItem);
		const FHeroKillCardMoveResult MovedToDiscard = Battle.MoveCardsWithEquipment(ToDiscardReq);
		if (!MovedToDiscard.bSuccess)
		{
			OutError = MovedToDiscard.ErrorReason;
			Battle.MarkInternalFault(OutError);
			return false;
		}
	}

	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}
	Battle.bRoundProgress = true;
	Battle.RecordCommittedInput(CommandTag, true);
	FHeroKillSkillInteraction::RecordSettledActivePlay(Battle, Seat, Def->CardId, false);
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}

bool FHeroKillVitality::TryRecover(FHeroKillBattle& Battle, int32 Seat, int32 Amount, FString& OutError)
{
	if (Battle.IsInternalFaulted())
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障状态，拒绝回复：%s"), *Battle.GetInternalFaultReason());
		return false;
	}
	if (Battle.GetMatchOutcome() != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，拒绝回复");
		return false;
	}
	if (Amount <= 0)
	{
		OutError = TEXT("回复量必须为正数");
		return false;
	}
	const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
	if (Player == nullptr)
	{
		OutError = TEXT("座位不存在");
		return false;
	}
	if (!Player->bAlive)
	{
		// 严禁对已死亡角色执行体力回复，杜绝死人复活。
		OutError = TEXT("已死亡角色不能回复体力");
		return false;
	}
	if (Player->CurrentHp >= Player->MaxHp)
	{
		// 满血不能再吃纯回复。调用方也可以用这次失败表示卡牌条件拦截。
		OutError = TEXT("体力已满，不能使用回复");
		return false;
	}
	const int32 NextHp = FMath::Min(Player->MaxHp, Player->CurrentHp + Amount);
	return Battle.ApplyRecoverHp(Seat, NextHp, OutError);
}
