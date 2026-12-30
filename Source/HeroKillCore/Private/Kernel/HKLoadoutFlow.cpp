// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的配装技能接入：开局装配、换槽、触发资格、确认后判定、效果队列与转化张数校验。
// 依赖：HKBattleFlowKernel.h 与 HKLoadoutAssembly.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，零 UObject、零浮点、零 I/O；子树挂起后从效果游标继续，不重复判定。

#include "Kernel/HKBattleFlowKernel.h"

namespace HKLoadoutFlowInternal
{
	int32 GetIntParam(const FHeroKillEffectSpec& Effect, const TCHAR* Name, int32 DefaultValue)
	{
		const FHeroKillEffectParamValue* Param = Effect.Params.Find(Name);
		int32 Value = DefaultValue;
		return (Param && Param->TryGetInt(Value)) ? Value : DefaultValue;
	}
}

bool FHKBattleFlowKernel::InitializeStartLoadouts(
	const FHKBattleFlowStartConfig& Config,
	FHKSourceRegistry& LocalRegistry,
	uint64& InOutLocalCommitSeq,
	TMap<uint64, FHKFlowListenerSpec>& InOutListeners,
	FHKLoadoutRuntime& OutRuntime,
	FString& OutError) const
{
	OutRuntime.Reset();
	if (Config.SeatLoadouts.IsEmpty())
	{
		// 即便没有英雄配装，装备授予的被动与转化仍须读取本局定义。
		return OutRuntime.TryInitialize(Config.LoadoutCatalog, Config.SeatLoadouts, Config.Seats.Num(),
			LocalRegistry, InOutLocalCommitSeq, OutError);
	}
	for (const TPair<int32, FHKSeatLoadoutConfig>& Pair : Config.SeatLoadouts)
	{
		if (Config.SeatSealLoadouts.Contains(Pair.Key))
		{
			OutError = FString::Printf(TEXT("开局失败：座位 %d 同时提供了配装选择与手工主辅印绑定"), Pair.Key);
			return false;
		}
	}
	return OutRuntime.TryInitialize(Config.LoadoutCatalog, Config.SeatLoadouts, Config.Seats.Num(), LocalRegistry, InOutLocalCommitSeq, OutError)
		&& SyncLoadoutListeners(OutRuntime, LocalRegistry, InOutListeners, OutError);
}

bool FHKBattleFlowKernel::SyncLoadoutListeners(
	const FHKLoadoutRuntime& Runtime,
	const FHKSourceRegistry& SourceRegistry,
	TMap<uint64, FHKFlowListenerSpec>& InOutListeners,
	FString& OutError)
{
	for (auto It = InOutListeners.CreateIterator(); It; ++It)
	{
		if (It.Value().Action == EHKFlowListenerAction::LoadoutSkill && !Runtime.FindSkill(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	for (const FHKLoadoutSkillInstance& Skill : Runtime.GetSkills())
	{
		const FHKSourceInstance* Inst = SourceRegistry.FindInstance(Skill.SourceInstanceId);
		const FHeroKillSkillDefinition* Def = Runtime.FindSkillDefinition(Skill.SkillId);
		if (!Inst || !Def)
		{
			OutError = FString::Printf(TEXT("配装技能 %s 缺少来源实例或定义"), *Skill.SkillId);
			return false;
		}
		if (Inst->Spec.Channel != EHKSourceChannel::EventListener || InOutListeners.Contains(Skill.SourceInstanceId))
		{
			continue;
		}
		FHKFlowListenerSpec Listener;
		Listener.Registration = Inst->Spec;
		Listener.Action = EHKFlowListenerAction::LoadoutSkill;
		Listener.bAskConfirm = Def->bAskBeforeRoll;
		Listener.bAllowOnStrikeDamageOnly = Def->ListenTiming == TEXT("BeforeStrikeDamage");
		InOutListeners.Add(Skill.SourceInstanceId, MoveTemp(Listener));
	}
	return true;
}

bool FHKBattleFlowKernel::TrySetSeatLoadoutSlots(int32 Seat, const TArray<FHeroKillSealSlot>& Slots, FHeroKillSealSlotError& OutSlotError)
{
	OutSlotError = FHeroKillSealSlotError{};
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutSlotError.Reason = TEXT("对局未开始或已结束，无法修改印槽");
		return false;
	}
	// 运行期按席双向写前原子互斥：已启用手工主辅印绑定的席位严禁混用正式印槽接口。
	if (SealLinkage.FindSeatBindings(Seat) != nullptr)
	{
		OutSlotError.Reason = FString::Printf(TEXT("座位 %d 已启用手工主辅印绑定，禁止调用正式印槽修改接口"), Seat);
		return false;
	}
	FHKLoadoutRuntime NextRuntime = LoadoutRuntime;
	FHKSourceRegistry NextRegistry = Registry;
	TMap<uint64, FHKFlowListenerSpec> NextListeners = ListenersBySourceId;
	uint64 CommitSeq = NextCommitSeq;
	FString Error;
	if (!NextRuntime.TrySetSlots(Seat, Slots, NextRegistry, CommitSeq, Error, &OutSlotError))
	{
		if (OutSlotError.Reason.IsEmpty())
		{
			OutSlotError.Reason = Error;
		}
		return false;
	}
	if (!SyncLoadoutListeners(NextRuntime, NextRegistry, NextListeners, Error))
	{
		OutSlotError.Reason = Error;
		return false;
	}
	LoadoutRuntime = MoveTemp(NextRuntime);
	Registry = MoveTemp(NextRegistry);
	ListenersBySourceId = MoveTemp(NextListeners);
	NextCommitSeq = CommitSeq;
	return true;
}

bool FHKBattleFlowKernel::TrySetSeatLoadoutSlots(int32 Seat, const TArray<FHeroKillSealSlot>& Slots, FString& OutError)
{
	FHeroKillSealSlotError SlotError;
	if (!TrySetSeatLoadoutSlots(Seat, Slots, SlotError))
	{
		OutError = SlotError.Reason;
		return false;
	}
	OutError.Reset();
	return true;
}

bool FHKBattleFlowKernel::TrySetSeatLoadoutSlot(int32 Seat, const FHeroKillSealSlot& Slot, FHeroKillSealSlotError& OutSlotError)
{
	OutSlotError = FHeroKillSealSlotError{};
	OutSlotError.Slot = Slot;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutSlotError.Reason = TEXT("对局未开始或已结束，无法修改印槽");
		return false;
	}
	if (SealLinkage.FindSeatBindings(Seat) != nullptr)
	{
		OutSlotError.Reason = FString::Printf(TEXT("座位 %d 已启用手工主辅印绑定，禁止调用正式印槽修改接口"), Seat);
		return false;
	}
	const FHKSeatLoadoutConfig* Config = LoadoutRuntime.FindSeat(Seat);
	if (!Config)
	{
		OutSlotError.Reason = FString::Printf(TEXT("座位 %d 没有配装，无法修改印槽"), Seat);
		return false;
	}
	TArray<FHeroKillSealSlot> Slots = Config->Slots;
	Slots.RemoveAll([&Slot](const FHeroKillSealSlot& Item) { return Item.Category == Slot.Category && Item.SlotIndex == Slot.SlotIndex; });
	// 卸空槽也交给校验器检查类别与槽位范围。
	Slots.Add(Slot);
	if (!TrySetSeatLoadoutSlots(Seat, Slots, OutSlotError))
	{
		if (OutSlotError.Slot.SealId.IsEmpty() && !Slot.SealId.IsEmpty())
		{
			OutSlotError.Slot = Slot;
		}
		return false;
	}
	return true;
}

bool FHKBattleFlowKernel::TrySetSeatLoadoutSlot(int32 Seat, const FHeroKillSealSlot& Slot, FString& OutError)
{
	FHeroKillSealSlotError SlotError;
	if (!TrySetSeatLoadoutSlot(Seat, Slot, SlotError))
	{
		OutError = SlotError.Reason;
		return false;
	}
	OutError.Reset();
	return true;
}

TArray<FHeroKillSealBindingDiagnostic> FHKBattleFlowKernel::GetSeatLoadoutDiagnostics(int32 Seat, int32 TargetSeat) const
{
	return LoadoutRuntime.GetBindingDiagnostics(Seat, TargetSeat, Registry, [this](int32 QuerySeat) { return IsSeatAlive(QuerySeat); });
}

bool FHKBattleFlowKernel::EvaluateLoadoutSkill(const FHKSourceInstance& Inst, int32 TargetSeat, FHKEffectiveSkill& OutEffective, FString& OutReason) const
{
	const auto IsAlive = [this](int32 Seat) { return IsSeatAlive(Seat); };
	if (!LoadoutRuntime.ResolveEffectiveSkill(Inst.SourceInstanceId, TargetSeat, Registry, IsAlive, OutEffective))
	{
		OutReason = TEXT("配装技能来源不存在、已失活或被封锁");
		return false;
	}
	const FHeroKillSkillDefinition& Def = OutEffective.Definition;
	if (Def.TargetRule != TEXT("None") && 1LL + static_cast<int64>(Def.SealTargetCountDelta) <= 0LL)
	{
		OutReason = TEXT("目标数量修正后无合法目标");
		return false;
	}
	const bool bTargetMismatch = TargetSeat == INDEX_NONE
		// 转化技能的对象由随后的用牌入口校验，这里还没有目标。
		? (Def.TargetRule == TEXT("Other") && !Inst.Spec.bAllowVirtualConvert)
		: ((Def.TargetRule == TEXT("Self") && TargetSeat != Inst.Spec.OwnerSeat) || (Def.TargetRule == TEXT("Other") && TargetSeat == Inst.Spec.OwnerSeat));
	if (bTargetMismatch || (TargetSeat != INDEX_NONE && Def.TargetRule != TEXT("None") && !IsSeatAlive(TargetSeat)))
	{
		OutReason = FString::Printf(TEXT("技能 %s 的目标不满足目标规则"), *Def.SkillId);
		return false;
	}
	if (Def.Effects.Num() == 1)
	{
		const FString& Handler = Def.Effects[0].HandlerId;
		const bool bSwap = Handler == TEXT("EFF_SWAP_HANDS");
		if (bSwap || Handler == TEXT("EFF_GIVE_HAND"))
		{
			const int32 Count = Zones.GetHandCards(Inst.Spec.OwnerSeat).Num();
			if (Count == 0 || !IsSeatAlive(TargetSeat) || (bSwap && Count != Zones.GetHandCards(TargetSeat).Num()))
			{
				OutReason = TEXT("转交须有手牌，整手交换须双方手牌非空且等量");
				return false;
			}
		}
	}
	OutEffective.EffectBeneficiarySeat = (Def.TargetRule == TEXT("None") || TargetSeat == INDEX_NONE)
		? Inst.Spec.OwnerSeat
		: TargetSeat;
	for (const FString& ConditionId : Def.ConditionIds)
	{
		if (!LoadoutRuntime.EvaluateCondition(OutEffective, ConditionId, Registry, IsAlive))
		{
			OutReason = FString::Printf(TEXT("技能 %s 的发动条件 %s 不成立"), *Def.SkillId, *ConditionId);
			return false;
		}
	}
	if (!FHKLoadoutRuntime::ValidateEffects(OutEffective, Inst.Spec.ListenMoment, OutReason))
	{
		return false;
	}
	if (Inst.Spec.bMandatory && OutEffective.GetTotalCostCount() > 0)
	{
		OutReason = FString::Printf(TEXT("强制触发技能 %s 不支持需要玩家选牌的费用配置"), *Def.SkillId);
		return false;
	}
	if (!HasAvailableQuotaWithSeals(Inst, &OutEffective, TargetSeat))
	{
		OutReason = FString::Printf(TEXT("技能 %s 的次数额度已用尽"), *Def.SkillId);
		return false;
	}
	if (Def.ReentryPolicy == EHeroKillSkillReentryPolicy::Deny)
	{
		for (const FFlowFrame& Frame : FrameStack)
		{
			const FWindowContext* Window = Frame.Kind == EHKFlowFrameKind::PostEventWindow ? Pools.Window.Find(Frame.PoolIndex, Frame.PoolGeneration) : nullptr;
			if (Window && Window->RunningLoadoutSourceId == Inst.SourceInstanceId)
			{
				OutReason = FString::Printf(TEXT("技能 %s 正在结算，禁止重入"), *Def.SkillId);
				return false;
			}
		}
	}
	return true;
}

bool FHKBattleFlowKernel::EvaluateLoadoutTrigger(const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact, FHKEffectiveSkill& OutEffective, FString& OutReason) const
{
	OutReason.Reset();
	const FHeroKillSkillDefinition* BaseDef = LoadoutRuntime.FindSkillDefinition(Inst.Spec.SkillId);
	if (!BaseDef)
	{
		return false;
	}
	const FHKLoadoutEventRoles Roles = FHKLoadoutRuntime::ResolveEventRoles(Inst.Spec.OwnerSeat, *BaseDef, Fact);
	if (!Roles.bSubscriberEligible)
	{
		return false;
	}
	const auto IsAlive = [this](int32 Seat) { return IsSeatAlive(Seat); };
	if (!LoadoutRuntime.ResolveEffectiveSkill(Inst.SourceInstanceId, Roles.SupportTargetScopeSeat, Registry, IsAlive, OutEffective))
	{
		return false;
	}
	OutEffective.TargetSeat = Roles.SupportTargetScopeSeat;
	OutEffective.EffectBeneficiarySeat = Roles.EffectBeneficiarySeat;

	const FHeroKillSkillDefinition& Def = OutEffective.Definition;
	if (Def.TargetRule != TEXT("None") && 1LL + static_cast<int64>(Def.SealTargetCountDelta) <= 0LL)
	{
		return false;
	}
	if (Roles.bRequireBeneficiaryAlive && !IsSeatAlive(Roles.EffectBeneficiarySeat))
	{
		return false;
	}
	for (const FString& ConditionId : Def.ConditionIds)
	{
		if (!LoadoutRuntime.EvaluateCondition(OutEffective, ConditionId, Registry, IsAlive))
		{
			OutReason = FString::Printf(TEXT("技能 %s 的发动条件 %s 不成立"), *Def.SkillId, *ConditionId);
			return false;
		}
	}
	if (!FHKLoadoutRuntime::ValidateEffects(OutEffective, Inst.Spec.ListenMoment, OutReason))
	{
		return false;
	}
	if (Inst.Spec.bMandatory && OutEffective.GetTotalCostCount() > 0)
	{
		OutReason = FString::Printf(TEXT("强制触发技能 %s 不支持需要玩家选牌的费用配置"), *Def.SkillId);
		return false;
	}
	if (!HasAvailableQuotaWithSeals(Inst, &OutEffective, Roles.SupportTargetScopeSeat))
	{
		OutReason = TEXT("次数额度已耗尽");
		return false;
	}
	if (Def.ReentryPolicy == EHeroKillSkillReentryPolicy::Deny)
	{
		for (const FFlowFrame& Frame : FrameStack)
		{
			const FWindowContext* Window = Frame.Kind == EHKFlowFrameKind::PostEventWindow ? Pools.Window.Find(Frame.PoolIndex, Frame.PoolGeneration) : nullptr;
			if (Window && Window->RunningLoadoutSourceId == Inst.SourceInstanceId)
			{
				OutReason = FString::Printf(TEXT("技能 %s 正在结算，禁止重入"), *Def.SkillId);
				return false;
			}
		}
	}
	return true;
}

bool FHKBattleFlowKernel::ValidateLoadoutCostCards(int32 Seat, const FHeroKillSkillDefinition& Def, const TArray<int32>& CardIds, FString& OutError) const
{
	TSet<int32> Seen;
	for (int32 CardId : CardIds)
	{
		const FHeroKillEntityCard* Card = Zones.FindEntityCard(CardId);
		if (Seen.Contains(CardId) || !Card || Card->Location.OwnerSeat != Seat
			|| (Card->Location.Zone != EHeroKillCardZone::Hand && Card->Location.Zone != EHeroKillCardZone::Equipment))
		{
			OutError = TEXT("技能费用牌重复，或不属于本人手牌与装备区，零副作用拒绝");
			return false;
		}
		Seen.Add(CardId);
		if (Def.Cost.bHasRequiredColor
			&& FHeroKillCardAttributeRules::DeriveColorFromSuit(QueryEffectiveSuit(Seat, *Card)) != Def.Cost.RequiredColor)
		{
			OutError = TEXT("技能费用牌的有效颜色不满足要求，零副作用拒绝");
			return false;
		}
	}
	return true;
}

bool FHKBattleFlowKernel::ValidateLoadoutConvert(const FHKSourceInstance& Inst, int32 BackingCount, FString& OutError, int32 ScopeSeat) const
{
	if (!LoadoutRuntime.FindSkill(Inst.SourceInstanceId))
	{
		return true;
	}
	FHKEffectiveSkill Effective;
	if (!EvaluateLoadoutSkill(Inst, ScopeSeat, Effective, OutError))
	{
		return false;
	}
	const FHeroKillSkillDefinition& Def = Effective.Definition;
	if (Def.BaseProbBp < 10000 || !Effective.ProbModifiers.IsEmpty() || Def.Cost.DiscardCount > 0)
	{
		OutError = FString::Printf(TEXT("转化技能 %s 带有概率或额外弃牌费用修正，当前不支持，拒绝发动"), *Def.SkillId);
		return false;
	}
	if (BackingCount != Def.Cost.CardCount)
	{
		OutError = FString::Printf(TEXT("转化底牌张数不匹配（需 %d 张，实际 %d 张）"), Def.Cost.CardCount, BackingCount);
		return false;
	}
	return true;
}

bool FHKBattleFlowKernel::BeginLoadoutTrigger(const FHKCandidateEntry& Cand, const FHKAtomicFactRecord& Fact, uint64 WindowEventId)
{
	FWindowContext* Ctx = FrameStack.Num() > 0 && FrameStack.Last().EventId == WindowEventId
		? Pools.Window.Find(FrameStack.Last().PoolIndex, FrameStack.Last().PoolGeneration) : nullptr;
	const FHKSourceInstance* Inst = Registry.FindInstance(Cand.SourceInstanceId);
	if (!Ctx || !Inst)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("BeginLoadoutTrigger"), TEXT("配装技能所在监听窗或来源实例已失效"));
		return false;
	}
	if (!Ctx->LockedLoadout.IsSet() || Ctx->LockedLoadout->SourceInstanceId != Cand.SourceInstanceId)
	{
		Ctx->LockedLoadout.Reset();
		FHKEffectiveSkill Effective;
		FString Reason;
		if (!EvaluateLoadoutTrigger(*Inst, Fact, Effective, Reason))
		{
			LogIsolatedListener(*Inst, Fact, Reason);
			return true;
		}
		Ctx->LockedLoadout = MoveTemp(Effective);
	}
	Ctx->LoadoutFact = Fact;
	return ExecuteLockedLoadoutSkill(WindowEventId);
}

bool FHKBattleFlowKernel::ExecuteLockedLoadoutSkill(uint64 WindowEventId)
{
	FWindowContext* Ctx = FrameStack.Num() > 0 && FrameStack.Last().EventId == WindowEventId
		? Pools.Window.Find(FrameStack.Last().PoolIndex, FrameStack.Last().PoolGeneration) : nullptr;
	if (!Ctx || !Ctx->LockedLoadout.IsSet())
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("ExecuteLockedLoadoutSkill"), TEXT("缺少已锁定的配装技能定义"));
		return false;
	}
	const FHKEffectiveSkill Locked = MoveTemp(Ctx->LockedLoadout.GetValue());
	Ctx->LockedLoadout.Reset();
	const FHeroKillSkillDefinition& Def = Locked.Definition;
	const FHKSourceInstance* Inst = Registry.FindInstance(Locked.SourceInstanceId);
	// 费用子树可能让来源离场、被封锁或用掉额度；已付费用不退，但不再判定，并记录明确失效原因。
	if (!Inst || !Inst->bActive || !Inst->bOwnerAlive || Inst->SourceGeneration != Locked.SourceGeneration
		|| Inst->Spec.OwnerSeat != Locked.OwnerSeat)
	{
		ExecutionLog.Add(FString::Printf(TEXT("LoadoutSkillCancelled:%s:Seat=%d:来源已不在位"), *Def.SkillId, Locked.OwnerSeat));
		return true;
	}
	if (!Inst->DisableTokens.IsEmpty())
	{
		ExecutionLog.Add(FString::Printf(TEXT("LoadoutSkillCancelled:%s:Seat=%d:来源已被封锁"), *Def.SkillId, Locked.OwnerSeat));
		return true;
	}
	if (!HasAvailableQuotaWithSeals(*Inst, &Locked, Locked.TargetSeat))
	{
		ExecutionLog.Add(FString::Printf(TEXT("LoadoutSkillCancelled:%s:Seat=%d:次数额度已耗尽"), *Def.SkillId, Locked.OwnerSeat));
		return true;
	}

	FString Error;
	ExecutionLog.Add(FString::Printf(TEXT("WindowExec:%s:Seat=%d:Fact=%llu"), *Def.SkillId, Locked.OwnerSeat, Ctx->LoadoutFact.FactId));

	FHKProbSourceSpec Roll;
	Roll.SourceInstanceId = Locked.SourceInstanceId;
	Roll.SourceGeneration = Locked.SourceGeneration;
	Roll.OwnerSeat = Locked.OwnerSeat;
	Roll.SkillId = Def.SkillId;
	Roll.Level = FMath::Max(1, Locked.SkillLevel);
	Roll.HookKind = EHKProbHookKind::LoadoutSkill;
	Roll.UnitKind = Def.JudgmentUnit == EHeroKillSkillJudgmentUnit::PerTarget ? EHKProbUnitGranularity::PerTargetItem
		: (Def.JudgmentUnit == EHeroKillSkillJudgmentUnit::PerDamageEvent ? EHKProbUnitGranularity::PerDamageEvent
			: (Def.JudgmentUnit == EHeroKillSkillJudgmentUnit::PerDamagePoint ? EHKProbUnitGranularity::PerPointOrder : EHKProbUnitGranularity::PerCard));
	Roll.BasePermyriad = Def.BaseProbBp;
	Roll.Modifiers = Locked.ProbModifiers;
	Roll.Force = NextLoadoutRollForce;
	NextLoadoutRollForce = EHeroKillPermyriadForce::None;

	FHKProbOpportunityContext Chance;
	// 严禁耦合递增计数器：与 P02 放弃/取消路径共用同一稳定窗口与来源锚点键，确保防重一致。
	Chance.OpportunityKey = FHKProbabilityRuntime::MakeStableLoadoutOpportunityKey(
		WindowEventId, Locked.SourceInstanceId, Locked.SourceGeneration, 0, Ctx->LoadoutFact.FactId);
	Chance.UnitId = Ctx->LoadoutFact.FactId;
	Chance.bDeferEffectFinalize = true;
	Chance.AttackerSeat = Locked.OwnerSeat;
	Chance.DefenderSeat = Locked.TargetSeat;
	TArray<FHKProbJudgmentRecord> Records;
	const auto TryLockBeforeRoll = [this, &Locked](const FHKProbSourceSpec& Spec)
	{
		return TryLockProbQuotaBeforeRoll(Spec, &Locked, Locked.TargetSeat);
	};
	const auto FinalizeAfterRoll = [this, &Locked](const FHKProbSourceSpec& Spec, bool bSuccess, FString& QuotaErr)
	{
		return FinalizeProbQuotaAfterRoll(Spec, bSuccess, QuotaErr, &Locked, Locked.TargetSeat);
	};
	if (!ProbRuntime.EvaluateHookBatch({ Roll }, Chance, Rng, TryLockBeforeRoll, FinalizeAfterRoll, Records, Error) || Records.Num() != 1)
	{
		SealFault(EHKFaultCode::InternalWriteFailure, TEXT("LoadoutSkillRoll"), Error.IsEmpty() ? FString(TEXT("配装技能判定没有产生记录")) : Error);
		return false;
	}
	for (const FString& Line : Records[0].LockedModifierLog)
	{
		ExecutionLog.Add(FString::Printf(TEXT("LoadoutRoll:%s:%s"), *Def.SkillId, *Line));
	}
	if (!Records[0].bSuccess)
	{
		return true;
	}

	if (!Records[0].bEffectFinalized)
	{
		Ctx->PendingLoadoutJudgment = Records[0].JudgmentKey;
	}
	Ctx->bLoadoutApplied = false;
	Ctx->LoadoutQueue.Reset();
	Ctx->LoadoutCursor = 0;
	Ctx->RunningLoadoutSourceId = Locked.SourceInstanceId;
	const auto Enqueue = [&](const FHeroKillEffectSpec& Effect, bool bAppended, const FString& SourceKey, const FString& ModifierId)
	{
		FHKLoadoutEffectItem& Item = Ctx->LoadoutQueue.AddDefaulted_GetRef();
		Item.Effect = Effect;
		Item.OwnerSeat = Locked.OwnerSeat;
		Item.EffectSeat = Locked.GetEffectSeat();
		Item.SkillId = Def.SkillId;
		Item.bAppended = bAppended;
		Item.SourceKey = SourceKey;
		Item.ModifierId = ModifierId;
	};
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		Enqueue(Effect, false, FString(), FString());
	}
	for (const FHeroKillSealAppendedRuntimeEffect& Appended : Def.AppendedSealEffects)
	{
		Enqueue(Appended.Effect, true, Appended.SourceKey, Appended.ModifierId);
	}
	// 效果带 RequireTargetChoice=true 时，在判定成功后、效果队列执行前真实挂起选目标；挂起期间换槽/降级不改写已锁定队列。
	bool bRequiresTargetChoice = false;
	for (const FHeroKillEffectSpec& Effect : Def.Effects)
	{
		const FHeroKillEffectParamValue* ChoiceParam = Effect.Params.Find(TEXT("RequireTargetChoice"));
		bool bFlag = false;
		if (ChoiceParam && ChoiceParam->TryGetBool(bFlag) && bFlag)
		{
			bRequiresTargetChoice = true;
			break;
		}
	}
	if (bRequiresTargetChoice)
	{
		TArray<FHKRequestOption> TargetOptions;
		for (int32 Off = 0; Off < SeatCount; ++Off)
		{
			const int32 CandidateSeat = GetSeatOffsetOrder(Locked.OwnerSeat, Off);
			if (!IsSeatAlive(CandidateSeat))
			{
				continue;
			}
			if (Def.TargetRule == TEXT("Self") && CandidateSeat != Locked.OwnerSeat)
			{
				continue;
			}
			if (Def.TargetRule == TEXT("Other") && CandidateSeat == Locked.OwnerSeat)
			{
				continue;
			}
			FHKRequestOption Opt;
			Opt.OpaqueToken = RequestState.NextOpaqueToken++;
			Opt.OptionKey = FString::Printf(TEXT("Seat:%d"), CandidateSeat);
			Opt.PublicLabel = Opt.OptionKey;
			TargetOptions.Add(MoveTemp(Opt));
		}
		if (TargetOptions.IsEmpty())
		{
			FinishLoadoutEffects(*Ctx);
			return true;
		}
		Ctx->bWaitingLoadoutEffectTarget = true;
		Ctx->PendingLoadoutTargetChooserSeat = Locked.OwnerSeat;
		Ctx->PendingLoadoutTargetRule = Def.TargetRule;
		Ctx->PendingLoadoutTargetSourceId = Locked.SourceInstanceId;
		Ctx->PendingLoadoutTargetSourceGen = Locked.SourceGeneration;
		OpenFlowRequest(WindowEventId, Locked.OwnerSeat, EHKFlowRequestKind::LoadoutEffectTargetSelect, false, Def.SkillId, MoveTemp(TargetOptions));
		return true;
	}
	return RunLoadoutEffects(WindowEventId);
}

// 最后一项也可能派生子窗。仅由持有判定键的父窗在子树返回或清栈时结清。
void FHKBattleFlowKernel::FinishLoadoutEffects(FWindowContext& Window)
{
	if (!Window.PendingLoadoutJudgment.IsEmpty())
	{
		FString Error;
		const FString Key = MoveTemp(Window.PendingLoadoutJudgment);
		const bool bClosed = ProbRuntime.FinalizeDeferredEffect(Key, Window.bLoadoutApplied, Error);
		checkf(bClosed, TEXT("配装判定键失效：%s"), *Error);
	}
	Window.bSkillApplied = Window.bLoadoutApplied;
	Window.LoadoutQueue.Reset();
	Window.LoadoutCursor = 0;
	Window.RunningLoadoutSourceId = 0ULL;
	Window.bLoadoutApplied = false;
}

bool FHKBattleFlowKernel::RunLoadoutEffects(uint64 WindowEventId)
{
	const int32 FrameIdx = FrameStack.Num() - 1;
	if (FrameIdx < 0 || FrameStack[FrameIdx].EventId != WindowEventId)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("RunLoadoutEffects"), TEXT("配装技能效果队列不在栈顶监听窗"));
		return false;
	}
	const int32 PoolIdx = FrameStack[FrameIdx].PoolIndex;
	const uint32 PoolGen = FrameStack[FrameIdx].PoolGeneration;
	while (FWindowContext* Ctx = Pools.Window.Find(PoolIdx, PoolGen))
	{
		const auto* Next = Ctx->LoadoutQueue.IsValidIndex(Ctx->LoadoutCursor) ? &Ctx->LoadoutQueue[Ctx->LoadoutCursor] : nullptr;
		// B289 只允许自减后的这一项在非终局继续，不能放行其他持有者已死亡的效果。
		const bool bContinueAfterLoss = Next && Next->Effect.HandlerId == TEXT("EFF_DEAL_DAMAGE")
			&& Ctx->LoadoutCursor == 1 && Ctx->LoadoutQueue[0].Effect.HandlerId == TEXT("EFF_LOSE_HP")
			&& GetProfile(Next->OwnerSeat).bHasB289SingleTargetExempt;
		if (!Next || (!IsSeatAlive(Next->OwnerSeat) && !bContinueAfterLoss))
		{
			FinishLoadoutEffects(*Ctx);
			return true;
		}
		// 先推进游标再执行：子树挂起后恢复时不会重复这一条。
		const FHKLoadoutEffectItem Item = Ctx->LoadoutQueue[Ctx->LoadoutCursor++];
		const FHKAtomicFactRecord Fact = Ctx->LoadoutFact;
		if (!IsSeatAlive(Item.EffectSeat))
		{
			continue;
		}
		FString Error;
		// 每条追加效果单独计一格预算，超限时该条零提交并封口。
		if (Item.bAppended)
		{
			if (Budget.UsedCount + Budget.ReservedCount + 1 > Budget.MaxBudget)
			{
				SealFault(EHKFaultCode::BudgetExceeded, TEXT("LoadoutAppendedEffect"),
					FString::Printf(TEXT("根预算超限，追加效果 %s（%s）未执行"), *Item.ModifierId, *Item.SourceKey));
				return false;
			}
			if (!TryReserveAndConsumeBudget(1, TEXT("LoadoutAppendedEffect"), Error))
			{
				return false;
			}
		}
		bool bExecuted = true;
		if (Item.Effect.HandlerId == TEXT("EFF_GIVE_HAND") || Item.Effect.HandlerId == TEXT("EFF_SWAP_HANDS"))
		{
			const bool bSwap = Item.Effect.HandlerId == TEXT("EFF_SWAP_HANDS");
			const auto& Hand = Zones.GetHandCards(Item.OwnerSeat);
			const auto& Other = Zones.GetHandCards(Item.EffectSeat);
			if (Hand.IsEmpty() || (bSwap && Hand.Num() != Other.Num())) continue;
			FHKCardMoveWriteInput Move;
			Move.BattleId = BattleId;
			Move.RootEventId = CurrentRootEventId;
			Move.ParentEventId = WindowEventId;
			Move.EventId = NextEventId++;
			Move.BusinessBatchId = NextBatchId++;
			Move.CommitSeq = NextCommitSeq++;
			Move.ActorSeat = Item.OwnerSeat;
			Move.TurnOwnerSeat = TurnOwnerSeat;
			Move.Reason = bSwap ? EHKCardMoveReason::BatchSwap : EHKCardMoveReason::GiveGift;
			Move.ReasonTag = Item.SkillId;
			const auto From = FHeroKillCardLocation::MakeHand(Item.OwnerSeat);
			const auto To = FHeroKillCardLocation::MakeHand(Item.EffectSeat);
			for (int32 Id : Hand) Move.BatchRequest.Items.Add({Id, From, To});
			if (bSwap)
			{
				for (int32 Id : Other) Move.BatchRequest.Items.Add({Id, To, From});
			}
			FHKCardMoveWriteResult Result;
			bExecuted = CommitCardMove(MoveTemp(Move), true, Result, Error);
		}
		else if (Item.Effect.HandlerId == TEXT("EFF_LOSE_HP"))
		{
			bExecuted = LoseHpInternal(Item.OwnerSeat, HKLoadoutFlowInternal::GetIntParam(Item.Effect, TEXT("HpLoss"), 0), Item.SkillId, true, Error);
		}
		else if (Item.Effect.HandlerId == TEXT("EFF_DEAL_DAMAGE"))
		{
			FHKDamageInput Hit;
			Hit.SourceSeat = Item.OwnerSeat;
			Hit.TargetSeat = Item.EffectSeat;
			Hit.BaseAmount = HKLoadoutFlowInternal::GetIntParam(Item.Effect, TEXT("Damage"), 0);
			Hit.Category = EHKDamageCategory::IndependentSkill;
			Hit.ParentEventId = WindowEventId;
			uint64 Event = 0;
			bExecuted = BeginDamageInternal(Hit, true, Event, Error);
		}
		else if (Item.Effect.HandlerId == TEXT("EFF_DRAW_CARDS"))
		{
			const int32 Count = HKLoadoutFlowInternal::GetIntParam(Item.Effect, TEXT("DrawCount"), 1);
			if (Count > 0)
			{
				FHKDrawWriteInput Draw;
				Draw.ParentEventId = WindowEventId;
				Draw.ActorSeat = Item.OwnerSeat;
				Draw.BeneficiarySeat = Item.EffectSeat;
				if (Item.EffectSeat != Item.OwnerSeat)
				{
					Draw.DestinationKind = EHKDrawDestinationKind::DirectAssignHand;
				}
				Draw.TurnOwnerSeat = TurnOwnerSeat;
				Draw.RequestedCount = Count;
				Draw.Reason = EHKCardMoveReason::ExtraDraw;
				Draw.ReasonTag = Item.SkillId;
				Ctx->bPendingDrawIsLoadout = true;
				const bool bOk = BeginSuspendableDraw(Ctx->PendingDraw, MoveTemp(Draw), true, WindowEventId, EHKFlowFrameKind::PostEventWindow, PoolIdx, PoolGen, Error, false);
				if (Outcome == EHKBattleOutcome::Faulted) return false;
				if (!bOk)
				{
					if (FWindowContext* FailWin = Pools.Window.Find(PoolIdx, PoolGen))
					{
						FailWin->bPendingDrawIsLoadout = false;
						FailWin->PendingDraw.Reset();
					}
					SealFault(EHKFaultCode::InternalWriteFailure, TEXT("LoadoutDraw"), Error);
					return false;
				}
				if (Outcome != EHKBattleOutcome::InProgress) return true;
				if (HasPushedChildAbove(FrameIdx, WindowEventId)) return true;
				FWindowContext* Current = Pools.Window.Find(PoolIdx, PoolGen);
				if (!Current) return false;
				if (Current->PendingDraw.bActive) return true;
				bExecuted = (Current->PendingDraw.Receipt.Outcome == EHKDrawRequestPhase::Completed
					&& Current->PendingDraw.Receipt.DrawnEntityIds.Num() > 0);
				Current->bPendingDrawIsLoadout = false;
				Current->PendingDraw.Reset();
			}
			else
			{
				bExecuted = false;
			}
		}
		else if (Item.Effect.HandlerId == TEXT("EFF_HEAL_HP"))
		{
			const int32 Heal = HKLoadoutFlowInternal::GetIntParam(Item.Effect, TEXT("Heal"), 1);
			int32 Actual = 0;
			// 满血或 0 点回复属于正常无收益，不中断后续效果。
			if (Heal > 0 && Players[Item.EffectSeat].CurrentHp < Players[Item.EffectSeat].MaxHp)
			{
				bExecuted = ExecuteRecoverHpInCurrentRoot(Item.EffectSeat, Heal, Item.SkillId, WindowEventId, Actual, Error);
			}
		}
		else if (Item.Effect.HandlerId == TEXT("EFF_TRIGGER_TIMING"))
		{
			FString Timing;
			bool bEmpty = false;
			EHKAtomicMoment Child = EHKAtomicMoment::None;
			const auto* Param = Item.Effect.Params.Find(TEXT("ChildTiming"));
			if (!Param || !Param->TryGetString(Timing) || !FHKAtomicCatalog::TryParseBusinessTiming(Timing, Child, bEmpty, Error))
			{
				SealFault(EHKFaultCode::InternalWriteFailure, Item.SkillId, TEXT("非法子时点"));
				return false;
			}
			auto Participants = Fact.Participants;
			Participants.ActorSeat = Item.EffectSeat;
			bExecuted = PublishSingleFact(Child, EHKUnitKind::PerOpportunity, Fact.FactId, Participants, 1,
				Item.SkillId, WindowEventId, 0, 0, true, true, Error);
		}
		else if (Item.Effect.HandlerId == TEXT("EFF_MODIFY_DAMAGE"))
		{
			bExecuted = ApplyPendingDamageDelta(Fact, HKLoadoutFlowInternal::GetIntParam(Item.Effect, TEXT("DamageDelta"), 0), Item.SkillId);
		}
		if (Outcome == EHKBattleOutcome::Faulted)
		{
			return false;
		}
		// 子窗入池可能搬迁本窗，不能复用派发前的指针。合法零收益仍按处理器执行记录。
		if (!bExecuted && !Error.IsEmpty())
		{
			SealFault(EHKFaultCode::InternalWriteFailure, TEXT("LoadoutEffect"), Error);
			return false;
		}
		if (FWindowContext* Current = Pools.Window.Find(PoolIdx, PoolGen))
		{
			Current->bLoadoutApplied |= bExecuted;
		}
		ExecutionLog.Add(FString::Printf(TEXT("LoadoutEffect:%s:%s%s%s"), *Item.SkillId, *Item.Effect.HandlerId,
			Item.bAppended ? TEXT(":Appended=") : TEXT(""), *Item.ModifierId));
		if (Outcome != EHKBattleOutcome::InProgress || FrameStack.Num() > FrameIdx + 1)
		{
			return true;
		}
	}
	SealFault(EHKFaultCode::InvalidFrameState, TEXT("RunLoadoutEffects"), TEXT("监听窗在效果结算中失效"));
	return false;
}
