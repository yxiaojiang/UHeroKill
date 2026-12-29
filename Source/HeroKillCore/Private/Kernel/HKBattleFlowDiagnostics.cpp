// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的白名单安全诊断编码、池容量/活跃峰值/分配字节遥测、栈顶进度指纹及脱敏观察者视图。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKBattleFlowDiagInternal
{
	/** 按带长度遍历对单个白名单字符串做 JSON 安全转义，杜绝 C 字符串零字符截断与反斜杠碰撞。 */
	static FString EscapeDiagnosticToken(const FString& Raw)
	{
		FString Out;
		Out.Reserve(Raw.Len() + 8);
		const TCHAR* Data = GetData(Raw);
		const int32 Len = Raw.Len();
		for (int32 i = 0; i < Len; ++i)
		{
			const TCHAR Ch = Data[i];
			if (Ch == TEXT('\\')) Out += TEXT("\\\\");
			else if (Ch == TEXT('"')) Out += TEXT("\\\"");
			else if (Ch == TCHAR(0)) Out += TEXT("\\u0000");
			else if (Ch == TEXT('\r')) Out += TEXT("\\r");
			else if (Ch == TEXT('\n')) Out += TEXT("\\n");
			else Out.AppendChar(Ch);
		}
		return Out;
	}
}

FString FHKBattleFlowKernel::EncodeWhitelistForDiagnostic(const FString& FieldPrefix, const TArray<FString>& Whitelist)
{
	FString Out = FieldPrefix + FString::FromInt(Whitelist.Num()) + TEXT(":[");
	for (int32 i = 0; i < Whitelist.Num(); ++i)
	{
		if (i > 0) Out += TEXT(",");
		Out += TEXT("\"");
		Out += HKBattleFlowDiagInternal::EscapeDiagnosticToken(Whitelist[i]);
		Out += TEXT("\"");
	}
	Out += TEXT("]");
	return Out;
}

int32 FHKBattleFlowKernel::CountFactsByMoment(EHKAtomicMoment Moment) const
{
	int32 Count = 0;
	for (const FHKAtomicFactRecord& Fact : PublishedFacts)
	{
		if (Fact.Moment == Moment)
		{
			++Count;
		}
	}
	return Count;
}

EHeroKillCardSuit FHKBattleFlowKernel::QueryEffectiveSuit(int32 HolderSeat, const FHeroKillEntityCard& Card) const
{
	return ResolveEffectiveSuitForSeat(Card.Suit, HolderSeat);
}

void FHKBattleFlowKernel::ResetDiagnosticAndCommand(const FString& CommandStr, const TArray<FString>& Inputs)
{
	StrikeIntent.Reset();
	ActiveSkillIntent.Reset();
	LastVirtualCard.Reset();
	Diagnostic = FHKFlowDiagnostic();
	Diagnostic.BattleSeed = BattleSeed;
	Diagnostic.MaxBudget = Budget.MaxBudget;
	Diagnostic.RootCommand = CommandStr;
	Diagnostic.OperationInputs = Inputs;
	Diagnostic.InputSequence.Reset();
	Diagnostic.InputSequence.Add(CommandStr);
	Budget.ActiveRootEventId = CurrentRootEventId;
	Budget.UsedCount = 0;
	Budget.ReservedCount = 0;
}

void FHKBattleFlowKernel::AppendDiagnosticInput(const FString& StepInput)
{
	Diagnostic.InputSequence.Add(StepInput);
}

int32 FHKBattleFlowKernel::GetActiveContextSlotCount() const
{
	return StrikePool.GetActiveCount() + DamagePool.GetActiveCount() + DyingPool.GetActiveCount()
		+ DeathPool.GetActiveCount() + JudgmentPool.GetActiveCount() + DelayedPool.GetActiveCount()
		+ TrickPool.GetActiveCount() + NullifyPool.GetActiveCount() + SeqDiscardPool.GetActiveCount()
		+ WindowPool.GetActiveCount() + SpecialInterPool.GetActiveCount();
}

int32 FHKBattleFlowKernel::GetPoolSlotCapacityTotal() const
{
	return StrikePool.GetSlotCapacity() + DamagePool.GetSlotCapacity() + DyingPool.GetSlotCapacity()
		+ DeathPool.GetSlotCapacity() + JudgmentPool.GetSlotCapacity() + DelayedPool.GetSlotCapacity()
		+ TrickPool.GetSlotCapacity() + NullifyPool.GetSlotCapacity() + SeqDiscardPool.GetSlotCapacity()
		+ WindowPool.GetSlotCapacity() + SpecialInterPool.GetSlotCapacity();
}

int32 FHKBattleFlowKernel::GetPeakActiveContextSlotCount() const
{
	return StrikePool.GetPeakActiveCount() + DamagePool.GetPeakActiveCount() + DyingPool.GetPeakActiveCount()
		+ DeathPool.GetPeakActiveCount() + JudgmentPool.GetPeakActiveCount() + DelayedPool.GetPeakActiveCount()
		+ TrickPool.GetPeakActiveCount() + NullifyPool.GetPeakActiveCount() + SeqDiscardPool.GetPeakActiveCount()
		+ WindowPool.GetPeakActiveCount() + SpecialInterPool.GetPeakActiveCount();
}

SIZE_T FHKBattleFlowKernel::GetPoolAllocatedBytes() const
{
	return StrikePool.GetAllocatedBytes() + DamagePool.GetAllocatedBytes() + DyingPool.GetAllocatedBytes()
		+ DeathPool.GetAllocatedBytes() + JudgmentPool.GetAllocatedBytes() + DelayedPool.GetAllocatedBytes()
		+ TrickPool.GetAllocatedBytes() + NullifyPool.GetAllocatedBytes() + SeqDiscardPool.GetAllocatedBytes()
		+ WindowPool.GetAllocatedBytes() + SpecialInterPool.GetAllocatedBytes();
}

uint64 FHKBattleFlowKernel::ComputeTopFrameProgressFingerprint() const
{
	uint64 H = 1469598103934665603ULL;
	auto Mix = [&H](uint64 V)
	{
		H ^= V;
		H *= 1099511628211ULL;
	};
	Mix(static_cast<uint64>(FrameStack.Num()));
	Mix(NextEventId);
	Mix(NextFactId);
	Mix(NextRequestSeq);
	Mix(static_cast<uint64>(PublishedFacts.Num()));
	Mix(static_cast<uint64>(ExecutionLog.Num()));
	if (FrameStack.IsEmpty())
	{
		return H;
	}
	const FFlowFrame& Top = FrameStack.Last();
	Mix(Top.EventId);
	Mix(static_cast<uint64>(Top.Kind));
	Mix(static_cast<uint64>(Top.Step));
	Mix(static_cast<uint64>(Top.bHasChildResult ? 1 : 0));
	Mix(static_cast<uint64>(Top.bExitCleaned ? 1 : 0));
	switch (Top.Kind)
	{
	case EHKFlowFrameKind::StrikeAttack:
		if (const FStrikeContext* C = StrikePool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix(static_cast<uint64>(C->CurrentTargetIdx)); Mix(static_cast<uint64>(C->A02Cursor));
			Mix((C->bA02Dispatched ? 1ULL : 0ULL) | (C->bWaitingDecision ? 16ULL : 0ULL) | (C->bWaitingArmorJudge ? 32ULL : 0ULL));
			if (C->Targets.IsValidIndex(C->CurrentTargetIdx))
			{
				const auto& Item = C->Targets[C->CurrentTargetIdx];
				Mix((Item.bStrikeHitPublished ? 1ULL : 0ULL) | (Item.bMenShenChecked ? 2ULL : 0ULL)
					| (Item.bChenYuChecked ? 4ULL : 0ULL) | (Item.bAfterDodgeAsked ? 8ULL : 0ULL) | (Item.bPreventAsked ? 16ULL : 0ULL)
					| (Item.bTransferWindowPublished ? 128ULL : 0ULL) | (Item.bFullDodgeLocked ? 32ULL : 0ULL) | (Item.bFullDodgeDispatched ? 64ULL : 0ULL));
			}
		}
		break;
	case EHKFlowFrameKind::DamageApply:
		if (const FDamageContext* C = DamagePool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix(static_cast<uint64>(C->CurrentTargetSeat + 2));
			Mix(static_cast<uint64>(C->PostDamageProbStage));
			Mix(static_cast<uint64>(C->PostDamageStageCursor));
			Mix(C->CheckedTargetCount);
			Mix((C->bCreatedPublished ? 1ULL : 0ULL) | (C->bFinalAmountLocked ? 2ULL : 0ULL) | (C->bFinishedPublished ? 4ULL : 0ULL));
			Mix((C->bPrevented ? 1ULL : 0ULL) | (C->bSourceBonusApplied ? 2ULL : 0ULL) | (C->bTransferAsked ? 4ULL : 0ULL)
				| (C->bHpCommitted ? 8ULL : 0ULL) | (C->bWaitingDying ? 16ULL : 0ULL) | (C->bPostDamageDispatched ? 32ULL : 0ULL)
				| (C->bModifyDispatched ? 64ULL : 0ULL));
			Mix(static_cast<uint64>(C->FinalAmount));
		}
		break;
	case EHKFlowFrameKind::DyingRescue:
		if (const FDyingContext* C = DyingPool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix(static_cast<uint64>(C->RescueRound)); Mix(static_cast<uint64>(C->CursorOffset));
			Mix(C->LastAskedOffset);
			Mix(C->LastRecovery);
			Mix((C->bRescuePrepared ? 1ULL : 0ULL) | (C->bRoundStarted ? 2ULL : 0ULL) | (C->bRoundEnded ? 4ULL : 0ULL)
				| (C->bRescueFailed ? 8ULL : 0ULL) | (C->bRescueSucceeded ? 16ULL : 0ULL));
			Mix((C->bFarewellAsked ? 1ULL : 0ULL) | (C->bPendingRecoverAfterPay ? 2ULL : 0ULL) | (C->bAnyRecoverThisRound ? 4ULL : 0ULL));
		}
		break;
	case EHKFlowFrameKind::JudgmentFourStep:
		if (const FJudgmentContext* C = JudgmentPool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix(static_cast<uint64>(C->CancelCursorOffset)); Mix(static_cast<uint64>(C->ModifyCursorOffset));
			Mix(static_cast<uint64>(C->FlippedEntityCardId + 2));
			Mix((C->bPendingJ04AfterFlip ? 1ULL : 0ULL) | (C->bPendingJ06AfterModify ? 2ULL : 0ULL));
		}
		break;
	case EHKFlowFrameKind::DelayedSettle:
		if (const FDelayedSettleContext* C = DelayedPool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix(static_cast<uint64>(C->ProcessedEntityIds.Num())); Mix(static_cast<uint64>(C->CurrentBinding.EntityCardId + 2));
			Mix(C->ItemEventId);
			Mix((C->bWaitingNullify ? 1ULL : 0ULL) | (C->bWaitingJudge ? 2ULL : 0ULL) | (C->bWaitingThunderDamage ? 4ULL : 0ULL));
		}
		break;
	case EHKFlowFrameKind::TrickResolve:
		if (const FTrickContext* C = TrickPool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix(static_cast<uint64>(C->CurrentTargetIdx)); Mix(static_cast<uint64>(C->DuelTurnSeat + 2));
			Mix(static_cast<uint64>(C->DuelProvidedSlash));
			Mix(C->TargetStartCursor); Mix(C->TargetEndCursor); Mix(C->RewriteCursor); Mix(C->bCardClosed);
			Mix(C->N01Cursor); Mix(C->N06Cursor); Mix(C->N07Cursor); Mix(C->bGroupPowerPublished);
			Mix((C->bWaitingNullify ? 1ULL : 0ULL) | (C->bWaitingSubFrame ? 2ULL : 0ULL));
		}
		break;
	case EHKFlowFrameKind::NullifyChain:
		if (const FNullifyContext* C = NullifyPool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix(static_cast<uint64>(C->LayerCount)); Mix(static_cast<uint64>(C->CursorOffset));
		}
		break;
	case EHKFlowFrameKind::SequentialDiscard:
		if (const FSeqDiscardContext* C = SeqDiscardPool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix(static_cast<uint64>(C->CompletedCount));
		}
		break;
	case EHKFlowFrameKind::PostEventWindow:
		if (const FWindowContext* C = WindowPool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix(static_cast<uint64>(C->ProjIdx));
			Mix((C->bSchedulerInit ? 1ULL : 0ULL) | (C->bPendingExecuteAfterCost ? 2ULL : 0ULL) | (C->bPendingActiveLoadout ? 4ULL : 0ULL));
			Mix(static_cast<uint64>(C->LoadoutCursor)); Mix(static_cast<uint64>(C->LoadoutQueue.Num()));
		}
		break;
	case EHKFlowFrameKind::SpecialInteraction:
		if (const FSpecialInterContext* C = SpecialInterPool.Find(Top.PoolIndex, Top.PoolGeneration))
		{
			Mix((C->bActorSubmitted ? 1ULL : 0ULL)
				| (C->bTargetSubmitted ? 2ULL : 0ULL)
				| (C->bRevealed ? 4ULL : 0ULL)
				| (C->bGongxinGuessed ? 8ULL : 0ULL)
				| (C->bGongxinRevealed ? 16ULL : 0ULL)
				| (C->bDirectAssignDrawn ? 32ULL : 0ULL)
				| (C->bDirectAssignChosen ? 64ULL : 0ULL));
			Mix(static_cast<uint64>(C->PendingDrawnIds.Num()));
		}
		break;
	default:
		break;
	}
	return H;
}

FHKObserverView FHKBattleFlowKernel::BuildObserverView(int32 ViewerSeat) const
{
	FHKObserverView View;
	View.ViewerSeat = ViewerSeat;
	View.Outcome = Outcome;
	View.bHasOpenRequest = OpenRequest.bOpen;

	// B4 零泄密保护：涉及暗手牌持有的响应窗（无懈/借刀出杀/暗拼点/攻心/舍身），对非应答旁观者脱敏隐藏应答席、种类与序号。
	const bool bIsSecretHandWindow = OpenRequest.bOpen && (
		OpenFlowRequestKind == EHKFlowRequestKind::NullifyRespond
		|| OpenFlowRequestKind == EHKFlowRequestKind::CollateralStrikeOrYield
		|| OpenFlowRequestKind == EHKFlowRequestKind::PindianSubmitCard
		|| OpenFlowRequestKind == EHKFlowRequestKind::GongxinGuessSuit
		|| OpenFlowRequestKind == EHKFlowRequestKind::DirectAssignSelect);
	const bool bCanSeeRequestIdentity = !bIsSecretHandWindow || (OpenRequest.ResponderSeat == ViewerSeat);

	if (bCanSeeRequestIdentity)
	{
		View.OpenRequestResponderSeat = OpenRequest.ResponderSeat;
		View.OpenRequestKind = OpenRequest.Kind;
		View.OpenRequestSeq = OpenRequest.RequestSeq;
	}
	else
	{
		View.OpenRequestResponderSeat = INDEX_NONE;
		View.OpenRequestKind = EHKRequestKind::None;
		View.OpenRequestSeq = 0ULL;
	}
	if (OpenRequest.bOpen && OpenRequest.ResponderSeat == ViewerSeat)
	{
		View.VisibleRequest = OpenRequest;
	}
	View.HandCountsBySeat.SetNum(SeatCount);
	View.PublicEquipIdsBySeat.SetNum(SeatCount);
	View.PublicJudgmentIdsBySeat.SetNum(SeatCount);
	for (int32 s = 0; s < SeatCount; ++s)
	{
		View.HandCountsBySeat[s] = Zones.GetHandCards(s).Num();
		View.PublicEquipIdsBySeat[s] = Zones.GetAllEquipmentCards(s);
		View.PublicJudgmentIdsBySeat[s] = Zones.GetJudgmentCards(s);
	}
	if (Players.IsValidIndex(ViewerSeat))
	{
		View.ViewerHandEntityIds = Zones.GetHandCards(ViewerSeat);
	}
	View.RevealedPindianCardIds = LastRevealedPindianCardIds;
	View.RevealedGongxinCardId = LastRevealedGongxinCardId;
	View.PublicHarvestPoolCardIds = ActiveHarvestPool;
	// 公开脱敏战报：过滤任何含内部暗牌标识或未揭示私密请求的日志。
	for (const FString& Line : ExecutionLog)
	{
		if (Line.Contains(TEXT("PrivateCard"))
			|| Line.Contains(TEXT("SealedCardId"))
			|| Line.Contains(TEXT("PindianActorSeal"))
			|| Line.Contains(TEXT("PindianTargetSeal")))
		{
			continue;
		}
		View.VisibleLogs.Add(Line);
	}
	return View;
}

bool FHKBattleFlowKernel::HasAnyNullifyAuthSource(int32 Seat) const
{
	for (const FHKSourceInstance& Inst : Registry.GetAllInstances())
	{
		if (!Inst.bActive || !Inst.bOwnerAlive || !Inst.DisableTokens.IsEmpty())
		{
			continue;
		}
		if (Inst.Spec.OwnerSeat == Seat
			&& Inst.Spec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::NullifyResponse)
			&& HasAvailableQuotaWithSeals(Inst))
		{
			return true;
		}
	}
	return false;
}

bool FHKBattleFlowKernel::IsSecretHandRequestKind(EHKFlowRequestKind Kind) const
{
	return Kind == EHKFlowRequestKind::NullifyRespond
		|| Kind == EHKFlowRequestKind::CollateralStrikeOrYield
		|| Kind == EHKFlowRequestKind::PindianSubmitCard
		|| Kind == EHKFlowRequestKind::GongxinGuessSuit
		|| Kind == EHKFlowRequestKind::DirectAssignSelect;
}

#if WITH_DEV_AUTOMATION_TESTS
namespace HKBattleFlowDiagInternal
{
	/** 追加整型 ID 列表到只读诊断文本，保持顺序确定。 */
	static void AppendIntList(FString& Out, const TCHAR* Label, const TArray<int32>& Values)
	{
		Out += Label;
		Out += TEXT("[");
		for (int32 i = 0; i < Values.Num(); ++i)
		{
			if (i > 0) Out += TEXT(",");
			Out += FString::FromInt(Values[i]);
		}
		Out += TEXT("]");
	}

	/** 格式化 FHKOpportunityKey 稳定身份键。 */
	static void AppendOppKey(FString& Out, const FHKOpportunityKey& K)
	{
		Out += FString::Printf(TEXT("%llu:%u:%llu.%u:%d:%u:%llu"),
			K.FactId, static_cast<uint32>(K.Moment), K.SourceInstanceId, K.SourceGeneration,
			K.HandlerIndex, static_cast<uint32>(K.UnitKind), K.UnitIndex);
	}
}

FString FHKBattleFlowKernel::TestOnly_GetFrameStackSnapshot() const
{
	using namespace HKBattleFlowDiagInternal;
	FString Out;
	Out.Reserve(256 + FrameStack.Num() * 192);
	for (int32 LayerIdx = 0; LayerIdx < FrameStack.Num(); ++LayerIdx)
	{
		const FFlowFrame& F = FrameStack[LayerIdx];
		// 公共帧头：层级、类型、根/父/自身/期望子事件号、步骤、池槽与世代、清理与子结果交付态。
		Out += FString::Printf(TEXT("L%d:F%d:R%llu/P%llu/E%llu/X%llu:S%u:Slot%d.%u:Cl(%d,%d):Ch(%d,%llu,%d,%d,%d):{"),
			LayerIdx, static_cast<int32>(F.Kind), F.RootEventId, F.ParentEventId, F.EventId, F.ExpectedChildEventId,
			static_cast<uint32>(F.Step), F.PoolIndex, F.PoolGeneration,
			F.bExitCleaned ? 1 : 0, F.bAbortCleaned ? 1 : 0,
			F.bHasChildResult ? 1 : 0, F.ChildResultEventId,
			F.bChildSucceeded ? 1 : 0, F.bChildAborted ? 1 : 0, F.ChildNumericValue);

		switch (F.Kind)
		{
		case EHKFlowFrameKind::StrikeAttack:
			if (const FStrikeContext* C = StrikePool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("ti=%d/%d,a02=%d,te=%d,app=%d,dslot=%d,ls=%d,lc=%d,emp=%d,f=%d%d%d%d%d%d%d%d,ev=(%llu,%llu,%llu),"),
					C->CurrentTargetIdx, C->Targets.Num(), C->A02Cursor, C->TargetEndCursor, C->AppendedEffectCursor,
					C->PendingDodgeSlotIndex, C->LastSpecifiedSeat, C->LastChangedSeat, C->CachedEmpowerBonus,
					C->bTargetsLocked ? 1 : 0, C->bA02Dispatched ? 1 : 0, C->bAttackClosed ? 1 : 0, C->bCardClosed ? 1 : 0,
					C->bWaitingDecision ? 1 : 0, C->bWaitingArmorJudge ? 1 : 0, C->bArmorJudgeSuccess ? 1 : 0, C->bEmpowerProbEvaluated ? 1 : 0,
					C->ActiveArmorJudgeEventId, C->ActiveDamageEventId, C->ActivePreventDiscardEventId);
				AppendIntList(Out, TEXT("back="), C->Input.BackingCardIds);
				AppendIntList(Out, TEXT(",cost="), C->Input.CostCardIds);
				if (C->Targets.IsValidIndex(C->CurrentTargetIdx))
				{
					const FHKStrikeTargetItem& It = C->Targets[C->CurrentTargetIdx];
					Out += FString::Printf(TEXT(",cur=(id=%llu,s=%d,orig=%d,out=%d,req=%d,prov=%d,asked=%d,f=%d%d%d%d%d%d%d%d%d)"),
						It.TargetItemId, It.CurrentTargetSeat, It.OriginalTargetSeat, static_cast<int32>(It.Outcome),
						It.RequiredDodgeCount, It.ProvidedDodgeCount, It.DodgeAsked,
						It.bStrikeHitPublished ? 1 : 0, It.bMenShenChecked ? 1 : 0, It.bChenYuChecked ? 1 : 0,
						It.bTransferWindowPublished ? 1 : 0, It.bAfterDodgeAsked ? 1 : 0, It.bPreventAsked ? 1 : 0,
						It.bArmorTriedThisOpportunity ? 1 : 0, It.bFullDodgeLocked ? 1 : 0, It.bFullDodgeDispatched ? 1 : 0);
				}
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::DamageApply:
		case EHKFlowFrameKind::VitalityLoseHp:
			if (const FDamageContext* C = DamagePool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("did=%llu,tgt=%d,amt=%d,loss=%d,chk=%d,ps=%d,pc=%d/%d,def=%d,f=%d%d%d%d%d%d%d%d%d%d%d%d%d%d,rv=(%d,%d,%llu),"),
					C->DamageId, C->CurrentTargetSeat, C->FinalAmount, C->ActualHpLoss, C->CheckedTargetCount,
					C->PostDamageProbStage, C->PostDamageStageCursor, C->PostDamageStageItems.Num(), C->PendingDeferredProbKeys.Num(),
					C->bPrevented ? 1 : 0, C->bSourceBonusApplied ? 1 : 0, C->bCreatedPublished ? 1 : 0,
					C->bFinalAmountLocked ? 1 : 0, C->bFinishedPublished ? 1 : 0, C->bModifyDispatched ? 1 : 0,
					C->bTransferAsked ? 1 : 0, C->bHpCommitted ? 1 : 0, C->bWaitingDecision ? 1 : 0,
					C->bWaitingDying ? 1 : 0, C->bPostDamageDispatched ? 1 : 0, C->bPostDamageStagePrepared ? 1 : 0,
					C->bWaitingRevengeJudge ? 1 : 0, C->bWaitingRevengeChoice ? 1 : 0,
					C->RevengeActorSeat, C->RevengeTargetSeat, C->RevengeSourceInstanceId);
				AppendIntList(Out, TEXT("chain="), C->TransferChainSeats);
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::DyingRescue:
			if (const FDyingContext* C = DyingPool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("d=%d,src=%d,sl=%d,rnd=%d,cur=%d,la=%d,lh=%d,lr=%d,w=%d/%d,pp=(%d,%d,%d),dec=%d,f=%d%d%d%d%d%d%d%d%d"),
					C->DyingSeat, C->OriginalSourceSeat, C->bExplicitSourceless ? 1 : 0, C->RescueRound,
					C->CursorOffset, C->LastAskedOffset, C->LastHealer, C->LastRecovery,
					C->bWaitingDecision ? 1 : 0, C->WaitingResponderSeat,
					C->bPendingRecoverAfterPay ? 1 : 0, C->PendingRecoverRescuerSeat, C->PendingRecoverAmount,
					C->DeclinedThisRound.Num(),
					C->bFarewellAsked ? 1 : 0, C->bFarewellTriggered ? 1 : 0, C->bPoisonKilled ? 1 : 0,
					C->bRescuePrepared ? 1 : 0, C->bRoundStarted ? 1 : 0, C->bRoundEnded ? 1 : 0,
					C->bRescueFailed ? 1 : 0, C->bRescueSucceeded ? 1 : 0, C->bAnyRecoverThisRound ? 1 : 0);
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::DeathFinalize:
			if (const FDeathContext* C = DeathPool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("d=%d,k=%d,cf=%d"), C->DyingSeat, C->KillerSeat, C->bConfirmed ? 1 : 0);
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::JudgmentFourStep:
			if (const FJudgmentContext* C = JudgmentPool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("flip=%d,bf=%d,bm=%d,cc=%d,mc=%d,ms=%d,mcb=%d/%d,mid=%d,wm=(%d,%llu.%u),w=%d/%d/%d,j04=%d,j06=(%d,%d,%d),fin=%d,f=%d%d%d%d%d"),
					C->FlippedEntityCardId, C->BeforeFlipCursor, C->BeforeModifyCursor, C->CancelCursorOffset, C->ModifyCursorOffset,
					C->ModifiedSeats.Num(), C->bModifyCandidatesBuilt ? 1 : 0, C->ModifyCandidates.Num(), C->ModifiedSourceIds.Num(),
					C->WaitingModifyCandidate.Seat, C->WaitingModifyCandidate.SourceInstanceId, C->WaitingModifyCandidate.SourceGeneration,
					C->bWaitingDecision ? 1 : 0, C->WaitingResponderSeat, C->bWaitingDiscardSubtree ? 1 : 0,
					C->bPendingJ04AfterFlip ? 1 : 0, C->bPendingJ06AfterModify ? 1 : 0, C->PendingJ06ActorSeat, C->PendingJ06NewCardId,
					C->FinalOutcome.IsSet() ? static_cast<int32>(C->FinalOutcome.GetValue()) : -1,
					C->bCancelledBeforeFlip ? 1 : 0, C->bNoCardAvailable ? 1 : 0, C->bMatched ? 1 : 0,
					C->bFinalCardTaken ? 1 : 0, C->bJudgeRequested ? 1 : 0);
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::DelayedSettle:
			if (const FDelayedSettleContext* C = DelayedPool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("own=%d,cur=%d,iev=%llu,f=%d%d%d%d%d,"),
					C->OwnerSeat, C->CurrentBinding.EntityCardId, C->ItemEventId,
					C->bPendingNullify ? 1 : 0, C->bThunderPassPending ? 1 : 0,
					C->bWaitingNullify ? 1 : 0, C->bWaitingJudge ? 1 : 0, C->bWaitingThunderDamage ? 1 : 0);
				AppendIntList(Out, TEXT("proc="), C->ProcessedEntityIds);
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::TrickResolve:
			if (const FTrickContext* C = TrickPool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("cid=%s,ti=%d/%d,neg=%d,w=%d%d%d,duel=(%d/%d,%d/%d,%d/%d),col=(%d,%d,%d,%d%d),harv=(%d/%d,%d,%d,%d%d),cur=(%d,%d,%d,%d,%d,%d),cl=%d,gp=%d,"),
					*C->ResolvedEffectiveCardId, C->CurrentTargetIdx, C->ResolvedTargets.Num(), C->bCurrentTargetNegated ? 1 : 0,
					C->bWaitingNullify ? 1 : 0, C->bWaitingSubFrame ? 1 : 0, C->bWaitingDecision ? 1 : 0,
					C->DuelTurnSeat, C->DuelOtherSeat, C->DuelProvidedSlash, C->DuelRequiredSlash, C->DuelRound, C->PublishedDuelRound,
					C->CollateralTargetSeat, C->CollateralVictimSeat, C->CollateralWeaponId, C->bCollateralAsked ? 1 : 0, C->bCollateralClosed ? 1 : 0,
					C->HarvestOrderIdx, C->HarvestOrderSeats.Num(), C->HarvestPoolCardIds.Num(), C->HarvestPickCursor,
					C->bHarvestRevealed ? 1 : 0, C->bHarvestClosed ? 1 : 0,
					C->TargetStartCursor, C->TargetEndCursor, C->RewriteCursor, C->N01Cursor, C->N06Cursor, C->N07Cursor,
					C->bCardClosed ? 1 : 0, C->bGroupPowerPublished ? 1 : 0);
				AppendIntList(Out, TEXT("back="), C->Input.BackingCardIds);
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::NullifyChain:
			if (const FNullifyContext* C = NullifyPool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("orig=%d,tgt=%d,cid=%s,lyr=%d/%d,cur=%d,pr=%d,lr=%d,w=%d/%d,cl=%d,rec=%llu/%d,dec=%d"),
					C->OriginActorSeat, C->TargetSeat, *C->TargetCardId, C->LayerCount, C->PublishedLayer,
					C->CursorOffset, C->PendingResponder, C->LastResponder,
					C->bWaitingDecision ? 1 : 0, C->WaitingResponderSeat, C->bClosePublished ? 1 : 0,
					C->PendingRecycleNullifyEventId, C->PendingRecycleNullifySeat, C->DeclinedCurrentLayer.Num());
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::SequentialDiscard:
			if (const FSeqDiscardContext* C = SeqDiscardPool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("act=%d,tgt=%d,cnt=%d/%d,st=%d,w=%d,tok=%d"),
					C->ActorSeat, C->TargetSeat, C->CompletedCount, C->MaxCount,
					C->bStealToActor ? 1 : 0, C->bWaitingDecision ? 1 : 0, C->TokenToEntityId.Num());
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::PostEventWindow:
			if (const FWindowContext* C = WindowPool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("proj=%d/%d,si=%d,w=%d%d%d%d%d,lc=%d/%d,la=%d,lr=%d,rs=%llu,ss=%llu/%d,wc=%llu,pc=%llu,q="),
					C->ProjIdx, C->Projections.Num(), C->bSchedulerInit ? 1 : 0,
					C->bWaitingOrder ? 1 : 0, C->bWaitingConfirm ? 1 : 0, C->bWaitingLoadoutEffectTarget ? 1 : 0,
					C->bPendingExecuteAfterCost ? 1 : 0, C->bPendingActiveLoadout ? 1 : 0,
					C->LoadoutCursor, C->LoadoutQueue.Num(), C->bLoadoutApplied ? 1 : 0, C->LoadoutRollCount,
					C->RunningLoadoutSourceId, C->SkillSourceId, C->bSkillApplied ? 1 : 0,
					C->WaitingCand.SourceInstanceId, C->PendingCostCand.SourceInstanceId);
				const TArray<FHKCandidateEntry>& Q = C->Scheduler.GetOrderedCandidates();
				const auto& States = C->Scheduler.GetOpportunityStates();
				Out += TEXT("[");
				for (int32 i = 0; i < Q.Num(); ++i)
				{
					if (i > 0) Out += TEXT(",");
					const EHKOpportunityStatus* St = States.Find(Q[i].OpportunityKey);
					AppendOppKey(Out, Q[i].OpportunityKey);
					Out += FString::Printf(TEXT("=%d"), St ? static_cast<int32>(*St) : -1);
				}
				Out += FString::Printf(TEXT("],cs=%d,rg=%d"),
					C->Scheduler.GetCancelledOptionalSeats().Num(), C->Scheduler.GetResolvedOrderGroups().Num());
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		case EHKFlowFrameKind::SpecialInteraction:
			if (const FSpecialInterContext* C = SpecialInterPool.Find(F.PoolIndex, F.PoolGeneration))
			{
				Out += FString::Printf(TEXT("pin=(%d/%d,%d%d%d,%d),gx=(%d,%d,%d%d%d%d),da=(%d,%d%d,%d/%d),w=%d/%d"),
					C->ActorSealedCardId, C->TargetSealedCardId,
					C->bActorSubmitted ? 1 : 0, C->bTargetSubmitted ? 1 : 0, C->bRevealed ? 1 : 0, C->WinnerSeat,
					C->GongxinHeldCardId, static_cast<int32>(C->GongxinGuessedSuit),
					C->bGongxinGuessed ? 1 : 0, C->bGongxinRevealed ? 1 : 0, C->bGongxinGuessMatched ? 1 : 0, C->bWaitingGongxinDamage ? 1 : 0,
					C->DirectAssignRequestedCount, C->bDirectAssignDrawn ? 1 : 0, C->bDirectAssignChosen ? 1 : 0,
					C->PendingDrawnIds.Num(), C->ChosenAssignTargets.Num(),
					C->bWaitingDecision ? 1 : 0, C->WaitingSeat);
			}
			else { Out += TEXT("INVALID_SLOT"); }
			break;
		default:
			break;
		}
		Out += TEXT("};");
	}
	return Out;
}

bool FHKBattleFlowKernel::TestOnly_PushDeathFinalizeForTerminalProbe(int32 DyingSeat, int32 KillerSeat, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress) { OutError = TEXT("对局未处于进行中"); return false; }
	int32 DIdx = INDEX_NONE; uint32 DGen = 0U;
	FDeathContext& DCtx = DeathPool.Acquire(DIdx, DGen);
	DCtx.DyingSeat = DyingSeat; DCtx.KillerSeat = KillerSeat;
	uint64 Ev = 0ULL;
	return PushFrame(EHKFlowFrameKind::DeathFinalize, CurrentRootEventId, DIdx, DGen, true, Ev, OutError);
}

bool FHKBattleFlowKernel::TestOnly_PushLoseHpForTerminalProbe(int32 TargetSeat, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress) { OutError = TEXT("对局未处于进行中"); return false; }
	int32 LIdx = INDEX_NONE; uint32 LGen = 0U;
	FDamageContext& LCtx = DamagePool.Acquire(LIdx, LGen);
	LCtx.CurrentTargetSeat = TargetSeat;
	uint64 Ev = 0ULL;
	return PushFrame(EHKFlowFrameKind::VitalityLoseHp, CurrentRootEventId, LIdx, LGen, true, Ev, OutError);
}

bool FHKBattleFlowKernel::TestOnly_PushDelayedSettleForTerminalProbe(int32 OwnerSeat, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress) { OutError = TEXT("对局未处于进行中"); return false; }
	int32 DIdx = INDEX_NONE; uint32 DGen = 0U;
	FDelayedSettleContext& DCtx = DelayedPool.Acquire(DIdx, DGen);
	DCtx.OwnerSeat = OwnerSeat;
	uint64 Ev = 0ULL;
	return PushFrame(EHKFlowFrameKind::DelayedSettle, CurrentRootEventId, DIdx, DGen, true, Ev, OutError);
}
#endif
