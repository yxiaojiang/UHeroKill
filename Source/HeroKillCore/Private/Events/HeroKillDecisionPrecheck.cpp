// 版权与工程归属：HeroKill
// 职责：实现统一决策请求的只读预检（ValidateDecision），覆盖原有 6 类请求与 Step 28A 新增的判定、阶段、决斗、借刀、亮牌池与转伤请求。
// 依赖：HeroKillBattle.h、HeroKillSkillExecutor.h。
// 生命周期边界：任一校验失败立即返回 false，保证请求、牌区、体力、游标与随机流 100% 零变更。

#include "Battle/HeroKillBattle.h"

#include "Skills/HeroKillSkillExecutor.h"

bool FHeroKillBattle::ValidateDecision(const FHeroKillResponse& Response, FString& OutError) const
{
	// 只读预检：任一校验失败立即返回，保证请求、牌区、体力、游标与随机流 100% 零变更。
	if (bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障封口状态，拒绝响应：%s"), *InternalFaultReason);
		return false;
	}
	if (MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，拒绝响应");
		return false;
	}
	if (!OpenRequest.bOpen)
	{
		OutError = TEXT("没有待响应的请求，拒绝重复提交");
		return false;
	}
	if (EventStack.Num() == 0 || !EventStack.Last().bSuspended || EventStack.Last().EventId != OpenRequest.SourceEventId)
	{
		OutError = TEXT("挂起事件帧与当前待响应请求不一致");
		return false;
	}
	if (Response.BattleId != BattleId || Response.BattleId != OpenRequest.BattleId)
	{
		OutError = TEXT("对局号不匹配，拒绝旧局或他局回调");
		return false;
	}
	if (Response.RequestSeq != OpenRequest.RequestSeq)
	{
		OutError = TEXT("请求序号不匹配，拒绝过期或串号响应");
		return false;
	}
	if (Response.ResponderSeat != OpenRequest.ResponderSeat)
	{
		OutError = TEXT("不是指定响应方");
		return false;
	}
	if (Response.Kind != OpenRequest.Kind)
	{
		OutError = TEXT("响应类型与当前挂起请求不一致");
		return false;
	}
	if (!OpenRequest.AllowedActions.Contains(Response.ChosenAction))
	{
		OutError = TEXT("该动作不在允许列表中");
		return false;
	}

	switch (OpenRequest.Kind)
	{
	case EHeroKillRequestKind::StrikeDefend:
	{
		if (!Strike.bActive || Strike.EventId != OpenRequest.SourceEventId || FindPlayer(Strike.DefenderSeat) == nullptr)
		{
			OutError = TEXT("没有等待防御的活动进攻");
			return false;
		}
		if (Response.ChosenAction == TEXT("Defend"))
		{
			const FHeroKillEntityCard* DefenseCard = Zones.FindEntityCard(Response.EntityCardId);
			if (DefenseCard == nullptr || DefenseCard->Location != FHeroKillCardLocation::MakeHand(Response.ResponderSeat))
			{
				OutError = TEXT("防御牌不在目标手牌中");
				return false;
			}
			// 空白名单明确拒绝交牌类动作；Pass 仍可合法提交。
			if (Strike.ResponseCardIds.Num() == 0 || !Strike.ResponseCardIds.Contains(DefenseCard->CardId))
			{
				OutError = TEXT("这张牌不在当前进攻允许的防御白名单中");
				return false;
			}
		}
		return true;
	}
	case EHeroKillRequestKind::DyingRescue:
	{
		if (!Dying.bActive || Dying.EventId != OpenRequest.SourceEventId || FindPlayer(Dying.DyingSeat) == nullptr)
		{
			OutError = TEXT("没有正在进行的濒死求救");
			return false;
		}
		if (Response.ChosenAction == TEXT("Rescue"))
		{
			const FHeroKillEntityCard* RescueCard = Zones.FindEntityCard(Response.EntityCardId);
			if (RescueCard == nullptr || RescueCard->Location != FHeroKillCardLocation::MakeHand(Response.ResponderSeat))
			{
				OutError = TEXT("救援牌不在当前响应者手牌中");
				return false;
			}
			// 空白名单明确拒绝交救援牌；Pass 仍可合法提交。
			if (Dying.RescueCardIds.Num() == 0 || !Dying.RescueCardIds.Contains(RescueCard->CardId))
			{
				OutError = TEXT("这张牌不在本局共用救援牌名单中");
				return false;
			}
			// 提交前解析并校验局内定义的 Heal 参数，非法参数在预检阶段零变更拒绝。
			int32 HealAmount = 0;
			if (!TryResolveRescueHealAmount(RescueCard->CardId, HealAmount, OutError))
			{
				return false;
			}
		}
		return true;
	}
	case EHeroKillRequestKind::TrickNullify:
	{
		const bool bDelayedNullify = DelayedActive.bActive && DelayedActive.Stage == 0 && DelayedActive.EventId == OpenRequest.SourceEventId;
		if (!bDelayedNullify)
		{
			if (!Trick.bActive || Trick.bWaitingDamage || Trick.EventId != OpenRequest.SourceEventId
				|| Trick.Cursor < 0 || Trick.Cursor >= Trick.TargetSeats.Num())
			{
				OutError = TEXT("没有正在等待抵消的活动锦囊");
				return false;
			}
		}
		if (Response.ChosenAction == TEXT("Nullify"))
		{
			const FHeroKillEntityCard* NullifyCard = Zones.FindEntityCard(Response.EntityCardId);
			if (NullifyCard == nullptr || NullifyCard->Location != FHeroKillCardLocation::MakeHand(Response.ResponderSeat))
			{
				OutError = TEXT("抵消牌不在当前响应者手牌中");
				return false;
			}
			if (bDelayedNullify)
			{
				// S28A-R1-05：延时无懈同样必须校验抵消牌白名单，拒绝任意错牌并保证零消费。
				if (DelayedActive.NullifyCardIds.Num() == 0 || !DelayedActive.NullifyCardIds.Contains(NullifyCard->CardId))
				{
					OutError = TEXT("这张牌不在延时锦囊允许的无懈白名单中");
					return false;
				}
			}
			else if (Trick.NullifyCardIds.Num() == 0 || !Trick.NullifyCardIds.Contains(NullifyCard->CardId))
			{
				OutError = TEXT("这张牌不在当前锦囊允许的抵消白名单中");
				return false;
			}
		}
		return true;
	}
	case EHeroKillRequestKind::SelectTargetCard:
	{
		if (!SelectTarget.bActive || SelectTarget.EventId != OpenRequest.SourceEventId
			|| OpenRequest.TargetSeat != SelectTarget.TargetSeat)
		{
			OutError = TEXT("没有正在进行的目标选牌请求");
			return false;
		}
		if (Response.TargetZone != EHeroKillCardZone::Hand
			&& Response.TargetZone != EHeroKillCardZone::Equipment
			&& Response.TargetZone != EHeroKillCardZone::Judgment)
		{
			OutError = TEXT("选牌目标区域不合法（仅允许手牌区、装备区或判定区）");
			return false;
		}
		if (Response.TargetZone == EHeroKillCardZone::Hand)
		{
			const int32* ExpectedEntityId = SelectTarget.HandTokenToEntityId.Find(Response.TargetSlotOrEntityId);
			if (ExpectedEntityId == nullptr)
			{
				OutError = TEXT("暗手牌盲选令牌越界或无效");
				return false;
			}
			// 复验请求打开时锁定的同一实体牌仍在目标手牌区，避免同槽换牌误选另一张牌。
			const FHeroKillEntityCard* HandCard = Zones.FindEntityCard(*ExpectedEntityId);
			if (HandCard == nullptr || HandCard->Location != FHeroKillCardLocation::MakeHand(SelectTarget.TargetSeat))
			{
				OutError = TEXT("暗手牌候选已失效或已离开目标手牌区");
				return false;
			}
			return true;
		}

		// 明牌区域（装备区/判定区）：复验候选登记在案且实体仍在目标对应区域。
		const bool bListed = SelectTarget.Candidates.ContainsByPredicate([&Response](const FHeroKillSelectCandidate& Cand)
		{
			return Cand.Zone == Response.TargetZone && Cand.PublicEntityCardId == Response.TargetSlotOrEntityId;
		});
		if (!bListed)
		{
			OutError = TEXT("指定明牌实体不在本次允许选牌的候选列表中");
			return false;
		}
		const FHeroKillEntityCard* PublicCard = Zones.FindEntityCard(Response.TargetSlotOrEntityId);
		if (PublicCard == nullptr || PublicCard->Location.Zone != Response.TargetZone
			|| PublicCard->Location.OwnerSeat != SelectTarget.TargetSeat)
		{
			OutError = TEXT("指定明牌实体已离开目标区域");
			return false;
		}
		return true;
	}
	case EHeroKillRequestKind::SkillConfirm:
	{
		if (!SkillTrigger.bActive || !SkillTrigger.bWaitingConfirm || SkillTrigger.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有正在等待确认的可选技能请求");
			return false;
		}
		if (Response.ChosenAction == TEXT("Decline"))
		{
			if (Response.CostEntityCardIds.Num() > 0)
			{
				OutError = TEXT("放弃发动技能时不能提交费用牌");
				return false;
			}
			return true;
		}
		if (Response.ChosenAction == TEXT("Activate"))
		{
			const int32 Index = SkillTrigger.Cursor;
			FHeroKillSkillRecheckContext Context;
			FHeroKillSkillSkip Skip;
			if (FHeroKillSkillExecutor::TryBuildTriggerRecheckContext(*this, Index, Context)
				&& SkillTrigger.Queue.TryPrepareConfirm(Index, SkillRegistry, Context, Skip))
			{
				const FHeroKillSkillInstance* Instance = SkillRegistry.Find(OpenRequest.SkillInstanceId);
				const FHeroKillSkillDefinition* Def = (Instance != nullptr) ? FindSkillDefinition(Instance->DefId) : nullptr;
				if (Instance == nullptr || Def == nullptr)
				{
					OutError = TEXT("待确认技能实例或定义缺失");
					return false;
				}
				FHeroKillSkillDefinition EffectiveDef;
				ResolveEffectiveSkillDefinition(*Instance, *Def, Context.bHasTargetSeat ? Context.TargetSeat : INDEX_NONE, EffectiveDef,
					Context.TriggerTiming.IsEmpty() ? nullptr : &Context.TriggerTiming);
				if (!FHeroKillSkillExecutor::ValidateSkillCostCards(*this, Response.ResponderSeat, EffectiveDef, Response.CostEntityCardIds, OutError))
				{
					return false;
				}
			}
		}
		return true;
	}
	case EHeroKillRequestKind::SkillEffectTarget:
	{
		if (!SkillTrigger.bActive || !SkillTrigger.bWaitingEffectTarget || SkillTrigger.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有正在等待效果目标或分支选择的技能请求");
			return false;
		}
		if (OpenRequest.AllowedTargetSeats.Num() > 0)
		{
			if (!OpenRequest.AllowedTargetSeats.Contains(Response.ChosenTargetSeat))
			{
				OutError = TEXT("所选目标座位不在本次允许的效果目标列表中");
				return false;
			}
		}
		else if (Response.ChosenTargetSeat != -1)
		{
			OutError = TEXT("本次请求未开放目标选择，禁止改写目标座位");
			return false;
		}

		if (OpenRequest.AllowedBranches.Num() > 0)
		{
			if (!OpenRequest.AllowedBranches.Contains(Response.ChosenBranch))
			{
				OutError = TEXT("所选效果分支不在本次允许的分支列表中");
				return false;
			}
		}
		else if (!Response.ChosenBranch.IsEmpty())
		{
			OutError = TEXT("本次请求未开放分支选择，禁止传入额外分支");
			return false;
		}
		return true;
	}
	case EHeroKillRequestKind::JudgmentBeforeCancel:
	{
		if (!Judgment.bActive || Judgment.Step != 0 || Judgment.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有等待翻前取消的活动判定");
			return false;
		}
		return true;
	}
	case EHeroKillRequestKind::JudgmentModify:
	{
		if (!Judgment.bActive || Judgment.Step != 2 || Judgment.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有等待改判的活动判定");
			return false;
		}
		if (Response.ChosenAction == TEXT("Modify"))
		{
			// S28A-R1-06：按“持有者座位 + 独立来源标识”做实例级校验与去重（同席多来源独立，异席同名不冲突）。
			const FString EffectiveSourceId = !Response.ChosenBranch.IsEmpty()
				? Response.ChosenBranch
				: OpenRequest.JudgmentModifySourceId;
			const FString SourceKey = MakeJudgmentModifySourceKey(Response.ResponderSeat, EffectiveSourceId);
			if (Judgment.ModifiedSources.Contains(SourceKey))
			{
				OutError = TEXT("本次判定该持有者的此独立来源已改判过一次，禁止重复改判");
				return false;
			}
			if (Judgment.bHasExplicitModifySources
				&& !Response.ChosenBranch.IsEmpty()
				&& !OpenRequest.JudgmentModifySourceId.IsEmpty()
				&& Response.ChosenBranch != OpenRequest.JudgmentModifySourceId)
			{
				OutError = FString::Printf(
					TEXT("当前询问的改判来源为 %s，拒绝提交不匹配的来源 %s"),
					*OpenRequest.JudgmentModifySourceId,
					*Response.ChosenBranch);
				return false;
			}
			const FHeroKillEntityCard* ModCard = Zones.FindEntityCard(Response.EntityCardId);
			if (ModCard == nullptr
				|| (ModCard->Location != FHeroKillCardLocation::MakeHand(Response.ResponderSeat)
					&& (ModCard->Location.Zone != EHeroKillCardZone::Equipment || ModCard->Location.OwnerSeat != Response.ResponderSeat)))
			{
				OutError = TEXT("改判牌不在响应者的手牌区或装备区");
				return false;
			}
		}
		return true;
	}
	case EHeroKillRequestKind::PhaseChoice:
	{
		if (!TurnPhaseCont.bActive || TurnPhaseCont.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有等待选择的阶段挂起窗口");
			return false;
		}
		if (OpenRequest.AllowedTargetSeats.Num() > 0
			&& Response.ChosenAction == TEXT("EndSelect")
			&& !OpenRequest.AllowedTargetSeats.Contains(Response.ChosenTargetSeat))
		{
			OutError = TEXT("结束阶段选人目标不在允许列表中");
			return false;
		}
		return true;
	}
	case EHeroKillRequestKind::DuelRespond:
	{
		if (!Trick.bActive || Trick.Mode != EHeroKillTrickMode::Duel || Trick.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有等待出杀响应的活动决斗");
			return false;
		}
		if (Response.ChosenAction == TEXT("PlayStrike"))
		{
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(Response.EntityCardId);
			if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Response.ResponderSeat))
			{
				OutError = TEXT("决斗响应牌不在手牌中");
				return false;
			}
			if (Trick.StrikeCardIds.Num() > 0 && !Trick.StrikeCardIds.Contains(Card->CardId))
			{
				OutError = TEXT("该牌不在决斗允许响应的杀类白名单中");
				return false;
			}
		}
		return true;
	}
	case EHeroKillRequestKind::BorrowAttackRespond:
	{
		if (!Trick.bActive || Trick.Mode != EHeroKillTrickMode::BorrowKnife || Trick.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有等待响应的活动借刀杀人");
			return false;
		}
		if (Response.ChosenAction == TEXT("Attack"))
		{
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(Response.EntityCardId);
			if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Response.ResponderSeat))
			{
				OutError = TEXT("借刀响应攻击牌不在手牌中");
				return false;
			}
			if (Trick.StrikeCardIds.Num() > 0 && !Trick.StrikeCardIds.Contains(Card->CardId))
			{
				OutError = TEXT("该牌不在借刀允许的攻击牌白名单中");
				return false;
			}
		}
		return true;
	}
	case EHeroKillRequestKind::PoolSelectCard:
	{
		if (!Trick.bActive || Trick.Mode != EHeroKillTrickMode::HarvestPool || Trick.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有等待选牌的活动亮牌池");
			return false;
		}
		if (!Trick.PoolCardIds.Contains(Response.EntityCardId) || !OpenRequest.PoolCardIds.Contains(Response.EntityCardId))
		{
			OutError = TEXT("所选实体牌不在当前公开亮牌池中");
			return false;
		}
		return true;
	}
	case EHeroKillRequestKind::TransferDamageRespond:
	{
		if (!ActiveDamage.bActive || ActiveDamage.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有等待整笔转伤询问的活动伤害");
			return false;
		}
		if (Response.ChosenAction == TEXT("Transfer"))
		{
			const FHeroKillPlayerState* NewTarget = FindPlayer(Response.ChosenTargetSeat);
			if (NewTarget == nullptr || !NewTarget->bAlive || Response.ChosenTargetSeat == ActiveDamage.FinalTargetSeat)
			{
				OutError = TEXT("转伤目标不存在、已死亡或与当前目标相同");
				return false;
			}
		}
		return true;
	}
	case EHeroKillRequestKind::TakeSettlementCard:
	{
		if (!DelayedActive.bActive || DelayedActive.EventId != OpenRequest.SourceEventId)
		{
			OutError = TEXT("没有等待取牌的延时结算窗口");
			return false;
		}
		if (Response.ChosenAction == TEXT("TakeCard"))
		{
			const TArray<int32> StillThere = Zones.GetSettlementCardsByEvent(DelayedActive.EventId);
			if (!StillThere.Contains(Response.EntityCardId))
			{
				OutError = TEXT("要取得的牌已不在该延时事件的结算区");
				return false;
			}
		}
		return true;
	}
	default:
		OutError = TEXT("当前挂起请求不是正式响应类型");
		return false;
	}
}
