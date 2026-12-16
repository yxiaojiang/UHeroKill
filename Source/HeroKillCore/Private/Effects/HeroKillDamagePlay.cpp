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
	if (!FHeroKillStrikePlay::TryCompleteAfterDamage(Battle, OutError))
	{
		return false;
	}
	if (bDamageRootOwned && Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == DamageRootEventId)
	{
		Battle.EventStack.Pop();
	}
	if (Battle.Trick.bWaitingDamage && !FHeroKillTrickPlay::ContinueAfterDamage(Battle, OutError))
	{
		return false;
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

	if (!Battle.TryPopChildEvent(OutError))
	{
		return false;
	}
	Battle.Dying.Reset();
	if (bDispatchPostDamage)
	{
		// 子事件已经把父游标精确恢复一次。伤害后事件属于父事件后续，死亡离场不派发。
		if (!DispatchPostDamage(Battle, DamageSourceSeat, DyingSeat, OutError))
		{
			return false;
		}
		if (Battle.SkillTrigger.bActive)
		{
			// 救回后若挂起在子时点，伤害收尾仍归最外层伤害后队列，不能随内层续体弹出而丢失。
			auto& DamageQueue = Battle.ParentSkillTriggerStack.IsEmpty()
				? Battle.SkillTrigger : Battle.ParentSkillTriggerStack[0];
			DamageQueue.bResumeDamageParentOnFinish = true;
			DamageQueue.bResumeDamageRootOwned = bDamageRootOwned;
			DamageQueue.ResumeDamageRootEventId = DamageRootEventId;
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
	bool bSomeoneDead = false;
	for (int32 Seat = 0; Seat < 2; ++Seat)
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
	Battle.MatchOutcome = Battle.EvaluateRoundEnd();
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
	if (Battle.Dying.bActive)
	{
		OutError = TEXT("已有未结束的濒死求救");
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
	if (!Battle.TryPushChildEvent(OutError))
	{
		return false;
	}
	Battle.Dying.bActive = true;
	Battle.Dying.DamageSourceSeat = Request.SourceSeat;
	Battle.Dying.DyingSeat = Request.TargetSeat;
	Battle.Dying.EventId = Battle.EventStack.Last().EventId;
	Battle.Dying.ConsecutivePasses = 0;
	// 统一从本局 CardsById 生成共用可救援牌名单，覆盖杀、锦囊等所有伤害入口。
	Battle.Dying.RescueCardIds = Battle.GetSharedRescueCardIds();
	Battle.Dying.AskSeat = (Battle.ActiveSeat == 0 || Battle.ActiveSeat == 1) ? Battle.ActiveSeat : 0;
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
		DyingPlayer->ApplyResolutionHp(NextHp, true);
		Battle.bRoundProgress = true;
		Battle.Dying.ConsecutivePasses = 0;
		if (NextHp > 0)
		{
			return FinishParent(Battle, true, OutError);
		}
		Battle.Dying.AskSeat = (Responder + 1) % 2;
		return AskRescue(Battle, OutError);
	}

	// Pass：累计连续放弃次数；一圈无人救回时严格按“清区 → 判死亡 → 写终局 → 收尾父事件”顺序执行。
	Battle.Dying.ConsecutivePasses += 1;
	if (Battle.Dying.ConsecutivePasses >= 2)
	{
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

	Battle.Dying.AskSeat = (Responder + 1) % 2;
	return AskRescue(Battle, OutError);
}
