// 版权与工程归属：HeroKill
// 职责：Step 19B / M6 随机行为不变量模糊测试（加载正式演示快照与原三组 30 固定种子，直跑 FHKBattleFlowKernel；A 组 20 局 MaxRounds=12 零截断终局，B 组 10 局 MaxRounds=Snapshot.MaxRounds 单列合法截断；覆盖五类零突变探针、真实机制命中、三随机流与完整规范轨迹确定性重放）。
// 依赖：AutomationTest、GameData/HeroKillGameDataLoader.h、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头模糊与不变量回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "StaticData/HeroKillGameDataLoader.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS19BFuzzKernelInternal
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	enum class EFuzzOutcomeCategory : uint8
	{
		NormalOutcome,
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

	struct FFuzzProbeCounters
	{
		int32 LegalProgressCount = 0;
		int32 StaleSeqProbeCount = 0;
		int32 WrongSeatProbeCount = 0;
		int32 WrongEndPlayCount = 0;
		int32 PlayDuringPendingProbeCount = 0;
		int32 PostOutcomeProbeCount = 0;
	};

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
		uint64 ShuffleDraws = 0ULL;
		uint64 SkillDraws = 0ULL;
		uint64 AiDraws = 0ULL;
		TArray<FString> ActionLog;
		FString FinalSnapshot;
		FString FailureDetail;
	};

	static FString SnapshotKernel(const FHKBattleFlowKernel& K, int32 SeatCount)
	{
		FString S = FString::Printf(TEXT("O=%d;R=%d;T=%d;P=%d;A=%d;Seq=%llu;Draw=%d;Disc=%d;F=%d;Rng=(%llu,%llu,%llu);Req=%d/%llu/%d;"),
			static_cast<int32>(K.GetOutcome()), K.GetRoundNumber(), K.GetTurnNumber(), static_cast<int32>(K.GetPhase()),
			K.GetTurnOwnerSeat(), K.GetZones().GetLastMoveSeq(),
			K.GetZones().GetDrawPile().Num(), K.GetZones().GetDiscardPile().Num(), K.GetPublishedFacts().Num(),
			K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle),
			K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill),
			K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI),
			K.HasOpenRequest() ? 1 : 0, K.GetOpenRequest().RequestSeq, K.GetOpenRequest().ResponderSeat);
		for (int32 i = 0; i < SeatCount; ++i)
		{
			if (const FHeroKillPlayerState* P = K.FindPlayer(i))
			{
				S += FString::Printf(TEXT("[%d:%d/%d:%d:"), i, P->CurrentHp, P->MaxHp, P->bAlive ? 1 : 0);
				for (int32 CId : K.GetZones().GetHandCards(i)) { S += FString::Printf(TEXT("%d,"), CId); }
				S += TEXT("]");
			}
		}
		const auto& Zones = K.GetZones();
		const auto& Req = K.GetOpenRequest();
		const auto& Budget = K.GetBudget();
		S += FString::Printf(TEXT("B=%llu:%d:%d;R=%llu:%llu:%d:%d:%d:%s;N=%d:%d:%d:%d;"),
			Budget.ActiveRootEventId, Budget.UsedCount, Budget.ReservedCount, Req.BattleId, Req.SourceEventId,
			static_cast<int32>(Req.SourceFrameKind), static_cast<int32>(K.GetOpenFlowRequestKind()), Req.bCanDecline, *Req.PromptKey,
			K.GetStrikesUsedThisTurn(), K.GetActiveContextSlotCount(), K.GetProbabilityRuntime().GetRecords().Num(), K.GetExecutionLog().Num());
		for (uint64 Id : K.TestOnly_GetNextIds()) S += FString::Printf(TEXT("%llu,"), Id);
		for (const auto& Opt : Req.Options)
		{
			S += FString::Printf(TEXT("O%llu:%d:%d:%d:%s:%s;"), Opt.OpaqueToken, static_cast<int32>(Opt.Zone),
				Opt.bPublicCard, Opt.PublicEntityCardId, *Opt.PublicLabel, *Opt.OptionKey);
		}
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			S += FString::Printf(TEXT("I%llu:%u:%d:%d:%d:%d:%d;"), Inst.SourceInstanceId, Inst.SourceGeneration,
				Inst.bActive, Inst.bOwnerAlive, Inst.UsedThisTurn, Inst.UsedThisMatch, Inst.DisableTokens.Num());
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
			S += FString::Printf(TEXT("P%d:%d:%d:%d;"), P->CompletedTurnCount, P->bSkipFullTurn,
				P->PerTurnCounter, K.IsPhaseScheduledToSkip(Seat, EHeroKillTurnPhase::Play));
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
				Status.AnchorSeat, Status.bClearAtTurnEnd, Status.bExpireOnAnchorTurnArrive, Status.bPersistAcrossTurns);
		}
		S += K.TestOnly_GetFrameStackSnapshot();
		return S;
	}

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

	static FHKBattleFlowStartConfig MakeFuzzConfig(
		const FHeroKillGameDataSnapshot& Snapshot,
		const FHeroKillDeckDefinition& DemoDeck,
		uint64 MatchSeed,
		int32 SeatCount,
		int32 MaxRounds, bool bOriginal, uint64 BattleId)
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

	static FFuzzMatchSummary RunSingleMatch(
		const FHeroKillGameDataSnapshot& Snapshot,
		const FHeroKillDeckDefinition& DemoDeck,
		uint64 MatchSeed,
		int32 SeatCount,
		int32 MaxRounds,
		FFuzzProbeCounters& InOutProbes, bool bOriginal = false, uint64 BattleId = 0)
	{
		FFuzzMatchSummary Out;
		FHKBattleFlowKernel K;
		FString Err;
		const auto Config = MakeFuzzConfig(Snapshot, DemoDeck, MatchSeed, SeatCount, MaxRounds, bOriginal, BattleId);
		if (!K.TryStart(Config, Err) || !CheckEquipment(K, Config, Err))
		{
			Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
			Out.FailureDetail = FString::Printf(TEXT("开局失败: %s"), *Err);
			return Out;
		}
		const int32 TotalCards = K.GetZones().GetTotalEntityCardCount();
		uint64 Rng = MatchSeed * 6364136223846793005ULL + 1442695040888963407ULL;
		auto NextRand = [&Rng]() -> uint32 { Rng = Rng * 6364136223846793005ULL + 1ULL; return static_cast<uint32>(Rng >> 32); };

		uint64 LastSeenSeq = 0ULL;
		constexpr int32 StepCap = 500;
		for (int32 Step = 0; Step < StepCap && K.GetOutcome() == EHKBattleOutcome::InProgress; ++Step)
		{
			++Out.StepsExecuted;
			if (K.HasOpenRequest())
			{
				if (K.TestOnly_GetFrameStackKinds().Num() >= 2)
				{
					++Out.NestedHits;
				}
				const FString PreSnap = SnapshotKernel(K, SeatCount);
				const uint64 CurSeq = K.GetOpenRequest().RequestSeq;
				const int32 Resp = K.GetOpenRequest().ResponderSeat;
				FString IgnErr;

				// 探针 1：过期序号零突变拒绝
				{
					FHKFlowDecisionSubmission Stale = HKLoadoutParity::Reply(K, false);
					Stale.RequestSeq = (LastSeenSeq > 0ULL && LastSeenSeq != CurSeq) ? LastSeenSeq : (CurSeq + 77ULL);
					if (K.SubmitDecision(Stale, IgnErr) || SnapshotKernel(K, SeatCount) != PreSnap)
					{
						Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
						Out.FailureDetail = TEXT("过期序号探针未零突变拒绝");
						return Out;
					}
					++InOutProbes.StaleSeqProbeCount;
				}
				// 探针 2：错席应答零突变拒绝
				{
					FHKFlowDecisionSubmission WrongSeat = HKLoadoutParity::Reply(K, false);
					WrongSeat.ResponderSeat = (Resp + 1) % SeatCount;
					if (K.SubmitDecision(WrongSeat, IgnErr) || SnapshotKernel(K, SeatCount) != PreSnap)
					{
						Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
						Out.FailureDetail = TEXT("错席探针未零突变拒绝");
						return Out;
					}
					++InOutProbes.WrongSeatProbeCount;
				}
				// 仅在出牌阶段存在合法实体牌时计入插牌，结束出牌另计。
				const int32 Active = K.GetTurnOwnerSeat();
				const auto* P = K.FindPlayer(Active);
				if (P && P->bAlive && K.GetPhase() == EHeroKillTurnPhase::Play)
				{
					for (int32 Id : K.GetZones().GetHandCards(Active))
					{
						const auto* Card = K.GetZones().FindEntityCard(Id);
						bool bAccepted = false;
						IgnErr.Reset();
						if (Config.EquipRulesByCardId.Contains(Card->CardId))
						{
							bAccepted = K.TryPlayEquipment(Active, Id, IgnErr);
						}
						else if (Card->CardId == TEXT("CARD_DEMO_PEACH") && P->CurrentHp < P->MaxHp)
						{
							bAccepted = K.TryPlayPeachCard(Active, Id, {Active}, IgnErr);
						}
						else if (Card->CardId == TEXT("CARD_DEMO_DRAW_TWO"))
						{
							FHKTrickActionInput Trick;
							Trick.ActorSeat = Active;
							Trick.Kind = EHKTrickKind::NormalDraw;
							Trick.EffectiveCardId = Card->CardId;
							Trick.BackingCardIds = {Id};
							Trick.TargetSeats = {Active};
							Trick.Amount = 2;
							uint64 Event = 0;
							bAccepted = K.TryBeginTrick(Trick, Event, IgnErr);
						}
						else if (Card->CardId == TEXT("CARD_DEMO_STRIKE") && K.GetStrikesUsedThisTurn() == 0)
						{
							int32 Target = (Active + 1) % SeatCount;
							while (Target != Active && !K.FindPlayer(Target)->bAlive) Target = (Target + 1) % SeatCount;
							if (Target == Active) continue;
							FHKStrikeActionInput Strike;
							Strike.AttackerSeat = Active;
							Strike.BackingCardIds = {Id};
							Strike.TargetSeats = {Target};
							uint64 Event = 0;
							bAccepted = K.TryBeginStrike(Strike, Event, IgnErr);
						}
						else continue;
						if (bAccepted || !IgnErr.Contains(TEXT("挂起")) || SnapshotKernel(K, SeatCount) != PreSnap)
						{
							Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Out.FailureDetail = TEXT("挂起中插牌拒绝或状态不符：") + IgnErr;
							return Out;
						}
						Out.ActionLog.Add(FString::Printf(TEXT("PendingPlay:seat=%d:card=%d:key=%s:seq=%llu"), Active, Id, *Card->CardId, CurSeq));
						++InOutProbes.PlayDuringPendingProbeCount;
						break;
					}
				}
				LastSeenSeq = CurSeq;

				const EHKFlowRequestKind Kind = K.GetOpenFlowRequestKind();
				FHKFlowDecisionSubmission Sub = HKLoadoutParity::Reply(K, false);
				if (Kind == EHKFlowRequestKind::SequentialDiscardSelect && !K.GetOpenRequest().Options.IsEmpty())
				{
					Sub.bAccept = true;
					const auto& Options = K.GetOpenRequest().Options;
					const auto* Equip = Options.FindByPredicate([](const auto& Option)
					{
						return Option.Zone == EHeroKillCardZone::Equipment && Option.bPublicCard;
					});
					Sub.ChosenToken = Equip ? Equip->OpaqueToken : Options[0].OpaqueToken;
				}
				else if (Kind == EHKFlowRequestKind::StrikeDodge && (NextRand() % 2 == 0))
				{
					for (int32 CId : K.GetZones().GetHandCards(Resp))
					{
						if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
						{
							if (C->CardId == TEXT("CARD_DEMO_DODGE")) { Sub.bAccept = true; Sub.ChosenEntityCardId = CId; break; }
						}
					}
				}
				else if (Kind == EHKFlowRequestKind::DyingRescue && (NextRand() % 2 == 0))
				{
					for (int32 CId : K.GetZones().GetHandCards(Resp))
					{
						if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
						{
							if (C->CardId == TEXT("CARD_DEMO_PEACH")) { Sub.bAccept = true; Sub.ChosenEntityCardId = CId; break; }
						}
					}
				}
				else if (Kind == EHKFlowRequestKind::WindowSkillConfirm)
				{
					Sub.bAccept = (NextRand() % 2 == 0);
					const auto* Skill = Snapshot.SkillsById.Find(K.GetOpenRequest().PromptKey);
					if (Sub.bAccept && Skill && Skill->Cost.DiscardCount > 0)
					{
						const auto& Cards = K.GetZones().GetHandCards(Resp);
						if (Cards.Num() < Skill->Cost.DiscardCount) Sub.bAccept = false;
						else for (int32 i = 0; i < Skill->Cost.DiscardCount; ++i) Sub.ChosenEntityCardIds.Add(Cards[i]);
					}
				}
				for (int32 Id : Sub.ChosenEntityCardIds) Out.ActionLog.Add(FString::Printf(TEXT("Cost:%d"), Id));
				if (!K.SubmitDecision(Sub, Err))
				{
					Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Out.FailureDetail = FString::Printf(TEXT("合法应答失败: %s"), *Err);
					return Out;
				}
				++InOutProbes.LegalProgressCount;
				Out.ActionLog.Add(FString::Printf(TEXT("Resp:seq=%llu:seat=%d:kind=%d:acc=%d:card=%d:tok=%llu"),
					CurSeq, Resp, static_cast<int32>(Kind), Sub.bAccept ? 1 : 0, Sub.ChosenEntityCardId, Sub.ChosenToken));
			}
			else if (K.GetPhase() == EHeroKillTurnPhase::Play)
			{
				const int32 Actor = K.GetTurnOwnerSeat();
				const FString Before = SnapshotKernel(K, SeatCount);
				if (K.TryEndPlay((Actor + 1) % SeatCount, Err) || SnapshotKernel(K, SeatCount) != Before)
				{
					Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Out.FailureDetail = TEXT("错席结束出牌未零变更拒绝");
					return Out;
				}
				++InOutProbes.WrongEndPlayCount;
				bool bActed = false;
				const TArray<int32> Hand = K.GetZones().GetHandCards(Actor);
				const uint32 Roll = NextRand() % 5;
				if (Roll != 4 && !Hand.IsEmpty())
				{
					TArray<int32> AliveTargets;
					for (int32 Off = 1; Off < SeatCount; ++Off)
					{
						const int32 T = (Actor + Off) % SeatCount;
						if (K.FindPlayer(T) && K.FindPlayer(T)->bAlive) { AliveTargets.Add(T); }
					}
					for (int32 CId : Hand)
					{
						const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId);
						if (!C) continue;
						uint64 Ev = 0ULL; FString TryErr;
						if (Config.EquipRulesByCardId.Contains(C->CardId))
						{
							if (K.TryPlayEquipment(Actor, CId, TryErr))
							{
								bActed = true;
								Out.ActionLog.Add(FString::Printf(TEXT("Equip:seat=%d:card=%d"), Actor, CId));
								break;
							}
						}
						else if (C->CardId == TEXT("CARD_DEMO_STRIKE") && !AliveTargets.IsEmpty())
						{
							FHKStrikeActionInput In;
							In.AttackerSeat = Actor;
							In.BackingCardIds = { CId };
							const int32 T1 = AliveTargets[NextRand() % static_cast<uint32>(AliveTargets.Num())];
							In.TargetSeats.Add(T1);
							if (Actor == 0 && AliveTargets.Num() >= 2)
							{
								for (int32 Cand : AliveTargets) { if (Cand != T1) { In.TargetSeats.Add(Cand); break; } }
							}
							if (K.TryBeginStrike(In, Ev, TryErr))
							{
								bActed = true;
								if (In.TargetSeats.Num() >= 2) { ++Out.MultiTargets; }
								FString TgtStr;
								for (int32 t : In.TargetSeats) { TgtStr += FString::Printf(TEXT("%d,"), t); }
								Out.ActionLog.Add(FString::Printf(TEXT("Strike:seat=%d:card=%d:tgts=[%s]"), Actor, CId, *TgtStr));
								break;
							}
						}
						else if (C->CardId == TEXT("CARD_DEMO_PEACH"))
						{
							if (K.TryPlayPeachCard(Actor, CId, { Actor }, TryErr))
							{
								bActed = true;
								Out.ActionLog.Add(FString::Printf(TEXT("Peach:seat=%d:card=%d"), Actor, CId));
								break;
							}
						}
						else if (C->CardId == TEXT("CARD_DEMO_DRAW_TWO"))
						{
							FHKTrickActionInput TIn;
							TIn.ActorSeat = Actor;
							TIn.Kind = EHKTrickKind::NormalDraw;
							TIn.EffectiveCardId = C->CardId;
							TIn.BackingCardIds = { CId };
							TIn.TargetSeats = { Actor };
							TIn.Amount = 2;
							if (K.TryBeginTrick(TIn, Ev, TryErr))
							{
								bActed = true;
								Out.ActionLog.Add(FString::Printf(TEXT("TrickDraw:seat=%d:card=%d"), Actor, CId));
								break;
							}
						}
						else if (bOriginal && !AliveTargets.IsEmpty()
							&& (C->CardId == TEXT("CARD_DEMO_STEAL_ONE") || C->CardId == TEXT("CARD_DEMO_DISCARD_ONE")))
						{
							FHKTrickActionInput Trick;
							Trick.ActorSeat = Actor;
							Trick.Kind = EHKTrickKind::NormalDiscardOrSteal;
							Trick.EffectiveCardId = C->CardId;
							Trick.BackingCardIds = {CId};
							Trick.TargetSeats = {AliveTargets[0]};
							if (K.TryBeginTrick(Trick, Ev, TryErr))
							{
								bActed = true;
								Out.ActionLog.Add(FString::Printf(TEXT("Trick:seat=%d:card=%d:tgt=%d"), Actor, CId, AliveTargets[0]));
								break;
							}
						}
						else if (C->CardId == TEXT("CARD_DEMO_DELAY_SKIP") && !AliveTargets.IsEmpty())
						{
							const int32 T1 = AliveTargets[NextRand() % static_cast<uint32>(AliveTargets.Num())];
							if (K.TryPlaceDelayedTrick(Actor, T1, CId, C->CardId, false, TryErr))
							{
								bActed = true;
								Out.ActionLog.Add(FString::Printf(TEXT("DelaySkip:seat=%d:card=%d:tgt=%d"), Actor, CId, T1));
								break;
							}
						}
					}
				}
				else if (Roll == 4)
				{
					FHKJudgmentInput JIn;
					JIn.JudgeSeat = Actor;
					JIn.RequiredColor = EHeroKillCardColor::Red;
					uint64 Ev = 0ULL; FString TryErr;
					if (K.TryBeginJudgment(JIn, Ev, TryErr))
					{
						bActed = true;
						Out.ActionLog.Add(FString::Printf(TEXT("Judge:seat=%d"), Actor));
					}
				}
				if (!bActed)
				{
					if (!K.TryEndPlay(Actor, Err))
					{
						Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
						Out.FailureDetail = FString::Printf(TEXT("EndPlay 失败: %s"), *Err);
						return Out;
					}
					Out.ActionLog.Add(FString::Printf(TEXT("EndPlay:seat=%d"), Actor));
				}
				++InOutProbes.LegalProgressCount;
			}
			else if (K.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Actor = K.GetTurnOwnerSeat();
				const FHeroKillPlayerState* P = K.FindPlayer(Actor);
				const TArray<int32>& Hand = K.GetZones().GetHandCards(Actor);
				const int32 Limit = P ? K.GetHandLimit(Actor) : 0;
				if (Hand.Num() > Limit)
				{
					TArray<int32> Disc;
					FString DiscStr;
					for (int32 i = 0; i < Hand.Num() - Limit; ++i)
					{
						Disc.Add(Hand[i]);
						DiscStr += FString::Printf(TEXT("%d,"), Hand[i]);
					}
					if (!K.TryDiscardForTurn(Actor, Disc, Err))
					{
						Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
						Out.FailureDetail = FString::Printf(TEXT("Discard 失败: %s"), *Err);
						return Out;
					}
					Out.ActionLog.Add(FString::Printf(TEXT("Discard:seat=%d:cards=[%s]"), Actor, *DiscStr));
				}
				if (!K.TryAdvancePhase(Err))
				{
					Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Out.FailureDetail = FString::Printf(TEXT("弃牌后推进失败: %s"), *Err);
					return Out;
				}
				Out.ActionLog.Add(FString::Printf(TEXT("Advance:seat=%d:toPhase=%d"), K.GetTurnOwnerSeat(), static_cast<int32>(K.GetPhase())));
				++InOutProbes.LegalProgressCount;
			}
			else
			{
				const int32 PrevSeat = K.GetTurnOwnerSeat();
				const int32 PrevPhase = static_cast<int32>(K.GetPhase());
				if (!K.TryAdvancePhase(Err))
				{
					Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Out.FailureDetail = FString::Printf(TEXT("阶段推进失败: %s"), *Err);
					return Out;
				}
				Out.ActionLog.Add(FString::Printf(TEXT("Phase:from=%d/%d:to=%d/%d"),
					PrevSeat, PrevPhase, K.GetTurnOwnerSeat(), static_cast<int32>(K.GetPhase())));
				++InOutProbes.LegalProgressCount;
			}

			if (bOriginal) Out.ActionLog.Add(SnapshotKernel(K, SeatCount));
			if (K.GetZones().GetTotalEntityCardCount() != TotalCards || !K.GetZones().VerifyConservation(Err) || !CheckEquipment(K, Config, Err))
			{
				Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
				Out.FailureDetail = FString::Printf(TEXT("实体守恒失败: %s"), *Err);
				return Out;
			}
		}

		Out.FinalOutcome = K.GetOutcome();
		if (Out.FinalOutcome == EHKBattleOutcome::Faulted)
		{
			Out.Category = (K.GetDiagnostic().Code == EHKFaultCode::BudgetExceeded)
				? EFuzzOutcomeCategory::BudgetExceeded
				: EFuzzOutcomeCategory::DeadlockOrFault;
			Out.FailureDetail = K.GetDiagnostic().Reason;
			return Out;
		}

		if (Out.FinalOutcome == EHKBattleOutcome::InProgress)
		{
			Out.Category = EFuzzOutcomeCategory::TruncatedByStepCap;
		}
		else
		{
			Out.Category = EFuzzOutcomeCategory::NormalOutcome;
			// 探针 5：终局后任何操作必须零突变拒绝
			const FString TermSnap = SnapshotKernel(K, SeatCount);
			FString IgnErr;
			if (K.TryAdvancePhase(IgnErr) || K.TryEndPlay(0, IgnErr) || SnapshotKernel(K, SeatCount) != TermSnap)
			{
				Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
				Out.FailureDetail = TEXT("终局后操作探针未零突变拒绝");
				return Out;
			}
			++InOutProbes.PostOutcomeProbeCount;
		}

		Out.Equipped = K.CountFactsByMoment(EHKAtomicMoment::M14);
		Out.Removed = K.CountFactsByMoment(EHKAtomicMoment::M13);
		Out.Deaths = K.CountFactsByMoment(EHKAtomicMoment::L09);
		// 仅统计真实跳过事件（T07 阶段跳过 + T10 整回合跳过），不混计 T08 正常回合结束
		Out.Skips = K.CountFactsByMoment(EHKAtomicMoment::T07) + K.CountFactsByMoment(EHKAtomicMoment::T10);
		Out.EmptyHands = K.CountFactsByMoment(EHKAtomicMoment::M07);
		Out.Judgments = K.CountFactsByMoment(EHKAtomicMoment::J04);
		Out.Recoveries = K.CountFactsByMoment(EHKAtomicMoment::H15);
		Out.ShuffleDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		Out.SkillDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		Out.AiDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		Out.FinalSnapshot = SnapshotKernel(K, SeatCount);
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19BFuzzRandomActionsTest, "HeroKill.S19B.Fuzz.RandomActionsInvariant", HeroKillS19BFuzzKernelInternal::Flags)
bool FHeroKillS19BFuzzRandomActionsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19BFuzzKernelInternal;

	const FString Root = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData"));
	const FHeroKillDataLoadResult Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(Root, FHeroKillDataBatchRequest());
	if (!TestTrue(TEXT("压测应成功加载默认演示快照"), Loaded.bSuccess && Loaded.Snapshot.IsValid()))
	{
		return false;
	}
	const FHeroKillGameDataSnapshot& Snapshot = *Loaded.Snapshot;
	TArray<FHeroKillDeckDefinition> Decks;
	Snapshot.DecksById.GenerateValueArray(Decks);
	if (!TestTrue(TEXT("演示快照应至少包含一副牌表"), Decks.Num() > 0))
	{
		return false;
	}
	if (!TestTrue(TEXT("双席演示英雄齐备"), Snapshot.HeroesById.Num() >= 2)) return false;
	const FHeroKillDeckDefinition& DemoDeck = Decks[0];

	const uint64 BaseSeeds[3] = { 20261213ULL, 20261214ULL, 20261215ULL };
	const int32 SeatCounts[5] = { 2, 3, 4, 3, 5 };
	int32 NormalOutcomeCount = 0;
	int32 GroupATruncatedCount = 0;
	int32 GroupBTruncatedCount = 0;
	int32 BudgetExceededCount = 0;
	int32 DeadlockOrFaultCount = 0;
	int32 TotDeaths = 0, TotSkips = 0, TotMulti = 0, TotNested = 0, TotEmpty = 0, TotJudge = 0, TotRecov = 0;
	FFuzzProbeCounters Probes;

	int32 OriginalEquips = 0, OriginalRemovals = 0, OriginalFinished = 0;
	int32 OriginalPendingPlays = 0, OriginalStale = 0, OriginalWrongSeat = 0;
	int32 GlobalIdx = 0;
	for (int32 SeedGroup = 0; SeedGroup < 3; ++SeedGroup)
	{
		const uint64 BaseSeed = BaseSeeds[SeedGroup];
		for (int32 MatchIndex = 0; MatchIndex < 10; ++MatchIndex, ++GlobalIdx)
		{
			const uint64 MatchSeed = BaseSeed ^ (static_cast<uint64>(MatchIndex + 1) * 0x9E3779B97F4A7C15ULL);
			const bool bGroupA = (GlobalIdx < 20);
			const int32 MaxRounds = bGroupA ? 12 : Snapshot.MaxRounds;
			const int32 Seats = bGroupA ? (2 + (GlobalIdx % 2)) : SeatCounts[GlobalIdx % UE_ARRAY_COUNT(SeatCounts)];

			const uint64 BattleId = 199000ULL + MatchIndex + (BaseSeed % 1000ULL) * 100ULL;
			FFuzzProbeCounters OriginalProbes, OriginalReplayProbes;
			const auto Original = RunSingleMatch(Snapshot, DemoDeck, MatchSeed, 2, MaxRounds, OriginalProbes, true, BattleId);
			const auto Replayed = RunSingleMatch(Snapshot, DemoDeck, MatchSeed, 2, MaxRounds, OriginalReplayProbes, true, BattleId);
			if (Original.Category == EFuzzOutcomeCategory::NormalOutcome) ++OriginalFinished;
			else if (bGroupA || Original.Category != EFuzzOutcomeCategory::TruncatedByStepCap)
				AddError(FString::Printf(TEXT("双席种子 %llu 步 %d 失败：%s"), MatchSeed, Original.StepsExecuted, *Original.FailureDetail));
			TestEqual(TEXT("双席逐步动作与状态"), Replayed.ActionLog, Original.ActionLog);
			TestEqual(TEXT("双席终态"), Replayed.FinalSnapshot, Original.FinalSnapshot);
			TestEqual(TEXT("双席终局分类"), static_cast<int32>(Replayed.Category), static_cast<int32>(Original.Category));
			TestEqual(TEXT("双席重放步数"), Replayed.StepsExecuted, Original.StepsExecuted);
			TestEqual(TEXT("双席重放洗牌流"), Replayed.ShuffleDraws, Original.ShuffleDraws);
			TestEqual(TEXT("双席重放技能流"), Replayed.SkillDraws, Original.SkillDraws);
			TestEqual(TEXT("双席重放电脑流"), Replayed.AiDraws, Original.AiDraws);
			TestEqual(TEXT("双席挂起插牌数"), OriginalReplayProbes.PlayDuringPendingProbeCount, OriginalProbes.PlayDuringPendingProbeCount);
			OriginalPendingPlays += OriginalProbes.PlayDuringPendingProbeCount;
			OriginalStale += OriginalProbes.StaleSeqProbeCount;
			OriginalWrongSeat += OriginalProbes.WrongSeatProbeCount;
			OriginalEquips += Original.Equipped;
			OriginalRemovals += Original.Removed;
			const FFuzzMatchSummary Summary = RunSingleMatch(Snapshot, DemoDeck, MatchSeed, Seats, MaxRounds, Probes);
			switch (Summary.Category)
			{
			case EFuzzOutcomeCategory::NormalOutcome: ++NormalOutcomeCount; break;
			case EFuzzOutcomeCategory::TruncatedByStepCap:
				if (bGroupA) { ++GroupATruncatedCount; }
				else { ++GroupBTruncatedCount; }
				break;
			case EFuzzOutcomeCategory::BudgetExceeded: ++BudgetExceededCount; break;
			default: ++DeadlockOrFaultCount; break;
			}

			if (Summary.Category == EFuzzOutcomeCategory::BudgetExceeded
				|| Summary.Category == EFuzzOutcomeCategory::DeadlockOrFault
				|| (bGroupA && Summary.Category == EFuzzOutcomeCategory::TruncatedByStepCap))
			{
				AddError(FString::Printf(
					TEXT("Fuzz 失败 BaseSeed=%llu MatchIndex=%d MatchSeed=%llu Step=%d Cat=%s Detail=%s"),
					BaseSeed, MatchIndex, MatchSeed, Summary.StepsExecuted, OutcomeCategoryName(Summary.Category), *Summary.FailureDetail));
			}

			FFuzzProbeCounters ReplayProbes;
			const FFuzzMatchSummary Replay = RunSingleMatch(Snapshot, DemoDeck, MatchSeed, Seats, MaxRounds, ReplayProbes);
			TestEqual(FString::Printf(TEXT("Seed %llu 复跑结局类别一致"), MatchSeed), static_cast<int32>(Replay.Category), static_cast<int32>(Summary.Category));
			TestEqual(FString::Printf(TEXT("Seed %llu 复跑终局一致"), MatchSeed), static_cast<int32>(Replay.FinalOutcome), static_cast<int32>(Summary.FinalOutcome));
			TestEqual(FString::Printf(TEXT("Seed %llu 复跑步数一致"), MatchSeed), Replay.StepsExecuted, Summary.StepsExecuted);
			TestEqual(FString::Printf(TEXT("Seed %llu 复跑完整动作轨迹一致"), MatchSeed), Replay.ActionLog, Summary.ActionLog);
			TestEqual(FString::Printf(TEXT("Seed %llu 复跑终态快照一致"), MatchSeed), Replay.FinalSnapshot, Summary.FinalSnapshot);
			TestEqual(FString::Printf(TEXT("Seed %llu Shuffle流一致"), MatchSeed), Replay.ShuffleDraws, Summary.ShuffleDraws);
			TestEqual(FString::Printf(TEXT("Seed %llu Skill流一致"), MatchSeed), Replay.SkillDraws, Summary.SkillDraws);
			TestEqual(FString::Printf(TEXT("Seed %llu AI流一致"), MatchSeed), Replay.AiDraws, Summary.AiDraws);

			TotDeaths += Summary.Deaths; TotSkips += Summary.Skips; TotMulti += Summary.MultiTargets;
			TotNested += Summary.NestedHits; TotEmpty += Summary.EmptyHands; TotJudge += Summary.Judgments; TotRecov += Summary.Recoveries;
		}
	}

	AddInfo(FString::Printf(TEXT("原双席 30 局，终局 %d，截断 %d，装入 %d，离槽 %d"), OriginalFinished, 30 - OriginalFinished, OriginalEquips, OriginalRemovals));
	AddInfo(FString::Printf(TEXT("原双席挂起插牌%d，过期%d，错席%d"), OriginalPendingPlays, OriginalStale, OriginalWrongSeat));
	TestTrue(TEXT("原双席非法操作确实命中"), OriginalPendingPlays > 0 && OriginalStale > 0 && OriginalWrongSeat > 0);
	TestTrue(TEXT("原双席实际装卸"), OriginalEquips > 0 && OriginalRemovals > 0);
	const int32 TruncatedTotal = GroupATruncatedCount + GroupBTruncatedCount;
	TestEqual(TEXT("30 局总计 BudgetExceeded 必须为 0"), BudgetExceededCount, 0);
	TestEqual(TEXT("30 局总计 DeadlockOrFault 必须为 0"), DeadlockOrFaultCount, 0);
	TestEqual(TEXT("A 组前 20 局 TruncatedByStepCap 必须为 0"), GroupATruncatedCount, 0);
	TestEqual(TEXT("四分列总计必须等于 30 局"), NormalOutcomeCount + TruncatedTotal + BudgetExceededCount + DeadlockOrFaultCount, 30);

	TestTrue(TEXT("必测探针：合法推进次数 > 0"), Probes.LegalProgressCount > 0);
	TestTrue(TEXT("必测探针：过期序号次数 > 0"), Probes.StaleSeqProbeCount > 0);
	TestTrue(TEXT("必测探针：错座位次数 > 0"), Probes.WrongSeatProbeCount > 0);
	TestTrue(TEXT("错席结束出牌次数 > 0"), Probes.WrongEndPlayCount > 0);
	AddInfo(FString::Printf(TEXT("错席结束出牌=%d"), Probes.WrongEndPlayCount));
	TestTrue(TEXT("必测探针：挂起中插牌次数 > 0"), Probes.PlayDuringPendingProbeCount > 0);
	TestTrue(TEXT("必测探针：终局后操作次数 > 0"), Probes.PostOutcomeProbeCount > 0);
	TestTrue(TEXT("真实命中死亡/多目标/空手/判定机制"), TotDeaths > 0 && TotMulti > 0 && TotEmpty > 0 && TotJudge > 0);

	AddInfo(FString::Printf(
		TEXT("Step 19B 30局压测汇总：NormalOutcome=%d, TruncatedByStepCap=%d (GroupATruncated=%d, GroupBTruncated=%d), BudgetExceeded=%d, DeadlockOrFault=%d | Replay30=30/30 | Probes(Legal=%d, StaleSeq=%d, WrongSeat=%d, PendingPlay=%d, PostOutcome=%d) | Hits(Death=%d, Skip=%d, Multi=%d, Nested=%d, Empty=%d, Judge=%d, Recov=%d)"),
		NormalOutcomeCount, TruncatedTotal, GroupATruncatedCount, GroupBTruncatedCount, BudgetExceededCount, DeadlockOrFaultCount,
		Probes.LegalProgressCount, Probes.StaleSeqProbeCount, Probes.WrongSeatProbeCount, Probes.PlayDuringPendingProbeCount, Probes.PostOutcomeProbeCount,
		TotDeaths, TotSkips, TotMulti, TotNested, TotEmpty, TotJudge, TotRecov));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
