// 版权与工程归属：HeroKill
// 职责：为新内核自动化测试提供 B4 统一无懈轮询的公共放弃辅助，不修改生产逻辑。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：仅用于自动化测试编译单元。

#pragma once

#include "Kernel/HKBattleFlowKernel.h"

namespace HKFlowTestHelpers
{
	/** 沿 B4 统一无懈轮询顺序放弃当前所有挂起的无懈询问（用于非无懈专项的新内核回归测试）。 */
	inline int32 DrainUniformNullifyDeclines(FHKBattleFlowKernel& Kernel)
	{
		int32 Count = 0;
		while (Kernel.HasOpenRequest() && Kernel.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			FHKFlowDecisionSubmission Decl;
			Decl.BattleId = Kernel.GetBattleId();
			Decl.RequestSeq = Kernel.GetOpenRequest().RequestSeq;
			Decl.ResponderSeat = Kernel.GetOpenRequest().ResponderSeat;
			Decl.Kind = EHKFlowRequestKind::NullifyRespond;
			Decl.bAccept = false;
			FString IgnErr;
			if (!Kernel.SubmitDecision(Decl, IgnErr))
			{
				break;
			}
			++Count;
		}
		return Count;
	}
}
