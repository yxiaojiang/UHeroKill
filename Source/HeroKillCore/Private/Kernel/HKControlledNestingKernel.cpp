// 版权与工程归属：HeroKill
// 职责：实现 FHKAtomicKernel 开局校验、单将配装一致性注册、256 根预算写入前预留、严格父子结果交付门禁与唯一外层推进循环。
// 依赖：HKControlledNestingKernel.h、HeroKillSkillCapabilityQuery.h 与 UE Core。
// 生命周期边界：纯 C++ 状态机内核，全下标访问零悬空引用，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKControlledNestingKernel.h"
#include "HKFrameAdvance.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

bool FHKAtomicKernel::TryStart(const FHKAtomicStartConfig& Config, FString& OutError)
{
	return TryStartInternal(Config, false, OutError);
}

bool FHKAtomicKernel::ValidateSingleHeroLoadoutConsistency(
	const FHeroKillSingleHeroLoadoutInput& LoadoutInput,
	FHeroKillSingleHeroLoadoutResult& OutLoadoutResult,
	FString& OutError)
{
	OutError.Reset();
	OutLoadoutResult = FHeroKillSingleHeroLoadoutValidator::Validate(LoadoutInput);
	if (!OutLoadoutResult.bValid)
	{
		OutError = OutLoadoutResult.HeroIssueReason.IsEmpty() ? TEXT("单将配装校验未通过。") : OutLoadoutResult.HeroIssueReason;
		return false;
	}

	// 进一步经由新内核公开 TryStart 实际注册开局，证明单将预览与新内核开局来源表一致
	FHKAtomicStartConfig StartCfg;
	StartCfg.BattleId = 99001ULL;
	StartCfg.BattleSeed = 99001ULL;
	StartCfg.TurnOwnerSeat = 0;
	StartCfg.MaxRootBudget = FHKBudgetState::DefaultMaxRootBudget;
	StartCfg.SingleHeroLoadoutInput = LoadoutInput;
	for (int32 s = 0; s < 2; ++s)
	{
		FHKSeatStartConfig Seat;
		Seat.Seat = s;
		Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		Seat.bIsHuman = (s == 0);
		Seat.MaxHp = 4;
		Seat.InitialHp = 4;
		StartCfg.Seats.Add(Seat);
	}
	FHKAtomicKernel ProbeKernel;
	return ProbeKernel.TryStart(StartCfg, OutError);
}

#if WITH_DEV_AUTOMATION_TESTS
bool FHKAtomicKernel::TryStartWithTestPrivilege(
	const FHKAtomicStartConfig& Config,
	const FHKTestPrivilegeToken& Privilege,
	FString& OutError)
{
	if (!Privilege.IsGranted())
	{
		OutError = TEXT("测试开局许可无效。");
		return false;
	}
	return TryStartInternal(Config, true, OutError);
}
#endif

bool FHKAtomicKernel::TryStartInternal(
	const FHKAtomicStartConfig& Config,
	bool bAllowTestPrivilege,
	FString& OutError)
{
	OutError.Reset();
	if (bStarted && (Outcome == EHKBattleOutcome::InProgress || Config.BattleId == BattleId))
	{
		OutError = TEXT("对局正在进行中或局号已使用，禁止重开。");
		return false;
	}
	if (Config.BattleId == 0ULL || Config.Seats.Num() < 2 || Config.Seats.Num() > 7)
	{
		OutError = TEXT("开局配置非法：需要非零 BattleId 且座位数在 2..7 之间。");
		return false;
	}
	if (Config.TurnOwnerSeat < 0 || Config.TurnOwnerSeat >= Config.Seats.Num())
	{
		OutError = TEXT("开局配置非法：TurnOwnerSeat 越界。");
		return false;
	}
	for (int32 Seat = 0; Seat < Config.Seats.Num(); ++Seat)
	{
		const FHKSeatStartConfig& SeatCfg = Config.Seats[Seat];
		if (SeatCfg.Seat != Seat || SeatCfg.MaxHp <= 0 || SeatCfg.InitialHp > SeatCfg.MaxHp)
		{
			OutError = TEXT("开局座位编号或体力配置非法。");
			return false;
		}
	}
	if (Config.MaxRootBudget <= 0)
	{
		OutError = TEXT("开局配置非法：MaxRootBudget 必须大于 0。");
		return false;
	}
	if (!bAllowTestPrivilege && Config.MaxRootBudget != FHKBudgetState::DefaultMaxRootBudget)
	{
		OutError = TEXT("普通开局禁止修改默认 256 根预算上限。");
		return false;
	}
	if (!Config.SpecialDependencies.IsEmpty()
		&& !FHKWindowScheduler::ValidateSpecialDependencies(Config.SpecialDependencies, OutError))
	{
		return false;
	}

	// 预检全部来源行为（05.26 测试保留号、封闭测试种类与 S21 EFF_TRIGGER_TIMING 末项约束）
	for (const FHKAtomicSourceBehavior& Behavior : Config.SourceBehaviors)
	{
		if (Behavior.Registration.OwnerSeat < 0 || Behavior.Registration.OwnerSeat >= Config.Seats.Num() || Behavior.RequiredCostCards < 0)
		{
			OutError = TEXT("来源持有席或费用数量非法。");
			return false;
		}
		if (!bAllowTestPrivilege)
		{
			if (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(Behavior.Registration.HandlerId)
				|| Behavior.Registration.ListenMoment == EHKAtomicMoment::TestControlledFact
				|| Behavior.Registration.ControlledTestKind != 0)
			{
				OutError = FString::Printf(TEXT("普通开局拒绝测试保留来源或处理器：%s。"), *Behavior.Registration.SkillId);
				return false;
			}
			for (const FHKAtomicEffectStep& Step : Behavior.MainEffects)
			{
				if (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(Step.HandlerId)
					|| Step.PublishTestKind != 0
					|| Step.PushChildFrameKind != EHKAtomicFrameKind::None)
				{
					OutError = FString::Printf(TEXT("普通开局拒绝测试主效果或测试字段：%s。"), *Step.HandlerId);
					return false;
				}
			}
			for (const FHKAtomicEffectStep& Step : Behavior.AppendedEffects)
			{
				if (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(Step.HandlerId)
					|| Step.PublishTestKind != 0
					|| Step.PushChildFrameKind != EHKAtomicFrameKind::None)
				{
					OutError = FString::Printf(TEXT("普通开局拒绝测试追加效果或测试字段：%s。"), *Step.HandlerId);
					return false;
				}
			}
		}
		else
		{
			auto CheckTestSteps = [&](const TArray<FHKAtomicEffectStep>& Steps) -> bool
			{
				for (const FHKAtomicEffectStep& Step : Steps)
				{
					if (Step.HandlerId == TEXT("EFF_TEST_PUBLISH_FACT")
						&& (Step.PublishTestKind < FHKAtomicFactBuilder::MinControlledTestKind
							|| Step.PublishTestKind > FHKAtomicFactBuilder::MaxControlledTestKind))
					{
						OutError = FString::Printf(TEXT("受控测试效果 PublishTestKind(%d) 越界 [1..16]。"), Step.PublishTestKind);
						return false;
					}
				}
				return true;
			};
			if (!CheckTestSteps(Behavior.MainEffects) || !CheckTestSteps(Behavior.AppendedEffects))
			{
				return false;
			}
		}

		FHeroKillSkillDefinition TempDef;
		TempDef.SkillId = Behavior.Registration.SkillId;
		for (const FHKAtomicEffectStep& Step : Behavior.MainEffects)
		{
			FHeroKillEffectSpec Spec;
			Spec.HandlerId = Step.HandlerId;
			TempDef.Effects.Add(MoveTemp(Spec));
		}
		if (!FHeroKillSkillCapabilityQuery::ValidateTriggerTimingTerminalConstraint(TempDef, OutError))
		{
			return false;
		}
	}

	// 可选单将配装校验：使用 N1 中立能力查询并把合法英雄原生技、主印授技与辅印注册进本地来源表
	FHeroKillSingleHeroLoadoutResult LocalLoadoutRes;
	FHKSourceRegistry LocalRegistry;
	if (Config.SingleHeroLoadoutInput.IsSet())
	{
		FHeroKillSingleHeroLoadoutInput LIn = Config.SingleHeroLoadoutInput.GetValue();
		LIn.bIncludeBindingDiagnostics = true;
		if (LIn.SkillsById != nullptr)
		{
			for (const auto& Pair : *LIn.SkillsById)
			{
				if (FHeroKillSkillCapabilityQuery::IsReservedTestTiming(Pair.Value.ListenTiming)
					|| Pair.Value.Effects.ContainsByPredicate([](const FHeroKillEffectSpec& Effect)
					{ return FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(Effect.HandlerId); }))
				{
					OutError = TEXT("配装技能定义禁止引用测试保留项。");
					return false;
				}
			}
		}
		LocalLoadoutRes = FHeroKillSingleHeroLoadoutValidator::Validate(LIn);
		if (!LocalLoadoutRes.bValid)
		{
			OutError = LocalLoadoutRes.HeroIssueReason.IsEmpty() ? TEXT("单将配装校验未通过。") : LocalLoadoutRes.HeroIssueReason;
			return false;
		}
		if (LIn.Hero != nullptr && LIn.SkillsById != nullptr)
		{
			for (const FString& SkillId : LIn.Hero->InnateSkillIds)
			{
				const FHeroKillSkillDefinition* Def = LIn.SkillsById->Find(SkillId);
				if (Def == nullptr || !Def->bEnabled) continue;
				EHKAtomicMoment ParsedMoment = EHKAtomicMoment::None;
				bool bEmptyActive = false;
				if (!FHKAtomicCatalog::TryParseBusinessTiming(Def->ListenTiming, ParsedMoment, bEmptyActive, OutError))
				{
					return false;
				}
				FHKSourceRegistrationSpec Spec;
				Spec.OwnerSeat = 0;
				Spec.SkillId = Def->SkillId;
				Spec.Category = EHKSourceCategory::Innate;
				Spec.Channel = bEmptyActive ? EHKSourceChannel::Active : EHKSourceChannel::EventListener;
				Spec.ListenMoment = ParsedMoment;
				Spec.SameNamePolicy = EHKSourceMergePolicy::Merge;
				Spec.ContributorId = TEXT("INNATE");
				uint64 Id = 0ULL; uint32 Gen = 0U;
				if (!LocalRegistry.TryRegisterSource(Spec, 0ULL, Id, Gen, OutError))
				{
					return false;
				}
			}
		}
		if (LIn.MainSealsById != nullptr && LIn.SkillsById != nullptr)
		{
			for (const FHeroKillSealSlot& Slot : LIn.Slots)
			{
				if (Slot.Category != EHeroKillSealCategory::Main || Slot.SealId.IsEmpty()) continue;
				const FHeroKillMainSealDefinition* Seal = LIn.MainSealsById->Find(Slot.SealId);
				if (Seal == nullptr) continue;
				for (const FString& SkillId : Seal->GrantedSkillIds)
				{
					const FHeroKillSkillDefinition* Def = LIn.SkillsById->Find(SkillId);
					if (Def == nullptr || !Def->bEnabled) continue;
					EHKAtomicMoment ParsedMoment = EHKAtomicMoment::None;
					bool bEmptyActive = false;
					if (!FHKAtomicCatalog::TryParseBusinessTiming(Def->ListenTiming, ParsedMoment, bEmptyActive, OutError))
					{
						return false;
					}
					FHKSourceRegistrationSpec Spec;
					Spec.OwnerSeat = 0;
					Spec.SkillId = Def->SkillId;
					Spec.Category = EHKSourceCategory::MainSeal;
					Spec.Channel = bEmptyActive ? EHKSourceChannel::Active : EHKSourceChannel::EventListener;
					Spec.AnchorKey = FString::Printf(TEXT("MAIN_SLOT_%d"), Slot.SlotIndex);
					Spec.ContributorId = Spec.AnchorKey;
					Spec.ListenMoment = ParsedMoment;
					Spec.SameNamePolicy = EHKSourceMergePolicy::Merge;
					uint64 Id = 0ULL; uint32 Gen = 0U;
					if (!LocalRegistry.TryRegisterSource(Spec, 0ULL, Id, Gen, OutError))
					{
						return false;
					}
				}
			}
		}
		if (LIn.SupportSealsById != nullptr)
		{
			for (const FHeroKillSealSlot& Slot : LIn.Slots)
			{
				if (Slot.Category != EHeroKillSealCategory::Support || Slot.SealId.IsEmpty()) continue;
				const FHeroKillSupportSealDefinition* Seal = LIn.SupportSealsById->Find(Slot.SealId);
				if (Seal == nullptr || !Seal->bEnabled) continue;
				for (const FHeroKillSealModifierDefinition& Modifier : Seal->Modifiers)
				{
					if (Modifier.Kind == EHeroKillSealModifierKind::AppendedSubEffect
						&& (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(Modifier.Value.SubEffect.Effect.HandlerId)
							|| FHeroKillSkillCapabilityQuery::IsReservedTestTiming(Modifier.Value.SubEffect.TriggerTiming)))
					{
						OutError = TEXT("辅印追加效果禁止引用测试保留项。");
						return false;
					}
					const bool bInactive = LocalLoadoutRes.BindingDiagnostics.ContainsByPredicate([&](const FHeroKillSealBindingDiagnostic& Diag)
					{
						return Diag.Slot.Category == Slot.Category && Diag.Slot.SlotIndex == Slot.SlotIndex && Diag.ModifierId == Modifier.ModifierId;
					});
					if (bInactive) continue;
					FHKSourceRegistrationSpec Spec;
					Spec.OwnerSeat = 0; Spec.SkillId = Modifier.ModifierId;
					Spec.Category = EHKSourceCategory::IndependentSupportSeal;
					Spec.SameNamePolicy = EHKSourceMergePolicy::Independent;
					Spec.AnchorKey = FString::Printf(TEXT("SUPPORT_SLOT_%d"), Slot.SlotIndex);
					Spec.Channel = Modifier.Kind == EHeroKillSealModifierKind::Probability ? EHKSourceChannel::ProbModifier
						: Modifier.Kind == EHeroKillSealModifierKind::AppendedSubEffect ? EHKSourceChannel::AppendedSubEffect : EHKSourceChannel::Aura;
					uint64 Id = 0ULL; uint32 Gen = 0U;
					if (!LocalRegistry.TryRegisterSource(Spec, 0ULL, Id, Gen, OutError)) return false;
				}
			}
		}
		if (!Config.SingleHeroLoadoutInput.GetValue().bIncludeBindingDiagnostics) LocalLoadoutRes.BindingDiagnostics.Reset();
	}

	// 初始化牌区
	FHeroKillCardZoneManager LocalZones;
	if (!Config.Deck.Entries.IsEmpty())
	{
		if (!LocalZones.InitializeFromDeck(Config.Deck, Config.Seats.Num(), OutError))
		{
			return false;
		}
		for (const TPair<int32, TArray<int32>>& HandPair : Config.InitialHandBySeat)
		{
			if (HandPair.Value.IsEmpty()) continue;
			FHeroKillCardMoveBatchRequest Req;
			Req.ReasonTag = TEXT("OpeningDeal");
			for (int32 CardId : HandPair.Value)
			{
				FHeroKillCardMoveItem Item;
				Item.EntityCardId = CardId;
				Item.FromLocation = FHeroKillCardLocation::MakeDrawPile();
				Item.ToLocation = FHeroKillCardLocation::MakeHand(HandPair.Key);
				Req.Items.Add(Item);
			}
			const FHeroKillCardMoveResult MoveRes = LocalZones.MoveCards(Req);
			if (!MoveRes.bSuccess)
			{
				OutError = MoveRes.ErrorReason;
				return false;
			}
		}
	}

	// 按已通过无环校验的专项依赖计算先后层级。未涉及专项的来源沿用其原排序键。
	TMap<FString, int32> DependencyOrder;
	for (int32 Pass = 0; Pass < Config.SpecialDependencies.Num(); ++Pass)
	{
		for (const FHKSpecialDepEdge& Edge : Config.SpecialDependencies)
		{
			const int32 AfterOrder = DependencyOrder.FindRef(Edge.AfterSkillId);
			int32& BeforeOrder = DependencyOrder.FindOrAdd(Edge.BeforeSkillId);
			BeforeOrder = FMath::Max(BeforeOrder, AfterOrder + 1);
		}
	}
	TMap<uint64, FHKAtomicSourceBehavior> LocalBehaviors;
	for (const FHKAtomicSourceBehavior& ConfigBehavior : Config.SourceBehaviors)
	{
		FHKAtomicSourceBehavior Behavior = ConfigBehavior;
		if (const int32* Order = DependencyOrder.Find(Behavior.Registration.SkillId))
		{
			Behavior.Registration.SpecialDepOrder = *Order;
		}
		uint64 InstId = 0ULL;
		uint32 Gen = 0U;
		bool bRegOk = false;
#if WITH_DEV_AUTOMATION_TESTS
		if (bAllowTestPrivilege)
		{
			bRegOk = LocalRegistry.TryRegisterSourceWithTestPrivilege(
				Behavior.Registration, FHKTestPrivilegeToken::GrantForAutomation(), 0ULL, InstId, Gen, OutError);
		}
		else
#endif
		{
			bRegOk = LocalRegistry.TryRegisterSource(Behavior.Registration, 0ULL, InstId, Gen, OutError);
		}
		if (!bRegOk)
		{
			return false;
		}
		if (!LocalBehaviors.Contains(InstId))
		{
			LocalBehaviors.Add(InstId, Behavior);
		}
	}

	// 全部预检通过后一次性原子提交运行态
	bStarted = true;
	bTestPrivilegeGranted = bAllowTestPrivilege;
	BattleId = Config.BattleId;
	TurnOwnerSeat = Config.TurnOwnerSeat;
	SeatCount = Config.Seats.Num();
	Outcome = EHKBattleOutcome::InProgress;

	NextEventId = 1ULL;
	NextFactId = 1ULL;
	NextCommitSeq = 1ULL;
	NextRequestSeq = 1ULL;
	NextOpaqueToken = 2001ULL;
	NextTraceSeq = 1ULL;
	LastDeliveredChildEventId = 0ULL;
	LastDeliveredParentEventId = 0ULL;
	DeathZoneClearCount = 0;

	Zones = MoveTemp(LocalZones);
	Rng.Reset(Config.BattleSeed);
	Players.Reset();
	for (const FHKSeatStartConfig& SeatCfg : Config.Seats)
	{
		FHeroKillPlayerState Player;
		Player.Seat = SeatCfg.Seat;
		Player.Faction = SeatCfg.Faction;
		Player.bIsHuman = SeatCfg.bIsHuman;
		Player.MaxHp = SeatCfg.MaxHp;
		Player.CurrentHp = SeatCfg.InitialHp;
		Player.bAlive = (SeatCfg.InitialHp > 0);
		Players.Add(Player);
	}

	Registry = MoveTemp(LocalRegistry);
	BehaviorByInstanceId = MoveTemp(LocalBehaviors);
	GlobalOpportunityStates.Reset();
	PublishedBusinessFacts.Reset();
	EffectExecCounts.Reset();
	LastLoadoutResult = MoveTemp(LocalLoadoutRes);
	FrameStack.Reset();
	WindowPool.Reset();
	SkillExecPool.Reset();
	TypedBusinessPool.Reset();
	CardSelectPool.Reset();
	SuspendedRequestFrameIds.Reset();
	OpenRequest.Reset();
	OpenRequestFrameKind = EHKAtomicFrameKind::None;
	Budget = FHKBudgetState();
	Budget.MaxBudget = Config.MaxRootBudget;
	FaultInfo = FHKFaultInfo();
	TraceLog.Reset();

	AppendTrace(0ULL, 0ULL, 0ULL, TEXT("G01_START"), TurnOwnerSeat, INDEX_NONE, SeatCount, TEXT("OK"));
	return true;
}

bool FHKAtomicKernel::TryReserveBudget(int32 RequiredSlots, FString& OutReason)
{
	return Budget.TryReserve(RequiredSlots, OutReason);
}
bool FHKAtomicKernel::TryPushFrame(
	EHKAtomicFrameKind Kind,
	uint64 ParentEventId,
	int32 ContextIndex,
	int32 OwnerSeat,
	bool bConsumeReserved,
	uint64& OutEventId,
	bool bSealFaultOnBudgetFailure)
{
	OutEventId = 0ULL;
	const uint64 ExpectedPhysicalParent = FrameStack.IsEmpty() ? 0ULL : FrameStack.Last().EventId;
	if (ParentEventId != ExpectedPhysicalParent)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("TryPushFrame"), TEXT("压栈父事件号与物理栈顶不一致。"));
		return false;
	}

	if (bConsumeReserved)
	{
		if (Budget.ReservedCount <= 0)
		{
			if (bSealFaultOnBudgetFailure)
			{
				SealFault(EHKFaultCode::BudgetExceeded, TEXT("TryPushFrame"), TEXT("核销预留预算时 ReservedCount 为 0。"));
			}
			return false;
		}
		--Budget.ReservedCount;
		++Budget.UsedCount;
	}
	else
	{
		FString BudgetErr;
		if (!TryReserveBudget(1, BudgetErr))
		{
			if (bSealFaultOnBudgetFailure)
			{
				SealFault(EHKFaultCode::BudgetExceeded, TEXT("TryPushFrame"), BudgetErr);
			}
			return false;
		}
		--Budget.ReservedCount;
		++Budget.UsedCount;
	}

	const uint64 NewEventId = NextEventId++;
	const uint64 RootId = FrameStack.IsEmpty() ? NewEventId : FrameStack[0].RootEventId;
	if (FrameStack.IsEmpty())
	{
		Budget.ActiveRootEventId = RootId;
	}

	FHKAtomicStackFrame Frame;
	Frame.RootEventId = RootId;
	Frame.ParentEventId = ParentEventId;
	Frame.EventId = NewEventId;
	Frame.Kind = Kind;
	Frame.ContextIndex = ContextIndex;
	Frame.OwnerSeat = OwnerSeat;

	if (!FrameStack.IsEmpty())
	{
		FrameStack.Last().ExpectedChildEventId = NewEventId;
	}
	FrameStack.Add(Frame);
	OutEventId = NewEventId;
	AppendTrace(RootId, ParentEventId, NewEventId, TEXT("Q02_PUSH"), OwnerSeat, INDEX_NONE, static_cast<int32>(Kind), TEXT("Push"));
	return true;
}

bool FHKAtomicKernel::TryDeliverChildResult(uint64 TargetParentEventId, uint64 ChildEventId, FString& OutError)
{
	OutError.Reset();
	if (FrameStack.IsEmpty())
	{
		OutError = TEXT("帧栈为空，无法交付子结果。");
		return false;
	}
	FHKAtomicStackFrame& Parent = FrameStack.Last();
	if (Parent.EventId != TargetParentEventId)
	{
		OutError = TEXT("子结果目标父事件号与当前栈顶不匹配。");
		return false;
	}
	if (Parent.ExpectedChildEventId == 0ULL || Parent.ExpectedChildEventId != ChildEventId)
	{
		OutError = TEXT("子结果事件号与父帧期望子事件号不匹配或已消费，拒绝重复交付。");
		return false;
	}
	if (Parent.bPendingChildValid)
	{
		OutError = TEXT("父帧已存在未消费子结果，拒绝重复交付。");
		return false;
	}
	Parent.bPendingChildValid = true;
	Parent.PendingChildEventId = ChildEventId;
	Parent.bPendingChildConsumed = false;
	LastDeliveredParentEventId = TargetParentEventId;
	LastDeliveredChildEventId = ChildEventId;
	return true;
}

void FHKAtomicKernel::ReleaseFrameContext(const FHKAtomicStackFrame& Frame)
{
	SuspendedRequestFrameIds.RemoveSingle(Frame.EventId);
	if (Frame.Kind == EHKAtomicFrameKind::AtomicWindow && WindowPool.IsValidIndex(Frame.ContextIndex))
	{
		WindowPool[Frame.ContextIndex].bActive = false;
	}
	else if (Frame.Kind == EHKAtomicFrameKind::SkillTrigger && SkillExecPool.IsValidIndex(Frame.ContextIndex))
	{
		SkillExecPool[Frame.ContextIndex].bActive = false;
	}
	else if (Frame.Kind == EHKAtomicFrameKind::CardSelect && CardSelectPool.IsValidIndex(Frame.ContextIndex))
	{
		CardSelectPool[Frame.ContextIndex].bActive = false;
	}
	else if (TypedBusinessPool.IsValidIndex(Frame.ContextIndex))
	{
		TypedBusinessPool[Frame.ContextIndex].bActive = false;
	}
}

void FHKAtomicKernel::ExecuteTerminalAbortClean(EHKBattleOutcome TerminalOutcome, const FString& Reason)
{
	Outcome = TerminalOutcome;
	OpenRequest.Reset();
	OpenRequestFrameKind = EHKAtomicFrameKind::None;
	SuspendedRequestFrameIds.Reset();

	for (int32 Idx = FrameStack.Num() - 1; Idx >= 0; --Idx)
	{
		FrameStack[Idx].bAbortCleaned = true;
		FrameStack[Idx].bPendingChildValid = false;
		ReleaseFrameContext(FrameStack[Idx]);
	}
	FrameStack.Reset();
	Budget.ReservedCount = 0;
	AppendTrace(Budget.ActiveRootEventId, 0ULL, 0ULL, TEXT("G07_TERMINAL"), INDEX_NONE, INDEX_NONE, static_cast<int32>(Outcome), Reason);
}

void FHKAtomicKernel::SealFault(EHKFaultCode Code, const FString& LastSource, const FString& Reason)
{
	Outcome = EHKBattleOutcome::Faulted;
	OpenRequest.Reset();
	OpenRequestFrameKind = EHKAtomicFrameKind::None;
	SuspendedRequestFrameIds.Reset();

	FaultInfo.Code = Code;
	FaultInfo.BattleSeed = Rng.GetBattleSeed();
	FaultInfo.BudgetUsed = Budget.UsedCount;
	FaultInfo.BudgetMax = Budget.MaxBudget;
	FaultInfo.LastSourceKey = LastSource;
	FaultInfo.Reason = Reason;
	if (!FrameStack.IsEmpty())
	{
		const FHKAtomicStackFrame& Top = FrameStack.Last();
		FaultInfo.RootEventId = Top.RootEventId;
		FaultInfo.ParentEventId = Top.ParentEventId;
		FaultInfo.EventId = Top.EventId;
		FaultInfo.FrameStep = Top.Step;
	}
	for (int32 Idx = FrameStack.Num() - 1; Idx >= 0; --Idx)
	{
		ReleaseFrameContext(FrameStack[Idx]);
	}
	FrameStack.Reset();
	Budget.ReservedCount = 0;
	AppendTrace(FaultInfo.RootEventId, FaultInfo.ParentEventId, FaultInfo.EventId, TEXT("Q05_FAULT"), INDEX_NONE, INDEX_NONE, static_cast<int32>(Code), Reason);
}

EHKStepOutcome FHKAtomicKernel::Advance()
{
	const EHKStepOutcome Result = HKFrameAdvance::Run(bStarted, Outcome, OpenRequest, FrameStack,
		[this]() { return StepTopFrame(); },
		[this](EHKStepOutcome StepRes) -> EHKStepOutcome
		{
			if (StepRes == EHKStepOutcome::Completed || StepRes == EHKStepOutcome::Aborted)
			{
				const FHKAtomicStackFrame Finished = FrameStack.Pop(EAllowShrinking::No);
				ReleaseFrameContext(Finished);
				AppendTrace(Finished.RootEventId, Finished.ParentEventId, Finished.EventId, TEXT("Q03_POP"), Finished.OwnerSeat, INDEX_NONE, static_cast<int32>(Finished.Kind), TEXT("Pop"));
				if (!FrameStack.IsEmpty())
				{
					FString DeliverErr;
					if (!TryDeliverChildResult(Finished.ParentEventId, Finished.EventId, DeliverErr))
					{
						SealFault(EHKFaultCode::InvalidFrameState, TEXT("Advance"), DeliverErr);
						return EHKStepOutcome::Faulted;
					}
					const int32 ParentIdx = FrameStack.Num() - 1;
					if (FrameStack[ParentIdx].Kind == EHKAtomicFrameKind::CardSelect
						&& CardSelectPool.IsValidIndex(FrameStack[ParentIdx].ContextIndex))
					{
						CardSelectPool[FrameStack[ParentIdx].ContextIndex].bNeedRefresh = true;
					}
				}
				return StepRes;
			}
			return EHKStepOutcome::Faulted;
		},
		[this](const TCHAR* Reason) { SealFault(EHKFaultCode::NoProgressStall, TEXT("Advance"), Reason); });
	if (Result == EHKStepOutcome::Completed)
	{
		if (Budget.ActiveRootEventId != 0ULL)
		{
			AppendTrace(Budget.ActiveRootEventId, 0ULL, 0ULL, TEXT("Q04_ROOT_DONE"), INDEX_NONE, INDEX_NONE, Budget.UsedCount, TEXT("Done"));
			Budget.ActiveRootEventId = 0ULL;
			Budget.UsedCount = 0;
			Budget.ReservedCount = 0;
		}
	}
	return Result;
}

EHKStepOutcome FHKAtomicKernel::StepTopFrame()
{
	const int32 TopIdx = FrameStack.Num() - 1;
	if (FrameStack[TopIdx].bNoProgressProbe)
	{
		return EHKStepOutcome::Progressed;
	}
	switch (FrameStack[TopIdx].Kind)
	{
	case EHKAtomicFrameKind::AtomicWindow: return StepAtomicWindow(TopIdx);
	case EHKAtomicFrameKind::SkillTrigger: return StepSkillTrigger(TopIdx);
	case EHKAtomicFrameKind::CardSelect:   return StepCardSelect(TopIdx);
	case EHKAtomicFrameKind::Generic:
	case EHKAtomicFrameKind::TurnPhase:
	case EHKAtomicFrameKind::DelayedCard:
	case EHKAtomicFrameKind::Judgment:
	case EHKAtomicFrameKind::Strike:
	case EHKAtomicFrameKind::Damage:
	case EHKAtomicFrameKind::Dying:
	case EHKAtomicFrameKind::Trick:
	case EHKAtomicFrameKind::Interaction:
		return StepTypedBusiness(TopIdx);
	default:
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("StepTopFrame"), TEXT("遇到未知或非法事件帧种类。"));
		return EHKStepOutcome::Faulted;
	}
}

int32 FHKAtomicKernel::GetActivePoolCount() const
{
	int32 Count = 0;
	for (const FWindowFrameCtx& Ctx : WindowPool) if (Ctx.bActive) ++Count;
	for (const FSkillExecFrameCtx& Ctx : SkillExecPool) if (Ctx.bActive) ++Count;
	for (const FTypedBusinessFrameCtx& Ctx : TypedBusinessPool) if (Ctx.bActive) ++Count;
	for (const FCardSelectFrameCtx& Ctx : CardSelectPool) if (Ctx.bActive) ++Count;
	return Count;
}

int32 FHKAtomicKernel::GetEffectExecCount(const FString& Key) const
{
	const int32* Found = EffectExecCounts.Find(Key);
	return (Found != nullptr) ? *Found : 0;
}

void FHKAtomicKernel::AppendTrace(
	uint64 RootId,
	uint64 ParentId,
	uint64 EventId,
	const FString& Tag,
	int32 ActorSeat,
	int32 TargetSeat,
	int32 Value,
	const FString& Detail)
{
	FHKTraceEntry Entry;
	Entry.Seq = NextTraceSeq++;
	Entry.RootEventId = RootId;
	Entry.ParentEventId = ParentId;
	Entry.EventId = EventId;
	Entry.Tag = Tag;
	Entry.ActorSeat = ActorSeat;
	Entry.TargetSeat = TargetSeat;
	Entry.Value = Value;
	Entry.Detail = Detail;
	TraceLog.Add(MoveTemp(Entry));
}
