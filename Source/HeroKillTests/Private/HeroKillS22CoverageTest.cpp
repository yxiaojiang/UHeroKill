// 版权与工程归属：HeroKill
// 职责：Step 22 全部 10 种示范牌 + 2 种示范英雄 + 装备判定/转化/防具/追杀共 14 项全量覆盖测试（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "StaticData/HeroKillGameDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS22KernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static bool BindDemoCards(FHKBattleFlowStartConfig& Cfg, FString& Error)
	{
		const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
			FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData")), FHeroKillDataBatchRequest());
		if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid()) { Error = TEXT("演示快照加载失败"); return false; }
		Cfg.LoadoutCatalog.CardsById = Loaded.Snapshot->CardsById;
		Cfg.LoadoutCatalog.SkillsById = Loaded.Snapshot->SkillsById;
		Cfg.CardEffectParamsByCardId.Reset();
		for (const auto& Entry : Cfg.Deck.Entries)
		{
			const auto* Card = Cfg.LoadoutCatalog.CardsById.Find(Entry.CardId);
			if (!Card || !Card->bEnabled || Card->Effects.IsEmpty()) { Error = Entry.CardId; return false; }
		}
		return true;
	}

	static bool BindDemoHero(FHKBattleFlowStartConfig& Cfg, const TCHAR* HeroId, FString& Error)
	{
		const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
			FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData")), FHeroKillDataBatchRequest());
		if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid()) { Error = TEXT("演示快照加载失败"); return false; }
		const auto& Snapshot = *Loaded.Snapshot;
		const auto* Hero = Snapshot.HeroesById.Find(HeroId);
		if (!Hero) { Error = TEXT("演示英雄缺失"); return false; }
		Cfg.LoadoutCatalog.SkillsById = Snapshot.SkillsById;
		Cfg.LoadoutCatalog.CardsById = Snapshot.CardsById;
		Cfg.SeatLoadouts.FindOrAdd(0).Hero = *Hero;
		Cfg.Seats[0].MaxHp = Cfg.Seats[0].InitialHp = Hero->MaxHp;
		return true;
	}

	static FHKBattleFlowStartConfig MakeDeckConfig(uint64 Id, const TArray<TPair<FString, EHeroKillCardSuit>>& Cards, int32 Opening = 2, bool bPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening; Cfg.bStartInPlayPhase = bPlay;
		Cfg.Deck.DeckId = TEXT("DECK_S22"); Cfg.Deck.Name = TEXT("S22 示范覆盖牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (const auto& P : Cards)
		{
			FHeroKillDeckEntry E; E.CardId = P.Key; E.Suit = P.Value;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		FHKCardEffectParamOverride PeachDef; PeachDef.bEnabled = true; PeachDef.Heal = 1;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_PEACH"), PeachDef);
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH"), PeachDef);
		return Cfg;
	}
	static FHKBattleFlowStartConfig DemoOrder(const TArray<FString>& Order, int32 Opening = 2)
	{
		TArray<TPair<FString, EHeroKillCardSuit>> Cards;
		for (const auto& Key : Order)
		{
			Cards.Emplace(Key, Cards.Num() % 2 == 0 ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade);
		}
		auto Cfg = MakeDeckConfig(22001, Cards, Opening, false);
		Cfg.BattleSeed = 7913;
		Cfg.BaseDrawPerTurn = 1;
		Cfg.Deck.bAllowDiscardRecycle = false;
		return Cfg;
	}

	static bool VerifyDemoCard(FAutomationTestBase& Test, const FString& Key)
	{
		const bool bDodge = Key == TEXT("CARD_DEMO_DODGE");
		const bool bStrike = bDodge || Key == TEXT("CARD_DEMO_STRIKE");
		const bool bSteal = Key == TEXT("CARD_DEMO_STEAL_ONE");
		const bool bDiscard = Key == TEXT("CARD_DEMO_DISCARD_ONE");
		const bool bDelay = Key == TEXT("CARD_DEMO_DELAY_SKIP");
		const bool bPeach = Key == TEXT("CARD_DEMO_PEACH");
		const bool bDraw = Key == TEXT("CARD_DEMO_DRAW_TWO");
		const bool bJudgment = Key == TEXT("CARD_DEMO_JUDGMENT_DRAW");
		const FString Strike = TEXT("CARD_DEMO_STRIKE");
		const FString Dodge = TEXT("CARD_DEMO_DODGE");
		const FString Peach = TEXT("CARD_DEMO_PEACH");
		const FString Weapon = TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER");
		auto Cfg = DemoOrder({bDodge ? Strike : Key, Dodge, Peach, Strike, Weapon, Peach, Strike, Peach, Dodge, Strike, Peach});
		if (bJudgment) Cfg.Deck.Entries[5].Suit = EHeroKillCardSuit::Heart;
		FString Error;
		FHKBattleFlowKernel K;
		if (!Test.TestTrue(TEXT("演示清单与固定牌序"), BindDemoCards(Cfg, Error) && K.TryStart(Cfg, Error)
			&& HKLoadoutParity::AdvanceToPlay(K, Error))) { Test.AddError(Error); return false; }
		if (bPeach && !K.TestOnly_SetSeatHp(0, 3, Error)) return false;
		const auto Hand = K.GetZones().GetHandCards(0);
		const auto Pile = K.GetZones().GetDrawPile();
		const auto Ids = K.TestOnly_GetNextIds();
		const auto Rng = K.GetRng();
		const int32 Budget = K.GetBudget().UsedCount;
		uint64 Event = 0;
		auto Play = [&](bool bInvalid)
		{
			if (bStrike)
			{
				FHKStrikeActionInput In;
				In.AttackerSeat = bInvalid && bDodge ? 1 : 0;
				In.BackingCardIds = {bInvalid && bDodge ? 2 : 1};
				In.EffectiveCardId = bInvalid && bDodge ? Dodge : Strike;
				In.TargetSeats = {bInvalid ? 0 : 1};
				return K.TryBeginStrike(In, Event, Error);
			}
			if (bDelay) return K.TryPlaceDelayedTrick(0, bInvalid ? 0 : 1, 1, Key, false, Error);
			const TArray<int32> Targets = bInvalid ? TArray<int32>{1, 0} : TArray<int32>{0};
			if (bPeach) return K.TryPlayPeachCard(0, 1, Targets, Error);
			if (bJudgment) return K.TryPlayJudgmentDrawCard(0, 1, Targets, Event, Error);
			if (bDraw || bSteal || bDiscard)
			{
				FHKTrickActionInput In;
				In.ActorSeat = 0;
				In.EffectiveCardId = Key;
				In.BackingCardIds = {1};
				In.Amount = bDraw ? 2 : 1;
				In.Kind = bDraw ? EHKTrickKind::NormalDraw : EHKTrickKind::NormalDiscardOrSteal;
				In.TargetSeats = bDraw ? Targets : TArray<int32>{bInvalid ? 0 : 1};
				return K.TryBeginTrick(In, Event, Error);
			}
			return K.TryPlayEquipment(bInvalid ? 1 : 0, 1, Error);
		};
		Test.TestFalse(TEXT("非法目标、主动出闪或错席装备"), Play(true));
		if (bDodge)
		{
			auto Active = DemoOrder({Dodge, Strike, Peach, Strike, Weapon, Peach, Strike, Peach, Dodge, Strike, Peach});
			FHKBattleFlowKernel B;
			if (!Test.TestTrue(TEXT("行动方持闪"), BindDemoCards(Active, Error) && B.TryStart(Active, Error)
				&& HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
			FHKStrikeActionInput In;
			In.AttackerSeat = 0;
			In.BackingCardIds = {1};
			In.EffectiveCardId = Dodge;
			In.TargetSeats = {1};
			const auto Seq = B.GetZones().GetLastMoveSeq();
			const auto ActHand = B.GetZones().GetHandCards(0);
			const auto ActPile = B.GetZones().GetDrawPile();
			const auto ActBudget = B.GetBudget().UsedCount;
			const auto ActRng = B.GetRng();
			Test.TestFalse(TEXT("行动方主动打闪拒绝"), B.TryBeginStrike(In, Event, Error));
			Test.TestTrue(TEXT("拒绝原因"), !Error.IsEmpty());
			Test.TestEqual(TEXT("无移牌"), B.GetZones().GetLastMoveSeq(), Seq);
			Test.TestEqual(TEXT("无出杀计次"), B.GetStrikesUsedThisTurn(), 0);
			Test.TestTrue(TEXT("拒绝不改手牌牌堆预算与栈"), B.GetZones().GetHandCards(0) == ActHand
				&& B.GetZones().GetDrawPile() == ActPile && B.GetBudget().UsedCount == ActBudget
				&& !B.HasOpenRequest() && B.GetFrameStackDepth() == 0);
			for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
				Test.TestEqual(TEXT("行动方拒闪无抽样"), B.GetRng().GetStreamConsumedDraws(Stream), ActRng.GetStreamConsumedDraws(Stream));
		}
		Test.TestTrue(TEXT("拒绝不改牌区、序号、预算和续点"), K.GetZones().GetHandCards(0) == Hand
			&& K.GetZones().GetDrawPile() == Pile && K.TestOnly_GetNextIds() == Ids && K.GetBudget().UsedCount == Budget
			&& !K.HasOpenRequest() && K.GetFrameStackDepth() == 0);
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		{
			Test.TestEqual(TEXT("拒绝不消耗随机流"), K.GetRng().GetStreamConsumedDraws(Stream), Rng.GetStreamConsumedDraws(Stream));
		}
		if (!Test.TestTrue(TEXT("原实体合法使用"), Play(false))) { Test.AddError(Error); return false; }
		const auto Discard = FHeroKillCardLocation::MakeDiscardPile();
		auto End = Discard;
		if (bStrike)
		{
			Test.TestEqual(TEXT("杀底牌在结算区等待防御"), K.GetZones().FindEntityCard(1)->Location.Zone, EHeroKillCardZone::Settlement);
			Test.TestEqual(TEXT("主动出杀计次 1"), K.GetStrikesUsedThisTurn(), 1);
			auto Defense = HKLoadoutParity::Reply(K, bDodge);
			if (bDodge) Defense.ChosenEntityCardId = 2;
			Test.TestTrue(TEXT("防御结清"), K.SubmitDecision(Defense, Error));
			Test.TestEqual(TEXT("交闪与放弃血量"), K.FindPlayer(1)->CurrentHp, bDodge ? 4 : 3);
			Test.TestEqual(TEXT("闪去向"), K.GetZones().FindEntityCard(2)->Location, bDodge ? Discard : FHeroKillCardLocation::MakeHand(1));
		}
		else if (bPeach) Test.TestEqual(TEXT("回复一点"), K.FindPlayer(0)->CurrentHp, 4);
		else if (bDraw || bJudgment)
		{
			Test.TestTrue(TEXT("结清摸牌"), HKLoadoutParity::DeclineAll(K, Error));
			const auto& After = K.GetZones().GetHandCards(0);
			Test.TestEqual(TEXT("手牌净增一"), After.Num(), Hand.Num() + 1);
			const int32 First = bJudgment ? 7 : 6;
			Test.TestTrue(TEXT("指定两张实体"), After.Contains(First) && After.Contains(First + 1));
			if (bJudgment) Test.TestEqual(TEXT("判定牌弃置"), K.GetZones().FindEntityCard(6)->Location, Discard);
		}
		else if (bDiscard || bSteal)
		{
			while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() != EHKFlowRequestKind::SequentialDiscardSelect)
			{
				if (!K.SubmitDecision(HKLoadoutParity::Reply(K, false), Error)) return false;
			}
			if (!Test.TestTrue(TEXT("实际盲选"), K.HasOpenRequest() && !K.GetOpenRequest().Options.IsEmpty())) return false;
			for (const auto& Opt : K.GetOpenRequest().Options)
			{
				if (Opt.Zone == EHeroKillCardZone::Hand)
				{
					Test.TestTrue(TEXT("暗手牌盲选令牌遮蔽实体 ID"), Opt.OpaqueToken > 0
						&& Opt.PublicEntityCardId == FHeroKillEntityCard::InvalidEntityCardId);
				}
			}
			auto Pick = HKLoadoutParity::Reply(K, true);
			Pick.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
			Test.TestTrue(TEXT("选择首项"), K.SubmitDecision(Pick, Error));
			Test.TestEqual(TEXT("被取走仅顺手发生"), K.CountFactsByMoment(EHKAtomicMoment::M09), bSteal ? 1 : 0);
			Test.TestEqual(TEXT("目标弃置仅过拆发生"), K.CountFactsByMoment(EHKAtomicMoment::M08), bDiscard ? 1 : 0);
			Test.TestEqual(TEXT("目标实体去向"), K.GetZones().FindEntityCard(2)->Location, bSteal ? FHeroKillCardLocation::MakeHand(0) : Discard);
		}
		else if (bDelay)
		{
			Test.TestEqual(TEXT("延时入区一次"), K.CountFactsByMoment(EHKAtomicMoment::M16), 1);
			Test.TestEqual(TEXT("延时牌先入判定区"), K.GetZones().FindEntityCard(1)->Location, FHeroKillCardLocation::MakeJudgment(1));
			if (!Test.TestTrue(TEXT("结束出牌"), K.TryEndPlay(0, Error))) return false;
			for (int32 Step = 0; Step < 5 && K.GetZones().GetJudgmentCards(1).Contains(1); ++Step)
			{
				if (!Test.TestTrue(TEXT("次席判定"), K.TryAdvancePhase(Error) && HKLoadoutParity::DeclineAll(K, Error)))
				{
					Test.AddError(Error);
					return false;
				}
			}
			Test.TestEqual(TEXT("次席判定开始"), K.GetTurnOwnerSeat(), 1);
			Test.TestEqual(TEXT("延时生效一次"), K.CountFactsByMoment(EHKAtomicMoment::J09), 1);
			Test.TestEqual(TEXT("判定牌弃置"), K.GetZones().FindEntityCard(6)->Location, Discard);
		}
		else
		{
			End = FHeroKillCardLocation::MakeEquipment(0, Key == Weapon ? EHeroKillEquipmentSlot::Weapon : EHeroKillEquipmentSlot::OffensiveHorse);
		}
		Test.TestEqual(TEXT("使用实体去向"), K.GetZones().FindEntityCard(1)->Location, End);
		if (End.Zone == EHeroKillCardZone::Equipment)
		{
			const auto& Rule = K.TestOnly_GetEquipRules().FindChecked(Key);
			if (Key == Weapon)
			{
				int32 Range = 0;
				int32 Remaining = 0;
				bool bUnlimited = false;
				FHKPrecheckService::QueryAttackRangeAndStrikeQuota(K.GetZones(), K.TestOnly_GetEquipRules(), 0, {}, 1, 0, Range, bUnlimited, Remaining);
				Test.TestEqual(TEXT("武器射程"), Range, 2);
				Test.TestTrue(TEXT("武器已注册有效来源"), K.GetRegistry().GetAllInstances().ContainsByPredicate([](const auto& I)
				{
					return I.bActive && I.Spec.Category == EHKSourceCategory::Equipment && I.Spec.AnchorKey == TEXT("Equip:1");
				}));
			}
			else Test.TestEqual(TEXT("进攻马修正"), Rule.OffensiveDistanceDelta, -1);
		}
		Test.TestTrue(TEXT("无残余请求且守恒"), !K.HasOpenRequest() && K.GetFrameStackDepth() == 0 && K.GetZones().VerifyConservation(Error));
		return true;
	}

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22DelaySkipTest, "HeroKill.S22.CARD_DEMO_DELAY_SKIP.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22DelaySkipTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_DELAY_SKIP"))) return false;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS22KernelTests::MakeDeckConfig(2201ULL, {
		{ TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Spade }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } }), Err))) return false;
	TestTrue(TEXT("合法放置画地"), K.TryPlaceDelayedTrick(0, 1, K.GetZones().GetHandCards(0)[0], TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
	TestFalse(TEXT("同名重复放置拒绝"), K.TryPlaceDelayedTrick(0, 1, K.GetZones().GetHandCards(0)[0], TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22DiscardOneTest, "HeroKill.S22.CARD_DEMO_DISCARD_ONE.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22DiscardOneTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_DISCARD_ONE"))) return false;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS22KernelTests::MakeDeckConfig(2202ULL, {
		{ TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } }), Err))) return false;
	FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDiscardOrSteal;
	TIn.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE"); TIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; TIn.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起拆牌锦囊"), K.TryBeginTrick(TIn, Ev, Err));
	for (int32 Guard = 0; K.HasOpenRequest() && Guard < 16; ++Guard)
	{
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect && !K.GetOpenRequest().Options.IsEmpty())
		{
			FHKFlowDecisionSubmission Pick = HKLoadoutParity::Reply(K, true);
			Pick.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
			TestTrue(TEXT("选择弃置目标 1 牌"), K.SubmitDecision(Pick, Err));
		}
		else
		{
			TestTrue(TEXT("放弃无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
	}
	TestFalse(TEXT("拆牌锦囊完全结清"), K.HasOpenRequest());
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22DodgeTest, "HeroKill.S22.CARD_DEMO_DODGE.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22DodgeTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_DODGE"))) return false;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS22KernelTests::MakeDeckConfig(2203ULL, {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade }, { TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } }), Err))) return false;
	FHKStrikeActionInput Bad; Bad.AttackerSeat = 0; Bad.BackingCardIds = { K.GetZones().GetHandCards(0)[1] }; Bad.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestFalse(TEXT("闪不可主动当杀使用"), K.TryBeginStrike(Bad, Ev, Err));
	FHKStrikeActionInput Good; Good.AttackerSeat = 0; Good.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Good.TargetSeats = { 1 };
	TestTrue(TEXT("出杀"), K.TryBeginStrike(Good, Ev, Err));
	FHKFlowDecisionSubmission Def = HKLoadoutParity::Reply(K, true); Def.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("出闪抵消"), K.SubmitDecision(Def, Err));
	TestEqual(TEXT("无伤"), K.FindPlayer(1)->CurrentHp, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22DrawTwoTest, "HeroKill.S22.CARD_DEMO_DRAW_TWO.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22DrawTwoTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_DRAW_TWO"))) return false;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS22KernelTests::MakeDeckConfig(2204ULL, {
		{ TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade } }), Err))) return false;
	const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
	FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDraw; TIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	TIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; TIn.TargetSeats = { 0 }; TIn.Amount = 2;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("无中生有摸 2"), K.TryBeginTrick(TIn, Ev, Err));
	for (int32 Guard = 0; K.HasOpenRequest() && Guard < 16; ++Guard)
	{
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect && !K.GetOpenRequest().Options.IsEmpty())
		{
			FHKFlowDecisionSubmission Pick = HKLoadoutParity::Reply(K, true);
			Pick.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
			TestTrue(TEXT("选择弃置目标 1 牌"), K.SubmitDecision(Pick, Err));
		}
		else
		{
			TestTrue(TEXT("放弃无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
	}
	TestFalse(TEXT("拆牌锦囊完全结清"), K.HasOpenRequest());
	TestEqual(TEXT("手牌净增 1"), K.GetZones().GetHandCards(0).Num(), Hand0 + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22MountMinusTest, "HeroKill.S22.CARD_DEMO_EQUIP_MOUNT_MINUS.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22MountMinusTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"))) return false;
	FHKBattleFlowStartConfig Cfg = HeroKillS22KernelTests::MakeDeckConfig(2205ULL, {
		{ TEXT("CARD_MOUNT_MINUS"), EHeroKillCardSuit::Spade }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } }, 2, true);
	// 扩充至 4 席验证进攻马跨环拉近
	Cfg.Seats.Add({ 2, EHeroKillBattleFaction::Enemy, false, 4, 4 });
	Cfg.Seats.Add({ 3, EHeroKillBattleFaction::Enemy, false, 4, 4 });
	FHKCardEquipRuleInfo Mount; Mount.CardId = TEXT("CARD_MOUNT_MINUS"); Mount.Slot = EHeroKillEquipmentSlot::OffensiveHorse; Mount.OffensiveDistanceDelta = -1; Mount.bIsEquipment = true;
	Cfg.EquipRulesByCardId.Add(Mount.CardId, Mount);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("4席开局"), K.TryStart(Cfg, Err))) return false;
	const int32 MountId = K.GetZones().GetHandCards(0)[0];
	const int32 StrikeId = K.GetZones().GetHandCards(0)[1];
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 2 };
	TestFalse(TEXT("未装进攻马够不到席 2"), K.PreviewStrikeEligibility(In, Err));
	TestTrue(TEXT("装进攻马"), K.TryPlayEquipment(0, MountId, Err));
	TestTrue(TEXT("装进攻马后够到席 2"), K.PreviewStrikeEligibility(In, Err));
	TestTrue(TEXT("卸下进攻马"), K.TestOnly_MoveCardDirect(MountId, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestFalse(TEXT("卸装后恢复超距"), K.PreviewStrikeEligibility(In, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22WeaponTriggerTest, "HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22WeaponTriggerTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER"))) return false;
	FHKBattleFlowStartConfig Cfg = HeroKillS22KernelTests::MakeDeckConfig(2206ULL, {
		{ TEXT("CARD_WEAPON"), EHeroKillCardSuit::Spade }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } });
	FHKCardEquipRuleInfo W; W.CardId = TEXT("CARD_WEAPON"); W.Slot = EHeroKillEquipmentSlot::Weapon; W.AttackRange = 3; W.bIsEquipment = true;
	Cfg.EquipRulesByCardId.Add(W.CardId, W);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 WId = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("装备武器"), K.TryPlayEquipment(0, WId, Err));
	TestEqual(TEXT("武器在槽"), K.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), WId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22WeaponReplaceFollowupTest, "HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.ReplaceAndFollowup", HeroKillS22KernelTests::Flags)
bool FHeroKillS22WeaponReplaceFollowupTest::RunTest(const FString& Parameters)
{
	const FString Weapon = TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER");
	const FString Dodge = TEXT("CARD_DEMO_DODGE");
	const FString Strike = TEXT("CARD_DEMO_STRIKE");
	const FString Peach = TEXT("CARD_DEMO_PEACH");
	auto Demo = HeroKillS22KernelTests::DemoOrder({Weapon, Dodge, Strike, Dodge, Weapon, Peach, Strike, Peach}, 3);
	FString Error;
	if (!TestTrue(TEXT("连锋刃配置"), HeroKillS22KernelTests::BindDemoCards(Demo, Error))) return false;
	for (int32 Scenario = 0; Scenario < 4; ++Scenario)
	{
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("装备第一把"), B.TryStart(Demo, Error) && HKLoadoutParity::AdvanceToPlay(B, Error)
			&& B.TryPlayEquipment(0, 1, Error))) { AddError(Error); return false; }
		if (!TestEqual(TEXT("装入即注册"), B.GetRegistry().GetAllInstances().Num(), 1)) return false;
		const auto OldId = B.GetRegistry().GetAllInstances()[0].SourceInstanceId;
		if (!TestTrue(TEXT("同槽替换"), B.TryPlayEquipment(0, 5, Error))) return false;
		const auto New = B.GetRegistry().GetAllInstances().Last();
		const auto* Old = B.GetRegistry().FindInstance(OldId);
		TestTrue(TEXT("新来源唯一且旧来源失效"), New.bActive && New.SourceInstanceId > OldId
			&& (!Old || !Old->bActive) && New.Spec.AnchorKey == TEXT("Equip:5"));
		const auto& Changes = B.GetRegistry().GetLifecycleLog();
		if (!TestEqual(TEXT("装入、注销、再装入"), Changes.Num(), 3)) return false;
		TestTrue(TEXT("旧来源先失效"), Changes[0].Moment == EHKAtomicMoment::S01 && Changes[0].SourceInstanceId == OldId
			&& Changes[1].Moment == EHKAtomicMoment::S02 && Changes[1].SourceInstanceId == OldId
			&& Changes[2].Moment == EHKAtomicMoment::S01 && Changes[2].SourceInstanceId == New.SourceInstanceId);
		TestTrue(TEXT("旧武器弃置"), B.GetZones().GetDiscardPile().Contains(1));
		TestTrue(TEXT("旧实例不可用"), !Old || !Old->bActive);
		TestTrue(TEXT("新实例世代有效"), New.SourceGeneration > 0);
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {3};
		Attack.EffectiveCardId = Strike;
		uint64 Event = 0;
		if (Scenario == 3)
			TestTrue(TEXT("仅保留杀和已装武器"), B.TestOnly_MoveCardDirect(7, FHeroKillCardLocation::MakeDiscardPile(), Error));
		if (!TestTrue(TEXT("出杀"), B.TryBeginStrike(Attack, Event, Error))) return false;
		auto Defend = HKLoadoutParity::Reply(B, true);
		Defend.ChosenEntityCardId = 2;
		if (Scenario == 3)
		{
			TestTrue(TEXT("最后一张杀被闪"), B.SubmitDecision(Defend, Error));
			TestTrue(TEXT("空手不询问追击"), !B.HasOpenRequest() && B.GetZones().GetHandCards(0).IsEmpty());
			TestEqual(TEXT("不产生额外攻击机会"), B.CountFactsByMoment(EHKAtomicMoment::A19), 0);
			TestEqual(TEXT("武器仍在槽"), B.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), 5);
			TestEqual(TEXT("未受伤"), B.FindPlayer(1)->CurrentHp, 4);
			continue;
		}
		if (!TestTrue(TEXT("闪后询问连击"), B.SubmitDecision(Defend, Error) && HKLoadoutParity::IsSkillAsk(B)
			&& B.GetOpenRequest().PromptKey == TEXT("SKILL_DEMO_EQUIP_FOLLOWUP"))) return false;
		const auto Before = B.GetRng().GetSkillStream().GetRawDrawsConsumed();
		TestEqual(TEXT("确认绑定新技能"), B.GetOpenRequest().PromptKey, New.Spec.SkillId);
		if (Scenario == 1)
		{
			const uint64 ConfirmSeq = B.GetOpenRequest().RequestSeq;
			const uint64 MoveBeforeOld = B.GetZones().GetLastMoveSeq();
			auto StaleReply = HKLoadoutParity::Reply(B, true, {7});
			StaleReply.ChosenSourceInstanceId = OldId;
			TestFalse(TEXT("旧武器实例号不可响应新武器确认"), B.SubmitDecision(StaleReply, Error));
			TestEqual(TEXT("旧来源被拒保留原请求序号"), B.GetOpenRequest().RequestSeq, ConfirmSeq);
			TestEqual(TEXT("旧来源被拒零移牌"), B.GetZones().GetLastMoveSeq(), MoveBeforeOld);
		}
		const auto Choice = HKLoadoutParity::Reply(B, Scenario != 0, Scenario == 0 ? TArray<int32>{} : TArray<int32>{7});
		if (Scenario == 2) TestTrue(TEXT("挂起时卸装"), B.TestOnly_MoveCardDirect(5, FHeroKillCardLocation::MakeDiscardPile(), Error));
		if (!TestTrue(TEXT("提交选择"), B.SubmitDecision(Choice, Error))) { AddError(Error); return false; }
		TestEqual(TEXT("仅有效的追击发布额外攻击机会"), B.CountFactsByMoment(EHKAtomicMoment::A19), Scenario == 1 ? 1 : 0);
		TestEqual(TEXT("完全闪避仍有攻击开始"), B.CountFactsByMoment(EHKAtomicMoment::A07), Scenario == 1 ? 2 : 1);
		TestEqual(TEXT("完全闪避未命中"), B.CountFactsByMoment(EHKAtomicMoment::A15), 0);
		for (const auto& Fact : B.GetPublishedFacts())
		{
			if (Fact.Moment != EHKAtomicMoment::A07) continue;
			const auto Kind = Fact.EventId == Event ? EHKStrikeUsageKind::ActivePlay : EHKStrikeUsageKind::FollowupSlash;
			TestEqual(TEXT("主动杀与追击各用独立攻击号"), Fact.Amount, static_cast<int32>(Kind));
		}
		TestEqual(TEXT("仅成立时支付实体七"), B.GetZones().GetDiscardPile().Contains(7), Scenario == 1);
		if (Scenario == 1)
		{
			TestEqual(TEXT("追击重新询问防御"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
			Defend = HKLoadoutParity::Reply(B, true);
			Defend.ChosenEntityCardId = 4;
			TestTrue(TEXT("追击被闪"), B.SubmitDecision(Defend, Error));
		}
		else TestEqual(TEXT("放弃或失效不消耗随机流"), B.GetRng().GetSkillStream().GetRawDrawsConsumed(), Before);
		TestTrue(TEXT("追击结清且无伤"), !B.HasOpenRequest() && B.FindPlayer(1)->CurrentHp == 4);
		if (Scenario != 2) TestTrue(TEXT("卸装"), B.TestOnly_MoveCardDirect(5, FHeroKillCardLocation::MakeDiscardPile(), Error));
		const auto& FinalChanges = B.GetRegistry().GetLifecycleLog();
		int32 Removed = 0;
		for (const auto& Change : FinalChanges)
			if (Change.Moment == EHKAtomicMoment::S02 && Change.SourceInstanceId == New.SourceInstanceId) ++Removed;
		TestEqual(TEXT("离槽只注销当前装备一次"), Removed, 1);
		TestTrue(TEXT("注销当前装备世代"), FinalChanges.Last().Moment == EHKAtomicMoment::S02
			&& FinalChanges.Last().SourceInstanceId == New.SourceInstanceId && FinalChanges.Last().SourceGeneration == New.SourceGeneration);
		TestFalse(TEXT("离区无有效来源"), B.GetRegistry().GetAllInstances().ContainsByPredicate([](const auto& I){ return I.bActive; }));
	}
	FHKBattleFlowStartConfig Cfg = HeroKillS22KernelTests::MakeDeckConfig(2207ULL, {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade }, { TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } });
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeAllowFollowupOnFullDodge = true;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev1 = 0ULL;
	TestTrue(TEXT("首杀"), K.TryBeginStrike(In, Ev1, Err));
	FHKFlowDecisionSubmission Def = HKLoadoutParity::Reply(K, true); Def.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("完全闪避触发追杀问"), K.SubmitDecision(Def, Err));
	TestEqual(TEXT("打开闪后追杀选择"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeAfterDodgeChoice);
	FHKFlowDecisionSubmission Fup = HKLoadoutParity::Reply(K, true); Fup.ChosenActionKey = TEXT("FollowupSlash"); Fup.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("发动追杀"), K.SubmitDecision(Fup, Err));
	TestTrue(TEXT("放弃第二闪扣 1 血"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("追杀命中扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22JudgmentDrawTest, "HeroKill.S22.CARD_DEMO_JUDGMENT_DRAW.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22JudgmentDrawTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_JUDGMENT_DRAW"))) return false;
	FHKBattleFlowStartConfig Cfg = HeroKillS22KernelTests::MakeDeckConfig(2208ULL, {
		{ TEXT("CARD_DEMO_JUDGMENT_DRAW"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart } });
	FHKCardEffectParamOverride JDef; JDef.bEnabled = true; JDef.DrawCount = 2;
	Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_JUDGMENT_DRAW"), JDef);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
	uint64 Ev = 0ULL;
	TestTrue(TEXT("判定摸牌命中红牌摸 2"), K.TryPlayJudgmentDrawCard(0, K.GetZones().GetHandCards(0)[0], { 0 }, Ev, Err));
	TestEqual(TEXT("判定成功手牌净增 1"), K.GetZones().GetHandCards(0).Num(), Hand0 + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22PeachTest, "HeroKill.S22.CARD_DEMO_PEACH.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22PeachTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_PEACH"))) return false;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS22KernelTests::MakeDeckConfig(2209ULL, {
		{ TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } }), Err))) return false;
	const int32 PId = K.GetZones().GetHandCards(0)[0];
	TestFalse(TEXT("满血禁吃药"), K.TryPlayPeachCard(0, PId, { 0 }, Err));
	TestTrue(TEXT("降血至 3"), K.TestOnly_SetSeatHp(0, 3, Err));
	TestTrue(TEXT("受伤吃药回满"), K.TryPlayPeachCard(0, PId, { 0 }, Err));
	TestEqual(TEXT("体力回到 4"), K.FindPlayer(0)->CurrentHp, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22StealOneTest, "HeroKill.S22.CARD_DEMO_STEAL_ONE.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22StealOneTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_STEAL_ONE"))) return false;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS22KernelTests::MakeDeckConfig(2210ULL, {
		{ TEXT("CARD_DEMO_STEAL_ONE"), EHeroKillCardSuit::Diamond }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart } }), Err))) return false;
	FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDiscardOrSteal;
	TIn.EffectiveCardId = TEXT("CARD_DEMO_STEAL_ONE"); TIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; TIn.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	const int32 Stolen = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("顺手牵羊"), K.TryBeginTrick(TIn, Ev, Err));
	for (int32 Guard = 0; K.HasOpenRequest() && Guard < 16; ++Guard)
	{
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect && !K.GetOpenRequest().Options.IsEmpty())
		{
			FHKFlowDecisionSubmission Pick = HKLoadoutParity::Reply(K, true);
			Pick.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
			TestTrue(TEXT("选择弃置目标 1 牌"), K.SubmitDecision(Pick, Err));
		}
		else
		{
			TestTrue(TEXT("放弃无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
	}
	TestTrue(TEXT("指定实体转入行动席"), K.GetZones().GetHandCards(0).Contains(Stolen));
	TestFalse(TEXT("原持有人失去实体"), K.GetZones().GetHandCards(1).Contains(Stolen));
	TestFalse(TEXT("拆牌锦囊完全结清"), K.HasOpenRequest());
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22StrikeTest, "HeroKill.S22.CARD_DEMO_STRIKE.LegalIllegalSettlement", HeroKillS22KernelTests::Flags)
bool FHeroKillS22StrikeTest::RunTest(const FString& Parameters)
{
	if (!HeroKillS22KernelTests::VerifyDemoCard(*this, TEXT("CARD_DEMO_STRIKE"))) return false;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS22KernelTests::MakeDeckConfig(2211ULL, {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } }), Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("合法出杀"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("放弃闪扣血"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("席 1 扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22EquipArmorHitDiscardTest, "HeroKill.S22.Equipment.JudgmentConversionArmorAndHitDiscard", HeroKillS22KernelTests::Flags)
bool FHeroKillS22EquipArmorHitDiscardTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS22KernelTests::MakeDeckConfig(2212ULL, {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart } });
	Cfg.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	// 1. 防具判红成功免伤；再验判黑失败照常承伤
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀触发防具判定询问"), K.TryBeginStrike(In, Ev, Err));
	FHKFlowDecisionSubmission Armor = HKLoadoutParity::Reply(K, true); Armor.bUseArmorZeroBacking = true;
	TestTrue(TEXT("发动防具判红成功免伤"), K.SubmitDecision(Armor, Err));
	TestEqual(TEXT("防具判红成功零伤"), K.FindPlayer(1)->CurrentHp, 4);

	{
		auto Black = Cfg;
		Black.Deck.Entries[4].Suit = EHeroKillCardSuit::Spade;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("黑判开局"), B.TryStart(Black, Err))) return false;
		TestTrue(TEXT("出杀"), B.TryBeginStrike(In, Ev, Err));
		auto Attempt = HKLoadoutParity::Reply(B, true);
		Attempt.bUseArmorZeroBacking = true;
		TestTrue(TEXT("防具判黑仍可出闪"), B.SubmitDecision(Attempt, Err));
		TestEqual(TEXT("判定失败"), B.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Unmatched);
		TestTrue(TEXT("放弃闪"), HKLoadoutParity::DeclineAll(B, Err));
		TestEqual(TEXT("黑判后承伤"), B.FindPlayer(1)->CurrentHp, 3);
	}
	{
		const FString Weapon = TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER");
		auto Convert = HeroKillS22KernelTests::DemoOrder({Weapon, TEXT("CARD_DEMO_DODGE"), TEXT("CARD_DEMO_PEACH"),
			TEXT("CARD_DEMO_STRIKE"), TEXT("CARD_DEMO_PEACH"), TEXT("CARD_DEMO_STRIKE")});
		if (!TestTrue(TEXT("装备转化配置"), HeroKillS22KernelTests::BindDemoCards(Convert, Err))) return false;
		auto& Skill = Convert.LoadoutCatalog.SkillsById.FindChecked(TEXT("SKILL_DEMO_CONVERT_STRIKE"));
		Skill.SourceCategory = EHeroKillSkillDefSource::Equipment;
		Convert.LoadoutCatalog.CardsById.FindChecked(Weapon).GrantedSkillId = Skill.SkillId;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("装备转杀开局"), B.TryStart(Convert, Err) && HKLoadoutParity::AdvanceToPlay(B, Err))) return false;
		const int32 Card = B.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("装备底牌布场"), B.TryPlayEquipment(0, Card, Err));
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.TargetSeats = {1};
		Strike.BackingCardIds = {Card};
		Strike.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
		if (!TestEqual(TEXT("武器转化来源数"), B.GetRegistry().GetAllInstances().Num(), 1)) return false;
		const auto& Inst = B.GetRegistry().GetAllInstances()[0];
		TestEqual(TEXT("转化来源绑定武器"), Inst.Spec.Category, EHKSourceCategory::Equipment);
		Strike.SourceKey = Inst.Spec.SkillId;
		Strike.SourceInstanceId = Inst.SourceInstanceId;
		Strike.SourceGeneration = Inst.SourceGeneration;
		if (!TestTrue(TEXT("装备转杀"), B.TryBeginStrike(Strike, Ev, Err))) return false;
		const auto* After = B.GetRegistry().FindInstance(Strike.SourceInstanceId);
		TestTrue(TEXT("支付底牌自动注销"), !After || !After->bActive);
		auto Dodge = HKLoadoutParity::Reply(B, true);
		Dodge.ChosenEntityCardId = B.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("转化杀被闪避"), B.SubmitDecision(Dodge, Err));
		TestEqual(TEXT("闪后无伤"), B.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("转化装备弃置"), B.GetZones().GetDiscardPile().Contains(Card));
		Strike.BackingCardIds = {3};
		TestFalse(TEXT("已注销来源无法再次转化"), B.PreviewStrikeEligibility(Strike, Err));
		TestFalse(TEXT("注销后装备转化拒绝"), B.TryBeginStrike(Strike, Ev, Err));
		TestTrue(TEXT("被拒后手牌未消耗"), B.GetZones().GetHandCards(0).Contains(3));
	}
	// 双方轮流装入武器与防具，回到首席再按实际伤害窗口触发装备。
	for (const FString Handler : {FString(TEXT("EFF_JUDGMENT_DRAW")), FString(TEXT("EFF_AURA_IGNORE_ARMOR")), FString(TEXT("EFF_DISCARD_ON_HIT"))})
	for (bool bDodge : {false, true})
	{
		const bool bIgnore = Handler == TEXT("EFF_AURA_IGNORE_ARMOR");
		const bool bDiscard = Handler == TEXT("EFF_DISCARD_ON_HIT");
		const FString Weapon = TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER");
		const FString ArmorKey = TEXT("CARD_TEST_ARMOR");
		auto Demo = HeroKillS22KernelTests::MakeDeckConfig(22120, {
			{Weapon, EHeroKillCardSuit::Heart}, {ArmorKey, EHeroKillCardSuit::Spade},
			{TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart}, {TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Spade},
			{TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart}, {TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade},
			{TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart}, {TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Spade},
			{TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart}, {TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Spade},
			{TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Heart}, {TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Spade},
			{TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart}
		}, 2, false);
		Demo.BaseDrawPerTurn = 1;
		Demo.Deck.bAllowDiscardRecycle = false;
		if (bDodge) Demo.Deck.Entries[3].CardId = TEXT("CARD_DEMO_DODGE");
		Demo.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_STRIKE")).Damage = 2;
		if (!TestTrue(TEXT("加载演示定义"), HeroKillS22KernelTests::BindDemoHero(Demo, TEXT("HERO_DEMO_STRATEGIST"), Err))) return false;
		Demo.SeatLoadouts.Reset();
		auto& ArmorDef = Demo.LoadoutCatalog.CardsById.Add(ArmorKey);
		ArmorDef.CardId = ArmorKey;
		ArmorDef.Category = EHeroKillCardCategory::Equipment;
		ArmorDef.SubCategory = TEXT("Armor");
		ArmorDef.GrantedSkillId = TEXT("SK_TEST_ARMOR");
		auto& Defense = Demo.LoadoutCatalog.SkillsById.Add(ArmorDef.GrantedSkillId);
		Defense.SkillId = ArmorDef.GrantedSkillId;
		Defense.SourceCategory = EHeroKillSkillDefSource::Equipment;
		Defense.TriggerMode = EHeroKillSkillTriggerMode::Passive;
		Defense.Effects.Add(HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_DAMAGE_MOD"), TEXT("TakeDamageDelta"), -1));
		auto& WeaponDef = Demo.LoadoutCatalog.CardsById.FindChecked(Weapon);
		auto& Skill = Demo.LoadoutCatalog.SkillsById.FindChecked(WeaponDef.GrantedSkillId);
		Skill.TriggerMode = bIgnore ? EHeroKillSkillTriggerMode::Passive : EHeroKillSkillTriggerMode::MandatoryTrigger;
		Skill.ListenTiming = bIgnore ? TEXT("") : TEXT("AfterDealDamage");
		Skill.Cost.DiscardCount = 0;
		Skill.bEnabled = Defense.bEnabled = true;
		Skill.Effects.Reset();
		auto& Effect = Skill.Effects.AddDefaulted_GetRef();
		Effect.HandlerId = Handler;
		Effect.Params.Add(TEXT("JudgmentColor"), FHeroKillEffectParamValue::MakeString(TEXT("Black")));
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("装备局开局"), B.TryStart(Demo, Err))) { AddError(Err); return false; }
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			if (!TestTrue(TEXT("进入出牌"), HKLoadoutParity::AdvanceToPlay(B, Err))) return false;
			if (!TestTrue(TEXT("正式装备"), B.TryPlayEquipment(Seat, Seat + 1, Err))) return false;
			if (!TestTrue(TEXT("结束并换席"), B.TryEndPlay(Seat, Err) && B.TryAdvancePhase(Err) && B.TryAdvancePhase(Err))) return false;
		}
		if (!TestTrue(TEXT("回到攻击方"), HKLoadoutParity::AdvanceToPlay(B, Err))) return false;
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {3};
		if (bDodge)
		{
			if (!TestTrue(TEXT("发动防御对照"), B.TryBeginStrike(Attack, Ev, Err))) return false;
			auto Reply = HKLoadoutParity::Reply(B, true);
			Reply.ChosenEntityCardId = 4;
			if (!TestTrue(TEXT("交闪避开命中"), B.SubmitDecision(Reply, Err))) return false;
			TestEqual(TEXT("未受伤"), B.FindPlayer(1)->CurrentHp, 4);
			TestEqual(TEXT("未翻判定牌"), B.GetZones().GetDrawPile()[0], 8);
			TestEqual(TEXT("未弃装备"), B.GetZones().FindEntityCard(2)->Location.Zone, EHeroKillCardZone::Equipment);
			TestEqual(TEXT("防具仍生效"), B.GetAura(1).TakeDamage, -1);
			TestTrue(TEXT("交闪结清守恒"), !B.HasOpenRequest() && B.GetZones().VerifyConservation(Err));
			continue;
		}
		if (!TestTrue(TEXT("攻击与放弃防御"), B.TryBeginStrike(Attack, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err))) return false;
		TestEqual(TEXT("防具减伤与无视对照"), B.FindPlayer(1)->CurrentHp, bIgnore ? 2 : 3);
		TestEqual(TEXT("黑判实体去向"), B.GetZones().FindEntityCard(8)->Location.Zone,
			bIgnore || bDiscard ? EHeroKillCardZone::DrawPile : EHeroKillCardZone::DiscardPile);
		TestEqual(TEXT("黑判摸下一张"), B.GetZones().FindEntityCard(9)->Location.Zone,
			bIgnore || bDiscard ? EHeroKillCardZone::DrawPile : EHeroKillCardZone::Hand);
		TestEqual(TEXT("命中弃装"), B.GetZones().FindEntityCard(2)->Location.Zone,
			bDiscard ? EHeroKillCardZone::DiscardPile : EHeroKillCardZone::Equipment);
		TestEqual(TEXT("防具来源同步"), B.GetAura(1).TakeDamage, bDiscard ? 0 : -1);
		TestTrue(TEXT("结清守恒"), !B.HasOpenRequest() && B.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22StrategistTest, "HeroKill.S22.HERO_DEMO_STRATEGIST.OnceDrawAndTurnReset", HeroKillS22KernelTests::Flags)
bool FHeroKillS22StrategistTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS22KernelTests::MakeDeckConfig(2213ULL, {
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } });
	Cfg.bStartInPlayPhase = false;
	Cfg.BaseDrawPerTurn = 1;
	Cfg.Deck.bAllowDiscardRecycle = false;
	const TCHAR* Order[] = {TEXT("CARD_DEMO_PEACH"), TEXT("CARD_DEMO_DODGE"), TEXT("CARD_DEMO_STRIKE"),
		TEXT("CARD_DEMO_DODGE"), TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER"), TEXT("CARD_DEMO_PEACH"),
		TEXT("CARD_DEMO_STRIKE"), TEXT("CARD_DEMO_PEACH"), TEXT("CARD_DEMO_PEACH"), TEXT("CARD_DEMO_PEACH")};
	Cfg.Deck.Entries.Reset();
	for (const TCHAR* Name : Order)
	{
		FHeroKillDeckEntry Entry;
		Entry.CardId = Name;
		Entry.Suit = EHeroKillCardSuit::Heart;
		FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
		Entry.Count = 1;
		Cfg.Deck.Entries.Add(Entry);
	}
	Cfg.Deck.ExpectedTotalCount = UE_ARRAY_COUNT(Order);
	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("演武谋士真实装配"), HeroKillS22KernelTests::BindDemoHero(Cfg, TEXT("HERO_DEMO_STRATEGIST"), Err)
		&& K.TryStart(Cfg, Err) && HKLoadoutParity::AdvanceToPlay(K, Err))) { AddError(Err); return false; }
	const int32 CostCard = K.GetZones().GetHandCards(0)[0];
	TestEqual(TEXT("谋士自带技能数"), K.FindPlayer(0)->Hero.InnateSkillIds.Num(), 1);
	const auto* Initial = HKLoadoutParity::FindSource(K, 0, TEXT("SKILL_DEMO_ONCE_DRAW"));
	if (!TestNotNull(TEXT("初始蓄势实例"), Initial)) return false;
	const uint64 SourceId = Initial->SourceInstanceId;
	TestFalse(TEXT("蓄势拒绝他人目标"), K.TryActivateActiveSkill(0, TEXT("SKILL_DEMO_ONCE_DRAW"), {CostCard}, 1, Err));
	TestTrue(TEXT("拒绝后原费用保留"), K.GetZones().GetHandCards(0).Contains(CostCard));
	const int32 Top0 = K.GetZones().GetDrawPile()[0];
	const int32 Top1 = K.GetZones().GetDrawPile()[1];
	TestTrue(TEXT("本回合发动 1 次蓄势"), K.TryActivateActiveSkill(0, TEXT("SKILL_DEMO_ONCE_DRAW"), { CostCard }, 0, Err));
	TestTrue(TEXT("费用牌落入弃牌堆"), K.GetZones().GetDiscardPile().Contains(CostCard));
	TestTrue(TEXT("摸起牌堆顶 2 张"), K.GetZones().GetHandCards(0).Contains(Top0) && K.GetZones().GetHandCards(0).Contains(Top1));
	const int32 Refused = K.GetZones().GetHandCards(0)[0];
	TestFalse(TEXT("同回合第 2 次拒绝"), K.TryActivateActiveSkill(0, TEXT("SKILL_DEMO_ONCE_DRAW"), {Refused}, 0, Err));
	TestTrue(TEXT("拒绝后费用留手"), K.GetZones().GetHandCards(0).Contains(Refused));
	// 推进整轮回到席 0 下一回合出牌阶段，验证回合限次自动重置
	for (int32 Guard = 0; Guard < 24 && !(K.GetTurnNumber() >= 3 && K.GetTurnOwnerSeat() == 0 && K.GetPhase() == EHeroKillTurnPhase::Play); ++Guard)
	{
		if (K.GetPhase() == EHeroKillTurnPhase::Play) { TestTrue(TEXT("结束出牌"), K.TryEndPlay(K.GetTurnOwnerSeat(), Err)); }
		else if (K.GetPhase() == EHeroKillTurnPhase::Discard)
		{
			const int32 Act = K.GetTurnOwnerSeat();
			const TArray<int32>& H = K.GetZones().GetHandCards(Act);
			const int32 Lim = K.FindPlayer(Act)->CurrentHp;
			if (H.Num() > Lim)
			{
				TArray<int32> D; for (int32 k = 0; k < H.Num() - Lim; ++k) D.Add(H[k]);
				TestTrue(TEXT("弃牌"), K.TryDiscardForTurn(Act, D, Err));
			}
			TestTrue(TEXT("推进"), K.TryAdvancePhase(Err));
		}
		else { TestTrue(TEXT("推进"), K.TryAdvancePhase(Err)); }
	}
	const auto* Reset = HKLoadoutParity::FindSource(K, 0, TEXT("SKILL_DEMO_ONCE_DRAW"));
	if (!TestNotNull(TEXT("蓄势实例保留"), Reset)) return false;
	TestEqual(TEXT("跨回合实例号保持"), Reset->SourceInstanceId, SourceId);
	TestEqual(TEXT("回合归零"), Reset->UsedThisTurn, 0);
	TestEqual(TEXT("整局保留"), Reset->UsedThisMatch, 1);
	TestTrue(TEXT("下一回合重置后可再次发动蓄势"), K.TryActivateActiveSkill(0, TEXT("SKILL_DEMO_ONCE_DRAW"), { K.GetZones().GetHandCards(0)[0] }, 0, Err));
	// 验证跨回合后整局累计计次保留为 2（而非随回合清零）
	const FHKSourceInstance* OnceSrc = HKLoadoutParity::FindSource(K, 0, TEXT("SKILL_DEMO_ONCE_DRAW"));
	if (OnceSrc)
	{
		TestEqual(TEXT("跨回合后整局计次保留为 2"), OnceSrc->UsedThisMatch, 2);
	}
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22VanguardTest, "HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical", HeroKillS22KernelTests::Flags)
bool FHeroKillS22VanguardTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS22KernelTests::MakeDeckConfig(2214ULL, {
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond } });
	FHKSourceRegistrationSpec RedConv;
	RedConv.OwnerSeat = 0; RedConv.SkillId = TEXT("SKILL_DEMO_CONVERT_STRIKE"); RedConv.HandlerId = TEXT("EFF_CONV");
	RedConv.Channel = EHKSourceChannel::Active; RedConv.bAllowVirtualConvert = true;
	RedConv.MinBackingCards = 1; RedConv.MaxBackingCards = 1; RedConv.RequiredBackingColor = EHeroKillCardColor::Red;
	RedConv.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive }; RedConv.AllowedAuthRoles = { EHKCardRole::Strike };
	Cfg.AuthSources.Add(RedConv);
	// 先锋暴击增伤监听（可选确认分支：H02 伤害 +1，可确认或放弃，且支持禁用恢复）
	FHKFlowListenerSpec Crit;
	Crit.Registration.Category = EHKSourceCategory::Innate; Crit.Registration.OwnerSeat = 0;
	Crit.Registration.SkillId = TEXT("SKILL_DEMO_CRITICAL"); Crit.Registration.HandlerId = TEXT("EFF_MODIFY_DAMAGE");
	Crit.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource; Crit.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Crit.Registration.ListenMoment = EHKAtomicMoment::H02; Crit.Registration.bMandatory = false; Crit.bAskConfirm = true;
	Crit.Action = EHKFlowListenerAction::ModifyDamageDelta; Crit.IntParam = 1;
	Cfg.Listeners.Add(Crit);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	uint64 ConvId = 0ULL, CritId = 0ULL; uint32 ConvGen = 0U;
	for (const FHKSourceInstance& I : K.GetRegistry().GetAllInstances())
	{
		if (I.Spec.SkillId == TEXT("SKILL_DEMO_CONVERT_STRIKE")) { ConvId = I.SourceInstanceId; ConvGen = I.SourceGeneration; }
		else if (I.Spec.SkillId == TEXT("SKILL_DEMO_CRITICAL")) { CritId = I.SourceInstanceId; }
	}
	int32 RedCard = FHeroKillEntityCard::InvalidEntityCardId, BlackCard = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : K.GetZones().GetHandCards(0))
	{
		const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId);
		if (C && C->GetColor() == EHeroKillCardColor::Red && RedCard == FHeroKillEntityCard::InvalidEntityCardId) RedCard = CId;
		if (C && C->GetColor() == EHeroKillCardColor::Black && BlackCard == FHeroKillEntityCard::InvalidEntityCardId) BlackCard = CId;
	}
	// 1. 黑牌拒绝转化
	FHKStrikeActionInput BadBlack; BadBlack.AttackerSeat = 0; BadBlack.BackingCardIds = { BlackCard }; BadBlack.TargetSeats = { 1 };
	BadBlack.SourceKey = TEXT("SKILL_DEMO_CONVERT_STRIKE"); BadBlack.SourceInstanceId = ConvId; BadBlack.SourceGeneration = ConvGen;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("禁用化杀"), K.TryDisableSourceByToken(ConvId, TEXT("DIS_CONVERT"), Err));
	FHKStrikeActionInput Disabled = BadBlack;
	Disabled.BackingCardIds = {RedCard};
	const auto SeqBefore = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("禁用期红牌也不能化杀"), K.TryBeginStrike(Disabled, Ev, Err));
	TestEqual(TEXT("禁用无移牌"), K.GetZones().GetLastMoveSeq(), SeqBefore);
	TestTrue(TEXT("恢复化杀"), K.TryEnableSourceByToken(ConvId, TEXT("DIS_CONVERT"), Err));
	TestFalse(TEXT("黑牌拒绝走红牌转化杀"), K.TryBeginStrike(BadBlack, Ev, Err));

	// 2. 红牌转化杀命中 -> 确认暴击分支扣 2 血
	FHKStrikeActionInput In = BadBlack; In.BackingCardIds = { RedCard };
	TestTrue(TEXT("红牌转化杀成功"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("放弃闪进入暴击确认"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("先问暴击确认再扣血"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	TestEqual(TEXT("确认前目标尚未扣血"), K.FindPlayer(1)->CurrentHp, 4);
	TestTrue(TEXT("确认暴击扣 2 血"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("红牌转化杀+确认暴击共扣 2 血"), K.FindPlayer(1)->CurrentHp, 2);

	// 3. 禁用暴击后不询问仅扣 1 血，恢复启用后再次可问
	TestTrue(TEXT("禁用暴击来源"), CritId != 0ULL && K.TryDisableSourceByToken(CritId, TEXT("DIS_CRIT"), Err));
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	TestTrue(TEXT("禁用期伤害不弹窗仅扣 1 血"), K.TryBeginDamage(Dmg, Ev, Err));
	TestFalse(TEXT("禁用期无暴击确认窗"), K.HasOpenRequest());
	TestEqual(TEXT("禁用期仅扣 1 血"), K.FindPlayer(1)->CurrentHp, 1);
	TestTrue(TEXT("恢复启用暴击来源"), K.TryEnableSourceByToken(CritId, TEXT("DIS_CRIT"), Err));
	for (auto Force : {EHeroKillPermyriadForce::Success, EHeroKillPermyriadForce::Fail})
	{
		auto Demo = HeroKillS22KernelTests::MakeDeckConfig(22001, {
			{ TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart }, { TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Spade }, { TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart }, { TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart }, { TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Spade }
		}, 2, false);
		Demo.BattleSeed = 7913;
		Demo.BaseDrawPerTurn = 1;
		Demo.Deck.bAllowDiscardRecycle = false;
		if (!TestTrue(TEXT("装配演武先锋"), HeroKillS22KernelTests::BindDemoHero(Demo, TEXT("HERO_DEMO_VANGUARD"), Err))) return false;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("先锋进入出牌"), B.TryStart(Demo, Err) && HKLoadoutParity::AdvanceToPlay(B, Err))) { AddError(Err); return false; }
		const auto* Convert = HKLoadoutParity::FindSource(B, 0, TEXT("SKILL_DEMO_CONVERT_STRIKE"));
		const auto* Critical = HKLoadoutParity::FindSource(B, 0, TEXT("SKILL_DEMO_PROB_EXTRA_DMG"));
		if (!TestTrue(TEXT("自带化杀与暴击"), Convert && Critical)) return false;
		TestEqual(TEXT("先锋自带技能数"), B.FindPlayer(0)->Hero.InnateSkillIds.Num(), 2);
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.SourceKey = Convert->Spec.SkillId;
		Strike.SourceInstanceId = Convert->SourceInstanceId;
		Strike.SourceGeneration = Convert->SourceGeneration;
		Strike.TargetSeats = {1};
		Strike.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
		Strike.BackingCardIds = {B.GetZones().GetHandCards(0)[1]};
		const auto MoveBeforeBad = B.GetZones().GetLastMoveSeq();
		const auto BudgetBeforeBad = B.GetBudget().UsedCount;
		const auto RngBeforeBad = B.GetRng();
		TestFalse(TEXT("黑牌拒绝"), B.TryBeginStrike(Strike, Ev, Err));
		TestTrue(TEXT("黑牌留手"), B.GetZones().GetHandCards(0).Contains(Strike.BackingCardIds[0]));
		Strike.BackingCardIds = {B.GetZones().GetHandCards(0)[0]};
		TestTrue(TEXT("禁用化杀"), B.TryDisableSourceByToken(Convert->SourceInstanceId, TEXT("LOCK"), Err));
		TestFalse(TEXT("禁用拒绝"), B.TryBeginStrike(Strike, Ev, Err));
		TestEqual(TEXT("拒绝期间无移牌"), B.GetZones().GetLastMoveSeq(), MoveBeforeBad);
		TestEqual(TEXT("拒绝期间无预算消耗"), B.GetBudget().UsedCount, BudgetBeforeBad);
		TestEqual(TEXT("拒绝期间无出杀计次"), B.GetStrikesUsedThisTurn(), 0);
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
			TestEqual(TEXT("拒绝期间无抽样"), B.GetRng().GetStreamConsumedDraws(Stream), RngBeforeBad.GetStreamConsumedDraws(Stream));
		TestTrue(TEXT("恢复化杀"), B.TryEnableSourceByToken(Convert->SourceInstanceId, TEXT("LOCK"), Err));
		if (!TestTrue(TEXT("红牌出杀并放弃闪"), B.TryBeginStrike(Strike, Ev, Err)
			&& B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err))) { AddError(Err); return false; }
		TestEqual(TEXT("询问暴击来源"), B.GetOpenRequest().PromptKey, Critical->Spec.SkillId);
		TestEqual(TEXT("确认前零伤"), B.FindPlayer(1)->CurrentHp, 4);
		B.TestOnly_ForceNextLoadoutRoll(Force);
		TestTrue(TEXT("确认暴击"), B.SubmitDecision(HKLoadoutParity::Reply(B, true), Err));
		const auto& Rolls = B.GetProbabilityRuntime().GetRecords();
		if (!TestEqual(TEXT("一次判定"), Rolls.Num(), 1)) return false;
		TestEqual(TEXT("真实暴击阈值"), Rolls[0].FinalThreshold, 3500);
		TestTrue(TEXT("强制样本单列不入自然分母"), Rolls[0].bForced && !Rolls[0].bNatural
			&& Rolls[0].SkillDrawsAfter == Rolls[0].SkillDrawsBefore);
		FHeroKillFunnelKey CritKey;
		CritKey.SourceId = Critical->Spec.SkillId; CritKey.Level = 1;
		CritKey.JudgmentUnit = TEXT("PerCard"); CritKey.FinalThreshold = 3500;
		TestEqual(TEXT("强制样本下自然触发率显示无有效判定"), B.GetProbabilityRuntime().GetFunnel().FormatNaturalRate(CritKey), TEXT("无有效判定"));
		TestEqual(TEXT("加伤分支"), B.FindPlayer(1)->CurrentHp, Force == EHeroKillPermyriadForce::Success ? 2 : 3);
		TestTrue(TEXT("底牌弃置且清栈"), B.GetZones().GetDiscardPile().Contains(Strike.BackingCardIds[0]) && !B.HasOpenRequest());
		TestEqual(TEXT("帧栈清空"), B.GetFrameStackDepth(), 0);
		TestEqual(TEXT("暴击计次"), Critical->UsedThisMatch, 1);
		TestTrue(TEXT("先锋局守恒"), B.GetZones().VerifyConservation(Err));
	}
	// 4. 真实演武先锋暴击禁用期间不询问仅扣 1 血，恢复启用后再次询问暴击确认。
	{
		auto Demo = HeroKillS22KernelTests::MakeDeckConfig(22002, {
			{ TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart }, { TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart }, { TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart }, { TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Spade }
		}, 2, false);
		Demo.BattleSeed = 7914; Demo.BaseDrawPerTurn = 1; Demo.Deck.bAllowDiscardRecycle = false;
		if (!TestTrue(TEXT("装配真实演武先锋禁用局"), HeroKillS22KernelTests::BindDemoHero(Demo, TEXT("HERO_DEMO_VANGUARD"), Err))) return false;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("真实先锋进入出牌"), B.TryStart(Demo, Err) && HKLoadoutParity::AdvanceToPlay(B, Err))) { AddError(Err); return false; }
		const auto* RealCrit = HKLoadoutParity::FindSource(B, 0, TEXT("SKILL_DEMO_PROB_EXTRA_DMG"));
		if (!TestNotNull(TEXT("真实暴击来源"), RealCrit)) return false;
		TestTrue(TEXT("禁用真实暴击"), B.TryDisableSourceByToken(RealCrit->SourceInstanceId, TEXT("LOCK_CRIT"), Err));
		FHKDamageInput RealDmg; RealDmg.SourceSeat = 0; RealDmg.TargetSeat = 1; RealDmg.BaseAmount = 1; RealDmg.Category = EHKDamageCategory::Strike;
		TestTrue(TEXT("禁用期伤害不询问"), B.TryBeginDamage(RealDmg, Ev, Err));
		TestFalse(TEXT("禁用期无暴击确认窗"), B.HasOpenRequest());
		TestEqual(TEXT("禁用期仅扣 1 血"), B.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("禁用期零判定记录"), B.GetProbabilityRuntime().GetRecords().Num(), 0);
		TestTrue(TEXT("恢复真实暴击"), B.TryEnableSourceByToken(RealCrit->SourceInstanceId, TEXT("LOCK_CRIT"), Err));
		TestTrue(TEXT("恢复期伤害再次询问暴击"), B.TryBeginDamage(RealDmg, Ev, Err));
		TestTrue(TEXT("恢复后弹出暴击确认"), B.HasOpenRequest() && B.GetOpenRequest().PromptKey == RealCrit->Spec.SkillId);
		TestEqual(TEXT("确认前仍为 3 血"), B.FindPlayer(1)->CurrentHp, 3);
		TestTrue(TEXT("放弃暴击仅扣 1 血"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
		TestEqual(TEXT("放弃暴击后为 2 血"), B.FindPlayer(1)->CurrentHp, 2);
		TestEqual(TEXT("放弃暴击零判定记录"), B.GetProbabilityRuntime().GetRecords().Num(), 0);
		TestTrue(TEXT("禁用恢复局守恒"), B.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
