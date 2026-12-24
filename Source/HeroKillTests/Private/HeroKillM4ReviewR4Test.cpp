// 版权与工程归属：HeroKill
// 职责：固化第 4 轮仍开放项的三个独立反例：锦囊实体身份、无中生有目标、门神绑定授权。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，不修改既有 174 项旧测试。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM4ReviewR4Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, const TArray<FString>& Cards)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_M4_R4_COUNTEREXAMPLE");
		Cfg.Deck.Name = TEXT("M4 第4轮独立反例牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FString& CardId : Cards)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = CardId;
			Entry.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
			Entry.Count = 1;
			Cfg.Deck.Entries.Add(Entry);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			FHKSeatStartConfig SeatConfig;
			SeatConfig.Seat = Seat;
			SeatConfig.Faction = Seat == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			SeatConfig.bIsHuman = Seat == 0;
			SeatConfig.MaxHp = 4;
			SeatConfig.InitialHp = 4;
			Cfg.Seats.Add(SeatConfig);
		}
		return Cfg;
	}

	static int32 FindHandCard(const FHKBattleFlowKernel& Kernel, int32 Seat, const FString& CardId)
	{
		for (int32 EntityId : Kernel.GetZones().GetHandCards(Seat))
		{
			const FHeroKillEntityCard* Card = Kernel.GetZones().FindEntityCard(EntityId);
			if (Card && Card->CardId == CardId)
			{
				return EntityId;
			}
		}
		return FHeroKillEntityCard::InvalidEntityCardId;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR4CardIdentityTest, "HeroKill.M4.ReviewR4.CardIdentity", HeroKillM4ReviewR4Tests::Flags)
bool FHeroKillM4ReviewR4CardIdentityTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel Kernel;
	FString Error;
	TestTrue(TEXT("CardIdentity 开局"), Kernel.TryStart(HeroKillM4ReviewR4Tests::MakeConfig(99201ULL,
		{ TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }), Error));
	const int32 BackingId = HeroKillM4ReviewR4Tests::FindHandCard(Kernel, 0, TEXT("CARD_DEMO_DISCARD_ONE"));
	const int32 HandBefore = Kernel.GetZones().GetHandCards(0).Num();
	FHKTrickActionInput Input;
	Input.ActorSeat = 0;
	Input.Kind = EHKTrickKind::NormalDiscardOrSteal;
	Input.EffectiveCardId = TEXT("CARD_DEMO_STEAL_ONE");
	Input.BackingCardIds = { BackingId };
	Input.TargetSeats = { 1 };
	Input.bCanBeNullified = false;
	uint64 EventId = 0ULL;
	TestFalse(TEXT("弃牌实体不得冒充探囊取物"), Kernel.TryBeginTrick(Input, EventId, Error));
	TestEqual(TEXT("拒绝后手牌数量不变"), Kernel.GetZones().GetHandCards(0).Num(), HandBefore);
	TestTrue(TEXT("拒绝后实体仍在手牌"), Kernel.GetZones().GetHandCards(0).Contains(BackingId));
	TestEqual(TEXT("拒绝后无残留帧"), Kernel.GetFrameStackDepth(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR4DrawTargetTest, "HeroKill.M4.ReviewR4.DrawTarget", HeroKillM4ReviewR4Tests::Flags)
bool FHeroKillM4ReviewR4DrawTargetTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel Kernel;
	FString Error;
	TestTrue(TEXT("DrawTarget 开局"), Kernel.TryStart(HeroKillM4ReviewR4Tests::MakeConfig(99202ULL,
		{ TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }), Error));
	const int32 BackingId = HeroKillM4ReviewR4Tests::FindHandCard(Kernel, 0, TEXT("CARD_DEMO_DRAW_TWO"));
	const int32 HandBefore = Kernel.GetZones().GetHandCards(0).Num();
	FHKTrickActionInput Input;
	Input.ActorSeat = 0;
	Input.Kind = EHKTrickKind::NormalDraw;
	Input.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	Input.BackingCardIds = { BackingId };
	Input.TargetSeats = { 1 };
	Input.Amount = 2;
	Input.bCanBeNullified = false;
	uint64 EventId = 0ULL;
	TestFalse(TEXT("无中生有不得指定其他席为目标"), Kernel.TryBeginTrick(Input, EventId, Error));
	TestEqual(TEXT("拒绝后行动席手牌数量不变"), Kernel.GetZones().GetHandCards(0).Num(), HandBefore);
	TestTrue(TEXT("拒绝后实体仍在手牌"), Kernel.GetZones().GetHandCards(0).Contains(BackingId));
	TestEqual(TEXT("拒绝后目标体力不变"), Kernel.FindPlayer(1)->CurrentHp, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR4MenShenBinderTest, "HeroKill.M4.ReviewR4.MenShenBinder", HeroKillM4ReviewR4Tests::Flags)
bool FHeroKillM4ReviewR4MenShenBinderTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Config = HeroKillM4ReviewR4Tests::MakeConfig(99203ULL,
		{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") });
	FHKSeatCombatProfile Profile;
	Profile.bHasMenShenTakeover = true;
	Config.SeatProfiles.Add(0, Profile);
	FHKBattleFlowKernel Kernel;
	FString Error;
	TestTrue(TEXT("MenShenBinder 开局"), Kernel.TryStart(Config, Error));
	TestFalse(TEXT("门神绑定必须由当前行动席发起"), Kernel.TryBindMenShenProtection(0, 1, 1, Error));
	TestTrue(TEXT("合法当前行动席绑定仍可用"), Kernel.TryBindMenShenProtection(0, 1, 0, Error));
	return true;
}

#endif
