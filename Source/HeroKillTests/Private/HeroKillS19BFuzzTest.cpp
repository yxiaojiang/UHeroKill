// 版权与工程归属：HeroKill
// 职责：实现 Step 19B 30 局固定种子无头随机动作回归门禁 HeroKill.S19B.Fuzz.RandomActionsInvariant。
// 依赖：HeroKillCore、HeroKillData、PCG32 与 UE 自动化测试框架。
// 生命周期边界：仅在 Editor 测试模块运行，每步动作后核验终态/守恒/装备派生/零变更探针，并逐一复跑全部 30 个固定种子。

#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Probability/HeroKillPcg32.h"
#include "StaticData/HeroKillGameDataLoader.h"

namespace HeroKillS19BFuzzInternal
{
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

	/** 完整状态快照，用于断言非法探针拒绝前后全部牌区顺序、事件帧、请求内容、状态与随机流 100% 零变更。 */
	struct FBattleInvariantSnapshot
	{
		int32 Seat0Hp = 0;
		int32 Seat1Hp = 0;
		bool bSeat0Alive = false;
		bool bSeat1Alive = false;
		int32 Seat0CompletedTurns = 0;
		int32 Seat1CompletedTurns = 0;
		int32 Seat0PerTurnCounter = 0;
		int32 Seat1PerTurnCounter = 0;
		TArray<FString> Seat0Statuses;
		TArray<FString> Seat1Statuses;

		int32 ActiveSeat = -1;
		EHeroKillTurnPhase Phase = EHeroKillTurnPhase::None;
		EHeroKillMatchOutcome Outcome = EHeroKillMatchOutcome::None;
		bool bInternalFaulted = false;
		int32 RoundCount = 0;
		int32 CompletedRounds = 0;
		int32 OperationEventCount = 0;
		bool bOperationActive = false;
		int32 PostDamageCount = 0;
		int32 DeathAssignCount = 0;
		bool bDying = false;
		bool bSkipPlay = false;
		int32 InputHistoryCount = 0;

		// 完整事件帧栈
		TArray<FString> EventFrames;

		// 完整挂起请求内容
		bool bOpenRequest = false;
		uint64 OpenBattleId = 0ULL;
		uint64 OpenSeq = 0ULL;
		EHeroKillRequestKind OpenKind = EHeroKillRequestKind::None;
		int32 OpenResponderSeat = -1;
		uint64 OpenSourceEventId = 0ULL;
		int32 OpenTargetSeat = -1;
		TArray<FString> OpenAllowedActions;
		TArray<FString> OpenCandidates;

		// 全七大区域完整实体序列（含顺序）
		TArray<int32> DrawPile;
		TArray<int32> DiscardPile;
		TArray<int32> RemovedPile;
		TArray<int32> SettlementPile;
		TArray<int32> Seat0Hand;
		TArray<int32> Seat1Hand;
		TArray<int32> Seat0Equip;
		TArray<int32> Seat1Equip;
		TArray<int32> Seat0Judge;
		TArray<int32> Seat1Judge;

		// 三路随机流消费步数
		uint64 ShuffleDraws = 0ULL;
		uint64 SkillDraws = 0ULL;
		uint64 AiDraws = 0ULL;

		static TArray<FString> CaptureStatuses(const FHeroKillPlayerState* P)
		{
			TArray<FString> Out;
			if (P != nullptr)
			{
				for (const FHeroKillOngoingStatus& St : P->OngoingStatuses)
				{
					Out.Add(FString::Printf(TEXT("%s:%d:%d"), *St.StatusId, St.StackCount, St.bExpiresAtTurnEnd ? 1 : 0));
				}
			}
			return Out;
		}

		static FBattleInvariantSnapshot Capture(const FHeroKillBattle& B)
		{
			FBattleInvariantSnapshot S;
			const FHeroKillPlayerState* P0 = B.FindPlayer(0);
			const FHeroKillPlayerState* P1 = B.FindPlayer(1);
			S.Seat0Hp = P0->CurrentHp;
			S.Seat1Hp = P1->CurrentHp;
			S.bSeat0Alive = P0->bAlive;
			S.bSeat1Alive = P1->bAlive;
			S.Seat0CompletedTurns = P0->CompletedTurnCount;
			S.Seat1CompletedTurns = P1->CompletedTurnCount;
			S.Seat0PerTurnCounter = P0->PerTurnCounter;
			S.Seat1PerTurnCounter = P1->PerTurnCounter;
			S.Seat0Statuses = CaptureStatuses(P0);
			S.Seat1Statuses = CaptureStatuses(P1);

			S.ActiveSeat = B.GetActiveSeat();
			S.Phase = B.GetPhase();
			S.Outcome = B.GetMatchOutcome();
			S.bInternalFaulted = B.IsInternalFaulted();
			S.RoundCount = B.GetRoundCount();
			S.CompletedRounds = B.GetCompletedRounds();
			S.OperationEventCount = B.GetOperationEventCount();
			S.bOperationActive = B.IsOperationActive();
			S.PostDamageCount = B.GetPostDamageDispatchCount();
			S.DeathAssignCount = B.GetDeathOutcomeAssignmentCount();
			S.bDying = B.IsDying();
			S.bSkipPlay = B.ShouldSkipPlayThisTurn();
			S.InputHistoryCount = B.GetInputHistory().Num();

			const int32 FrameCount = B.GetEventCount();
			S.EventFrames.Reserve(FrameCount);
			for (int32 i = 0; i < FrameCount; ++i)
			{
				if (const FHeroKillEventFrame* F = B.GetEventFrame(i))
				{
					S.EventFrames.Add(FString::Printf(
						TEXT("%llu:%llu:%d:%d"),
						F->EventId,
						F->ParentEventId,
						F->ResumeCursor,
						F->bSuspended ? 1 : 0));
				}
			}

			if (const FHeroKillDecisionRequest* Req = B.GetOpenRequest())
			{
				S.bOpenRequest = true;
				S.OpenBattleId = Req->BattleId;
				S.OpenSeq = Req->RequestSeq;
				S.OpenKind = Req->Kind;
				S.OpenResponderSeat = Req->ResponderSeat;
				S.OpenSourceEventId = Req->SourceEventId;
				S.OpenTargetSeat = Req->TargetSeat;
				S.OpenAllowedActions = Req->AllowedActions;
				for (const FHeroKillSelectCandidate& Cand : Req->SelectCandidates)
				{
					S.OpenCandidates.Add(FString::Printf(
						TEXT("%u:%d:%d"),
						static_cast<uint32>(Cand.Zone),
						Cand.HandOpaqueToken,
						Cand.PublicEntityCardId));
				}
			}

			const FHeroKillCardZoneManager& Z = B.GetZones();
			S.DrawPile = Z.GetDrawPile();
			S.DiscardPile = Z.GetDiscardPile();
			S.RemovedPile = Z.GetRemovedPile();
			S.SettlementPile = Z.GetSettlementPile();
			S.Seat0Hand = Z.GetHandCards(0);
			S.Seat1Hand = Z.GetHandCards(1);
			S.Seat0Equip = Z.GetAllEquipmentCards(0);
			S.Seat1Equip = Z.GetAllEquipmentCards(1);
			S.Seat0Judge = Z.GetJudgmentCards(0);
			S.Seat1Judge = Z.GetJudgmentCards(1);

			S.ShuffleDraws = B.GetRng().GetShuffleStream().GetRawDrawsConsumed();
			S.SkillDraws = B.GetRng().GetSkillStream().GetRawDrawsConsumed();
			S.AiDraws = B.GetRng().GetAiStream().GetRawDrawsConsumed();
			return S;
		}

		bool Equals(const FBattleInvariantSnapshot& Other) const
		{
			return Seat0Hp == Other.Seat0Hp
				&& Seat1Hp == Other.Seat1Hp
				&& bSeat0Alive == Other.bSeat0Alive
				&& bSeat1Alive == Other.bSeat1Alive
				&& Seat0CompletedTurns == Other.Seat0CompletedTurns
				&& Seat1CompletedTurns == Other.Seat1CompletedTurns
				&& Seat0PerTurnCounter == Other.Seat0PerTurnCounter
				&& Seat1PerTurnCounter == Other.Seat1PerTurnCounter
				&& Seat0Statuses == Other.Seat0Statuses
				&& Seat1Statuses == Other.Seat1Statuses
				&& ActiveSeat == Other.ActiveSeat
				&& Phase == Other.Phase
				&& Outcome == Other.Outcome
				&& bInternalFaulted == Other.bInternalFaulted
				&& RoundCount == Other.RoundCount
				&& CompletedRounds == Other.CompletedRounds
				&& OperationEventCount == Other.OperationEventCount
				&& bOperationActive == Other.bOperationActive
				&& PostDamageCount == Other.PostDamageCount
				&& DeathAssignCount == Other.DeathAssignCount
				&& bDying == Other.bDying
				&& bSkipPlay == Other.bSkipPlay
				&& InputHistoryCount == Other.InputHistoryCount
				&& EventFrames == Other.EventFrames
				&& bOpenRequest == Other.bOpenRequest
				&& OpenBattleId == Other.OpenBattleId
				&& OpenSeq == Other.OpenSeq
				&& OpenKind == Other.OpenKind
				&& OpenResponderSeat == Other.OpenResponderSeat
				&& OpenSourceEventId == Other.OpenSourceEventId
				&& OpenTargetSeat == Other.OpenTargetSeat
				&& OpenAllowedActions == Other.OpenAllowedActions
				&& OpenCandidates == Other.OpenCandidates
				&& DrawPile == Other.DrawPile
				&& DiscardPile == Other.DiscardPile
				&& RemovedPile == Other.RemovedPile
				&& SettlementPile == Other.SettlementPile
				&& Seat0Hand == Other.Seat0Hand
				&& Seat1Hand == Other.Seat1Hand
				&& Seat0Equip == Other.Seat0Equip
				&& Seat1Equip == Other.Seat1Equip
				&& Seat0Judge == Other.Seat0Judge
				&& Seat1Judge == Other.Seat1Judge
				&& ShuffleDraws == Other.ShuffleDraws
				&& SkillDraws == Other.SkillDraws
				&& AiDraws == Other.AiDraws;
		}
	};

	/** 30 局累计探针覆盖统计。 */
	struct FFuzzProbeCounters
	{
		int32 LegalProgressCount = 0;
		int32 StaleSeqProbeCount = 0;
		int32 WrongSeatProbeCount = 0;
		int32 PlayDuringPendingProbeCount = 0;
		int32 PostOutcomeProbeCount = 0;
	};

	/** 单局运行摘要与复现信息。 */
	struct FFuzzMatchSummary
	{
		EFuzzOutcomeCategory Category = EFuzzOutcomeCategory::DeadlockOrFault;
		EHeroKillMatchOutcome FinalOutcome = EHeroKillMatchOutcome::None;
		int32 StepsExecuted = 0;
		TArray<FString> ActionLog;
		FString FailureDetail;
	};

	/** 使用无偏拒绝采样抽取 [0, Bound) 内的均匀整数。 */
	static uint32 DrawUniform(FHeroKillPcg32& Rng, uint32 Bound)
	{
		uint32 Val = 0U;
		Rng.TryNextUniform(static_cast<uint64>(Bound), Val);
		return Val;
	}

	/** 校验全区实体牌总量守恒且无一牌两区。 */
	static bool CheckCardConservation(const FHeroKillBattle& Battle, int32 ExpectedTotal, FString& OutError)
	{
		TSet<int32> Seen;
		auto Collect = [&](const TArray<int32>& List) -> bool
		{
			for (const int32 Id : List)
			{
				if (Seen.Contains(Id))
				{
					OutError = FString::Printf(TEXT("检测到实体牌 %d 同时出现在两个区域"), Id);
					return false;
				}
				Seen.Add(Id);
			}
			return true;
		};
		const FHeroKillCardZoneManager& Z = Battle.GetZones();
		if (!Collect(Z.GetDrawPile())
			|| !Collect(Z.GetDiscardPile())
			|| !Collect(Z.GetRemovedPile())
			|| !Collect(Z.GetSettlementPile())
			|| !Collect(Z.GetHandCards(0))
			|| !Collect(Z.GetHandCards(1))
			|| !Collect(Z.GetAllEquipmentCards(0))
			|| !Collect(Z.GetAllEquipmentCards(1))
			|| !Collect(Z.GetJudgmentCards(0))
			|| !Collect(Z.GetJudgmentCards(1)))
		{
			return false;
		}
		if (Seen.Num() != ExpectedTotal)
		{
			OutError = FString::Printf(TEXT("实体牌总数守恒破坏：实际 %d != 预期 %d"), Seen.Num(), ExpectedTotal);
			return false;
		}
		return true;
	}

	/** 校验装备区全部子槽派生属性（攻击范围、进攻/防御距离修正与基础距离）与 GetDistance 一致。 */
	static bool CheckEquipmentConsistency(const FHeroKillBattle& Battle, FString& OutError)
	{
		auto SumDistanceDeltaInSlot = [&](int32 Seat, EHeroKillEquipmentSlot Slot) -> int32
		{
			int32 Delta = 0;
			const int32 CardId = Battle.GetZones().GetEquipmentCardInSlot(Seat, Slot);
			if (CardId > 0)
			{
				const FHeroKillEntityCard* E = Battle.GetZones().FindEntityCard(CardId);
				const FHeroKillCardDefinition* D = E ? Battle.FindCardDefinition(E->CardId) : nullptr;
				if (D != nullptr)
				{
					for (const FHeroKillEffectSpec& Eff : D->Effects)
					{
						int32 Val = 0;
						if (Eff.HandlerId == TEXT("EFF_STAT_DISTANCE_OFFSET")
							&& Eff.Params.Contains(TEXT("DistanceDelta"))
							&& Eff.Params[TEXT("DistanceDelta")].TryGetInt(Val))
						{
							Delta += Val;
						}
					}
				}
			}
			return Delta;
		};

		for (int32 Attacker = 0; Attacker <= 1; ++Attacker)
		{
			const int32 Defender = 1 - Attacker;
			const FHeroKillDistanceInput Derived = FHeroKillEquipmentPlay::GetDistance(Battle, Attacker, Defender);

			int32 ExpectedRange = 1;
			const int32 WeaponId = Battle.GetZones().GetEquipmentCardInSlot(Attacker, EHeroKillEquipmentSlot::Weapon);
			if (WeaponId > 0)
			{
				const FHeroKillEntityCard* E = Battle.GetZones().FindEntityCard(WeaponId);
				const FHeroKillCardDefinition* D = E ? Battle.FindCardDefinition(E->CardId) : nullptr;
				if (D != nullptr)
				{
					for (const FHeroKillEffectSpec& Eff : D->Effects)
					{
						int32 Val = 0;
						if (Eff.HandlerId == TEXT("EFF_STAT_ATTACK_RANGE") && Eff.Params.Contains(TEXT("AttackRange"))
							&& Eff.Params[TEXT("AttackRange")].TryGetInt(Val) && Val > 0)
						{
							ExpectedRange = Val;
						}
					}
				}
			}
			const int32 ExpectedOffMod = SumDistanceDeltaInSlot(Attacker, EHeroKillEquipmentSlot::OffensiveHorse);
			const int32 ExpectedDefMod = SumDistanceDeltaInSlot(Defender, EHeroKillEquipmentSlot::DefensiveHorse);

			if (Derived.BaseDistance != 1)
			{
				OutError = FString::Printf(TEXT("座位 %d->%d 基础距离异常：%d"), Attacker, Defender, Derived.BaseDistance);
				return false;
			}
			if (Derived.AttackRange != ExpectedRange)
			{
				OutError = FString::Printf(TEXT("座位 %d 武器攻击范围不一致：实际 %d != 预期 %d"), Attacker, Derived.AttackRange, ExpectedRange);
				return false;
			}
			if (Derived.OffensiveModifier != ExpectedOffMod)
			{
				OutError = FString::Printf(TEXT("座位 %d 进攻距离修正不一致：实际 %d != 预期 %d"), Attacker, Derived.OffensiveModifier, ExpectedOffMod);
				return false;
			}
			if (Derived.DefensiveModifier != ExpectedDefMod)
			{
				OutError = FString::Printf(TEXT("座位 %d 防御距离修正不一致：实际 %d != 预期 %d"), Defender, Derived.DefensiveModifier, ExpectedDefMod);
				return false;
			}
		}
		return true;
	}

	/** 构造一条合法响应，确保挂起请求存在时必定可推进。 */
	static FHeroKillResponse BuildLegalResponse(const FHeroKillBattle& Battle, const FHeroKillDecisionRequest& Req, FHeroKillPcg32& DriverRng)
	{
		FHeroKillResponse Resp;
		Resp.BattleId = Req.BattleId;
		Resp.RequestSeq = Req.RequestSeq;
		Resp.ResponderSeat = Req.ResponderSeat;
		Resp.Kind = Req.Kind;

		if (Req.Kind == EHeroKillRequestKind::SelectTargetCard && Req.SelectCandidates.Num() > 0)
		{
			const int32 PickIdx = static_cast<int32>(DrawUniform(DriverRng, static_cast<uint32>(Req.SelectCandidates.Num())));
			const FHeroKillSelectCandidate& Cand = Req.SelectCandidates[PickIdx];
			Resp.ChosenAction = TEXT("SelectCard");
			Resp.TargetZone = Cand.Zone;
			Resp.TargetSlotOrEntityId = (Cand.Zone == EHeroKillCardZone::Hand) ? Cand.HandOpaqueToken : Cand.PublicEntityCardId;
			return Resp;
		}
		if (Req.Kind == EHeroKillRequestKind::StrikeDefend)
		{
			// 50% 概率尝试交合法闪，否则 Pass。
			if ((DriverRng.NextUInt32() & 1U) == 0U)
			{
				for (const int32 CardId : Battle.GetZones().GetHandCards(Req.ResponderSeat))
				{
					const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(CardId);
					if (C != nullptr && C->CardId == TEXT("CARD_DEMO_DODGE"))
					{
						Resp.ChosenAction = TEXT("Defend");
						Resp.EntityCardId = CardId;
						return Resp;
					}
				}
			}
			Resp.ChosenAction = TEXT("Pass");
			return Resp;
		}
		if (Req.Kind == EHeroKillRequestKind::DyingRescue)
		{
			const TArray<FString> RescueIds = Battle.GetSharedRescueCardIds();
			for (const int32 CardId : Battle.GetZones().GetHandCards(Req.ResponderSeat))
			{
				const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(CardId);
				if (C != nullptr && RescueIds.Contains(C->CardId))
				{
					Resp.ChosenAction = TEXT("Rescue");
					Resp.EntityCardId = CardId;
					return Resp;
				}
			}
			Resp.ChosenAction = TEXT("Pass");
			return Resp;
		}
		if (Req.Kind == EHeroKillRequestKind::SkillConfirm)
		{
			Resp.ChosenAction = TEXT("Decline");
			return Resp;
		}
		if (Req.Kind == EHeroKillRequestKind::TrickNullify)
		{
			Resp.ChosenAction = TEXT("Resolve");
			return Resp;
		}
		Resp.ChosenAction = Req.AllowedActions.Num() > 0 ? Req.AllowedActions[0] : TEXT("Pass");
		return Resp;
	}

	/** 从行动方手牌中寻找一张在出牌阶段原本可主动打出的实体牌，供“挂起中插牌”探针使用。 */
	static bool TryPickActivePlayableCard(
		const FHeroKillBattle& Battle,
		int32 ActiveSeat,
		int32& OutEntityCardId,
		TArray<int32>& OutTargets)
	{
		OutEntityCardId = 0;
		OutTargets.Reset();
		if (ActiveSeat != 0 && ActiveSeat != 1)
		{
			return false;
		}
		const int32 Opponent = 1 - ActiveSeat;
		for (const int32 CardId : Battle.GetZones().GetHandCards(ActiveSeat))
		{
			const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(CardId);
			const FHeroKillCardDefinition* Def = C ? Battle.FindCardDefinition(C->CardId) : nullptr;
			if (Def == nullptr || !Def->bEnabled)
			{
				continue;
			}
			if (Def->Timing != TEXT("PlayPhase") && Def->Timing != TEXT("PlayPhaseOrDying"))
			{
				continue;
			}
			OutEntityCardId = CardId;
			if (Def->MinTargets == 1)
			{
				OutTargets.Add(Def->CardId == TEXT("CARD_DEMO_PEACH") ? ActiveSeat : Opponent);
			}
			return true;
		}
		return false;
	}

	/** 格式化最近若干步动作用于失败诊断输出。 */
	static FString FormatRecentActions(const TArray<FString>& Log)
	{
		const int32 Start = FMath::Max(0, Log.Num() - 8);
		TArray<FString> Tail;
		for (int32 i = Start; i < Log.Num(); ++i)
		{
			Tail.Add(Log[i]);
		}
		return FString::Join(Tail, TEXT(" -> "));
	}

	/** 在每步动作后统一评估故障、预算、守恒、装备一致与正常终局（含第 500 步终局并执行终局后探针）。 */
	static bool EvaluatePostActionState(
		FHeroKillBattle& Battle,
		int32 TotalCards,
		int32 StepIndex,
		FFuzzProbeCounters& InOutCounters,
		FFuzzMatchSummary& InOutSummary,
		bool& bOutFinished)
	{
		bOutFinished = false;
		if (Battle.IsInternalFaulted())
		{
			InOutSummary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
			InOutSummary.FailureDetail = FString::Printf(TEXT("步 %d 进入内部故障：%s"), StepIndex, *Battle.GetInternalFaultReason());
			bOutFinished = true;
			return false;
		}
		if (Battle.GetMatchOutcome() == EHeroKillMatchOutcome::BudgetExceeded)
		{
			InOutSummary.Category = EFuzzOutcomeCategory::BudgetExceeded;
			InOutSummary.FinalOutcome = EHeroKillMatchOutcome::BudgetExceeded;
			InOutSummary.FailureDetail = FString::Printf(TEXT("步 %d 意外触发 BudgetExceeded"), StepIndex);
			bOutFinished = true;
			return false;
		}
		FString InvErr;
		if (!CheckCardConservation(Battle, TotalCards, InvErr) || !CheckEquipmentConsistency(Battle, InvErr))
		{
			InOutSummary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
			InOutSummary.FailureDetail = FString::Printf(TEXT("步 %d 不变量破坏：%s"), StepIndex, *InvErr);
			bOutFinished = true;
			return false;
		}
		if (Battle.GetMatchOutcome() != EHeroKillMatchOutcome::None)
		{
			// 到达正常终局后，立即追加一次“终局后操作”探针，断言拒绝且完整状态快照零变更。
			const FBattleInvariantSnapshot PrePostOp = FBattleInvariantSnapshot::Capture(Battle);
			FString PostErr;
			const bool bPostAccepted = Battle.TryAdvancePhase(PostErr);
			const FBattleInvariantSnapshot PostPostOp = FBattleInvariantSnapshot::Capture(Battle);
			++InOutCounters.PostOutcomeProbeCount;
			InOutSummary.ActionLog.Add(TEXT("Probe:PostOutcomeAdvance"));
			if (bPostAccepted || !PrePostOp.Equals(PostPostOp))
			{
				InOutSummary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
				InOutSummary.FailureDetail = FString::Printf(TEXT("步 %d 终局后操作未被拒绝或破坏了终局零变更锁定"), StepIndex);
				bOutFinished = true;
				return false;
			}
			InOutSummary.Category = EFuzzOutcomeCategory::NormalOutcome;
			InOutSummary.FinalOutcome = Battle.GetMatchOutcome();
			bOutFinished = true;
			return true;
		}
		return true;
	}

	/** 运行单局固定种子随机动作回归（70% 合法推进 + 30% 非法探针 + 终局后探针）。 */
	static FFuzzMatchSummary RunSingleMatch(
		const FHeroKillGameDataSnapshot& Snapshot,
		const FHeroKillDeckDefinition& Deck,
		uint64 BaseSeed,
		int32 MatchIndex,
		uint64 MatchSeed,
		int32 MaxRoundsOverride,
		FFuzzProbeCounters& InOutCounters)
	{
		FFuzzMatchSummary Summary;
		FHeroKillBattleStartRequest Start;
		Start.BattleId = 199000ULL + static_cast<uint64>(MatchIndex) + (BaseSeed % 1000ULL) * 100ULL;
		Start.BattleSeed = MatchSeed;
		Start.RuleSetId = Snapshot.RuleSetId;
		Start.ContentVersion = Snapshot.ContentVersion;
		Start.CardsById = Snapshot.CardsById;
		Start.SkillsById = Snapshot.SkillsById;
		Start.Deck = Deck;
		Start.Deck.bShuffle = true;
		Start.OpeningCardsPerSeat = Snapshot.InitialHandSize;
		Start.DrawPerTurn = Snapshot.DrawPerTurn;
		Start.MaxRounds = MaxRoundsOverride;
		Start.EventStackBudget = Snapshot.EventStackBudget;

		// 取演示快照中的前两位英雄（或兜底测试英雄）。
		TArray<FHeroKillHeroDefinition> Heroes;
		Snapshot.HeroesById.GenerateValueArray(Heroes);
		Heroes.Sort([](const FHeroKillHeroDefinition& A, const FHeroKillHeroDefinition& B) { return A.HeroId < B.HeroId; });
		Start.Seat0Hero = Heroes[0];
		Start.Seat1Hero = Heroes.Num() > 1 ? Heroes[1] : Heroes[0];

		FHeroKillBattle Battle;
		FString Error;
		if (!Battle.TryStart(Start, Error))
		{
			Summary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
			Summary.FailureDetail = FString::Printf(TEXT("开局失败：%s"), *Error);
			return Summary;
		}
		const int32 TotalCards = Deck.ExpectedTotalCount;
		{
			bool bFinished = false;
			if (!EvaluatePostActionState(Battle, TotalCards, 0, InOutCounters, Summary, bFinished) || bFinished)
			{
				return Summary;
			}
		}

		FHeroKillPcg32 DriverRng(MatchSeed ^ 0xA5A5A5A5A5A5A5A5ULL, 199ULL);

		constexpr int32 MaxSteps = 500;
		for (int32 Step = 0; Step < MaxSteps; ++Step)
		{
			Summary.StepsExecuted = Step + 1;

			// 30% 概率注入非法探针（过期序号 / 错座位 / 挂起中真实出牌插牌），校验拒绝且完整状态快照零变更。
			const uint32 Roll100 = DrawUniform(DriverRng, 100U);
			if (Roll100 < 30U)
			{
				const FBattleInvariantSnapshot Before = FBattleInvariantSnapshot::Capture(Battle);
				FString ProbeErr;
				bool bProbeAccepted = false;
				if (const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest())
				{
					const uint32 Sub = DrawUniform(DriverRng, 3U);
					int32 PlayableCardId = 0;
					TArray<int32> PlayableTargets;
					if (Sub == 2U && TryPickActivePlayableCard(Battle, Battle.GetActiveSeat(), PlayableCardId, PlayableTargets))
					{
						bProbeAccepted = FHeroKillCardPlayDispatcher::TryPlayCard(
							Battle,
							Battle.GetActiveSeat(),
							PlayableCardId,
							PlayableTargets,
							ProbeErr);
						if (!bProbeAccepted && !ProbeErr.Contains(TEXT("待响应请求")))
						{
							Summary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Summary.FailureDetail = FString::Printf(TEXT("步 %d 挂起插牌拒绝原因不符：%s"), Step + 1, *ProbeErr);
							return Summary;
						}
						++InOutCounters.PlayDuringPendingProbeCount;
						Summary.ActionLog.Add(FString::Printf(TEXT("Probe:PlayDuringPending(S%d,E=%d)"), Battle.GetActiveSeat(), PlayableCardId));
					}
					else if (Sub == 1U)
					{
						FHeroKillResponse WrongSeat = BuildLegalResponse(Battle, *Open, DriverRng);
						WrongSeat.ResponderSeat = 1 - Open->ResponderSeat;
						bProbeAccepted = Battle.TrySubmitResponse(WrongSeat, ProbeErr);
						++InOutCounters.WrongSeatProbeCount;
						Summary.ActionLog.Add(FString::Printf(TEXT("Probe:WrongSeatResp(R=%d)"), WrongSeat.ResponderSeat));
					}
					else
					{
						FHeroKillResponse Stale = BuildLegalResponse(Battle, *Open, DriverRng);
						Stale.RequestSeq = Open->RequestSeq + 99ULL;
						bProbeAccepted = Battle.TrySubmitResponse(Stale, ProbeErr);
						++InOutCounters.StaleSeqProbeCount;
						Summary.ActionLog.Add(FString::Printf(TEXT("Probe:StaleSeq(Seq=%llu)"), Stale.RequestSeq));
					}
				}
				else
				{
					const int32 WrongSeat = 1 - Battle.GetActiveSeat();
					bProbeAccepted = Battle.TryEndPlay(WrongSeat, ProbeErr);
					++InOutCounters.WrongSeatProbeCount;
					Summary.ActionLog.Add(FString::Printf(TEXT("Probe:WrongSeatEndPlay(S%d)"), WrongSeat));
				}
				const FBattleInvariantSnapshot After = FBattleInvariantSnapshot::Capture(Battle);
				if (bProbeAccepted || !Before.Equals(After))
				{
					Summary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Summary.FailureDetail = FString::Printf(TEXT("步 %d 非法探针未拒绝或破坏完整状态零变更"), Step + 1);
					return Summary;
				}
				bool bFinished = false;
				if (!EvaluatePostActionState(Battle, TotalCards, Step + 1, InOutCounters, Summary, bFinished) || bFinished)
				{
					return Summary;
				}
				continue;
			}

			// 70% 合法推进分支。
			if (const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest())
			{
				const FHeroKillResponse Resp = BuildLegalResponse(Battle, *Open, DriverRng);
				FString RespErr;
				if (!Battle.TrySubmitResponse(Resp, RespErr))
				{
					Summary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
					Summary.FailureDetail = FString::Printf(TEXT("步 %d 挂起请求合法响应推进失败：%s"), Step + 1, *RespErr);
					return Summary;
				}
				++InOutCounters.LegalProgressCount;
				Summary.ActionLog.Add(FString::Printf(
					TEXT("Resp:%s(R=%d,C=%d,Z=%u,Slot=%d)"),
					*Resp.ChosenAction,
					Resp.ResponderSeat,
					Resp.EntityCardId,
					static_cast<uint32>(Resp.TargetZone),
					Resp.TargetSlotOrEntityId));
			}
			else
			{
				const int32 Seat = Battle.GetActiveSeat();
				const int32 Opponent = 1 - Seat;
				const EHeroKillTurnPhase Phase = Battle.GetPhase();

				if (Phase == EHeroKillTurnPhase::Play)
				{
					// 在手牌中随机挑一张尝试经统一派发器打出；若当前无法打出则结束出牌阶段。
					const TArray<int32> Hand = Battle.GetZones().GetHandCards(Seat);
					bool bPlayed = false;
					if (Hand.Num() > 0 && DrawUniform(DriverRng, 100U) < 75U)
					{
						const int32 StartIdx = static_cast<int32>(DrawUniform(DriverRng, static_cast<uint32>(Hand.Num())));
						for (int32 Offset = 0; Offset < Hand.Num(); ++Offset)
						{
							const int32 CardId = Hand[(StartIdx + Offset) % Hand.Num()];
							const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(CardId);
							const FHeroKillCardDefinition* Def = C ? Battle.FindCardDefinition(C->CardId) : nullptr;
							if (Def == nullptr || !Def->bEnabled) { continue; }
							TArray<int32> Targets;
							if (Def->MinTargets == 1)
							{
								Targets.Add(Def->CardId == TEXT("CARD_DEMO_PEACH") ? Seat : Opponent);
							}
							FString PlayErr;
							if (FHeroKillCardPlayDispatcher::TryPlayCard(Battle, Seat, CardId, Targets, PlayErr))
							{
								bPlayed = true;
								++InOutCounters.LegalProgressCount;
								const int32 TargetSeat = Targets.Num() > 0 ? Targets[0] : -1;
								Summary.ActionLog.Add(FString::Printf(TEXT("Play:%s(S%d,E=%d,T=%d)"), *Def->CardId, Seat, CardId, TargetSeat));
								break;
							}
						}
					}
					if (!bPlayed)
					{
						FString EndErr;
						if (!Battle.TryEndPlay(Seat, EndErr))
						{
							Summary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Summary.FailureDetail = FString::Printf(TEXT("步 %d 结束出牌失败：%s"), Step + 1, *EndErr);
							return Summary;
						}
						++InOutCounters.LegalProgressCount;
						Summary.ActionLog.Add(FString::Printf(TEXT("EndPlay(S%d)"), Seat));
					}
				}
				else if (Phase == EHeroKillTurnPhase::Discard)
				{
					const FHeroKillPlayerState* P = Battle.FindPlayer(Seat);
					const TArray<int32> Hand = Battle.GetZones().GetHandCards(Seat);
					const int32 Limit = FMath::Max(0, P->CurrentHp);
					if (Hand.Num() > Limit)
					{
						TArray<int32> DiscardIds;
						TArray<FString> DiscardIdStrs;
						const int32 Excess = Hand.Num() - Limit;
						for (int32 i = 0; i < Excess; ++i)
						{
							DiscardIds.Add(Hand[i]);
							DiscardIdStrs.Add(FString::FromInt(Hand[i]));
						}
						FString DiscErr;
						if (!Battle.TryDiscardForTurn(Seat, DiscardIds, DiscErr))
						{
							Summary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Summary.FailureDetail = FString::Printf(TEXT("步 %d 弃牌失败：%s"), Step + 1, *DiscErr);
							return Summary;
						}
						++InOutCounters.LegalProgressCount;
						Summary.ActionLog.Add(FString::Printf(TEXT("Discard(S%d,Ids=%s)"), Seat, *FString::Join(DiscardIdStrs, TEXT("|"))));
					}
					else
					{
						FString AdvErr;
						if (!Battle.TryAdvancePhase(AdvErr))
						{
							Summary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
							Summary.FailureDetail = FString::Printf(TEXT("步 %d 弃牌直过失败：%s"), Step + 1, *AdvErr);
							return Summary;
						}
						++InOutCounters.LegalProgressCount;
						Summary.ActionLog.Add(FString::Printf(TEXT("Advance(S%d,Discard)"), Seat));
					}
				}
				else
				{
					FString AdvErr;
					if (!Battle.TryAdvancePhase(AdvErr))
					{
						Summary.Category = EFuzzOutcomeCategory::DeadlockOrFault;
						Summary.FailureDetail = FString::Printf(TEXT("步 %d 推进阶段失败：%s"), Step + 1, *AdvErr);
						return Summary;
					}
					++InOutCounters.LegalProgressCount;
					Summary.ActionLog.Add(FString::Printf(TEXT("Advance(S%d,P%u)"), Seat, static_cast<uint32>(Phase)));
				}
			}

			// 每步动作执行后立即检查终态、故障、预算与不变量（含恰在第 500 步终局并补做终局探针）。
			bool bFinished = false;
			if (!EvaluatePostActionState(Battle, TotalCards, Step + 1, InOutCounters, Summary, bFinished) || bFinished)
			{
				return Summary;
			}
		}

		// 500 步全部执行完且第 500 步后仍处于合法未终局状态，单列为 TruncatedByStepCap。
		Summary.Category = EFuzzOutcomeCategory::TruncatedByStepCap;
		Summary.FinalOutcome = Battle.GetMatchOutcome();
		return Summary;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19BFuzzRandomActionsTest,
	"HeroKill.S19B.Fuzz.RandomActionsInvariant",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * Step 19B 固定种子 30 局无头随机动作压测门禁：
 * - A 组（前 20 局，MaxRounds=12）必须在 500 步内全部正常终局；
 * - B 组（后 10 局，MaxRounds=200）允许合法截断单列为 TruncatedByStepCap；
 * - 全量 30 局 BudgetExceeded 与 DeadlockOrFault 均为 0，五类必测探针覆盖均 > 0，且 30 个固定种子逐一复跑动作参数与结局完全一致。
 */
bool FHeroKillS19BFuzzRandomActionsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19BFuzzInternal;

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
	const FHeroKillDeckDefinition& DemoDeck = Decks[0];

	const uint64 BaseSeeds[3] = { 20261213ULL, 20261214ULL, 20261215ULL };
	int32 NormalOutcomeCount = 0;
	int32 GroupATruncatedCount = 0;
	int32 GroupBTruncatedCount = 0;
	int32 BudgetExceededCount = 0;
	int32 DeadlockOrFaultCount = 0;
	FFuzzProbeCounters ProbeCounters;

	int32 GlobalIdx = 0;
	for (int32 SeedGroup = 0; SeedGroup < 3; ++SeedGroup)
	{
		const uint64 BaseSeed = BaseSeeds[SeedGroup];
		for (int32 MatchIndex = 0; MatchIndex < 10; ++MatchIndex, ++GlobalIdx)
		{
			const uint64 MatchSeed = BaseSeed ^ (static_cast<uint64>(MatchIndex + 1) * 0x9E3779B97F4A7C15ULL);
			const bool bGroupA = (GlobalIdx < 20);
			const int32 MaxRounds = bGroupA ? 12 : Snapshot.MaxRounds;

			const FFuzzMatchSummary Summary = RunSingleMatch(Snapshot, DemoDeck, BaseSeed, MatchIndex, MatchSeed, MaxRounds, ProbeCounters);

			switch (Summary.Category)
			{
			case EFuzzOutcomeCategory::NormalOutcome:
				++NormalOutcomeCount;
				break;
			case EFuzzOutcomeCategory::TruncatedByStepCap:
				if (bGroupA) { ++GroupATruncatedCount; }
				else { ++GroupBTruncatedCount; }
				break;
			case EFuzzOutcomeCategory::BudgetExceeded:
				++BudgetExceededCount;
				break;
			default:
				++DeadlockOrFaultCount;
				break;
			}

			if (Summary.Category == EFuzzOutcomeCategory::BudgetExceeded
				|| Summary.Category == EFuzzOutcomeCategory::DeadlockOrFault
				|| (bGroupA && Summary.Category == EFuzzOutcomeCategory::TruncatedByStepCap))
			{
				AddError(FString::Printf(
					TEXT("Fuzz 失败 BaseSeed=%llu MatchIndex=%d MatchSeed=%llu StepIndex=%d OutcomeCategory=%s LastError=%s RecentActions=[%s]"),
					BaseSeed,
					MatchIndex,
					MatchSeed,
					Summary.StepsExecuted,
					OutcomeCategoryName(Summary.Category),
					*Summary.FailureDetail,
					*FormatRecentActions(Summary.ActionLog)));
			}

			// 逐一复跑全部 30 个固定种子，比对结局类别、终局枚举、步数与每步实际动作参数序列。
			FFuzzProbeCounters ReplayCounters;
			const FFuzzMatchSummary Replay = RunSingleMatch(Snapshot, DemoDeck, BaseSeed, MatchIndex, MatchSeed, MaxRounds, ReplayCounters);
			if (Replay.Category != Summary.Category
				|| Replay.FinalOutcome != Summary.FinalOutcome
				|| Replay.StepsExecuted != Summary.StepsExecuted
				|| Replay.ActionLog != Summary.ActionLog)
			{
				AddError(FString::Printf(
					TEXT("Fuzz 复跑不一致 BaseSeed=%llu MatchIndex=%d MatchSeed=%llu StepIndex=%d OutcomeCategory=%s ReplayCategory=%s LastError=同种子复跑动作或结局不一致 RecentActions=[%s]"),
					BaseSeed,
					MatchIndex,
					MatchSeed,
					Summary.StepsExecuted,
					OutcomeCategoryName(Summary.Category),
					OutcomeCategoryName(Replay.Category),
					*FormatRecentActions(Summary.ActionLog)));
			}
		}
	}

	const int32 TruncatedByStepCapCount = GroupATruncatedCount + GroupBTruncatedCount;
	TestEqual(TEXT("30 局总计 BudgetExceeded 必须为 0"), BudgetExceededCount, 0);
	TestEqual(TEXT("30 局总计 DeadlockOrFault 必须为 0"), DeadlockOrFaultCount, 0);
	TestEqual(TEXT("A 组前 20 局 TruncatedByStepCap 必须为 0"), GroupATruncatedCount, 0);
	TestEqual(TEXT("四分列总计必须等于 30 局"), NormalOutcomeCount + TruncatedByStepCapCount + BudgetExceededCount + DeadlockOrFaultCount, 30);

	TestTrue(TEXT("必测探针：合法推进次数 > 0"), ProbeCounters.LegalProgressCount > 0);
	TestTrue(TEXT("必测探针：过期序号次数 > 0"), ProbeCounters.StaleSeqProbeCount > 0);
	TestTrue(TEXT("必测探针：错座位次数 > 0"), ProbeCounters.WrongSeatProbeCount > 0);
	TestTrue(TEXT("必测探针：挂起中插牌次数 > 0"), ProbeCounters.PlayDuringPendingProbeCount > 0);
	TestTrue(TEXT("必测探针：终局后操作次数 > 0"), ProbeCounters.PostOutcomeProbeCount > 0);

	AddInfo(FString::Printf(
		TEXT("Step 19B 30局压测汇总：NormalOutcome=%d, TruncatedByStepCap=%d (GroupATruncated=%d, GroupBTruncated=%d), BudgetExceeded=%d, DeadlockOrFault=%d | Replay30=30/30 | Probes(Legal=%d, StaleSeq=%d, WrongSeat=%d, PendingPlay=%d, PostOutcome=%d)"),
		NormalOutcomeCount,
		TruncatedByStepCapCount,
		GroupATruncatedCount,
		GroupBTruncatedCount,
		BudgetExceededCount,
		DeadlockOrFaultCount,
		ProbeCounters.LegalProgressCount,
		ProbeCounters.StaleSeqProbeCount,
		ProbeCounters.WrongSeatProbeCount,
		ProbeCounters.PlayDuringPendingProbeCount,
		ProbeCounters.PostOutcomeProbeCount));
	return true;
}
