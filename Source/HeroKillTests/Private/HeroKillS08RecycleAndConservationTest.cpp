// 版权与工程归属：HeroKill
// 职责：实现 Step 08 无头用例 HeroKill.S08.*，核验跨末尾补摸顺序、五区隔离、禁回收与双空返回码，
//       以及固定种子 10 万次移牌守恒和热路径 UObject 增量为 0。
// 依赖：HeroKillCore 区域管理器与洗牌流；仅测试模块读取 GUObjectArray。
// 生命周期边界：Editor / UnrealEditor-Cmd 运行期执行，循环内不创建 UObject。

#include "CoreMinimal.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Misc/AutomationTest.h"
#include "Probability/HeroKillBattleRng.h"
#include "UObject/UObjectArray.h"

namespace HeroKillS08TestInternal
{
	/** 压测次数。必须是 10 万，不能用更小的次数代替。 */
	constexpr int32 StressIterations = 100000;

	FHeroKillDeckDefinition BuildDeck(int32 CardCount, bool bAllowRecycle)
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S08_TEST");
		Deck.Name = TEXT("Step08测试牌表");
		Deck.Version = TEXT("0.1.0-test");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = bAllowRecycle;
		Deck.ExpectedTotalCount = CardCount;

		FHeroKillDeckEntry Entry;
		Entry.CardId = TEXT("CARD_DEMO_STRIKE");
		Entry.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
		Entry.Count = CardCount;
		Deck.Entries.Add(MoveTemp(Entry));
		return Deck;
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

	/** 与 ShuffleDrawPile 相同的末尾向前 Fisher-Yates，用来推演弃牌堆重洗后的牌序。 */
	TArray<int32> ShuffleCopy(const TArray<int32>& Source, FHeroKillBattleRng& Rng)
	{
		TArray<int32> Order = Source;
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
		return Order;
	}

	bool MoveOne(
		FHeroKillCardZoneManager& Manager,
		int32 EntityCardId,
		const FHeroKillCardLocation& ToLocation,
		uint64 BatchEventId)
	{
		const FHeroKillEntityCard* Card = Manager.FindEntityCard(EntityCardId);
		if (Card == nullptr)
		{
			return false;
		}
		FHeroKillCardMoveBatchRequest Request;
		Request.BatchEventId = BatchEventId;
		Request.ReasonTag = TEXT("Setup");
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = EntityCardId;
		Item.FromLocation = Card->Location;
		Item.ToLocation = ToLocation;
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Request.Items.Add(Item);
		return Manager.MoveCards(Request).bSuccess;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS08CrossEndOrderTest,
	"HeroKill.S08.Recycle.CrossEndOrderAndFiveZoneIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 先抽尽原牌顶，再只重洗弃牌堆补摸。手牌、结算、装备、判定、移出五区的原有牌不得进入回收。
 */
bool FHeroKillS08CrossEndOrderTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS08TestInternal;

	FHeroKillCardZoneManager Manager;
	FString Error;
	TestTrue(TEXT("允许回收的牌表应展开"), Manager.InitializeFromDeck(BuildDeck(10, true), 2, Error));
	TestTrue(TEXT("回收开关应为开启"), Manager.AllowsDiscardRecycle());

	TestTrue(TEXT("3、4、5 进入弃牌堆"), MoveOne(Manager, 3, FHeroKillCardLocation::MakeDiscardPile(), 1ULL)
		&& MoveOne(Manager, 4, FHeroKillCardLocation::MakeDiscardPile(), 2ULL)
		&& MoveOne(Manager, 5, FHeroKillCardLocation::MakeDiscardPile(), 3ULL));
	TestTrue(TEXT("6 进入座位 1 手牌"), MoveOne(Manager, 6, FHeroKillCardLocation::MakeHand(1), 4ULL));
	TestTrue(TEXT("7 进入结算区"), MoveOne(Manager, 7, FHeroKillCardLocation::MakeSettlement(900ULL), 5ULL));
	TestTrue(TEXT("8 进入装备区"), MoveOne(Manager, 8, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), 6ULL));
	TestTrue(TEXT("9 进入判定区"), MoveOne(Manager, 9, FHeroKillCardLocation::MakeJudgment(1), 7ULL));
	TestTrue(TEXT("10 进入移出区"), MoveOne(Manager, 10, FHeroKillCardLocation::MakeRemoved(), 8ULL));

	const TArray<int32> DrawBefore = Manager.GetDrawPile();
	const TArray<int32> DiscardBefore = Manager.GetDiscardPile();
	const TArray<int32> ExpectedDraw = { 1, 2 };
	const TArray<int32> ExpectedDiscard = { 3, 4, 5 };
	TestTrue(TEXT("回收前牌顶应为 1、2"), SameOrder(DrawBefore, ExpectedDraw));
	TestTrue(TEXT("弃牌堆顺序应为 3、4、5"), SameOrder(DiscardBefore, ExpectedDiscard));

	const TArray<int32> Hand1Before = Manager.GetHandCards(1);
	const TArray<int32> SettlementBefore = Manager.GetSettlementPile();
	const int32 WeaponBefore = Manager.GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon);
	const TArray<int32> JudgmentBefore = Manager.GetJudgmentCards(1);
	const TArray<int32> RemovedBefore = Manager.GetRemovedPile();

	FHeroKillBattleRng Rng(20261213ULL);
	FHeroKillBattleRng Oracle(20261213ULL);
	const TArray<int32> ShuffledDiscard = ShuffleCopy(DiscardBefore, Oracle);
	const FHeroKillDrawResult Drawn = Manager.DrawCards(0, 4, Rng, 80ULL);

	TestTrue(TEXT("跨末尾补摸应成功"), Drawn.bSuccess);
	TestEqual(TEXT("四张全部到手应为 Exact"), Drawn.Availability, EHeroKillDrawAvailability::Exact);
	TestEqual(TEXT("实得应为 4 张"), Drawn.DrawnEntityIds.Num(), 4);
	TestEqual(TEXT("第一张仍是原牌顶 1"), Drawn.DrawnEntityIds[0], 1);
	TestEqual(TEXT("第二张仍是原牌顶 2"), Drawn.DrawnEntityIds[1], 2);
	TestEqual(TEXT("第三张应是重洗后的新牌顶"), Drawn.DrawnEntityIds[2], ShuffledDiscard[0]);
	TestEqual(TEXT("第四张应是重洗后的第二张"), Drawn.DrawnEntityIds[3], ShuffledDiscard[1]);
	TestEqual(TEXT("洗牌流消费应与独立推演一致"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), Oracle.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle));
	TestEqual(TEXT("技能流不应被回收推进"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);
	TestEqual(TEXT("电脑决策流不应被回收推进"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::AI), 0ULL);

	const TArray<int32> Remainder = { ShuffledDiscard[2] };
	TestTrue(TEXT("补摸后摸牌堆只剩重洗序列的最后一张"), SameOrder(Manager.GetDrawPile(), Remainder));
	TestEqual(TEXT("弃牌堆应已全部转出"), Manager.GetDiscardPile().Num(), 0);
	TestTrue(TEXT("座位 1 手牌不参与回收"), SameOrder(Manager.GetHandCards(1), Hand1Before));
	TestTrue(TEXT("结算区底牌不参与回收"), SameOrder(Manager.GetSettlementPile(), SettlementBefore));
	TestEqual(TEXT("装备区不参与回收"), Manager.GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), WeaponBefore);
	TestTrue(TEXT("判定区不参与回收"), SameOrder(Manager.GetJudgmentCards(1), JudgmentBefore));
	TestTrue(TEXT("移出区不参与回收"), SameOrder(Manager.GetRemovedPile(), RemovedBefore));
	TestTrue(TEXT("补摸后守恒应成立"), Manager.VerifyConservation(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS08ShortageCodeTest,
	"HeroKill.S08.Recycle.DisabledAndExhaustedCodes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 禁回收时返回实得与 RecycleDisabled。允许回收但重洗后仍不足，以及双堆皆空，都返回 Exhausted 并结束。
 */
bool FHeroKillS08ShortageCodeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS08TestInternal;

	{
		FHeroKillCardZoneManager Manager;
		FString Error;
		FHeroKillBattleRng Rng(11ULL);
		TestTrue(TEXT("禁回收牌表应展开"), Manager.InitializeFromDeck(BuildDeck(6, false), 2, Error));
		TestFalse(TEXT("回收开关应为关闭"), Manager.AllowsDiscardRecycle());
		TestTrue(TEXT("3、4 进入弃牌堆"), MoveOne(Manager, 3, FHeroKillCardLocation::MakeDiscardPile(), 1ULL)
			&& MoveOne(Manager, 4, FHeroKillCardLocation::MakeDiscardPile(), 2ULL));
		TestTrue(TEXT("5、6 移出摸牌堆，使牌顶只剩 1、2"), MoveOne(Manager, 5, FHeroKillCardLocation::MakeRemoved(), 3ULL)
			&& MoveOne(Manager, 6, FHeroKillCardLocation::MakeRemoved(), 4ULL));
		const TArray<int32> DiscardBefore = Manager.GetDiscardPile();
		const uint64 ShuffleBefore = Rng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		const FHeroKillDrawResult Drawn = Manager.DrawCards(0, 4, Rng, 81ULL);
		const TArray<int32> Expected = { 1, 2 };
		TestTrue(TEXT("禁回收的不足请求应成功结束"), Drawn.bSuccess);
		TestEqual(TEXT("禁回收应返回 RecycleDisabled"), Drawn.Availability, EHeroKillDrawAvailability::RecycleDisabled);
		TestTrue(TEXT("实得应只有原牌顶 1、2"), SameOrder(Drawn.DrawnEntityIds, Expected));
		TestTrue(TEXT("弃牌堆在禁回收时保持原样"), SameOrder(Manager.GetDiscardPile(), DiscardBefore));
		TestEqual(TEXT("禁回收不应推进洗牌流"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);
	}

	{
		FHeroKillCardZoneManager Manager;
		FString Error;
		FHeroKillBattleRng Rng(12ULL);
		TestTrue(TEXT("双空用例牌表应展开"), Manager.InitializeFromDeck(BuildDeck(4, true), 2, Error));
		TestTrue(TEXT("四张都移出后双堆为空"), MoveOne(Manager, 1, FHeroKillCardLocation::MakeRemoved(), 1ULL)
			&& MoveOne(Manager, 2, FHeroKillCardLocation::MakeRemoved(), 2ULL)
			&& MoveOne(Manager, 3, FHeroKillCardLocation::MakeRemoved(), 3ULL)
			&& MoveOne(Manager, 4, FHeroKillCardLocation::MakeRemoved(), 4ULL));
		TestEqual(TEXT("摸牌堆应为空"), Manager.GetDrawPile().Num(), 0);
		TestEqual(TEXT("弃牌堆应为空"), Manager.GetDiscardPile().Num(), 0);
		const FHeroKillDrawResult Drawn = Manager.DrawCards(0, 3, Rng, 82ULL);
		TestTrue(TEXT("双空摸牌应正常结束"), Drawn.bSuccess);
		TestEqual(TEXT("双空应返回 Exhausted"), Drawn.Availability, EHeroKillDrawAvailability::Exhausted);
		TestEqual(TEXT("双空实得应为 0 张"), Drawn.DrawnEntityIds.Num(), 0);
		TestEqual(TEXT("移出区张数不变"), Manager.GetRemovedPile().Num(), 4);
		TestEqual(TEXT("双空不应推进洗牌流"), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
	}

	{
		FHeroKillCardZoneManager Manager;
		FString Error;
		FHeroKillBattleRng Rng(13ULL);
		TestTrue(TEXT("回收后仍不足的牌表应展开"), Manager.InitializeFromDeck(BuildDeck(4, true), 2, Error));
		TestTrue(TEXT("2 进入弃牌堆"), MoveOne(Manager, 2, FHeroKillCardLocation::MakeDiscardPile(), 1ULL));
		TestTrue(TEXT("3、4 进入移出区"), MoveOne(Manager, 3, FHeroKillCardLocation::MakeRemoved(), 2ULL)
			&& MoveOne(Manager, 4, FHeroKillCardLocation::MakeRemoved(), 3ULL));
		const FHeroKillDrawResult Drawn = Manager.DrawCards(0, 5, Rng, 83ULL);
		TestTrue(TEXT("回收后仍不足应正常结束"), Drawn.bSuccess);
		TestEqual(TEXT("回收后仍不足应返回 Exhausted"), Drawn.Availability, EHeroKillDrawAvailability::Exhausted);
		TestEqual(TEXT("实得只能是摸牌堆与弃牌堆里的 2 张"), Drawn.DrawnEntityIds.Num(), 2);
		TestEqual(TEXT("第一张仍是原牌顶 1"), Drawn.DrawnEntityIds[0], 1);
		TestEqual(TEXT("第二张应是回收来的 2"), Drawn.DrawnEntityIds[1], 2);
		TestEqual(TEXT("弃牌堆应已转空"), Manager.GetDiscardPile().Num(), 0);
		TestEqual(TEXT("移出区仍是 2 张"), Manager.GetRemovedPile().Num(), 2);
		TestTrue(TEXT("回收后仍不足时守恒应成立"), Manager.VerifyConservation(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS08StressConservationTest,
	"HeroKill.S08.Conservation.HundredThousandZeroUObject",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 固定种子混合执行 10 万次摸牌、出牌、装卸、弃牌和跨末尾回收。实体牌基数不变，热路径不新增 UObject。
 */
bool FHeroKillS08StressConservationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS08TestInternal;

	FHeroKillCardZoneManager Manager;
	FString Error;
	FHeroKillBattleRng Rng(20261213ULL);
	TestTrue(TEXT("压测牌表应展开"), Manager.InitializeFromDeck(BuildDeck(8, true), 2, Error));
	const int32 TotalCards = Manager.GetTotalEntityCardCount();
	const int32 LiveBefore = GUObjectArray.GetObjectArrayNumMinusAvailable();
	const int32 SlotsBefore = GUObjectArray.GetObjectArrayNum();

	int32 RecycleHits = 0;
	int32 SettlementMoves = 0;
	int32 EquipMoves = 0;
	int32 JudgmentMoves = 0;
	int32 RemovedMoves = 0;
	int32 DiscardMoves = 0;

	for (int32 Step = 0; Step < StressIterations; ++Step)
	{
		const int32 Phase = Step % 8;
		const uint64 EventId = static_cast<uint64>(Step) + 1ULL;
		if (Phase == 0 || Phase == 1)
		{
			const int32 Seat = Phase == 0 ? 0 : 1;
			const int32 BeforeDraw = Manager.GetDrawPile().Num();
			const FHeroKillDrawResult Drawn = Manager.DrawCards(Seat, Phase == 0 ? 1 : 2, Rng, EventId);
			if (!Drawn.bSuccess)
			{
				AddError(FString::Printf(TEXT("第 %d 次摸牌失败：%s"), Step, *Drawn.ErrorReason));
				return false;
			}
			if (Drawn.DrawnEntityIds.Num() > BeforeDraw)
			{
				++RecycleHits;
			}
		}
		else if (Phase == 2 && Manager.GetHandCards(0).Num() > 0)
		{
			if (MoveOne(Manager, Manager.GetHandCards(0)[0], FHeroKillCardLocation::MakeSettlement(EventId), EventId))
			{
				++SettlementMoves;
			}
		}
		else if (Phase == 3 && Manager.GetSettlementPile().Num() > 0)
		{
			if (MoveOne(Manager, Manager.GetSettlementPile()[0], FHeroKillCardLocation::MakeDiscardPile(), EventId))
			{
				++DiscardMoves;
			}
		}
		else if (Phase == 4 && Manager.GetHandCards(1).Num() > 0
			&& Manager.GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::Weapon) == FHeroKillEntityCard::InvalidEntityCardId)
		{
			if (MoveOne(Manager, Manager.GetHandCards(1)[0], FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), EventId))
			{
				++EquipMoves;
			}
		}
		else if (Phase == 5 && Manager.GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::Weapon) != FHeroKillEntityCard::InvalidEntityCardId)
		{
			const int32 WeaponId = Manager.GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::Weapon);
			if (MoveOne(Manager, WeaponId, FHeroKillCardLocation::MakeJudgment(1), EventId))
			{
				++JudgmentMoves;
			}
		}
		else if (Phase == 6 && Manager.GetJudgmentCards(1).Num() > 0)
		{
			if (MoveOne(Manager, Manager.GetJudgmentCards(1)[0], FHeroKillCardLocation::MakeRemoved(), EventId))
			{
				++RemovedMoves;
			}
		}
		else if (Phase == 7 && Manager.GetRemovedPile().Num() > 0)
		{
			if (MoveOne(Manager, Manager.GetRemovedPile()[0], FHeroKillCardLocation::MakeDiscardPile(), EventId))
			{
				++DiscardMoves;
			}
		}

		if (!Manager.VerifyConservation(Error) || Manager.GetTotalEntityCardCount() != TotalCards)
		{
			AddError(FString::Printf(TEXT("第 %d 次后守恒失败：%s"), Step, *Error));
			return false;
		}

		if ((Step % 10000) == 9999)
		{
			TestEqual(TEXT("压测途中已占用 UObject 数应保持起点"), GUObjectArray.GetObjectArrayNumMinusAvailable(), LiveBefore);
			TestEqual(TEXT("压测途中 UObject 数组槽位应保持起点"), GUObjectArray.GetObjectArrayNum(), SlotsBefore);
		}
	}

	TestEqual(TEXT("10 万次后实体牌总数不变"), Manager.GetTotalEntityCardCount(), TotalCards);
	TestTrue(TEXT("10 万次后守恒应成立"), Manager.VerifyConservation(Error));
	TestTrue(TEXT("压测中应出现跨末尾回收"), RecycleHits > 0);
	TestTrue(TEXT("压测中应出牌进入结算区"), SettlementMoves > 0);
	TestTrue(TEXT("压测中应装入装备区"), EquipMoves > 0);
	TestTrue(TEXT("压测中应进入判定区"), JudgmentMoves > 0);
	TestTrue(TEXT("压测中应进入移出区"), RemovedMoves > 0);
	TestTrue(TEXT("压测中应弃牌"), DiscardMoves > 0);
	TestEqual(TEXT("热路径已占用 UObject 增量应为 0"), GUObjectArray.GetObjectArrayNumMinusAvailable(), LiveBefore);
	TestEqual(TEXT("热路径 UObject 数组槽位增量应为 0"), GUObjectArray.GetObjectArrayNum(), SlotsBefore);
	return true;
}
