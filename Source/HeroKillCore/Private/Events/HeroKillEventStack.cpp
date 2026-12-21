// 版权与工程归属：HeroKill
// 职责：实现待确认意图、统一防重入响应预检与分发、跨挂起操作级事件预算、异常封口、事件栈与轮末终局。
// 依赖：HeroKillBattle.h、杀/伤害/锦囊续体头文件。
// 生命周期边界：预检失败零变更；提交后不可恢复失败立即内部故障封口；预算超限置 BudgetExceeded。

#include "Battle/HeroKillBattle.h"

#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Skills/HeroKillSkillExecutor.h"
#include "Skills/HeroKillVirtualCardConvert.h"

const FHeroKillEventFrame* FHeroKillBattle::GetEventFrame(int32 Index) const
{
	if (Index < 0 || Index >= EventStack.Num())
	{
		return nullptr;
	}
	return &EventStack[Index];
}

const FHeroKillDecisionRequest* FHeroKillBattle::GetOpenRequest() const
{
	return OpenRequest.bOpen ? &OpenRequest : nullptr;
}

bool FHeroKillBattle::TrySetPlayIntent(int32 Seat, int32 CardEntityId, int32 TargetSeat, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("选择出牌意图"), OutError))
	{
		return false;
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardEntityId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Seat))
	{
		OutError = TEXT("选中的实体牌不在当前行动方手牌中");
		return false;
	}
	PlayIntent.bActive = true;
	PlayIntent.ActorSeat = Seat;
	PlayIntent.CardEntityId = CardEntityId;
	PlayIntent.TargetSeat = TargetSeat;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryCancelPlayIntent(int32 Seat, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("取消出牌意图"), OutError))
	{
		return false;
	}
	if (!PlayIntent.bActive || PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可取消的出牌意图");
		return false;
	}
	// 取消只清掉意图本身。牌、次数和三路随机流都留在原处。
	PlayIntent = FHeroKillPlayIntent();
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryCommitPlayIntent(int32 Seat, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("正式提交出牌意图"), OutError))
	{
		return false;
	}
	if (!PlayIntent.bActive || PlayIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可提交的出牌意图");
		return false;
	}
	const int32 CardEntityId = PlayIntent.CardEntityId;
	TArray<int32> TargetSeats;
	if (PlayIntent.TargetSeat >= 0)
	{
		TargetSeats.Add(PlayIntent.TargetSeat);
	}
	if (!FHeroKillCardPlayDispatcher::TryPlayCard(*this, Seat, CardEntityId, TargetSeats, OutError))
	{
		return false;
	}
	PlayIntent = FHeroKillPlayIntent();
	return true;
}

bool FHeroKillBattle::TrySetActiveSkillIntent(
	int32 Seat,
	uint64 StableInstanceId,
	const TArray<int32>& CostEntityCardIds,
	int32 TargetSeat,
	FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("选择主动技能意图"), OutError))
	{
		return false;
	}
	const FHeroKillSkillInstance* Instance = SkillRegistry.Find(StableInstanceId);
	if (Instance == nullptr || Instance->OwnerSeat != Seat)
	{
		OutError = TEXT("选中的技能实例不存在或不属于当前行动方");
		return false;
	}
	const FHeroKillSkillDefinition* Def = FindSkillDefinition(Instance->DefId);
	if (Def == nullptr || !Def->bEnabled)
	{
		OutError = TEXT("选中的技能定义缺失或未启用");
		return false;
	}
	if (Def->TriggerMode != EHeroKillSkillTriggerMode::Active)
	{
		OutError = TEXT("只有主动技能可以在出牌阶段设置发动意图");
		return false;
	}
	FHeroKillSkillDefinition EffectiveDef;
	// 显式目标座位仅允许 INDEX_NONE（-1，表示无目标）或本局有效座位号，拒绝 -2 / 越界座位。
	if (TargetSeat != INDEX_NONE && !IsValidSeat(TargetSeat))
	{
		OutError = FString::Printf(TEXT("主动技能目标座位 %d 越界（允许 -1 表示无目标或 0..%d）"), TargetSeat, Players.Num() - 1);
		return false;
	}
	const FString ActiveTiming = TEXT("ActivePlayPhase");
	ResolveEffectiveSkillDefinition(*Instance, *Def, TargetSeat >= 0 ? TargetSeat : INDEX_NONE, EffectiveDef, &ActiveTiming);
	if (!FHeroKillSkillExecutor::ValidateExecutableEffects(EffectiveDef, OutError))
	{
		return false;
	}
	FHeroKillSkillRecheckContext Context;
	Context.Battle = this;
	Context.bHasTargetSeat = (TargetSeat >= 0);
	Context.TargetSeat = TargetSeat;
	Context.TriggerTiming = ActiveTiming;
	FHeroKillSkillSkip Skip;
	if (!SkillRegistry.TryRecheck(StableInstanceId, Context, Skip))
	{
		OutError = Skip.Reason.IsEmpty() ? TEXT("主动技能发动条件、限次或费用不满足") : Skip.Reason;
		return false;
	}
	if (FHeroKillVirtualCardConvert::IsConversionSkill(EffectiveDef))
	{
		if (!FHeroKillVirtualCardConvert::ValidatePrecheck(*this, Seat, EffectiveDef, CostEntityCardIds, TargetSeat, OutError))
		{
			return false;
		}
	}
	else if (!FHeroKillSkillExecutor::ValidateSkillCostCards(*this, Seat, EffectiveDef, CostEntityCardIds, OutError))
	{
		return false;
	}

	// 只记录待确认意图：不移牌、不扣费、不计次、不推进随机流。
	ActiveSkillIntent.bActive = true;
	ActiveSkillIntent.ActorSeat = Seat;
	ActiveSkillIntent.StableInstanceId = StableInstanceId;
	ActiveSkillIntent.CostEntityCardIds = CostEntityCardIds;
	ActiveSkillIntent.TargetSeat = TargetSeat;
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryCancelActiveSkillIntent(int32 Seat, FString& OutError)
{
	if (!EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("取消主动技能意图"), OutError))
	{
		return false;
	}
	if (!ActiveSkillIntent.bActive || ActiveSkillIntent.ActorSeat != Seat)
	{
		OutError = TEXT("没有可取消的主动技能意图");
		return false;
	}
	// 取消只清意图本身：费用牌、已用次数与三路随机流均保持原状。
	ActiveSkillIntent = FHeroKillActiveSkillIntent();
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryCommitActiveSkillIntent(int32 Seat, FString& OutError)
{
	const TArray<FHeroKillProbModifier> EmptyModifiers;
	return TryCommitActiveSkillIntent(Seat, EmptyModifiers, OutError);
}

bool FHeroKillBattle::TryCommitActiveSkillIntent(
	int32 Seat,
	const TArray<FHeroKillProbModifier>& Modifiers,
	FString& OutError)
{
	return FHeroKillSkillExecutor::TryCommitActiveSkill(*this, Seat, Modifiers, OutError);
}

void FHeroKillBattle::BeginRootOperation(const FString& RootCommand)
{
	if (!bOperationActive)
	{
		bOperationActive = true;
		CurrentOperationRootCommand = RootCommand;
		bCurrentRootCommandRecorded = false;
		CurrentOperationEventChain.Reset();
		CurrentOperationTriggerTrace.Reset();
		CurrentOperationInputs.Reset();
		TriggeredSkillDedupKeys.Reset();
		if (!RootCommand.IsEmpty())
		{
			CurrentOperationInputs.Add(RootCommand);
		}
	}
}

void FHeroKillBattle::RecordCommittedInput(const FString& Entry, bool bIsRootCommand)
{
	if (Entry.IsEmpty())
	{
		return;
	}
	// 无条件追加到本局输入历史，保留真实提交顺序，允许两个独立操作合法提交相同参数。
	BattleInputHistory.Add(Entry);
	if (bIsRootCommand)
	{
		bCurrentRootCommandRecorded = true;
		if (bOperationActive && CurrentOperationInputs.Num() == 0)
		{
			CurrentOperationInputs.Add(Entry);
		}
		return;
	}
	if (bOperationActive)
	{
		CurrentOperationInputs.Add(Entry);
	}
}

FString FHeroKillBattle::FormatQuotedStringList(const TArray<FString>& Items)
{
	FString Result;
	Result.AppendInt(Items.Num());
	Result.Append(TEXT(":["));
	for (int32 ItemIdx = 0; ItemIdx < Items.Num(); ++ItemIdx)
	{
		if (ItemIdx > 0)
		{
			Result.AppendChar(TEXT(','));
		}
		Result.AppendChar(TEXT('"'));
		const FString& Item = Items[ItemIdx];
		// 按 FString 实际长度逐字符转义，避免内嵌 U+0000 在 C 风格 %s 格式化中被截断。
		const int32 Length = Item.Len();
		for (int32 CharIdx = 0; CharIdx < Length; ++CharIdx)
		{
			const TCHAR Ch = Item[CharIdx];
			switch (Ch)
			{
			case TEXT('\\'):
				Result.Append(TEXT("\\\\"));
				break;
			case TEXT('"'):
				Result.Append(TEXT("\\\""));
				break;
			case TEXT('\r'):
				Result.Append(TEXT("\\r"));
				break;
			case TEXT('\n'):
				Result.Append(TEXT("\\n"));
				break;
			case TCHAR(0):
				Result.Append(TEXT("\\u0000"));
				break;
			default:
				Result.AppendChar(Ch);
				break;
			}
		}
		Result.AppendChar(TEXT('"'));
	}
	Result.AppendChar(TEXT(']'));
	return Result;
}

bool FHeroKillBattle::CheckEventBudget(int32 NeededEvents, FString& OutError)
{
	if (bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障封口状态：%s"), *InternalFaultReason);
		return false;
	}
	if (MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停");
		return false;
	}
	if (NeededEvents <= 0)
	{
		return true;
	}
	if (OperationEventCount + NeededEvents > EventStackBudget)
	{
		// 前置拦截：在移牌、扣血与抽随机数之前置 BudgetExceeded，封锁后续提交并锁定诊断快照。
		MatchOutcome = EHeroKillMatchOutcome::BudgetExceeded;
		OpenRequest.bOpen = false;

		BudgetDiagnostic = FHeroKillBudgetDiagnostic();
		BudgetDiagnostic.bValid = true;
		BudgetDiagnostic.BattleId = BattleId;
		BudgetDiagnostic.BattleSeed = BattleSeed;
		BudgetDiagnostic.ShuffleRngDraws = Rng.GetShuffleStream().GetRawDrawsConsumed();
		BudgetDiagnostic.SkillRngDraws = Rng.GetSkillStream().GetRawDrawsConsumed();
		BudgetDiagnostic.AiRngDraws = Rng.GetAiStream().GetRawDrawsConsumed();
		BudgetDiagnostic.ActiveSeat = ActiveSeat;
		BudgetDiagnostic.Phase = static_cast<uint8>(Phase);
		BudgetDiagnostic.OperationEventCount = OperationEventCount;
		BudgetDiagnostic.NeededEvents = NeededEvents;
		BudgetDiagnostic.EventStackBudget = EventStackBudget;
		BudgetDiagnostic.RootCommand = CurrentOperationRootCommand;
		BudgetDiagnostic.OperationEventChain = CurrentOperationEventChain;
		BudgetDiagnostic.TriggerEventTrace = CurrentOperationTriggerTrace;
		BudgetDiagnostic.OperationInputs = CurrentOperationInputs;
		BudgetDiagnostic.InputSequence = BattleInputHistory;
		if (const FHeroKillPlayerState* P0 = FindPlayer(0))
		{
			BudgetDiagnostic.Seat0Hp = P0->CurrentHp;
		}
		if (const FHeroKillPlayerState* P1 = FindPlayer(1))
		{
			BudgetDiagnostic.Seat1Hp = P1->CurrentHp;
		}
		BudgetDiagnostic.Seat0HandCount = Zones.GetHandCards(0).Num();
		BudgetDiagnostic.Seat1HandCount = Zones.GetHandCards(1).Num();
		BudgetDiagnostic.SeatHps.Reset(Players.Num());
		BudgetDiagnostic.SeatHandCounts.Reset(Players.Num());
		for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
		{
			BudgetDiagnostic.SeatHps.Add(Players[Seat].CurrentHp);
			BudgetDiagnostic.SeatHandCounts.Add(Zones.GetHandCards(Seat).Num());
		}
		BudgetDiagnostic.DrawPileCount = Zones.GetDrawPile().Num();
		BudgetDiagnostic.DiscardPileCount = Zones.GetDiscardPile().Num();
		// 仅当当前根命令尚未写入本局输入历史时（如根命令首次分配事件即超限，或判定推进尚未提交阶段切换）补录一次，
		// 避免跨挂起响应触发超限时重复追加根命令，也避免误吞两次同参数独立操作。
		if (!CurrentOperationRootCommand.IsEmpty() && !bCurrentRootCommandRecorded)
		{
			BudgetDiagnostic.InputSequence.Add(CurrentOperationRootCommand);
		}

		OutError = FString::Printf(
			TEXT("单次操作累计事件数（%d + %d）超过预算 %d，已暂停"),
			OperationEventCount,
			NeededEvents,
			EventStackBudget);
		return false;
	}
	return true;
}

bool FHeroKillBattle::TryAllocateEventId(uint64& OutEventId, FString& OutError)
{
	if (!CheckEventBudget(1, OutError))
	{
		return false;
	}
	bOperationActive = true;
	OperationEventCount += 1;
	OutEventId = NextEventId;
	NextEventId += 1ULL;
	CurrentOperationEventChain.Add(OutEventId);
	OutError.Reset();
	return true;
}

void FHeroKillBattle::EndRootOperation()
{
	if (EventStack.Num() == 0 && !OpenRequest.bOpen && MatchOutcome == EHeroKillMatchOutcome::None && !bInternalFaulted)
	{
		bOperationActive = false;
		bCurrentRootCommandRecorded = false;
		OperationEventCount = 0;
		CurrentOperationRootCommand.Reset();
		CurrentOperationEventChain.Reset();
		CurrentOperationTriggerTrace.Reset();
		CurrentOperationInputs.Reset();
		TriggeredSkillDedupKeys.Reset();
	}
}

void FHeroKillBattle::MarkInternalFault(const FString& Reason)
{
	bInternalFaulted = true;
	if (InternalFaultReason.IsEmpty())
	{
		InternalFaultReason = Reason.IsEmpty() ? TEXT("未命名内部故障") : Reason;
	}
	// 关闭当前挂起请求并清空待确认意图，阻止重复消费或后续推进；绝不伪装成规则平局。
	OpenRequest.bOpen = false;
	PlayIntent = FHeroKillPlayIntent();
	ActiveSkillIntent = FHeroKillActiveSkillIntent();
	if (EventStack.Num() > 0)
	{
		EventStack.Last().bSuspended = false;
	}
}

void FHeroKillBattle::CleanupDelayedBinding(int32 EntityCardId)
{
	DelayedBindings.RemoveAll([EntityCardId](const FHeroKillDelayedBinding& Item)
	{
		return Item.EntityCardId == EntityCardId;
	});
}

bool FHeroKillBattle::TrySuspendForDecision(
	int32 ResponderSeat,
	EHeroKillRequestKind Kind,
	uint64 SourceEventId,
	const TArray<FString>& AllowedActions,
	FString& OutError)
{
	if (bInternalFaulted)
	{
		OutError = FString::Printf(TEXT("对局已进入内部故障状态，不能挂起请求：%s"), *InternalFaultReason);
		return false;
	}
	if (MatchOutcome != EHeroKillMatchOutcome::None)
	{
		OutError = TEXT("对局已终局或已暂停，不能挂起请求");
		return false;
	}
	if (EventStack.Num() == 0)
	{
		OutError = TEXT("没有可挂起的事件帧");
		return false;
	}
	if (OpenRequest.bOpen)
	{
		OutError = TEXT("已有未完成的决策请求");
		return false;
	}
	if (!IsValidSeat(ResponderSeat))
	{
		OutError = FString::Printf(TEXT("响应座位 %d 不存在（有效范围 0..%d）"), ResponderSeat, Players.Num() - 1);
		return false;
	}
	if (SourceEventId == 0ULL || EventStack.Last().EventId != SourceEventId)
	{
		OutError = TEXT("挂起请求绑定的源事件号与栈顶事件不一致");
		return false;
	}
	EventStack.Last().bSuspended = true;
	OpenRequest = FHeroKillDecisionRequest();
	OpenRequest.bOpen = true;
	OpenRequest.BattleId = BattleId;
	OpenRequest.RequestSeq = NextRequestSeq;
	OpenRequest.ResponderSeat = ResponderSeat;
	OpenRequest.Kind = Kind;
	OpenRequest.SourceEventId = SourceEventId;
	OpenRequest.AllowedActions = AllowedActions;
	NextRequestSeq += 1ULL;
	OutError.Reset();
	return true;
}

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
		if (!Trick.bActive || Trick.bWaitingDamage || Trick.EventId != OpenRequest.SourceEventId
			|| Trick.Cursor < 0 || Trick.Cursor >= Trick.TargetSeats.Num())
		{
			OutError = TEXT("没有正在等待抵消的活动锦囊");
			return false;
		}
		if (Response.ChosenAction == TEXT("Nullify"))
		{
			const FHeroKillEntityCard* NullifyCard = Zones.FindEntityCard(Response.EntityCardId);
			if (NullifyCard == nullptr || NullifyCard->Location != FHeroKillCardLocation::MakeHand(Response.ResponderSeat))
			{
				OutError = TEXT("抵消牌不在当前响应者手牌中");
				return false;
			}
			// 空白名单明确拒绝交抵消牌；Resolve 仍可合法提交。
			if (Trick.NullifyCardIds.Num() == 0 || !Trick.NullifyCardIds.Contains(NullifyCard->CardId))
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
			// 与 ContinueAfterConfirmResponse 共用同一份当前触发器效果目标上下文执行确认前重验；
			// 若重验仍通过，则提前校验费用牌合法性（预检失败零变更，原请求保持打开以便重新提交）；
			// 若等待期间来源已失效/死亡/禁用/超限，则放行进入续体按规则安全跳过并推进队列，避免卡死。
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
		// 严格按请求开放字段校验，禁止响应通过额外字段改写已锁定目标或传入未开放分支。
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
	default:
		OutError = TEXT("当前挂起请求不是正式响应类型");
		return false;
	}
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
		bOk = FHeroKillTrickPlay::ContinueAfterResponse(*this, Response, OutError);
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

	EndRootOperation();
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryPushChildEvent(FString& OutError)
{
	if (EventStack.Num() == 0)
	{
		OutError = TEXT("没有父事件，不能压入子事件");
		return false;
	}
	uint64 ChildEventId = 0ULL;
	if (!TryAllocateEventId(ChildEventId, OutError))
	{
		return false;
	}
	FHeroKillEventFrame& Parent = EventStack.Last();
	FHeroKillEventFrame Child;
	Child.EventId = ChildEventId;
	Child.ParentEventId = Parent.EventId;
	Child.SavedParentCursor = Parent.ResumeCursor;
	Child.bRestoreParentOnPop = true;
	EventStack.Add(Child);
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TryPopChildEvent(FString& OutError)
{
	if (EventStack.Num() < 2)
	{
		OutError = TEXT("没有可出栈的子事件");
		return false;
	}
	const FHeroKillEventFrame Child = EventStack.Last();
	EventStack.Pop();
	if (Child.bRestoreParentOnPop)
	{
		// 只按压栈时保存的游标写回一次。子帧弹出后标志随之消失，不能再恢复第二遍。
		EventStack.Last().ResumeCursor = Child.SavedParentCursor;
	}
	OutError.Reset();
	return true;
}

bool FHeroKillBattle::TrySetResumeCursor(uint64 EventId, int32 Cursor, FString& OutError)
{
	for (FHeroKillEventFrame& Frame : EventStack)
	{
		if (Frame.EventId == EventId)
		{
			Frame.ResumeCursor = Cursor;
			OutError.Reset();
			return true;
		}
	}
	OutError = TEXT("找不到要改游标的事件");
	return false;
}

bool FHeroKillBattle::ApplyRecoverHp(int32 Seat, int32 NextHp, FString& OutError)
{
	FHeroKillPlayerState* Player = FindPlayerMutable(Seat);
	if (Player == nullptr)
	{
		OutError = TEXT("座位不存在");
		return false;
	}
	const int32 OldHp = Player->CurrentHp;
	if (!Player->TrySetCurrentHp(NextHp, OutError))
	{
		return false;
	}
	if (Player->CurrentHp != OldHp)
	{
		bRoundProgress = true;
	}
	return true;
}

EHeroKillMatchOutcome FHeroKillBattle::EvaluateRoundEnd() const
{
	if (MatchOutcome == EHeroKillMatchOutcome::BudgetExceeded)
	{
		return EHeroKillMatchOutcome::BudgetExceeded;
	}

	if (bTeamBattle)
	{
		// B83/C6：真人席阵亡立即判我方失败（优先于其余阵营全灭判定）。
		if (HumanSeat >= 0 && IsValidSeat(HumanSeat) && !Players[HumanSeat].bAlive)
		{
			return EHeroKillMatchOutcome::EnemyWin;
		}
		bool bAllyAlive = false;
		bool bEnemyAlive = false;
		for (const FHeroKillPlayerState& P : Players)
		{
			if (!P.bAlive) continue;
			if (P.Faction == EHeroKillBattleFaction::Ally) bAllyAlive = true;
			else bEnemyAlive = true;
		}
		if (!bAllyAlive && !bEnemyAlive)
		{
			return EHeroKillMatchOutcome::TieDeath;
		}
		if (bAllyAlive && !bEnemyAlive)
		{
			return EHeroKillMatchOutcome::AllyWin;
		}
		if (!bAllyAlive && bEnemyAlive)
		{
			return EHeroKillMatchOutcome::EnemyWin;
		}
	}
	else
	{
		int32 DeadCount = 0;
		int32 AliveSeat = -1;
		for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
		{
			const FHeroKillPlayerState* Player = FindPlayer(Seat);
			if (Player == nullptr || !Player->bAlive)
			{
				DeadCount += 1;
			}
			else
			{
				AliveSeat = Seat;
			}
		}
		if (DeadCount == Players.Num())
		{
			return EHeroKillMatchOutcome::TieDeath;
		}
		if (Players.Num() == 2 && DeadCount == 1)
		{
			return AliveSeat == 0 ? EHeroKillMatchOutcome::Seat0Win : EHeroKillMatchOutcome::Seat1Win;
		}
	}

	const bool bBothPilesEmpty = Zones.GetDrawPile().Num() == 0 && Zones.GetDiscardPile().Num() == 0;
	if (bBothPilesEmpty && !bRoundProgress)
	{
		return EHeroKillMatchOutcome::DrawExhausted;
	}
	if (CompletedRounds >= MaxRounds)
	{
		return EHeroKillMatchOutcome::DrawRoundLimit;
	}
	return EHeroKillMatchOutcome::None;
}
