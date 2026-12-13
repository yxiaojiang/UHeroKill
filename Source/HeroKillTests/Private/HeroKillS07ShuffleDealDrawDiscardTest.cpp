// 版权与工程归属：HeroKill
// 职责：实现 Step 07 无头自动化回归用例 HeroKill.S07.*，核验同种子洗牌复现、指定牌序开局发牌、
//       牌顶摸牌顺序与余量，以及重复弃置被拒且弃牌堆无重号。
// 依赖：HeroKillCore（区域管理器、对局洗牌流）与 UE Core AutomationTest 框架。
// 生命周期边界：仅在 Editor / UnrealEditor-Cmd 无头测试运行期注册与执行，纯内存零文件副作用。

#include "CoreMinimal.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Misc/AutomationTest.h"
#include "Probability/HeroKillBattleRng.h"

namespace HeroKillS07TestInternal
{
	/** 展开 8 张实体牌，初始摸牌堆顺序为实体 ID 1..8。 */
	FHeroKillDeckDefinition BuildSampleDeck()
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S07_TEST");
		Deck.Name = TEXT("Step07测试牌表");
		Deck.Version = TEXT("0.1.0-test");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		Deck.ExpectedTotalCount = 8;

		auto AddEntry = [&Deck](const TCHAR* CardId, EHeroKillCardSuit Suit, int32 RankNum, int32 Count)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = CardId;
			Entry.Suit = Suit;
			FHeroKillCardRank::TryCreatePhysical(RankNum, Entry.Rank);
			Entry.Count = Count;
			Deck.Entries.Add(MoveTemp(Entry));
		};

		AddEntry(TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 2);
		AddEntry(TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 9, 1);
		AddEntry(TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Heart, 7, 1);
		AddEntry(TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 2, 1);
		AddEntry(TEXT("CARD_DEMO_DRAW"), EHeroKillCardSuit::Club, 5, 1);
		AddEntry(TEXT("CARD_DEMO_WEAPON"), EHeroKillCardSuit::Spade, 1, 1);
		AddEntry(TEXT("CARD_DEMO_WEAPON"), EHeroKillCardSuit::Diamond, 12, 1);
		return Deck;
	}

	bool InitializeManager(FHeroKillCardZoneManager& Manager, FString& Error)
	{
		return Manager.InitializeFromDeck(BuildSampleDeck(), 2, Error);
	}

	/** 用与实现相同的末尾向前 Fisher-Yates 独立推演期望牌序，作为洗牌 oracle。 */
	TArray<int32> ExpectedShuffledOrder(const TArray<int32>& InitialOrder, uint64 Seed, uint64& OutShuffleDraws)
	{
		TArray<int32> Order = InitialOrder;
		FHeroKillBattleRng Rng(Seed);
		FHeroKillPcg32& ShuffleStream = Rng.GetShuffleStream();
		for (int32 Index = Order.Num() - 1; Index >= 1; --Index)
		{
			uint32 SwapIndex = 0u;
			ShuffleStream.TryNextUniform(static_cast<uint64>(Index) + 1ULL, SwapIndex);
			const int32 TargetIndex = static_cast<int32>(SwapIndex);
			if (TargetIndex != Index)
			{
				const int32 Temp = Order[Index];
				Order[Index] = Order[TargetIndex];
				Order[TargetIndex] = Temp;
			}
		}
		OutShuffleDraws = Rng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		return Order;
	}

	bool SameOrder(const TArray<int32>& Left, const TArray<int32>& Right)
	{
		if (Left.Num() != Right.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < Left.Num(); ++Index)
		{
			if (Left[Index] != Right[Index])
			{
				return false;
			}
		}
		return true;
	}

	bool HasUniqueIds(const TArray<int32>& Ids)
	{
		TSet<int32> Seen;
		for (const int32 Id : Ids)
		{
			bool bDuplicate = false;
			Seen.Add(Id, &bDuplicate);
			if (bDuplicate)
			{
				return false;
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS07ShuffleReproTest,
	"HeroKill.S07.Shuffle.SameSeedOrderReproducible",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 同一种子的两次洗牌牌序必须一致，并与独立 Fisher-Yates 推演一致；实体牌集合保持不变。
 */
bool FHeroKillS07ShuffleReproTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS07TestInternal;

	const uint64 Seed = 20261213ULL;
	FString Error;
	FHeroKillCardZoneManager First;
	FHeroKillCardZoneManager Second;
	TestTrue(TEXT("第一副牌应完成展开"), InitializeManager(First, Error));
	TestTrue(TEXT("第二副牌应完成展开"), InitializeManager(Second, Error));

	const TArray<int32> InitialOrder = First.GetDrawPile();
	TestEqual(TEXT("展开后摸牌堆应为 8 张"), InitialOrder.Num(), 8);
	const int32 TotalBefore = First.GetTotalEntityCardCount();

	FHeroKillBattleRng FirstRng(Seed);
	FHeroKillBattleRng SecondRng(Seed);
	TestTrue(TEXT("第一副洗牌应成功"), First.ShuffleDrawPile(FirstRng, Error));
	TestTrue(TEXT("第二副洗牌应成功"), Second.ShuffleDrawPile(SecondRng, Error));

	TestTrue(TEXT("同种子两次洗牌牌序应 100% 一致"), SameOrder(First.GetDrawPile(), Second.GetDrawPile()));

	uint64 OracleDraws = 0ULL;
	const TArray<int32> OracleOrder = ExpectedShuffledOrder(InitialOrder, Seed, OracleDraws);
	TestTrue(TEXT("洗牌结果应与独立 Fisher-Yates 推演一致"), SameOrder(First.GetDrawPile(), OracleOrder));
	TestEqual(TEXT("洗牌流消费步数应与推演一致"), FirstRng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), OracleDraws);
	TestEqual(TEXT("技能流不应被洗牌推进"), FirstRng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);
	TestEqual(TEXT("电脑决策流不应被洗牌推进"), FirstRng.GetStreamConsumedDraws(EHeroKillRngStream::AI), 0ULL);

	TArray<int32> Sorted = First.GetDrawPile();
	Sorted.Sort();
	TestTrue(TEXT("洗牌后实体牌集合应与展开顺序集合相同"), SameOrder(Sorted, InitialOrder));
	TestEqual(TEXT("洗牌后实体牌总数不变"), First.GetTotalEntityCardCount(), TotalBefore);
	TestTrue(TEXT("洗牌后守恒应成立"), First.VerifyConservation(Error));
	for (const int32 EntityCardId : First.GetDrawPile())
	{
		const FHeroKillEntityCard* Card = First.FindEntityCard(EntityCardId);
		TestNotNull(TEXT("洗牌后每张牌仍应可查"), Card);
		if (Card != nullptr)
		{
			TestEqual(TEXT("洗牌不得改变区域归属"), Card->Location.Zone, EHeroKillCardZone::DrawPile);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS07FixedOrderDealTest,
	"HeroKill.S07.FixedOrder.OpeningDealHandsAndRemainder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 跳过洗牌并注入指定牌序后，按座次轮转发牌，双方手牌与牌堆顶余牌必须精确相符。
 */
bool FHeroKillS07FixedOrderDealTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS07TestInternal;

	FHeroKillCardZoneManager Manager;
	FString Error;
	TestTrue(TEXT("牌表应成功展开"), InitializeManager(Manager, Error));

	const TArray<int32> FixedOrder = { 8, 7, 6, 5, 4, 3, 2, 1 };
	const TArray<int32> BeforeReject = Manager.GetDrawPile();
	TArray<int32> DuplicateOrder = FixedOrder;
	DuplicateOrder[1] = DuplicateOrder[0];
	TestFalse(TEXT("含重复 ID 的指定牌序应被拒绝"), Manager.TryInjectFixedDrawOrder(DuplicateOrder, Error));
	TestTrue(TEXT("拒绝注入后原牌序不变"), SameOrder(Manager.GetDrawPile(), BeforeReject));

	FHeroKillBattleRng UntouchedRng(7ULL);
	const uint64 ShuffleBefore = UntouchedRng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
	TestTrue(TEXT("合法指定牌序应注入成功"), Manager.TryInjectFixedDrawOrder(FixedOrder, Error));
	TestEqual(TEXT("注入指定牌序不得推进另外准备的洗牌流"), UntouchedRng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);
	TestTrue(TEXT("注入后牌序应与指定序列一致"), SameOrder(Manager.GetDrawPile(), FixedOrder));

	const FHeroKillOpeningDealResult Deal = Manager.DealOpeningHands(2, 70ULL);
	TestTrue(TEXT("每人 2 张的开局发牌应成功"), Deal.bSuccess);
	TestEqual(TEXT("发牌应留下 4 条移牌记录"), Deal.MoveResult.Records.Num(), 4);

	const TArray<int32> Seat0Expected = { 8, 6 };
	const TArray<int32> Seat1Expected = { 7, 5 };
	const TArray<int32> RemainderExpected = { 4, 3, 2, 1 };
	TestTrue(TEXT("座位 0 手牌应为按座次轮转得到的 8、6"), SameOrder(Manager.GetHandCards(0), Seat0Expected));
	TestTrue(TEXT("座位 1 手牌应为按座次轮转得到的 7、5"), SameOrder(Manager.GetHandCards(1), Seat1Expected));
	TestTrue(TEXT("牌堆顶余牌应为 4、3、2、1"), SameOrder(Manager.GetDrawPile(), RemainderExpected));
	TestEqual(TEXT("余牌张数应为 4"), Manager.GetDrawPile().Num(), 4);
	TestTrue(TEXT("发牌后守恒应成立"), Manager.VerifyConservation(Error));

	const TArray<int32> Hand0BeforeShort = Manager.GetHandCards(0);
	const TArray<int32> Hand1BeforeShort = Manager.GetHandCards(1);
	const FHeroKillOpeningDealResult ShortDeal = Manager.DealOpeningHands(3, 79ULL);
	TestFalse(TEXT("余牌不够发满时开局发牌应整批拒绝"), ShortDeal.bSuccess);
	TestTrue(TEXT("拒绝原因应说明本步不回收"), ShortDeal.ErrorReason.Contains(TEXT("不回收")));
	TestTrue(TEXT("拒绝后座位 0 手牌不变"), SameOrder(Manager.GetHandCards(0), Hand0BeforeShort));
	TestTrue(TEXT("拒绝后座位 1 手牌不变"), SameOrder(Manager.GetHandCards(1), Hand1BeforeShort));
	TestTrue(TEXT("拒绝后牌堆余牌不变"), SameOrder(Manager.GetDrawPile(), RemainderExpected));
	TestEqual(TEXT("拒绝后弃牌堆仍为空"), Manager.GetDiscardPile().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS07DrawOrderTest,
	"HeroKill.S07.Draw.TopThreeOrderAndRemainder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 摸 3 张必须是牌顶三张且余量减 3。
 * 本夹具允许回收，但第二次请求时弃牌堆为空，重洗后仍不足，因此返回 Exhausted，而不是另一套不足码。
 */
bool FHeroKillS07DrawOrderTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS07TestInternal;

	FHeroKillCardZoneManager Manager;
	FString Error;
	FHeroKillBattleRng Rng(71ULL);
	TestTrue(TEXT("牌表应成功展开"), InitializeManager(Manager, Error));
	TestTrue(TEXT("本夹具允许弃牌回收"), Manager.AllowsDiscardRecycle());

	const FHeroKillDrawResult Drawn = Manager.DrawCards(0, 3, Rng, 71ULL);
	TestTrue(TEXT("摸 3 张应成功"), Drawn.bSuccess);
	TestEqual(TEXT("足额摸牌应为 Exact"), Drawn.Availability, EHeroKillDrawAvailability::Exact);
	const TArray<int32> TopThree = { 1, 2, 3 };
	TestTrue(TEXT("实得顺序应为牌顶 1、2、3"), SameOrder(Drawn.DrawnEntityIds, TopThree));
	TestTrue(TEXT("手牌顺序应与实得顺序一致"), SameOrder(Manager.GetHandCards(0), TopThree));
	TestEqual(TEXT("摸牌堆余量应从 8 精确减到 5"), Manager.GetDrawPile().Num(), 5);
	const TArray<int32> Remainder = { 4, 5, 6, 7, 8 };
	TestTrue(TEXT("余牌牌顶顺序应保持 4 到 8"), SameOrder(Manager.GetDrawPile(), Remainder));
	TestEqual(TEXT("座位 1 手牌不应被摸牌改动"), Manager.GetHandCards(1).Num(), 0);

	const FHeroKillDrawResult Short = Manager.DrawCards(0, 10, Rng, 72ULL);
	TestTrue(TEXT("弃牌堆为空时的不足请求应正常结束"), Short.bSuccess);
	TestEqual(TEXT("允许回收但无牌可重洗时应为 Exhausted"), Short.Availability, EHeroKillDrawAvailability::Exhausted);
	TestTrue(TEXT("部分实得应为当时剩余的 5 张"), SameOrder(Short.DrawnEntityIds, Remainder));
	TestEqual(TEXT("抽尽后摸牌堆余量应为 0"), Manager.GetDrawPile().Num(), 0);
	TestEqual(TEXT("空弃牌堆不应被回收出牌"), Manager.GetDiscardPile().Num(), 0);
	TestEqual(TEXT("没有弃牌可洗时不应推进洗牌流"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
	TestTrue(TEXT("抽尽后守恒应成立"), Manager.VerifyConservation(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS07RepeatDiscardTest,
	"HeroKill.S07.Discard.RepeatDiscardRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 指定手牌弃置后，再次弃置同一实体牌必须被拒，且弃牌堆不出现重号。
 */
bool FHeroKillS07RepeatDiscardTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS07TestInternal;

	FHeroKillCardZoneManager Manager;
	FString Error;
	TestTrue(TEXT("牌表应成功展开"), InitializeManager(Manager, Error));
	FHeroKillBattleRng Rng(73ULL);
	TestTrue(TEXT("先摸 2 张以便弃置"), Manager.DrawCards(0, 2, Rng, 73ULL).bSuccess);

	const FHeroKillDiscardResult First = Manager.DiscardCards(0, { 1 }, 74ULL);
	TestTrue(TEXT("首次弃置手牌 1 应成功"), First.bSuccess);
	const TArray<int32> AfterFirst = { 1 };
	TestTrue(TEXT("弃牌堆应只有实体牌 1"), SameOrder(Manager.GetDiscardPile(), AfterFirst));
	const TArray<int32> HandAfterFirst = { 2 };
	TestTrue(TEXT("手牌应只剩实体牌 2"), SameOrder(Manager.GetHandCards(0), HandAfterFirst));

	const TArray<int32> DiscardSnapshot = Manager.GetDiscardPile();
	const uint64 MoveSeqBeforeRepeat = Manager.GetLastMoveSeq();
	const FHeroKillDiscardResult Repeat = Manager.DiscardCards(0, { 1 }, 75ULL);
	TestFalse(TEXT("重复弃置同一实体牌应被拒绝"), Repeat.bSuccess);
	TestTrue(TEXT("拒绝原因应说明该牌已不在手牌"), Repeat.ErrorReason.Contains(TEXT("已不在手牌")));
	TestEqual(TEXT("重复弃置不得新增移牌记录"), Manager.GetLastMoveSeq(), MoveSeqBeforeRepeat);
	TestTrue(TEXT("拒绝后弃牌堆顺序不变"), SameOrder(Manager.GetDiscardPile(), DiscardSnapshot));
	TestTrue(TEXT("弃牌堆不得出现重号"), HasUniqueIds(Manager.GetDiscardPile()));
	TestEqual(TEXT("弃牌堆仍只有 1 张"), Manager.GetDiscardPile().Num(), 1);

	const FHeroKillDiscardResult Second = Manager.DiscardCards(0, { 2 }, 76ULL);
	TestTrue(TEXT("弃置仍在手牌的实体牌 2 应成功"), Second.bSuccess);
	const TArray<int32> AfterSecond = { 1, 2 };
	TestTrue(TEXT("弃牌堆应按弃置顺序追加且无重号"), SameOrder(Manager.GetDiscardPile(), AfterSecond));
	TestTrue(TEXT("两次弃置后弃牌堆 ID 仍然唯一"), HasUniqueIds(Manager.GetDiscardPile()));
	TestEqual(TEXT("手牌应已空"), Manager.GetHandCards(0).Num(), 0);
	TestTrue(TEXT("弃牌后守恒应成立"), Manager.VerifyConservation(Error));

	FHeroKillCardMoveBatchRequest EquipRequest;
	EquipRequest.ReasonTag = TEXT("Equip");
	EquipRequest.Items = {
		{ 7, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon) }
	};
	TestTrue(TEXT("装备区合法来源准备应成功"), Manager.MoveCards(EquipRequest).bSuccess);
	const FHeroKillDiscardResult EquipDiscard = Manager.DiscardCards(0, { 7 }, 77ULL);
	TestTrue(TEXT("从装备区弃置应成功"), EquipDiscard.bSuccess);
	TestEqual(TEXT("武器槽弃置后应为空"), Manager.GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), FHeroKillEntityCard::InvalidEntityCardId);
	const FHeroKillDiscardResult EquipRepeat = Manager.DiscardCards(0, { 7 }, 78ULL);
	TestFalse(TEXT("已弃置的装备牌再次弃置应被拒绝"), EquipRepeat.bSuccess);
	TestTrue(TEXT("装备牌重复弃置后弃牌堆仍无重号"), HasUniqueIds(Manager.GetDiscardPile()));
	return true;
}
