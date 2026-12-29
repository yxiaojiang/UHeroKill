// 版权与工程归属：HeroKill
// 职责：Step 19B / M6 原例 69 随机行为不变量模糊测试（严格恢复 21ded6f 双席原 PCG 流号 199 驱动策略 + 保留原有多席 30 局独立回归；涵盖全层非顶层帧快照、拒绝零变更与合法恢复、驱动抽数与局内三流分列及同核双跑确定性）。
// 依赖：AutomationTest、HeroKillS19BFuzzSupport.h。
// 生命周期边界：纯内存无头模糊与不变量回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillS19BFuzzSupport.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS19BFuzzKernelInternal
{
	/** 运行原例 69 双席原 PCG 驱动单局（严格复现 21ded6f L609～817）。 */
	static FFuzzMatchSummary RunOriginalDualSeatMatch(
		const FHeroKillGameDataSnapshot& Snapshot,
		const FHeroKillDeckDefinition& DemoDeck,
		uint64 MatchSeed,
		int32 MaxRounds,
		uint64 BattleId,
		FFuzzProbeCounters& InOutProbes)
	{
		FFuzzMatchSummary Out;
		FHKBattleFlowKernel K;
		FString Err;
		const FHKBattleFlowStartConfig Config = MakeFuzzConfig(Snapshot, DemoDeck, MatchSeed, 2, MaxRounds, true, BattleId);
		if (!K.TryStart(Config, Err) || !CheckEquipment(K, Config, Err))
		{
			Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
			Out.FailureDetail = FString::Printf(TEXT("双席开局失败: %s"), *Err);
			return Out;
		}
		const int32 TotalCards = K.GetZones().GetTotalEntityCardCount();
		auto CheckPost = [&](int32 StepNo, bool& bDone) -> bool
		{
			bDone = false;
			if (K.GetOutcome() == EHKBattleOutcome::Faulted)
			{
				Out.Category = (K.GetDiagnostic().Code == EHKFaultCode::BudgetExceeded)
					? EFuzzOutcomeCategory::BudgetExceeded
					: EFuzzOutcomeCategory::DeadlockOrFault;
				Out.FailureDetail = FString::Printf(TEXT("步 %d 故障: %s"), StepNo, *K.GetDiagnostic().Reason);
				bDone = true;
				return false;
			}
			FString InvErr;
			if (K.GetZones().GetTotalEntityCardCount() != TotalCards || !K.GetZones().VerifyConservation(InvErr) || !CheckEquipment(K, Config, InvErr))
			{
				Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
				Out.FailureDetail = FString::Printf(TEXT("步 %d 不变量破坏: %s"), StepNo, *InvErr);
				bDone = true;
				return false;
			}
			if (K.GetOutcome() != EHKBattleOutcome::InProgress)
			{
				// 终局后立即追加终局后操作探针，验证拒绝且全栈/牌区/三流零突变。
				const FString PreTerm = SnapshotKernel(K, 2);
				FString PostErr;
				const bool bPostOk = K.TryAdvancePhase(PostErr) || K.TryEndPlay(0, PostErr);
				++InOutProbes.PostOutcomeProbeCount;
				Out.ActionLog.Add(TEXT("Probe:PostOutcomeAdvance"));
				if (bPostOk || SnapshotKernel(K, 2) != PreTerm)
				{
					Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Out.FailureDetail = FString::Printf(TEXT("步 %d 终局后操作未零突变拒绝"), StepNo);
					bDone = true;
					return false;
				}
				Out.Category = EFuzzOutcomeCategory::NormalOutcome;
				bDone = true;
			}
			return true;
		};

		bool bEarlyDone = false;
		if (!CheckPost(0, bEarlyDone) || bEarlyDone)
		{
			Out.FinalOutcome = K.GetOutcome();
			Out.FinalSnapshot = SnapshotKernel(K, 2);
			return Out;
		}

		// 原例驱动 PCG：MatchSeed ^ 0xA5A5A5A5A5A5A5A5ULL，流号 199，独立于局内 Shuffle/Skill/AI 三流。
		FHeroKillPcg32 DriverRng(MatchSeed ^ 0xA5A5A5A5A5A5A5A5ULL, 199ULL);
		bool bPendingRejectedRestore = false;
		uint64 RejectedOpenSeq = 0ULL;
		uint64 RejectedParentEv = 0ULL;

		constexpr int32 MaxSteps = 500;
		for (int32 Step = 0; Step < MaxSteps; ++Step)
		{
			Out.StepsExecuted = Step + 1;
			const uint32 Roll100 = DrawUniform(DriverRng, 100U);
			if (Roll100 < 30U)
			{
				const FString Before = SnapshotKernel(K, 2);
				FString ProbeErr;
				bool bAccepted = false;
				if (K.HasOpenRequest())
				{
					const uint64 CurSeq = K.GetOpenRequest().RequestSeq;
					const int32 CurResp = K.GetOpenRequest().ResponderSeat;
					const uint32 Sub = DrawUniform(DriverRng, 3U);
					int32 PlayableId = 0, PlayableTgt = INDEX_NONE;
					FString PlayableKey;
					if (Sub == 2U && TryPickActivePlayableCard(K, Snapshot, K.GetTurnOwnerSeat(), PlayableId, PlayableKey, PlayableTgt))
					{
						int32 DummyTgt = INDEX_NONE;
						bAccepted = TryPlayDemoCard(K, Snapshot.CardsById.FindChecked(PlayableKey), K.GetTurnOwnerSeat(), PlayableId, 1 - K.GetTurnOwnerSeat(), DummyTgt, ProbeErr);
						if (!bAccepted && !ProbeErr.Contains(TEXT("挂起")))
						{
							Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Out.FailureDetail = FString::Printf(TEXT("步 %d 挂起插牌拒绝原因不符: %s"), Step + 1, *ProbeErr);
							return Out;
						}
						++InOutProbes.PlayDuringPendingProbeCount;
						Out.ActionLog.Add(FString::Printf(TEXT("Probe:PlayDuringPending(S%d,E=%d)"), K.GetTurnOwnerSeat(), PlayableId));
					}
					else if (Sub == 1U)
					{
						FHKFlowDecisionSubmission WrongSeat = BuildOriginalLegalResponse(K, Snapshot, DriverRng);
						WrongSeat.ResponderSeat = 1 - CurResp;
						bAccepted = K.SubmitDecision(WrongSeat, ProbeErr);
						++InOutProbes.WrongSeatProbeCount;
						Out.ActionLog.Add(FString::Printf(TEXT("Probe:WrongSeatResp(R=%d)"), WrongSeat.ResponderSeat));
					}
					else
					{
						FHKFlowDecisionSubmission Stale = BuildOriginalLegalResponse(K, Snapshot, DriverRng);
						Stale.RequestSeq = CurSeq + 99ULL;
						bAccepted = K.SubmitDecision(Stale, ProbeErr);
						++InOutProbes.StaleSeqProbeCount;
						Out.ActionLog.Add(FString::Printf(TEXT("Probe:StaleSeq(Seq=%llu)"), Stale.RequestSeq));
					}
					if (!bAccepted && SnapshotKernel(K, 2) == Before && K.GetFrameStackDepth() >= 2)
					{
						bPendingRejectedRestore = true;
						RejectedOpenSeq = CurSeq;
						RejectedParentEv = K.GetTopFrameParentEventId();
					}
				}
				else
				{
					const int32 WrongSeat = 1 - K.GetTurnOwnerSeat();
					bAccepted = K.TryEndPlay(WrongSeat, ProbeErr);
					++InOutProbes.WrongSeatProbeCount;
					++InOutProbes.WrongEndPlayCount;
					Out.ActionLog.Add(FString::Printf(TEXT("Probe:WrongSeatEndPlay(S%d)"), WrongSeat));
				}
				if (bAccepted || SnapshotKernel(K, 2) != Before)
				{
					Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Out.FailureDetail = FString::Printf(TEXT("步 %d 非法探针未拒绝或破坏全层快照零变更"), Step + 1);
					return Out;
				}
				bool bDone = false;
				if (!CheckPost(Step + 1, bDone) || bDone)
				{
					Out.FinalOutcome = K.GetOutcome();
					Out.DriverDraws = DriverRng.GetRawDrawsConsumed();
					InOutProbes.DriverDraws += Out.DriverDraws;
					Out.ShuffleDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
					Out.SkillDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
					Out.AiDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
					Out.FinalSnapshot = SnapshotKernel(K, 2);
					return Out;
				}
				continue;
			}

			// 70% 合法推进分支
			if (K.HasOpenRequest())
			{
				if (K.GetFrameStackDepth() >= 2) ++Out.NestedHits;
				const uint64 CurSeq = K.GetOpenRequest().RequestSeq;
				const FHKFlowDecisionSubmission Resp = BuildOriginalLegalResponse(K, Snapshot, DriverRng);
				FString RespErr;
				if (!K.SubmitDecision(Resp, RespErr))
				{
					Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Out.FailureDetail = FString::Printf(TEXT("步 %d 挂起请求合法响应失败: %s"), Step + 1, *RespErr);
					return Out;
				}
				if (bPendingRejectedRestore && CurSeq == RejectedOpenSeq)
				{
					// 拒绝非顶层帧请求后紧接原号合法提交，确认未残留旧号且栈/父帧正常向前推进或结清。
					if (K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == RejectedOpenSeq)
					{
						Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
						Out.FailureDetail = FString::Printf(TEXT("步 %d 合法提交后仍滞留旧请求序号 %llu (父 %llu)"), Step + 1, RejectedOpenSeq, RejectedParentEv);
						return Out;
					}
					++InOutProbes.NestedNonTopVerifiedCount;
					bPendingRejectedRestore = false;
				}
				++InOutProbes.LegalProgressCount;
				Out.ActionLog.Add(FString::Printf(TEXT("Resp:k=%d(R=%d,acc=%d,C=%d,Tok=%llu)"),
					static_cast<int32>(Resp.Kind), Resp.ResponderSeat, Resp.bAccept ? 1 : 0, Resp.ChosenEntityCardId, Resp.ChosenToken));
			}
			else
			{
				const int32 Seat = K.GetTurnOwnerSeat();
				const int32 Opponent = 1 - Seat;
				const EHeroKillTurnPhase Phase = K.GetPhase();
				if (Phase == EHeroKillTurnPhase::Play)
				{
					const TArray<int32> Hand = K.GetZones().GetHandCards(Seat);
					bool bPlayed = false;
					if (Hand.Num() > 0 && DrawUniform(DriverRng, 100U) < 75U)
					{
						const int32 StartIdx = static_cast<int32>(DrawUniform(DriverRng, static_cast<uint32>(Hand.Num())));
						for (int32 Offset = 0; Offset < Hand.Num(); ++Offset)
						{
							const int32 CardId = Hand[(StartIdx + Offset) % Hand.Num()];
							const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CardId);
							const FHeroKillCardDefinition* Def = C ? Snapshot.CardsById.Find(C->CardId) : nullptr;
							if (!Def || !Def->bEnabled) continue;
							int32 TgtSeat = INDEX_NONE;
							FString PlayErr;
							if (TryPlayDemoCard(K, *Def, Seat, CardId, Opponent, TgtSeat, PlayErr))
							{
								bPlayed = true;
								++InOutProbes.LegalProgressCount;
								Out.ActionLog.Add(FString::Printf(TEXT("Play:%s(S%d,E=%d,T=%d)"), *Def->CardId, Seat, CardId, TgtSeat));
								break;
							}
						}
					}
					if (!bPlayed)
					{
						if (!K.TryEndPlay(Seat, Err))
						{
							Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Out.FailureDetail = FString::Printf(TEXT("步 %d 结束出牌失败: %s"), Step + 1, *Err);
							return Out;
						}
						++InOutProbes.LegalProgressCount;
						Out.ActionLog.Add(FString::Printf(TEXT("EndPlay(S%d)"), Seat));
					}
				}
				else if (Phase == EHeroKillTurnPhase::Discard)
				{
					const TArray<int32> Hand = K.GetZones().GetHandCards(Seat);
					const int32 Limit = K.GetHandLimit(Seat);
					if (Hand.Num() > Limit)
					{
						TArray<int32> Disc;
						TArray<FString> DiscStrs;
						const int32 Excess = Hand.Num() - Limit;
						for (int32 i = 0; i < Excess; ++i)
						{
							Disc.Add(Hand[i]);
							DiscStrs.Add(FString::FromInt(Hand[i]));
						}
						if (!K.TryDiscardForTurn(Seat, Disc, Err))
						{
							Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Out.FailureDetail = FString::Printf(TEXT("步 %d 弃牌失败: %s"), Step + 1, *Err);
							return Out;
						}
						++InOutProbes.LegalProgressCount;
						Out.ActionLog.Add(FString::Printf(TEXT("Discard(S%d,Ids=%s)"), Seat, *FString::Join(DiscStrs, TEXT("|"))));
					}
					else
					{
						if (!K.TryAdvancePhase(Err))
						{
							Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Out.FailureDetail = FString::Printf(TEXT("步 %d 弃牌直过失败: %s"), Step + 1, *Err);
							return Out;
						}
						++InOutProbes.LegalProgressCount;
						Out.ActionLog.Add(FString::Printf(TEXT("Advance(S%d,Discard)"), Seat));
					}
				}
				else
				{
					if (!K.TryAdvancePhase(Err))
					{
						Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
						Out.FailureDetail = FString::Printf(TEXT("步 %d 推进阶段失败: %s"), Step + 1, *Err);
						return Out;
					}
					++InOutProbes.LegalProgressCount;
					Out.ActionLog.Add(FString::Printf(TEXT("Advance(S%d,P%u)"), Seat, static_cast<uint32>(Phase)));
				}
			}

			bool bDone = false;
			if (!CheckPost(Step + 1, bDone) || bDone)
			{
				Out.FinalOutcome = K.GetOutcome();
				Out.Equipped = K.CountFactsByMoment(EHKAtomicMoment::M14);
				Out.Removed = K.CountFactsByMoment(EHKAtomicMoment::M13);
				Out.Deaths = K.CountFactsByMoment(EHKAtomicMoment::L09);
				Out.Skips = K.CountFactsByMoment(EHKAtomicMoment::T07) + K.CountFactsByMoment(EHKAtomicMoment::T10);
				Out.EmptyHands = K.CountFactsByMoment(EHKAtomicMoment::M07);
				Out.Judgments = K.CountFactsByMoment(EHKAtomicMoment::J04);
				Out.Recoveries = K.CountFactsByMoment(EHKAtomicMoment::H15);
				Out.DriverDraws = DriverRng.GetRawDrawsConsumed();
				InOutProbes.DriverDraws += Out.DriverDraws;
				Out.ShuffleDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
				Out.SkillDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
				Out.AiDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
				Out.FinalSnapshot = SnapshotKernel(K, 2);
				return Out;
			}
		}

		Out.Category = EFuzzOutcomeCategory::TruncatedByStepCap;
		Out.FinalOutcome = K.GetOutcome();
		Out.Equipped = K.CountFactsByMoment(EHKAtomicMoment::M14);
		Out.Removed = K.CountFactsByMoment(EHKAtomicMoment::M13);
		Out.Deaths = K.CountFactsByMoment(EHKAtomicMoment::L09);
		Out.Skips = K.CountFactsByMoment(EHKAtomicMoment::T07) + K.CountFactsByMoment(EHKAtomicMoment::T10);
		Out.EmptyHands = K.CountFactsByMoment(EHKAtomicMoment::M07);
		Out.Judgments = K.CountFactsByMoment(EHKAtomicMoment::J04);
		Out.Recoveries = K.CountFactsByMoment(EHKAtomicMoment::H15);
		Out.DriverDraws = DriverRng.GetRawDrawsConsumed();
		InOutProbes.DriverDraws += Out.DriverDraws;
		Out.ShuffleDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		Out.SkillDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		Out.AiDraws = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		Out.FinalSnapshot = SnapshotKernel(K, 2);
		return Out;
	}

	/** 保留原有多席（2/3/4/3/5 席、含空手与伤后监听）独立随机动作压测单局。 */
	static FFuzzMatchSummary RunMultiSeatMatch(
		const FHeroKillGameDataSnapshot& Snapshot,
		const FHeroKillDeckDefinition& DemoDeck,
		uint64 MatchSeed,
		int32 SeatCount,
		int32 MaxRounds,
		FFuzzProbeCounters& InOutProbes)
	{
		FFuzzMatchSummary Out;
		FHKBattleFlowKernel K;
		FString Err;
		const auto Config = MakeFuzzConfig(Snapshot, DemoDeck, MatchSeed, SeatCount, MaxRounds, false, 0ULL);
		if (!K.TryStart(Config, Err) || !CheckEquipment(K, Config, Err))
		{
			Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
			Out.FailureDetail = FString::Printf(TEXT("多席开局失败: %s"), *Err);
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
				if (K.TestOnly_GetFrameStackKinds().Num() >= 2) ++Out.NestedHits;
				const FString PreSnap = SnapshotKernel(K, SeatCount);
				const uint64 CurSeq = K.GetOpenRequest().RequestSeq;
				const int32 Resp = K.GetOpenRequest().ResponderSeat;
				FString IgnErr;
				{
					FHKFlowDecisionSubmission Stale = HKLoadoutParity::Reply(K, false);
					Stale.RequestSeq = (LastSeenSeq > 0ULL && LastSeenSeq != CurSeq) ? LastSeenSeq : (CurSeq + 77ULL);
					if (K.SubmitDecision(Stale, IgnErr) || SnapshotKernel(K, SeatCount) != PreSnap)
					{
						Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
						Out.FailureDetail = TEXT("多席过期序号探针未零突变拒绝");
						return Out;
					}
					++InOutProbes.StaleSeqProbeCount;
				}
				{
					FHKFlowDecisionSubmission WrongSeat = HKLoadoutParity::Reply(K, false);
					WrongSeat.ResponderSeat = (Resp + 1) % SeatCount;
					if (K.SubmitDecision(WrongSeat, IgnErr) || SnapshotKernel(K, SeatCount) != PreSnap)
					{
						Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
						Out.FailureDetail = TEXT("多席错席探针未零突变拒绝");
						return Out;
					}
					++InOutProbes.WrongSeatProbeCount;
				}
				const int32 Active = K.GetTurnOwnerSeat();
				const auto* P = K.FindPlayer(Active);
				if (P && P->bAlive && K.GetPhase() == EHeroKillTurnPhase::Play)
				{
					for (int32 Id : K.GetZones().GetHandCards(Active))
					{
						const auto* Card = K.GetZones().FindEntityCard(Id);
						bool bAccepted = false;
						IgnErr.Reset();
						if (Config.EquipRulesByCardId.Contains(Card->CardId)) bAccepted = K.TryPlayEquipment(Active, Id, IgnErr);
						else if (Card->CardId == TEXT("CARD_DEMO_PEACH") && P->CurrentHp < P->MaxHp) bAccepted = K.TryPlayPeachCard(Active, Id, { Active }, IgnErr);
						else if (Card->CardId == TEXT("CARD_DEMO_DRAW_TWO"))
						{
							FHKTrickActionInput Trick;
							Trick.ActorSeat = Active;
							Trick.Kind = EHKTrickKind::NormalDraw;
							Trick.EffectiveCardId = Card->CardId;
							Trick.BackingCardIds = { Id };
							Trick.TargetSeats = { Active };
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
							Strike.BackingCardIds = { Id };
							Strike.TargetSeats = { Target };
							uint64 Event = 0;
							bAccepted = K.TryBeginStrike(Strike, Event, IgnErr);
						}
						else continue;
						if (bAccepted || !IgnErr.Contains(TEXT("挂起")) || SnapshotKernel(K, SeatCount) != PreSnap)
						{
							Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Out.FailureDetail = TEXT("多席挂起插牌拒绝或状态不符: ") + IgnErr;
							return Out;
						}
						Out.ActionLog.Add(FString::Printf(TEXT("PendingPlay:seat=%d:card=%d:seq=%llu"), Active, Id, CurSeq));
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
					const auto* Equip = Options.FindByPredicate([](const auto& Option) { return Option.Zone == EHeroKillCardZone::Equipment && Option.bPublicCard; });
					Sub.ChosenToken = Equip ? Equip->OpaqueToken : Options[0].OpaqueToken;
				}
				else if (Kind == EHKFlowRequestKind::StrikeDodge && (NextRand() % 2 == 0))
				{
					for (int32 CId : K.GetZones().GetHandCards(Resp))
						if (const auto* C = K.GetZones().FindEntityCard(CId); C && C->CardId == TEXT("CARD_DEMO_DODGE")) { Sub.bAccept = true; Sub.ChosenEntityCardId = CId; break; }
				}
				else if (Kind == EHKFlowRequestKind::DyingRescue && (NextRand() % 2 == 0))
				{
					for (int32 CId : K.GetZones().GetHandCards(Resp))
						if (const auto* C = K.GetZones().FindEntityCard(CId); C && C->CardId == TEXT("CARD_DEMO_PEACH")) { Sub.bAccept = true; Sub.ChosenEntityCardId = CId; break; }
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
				if (!K.SubmitDecision(Sub, Err))
				{
					Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Out.FailureDetail = FString::Printf(TEXT("多席合法应答失败: %s"), *Err);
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
					Out.FailureDetail = TEXT("多席错席结束出牌未零变更拒绝");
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
						if (K.FindPlayer(T) && K.FindPlayer(T)->bAlive) AliveTargets.Add(T);
					}
					for (int32 CId : Hand)
					{
						const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId);
						if (!C) continue;
						uint64 Ev = 0ULL; FString TryErr;
						if (Config.EquipRulesByCardId.Contains(C->CardId) && K.TryPlayEquipment(Actor, CId, TryErr))
						{
							bActed = true; Out.ActionLog.Add(FString::Printf(TEXT("Equip:seat=%d:card=%d"), Actor, CId)); break;
						}
						if (C->CardId == TEXT("CARD_DEMO_STRIKE") && !AliveTargets.IsEmpty())
						{
							FHKStrikeActionInput In;
							In.AttackerSeat = Actor; In.BackingCardIds = { CId };
							const int32 T1 = AliveTargets[NextRand() % static_cast<uint32>(AliveTargets.Num())];
							In.TargetSeats.Add(T1);
							if (Actor == 0 && AliveTargets.Num() >= 2)
								for (int32 Cand : AliveTargets) { if (Cand != T1) { In.TargetSeats.Add(Cand); break; } }
							if (K.TryBeginStrike(In, Ev, TryErr))
							{
								bActed = true; if (In.TargetSeats.Num() >= 2) ++Out.MultiTargets;
								Out.ActionLog.Add(FString::Printf(TEXT("Strike:seat=%d:card=%d:n=%d"), Actor, CId, In.TargetSeats.Num())); break;
							}
						}
						else if (C->CardId == TEXT("CARD_DEMO_PEACH") && K.TryPlayPeachCard(Actor, CId, { Actor }, TryErr))
						{
							bActed = true; Out.ActionLog.Add(FString::Printf(TEXT("Peach:seat=%d:card=%d"), Actor, CId)); break;
						}
						else if (C->CardId == TEXT("CARD_DEMO_DRAW_TWO"))
						{
							FHKTrickActionInput TIn;
							TIn.ActorSeat = Actor; TIn.Kind = EHKTrickKind::NormalDraw;
							TIn.EffectiveCardId = C->CardId; TIn.BackingCardIds = { CId };
							TIn.TargetSeats = { Actor }; TIn.Amount = 2;
							if (K.TryBeginTrick(TIn, Ev, TryErr)) { bActed = true; Out.ActionLog.Add(FString::Printf(TEXT("TrickDraw:seat=%d:card=%d"), Actor, CId)); break; }
						}
						else if (C->CardId == TEXT("CARD_DEMO_DELAY_SKIP") && !AliveTargets.IsEmpty())
						{
							const int32 T1 = AliveTargets[NextRand() % static_cast<uint32>(AliveTargets.Num())];
							if (K.TryPlaceDelayedTrick(Actor, T1, CId, C->CardId, false, TryErr))
							{
								bActed = true; Out.ActionLog.Add(FString::Printf(TEXT("DelaySkip:seat=%d:card=%d:tgt=%d"), Actor, CId, T1)); break;
							}
						}
					}
				}
				else if (Roll == 4)
				{
					FHKJudgmentInput JIn; JIn.JudgeSeat = Actor; JIn.RequiredColor = EHeroKillCardColor::Red;
					uint64 Ev = 0ULL; FString TryErr;
					if (K.TryBeginJudgment(JIn, Ev, TryErr)) { bActed = true; Out.ActionLog.Add(FString::Printf(TEXT("Judge:seat=%d"), Actor)); }
				}
				if (!bActed)
				{
					if (!K.TryEndPlay(Actor, Err)) { Out.Category = EFuzzOutcomeCategory::DeadlockOrFault; Out.FailureDetail = TEXT("EndPlay 失败: ") + Err; return Out; }
					Out.ActionLog.Add(FString::Printf(TEXT("EndPlay:seat=%d"), Actor));
				}
				++InOutProbes.LegalProgressCount;
			}
			else if (K.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Actor = K.GetTurnOwnerSeat();
				const TArray<int32>& Hand = K.GetZones().GetHandCards(Actor);
				const int32 Limit = K.FindPlayer(Actor) ? K.GetHandLimit(Actor) : 0;
				if (Hand.Num() > Limit)
				{
					TArray<int32> Disc;
					for (int32 i = 0; i < Hand.Num() - Limit; ++i) Disc.Add(Hand[i]);
					if (!K.TryDiscardForTurn(Actor, Disc, Err)) { Out.Category = EFuzzOutcomeCategory::DeadlockOrFault; Out.FailureDetail = TEXT("Discard 失败: ") + Err; return Out; }
					Out.ActionLog.Add(FString::Printf(TEXT("Discard:seat=%d:n=%d"), Actor, Disc.Num()));
				}
				if (!K.TryAdvancePhase(Err)) { Out.Category = EFuzzOutcomeCategory::DeadlockOrFault; Out.FailureDetail = TEXT("弃牌推进失败: ") + Err; return Out; }
				++InOutProbes.LegalProgressCount;
			}
			else
			{
				if (!K.TryAdvancePhase(Err)) { Out.Category = EFuzzOutcomeCategory::DeadlockOrFault; Out.FailureDetail = TEXT("阶段推进失败: ") + Err; return Out; }
				++InOutProbes.LegalProgressCount;
			}

			if (K.GetZones().GetTotalEntityCardCount() != TotalCards || !K.GetZones().VerifyConservation(Err) || !CheckEquipment(K, Config, Err))
			{
				Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
				Out.FailureDetail = FString::Printf(TEXT("多席实体守恒失败: %s"), *Err);
				return Out;
			}
		}

		Out.FinalOutcome = K.GetOutcome();
		if (Out.FinalOutcome == EHKBattleOutcome::Faulted)
		{
			Out.Category = (K.GetDiagnostic().Code == EHKFaultCode::BudgetExceeded) ? EFuzzOutcomeCategory::BudgetExceeded : EFuzzOutcomeCategory::DeadlockOrFault;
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
			const FString TermSnap = SnapshotKernel(K, SeatCount);
			FString IgnErr;
			if (K.TryAdvancePhase(IgnErr) || K.TryEndPlay(0, IgnErr) || SnapshotKernel(K, SeatCount) != TermSnap)
			{
				Out.Category = EFuzzOutcomeCategory::DeadlockOrFault;
				Out.FailureDetail = TEXT("多席终局后操作未零突变拒绝");
				return Out;
			}
			++InOutProbes.PostOutcomeProbeCount;
		}
		Out.Equipped = K.CountFactsByMoment(EHKAtomicMoment::M14);
		Out.Removed = K.CountFactsByMoment(EHKAtomicMoment::M13);
		Out.Deaths = K.CountFactsByMoment(EHKAtomicMoment::L09);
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
	if (!TestTrue(TEXT("压测应成功加载默认演示快照"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) return false;
	const FHeroKillGameDataSnapshot& Snapshot = *Loaded.Snapshot;
	TArray<FHeroKillDeckDefinition> Decks;
	Snapshot.DecksById.GenerateValueArray(Decks);
	if (!TestTrue(TEXT("演示快照应至少包含一副牌表"), Decks.Num() > 0)) return false;
	if (!TestTrue(TEXT("双席演示英雄齐备"), Snapshot.HeroesById.Num() >= 2)) return false;
	const FHeroKillDeckDefinition& DemoDeck = Decks[0];

	const uint64 BaseSeeds[3] = { 20261213ULL, 20261214ULL, 20261215ULL };
	const int32 SeatCounts[5] = { 2, 3, 4, 3, 5 };

	// 第一部分：原例 69 双席原 PCG（流号 199）30 局与同核双跑确定性
	int32 OrigNormal = 0, OrigGroupATrunc = 0, OrigGroupBTrunc = 0, OrigBudget = 0, OrigFault = 0;
	int32 OrigEquips = 0, OrigRemovals = 0, OrigDeaths = 0, OrigSkips = 0, OrigJudges = 0, OrigRecovs = 0, OrigNested = 0;
	uint64 OrigShuffle = 0ULL, OrigSkill = 0ULL, OrigAi = 0ULL;
	FFuzzProbeCounters OrigProbes;

	// 第二部分：保留原有多席（2/3/4/3/5 席）30 局独立结果
	int32 MultiNormal = 0, MultiGroupATrunc = 0, MultiGroupBTrunc = 0, MultiBudget = 0, MultiFault = 0;
	int32 MultiDeaths = 0, MultiSkips = 0, MultiTargets = 0, MultiNested = 0, MultiEmpty = 0, MultiJudges = 0, MultiRecovs = 0;
	FFuzzProbeCounters MultiProbes;

	int32 GlobalIdx = 0;
	for (int32 SeedGroup = 0; SeedGroup < 3; ++SeedGroup)
	{
		const uint64 BaseSeed = BaseSeeds[SeedGroup];
		for (int32 MatchIndex = 0; MatchIndex < 10; ++MatchIndex, ++GlobalIdx)
		{
			const uint64 MatchSeed = BaseSeed ^ (static_cast<uint64>(MatchIndex + 1) * 0x9E3779B97F4A7C15ULL);
			const bool bGroupA = (GlobalIdx < 20);
			const int32 MaxRounds = bGroupA ? 12 : Snapshot.MaxRounds;
			const uint64 BattleId = 199000ULL + static_cast<uint64>(MatchIndex) + (BaseSeed % 1000ULL) * 100ULL;

			FFuzzProbeCounters ReplayOrigProbes;
			const FFuzzMatchSummary Orig = RunOriginalDualSeatMatch(Snapshot, DemoDeck, MatchSeed, MaxRounds, BattleId, OrigProbes);
			const FFuzzMatchSummary OrigReplay = RunOriginalDualSeatMatch(Snapshot, DemoDeck, MatchSeed, MaxRounds, BattleId, ReplayOrigProbes);
			switch (Orig.Category)
			{
			case EFuzzOutcomeCategory::NormalOutcome: ++OrigNormal; break;
			case EFuzzOutcomeCategory::TruncatedByStepCap: if (bGroupA) ++OrigGroupATrunc; else ++OrigGroupBTrunc; break;
			case EFuzzOutcomeCategory::BudgetExceeded: ++OrigBudget; break;
			default: ++OrigFault; break;
			}
			if (Orig.Category == EFuzzOutcomeCategory::BudgetExceeded
				|| Orig.Category == EFuzzOutcomeCategory::DeadlockOrFault
				|| (bGroupA && Orig.Category == EFuzzOutcomeCategory::TruncatedByStepCap))
			{
				AddError(FString::Printf(TEXT("原双席69失败 BaseSeed=%llu MatchIndex=%d MatchSeed=%llu Step=%d Cat=%s Detail=%s"),
					BaseSeed, MatchIndex, MatchSeed, Orig.StepsExecuted, OutcomeCategoryName(Orig.Category), *Orig.FailureDetail));
			}
			TestEqual(TEXT("原双席69双跑结局类别一致"), static_cast<int32>(OrigReplay.Category), static_cast<int32>(Orig.Category));
			TestEqual(TEXT("原双席69双跑终局枚举一致"), static_cast<int32>(OrigReplay.FinalOutcome), static_cast<int32>(Orig.FinalOutcome));
			TestEqual(TEXT("原双席69双跑步数一致"), OrigReplay.StepsExecuted, Orig.StepsExecuted);
			TestEqual(TEXT("原双席69双跑动作轨迹一致"), OrigReplay.ActionLog, Orig.ActionLog);
			TestEqual(TEXT("原双席69双跑终态全层快照一致"), OrigReplay.FinalSnapshot, Orig.FinalSnapshot);
			TestEqual(TEXT("原双席69双跑驱动PCG抽数一致"), OrigReplay.DriverDraws, Orig.DriverDraws);
			TestEqual(TEXT("原双席69双跑Shuffle流一致"), OrigReplay.ShuffleDraws, Orig.ShuffleDraws);
			TestEqual(TEXT("原双席69双跑Skill流一致"), OrigReplay.SkillDraws, Orig.SkillDraws);
			TestEqual(TEXT("原双席69双跑AI流一致"), OrigReplay.AiDraws, Orig.AiDraws);
			OrigEquips += Orig.Equipped; OrigRemovals += Orig.Removed;
			OrigDeaths += Orig.Deaths; OrigSkips += Orig.Skips;
			OrigJudges += Orig.Judgments; OrigRecovs += Orig.Recoveries; OrigNested += Orig.NestedHits;
			OrigShuffle += Orig.ShuffleDraws; OrigSkill += Orig.SkillDraws; OrigAi += Orig.AiDraws;

			const int32 Seats = bGroupA ? (2 + (GlobalIdx % 2)) : SeatCounts[GlobalIdx % UE_ARRAY_COUNT(SeatCounts)];
			const FFuzzMatchSummary Multi = RunMultiSeatMatch(Snapshot, DemoDeck, MatchSeed, Seats, MaxRounds, MultiProbes);
			FFuzzProbeCounters MultiReplayProbes;
			const FFuzzMatchSummary MultiReplay = RunMultiSeatMatch(Snapshot, DemoDeck, MatchSeed, Seats, MaxRounds, MultiReplayProbes);
			switch (Multi.Category)
			{
			case EFuzzOutcomeCategory::NormalOutcome: ++MultiNormal; break;
			case EFuzzOutcomeCategory::TruncatedByStepCap: if (bGroupA) ++MultiGroupATrunc; else ++MultiGroupBTrunc; break;
			case EFuzzOutcomeCategory::BudgetExceeded: ++MultiBudget; break;
			default: ++MultiFault; break;
			}
			if (Multi.Category == EFuzzOutcomeCategory::BudgetExceeded
				|| Multi.Category == EFuzzOutcomeCategory::DeadlockOrFault
				|| (bGroupA && Multi.Category == EFuzzOutcomeCategory::TruncatedByStepCap))
			{
				AddError(FString::Printf(TEXT("多席Fuzz失败 BaseSeed=%llu MatchIndex=%d MatchSeed=%llu Step=%d Cat=%s Detail=%s"),
					BaseSeed, MatchIndex, MatchSeed, Multi.StepsExecuted, OutcomeCategoryName(Multi.Category), *Multi.FailureDetail));
			}
			TestEqual(FString::Printf(TEXT("多席 Seed %llu 复跑结局一致"), MatchSeed), static_cast<int32>(MultiReplay.Category), static_cast<int32>(Multi.Category));
			TestEqual(FString::Printf(TEXT("多席 Seed %llu 复跑终局一致"), MatchSeed), static_cast<int32>(MultiReplay.FinalOutcome), static_cast<int32>(Multi.FinalOutcome));
			TestEqual(FString::Printf(TEXT("多席 Seed %llu 复跑步数一致"), MatchSeed), MultiReplay.StepsExecuted, Multi.StepsExecuted);
			TestEqual(FString::Printf(TEXT("多席 Seed %llu 复跑动作一致"), MatchSeed), MultiReplay.ActionLog, Multi.ActionLog);
			TestEqual(FString::Printf(TEXT("多席 Seed %llu 复跑终态一致"), MatchSeed), MultiReplay.FinalSnapshot, Multi.FinalSnapshot);
			TestEqual(FString::Printf(TEXT("多席 Seed %llu Shuffle一致"), MatchSeed), MultiReplay.ShuffleDraws, Multi.ShuffleDraws);
			TestEqual(FString::Printf(TEXT("多席 Seed %llu Skill一致"), MatchSeed), MultiReplay.SkillDraws, Multi.SkillDraws);
			TestEqual(FString::Printf(TEXT("多席 Seed %llu AI一致"), MatchSeed), MultiReplay.AiDraws, Multi.AiDraws);
			MultiDeaths += Multi.Deaths; MultiSkips += Multi.Skips; MultiTargets += Multi.MultiTargets;
			MultiNested += Multi.NestedHits; MultiEmpty += Multi.EmptyHands; MultiJudges += Multi.Judgments; MultiRecovs += Multi.Recoveries;
		}
	}

	const int32 OrigTrunc = OrigGroupATrunc + OrigGroupBTrunc;
	TestEqual(TEXT("原双席69 30局合计等于30"), OrigNormal + OrigTrunc + OrigBudget + OrigFault, 30);
	TestEqual(TEXT("原双席69 BudgetExceeded=0"), OrigBudget, 0);
	TestEqual(TEXT("原双席69 DeadlockOrFault=0"), OrigFault, 0);
	TestEqual(TEXT("原双席69 A组前20局零截断"), OrigGroupATrunc, 0);
	TestTrue(TEXT("原双席69 五类必测探针全命中"),
		OrigProbes.LegalProgressCount > 0 && OrigProbes.StaleSeqProbeCount > 0
		&& OrigProbes.WrongSeatProbeCount > 0 && OrigProbes.PlayDuringPendingProbeCount > 0
		&& OrigProbes.PostOutcomeProbeCount > 0);
	TestTrue(TEXT("原双席69 真实装卸"), OrigEquips > 0 && OrigRemovals > 0);

	const int32 MultiTrunc = MultiGroupATrunc + MultiGroupBTrunc;
	TestEqual(TEXT("多席 30局合计等于30"), MultiNormal + MultiTrunc + MultiBudget + MultiFault, 30);
	TestEqual(TEXT("多席 BudgetExceeded=0"), MultiBudget, 0);
	TestEqual(TEXT("多席 DeadlockOrFault=0"), MultiFault, 0);
	TestEqual(TEXT("多席 A组前20局零截断"), MultiGroupATrunc, 0);
	TestTrue(TEXT("多席 必测探针全命中"),
		MultiProbes.LegalProgressCount > 0 && MultiProbes.StaleSeqProbeCount > 0
		&& MultiProbes.WrongSeatProbeCount > 0 && MultiProbes.WrongEndPlayCount > 0
		&& MultiProbes.PlayDuringPendingProbeCount > 0 && MultiProbes.PostOutcomeProbeCount > 0);
	TestTrue(TEXT("多席 真实命中死亡/多目标/空手/判定机制"), MultiDeaths > 0 && MultiTargets > 0 && MultiEmpty > 0 && MultiJudges > 0);

	AddInfo(FString::Printf(
		TEXT("[Orig69-PCG199] Normal=%d Trunc=%d(A=%d,B=%d) Budget=%d Fault=%d | Rng(Driver=%llu, Shuffle=%llu, Skill=%llu, AI=%llu) | Probes(Legal=%d, Stale=%d, WrongSeat=%d, WrongEnd=%d, PendingPlay=%d, PostOut=%d, NonTopRestore=%d) | Hits(Equip=%d, Rem=%d, Death=%d, Skip=%d, Judge=%d, Recov=%d, Nested=%d)"),
		OrigNormal, OrigTrunc, OrigGroupATrunc, OrigGroupBTrunc, OrigBudget, OrigFault,
		OrigProbes.DriverDraws, OrigShuffle, OrigSkill, OrigAi,
		OrigProbes.LegalProgressCount, OrigProbes.StaleSeqProbeCount, OrigProbes.WrongSeatProbeCount,
		OrigProbes.WrongEndPlayCount, OrigProbes.PlayDuringPendingProbeCount, OrigProbes.PostOutcomeProbeCount, OrigProbes.NestedNonTopVerifiedCount,
		OrigEquips, OrigRemovals, OrigDeaths, OrigSkips, OrigJudges, OrigRecovs, OrigNested));

	AddInfo(FString::Printf(
		TEXT("[MultiSeat-30] Normal=%d Trunc=%d(A=%d,B=%d) Budget=%d Fault=%d | Probes(Legal=%d, Stale=%d, WrongSeat=%d, WrongEnd=%d, PendingPlay=%d, PostOut=%d) | Hits(Death=%d, Skip=%d, Multi=%d, Nested=%d, Empty=%d, Judge=%d, Recov=%d)"),
		MultiNormal, MultiTrunc, MultiGroupATrunc, MultiGroupBTrunc, MultiBudget, MultiFault,
		MultiProbes.LegalProgressCount, MultiProbes.StaleSeqProbeCount, MultiProbes.WrongSeatProbeCount,
		MultiProbes.WrongEndPlayCount, MultiProbes.PlayDuringPendingProbeCount, MultiProbes.PostOutcomeProbeCount,
		MultiDeaths, MultiSkips, MultiTargets, MultiNested, MultiEmpty, MultiJudges, MultiRecovs));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
