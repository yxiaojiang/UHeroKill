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


}

bool FHKBattleFlowKernel::TryBeginStrike(const FHKStrikeActionInput& Input, uint64& OutRootEventId, FString& OutError)
{
	return BeginStrikeInternal(Input, false, OutRootEventId, OutError);
}

bool FHKBattleFlowKernel::BeginStrikeInternal(const FHKStrikeActionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError, FTrickContext* PendingCollateral)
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
	if (OpenRequest.bOpen && !(PendingCollateral && bInternalCall && Input.UsageKind == EHKStrikeUsageKind::CollateralEmbed
		&& OpenFlowRequestKind == EHKFlowRequestKind::CollateralStrikeOrYield && PendingCollateral->bWaitingDecision))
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
	if (!bInternalCall && Input.UsageKind != EHKStrikeUsageKind::ActivePlay)
	{
		OutError = TEXT("外部出杀入口仅允许出牌阶段主动杀，反击/借刀/追杀/补刀须由内部规则机会发起");
		return false;
	}
	if (!bInternalCall && Input.BaseDamage != 1)
	{
		OutError = TEXT("外部出杀禁止自报基础伤害，伤害数值必须由牌定义或规则能力推导");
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
	if (AttProfile.bStrikeForbidden)
	{
		OutError = TEXT("当前禁止出杀");
		return false;
	}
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

	// 校验目标上限与底牌牌种/多底牌转化/零底牌授权来源（统一经 FHKSourceRegistry 校验实例、世代与用途）。
	EHKSourceAuthPurpose AuthPurpose = EHKSourceAuthPurpose::StrikeActive;
	if (Input.UsageKind == EHKStrikeUsageKind::CollateralEmbed) AuthPurpose = EHKSourceAuthPurpose::StrikeCollateral;
	else if (Input.UsageKind == EHKStrikeUsageKind::CounterStrike) AuthPurpose = EHKSourceAuthPurpose::StrikeCounter;
	else if (Input.UsageKind == EHKStrikeUsageKind::FollowupSlash || Input.UsageKind == EHKStrikeUsageKind::FinishOffSlash) AuthPurpose = EHKSourceAuthPurpose::StrikeFollowup;

	const uint64 CurrentOppSeq = OpenRequest.bOpen ? OpenRequest.RequestSeq : 0ULL;
	uint64 MatchedAuthSourceId = 0ULL;
	bool bZeroBackingAuthOk = false;
	const int32 AllowedMaxTargets = bIsRestrictedExtra ? 1 : FMath::Max(1, AttProfile.MaxStrikeTargets);
	if (Input.TargetSeats.Num() > AllowedMaxTargets)
	{
		OutError = FString::Printf(TEXT("目标数量 %d 超过当前允许上限 %d"), Input.TargetSeats.Num(), AllowedMaxTargets);
		return false;
	}
	if (Input.BackingCardIds.Num() == 0)
	{
		// 内部监听触发的反击/补刀在派发前已由监听窗核验并消耗限次，此处不再重复扣查限次。
		const bool bCheckAuthQuota = !(bInternalCall && Input.SourceInstanceId != 0ULL);
		bZeroBackingAuthOk = ValidateSourceAuthorization(
			Input.AttackerSeat, Input.SourceKey, Input.SourceInstanceId, Input.SourceGeneration,
			AuthPurpose, EHKCardRole::Strike, Input.EffectiveCardId, true, CurrentOppSeq, &MatchedAuthSourceId, bCheckAuthQuota);
		if (!bZeroBackingAuthOk)
		{
			OutError = TEXT("零底牌杀未通过来源注册表授权校验（持有席/用途/牌种/实例世代/机会不匹配或已过期）");
			return false;
		}
	}
	else if (Input.BackingCardIds.Num() == 1)
	{
		const FHeroKillEntityCard* C = Zones.FindEntityCard(Input.BackingCardIds[0]);
		if (!C)
		{
			OutError = TEXT("攻击底牌不存在");
			return false;
		}
		if (!IsCardAuthorizedForRole(Input.AttackerSeat, *C, EHKCardRole::Strike, Input.SourceKey, !Input.SourceKey.IsEmpty() || Input.SourceInstanceId != 0ULL, AuthPurpose, Input.SourceInstanceId, Input.SourceGeneration, Input.EffectiveCardId, &MatchedAuthSourceId))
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
		if (!IsConvertSourceAuthorizedForRole(Input.AttackerSeat, Input.SourceKey, EHKCardRole::Strike, AuthPurpose, Input.SourceInstanceId, Input.SourceGeneration, Input.EffectiveCardId, &MatchedAuthSourceId))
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
	if (bZeroBackingAuthOk && !Input.SourceKey.IsEmpty())
	{
		PreIn.AllowedZeroBackingSourceKeys.Add(Input.SourceKey);
	}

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

	// 借刀内杀与普通杀共享完整只读预检，联合预留成功才消费父问。
	if (PendingCollateral)
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		PendingCollateral->bWaitingDecision = false;
		PendingCollateral->bWaitingSubFrame = true;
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
	const bool bAllowColorOverride = IsConvertSourceAuthorizedForRole(Input.AttackerSeat, Input.SourceKey, EHKCardRole::Strike, AuthPurpose, Input.SourceInstanceId, Input.SourceGeneration, Input.EffectiveCardId);
	Ctx.EffectiveColor = HKStrikeFlowInternal::DeriveStrikeColor(*this, Zones, Input, bAllowColorOverride);
	ConsumeSingleUseAuthorizationIfNeeded(MatchedAuthSourceId);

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
