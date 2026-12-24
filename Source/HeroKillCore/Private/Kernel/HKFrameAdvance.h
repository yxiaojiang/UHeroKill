// 版权与工程归属：HeroKill
// 职责：共享事件帧七态外层推进契约，校验等待签发与实质推进，统一处理终局和故障。
// 依赖：HKEventFrame.h 与 UE Core；生命周期由调用方的帧栈和请求持有，不保存状态。
#pragma once
#include "Kernel/HKEventFrame.h"

namespace HKFrameAdvance
{
	/**
	 * 带自定义进度指纹校验的统一推进循环：
	 * - WaitingInput 必须实际签发开放请求，否则立即故障封口；
	 * - Progressed / PushedChild 必须造成开放请求、栈顶或上下文游标指纹真实变化，否则立即判停滞封口；
	 * - 保留迭代上限兜底，防止异常环路造成无限推进。
	 */
	template <typename FrameType, typename ProgressFn, typename StepFn, typename FinishFn, typename FaultFn>
	EHKStepOutcome RunWithProgress(
		bool bStarted,
		const EHKBattleOutcome& Outcome,
		const FHKDecisionRequest& Request,
		TArray<FrameType>& Stack,
		ProgressFn&& GetProgressFingerprint,
		StepFn&& Step,
		FinishFn&& Finish,
		FaultFn&& Fault,
		int32 MaxIterations = 4096)
	{
		if (!bStarted) return EHKStepOutcome::Faulted;
		int32 Iter = 0;
		for (;;)
		{
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (Request.bOpen) return EHKStepOutcome::WaitingInput;
			if (Stack.IsEmpty()) return EHKStepOutcome::Completed;
			if (++Iter > MaxIterations)
			{
				Fault(TEXT("推进循环超出安全迭代上限。"));
				return EHKStepOutcome::Faulted;
			}
			const uint64 BeforeEvent = Stack.Last().EventId;
			const uint16 BeforeStep = Stack.Last().Step;
			const int32 BeforeDepth = Stack.Num();
			const uint64 BeforeProgress = GetProgressFingerprint();
			EHKStepOutcome Result = Step();
			if (Outcome == EHKBattleOutcome::Faulted || Result == EHKStepOutcome::Faulted)
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome != EHKBattleOutcome::InProgress || Result == EHKStepOutcome::Terminal)
			{
				return EHKStepOutcome::Terminal;
			}
			if (Result == EHKStepOutcome::Completed || Result == EHKStepOutcome::Aborted)
			{
				Result = Finish(Result);
				if (Result == EHKStepOutcome::Completed || Result == EHKStepOutcome::Aborted) continue;
			}
			if (Result == EHKStepOutcome::WaitingInput)
			{
				if (Request.bOpen) return Result;
				Fault(TEXT("帧返回 WaitingInput 但未签发开放请求。"));
				return EHKStepOutcome::Faulted;
			}
			if (Result == EHKStepOutcome::PushedChild || Result == EHKStepOutcome::Progressed)
			{
				// 必须具有真实状态或游标变化，避免错误步状态使循环空转。
				const bool bChanged = Request.bOpen
					|| (!Stack.IsEmpty() && (Stack.Num() != BeforeDepth
						|| Stack.Last().EventId != BeforeEvent
						|| Stack.Last().Step != BeforeStep))
					|| (GetProgressFingerprint() != BeforeProgress);
				if (bChanged) continue;
				Fault(TEXT("栈顶帧返回推进状态但游标与状态均未实质推进。"));
				return EHKStepOutcome::Faulted;
			}
			return Result;
		}
	}

	template <typename FrameType, typename StepFn, typename FinishFn, typename FaultFn>
	EHKStepOutcome Run(bool bStarted, const EHKBattleOutcome& Outcome, const FHKDecisionRequest& Request,
		TArray<FrameType>& Stack, StepFn&& Step, FinishFn&& Finish, FaultFn&& Fault)
	{
		return RunWithProgress(
			bStarted, Outcome, Request, Stack,
			[]() -> uint64 { return 0ULL; },
			Forward<StepFn>(Step),
			Forward<FinishFn>(Finish),
			Forward<FaultFn>(Fault));
	}
}
