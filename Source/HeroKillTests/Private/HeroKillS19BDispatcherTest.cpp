// 版权与工程归属：HeroKill
// 职责：Step 19B 示范牌分发与无懈、数据驱动参数消费、救援/回血与选牌边界测试（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "StaticData/HeroKillGameDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS19BDispTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S19BD"); Cfg.Deck.Name = TEXT("S19B 分发牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		// 轮流发牌：席0得 idx 0(杀),2(药),4(无中)；席1得 idx 1(闪),3(无懈),5(其他)
		const TCHAR* Ids[] = { TEXT("CARD_STRIKE"), TEXT("CARD_DODGE"), TEXT("CARD_PEACH"), TEXT("CARD_NULLIFY"), TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER") };
		Cfg.OpeningCardsPerSeat = 3;
		for (int32 i = 0; i < UE_ARRAY_COUNT(Ids); ++i)
		{
			FHeroKillDeckEntry E; E.CardId = Ids[i]; E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
	static FHKBattleFlowStartConfig Demo(const TMap<FString, FHeroKillCardDefinition>& Cards,
		const TMap<FString, FHeroKillSkillDefinition>& Skills, uint64 Id, const TArray<FString>& Order)
	{
		auto Config = MakeConfig(Id);
		Config.LoadoutCatalog.CardsById = Cards;
		Config.LoadoutCatalog.SkillsById = Skills;
		Config.bStartInPlayPhase = false;
		Config.OpeningCardsPerSeat = 2;
		Config.BaseDrawPerTurn = 1;
		for (int32 i = 0; i < Config.Deck.Entries.Num(); ++i)
			Config.Deck.Entries[i].CardId = Order.IsValidIndex(i) ? Order[i] : TEXT("CARD_DEMO_STRIKE");
		return Config;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19BDispTenCardsTest, "HeroKill.S19B.Dispatcher.AllTenDemoCardsAndNullify", HeroKillS19BDispTests::Flags)
bool FHeroKillS19BDispTenCardsTest::RunTest(const FString& Parameters)
{
	const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
		FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData")), FHeroKillDataBatchRequest());
	if (!TestTrue(TEXT("读取演示快照"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) return false;
	const FString Strike = TEXT("CARD_DEMO_STRIKE");
	const FString Dodge = TEXT("CARD_DEMO_DODGE");
	const FString Peach = TEXT("CARD_DEMO_PEACH");
	const FString Draw = TEXT("CARD_DEMO_DRAW_TWO");
	const FString Discard = TEXT("CARD_DEMO_DISCARD_ONE");
	const FString Steal = TEXT("CARD_DEMO_STEAL_ONE");
	const FString Delay = TEXT("CARD_DEMO_DELAY_SKIP");
	const FString Judge = TEXT("CARD_DEMO_JUDGMENT_DRAW");
	const FString Horse = TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS");
	const FString Weapon = TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER");
	FString Error;
	uint64 Event = 0;
	{
		auto Config = HeroKillS19BDispTests::Demo(Loaded.Snapshot->CardsById, Loaded.Snapshot->SkillsById,
			19201, {Strike, Dodge, Peach, Peach, Dodge});
		Config.Seats[0].InitialHp = 3;
		Config.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("基础局开局"), B.TryStart(Config, Error) && HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {5};
		Attack.EffectiveCardId = Dodge;
		TestFalse(TEXT("出牌阶段不能出闪"), B.TryBeginStrike(Attack, Event, Error));
		TestTrue(TEXT("回复牌生效"), B.TryPlayPeachCard(0, 3, {0}, Error));
		TestEqual(TEXT("回复到四血"), B.FindPlayer(0)->CurrentHp, 4);
		Attack.BackingCardIds = {1};
		Attack.EffectiveCardId = Strike;
		if (!TestTrue(TEXT("杀挂起防御"), B.TryBeginStrike(Attack, Event, Error)
			&& B.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeDodge)) return false;
		if (!TestTrue(TEXT("放弃后目标求药"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error)
			&& B.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue && B.GetOpenRequest().ResponderSeat == 1)) return false;
		auto Rescue = HKLoadoutParity::Reply(B, true);
		Rescue.ChosenEntityCardId = 4;
		TestTrue(TEXT("自救"), B.SubmitDecision(Rescue, Error));
		TestEqual(TEXT("自救后一血"), B.FindPlayer(1)->CurrentHp, 1);
		TestTrue(TEXT("清栈"), B.GetFrameStackDepth() == 0 && !B.HasOpenRequest());
		TestTrue(TEXT("基础局守恒"), B.GetZones().VerifyConservation(Error));
	}
	{
		const TArray<FString> Order = {Draw, Strike, Discard, Dodge, Steal, Peach, Delay, Strike, Judge, Horse,
			Weapon, Strike, Peach, Dodge, Dodge, Strike, Strike};
		auto Config = HeroKillS19BDispTests::Demo(Loaded.Snapshot->CardsById, Loaded.Snapshot->SkillsById, 19202, Order);
		Config.OpeningCardsPerSeat = 4;
		Config.BaseDrawPerTurn = 2;
		for (int32 i = 8; i < Order.Num(); ++i)
		{
			auto Entry = Config.Deck.Entries[0];
			Entry.CardId = Order[i];
			Config.Deck.Entries.Add(Entry);
			++Config.Deck.ExpectedTotalCount;
		}
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("锦囊局开局"), B.TryStart(Config, Error) && HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
		auto Play = [&](int32 Id, const FString& Key)
		{
			FHKTrickActionInput Trick;
			Trick.ActorSeat = 0;
			Trick.BackingCardIds = {Id};
			Trick.EffectiveCardId = Key;
			Trick.TargetSeats = {Id == 1 ? 0 : 1};
			Trick.Kind = Id == 1 ? EHKTrickKind::NormalDraw : EHKTrickKind::NormalDiscardOrSteal;
			Trick.Amount = Id == 1 ? 2 : 1;
			if (!B.TryBeginTrick(Trick, Event, Error)) return false;
			while (B.HasOpenRequest() && B.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
				if (!B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error)) return false;
			return true;
		};
		if (!TestTrue(TEXT("无中生有"), Play(1, Draw))) return false;
		TestEqual(TEXT("摸二净增一"), B.GetZones().GetHandCards(0).Num(), 7);
		TestTrue(TEXT("无中生有底牌入弃堆"), B.GetZones().GetDiscardPile().Contains(1));
		if (!TestTrue(TEXT("过拆"), Play(3, Discard) && B.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect)) return false;
		const auto Options = B.GetOpenRequest().Options;
		if (!TestEqual(TEXT("四个盲选项"), Options.Num(), 4)) return false;
		for (const auto& Option : Options)
			TestTrue(TEXT("暗手不公开实体"), Option.Zone == EHeroKillCardZone::Hand && Option.OpaqueToken > 0
				&& Option.PublicEntityCardId == FHeroKillEntityCard::InvalidEntityCardId);
		auto Pick = HKLoadoutParity::Reply(B, true);
		Pick.ChosenToken = Options[0].OpaqueToken;
		Pick.ChosenEntityCardId = 4;
		TestFalse(TEXT("令牌与实体冲突"), B.SubmitDecision(Pick, Error));
		Pick.ChosenEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
		Pick.ChosenToken = Options.Last().OpaqueToken + 1;
		TestFalse(TEXT("越界令牌拒绝"), B.SubmitDecision(Pick, Error));
		TestEqual(TEXT("拒绝不扣目标手牌"), B.GetZones().GetHandCards(1).Num(), 4);
		Pick.ChosenToken = Options[0].OpaqueToken;
		if (!TestTrue(TEXT("弃置实体二"), B.SubmitDecision(Pick, Error) && B.GetZones().GetDiscardPile().Contains(2))) return false;
		if (!TestTrue(TEXT("顺牵"), Play(5, Steal) && B.HasOpenRequest() && !B.GetOpenRequest().Options.IsEmpty())) return false;
		Pick = HKLoadoutParity::Reply(B, true);
		Pick.ChosenToken = B.GetOpenRequest().Options[0].OpaqueToken;
		TestTrue(TEXT("转入实体四"), B.SubmitDecision(Pick, Error) && B.GetZones().GetHandCards(0).Contains(4));
		const int32 Hand = B.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("观星判"), B.TryPlayJudgmentDrawCard(0, 9, {0}, Event, Error) && HKLoadoutParity::DeclineAll(B, Error));
		TestEqual(TEXT("判定摸二"), B.GetZones().GetHandCards(0).Num(), Hand + 1);
		TestTrue(TEXT("装马和武器"), B.TryPlayEquipment(0, 10, Error) && B.TryPlayEquipment(0, 11, Error));
		TestEqual(TEXT("攻马修正"), B.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::OffensiveHorse), 10);
		TestEqual(TEXT("武器实体"), B.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), 11);
		TestEqual(TEXT("攻马进攻距离修正 -1"), B.TestOnly_GetEquipRules().FindChecked(Horse).OffensiveDistanceDelta, -1);
		int32 Range = 0;
		int32 Remaining = 0;
		bool bUnlimited = false;
		FHKPrecheckService::QueryAttackRangeAndStrikeQuota(B.GetZones(), B.TestOnly_GetEquipRules(), 0, {}, 1, 0, Range, bUnlimited, Remaining);
		TestEqual(TEXT("演示武器射程"), Range, 2);
		TestTrue(TEXT("延时落入目标判定区"), B.TryPlaceDelayedTrick(0, 1, 7, Delay, false, Error)
			&& B.GetZones().GetJudgmentCards(1).Contains(7));
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Error));
	}
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HeroKillS19BDispTests::MakeConfig(19401ULL), Err))) return false;
	// 出杀 + 出闪抵消
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("示范杀"), K.TryBeginStrike(In, Ev, Err));
	FHKFlowDecisionSubmission Def = HKLoadoutParity::Reply(K, true); Def.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("示范闪抵消"), K.SubmitDecision(Def, Err));
	TestEqual(TEXT("无伤"), K.FindPlayer(1)->CurrentHp, 4);
	// 无中生有 + 无懈抵消（席 0 手牌为 药/无中，取无中；席 1 剩无懈）
	const int32 DrawTrickId = K.GetZones().GetHandCards(0)[1];
	FHKTrickActionInput TIn; TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDraw; TIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	TIn.BackingCardIds = { DrawTrickId }; TIn.TargetSeats = { 0 }; TIn.Amount = 2;
	TestTrue(TEXT("示范锦囊"), K.TryBeginTrick(TIn, Ev, Err));
	const auto AfterPayment = K.GetZones().GetHandCards(0);
	bool bNullSent = false;
	while (K.HasOpenRequest())
	{
		if (!bNullSent && K.GetOpenRequest().ResponderSeat == 1)
		{
			FHKFlowDecisionSubmission NSub = HKLoadoutParity::Reply(K, true); NSub.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
			TestTrue(TEXT("席 1 无懈抵消"), K.SubmitDecision(NSub, Err));
			bNullSent = true;
		}
		else
		{
			TestTrue(TEXT("其余放弃无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
	}
	TestTrue(TEXT("无懈生效"), K.WasLastNullifyNegated());
	TestEqual(TEXT("抵消后不再摸牌"), K.GetZones().GetHandCards(0), AfterPayment);
	TestFalse(TEXT("已支付锦囊不在手牌"), AfterPayment.Contains(DrawTrickId));
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19BDispParamsTest, "HeroKill.S19B.Dispatcher.DataDrivenParamConsumption", HeroKillS19BDispTests::Flags)
bool FHeroKillS19BDispParamsTest::RunTest(const FString& Parameters)
{
	const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
		FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData")), FHeroKillDataBatchRequest());
	if (!TestTrue(TEXT("加载默认演示数据"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) return false;
	const FString Strike = TEXT("CARD_DEMO_STRIKE");
	const FString Draw = TEXT("CARD_DEMO_DRAW_TWO");
	const FString Weapon = TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER");
	const FString Horse = TEXT("CARD_TEST_DEF_MOUNT");
	const FString Dodge = TEXT("CARD_DEMO_DODGE");
	FString Error;
	uint64 Event = 0;
	for (int32 Value : {1, 2})
	{
		auto Config = HeroKillS19BDispTests::Demo(Loaded.Snapshot->CardsById, Loaded.Snapshot->SkillsById, 19210 + Value, {Strike, Dodge});
		Config.LoadoutCatalog.CardsById[Strike].Effects[0].Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(Value));
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("伤害局开局"), B.TryStart(Config, Error) && HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {1};
		Attack.EffectiveCardId = Strike;
		if (!TestTrue(TEXT("出杀并放弃防御"), B.TryBeginStrike(Attack, Event, Error) && HKLoadoutParity::DeclineAll(B, Error))) return false;
		TestEqual(TEXT("按牌定义扣血"), B.FindPlayer(1)->CurrentHp, 4 - Value);
		TestEqual(TEXT("仅有一笔伤害"), B.CountFactsByMoment(EHKAtomicMoment::H01), 1);
	}
	for (int32 Value : {2, 3})
	{
		auto Config = HeroKillS19BDispTests::Demo(Loaded.Snapshot->CardsById, Loaded.Snapshot->SkillsById, 19220 + Value, {Draw, Dodge});
		Config.LoadoutCatalog.CardsById[Draw].Effects[0].Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(Value));
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("摸牌局开局"), B.TryStart(Config, Error) && HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
		const int32 Before = B.GetZones().GetHandCards(0).Num();
		FHKTrickActionInput Trick;
		Trick.ActorSeat = 0;
		Trick.TargetSeats = {0};
		Trick.BackingCardIds = {1};
		Trick.EffectiveCardId = Draw;
		Trick.Kind = EHKTrickKind::NormalDraw;
		Trick.Amount = Value;
		if (!TestTrue(TEXT("摸牌锦囊"), B.TryBeginTrick(Trick, Event, Error) && HKLoadoutParity::DeclineAll(B, Error))) return false;
		TestEqual(TEXT("按定义实际摸牌"), B.GetZones().GetHandCards(0).Num(), Before - 1 + Value);
		TestEqual(TEXT("牌顶差值"), B.GetZones().GetDrawPile().Num(), 3 - Value);
	}
	for (int32 Range : {1, 2})
	{
		auto Config = HeroKillS19BDispTests::Demo(Loaded.Snapshot->CardsById, Loaded.Snapshot->SkillsById, 19230 + Range, {Weapon, Horse, Strike, Dodge});
		auto& Cards = Config.LoadoutCatalog.CardsById;
		auto Mount = Cards[TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS")];
		Mount.CardId = Horse;
		Mount.SubCategory = TEXT("DefensiveMount");
		Mount.Effects[0].Params.Add(TEXT("DistanceDelta"), FHeroKillEffectParamValue::MakeInt(1));
		Cards.Add(Horse, Mount);
		Cards[Weapon].Effects[0].Params.Add(TEXT("AttackRange"), FHeroKillEffectParamValue::MakeInt(Range));
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("装备局开局"), B.TryStart(Config, Error) && HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
		for (int32 Seat : {0, 1})
		{
			if (!TestTrue(TEXT("轮流装入武器及防御马"), B.TryPlayEquipment(Seat, Seat + 1, Error)
				&& B.TryEndPlay(Seat, Error) && B.TryAdvancePhase(Error) && B.TryAdvancePhase(Error)
				&& HKLoadoutParity::AdvanceToPlay(B, Error))) { AddError(Error); return false; }
		}
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {3};
		Attack.EffectiveCardId = Strike;
		const auto Before = B.GetZones().GetLastMoveSeq();
		TestEqual(TEXT("防御马距离二的射程边界"), B.TryBeginStrike(Attack, Event, Error), Range == 2);
		if (Range == 1) TestEqual(TEXT("超距不移牌"), B.GetZones().GetLastMoveSeq(), Before);
		else
		{
			TestTrue(TEXT("射程足够进入防御"), B.HasOpenRequest() && B.GetOpenRequest().ResponderSeat == 1);
			TestTrue(TEXT("放弃防御结清"), HKLoadoutParity::DeclineAll(B, Error));
			TestEqual(TEXT("命中一次"), B.FindPlayer(1)->CurrentHp, 3);
			TestTrue(TEXT("底牌结清"), B.GetZones().GetSettlementPile().IsEmpty()
				&& B.GetZones().GetDiscardPile().Contains(Attack.BackingCardIds[0]));
		}
	}
	FHKBattleFlowStartConfig Cfg = HeroKillS19BDispTests::MakeConfig(19402ULL);
	FHKCardEffectParamOverride HealTwo; HealTwo.bEnabled = true; HealTwo.Heal = 2;
	Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_PEACH"), HealTwo);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	TestTrue(TEXT("降血至 1"), K.TestOnly_SetSeatHp(0, 1, Err));
	TestTrue(TEXT("数据驱动药牌回复 2 点"), K.TryPlayPeachCard(0, K.GetZones().GetHandCards(0)[1], { 0 }, Err));
	TestEqual(TEXT("体力从 1 回至 3"), K.FindPlayer(0)->CurrentHp, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS19BDispRescueEdgeTest, "HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases", HeroKillS19BDispTests::Flags)
bool FHeroKillS19BDispRescueEdgeTest::RunTest(const FString& Parameters)
{
	const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
		FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData")), FHeroKillDataBatchRequest());
	if (!TestTrue(TEXT("加载演示快照"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) return false;
	const FString Strike = TEXT("CARD_DEMO_STRIKE");
	const FString Peach = TEXT("CARD_DEMO_PEACH");
	const FString Dodge = TEXT("CARD_DEMO_DODGE");
	const FString Draw = TEXT("CARD_DEMO_DRAW_TWO");
	const FString Horse = TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS");
	const FString Discard = TEXT("CARD_DEMO_DISCARD_ONE");
	const FString Invalid = TEXT("CARD_TEST_BAD_PEACH");
	const FString Big = TEXT("CARD_TEST_BIG_PEACH");
	FString Error;
	uint64 Event = 0;
	{
		auto Setup = HeroKillS19BDispTests::Demo(Loaded.Snapshot->CardsById, Loaded.Snapshot->SkillsById, 19240, {Dodge, Strike, Draw, Strike, Horse});
		Setup.LoadoutCatalog.CardsById[Draw].bEnabled = false;
		Setup.LoadoutCatalog.CardsById.Remove(Horse);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("守门局开局"), B.TryStart(Setup, Error) && HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
		const auto Hand = B.GetZones().GetHandCards(0);
		const auto Before = B.GetZones().GetLastMoveSeq();
		const auto Rng = B.GetRng();
		const auto InputBefore = B.GetDiagnostic().InputSequence;
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {1};
		Attack.EffectiveCardId = Dodge;
		TestFalse(TEXT("主动打闪拒绝"), B.TryBeginStrike(Attack, Event, Error));
		TestFalse(TEXT("闪不能成为合法攻击意图"), B.TrySetStrikeIntent(Attack, Error));
		FHKTrickActionInput Trick;
		Trick.ActorSeat = 0;
		Trick.TargetSeats = {0};
		Trick.BackingCardIds = {3};
		Trick.EffectiveCardId = Draw;
		Trick.Kind = EHKTrickKind::NormalDraw;
		Trick.Amount = 2;
		TestFalse(TEXT("禁用定义拒绝"), B.TryBeginTrick(Trick, Event, Error));
		TestFalse(TEXT("缺少装备定义拒绝"), B.TryPlayEquipment(0, 5, Error));
		TestEqual(TEXT("手牌不变"), B.GetZones().GetHandCards(0), Hand);
		TestEqual(TEXT("未移牌"), B.GetZones().GetLastMoveSeq(), Before);
		TestEqual(TEXT("不扣次数"), B.GetStrikesUsedThisTurn(), 0);
		TestEqual(TEXT("拒绝不追加输入序列"), B.GetDiagnostic().InputSequence, InputBefore);
		TestFalse(TEXT("无请求"), B.HasOpenRequest());
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
			TestEqual(TEXT("拒绝无抽样"), B.GetRng().GetStreamConsumedDraws(Stream), Rng.GetStreamConsumedDraws(Stream));
	}
	for (bool bMulti : {false, true})
	{
		auto Setup = HeroKillS19BDispTests::Demo(Loaded.Snapshot->CardsById, Loaded.Snapshot->SkillsById, bMulti ? 19242 : 19241, {Strike, bMulti ? Peach : Invalid, Strike, bMulti ? Big : Peach});
		auto& Definitions = Setup.LoadoutCatalog.CardsById;
		auto Variant = Definitions[Peach];
		Variant.CardId = bMulti ? Big : Invalid;
		Variant.Effects[0].Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(bMulti ? 5 : 0));
		Definitions.Add(Variant.CardId, Variant);
		Definitions[Strike].Effects[0].Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(bMulti ? 2 : 1));
		Definitions[Peach].Effects[0].Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(bMulti ? 1 : 2));
		Setup.Seats[1].MaxHp = bMulti ? 3 : 4;
		Setup.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("救援局开局"), B.TryStart(Setup, Error) && HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
		FHKStrikeActionInput Attack;
		Attack.AttackerSeat = 0;
		Attack.TargetSeats = {1};
		Attack.BackingCardIds = {1};
		Attack.EffectiveCardId = Strike;
		if (!TestTrue(TEXT("出杀并放弃闪"), B.TryBeginStrike(Attack, Event, Error)
			&& B.SubmitDecision(HKLoadoutParity::Reply(B, false), Error))) return false;
		TestEqual(TEXT("濒死血量"), B.FindPlayer(1)->CurrentHp, bMulti ? -1 : 0);
		if (!TestTrue(TEXT("只询问同阵营"), B.HasOpenRequest() && B.GetOpenRequest().ResponderSeat == 1)) return false;
		auto First = HKLoadoutParity::Reply(B, true);
		First.ChosenEntityCardId = 2;
		const auto Hand = B.GetZones().GetHandCards(1);
		const auto Seq = B.GetOpenRequest().RequestSeq;
		const auto Used = B.GetBudget().UsedCount;
		if (bMulti)
		{
			if (!TestTrue(TEXT("第一次回复"), B.SubmitDecision(First, Error))) return false;
			TestEqual(TEXT("仍为零血"), B.FindPlayer(1)->CurrentHp, 0);
			TestEqual(TEXT("伤后尚未派发"), B.CountFactsByMoment(EHKAtomicMoment::H08), 0);
			if (!TestTrue(TEXT("再次询问"), B.HasOpenRequest() && B.GetOpenRequest().RequestSeq > Seq)) return false;
		}
		else
		{
			const auto DiscardBefore = B.GetZones().GetDiscardPile();
			const auto RngBefore = B.GetRng();
			TestFalse(TEXT("零回复药拒绝"), B.SubmitDecision(First, Error));
			TestEqual(TEXT("原请求可重试"), B.GetOpenRequest().RequestSeq, Seq);
			TestEqual(TEXT("未支付"), B.GetZones().GetHandCards(1), Hand);
			TestEqual(TEXT("弃牌堆不变"), B.GetZones().GetDiscardPile(), DiscardBefore);
			TestEqual(TEXT("未追加预算"), B.GetBudget().UsedCount, Used);
			TestEqual(TEXT("体力不变"), B.FindPlayer(1)->CurrentHp, 0);
			for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
				TestEqual(TEXT("零回复拒绝无抽样"), B.GetRng().GetStreamConsumedDraws(Stream), RngBefore.GetStreamConsumedDraws(Stream));
		}
		auto Next = HKLoadoutParity::Reply(B, true);
		Next.ChosenEntityCardId = 4;
		if (!TestTrue(TEXT("合法救援"), B.SubmitDecision(Next, Error))) { AddError(Error); return false; }
		TestEqual(TEXT("按定义回复且封顶"), B.FindPlayer(1)->CurrentHp, bMulti ? 3 : 2);
		TestEqual(TEXT("伤后只恢复一次"), B.CountFactsByMoment(EHKAtomicMoment::H08), 1);
		TestTrue(TEXT("脱险结清"), B.FindPlayer(1)->bAlive && !B.HasOpenRequest() && B.GetFrameStackDepth() == 0);
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Error));
	}
	{
		auto Setup = HeroKillS19BDispTests::Demo(Loaded.Snapshot->CardsById, Loaded.Snapshot->SkillsById, 19243, {Discard, Horse, Discard, Strike, Dodge, Peach});
		auto Bad = Setup.LoadoutCatalog.CardsById[Discard];
		Bad.CardId = TEXT("CARD_TEST_DISCARD_TWO");
		Bad.Effects[0].Params.Add(TEXT("Count"), FHeroKillEffectParamValue::MakeInt(2));
		Setup.LoadoutCatalog.CardsById.Add(Bad.CardId, Bad);
		Setup.Deck.Entries[2].CardId = Bad.CardId;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("非法弃取局开局"), B.TryStart(Setup, Error) && HKLoadoutParity::AdvanceToPlay(B, Error))) return false;
		FHKTrickActionInput Trick;
		Trick.ActorSeat = 0;
		Trick.TargetSeats = {1};
		Trick.EffectiveCardId = Bad.CardId;
		Trick.Kind = EHKTrickKind::NormalDiscardOrSteal;
		Trick.BackingCardIds = {3};
		const auto Before = B.GetZones().GetLastMoveSeq();
		const auto HandBeforeCount = B.GetZones().GetHandCards(0);
		const int32 BudgetBeforeCount = B.GetBudget().UsedCount;
		const auto RngBeforeCount = B.GetRng();
		TestFalse(TEXT("弃取数量二拒绝"), B.TryBeginTrick(Trick, Event, Error));
		TestEqual(TEXT("拒绝无移牌"), B.GetZones().GetLastMoveSeq(), Before);
		TestEqual(TEXT("数量二拒绝手牌不变"), B.GetZones().GetHandCards(0), HandBeforeCount);
		TestEqual(TEXT("数量二拒绝预算不变"), B.GetBudget().UsedCount, BudgetBeforeCount);
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
			TestEqual(TEXT("数量二拒绝无抽样"), B.GetRng().GetStreamConsumedDraws(Stream), RngBeforeCount.GetStreamConsumedDraws(Stream));
		FHKBattleFlowKernel SelectBattle;
		if (!TestTrue(TEXT("盲选局开局"), SelectBattle.TryStart(Setup, Error) && HKLoadoutParity::AdvanceToPlay(SelectBattle, Error))) return false;
		if (!TestTrue(TEXT("布场"), SelectBattle.TestOnly_MoveCardDirect(2, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::OffensiveHorse), Error)
			&& SelectBattle.TestOnly_MoveCardDirect(6, FHeroKillCardLocation::MakeHand(1), Error))) return false;
		Trick.BackingCardIds = {1};
		Trick.EffectiveCardId = Discard;
		if (!TestTrue(TEXT("过拆"), SelectBattle.TryBeginTrick(Trick, Event, Error))) return false;
		while (SelectBattle.HasOpenRequest() && SelectBattle.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
			if (!SelectBattle.SubmitDecision(HKLoadoutParity::Reply(SelectBattle, false), Error)) return false;
		if (!TestTrue(TEXT("选牌挂起"), SelectBattle.HasOpenRequest() && SelectBattle.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect)) return false;
		const auto Open = SelectBattle.GetOpenRequest();
		TArray<uint64> Hidden;
		uint64 Public = 0;
		for (const auto& Option : Open.Options)
		{
			if (Option.Zone == EHeroKillCardZone::Hand)
			{
				TestEqual(TEXT("暗牌不公开"), Option.PublicEntityCardId, FHeroKillEntityCard::InvalidEntityCardId);
				Hidden.Add(Option.OpaqueToken);
			}
			else if (Option.Zone == EHeroKillCardZone::Equipment && Option.PublicEntityCardId == 2)
			{
				TestTrue(TEXT("装备公开"), Option.bPublicCard);
				Public = Option.OpaqueToken;
			}
		}
		if (!TestTrue(TEXT("两枚暗选与一枚装备令牌"), Hidden.Num() == 2 && Public != 0)) return false;
		auto Pick = HKLoadoutParity::Reply(SelectBattle, true);
		Pick.ChosenToken = Public;
		Pick.ResponderSeat = 1;
		const auto History = SelectBattle.GetDiagnostic().InputSequence;
		const auto MoveBeforeWrong = SelectBattle.GetZones().GetLastMoveSeq();
		const auto RngBeforeWrong = SelectBattle.GetRng();
		TestFalse(TEXT("错席拒绝"), SelectBattle.SubmitDecision(Pick, Error));
		TestEqual(TEXT("错席保留原号"), SelectBattle.GetOpenRequest().RequestSeq, Open.RequestSeq);
		TestEqual(TEXT("错席零移牌"), SelectBattle.GetZones().GetLastMoveSeq(), MoveBeforeWrong);
		Pick.ResponderSeat = 0;
		if (!TestTrue(TEXT("挂起中移走装备"), SelectBattle.TestOnly_MoveCardDirect(2, FHeroKillCardLocation::MakeDiscardPile(), Error))) return false;
		const auto MoveBeforeStaleEq = SelectBattle.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("装备令牌失效"), SelectBattle.SubmitDecision(Pick, Error));
		TestEqual(TEXT("装备令牌失效保留原号"), SelectBattle.GetOpenRequest().RequestSeq, Open.RequestSeq);
		TestEqual(TEXT("装备令牌失效零移牌"), SelectBattle.GetZones().GetLastMoveSeq(), MoveBeforeStaleEq);
		if (!TestTrue(TEXT("移走暗牌四"), SelectBattle.TestOnly_MoveCardDirect(4, FHeroKillCardLocation::MakeDiscardPile(), Error))) return false;
		const auto Discarded = SelectBattle.GetZones().GetDiscardPile();
		const auto Hand = SelectBattle.GetZones().GetHandCards(1);
		const auto Budget = SelectBattle.GetBudget().UsedCount;
		const auto MoveBeforeStale = SelectBattle.GetZones().GetLastMoveSeq();
		Pick.ChosenToken = Hidden[0];
		TestFalse(TEXT("旧盲选不误取首槽"), SelectBattle.SubmitDecision(Pick, Error));
		TestTrue(TEXT("原号、手牌和弃堆保持"), SelectBattle.HasOpenRequest() && SelectBattle.GetOpenRequest().RequestSeq == Open.RequestSeq
			&& SelectBattle.GetZones().GetHandCards(1) == Hand && SelectBattle.GetZones().GetDiscardPile() == Discarded);
		TestEqual(TEXT("失效拒绝零移牌"), SelectBattle.GetZones().GetLastMoveSeq(), MoveBeforeStale);
		TestEqual(TEXT("无额外计费"), SelectBattle.GetBudget().UsedCount, Budget);
		TestEqual(TEXT("失效不追加输入"), SelectBattle.GetDiagnostic().InputSequence, History);
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
			TestEqual(TEXT("选牌拒绝无抽样"), SelectBattle.GetRng().GetStreamConsumedDraws(Stream), RngBeforeWrong.GetStreamConsumedDraws(Stream));
		Pick.ChosenToken = Hidden[1];
		TestTrue(TEXT("另一枚令牌可用"), SelectBattle.SubmitDecision(Pick, Error));
		TestTrue(TEXT("实体六入弃堆并结清"), !SelectBattle.HasOpenRequest() && SelectBattle.GetZones().GetHandCards(1).IsEmpty()
			&& SelectBattle.GetZones().GetDiscardPile().Contains(6) && SelectBattle.GetZones().VerifyConservation(Error));
	}
	FHKBattleFlowStartConfig Cfg = HeroKillS19BDispTests::MakeConfig(19403ULL);
	Cfg.Seats[0].InitialHp = 1;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("致濒死"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("进入救援请求"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
	FHKFlowDecisionSubmission Rescue = HKLoadoutParity::Reply(K, true); Rescue.ChosenEntityCardId = K.GetZones().GetHandCards(0)[1];
	TestTrue(TEXT("吃药自救"), K.SubmitDecision(Rescue, Err));
	TestEqual(TEXT("回到 1 血存活"), K.FindPlayer(0)->CurrentHp, 1);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
