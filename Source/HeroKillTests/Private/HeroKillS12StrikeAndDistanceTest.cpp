// 版权与工程归属：HeroKill
// 职责：实现 Step 12 无头用例 HeroKill.S12.*，核验目标与距离拒绝、距离下限、
//       防御免伤、放弃防御扣基础伤害，以及攻防牌进入弃牌堆。
// 依赖：HeroKillCore 对局、距离规则和杀牌结算。不实现增减伤或濒死。
// 生命周期边界：Editor 测试运行期执行，纯内存。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Misc/AutomationTest.h"
#include "Rules/HeroKillCombatRules.h"

namespace HeroKillS12TestInternal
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
		Request.BattleId = 12001ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S12");
		Request.Deck.Name = TEXT("Step12测试牌表");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = false;
		Request.Deck.ExpectedTotalCount = 5;
		FHeroKillDeckEntry Strike;
		Strike.CardId = TEXT("CARD_DEMO_STRIKE");
		Strike.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, Strike.Rank);
		Strike.Count = 1;
		FHeroKillDeckEntry Dodge;
		Dodge.CardId = TEXT("CARD_DEMO_DODGE");
		Dodge.Suit = EHeroKillCardSuit::Heart;
		FHeroKillCardRank::TryCreatePhysical(2, Dodge.Rank);
		Dodge.Count = 1;
		FHeroKillDeckEntry Filler;
		Filler.CardId = TEXT("CARD_DEMO_STRIKE");
		Filler.Suit = EHeroKillCardSuit::Club;
		FHeroKillCardRank::TryCreatePhysical(3, Filler.Rank);
		Filler.Count = 2;
		FHeroKillDeckEntry DefHorse;
		DefHorse.CardId = TEXT("CARD_TEST_DEF_HORSE");
		DefHorse.Suit = EHeroKillCardSuit::Diamond;
		FHeroKillCardRank::TryCreatePhysical(5, DefHorse.Rank);
		DefHorse.Count = 1;
		Request.Deck.Entries.Add(MoveTemp(Strike));
		Request.Deck.Entries.Add(MoveTemp(Dodge));
		Request.Deck.Entries.Add(MoveTemp(Filler));
		Request.Deck.Entries.Add(MoveTemp(DefHorse));
		FHeroKillCardDefinition DefHorseDef;
		DefHorseDef.CardId = TEXT("CARD_TEST_DEF_HORSE");
		DefHorseDef.Name = TEXT("测试防御马");
		DefHorseDef.Category = EHeroKillCardCategory::Equipment;
		DefHorseDef.SubCategory = TEXT("DefensiveMount");
		DefHorseDef.Timing = TEXT("PlayPhase");
		FHeroKillEffectSpec HorseEff;
		HorseEff.HandlerId = TEXT("EFF_STAT_DISTANCE_OFFSET");
		HorseEff.Params.Add(TEXT("DistanceDelta"), FHeroKillEffectParamValue::MakeInt(1));
		DefHorseDef.Effects.Add(MoveTemp(HorseEff));
		Request.CardsById.Add(DefHorseDef.CardId, MoveTemp(DefHorseDef));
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS12RulesTest,
	"HeroKill.S12.Rules.TargetAndDistanceBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 非法目标数、死亡目标和超距离被拒绝。距离修正后不低于 1。
 */
bool FHeroKillS12RulesTest::RunTest(const FString& Parameters)
{
	FHeroKillTargetCheckInput TooFew;
	TooFew.MinTargets = 1;
	TooFew.MaxTargets = 1;
	FHeroKillTargetCheckResult Few = FHeroKillCombatRules::CheckTargets(TooFew);
	TestFalse(TEXT("零个目标应被拒绝"), Few.bOk);

	FHeroKillTargetCheckInput TooMany = TooFew;
	TooMany.TargetSeats = { 1, 0 };
	TooMany.TargetAlive = { true, true };
	TestFalse(TEXT("两个目标应被拒绝"), FHeroKillCombatRules::CheckTargets(TooMany).bOk);

	FHeroKillTargetCheckInput Dead = TooFew;
	Dead.TargetSeats = { 1 };
	Dead.TargetAlive = { false };
	TestFalse(TEXT("死亡目标应被拒绝"), FHeroKillCombatRules::CheckTargets(Dead).bOk);
	TestTrue(TEXT("死亡原因应写明死亡"), FHeroKillCombatRules::CheckTargets(Dead).Error.Contains(TEXT("死亡")));

	FHeroKillTargetCheckInput Self = TooFew;
	Self.ActorSeat = 0;
	Self.TargetSeats = { 0 };
	Self.TargetAlive = { true };
	Self.bAllowSelf = false;
	TestFalse(TEXT("不允许指自己"), FHeroKillCombatRules::CheckTargets(Self).bOk);

	FHeroKillTargetCheckInput Limited = TooFew;
	Limited.TargetSeats = { 1 };
	Limited.TargetAlive = { true };
	Limited.UsesThisTurn = 1;
	Limited.LimitPerTurn = 1;
	TestFalse(TEXT("达到每回合次数应被拒绝"), FHeroKillCombatRules::CheckTargets(Limited).bOk);

	FHeroKillDistanceInput Base;
	TestEqual(TEXT("双座位基础距离应为 1"), FHeroKillCombatRules::ComputeDistance(Base), 1);
	TestTrue(TEXT("攻击范围 1 够到基础距离"), FHeroKillCombatRules::IsWithinAttackRange(Base));

	FHeroKillDistanceInput OnlyOffensive = Base;
	OnlyOffensive.OffensiveModifier = -1;
	TestEqual(TEXT("只有 -1 马时距离下限仍为 1"), FHeroKillCombatRules::ComputeDistance(OnlyOffensive), 1);

	FHeroKillDistanceInput DeepOffensive = Base;
	DeepOffensive.OffensiveModifier = -5;
	TestEqual(TEXT("进攻修正再大也不能使距离小于 1"), FHeroKillCombatRules::ComputeDistance(DeepOffensive), 1);

	FHeroKillDistanceInput DefenseHorse = Base;
	DefenseHorse.DefensiveModifier = 1;
	TestEqual(TEXT("+1 马应把距离加到 2"), FHeroKillCombatRules::ComputeDistance(DefenseHorse), 2);
	TestFalse(TEXT("攻击范围 1 打不到距离 2"), FHeroKillCombatRules::IsWithinAttackRange(DefenseHorse));
	DefenseHorse.AttackRange = 2;
	TestTrue(TEXT("攻击范围 2 打得到距离 2"), FHeroKillCombatRules::IsWithinAttackRange(DefenseHorse));

	FHeroKillDistanceInput Both = Base;
	Both.OffensiveModifier = -1;
	Both.DefensiveModifier = 1;
	TestEqual(TEXT("-1 马与 +1 马相抵后距离为 1"), FHeroKillCombatRules::ComputeDistance(Both), 1);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("对局应进入出牌阶段"), HeroKillS12TestInternal::StartToPlay(Battle, Error));
	// 给防守方装上 +1 防御马，使实时派生距离为 2，验证进攻距离校验拒绝。
	TestTrue(TEXT("给座位 1 装上防御马"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 5 }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Error));
	const uint64 MoveSeq = Battle.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("超距离进攻应被拒绝"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, { TEXT("CARD_DEMO_DODGE") }, 1, Error));
	TestEqual(TEXT("超距离拒绝后不应移牌"), Battle.GetZones().GetLastMoveSeq(), MoveSeq);
	TestTrue(TEXT("卸下防御马恢复距离 1"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 5 }, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), FHeroKillCardLocation::MakeDiscardPile(), Error));

	TestTrue(TEXT("把目标打到 0 血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 1, 0, Error));
	const uint64 SeqAfterDeath = Battle.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("对死人进攻应被拒绝"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, { TEXT("CARD_DEMO_DODGE") }, 1, Error));
	TestEqual(TEXT("死人拒绝后不应移牌"), Battle.GetZones().GetLastMoveSeq(), SeqAfterDeath);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS12StrikeTest,
	"HeroKill.S12.Strike.DefenseNegatesAndPassDamages",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 防御成功不扣血，放弃防御扣基础伤害。攻防实体牌最后都在弃牌堆。
 */
bool FHeroKillS12StrikeTest::RunTest(const FString& Parameters)
{
	const TArray<FString> Responses = { TEXT("CARD_DEMO_DODGE") };

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("防御用例应进入出牌"), HeroKillS12TestInternal::StartToPlay(Battle, Error));
		const int32 HpBefore = Battle.FindPlayer(1)->CurrentHp;
		TestTrue(TEXT("进攻应锁进结算区并发出防御请求"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, Responses, 1, Error));
		TestEqual(TEXT("进攻牌应在结算区"), Battle.GetZones().GetSettlementPile().Num(), 1);
		TestTrue(TEXT("合法防御应成功"), Battle.TrySubmitResponse(HeroKillS12TestInternal::MakeOpenResponse(Battle, TEXT("Defend"), 2), Error));
		TestEqual(TEXT("防御成功不扣血"), Battle.FindPlayer(1)->CurrentHp, HpBefore);
		TestTrue(TEXT("弃牌堆应同时有杀和闪"), Battle.GetZones().GetDiscardPile().Contains(1) && Battle.GetZones().GetDiscardPile().Contains(2));
		TestEqual(TEXT("结算区不应留下这次攻防的牌"), Battle.GetZones().GetSettlementPile().Num(), 0);
		TestEqual(TEXT("弃牌堆正好两张"), Battle.GetZones().GetDiscardPile().Num(), 2);

		const uint64 Seq = Battle.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("本回合第二次杀应被次数限制拒绝"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 3, 1, 1, Responses, 1, Error));
		TestEqual(TEXT("次数拒绝后不再移牌"), Battle.GetZones().GetLastMoveSeq(), Seq);
	}

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("放弃防御用例应进入出牌"), HeroKillS12TestInternal::StartToPlay(Battle, Error));
		TestTrue(TEXT("放弃防御的进攻应开始"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, Responses, 0, Error));
		TestFalse(TEXT("错误防御牌应被拒绝且请求仍在"), Battle.TrySubmitResponse(HeroKillS12TestInternal::MakeOpenResponse(Battle, TEXT("Defend"), 1), Error));
		TestEqual(TEXT("错误防御不扣血"), Battle.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("放弃防御应扣 1 点基础伤害"), Battle.TrySubmitResponse(HeroKillS12TestInternal::MakeOpenResponse(Battle, TEXT("Pass"), 0), Error));
		TestEqual(TEXT("体力应从 4 变为 3"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestTrue(TEXT("目标仍在场上，没有做死亡离场"), Battle.FindPlayer(1)->bAlive);
		TestTrue(TEXT("杀应进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1));
		TestEqual(TEXT("放弃防御时结算区不再留着这张杀"), Battle.GetZones().GetSettlementCardsByEvent(1ULL).Num(), 0);
	}
	return true;
}
