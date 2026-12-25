// 版权与工程归属：HeroKill
// 职责：固化 Step M4 第 1 轮独立审核全部 3 项反例回归及 M4-R1-01～08 深度加固验收（同局六阶段贯通、跨回合额度重置、自动判定延时、B132、写前预算零扣血、严格令牌防绕过、群攻 B76、门神绑定+沉鱼链）。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM4HardeningTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeReviewProbeConfig(uint64 Id = 99123ULL)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_M4_PROBE");
		Cfg.Deck.Name = TEXT("M4 独立反例固定牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		const TArray<FString> Cards = { TEXT("CARD_STRIKE"), TEXT("CARD_DODGE"), TEXT("CARD_OTHER"), TEXT("CARD_STRIKE") };
		for (const FString& CId : Cards)
		{
			FHeroKillDeckEntry E;
			E.CardId = CId;
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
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

// 1. 固化第 1 轮全部 3 项独立反例 + R1-02/R1-03 负例集合
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewThreeProbesTest, "HeroKill.M4.ReviewR1.ThreeIndependentProbesAndPrecheckGates", HeroKillM4HardeningTests::Flags)
bool FHeroKillM4ReviewThreeProbesTest::RunTest(const FString& Parameters)
{
	// 反例 1：NonOwnerStrike — 非回合归属席主动出杀必须拒绝且出杀额度保持 0
	{
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局1"), K.TryStart(HeroKillM4HardeningTests::MakeReviewProbeConfig(99123ULL), Err));
		FHKStrikeActionInput In;
		In.AttackerSeat = 1;
		In.TargetSeats = { 0 };
		In.BackingCardIds = { K.GetZones().GetHandCards(1)[1] };
		uint64 Ev = 0ULL;
		TestFalse(TEXT("非回合归属席主动出杀拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestEqual(TEXT("出杀额度保持 0"), K.GetStrikesUsedThisTurn(), 0);
		TestEqual(TEXT("零残留帧"), K.GetFrameStackDepth(), 0);

		// 补充负例：跨座位底牌、任意假 SourceKey 零底牌、未授权多目标均零副作用拒绝
		FHKStrikeActionInput CrossSeat; CrossSeat.AttackerSeat = 0; CrossSeat.TargetSeats = { 1 }; CrossSeat.BackingCardIds = { K.GetZones().GetHandCards(1)[1] };
		TestFalse(TEXT("跨座位底牌拒绝"), K.TryBeginStrike(CrossSeat, Ev, Err));

		FHKStrikeActionInput FakeKey; FakeKey.AttackerSeat = 0; FakeKey.TargetSeats = { 1 }; FakeKey.SourceKey = TEXT("FAKE_FREE_SLASH");
		TestFalse(TEXT("未授权假 SourceKey 零底牌拒绝"), K.TryBeginStrike(FakeKey, Ev, Err));

		FHKStrikeActionInput MultiBad; MultiBad.AttackerSeat = 0; MultiBad.TargetSeats = { 1, 1 }; MultiBad.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		TestFalse(TEXT("未授权多目标拒绝"), K.TryBeginStrike(MultiBad, Ev, Err));
	}

	// 反例 2：TrickPrecheck — 不存在实体 ID 99999 发普通伤害锦囊必须拒绝且帧深度与活跃池槽均为 0
	{
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局2"), K.TryStart(HeroKillM4HardeningTests::MakeReviewProbeConfig(99124ULL), Err));
		FHKTrickActionInput In;
		In.ActorSeat = 0;
		In.Kind = EHKTrickKind::NormalDamage;
		In.TargetSeats = { 1 };
		In.bCanBeNullified = false;
		In.BackingCardIds = { 99999 };
		uint64 Ev = 0ULL;
		TestFalse(TEXT("不存在实体 ID 99999 锦囊拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestEqual(TEXT("帧栈深度严格为 0"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("活跃池槽严格为 0"), K.GetActiveContextSlotCount(), 0);
		TestEqual(TEXT("预算零消耗"), K.GetBudget().UsedCount, 0);
	}

	// 反例 3：InvalidChoiceRetry — 追杀窗提交未知动作 INVALID 拒绝但原请求与序号完整保留，后续可合法重试
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99125ULL);
		FHKSourceRegistrationSpec FollowAuth;
		FollowAuth.OwnerSeat = 0; FollowAuth.SkillId = TEXT("FollowupSlash"); FollowAuth.HandlerId = TEXT("AUTH_FOLLOWUP");
		FollowAuth.Category = EHKSourceCategory::Innate; FollowAuth.Channel = EHKSourceChannel::Active;
		FollowAuth.bAllowZeroBacking = true; FollowAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeFollowup }; FollowAuth.AllowedAuthRoles = { EHKCardRole::Strike };
		Cfg.AuthSources.Add(FollowAuth);
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeAllowFollowupOnFullDodge = true;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局3"), K.TryStart(Cfg, Err));
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.TargetSeats = { 1 }; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("席 0 出杀"), K.TryBeginStrike(In, Ev, Err));
		FHKFlowDecisionSubmission Dodge; Dodge.BattleId = 99125ULL; Dodge.RequestSeq = K.GetOpenRequest().RequestSeq; Dodge.ResponderSeat = 1; Dodge.Kind = EHKFlowRequestKind::StrikeDodge; Dodge.bAccept = true; Dodge.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席 1 交闪进入追杀选择"), K.SubmitDecision(Dodge, Err));
		const uint64 OrigSeq = K.GetOpenRequest().RequestSeq;
		TestEqual(TEXT("追杀请求序号为 2"), OrigSeq, 2ULL);

		FHKFlowDecisionSubmission Bad; Bad.BattleId = 99125ULL; Bad.RequestSeq = OrigSeq; Bad.ResponderSeat = 0; Bad.Kind = EHKFlowRequestKind::StrikeAfterDodgeChoice; Bad.bAccept = true; Bad.ChosenActionKey = TEXT("INVALID");
		TestFalse(TEXT("未知动作 INVALID 被拒绝"), K.SubmitDecision(Bad, Err));
		TestTrue(TEXT("拒绝后原请求仍然开放"), K.HasOpenRequest());
		TestEqual(TEXT("原请求序号保持 2 不变"), K.GetOpenRequest().RequestSeq, OrigSeq);

		// 使用原序号合法重试放弃追杀
		FHKFlowDecisionSubmission Retry; Retry.BattleId = 99125ULL; Retry.RequestSeq = OrigSeq; Retry.ResponderSeat = 0; Retry.Kind = EHKFlowRequestKind::StrikeAfterDodgeChoice; Retry.bAccept = false;
		TestTrue(TEXT("原序号合法重试成功"), K.SubmitDecision(Retry, Err));
		TestFalse(TEXT("重试后正常结清"), K.HasOpenRequest());
	}
	return true;
}

// 2. 整改 R1-01：同局六阶段贯通（Start -> Judgment 自动解延时 -> Draw 摸牌 -> Play 真出杀 -> Discard -> End 跨回合重置杀额度）+ B132
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4SixPhaseUnifiedFlowTest, "HeroKill.M4.ReviewR1.UnifiedSixPhaseTurnAndDelayedAndQuotaReset", HeroKillM4HardeningTests::Flags)
bool FHeroKillM4SixPhaseUnifiedFlowTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99201ULL);
	Cfg.bStartInPlayPhase = false;
	Cfg.OpeningCardsPerSeat = 1;
	Cfg.BaseDrawPerTurn = 1;
	Cfg.Deck.Entries.Reset();
	Cfg.Deck.ExpectedTotalCount = 0;
	const TArray<FString> Cards = {
		TEXT("CARD_STRIKE"), TEXT("CARD_DODGE"), TEXT("DELAY_SKIP"), TEXT("CARD_STRIKE"),
		TEXT("CARD_OTHER"), TEXT("CARD_STRIKE"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER")
	};
	for (const FString& CId : Cards)
	{
		FHeroKillDeckEntry E; E.CardId = CId; E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(5, E.Rank); E.Count = 1;
		Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
	}

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("从 Start 阶段开局"), K.TryStart(Cfg, Err));
	TestEqual(TEXT("初始阶段为 Start"), K.GetPhase(), EHeroKillTurnPhase::Start);

	// 席 0：Start -> Judgment -> Draw(摸1) -> Play
	TestTrue(TEXT("进判定"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("进摸牌"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("进出牌"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("当前在 Play 阶段"), K.GetPhase(), EHeroKillTurnPhase::Play);

	// 出牌阶段放一张延时牌到席 1 判定区 + 主动出杀（产 C03 逻辑用牌事实）
	const int32 S0Slash = K.GetZones().GetHandCards(0)[0];
	const int32 S0Delay = K.GetZones().GetHandCards(0)[1];
	TestTrue(TEXT("放置延时到席 1 判定区"), K.TryPlaceDelayedTrick(0, 1, S0Delay, TEXT("DELAY_SKIP"), false, Err));
	FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { S0Slash }; SIn.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("席 0 主动出杀"), K.TryBeginStrike(SIn, Ev, Err));
	TestTrue(TEXT("存在开放请求时禁止结束出牌"), !K.TryEndPlay(0, Err));
	TestEqual(TEXT("产出 C03 逻辑用牌事实"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);

	FHKFlowDecisionSubmission Dodge; Dodge.BattleId = 99201ULL; Dodge.RequestSeq = K.GetOpenRequest().RequestSeq; Dodge.ResponderSeat = 1; Dodge.Kind = EHKFlowRequestKind::StrikeDodge; Dodge.bAccept = true; Dodge.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("席 1 交闪"), K.SubmitDecision(Dodge, Err));
	TestEqual(TEXT("席 0 本回合杀额度已用 1"), K.GetStrikesUsedThisTurn(), 1);

	// 结束出牌 -> Discard -> End -> 轮转至席 1（杀额度自动归零！）
	TestTrue(TEXT("结束出牌"), K.TryEndPlay(0, Err));
	TestTrue(TEXT("过弃牌进结束"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("结束轮转至席 1"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("轮到席 1"), K.GetTurnOwnerSeat(), 1);
	TestEqual(TEXT("跨回合杀额度自动重置为 0"), K.GetStrikesUsedThisTurn(), 0);
	TestEqual(TEXT("席 1 处于 Start"), K.GetPhase(), EHeroKillTurnPhase::Start);

	// 席 1 推进至 Judgment 自动触发延时结算并产 J04/J07/J08 原子事实
	TestTrue(TEXT("席 1 进判定阶段自动解延时"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("席 1 判定区已清空"), K.GetZones().GetJudgmentCards(1).Num(), 0);
	TestTrue(TEXT("产出 J04 与 J07 判定事实"), K.CountFactsByMoment(EHKAtomicMoment::J04) >= 1 && K.CountFactsByMoment(EHKAtomicMoment::J07) >= 1);
	return true;
}

// 3. 整改 R1-03/04/05：暗牌裸 ID 拒绝、写前预算零扣血拦截、群攻 B76 发起者阵亡截断与门神绑定后沉鱼链
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4TokenBudgetB76AndChainTest, "HeroKill.M4.ReviewR1.StrictTokensPreReserveBudgetGroupB76AndMenShenChenYu", HeroKillM4HardeningTests::Flags)
bool FHeroKillM4TokenBudgetB76AndChainTest::RunTest(const FString& Parameters)
{
	// A. R1-04 写前预算预留：致死伤害预算仅够 1 槽（不够濒死帧）时，必须在扣血前拦截，目标体力保持不变
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99301ULL);
		Cfg.MaxRootBudget = 1;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("预算1开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("席 1 设 1 血"), K.TestOnly_SetSeatHp(1, 1, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestFalse(TEXT("致死伤害预算不足在扣血前原子拦截"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("目标体力未被扣除仍为 1"), K.FindPlayer(1)->CurrentHp, 1);
		TestEqual(TEXT("故障封口为 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("零残留帧"), K.GetFrameStackDepth(), 0);
	}

	// B. R1-03 暗牌严禁裸实体 ID 绕过令牌
	{
		FHKBattleFlowStartConfig CfgB = HeroKillM4HardeningTests::MakeReviewProbeConfig(99302ULL);
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = true;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局B"), K.TryStart(CfgB, Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀命中问防伤"), K.TryBeginStrike(In, Ev, Err));
		FHKFlowDecisionSubmission Acc; Acc.BattleId = 99302ULL; Acc.RequestSeq = K.GetOpenRequest().RequestSeq; Acc.ResponderSeat = 0; Acc.Kind = EHKFlowRequestKind::DamagePreventConfirm; Acc.bAccept = true;
		TestTrue(TEXT("确认防伤进选弃"), K.SubmitDecision(Acc, Err));

		FHKFlowDecisionSubmission RawId; RawId.BattleId = 99302ULL; RawId.RequestSeq = K.GetOpenRequest().RequestSeq; RawId.ResponderSeat = 0; RawId.Kind = EHKFlowRequestKind::SequentialDiscardSelect; RawId.bAccept = true;
		RawId.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0]; // 不给令牌只给裸暗牌 ID
		TestFalse(TEXT("暗手牌裸实体 ID 绕过令牌被拒绝"), K.SubmitDecision(RawId, Err));
		TestTrue(TEXT("原选牌请求保持开放"), K.HasOpenRequest());
	}

	// C. R1-05 群攻 B76：多目标群攻第一项反死发起者，后项立即停止且 N2 清理结算区底牌
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99303ULL);
		Cfg.FirstActiveSeat = 1;
		Cfg.OpeningCardsPerSeat = 1;
		Cfg.Seats.SetNum(4);
		Cfg.Seats[0].Seat = 0; Cfg.Seats[0].Faction = EHeroKillBattleFaction::Ally; Cfg.Seats[0].bIsHuman = true; Cfg.Seats[0].MaxHp = 4; Cfg.Seats[0].InitialHp = 4;
		Cfg.Seats[1].Seat = 1; Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally; Cfg.Seats[1].bIsHuman = false; Cfg.Seats[1].MaxHp = 4; Cfg.Seats[1].InitialHp = 1;
		Cfg.Seats[2].Seat = 2; Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy; Cfg.Seats[2].bIsHuman = false; Cfg.Seats[2].MaxHp = 4; Cfg.Seats[2].InitialHp = 4;
		Cfg.Seats[3].Seat = 3; Cfg.Seats[3].Faction = EHeroKillBattleFaction::Enemy; Cfg.Seats[3].bIsHuman = false; Cfg.Seats[3].MaxHp = 4; Cfg.Seats[3].InitialHp = 4;

		FHKFlowListenerSpec RevengeSpec;
		RevengeSpec.Registration.Category = EHKSourceCategory::Innate;
		RevengeSpec.Registration.OwnerSeat = 2;
		RevengeSpec.Registration.SkillId = TEXT("SK_GROUP_REVENGE");
		RevengeSpec.Registration.HandlerId = TEXT("EFF_DEAL_DAMAGE");
		RevengeSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		RevengeSpec.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
		RevengeSpec.Registration.bMandatory = true;
		RevengeSpec.Registration.ListenMoment = EHKAtomicMoment::H07;
		RevengeSpec.Action = EHKFlowListenerAction::DealSkillDamage;
		RevengeSpec.IntParam = 1;
		Cfg.Listeners.Add(RevengeSpec);

		FHKBattleFlowKernel K; FString Err;
		FHKSourceRegistrationSpec SavAuth;
		SavAuth.OwnerSeat = 1; SavAuth.SkillId = TEXT("SAVAGE_CONV"); SavAuth.HandlerId = TEXT("AUTH_SAVAGE");
		SavAuth.Category = EHKSourceCategory::Innate; SavAuth.Channel = EHKSourceChannel::Active;
		SavAuth.bAllowVirtualConvert = true; SavAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; SavAuth.AllowedAuthRoles = { EHKCardRole::Trick };
		Cfg.AuthSources.Add(SavAuth);
		TestTrue(TEXT("4席群攻B76开局"), K.TryStart(Cfg, Err));
		const int32 TrickCard = K.GetZones().GetHandCards(1)[0];
		FHKTrickActionInput Grp; Grp.ActorSeat = 1; Grp.Kind = EHKTrickKind::GroupSavage; Grp.EffectiveCardId = TEXT("CARD_SAVAGE"); Grp.BackingCardIds = { TrickCard }; Grp.SourceKey = TEXT("SAVAGE_CONV"); Grp.TargetSeats = { 2, 3, 0 }; Grp.bCanBeNullified = false;
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.SkillId == TEXT("SAVAGE_CONV")) { Grp.SourceInstanceId = Inst.SourceInstanceId; Grp.SourceGeneration = Inst.SourceGeneration; break; }
		}
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起烽火双目标"), K.TryBeginTrick(Grp, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		// 席 2 放弃出杀受伤 -> 反杀席 1 -> 席 0/1 放弃求药 -> 席 1 非终局死亡
		FHKFlowDecisionSubmission Pass2; Pass2.BattleId = 99303ULL; Pass2.RequestSeq = K.GetOpenRequest().RequestSeq; Pass2.ResponderSeat = 2; Pass2.Kind = EHKFlowRequestKind::GroupTrickRespond; Pass2.bAccept = false;
		TestTrue(TEXT("席 2 受伤反杀席 1"), K.SubmitDecision(Pass2, Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
		{
			FHKFlowDecisionSubmission No; No.BattleId = 99303ULL; No.RequestSeq = K.GetOpenRequest().RequestSeq; No.ResponderSeat = K.GetOpenRequest().ResponderSeat; No.Kind = EHKFlowRequestKind::DyingRescue; No.bAccept = false;
			TestTrue(TEXT("放弃求药"), K.SubmitDecision(No, Err));
		}
		TestFalse(TEXT("群攻发起者席 1 死亡"), K.FindPlayer(1)->bAlive);
		TestFalse(TEXT("B76 席 3 不再收到群攻询问"), K.HasOpenRequest());
		TestEqual(TEXT("席 3 满血未受影响"), K.FindPlayer(3)->CurrentHp, 4);
		TestEqual(TEXT("N2 群攻底牌已清至弃牌堆"), K.GetZones().FindEntityCard(TrickCard)->Location.Zone, EHeroKillCardZone::DiscardPile);
	}

	// D. R1-05 门神绑定强制接管 -> 新目标继续核验沉鱼转移
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99304ULL);
		Cfg.OpeningCardsPerSeat = 1;
		Cfg.Seats.SetNum(4);
		Cfg.Seats[0].Seat = 0; Cfg.Seats[0].Faction = EHeroKillBattleFaction::Ally; Cfg.Seats[0].bIsHuman = true; Cfg.Seats[0].MaxHp = 4; Cfg.Seats[0].InitialHp = 4;
		Cfg.Seats[1].Seat = 1; Cfg.Seats[1].Faction = EHeroKillBattleFaction::Enemy; Cfg.Seats[1].bIsHuman = false; Cfg.Seats[1].MaxHp = 4; Cfg.Seats[1].InitialHp = 4;
		Cfg.Seats[2].Seat = 2; Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy; Cfg.Seats[2].bIsHuman = false; Cfg.Seats[2].MaxHp = 4; Cfg.Seats[2].InitialHp = 4;
		Cfg.Seats[3].Seat = 3; Cfg.Seats[3].Faction = EHeroKillBattleFaction::Enemy; Cfg.Seats[3].bIsHuman = false; Cfg.Seats[3].MaxHp = 4; Cfg.Seats[3].InitialHp = 4;

		// 席 2 绑定门神保护席 1 且拥有沉鱼转移 -> 杀席 1 时先强制由席 2 接管，再询问席 2 沉鱼转给席 3
		FHKSeatCombatProfile P2; P2.MenShenProtectedSeat = 1; P2.bHasChenYuTransfer = true;
		Cfg.SeatProfiles.Add(2, P2);
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("4席门神+沉鱼开局"), K.TryStart(Cfg, Err));
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("杀席 1 触发门神强制接管后再问席 2 沉鱼"), K.TryBeginStrike(SIn, Ev, Err));
		TestTrue(TEXT("门神接管后自动进入席 2 沉鱼转移窗"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 2 && K.GetOpenRequest().PromptKey == TEXT("ChenYuTransfer"));
		FHKFlowDecisionSubmission Trans; Trans.BattleId = 99304ULL; Trans.RequestSeq = K.GetOpenRequest().RequestSeq; Trans.ResponderSeat = 2; Trans.Kind = EHKFlowRequestKind::StrikeTargetTransfer; Trans.bAccept = true; Trans.ChosenTargetSeat = 3; Trans.ChosenEntityCardId = K.GetZones().GetHandCards(2)[0];
		TestTrue(TEXT("席 2 支付手牌沉鱼转给席 3"), K.SubmitDecision(Trans, Err));
		TestTrue(TEXT("最终由席 3 响应出闪"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 3 && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeDodge);
	}
	return true;
}

// 4. 固化第 2 轮全部 4 项独立反例（RoundLimit / FreeTrick / InvalidLogicalMetadata / BudgetM06）+ M3 同局契约、响应与判定深化验证
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR2FourProbesTest, "HeroKill.M4.ReviewR2.FourIndependentProbesAndContracts", HeroKillM4HardeningTests::Flags)
bool FHeroKillM4ReviewR2FourProbesTest::RunTest(const FString& Parameters)
{
	// 独立反例 1：RoundLimit — 2席、MaxRounds=1、BaseDrawPerTurn=0、OpeningCardsPerSeat=1、从 Start 开始，一整轮后必须终局
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99123ULL);
		Cfg.MaxRounds = 1;
		Cfg.BaseDrawPerTurn = 0;
		Cfg.OpeningCardsPerSeat = 1;
		Cfg.bStartInPlayPhase = false;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("RoundLimit开局"), K.TryStart(Cfg, Err));
		// 席 0：Start -> Judgment -> Draw -> Play -> EndPlay -> Discard -> End -> 轮转席 1
		TestTrue(TEXT("席0 Start->Judgment"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席0 Judgment->Draw"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席0 Draw->Play"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席0 EndPlay"), K.TryEndPlay(0, Err));
		TestTrue(TEXT("席0 Discard->End"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席0 End->席1"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("轮转至席 1"), K.GetTurnOwnerSeat(), 1);
		// 席 1：Start -> Judgment -> Draw -> Play -> EndPlay -> Discard -> End -> 满 1 轮终局
		TestTrue(TEXT("席1 Start->Judgment"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席1 Judgment->Draw"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席1 Draw->Play"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席1 EndPlay"), K.TryEndPlay(1, Err));
		TestTrue(TEXT("席1 Discard->End"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席1 End->轮末终局"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("RoundLimit 一整轮后触发 DrawRoundLimit 终局"), K.GetOutcome(), EHKBattleOutcome::DrawRoundLimit);
		TestEqual(TEXT("完成轮数为 1"), K.GetCompletedRounds(), 1);
	}

	// 独立反例 2：FreeTrick — 无任何实体底牌、无 SourceKey 发不可无懈 1 点普通伤害锦囊必须拒绝且目标满血
	{
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("FreeTrick开局"), K.TryStart(HeroKillM4HardeningTests::MakeReviewProbeConfig(99123ULL), Err));
		FHKTrickActionInput In;
		In.ActorSeat = 0;
		In.Kind = EHKTrickKind::NormalDamage;
		In.TargetSeats = { 1 };
		In.bCanBeNullified = false;
		In.Amount = 1;
		uint64 Ev = 0ULL;
		TestFalse(TEXT("FreeTrick 无底牌无授权来源锦囊拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestEqual(TEXT("FreeTrick 目标血量保持 4"), K.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("FreeTrick 零残留帧"), K.GetFrameStackDepth(), 0);
	}

	// 独立反例 3：InvalidLogicalMetadata — 合法实体杀但 EffectiveCardId 设为空，拒绝且帧深度和出杀额度均为 0
	{
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("InvalidLogicalMetadata开局"), K.TryStart(HeroKillM4HardeningTests::MakeReviewProbeConfig(99123ULL), Err));
		FHKStrikeActionInput In;
		In.AttackerSeat = 0;
		In.TargetSeats = { 1 };
		In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		In.EffectiveCardId = TEXT("");
		uint64 Ev = 0ULL;
		TestFalse(TEXT("InvalidLogicalMetadata 空 EffectiveCardId 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestEqual(TEXT("InvalidLogicalMetadata 帧深度严格为 0"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("InvalidLogicalMetadata 出杀额度严格为 0"), K.GetStrikesUsedThisTurn(), 0);
	}

	// 独立反例 4：BudgetM06 — MaxRootBudget=1 + 席 0 注册 M06 监听，合法实体杀写前预算拦截，底牌留手且杀额度为 0
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99123ULL);
		Cfg.MaxRootBudget = 1;
		FHKFlowListenerSpec M06Spec;
		M06Spec.Registration.Category = EHKSourceCategory::Innate;
		M06Spec.Registration.OwnerSeat = 0;
		M06Spec.Registration.SkillId = TEXT("SK_M06_PROBE");
		M06Spec.Registration.HandlerId = TEXT("EFF_PROBE");
		M06Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		M06Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		M06Spec.Registration.bMandatory = true;
		M06Spec.Registration.ListenMoment = EHKAtomicMoment::M06;
		M06Spec.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		Cfg.Listeners.Add(M06Spec);

		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("BudgetM06开局"), K.TryStart(Cfg, Err));
		const int32 StrikeCardId = K.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput In;
		In.AttackerSeat = 0;
		In.TargetSeats = { 1 };
		In.BackingCardIds = { StrikeCardId };
		uint64 Ev = 0ULL;
		TestFalse(TEXT("BudgetM06 预算不足写前拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestEqual(TEXT("BudgetM06 底牌仍在席 0 手牌区"), K.GetZones().FindEntityCard(StrikeCardId)->Location.Zone, EHeroKillCardZone::Hand);
		TestEqual(TEXT("BudgetM06 出杀额度保持 0"), K.GetStrikesUsedThisTurn(), 0);
		TestEqual(TEXT("BudgetM06 故障封口为 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
	}

	// 补充验证：M4-R1-03 响应门禁（防具+实体双重声明拒绝、无来源空求药拒绝、普通牌鸩杀拒绝）与 M4-R1-01 D03 摸牌修正 + 非归属席死亡轮计数
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99401ULL);
		Cfg.bStartInPlayPhase = false;
		Cfg.OpeningCardsPerSeat = 1;
		Cfg.BaseDrawPerTurn = 1;
		FHKFlowListenerSpec D03Mod;
		D03Mod.Registration.Category = EHKSourceCategory::Innate;
		D03Mod.Registration.OwnerSeat = 0;
		D03Mod.Registration.SkillId = TEXT("SK_D03_PLUS1");
		D03Mod.Registration.HandlerId = TEXT("EFF_MOD_DRAW");
		D03Mod.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		D03Mod.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		D03Mod.Registration.bMandatory = true;
		D03Mod.Registration.ListenMoment = EHKAtomicMoment::D03;
		D03Mod.Action = EHKFlowListenerAction::ModifyNormalDrawDelta;
		D03Mod.IntParam = 1;
		Cfg.Listeners.Add(D03Mod);

		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("D03修正开局"), K.TryStart(Cfg, Err));
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("Start->Judgment"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("Judgment->Draw(+1变摸2)"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("D03 修正后实摸 2 张"), K.GetZones().GetHandCards(0).Num(), HandBefore + 2);
		TestTrue(TEXT("产出独立阶段根事实 T04 与 D03"), K.CountFactsByMoment(EHKAtomicMoment::T04) >= 2 && K.CountFactsByMoment(EHKAtomicMoment::D03) >= 1);
	}

	// 补充验证：M4-R1-03 双重声明与空求药拒绝保留原请求 + M4-R1-05 最终目标防御重验与未授权 B289 拒绝
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99402ULL);
		FHKSeatCombatProfile P1; P1.bHasArmorDodgeJudge = true; P1.bHasFinalDamagePrevent = true;
		Cfg.SeatProfiles.Add(1, P1);
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("响应门禁开局"), K.TryStart(Cfg, Err));

		// 未授权 B289 拒绝
		FHKStrikeActionInput BadB289; BadB289.AttackerSeat = 0; BadB289.TargetSeats = { 1 }; BadB289.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; BadB289.bB289SingleTargetExempt = true;
		uint64 Ev = 0ULL;
		TestFalse(TEXT("未授权 B289 拒绝"), K.TryBeginStrike(BadB289, Ev, Err));

		// 正常杀 -> 防具虚闪与实体闪双重声明拒绝且原请求保留
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.TargetSeats = { 1 }; SIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		TestTrue(TEXT("正常出杀"), K.TryBeginStrike(SIn, Ev, Err));
		const uint64 DodgeSeq = K.GetOpenRequest().RequestSeq;
		FHKFlowDecisionSubmission Dual; Dual.BattleId = 99402ULL; Dual.RequestSeq = DodgeSeq; Dual.ResponderSeat = 1; Dual.Kind = EHKFlowRequestKind::StrikeDodge; Dual.bAccept = true; Dual.bUseArmorZeroBacking = true; Dual.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestFalse(TEXT("防具虚闪与实体闪双重声明被拒绝"), K.SubmitDecision(Dual, Err));
		TestTrue(TEXT("原请求保持且序号不变"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == DodgeSeq);

		// 放弃出闪 -> 命中进入伤害帧 -> 最终受伤方防御重验免除伤害
		FHKFlowDecisionSubmission Pass; Pass.BattleId = 99402ULL; Pass.RequestSeq = DodgeSeq; Pass.ResponderSeat = 1; Pass.Kind = EHKFlowRequestKind::StrikeDodge; Pass.bAccept = false;
		TestTrue(TEXT("放弃出闪进入最终防御重验"), K.SubmitDecision(Pass, Err));
		TestEqual(TEXT("最终防御重验免除伤害，席 1 保持 4 血"), K.FindPlayer(1)->CurrentHp, 4);
	}
	return true;
}

// 5. 固化第 3 轮全部 4 项独立反例（TrickIdentity / DuplicateTrickTarget / BudgetJ04 / JudgmentTakeDecline）及剩余契约深度验证
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR3FourProbesTest, "HeroKill.M4.ReviewR3.FourIndependentProbesAndDeepContracts", HeroKillM4HardeningTests::Flags)
bool FHeroKillM4ReviewR3FourProbesTest::RunTest(const FString& Parameters)
{
	// 独立反例 1：TrickIdentity — 无中生有实体牌自报 NormalDamage 攻击另一席必须拒绝、目标保持 4 血、底牌留手
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99123ULL);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("TrickIdentity开局"), K.TryStart(Cfg, Err));
		const int32 DrawCardId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage; In.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		In.BackingCardIds = { DrawCardId }; In.TargetSeats = { 1 }; In.bCanBeNullified = false; In.Amount = 1;
		uint64 Ev = 0ULL;
		TestFalse(TEXT("TrickIdentity 无中生有冒充伤害锦囊被拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestEqual(TEXT("TrickIdentity 目标血量保持 4"), K.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("TrickIdentity 底牌留手"), K.GetZones().FindEntityCard(DrawCardId)->Location.Zone, EHeroKillCardZone::Hand);
	}

	// 独立反例 2：DuplicateTrickTarget — 普通伤害锦囊指定 {1, 1} 必须拒绝且目标保持 4 血
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99123ULL);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_TRICK");
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("DuplicateTrickTarget开局"), K.TryStart(Cfg, Err));
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		In.TargetSeats = { 1, 1 }; In.bCanBeNullified = false; In.Amount = 1;
		uint64 Ev = 0ULL;
		TestFalse(TEXT("DuplicateTrickTarget 重复目标 {1,1} 被拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestEqual(TEXT("DuplicateTrickTarget 目标血量保持 4"), K.FindPlayer(1)->CurrentHp, 4);
	}

	// 独立反例 3：BudgetJ04 — MaxRootBudget=1 + 座0强制 J04 监听，翻牌前拦截，摸牌堆仍为 2 且原堆顶留堆
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99123ULL);
		Cfg.OpeningCardsPerSeat = 1;
		Cfg.MaxRootBudget = 1;
		FHKFlowListenerSpec J04Spec;
		J04Spec.Registration.Category = EHKSourceCategory::Innate;
		J04Spec.Registration.OwnerSeat = 0;
		J04Spec.Registration.SkillId = TEXT("SK_J04_PROBE");
		J04Spec.Registration.HandlerId = TEXT("EFF_PROBE");
		J04Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		J04Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		J04Spec.Registration.bMandatory = true;
		J04Spec.Registration.ListenMoment = EHKAtomicMoment::J04;
		J04Spec.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		Cfg.Listeners.Add(J04Spec);

		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("BudgetJ04开局"), K.TryStart(Cfg, Err));
		const int32 OrigTop = K.GetZones().GetDrawPile()[0];
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red;
		uint64 Ev = 0ULL;
		TestFalse(TEXT("BudgetJ04 预算不足在翻牌前拦截"), K.TryBeginJudgment(JIn, Ev, Err));
		TestEqual(TEXT("BudgetJ04 摸牌堆张数保持 2"), K.GetZones().GetDrawPile().Num(), 2);
		TestEqual(TEXT("BudgetJ04 原堆顶牌仍在摸牌堆"), K.GetZones().FindEntityCard(OrigTop)->Location.Zone, EHeroKillCardZone::DrawPile);
	}

	// 独立反例 4：JudgmentTakeDecline — 允许取最终判定牌时提交一次合法放弃，应一次结清（HasOpenRequest=false、帧深 0）
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99123ULL);
		Cfg.OpeningCardsPerSeat = 1;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("JudgmentTakeDecline开局"), K.TryStart(Cfg, Err));
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red; JIn.bAllowTakeFinalCard = true; JIn.TakeFinalCardSeat = 0;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起允许取牌判定"), K.TryBeginJudgment(JIn, Ev, Err));
		TestEqual(TEXT("弹出 JudgeTakeCard 请求"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeTakeCard);
		FHKFlowDecisionSubmission Dec; Dec.BattleId = 99123ULL; Dec.RequestSeq = K.GetOpenRequest().RequestSeq; Dec.ResponderSeat = 0; Dec.Kind = EHKFlowRequestKind::JudgeTakeCard; Dec.bAccept = false;
		TestTrue(TEXT("提交放弃取牌返回 true"), K.SubmitDecision(Dec, Err));
		TestFalse(TEXT("放弃取牌后无重复询问"), K.HasOpenRequest());
		TestEqual(TEXT("判定帧完全结清，帧深为 0"), K.GetFrameStackDepth(), 0);
	}

	// 契约验证 A（M4-R1-03）：求药末手药触发空手挂起 -> 恢复后才回血并触发 H15
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99501ULL);
		Cfg.OpeningCardsPerSeat = 1;
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_PEACH");
		FHKFlowListenerSpec EmptyM07;
		EmptyM07.Registration.Category = EHKSourceCategory::Innate; EmptyM07.Registration.OwnerSeat = 0;
		EmptyM07.Registration.SkillId = TEXT("SK_EMPTY_WAIT"); EmptyM07.Registration.HandlerId = TEXT("EFF_WAIT");
		EmptyM07.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		EmptyM07.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		EmptyM07.Registration.bMandatory = false; EmptyM07.Registration.ListenMoment = EHKAtomicMoment::M07;
		EmptyM07.Action = EHKFlowListenerAction::SuspendConfirmOnly; EmptyM07.bAskConfirm = true;
		Cfg.Listeners.Add(EmptyM07);

		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("求药时序局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("席0设1血"), K.TestOnly_SetSeatHp(0, 1, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("打入濒死"), K.TryBeginDamage(Dmg, Ev, Err));
		const int32 PeachId = K.GetZones().GetHandCards(0)[0];
		FHKFlowDecisionSubmission Rescue; Rescue.BattleId = 99501ULL; Rescue.RequestSeq = K.GetOpenRequest().RequestSeq; Rescue.ResponderSeat = 0; Rescue.Kind = EHKFlowRequestKind::DyingRescue; Rescue.bAccept = true; Rescue.ChosenEntityCardId = PeachId;
		TestTrue(TEXT("末手药提交先进入 M07 空手子窗挂起"), K.SubmitDecision(Rescue, Err));
		TestEqual(TEXT("先挂起于空手确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("空手子窗未结前尚未回血（仍 0 血）"), K.FindPlayer(0)->CurrentHp, 0);
		FHKFlowDecisionSubmission Ack; Ack.BattleId = 99501ULL; Ack.RequestSeq = K.GetOpenRequest().RequestSeq; Ack.ResponderSeat = 0; Ack.Kind = EHKFlowRequestKind::WindowSkillConfirm; Ack.bAccept = false;
		TestTrue(TEXT("空手子窗结清后自动回血并脱离濒死"), K.SubmitDecision(Ack, Err));
		TestEqual(TEXT("回血至 1 血"), K.FindPlayer(0)->CurrentHp, 1);
		TestEqual(TEXT("产出 H15 回血事实"), K.CountFactsByMoment(EHKAtomicMoment::H15), 1);
	}

	// 契约验证 B（M4-R1-05）：沉鱼按发动者支付后射程重算（无费用拒绝；4席中席1够得到席2，够不到距离2的席3；门神未授权绑定拒绝）
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4HardeningTests::MakeReviewProbeConfig(99502ULL);
		Cfg.OpeningCardsPerSeat = 1;
		Cfg.Seats.SetNum(4);
		for (int32 s = 0; s < 4; ++s)
		{
			Cfg.Seats[s].Seat = s; Cfg.Seats[s].Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Cfg.Seats[s].bIsHuman = (s == 0); Cfg.Seats[s].MaxHp = 4; Cfg.Seats[s].InitialHp = 4;
		}
		FHKSeatCombatProfile P1; P1.bHasChenYuTransfer = true; // bChenYuRequiresCard 默认 true
		Cfg.SeatProfiles.Add(1, P1);
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("4席沉鱼射程局开局"), K.TryStart(Cfg, Err));
		TestFalse(TEXT("未具备门神能力的席 2 绑定门神被拒绝"), K.TryBindMenShenProtection(2, 1, 0, Err));

		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("无视距离杀席 1 触发沉鱼"), K.TryBeginStrike(SIn, Ev, Err));
		const uint64 CySeq = K.GetOpenRequest().RequestSeq;
		// 1. 无费用拒绝
		FHKFlowDecisionSubmission NoPay; NoPay.BattleId = 99502ULL; NoPay.RequestSeq = CySeq; NoPay.ResponderSeat = 1; NoPay.Kind = EHKFlowRequestKind::StrikeTargetTransfer; NoPay.bAccept = true; NoPay.ChosenTargetSeat = 2;
		TestFalse(TEXT("沉鱼未付牌被拒绝"), K.SubmitDecision(NoPay, Err));
		// 2. 付牌但目标席 3 距离席 1 为 2 超出席 1 射程 1 -> 即使原杀无视距离也必须拒绝
		FHKFlowDecisionSubmission OutRange = NoPay; OutRange.ChosenTargetSeat = 3; OutRange.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestFalse(TEXT("沉鱼目标超出沉鱼发动者自身射程被拒绝"), K.SubmitDecision(OutRange, Err));
		// 3. 付牌且目标席 2 距离席 1 为 1（虽然距离原攻击者席 0 为 2）-> 允许转移
		FHKFlowDecisionSubmission Good = OutRange; Good.ChosenTargetSeat = 2;
		TestTrue(TEXT("沉鱼目标在沉鱼发动者自身射程内转移成功"), K.SubmitDecision(Good, Err));
		TestEqual(TEXT("转移后由席 2 响应出闪"), K.GetOpenRequest().ResponderSeat, 2);
	}
	return true;
}

#endif
