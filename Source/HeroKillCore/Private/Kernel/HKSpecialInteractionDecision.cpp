// 版权与工程归属：HeroKill
// 职责：实现暗拼点、攻心猜花色与舍身直接分配的决策提交处理（HandleSpecialInterDecision）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::HandleSpecialInterDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("特殊交互帧索引无效"); return false; }
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FSpecialInterContext* Ctx = Pools.SpecialInter.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("特殊交互帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::PindianSubmitCard)
	{
		const FHeroKillEntityCard* C = Zones.FindEntityCard(Sub.ChosenEntityCardId);
		if (!Sub.bAccept || !C || C->Location.Zone != EHeroKillCardZone::Hand || C->Location.OwnerSeat != Sub.ResponderSeat)
		{
			OutError = TEXT("拼点封存牌不在应答席手牌中");
			return false;
		}
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		if (Sub.ResponderSeat == Ctx->Input.ActorSeat)
		{
			Ctx->ActorSealedCardId = C->EntityCardId;
			Ctx->bActorSubmitted = true;
		}
		else
		{
			Ctx->TargetSealedCardId = C->EntityCardId;
			Ctx->bTargetSubmitted = true;
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::GongxinGuessSuit)
	{
		if (!Sub.bAccept || !FHeroKillCardAttributeRules::IsConcreteSuit(Sub.ChosenSuit))
		{
			OutError = TEXT("攻心猜花色必须选择合法花色，保留原请求");
			return false;
		}
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->GongxinGuessedSuit = Sub.ChosenSuit;
		Ctx->bGongxinGuessed = true;
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::DirectAssignSelect)
	{
		if (!Sub.bAccept)
		{
			OutError = TEXT("直接分配选择禁止放弃，必须提交合法分配目标，保留原请求");
			return false;
		}
		TArray<int32> Targets = Sub.ChosenTargetSeats;
		if (Targets.IsEmpty() && Sub.ChosenTargetSeat != INDEX_NONE && Ctx->PendingDrawnIds.Num() == 1)
		{
			Targets.Add(Sub.ChosenTargetSeat);
		}
		if (Targets.Num() != Ctx->PendingDrawnIds.Num())
		{
			OutError = FString::Printf(TEXT("直接分配目标数量不符（需要 %d，实际 %d），保留原请求"), Ctx->PendingDrawnIds.Num(), Targets.Num());
			return false;
		}
		for (int32 RecvSeat : Targets)
		{
			if (!IsSeatAlive(RecvSeat))
			{
				OutError = FString::Printf(TEXT("直接分配包含越界或已阵亡目标席 %d，保留原请求"), RecvSeat);
				return false;
			}
		}
		for (int32 CardId : Ctx->PendingDrawnIds)
		{
			const FHeroKillEntityCard* C = Zones.FindEntityCard(CardId);
			if (!C || C->Location.Zone != EHeroKillCardZone::Settlement)
			{
				OutError = TEXT("直接分配暂存牌不在结算区，保留原请求");
				return false;
			}
		}
		Ctx->ChosenAssignTargets = MoveTemp(Targets);
		Ctx->bDirectAssignChosen = true;
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		return true;
	}

	OutError = TEXT("特殊交互帧未识别的请求种类");
	return false;
}
