// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B 核心 3 项（统一响应与模拟支付、空手濒死与转化、暗拼点/攻心/五谷/舍身观察者隔离）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，3 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28BKernelTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 Seats = 3)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S28B"); Cfg.Deck.Name = TEXT("S28B 牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 24; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i % 3 == 0) ? TEXT("CARD_STRIKE") : (i % 3 == 1 ? TEXT("CARD_DODGE") : TEXT("CARD_HARVEST"));
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BUnifiedAndPaymentTest, "HeroKill.S28B.Payment.UnifiedResponseAndSimulatedPay", HeroKillS28BKernelTests::Flags)
bool FHeroKillS28BUnifiedAndPaymentTest::RunTest(const FString& Parameters)
{
	// 验证进攻马/武器离手后模拟支付距离重算（PrecheckService 统一模拟剔除支付牌）
	FHKBattleFlowStartConfig Cfg = HeroKillS28BKernelTests::MakeConfig(2841ULL, 4);
	FHKCardEquipRuleInfo Horse; Horse.CardId = TEXT("CARD_DODGE"); Horse.Slot = EHeroKillEquipmentSlot::OffensiveHorse; Horse.OffensiveDistanceDelta = -1; Horse.bIsEquipment = true;
	Cfg.EquipRulesByCardId.Add(Horse.CardId, Horse);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("4席开局"), K.TryStart(Cfg, Err))) return false;
	const int32 Strike0 = K.GetZones().GetHandCards(0)[0];
	const int32 HorseId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("给席0装进攻马"), K.TestOnly_MoveCardDirect(HorseId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::OffensiveHorse), Err));
	TArray<FHeroKillPlayerState> Players;
	for (int32 s = 0; s < 4; ++s) { Players.Add(*K.FindPlayer(s)); }
	const TSet<int32> EmptySet;
	const TSet<int32> PayHorse = { HorseId };
	const int32 DistWithHorse = FHKPrecheckService::ComputeEffectiveDistance(Players, K.GetZones(), Cfg.EquipRulesByCardId, 0, 2, EmptySet);
	const int32 DistAfterPay = FHKPrecheckService::ComputeEffectiveDistance(Players, K.GetZones(), Cfg.EquipRulesByCardId, 0, 2, PayHorse);
	TestEqual(TEXT("有马时距离 1"), DistWithHorse, 1);
	TestEqual(TEXT("模拟支付马牌后距离还原为 2"), DistAfterPay, 2);
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { Strike0 }; In.TargetSeats = { 2 };
	TestTrue(TEXT("实际不支付马牌可杀席 2"), K.PreviewStrikeEligibility(In, Err));
	auto WeaponCfg = HeroKillS28BKernelTests::MakeConfig(28410, 4);
	WeaponCfg.Deck.Entries[4].CardId = TEXT("CARD_LONG_WEAPON");
	auto& Rule = WeaponCfg.EquipRulesByCardId.Add(TEXT("CARD_LONG_WEAPON"));
	Rule.CardId = TEXT("CARD_LONG_WEAPON");
	Rule.bIsEquipment = true;
	Rule.Slot = EHeroKillEquipmentSlot::Weapon;
	Rule.AttackRange = 2;
	FHKBattleFlowKernel Live;
	if (!TestTrue(TEXT("实装射程二武器"), Live.TryStart(WeaponCfg, Err) && Live.TryPlayEquipment(0, 5, Err))) return false;
	TestTrue(TEXT("持武器可及"), Live.PreviewStrikeEligibility(In, Err));
	const auto Before = Live.GetZones().GetLastMoveSeq();
	const uint64 ShufPre = Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
	const uint64 SkillPre = Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	const uint64 AiPre = Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
	In.CostCardIds = {5};
	uint64 Root = 0;
	TestFalse(TEXT("支付武器后失距"), Live.TryBeginStrike(In, Root, Err));
	TestTrue(TEXT("失距原因"), Err.Contains(TEXT("支付移出装备后目标超出剩余攻击范围")));
	TestEqual(TEXT("支付前拒绝不移牌"), Live.GetZones().GetLastMoveSeq(), Before);
	TestEqual(TEXT("不扣出杀次数"), Live.GetStrikesUsedThisTurn(), 0);
	TestEqual(TEXT("失距拒绝三随机流不变"), Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle) + Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill) + Live.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), ShufPre + SkillPre + AiPre);
	In.CostCardIds.Reset();
	TestTrue(TEXT("保留武器重试"), Live.TryBeginStrike(In, Root, Err) && HKLoadoutParity::DeclineAll(Live, Err));
	TestEqual(TEXT("远席实际受伤"), Live.FindPlayer(2)->CurrentHp, 3);
	Rule.bForbidDiscardSelf = true;
	FHKBattleFlowKernel Hammer;
	if (!TestTrue(TEXT("禁自弃装备入槽"), Hammer.TryStart(WeaponCfg, Err) && Hammer.TryPlayEquipment(0, 5, Err))) return false;
	In.TargetSeats = {1};
	In.CostCardIds = {5};
	const auto Seq = Hammer.GetZones().GetLastMoveSeq();
	In.TriggeringEquipEntityId = 5;
	TestFalse(TEXT("博浪锤不能作为自身费用"), Hammer.TryBeginStrike(In, Root, Err));
	TestTrue(TEXT("近席拒绝原因是禁自弃"), Err.Contains(TEXT("禁止弃置自身")));
	TestEqual(TEXT("不移动锤及杀"), Hammer.GetZones().GetLastMoveSeq(), Seq);
	TestEqual(TEXT("拒绝不耗次"), Hammer.GetStrikesUsedThisTurn(), 0);
	In.CostCardIds.Reset();
	TestTrue(TEXT("保留武器命中近席"), Hammer.TryBeginStrike(In, Root, Err) && HKLoadoutParity::DeclineAll(Hammer, Err));
	// 统一响应载荷：单牌+数组双重声明拒绝保留原号零移牌，单底牌数组适配成功。
	{
		FHKBattleFlowStartConfig RespCfg = HeroKillS28BKernelTests::MakeConfig(28411ULL, 2);
		RespCfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		RespCfg.Deck.Entries[1].CardId = TEXT("CARD_DODGE");
		FHKBattleFlowKernel R;
		if (!TestTrue(TEXT("统一响应局开局"), R.TryStart(RespCfg, Err))) return false;
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { R.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		TestTrue(TEXT("出杀进防闪"), R.TryBeginStrike(SIn, Root, Err));
		const uint64 OrigSeq = R.GetOpenRequest().RequestSeq;
		const uint64 MoveBefore = R.GetZones().GetLastMoveSeq();
		const int32 DodgeId = R.GetZones().GetHandCards(1)[0];
		FHKFlowDecisionSubmission Dual = HKLoadoutParity::Reply(R, true);
		Dual.ChosenEntityCardId = DodgeId;
		Dual.ChosenEntityCardIds = { DodgeId };
		TestFalse(TEXT("单牌与数组双重声明拒绝"), R.SubmitDecision(Dual, Err));
		TestEqual(TEXT("双重声明拒绝保留原号"), R.GetOpenRequest().RequestSeq, OrigSeq);
		TestEqual(TEXT("双重声明拒绝零移牌"), R.GetZones().GetLastMoveSeq(), MoveBefore);
		FHKFlowDecisionSubmission NativeArr = HKLoadoutParity::Reply(R, true);
		NativeArr.ChosenEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
		NativeArr.ChosenEntityCardIds = { DodgeId };
		TestFalse(TEXT("原生单牌响应禁止多底牌数组"), R.SubmitDecision(NativeArr, Err));
		TestEqual(TEXT("原生数组拒绝保留原号"), R.GetOpenRequest().RequestSeq, OrigSeq);
		FHKFlowDecisionSubmission ValidSingle = HKLoadoutParity::Reply(R, true);
		ValidSingle.ChosenEntityCardId = DodgeId;
		TestTrue(TEXT("原号单底牌原生响应成功"), R.SubmitDecision(ValidSingle, Err));
		TestEqual(TEXT("适配免伤"), R.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("统一响应守恒"), R.GetZones().VerifyConservation(Err));
	}
	TestTrue(TEXT("结清守恒"), Live.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BEmptyHandAndDyingTest, "HeroKill.S28B.Trigger.EmptyHandDyingAndConvert", HeroKillS28BKernelTests::Flags)
bool FHeroKillS28BEmptyHandAndDyingTest::RunTest(const FString& Parameters)
{
	// 1. 转化出最后一张手牌触发空手 M07 摸 2 + 致濒死救援
	FHKBattleFlowStartConfig Cfg = HeroKillS28BKernelTests::MakeConfig(2842ULL, 2);
	Cfg.OpeningCardsPerSeat = 1;
	Cfg.Seats[1].InitialHp = 1;
	FHKSourceRegistrationSpec Conv;
	Conv.OwnerSeat = 0; Conv.SkillId = TEXT("SK_28B_CONV"); Conv.HandlerId = TEXT("EFF_CONV");
	Conv.Channel = EHKSourceChannel::Active; Conv.bAllowVirtualConvert = true; Conv.MinBackingCards = 1; Conv.MaxBackingCards = 1;
	Conv.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive }; Conv.AllowedAuthRoles = { EHKCardRole::Strike };
	Cfg.AuthSources.Add(Conv);
	FHKFlowListenerSpec Empty;
	Empty.Registration.Category = EHKSourceCategory::Innate; Empty.Registration.OwnerSeat = 0;
	Empty.Registration.SkillId = TEXT("SK_28B_EMP"); Empty.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	Empty.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected; Empty.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Empty.Registration.ListenMoment = EHKAtomicMoment::M07; Empty.Registration.bMandatory = true;
	Empty.Action = EHKFlowListenerAction::DrawCards; Empty.IntParam = 2;
	Cfg.Listeners.Add(Empty);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	uint64 ConvId = 0ULL; uint32 ConvGen = 0U;
	for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == TEXT("SK_28B_CONV")) { ConvId = I.SourceInstanceId; ConvGen = I.SourceGeneration; break; } }
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	In.SourceKey = TEXT("SK_28B_CONV"); In.SourceInstanceId = ConvId; In.SourceGeneration = ConvGen;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("转化打出最后一张手牌触发空手 M07 摸 2"), K.TryBeginStrike(In, Ev, Err));
	TestEqual(TEXT("空手摸 2 后手牌为 2"), K.GetZones().GetHandCards(0).Num(), 2);
	TestTrue(TEXT("放弃闪触发濒死救援窗"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("进入濒死求药"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
	TestTrue(TEXT("放弃救治终局"), HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("席 1 阵亡触发 AllyWin"), K.GetOutcome(), EHKBattleOutcome::AllyWin);
	for (auto Reason : {EHKCardMoveReason::GiveGift, EHKCardMoveReason::DeathZoneClear,
		EHKCardMoveReason::BatchSwap, EHKCardMoveReason::DiscardPhase})
	{
		TestTrue(TEXT("疏财、死亡、睿德和弃牌阶段排除"), FHKCardMoveWritePoint::IsReasonExcludedFromLuckyDraw(Reason));
	}
	TestFalse(TEXT("主动弃牌仍触发"), FHKCardMoveWritePoint::IsReasonExcludedFromLuckyDraw(EHKCardMoveReason::DiscardEffect));
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		const bool bGift = Mode == 0;
		const bool bSwap = Mode == 1;
		const FString Key = bGift ? TEXT("SK_GIVE") : (bSwap ? TEXT("SK_SWAP") : TEXT("SK_REDRAW"));
		auto Skill = HKLoadoutParity::MakeSkill(*Key, EHeroKillSkillTriggerMode::Active, TEXT("ActivePlayPhase"),
			Mode == 2 ? TEXT("Self") : TEXT("Other"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		if (Mode == 2) Skill.Cost.DiscardCount = Skill.CostDiscardCount = 1;
		else
		{
			Skill.Effects[0].HandlerId = bGift ? TEXT("EFF_GIVE_HAND") : TEXT("EFF_SWAP_HANDS");
			Skill.Effects[0].Params.Reset();
		}
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(28431 + Mode, 28431, {Key}, {}, {{Key, Skill}});
		Req.OpeningCardsPerSeat = 1;
		auto Config = HKLoadoutParity::MakeConfig(Req, true);
		auto Lucky = Empty;
		Lucky.bNeedEmptyHandNonExcluded = true;
		Config.Listeners.Add(Lucky);
		FHKBattleFlowKernel Live;
		if (!TestTrue(TEXT("手牌技能局"), Live.TryStart(Config, Err))) return false;
		const auto Mine = Live.GetZones().GetHandCards(0);
		const auto Other = Live.GetZones().GetHandCards(1);
		const auto Pile = Live.GetZones().GetDrawPile();
		const auto Seq = Live.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("错席拒绝"), Live.TryActivateActiveSkill(0, Key, {}, Mode == 2 ? 1 : 0, Err));
		TestEqual(TEXT("错席无移牌"), Live.GetZones().GetLastMoveSeq(), Seq);
		if (!TestTrue(TEXT("按技能提交"), Live.TryActivateActiveSkill(0, Key, Mode == 2 ? Mine : TArray<int32>{}, Mode == 2 ? 0 : 1, Err)))
		{
			AddError(Err);
			return false;
		}
		TestEqual(TEXT("整批结束才判空手"), Live.CountFactsByMoment(EHKAtomicMoment::M07), bSwap ? 0 : 1);
		TestEqual(TEXT("转交仅一批"), Live.CountFactsByMoment(EHKAtomicMoment::M10), bGift ? 1 : 0);
		TestEqual(TEXT("交换仅一批"), Live.CountFactsByMoment(EHKAtomicMoment::M19), bSwap ? 1 : 0);
		TestEqual(TEXT("送空及交换均不补牌，弃空先补二再摸一"), Pile.Num() - Live.GetZones().GetDrawPile().Num(), Mode == 2 ? 3 : 0);
		if (bGift || bSwap)
		{
			TestTrue(TEXT("受领人收到实体"), Live.GetZones().GetHandCards(1).Contains(Mine[0]));
			TestEqual(TEXT("交换拿到对方原牌或送空"), Live.GetZones().GetHandCards(0), bSwap ? Other : TArray<int32>{});
		}
		else
		{
			TestEqual(TEXT("弃空并完成等量摸牌"), Live.GetZones().GetHandCards(0).Num(), 3);
			TestTrue(TEXT("原手牌进入弃堆"), Live.GetZones().GetDiscardPile().Contains(Mine[0]));
		}
		TestTrue(TEXT("手牌技能后可继续"), Live.GetZones().VerifyConservation(Err) && Live.TryEndPlay(0, Err));
	}
	for (auto Reason : {EHKCardMoveReason::GiveGift, EHKCardMoveReason::DeathZoneClear,
		EHKCardMoveReason::BatchSwap, EHKCardMoveReason::DiscardPhase, EHKCardMoveReason::DiscardEffect})
	{
		auto Scenario = HeroKillS28BKernelTests::MakeConfig(28425, 2);
		Scenario.OpeningCardsPerSeat = 1;
		auto Lucky = Empty;
		Lucky.bNeedEmptyHandNonExcluded = true;
		Scenario.Listeners.Add(Lucky);
		FHKBattleFlowKernel Battle;
		if (!TestTrue(TEXT("空手排除开局"), Battle.TryStart(Scenario, Err))) return false;
		const int32 Last = Battle.GetZones().GetHandCards(0)[0];
		FHKCardMoveWriteInput Move;
		Move.ActorSeat = Move.TurnOwnerSeat = 0;
		Move.Reason = Reason;
		Move.ReasonTag = TEXT("LastHand");
		const bool bSend = Reason == EHKCardMoveReason::GiveGift || Reason == EHKCardMoveReason::BatchSwap;
		Move.BatchRequest.Items.Add({Last, FHeroKillCardLocation::MakeHand(0),
			bSend ? FHeroKillCardLocation::MakeHand(1) : FHeroKillCardLocation::MakeDiscardPile()});
		if (Reason == EHKCardMoveReason::BatchSwap)
		{
			const int32 Other = Battle.GetZones().GetHandCards(1)[0];
			Move.BatchRequest.Items.Add({Other, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeHand(0)});
		}
		const int32 DrawBefore = Battle.GetZones().GetDrawPile().Num();
		FHKCardMoveWriteResult Result;
		if (!TestTrue(TEXT("同局提交并结清监听"), Battle.TestOnly_CommitMoveBatch(MoveTemp(Move), Result, Err)))
		{
			AddError(Err);
			return false;
		}
		const auto& Zones = Battle.GetZones();
		const int32 Drawn = Reason == EHKCardMoveReason::DiscardEffect ? 2 : 0;
		TestEqual(TEXT("仅主动弃牌触发强运"), DrawBefore - Zones.GetDrawPile().Num(), Drawn);
		TestEqual(TEXT("结清手数"), Zones.GetHandCards(0).Num(), Reason == EHKCardMoveReason::BatchSwap ? 1 : Drawn);
		TestFalse(TEXT("无残留请求"), Battle.HasOpenRequest());
		TestTrue(TEXT("守恒"), Zones.VerifyConservation(Err));
		TestEqual(TEXT("入区与实体数一致"), Battle.CountFactsByMoment(EHKAtomicMoment::M04),
			Reason == EHKCardMoveReason::BatchSwap ? 2 : 1 + Drawn);
		TestEqual(TEXT("离区与入区对应"), Battle.CountFactsByMoment(EHKAtomicMoment::M03), Battle.CountFactsByMoment(EHKAtomicMoment::M04));
		TestEqual(TEXT("赠送只记一次"), Battle.CountFactsByMoment(EHKAtomicMoment::M10), Reason == EHKCardMoveReason::GiveGift ? 1 : 0);
		TestTrue(TEXT("原持有者失牌"), Battle.CountFactsByMoment(EHKAtomicMoment::M05) >= 1);
		TestFalse(TEXT("原手牌离开持有者"), Zones.GetHandCards(0).Contains(Last));
		const auto* EmptyFact = Result.Projections.FindByPredicate([](const auto& Fact){ return Fact.Moment == EHKAtomicMoment::M07; });
		if (Reason == EHKCardMoveReason::BatchSwap)
		{
			TestTrue(TEXT("交换结束手牌仍为一张，无空手事实"), !EmptyFact && Zones.GetHandCards(0).Num() == 1);
		}
		else if (TestNotNull(TEXT("空手事实"), EmptyFact))
		{
			TestEqual(TEXT("排除标记"), EmptyFact->ReasonTag.Contains(TEXT("Excluded")), Reason != EHKCardMoveReason::DiscardEffect);
		}
	}
	// 真实弃牌阶段仍须保留存活者的手牌上限，超量提交不应触发空手。
	{
		auto Config = HeroKillS28BKernelTests::MakeConfig(28426, 3);
		Config.Seats[0].InitialHp = 1;
		Empty.bNeedEmptyHandNonExcluded = true;
		Config.Listeners.Add(Empty);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("弃牌局开局"), B.TryStart(Config, Err) && B.TryEndPlay(0, Err))) return false;
		const auto Cards = B.GetZones().GetHandCards(0);
		const int32 Pile = B.GetZones().GetDrawPile().Num();
		const auto Before = B.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("超量弃到空手拒绝"), B.TryDiscardForTurn(0, Cards, Err));
		TestEqual(TEXT("拒绝零移牌"), B.GetZones().GetLastMoveSeq(), Before);
		TestTrue(TEXT("只弃超出上限的牌"), B.TryDiscardForTurn(0, {Cards[0]}, Err));
		TestEqual(TEXT("保留最后一张"), B.GetZones().GetHandCards(0), TArray<int32>{Cards[1]});
		TestEqual(TEXT("未触发补摸"), B.GetZones().GetDrawPile().Num(), Pile);
		TestEqual(TEXT("阶段弃牌一次"), B.CountFactsByMoment(EHKAtomicMoment::T14), 1);
		TestEqual(TEXT("未空手"), B.CountFactsByMoment(EHKAtomicMoment::M07), 0);
		TestEqual(TEXT("弃牌提交后进入结束阶段"), B.GetPhase(), EHeroKillTurnPhase::End);
		TestTrue(TEXT("结束阶段推进至次席"), B.TryAdvancePhase(Err) && B.GetTurnOwnerSeat() == 1);
		const FString AuraId = TEXT("SK_LIMIT_MINUS");
		auto& Hero = Config.SeatLoadouts.FindOrAdd(0).Hero;
		Hero.HeroId = TEXT("HERO_LIMIT");
		Hero.MaxHp = 4;
		Hero.InitialHp = 1;
		Hero.InnateSkillIds = {AuraId};
		auto& Aura = Config.LoadoutCatalog.SkillsById.Add(AuraId);
		Aura.SkillId = Aura.Name = AuraId;
		Aura.bEnabled = true;
		Aura.TriggerMode = EHeroKillSkillTriggerMode::Passive;
		Aura.TargetRule = TEXT("Self");
		Aura.Effects = {HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_HAND_LIMIT"), TEXT("HandLimitDelta"), -1)};
		FHKBattleFlowKernel Zero;
		if (!TestTrue(TEXT("手牌上限归零局"), Zero.TryStart(Config, Err) && Zero.TryEndPlay(0, Err))) return false;
		const auto All = Zero.GetZones().GetHandCards(0);
		const auto Stock = Zero.GetZones().GetDrawPile();
		if (!TestTrue(TEXT("真实弃牌阶段弃至空手"), Zero.TryDiscardForTurn(0, All, Err))) return false;
		TestEqual(TEXT("弃空只发一次"), Zero.CountFactsByMoment(EHKAtomicMoment::M07), 1);
		TestTrue(TEXT("弃牌阶段空手不补摸"), Zero.GetZones().GetHandCards(0).IsEmpty() && Zero.GetZones().GetDrawPile() == Stock);
		TestTrue(TEXT("弃空后可继续"), Zero.TryAdvancePhase(Err) && Zero.GetTurnOwnerSeat() == 1);
	}
	{
		auto Config = HeroKillS28BKernelTests::MakeConfig(28427, 3);
		Config.OpeningCardsPerSeat = 1;
		Config.Seats[1].InitialHp = 1;
		Empty.Registration.OwnerSeat = 1;
		Empty.bNeedEmptyHandNonExcluded = true;
		Config.Listeners.Add(Empty);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("非终局清区局开局"), B.TryStart(Config, Err))) return false;
		const int32 Last = B.GetZones().GetHandCards(1)[0];
		const int32 Pile = B.GetZones().GetDrawPile().Num();
		FHKDamageInput Damage;
		Damage.SourceSeat = 0;
		Damage.TargetSeat = 1;
		Damage.BaseAmount = 1;
		if (!TestTrue(TEXT("实际死亡清区"), B.TryBeginDamage(Damage, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err))) return false;
		TestTrue(TEXT("非终局死者最后一牌入弃堆"), !B.FindPlayer(1)->bAlive && B.GetZones().GetDiscardPile().Contains(Last));
		TestTrue(TEXT("原席无补摸"), B.GetZones().GetHandCards(1).IsEmpty() && B.GetZones().GetDrawPile().Num() == Pile);
		TestEqual(TEXT("只清区一次"), B.CountFactsByMoment(EHKAtomicMoment::L11), 1);
		TestTrue(TEXT("死亡空手排除"), B.GetPublishedFacts().ContainsByPredicate([](const auto& F)
		{
			return F.Moment == EHKAtomicMoment::M07 && F.Participants.AffectedSeat == 1 && F.ReasonTag == TEXT("Excluded:DeathZoneClear");
		}));
		TestTrue(TEXT("后续仍能行动"), B.TryEndPlay(0, Err) && B.GetZones().VerifyConservation(Err));
	}
	Cfg.SeatProfiles.FindOrAdd(1).bHasFarewellBeforeRescue = true;
	FHKBattleFlowKernel Dying;
	if (!TestTrue(TEXT("诀别开局"), Dying.TryStart(Cfg, Err))) return false;
	FHKDamageInput Damage;
	Damage.SourceSeat = 0;
	Damage.TargetSeat = 1;
	Damage.BaseAmount = 1;
	TestTrue(TEXT("进入濒死"), Dying.TryBeginDamage(Damage, Ev, Err));
	TestEqual(TEXT("诀别先行"), Dying.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingFarewell);
	TestTrue(TEXT("放弃诀别"), Dying.SubmitDecision(HKLoadoutParity::Reply(Dying, false), Err));
	TestEqual(TEXT("再问求药"), Dying.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
	TestTrue(TEXT("求药结清"), HKLoadoutParity::DeclineAll(Dying, Err));
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BObserverAndInteractionTest, "HeroKill.S28B.Observer.PindianGongxinHarvestSheshen", HeroKillS28BKernelTests::Flags)
bool FHeroKillS28BObserverAndInteractionTest::RunTest(const FString& Parameters)
{
	// 1. 暗拼点双席封存期间旁观者不可见暗牌
	FHKBattleFlowStartConfig Cfg = HeroKillS28BKernelTests::MakeConfig(2843ULL, 3);
	FHKSourceRegistrationSpec PindAuth;
	PindAuth.OwnerSeat = 0; PindAuth.SkillId = TEXT("SK_PIND"); PindAuth.HandlerId = TEXT("EFF_PIND");
	PindAuth.Channel = EHKSourceChannel::Active; PindAuth.bAllowZeroBacking = true; PindAuth.bSingleUseOpportunity = true;
	PindAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialPindian };
	FHKSourceRegistrationSpec GxAuth = PindAuth; GxAuth.SkillId = TEXT("SK_GX"); GxAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialGongxin };
	FHKSourceRegistrationSpec ShAuth = PindAuth; ShAuth.SkillId = TEXT("SK_SH"); ShAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialDirectAssign }; ShAuth.MaxAssignDrawCount = 2;
	Cfg.AuthSources = { PindAuth, GxAuth, ShAuth };

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	auto FindAuth = [&](const TCHAR* Id, uint64& OutId, uint32& OutGen)
	{
		for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == Id) { OutId = I.SourceInstanceId; OutGen = I.SourceGeneration; return true; } }
		return false;
	};
	uint64 AId = 0ULL; uint32 AGen = 0U; uint64 Ev = 0ULL;
	TestTrue(TEXT("找拼点源"), FindAuth(TEXT("SK_PIND"), AId, AGen));
	FHKSpecialInteractionInput PIn; PIn.Kind = EHKSpecialInteractionKind::Pindian; PIn.ActorSeat = 0; PIn.TargetSeat = 1;
	PIn.SourceKey = TEXT("SK_PIND"); PIn.SourceInstanceId = AId; PIn.SourceGeneration = AGen;
	TestTrue(TEXT("发起暗拼点"), K.TryBeginSpecialInteraction(PIn, Ev, Err));
	FHKFlowDecisionSubmission S0 = HKLoadoutParity::Reply(K, true); S0.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("席0封存拼点牌"), K.SubmitDecision(S0, Err));
	TestFalse(TEXT("暗拼点期间旁观席2不可见席1请求明细"), K.BuildObserverView(2).VisibleRequest.bOpen);
	for (int32 Viewer = 0; Viewer < 3; ++Viewer)
	{
		const FHKObserverView PV = K.BuildObserverView(Viewer);
		TestTrue(TEXT("拼点未揭示前无公开拼点牌"), PV.RevealedPindianCardIds.IsEmpty());
		for (int32 Other = 0; Other < 3; ++Other)
		{
			if (Other == Viewer) continue;
			for (int32 HiddenId : K.GetZones().GetHandCards(Other))
			{
				TestFalse(TEXT("拼点期间观察者不泄露他席暗手"), PV.ViewerHandEntityIds.Contains(HiddenId));
			}
		}
	}
	FHKFlowDecisionSubmission S1 = HKLoadoutParity::Reply(K, true); S1.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("席1封存共同揭示"), K.SubmitDecision(S1, Err));
	TestEqual(TEXT("揭示后全席可见 2 张拼点牌"), K.BuildObserverView(2).RevealedPindianCardIds.Num(), 2);

	// 2. 攻心先猜花色期间他席不可见请求
	TestTrue(TEXT("找攻心源"), FindAuth(TEXT("SK_GX"), AId, AGen));
	FHKSpecialInteractionInput GIn; GIn.Kind = EHKSpecialInteractionKind::Gongxin; GIn.ActorSeat = 0; GIn.TargetSeat = 1;
	GIn.SourceKey = TEXT("SK_GX"); GIn.SourceInstanceId = AId; GIn.SourceGeneration = AGen;
	TestTrue(TEXT("发起攻心"), K.TryBeginSpecialInteraction(GIn, Ev, Err));
	TestFalse(TEXT("攻心期间他席不可见猜色请求"), K.BuildObserverView(2).VisibleRequest.bOpen);
	for (int32 Viewer = 0; Viewer < 3; ++Viewer)
	{
		const FHKObserverView GV = K.BuildObserverView(Viewer);
		TestEqual(TEXT("攻心猜测前全席不公开实体"), GV.RevealedGongxinCardId, FHeroKillEntityCard::InvalidEntityCardId);
		for (int32 Other = 0; Other < 3; ++Other)
		{
			if (Other == Viewer) continue;
			for (int32 HiddenId : K.GetZones().GetHandCards(Other))
			{
				TestFalse(TEXT("攻心猜测前不泄露他席暗手"), GV.ViewerHandEntityIds.Contains(HiddenId));
			}
		}
	}
	FHKFlowDecisionSubmission GSub = HKLoadoutParity::Reply(K, true); GSub.ChosenSuit = EHeroKillCardSuit::Heart;
	TestTrue(TEXT("提交攻心猜色"), K.SubmitDecision(GSub, Err));
	for (int32 Viewer = 0; Viewer < 3; ++Viewer)
	{
		const FHKObserverView GVAfter = K.BuildObserverView(Viewer);
		TestTrue(TEXT("攻心揭示后全席可见实体"), GVAfter.RevealedGongxinCardId != FHeroKillEntityCard::InvalidEntityCardId);
		for (int32 Other = 0; Other < 3; ++Other)
		{
			if (Other == Viewer) continue;
			for (int32 HiddenId : K.GetZones().GetHandCards(Other))
			{
				TestFalse(TEXT("攻心揭示后不泄露他席暗手"), GVAfter.ViewerHandEntityIds.Contains(HiddenId));
			}
		}
	}

	// 3. 舍身直接分配私密暂存区他席不可见且不经发动者手牌
	TestTrue(TEXT("找舍身源"), FindAuth(TEXT("SK_SH"), AId, AGen));
	const int32 ActorHandBeforeSh = K.GetZones().GetHandCards(0).Num();
	FHKSpecialInteractionInput DIn; DIn.Kind = EHKSpecialInteractionKind::DirectAssignDraw; DIn.ActorSeat = 0; DIn.DrawCount = 2;
	DIn.SourceKey = TEXT("SK_SH"); DIn.SourceInstanceId = AId; DIn.SourceGeneration = AGen;
	TestTrue(TEXT("发起舍身"), K.TryBeginSpecialInteraction(DIn, Ev, Err));
	TestEqual(TEXT("舍身暂存不经发动者手牌"), K.GetZones().GetHandCards(0).Num(), ActorHandBeforeSh);
	for (int32 Viewer = 0; Viewer < 3; ++Viewer)
	{
		const FHKObserverView SV = K.BuildObserverView(Viewer);
		TestEqual(TEXT("舍身私密暂存期仅发动者可见请求"), SV.VisibleRequest.bOpen, Viewer == 0);
		for (int32 Other = 0; Other < 3; ++Other)
		{
			if (Other == Viewer) continue;
			for (int32 HiddenId : K.GetZones().GetHandCards(Other))
			{
				TestFalse(TEXT("舍身暂存期不泄露他席暗手"), SV.ViewerHandEntityIds.Contains(HiddenId));
			}
		}
	}
	FHKFlowDecisionSubmission DSub = HKLoadoutParity::Reply(K, true); DSub.ChosenTargetSeats = { 1, 2 };
	TestTrue(TEXT("提交舍身分配"), K.SubmitDecision(DSub, Err));
	TestEqual(TEXT("舍身分配给他人后发动者手牌不变"), K.GetZones().GetHandCards(0).Num(), ActorHandBeforeSh);
	for (int32 Viewer = 0; Viewer < 3; ++Viewer)
	{
		const FHKObserverView SVAfter = K.BuildObserverView(Viewer);
		for (int32 Other = 0; Other < 3; ++Other)
		{
			if (Other == Viewer) continue;
			for (int32 HiddenId : K.GetZones().GetHandCards(Other))
			{
				TestFalse(TEXT("舍身分配后不泄露他席暗手"), SVAfter.ViewerHandEntityIds.Contains(HiddenId));
			}
		}
	}

	// 4. 五谷丰登公开池全席可见
	int32 HarvId = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : K.GetZones().GetDrawPile())
	{
		if (K.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_HARVEST")) { HarvId = CId; break; }
	}
	TestTrue(TEXT("给席 0 准备五谷"), HarvId != FHeroKillEntityCard::InvalidEntityCardId && K.TestOnly_MoveCardDirect(HarvId, FHeroKillCardLocation::MakeHand(0), Err));
	FHKTrickActionInput HIn; HIn.ActorSeat = 0; HIn.Kind = EHKTrickKind::Harvest; HIn.EffectiveCardId = TEXT("CARD_HARVEST");
	HIn.BackingCardIds = { HarvId }; HIn.TargetSeats = { 0, 1, 2 }; HIn.Amount = 1;
	TestTrue(TEXT("发起五谷丰登"), K.TryBeginTrick(HIn, Ev, Err));
	while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
	{
		TestTrue(TEXT("放弃无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	}
	TestEqual(TEXT("进入五谷选牌"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::HarvestPickCard);
	TestEqual(TEXT("五谷公开池 3 张对全席公开"), K.GetActiveHarvestPool().Num(), 3);
	// 逐席公开视图与暗手牌隔离校验
	for (int32 Viewer = 0; Viewer < 3; ++Viewer)
	{
		const FHKObserverView V = K.BuildObserverView(Viewer);
		TestEqual(TEXT("逐席公开池内容一致"), V.PublicHarvestPoolCardIds, K.GetActiveHarvestPool());
		TestEqual(TEXT("观察者可见自身手牌数"), V.ViewerHandEntityIds.Num(), K.GetZones().GetHandCards(Viewer).Num());
		for (int32 Other = 0; Other < 3; ++Other)
		{
			if (Other == Viewer) continue;
			for (int32 HiddenId : K.GetZones().GetHandCards(Other))
			{
				TestFalse(TEXT("观察者视图严禁泄露他席暗手牌"), V.ViewerHandEntityIds.Contains(HiddenId));
			}
		}
	}
	for (int32 Guard = 0; K.HasOpenRequest() && Guard < 12; ++Guard)
	{
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::HarvestPickCard)
		{
			FHKFlowDecisionSubmission Pick = HKLoadoutParity::Reply(K, true); Pick.ChosenEntityCardId = K.GetActiveHarvestPool()[0];
			TestTrue(TEXT("逐席选五谷牌"), K.SubmitDecision(Pick, Err));
		}
		else { TestTrue(TEXT("结清无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err)); }
	}
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
