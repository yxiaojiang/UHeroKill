// 版权与工程归属：HeroKill
// 职责：实现延时牌的放入、后入先判、一次结算、离区清理绑定与部分提交后的内部故障封口。
// 依赖：HeroKillDelayedPlay.h、HeroKillBattle.h、判定翻牌与摸牌入口。
// 生命周期边界：NoJudgmentCard 也要弃置延时牌并清理绑定；弃置后摸牌失败时走统一内部故障封口。

#include "Effects/HeroKillDelayedPlay.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillZoneEffects.h"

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
	if (Binding.DrawOnSuccess < 0)
	{
		OutError = TEXT("延时牌判定生效摸牌数不能为负数");
		return false;
	}
	// 在分配事件号和移动实体牌之前，严格按实际判定规则预检谓词，避免非法延时牌落入判定区卡住目标回合。
	if (!FHeroKillJudgment::ValidatePredicate(Binding.Predicate, OutError))
	{
		return false;
	}

	// 记录根操作（保留完整判定谓词与效果参数）并先检事件预算、分配 EventId，再移动延时牌进入目标判定区。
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
	const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		Battle.MarkInternalFault(OutError);
		return false;
	}

	// 防御性清理同实体旧绑定，再写入新绑定，避免同 ID 回收再贴命中历史绑定。
	Battle.CleanupDelayedBinding(Binding.EntityCardId);
	Battle.DelayedBindings.Add(Binding);
	Battle.bRoundProgress = true;
	Battle.RecordCommittedInput(CommandTag, true);
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}

bool FHeroKillDelayedPlay::BeginJudgmentPhase(FHeroKillBattle& Battle, FString& OutError)
{
	// 新的判定阶段才允许这些牌再结算。同一次阶段里的重复调用不能清标记。
	Battle.SettledDelayedIds.Reset();
	// 外层判定推进持有完整根操作周期，防止子流程 TryFlip 提前清零 OperationEventCount。
	const FString CommandTag = FString::Printf(TEXT("AdvancePhase(Seat=%d,Start->Judgment)"), Battle.ActiveSeat);
	Battle.BeginRootOperation(CommandTag);
	const bool bOk = TryResolveJudgmentPhase(Battle, OutError);
	// 正常完成或未进入故障/超限时结束根操作；预算超限或内部故障时 EndRootOperation 自动保留诊断上下文。
	Battle.EndRootOperation();
	return bOk;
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
		// 复制绑定值后再继续，避免后续清理 DelayedBindings 时指针悬空。
		const FHeroKillDelayedBinding BindingCopy = *BindingPtr;

		FHeroKillJudgmentResult Flip;
		if (!FHeroKillJudgment::TryFlip(Battle, BindingCopy.Predicate, Flip, OutError))
		{
			// 若阶段内先前已提交操作、随后遇到非预算超限的不可恢复内部错误，按 §2.5 统一内部故障封口。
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
		const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			Battle.MarkInternalFault(OutError);
			return false;
		}

		// 延时牌弃置离区：立即记入本轮进展并清理绑定，防止同实体回收再贴命中旧绑定。
		bPhaseMutated = true;
		Battle.bRoundProgress = true;
		Battle.CleanupDelayedBinding(CardId);
		Battle.SettledDelayedIds.Add(CardId);

		if (Flip.Status == EHeroKillJudgmentStatus::NoJudgmentCard)
		{
			// 没有翻牌结果可用。跳过乐思或摸牌，不能把无牌记成判定失败。
			continue;
		}
		if (Flip.Status == EHeroKillJudgmentStatus::Success && BindingCopy.DrawOnSuccess > 0)
		{
			if (Battle.FaultInjection == EHeroKillFaultInjectionPoint::DelayedAfterDiscardBeforeDraw)
			{
				// 仅用于 19A 故障注入测试：模拟延时判定已完成翻牌与弃置延时牌后、摸牌步骤失败。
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
				// 翻牌和弃置延时牌均已提交，后续摸牌失败必须走统一内部故障封口，杜绝残态继续推进。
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
