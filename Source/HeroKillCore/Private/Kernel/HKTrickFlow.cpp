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
		if (CardId == TEXT("CARD_DRAW") || CardId == TEXT("CARD_EX_NIHILO"))
		{
			OutRule.Kind = EHKTrickKind::NormalDraw;
			OutRule.bSelfOnly = true;
			OutRule.bSingleTargetOnly = true;
			return true;
		}
		if (CardId == TEXT("CARD_DEMO_DRAW_TWO") || CardId == TEXT("CARD_WUZHONG")) { OutRule.Kind = EHKTrickKind::NormalDraw; OutRule.bSelfOnly = true; OutRule.bSingleTargetOnly = true; OutRule.FixedAmount = 2; return true; }
		if (CardId == TEXT("CARD_DEMO_DISCARD_ONE") || CardId == TEXT("CARD_FUDI") || CardId == TEXT("CARD_DISMANTLE")) { OutRule.Kind = EHKTrickKind::NormalDiscardOrSteal; OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_DEMO_STEAL_ONE") || CardId == TEXT("CARD_TANNANG") || CardId == TEXT("CARD_SNATCH")) { OutRule.Kind = EHKTrickKind::NormalDiscardOrSteal; OutRule.bIsSteal = true; OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; OutRule.MaxDistance = 1; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_DUEL") || CardId == TEXT("CARD_JUEDOU")) { OutRule.Kind = EHKTrickKind::Duel; OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; return true; }
		if (CardId == TEXT("CARD_COLLATERAL") || CardId == TEXT("CARD_COLL") || CardId == TEXT("CARD_JIEDAO")) { OutRule.Kind = EHKTrickKind::Collateral; OutRule.bRequireOtherTarget = true; OutRule.bSingleTargetOnly = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_SAVAGE") || CardId == TEXT("CARD_FENGHUO") || CardId == TEXT("CARD_BEACON_FIRE")) { OutRule.Kind = EHKTrickKind::GroupSavage; OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_ARROWS") || CardId == TEXT("CARD_WANJIAN") || CardId == TEXT("CARD_ARROW_BARRAGE")) { OutRule.Kind = EHKTrickKind::GroupArrows; OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_HARVEST") || CardId == TEXT("CARD_WUGU")) { OutRule.Kind = EHKTrickKind::Harvest; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_PEACH_GARDEN") || CardId == TEXT("CARD_XIUYANG")) { OutRule.Kind = EHKTrickKind::PeachGarden; OutRule.FixedAmount = 1; return true; }
		if (CardId == TEXT("CARD_DEMO_TRICK_DAMAGE")) { OutRule.Kind = EHKTrickKind::NormalDamage; OutRule.bRequireOtherTarget = true; OutRule.FixedAmount = 1; return true; }
		return false;
	}

	static bool IsOfficialNormalTrick(const FString& CardId)
	{
		return CardId == TEXT("CARD_EX_NIHILO") || CardId == TEXT("CARD_DISMANTLE") || CardId == TEXT("CARD_SNATCH");
	}

	// 统一校验正式普通锦囊（无中/釜底/探囊）的目标、距离、无懈响应配置及唯一效果参数。
	static bool ValidateOfficialNormalTrickDefinition(
		const FString& CardId,
		const FHeroKillCardDefinition* CatalogCard,
		const FHeroKillCardDefinition* NullifyCard,
		FString& OutError)
	{
		const bool bDraw = CardId == TEXT("CARD_EX_NIHILO");
		const bool bSnatch = CardId == TEXT("CARD_SNATCH");
		const int32 ExpectedTargets = bDraw ? 0 : 1;
		const int32 ExpectedDistance = bSnatch ? 1 : 0;
		const TCHAR* ExpectedHandler = bDraw ? TEXT("EFF_DRAW_CARDS")
			: (bSnatch ? TEXT("EFF_TRANSFER_TARGET_CARD") : TEXT("EFF_DISCARD_TARGET_CARD"));
		const TCHAR* ExpectedParam = bDraw ? TEXT("DrawCount") : TEXT("Count");
		const int32 ExpectedValue = bDraw ? 2 : 1;
		if (!CatalogCard || !CatalogCard->bEnabled || CatalogCard->Category != EHeroKillCardCategory::Trick
			|| CatalogCard->Timing != TEXT("PlayPhase")
			|| CatalogCard->MinTargets != ExpectedTargets || CatalogCard->MaxTargets != ExpectedTargets
			|| CatalogCard->BaseDistance != ExpectedDistance
			|| CatalogCard->ResponseCardIds.Num() != 1 || CatalogCard->ResponseCardIds[0] != TEXT("CARD_NULLIFY")
			|| !NullifyCard || !NullifyCard->bEnabled || NullifyCard->Category != EHeroKillCardCategory::Trick
			|| NullifyCard->Timing != TEXT("ResponseToTrick") || NullifyCard->Effects.Num() != 1
			|| NullifyCard->Effects[0].HandlerId != TEXT("EFF_NULLIFY_TRICK"))
		{
			OutError = TEXT("正式普通锦囊缺少有效的无懈响应配置，写前拒绝");
			return false;
		}
		int32 ParamVal = 0;
		const auto* Param = CatalogCard->Effects.Num() == 1 ? CatalogCard->Effects[0].Params.Find(ExpectedParam) : nullptr;
		if (CatalogCard->Effects.Num() != 1 || CatalogCard->Effects[0].HandlerId != ExpectedHandler
			|| !Param || !Param->TryGetInt(ParamVal) || ParamVal != ExpectedValue)
		{
			OutError = bDraw ? TEXT("正式无中必须配置摸二") : TEXT("正式普通锦囊效果定义或数量参数非法，写前拒绝");
			return false;
		}
		return true;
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
	if (RequestState.OpenRequest.bOpen)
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
	// 正式无中没有外选目标，内部仍按单个自身目标推进审查与反制。
	if (Input.EffectiveCardId == TEXT("CARD_EX_NIHILO") && EffectiveTargetSeats.IsEmpty())
	{
		EffectiveTargetSeats.Add(Input.ActorSeat);
	}
	const int32 ScopeSeat = EffectiveTargetSeats.Num() == 1 ? EffectiveTargetSeats[0] : INDEX_NONE;
	const auto* Claimed = Registry.FindInstance(Input.SourceInstanceId);
	const bool bImitation = Claimed && Claimed->Spec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::ImitateTrick);
	if (bImitation && (bInternalCall || (!bIsOtherAllGroup && Input.Kind != EHKTrickKind::NormalDraw) || Input.BackingCardIds.Num() != 1
		|| LastSummary.LastGroupTurn != TurnNumber || LastSummary.LastGroupActor != Input.ActorSeat
		|| LastSummary.LastSettledGroupCard.IsEmpty() || LastSummary.LastSettledGroupCard != Input.EffectiveCardId))
	{
		OutError = TEXT("仿用须以一张新底牌使用本人本回合最近结清的群攻或摸牌锦囊");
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
	TArray<int32> DrawByTarget;
	const auto* CatalogCard = LoadoutRuntime.FindCardDefinition(ResolvedCardId);
	const bool bOfficialNormalTrick = HKTrickFlowInternal::IsOfficialNormalTrick(ResolvedCardId);
	if (bOfficialNormalTrick
		&& !HKTrickFlowInternal::ValidateOfficialNormalTrickDefinition(
			ResolvedCardId, CatalogCard, LoadoutRuntime.FindCardDefinition(TEXT("CARD_NULLIFY")), OutError))
	{
		return false;
	}
	if (CatalogCard)
	{
		if (!CatalogCard->bEnabled)
		{
			OutError = TEXT("锦囊牌定义已禁用，写前零副作用拒绝");
			return false;
		}
		for (const FHeroKillEffectSpec& Eff : CatalogCard->Effects)
		{
			if (RuleSpec.Kind == EHKTrickKind::NormalDamage && Eff.HandlerId == TEXT("EFF_DRAW_CARDS") && Eff.Params.Contains(TEXT("TargetIndex")))
			{
				int32 Index = INDEX_NONE;
				int32 Count = 0;
				const auto* Amount = Eff.Params.Find(TEXT("DrawCount"));
				if (DrawByTarget.IsEmpty()) DrawByTarget.Init(0, EffectiveTargetSeats.Num());
				if (!Eff.Params.FindChecked(TEXT("TargetIndex")).TryGetInt(Index) || !DrawByTarget.IsValidIndex(Index)
					|| DrawByTarget[Index] || !Amount || !Amount->TryGetInt(Count) || Count <= 0)
				{
					OutError = TEXT("逐目标摸牌定义的序号或张数无效，禁止重复指定同一项");
					return false;
				}
				DrawByTarget[Index] = Count;
			}
			else if (RuleSpec.Kind == EHKTrickKind::NormalDraw && Eff.HandlerId == TEXT("EFF_DRAW_CARDS"))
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
	if (ResolvedCardId == TEXT("CARD_EX_NIHILO") && (RuleSpec.FixedAmount != 2 || CatalogCard->Effects.Num() != 1))
	{
		OutError = TEXT("正式无中必须配置摸二");
		return false;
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
	if (RuleSpec.Kind == EHKTrickKind::NormalDraw && RuleSpec.FixedAmount <= 0)
	{
		OutError = TEXT("摸牌锦囊缺少有效摸牌数定义");
		return false;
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
	for (int32 Index = 0; Index < EffectiveTargetSeats.Num(); ++Index)
	{
		const int32 RawTarget = EffectiveTargetSeats[Index];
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
		const bool bDrawItem = DrawByTarget.IsValidIndex(Index) && DrawByTarget[Index] > 0;
		if (bDrawItem && RawTarget != Input.ActorSeat)
		{
			OutError = TEXT("锦囊的自摸项必须指向行动席");
			return false;
		}
		if (RuleSpec.bRequireOtherTarget && !bDrawItem && RawTarget == Input.ActorSeat)
		{
			OutError = TEXT("该锦囊牌定义禁止指定行动席自身，写前拒绝");
			return false;
		}
		if (RuleSpec.MaxDistance > 0)
		{
			const int32 Dist = FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, EquipRulesByCardId, Input.ActorSeat, RawTarget, ExcludedBacking,
				GetAura(Input.ActorSeat, ExcludedBacking).Offensive + GetAura(RawTarget, ExcludedBacking).Defensive);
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
	TArray<TPair<int32, int32>> RewrittenTargets;
	TArray<FString> TargetResolveLogs;
	TArray<int32> TargetDrawCounts;
	for (int32 Index = 0; Index < EffectiveTargetSeats.Num(); ++Index)
	{
		const int32 RawTarget = EffectiveTargetSeats[Index];
		int32 FinalTarget = RawTarget;
		const int32 RuleRewriteTo = GetProfile(RawTarget).TrickRewriteTargetSeat;
		if (RuleRewriteTo != INDEX_NONE && IsSeatAlive(RuleRewriteTo))
		{
			FinalTarget = RuleRewriteTo;
			RewrittenTargets.Emplace(RawTarget, FinalTarget);
			TargetResolveLogs.Add(FString::Printf(TEXT("TrickTargetRewritten:From=%d:To=%d"), RawTarget, FinalTarget));
		}
		const bool bRuleImmune = GetProfile(FinalTarget).bImmuneToTricks;
		if (IsSeatAlive(FinalTarget) && !bRuleImmune)
		{
			PreResolvedTargets.Add(FinalTarget);
			if (!DrawByTarget.IsEmpty()) TargetDrawCounts.Add(DrawByTarget[Index]);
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
	if (Input.Kind == EHKTrickKind::NormalDiscardOrSteal)
	{
		// 写前拦截目标手牌、装备、判定三区均为空的无效过拆/顺牵，避免空选牌白费锦囊与触发无意义无懈窗。
		bool bHasAnySelectable = false;
		for (int32 T : PreResolvedTargets)
		{
			if (Zones.GetHandCards(T).Num() + Zones.GetAllEquipmentCards(T).Num() + Zones.GetJudgmentCards(T).Num() > 0)
			{
				bHasAnySelectable = true;
				break;
			}
		}
		if (!bHasAnySelectable)
		{
			OutError = TEXT("目标手牌区、装备区与判定区均为空，无法选牌");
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
	PreviewMoveIn.bActiveCardUse = !bInternalCall;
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
	const bool bIsGroupAttack = (Input.Kind == EHKTrickKind::GroupSavage || Input.Kind == EHKTrickKind::GroupArrows);
	bool bMoveNeedsWin = false;
	bool bDeferredC03NeedsWin = false;
	if (!PreviewCardMoveNeedsWindow(PreviewMoveIn, true, bMoveNeedsWin, OutError, bIsGroupAttack ? &bDeferredC03NeedsWin : nullptr))
	{
		return false;
	}

	const TArray<FString> EffAllowedNullify = bOfficialNormalTrick
		? CatalogCard->ResponseCardIds : Input.AllowedNullifyCardIds;
	const int32 EffectiveAmount = RuleSpec.FixedAmount > 0 ? RuleSpec.FixedAmount : 1;
	const bool bCanNullify = RuleSpec.bDefaultNullifiable && !(Input.Kind == EHKTrickKind::Duel && ActorProf.bHasUnnullifiableDuel);
	if (bIsNewRoot)
	{
		const FString WlStr = EncodeWhitelistForDiagnostic(TEXT("Nullify="), EffAllowedNullify);
		FString Targets;
		for (int32 Index = 0; Index < PreResolvedTargets.Num(); ++Index)
		{
			const int32 Draw = TargetDrawCounts.IsValidIndex(Index) ? TargetDrawCounts[Index] : 0;
			Targets += FString::Printf(TEXT("[Seat=%d,Kind=%d,Amount=%d]"), PreResolvedTargets[Index],
				static_cast<int32>(Draw ? EHKTrickKind::NormalDraw : Input.Kind), Draw ? Draw : EffectiveAmount);
		}
		const FString Cmd = FString::Printf(TEXT("BeginTrick(Actor=%d,Card=%s,Targets=%s,CanNullify=%d,%s)"),
			Input.ActorSeat, *ResolvedCardId, *Targets, bCanNullify, *WlStr);
		if (!BeginFreshRootScope(Cmd, { WlStr }, false, OutError, false))
		{
			return false;
		}
	}

	bool bDeferred = false;
	if (!PublishActionPreflight(EHKAtomicMoment::C02, Input.ActorSeat, PreResolvedTargets.Num() == 1 ? PreResolvedTargets[0] : INDEX_NONE, ResolvedCardId,
		[Input, bInternalCall](FHKBattleFlowKernel& Battle, FString& Error)
		{
			uint64 Event = 0;
			return Battle.BeginTrickInternal(Input, bInternalCall, Event, Error);
		}, bDeferred, OutError)) return false;
	if (bDeferred)
	{
		OutRootEventId = CurrentRootEventId;
		return true;
	}

	const int32 NeededSlots = 1 + (bMoveNeedsWin ? 1 : 0) + (bDeferredC03NeedsWin ? 1 : 0);
	if (!TryReserveBudgetSlots(NeededSlots, TEXT("TrickBeginPreReserve"), OutError))
	{
		return false;
	}

	int32 PoolIdx = INDEX_NONE;
	uint32 PoolGen = 0U;
	FTrickContext& Ctx = Pools.Trick.Acquire(PoolIdx, PoolGen);
	Ctx.Input = Input;
	Ctx.Input.AllowedNullifyCardIds = EffAllowedNullify;
	Ctx.bAskEmptyHand = !bOfficialNormalTrick && bInternalCall && !Input.AllowedNullifyCardIds.IsEmpty();
	Ctx.ResolvedEffectiveCardId = ResolvedCardId;
	Ctx.DerivedAmount = EffectiveAmount;
	Ctx.bDerivedStealToActor = RuleSpec.bIsSteal;
	// 原生、转化、零底牌的可否无懈均由规则能力推导，绝不由外部输入自报覆盖。
	Ctx.bDerivedCanBeNullified = bCanNullify;
	Ctx.bHasReservedDeferredC03 = bDeferredC03NeedsWin;
	Ctx.ResolvedTargets = MoveTemp(PreResolvedTargets);
	Ctx.TargetDrawCounts = MoveTemp(TargetDrawCounts);
	Ctx.RewrittenTargets = MoveTemp(RewrittenTargets);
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
		// PushFrame 失败路径的 ReleasePoolSlot(TrickResolve) 已释放 bHasReservedDeferredC03，此处仅释必要移牌窗格防双释放。
		if (bMoveNeedsWin) ReleaseReservedBudgetSlots(1);
		return false;
	}
	ConsumeSourceAuthorization(MatchedAuthSourceId, false, ScopeSeat);
	OutRootEventId = TrickEv;
	if (bIsNewRoot && !Input.SourceKey.IsEmpty())
	{
		FHeroKillVirtualCard Virtual;
		if (!FHeroKillVirtualCard::TryCreate(ResolvedCardId, Input.SourceKey, TrickEv, Input.BackingCardIds,
			Zones.GetAllEntityCards(), Virtual, OutError))
		{
			SealFault(EHKFaultCode::InternalWriteFailure, Input.SourceKey, OutError);
			return false;
		}
		LastVirtualCard = MoveTemp(Virtual);
	}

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
	TArray<FHKAtomicFactRecord> DeferredUseFacts;
	TArray<TArray<FHKCandidateEntry>> DeferredUseCands;
	if (!CommitCardMove(MoveTemp(PreviewMoveIn), true, MoveRes, OutError, bMoveNeedsWin,
		bIsGroupAttack ? &DeferredUseFacts : nullptr, bIsGroupAttack ? &DeferredUseCands : nullptr))
	{
		if (FTrickContext* FailCtx = Pools.Trick.Find(PoolIdx, PoolGen))
		{
			if (FailCtx->bHasReservedDeferredC03)
			{
				FailCtx->bHasReservedDeferredC03 = false;
				ReleaseReservedBudgetSlots(1);
			}
		}
		return false;
	}
	if (bIsGroupAttack)
	{
		if (FTrickContext* TC = Pools.Trick.Find(PoolIdx, PoolGen))
		{
			TC->DeferredUseCardProjections = MoveTemp(DeferredUseFacts);
			TC->DeferredUseCardCandidates = MoveTemp(DeferredUseCands);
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
