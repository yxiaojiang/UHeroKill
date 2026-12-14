// 版权与工程归属：HeroKill
// 职责：实现 Step 14 无头用例 HeroKill.S14.*。核验摸牌、弃置、易主、结算底牌防误弃、
//       多目标死亡跳过，以及抵消后不产生摸牌。
// 依赖：区域效果和锦囊询问。不覆盖判定翻牌或装备替换。
// 生命周期边界：Editor 测试运行期执行，纯内存。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS14TestInternal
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
	bool StartToPlay(FHeroKillBattle& Battle, FString& Error)
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 14001ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S14");
		Request.Deck.Name = TEXT("Step14测试牌表");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = false;
		Request.Deck.ExpectedTotalCount = 4;
		FHeroKillDeckEntry Trick;
		Trick.CardId = TEXT("CARD_DEMO_TRICK");
		Trick.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, Trick.Rank);
		Trick.Count = 1;
		FHeroKillDeckEntry Nullify;
		Nullify.CardId = TEXT("CARD_DEMO_NULLIFY");
		Nullify.Suit = EHeroKillCardSuit::Heart;
		FHeroKillCardRank::TryCreatePhysical(2, Nullify.Rank);
		Nullify.Count = 1;
		FHeroKillDeckEntry Filler;
		Filler.CardId = TEXT("CARD_DEMO_STRIKE");
		Filler.Suit = EHeroKillCardSuit::Club;
		FHeroKillCardRank::TryCreatePhysical(3, Filler.Rank);
		Filler.Count = 2;
		Request.Deck.Entries.Add(MoveTemp(Trick));
		Request.Deck.Entries.Add(MoveTemp(Nullify));
		Request.Deck.Entries.Add(MoveTemp(Filler));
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
		Request.OpeningCardsPerSeat = 1;
		Request.DrawPerTurn = 1;
		Request.MaxRounds = 200;
		if (!Battle.TryStart(Request, Error))
		{
			return false;
		}
		return Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error);
	}

	bool NoteContains(const TArray<FString>& Notes, const TCHAR* Piece)
	{
		for (const FString& Note : Notes)
		{
			if (Note.Contains(Piece))
			{
				return true;
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS14ZoneTest,
	"HeroKill.S14.Zone.DrawDiscardAndTransfer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 摸牌不影响另一座位。空区域和非法区域不能弃牌。转移后实体 ID 不变。
 */
bool FHeroKillS14ZoneTest::RunTest(const FString& Parameters)
{
	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("区域用例应进入出牌"), HeroKillS14TestInternal::StartToPlay(Battle, Error));
	const int32 Seat0Count = Battle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("座位 0 开局后手里有牌"), Seat0Count > 0);
	const FHeroKillDrawResult Drawn = FHeroKillBattleTestAccessor::TryDrawForSeatForTest(Battle, 1, 1, 1ULL);
	TestTrue(TEXT("指定座位应摸到 1 张"), Drawn.bSuccess && Drawn.DrawnEntityIds.Num() == 1);
	TestEqual(TEXT("给座位 1 摸牌不改变座位 0 的手牌张数"), Battle.GetZones().GetHandCards(0).Num(), Seat0Count);
	TestTrue(TEXT("摸到的牌在座位 1 手牌"), Battle.GetZones().GetHandCards(1).Contains(Drawn.DrawnEntityIds[0]));

	const uint64 MoveSeq = Battle.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("判定区是空的，不能弃牌"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(Battle, 1, EHeroKillCardZone::Judgment, 2, 1ULL, Error));
	TestFalse(TEXT("摸牌堆不是可弃区域"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(Battle, 0, EHeroKillCardZone::DrawPile, 1, 1ULL, Error));
	TestEqual(TEXT("拒绝弃牌后不应移牌"), Battle.GetZones().GetLastMoveSeq(), MoveSeq);

	TestTrue(TEXT("空摸牌堆的补摸应给出缺牌码"), FHeroKillBattleTestAccessor::TryDrawForSeatForTest(Battle, 1, 1, 1ULL).Availability == EHeroKillDrawAvailability::RecycleDisabled);
	TestEqual(TEXT("缺牌后座位 0 手牌仍不变"), Battle.GetZones().GetHandCards(0).Num(), Seat0Count);

	const int32 KeptId = Battle.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("应能把牌转给另一座位"), FHeroKillBattleTestAccessor::TryTransferForTest(Battle, KeptId, FHeroKillCardLocation::MakeHand(1), Error));
	TestTrue(TEXT("实体 ID 仍能找到这张牌"), Battle.GetZones().FindEntityCard(KeptId) != nullptr);
	TestTrue(TEXT("转移后牌在座位 1 手牌"), Battle.GetZones().GetHandCards(1).Contains(KeptId));
	TestFalse(TEXT("原手牌不再持有这张牌"), Battle.GetZones().GetHandCards(0).Contains(KeptId));

	const int32 EquipId = Battle.GetZones().GetHandCards(0).Num() > 0 ? Battle.GetZones().GetHandCards(0)[0] : 0;
	TestTrue(TEXT("手里还应有一张可装备的牌"), EquipId != 0);
	TestTrue(TEXT("先放进武器槽"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { EquipId }, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Error));
	TestTrue(TEXT("装备区的牌应能弃置"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(Battle, 0, EHeroKillCardZone::Equipment, EquipId, 1ULL, Error));
	TestTrue(TEXT("弃掉的装备进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(EquipId));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS14SettlementTest,
	"HeroKill.S14.Settlement.StolenBaseCardNotDiscarded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 子流程把父事件底牌拿走后，收尾不得把它抢回弃牌堆。
 */
bool FHeroKillS14SettlementTest::RunTest(const FString& Parameters)
{
	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("防误弃用例应进入出牌"), HeroKillS14TestInternal::StartToPlay(Battle, Error));
	FHeroKillTrickTarget Target;
	Target.Seat = 1;
	Target.EffectKind = 0;
	Target.Amount = 1;
	TestTrue(TEXT("锦囊应锁进结算区"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, 1, { Target }, {}, Error));
	TestTrue(TEXT("夹具模拟子流程将底牌移走"), FHeroKillBattleTestAccessor::TryTransferForTest(Battle, 1, FHeroKillCardLocation::MakeHand(0), Error));
	TestTrue(TEXT("目标放弃抵消"), Battle.TrySubmitResponse(HeroKillS14TestInternal::MakeOpenResponse(Battle, TEXT("Resolve"), 0), Error));
	TestTrue(TEXT("被拿走的底牌仍在手牌"), Battle.GetZones().GetHandCards(0).Contains(1));
	TestFalse(TEXT("收尾没有把这张底牌弃掉"), Battle.GetZones().GetDiscardPile().Contains(1));
	TestTrue(TEXT("应记下跳过默认弃置"), HeroKillS14TestInternal::NoteContains(Battle.GetSettlementSkipNotes(), TEXT("跳过默认弃置")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS14TrickTest,
	"HeroKill.S14.Trick.NullifySkipsAndDeadTargetSkipped",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 抵消后不摸牌。前一个目标把后一个目标打死时，后一个目标被跳过。
 */
bool FHeroKillS14TrickTest::RunTest(const FString& Parameters)
{
	const TArray<FString> NullifyIds = { TEXT("CARD_DEMO_NULLIFY") };

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("抵消用例应进入出牌"), HeroKillS14TestInternal::StartToPlay(Battle, Error));
		FHeroKillTrickTarget Target;
		Target.Seat = 1;
		Target.EffectKind = 0;
		Target.Amount = 1;
		TestTrue(TEXT("抵消用例的锦囊应开始"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, 1, { Target }, NullifyIds, Error));
		const int32 DrawCount = Battle.GetZones().GetDrawPile().Num();
		TestFalse(TEXT("错误的抵消牌应被拒绝"), Battle.TrySubmitResponse(HeroKillS14TestInternal::MakeOpenResponse(Battle, TEXT("Nullify"), 3), Error));
		TestEqual(TEXT("拒绝抵消时摸牌堆不变"), Battle.GetZones().GetDrawPile().Num(), DrawCount);
		TestTrue(TEXT("合法抵消应成功"), Battle.TrySubmitResponse(HeroKillS14TestInternal::MakeOpenResponse(Battle, TEXT("Nullify"), 2), Error));
		TestEqual(TEXT("抵消后没有摸牌"), Battle.GetZones().GetDrawPile().Num(), DrawCount);
		TestTrue(TEXT("费用牌进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1));
		TestTrue(TEXT("抵消牌进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(2));
		TestTrue(TEXT("座位 0 的另一张手牌还在"), Battle.GetZones().GetHandCards(0).Contains(3));
	}

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("跳过用例应进入出牌"), HeroKillS14TestInternal::StartToPlay(Battle, Error));
		FHeroKillTrickTarget First;
		First.Seat = 0;
		First.EffectKind = 1;
		First.Amount = 4;
		First.EffectSeat = 1;
		FHeroKillTrickTarget Second;
		Second.Seat = 1;
		Second.EffectKind = 0;
		Second.Amount = 1;
		TestTrue(TEXT("多目标锦囊应开始"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, 1, { Second, First }, NullifyIds, Error));
		TestEqual(TEXT("先问当前行动者"), Battle.GetOpenRequest()->ResponderSeat, 0);
		const int32 DrawCount = Battle.GetZones().GetDrawPile().Num();
		TestTrue(TEXT("行动者让效果生效"), Battle.TrySubmitResponse(HeroKillS14TestInternal::MakeOpenResponse(Battle, TEXT("Resolve"), 0), Error));
		TestTrue(TEXT("伤害后应进入濒死"), Battle.IsDying());
		TestTrue(TEXT("第一家放弃救援"), Battle.TrySubmitResponse(HeroKillS14TestInternal::MakeOpenResponse(Battle, TEXT("Pass"), 0), Error));
		TestTrue(TEXT("第二家放弃后离场并跳过"), Battle.TrySubmitResponse(HeroKillS14TestInternal::MakeOpenResponse(Battle, TEXT("Pass"), 0), Error));
		TestFalse(TEXT("后序目标已经死亡"), Battle.FindPlayer(1)->bAlive);
		TestTrue(TEXT("死亡目标被跳过"), HeroKillS14TestInternal::NoteContains(Battle.GetTrickSkipNotes(), TEXT("已死亡")));
		TestEqual(TEXT("被跳过的目标没有摸牌"), Battle.GetZones().GetDrawPile().Num(), DrawCount);
		TestTrue(TEXT("费用牌进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1));
		TestEqual(TEXT("终局只因这次死亡写成座位 0 获胜"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::Seat0Win);
	}
	return true;
}
