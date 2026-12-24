// 版权与工程归属：HeroKill
// 职责：实现 Step M4 多层无懈反制链、锦囊全链（决斗双杀/借刀内杀/群攻/五谷公开池/休养/普通锦囊，含 M2-D02 无懈白名单保真）与特殊交互（暗拼点/攻心/舍身直接分配）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKTrickFlowInternal
{
	struct FHKTrickCardRuleSpec
	{
		EHKTrickKind Kind = EHKTrickKind::NormalDraw;
		bool bIsSteal = false;
		bool bSelfOnly = false;
		bool bRequireOtherTarget = false;
		bool bSingleTargetOnly = false;
		int32 MaxDistance = 0; // 0 表示不限距离，1 表示探囊取物距离 1
		int32 FixedAmount = 0; // >0 表示由牌定义固定数量，禁止外部随意改报
		bool bDefaultNullifiable = true;
	};

	static bool TryResolveTrickCardRule(const FString& CardId, FHKTrickCardRuleSpec& OutRule)
	{
		OutRule = FHKTrickCardRuleSpec{};
		if (CardId == TEXT("CARD_DEMO_DRAW_TWO") || CardId == TEXT("CARD_WUZHONG")) { OutRule.Kind = EHKTrickKind::NormalDraw; OutRule.bSelfOnly = true; OutRule.bSingleTargetOnly = true; OutRule.FixedAmount = 2; return true; }
		if (CardId == TEXT("CARD_DEMO_DISCARD_ONE") || CardId == TEXT("CARD_FUDI")) { OutRule.Kind = EHKTrickKind::NormalDiscardOrSteal; OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_DEMO_STEAL_ONE") || CardId == TEXT("CARD_TANNANG")) { OutRule.Kind = EHKTrickKind::NormalDiscardOrSteal; OutRule.bIsSteal = true; OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; OutRule.MaxDistance = 1; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_DUEL") || CardId == TEXT("CARD_JUEDOU")) { OutRule.Kind = EHKTrickKind::Duel; OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; return true; }
		if (CardId == TEXT("CARD_COLLATERAL") || CardId == TEXT("CARD_COLL") || CardId == TEXT("CARD_JIEDAO")) { OutRule.Kind = EHKTrickKind::Collateral; OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_SAVAGE") || CardId == TEXT("CARD_FENGHUO")) { OutRule.Kind = EHKTrickKind::GroupSavage; OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_ARROWS") || CardId == TEXT("CARD_WANJIAN")) { OutRule.Kind = EHKTrickKind::GroupArrows; OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_HARVEST") || CardId == TEXT("CARD_WUGU")) { OutRule.Kind = EHKTrickKind::Harvest; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_PEACH_GARDEN") || CardId == TEXT("CARD_XIUYANG")) { OutRule.Kind = EHKTrickKind::PeachGarden; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_DEMO_TRICK_DAMAGE")) { OutRule.Kind = EHKTrickKind::NormalDamage; OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true; }
		return false;
	}

	static bool TryResolveAuthorizedKindRule(EHKTrickKind Kind, FHKTrickCardRuleSpec& OutRule)
	{
		OutRule = FHKTrickCardRuleSpec{};
		OutRule.Kind = Kind;
		switch (Kind)
		{
		case EHKTrickKind::NormalDraw:
			OutRule.bSelfOnly = true; OutRule.bSingleTargetOnly = true; OutRule.FixedAmount = 2; return true;
		case EHKTrickKind::NormalDamage:
			OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true;
		case EHKTrickKind::NormalDiscardOrSteal:
			OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; OutRule.FixedAmount = 1; return true;
		case EHKTrickKind::Duel:
			OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; return true;
		case EHKTrickKind::Collateral:
			OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; OutRule.FixedAmount = 1; return true;
		case EHKTrickKind::GroupSavage:
		case EHKTrickKind::GroupArrows:
			OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true;
		case EHKTrickKind::Harvest:
		case EHKTrickKind::PeachGarden:
			OutRule.FixedAmount = 1; return true;
		default:
			return false;
		}
	}
}

bool FHKBattleFlowKernel::TryBeginTrick(const FHKTrickActionInput& Input, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法发起锦囊");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (!IsSeatAlive(Input.ActorSeat))
	{
		OutError = TEXT("锦囊发起席非法或已阵亡");
		return false;
	}

	const bool bIsNewRoot = true;
	const uint64 ParentEv = 0ULL;
	const FHKSeatCombatProfile ActorProf = GetProfile(Input.ActorSeat);
	const bool bHasZeroBackingAuth = !Input.SourceKey.IsEmpty() && ActorProf.AuthorizedZeroBackingSources.Contains(Input.SourceKey);
	const bool bHasConvertAuth = IsConvertSourceAuthorizedForRole(Input.ActorSeat, Input.SourceKey, EHKCardRole::Trick);
	FString ResolvedCardId = Input.EffectiveCardId;
	HKTrickFlowInternal::FHKTrickCardRuleSpec RuleSpec;

	// 提交前全量只读预检（阶段/回合席/牌定义规则/底牌与授权/目标数量对象与距离/借刀武器），任一失败零帧零预算返回。
	if (Input.EffectiveCardId.IsEmpty())
	{
		OutError = TEXT("锦囊逻辑牌 EffectiveCardId 不能为空，零副作用拒绝");
		return false;
	}
	if (bIsNewRoot)
	{
		if (CurrentPhase != EHeroKillTurnPhase::Play)
		{
			OutError = TEXT("非出牌阶段禁止主动使用锦囊");
			return false;
		}
		if (Input.ActorSeat != TurnOwnerSeat)
		{
			OutError = TEXT("非当前回合归属席禁止主动使用锦囊");
			return false;
		}
	}
	if (Input.BackingCardIds.Num() == 0)
	{
		if (!bHasZeroBackingAuth)
		{
			OutError = TEXT("零底牌锦囊必须具备当前已授权的能力来源，禁止无来源免费发锦囊");
			return false;
		}
		if (ResolvedCardId == TEXT("CARD_TRICK"))
		{
			if (!HKTrickFlowInternal::TryResolveAuthorizedKindRule(Input.Kind, RuleSpec))
			{
				OutError = TEXT("授权零底牌锦囊类别非法，零副作用拒绝");
				return false;
			}
		}
		else if (!HKTrickFlowInternal::TryResolveTrickCardRule(ResolvedCardId, RuleSpec) || RuleSpec.Kind != Input.Kind)
		{
			OutError = TEXT("授权零底牌锦囊 EffectiveCardId 与类别不匹配，零副作用拒绝");
			return false;
		}
	}
	else
	{
		if (Input.BackingCardIds.Num() >= 2 && !bHasConvertAuth)
		{
			OutError = TEXT("多底牌转化锦囊必须提供已授权的转化能力来源");
			return false;
		}
		TSet<int32> SeenBacking;
		for (int32 CId : Input.BackingCardIds)
		{
			if (SeenBacking.Contains(CId))
			{
				OutError = TEXT("锦囊底牌包含重复实体 ID");
				return false;
			}
			SeenBacking.Add(CId);
			const FHeroKillEntityCard* C = Zones.FindEntityCard(CId);
			if (!C)
			{
				OutError = TEXT("锦囊底牌实体不存在，零副作用拒绝");
				return false;
			}
			if (C->Location.OwnerSeat != Input.ActorSeat
				|| (C->Location.Zone != EHeroKillCardZone::Hand && C->Location.Zone != EHeroKillCardZone::Equipment))
			{
				OutError = TEXT("锦囊底牌不属于发起席手牌或装备区，禁止跨座位使用");
				return false;
			}
		}
		if (Input.BackingCardIds.Num() == 1 && !bHasConvertAuth)
		{
			const FHeroKillEntityCard* Single = Zones.FindEntityCard(Input.BackingCardIds[0]);
			// 未获转化授权的单底牌实体，始终按实体真实牌名绑定规则，禁止泛化别名绕过或冒充他牌。
			if (ResolvedCardId == TEXT("CARD_TRICK"))
			{
				ResolvedCardId = Single->CardId;
			}
			else if (!Single->CardId.Equals(ResolvedCardId, ESearchCase::CaseSensitive))
			{
				OutError = TEXT("实体底牌与 EffectiveCardId 不一致且未获转化授权，禁止冒充另一种锦囊");
				return false;
			}
			if (!HKTrickFlowInternal::TryResolveTrickCardRule(ResolvedCardId, RuleSpec) || RuleSpec.Kind != Input.Kind)
			{
				OutError = TEXT("实体锦囊牌定义与申报锦囊类别不匹配且未获转化授权，零副作用拒绝");
				return false;
			}
		}
		else
		{
			if (ResolvedCardId == TEXT("CARD_TRICK"))
			{
				if (!HKTrickFlowInternal::TryResolveAuthorizedKindRule(Input.Kind, RuleSpec))
				{
					OutError = TEXT("授权转化锦囊类别非法，零副作用拒绝");
					return false;
				}
			}
			else if (!HKTrickFlowInternal::TryResolveTrickCardRule(ResolvedCardId, RuleSpec) || RuleSpec.Kind != Input.Kind)
			{
				OutError = TEXT("授权转化锦囊 EffectiveCardId 与类别不匹配，零副作用拒绝");
				return false;
			}
		}
	}
	// 应用局内数据驱动的牌定义参数覆盖（禁用的牌或弃取 Count!=1 的非法定义在写前零副作用拒绝）。
	if (const FHKCardEffectParamOverride* Override = CardEffectParamsByCardId.Find(ResolvedCardId))
	{
		if (!Override->bEnabled)
		{
			OutError = TEXT("锦囊牌定义已禁用，写前零副作用拒绝");
			return false;
		}
		if (RuleSpec.Kind == EHKTrickKind::NormalDiscardOrSteal && Override->DiscardCount != 0)
		{
			if (Override->DiscardCount != 1)
			{
				OutError = TEXT("弃取锦囊局内定义数量必须为 1，非法定义写前零副作用拒绝");
				return false;
			}
		}
		if (RuleSpec.Kind == EHKTrickKind::NormalDraw && Override->DrawCount > 0) RuleSpec.FixedAmount = Override->DrawCount;
		if (RuleSpec.Kind == EHKTrickKind::NormalDamage && Override->Damage > 0) RuleSpec.FixedAmount = Override->Damage;
	}
	// 群体锦囊（B168 烽火/万箭须覆盖除己外全部存活席，五谷/休养覆盖全部存活席，按逆时针座次序）：
	// 申报目标为空时由规则自动生成全集；非空申报若遗漏、附加或乱序则写前零副作用拒绝。
	TArray<int32> EffectiveTargetSeats = Input.TargetSeats;
	const bool bIsOtherAllGroup = (Input.Kind == EHKTrickKind::GroupSavage || Input.Kind == EHKTrickKind::GroupArrows);
	const bool bIsAllAliveGroup = (Input.Kind == EHKTrickKind::Harvest || Input.Kind == EHKTrickKind::PeachGarden);
	if (bIsOtherAllGroup || bIsAllAliveGroup)
	{
		TArray<int32> CanonicalTargets;
		const int32 StartOffset = bIsOtherAllGroup ? 1 : 0;
		for (int32 Off = StartOffset; Off < SeatCount; ++Off)
		{
			const int32 S = GetSeatOffsetOrder(Input.ActorSeat, Off);
			if (IsSeatAlive(S) && (!bIsOtherAllGroup || S != Input.ActorSeat))
			{
				CanonicalTargets.Add(S);
			}
		}
		if (EffectiveTargetSeats.Num() == 0)
		{
			EffectiveTargetSeats = CanonicalTargets;
		}
		else if (EffectiveTargetSeats != CanonicalTargets)
		{
			OutError = TEXT("群体锦囊目标必须覆盖全部合法存活席并按逆时针座次顺序排列，禁止遗漏、附加或乱序");
			return false;
		}
	}
	if (EffectiveTargetSeats.Num() == 0)
	{
		OutError = TEXT("锦囊必须至少指定 1 名合法存活目标");
		return false;
	}
	if (RuleSpec.bSingleTargetOnly && EffectiveTargetSeats.Num() != 1)
	{
		OutError = TEXT("该锦囊牌定义仅允许指定 1 名合法目标，写前拒绝");
		return false;
	}
	if (RuleSpec.FixedAmount > 0 && Input.Amount != RuleSpec.FixedAmount)
	{
		OutError = TEXT("锦囊数量参数与真实牌定义不符，禁止自报篡改数量");
		return false;
	}
	TSet<int32> SeenTargets;
	for (int32 RawTarget : EffectiveTargetSeats)
	{
		if (!IsSeatAlive(RawTarget))
		{
			OutError = TEXT("锦囊包含非法或已阵亡目标，写前拒绝");
			return false;
		}
		if (SeenTargets.Contains(RawTarget))
		{
			OutError = TEXT("锦囊目标列表禁止重复指定同一席位，写前拒绝");
			return false;
		}
		if (RuleSpec.bSelfOnly && RawTarget != Input.ActorSeat)
		{
			OutError = TEXT("该锦囊牌定义仅允许指定行动席自身，写前拒绝");
			return false;
		}
		if (RuleSpec.bRequireOtherTarget && RawTarget == Input.ActorSeat)
		{
			OutError = TEXT("该锦囊牌定义禁止指定行动席自身，写前拒绝");
			return false;
		}
		if (RuleSpec.MaxDistance > 0)
		{
			const TSet<int32> ExcludedBacking(Input.BackingCardIds);
			const int32 Dist = FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, EquipRulesByCardId, Input.ActorSeat, RawTarget, ExcludedBacking);
			if (Dist > RuleSpec.MaxDistance)
			{
				OutError = FString::Printf(TEXT("锦囊目标超出真实牌定义距离上限（实际 %d > 上限 %d），写前拒绝"), Dist, RuleSpec.MaxDistance);
				return false;
			}
		}
		SeenTargets.Add(RawTarget);
	}
	if (Input.Kind == EHKTrickKind::Collateral)
	{
		if (Input.TargetSeats.Num() != 1 || !IsSeatAlive(Input.TargetSeats[0]) || !IsSeatAlive(Input.CollateralVictimSeat))
		{
			OutError = TEXT("借刀杀人必须指定 1 名存活目标及 1 名存活内杀目标");
			return false;
		}
		if (Zones.GetEquipmentCardInSlot(Input.TargetSeats[0], EHeroKillEquipmentSlot::Weapon) == FHeroKillEntityCard::InvalidEntityCardId)
		{
			OutError = TEXT("借刀目标未装备武器，禁止发动");
			return false;
		}
	}

	// B108/B173：写前先应用改写与完全免疫排除，若最终无合法目标则原子拒绝、底牌留手且零预算变动。
	TArray<int32> PreResolvedTargets;
	TArray<FString> TargetResolveLogs;
	for (int32 RawTarget : EffectiveTargetSeats)
	{
		int32 FinalTarget = RawTarget;
		if (Input.RewriteTargetFromSeat != INDEX_NONE && RawTarget == Input.RewriteTargetFromSeat && IsSeatAlive(Input.RewriteTargetToSeat))
		{
			FinalTarget = Input.RewriteTargetToSeat;
			TargetResolveLogs.Add(FString::Printf(TEXT("TrickTargetRewritten:From=%d:To=%d"), RawTarget, FinalTarget));
		}
		if (IsSeatAlive(FinalTarget) && !Input.ImmuneSeats.Contains(FinalTarget))
		{
			PreResolvedTargets.Add(FinalTarget);
		}
		else if (Input.ImmuneSeats.Contains(FinalTarget))
		{
			TargetResolveLogs.Add(FString::Printf(TEXT("TrickTargetImmuneSkipped:Seat=%d"), FinalTarget));
		}
	}
	if (PreResolvedTargets.Num() == 0)
	{
		OutError = TEXT("完全排除免疫目标后无剩余合法目标，写前零副作用拒绝");
		return false;
	}

	// 校验休养生息全满血禁发
	if (Input.Kind == EHKTrickKind::PeachGarden)
	{
		bool bAnyInjured = false;
		for (int32 T : PreResolvedTargets)
		{
			if (IsSeatAlive(T) && Players[T].CurrentHp < Players[T].MaxHp)
			{
				bAnyInjured = true;
				break;
			}
		}
		if (!bAnyInjured)
		{
			OutError = TEXT("休养生息全部目标均满血，禁止发动");
			return false;
		}
	}

	// 写前构造逻辑牌批次并预演（含零底牌 C03 逻辑用牌与完整监听窗预算校验）。
	const uint64 PreviewTrickEv = NextEventId;
	FHKCardMoveWriteInput PreviewMoveIn;
	PreviewMoveIn.BattleId = BattleId;
	PreviewMoveIn.RootEventId = bIsNewRoot ? PreviewTrickEv : CurrentRootEventId;
	PreviewMoveIn.ParentEventId = ParentEv;
	PreviewMoveIn.EventId = PreviewTrickEv;
	PreviewMoveIn.BusinessBatchId = NextBatchId;
	PreviewMoveIn.CommitSeq = NextCommitSeq;
	PreviewMoveIn.ActorSeat = Input.ActorSeat;
	PreviewMoveIn.TurnOwnerSeat = TurnOwnerSeat;
	PreviewMoveIn.Reason = EHKCardMoveReason::UseCard;
	PreviewMoveIn.ReasonTag = TEXT("TrickUse");
	FHKLogicalCardMeta TrickMeta;
	TrickMeta.LogicalCardId = PreviewTrickEv;
	TrickMeta.EffectiveCardId = ResolvedCardId;
	TrickMeta.SourceKey = Input.SourceKey;
	TrickMeta.bIsConversion = !Input.SourceKey.IsEmpty() || Input.BackingCardIds.Num() > 1;
	TrickMeta.bIsZeroBacking = (Input.BackingCardIds.Num() == 0);
	TrickMeta.OrderedBackingCardIds = Input.BackingCardIds;
	PreviewMoveIn.LogicalCard = TrickMeta;
	for (int32 CId : Input.BackingCardIds)
	{
		const FHeroKillEntityCard* C = Zones.FindEntityCard(CId);
		FHeroKillCardMoveItem It;
		It.EntityCardId = CId;
		It.FromLocation = C->Location;
		It.ToLocation = FHeroKillCardLocation::MakeSettlement(PreviewTrickEv);
		PreviewMoveIn.BatchRequest.Items.Add(It);
	}
	bool bMoveNeedsWin = false;
	if (!PreviewCardMoveNeedsWindow(PreviewMoveIn, true, bMoveNeedsWin, OutError))
	{
		return false;
	}

	if (bIsNewRoot)
	{
		const FString WlStr = EncodeWhitelistForDiagnostic(TEXT("Nullify="), Input.AllowedNullifyCardIds);
		const FString Cmd = FString::Printf(TEXT("BeginTrick(Actor=%d,Card=%s,%s)"),
			Input.ActorSeat, *ResolvedCardId, *WlStr);
		if (!BeginFreshRootScope(Cmd, { WlStr }, false, OutError, false))
		{
			return false;
		}
	}

	const int32 NeededSlots = 1 + (bMoveNeedsWin ? 1 : 0);
	if (!TryReserveBudgetSlots(NeededSlots, TEXT("TrickBeginPreReserve"), OutError))
	{
		return false;
	}

	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FTrickContext& Ctx = TrickPool.Acquire(PoolIdx, PoolGen);
	Ctx.Input = Input;
	Ctx.ResolvedEffectiveCardId = ResolvedCardId;
	Ctx.DerivedAmount = RuleSpec.FixedAmount > 0 ? RuleSpec.FixedAmount : FMath::Max(1, Input.Amount);
	Ctx.bDerivedStealToActor = RuleSpec.bIsSteal;
	Ctx.bDerivedCanBeNullified = (bHasZeroBackingAuth || bHasConvertAuth) ? Input.bCanBeNullified : RuleSpec.bDefaultNullifiable;
	Ctx.ResolvedTargets = MoveTemp(PreResolvedTargets);
	ExecutionLog.Append(TargetResolveLogs);

	uint64 TrickEv = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::TrickResolve, ParentEv, PoolIdx, PoolGen, true, TrickEv, OutError, true, bIsNewRoot))
	{
		if (bMoveNeedsWin) ReleaseReservedBudgetSlots(1);
		return false;
	}
	OutRootEventId = TrickEv;
	bAnyProgressThisRound = true;

	PreviewMoveIn.RootEventId = CurrentRootEventId;
	PreviewMoveIn.ParentEventId = ParentEv;
	PreviewMoveIn.EventId = TrickEv;
	PreviewMoveIn.BusinessBatchId = NextBatchId++;
	PreviewMoveIn.CommitSeq = NextCommitSeq++;
	PreviewMoveIn.LogicalCard->LogicalCardId = TrickEv;
	for (FHeroKillCardMoveItem& It : PreviewMoveIn.BatchRequest.Items)
	{
		if (It.ToLocation.Zone == EHeroKillCardZone::Settlement)
		{
			It.ToLocation = FHeroKillCardLocation::MakeSettlement(TrickEv);
		}
	}
	FHKCardMoveWriteResult MoveRes;
	if (!CommitCardMove(MoveTemp(PreviewMoveIn), true, MoveRes, OutError, bMoveNeedsWin))
	{
		return false;
	}

	if (Input.Kind == EHKTrickKind::Harvest)
	{
		FTrickContext* TC = TrickPool.Find(PoolIdx, PoolGen);
		if (TC && TC->ResolvedTargets.Num() > 0)
		{
			FHKDrawWriteInput DrawIn;
			DrawIn.BattleId = BattleId;
			DrawIn.RootEventId = CurrentRootEventId;
			DrawIn.ParentEventId = TrickEv;
			DrawIn.EventId = NextEventId++;
			DrawIn.BusinessBatchId = NextBatchId++;
			DrawIn.CommitSeq = NextCommitSeq++;
			DrawIn.ActorSeat = Input.ActorSeat;
			DrawIn.BeneficiarySeat = INDEX_NONE;
			DrawIn.TurnOwnerSeat = TurnOwnerSeat;
			DrawIn.RequestedCount = TC->ResolvedTargets.Num();
			DrawIn.Reason = EHKCardMoveReason::HarvestReveal;
			DrawIn.DestinationKind = EHKDrawDestinationKind::SettlementPublicPool;
			DrawIn.SettlementEventId = TrickEv;
			DrawIn.ReasonTag = TEXT("HarvestPoolReveal");
			FHKCardMoveWriteResult DrawRes;
			if (!CommitDrawCards(MoveTemp(DrawIn), false, DrawRes, OutError))
			{
				return false;
			}
			TC = TrickPool.Find(PoolIdx, PoolGen);
			if (!TC) return false;
			TC->HarvestPoolCardIds = DrawRes.DrawnEntityIds;
			ActiveHarvestPool = TC->HarvestPoolCardIds;

			if (Input.PriorityHarvestSeat != INDEX_NONE && TC->ResolvedTargets.Contains(Input.PriorityHarvestSeat))
			{
				TC->HarvestOrderSeats.Add(Input.PriorityHarvestSeat);
			}
			for (int32 S : TC->ResolvedTargets)
			{
				if (!TC->HarvestOrderSeats.Contains(S))
				{
					TC->HarvestOrderSeats.Add(S);
				}
			}
			TC->ResolvedTargets = TC->HarvestOrderSeats;
		}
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

EHKStepOutcome FHKBattleFlowKernel::StepTrickFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FTrickContext* Ctx = TrickPool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepTrickFrame"), TEXT("锦囊帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}

	if (FrameStack[FrameIdx].bHasChildResult)
	{
		const int32 ChildVal = FrameStack[FrameIdx].ChildNumericValue;
		FrameStack[FrameIdx].bHasChildResult = false;
		if (Ctx->bWaitingNullify)
		{
			Ctx->bWaitingNullify = false;
			Ctx->bCurrentTargetNegated = (ChildVal != 0);
			if (Ctx->bCurrentTargetNegated)
			{
				++Ctx->CurrentTargetIdx;
			}
			else
			{
				FrameStack[FrameIdx].Step = 1U;
			}
		}
		else if (Ctx->bWaitingSubFrame)
		{
			Ctx->bWaitingSubFrame = false;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
		}
	}

	while (Ctx->CurrentTargetIdx < Ctx->ResolvedTargets.Num())
	{
		if (!IsSeatAlive(Ctx->Input.ActorSeat))
		{
			ExecutionLog.Add(FString::Printf(TEXT("TrickStoppedByActorDeathB76:Actor=%d:Remaining=%d"),
				Ctx->Input.ActorSeat, Ctx->ResolvedTargets.Num() - Ctx->CurrentTargetIdx));
			break;
		}
		const int32 TargetSeat = Ctx->ResolvedTargets[Ctx->CurrentTargetIdx];
		if (!IsSeatAlive(TargetSeat))
		{
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			continue;
		}

		if (FrameStack[FrameIdx].Step == 0U)
		{
			if (Ctx->bDerivedCanBeNullified)
			{
				const int32 ActorSeatVal = Ctx->Input.ActorSeat;
				const FString TargetCardVal = Ctx->ResolvedEffectiveCardId;
				const TArray<FString> AllowedNullifyVal = Ctx->Input.AllowedNullifyCardIds;
				Ctx->bWaitingNullify = true;

				int32 NIdx = INDEX_NONE;
				uint32 NGen = 0U;
				FNullifyContext& NCtx = NullifyPool.Acquire(NIdx, NGen);
				NCtx.OriginActorSeat = ActorSeatVal;
				NCtx.TargetSeat = TargetSeat;
				NCtx.TargetCardId = TargetCardVal;
				NCtx.AllowedNullifyCardIds = AllowedNullifyVal;
				uint64 NEv = 0ULL;
				FString Err;
				if (!PushFrame(EHKFlowFrameKind::NullifyChain, FrameEventId, NIdx, NGen, true, NEv, Err))
				{
					return EHKStepOutcome::Faulted;
				}
				return EHKStepOutcome::PushedChild;
			}
			FrameStack[FrameIdx].Step = 1U;
		}

		if (Ctx->Input.Kind == EHKTrickKind::NormalDraw)
		{
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			FHKDrawWriteInput DIn;
			DIn.BattleId = BattleId; DIn.RootEventId = CurrentRootEventId; DIn.ParentEventId = FrameEventId; DIn.EventId = NextEventId++;
			DIn.BusinessBatchId = NextBatchId++; DIn.CommitSeq = NextCommitSeq++;
			DIn.ActorSeat = Ctx->Input.ActorSeat; DIn.BeneficiarySeat = TargetSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
			DIn.RequestedCount = Ctx->DerivedAmount;
			DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = Ctx->ResolvedEffectiveCardId;
			FHKCardMoveWriteResult Res;
			FString Err;
			if (!CommitDrawCards(MoveTemp(DIn), true, Res, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = TrickPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			continue;
		}

		if (Ctx->Input.Kind == EHKTrickKind::NormalDamage)
		{
			Ctx->bWaitingSubFrame = true;
			FHKDamageInput Dmg;
			Dmg.SourceSeat = Ctx->Input.ActorSeat; Dmg.TargetSeat = TargetSeat;
			Dmg.Category = EHKDamageCategory::GroupTrick;
			Dmg.BaseAmount = Ctx->DerivedAmount;
			Dmg.BackingCardIds = Ctx->Input.BackingCardIds;
			Dmg.ParentEventId = FrameEventId;
			uint64 DmgEv = 0ULL; FString Err;
			if (!BeginDamageInternal(Dmg, true, DmgEv, Err)) return EHKStepOutcome::Faulted;
			return EHKStepOutcome::PushedChild;
		}

		if (Ctx->Input.Kind == EHKTrickKind::NormalDiscardOrSteal)
		{
			const int32 ActorSeatVal = Ctx->Input.ActorSeat;
			const int32 DerivedAmtVal = Ctx->DerivedAmount;
			const bool bStealVal = Ctx->bDerivedStealToActor;
			Ctx->bWaitingSubFrame = true;

			int32 SDIdx = INDEX_NONE;
			uint32 SDGen = 0U;
			FSeqDiscardContext& SD = SeqDiscardPool.Acquire(SDIdx, SDGen);
			SD.ActorSeat = ActorSeatVal;
			SD.TargetSeat = TargetSeat;
			SD.MaxCount = DerivedAmtVal;
			SD.bStealToActor = bStealVal;
			uint64 SDEv = 0ULL;
			FString Err;
			if (!PushFrame(EHKFlowFrameKind::SequentialDiscard, FrameEventId, SDIdx, SDGen, true, SDEv, Err))
			{
				return EHKStepOutcome::Faulted;
			}
			return EHKStepOutcome::PushedChild;
		}

		if (Ctx->Input.Kind == EHKTrickKind::PeachGarden)
		{
			const int32 DerivedAmtVal = Ctx->DerivedAmount;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;
			int32 Actual = 0; FString IgnoredErr;
			ExecuteRecoverHpInCurrentRoot(TargetSeat, DerivedAmtVal, TEXT("PeachGarden"), FrameEventId, Actual, IgnoredErr);
			if (Outcome == EHKBattleOutcome::Faulted) return EHKStepOutcome::Faulted;
			if (Outcome != EHKBattleOutcome::InProgress) return EHKStepOutcome::Terminal;
			if (HasPushedChildAbove(FrameIdx, FrameEventId)) return EHKStepOutcome::PushedChild;
			Ctx = TrickPool.Find(PoolIdx, PoolGen);
			if (!Ctx) return EHKStepOutcome::Faulted;
			continue;
		}

		if (Ctx->Input.Kind == EHKTrickKind::Duel)
		{
			if (Ctx->DuelTurnSeat == INDEX_NONE)
			{
				Ctx->DuelTurnSeat = TargetSeat;
				Ctx->DuelOtherSeat = Ctx->Input.ActorSeat;
				Ctx->DuelRequiredSlash = FMath::Max(1, Ctx->Input.Amount);
				Ctx->DuelProvidedSlash = 0;
			}
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, Ctx->DuelTurnSeat, EHKFlowRequestKind::DuelResponseSlash, true, TEXT("DuelSlash"), {});
			return EHKStepOutcome::WaitingInput;
		}

		if (Ctx->Input.Kind == EHKTrickKind::Collateral)
		{
			Ctx->CollateralTargetSeat = TargetSeat;
			Ctx->CollateralVictimSeat = Ctx->Input.CollateralVictimSeat;
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::CollateralStrikeOrYield, true, TEXT("CollateralChoice"), {});
			return EHKStepOutcome::WaitingInput;
		}

		if (Ctx->Input.Kind == EHKTrickKind::GroupSavage || Ctx->Input.Kind == EHKTrickKind::GroupArrows)
		{
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::GroupTrickRespond, true,
				Ctx->Input.Kind == EHKTrickKind::GroupSavage ? TEXT("SavageRespondSlash") : TEXT("ArrowsRespondDodge"), {});
			return EHKStepOutcome::WaitingInput;
		}

		if (Ctx->Input.Kind == EHKTrickKind::Harvest)
		{
			if (Ctx->HarvestPoolCardIds.Num() == 0)
			{
				++Ctx->CurrentTargetIdx;
				FrameStack[FrameIdx].Step = 0U;
				continue;
			}
			TArray<FHKRequestOption> Opts;
			for (int32 CId : Ctx->HarvestPoolCardIds)
			{
				FHKRequestOption Opt;
				Opt.OpaqueToken = NextOpaqueToken++;
				Opt.bPublicCard = true;
				Opt.PublicEntityCardId = CId;
				Opt.PublicLabel = FString::Printf(TEXT("HarvestCard=%d"), CId);
				Opts.Add(Opt);
			}
			Ctx->bWaitingDecision = true;
			OpenFlowRequest(FrameEventId, TargetSeat, EHKFlowRequestKind::HarvestPickCard, false, TEXT("HarvestPick"), MoveTemp(Opts));
			return EHKStepOutcome::WaitingInput;
		}

		++Ctx->CurrentTargetIdx;
		FrameStack[FrameIdx].Step = 0U;
	}

	ActiveHarvestPool.Reset();
	if (!FrameStack[FrameIdx].bExitCleaned)
	{
		FrameStack[FrameIdx].bExitCleaned = true;
		const int32 ActorSeatVal = Ctx->Input.ActorSeat;
		FString IgnoredErr;
		if (!RecycleSettlementCardsForEvent(FrameEventId, ActorSeatVal, IgnoredErr, true))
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

bool FHKBattleFlowKernel::HandleTrickDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("锦囊帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FTrickContext* Ctx = TrickPool.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("锦囊帧池槽已失效"); return false; }

	if (Sub.Kind == EHKFlowRequestKind::DuelResponseSlash)
	{
		if (!Sub.bAccept)
		{
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			const int32 Loser = Ctx->DuelTurnSeat;
			const int32 Winner = Ctx->DuelOtherSeat;
			Ctx->DuelTurnSeat = INDEX_NONE;
			Ctx->bWaitingSubFrame = true;

			FHKDamageInput Dmg;
			Dmg.SourceSeat = Winner; Dmg.TargetSeat = Loser;
			Dmg.Category = EHKDamageCategory::Duel;
			Dmg.BaseAmount = 1;
			Dmg.BackingCardIds = Ctx->Input.BackingCardIds;
			Dmg.ParentEventId = FrameEventId;
			uint64 DmgEv = 0ULL;
			return BeginDamageInternal(Dmg, true, DmgEv, OutError);
		}

		const FHeroKillEntityCard* Slash = Zones.FindEntityCard(Sub.ChosenEntityCardId);
		if (!Slash || Slash->Location.Zone != EHeroKillCardZone::Hand || Slash->Location.OwnerSeat != Sub.ResponderSeat)
		{
			OutError = TEXT("决斗响应杀不在应答席手牌中，保留原请求");
			return false;
		}
		if (!IsCardAuthorizedForRole(Sub.ResponderSeat, *Slash, EHKCardRole::Strike, Sub.bUseVirtualConvert ? Sub.ChosenActionKey : TEXT(""), Sub.bUseVirtualConvert))
		{
			OutError = TEXT("决斗响应必须交出合法杀牌，普通无关牌拒绝并保留原请求");
			return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		++Ctx->DuelProvidedSlash;
		if (Ctx->DuelProvidedSlash >= Ctx->DuelRequiredSlash)
		{
			Swap(Ctx->DuelTurnSeat, Ctx->DuelOtherSeat);
			Ctx->DuelProvidedSlash = 0;
			Ctx->DuelRequiredSlash = 1;
		}

		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::RespondCard; MoveIn.ReasonTag = TEXT("DuelSlash");
		FHKLogicalCardMeta SlashMeta;
		SlashMeta.LogicalCardId = MoveIn.EventId;
		SlashMeta.EffectiveCardId = TEXT("CARD_STRIKE");
		SlashMeta.OrderedBackingCardIds = { Slash->EntityCardId };
		MoveIn.LogicalCard = SlashMeta;
		FHeroKillCardMoveItem It; It.EntityCardId = Slash->EntityCardId; It.FromLocation = Slash->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveIn.BatchRequest.Items.Add(It);
		FHKCardMoveWriteResult Res;
		return CommitCardMove(MoveTemp(MoveIn), true, Res, OutError);
	}

	if (Sub.Kind == EHKFlowRequestKind::CollateralStrikeOrYield)
	{
		if (Sub.bAccept)
		{
			FHKStrikeActionInput StrikeIn;
			StrikeIn.AttackerSeat = Ctx->CollateralTargetSeat;
			StrikeIn.UsageKind = EHKStrikeUsageKind::CollateralEmbed;
			StrikeIn.TargetSeats = { Ctx->CollateralVictimSeat };
			StrikeIn.bIgnoreDistance = false;
			if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
			{
				const FHeroKillEntityCard* SCard = Zones.FindEntityCard(Sub.ChosenEntityCardId);
				if (!SCard || SCard->Location.Zone != EHeroKillCardZone::Hand || SCard->Location.OwnerSeat != Ctx->CollateralTargetSeat
					|| !IsCardAuthorizedForRole(Ctx->CollateralTargetSeat, *SCard, EHKCardRole::Strike, Sub.bUseVirtualConvert ? Sub.ChosenActionKey : TEXT(""), Sub.bUseVirtualConvert))
				{
					OutError = TEXT("借刀内嵌出杀必须交出合法手牌杀，保留原请求");
					return false;
				}
				StrikeIn.BackingCardIds = { Sub.ChosenEntityCardId };
				if (Sub.bUseVirtualConvert)
				{
					StrikeIn.SourceKey = Sub.ChosenActionKey;
				}
			}
			else
			{
				const FHKSeatCombatProfile Prof = GetProfile(Ctx->CollateralTargetSeat);
				if (!Prof.AuthorizedZeroBackingSources.Contains(TEXT("CollateralSlash")))
				{
					OutError = TEXT("借刀内嵌出杀未提供杀牌且无授权零底牌来源，保留原请求");
					return false;
				}
				StrikeIn.SourceKey = TEXT("CollateralSlash");
			}

			TSet<int32> Excl(StrikeIn.BackingCardIds);
			int32 EffRange = 1; bool bUnlim = false; int32 RemQ = 0;
			FHKPrecheckService::QueryAttackRangeAndStrikeQuota(Zones, EquipRulesByCardId, Ctx->CollateralTargetSeat, Excl, 1, 0, EffRange, bUnlim, RemQ);
			const int32 Dist = FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, EquipRulesByCardId, Ctx->CollateralTargetSeat, Ctx->CollateralVictimSeat, Excl);
			if (Dist == INDEX_NONE || Dist > EffRange)
			{
				OutError = TEXT("借刀内杀目标超出攻击范围，保留原请求");
				return false;
			}

			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			Ctx->bWaitingSubFrame = true;
			uint64 StrikeEv = 0ULL;
			return BeginStrikeInternal(StrikeIn, true, StrikeEv, OutError);
		}

		const int32 CollTargetVal = Ctx->CollateralTargetSeat;
		const int32 ActorSeatVal = Ctx->Input.ActorSeat;
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		++Ctx->CurrentTargetIdx;
		FrameStack[FrameIdx].Step = 0U;

		for (int32 EquipId : Zones.GetAllEquipmentCards(CollTargetVal))
		{
			const FHeroKillEntityCard* Eq = Zones.FindEntityCard(EquipId);
			if (Eq && Eq->Location.EquipmentSlot == EHeroKillEquipmentSlot::Weapon)
			{
				FHKCardMoveWriteInput MoveIn;
				MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
				MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
				MoveIn.ActorSeat = ActorSeatVal; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
				MoveIn.Reason = EHKCardMoveReason::StealTake; MoveIn.ReasonTag = TEXT("CollateralTakeWeapon");
				FHeroKillCardMoveItem It; It.EntityCardId = EquipId; It.FromLocation = Eq->Location; It.ToLocation = FHeroKillCardLocation::MakeHand(ActorSeatVal);
				MoveIn.BatchRequest.Items.Add(It);
				FHKCardMoveWriteResult Res;
				if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError))
				{
					return false;
				}
				break;
			}
		}
		return true;
	}

	if (Sub.Kind == EHKFlowRequestKind::GroupTrickRespond)
	{
		if (Sub.bAccept)
		{
			const FHeroKillEntityCard* C = Zones.FindEntityCard(Sub.ChosenEntityCardId);
			if (!C || C->Location.Zone != EHeroKillCardZone::Hand || C->Location.OwnerSeat != Sub.ResponderSeat)
			{
				OutError = TEXT("群攻响应牌不在应答席手牌中，保留原请求");
				return false;
			}
			const EHKCardRole RequiredRole = (Ctx->Input.Kind == EHKTrickKind::GroupSavage) ? EHKCardRole::Strike : EHKCardRole::Dodge;
			if (!IsCardAuthorizedForRole(Sub.ResponderSeat, *C, RequiredRole, Sub.bUseVirtualConvert ? Sub.ChosenActionKey : TEXT(""), Sub.bUseVirtualConvert))
			{
				OutError = TEXT("群攻响应牌种不匹配（烽火须出杀、万箭须出闪），保留原请求");
				return false;
			}
			const bool bIsSavage = (Ctx->Input.Kind == EHKTrickKind::GroupSavage);
			OpenRequest.Reset();
			OpenFlowRequestKind = EHKFlowRequestKind::None;
			Ctx->bWaitingDecision = false;
			++Ctx->CurrentTargetIdx;
			FrameStack[FrameIdx].Step = 0U;

			FHKCardMoveWriteInput MoveIn;
			MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
			MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
			MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
			MoveIn.Reason = EHKCardMoveReason::RespondCard; MoveIn.ReasonTag = TEXT("GroupTrickRespond");
			FHKLogicalCardMeta RespMeta;
			RespMeta.LogicalCardId = MoveIn.EventId;
			RespMeta.EffectiveCardId = bIsSavage ? TEXT("CARD_STRIKE") : TEXT("CARD_DODGE");
			RespMeta.OrderedBackingCardIds = { C->EntityCardId };
			MoveIn.LogicalCard = RespMeta;
			FHeroKillCardMoveItem It; It.EntityCardId = C->EntityCardId; It.FromLocation = C->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			MoveIn.BatchRequest.Items.Add(It);
			FHKCardMoveWriteResult Res;
			return CommitCardMove(MoveTemp(MoveIn), true, Res, OutError);
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->bWaitingSubFrame = true;
		FHKDamageInput Dmg;
		Dmg.SourceSeat = Ctx->Input.ActorSeat; Dmg.TargetSeat = Sub.ResponderSeat;
		Dmg.Category = EHKDamageCategory::GroupTrick;
		Dmg.BaseAmount = FMath::Max(1, Ctx->Input.Amount);
		Dmg.BackingCardIds = Ctx->Input.BackingCardIds;
		Dmg.ParentEventId = FrameEventId;
		uint64 DmgEv = 0ULL;
		return BeginDamageInternal(Dmg, true, DmgEv, OutError);
	}

	if (Sub.Kind == EHKFlowRequestKind::HarvestPickCard)
	{
		if (!Ctx->HarvestPoolCardIds.Contains(Sub.ChosenEntityCardId))
		{
			OutError = TEXT("五谷所选牌不在当前公开亮牌池中");
			return false;
		}
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
		Ctx->bWaitingDecision = false;
		Ctx->HarvestPoolCardIds.Remove(Sub.ChosenEntityCardId);
		ActiveHarvestPool = Ctx->HarvestPoolCardIds;
		++Ctx->CurrentTargetIdx;
		FrameStack[FrameIdx].Step = 0U;

		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = FrameEventId; MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.ActorSeat = Sub.ResponderSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::StealTake; MoveIn.ReasonTag = TEXT("HarvestPick");
		FHeroKillCardMoveItem It; It.EntityCardId = Sub.ChosenEntityCardId;
		It.FromLocation = FHeroKillCardLocation::MakeSettlement(FrameEventId);
		It.ToLocation = FHeroKillCardLocation::MakeHand(Sub.ResponderSeat);
		MoveIn.BatchRequest.Items.Add(It);
		FHKCardMoveWriteResult Res;
		if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError)) return false;

		ExecutionLog.Add(FString::Printf(TEXT("HarvestPicked:Seat=%d:Card=%d"), Sub.ResponderSeat, Sub.ChosenEntityCardId));
		return true;
	}

	OutError = TEXT("锦囊帧未识别的请求种类");
	return false;
}
