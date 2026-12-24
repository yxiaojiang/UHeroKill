// 版权与工程归属：HeroKill
// 职责：实现 Step M4 攻防命中与目标转移子系统（28C-08 全部 12 行、B222/B273、B76/B289、N2 非终局底牌收尾与 M2-D02 杀白名单诊断）。
// 依赖：HKBattleFlowKernel.h、HKPrecheckService.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKStrikeFlowInternal
{
	static EHeroKillCardColor DeriveStrikeColor(
		const FHKBattleFlowKernel& Kernel,
		const FHeroKillCardZoneManager& Zones,
		const FHKStrikeActionInput& Input,
		bool bAllowOverride)
	{
		if (bAllowOverride && Input.bUseOverrideColor)
		{
			return Input.OverrideColor;
		}
		if (Input.BackingCardIds.Num() == 0)
		{
			return EHeroKillCardColor::None;
		}
		EHeroKillCardColor FirstColor = EHeroKillCardColor::None;
		for (int32 i = 0; i < Input.BackingCardIds.Num(); ++i)
		{
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(Input.BackingCardIds[i]);
			if (!Card)
			{
				return EHeroKillCardColor::None;
			}
			const EHeroKillCardSuit EffSuit = Kernel.QueryEffectiveSuit(Input.AttackerSeat, *Card);
			const EHeroKillCardColor Cur = FHeroKillCardAttributeRules::DeriveColorFromSuit(EffSuit);
			if (i == 0)
			{
				FirstColor = Cur;
			}
			else if (Cur != FirstColor)
			{
				// 芦叶枪一红一黑合成无色杀
				return EHeroKillCardColor::None;
			}
		}
		return FirstColor;
	}

	static bool IsCardAllowedByWhitelist(const FString& CardId, const TArray<FString>& Whitelist, EHKCardRole NativeRole)
	{
		if (Whitelist.Num() == 0)
		{
			return NativeRole == EHKCardRole::Dodge;
		}
		for (const FString& Allowed : Whitelist)
		{
			if (Allowed.Len() == CardId.Len() && Allowed.Equals(CardId, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	}
}

bool FHKBattleFlowKernel::TryBeginStrike(const FHKStrikeActionInput& Input, uint64& OutRootEventId, FString& OutError)
{
	return BeginStrikeInternal(Input, false, OutRootEventId, OutError);
}

bool FHKBattleFlowKernel::BeginStrikeInternal(const FHKStrikeActionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法发起攻击");
		return false;
	}
	if (!bInternalCall && IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (OpenRequest.bOpen)
	{
		OutError = TEXT("存在未结清开放请求，禁止并发发起新攻击");
		return false;
	}
	if (!IsSeatAlive(Input.AttackerSeat))
	{
		OutError = TEXT("攻击发起席非法或已阵亡");
		return false;
	}

	// 响应杀（决斗/烽火）仅用于响应，不消耗出杀额度、不开启独立攻击链。
	if (Input.UsageKind == EHKStrikeUsageKind::DuelResponse || Input.UsageKind == EHKStrikeUsageKind::GroupTrickResponse)
	{
		OutError = TEXT("响应杀不得通过主动攻击链入口发起，仅用于响应窗口");
		return false;
	}

	// R1-02：主动出杀必须校验当前处于出牌阶段且发起者为回合归属席。
	if (Input.UsageKind == EHKStrikeUsageKind::ActivePlay)
	{
		if (CurrentPhase != EHeroKillTurnPhase::Play)
		{
			OutError = TEXT("非出牌阶段禁止主动出杀");
			return false;
		}
		if (Input.AttackerSeat != TurnOwnerSeat)
		{
			OutError = TEXT("非当前回合归属席禁止主动出杀");
			return false;
		}
	}

	const bool bIsRestrictedExtra = (Input.UsageKind == EHKStrikeUsageKind::CollateralEmbed
		|| Input.UsageKind == EHKStrikeUsageKind::CounterStrike
		|| Input.UsageKind == EHKStrikeUsageKind::FollowupSlash
		|| Input.UsageKind == EHKStrikeUsageKind::FinishOffSlash);
	if (bIsRestrictedExtra && Input.TargetSeats.Num() != 1)
	{
		OutError = TEXT("借刀/反击/追杀/补刀等受限额外攻击禁止扩目标，必须精确指定 1 名目标");
		return false;
	}

	// B289 绝击豁免仅限具备真实能力授权的单目标攻击，禁止普通攻击自报或多目标使用。
	const FHKSeatCombatProfile AttProfile = GetProfile(Input.AttackerSeat);
	if (Input.bB289SingleTargetExempt && (!AttProfile.bHasB289SingleTargetExempt || Input.TargetSeats.Num() != 1))
	{
		OutError = TEXT("B289 豁免仅限具备授权能力的单目标攻击，禁止普通或多目标攻击使用");
		return false;
	}

	if (Input.EffectiveCardId.IsEmpty())
	{
		OutError = TEXT("攻击逻辑牌 EffectiveCardId 不能为空，写前零副作用拒绝");
		return false;
	}

	// 校验目标上限与底牌牌种/多底牌转化/零底牌授权来源。
	const int32 AllowedMaxTargets = bIsRestrictedExtra ? 1 : FMath::Max(1, AttProfile.MaxStrikeTargets);
	if (Input.TargetSeats.Num() > AllowedMaxTargets)
	{
		OutError = FString::Printf(TEXT("目标数量 %d 超过当前允许上限 %d"), Input.TargetSeats.Num(), AllowedMaxTargets);
		return false;
	}
	if (Input.BackingCardIds.Num() == 1)
	{
		const FHeroKillEntityCard* C = Zones.FindEntityCard(Input.BackingCardIds[0]);
		if (!C)
		{
			OutError = TEXT("攻击底牌不存在");
			return false;
		}
		if (!IsCardAuthorizedForRole(Input.AttackerSeat, *C, EHKCardRole::Strike, Input.SourceKey, !Input.SourceKey.IsEmpty()))
		{
			OutError = TEXT("单底牌非杀牌且未获合法转化来源授权");
			return false;
		}
		if (const FHKCardEffectParamOverride* Ov = CardEffectParamsByCardId.Find(C->CardId))
		{
			if (!Ov->bEnabled)
			{
				OutError = TEXT("攻击牌定义已禁用，写前零副作用拒绝");
				return false;
			}
		}
	}
	else if (Input.BackingCardIds.Num() >= 2)
	{
		if (!IsConvertSourceAuthorizedForRole(Input.AttackerSeat, Input.SourceKey, EHKCardRole::Strike))
		{
			OutError = TEXT("多底牌合杀必须提供已授权转化为杀的能力来源");
			return false;
		}
	}

	// 执行支付前只读预检（C01/A01/M01）：模拟移出虎符/武器/进攻马后重验额度与距离。
	FHKPaymentPrecheckInput PreIn;
	PreIn.ActorSeat = Input.AttackerSeat;
	PreIn.bIsPlayPhase = (CurrentPhase == EHeroKillTurnPhase::Play);
	PreIn.bIsStrikeIntent = (Input.UsageKind == EHKStrikeUsageKind::ActivePlay);
	PreIn.bRequireAttackRange = !Input.bIgnoreDistance;
	PreIn.StrikesUsedThisTurn = StrikesUsedThisTurn;
	PreIn.BaseStrikeLimit = 1;
	PreIn.MinTargets = 1;
	PreIn.MaxTargets = AllowedMaxTargets;
	PreIn.TargetSeats = Input.TargetSeats;
	PreIn.BackingCardIds = Input.BackingCardIds;
	PreIn.CostCardIds = Input.CostCardIds;
	PreIn.SourceKey = Input.SourceKey;
	PreIn.EffectiveCardId = Input.EffectiveCardId;
	PreIn.TriggeringEquipEntityId = Input.TriggeringEquipEntityId;
	PreIn.AllowedZeroBackingSourceKeys = AttProfile.AuthorizedZeroBackingSources;

	const FHKPaymentPrecheckResult PreRes = FHKPrecheckService::CheckUseEligibility(Players, Zones, EquipRulesByCardId, PreIn);
	if (!PreRes.bValid)
	{
		OutError = PreRes.RejectReason;
		return false;
	}

	const bool bIsNewRoot = !bInternalCall;
	const uint64 ParentEv = bIsNewRoot ? 0ULL : (FrameStack.Num() > 0 ? FrameStack.Last().EventId : CurrentRootEventId);

	// 写前构造逻辑牌批次并预演：在改状态、压帧、扣杀额度前先校验逻辑牌元数据与完整监听窗预算。
	const uint64 PreviewStrikeEvId = NextEventId;
	FHKCardMoveWriteInput PreviewMoveIn;
	PreviewMoveIn.BattleId = BattleId;
	PreviewMoveIn.RootEventId = bIsNewRoot ? PreviewStrikeEvId : CurrentRootEventId;
	PreviewMoveIn.ParentEventId = ParentEv;
	PreviewMoveIn.EventId = PreviewStrikeEvId;
	PreviewMoveIn.BusinessBatchId = NextBatchId;
	PreviewMoveIn.CommitSeq = NextCommitSeq;
	PreviewMoveIn.ActorSeat = Input.AttackerSeat;
	PreviewMoveIn.TurnOwnerSeat = TurnOwnerSeat;
	PreviewMoveIn.Reason = EHKCardMoveReason::UseCard;
	PreviewMoveIn.ReasonTag = TEXT("StrikeUse");
	FHKLogicalCardMeta Logical;
	Logical.LogicalCardId = PreviewStrikeEvId;
	Logical.EffectiveCardId = Input.EffectiveCardId;
	Logical.SourceKey = Input.SourceKey;
	Logical.bIsConversion = !Input.SourceKey.IsEmpty() || Input.BackingCardIds.Num() > 1;
	Logical.bIsZeroBacking = (Input.BackingCardIds.Num() == 0);
	Logical.OrderedBackingCardIds = Input.BackingCardIds;
	PreviewMoveIn.LogicalCard = Logical;
	for (int32 CardId : Input.BackingCardIds)
	{
		const FHeroKillEntityCard* C = Zones.FindEntityCard(CardId);
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = C->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeSettlement(PreviewStrikeEvId);
		PreviewMoveIn.BatchRequest.Items.Add(Item);
	}
	for (int32 CostId : Input.CostCardIds)
	{
		const FHeroKillEntityCard* C = Zones.FindEntityCard(CostId);
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CostId;
		Item.FromLocation = C->Location;
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		PreviewMoveIn.BatchRequest.Items.Add(Item);
	}

	bool bMoveNeedsWin = false;
	if (!PreviewCardMoveNeedsWindow(PreviewMoveIn, true, bMoveNeedsWin, OutError))
	{
		return false;
	}

	if (bIsNewRoot)
	{
		const FString WlStr = EncodeWhitelistForDiagnostic(TEXT("Responses="), Input.AllowedResponseCardIds);
		const FString Cmd = FString::Printf(TEXT("BeginStrike(Attacker=%d,Card=%s,%s)"),
			Input.AttackerSeat, *Input.EffectiveCardId, *WlStr);
		if (!BeginFreshRootScope(Cmd, { WlStr }, false, OutError, false))
		{
			return false;
		}
	}

	const int32 NeededSlots = 1 + (bMoveNeedsWin ? 1 : 0);
	if (!TryReserveBudgetSlots(NeededSlots, TEXT("StrikeBeginPreReserve"), OutError))
	{
		return false;
	}

	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FStrikeContext& Ctx = StrikePool.Acquire(PoolIdx, PoolGen);
	Ctx.Input = Input;
	const FString StrikeDefKey = (Input.BackingCardIds.Num() == 1 && Zones.FindEntityCard(Input.BackingCardIds[0]))
		? Zones.FindEntityCard(Input.BackingCardIds[0])->CardId : Input.EffectiveCardId;
	if (const FHKCardEffectParamOverride* Param = CardEffectParamsByCardId.Find(StrikeDefKey))
	{
		if (Param->Damage > 0)
		{
			Ctx.Input.BaseDamage = Param->Damage;
		}
	}
	const bool bAllowColorOverride = IsConvertSourceAuthorizedForRole(Input.AttackerSeat, Input.SourceKey, EHKCardRole::Strike);
	Ctx.EffectiveColor = HKStrikeFlowInternal::DeriveStrikeColor(*this, Zones, Input, bAllowColorOverride);

	uint64 StrikeEvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::StrikeAttack, ParentEv, PoolIdx, PoolGen, true, StrikeEvId, OutError, true, bIsNewRoot))
	{
		if (bMoveNeedsWin) ReleaseReservedBudgetSlots(1);
		return false;
	}
	LastAttackEventId = StrikeEvId;
	OutRootEventId = StrikeEvId;
	bAnyProgressThisRound = true;

	if (Input.UsageKind == EHKStrikeUsageKind::ActivePlay)
	{
		++StrikesUsedThisTurn;
	}

	if (FStrikeContext* LiveCtx = StrikePool.Find(PoolIdx, PoolGen))
	{
		LockStrikeTargetSnapshots(*LiveCtx);
	}

	PreviewMoveIn.RootEventId = CurrentRootEventId;
	PreviewMoveIn.ParentEventId = ParentEv;
	PreviewMoveIn.EventId = StrikeEvId;
	PreviewMoveIn.BusinessBatchId = NextBatchId++;
	PreviewMoveIn.CommitSeq = NextCommitSeq++;
	PreviewMoveIn.LogicalCard->LogicalCardId = StrikeEvId;
	for (FHeroKillCardMoveItem& It : PreviewMoveIn.BatchRequest.Items)
	{
		if (It.ToLocation.Zone == EHeroKillCardZone::Settlement)
		{
			It.ToLocation = FHeroKillCardLocation::MakeSettlement(StrikeEvId);
		}
	}
	FHKCardMoveWriteResult MoveRes;
	if (!CommitCardMove(MoveTemp(PreviewMoveIn), true, MoveRes, OutError, bMoveNeedsWin))
	{
		return false;
	}

	if (bIsNewRoot)
	{
		const EHKStepOutcome Adv = Advance();
		if (Adv == EHKStepOutcome::Faulted)
		{
			OutError = Diagnostic.Reason;
			return false;
		}
	}
	return true;
}

void FHKBattleFlowKernel::LockStrikeTargetSnapshots(FStrikeContext& Ctx)
{
	Ctx.Targets.Reset();
	const FHKSeatCombatProfile AttProfile = GetProfile(Ctx.Input.AttackerSeat);
	for (int32 Seat : Ctx.Input.TargetSeats)
	{
		FHKStrikeTargetItem Item;
		Item.TargetItemId = NextTargetItemId++;
		Item.OriginalTargetSeat = Seat;
		Item.CurrentTargetSeat = Seat;
		Item.TransferVisitedSeats.Add(Seat);
		Item.RequiredDodgeCount = Ctx.Input.bIsThreeAxe ? 2 : FMath::Max(1, Ctx.Input.RequiredDodgeCount);
		Item.BaseDamage = Ctx.Input.bIsThreeAxe ? 2 : FMath::Max(1, Ctx.Input.BaseDamage);
		Item.bIsThreeAxeStrike = Ctx.Input.bIsThreeAxe;
		Item.bIgnoreArmor = Ctx.Input.bIgnoreArmor;
		Item.bB289SurviveSourceDeath = Ctx.Input.bB289SingleTargetExempt;
		// 首人响应前按指定时快照锁定所有目标的豹头结果，禁止轮到下一人时才读取其变化后的手牌数。
		if (AttProfile.bHasBaoTouSnapshot && Zones.GetHandCards(Seat).Num() <= AttProfile.BaoTouHandThreshold)
		{
			Item.bSnapshotForceHit = true;
		}
		EvaluateStrikeTargetDefenseMarks(Ctx, Item);
		Ctx.Targets.Add(MoveTemp(Item));
	}
	Ctx.bTargetsLocked = true;
}

void FHKBattleFlowKernel::EvaluateStrikeTargetDefenseMarks(FStrikeContext& Ctx, FHKStrikeTargetItem& Item)
{
	const FHKSeatCombatProfile AttProfile = GetProfile(Ctx.Input.AttackerSeat);
	const FHKSeatCombatProfile TgtProfile = GetProfile(Item.CurrentTargetSeat);

	Item.bPrecisionForceHit = false;
	Item.bNegatedByColorShield = false;

	// 强命优先序：豹头快照 / 按张强命（刺秦红/红杀反击）→ 精准 → 适用颜色盾（无色跳过双盾）。
	const bool bAlreadyForceHit = Item.bSnapshotForceHit || Ctx.Input.bForceHitByCard;
	if (bAlreadyForceHit)
	{
		return;
	}
	if (AttProfile.bHasPrecision)
	{
		if (AttProfile.bPrecisionSucceeds)
		{
			Item.bPrecisionForceHit = true;
			return;
		}
	}
	if (Ctx.EffectiveColor == EHeroKillCardColor::Red && TgtProfile.bHasRedStrikeShield)
	{
		Item.bNegatedByColorShield = true;
	}
	else if (Ctx.EffectiveColor == EHeroKillCardColor::Black && TgtProfile.bHasBlackStrikeShield)
	{
		Item.bNegatedByColorShield = true;
	}
}

EHKStepOutcome FHKBattleFlowKernel::StepStrikeFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const uint64 FrameParentId = FrameStack[FrameIdx].ParentEventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FStrikeContext* Ctx = StrikePool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepStrikeFrame"), TEXT("攻击帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}

	if (FrameStack[FrameIdx].bHasChildResult)
	{
		const uint64 ChildEv = FrameStack[FrameIdx].ChildResultEventId;
		const bool bChildOk = FrameStack[FrameIdx].bChildSucceeded;
		const int32 ChildVal = FrameStack[FrameIdx].ChildNumericValue;
		FrameStack[FrameIdx].bHasChildResult = false;

		if (Ctx->bWaitingArmorJudge && ChildEv == Ctx->ActiveArmorJudgeEventId)
		{
			Ctx->bWaitingArmorJudge = false;
			Ctx->ActiveArmorJudgeEventId = 0ULL;
			FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
			Item.bArmorTriedThisOpportunity = true;
			if (bChildOk && ChildVal == static_cast<int32>(EHKJudgmentOutcome::Matched))
			{
				++Item.ProvidedDodgeCount;
				Item.bArmorTriedThisOpportunity = false;
				ExecutionLog.Add(FString::Printf(TEXT("StrikeArmorDodgeSuccess:Target=%d:Count=%d"), Item.CurrentTargetSeat, Item.ProvidedDodgeCount));
			}
			else
			{
				ExecutionLog.Add(FString::Printf(TEXT("StrikeArmorDodgeFail:Target=%d:Outcome=%d"), Item.CurrentTargetSeat, ChildVal));
			}
		}
		else if (Ctx->ActivePreventDiscardEventId != 0ULL && ChildEv == Ctx->ActivePreventDiscardEventId)
		{
			Ctx->ActivePreventDiscardEventId = 0ULL;
			Ctx->Targets[Ctx->CurrentTargetIdx].Outcome = EHKStrikeTargetOutcome::HitPrevented;
			++Ctx->CurrentTargetIdx;
			Ctx->bMenShenChecked = false;
			Ctx->bChenYuChecked = false;
			Ctx->bA07DispatchedForCurrent = false;
		}
		else if (Ctx->ActiveDamageEventId != 0ULL && ChildEv == Ctx->ActiveDamageEventId)
		{
			Ctx->ActiveDamageEventId = 0ULL;
			Ctx->Targets[Ctx->CurrentTargetIdx].Outcome = EHKStrikeTargetOutcome::HitDamaged;
			++Ctx->CurrentTargetIdx;
			Ctx->bMenShenChecked = false;
			Ctx->bChenYuChecked = false;
			Ctx->bA07DispatchedForCurrent = false;
		}
	}

	while (!Ctx->bA02Dispatched && Ctx->A02Cursor < Ctx->Targets.Num())
	{
		const FHKStrikeTargetItem TItem = Ctx->Targets[Ctx->A02Cursor++];
		const int32 AttSeatVal = Ctx->Input.AttackerSeat;
		const FString EffCardVal = Ctx->Input.EffectiveCardId;
		FHKFactParticipants AP;
		AP.ActorSeat = AttSeatVal;
		AP.AffectedSeat = TItem.CurrentTargetSeat;
		AP.TargetItemId = TItem.TargetItemId;
		FString A02Err;
		if (!PublishSingleFact(EHKAtomicMoment::A02, EHKUnitKind::PerTargetItem, TItem.TargetItemId, AP, 1, EffCardVal, FrameParentId, FrameEventId, 0ULL, true, true, A02Err))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
		Ctx = StrikePool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
	}
	Ctx->bA02Dispatched = true;

	while (Ctx->CurrentTargetIdx < Ctx->Targets.Num())
	{
		FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];

		if (!IsSeatAlive(Ctx->Input.AttackerSeat) && !Item.bB289SurviveSourceDeath)
		{
			Item.Outcome = EHKStrikeTargetOutcome::SkippedByRule;
			++Ctx->CurrentTargetIdx;
			continue;
		}
		if (!IsSeatAlive(Item.CurrentTargetSeat))
		{
			Item.Outcome = EHKStrikeTargetOutcome::SkippedByRule;
			++Ctx->CurrentTargetIdx;
			Ctx->bMenShenChecked = false;
			Ctx->bChenYuChecked = false;
			continue;
		}

		if (!Ctx->bMenShenChecked)
		{
			Ctx->bMenShenChecked = true;
			int32 MenShenSeat = INDEX_NONE;
			for (int32 Off = 0; Off < SeatCount; ++Off)
			{
				const int32 S = GetSeatOffsetOrder(TurnOwnerSeat, Off);
				if (S == Item.CurrentTargetSeat || S == Ctx->Input.AttackerSeat || !IsSeatAlive(S))
				{
					continue;
				}
				const FHKSeatCombatProfile Prof = GetProfile(S);
				if (Prof.MenShenProtectedSeat == Item.CurrentTargetSeat)
				{
					MenShenSeat = S;
					break;
				}
			}
			if (MenShenSeat != INDEX_NONE)
			{
				Item.CurrentTargetSeat = MenShenSeat;
				Item.TransferVisitedSeats.Add(MenShenSeat);
				const FHKSeatCombatProfile AttProfile = GetProfile(Ctx->Input.AttackerSeat);
				Item.bSnapshotForceHit = (AttProfile.bHasBaoTouSnapshot && Zones.GetHandCards(MenShenSeat).Num() <= AttProfile.BaoTouHandThreshold);
				EvaluateStrikeTargetDefenseMarks(*Ctx, Item);
				ExecutionLog.Add(FString::Printf(TEXT("MenShenMandatoryTakeover:Item=%llu:NewTarget=%d"), Item.TargetItemId, MenShenSeat));
			}
		}

		if (!Ctx->bChenYuChecked)
		{
			Ctx->bChenYuChecked = true;
			if (GetProfile(Item.CurrentTargetSeat).bHasChenYuTransfer)
			{
				Ctx->bWaitingDecision = true;
				OpenFlowRequest(FrameEventId, Item.CurrentTargetSeat, EHKFlowRequestKind::StrikeTargetTransfer, true, TEXT("ChenYuTransfer"), {});
				return EHKStepOutcome::WaitingInput;
			}
		}

		if (Item.bNegatedByColorShield)
		{
			Item.Outcome = EHKStrikeTargetOutcome::NegatedByShield;
			ExecutionLog.Add(FString::Printf(TEXT("StrikeNegatedByShield:Item=%llu:Target=%d"), Item.TargetItemId, Item.CurrentTargetSeat));
			++Ctx->CurrentTargetIdx;
			Ctx->bMenShenChecked = false;
			Ctx->bChenYuChecked = false;
			continue;
		}

		const bool bForceHit = Item.bSnapshotForceHit || Item.bPrecisionForceHit || Ctx->Input.bForceHitByCard;
		if (!bForceHit && Item.ProvidedDodgeCount < Item.RequiredDodgeCount)
		{
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, Item.CurrentTargetSeat, EHKFlowRequestKind::StrikeDodge, true, TEXT("StrikeDodge"), {});
			return EHKStepOutcome::WaitingInput;
		}

		if (!bForceHit && Item.ProvidedDodgeCount >= Item.RequiredDodgeCount)
		{
			if (!Ctx->bWaitingAfterDodgeChoice && (Ctx->Input.bAllowFollowupOnFullDodge || Ctx->Input.bAllowForceHitOnFullDodge) && IsSeatAlive(Ctx->Input.AttackerSeat))
			{
				Ctx->bWaitingAfterDodgeChoice = true;
				Ctx->bWaitingDecision = true;
				OpenFlowRequest(FrameEventId, Ctx->Input.AttackerSeat, EHKFlowRequestKind::StrikeAfterDodgeChoice, true, TEXT("AfterFullDodgeChoice"), {});
				return EHKStepOutcome::WaitingInput;
			}
			Item.Outcome = EHKStrikeTargetOutcome::FullyDodged;
			Ctx->bWaitingAfterDodgeChoice = false;
			++Ctx->CurrentTargetIdx;
			Ctx->bMenShenChecked = false;
			Ctx->bChenYuChecked = false;
			continue;
		}

		if (Ctx->Input.bEnablePreventReplace && !Ctx->bWaitingPreventConfirm && !Item.bDamagePreventedLocked && IsSeatAlive(Ctx->Input.AttackerSeat))
		{
			const int32 TotalTargetCards = Zones.GetHandCards(Item.CurrentTargetSeat).Num()
				+ Zones.GetAllEquipmentCards(Item.CurrentTargetSeat).Num()
				+ Zones.GetJudgmentCards(Item.CurrentTargetSeat).Num();
			if (TotalTargetCards > 0)
			{
				Ctx->bWaitingPreventConfirm = true;
				Ctx->bWaitingDecision = true;
				OpenFlowRequest(FrameEventId, Ctx->Input.AttackerSeat, EHKFlowRequestKind::DamagePreventConfirm, true, TEXT("B437PreventReplace"), {});
				return EHKStepOutcome::WaitingInput;
			}
		}

		int32 FinalDmg = Item.BaseDamage + Item.SourceDamageBonus;
		if (Item.bIsThreeAxeStrike)
		{
			FinalDmg = FMath::Max(0, 2 - Item.ProvidedDodgeCount) + Item.SourceDamageBonus;
		}
		if (FinalDmg <= 0)
		{
			Item.Outcome = EHKStrikeTargetOutcome::FullyDodged;
			++Ctx->CurrentTargetIdx;
			Ctx->bMenShenChecked = false;
			Ctx->bChenYuChecked = false;
			continue;
		}

		if (!Ctx->bA07DispatchedForCurrent)
		{
			Ctx->bA07DispatchedForCurrent = true;
			FHKFactParticipants HitP;
			HitP.ActorSeat = Ctx->Input.AttackerSeat;
			HitP.AffectedSeat = Item.CurrentTargetSeat;
			HitP.TargetItemId = Item.TargetItemId;
			FString HitErr;
			if (!PublishSingleFact(EHKAtomicMoment::A07, EHKUnitKind::PerTargetItem, Item.TargetItemId, HitP, FinalDmg, TEXT("StrikeHit"), FrameParentId, FrameEventId, 0ULL, true, true, HitErr))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId))
			{
				return EHKStepOutcome::PushedChild;
			}
			Ctx = StrikePool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
		}
		FHKDamageInput DmgIn;
		DmgIn.SourceSeat = Ctx->Input.AttackerSeat;
		DmgIn.TargetSeat = Ctx->Targets[Ctx->CurrentTargetIdx].CurrentTargetSeat;
		DmgIn.Category = EHKDamageCategory::Strike;
		DmgIn.BaseAmount = FinalDmg;
		DmgIn.BackingCardIds = Ctx->Input.BackingCardIds;
		DmgIn.ParentEventId = FrameEventId;
		uint64 DmgEvId = 0ULL;
		FString Err;
		if (!BeginDamageInternal(DmgIn, true, DmgEvId, Err))
		{
			return EHKStepOutcome::Faulted;
		}
		Ctx = StrikePool.Find(PoolIdx, PoolGen);
		if (!Ctx) return EHKStepOutcome::Faulted;
		Ctx->ActiveDamageEventId = DmgEvId;
		Ctx->bWaitingPreventConfirm = false;
		return EHKStepOutcome::PushedChild;
	}

	// N2 非终局底牌合法收尾：只回收仍归属本攻击 EventId 的结算区底牌（已被取走的不误弃）。
	if (!FrameStack[FrameIdx].bExitCleaned)
	{
		FrameStack[FrameIdx].bExitCleaned = true;
		const int32 AttSeatVal = Ctx->Input.AttackerSeat;
		FString Err;
		if (!RecycleSettlementCardsForEvent(FrameEventId, AttSeatVal, Err, true))
		{
			return EHKStepOutcome::Faulted;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
		if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			return EHKStepOutcome::PushedChild;
		}
	}
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleStrikeDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("攻击帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FStrikeContext* Ctx = StrikePool.Find(PoolIdx, PoolGen);
	if (!Ctx || !Ctx->Targets.IsValidIndex(Ctx->CurrentTargetIdx)) { OutError = TEXT("攻击帧池槽或目标索引无效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::StrikeTargetTransfer)
	{
		if (Sub.bAccept)
		{
			const int32 NewTarget = Sub.ChosenTargetSeat;
			if (!IsSeatAlive(NewTarget) || NewTarget == Ctx->Input.AttackerSeat)
			{
				OutError = TEXT("目标转移对象非法或已阵亡");
				return false;
			}
			FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
			if (Item.TransferVisitedSeats.Contains(NewTarget))
			{
				OutError = TEXT("拒绝循环转移至已访问过的目标席位");
				return false;
			}
			for (int32 idx = 0; idx < Ctx->Targets.Num(); ++idx)
			{
				if (idx != Ctx->CurrentTargetIdx && Ctx->Targets[idx].CurrentTargetSeat == NewTarget)
				{
					OutError = TEXT("沉鱼禁止将目标转入本攻击已锁定的其他目标席位");
					return false;
				}
			}

			const FHKSeatCombatProfile RespProf = GetProfile(Sub.ResponderSeat);
			TSet<int32> ExcludedPayCards;
			const FHeroKillEntityCard* PayCard = nullptr;
			if (RespProf.bChenYuRequiresCard || Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				PayCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
				if (!PayCard || PayCard->Location.OwnerSeat != Sub.ResponderSeat
					|| (PayCard->Location.Zone != EHeroKillCardZone::Hand && PayCard->Location.Zone != EHeroKillCardZone::Equipment))
				{
					OutError = TEXT("沉鱼转移必须支付本人一张合法手牌或装备牌，保留原请求");
					return false;
				}
				ExcludedPayCards.Add(PayCard->EntityCardId);
			}
			int32 EffRange = 1; bool bUnlim = false; int32 RemQ = 0;
			FHKPrecheckService::QueryAttackRangeAndStrikeQuota(Zones, EquipRulesByCardId, Sub.ResponderSeat, ExcludedPayCards, 1, 0, EffRange, bUnlim, RemQ);
			const int32 Dist = FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, EquipRulesByCardId, Sub.ResponderSeat, NewTarget, ExcludedPayCards);
			if (Dist == INDEX_NONE || Dist > EffRange)
			{
				OutError = TEXT("沉鱼模拟支付后新目标不在沉鱼发动者真实攻击范围内，保留原请求");
				return false;
			}

			if (PayCard != nullptr)
			{
				FHKCardMoveWriteInput PayIn;
				PayIn.BattleId = BattleId;
				PayIn.RootEventId = CurrentRootEventId;
				PayIn.ParentEventId = FrameEventId;
				PayIn.EventId = NextEventId++;
				PayIn.BusinessBatchId = NextBatchId++;
				PayIn.CommitSeq = NextCommitSeq++;
				PayIn.ActorSeat = Sub.ResponderSeat;
				PayIn.TurnOwnerSeat = TurnOwnerSeat;
				PayIn.Reason = EHKCardMoveReason::CostPayment;
				PayIn.ReasonTag = TEXT("ChenYuTransferCost");
				FHeroKillCardMoveItem MIt;
				MIt.EntityCardId = PayCard->EntityCardId;
				MIt.FromLocation = PayCard->Location;
				MIt.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
				PayIn.BatchRequest.Items.Add(MIt);
				FHKCardMoveWriteResult PayRes;
				if (!CommitCardMove(MoveTemp(PayIn), true, PayRes, OutError))
				{
					return false;
				}
				Ctx = StrikePool.Find(PoolIdx, PoolGen);
				if (!Ctx) return false;
			}

			FHKStrikeTargetItem& LiveItem = Ctx->Targets[Ctx->CurrentTargetIdx];
			LiveItem.CurrentTargetSeat = NewTarget;
			LiveItem.TransferVisitedSeats.Add(NewTarget);
			const FHKSeatCombatProfile AttProfile = GetProfile(Ctx->Input.AttackerSeat);
			LiveItem.bSnapshotForceHit = (AttProfile.bHasBaoTouSnapshot && Zones.GetHandCards(NewTarget).Num() <= AttProfile.BaoTouHandThreshold);
			EvaluateStrikeTargetDefenseMarks(*Ctx, LiveItem);
			Ctx->bChenYuChecked = false;
			ExecutionLog.Add(FString::Printf(TEXT("StrikeTargetTransferred:Item=%llu:NewTarget=%d"), LiveItem.TargetItemId, NewTarget));
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::StrikeDodge)
	{
		FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Item.RequiredDodgeCount = Item.ProvidedDodgeCount;
			Item.bSnapshotForceHit = true;
			return true;
		}

		if (Sub.bUseArmorZeroBacking)
		{
			if (Item.bIgnoreArmor)
			{
				OutError = TEXT("鱼肠剑无视防具，禁止发动防具判定");
				return false;
			}
			if (!GetProfile(Item.CurrentTargetSeat).bHasArmorDodgeJudge)
			{
				OutError = TEXT("目标未装备防具或国色来源");
				return false;
			}
			if (Item.bArmorTriedThisOpportunity)
			{
				OutError = TEXT("本次需闪机会已尝试过防具判定，禁止重复翻判");
				return false;
			}
			const int32 JudgeSeatVal = Item.CurrentTargetSeat;
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;

			FHKJudgmentInput JIn;
			JIn.JudgeSeat = JudgeSeatVal;
			JIn.ReasonTag = TEXT("ArmorDodgeJudge");
			JIn.RequiredColor = EHeroKillCardColor::Red;
			JIn.ParentEventId = FrameEventId;
			uint64 JudgeEv = 0ULL;
			if (!BeginJudgmentInternal(JIn, true, JudgeEv, OutError))
			{
				return false;
			}
			Ctx = StrikePool.Find(PoolIdx, PoolGen);
			if (!Ctx) return false;
			Ctx->bWaitingArmorJudge = true;
			Ctx->ActiveArmorJudgeEventId = JudgeEv;
			return true;
		}

		const FHeroKillEntityCard* DodgeCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
		if (!DodgeCard || (DodgeCard->Location.Zone != EHeroKillCardZone::Hand && (!Sub.bUseVirtualConvert || DodgeCard->Location.Zone != EHeroKillCardZone::Equipment))
			|| DodgeCard->Location.OwnerSeat != Item.CurrentTargetSeat)
		{
			OutError = TEXT("所选闪牌不在目标合法牌区中");
			return false;
		}
		const bool bAllowedByConvert = Sub.bUseVirtualConvert
			&& IsCardAuthorizedForRole(Item.CurrentTargetSeat, *DodgeCard, EHKCardRole::Dodge, Sub.ChosenActionKey, true);
		const bool bAllowedNative = !Sub.bUseVirtualConvert
			&& HKStrikeFlowInternal::IsCardAllowedByWhitelist(DodgeCard->CardId, Ctx->Input.AllowedResponseCardIds, ResolveNativeCardRole(DodgeCard->CardId));
		if (!bAllowedByConvert && !bAllowedNative)
		{
			OutError = TEXT("所选牌不满足本次攻击合法响应白名单且无授权转化来源，保持请求挂起");
			return false;
		}

		const int32 TargetSeatVal = Item.CurrentTargetSeat;
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		++Item.ProvidedDodgeCount;
		Item.bArmorTriedThisOpportunity = false;

		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId;
		MoveIn.RootEventId = CurrentRootEventId;
		MoveIn.ParentEventId = FrameEventId;
		MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++;
		MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.ActorSeat = TargetSeatVal;
		MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::RespondCard;
		MoveIn.ReasonTag = TEXT("StrikeDodgeHand");
		FHKLogicalCardMeta DodgeMeta;
		DodgeMeta.LogicalCardId = MoveIn.EventId;
		DodgeMeta.EffectiveCardId = TEXT("CARD_DODGE");
		DodgeMeta.OrderedBackingCardIds = { DodgeCard->EntityCardId };
		MoveIn.LogicalCard = DodgeMeta;
		FHeroKillCardMoveItem MItem;
		MItem.EntityCardId = DodgeCard->EntityCardId;
		MItem.FromLocation = DodgeCard->Location;
		MItem.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveIn.BatchRequest.Items.Add(MItem);

		FHKCardMoveWriteResult MoveRes;
		return CommitCardMove(MoveTemp(MoveIn), true, MoveRes, OutError);
	}

	if (Sub.Kind == EHKFlowRequestKind::StrikeAfterDodgeChoice)
	{
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			return true;
		}
		if (Sub.ChosenActionKey == TEXT("FollowupSlash") && Ctx->Input.bAllowFollowupOnFullDodge)
		{
			FHKStrikeActionInput FollowIn;
			FollowIn.AttackerSeat = Ctx->Input.AttackerSeat;
			FollowIn.UsageKind = EHKStrikeUsageKind::FollowupSlash;
			FollowIn.TargetSeats = { Ctx->Targets[Ctx->CurrentTargetIdx].CurrentTargetSeat };
			FollowIn.bIgnoreDistance = true;
			if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				const FHeroKillEntityCard* FCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
				if (!FCard || FCard->Location.Zone != EHeroKillCardZone::Hand || FCard->Location.OwnerSeat != Ctx->Input.AttackerSeat
					|| !IsCardAuthorizedForRole(Ctx->Input.AttackerSeat, *FCard, EHKCardRole::Strike, Sub.bUseVirtualConvert ? Sub.ChosenActionKey : TEXT(""), Sub.bUseVirtualConvert))
				{
					OutError = TEXT("追杀所选牌不在手牌或非合法杀牌，保留原请求");
					return false;
				}
				FollowIn.BackingCardIds = { Sub.ChosenEntityCardId };
			}
			else
			{
				const FHKSeatCombatProfile AttProf = GetProfile(Ctx->Input.AttackerSeat);
				if (!AttProf.AuthorizedZeroBackingSources.Contains(TEXT("FollowupSlash")))
				{
					OutError = TEXT("追杀未提供实体杀牌且无授权零底牌来源，保留原请求");
					return false;
				}
				FollowIn.SourceKey = TEXT("FollowupSlash");
			}

			const FHKDecisionRequest SavedReq = OpenRequest;
			const EHKFlowRequestKind SavedFlowKind = OpenFlowRequestKind;
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;

			uint64 NewEv = 0ULL;
			if (!BeginStrikeInternal(FollowIn, true, NewEv, OutError))
			{
				if (Outcome == EHKBattleOutcome::InProgress)
				{
					OpenRequest = SavedReq;
					OpenFlowRequestKind = SavedFlowKind;
					if (FStrikeContext* RefCtx = StrikePool.Find(PoolIdx, PoolGen))
					{
						RefCtx->bWaitingDecision = true;
					}
				}
				return false;
			}
			// 追杀会向 StrikePool 申请槽位并可能扩容，必须按索引与世代重新获取上下文。
			if (FStrikeContext* RefCtx = StrikePool.Find(PoolIdx, PoolGen))
			{
				RefCtx->Targets[RefCtx->CurrentTargetIdx].Outcome = EHKStrikeTargetOutcome::FullyDodged;
				RefCtx->bWaitingAfterDodgeChoice = false;
				++RefCtx->CurrentTargetIdx;
				RefCtx->bMenShenChecked = false;
				RefCtx->bChenYuChecked = false;
			}
			return true;
		}
		if (Sub.ChosenActionKey == TEXT("ForceHit") && Ctx->Input.bAllowForceHitOnFullDodge)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
			Item.bSnapshotForceHit = true;
			Item.SourceDamageBonus += Ctx->Input.ForceHitExtraDamage;
			Ctx->bWaitingAfterDodgeChoice = false;
			ExecutionLog.Add(FString::Printf(TEXT("StrikeForceHitSameAttack:Event=%llu:Bonus=%d"), FrameEventId, Item.SourceDamageBonus));
			return true;
		}
		OutError = TEXT("未知的闪避后动作选项，零副作用拒绝并保留原请求");
		return false;
	}

	if (Sub.Kind == EHKFlowRequestKind::DamagePreventConfirm)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		if (!Sub.bAccept)
		{
			return true;
		}
		FHKStrikeTargetItem& Item = Ctx->Targets[Ctx->CurrentTargetIdx];
		Item.bDamagePreventedLocked = true;
		const int32 AttSeatVal = Ctx->Input.AttackerSeat;
		const int32 TgtSeatVal = Item.CurrentTargetSeat;
		const int32 MaxDiscVal = FMath::Max(1, Ctx->Input.PreventReplaceMaxDiscard);

		int32 SDIdx = INDEX_NONE;
		uint32 SDGen = 0U;
		FSeqDiscardContext& SD = SeqDiscardPool.Acquire(SDIdx, SDGen);
		SD.ActorSeat = AttSeatVal;
		SD.TargetSeat = TgtSeatVal;
		SD.MaxCount = MaxDiscVal;
		uint64 SDEv = 0ULL;
		if (!PushFrame(EHKFlowFrameKind::SequentialDiscard, FrameEventId, SDIdx, SDGen, true, SDEv, OutError))
		{
			return false;
		}
		if (FStrikeContext* RefCtx = StrikePool.Find(PoolIdx, PoolGen))
		{
			RefCtx->ActivePreventDiscardEventId = SDEv;
		}
		return true;
	}

	OutError = TEXT("攻击帧未识别的请求种类");
	return false;
}
