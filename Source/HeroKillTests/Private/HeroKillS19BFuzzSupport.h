// 版权与工程归属：HeroKill
// 职责：为 Step 19B 模糊测试与隔离双核差分探针提供共用的原 PCG 驱动辅助、完整观察量快照映射（含全层非顶层帧）、装备一致性校验与统一演示牌出牌入口。
// 依赖：CoreMinimal、HeroKillGameDataLoader、HeroKillLoadoutParityFixture、HKBattleFlowKernel、HeroKillPcg32。
// 生命周期边界：仅在 WITH_DEV_AUTOMATION_TESTS 测试模块内部使用，绝不进入发布包。

#pragma once

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Probability/HeroKillPcg32.h"
#include "StaticData/HeroKillGameDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS19BFuzzKernelInternal
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** 四分列单局结果类别。 */
	enum class EFuzzOutcomeCategory : uint8
	{
		NormalOutcome = 0,
		TruncatedByStepCap,
		BudgetExceeded,
		DeadlockOrFault
	};

	static const TCHAR* OutcomeCategoryName(EFuzzOutcomeCategory Cat)
	{
		switch (Cat)
		{
		case EFuzzOutcomeCategory::NormalOutcome: return TEXT("NormalOutcome");
		case EFuzzOutcomeCategory::TruncatedByStepCap: return TEXT("TruncatedByStepCap");
		case EFuzzOutcomeCategory::BudgetExceeded: return TEXT("BudgetExceeded");
		default: return TEXT("DeadlockOrFault");
		}
	}

	/** 30 局累计探针覆盖统计（驱动抽数与局内三流分开记录）。 */
	struct FFuzzProbeCounters
	{
		int32 LegalProgressCount = 0;
		int32 StaleSeqProbeCount = 0;
		int32 WrongSeatProbeCount = 0;
		int32 WrongEndPlayCount = 0;
		int32 PlayDuringPendingProbeCount = 0;
		int32 PostOutcomeProbeCount = 0;
		int32 NestedNonTopVerifiedCount = 0;
		uint64 DriverDraws = 0ULL;
	};

	/** 单局压测结果摘要。 */
	struct FFuzzMatchSummary
	{
		EFuzzOutcomeCategory Category = EFuzzOutcomeCategory::DeadlockOrFault;
		EHKBattleOutcome FinalOutcome = EHKBattleOutcome::InProgress;
		int32 StepsExecuted = 0;
		int32 Deaths = 0;
		int32 Skips = 0;
		int32 MultiTargets = 0;
		int32 NestedHits = 0;
		int32 EmptyHands = 0;
		int32 Judgments = 0;
		int32 Recoveries = 0;
		int32 Equipped = 0;
		int32 Removed = 0;
		uint64 DriverDraws = 0ULL;
		uint64 ShuffleDraws = 0ULL;
		uint64 SkillDraws = 0ULL;
		uint64 AiDraws = 0ULL;
		TArray<FString> ActionLog;
		FString FinalSnapshot;
		FString FailureDetail;
	};

	/** 使用无偏拒绝采样抽取 [0, Bound) 内的均匀整数，保持与旧核一致的驱动随机流消耗。 */
	static uint32 DrawUniform(FHeroKillPcg32& Rng, uint32 Bound)
	{
		uint32 Val = 0U;
		Rng.TryNextUniform(static_cast<uint64>(Bound), Val);
		return Val;
	}

	/**
	 * 采集 FHKBattleFlowKernel 完整只读不变量快照（对齐原例 21ded6f L110～165 全部观察量）。
	 * 原观察量映射与已废弃旧字段说明：
	 * - SeatHp / bAlive / CompletedTurnCount / PerTurnCounter -> FindPlayer(s) 直接对应；
	 * - SeatStatuses（原 Player.OngoingStatuses）-> ActiveTurnStatuses（统一回合状态数组）；
	 * - ActiveSeat / Phase / Outcome / RoundCount / CompletedRounds -> GetTurnOwnerSeat / GetPhase / GetOutcome / GetRoundNumber / GetCompletedRounds；
	 * - bInternalFaulted（原独立布尔）-> 合并入 Outcome == EHKBattleOutcome::Faulted，并附 Diagnostic.Code/Reason；
	 * - OperationEventCount（原独立根计数，已废弃）-> 改由 PublishedFacts.Num()、NextEventId 与 Budget.(ActiveRootEventId, UsedCount) 联合观测；
	 * - bOperationActive -> FrameStackDepth > 0 || HasOpenRequest() || TestOnly_HasPendingContinuations()；
	 * - PostDamageCount（原 GetPostDamageDispatchCount，已废弃）-> CountFactsByMoment(H07/H08/H09)；
	 * - DeathAssignCount（原 GetDeathOutcomeAssignmentCount，已废弃）-> CountFactsByMoment(G08) 与 L09；
	 * - bDying（原 IsDying，已废弃）-> FrameStack 中是否存在 DyingRescue 帧或 OpenFlowRequestKind == DyingRescue；
	 * - bSkipPlay（原全局单布尔 ShouldSkipPlayThisTurn，已废弃）-> 按席 IsPhaseScheduledToSkip(Seat, Play) / IsFullTurnScheduledToSkip(Seat)；
	 * - InputHistoryCount（原全局 InputHistory.Num()）-> 当前根作用域 Diagnostic.InputSequence.Num() 配合单调序号与 ExecutionLog.Num()；
	 * - EventFrames（原 EventId:Parent:ResumeCursor:bSuspended）-> TestOnly_GetFrameStackSnapshot() 全层 12 类帧业务游标/已付/等待/子结果/监听队列；
	 * - OpenAllowedActions/OpenTargetSeat（原字符串数组与单席字段，已废弃）-> 强类型 OpenFlowRequestKind + bCanDecline + Options 列表；
	 * - 全牌区序列、实体位置及 Shuffle/Skill/AI 三随机流消费步数全部完整保留。
	 */
	static FString SnapshotKernel(const FHKBattleFlowKernel& K, int32 SeatCount)
	{
		const auto& Zones = K.GetZones();
		const auto& Req = K.GetOpenRequest();
		const auto& Budget = K.GetBudget();
		const TArray<EHKFlowFrameKind> StackKinds = K.TestOnly_GetFrameStackKinds();
		const bool bDying = StackKinds.Contains(EHKFlowFrameKind::DyingRescue)
			|| (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue);
		const bool bOpActive = !StackKinds.IsEmpty() || K.HasOpenRequest() || K.TestOnly_HasPendingContinuations();
		const int32 PostDmg = K.CountFactsByMoment(EHKAtomicMoment::H07)
			+ K.CountFactsByMoment(EHKAtomicMoment::H08)
			+ K.CountFactsByMoment(EHKAtomicMoment::H09);
		const int32 DeathAssign = K.CountFactsByMoment(EHKAtomicMoment::G08);
		const int32 DeathConfirm = K.CountFactsByMoment(EHKAtomicMoment::L09);

		FString S = FString::Printf(
			TEXT("O=%d;Fault=%d/%d;R=%d/%d;T=%d;P=%d;A=%d;Op=%d;Dying=%d;PostDmg=%d;DeathA=%d/%d;Inp=%d;Seq=%llu;Draw=%d;Disc=%d;F=%d;Rng=(%llu,%llu,%llu);Req=%d/%llu/%d;"),
			static_cast<int32>(K.GetOutcome()),
			K.GetOutcome() == EHKBattleOutcome::Faulted ? 1 : 0,
			static_cast<int32>(K.GetDiagnostic().Code),
			K.GetRoundNumber(), K.GetCompletedRounds(), K.GetTurnNumber(),
			static_cast<int32>(K.GetPhase()), K.GetTurnOwnerSeat(),
			bOpActive ? 1 : 0, bDying ? 1 : 0, PostDmg, DeathAssign, DeathConfirm,
			K.GetDiagnostic().InputSequence.Num(),
			Zones.GetLastMoveSeq(),
			Zones.GetDrawPile().Num(), Zones.GetDiscardPile().Num(),
			K.GetPublishedFacts().Num(),
			K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle),
			K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill),
			K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI),
			K.HasOpenRequest() ? 1 : 0, Req.RequestSeq, Req.ResponderSeat);

		for (int32 i = 0; i < SeatCount; ++i)
		{
			if (const FHeroKillPlayerState* P = K.FindPlayer(i))
			{
				S += FString::Printf(TEXT("[%d:%d/%d:%d:"), i, P->CurrentHp, P->MaxHp, P->bAlive ? 1 : 0);
				for (int32 CId : Zones.GetHandCards(i)) { S += FString::Printf(TEXT("%d,"), CId); }
				S += TEXT("]");
			}
		}
		S += FString::Printf(TEXT("B=%llu:%d:%d;R=%llu:%llu:%d:%d:%d:%s;N=%d:%d:%d:%d;"),
			Budget.ActiveRootEventId, Budget.UsedCount, Budget.ReservedCount, Req.BattleId, Req.SourceEventId,
			static_cast<int32>(Req.SourceFrameKind), static_cast<int32>(K.GetOpenFlowRequestKind()), Req.bCanDecline ? 1 : 0, *Req.PromptKey,
			K.GetStrikesUsedThisTurn(), K.GetActiveContextSlotCount(), K.GetProbabilityRuntime().GetRecords().Num(), K.GetExecutionLog().Num());
		for (uint64 Id : K.TestOnly_GetNextIds()) S += FString::Printf(TEXT("%llu,"), Id);
		for (const auto& Opt : Req.Options)
		{
			S += FString::Printf(TEXT("O%llu:%d:%d:%d:%s:%s;"), Opt.OpaqueToken, static_cast<int32>(Opt.Zone),
				Opt.bPublicCard ? 1 : 0, Opt.PublicEntityCardId, *Opt.PublicLabel, *Opt.OptionKey);
		}
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			S += FString::Printf(TEXT("I%llu:%u:%d:%d:%d:%d:%d;"), Inst.SourceInstanceId, Inst.SourceGeneration,
				Inst.bActive ? 1 : 0, Inst.bOwnerAlive ? 1 : 0, Inst.UsedThisTurn, Inst.UsedThisMatch, Inst.DisableTokens.Num());
		}
		auto AppendZone = [&](const TArray<int32>& Ids)
		{
			S += TEXT("|");
			for (int32 Id : Ids) S += FString::Printf(TEXT("%d,"), Id);
		};
		AppendZone(Zones.GetDrawPile());
		AppendZone(Zones.GetDiscardPile());
		AppendZone(Zones.GetSettlementPile());
		AppendZone(Zones.GetRemovedPile());
		for (int32 Seat = 0; Seat < SeatCount; ++Seat)
		{
			AppendZone(Zones.GetJudgmentCards(Seat));
			AppendZone(Zones.GetAllEquipmentCards(Seat));
			const auto* P = K.FindPlayer(Seat);
			S += FString::Printf(TEXT("P%d:%d:%d:%d:%d:%d;"), Seat, P->CompletedTurnCount, P->bSkipFullTurn ? 1 : 0,
				P->PerTurnCounter, K.IsPhaseScheduledToSkip(Seat, EHeroKillTurnPhase::Play) ? 1 : 0,
				K.IsFullTurnScheduledToSkip(Seat) ? 1 : 0);
		}
		for (const auto& Pair : Zones.GetAllEntityCards())
		{
			const auto& Loc = Pair.Value.Location;
			S += FString::Printf(TEXT("C%d:%d:%d:%d;"), Pair.Key, static_cast<int32>(Loc.Zone), Loc.OwnerSeat, static_cast<int32>(Loc.EquipmentSlot));
		}
		S += FString::Printf(TEXT("Progress=%llu;"), K.TestOnly_GetTopProgress());
		for (const auto& Status : K.GetActiveTurnStatuses())
		{
			S += FString::Printf(TEXT("Status=%s:%d:%d:%d:%d:%d;"), *Status.StatusId, Status.OwnerSeat,
				Status.AnchorSeat, Status.bClearAtTurnEnd ? 1 : 0, Status.bExpireOnAnchorTurnArrive ? 1 : 0, Status.bPersistAcrossTurns ? 1 : 0);
		}
		S += K.TestOnly_GetFrameStackSnapshot();
		return S;
	}

	/** 校验装备实体槽位归属、攻击范围与存活环有效距离派生一致性。 */
	static bool CheckEquipment(const FHKBattleFlowKernel& K, const FHKBattleFlowStartConfig& Config, FString& Error)
	{
		const auto& Zones = K.GetZones();
		const auto& Rules = Config.EquipRulesByCardId;
		TArray<FHeroKillPlayerState> Players;
		TArray<int32> Live;
		for (int32 Seat = 0; Seat < Config.Seats.Num(); ++Seat)
		{
			Players.Add(*K.FindPlayer(Seat));
			if (Players.Last().bAlive) Live.Add(Seat);
		}
		const TSet<int32> Excluded;
		for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
		{
			int32 Range = 1, Off = 0;
			for (int32 Id : Zones.GetAllEquipmentCards(Seat))
			{
				const auto* Card = Zones.FindEntityCard(Id);
				const auto* Rule = Card ? Rules.Find(Card->CardId) : nullptr;
				if (!Rule || !Rule->bIsEquipment || Rule->Slot != Card->Location.EquipmentSlot
					|| Zones.GetEquipmentCardInSlot(Seat, Rule->Slot) != Id)
				{
					Error = TEXT("装备实体与槽位定义不一致");
					return false;
				}
				if (Rule->Slot == EHeroKillEquipmentSlot::Weapon) Range = Rule->AttackRange;
				if (Rule->Slot == EHeroKillEquipmentSlot::OffensiveHorse) Off = Rule->OffensiveDistanceDelta;
			}
			int32 ActualRange = 0, Remaining = 0;
			bool bUnlimited = false;
			FHKPrecheckService::QueryAttackRangeAndStrikeQuota(Zones, Rules, Seat, Excluded, 1,
				K.GetStrikesUsedThisTurn(), ActualRange, bUnlimited, Remaining);
			if (ActualRange != Range) { Error = TEXT("武器射程与槽位不一致"); return false; }
			for (int32 Target : Live)
			{
				if (!Players[Seat].bAlive || Seat == Target) continue;
				const int32 Gap = FMath::Abs(Live.IndexOfByKey(Seat) - Live.IndexOfByKey(Target));
				const int32 Base = FMath::Min(Gap, Live.Num() - Gap);
				const int32 Horse = Zones.GetEquipmentCardInSlot(Target, EHeroKillEquipmentSlot::DefensiveHorse);
				const auto* Card = Zones.FindEntityCard(Horse);
				const int32 Def = Card ? Rules.FindChecked(Card->CardId).DefensiveDistanceDelta : 0;
				if (FHKPrecheckService::ComputeBaseAliveRingDistance(Players, Seat, Target) != Base
					|| FHKPrecheckService::ComputeEffectiveDistance(Players, Zones, Rules, Seat, Target, Excluded) != FMath::Max(1, Base + Off + Def))
				{
					Error = TEXT("存活环基础距离或坐骑修正不一致");
					return false;
				}
			}
		}
		return true;
	}

	/** 构造原双席演示配置或多席监听压测配置。 */
	static FHKBattleFlowStartConfig MakeFuzzConfig(
		const FHeroKillGameDataSnapshot& Snapshot,
		const FHeroKillDeckDefinition& DemoDeck,
		uint64 MatchSeed,
		int32 SeatCount,
		int32 MaxRounds,
		bool bOriginal,
		uint64 BattleId)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = 19900ULL + (MatchSeed & 0xFFFFULL);
		Cfg.BattleSeed = MatchSeed;
		Cfg.ContentVersion = Snapshot.ContentVersion;
		Cfg.FirstActiveSeat = static_cast<int32>(MatchSeed % static_cast<uint64>(SeatCount));
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.MaxRounds = MaxRounds;
		Cfg.MaxRootBudget = 256;
		Cfg.bStartInPlayPhase = false;
		Cfg.Deck = DemoDeck;
		for (const auto& Pair : Snapshot.CardsById)
		{
			for (const auto& Effect : Pair.Value.Effects)
			{
				const auto* Range = Effect.Params.Find(TEXT("AttackRange"));
				const auto* Delta = Effect.Params.Find(TEXT("DistanceDelta"));
				if (!Range && !Delta) continue;
				auto& Rule = Cfg.EquipRulesByCardId.FindOrAdd(Pair.Key);
				Rule.CardId = Pair.Key;
				Rule.bIsEquipment = true;
				if (Range) Range->TryGetInt(Rule.AttackRange);
				if (Delta)
				{
					Rule.Slot = EHeroKillEquipmentSlot::OffensiveHorse;
					Delta->TryGetInt(Rule.OffensiveDistanceDelta);
				}
			}
		}
		FHKCardEffectParamOverride PeachDef;
		PeachDef.bEnabled = true;
		PeachDef.Heal = 1;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH"), PeachDef);

		if (bOriginal)
		{
			Cfg.BattleId = BattleId;
			Cfg.FirstActiveSeat = 0;
			Cfg.Deck.bShuffle = true;
			Cfg.OpeningCardsPerSeat = Snapshot.InitialHandSize;
			Cfg.BaseDrawPerTurn = Snapshot.DrawPerTurn;
			Cfg.MaxRootBudget = Snapshot.EventStackBudget;
			Cfg.LoadoutCatalog.CardsById = Snapshot.CardsById;
			Cfg.LoadoutCatalog.SkillsById = Snapshot.SkillsById;
			TArray<FHeroKillHeroDefinition> Heroes;
			Snapshot.HeroesById.GenerateValueArray(Heroes);
			Heroes.Sort([](const auto& A, const auto& B) { return A.HeroId < B.HeroId; });
			for (int32 Seat = 0; Seat < 2; ++Seat)
			{
				const auto& Hero = Heroes[Seat];
				Cfg.SeatLoadouts.FindOrAdd(Seat).Hero = Hero;
				auto& Player = Cfg.Seats.AddDefaulted_GetRef();
				Player.Seat = Seat;
				Player.bIsHuman = Seat == 0;
				Player.Faction = Seat == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
				Player.MaxHp = Hero.MaxHp;
				Player.InitialHp = Hero.InitialHp;
			}
			return Cfg;
		}
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s % 2 == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = (MaxRounds <= 12) ? 2 : 3;
			Seat.InitialHp = Seat.MaxHp;
			Cfg.Seats.Add(Seat);

			FHKSeatCombatProfile& Prof = Cfg.SeatProfiles.FindOrAdd(s);
			Prof.bStrikeIgnoreDistance = true;
			Prof.MaxStrikeTargets = (s == 0 && SeatCount >= 3) ? 2 : 1;
		}

		// 空手摸 1（M07）+ 伤后可选嵌套摸 1（H09），覆盖嵌套与空手链
		FHKFlowListenerSpec EmptyDraw;
		EmptyDraw.Registration.Category = EHKSourceCategory::Innate;
		EmptyDraw.Registration.OwnerSeat = 0;
		EmptyDraw.Registration.SkillId = TEXT("SK_FUZZ_EMPTY");
		EmptyDraw.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
		EmptyDraw.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		EmptyDraw.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		EmptyDraw.Registration.ListenMoment = EHKAtomicMoment::M07;
		EmptyDraw.Registration.bMandatory = true;
		EmptyDraw.Registration.LimitPerTurn = 1;
		EmptyDraw.Action = EHKFlowListenerAction::DrawCards;
		EmptyDraw.IntParam = 1;
		Cfg.Listeners.Add(EmptyDraw);

		FHKFlowListenerSpec HitDraw;
		HitDraw.Registration.Category = EHKSourceCategory::Innate;
		HitDraw.Registration.OwnerSeat = 1;
		HitDraw.Registration.SkillId = TEXT("SK_FUZZ_HIT");
		HitDraw.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
		HitDraw.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		HitDraw.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		HitDraw.Registration.ListenMoment = EHKAtomicMoment::H09;
		HitDraw.Registration.bMandatory = false;
		HitDraw.bAskConfirm = true;
		HitDraw.Registration.LimitPerTurn = 1;
		HitDraw.Action = EHKFlowListenerAction::DrawCards;
		HitDraw.IntParam = 1;
		Cfg.Listeners.Add(HitDraw);
		return Cfg;
	}

	/** 从行动方手牌查找首张在出牌阶段本可主动打出的牌（对齐 21ded6f TryPickActivePlayableCard，不耗驱动 RNG）。 */
	static bool TryPickActivePlayableCard(
		const FHKBattleFlowKernel& K,
		const FHeroKillGameDataSnapshot& Snapshot,
		int32 ActiveSeat,
		int32& OutCardId,
		FString& OutCardKey,
		int32& OutTargetSeat)
	{
		OutCardId = 0;
		OutCardKey.Reset();
		OutTargetSeat = INDEX_NONE;
		if (ActiveSeat != 0 && ActiveSeat != 1) return false;
		const int32 Opponent = 1 - ActiveSeat;
		for (int32 CardId : K.GetZones().GetHandCards(ActiveSeat))
		{
			const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CardId);
			const FHeroKillCardDefinition* Def = C ? Snapshot.CardsById.Find(C->CardId) : nullptr;
			if (!Def || !Def->bEnabled) continue;
			if (Def->Timing != TEXT("PlayPhase") && Def->Timing != TEXT("PlayPhaseOrDying")) continue;
			OutCardId = CardId;
			OutCardKey = Def->CardId;
			if (Def->MinTargets == 1)
			{
				OutTargetSeat = (Def->CardId == TEXT("CARD_DEMO_PEACH")) ? ActiveSeat : Opponent;
			}
			return true;
		}
		return false;
	}

	/** 经 FHKBattleFlowKernel 统一合法入口尝试打出单张演示牌（覆盖全部 10 种演示牌，不含闪）。 */
	static bool TryPlayDemoCard(
		FHKBattleFlowKernel& K,
		const FHeroKillCardDefinition& Def,
		int32 Seat,
		int32 CardId,
		int32 Opponent,
		int32& OutTargetSeat,
		FString& OutError)
	{
		OutTargetSeat = INDEX_NONE;
		uint64 Ev = 0ULL;
		if (Def.Category == EHeroKillCardCategory::Equipment)
		{
			return K.TryPlayEquipment(Seat, CardId, OutError);
		}
		if (Def.CardId == TEXT("CARD_DEMO_STRIKE"))
		{
			OutTargetSeat = Opponent;
			FHKStrikeActionInput In;
			In.AttackerSeat = Seat;
			In.BackingCardIds = { CardId };
			In.EffectiveCardId = Def.CardId;
			In.TargetSeats = { Opponent };
			return K.TryBeginStrike(In, Ev, OutError);
		}
		if (Def.CardId == TEXT("CARD_DEMO_PEACH"))
		{
			OutTargetSeat = Seat;
			return K.TryPlayPeachCard(Seat, CardId, { Seat }, OutError);
		}
		if (Def.CardId == TEXT("CARD_DEMO_DRAW_TWO"))
		{
			FHKTrickActionInput Trick;
			Trick.ActorSeat = Seat;
			Trick.Kind = EHKTrickKind::NormalDraw;
			Trick.EffectiveCardId = Def.CardId;
			Trick.BackingCardIds = { CardId };
			Trick.TargetSeats = { Seat };
			Trick.Amount = 2;
			return K.TryBeginTrick(Trick, Ev, OutError);
		}
		if (Def.CardId == TEXT("CARD_DEMO_DISCARD_ONE") || Def.CardId == TEXT("CARD_DEMO_STEAL_ONE"))
		{
			OutTargetSeat = Opponent;
			FHKTrickActionInput Trick;
			Trick.ActorSeat = Seat;
			Trick.Kind = EHKTrickKind::NormalDiscardOrSteal;
			Trick.EffectiveCardId = Def.CardId;
			Trick.BackingCardIds = { CardId };
			Trick.TargetSeats = { Opponent };
			return K.TryBeginTrick(Trick, Ev, OutError);
		}
		if (Def.CardId == TEXT("CARD_DEMO_JUDGMENT_DRAW"))
		{
			OutTargetSeat = Seat;
			return K.TryPlayJudgmentDrawCard(Seat, CardId, { Seat }, Ev, OutError);
		}
		if (Def.CardId == TEXT("CARD_DEMO_DELAY_SKIP"))
		{
			OutTargetSeat = Opponent;
			return K.TryPlaceDelayedTrick(Seat, Opponent, CardId, Def.CardId, false, OutError);
		}
		OutError = TEXT("当前牌无法主动打出");
		return false;
	}

	/** 严格按 21ded6f BuildLegalResponse 的 PCG 消耗顺序构造新核合法应答。 */
	static FHKFlowDecisionSubmission BuildOriginalLegalResponse(
		const FHKBattleFlowKernel& K,
		const FHeroKillGameDataSnapshot& Snapshot,
		FHeroKillPcg32& DriverRng)
	{
		const FHKDecisionRequest& Req = K.GetOpenRequest();
		const EHKFlowRequestKind Kind = K.GetOpenFlowRequestKind();
		FHKFlowDecisionSubmission Sub = HKLoadoutParity::Reply(K, false);
		if (Kind == EHKFlowRequestKind::SequentialDiscardSelect && !Req.Options.IsEmpty())
		{
			const int32 PickIdx = static_cast<int32>(DrawUniform(DriverRng, static_cast<uint32>(Req.Options.Num())));
			Sub.bAccept = true;
			Sub.ChosenToken = Req.Options[PickIdx].OpaqueToken;
			return Sub;
		}
		if (Kind == EHKFlowRequestKind::StrikeDodge)
		{
			// 保持与原例完全一致的 1 次 NextUInt32() 调用：偶数尝试交闪，奇数放弃。
			if ((DriverRng.NextUInt32() & 1U) == 0U)
			{
				for (int32 CId : K.GetZones().GetHandCards(Req.ResponderSeat))
				{
					if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
					{
						if (C->CardId == TEXT("CARD_DEMO_DODGE"))
						{
							Sub.bAccept = true;
							Sub.ChosenEntityCardId = CId;
							return Sub;
						}
					}
				}
			}
			return Sub;
		}
		if (Kind == EHKFlowRequestKind::DyingRescue)
		{
			for (int32 CId : K.GetZones().GetHandCards(Req.ResponderSeat))
			{
				if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
				{
					if (C->CardId == TEXT("CARD_DEMO_PEACH"))
					{
						Sub.bAccept = true;
						Sub.ChosenEntityCardId = CId;
						return Sub;
					}
				}
			}
			return Sub;
		}
		if (Kind == EHKFlowRequestKind::WindowSkillConfirm || Kind == EHKFlowRequestKind::NullifyRespond)
		{
			// 原例默认放弃技能确认与无懈反制（不额外消耗驱动随机流）。
			Sub.bAccept = false;
			return Sub;
		}
		if (!Req.bCanDecline && !Req.Options.IsEmpty())
		{
			Sub.bAccept = true;
			Sub.ChosenToken = Req.Options[0].OpaqueToken;
		}
		return Sub;
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
