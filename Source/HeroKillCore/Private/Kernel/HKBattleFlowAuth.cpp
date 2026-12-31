// 版权与工程归属：HeroKill
// 职责：实现牌种角色推导、监听动作白名单校验、来源授权校验、底牌约束、有效花色解析与装备监听同步。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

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
	case EHKFlowListenerAction::JudgmentDraw:
	case EHKFlowListenerAction::DiscardHitEquipment:
	case EHKFlowListenerAction::DrawCards:
	case EHKFlowListenerAction::RecoverHp:
	case EHKFlowListenerAction::DealSkillDamage:
	case EHKFlowListenerAction::CounterStrikeBack:
	case EHKFlowListenerAction::FollowupBonusSlash:
	case EHKFlowListenerAction::RevengeChoiceOrDamage:
	case EHKFlowListenerAction::ClaimSettlementBaseCard:
	case EHKFlowListenerAction::ReplaceNormalDraw:
	case EHKFlowListenerAction::DrawOnTrickUse:
	case EHKFlowListenerAction::ScheduleSkipSeatFullTurn:
	case EHKFlowListenerAction::ModifyNormalDrawDelta:
	case EHKFlowListenerAction::BeginTrick:
	case EHKFlowListenerAction::BeginSpecialInteraction:
	case EHKFlowListenerAction::ModifyDamageDelta:
	case EHKFlowListenerAction::InheritDiscardedCards:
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
	if (Spec.Action == EHKFlowListenerAction::DrawOnTrickUse
		&& (Spec.Registration.ListenMoment != EHKAtomicMoment::C03 || Spec.Registration.SubscriptionRelation != EHKSubscriptionRelation::Actor))
	{
		OutError = TEXT("锦囊摸牌只能监听使用者的 C03");
		return false;
	}
	if (Spec.Action == EHKFlowListenerAction::ScheduleSkipSeatFullTurn
		&& (Spec.Registration.ListenMoment != EHKAtomicMoment::T08 || Spec.Registration.bMandatory
			|| !Spec.bAskConfirm || Spec.bRequireDiscardCost || Spec.Registration.EffectTargetRule != EHKEffectTargetRule::DeferredSelect))
	{
		OutError = TEXT("跳过整回合须在回合结束前由持有者确认选席");
		return false;
	}
	if (Spec.Action == EHKFlowListenerAction::ModifyDamageDelta && Spec.Registration.ListenMoment != EHKAtomicMoment::H02)
	{
		OutError = TEXT("伤害修正监听只能订阅伤害修正时刻 H02，拒绝注册");
		return false;
	}
	if (Spec.Action == EHKFlowListenerAction::InheritDiscardedCards && Spec.Registration.ListenMoment != EHKAtomicMoment::M08)
	{
		OutError = TEXT("弃牌承接监听只能订阅弃牌时刻 M08，拒绝注册");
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
	bool bCheckQuota, int32 ScopeSeat) const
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
	if (bCheckQuota && !HasAvailableQuotaWithSeals(*Found, nullptr, ScopeSeat))
	{
		return false;
	}
	FString IgnoredReason;
	if (bIsZeroBacking && !ValidateLoadoutConvert(*Found, 0, IgnoredReason, ScopeSeat))
	{
		return false;
	}
	if (OutMatchedInstanceId)
	{
		*OutMatchedInstanceId = Found->SourceInstanceId;
	}
	return true;
}

void FHKBattleFlowKernel::ConsumeSourceAuthorization(uint64 SourceInstanceId, bool bQuotaHandledByListener, int32 ScopeSeat)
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
	if (!bQuotaHandledByListener && !TryConsumeSourceQuotaUnified(SourceInstanceId, ExpectedGen, Error, nullptr, ScopeSeat))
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
	uint64 ExplicitOpportunitySeq, int32 ScopeSeat) const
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
	const uint64 OppSeq = (ExplicitOpportunitySeq != 0ULL) ? ExplicitOpportunitySeq : (RequestState.OpenRequest.bOpen ? RequestState.OpenRequest.RequestSeq : 0ULL);
	return ValidateSourceAuthorization(Seat, SourceKey, SourceInstanceId, SourceGeneration, ResolvedPurpose, RequiredRole, EffectiveCardId, false, OppSeq, OutMatchedInstanceId, true, ScopeSeat);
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
	uint64 ExplicitOpportunitySeq, int32 ScopeSeat) const
{
	if (RequiredRole == EHKCardRole::None)
	{
		return false;
	}
	if (bUseVirtualConvert)
	{
		return IsConvertSourceAuthorizedForRole(Seat, SourceKey, RequiredRole, Purpose, SourceInstanceId, SourceGeneration, EffectiveCardId, OutMatchedInstanceId, ExplicitOpportunitySeq, ScopeSeat);
	}
	return ResolveNativeCardRole(Card.CardId) == RequiredRole;
}

bool FHKBattleFlowKernel::TryDisableSourceByToken(uint64 SourceInstanceId, const FString& Token, FString& OutError)
{
	bool bChanged = false;
	const bool bOk = Registry.TryAddDisableToken(SourceInstanceId, Token, bChanged, OutError);
	bAnyProgressThisRound |= bChanged;
	return bOk;
}

bool FHKBattleFlowKernel::TryEnableSourceByToken(uint64 SourceInstanceId, const FString& Token, FString& OutError)
{
	bool bRestored = false;
	const bool bOk = Registry.TryRemoveDisableToken(SourceInstanceId, Token, bRestored, OutError);
	bAnyProgressThisRound |= bRestored;
	return bOk;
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

bool FHKBattleFlowKernel::SyncEquipmentListenersForCardMove(const FHKCardMoveWriteInput& Input, FHKSourceRegistry& Sources,
	TMap<int32, TArray<uint64>>& Bound, TMap<uint64, FHKFlowListenerSpec>& Listeners, uint64& Seq, FString& OutError) const
{
	if (EquipListenersByCardId.IsEmpty())
	{
		return true;
	}
	for (const FHeroKillCardMoveItem& Item : Input.BatchRequest.Items)
	{
		if (Item.FromLocation.Zone == EHeroKillCardZone::Equipment)
		{
			if (TArray<uint64>* OldIds = Bound.Find(Item.EntityCardId))
			{
				for (uint64 OldId : *OldIds)
				{

					if (const FHKSourceInstance* OldInst = Sources.FindInstance(OldId))
					{
						if (!Sources.TryDeactivateSource(OldId, OldInst->SourceGeneration, Input.CommitSeq ? Input.CommitSeq : Seq++, OutError)) return false;
					}
					Listeners.Remove(OldId);
				}
				Bound.Remove(Item.EntityCardId);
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
				TArray<uint64>& BoundIds = Bound.FindOrAdd(Item.EntityCardId);
				for (const FHKFlowListenerSpec& Tpl : *Templates)
				{

					const bool bAllowTestConfirm =
#if WITH_DEV_AUTOMATION_TESTS
						true;
#else
						false;
#endif
					if (Tpl.Registration.Channel == EHKSourceChannel::EventListener)
					{
						if (!ValidateListenerSpec(Tpl, bAllowTestConfirm, OutError)) return false;
					}
					else if (Tpl.Registration.Channel != EHKSourceChannel::Aura && Tpl.Registration.Channel != EHKSourceChannel::Active)
					{
						OutError = TEXT("装备来源通道不支持");
						return false;
					}
					FHKFlowListenerSpec BoundSpec = Tpl;
					BoundSpec.Registration.OwnerSeat = Item.ToLocation.OwnerSeat;
					BoundSpec.Registration.Category = EHKSourceCategory::Equipment;
					BoundSpec.Registration.SameNamePolicy = EHKSourceMergePolicy::Independent;
					BoundSpec.Registration.AnchorKey = FString::Printf(TEXT("Equip:%d"), Item.EntityCardId);
					if (BoundSpec.Action == EHKFlowListenerAction::FollowupBonusSlash && BoundSpec.Registration.AllowedAuthPurposes.IsEmpty())
					{
						BoundSpec.Registration.bAllowZeroBacking = true;
						BoundSpec.Registration.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::StrikeFollowup);
						BoundSpec.Registration.AllowedAuthRoles.Add(EHKCardRole::Strike);
					}
					uint64 NewSrcId = 0ULL;
					uint32 NewGen = 0U;
					// 新来源与入槽事实共用提交序号，才能监听本次入槽。
					if (!Sources.TryRegisterSource(BoundSpec.Registration, Input.CommitSeq ? Input.CommitSeq : Seq++, NewSrcId, NewGen, OutError)) return false;
					Listeners.Add(NewSrcId, MoveTemp(BoundSpec));
					BoundIds.Add(NewSrcId);
				}
			}
		}
	}
	return true;
}

bool FHKBattleFlowKernel::ValidateAuthorizedBackingCardConstraints(
	int32 Seat,
	uint64 MatchedAuthSourceId,
	const TArray<const FHeroKillEntityCard*>& BackingCards,
	FString& OutError, int32 ScopeSeat) const
{
	const FHKSourceInstance* AuthInst = Registry.FindInstance(MatchedAuthSourceId);
	if (!AuthInst)
	{
		OutError = TEXT("授权来源实例不存在，整批拒绝并保留原请求");
		return false;
	}
	// 配装转化技的底牌张数由辅印修正后的有效费用决定，不使用静态上下限。
	if (!ValidateLoadoutConvert(*AuthInst, BackingCards.Num(), OutError, ScopeSeat))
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
