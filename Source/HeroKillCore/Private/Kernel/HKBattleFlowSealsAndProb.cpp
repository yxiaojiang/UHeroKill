// 版权与工程归属：HeroKill
// 职责：实现 FHKBattleFlowKernel 的多来源主辅印四象限战斗接入、真实追加子效果执行与统一概率运行期结算。
// 依赖：HKBattleFlowKernel.h、HKSealLinkage.h、HKProbabilityRuntime.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::TryBindAndValidateProbSource(
	const FHKProbSourceSpec& Spec,
	int32 LocalSeatCount,
	FHKSourceRegistry& TargetRegistry,
	const FHKLoadoutRuntime& TargetLoadout,
	const FHKSealLinkageRuntime& TargetSealLinkage,
	const TMap<uint64, FHKFlowListenerSpec>& TargetListeners,
	FHKLoadoutRuntime::FIsSeatAlive IsAlive,
	uint64& InOutCommitSeq,
	const TArray<FHKProbSourceSpec>& ExistingSources,
	FHKProbSourceSpec& OutBound,
	FString& OutError) const
{
	OutError.Reset();
	if (Spec.OwnerSeat < 0 || Spec.OwnerSeat >= LocalSeatCount)
	{
		OutError = TEXT("概率来源席位越界");
		return false;
	}
	if (Spec.SkillId.IsEmpty() || Spec.Level <= 0 || Spec.BasePermyriad < 0 || Spec.BasePermyriad > 10000)
	{
		OutError = TEXT("概率来源技能名、等级或基础万分比非法");
		return false;
	}
	// 同组重复拒绝、异组独立、跨席隔离：统一检查显式活跃来源与独立辅印活跃来源，已失活来源允许重装。
	if (Spec.HookKind != EHKProbHookKind::None)
	{
		for (const FHKProbSourceSpec& Existing : ExistingSources)
		{
			if (Existing.OwnerSeat != Spec.OwnerSeat)
			{
				continue;
			}
			if (Existing.SourceInstanceId != 0ULL)
			{
				const FHKSourceInstance* ExInst = TargetRegistry.FindInstance(Existing.SourceInstanceId);
				if (!ExInst || !ExInst->bActive || !ExInst->bOwnerAlive || ExInst->SourceGeneration != Existing.SourceGeneration)
				{
					continue;
				}
			}
			if (FHKSealLinkageRuntime::AreProbHooksConflicting(Existing.HookKind, Existing.RequiredEffectiveCardId, Spec.HookKind, Spec.RequiredEffectiveCardId))
			{
				OutError = FString::Printf(TEXT("座位 %d 禁止重复注册同组概率来源（Hook=%d，Skill=%s）"),
					Spec.OwnerSeat, static_cast<int32>(Spec.HookKind), *Spec.SkillId);
				return false;
			}
		}
		TArray<FHKProbSourceSpec> SealProbSources;
		TargetSealLinkage.CollectActiveIndependentProbSources(Spec.OwnerSeat, TargetRegistry, SealProbSources);
		for (const FHKProbSourceSpec& SealSrc : SealProbSources)
		{
			if (FHKSealLinkageRuntime::AreProbHooksConflicting(SealSrc.HookKind, SealSrc.RequiredEffectiveCardId, Spec.HookKind, Spec.RequiredEffectiveCardId))
			{
				OutError = FString::Printf(TEXT("座位 %d 显式概率来源与活跃独立辅印同组冲突（Hook=%d，Skill=%s）"),
					Spec.OwnerSeat, static_cast<int32>(Spec.HookKind), *Spec.SkillId);
				return false;
			}
		}
	}

	OutBound = Spec;
	if (OutBound.SourceInstanceId == 0ULL)
	{
		FHKSourceRegistrationSpec PReg;
		PReg.OwnerSeat = OutBound.OwnerSeat;
		PReg.SkillId = OutBound.SkillId;
		PReg.HandlerId = FString::Printf(TEXT("PROB_%d_%d"), static_cast<int32>(OutBound.HookKind), OutBound.HandlerIndex);
		PReg.Category = OutBound.bIsIndependentSupportSeal ? EHKSourceCategory::IndependentSupportSeal : EHKSourceCategory::Innate;
		PReg.Channel = EHKSourceChannel::ProbModifier;
		PReg.SameNamePolicy = EHKSourceMergePolicy::Independent;
		PReg.AnchorKey = FString::Printf(TEXT("ProbSrc:%d:%s:%d"), OutBound.OwnerSeat, *OutBound.SkillId, OutBound.HandlerIndex);
		if (!TargetRegistry.TryRegisterSource(PReg, InOutCommitSeq++, OutBound.SourceInstanceId, OutBound.SourceGeneration, OutError))
		{
			return false;
		}
	}
	else
	{
		const FHKSourceInstance* Inst = TargetRegistry.FindInstance(OutBound.SourceInstanceId);
		if (!Inst || !Inst->bActive || !Inst->bOwnerAlive)
		{
			OutError = TEXT("显式概率来源实例不存在、已失活或持有席已阵亡");
			return false;
		}
		if (Inst->Spec.OwnerSeat != OutBound.OwnerSeat || Inst->SourceGeneration != OutBound.SourceGeneration
			|| !Inst->Spec.SkillId.Equals(OutBound.SkillId, ESearchCase::CaseSensitive))
		{
			OutError = TEXT("显式概率来源的席位、技能名或世代与注册表不一致");
			return false;
		}
		const FHKSourceQuotaPolicy Policy = ResolveSourceQuotaPolicyWithState(
			*Inst, TargetRegistry, TargetLoadout, TargetSealLinkage, TargetListeners, IsAlive);
		// 登记时尚未产生目标机会；只有所有存活目标都不能提供额度时才拒绝。
		bool bCanUse = HasAvailableQuotaForPolicy(*Inst, Policy);
		if (!bCanUse && TargetLoadout.FindSkill(Inst->SourceInstanceId))
		{
			for (int32 Target = 0; Target < LocalSeatCount && !bCanUse; ++Target)
			{
				bCanUse = IsAlive(Target) && HasAvailableQuotaForPolicy(*Inst, ResolveSourceQuotaPolicyWithState(
					*Inst, TargetRegistry, TargetLoadout, TargetSealLinkage, TargetListeners, IsAlive, nullptr, Target));
			}
		}
		if (!bCanUse)
		{
			OutError = TEXT("显式概率来源限次已耗尽");
			return false;
		}
	}
	return true;
}

bool FHKBattleFlowKernel::InitializeStartSealsAndProb(
	const FHKBattleFlowStartConfig& Config,
	int32 LocalSeatCount,
	FHKSourceRegistry& LocalRegistry,
	const FHKLoadoutRuntime& LocalLoadout,
	const TMap<uint64, FHKFlowListenerSpec>& LocalListeners,
	uint64& InOutLocalCommitSeq,
	FHKSealLinkageRuntime& OutLocalSealLinkage,
	TArray<FHKProbSourceSpec>& OutLocalProbSources,
	FString& OutError) const
{
	OutLocalSealLinkage.Reset();
	OutLocalProbSources.Reset();
	for (const auto& LoadoutPair : Config.SeatSealLoadouts)
	{
		if (LoadoutPair.Key < 0 || LoadoutPair.Key >= LocalSeatCount)
		{
			OutError = TEXT("开局失败：主辅印配装席位越界");
			return false;
		}
		if (!OutLocalSealLinkage.TryBindSeatLoadoutAtomic(LoadoutPair.Key, LoadoutPair.Value, LocalRegistry, InOutLocalCommitSeq, OutError))
		{
			return false;
		}
	}

	OutLocalProbSources.Reserve(Config.ProbSources.Num());
	const auto StartSeatAlive = [LocalSeatCount](int32 Seat) { return Seat >= 0 && Seat < LocalSeatCount; };
	for (const FHKProbSourceSpec& PSpec : Config.ProbSources)
	{
		FHKProbSourceSpec BoundP;
		if (!TryBindAndValidateProbSource(
			PSpec, LocalSeatCount, LocalRegistry, LocalLoadout, OutLocalSealLinkage, LocalListeners,
			StartSeatAlive, InOutLocalCommitSeq, OutLocalProbSources, BoundP, OutError))
		{
			return false;
		}
		OutLocalProbSources.Add(MoveTemp(BoundP));
	}
	return true;
}

bool FHKBattleFlowKernel::PrepareOpeningStateAndFacts(
	const FHKBattleFlowStartConfig& Config,
	const TArray<FHeroKillPlayerState>& LocalPlayers,
	FHeroKillCardZoneManager& LocalZones,
	FHKSourceRegistry& LocalRegistry,
	uint64& InOutLocalCommitSeq,
	uint64& InOutLocalNextFactId,
	TMap<FString, FHKActiveSkillSpec>& OutActiveSkills,
	TMap<FString, uint64>& OutActiveSkillSourceIds,
	TArray<FHKAtomicFactRecord>& OutOpeningFacts,
	FString& OutError) const
{
	OutActiveSkills.Reset();
	OutActiveSkillSourceIds.Reset();
	OutOpeningFacts.Reset();

	for (const FHKActiveSkillSpec& ASpec : Config.ActiveSkills)
	{
		if (ASpec.SkillId.IsEmpty() || !LocalPlayers.IsValidIndex(ASpec.OwnerSeat))
		{
			OutError = TEXT("开局失败：主动技能 ID 为空或所属席位越界");
			return false;
		}
		FHKSourceRegistrationSpec RegSpec;
		RegSpec.Category = EHKSourceCategory::Innate;
		RegSpec.Channel = EHKSourceChannel::Active;
		RegSpec.OwnerSeat = ASpec.OwnerSeat;
		RegSpec.SkillId = ASpec.SkillId;
		RegSpec.HandlerId = TEXT("EFF_ACTIVE_SKILL");
		RegSpec.ListenMoment = EHKAtomicMoment::None;
		RegSpec.LimitPerTurn = FMath::Max(0, ASpec.LimitPerTurn);
		uint64 SrcId = 0ULL;
		uint32 Gen = 0U;
		if (!LocalRegistry.TryRegisterSource(RegSpec, InOutLocalCommitSeq++, SrcId, Gen, OutError))
		{
			return false;
		}
		const FString Key = FString::Printf(TEXT("%d:%s"), ASpec.OwnerSeat, *ASpec.SkillId);
		OutActiveSkills.Add(Key, ASpec);
		OutActiveSkillSourceIds.Add(Key, SrcId);
	}

	auto AppendFact = [&](EHKAtomicMoment Moment, EHKUnitKind UnitKind, uint64 UnitIndex, int32 Amt, const FString& Tag) -> bool
	{
		FHKAtomicFactRecord Draft;
		Draft.BattleId = Config.BattleId;
		Draft.RootEventId = 1ULL;
		Draft.EventId = 1ULL;
		Draft.CommitSeq = InOutLocalCommitSeq++;
		Draft.FactId = InOutLocalNextFactId++;
		Draft.Moment = Moment;
		Draft.UnitKind = UnitKind;
		Draft.UnitIndex = UnitIndex;
		Draft.Participants.ActorSeat = Config.FirstActiveSeat;
		Draft.Participants.AffectedSeat = Config.FirstActiveSeat;
		Draft.Participants.TurnOwnerSeat = Config.FirstActiveSeat;
		Draft.Amount = Amt;
		Draft.ReasonTag = Tag;
		FHKAtomicFactRecord Frozen;
		if (!FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, OutError))
		{
			return false;
		}
		OutOpeningFacts.Add(MoveTemp(Frozen));
		return true;
	};

	if (!Config.bStartInPlayPhase)
	{
		// 严格按目录顺序生成开局事实：G01（初始化完成）→ G02（发牌前）→ G03（首手发牌明细）→ G04（游戏开始）→ G05（首轮开始）。
		if (!AppendFact(EHKAtomicMoment::G01, EHKUnitKind::PerMatch, 0ULL, LocalPlayers.Num(), TEXT("BattleInit"))) return false;
		if (Config.OpeningCardsPerSeat > 0 && !AppendFact(EHKAtomicMoment::G02, EHKUnitKind::PerMatch, 0ULL, Config.OpeningCardsPerSeat, TEXT("BeforeOpeningDeal"))) return false;
	}
	if (Config.OpeningCardsPerSeat > 0)
	{
		const uint64 DealCommitSeq = InOutLocalCommitSeq++;
		const FHKCardMoveWriteResult DealRes = FHKCardMoveWritePoint::CommitOpeningDeal(
			LocalZones, Config.OpeningCardsPerSeat, Config.BattleId, 1ULL, 1ULL, DealCommitSeq, Config.FirstActiveSeat, InOutLocalNextFactId);
		if (!DealRes.bSuccess)
		{
			OutError = DealRes.ErrorReason;
			return false;
		}
		if (!Config.bStartInPlayPhase) OutOpeningFacts.Append(DealRes.Projections);
	}
	if (!Config.bStartInPlayPhase)
	{
		if (!AppendFact(EHKAtomicMoment::G04, EHKUnitKind::PerMatch, 0ULL, LocalPlayers.Num(), TEXT("GameStart"))) return false;
		if (!AppendFact(EHKAtomicMoment::G05, EHKUnitKind::PerRound, 1ULL, 1, TEXT("RoundStart"))) return false;
	}
	return true;
}

bool FHKBattleFlowKernel::TryRegisterCombatProbSource(
	const FHKProbSourceSpec& Spec,
	uint64& OutSourceInstanceId,
	uint32& OutGeneration,
	FString& OutError)
{
	OutSourceInstanceId = 0ULL;
	OutGeneration = 0U;
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress)
	{
		OutError = TEXT("对局未开始或已结束，无法注册战斗概率来源");
		return false;
	}
	if (!Players.IsValidIndex(Spec.OwnerSeat))
	{
		OutError = TEXT("概率来源席位非法");
		return false;
	}

	FHKProbSourceSpec Bound;
	if (!TryBindAndValidateProbSource(
		Spec, SeatCount, Registry, LoadoutRuntime, SealLinkage, ListenersBySourceId,
		[this](int32 Seat) { return IsSeatAlive(Seat); }, NextCommitSeq, RegisteredProbSources, Bound, OutError))
	{
		return false;
	}
	OutSourceInstanceId = Bound.SourceInstanceId;
	OutGeneration = Bound.SourceGeneration;
	RegisteredProbSources.Add(MoveTemp(Bound));
	return true;
}

void FHKBattleFlowKernel::CollectActiveProbSourcesForHooks(
	const TArray<EHKProbHookKind>& Hooks,
	int32 AttackerSeat,
	int32 DefenderSeat,
	TArray<FHKProbSourceSpec>& OutSources) const
{
	OutSources.Reset();

	auto MatchesHookAndSeat = [&](const FHKProbSourceSpec& Src) -> bool
	{
		if (!Hooks.Contains(Src.HookKind))
		{
			return false;
		}
		switch (Src.HookKind)
		{
		case EHKProbHookKind::RedShield:
		case EHKProbHookKind::BlackShield:
		case EHKProbHookKind::DamageRevenge:
		case EHKProbHookKind::DamageDisarm:
			return Src.OwnerSeat == DefenderSeat;
		default:
			return Src.OwnerSeat == AttackerSeat;
		}
	};

	// 1. 汇总显式注册到战斗内核的概率来源（经 FHKSourceRegistry 实时核验存活、活跃与多令牌封锁）。
	for (const FHKProbSourceSpec& Src : RegisteredProbSources)
	{
		if (!MatchesHookAndSeat(Src))
		{
			continue;
		}
		FHKProbSourceSpec Live = Src;
		if (Live.SourceInstanceId != 0ULL)
		{
			const FHKSourceInstance* Inst = Registry.FindInstance(Live.SourceInstanceId);
			if (!Inst || !Inst->bActive || !Inst->bOwnerAlive
				|| Inst->SourceGeneration != Live.SourceGeneration || !HasAvailableQuotaWithSeals(*Inst, nullptr, DefenderSeat))
			{
				Live.bActive = false;
			}
			else if (!Inst->DisableTokens.IsEmpty())
			{
				Live.bDisabled = true;
			}
		}
		OutSources.Add(MoveTemp(Live));
	}

	// 2. 汇总主辅印运行期中活跃且未封锁的独立辅印概率来源。
	TArray<int32> CheckSeats;
	if (AttackerSeat != INDEX_NONE) CheckSeats.AddUnique(AttackerSeat);
	if (DefenderSeat != INDEX_NONE) CheckSeats.AddUnique(DefenderSeat);
	for (int32 S : CheckSeats)
	{
		TArray<FHKProbSourceSpec> SealSources;
		SealLinkage.CollectActiveIndependentProbSources(S, Registry, SealSources);
		for (FHKProbSourceSpec& SSrc : SealSources)
		{
			const FHKSourceInstance* SInst = (SSrc.SourceInstanceId != 0ULL) ? Registry.FindInstance(SSrc.SourceInstanceId) : nullptr;
			if (SInst && !HasAvailableQuotaWithSeals(*SInst, nullptr, DefenderSeat))
			{
				continue;
			}
			if (MatchesHookAndSeat(SSrc))
			{
				OutSources.Add(MoveTemp(SSrc));
			}
		}
	}
}

bool FHKBattleFlowKernel::EvaluateCombatProbBatchWithQuota(
	const TArray<FHKProbSourceSpec>& BatchSources,
	const FHKProbOpportunityContext& ProbCtx,
	const TCHAR* FaultTag,
	TArray<FHKProbJudgmentRecord>& OutNewRecs)
{
	FString ProbErr;
	const int32 TargetSeat = ProbCtx.DefenderSeat;
	const auto TryLockBeforeRoll = [this, TargetSeat](const FHKProbSourceSpec& Spec)
	{
		return TryLockProbQuotaBeforeRoll(Spec, nullptr, TargetSeat);
	};
	const auto FinalizeAfterRoll = [this, TargetSeat](const FHKProbSourceSpec& Spec, bool bSuccess, FString& Err)
	{
		return FinalizeProbQuotaAfterRoll(Spec, bSuccess, Err, nullptr, TargetSeat);
	};
	if (!ProbRuntime.EvaluateHookBatch(BatchSources, ProbCtx, Rng, TryLockBeforeRoll, FinalizeAfterRoll, OutNewRecs, ProbErr))
	{
		SealFault(EHKFaultCode::InternalWriteFailure, FaultTag, ProbErr);
		return false;
	}
	return true;
}
