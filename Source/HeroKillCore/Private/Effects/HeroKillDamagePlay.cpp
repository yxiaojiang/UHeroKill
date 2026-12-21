// 版权与工程归属：HeroKill
// 职责：实现伤害修正流水线、共用救援名单的濒死求救、死亡优先终局与父事件恢复。
// 依赖：HeroKillDamagePlay.h、HeroKillBattle.h、HeroKillStrikePlay.h、HeroKillTrickPlay.h。
// 生命周期边界：最终伤害为 0 时不改体力和伤害后计数；无人救回时先清区判死亡写入一次终局，再收尾父事件。

#include "Effects/HeroKillDamagePlay.h"

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Skills/HeroKillSkillAuras.h"
#include "Skills/HeroKillSkillExecutor.h"

bool FHeroKillDamagePlay::MoveOne(
	FHeroKillBattle& Battle,
	int32 EntityCardId,
	const FHeroKillCardLocation& From,
	const FHeroKillCardLocation& To,
	uint64 EventId,
	const TCHAR* Reason,
	FString& OutError)
{
	FHeroKillCardMoveBatchRequest Request;
	Request.BatchEventId = EventId;
	Request.ReasonTag = Reason;
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = From;
	Item.ToLocation = To;
	Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Item);
	const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		return false;
	}
	return true;
}

bool FHeroKillDamagePlay::DispatchPostDamage(FHeroKillBattle& Battle, int32 SourceSeat, int32 TargetSeat, FString& OutError)
{
	Battle.PostDamageDispatchCount += 1;
	// 正式伤害后事件派发：严格区分伤害来源座位（AfterDealDamage）与受伤座位（AfterTakeDamage），
	// 并为各监听技能独立解析效果目标（无合格可执行监听者时零事件分配直接返回 true）。
	return FHeroKillSkillExecutor::TryDispatchPostDamage(
		Battle,
		SourceSeat,
		TargetSeat,
		{},
		OutError);
}

bool FHeroKillDamagePlay::CompleteDeferredParent(
	FHeroKillBattle& Battle,
	bool bDamageRootOwned,
	uint64 DamageRootEventId,
	FString& OutError)
{
	if (bDamageRootOwned && Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == DamageRootEventId)
	{
		Battle.EventStack.Pop();
	}
	if (bDamageRootOwned && Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == DamageRootEventId)
	{
		Battle.EventStack.Pop();
	}
	// S28A-R1-03 (B289)：若当前根/父伤害帧绑定了自减体力后的延迟独立技能伤害，仅在未终局且（存活或豁免）时执行一次。
	if (Battle.DeferredSkillDamage.bActive
		&& (Battle.DeferredSkillDamage.ParentEventId == 0ULL
			|| Battle.DeferredSkillDamage.ParentEventId == DamageRootEventId
			|| Battle.EventStack.Num() == 0
			|| Battle.EventStack.Last().EventId == Battle.DeferredSkillDamage.ParentEventId))
	{
		const FHeroKillDeferredSkillDamage Deferred = Battle.DeferredSkillDamage;
		Battle.DeferredSkillDamage.Reset();
		if (Battle.MatchOutcome == EHeroKillMatchOutcome::None && !Battle.bInternalFaulted)
		{
			const FHeroKillPlayerState* SourcePlayer = Battle.FindPlayer(Deferred.SourceSeat);
			const bool bSourceAlive = (SourcePlayer != nullptr && SourcePlayer->bAlive);
			if (bSourceAlive || Deferred.bContinueAfterActorDeath)
			{
				const FHeroKillPlayerState* TargetPlayer = Battle.FindPlayer(Deferred.TargetSeat);
				if (TargetPlayer != nullptr && TargetPlayer->bAlive)
				{
					FHeroKillDamageRequest SkillDmg;
					SkillDmg.SourceSeat = Deferred.SourceSeat;
					SkillDmg.TargetSeat = Deferred.TargetSeat;
					SkillDmg.BaseDamage = Deferred.DamageAmount;
					const uint64 PrevDyingEventId = Battle.Dying.bActive ? Battle.Dying.EventId : 0ULL;
					const uint64 PrevSkillTriggerEventId = Battle.SkillTrigger.bActive ? Battle.SkillTrigger.EventId : 0ULL;
					if (!Apply(Battle, SkillDmg, OutError))
					{
						return false;
					}
					const bool bNewDyingStarted = (Battle.Dying.bActive && Battle.Dying.EventId != PrevDyingEventId);
					const bool bNewSkillTriggerStarted = (Battle.SkillTrigger.bActive && Battle.SkillTrigger.EventId != PrevSkillTriggerEventId);
					if (bNewDyingStarted || bNewSkillTriggerStarted || Battle.GetOpenRequest() != nullptr)
					{
						return true;
					}
				}
			}
			else
			{
				Battle.TrickSkipNotes.Add(FString::Printf(
					TEXT("自减体力发起者 %d 已阵亡且无 B289 豁免，中止后续技能伤害（B76）"),
					Deferred.SourceSeat));
			}
		}
	}
	// Step 28A：统一由栈顶 FrameKind + EventId + ResumeCursor 路由恢复（含终局后的结算底牌清理与弹栈）。
	if (Battle.EventStack.Num() > 0 && !Battle.OpenRequest.bOpen)
	{
		return Battle.ResumeTopFrame(OutError);
	}
	// 仅在栈空且无挂起、未故障、未终局时处理 B132 回合归属者非终局阵亡自动收尾。
	if (Battle.EventStack.Num() == 0
		&& !Battle.OpenRequest.bOpen
		&& !Battle.bInternalFaulted
		&& Battle.MatchOutcome == EHeroKillMatchOutcome::None)
	{
		const FHeroKillPlayerState* TurnOwner = Battle.FindPlayer(Battle.ActiveSeat);
		if (TurnOwner != nullptr && !TurnOwner->bAlive)
		{
			return Battle.HandleTurnOwnerDeathCleanup(OutError);
		}
	}
	OutError.Reset();
	return true;
}

bool FHeroKillDamagePlay::EnsureDamageParent(FHeroKillBattle& Battle, FString& OutError)
{
	if (Battle.EventStack.Num() > 0)
	{
		return true;
	}
	// 没有父事件时通过统一事件号分配器放一根伤害帧，保证计入操作级事件预算。
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}
	FHeroKillEventFrame Frame;
	Frame.EventId = EventId;
	Frame.ParentEventId = 0ULL;
	Battle.EventStack.Add(Frame);
	Battle.Dying.bDamageRootOwned = true;
	Battle.Dying.DamageRootEventId = EventId;
	OutError.Reset();
	return true;
}

bool FHeroKillDamagePlay::AskRescue(FHeroKillBattle& Battle, FString& OutError)
{
	return Battle.TrySuspendForDecision(
		Battle.Dying.AskSeat,
		EHeroKillRequestKind::DyingRescue,
		Battle.Dying.EventId,
		{ TEXT("Rescue"), TEXT("Pass") },
		OutError);
}

bool FHeroKillDamagePlay::FinishParent(FHeroKillBattle& Battle, bool bDispatchPostDamage, FString& OutError)
{
	const bool bDamageRootOwned = Battle.Dying.bDamageRootOwned;
	const uint64 DamageRootEventId = Battle.Dying.DamageRootEventId;
	const int32 DamageSourceSeat = Battle.Dying.DamageSourceSeat;
	const int32 DyingSeat = Battle.Dying.DyingSeat;
	const bool bEffectiveDispatchPost = bDispatchPostDamage && !Battle.Dying.bIsHpLoss;

	if (!Battle.TryPopChildEvent(OutError))
	{
		return false;
	}
	Battle.Dying.Reset();
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		// S28A-R1-01 (K18)：终局优先——作废全部外层濒死与延迟技能伤害，禁止继续派发任何后置效果。
		Battle.SuspendedDyings.Reset();
		Battle.DeferredSkillDamage.Reset();
		return CompleteDeferredParent(Battle, bDamageRootOwned, DamageRootEventId, OutError);
	}
	if (Battle.SuspendedDyings.Num() > 0)
	{
		Battle.Dying = Battle.SuspendedDyings.Pop();
	}
	if (bEffectiveDispatchPost)
	{
		// S28A-R1-01：记录派发前已让位的外层技能事件号，仅将本次新启动的伤害后队列绑定到本伤害收尾。
		const uint64 PrevSkillTriggerEventId = Battle.SkillTrigger.bActive ? Battle.SkillTrigger.EventId : 0ULL;
		if (!DispatchPostDamage(Battle, DamageSourceSeat, DyingSeat, OutError))
		{
			return false;
		}
		const bool bNewSkillTriggerStarted = (Battle.SkillTrigger.bActive && Battle.SkillTrigger.EventId != PrevSkillTriggerEventId);
		if (bNewSkillTriggerStarted)
		{
			FHeroKillSkillTriggerContinuation* DamageQueue = &Battle.SkillTrigger;
			for (int32 Idx = Battle.ParentSkillTriggerStack.Num() - 1; Idx >= 0; --Idx)
			{
				if (Battle.ParentSkillTriggerStack[Idx].EventId == PrevSkillTriggerEventId)
				{
					break;
				}
				DamageQueue = &Battle.ParentSkillTriggerStack[Idx];
			}
			DamageQueue->bResumeDamageParentOnFinish = true;
			DamageQueue->bResumeDamageRootOwned = bDamageRootOwned;
			DamageQueue->ResumeDamageRootEventId = DamageRootEventId;
			OutError.Reset();
			return true;
		}
	}
	return CompleteDeferredParent(Battle, bDamageRootOwned, DamageRootEventId, OutError);
}

bool FHeroKillDamagePlay::ClearSeatZones(FHeroKillBattle& Battle, int32 Seat, FString& OutError)
{
	TArray<int32> CardIds;
	CardIds.Append(Battle.Zones.GetHandCards(Seat));
	const TArray<int32> JudgmentIds = Battle.Zones.GetJudgmentCards(Seat);
	CardIds.Append(JudgmentIds);
	CardIds.Append(Battle.Zones.GetAllEquipmentCards(Seat));
	for (const int32 CardId : CardIds)
	{
		const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardId);
		if (Card == nullptr)
		{
			continue;
		}
		const bool bWasJudgment = Card->Location.Zone == EHeroKillCardZone::Judgment;
		if (!MoveOne(Battle, CardId, Card->Location, FHeroKillCardLocation::MakeDiscardPile(), Battle.Dying.EventId, TEXT("DeathLeave"), OutError))
		{
			return false;
		}
		if (bWasJudgment)
		{
			Battle.CleanupDelayedBinding(CardId);
		}
	}
	return true;
}

int32 FHeroKillDamagePlay::ComputeFinalDamage(int32 BaseDamage, int32 SourceModifier, int32 TargetModifier)
{
	// 顺序固定：基础，然后来源侧，然后目标侧。减伤可以把结果打到 0 以下，这里托底为 0。
	return static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(BaseDamage) + SourceModifier + TargetModifier, 0, MAX_int32));
}

bool FHeroKillDamagePlay::TryArmStrikeModifiers(
	FHeroKillBattle& Battle,
	int32 SourceModifier,
	int32 TargetModifier,
	FString& OutError)
{
	if (Battle.bInternalFaulted || Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或故障，不能装配伤害修正");
		return false;
	}
	if (!Battle.Strike.bActive || Battle.Dying.bActive || Battle.GetOpenRequest() == nullptr
		|| Battle.GetOpenRequest()->Kind != EHeroKillRequestKind::StrikeDefend)
	{
		OutError = TEXT("没有正在等待防御的进攻");
		return false;
	}
	Battle.Strike.SourceModifier = SourceModifier;
	Battle.Strike.TargetModifier = TargetModifier;
	OutError.Reset();
	return true;
}

bool FHeroKillDamagePlay::TrySettleDeathOutcome(FHeroKillBattle& Battle, FString& OutError)
{
	const int32 SeatCount = Battle.GetSeatCount();
	bool bSomeoneDead = false;
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		const FHeroKillPlayerState* Player = Battle.FindPlayer(Seat);
		if (Player == nullptr || !Player->bAlive)
		{
			bSomeoneDead = true;
		}
	}
	if (!bSomeoneDead)
	{
		OutError = TEXT("还没有人死亡离场");
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("终局已经结算过");
		return false;
	}
	const EHeroKillMatchOutcome Outcome = Battle.EvaluateRoundEnd();
	if (Outcome == EHeroKillMatchOutcome::None)
	{
		OutError.Reset();
		return true;
	}
	Battle.MatchOutcome = Outcome;
	Battle.DeathOutcomeAssignmentCount += 1;
	OutError.Reset();
	return true;
}

bool FHeroKillDamagePlay::Apply(FHeroKillBattle& Battle, const FHeroKillDamageRequest& Request, FString& OutError)
{
	if (Battle.bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障状态：%s"), *Battle.InternalFaultReason);
		return false;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停");
		return false;
	}
	if (Battle.Dying.bActive && Battle.OpenRequest.bOpen)
	{
		OutError = TEXT("已有未结束的濒死求救");
		return false;
	}
	// 校验显式伤害来源座位：仅允许 INDEX_NONE（-1，表示无来源）或本局有效座位号，防止非法来源产生副作用。
	if (Request.SourceSeat != INDEX_NONE && !Battle.IsValidSeat(Request.SourceSeat))
	{
		OutError = FString::Printf(TEXT("伤害来源座位 %d 越界（允许 -1 表示无来源或 0..%d）"), Request.SourceSeat, Battle.GetSeatCount() - 1);
		return false;
	}
	FHeroKillPlayerState* Target = Battle.FindPlayerMutable(Request.TargetSeat);
	if (Target == nullptr)
	{
		OutError = TEXT("受伤座位不存在");
		return false;
	}
	if (!Target->bAlive)
	{
		OutError = TEXT("目标已经死亡");
		return false;
	}

	// Step 21：实时汇总来源侧与目标侧有效被动光环的增减伤修正。
	const int32 AuraSourceMod = (Request.SourceSeat >= 0)
		? FHeroKillSkillAuras::DeriveSeatAura(Battle, Request.SourceSeat).DealDamageDelta
		: 0;
	const int32 IgnoredArmor = FHeroKillStrikePlay::GetIgnoredArmor(Battle, Request.TargetSeat);
	const int32 AuraTargetMod = FHeroKillSkillAuras::DeriveSeatAura(Battle, Request.TargetSeat, IgnoredArmor).TakeDamageDelta;
	const int32 FinalDamage = ComputeFinalDamage(
		Request.BaseDamage,
		static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(Request.SourceModifier) + AuraSourceMod, MIN_int32, MAX_int32)),
		static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(Request.TargetModifier) + AuraTargetMod, MIN_int32, MAX_int32)));
	if (FinalDamage == 0)
	{
		// 减到 0 就停。不扣血，也不派发造成或受到伤害后的事件。
		OutError.Reset();
		return true;
	}

	const int32 NextHp = Target->CurrentHp - FinalDamage;
	if (NextHp <= 0)
	{
		// 先检事件预算再扣血：若即将压入伤害父帧与濒死子帧超过预算，必须在改血前拦截。
		const int32 NeededEvents = (Battle.EventStack.Num() == 0 ? 1 : 0) + 1;
		if (!Battle.CheckEventBudget(NeededEvents, OutError))
		{
			return false;
		}
	}

	Target->ApplyResolutionHp(NextHp, true);
	Battle.bRoundProgress = true;
	if (NextHp > 0)
	{
		return DispatchPostDamage(Battle, Request.SourceSeat, Request.TargetSeat, OutError);
	}

	if (!EnsureDamageParent(Battle, OutError))
	{
		return false;
	}
	if (!Battle.TrySetResumeCursor(Battle.EventStack.Last().EventId, 1, OutError))
	{
		return false;
	}
	if (!Battle.TryPushChildEventWithKind(EHeroKillEventFrameKind::Dying, OutError))
	{
		return false;
	}
	// S28A-R1-01：若外层濒死已合法让位给嵌套子事件并再次触发新濒死，保存外层濒死续体并在收尾时恢复。
	if (Battle.Dying.bActive)
	{
		Battle.SuspendedDyings.Add(Battle.Dying);
		Battle.Dying.Reset();
	}
	Battle.Dying.bActive = true;
	Battle.Dying.DamageSourceSeat = Request.SourceSeat;
	Battle.Dying.DyingSeat = Request.TargetSeat;
	Battle.Dying.EventId = Battle.EventStack.Last().EventId;
	Battle.Dying.ConsecutivePasses = 0;
	Battle.Dying.bHealedThisRound = false;
	// 统一从本局 CardsById 生成共用可救援牌名单，覆盖杀、锦囊等所有伤害入口。
	Battle.Dying.RescueCardIds = Battle.GetSharedRescueCardIds();
	const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
	const int32 StartSeat = Battle.IsValidSeat(Battle.ActiveSeat) ? Battle.ActiveSeat : 0;
	Battle.Dying.RoundStartSeat = StartSeat;
	Battle.Dying.AskOrder.Reset();
	for (int32 Step = 0; Step < SeatCount; ++Step)
	{
		const int32 Seat = (StartSeat + Step) % SeatCount;
		const FHeroKillPlayerState* Candidate = Battle.FindPlayer(Seat);
		if (Candidate == nullptr || !Candidate->bAlive)
		{
			continue;
		}
		if (Battle.IsTeamBattle())
		{
			const bool bIsAllySide = (Candidate->Faction == Target->Faction);
			// 默认跳过敌方；预留吕雉【鸩杀】破例钩子 bAskEnemiesInRange（仅询问伤害来源攻击范围内的敌方）。
			if (!bIsAllySide && !Battle.Dying.bAskEnemiesInRange)
			{
				continue;
			}
		}
		Battle.Dying.AskOrder.Add(Seat);
	}
	if (Battle.Dying.AskOrder.IsEmpty())
	{
		Battle.Dying.AskOrder.Add(Request.TargetSeat);
	}
	Battle.Dying.AskIndex = 0;
	Battle.Dying.AskSeat = Battle.Dying.AskOrder[0];
	return AskRescue(Battle, OutError);
}

bool FHeroKillDamagePlay::AdvanceOrFinalizeDyingRound(FHeroKillBattle& Battle, FHeroKillPlayerState* DyingPlayer, FString& OutError)
{
	if (Battle.Dying.bHealedThisRound)
	{
		// B81：本轮曾有实际回复且体力仍 <= 0，重开新一轮求药（跳过已死救援席位）。
		Battle.Dying.bHealedThisRound = false;
		Battle.Dying.ConsecutivePasses = 0;
		Battle.Dying.AskIndex = 0;
		return ResumeDyingRescue(Battle, OutError);
	}

	// B83/C6：团队模式下先写入死亡并评估终局；只要触发终局（真人阵亡或任一阵营全灭）立即停止清区与剩余效果。
	if (Battle.IsTeamBattle())
	{
		DyingPlayer->ApplyResolutionHp(0, false);
		Battle.bRoundProgress = true;
		const EHeroKillMatchOutcome PendingOutcome = Battle.EvaluateRoundEnd();
		if (PendingOutcome != EHeroKillMatchOutcome::None)
		{
			Battle.MatchOutcome = PendingOutcome;
			Battle.DeathOutcomeAssignmentCount += 1;
			Battle.OpenRequest.bOpen = false;
			Battle.TrickSkipNotes.Add(FString::Printf(TEXT("死亡确认触发终局（%u），中止死亡移牌与剩余效果（B83）"), static_cast<uint32>(PendingOutcome)));
			return FinishParent(Battle, false, OutError);
		}
		// 非终局阵亡：正常清理死者牌区并继续对局。
		if (!ClearSeatZones(Battle, Battle.Dying.DyingSeat, OutError))
		{
			return false;
		}
		return FinishParent(Battle, false, OutError);
	}

	if (!ClearSeatZones(Battle, Battle.Dying.DyingSeat, OutError))
	{
		return false;
	}
	DyingPlayer->ApplyResolutionHp(0, false);
	Battle.bRoundProgress = true;
	if (Battle.MatchOutcome == EHeroKillMatchOutcome::None)
	{
		FString SettleError;
		TrySettleDeathOutcome(Battle, SettleError);
	}
	return FinishParent(Battle, false, OutError);
}

bool FHeroKillDamagePlay::ResumeDyingRescue(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.Dying.bActive)
	{
		OutError.Reset();
		return true;
	}
	if (Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		return Battle.ResumeTopFrame(OutError);
	}
	FHeroKillPlayerState* DyingPlayer = Battle.FindPlayerMutable(Battle.Dying.DyingSeat);
	if (DyingPlayer == nullptr || !DyingPlayer->bAlive)
	{
		return FinishParent(Battle, false, OutError);
	}
	if (DyingPlayer->CurrentHp > 0)
	{
		return FinishParent(Battle, !Battle.Dying.bIsHpLoss, OutError);
	}
	// S28A-R1-01 (K16 / B81)：跳过嵌套打断期间已阵亡的救援席位；若全轮结束则推进重开或死亡确认。
	while (Battle.Dying.AskIndex < Battle.Dying.AskOrder.Num())
	{
		const int32 CandidateSeat = Battle.Dying.AskOrder[Battle.Dying.AskIndex];
		const FHeroKillPlayerState* Candidate = Battle.FindPlayer(CandidateSeat);
		if (Candidate != nullptr && Candidate->bAlive)
		{
			Battle.Dying.AskSeat = CandidateSeat;
			return AskRescue(Battle, OutError);
		}
		Battle.Dying.AskIndex += 1;
	}
	return AdvanceOrFinalizeDyingRound(Battle, DyingPlayer, OutError);
}

bool FHeroKillDamagePlay::TrySelfLossThenSkillDamage(
	FHeroKillBattle& Battle,
	int32 ActorSeat,
	int32 LossAmount,
	int32 TargetSeat,
	int32 SkillDamageAmount,
	bool bContinueAfterActorDeath,
	FString& OutError)
{
	if (Battle.bInternalFaulted || Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已故障或终局，拒绝发动自减体力技能");
		return false;
	}
	if (LossAmount <= 0 || SkillDamageAmount <= 0)
	{
		OutError = TEXT("自减体力与后续技能伤害必须大于 0");
		return false;
	}
	FHeroKillPlayerState* Actor = Battle.FindPlayerMutable(ActorSeat);
	const FHeroKillPlayerState* Target = Battle.FindPlayer(TargetSeat);
	if (Actor == nullptr || !Actor->bAlive || Target == nullptr || !Target->bAlive)
	{
		OutError = TEXT("自减体力发起者或目标已死亡");
		return false;
	}
	const int32 NextHp = Actor->CurrentHp - LossAmount;
	if (NextHp > 0)
	{
		Actor->ApplyResolutionHp(NextHp, true);
		Battle.bRoundProgress = true;
		FHeroKillDamageRequest SkillDmg;
		SkillDmg.SourceSeat = ActorSeat;
		SkillDmg.TargetSeat = TargetSeat;
		SkillDmg.BaseDamage = SkillDamageAmount;
		return Apply(Battle, SkillDmg, OutError);
	}

	// 1 血自减进入濒死（非伤害体力流失，不派发普通受伤技）；待濒死结束且未终局时按豁免结清技能伤害。
	const int32 NeededEvents = (Battle.EventStack.Num() == 0 ? 1 : 0) + 1;
	if (!Battle.CheckEventBudget(NeededEvents, OutError))
	{
		return false;
	}
	Battle.BeginRootOperation(FString::Printf(TEXT("SelfLossSkillDmg(Actor=%d,Target=%d,Loss=%d,Dmg=%d)"), ActorSeat, TargetSeat, LossAmount, SkillDamageAmount));
	Actor->ApplyResolutionHp(NextHp, true);
	Battle.bRoundProgress = true;
	if (!EnsureDamageParent(Battle, OutError))
	{
		return false;
	}
	const uint64 ParentEventId = Battle.EventStack.Last().EventId;
	Battle.DeferredSkillDamage.bActive = true;
	Battle.DeferredSkillDamage.ParentEventId = ParentEventId;
	Battle.DeferredSkillDamage.SourceSeat = ActorSeat;
	Battle.DeferredSkillDamage.TargetSeat = TargetSeat;
	Battle.DeferredSkillDamage.DamageAmount = SkillDamageAmount;
	Battle.DeferredSkillDamage.bContinueAfterActorDeath = bContinueAfterActorDeath;

	if (!Battle.TrySetResumeCursor(ParentEventId, 1, OutError))
	{
		return false;
	}
	if (!Battle.TryPushChildEventWithKind(EHeroKillEventFrameKind::Dying, OutError))
	{
		return false;
	}
	Battle.Dying.bActive = true;
	Battle.Dying.bIsHpLoss = true;
	Battle.Dying.DamageSourceSeat = INDEX_NONE;
	Battle.Dying.DyingSeat = ActorSeat;
	Battle.Dying.EventId = Battle.EventStack.Last().EventId;
	Battle.Dying.ConsecutivePasses = 0;
	Battle.Dying.bHealedThisRound = false;
	Battle.Dying.RescueCardIds = Battle.GetSharedRescueCardIds();
	const int32 SeatCount = FMath::Max(1, Battle.GetSeatCount());
	const int32 StartSeat = Battle.IsValidSeat(Battle.ActiveSeat) ? Battle.ActiveSeat : 0;
	Battle.Dying.RoundStartSeat = StartSeat;
	Battle.Dying.AskOrder.Reset();
	for (int32 Step = 0; Step < SeatCount; ++Step)
	{
		const int32 Seat = (StartSeat + Step) % SeatCount;
		const FHeroKillPlayerState* Candidate = Battle.FindPlayer(Seat);
		if (Candidate == nullptr || !Candidate->bAlive)
		{
			continue;
		}
		if (Battle.IsTeamBattle() && Candidate->Faction != Actor->Faction && !Battle.Dying.bAskEnemiesInRange)
		{
			continue;
		}
		Battle.Dying.AskOrder.Add(Seat);
	}
	if (Battle.Dying.AskOrder.IsEmpty())
	{
		Battle.Dying.AskOrder.Add(ActorSeat);
	}
	Battle.Dying.AskIndex = 0;
	Battle.Dying.AskSeat = Battle.Dying.AskOrder[0];
	return AskRescue(Battle, OutError);
}

bool FHeroKillDamagePlay::ContinueAfterResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	const int32 Responder = Response.ResponderSeat;
	FHeroKillPlayerState* DyingPlayer = Battle.FindPlayerMutable(Battle.Dying.DyingSeat);
	if (DyingPlayer == nullptr)
	{
		OutError = TEXT("濒死座位不存在");
		return false;
	}

	if (Response.ChosenAction == TEXT("Rescue"))
	{
		const FHeroKillEntityCard* RescueCard = Battle.Zones.FindEntityCard(Response.EntityCardId);
		if (RescueCard == nullptr)
		{
			OutError = TEXT("救援实体牌不存在");
			return false;
		}
		int32 HealAmount = 0;
		if (!Battle.TryResolveRescueHealAmount(RescueCard->CardId, HealAmount, OutError))
		{
			return false;
		}
		if (!MoveOne(
			Battle,
			Response.EntityCardId,
			FHeroKillCardLocation::MakeHand(Responder),
			FHeroKillCardLocation::MakeSettlement(Battle.Dying.EventId),
			Battle.Dying.EventId,
			TEXT("Rescue"),
			OutError))
		{
			return false;
		}
		if (!MoveOne(
			Battle,
			Response.EntityCardId,
			FHeroKillCardLocation::MakeSettlement(Battle.Dying.EventId),
			FHeroKillCardLocation::MakeDiscardPile(),
			Battle.Dying.EventId,
			TEXT("RescueFinish"),
			OutError))
		{
			return false;
		}
		const int64 SumHp = static_cast<int64>(DyingPlayer->CurrentHp) + static_cast<int64>(HealAmount);
		const int32 NextHp = static_cast<int32>(FMath::Min<int64>(DyingPlayer->MaxHp, SumHp));
		const bool bActuallyHealed = (NextHp > DyingPlayer->CurrentHp);
		DyingPlayer->ApplyResolutionHp(NextHp, true);
		Battle.bRoundProgress = true;
		Battle.Dying.ConsecutivePasses = 0;
		if (bActuallyHealed)
		{
			Battle.Dying.bHealedThisRound = true;
		}
		if (NextHp > 0)
		{
			return FinishParent(Battle, !Battle.Dying.bIsHpLoss, OutError);
		}
		// B81：团队模式下当前救援者给药后目标仍 <= 0 时，不强制换席，允许同人继续给药或主动放弃后再推进。
		if (!Battle.IsTeamBattle())
		{
			Battle.Dying.AskIndex += 1;
			if (Battle.Dying.AskIndex >= Battle.Dying.AskOrder.Num())
			{
				Battle.Dying.bHealedThisRound = false;
				Battle.Dying.AskIndex = 0;
			}
		}
		Battle.Dying.AskSeat = Battle.Dying.AskOrder[Battle.Dying.AskIndex];
		return AskRescue(Battle, OutError);
	}

	// Pass：累计当前轮放弃进度；整轮结束且无实际回复时判死亡。
	Battle.Dying.ConsecutivePasses += 1;
	Battle.Dying.AskIndex += 1;
	return ResumeDyingRescue(Battle, OutError);
}

bool FHeroKillDamagePlay::TryApplyWithTransfer(
	FHeroKillBattle& Battle,
	const FHeroKillDamageRequest& Request,
	bool bAllowWholeTransfer,
	bool bContinueAfterActorDeath,
	FString& OutError)
{
	if (Battle.bInternalFaulted || Battle.MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已故障或终局，拒绝启动转伤伤害");
		return false;
	}
	// B76 vs B289：来源阵亡时除非具备单技能豁免且未终局，否则终止结算。
	if (Request.SourceSeat >= 0)
	{
		const FHeroKillPlayerState* Source = Battle.FindPlayer(Request.SourceSeat);
		if (Source == nullptr || (!Source->bAlive && !bContinueAfterActorDeath))
		{
			OutError.Reset();
			return true;
		}
	}
	if (!bAllowWholeTransfer)
	{
		return Apply(Battle, Request, OutError);
	}

	if (Battle.ActiveDamage.bActive)
	{
		Battle.SuspendedDamages.Add(Battle.ActiveDamage);
	}
	uint64 EventId = 0ULL;
	if (Battle.EventStack.Num() == 0)
	{
		Battle.BeginRootOperation(FString::Printf(TEXT("DamageTransfer(Src=%d,Tgt=%d,Dmg=%d)"), Request.SourceSeat, Request.TargetSeat, Request.BaseDamage));
		if (!Battle.TryAllocateEventId(EventId, OutError))
		{
			return false;
		}
		FHeroKillEventFrame Frame;
		Frame.EventId = EventId;
		Frame.FrameKind = EHeroKillEventFrameKind::Damage;
		Battle.EventStack.Add(Frame);
	}
	else
	{
		if (!Battle.TryPushChildEventWithKind(EHeroKillEventFrameKind::Damage, OutError))
		{
			return false;
		}
		EventId = Battle.EventStack.Last().EventId;
	}

	Battle.ActiveDamage.Reset();
	Battle.ActiveDamage.bActive = true;
	Battle.ActiveDamage.EventId = EventId;
	Battle.ActiveDamage.SourceSeat = Request.SourceSeat;
	Battle.ActiveDamage.OriginalTargetSeat = Request.TargetSeat;
	Battle.ActiveDamage.FinalTargetSeat = Request.TargetSeat;
	Battle.ActiveDamage.BaseDamage = Request.BaseDamage;
	Battle.ActiveDamage.SourceModifier = Request.SourceModifier;
	Battle.ActiveDamage.TargetModifier = Request.TargetModifier;
	Battle.ActiveDamage.bAllowWholeTransfer = true;
	Battle.ActiveDamage.bTransferAsked = true;
	Battle.ActiveDamage.bContinueAfterActorDeath = bContinueAfterActorDeath;

	TArray<int32> AllowedTargets;
	for (int32 Seat = 0; Seat < Battle.GetSeatCount(); ++Seat)
	{
		const FHeroKillPlayerState* P = Battle.FindPlayer(Seat);
		if (P != nullptr && P->bAlive && Seat != Request.TargetSeat)
		{
			AllowedTargets.Add(Seat);
		}
	}
	if (AllowedTargets.IsEmpty())
	{
		return ResumeActiveDamage(Battle, OutError);
	}

	if (!Battle.TrySuspendForDecision(
		Request.TargetSeat,
		EHeroKillRequestKind::TransferDamageRespond,
		EventId,
		{ TEXT("Transfer"), TEXT("Pass") },
		OutError))
	{
		return false;
	}
	Battle.OpenRequest.AllowedTargetSeats = AllowedTargets;
	return true;
}

bool FHeroKillDamagePlay::ContinueAfterTransferResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError)
{
	if (Response.ChosenAction == TEXT("Transfer"))
	{
		// 实伤前整笔转移：保持原 SourceSeat 不变，仅切换 FinalTargetSeat。
		Battle.ActiveDamage.FinalTargetSeat = Response.ChosenTargetSeat;
	}
	return ResumeActiveDamage(Battle, OutError);
}

bool FHeroKillDamagePlay::ResumeActiveDamage(FHeroKillBattle& Battle, FString& OutError)
{
	if (!Battle.ActiveDamage.bActive)
	{
		OutError.Reset();
		return true;
	}
	const uint64 EventId = Battle.ActiveDamage.EventId;

	// S28A-R1-02：仅在首次从转伤窗口进入 Apply 时执行扣血，期间保留 ActiveDamage 与 Damage 帧，
	// 待濒死求药/死亡/后置技能收尾后由栈顶路由回到本入口，精确弹出一次。
	if (!Battle.ActiveDamage.bWaitingApplyCompletion)
	{
		Battle.ActiveDamage.bWaitingApplyCompletion = true;
		Battle.TrySetResumeCursor(EventId, 1, OutError);

		FHeroKillDamageRequest Req;
		Req.SourceSeat = Battle.ActiveDamage.SourceSeat;
		Req.TargetSeat = Battle.ActiveDamage.FinalTargetSeat;
		Req.BaseDamage = Battle.ActiveDamage.BaseDamage;
		Req.SourceModifier = Battle.ActiveDamage.SourceModifier;
		Req.TargetModifier = Battle.ActiveDamage.TargetModifier;

		const uint64 PrevDyingEventId = Battle.Dying.bActive ? Battle.Dying.EventId : 0ULL;
		const uint64 PrevSkillTriggerEventId = Battle.SkillTrigger.bActive ? Battle.SkillTrigger.EventId : 0ULL;
		const bool bOk = Apply(Battle, Req, OutError);
		if (!bOk)
		{
			return false;
		}
		const bool bNewDyingStarted = (Battle.Dying.bActive && Battle.Dying.EventId != PrevDyingEventId);
		const bool bNewSkillTriggerStarted = (Battle.SkillTrigger.bActive && Battle.SkillTrigger.EventId != PrevSkillTriggerEventId);
		if (bNewDyingStarted || bNewSkillTriggerStarted || Battle.GetOpenRequest() != nullptr)
		{
			return true;
		}
	}

	// 收尾弹出 Damage 帧与 ActiveDamage（仅执行一次）。
	Battle.ActiveDamage.Reset();
	if (Battle.SuspendedDamages.Num() > 0)
	{
		Battle.ActiveDamage = Battle.SuspendedDamages.Pop();
	}
	if (Battle.EventStack.Num() >= 2 && Battle.EventStack.Last().EventId == EventId)
	{
		if (!Battle.TryPopChildEvent(OutError))
		{
			return false;
		}
		return Battle.ResumeTopFrame(OutError);
	}
	if (Battle.EventStack.Num() == 1 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}
	if (Battle.EventStack.Num() == 0 && !Battle.OpenRequest.bOpen && !Battle.bInternalFaulted && Battle.MatchOutcome == EHeroKillMatchOutcome::None)
	{
		const FHeroKillPlayerState* TurnOwner = Battle.FindPlayer(Battle.ActiveSeat);
		if (TurnOwner != nullptr && !TurnOwner->bAlive)
		{
			return Battle.HandleTurnOwnerDeathCleanup(OutError);
		}
	}
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}
