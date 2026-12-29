// 版权与工程归属：HeroKill
// 职责：逐行验收 28C-10 判定、反制与特殊交互矩阵（10.01～10.12），覆盖天香取消/双空 B112、连续改判、改判弃牌子树阻塞、同名延时禁重/后入先判、手捧雷防死循环、0~3 层无懈、决斗双杀、借刀内杀、五谷池、暗拼/攻心/直接分配。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头测试，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C10Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 SeatCount, int32 Opening, const TArray<TPair<FString, EHeroKillCardSuit>>& Cards, bool bRecycle = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.Deck.DeckId = TEXT("DECK_28C10");
		Cfg.Deck.Name = TEXT("28C10 判定与无懈测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = bRecycle;
		for (int32 i = 0; i < Cards.Num(); ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = Cards[i].Key;
			E.Suit = Cards[i].Value;
			FHeroKillCardRank::TryCreatePhysical((i % 9) + 2, E.Rank);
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

// 10.01：天香取消与牌堆双空 — 均无改判，前者留延时，后者按 B112 处理
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_01_Test, "HeroKill.S28C10.01.BeforeCancelKeepsDelayedAndEmptyDeckB112", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_01_Test::RunTest(const FString& Parameters)
{
	// 分支 A：天香翻前取消 -> 无改判，延时牌原位留置
	{
		TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
			{ TEXT("DELAY_SKIP"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(10011ULL, 2, 2, Deck);
		FHKSeatCombatProfile P0; P0.bHasBeforeJudgeCancel = true; P0.bBeforeJudgeCancelRequiresCard = true; P0.bHasJudgeModify = true;
		Cfg.SeatProfiles.Add(0, P0);

		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局A"), K.TryStart(Cfg, Err));
		const int32 DelayCard = K.GetZones().GetHandCards(0)[0];
		const int32 CancelCostCard = K.GetZones().GetHandCards(0)[1];
		TestTrue(TEXT("放置延时"), K.TryPlaceDelayedTrick(0, 0, DelayCard, TEXT("DELAY_SKIP"), false, Err));
		uint64 Ev = 0ULL;
		TestTrue(TEXT("进入判定阶段"), K.TryBeginDelayedJudgmentPhase(0, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("先问天香翻前取消"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeBeforeCancel);
		FHKFlowDecisionSubmission CancelNoCost; CancelNoCost.BattleId = 10011ULL; CancelNoCost.RequestSeq = K.GetOpenRequest().RequestSeq; CancelNoCost.ResponderSeat = 0; CancelNoCost.Kind = EHKFlowRequestKind::JudgeBeforeCancel; CancelNoCost.bAccept = true;
		TestFalse(TEXT("未付费用被拒绝且保留原请求"), K.SubmitDecision(CancelNoCost, Err));
		FHKFlowDecisionSubmission Cancel = CancelNoCost; Cancel.ChosenEntityCardId = CancelCostCard;
		TestTrue(TEXT("支付手牌费用后天香取消成功"), K.SubmitDecision(Cancel, Err));
		TestFalse(TEXT("取消后无改判请求"), K.HasOpenRequest());
		TestEqual(TEXT("延时牌原位留置判定区"), K.GetZones().GetJudgmentCards(0).Num(), 1);
		TestEqual(TEXT("J01 次数"), K.CountFactsByMoment(EHKAtomicMoment::J01), 1);
		TestEqual(TEXT("J02 次数"), K.CountFactsByMoment(EHKAtomicMoment::J02), 1);
		TestEqual(TEXT("产出 J03 判定取消事实"), K.CountFactsByMoment(EHKAtomicMoment::J03), 1);
	}
	// 分支 B：牌堆双空 B112 -> 无改判，返回 NoCard(3)
	{
		TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }
		};
		FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(10012ULL, 2, 1, Deck, false);
		FHKSeatCombatProfile P0; P0.bHasJudgeModify = true;
		Cfg.SeatProfiles.Add(0, P0);
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局B（摸牌堆0张）"), K.TryStart(Cfg, Err));
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("双空判定不报错"), K.TryBeginJudgment(JIn, Ev, Err));
		TestFalse(TEXT("双空不触发改判"), K.HasOpenRequest());
		TestEqual(TEXT("返回 B112 无牌码 3"), K.GetLastJudgmentResultCode(), 3);
	}
	return true;
}

// 10.02：连续两人改判 — 后者见最新牌，旧牌各清一次，最终牌唯一
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_02_Test, "HeroKill.S28C10.02.TwoConsecutiveJudgeModifiersSeeLatestCard", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_02_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_M0"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_M1"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_ORIG"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_EXTRA"), EHeroKillCardSuit::Diamond }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(1002ULL, 2, 1, Deck);
	FHKSeatCombatProfile ModP; ModP.bHasJudgeModify = true;
	Cfg.SeatProfiles.Add(0, ModP);
	Cfg.SeatProfiles.Add(1, ModP);

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	const int32 C0 = K.GetZones().GetHandCards(0)[0];
	const int32 C1 = K.GetZones().GetHandCards(1)[0];
	FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredSuit = EHeroKillCardSuit::Spade;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("开判"), K.TryBeginJudgment(JIn, Ev, Err));

	// 席 0 先改为 C0（红桃）
	TestEqual(TEXT("先问席 0 改判"), K.GetOpenRequest().ResponderSeat, 0);
	FHKFlowDecisionSubmission M0; M0.BattleId = 1002ULL; M0.RequestSeq = K.GetOpenRequest().RequestSeq; M0.ResponderSeat = 0; M0.Kind = EHKFlowRequestKind::JudgeModifyCard; M0.bAccept = true; M0.ChosenEntityCardId = C0;
	TestTrue(TEXT("席 0 改判"), K.SubmitDecision(M0, Err));

	// 席 1 看到最新判定牌为 C0，再改为 C1（黑桃）
	TestEqual(TEXT("再问席 1 改判"), K.GetOpenRequest().ResponderSeat, 1);
	if (TestTrue(TEXT("改判请求含当前判定牌信息"), K.GetOpenRequest().Options.Num() > 0))
	{
		TestEqual(TEXT("席 1 看到最新判定牌 C0"), K.GetOpenRequest().Options[0].PublicEntityCardId, C0);
	}
	FHKFlowDecisionSubmission M1; M1.BattleId = 1002ULL; M1.RequestSeq = K.GetOpenRequest().RequestSeq; M1.ResponderSeat = 1; M1.Kind = EHKFlowRequestKind::JudgeModifyCard; M1.bAccept = true; M1.ChosenEntityCardId = C1;
	TestTrue(TEXT("席 1 改判为黑桃"), K.SubmitDecision(M1, Err));

	TestEqual(TEXT("J05 次数"), K.CountFactsByMoment(EHKAtomicMoment::J05), 2);
	TestEqual(TEXT("最终按黑桃判定成功"), K.GetLastJudgmentResultCode(), 1);
	TestTrue(TEXT("牌区守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

// 10.03：改判弃牌引发等待 — 后席尚未收到请求，恢复不重付
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_03_Test, "HeroKill.S28C10.03.JudgeModifyDiscardSubtreeBlocksNextModifier", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_03_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_M0"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_M1"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_ORIG"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_EXTRA"), EHeroKillCardSuit::Diamond }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(1003ULL, 2, 1, Deck);
	FHKSeatCombatProfile ModP; ModP.bHasJudgeModify = true;
	Cfg.SeatProfiles.Add(0, ModP);
	Cfg.SeatProfiles.Add(1, ModP);

	// 监听旧判定牌被弃置（M08），触发挂起确认，阻塞席 1 的改判询问
	FHKFlowListenerSpec DiscWait;
	DiscWait.Registration.Category = EHKSourceCategory::Innate;
	DiscWait.Registration.OwnerSeat = 0;
	DiscWait.Registration.SkillId = TEXT("SK_MOD_DISC_WAIT");
	DiscWait.Registration.HandlerId = TEXT("EFF_WAIT");
	DiscWait.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	DiscWait.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	DiscWait.Registration.bMandatory = false;
	DiscWait.Registration.ListenMoment = EHKAtomicMoment::M02;
	DiscWait.Action = EHKFlowListenerAction::SuspendConfirmOnly;
	DiscWait.bAskConfirm = true;
	Cfg.Listeners.Add(DiscWait);

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	const int32 C0 = K.GetZones().GetHandCards(0)[0];
	FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("开判"), K.TryBeginJudgment(JIn, Ev, Err));
	if (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
	{
		FHKFlowDecisionSubmission FlipResume; FlipResume.BattleId = 1003ULL; FlipResume.RequestSeq = K.GetOpenRequest().RequestSeq; FlipResume.ResponderSeat = K.GetOpenRequest().ResponderSeat; FlipResume.Kind = EHKFlowRequestKind::WindowSkillConfirm; FlipResume.bAccept = false;
		TestTrue(TEXT("结清翻牌移牌子窗后进入改判询问"), K.SubmitDecision(FlipResume, Err));
	}

	FHKFlowDecisionSubmission M0; M0.BattleId = 1003ULL; M0.RequestSeq = K.GetOpenRequest().RequestSeq; M0.ResponderSeat = 0; M0.Kind = EHKFlowRequestKind::JudgeModifyCard; M0.bAccept = true; M0.ChosenEntityCardId = C0;
	TestTrue(TEXT("席 0 改判触发旧牌弃置挂起"), K.SubmitDecision(M0, Err));
	TestEqual(TEXT("此时挂起于弃牌监听窗，后席尚未收到改判请求"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);

	FHKFlowDecisionSubmission Resume; Resume.BattleId = 1003ULL; Resume.RequestSeq = K.GetOpenRequest().RequestSeq; Resume.ResponderSeat = 0; Resume.Kind = EHKFlowRequestKind::WindowSkillConfirm; Resume.bAccept = false;
	TestTrue(TEXT("弃牌子树结清后才轮到席 1 改判"), K.SubmitDecision(Resume, Err));
	TestEqual(TEXT("现在轮到席 1 改判"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeModifyCard);
	TestEqual(TEXT("应答席为 1"), K.GetOpenRequest().ResponderSeat, 1);
	return true;
}

// 10.04：同名转化延时和异名两张 — 同名拒绝，异名后入先判
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_04_Test, "HeroKill.S28C10.04.DelayedSameNameRejectAndLifoOrder", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_04_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_A"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_B"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_C"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_J1"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_J2"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_J3"), EHeroKillCardSuit::Club }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(1004ULL, 2, 2, Deck);
	// 为席 0 配置合法延时转化来源，支持将手牌转化为 DELAY_A 或 DELAY_B
	FHKSourceRegistrationSpec DelayConv;
	DelayConv.OwnerSeat = 0; DelayConv.SkillId = TEXT("SK_DELAY_CONVERT"); DelayConv.HandlerId = TEXT("AUTH_DELAY_CONV");
	DelayConv.Category = EHKSourceCategory::Innate; DelayConv.Channel = EHKSourceChannel::Active;
	DelayConv.bAllowVirtualConvert = true;
	DelayConv.AllowedAuthPurposes = { EHKSourceAuthPurpose::DelayedPlace };
	DelayConv.AllowedAuthRoles = { EHKCardRole::Trick };
	DelayConv.AllowedEffectiveCardIds = { TEXT("DELAY_A"), TEXT("DELAY_B") };
	Cfg.AuthSources.Add(DelayConv);
	FHKCardEffectParamOverride DefA; DefA.bIsDelayedTrick = true; DefA.bIsDelayedThunder = false;
	Cfg.CardEffectParamsByCardId.Add(TEXT("DELAY_A"), DefA);
	Cfg.CardEffectParamsByCardId.Add(TEXT("DELAY_B"), DefA);

	// 空区对照：先证席 0 第二张牌经合法来源可作为 DELAY_A 放置
	{
		FHKBattleFlowKernel KEmpty; FString EmptyErr;
		TestTrue(TEXT("空区对照开局"), KEmpty.TryStart(Cfg, EmptyErr));
		uint64 CId = 0ULL; uint32 CGen = 0U;
		for (const auto& Inst : KEmpty.GetRegistry().GetAllInstances()) { if (Inst.bActive && Inst.Spec.SkillId == TEXT("SK_DELAY_CONVERT")) { CId = Inst.SourceInstanceId; CGen = Inst.SourceGeneration; break; } }
		const TArray<int32> H0Empty = KEmpty.GetZones().GetHandCards(0);
		TestTrue(TEXT("空区对照：第二张牌经合法来源可作 DELAY_A"), KEmpty.TryPlaceDelayedTrick(0, 1, H0Empty[1], TEXT("DELAY_A"), false, EmptyErr, TEXT("SK_DELAY_CONVERT"), CId, CGen));
	}

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	uint64 ConvId = 0ULL; uint32 ConvGen = 0U;
	for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.bActive && Inst.Spec.SkillId == TEXT("SK_DELAY_CONVERT")) { ConvId = Inst.SourceInstanceId; ConvGen = Inst.SourceGeneration; break; } }
	const TArray<int32> H0 = K.GetZones().GetHandCards(0);
	const int32 H1 = K.GetZones().GetHandCards(1)[0];

	// 玩家路径反例：即使目标判定区为空，席 0 使用席 1 的手牌 H1 放延时仍必须拒绝
	TestFalse(TEXT("越权反例：席 0 用席 1 的牌放延时拒绝"), K.TryPlaceDelayedTrick(0, 1, H1, TEXT("DELAY_B"), false, Err, TEXT("SK_DELAY_CONVERT"), ConvId, ConvGen));
	TestEqual(TEXT("越权拒绝后席 1 手牌未移动"), K.GetZones().GetHandCards(1).Num(), 2);
	TestEqual(TEXT("越权拒绝后目标判定区仍空"), K.GetZones().GetJudgmentCards(1).Num(), 0);

	TestTrue(TEXT("先放 DELAY_A"), K.TryPlaceDelayedTrick(0, 1, H0[0], TEXT("DELAY_A"), false, Err, TEXT("SK_DELAY_CONVERT"), ConvId, ConvGen));
	TestFalse(TEXT("同名转化延时拒绝"), K.TryPlaceDelayedTrick(0, 1, H0[1], TEXT("DELAY_A"), false, Err, TEXT("SK_DELAY_CONVERT"), ConvId, ConvGen));
	TestTrue(TEXT("后放异名 DELAY_B"), K.TryPlaceDelayedTrick(0, 1, H0[1], TEXT("DELAY_B"), false, Err, TEXT("SK_DELAY_CONVERT"), ConvId, ConvGen));

	uint64 Ev = 0ULL;
	TestTrue(TEXT("结算判定区"), K.TryBeginDelayedJudgmentPhase(1, Ev, Err));
	HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
	int32 IdxB = INDEX_NONE;
	int32 IdxA = INDEX_NONE;
	for (int32 i = 0; i < K.GetExecutionLog().Num(); ++i)
	{
		if (K.GetExecutionLog()[i].Contains(TEXT("Name=DELAY_B"))) IdxB = i;
		if (K.GetExecutionLog()[i].Contains(TEXT("Name=DELAY_A"))) IdxA = i;
	}
	TestTrue(TEXT("后入先判：DELAY_B 先于 DELAY_A"), IdxB != INDEX_NONE && IdxA != INDEX_NONE && IdxB < IdxA);
	return true;
}

// 10.05：雷绕场无人可接 — 自身合法留回本阶段不重判，防死循环
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_05_Test, "HeroKill.S28C10.05.ThunderWrapAroundNoInfiniteLoop", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_05_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_T1"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_T2"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_JUDGE_SAFE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_EXTRA"), EHeroKillCardSuit::Diamond }
	};
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("2席开局"), K.TryStart(HeroKillS28C10Tests::MakeConfig(1005ULL, 2, 1, Deck), Err));
	const int32 T0 = K.GetZones().GetHandCards(0)[0];
	const int32 T1 = K.GetZones().GetHandCards(1)[0];
	// 玩家路径反例：席 1 在席 0 回合直接放雷必须拒绝
	TestFalse(TEXT("反例：席 1 在席 0 回合放雷拒绝"), K.TryPlaceDelayedTrick(1, 1, T1, TEXT("DELAY_THUNDER"), true, Err));
	TestEqual(TEXT("拒绝后席 1 判定区为空"), K.GetZones().GetJudgmentCards(1).Num(), 0);
	// 测试专用开局布场经唯一写点给两席各置同名雷并建立绑定，再从席 0 自然判定
	TestTrue(TEXT("布场：席 0 置雷"), K.TestOnly_PlaceDelayedTrickSetup(0, T0, TEXT("DELAY_THUNDER"), true, Err));
	TestTrue(TEXT("布场：席 1 置同名雷"), K.TestOnly_PlaceDelayedTrickSetup(1, T1, TEXT("DELAY_THUNDER"), true, Err));

	uint64 Ev = 0ULL;
	TestTrue(TEXT("席 0 判定安全并留回不死循环"), K.TryBeginDelayedJudgmentPhase(0, Ev, Err));
	TestEqual(TEXT("留回只发布一次传递完成"), K.CountFactsByMoment(EHKAtomicMoment::J11), 1);
	TestTrue(TEXT("传递完成保留原实体及原席"), K.GetPublishedFacts().ContainsByPredicate([&](const auto& F)
	{
		return F.Moment == EHKAtomicMoment::J11 && F.UnitIndex == static_cast<uint64>(T0)
			&& F.Participants.ActorSeat == 0 && F.Participants.AffectedSeat == 0;
	}));
	TestEqual(TEXT("席 0 仍保留手捧雷"), K.GetZones().GetJudgmentCards(0).Num(), 1);
	TestEqual(TEXT("席 0 未受伤"), K.FindPlayer(0)->CurrentHp, 4);
	return true;
}

// 10.06：零至三层无懈 — 偶数原项有效，奇数失效，其他目标不受影响
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_06_Test, "HeroKill.S28C10.06.ZeroToThreeLayerNullifyParityAndTargetIsolation", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_06_Test::RunTest(const FString& Parameters)
{
	for (int32 Layers : { 0, 1, 2, 3 })
	{
		TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
			{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Diamond },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade }
		};
		FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(10060ULL + Layers, 2, 2, Deck);
		FHKSourceRegistrationSpec TrickAuth;
		TrickAuth.OwnerSeat = 0; TrickAuth.SkillId = TEXT("S28C10_TRICK"); TrickAuth.HandlerId = TEXT("AUTH_TRICK");
		TrickAuth.Category = EHKSourceCategory::Innate; TrickAuth.Channel = EHKSourceChannel::Active;
		TrickAuth.bAllowZeroBacking = true; TrickAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; TrickAuth.AllowedAuthRoles = { EHKCardRole::Trick };
		Cfg.AuthSources.Add(TrickAuth);
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage; In.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE"); In.TargetSeats = { 1 }; In.Amount = 1; In.SourceKey = TEXT("S28C10_TRICK");
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.bActive && Inst.Spec.SkillId == TEXT("S28C10_TRICK")) { In.SourceInstanceId = Inst.SourceInstanceId; In.SourceGeneration = Inst.SourceGeneration; break; } }
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起伤害锦囊"), K.TryBeginTrick(In, Ev, Err));

		int32 Played = 0;
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			const int32 Seat = K.GetOpenRequest().ResponderSeat;
			FHKFlowDecisionSubmission Sub; Sub.BattleId = 10060ULL + Layers; Sub.RequestSeq = K.GetOpenRequest().RequestSeq; Sub.ResponderSeat = Seat; Sub.Kind = EHKFlowRequestKind::NullifyRespond;
			if (Played < Layers && K.GetZones().GetHandCards(Seat).Num() > 0)
			{
				Sub.bAccept = true;
				Sub.ChosenEntityCardId = K.GetZones().GetHandCards(Seat)[0];
				++Played;
			}
			else
			{
				Sub.bAccept = false;
			}
			TestTrue(TEXT("提交无懈层"), K.SubmitDecision(Sub, Err));
		}
		const bool bShouldNegate = ((Layers % 2) == 1);
		TestEqual(TEXT("奇偶抵消正确"), K.WasLastNullifyNegated(), bShouldNegate);
		TestEqual(TEXT("伤害生效与奇偶一致"), K.FindPlayer(1)->CurrentHp, bShouldNegate ? 4 : 3);
	}
	return true;
}

// 10.07：前层放弃者本层反制 — 允许再入，每层起点正确，不能重答旧层
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_07_Test, "HeroKill.S28C10.07.PreviousLayerDeclinerReentersAndOldSeqRejected", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_07_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(1007ULL, 2, 1, Deck);
	FHKSourceRegistrationSpec TrickAuth;
	TrickAuth.OwnerSeat = 0; TrickAuth.SkillId = TEXT("S28C10_TRICK"); TrickAuth.HandlerId = TEXT("AUTH_TRICK");
	TrickAuth.Category = EHKSourceCategory::Innate; TrickAuth.Channel = EHKSourceChannel::Active;
	TrickAuth.bAllowZeroBacking = true; TrickAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; TrickAuth.AllowedAuthRoles = { EHKCardRole::Trick };
	Cfg.AuthSources.Add(TrickAuth);
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage; In.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE"); In.TargetSeats = { 1 }; In.Amount = 1; In.SourceKey = TEXT("S28C10_TRICK");
	for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.bActive && Inst.Spec.SkillId == TEXT("S28C10_TRICK")) { In.SourceInstanceId = Inst.SourceInstanceId; In.SourceGeneration = Inst.SourceGeneration; break; } }
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起锦囊"), K.TryBeginTrick(In, Ev, Err));

	// 第 0 层：席 0 先放弃，席 1 出无懈进入第 1 层 -> 第 1 层重新从席 0 起问，旧层 Seq 被拒绝！
	const uint64 OldSeq = K.GetOpenRequest().RequestSeq;
	TestEqual(TEXT("第0层起点为席 0"), K.GetOpenRequest().ResponderSeat, 0);
	FHKFlowDecisionSubmission No0; No0.BattleId = 1007ULL; No0.RequestSeq = OldSeq; No0.ResponderSeat = 0; No0.Kind = EHKFlowRequestKind::NullifyRespond; No0.bAccept = false;
	TestTrue(TEXT("席 0 第 0 层放弃"), K.SubmitDecision(No0, Err));

	FHKFlowDecisionSubmission Yes1; Yes1.BattleId = 1007ULL; Yes1.RequestSeq = K.GetOpenRequest().RequestSeq; Yes1.ResponderSeat = 1; Yes1.Kind = EHKFlowRequestKind::NullifyRespond; Yes1.bAccept = true; Yes1.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("席 1 出第 1 层无懈"), K.SubmitDecision(Yes1, Err));

	TestEqual(TEXT("第1层重新从席 0 起问（前层放弃者再入）"), K.GetOpenRequest().ResponderSeat, 0);
	FHKFlowDecisionSubmission OldReply; OldReply.BattleId = 1007ULL; OldReply.RequestSeq = OldSeq; OldReply.ResponderSeat = 0; OldReply.Kind = EHKFlowRequestKind::NullifyRespond; OldReply.bAccept = false;
	TestFalse(TEXT("旧层序号拒绝重答"), K.SubmitDecision(OldReply, Err));

	FHKFlowDecisionSubmission Yes0; Yes0.BattleId = 1007ULL; Yes0.RequestSeq = K.GetOpenRequest().RequestSeq; Yes0.ResponderSeat = 0; Yes0.Kind = EHKFlowRequestKind::NullifyRespond; Yes0.bAccept = true; Yes0.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("席 0 第 1 层反无懈"), K.SubmitDecision(Yes0, Err));
	TestEqual(TEXT("2层无懈后原锦囊生效"), K.FindPlayer(1)->CurrentHp, 3);
	return true;
}

// 10.08：免疫、鲁莽改写、红颜决斗 — 跳过不允许的反制和重复接管
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_08_Test, "HeroKill.S28C10.08.ImmuneRewriteAndUnnullifiableDuel", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_08_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(1008ULL, 3, 1, Deck);
	FHKSeatCombatProfile P0; P0.bHasUnnullifiableDuel = true;
	Cfg.SeatProfiles.Add(0, P0);
	Cfg.SeatProfiles.FindOrAdd(1).TrickRewriteTargetSeat = 2;
	FHKSourceRegistrationSpec DuelAuth;
	DuelAuth.OwnerSeat = 0; DuelAuth.SkillId = TEXT("S28C10_DUEL"); DuelAuth.HandlerId = TEXT("AUTH_DUEL");
	DuelAuth.Category = EHKSourceCategory::Innate; DuelAuth.Channel = EHKSourceChannel::Active;
	DuelAuth.bAllowZeroBacking = true; DuelAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; DuelAuth.AllowedAuthRoles = { EHKCardRole::Trick };
	Cfg.AuthSources.Add(DuelAuth);
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("3席开局"), K.TryStart(Cfg, Err));

	// 红颜不可无懈决斗 + 鲁莽改写（原目标 1 按规则能力改写至 2）
	FHKTrickActionInput In;
	In.ActorSeat = 0; In.Kind = EHKTrickKind::Duel; In.EffectiveCardId = TEXT("CARD_DUEL"); In.TargetSeats = { 1 }; In.SourceKey = TEXT("S28C10_DUEL");
	for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.bActive && Inst.Spec.SkillId == TEXT("S28C10_DUEL")) { In.SourceInstanceId = Inst.SourceInstanceId; In.SourceGeneration = Inst.SourceGeneration; break; } }
	In.bCanBeNullified = false;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起红颜改写决斗"), K.TryBeginTrick(In, Ev, Err));
	// 跳过无懈，直接进入席 2 出杀请求
	TestEqual(TEXT("跳过无懈直入决斗出杀"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DuelResponseSlash);
	TestEqual(TEXT("N08 次数"), K.CountFactsByMoment(EHKAtomicMoment::N08), 1);
	TestEqual(TEXT("改写后由席 2 应答"), K.GetOpenRequest().ResponderSeat, 2);
	TestEqual(TEXT("改写恰好一次"), K.CountFactsByMoment(EHKAtomicMoment::N15), 1);
	TestEqual(TEXT("目标开始一次"), K.CountFactsByMoment(EHKAtomicMoment::C10), 1);
	TestEqual(TEXT("决斗未结束"), K.CountFactsByMoment(EHKAtomicMoment::N09), 0);
	return true;
}

// 10.09：决斗双杀交一与借刀内杀等待 — 不足方失败，借刀不提前收武器或清底牌
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_09_Test, "HeroKill.S28C10.09.DuelDoubleSlashShortfallAndCollateralEmbedWait", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_09_Test::RunTest(const FString& Parameters)
{
	// 分支 A：决斗双杀交一 -> 不足方受伤
	{
		TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(10091ULL, 2, 1, Deck);
		FHKSourceRegistrationSpec DuelAuth;
		DuelAuth.OwnerSeat = 0; DuelAuth.SkillId = TEXT("S28C10_DUEL"); DuelAuth.HandlerId = TEXT("AUTH_DUEL");
		DuelAuth.Category = EHKSourceCategory::Innate; DuelAuth.Channel = EHKSourceChannel::Active;
		DuelAuth.bAllowZeroBacking = true; DuelAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::TrickUse }; DuelAuth.AllowedAuthRoles = { EHKCardRole::Trick };
		DuelAuth.AllowedEffectiveCardIds = { TEXT("CARD_DUEL") };
		Cfg.AuthSources.Add(DuelAuth);

		// 玩家路径反例：无双响应与不可无懈能力时，伪造 Amount=2 或 bCanBeNullified=false 均拒绝
		{
			FHKBattleFlowKernel KBad; FString BadErr;
			TestTrue(TEXT("反例开局"), KBad.TryStart(Cfg, BadErr));
			uint64 BadEv = 0ULL;
			FHKTrickActionInput BadAmt; BadAmt.ActorSeat = 0; BadAmt.Kind = EHKTrickKind::Duel; BadAmt.EffectiveCardId = TEXT("CARD_DUEL"); BadAmt.TargetSeats = { 1 }; BadAmt.Amount = 2; BadAmt.SourceKey = TEXT("S28C10_DUEL");
			TestFalse(TEXT("反例：伪造决斗 Amount=2 拒绝"), KBad.TryBeginTrick(BadAmt, BadEv, BadErr));
			FHKTrickActionInput BadNull; BadNull.ActorSeat = 0; BadNull.Kind = EHKTrickKind::Duel; BadNull.EffectiveCardId = TEXT("CARD_DUEL"); BadNull.TargetSeats = { 1 }; BadNull.Amount = 1; BadNull.bCanBeNullified = false; BadNull.SourceKey = TEXT("S28C10_DUEL");
			TestFalse(TEXT("反例：无能力禁止无懈拒绝"), KBad.TryBeginTrick(BadNull, BadEv, BadErr));
		}

		// 正向：由规则能力控制决斗双响应与不可无懈
		FHKSeatCombatProfile P0; P0.bHasDuelDoubleSlash = true; P0.bHasUnnullifiableDuel = true;
		Cfg.SeatProfiles.Add(0, P0);
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局A"), K.TryStart(Cfg, Err));
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Duel; In.EffectiveCardId = TEXT("CARD_DUEL"); In.TargetSeats = { 1 }; In.Amount = 1; In.SourceKey = TEXT("S28C10_DUEL");
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.bActive && Inst.Spec.SkillId == TEXT("S28C10_DUEL")) { In.SourceInstanceId = Inst.SourceInstanceId; In.SourceGeneration = Inst.SourceGeneration; break; } }
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起双杀决斗"), K.TryBeginTrick(In, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		FHKFlowDecisionSubmission S1; S1.BattleId = 10091ULL; S1.RequestSeq = K.GetOpenRequest().RequestSeq; S1.ResponderSeat = 1; S1.Kind = EHKFlowRequestKind::DuelResponseSlash; S1.bAccept = true; S1.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席 1 交第一杀后仍需第二杀"), K.SubmitDecision(S1, Err));
		TestEqual(TEXT("仍由席 1 应答第二杀"), K.GetOpenRequest().ResponderSeat, 1);
		FHKFlowDecisionSubmission Fail; Fail.BattleId = 10091ULL; Fail.RequestSeq = K.GetOpenRequest().RequestSeq; Fail.ResponderSeat = 1; Fail.Kind = EHKFlowRequestKind::DuelResponseSlash; Fail.bAccept = false;
		TestTrue(TEXT("不足方放弃受伤"), K.SubmitDecision(Fail, Err));
		TestEqual(TEXT("席 1 掉 1 血"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("两次应答机会"), K.CountFactsByMoment(EHKAtomicMoment::C04), 2);
		TestEqual(TEXT("一次放弃"), K.CountFactsByMoment(EHKAtomicMoment::C14), 1);
		TestEqual(TEXT("决斗失败一次"), K.CountFactsByMoment(EHKAtomicMoment::N09), 1);
		TestEqual(TEXT("不可无懈无询问"), K.CountFactsByMoment(EHKAtomicMoment::N02), 0);
	}
	// 分支 B：借刀内杀等待期间不提前收武器或清借刀底牌（须提供合法杀牌且在真实攻击范围内）
	{
		TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
			{ TEXT("CARD_COLLATERAL"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_WEAPON"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }
		};
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("3席开局B"), K.TryStart(HeroKillS28C10Tests::MakeConfig(10092ULL, 3, 2, Deck), Err));
		const int32 CollCard = K.GetZones().GetHandCards(0)[0];
		const int32 WepCard = K.GetZones().GetHandCards(1)[0];
		const int32 S1Slash = K.GetZones().GetHandCards(1)[1];
		TestTrue(TEXT("席 1 装备武器"), K.TestOnly_MoveCardDirect(WepCard, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));

		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Collateral; In.BackingCardIds = { CollCard }; In.TargetSeats = { 1 }; In.CollateralVictimSeat = 2; In.bCanBeNullified = false;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起借刀"), K.TryBeginTrick(In, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		FHKFlowDecisionSubmission DoStrike; DoStrike.BattleId = 10092ULL; DoStrike.RequestSeq = K.GetOpenRequest().RequestSeq; DoStrike.ResponderSeat = 1; DoStrike.Kind = EHKFlowRequestKind::CollateralStrikeOrYield; DoStrike.bAccept = true; DoStrike.ChosenEntityCardId = S1Slash;
		TestTrue(TEXT("席 1 交实体杀挂起于席 2 闪"), K.SubmitDecision(DoStrike, Err));
		TestEqual(TEXT("挂起于席 2 出闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("N10 次数"), K.CountFactsByMoment(EHKAtomicMoment::N10), 1);
		TestEqual(TEXT("内杀等待期间借刀底牌仍在结算区"), K.GetZones().FindEntityCard(CollCard)->Location.Zone, EHeroKillCardZone::Settlement);
		TestEqual(TEXT("内杀等待期间武器仍在席 1 装备区"), K.GetZones().FindEntityCard(WepCard)->Location.Zone, EHeroKillCardZone::Equipment);
		TestEqual(TEXT("等待期间没有借刀结果"), K.CountFactsByMoment(EHKAtomicMoment::N11), 0);
		TestTrue(TEXT("放弃防御结清"), HKLoadoutParity::DeclineAll(K, Err));
		TestEqual(TEXT("借刀完成一次"), K.CountFactsByMoment(EHKAtomicMoment::N11), 1);
		TestEqual(TEXT("内杀未夺武器"), K.GetZones().FindEntityCard(WepCard)->Location.Zone, EHeroKillCardZone::Equipment);
		TestTrue(TEXT("借刀底牌收尾"), K.GetZones().GetDiscardPile().Contains(CollCard) && K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 10.10：五谷优先、蝶魂与剩牌 — 威强先行，亮牌未选不报获得，剩余只清一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_10_Test, "HeroKill.S28C10.10.HarvestPriorityPoolAndSingleRemainderCleanup", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_10_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_POOL_1"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_POOL_2"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_POOL_3"), EHeroKillCardSuit::Heart }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(1010ULL, 2, 1, Deck);
	Cfg.SeatProfiles.FindOrAdd(1).bHasHarvestPriority = true;
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("2席开局"), K.TryStart(Cfg, Err));
	const int32 HCard = K.GetZones().GetHandCards(0)[0];
	FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest; In.BackingCardIds = { HCard }; In.TargetSeats = { 0, 1 }; In.bCanBeNullified = false;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起五谷"), K.TryBeginTrick(In, Ev, Err));
	HKFlowTestHelpers::DrainUniformNullifyDeclines(K);

	// 威强席 1 优先选牌，且开局亮牌未报 M11_CardsAcquired
	TestEqual(TEXT("亮牌池有 2 张"), K.GetActiveHarvestPool().Num(), 2);
	TestEqual(TEXT("亮牌未选前零 M11 获得事实"), K.CountFactsByMoment(EHKAtomicMoment::M11), 0);
	TestEqual(TEXT("威强席 1 先选"), K.GetOpenRequest().ResponderSeat, 1);

	const int32 Pick1 = K.GetActiveHarvestPool()[0];
	FHKFlowDecisionSubmission P1; P1.BattleId = 1010ULL; P1.RequestSeq = K.GetOpenRequest().RequestSeq; P1.ResponderSeat = 1; P1.Kind = EHKFlowRequestKind::HarvestPickCard; P1.bAccept = true; P1.ChosenEntityCardId = Pick1;
	TestTrue(TEXT("席 1 选牌"), K.SubmitDecision(P1, Err));
	HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
	const int32 Pick2 = K.GetActiveHarvestPool()[0];
	FHKFlowDecisionSubmission P2; P2.BattleId = 1010ULL; P2.RequestSeq = K.GetOpenRequest().RequestSeq; P2.ResponderSeat = 0; P2.Kind = EHKFlowRequestKind::HarvestPickCard; P2.bAccept = true; P2.ChosenEntityCardId = Pick2;
	TestTrue(TEXT("席 0 选牌"), K.SubmitDecision(P2, Err));
	TestEqual(TEXT("N12 次数"), K.CountFactsByMoment(EHKAtomicMoment::N12), 1);
	TestEqual(TEXT("N14 次数"), K.CountFactsByMoment(EHKAtomicMoment::N14), 1);
	TestEqual(TEXT("N13 次数"), K.CountFactsByMoment(EHKAtomicMoment::N13), 2);
	TestEqual(TEXT("五谷结束公开池清空"), K.GetActiveHarvestPool().Num(), 0);
	TestTrue(TEXT("牌区守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

// 10.11：暗拼平局和攻心致死 — 平局未赢，盲牌不早泄，目标死后暂存退回/清理
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_11_Test, "HeroKill.S28C10.11.PindianTieNoWinnerAndGongxinLethalCleanup", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_11_Test::RunTest(const FString& Parameters)
{
	// 分支 A：暗拼平局未赢，首人封存期间非应答席不可见盲牌
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(10111ULL, 2, 1, {
			{ TEXT("CARD_A"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_B"), EHeroKillCardSuit::Heart }
		});
		// 两张牌点数均设为 7 -> 平局
		FHeroKillCardRank::TryCreatePhysical(7, Cfg.Deck.Entries[0].Rank);
		FHeroKillCardRank::TryCreatePhysical(7, Cfg.Deck.Entries[1].Rank);
		FHKSourceRegistrationSpec PindianAuth;
		PindianAuth.OwnerSeat = 0; PindianAuth.SkillId = TEXT("SK_PINDIAN_1011"); PindianAuth.HandlerId = TEXT("AUTH_PINDIAN");
		PindianAuth.Category = EHKSourceCategory::Innate; PindianAuth.Channel = EHKSourceChannel::Active;
		PindianAuth.bAllowZeroBacking = true; PindianAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialPindian };
		PindianAuth.bSingleUseOpportunity = true;
		Cfg.AuthSources.Add(PindianAuth);
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局A"), K.TryStart(Cfg, Err));
		FHKSpecialInteractionInput PIn; PIn.Kind = EHKSpecialInteractionKind::Pindian; PIn.ActorSeat = 0; PIn.TargetSeat = 1; PIn.SourceKey = TEXT("SK_PINDIAN_1011");
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.bActive && Inst.Spec.SkillId == TEXT("SK_PINDIAN_1011")) { PIn.SourceInstanceId = Inst.SourceInstanceId; PIn.SourceGeneration = Inst.SourceGeneration; break; } }
		uint64 Ev = 0ULL;
		TestTrue(TEXT("开暗拼"), K.TryBeginSpecialInteraction(PIn, Ev, Err));
		// 席 1 观察者视图看不到席 0 请求详情，且揭示前拼点公开牌为空
		const FHKObserverView View1 = K.BuildObserverView(1);
		TestFalse(TEXT("非应答席不泄露请求详情"), View1.VisibleRequest.bOpen);
		TestEqual(TEXT("揭示前拼点公开牌为空"), View1.RevealedPindianCardIds.Num(), 0);

		const int32 Card0 = K.GetZones().GetHandCards(0)[0];
		const int32 Card1 = K.GetZones().GetHandCards(1)[0];
		FHKFlowDecisionSubmission S0; S0.BattleId = 10111ULL; S0.RequestSeq = K.GetOpenRequest().RequestSeq; S0.ResponderSeat = 0; S0.Kind = EHKFlowRequestKind::PindianSubmitCard; S0.bAccept = true; S0.ChosenEntityCardId = Card0;
		TestTrue(TEXT("席 0 封存"), K.SubmitDecision(S0, Err));
		TestEqual(TEXT("仅一方封存时拼点公开牌仍为空"), K.BuildObserverView(1).RevealedPindianCardIds.Num(), 0);
		FHKFlowDecisionSubmission S1; S1.BattleId = 10111ULL; S1.RequestSeq = K.GetOpenRequest().RequestSeq; S1.ResponderSeat = 1; S1.Kind = EHKFlowRequestKind::PindianSubmitCard; S1.bAccept = true; S1.ChosenEntityCardId = Card1;
		TestTrue(TEXT("席 1 封存并同时揭示"), K.SubmitDecision(S1, Err));
		TestEqual(TEXT("平局未赢"), K.GetLastPindianWinnerSeat(), INDEX_NONE);
		const FHKObserverView View0After = K.BuildObserverView(0);
		const FHKObserverView View1After = K.BuildObserverView(1);
		TestEqual(TEXT("揭示后席 0 见两张公开拼点牌"), View0After.RevealedPindianCardIds, TArray<int32>({ Card0, Card1 }));
		TestEqual(TEXT("揭示后席 1 见两张公开拼点牌"), View1After.RevealedPindianCardIds, TArray<int32>({ Card0, Card1 }));
	}
	// 分支 B：攻心（32D 批准语义）— 目标先猜锁 S14，盲抽发动者手牌暂存揭示 S15，猜错致死非终局退回发动者手牌
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(10112ULL, 3, 1, {
			{ TEXT("CARD_A"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_B"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_C"), EHeroKillCardSuit::Club }
		});
		Cfg.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
		FHKSourceRegistrationSpec GxAuth;
		GxAuth.OwnerSeat = 0; GxAuth.SkillId = TEXT("SK_GONGXIN_1011"); GxAuth.HandlerId = TEXT("AUTH_GONGXIN");
		GxAuth.Category = EHKSourceCategory::Innate; GxAuth.Channel = EHKSourceChannel::Active;
		GxAuth.bAllowZeroBacking = true; GxAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialGongxin };
		GxAuth.bSingleUseOpportunity = true;
		Cfg.AuthSources.Add(GxAuth);
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("3席开局B"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("席 1 设 1 血"), K.TestOnly_SetSeatHp(1, 1, Err));
		const int32 ActorCard = K.GetZones().GetHandCards(0)[0];
		FHKSpecialInteractionInput GIn; GIn.Kind = EHKSpecialInteractionKind::Gongxin; GIn.ActorSeat = 0; GIn.TargetSeat = 1; GIn.SourceKey = TEXT("SK_GONGXIN_1011");
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.bActive && Inst.Spec.SkillId == TEXT("SK_GONGXIN_1011")) { GIn.SourceInstanceId = Inst.SourceInstanceId; GIn.SourceGeneration = Inst.SourceGeneration; break; } }
		uint64 Ev = 0ULL;
		TestTrue(TEXT("开攻心"), K.TryBeginSpecialInteraction(GIn, Ev, Err));
		TestEqual(TEXT("猜测席必须为目标席 1"), K.GetOpenRequest().ResponderSeat, 1);
		TestEqual(TEXT("猜前发动者手牌尚未移入结算区"), K.GetZones().FindEntityCard(ActorCard)->Location.Zone, EHeroKillCardZone::Hand);
		TestEqual(TEXT("揭示前攻心公开牌为空"), K.BuildObserverView(1).RevealedGongxinCardId, FHeroKillEntityCard::InvalidEntityCardId);

		// 发动者手牌为黑桃，目标猜红桃（猜错）→ 受到 1 点独立技能伤进入濒死，求药失败非终局死亡，暂存牌退回发动者手牌。
		FHKFlowDecisionSubmission Guess; Guess.BattleId = 10112ULL; Guess.RequestSeq = K.GetOpenRequest().RequestSeq; Guess.ResponderSeat = 1; Guess.Kind = EHKFlowRequestKind::GongxinGuessSuit; Guess.bAccept = true; Guess.ChosenSuit = EHeroKillCardSuit::Heart;
		TestTrue(TEXT("目标猜错致濒死"), K.SubmitDecision(Guess, Err));
		TestEqual(TEXT("濒死期间暂存结算区"), K.GetZones().FindEntityCard(ActorCard)->Location.Zone, EHeroKillCardZone::Settlement);
		TestEqual(TEXT("揭示后全席可见攻心牌"), K.BuildObserverView(2).RevealedGongxinCardId, ActorCard);
		while (K.HasOpenRequest())
		{
			FHKFlowDecisionSubmission No; No.BattleId = 10112ULL; No.RequestSeq = K.GetOpenRequest().RequestSeq; No.ResponderSeat = K.GetOpenRequest().ResponderSeat; No.Kind = K.GetOpenFlowRequestKind(); No.bAccept = false;
			TestTrue(TEXT("放弃求药"), K.SubmitDecision(No, Err));
		}
		TestEqual(TEXT("发布唯一 S14"), K.CountFactsByMoment(EHKAtomicMoment::S14), 1);
		TestEqual(TEXT("发布唯一 S15"), K.CountFactsByMoment(EHKAtomicMoment::S15), 1);
		TestFalse(TEXT("目标已死"), K.FindPlayer(1)->bAlive);
		TestEqual(TEXT("非终局死亡暂存牌退回发动者手牌"), K.GetZones().FindEntityCard(ActorCard)->Location, FHeroKillCardLocation::MakeHand(0));
		TestTrue(TEXT("牌区守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 10.12：直接分配两人（009-R2-N1 批准语义）— 摸入私密暂存区开 S16/DirectAssignSelect，非法拒绝保留原序号，合法直入目标手牌发 S17
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C10_12_Test, "HeroKill.S28C10.12.DirectAssignTwoSeatsNoRelayAndNoEmptyHand", HeroKillS28C10Tests::Flags)
bool FHeroKillS28C10_12_Test::RunTest(const FString& Parameters)
{
	TArray<TPair<FString, EHeroKillCardSuit>> Deck = {
		{ TEXT("CARD_1"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_2"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_3"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_4"), EHeroKillCardSuit::Diamond }
	};
	FHKBattleFlowStartConfig Cfg = HeroKillS28C10Tests::MakeConfig(1012ULL, 3, 0, Deck);
	FHKSourceRegistrationSpec AssignAuth;
	AssignAuth.OwnerSeat = 0; AssignAuth.SkillId = TEXT("SK_ASSIGN_1012"); AssignAuth.HandlerId = TEXT("AUTH_ASSIGN");
	AssignAuth.Category = EHKSourceCategory::Innate; AssignAuth.Channel = EHKSourceChannel::Active;
	AssignAuth.bAllowZeroBacking = true; AssignAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialDirectAssign };
	AssignAuth.bSingleUseOpportunity = true;
	AssignAuth.MaxAssignDrawCount = 2;
	Cfg.AuthSources.Add(AssignAuth);
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("3席开局（起手0张）"), K.TryStart(Cfg, Err));

	FHKSpecialInteractionInput In; In.Kind = EHKSpecialInteractionKind::DirectAssignDraw; In.ActorSeat = 0; In.DrawCount = 2; In.SourceKey = TEXT("SK_ASSIGN_1012");
	for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.bActive && Inst.Spec.SkillId == TEXT("SK_ASSIGN_1012")) { In.SourceInstanceId = Inst.SourceInstanceId; In.SourceGeneration = Inst.SourceGeneration; break; } }
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起直接分配"), K.TryBeginSpecialInteraction(In, Ev, Err));
	TestTrue(TEXT("挂起 DirectAssignSelect"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DirectAssignSelect);
	TestEqual(TEXT("发布唯一 S16"), K.CountFactsByMoment(EHKAtomicMoment::S16), 1);
	TestEqual(TEXT("分配前 S17 为 0"), K.CountFactsByMoment(EHKAtomicMoment::S17), 0);
	const uint64 OrigSeq = K.GetOpenRequest().RequestSeq;

	// 非法目标 [1, 7] 零副作用拒绝并保留原 RequestSeq
	FHKFlowDecisionSubmission BadSub; BadSub.BattleId = 1012ULL; BadSub.RequestSeq = OrigSeq; BadSub.ResponderSeat = 0; BadSub.Kind = EHKFlowRequestKind::DirectAssignSelect; BadSub.bAccept = true; BadSub.ChosenTargetSeats = { 1, 7 };
	TestFalse(TEXT("非法目标 [1,7] 拒绝"), K.SubmitDecision(BadSub, Err));
	TestEqual(TEXT("拒绝后保留原 RequestSeq"), K.GetOpenRequest().RequestSeq, OrigSeq);

	// 同序号重试合法 [1, 2]
	FHKFlowDecisionSubmission GoodSub = BadSub; GoodSub.ChosenTargetSeats = { 1, 2 };
	TestTrue(TEXT("同序号合法提交 [1,2]"), K.SubmitDecision(GoodSub, Err));
	TestFalse(TEXT("分配后无挂起"), K.HasOpenRequest());
	TestEqual(TEXT("每批发布唯一 S17"), K.CountFactsByMoment(EHKAtomicMoment::S17), 1);
	TestEqual(TEXT("发动者席 0 零中转手牌"), K.GetZones().GetHandCards(0).Num(), 0);
	TestEqual(TEXT("席 1 实得 1 张"), K.GetZones().GetHandCards(1).Num(), 1);
	TestEqual(TEXT("席 2 实得 1 张"), K.GetZones().GetHandCards(2).Num(), 1);
	TestEqual(TEXT("不产生发动者中途空手 M07"), K.CountFactsByMoment(EHKAtomicMoment::M07), 0);
	TestTrue(TEXT("牌区守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif
