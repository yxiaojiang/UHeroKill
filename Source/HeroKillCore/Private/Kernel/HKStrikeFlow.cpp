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

	static bool IsCardAllowedByWhitelist(const FString& CardId, const TArray<FString>& Whitelist)
	{
		if (Whitelist.Num() == 0)
		{
			return CardId.Contains(TEXT("DODGE")) || CardId.Contains(TEXT("SHAN"));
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
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法发起攻击");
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
		if (!IsCardAuthorizedForRole(Input.AttackerSeat, *C, TEXT("Strike"), Input.SourceKey, !Input.SourceKey.IsEmpty()))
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
		if (Input.SourceKey.IsEmpty() || !AttProfile.AuthorizedConvertSources.Contains(Input.SourceKey))
		{
			OutError = TEXT("多底牌合杀必须提供已授权的转化能力来源");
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

	const bool bIsNewRoot = (FrameStack.Num() == 0);
	const uint64 ParentEv = bIsNewRoot ? 0ULL : FrameStack.Last().EventId;

	// 写前构造逻辑牌批次并预演：在改状态、压帧、扣杀额度前先校验逻辑牌元数据与完整监听窗预算。
	const uint64 PreviewStrikeEvId = NextEventId;
	FHKCardMoveWriteInput PreviewMoveIn;
	PreviewMoveIn.BattleId = BattleId;
	PreviewMoveIn.RootEventId = bIsNewRoot ? PreviewStrikeEvId : CurrentRootEventId;
	PreviewMoveIn.ParentEventId = PreviewStrikeEvId;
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
		ResetDiagnosticAndCommand(Cmd, { WlStr });
	}

	const int32 NeededSlots = 1 + (bMoveNeedsWin ? 1 : 0);
	if (!TryReserveBudgetSlots(NeededSlots, TEXT("StrikeBeginPreReserve"), OutError))
	{
		return false;
	}

	FStrikeContext Ctx;
	Ctx.bActive = true;
	Ctx.Input = Input;
	// 消费局内牌定义伤害覆盖（如 CARD_DEMO_STRIKE Damage 1 -> 2），使真实杀派发响应数据定义变更。
	const FString StrikeDefKey = (Input.BackingCardIds.Num() == 1 && Zones.FindEntityCard(Input.BackingCardIds[0]))
		? Zones.FindEntityCard(Input.BackingCardIds[0])->CardId : Input.EffectiveCardId;
	if (const FHKCardEffectParamOverride* Param = CardEffectParamsByCardId.Find(StrikeDefKey))
	{
		if (Param->Damage > 0)
		{
			Ctx.Input.BaseDamage = Param->Damage;
		}
	}
	const bool bAllowColorOverride = !Input.SourceKey.IsEmpty() && AttProfile.AuthorizedConvertSources.Contains(Input.SourceKey);
	Ctx.EffectiveColor = HKStrikeFlowInternal::DeriveStrikeColor(*this, Zones, Input, bAllowColorOverride);
	const int32 PoolIdx = StrikePool.Add(MoveTemp(Ctx));

	uint64 StrikeEvId = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::StrikeAttack, ParentEv, PoolIdx, true, StrikeEvId, OutError, true))
	{
		if (bMoveNeedsWin) ReleaseReservedBudgetSlots(1);
		return false;
	}
	if (bMoveNeedsWin)
	{
		ReleaseReservedBudgetSlots(1);
	}
	LastAttackEventId = StrikeEvId;
	OutRootEventId = StrikeEvId;
	bAnyProgressThisRound = true;

	if (Input.UsageKind == EHKStrikeUsageKind::ActivePlay)
	{
		++StrikesUsedThisTurn;
	}

	// 先锁定目标列表项号与指定时快照（豹头快照），再经唯一写点提交底牌/零底牌逻辑用牌产出 C03。
	LockStrikeTargetSnapshots(StrikePool[PoolIdx]);

	PreviewMoveIn.RootEventId = CurrentRootEventId;
	PreviewMoveIn.ParentEventId = StrikeEvId;
	PreviewMoveIn.EventId = StrikeEvId;
	PreviewMoveIn.BusinessBatchId = NextBatchId++;
	PreviewMoveIn.CommitSeq = NextCommitSeq++;
	PreviewMoveIn.LogicalCard->LogicalCardId = StrikeEvId;
	FHKCardMoveWriteResult MoveRes;
	if (!CommitCardMove(MoveTemp(PreviewMoveIn), true, MoveRes, OutError))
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

EHKStepOutcome FHKBattleFlowKernel::StepStrikeFrame(FFlowFrame& Frame)
{
	FStrikeContext& Ctx = StrikePool[Frame.PoolIndex];
	if (Ctx.bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}

	// 消费子帧结果（防具判定 / 顺次双弃 / 真实伤害）
	if (Frame.bHasChildResult)
	{
		const uint64 ChildEv = Frame.ChildResultEventId;
		const bool bChildOk = Frame.bChildSucceeded;
		const int32 ChildVal = Frame.ChildNumericValue;
		Frame.bHasChildResult = false;

		if (Ctx.bWaitingArmorJudge && ChildEv == Ctx.ActiveArmorJudgeEventId)
		{
			Ctx.bWaitingArmorJudge = false;
			Ctx.ActiveArmorJudgeEventId = 0ULL;
			FHKStrikeTargetItem& Item = Ctx.Targets[Ctx.CurrentTargetIdx];
			Item.bArmorTriedThisOpportunity = true;
			// R1-06：强类型判定结果校验，仅 Matched(1) 计虚闪成功；翻前取消(2)/双空无牌(3)/翻黑(0) 绝不计成功。
			if (bChildOk && ChildVal == static_cast<int32>(EHKJudgmentOutcome::Matched))
			{
				// 虚闪判定成功（无底牌），进入下一次需闪并重置防具尝试标志。
				++Item.ProvidedDodgeCount;
				Item.bArmorTriedThisOpportunity = false;
				ExecutionLog.Add(FString::Printf(TEXT("StrikeArmorDodgeSuccess:Target=%d:Count=%d"), Item.CurrentTargetSeat, Item.ProvidedDodgeCount));
			}
			else
			{
				ExecutionLog.Add(FString::Printf(TEXT("StrikeArmorDodgeFail:Target=%d:Outcome=%d"), Item.CurrentTargetSeat, ChildVal));
			}
		}
		else if (Ctx.ActivePreventDiscardEventId != 0ULL && ChildEv == Ctx.ActivePreventDiscardEventId)
		{
			Ctx.ActivePreventDiscardEventId = 0ULL;
			Ctx.Targets[Ctx.CurrentTargetIdx].Outcome = EHKStrikeTargetOutcome::HitPrevented;
			++Ctx.CurrentTargetIdx;
			Ctx.bMenShenChecked = false;
			Ctx.bChenYuChecked = false;
			Ctx.bA07DispatchedForCurrent = false;
		}
		else if (Ctx.ActiveDamageEventId != 0ULL && ChildEv == Ctx.ActiveDamageEventId)
		{
			Ctx.ActiveDamageEventId = 0ULL;
			Ctx.Targets[Ctx.CurrentTargetIdx].Outcome = EHKStrikeTargetOutcome::HitDamaged;
			++Ctx.CurrentTargetIdx;
			Ctx.bMenShenChecked = false;
			Ctx.bChenYuChecked = false;
			Ctx.bA07DispatchedForCurrent = false;
		}
	}

	// 逐目标项发布 A02 指定目标事实并开放真实监听窗。
	while (!Ctx.bA02Dispatched && Ctx.A02Cursor < Ctx.Targets.Num())
	{
		const FHKStrikeTargetItem& TItem = Ctx.Targets[Ctx.A02Cursor++];
		FHKFactParticipants AP;
		AP.ActorSeat = Ctx.Input.AttackerSeat;
		AP.AffectedSeat = TItem.CurrentTargetSeat;
		AP.TargetItemId = TItem.TargetItemId;
		FString A02Err;
		if (!PublishSingleFact(EHKAtomicMoment::A02, EHKUnitKind::PerTargetItem, TItem.TargetItemId, AP, 1, Ctx.Input.EffectiveCardId, Frame.EventId, Frame.EventId, 0ULL, true, true, A02Err))
		{
			return EHKStepOutcome::Faulted;
		}
		if (FrameStack.Last().EventId != Frame.EventId)
		{
			return EHKStepOutcome::PushedChild;
		}
	}
	Ctx.bA02Dispatched = true;

	// 推进逐目标结算
	while (Ctx.CurrentTargetIdx < Ctx.Targets.Num())
	{
		FHKStrikeTargetItem& Item = Ctx.Targets[Ctx.CurrentTargetIdx];

		// B76：发起者中途阵亡即停后续目标（预留 B289 单项特例，终局始终优先）。
		if (!IsSeatAlive(Ctx.Input.AttackerSeat) && !Item.bB289SurviveSourceDeath)
		{
			Item.Outcome = EHKStrikeTargetOutcome::SkippedByRule;
			++Ctx.CurrentTargetIdx;
			continue;
		}
		if (!IsSeatAlive(Item.CurrentTargetSeat))
		{
			Item.Outcome = EHKStrikeTargetOutcome::SkippedByRule;
			++Ctx.CurrentTargetIdx;
			Ctx.bMenShenChecked = false;
			Ctx.bChenYuChecked = false;
			continue;
		}

		// Step A1: 门神接管（仅按依法绑定的保护关系强制接管，不走未绑定盟友任选；接管后继续核验沉鱼）。
		if (!Ctx.bMenShenChecked)
		{
			Ctx.bMenShenChecked = true;
			int32 MenShenSeat = INDEX_NONE;
			for (int32 Off = 0; Off < SeatCount; ++Off)
			{
				const int32 S = GetSeatOffsetOrder(TurnOwnerSeat, Off);
				if (S == Item.CurrentTargetSeat || S == Ctx.Input.AttackerSeat || !IsSeatAlive(S))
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
				// B272~276：已绑定保护关系的门神强制接管，按新目标重算标记后继续核验沉鱼。
				Item.CurrentTargetSeat = MenShenSeat;
				Item.TransferVisitedSeats.Add(MenShenSeat);
				const FHKSeatCombatProfile AttProfile = GetProfile(Ctx.Input.AttackerSeat);
				Item.bSnapshotForceHit = (AttProfile.bHasBaoTouSnapshot && Zones.GetHandCards(MenShenSeat).Num() <= AttProfile.BaoTouHandThreshold);
				EvaluateStrikeTargetDefenseMarks(Ctx, Item);
				ExecutionLog.Add(FString::Printf(TEXT("MenShenMandatoryTakeover:Item=%llu:NewTarget=%d"), Item.TargetItemId, MenShenSeat));
			}
		}

		// Step A2: 沉鱼转移（门神接管后对当前目标独立核验，支持连续链式转移，严格禁止回环）。
		if (!Ctx.bChenYuChecked)
		{
			Ctx.bChenYuChecked = true;
			if (GetProfile(Item.CurrentTargetSeat).bHasChenYuTransfer)
			{
				Ctx.bWaitingDecision = true;
				OpenFlowRequest(Frame.EventId, Item.CurrentTargetSeat, EHKFlowRequestKind::StrikeTargetTransfer, true, TEXT("ChenYuTransfer"), {});
				return EHKStepOutcome::WaitingInput;
			}
		}

		// Step B: 色盾整张免杀（无闪无追）
		if (Item.bNegatedByColorShield)
		{
			Item.Outcome = EHKStrikeTargetOutcome::NegatedByShield;
			ExecutionLog.Add(FString::Printf(TEXT("StrikeNegatedByShield:Item=%llu:Target=%d"), Item.TargetItemId, Item.CurrentTargetSeat));
			++Ctx.CurrentTargetIdx;
			Ctx.bMenShenChecked = false;
			Ctx.bChenYuChecked = false;
			continue;
		}

		// Step C: 闪避需求询问（非强命且尚未达到需求数）
		const bool bForceHit = Item.bSnapshotForceHit || Item.bPrecisionForceHit || Ctx.Input.bForceHitByCard;
		if (!bForceHit && Item.ProvidedDodgeCount < Item.RequiredDodgeCount)
		{
			Ctx.bWaitingDecision = true;
			OpenFlowRequest(Frame.EventId, Item.CurrentTargetSeat, EHKFlowRequestKind::StrikeDodge, true, TEXT("StrikeDodge"), {});
			return EHKStepOutcome::WaitingInput;
		}

		// Step D: 完全闪避分支（仅当未强命且实交数 >= 需求数）
		if (!bForceHit && Item.ProvidedDodgeCount >= Item.RequiredDodgeCount)
		{
			if (!Ctx.bWaitingAfterDodgeChoice && (Ctx.Input.bAllowFollowupOnFullDodge || Ctx.Input.bAllowForceHitOnFullDodge) && IsSeatAlive(Ctx.Input.AttackerSeat))
			{
				Ctx.bWaitingAfterDodgeChoice = true;
				Ctx.bWaitingDecision = true;
				OpenFlowRequest(Frame.EventId, Ctx.Input.AttackerSeat, EHKFlowRequestKind::StrikeAfterDodgeChoice, true, TEXT("AfterFullDodgeChoice"), {});
				return EHKStepOutcome::WaitingInput;
			}
			Item.Outcome = EHKStrikeTargetOutcome::FullyDodged;
			Ctx.bWaitingAfterDodgeChoice = false;
			++Ctx.CurrentTargetIdx;
			Ctx.bMenShenChecked = false;
			Ctx.bChenYuChecked = false;
			continue;
		}

		// Step E: 命中进入防伤替换确认（B437 龙鳞刀）或真实伤害
		if (Ctx.Input.bEnablePreventReplace && !Ctx.bWaitingPreventConfirm && !Item.bDamagePreventedLocked && IsSeatAlive(Ctx.Input.AttackerSeat))
		{
			const int32 TotalTargetCards = Zones.GetHandCards(Item.CurrentTargetSeat).Num()
				+ Zones.GetAllEquipmentCards(Item.CurrentTargetSeat).Num()
				+ Zones.GetJudgmentCards(Item.CurrentTargetSeat).Num();
			if (TotalTargetCards > 0)
			{
				Ctx.bWaitingPreventConfirm = true;
				Ctx.bWaitingDecision = true;
				OpenFlowRequest(Frame.EventId, Ctx.Input.AttackerSeat, EHKFlowRequestKind::DamagePreventConfirm, true, TEXT("B437PreventReplace"), {});
				return EHKStepOutcome::WaitingInput;
			}
		}

		// 进入真实伤害帧
		int32 FinalDmg = Item.BaseDamage + Item.SourceDamageBonus;
		if (Item.bIsThreeAxeStrike)
		{
			FinalDmg = FMath::Max(0, 2 - Item.ProvidedDodgeCount) + Item.SourceDamageBonus;
		}
		if (FinalDmg <= 0)
		{
			Item.Outcome = EHKStrikeTargetOutcome::FullyDodged;
			++Ctx.CurrentTargetIdx;
			Ctx.bMenShenChecked = false;
			Ctx.bChenYuChecked = false;
			continue;
		}

		// 进入真实伤害帧前发布 A07 命中事实并开放真实监听窗（子树结清后再进伤害帧）。
		if (!Ctx.bA07DispatchedForCurrent)
		{
			Ctx.bA07DispatchedForCurrent = true;
			FHKFactParticipants HitP;
			HitP.ActorSeat = Ctx.Input.AttackerSeat;
			HitP.AffectedSeat = Item.CurrentTargetSeat;
			HitP.TargetItemId = Item.TargetItemId;
			FString HitErr;
			if (!PublishSingleFact(EHKAtomicMoment::A07, EHKUnitKind::PerTargetItem, Item.TargetItemId, HitP, FinalDmg, TEXT("StrikeHit"), Frame.EventId, Frame.EventId, 0ULL, true, true, HitErr))
			{
				return EHKStepOutcome::Faulted;
			}
			if (FrameStack.Last().EventId != Frame.EventId)
			{
				return EHKStepOutcome::PushedChild;
			}
		}
		FHKDamageInput DmgIn;
		DmgIn.SourceSeat = Ctx.Input.AttackerSeat;
		DmgIn.TargetSeat = Item.CurrentTargetSeat;
		DmgIn.Category = EHKDamageCategory::Strike;
		DmgIn.BaseAmount = FinalDmg;
		DmgIn.BackingCardIds = Ctx.Input.BackingCardIds;
		DmgIn.ParentEventId = Frame.EventId;
		uint64 DmgEvId = 0ULL;
		FString Err;
		if (!TryBeginDamage(DmgIn, DmgEvId, Err))
		{
			return EHKStepOutcome::Faulted;
		}
		Ctx.ActiveDamageEventId = DmgEvId;
		Ctx.bWaitingPreventConfirm = false;
		return EHKStepOutcome::PushedChild;
	}

	// N2 非终局底牌合法收尾：只回收仍归属本攻击 EventId 的结算区底牌（已被取走的不误弃）。
	if (!Frame.bExitCleaned)
	{
		Frame.bExitCleaned = true;
		FString Err;
		if (!RecycleSettlementCardsForEvent(Frame.EventId, Ctx.Input.AttackerSeat, Err, true))
		{
			return EHKStepOutcome::Faulted;
		}
		if (FrameStack.Last().EventId != Frame.EventId)
		{
			return EHKStepOutcome::PushedChild;
		}
	}
	return EHKStepOutcome::Completed;
}

bool FHKBattleFlowKernel::HandleStrikeDecision(FFlowFrame& Frame, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	FStrikeContext& Ctx = StrikePool[Frame.PoolIndex];
	FHKStrikeTargetItem& Item = Ctx.Targets[Ctx.CurrentTargetIdx];

	if (Sub.Kind == EHKFlowRequestKind::StrikeTargetTransfer)
	{
		if (Sub.bAccept)
		{
			const int32 NewTarget = Sub.ChosenTargetSeat;
			if (!IsSeatAlive(NewTarget) || NewTarget == Ctx.Input.AttackerSeat)
			{
				OutError = TEXT("目标转移对象非法或已阵亡");
				return false;
			}
			// 沉鱼禁止循环回传已访问目标，且多目标杀不得转入本杀已锁定的其他目标席位。
			if (Item.TransferVisitedSeats.Contains(NewTarget))
			{
				OutError = TEXT("拒绝循环转移至已访问过的目标席位");
				return false;
			}
			for (int32 idx = 0; idx < Ctx.Targets.Num(); ++idx)
			{
				if (idx != Ctx.CurrentTargetIdx && Ctx.Targets[idx].CurrentTargetSeat == NewTarget)
				{
					OutError = TEXT("沉鱼禁止将目标转入本攻击已锁定的其他目标席位");
					return false;
				}
			}

			// B216~221：校验本人手牌/装备支付与模拟支付后真实攻击范围。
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
			// B216~221：以沉鱼发动者（Sub.ResponderSeat）模拟支付后的真实攻击范围检验新目标，原出杀者距离与无视距离不参与。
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
				PayIn.ParentEventId = Frame.EventId;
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
			}

			Item.CurrentTargetSeat = NewTarget;
			Item.TransferVisitedSeats.Add(NewTarget);
			// B222/B273：转移后按新目标重新求值豹头、精准与色盾防御标记，不继承旧结果。
			const FHKSeatCombatProfile AttProfile = GetProfile(Ctx.Input.AttackerSeat);
			Item.bSnapshotForceHit = (AttProfile.bHasBaoTouSnapshot && Zones.GetHandCards(NewTarget).Num() <= AttProfile.BaoTouHandThreshold);
			EvaluateStrikeTargetDefenseMarks(Ctx, Item);
			Ctx.bChenYuChecked = false;
			ExecutionLog.Add(FString::Printf(TEXT("StrikeTargetTransferred:Item=%llu:NewTarget=%d"), Item.TargetItemId, NewTarget));
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingDecision = false;
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::StrikeDodge)
	{
		if (!Sub.bAccept)
		{
			// 放弃继续出闪：标记剩余闪需求结束，直接落入命中结算。
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx.bWaitingDecision = false;
			Item.RequiredDodgeCount = Item.ProvidedDodgeCount;
			// 用一个强制命中标识区分“放弃闪进入命中”与“完全闪避”。
			Item.bSnapshotForceHit = true;
			return true;
		}

		// 分支 1：防具零底牌判定（玉如意/国色），鱼肠剑禁防具、同一次需闪禁重翻。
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
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx.bWaitingDecision = false;

			FHKJudgmentInput JIn;
			JIn.JudgeSeat = Item.CurrentTargetSeat;
			JIn.ReasonTag = TEXT("ArmorDodgeJudge");
			JIn.RequiredColor = EHeroKillCardColor::Red;
			JIn.ParentEventId = Frame.EventId;
			uint64 JudgeEv = 0ULL;
			if (!TryBeginJudgment(JIn, JudgeEv, OutError))
			{
				return false;
			}
			Ctx.bWaitingArmorJudge = true;
			Ctx.ActiveArmorJudgeEventId = JudgeEv;
			return true;
		}

		// 分支 2：手牌实体闪或合法转化闪（校验白名单保真，非法白名单拒绝并保留原请求）。
		const FHeroKillEntityCard* DodgeCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
		if (!DodgeCard || (DodgeCard->Location.Zone != EHeroKillCardZone::Hand && (!Sub.bUseVirtualConvert || DodgeCard->Location.Zone != EHeroKillCardZone::Equipment))
			|| DodgeCard->Location.OwnerSeat != Item.CurrentTargetSeat)
		{
			OutError = TEXT("所选闪牌不在目标合法牌区中");
			return false;
		}
		const bool bAllowedByConvert = Sub.bUseVirtualConvert
			&& IsCardAuthorizedForRole(Item.CurrentTargetSeat, *DodgeCard, TEXT("Dodge"), Sub.ChosenActionKey, true);
		if (!bAllowedByConvert && !HKStrikeFlowInternal::IsCardAllowedByWhitelist(DodgeCard->CardId, Ctx.Input.AllowedResponseCardIds))
		{
			OutError = TEXT("所选牌不满足本次攻击合法响应白名单且无授权转化来源，保持请求挂起");
			return false;
		}

		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingDecision = false;

		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId;
		MoveIn.RootEventId = CurrentRootEventId;
		MoveIn.ParentEventId = Frame.EventId;
		MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++;
		MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.ActorSeat = Item.CurrentTargetSeat;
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

		// 本次闪成功：先增加已交数并重置防具标记，再派发移牌/空手子树（如强运补 2，补到的新牌立即可供第二闪）。
		++Item.ProvidedDodgeCount;
		Item.bArmorTriedThisOpportunity = false;

		FHKCardMoveWriteResult MoveRes;
		return CommitCardMove(MoveTemp(MoveIn), true, MoveRes, OutError);
	}

	if (Sub.Kind == EHKFlowRequestKind::StrikeAfterDodgeChoice)
	{
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx.bWaitingDecision = false;
			return true;
		}
		// R1-03：先完整校验选项与追杀底牌/授权，合法后再清除原开放请求，非法时原请求完整保留。
		if (Sub.ChosenActionKey == TEXT("FollowupSlash") && Ctx.Input.bAllowFollowupOnFullDodge)
		{
			FHKStrikeActionInput FollowIn;
			FollowIn.AttackerSeat = Ctx.Input.AttackerSeat;
			FollowIn.UsageKind = EHKStrikeUsageKind::FollowupSlash;
			FollowIn.TargetSeats = { Item.CurrentTargetSeat };
			FollowIn.bIgnoreDistance = true;
			if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				const FHeroKillEntityCard* FCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
				if (!FCard || FCard->Location.Zone != EHeroKillCardZone::Hand || FCard->Location.OwnerSeat != Ctx.Input.AttackerSeat
					|| !IsCardAuthorizedForRole(Ctx.Input.AttackerSeat, *FCard, TEXT("Strike"), TEXT(""), Sub.bUseVirtualConvert))
				{
					OutError = TEXT("追杀所选牌不在手牌或非合法杀牌，保留原请求");
					return false;
				}
				FollowIn.BackingCardIds = { Sub.ChosenEntityCardId };
			}
			else
			{
				const FHKSeatCombatProfile AttProf = GetProfile(Ctx.Input.AttackerSeat);
				if (!AttProf.AuthorizedZeroBackingSources.Contains(TEXT("FollowupSlash")))
				{
					OutError = TEXT("追杀未提供实体杀牌且无授权零底牌来源，保留原请求");
					return false;
				}
				FollowIn.SourceKey = TEXT("FollowupSlash");
			}

			// 保存父请求状态，若子入口预检失败则原子回退保持原请求可重试。
			const FHKDecisionRequest SavedReq = OpenRequest;
			const EHKFlowRequestKind SavedFlowKind = OpenFlowRequestKind;
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx.bWaitingDecision = false;

			uint64 NewEv = 0ULL;
			if (!TryBeginStrike(FollowIn, NewEv, OutError))
			{
				if (Outcome == EHKBattleOutcome::InProgress)
				{
					OpenRequest = SavedReq;
					OpenFlowRequestKind = SavedFlowKind;
					Ctx.bWaitingDecision = true;
				}
				return false;
			}
			Item.Outcome = EHKStrikeTargetOutcome::FullyDodged;
			Ctx.bWaitingAfterDodgeChoice = false;
			++Ctx.CurrentTargetIdx;
			Ctx.bMenShenChecked = false;
			Ctx.bChenYuChecked = false;
			return true;
		}
		if (Sub.ChosenActionKey == TEXT("ForceHit") && Ctx.Input.bAllowForceHitOnFullDodge)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx.bWaitingDecision = false;
			// 强行命中沿用原攻击事件号并保留增伤。
			Item.bSnapshotForceHit = true;
			Item.SourceDamageBonus += Ctx.Input.ForceHitExtraDamage;
			Ctx.bWaitingAfterDodgeChoice = false;
			ExecutionLog.Add(FString::Printf(TEXT("StrikeForceHitSameAttack:Event=%llu:Bonus=%d"), Frame.EventId, Item.SourceDamageBonus));
			return true;
		}
		OutError = TEXT("未知的闪避后动作选项，零副作用拒绝并保留原请求");
		return false;
	}

	if (Sub.Kind == EHKFlowRequestKind::DamagePreventConfirm)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx.bWaitingDecision = false;
		if (!Sub.bAccept)
		{
			// 确认前放弃：正常进入真实伤害。
			return true;
		}
		// B437：确认发动即锁定防伤为 0 伤，随后压入顺次双弃子帧（期间不可取消）。
		Item.bDamagePreventedLocked = true;
		FSeqDiscardContext SD;
		SD.bActive = true;
		SD.ActorSeat = Ctx.Input.AttackerSeat;
		SD.TargetSeat = Item.CurrentTargetSeat;
		SD.MaxCount = FMath::Max(1, Ctx.Input.PreventReplaceMaxDiscard);
		const int32 SDIdx = SeqDiscardPool.Add(MoveTemp(SD));
		uint64 SDEv = 0ULL;
		if (!PushFrame(EHKFlowFrameKind::SequentialDiscard, Frame.EventId, SDIdx, true, SDEv, OutError))
		{
			return false;
		}
		Ctx.ActivePreventDiscardEventId = SDEv;
		return true;
	}

	OutError = TEXT("攻击帧未识别的请求种类");
	return false;
}
