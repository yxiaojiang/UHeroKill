// 版权与工程归属：HeroKill
// 职责：实现转化技（EFF_VIRTUAL_CARD_CONVERT）的 0..N 底牌约束校验、虚拟牌生成、结算区锁定与目标牌定义派发。
// 依赖：HeroKillVirtualCardConvert.h、HeroKillBattle.h、HeroKillEquipmentPlay.h、HeroKillSkillAuras.h、HeroKillSkillEffects.h、HeroKillZoneEffects.h。
// 生命周期边界：预检零副作用；正式提交后 1..N 底牌锁入绑定根事件号的结算区，收尾时仅弃仍在结算区且归属本事件的底牌。

#include "Skills/HeroKillVirtualCardConvert.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Skills/HeroKillSkillInteraction.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Rules/HeroKillCombatRules.h"
#include "Events/HeroKillPaymentPrecheck.h"
#include "Skills/HeroKillEffectiveSuit.h"
#include "Skills/HeroKillSkillAuras.h"
#include "Skills/HeroKillSkillEffects.h"

namespace HeroKillConvertInternal
{
	/** 查找技能中的 EFF_VIRTUAL_CARD_CONVERT 效果条目。 */
	const FHeroKillEffectSpec* FindConvertSpec(const FHeroKillSkillDefinition& Def)
	{
		for (const FHeroKillEffectSpec& Effect : Def.Effects)
		{
			if (Effect.HandlerId == TEXT("EFF_VIRTUAL_CARD_CONVERT"))
			{
				return &Effect;
			}
		}
		return nullptr;
	}

	/** 解析花色字符串。 */
	bool TryParseSuit(const FString& Text, EHeroKillCardSuit& OutSuit)
	{
		if (Text == TEXT("Spade")) { OutSuit = EHeroKillCardSuit::Spade; return true; }
		if (Text == TEXT("Heart")) { OutSuit = EHeroKillCardSuit::Heart; return true; }
		if (Text == TEXT("Club")) { OutSuit = EHeroKillCardSuit::Club; return true; }
		if (Text == TEXT("Diamond")) { OutSuit = EHeroKillCardSuit::Diamond; return true; }
		return false;
	}

	/** 解析卡牌主类型字符串。 */
	bool TryParseCategory(const FString& Text, EHeroKillCardCategory& OutCategory)
	{
		if (Text == TEXT("Basic")) { OutCategory = EHeroKillCardCategory::Basic; return true; }
		if (Text == TEXT("Trick")) { OutCategory = EHeroKillCardCategory::Trick; return true; }
		if (Text == TEXT("Equipment")) { OutCategory = EHeroKillCardCategory::Equipment; return true; }
		return false;
	}

	/** 解析允许的来源区域（缺省仅 Hand；支持逗号分隔 Hand / Equipment）。 */
	void ParseAllowedZones(const FHeroKillEffectSpec& Spec, bool& bAllowHand, bool& bAllowEquipment)
	{
		bAllowHand = true;
		bAllowEquipment = false;
		const FHeroKillEffectParamValue* Param = Spec.Params.Find(TEXT("AllowedSourceZones"));
		FString Raw;
		if (Param == nullptr || !Param->TryGetString(Raw) || Raw.IsEmpty())
		{
			return;
		}
		bAllowHand = false;
		bAllowEquipment = false;
		TArray<FString> Parts;
		Raw.ParseIntoArray(Parts, TEXT(","), true);
		for (FString& Part : Parts)
		{
			Part.TrimStartAndEndInline();
			if (Part == TEXT("Hand"))
			{
				bAllowHand = true;
			}
			else if (Part == TEXT("Equipment"))
			{
				bAllowEquipment = true;
			}
		}
	}

	bool ValidateConvertBaseCards(
		const FHeroKillBattle& Battle,
		int32 OwnerSeat,
		const FHeroKillSkillDefinition& Def,
		const FHeroKillEffectSpec& ConvertSpec,
		const TArray<int32>& BaseEntityCardIds,
		FString& OutError)
	{
		bool bAllowHand = true;
		bool bAllowEquipment = false;
		ParseAllowedZones(ConvertSpec, bAllowHand, bAllowEquipment);

		bool bRequireSuit = false;
		EHeroKillCardSuit RequiredSuit = EHeroKillCardSuit::None;
		if (const FHeroKillEffectParamValue* SuitParam = ConvertSpec.Params.Find(TEXT("RequiredSuit")))
		{
			FString SuitText;
			if (!SuitParam->TryGetString(SuitText) || !TryParseSuit(SuitText, RequiredSuit))
			{
				OutError = TEXT("转化技 RequiredSuit 参数非法");
				return false;
			}
			bRequireSuit = true;
		}

		bool bRequireCategory = false;
		EHeroKillCardCategory RequiredCategory = EHeroKillCardCategory::Basic;
		if (const FHeroKillEffectParamValue* CatParam = ConvertSpec.Params.Find(TEXT("RequiredCategory")))
		{
			FString CatText;
			if (!CatParam->TryGetString(CatText) || !TryParseCategory(CatText, RequiredCategory))
			{
				OutError = TEXT("转化技 RequiredCategory 参数非法");
				return false;
			}
			bRequireCategory = true;
		}

		TSet<int32> Seen;
		for (const int32 CardEntityId : BaseEntityCardIds)
		{
			if (Seen.Contains(CardEntityId))
			{
				OutError = TEXT("转化底牌列表中包含重复实体牌");
				return false;
			}
			Seen.Add(CardEntityId);
			const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(CardEntityId);
			if (Card == nullptr)
			{
				OutError = TEXT("转化底牌实体不存在");
				return false;
			}
			const bool bInHand = (Card->Location == FHeroKillCardLocation::MakeHand(OwnerSeat));
			const bool bInEquip = (Card->Location.Zone == EHeroKillCardZone::Equipment && Card->Location.OwnerSeat == OwnerSeat);
			if (!((bAllowHand && bInHand) || (bAllowEquipment && bInEquip)))
			{
				OutError = TEXT("转化底牌不在技能允许的来源区域中");
				return false;
			}
			if (Def.Cost.bHasRequiredColor
				&& FHeroKillEffectiveSuit::ResolveColor(Battle, OwnerSeat, *Card) != Def.Cost.RequiredColor)
			{
				OutError = TEXT("转化底牌颜色不满足技能要求");
				return false;
			}
			if (bRequireSuit && FHeroKillEffectiveSuit::ResolveSuit(Battle, OwnerSeat, *Card) != RequiredSuit)
			{
				OutError = TEXT("转化底牌花色不满足技能要求");
				return false;
			}
			if (bRequireCategory)
			{
				const FHeroKillCardDefinition* BaseDef = Battle.FindCardDefinition(Card->CardId);
				if (BaseDef == nullptr || BaseDef->Category != RequiredCategory)
				{
					OutError = TEXT("转化底牌类型不满足技能要求");
					return false;
				}
			}
		}
		return true;
	}
}

bool FHeroKillVirtualCardConvert::IsConversionSkill(const FHeroKillSkillDefinition& Def)
{
	return HeroKillConvertInternal::FindConvertSpec(Def) != nullptr;
}

bool FHeroKillVirtualCardConvert::AllowsEquipmentSourceZone(const FHeroKillSkillDefinition& Def)
{
	const FHeroKillEffectSpec* Spec = HeroKillConvertInternal::FindConvertSpec(Def);
	if (Spec == nullptr)
	{
		return false;
	}
	bool bAllowHand = true;
	bool bAllowEquipment = false;
	HeroKillConvertInternal::ParseAllowedZones(*Spec, bAllowHand, bAllowEquipment);
	return bAllowEquipment;
}

bool FHeroKillVirtualCardConvert::ValidatePrecheck(
	const FHeroKillBattle& Battle,
	int32 OwnerSeat,
	const FHeroKillSkillDefinition& Def,
	const TArray<int32>& BaseEntityCardIds,
	int32 TargetSeat,
	FString& OutError)
{
	using namespace HeroKillConvertInternal;

	const FHeroKillEffectSpec* ConvertSpec = FindConvertSpec(Def);
	if (ConvertSpec == nullptr)
	{
		OutError = TEXT("技能定义中缺少 EFF_VIRTUAL_CARD_CONVERT 效果");
		return false;
	}
	if (Def.Cost.CardCount < 0 || Def.Cost.DiscardCount != 0)
	{
		OutError = TEXT("转化技仅支持通过 CardCount 指定 0..N 张来源底牌");
		return false;
	}
	if (BaseEntityCardIds.Num() != Def.Cost.CardCount)
	{
		OutError = FString::Printf(
			TEXT("转化技 %s 需要 %d 张来源底牌，实际提交了 %d 张"),
			*Def.SkillId,
			Def.Cost.CardCount,
			BaseEntityCardIds.Num());
		return false;
	}

	// 1. 校验虚拟目标牌静态定义存在且允许在出牌阶段使用。
	FString VirtualCardId;
	const FHeroKillEffectParamValue* CardIdParam = ConvertSpec->Params.Find(TEXT("VirtualCardId"));
	if (CardIdParam == nullptr || !CardIdParam->TryGetString(VirtualCardId) || VirtualCardId.IsEmpty())
	{
		OutError = TEXT("转化技缺少 VirtualCardId 参数");
		return false;
	}
	const FHeroKillCardDefinition* TargetCardDef = Battle.FindCardDefinition(VirtualCardId);
	if (TargetCardDef == nullptr || !TargetCardDef->bEnabled)
	{
		OutError = FString::Printf(TEXT("转化目标牌 %s 不存在或未启用"), *VirtualCardId);
		return false;
	}
	if (TargetCardDef->Timing != TEXT("PlayPhase") && TargetCardDef->Timing != TEXT("PlayPhaseOrDying"))
	{
		OutError = FString::Printf(TEXT("转化目标牌 %s 不允许在出牌阶段使用"), *VirtualCardId);
		return false;
	}
	if (TargetCardDef->Effects.Num() == 0)
	{
		OutError = FString::Printf(TEXT("转化目标牌 %s 缺少可执行效果"), *VirtualCardId);
		return false;
	}

	if (!ValidateConvertBaseCards(Battle, OwnerSeat, Def, *ConvertSpec, BaseEntityCardIds, OutError))
	{
		return false;
	}

	FHeroKillSimulatedPayment Payment;
	Payment.ActorSeat = OwnerSeat;
	Payment.CardIds = BaseEntityCardIds;
	Payment.TargetSeats = TargetSeat >= 0 ? TArray<int32>{ TargetSeat } : TArray<int32>();
	Payment.TreatedAsCardId = VirtualCardId;
	Payment.UsageMode = EHeroKillUsageMode::Convert;
	Payment.bCountsAsActiveStrike = Battle.GetPhase() == EHeroKillTurnPhase::Play && Battle.GetActiveSeat() == OwnerSeat;
	Payment.AttackRangeDelta = Def.SealAttackRangeDelta;
	if (!VirtualCardId.IsEmpty() && !FHeroKillPaymentPrecheck::Validate(Battle, Payment, OutError))
	{
		return false;
	}

	// 3. 校验目标牌自身在当前局面的使用前提（距离、目标合法性、限次、满血等）。
	const FHeroKillEffectSpec& TargetEffect = TargetCardDef->Effects[0];
	if (TargetEffect.HandlerId == TEXT("EFF_DEAL_DAMAGE"))
	{
		if (Battle.Strike.bActive)
		{
			OutError = TEXT("已有未完成的进攻结算");
			return false;
		}
		const FHeroKillPlayerState* Defender = Battle.FindPlayer(TargetSeat);
		FHeroKillTargetCheckInput TargetInput;
		TargetInput.ActorSeat = OwnerSeat;
		TargetInput.TargetSeats.Add(TargetSeat);
		TargetInput.TargetAlive.Add(Defender != nullptr && Defender->bAlive);
		TargetInput.MinTargets = 1;
		TargetInput.MaxTargets = 1;
		TargetInput.bAllowSelf = false;
		TargetInput.UsesThisTurn = Battle.StrikeUsesThisTurn;
		TargetInput.LimitPerTurn = FHeroKillSkillAuras::ResolveEffectiveStrikeLimit(Battle, OwnerSeat, TargetCardDef->LimitPerTurn);
		const FHeroKillTargetCheckResult TargetCheck = FHeroKillCombatRules::CheckTargets(TargetInput);
		if (!TargetCheck.bOk)
		{
			OutError = TargetCheck.Error;
			return false;
		}
		FHeroKillDistanceInput Distance = FHeroKillEquipmentPlay::GetDistance(Battle, OwnerSeat, TargetSeat);
		if (Def.SealAttackRangeDelta != 0)
		{
			Distance.AttackRange = static_cast<int32>(FMath::Clamp<int64>(
				static_cast<int64>(Distance.AttackRange) + Def.SealAttackRangeDelta, 1, MAX_int32));
		}
		if (!FHeroKillCombatRules::IsWithinAttackRange(Distance))
		{
			OutError = TEXT("转化进攻目标超出攻击距离");
			return false;
		}
	}
	else if (TargetEffect.HandlerId == TEXT("EFF_HEAL_HP"))
	{
		if (TargetSeat >= 0 && TargetSeat != OwnerSeat)
		{
			OutError = TEXT("转化回复牌只能对自身使用");
			return false;
		}
		const FHeroKillPlayerState* Owner = Battle.FindPlayer(OwnerSeat);
		if (Owner == nullptr || !Owner->bAlive || Owner->CurrentHp >= Owner->MaxHp)
		{
			OutError = TEXT("当前体力已满或不可回复，不能转化使用回复牌");
			return false;
		}
	}
	else if (TargetEffect.HandlerId == TEXT("EFF_DRAW_CARDS"))
	{
		int32 DrawCount = 1;
		const FHeroKillEffectParamValue* Param = TargetEffect.Params.Find(TEXT("DrawCount"));
		if (Param && (!Param->TryGetInt(DrawCount) || DrawCount <= 0))
		{
			OutError = TEXT("转化摸牌锦囊 DrawCount 参数必须为正整数");
			return false;
		}
		const int32 EffectSeat = (TargetSeat >= 0) ? TargetSeat : OwnerSeat;
		const FHeroKillPlayerState* TargetPlayer = Battle.FindPlayer(EffectSeat);
		if (TargetPlayer == nullptr || !TargetPlayer->bAlive)
		{
			OutError = TEXT("转化摸牌目标不存在或已死亡");
			return false;
		}
	}
	else
	{
		OutError = FString::Printf(TEXT("转化目标牌效果 %s 暂不支持直接转化结算"), *TargetEffect.HandlerId);
		return false;
	}

	OutError.Reset();
	return true;
}

bool FHeroKillVirtualCardConvert::ValidateResponsePrecheck(
	const FHeroKillBattle& Battle,
	int32 OwnerSeat,
	const FHeroKillSkillDefinition& Def,
	const TArray<int32>& BaseEntityCardIds,
	FString& OutTreatedAsCardId,
	FString& OutError)
{
	using namespace HeroKillConvertInternal;
	OutTreatedAsCardId.Reset();
	const FHeroKillEffectSpec* ConvertSpec = FindConvertSpec(Def);
	if (ConvertSpec == nullptr)
	{
		OutError = TEXT("技能定义中缺少 EFF_VIRTUAL_CARD_CONVERT 效果");
		return false;
	}
	if (Def.Cost.CardCount < 0 || BaseEntityCardIds.Num() != Def.Cost.CardCount)
	{
		OutError = TEXT("响应转化底牌张数与技能费用不一致");
		return false;
	}
	const FHeroKillEffectParamValue* CardIdParam = ConvertSpec->Params.Find(TEXT("VirtualCardId"));
	if (CardIdParam == nullptr || !CardIdParam->TryGetString(OutTreatedAsCardId) || OutTreatedAsCardId.IsEmpty())
	{
		OutError = TEXT("转化技缺少 VirtualCardId 参数");
		return false;
	}
	const FHeroKillCardDefinition* TargetCardDef = Battle.FindCardDefinition(OutTreatedAsCardId);
	if (TargetCardDef == nullptr || !TargetCardDef->bEnabled)
	{
		OutError = TEXT("转化目标牌不存在或未启用");
		return false;
	}

	if (!ValidateConvertBaseCards(Battle, OwnerSeat, Def, *ConvertSpec, BaseEntityCardIds, OutError))
	{
		return false;
	}

	FHeroKillSimulatedPayment Payment;
	Payment.ActorSeat = OwnerSeat;
	Payment.CardIds = BaseEntityCardIds;
	Payment.TreatedAsCardId = OutTreatedAsCardId;
	Payment.UsageMode = EHeroKillUsageMode::Convert;
	Payment.bCountsAsActiveStrike = false;
	if (!FHeroKillPaymentPrecheck::Validate(Battle, Payment, OutError))
	{
		return false;
	}
	OutError.Reset();
	return true;
}

bool FHeroKillVirtualCardConvert::TryCommitConversion(
	FHeroKillBattle& Battle,
	const FHeroKillSkillInstance& Instance,
	const FHeroKillSkillDefinition& Def,
	const TArray<int32>& BaseEntityCardIds,
	int32 TargetSeat,
	const TArray<FHeroKillProbModifier>& Modifiers,
	FString& OutError)
{
	using namespace HeroKillConvertInternal;

	const int32 Seat = Instance.OwnerSeat;
	if (!ValidatePrecheck(Battle, Seat, Def, BaseEntityCardIds, TargetSeat, OutError))
	{
		return false;
	}

	const FHeroKillEffectSpec* ConvertSpec = FindConvertSpec(Def);
	FString VirtualCardId;
	ConvertSpec->Params.Find(TEXT("VirtualCardId"))->TryGetString(VirtualCardId);
	const FHeroKillCardDefinition* TargetCardDef = Battle.FindCardDefinition(VirtualCardId);

	// 1. 先求概率修正（含合并贡献者加成），确保修正冲突在移牌前被拒绝。
	TArray<FHeroKillProbModifier> EffectiveModifiers = Modifiers;
	const int32 MergedBonusBp = Battle.SkillRegistry.GetMergedActiveProbBonusBp(Battle, Instance);
	if (MergedBonusBp != 0)
	{
		FHeroKillProbModifier BonusMod;
		BonusMod.StableSourceKey = FString::Printf(TEXT("MergedSkill:%llu"), Instance.StableInstanceId);
		BonusMod.ModifierId = TEXT("MERGED_CONTRIBUTOR_BONUS");
		BonusMod.Op = 0;
		BonusMod.Amount = MergedBonusBp;
		EffectiveModifiers.Add(BonusMod);
	}
	FHeroKillProbPipelineResult PipelineResult;
	if (!FHeroKillProbPipeline::TryEvaluate(Def.BaseProbBp, EffectiveModifiers, PipelineResult, OutError))
	{
		return false;
	}

	// 2. 开启根操作并分配根事件帧。
	const FString CommandTag = FString::Printf(
		TEXT("CommitConvertSkill(Seat=%d,Inst=%llu,Def=%s,As=%s,Target=%d)"),
		Seat,
		Instance.StableInstanceId,
		*Def.SkillId,
		*VirtualCardId,
		TargetSeat);
	Battle.BeginRootOperation(CommandTag);
	uint64 RootEventId = 0ULL;
	if (!Battle.TryAllocateEventId(RootEventId, OutError))
	{
		return false;
	}

	// 3. 构造 FHeroKillVirtualCard 并派生花色/颜色/点数（不计入局内实体牌总数）。
	TMap<int32, FHeroKillEntityCard> BaseCardSnapshot;
	for (const int32 CardEntityId : BaseEntityCardIds)
	{
		if (const FHeroKillEntityCard* FoundCard = Battle.Zones.FindEntityCard(CardEntityId))
		{
			FHeroKillEntityCard EffectiveCopy = *FoundCard;
			EffectiveCopy.Suit = FHeroKillEffectiveSuit::ResolveSuit(Battle, Seat, *FoundCard);
			BaseCardSnapshot.Add(CardEntityId, EffectiveCopy);
		}
	}
	FHeroKillVirtualCard VirtualCard;
	if (!FHeroKillVirtualCard::TryCreate(
		VirtualCardId,
		Def.SkillId,
		RootEventId,
		BaseEntityCardIds,
		BaseCardSnapshot,
		VirtualCard,
		OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	// 底牌可能含技能自身的来源装备。先保存计次基线，移牌后不得引用已注销的实例。
	const uint64 InstanceId = Instance.StableInstanceId;
	const int32 UsedThisTurn = Instance.UsedThisTurn;
	const int32 UsedThisMatch = Instance.UsedThisMatch;

	// 4. 若有 1..N 张实体底牌，整批原子锁入绑定 RootEventId 的结算区；0 底牌不发生物理移牌。
	if (VirtualCard.RequiresPhysicalMove())
	{
		FHeroKillCardMoveBatchRequest LockBatch;
		LockBatch.BatchEventId = RootEventId;
		LockBatch.ReasonTag = TEXT("VirtualCardConvertLock");
		for (const int32 CardEntityId : BaseEntityCardIds)
		{
			const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(CardEntityId);
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = CardEntityId;
			Item.FromLocation = Card->Location;
			Item.ToLocation = FHeroKillCardLocation::MakeSettlement(RootEventId);
			Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
			LockBatch.Items.Add(Item);
		}
		const FHeroKillCardMoveResult Moved = Battle.MoveCardsWithEquipment(LockBatch);
		if (!Moved.bSuccess)
		{
			OutError = Moved.ErrorReason;
			Battle.MarkInternalFault(OutError);
			return false;
		}
	}

	Battle.S28B.LastUsageMode = EHeroKillUsageMode::Convert;
	Battle.S28B.bLastMiaojiTriggered = false;
	Battle.S28B.LastMiaojiDrawCount = 0;
	FHeroKillEventFrame RootFrame;
	RootFrame.EventId = RootEventId;
	RootFrame.ParentEventId = 0ULL;
	Battle.EventStack.Add(RootFrame);
	Battle.ActiveSkillIntent = FHeroKillActiveSkillIntent();
	Battle.bHasLastConvertedVirtualCard = true;
	Battle.LastConvertedVirtualCard = VirtualCard;
	Battle.bRoundProgress = true;
	Battle.RecordCommittedInput(CommandTag, true);

	// 5. 按计次策略落账并执行万分比判定。
	if (Def.CountPolicy == EHeroKillSkillCountPolicy::OnActivate)
	{
		if (Battle.SkillRegistry.Find(InstanceId) != nullptr && !Battle.SkillRegistry.TryIncrementUsage(InstanceId, OutError))
		{
			Battle.MarkInternalFault(OutError);
			return false;
		}
	}

	FHeroKillPermyriadRequest RollRequest;
	RollRequest.Threshold = PipelineResult.Final;
	RollRequest.SkillId = Def.SkillId;
	RollRequest.EventId = FString::Printf(TEXT("%llu"), RootEventId);
#if WITH_DEV_AUTOMATION_TESTS
	if (Battle.bHasTestSkillRollOverride)
	{
		RollRequest.Force = Battle.TestSkillRollForce;
		RollRequest.ForcedSample = Battle.TestSkillRollSample;
		Battle.bHasTestSkillRollOverride = false;
		Battle.TestSkillRollForce = EHeroKillPermyriadForce::None;
		Battle.TestSkillRollSample = 0;
	}
#endif
	FHeroKillPermyriadResult RollResult;
	if (!FHeroKillPermyriad::TryRoll(Battle.Rng, RollRequest, Battle.SkillRollStats, RollResult, OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}

	const FHeroKillSkillInstance* UpdatedInstance = Battle.SkillRegistry.Find(InstanceId);
	FHeroKillSkillExecutionRecord Record;
	Record.StableInstanceId = InstanceId;
	Record.DefId = Def.SkillId;
	Record.OwnerSeat = Seat;
	Record.ListenTiming = TEXT("ActivePlayPhase");
	Record.TriggerMode = Def.TriggerMode;
	Record.bConfirmed = true;
	Record.FinalThreshold = PipelineResult.Final;
	Record.bRollSuccess = RollResult.bSuccess;
	Record.bConsumedSkillStream = RollResult.bConsumedSkillStream;
	Record.bForcedTest = (RollResult.Kind == EHeroKillPermyriadKind::ForcedTest);
	Record.UsedThisTurnBeforeEffect = UpdatedInstance != nullptr ? UpdatedInstance->UsedThisTurn : UsedThisTurn + (Def.CountPolicy == EHeroKillSkillCountPolicy::OnActivate ? 1 : 0);
	Record.UsedThisMatchBeforeEffect = UpdatedInstance != nullptr ? UpdatedInstance->UsedThisMatch : UsedThisMatch + (Def.CountPolicy == EHeroKillSkillCountPolicy::OnActivate ? 1 : 0);
	Record.PaidCostCardIds = BaseEntityCardIds;
	Record.LockedModifierLog = PipelineResult.Log;
	Record.ChosenTargetSeat = TargetSeat;

	auto FlushSettlementToDiscard = [&Battle, RootEventId](const TCHAR* Reason, FString& ErrorOut) -> bool
	{
		const TArray<int32> StillThere = Battle.Zones.GetSettlementCardsByEvent(RootEventId);
		if (StillThere.Num() == 0)
		{
			return true;
		}
		FHeroKillCardMoveBatchRequest Batch;
		Batch.BatchEventId = RootEventId;
		Batch.ReasonTag = Reason;
		for (const int32 CardId : StillThere)
		{
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = CardId;
			Item.FromLocation = FHeroKillCardLocation::MakeSettlement(RootEventId);
			Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
			Batch.Items.Add(Item);
		}
		const FHeroKillCardMoveResult Res = Battle.MoveCardsWithEquipment(Batch);
		if (!Res.bSuccess)
		{
			ErrorOut = Res.ErrorReason;
			return false;
		}
		return true;
	};

	if (!RollResult.bSuccess)
	{
		Battle.SkillFunnel.Record(
			FHeroKillSkillEffects::MakeFunnelKey(Def, PipelineResult.Final),
			Record.bForcedTest ? EHeroKillFunnelPath::ForcedTest : EHeroKillFunnelPath::NaturalFail);
		Battle.SkillExecutionLog.Add(Record);
		if (!FlushSettlementToDiscard(TEXT("VirtualCardRollFail"), OutError))
		{
			Battle.MarkInternalFault(OutError);
			return false;
		}
		if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == RootEventId)
		{
			Battle.EventStack.Pop();
		}
		Battle.EndRootOperation();
		OutError.Reset();
		return true;
	}

	if (Def.CountPolicy == EHeroKillSkillCountPolicy::OnSuccess)
	{
		if (Battle.SkillRegistry.Find(InstanceId) != nullptr && !Battle.SkillRegistry.TryIncrementUsage(InstanceId, OutError))
		{
			Battle.MarkInternalFault(OutError);
			return false;
		}
		if (const FHeroKillSkillInstance* PostSuccess = Battle.SkillRegistry.Find(InstanceId))
		{
			Record.UsedThisTurnBeforeEffect = PostSuccess->UsedThisTurn;
			Record.UsedThisMatchBeforeEffect = PostSuccess->UsedThisMatch;
		}
	}

	Record.bEffectApplied = true;
	Battle.SkillFunnel.Record(
		FHeroKillSkillEffects::MakeFunnelKey(Def, PipelineResult.Final),
		Record.bForcedTest ? EHeroKillFunnelPath::ForcedTest : EHeroKillFunnelPath::NaturalSuccessApplied);
	Battle.SkillExecutionLog.Add(Record);

	// 6. 按虚拟目标牌的主效果定义进行结算。
	const FHeroKillEffectSpec& TargetEffect = TargetCardDef->Effects[0];
	if (TargetEffect.HandlerId == TEXT("EFF_DEAL_DAMAGE"))
	{
		int32 Damage = 1;
		if (const FHeroKillEffectParamValue* DmgParam = TargetEffect.Params.Find(TEXT("Damage")))
		{
			DmgParam->TryGetInt(Damage);
		}
		Battle.Strike.Reset();
		Battle.Strike.bActive = true;
		Battle.Strike.EventId = RootEventId;
		Battle.Strike.AttackerSeat = Seat;
		Battle.Strike.DefenderSeat = TargetSeat;
		Battle.Strike.CardId = BaseEntityCardIds.Num() > 0 ? BaseEntityCardIds[0] : 0;
		Battle.Strike.EffectiveCardId = TargetCardDef->CardId;
		Battle.Strike.BaseDamage = Damage;
		Battle.Strike.ResponseCardIds = TargetCardDef->ResponseCardIds;
		Battle.Strike.VisitedTargetSeats = { TargetSeat };
		Battle.Strike.TargetItems = { { TargetSeat, Damage, false } };
		Battle.Strike.CurrentTargetIndex = 0;
		Battle.StrikeUsesThisTurn += 1;
		// S28A-R1-01：转化杀同样标记 FrameKind = Strike，保证栈顶恢复路由精确命中。
		if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == RootEventId)
		{
			Battle.EventStack.Last().FrameKind = EHeroKillEventFrameKind::Strike;
		}
		if (!Battle.TrySuspendForDecision(
			TargetSeat,
			EHeroKillRequestKind::StrikeDefend,
			RootEventId,
			{ TEXT("Defend"), TEXT("Pass") },
			OutError))
		{
			Battle.MarkInternalFault(OutError);
			return false;
		}
		OutError.Reset();
		return true;
	}

	if (TargetEffect.HandlerId == TEXT("EFF_HEAL_HP"))
	{
		int32 HealAmount = 1;
		if (const FHeroKillEffectParamValue* HealParam = TargetEffect.Params.Find(TEXT("Heal")))
		{
			HealParam->TryGetInt(HealAmount);
		}
		const FHeroKillPlayerState* Owner = Battle.FindPlayer(Seat);
		const int32 NextHp = FMath::Min(Owner->MaxHp, Owner->CurrentHp + HealAmount);
		if (!Battle.ApplyRecoverHp(Seat, NextHp, OutError))
		{
			Battle.MarkInternalFault(OutError);
			return false;
		}
	}
	else if (TargetEffect.HandlerId == TEXT("EFF_DRAW_CARDS"))
	{
		int32 DrawCount = 1;
		if (const FHeroKillEffectParamValue* DrawParam = TargetEffect.Params.Find(TEXT("DrawCount")))
		{
			DrawParam->TryGetInt(DrawCount);
		}
		const int32 EffectSeat = (TargetSeat >= 0) ? TargetSeat : Seat;
		int32 DefaultResponder = INDEX_NONE;
		if (!TargetCardDef->ResponseCardIds.IsEmpty())
		{
			// 对自身生效的摸牌锦囊默认由敌方响应抵消。
			DefaultResponder = (TargetSeat >= 0 && TargetSeat != Seat && TargetCardDef->MaxTargets > 0)
				? TargetSeat
				: Battle.FindDefaultOpponentSeat(Seat);
			if (!Battle.IsValidSeat(DefaultResponder))
			{
				OutError = TEXT("找不到可用的默认抵消响应座位");
				Battle.MarkInternalFault(OutError);
				return false;
			}
		}
		return FHeroKillTrickPlay::TryExecuteLockedDrawTrick(
			Battle,
			RootEventId,
			Seat,
			*TargetCardDef,
			EHeroKillUsageMode::Convert,
			BaseEntityCardIds,
			EffectSeat,
			DefaultResponder,
			DrawCount,
			true,
			OutError);
	}

	if (!FlushSettlementToDiscard(TEXT("VirtualCardFinish"), OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}
	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == RootEventId)
	{
		Battle.EventStack.Pop();
	}
	FHeroKillSkillInteraction::RecordSettledActivePlay(Battle, Seat, TargetCardDef->CardId, false);
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}
