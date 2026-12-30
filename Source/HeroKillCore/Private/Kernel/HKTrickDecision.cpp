// 版权与工程归属：HeroKill
// 职责：实现锦囊帧决策输入校验与原子提交 HandleTrickDecision（决斗响应杀、借刀出杀/交武器、群攻响应与五谷选牌）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::HandleTrickDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("锦囊帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FTrickContext* Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("锦囊帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::DuelResponseSlash)
	{
		if (!Sub.bAccept)
		{
			RequestState.ResetOpen();
			Ctx->bWaitingDecision = false;
			FrameStack[FrameIdx].Step = 2U;
			return true;
		}

		TArray<const FHeroKillEntityCard*> BackingCards;
		uint64 MatchedDuelAuthId = 0ULL;
		if (!TryCollectAuthorizedResponseBackingCards(
			Sub.ResponderSeat, Sub, EHKCardRole::Strike, EHKSourceAuthPurpose::StrikeResponse,
			TEXT("CARD_STRIKE"), false, BackingCards, MatchedDuelAuthId, OutError))
		{
			return false;
		}

		// 先构建并预演移牌与预算，确认移牌原子成功后再扣授权、清问并推进决斗计数（防失败半提交）。
		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId;
		MoveIn.BusinessBatchId = NextBatchId; MoveIn.CommitSeq = NextCommitSeq;
		MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::RespondCard; MoveIn.ReasonTag = TEXT("DuelSlash");
		FHKLogicalCardMeta SlashMeta;
		SlashMeta.LogicalCardId = MoveIn.EventId;
		SlashMeta.EffectiveCardId = TEXT("CARD_STRIKE");
		SlashMeta.SourceKey = Sub.ChosenActionKey;
		SlashMeta.bIsConversion = Sub.bUseVirtualConvert || (BackingCards.Num() > 1);
		for (const FHeroKillEntityCard* BCard : BackingCards)
		{
			SlashMeta.OrderedBackingCardIds.Add(BCard->EntityCardId);
			FHeroKillCardMoveItem It; It.EntityCardId = BCard->EntityCardId; It.FromLocation = BCard->Location; It.ToLocation = FHeroKillCardLocation::MakeSettlement(MoveIn.EventId);
			MoveIn.BatchRequest.Items.Add(It);
		}
		MoveIn.LogicalCard = SlashMeta;
		bool bDuelWinNeeded = false;
		if (!PreviewCardMoveNeedsWindow(MoveIn, true, bDuelWinNeeded, OutError))
		{
			return false;
		}
		if (bDuelWinNeeded && !TryReserveBudgetSlots(1, TEXT("DuelSlashWindow"), OutError))
		{
			return false;
		}
		MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++;
		MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.LogicalCard->LogicalCardId = MoveIn.EventId;

		FHKCardMoveWriteResult Res;
		if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError, bDuelWinNeeded))
		{
			return false;
		}
		ConsumeSourceAuthorization(MatchedDuelAuthId);
		RequestState.ResetOpen();
		Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
		if (!Ctx) return false;
		Ctx->bWaitingDecision = false;
		++Ctx->DuelProvidedSlash;
		if (Ctx->DuelProvidedSlash >= Ctx->DuelRequiredSlash)
		{
			++Ctx->DuelRound;
			Swap(Ctx->DuelTurnSeat, Ctx->DuelOtherSeat);
			Ctx->DuelProvidedSlash = 0;
			Ctx->DuelRequiredSlash = ComputeDuelRequiredSlash(Ctx->DuelOtherSeat);
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::CollateralStrikeOrYield)
	{
		if (Sub.bAccept)
		{
			if (!IsCollateralStillValid(*Ctx)) return FinishCollateral(*Ctx, FrameIdx, false, OutError);
			if (GetProfile(Ctx->CollateralTargetSeat).bStrikeForbidden ||
				!IsInAttackRange(Ctx->CollateralTargetSeat, Ctx->CollateralVictimSeat, {}))
			{
				return FinishCollateral(*Ctx, FrameIdx, true, OutError);
			}
			FHKStrikeActionInput StrikeIn;
			StrikeIn.AttackerSeat = Ctx->CollateralTargetSeat;
			StrikeIn.UsageKind = EHKStrikeUsageKind::CollateralEmbed;
			StrikeIn.TargetSeats = { Ctx->CollateralVictimSeat };
			StrikeIn.bIgnoreDistance = false;
			const bool bHasBackingCards = (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId) || (Sub.ChosenEntityCardIds.Num() > 0);
			if (bHasBackingCards)
			{
				TArray<const FHeroKillEntityCard*> BackingCards;
				uint64 IgnMatchedAuth = 0ULL;
				if (!TryCollectAuthorizedResponseBackingCards(
					Ctx->CollateralTargetSeat, Sub, EHKCardRole::Strike, EHKSourceAuthPurpose::StrikeCollateral,
					TEXT("CARD_STRIKE"), true, BackingCards, IgnMatchedAuth, OutError, RequestState.OpenRequest.RequestSeq))
				{
					return false;
				}
				TSet<int32> SimExcluded;
				for (const FHeroKillEntityCard* BCard : BackingCards)
				{
					StrikeIn.BackingCardIds.Add(BCard->EntityCardId);
					SimExcluded.Add(BCard->EntityCardId);
				}
				if (!IsInAttackRange(Ctx->CollateralTargetSeat, Ctx->CollateralVictimSeat, SimExcluded))
				{
					OutError = TEXT("支付底牌后目标超出借刀攻击范围，保留原请求");
					return false;
				}
				if (Sub.bUseVirtualConvert)
				{
					StrikeIn.SourceKey = Sub.ChosenActionKey;
					StrikeIn.SourceInstanceId = Sub.ChosenSourceInstanceId;
					StrikeIn.SourceGeneration = Sub.ChosenSourceGeneration;
				}
			}
			else
			{
				const FString CollKey = Sub.ChosenActionKey.IsEmpty() ? TEXT("CollateralSlash") : Sub.ChosenActionKey;
				if (!ValidateSourceAuthorization(Ctx->CollateralTargetSeat, CollKey, Sub.ChosenSourceInstanceId, Sub.ChosenSourceGeneration,
					EHKSourceAuthPurpose::StrikeCollateral, EHKCardRole::Strike, TEXT("CARD_STRIKE"), true, RequestState.OpenRequest.RequestSeq))
				{
					OutError = TEXT("借刀内嵌出杀未提供杀牌且无授权零底牌来源，保留原请求");
					return false;
				}
				StrikeIn.SourceKey = CollKey;
				StrikeIn.SourceInstanceId = Sub.ChosenSourceInstanceId;
				StrikeIn.SourceGeneration = Sub.ChosenSourceGeneration;
			}

			uint64 StrikeEv = 0ULL;
			return BeginStrikeInternal(StrikeIn, true, StrikeEv, OutError, Ctx);
		}
		return FinishCollateral(*Ctx, FrameIdx, true, OutError);
	}

	if (Sub.Kind == EHKFlowRequestKind::GroupTrickRespond)
	{
		if (Sub.bAccept)
		{
			const bool bIsSavage = (Ctx->Input.Kind == EHKTrickKind::GroupSavage);
			const EHKCardRole RequiredRole = bIsSavage ? EHKCardRole::Strike : EHKCardRole::Dodge;
			const EHKSourceAuthPurpose GroupPurpose = bIsSavage ? EHKSourceAuthPurpose::StrikeResponse : EHKSourceAuthPurpose::DodgeResponse;
			const FString RequiredEffectiveCardId = bIsSavage ? TEXT("CARD_STRIKE") : TEXT("CARD_DODGE");
			TArray<const FHeroKillEntityCard*> BackingCards;
			uint64 MatchedGroupAuthId = 0ULL;
			if (!TryCollectAuthorizedResponseBackingCards(
				Sub.ResponderSeat, Sub, RequiredRole, GroupPurpose,
				RequiredEffectiveCardId, false, BackingCards, MatchedGroupAuthId, OutError))
			{
				return false;
			}

			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId;
			MoveIn.BusinessBatchId = NextBatchId; MoveIn.CommitSeq = NextCommitSeq;
			MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::RespondCard; MoveIn.ReasonTag = TEXT("GroupTrickRespond");
			FHKLogicalCardMeta RespMeta;
			RespMeta.LogicalCardId = MoveIn.EventId;
			RespMeta.EffectiveCardId = RequiredEffectiveCardId;
			RespMeta.SourceKey = Sub.ChosenActionKey;
			RespMeta.bIsConversion = Sub.bUseVirtualConvert || (BackingCards.Num() > 1);
			for (const FHeroKillEntityCard* BCard : BackingCards)
			{
				RespMeta.OrderedBackingCardIds.Add(BCard->EntityCardId);
				FHeroKillCardMoveItem It; It.EntityCardId = BCard->EntityCardId; It.FromLocation = BCard->Location; It.ToLocation = FHeroKillCardLocation::MakeSettlement(MoveIn.EventId);
				MoveIn.BatchRequest.Items.Add(It);
			}
			MoveIn.LogicalCard = RespMeta;
			bool bGrpWinNeeded = false;
			if (!PreviewCardMoveNeedsWindow(MoveIn, true, bGrpWinNeeded, OutError))
			{
				return false;
			}
			if (bGrpWinNeeded && !TryReserveBudgetSlots(1, TEXT("GroupRespondWindow"), OutError))
			{
				return false;
			}
			MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++;
			MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.LogicalCard->LogicalCardId = MoveIn.EventId;

			FHKCardMoveWriteResult Res;
			if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError, bGrpWinNeeded))
			{
				return false;
			}
			ConsumeSourceAuthorization(MatchedGroupAuthId);
			RequestState.ResetOpen();
			Ctx = Pools.Trick.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
			Ctx->bWaitingDecision = false;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			return true;
		}
		RequestState.ResetOpen();
		Ctx->bWaitingDecision = false;
		Ctx->bWaitingSubFrame = true;
		FHKDamageInput Dmg;
		Dmg.SourceSeat = Ctx->Input.ActorSeat; Dmg.TargetSeat = Sub.ResponderSeat;
		Dmg.Category = EHKDamageCategory::GroupTrick;
		Dmg.BaseAmount = FMath::Max(1, Ctx->DerivedAmount);
		Dmg.BackingCardIds = Ctx->Input.BackingCardIds;
		Dmg.ParentEventId = FrameEventId;
		uint64 DmgEv = 0ULL;
		return BeginDamageInternal(Dmg, true, DmgEv, OutError);
	}

	if (Sub.Kind == EHKFlowRequestKind::HarvestPickCard)
	{
		if (!Ctx->HarvestPoolCardIds.Contains(Sub.ChosenEntityCardId))
		{
			OutError = TEXT("五谷所选牌不在当前公开亮牌池中");
			return false;
		}
		RequestState.ResetOpen();
		Ctx->bWaitingDecision = false;
		Ctx->HarvestPoolCardIds.Remove(Sub.ChosenEntityCardId);
		++Ctx->CurrentTargetIdx;
		FrameStack[FrameIdx].Step = 0U;

		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::StealTake; MoveIn.ReasonTag = TEXT("HarvestPick");
		FHeroKillCardMoveItem It; It.EntityCardId = Sub.ChosenEntityCardId;
		It.FromLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
		It.ToLocation = FHeroKillCardLocation::MakeHand(Sub.ResponderSeat);
		MoveIn.BatchRequest.Items.Add(It);
		FHKCardMoveWriteResult Res;
		if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError)) return false;

		ExecutionLog.Add(FString::Printf(TEXT("HarvestPicked:Seat=%d:Card=%d"), Sub.ResponderSeat, Sub.ChosenEntityCardId));
		return true;
	}

	OutError = TEXT("锦囊帧未识别的请求种类");
	return false;
}
