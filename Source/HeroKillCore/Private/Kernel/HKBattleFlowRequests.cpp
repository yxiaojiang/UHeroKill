// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的开放请求创建、请求种类映射与决策应答提交（OpenFlowRequest / SubmitDecision）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKBattleFlowRequestInternal
{
	static EHKRequestKind MapToBaseRequestKind(EHKFlowRequestKind FlowKind)
	{
		switch (FlowKind)
		{
		case EHKFlowRequestKind::DamagePreventConfirm:
			return EHKRequestKind::BeforeReplaceConfirm;
		case EHKFlowRequestKind::SequentialDiscardSelect:
		case EHKFlowRequestKind::HarvestPickCard:
		case EHKFlowRequestKind::PindianSubmitCard:
		case EHKFlowRequestKind::DirectAssignSelect:
		case EHKFlowRequestKind::LoadoutEffectTargetSelect:
			return EHKRequestKind::SelectTargetCard;
		case EHKFlowRequestKind::DyingRescue:
		case EHKFlowRequestKind::DyingFarewell:
			return EHKRequestKind::DyingRescue;
		case EHKFlowRequestKind::WindowSkillOrder:
			return EHKRequestKind::SkillOrderChoice;
		case EHKFlowRequestKind::None:
			return EHKRequestKind::None;
		default:
			return EHKRequestKind::SkillConfirm;
		}
	}
}

void FHKBattleFlowKernel::OpenFlowRequest(
	uint64 SourceEventId,
	int32 ResponderSeat,
	EHKFlowRequestKind FlowKind,
	bool bCanDecline,
	const FString& PromptKey,
	TArray<FHKRequestOption> Options)
{
	// 仅对无懈响应与舍身直接分配的私密编号选项按 (RequestSeq << 16) | (OptionIdx + 1) 派生令牌，
	// 消除前席选项数量对后席编号的影响，同时避免截断后产生冲突或静默空请求。
	const bool bDerivePrivateTokens = (FlowKind == EHKFlowRequestKind::NullifyRespond
		|| FlowKind == EHKFlowRequestKind::DirectAssignSelect);
	if (bDerivePrivateTokens)
	{
		constexpr uint64 MaxPrivateDerivedRequestSeq = (1ULL << 48) - 1ULL;
		constexpr int32 MaxPrivateDerivedOptionCount = 65535;
		const uint64 ProspectiveSeq = IsSecretHandRequestKind(FlowKind) ? RequestState.NextPrivateRequestSeq : RequestState.NextRequestSeq;
		if (ProspectiveSeq == 0ULL || ProspectiveSeq > MaxPrivateDerivedRequestSeq || Options.Num() > MaxPrivateDerivedOptionCount)
		{
			const FString ErrMsg = FString::Printf(
				TEXT("私密选项派生令牌越界（请求号 %llu，有效范围 1~%llu，选项数 %d，上限 %d），拒绝开放并禁止截断"),
				ProspectiveSeq, MaxPrivateDerivedRequestSeq, Options.Num(), MaxPrivateDerivedOptionCount);
			SealFault(EHKFaultCode::InvalidFrameState, TEXT("OpenFlowRequest"), ErrMsg);
			return;
		}
	}

	RequestState.ResetOpen();
	RequestState.OpenRequest.bOpen = true;
	RequestState.OpenRequest.BattleId = BattleId;
	// 涉暗手牌窗口使用独立私密序号流，防止后续公开请求序号暴露此前私密询问次数（B4 零泄密）。
	const uint64 AssignedSeq = IsSecretHandRequestKind(FlowKind) ? RequestState.NextPrivateRequestSeq++ : RequestState.NextRequestSeq++;
	RequestState.OpenRequest.RequestSeq = AssignedSeq;
	if (bDerivePrivateTokens)
	{
		for (int32 OptIdx = 0; OptIdx < Options.Num(); ++OptIdx)
		{
			if (!Options[OptIdx].bPublicCard)
			{
				Options[OptIdx].OpaqueToken = (AssignedSeq << 16) | static_cast<uint64>(OptIdx + 1);
			}
		}
	}
	RequestState.OpenRequest.ResponderSeat = ResponderSeat;
	RequestState.OpenRequest.SourceEventId = SourceEventId;
	RequestState.OpenRequest.Kind = HKBattleFlowRequestInternal::MapToBaseRequestKind(FlowKind);
	RequestState.OpenRequest.bCanDecline = bCanDecline;
	RequestState.OpenRequest.PromptKey = PromptKey;
	RequestState.OpenRequest.Options = MoveTemp(Options);
	RequestState.OpenFlowRequestKind = FlowKind;
	RecordRequestMoment(EHKAtomicMoment::S10, SourceEventId, RequestState.OpenRequest.RequestSeq, ResponderSeat, FlowKind, PromptKey);
}

bool FHKBattleFlowKernel::SubmitDecision(const FHKFlowDecisionSubmission& Submission, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !RequestState.OpenRequest.bOpen)
	{
		OutError = TEXT("当前不存在可应答的开放请求");
		return false;
	}
	if (Submission.BattleId != BattleId
		|| Submission.RequestSeq != RequestState.OpenRequest.RequestSeq
		|| Submission.ResponderSeat != RequestState.OpenRequest.ResponderSeat
		|| Submission.Kind != RequestState.OpenFlowRequestKind)
	{
		OutError = TEXT("请求身份五元组或种类不匹配，零副作用拒绝并保留原请求");
		return false;
	}
	if (!Submission.bAccept && !RequestState.OpenRequest.bCanDecline)
	{
		OutError = TEXT("当前请求不允许放弃或取消");
		return false;
	}
	if (FrameStack.Num() == 0 || FrameStack.Last().EventId != RequestState.OpenRequest.SourceEventId)
	{
		OutError = TEXT("请求所属帧不在栈顶，禁止跨帧越级提交");
		return false;
	}
	const int32 TopIdx = FrameStack.Num() - 1;
	const EHKFlowFrameKind TopKind = FrameStack[TopIdx].Kind;
	bool bAllowExplicitJudgeSource = false;
	if (Submission.Kind == EHKFlowRequestKind::JudgeModifyCard && TopKind == EHKFlowFrameKind::JudgmentFourStep)
	{
		const FJudgmentContext* JCtx = Pools.Judgment.Find(FrameStack[TopIdx].PoolIndex, FrameStack[TopIdx].PoolGeneration);
		bAllowExplicitJudgeSource = JCtx != nullptr && JCtx->WaitingModifyCandidate.SourceInstanceId != 0ULL;
	}
	// 统一决策提交策略门禁：按请求种类集中拦截矛盾标志、跨请求特化声明与多余来源字段。
	if (!ValidateDecisionSubmissionPolicy(Submission, OutError, bAllowExplicitJudgeSource))
	{
		return false;
	}
	const uint64 PreSeq = RequestState.OpenRequest.RequestSeq, PreEv = RequestState.OpenRequest.SourceEventId;
	const int32 PreSeat = RequestState.OpenRequest.ResponderSeat;
	const EHKFlowRequestKind PreKind = RequestState.OpenFlowRequestKind;
	bool bHandled = false;
	switch (TopKind)
	{
	case EHKFlowFrameKind::StrikeAttack:       bHandled = HandleStrikeDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::DamageApply:        bHandled = HandleDamageDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::DyingRescue:        bHandled = HandleDyingDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::JudgmentFourStep:   bHandled = HandleJudgmentDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::TrickResolve:       bHandled = HandleTrickDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::NullifyChain:       bHandled = HandleNullifyDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::SequentialDiscard:  bHandled = HandleSeqDiscardDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::PostEventWindow:    bHandled = HandleWindowDecision(TopIdx, Submission, OutError); break;
	case EHKFlowFrameKind::SpecialInteraction: bHandled = HandleSpecialInterDecision(TopIdx, Submission, OutError); break;
	default:
		OutError = TEXT("当前栈顶帧不支持决策提交");
		return false;
	}
	if (!bHandled)
	{
		// 若合法载荷在提交期内因预算超限导致故障封口，仍须记录该触发操作以保证诊断输入序列完整。
		if (Outcome == EHKBattleOutcome::Faulted)
		{
			AppendDiagnosticInput(FString::Printf(TEXT("Decision(Seq=%llu,Seat=%d,Kind=%d,Accept=%d,Card=%d)"),
				Submission.RequestSeq, Submission.ResponderSeat, static_cast<int32>(Submission.Kind),
				Submission.bAccept ? 1 : 0, Submission.ChosenEntityCardId));
		}
		return false;
	}
	// 仅在载荷校验通过并成功受理后追加诊断输入，杜绝非法提交污染诊断序列。
	if (!RequestState.OpenRequest.bOpen || RequestState.OpenRequest.RequestSeq != PreSeq) RecordRequestMoment(EHKAtomicMoment::S11, PreEv, PreSeq, PreSeat, PreKind, Submission.bAccept ? TEXT("Accept") : (Submission.bCancelPayment ? TEXT("Cancel") : TEXT("Decline")));
	AppendDiagnosticInput(FString::Printf(TEXT("Decision(Seq=%llu,Seat=%d,Kind=%d,Accept=%d,Card=%d)"),
		Submission.RequestSeq, Submission.ResponderSeat, static_cast<int32>(Submission.Kind),
		Submission.bAccept ? 1 : 0, Submission.ChosenEntityCardId));
	if (!Submission.bAccept && (Submission.Kind == EHKFlowRequestKind::StrikeDodge
		|| Submission.Kind == EHKFlowRequestKind::NullifyRespond || Submission.Kind == EHKFlowRequestKind::DuelResponseSlash
		|| Submission.Kind == EHKFlowRequestKind::GroupTrickRespond))
	{
		FHKFactParticipants P;
		P.ResponderSeat = P.ActorSeat = P.AffectedSeat = Submission.ResponderSeat;
		const auto& Frame = FrameStack[TopIdx];
		if (!PublishSingleFact(EHKAtomicMoment::C14, EHKUnitKind::PerOpportunity, Submission.RequestSeq, P, 0,
			TEXT("ResponseDeclined"), Frame.ParentEventId, Frame.EventId, 0, true, true, OutError)) return false;
	}
#if WITH_DEV_AUTOMATION_TESTS
	if (bTestFailAfterDecisionCommit)
	{
		bTestFailAfterDecisionCommit = false;
		OutError = TEXT("测试注入：决策应答已提交但后续续体推进失败");
		SealFault(EHKFaultCode::InternalWriteFailure, TEXT("SubmitDecisionContinuation"), OutError);
		return false;
	}
#endif
	const EHKStepOutcome AdvOut = Advance();
	if (AdvOut == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}
