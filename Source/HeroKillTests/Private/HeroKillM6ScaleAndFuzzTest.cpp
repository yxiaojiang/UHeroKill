// 版权与工程归属：HeroKill
// 职责：完成 Step M6 新内核综合模糊压测（死亡、跳阶段、多目标、嵌套、空手、判定、雷传递与恢复）、确定性重放、10 万次实体守恒与热路径零 UObject 及 10 万次概率 5σ 验收。
// 依赖：AutomationTest、HKBattleFlowKernel.h、Probability/HeroKillPcg32.h、UObject/UObjectArray.h。
// 生命周期边界：Editor 专属无头自动化门禁，纯内存执行，切流后持续保留。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Probability/HeroKillPcg32.h"
#include "UObject/UObjectArray.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM6ScaleTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeFuzzConfig(uint64 Seed, int32 SeatCount)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Seed;
		Cfg.BattleSeed = Seed;
		Cfg.FirstActiveSeat = static_cast<int32>(Seed % static_cast<uint64>(SeatCount));
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.MaxRounds = 30;
		Cfg.bStartInPlayPhase = false;
		Cfg.Deck.DeckId = TEXT("DECK_M6_FUZZ");
		Cfg.Deck.Name = TEXT("M6 综合模糊压测牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = true;
		Cfg.Deck.bAllowDiscardRecycle = true;

		const TCHAR* CardIds[] = {
			TEXT("CARD_STRIKE"), TEXT("CARD_STRIKE"), TEXT("CARD_STRIKE"),
			TEXT("CARD_DODGE"), TEXT("CARD_DODGE"),
			TEXT("CARD_PEACH"),
			TEXT("CARD_TRICK_DRAW"), TEXT("CARD_LIGHTNING"), TEXT("CARD_IMPRISON")
		};
		for (int32 i = 0; i < 36; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardIds[i % UE_ARRAY_COUNT(CardIds)];
			E.Suit = static_cast<EHeroKillCardSuit>((i % 4) + 1);
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s % 2 == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 3;
			Seat.InitialHp = 3;
			Cfg.Seats.Add(Seat);
			FHKSeatCombatProfile& Prof = Cfg.SeatProfiles.FindOrAdd(s);
			Prof.bStrikeIgnoreDistance = true;
			Prof.MaxStrikeTargets = (s == 0) ? 2 : 1;
		}

		// 空手摸 2（触发空手链）与伤后摸 1（触发嵌套链）
		FHKFlowListenerSpec Lucky;
		Lucky.Registration.Category = EHKSourceCategory::Innate;
		Lucky.Registration.OwnerSeat = 1;
		Lucky.Registration.SkillId = TEXT("SK_FUZZ_LUCKY");
		Lucky.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
		Lucky.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Lucky.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Lucky.Registration.ListenMoment = EHKAtomicMoment::M07;
		Lucky.Registration.bMandatory = true;
		Lucky.Action = EHKFlowListenerAction::DrawCards;
		Lucky.IntParam = 2;
		Cfg.Listeners.Add(Lucky);
		return Cfg;
	}

	struct FFuzzReplayDigest
	{
		EHKBattleOutcome Outcome = EHKBattleOutcome::InProgress;
		int32 Steps = 0;
		int32 RoundNumber = 0;
		int32 FactCount = 0;
		uint64 ShuffleDraws = 0ULL;
		uint64 SkillDraws = 0ULL;
		uint64 AiDraws = 0ULL;
		uint64 LastMoveSeq = 0ULL;
		int32 Deaths = 0;
		int32 EmptyHands = 0;
		int32 Judgments = 0;
		int32 ThunderPasses = 0;
		int32 SkipPhases = 0;
		int32 Recoveries = 0;
		TArray<int32> FinalHps;
		TArray<FString> ActionTrace;
		bool operator==(const FFuzzReplayDigest& O) const
		{
			return Outcome == O.Outcome && Steps == O.Steps && RoundNumber == O.RoundNumber
				&& FactCount == O.FactCount && ShuffleDraws == O.ShuffleDraws
				&& SkillDraws == O.SkillDraws && AiDraws == O.AiDraws
				&& LastMoveSeq == O.LastMoveSeq && Judgments == O.Judgments
				&& ThunderPasses == O.ThunderPasses && SkipPhases == O.SkipPhases
				&& Deaths == O.Deaths && EmptyHands == O.EmptyHands && Recoveries == O.Recoveries
				&& FinalHps == O.FinalHps && ActionTrace == O.ActionTrace;
		}
	};

	static bool RunSingleNewKernelFuzz(uint64 Seed, int32 SeatCount, FFuzzReplayDigest& OutDigest, FString& OutError)
	{
		FHKBattleFlowKernel K;
		if (!K.TryStart(MakeFuzzConfig(Seed, SeatCount), OutError)) return false;

		FHeroKillPcg32 DriverRng;
		DriverRng.Reset(Seed ^ 0x9E3779B97F4A7C15ULL, 11ULL);
		int32 Steps = 0;
		constexpr int32 MaxSteps = 400;

		while (K.GetOutcome() == EHKBattleOutcome::InProgress && Steps < MaxSteps)
		{
			++Steps;
			FString ConsErr;
			if (!K.GetZones().VerifyConservation(ConsErr))
			{
				OutError = FString::Printf(TEXT("Seed=%llu Step=%d 守恒失败: %s"), Seed, Steps, *ConsErr);
				return false;
			}

			if (K.HasOpenRequest())
			{
				const FHKDecisionRequest Req = K.GetOpenRequest();
				const EHKFlowRequestKind Kind = K.GetOpenFlowRequestKind();
				FHKFlowDecisionSubmission Sub;
				Sub.BattleId = K.GetBattleId();
				Sub.RequestSeq = Req.RequestSeq;
				Sub.ResponderSeat = Req.ResponderSeat;
				Sub.Kind = Kind;
				Sub.bAccept = false;

				if (Kind == EHKFlowRequestKind::StrikeDodge && (DriverRng.NextUInt32() % 2U == 0U))
				{
					for (int32 CId : K.GetZones().GetHandCards(Req.ResponderSeat))
					{
						if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
						{
							if (C->CardId == TEXT("CARD_DODGE")) { Sub.bAccept = true; Sub.ChosenEntityCardId = CId; break; }
						}
					}
				}
				else if (Kind == EHKFlowRequestKind::DyingRescue)
				{
					for (int32 CId : K.GetZones().GetHandCards(Req.ResponderSeat))
					{
						if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
						{
							if (C->CardId == TEXT("CARD_PEACH")) { Sub.bAccept = true; Sub.ChosenEntityCardId = CId; break; }
						}
					}
				}
				else if (!Req.bCanDecline && !Req.Options.IsEmpty())
				{
					Sub.bAccept = true;
					Sub.ChosenToken = Req.Options[DriverRng.NextUInt32() % static_cast<uint32>(Req.Options.Num())].OpaqueToken;
				}
				if (!K.SubmitDecision(Sub, OutError))
				{
					// 若接受失败则回退到合法放弃（仅可放弃窗口）
					if (Req.bCanDecline)
					{
						Sub.bAccept = false;
						Sub.ChosenEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
						Sub.ChosenEntityCardIds.Reset();
						Sub.ChosenToken = 0ULL;
						if (!K.SubmitDecision(Sub, OutError)) return false;
					}
					else
					{
						return false;
					}
				}
				OutDigest.ActionTrace.Add(FString::Printf(TEXT("R:%llu:%d:%d:%d:%d:%llu"),
					Req.RequestSeq, Req.ResponderSeat, static_cast<int32>(Kind), Sub.bAccept ? 1 : 0, Sub.ChosenEntityCardId, Sub.ChosenToken));
				continue;
			}

			const int32 Active = K.GetTurnOwnerSeat();
			const EHeroKillTurnPhase Phase = K.GetPhase();
			if (Phase == EHeroKillTurnPhase::Discard)
			{
				const FHeroKillPlayerState* P = K.FindPlayer(Active);
				const TArray<int32>& Hand = K.GetZones().GetHandCards(Active);
				const int32 Limit = P ? FMath::Max(0, P->CurrentHp) : 0;
				if (Hand.Num() > Limit)
				{
					TArray<int32> ToDiscard;
					const int32 Need = Hand.Num() - Limit;
					for (int32 i = 0; i < Need; ++i) ToDiscard.Add(Hand[i]);
					if (!K.TryDiscardForTurn(Active, ToDiscard, OutError)) return false;
					FString DiscardTrace = FString::Printf(TEXT("D:%d"), Active);
					for (int32 Id : ToDiscard) DiscardTrace += FString::Printf(TEXT(":%d"), Id);
					OutDigest.ActionTrace.Add(MoveTemp(DiscardTrace));
					continue;
				}
				if (!K.TryAdvancePhase(OutError)) return false;
				OutDigest.ActionTrace.Add(FString::Printf(TEXT("P:%d:%d"), Active, static_cast<int32>(Phase)));
				continue;
			}

			if (Phase == EHeroKillTurnPhase::Play)
			{
				bool bActed = false;
				const TArray<int32> HandCopy = K.GetZones().GetHandCards(Active);
				TArray<int32> AliveEnemies;
				for (int32 s = 0; s < SeatCount; ++s)
				{
					if (s != Active && K.FindPlayer(s) && K.FindPlayer(s)->bAlive) AliveEnemies.Add(s);
				}
				for (int32 CId : HandCopy)
				{
					const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId);
					if (!C) continue;
					FString IgnErr;
					uint64 RootEv = 0ULL;
					if (C->CardId == TEXT("CARD_PEACH") && K.FindPlayer(Active)->CurrentHp < K.FindPlayer(Active)->MaxHp)
					{
						if (K.TryPlayPeachCard(Active, CId, { Active }, IgnErr))
						{
							OutDigest.ActionTrace.Add(FString::Printf(TEXT("H:%d:%d"), Active, CId));
							bActed = true; break;
						}
					}
					else if (C->CardId == TEXT("CARD_LIGHTNING"))
					{
						if (K.TryPlaceDelayedTrick(Active, Active, CId, TEXT("CARD_LIGHTNING"), true, IgnErr))
						{
							OutDigest.ActionTrace.Add(FString::Printf(TEXT("LT:%d:%d"), Active, CId));
							bActed = true; break;
						}
					}
					else if (C->CardId == TEXT("CARD_IMPRISON") && !AliveEnemies.IsEmpty())
					{
						const int32 T1 = AliveEnemies[DriverRng.NextUInt32() % static_cast<uint32>(AliveEnemies.Num())];
						if (K.TryPlaceDelayedTrick(Active, T1, CId, TEXT("CARD_IMPRISON"), false, IgnErr))
						{
							OutDigest.ActionTrace.Add(FString::Printf(TEXT("LI:%d:%d:%d"), Active, T1, CId));
							bActed = true; break;
						}
					}
					else if (C->CardId == TEXT("CARD_STRIKE") && !AliveEnemies.IsEmpty() && K.GetStrikesUsedThisTurn() == 0)
					{
						FHKStrikeActionInput In;
						In.AttackerSeat = Active;
						In.BackingCardIds = { CId };
						const int32 T1 = AliveEnemies[DriverRng.NextUInt32() % static_cast<uint32>(AliveEnemies.Num())];
						In.TargetSeats.Add(T1);
						if (Active == 0 && AliveEnemies.Num() >= 2 && (DriverRng.NextUInt32() % 2U == 0U))
						{
							for (int32 Cand : AliveEnemies) { if (Cand != T1) { In.TargetSeats.Add(Cand); break; } }
						}
						if (K.TryBeginStrike(In, RootEv, IgnErr))
						{
							FString StrikeTrace = FString::Printf(TEXT("S:%d:%d"), Active, CId);
							for (int32 Seat : In.TargetSeats) StrikeTrace += FString::Printf(TEXT(":%d"), Seat);
							OutDigest.ActionTrace.Add(MoveTemp(StrikeTrace));
							bActed = true; break;
						}
					}
				}
				if (!bActed)
				{
					if (!K.TryEndPlay(Active, OutError)) return false;
					OutDigest.ActionTrace.Add(FString::Printf(TEXT("E:%d"), Active));
				}
				continue;
			}

			if (!K.TryAdvancePhase(OutError)) return false;
			OutDigest.ActionTrace.Add(FString::Printf(TEXT("P:%d:%d"), Active, static_cast<int32>(Phase)));
		}

		if (K.GetOutcome() == EHKBattleOutcome::Faulted)
		{
			OutError = FString::Printf(TEXT("Seed=%llu 发生意外 Faulted: %s"), Seed, *K.GetDiagnostic().Reason);
			return false;
		}
		OutDigest.Outcome = K.GetOutcome();
		OutDigest.Steps = Steps;
		OutDigest.RoundNumber = K.GetRoundNumber();
		OutDigest.FactCount = K.GetPublishedFacts().Num();
		OutDigest.ShuffleDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		OutDigest.SkillDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		OutDigest.AiDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		OutDigest.LastMoveSeq = K.GetZones().GetLastMoveSeq();
		OutDigest.Deaths = K.CountFactsByMoment(EHKAtomicMoment::L09);
		OutDigest.EmptyHands = K.CountFactsByMoment(EHKAtomicMoment::M07);
		OutDigest.Judgments = K.CountFactsByMoment(EHKAtomicMoment::J04);
		OutDigest.SkipPhases = K.CountFactsByMoment(EHKAtomicMoment::T07);
		OutDigest.Recoveries = K.CountFactsByMoment(EHKAtomicMoment::H15);
		OutDigest.ThunderPasses = 0;
		TSet<uint64> PassedBatches;
		TArray<const FHKAtomicFactRecord*> Transfers;
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			if (F.ReasonTag != TEXT("ThunderPass") || F.Moment != EHKAtomicMoment::M03 || F.ToZone != EHeroKillCardZone::Judgment) continue;
			if (F.EntityCardIds.Num() != 1 || F.FromZone != EHeroKillCardZone::Judgment || F.FromOwnerSeat == F.ToOwnerSeat
				|| F.ToOwnerSeat < 0 || F.ToOwnerSeat >= SeatCount || PassedBatches.Contains(F.BusinessBatchId)
				|| K.GetZones().FindEntityCard(F.EntityCardIds[0])->CardId != TEXT("CARD_LIGHTNING"))
			{
				OutError = TEXT("雷传递批号、实体或新座位不符");
				return false;
			}
			PassedBatches.Add(F.BusinessBatchId);
			Transfers.Add(&F);
			++OutDigest.ThunderPasses;
			OutDigest.ActionTrace.Add(FString::Printf(TEXT("雷:%llu:%d:%d:%d"), F.BusinessBatchId, F.EntityCardIds[0], F.FromOwnerSeat, F.ToOwnerSeat));
		}
		int32 NextTransfer = 0;
		for (const auto& F : K.GetPublishedFacts())
		{
			if (F.Moment != EHKAtomicMoment::J11) continue;
			if (F.Participants.ActorSeat == F.Participants.AffectedSeat)
			{
				// 绕场留回只结清传递机会，不发生跨席移牌。
				const auto* Card = K.GetZones().FindEntityCard(static_cast<int32>(F.UnitIndex));
				if (!Card || Card->CardId != TEXT("CARD_LIGHTNING"))
				{
					OutError = TEXT("留回事实未指向原雷实体");
					return false;
				}
				continue;
			}
			if (!Transfers.IsValidIndex(NextTransfer))
			{
				OutError = TEXT("雷未传递却发布完成事实");
				return false;
			}
			const auto& Move = *Transfers[NextTransfer++];
			if (Move.FactId >= F.FactId || F.UnitIndex != static_cast<uint64>(Move.EntityCardIds[0])
				|| F.Participants.ActorSeat != Move.FromOwnerSeat || F.Participants.AffectedSeat != Move.ToOwnerSeat)
			{
				OutError = TEXT("延时传递完成事实与实际移牌不一致");
				return false;
			}
		}
		if (NextTransfer != Transfers.Num())
		{
			OutError = TEXT("雷传递后缺少 J11");
			return false;
		}
		OutDigest.FinalHps.Reset();
		for (int32 s = 0; s < SeatCount; ++s) OutDigest.FinalHps.Add(K.FindPlayer(s)->CurrentHp);
		return K.GetZones().VerifyConservation(OutError);
	}
}

// 1. 新内核综合模糊压测 + 确定性重放（覆盖死亡、跳阶段、多目标、嵌套、空手、判定、雷传递与恢复）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM6ComprehensiveFuzzReplayTest, "HeroKill.M6.Fuzz.MultiMechanismAndDeterministicReplay", HeroKillM6ScaleTests::Flags)
bool FHKM6ComprehensiveFuzzReplayTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM6ScaleTests;
	const int32 SeatCounts[] = { 2, 3, 4, 5, 7 };
	int32 AggDeaths = 0, AggEmpty = 0, AggJudge = 0, AggThunderPass = 0, AggSkipPhase = 0, AggRecov = 0, AggFinished = 0;
	for (int32 i = 0; i < 20; ++i)
	{
		const uint64 Seed = 66001ULL + static_cast<uint64>(i) * 131ULL;
		const int32 Seats = SeatCounts[i % UE_ARRAY_COUNT(SeatCounts)];
		FFuzzReplayDigest D1, D2;
		FString Err1, Err2;
		if (!TestTrue(FString::Printf(TEXT("首跑 Seed=%llu Seats=%d 无故障且守恒"), Seed, Seats), RunSingleNewKernelFuzz(Seed, Seats, D1, Err1)))
		{
			AddError(Err1);
			return false;
		}
		if (!TestTrue(FString::Printf(TEXT("重放 Seed=%llu Seats=%d 无故障且守恒"), Seed, Seats), RunSingleNewKernelFuzz(Seed, Seats, D2, Err2)))
		{
			AddError(Err2);
			return false;
		}
		TestTrue(FString::Printf(TEXT("Seed=%llu 同种子确定性重放(含三流、移牌序列与完整轨迹)完全一致"), Seed), D1 == D2);
		AggDeaths += D1.Deaths; AggEmpty += D1.EmptyHands; AggJudge += D1.Judgments;
		AggThunderPass += D1.ThunderPasses; AggSkipPhase += D1.SkipPhases; AggRecov += D1.Recoveries;
		if (D1.Outcome != EHKBattleOutcome::InProgress) ++AggFinished;
	}
	AddInfo(FString::Printf(TEXT("[M6 Comprehensive Fuzz] 20 seeds: Finished=%d, Deaths=%d, EmptyHands=%d, Judgments=%d, ThunderPasses=%d, SkipPhases=%d, Recoveries=%d"),
		AggFinished, AggDeaths, AggEmpty, AggJudge, AggThunderPass, AggSkipPhase, AggRecov));
	TestTrue(TEXT("20 种子综合 Fuzz 真实命中空手(M07)"), AggEmpty > 0);
	TestTrue(TEXT("20 种子综合 Fuzz 真实命中延时翻牌判定(J04)"), AggJudge > 0);
	TestTrue(TEXT("20 种子综合 Fuzz 真实命中手捧雷传递(PassThunder)"), AggThunderPass > 0);
	TestTrue(TEXT("20 种子综合 Fuzz 真实命中死亡或回复"), (AggDeaths + AggRecov) > 0);
	return true;
}

// 2. 新内核 10 万次实体守恒 + 生产写点与事件链对账 + 热路径零 UObject 分配验收
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM6HundredThousandConservationTest, "HeroKill.M6.Scale.HundredThousandConservationZeroUObject", HeroKillM6ScaleTests::Flags)
bool FHKM6HundredThousandConservationTest::RunTest(const FString& Parameters)
{
	// 经正式生产回合推进（CommitDrawCards + TryDiscardForTurn -> CommitCardMove + PublishAndPushWindow）分 10 局各 10000+ 移牌，累计 >= 100000 次生产写点移牌
	constexpr int32 NumBattles = 10;
	constexpr uint64 TargetMovesPerBattle = 10000ULL;
	uint64 TotalMoveSeqDelta = 0ULL;
	int64 TotalDrawFacts = 0;
	int64 TotalDiscardFacts = 0;
	int64 TotalReshuffleFacts = 0;
	int32 TotalCardsChecked = 0;

	const int32 UObjectBefore = GUObjectArray.GetObjectArrayNum();
	for (int32 b = 0; b < NumBattles; ++b)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = 610000ULL + static_cast<uint64>(b);
		Cfg.BattleSeed = 610000ULL + static_cast<uint64>(b);
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 1;
		Cfg.BaseDrawPerTurn = 1;
		Cfg.MaxRounds = 50000;
		Cfg.bStartInPlayPhase = false;
		Cfg.Deck.DeckId = TEXT("DECK_M6_100K");
		Cfg.Deck.Name = TEXT("M6 十万次生产写点守恒牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = true;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 20; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = TEXT("CARD_OTHER");
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 1;
			Seat.InitialHp = 1;
			Cfg.Seats.Add(Seat);
		}

		FHKBattleFlowKernel K;
		FString Err;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }

		const uint64 SeqStart = K.GetZones().GetLastMoveSeq();
		const int32 M06Start = K.CountFactsByMoment(EHKAtomicMoment::M06);
		const int32 M08Start = K.CountFactsByMoment(EHKAtomicMoment::M08);
		const int32 M11Start = K.CountFactsByMoment(EHKAtomicMoment::M11);
		const int32 M02Start = K.CountFactsByMoment(EHKAtomicMoment::M02);
		const int32 TotalCards = K.GetZones().GetTotalEntityCardCount();
		TotalCardsChecked = TotalCards;

		int32 StepGuard = 0;
		while ((K.GetZones().GetLastMoveSeq() - SeqStart) < TargetMovesPerBattle && K.GetOutcome() == EHKBattleOutcome::InProgress)
		{
			const int32 Active = K.GetTurnOwnerSeat();
			const EHeroKillTurnPhase Phase = K.GetPhase();
			if (Phase == EHeroKillTurnPhase::Play)
			{
				if (!K.TryEndPlay(Active, Err)) { AddError(Err); return false; }
			}
			else if (Phase == EHeroKillTurnPhase::Discard)
			{
				const TArray<int32>& Hand = K.GetZones().GetHandCards(Active);
				if (Hand.Num() > 1)
				{
					TArray<int32> Disc;
					for (int32 i = 0; i < Hand.Num() - 1; ++i) { Disc.Add(Hand[i]); }
					if (!K.TryDiscardForTurn(Active, Disc, Err)) { AddError(Err); return false; }
				}
				else
				{
					if (!K.TryAdvancePhase(Err)) { AddError(Err); return false; }
				}
			}
			else
			{
				if (!K.TryAdvancePhase(Err)) { AddError(Err); return false; }
			}

			++StepGuard;
			if ((StepGuard & 4095) == 0 && !K.GetZones().VerifyConservation(Err))
			{
				AddError(Err);
				return false;
			}
		}

		if (!TestTrue(TEXT("单局守恒"), K.GetZones().VerifyConservation(Err))) { AddError(Err); return false; }
		const uint64 BattleSeqDelta = K.GetZones().GetLastMoveSeq() - SeqStart;
		const int32 BattleM06 = K.CountFactsByMoment(EHKAtomicMoment::M06) - M06Start;
		const int32 BattleM08 = K.CountFactsByMoment(EHKAtomicMoment::M08) - M08Start;
		const int32 BattleM11 = K.CountFactsByMoment(EHKAtomicMoment::M11) - M11Start;
		const int32 BattleM02 = K.CountFactsByMoment(EHKAtomicMoment::M02) - M02Start;
		TestEqual(TEXT("单局实体总数守恒"), K.GetZones().GetTotalEntityCardCount(), TotalCards);
		// 生产写点事件链严格对账：每次摸牌发 M11+M06，每次弃牌发 M08+M06，因此 M06 == M11 + M08 且 M02 整批提交与 MoveSeq 一致
		TestEqual(TEXT("单局手牌变化(M06)与摸牌(M11)+弃牌(M08)严格对账"), BattleM06, BattleM11 + BattleM08);
		TestTrue(TEXT("单局生产写点均产生物理移动与批提交事件"), BattleM11 > 0 && BattleM08 > 0 && BattleM02 > 0);
		TotalMoveSeqDelta += BattleSeqDelta;
		TotalDrawFacts += BattleM11;
		TotalDiscardFacts += BattleM08;
		TotalReshuffleFacts += BattleM02;
	}
	const int32 UObjectAfter = GUObjectArray.GetObjectArrayNum();
	AddInfo(FString::Printf(TEXT("[M6 100k Production Conservation] MoveSeqDelta=%llu, M11(Draw)=%lld, M08(Discard)=%lld, M02(BatchCommit)=%lld, TotalCards=%d, UObjectDelta=%d"),
		TotalMoveSeqDelta, TotalDrawFacts, TotalDiscardFacts, TotalReshuffleFacts, TotalCardsChecked, UObjectAfter - UObjectBefore));
	TestTrue(TEXT("经生产写点完成 >= 100000 次实体移牌"), TotalMoveSeqDelta >= 100000ULL);
	TestTrue(TEXT("生产写点摸牌(M11)与弃牌(M08)全链记账非零且守恒"), TotalDrawFacts > 0 && TotalDiscardFacts > 0 && TotalReshuffleFacts > 0);
	TestEqual(TEXT("生产写点 10 万次循环零 UObject 分配"), UObjectAfter - UObjectBefore, 0);
	return true;
}

// 3. 新内核 10 万次概率 5σ 验收（经 FHKProbabilityRuntime + FHeroKillBattleRng 正式通道）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM6HundredThousandFiveSigmaTest, "HeroKill.M6.Scale.HundredThousandProbabilityFiveSigma", HeroKillM6ScaleTests::Flags)
bool FHKM6HundredThousandFiveSigmaTest::RunTest(const FString& Parameters)
{
	FHKProbabilityRuntime Prob;
	Prob.Reset();
	FHeroKillBattleRng Rng(650000ULL);

	FHKProbSourceSpec Spec;
	Spec.SourceInstanceId = 1ULL;
	Spec.SourceGeneration = 1U;
	Spec.OwnerSeat = 0;
	Spec.SkillId = TEXT("SK_M6_5SIGMA");
	Spec.Level = 1;
	Spec.HookKind = EHKProbHookKind::Empower;
	Spec.UnitKind = EHKProbUnitGranularity::PerCard;
	Spec.BasePermyriad = 3500; // 35.00%
	const TArray<FHKProbSourceSpec> BatchSources = { Spec };

	const int32 N = 100000;
	int32 Successes = 0;
	FString Err;
	TArray<FHKProbJudgmentRecord> NewRecs;
	const int32 UObjectBefore = GUObjectArray.GetObjectArrayNum();
	for (int32 i = 0; i < N; ++i)
	{
		FHKProbOpportunityContext Ctx;
		Ctx.OpportunityKey = FString::Printf(TEXT("M6_5S_%d"), i);
		Ctx.UnitId = static_cast<uint64>(i + 1);
		Ctx.AttackerSeat = 0;
		Ctx.DefenderSeat = 1;
		Ctx.bIsStrikeDamage = true;
		NewRecs.Reset();
		if (!Prob.EvaluateHookBatch(BatchSources, Ctx, Rng, NewRecs, Err))
		{
			AddError(Err);
			return false;
		}
		if (!NewRecs.IsEmpty() && NewRecs[0].bSuccess) ++Successes;
	}
	const int32 UObjectAfter = GUObjectArray.GetObjectArrayNum();

	// 理论均值 35000，标准差 sqrt(100000 * 0.35 * 0.65) ≈ 150.83，5σ ≈ 754.15 -> 合法区间 [34246, 35754]
	AddInfo(FString::Printf(TEXT("[M6 100k 5-Sigma] Trials=%d, BaseBp=3500, Hits=%d, Range=[34246, 35754], UObjectDelta=%d"),
		N, Successes, UObjectAfter - UObjectBefore));
	TestTrue(FString::Printf(TEXT("10 万次 35%% 命中数 %d 位于 5σ 区间 [34246, 35754]"), Successes), Successes >= 34246 && Successes <= 35754);
	FHeroKillFunnelKey Key;
	Key.SourceId = TEXT("SK_M6_5SIGMA");
	Key.Level = 1;
	Key.JudgmentUnit = FHKProbabilityRuntime::FormatUnitLabel(EHKProbUnitGranularity::PerCard);
	Key.FinalThreshold = 3500;
	const FHeroKillFunnelCounts* Counts = Prob.GetFunnel().Find(Key);
	TestTrue(TEXT("自然分母精确 100000"), Counts != nullptr && Counts->NaturalJudgments == static_cast<int64>(N));
	TestEqual(TEXT("概率热路径零 UObject 分配"), UObjectAfter - UObjectBefore, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
