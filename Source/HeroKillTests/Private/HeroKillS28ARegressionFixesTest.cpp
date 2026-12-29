// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28A R1/R2 回归修复 4 项（父帧恢复/转移/标记/决斗、无懈环/判定锁/延时、死亡预算重叠 B76/B289、改判来源取消顺序与 B132）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，4 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28ARegTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 Seats = 3, bool bPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = bPlay;
		Cfg.Deck.DeckId = TEXT("DECK_S28A_REG"); Cfg.Deck.Name = TEXT("S28A 回归牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		const TCHAR* Ids[] = { TEXT("CARD_STRIKE"), TEXT("CARD_NULLIFY"), TEXT("CARD_DUEL"), TEXT("CARD_DEMO_DELAY_SKIP"), TEXT("CARD_STRIKE"), TEXT("CARD_OTHER") };
		for (int32 i = 0; i < 24; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = Ids[i % UE_ARRAY_COUNT(Ids)];
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}

	static bool AdvanceToNextTurn(FHKBattleFlowKernel& K, FString& OutErr)
	{
		const int32 StartSeat = K.GetTurnOwnerSeat();
		for (int32 Guard = 0; Guard < 16 && K.GetTurnOwnerSeat() == StartSeat && K.GetOutcome() == EHKBattleOutcome::InProgress; ++Guard)
		{
			if (K.HasOpenRequest())
			{
				if (!HKLoadoutParity::DeclineAll(K, OutErr)) return false;
				continue;
			}
			if (K.GetPhase() == EHeroKillTurnPhase::Play)
			{
				if (!K.TryEndPlay(StartSeat, OutErr)) return false;
			}
			else if (K.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Seat = K.GetTurnOwnerSeat();
				const int32 HandNum = K.GetZones().GetHandCards(Seat).Num();
				const int32 Limit = FMath::Max(0, K.FindPlayer(Seat)->CurrentHp);
				if (HandNum > Limit)
				{
					TArray<int32> Drop;
					for (int32 i = 0; i < HandNum - Limit; ++i) Drop.Add(K.GetZones().GetHandCards(Seat)[i]);
					if (!K.TryDiscardForTurn(Seat, Drop, OutErr)) return false;
				}
				else if (!K.TryAdvancePhase(OutErr)) return false;
			}
			else
			{
				if (!K.TryAdvancePhase(OutErr)) return false;
			}
		}
		return K.GetTurnOwnerSeat() != StartSeat;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28AR1To4RegressionTest, "HeroKill.S28A.ReviewR1.ParentResumeTransferMarksAndDuel", HeroKillS28ARegTests::Flags)
bool FHeroKillS28AR1To4RegressionTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 原决斗 + 双层反无懈 + 轮流出杀不占主动次数 + 决斗濒死非终局阵亡。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(2811ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DUEL");
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
		Duel.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Duel.TargetSeats = { 1 }; Duel.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起决斗"), K.TryBeginTrick(Duel, Ev, Err));
		TestTrue(TEXT("跳过无懈与出杀响应"), HKLoadoutParity::DeclineAll(K, Err));
		TestEqual(TEXT("决斗结算席1扣1血"), K.FindPlayer(1)->CurrentHp, 3);

		Cfg.Deck.Entries[2].CardId = TEXT("CARD_NULLIFY");
		Cfg.Deck.Entries[3].CardId = TEXT("CARD_STRIKE");
		Cfg.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("决斗反无懈局"), B.TryStart(Cfg, Err) && B.TryBeginTrick(Duel, Ev, Err))) return false;
		int32 Layers = 0;
		for (int32 Step = 0; Step < 12 && B.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond; ++Step)
		{
			const bool bPlay = Layers < 2 && B.GetOpenRequest().ResponderSeat == Layers + 1;
			auto Reply = HKLoadoutParity::Reply(B, bPlay);
			if (bPlay) Reply.ChosenEntityCardId = 2 + Layers++;
			if (!TestTrue(TEXT("逐层无懈"), B.SubmitDecision(Reply, Err))) return false;
		}
		TestEqual(TEXT("反无懈恢复决斗"), Layers, 2);
		for (int32 Seat : {1, 0})
		{
			if (!TestTrue(TEXT("决斗轮流响应"), B.GetOpenFlowRequestKind() == EHKFlowRequestKind::DuelResponseSlash
				&& B.GetOpenRequest().ResponderSeat == Seat)) return false;
			auto Slash = HKLoadoutParity::Reply(B, true);
			Slash.ChosenEntityCardId = 4 + Seat;
			TestTrue(TEXT("交杀续决斗"), B.SubmitDecision(Slash, Err));
			TestEqual(TEXT("响应不占主动杀次数"), B.GetStrikesUsedThisTurn(), 0);
		}
		TestEqual(TEXT("再次轮到席一"), B.GetOpenRequest().ResponderSeat, 1);
		TestTrue(TEXT("放弃续杀"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
		TestEqual(TEXT("决斗内求药"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		TestTrue(TEXT("无人救援"), HKLoadoutParity::DeclineAll(B, Err));
		TestFalse(TEXT("决斗失败者死亡"), B.FindPlayer(1)->bAlive);
		TestEqual(TEXT("仍有敌席继续对局"), B.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("仅一次决斗失败"), B.CountFactsByMoment(EHKAtomicMoment::N09), 1);
		TestTrue(TEXT("决斗死亡后结清守恒"), !B.HasOpenRequest() && B.GetZones().VerifyConservation(Err));
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 2. 嵌套杀返回父决斗重签新序号，拒绝子号重放；整笔转伤救回清栈可续行。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28111ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DUEL");
		FHKFlowListenerSpec Nested;
		Nested.Registration.OwnerSeat = 2; Nested.Registration.SkillId = TEXT("SK_NEST_IN_DUEL");
		Nested.Registration.HandlerId = TEXT("EFF_NEST"); Nested.Registration.ListenMoment = EHKAtomicMoment::N08;
		Nested.Registration.SubscriptionRelation = EHKSubscriptionRelation::Responder;
		Nested.Registration.EffectTargetRule = EHKEffectTargetRule::FactActor;
		Nested.Registration.bMandatory = true;
		Nested.Registration.LimitPerTurn = 1;
		Nested.Action = EHKFlowListenerAction::CounterStrikeBack;
		Cfg.Listeners.Add(Nested);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("决斗嵌套局开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
		Duel.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Duel.TargetSeats = { 2 }; Duel.Amount = 1;
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("发起决斗触发 N08 嵌套反击杀"), K.TryBeginTrick(Duel, Ev, Err))) return false;
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("进入内层嵌套杀防闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("内层防闪为席 0"), K.GetOpenRequest().ResponderSeat, 0);
		const uint64 ChildSeq = K.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("席 0 放弃内层杀扣 1 血"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("席 0 扣 1 血"), K.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("恢复父决斗出杀请求"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DuelResponseSlash);
		TestEqual(TEXT("父决斗响应席仍为 2"), K.GetOpenRequest().ResponderSeat, 2);
		TestTrue(TEXT("父请求重签新号"), K.GetOpenRequest().RequestSeq > ChildSeq);
		auto ReplayChild = HKLoadoutParity::Reply(K, false); ReplayChild.RequestSeq = ChildSeq;
		TestFalse(TEXT("子请求序号重放拒绝"), K.SubmitDecision(ReplayChild, Err));
		TestTrue(TEXT("结清父决斗"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("栈清空"), K.GetFrameStackDepth(), 0);
		TestTrue(TEXT("决斗嵌套守恒"), K.GetZones().VerifyConservation(Err));

		// 整笔转伤濒死救回后栈清空、可正常 TryEndPlay。
		FHKBattleFlowStartConfig TCfg = HeroKillS28ARegTests::MakeConfig(28112ULL, 3, true);
		TCfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		TCfg.Deck.Entries[1].CardId = TEXT("CARD_PEACH");
		TCfg.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_PEACH")).Heal = 1;
		FHKBattleFlowKernel T;
		if (!TestTrue(TEXT("转伤救回局开局"), T.TryStart(TCfg, Err))) return false;
		const int32 Peach1 = T.GetZones().GetHandCards(1)[0];
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 2; Dmg.BaseAmount = 4; Dmg.AllowedTransferTargets = { 1, 2 };
		TestTrue(TEXT("发起可转伤 4 点"), T.TryBeginDamage(Dmg, Ev, Err));
		auto Trans = HKLoadoutParity::Reply(T, true); Trans.ChosenTargetSeat = 1;
		TestTrue(TEXT("整笔转至席 1"), T.SubmitDecision(Trans, Err));
		TestEqual(TEXT("B87 连续转伤窗问席 1"), T.GetOpenFlowRequestKind(), EHKFlowRequestKind::DamageTransferChoice);
		TestTrue(TEXT("席 1 放弃回传，扣血濒死"), T.SubmitDecision(HKLoadoutParity::Reply(T, false), Err));
		TestEqual(TEXT("进求药先问 0"), T.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		TestEqual(TEXT("先问 0"), T.GetOpenRequest().ResponderSeat, 0);
		TestTrue(TEXT("席 0 让过"), T.SubmitDecision(HKLoadoutParity::Reply(T, false), Err));
		auto Rescue = HKLoadoutParity::Reply(T, true); Rescue.ChosenEntityCardId = Peach1;
		TestTrue(TEXT("席 1 自救"), T.SubmitDecision(Rescue, Err));
		TestEqual(TEXT("救回至 1 血"), T.FindPlayer(1)->CurrentHp, 1);
		TestEqual(TEXT("栈彻底清空"), T.GetFrameStackDepth(), 0);
		TestFalse(TEXT("无残留请求"), T.HasOpenRequest());
		TestTrue(TEXT("可正常结束出牌"), T.TryEndPlay(0, Err));
	}

	// 3. 锁结果与防具相反方向重算 + 拒绝回传 2->1->2 + 决斗双响应多轮保持需 2 杀。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28113ULL, 3, true);
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Cfg.SeatProfiles.FindOrAdd(0).bHasBaoTouSnapshot = true;
		Cfg.SeatProfiles.FindOrAdd(0).BaoTouHandThreshold = 2;
		Cfg.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
		Cfg.SeatProfiles.FindOrAdd(1).bHasChenYuTransfer = true;
		Cfg.SeatProfiles.FindOrAdd(1).bChenYuRequiresCard = false;
		Cfg.SeatProfiles.FindOrAdd(2).bHasArmorDodgeJudge = true;
		Cfg.SeatProfiles.FindOrAdd(2).bHasChenYuTransfer = true;
		Cfg.SeatProfiles.FindOrAdd(2).bChenYuRequiresCard = false;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("锁结果转移局"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("席 1 补至 3 手牌脱离豹头"), K.TestOnly_MoveCardDirect(K.GetZones().GetDrawPile()[0], FHeroKillCardLocation::MakeHand(1), Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 2 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("0 杀 2（2 满足豹头）"), K.TryBeginStrike(In, Ev, Err));
		auto To1 = HKLoadoutParity::Reply(K, true); To1.ChosenTargetSeat = 1;
		TestTrue(TEXT("转移 2 -> 1"), K.SubmitDecision(To1, Err));
		const uint64 SeqAt1 = K.GetOpenRequest().RequestSeq;
		auto BackTo2 = HKLoadoutParity::Reply(K, true); BackTo2.ChosenTargetSeat = 2;
		TestFalse(TEXT("拒绝回传 1 -> 2"), K.SubmitDecision(BackTo2, Err));
		TestEqual(TEXT("拒回传序号不变"), K.GetOpenRequest().RequestSeq, SeqAt1);
		TestTrue(TEXT("1 放弃转移"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("新目标 1 不继承豹头强命，开放出闪与防具"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		auto Arm = HKLoadoutParity::Reply(K, true); Arm.bUseArmorZeroBacking = true;
		TestTrue(TEXT("新目标 1 重新启用防具判定"), K.SubmitDecision(Arm, Err));
		TestTrue(TEXT("结清守恒"), HKLoadoutParity::DeclineAll(K, Err) && K.GetZones().VerifyConservation(Err));

		// 决斗双响应多轮（第 2 轮目标仍须出 2 杀，不重置为 1）。
		FHKBattleFlowStartConfig DCfg = HeroKillS28ARegTests::MakeConfig(28114ULL, 2, true);
		DCfg.OpeningCardsPerSeat = 4;
		for (int32 i = 0; i < 12; ++i) DCfg.Deck.Entries[i].CardId = TEXT("CARD_STRIKE");
		DCfg.Deck.Entries[0].CardId = TEXT("CARD_DUEL");
		DCfg.SeatProfiles.FindOrAdd(0).bHasDuelDoubleSlash = true;
		FHKBattleFlowKernel D;
		if (!TestTrue(TEXT("双杀决斗开局"), D.TryStart(DCfg, Err))) return false;
		FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
		Duel.BackingCardIds = { D.GetZones().GetHandCards(0)[0] }; Duel.TargetSeats = { 1 }; Duel.Amount = 1;
		TestTrue(TEXT("发起双杀决斗"), D.TryBeginTrick(Duel, Ev, Err));
		while (D.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过无懈"), D.SubmitDecision(HKLoadoutParity::Reply(D, false), Err));
		}
		auto PlaySlash = [&](int32 Seat)
		{
			if (!TestEqual(TEXT("决斗轮到指定席"), D.GetOpenRequest().ResponderSeat, Seat)) return false;
			auto R = HKLoadoutParity::Reply(D, true); R.ChosenEntityCardId = D.GetZones().GetHandCards(Seat)[0];
			return TestTrue(TEXT("决斗出杀"), D.SubmitDecision(R, Err));
		};
		// 第 1 轮：席 1 须出 2 杀，席 0 出 1 杀。
		if (!PlaySlash(1) || !PlaySlash(1) || !PlaySlash(0)) return false;
		// 第 2 轮：席 1 仍须出 2 杀（不得退化为 1 杀），随后席 0 放弃扣 1 血。
		if (!PlaySlash(1) || !PlaySlash(1)) return false;
		TestEqual(TEXT("第 2 轮轮回席 0"), D.GetOpenRequest().ResponderSeat, 0);
		TestTrue(TEXT("席 0 放弃扣 1 血"), D.SubmitDecision(HKLoadoutParity::Reply(D, false), Err));
		TestEqual(TEXT("席 0 扣 1 血"), D.FindPlayer(0)->CurrentHp, 3);
		TestTrue(TEXT("双杀决斗守恒"), D.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28AR5To7RegressionTest, "HeroKill.S28A.ReviewR1.NullifyRingJudgeLockAndDelayed", HeroKillS28ARegTests::Flags)
bool FHeroKillS28AR5To7RegressionTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 原画地放置与推进 + 正式入口同名禁重。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(2812ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DELAY_SKIP");
		Cfg.Deck.Entries[3].CardId = TEXT("CARD_DEMO_DELAY_SKIP");
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		const auto H0 = K.GetZones().GetHandCards(0);
		TestTrue(TEXT("放置延时画地至席1"), K.TryPlaceDelayedTrick(0, 1, H0[0], TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
		TestFalse(TEXT("正式入口同名画地禁重"), K.TryPlaceDelayedTrick(0, 1, H0[1], TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
		TestEqual(TEXT("席1判定区有1张延时锦囊"), K.GetZones().GetJudgmentCards(1).Num(), 1);
		TestTrue(TEXT("推进至席1判定阶段并结清"), HeroKillS28ARegTests::AdvanceToNextTurn(K, Err)
			&& K.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(K, Err));
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 2. 三席双层反无懈（第三席 1 反制）+ 取消锁与嵌套内外改判分席不串席。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28121ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_NULLIFY");
		Cfg.Deck.Entries[2].CardId = TEXT("CARD_NULLIFY");
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("三席反无懈开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DrawId = K.GetZones().GetHandCards(0)[0];
		const int32 N1 = K.GetZones().GetHandCards(1)[0];
		const int32 N2 = K.GetZones().GetHandCards(2)[0];
		const int32 H0Before = K.GetZones().GetHandCards(0).Num();
		FHKTrickActionInput Draw; Draw.ActorSeat = 0; Draw.Kind = EHKTrickKind::NormalDraw; Draw.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		Draw.BackingCardIds = { DrawId }; Draw.TargetSeats = { 0 }; Draw.Amount = 2;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起摸牌锦囊"), K.TryBeginTrick(Draw, Ev, Err));
		// 逐层验证三席反无懈环重开顺序与错牌拒绝保号：席 2 打第 1 层 -> 重开先问席 0 -> 席 0 让过 -> 第三席 1 错牌拒保号后打第 2 层 -> 整环 2->0->1 放弃。
		bool bPlayed2 = false, bReopenAsked0 = false, bTestedWrongCard = false, bPlayed1 = false;
		TArray<int32> Layer2PassOrder;
		for (int32 Step = 0; Step < 20 && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond; ++Step)
		{
			const int32 RespSeat = K.GetOpenRequest().ResponderSeat;
			auto R = HKLoadoutParity::Reply(K, false);
			if (!bPlayed2 && RespSeat == 2)
			{
				R.bAccept = true; R.ChosenEntityCardId = N2; bPlayed2 = true;
			}
			else if (bPlayed2 && !bPlayed1)
			{
				if (RespSeat == 0) { bReopenAsked0 = true; }
				else if (RespSeat == 1)
				{
					if (!bTestedWrongCard)
					{
						const uint64 SeqBeforeBad = K.GetOpenRequest().RequestSeq;
						auto BadN = HKLoadoutParity::Reply(K, true);
						BadN.ChosenEntityCardId = K.GetZones().GetHandCards(1)[1];
						TestFalse(TEXT("无懈窗提交非无懈牌拒绝"), K.SubmitDecision(BadN, Err));
						TestEqual(TEXT("错牌拒绝保留原号"), K.GetOpenRequest().RequestSeq, SeqBeforeBad);
						bTestedWrongCard = true;
					}
					R.bAccept = true; R.ChosenEntityCardId = N1; bPlayed1 = true;
				}
			}
			else if (bPlayed1)
			{
				Layer2PassOrder.Add(RespSeat);
			}
			if (!TestTrue(TEXT("无懈环推进"), K.SubmitDecision(R, Err))) return false;
		}
		TestTrue(TEXT("席 2 先无懈、重开先问席 0 且第三席 1 反无懈"), bPlayed2 && bReopenAsked0 && bTestedWrongCard && bPlayed1);
		TestEqual(TEXT("第 2 层反无懈后整环 3 席均获询问"), Layer2PassOrder.Num(), 3);
		TestEqual(TEXT("偶数层生效摸 2 张"), K.GetZones().GetHandCards(0).Num(), H0Before - 1 + 2);
		TestTrue(TEXT("三席反无懈守恒"), K.GetZones().VerifyConservation(Err));

		// 翻前取消锁（B191）：技能判定翻前取消后同回合封锁该来源，再触发不再打开窗口。
		{
			FHKBattleFlowStartConfig LockCfg = HeroKillS28ARegTests::MakeConfig(281215ULL, 3, true);
			LockCfg.SeatProfiles.FindOrAdd(2).bHasBeforeJudgeCancel = true;
			LockCfg.SeatProfiles.FindOrAdd(2).bBeforeJudgeCancelRequiresCard = false;
			FHKFlowListenerSpec LockJ;
			LockJ.Registration.OwnerSeat = 0; LockJ.Registration.SkillId = TEXT("SK_LOCK_R1_06");
			LockJ.Registration.HandlerId = TEXT("EFF_LOCK_J"); LockJ.Registration.ListenMoment = EHKAtomicMoment::H08;
			LockJ.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
			LockJ.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
			LockJ.Registration.bMandatory = true;
			LockJ.Action = EHKFlowListenerAction::JudgmentDraw; LockJ.JudgmentColor = EHeroKillCardColor::Red;
			LockCfg.Listeners.Add(LockJ);
			FHKBattleFlowKernel LK;
			if (!TestTrue(TEXT("取消锁局开局"), LK.TryStart(LockCfg, Err))) return false;
			const auto* LockSrc = LK.GetRegistry().GetAllInstances().FindByPredicate([](const FHKSourceInstance& V)
			{
				return V.Spec.OwnerSeat == 0 && V.Spec.SkillId == TEXT("SK_LOCK_R1_06");
			});
			if (!TestNotNull(TEXT("取消锁技能在位"), LockSrc)) return false;
			FHKDamageInput LockDmg; LockDmg.SourceSeat = 0; LockDmg.TargetSeat = 1; LockDmg.BaseAmount = 1;
			TestTrue(TEXT("触发技能判定进入翻前取消"), LK.TryBeginDamage(LockDmg, Ev, Err) && LK.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeBeforeCancel);
			TestTrue(TEXT("席 2 翻前取消 SK_LOCK_R1_06"), LK.SubmitDecision(HKLoadoutParity::Reply(LK, true), Err));
			TestTrue(TEXT("来源施加本回合封锁令牌"), LockSrc->DisableTokens.Contains(TEXT("JudgeCancelTurnLock")));
			TestEqual(TEXT("取消不产生 J04 翻牌"), LK.CountFactsByMoment(EHKAtomicMoment::J04), 0);
			TestTrue(TEXT("同回合再触发被封锁不再开窗"), LK.TryBeginDamage(LockDmg, Ev, Err) && !LK.HasOpenRequest());
		}

		// 内外嵌套改判分席：外层判定席 0（改判席 1）在 J04 时触发内层判定席 2（改判席 2），内层结清后外层仍问席 1 并执行改判。
		FHKBattleFlowStartConfig JCfg = HeroKillS28ARegTests::MakeConfig(28122ULL, 3, true);
		JCfg.SeatProfiles.FindOrAdd(1).bHasJudgeModify = true;
		JCfg.SeatProfiles.FindOrAdd(2).bHasJudgeModify = true;
		FHKFlowListenerSpec InnerJ;
		InnerJ.Registration.OwnerSeat = 2; InnerJ.Registration.SkillId = TEXT("SK_INNER_JUDGE");
		InnerJ.Registration.HandlerId = TEXT("EFF_INNER_J"); InnerJ.Registration.ListenMoment = EHKAtomicMoment::J04;
		InnerJ.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		InnerJ.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		InnerJ.Registration.bMandatory = true; InnerJ.Registration.LimitPerTurn = 1;
		InnerJ.Action = EHKFlowListenerAction::JudgmentDraw; InnerJ.JudgmentColor = EHeroKillCardColor::Red;
		JCfg.Listeners.Add(InnerJ);
		FHKBattleFlowKernel J;
		if (!TestTrue(TEXT("内外改判局开局"), J.TryStart(JCfg, Err))) return false;
		const int32 OuterFlip = J.GetZones().GetDrawPile()[0];
		const int32 Seat1Mod = J.GetZones().GetHandCards(1)[0];
		FHKJudgmentInput OuterIn; OuterIn.JudgeSeat = 0; OuterIn.RequiredColor = EHeroKillCardColor::Red;
		TestTrue(TEXT("发起外层判定触发内层嵌套判定"), J.TryBeginJudgment(OuterIn, Ev, Err));
		// 内层判定由席 2 发起，改判逆时针先问席 2（不串到外层的席 1）。
		TestEqual(TEXT("内层改判先问席 2"), J.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeModifyCard);
		TestEqual(TEXT("内层应答席为 2"), J.GetOpenRequest().ResponderSeat, 2);
		TestTrue(TEXT("内层席 2 放弃"), J.SubmitDecision(HKLoadoutParity::Reply(J, false), Err));
		TestEqual(TEXT("内层再问席 1"), J.GetOpenRequest().ResponderSeat, 1);
		TestTrue(TEXT("内层席 1 放弃，弹出恢复外层"), J.SubmitDecision(HKLoadoutParity::Reply(J, false), Err));
		TestEqual(TEXT("外层改判恢复仍问席 1"), J.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeModifyCard);
		TestEqual(TEXT("外层应答席为 1"), J.GetOpenRequest().ResponderSeat, 1);
		auto OuterMod = HKLoadoutParity::Reply(J, true); OuterMod.ChosenEntityCardId = Seat1Mod;
		TestTrue(TEXT("外层席 1 执行改判替换旧牌"), J.SubmitDecision(OuterMod, Err));
		TestTrue(TEXT("外层旧翻牌立即入弃堆"), J.GetZones().GetDiscardPile().Contains(OuterFlip));
		TestTrue(TEXT("结清外层改判"), HKLoadoutParity::DeclineAll(J, Err));
		TestTrue(TEXT("内外改判守恒"), J.GetZones().VerifyConservation(Err));
	}

	// 3. 雷留原席 1（非发起席 0）且下一张延时画地照常结算；旧 OTHER 黑桃命中摸一效果差异留待第 2 批硬停点裁决。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28123ULL, 3, true);
		// 判定翻牌：第一张给雷（红桃安全不炸），第二张给画地（黑桃生效跳过出牌）。
		Cfg.Deck.Entries[6].Suit = EHeroKillCardSuit::Heart;
		Cfg.Deck.Entries[7].Suit = EHeroKillCardSuit::Spade;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("雷留原席接画地开局"), K.TryStart(Cfg, Err))) return false;
		const int32 ImprisonId = K.GetZones().GetHandCards(0)[0];
		const int32 L0 = K.GetZones().GetHandCards(0)[1];
		const int32 L1 = K.GetZones().GetHandCards(1)[0];
		const int32 L2 = K.GetZones().GetHandCards(2)[0];
		// 先放画地到席 1，再放雷到席 0、1、2 -> 席 1 判定区 LIFO 先判雷再判画地。
		TestTrue(TEXT("先放画地再放三雷"), K.TestOnly_PlaceDelayedTrickSetup(1, ImprisonId, TEXT("CARD_IMPRISON"), false, Err)
			&& K.TestOnly_PlaceDelayedTrickSetup(0, L0, TEXT("CARD_LIGHTNING"), true, Err)
			&& K.TestOnly_PlaceDelayedTrickSetup(1, L1, TEXT("CARD_LIGHTNING"), true, Err)
			&& K.TestOnly_PlaceDelayedTrickSetup(2, L2, TEXT("CARD_LIGHTNING"), true, Err));
		TestTrue(TEXT("推进至席 1 判定阶段"), HeroKillS28ARegTests::AdvanceToNextTurn(K, Err)
			&& K.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(K, Err));
		TestTrue(TEXT("雷 L1 留回持有者席 1"), K.GetZones().GetJudgmentCards(1).Contains(L1));
		TestEqual(TEXT("席 0 仍仅有原雷 L0"), K.GetZones().GetJudgmentCards(0).Num(), 1);
		TestFalse(TEXT("下一张画地已照常结算并弃置离区"), K.GetZones().GetJudgmentCards(1).Contains(ImprisonId));
		TestTrue(TEXT("画地已进入弃牌堆"), K.GetZones().GetDiscardPile().Contains(ImprisonId));
		TestTrue(TEXT("画地生效挂上跳过出牌标记"), K.IsPhaseScheduledToSkip(1, EHeroKillTurnPhase::Play));
		TestTrue(TEXT("多延时守恒"), K.GetZones().VerifyConservation(Err));
	}
	// 4. 5A：三席同雷留置原席 + 后置自定义 OTHER（黑桃命中摸 1）：确认雷 L1 留当前持有席 1（非起源席 0）、OTHER 离区入弃堆、席 1 手牌 +1。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28123ULL, 3, true);
		Cfg.BaseDrawPerTurn = 0;
		// 席 1 判定阶段 LIFO：先判雷 L1（翻第 1 张红桃 7 不命中 -> 留回席 1），再判 OTHER（翻第 2 张黑桃 5 命中 -> 弃置并摸 1）。
		Cfg.Deck.Entries[6].Suit = EHeroKillCardSuit::Heart;
		FHeroKillCardRank::TryCreatePhysical(7, Cfg.Deck.Entries[6].Rank);
		Cfg.Deck.Entries[7].Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(5, Cfg.Deck.Entries[7].Rank);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("5A 雷留原席接 OTHER 摸一局开局"), K.TryStart(Cfg, Err))) return false;
		const int32 OtherId = K.GetZones().GetHandCards(0)[0];
		const int32 L0 = K.GetZones().GetHandCards(0)[1];
		const int32 L1 = K.GetZones().GetHandCards(1)[0];
		const int32 L2 = K.GetZones().GetHandCards(2)[0];
		FHKTestDelayedSpec OtherSpec;
		OtherSpec.EffectiveCardId = TEXT("OTHER");
		OtherSpec.bHasSuit = true;
		OtherSpec.MatchSuit = EHeroKillCardSuit::Spade;
		OtherSpec.DrawOnSuccess = 1;
		// 先放 OTHER 到席 1，再放三雷到 0/1/2，确保席 1 判定区 LIFO 顺序为 [OTHER, L1] -> 先判 L1 再判 OTHER。
		if (!TestTrue(TEXT("先放 OTHER 再放三雷"),
			K.TestOnly_ValidateAndPlaceCustomDelayed(0, 1, OtherId, OtherSpec, Err)
			&& K.TestOnly_PlaceDelayedTrickSetup(0, L0, TEXT("CARD_LIGHTNING"), true, Err)
			&& K.TestOnly_PlaceDelayedTrickSetup(1, L1, TEXT("CARD_LIGHTNING"), true, Err)
			&& K.TestOnly_PlaceDelayedTrickSetup(2, L2, TEXT("CARD_LIGHTNING"), true, Err))) return false;
		TestTrue(TEXT("轮转至席 1 起始阶段"), HeroKillS28ARegTests::AdvanceToNextTurn(K, Err) && K.GetTurnOwnerSeat() == 1);
		const int32 Hand1Before = K.GetZones().GetHandCards(1).Num();
		TestTrue(TEXT("席 1 判定阶段依次结清 L1 与 OTHER"), K.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(K, Err));
		TestTrue(TEXT("雷 L1 留在当前持有席 1（未误回起源席 0）"), K.GetZones().GetJudgmentCards(1).Contains(L1));
		TestEqual(TEXT("起源席 0 仍仅有原雷 L0"), K.GetZones().GetJudgmentCards(0).Num(), 1);
		TestFalse(TEXT("OTHER 已离席 1 判定区"), K.GetZones().GetJudgmentCards(1).Contains(OtherId));
		TestTrue(TEXT("OTHER 已进入弃牌堆"), K.GetZones().GetDiscardPile().Contains(OtherId));
		TestEqual(TEXT("OTHER 黑桃命中令席 1 手牌加 1"), K.GetZones().GetHandCards(1).Num(), Hand1Before + 1);
		TestTrue(TEXT("5A 多延时摸一守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28AR2DeathBudgetOverlapTest, "HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289", HeroKillS28ARegTests::Flags)
bool FHeroKillS28AR2DeathBudgetOverlapTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 原 B289 单杀死亡。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(2813ULL, 3, true);
		Cfg.Seats[1].InitialHp = 1;
		Cfg.SeatProfiles.FindOrAdd(0).bHasB289SingleTargetExempt = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("B289 绝击出杀"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("放弃出闪与救治"), HKLoadoutParity::DeclineAll(K, Err));
		TestFalse(TEXT("席1阵亡"), K.FindPlayer(1)->bAlive);
		TestEqual(TEXT("单次死亡确认"), K.CountFactsByMoment(EHKAtomicMoment::L09), 1);
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 2. 决斗内目标非终局阵亡 -> 决斗底牌弃置、栈空、不向死人重开请求。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28131ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DUEL");
		Cfg.Seats[1].InitialHp = 1;
		FHKFlowListenerSpec Kill1;
		Kill1.Registration.OwnerSeat = 2; Kill1.Registration.SkillId = TEXT("SK_KILL_IN_DUEL");
		Kill1.Registration.HandlerId = TEXT("EFF_KILL"); Kill1.Registration.ListenMoment = EHKAtomicMoment::N08;
		Kill1.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Kill1.Registration.EffectTargetRule = EHKEffectTargetRule::FactResponder;
		Kill1.Registration.bMandatory = true; Kill1.Registration.LimitPerTurn = 1;
		Kill1.Action = EHKFlowListenerAction::DealSkillDamage; Kill1.IntParam = 1;
		Cfg.Listeners.Add(Kill1);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("决斗死亡局开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DuelId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
		Duel.BackingCardIds = { DuelId }; Duel.TargetSeats = { 1 }; Duel.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起决斗在 N08 致席 1 濒死"), K.TryBeginTrick(Duel, Ev, Err) && HKLoadoutParity::DeclineAll(K, Err));
		TestFalse(TEXT("席 1 阵亡"), K.FindPlayer(1)->bAlive);
		TestEqual(TEXT("非终局继续"), K.GetOutcome(), EHKBattleOutcome::InProgress);
		TestFalse(TEXT("决斗绝不向死人重开请求"), K.HasOpenRequest());
		TestEqual(TEXT("栈彻底清空"), K.GetFrameStackDepth(), 0);
		TestTrue(TEXT("决斗底牌已弃置"), K.GetZones().GetDiscardPile().Contains(DuelId));
		TestTrue(TEXT("决斗死亡局守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 3. 紧预算下嵌套反击触发 BudgetExceeded，无残留 OpenRequest。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28132ULL, 2, true);
		Cfg.MaxRootBudget = 2;
		FHKFlowListenerSpec Cnt;
		Cnt.Registration.OwnerSeat = 1; Cnt.Registration.SkillId = TEXT("SK_BUDGET_CNT");
		Cnt.Registration.HandlerId = TEXT("EFF_CNT"); Cnt.Registration.ListenMoment = EHKAtomicMoment::A03;
		Cnt.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Cnt.Registration.EffectTargetRule = EHKEffectTargetRule::FactActor;
		Cnt.Registration.bMandatory = true;
		Cnt.Action = EHKFlowListenerAction::CounterStrikeBack;
		Cfg.Listeners.Add(Cnt);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("紧预算开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestFalse(TEXT("嵌套反击触发预算超限"), K.TryBeginStrike(In, Ev, Err));
		TestEqual(TEXT("对局封口 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("诊断码为 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
		TestFalse(TEXT("超限无残留请求"), K.HasOpenRequest());
	}

	// 4. 重叠两刀（门神接管形成 {1,1}）：单底牌不提前弃置，两刀各自独立转移链均可 1->3。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28133ULL, 4, true);
		Cfg.SeatProfiles.FindOrAdd(0).MaxStrikeTargets = 2;
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		Cfg.SeatProfiles.FindOrAdd(1).bHasMenShenTakeover = true;
		Cfg.SeatProfiles.FindOrAdd(1).MenShenProtectedSeat = 2;
		Cfg.SeatProfiles.FindOrAdd(1).MenShenBoundBySeat = 1;
		Cfg.SeatProfiles.FindOrAdd(1).bHasChenYuTransfer = true;
		Cfg.SeatProfiles.FindOrAdd(1).bChenYuRequiresCard = false;
		Cfg.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
		Cfg.SeatProfiles.FindOrAdd(3).bHasChenYuTransfer = true;
		Cfg.SeatProfiles.FindOrAdd(3).bChenYuRequiresCard = false;
		FHKCardEquipRuleInfo Wep; Wep.bIsEquipment = true; Wep.Slot = EHeroKillEquipmentSlot::Weapon; Wep.AttackRange = 3;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"), Wep);
		// 将席 1 攻击距离用武器满足：4 席环 1->3 距离 2，给席 1 装射程 3 武器。
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_WEAPON");
		FHKBattleFlowKernel M;
		if (!TestTrue(TEXT("重叠两刀局 M 开局"), M.TryStart(Cfg, Err))) return false;
		const int32 Wep1 = M.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席 1 装武器"), M.TestOnly_MoveCardDirect(Wep1, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.TargetSeats = { 1, 2 };
		In.BackingCardIds = { M.GetZones().GetHandCards(0)[0] };
		const int32 StrikeM = In.BackingCardIds[0];
		const int32 DiscBefore = M.GetZones().GetDiscardPile().Num();
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("发起重叠两刀 {1,2} -> {1,1}"), M.TryBeginStrike(In, Ev, Err))) return false;
		// 第 1 刀：席 1 转移 1 -> 3，席 3 拒回传 3 -> 1 后放弃承伤。
		TestEqual(TEXT("第 1 刀进入席 1 转移"), M.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeTargetTransfer);
		auto T1 = HKLoadoutParity::Reply(M, true); T1.ChosenTargetSeat = 3;
		TestTrue(TEXT("第 1 刀转移 1 -> 3"), M.SubmitDecision(T1, Err));
		auto Back1 = HKLoadoutParity::Reply(M, true); Back1.ChosenTargetSeat = 1;
		TestFalse(TEXT("第 1 刀禁止回传 3 -> 1"), M.SubmitDecision(Back1, Err));
		TestTrue(TEXT("席 3 放弃继续转移"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		TestTrue(TEXT("第 1 刀席 3 放弃受 1 伤"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		TestEqual(TEXT("第 1 刀后席 3 为 3 血"), M.FindPlayer(3)->CurrentHp, 3);
		TestFalse(TEXT("第 1 刀后底牌未提前弃置"), M.GetZones().GetDiscardPile().Contains(StrikeM));
		// 第 2 刀：门神接管后仍在席 1，允许独立转移链再次 1 -> 3。
		TestEqual(TEXT("第 2 刀自动开启席 1 转移"), M.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeTargetTransfer);
		TestEqual(TEXT("第 2 刀应答席为 1"), M.GetOpenRequest().ResponderSeat, 1);
		auto T2 = HKLoadoutParity::Reply(M, true); T2.ChosenTargetSeat = 3;
		TestTrue(TEXT("第 2 刀独立转移链允许再次 1 -> 3"), M.SubmitDecision(T2, Err));
		TestTrue(TEXT("席 3 放弃转移并受第 2 伤"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err)
			&& M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		TestEqual(TEXT("第 2 刀后席 3 为 2 血"), M.FindPlayer(3)->CurrentHp, 2);
		TestEqual(TEXT("单张底牌仅弃置一次"), M.GetZones().GetDiscardPile().Num(), DiscBefore + 1);
		TestTrue(TEXT("底牌入弃堆"), M.GetZones().GetDiscardPile().Contains(StrikeM));
		TestEqual(TEXT("两刀后栈清空"), M.GetFrameStackDepth(), 0);
	}

	// 5. B76 非终局中止第 2 刀 / B289 单目标非终局豁免续结 / 真人终局优先于 B289。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28134ULL, 3, true);
		Cfg.Seats[0].bIsHuman = false;
		Cfg.Seats[0].InitialHp = 1;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[2].bIsHuman = true;
		Cfg.SeatProfiles.FindOrAdd(0).MaxStrikeTargets = 2;
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		Cfg.SeatProfiles.FindOrAdd(1).bHasMenShenTakeover = true;
		Cfg.SeatProfiles.FindOrAdd(1).MenShenProtectedSeat = 2;
		Cfg.SeatProfiles.FindOrAdd(1).MenShenBoundBySeat = 1;
		FHKFlowListenerSpec Cnt;
		Cnt.Registration.OwnerSeat = 1; Cnt.Registration.SkillId = TEXT("SK_CNT_B76");
		Cnt.Registration.HandlerId = TEXT("EFF_CNT"); Cnt.Registration.ListenMoment = EHKAtomicMoment::H09;
		Cnt.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		Cnt.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
		Cnt.Registration.bMandatory = true; Cnt.Registration.LimitPerTurn = 1;
		Cnt.Action = EHKFlowListenerAction::CounterStrikeBack;
		Cfg.Listeners.Add(Cnt);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("B76 重叠两刀开局"), B.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { B.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1, 2 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起重叠两刀触发首刀反击致死"), B.TryBeginStrike(In, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err));
		TestFalse(TEXT("非真人发起者 0 阵亡"), B.FindPlayer(0)->bAlive);
		TestEqual(TEXT("非终局继续"), B.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("B76 中止第 2 刀，席 1 仅受首刀 1 伤剩 3"), B.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("B76 后栈清空"), B.GetFrameStackDepth(), 0);
		TestTrue(TEXT("B76 守恒"), B.GetZones().VerifyConservation(Err));
	}
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		// Mode 0: 无 B289 单目标（A03 反击死非真人 0 -> 跳过命中）；Mode 1: B289 单目标豁免（非终局仍命中）；Mode 2: B289 + 真人阵亡（终局优先中断）。
		const bool bB289 = Mode != 0;
		const bool bHumanDie = Mode == 2;
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28135ULL + Mode, 3, true);
		Cfg.Seats[0].bIsHuman = bHumanDie;
		Cfg.Seats[0].InitialHp = 1;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[2].bIsHuman = !bHumanDie;
		Cfg.SeatProfiles.FindOrAdd(0).bHasB289SingleTargetExempt = bB289;
		FHKFlowListenerSpec CntA03;
		CntA03.Registration.OwnerSeat = 1; CntA03.Registration.SkillId = TEXT("SK_CNT_A03");
		CntA03.Registration.HandlerId = TEXT("EFF_CNT"); CntA03.Registration.ListenMoment = EHKAtomicMoment::A03;
		CntA03.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		CntA03.Registration.EffectTargetRule = EHKEffectTargetRule::FactActor;
		CntA03.Registration.bMandatory = true; CntA03.Registration.LimitPerTurn = 1;
		CntA03.Action = EHKFlowListenerAction::CounterStrikeBack;
		Cfg.Listeners.Add(CntA03);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("B289 三态开局"), B.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { B.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		In.bB289SingleTargetExempt = bB289;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起单目标杀触发 A03 反击致死"), B.TryBeginStrike(In, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err));
		TestFalse(TEXT("发起者 0 阵亡"), B.FindPlayer(0)->bAlive);
		TestEqual(TEXT("终局判定"), B.GetOutcome(), bHumanDie ? EHKBattleOutcome::EnemyWin : EHKBattleOutcome::InProgress);
		TestEqual(TEXT("席 1 最终血量符合 B76/B289/终局优先级"), B.FindPlayer(1)->CurrentHp, Mode == 1 ? 3 : 4);
		TestEqual(TEXT("栈清空"), B.GetFrameStackDepth(), 0);
		TestTrue(TEXT("B289 三态守恒"), B.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28AR2JudgeSourcesOrderB132Test, "HeroKill.S28A.ReviewR2.JudgeSourcesCancelOrderAndB132", HeroKillS28ARegTests::Flags)
bool FHeroKillS28AR2JudgeSourcesOrderB132Test::RunTest(const FString& Parameters)
{
	FString Err;
	// 6A 完整覆盖：单来源/异席改判、同席双来源 {1,SRC_A}/{1,SRC_B}+{2,SRC_A} 逐项改判（旧牌立弃先结清弃牌子树、重用 A 拒保号保牌）、
	// 技能翻前取消本回合封锁与下回合解封重开、双延时取消保序、雷击 B132/B83。
	// 1. 单来源、技能翻前取消封锁跨回合解封重开 + 异席逐人改判与旧牌立弃。
	{
		FHKBattleFlowStartConfig LockCfg = HeroKillS28ARegTests::MakeConfig(28140ULL, 3, true);
		LockCfg.SeatProfiles.FindOrAdd(2).bHasBeforeJudgeCancel = true;
		LockCfg.SeatProfiles.FindOrAdd(2).bBeforeJudgeCancelRequiresCard = false;
		FHKFlowListenerSpec LockSk;
		LockSk.Registration.OwnerSeat = 0; LockSk.Registration.SkillId = TEXT("SK_LOCK_R2_06");
		LockSk.Registration.HandlerId = TEXT("EFF_LOCK_R2"); LockSk.Registration.ListenMoment = EHKAtomicMoment::H08;
		LockSk.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
		LockSk.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		LockSk.Registration.bMandatory = true;
		LockSk.Action = EHKFlowListenerAction::JudgmentDraw; LockSk.JudgmentColor = EHeroKillCardColor::Red;
		LockCfg.Listeners.Add(LockSk);
		FHKBattleFlowKernel LK;
		if (!TestTrue(TEXT("技能取消封锁局开局"), LK.TryStart(LockCfg, Err))) return false;
		const auto* LockSrc = LK.GetRegistry().GetAllInstances().FindByPredicate([](const FHKSourceInstance& V)
		{
			return V.Spec.OwnerSeat == 0 && V.Spec.SkillId == TEXT("SK_LOCK_R2_06");
		});
		if (!TestNotNull(TEXT("技能封锁来源在位"), LockSrc)) return false;
		FHKDamageInput LockDmg; LockDmg.SourceSeat = 0; LockDmg.TargetSeat = 1; LockDmg.BaseAmount = 1;
		uint64 LockEv = 0ULL;
		TestTrue(TEXT("首次触发技能判定"), LK.TryBeginDamage(LockDmg, LockEv, Err) && LK.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeBeforeCancel);
		TestTrue(TEXT("翻前取消施加回合封锁"), LK.SubmitDecision(HKLoadoutParity::Reply(LK, true), Err));
		TestTrue(TEXT("本回合已封锁"), LockSrc->DisableTokens.Contains(TEXT("JudgeCancelTurnLock")));
		TestTrue(TEXT("同回合再触发被封锁"), LK.TryBeginDamage(LockDmg, LockEv, Err) && !LK.HasOpenRequest());
		TestTrue(TEXT("推进至下一回合解封"), HeroKillS28ARegTests::AdvanceToNextTurn(LK, Err));
		TestFalse(TEXT("回合末已解除封锁"), LockSrc->DisableTokens.Contains(TEXT("JudgeCancelTurnLock")));
		TestTrue(TEXT("新回合可重新启动该技能判定"), LK.TryBeginDamage(LockDmg, LockEv, Err) && LK.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeBeforeCancel);
		TestTrue(TEXT("结清新回合判定"), HKLoadoutParity::DeclineAll(LK, Err));

		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(2814ULL, 3, true);
		Cfg.SeatProfiles.FindOrAdd(1).bHasJudgeModify = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起四步判定打开改判窗口"), K.TryBeginJudgment(JIn, Ev, Err));
		TestEqual(TEXT("进入改判窗口"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeModifyCard);
		TestTrue(TEXT("放弃改判正常结算"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestTrue(TEXT("发布判定生效时刻 J04"), K.CountFactsByMoment(EHKAtomicMoment::J04) >= 1);
		Cfg.SeatProfiles.FindOrAdd(2).bHasJudgeModify = true;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("异席改判开局"), B.TryStart(Cfg, Err))) return false;
		const int32 OrigFlipB = B.GetZones().GetDrawPile()[0];
		if (!TestTrue(TEXT("异席改判启动"), B.TryBeginJudgment(JIn, Ev, Err))) return false;
		int32 PrevJudgeCard = OrigFlipB;
		for (int32 Seat : {1, 2})
		{
			if (!TestTrue(TEXT("改判依席序开放"), B.HasOpenRequest() && B.GetOpenRequest().ResponderSeat == Seat)) return false;
			TestTrue(TEXT("当前席看到最新判定牌"), B.GetOpenRequest().Options.Num() > 0 && B.GetOpenRequest().Options[0].PublicEntityCardId == PrevJudgeCard);
			auto Swap = HKLoadoutParity::Reply(B, true);
			Swap.ChosenEntityCardId = B.GetZones().GetHandCards(Seat)[0];
			if (!TestTrue(TEXT("各席交牌改判"), B.SubmitDecision(Swap, Err))) return false;
			TestTrue(TEXT("被替换旧牌立即入弃堆"), B.GetZones().GetDiscardPile().Contains(PrevJudgeCard));
			PrevJudgeCard = Swap.ChosenEntityCardId;
			TestFalse(TEXT("同一请求不能重交"), B.SubmitDecision(Swap, Err));
		}
		TestEqual(TEXT("两席各改一次"), B.CountFactsByMoment(EHKAtomicMoment::J06), 2);
		TestEqual(TEXT("最终只生效一次"), B.CountFactsByMoment(EHKAtomicMoment::J04), 1);
		TestEqual(TEXT("改判收尾栈清空"), B.GetFrameStackDepth(), 0);
		TestTrue(TEXT("改判结清守恒"), !B.HasOpenRequest() && B.GetZones().VerifyConservation(Err));
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 1B. 6A 同席双来源改判：{1, SRC_A} -> 旧牌立弃并先结清弃牌子树 -> 问 {1, SRC_B}（重用 SRC_A 拒绝且保号保牌）-> 提交 {1, SRC_B} -> 问 {2, SRC_A} -> 全栈结清守恒。
	{
		FHKBattleFlowStartConfig MCfg = HeroKillS28ARegTests::MakeConfig(28144ULL, 3, true);
		MCfg.OpeningCardsPerSeat = 3;
		auto MakeJudgeSrc = [](int32 Seat, const TCHAR* SkillId, int32 Priority)
		{
			FHKSourceRegistrationSpec S;
			S.OwnerSeat = Seat;
			S.SkillId = SkillId;
			S.HandlerId = FString::Printf(TEXT("AUTH_JUDGE_%d_%s"), Seat, SkillId);
			S.Category = EHKSourceCategory::Innate;
			S.Channel = EHKSourceChannel::Active;
			S.SameNamePolicy = EHKSourceMergePolicy::Independent;
			S.Priority = Priority;
			S.AllowedAuthPurposes = { EHKSourceAuthPurpose::JudgeModify };
			return S;
		};
		MCfg.AuthSources.Add(MakeJudgeSrc(1, TEXT("SRC_A"), 20));
		MCfg.AuthSources.Add(MakeJudgeSrc(1, TEXT("SRC_B"), 10));
		MCfg.AuthSources.Add(MakeJudgeSrc(2, TEXT("SRC_A"), 20));
		// 挂接 M02 可选弃牌监听探针：验证每次改判旧牌立弃后必须先结清弃牌子树，才会询问下一改判来源。
		FHKFlowListenerSpec DiscardSubtreeProbe;
		DiscardSubtreeProbe.Registration.OwnerSeat = 0;
		DiscardSubtreeProbe.Registration.SkillId = TEXT("SK_JUDGE_DISCARD_PROBE");
		DiscardSubtreeProbe.Registration.HandlerId = TEXT("EFF_PROBE");
		DiscardSubtreeProbe.Registration.ListenMoment = EHKAtomicMoment::M02;
		DiscardSubtreeProbe.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		DiscardSubtreeProbe.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		DiscardSubtreeProbe.Registration.bMandatory = false;
		DiscardSubtreeProbe.bAskConfirm = true;
		DiscardSubtreeProbe.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		MCfg.Listeners.Add(DiscardSubtreeProbe);

		FHKBattleFlowKernel M;
		if (!TestTrue(TEXT("6A 同席双改判开局"), M.TryStart(MCfg, Err))) return false;
		auto FindJudgeInst = [&](int32 Seat, const TCHAR* SkillId) -> const FHKSourceInstance*
		{
			return M.GetRegistry().GetAllInstances().FindByPredicate([Seat, SkillId](const FHKSourceInstance& V)
			{
				return V.Spec.OwnerSeat == Seat && V.Spec.SkillId == SkillId;
			});
		};
		const auto* Src1A = FindJudgeInst(1, TEXT("SRC_A"));
		const auto* Src1B = FindJudgeInst(1, TEXT("SRC_B"));
		const auto* Src2A = FindJudgeInst(2, TEXT("SRC_A"));
		if (!TestTrue(TEXT("三个改判来源实例均在位"), Src1A && Src1B && Src2A)) return false;

		const int32 OrigFlip = M.GetZones().GetDrawPile()[0];
		const int32 Card1A = M.GetZones().GetHandCards(1)[0];
		const int32 Card1B = M.GetZones().GetHandCards(1)[1];
		const int32 Card2A = M.GetZones().GetHandCards(2)[0];
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red;
		uint64 JEv = 0ULL;
		if (!TestTrue(TEXT("发起判定进入首来源改判"), M.TryBeginJudgment(JIn, JEv, Err))) return false;
		// 若翻牌移牌触发 M02 窗则先结清
		while (M.HasOpenRequest() && M.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			TestTrue(TEXT("结清翻牌移牌窗"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		}

		// 1) 询问 {1, SRC_A}
		if (!TestTrue(TEXT("首问席 1 SRC_A"), M.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeModifyCard
			&& M.GetOpenRequest().ResponderSeat == 1 && M.GetOpenRequest().PromptKey == TEXT("SRC_A"))) return false;
		TestTrue(TEXT("SRC_A 看到原始翻牌"), M.GetOpenRequest().Options[0].PublicEntityCardId == OrigFlip);
		auto Sub1A = HKLoadoutParity::Reply(M, true);
		Sub1A.ChosenEntityCardId = Card1A;
		Sub1A.ChosenActionKey = TEXT("SRC_A");
		Sub1A.ChosenSourceInstanceId = Src1A->SourceInstanceId;
		Sub1A.ChosenSourceGeneration = Src1A->SourceGeneration;
		if (!TestTrue(TEXT("席 1 用 SRC_A 改判成功"), M.SubmitDecision(Sub1A, Err))) return false;
		TestTrue(TEXT("旧翻牌立即进入弃牌堆"), M.GetZones().GetDiscardPile().Contains(OrigFlip));
		TestEqual(TEXT("先进入弃牌子树探针窗再问 SRC_B"), M.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		while (M.HasOpenRequest() && M.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			TestTrue(TEXT("结清第一次改判弃牌子树"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		}

		// 2) 询问 {1, SRC_B}：尝试重用已用 SRC_A 必须拒绝并保留原 RequestSeq 与手牌
		if (!TestTrue(TEXT("弃牌子树结清后问席 1 SRC_B"), M.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeModifyCard
			&& M.GetOpenRequest().ResponderSeat == 1 && M.GetOpenRequest().PromptKey == TEXT("SRC_B"))) return false;
		TestTrue(TEXT("SRC_B 看到最新改判牌 Card1A"), M.GetOpenRequest().Options[0].PublicEntityCardId == Card1A);
		const uint64 Seq1B = M.GetOpenRequest().RequestSeq;
		auto Reuse1A = HKLoadoutParity::Reply(M, true);
		Reuse1A.ChosenEntityCardId = Card1B;
		Reuse1A.ChosenActionKey = TEXT("SRC_A");
		Reuse1A.ChosenSourceInstanceId = Src1A->SourceInstanceId;
		Reuse1A.ChosenSourceGeneration = Src1A->SourceGeneration;
		TestFalse(TEXT("重用已用 SRC_A 必须拒绝"), M.SubmitDecision(Reuse1A, Err));
		TestEqual(TEXT("重用拒绝保留原 RequestSeq"), M.GetOpenRequest().RequestSeq, Seq1B);
		TestTrue(TEXT("重用拒绝保住席 1 手牌 Card1B"), M.GetZones().GetHandCards(1).Contains(Card1B));

		auto Sub1B = HKLoadoutParity::Reply(M, true);
		Sub1B.ChosenEntityCardId = Card1B;
		Sub1B.ChosenActionKey = TEXT("SRC_B");
		Sub1B.ChosenSourceInstanceId = Src1B->SourceInstanceId;
		Sub1B.ChosenSourceGeneration = Src1B->SourceGeneration;
		if (!TestTrue(TEXT("席 1 用 SRC_B 改判成功"), M.SubmitDecision(Sub1B, Err))) return false;
		TestTrue(TEXT("前次改判牌 Card1A 立即入弃堆"), M.GetZones().GetDiscardPile().Contains(Card1A));
		TestEqual(TEXT("再次先进入弃牌子树再问席 2"), M.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		while (M.HasOpenRequest() && M.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			TestTrue(TEXT("结清第二次改判弃牌子树"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		}

		// 3) 询问 {2, SRC_A}（跨席同名独立来源不受席 1 已用影响）
		if (!TestTrue(TEXT("紧接问席 2 同名 SRC_A"), M.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeModifyCard
			&& M.GetOpenRequest().ResponderSeat == 2 && M.GetOpenRequest().PromptKey == TEXT("SRC_A"))) return false;
		TestTrue(TEXT("席 2 看到最新改判牌 Card1B"), M.GetOpenRequest().Options[0].PublicEntityCardId == Card1B);
		auto Sub2A = HKLoadoutParity::Reply(M, true);
		Sub2A.ChosenEntityCardId = Card2A;
		Sub2A.ChosenActionKey = TEXT("SRC_A");
		Sub2A.ChosenSourceInstanceId = Src2A->SourceInstanceId;
		Sub2A.ChosenSourceGeneration = Src2A->SourceGeneration;
		if (!TestTrue(TEXT("席 2 同名 SRC_A 改判成功"), M.SubmitDecision(Sub2A, Err))) return false;
		TestTrue(TEXT("Card1B 立即入弃堆"), M.GetZones().GetDiscardPile().Contains(Card1B));
		while (M.HasOpenRequest() && M.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			TestTrue(TEXT("结清收尾弃牌子树"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		}
		TestEqual(TEXT("共 3 次改判事实 J06"), M.CountFactsByMoment(EHKAtomicMoment::J06), 3);
		TestEqual(TEXT("仅 1 次最终生效判定 J04"), M.CountFactsByMoment(EHKAtomicMoment::J04), 1);
		TestEqual(TEXT("6A 收尾栈清空"), M.GetFrameStackDepth(), 0);
		TestFalse(TEXT("6A 收尾无残留请求"), M.HasOpenRequest());
		TestTrue(TEXT("6A 同席双改判守恒"), M.GetZones().VerifyConservation(Err));
	}

	// 2. 双延时 [A, B] 依次翻前取消后仍保原位 [A, B]，跨轮回到席 1 仍先判 B 再判 A。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(28141ULL, 3, true);
		Cfg.SeatProfiles.FindOrAdd(0).bHasBeforeJudgeCancel = true;
		Cfg.SeatProfiles.FindOrAdd(0).bBeforeJudgeCancelRequiresCard = false;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("双取消跨轮开局"), K.TryStart(Cfg, Err))) return false;
		const int32 CardA = K.GetZones().GetHandCards(0)[0];
		const int32 CardB = K.GetZones().GetHandCards(0)[1];
		TestTrue(TEXT("先放 A 再放 B 到席 1"), K.TestOnly_PlaceDelayedTrickSetup(1, CardA, TEXT("CARD_IMPRISON"), false, Err)
			&& K.TestOnly_PlaceDelayedTrickSetup(1, CardB, TEXT("CARD_LIGHTNING"), true, Err));

		auto RunSeat1CancelCheck = [&](const TCHAR* Tag)
		{
			const int32 LogStart = K.GetExecutionLog().Num();
			if (!TestEqual(Tag, K.GetTurnOwnerSeat(), 1)) return false;
			if (!TestTrue(TEXT("席 1 进判定阶段"), K.TryAdvancePhase(Err))) return false;
			int32 Cancels = 0;
			for (int32 Step = 0; Step < 24 && K.HasOpenRequest(); ++Step)
			{
				const bool bCancel = K.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeBeforeCancel;
				if (bCancel) ++Cancels;
				if (!TestTrue(TEXT("响应无懈或取消"), K.SubmitDecision(HKLoadoutParity::Reply(K, bCancel), Err))) return false;
			}
			TestEqual(TEXT("两张均被翻前取消"), Cancels, 2);
			int32 IdxB = INDEX_NONE, IdxA = INDEX_NONE;
			for (int32 i = LogStart; i < K.GetExecutionLog().Num(); ++i)
			{
				if (K.GetExecutionLog()[i].Contains(TEXT("Name=CARD_LIGHTNING"))) IdxB = i;
				if (K.GetExecutionLog()[i].Contains(TEXT("Name=CARD_IMPRISON"))) IdxA = i;
			}
			TestTrue(TEXT("后放先判 B 先于 A"), IdxB != INDEX_NONE && IdxA != INDEX_NONE && IdxB < IdxA);
			const TArray<int32> Zone = K.GetZones().GetJudgmentCards(1);
			return TestEqual(TEXT("仍保留两张"), Zone.Num(), 2) && Zone.Num() == 2
				&& TestEqual(TEXT("原位第 0 张为 A"), Zone[0], CardA)
				&& TestEqual(TEXT("原位第 1 张为 B"), Zone[1], CardB);
		};

		TestTrue(TEXT("推进至席 1 第 1 轮"), HeroKillS28ARegTests::AdvanceToNextTurn(K, Err));
		if (!RunSeat1CancelCheck(TEXT("第 1 轮席 1"))) return false;
		TestTrue(TEXT("跨完整一轮再回到席 1"), HeroKillS28ARegTests::AdvanceToNextTurn(K, Err)
			&& HeroKillS28ARegTests::AdvanceToNextTurn(K, Err)
			&& HeroKillS28ARegTests::AdvanceToNextTurn(K, Err));
		if (!RunSeat1CancelCheck(TEXT("第 2 轮席 1 仍先 B 后 A"))) return false;
		TestTrue(TEXT("双取消跨轮守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 3. 雷击致回合归属者非终局死亡 -> B132 自动移交下一活席 Start（清到期、无普通末奖）；真人死 -> B83 终局冻结不移交。
	for (bool bHuman : {false, true})
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ARegTests::MakeConfig(bHuman ? 28143ULL : 28142ULL, 3, true);
		Cfg.Seats[0].bIsHuman = true;
		Cfg.Seats[1].bIsHuman = false;
		Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[0].InitialHp = 3;
		Cfg.Seats[1].InitialHp = 3;
		for (int32 i = 6; i < 16; ++i) Cfg.Deck.Entries[i].Suit = EHeroKillCardSuit::Spade; // 必中雷击
		FHKFlowListenerSpec EndDraw;
		EndDraw.Registration.OwnerSeat = bHuman ? 0 : 1;
		EndDraw.Registration.SkillId = TEXT("SK_END_DRAW"); EndDraw.Registration.HandlerId = TEXT("EFF_DRAW");
		EndDraw.Registration.ListenMoment = EHKAtomicMoment::T08;
		EndDraw.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		EndDraw.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		EndDraw.Registration.bMandatory = true;
		EndDraw.Action = EHKFlowListenerAction::DrawCards; EndDraw.IntParam = 1;
		Cfg.Listeners.Add(EndDraw);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("雷击 B132 开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Victim = bHuman ? 0 : 1;
		const int32 LightId = K.GetZones().GetHandCards(2)[0];
		TestTrue(TEXT("布雷给受害席"), K.TestOnly_PlaceDelayedTrickSetup(Victim, LightId, TEXT("CARD_LIGHTNING"), true, Err));
		if (bHuman)
		{
			TestTrue(TEXT("轮转回到真人席 0"), HeroKillS28ARegTests::AdvanceToNextTurn(K, Err)
				&& HeroKillS28ARegTests::AdvanceToNextTurn(K, Err)
				&& HeroKillS28ARegTests::AdvanceToNextTurn(K, Err));
		}
		else
		{
			TestTrue(TEXT("推进至非真人席 1"), HeroKillS28ARegTests::AdvanceToNextTurn(K, Err));
		}
		FHKFlowTurnStatus St; St.StatusId = TEXT("ST_B132_EXP"); St.OwnerSeat = Victim; St.bClearAtTurnEnd = true;
		TestTrue(TEXT("加回合末到期状态"), K.TryAddTurnStatus(St, Err));
		const int32 VictimHandBefore = K.GetZones().GetHandCards(Victim).Num();
		const int32 NextHandBefore = K.GetZones().GetHandCards(2).Num();
		const int32 TurnBeforeB132 = K.GetTurnNumber();
		TestTrue(TEXT("判定黑桃雷击濒死并无人救"), K.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(K, Err));
		TestFalse(TEXT("受害席确认阵亡"), K.FindPlayer(Victim)->bAlive);
		TestEqual(TEXT("栈彻底清空"), K.GetFrameStackDepth(), 0);
		TestFalse(TEXT("无残留请求"), K.HasOpenRequest());
		if (bHuman)
		{
			TestEqual(TEXT("真人阵亡判 EnemyWin"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
			TestEqual(TEXT("终局不移交，归属仍为 0"), K.GetTurnOwnerSeat(), 0);
			TestEqual(TEXT("B83 终局保牌不清手牌"), K.GetZones().GetHandCards(0).Num(), VictimHandBefore);
		}
		else
		{
			TestEqual(TEXT("非终局继续"), K.GetOutcome(), EHKBattleOutcome::InProgress);
			TestEqual(TEXT("B132 自动移交至下一活席 2"), K.GetTurnOwnerSeat(), 2);
			TestEqual(TEXT("新席 2 处于 Start"), K.GetPhase(), EHeroKillTurnPhase::Start);
			TestEqual(TEXT("B132 仅移交一次"), K.GetTurnNumber(), TurnBeforeB132 + 1);
			TestEqual(TEXT("到期状态已清"), K.GetActiveTurnStatuses().Num(), 0);
			TestEqual(TEXT("无普通末奖摸牌"), K.GetZones().GetHandCards(2).Num(), NextHandBefore);
		}
		TestTrue(TEXT("B132 局守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
