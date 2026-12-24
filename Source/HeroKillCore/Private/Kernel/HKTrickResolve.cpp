// 版权与工程归属：HeroKill
// 职责：处理锦囊逐项结算及应答，依赖战斗内核帧与牌区，随锦囊帧结清。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

EHKStepOutcome FHKBattleFlowKernel::StepTrickFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FTrickContext* Ctx = TrickPool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepTrickFrame"), TEXT("锦囊帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}

	if (FrameStack[FrameIdx].bHasChildResult)
	{
		const int32 ChildVal = FrameStack[FrameIdx].ChildNumericValue;
		FrameStack[FrameIdx].bHasChildResult = false;
		if (Ctx->bWaitingNullify)
		{
			Ctx->bWaitingNullify = false;
			Ctx->bCurrentTargetNegated = (ChildVal != 0);
			if (Ctx->bCurrentTargetNegated)
			{
				++Ctx->CurrentTargetIdx;
			}
			else
			{
				FrameStack[FrameIdx].Step = 1U;
			}
		}
		else if (Ctx->bWaitingSubFrame)
		{
			Ctx->bWaitingSubFrame = false;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
		}
	}

	while (Ctx->CurrentTargetIdx < Ctx->ResolvedTargets.Num())
	{
		if (!IsSeatAlive(Ctx->Input.ActorSeat))
		{
			ExecutionLog.Add(FString::Printf(TEXT("TrickStoppedByActorDeathB76:Actor=%d:Remaining=%d"),
				Ctx->Input.ActorSeat, Ctx->ResolvedTargets.Num() - Ctx->CurrentTargetIdx));
			break;
		}
		const int32 TargetSeat = Ctx->ResolvedTargets[Ctx->CurrentTargetIdx];
		if (!IsSeatAlive(TargetSeat))
		{
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			continue;
		}

		if (FrameStack[FrameIdx].Step == 0U)
		{
			if (Ctx->bDerivedCanBeNullified)
			{
				const int32 ActorSeatVal = Ctx->Input.ActorSeat;
				const FString TargetCardVal = Ctx->ResolvedEffectiveCardId;
				const TArray<FString> AllowedNullifyVal = Ctx->Input.AllowedNullifyCardIds;
				Ctx->bWaitingNullify = true;

				int32 NIdx = INDEX_NONE;
				uint32 NGen = 0U;
				FNullifyContext& NCtx = NullifyPool.Acquire(NIdx, NGen);
				NCtx.OriginActorSeat = ActorSeatVal;
				NCtx.TargetSeat = TargetSeat;
				NCtx.TargetCardId = TargetCardVal;
				NCtx.AllowedNullifyCardIds = AllowedNullifyVal;
				uint64 NEv = 0ULL;
				FString Err;
				if (!PushFrame(EHKFlowFrameKind::NullifyChain, FrameEventId, NIdx, NGen, true, NEv, Err))
				{
					return EHKStepOutcome::Faulted;
				}
				return EHKStepOutcome::PushedChild;
			}
			FrameStack[FrameIdx].Step = 1U;
		}

		if (Ctx->Input.Kind == EHKTrickKind::NormalDraw)
		{
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			FHKDrawWriteInput DIn;
			DIn.BattleId = BattleId; DIn.RootEventId = CurrentRootEventId; DIn.ParentEventId = FrameEventId; DIn.EventId = NextEventId++;
			DIn.BusinessBatchId = NextBatchId++; DIn.CommitSeq = NextCommitSeq++;
			DIn.ActorSeat = Ctx->Input.ActorSeat; DIn.BeneficiarySeat = TargetSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
			DIn.RequestedCount = Ctx->DerivedAmount;
			DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = Ctx->ResolvedEffectiveCardId;
			FHKCardMoveWriteResult Res;
			FString Err;
			if (!CommitDrawCards(MoveTemp(DIn), true, Res, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = TrickPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			continue;
		}

		if (Ctx->Input.Kind == EHKTrickKind::NormalDamage)
		{
			Ctx->bWaitingSubFrame = true;
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Ctx->Input.ActorSeat; Dmg.TargetSeat = TargetSeat;
			Dmg.Category = EHKDamageCategory::GroupTrick;
			Dmg.BaseAmount = Ctx->DerivedAmount;
			Dmg.BackingCardIds = Ctx->Input.BackingCardIds;
			Dmg.ParentEventId = FrameEventId;
			uint64 DmgEv = 0ULL; FString Err;
			if (!BeginDamageInternal(Dmg, true, DmgEv, Err)) return EHKStepOutcome::Faulted;
			return EHKStepOutcome::PushedChild;
		}

		if (Ctx->Input.Kind == EHKTrickKind::NormalDiscardOrSteal)
		{
			const int32 ActorSeatVal = Ctx->Input.ActorSeat;
			const int32 DerivedAmtVal = Ctx->DerivedAmount;
			const bool bStealVal = Ctx->bDerivedStealToActor;
			Ctx->bWaitingSubFrame = true;

			int32 SDIdx = INDEX_NONE;
			uint32 SDGen = 0U;
			FSeqDiscardContext& SD = SeqDiscardPool.Acquire(SDIdx, SDGen);
			SD.ActorSeat = ActorSeatVal;
			SD.TargetSeat = TargetSeat;
			SD.MaxCount = DerivedAmtVal;
			SD.bStealToActor = bStealVal;
			uint64 SDEv = 0ULL;
			FString Err;
			if (!PushFrame(EHKFlowFrameKind::SequentialDiscard, FrameEventId, SDIdx, SDGen, true, SDEv, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			return EHKStepOutcome::PushedChild;
		}

		if (Ctx->Input.Kind == EHKTrickKind::PeachGarden)
		{
			const int32 DerivedAmtVal = Ctx->DerivedAmount;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			int32 Actual = 0; FString IgnoredErr;
			ExecuteRecoverHpInCurrentRoot(TargetSeat, DerivedAmtVal, TEXT("PeachGarden"), FrameEventId, Actual, IgnoredErr);
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = TrickPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			continue;
		}

		if (Ctx->Input.Kind == EHKTrickKind::Duel)
		{
			if (Ctx->DuelTurnSeat == INDEX_NONE)
			{
				Ctx->DuelTurnSeat = TargetSeat;
				Ctx->DuelOtherSeat = Ctx->Input.ActorSeat;
				Ctx->DuelRequiredSlash = FMath::Max(1, Ctx->Input.Amount);
				Ctx->DuelProvidedSlash = 0;
			}
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, Ctx->DuelTurnSeat, EHKFlowRequestKind::DuelResponseSlash, true, TEXT("DuelSlash"), {});
			return EHKStepOutcome::WaitingInput;
		}

		if (Ctx->Input.Kind == EHKTrickKind::Collateral)
		{
			Ctx->CollateralTargetSeat = TargetSeat;
			Ctx->CollateralVictimSeat = Ctx->Input.CollateralVictimSeat;
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::CollateralStrikeOrYield, true, TEXT("CollateralChoice"), {});
			return EHKStepOutcome::WaitingInput;
		}

		if (Ctx->Input.Kind == EHKTrickKind::GroupSavage || Ctx->Input.Kind == EHKTrickKind::GroupArrows)
		{
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::GroupTrickRespond, true,
				Ctx->Input.Kind == EHKTrickKind::GroupSavage ? TEXT("SavageRespondSlash") : TEXT("ArrowsRespondDodge"), {});
			return EHKStepOutcome::WaitingInput;
		}

		if (Ctx->Input.Kind == EHKTrickKind::Harvest)
		{
			if (Ctx->HarvestPoolCardIds.Num() == 0)
			{
				++Ctx->CurrentTargetIdx;
				FrameStack[FrameIdx].Step = 0U;
				continue;
			}
			TArray<FHKRequestOption> Opts;
			for (int32 CId : Ctx->HarvestPoolCardIds)
			{
				FHKRequestOption Opt;
				Opt.OpaqueToken = NextOpaqueToken++;
				Opt.bPublicCard = true;
				Opt.PublicEntityCardId = CId;
				Opt.PublicLabel = FString::Printf(TEXT("HarvestCard=%d"), CId);
				Opts.Add(Opt);
			}
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::HarvestPickCard, false, TEXT("HarvestPick"), MoveTemp(Opts));
			return EHKStepOutcome::WaitingInput;
		}

		++Ctx->CurrentTargetIdx;
		FrameStack[FrameIdx].Step = 0U;
	}

	ActiveHarvestPool.Reset();
	if (!FrameStack[FrameIdx].bExitCleaned)
	{
		FrameStack[FrameIdx].bExitCleaned = true;
		const int32 ActorSeatVal = Ctx->Input.ActorSeat;
		FString IgnoredErr;
		if (!RecycleSettlementCardsForEvent(FrameEventId, ActorSeatVal, IgnoredErr, true))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
	}
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleTrickDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("锦囊帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FTrickContext* Ctx = TrickPool.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("锦囊帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::DuelResponseSlash)
	{
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			const int32 Loser = Ctx->DuelTurnSeat;
			const int32 Winner = Ctx->DuelOtherSeat;
			Ctx->DuelTurnSeat = INDEX_NONE;
			Ctx->bWaitingSubFrame = true;

			FHKDamageInput Dmg;
			Dmg.SourceSeat = Winner; Dmg.TargetSeat = Loser;
			Dmg.Category = EHKDamageCategory::Duel;
			Dmg.BaseAmount = 1;
			Dmg.BackingCardIds = Ctx->Input.BackingCardIds;
			Dmg.ParentEventId = FrameEventId;
			uint64 DmgEv = 0ULL;
			return BeginDamageInternal(Dmg, true, DmgEv, OutError);
		}

		const FHeroKillEntityCard* Slash = Zones.FindEntityCard(Sub.ChosenEntityCardId);
		if (!Slash || Slash->Location.Zone != EHeroKillCardZone::Hand || Slash->Location.OwnerSeat != Sub.ResponderSeat)
		{
			OutError = TEXT("决斗响应杀不在应答席手牌中，保留原请求");
			return false;
		}
		if (!IsCardAuthorizedForRole(Sub.ResponderSeat, *Slash, EHKCardRole::Strike, Sub.bUseVirtualConvert ? Sub.ChosenActionKey : TEXT(""), Sub.bUseVirtualConvert))
		{
			OutError = TEXT("决斗响应必须交出合法杀牌，普通无关牌拒绝并保留原请求");
			return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		++Ctx->DuelProvidedSlash;
		if (Ctx->DuelProvidedSlash >= Ctx->DuelRequiredSlash)
		{
			Swap(Ctx->DuelTurnSeat, Ctx->DuelOtherSeat);
			Ctx->DuelProvidedSlash = 0;
			Ctx->DuelRequiredSlash = 1;
		}

		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::RespondCard; MoveIn.ReasonTag = TEXT("DuelSlash");
		FHKLogicalCardMeta SlashMeta;
		SlashMeta.LogicalCardId = MoveIn.EventId;
		SlashMeta.EffectiveCardId = TEXT("CARD_STRIKE");
		SlashMeta.OrderedBackingCardIds = { Slash->EntityCardId };
		MoveIn.LogicalCard = SlashMeta;
		FHeroKillCardMoveItem It; It.EntityCardId = Slash->EntityCardId; It.FromLocation = Slash->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveIn.BatchRequest.Items.Add(It);
		FHKCardMoveWriteResult Res;
		return CommitCardMove(MoveTemp(MoveIn), true, Res, OutError);
	}

	if (Sub.Kind == EHKFlowRequestKind::CollateralStrikeOrYield)
	{
		if (Sub.bAccept)
		{
			FHKStrikeActionInput StrikeIn;
			StrikeIn.AttackerSeat = Ctx->CollateralTargetSeat;
			StrikeIn.UsageKind = EHKStrikeUsageKind::CollateralEmbed;
			StrikeIn.TargetSeats = { Ctx->CollateralVictimSeat };
			StrikeIn.bIgnoreDistance = false;
			if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				const FHeroKillEntityCard* SCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
				if (!SCard || SCard->Location.Zone != EHeroKillCardZone::Hand || SCard->Location.OwnerSeat != Ctx->CollateralTargetSeat
					|| !IsCardAuthorizedForRole(Ctx->CollateralTargetSeat, *SCard, EHKCardRole::Strike, Sub.bUseVirtualConvert ? Sub.ChosenActionKey : TEXT(""), Sub.bUseVirtualConvert))
				{
					OutError = TEXT("借刀内嵌出杀必须交出合法手牌杀，保留原请求");
					return false;
				}
				StrikeIn.BackingCardIds = { Sub.ChosenEntityCardId };
				if (Sub.bUseVirtualConvert)
				{
					StrikeIn.SourceKey = Sub.ChosenActionKey;
				}
			}
			else
			{
				const FHKSeatCombatProfile Prof = GetProfile(Ctx->CollateralTargetSeat);
				if (!Prof.AuthorizedZeroBackingSources.Contains(TEXT("CollateralSlash")))
				{
					OutError = TEXT("借刀内嵌出杀未提供杀牌且无授权零底牌来源，保留原请求");
					return false;
				}
				StrikeIn.SourceKey = TEXT("CollateralSlash");
			}

			TSet<int32> Excl(StrikeIn.BackingCardIds);
			int32 EffRange = 1; bool bUnlim = false; int32 RemQ = 0;
			FHKPrecheckService::QueryAttackRangeAndStrikeQuota(Zones, EquipRulesByCardId, Ctx->CollateralTargetSeat, Excl, 1, 0, EffRange, bUnlim, RemQ);
			const int32 Dist = FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, EquipRulesByCardId, Ctx->CollateralTargetSeat, Ctx->CollateralVictimSeat, Excl);
			if (Dist == INDEX_NONE || Dist > EffRange)
			{
				OutError = TEXT("借刀内杀目标超出攻击范围，保留原请求");
				return false;
			}

			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Ctx->bWaitingSubFrame = true;
			uint64 StrikeEv = 0ULL;
			return BeginStrikeInternal(StrikeIn, true, StrikeEv, OutError);
		}

		const int32 CollTargetVal = Ctx->CollateralTargetSeat;
		const int32 ActorSeatVal = Ctx->Input.ActorSeat;
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		++Ctx->CurrentTargetIdx;
		FrameStack[FrameIdx].Step = 0U;

		for (int32 EquipId : Zones.GetAllEquipmentCards(CollTargetVal))
		{
			const FHeroKillEntityCard* Eq = Zones.FindEntityCard(EquipId);
			if (Eq && Eq->Location.EquipmentSlot == EHeroKillEquipmentSlot::Weapon)
			{
				FHKCardMoveWriteInput MoveIn;
				MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
				MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
				MoveIn.ActorSeat = ActorSeatVal; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
				MoveIn.Reason = EHKCardMoveReason::StealTake; MoveIn.ReasonTag = TEXT("CollateralTakeWeapon");
				FHeroKillCardMoveItem It; It.EntityCardId = EquipId; It.FromLocation = Eq->Location; It.ToLocation = FHeroKillCardLocation::MakeHand(ActorSeatVal);
				MoveIn.BatchRequest.Items.Add(It);
				FHKCardMoveWriteResult Res;
				if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError))
				{
					return false;
				}
				break;
			}
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::GroupTrickRespond)
	{
		if (Sub.bAccept)
		{
			const FHeroKillEntityCard* C = Zones.FindEntityCard(Sub.ChosenEntityCardId);
			if (!C || C->Location.Zone != EHeroKillCardZone::Hand || C->Location.OwnerSeat != Sub.ResponderSeat)
			{
				OutError = TEXT("群攻响应牌不在应答席手牌中，保留原请求");
				return false;
			}
			const EHKCardRole RequiredRole = (Ctx->Input.Kind == EHKTrickKind::GroupSavage) ? EHKCardRole::Strike : EHKCardRole::Dodge;
			if (!IsCardAuthorizedForRole(Sub.ResponderSeat, *C, RequiredRole, Sub.bUseVirtualConvert ? Sub.ChosenActionKey : TEXT(""), Sub.bUseVirtualConvert))
			{
				OutError = TEXT("群攻响应牌种不匹配（烽火须出杀、万箭须出闪），保留原请求");
				return false;
			}
			const bool bIsSavage = (Ctx->Input.Kind == EHKTrickKind::GroupSavage);
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;

			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::RespondCard; MoveIn.ReasonTag = TEXT("GroupTrickRespond");
			FHKLogicalCardMeta RespMeta;
			RespMeta.LogicalCardId = MoveIn.EventId;
			RespMeta.EffectiveCardId = bIsSavage ? TEXT("CARD_STRIKE") : TEXT("CARD_DODGE");
			RespMeta.OrderedBackingCardIds = { C->EntityCardId };
			MoveIn.LogicalCard = RespMeta;
			FHeroKillCardMoveItem It; It.EntityCardId = C->EntityCardId; It.FromLocation = C->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			MoveIn.BatchRequest.Items.Add(It);
			FHKCardMoveWriteResult Res;
			return CommitCardMove(MoveTemp(MoveIn), true, Res, OutError);
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->bWaitingSubFrame = true;
		FHKDamageInput Dmg;
		Dmg.SourceSeat = Ctx->Input.ActorSeat; Dmg.TargetSeat = Sub.ResponderSeat;
		Dmg.Category = EHKDamageCategory::GroupTrick;
		Dmg.BaseAmount = FMath::Max(1, Ctx->Input.Amount);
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
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->HarvestPoolCardIds.Remove(Sub.ChosenEntityCardId);
		ActiveHarvestPool = Ctx->HarvestPoolCardIds;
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
