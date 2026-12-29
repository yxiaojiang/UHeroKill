// 版权与工程归属：HeroKill
// 职责：Step 12 攻击距离与目标规则边界、防御抵消与放弃扣血测试（M6 已等价切流至 FHKBattleFlowKernel + FHeroKillCombatRules）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、Rules/HeroKillCombatRules.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Rules/HeroKillCombatRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS12KernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S12_NEW");
		Cfg.Deck.Name = TEXT("S12 新内核攻防测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		// 轮流发牌：席0得 idx 0,2(杀,杀)，席1得 idx 1,3(闪,防御马)
		const TCHAR* Ids[] = { TEXT("CARD_STRIKE"), TEXT("CARD_DODGE"), TEXT("CARD_STRIKE"), TEXT("CARD_DEF_HORSE"), TEXT("CARD_STRIKE"), TEXT("CARD_DODGE") };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Ids); ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = Ids[i];
			E.Suit = EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		FHKCardEquipRuleInfo DefHorse;
		DefHorse.CardId = TEXT("CARD_DEF_HORSE");
		DefHorse.Slot = EHeroKillEquipmentSlot::DefensiveHorse;
		DefHorse.DefensiveDistanceDelta = 1;
		DefHorse.bIsEquipment = true;
		Cfg.EquipRulesByCardId.Add(DefHorse.CardId, DefHorse);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS12RulesTest, "HeroKill.S12.Rules.TargetAndDistanceBounds", HeroKillS12KernelTests::Flags)
bool FHeroKillS12RulesTest::RunTest(const FString& Parameters)
{
	FHeroKillTargetCheckInput TooFew; TooFew.MinTargets = 1; TooFew.MaxTargets = 1;
	TestFalse(TEXT("零目标拒绝"), FHeroKillCombatRules::CheckTargets(TooFew).bOk);
	FHeroKillDistanceInput DistIn; DistIn.BaseDistance = 1; DistIn.OffensiveModifier = -3; DistIn.DefensiveModifier = 0;
	TestEqual(TEXT("他人间距离下限为 1"), FHeroKillCombatRules::ComputeDistance(DistIn), 1);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS12KernelTests::MakeConfig(1201ULL), Err))) return false;
	const int32 HorseId = K.GetZones().GetHandCards(1)[1];
	TestTrue(TEXT("席 1 装防御马使距离增至 2"), K.TestOnly_MoveCardDirect(HorseId, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Err));
	const uint64 MoveSeq = K.GetZones().GetLastMoveSeq();

	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	for (const TArray<int32>& Targets : TArray<TArray<int32>>{{}, {0}, {1, 1}, {-1}, {2}})
	{
		auto Invalid = In;
		Invalid.TargetSeats = Targets;
		TestFalse(TEXT("非法目标拒绝"), K.TryBeginStrike(Invalid, Ev, Err));
		TestEqual(TEXT("未移牌"), K.GetZones().GetLastMoveSeq(), MoveSeq);
		TestEqual(TEXT("未扣次数"), K.GetStrikesUsedThisTurn(), 0);
		TestFalse(TEXT("无残留请求"), K.HasOpenRequest());
	}
	TestFalse(TEXT("超距离进攻应被拒绝"), K.TryBeginStrike(In, Ev, Err));
	TestEqual(TEXT("超距离拒绝后不应移牌"), K.GetZones().GetLastMoveSeq(), MoveSeq);

	TestTrue(TEXT("卸下防御马恢复距离 1"), K.TestOnly_MoveCardDirect(HorseId, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestTrue(TEXT("距离恢复可用"), K.PreviewStrikeEligibility(In, Err));
	TestTrue(TEXT("标记席 1 阵亡"), K.TestOnly_SetSeatAliveTransition(1, false, Err));
	const uint64 SeqDead = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("对死人进攻拒绝"), K.TryBeginStrike(In, Ev, Err));
	TestEqual(TEXT("对死人拒绝零移牌"), K.GetZones().GetLastMoveSeq(), SeqDead);
	TestTrue(TEXT("说明阵亡原因"), Err.Contains(TEXT("阵亡")) || Err.Contains(TEXT("死亡")));
	auto Config = HeroKillS12KernelTests::MakeConfig(1202);
	Config.Deck.Entries[2].CardId = TEXT("CARD_ATK_HORSE");
	auto& Horse = Config.EquipRulesByCardId.Add(TEXT("CARD_ATK_HORSE"));
	Horse.CardId = TEXT("CARD_ATK_HORSE");
	Horse.Slot = EHeroKillEquipmentSlot::OffensiveHorse;
	Horse.OffensiveDistanceDelta = -1;
	Horse.bIsEquipment = true;
	FHKBattleFlowKernel Horses;
	if (!TestTrue(TEXT("双马局"), Horses.TryStart(Config, Err)
		&& Horses.TestOnly_MoveCardDirect(4, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Err))) return false;
	TestFalse(TEXT("无进攻马时超距"), Horses.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("装进攻马抵消防御马"), Horses.TryPlayEquipment(0, 3, Err));
	TestTrue(TEXT("双方各一匹可达"), Horses.PreviewStrikeEligibility(In, Err));
	TestTrue(TEXT("卸防御马"), Horses.TestOnly_MoveCardDirect(4, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestTrue(TEXT("距离下限仍可出杀"), Horses.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("合法重试后结清"), Horses.SubmitDecision(HKLoadoutParity::Reply(Horses, false), Err));
	TestTrue(TEXT("守恒"), Horses.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS12StrikeTest, "HeroKill.S12.Strike.DefenseNegatesAndPassDamages", HeroKillS12KernelTests::Flags)
bool FHeroKillS12StrikeTest::RunTest(const FString& Parameters)
{
	// 1. 出闪防御成功不扣血，且本回合第二次出杀受限次拒绝
	{
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("防御局开局"), K.TryStart(HeroKillS12KernelTests::MakeConfig(12021ULL), Err))) return false;
		const int32 Strike1 = K.GetZones().GetHandCards(0)[0];
		const int32 Strike2 = K.GetZones().GetHandCards(0)[1];
		const int32 DodgeId = K.GetZones().GetHandCards(1)[0];
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { Strike1 }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀入结算区"), K.TryBeginStrike(In, Ev, Err));
		TestEqual(TEXT("结算区恰 1 张杀"), K.GetZones().GetSettlementPile().Num(), 1);
		FHKFlowDecisionSubmission Def = HKLoadoutParity::Reply(K, true); Def.ChosenEntityCardId = DodgeId;
		TestTrue(TEXT("出闪抵消"), K.SubmitDecision(Def, Err));
		TestEqual(TEXT("防御成功不扣血"), K.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("结算区清空"), K.GetZones().GetSettlementPile().Num(), 0);
		TestTrue(TEXT("根事件无遗留底牌"), K.GetZones().GetSettlementCardsByEvent(Ev).IsEmpty());
		TestTrue(TEXT("杀和闪均入弃牌堆"), K.GetZones().GetDiscardPile().Contains(Strike1) && K.GetZones().GetDiscardPile().Contains(DodgeId));

		FHKStrikeActionInput In2; In2.AttackerSeat = 0; In2.BackingCardIds = { Strike2 }; In2.TargetSeats = { 1 };
		const uint64 Seq = K.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("本回合第二次出杀被限次拒绝"), K.TryBeginStrike(In2, Ev, Err));
		TestEqual(TEXT("限次拒绝零移牌"), K.GetZones().GetLastMoveSeq(), Seq);
		TestEqual(TEXT("本回合只出杀一次"), K.GetStrikesUsedThisTurn(), 1);
		TestEqual(TEXT("弃堆正好两张"), K.GetZones().GetDiscardPile().Num(), 2);
		TestEqual(TEXT("交闪只记一次"), K.CountFactsByMoment(EHKAtomicMoment::C05), 1);
		TestEqual(TEXT("完全闪避无伤害事件"), K.CountFactsByMoment(EHKAtomicMoment::H01), 0);
		TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	}
	// 2. 错牌防御拒绝并保留请求，放弃防御扣 1 血
	{
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("放弃局开局"), K.TryStart(HeroKillS12KernelTests::MakeConfig(12022ULL), Err))) return false;
		const int32 Strike1 = K.GetZones().GetHandCards(0)[0];
		const int32 WrongCard = K.GetZones().GetHandCards(1)[1];
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { Strike1 }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
		FHKFlowDecisionSubmission BadDef = HKLoadoutParity::Reply(K, true); BadDef.ChosenEntityCardId = WrongCard;
		const auto Seq = K.GetOpenRequest().RequestSeq;
		const auto Before = K.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("错牌防御拒绝"), K.SubmitDecision(BadDef, Err));
		TestEqual(TEXT("保留原请求"), K.GetOpenRequest().RequestSeq, Seq);
		TestEqual(TEXT("错误防御未移牌"), K.GetZones().GetLastMoveSeq(), Before);
		TestEqual(TEXT("错牌防御不扣血"), K.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("放弃防御"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("放弃防御扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
		TestTrue(TEXT("杀进弃牌堆"), K.GetZones().GetDiscardPile().Contains(Strike1));
		TestTrue(TEXT("放弃后目标仍存活"), K.FindPlayer(1)->bAlive);
		TestTrue(TEXT("本事件结算区清空"), K.GetZones().GetSettlementCardsByEvent(Ev).IsEmpty());
		TestEqual(TEXT("放弃只弃杀"), K.GetZones().GetDiscardPile().Num(), 1);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
