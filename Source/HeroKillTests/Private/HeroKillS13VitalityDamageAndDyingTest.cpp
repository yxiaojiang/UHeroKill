// 版权与工程归属：HeroKill
// 职责：实现 Step 13 无头用例 HeroKill.S13.*。核验回复上限、伤害修正为 0 不派发伤害后事件、
//       多次救援救回后父事件继续、救援牌不重复扣除，以及无人救回时离场且终局只结算一次。
// 依赖：体力回复、伤害流水线和杀牌放弃防御。不覆盖摸牌、弃置或无懈。
// 生命周期边界：Editor 测试运行期执行，纯内存。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillVitality.h"
#include "Misc/AutomationTest.h"
#include "Rules/HeroKillCombatRules.h"

namespace HeroKillS13TestInternal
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
		Request.BattleId = 13001ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S13");
		Request.Deck.Name = TEXT("Step13测试牌表");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = false;
		Request.Deck.ExpectedTotalCount = 4;
		FHeroKillDeckEntry Strike;
		Strike.CardId = TEXT("CARD_DEMO_STRIKE");
		Strike.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, Strike.Rank);
		Strike.Count = 1;
		FHeroKillDeckEntry PeachA;
		PeachA.CardId = TEXT("CARD_DEMO_PEACH");
		PeachA.Suit = EHeroKillCardSuit::Heart;
		FHeroKillCardRank::TryCreatePhysical(2, PeachA.Rank);
		PeachA.Count = 1;
		FHeroKillDeckEntry PeachB;
		PeachB.CardId = TEXT("CARD_DEMO_PEACH");
		PeachB.Suit = EHeroKillCardSuit::Heart;
		FHeroKillCardRank::TryCreatePhysical(3, PeachB.Rank);
		PeachB.Count = 2;
		Request.Deck.Entries.Add(MoveTemp(Strike));
		Request.Deck.Entries.Add(MoveTemp(PeachA));
		Request.Deck.Entries.Add(MoveTemp(PeachB));
		FHeroKillCardDefinition PeachDef;
		PeachDef.CardId = TEXT("CARD_DEMO_PEACH");
		PeachDef.Name = TEXT("演武桃");
		PeachDef.Category = EHeroKillCardCategory::Basic;
		PeachDef.SubCategory = TEXT("Heal");
		PeachDef.Timing = TEXT("PlayPhaseOrDying");
		FHeroKillEffectSpec HealEff;
		HealEff.HandlerId = TEXT("EFF_HEAL_HP");
		HealEff.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(1));
		PeachDef.Effects.Add(MoveTemp(HealEff));
		Request.CardsById.Add(PeachDef.CardId, MoveTemp(PeachDef));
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
	FHeroKillS13RecoverTest,
	"HeroKill.S13.Vitality.RecoverClampedAndFullRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 回复量必须为正，结果不超过上限。满血时拒绝，体力不变。
 */
bool FHeroKillS13RecoverTest::RunTest(const FString& Parameters)
{
	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("回复用例应进入出牌"), HeroKillS13TestInternal::StartToPlay(Battle, Error));
	TestTrue(TEXT("先把体力降到 3"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 1, 3, Error));
	TestFalse(TEXT("回复量 0 应被拒绝"), FHeroKillBattleTestAccessor::TryRecoverHpForTest(Battle, 1, 0, Error));
	TestEqual(TEXT("非法回复不改体力"), Battle.FindPlayer(1)->CurrentHp, 3);
	TestTrue(TEXT("超量回复应成功"), FHeroKillBattleTestAccessor::TryRecoverHpForTest(Battle, 1, 5, Error));
	TestEqual(TEXT("回复后应截断到上限 4"), Battle.FindPlayer(1)->CurrentHp, 4);
	TestFalse(TEXT("满血不能再回复"), FHeroKillBattleTestAccessor::TryRecoverHpForTest(Battle, 1, 1, Error));
	TestEqual(TEXT("满血拒绝后仍是 4"), Battle.FindPlayer(1)->CurrentHp, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS13DamageModifierTest,
	"HeroKill.S13.Damage.SourceThenTargetAndZeroSkipsAfter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 来源增伤后再做目标减伤。减到 0 时不扣血，也不派发伤害后事件。
 */
bool FHeroKillS13DamageModifierTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("基础 1、来源 +2、目标 -1 应为 2"), FHeroKillDamagePlay::ComputeFinalDamage(1, 2, -1), 2);
	TestEqual(TEXT("目标减伤可以把最终伤害打到 0"), FHeroKillDamagePlay::ComputeFinalDamage(1, 1, -2), 0);
	TestEqual(TEXT("来源减伤过多时下限仍是 0"), FHeroKillDamagePlay::ComputeFinalDamage(1, -5, 0), 0);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("伤害用例应进入出牌"), HeroKillS13TestInternal::StartToPlay(Battle, Error));
	FHeroKillDamageRequest Bonus;
	Bonus.SourceSeat = 0;
	Bonus.TargetSeat = 1;
	Bonus.BaseDamage = 1;
	Bonus.SourceModifier = 2;
	Bonus.TargetModifier = -1;
	TestTrue(TEXT("增伤后的伤害应打出"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Bonus, Error));
	TestEqual(TEXT("4 点应被扣成 2 点"), Battle.FindPlayer(1)->CurrentHp, 2);
	TestEqual(TEXT("正伤害应派发一次伤害后事件"), Battle.GetPostDamageDispatchCount(), 1);

	const int32 Hp = Battle.FindPlayer(1)->CurrentHp;
	const int32 Posted = Battle.GetPostDamageDispatchCount();
	FHeroKillDamageRequest Zeroed = Bonus;
	Zeroed.BaseDamage = 1;
	Zeroed.SourceModifier = 1;
	Zeroed.TargetModifier = -2;
	TestTrue(TEXT("减到 0 的伤害调用本身成功"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Zeroed, Error));
	TestEqual(TEXT("减到 0 时体力不变"), Battle.FindPlayer(1)->CurrentHp, Hp);
	TestEqual(TEXT("减到 0 时不派发伤害后事件"), Battle.GetPostDamageDispatchCount(), Posted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS13DyingTest,
	"HeroKill.S13.Dying.MultiRescueContinuesAndDeathSettlesOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 两次救援才救回，父事件随后继续。同一张救援牌不能扣第二次。无人救则离场且终局只写一次。
 */
bool FHeroKillS13DyingTest::RunTest(const FString& Parameters)
{
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("救回用例应进入出牌"), HeroKillS13TestInternal::StartToPlay(Battle, Error));
		TestTrue(TEXT("把目标打到 1 点"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 1, 1, Error));
		TestTrue(TEXT("进攻应开始"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, {}, 0, Error));
		TestTrue(TEXT("应装上 source +1，使最终伤害为 2"), FHeroKillBattleTestAccessor::TryArmStrikeModifiers(Battle, 1, 0, Error));
		TestTrue(TEXT("放弃防御应进入濒死"), Battle.TrySubmitResponse(HeroKillS13TestInternal::MakeOpenResponse(Battle, TEXT("Pass"), 0), Error));
		TestTrue(TEXT("求救尚未结束"), Battle.IsDying());
		TestEqual(TEXT("1 点受到 2 点伤害后应为 -1"), Battle.FindPlayer(1)->CurrentHp, -1);
		TestTrue(TEXT("濒死期间人还在场上"), Battle.FindPlayer(1)->bAlive);
		TestEqual(TEXT("救回前不派发伤害后事件"), Battle.GetPostDamageDispatchCount(), 0);
		TestEqual(TEXT("父事件应停在伤害后之前"), Battle.GetEventFrame(0)->ResumeCursor, 1);
		TestEqual(TEXT("先问当前行动者"), Battle.GetOpenRequest()->ResponderSeat, 0);

		TestTrue(TEXT("第一张桃应消耗"), Battle.TrySubmitResponse(HeroKillS13TestInternal::MakeOpenResponse(Battle, TEXT("Rescue"), 3), Error));
		TestEqual(TEXT("第一张桃只加到 0，仍然濒死"), Battle.FindPlayer(1)->CurrentHp, 0);
		TestTrue(TEXT("第一张桃之后仍在求救"), Battle.IsDying());
		TestEqual(TEXT("第一张桃还没让父事件继续"), Battle.GetPostDamageDispatchCount(), 0);
		TestFalse(TEXT("同一张桃不能再扣一次"), Battle.TrySubmitResponse(HeroKillS13TestInternal::MakeOpenResponse(Battle, TEXT("Rescue"), 3), Error));
		TestEqual(TEXT("重复救援不改变体力"), Battle.FindPlayer(1)->CurrentHp, 0);
		TestEqual(TEXT("这张桃只在弃牌堆出现一次"), Battle.GetZones().GetDiscardPile().Contains(3) ? 1 : 0, 1);

		TestTrue(TEXT("第二张桃应救回"), Battle.TrySubmitResponse(HeroKillS13TestInternal::MakeOpenResponse(Battle, TEXT("Rescue"), 2), Error));
		TestEqual(TEXT("救回应回到 1 点"), Battle.FindPlayer(1)->CurrentHp, 1);
		TestFalse(TEXT("救回后不再濒死"), Battle.IsDying());
		TestEqual(TEXT("父事件继续后才派发伤害后事件"), Battle.GetPostDamageDispatchCount(), 1);
		TestEqual(TEXT("进攻事件应已收尾"), Battle.GetEventCount(), 0);
		TestTrue(TEXT("杀和两张桃都在弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1) && Battle.GetZones().GetDiscardPile().Contains(2) && Battle.GetZones().GetDiscardPile().Contains(3));
	}

	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("死亡用例应进入出牌"), HeroKillS13TestInternal::StartToPlay(Battle, Error));
		TestTrue(TEXT("桃先放到判定区，用来核对离场清理"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 2 }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeJudgment(1), Error));
		TestTrue(TEXT("死亡用例把目标打到 1 点"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 1, 1, Error));
		TestTrue(TEXT("死亡用例的进攻应开始"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 2, {}, 0, Error));
		TestTrue(TEXT("死亡用例放弃防御"), Battle.TrySubmitResponse(HeroKillS13TestInternal::MakeOpenResponse(Battle, TEXT("Pass"), 0), Error));
		TestTrue(TEXT("行动者放弃救援"), Battle.TrySubmitResponse(HeroKillS13TestInternal::MakeOpenResponse(Battle, TEXT("Pass"), 0), Error));
		TestTrue(TEXT("另一座位也放弃后应离场"), Battle.TrySubmitResponse(HeroKillS13TestInternal::MakeOpenResponse(Battle, TEXT("Pass"), 0), Error));
		TestFalse(TEXT("离场后不再存活"), Battle.FindPlayer(1)->bAlive);
		TestEqual(TEXT("离场后体力记为 0"), Battle.FindPlayer(1)->CurrentHp, 0);
		TestEqual(TEXT("手牌应被清走"), Battle.GetZones().GetHandCards(1).Num(), 0);
		TestEqual(TEXT("判定区应被清走"), Battle.GetZones().GetJudgmentCards(1).Num(), 0);
		TestTrue(TEXT("判定区的牌进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(2));
		TestTrue(TEXT("杀也进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1));
		TestTrue(TEXT("胜者的手牌还在"), Battle.GetZones().GetHandCards(0).Contains(3));
		TestEqual(TEXT("死亡不派发伤害后事件"), Battle.GetPostDamageDispatchCount(), 0);
		TestEqual(TEXT("座位 0 获胜"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::Seat0Win);
		TestEqual(TEXT("终局只写入一次"), Battle.GetDeathOutcomeAssignmentCount(), 1);
		TestFalse(TEXT("再次结算终局应失败"), FHeroKillBattleTestAccessor::TrySettleDeathOutcome(Battle, Error));
		TestEqual(TEXT("失败的再次结算不增加次数"), Battle.GetDeathOutcomeAssignmentCount(), 1);
		TestEqual(TEXT("结局不被第二次改写"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::Seat0Win);
	}
	return true;
}
