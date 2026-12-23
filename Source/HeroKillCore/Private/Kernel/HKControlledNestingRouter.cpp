// 版权与工程归属：HeroKill
// 职责：实现 FHKAtomicKernel 公开业务事实包提交、请求签发与唯一决策路由（含双点重验与支付令牌校验）及受限测试访问器。
// 依赖：HKControlledNestingKernel.h 与 UE Core。
// 生命周期边界：纯 C++ 路由与受限测试边界单元，归属 FHKAtomicKernel，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKControlledNestingKernel.h"

bool FHKAtomicKernel::SubmitBusinessFactPackage(const TArray<FHKAtomicFactRecord>& Projections, FString& OutError)
{
	OutError.Reset();
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || OpenRequest.bOpen || !FrameStack.IsEmpty())
	{
		OutError = TEXT("对局非运行态或存在未决请求/活动帧，拒绝提交业务事实包。");
		return false;
	}
	if (Projections.IsEmpty())
	{
		OutError = TEXT("业务事实包不能为空。");
		return false;
	}

	TArray<FHKAtomicFactRecord> FrozenList;
	FrozenList.Reserve(Projections.Num());
	TSet<uint64> IncomingIds;
	int32 ReplayCount = 0;
	for (const FHKAtomicFactRecord& Draft : Projections)
	{
		FHKAtomicFactRecord Frozen;
		if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, OutError))
		{
			return false;
		}
		if (Frozen.BattleId != BattleId || IncomingIds.Contains(Frozen.FactId))
		{
			OutError = TEXT("事实包局号错误或包含重复事实号。");
			return false;
		}
		IncomingIds.Add(Frozen.FactId);
		if (const FHKAtomicFactRecord* Previous = PublishedBusinessFacts.Find(Frozen.FactId))
		{
			if (!Previous->HasSamePayload(Frozen))
			{
				OutError = TEXT("事实号已提交，重投载荷不一致。");
				return false;
			}
			++ReplayCount;
		}
		else if (Frozen.FactId < NextFactId)
		{
			OutError = TEXT("事实号已被使用或早于本局分配游标。");
			return false;
		}
		FrozenList.Add(MoveTemp(Frozen));
	}

	if (ReplayCount == FrozenList.Num()) return true;
	if (ReplayCount != 0)
	{
		OutError = TEXT("重投事实包不得混入新事实。");
		return false;
	}
	uint64 WinId = 0ULL;
	if (!TryPushFactPackageWindow(0ULL, FrozenList, WinId, OutError, true))
	{
		return false;
	}
	for (FHKAtomicFactRecord& Fact : FrozenList)
	{
		NextFactId = FMath::Max(NextFactId, Fact.FactId + 1ULL);
		PublishedBusinessFacts.Add(Fact.FactId, MoveTemp(Fact));
	}
	Advance();
	return true;
}

bool FHKAtomicKernel::SubmitBusinessFact(const FHKAtomicFactRecord& Fact, FString& OutError)
{
	return SubmitBusinessFactPackage({ Fact }, OutError);
}


bool FHKAtomicKernel::TryPushFactPackageWindow(
	uint64 ParentEventId,
	TArray<FHKAtomicFactRecord> Projections,
	uint64& OutWindowEventId,
	FString& OutError,
	bool bSealFaultOnBudgetFailure)
{
	OutWindowEventId = 0ULL;
	OutError.Reset();
	if (Projections.IsEmpty())
	{
		OutError = TEXT("事实包为空。");
		return false;
	}
	if (!TryReserveBudget(1, OutError))
	{
		if (bSealFaultOnBudgetFailure)
		{
			SealFault(EHKFaultCode::BudgetExceeded, TEXT("TryPushFactPackageWindow"), OutError);
		}
		return false;
	}

	const uint64 CommitSeq = NextCommitSeq++;
	for (FHKAtomicFactRecord& Proj : Projections)
	{
		if (Proj.CommitSeq == 0ULL) Proj.CommitSeq = CommitSeq;
		if (Proj.FactId == 0ULL) Proj.FactId = NextFactId++;
	}

	// 同包首个子效果执行前一次性冻结全部投影候选（确保新注册来源不追认同包）
	TArray<TArray<FHKCandidateEntry>> FrozenCands;
	Registry.FreezePackageCandidates(Projections, SeatCount, FrozenCands);

	const int32 PoolIdx = WindowPool.AddDefaulted();
	WindowPool[PoolIdx].bActive = true;
	WindowPool[PoolIdx].Projections = MoveTemp(Projections);
	WindowPool[PoolIdx].FrozenCandidatesPerProjection = MoveTemp(FrozenCands);
	WindowPool[PoolIdx].CurrentProjectionIdx = 0;
	WindowPool[PoolIdx].bSchedulerInitialized = false;

	if (!TryPushFrame(EHKAtomicFrameKind::AtomicWindow, ParentEventId, PoolIdx, TurnOwnerSeat, true, OutWindowEventId, bSealFaultOnBudgetFailure))
	{
		WindowPool[PoolIdx].bActive = false;
		return false;
	}
	return true;
}

bool FHKAtomicKernel::TryPushControlledFactWindow(
	uint64 ParentEventId,
	int32 TestKind,
	int32 IntTag,
	const FHKFactParticipants& Participants,
	uint64& OutWindowEventId,
	FString& OutError,
	bool bSealFaultOnBudgetFailure)
{
	OutWindowEventId = 0ULL;
	OutError.Reset();
#if WITH_DEV_AUTOMATION_TESTS
	if (!bTestPrivilegeGranted)
	{
		OutError = TEXT("普通模式禁止发布受控测试事实。");
		return false;
	}
	// 先校验载荷与预算，再递增 CommitSeq/FactId，确保失败零序号消耗
	const uint64 PreviewRootId = FrameStack.IsEmpty() ? NextEventId : FrameStack[0].RootEventId;
	FHKAtomicFactRecord Fact;
	if (!FHKAtomicFactBuilder::TryBuildControlledTestFact(
		FHKTestPrivilegeToken::GrantForAutomation(),
		TestKind,
		IntTag,
		BattleId,
		PreviewRootId,
		ParentEventId,
		NextEventId,
		NextFactId,
		Participants,
		Fact,
		OutError))
	{
		return false;
	}
	if (!TryPushFactPackageWindow(ParentEventId, { Fact }, OutWindowEventId, OutError, bSealFaultOnBudgetFailure))
	{
		return false;
	}
	++NextFactId;
	return true;
#else
	OutError = TEXT("非测试构建已剔除受控测试事实入口。");
	return false;
#endif
}


void FHKAtomicKernel::OpenRequestForFrame(
	uint64 SourceEventId,
	EHKAtomicFrameKind SourceFrameKind,
	int32 ResponderSeat,
	EHKRequestKind Kind,
	bool bCanDecline,
	const FString& PromptKey,
	TArray<FHKRequestOption> Options)
{
	OpenRequest.Reset();
	OpenRequest.bOpen = true;
	OpenRequest.BattleId = BattleId;
	OpenRequest.RequestSeq = NextRequestSeq++;
	OpenRequest.ResponderSeat = ResponderSeat;
	OpenRequest.SourceEventId = SourceEventId;
	OpenRequest.Kind = Kind;
	OpenRequest.bCanDecline = bCanDecline;
	OpenRequest.PromptKey = PromptKey;
	OpenRequest.Options = MoveTemp(Options);
	OpenRequestFrameKind = SourceFrameKind;
}

bool FHKAtomicKernel::SubmitDecision(const FHKAtomicDecisionSubmission& Submission, FString& OutError)
{
	OutError.Reset();
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !OpenRequest.bOpen || FrameStack.IsEmpty())
	{
		OutError = TEXT("当前无开放请求或对局未处于运行态。");
		return false;
	}
	if (Submission.BattleId != OpenRequest.BattleId
		|| Submission.RequestSeq != OpenRequest.RequestSeq
		|| Submission.ResponderSeat != OpenRequest.ResponderSeat
		|| Submission.Kind != OpenRequest.Kind)
	{
		OutError = TEXT("请求五元组身份不匹配，拒绝提交并保留原开放请求。");
		return false;
	}
	if (Submission.ExpectedFrameKind != EHKAtomicFrameKind::None
		&& Submission.ExpectedFrameKind != OpenRequestFrameKind)
	{
		OutError = TEXT("请求所属帧种类不匹配，拒绝跨帧错路由并保留原开放请求。");
		return false;
	}

	const int32 TopIdx = FrameStack.Num() - 1;
	const uint64 TopEventId = FrameStack[TopIdx].EventId;
	const EHKAtomicFrameKind TopKind = FrameStack[TopIdx].Kind;
	const int32 TopCtxIdx = FrameStack[TopIdx].ContextIndex;
	if (TopEventId != OpenRequest.SourceEventId)
	{
		OutError = TEXT("仅栈顶帧的开放请求允许作答。");
		return false;
	}

	if (TopKind == EHKAtomicFrameKind::AtomicWindow)
	{
		if (OpenRequest.Kind == EHKRequestKind::SkillOrderChoice)
		{
			auto IsCurrentlyExecutable = [this](const FHKCandidateEntry& Entry) -> bool
			{
				bool bTransient = false;
				FString Reason;
				return RecheckCandidateRealtime(Entry, bTransient, Reason);
			};
			if (!WindowPool[TopCtxIdx].Scheduler.TryApplyOwnerOrderChoice(
				Submission.ResponderSeat, Submission.OrderedInstanceIds, IsCurrentlyExecutable, OutError))
			{
				return false;
			}
			WindowPool[TopCtxIdx].bWaitingOrderChoice = false;
			OpenRequest.Reset();
			OpenRequestFrameKind = EHKAtomicFrameKind::None;
			++FrameStack[TopIdx].Step;
			Advance();
			return true;
		}
		if (OpenRequest.Kind == EHKRequestKind::SkillConfirm)
		{
			if (Submission.bAccept && !OpenRequest.Options.IsEmpty() && Submission.ChosenToken != 0ULL
				&& Submission.ChosenToken != OpenRequest.Options[0].OpaqueToken)
			{
				OutError = TEXT("确认令牌不匹配。");
				return false;
			}
			const FHKCandidateEntry ActiveCand = WindowPool[TopCtxIdx].ActiveCandidate;
			WindowPool[TopCtxIdx].bWaitingConfirm = false;
			OpenRequest.Reset();
			OpenRequestFrameKind = EHKAtomicFrameKind::None;
			if (!Submission.bAccept)
			{
				WindowPool[TopCtxIdx].Scheduler.MarkSingleItemDeclined(ActiveCand.OpportunityKey);
				GlobalOpportunityStates.FindOrAdd(ActiveCand.OpportunityKey) = EHKOpportunityStatus::Declined;
				WindowPool[TopCtxIdx].ActiveCandidate = FHKCandidateEntry();
				++FrameStack[TopIdx].Step;
				Advance();
				return true;
			}

			// 确认后第二次实时重验
			bool bTransient = false;
			FString RecheckReason;
			if (!RecheckCandidateRealtime(ActiveCand, bTransient, RecheckReason))
			{
				WindowPool[TopCtxIdx].Scheduler.SetOpportunityStatus(ActiveCand.OpportunityKey, EHKOpportunityStatus::Invalidated);
				GlobalOpportunityStates.FindOrAdd(ActiveCand.OpportunityKey) = EHKOpportunityStatus::Invalidated;
				WindowPool[TopCtxIdx].ActiveCandidate = FHKCandidateEntry();
				++FrameStack[TopIdx].Step;
				Advance();
				return true;
			}

			const FHKAtomicSourceBehavior* Behavior = BehaviorByInstanceId.Find(ActiveCand.SourceInstanceId);
			if (Behavior != nullptr && Behavior->bRequiresPayment)
			{
				WindowPool[TopCtxIdx].bWaitingPayment = true;
				FHKRequestOption PayOpt;
				PayOpt.OpaqueToken = NextOpaqueToken++;
				PayOpt.OptionKey = ActiveCand.SkillId;
				PayOpt.PublicLabel = TEXT("Pay");
				OpenRequestForFrame(TopEventId, EHKAtomicFrameKind::AtomicWindow, ActiveCand.OwnerSeat, EHKRequestKind::SkillPayment, !ActiveCand.bMandatory, ActiveCand.SkillId, { PayOpt });
				return true;
			}

			WindowPool[TopCtxIdx].bWaitingPayment = false;
			if (!TryBeginCandidateExecution(TopIdx, ActiveCand, false, OutError))
			{
				return false;
			}
			OpenRequest.Reset();
			OpenRequestFrameKind = EHKAtomicFrameKind::None;
			Advance();
			return true;
		}
		if (OpenRequest.Kind == EHKRequestKind::SkillPayment)
		{
			const FHKCandidateEntry ActiveCand = WindowPool[TopCtxIdx].ActiveCandidate;
			if (Submission.bCancelPayment || !Submission.bAccept)
			{
				if (!WindowPool[TopCtxIdx].Scheduler.TryCancelAfterEnteringPayment(
					ActiveCand.OpportunityKey, ActiveCand.bMandatory, ActiveCand.OwnerSeat, OutError))
				{
					return false;
				}
				GlobalOpportunityStates.FindOrAdd(ActiveCand.OpportunityKey) = EHKOpportunityStatus::Cancelled;
				for (const FHKCandidateEntry& Cand : WindowPool[TopCtxIdx].Scheduler.GetOrderedCandidates())
				{
					if (Cand.OwnerSeat == ActiveCand.OwnerSeat && !Cand.bMandatory)
					{
						EHKOpportunityStatus St = EHKOpportunityStatus::Pending;
						if (WindowPool[TopCtxIdx].Scheduler.IsOpportunityAlreadyHandled(Cand.OpportunityKey, St)
							&& St == EHKOpportunityStatus::Cancelled)
						{
							GlobalOpportunityStates.FindOrAdd(Cand.OpportunityKey) = EHKOpportunityStatus::Cancelled;
						}
					}
				}
				WindowPool[TopCtxIdx].bWaitingPayment = false;
				WindowPool[TopCtxIdx].ActiveCandidate = FHKCandidateEntry();
				OpenRequest.Reset();
				OpenRequestFrameKind = EHKAtomicFrameKind::None;
				++FrameStack[TopIdx].Step;
				Advance();
				return true;
			}

			// 校验支付令牌，错令牌零副作用拒绝并保留原开放请求
			if (!OpenRequest.Options.IsEmpty() && Submission.ChosenToken != 0ULL
				&& Submission.ChosenToken != OpenRequest.Options[0].OpaqueToken)
			{
				OutError = TEXT("支付确认令牌不匹配，拒绝提交并保留原开放请求。");
				return false;
			}

			// 支付提交前第二次实时重验
			bool bTransient = false;
			FString RecheckReason;
			if (!RecheckCandidateRealtime(ActiveCand, bTransient, RecheckReason))
			{
				WindowPool[TopCtxIdx].bWaitingPayment = false;
				OpenRequest.Reset();
				OpenRequestFrameKind = EHKAtomicFrameKind::None;
				WindowPool[TopCtxIdx].Scheduler.SetOpportunityStatus(ActiveCand.OpportunityKey, EHKOpportunityStatus::Invalidated);
				GlobalOpportunityStates.FindOrAdd(ActiveCand.OpportunityKey) = EHKOpportunityStatus::Invalidated;
				WindowPool[TopCtxIdx].ActiveCandidate = FHKCandidateEntry();
				++FrameStack[TopIdx].Step;
				Advance();
				return true;
			}

			WindowPool[TopCtxIdx].bWaitingPayment = false;
			if (!TryBeginCandidateExecution(TopIdx, ActiveCand, true, OutError))
			{
				return false;
			}
			OpenRequest.Reset();
			OpenRequestFrameKind = EHKAtomicFrameKind::None;
			Advance();
			return true;
		}
	}
	else if (TopKind == EHKAtomicFrameKind::SkillTrigger)
	{
		if (Submission.bAccept && !OpenRequest.Options.IsEmpty() && Submission.ChosenToken != 0ULL
			&& Submission.ChosenToken != OpenRequest.Options[0].OpaqueToken)
		{
			OutError = TEXT("技能内选择令牌不匹配。");
			return false;
		}
		SkillExecPool[TopCtxIdx].bWaitingChoice = false;
		OpenRequest.Reset();
		OpenRequestFrameKind = EHKAtomicFrameKind::None;
		if (Submission.bAccept)
		{
			SkillExecPool[TopCtxIdx].bChoiceAccepted = true;
		}
		else
		{
			// 放弃该段效果：跳过不执行，推进至下一段索引
			if (!SkillExecPool[TopCtxIdx].bInAppendedPhase) ++SkillExecPool[TopCtxIdx].MainEffectIndex;
			else ++SkillExecPool[TopCtxIdx].AppendedEffectIndex;
		}
		++FrameStack[TopIdx].Step;
		Advance();
		return true;
	}
	else if (TopKind == EHKAtomicFrameKind::CardSelect)
	{
		const int32* EntityPtr = CardSelectPool[TopCtxIdx].TokenToEntityId.Find(Submission.ChosenToken);
		if (!Submission.bAccept || EntityPtr == nullptr
			|| !Zones.GetHandCards(CardSelectPool[TopCtxIdx].TargetSeat).Contains(*EntityPtr))
		{
			OutError = TEXT("选牌令牌非法或已失效。");
			return false;
		}
		OpenRequest.Reset();
		OpenRequestFrameKind = EHKAtomicFrameKind::None;
		++FrameStack[TopIdx].Step;
		Advance();
		return true;
	}
	else
	{
		OpenRequest.Reset();
		OpenRequestFrameKind = EHKAtomicFrameKind::None;
		++FrameStack[TopIdx].Step;
		Advance();
		return true;
	}

	OutError = TEXT("未识别的栈顶帧与请求组合。");
	return false;
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKAtomicKernel::TestOnly_SubmitControlledRootFact(
	int32 TestKind,
	int32 IntTag,
	const FHKFactParticipants& Participants,
	FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || OpenRequest.bOpen || !FrameStack.IsEmpty())
	{
		OutError = TEXT("存在开放请求、活动帧或对局非运行态，禁止开启新根操作。");
		return false;
	}
	uint64 WinId = 0ULL;
	if (!TryPushControlledFactWindow(0ULL, TestKind, IntTag, Participants, WinId, OutError, true))
	{
		return false;
	}
	Advance();
	return true;
}

bool FHKAtomicKernel::TestOnly_StartTypedRootFrame(
	EHKAtomicFrameKind RootKind,
	int32 ActorSeat,
	int32 TargetSeat,
	int32 ControlledTestKindToEmit,
	bool bNoProgressProbe,
	FString& OutError)
{
	OutError.Reset();
	if (!bTestPrivilegeGranted || !bStarted || Outcome != EHKBattleOutcome::InProgress || OpenRequest.bOpen || !FrameStack.IsEmpty())
	{
		OutError = TEXT("测试入口未获许可、存在未决状态或对局非运行态。");
		return false;
	}
	const int32 BizIdx = TypedBusinessPool.AddDefaulted();
	TypedBusinessPool[BizIdx].bActive = true;
	TypedBusinessPool[BizIdx].Kind = RootKind;
	TypedBusinessPool[BizIdx].ActorSeat = ActorSeat;
	TypedBusinessPool[BizIdx].TargetSeat = TargetSeat;
	TypedBusinessPool[BizIdx].ControlledTestKindToEmit = ControlledTestKindToEmit;
	uint64 EventId = 0ULL;
	if (!TryPushFrame(RootKind, 0ULL, BizIdx, ActorSeat, false, EventId))
	{
		TypedBusinessPool[BizIdx].bActive = false;
		OutError = TEXT("压入测试根帧失败。");
		return false;
	}
	FrameStack.Last().bNoProgressProbe = bNoProgressProbe;
	Advance();
	return true;
}

void FHKAtomicKernel::TestOnly_ForceTerminal(EHKBattleOutcome TerminalOutcome, const FString& Reason)
{
	if (bTestPrivilegeGranted) ExecuteTerminalAbortClean(TerminalOutcome, Reason);
}

void FHKAtomicKernel::TestOnly_MarkSeatDeadNonTerminal(int32 Seat)
{
	if (bTestPrivilegeGranted && Players.IsValidIndex(Seat))
	{
		Players[Seat].bAlive = false;
		Players[Seat].CurrentHp = 0;
		Registry.MarkOwnerDead(Seat, NextCommitSeq++);
	}
}

bool FHKAtomicKernel::TestOnly_SetMaxRootBudget(int32 NewMaxBudget, FString& OutError)
{
	if (!bTestPrivilegeGranted || NewMaxBudget <= 0)
	{
		OutError = TEXT("无测试许可或预算上限非法。");
		return false;
	}
	Budget.MaxBudget = NewMaxBudget;
	return true;
}

bool FHKAtomicKernel::TestOnly_MoveCard(int32 EntityCardId, const FHeroKillCardLocation& ToLocation, FString& OutError)
{
	if (!bTestPrivilegeGranted)
	{
		OutError = TEXT("普通模式禁止测试移牌。");
		return false;
	}
	const FHeroKillEntityCard* CardPtr = Zones.FindEntityCard(EntityCardId);
	if (CardPtr == nullptr)
	{
		OutError = TEXT("未找到指定实体牌。");
		return false;
	}
	FHeroKillCardMoveBatchRequest Req;
	Req.ReasonTag = TEXT("TestMove");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = CardPtr->Location;
	Item.ToLocation = ToLocation;
	Req.Items.Add(Item);
	const FHeroKillCardMoveResult Res = Zones.MoveCards(Req);
	if (!Res.bSuccess)
	{
		OutError = Res.ErrorReason;
		return false;
	}
	return true;
}

bool FHKAtomicKernel::TestOnly_StartCardSelectFrame(int32 ResponderSeat, int32 TargetSeat, bool bAllowYield, FString& OutError)
{
	OutError.Reset();
	if (!bTestPrivilegeGranted || !bStarted || Outcome != EHKBattleOutcome::InProgress || OpenRequest.bOpen || !FrameStack.IsEmpty())
	{
		OutError = TEXT("测试入口未获许可、存在未决状态或对局非运行态。");
		return false;
	}
	const int32 Idx = CardSelectPool.AddDefaulted();
	CardSelectPool[Idx].bActive = true;
	CardSelectPool[Idx].ResponderSeat = ResponderSeat;
	CardSelectPool[Idx].TargetSeat = TargetSeat;
	CardSelectPool[Idx].bAllowYield = bAllowYield;
	uint64 EventId = 0ULL;
	if (!TryPushFrame(EHKAtomicFrameKind::CardSelect, 0ULL, Idx, ResponderSeat, false, EventId))
	{
		CardSelectPool[Idx].bActive = false;
		OutError = TEXT("压入选牌帧失败。");
		return false;
	}
	Advance();
	return true;
}

bool FHKAtomicKernel::TestOnly_TryYieldWithChildFact(int32 ChildTestKind, FString& OutError)
{
	OutError.Reset();
	if (!bTestPrivilegeGranted || !OpenRequest.bOpen || FrameStack.IsEmpty())
	{
		OutError = TEXT("当前无可让位的开放请求。");
		return false;
	}
	const int32 TopIdx = FrameStack.Num() - 1;
	const uint64 ParentEventId = FrameStack[TopIdx].EventId;
	const int32 ParentOwnerSeat = FrameStack[TopIdx].OwnerSeat;
	if (FrameStack[TopIdx].Kind != EHKAtomicFrameKind::CardSelect || !CardSelectPool[FrameStack[TopIdx].ContextIndex].bAllowYield)
	{
		OutError = TEXT("当前请求种类未获让位授权，拒绝让位并保留原开放请求。");
		return false;
	}
	FHKFactParticipants Parts;
	Parts.ActorSeat = ParentOwnerSeat;
	Parts.TurnOwnerSeat = TurnOwnerSeat;
	uint64 ChildWinId = 0ULL;
	// 让位压栈失败（含预算不足）不得封口或清除原开放请求（05.21）
	if (!TryPushControlledFactWindow(ParentEventId, ChildTestKind, 0, Parts, ChildWinId, OutError, false))
	{
		return false;
	}
	SuspendedRequestFrameIds.Add(ParentEventId);
	OpenRequest.Reset();
	OpenRequestFrameKind = EHKAtomicFrameKind::None;
	Advance();
	return true;
}

bool FHKAtomicKernel::TestOnly_TryParallelPhaseAdvance(FString& OutError)
{
	OutError.Reset();
	for (const FHKAtomicStackFrame& Frame : FrameStack)
	{
		if (Frame.Kind == EHKAtomicFrameKind::TurnPhase)
		{
			OutError = TEXT("当前阶段帧尚未退出，禁止并行换阶段。");
			return false;
		}
	}
	return true;
}

bool FHKAtomicKernel::TestOnly_SetBehaviorCondition(uint64 SourceInstanceId, bool bConditionMet)
{
	if (!bTestPrivilegeGranted) return false;
	if (FHKAtomicSourceBehavior* Beh = BehaviorByInstanceId.Find(SourceInstanceId))
	{
		Beh->bConditionMet = bConditionMet;
		return true;
	}
	return false;
}

bool FHKAtomicKernel::TestOnly_RegisterMidMatchSource(const FHKSourceRegistrationSpec& Spec, uint64& OutId, FString& OutError)
{
	OutId = 0ULL;
	if (!bTestPrivilegeGranted)
	{
		OutError = TEXT("普通模式禁止测试中途注册。");
		return false;
	}
	uint32 Gen = 0U;
	if (!Registry.TryRegisterSourceWithTestPrivilege(Spec, FHKTestPrivilegeToken::GrantForAutomation(), NextCommitSeq++, OutId, Gen, OutError))
	{
		return false;
	}
	if (!BehaviorByInstanceId.Contains(OutId))
	{
		FHKAtomicSourceBehavior DefaultBehavior;
		DefaultBehavior.Registration = Spec;
		FHKAtomicEffectStep Noop;
		Noop.HandlerId = TEXT("EFF_NOOP");
		DefaultBehavior.MainEffects.Add(MoveTemp(Noop));
		BehaviorByInstanceId.Add(OutId, MoveTemp(DefaultBehavior));
	}
	return true;
}
#endif
