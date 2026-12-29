// 版权与工程归属：HeroKill
// 职责：Step 15 非触发示范牌基准、延时牌判定阶段单次结算、装备同槽替换不叠加及判定成败/无牌语义测试（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS15KernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, const TArray<TPair<FString, EHeroKillCardSuit>>& DeckCards, int32 Opening = 2, bool bAllowRecycle = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S15_NEW");
		Cfg.Deck.Name = TEXT("S15 新内核判定装备测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = bAllowRecycle;
		for (const auto& P : DeckCards)
		{
			FHeroKillDeckEntry E;
			E.CardId = P.Key;
			E.Suit = P.Value;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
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
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS15BenchmarkTest, "HeroKill.S15.Benchmark.NonTriggerDemoCards", HeroKillS15KernelTests::Flags)
bool FHeroKillS15BenchmarkTest::RunTest(const FString& Parameters)
{
	using Suit = EHeroKillCardSuit;
	const TArray<FString> Cases = {
		TEXT("CARD_DEMO_STRIKE"), TEXT("CARD_DEMO_DODGE"), TEXT("CARD_DEMO_PEACH"),
		TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_DEMO_STEAL_ONE"),
		TEXT("CARD_DEMO_DELAY_SKIP"), TEXT("CARD_DEMO_JUDGMENT_DRAW"), TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS")
	};
	TestFalse(TEXT("排除触发武器"), Cases.Contains(TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER")));
	for (const FString& Id : Cases)
	{
		const bool bDodge = Id == TEXT("CARD_DEMO_DODGE");
		const bool bAttack = bDodge || Id == TEXT("CARD_DEMO_STRIKE");
		const FString Play = bDodge ? TEXT("CARD_DEMO_STRIKE") : Id;
		const FString Other = bAttack ? TEXT("CARD_DEMO_DODGE") : TEXT("CARD_DEMO_STRIKE");
		auto Cfg = HeroKillS15KernelTests::MakeConfig(1501, {
			{Play, Suit::Spade}, {Other, Suit::Heart}, {TEXT("CARD_DEMO_PEACH"), Suit::Heart},
			{TEXT("CARD_DEMO_STRIKE"), Suit::Club}, {TEXT("CARD_DEMO_STRIKE"), Suit::Spade}
		}, 1);
		Cfg.CardEffectParamsByCardId.FindOrAdd(Play).Heal = Id == TEXT("CARD_DEMO_PEACH") ? 1 : 0;
		if (Id == TEXT("CARD_DEMO_PEACH")) Cfg.Seats[0].InitialHp = 3;
		if (Id == TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"))
		{
			auto& Rule = Cfg.EquipRulesByCardId.Add(Id);
			Rule.bIsEquipment = true;
			Rule.Slot = EHeroKillEquipmentSlot::OffensiveHorse;
			Rule.OffensiveDistanceDelta = -1;
		}
		FHKBattleFlowKernel K;
		FString Err;
		if (!TestTrue(Id + TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Card = K.GetZones().GetHandCards(0)[0];
		const int32 Target = K.GetZones().GetHandCards(1)[0];
		uint64 Ev = 0;
		if (bAttack)
		{
			FHKStrikeActionInput Strike;
			Strike.AttackerSeat = 0;
			Strike.BackingCardIds = {Card};
			Strike.TargetSeats = {1};
			if (!TestTrue(TEXT("杀"), K.TryBeginStrike(Strike, Ev, Err))) return false;
			auto Reply = HKLoadoutParity::Reply(K, bDodge);
			if (bDodge) Reply.ChosenEntityCardId = Target;
			TestTrue(TEXT("防御结算"), K.SubmitDecision(Reply, Err));
			TestEqual(TEXT("闪抵消或杀扣一血"), K.FindPlayer(1)->CurrentHp, bDodge ? 4 : 3);
			if (bDodge) TestTrue(TEXT("闪入弃堆"), K.GetZones().GetDiscardPile().Contains(Target));
		}
		else if (Id == TEXT("CARD_DEMO_PEACH"))
		{
			TestTrue(TEXT("回复"), K.TryPlayPeachCard(0, Card, {0}, Err));
			TestEqual(TEXT("回满"), K.FindPlayer(0)->CurrentHp, 4);
		}
		else if (Id == TEXT("CARD_DEMO_DELAY_SKIP"))
		{
			TestTrue(TEXT("放置延时"), K.TryPlaceDelayedTrick(0, 1, Card, Id, false, Err));
			TestTrue(TEXT("自然推进至判定"), K.TryEndPlay(0, Err) && K.TryAdvancePhase(Err)
				&& K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(K, Err));
			TestEqual(TEXT("红桃生效"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
			TestFalse(TEXT("不跳出牌"), K.IsPhaseScheduledToSkip(1, EHeroKillTurnPhase::Play));
		}
		else if (Id == TEXT("CARD_DEMO_JUDGMENT_DRAW"))
		{
			TestTrue(TEXT("观星"), K.TryPlayJudgmentDrawCard(0, Card, {0}, Ev, Err));
			TestEqual(TEXT("判红"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
			TestEqual(TEXT("判后摸二"), K.GetZones().GetHandCards(0).Num(), 2);
		}
		else if (Id == TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"))
		{
			const auto Slot = EHeroKillEquipmentSlot::OffensiveHorse;
			TestTrue(TEXT("主动装入进攻马"), K.TryPlayEquipment(0, Card, Err));
			TestEqual(TEXT("唯一马槽"), K.GetZones().GetEquipmentCardInSlot(0, Slot), Card);
			const auto& Rules = Cfg.EquipRulesByCardId;
			const TArray<FHeroKillPlayerState> Players = {*K.FindPlayer(0), *K.FindPlayer(1)};
			// 额外距离抵消双席距离下限，分别观察装马与排除该实体的结果。
			TestEqual(TEXT("进攻马减一"), FHKPrecheckService::ComputeEffectiveDistance(Players, K.GetZones(), Rules, 0, 1, {}, 1), 1);
			TestEqual(TEXT("排除进攻马恢复原距离"), FHKPrecheckService::ComputeEffectiveDistance(Players, K.GetZones(), Rules, 0, 1, {Card}, 1), 2);
			TestEqual(TEXT("距离下限"), FHKPrecheckService::ComputeEffectiveDistance(Players, K.GetZones(), Rules, 0, 1, {}), 1);
		}
		else
		{
			const bool bDraw = Id == TEXT("CARD_DEMO_DRAW_TWO");
			FHKTrickActionInput Trick;
			Trick.ActorSeat = 0;
			Trick.Kind = bDraw ? EHKTrickKind::NormalDraw : EHKTrickKind::NormalDiscardOrSteal;
			Trick.EffectiveCardId = Id;
			Trick.BackingCardIds = {Card};
			Trick.TargetSeats = {bDraw ? 0 : 1};
			Trick.Amount = bDraw ? 2 : 1;
			if (!TestTrue(Id, K.TryBeginTrick(Trick, Ev, Err))) return false;
			for (int32 i = 0; i < 12 && K.HasOpenRequest(); ++i)
			{
				auto Reply = HKLoadoutParity::Reply(K, K.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect);
				if (Reply.bAccept) Reply.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
				if (!TestTrue(TEXT("结算锦囊"), K.SubmitDecision(Reply, Err))) return false;
			}
			if (bDraw)
			{
				TestEqual(TEXT("摸二"), K.GetZones().GetHandCards(0).Num(), 2);
				TestTrue(TEXT("另一席原牌不动"), K.GetZones().GetHandCards(1).Contains(Target));
			}
			else if (Id == TEXT("CARD_DEMO_STEAL_ONE")) TestTrue(TEXT("原实体转入手牌"), K.GetZones().GetHandCards(0).Contains(Target));
			else TestTrue(TEXT("目标牌入弃堆"), K.GetZones().GetDiscardPile().Contains(Target));
		}
		if (Id != TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS")) TestTrue(TEXT("底牌弃置"), K.GetZones().GetDiscardPile().Contains(Card));
		TestTrue(TEXT("结清守恒"), !K.HasOpenRequest() && K.GetFrameStackDepth() == 0 && K.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS15DelayedSettleTest, "HeroKill.S15.Delayed.SettlesOnceOnJudgmentPhase", HeroKillS15KernelTests::Flags)
bool FHeroKillS15DelayedSettleTest::RunTest(const FString& Parameters)
{
	using Suit = EHeroKillCardSuit;
	auto Cfg = HeroKillS15KernelTests::MakeConfig(1502, {
		{TEXT("CARD_DEMO_DELAY_SKIP"), Suit::Club}, {TEXT("CARD_DEMO_STRIKE"), Suit::Spade},
		{TEXT("CARD_DEMO_STRIKE"), Suit::Club}, {TEXT("CARD_DEMO_STRIKE"), Suit::Spade},
		{TEXT("CARD_DEMO_PEACH"), Suit::Heart}
	}, 1);
	const int32 Ranks[] = {4, 5, 6, 2, 8};
	for (int32 i = 0; i < Cfg.Deck.Entries.Num(); ++i)
	{
		FHeroKillCardRank::TryCreatePhysical(Ranks[i], Cfg.Deck.Entries[i].Rank);
	}
	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 DelayCard = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("对席 1 放画地为牢"), K.TryPlaceDelayedTrick(0, 1, DelayCard, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
	TestEqual(TEXT("席 1 判定区恰 1 张"), K.GetZones().GetJudgmentCards(1).Num(), 1);
	// 结束席 0 回合进入席 1 判定阶段
	TestTrue(TEXT("结束席 0 出牌"), K.TryEndPlay(0, Err));
	if (!TestTrue(TEXT("结束席 0 回合"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err))) return false;
	TestEqual(TEXT("轮到席一"), K.GetTurnOwnerSeat(), 1);
	TestEqual(TEXT("起始阶段"), K.GetPhase(), EHeroKillTurnPhase::Start);
	TestTrue(TEXT("席 1 Start -> Judgment 触发延时判定"), K.TryAdvancePhase(Err));
	if (!TestTrue(TEXT("放弃无懈"), HKLoadoutParity::DeclineAll(K, Err))) return false;
	TestEqual(TEXT("延时牌结算一次后离开判定区"), K.GetZones().GetJudgmentCards(1).Num(), 0);
	TestEqual(TEXT("判定阶段"), K.GetPhase(), EHeroKillTurnPhase::Judgment);
	TestEqual(TEXT("非红桃未命中"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Unmatched);
	TestTrue(TEXT("延时牌弃置"), K.GetZones().GetDiscardPile().Contains(DelayCard));
	TestTrue(TEXT("标记跳过出牌"), K.IsPhaseScheduledToSkip(1, EHeroKillTurnPhase::Play));
	const int32 DrawCount = K.GetZones().GetDrawPile().Num();
	uint64 Event = 0;
	TestTrue(TEXT("同阶段再次结算"), K.TryBeginDelayedJudgmentPhase(1, Event, Err));
	TestEqual(TEXT("重复结算不翻牌"), K.GetZones().GetDrawPile().Num(), DrawCount);
	TestEqual(TEXT("J04 翻牌一次"), K.CountFactsByMoment(EHKAtomicMoment::J04), 1);
	TestTrue(TEXT("进入摸牌"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("摸牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Draw);
	TestTrue(TEXT("跳过出牌"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("直接进入弃牌"), K.GetPhase(), EHeroKillTurnPhase::Discard);
	TestEqual(TEXT("阶段跳过一次"), K.CountFactsByMoment(EHKAtomicMoment::T07), 1);
	TestEqual(TEXT("J10 延时结算恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::J10), 1);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS15EquipmentReplaceTest, "HeroKill.S15.Equipment.SlotReplaceDoesNotStack", HeroKillS15KernelTests::Flags)
bool FHeroKillS15EquipmentReplaceTest::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Cards = {
		{ TEXT("CARD_W1"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_W2"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};
	FHKBattleFlowKernel K; FString Err;
	auto Cfg = HeroKillS15KernelTests::MakeConfig(1503ULL, Cards, 2);
	for (int32 i = 0; i < 2; ++i)
	{
		auto& Rule = Cfg.EquipRulesByCardId.Add(Cards[i * 2].Key);
		Rule.bIsEquipment = true;
		Rule.AttackRange = 2 + i;
		FHKFlowListenerSpec Listener;
		Listener.Registration.SkillId = TEXT("SK_WEAPON");
		Listener.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
		Listener.Registration.ListenMoment = EHKAtomicMoment::M14;
		Listener.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Listener.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Listener.Action = EHKFlowListenerAction::DrawCards;
		Listener.IntParam = 1;
		Listener.bAskConfirm = true;
		Cfg.EquipListenersByCardId.Add(Cards[i * 2].Key, {Listener});
	}
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 W1 = K.GetZones().GetHandCards(0)[0];
	const int32 W2 = K.GetZones().GetHandCards(0)[1];
	auto ReadRange = [&]()
	{
		int32 Range = 0;
		int32 Remaining = 0;
		bool bUnlimited = false;
		FHKPrecheckService::QueryAttackRangeAndStrikeQuota(K.GetZones(), Cfg.EquipRulesByCardId, 0, {}, 1, 0, Range, bUnlimited, Remaining);
		return Range;
	};
	TestTrue(TEXT("装入 W1"), K.TryPlayEquipment(0, W1, Err));
	TestEqual(TEXT("首件射程"), ReadRange(), 2);
	TestEqual(TEXT("武器槽为 W1"), K.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), W1);
	if (!TestTrue(TEXT("入槽后新技能挂起"), K.HasOpenRequest())) return false;
	const auto First = HKLoadoutParity::Reply(K, false);
	const auto Seq = K.GetZones().GetLastMoveSeq();
	const auto OldId = K.GetRegistry().GetAllInstances()[0].SourceInstanceId;
	TestFalse(TEXT("挂起中拒绝换装"), K.TryPlayEquipment(0, W2, Err));
	TestEqual(TEXT("拒绝保留原号"), K.GetOpenRequest().RequestSeq, First.RequestSeq);
	TestEqual(TEXT("拒绝零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
	TestTrue(TEXT("放弃后继续"), K.SubmitDecision(First, Err));
	TestFalse(TEXT("拒绝非装备"), K.TryPlayEquipment(0, K.GetZones().GetHandCards(1)[0], Err));
	TestFalse(TEXT("拒绝错席"), K.TryPlayEquipment(1, W2, Err));
	if (!TestTrue(TEXT("同槽整批替换"), K.TryPlayEquipment(0, W2, Err))) { AddError(Err); return false; }
	TestFalse(TEXT("旧来源注销"), K.GetRegistry().FindInstance(OldId)->bActive);
	TestEqual(TEXT("旧出新入各一次"), K.GetZones().GetLastMoveSeq(), Seq + 2);
	TestEqual(TEXT("两次主动用牌"), K.CountFactsByMoment(EHKAtomicMoment::C03), 2);
	TestEqual(TEXT("入槽两次"), K.CountFactsByMoment(EHKAtomicMoment::M14), 2);
	TestEqual(TEXT("离槽一次"), K.CountFactsByMoment(EHKAtomicMoment::M13), 1);
	TestEqual(TEXT("换装一次"), K.CountFactsByMoment(EHKAtomicMoment::M15), 1);
	TestFalse(TEXT("旧号拒绝"), K.SubmitDecision(First, Err));
	TestTrue(TEXT("新来源确认"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestFalse(TEXT("无重复询问"), K.HasOpenRequest());
	TestEqual(TEXT("武器槽仅存 W2"), K.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), W2);
	TestEqual(TEXT("替换后只保留射程三"), ReadRange(), 3);
	TestTrue(TEXT("旧武器 W1 入弃牌堆"), K.GetZones().GetDiscardPile().Contains(W1));
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));

	auto HorseCfg = HeroKillS15KernelTests::MakeConfig(15031, {
		{TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Heart},
		{TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club},
		{TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Heart},
		{TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade}
	});
	auto& Horse = HorseCfg.EquipRulesByCardId.Add(TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"));
	Horse.bIsEquipment = true;
	Horse.Slot = EHeroKillEquipmentSlot::OffensiveHorse;
	Horse.OffensiveDistanceDelta = -1;
	FHKBattleFlowKernel Mounts;
	if (!TestTrue(TEXT("马匹替换开局"), Mounts.TryStart(HorseCfg, Err))) return false;
	const TArray<FHeroKillPlayerState> Players = {*Mounts.FindPlayer(0), *Mounts.FindPlayer(1)};
	for (int32 Card : {1, 3})
	{
		if (!TestTrue(TEXT("同槽装马"), Mounts.TryPlayEquipment(0, Card, Err))) return false;
		TestEqual(TEXT("仅保留当前马匹"), Mounts.GetZones().GetEquipmentCardInSlot(0, Horse.Slot), Card);
		TestEqual(TEXT("距离修正仅一次"), FHKPrecheckService::ComputeEffectiveDistance(
			Players, Mounts.GetZones(), HorseCfg.EquipRulesByCardId, 0, 1, {}, 1), 1);
	}
	TestTrue(TEXT("旧马入弃堆"), Mounts.GetZones().GetDiscardPile().Contains(1));
	TestTrue(TEXT("换马守恒"), Mounts.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS15JudgmentTest, "HeroKill.S15.Judgment.SuccessFailAndNoCard", HeroKillS15KernelTests::Flags)
bool FHeroKillS15JudgmentTest::RunTest(const FString& Parameters)
{
	// 1. 红牌命中成功 + 黑牌未命中失败
	{
		TArray<TPair<FString, EHeroKillCardSuit>> Cards = {
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }, // 牌顶 1：红桃成功
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade }  // 牌顶 2：黑桃失败
		};
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS15KernelTests::MakeConfig(15041ULL, Cards, 1), Err))) return false;
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("红牌判定"), K.TryBeginJudgment(JIn, Ev, Err));
		TestEqual(TEXT("红桃命中"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
		TestTrue(TEXT("黑牌判定"), K.TryBeginJudgment(JIn, Ev, Err));
		TestEqual(TEXT("黑桃未命中"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Unmatched);
	}
	// 原牌序连续判定，再清空弃牌堆验证双空重试。
	{
		using Suit = EHeroKillCardSuit;
		auto Cfg = HeroKillS15KernelTests::MakeConfig(15043, {
			{TEXT("CARD_DEMO_STRIKE"), Suit::Club}, {TEXT("CARD_DEMO_STRIKE"), Suit::Club},
			{TEXT("CARD_DEMO_PEACH"), Suit::Heart}, {TEXT("CARD_DEMO_STRIKE"), Suit::Spade}
		}, 1, false);
		FHeroKillCardRank::TryCreatePhysical(3, Cfg.Deck.Entries[0].Rank);
		FHeroKillCardRank::TryCreatePhysical(3, Cfg.Deck.Entries[1].Rank);
		FHeroKillCardRank::TryCreatePhysical(2, Cfg.Deck.Entries[3].Rank);
		FHKBattleFlowKernel K;
		FString Err;
		if (!TestTrue(TEXT("点数判定开局"), K.TryStart(Cfg, Err))) return false;
		FHKJudgmentInput Red;
		Red.JudgeSeat = 0;
		Red.RequiredSuit = Suit::Heart;
		Red.RequiredColor = EHeroKillCardColor::Red;
		uint64 Event = 0;
		TestTrue(TEXT("判花色与颜色"), K.TryBeginJudgment(Red, Event, Err));
		TestEqual(TEXT("红桃命中"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
		TestTrue(TEXT("红桃弃置"), K.GetZones().GetDiscardPile().Contains(3));
		FHKJudgmentInput Rank;
		Rank.JudgeSeat = 0;
		Rank.MinRank = 10;
		Rank.MaxRank = 13;
		TestTrue(TEXT("判点数"), K.TryBeginJudgment(Rank, Event, Err));
		TestEqual(TEXT("点数二未命中"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Unmatched);
		TestTrue(TEXT("黑桃弃置"), K.GetZones().GetDiscardPile().Contains(4));
		for (int32 Card : {3, 4})
		{
			if (!TestTrue(TEXT("清空弃堆"), K.TestOnly_MoveCardDirect(Card, FHeroKillCardLocation::MakeRemoved(), Err))) return false;
		}
		const uint64 Seq = K.GetZones().GetLastMoveSeq();
		for (int32 Attempt = 0; Attempt < 2; ++Attempt)
		{
			TestTrue(TEXT("双空判定"), K.TryBeginJudgment(Red, Event, Err));
			TestEqual(TEXT("无牌独立于失败"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::NoCardB112);
			TestEqual(TEXT("双空不移牌"), K.GetZones().GetLastMoveSeq(), Seq);
			TestEqual(TEXT("仅有两次翻牌"), K.CountFactsByMoment(EHKAtomicMoment::J04), 2);
			const auto& Log = K.GetExecutionLog();
			TestEqual(TEXT("每次双空均记录原因"), Log.FilterByPredicate([](const auto& L)
			{
				return L.Contains(TEXT("JudgmentNoCardB112:Seat=0"));
			}).Num(), Attempt + 1);
			TestEqual(TEXT("失败仍仅一次"), K.GetPublishedFacts().FilterByPredicate([](const auto& F)
			{
				return F.Moment == EHKAtomicMoment::J07 && F.Amount == static_cast<int32>(EHKJudgmentOutcome::Unmatched);
			}).Num(), 1);
		}
		TestTrue(TEXT("判定守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
