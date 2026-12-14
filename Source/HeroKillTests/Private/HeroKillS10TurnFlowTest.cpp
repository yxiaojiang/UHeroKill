// 版权与工程归属：HeroKill
// 职责：实现 Step 10 无头用例 HeroKill.S10.*，核验六阶段顺序、座次轮换、摸牌一次、
//       弃牌上限、回合末计数和越权拒绝。
// 依赖：HeroKillCore 对局与回合阶段。不创建事件栈。
// 生命周期边界：Editor 测试运行期执行，纯内存。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS10TestInternal
{
	FHeroKillHeroDefinition MakeHero(const TCHAR* HeroId, int32 Hp)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = HeroId;
		Hero.Name = HeroId;
		Hero.MaxHp = Hp;
		Hero.InitialHp = Hp;
		Hero.InnateSkillIds.Add(TEXT("SKILL_DEMO_ONCE_DRAW"));
		return Hero;
	}

	FHeroKillDeckDefinition MakeDeck(int32 CardCount)
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S10_TEST");
		Deck.Name = TEXT("Step10测试牌表");
		Deck.Version = TEXT("0.1.0-test");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = false;
		Deck.ExpectedTotalCount = CardCount;
		FHeroKillDeckEntry Entry;
		Entry.CardId = TEXT("CARD_DEMO_STRIKE");
		Entry.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
		Entry.Count = CardCount;
		Deck.Entries.Add(MoveTemp(Entry));
		return Deck;
	}

	bool StartBattle(FHeroKillBattle& Battle, int32 DrawPerTurn, int32 OpeningCards, int32 HandLimitOverride, int32 Seat0Hp, FString& Error)
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 10001ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck = MakeDeck(16);
		Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), Seat0Hp);
		Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 3);
		Request.BattleSeed = 10ULL;
		Request.OpeningCardsPerSeat = OpeningCards;
		Request.DrawPerTurn = DrawPerTurn;
		Request.HandLimitOverride = HandLimitOverride;
		return Battle.TryStart(Request, Error);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS10PhaseOrderTest,
	"HeroKill.S10.Turn.PhaseOrderSeatRotationAndSingleDraw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 六阶段按顺序出现，摸牌阶段只摸一次，结束后行动权交给另一座位。
 */
bool FHeroKillS10PhaseOrderTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS10TestInternal;

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("对局应开局在座位 0 的起始阶段"), StartBattle(Battle, 1, 1, -1, 4, Error));
	TestEqual(TEXT("开局行动座位应为 0"), Battle.GetActiveSeat(), 0);
	TestEqual(TEXT("开局阶段应为起始"), Battle.GetPhase(), EHeroKillTurnPhase::Start);
	TestEqual(TEXT("整局计数开局仍为 0"), Battle.GetRoundCount(), 0);

	TestTrue(TEXT("起始应进入判定"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("第二阶段应为判定"), Battle.GetPhase(), EHeroKillTurnPhase::Judgment);

	const int32 PileBeforeDraw = Battle.GetZones().GetDrawPile().Num();
	const int32 HandBeforeDraw = Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num();
	TestTrue(TEXT("判定应进入摸牌并自动摸一次"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("第三阶段应为摸牌"), Battle.GetPhase(), EHeroKillTurnPhase::Draw);
	TestEqual(TEXT("应按每回合 1 张减少摸牌堆"), Battle.GetZones().GetDrawPile().Num(), PileBeforeDraw - 1);
	TestEqual(TEXT("座位 0 手牌应增加 1 张"), Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num(), HandBeforeDraw + 1);
	TestEqual(TEXT("本回合计数应记上这一次摸牌"), Battle.FindPlayer(0)->PerTurnCounter, 1);

	const int32 PileAfterDraw = Battle.GetZones().GetDrawPile().Num();
	TestTrue(TEXT("摸牌阶段再前进应进入出牌"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("第四阶段应为出牌"), Battle.GetPhase(), EHeroKillTurnPhase::Play);
	TestEqual(TEXT("离开摸牌阶段不得再摸一次"), Battle.GetZones().GetDrawPile().Num(), PileAfterDraw);
	TestFalse(TEXT("出牌阶段不能靠普通推进离开"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("拒绝后仍停在出牌阶段"), Battle.GetPhase(), EHeroKillTurnPhase::Play);

	const int32 PlayCard = Battle.FindPlayer(0)->GetHandView(Battle.GetZones())[0];
	TestTrue(TEXT("当前行动方应能打出一张手牌"), FHeroKillBattleTestAccessor::TryPlayFromHand(Battle, 0, PlayCard, Error));
	TestTrue(TEXT("当前行动方应能主动结束出牌"), Battle.TryEndPlay(0, Error));
	TestEqual(TEXT("第五阶段应为弃牌"), Battle.GetPhase(), EHeroKillTurnPhase::Discard);
	TestTrue(TEXT("未超限时应能直接进入结束"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("第六阶段应为结束"), Battle.GetPhase(), EHeroKillTurnPhase::End);
	TestTrue(TEXT("结束阶段应把行动权交给座位 1"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("下一回合行动座位应为 1"), Battle.GetActiveSeat(), 1);
	TestEqual(TEXT("下一回合应从起始阶段开始"), Battle.GetPhase(), EHeroKillTurnPhase::Start);
	TestEqual(TEXT("座位 0 的本回合计数应归零"), Battle.FindPlayer(0)->PerTurnCounter, 0);
	TestEqual(TEXT("座位 0 已完成回合数应保留为 1"), Battle.FindPlayer(0)->CompletedTurnCount, 1);
	TestEqual(TEXT("整局计数应保留为 1"), Battle.GetRoundCount(), 1);

	TestTrue(TEXT("座位 1 应能从起始进入判定"), Battle.TryAdvancePhase(Error));
	const int32 Seat1HandBefore = Battle.FindPlayer(1)->GetHandView(Battle.GetZones()).Num();
	const int32 Seat0HandBefore = Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num();
	TestTrue(TEXT("座位 1 的判定应进入自己的摸牌"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("第二回合摸牌应加到座位 1"), Battle.FindPlayer(1)->GetHandView(Battle.GetZones()).Num(), Seat1HandBefore + 1);
	TestEqual(TEXT("座位 0 手牌不因座位 1 摸牌改变"), Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num(), Seat0HandBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS10DiscardLimitTest,
	"HeroKill.S10.Turn.DiscardLimitAndEndCleanup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 超限时只弃超出张数。未超限直接过。结束阶段清本回合状态，保留跨回合状态和整局计数。
 */
bool FHeroKillS10DiscardLimitTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS10TestInternal;

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("超限用例应开局"), StartBattle(Battle, 2, 2, -1, 1, Error));
	TestTrue(TEXT("进入判定"), Battle.TryAdvancePhase(Error));
	TestTrue(TEXT("进入摸牌"), Battle.TryAdvancePhase(Error));
	TestTrue(TEXT("进入出牌"), Battle.TryAdvancePhase(Error));
	TestTrue(TEXT("座位 0 应能挂上本回合状态"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 0, TEXT("STATUS_TURN"), 1, true, Error));
	TestTrue(TEXT("座位 0 应能挂上跨回合状态"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 0, TEXT("STATUS_KEEP"), 1, false, Error));
	TestTrue(TEXT("结束出牌"), Battle.TryEndPlay(0, Error));
	TestEqual(TEXT("手牌应多于 1 点体力上限"), Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num(), 4);
	TestFalse(TEXT("仍超限时不能直接结束"), Battle.TryAdvancePhase(Error));

	const TArray<int32> Hand = Battle.FindPlayer(0)->GetHandView(Battle.GetZones());
	const int32 DiscardBefore = Battle.GetZones().GetDiscardPile().Num();
	TestFalse(TEXT("少弃一张应被拒绝"), Battle.TryDiscardForTurn(0, { Hand[0] }, Error));
	TestEqual(TEXT("少弃后弃牌堆不变"), Battle.GetZones().GetDiscardPile().Num(), DiscardBefore);
	TestEqual(TEXT("少弃后仍停在弃牌阶段"), Battle.GetPhase(), EHeroKillTurnPhase::Discard);

	TestTrue(TEXT("正好弃置超出的 3 张应成功"), Battle.TryDiscardForTurn(0, { Hand[0], Hand[1], Hand[2] }, Error));
	TestEqual(TEXT("弃牌后手牌应等于体力上限 1"), Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num(), 1);
	TestEqual(TEXT("精确弃牌后应进入结束阶段"), Battle.GetPhase(), EHeroKillTurnPhase::End);
	TestTrue(TEXT("结束阶段应交接"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("本回合状态应被清掉"), Battle.FindPlayer(0)->OngoingStatuses.Num(), 1);
	TestEqual(TEXT("留下的应是跨回合状态"), Battle.FindPlayer(0)->OngoingStatuses[0].StatusId, FString(TEXT("STATUS_KEEP")));
	TestEqual(TEXT("本回合计数应归零"), Battle.FindPlayer(0)->PerTurnCounter, 0);
	TestEqual(TEXT("已完成回合数应保留"), Battle.FindPlayer(0)->CompletedTurnCount, 1);
	TestEqual(TEXT("整局计数应保留"), Battle.GetRoundCount(), 1);

	FHeroKillBattle UnderLimit;
	TestTrue(TEXT("未超限用例应开局"), StartBattle(UnderLimit, 1, 1, -1, 4, Error));
	TestTrue(TEXT("未超限进入判定"), UnderLimit.TryAdvancePhase(Error));
	TestTrue(TEXT("未超限进入摸牌"), UnderLimit.TryAdvancePhase(Error));
	TestTrue(TEXT("未超限进入出牌"), UnderLimit.TryAdvancePhase(Error));
	TestTrue(TEXT("未超限结束出牌"), UnderLimit.TryEndPlay(0, Error));
	const int32 HandCount = UnderLimit.FindPlayer(0)->GetHandView(UnderLimit.GetZones()).Num();
	TestTrue(TEXT("手牌应不超过 4 点体力"), HandCount <= 4);
	TestTrue(TEXT("未超限应直接进入结束"), UnderLimit.TryAdvancePhase(Error));
	TestEqual(TEXT("未超限后阶段应为结束"), UnderLimit.GetPhase(), EHeroKillTurnPhase::End);
	TestEqual(TEXT("未超限不应要求弃牌"), UnderLimit.GetZones().GetDiscardPile().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS10PermissionTest,
	"HeroKill.S10.Turn.RejectWrongSeatOrPhase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 非当前行动方或错误阶段的出牌被拒绝，手牌、阶段和计数都不变。
 */
bool FHeroKillS10PermissionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS10TestInternal;

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("权限用例应开局"), StartBattle(Battle, 1, 2, -1, 4, Error));
	const int32 Hand0 = Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num();
	const int32 Hand1 = Battle.FindPlayer(1)->GetHandView(Battle.GetZones()).Num();
	const uint64 MoveSeq = Battle.GetZones().GetLastMoveSeq();
	const int32 Card0 = Battle.FindPlayer(0)->GetHandView(Battle.GetZones())[0];

	TestFalse(TEXT("起始阶段出牌应被拒绝"), FHeroKillBattleTestAccessor::TryPlayFromHand(Battle, 0, Card0, Error));
	TestEqual(TEXT("错阶段后仍是起始"), Battle.GetPhase(), EHeroKillTurnPhase::Start);
	TestEqual(TEXT("错阶段后移牌序号不变"), Battle.GetZones().GetLastMoveSeq(), MoveSeq);
	TestEqual(TEXT("错阶段后座位 0 手牌张数不变"), Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num(), Hand0);

	TestTrue(TEXT("进入判定"), Battle.TryAdvancePhase(Error));
	TestTrue(TEXT("进入摸牌"), Battle.TryAdvancePhase(Error));
	TestTrue(TEXT("进入出牌"), Battle.TryAdvancePhase(Error));
	const int32 Hand0InPlay = Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num();
	const int32 Card1 = Battle.FindPlayer(1)->GetHandView(Battle.GetZones())[0];
	const uint64 SeqBeforeWrongSeat = Battle.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("非行动方出牌应被拒绝"), FHeroKillBattleTestAccessor::TryPlayFromHand(Battle, 1, Card1, Error));
	TestEqual(TEXT("越权后仍是座位 0 的出牌阶段"), Battle.GetActiveSeat(), 0);
	TestEqual(TEXT("越权后阶段不变"), Battle.GetPhase(), EHeroKillTurnPhase::Play);
	TestEqual(TEXT("越权后移牌序号不变"), Battle.GetZones().GetLastMoveSeq(), SeqBeforeWrongSeat);
	TestEqual(TEXT("越权后座位 0 手牌不变"), Battle.FindPlayer(0)->GetHandView(Battle.GetZones()).Num(), Hand0InPlay);
	TestEqual(TEXT("越权后座位 1 手牌不变"), Battle.FindPlayer(1)->GetHandView(Battle.GetZones()).Num(), Hand1);
	TestEqual(TEXT("越权后本回合计数不变"), Battle.FindPlayer(0)->PerTurnCounter, 1);
	TestEqual(TEXT("越权后整局计数不变"), Battle.GetRoundCount(), 0);
	return true;
}
