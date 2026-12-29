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
