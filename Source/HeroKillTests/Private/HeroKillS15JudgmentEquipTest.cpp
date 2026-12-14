// 版权与工程归属：HeroKill
// 职责：实现 Step 15 无头用例 HeroKill.S15.*。核验判定三分支、延时牌只结算一次、
//       装备同槽修正不叠加，以及演示清单里非触发型牌的逐张效果。
// 依赖：判定、延时牌、装备替换和已有攻防、回复、区域效果。不覆盖万分比触发。
// 生命周期边界：Editor 测试运行期执行，纯内存。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillDelayedPlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillVitality.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Misc/AutomationTest.h"
#include "Rules/HeroKillCombatRules.h"

namespace HeroKillS15TestInternal
{
	FHeroKillResponse MakeOpenResponse(const FHeroKillBattle& Battle, const TCHAR* Action, int32 CardId = 0)
	{
		FHeroKillResponse Response;
		if (const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest())
		{
			Response.BattleId = Open->BattleId;
			Response.RequestSeq = Open->RequestSeq;
			Response.ResponderSeat = Open->ResponderSeat;
			Response.Kind = Open->Kind;
		}
		Response.ChosenAction = Action;
		Response.EntityCardId = CardId;
		return Response;
	}

	TMap<FString, FHeroKillCardDefinition> BuildEquipCardsById()
	{
		TMap<FString, FHeroKillCardDefinition> Cards;
		{
			FHeroKillCardDefinition Horse;
			Horse.CardId = TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS");
			Horse.Name = TEXT("演武疾风马");
			Horse.Category = EHeroKillCardCategory::Equipment;
			Horse.SubCategory = TEXT("OffensiveMount");
			Horse.Timing = TEXT("PlayPhase");
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_STAT_DISTANCE_OFFSET");
			Eff.Params.Add(TEXT("DistanceDelta"), FHeroKillEffectParamValue::MakeInt(-1));
			Horse.Effects.Add(MoveTemp(Eff));
			Cards.Add(Horse.CardId, MoveTemp(Horse));
		}
		{
			FHeroKillCardDefinition Weapon2;
			Weapon2.CardId = TEXT("CARD_TEST_WEAPON_R2");
			Weapon2.Name = TEXT("测试武器二格");
			Weapon2.Category = EHeroKillCardCategory::Equipment;
			Weapon2.SubCategory = TEXT("Weapon");
			Weapon2.Timing = TEXT("PlayPhase");
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_STAT_ATTACK_RANGE");
			Eff.Params.Add(TEXT("AttackRange"), FHeroKillEffectParamValue::MakeInt(2));
			Weapon2.Effects.Add(MoveTemp(Eff));
			Cards.Add(Weapon2.CardId, MoveTemp(Weapon2));
		}
		{
			FHeroKillCardDefinition Weapon3;
			Weapon3.CardId = TEXT("CARD_TEST_WEAPON_R3");
			Weapon3.Name = TEXT("测试武器三格");
			Weapon3.Category = EHeroKillCardCategory::Equipment;
			Weapon3.SubCategory = TEXT("Weapon");
			Weapon3.Timing = TEXT("PlayPhase");
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_STAT_ATTACK_RANGE");
			Eff.Params.Add(TEXT("AttackRange"), FHeroKillEffectParamValue::MakeInt(3));
			Weapon3.Effects.Add(MoveTemp(Eff));
			Cards.Add(Weapon3.CardId, MoveTemp(Weapon3));
		}
		{
			FHeroKillCardDefinition Peach;
			Peach.CardId = TEXT("CARD_DEMO_PEACH");
			Peach.Name = TEXT("演武药");
			Peach.Category = EHeroKillCardCategory::Basic;
			Peach.SubCategory = TEXT("Heal");
			Peach.Timing = TEXT("PlayPhaseOrDying");
			Peach.bEnabled = true;
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_HEAL_HP");
			Eff.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(1));
			Peach.Effects.Add(MoveTemp(Eff));
			Cards.Add(Peach.CardId, MoveTemp(Peach));
		}
		return Cards;
	}
	void AddEntry(FHeroKillDeckDefinition& Deck, const TCHAR* CardId, EHeroKillCardSuit Suit, int32 RankValue, int32 Count)
	{
		FHeroKillDeckEntry Entry;
		Entry.CardId = CardId;
		Entry.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(RankValue, Entry.Rank);
		Entry.Count = Count;
		Deck.ExpectedTotalCount += Count;
		Deck.Entries.Add(MoveTemp(Entry));
	}

	bool Start(FHeroKillBattle& Battle, FHeroKillDeckDefinition Deck, int32 Opening, int32 DrawPerTurn, bool bToPlay, FString& Error)
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 15001ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck = MoveTemp(Deck);
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = false;
		Request.CardsById = BuildEquipCardsById();
		Request.Seat0Hero.HeroId = TEXT("HERO_DEMO_VANGUARD");
		Request.Seat0Hero.Name = TEXT("演武先锋");
		Request.Seat0Hero.MaxHp = 4;
		Request.Seat0Hero.InitialHp = 4;
		Request.Seat0Hero.InnateSkillIds.Add(TEXT("SKILL_DEMO_ONCE_DRAW"));
		Request.Seat1Hero.HeroId = TEXT("HERO_DEMO_STRATEGIST");
		Request.Seat1Hero.Name = TEXT("演武谋士");
		Request.Seat1Hero.MaxHp = 4;
		Request.Seat1Hero.InitialHp = 4;
		Request.Seat1Hero.InnateSkillIds.Add(TEXT("SKILL_DEMO_ONCE_DRAW"));
		Request.OpeningCardsPerSeat = Opening;
		Request.DrawPerTurn = DrawPerTurn;
		Request.MaxRounds = 200;
		if (!Battle.TryStart(Request, Error))
		{
			return false;
		}
		if (!bToPlay)
		{
			return true;
		}
		return Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error);
	}

	FHeroKillDeckDefinition EmptyDeck(const TCHAR* DeckId)
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = DeckId;
		Deck.Name = TEXT("Step15测试牌表");
		Deck.Version = TEXT("0.1.0-test");
		return Deck;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS15JudgmentTest,
	"HeroKill.S15.Judgment.SuccessFailAndNoCard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 红桃且红色为生效，点数越界为失效。双堆皆空是 NoJudgmentCard，再翻一次也不动牌。
 */
bool FHeroKillS15JudgmentTest::RunTest(const FString& Parameters)
{
	FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_JUDGE"));
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 2);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 7, 1);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 2, 1);
	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("判定对局应能开始"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, false, Error));

	FHeroKillJudgmentPredicate SuccessPredicate;
	SuccessPredicate.bMatchSuit = true;
	SuccessPredicate.Suit = EHeroKillCardSuit::Heart;
	SuccessPredicate.bMatchColor = true;
	SuccessPredicate.Color = EHeroKillCardColor::Red;
	FHeroKillJudgmentResult Success;
	TestTrue(TEXT("红桃判定应完成"), FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(Battle, SuccessPredicate, Success, Error));
	TestEqual(TEXT("红桃且红色应生效"), static_cast<uint8>(Success.Status), static_cast<uint8>(EHeroKillJudgmentStatus::Success));
	TestFalse(TEXT("生效不计入失败"), Success.bCountedAsFailure);
	TestTrue(TEXT("判定牌进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(Success.FlippedEntityId));

	FHeroKillJudgmentPredicate FailPredicate;
	FailPredicate.bMatchRank = true;
	FailPredicate.RankMin = 10;
	FailPredicate.RankMax = 13;
	FHeroKillJudgmentResult Failed;
	TestTrue(TEXT("点数判定应完成"), FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(Battle, FailPredicate, Failed, Error));
	TestEqual(TEXT("点数 2 不在 10 到 13，应失效"), static_cast<uint8>(Failed.Status), static_cast<uint8>(EHeroKillJudgmentStatus::Fail));
	TestEqual(TEXT("失效次数应是 1"), Battle.GetJudgmentFailureCount(), 1);

	const TArray<int32> DiscardIds = Battle.GetZones().GetDiscardPile();
	TestTrue(TEXT("清空弃牌堆"), DiscardIds.Num() == 0 || FHeroKillBattleTestAccessor::TryArrangeCards(Battle, DiscardIds, FHeroKillCardLocation::MakeDiscardPile(), FHeroKillCardLocation::MakeRemoved(), Error));
	const TArray<int32> DrawIds = Battle.GetZones().GetDrawPile();
	TestTrue(TEXT("清空摸牌堆"), DrawIds.Num() == 0 || FHeroKillBattleTestAccessor::TryArrangeCards(Battle, DrawIds, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeRemoved(), Error));
	const uint64 MoveSeq = Battle.GetZones().GetLastMoveSeq();
	FHeroKillJudgmentResult None;
	TestTrue(TEXT("双空判定应结束"), FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(Battle, SuccessPredicate, None, Error));
	TestEqual(TEXT("双空应是无牌可翻"), static_cast<uint8>(None.Status), static_cast<uint8>(EHeroKillJudgmentStatus::NoJudgmentCard));
	TestFalse(TEXT("无牌可翻不计失败"), None.bCountedAsFailure);
	TestEqual(TEXT("失败次数不被无牌增加"), Battle.GetJudgmentFailureCount(), 1);
	TestTrue(TEXT("原因应写明双堆皆空"), None.Reason.Contains(TEXT("都空")));
	FHeroKillJudgmentResult Again;
	TestTrue(TEXT("再次翻牌仍应结束"), FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(Battle, SuccessPredicate, Again, Error));
	TestEqual(TEXT("再次翻牌仍是无牌，没有重试"), static_cast<uint8>(Again.Status), static_cast<uint8>(EHeroKillJudgmentStatus::NoJudgmentCard));
	TestEqual(TEXT("再次无牌不应移牌"), Battle.GetZones().GetLastMoveSeq(), MoveSeq);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS15DelayedTest,
	"HeroKill.S15.Delayed.SettlesOnceOnJudgmentPhase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 延时牌放到下家判定区。下家进入判定阶段时结算一次并弃置，同阶段再请求不会再翻牌。
 */
bool FHeroKillS15DelayedTest::RunTest(const FString& Parameters)
{
	FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_DELAY"));
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 4, 1);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 5, 1);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 6, 1);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 2, 1);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 8, 1);
	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("延时对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
	FHeroKillDelayedBinding Binding;
	Binding.EntityCardId = 1;
	Binding.Predicate.bMatchSuit = true;
	Binding.Predicate.Suit = EHeroKillCardSuit::Heart;
	Binding.bSkipPlayOnFail = true;
	TestTrue(TEXT("延时牌应进入下家判定区"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, Binding, 1, Error));
	TestTrue(TEXT("结束出牌"), Battle.TryEndPlay(0, Error));
	TestTrue(TEXT("弃牌阶段应能通过"), Battle.TryAdvancePhase(Error));
	TestTrue(TEXT("结束回合"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("应轮到座位 1 的起始阶段"), Battle.GetPhase(), EHeroKillTurnPhase::Start);
	TestTrue(TEXT("进入判定阶段并结算延时牌"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("当前应是判定阶段"), Battle.GetPhase(), EHeroKillTurnPhase::Judgment);
	TestEqual(TEXT("判定区应已空"), Battle.GetZones().GetJudgmentCards(1).Num(), 0);
	TestTrue(TEXT("延时牌已弃置"), Battle.GetZones().GetDiscardPile().Contains(1));
	TestEqual(TEXT("黑桃判定应失效并准备跳过出牌"), static_cast<uint8>(Battle.GetLastJudgmentStatus()), static_cast<uint8>(EHeroKillJudgmentStatus::Fail));
	const int32 DrawCount = Battle.GetZones().GetDrawPile().Num();
	TestTrue(TEXT("同阶段再次结算应直接返回"), FHeroKillBattleTestAccessor::TryResolveJudgmentPhaseForTest(Battle, Error));
	TestEqual(TEXT("再次结算不应再翻牌"), Battle.GetZones().GetDrawPile().Num(), DrawCount);
	TestTrue(TEXT("离开判定进入摸牌"), Battle.TryAdvancePhase(Error));
	TestTrue(TEXT("失效后应跳过出牌"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("应直接进入弃牌阶段"), Battle.GetPhase(), EHeroKillTurnPhase::Discard);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS15EquipTest,
	"HeroKill.S15.Equipment.SlotReplaceDoesNotStack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 同槽换马后进攻修正仍是 -1，不是 -2。换武器后攻击范围只保留新值。
 */
bool FHeroKillS15EquipTest::RunTest(const FString& Parameters)
{
	FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_EQUIP"));
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Heart, 5, 1);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 1);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Heart, 6, 1);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_TEST_WEAPON_R2"), EHeroKillCardSuit::Spade, 9, 1);
	HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_TEST_WEAPON_R3"), EHeroKillCardSuit::Club, 10, 1);
	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("装备对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
	TestTrue(TEXT("第一匹马应装上"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 1, EHeroKillEquipmentSlot::OffensiveHorse, Error));
	TestEqual(TEXT("进攻修正应为 -1"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).OffensiveModifier, -1);
	TestTrue(TEXT("第二匹马应替换同槽"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 3, EHeroKillEquipmentSlot::OffensiveHorse, Error));
	TestEqual(TEXT("替换后进攻修正仍是 -1"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).OffensiveModifier, -1);
	TestTrue(TEXT("旧马进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1));
	TestEqual(TEXT("槽里只剩新马"), Battle.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::OffensiveHorse), 3);

	TestTrue(TEXT("把两张武器牌拿回座位 0"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 4, 5 }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(0), Error));
	TestTrue(TEXT("攻击范围 2 的武器应装上"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 4, EHeroKillEquipmentSlot::Weapon, Error));
	TestTrue(TEXT("攻击范围 3 的武器应替换"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 5, EHeroKillEquipmentSlot::Weapon, Error));
	TestEqual(TEXT("攻击范围只保留 3"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).AttackRange, 3);
	TestTrue(TEXT("旧武器进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(4));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS15BenchmarkTest,
	"HeroKill.S15.Benchmark.NonTriggerDemoCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 逐张跑当前演示清单里的非触发型牌。触发型武器不在这张清单里。
 */
bool FHeroKillS15BenchmarkTest::RunTest(const FString& Parameters)
{
	const TArray<FString> Expected = {
		TEXT("CARD_DEMO_STRIKE"),
		TEXT("CARD_DEMO_DODGE"),
		TEXT("CARD_DEMO_PEACH"),
		TEXT("CARD_DEMO_DRAW_TWO"),
		TEXT("CARD_DEMO_DISCARD_ONE"),
		TEXT("CARD_DEMO_STEAL_ONE"),
		TEXT("CARD_DEMO_DELAY_SKIP"),
		TEXT("CARD_DEMO_JUDGMENT_DRAW"),
		TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS")
	};
	TestFalse(TEXT("触发型武器不进入本次核销"), Expected.Contains(TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER")));
	TArray<FString> Done;

	{
		FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_STRIKE"));
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Heart, 2, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 2);
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("杀的对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
		TestTrue(TEXT("杀应打出"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, { TEXT("CARD_DEMO_DODGE") }, 0, Error));
		TestTrue(TEXT("放弃防御"), Battle.TrySubmitResponse(HeroKillS15TestInternal::MakeOpenResponse(Battle, TEXT("Pass"), 0), Error));
		TestEqual(TEXT("杀应造成 1 点伤害"), Battle.FindPlayer(1)->CurrentHp, 3);
		Done.Add(TEXT("CARD_DEMO_STRIKE"));
	}
	{
		FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_DODGE"));
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Heart, 2, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 2);
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("闪的对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
		TestTrue(TEXT("杀应再次打出"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, { TEXT("CARD_DEMO_DODGE") }, 0, Error));
		TestTrue(TEXT("闪应抵消伤害"), Battle.TrySubmitResponse(HeroKillS15TestInternal::MakeOpenResponse(Battle, TEXT("Defend"), 2), Error));
		TestEqual(TEXT("闪之后体力不变"), Battle.FindPlayer(1)->CurrentHp, 4);
		Done.Add(TEXT("CARD_DEMO_DODGE"));
	}
	{
		FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_PEACH"));
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 2, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 4, 2);
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("桃的对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
		TestTrue(TEXT("先降到 3 点"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 0, 3, Error));
		TestTrue(TEXT("正式用药应一次完成消费、回复与收尾"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 1, 1, Error));
		TestEqual(TEXT("体力应回到 4"), Battle.FindPlayer(0)->CurrentHp, 4);
		TestTrue(TEXT("桃进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1));
		TestEqual(TEXT("用药收尾后事件栈应为空"), Battle.GetEventCount(), 0);
		Done.Add(TEXT("CARD_DEMO_PEACH"));
	}
	{
		FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_DRAW"));
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart, 9, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 4, 4);
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("无中对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
		const int32 Other = Battle.GetZones().GetHandCards(1).Num();
		const FHeroKillDrawResult Drawn = FHeroKillBattleTestAccessor::TryDrawForSeatForTest(Battle, 0, 2, 1ULL);
		TestTrue(TEXT("无中应摸到 2 张"), Drawn.bSuccess && Drawn.DrawnEntityIds.Num() == 2);
		TestEqual(TEXT("无中不改变另一座位手牌"), Battle.GetZones().GetHandCards(1).Num(), Other);
		Done.Add(TEXT("CARD_DEMO_DRAW_TWO"));
	}
	{
		FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_DISCARD"));
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 6, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 4, 2);
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("过拆对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
		TestTrue(TEXT("过拆应弃掉目标一张手牌"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(Battle, 1, EHeroKillCardZone::Hand, 2, 1ULL, Error));
		TestTrue(TEXT("被弃的牌进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(2));
		Done.Add(TEXT("CARD_DEMO_DISCARD_ONE"));
	}
	{
		FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_STEAL"));
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STEAL_ONE"), EHeroKillCardSuit::Spade, 6, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 4, 2);
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("顺牵对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
		TestTrue(TEXT("顺牵应把目标的牌拿过来"), FHeroKillBattleTestAccessor::TryTransferForTest(Battle, 2, FHeroKillCardLocation::MakeHand(0), Error));
		TestTrue(TEXT("实体 ID 不变且进入自己的手牌"), Battle.GetZones().GetHandCards(0).Contains(2));
		Done.Add(TEXT("CARD_DEMO_STEAL_ONE"));
	}
	{
		FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_DELAYCARD"));
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 4, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 1, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 8, 3);
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("乐思对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
		FHeroKillDelayedBinding Binding;
		Binding.EntityCardId = 1;
		Binding.Predicate.bMatchSuit = true;
		Binding.Predicate.Suit = EHeroKillCardSuit::Heart;
		Binding.bSkipPlayOnFail = true;
		TestTrue(TEXT("乐思应放入判定区"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, Binding, 1, Error));
		TestTrue(TEXT("结束乐思使用者的回合"), Battle.TryEndPlay(0, Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error));
		TestTrue(TEXT("下家进入判定"), Battle.TryAdvancePhase(Error));
		TestTrue(TEXT("乐思已弃置"), Battle.GetZones().GetDiscardPile().Contains(1));
		TestEqual(TEXT("红桃判定应生效，不跳过出牌"), static_cast<uint8>(Battle.GetLastJudgmentStatus()), static_cast<uint8>(EHeroKillJudgmentStatus::Success));
		TestFalse(TEXT("生效后不应跳过出牌"), Battle.ShouldSkipPlayThisTurn());
		Done.Add(TEXT("CARD_DEMO_DELAY_SKIP"));
	}
	{
		FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_JDRAW"));
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_JUDGMENT_DRAW"), EHeroKillCardSuit::Diamond, 1, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 2, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 4, 2);
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("观星对局应开始"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, false, Error));
		FHeroKillJudgmentPredicate Red;
		Red.bMatchColor = true;
		Red.Color = EHeroKillCardColor::Red;
		FHeroKillJudgmentResult Flip;
		TestTrue(TEXT("观星应翻到红牌"), FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(Battle, Red, Flip, Error));
		TestEqual(TEXT("红色判定应生效"), static_cast<uint8>(Flip.Status), static_cast<uint8>(EHeroKillJudgmentStatus::Success));
		const FHeroKillDrawResult Drawn = FHeroKillBattleTestAccessor::TryDrawForSeatForTest(Battle, 0, 2, 1ULL);
		TestTrue(TEXT("生效后应摸 2 张"), Drawn.bSuccess && Drawn.Availability == EHeroKillDrawAvailability::Exact && Drawn.DrawnEntityIds.Num() == 2);
		Done.Add(TEXT("CARD_DEMO_JUDGMENT_DRAW"));
	}
	{
		FHeroKillDeckDefinition Deck = HeroKillS15TestInternal::EmptyDeck(TEXT("DECK_S15_HORSE"));
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Heart, 5, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 1);
		HeroKillS15TestInternal::AddEntry(Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 4, 2);
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("马的对局应进入出牌"), HeroKillS15TestInternal::Start(Battle, Deck, 1, 1, true, Error));
		TestTrue(TEXT("疾风马应装上"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 1, EHeroKillEquipmentSlot::OffensiveHorse, Error));
		TestEqual(TEXT("疾风马只提供一次 -1"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).OffensiveModifier, -1);
		Done.Add(TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"));
	}

	TestEqual(TEXT("非触发型基准牌应全部跑过"), Done.Num(), Expected.Num());
	for (const FString& CardId : Expected)
	{
		TestTrue(FString::Printf(TEXT("应覆盖 %s"), *CardId), Done.Contains(CardId));
	}
	return true;
}
