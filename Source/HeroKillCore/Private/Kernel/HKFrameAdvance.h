// 版权与工程归属：HeroKill
// 职责：共享事件帧七态外层推进契约，校验等待签发与实质推进，统一处理终局和故障。
// 依赖：HKEventFrame.h 与 UE Core；生命周期由调用方的帧栈和请求持有，不保存状态。
#pragma once
#include "Kernel/HKEventFrame.h"

namespace HKFrameAdvance
{
	template <typename FrameType, typename StepFn, typename FinishFn, typename FaultFn>
	EHKStepOutcome Run(bool bStarted, const EHKBattleOutcome& Outcome, const FHKDecisionRequest& Request,
		TArray<FrameType>& Stack, StepFn&& Step, FinishFn&& Finish, FaultFn&& Fault)
	{
		if (!bStarted) return EHKStepOutcome::Faulted;
		for (;;)
		{
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (Request.bOpen) return EHKStepOutcome::WaitingInput;
			if (Stack.IsEmpty()) return EHKStepOutcome::Completed;
			const uint64 BeforeEvent = Stack.Last().EventId;
			const uint16 BeforeStep = Stack.Last().Step;
			const int32 BeforeDepth = Stack.Num();
			EHKStepOutcome Result = Step();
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
				// 必须具有真实状态变化，避免错误步状态使循环空转。
				if (Request.bOpen || (!Stack.IsEmpty() && (Stack.Num() != BeforeDepth
					|| Stack.Last().EventId != BeforeEvent || Stack.Last().Step != BeforeStep))) continue;
				Fault(TEXT("栈顶帧返回推进状态但游标与状态均未实质推进。"));
				return EHKStepOutcome::Faulted;
			}
			return Result;
		}
	}
}
