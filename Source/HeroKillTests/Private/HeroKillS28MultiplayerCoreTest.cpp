// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28 多人核心 2 项（7 席全链与环形距离、轮转与 B81/B132/B76 及真人阵亡继续结算）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，2 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28MultiTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeSevenSeatConfig(uint64 Id, int32 FirstSeat = 0, bool bStartInPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = FirstSeat;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = bStartInPlay;
		Cfg.Deck.DeckId = TEXT("DECK_S28_7SEAT"); Cfg.Deck.Name = TEXT("S28 七席牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 42; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i % 3 == 0) ? TEXT("CARD_STRIKE") : (i % 3 == 1 ? TEXT("CARD_DODGE") : TEXT("CARD_OTHER"));
			E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 7; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s; Seat.Faction = (s <= 3) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28SevenSeatFullChainTest, "HeroKill.S28.Multiplayer.SevenSeatFullChainAndDistance", HeroKillS28MultiTests::Flags)
bool FHeroKillS28SevenSeatFullChainTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	auto CheckStart = [&](const FHKBattleFlowStartConfig& Config, const TCHAR* Label)
	{
		TestFalse(Label, K.TryStart(Config, Err));
		TestFalse(TEXT("失败后未开局"), K.IsStarted());
		TestEqual(TEXT("非法开局无局号"), K.GetBattleId(), 0ULL);
	};
	auto Base = HeroKillS28MultiTests::MakeSevenSeatConfig(2800, 6, true);
	for (int32 Count : {1, 8})
	{
		auto Invalid = Base;
		Invalid.Seats.SetNum(Count);
		CheckStart(Invalid, TEXT("拒绝越界席数"));
	}
	for (int32 Seat : {-1, 7})
	{
		auto Invalid = Base;
		Invalid.FirstActiveSeat = Seat;
		CheckStart(Invalid, TEXT("拒绝越界先手"));
	}
	auto Single = Base;
	for (auto& Seat : Single.Seats) Seat.Faction = EHeroKillBattleFaction::Ally;
	CheckStart(Single, TEXT("拒绝单阵营"));
	// 原例 145 补漏 1)：真人配敌方阵营拒绝 + 纯 AI 双阵营模拟允许开局
	{
		auto HumanEnemy = Base;
		HumanEnemy.Seats.SetNum(3);
		HumanEnemy.FirstActiveSeat = 0;
		HumanEnemy.Seats[0].Faction = EHeroKillBattleFaction::Enemy; HumanEnemy.Seats[0].bIsHuman = true;
		HumanEnemy.Seats[1].Faction = EHeroKillBattleFaction::Ally; HumanEnemy.Seats[1].bIsHuman = false;
		HumanEnemy.Seats[2].Faction = EHeroKillBattleFaction::Enemy; HumanEnemy.Seats[2].bIsHuman = false;
		CheckStart(HumanEnemy, TEXT("拒绝真人配置为敌方阵营"));

		auto AllAi = Base;
		AllAi.Seats.SetNum(2);
		AllAi.FirstActiveSeat = 0;
		AllAi.Seats[0].Faction = EHeroKillBattleFaction::Ally; AllAi.Seats[0].bIsHuman = false;
		AllAi.Seats[1].Faction = EHeroKillBattleFaction::Enemy; AllAi.Seats[1].bIsHuman = false;
		FHKBattleFlowKernel AiBattle;
		TestTrue(TEXT("纯 AI 双阵营模拟允许开局"), AiBattle.TryStart(AllAi, Err));
	}
	{
		auto Duplicate = Base;
		for (int32 Seat : {0, 1})
		{
			auto& Loadout = Duplicate.SeatLoadouts.Add(Seat);
			Loadout.Mode = EHeroKillLoadoutMode::Demo;
			Loadout.Hero.HeroId = TEXT("HERO_SAME");
			Loadout.Hero.InitialHp = Loadout.Hero.MaxHp = 4;
		}
		FHKBattleFlowKernel Demo;
		TestTrue(TEXT("演示局兼容重复英雄"), Demo.TryStart(Duplicate, Err));
		for (auto& Pair : Duplicate.SeatLoadouts) Pair.Value.Mode = EHeroKillLoadoutMode::Official;
		CheckStart(Duplicate, TEXT("正式局重复英雄拒绝"));
		TestTrue(TEXT("命中重复校验"), Err.Contains(TEXT("重复英雄")));
		auto OutOfRange = Base;
		FHKSourceRegistrationSpec Source;
		Source.OwnerSeat = 7;
		Source.SkillId = TEXT("SK_INVALID");
		Source.HandlerId = TEXT("EFF_CONV");
		Source.Channel = EHKSourceChannel::Active;
		OutOfRange.AuthSources.Add(Source);
		CheckStart(OutOfRange, TEXT("注册越界拒绝"));
	}
	{
		Base.Deck.Entries[6].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		Base.Deck.Entries[13].CardId = TEXT("CARD_STRIKE");
		Base.Deck.Entries[2].CardId = TEXT("CARD_NULLIFY");
		Base.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("席六先手"), B.TryStart(Base, Err))) return false;
		TestEqual(TEXT("行动席"), B.GetTurnOwnerSeat(), 6);
		const auto Before = B.GetZones().GetLastMoveSeq();
		const auto Hand = B.GetZones().GetHandCards(6);
		uint64 Event = 0;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 6;
		Strike.TargetSeats = {2};
		Strike.BackingCardIds = {14};
		TestFalse(TEXT("跨环三格超距"), B.PreviewStrikeEligibility(Strike, Err));
		// 原例 145 补漏 3)：统一内核显式目标口径下，空目标无目标锦囊写前拒绝且零移牌/零扣牌
		FHKTrickActionInput EmptyTargetDraw;
		EmptyTargetDraw.ActorSeat = 6;
		EmptyTargetDraw.BackingCardIds = { 7 };
		EmptyTargetDraw.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		EmptyTargetDraw.Kind = EHKTrickKind::NormalDraw;
		EmptyTargetDraw.Amount = 2;
		TestFalse(TEXT("显式目标口径拒绝空目标锦囊"), B.TryBeginTrick(EmptyTargetDraw, Event, Err));
		TestEqual(TEXT("空目标锦囊拒绝零移牌"), B.GetZones().GetLastMoveSeq(), Before);
		TestEqual(TEXT("空目标锦囊拒绝零扣牌"), B.GetZones().GetHandCards(6), Hand);
		FHKTrickActionInput Draw;
		Draw.ActorSeat = 6;
		Draw.BackingCardIds = {7};
		Draw.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		Draw.Kind = EHKTrickKind::NormalDraw;
		Draw.Amount = 2;
		for (int32 Seat : {-1, 7})
		{
			Draw.TargetSeats = {Seat};
			TestFalse(TEXT("拒绝非法目标"), B.TryBeginTrick(Draw, Event, Err));
		}
		TestEqual(TEXT("错误目标零移牌"), B.GetZones().GetLastMoveSeq(), Before);
		TestEqual(TEXT("错误目标零扣牌"), B.GetZones().GetHandCards(6), Hand);
		Draw.TargetSeats = {6};
		if (!TestTrue(TEXT("六席出锦囊"), B.TryBeginTrick(Draw, Event, Err))) return false;
		for (int32 Guard = 0; Guard < 7 && B.HasOpenRequest() && B.GetOpenRequest().ResponderSeat != 2; ++Guard)
			if (!TestTrue(TEXT("前席放弃无懈"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err))) return false;
		if (!TestTrue(TEXT("席二实际响应"), B.HasOpenRequest() && B.GetOpenRequest().ResponderSeat == 2
			&& B.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)) return false;
		auto Reply = HKLoadoutParity::Reply(B, true);
		Reply.ChosenEntityCardId = 3;
		if (!TestTrue(TEXT("无懈结清"), B.SubmitDecision(Reply, Err) && HKLoadoutParity::DeclineAll(B, Err))) return false;
		TestEqual(TEXT("被抵消的锦囊不摸牌"), B.GetZones().GetHandCards(6).Num(), Hand.Num() - 1);
		TestEqual(TEXT("无懈牌入弃堆"), B.GetZones().FindEntityCard(3)->Location, FHeroKillCardLocation::MakeDiscardPile());
		TestTrue(TEXT("请求和栈均清"), !B.HasOpenRequest() && B.GetFrameStackDepth() == 0);
		FHKDamageInput Damage;
		Damage.TargetSeat = 1;
		Damage.BaseAmount = 1;
		for (int32 Source : {7, -2})
		{
			Damage.SourceSeat = Source;
			TestFalse(TEXT("越界伤源拒绝"), B.TryBeginDamage(Damage, Event, Err));
		}
		TestEqual(TEXT("非法伤源无扣血"), B.FindPlayer(1)->CurrentHp, 1);
		Damage.SourceSeat = INDEX_NONE;
		Damage.bExplicitSourceless = true;
		if (!TestTrue(TEXT("无源伤害"), B.TryBeginDamage(Damage, Event, Err))) return false;
		TestEqual(TEXT("体力归零"), B.FindPlayer(1)->CurrentHp, 0);
		if (!TestTrue(TEXT("救援跳过敌方"), B.HasOpenRequest() && B.GetOpenRequest().ResponderSeat == 0)) return false;
		TArray<int32> Order;
		while (B.HasOpenRequest() && B.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
		{
			Order.Add(B.GetOpenRequest().ResponderSeat);
			if (!TestTrue(TEXT("逐席放弃"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err))) return false;
		}
		TestEqual(TEXT("自六席起只询问同阵营"), Order, TArray<int32>({0, 1, 2, 3}));
		TestTrue(TEXT("求药结清"), HKLoadoutParity::DeclineAll(B, Err));
		TestTrue(TEXT("非终局清理"), !B.FindPlayer(1)->bAlive && B.GetOutcome() == EHKBattleOutcome::InProgress);
		TestTrue(TEXT("同局守恒"), B.GetZones().VerifyConservation(Err));
	}
	if (!TestTrue(TEXT("7席开局"), K.TryStart(HeroKillS28MultiTests::MakeSevenSeatConfig(2801ULL, 0, true), Err))) return false;
	TestNotNull(TEXT("席6存在（共7席）"), K.FindPlayer(6));
	TestNull(TEXT("席7不存在"), K.FindPlayer(7));
	// 7席环形距离：席0到席1/6为1，到席2/5为2，到席3/4为3
	const int32 Strike0 = K.GetZones().GetHandCards(0)[0];
	FHKStrikeActionInput Near; Near.AttackerSeat = 0; Near.BackingCardIds = { Strike0 }; Near.TargetSeats = { 6 };
	TestTrue(TEXT("7席环形席0到席6距离为1可杀"), K.PreviewStrikeEligibility(Near, Err));
	FHKStrikeActionInput Far; Far.AttackerSeat = 0; Far.BackingCardIds = { Strike0 }; Far.TargetSeats = { 3 };
	TestFalse(TEXT("7席环形席0到席3距离为3不可杀"), K.PreviewStrikeEligibility(Far, Err));

	// 席1/2阵亡后，席0到席3缩距为1
	TestTrue(TEXT("标记席1阵亡"), K.TestOnly_SetSeatAliveTransition(1, false, Err));
	TestTrue(TEXT("标记席2阵亡"), K.TestOnly_SetSeatAliveTransition(2, false, Err));
	TestTrue(TEXT("席1/2阵亡后环形重算席0可杀席3"), K.PreviewStrikeEligibility(Far, Err));
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀命中席3"), K.TryBeginStrike(Far, Ev, Err));
	TestTrue(TEXT("结清"), HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("席3扣1血"), K.FindPlayer(3)->CurrentHp, 3);
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));

	// 补证 145：单将配装校验预览 + 非法越界转化席位(-1/7)写前拒绝零移牌
	{
		FHeroKillHeroDefinition Hero; Hero.HeroId = TEXT("HERO_S28_PREV"); Hero.Name = Hero.HeroId;
		Hero.MaxHp = Hero.InitialHp = 4; Hero.MainSealSlotCount = 1; Hero.SupportSealSlotCount = 1;
		FHeroKillSingleHeroLoadoutInput PrevIn;
		PrevIn.Mode = EHeroKillLoadoutMode::Demo;
		PrevIn.Hero = &Hero;
		PrevIn.HeroIdForDiagnostic = Hero.HeroId;
		const FHeroKillSingleHeroLoadoutResult GoodPrev = FHeroKillSingleHeroLoadoutValidator::Validate(PrevIn);
		TestTrue(TEXT("单将预览校验通过"), GoodPrev.bValid && GoodPrev.bHeroValid);
		PrevIn.Slots.Add({ EHeroKillSealCategory::Main, 5, TEXT("MAIN_MISSING"), 1 });
		const FHeroKillSingleHeroLoadoutResult BadPrev = FHeroKillSingleHeroLoadoutValidator::Validate(PrevIn);
		TestFalse(TEXT("单将预览越界槽与未知印拒绝"), BadPrev.bValid);
		TestTrue(TEXT("单将预览产出结构化问题"), !BadPrev.SlotIssues.IsEmpty());

		const uint64 SeqBefore = K.GetZones().GetLastMoveSeq();
		for (int32 BadSeat : { -1, 7 })
		{
			FHKStrikeActionInput BadConv; BadConv.AttackerSeat = BadSeat; BadConv.TargetSeats = { 1 };
			BadConv.BackingCardIds = { 1 }; BadConv.SourceKey = TEXT("SK_BAD_SEAT"); BadConv.SourceInstanceId = 1ULL; BadConv.SourceGeneration = 1U;
			TestFalse(TEXT("越界转化席位拒绝"), K.TryBeginStrike(BadConv, Ev, Err));
		}
		TestEqual(TEXT("越界转化拒绝零移牌"), K.GetZones().GetLastMoveSeq(), SeqBefore);
	}
	// 原例 145 补漏 2)：七席装备（武器 3 / -1 马 / +1 马）叠加被动光环（射程 +2 / 减距 -5 保底 1 / 禁用恢复）实时距离校验
	{
		auto AuraCfg = HeroKillS28MultiTests::MakeSevenSeatConfig(2805ULL, 6, true);
		AuraCfg.Deck.Entries[13].CardId = TEXT("CARD_STRIKE"); // 席 6 手牌 14
		AuraCfg.Deck.Entries[14].CardId = TEXT("CARD_WEAPON_3"); // id 15
		AuraCfg.Deck.Entries[15].CardId = TEXT("CARD_HORSE_M1"); // id 16
		AuraCfg.Deck.Entries[16].CardId = TEXT("CARD_HORSE_P1"); // id 17
		auto& W3 = AuraCfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON_3"));
		W3.CardId = TEXT("CARD_WEAPON_3"); W3.bIsEquipment = true; W3.Slot = EHeroKillEquipmentSlot::Weapon; W3.AttackRange = 3;
		auto& HM1 = AuraCfg.EquipRulesByCardId.Add(TEXT("CARD_HORSE_M1"));
		HM1.CardId = TEXT("CARD_HORSE_M1"); HM1.bIsEquipment = true; HM1.Slot = EHeroKillEquipmentSlot::OffensiveHorse; HM1.OffensiveDistanceDelta = -1;
		auto& HP1 = AuraCfg.EquipRulesByCardId.Add(TEXT("CARD_HORSE_P1"));
		HP1.CardId = TEXT("CARD_HORSE_P1"); HP1.bIsEquipment = true; HP1.Slot = EHeroKillEquipmentSlot::DefensiveHorse; HP1.DefensiveDistanceDelta = 1;

		auto AddAuraSkill = [&](const TCHAR* SkillId, const TCHAR* HandlerId, const TCHAR* ParamName, int32 Delta)
		{
			FHeroKillSkillDefinition Def;
			Def.SkillId = SkillId; Def.Name = SkillId; Def.bEnabled = true;
			Def.TriggerMode = EHeroKillSkillTriggerMode::Passive;
			Def.Effects.Add(HKLoadoutParity::MakeEffect(HandlerId, ParamName, Delta));
			AuraCfg.LoadoutCatalog.SkillsById.Add(SkillId, Def);
		};
		AddAuraSkill(TEXT("SK_S28_AURA_RANGE"), TEXT("EFF_AURA_ATTACK_RANGE"), TEXT("AttackRangeDelta"), 2);
		AddAuraSkill(TEXT("SK_S28_AURA_OFF"), TEXT("EFF_AURA_DISTANCE_OFFSET"), TEXT("OffensiveDelta"), -5);

		FHKBattleFlowKernel A;
		if (!TestTrue(TEXT("七席装备光环局开局"), A.TryStart(AuraCfg, Err))) return false;
		FHKStrikeActionInput S6To2; S6To2.AttackerSeat = 6; S6To2.TargetSeats = { 2 }; S6To2.BackingCardIds = { 14 };
		TestFalse(TEXT("初始射程 1 不可打距离 3 的席 2"), A.PreviewStrikeEligibility(S6To2, Err));
		TestTrue(TEXT("装武器 3 到席 6"), A.TestOnly_MoveCardDirect(15, FHeroKillCardLocation::MakeEquipment(6, EHeroKillEquipmentSlot::Weapon), Err));
		TestTrue(TEXT("装 -1 马到席 6"), A.TestOnly_MoveCardDirect(16, FHeroKillCardLocation::MakeEquipment(6, EHeroKillEquipmentSlot::OffensiveHorse), Err));
		TestTrue(TEXT("装 +1 马到席 2"), A.TestOnly_MoveCardDirect(17, FHeroKillCardLocation::MakeEquipment(2, EHeroKillEquipmentSlot::DefensiveHorse), Err));
		TestTrue(TEXT("武器 3 + (-1/+1) 后席 6 可打席 2"), A.PreviewStrikeEligibility(S6To2, Err));

		FHKSourceRegistrationSpec RangeSpec;
		RangeSpec.OwnerSeat = 6; RangeSpec.SkillId = TEXT("SK_S28_AURA_RANGE"); RangeSpec.HandlerId = TEXT("EFF_AURA_ATTACK_RANGE");
		RangeSpec.Category = EHKSourceCategory::Innate; RangeSpec.Channel = EHKSourceChannel::Aura;
		uint64 RangeId = 0ULL; uint32 RangeGen = 0U;
		TestTrue(TEXT("注册射程 +2 光环"), A.TestOnly_RegisterAuthSource(RangeSpec, RangeId, RangeGen, Err));
		FHKSourceRegistrationSpec OffSpec;
		OffSpec.OwnerSeat = 6; OffSpec.SkillId = TEXT("SK_S28_AURA_OFF"); OffSpec.HandlerId = TEXT("EFF_AURA_DISTANCE_OFFSET");
		OffSpec.Category = EHKSourceCategory::Innate; OffSpec.Channel = EHKSourceChannel::Aura;
		uint64 OffId = 0ULL; uint32 OffGen = 0U;
		TestTrue(TEXT("注册减距 -5 光环"), A.TestOnly_RegisterAuthSource(OffSpec, OffId, OffGen, Err));

		TestEqual(TEXT("射程光环生效 +2"), A.GetAura(6).Range, 2);
		TestEqual(TEXT("减距光环生效 -5"), A.GetAura(6).Offensive, -5);
		TestTrue(TEXT("卸载席 2 的 +1 马"), A.TestOnly_MoveCardDirect(17, FHeroKillCardLocation::MakeDrawPile(), Err));
		TestTrue(TEXT("光环叠加后仍可命中席 2（下限保底 1）"), A.PreviewStrikeEligibility(S6To2, Err));
		// 禁用两个光环 -> 归零；重开 -> 恢复
		TestTrue(TEXT("禁用射程光环"), A.TryDisableSourceByToken(RangeId, TEXT("LockAura"), Err));
		TestTrue(TEXT("禁用减距光环"), A.TryDisableSourceByToken(OffId, TEXT("LockAura"), Err));
		TestEqual(TEXT("禁用后射程光环归零"), A.GetAura(6).Range, 0);
		TestEqual(TEXT("禁用后减距光环归零"), A.GetAura(6).Offensive, 0);
		TestTrue(TEXT("禁用后装备射程 3 仍可命中距离 2"), A.PreviewStrikeEligibility(S6To2, Err));
		TestTrue(TEXT("启用射程光环"), A.TryEnableSourceByToken(RangeId, TEXT("LockAura"), Err));
		TestTrue(TEXT("启用减距光环"), A.TryEnableSourceByToken(OffId, TEXT("LockAura"), Err));
		TestEqual(TEXT("恢复后射程光环 +2"), A.GetAura(6).Range, 2);
		TestEqual(TEXT("恢复后减距光环 -5"), A.GetAura(6).Offensive, -5);
		TestTrue(TEXT("守恒"), A.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28MultiplayerRulesTest, "HeroKill.S28.Multiplayer.RoundRotationB81B132B76AndHumanDeath", HeroKillS28MultiTests::Flags)
bool FHeroKillS28MultiplayerRulesTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28MultiTests::MakeSevenSeatConfig(2802ULL, 3, false);
	Cfg.Seats[4].InitialHp = 1; // 敌方席4低血
	Cfg.Seats[0].InitialHp = 1; // 真人席0低血
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("非0首动席(席3)开局"), K.TryStart(Cfg, Err))) return false;
	TestEqual(TEXT("首动席为3"), K.GetTurnOwnerSeat(), 3);
	// 1. 击杀敌方席4，仍有其他敌方存活 -> 对局继续，轮转跳过死亡席4直达席5
	FHKDamageInput KillEnemy4; KillEnemy4.SourceSeat = 3; KillEnemy4.TargetSeat = 4; KillEnemy4.BaseAmount = 1; KillEnemy4.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("击杀席4"), K.TryBeginDamage(KillEnemy4, Ev, Err));
	TestTrue(TEXT("放弃救援"), HKLoadoutParity::DeclineAll(K, Err));
	TestFalse(TEXT("席4阵亡"), K.FindPlayer(4)->bAlive);
	TestEqual(TEXT("对局继续"), K.GetOutcome(), EHKBattleOutcome::InProgress);
	for (int32 Guard = 0; Guard < 12 && K.GetTurnOwnerSeat() == 3; ++Guard)
	{
		if (K.GetPhase() == EHeroKillTurnPhase::Play) TestTrue(TEXT("结束出牌"), K.TryEndPlay(3, Err));
		else TestTrue(TEXT("推进阶段"), K.TryAdvancePhase(Err));
	}
	TestEqual(TEXT("顺时针跳过阵亡席4轮转至席5"), K.GetTurnOwnerSeat(), 5);
	// 2. 击杀真人席0 -> 单机规则立即判敌方胜利终局
	FHKDamageInput KillHuman; KillHuman.SourceSeat = 5; KillHuman.TargetSeat = 0; KillHuman.BaseAmount = 1; KillHuman.Category = EHKDamageCategory::Strike;
	TestTrue(TEXT("击杀真人席0"), K.TryBeginDamage(KillHuman, Ev, Err));
	TestTrue(TEXT("放弃救援"), HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("真人阵亡触发 EnemyWin 终局"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
	TestEqual(TEXT("只写一次胜负"), K.CountFactsByMoment(EHKAtomicMoment::G07), 1);
	TestFalse(TEXT("终局不再轮转"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("真人牌保留"), !K.GetZones().GetHandCards(0).IsEmpty());
	{
		auto Four = HeroKillS28MultiTests::MakeSevenSeatConfig(2803, 2, false);
		Four.Seats.SetNum(4);
		Four.Seats[3].Faction = EHeroKillBattleFaction::Enemy;
		Four.BaseDrawPerTurn = 1;
		FHKBattleFlowKernel Round;
		if (!TestTrue(TEXT("四席开局"), Round.TryStart(Four, Err))) return false;
		for (int32 Seat : {2, 3, 0, 1})
		{
			TestEqual(TEXT("四席轮转"), Round.GetTurnOwnerSeat(), Seat);
			TestEqual(TEXT("未满轮"), Round.GetCompletedRounds(), 0);
			if (!TestTrue(TEXT("完成回合"), HKLoadoutParity::AdvanceToPlay(Round, Err) && Round.TryEndPlay(Seat, Err)
				&& Round.TryAdvancePhase(Err) && Round.TryAdvancePhase(Err))) return false;
		}
		TestEqual(TEXT("四席计一轮"), Round.GetCompletedRounds(), 1);
		TestEqual(TEXT("回到首席"), Round.GetTurnOwnerSeat(), 2);
	}
	{
		auto Interrupted = Cfg;
		Interrupted.Seats[3].InitialHp = 1;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("行动席阵亡局"), B.TryStart(Interrupted, Err))) return false;
		FHKDamageInput Hit;
		Hit.SourceSeat = 4;
		Hit.TargetSeat = 3;
		Hit.BaseAmount = 1;
		Hit.Category = EHKDamageCategory::Strike;
		TestTrue(TEXT("行动席濒死"), B.TryBeginDamage(Hit, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err));
		TestEqual(TEXT("B132 交接到席4"), B.GetTurnOwnerSeat(), 4);
		TestEqual(TEXT("中断一次"), B.CountFactsByMoment(EHKAtomicMoment::T11), 1);
		TestEqual(TEXT("新回合起始"), B.GetPhase(), EHeroKillTurnPhase::Start);
		TestEqual(TEXT("保持进行中"), B.GetOutcome(), EHKBattleOutcome::InProgress);
	}
	// 补证 144：1) B81 两轮连续求药（首轮吃 1 药仍 <=0 重启次轮，再吃 1 药存活）；2) B76 多目标杀击杀行动者中止余项；3) 跳席整回合到期清除
	{
		auto B81Cfg = HeroKillS28MultiTests::MakeSevenSeatConfig(2804ULL, 3, true);
		B81Cfg.Seats[4].InitialHp = 1;
		// 给席 4 手牌两颗药
		B81Cfg.Deck.Entries[4].CardId = TEXT("CARD_PEACH");
		B81Cfg.Deck.Entries[11].CardId = TEXT("CARD_PEACH");
		FHKBattleFlowKernel R;
		if (!TestTrue(TEXT("B81 两轮求药局开局"), R.TryStart(B81Cfg, Err))) return false;
		FHKDamageInput Heavy; Heavy.SourceSeat = 3; Heavy.TargetSeat = 4; Heavy.BaseAmount = 2; Heavy.Category = EHKDamageCategory::Strike;
		TestTrue(TEXT("2 点致死伤使席 4 降至 -1 血"), R.TryBeginDamage(Heavy, Ev, Err));
		TestEqual(TEXT("席 4 降至 -1 血"), R.FindPlayer(4)->CurrentHp, -1);
		// 第一轮推进到席 4 自救，交 1 药回至 0 血 -> 仍 <=0 应开启第二轮求药
		while (R.HasOpenRequest() && R.GetOpenRequest().ResponderSeat != 4)
		{
			TestTrue(TEXT("第一轮前置同阵营跳过"), R.SubmitDecision(HKLoadoutParity::Reply(R, false), Err));
		}
		TestEqual(TEXT("首轮到席 4 自救"), R.GetOpenRequest().ResponderSeat, 4);
		auto P1 = HKLoadoutParity::Reply(R, true); P1.ChosenEntityCardId = R.GetZones().GetHandCards(4)[0];
		TestTrue(TEXT("首轮交第 1 药回至 0 血"), R.SubmitDecision(P1, Err));
		TestEqual(TEXT("回至 0 血仍处于濒死"), R.FindPlayer(4)->CurrentHp, 0);
		TestEqual(TEXT("B81 重启新一轮求药"), R.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		while (R.HasOpenRequest() && R.GetOpenRequest().ResponderSeat != 4)
		{
			TestTrue(TEXT("第二轮前置同阵营跳过"), R.SubmitDecision(HKLoadoutParity::Reply(R, false), Err));
		}
		auto P2 = HKLoadoutParity::Reply(R, true); P2.ChosenEntityCardId = R.GetZones().GetHandCards(4)[0];
		TestTrue(TEXT("次轮交第 2 药回至 1 血脱险"), R.SubmitDecision(P2, Err));
		TestTrue(TEXT("两轮救回后席 4 存活且 1 血"), R.FindPlayer(4)->bAlive && R.FindPlayer(4)->CurrentHp == 1 && !R.HasOpenRequest());
	}
	// 原例 144：三席末敌三区（手牌/装备/判定）终局冻结，以及非终局专属先于 L11 清区对照
	{
		FHKBattleFlowStartConfig LastCfg = HeroKillS28MultiTests::MakeSevenSeatConfig(28105ULL, 2, true);
		LastCfg.Seats.SetNum(3);
		LastCfg.Seats[0].Faction = EHeroKillBattleFaction::Ally; LastCfg.Seats[0].bIsHuman = true; LastCfg.Seats[0].InitialHp = 4;
		LastCfg.Seats[1].Faction = EHeroKillBattleFaction::Ally; LastCfg.Seats[1].bIsHuman = false; LastCfg.Seats[1].InitialHp = 4;
		LastCfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy; LastCfg.Seats[2].bIsHuman = false; LastCfg.Seats[2].InitialHp = 1;
		LastCfg.Deck.Entries[2].CardId = TEXT("CARD_WEAPON_3"); // 席 2 首张手牌（id 3）
		LastCfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DELAY_SKIP"); // 席 0 首张手牌（id 1）
		auto& WRule = LastCfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON_3"));
		WRule.CardId = TEXT("CARD_WEAPON_3"); WRule.bIsEquipment = true; WRule.Slot = EHeroKillEquipmentSlot::Weapon; WRule.AttackRange = 3;
		FHKBattleFlowKernel T;
		if (!TestTrue(TEXT("末敌三区终局局开局"), T.TryStart(LastCfg, Err))) return false;
		// 席 2 先手合法装武器并结束回合 -> 轮到席 0 合法放置延时牌到席 2
		const int32 EquipCard = T.GetZones().GetHandCards(2)[0];
		if (!TestTrue(TEXT("末敌合法装备武器"), T.TryPlayEquipment(2, EquipCard, Err))) return false;
		if (!TestTrue(TEXT("末敌结束回合轮转至席 0"), T.TryEndPlay(2, Err) && T.TryAdvancePhase(Err) && T.TryAdvancePhase(Err)
			&& HKLoadoutParity::AdvanceToPlay(T, Err))) return false;
		TestEqual(TEXT("轮到席 0"), T.GetTurnOwnerSeat(), 0);
		const int32 DelayCard = T.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("席 0 合法放延时牌到末敌 2"), T.TryPlaceDelayedTrick(0, 2, DelayCard, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err))) return false;
		TestTrue(TEXT("设置死亡专属转移（终局必须中止）"), T.TestOnly_SetSeatSpecialDeathTransfer(2, 1, Err));
		const TArray<int32> EnemyHandBefore = T.GetZones().GetHandCards(2);
		const TArray<int32> EnemyEquipBefore = T.GetZones().GetAllEquipmentCards(2);
		const TArray<int32> EnemyJudgeBefore = T.GetZones().GetJudgmentCards(2);
		const TArray<int32> Ally1HandBefore = T.GetZones().GetHandCards(1);
		TestTrue(TEXT("末敌三区均非空"), EnemyHandBefore.Num() > 0 && EnemyEquipBefore.Num() == 1 && EnemyJudgeBefore.Num() == 1);
		FHKDamageInput KillLast; KillLast.SourceSeat = 1; KillLast.TargetSeat = 2; KillLast.BaseAmount = 1; KillLast.Category = EHKDamageCategory::Strike;
		TestTrue(TEXT("友席 1 致死末敌 2"), T.TryBeginDamage(KillLast, Ev, Err));
		TestTrue(TEXT("全员放弃救援"), HKLoadoutParity::DeclineAll(T, Err));
		TestEqual(TEXT("末敌阵亡判 AllyWin"), T.GetOutcome(), EHKBattleOutcome::AllyWin);
		TestEqual(TEXT("终局冻结手牌原位"), T.GetZones().GetHandCards(2), EnemyHandBefore);
		TestEqual(TEXT("终局冻结装备原位"), T.GetZones().GetAllEquipmentCards(2), EnemyEquipBefore);
		TestEqual(TEXT("终局冻结判定原位"), T.GetZones().GetJudgmentCards(2), EnemyJudgeBefore);
		TestEqual(TEXT("终局中止死亡专属转移"), T.GetZones().GetHandCards(1), Ally1HandBefore);
		TestEqual(TEXT("G07 恰一次"), T.CountFactsByMoment(EHKAtomicMoment::G07), 1);
		TestEqual(TEXT("G08 恰一次"), T.CountFactsByMoment(EHKAtomicMoment::G08), 1);
		const FHKAtomicFactRecord* G08Fact = T.GetPublishedFacts().FindByPredicate([](const FHKAtomicFactRecord& F) { return F.Moment == EHKAtomicMoment::G08; });
		if (TestNotNull(TEXT("找到 G08 终局记录"), G08Fact))
		{
			TestEqual(TEXT("G08 原因标记为 DeathOutcome"), G08Fact->ReasonTag, FString(TEXT("DeathOutcome")));
			TestEqual(TEXT("G08 记录 AllyWin"), G08Fact->Amount, static_cast<int32>(EHKBattleOutcome::AllyWin));
		}
		TestTrue(TEXT("延时实体仍位于末敌 2 判定区"), T.GetZones().GetJudgmentCards(2).Contains(DelayCard));
		TestEqual(TEXT("L09 非窗记录一次"), T.CountFactsByMoment(EHKAtomicMoment::L09), 1);
		TestEqual(TEXT("终局中断无 L10"), T.CountFactsByMoment(EHKAtomicMoment::L10), 0);
		TestEqual(TEXT("终局中断无 L11 清区"), T.CountFactsByMoment(EHKAtomicMoment::L11), 0);
		TestEqual(TEXT("终局中断无 H08 伤后"), T.CountFactsByMoment(EHKAtomicMoment::H08), 0);
		TestFalse(TEXT("终局拒绝推进"), T.TryAdvancePhase(Err));
		TestTrue(TEXT("实体守恒"), T.GetZones().VerifyConservation(Err));

		// 非终局对照：仍有敌席 2 存活时死亡专属先于 L11 清区
		FHKBattleFlowStartConfig NonTerm = HeroKillS28MultiTests::MakeSevenSeatConfig(28106ULL, 0, true);
		NonTerm.Seats.SetNum(3);
		NonTerm.Seats[0].Faction = EHeroKillBattleFaction::Ally; NonTerm.Seats[0].bIsHuman = true;
		NonTerm.Seats[1].Faction = EHeroKillBattleFaction::Enemy; NonTerm.Seats[1].bIsHuman = false; NonTerm.Seats[1].InitialHp = 1;
		NonTerm.Seats[2].Faction = EHeroKillBattleFaction::Enemy; NonTerm.Seats[2].bIsHuman = false; NonTerm.Seats[2].InitialHp = 4;
		FHKBattleFlowKernel N;
		if (!TestTrue(TEXT("非终局对照局开局"), N.TryStart(NonTerm, Err))) return false;
		const int32 DyingHandCnt = N.GetZones().GetHandCards(1).Num();
		const int32 Ally0HandBefore = N.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("设置非终局死亡专属转移"), N.TestOnly_SetSeatSpecialDeathTransfer(1, 0, Err));
		FHKDamageInput KillOne; KillOne.SourceSeat = 0; KillOne.TargetSeat = 1; KillOne.BaseAmount = 1; KillOne.Category = EHKDamageCategory::Strike;
		TestTrue(TEXT("击杀席 1 并放弃救援"), N.TryBeginDamage(KillOne, Ev, Err) && HKLoadoutParity::DeclineAll(N, Err));
		TestEqual(TEXT("非终局保持进行中"), N.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("非终局专属转移先行"), N.GetZones().GetHandCards(0).Num(), Ally0HandBefore + DyingHandCnt);
		TestEqual(TEXT("非终局执行 L11 一次"), N.CountFactsByMoment(EHKAtomicMoment::L11), 1);
		TestTrue(TEXT("实体守恒"), N.GetZones().VerifyConservation(Err));
	}
	{
		// B76 多目标出杀首项反伤致死行动者(非真人 AI 席 3) -> 中止剩余目标席 5，且跳过整回合到期标记验证
		auto B76Cfg = HeroKillS28MultiTests::MakeSevenSeatConfig(2805ULL, 3, true);
		B76Cfg.Seats[3].InitialHp = 1;
		B76Cfg.SeatProfiles.FindOrAdd(3).MaxStrikeTargets = 2;
		B76Cfg.SeatProfiles.FindOrAdd(3).bStrikeIgnoreDistance = true;
		B76Cfg.Deck.Entries[3].CardId = TEXT("CARD_STRIKE");
		FHKFlowListenerSpec Thorns;
		Thorns.Registration.Category = EHKSourceCategory::Innate; Thorns.Registration.OwnerSeat = 4;
		Thorns.Registration.SkillId = TEXT("SK_B76_THORNS"); Thorns.Registration.HandlerId = TEXT("EFF_DEAL_DAMAGE");
		Thorns.Registration.ListenMoment = EHKAtomicMoment::H09; Thorns.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		Thorns.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource; Thorns.Registration.bMandatory = true;
		Thorns.Action = EHKFlowListenerAction::DealSkillDamage; Thorns.IntParam = 1;
		B76Cfg.Listeners.Add(Thorns);
		FHKBattleFlowKernel M;
		if (!TestTrue(TEXT("B76 中止局开局"), M.TryStart(B76Cfg, Err))) return false;
		FHKStrikeActionInput Multi; Multi.AttackerSeat = 3; Multi.BackingCardIds = { M.GetZones().GetHandCards(3)[0] }; Multi.TargetSeats = { 4, 5 };
		TestTrue(TEXT("AI 席 3 发起双目标杀 {4,5}"), M.TryBeginStrike(Multi, Ev, Err));
		TestTrue(TEXT("首目标承伤反杀席 3 并自动结清"), HKLoadoutParity::DeclineAll(M, Err));
		TestFalse(TEXT("行动者席 3 阵亡"), M.FindPlayer(3)->bAlive);
		TestEqual(TEXT("首目标席 4 掉 1 血"), M.FindPlayer(4)->CurrentHp, 3);
		TestEqual(TEXT("B76 余项席 5 中止毫发无伤"), M.FindPlayer(5)->CurrentHp, 4);
		TestEqual(TEXT("B132 交接至席 4"), M.GetTurnOwnerSeat(), 4);
		// 跳席整回合到期验证：计划跳过席 5 -> 推进结束席 4 -> 直接跳过席 5 到席 6 且标记清除
		TestTrue(TEXT("计划跳过席 5 整回合"), M.ScheduleSkipFullTurn(5, Err) && M.IsFullTurnScheduledToSkip(5));
		if (!TestTrue(TEXT("推进席 4 到出牌并结束"), HKLoadoutParity::AdvanceToPlay(M, Err) && M.TryEndPlay(4, Err))) return false;
		if (M.GetPhase() == EHeroKillTurnPhase::Discard)
		{
			const int32 Excess = M.GetZones().GetHandCards(4).Num() - M.GetHandLimit(4);
			if (Excess > 0)
			{
				TArray<int32> ToDisc;
				for (int32 i = 0; i < Excess; ++i) ToDisc.Add(M.GetZones().GetHandCards(4)[i]);
				if (!TestTrue(TEXT("席 4 弃置超额手牌"), M.TryDiscardForTurn(4, ToDisc, Err))) return false;
			}
			else if (!TestTrue(TEXT("席 4 无超额推进"), M.TryAdvancePhase(Err))) return false;
		}
		if (!TestTrue(TEXT("完成席 4 结束阶段触发跳席"), M.TryAdvancePhase(Err))) return false;
		TestEqual(TEXT("跳席跳过席 5 直达席 6"), M.GetTurnOwnerSeat(), 6);
		TestFalse(TEXT("跳过后席 5 标记到期清除"), M.IsFullTurnScheduledToSkip(5));
	}
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
