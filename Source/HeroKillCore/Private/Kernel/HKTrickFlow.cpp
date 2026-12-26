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
		if (CardId == TEXT("CARD_SAVAGE") || CardId == TEXT("CARD_FENGHUO") || CardId == TEXT("CARD_BEACON_FIRE")) { OutRule.Kind = EHKTrickKind::GroupSavage; OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_ARROWS") || CardId == TEXT("CARD_WANJIAN") || CardId == TEXT("CARD_ARROW_BARRAGE")) { OutRule.Kind = EHKTrickKind::GroupArrows; OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_HARVEST") || CardId == TEXT("CARD_WUGU")) { OutRule.Kind = EHKTrickKind::Harvest; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_PEACH_GARDEN") || CardId == TEXT("CARD_XIUYANG")) { OutRule.Kind = EHKTrickKind::PeachGarden; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_DEMO_TRICK_DAMAGE")) { OutRule.Kind = EHKTrickKind::NormalDamage; OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true; }
		return false;
	}

	// 受信来源解析具体锦囊生效牌名与规则：拒绝无法唯一确定效果的通用名 CARD_TRICK。
	static bool TryResolveAuthorizedConcreteTrick(
		const FHKSourceInstance* AuthInst,
		const FString& RequestedCardId,
		EHKTrickKind Kind,
		FString& OutResolvedCardId,
		FHKTrickCardRuleSpec& OutRule)
	{
		OutResolvedCardId = RequestedCardId;
		if (OutResolvedCardId == TEXT("CARD_TRICK"))
		{
			if (!AuthInst || AuthInst->Spec.AllowedEffectiveCardIds.Num() != 1
				|| AuthInst->Spec.AllowedEffectiveCardIds[0].Equals(TEXT("CARD_TRICK"), ESearchCase::CaseSensitive))
			{
				return false;
			}
			OutResolvedCardId = AuthInst->Spec.AllowedEffectiveCardIds[0];
		}
		return TryResolveTrickCardRule(OutResolvedCardId, OutRule) && OutRule.Kind == Kind;
	}
}

bool FHKBattleFlowKernel::TryBeginTrick(const FHKTrickActionInput& Input, uint64& OutRootEventId, FString& OutError)
{
	return BeginTrickInternal(Input, false, OutRootEventId, OutError);
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TestOnly_BeginTrickWithWhitelist(const FHKTrickActionInput& Input, uint64& OutRootEventId, FString& OutError)
{
	return BeginTrickInternal(Input, true, OutRootEventId, OutError);
}
#endif

bool FHKBattleFlowKernel::BeginTrickInternal(const FHKTrickActionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError)
{
	OutRootEventId = 0ULL;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法发起锦囊");
		return false;
	}
	if (!bInternalCall && IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (OpenRequest.bOpen)
	{
		OutError = TEXT("存在未结清开放请求，禁止并发发起新锦囊");
		return false;
	}
	if (!IsSeatAlive(Input.ActorSeat))
	{
		OutError = TEXT("锦囊发起席非法或已阵亡");
		return false;
	}
	if (!bInternalCall)
	{
		if (Input.RewriteTargetFromSeat != INDEX_NONE || Input.RewriteTargetToSeat != INDEX_NONE
			|| Input.ImmuneSeats.Num() > 0 || Input.PriorityHarvestSeat != INDEX_NONE
			|| Input.AllowedNullifyCardIds.Num() > 0)
		{
			OutError = TEXT("外部锦囊禁止自报目标改写、免疫、五谷优先或无懈白名单，必须由规则能力推导");
			return false;
		}
	}

	const bool bIsNewRoot = !bInternalCall || FrameStack.Num() == 0;
	const uint64 ParentEv = bIsNewRoot ? 0ULL : FrameStack.Last().EventId;
	const FHKSeatCombatProfile ActorProf = GetProfile(Input.ActorSeat);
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
	const int32 ScopeSeat = EffectiveTargetSeats.Num() == 1 ? EffectiveTargetSeats[0] : INDEX_NONE;
	const auto* Claimed = Registry.FindInstance(Input.SourceInstanceId);
	const bool bImitation = Claimed && Claimed->Spec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::ImitateTrick);
	if (bImitation && (bInternalCall || !bIsOtherAllGroup || Input.BackingCardIds.Num() != 1
		|| LastGroupTurn != TurnNumber || LastGroupActor != Input.ActorSeat
		|| LastSettledGroupCard.IsEmpty() || LastSettledGroupCard != Input.EffectiveCardId))
	{
		OutError = TEXT("仿用须以一张新底牌使用本人本回合最近结清的群攻");
		return false;
	}
	uint64 MatchedAuthSourceId = 0ULL;
	const bool bHasZeroBackingAuth = (Input.BackingCardIds.Num() == 0)
		&& ValidateSourceAuthorization(Input.ActorSeat, Input.SourceKey, Input.SourceInstanceId, Input.SourceGeneration,
			EHKSourceAuthPurpose::TrickUse, EHKCardRole::Trick, Input.EffectiveCardId, true, 0ULL, &MatchedAuthSourceId, true, ScopeSeat);
	const bool bHasConvertAuth = (Input.BackingCardIds.Num() > 0)
		&& IsConvertSourceAuthorizedForRole(Input.ActorSeat, Input.SourceKey, EHKCardRole::Trick, bImitation ? EHKSourceAuthPurpose::ImitateTrick : EHKSourceAuthPurpose::TrickUse, Input.SourceInstanceId, Input.SourceGeneration, Input.EffectiveCardId, &MatchedAuthSourceId, 0ULL, ScopeSeat);
	const bool bHasSource = !bInternalCall && (!Input.SourceKey.IsEmpty() || Input.SourceInstanceId != 0ULL || Input.SourceGeneration != 0U);
	if (bHasSource && !bHasConvertAuth && !bHasZeroBackingAuth)
	{
		OutError = TEXT("显式锦囊来源未通过授权，禁止回退为原生用牌");
		return false;
	}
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
		if (bInternalCall)
		{
			if (!HKTrickFlowInternal::TryResolveTrickCardRule(Input.EffectiveCardId, RuleSpec) || RuleSpec.Kind != Input.Kind)
			{
				OutError = TEXT("内部嵌套锦囊缺少具体锦囊定义，零副作用拒绝");
				return false;
			}
			ResolvedCardId = Input.EffectiveCardId;
		}
		else if (!bHasZeroBackingAuth)
		{
			OutError = TEXT("零底牌锦囊必须具备当前已授权的能力来源，禁止无来源免费发锦囊");
			return false;
		}
		else
		{
			const FHKSourceInstance* AuthInst = Registry.FindInstance(MatchedAuthSourceId);
			if (!HKTrickFlowInternal::TryResolveAuthorizedConcreteTrick(AuthInst, ResolvedCardId, Input.Kind, ResolvedCardId, RuleSpec))
			{
				OutError = TEXT("授权零底牌锦囊必须唯一确定具体生效牌名且与类别匹配，拒绝通用名 CARD_TRICK 自选效果");
				return false;
			}
		}
	}
	else
	{
		if (Input.BackingCardIds.Num() >= 2 && !bHasConvertAuth)
		{
			OutError = TEXT("多底牌转化锦囊必须提供已授权的转化能力来源");
			return false;
		}
		TArray<const FHeroKillEntityCard*> BackingCards;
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
			BackingCards.Add(C);
		}
		if (bHasConvertAuth && MatchedAuthSourceId != 0ULL
			&& !ValidateAuthorizedBackingCardConstraints(Input.ActorSeat, MatchedAuthSourceId, BackingCards, OutError, ScopeSeat))
		{
			return false;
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
			const FHKSourceInstance* AuthInst = Registry.FindInstance(MatchedAuthSourceId);
			if (!HKTrickFlowInternal::TryResolveAuthorizedConcreteTrick(AuthInst, ResolvedCardId, Input.Kind, ResolvedCardId, RuleSpec))
			{
				OutError = TEXT("授权转化锦囊必须唯一确定具体生效牌名且与类别匹配，拒绝通用名 CARD_TRICK 自选效果");
				return false;
			}
		}
	}
	// 优先读取开局牌定义目录中的原定义参数（如 DrawCount / Damage），再叠加局内显式覆盖。
	if (const FHeroKillCardDefinition* CatalogCard = LoadoutRuntime.FindCardDefinition(ResolvedCardId))
	{
		if (!CatalogCard->bEnabled)
		{
			OutError = TEXT("锦囊牌定义已禁用，写前零副作用拒绝");
			return false;
		}
		for (const FHeroKillEffectSpec& Eff : CatalogCard->Effects)
		{
			if (RuleSpec.Kind == EHKTrickKind::NormalDraw && Eff.HandlerId == TEXT("EFF_DRAW_CARDS"))
			{
				const FHeroKillEffectParamValue* Param = Eff.Params.Find(TEXT("DrawCount"));
				int32 DefDraw = 0;
				if (Param && Param->TryGetInt(DefDraw) && DefDraw > 0)
				{
					RuleSpec.FixedAmount = DefDraw;
				}
			}
			else if (RuleSpec.Kind == EHKTrickKind::NormalDamage && Eff.HandlerId == TEXT("EFF_DEAL_DAMAGE"))
			{
				const FHeroKillEffectParamValue* Param = Eff.Params.Find(TEXT("Damage"));
				int32 DefDmg = 0;
				if (Param && Param->TryGetInt(DefDmg) && DefDmg > 0)
				{
					RuleSpec.FixedAmount = DefDmg;
				}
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
	const TSet<int32> ExcludedBacking(Input.BackingCardIds);
	const FString TrickSkillKey = Input.SourceKey.IsEmpty() ? ResolvedCardId : Input.SourceKey;
	const FHKSeatActionModifiers TrickMods = ResolveSeatActionModifiers(
		Input.ActorSeat, TrickSkillKey, MatchedAuthSourceId, ScopeSeat, ExcludedBacking);
	if (EffectiveTargetSeats.Num() == 0)
	{
		OutError = TEXT("锦囊必须至少指定 1 名合法存活目标");
		return false;
	}
	if (RuleSpec.bSingleTargetOnly)
	{
		const int64 EffMaxTargets = 1LL + static_cast<int64>(TrickMods.TargetCountDelta);
		if (EffMaxTargets <= 0LL)
		{
			OutError = TEXT("目标数量修正后无合法目标");
			return false;
		}
		if (EffectiveTargetSeats.Num() > EffMaxTargets)
		{
			OutError = TEXT("该锦囊牌定义目标数量超过允许上限，写前拒绝");
			return false;
		}
	}
	if (RuleSpec.FixedAmount > 0 && Input.Amount != RuleSpec.FixedAmount)
	{
		OutError = TEXT("锦囊数量参数与真实牌定义不符，禁止自报篡改数量");
		return false;
	}
	if (Input.Kind == EHKTrickKind::Duel)
	{
		if (Input.Amount != 1)
		{
			OutError = TEXT("决斗禁止外部自报欠杀数，本轮欠杀数必须按对手规则能力逐轮推导");
			return false;
		}
		if (!Input.bCanBeNullified && !ActorProf.bHasUnnullifiableDuel)
		{
			OutError = TEXT("发起席未具备不可无懈决斗能力，禁止自报不可无懈");
			return false;
		}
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
			const int32 Dist = FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, EquipRulesByCardId, Input.ActorSeat, RawTarget, ExcludedBacking);
			const int32 EffMaxDist = FMath::Max(1, RuleSpec.MaxDistance + TrickMods.ExtraDistanceAllowance);
			if (Dist > EffMaxDist)
			{
				OutError = FString::Printf(TEXT("锦囊目标超出真实牌定义距离上限（实际 %d > 上限 %d），写前拒绝"), Dist, EffMaxDist);
				return false;
			}
		}
		SeenTargets.Add(RawTarget);
	}
	if (Input.Kind == EHKTrickKind::Collateral && (Input.TargetSeats.Num() != 1 ||
		!IsSeatAlive(Input.TargetSeats[0]) || !IsSeatAlive(Input.CollateralVictimSeat)))
	{
		OutError = TEXT("借刀须指定存活持刀者与受击者");
		return false;
	}

	// B108/B173：写前按受信规则能力应用改写与完全免疫排除，若最终无合法目标则原子拒绝、底牌留手且零预算变动。
	TArray<int32> PreResolvedTargets;
	TArray<FString> TargetResolveLogs;
	for (int32 RawTarget : EffectiveTargetSeats)
	{
		int32 FinalTarget = RawTarget;
		const int32 RuleRewriteTo = GetProfile(RawTarget).TrickRewriteTargetSeat;
		if (RuleRewriteTo != INDEX_NONE && IsSeatAlive(RuleRewriteTo))
		{
			FinalTarget = RuleRewriteTo;
			TargetResolveLogs.Add(FString::Printf(TEXT("TrickTargetRewritten:From=%d:To=%d"), RawTarget, FinalTarget));
		}
		const bool bRuleImmune = GetProfile(FinalTarget).bImmuneToTricks;
		if (IsSeatAlive(FinalTarget) && !bRuleImmune)
		{
			PreResolvedTargets.Add(FinalTarget);
		}
		else if (bRuleImmune)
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
	int32 LockedWeapon = FHeroKillEntityCard::InvalidEntityCardId;
	if (Input.Kind == EHKTrickKind::Collateral)
	{
		const int32 Holder = PreResolvedTargets[0];
		const int32 Victim = Input.CollateralVictimSeat;
		LockedWeapon = Zones.GetEquipmentCardInSlot(Holder, EHeroKillEquipmentSlot::Weapon);
		if (Holder == Input.ActorSeat || Holder == Victim || LockedWeapon == FHeroKillEntityCard::InvalidEntityCardId ||
			!IsInAttackRange(Holder, Victim, TSet<int32>(Input.BackingCardIds)))
		{
			OutError = TEXT("借刀指定关系、武器或支付后射程无效");
			return false;
		}
	}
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
	TrickMeta.bIsImitation = bImitation;
	TrickMeta.bIsConversion = !bImitation && (!Input.SourceKey.IsEmpty() || Input.BackingCardIds.Num() > 1);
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

	const TArray<FString> EffAllowedNullify = bInternalCall ? Input.AllowedNullifyCardIds : TArray<FString>{};
	if (bIsNewRoot)
	{
		const FString WlStr = EncodeWhitelistForDiagnostic(TEXT("Nullify="), EffAllowedNullify);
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
	Ctx.Input.AllowedNullifyCardIds = EffAllowedNullify;
	Ctx.ResolvedEffectiveCardId = ResolvedCardId;
	Ctx.DerivedAmount = RuleSpec.FixedAmount > 0 ? RuleSpec.FixedAmount : 1;
	Ctx.bDerivedStealToActor = RuleSpec.bIsSteal;
	// 原生、转化、零底牌的可否无懈均由规则能力推导，绝不由外部输入自报覆盖。
	Ctx.bDerivedCanBeNullified = (Input.Kind == EHKTrickKind::Duel && ActorProf.bHasUnnullifiableDuel) ? false : RuleSpec.bDefaultNullifiable;
	Ctx.ResolvedTargets = MoveTemp(PreResolvedTargets);
	if (Input.Kind == EHKTrickKind::Collateral)
	{
		Ctx.CollateralTargetSeat = Ctx.ResolvedTargets[0];
		Ctx.CollateralVictimSeat = Input.CollateralVictimSeat;
		Ctx.CollateralWeaponId = LockedWeapon;
	}
	ExecutionLog.Append(TargetResolveLogs);

	uint64 TrickEv = 0ULL;
	if (!PushFrame(EHKFlowFrameKind::TrickResolve, ParentEv, PoolIdx, PoolGen, true, TrickEv, OutError, true, bIsNewRoot))
	{
		if (bMoveNeedsWin) ReleaseReservedBudgetSlots(1);
		return false;
	}
	ConsumeSourceAuthorization(MatchedAuthSourceId, false, ScopeSeat);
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

			for (int32 S : TC->ResolvedTargets)
			{
				if (GetProfile(S).bHasHarvestPriority && !TC->HarvestOrderSeats.Contains(S))
				{
					TC->HarvestOrderSeats.Add(S);
				}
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
