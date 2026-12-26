// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的唯一移牌/摸牌/结算回收写点包装、强类型牌种角色与转化授权校验及顺次三区脱敏选牌帧。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::RecycleSettlementCardsForEvent(uint64 OwnerEventId, int32 ActorSeat, FString& OutError, bool bPushWindow)
{
	const TArray<int32> StillOwned = Zones.GetSettlementCardsByEvent(OwnerEventId);
	if (StillOwned.Num() == 0)
	{
		return true;
	}

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = OwnerEventId;
	MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::SettlementFinish;
	MoveIn.ReasonTag = TEXT("SettlementFinish");
	for (int32 CardId : StillOwned)
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = FHeroKillCardLocation::MakeSettlement(OwnerEventId);
		Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveIn.BatchRequest.Items.Add(Item);
	}
	FHKCardMoveWriteResult Res;
	return CommitCardMove(MoveTemp(MoveIn), bPushWindow, Res, OutError);
}

bool FHKBattleFlowKernel::CommitCardMove(FHKCardMoveWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError, bool bUsePreReservedSlot)
{
	bool bNeedReserve = false;
	if (!PreviewCardMoveNeedsWindow(Input, bPushWindow, bNeedReserve, OutError))
	{
		return false;
	}
	bool bHasReservedSlot = false;
	if (bNeedReserve)
	{
		if (bUsePreReservedSlot)
		{
			bHasReservedSlot = true;
		}
		else
		{
			if (!TryReserveBudgetSlots(1, TEXT("CommitCardMoveWindow"), OutError))
			{
				return false;
			}
			bHasReservedSlot = true;
		}
	}
	else if (bUsePreReservedSlot)
	{
		ReleaseReservedBudgetSlots(1);
	}

	OutResult = FHKCardMoveWritePoint::CommitMoveBatch(Zones, Registry, EquipEntityToSourceId, DelayedBindings, NextFactId, Input);
	if (!OutResult.bSuccess)
	{
		if (bHasReservedSlot)
		{
			ReleaseReservedBudgetSlots(1);
		}
		OutError = OutResult.ErrorReason;
		return false;
	}
	SyncEquipmentListenersForCardMove(Input);
	if (bPushWindow)
	{
		return PublishAndPushWindow(OutResult.Projections, Input.EventId, true, OutError, bHasReservedSlot);
	}
	for (const FHKAtomicFactRecord& P : OutResult.Projections)
	{
		PublishedFacts.Add(P);
	}
	return true;
}

bool FHKBattleFlowKernel::CommitDrawCards(FHKDrawWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError)
{
	bool bNeedReserve = false;
	if (!PreviewDrawNeedsWindow(Input, bPushWindow, bNeedReserve, OutError))
	{
		return false;
	}
	if (bNeedReserve && !TryReserveBudgetSlots(1, TEXT("CommitDrawWindow"), OutError))
	{
		return false;
	}

	OutResult = FHKCardMoveWritePoint::CommitDraw(Zones, Rng, NextFactId, Input);
	if (!OutResult.bSuccess)
	{
		if (bNeedReserve)
		{
			ReleaseReservedBudgetSlots(1);
		}
		OutError = OutResult.ErrorReason;
		return false;
	}
	if (bPushWindow)
	{
		return PublishAndPushWindow(OutResult.Projections, Input.EventId, true, OutError, bNeedReserve);
	}
	for (const FHKAtomicFactRecord& P : OutResult.Projections)
	{
		PublishedFacts.Add(P);
	}
	return true;
}

EHKCardRole FHKBattleFlowKernel::ResolveNativeCardRole(const FString& CardId) const
{
	if (const FHKCardEffectParamOverride* Override = CardEffectParamsByCardId.Find(CardId))
	{
		if (Override->Role != EHKCardRole::None)
		{
			return Override->Role;
		}
	}
	if (CardId == TEXT("CARD_STRIKE") || CardId == TEXT("CARD_DEMO_STRIKE") || CardId == TEXT("CARD_SHA"))
	{
		return EHKCardRole::Strike;
	}
	if (CardId == TEXT("CARD_DODGE") || CardId == TEXT("CARD_DEMO_DODGE") || CardId == TEXT("CARD_SHAN"))
	{
		return EHKCardRole::Dodge;
	}
	if (CardId == TEXT("CARD_PEACH") || CardId == TEXT("CARD_DEMO_PEACH") || CardId == TEXT("CARD_YAO") || CardId == TEXT("CARD_HEAL"))
	{
		return EHKCardRole::Peach;
	}
	if (CardId == TEXT("CARD_NULLIFY") || CardId == TEXT("CARD_DEMO_NULLIFY") || CardId == TEXT("CARD_WUXIE"))
	{
		return EHKCardRole::Nullify;
	}
	return EHKCardRole::None;
}

bool FHKBattleFlowKernel::IsSupportedListenerAction(EHKFlowListenerAction Action, bool bAllowTestConfirmOnly, FString& OutError)
{
	switch (Action)
	{
	case EHKFlowListenerAction::DrawCards:
	case EHKFlowListenerAction::RecoverHp:
	case EHKFlowListenerAction::DealSkillDamage:
	case EHKFlowListenerAction::CounterStrikeBack:
	case EHKFlowListenerAction::FollowupBonusSlash:
	case EHKFlowListenerAction::RevengeChoiceOrDamage:
	case EHKFlowListenerAction::ClaimSettlementBaseCard:
	case EHKFlowListenerAction::ReplaceNormalDraw:
	case EHKFlowListenerAction::ModifyNormalDrawDelta:
	case EHKFlowListenerAction::BeginTrick:
	case EHKFlowListenerAction::BeginSpecialInteraction:
	case EHKFlowListenerAction::ModifyDamageDelta:
		return true;
	case EHKFlowListenerAction::SuspendConfirmOnly:
		if (bAllowTestConfirmOnly)
		{
			return true;
		}
		OutError = TEXT("监听动作 SuspendConfirmOnly 仅允许在测试构造下注册，生产路径拒绝");
		return false;
	case EHKFlowListenerAction::None:
		OutError = TEXT("监听动作未指定(None)，拒绝注册");
		return false;
	case EHKFlowListenerAction::InheritDiscardedCards:
		OutError = TEXT("监听动作暂未支持(InheritDiscardedCards)，拒绝注册");
		return false;
	case EHKFlowListenerAction::LoadoutSkill:
		OutError = TEXT("监听动作 LoadoutSkill 只能由配装装配层生成，拒绝直接注册");
		return false;
	case EHKFlowListenerAction::DisableSourceThisTurn:
		OutError = TEXT("监听动作暂未支持(DisableSourceThisTurn)，拒绝注册");
		return false;
	default:
		OutError = FString::Printf(TEXT("监听动作未知(%d)，拒绝注册"), static_cast<int32>(Action));
		return false;
	}
}

bool FHKBattleFlowKernel::ValidateListenerSpec(const FHKFlowListenerSpec& Spec, bool bAllowTestConfirmOnly, FString& OutError)
{
	if (!IsSupportedListenerAction(Spec.Action, bAllowTestConfirmOnly, OutError))
	{
		return false;
	}
	if (Spec.Action == EHKFlowListenerAction::ModifyDamageDelta && Spec.Registration.ListenMoment != EHKAtomicMoment::H02)
	{
		OutError = TEXT("伤害修正监听只能订阅伤害修正时刻 H02，拒绝注册");
		return false;
	}
	return true;
}

bool FHKBattleFlowKernel::ValidateSourceAuthorization(
	int32 Seat,
	const FString& SourceKey,
	uint64 SourceInstanceId,
	uint32 SourceGeneration,
	EHKSourceAuthPurpose Purpose,
	EHKCardRole RequiredRole,
	const FString& EffectiveCardId,
	bool bIsZeroBacking,
	uint64 CurrentOpportunitySeq,
	uint64* OutMatchedInstanceId,
	bool bCheckQuota) const
{
	if (OutMatchedInstanceId)
	{
		*OutMatchedInstanceId = 0ULL;
	}
	if (!IsSeatAlive(Seat) || Purpose == EHKSourceAuthPurpose::None)
	{
		return false;
	}
	if (SourceInstanceId == 0ULL || SourceGeneration == 0U)
	{
		return false;
	}

	const FHKSourceInstance* Found = Registry.FindInstance(SourceInstanceId);
	if (!Found || !Found->bActive || !Found->bOwnerAlive || Found->DisableTokens.Num() > 0)
	{
		return false;
	}
	if (Found->Spec.OwnerSeat != Seat || Found->SourceGeneration != SourceGeneration)
	{
		return false;
	}
	if (SourceKey.IsEmpty() || !Found->Spec.SkillId.Equals(SourceKey, ESearchCase::CaseSensitive))
	{
		return false;
	}
	if (bIsZeroBacking ? !Found->Spec.bAllowZeroBacking : !Found->Spec.bAllowVirtualConvert)
	{
		return false;
	}
	if (!Found->Spec.AllowedAuthPurposes.Contains(Purpose))
	{
		return false;
	}
	if (RequiredRole != EHKCardRole::None && !Found->Spec.AllowedAuthRoles.Contains(RequiredRole))
	{
		return false;
	}
	if (!Found->Spec.AllowedEffectiveCardIds.IsEmpty()
		&& (EffectiveCardId.IsEmpty() || !Found->Spec.AllowedEffectiveCardIds.Contains(EffectiveCardId)))
	{
		return false;
	}
	if (Found->Spec.BoundOpportunitySeq != 0ULL && Found->Spec.BoundOpportunitySeq != CurrentOpportunitySeq)
	{
		return false;
	}
	if (bCheckQuota && !HasAvailableQuotaWithSeals(*Found))
	{
		return false;
	}
	FString IgnoredReason;
	if (bIsZeroBacking && !ValidateLoadoutConvert(*Found, 0, IgnoredReason))
	{
		return false;
	}
	if (OutMatchedInstanceId)
	{
		*OutMatchedInstanceId = Found->SourceInstanceId;
	}
	return true;
}

void FHKBattleFlowKernel::ConsumeSourceAuthorization(uint64 SourceInstanceId, bool bQuotaHandledByListener)
{
	if (SourceInstanceId == 0ULL)
	{
		return;
	}
	const FHKSourceInstance* Inst = Registry.FindInstance(SourceInstanceId);
	if (!Inst)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("ConsumeSourceAuthorization"), TEXT("授权来源实例不存在"));
		return;
	}
	const uint32 ExpectedGen = Inst->SourceGeneration;
	const bool bSingleUse = Inst->Spec.bSingleUseOpportunity;
	// 授权预检和提交在同一次推进内完成，限次与单次机会须在子窗执行前同时生效。
	FString Error;
	if (!bQuotaHandledByListener && !TryConsumeSourceQuotaUnified(SourceInstanceId, ExpectedGen, Error))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("ConsumeSourceAuthorization"), Error);
		return;
	}
	if (bSingleUse && !Registry.TryDeactivateSource(SourceInstanceId, ExpectedGen, NextCommitSeq++, Error))
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("ConsumeSourceAuthorization"), Error);
	}
}

bool FHKBattleFlowKernel::IsConvertSourceAuthorizedForRole(
	int32 Seat,
	const FString& SourceKey,
	EHKCardRole RequiredRole,
	EHKSourceAuthPurpose Purpose,
	uint64 SourceInstanceId,
	uint32 SourceGeneration,
	const FString& EffectiveCardId,
	uint64* OutMatchedInstanceId,
	uint64 ExplicitOpportunitySeq) const
{
	if (RequiredRole == EHKCardRole::None)
	{
		return false;
	}
	EHKSourceAuthPurpose ResolvedPurpose = Purpose;
	if (ResolvedPurpose == EHKSourceAuthPurpose::None)
	{
		switch (RequiredRole)
		{
		case EHKCardRole::Strike: ResolvedPurpose = EHKSourceAuthPurpose::StrikeActive; break;
		case EHKCardRole::Dodge: ResolvedPurpose = EHKSourceAuthPurpose::DodgeResponse; break;
		case EHKCardRole::Peach: ResolvedPurpose = EHKSourceAuthPurpose::DyingRescue; break;
		case EHKCardRole::Trick: ResolvedPurpose = EHKSourceAuthPurpose::TrickUse; break;
		case EHKCardRole::Nullify: ResolvedPurpose = EHKSourceAuthPurpose::NullifyResponse; break;
		default: return false;
		}
	}
	const uint64 OppSeq = (ExplicitOpportunitySeq != 0ULL) ? ExplicitOpportunitySeq : (OpenRequest.bOpen ? OpenRequest.RequestSeq : 0ULL);
	return ValidateSourceAuthorization(Seat, SourceKey, SourceInstanceId, SourceGeneration, ResolvedPurpose, RequiredRole, EffectiveCardId, false, OppSeq, OutMatchedInstanceId);
}

bool FHKBattleFlowKernel::IsCardAuthorizedForRole(
	int32 Seat,
	const FHeroKillEntityCard& Card,
	EHKCardRole RequiredRole,
	const FString& SourceKey,
	bool bUseVirtualConvert,
	EHKSourceAuthPurpose Purpose,
	uint64 SourceInstanceId,
	uint32 SourceGeneration,
	const FString& EffectiveCardId,
	uint64* OutMatchedInstanceId,
	uint64 ExplicitOpportunitySeq) const
{
	if (RequiredRole == EHKCardRole::None)
	{
		return false;
	}
	if (bUseVirtualConvert)
	{
		return IsConvertSourceAuthorizedForRole(Seat, SourceKey, RequiredRole, Purpose, SourceInstanceId, SourceGeneration, EffectiveCardId, OutMatchedInstanceId, ExplicitOpportunitySeq);
	}
	return ResolveNativeCardRole(Card.CardId) == RequiredRole;
}

bool FHKBattleFlowKernel::HasExplicitSourceFields(const FHKFlowDecisionSubmission& Sub, bool bIgnoreActionKey)
{
	return (!bIgnoreActionKey && !Sub.ChosenActionKey.IsEmpty())
		|| Sub.ChosenSourceInstanceId != 0ULL
		|| Sub.ChosenSourceGeneration != 0U;
}

namespace HKDecisionPolicyInternal
{
	/** 按请求种类登记的决策提交来源声明策略；未登记种类默认按最严格纯原生策略拦截。 */
	struct FHKDecisionSourcePolicy
	{
		bool bAllowVirtualConvert = false;
		bool bAllowZeroBackingSource = false;
		bool bActionKeyIsModeSelector = false;
	};

	static FHKDecisionSourcePolicy ResolvePolicy(EHKFlowRequestKind Kind)
	{
		switch (Kind)
		{
		case EHKFlowRequestKind::StrikeDodge:
		case EHKFlowRequestKind::DuelResponseSlash:
		case EHKFlowRequestKind::GroupTrickRespond:
			return { true, false, false };
		case EHKFlowRequestKind::DyingRescue:
		case EHKFlowRequestKind::CollateralStrikeOrYield:
			return { true, true, false };
		case EHKFlowRequestKind::StrikeAfterDodgeChoice:
			return { true, true, true };
		case EHKFlowRequestKind::DamageRevengeChoice:
			return { false, false, true };
		default:
			return { false, false, false };
		}
	}
}

bool FHKBattleFlowKernel::ValidateDecisionSubmissionPolicy(const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	const HKDecisionPolicyInternal::FHKDecisionSourcePolicy Policy = HKDecisionPolicyInternal::ResolvePolicy(Sub.Kind);
	const bool bHasSingleCard = (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId);
	const bool bHasCardArray = (Sub.ChosenEntityCardIds.Num() > 0);
	const bool bHasEntityCard = bHasSingleCard || bHasCardArray;
	const bool bHasSource = HasExplicitSourceFields(Sub, Policy.bActionKeyIsModeSelector);

	if (bHasSingleCard && bHasCardArray)
	{
		OutError = TEXT("禁止同时提交单牌字段与多底牌数组字段，保留原请求");
		return false;
	}
	if (bHasCardArray)
	{
		for (int32 CardId : Sub.ChosenEntityCardIds)
		{
			if (CardId == FHeroKillEntityCard::InvalidEntityCardId)
			{
				OutError = TEXT("多底牌数组包含非法实体牌编号，保留原请求");
				return false;
			}
		}
		const bool bAllowsNonConvertCostArray = (Sub.Kind == EHKFlowRequestKind::DamageRevengeChoice)
			|| (Sub.Kind == EHKFlowRequestKind::WindowSkillConfirm);
		if (!Sub.bUseVirtualConvert && !bAllowsNonConvertCostArray)
		{
			OutError = TEXT("非转化响应禁止提交多底牌数组，保留原请求");
			return false;
		}
	}

	if (Sub.OrderedTokens.Num() > 0 && Sub.OrderedInstanceIds.Num() > 0)
	{
		OutError = TEXT("禁止同时提交令牌序列与裸实例序列，保留原请求");
		return false;
	}

	if (!Sub.bAccept)
	{
		if (Sub.bUseVirtualConvert || Sub.bUseArmorZeroBacking || Sub.bIsLvZhiPoisonKill || bHasSource)
		{
			OutError = TEXT("放弃或取消决策禁止携带转化、特化或显式来源字段，保留原请求");
			return false;
		}
		return true;
	}

	if (Sub.bUseArmorZeroBacking)
	{
		if (Sub.Kind != EHKFlowRequestKind::StrikeDodge
			|| bHasEntityCard || Sub.ChosenToken != 0ULL
			|| Sub.bUseVirtualConvert || HasExplicitSourceFields(Sub))
		{
			OutError = TEXT("防具零底牌判定禁止跨请求使用或混带实体牌、令牌、转化与来源字段，保留原请求");
			return false;
		}
		return true;
	}

	if (Sub.bIsLvZhiPoisonKill)
	{
		if (Sub.Kind != EHKFlowRequestKind::DyingRescue
			|| Sub.bUseVirtualConvert || HasExplicitSourceFields(Sub))
		{
			OutError = TEXT("鸩杀仅收原生实体药，禁止跨请求使用、声明转化或携带显式来源字段，保留原请求");
			return false;
		}
		return true;
	}

	if (Sub.bUseVirtualConvert)
	{
		if (!Policy.bAllowVirtualConvert)
		{
			OutError = TEXT("当前请求不支持转化声明，保留原请求");
			return false;
		}
		if (!bHasEntityCard)
		{
			OutError = TEXT("零底牌响应禁止声明转化标志，保留原请求");
			return false;
		}
		return true;
	}

	if (bHasEntityCard)
	{
		if (bHasSource)
		{
			OutError = TEXT("原生实体响应禁止携带显式来源字段，保留原请求");
			return false;
		}
	}
	else if (bHasSource && !Policy.bAllowZeroBackingSource)
	{
		OutError = TEXT("当前请求无底牌路径不支持显式来源字段，保留原请求");
		return false;
	}

	return true;
}

bool FHKBattleFlowKernel::TryDisableSourceByToken(uint64 SourceInstanceId, const FString& Token, FString& OutError)
{
	bool bChanged = false;
	return Registry.TryAddDisableToken(SourceInstanceId, Token, bChanged, OutError);
}

bool FHKBattleFlowKernel::TryEnableSourceByToken(uint64 SourceInstanceId, const FString& Token, FString& OutError)
{
	bool bRestored = false;
	return Registry.TryRemoveDisableToken(SourceInstanceId, Token, bRestored, OutError);
}

EHeroKillCardSuit FHKBattleFlowKernel::ResolveEffectiveSuitForSeat(EHeroKillCardSuit RawSuit, int32 Seat) const
{
	if (RawSuit == EHeroKillCardSuit::None)
	{
		return EHeroKillCardSuit::None;
	}
	TArray<FHKEffectiveSuitRule> ActiveRules;
	ActiveRules.Reserve(EffectiveSuitRules.Num());
	for (const FHKEffectiveSuitRule& Rule : EffectiveSuitRules)
	{
		if (Rule.SourceInstanceId != 0ULL)
		{
			const FHKSourceInstance* Inst = Registry.FindInstance(Rule.SourceInstanceId);
			if (!Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->DisableTokens.Num() > 0)
			{
				continue;
			}
		}
		ActiveRules.Add(Rule);
	}
	const EHeroKillCardSuit RuleSuit = FHKEffectiveSuitResolver::ResolveEffectiveSuit(RawSuit, Seat, ActiveRules);
	if (RuleSuit != RawSuit)
	{
		return RuleSuit;
	}
	const FHKSeatCombatProfile Prof = GetProfile(Seat);
	if (Prof.EffectiveSuitOverride != EHeroKillCardSuit::None)
	{
		return Prof.EffectiveSuitOverride;
	}
	return RawSuit;
}

void FHKBattleFlowKernel::SyncEquipmentListenersForCardMove(const FHKCardMoveWriteInput& Input)
{
	if (EquipListenersByCardId.IsEmpty())
	{
		return;
	}
	for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
	{
		if (Item.FromLocation.Zone == EHeroKillCardZone::Equipment)
		{
			if (TArray<uint64>* OldIds = EquipBoundSourceIdsByEntityId.Find(Item.EntityCardId))
			{
				for (uint64 OldId : *OldIds)
				{
					FString IgnErr;
					if (const FHKSourceInstance* OldInst = Registry.FindInstance(OldId))
					{
						Registry.TryDeactivateSource(OldId, OldInst->SourceGeneration, NextCommitSeq++, IgnErr);
					}
					ListenersBySourceId.Remove(OldId);
				}
				EquipBoundSourceIdsByEntityId.Remove(Item.EntityCardId);
			}
		}
		if (Item.ToLocation.Zone == EHeroKillCardZone::Equipment)
		{
			const FHeroKillEntityCard* Card = Zones.FindEntityCard(Item.EntityCardId);
			if (!Card)
			{
				continue;
			}
			if (const TArray<FHKFlowListenerSpec>* Templates = EquipListenersByCardId.Find(Card->CardId))
			{
				TArray<uint64>& BoundIds = EquipBoundSourceIdsByEntityId.FindOrAdd(Item.EntityCardId);
				for (const FHKFlowListenerSpec& Tpl : *Templates)
				{
					FString IgnErr;
					const bool bAllowTestConfirm =
#if WITH_DEV_AUTOMATION_TESTS
						true;
#else
						false;
#endif
					if (!ValidateListenerSpec(Tpl, bAllowTestConfirm, IgnErr))
					{
						continue;
					}
					FHKFlowListenerSpec BoundSpec = Tpl;
					BoundSpec.Registration.OwnerSeat = Item.ToLocation.OwnerSeat;
					BoundSpec.Registration.Category = EHKSourceCategory::Equipment;
					BoundSpec.Registration.SameNamePolicy = EHKSourceMergePolicy::Independent;
					BoundSpec.Registration.AnchorKey = FString::Printf(TEXT("Equip:%d"), Item.EntityCardId);
					uint64 NewSrcId = 0ULL;
					uint32 NewGen = 0U;
					if (Registry.TryRegisterSource(BoundSpec.Registration, NextCommitSeq++, NewSrcId, NewGen, IgnErr))
					{
						ListenersBySourceId.Add(NewSrcId, MoveTemp(BoundSpec));
						BoundIds.Add(NewSrcId);
					}
				}
			}
		}
	}
}

bool FHKBattleFlowKernel::ValidateAuthorizedBackingCardConstraints(
	int32 Seat,
	uint64 MatchedAuthSourceId,
	const TArray<const FHeroKillEntityCard*>& BackingCards,
	FString& OutError) const
{
	const FHKSourceInstance* AuthInst = Registry.FindInstance(MatchedAuthSourceId);
	if (!AuthInst)
	{
		OutError = TEXT("授权来源实例不存在，整批拒绝并保留原请求");
		return false;
	}
	// 配装转化技的底牌张数由辅印修正后的有效费用决定，不使用静态上下限。
	if (!ValidateLoadoutConvert(*AuthInst, BackingCards.Num(), OutError))
	{
		return false;
	}
	// 统一按来源校验底牌数量上下限（未显式设置上限时默认至多 2 张）、装备区许可与有效花色/颜色约束。
	if (AuthInst->Spec.MinBackingCards > 0 && BackingCards.Num() < AuthInst->Spec.MinBackingCards)
	{
		OutError = FString::Printf(TEXT("转化底牌数量不足（需要至少 %d 张，实际 %d 张），保留原请求"),
			AuthInst->Spec.MinBackingCards, BackingCards.Num());
		return false;
	}
	const int32 EffMaxCards = (AuthInst->Spec.MaxBackingCards > 0) ? AuthInst->Spec.MaxBackingCards : 2;
	if (BackingCards.Num() > EffMaxCards)
	{
		OutError = FString::Printf(TEXT("转化底牌数量超限（至多 %d 张，实际 %d 张），保留原请求"),
			EffMaxCards, BackingCards.Num());
		return false;
	}
	for (const FHeroKillEntityCard* BCard : BackingCards)
	{
		if (!BCard)
		{
			OutError = TEXT("转化底牌实体无效，保留原请求");
			return false;
		}
		if (!AuthInst->Spec.bAllowBackingFromEquipment && BCard->Location.Zone == EHeroKillCardZone::Equipment)
		{
			OutError = TEXT("该转化来源禁止使用装备区卡牌作为底牌，保留原请求");
			return false;
		}
		const EHeroKillCardSuit EffSuit = ResolveEffectiveSuitForSeat(BCard->Suit, Seat);
		if (AuthInst->Spec.RequiredBackingSuit != EHeroKillCardSuit::None && EffSuit != AuthInst->Spec.RequiredBackingSuit)
		{
			OutError = TEXT("转化底牌有效花色不满足来源要求，保留原请求");
			return false;
		}
		if (AuthInst->Spec.RequiredBackingColor != EHeroKillCardColor::None
			&& FHeroKillCardAttributeRules::DeriveColorFromSuit(EffSuit) != AuthInst->Spec.RequiredBackingColor)
		{
			OutError = TEXT("转化底牌有效颜色不满足来源要求，保留原请求");
			return false;
		}
	}
	return true;
}

bool FHKBattleFlowKernel::TryCollectAuthorizedResponseBackingCards(
	int32 Seat,
	const FHKFlowDecisionSubmission& Sub,
	EHKCardRole RequiredRole,
	EHKSourceAuthPurpose Purpose,
	const FString& EffectiveCardId,
	bool bAllowEquipmentOnConvert,
	TArray<const FHeroKillEntityCard*>& OutCards,
	uint64& OutMatchedAuthId,
	FString& OutError,
	uint64 ExplicitOpportunitySeq,
	const TArray<FString>* OptionalNativeWhitelist) const
{
	OutCards.Reset();
	OutMatchedAuthId = 0ULL;
	OutError.Reset();

	if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId && Sub.ChosenEntityCardIds.Num() > 0)
	{
		OutError = TEXT("禁止同时声明单牌与多底牌数组，保留原请求");
		return false;
	}

	TArray<int32> CandidateIds;
	if (Sub.ChosenEntityCardIds.Num() > 0)
	{
		if (!Sub.bUseVirtualConvert)
		{
			OutError = TEXT("原生单牌响应禁止提交多底牌数组，保留原请求");
			return false;
		}
		CandidateIds = Sub.ChosenEntityCardIds;
	}
	else if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId)
	{
		CandidateIds.Add(Sub.ChosenEntityCardId);
	}
	else
	{
		OutError = TEXT("缺少响应实体底牌，保留原请求");
		return false;
	}

	TSet<int32> SeenIds;
	for (int32 CardId : CandidateIds)
	{
		if (CardId == FHeroKillEntityCard::InvalidEntityCardId || SeenIds.Contains(CardId))
		{
			OutError = TEXT("多底牌响应包含非法或重复实体牌，整批拒绝并保留原请求");
			return false;
		}
		SeenIds.Add(CardId);
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardId);
		const bool bValidZone = Card && Card->Location.OwnerSeat == Seat
			&& (Card->Location.Zone == EHeroKillCardZone::Hand
				|| (Sub.bUseVirtualConvert && bAllowEquipmentOnConvert && Card->Location.Zone == EHeroKillCardZone::Equipment));
		if (!bValidZone)
		{
			OutError = TEXT("响应底牌不在应答席合法牌区中，整批拒绝并保留原请求");
			return false;
		}
		OutCards.Add(Card);
	}

	if (Sub.bUseVirtualConvert)
	{
		if (!IsConvertSourceAuthorizedForRole(Seat, Sub.ChosenActionKey, RequiredRole, Purpose,
			Sub.ChosenSourceInstanceId, Sub.ChosenSourceGeneration, EffectiveCardId, &OutMatchedAuthId, ExplicitOpportunitySeq))
		{
			OutError = TEXT("多底牌或转化响应未通过授权来源校验，整批拒绝并保留原请求");
			return false;
		}
		if (!ValidateAuthorizedBackingCardConstraints(Seat, OutMatchedAuthId, OutCards, OutError))
		{
			return false;
		}
	}
	else if (OptionalNativeWhitelist && OptionalNativeWhitelist->Num() > 0)
	{
		bool bWhitelistMatched = false;
		for (const FString& Allowed : *OptionalNativeWhitelist)
		{
			if (Allowed.Len() == OutCards[0]->CardId.Len() && Allowed.Equals(OutCards[0]->CardId, ESearchCase::CaseSensitive))
			{
				bWhitelistMatched = true;
				break;
			}
		}
		if (!bWhitelistMatched)
		{
			OutError = TEXT("原生响应牌不满足本次响应白名单，保留原请求");
			return false;
		}
	}
	else if (ResolveNativeCardRole(OutCards[0]->CardId) != RequiredRole)
	{
		OutError = TEXT("原生响应牌种不匹配，保留原请求");
		return false;
	}

	return true;
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKBattleFlowKernel::TestOnly_RegisterAuthSource(const FHKSourceRegistrationSpec& Spec, uint64& OutSourceId, uint32& OutGeneration, FString& OutError)
{
	if (!bStarted)
	{
		OutError = TEXT("对局未开始，无法注册测试授权来源");
		return false;
	}
	FHKSourceRegistrationSpec LocalSpec = Spec;
	const bool bIsSpecialOpp = LocalSpec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialPindian)
		|| LocalSpec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialGongxin)
		|| LocalSpec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialDirectAssign);
	if (LocalSpec.bSingleUseOpportunity && bIsSpecialOpp && LocalSpec.BoundTurnNumber == 0)
	{
		LocalSpec.BoundTurnNumber = TurnNumber;
	}
	return Registry.TryRegisterSource(LocalSpec, NextCommitSeq++, OutSourceId, OutGeneration, OutError);
}

bool FHKBattleFlowKernel::TestOnly_DeactivateSource(uint64 SourceInstanceId, uint32 ExpectedGeneration, FString& OutError)
{
	if (!bStarted)
	{
		OutError = TEXT("对局未开始，无法注销来源");
		return false;
	}
	return Registry.TryDeactivateSource(SourceInstanceId, ExpectedGeneration, NextCommitSeq++, OutError);
}

bool FHKBattleFlowKernel::TestOnly_TriggerCounterStrikeOpportunity(
	int32 AttackerSeat,
	int32 TargetSeat,
	const FString& SourceKey,
	uint64 SourceInstanceId,
	uint32 SourceGeneration,
	uint64& OutRootEventId,
	FString& OutError)
{
	FHKStrikeActionInput CounterIn;
	CounterIn.AttackerSeat = AttackerSeat;
	CounterIn.UsageKind = EHKStrikeUsageKind::CounterStrike;
	CounterIn.TargetSeats = { TargetSeat };
	CounterIn.SourceKey = SourceKey;
	CounterIn.SourceInstanceId = SourceInstanceId;
	CounterIn.SourceGeneration = SourceGeneration;
	CounterIn.bIgnoreDistance = true;
	if (!BeginStrikeInternal(CounterIn, true, OutRootEventId, OutError))
	{
		return false;
	}
	const EHKStepOutcome Adv = Advance();
	if (Adv == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}
#endif

EHKStepOutcome FHKBattleFlowKernel::StepSeqDiscardFrame(int32 FrameIdx)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) return EHKStepOutcome::Faulted;
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FSeqDiscardContext* Ctx = SeqDiscardPool.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepSeqDiscardFrame"), TEXT("选牌弃置帧池槽已失效或世代不匹配"));
		return EHKStepOutcome::Faulted;
	}
	if (FrameStack[FrameIdx].bHasChildResult)
	{
		FrameStack[FrameIdx].bHasChildResult = false;
	}
	if (Ctx->bWaitingDecision)
	{
		return EHKStepOutcome::WaitingInput;
	}
	if (Ctx->CompletedCount >= Ctx->MaxCount || !IsSeatAlive(Ctx->TargetSeat))
	{
		FrameStack[FrameIdx].ChildNumericValue = Ctx->CompletedCount;
		return EHKStepOutcome::Completed;
	}

	// 每次选牌前均重读目标实时三区（手牌暗牌仅给不透明令牌，装备/判定公开实体 ID）。
	TArray<FHKRequestOption> Options;
	Ctx->TokenToEntityId.Reset();
	for (int32 CardId : Zones.GetHandCards(Ctx->TargetSeat))
	{
		const uint64 Tok = NextOpaqueToken++;
		Ctx->TokenToEntityId.Add(Tok, CardId);
		FHKRequestOption Opt;
		Opt.OpaqueToken = Tok;
		Opt.PublicLabel = TEXT("HandCard");
		Opt.Zone = EHeroKillCardZone::Hand;
		Opt.bPublicCard = false;
		Options.Add(Opt);
	}
	for (int32 CardId : Zones.GetAllEquipmentCards(Ctx->TargetSeat))
	{
		const uint64 Tok = NextOpaqueToken++;
		Ctx->TokenToEntityId.Add(Tok, CardId);
		FHKRequestOption Opt;
		Opt.OpaqueToken = Tok;
		Opt.PublicLabel = TEXT("EquipCard");
		Opt.Zone = EHeroKillCardZone::Equipment;
		Opt.bPublicCard = true;
		Opt.PublicEntityCardId = CardId;
		Options.Add(Opt);
	}
	for (int32 CardId : Zones.GetJudgmentCards(Ctx->TargetSeat))
	{
		const uint64 Tok = NextOpaqueToken++;
		Ctx->TokenToEntityId.Add(Tok, CardId);
		FHKRequestOption Opt;
		Opt.OpaqueToken = Tok;
		Opt.PublicLabel = TEXT("DelayedCard");
		Opt.Zone = EHeroKillCardZone::Judgment;
		Opt.bPublicCard = true;
		Opt.PublicEntityCardId = CardId;
		Options.Add(Opt);
	}
	if (Options.Num() == 0)
	{
		FrameStack[FrameIdx].ChildNumericValue = Ctx->CompletedCount;
		return EHKStepOutcome::Completed;
	}

	Ctx->bWaitingDecision = true;
	OpenFlowRequest(FrameEventId, Ctx->ActorSeat, EHKFlowRequestKind::SequentialDiscardSelect, false, TEXT("SeqDiscardSelect"), MoveTemp(Options));
	return EHKStepOutcome::WaitingInput;
}

bool FHKBattleFlowKernel::HandleSeqDiscardDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError)
{
	if (!FrameStack.IsValidIndex(FrameIdx)) { OutError = TEXT("选牌弃置帧索引无效"); return false; }
	const uint64 FrameEventId = FrameStack[FrameIdx].EventId;
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	FSeqDiscardContext* Ctx = SeqDiscardPool.Find(PoolIdx, PoolGen);
	if (!Ctx) { OutError = TEXT("选牌弃置帧池槽已失效"); return false; }

	if (Sub.ChosenToken == 0ULL)
	{
		OutError = TEXT("三区选牌必须提供当前开放请求签发的不透明令牌，禁止裸实体 ID 绕过");
		return false;
	}
	const int32* Found = Ctx->TokenToEntityId.Find(Sub.ChosenToken);
	if (!Found)
	{
		OutError = TEXT("所选不透明令牌无效或已过期，保留原请求");
		return false;
	}
	const int32 EntityId = *Found;
	if (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId && Sub.ChosenEntityCardId != EntityId)
	{
		OutError = TEXT("令牌与实体牌号双重声明冲突，拒绝提交");
		return false;
	}
	TOptional<EHeroKillCardZone> ExpectedZone;
	for (const FHKRequestOption& Opt : OpenRequest.Options)
	{
		if (Opt.OpaqueToken == Sub.ChosenToken)
		{
			ExpectedZone = Opt.Zone;
			break;
		}
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityId);
	if (!Card || Card->Location.OwnerSeat != Ctx->TargetSeat
		|| (ExpectedZone.IsSet() && Card->Location.Zone != ExpectedZone.GetValue()))
	{
		OutError = TEXT("所选弃牌已不在目标实时原选牌区域，保留原请求");
		return false;
	}

	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	Ctx->bWaitingDecision = false;
	++Ctx->CompletedCount;
	const int32 ActorSeatVal = Ctx->ActorSeat;
	const bool bStealVal = Ctx->bStealToActor;

	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId;
	MoveIn.ParentEventId = FrameEventId;
	MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeatVal;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = bStealVal ? EHKCardMoveReason::StealTake : EHKCardMoveReason::DiscardEffect;
	MoveIn.ReasonTag = bStealVal ? TEXT("SeqSteal") : TEXT("SeqDiscard");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = bStealVal ? FHeroKillCardLocation::MakeHand(ActorSeatVal) : FHeroKillCardLocation::MakeDiscardPile();
	MoveIn.BatchRequest.Items.Add(Item);

	FHKCardMoveWriteResult Res;
	return CommitCardMove(MoveTemp(MoveIn), true, Res, OutError);
}
