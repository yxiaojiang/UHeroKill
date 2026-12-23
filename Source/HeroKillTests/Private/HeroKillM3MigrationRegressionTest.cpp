// 版权与工程归属：HeroKill
// 职责：按 TEST_MIGRATION_REGISTER.md 与 DEFERRED.md(M2-D01) 在新内核入口逐项迁入并完整核销标明 M3 首次核销的全部 11 项既有测试原断言。
// 依赖：AutomationTest、HKTurnPhaseKernel.h、HKPrecheckService.h。
// 生命周期边界：纯内存无头回归，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "Kernel/HKTurnPhaseKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM3MigrationTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHKTurnKernelStartConfig MakeStdConfig(uint64 Id, int32 SeatCount, int32 Opening, int32 BaseDraw, int32 MaxRounds = 100, int32 DeckCards = 24)
	{
		FHKTurnKernelStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.RuleSetId = TEXT("RULE_V1_DEMO");
		Cfg.ContentVersion = TEXT("0.1.0-demo");
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.BaseDrawPerTurn = BaseDraw;
		Cfg.MaxRounds = MaxRounds;
		Cfg.Deck.DeckId = TEXT("DECK_M3_MIG");
		Cfg.Deck.Name = TEXT("M3 迁入回归牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = false;
		Cfg.Deck.ExpectedTotalCount = DeckCards;
		FHeroKillDeckEntry E;
		E.CardId = TEXT("CARD_STRIKE");
		E.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
		E.Count = DeckCards;
		Cfg.Deck.Entries.Add(E);
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == SeatCount - 1) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

// 1. 迁入核销 S09.Battle.DualSeatIsolationAndDealConservation + S10×3
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM3S09S10MigrationTest, "HeroKill.M3.Migration.S09_BattleAndS10_TurnPhasesDiscardLimit", HeroKillM3MigrationTests::Flags)
bool FHeroKillM3S09S10MigrationTest::RunTest(const FString& Parameters)
{
	// Part A: S09.Battle.DualSeatIsolationAndDealConservation（英雄/印槽/版本快照隔离与守恒）
	{
		FHKTurnKernelStartConfig Cfg = HeroKillM3MigrationTests::MakeStdConfig(3090ULL, 2, 2, 1, 100, 8);
		FHeroKillHeroDefinition H0; H0.HeroId = TEXT("H_VANGUARD"); H0.MaxHp = 4; H0.InitialHp = 4; H0.MainSealSlotCount = 1; H0.SupportSealSlotCount = 2; H0.InnateSkillIds = { TEXT("SK_A"), TEXT("SK_B") };
		FHeroKillHeroDefinition H1; H1.HeroId = TEXT("H_STRATEGIST"); H1.MaxHp = 3; H1.InitialHp = 3; H1.MainSealSlotCount = 0; H1.SupportSealSlotCount = 1; H1.InnateSkillIds = { TEXT("SK_C") };
		Cfg.Seats[0].MaxHp = 4; Cfg.Seats[0].InitialHp = 4;
		Cfg.Seats[1].MaxHp = 3; Cfg.Seats[1].InitialHp = 3;
		Cfg.SeatHeroes = { H0, H1 };

		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("S09 双席开局"), K.TryStart(Cfg, Err));
		TestEqual(TEXT("版本快照一致"), K.GetContentVersion(), FString(TEXT("0.1.0-demo")));
		TestEqual(TEXT("席 0 主辅印槽绑定"), K.FindPlayer(0)->Hero.MainSealSlotCount * 10 + K.FindPlayer(0)->Hero.SupportSealSlotCount, 12);
		TestEqual(TEXT("席 1 主辅印槽绑定"), K.FindPlayer(1)->Hero.MainSealSlotCount * 10 + K.FindPlayer(1)->Hero.SupportSealSlotCount, 1);
		TestEqual(TEXT("实体牌总数守恒 8"), K.GetZones().GetTotalEntityCardCount(), 8);
		TestTrue(TEXT("牌区守恒成立"), K.GetZones().VerifyConservation(Err));

		// 改一方体力/状态不影响另一方；改局外配置不影响对局快照
		TestTrue(TEXT("改席 0 体力"), K.TestOnly_SetSeatHp(0, 1, Err));
		FHKTurnScopedStatus St0; St0.StatusId = TEXT("ST_S0_ONLY"); St0.OwnerSeat = 0;
		TestTrue(TEXT("席 0 加状态"), K.TryAddStatus(St0, Err));
		TestEqual(TEXT("席 1 体力不受影响"), K.FindPlayer(1)->CurrentHp, 3);
		Cfg.SeatHeroes[0].MaxHp = 1; Cfg.ContentVersion = TEXT("mutated-outside");
		TestEqual(TEXT("局外改英雄不影响对局快照"), K.FindPlayer(0)->Hero.MaxHp, 4);
		TestEqual(TEXT("局外改版本不影响对局快照"), K.GetContentVersion(), FString(TEXT("0.1.0-demo")));
	}

	// Part B: S10×3（六阶段顺序、席 1 摸牌隔离、弃牌上限、未超限零弃牌、错阶段/越权零 MoveSeq）
	{
		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("S10 开局"), K.TryStart(HeroKillM3MigrationTests::MakeStdConfig(3091ULL, 2, 2, 1), Err));
		const int32 C0 = K.GetZones().GetHandCards(0)[0];
		const uint64 SeqStart = K.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("起始阶段禁止设出牌意图"), K.TrySetPlayIntent(0, { C0 }, { 1 }, TEXT("CARD_STRIKE"), Err));
		TestEqual(TEXT("错阶段 MoveSeq 不变"), K.GetZones().GetLastMoveSeq(), SeqStart);

		TestTrue(TEXT("进判定"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("进摸牌自动摸 1"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("席 0 手牌增至 3"), K.GetZones().GetHandCards(0).Num(), 3);
		TestEqual(TEXT("本回合计数=1"), K.FindPlayer(0)->PerTurnCounter, 1);
		TestTrue(TEXT("进出牌不重摸"), K.TryAdvancePhase(Err));
		TestFalse(TEXT("出牌阶段禁止普通推进"), K.TryAdvancePhase(Err));

		const uint64 SeqPlay = K.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("非行动席禁止出牌"), K.TrySetPlayIntent(1, { K.GetZones().GetHandCards(1)[0] }, { 0 }, TEXT("CARD_STRIKE"), Err));
		TestEqual(TEXT("越权 MoveSeq 不变"), K.GetZones().GetLastMoveSeq(), SeqPlay);

		// 超限弃牌与本回合/跨回合状态清理
		TestTrue(TEXT("压血至 1 触发超限"), K.TestOnly_SetSeatHp(0, 1, Err));
		FHKTurnScopedStatus TurnSt; TurnSt.StatusId = TEXT("ST_TURN"); TurnSt.OwnerSeat = 0; TurnSt.bClearAtTurnEnd = true;
		FHKTurnScopedStatus KeepSt; KeepSt.StatusId = TEXT("ST_KEEP"); KeepSt.OwnerSeat = 0; KeepSt.bClearAtTurnEnd = false; KeepSt.bPersistAcrossTurns = true;
		TestTrue(TEXT("挂本回合状态"), K.TryAddStatus(TurnSt, Err));
		TestTrue(TEXT("挂跨回合状态"), K.TryAddStatus(KeepSt, Err));
		TestTrue(TEXT("结束出牌进弃牌"), K.TryEndPlay(0, Err));
		TestFalse(TEXT("超限时禁止直接过弃牌"), K.TryAdvancePhase(Err));
		const TArray<int32> H0 = K.GetZones().GetHandCards(0);
		TestFalse(TEXT("少弃拒绝"), K.TryDiscardForTurn(0, { H0[0] }, Err));
		TestTrue(TEXT("恰好弃 2 张进结束"), K.TryDiscardForTurn(0, { H0[0], H0[1] }, Err));
		TestEqual(TEXT("弃后进 End"), K.GetPhase(), EHeroKillTurnPhase::End);
		TestTrue(TEXT("结束交接给席 1"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("轮到席 1"), K.GetActiveSeat(), 1);
		TestEqual(TEXT("席 0 本回合计数归零"), K.FindPlayer(0)->PerTurnCounter, 0);
		TestEqual(TEXT("席 0 已完成回合数=1"), K.FindPlayer(0)->CompletedTurnCount, 1);
		TestEqual(TEXT("仅保留跨回合状态"), K.GetActiveStatuses().Num(), 1);

		// 席 1 摸牌不改席 0 手牌，且席 1 未超限直接过弃牌零新增弃牌
		const int32 S0HandBefore = K.GetZones().GetHandCards(0).Num();
		const int32 S1HandBefore = K.GetZones().GetHandCards(1).Num();
		TestTrue(TEXT("席 1 进判定进摸牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		TestEqual(TEXT("席 1 摸牌 +1"), K.GetZones().GetHandCards(1).Num(), S1HandBefore + 1);
		TestEqual(TEXT("席 0 手牌不受席 1 摸牌影响"), K.GetZones().GetHandCards(0).Num(), S0HandBefore);
		TestTrue(TEXT("席 1 进出牌进弃牌"), K.TryAdvancePhase(Err) && K.TryEndPlay(1, Err));
		const int32 DiscBeforeUnder = K.GetZones().GetDiscardPile().Num();
		TestTrue(TEXT("席 1 未超限直接过弃牌"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("未超限零新增弃牌"), K.GetZones().GetDiscardPile().Num(), DiscBeforeUnder);
	}
	return true;
}

// 2. 完整核销 M2-D01：S11.Intent.CancelThenCommit + S11.Outcome.PriorityAndBudget（含同死、单死、双空、满轮、超预算非平局）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM3S11M2D01MigrationTest, "HeroKill.M3.Migration.S11_IntentCancelCommitAndOutcomePriority", HeroKillM3MigrationTests::Flags)
bool FHeroKillM3S11M2D01MigrationTest::RunTest(const FString& Parameters)
{
	// Part A: S11.Intent.CancelThenCommit（三流零消耗、取消后禁提交、正式提交 ParentEventId==0、C02/C03 贯通）
	{
		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("开局"), K.TryStart(HeroKillM3MigrationTests::MakeStdConfig(3111ULL, 2, 1, 1), Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		const int32 CardId = K.GetZones().GetHandCards(0)[0];
		const int32 HandCount = K.GetZones().GetHandCards(0).Num();
		const int32 TurnCounter = K.FindPlayer(0)->PerTurnCounter;
		const uint64 Seq0 = K.GetZones().GetLastMoveSeq();
		const uint64 RngShuf = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		const uint64 RngSkill = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const uint64 RngAi = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);

		TestTrue(TEXT("设出牌意图"), K.TrySetPlayIntent(0, { CardId }, { 1 }, TEXT("CARD_STRIKE"), Err));
		TestTrue(TEXT("取消意图"), K.TryCancelPlayIntent(0, Err));
		TestEqual(TEXT("取消后手牌张数不变"), K.GetZones().GetHandCards(0).Num(), HandCount);
		TestEqual(TEXT("取消零移牌"), K.GetZones().GetLastMoveSeq(), Seq0);
		TestEqual(TEXT("取消洗牌流零消耗"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), RngShuf);
		TestEqual(TEXT("取消技能流零消耗"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), RngSkill);
		TestEqual(TEXT("取消AI流零消耗"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), RngAi);
		TestEqual(TEXT("取消后本回合计数不变"), K.FindPlayer(0)->PerTurnCounter, TurnCounter);
		uint64 RootId = 0ULL;
		TestFalse(TEXT("取消后禁止提交"), K.TryCommitPlayIntent(0, RootId, Err));

		TestTrue(TEXT("重新设意图并提交"), K.TrySetPlayIntent(0, { CardId }, { 1 }, TEXT("CARD_STRIKE"), Err) && K.TryCommitPlayIntent(0, RootId, Err));
		TestEqual(TEXT("提交后手牌少一张"), K.GetZones().GetHandCards(0).Num(), HandCount - 1);
		bool bFoundRootFact = false;
		for (const FHKAtomicFactRecord& Fact : K.GetPublishedFacts())
		{
			if (Fact.Moment == EHKAtomicMoment::C03 && Fact.RootEventId == RootId)
			{
				bFoundRootFact = true;
				TestEqual(TEXT("实际发布根事实父事件号为 0"), Fact.ParentEventId, 0ULL);
				TestEqual(TEXT("实际发布根事实 RootEventId 等于提交根号"), Fact.RootEventId, RootId);
			}
		}
		TestTrue(TEXT("正式提交后存在实际 C03 根事实"), bFoundRootFact);
		TestEqual(TEXT("贯通 C02 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::C02), 1);
		TestEqual(TEXT("贯通 C03 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
		TestTrue(TEXT("牌入结算区"), K.GetZones().GetSettlementCardsByEvent(RootId).Contains(CardId));
		TestTrue(TEXT("收尾清空结算区"), K.TryFinishPlayEvent(RootId, Err));
		TestEqual(TEXT("活动根事件归零"), K.GetActiveRootPlayEventCount(), 0);
	}

	// Part B1: 双方同死优先于双空与满轮（TieDeath），且死亡席禁止推进阶段
	{
		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("同死局开局"), K.TryStart(HeroKillM3MigrationTests::MakeStdConfig(31120ULL, 2, 1, 1, 1, 4), Err));
		TestTrue(TEXT("双方体力归零"), K.TestOnly_SetSeatHp(0, 0, Err) && K.TestOnly_SetSeatHp(1, 0, Err));
		TestFalse(TEXT("死亡席禁止推进阶段"), K.TryAdvancePhase(Err));
		// 通过清摸堆后标死触发同死终局校验
		FHKTurnPhaseKernel K2;
		TestTrue(TEXT("同死终局局开局"), K2.TryStart(HeroKillM3MigrationTests::MakeStdConfig(31121ULL, 2, 1, 1, 1, 4), Err));
		const TArray<int32> RemainDraw = K2.GetZones().GetDrawPile();
		FHeroKillCardMoveBatchRequest ClearRemain;
		for (const int32 C : RemainDraw)
		{
			FHeroKillCardMoveItem Item; Item.EntityCardId = C; Item.FromLocation = FHeroKillCardLocation::MakeDrawPile(); Item.ToLocation = FHeroKillCardLocation::MakeRemoved();
			ClearRemain.Items.Add(Item);
		}
		if (!RemainDraw.IsEmpty())
		{
			TestTrue(TEXT("清剩余摸堆以满足双空竞争初态"), K2.TestOnly_MoveCardsDirect(ClearRemain, Err));
		}
		TestTrue(TEXT("双堆已空"), K2.GetZones().GetDrawPile().IsEmpty() && K2.GetZones().GetDiscardPile().IsEmpty());
		K2.TestOnly_ResetRoundProgressFlag();
		TestTrue(TEXT("先置席 1 体力 0"), K2.TestOnly_SetSeatHp(1, 0, Err));
		TestTrue(TEXT("席 0 同死触发结算"), K2.TryMarkSeatDead(0, Err));
		TestEqual(TEXT("双方同死优先于双空与满轮判 TieDeath"), K2.GetMatchEndKind(), EHKMatchEndKind::TieDeath);
		TestFalse(TEXT("同死终局后禁推阶段"), K2.TryAdvancePhase(Err));
	}

	// Part B2: 单方阵亡即时判胜且终局后禁推阶段
	{
		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("单方阵亡局开局"), K.TryStart(HeroKillM3MigrationTests::MakeStdConfig(31122ULL, 2, 1, 1, 1, 8), Err));
		TestTrue(TEXT("敌方席 1 阵亡"), K.TryMarkSeatDead(1, Err));
		TestEqual(TEXT("即时判 AllyWin"), K.GetMatchEndKind(), EHKMatchEndKind::AllyWin);
		TestFalse(TEXT("终局后禁推阶段"), K.TryAdvancePhase(Err));
	}

	// Part B3: 双空无进展即使满轮仍判 DrawExhausted
	{
		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("双空局开局"), K.TryStart(HeroKillM3MigrationTests::MakeStdConfig(3112ULL, 2, 1, 1, 1, 4), Err));
		const TArray<int32> DrawIds = K.GetZones().GetDrawPile();
		FHeroKillCardMoveBatchRequest ClearDraw;
		for (int32 C : DrawIds)
		{
			FHeroKillCardMoveItem Item; Item.EntityCardId = C; Item.FromLocation = FHeroKillCardLocation::MakeDrawPile(); Item.ToLocation = FHeroKillCardLocation::MakeRemoved();
			ClearDraw.Items.Add(Item);
		}
		TestTrue(TEXT("移空摸牌堆构造双空"), K.TestOnly_MoveCardsDirect(ClearDraw, Err));
		K.TestOnly_ResetRoundProgressFlag();
		auto PassTurn = [&]()
		{
			TestTrue(TEXT("走完空回合"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err)
				&& K.TryEndPlay(K.GetActiveSeat(), Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		};
		PassTurn(); PassTurn();
		TestEqual(TEXT("双空无进展优先于满轮判 DrawExhausted"), K.GetMatchEndKind(), EHKMatchEndKind::DrawExhausted);
	}

	// Part B4: 有摸牌进展且满 1 轮判 DrawRoundLimit
	{
		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("满轮局开局"), K.TryStart(HeroKillM3MigrationTests::MakeStdConfig(3113ULL, 2, 1, 1, 1, 8), Err));
		auto PassTurn = [&]()
		{
			TestTrue(TEXT("走完有进展回合"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err)
				&& K.TryEndPlay(K.GetActiveSeat(), Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		};
		PassTurn(); PassTurn();
		TestEqual(TEXT("有进展满轮判 DrawRoundLimit"), K.GetMatchEndKind(), EHKMatchEndKind::DrawRoundLimit);
	}

	// Part B5: 超预算判 Faulted(BudgetExceeded)，绝非平局；缺一写点零移牌
	{
		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("超预算局开局"), K.TryStart(HeroKillM3MigrationTests::MakeStdConfig(3114ULL, 2, 1, 1, 10, 12), Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		TestTrue(TEXT("将根预算设为 1 以触发超预算"), K.TestOnly_SetMaxRootBudget(1, Err));
		const int32 CardId = K.GetZones().GetHandCards(0)[0];
		const uint64 SeqBudget = K.GetZones().GetLastMoveSeq();
		uint64 RootId = 0ULL;
		TestTrue(TEXT("设出牌意图"), K.TrySetPlayIntent(0, { CardId }, { 1 }, TEXT("CARD_STRIKE"), Err));
		TestFalse(TEXT("根预算 1 不足以覆盖提交+移牌写点"), K.TryCommitPlayIntent(0, RootId, Err));
		TestEqual(TEXT("超预算判 Faulted 而非平局"), K.GetMatchEndKind(), EHKMatchEndKind::Faulted);
		TestEqual(TEXT("故障码为 BudgetExceeded"), K.GetFaultInfo().Code, EHKFaultCode::BudgetExceeded);
		TestEqual(TEXT("缺一拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), SeqBudget);
		TestTrue(TEXT("缺一拒绝后底牌仍在手"), K.GetZones().GetHandCards(0).Contains(CardId));
	}
	return true;
}

// 3. 迁入核销 S14.Zone.DrawDiscardAndTransfer + S14.Settlement.StolenBaseCardNotDiscarded + S28A.Phases
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM3S14AndS28APhasesMigrationTest, "HeroKill.M3.Migration.S14_ZoneSettlementAndS28A_PhasesSuspend", HeroKillM3MigrationTests::Flags)
bool FHeroKillM3S14AndS28APhasesMigrationTest::RunTest(const FString& Parameters)
{
	// Part A: S14.Zone.DrawDiscardAndTransfer（完整原断言）+ S14.Settlement.StolenBaseCardNotDiscarded
	{
		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("S14 区域局开局"), K.TryStart(HeroKillM3MigrationTests::MakeStdConfig(3140ULL, 2, 1, 1, 100, 12), Err));
		TestTrue(TEXT("到出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		const int32 S0Before = K.GetZones().GetHandCards(0).Num();
		const int32 S1Before = K.GetZones().GetHandCards(1).Num();
		FHKDrawWriteInput DrawS1; DrawS1.ActorSeat = 1; DrawS1.BeneficiarySeat = 1; DrawS1.RequestedCount = 1; DrawS1.Reason = EHKCardMoveReason::ExtraDraw;
		FHKCardMoveWriteResult DrawRes;
		TestTrue(TEXT("给席 1 摸 1 张"), K.TryCommitDraw(DrawS1, DrawRes, Err));
		TestEqual(TEXT("席 1 实际摸到 1 张"), DrawRes.DrawnEntityIds.Num(), 1);
		TestTrue(TEXT("摸到的牌在座位 1 手牌"), K.GetZones().GetHandCards(1).Contains(DrawRes.DrawnEntityIds[0]));
		TestEqual(TEXT("席 1 摸牌不改席 0 手牌"), K.GetZones().GetHandCards(0).Num(), S0Before);
		TestEqual(TEXT("席 1 手牌 +1"), K.GetZones().GetHandCards(1).Num(), S1Before + 1);

		const uint64 SeqBeforeBad = K.GetZones().GetLastMoveSeq();
		FHKCardMoveWriteInput BadJudge; BadJudge.ActorSeat = 1; BadJudge.Reason = EHKCardMoveReason::DiscardEffect;
		FHeroKillCardMoveItem BJ; BJ.EntityCardId = 2; BJ.FromLocation = FHeroKillCardLocation::MakeJudgment(1); BJ.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		BadJudge.BatchRequest.Items.Add(BJ);
		FHKCardMoveWriteResult BadRes;
		TestFalse(TEXT("空判定区拒绝弃牌"), K.TryCommitMoveBatch(MoveTemp(BadJudge), BadRes, Err));
		TestTrue(TEXT("摸牌堆弃置前仍有真实实体"), !K.GetZones().GetDrawPile().IsEmpty());
		FHKCardMoveWriteInput BadDraw; BadDraw.ActorSeat = 0; BadDraw.Reason = EHKCardMoveReason::DiscardEffect;
		FHeroKillCardMoveItem BD; BD.EntityCardId = K.GetZones().GetDrawPile()[0];
		BD.FromLocation = FHeroKillCardLocation::MakeDrawPile(); BD.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		BadDraw.BatchRequest.Items.Add(BD);
		FHKCardMoveWriteResult DrawBadRes;
		TestFalse(TEXT("摸牌堆不是可弃区域"), K.TryCommitMoveBatch(MoveTemp(BadDraw), DrawBadRes, Err));
		TestEqual(TEXT("拒绝后 MoveSeq 不变"), K.GetZones().GetLastMoveSeq(), SeqBeforeBad);

		while (!K.GetZones().GetDrawPile().IsEmpty())
		{
			FHKDrawWriteInput Drain; Drain.ActorSeat = 1; Drain.BeneficiarySeat = 1; Drain.RequestedCount = 1; Drain.Reason = EHKCardMoveReason::ExtraDraw;
			TestTrue(TEXT("排空摸牌堆"), K.TryCommitDraw(Drain, DrawRes, Err));
		}
		FHKDrawWriteInput DrawEmpty; DrawEmpty.ActorSeat = 1; DrawEmpty.BeneficiarySeat = 1; DrawEmpty.RequestedCount = 1; DrawEmpty.Reason = EHKCardMoveReason::ExtraDraw;
		TestTrue(TEXT("禁回收空摸堆返回 RecycleDisabled"), K.TryCommitDraw(DrawEmpty, DrawRes, Err) && DrawRes.DrawAvailability == EHeroKillDrawAvailability::RecycleDisabled);

		const int32 KeptId = K.GetZones().GetHandCards(0)[0];
		FHKCardMoveWriteInput TransferIn; TransferIn.ActorSeat = 0; TransferIn.Reason = EHKCardMoveReason::GiveGift;
		FHeroKillCardMoveItem Tr; Tr.EntityCardId = KeptId; Tr.FromLocation = FHeroKillCardLocation::MakeHand(0); Tr.ToLocation = FHeroKillCardLocation::MakeHand(1);
		TransferIn.BatchRequest.Items.Add(Tr);
		TestTrue(TEXT("转移牌给席 1"), K.TryCommitMoveBatch(MoveTemp(TransferIn), DrawRes, Err));
		TestTrue(TEXT("转移后实体 ID 不变且在席 1"), K.GetZones().FindEntityCard(KeptId) != nullptr && K.GetZones().GetHandCards(1).Contains(KeptId));
		TestFalse(TEXT("原手牌不再持有这张牌"), K.GetZones().GetHandCards(0).Contains(KeptId));

		const int32 EquipId = K.GetZones().GetHandCards(0)[0];
		FHeroKillCardMoveBatchRequest PutEq; FHeroKillCardMoveItem PE; PE.EntityCardId = EquipId; PE.FromLocation = FHeroKillCardLocation::MakeHand(0); PE.ToLocation = FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon);
		PutEq.Items.Add(PE);
		TestTrue(TEXT("装备入槽"), K.TestOnly_MoveCardsDirect(PutEq, Err));
		FHKCardMoveWriteInput DiscEq; DiscEq.ActorSeat = 0; DiscEq.Reason = EHKCardMoveReason::DiscardEffect;
		FHeroKillCardMoveItem DE; DE.EntityCardId = EquipId; DE.FromLocation = FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon); DE.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		DiscEq.BatchRequest.Items.Add(DE);
		TestTrue(TEXT("装备区弃牌入弃牌堆"), K.TryCommitMoveBatch(MoveTemp(DiscEq), DrawRes, Err) && K.GetZones().GetDiscardPile().Contains(EquipId));

		// S14.Settlement：底牌被偷走后收尾跳过默认弃置
		FHKTurnPhaseKernel KS;
		TestTrue(TEXT("S14 结算防误弃局开局"), KS.TryStart(HeroKillM3MigrationTests::MakeStdConfig(3141ULL, 2, 2, 1), Err));
		TestTrue(TEXT("到出牌"), KS.TryAdvancePhase(Err) && KS.TryAdvancePhase(Err) && KS.TryAdvancePhase(Err));
		const int32 BaseCard = KS.GetZones().GetHandCards(0)[0];
		uint64 RootId = 0ULL;
		TestTrue(TEXT("提交底牌入结算区"), KS.TrySetPlayIntent(0, { BaseCard }, { 1 }, TEXT("CARD_TRICK"), Err) && KS.TryCommitPlayIntent(0, RootId, Err));
		FHKCardMoveWriteInput StealBase; StealBase.ActorSeat = 1; StealBase.Reason = EHKCardMoveReason::StealTake;
		FHeroKillCardMoveItem SB; SB.EntityCardId = BaseCard; SB.FromLocation = FHeroKillCardLocation::MakeSettlement(RootId); SB.ToLocation = FHeroKillCardLocation::MakeHand(1);
		StealBase.BatchRequest.Items.Add(SB);
		TestTrue(TEXT("子流程偷走底牌"), KS.TryCommitMoveBatch(MoveTemp(StealBase), DrawRes, Err));
		TestTrue(TEXT("根事件收尾"), KS.TryFinishPlayEvent(RootId, Err));
		TestTrue(TEXT("被偷底牌仍在席 1"), KS.GetZones().GetHandCards(1).Contains(BaseCard));
		TestFalse(TEXT("未被误弃"), KS.GetZones().GetDiscardPile().Contains(BaseCard));
		TestTrue(TEXT("记录跳过默认弃置"), !KS.GetSettlementSkipNotes().IsEmpty());
	}

	// Part B: S28A.Phases（T04 挂起后正常摸牌绝不丢失 + D01 替摸挂起 + 弃牌后挂起换牌 + 结束阶段选席 1 跳整回合 + T08 挂起不提前换席）
	{
		// B1: T04 挂起恢复后正常摸牌 2 张真正生效
		FHKTurnKernelStartConfig CfgT04 = HeroKillM3MigrationTests::MakeStdConfig(3142ULL, 2, 1, 2);
		FHKTurnHookBehavior DrawStartSuspend;
		DrawStartSuspend.Registration.OwnerSeat = 0; DrawStartSuspend.Registration.SkillId = TEXT("T04_DRAW_SUSPEND");
		DrawStartSuspend.Registration.ListenMoment = EHKAtomicMoment::T04; DrawStartSuspend.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		DrawStartSuspend.RequiredPhase = EHeroKillTurnPhase::Draw;
		DrawStartSuspend.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly; DrawStartSuspend.bAskConfirm = true;
		CfgT04.HookBehaviors.Add(DrawStartSuspend);

		FHKTurnPhaseKernel KT; FString Err;
		TestTrue(TEXT("T04 挂起局开局"), KT.TryStart(CfgT04, Err));
		const int32 HandBefore = KT.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("进判定进摸牌触发 T04 挂起"), KT.TryAdvancePhase(Err) && KT.TryAdvancePhase(Err));
		TestTrue(TEXT("摸牌阶段 T04 挂起"), KT.HasOpenRequest());
		TestEqual(TEXT("挂起时未提前摸牌"), KT.GetZones().GetHandCards(0).Num(), HandBefore);
		const FHKDecisionRequest R = KT.GetOpenRequest();
		TestTrue(TEXT("恢复 T04 挂起"), KT.SubmitDecision({ R.BattleId, R.RequestSeq, R.ResponderSeat, R.Kind, true, 0ULL }, Err));
		TestEqual(TEXT("恢复后正常摸牌 2 张完整生效"), KT.GetZones().GetHandCards(0).Num(), HandBefore + 2);
		TestEqual(TEXT("D05 正常摸牌恰 1 次"), KT.CountFactsByMoment(EHKAtomicMoment::D05), 1);
	}
	{
		// B2: 完整复刻 S28A.Phases：D01 替摸挂起 + 弃牌后 T06 挂起换牌 + 结束阶段 T08 挂起选席 1 跳整回合且清到期状态
		FHKTurnKernelStartConfig Cfg = HeroKillM3MigrationTests::MakeStdConfig(3143ULL, 3, 2, 2);
		Cfg.HandLimitOverride = 10;

		FHKTurnHookBehavior DrawReplace;
		DrawReplace.Registration.OwnerSeat = 0; DrawReplace.Registration.SkillId = TEXT("S28A_DRAW_REPLACE");
		DrawReplace.Registration.ListenMoment = EHKAtomicMoment::D01; DrawReplace.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		DrawReplace.ActionKind = EHKTurnHookActionKind::ReplaceNormalDraw; DrawReplace.bAskConfirm = true;

		FHKTurnHookBehavior PostDiscardSwap;
		PostDiscardSwap.Registration.OwnerSeat = 0; PostDiscardSwap.Registration.SkillId = TEXT("S28A_POST_DISCARD_SWAP");
		PostDiscardSwap.Registration.ListenMoment = EHKAtomicMoment::T06; PostDiscardSwap.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		PostDiscardSwap.RequiredPhase = EHeroKillTurnPhase::Discard;
		PostDiscardSwap.ActionKind = EHKTurnHookActionKind::ExtraDrawCards; PostDiscardSwap.IntParam = 1; PostDiscardSwap.bAskConfirm = true;

		FHKTurnHookBehavior EndSkipSeat1;
		EndSkipSeat1.Registration.OwnerSeat = 0; EndSkipSeat1.Registration.SkillId = TEXT("S28A_END_SKIP_S1");
		EndSkipSeat1.Registration.ListenMoment = EHKAtomicMoment::T08; EndSkipSeat1.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		EndSkipSeat1.ActionKind = EHKTurnHookActionKind::ScheduleSkipSeatFullTurn; EndSkipSeat1.TargetSeatParam = 1; EndSkipSeat1.bAskConfirm = true;

		Cfg.HookBehaviors = { DrawReplace, PostDiscardSwap, EndSkipSeat1 };

		FHKTurnPhaseKernel K; FString Err;
		TestTrue(TEXT("S28A 六阶段全链路局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("Start -> Judgment"), K.TryAdvancePhase(Err));
		const int32 HandBeforeDraw = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("Judgment -> Draw 挂起 D01"), K.TryAdvancePhase(Err));
		auto Confirm = [&]() { const auto Req = K.GetOpenRequest(); return K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, true, 0ULL }, Err); };
		TestTrue(TEXT("确认 D01 替摸"), K.HasOpenRequest() && Confirm());
		TestEqual(TEXT("替摸后不补常规摸牌"), K.GetZones().GetHandCards(0).Num(), HandBeforeDraw);
		TestEqual(TEXT("已切入 Draw"), K.GetPhase(), EHeroKillTurnPhase::Draw);

		TestTrue(TEXT("Draw -> Play -> Discard"), K.TryAdvancePhase(Err) && K.TryEndPlay(0, Err));
		TestTrue(TEXT("Discard 挂起换牌"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("确认换牌摸 1"), K.HasOpenRequest() && Confirm());
		TestEqual(TEXT("换牌手牌 +1"), K.GetZones().GetHandCards(0).Num(), HandBeforeDraw + 1);
		TestEqual(TEXT("恢复后切入 End"), K.GetPhase(), EHeroKillTurnPhase::End);

		FHKTurnScopedStatus S1Expire; S1Expire.StatusId = TEXT("ST_TEMP_28A"); S1Expire.OwnerSeat = 1; S1Expire.AnchorSeat = 1; S1Expire.bExpireOnAnchorTurnArrive = true;
		TestTrue(TEXT("给席 1 挂到期状态"), K.TryAddStatus(S1Expire, Err));
		TestTrue(TEXT("End 推进挂起 T08 选人"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("T08 挂起期间不提前换席"), K.GetActiveSeat(), 0);
		TestTrue(TEXT("确认跳过席 1 整回合"), K.HasOpenRequest() && Confirm());
		TestEqual(TEXT("跳过席 1 后顺延至席 2"), K.GetActiveSeat(), 2);
		TestEqual(TEXT("席 1 到期状态已清空"), K.GetActiveStatuses().Num(), 0);
	}
	return true;
}

// 4. 迁入核销 S28B.Payment + S28B.Review.PaymentSimulatedTally（贯通真实提交链 + 7 席环距 + 进攻/防御马模拟移出 + ValidateMoveBatch）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM3S28BPaymentMigrationTest, "HeroKill.M3.Migration.S28B_SimulatedPaymentTallyRangeAndForbidSelf", HeroKillM3MigrationTests::Flags)
bool FHeroKillM3S28BPaymentMigrationTest::RunTest(const FString& Parameters)
{
	// 7 席局：覆盖 7 席存活环距（0->3 距离 3）、进攻马(-1)/防御马(+1)模拟移出、真实提交 1 杀后移除虎符被真实提交入口拒绝
	FHKTurnKernelStartConfig Cfg = HeroKillM3MigrationTests::MakeStdConfig(3281ULL, 7, 1, 1, 100, 20);
	Cfg.Deck.Entries.Reset();
	auto AddDeck = [&](const TCHAR* CardId, int32 Cnt)
	{
		FHeroKillDeckEntry E; E.CardId = CardId; E.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = Cnt;
		Cfg.Deck.Entries.Add(E);
	};
	AddDeck(TEXT("CARD_TALLY"), 1);
	AddDeck(TEXT("CARD_WEAPON3"), 1);
	AddDeck(TEXT("CARD_HAMMER"), 1);
	AddDeck(TEXT("CARD_OFF_HORSE"), 1);
	AddDeck(TEXT("CARD_DEF_HORSE"), 1);
	AddDeck(TEXT("CARD_STRIKE"), 15);
	Cfg.Deck.ExpectedTotalCount = 20;

	FHKCardEquipRuleInfo Tally; Tally.CardId = TEXT("CARD_TALLY"); Tally.Slot = EHeroKillEquipmentSlot::Weapon; Tally.AttackRange = 1; Tally.bGrantsUnlimitedStrike = true; Tally.bIsEquipment = true;
	FHKCardEquipRuleInfo W3; W3.CardId = TEXT("CARD_WEAPON3"); W3.Slot = EHeroKillEquipmentSlot::Weapon; W3.AttackRange = 3; W3.bIsEquipment = true;
	FHKCardEquipRuleInfo Hammer; Hammer.CardId = TEXT("CARD_HAMMER"); Hammer.Slot = EHeroKillEquipmentSlot::Weapon; Hammer.AttackRange = 3; Hammer.bForbidDiscardSelf = true; Hammer.bIsEquipment = true;
	FHKCardEquipRuleInfo OffH; OffH.CardId = TEXT("CARD_OFF_HORSE"); OffH.Slot = EHeroKillEquipmentSlot::OffensiveHorse; OffH.OffensiveDistanceDelta = -1; OffH.bIsEquipment = true;
	FHKCardEquipRuleInfo DefH; DefH.CardId = TEXT("CARD_DEF_HORSE"); DefH.Slot = EHeroKillEquipmentSlot::DefensiveHorse; DefH.DefensiveDistanceDelta = +1; DefH.bIsEquipment = true;
	Cfg.EquipRulesByCardId.Add(Tally.CardId, Tally);
	Cfg.EquipRulesByCardId.Add(W3.CardId, W3);
	Cfg.EquipRulesByCardId.Add(Hammer.CardId, Hammer);
	Cfg.EquipRulesByCardId.Add(OffH.CardId, OffH);
	Cfg.EquipRulesByCardId.Add(DefH.CardId, DefH);

	FHKTurnPhaseKernel K; FString Err;
	TestTrue(TEXT("7 席局开局"), K.TryStart(Cfg, Err));
	TestTrue(TEXT("到出牌阶段"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));

	auto FindCard = [&](const FString& CardId, int32 SkipId = 0) -> int32
	{
		for (const auto& Pair : K.GetZones().GetAllEntityCards())
		{
			if (Pair.Value.CardId == CardId && Pair.Key != SkipId) return Pair.Key;
		}
		return 0;
	};
	const int32 TallyId = FindCard(TEXT("CARD_TALLY"));
	const int32 W3Id = FindCard(TEXT("CARD_WEAPON3"));
	const int32 HammerId = FindCard(TEXT("CARD_HAMMER"));
	const int32 OffHorseId = FindCard(TEXT("CARD_OFF_HORSE"));
	const int32 DefHorseId = FindCard(TEXT("CARD_DEF_HORSE"));
	const int32 Strike1 = FindCard(TEXT("CARD_STRIKE"));
	const int32 Strike2 = FindCard(TEXT("CARD_STRIKE"), Strike1);
	int32 Strike3 = 0;
	for (const auto& Pair : K.GetZones().GetAllEntityCards())
	{
		if (Pair.Value.CardId == TEXT("CARD_STRIKE") && Pair.Key != Strike1 && Pair.Key != Strike2) { Strike3 = Pair.Key; break; }
	}

	auto PlaceCard = [&](int32 Id, const FHeroKillCardLocation& Dest)
	{
		const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(Id);
		if (C && C->Location == Dest) return true;
		FHeroKillCardMoveBatchRequest Req; FHeroKillCardMoveItem I; I.EntityCardId = Id; I.FromLocation = C->Location; I.ToLocation = Dest;
		Req.Items.Add(I);
		return K.TestOnly_MoveCardsDirect(Req, Err);
	};

	TestTrue(TEXT("布置虎符与三张杀"), PlaceCard(TallyId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon))
		&& PlaceCard(Strike1, FHeroKillCardLocation::MakeHand(0)) && PlaceCard(Strike2, FHeroKillCardLocation::MakeHand(0))
		&& PlaceCard(Strike3, FHeroKillCardLocation::MakeHand(0)));

	// A. 真实出牌提交第 1 杀 -> StrikesUsedThisTurn 变为 1；随后真实提交“移除唯一虎符再出杀”被 C01 零副作用拒绝
	FHKPlayIntentDraft FirstStrike;
	FirstStrike.ActorSeat = 0; FirstStrike.BackingCardIds = { Strike1 }; FirstStrike.TargetSeats = { 1 };
	FirstStrike.EffectiveCardId = TEXT("CARD_STRIKE"); FirstStrike.bIsStrikeIntent = true; FirstStrike.bRequireAttackRange = true;
	uint64 Root1 = 0ULL;
	TestTrue(TEXT("真实提交第 1 杀"), K.TrySetPlayIntentWithPayment(FirstStrike, Err) && K.TryCommitPlayIntent(0, Root1, Err));
	TestEqual(TEXT("StrikesUsedThisTurn 递增为 1"), K.GetStrikesUsedThisTurn(), 1);
	TestTrue(TEXT("收尾第 1 杀"), K.TryFinishPlayEvent(Root1, Err));

	FHKPlayIntentDraft DropTallyStrike;
	DropTallyStrike.ActorSeat = 0; DropTallyStrike.BackingCardIds = { TallyId }; DropTallyStrike.TargetSeats = { 1 };
	DropTallyStrike.EffectiveCardId = TEXT("CARD_STRIKE"); DropTallyStrike.bIsStrikeIntent = true; DropTallyStrike.bRequireAttackRange = true;
	const uint64 MoveSeqBefore = K.GetZones().GetLastMoveSeq();
	const int32 C02Before = K.CountFactsByMoment(EHKAtomicMoment::C02);
	uint64 RootBad = 0ULL;
	TestTrue(TEXT("设置移除虎符意图"), K.TrySetPlayIntentWithPayment(DropTallyStrike, Err));
	TestFalse(TEXT("真实提交入口拒绝移除唯一虎符再杀"), K.TryCommitPlayIntent(0, RootBad, Err));
	TestEqual(TEXT("拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), MoveSeqBefore);
	TestEqual(TEXT("拒绝后零 C02 发射"), K.CountFactsByMoment(EHKAtomicMoment::C02), C02Before);
	TestTrue(TEXT("取消失败意图"), K.TryCancelPlayIntent(0, Err));

	// 保留虎符仍可再杀（原 PaymentSimulatedTally 正例）
	FHKPaymentPrecheckInput KeepTallyPre;
	KeepTallyPre.ActorSeat = 0; KeepTallyPre.bIsPlayPhase = true; KeepTallyPre.bIsStrikeIntent = true; KeepTallyPre.bRequireAttackRange = true;
	KeepTallyPre.StrikesUsedThisTurn = K.GetStrikesUsedThisTurn(); KeepTallyPre.BackingCardIds = { Strike2 };
	KeepTallyPre.TargetSeats = { 1 }; KeepTallyPre.MinTargets = 1; KeepTallyPre.MaxTargets = 1;
	TestTrue(TEXT("保留虎符预检仍可再杀"), K.RunPaymentPrecheck(KeepTallyPre).bValid);
	FHKPlayIntentDraft KeepTallyStrike;
	KeepTallyStrike.ActorSeat = 0; KeepTallyStrike.BackingCardIds = { Strike2 }; KeepTallyStrike.TargetSeats = { 1 };
	KeepTallyStrike.EffectiveCardId = TEXT("CARD_STRIKE");
	uint64 RootKeep = 0ULL;
	TestTrue(TEXT("保留虎符真实再杀"), K.TrySetPlayIntentWithPayment(KeepTallyStrike, Err) && K.TryCommitPlayIntent(0, RootKeep, Err));
	TestEqual(TEXT("再杀后 StrikesUsedThisTurn=2"), K.GetStrikesUsedThisTurn(), 2);
	TestTrue(TEXT("收尾保留虎符再杀"), K.TryFinishPlayEvent(RootKeep, Err));

	// B. 7 席环距（0->2 基础距 2）+ 进攻马(-1)与防御马(+1)模拟移出对照
	TestTrue(TEXT("布置进攻马与席 2 防御马"), PlaceCard(OffHorseId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::OffensiveHorse))
		&& PlaceCard(DefHorseId, FHeroKillCardLocation::MakeEquipment(2, EHeroKillEquipmentSlot::DefensiveHorse)));

	// 保留进攻马打席 2：2 - 1 + 1 = 2；若配射程 2 需求（或 0->3 距 3-1=2 配射程 2），移出进攻马后 0->2 距变 3 超距！
	FHKPaymentPrecheckInput HorseCheck;
	HorseCheck.ActorSeat = 0; HorseCheck.bRequireDistance = true; HorseCheck.MaxAllowedDistance = 2; HorseCheck.TargetSeats = { 2 };
	HorseCheck.BackingCardIds = { Strike3 };
	const auto KeepHorseRes = K.RunPaymentPrecheck(HorseCheck);
	TestTrue(TEXT("保留进攻马时 0->2 有效距 2 合法"), KeepHorseRes.bValid && KeepHorseRes.ComputedTargetDistances[0] == 2);

	HorseCheck.BackingCardIds = { OffHorseId }; // 模拟移出进攻马 -> 0->2 距变为 2 + 1 = 3 > 2
	const auto DropHorseRes = K.RunPaymentPrecheck(HorseCheck);
	TestFalse(TEXT("模拟移出进攻马后受防御马影响距变 3 拒绝"), DropHorseRes.bValid);
	TestEqual(TEXT("计算距精确为 3"), DropHorseRes.ComputedTargetDistances[0], 3);

	// 7 席对角 0->3（基础距 3）保留进攻马为 2，移出进攻马为 3
	FHKPaymentPrecheckInput Ring7Check;
	Ring7Check.ActorSeat = 0; Ring7Check.bRequireDistance = true; Ring7Check.MaxAllowedDistance = 2; Ring7Check.TargetSeats = { 3 };
	Ring7Check.BackingCardIds = { Strike3 };
	TestTrue(TEXT("7 席 0->3 挂进攻马距 2 合法"), K.RunPaymentPrecheck(Ring7Check).bValid);
	Ring7Check.BackingCardIds = { OffHorseId };
	TestFalse(TEXT("7 席 0->3 移出进攻马距 3 拒绝"), K.RunPaymentPrecheck(Ring7Check).bValid);

	// 实际模拟移出防御马：先卸进攻马，保留防御马时 0->2 距 3，真实移出后距 2
	TestTrue(TEXT("卸下进攻马以单独观察防御马"), PlaceCard(OffHorseId, FHeroKillCardLocation::MakeDiscardPile()));
	FHKPaymentPrecheckInput DefHorseCheck;
	DefHorseCheck.ActorSeat = 0; DefHorseCheck.bRequireDistance = true; DefHorseCheck.MaxAllowedDistance = 2; DefHorseCheck.TargetSeats = { 2 };
	DefHorseCheck.BackingCardIds = { Strike3 };
	const auto KeepDefRes = K.RunPaymentPrecheck(DefHorseCheck);
	TestFalse(TEXT("保留防御马时 0->2 有效距超 2"), KeepDefRes.bValid);
	TestEqual(TEXT("保留防御马计算距精确为 3"), KeepDefRes.ComputedTargetDistances[0], 3);
	TestTrue(TEXT("真实移出席 2 防御马"), PlaceCard(DefHorseId, FHeroKillCardLocation::MakeDiscardPile()));
	const auto DropDefRes = K.RunPaymentPrecheck(DefHorseCheck);
	TestTrue(TEXT("移出防御马后 0->2 距回到 2 合法"), DropDefRes.bValid);
	TestEqual(TEXT("移出防御马后计算距精确为 2"), DropDefRes.ComputedTargetDistances[0], 2);

	// 弃武器后超距：装备射程 3 武器可打席 3，把武器当底牌打出后剩余射程 1 拒绝
	TestTrue(TEXT("卸下虎符并布置射程 3 武器"), PlaceCard(TallyId, FHeroKillCardLocation::MakeDiscardPile())
		&& PlaceCard(W3Id, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon)));
	FHKPaymentPrecheckInput WeaponRange;
	WeaponRange.ActorSeat = 0; WeaponRange.bIsStrikeIntent = true; WeaponRange.bRequireAttackRange = true;
	WeaponRange.MinTargets = 1; WeaponRange.MaxTargets = 1; WeaponRange.TargetSeats = { 3 };
	WeaponRange.BackingCardIds = { Strike3 };
	TestTrue(TEXT("持射程 3 武器可打席 3"), K.RunPaymentPrecheck(WeaponRange).bValid);
	WeaponRange.BackingCardIds = { W3Id };
	WeaponRange.bAllowEquipmentZone = true;
	const uint64 SeqW3 = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("弃武器后超距拒绝"), K.RunPaymentPrecheck(WeaponRange).bValid);
	TestEqual(TEXT("弃武器超距预检零变更"), K.GetZones().GetLastMoveSeq(), SeqW3);

	// C. 博浪锤禁弃自身 + ValidateMoveBatch 自移/非法位置一致性拒绝
	TestTrue(TEXT("换装博浪锤"), PlaceCard(W3Id, FHeroKillCardLocation::MakeDiscardPile())
		&& PlaceCard(HammerId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon)));
	FHKPaymentPrecheckInput PayHammer;
	PayHammer.ActorSeat = 0; PayHammer.BackingCardIds = { Strike3 }; PayHammer.CostCardIds = { HammerId };
	PayHammer.TriggeringEquipEntityId = HammerId; PayHammer.TargetSeats = { 1 };
	TestFalse(TEXT("博浪锤禁弃自身"), K.RunPaymentPrecheck(PayHammer).bValid);

	FHeroKillCardMoveBatchRequest SelfMove;
	FHeroKillCardMoveItem SM; SM.EntityCardId = Strike3; SM.FromLocation = FHeroKillCardLocation::MakeHand(0); SM.ToLocation = FHeroKillCardLocation::MakeHand(0);
	SelfMove.Items.Add(SM);
	TestFalse(TEXT("ValidateMoveBatch 拒绝原地自移"), FHKPrecheckService::ValidateMoveBatch(K.GetZones(), SelfMove, Err));

	FHeroKillCardMoveBatchRequest BadSettle;
	FHeroKillCardMoveItem BS; BS.EntityCardId = Strike3; BS.FromLocation = FHeroKillCardLocation::MakeHand(0);
	BS.ToLocation.Zone = EHeroKillCardZone::Settlement; BS.ToLocation.SettlementEventId = 0ULL; // 非法 0 事件号
	BadSettle.Items.Add(BS);
	TestFalse(TEXT("ValidateMoveBatch 拒绝非法 0 号结算区"), FHKPrecheckService::ValidateMoveBatch(K.GetZones(), BadSettle, Err));
	return true;
}

#endif
