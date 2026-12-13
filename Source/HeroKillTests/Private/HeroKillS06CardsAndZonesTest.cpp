// 版权与工程归属：HeroKill
// 职责：实现 Step 06 无头自动化回归用例 HeroKill.S06.*，核验实体牌唯一递增实例 ID、七大区域隔离、
//       虚拟牌 0/1/2+ 底牌（同花色/同色异花/红黑混色）派生规则，以及唯一移牌入口的整批原子拒绝保护。
// 依赖：HeroKillCore（HeroKillRuntimeCards、HeroKillCardZoneManager）与 UE Core AutomationTest 框架。
// 生命周期边界：仅在 Editor / UnrealEditor-Cmd 无头测试运行期注册与执行，纯内存零文件副作用。

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS06TestInternal
{
	/**
	 * 构造包含同名同花色同点数副本与四花色组合的测试牌表（共 8 张实体牌）。
	 * 展开顺序：
	 *   1: CARD_DEMO_STRIKE (Spade, 7)
	 *   2: CARD_DEMO_STRIKE (Spade, 7)  // 与 1 同名同花色同点数，验证实例 ID 唯一
	 *   3: CARD_DEMO_STRIKE (Spade, 9)  // 与 1/2 同花色异点数
	 *   4: CARD_DEMO_DODGE  (Heart, 7)  // 红色红桃
	 *   5: CARD_DEMO_DODGE  (Diamond, 2)// 红色方块（与 4 同色异花）
	 *   6: CARD_DEMO_DRAW   (Club, 5)   // 黑色梅花
	 *   7: CARD_DEMO_WEAPON (Spade, 1)  // 装备牌 1
	 *   8: CARD_DEMO_WEAPON (Diamond, 12)// 装备牌 2
	 */
	FHeroKillDeckDefinition BuildSampleDeck()
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S06_TEST");
		Deck.Name = TEXT("Step06测试牌表");
		Deck.Version = TEXT("0.1.0-test");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		Deck.ExpectedTotalCount = 8;

		auto AddEntry = [&Deck](const TCHAR* CardId, EHeroKillCardSuit Suit, int32 RankNum, int32 Count)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = Suit;
			FHeroKillCardRank::TryCreatePhysical(RankNum, E.Rank);
			E.Count = Count;
			Deck.Entries.Add(MoveTemp(E));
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS06EntityAndZoneIsolationTest,
	"HeroKill.S06.EntityInstantiation.UniqueIdsAndSeatIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验牌表展开实体牌唯一严格递增 ID、七大区域全覆盖流转、座位 A 手牌增减不影响座位 B 手牌与牌序，以及装备同槽原子替换。
 */
bool FHeroKillS06EntityAndZoneIsolationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS06TestInternal;

	const FHeroKillDeckDefinition Deck = BuildSampleDeck();
	FHeroKillCardZoneManager Manager;
	FString Error;

	TestTrue(TEXT("合法牌表应成功初始化七大区域管理器"), Manager.InitializeFromDeck(Deck, 2, Error));
	TestEqual(TEXT("总实体牌数应为 8"), Manager.GetTotalEntityCardCount(), 8);
	TestEqual(TEXT("初始摸牌堆应含全部 8 张牌"), Manager.GetDrawPile().Num(), 8);
	TestTrue(TEXT("初始化后全局守恒应成立"), Manager.VerifyConservation(Error));

	// 1. 验证同名同花色同点数两张牌拥有不同且严格递增的实体实例 ID
	const FHeroKillEntityCard* Card1 = Manager.FindEntityCard(1);
	const FHeroKillEntityCard* Card2 = Manager.FindEntityCard(2);
	if (TestNotNull(TEXT("应存在实体牌 1"), Card1) && TestNotNull(TEXT("应存在实体牌 2"), Card2))
	{
		TestNotEqual(TEXT("同名同花色同点数两张牌的 EntityCardId 必须不同"), Card1->EntityCardId, Card2->EntityCardId);
		TestEqual(TEXT("实体牌 1 与 2 定义 ID 相同"), Card1->CardId, Card2->CardId);
		TestEqual(TEXT("实体牌 1 与 2 花色相同"), Card1->Suit, Card2->Suit);
		TestTrue(TEXT("实体牌 1 与 2 点数相同"), FHeroKillCardRank::HasEqualNumericRank(Card1->Rank, Card2->Rank));
		TestEqual(TEXT("实体牌 1 初始区内顺序应为 0"), Card1->ZoneOrderIndex, 0);
		TestEqual(TEXT("实体牌 2 初始区内顺序应为 1"), Card2->ZoneOrderIndex, 1);
	}

	// 验证非法初始化不会破坏已有管理器状态
	FHeroKillDeckDefinition InvalidDeck;
	TestFalse(TEXT("非法牌表初始化应失败"), Manager.InitializeFromDeck(InvalidDeck, 2, Error));
	TestEqual(TEXT("失败初始化不得破坏已有总牌数"), Manager.GetTotalEntityCardCount(), 8);

	// 2. 通过唯一移牌入口向座位 0 发牌 [1, 2]、向座位 1 发牌 [3, 4, 5]
	{
		FHeroKillCardMoveBatchRequest DealReq;
		DealReq.BatchEventId = 10ULL;
		DealReq.ReasonTag = TEXT("Deal");
		DealReq.Items = {
			{ 1, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(0) },
			{ 2, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(0) },
			{ 3, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(1) },
			{ 4, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(1) },
			{ 5, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(1) }
		};
		const FHeroKillCardMoveResult DealRes = Manager.MoveCards(DealReq);
		TestTrue(TEXT("发牌批次应成功"), DealRes.bSuccess);
		TestEqual(TEXT("发牌应产出 5 条结构化移牌记录"), DealRes.Records.Num(), 5);
		TestEqual(TEXT("座位 0 手牌应为 2 张"), Manager.GetHandCards(0).Num(), 2);
		TestEqual(TEXT("座位 1 手牌应为 3 张"), Manager.GetHandCards(1).Num(), 3);
		TestTrue(TEXT("发牌后全局守恒应成立"), Manager.VerifyConservation(Error));
	}

	// 记录座位 1 手牌快照，随后对座位 0 手牌做增减（出牌入结算区、摸牌入座位 0 手牌、弃置）
	const TArray<int32> Seat1HandSnapshot = Manager.GetHandCards(1);
	{
		// 座位 0 打出实体牌 1 进入绑定 EventId=101 的结算区，同时摸取实体牌 6 进入座位 0 手牌
		FHeroKillCardMoveBatchRequest Seat0Op;
		Seat0Op.BatchEventId = 101ULL;
		Seat0Op.ReasonTag = TEXT("Seat0PlayAndDraw");
		Seat0Op.Items = {
			{ 1, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeSettlement(101ULL) },
			{ 6, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(0) }
		};
		const FHeroKillCardMoveResult OpRes = Manager.MoveCards(Seat0Op);
		TestTrue(TEXT("座位 0 手牌增减应成功"), OpRes.bSuccess);
		TestEqual(TEXT("座位 0 手牌顺序应为 [2, 6]"), Manager.GetHandCards(0), TArray<int32>({ 2, 6 }));
		TestEqual(TEXT("实体牌 2 在座位 0 手牌下标应重排为 0"), Manager.FindEntityCard(2)->ZoneOrderIndex, 0);
		TestEqual(TEXT("实体牌 6 在座位 0 手牌下标应为 1"), Manager.FindEntityCard(6)->ZoneOrderIndex, 1);

		// 核验座位 1 手牌与牌序零受影响
		TestEqual(TEXT("座位 0 手牌增减绝不得影响座位 1 手牌与牌序"), Manager.GetHandCards(1), Seat1HandSnapshot);
		for (int32 Idx = 0; Idx < Seat1HandSnapshot.Num(); ++Idx)
		{
			TestEqual(TEXT("座位 1 每张手牌的区内顺序索引必须保持原值"), Manager.FindEntityCard(Seat1HandSnapshot[Idx])->ZoneOrderIndex, Idx);
		}
		TestEqual(TEXT("结算区按 EventId=101 查询应精确返回 [1]"), Manager.GetSettlementCardsByEvent(101ULL), TArray<int32>({ 1 }));
		TestTrue(TEXT("操作后全局守恒应成立"), Manager.VerifyConservation(Error));
	}

	// 3. 覆盖其余区域：装备区（武器槽）、判定区、弃牌堆、移出游戏区，并验证同批次装备原子替换
	{
		FHeroKillCardMoveBatchRequest ZonesReq;
		ZonesReq.BatchEventId = 102ULL;
		ZonesReq.ReasonTag = TEXT("CoverAllZones");
		ZonesReq.Items = {
			{ 7, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon) },
			{ 2, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeJudgment(1) },
			{ 1, FHeroKillCardLocation::MakeSettlement(101ULL), FHeroKillCardLocation::MakeDiscardPile() },
			{ 6, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeRemoved() }
		};
		const FHeroKillCardMoveResult ZonesRes = Manager.MoveCards(ZonesReq);
		TestTrue(TEXT("七大区域流转应全部成功"), ZonesRes.bSuccess);
		TestEqual(TEXT("座位 0 武器槽应为实体牌 7"), Manager.GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), 7);
		TestEqual(TEXT("座位 1 判定区应为 [2]"), Manager.GetJudgmentCards(1), TArray<int32>({ 2 }));
		TestEqual(TEXT("弃牌堆应为 [1]"), Manager.GetDiscardPile(), TArray<int32>({ 1 }));
		TestEqual(TEXT("移出游戏区应为 [6]"), Manager.GetRemovedPile(), TArray<int32>({ 6 }));
		TestTrue(TEXT("全区域流转后守恒应成立"), Manager.VerifyConservation(Error));
	}

	// 同批次装备原子替换：旧武器 7 入弃牌堆，同时新武器 8 装入座位 0 武器槽；并验证 Front 插入至弃牌堆顶部
	{
		FHeroKillCardMoveBatchRequest ReplaceEquipReq;
		ReplaceEquipReq.BatchEventId = 103ULL;
		ReplaceEquipReq.ReasonTag = TEXT("ReplaceWeapon");
		ReplaceEquipReq.Items = {
			{ 7, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), FHeroKillCardLocation::MakeDiscardPile(), EHeroKillZoneInsertPosition::Front },
			{ 8, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), EHeroKillZoneInsertPosition::Back }
		};
		const FHeroKillCardMoveResult ReplaceRes = Manager.MoveCards(ReplaceEquipReq);
		TestTrue(TEXT("同批次卸旧装新应原子成功"), ReplaceRes.bSuccess);
		TestEqual(TEXT("座位 0 武器槽应替换为实体牌 8"), Manager.GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), 8);
		TestEqual(TEXT("Front 插入后弃牌堆应为 [7, 1]"), Manager.GetDiscardPile(), TArray<int32>({ 7, 1 }));
		TestEqual(TEXT("Front 插入后实体牌 7 下标应为 0"), Manager.FindEntityCard(7)->ZoneOrderIndex, 0);
		TestEqual(TEXT("Front 插入后实体牌 1 下标应后移为 1"), Manager.FindEntityCard(1)->ZoneOrderIndex, 1);
		TestTrue(TEXT("装备替换后全局守恒应成立"), Manager.VerifyConservation(Error));
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS06VirtualCardDerivationTest,
	"HeroKill.S06.VirtualCard.ZeroOneMultiBackingDerivation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验虚拟牌 0 / 1 / 2+（同花色 / 同色异花 / 红黑混色）底牌派生规则、不计入实体牌总数，以及非法底牌输入拦截。
 */
bool FHeroKillS06VirtualCardDerivationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS06TestInternal;

	FHeroKillCardZoneManager Manager;
	FString Error;
	TestTrue(TEXT("初始化测试牌表应成功"), Manager.InitializeFromDeck(BuildSampleDeck(), 2, Error));
	const int32 TotalBefore = Manager.GetTotalEntityCardCount();
	const TMap<int32, FHeroKillEntityCard>& Registry = Manager.GetAllEntityCards();

	// 1. 0 底牌：无花色、无色、无点数，不产生实体移牌
	{
		FHeroKillVirtualCard VCard;
		TestTrue(
			TEXT("0 底牌虚拟牌应构造成功"),
			FHeroKillVirtualCard::TryCreate(TEXT("CARD_DEMO_STRIKE"), TEXT("SKILL_ZERO_VIRTUAL"), 201ULL, {}, Registry, VCard, Error));
		TestEqual(TEXT("0 底牌派生花色应为 None"), VCard.GetDerivedSuit(), EHeroKillCardSuit::None);
		TestEqual(TEXT("0 底牌派生颜色应为 None"), VCard.GetDerivedColor(), EHeroKillCardColor::None);
		TestTrue(TEXT("0 底牌派生点数应为无点数"), VCard.GetDerivedRank().IsNoRank());
		TestFalse(TEXT("0 底牌无点数绝不等于数字 0"), VCard.GetDerivedRank().EqualsPhysicalRank(0));
		TestFalse(TEXT("0 底牌不应产生实体移牌"), VCard.RequiresPhysicalMove());
	}

	// 2. 1 底牌：实体牌 4（Heart, 7）→ 完全继承花色/颜色/点数
	{
		FHeroKillVirtualCard VCard;
		TestTrue(
			TEXT("1 底牌虚拟牌应构造成功"),
			FHeroKillVirtualCard::TryCreate(TEXT("CARD_DEMO_STRIKE"), TEXT("SKILL_CONVERT_ONE"), 202ULL, { 4 }, Registry, VCard, Error));
		TestEqual(TEXT("1 底牌应继承花色 Heart"), VCard.GetDerivedSuit(), EHeroKillCardSuit::Heart);
		TestEqual(TEXT("1 底牌应继承颜色 Red"), VCard.GetDerivedColor(), EHeroKillCardColor::Red);
		TestTrue(TEXT("1 底牌应继承点数 7"), VCard.GetDerivedRank().EqualsPhysicalRank(7));
		TestTrue(TEXT("1 底牌应标记需要实体移牌"), VCard.RequiresPhysicalMove());
	}

	// 3. 2+ 底牌（全同花色）：实体牌 1（Spade, 7）+ 实体牌 3（Spade, 9）→ 继承 Spade、Black，一律无点数
	{
		FHeroKillVirtualCard VCard;
		TestTrue(
			TEXT("2+ 同花色底牌虚拟牌应构造成功"),
			FHeroKillVirtualCard::TryCreate(TEXT("CARD_DEMO_STRIKE"), TEXT("SKILL_CONVERT_MULTI"), 203ULL, { 1, 3 }, Registry, VCard, Error));
		TestEqual(TEXT("同花色多底牌应继承花色 Spade"), VCard.GetDerivedSuit(), EHeroKillCardSuit::Spade);
		TestEqual(TEXT("同花色多底牌应继承颜色 Black"), VCard.GetDerivedColor(), EHeroKillCardColor::Black);
		TestTrue(TEXT("多底牌一律无点数"), VCard.GetDerivedRank().IsNoRank());
	}

	// 4. 2+ 底牌（同色异花）：实体牌 4（Heart, 7）+ 实体牌 5（Diamond, 2）→ 无花色、继承 Red、无点数
	{
		FHeroKillVirtualCard VCard;
		TestTrue(
			TEXT("2+ 同色异花底牌虚拟牌应构造成功"),
			FHeroKillVirtualCard::TryCreate(TEXT("CARD_DEMO_STRIKE"), TEXT("SKILL_CONVERT_MULTI"), 204ULL, { 4, 5 }, Registry, VCard, Error));
		TestEqual(TEXT("同色异花多底牌应为无花色 None"), VCard.GetDerivedSuit(), EHeroKillCardSuit::None);
		TestEqual(TEXT("同色异花多底牌应继承颜色 Red"), VCard.GetDerivedColor(), EHeroKillCardColor::Red);
		TestTrue(TEXT("同色异花多底牌一律无点数"), VCard.GetDerivedRank().IsNoRank());
	}

	// 5. 2+ 底牌（红黑混色）：实体牌 1（Spade, 7）+ 实体牌 4（Heart, 7）→ 无花色、无色、无点数
	{
		FHeroKillVirtualCard VCard;
		TestTrue(
			TEXT("2+ 红黑混色底牌虚拟牌应构造成功"),
			FHeroKillVirtualCard::TryCreate(TEXT("CARD_DEMO_STRIKE"), TEXT("SKILL_CONVERT_MULTI"), 205ULL, { 1, 4 }, Registry, VCard, Error));
		TestEqual(TEXT("红黑混色多底牌应为无花色 None"), VCard.GetDerivedSuit(), EHeroKillCardSuit::None);
		TestEqual(TEXT("红黑混色多底牌应为无色 None"), VCard.GetDerivedColor(), EHeroKillCardColor::None);
		TestTrue(TEXT("红黑混色多底牌一律无点数"), VCard.GetDerivedRank().IsNoRank());
	}

	// 6. 虚拟牌不计入局内实体牌总数
	TestEqual(TEXT("构造虚拟牌绝不得改变局内实体牌总数"), Manager.GetTotalEntityCardCount(), TotalBefore);

	// 7. 负例拦截：重复底牌、不存在底牌、空字段、EventId=0
	{
		FHeroKillVirtualCard Bad;
		TestFalse(TEXT("重复底牌 ID 必须拒绝"), FHeroKillVirtualCard::TryCreate(TEXT("CARD_DEMO_STRIKE"), TEXT("S"), 206ULL, { 1, 1 }, Registry, Bad, Error));
		TestFalse(TEXT("不存在的底牌 ID 必须拒绝"), FHeroKillVirtualCard::TryCreate(TEXT("CARD_DEMO_STRIKE"), TEXT("S"), 207ULL, { 999 }, Registry, Bad, Error));
		TestFalse(TEXT("空 TreatedAsCardId 必须拒绝"), FHeroKillVirtualCard::TryCreate(TEXT(""), TEXT("S"), 208ULL, {}, Registry, Bad, Error));
		TestFalse(TEXT("空 SourceSkillId 必须拒绝"), FHeroKillVirtualCard::TryCreate(TEXT("CARD_DEMO_STRIKE"), TEXT(""), 209ULL, {}, Registry, Bad, Error));
		TestFalse(TEXT("EventId=0 必须拒绝"), FHeroKillVirtualCard::TryCreate(TEXT("CARD_DEMO_STRIKE"), TEXT("S"), 0ULL, {}, Registry, Bad, Error));
	}

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS06AtomicMoveRejectionTest,
	"HeroKill.S06.SingleMoveEntry.AtomicBatchRejection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 构造各类含非法条目的混合移牌批次（首项合法、次项非法），验证唯一移牌入口整批原子拒绝且局面零变更。
 */
bool FHeroKillS06AtomicMoveRejectionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS06TestInternal;

	FHeroKillCardZoneManager Manager;
	FString Error;
	TestTrue(TEXT("初始化测试牌表应成功"), Manager.InitializeFromDeck(BuildSampleDeck(), 2, Error));

	// 先布置一份确定局面：座位 0 手牌 [1, 2]，座位 1 手牌 [3]，座位 0 武器槽 [7]
	{
		FHeroKillCardMoveBatchRequest SetupReq;
		SetupReq.BatchEventId = 1ULL;
		SetupReq.ReasonTag = TEXT("Setup");
		SetupReq.Items = {
			{ 1, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(0) },
			{ 2, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(0) },
			{ 3, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(1) },
			{ 7, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon) }
		};
		TestTrue(TEXT("前置布阵应成功"), Manager.MoveCards(SetupReq).bSuccess);
	}

	const TArray<int32> SnapDraw = Manager.GetDrawPile();
	const TArray<int32> SnapHand0 = Manager.GetHandCards(0);
	const TArray<int32> SnapHand1 = Manager.GetHandCards(1);
	const TArray<int32> SnapDiscard = Manager.GetDiscardPile();
	const int32 SnapWeapon0 = Manager.GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon);
	const uint64 SnapMoveSeq = Manager.GetLastMoveSeq();

	auto AssertZeroMutation = [&](const TCHAR* CaseLabel)
	{
		TestEqual(FString::Printf(TEXT("[%s] 摸牌堆必须零变更"), CaseLabel), Manager.GetDrawPile(), SnapDraw);
		TestEqual(FString::Printf(TEXT("[%s] 座位 0 手牌必须零变更"), CaseLabel), Manager.GetHandCards(0), SnapHand0);
		TestEqual(FString::Printf(TEXT("[%s] 座位 1 手牌必须零变更"), CaseLabel), Manager.GetHandCards(1), SnapHand1);
		TestEqual(FString::Printf(TEXT("[%s] 弃牌堆必须零变更"), CaseLabel), Manager.GetDiscardPile(), SnapDiscard);
		TestEqual(FString::Printf(TEXT("[%s] 座位 0 武器槽必须零变更"), CaseLabel), Manager.GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), SnapWeapon0);
		TestEqual(FString::Printf(TEXT("[%s] MoveSeq 不得递增"), CaseLabel), Manager.GetLastMoveSeq(), SnapMoveSeq);
		FString ConsErr;
		TestTrue(FString::Printf(TEXT("[%s] 全局守恒仍须成立"), CaseLabel), Manager.VerifyConservation(ConsErr));
	};

	auto RunInvalidBatch = [&](const TCHAR* CaseLabel, const TArray<FHeroKillCardMoveItem>& Items)
	{
		FHeroKillCardMoveBatchRequest Req;
		Req.BatchEventId = 999ULL;
		Req.ReasonTag = CaseLabel;
		Req.Items = Items;
		const FHeroKillCardMoveResult Res = Manager.MoveCards(Req);
		TestFalse(FString::Printf(TEXT("[%s] 非法批次必须被拒绝"), CaseLabel), Res.bSuccess);
		TestFalse(FString::Printf(TEXT("[%s] 拒绝原因不得为空"), CaseLabel), Res.ErrorReason.IsEmpty());
		TestEqual(FString::Printf(TEXT("[%s] 失败时不得产出移牌记录"), CaseLabel), Res.Records.Num(), 0);
		AssertZeroMutation(CaseLabel);
	};

	// 1. 空批次
	RunInvalidBatch(TEXT("EmptyBatch"), {});

	// 2. 批次内包含重复实体牌 ID（首项合法、次项重复）
	RunInvalidBatch(TEXT("DuplicateEntityId"), {
		{ 1, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile() },
		{ 1, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeRemoved() }
	});

	// 3. 首项合法、次项源区域与真实区域不符（牌 2 实际在 Hand(0)，错声明在 DrawPile）
	RunInvalidBatch(TEXT("WrongSourceZone"), {
		{ 1, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile() },
		{ 2, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeDiscardPile() }
	});

	// 4. 首项合法、次项源持有者座位不符（牌 3 实际在 Hand(1)，错声明在 Hand(0)）
	RunInvalidBatch(TEXT("WrongSourceSeat"), {
		{ 1, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile() },
		{ 3, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile() }
	});

	// 5. 首项合法、次项引用不存在的实体牌 ID
	RunInvalidBatch(TEXT("NonExistentEntity"), {
		{ 1, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile() },
		{ 9999, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeDiscardPile() }
	});

	// 6. 首项合法、次项强行向已被占用的武器槽装入新武器（未同批卸旧）
	RunInvalidBatch(TEXT("EquipmentSlotOccupied"), {
		{ 1, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile() },
		{ 8, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon) }
	});

	// 7. 同批次两张牌同时争抢同一个空装备子槽（座位 1 防具槽）
	RunInvalidBatch(TEXT("EquipmentSlotContention"), {
		{ 4, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor) },
		{ 5, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor) }
	});

	// 8. 首项合法、次项目标结算区 EventId == 0
	RunInvalidBatch(TEXT("SettlementZeroEventId"), {
		{ 1, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile() },
		{ 2, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeSettlement(0ULL) }
	});

	// 9. 源位置与目标位置完全相同（自迁移）
	RunInvalidBatch(TEXT("SameLocationMove"), {
		{ 1, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeHand(0) }
	});

	// 10（S06-01）. 首项合法、次项插入位置为未定义枚举值 2：整批原子拒绝、诊断定位请求项与非法值、各区归属/牌序与 MoveSeq 不变
	{
		FHeroKillCardMoveBatchRequest BadInsertReq;
		BadInsertReq.BatchEventId = 1000ULL;
		BadInsertReq.ReasonTag = TEXT("InvalidInsertPosition");
		BadInsertReq.Items = {
			{ 4, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(0), EHeroKillZoneInsertPosition::Back },
			{ 5, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(0), static_cast<EHeroKillZoneInsertPosition>(2) }
		};
		const FHeroKillCardMoveResult Res = Manager.MoveCards(BadInsertReq);
		TestFalse(TEXT("[InvalidInsertPosition] 含未定义插入位置的混合批次必须被原子拒绝"), Res.bSuccess);
		TestEqual(TEXT("[InvalidInsertPosition] 失败时不得产出移牌记录"), Res.Records.Num(), 0);
		TestTrue(
			TEXT("[InvalidInsertPosition] 诊断原因应标明失败项索引 1 与非法插入位置值 2"),
			Res.ErrorReason.Contains(TEXT("第 1 项")) && Res.ErrorReason.Contains(TEXT("2")));
		AssertZeroMutation(TEXT("InvalidInsertPosition"));
		TestEqual(TEXT("[InvalidInsertPosition] 实体牌 4 归属区域应仍为摸牌堆"), Manager.FindEntityCard(4)->Location, FHeroKillCardLocation::MakeDrawPile());
		TestEqual(TEXT("[InvalidInsertPosition] 实体牌 5 归属区域应仍为摸牌堆"), Manager.FindEntityCard(5)->Location, FHeroKillCardLocation::MakeDrawPile());
		TestEqual(TEXT("[InvalidInsertPosition] 实体牌 4 区内顺序应保持 0"), Manager.FindEntityCard(4)->ZoneOrderIndex, 0);
		TestEqual(TEXT("[InvalidInsertPosition] 实体牌 5 区内顺序应保持 1"), Manager.FindEntityCard(5)->ZoneOrderIndex, 1);
	}

	return !HasAnyErrors();
}
