// 版权与工程归属：HeroKill
// 职责：实现 Step 28A 基于栈顶 FrameKind + EventId + ResumeCursor 的统一恢复路由，以及统一响应分发入口。
// 依赖：HeroKillBattle.h、杀/伤害/锦囊/判定/延时/阶段与技能执行器。
// 生命周期边界：仅由 TrySubmitResponse 或子帧弹栈收尾调用；每次子结果只消费一次，终局优先并关闭挂起请求。

#include "Battle/HeroKillBattle.h"

#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillDelayedPlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Skills/HeroKillSkillExecutor.h"

bool FHeroKillBattle::ResumeTopFrame(FString& OutError)
{
	if (bInternalFaulted)
	{
		OutError = InternalFaultReason;
		return false;
	}
	if (MatchOutcome != EHeroKillMatchOutcome::None)
	{
		// 终局始终优先（B83/K18）：作废全部挂起请求与剩余续体，仅清理结算区底牌并弹空事件栈，保留玩家牌区不动。
		OpenRequest.bOpen = false;
		SuspendedRequests.Reset();
		DeferredSkillDamage.Reset();
		while (EventStack.Num() > 0)
		{
			const FHeroKillEventFrame TopFrame = EventStack.Last();
			if (TopFrame.FrameKind == EHeroKillEventFrameKind::Strike && Strike.bActive && Strike.EventId == TopFrame.EventId)
			{
				if (!FHeroKillStrikePlay::FinishAttackCards(*this, OutError)) return false;
				continue;
			}
			if (TopFrame.FrameKind == EHeroKillEventFrameKind::Trick && Trick.bActive && Trick.EventId == TopFrame.EventId)
			{
				if (Trick.bWaitingDamage)
				{
					if (!FHeroKillTrickPlay::ContinueAfterDamage(*this, OutError)) return false;
					continue;
				}
				if (!FHeroKillTrickPlay::FinishTrick(*this, OutError)) return false;
				continue;
			}
			if (TopFrame.FrameKind == EHeroKillEventFrameKind::Damage && ActiveDamage.bActive && ActiveDamage.EventId == TopFrame.EventId)
			{
				ActiveDamage.Reset();
				if (SuspendedDamages.Num() > 0) ActiveDamage = SuspendedDamages.Pop();
				EventStack.Pop();
				continue;
			}
			if (TopFrame.FrameKind == EHeroKillEventFrameKind::DelayedCard && DelayedActive.bActive && DelayedActive.EventId == TopFrame.EventId)
			{
				DelayedActive.Reset();
				EventStack.Pop();
				continue;
			}
			if (TopFrame.FrameKind == EHeroKillEventFrameKind::Dying)
			{
				Dying.Reset();
				EventStack.Pop();
				continue;
			}
			if (TopFrame.FrameKind == EHeroKillEventFrameKind::Judgment)
			{
				Judgment.Reset();
				EventStack.Pop();
				continue;
			}
			if (TopFrame.FrameKind == EHeroKillEventFrameKind::TurnPhase)
			{
				TurnPhaseCont.Reset();
				EventStack.Pop();
				continue;
			}
			if (TopFrame.FrameKind == EHeroKillEventFrameKind::SkillTrigger)
			{
				SkillTrigger.Reset();
				EventStack.Pop();
				continue;
			}
			if (TopFrame.FrameKind == EHeroKillEventFrameKind::Generic)
			{
				EventStack.Pop();
				continue;
			}
			break;
		}
		Dying.Reset();
		SuspendedDyings.Reset();
		SuspendedStrikes.Reset();
		SuspendedDamages.Reset();
		SuspendedJudgments.Reset();
		SkillTrigger.Reset();
		ParentSkillTriggerStack.Reset();
		DeferredSkillDamage.Reset();
		OutError.Reset();
		return true;
	}
	if (EventStack.Num() == 0)
	{
		// 栈空且无挂起时，核查 B132 回合归属者非终局阵亡自动收尾。
		if (!OpenRequest.bOpen)
		{
			const FHeroKillPlayerState* TurnOwner = FindPlayer(ActiveSeat);
			if (TurnOwner != nullptr && !TurnOwner->bAlive)
			{
				return HandleTurnOwnerDeathCleanup(OutError);
			}
		}
		OutError.Reset();
		return true;
	}

	FHeroKillEventFrame& Top = EventStack.Last();
	if (Top.bSuspended || OpenRequest.bOpen)
	{
		OutError.Reset();
		return true;
	}

	const uint8 ChildOutcome = Top.bChildResultPending ? Top.LastChildOutcome : 0;
	if (Top.bChildResultPending)
	{
		// 一次性消费子事件结果，严禁同一结果被重复恢复两次。
		Top.bChildResultPending = false;
		Top.LastChildOutcome = 0;
		Top.WaitingChildEventId = 0ULL;
	}

	const EHeroKillEventFrameKind Kind = Top.FrameKind;
	const uint64 EventId = Top.EventId;
	const int32 Cursor = Top.ResumeCursor;

	// S28A-R1-01：若本父帧之前曾让位给子事件并保存了待恢复请求，按父帧进度重验存活与有效性后重签全新 RequestSeq。
	for (int32 ReqIdx = SuspendedRequests.Num() - 1; ReqIdx >= 0; --ReqIdx)
	{
		if (SuspendedRequests[ReqIdx].SourceEventId == EventId)
		{
			FHeroKillDecisionRequest Restored = SuspendedRequests[ReqIdx];
			SuspendedRequests.RemoveAt(ReqIdx);
			if (Kind == EHeroKillEventFrameKind::Strike && Strike.bActive && Strike.EventId == EventId)
			{
				Strike.bReopenDefendOnChildReturn = false;
				Restored.ResponderSeat = Strike.DefenderSeat;
			}
			bool bParentStillValid = true;
			if (Kind == EHeroKillEventFrameKind::Trick && Trick.bActive && Trick.EventId == EventId
				&& Trick.Mode == EHeroKillTrickMode::Duel)
			{
				// 决斗任一方阵亡即失效，禁止再向存活方或死人重开出杀请求。
				const FHeroKillPlayerState* P0 = FindPlayer(Trick.DuelSeats[0]);
				const FHeroKillPlayerState* P1 = FindPlayer(Trick.DuelSeats[1]);
				bParentStillValid = (P0 != nullptr && P0->bAlive && P1 != nullptr && P1->bAlive);
			}
			else if (Restored.Kind == EHeroKillRequestKind::DyingRescue)
			{
				const FHeroKillPlayerState* DyingPlayer = FindPlayer(Dying.DyingSeat);
				bParentStillValid = (Dying.bActive && Dying.EventId == EventId
					&& DyingPlayer != nullptr && DyingPlayer->bAlive && DyingPlayer->CurrentHp <= 0);
			}
			else if (Restored.Kind == EHeroKillRequestKind::SkillConfirm)
			{
				bParentStillValid = (SkillTrigger.bActive && SkillTrigger.bWaitingConfirm && SkillTrigger.EventId == EventId);
			}
			const FHeroKillPlayerState* Responder = FindPlayer(Restored.ResponderSeat);
			if (bParentStillValid && Responder != nullptr && Responder->bAlive)
			{
				Restored.bOpen = true;
				Restored.BattleId = BattleId;
				Restored.RequestSeq = NextRequestSeq++;
				OpenRequest = Restored;
				Top.bSuspended = true;
				OutError.Reset();
				return true;
			}
			// 父帧已失效或原响应者已阵亡时转入下方分支按帧种类清理收尾，绝不重开死人请求。
			break;
		}
	}

	switch (Kind)
	{
	case EHeroKillEventFrameKind::Strike:
		if (Strike.bActive && Strike.EventId == EventId)
		{
			if (Strike.bReopenDefendOnChildReturn && !OpenRequest.bOpen)
			{
				Strike.bReopenDefendOnChildReturn = false;
				const FHeroKillPlayerState* Defender = FindPlayer(Strike.DefenderSeat);
				if (Defender != nullptr && Defender->bAlive)
				{
					return TrySuspendForDecision(
						Strike.DefenderSeat,
						EHeroKillRequestKind::StrikeDefend,
						EventId,
						{ TEXT("Defend"), TEXT("Pass") },
						OutError);
				}
			}
			return FHeroKillStrikePlay::TryCompleteAfterDamage(*this, OutError);
		}
		break;
	case EHeroKillEventFrameKind::Trick:
		if (Trick.bActive && Trick.EventId == EventId)
		{
			if (Trick.bWaitingBorrowAttack)
			{
				return FHeroKillTrickPlay::ContinueBorrowAfterEmbeddedAttack(*this, ChildOutcome, OutError);
			}
			if (Trick.bWaitingDamage)
			{
				return FHeroKillTrickPlay::ContinueAfterDamage(*this, OutError);
			}
			if (Trick.Mode == EHeroKillTrickMode::Duel)
			{
				// S28A-R1-01：重验决斗双方均存活；任一方已死则结清底牌弹栈，禁止再向死人或失效决斗发问。
				const FHeroKillPlayerState* P0 = FindPlayer(Trick.DuelSeats[0]);
				const FHeroKillPlayerState* P1 = FindPlayer(Trick.DuelSeats[1]);
				if (P0 == nullptr || !P0->bAlive || P1 == nullptr || !P1->bAlive)
				{
					if (!FHeroKillTrickPlay::FinishTrick(*this, OutError))
					{
						return false;
					}
					return ResumeTopFrame(OutError);
				}
				const int32 ResponderSeat = Trick.DuelSeats[Trick.DuelTurnIndex];
				return TrySuspendForDecision(ResponderSeat, EHeroKillRequestKind::DuelRespond, EventId, { TEXT("PlayStrike"), TEXT("Pass") }, OutError);
			}
			if (Trick.Mode == EHeroKillTrickMode::BorrowKnife)
			{
				const int32 HolderSeat = Trick.TargetSeats.Num() > 0 ? Trick.TargetSeats[0] : INDEX_NONE;
				const FHeroKillPlayerState* Holder = FindPlayer(HolderSeat);
				if (Holder == nullptr || !Holder->bAlive)
				{
					if (!FHeroKillTrickPlay::FinishTrick(*this, OutError))
					{
						return false;
					}
					return ResumeTopFrame(OutError);
				}
				return TrySuspendForDecision(HolderSeat, EHeroKillRequestKind::BorrowAttackRespond, EventId, { TEXT("Attack"), TEXT("Pass") }, OutError);
			}
			if (Trick.Mode == EHeroKillTrickMode::HarvestPool)
			{
				while (Trick.Cursor < Trick.TargetSeats.Num() && Trick.PoolCardIds.Num() > 0)
				{
					const int32 Seat = Trick.TargetSeats[Trick.Cursor];
					const FHeroKillPlayerState* P = FindPlayer(Seat);
					if (P == nullptr || !P->bAlive)
					{
						Trick.Cursor += 1;
						continue;
					}
					if (!TrySuspendForDecision(Seat, EHeroKillRequestKind::PoolSelectCard, EventId, { TEXT("Pick") }, OutError))
					{
						return false;
					}
					OpenRequest.PoolCardIds = Trick.PoolCardIds;
					return true;
				}
				if (!FHeroKillTrickPlay::FinishTrick(*this, OutError))
				{
					return false;
				}
				return ResumeTopFrame(OutError);
			}
			return FHeroKillTrickPlay::AskOrFinish(*this, OutError);
		}
		break;
	case EHeroKillEventFrameKind::DelayedCard:
		if (DelayedActive.bActive && DelayedActive.EventId == EventId)
		{
			return FHeroKillDelayedPlay::ResumeDelayedCardFrame(*this, ChildOutcome, OutError);
		}
		break;
	case EHeroKillEventFrameKind::Judgment:
		if (Judgment.bActive && Judgment.EventId == EventId)
		{
			return FHeroKillJudgment::ResumeInteractiveJudgment(*this, OutError);
		}
		break;
	case EHeroKillEventFrameKind::TurnPhase:
		if (TurnPhaseCont.bActive && TurnPhaseCont.EventId == EventId && Cursor >= 0 && TurnPhaseCont.bWindowResolved)
		{
			return FHeroKillDelayedPlay::ResumeTurnPhaseWindow(*this, OutError);
		}
		break;
	case EHeroKillEventFrameKind::Damage:
		if (ActiveDamage.bActive && ActiveDamage.EventId == EventId)
		{
			return FHeroKillDamagePlay::ResumeActiveDamage(*this, OutError);
		}
		break;
	case EHeroKillEventFrameKind::Dying:
		if (Dying.bActive && Dying.EventId == EventId)
		{
			return FHeroKillDamagePlay::ResumeDyingRescue(*this, OutError);
		}
		break;
	case EHeroKillEventFrameKind::Generic:
		// 兼容旧 S11/S19A/S21 骨架夹具使用的通用帧；真实业务帧（Strike/Trick/Delayed/Judgment/TurnPhase/Damage）严禁静默吞帧。
		OutError.Reset();
		return true;
	default:
		break;
	}

	OutError = FString::Printf(TEXT("栈顶事件帧无法匹配有效续体（Kind=%u, EventId=%llu, Cursor=%d），拒绝静默吞帧"),
		static_cast<uint32>(Kind), EventId, Cursor);
	return false;
}

bool FHeroKillBattle::TrySubmitResponse(const FHeroKillResponse& Response, FString& OutError)
{
	if (!ValidateDecision(Response, OutError))
	{
		return false;
	}

	const EHeroKillRequestKind Kind = OpenRequest.Kind;
	// 预检通过后正式提交：立即关闭请求并解除栈顶挂起标志，禁止同一响应被二次消费。
	OpenRequest.bOpen = false;
	EventStack.Last().bSuspended = false;
	RecordCommittedInput(FString::Printf(
		TEXT("SubmitResponse(Seq=%llu,Seat=%d,Kind=%u,Action=%s,Card=%d,Zone=%u,Slot=%d)"),
		Response.RequestSeq,
		Response.ResponderSeat,
		static_cast<uint32>(Kind),
		*Response.ChosenAction,
		Response.EntityCardId,
		static_cast<uint32>(Response.TargetZone),
		Response.TargetSlotOrEntityId));

	if (FaultInjection == EHeroKillFaultInjectionPoint::AfterResponseCommit)
	{
		// 仅用于 19A 故障注入测试：模拟响应已提交后续体推进失败，进入统一内部故障封口。
		FaultInjection = EHeroKillFaultInjectionPoint::None;
		OutError = TEXT("测试注入：响应已提交后续体推进发生不可恢复失败");
		MarkInternalFault(OutError);
		return false;
	}

	bool bOk = false;
	switch (Kind)
	{
	case EHeroKillRequestKind::StrikeDefend:
		bOk = FHeroKillStrikePlay::ContinueAfterResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::DyingRescue:
		bOk = FHeroKillDamagePlay::ContinueAfterResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::TrickNullify:
		if (DelayedActive.bActive && DelayedActive.Stage == 0 && DelayedActive.EventId == EventStack.Last().EventId)
		{
			bOk = FHeroKillDelayedPlay::ContinueAfterNullifyResponse(*this, Response, OutError);
		}
		else
		{
			bOk = FHeroKillTrickPlay::ContinueAfterResponse(*this, Response, OutError);
		}
		break;
	case EHeroKillRequestKind::SelectTargetCard:
		bOk = FHeroKillCardPlayDispatcher::ContinueAfterSelectResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::SkillConfirm:
		bOk = FHeroKillSkillExecutor::ContinueAfterConfirmResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::SkillEffectTarget:
		bOk = FHeroKillSkillExecutor::ContinueAfterTargetResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::JudgmentBeforeCancel:
		bOk = FHeroKillJudgment::ContinueAfterBeforeCancelResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::JudgmentModify:
		bOk = FHeroKillJudgment::ContinueAfterModifyResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::PhaseChoice:
		bOk = FHeroKillDelayedPlay::ContinueAfterPhaseChoice(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::DuelRespond:
		bOk = FHeroKillTrickPlay::ContinueAfterDuelResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::BorrowAttackRespond:
		bOk = FHeroKillTrickPlay::ContinueAfterBorrowResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::PoolSelectCard:
		bOk = FHeroKillTrickPlay::ContinueAfterPoolSelectResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::TransferDamageRespond:
		bOk = FHeroKillDamagePlay::ContinueAfterTransferResponse(*this, Response, OutError);
		break;
	case EHeroKillRequestKind::TakeSettlementCard:
		bOk = FHeroKillDelayedPlay::ContinueAfterTakeCardResponse(*this, Response, OutError);
		break;
	default:
		OutError = TEXT("未知的响应续体类型");
		bOk = false;
		break;
	}

	if (!bOk)
	{
		// 预算耗尽由 MatchOutcome = BudgetExceeded 单独表征；其余已提交后的失败全部走内部故障封口。
		if (MatchOutcome != EHeroKillMatchOutcome::BudgetExceeded && !bInternalFaulted)
		{
			MarkInternalFault(OutError);
		}
		return false;
	}

	// S28A-R3-01 (B132)：所有合法父子效果结清、栈空且无挂起/未故障/未终局时，统一执行一次回合归属者死亡收尾。
	if (EventStack.Num() == 0
		&& !OpenRequest.bOpen
		&& !bInternalFaulted
		&& MatchOutcome == EHeroKillMatchOutcome::None)
	{
		const FHeroKillPlayerState* TurnOwner = FindPlayer(ActiveSeat);
		if (TurnOwner != nullptr && !TurnOwner->bAlive)
		{
			if (!HandleTurnOwnerDeathCleanup(OutError))
			{
				if (!bInternalFaulted)
				{
					MarkInternalFault(OutError);
				}
				return false;
			}
		}
	}
	EndRootOperation();
	OutError.Reset();
	return true;
}
