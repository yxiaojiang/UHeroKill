// 版权与工程归属：HeroKill
// 职责：固化第 7 轮新增两条独立反例（AllImmune/BadDiscardCount），并补齐 #63（主动药启用/回复定义守恒）、#104（判定摸牌示范牌实体消费与顺次摸牌）与 #105（主动实体药合法非法结算）回归。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，零修改 HeroKillBattle.h 与既有 174 项旧测试。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM4ReviewR7Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, const TArray<FString>& Cards, int32 Opening = 1,
		EHeroKillCardSuit DefaultSuit = EHeroKillCardSuit::Heart)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_M4_R7_COUNTEREXAMPLE");
		Cfg.Deck.Name = TEXT("M4 第7轮独立反例与有效断言牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FString& CardId : Cards)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = CardId;
			Entry.Suit = DefaultSuit;
			FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
			Entry.Count = 1;
			Cfg.Deck.Entries.Add(Entry);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			FHKSeatStartConfig SeatConfig;
			SeatConfig.Seat = Seat;
			SeatConfig.Faction = (Seat == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			SeatConfig.bIsHuman = (Seat == 0);
			SeatConfig.MaxHp = 4;
			SeatConfig.InitialHp = 4;
			Cfg.Seats.Add(SeatConfig);
		}
		return Cfg;
	}
}

// 1. 固化第 7 轮独立反例 AllImmune（B108/B173：完全免疫排除后无剩余合法目标，写前原子拒绝、底牌留手、零帧零预算）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR7AllImmuneTest, "HeroKill.M4.ReviewR7.AllImmune", HeroKillM4ReviewR7Tests::Flags)
bool FHeroKillM4ReviewR7AllImmuneTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K;
	FString Err;
	FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR7Tests::MakeConfig(99502ULL,
		{ TEXT("CARD_SAVAGE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 1);
	Cfg.SeatProfiles.FindOrAdd(1).bImmuneToTricks = true;
	TestTrue(TEXT("AllImmune 开局"), K.TryStart(Cfg, Err));
	const int32 SavageId = K.GetZones().GetHandCards(0)[0];
	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();

	FHKTrickActionInput In;
	In.ActorSeat = 0;
	In.Kind = EHKTrickKind::GroupSavage;
	In.EffectiveCardId = TEXT("CARD_SAVAGE");
	In.BackingCardIds = { SavageId };
	In.TargetSeats = { 1 };
	In.Amount = 1;
	uint64 Ev = 0ULL;
	TestFalse(TEXT("唯一目标完全免疫排除后无合法目标，写前拒绝"), K.TryBeginTrick(In, Ev, Err));
	TestEqual(TEXT("拒绝后手牌数不变"), K.GetZones().GetHandCards(0).Num(), HandBefore);
	TestTrue(TEXT("拒绝后烽火底牌仍在手"), K.GetZones().GetHandCards(0).Contains(SavageId));
	TestEqual(TEXT("拒绝后栈深为 0"), K.GetFrameStackDepth(), 0);
	TestEqual(TEXT("拒绝后零事实产出"), K.GetPublishedFacts().Num(), 0);
	TestEqual(TEXT("拒绝后零预算消耗"), K.GetBudget().UsedCount, 0);
	return true;
}

// 2. 固化第 7 轮独立反例 BadDiscardCount（#68/#98/#106：弃取锦囊局内定义 DiscardCount != 1 写前零副作用拒绝）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR7BadDiscardCountTest, "HeroKill.M4.ReviewR7.BadDiscardCount", HeroKillM4ReviewR7Tests::Flags)
bool FHeroKillM4ReviewR7BadDiscardCountTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR7Tests::MakeConfig(99501ULL,
		{ TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_OTHER_1"), TEXT("CARD_DEMO_STEAL_ONE"), TEXT("CARD_OTHER_3") }, 2);
	FHKCardEffectParamOverride BadOv;
	BadOv.DiscardCount = 2;
	Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_DISCARD_ONE"), BadOv);
	Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_STEAL_ONE"), BadOv);

	FHKBattleFlowKernel K;
	FString Err;
	TestTrue(TEXT("BadDiscardCount 开局"), K.TryStart(Cfg, Err));
	const int32 DiscId = K.GetZones().GetHandCards(0)[0];
	const int32 StealId = K.GetZones().GetHandCards(0)[1];

	FHKTrickActionInput DIn;
	DIn.ActorSeat = 0;
	DIn.Kind = EHKTrickKind::NormalDiscardOrSteal;
	DIn.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
	DIn.BackingCardIds = { DiscId };
	DIn.TargetSeats = { 1 };
	DIn.Amount = 2;
	uint64 Ev = 0ULL;
	TestFalse(TEXT("局内 DiscardCount=2 非法弃牌定义写前拒绝"), K.TryBeginTrick(DIn, Ev, Err));
	TestTrue(TEXT("拒绝后弃牌底牌仍在手"), K.GetZones().GetHandCards(0).Contains(DiscId));
	TestEqual(TEXT("拒绝后帧深为 0"), K.GetFrameStackDepth(), 0);
	TestEqual(TEXT("拒绝后零事实产出"), K.GetPublishedFacts().Num(), 0);

	FHKTrickActionInput SIn = DIn;
	SIn.EffectiveCardId = TEXT("CARD_DEMO_STEAL_ONE");
	SIn.BackingCardIds = { StealId };
	TestFalse(TEXT("局内 DiscardCount=2 非法探囊定义同样拒绝"), K.TryBeginTrick(SIn, Ev, Err));
	TestTrue(TEXT("拒绝后探囊底牌仍在手"), K.GetZones().GetHandCards(0).Contains(StealId));
	TestEqual(TEXT("拒绝后帧深为 0"), K.GetFrameStackDepth(), 0);
	return true;
}

// 3. 补齐 #63（RecoverRequiresEnabledHealDefinition）与 #105（CARD_DEMO_PEACH.LegalIllegalSettlement）主动实体药真实消费与守恒
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR7ActivePeachTest, "HeroKill.M4.ReviewR7.ActivePeachAndEnabledHealDef", HeroKillM4ReviewR7Tests::Flags)
bool FHeroKillM4ReviewR7ActivePeachTest::RunTest(const FString& Parameters)
{
	FString Err;
	// A：禁用定义、Heal=0、非回复牌、缺失实体 ID、满血、非法目标均写前拒绝且血/牌区/事实/预算/RNG 零变化
	auto VerifyRejectZeroMutation = [&](const FString& CaseName, bool bDisablePeach, int32 HealVal, int32 StartHp, int32 UseIdxOrInvalid, const TArray<int32>& Targets)
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR7Tests::MakeConfig(99510ULL,
			{ TEXT("CARD_DEMO_PEACH"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 2);
		if (bDisablePeach || HealVal >= 0)
		{
			FHKCardEffectParamOverride Ov;
			Ov.bEnabled = !bDisablePeach;
			Ov.Heal = HealVal;
			Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH"), Ov);
		}
		FHKBattleFlowKernel K;
		TestTrue(CaseName + TEXT("开局"), K.TryStart(Cfg, Err));
		if (StartHp != 4) TestTrue(CaseName + TEXT("设血"), K.TestOnly_SetSeatHp(0, StartHp, Err));
		const TArray<int32> HandBefore = K.GetZones().GetHandCards(0);
		const TArray<int32> PileBefore = K.GetZones().GetDrawPile();
		const TArray<int32> DiscardBefore = K.GetZones().GetDiscardPile();
		const uint64 MoveSeqBefore = K.GetZones().GetLastMoveSeq();
		const int32 FactsBefore = K.GetPublishedFacts().Num();
		const int32 BudgetBefore = K.GetBudget().UsedCount;
		const int32 DiagSeqBefore = K.GetDiagnostic().InputSequence.Num();
		const uint64 ShuffleBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		const uint64 SkillBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const uint64 AiBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		const int32 CardId = (UseIdxOrInvalid >= 0) ? HandBefore[UseIdxOrInvalid] : 99999;
		TestFalse(CaseName + TEXT("必须写前拒绝"), K.TryPlayPeachCard(0, CardId, Targets, Err));
		TestEqual(CaseName + TEXT("体力不变"), K.FindPlayer(0)->CurrentHp, StartHp);
		TestTrue(CaseName + TEXT("手牌原样保留"), K.GetZones().GetHandCards(0) == HandBefore);
		TestTrue(CaseName + TEXT("摸牌堆原样保留"), K.GetZones().GetDrawPile() == PileBefore);
		TestTrue(CaseName + TEXT("弃牌堆原样保留"), K.GetZones().GetDiscardPile() == DiscardBefore);
		TestEqual(CaseName + TEXT("移牌序号不变"), K.GetZones().GetLastMoveSeq(), MoveSeqBefore);
		TestFalse(CaseName + TEXT("无开放请求"), K.HasOpenRequest());
		TestEqual(CaseName + TEXT("帧栈深度为 0"), K.GetFrameStackDepth(), 0);
		TestEqual(CaseName + TEXT("零新事实"), K.GetPublishedFacts().Num(), FactsBefore);
		TestEqual(CaseName + TEXT("零预算消耗"), K.GetBudget().UsedCount, BudgetBefore);
		TestEqual(CaseName + TEXT("输入诊断零变更"), K.GetDiagnostic().InputSequence.Num(), DiagSeqBefore);
		TestEqual(CaseName + TEXT("洗牌随机流零变更"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);
		TestEqual(CaseName + TEXT("技能随机流零变更"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillBefore);
		TestEqual(CaseName + TEXT("AI随机流零变更"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), AiBefore);
	};
	VerifyRejectZeroMutation(TEXT("空定义表主动桃"), false, -1, 3, 0, { 0 });
	VerifyRejectZeroMutation(TEXT("禁用药定义"), true, 1, 3, 0, { 0 });
	VerifyRejectZeroMutation(TEXT("Heal=0非法药定义"), false, 0, 3, 0, { 0 });
	VerifyRejectZeroMutation(TEXT("非回复普通牌"), false, 1, 3, 1, { 0 });
	VerifyRejectZeroMutation(TEXT("缺失实体ID"), false, 1, 3, -1, { 0 });
	VerifyRejectZeroMutation(TEXT("满血主动用药"), false, 1, 4, 0, { 0 });
	VerifyRejectZeroMutation(TEXT("指定他人主动用药"), false, 1, 3, 0, { 1 });

	// B：合法主动使用 CARD_DEMO_PEACH（明确启用 Heal=1 定义）：消费实体入弃牌堆、产 C03 与 H15、自回 1 血（3 -> 4）
	{
		FHKBattleFlowStartConfig GoodCfg = HeroKillM4ReviewR7Tests::MakeConfig(99511ULL,
			{ TEXT("CARD_DEMO_PEACH"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 2);
		FHKCardEffectParamOverride PeachOv;
		PeachOv.bEnabled = true;
		PeachOv.Heal = 1;
		GoodCfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH"), PeachOv);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("合法主动药开局"), K.TryStart(GoodCfg, Err));
		TestTrue(TEXT("预置席 0 体力为 3"), K.TestOnly_SetSeatHp(0, 3, Err));
		const int32 PeachId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("合法主动使用桃自回 1 血"), K.TryPlayPeachCard(0, PeachId, { 0 }, Err));
		TestEqual(TEXT("席 0 体力 3 -> 4"), K.FindPlayer(0)->CurrentHp, 4);
		TestEqual(TEXT("桃实体进入弃牌堆"), K.GetZones().FindEntityCard(PeachId)->Location.Zone, EHeroKillCardZone::DiscardPile);
		TestEqual(TEXT("产出 1 条 C03 逻辑用牌事实"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
		TestEqual(TEXT("产出 1 条 H15 回复事实"), K.CountFactsByMoment(EHKAtomicMoment::H15), 1);
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
	}
	return true;
}

// 4. 补齐 #104（CARD_DEMO_JUDGMENT_DRAW.LegalIllegalSettlement）：真实消费实体、红判弃牌后按牌序摸两张 vs 黑判零摸牌
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR7JudgmentDrawTest, "HeroKill.M4.ReviewR7.JudgmentDrawDemoCard", HeroKillM4ReviewR7Tests::Flags)
bool FHeroKillM4ReviewR7JudgmentDrawTest::RunTest(const FString& Parameters)
{
	FString Err;
	// A：红色判定命中 -> 消费判定摸牌实体，红色判定牌入弃牌堆，严格按牌序摸入后两张牌
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR7Tests::MakeConfig(99520ULL,
			{ TEXT("CARD_DEMO_JUDGMENT_DRAW"), TEXT("CARD_OTHER_1"),
			  TEXT("CARD_JUDGE_RED"), TEXT("CARD_DRAW_A"), TEXT("CARD_DRAW_B") }, 1, EHeroKillCardSuit::Heart);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("判定摸牌红判开局"), K.TryStart(Cfg, Err));
		const int32 JDrawId = K.GetZones().GetHandCards(0)[0];
		const int32 JudgeCardId = K.GetZones().GetDrawPile()[0];
		const int32 DrawAId = K.GetZones().GetDrawPile()[1];
		const int32 DrawBId = K.GetZones().GetDrawPile()[2];

		// 非法目标 {1} 与 {1, 0} 写前拒绝且牌区/事实零变化
		uint64 Ev = 0ULL;
		TestFalse(TEXT("指定他人使用判定摸牌拒绝"), K.TryPlayJudgmentDrawCard(0, JDrawId, { 1 }, Ev, Err));
		TestFalse(TEXT("多目标使用判定摸牌拒绝"), K.TryPlayJudgmentDrawCard(0, JDrawId, { 1, 0 }, Ev, Err));
		TestTrue(TEXT("拒绝后底牌仍在手"), K.GetZones().GetHandCards(0).Contains(JDrawId));
		TestEqual(TEXT("拒绝后摸牌堆仍为 3"), K.GetZones().GetDrawPile().Num(), 3);

		// 合法使用：消费实体、红判成功弃置判定牌、按牌序摸到 DrawA 与 DrawB
		TestTrue(TEXT("合法使用判定摸牌"), K.TryPlayJudgmentDrawCard(0, JDrawId, {}, Ev, Err));
		TestEqual(TEXT("判定摸牌实体进入弃牌堆"), K.GetZones().FindEntityCard(JDrawId)->Location.Zone, EHeroKillCardZone::DiscardPile);
		TestEqual(TEXT("红色判定牌进入弃牌堆"), K.GetZones().FindEntityCard(JudgeCardId)->Location.Zone, EHeroKillCardZone::DiscardPile);
		TestEqual(TEXT("判定结果为 Matched"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
		TestTrue(TEXT("按原牌序摸到 DrawA 和 DrawB"), K.GetZones().GetHandCards(0).Contains(DrawAId)
			&& K.GetZones().GetHandCards(0).Contains(DrawBId));
		TestEqual(TEXT("产出 1 条 C03 与 1 条 J07"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
		TestEqual(TEXT("产出 1 条 J07"), K.CountFactsByMoment(EHKAtomicMoment::J07), 1);
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
	}

	// B：黑色判定未命中 -> 消费实体，黑色判定牌入弃牌堆，不摸牌（手牌为 0）
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR7Tests::MakeConfig(99521ULL,
			{ TEXT("CARD_DEMO_JUDGMENT_DRAW"), TEXT("CARD_OTHER_1"),
			  TEXT("CARD_JUDGE_BLACK"), TEXT("CARD_DRAW_A"), TEXT("CARD_DRAW_B") }, 1, EHeroKillCardSuit::Spade);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("判定摸牌黑判开局"), K.TryStart(Cfg, Err));
		const int32 JDrawId = K.GetZones().GetHandCards(0)[0];
		uint64 Ev = 0ULL;
		TestTrue(TEXT("黑判执行判定摸牌"), K.TryPlayJudgmentDrawCard(0, JDrawId, { 0 }, Ev, Err));
		TestEqual(TEXT("判定结果为 Unmatched"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Unmatched);
		TestEqual(TEXT("黑判未摸牌，席 0 手牌为 0"), K.GetZones().GetHandCards(0).Num(), 0);
		TestEqual(TEXT("摸牌堆仍剩 2 张"), K.GetZones().GetDrawPile().Num(), 2);
	}
	return true;
}

#endif
