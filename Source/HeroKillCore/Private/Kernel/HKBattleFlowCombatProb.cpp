// 版权与工程归属：HeroKill
// 职责：实现战斗运行期攻防、伤后、群攻概率钩子批量结算与追加子效果执行。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：纯 C++ 隔离战斗内核编译单元，热路径零 UObject、零浮点、零 I/O。

#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::EvaluateCombatStrikeDefenseProb(
	FStrikeContext& Ctx,
	FHKStrikeTargetItem& Item,
	uint64 StrikeEventId)
{
	TArray<FHKProbSourceSpec> BatchSources;
	CollectActiveProbSourcesForHooks(
		{ EHKProbHookKind::Precision, EHKProbHookKind::RedShield, EHKProbHookKind::BlackShield },
		Ctx.Input.AttackerSeat,
		Item.CurrentTargetSeat,
		BatchSources);
	if (BatchSources.IsEmpty())
	{
		return true;
	}

	FHKProbOpportunityContext ProbCtx;
	ProbCtx.OpportunityKey = FString::Printf(TEXT("StrikeDefense:%llu:Tgt:%llu"), StrikeEventId, Item.TargetItemId);
	ProbCtx.UnitId = Item.TargetItemId;
	ProbCtx.AttackerSeat = Ctx.Input.AttackerSeat;
	ProbCtx.DefenderSeat = Item.CurrentTargetSeat;
	ProbCtx.CardColor = Ctx.EffectiveColor;
	ProbCtx.bAlreadyForceHit = Item.bSnapshotForceHit || Ctx.Input.bForceHitByCard;
	ProbCtx.bPrecisionSucceeded = Item.bPrecisionForceHit;
	ProbCtx.bIsStrikeDamage = true;

	TArray<FHKProbJudgmentRecord> NewRecs;
	if (!EvaluateCombatProbBatchWithQuota(BatchSources, ProbCtx, TEXT("StrikeDefenseProb"), NewRecs))
	{
		return false;
	}

	for (const FHKProbSourceSpec& Src : BatchSources)
	{
		const FString JKey = FHKProbabilityRuntime::MakeJudgmentKey(Src, ProbCtx);
		const FHKProbJudgmentRecord* Rec = ProbRuntime.FindRecordByKey(JKey);
		if (!Rec || !Rec->bSuccess)
		{
			continue;
		}
		if (Src.HookKind == EHKProbHookKind::Precision)
		{
			Item.bPrecisionForceHit = true;
			Item.bNegatedByColorShield = false;
		}
		else if ((Src.HookKind == EHKProbHookKind::RedShield || Src.HookKind == EHKProbHookKind::BlackShield)
			&& !Item.bPrecisionForceHit && !ProbCtx.bAlreadyForceHit)
		{
			Item.bNegatedByColorShield = true;
		}
	}
	return true;
}

bool FHKBattleFlowKernel::EvaluateCombatStrikeEmpowerProb(FStrikeContext& Ctx, FHKStrikeTargetItem& Item, uint64 StrikeEventId, int32& OutEmpowerBonus)
{
	OutEmpowerBonus = 0;
	if (Ctx.bEmpowerProbEvaluated)
	{
		Item.bEmpowerProbEvaluated = true;
		OutEmpowerBonus = Ctx.CachedEmpowerBonus;
		return true;
	}
	Ctx.bEmpowerProbEvaluated = true;
	Item.bEmpowerProbEvaluated = true;

	TArray<FHKProbSourceSpec> BatchSources;
	CollectActiveProbSourcesForHooks({ EHKProbHookKind::Empower }, Ctx.Input.AttackerSeat, Item.CurrentTargetSeat, BatchSources);
	if (BatchSources.IsEmpty())
	{
		return true;
	}

	// 强化按张判定：同一张杀无论命中几个目标，均以 StrikeEventId 为唯一单位仅判一次并共享结果。
	FHKProbOpportunityContext ProbCtx;
	ProbCtx.OpportunityKey = FString::Printf(TEXT("StrikeEmpower:%llu"), StrikeEventId);
	ProbCtx.UnitId = StrikeEventId;
	ProbCtx.AttackerSeat = Ctx.Input.AttackerSeat;
	ProbCtx.DefenderSeat = Item.CurrentTargetSeat;
	ProbCtx.CardColor = Ctx.EffectiveColor;
	ProbCtx.bIsStrikeDamage = true;

	TArray<FHKProbJudgmentRecord> NewRecs;
	if (!EvaluateCombatProbBatchWithQuota(BatchSources, ProbCtx, TEXT("StrikeEmpowerProb"), NewRecs))
	{
		return false;
	}
	for (const FHKProbJudgmentRecord& Rec : NewRecs)
	{
		if (Rec.bSuccess)
		{
			++OutEmpowerBonus;
		}
	}
	Ctx.CachedEmpowerBonus = OutEmpowerBonus;
	return true;
}

bool FHKBattleFlowKernel::EvaluateCombatPostDamageProb(
	int32 FrameIdx,
	int32 PoolIdx,
	uint32 PoolGen,
	uint64 DamageEventId,
	bool& bOutPushedChild)
{
	bOutPushedChild = false;
	FDamageContext* Ctx = Pools.Damage.Find(PoolIdx, PoolGen);
	if (!Ctx || Ctx->bPostDamageProbEvaluated)
	{
		return true;
	}

	// 恢复挂起中的延迟生效记录（每个判定键仅结清一次，目标失效记 NaturalSuccessTargetLost）。
	if (Ctx->PendingDeferredProbKeys.Num() > 0)
	{
		const TArray<FString> Keys = MoveTemp(Ctx->PendingDeferredProbKeys);
		const TArray<int32> Targets = MoveTemp(Ctx->PendingDeferredProbTargets);
		Ctx->PendingDeferredProbKeys.Reset();
		Ctx->PendingDeferredProbTargets.Reset();
		for (int32 i = 0; i < Keys.Num(); ++i)
		{
			const int32 Tgt = Targets.IsValidIndex(i) ? Targets[i] : INDEX_NONE;
			const bool bTargetValid = (Tgt == INDEX_NONE) || IsSeatAlive(Tgt);
			FString FinErr;
			ProbRuntime.FinalizeDeferredEffect(Keys[i], bTargetValid, FinErr);
		}
	}

	auto FinalizeNow = [&](const FHKProbJudgmentRecord& R, bool bApplied)
	{
		if (R.bNatural && R.bSuccess && !R.bEffectFinalized)
		{
			FString FinErr;
			ProbRuntime.FinalizeDeferredEffect(R.JudgmentKey, bApplied, FinErr);
		}
	};

	// 杀之贪 D04 等待或后窗恢复：须依据真实实得张数结清 P04，不能只验发动席存活。
	if (Ctx->PendingDraw.bActive)
	{
		FString DrawErr;
		if (!ContinueSuspendableDraw(Ctx->PendingDraw, false, DrawErr))
		{
			return false;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return false;
		if (Outcome != EHKBattleOutcome::InProgress) return true;
		if (HasPushedChildAbove(FrameIdx, DamageEventId)) { bOutPushedChild = true; return true; }
		Ctx = Pools.Damage.Find(PoolIdx, PoolGen);
		if (!Ctx) return false;
	}
	if (Ctx->PendingDraw.bHasReceipt)
	{
		const bool bDrawnAny = (Ctx->PendingDraw.Receipt.Outcome == EHKDrawRequestPhase::Completed
			&& Ctx->PendingDraw.Receipt.DrawnEntityIds.Num() > 0);
		const FHKProbJudgmentRecord GreedRec = Ctx->PendingDrawGreedRecord;
		const bool bGreedValid = Ctx->bPendingDrawGreedValid;
		Ctx->bPendingDrawGreedValid = false;
		Ctx->PendingDrawGreedRecord = FHKProbJudgmentRecord();
		Ctx->PendingDraw.Reset();
		if (bGreedValid)
		{
			FinalizeNow(GreedRec, bDrawnAny);
		}
	}

	const uint64 DamageId = Ctx->DamageId;
	const bool bIsStrike = (Ctx->Input.Category == EHKDamageCategory::Strike);
	const int32 SrcSeat = Ctx->Input.bExplicitSourceless ? INDEX_NONE : Ctx->Input.SourceSeat;
	const int32 DefSeat = Ctx->CurrentTargetSeat;
	const bool bIsSelf = (SrcSeat != INDEX_NONE && SrcSeat == DefSeat);

	auto BuildBaseCtx = [&](const TCHAR* StageTag) -> FHKProbOpportunityContext
	{
		FHKProbOpportunityContext P;
		P.OpportunityKey = FString::Printf(TEXT("PostDmg:%llu:%s"), DamageId, StageTag);
		P.UnitId = DamageId;
		P.AttackerSeat = SrcSeat;
		P.DefenderSeat = DefSeat;
		P.bIsStrikeDamage = bIsStrike;
		P.bIsSelfDamage = bIsSelf;
		P.bAttackerFullHp = (SrcSeat != INDEX_NONE && Players.IsValidIndex(SrcSeat) && Players[SrcSeat].CurrentHp >= Players[SrcSeat].MaxHp);
		P.bDefenderHasEquipment = (DefSeat != INDEX_NONE && Zones.GetAllEquipmentCards(DefSeat).Num() > 0);
		P.bDefenderHasHorse = (DefSeat != INDEX_NONE
			&& (Zones.GetEquipmentCardInSlot(DefSeat, EHeroKillEquipmentSlot::OffensiveHorse) != FHeroKillEntityCard::InvalidEntityCardId
				|| Zones.GetEquipmentCardInSlot(DefSeat, EHeroKillEquipmentSlot::DefensiveHorse) != FHeroKillEntityCard::InvalidEntityCardId));
		P.bSourceAlive = (SrcSeat != INDEX_NONE && IsSeatAlive(SrcSeat));
		P.bSourceHasEquipment = (SrcSeat != INDEX_NONE && Zones.GetAllEquipmentCards(SrcSeat).Num() > 0);
		P.bDeferEffectFinalize = true;
		return P;
	};

	auto QueueOrFinalizeMove = [&](const FHKProbJudgmentRecord& R, int32 TargetSeat, bool bOk, bool bPushed, int32 LocalPoolIdx, uint32 LocalPoolGen)
	{
		if (!R.bNatural || !R.bSuccess || R.bEffectFinalized)
		{
			return;
		}
		if (bPushed)
		{
			if (FDamageContext* Ref = Pools.Damage.Find(LocalPoolIdx, LocalPoolGen))
			{
				Ref->PendingDeferredProbKeys.Add(R.JudgmentKey);
				Ref->PendingDeferredProbTargets.Add(TargetSeat);
			}
		}
		else
		{
			FString FinErr;
			ProbRuntime.FinalizeDeferredEffect(R.JudgmentKey, bOk, FinErr);
		}
	};

	// 统一按阶段准备批次、保存已判结果与批内游标，任一子效果挂起返回时保留当前阶段与游标，恢复后重验并继续余项。
	auto PrepareStage = [&](const TArray<EHKProbHookKind>& Hooks, const TCHAR* StageTag, bool bStageOwnerAlive) -> bool
	{
		Ctx->PostDamageStageItems.Reset();
		Ctx->PostDamageStageCursor = 0;
		Ctx->bPostDamageStagePrepared = true;
		if (!bStageOwnerAlive)
		{
			return true;
		}
		TArray<FHKProbSourceSpec> StageSources;
		CollectActiveProbSourcesForHooks(Hooks, SrcSeat, DefSeat, StageSources);
		if (StageSources.IsEmpty())
		{
			return true;
		}
		const FHKProbOpportunityContext PCtx = BuildBaseCtx(StageTag);
		TArray<FHKProbJudgmentRecord> Recs;
		if (!EvaluateCombatProbBatchWithQuota(StageSources, PCtx, StageTag, Recs))
		{
			return false;
		}
		for (const FHKProbJudgmentRecord& R : Recs)
		{
			if (!R.bSuccess) continue;
			FDamageContext::FPostDamageStageItem Item;
			Item.Record = R;
			for (const FHKProbSourceSpec& S : StageSources)
			{
				if (FHKProbabilityRuntime::MakeJudgmentKey(S, PCtx) == R.JudgmentKey)
				{
					Item.HookKind = S.HookKind;
					Item.SkillId = S.SkillId;
					Item.SourceInstanceId = S.SourceInstanceId;
					Item.SourceGeneration = S.SourceGeneration;
					break;
				}
			}
			Ctx->PostDamageStageItems.Add(MoveTemp(Item));
		}
		return true;
	};

	auto AdvanceStage = [&]()
	{
		Ctx->bPostDamageStagePrepared = false;
		Ctx->PostDamageStageCursor = 0;
		Ctx->PostDamageStageItems.Reset();
		++Ctx->PostDamageProbStage;
	};

	auto CommitDiscardEquip = [&](int32 Actor, int32 Target, int32 CardId, const TCHAR* ReasonTag, const FHKProbJudgmentRecord& Rec) -> bool
	{
		const FHeroKillEntityCard* ECard = (CardId != FHeroKillEntityCard::InvalidEntityCardId) ? Zones.FindEntityCard(CardId) : nullptr;
		if (!ECard) { FinalizeNow(Rec, false); return false; }
		FHKCardMoveWriteInput MoveIn;
		MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = DamageEventId; MoveIn.EventId = NextEventId++;
		MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
		MoveIn.ActorSeat = Actor; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
		MoveIn.Reason = EHKCardMoveReason::DiscardEffect; MoveIn.ReasonTag = ReasonTag;
		FHeroKillCardMoveItem It; It.EntityCardId = ECard->EntityCardId; It.FromLocation = ECard->Location; It.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveIn.BatchRequest.Items.Add(It);
		FHKCardMoveWriteResult Res; FString MoveErr;
		const bool bMoveOk = CommitCardMove(MoveTemp(MoveIn), true, Res, MoveErr) && Res.bSuccess;
		if (!bMoveOk && Outcome == EHKBattleOutcome::Faulted) return true;
		const bool bPushed = HasPushedChildAbove(FrameIdx, DamageEventId);
		QueueOrFinalizeMove(Rec, Target, bMoveOk, bPushed, PoolIdx, PoolGen);
		if (bPushed || Outcome != EHKBattleOutcome::InProgress) { bOutPushedChild = bPushed; return true; }
		return false;
	};

	while (Ctx && Ctx->PostDamageProbStage < 5)
	{
		const int32 Stage = Ctx->PostDamageProbStage;
		if (!Ctx->bPostDamageStagePrepared)
		{
			bool bPrepOk = true;
			if (Stage == 0) bPrepOk = PrepareStage({ EHKProbHookKind::StrikeGreed, EHKProbHookKind::Leech }, TEXT("GreedLeech"), SrcSeat != INDEX_NONE && IsSeatAlive(SrcSeat));
			else if (Stage == 1) bPrepOk = PrepareStage({ EHKProbHookKind::StrikeDisarm }, TEXT("StrikeDisarm"), SrcSeat != INDEX_NONE && IsSeatAlive(SrcSeat));
			else if (Stage == 2) bPrepOk = PrepareStage({ EHKProbHookKind::OverlordBow }, TEXT("OverlordBow"), SrcSeat != INDEX_NONE && IsSeatAlive(SrcSeat));
			else if (Stage == 3) bPrepOk = PrepareStage({ EHKProbHookKind::DamageRevenge }, TEXT("DamageRevenge"), IsSeatAlive(DefSeat));
			else if (Stage == 4) bPrepOk = PrepareStage({ EHKProbHookKind::DamageDisarm }, TEXT("DamageDisarm"), IsSeatAlive(DefSeat));
			if (!bPrepOk) return false;
		}

		while (Ctx && Ctx->PostDamageStageCursor < Ctx->PostDamageStageItems.Num())
		{
			const FDamageContext::FPostDamageStageItem Item = Ctx->PostDamageStageItems[Ctx->PostDamageStageCursor++];
			// 挂起恢复或逐项执行前重验来源活跃态、世代与多令牌封锁（本次机会许可已在批判时锁定扣次，不重复判额度）。
			if (Item.SourceInstanceId != 0ULL)
			{
				const FHKSourceInstance* LiveInst = Registry.FindInstance(Item.SourceInstanceId);
				if (!LiveInst || !LiveInst->bActive || !LiveInst->bOwnerAlive
					|| LiveInst->SourceGeneration != Item.SourceGeneration
					|| !LiveInst->DisableTokens.IsEmpty())
				{
					FinalizeNow(Item.Record, false);
					continue;
				}
			}
			if (Item.HookKind == EHKProbHookKind::StrikeGreed)
			{
				if (SrcSeat == INDEX_NONE || !IsSeatAlive(SrcSeat)) { FinalizeNow(Item.Record, false); continue; }
				FHKDrawWriteInput DIn;
				DIn.ParentEventId = DamageEventId;
				DIn.ActorSeat = SrcSeat; DIn.BeneficiarySeat = SrcSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
				DIn.RequestedCount = 1; DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = Item.SkillId;
				Ctx->PendingDrawGreedRecord = Item.Record;
				Ctx->bPendingDrawGreedValid = true;
				FString DrawErr;
				const bool bOk = BeginSuspendableDraw(Ctx->PendingDraw, MoveTemp(DIn), true, DamageEventId, EHKFlowFrameKind::DamageApply, PoolIdx, PoolGen, DrawErr, false);
				if (!bOk)
				{
					if (Outcome == EHKBattleOutcome::InProgress)
					{
						if (FDamageContext* FailCtx = Pools.Damage.Find(PoolIdx, PoolGen))
						{
							FailCtx->bPendingDrawGreedValid = false;
							FailCtx->PendingDrawGreedRecord = FHKProbJudgmentRecord();
							FailCtx->PendingDraw.Reset();
						}
						FinalizeNow(Item.Record, false);
					}
					return Outcome != EHKBattleOutcome::Faulted;
				}
				if (Outcome == EHKBattleOutcome::Faulted) return false;
				if (Outcome != EHKBattleOutcome::InProgress) { bOutPushedChild = false; return true; }
				if (HasPushedChildAbove(FrameIdx, DamageEventId)) { bOutPushedChild = true; return true; }
				Ctx = Pools.Damage.Find(PoolIdx, PoolGen);
				if (!Ctx) return false;
				if (Ctx->PendingDraw.bActive) { bOutPushedChild = true; return true; }
				const bool bDrawnAny = (Ctx->PendingDraw.bHasReceipt
					&& Ctx->PendingDraw.Receipt.Outcome == EHKDrawRequestPhase::Completed
					&& Ctx->PendingDraw.Receipt.DrawnEntityIds.Num() > 0);
				Ctx->bPendingDrawGreedValid = false;
				Ctx->PendingDrawGreedRecord = FHKProbJudgmentRecord();
				Ctx->PendingDraw.Reset();
				FinalizeNow(Item.Record, bDrawnAny);
			}
			else if (Item.HookKind == EHKProbHookKind::Leech)
			{
				if (SrcSeat == INDEX_NONE || !IsSeatAlive(SrcSeat) || Players[SrcSeat].CurrentHp >= Players[SrcSeat].MaxHp)
				{
					FinalizeNow(Item.Record, false);
					continue;
				}
				int32 Actual = 0; FString RecErr;
				const bool bRecOk = ExecuteRecoverHpInCurrentRoot(SrcSeat, 1, Item.SkillId, DamageEventId, Actual, RecErr) && Actual > 0;
				const bool bPushed = HasPushedChildAbove(FrameIdx, DamageEventId);
				if (Outcome == EHKBattleOutcome::Faulted) return false;
				QueueOrFinalizeMove(Item.Record, SrcSeat, bRecOk, bPushed, PoolIdx, PoolGen);
				if (bPushed || Outcome != EHKBattleOutcome::InProgress) { bOutPushedChild = bPushed; return true; }
			}
			else if (Item.HookKind == EHKProbHookKind::StrikeDisarm)
			{
				if (!IsSeatAlive(DefSeat)) { FinalizeNow(Item.Record, false); continue; }
				int32 DropId = Zones.GetEquipmentCardInSlot(DefSeat, EHeroKillEquipmentSlot::DefensiveHorse);
				if (DropId == FHeroKillEntityCard::InvalidEntityCardId) DropId = Zones.GetEquipmentCardInSlot(DefSeat, EHeroKillEquipmentSlot::OffensiveHorse);
				if (DropId == FHeroKillEntityCard::InvalidEntityCardId)
				{
					const TArray<int32> Equips = Zones.GetAllEquipmentCards(DefSeat);
					if (Equips.Num() > 0) DropId = Equips[0];
				}
				if (CommitDiscardEquip(SrcSeat, DefSeat, DropId, TEXT("StrikeDisarmDrop"), Item.Record))
				{
					return Outcome != EHKBattleOutcome::Faulted;
				}
			}
			else if (Item.HookKind == EHKProbHookKind::OverlordBow)
			{
				if (!IsSeatAlive(DefSeat)) { FinalizeNow(Item.Record, false); continue; }
				int32 HorseId = Zones.GetEquipmentCardInSlot(DefSeat, EHeroKillEquipmentSlot::DefensiveHorse);
				if (HorseId == FHeroKillEntityCard::InvalidEntityCardId) HorseId = Zones.GetEquipmentCardInSlot(DefSeat, EHeroKillEquipmentSlot::OffensiveHorse);
				if (CommitDiscardEquip(SrcSeat, DefSeat, HorseId, TEXT("OverlordBowDropHorse"), Item.Record))
				{
					return Outcome != EHKBattleOutcome::Faulted;
				}
			}
			else if (Item.HookKind == EHKProbHookKind::DamageRevenge)
			{
				if (!IsSeatAlive(DefSeat) || SrcSeat == INDEX_NONE || !IsSeatAlive(SrcSeat)) { FinalizeNow(Item.Record, false); continue; }
				if (Item.Record.bNatural && !Item.Record.bEffectFinalized)
				{
					if (FDamageContext* Ref = Pools.Damage.Find(PoolIdx, PoolGen))
					{
						Ref->PendingDeferredProbKeys.Add(Item.Record.JudgmentKey);
						Ref->PendingDeferredProbTargets.Add(INDEX_NONE);
					}
				}
				FHKDamageInput RevDmg;
				RevDmg.SourceSeat = DefSeat; RevDmg.TargetSeat = SrcSeat;
				RevDmg.Category = EHKDamageCategory::IndependentSkill; RevDmg.BaseAmount = 1; RevDmg.ParentEventId = DamageEventId;
				uint64 RevEv = 0ULL; FString RevErr;
				if (BeginDamageInternal(RevDmg, true, RevEv, RevErr))
				{
					bOutPushedChild = true;
					return true;
				}
				if (FDamageContext* Ref = Pools.Damage.Find(PoolIdx, PoolGen))
				{
					Ref->PendingDeferredProbKeys.Reset();
					Ref->PendingDeferredProbTargets.Reset();
				}
				FinalizeNow(Item.Record, false);
			}
			else if (Item.HookKind == EHKProbHookKind::DamageDisarm)
			{
				if (!IsSeatAlive(DefSeat) || SrcSeat == INDEX_NONE || !IsSeatAlive(SrcSeat)) { FinalizeNow(Item.Record, false); continue; }
				const TArray<int32> SrcEquips = Zones.GetAllEquipmentCards(SrcSeat);
				const int32 DropId = (SrcEquips.Num() > 0) ? SrcEquips[0] : FHeroKillEntityCard::InvalidEntityCardId;
				if (CommitDiscardEquip(DefSeat, SrcSeat, DropId, TEXT("DamageDisarmDrop"), Item.Record))
				{
					return Outcome != EHKBattleOutcome::Faulted;
				}
			}
			Ctx = Pools.Damage.Find(PoolIdx, PoolGen);
		}
		if (!Ctx) return true;
		AdvanceStage();
	}

	Ctx->bPostDamageProbEvaluated = true;
	return true;
}

bool FHKBattleFlowKernel::EvaluateCombatGroupTrickProb(FTrickContext& Ctx, uint64 TrickEventId)
{
	if (Ctx.Input.Kind != EHKTrickKind::GroupSavage && Ctx.Input.Kind != EHKTrickKind::GroupArrows)
	{
		return true;
	}
	TArray<FHKProbSourceSpec> AllGroupSources;
	CollectActiveProbSourcesForHooks({ EHKProbHookKind::GroupCardTrigger }, Ctx.Input.ActorSeat, INDEX_NONE, AllGroupSources);
	// 按具体群攻牌种严格匹配（狼烟匹配 CARD_BEACON_FIRE，万箭匹配 CARD_ARROW_BARRAGE；空字符串保持兼容通配）。
	TArray<FHKProbSourceSpec> BatchSources;
	for (const FHKProbSourceSpec& Src : AllGroupSources)
	{
		if (Src.RequiredEffectiveCardId.IsEmpty()
			|| Src.RequiredEffectiveCardId.Equals(Ctx.ResolvedEffectiveCardId, ESearchCase::CaseSensitive))
		{
			BatchSources.Add(Src);
		}
	}
	if (BatchSources.IsEmpty())
	{
		return true;
	}

	FHKProbOpportunityContext ProbCtx;
	ProbCtx.OpportunityKey = FString::Printf(TEXT("GroupTrick:%llu:%s"), TrickEventId, *Ctx.ResolvedEffectiveCardId);
	ProbCtx.UnitId = TrickEventId;
	ProbCtx.AttackerSeat = Ctx.Input.ActorSeat;
	ProbCtx.bIsStrikeDamage = false;

	TArray<FHKProbJudgmentRecord> NewRecs;
	if (!EvaluateCombatProbBatchWithQuota(BatchSources, ProbCtx, TEXT("GroupTrickProb"), NewRecs))
	{
		return false;
	}
	for (const FHKProbJudgmentRecord& Rec : NewRecs)
	{
		if (Rec.bSuccess)
		{
			// 群攻按张判定成功锁定本张群攻威力加一（仍可由单张杀或闪防御，抵消不退回）。
			++Ctx.DerivedAmount;
			ExecutionLog.Add(FString::Printf(TEXT("GroupTrickEmpowered:Event=%llu:Card=%s:Amt=%d"),
				TrickEventId, *Ctx.ResolvedEffectiveCardId, Ctx.DerivedAmount));
		}
	}
	return true;
}

bool FHKBattleFlowKernel::ExecuteNextAppendedSubEffectInBattle(
	const FHKSealEffectiveSnapshot& Snap,
	int32& InOutCursor,
	int32 ActorSeat,
	int32 TargetSeat,
	uint64 ParentEventId,
	bool& bOutPushedChild,
	FString& OutStopReason,
	EHKFlowFrameKind OwnerKind,
	int32 OwnerPoolIdx,
	uint32 OwnerPoolGen)
{
	bOutPushedChild = false;
	OutStopReason.Reset();
	if (InOutCursor == 0)
	{
		LastSummary.LastAppendedEffectsExecuted.Reset();
		LastSummary.LastAppendedEffectsStopReason.Reset();
	}

	while (InOutCursor < Snap.OrderedAppendedEffectIds.Num())
	{
		if (TargetSeat != INDEX_NONE && !IsSeatAlive(TargetSeat))
		{
			OutStopReason = TEXT("目标已阵亡，中止剩余追加子效果");
			LastSummary.LastAppendedEffectsStopReason = OutStopReason;
			InOutCursor = Snap.OrderedAppendedEffectIds.Num();
			return false;
		}
		if (!IsSeatAlive(ActorSeat))
		{
			OutStopReason = TEXT("发动者已阵亡，中止剩余追加子效果");
			LastSummary.LastAppendedEffectsStopReason = OutStopReason;
			InOutCursor = Snap.OrderedAppendedEffectIds.Num();
			return false;
		}
		FString BudgetErr;
		if (Budget.UsedCount + Budget.ReservedCount + 1 > Budget.MaxBudget)
		{
			OutStopReason = TEXT("事件预算耗尽，中止剩余追加子效果");
			LastSummary.LastAppendedEffectsStopReason = OutStopReason;
			InOutCursor = Snap.OrderedAppendedEffectIds.Num();
			return false;
		}
		if (!TryReserveAndConsumeBudget(1, TEXT("AppendedSubEffect"), BudgetErr))
		{
			OutStopReason = TEXT("事件预算耗尽，中止剩余追加子效果");
			LastSummary.LastAppendedEffectsStopReason = OutStopReason;
			InOutCursor = Snap.OrderedAppendedEffectIds.Num();
			return false;
		}

		const FString EffectId = Snap.OrderedAppendedEffectIds[InOutCursor++];
		LastSummary.LastAppendedEffectsExecuted.Add(EffectId);
		ExecutionLog.Add(FString::Printf(TEXT("AppendedSubEffect:%s:Actor=%d:Target=%d"), *EffectId, ActorSeat, TargetSeat));

		if (EffectId == TEXT("APPEND_DRAW_1") || EffectId == TEXT("APPEND_DRAW"))
		{
			FHKPendingDrawRequest* DrawSlot = &RootCont.PendingDraw;
			if (OwnerKind == EHKFlowFrameKind::StrikeAttack)
			{
				FStrikeContext* SCtx = Pools.Strike.Find(OwnerPoolIdx, OwnerPoolGen);
				if (!SCtx)
				{
					SealFault(EHKFaultCode::InvalidFrameState, TEXT("AppendedDraw"), TEXT("追加摸牌时攻击帧池槽已失效"));
					return false;
				}
				DrawSlot = &SCtx->PendingDraw;
			}
			FHKDrawWriteInput DIn;
			DIn.ParentEventId = ParentEventId;
			DIn.ActorSeat = ActorSeat; DIn.BeneficiarySeat = ActorSeat; DIn.TurnOwnerSeat = TurnOwnerSeat;
			DIn.RequestedCount = 1; DIn.Reason = EHKCardMoveReason::ExtraDraw; DIn.ReasonTag = EffectId;
			FString Err;
			const int32 DepthBefore = FrameStack.Num();
			if (!BeginSuspendableDraw(*DrawSlot, MoveTemp(DIn), true, ParentEventId, OwnerKind, OwnerPoolIdx, OwnerPoolGen, Err, false) || Outcome == EHKBattleOutcome::Faulted)
			{
				if (Outcome == EHKBattleOutcome::Faulted)
				{
					OutStopReason = Diagnostic.Reason;
					LastSummary.LastAppendedEffectsStopReason = OutStopReason;
					InOutCursor = Snap.OrderedAppendedEffectIds.Num();
				}
				return false;
			}
			if (FrameStack.Num() > DepthBefore)
			{
				bOutPushedChild = true;
				return true;
			}
			FHKPendingDrawRequest* LiveSlot = &RootCont.PendingDraw;
			if (OwnerKind == EHKFlowFrameKind::StrikeAttack)
			{
				FStrikeContext* SCtx = Pools.Strike.Find(OwnerPoolIdx, OwnerPoolGen);
				LiveSlot = SCtx ? &SCtx->PendingDraw : nullptr;
			}
			if (LiveSlot && LiveSlot->bActive)
			{
				bOutPushedChild = true;
				return true;
			}
			if (LiveSlot && LiveSlot->bHasReceipt)
			{
				LiveSlot->Reset();
			}
		}
		else if (EffectId == TEXT("APPEND_DAMAGE_1") || EffectId == TEXT("APPEND_DAMAGE"))
		{
			if (TargetSeat != INDEX_NONE && IsSeatAlive(TargetSeat))
			{
				FHKDamageInput Dmg;
				Dmg.SourceSeat = ActorSeat; Dmg.TargetSeat = TargetSeat;
				Dmg.Category = EHKDamageCategory::IndependentSkill;
				Dmg.BaseAmount = 1; Dmg.ParentEventId = ParentEventId;
				uint64 DmgEv = 0ULL; FString Err;
				if (BeginDamageInternal(Dmg, true, DmgEv, Err))
				{
					bOutPushedChild = true;
					return true;
				}
			}
		}
		else if (EffectId == TEXT("APPEND_DISCARD_1") || EffectId == TEXT("APPEND_DISCARD"))
		{
			if (TargetSeat != INDEX_NONE && IsSeatAlive(TargetSeat))
			{
				const int32 TotalTargetCards = Zones.GetHandCards(TargetSeat).Num()
					+ Zones.GetAllEquipmentCards(TargetSeat).Num()
					+ Zones.GetJudgmentCards(TargetSeat).Num();
				if (TotalTargetCards > 0)
				{
					int32 SDIdx = INDEX_NONE; uint32 SDGen = 0U;
					FSeqDiscardContext& SD = Pools.SeqDiscard.Acquire(SDIdx, SDGen);
					SD.ActorSeat = ActorSeat; SD.TargetSeat = TargetSeat; SD.MaxCount = 1; SD.bStealToActor = false;
					uint64 SDEv = 0ULL; FString Err;
					if (PushFrame(EHKFlowFrameKind::SequentialDiscard, ParentEventId, SDIdx, SDGen, true, SDEv, Err))
					{
						bOutPushedChild = true;
						return true;
					}
				}
			}
		}
		else if (EffectId == TEXT("APPEND_HEAL_1") || EffectId == TEXT("APPEND_HEAL"))
		{
			if (Players[ActorSeat].CurrentHp < Players[ActorSeat].MaxHp)
			{
				int32 Actual = 0; FString Err;
				const int32 DepthBefore = FrameStack.Num();
				ExecuteRecoverHpInCurrentRoot(ActorSeat, 1, EffectId, ParentEventId, Actual, Err);
				if (FrameStack.Num() > DepthBefore)
				{
					bOutPushedChild = true;
					return true;
				}
			}
		}
	}
	return true;
}

bool FHKBattleFlowKernel::HandleStrikeAppendedSubEffectStep(
	int32 FrameIdx,
	int32 PoolIdx,
	uint32 PoolGen,
	uint64 FrameEventId,
	bool bStartOrContinue,
	bool& bOutPushedChild,
	bool& bOutFinishedTarget)
{
	bOutPushedChild = false;
	bOutFinishedTarget = false;
	FStrikeContext* Ctx = Pools.Strike.Find(PoolIdx, PoolGen);
	if (!Ctx)
	{
		SealFault(EHKFaultCode::InvalidFrameState, TEXT("HandleStrikeAppendedSubEffectStep"), TEXT("攻击帧池槽已失效"));
		return false;
	}
	if (Ctx->PendingDraw.bActive)
	{
		FString DrawErr;
		if (!ContinueSuspendableDraw(Ctx->PendingDraw, false, DrawErr))
		{
			return false;
		}
		if (Outcome == EHKBattleOutcome::Faulted) return false;
		if (Outcome != EHKBattleOutcome::InProgress) return true;
		if (HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			bOutPushedChild = true;
			return true;
		}
		Ctx = Pools.Strike.Find(PoolIdx, PoolGen);
		if (!Ctx) return false;
	}
	if (Ctx->PendingDraw.bHasReceipt)
	{
		Ctx->PendingDraw.Reset();
	}
	const int32 TotalCount = Ctx->ConfirmedSealSnapshot.OrderedAppendedEffectIds.Num();
	if ((bStartOrContinue && TotalCount > 0) || Ctx->AppendedEffectCursor < TotalCount)
	{
		const FHKSealEffectiveSnapshot SnapCopy = Ctx->ConfirmedSealSnapshot;
		const int32 AttSeatVal = Ctx->Input.AttackerSeat;
		const int32 TgtSeatVal = Ctx->Targets[Ctx->CurrentTargetIdx].CurrentTargetSeat;
		FString StopReason;
		ExecuteNextAppendedSubEffectInBattle(SnapCopy, Ctx->AppendedEffectCursor, AttSeatVal, TgtSeatVal, FrameEventId, bOutPushedChild, StopReason, EHKFlowFrameKind::StrikeAttack, PoolIdx, PoolGen);
		if (Outcome == EHKBattleOutcome::Faulted) return false;
		if (Outcome != EHKBattleOutcome::InProgress) return true;
		if (bOutPushedChild || HasPushedChildAbove(FrameIdx, FrameEventId))
		{
			bOutPushedChild = true;
			return true;
		}
		Ctx = Pools.Strike.Find(PoolIdx, PoolGen);
		if (!Ctx) return false;
	}
	bOutFinishedTarget = true;
	return true;
}
