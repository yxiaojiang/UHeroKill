// 版权与工程归属：HeroKill
// 职责：实现监听窗口帧步进（StepWindowFrame）与窗口决策提交处理（HandleWindowDecision）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

EHKStepOutcome FHKBattleFlowKernel::StepWindowFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FWindowContext* Ctx = Pools.Window.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepWindowFrame"), TEXT("监听窗帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		FrameStack[FrameIdx].bHasChildResult = false;
	}
	if (Ctx->bWaitingConfirm || Ctx->bWaitingOrder || Ctx->bWaitingLoadoutEffectTarget)
	{
		return EHKStepOutcome::WaitingInput;
	}
	// 监听摸牌与配装摸牌的 D04 恢复及回执消费必须排在 RunLoadoutEffects 与发布 S08 之前，防止提前结清技能。
	if (Ctx->PendingDraw.bActive)
	{
		FString DrawErr;
		if (!ContinueSuspendableDraw(Ctx->PendingDraw, false, DrawErr))
		{
			if (Outcome == EHKBattleOutcome::InProgress)
			{
				if (FWindowContext* FailWin = Pools.Window.Find(PoolIdx, PoolGen))
				{
					ReleasePendingDrawQuotaIfReserved(*FailWin);
					FailWin->bPendingDrawIsLoadout = false;
					FailWin->bPendingDrawCountOnSuccessOnly = false;
					FailWin->PendingDrawListenerCand = FHKCandidateEntry();
					FailWin->PendingDraw.Reset();
				}
			}
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		Ctx = Pools.Window.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	if (Ctx->PendingDraw.bHasReceipt)
	{
		FinalizeWindowPendingDraw(PoolIdx, PoolGen);
		Ctx = Pools.Window.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	if (Ctx->bPendingActiveLoadout && Ctx->SettlingSkill.IsEmpty() && Ctx->LockedLoadout.IsSet())
	{
		const auto& Skill = Ctx->LockedLoadout.GetValue();
		Ctx->SettlingSkill = Skill.Definition.SkillId;
		Ctx->SkillSourceId = Skill.SourceInstanceId;
		Ctx->SkillParticipants.ActorSeat = Skill.OwnerSeat;
		Ctx->SkillParticipants.AffectedSeat = Skill.TargetSeat;
		FString Error;
		if (!PublishSkillMoment(EHKAtomicMoment::S07, Skill.OwnerSeat, Skill.TargetSeat, Skill.SourceInstanceId,
			Ctx->SettlingSkill, FrameEventId, 1, Error)) return EHKStepOutcome::Faulted;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
	}
	// 配装技能的主动结算与未完成效果队列：子树结清后从原游标继续，绝不重掷或重复已提交的效果。
	if (Ctx->bPendingActiveLoadout || Ctx->RunningLoadoutSourceId != 0ULL)
	{
		const bool bStartActive = Ctx->bPendingActiveLoadout;
		Ctx->bPendingActiveLoadout = false;
		if (!(bStartActive ? ExecuteLockedLoadoutSkill(FrameEventId) : RunLoadoutEffects(FrameEventId)) || Outcome == EHKBattleOutcome::Faulted)
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		if (RequestState.OpenRequest.bOpen) return EHKStepOutcome::WaitingInput;
		Ctx = Pools.Window.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	// B74：技能选牌费用移牌子树结清后，复用统一锚点与额度重验函数核验来源在位/封锁/额度，再执行本体效果。
	if (Ctx->bPendingExecuteAfterCost)
	{
		Ctx->bPendingExecuteAfterCost = false;
		const FHKCandidateEntry Cand = Ctx->PendingCostCand;
		const FHKAtomicFactRecord FactCopy = Ctx->Projections[Ctx->ProjIdx];
		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
		const FHKEffectiveSkill* LockedPtr = (Ctx->LockedLoadout.IsSet() && Ctx->LockedLoadout->SourceInstanceId == Cand.SourceInstanceId)
			? &Ctx->LockedLoadout.GetValue() : nullptr;
		bool bTransient = false;
		FString InvalidReason;
		if (!Spec || !RevalidateListenerAnchorAndQuota(Cand, FactCopy, LockedPtr, false, bTransient, InvalidReason))
		{
			LogIsolatedCandidate(Cand, FactCopy, InvalidReason.IsEmpty() ? FString(TEXT("来源已不在位")) : InvalidReason);
			Ctx->LockedLoadout.Reset();
			Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
		}
		else
		{
			Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Completed);
			const FHKFlowListenerSpec SpecCopy = *Spec;
			if (!ExecuteWindowListenerAction(Cand, SpecCopy, FactCopy, FrameEventId) || Outcome == EHKBattleOutcome::Faulted)
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			if (RequestState.OpenRequest.bOpen) return EHKStepOutcome::WaitingInput;
			Ctx = Pools.Window.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
	}

	FHKAtomicFactRecord LiveFact;
	auto IsExecPred = [this, &LiveFact](const FHKCandidateEntry& Entry) -> bool
	{
		bool bTransient = false;
		FString IgnReason;
		return IsListenerCandidateCurrentlyExecutable(Entry, LiveFact, bTransient, IgnReason);
	};
	auto RecheckFn = [this, &LiveFact](const FHKCandidateEntry& Entry, bool& bOutTransient, FString& OutReason) -> bool
	{
		if (IsListenerCandidateCurrentlyExecutable(Entry, LiveFact, bOutTransient, OutReason))
		{
			return true;
		}
		if (!bOutTransient)
		{
			LogIsolatedCandidate(Entry, LiveFact, OutReason);
		}
		return false;
	};

	while (true)
	{
		if (!Ctx->SettlingSkill.IsEmpty())
		{
			const FString Skill = MoveTemp(Ctx->SettlingSkill);
			const bool bApplied = Ctx->bSkillApplied;
			Ctx->bSkillApplied = false;
			FString Error;
			if (!PublishSkillMoment(EHKAtomicMoment::S08, Ctx->SkillParticipants.ActorSeat,
				Ctx->SkillParticipants.AffectedSeat, Ctx->SkillSourceId, Skill, FrameEventId, bApplied, Error))
				return EHKStepOutcome::Faulted;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		}
		if (Ctx->ProjIdx >= Ctx->Projections.Num()) break;
		const FHKAtomicFactRecord FactCopy = Ctx->Projections[Ctx->ProjIdx];
		LiveFact = FactCopy;
		if (!Ctx->bSchedulerInit)
		{
			TArray<FHKCandidateEntry> Filtered;
			if (Ctx->bUseFrozenCandidates && Ctx->FrozenCandidatesByProj.IsValidIndex(Ctx->ProjIdx))
			{
				Filtered = Ctx->FrozenCandidatesByProj[Ctx->ProjIdx];
			}
			else
			{
				CollectFilteredCandidatesForFact(FactCopy, Filtered);
			}
			// 按当前窗口实际可执行候选集合计算有效专项依赖分层，防止缺席依赖把无关后席提级到早席之前。
			if (!SpecialDependencies.IsEmpty() && Filtered.Num() > 0)
			{
				TSet<FString> ActiveSkillIds;
				for (const FHKCandidateEntry& CandItem : Filtered)
				{
					ActiveSkillIds.Add(CandItem.SkillId);
				}
				TMap<FString, int32> EffectiveOrders;
				FString IgnDepErr;
				if (FHKWindowScheduler::ComputeEffectiveSpecialDependencyOrders(SpecialDependencies, ActiveSkillIds, EffectiveOrders, IgnDepErr))
				{
					for (FHKCandidateEntry& CandItem : Filtered)
					{
						CandItem.SpecialDepOrder = EffectiveOrders.FindRef(CandItem.SkillId);
					}
				}
			}
			Ctx->Scheduler.OpenWindow(FactCopy.FactId, TurnOwnerSeat, SeatCount, MoveTemp(Filtered));
			Ctx->bSchedulerInit = true;
		}

		int32 TieSeat = INDEX_NONE;
		TArray<FHKCandidateEntry> TieGroup;
		if (Ctx->Scheduler.NeedsOwnerOrderChoice(IsExecPred, TieSeat, TieGroup))
		{
			TArray<FHKRequestOption> Opts;
			Ctx->TokenToInstanceId.Reset();
			for (const FHKCandidateEntry& C : TieGroup)
			{
				const uint64 Tok = RequestState.NextOpaqueToken++;
				Ctx->TokenToInstanceId.Add(Tok, C.SourceInstanceId);
				FHKRequestOption Opt;
				Opt.OpaqueToken = Tok;
				Opt.OptionKey = C.SkillId;
				Opt.PublicLabel = C.SkillId;
				Opts.Add(Opt);
			}
			Ctx->bWaitingOrder = true;
			OpenFlowRequest(FrameEventId, TieSeat, EHKFlowRequestKind::WindowSkillOrder, false, TEXT("WindowOrderChoice"), MoveTemp(Opts));
			return EHKStepOutcome::WaitingInput;
		}

		FHKCandidateEntry NextCand;
		bool bWinClosed = false;
		if (!Ctx->Scheduler.TrySelectNextExecutable(RecheckFn, NextCand, bWinClosed))
		{
			++Ctx->ProjIdx;
			Ctx->bSchedulerInit = false;
			continue;
		}

		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(NextCand.SourceInstanceId);
		const FHKSourceInstance* NextInst = Registry.FindInstance(NextCand.SourceInstanceId);
		if (!Spec || !NextInst)
		{
			Ctx->Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::Invalidated);
			continue;
		}
		const int32 EffNextCost = GetEffectiveListenerCostCount(*Spec, *NextInst, FactCopy);
		// 带选牌费用的可选监听即使配置关闭确认，也必须强制进入支付确认流程，严禁绕过选牌费用。
		if ((Spec->bAskConfirm || EffNextCost > 0) && !NextCand.bMandatory)
		{
			Ctx->bWaitingConfirm = true;
			Ctx->WaitingCand = NextCand;
			Ctx->Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::WaitingConfirm);
			OpenFlowRequest(FrameEventId, NextCand.OwnerSeat, EHKFlowRequestKind::WindowSkillConfirm, true, Spec->Tag.IsEmpty() ? NextCand.SkillId : Spec->Tag, {});
			return EHKStepOutcome::WaitingInput;
		}
		Ctx->Scheduler.SetOpportunityStatus(NextCand.OpportunityKey, EHKOpportunityStatus::Completed);
		const FHKFlowListenerSpec SpecCopy = *Spec;
		if (!ExecuteWindowListenerAction(NextCand, SpecCopy, FactCopy, FrameEventId) || Outcome == EHKBattleOutcome::Faulted)
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
		if (RequestState.OpenRequest.bOpen) return EHKStepOutcome::WaitingInput;
		Ctx = Pools.Window.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleWindowDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("监听窗帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FWindowContext* Ctx = Pools.Window.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("监听窗帧池槽已失效"); return false; }

	if (Ctx->bWaitingLoadoutEffectTarget)
	{
		if (Sub.Kind != EHKFlowRequestKind::LoadoutEffectTargetSelect || !Sub.bAccept)
		{
			OutError = TEXT("配装技能已判定成功，必须选择合法效果目标，保留原请求");
			return false;
		}
		const int32 TargetSeat = Sub.ChosenTargetSeat;
		const FString TargetKey = FString::Printf(TEXT("Seat:%d"), TargetSeat);
		const bool bOffered = RequestState.OpenRequest.Options.ContainsByPredicate([&TargetKey](const FHKRequestOption& Option)
		{
			return Option.OptionKey == TargetKey;
		});
		const bool bAnyAliveOffered = RequestState.OpenRequest.Options.ContainsByPredicate([this](const FHKRequestOption& Option)
		{
			int32 SeatVal = INDEX_NONE;
			return Option.OptionKey.StartsWith(TEXT("Seat:"))
				&& LexTryParseString(SeatVal, *Option.OptionKey.Mid(5))
				&& IsSeatAlive(SeatVal);
		});
		if (bOffered && !IsSeatAlive(TargetSeat) && !bAnyAliveOffered)
		{
			// 全部原候选目标均已失效，结束本次效果，保留已提交的支付、抽样和计次。
			ExecutionLog.Add(FString::Printf(TEXT("LoadoutTargetLost:Skill=%s:Seat=%d"), *RequestState.OpenRequest.PromptKey, TargetSeat));
			RecordRequestMoment(EHKAtomicMoment::S11, RequestState.OpenRequest.SourceEventId, RequestState.OpenRequest.RequestSeq, RequestState.OpenRequest.ResponderSeat, RequestState.OpenFlowRequestKind, TEXT("Invalidated"));
			RequestState.OpenRequest.Reset();
			RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingLoadoutEffectTarget = false;
			FinishLoadoutEffects(*Ctx);
			return true;
		}
		const bool bTargetValid = bOffered && IsSeatAlive(TargetSeat)
			&& !(Ctx->PendingLoadoutTargetRule == TEXT("Self") && TargetSeat != Ctx->PendingLoadoutTargetChooserSeat)
			&& !(Ctx->PendingLoadoutTargetRule == TEXT("Other") && TargetSeat == Ctx->PendingLoadoutTargetChooserSeat);
		if (!bTargetValid)
		{
			OutError = TEXT("配装技能效果目标非法，保留原请求");
			return false;
		}
		for (FHKLoadoutEffectItem& Item : Ctx->LoadoutQueue)
		{
			Item.EffectSeat = TargetSeat;
		}
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingLoadoutEffectTarget = false;
		if (!RunLoadoutEffects(FrameEventId) || Outcome == EHKBattleOutcome::Faulted)
		{
			OutError = Diagnostic.Reason;
			return false;
		}
		return true;
	}
	if (Ctx->bWaitingOrder)
	{
		TArray<uint64> Ordered;
		if (Sub.OrderedTokens.Num() > 0)
		{
			if (Sub.OrderedInstanceIds.Num() > 0)
			{
				OutError = TEXT("选序请求禁止同时提供 OrderedTokens 与 OrderedInstanceIds 双重声明");
				return false;
			}
			for (uint64 Tok : Sub.OrderedTokens)
			{
				const uint64* Id = Ctx->TokenToInstanceId.Find(Tok);
				if (!Id)
				{
					OutError = TEXT("选序包含无效或过期令牌，保留原请求");
					return false;
				}
				Ordered.Add(*Id);
			}
		}
		else if (Sub.ChosenToken != 0ULL)
		{
			const uint64* Id = Ctx->TokenToInstanceId.Find(Sub.ChosenToken);
			if (!Id)
			{
				OutError = TEXT("所选令牌无效或已过期");
				return false;
			}
			Ordered.Add(*Id);
		}
		else
		{
			OutError = TEXT("同席同级自选序必须提供当前签发的令牌序列");
			return false;
		}
		const FHKAtomicFactRecord OrderFact = Ctx->Projections[Ctx->ProjIdx];
		auto IsExecPred = [this, &OrderFact](const FHKCandidateEntry& Entry) -> bool
		{
			bool bTransient = false;
			FString IgnReason;
			return IsListenerCandidateCurrentlyExecutable(Entry, OrderFact, bTransient, IgnReason);
		};
		if (!Ctx->Scheduler.TryApplyOwnerOrderChoice(Sub.ResponderSeat, Ordered, IsExecPred, OutError))
		{
			return false;
		}
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingOrder = false;
		return true;
	}
	if (Ctx->bWaitingConfirm)
	{
		const FHKCandidateEntry Cand = Ctx->WaitingCand;
		if (!Sub.bAccept)
		{
			if (Ctx->Projections.IsValidIndex(Ctx->ProjIdx))
			{
				RecordLoadoutConfirmOutcome(Cand, Ctx->Projections[Ctx->ProjIdx], FrameEventId, true, Sub.bCancelPayment);
			}
			RequestState.OpenRequest.Reset();
			RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingConfirm = false;
			if (Sub.bCancelPayment)
			{
				FString IgnoredErr;
				Ctx->Scheduler.TryCancelAfterEnteringPayment(Cand.OpportunityKey, Cand.bMandatory, Cand.OwnerSeat, IgnoredErr);
			}
			else
			{
				Ctx->Scheduler.MarkSingleItemDeclined(Cand.OpportunityKey);
			}
			return true;
		}
		const FHKAtomicFactRecord FactCopy = Ctx->Projections[Ctx->ProjIdx];
		bool bTransient = false;
		FString InvalidReason;
		if (!RevalidateListenerAnchorAndQuota(Cand, FactCopy, nullptr, false, bTransient, InvalidReason))
		{
			RecordLoadoutConfirmOutcome(Cand, FactCopy, FrameEventId, false, false);
			LogIsolatedCandidate(Cand, FactCopy, InvalidReason.IsEmpty() ? FString(TEXT("来源已不在位")) : InvalidReason);
			RecordRequestMoment(EHKAtomicMoment::S11, RequestState.OpenRequest.SourceEventId, RequestState.OpenRequest.RequestSeq, RequestState.OpenRequest.ResponderSeat, RequestState.OpenFlowRequestKind, TEXT("Invalidated"));
			RequestState.OpenRequest.Reset();
			RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingConfirm = false;
			Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
			return true;
		}
		const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
		const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
		FHKFlowListenerSpec SpecCopy = *Spec;
		if (SpecCopy.Action == EHKFlowListenerAction::ScheduleSkipSeatFullTurn)
		{
			if (!IsSeatAlive(Sub.ChosenTargetSeat))
			{
				OutError = TEXT("请选择存活席位，保留原请求");
				return false;
			}
			SpecCopy.IntParam = Sub.ChosenTargetSeat;
		}
		// 配装技能在确认这一刻锁定唯一有效定义：费用、阈值、修正流水与收益全部取自同一份结果，之后换槽不再改写。
		const bool bLoadoutSkill = SpecCopy.Action == EHKFlowListenerAction::LoadoutSkill;
		FHKEffectiveSkill LockedSkill;
		if (bLoadoutSkill)
		{
			FString SkipReason;
			if (!EvaluateLoadoutTrigger(*Inst, FactCopy, LockedSkill, SkipReason))
			{
				RecordLoadoutConfirmOutcome(Cand, FactCopy, FrameEventId, false, false);
				LogIsolatedListener(*Inst, FactCopy, SkipReason);
				RecordRequestMoment(EHKAtomicMoment::S11, RequestState.OpenRequest.SourceEventId, RequestState.OpenRequest.RequestSeq, RequestState.OpenRequest.ResponderSeat, RequestState.OpenFlowRequestKind, TEXT("Invalidated"));
				RequestState.OpenRequest.Reset();
				RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
				Ctx->bWaitingConfirm = false;
				Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Invalidated);
				return true;
			}
		}
		const int32 EffCostCount = bLoadoutSkill ? LockedSkill.GetTotalCostCount() : GetEffectiveListenerCostCount(SpecCopy, *Inst, FactCopy);
		const bool bAllowTestConfirm =
#if WITH_DEV_AUTOMATION_TESTS
			true;
#else
			false;
#endif
		if (!bLoadoutSkill && !IsSupportedListenerAction(SpecCopy.Action, bAllowTestConfirm, OutError))
		{
			return false;
		}
		if (EffCostCount > 0)
		{
			TArray<int32> CostIds;
			if (Sub.ChosenEntityCardIds.Num() > 0)
			{
				CostIds = Sub.ChosenEntityCardIds;
			}
			else if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				CostIds.Add(Sub.ChosenEntityCardId);
			}
			if (CostIds.Num() != EffCostCount)
			{
				OutError = FString::Printf(TEXT("技能发动费用张数不匹配（需 %d 张，实际 %d 张），保留原请求"), EffCostCount, CostIds.Num());
				return false;
			}
			if (bLoadoutSkill && !ValidateLoadoutCostCards(Sub.ResponderSeat, LockedSkill.Definition, CostIds, OutError))
			{
				return false;
			}
			// 写前完成全部张数、去重、归属与区域校验，通过后才递增事件/批次/提交序号，确保拒绝零副作用。
			TArray<FHeroKillCardMoveItem> CostItems;
			CostItems.Reserve(CostIds.Num());
			TSet<int32> SeenCostIds;
			for (int32 CostId : CostIds)
			{
				if (SeenCostIds.Contains(CostId))
				{
					OutError = TEXT("技能发动费用包含重复牌，保留原请求");
					return false;
				}
				SeenCostIds.Add(CostId);
				const FHeroKillEntityCard* CostCard = Zones.FindEntityCard(CostId);
				if (!CostCard || CostCard->Location.OwnerSeat != Sub.ResponderSeat
					|| (CostCard->Location.Zone != EHeroKillCardZone::Hand && CostCard->Location.Zone != EHeroKillCardZone::Equipment))
				{
					OutError = TEXT("技能发动费用必须为应答席本人手牌或装备牌，保留原请求");
					return false;
				}
				FHeroKillCardMoveItem CostItem;
				CostItem.EntityCardId = CostCard->EntityCardId;
				CostItem.FromLocation = CostCard->Location;
				CostItem.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				CostItems.Add(CostItem);
			}
			FHKCardMoveWriteInput CostIn;
			CostIn.BattleId = BattleId; CostIn.RootEventId = CurrentRootEventId; CostIn.ParentEventId = FrameEventId; CostIn.EventId = NextEventId++;
			CostIn.BusinessBatchId = NextBatchId++; CostIn.CommitSeq = NextCommitSeq++;
			CostIn.ActorSeat = Sub.ResponderSeat; CostIn.TurnOwnerSeat = TurnOwnerSeat;
			CostIn.Reason = EHKCardMoveReason::CostPayment; CostIn.ReasonTag = Cand.SkillId;
			CostIn.BatchRequest.Items = MoveTemp(CostItems);
			FHKCardMoveWriteResult CostRes;
			if (!CommitCardMove(MoveTemp(CostIn), true, CostRes, OutError))
			{
				return false;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return false;
			if (Outcome != EHKBattleOutcome::InProgress) return true;
			Ctx = Pools.Window.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
		}
		else if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId || Sub.ChosenEntityCardIds.Num() > 0)
		{
			OutError = TEXT("当前监听发动无需选牌费用，禁止附加费用牌，保留原请求");
			return false;
		}
		RequestState.OpenRequest.Reset();
		RequestState.OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingConfirm = false;
		if (bLoadoutSkill)
		{
			Ctx->LockedLoadout = MoveTemp(LockedSkill);
		}
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			Ctx->bPendingExecuteAfterCost = true;
			Ctx->PendingCostCand = Cand;
			return true;
		}
		Ctx->Scheduler.SetOpportunityStatus(Cand.OpportunityKey, EHKOpportunityStatus::Completed);
		if (!ExecuteWindowListenerAction(Cand, SpecCopy, FactCopy, FrameEventId) || Outcome == EHKBattleOutcome::Faulted)
		{
			OutError = Diagnostic.Reason;
			return false;
		}
		return true;
	}
	OutError = TEXT("监听窗未处于等待决策状态");
	return false;
}
