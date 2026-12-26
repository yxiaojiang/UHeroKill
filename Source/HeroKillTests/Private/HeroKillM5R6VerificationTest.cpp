// 版权与工程归属：HeroKill
// 职责：覆盖舍身直接分配挂起时的逐席观察者投影，以及概率来源真实扣次全链（同回合两次出杀、条件跳过、挂起恢复、按回合重置与整局上限）。配装等价、强制加费与换槽对照见 HeroKillM5R7LoadoutParityTest.cpp 与 HeroKillM5R7SettlementParityTest.cpp。
// 依赖：HKBattleFlowKernel.h、Misc/AutomationTest.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行，不修改既有批准测试断言。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5R6Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FCard
	{
		FString CardId;
		EHeroKillCardSuit Suit = EHeroKillCardSuit::Spade;
		int32 Rank = 5;
	};

	static FHKBattleFlowStartConfig MakeCfg(uint64 Id, int32 Seats, int32 Opening, const TArray<FCard>& Cards, bool bStartPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0; Cfg.OpeningCardsPerSeat = Opening;
		Cfg.bStartInPlayPhase = bStartPlay;
		Cfg.Deck.DeckId = TEXT("DECK_M5R6"); Cfg.Deck.Name = TEXT("M5R6"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FCard& C : Cards)
		{
			FHeroKillDeckEntry E; E.CardId = C.CardId; E.Suit = C.Suit; FHeroKillCardRank::TryCreatePhysical(C.Rank, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig S; S.Seat = s;
			S.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			S.bIsHuman = false; S.MaxHp = 4; S.InitialHp = 4;
			Cfg.Seats.Add(S);
		}
		return Cfg;
	}

	static FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, bool bAccept)
	{
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = K.GetBattleId(); Sub.RequestSeq = K.GetOpenRequest().RequestSeq;
		Sub.ResponderSeat = K.GetOpenRequest().ResponderSeat; Sub.Kind = K.GetOpenFlowRequestKind(); Sub.bAccept = bAccept;
		return Sub;
	}

	// 推进一个完整 2 席回合循环（席 0 出牌→弃牌→结束→席 1 开始→摸牌→出牌→弃牌→结束→席 0 出牌），触发 S09 回合限次重置。
	static bool AdvanceFullRoundBackToSeat0Play(FHKBattleFlowKernel& K, FString& OutErr)
	{
		auto DrainDecline = [&]() -> bool
		{
			while (K.HasOpenRequest())
			{
				if (!K.SubmitDecision(Reply(K, false), OutErr)) return false;
			}
			return true;
		};
		for (int32 Guard = 0; Guard < 32; ++Guard)
		{
			if (!DrainDecline()) return false;
			if (K.GetOutcome() != EHKBattleOutcome::InProgress) return false;
			const int32 Owner = K.GetTurnOwnerSeat();
			const EHeroKillTurnPhase Phase = K.GetPhase();
			if (Guard > 0 && Owner == 0 && Phase == EHeroKillTurnPhase::Play)
			{
				return true;
			}
			if (Phase == EHeroKillTurnPhase::Play)
			{
				if (!K.TryEndPlay(Owner, OutErr)) return false;
			}
			else if (Phase == EHeroKillTurnPhase::Discard)
			{
				const int32 HandLimit = FMath::Max(0, K.FindPlayer(Owner)->CurrentHp);
				const TArray<int32> Hand = K.GetZones().GetHandCards(Owner);
				if (Hand.Num() > HandLimit)
				{
					TArray<int32> Drop;
					for (int32 i = 0; i < Hand.Num() - HandLimit; ++i) Drop.Add(Hand[i]);
					if (!K.TryDiscardForTurn(Owner, Drop, OutErr)) return false;
				}
				else
				{
					if (!K.TryAdvancePhase(OutErr)) return false;
				}
			}
			else
			{
				if (!K.TryAdvancePhase(OutErr)) return false;
			}
		}
		OutErr = TEXT("推进回合超限");
		return false;
	}
}

// 舍身直接分配的逐席观察者投影
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R6Ledger155Test, "HeroKill.M5.R6.02_Ledger155ObserverProjection", HeroKillM5R6Tests::Flags)
bool FHKM5R6Ledger155Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R6Tests;
	FString Err;
	uint64 Ev = 0ULL;

	// 台账 155：舍身直接分配按实际交互执行，无条件验证三席观察者手牌数公开一致、暗牌实体仅接收席可见且不新增发动者 M07
	{
		auto Cfg = MakeCfg(9614, 3, 1, {{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}});
		FHKSourceRegistrationSpec SS;
		SS.OwnerSeat = 0; SS.SkillId = TEXT("SK_SHESHEN_155"); SS.bAllowZeroBacking = true; SS.MaxAssignDrawCount = 1;
		SS.AllowedAuthPurposes = {EHKSourceAuthPurpose::SpecialDirectAssign}; SS.bSingleUseOpportunity = true;
		Cfg.AuthSources.Add(SS);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("舍身 155 开局"), K.TryStart(Cfg, Err))) return false;
		FHKSpecialInteractionInput SsIn;
		SsIn.Kind = EHKSpecialInteractionKind::DirectAssignDraw; SsIn.ActorSeat = 0; SsIn.TargetSeat = 2; SsIn.SourceKey = SS.SkillId;
		SsIn.AssignTargetSeats = {2};
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == SS.SkillId) { SsIn.SourceInstanceId = I.SourceInstanceId; SsIn.SourceGeneration = I.SourceGeneration; }
		}
		const int32 M07Before = K.CountFactsByMoment(EHKAtomicMoment::M07);
		if (!TestTrue(TEXT("发起舍身直分交互"), K.TryBeginSpecialInteraction(SsIn, Ev, Err))) return false;
		TestTrue(TEXT("舍身挂起 DirectAssignSelect"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DirectAssignSelect);
		TestEqual(TEXT("舍身选择期间旁观席脱敏"), K.BuildObserverView(1).OpenRequestResponderSeat, INDEX_NONE);
		auto AssignReply = Reply(K, true); AssignReply.ChosenTargetSeats = {2};
		if (!TestTrue(TEXT("提交舍身分配目标席 2"), K.SubmitDecision(AssignReply, Err))) return false;

		const FHKObserverView V0 = K.BuildObserverView(0);
		const FHKObserverView V1 = K.BuildObserverView(1);
		const FHKObserverView V2 = K.BuildObserverView(2);
		TestEqual(TEXT("席 0 见席 2 手牌数为 2"), V0.HandCountsBySeat[2], 2);
		TestEqual(TEXT("席 1 见席 2 手牌数为 2"), V1.HandCountsBySeat[2], 2);
		TestEqual(TEXT("席 2 见自身手牌实体为 2 张"), V2.ViewerHandEntityIds.Num(), 2);
		TestEqual(TEXT("席 0 自身手牌仍为 1 张且不泄露席 2 暗牌"), V0.ViewerHandEntityIds.Num(), 1);
		TestFalse(TEXT("席 1 视图不含席 2 新增暗牌"), V1.ViewerHandEntityIds.Contains(V2.ViewerHandEntityIds.Last()));
		TestEqual(TEXT("舍身不新增 M07 空手"), K.CountFactsByMoment(EHKAtomicMoment::M07), M07Before);
	}
	return true;
}

// 3. M5-R1-03：概率来源真实扣次全链（同回合两次出杀、条件跳过不扣次、挂起恢复不重扣且保留本次锁定许可、按回合重置与整局上限）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R6ProbQuotaConsumptionTest, "HeroKill.M5.R6.03_ProbSourceQuotaConsumptionAndReset", HeroKillM5R6Tests::Flags)
bool FHKM5R6ProbQuotaConsumptionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R6Tests;
	FString Err;
	uint64 Ev = 0ULL;

	// 3A. 同回合两次出杀真实扣次（LimitPerTurn=1, LimitPerMatch=2）+ 回合重置（第 2 回合可再判）+ 整局上限（第 3 回合拦截）
	{
		TArray<FCard> Deck;
		for (int32 i = 0; i < 20; ++i) Deck.Add({(i % 2 == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, (i % 10) + 2});
		auto Cfg = MakeCfg(9620, 2, 2, Deck);
		Cfg.Seats[1].MaxHp = 10; Cfg.Seats[1].InitialHp = 10;

		FHKSourceRegistrationSpec Auth;
		Auth.OwnerSeat = 0; Auth.SkillId = TEXT("SK_PREC_QUOTA"); Auth.HandlerId = TEXT("H_PQ");
		Auth.Channel = EHKSourceChannel::ProbModifier; Auth.LimitPerTurn = 1; Auth.LimitPerMatch = 2;
		Cfg.AuthSources.Add(Auth);

		FHKSealSlotBinding StrikeBoost;
		StrikeBoost.SlotIndex = 0; StrikeBoost.SealId = TEXT("SEAL_STRIKE_2"); StrikeBoost.TargetSkillId = TEXT("CARD_STRIKE");
		StrikeBoost.Quadrant = EHKSealQuadrant::QuotaCostCondition; StrikeBoost.ExtraLimitPerTurn = 1;
		Cfg.SeatSealLoadouts.Add(0, {StrikeBoost});

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("概率限次开局"), K.TryStart(Cfg, Err))) return false;
		uint64 SrcId = 0ULL; uint32 SrcGen = 0U;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == Auth.SkillId) { SrcId = I.SourceInstanceId; SrcGen = I.SourceGeneration; }
		}
		FHKProbSourceSpec P;
		P.OwnerSeat = 0; P.SkillId = Auth.SkillId; P.HookKind = EHKProbHookKind::Precision;
		P.UnitKind = EHKProbUnitGranularity::PerTargetItem; P.BasePermyriad = 9999;
		P.SourceInstanceId = SrcId; P.SourceGeneration = SrcGen;
		uint64 OutId = 0ULL; uint32 OutGen = 0U;
		if (!TestTrue(TEXT("登记限次精准来源"), K.TryRegisterCombatProbSource(P, OutId, OutGen, Err))) return false;

		auto PlayOneStrike = [&]() -> bool
		{
			int32 StrikeCard = FHeroKillEntityCard::InvalidEntityCardId;
			for (int32 CId : K.GetZones().GetHandCards(0))
			{
				if (const auto* C = K.GetZones().FindEntityCard(CId))
				{
					if (C->CardId == TEXT("CARD_STRIKE")) { StrikeCard = CId; break; }
				}
			}
			if (StrikeCard == FHeroKillEntityCard::InvalidEntityCardId) return false;
			FHKStrikeActionInput S; S.AttackerSeat = 0; S.BackingCardIds = {StrikeCard}; S.TargetSeats = {1};
			if (!K.TryBeginStrike(S, Ev, Err)) return false;
			while (K.HasOpenRequest()) { if (!K.SubmitDecision(Reply(K, false), Err)) return false; }
			return true;
		};

		// 第 1 回合连出两杀：仅第 1 杀扣次并掷骰，第 2 杀跳过
		if (!TestTrue(TEXT("第 1 回合第 1 杀"), PlayOneStrike())) return false;
		TestEqual(TEXT("第 1 杀后 UsedThisTurn=1"), K.GetRegistry().FindInstance(SrcId)->UsedThisTurn, 1);
		TestEqual(TEXT("第 1 杀后技能流=1"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), uint64(1));
		if (!TestTrue(TEXT("第 1 回合第 2 杀"), PlayOneStrike())) return false;
		TestEqual(TEXT("第 2 杀后 UsedThisTurn 仍为 1"), K.GetRegistry().FindInstance(SrcId)->UsedThisTurn, 1);
		TestEqual(TEXT("同回合技能流仍为 1"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), uint64(1));

		// 推进至第 2 回合（S09 重置 UsedThisTurn → 0，UsedThisMatch 仍为 1）：可再判一次
		if (!TestTrue(TEXT("推进至第 2 回合席 0 出牌"), AdvanceFullRoundBackToSeat0Play(K, Err))) return false;
		TestEqual(TEXT("新回合 UsedThisTurn 重置为 0"), K.GetRegistry().FindInstance(SrcId)->UsedThisTurn, 0);
		if (!TestTrue(TEXT("第 2 回合出杀"), PlayOneStrike())) return false;
		TestEqual(TEXT("第 2 回合扣次 UsedThisTurn=1"), K.GetRegistry().FindInstance(SrcId)->UsedThisTurn, 1);
		TestEqual(TEXT("第 2 回合整局已用 UsedThisMatch=2"), K.GetRegistry().FindInstance(SrcId)->UsedThisMatch, 2);
		TestEqual(TEXT("技能流累计 2 次"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), uint64(2));

		// 推进至第 3 回合：UsedThisTurn 重置为 0，但整局上限 LimitPerMatch=2 拦截不再掷骰
		if (!TestTrue(TEXT("推进至第 3 回合席 0 出牌"), AdvanceFullRoundBackToSeat0Play(K, Err))) return false;
		if (!TestTrue(TEXT("第 3 回合出杀"), PlayOneStrike())) return false;
		TestEqual(TEXT("整局上限拦截后 UsedThisTurn 仍为 0"), K.GetRegistry().FindInstance(SrcId)->UsedThisTurn, 0);
		TestEqual(TEXT("整局上限拦截后技能流仍为 2"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), uint64(2));
		const auto* FunnelCnt = K.GetProbabilityRuntime().GetFunnel().Find(FHeroKillFunnelKey{Auth.SkillId, 1, TEXT("PerTargetItem"), 9999});
		TestTrue(TEXT("整局自然分母精确为 2"), FunnelCnt && FunnelCnt->NaturalJudgments == 2);
	}

	// 3B. 条件跳过不扣次 + 挂起恢复不重扣且保留已锁定的本次许可（吸血 LimitPerTurn=1 在贪 M06 挂起恢复后仍生效且 UsedThisTurn=1）
	{
		auto Cfg = MakeCfg(9621, 2, 1, {{TEXT("CARD_STRIKE")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}});
		Cfg.Seats[0].InitialHp = 3;
		FHKSourceRegistrationSpec BowAuth; BowAuth.OwnerSeat = 0; BowAuth.SkillId = TEXT("SK_BOW_SKIP"); BowAuth.HandlerId = TEXT("H_BOW");
		BowAuth.Channel = EHKSourceChannel::ProbModifier; BowAuth.LimitPerTurn = 1;
		FHKSourceRegistrationSpec LeechAuth; LeechAuth.OwnerSeat = 0; LeechAuth.SkillId = TEXT("SK_LEECH_LOCK"); LeechAuth.HandlerId = TEXT("H_LL");
		LeechAuth.Channel = EHKSourceChannel::ProbModifier; LeechAuth.LimitPerTurn = 1;
		Cfg.AuthSources = {BowAuth, LeechAuth};

		FHKProbSourceSpec Greed; Greed.OwnerSeat = 0; Greed.SkillId = TEXT("SK_GREED_Q"); Greed.HookKind = EHKProbHookKind::StrikeGreed;
		Greed.UnitKind = EHKProbUnitGranularity::PerTargetItem; Greed.BasePermyriad = 9999;
		Cfg.ProbSources = {Greed};

		FHKFlowListenerSpec Hold; Hold.Registration.OwnerSeat = 0; Hold.Registration.SkillId = TEXT("SK_HOLD_Q"); Hold.Registration.HandlerId = TEXT("H_HQ");
		Hold.Registration.ListenMoment = EHKAtomicMoment::M06; Hold.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Hold.Registration.EffectTargetRule = EHKEffectTargetRule::Self; Hold.Registration.bMandatory = false;
		Hold.Action = EHKFlowListenerAction::SuspendConfirmOnly; Hold.bAskConfirm = true;
		Cfg.Listeners.Add(Hold);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("跳过与挂起保许可开局"), K.TryStart(Cfg, Err))) return false;
		uint64 BowId = 0ULL, LeechId = 0ULL; uint32 BowGen = 0U, LeechGen = 0U;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == BowAuth.SkillId) { BowId = I.SourceInstanceId; BowGen = I.SourceGeneration; }
			if (I.Spec.SkillId == LeechAuth.SkillId) { LeechId = I.SourceInstanceId; LeechGen = I.SourceGeneration; }
		}
		FHKProbSourceSpec BowP; BowP.OwnerSeat = 0; BowP.SkillId = BowAuth.SkillId; BowP.HookKind = EHKProbHookKind::OverlordBow;
		BowP.UnitKind = EHKProbUnitGranularity::PerTargetItem; BowP.BasePermyriad = 9999; BowP.SourceInstanceId = BowId; BowP.SourceGeneration = BowGen;
		FHKProbSourceSpec LeechP; LeechP.OwnerSeat = 0; LeechP.SkillId = LeechAuth.SkillId; LeechP.HookKind = EHKProbHookKind::Leech;
		LeechP.UnitKind = EHKProbUnitGranularity::PerTargetItem; LeechP.BasePermyriad = 9999; LeechP.SourceInstanceId = LeechId; LeechP.SourceGeneration = LeechGen;
		uint64 TmpId = 0ULL; uint32 TmpGen = 0U;
		TestTrue(TEXT("登记霸王弓"), K.TryRegisterCombatProbSource(BowP, TmpId, TmpGen, Err));
		TestTrue(TEXT("登记限次吸血"), K.TryRegisterCombatProbSource(LeechP, TmpId, TmpGen, Err));

		FHKStrikeActionInput S; S.AttackerSeat = 0; S.BackingCardIds = {K.GetZones().GetHandCards(0)[0]}; S.TargetSeats = {1};
		if (!TestTrue(TEXT("出杀"), K.TryBeginStrike(S, Ev, Err))) return false;
		while (K.HasOpenRequest()) { if (!TestTrue(TEXT("放行"), K.SubmitDecision(Reply(K, false), Err))) return false; }

		TestEqual(TEXT("目标无坐骑时霸王弓条件跳过不扣次"), K.GetRegistry().FindInstance(BowId)->UsedThisTurn, 0);
		TestEqual(TEXT("限次 1 吸血挂起恢复后仍完成已锁定许可回血至 4"), K.FindPlayer(0)->CurrentHp, 4);
		TestEqual(TEXT("限次 1 吸血挂起恢复不重扣（UsedThisTurn=1）"), K.GetRegistry().FindInstance(LeechId)->UsedThisTurn, 1);
	}
	return true;
}

#endif
