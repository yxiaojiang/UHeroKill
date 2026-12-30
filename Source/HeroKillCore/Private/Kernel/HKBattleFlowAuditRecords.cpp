// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的独立结构化审计记录写点（P02 放弃/支付取消/条件跳过/失效漏斗、S10/S11 请求开闭、Q01～05 调度控制），绝不污染业务 PublishedFacts、绝不推进业务序号、绝不触发监听或消耗预算。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKBattleFlowAuditInternal
{
	static EHKProbUnitGranularity ToProbUnit(EHeroKillSkillJudgmentUnit Unit)
	{
		switch (Unit)
		{
		case EHeroKillSkillJudgmentUnit::PerTarget:      return EHKProbUnitGranularity::PerTargetItem;
		case EHeroKillSkillJudgmentUnit::PerDamageEvent: return EHKProbUnitGranularity::PerDamageEvent;
		case EHeroKillSkillJudgmentUnit::PerDamagePoint: return EHKProbUnitGranularity::PerPointOrder;
		default:                                         return EHKProbUnitGranularity::PerCard;
		}
	}

	static FString MakeSafeRequestReasonTag(bool bMasked, EHKFlowRequestKind FlowKind, const FString& Tag)
	{
		if (bMasked)
		{
			// 涉暗手牌请求仅记录脱敏类型与结果标签，禁止把实体编号、令牌或暗牌信息写入公共记录或日志。
			return FString::Printf(TEXT("MaskedKind=%d:%s"), static_cast<int32>(FlowKind), *Tag);
		}
		return Tag.IsEmpty()
			? FString::Printf(TEXT("Kind=%d"), static_cast<int32>(FlowKind))
			: FString::Printf(TEXT("Kind=%d:%s"), static_cast<int32>(FlowKind), *Tag);
	}

	static void AppendFrozenAuditRecord(
		uint64 BattleId,
		uint64 RootEventId,
		uint64 ParentEventId,
		uint64 EventId,
		uint64 CommitSeq,
		uint64& InOutAuditFactId,
		int32 TurnOwnerSeat,
		EHKAtomicMoment Moment,
		EHKUnitKind UnitKind,
		uint64 UnitIndex,
		const FHKFactParticipants& Participants,
		int32 Amount,
		const FString& ReasonTag,
		TArray<FHKAtomicFactRecord>& OutAuditRecords)
	{
		FHKAtomicFactRecord Draft;
		Draft.BattleId = BattleId;
		Draft.RootEventId = RootEventId;
		Draft.EventId = EventId > 0ULL ? EventId : (RootEventId > 0ULL ? RootEventId : 1ULL);
		// 严格避免父事件号等于自身事件号的自指环路。
		Draft.ParentEventId = (ParentEventId == Draft.EventId) ? 0ULL : ParentEventId;
		Draft.CommitSeq = CommitSeq;
		Draft.FactId = InOutAuditFactId++;
		Draft.Moment = Moment;
		Draft.UnitKind = UnitKind;
		Draft.UnitIndex = UnitIndex;
		Draft.Participants = Participants;
		Draft.Participants.TurnOwnerSeat = TurnOwnerSeat;
		Draft.Amount = Amount;
		Draft.ReasonTag = ReasonTag;

		FHKAtomicFactRecord Frozen;
		FString IgnErr;
		if (FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, IgnErr))
		{
			OutAuditRecords.Add(MoveTemp(Frozen));
		}
	}
}

int32 FHKBattleFlowKernel::CountAuditRecordsByMoment(EHKAtomicMoment Moment) const
{
	int32 Count = 0;
	for (const FHKAtomicFactRecord& Rec : AuditRecords)
	{
		if (Rec.Moment == Moment)
		{
			++Count;
		}
	}
	return Count;
}

void FHKBattleFlowKernel::RecordRequestMoment(
	EHKAtomicMoment Moment,
	uint64 SourceEventId,
	uint64 RequestSeq,
	int32 ResponderSeat,
	EHKFlowRequestKind FlowKind,
	const FString& Tag)
{
	if (!bStarted || RequestSeq == 0ULL)
	{
		return;
	}
	if (Moment == EHKAtomicMoment::S11)
	{
		if (RequestState.LastClosedRequestSeq == RequestSeq)
		{
			return;
		}
		RequestState.LastClosedRequestSeq = RequestSeq;
	}
	FHKFactParticipants P;
	P.ActorSeat = ResponderSeat;
	P.ResponderSeat = ResponderSeat;
	P.AffectedSeat = ResponderSeat;
	const bool bMasked = IsSecretHandRequestKind(FlowKind);
	HKBattleFlowAuditInternal::AppendFrozenAuditRecord(
		BattleId,
		CurrentRootEventId,
		CurrentRootEventId,
		SourceEventId,
		NextCommitSeq,
		NextAuditFactId,
		TurnOwnerSeat,
		Moment,
		EHKUnitKind::PerRequest,
		RequestSeq,
		P,
		static_cast<int32>(FlowKind),
		HKBattleFlowAuditInternal::MakeSafeRequestReasonTag(bMasked, FlowKind, Tag),
		AuditRecords);
}

void FHKBattleFlowKernel::RecordControlMoment(
	EHKAtomicMoment Moment,
	uint64 EventId,
	uint64 ParentEventId,
	int32 FrameKind,
	uint64 UnitIdx,
	const FString& Tag)
{
	if (!bStarted)
	{
		return;
	}
	if (Moment == EHKAtomicMoment::Q04)
	{
		if (EventId == 0ULL || LastCompletedRootEventId == EventId)
		{
			return;
		}
		LastCompletedRootEventId = EventId;
	}
	FHKFactParticipants P;
	P.ActorSeat = TurnOwnerSeat;
	HKBattleFlowAuditInternal::AppendFrozenAuditRecord(
		BattleId,
		CurrentRootEventId,
		ParentEventId,
		EventId,
		NextCommitSeq,
		NextAuditFactId,
		TurnOwnerSeat,
		Moment,
		EHKUnitKind::PerOpportunity,
		UnitIdx,
		P,
		FrameKind,
		Tag,
		AuditRecords);
}

void FHKBattleFlowKernel::RecordLoadoutConfirmOutcome(
	const FHKCandidateEntry& Cand,
	const FHKAtomicFactRecord& Fact,
	uint64 WindowEventId,
	bool bPlayerDeclined,
	bool bCancelPayment)
{
	const FHKFlowListenerSpec* Spec = ListenersBySourceId.Find(Cand.SourceInstanceId);
	if (!Spec)
	{
		// 挂起期间卸印/热换会使监听被 SyncLoadoutListeners 移除；若是配装技能且非玩家主动放弃，补记只读 P02 失效审计事实。
		if (!bPlayerDeclined && LoadoutRuntime.FindSkillDefinition(Cand.SkillId) != nullptr)
		{
			FHKFactParticipants P;
			P.ActorSeat = Cand.OwnerSeat;
			P.ResponderSeat = Cand.OwnerSeat;
			P.AffectedSeat = Cand.OwnerSeat;
			HKBattleFlowAuditInternal::AppendFrozenAuditRecord(
				BattleId,
				CurrentRootEventId,
				0ULL,
				WindowEventId,
				NextCommitSeq,
				NextAuditFactId,
				TurnOwnerSeat,
				EHKAtomicMoment::P02,
				EHKUnitKind::PerOpportunity,
				Fact.FactId,
				P,
				0,
				FString::Printf(TEXT("Invalidated:%s:来源已不在位"), *Cand.SkillId),
				AuditRecords);
		}
		return;
	}
	if (Spec->Action != EHKFlowListenerAction::LoadoutSkill)
	{
		return;
	}
	const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
	FHKEffectiveSkill Effective;
	FString SkipReason;
	bool bEligible = false;
	if (Inst)
	{
		bEligible = EvaluateLoadoutTrigger(*Inst, Fact, Effective, SkipReason);
	}
	else
	{
		SkipReason = TEXT("来源已不在位");
	}

	// 未通过配装实时评估且没有拿到有效定义时，记录只读 P02 失效审计事实，绝不记 PlayerDeclined。
	if (!bEligible && Effective.Definition.SkillId.IsEmpty())
	{
		FHKFactParticipants P;
		P.ActorSeat = Cand.OwnerSeat;
		P.ResponderSeat = Cand.OwnerSeat;
		P.AffectedSeat = Cand.OwnerSeat;
		HKBattleFlowAuditInternal::AppendFrozenAuditRecord(
			BattleId,
			CurrentRootEventId,
			0ULL,
			WindowEventId,
			NextCommitSeq,
			NextAuditFactId,
			TurnOwnerSeat,
			EHKAtomicMoment::P02,
			EHKUnitKind::PerOpportunity,
			Fact.FactId,
			P,
			0,
			FString::Printf(TEXT("Invalidated:%s:%s"), *Cand.SkillId, *SkipReason),
			AuditRecords);
		return;
	}

	const FHeroKillSkillDefinition& Def = Effective.Definition;
	FHKProbSourceSpec Roll;
	Roll.SourceInstanceId = Effective.SourceInstanceId;
	Roll.SourceGeneration = Effective.SourceGeneration;
	Roll.OwnerSeat = Effective.OwnerSeat;
	Roll.SkillId = Def.SkillId;
	Roll.Level = FMath::Max(1, Effective.SkillLevel);
	Roll.HandlerIndex = Cand.OpportunityKey.HandlerIndex;
	Roll.HookKind = EHKProbHookKind::LoadoutSkill;
	Roll.UnitKind = HKBattleFlowAuditInternal::ToProbUnit(Def.JudgmentUnit);
	Roll.BasePermyriad = Def.BaseProbBp;
	Roll.Modifiers = Effective.ProbModifiers;
	const bool bSourceActive = Inst && Inst->bActive && Inst->bOwnerAlive && Inst->SourceGeneration == Effective.SourceGeneration;
	const bool bSourceDisabled = !Inst || !Inst->DisableTokens.IsEmpty();
	Roll.bActive = bSourceActive;
	Roll.bDisabled = bSourceDisabled;

	FHKProbOpportunityContext Chance;
	Chance.OpportunityKey = FHKProbabilityRuntime::MakeStableLoadoutOpportunityKey(
		WindowEventId, Effective.SourceInstanceId, Effective.SourceGeneration, Roll.HandlerIndex, Fact.FactId);
	Chance.UnitId = Fact.FactId;
	Chance.bPlayerDeclined = bEligible && bPlayerDeclined;
	Chance.bConditionFailed = !bEligible && bSourceActive && !bSourceDisabled;
	Chance.AttackerSeat = Effective.OwnerSeat;
	Chance.DefenderSeat = Effective.TargetSeat;

	bool bRecorded = false;
	int32 FinalThreshold = 0;
	FString OutSkipReason;
	FString OutErr;
	if (!ProbRuntime.RecordOpportunitySkipOrDecline(Roll, Chance, Chance.bPlayerDeclined, bRecorded, FinalThreshold, OutSkipReason, OutErr))
	{
		return;
	}
	if (!bRecorded)
	{
		// 挂起期间热换或封锁导致来源失效时，不进自然漏斗、不记 PlayerDeclined，但仍记只读 P02 失效审计事实。
		if (!bEligible && !bPlayerDeclined)
		{
			FHKFactParticipants P;
			P.ActorSeat = Effective.OwnerSeat;
			P.ResponderSeat = Effective.OwnerSeat;
			P.AffectedSeat = Effective.TargetSeat;
			HKBattleFlowAuditInternal::AppendFrozenAuditRecord(
				BattleId,
				CurrentRootEventId,
				0ULL,
				WindowEventId,
				NextCommitSeq,
				NextAuditFactId,
				TurnOwnerSeat,
				EHKAtomicMoment::P02,
				EHKUnitKind::PerOpportunity,
				Fact.FactId,
				P,
				FinalThreshold,
				FString::Printf(TEXT("Invalidated:%s:%s"), *Def.SkillId, *(SkipReason.IsEmpty() ? OutSkipReason : SkipReason)),
				AuditRecords);
		}
		return;
	}

	const TCHAR* ReasonLabel = Chance.bPlayerDeclined
		? (bCancelPayment ? TEXT("PaymentCancelled") : TEXT("PlayerDeclined"))
		: TEXT("ConditionSkipped");
	const FString P02Tag = Chance.bPlayerDeclined
		? FString::Printf(TEXT("%s:%s"), ReasonLabel, *Def.SkillId)
		: FString::Printf(TEXT("%s:%s:%s"), ReasonLabel, *Def.SkillId, *(SkipReason.IsEmpty() ? OutSkipReason : SkipReason));

	FHKFactParticipants P;
	P.ActorSeat = Effective.OwnerSeat;
	P.ResponderSeat = Effective.OwnerSeat;
	P.AffectedSeat = Effective.TargetSeat;
	HKBattleFlowAuditInternal::AppendFrozenAuditRecord(
		BattleId,
		CurrentRootEventId,
		0ULL,
		WindowEventId,
		NextCommitSeq,
		NextAuditFactId,
		TurnOwnerSeat,
		EHKAtomicMoment::P02,
		EHKUnitKind::PerOpportunity,
		Fact.FactId,
		P,
		FinalThreshold,
		P02Tag,
		AuditRecords);

	if (Chance.bPlayerDeclined)
	{
		ExecutionLog.Add(FString::Printf(TEXT("LoadoutDeclined:%s:%s:Seat=%d:Fact=%llu"),
			*Def.SkillId, ReasonLabel, Effective.OwnerSeat, Fact.FactId));
	}
}
