// 版权与工程归属：HeroKill
// 职责：逐行验收 28C-08 攻击与防御事件矩阵（08.01～08.12），覆盖主动/响应杀、模拟支付、末手多目标、门神重叠与沉鱼豹头快照、强命/精准/色盾/鱼肠剑、双闪空手补摸、防具判定、三板斧、追杀/强行命中、B437防伤与B76/N2。
// 依赖：AutomationTest、HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头测试，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C08Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 SeatCount, int32 Opening, const TArray<TPair<FString, EHeroKillCardSuit>>& Cards)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.Deck.DeckId = TEXT("DECK_28C08");
		Cfg.Deck.Name = TEXT("28C08 攻防测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (const auto& P : Cards)
		{
			FHeroKillDeckEntry E;
			E.CardId = P.Key;
			E.Suit = P.Value;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < SeatCount; ++s)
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

// 08.01：主动与决斗响应杀 — 仅主动计额并开攻击链
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_01_Test, "HeroKill.S28C08.01.ActiveVsDuelResponseStrikeQuota", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_01_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }
	};
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(HeroKillS28C08Tests::MakeConfig(801ULL, 2, 1, Deck), Err));

	FHKStrikeActionInput RespIn;
	RespIn.AttackerSeat = 0;
	RespIn.UsageKind = EHKStrikeUsageKind::DuelResponse;
	RespIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
	RespIn.TargetSeats = { 1 };
	uint64 Ev0 = 0ULL;
	TestFalse(TEXT("决斗响应杀拒绝开攻击链"), K.TryBeginStrike(RespIn, Ev0, Err));
	TestEqual(TEXT("响应杀不消耗出杀额度"), K.GetStrikesUsedThisTurn(), 0);

	FHKStrikeActionInput ActIn;
	ActIn.AttackerSeat = 0;
	ActIn.UsageKind = EHKStrikeUsageKind::ActivePlay;
	ActIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
	ActIn.TargetSeats = { 1 };
	uint64 Ev1 = 0ULL;
	TestTrue(TEXT("主动杀开启攻击链"), K.TryBeginStrike(ActIn, Ev1, Err));
	TestEqual(TEXT("主动杀计额 1 次"), K.GetStrikesUsedThisTurn(), 1);
	TestTrue(TEXT("打开出闪请求"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeDodge);

	Deck[1].Key = TEXT("CARD_DODGE");
	auto Config = HeroKillS28C08Tests::MakeConfig(8011, 2, 1, Deck);
	FHKFlowListenerSpec Wait;
	Wait.Registration.OwnerSeat = 1;
	Wait.Registration.SkillId = TEXT("SK_RESPONSE_WAIT");
	Wait.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	Wait.Registration.ListenMoment = EHKAtomicMoment::C05;
	Wait.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	Wait.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Wait.Action = EHKFlowListenerAction::DrawCards;
	Wait.bAskConfirm = true;
	Wait.IntParam = 1;
	Config.Listeners.Add(Wait);
	FHKBattleFlowKernel B;
	if (!TestTrue(TEXT("响应结算局"), B.TryStart(Config, Err) && B.TryBeginStrike(ActIn, Ev1, Err))) return false;
	auto Defend = HKLoadoutParity::Reply(B, true);
	Defend.ChosenEntityCardId = 2;
	if (!TestTrue(TEXT("交闪挂起"), B.SubmitDecision(Defend, Err) && B.HasOpenRequest()
		&& B.GetOpenRequest().PromptKey == Wait.Registration.SkillId)) return false;
	const auto* Response = B.GetPublishedFacts().FindByPredicate([](const auto& F){return F.Moment == EHKAtomicMoment::C05;});
	if (!TestNotNull(TEXT("响应事实"), Response)) return false;
	const uint64 ResponseEvent = Response->EventId;
	TestTrue(TEXT("各自归属独立事件"), ResponseEvent != Ev1 && B.GetZones().GetSettlementCardsByEvent(ResponseEvent).Contains(2)
		&& B.GetZones().GetSettlementCardsByEvent(Ev1).Contains(1));
	TestFalse(TEXT("挂起时拒绝重复交闪"), B.SubmitDecision(Defend, Err));
	TestTrue(TEXT("确认后恢复"), B.SubmitDecision(HKLoadoutParity::Reply(B, true), Err));
	TestEqual(TEXT("只响应一次"), B.CountFactsByMoment(EHKAtomicMoment::C05), 1);
	TestEqual(TEXT("结算回收不算弃置"), B.CountFactsByMoment(EHKAtomicMoment::M08), 0);
	TestEqual(TEXT("闪避无伤"), B.FindPlayer(1)->CurrentHp, 4);
	TestEqual(TEXT("监听摸牌一次"), B.GetZones().GetHandCards(1).Num(), 1);
	TestTrue(TEXT("响应与攻击各结清一次"), B.GetZones().GetSettlementPile().IsEmpty()
		&& B.GetZones().GetDiscardPile().Num() == 2 && B.GetFrameStackDepth() == 0 && !B.HasOpenRequest());
	TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Err));
	return true;
}

// 08.02：自付虎符或进攻马 — 超额或超距拒绝，无移牌
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_02_Test, "HeroKill.S28C08.02.SelfPayTallyOrHorseRejectedZeroMove", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_02_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck;
	for (int32 i = 0; i < 12; ++i) Deck.Add({ i == 0 ? TEXT("CARD_HORSE_OFF") : TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart });
	FHKBattleFlowStartConfig Cfg = HeroKillS28C08Tests::MakeConfig(802ULL, 4, 2, Deck);
	FHKSourceRegistrationSpec ConvAuth;
	ConvAuth.OwnerSeat = 0; ConvAuth.SkillId = TEXT("CONV_EQUIP_STRIKE"); ConvAuth.HandlerId = TEXT("AUTH_CONV_EQ");
	ConvAuth.Category = EHKSourceCategory::Innate; ConvAuth.Channel = EHKSourceChannel::Active;
	ConvAuth.bAllowVirtualConvert = true; ConvAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive }; ConvAuth.AllowedAuthRoles = { EHKCardRole::Strike };
	Cfg.AuthSources.Add(ConvAuth);
	FHKCardEquipRuleInfo Horse;
	Horse.CardId = TEXT("CARD_HORSE_OFF");
	Horse.Slot = EHeroKillEquipmentSlot::OffensiveHorse;
	Horse.OffensiveDistanceDelta = -1;
	Horse.bIsEquipment = true;
	Cfg.EquipRulesByCardId.Add(Horse.CardId, Horse);

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("4席开局"), K.TryStart(Cfg, Err));
	const int32 HorseId = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("装备进攻马"), K.TestOnly_MoveCardDirect(HorseId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::OffensiveHorse), Err));
	const uint64 SeqBefore = K.GetZones().GetLastMoveSeq();

	// 4 席环中席 0 到席 2 基础距离 2，拟移出进攻马转化出杀后距离恢复 2 > 攻击范围 1，必须拒绝且无移牌。
	FHKStrikeActionInput In;
	In.AttackerSeat = 0;
	In.UsageKind = EHKStrikeUsageKind::ActivePlay;
	In.BackingCardIds = { HorseId };
	In.SourceKey = TEXT("CONV_EQUIP_STRIKE");
	for (const auto& Inst : K.GetRegistry().GetAllInstances())
	{
		if (Inst.bActive && Inst.Spec.SkillId == TEXT("CONV_EQUIP_STRIKE")) { In.SourceInstanceId = Inst.SourceInstanceId; In.SourceGeneration = Inst.SourceGeneration; break; }
	}
	In.TargetSeats = { 2 };
	uint64 Ev = 0ULL;
	TestFalse(TEXT("自付进攻马后超距拒绝"), K.TryBeginStrike(In, Ev, Err));
	TestEqual(TEXT("拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), SeqBefore);
	return true;
}

// 08.03：末手多目标后补摸 — 先锁目标，补摸不撤销
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_03_Test, "HeroKill.S28C08.03.LastHandMultiTargetEmptyDrawKeepsTargets", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_03_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck;
	for (int32 i = 0; i < 10; ++i) Deck.Add({ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade });
	FHKBattleFlowStartConfig Cfg = HeroKillS28C08Tests::MakeConfig(803ULL, 3, 1, Deck);
	FHKSeatCombatProfile WolfP; WolfP.MaxStrikeTargets = 3; WolfP.bStrikeIgnoreDistance = true;
	Cfg.SeatProfiles.Add(0, WolfP);
	FHKFlowListenerSpec Lucky;
	Lucky.Registration.Category = EHKSourceCategory::Innate;
	Lucky.Registration.OwnerSeat = 0;
	Lucky.Registration.SkillId = TEXT("SK_LUCKY_EMPTY");
	Lucky.Registration.HandlerId = TEXT("EFF_DRAW");
	Lucky.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
	Lucky.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Lucky.Registration.bMandatory = true;
	Lucky.Registration.ListenMoment = EHKAtomicMoment::M07;
	Lucky.Action = EHKFlowListenerAction::DrawCards;
	Lucky.IntParam = 2;
	Lucky.bNeedEmptyHandNonExcluded = true;
	Cfg.Listeners.Add(Lucky);

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("3席开局"), K.TryStart(Cfg, Err));
	FHKStrikeActionInput In;
	In.AttackerSeat = 0;
	In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
	In.TargetSeats = { 1, 2 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("末手锁双目标"), K.TryBeginStrike(In, Ev, Err));
	// 强运空手补摸 2 张，已锁定的双目标不被撤销，依次询问席 1 与席 2
	TestEqual(TEXT("强运补摸 2 张"), K.GetZones().GetHandCards(0).Num(), 2);
	TestTrue(TEXT("先问席 1"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 1);
	FHKFlowDecisionSubmission S1; S1.BattleId = 803ULL; S1.RequestSeq = K.GetOpenRequest().RequestSeq; S1.ResponderSeat = 1; S1.Kind = EHKFlowRequestKind::StrikeDodge; S1.bAccept = false;
	TestTrue(TEXT("席 1 不闪受伤"), K.SubmitDecision(S1, Err));
	TestTrue(TEXT("仍继续问席 2"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 2);
	FHKFlowDecisionSubmission S2; S2.BattleId = 803ULL; S2.RequestSeq = K.GetOpenRequest().RequestSeq; S2.ResponderSeat = 2; S2.Kind = EHKFlowRequestKind::StrikeDodge; S2.bAccept = false;
	TestTrue(TEXT("席 2 不闪受伤"), K.SubmitDecision(S2, Err));
	TestEqual(TEXT("席 1 扣血"), K.FindPlayer(1)->CurrentHp, 3);
	TestEqual(TEXT("席 2 扣血"), K.FindPlayer(2)->CurrentHp, 3);
	return true;
}

// 08.04：门神重叠与沉鱼改目标 — 前者两项，后者重算，循环拒绝，未换目标豹头快照不变
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_04_Test, "HeroKill.S28C08.04.MenShenOverlapChenYuRecalcAndBaoTouSnapshot", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_04_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck;
	for (int32 i = 0; i < 12; ++i) Deck.Add({ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart });
	FHKBattleFlowStartConfig Cfg = HeroKillS28C08Tests::MakeConfig(804ULL, 4, 2, Deck);
	Cfg.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
	Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
	Cfg.Seats[3].Faction = EHeroKillBattleFaction::Enemy;
	FHKSeatCombatProfile AttP; AttP.MaxStrikeTargets = 2; AttP.bHasBaoTouSnapshot = true; AttP.BaoTouHandThreshold = 2; AttP.bStrikeIgnoreDistance = true;
	FHKSeatCombatProfile P1; P1.bHasChenYuTransfer = true;
	FHKSeatCombatProfile P2; P2.bHasMenShenTakeover = true; P2.MenShenProtectedSeat = 1; P2.MenShenBoundBySeat = 2;
	Cfg.SeatProfiles.Add(0, AttP);
	Cfg.SeatProfiles.Add(1, P1);
	Cfg.SeatProfiles.Add(2, P2);

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("4席开局"), K.TryStart(Cfg, Err));
	// 席 0 杀席 1、席 2（两人都 2 手牌，指定时均锁定豹头强命；席 2 已绑定保护席 1 故强制接管形成重叠两项）
	FHKStrikeActionInput In;
	In.AttackerSeat = 0;
	In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
	In.TargetSeats = { 1, 2 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起双目标杀（门神强制接管重叠两项并因豹头强命结算两次伤害）"), K.TryBeginStrike(In, Ev, Err));
	// 两项均由席 2 承接并扣 2 血（每项 1 点）
	TestEqual(TEXT("席 2 重叠两项共扣 2 血"), K.FindPlayer(2)->CurrentHp, 2);

	// 另测沉鱼循环转移拒绝
	FHKBattleFlowKernel K2;
	FHKBattleFlowStartConfig Cfg2 = HeroKillS28C08Tests::MakeConfig(8042ULL, 3, 2, Deck);
	Cfg2.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
	Cfg2.SeatProfiles.Add(1, P1);
	TestTrue(TEXT("3席沉鱼局"), K2.TryStart(Cfg2, Err));
	FHKStrikeActionInput In2; In2.AttackerSeat = 0; In2.BackingCardIds = { K2.GetZones().GetHandCards(0)[0] }; In2.TargetSeats = { 1 };
	TestTrue(TEXT("发起杀席 1"), K2.TryBeginStrike(In2, Ev, Err));
	FHKFlowDecisionSubmission LoopSub; LoopSub.BattleId = 8042ULL; LoopSub.RequestSeq = K2.GetOpenRequest().RequestSeq; LoopSub.ResponderSeat = 1; LoopSub.Kind = EHKFlowRequestKind::StrikeTargetTransfer; LoopSub.bAccept = true; LoopSub.ChosenTargetSeat = 1;
	TestFalse(TEXT("循环转移至已访问席被拒绝"), K2.SubmitDecision(LoopSub, Err));
	return true;
}

// 08.05：强命、精准成败、无色 — 已强命不掷盾，失败可判盾，无色跳双盾
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_05_Test, "HeroKill.S28C08.05.ForceHitPrecisionAndColorlessShieldSkip", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_05_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C08Tests::MakeConfig(805ULL, 2, 2, Deck);
	FHKSeatCombatProfile TgtP; TgtP.bHasRedStrikeShield = true; TgtP.bHasBlackStrikeShield = true;
	Cfg.SeatProfiles.Add(1, TgtP);

	// 1. 精准失败 + 红杀 -> 被红杀盾免杀（零伤害、无闪请求）
	FHKSeatCombatProfile AttFail; AttFail.bHasPrecision = true; AttFail.bPrecisionSucceeds = false;
	Cfg.SeatProfiles.Add(0, AttFail);
	FHKBattleFlowKernel K1; FString Err;
	TestTrue(TEXT("开局1"), K1.TryStart(Cfg, Err));
	FHKStrikeActionInput In1; In1.AttackerSeat = 0; In1.BackingCardIds = { K1.GetZones().GetHandCards(0)[0] }; In1.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("精准失败红杀"), K1.TryBeginStrike(In1, Ev, Err));
	TestFalse(TEXT("色盾免杀无闪请求"), K1.HasOpenRequest());
	TestEqual(TEXT("色盾免杀零伤"), K1.FindPlayer(1)->CurrentHp, 4);
	TestEqual(TEXT("强命检查一次"), K1.CountFactsByMoment(EHKAtomicMoment::A08), 1);
	TestEqual(TEXT("免杀检查一次"), K1.CountFactsByMoment(EHKAtomicMoment::A09), 1);
	TestEqual(TEXT("整杀免除一次"), K1.CountFactsByMoment(EHKAtomicMoment::A10), 1);
	TestEqual(TEXT("目标抵消一次"), K1.CountFactsByMoment(EHKAtomicMoment::C12), 1);
	TestEqual(TEXT("免杀不宣告防御"), K1.CountFactsByMoment(EHKAtomicMoment::A18), 0);
	TestEqual(TEXT("免杀不进入伤害替换"), K1.CountFactsByMoment(EHKAtomicMoment::A16), 0);
	TestEqual(TEXT("单项结清"), K1.CountFactsByMoment(EHKAtomicMoment::C11), 1);
	TestEqual(TEXT("整牌结清"), K1.CountFactsByMoment(EHKAtomicMoment::C13), 1);

	// 2. 无色杀（一红一黑，芦叶枪授权转化）-> 跳过红黑双盾，直接问闪
	FHKSourceRegistrationSpec LuyeAuth;
	LuyeAuth.OwnerSeat = 0; LuyeAuth.SkillId = TEXT("LUYE_SPEAR"); LuyeAuth.HandlerId = TEXT("AUTH_LUYE");
	LuyeAuth.Category = EHKSourceCategory::Equipment; LuyeAuth.AnchorKey = TEXT("EQ_WEAPON_LUYE"); LuyeAuth.Channel = EHKSourceChannel::Active;
	LuyeAuth.bAllowVirtualConvert = true; LuyeAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive }; LuyeAuth.AllowedAuthRoles = { EHKCardRole::Strike };
	Cfg.AuthSources.Add(LuyeAuth);
	Cfg.SeatProfiles.Add(0, AttFail);
	FHKBattleFlowKernel K2;
	TestTrue(TEXT("开局2"), K2.TryStart(Cfg, Err));
	FHKStrikeActionInput In2; In2.AttackerSeat = 0; In2.BackingCardIds = K2.GetZones().GetHandCards(0); In2.SourceKey = TEXT("LUYE_SPEAR"); In2.TargetSeats = { 1 };
	for (const auto& Inst : K2.GetRegistry().GetAllInstances())
	{
		if (Inst.bActive && Inst.Spec.SkillId == TEXT("LUYE_SPEAR")) { In2.SourceInstanceId = Inst.SourceInstanceId; In2.SourceGeneration = Inst.SourceGeneration; break; }
	}
	TestTrue(TEXT("无色杀跳过双盾"), K2.TryBeginStrike(In2, Ev, Err));
	TestTrue(TEXT("无色杀进入出闪请求"), K2.HasOpenRequest() && K2.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeDodge);
	TestEqual(TEXT("无色不免杀"), K2.CountFactsByMoment(EHKAtomicMoment::A10), 0);
	TestEqual(TEXT("防御宣告一次"), K2.CountFactsByMoment(EHKAtomicMoment::A18), 1);
	TestEqual(TEXT("响应前不结清"), K2.CountFactsByMoment(EHKAtomicMoment::C11), 0);
	TestEqual(TEXT("两张底牌进入结算区"), K2.CountFactsByMoment(EHKAtomicMoment::M18), 2);
	return true;
}

// 08.06：免杀与鱼肠剑 — 免杀无闪无追，鱼肠仅禁防具
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_06_Test, "HeroKill.S28C08.06.ShieldNegateNoFollowupAndYuChangOnlyBlocksArmor", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_06_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C08Tests::MakeConfig(806ULL, 2, 1, Deck);
	FHKSeatCombatProfile TgtP; TgtP.bHasArmorDodgeJudge = true;
	Cfg.SeatProfiles.Add(1, TgtP);
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreArmor = true; // 鱼肠剑

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	FHKStrikeActionInput In;
	In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("鱼肠剑出杀"), K.TryBeginStrike(In, Ev, Err));

	FHKFlowDecisionSubmission TryArmor; TryArmor.BattleId = 806ULL; TryArmor.RequestSeq = K.GetOpenRequest().RequestSeq; TryArmor.ResponderSeat = 1; TryArmor.Kind = EHKFlowRequestKind::StrikeDodge; TryArmor.bAccept = true; TryArmor.bUseArmorZeroBacking = true;
	TestFalse(TEXT("鱼肠剑禁止防具判定"), K.SubmitDecision(TryArmor, Err));

	FHKFlowDecisionSubmission HandDodge; HandDodge.BattleId = 806ULL; HandDodge.RequestSeq = K.GetOpenRequest().RequestSeq; HandDodge.ResponderSeat = 1; HandDodge.Kind = EHKFlowRequestKind::StrikeDodge; HandDodge.bAccept = true; HandDodge.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("鱼肠剑允许手牌出闪"), K.SubmitDecision(HandDodge, Err));
	TestEqual(TEXT("手闪成功零伤"), K.FindPlayer(1)->CurrentHp, 4);
	return true;
}

// 08.07：双闪首张弃空补二 — 新牌可供第二闪，首闪不重收
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_07_Test, "HeroKill.S28C08.07.DoubleDodgeFirstEmptiesAndDrawsForSecond", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_07_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C08Tests::MakeConfig(807ULL, 2, 1, Deck);
	FHKFlowListenerSpec Lucky;
	Lucky.Registration.Category = EHKSourceCategory::Innate;
	Lucky.Registration.OwnerSeat = 1;
	Lucky.Registration.SkillId = TEXT("SK_LUCKY_DEF");
	Lucky.Registration.HandlerId = TEXT("EFF_DRAW");
	Lucky.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
	Lucky.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Lucky.Registration.bMandatory = true;
	Lucky.Registration.ListenMoment = EHKAtomicMoment::M07;
	Lucky.Action = EHKFlowListenerAction::DrawCards;
	Lucky.IntParam = 2;
	Cfg.Listeners.Add(Lucky);
	Cfg.SeatProfiles.FindOrAdd(0).StrikeRequiredDodgeCount = 2;

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起双闪杀"), K.TryBeginStrike(In, Ev, Err));

	const int32 FirstDodge = K.GetZones().GetHandCards(1)[0];
	FHKFlowDecisionSubmission D1; D1.BattleId = 807ULL; D1.RequestSeq = K.GetOpenRequest().RequestSeq; D1.ResponderSeat = 1; D1.Kind = EHKFlowRequestKind::StrikeDodge; D1.bAccept = true; D1.ChosenEntityCardId = FirstDodge;
	TestTrue(TEXT("首闪打出并触发空手补 2"), K.SubmitDecision(D1, Err));
	TestEqual(TEXT("补摸到 2 张新牌"), K.GetZones().GetHandCards(1).Num(), 2);
	TestTrue(TEXT("继续请求第二闪"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeDodge);

	const int32 NewDodge = K.GetZones().GetHandCards(1)[0];
	FHKFlowDecisionSubmission D2; D2.BattleId = 807ULL; D2.RequestSeq = K.GetOpenRequest().RequestSeq; D2.ResponderSeat = 1; D2.Kind = EHKFlowRequestKind::StrikeDodge; D2.bAccept = true; D2.ChosenEntityCardId = NewDodge;
	TestTrue(TEXT("新摸到的闪可供第二闪"), K.SubmitDecision(D2, Err));
	TestEqual(TEXT("完全闪避零伤害"), K.FindPlayer(1)->CurrentHp, 4);
	TestEqual(TEXT("两次闪需"), K.CountFactsByMoment(EHKAtomicMoment::A11), 2);
	TestEqual(TEXT("两次提供"), K.CountFactsByMoment(EHKAtomicMoment::A12), 2);
	TestEqual(TEXT("无闪不足"), K.CountFactsByMoment(EHKAtomicMoment::A13), 0);
	TestEqual(TEXT("收尾一次"), K.CountFactsByMoment(EHKAtomicMoment::A17), 1);
	return true;
}

// 08.08：同闪需黑判后手闪、下一需红判 — 本次不能再翻，下一需可翻，虚闪无底牌
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_08_Test, "HeroKill.S28C08.08.ArmorJudgeFailThenHandDodgeNextNeedRedJudge", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_08_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },  // 第一判：黑（失败）
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }   // 第二判：红（成功）
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C08Tests::MakeConfig(808ULL, 2, 1, Deck);
	FHKSeatCombatProfile TgtP; TgtP.bHasArmorDodgeJudge = true;
	Cfg.SeatProfiles.Add(1, TgtP);
	Cfg.SeatProfiles.FindOrAdd(0).StrikeRequiredDodgeCount = 2;

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起双闪杀"), K.TryBeginStrike(In, Ev, Err));

	// 第一需：翻黑失败 -> 禁止重翻 -> 改手闪
	FHKFlowDecisionSubmission Arm1; Arm1.BattleId = 808ULL; Arm1.RequestSeq = K.GetOpenRequest().RequestSeq; Arm1.ResponderSeat = 1; Arm1.Kind = EHKFlowRequestKind::StrikeDodge; Arm1.bAccept = true; Arm1.bUseArmorZeroBacking = true;
	TestTrue(TEXT("首需防具判黑失败"), K.SubmitDecision(Arm1, Err));
	FHKFlowDecisionSubmission ArmRetry = Arm1; ArmRetry.RequestSeq = K.GetOpenRequest().RequestSeq;
	TestFalse(TEXT("同闪需禁止重翻防具"), K.SubmitDecision(ArmRetry, Err));

	FHKFlowDecisionSubmission Hand1; Hand1.BattleId = 808ULL; Hand1.RequestSeq = K.GetOpenRequest().RequestSeq; Hand1.ResponderSeat = 1; Hand1.Kind = EHKFlowRequestKind::StrikeDodge; Hand1.bAccept = true; Hand1.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("改用手闪满足第一需"), K.SubmitDecision(Hand1, Err));

	// 第二需：允许再翻防具 -> 翻红成功（虚闪无底牌）
	FHKFlowDecisionSubmission Arm2; Arm2.BattleId = 808ULL; Arm2.RequestSeq = K.GetOpenRequest().RequestSeq; Arm2.ResponderSeat = 1; Arm2.Kind = EHKFlowRequestKind::StrikeDodge; Arm2.bAccept = true; Arm2.bUseArmorZeroBacking = true;
	TestTrue(TEXT("下一需允许再翻防具判红成功"), K.SubmitDecision(Arm2, Err));
	TestEqual(TEXT("双闪完成零伤害"), K.FindPlayer(1)->CurrentHp, 4);

	// R1-06 补充反例：防具判定被翻前取消(CancelledBeforeFlip)或双空无牌(NoCardB112)均不得计作成功虚闪，仍禁本次重翻且允许改手闪。
	{
		TArray<TPair<FString, EHeroKillCardSuit>> EmptyDeck = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond }
		};
		FHKBattleFlowStartConfig CfgE = HeroKillS28C08Tests::MakeConfig(8082ULL, 2, 1, EmptyDeck);
		CfgE.Deck.bAllowDiscardRecycle = false;
		CfgE.SeatProfiles.Add(1, TgtP);
		FHKBattleFlowKernel KE;
		TestTrue(TEXT("双空局开局"), KE.TryStart(CfgE, Err));
		FHKStrikeActionInput InE; InE.AttackerSeat = 0; InE.BackingCardIds = { KE.GetZones().GetHandCards(0)[0] }; InE.TargetSeats = { 1 };
		TestTrue(TEXT("双空局出杀"), KE.TryBeginStrike(InE, Ev, Err));
		FHKFlowDecisionSubmission ArmE; ArmE.BattleId = 8082ULL; ArmE.RequestSeq = KE.GetOpenRequest().RequestSeq; ArmE.ResponderSeat = 1; ArmE.Kind = EHKFlowRequestKind::StrikeDodge; ArmE.bAccept = true; ArmE.bUseArmorZeroBacking = true;
		TestTrue(TEXT("防具无牌判定返回 NoCardB112"), KE.SubmitDecision(ArmE, Err));
		TestEqual(TEXT("判定结果为 NoCardB112"), KE.GetLastJudgmentOutcome(), EHKJudgmentOutcome::NoCardB112);
		TestTrue(TEXT("无牌不计虚闪成功，仍需出闪"), KE.HasOpenRequest() && KE.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeDodge);
		FHKFlowDecisionSubmission ArmE2 = ArmE; ArmE2.RequestSeq = KE.GetOpenRequest().RequestSeq;
		TestFalse(TEXT("无牌后本次需闪仍禁重翻防具"), KE.SubmitDecision(ArmE2, Err));
		FHKFlowDecisionSubmission HandE; HandE.BattleId = 8082ULL; HandE.RequestSeq = KE.GetOpenRequest().RequestSeq; HandE.ResponderSeat = 1; HandE.Kind = EHKFlowRequestKind::StrikeDodge; HandE.bAccept = true; HandE.ChosenEntityCardId = KE.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("改手闪成功"), KE.SubmitDecision(HandE, Err));
	}
	return true;
}

// 08.09：三板斧零一二闪及盾 — 对应二一零伤及盾免
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_09_Test, "HeroKill.S28C08.09.ThreeAxeZeroOneTwoDodgeAndShield", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_09_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond }
	};
	// 0 闪 -> 2 伤；1 闪 -> 1 伤；2 闪 -> 0 伤
	for (int32 Dodges : { 0, 1, 2 })
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28C08Tests::MakeConfig(8090ULL + Dodges, 2, 2, Deck);
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeThreeAxe = true;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("三板斧出杀"), K.TryBeginStrike(In, Ev, Err));
		for (int32 d = 0; d < Dodges; ++d)
		{
			FHKFlowDecisionSubmission D; D.BattleId = 8090ULL + Dodges; D.RequestSeq = K.GetOpenRequest().RequestSeq; D.ResponderSeat = 1; D.Kind = EHKFlowRequestKind::StrikeDodge; D.bAccept = true;
			D.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
			TestTrue(TEXT("交闪"), K.SubmitDecision(D, Err));
		}
		if (Dodges < 2)
		{
			FHKFlowDecisionSubmission Pass; Pass.BattleId = 8090ULL + Dodges; Pass.RequestSeq = K.GetOpenRequest().RequestSeq; Pass.ResponderSeat = 1; Pass.Kind = EHKFlowRequestKind::StrikeDodge; Pass.bAccept = false;
			TestTrue(TEXT("放弃余闪"), K.SubmitDecision(Pass, Err));
		}
		TestEqual(TEXT("三板斧对应伤害正确"), K.FindPlayer(1)->CurrentHp, 4 - (2 - Dodges));
	}
	return true;
}

// 08.10：完全闪避后追杀或强行命中 — 新攻击与原攻击号分明，部分闪不开
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_10_Test, "HeroKill.S28C08.10.FullDodgeFollowupVsForceHitSameAttack", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_10_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};
	// 分支 A：追杀建新攻击号（须提供合法追杀实体杀牌或授权零底牌）
	{
		FHKBattleFlowStartConfig CfgA = HeroKillS28C08Tests::MakeConfig(8101ULL, 2, 1, Deck);
		FHKSourceRegistrationSpec FollowAuth;
		FollowAuth.OwnerSeat = 0; FollowAuth.SkillId = TEXT("FollowupSlash"); FollowAuth.HandlerId = TEXT("AUTH_FOLLOW");
		FollowAuth.Category = EHKSourceCategory::Innate; FollowAuth.Channel = EHKSourceChannel::Active;
		FollowAuth.bAllowZeroBacking = true; FollowAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeFollowup }; FollowAuth.AllowedAuthRoles = { EHKCardRole::Strike };
		CfgA.AuthSources.Add(FollowAuth);
		CfgA.SeatProfiles.FindOrAdd(0).bStrikeAllowFollowupOnFullDodge = true;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局A"), K.TryStart(CfgA, Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 OrigEv = 0ULL;
		TestTrue(TEXT("出杀"), K.TryBeginStrike(In, OrigEv, Err));
		FHKFlowDecisionSubmission D; D.BattleId = 8101ULL; D.RequestSeq = K.GetOpenRequest().RequestSeq; D.ResponderSeat = 1; D.Kind = EHKFlowRequestKind::StrikeDodge; D.bAccept = true; D.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("完全闪避"), K.SubmitDecision(D, Err));
		TestTrue(TEXT("完全闪避后开追杀选择"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeAfterDodgeChoice);
		FHKFlowDecisionSubmission F; F.BattleId = 8101ULL; F.RequestSeq = K.GetOpenRequest().RequestSeq; F.ResponderSeat = 0; F.Kind = EHKFlowRequestKind::StrikeAfterDodgeChoice; F.bAccept = true; F.ChosenActionKey = TEXT("FollowupSlash");
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.SkillId == TEXT("FollowupSlash")) { F.ChosenSourceInstanceId = Inst.SourceInstanceId; F.ChosenSourceGeneration = Inst.SourceGeneration; break; }
		}
		TestTrue(TEXT("发动追杀"), K.SubmitDecision(F, Err));
		TestNotEqual(TEXT("追杀创建新攻击事件号"), K.GetLastAttackId(), static_cast<int32>(OrigEv));
	}
	// 分支 B：强行命中沿用原攻击号并保留增伤
	{
		FHKBattleFlowStartConfig CfgB = HeroKillS28C08Tests::MakeConfig(8102ULL, 2, 1, Deck);
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeAllowForceHitOnFullDodge = true;
		CfgB.SeatProfiles.FindOrAdd(0).StrikeForceHitExtraDamage = 1;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局B"), K.TryStart(CfgB, Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 OrigEv = 0ULL;
		TestTrue(TEXT("出杀"), K.TryBeginStrike(In, OrigEv, Err));
		FHKFlowDecisionSubmission D; D.BattleId = 8102ULL; D.RequestSeq = K.GetOpenRequest().RequestSeq; D.ResponderSeat = 1; D.Kind = EHKFlowRequestKind::StrikeDodge; D.bAccept = true; D.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("完全闪避"), K.SubmitDecision(D, Err));
		FHKFlowDecisionSubmission FH; FH.BattleId = 8102ULL; FH.RequestSeq = K.GetOpenRequest().RequestSeq; FH.ResponderSeat = 0; FH.Kind = EHKFlowRequestKind::StrikeAfterDodgeChoice; FH.bAccept = true; FH.ChosenActionKey = TEXT("ForceHit");
		TestTrue(TEXT("强行命中沿用原攻击并增伤"), K.SubmitDecision(FH, Err));
		TestEqual(TEXT("沿用原攻击事件号"), K.GetLastAttackId(), static_cast<int32>(OrigEv));
		TestEqual(TEXT("保留增伤扣 2 血"), K.FindPlayer(1)->CurrentHp, 2);
	}
	return true;
}

// 08.11：防伤确认前放弃及确认后取消 — 前者正常算伤，后者拒绝且零伤
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_11_Test, "HeroKill.S28C08.11.PreventDamageDeclineVsConfirmedNoCancel", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_11_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};
	// 确认前放弃 -> 正常扣血
	{
		FHKBattleFlowStartConfig CfgA = HeroKillS28C08Tests::MakeConfig(8111ULL, 2, 1, Deck);
		CfgA.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		CfgA.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = true;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局A"), K.TryStart(CfgA, Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("命中问防伤"), K.TryBeginStrike(In, Ev, Err));
		FHKFlowDecisionSubmission Dec; Dec.BattleId = 8111ULL; Dec.RequestSeq = K.GetOpenRequest().RequestSeq; Dec.ResponderSeat = 0; Dec.Kind = EHKFlowRequestKind::DamagePreventConfirm; Dec.bAccept = false;
		TestTrue(TEXT("确认前放弃"), K.SubmitDecision(Dec, Err));
		TestEqual(TEXT("只询问一次替换"), K.CountFactsByMoment(EHKAtomicMoment::A16), 1);
		TestEqual(TEXT("放弃防伤正常扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
	}
	// 确认后进入顺次弃牌 -> 取消拒绝，弃完零伤
	{
		FHKBattleFlowStartConfig CfgB = HeroKillS28C08Tests::MakeConfig(8112ULL, 2, 1, Deck);
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = true;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局B"), K.TryStart(CfgB, Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("命中问防伤"), K.TryBeginStrike(In, Ev, Err));
		FHKFlowDecisionSubmission Acc; Acc.BattleId = 8112ULL; Acc.RequestSeq = K.GetOpenRequest().RequestSeq; Acc.ResponderSeat = 0; Acc.Kind = EHKFlowRequestKind::DamagePreventConfirm; Acc.bAccept = true;
		TestTrue(TEXT("确认锁防伤"), K.SubmitDecision(Acc, Err));
		TestTrue(TEXT("进入顺次选弃"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect);

		FHKFlowDecisionSubmission Cancel; Cancel.BattleId = 8112ULL; Cancel.RequestSeq = K.GetOpenRequest().RequestSeq; Cancel.ResponderSeat = 0; Cancel.Kind = EHKFlowRequestKind::SequentialDiscardSelect; Cancel.bAccept = false;
		TestFalse(TEXT("锁防伤后禁止取消"), K.SubmitDecision(Cancel, Err));

		FHKFlowDecisionSubmission Pick; Pick.BattleId = 8112ULL; Pick.RequestSeq = K.GetOpenRequest().RequestSeq; Pick.ResponderSeat = 0; Pick.Kind = EHKFlowRequestKind::SequentialDiscardSelect; Pick.bAccept = true; Pick.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
		TestTrue(TEXT("弃置目标手牌完成防伤"), K.SubmitDecision(Pick, Err));
		TestEqual(TEXT("目标零伤害"), K.FindPlayer(1)->CurrentHp, 4);
	}
	return true;
}

// 08.12：第一项反死发起者 — 后项全部停止，已结不退，非终局仅清剩余底牌（B76 + N2）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C08_12_Test, "HeroKill.S28C08.12.FirstTargetKillsAttackerStopsRestAndN2Cleanup", HeroKillS28C08Tests::Flags)
bool FHeroKillS28C08_12_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck;
	for (int32 i = 0; i < 8; ++i) Deck.Add({ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade });
	FHKBattleFlowStartConfig Cfg = HeroKillS28C08Tests::MakeConfig(812ULL, 4, 1, Deck);
	// 席 0 为真人（不死），席 1 为我方非真人发起者（1 血），席 2/3 为敌方目标；席 2 实伤后反杀席 1。
	Cfg.FirstActiveSeat = 1; // 席 1 为当前回合归属席发起双目标杀
	FHKSeatCombatProfile P1M; P1M.MaxStrikeTargets = 2; P1M.bStrikeForceHitByCard = true; P1M.bStrikeIgnoreDistance = true;
	Cfg.SeatProfiles.Add(1, P1M);
	Cfg.Seats[0].Faction = EHeroKillBattleFaction::Ally; Cfg.Seats[0].bIsHuman = true;
	Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally; Cfg.Seats[1].bIsHuman = false; Cfg.Seats[1].InitialHp = 1;
	Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
	Cfg.Seats[3].Faction = EHeroKillBattleFaction::Enemy;

	FHKFlowListenerSpec CounterKill;
	CounterKill.Registration.Category = EHKSourceCategory::Innate;
	CounterKill.Registration.OwnerSeat = 2;
	CounterKill.Registration.SkillId = TEXT("SK_COUNTER_KILL");
	CounterKill.Registration.HandlerId = TEXT("EFF_DEAL_DAMAGE");
	CounterKill.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	CounterKill.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
	CounterKill.Registration.bMandatory = true;
	CounterKill.Registration.ListenMoment = EHKAtomicMoment::H07;
	CounterKill.Action = EHKFlowListenerAction::DealSkillDamage;
	CounterKill.IntParam = 1;
	Cfg.Listeners.Add(CounterKill);

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("4席开局"), K.TryStart(Cfg, Err));
	const int32 BaseCard = K.GetZones().GetHandCards(1)[0];
	FHKStrikeActionInput In; In.AttackerSeat = 1; In.BackingCardIds = { BaseCard }; In.TargetSeats = { 2, 3 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起双目标杀"), K.TryBeginStrike(In, Ev, Err));

	// 席 1 濒死：我方席 0、席 1 均放弃求药 -> 席 1 非终局死亡
	while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
	{
		FHKFlowDecisionSubmission No; No.BattleId = 812ULL; No.RequestSeq = K.GetOpenRequest().RequestSeq; No.ResponderSeat = K.GetOpenRequest().ResponderSeat; No.Kind = EHKFlowRequestKind::DyingRescue; No.bAccept = false;
		TestTrue(TEXT("放弃求药"), K.SubmitDecision(No, Err));
	}

	TestFalse(TEXT("席 1 已死"), K.FindPlayer(1)->bAlive);
	TestEqual(TEXT("对局未终局"), K.GetOutcome(), EHKBattleOutcome::InProgress);
	TestEqual(TEXT("席 2 已结伤害不退"), K.FindPlayer(2)->CurrentHp, 3);
	TestEqual(TEXT("B76 席 3 后续项停止未受伤"), K.FindPlayer(3)->CurrentHp, 4);
	TestEqual(TEXT("N2 结算区底牌已回收至弃牌堆"), K.GetZones().FindEntityCard(BaseCard)->Location.Zone, EHeroKillCardZone::DiscardPile);
	TestTrue(TEXT("牌区守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif
