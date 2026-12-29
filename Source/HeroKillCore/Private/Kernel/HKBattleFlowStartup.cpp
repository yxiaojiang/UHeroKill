// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的公开开局校验与原子状态初始化（TryStart）。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

namespace
{
	TMap<FString, FHKCardEffectParamOverride> ResolveCardParameters(const FHKBattleFlowStartConfig& Config)
	{
		auto Parameters = Config.CardEffectParamsByCardId;
		for (const auto& Pair : Config.LoadoutCatalog.CardsById)
		{
			const auto& Card = Pair.Value;
			auto& Entry = Parameters.FindOrAdd(Pair.Key);
			Entry.bEnabled = Entry.bEnabled && Card.bEnabled;
			for (const auto& Effect : Card.Effects)
			{
				if (Effect.HandlerId == TEXT("EFF_HEAL_HP"))
				{
					if (Entry.Role == EHKCardRole::None) Entry.Role = EHKCardRole::Peach;
					if (Entry.Heal < 0)
					{
						const auto* Value = Effect.Params.Find(TEXT("Heal"));
						if (!Value || !Value->TryGetInt(Entry.Heal) || Entry.Heal <= 0) Entry.Heal = 0;
					}
				}
				else if (Effect.HandlerId == TEXT("EFF_DRAW_CARDS"))
				{
					if (const auto* Value = Effect.Params.Find(TEXT("DrawCount")); Value && Entry.DrawCount == 0)
						Value->TryGetInt(Entry.DrawCount);
				}
				else if (Effect.HandlerId == TEXT("EFF_DELAY_JUDGMENT_SKIP_PLAY"))
				{
					Entry.bIsDelayedTrick = true;
				}
				else if (Effect.HandlerId == TEXT("EFF_DEAL_DAMAGE") && Card.Category == EHeroKillCardCategory::Basic)
				{
					if (const auto* Value = Effect.Params.Find(TEXT("Damage")); Value && Entry.Damage == 0)
						Value->TryGetInt(Entry.Damage);
				}
				else if (Effect.HandlerId == TEXT("EFF_DISCARD_TARGET_CARD") || Effect.HandlerId == TEXT("EFF_TRANSFER_TARGET_CARD"))
				{
					if (const auto* Value = Effect.Params.Find(TEXT("Count")); Value && Entry.DiscardCount == 0)
						Value->TryGetInt(Entry.DiscardCount);
				}
			}
		}
		return Parameters;
	}

	bool CollectEquipmentDefinitions(const FHKBattleFlowStartConfig& Config, TMap<FString, FHKCardEquipRuleInfo>& Rules,
		TMap<FString, TArray<FHKFlowListenerSpec>>& Listeners, FString& Error)
	{
		for (const auto& Pair : Config.LoadoutCatalog.CardsById)
		{
			const auto& Card = Pair.Value;
			if (Card.Category != EHeroKillCardCategory::Equipment) continue;
			if (!Card.bEnabled)
			{
				Rules.Remove(Pair.Key);
				continue;
			}
			auto& Rule = Rules.FindOrAdd(Pair.Key);
			Rule.CardId = Pair.Key;
			Rule.bIsEquipment = true;
			if (Card.SubCategory == TEXT("Weapon")) Rule.Slot = EHeroKillEquipmentSlot::Weapon;
			else if (Card.SubCategory == TEXT("Armor")) Rule.Slot = EHeroKillEquipmentSlot::Armor;
			else if (Card.SubCategory == TEXT("OffensiveMount")) Rule.Slot = EHeroKillEquipmentSlot::OffensiveHorse;
			else if (Card.SubCategory == TEXT("DefensiveMount")) Rule.Slot = EHeroKillEquipmentSlot::DefensiveHorse;
			else { Error = TEXT("装备定义没有合法槽位"); return false; }
			for (const auto& Effect : Card.Effects)
			{
				if (const auto* Range = Effect.Params.Find(TEXT("AttackRange"))) Range->TryGetInt(Rule.AttackRange);
				if (const auto* Delta = Effect.Params.Find(TEXT("DistanceDelta")))
				{
					Delta->TryGetInt(Rule.Slot == EHeroKillEquipmentSlot::OffensiveHorse
						? Rule.OffensiveDistanceDelta : Rule.DefensiveDistanceDelta);
				}
			}
			if (Card.GrantedSkillId.IsEmpty() || Listeners.Contains(Pair.Key)) continue;
			const auto* Skill = Config.LoadoutCatalog.SkillsById.Find(Card.GrantedSkillId);
			if (!Skill || !Skill->bEnabled || Skill->SourceCategory != EHeroKillSkillDefSource::Equipment || Skill->Effects.IsEmpty())
			{
				Error = TEXT("装备授予技能缺失、禁用或类别错误");
				return false;
			}
			FHKFlowListenerSpec Listener;
			auto& Source = Listener.Registration;
			const auto& Effect = Skill->Effects[0];
			Source.SkillId = Skill->SkillId;
			Source.HandlerId = Effect.HandlerId;
			Source.LimitPerTurn = Skill->LimitPerTurn;
			Source.LimitPerMatch = Skill->LimitPerMatch;
			Source.Priority = Skill->Priority;
			Source.bMandatory = Skill->TriggerMode == EHeroKillSkillTriggerMode::MandatoryTrigger;
			Listener.bAskConfirm = Skill->bAskBeforeRoll;
			Listener.bRequireDiscardCost = Skill->Cost.DiscardCount == 1;
			if (Skill->TriggerMode == EHeroKillSkillTriggerMode::Passive)
			{
				Source.Channel = EHKSourceChannel::Aura;
			}
			else if (Skill->TriggerMode == EHeroKillSkillTriggerMode::Active && Effect.HandlerId == TEXT("EFF_VIRTUAL_CARD_CONVERT"))
			{
				FString Key;
				const auto* Param = Effect.Params.Find(TEXT("VirtualCardId"));
				const auto* Target = Param && Param->TryGetString(Key) ? Config.LoadoutCatalog.CardsById.Find(Key) : nullptr;
				if (!Target || !Target->bEnabled || Target->Effects.IsEmpty() || Target->Effects[0].HandlerId != TEXT("EFF_DEAL_DAMAGE"))
				{
					Error = TEXT("装备转化目标必须是可用攻击牌");
					return false;
				}
				Source.Channel = EHKSourceChannel::Active;
				Source.bAllowVirtualConvert = true;
				Source.MinBackingCards = Source.MaxBackingCards = Skill->Cost.CardCount;
				Source.AllowedEffectiveCardIds.Add(Key);
				Source.AllowedAuthRoles.Add(EHKCardRole::Strike);
				Source.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::StrikeActive);
			}
			else
			{
				bool bEmpty = false;
				if (!FHKAtomicCatalog::TryParseBusinessTiming(Skill->ListenTiming, Source.ListenMoment, bEmpty, Error)) return false;
				Source.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
				if (Effect.HandlerId == TEXT("EFF_FOLLOWUP_STRIKE") && Source.ListenMoment == EHKAtomicMoment::A14)
				{
					Source.SubscriptionRelation = EHKSubscriptionRelation::Actor;
					Source.EffectTargetRule = EHKEffectTargetRule::FactAffected;
					Listener.Action = EHKFlowListenerAction::FollowupBonusSlash;
				}
				else if (Effect.HandlerId == TEXT("EFF_JUDGMENT_DRAW") && Source.ListenMoment == EHKAtomicMoment::H08)
				{
					Listener.Action = EHKFlowListenerAction::JudgmentDraw;
					FString Color;
					const auto* Param = Effect.Params.Find(TEXT("JudgmentColor"));
					if (!Param || !Param->TryGetString(Color) || (Color != TEXT("Black") && Color != TEXT("Red")))
					{
						Error = TEXT("装备判定颜色非法");
						return false;
					}
					Listener.JudgmentColor = Color == TEXT("Black") ? EHeroKillCardColor::Black : EHeroKillCardColor::Red;
				}
				else if (Effect.HandlerId == TEXT("EFF_DISCARD_ON_HIT") && Source.ListenMoment == EHKAtomicMoment::H08)
				{
					Source.EffectTargetRule = EHKEffectTargetRule::FactFinalDamaged;
					Listener.Action = EHKFlowListenerAction::DiscardHitEquipment;
				}
				else { Error = TEXT("装备技能处理器或时点不支持"); return false; }
			}
			Listeners.Add(Pair.Key, {Listener});
		}
		return true;
	}
}

bool FHKBattleFlowKernel::TryStart(const FHKBattleFlowStartConfig& Config, FString& OutError)
{
	if (Config.Seats.Num() < 2 || Config.Seats.Num() > 7)
	{
		OutError = TEXT("M4 开局失败：座位数必须在 2..7 范围内");
		return false;
	}
	if (!Config.Seats.IsValidIndex(Config.FirstActiveSeat))
	{
		OutError = TEXT("M4 开局失败：先手座位越界");
		return false;
	}

	bool bHasAlly = false;
	bool bHasEnemy = false;
	for (int32 i = 0; i < Config.Seats.Num(); ++i)
	{
		if (Config.Seats[i].Seat != i || Config.Seats[i].MaxHp <= 0 || Config.Seats[i].InitialHp <= 0 || Config.Seats[i].InitialHp > Config.Seats[i].MaxHp)
		{
			OutError = TEXT("M4 开局失败：座位号连续性或体力配置非法");
			return false;
		}
		if (Config.Seats[i].bIsHuman && Config.Seats[i].Faction != EHeroKillBattleFaction::Ally)
		{
			OutError = TEXT("M4 开局失败：真人座位必须归属我方阵营（Ally）");
			return false;
		}
		bHasAlly |= (Config.Seats[i].Faction == EHeroKillBattleFaction::Ally);
		bHasEnemy |= (Config.Seats[i].Faction == EHeroKillBattleFaction::Enemy);
	}
	if (!bHasAlly || !bHasEnemy)
	{
		OutError = TEXT("M4 开局失败：我方与敌方双阵营必须均至少有 1 席");
		return false;
	}

	TSet<FString> OfficialHeroes;
	for (const auto& Pair : Config.SeatLoadouts)
	{
		if (!Config.Seats.IsValidIndex(Pair.Key))
		{
			OutError = TEXT("开局配装席越界");
			return false;
		}
		if (Pair.Value.Mode != EHeroKillLoadoutMode::Official) continue;
		const FString& HeroId = Pair.Value.Hero.HeroId;
		if (OfficialHeroes.Contains(HeroId))
		{
			OutError = TEXT("正式局禁止重复英雄");
			return false;
		}
		OfficialHeroes.Add(HeroId);
	}
	FHeroKillCardZoneManager LocalZones;
	if (!LocalZones.InitializeFromDeck(Config.Deck, Config.Seats.Num(), OutError))
	{
		return false;
	}
	FHeroKillBattleRng LocalRng(Config.BattleSeed);
	if (Config.Deck.bShuffle)
	{
		if (!LocalZones.ShuffleDrawPile(LocalRng, OutError))
		{
			return false;
		}
	}

	TArray<FHeroKillPlayerState> LocalPlayers;
	LocalPlayers.SetNum(Config.Seats.Num());
	for (int32 i = 0; i < Config.Seats.Num(); ++i)
	{
		LocalPlayers[i].Seat = i;
		LocalPlayers[i].Faction = Config.Seats[i].Faction;
		LocalPlayers[i].bIsHuman = Config.Seats[i].bIsHuman;
		if (const auto* Loadout = Config.SeatLoadouts.Find(i)) LocalPlayers[i].Hero = Loadout->Hero;
		LocalPlayers[i].Hero.MaxHp = Config.Seats[i].MaxHp;
		LocalPlayers[i].Hero.InitialHp = Config.Seats[i].InitialHp;
		LocalPlayers[i].MaxHp = Config.Seats[i].MaxHp;
		LocalPlayers[i].CurrentHp = Config.Seats[i].InitialHp;
		LocalPlayers[i].bAlive = true;
	}

	TMap<FString, int32> LocalDepOrders;
	if (!FHKWindowScheduler::ComputeSpecialDependencyOrders(Config.SpecialDependencies, LocalDepOrders, OutError))
	{
		return false;
	}

	FHKSourceRegistry LocalRegistry;
	TMap<uint64, FHKFlowListenerSpec> LocalListeners;
	const bool bAllowTestConfirmOnly =
#if WITH_DEV_AUTOMATION_TESTS
		true;
#else
		false;
#endif
	for (const FHKFlowListenerSpec& ConfigSpec : Config.Listeners)
	{
		if (!Config.Seats.IsValidIndex(ConfigSpec.Registration.OwnerSeat))
		{
			OutError = TEXT("监听来源所属席越界");
			return false;
		}
		if (!ValidateListenerSpec(ConfigSpec, bAllowTestConfirmOnly, OutError))
		{
			return false;
		}
		FHKFlowListenerSpec Spec = ConfigSpec;
		if (const int32* Order = LocalDepOrders.Find(Spec.Registration.SkillId))
		{
			Spec.Registration.SpecialDepOrder = *Order;
		}
		if (Spec.Action == EHKFlowListenerAction::CounterStrikeBack && Spec.Registration.AllowedAuthPurposes.IsEmpty())
		{
			Spec.Registration.bAllowZeroBacking = true;
			Spec.Registration.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::StrikeCounter);
			Spec.Registration.AllowedAuthRoles.Add(EHKCardRole::Strike);
		}
		else if (Spec.Action == EHKFlowListenerAction::FollowupBonusSlash && Spec.Registration.AllowedAuthPurposes.IsEmpty())
		{
			Spec.Registration.bAllowZeroBacking = true;
			Spec.Registration.AllowedAuthPurposes.Add(EHKSourceAuthPurpose::StrikeFollowup);
			Spec.Registration.AllowedAuthRoles.Add(EHKCardRole::Strike);
		}
		uint64 SourceId = 0ULL;
		uint32 SourceGen = 0U;
		if (!LocalRegistry.TryRegisterSource(Spec.Registration, 1ULL, SourceId, SourceGen, OutError))
		{
			return false;
		}
		LocalListeners.Add(SourceId, MoveTemp(Spec));
	}
	for (const FHKSourceRegistrationSpec& AuthSpec : Config.AuthSources)
	{
		if (!Config.Seats.IsValidIndex(AuthSpec.OwnerSeat))
		{
			OutError = TEXT("授权来源所属席越界");
			return false;
		}
		FHKSourceRegistrationSpec LocalSpec = AuthSpec;
		const bool bIsSpecialOpp = LocalSpec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialPindian)
			|| LocalSpec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialGongxin)
			|| LocalSpec.AllowedAuthPurposes.Contains(EHKSourceAuthPurpose::SpecialDirectAssign);
		if (LocalSpec.bSingleUseOpportunity && bIsSpecialOpp && LocalSpec.BoundTurnNumber == 0)
		{
			LocalSpec.BoundTurnNumber = 1;
		}
		uint64 SourceId = 0ULL;
		uint32 SourceGen = 0U;
		if (!LocalRegistry.TryRegisterSource(LocalSpec, 1ULL, SourceId, SourceGen, OutError))
		{
			return false;
		}
	}

	uint64 LocalCommitSeq = 2ULL;
	uint64 LocalNextFactId = 1ULL;
	TMap<FString, FHKActiveSkillSpec> LocalActiveSkills;
	TMap<FString, uint64> LocalActiveSkillSourceIds;
	FHKSealLinkageRuntime LocalSealLinkage;
	FHKLoadoutRuntime LocalLoadout;
	TArray<FHKProbSourceSpec> LocalProbSources;
	TArray<FHKAtomicFactRecord> LocalOpeningFacts;
	if (!InitializeStartLoadouts(Config, LocalRegistry, LocalCommitSeq, LocalListeners, LocalLoadout, OutError)
		|| !InitializeStartSealsAndProb(Config, LocalPlayers.Num(), LocalRegistry, LocalLoadout, LocalListeners, LocalCommitSeq, LocalSealLinkage, LocalProbSources, OutError)
		|| !PrepareOpeningStateAndFacts(Config, LocalPlayers, LocalZones, LocalRegistry, LocalCommitSeq, LocalNextFactId,
			LocalActiveSkills, LocalActiveSkillSourceIds, LocalOpeningFacts, OutError))
	{
		return false;
	}

	auto LocalEquipmentRules = Config.EquipRulesByCardId;
	auto LocalEquipmentListeners = Config.EquipListenersByCardId;
	if (!CollectEquipmentDefinitions(Config, LocalEquipmentRules, LocalEquipmentListeners, OutError)) return false;

	// 所有校验均通过后再一次性提交至内核成员，保证失败零副作用。
	bStarted = true;
	BattleId = Config.BattleId;
	BattleSeed = Config.BattleSeed;
	ContentVersion = Config.ContentVersion;
	SeatCount = Config.Seats.Num();
	FirstActiveSeat = Config.FirstActiveSeat;
	TurnOwnerSeat = Config.FirstActiveSeat;
	CurrentPhase = Config.bStartInPlayPhase ? EHeroKillTurnPhase::Play : EHeroKillTurnPhase::Start;
	BaseDrawPerTurn = FMath::Max(0, Config.BaseDrawPerTurn);
	MaxRounds = FMath::Max(1, Config.MaxRounds);
	RoundNumber = 1;
	CompletedRounds = 0;
	TurnNumber = 1;
	StrikeIntent.Reset();
	ActiveSkillIntent.Reset();
#if WITH_DEV_AUTOMATION_TESTS
	bTestFailBeforeDelayedDraw = false;
#endif
	LastVirtualCard.Reset();
	LastSettledGroupCard.Reset();
	StrikesUsedThisTurn = 0;
	bCurrentTurnInterruptedByDeath = false;
	bInTurnLifecycleRoot = false;
	bAnyProgressThisRound = false;
	bPendingDrawReplaced = false;
	PendingDrawModifierDelta = 0;
	TurnResumeStep = EFlowTurnResumeStep::None;
	PendingPhaseTarget = EHeroKillTurnPhase::Start;
	PendingRoundStartSeat = INDEX_NONE;
	ActiveTurnStatuses.Reset();
	ScheduledSkipPhases.Reset();
	ScheduledSkipFullTurns.Reset();
	PendingSeatsThisRound.Reset();
	for (int32 s = 0; s < SeatCount; ++s)
	{
		PendingSeatsThisRound.Add(s);
	}
	Outcome = EHKBattleOutcome::InProgress;

	NextEventId = 2ULL;
	NextFactId = LocalNextFactId;
	NextBatchId = 2ULL;
	NextCommitSeq = LocalCommitSeq;
	NextRequestSeq = 1ULL;
	NextPrivateRequestSeq = 1000001ULL;
	NextDamageId = 1ULL;
	NextTargetItemId = 1ULL;
	NextOpaqueToken = 9001ULL;
	NextPrivateOpaqueToken = 10000001ULL;
	CurrentRootEventId = 0ULL;
	LastAttackEventId = 0ULL;
	LastJudgmentOutcome = EHKJudgmentOutcome::Unmatched;
	LastPindianWinnerSeat = INDEX_NONE;
	LastRevealedPindianCardIds.Reset();
	LastRevealedGongxinCardId = FHeroKillEntityCard::InvalidEntityCardId;
	bLastNullifyNegated = false;

	Zones = MoveTemp(LocalZones);
	Rng = MoveTemp(LocalRng);
	Players = MoveTemp(LocalPlayers);
	Registry = MoveTemp(LocalRegistry);
	EquipRulesByCardId = MoveTemp(LocalEquipmentRules);
	CardEffectParamsByCardId = ResolveCardParameters(Config);
	ActiveSkillsByKey = MoveTemp(LocalActiveSkills);
	ActiveSkillSourceIdsByKey = MoveTemp(LocalActiveSkillSourceIds);
	bPendingActiveSkillDraw = false;
	PendingActiveSkillActor = INDEX_NONE;
	PendingActiveSkillTarget = INDEX_NONE;
	PendingActiveSkillDrawCount = 0;
	PendingActiveSkillId.Reset();
	PeachResumeStep = EFlowPeachResumeStep::None;
	PendingPeachActorSeat = INDEX_NONE;
	PendingPeachHealAmount = 0;
	PendingPeachUseEventId = 0ULL;
	PendingPeachReasonTag.Reset();
	JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::None;
	PendingJudgmentDrawActorSeat = INDEX_NONE;
	PendingJudgmentDrawCount = 0;
	PendingJudgmentDrawUseEventId = 0ULL;
	PendingJudgmentDrawReasonTag.Reset();
	SeatProfiles = Config.SeatProfiles;
	ListenersBySourceId = MoveTemp(LocalListeners);
	EquipListenersByCardId = MoveTemp(LocalEquipmentListeners);
	EquipBoundSourceIdsByEntityId.Reset();
	EffectiveSuitRules = Config.EffectiveSuitRules;
	ProbRuntime.Reset();
	SealLinkage = MoveTemp(LocalSealLinkage);
	LoadoutRuntime = MoveTemp(LocalLoadout);
	NextLoadoutRollForce = EHeroKillPermyriadForce::None;
	PendingOnSuccessQuotaReservations.Reset();
	RegisteredProbSources = MoveTemp(LocalProbSources);
	LastAppendedEffectsExecuted.Reset();
	LastAppendedEffectsStopReason.Reset();
	PendingActiveSkillSnap = FHKSealEffectiveSnapshot();
	PendingActiveSkillAppendedCursor = 0;
	SpecialDependencies = Config.SpecialDependencies;
	SpecialDepOrderBySkillId = MoveTemp(LocalDepOrders);
	EquipEntityToSourceId.Reset();
	DelayedBindings.Reset();
	SpecialDeathTransferTargetBySeat.Reset();
	GlobalOpportunityStates.Reset();
	ActiveHarvestPool.Reset();

	FrameStack.Reset();
	StrikePool.Reset();
	DamagePool.Reset();
	DyingPool.Reset();
	DeathPool.Reset();
	JudgmentPool.Reset();
	DelayedPool.Reset();
	TrickPool.Reset();
	NullifyPool.Reset();
	SeqDiscardPool.Reset();
	WindowPool.Reset();
	SpecialInterPool.Reset();

	OpenRequest.Reset();
	OpenFlowRequestKind = EHKFlowRequestKind::None;
	LastCompletedRootEventId = 0ULL;
	LastClosedRequestSeq = 0ULL;
	Budget = FHKBudgetState();
	Budget.MaxBudget = FMath::Max(1, Config.MaxRootBudget);
	Diagnostic = FHKFlowDiagnostic();
	PublishedFacts = MoveTemp(LocalOpeningFacts);
	AuditRecords.Reset();
	NextAuditFactId = 1ULL;
	DispatchedFactIndices.Reset();
	ExecutionLog.Reset();
	return true;
}
