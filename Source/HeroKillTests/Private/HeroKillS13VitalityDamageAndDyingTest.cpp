// 版权与工程归属：HeroKill
// 职责：Step 13 伤害来源/目标时序与零伤跳过、多次救援继续与单次死亡结算、回复上限截断与满血拒绝测试（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS13KernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 SeatCount = 3, int32 Hp1 = 4)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S13_NEW");
		Cfg.Deck.Name = TEXT("S13 新内核生命测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 12; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = TEXT("CARD_PEACH");
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = (s == 1) ? Hp1 : 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS13DamageOrderTest, "HeroKill.S13.Damage.SourceThenTargetAndZeroSkipsAfter", HeroKillS13KernelTests::Flags)
bool FHeroKillS13DamageOrderTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS13KernelTests::MakeConfig(1301ULL), Err))) return false;
	FHKDamageInput ZeroDmg; ZeroDmg.SourceSeat = 0; ZeroDmg.TargetSeat = 1; ZeroDmg.BaseAmount = 0; ZeroDmg.Category = EHKDamageCategory::Strike;
	uint64 Ev0 = 0ULL;
	TestTrue(TEXT("零伤调用不报错"), K.TryBeginDamage(ZeroDmg, Ev0, Err));
	TestEqual(TEXT("零伤不产生实伤 H07"), K.CountFactsByMoment(EHKAtomicMoment::H07), 0);
	TestEqual(TEXT("零伤不扣血"), K.FindPlayer(1)->CurrentHp, 4);

	FHKDamageInput RealDmg; RealDmg.SourceSeat = 0; RealDmg.TargetSeat = 1; RealDmg.BaseAmount = 1; RealDmg.Category = EHKDamageCategory::Strike;
	uint64 Ev1 = 0ULL;
	TestTrue(TEXT("正伤生效"), K.TryBeginDamage(RealDmg, Ev1, Err));
	TestEqual(TEXT("扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
	int32 H08Idx = INDEX_NONE, H09Idx = INDEX_NONE;
	for (int32 i = 0; i < K.GetPublishedFacts().Num(); ++i)
	{
		if (K.GetPublishedFacts()[i].Moment == EHKAtomicMoment::H08 && H08Idx == INDEX_NONE) H08Idx = i;
		if (K.GetPublishedFacts()[i].Moment == EHKAtomicMoment::H09 && H09Idx == INDEX_NONE) H09Idx = i;
	}
	TestTrue(TEXT("来源造成伤害 H08 先于目标受伤 H09"), H08Idx != INDEX_NONE && H09Idx != INDEX_NONE && H08Idx < H09Idx);
	for (int32 Bonus : {2, 0, -3, 1})
	{
		auto Config = HeroKillS13KernelTests::MakeConfig(13030 + Bonus, 2);
		auto& Hero = Config.SeatLoadouts.FindOrAdd(1).Hero;
		Hero.HeroId = TEXT("HERO_S13_DEF");
		Hero.MaxHp = Hero.InitialHp = 4;
		Hero.InnateSkillIds.Add(TEXT("SK_S13_DEF"));
		auto& Skill = Config.LoadoutCatalog.SkillsById.Add(TEXT("SK_S13_DEF"));
		Skill.SkillId = Skill.Name = TEXT("SK_S13_DEF");
		Skill.bEnabled = true;
		Skill.TriggerMode = EHeroKillSkillTriggerMode::Passive;
		Skill.TargetRule = TEXT("Self");
		Skill.Effects.Add(HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_DAMAGE_MOD"), TEXT("TakeDamageDelta"), Bonus == 1 ? -2 : -1));
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("增减伤局开局"), B.TryStart(Config, Err))) return false;
		auto Dmg = RealDmg;
		Dmg.SourceBonus = Bonus;
		TestTrue(TEXT("伤害计算"), B.TryBeginDamage(Dmg, Ev1, Err));
		const int32 Actual = Bonus == 2 ? 2 : 0;
		TestEqual(TEXT("增减伤与零下限"), B.FindPlayer(1)->CurrentHp, 4 - Actual);
		TestEqual(TEXT("实伤派发"), B.CountFactsByMoment(EHKAtomicMoment::H07), Actual > 0 ? 1 : 0);
		TestEqual(TEXT("来源伤后"), B.CountFactsByMoment(EHKAtomicMoment::H08), Actual > 0 ? 1 : 0);
		TestEqual(TEXT("目标伤后"), B.CountFactsByMoment(EHKAtomicMoment::H09), Actual > 0 ? 1 : 0);
		TestTrue(TEXT("无挂起"), !B.HasOpenRequest() && B.GetFrameStackDepth() == 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS13DyingTest, "HeroKill.S13.Dying.MultiRescueContinuesAndDeathSettlesOnce", HeroKillS13KernelTests::Flags)
bool FHeroKillS13DyingTest::RunTest(const FString& Parameters)
{
	// 1. 跌至 -1，连续吃 2 颗药救回至 +1
	{
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS13KernelTests::MakeConfig(13021ULL, 3, 1), Err))) return false;
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 2; Dmg.Category = EHKDamageCategory::Strike;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("2 伤打至 -1"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("进入濒死求药"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		FHKFlowDecisionSubmission R1 = HKLoadoutParity::Reply(K, true);
		R1.ChosenEntityCardId = K.GetZones().GetHandCards(K.GetOpenRequest().ResponderSeat)[0];
		TestEqual(TEXT("濒死未派发伤后"), K.CountFactsByMoment(EHKAtomicMoment::H07), 0);
		TestTrue(TEXT("第一药回至 0 仍濒死"), K.SubmitDecision(R1, Err));
		const auto Original = K.GetOpenRequest().RequestSeq;
		const auto Discard = K.GetZones().GetDiscardPile();
		const auto Budget = K.GetBudget().UsedCount;
		TestFalse(TEXT("旧号重复提交拒绝"), K.SubmitDecision(R1, Err));
		auto Reused = HKLoadoutParity::Reply(K, true);
		Reused.ChosenEntityCardId = R1.ChosenEntityCardId;
		TestFalse(TEXT("原药不能再扣一次"), K.SubmitDecision(Reused, Err));
		TestEqual(TEXT("保留救援请求"), K.GetOpenRequest().RequestSeq, Original);
		TestEqual(TEXT("拒绝未扣预算"), K.GetBudget().UsedCount, Budget);
		TestEqual(TEXT("没有重复弃置"), K.GetZones().GetDiscardPile(), Discard);
		TestEqual(TEXT("第一张药后仍未派发伤后"), K.CountFactsByMoment(EHKAtomicMoment::H07), 0);
		TestEqual(TEXT("仍处于濒死求药"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		TestEqual(TEXT("体力为 0"), K.FindPlayer(1)->CurrentHp, 0);
		FHKFlowDecisionSubmission R2 = HKLoadoutParity::Reply(K, true);
		R2.ChosenEntityCardId = K.GetZones().GetHandCards(K.GetOpenRequest().ResponderSeat)[0];
		TestTrue(TEXT("第二药回至 1 脱险"), K.SubmitDecision(R2, Err));
		TestEqual(TEXT("体力回到 1 且存活"), K.FindPlayer(1)->CurrentHp, 1);
		TestTrue(TEXT("仍然存活"), K.FindPlayer(1)->bAlive);
		TestEqual(TEXT("脱险后只派一次伤后"), K.CountFactsByMoment(EHKAtomicMoment::H07), 1);
		TestEqual(TEXT("两次救援生效"), K.CountFactsByMoment(EHKAtomicMoment::L05), 2);
		TestTrue(TEXT("两张实际药都在弃堆"), K.GetZones().GetDiscardPile().Contains(R1.ChosenEntityCardId)
			&& K.GetZones().GetDiscardPile().Contains(R2.ChosenEntityCardId));
		TestTrue(TEXT("父事件恢复完成"), K.GetFrameStackDepth() == 0 && !K.HasOpenRequest());
	}
	// 2. 放弃救援，死亡仅结算一次
	{
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS13KernelTests::MakeConfig(13022ULL, 3, 1), Err))) return false;
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
		uint64 Ev = 0ULL;
		const auto DeadHand = K.GetZones().GetHandCards(1);
		const int32 Delayed = DeadHand[0];
		if (!TestTrue(TEXT("判定区布场"), K.TestOnly_MoveCardDirect(Delayed, FHeroKillCardLocation::MakeJudgment(1), Err))) return false;
		TestTrue(TEXT("1 伤濒死"), K.TryBeginDamage(Dmg, Ev, Err));
		while (K.HasOpenRequest()) { TestTrue(TEXT("放弃救援"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err)); }
		TestFalse(TEXT("席 1 已阵亡"), K.FindPlayer(1)->bAlive);
		TestEqual(TEXT("L09 死亡确认恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::L09), 1);
		TestTrue(TEXT("非终局清区"), K.GetZones().GetHandCards(1).IsEmpty() && K.GetZones().GetJudgmentCards(1).IsEmpty());
		TestEqual(TEXT("非终局继续"), K.GetOutcome(), EHKBattleOutcome::InProgress);
		for (int32 Card : DeadHand) TestTrue(TEXT("实牌清区入弃堆"), K.GetZones().GetDiscardPile().Contains(Card));
		TestEqual(TEXT("死亡清理恰一次"), K.CountFactsByMoment(EHKAtomicMoment::L11), 1);
		TestTrue(TEXT("非终局守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 原例双席牌序：首张杀，随后三张桃。来源增伤改由牌定义提供同等伤害。
	for (bool bSelfRescue : {false, true})
	{
		auto Config = HeroKillS13KernelTests::MakeConfig(13001, 2, 1);
		Config.OpeningCardsPerSeat = 1;
		Config.BaseDrawPerTurn = 1;
		Config.bStartInPlayPhase = false;
		Config.Deck.bAllowDiscardRecycle = false;
		Config.Deck.Entries.SetNum(4);
		Config.Deck.ExpectedTotalCount = 4;
		auto& StrikeCard = Config.Deck.Entries[0];
		StrikeCard.CardId = TEXT("CARD_DEMO_STRIKE");
		StrikeCard.Suit = EHeroKillCardSuit::Spade;
		for (int32 i = 1; i < 4; ++i)
		{
			Config.Deck.Entries[i].CardId = TEXT("CARD_DEMO_PEACH");
			FHeroKillCardRank::TryCreatePhysical(i == 1 ? 2 : 3, Config.Deck.Entries[i].Rank);
		}
		Config.CardEffectParamsByCardId.Add(StrikeCard.CardId).Damage = 2;
		Config.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH")).Heal = 1;
		FHKBattleFlowKernel B;
		FString Error;
		if (!TestTrue(TEXT("双席四牌开局"), B.TryStart(Config, Error) && HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
		TestEqual(TEXT("行动席持杀和桃"), B.GetZones().GetHandCards(0), TArray<int32>({1, 3}));
		TestEqual(TEXT("目标持桃"), B.GetZones().GetHandCards(1), TArray<int32>({2}));
		if (!bSelfRescue && !TestTrue(TEXT("死亡局判定区布场"), B.TestOnly_MoveCardDirect(2, FHeroKillCardLocation::MakeJudgment(1), Error))) return false;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.TargetSeats = {1};
		Strike.BackingCardIds = {1};
		Strike.EffectiveCardId = StrikeCard.CardId;
		uint64 Root = 0;
		if (!TestTrue(TEXT("出杀与放弃防御"), B.TryBeginStrike(Strike, Root, Error)
			&& B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error))) return false;
		if (!TestEqual(TEXT("濒死求药"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue)) return false;
		TestEqual(TEXT("实际伤害二"), B.FindPlayer(1)->CurrentHp, -1);
		TestTrue(TEXT("求药期间仍存活"), B.FindPlayer(1)->bAlive);
		TestEqual(TEXT("仅同阵营求药"), B.GetOpenRequest().ResponderSeat, 1);
		TestEqual(TEXT("父攻击未结清"), B.GetBudget().ActiveRootEventId, Root);
		const auto Seq = B.GetOpenRequest().RequestSeq;
		const auto Move = B.GetZones().GetLastMoveSeq();
		auto WrongCard = HKLoadoutParity::Reply(B, true);
		WrongCard.ChosenEntityCardId = 3;
		TestFalse(TEXT("自救者不能交敌方桃"), B.SubmitDecision(WrongCard, Error));
		auto Enemy = HKLoadoutParity::Reply(B, true);
		Enemy.ResponderSeat = 0;
		Enemy.ChosenEntityCardId = 3;
		TestFalse(TEXT("敌方普通桃被拒"), B.SubmitDecision(Enemy, Error));
		TestEqual(TEXT("保留求药原号"), B.GetOpenRequest().RequestSeq, Seq);
		TestEqual(TEXT("拒绝零移牌"), B.GetZones().GetLastMoveSeq(), Move);
		if (bSelfRescue)
		{
			auto Self = HKLoadoutParity::Reply(B, true);
			Self.ChosenEntityCardId = 2;
			if (!TestTrue(TEXT("自救一张"), B.SubmitDecision(Self, Error))) return false;
			TestEqual(TEXT("仍为零血"), B.FindPlayer(1)->CurrentHp, 0);
			TestEqual(TEXT("同席继续求药"), B.GetOpenRequest().ResponderSeat, 1);
			TestTrue(TEXT("自救桃入弃堆"), B.GetZones().GetDiscardPile().Contains(2));
		}
		if (!TestTrue(TEXT("放弃求药"), HKLoadoutParity::DeclineAll(B, Error))) return false;
		TestEqual(TEXT("终局保留实际血量"), B.FindPlayer(1)->CurrentHp, bSelfRescue ? 0 : -1);
		TestFalse(TEXT("死亡确认"), B.FindPlayer(1)->bAlive);
		TestEqual(TEXT("目标阵营全灭"), B.GetOutcome(), EHKBattleOutcome::AllyWin);
		TestEqual(TEXT("仅一次死亡"), B.CountFactsByMoment(EHKAtomicMoment::L09), 1);
		TestEqual(TEXT("终局不清区"), B.CountFactsByMoment(EHKAtomicMoment::L11), 0);
		TestEqual(TEXT("终局不派伤后"), B.CountFactsByMoment(EHKAtomicMoment::H08), 0);
		TestTrue(TEXT("保留结算中的杀"), B.GetZones().GetSettlementPile().Contains(1));
		TestTrue(TEXT("保留胜方桃"), B.GetZones().GetHandCards(0).Contains(3));
		if (!bSelfRescue) TestTrue(TEXT("终局保留判定牌"), B.GetZones().GetJudgmentCards(1).Contains(2));
		TestFalse(TEXT("终局后拒绝推进"), B.TryAdvancePhase(Error));
		TestEqual(TEXT("胜负只写一次"), B.CountFactsByMoment(EHKAtomicMoment::G07), 1);
		TestTrue(TEXT("终局清栈守恒"), !B.HasOpenRequest() && B.GetFrameStackDepth() == 0 && B.GetZones().VerifyConservation(Error));
		AddInfo(FString::Printf(TEXT("双席自救%d，终局血量%d，弃堆%d，判定区%d，结算区%d"), bSelfRescue,
			B.FindPlayer(1)->CurrentHp, B.GetZones().GetDiscardPile().Num(), B.GetZones().GetJudgmentCards(1).Num(), B.GetZones().GetSettlementPile().Num()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS13VitalityTest, "HeroKill.S13.Vitality.RecoverClampedAndFullRejected", HeroKillS13KernelTests::Flags)
bool FHeroKillS13VitalityTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS13KernelTests::MakeConfig(1303ULL, 2, 4), Err))) return false;
	const int32 Peach0 = K.GetZones().GetHandCards(0)[0];
	TestFalse(TEXT("满血拒绝吃药"), K.TryPlayPeachCard(0, Peach0, { 0 }, Err));
	TestEqual(TEXT("满血拒药不消耗手牌"), K.GetZones().GetHandCards(0).Num(), 2);

	TestTrue(TEXT("扣至 3 血"), K.TestOnly_SetSeatHp(0, 3, Err));
	int32 ActualRec = 0;
	const auto Before = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("零回复拒绝"), K.TryRecoverHp(0, 0, TEXT("Zero"), ActualRec, Err));
	TestEqual(TEXT("零回复不变血"), K.FindPlayer(0)->CurrentHp, 3);
	TestEqual(TEXT("零回复无移牌"), K.GetZones().GetLastMoveSeq(), Before);
	TestTrue(TEXT("回复 5 点截断至上限 4"), K.TryRecoverHp(0, 5, TEXT("ClampTest"), ActualRec, Err));
	TestEqual(TEXT("实际回复仅 1 点"), ActualRec, 1);
	TestEqual(TEXT("体力不超过上限 4"), K.FindPlayer(0)->CurrentHp, 4);
	TestFalse(TEXT("恢复满血后再拒药"), K.TryPlayPeachCard(0, Peach0, {0}, Err));
	TestEqual(TEXT("原药保留"), K.GetZones().GetLastMoveSeq(), Before);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
