// 版权与工程归属：HeroKill
// 职责：固化第 5 轮新增三项独立反例（DiscardSelf/BindPhase/PayOpen），并补齐阶段同根紧预算、移牌预留单消费与判定子树续点、A02/A07/H12/H15/死亡专属真实监听挂起回归。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，零修改 HeroKillBattle.h 与既有 174 项旧测试。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM4ReviewR5Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, const TArray<FString>& Cards, int32 Seats = 2, int32 Opening = 2, bool bStartPlay = true, int32 MaxBudget = 256)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.bStartInPlayPhase = bStartPlay;
		Cfg.MaxRootBudget = MaxBudget;
		Cfg.Deck.DeckId = TEXT("DECK_M4_R5_COUNTEREXAMPLE");
		Cfg.Deck.Name = TEXT("M4 第5轮独立反例与契约回归牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FString& CardId : Cards)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = CardId;
			Entry.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
			Entry.Count = 1;
			Cfg.Deck.Entries.Add(Entry);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 Seat = 0; Seat < Seats; ++Seat)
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

	static FHKFlowListenerSpec MakeSuspendListener(int32 OwnerSeat, const FString& SkillId, EHKAtomicMoment Moment,
		EHKSubscriptionRelation Rel = EHKSubscriptionRelation::AnySeat)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = OwnerSeat;
		Spec.Registration.SkillId = SkillId;
		Spec.Registration.HandlerId = SkillId + TEXT("_H");
		Spec.Registration.SubscriptionRelation = Rel;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.bMandatory = false;
		Spec.Registration.ListenMoment = Moment;
		Spec.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		Spec.bAskConfirm = true;
		Spec.Tag = SkillId;
		return Spec;
	}

	static bool ConfirmOpenWindow(FHKBattleFlowKernel& Kernel, uint64 BattleId, FString& OutError)
	{
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = BattleId;
		Sub.RequestSeq = Kernel.GetOpenRequest().RequestSeq;
		Sub.ResponderSeat = Kernel.GetOpenRequest().ResponderSeat;
		Sub.Kind = Kernel.GetOpenFlowRequestKind();
		Sub.bAccept = true;
		return Kernel.SubmitDecision(Sub, OutError);
	}
}

// 1. 固化第 5 轮独立反例 DiscardSelf + 探囊自指拒绝 + 普通锦囊不可自报关闭无懈
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR5DiscardSelfTest, "HeroKill.M4.ReviewR5.DiscardSelf", HeroKillM4ReviewR5Tests::Flags)
bool FHeroKillM4ReviewR5DiscardSelfTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel Kernel;
	FString Error;
	TestTrue(TEXT("DiscardSelf 开局"), Kernel.TryStart(HeroKillM4ReviewR5Tests::MakeConfig(99303ULL,
		{ TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER_2"), TEXT("CARD_DODGE") }), Error));
	const int32 BackingId = Kernel.GetZones().GetHandCards(0)[0];
	const int32 HandBefore = Kernel.GetZones().GetHandCards(0).Num();

	FHKTrickActionInput Input;
	Input.ActorSeat = 0;
	Input.Kind = EHKTrickKind::NormalDiscardOrSteal;
	Input.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
	Input.BackingCardIds = { BackingId };
	Input.TargetSeats = { 0 };
	Input.Amount = 1;
	Input.bCanBeNullified = false;
	uint64 EventId = 0ULL;
	TestFalse(TEXT("釜底抽薪指定自身必须拒绝"), Kernel.TryBeginTrick(Input, EventId, Error));
	TestEqual(TEXT("拒绝后行动席手牌数不变"), Kernel.GetZones().GetHandCards(0).Num(), HandBefore);
	TestTrue(TEXT("拒绝后底牌仍在手"), Kernel.GetZones().GetHandCards(0).Contains(BackingId));
	TestEqual(TEXT("拒绝后无残留帧"), Kernel.GetFrameStackDepth(), 0);
	TestEqual(TEXT("拒绝后零事实产出"), Kernel.GetPublishedFacts().Num(), 0);

	// 附加核验：普通锦囊即使调用方自报 bCanBeNullified=false，对方持无懈仍须正常进入无懈窗口
	FHKBattleFlowKernel KNull;
	TestTrue(TEXT("普通锦囊无懈资格派生局开局"), KNull.TryStart(HeroKillM4ReviewR5Tests::MakeConfig(99304ULL,
		{ TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_DEMO_NULLIFY"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }), Error));
	FHKTrickActionInput InNull;
	InNull.ActorSeat = 0;
	InNull.Kind = EHKTrickKind::NormalDiscardOrSteal;
	InNull.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
	InNull.BackingCardIds = { KNull.GetZones().GetHandCards(0)[0] };
	InNull.TargetSeats = { 1 };
	InNull.Amount = 1;
	InNull.bCanBeNullified = false; // 未获禁无懈授权，应由牌定义强制允许无懈
	TestTrue(TEXT("合法目标釜底抽薪受理"), KNull.TryBeginTrick(InNull, EventId, Error));
	TestEqual(TEXT("对方持无懈时必须先开无懈窗"), KNull.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
	return true;
}

// 2. 固化第 5 轮独立反例 BindPhase + 非出牌阶段与出牌阶段正负对照
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR5BindPhaseTest, "HeroKill.M4.ReviewR5.BindPhase", HeroKillM4ReviewR5Tests::Flags)
bool FHeroKillM4ReviewR5BindPhaseTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Config = HeroKillM4ReviewR5Tests::MakeConfig(99302ULL,
		{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER_2"), TEXT("CARD_DODGE") }, 2, 2, false);
	Config.BaseDrawPerTurn = 0;
	FHKSeatCombatProfile Profile;
	Profile.bHasMenShenTakeover = true;
	Config.SeatProfiles.Add(0, Profile);

	FHKBattleFlowKernel Kernel;
	FString Error;
	TestTrue(TEXT("BindPhase 开局（非出牌阶段）"), Kernel.TryStart(Config, Error));
	TestFalse(TEXT("非出牌阶段非行动席绑定门神必须拒绝"), Kernel.TryBindMenShenProtection(0, 1, 1, Error));
	TestFalse(TEXT("非出牌阶段即便由回合归属席绑定也必须拒绝"), Kernel.TryBindMenShenProtection(0, 1, 0, Error));

	// 推进至出牌阶段：非行动席仍拒绝，行动席合法绑定通过
	TestTrue(TEXT("Start->Judgment"), Kernel.TryAdvancePhase(Error));
	TestTrue(TEXT("Judgment->Draw"), Kernel.TryAdvancePhase(Error));
	TestTrue(TEXT("Draw->Play"), Kernel.TryAdvancePhase(Error));
	TestFalse(TEXT("出牌阶段非行动席绑定仍拒绝"), Kernel.TryBindMenShenProtection(0, 1, 1, Error));
	TestTrue(TEXT("出牌阶段当前行动席合法绑定通过"), Kernel.TryBindMenShenProtection(0, 1, 0, Error));
	return true;
}

// 3. 固化第 5 轮独立反例 PayOpen + 开放请求期间回复入口一致拒绝
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR5PayOpenTest, "HeroKill.M4.ReviewR5.PayOpen", HeroKillM4ReviewR5Tests::Flags)
bool FHeroKillM4ReviewR5PayOpenTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel Kernel;
	FString Error;
	TestTrue(TEXT("PayOpen 开局"), Kernel.TryStart(HeroKillM4ReviewR5Tests::MakeConfig(99301ULL,
		{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER_2"), TEXT("CARD_DODGE") }), Error));
	FHKStrikeActionInput StrikeIn;
	StrikeIn.AttackerSeat = 0;
	StrikeIn.BackingCardIds = { Kernel.GetZones().GetHandCards(0)[0] };
	StrikeIn.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("席 0 实体杀席 1 打开闪响应"), Kernel.TryBeginStrike(StrikeIn, Ev, Error));
	TestEqual(TEXT("当前请求为出闪"), Kernel.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
	const uint64 OrigSeq = Kernel.GetOpenRequest().RequestSeq;

	TestFalse(TEXT("开放请求期间外部 TryPayHp 必须拒绝"), Kernel.TryPayHp(0, 1, TEXT("ExternalPay"), Error));
	TestEqual(TEXT("拒绝后发起席体力仍为 4"), Kernel.FindPlayer(0)->CurrentHp, 4);
	TestTrue(TEXT("拒绝后原出闪请求与序号保持不变"), Kernel.HasOpenRequest() && Kernel.GetOpenRequest().RequestSeq == OrigSeq);

	TestTrue(TEXT("预置席 0 为 3 血测试开放请求期间外部回复拒绝"), Kernel.TestOnly_SetSeatHp(0, 3, Error));
	int32 ActualRec = 0;
	TestFalse(TEXT("开放请求期间外部 TryRecoverHp 同样拒绝"), Kernel.TryRecoverHp(0, 1, TEXT("ExternalRecover"), ActualRec, Error));
	TestEqual(TEXT("拒绝后实际回复为 0"), ActualRec, 0);
	TestEqual(TEXT("拒绝后席 0 体力保持 3"), Kernel.FindPlayer(0)->CurrentHp, 3);
	TestTrue(TEXT("原出闪请求仍保持不变"), Kernel.HasOpenRequest() && Kernel.GetOpenRequest().RequestSeq == OrigSeq);
	return true;
}

// 4. M4-R1-01：阶段根真实监听挂起 -> 延时无懈/判定 -> 恢复的同根/父链与紧预算 +/-1 对照
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR5PhaseRootBudgetTest, "HeroKill.M4.ReviewR5.PhaseRootAndTightBudget", HeroKillM4ReviewR5Tests::Flags)
bool FHeroKillM4ReviewR5PhaseRootBudgetTest::RunTest(const FString& Parameters)
{
	auto RunPhaseDelayed = [&](int32 BudgetLimit, int32& OutUsedBudget, uint64& OutPhaseRootId, bool& bOutAllSameRoot, bool& bOutParentUnified, FHKFlowDiagnostic& OutDiag) -> bool
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR5Tests::MakeConfig(99310ULL,
			{ TEXT("CARD_DEMO_DELAY_SKIP"), TEXT("CARD_DEMO_NULLIFY"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"),
			  TEXT("CARD_JUDGE_HEART"), TEXT("CARD_JUDGE_SPADE") }, 2, 2, false, 256);
		Cfg.BaseDrawPerTurn = 0;
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(1, TEXT("SK_PHASE_T05"), EHKAtomicMoment::T05, EHKSubscriptionRelation::Actor));

		FHKBattleFlowKernel K;
		FString Err;
		if (!K.TryStart(Cfg, Err)) return false;
		// 席 0 走至 Play 放延时牌到席 1，再结束回合轮转到席 1 的 Start
		if (!K.TryAdvancePhase(Err) || !K.TryAdvancePhase(Err) || !K.TryAdvancePhase(Err)) return false;
		const int32 DelayCard = K.GetZones().GetHandCards(0)[0];
		if (!K.TryPlaceDelayedTrick(0, 1, DelayCard, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err)) return false;
		if (!K.TryEndPlay(0, Err) || !K.TryAdvancePhase(Err) || !K.TryAdvancePhase(Err)) return false;
		if (K.GetTurnOwnerSeat() != 1 || K.GetPhase() != EHeroKillTurnPhase::Start) return false;

		// 切入测试预算上限，驱动席 1 Start -> Judgment（触发 T05 挂起 -> T06/T03/T04 -> 自动延时无懈 -> 四步判定）
		K.TestOnly_SetMaxRootBudget(BudgetLimit, Err);
		const int32 FactsBefore = K.GetPublishedFacts().Num();
		if (!K.TryAdvancePhase(Err))
		{
			OutDiag = K.GetDiagnostic();
			return false;
		}
		if (K.GetOpenFlowRequestKind() != EHKFlowRequestKind::WindowSkillConfirm)
		{
			OutDiag = K.GetDiagnostic();
			return false;
		}
		if (!HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99310ULL, Err))
		{
			OutDiag = K.GetDiagnostic();
			return false;
		}
		// 延时无懈窗：席 1 放弃无懈，继续进入真实四步判定并完成
		while (K.HasOpenRequest())
		{
			FHKFlowDecisionSubmission Sub;
			Sub.BattleId = 99310ULL;
			Sub.RequestSeq = K.GetOpenRequest().RequestSeq;
			Sub.ResponderSeat = K.GetOpenRequest().ResponderSeat;
			Sub.Kind = K.GetOpenFlowRequestKind();
			Sub.bAccept = false;
			if (!K.SubmitDecision(Sub, Err))
			{
				OutDiag = K.GetDiagnostic();
				return false;
			}
		}
		OutUsedBudget = K.GetBudget().UsedCount;
		OutDiag = K.GetDiagnostic();
		OutPhaseRootId = 0ULL;
		bOutAllSameRoot = true;
		bOutParentUnified = true;
		bool bSawT05 = false, bSawJ04 = false, bSawJ07 = false;
		for (int32 i = FactsBefore; i < K.GetPublishedFacts().Num(); ++i)
		{
			const FHKAtomicFactRecord& F = K.GetPublishedFacts()[i];
			if (OutPhaseRootId == 0ULL) OutPhaseRootId = F.RootEventId;
			if (F.RootEventId != OutPhaseRootId) bOutAllSameRoot = false;
			if (F.Moment == EHKAtomicMoment::T05)
			{
				bSawT05 = true;
				if (F.ParentEventId != OutPhaseRootId) bOutParentUnified = false;
			}
			if (F.Moment == EHKAtomicMoment::T06 || F.Moment == EHKAtomicMoment::T03 || F.Moment == EHKAtomicMoment::T04)
			{
				if (F.ParentEventId != OutPhaseRootId) bOutParentUnified = false;
			}
			if (F.Moment == EHKAtomicMoment::J04) bSawJ04 = true;
			if (F.Moment == EHKAtomicMoment::J07) bSawJ07 = true;
		}
		return bSawT05 && bSawJ04 && bSawJ07 && K.GetBudget().ReservedCount == 0;
	};

	int32 ExactUsed = 0; uint64 RootId = 0ULL; bool bSameRoot = false, bParentUnified = false; FHKFlowDiagnostic DiagOk;
	TestTrue(TEXT("足量预算下 T05挂起->延时无懈->判定全链通过"), RunPhaseDelayed(32, ExactUsed, RootId, bSameRoot, bParentUnified, DiagOk));
	TestTrue(TEXT("整段阶段根与延时判定共享同一 RootEventId"), bSameRoot && RootId > 0ULL);
	TestTrue(TEXT("T05/T06/T03/T04 父链统一指向同一阶段虚拟根"), bParentUnified);
	TestTrue(TEXT("实际消耗预算 >= 3"), ExactUsed >= 3);

	// 紧预算精确值对照（ExactUsed 通过，ExactUsed - 1 封口且不重置根命令）
	int32 TightUsed = 0; uint64 TightRoot = 0ULL; bool bTightSame = false, bTightPar = false; FHKFlowDiagnostic DiagExact;
	TestTrue(TEXT("精确紧预算 ExactUsed 通过"), RunPhaseDelayed(ExactUsed, TightUsed, TightRoot, bTightSame, bTightPar, DiagExact));
	TestEqual(TEXT("精确紧预算消耗等于上限"), TightUsed, ExactUsed);

	int32 FailUsed = 0; uint64 FailRoot = 0ULL; bool bFailSame = false, bFailPar = false; FHKFlowDiagnostic DiagFail;
	TestFalse(TEXT("预算少 1（ExactUsed - 1）触发预算超限故障"), RunPhaseDelayed(ExactUsed - 1, FailUsed, FailRoot, bFailSame, bFailPar, DiagFail));
	TestTrue(TEXT("紧预算超限诊断有效且保留原阶段根命令"), DiagFail.bValid && DiagFail.RootCommand.StartsWith(TEXT("AdvancePhase")));
	return true;
}

// 5. M4-R1-04：CommitCardMove 预留单消费、翻牌 M02+J04 联合预留 +/-1、改判 M02+J06 联合预留 +/-1 与回收子树先结清
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR5JudgmentBudgetSubtreeTest, "HeroKill.M4.ReviewR5.JudgmentMoveBudgetAndSubtrees", HeroKillM4ReviewR5Tests::Flags)
bool FHeroKillM4ReviewR5JudgmentBudgetSubtreeTest::RunTest(const FString& Parameters)
{
	FString Err;
	// A：翻牌 M02 + J04 联合预留与 +/-1 对照（顺序：先 M02 移牌子窗 -> 再 J04 子窗，且预留只消费一次不泄漏）
	auto RunFlipJoint = [&](int32 BudgetLimit, bool bExpectOk)
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR5Tests::MakeConfig(99321ULL,
			{ TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_JUDGE_1"), TEXT("CARD_JUDGE_2") }, 2, 1, true, BudgetLimit);
		FHKFlowListenerSpec FlipM02 = HeroKillM4ReviewR5Tests::MakeSuspendListener(0, TEXT("SK_FLIP_M02"), EHKAtomicMoment::M02);
		FlipM02.Registration.LimitPerTurn = 1;
		Cfg.Listeners.Add(FlipM02);
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(0, TEXT("SK_FLIP_J04"), EHKAtomicMoment::J04));
		FHKBattleFlowKernel K;
		TestTrue(TEXT("翻牌联合预留开局"), K.TryStart(Cfg, Err));
		const int32 TopBefore = K.GetZones().GetDrawPile()[0];
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.ReasonTag = TEXT("FlipJoint"); JIn.RequiredColor = EHeroKillCardColor::Red;
		JIn.bAllowBeforeCancel = false; JIn.bAllowModify = false; JIn.bAllowTakeFinalCard = false;
		uint64 Ev = 0ULL;
		if (bExpectOk)
		{
			TestTrue(TEXT("预算刚好 3 时翻牌联合预留成功"), K.TryBeginJudgment(JIn, Ev, Err));
			TestEqual(TEXT("先挂起于翻牌 M02 移牌监听窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
			TestEqual(TEXT("M02 挂起时已用 2 格且仅保留 J04 的 1 格预留"), K.GetBudget().UsedCount, 2);
			TestEqual(TEXT("ReservedCount 精确为 1"), K.GetBudget().ReservedCount, 1);
			TestTrue(TEXT("确认 M02 后顺次进入 J04 监听窗"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99321ULL, Err));
			TestEqual(TEXT("当前挂起于 J04 监听窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
			TestEqual(TEXT("消费 J04 预留后已用 3 格"), K.GetBudget().UsedCount, 3);
			TestEqual(TEXT("ReservedCount 归零无泄漏"), K.GetBudget().ReservedCount, 0);
			TestTrue(TEXT("确认 J04 后判定正常完成"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99321ULL, Err));
			TestEqual(TEXT("完成后栈深为 0"), K.GetFrameStackDepth(), 0);
		}
		else
		{
			TestFalse(TEXT("预算少 1（2 < 3）在翻牌写前原子拦截"), K.TryBeginJudgment(JIn, Ev, Err));
			TestEqual(TEXT("原堆顶牌未离摸牌堆"), K.GetZones().GetDrawPile()[0], TopBefore);
			TestEqual(TEXT("摸牌堆张数保持 2"), K.GetZones().GetDrawPile().Num(), 2);
			TestEqual(TEXT("失败后 ReservedCount 为 0"), K.GetBudget().ReservedCount, 0);
		}
	};
	RunFlipJoint(3, true);
	RunFlipJoint(2, false);

	// B：改判 M02 + J06 联合预留与 +/-1 对照（顺序：先改判移牌 M02 子窗 -> 再 J06 监听窗，预算少 1 原子拒绝）
	auto RunModifyJoint = [&](int32 BudgetLimit, bool bExpectOk)
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR5Tests::MakeConfig(99322ULL,
			{ TEXT("CARD_OTHER_1"), TEXT("CARD_MOD_CARD"), TEXT("CARD_JUDGE_1"), TEXT("CARD_JUDGE_2") }, 2, 1, true, BudgetLimit);
		FHKSeatCombatProfile P1; P1.bHasJudgeModify = true;
		Cfg.SeatProfiles.Add(1, P1);
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(1, TEXT("SK_MOD_M02"), EHKAtomicMoment::M02, EHKSubscriptionRelation::Actor));
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(1, TEXT("SK_MOD_J06"), EHKAtomicMoment::J06));
		FHKBattleFlowKernel K;
		TestTrue(TEXT("改判联合预留开局"), K.TryStart(Cfg, Err));
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.ReasonTag = TEXT("ModJoint"); JIn.RequiredColor = EHeroKillCardColor::Red;
		JIn.bAllowBeforeCancel = false; JIn.bAllowModify = true; JIn.bAllowTakeFinalCard = false;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("进入改判询问窗"), K.TryBeginJudgment(JIn, Ev, Err));
		TestEqual(TEXT("挂起于改判窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeModifyCard);
		const int32 ModCard = K.GetZones().GetHandCards(1)[0];
		FHKFlowDecisionSubmission ModSub; ModSub.BattleId = 99322ULL; ModSub.RequestSeq = K.GetOpenRequest().RequestSeq; ModSub.ResponderSeat = 1; ModSub.Kind = EHKFlowRequestKind::JudgeModifyCard; ModSub.bAccept = true; ModSub.ChosenEntityCardId = ModCard;
		if (bExpectOk)
		{
			TestTrue(TEXT("预算刚好 3 时改判联合预留成功"), K.SubmitDecision(ModSub, Err));
			TestEqual(TEXT("先挂起于改判移牌 M02 窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
			TestEqual(TEXT("ReservedCount 仅剩 J06 的 1 格"), K.GetBudget().ReservedCount, 1);
			TestTrue(TEXT("确认改判 M02 后顺次进 J06 窗"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99322ULL, Err));
			TestEqual(TEXT("消费 J06 预留后 ReservedCount 归零"), K.GetBudget().ReservedCount, 0);
			TestTrue(TEXT("确认 J06 后判定完成"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99322ULL, Err));
			TestEqual(TEXT("改判后栈深为 0"), K.GetFrameStackDepth(), 0);
		}
		else
		{
			TestFalse(TEXT("预算少 1（2 < 3）改判原子拒绝"), K.SubmitDecision(ModSub, Err));
			TestTrue(TEXT("原子拒绝后改判手牌仍在席 1 手中"), K.GetZones().GetHandCards(1).Contains(ModCard));
			TestEqual(TEXT("失败后 ReservedCount 为 0"), K.GetBudget().ReservedCount, 0);
		}
	};
	RunModifyJoint(3, true);
	RunModifyJoint(2, false);

	// C：判定回收 D07 子窗先挂起结清，绝不在回收子窗未结时提前翻牌
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR5Tests::MakeConfig(99323ULL,
			{ TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_REC_1"), TEXT("CARD_REC_2") }, 2, 1, true, 16);
		FHKFlowListenerSpec RecM02 = HeroKillM4ReviewR5Tests::MakeSuspendListener(0, TEXT("SK_REC_M02"), EHKAtomicMoment::M02);
		RecM02.Registration.LimitPerTurn = 1;
		Cfg.Listeners.Add(RecM02);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("回收子树开局"), K.TryStart(Cfg, Err));
		// 把摸牌堆 2 张直接移至弃牌堆，触发判定回收
		const TArray<int32> DrawCards = K.GetZones().GetDrawPile();
		for (int32 CId : DrawCards)
		{
			TestTrue(TEXT("移牌至弃牌堆"), K.TestOnly_MoveCardDirect(CId, FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.ReasonTag = TEXT("RecyclePause"); JIn.RequiredColor = EHeroKillCardColor::Red;
		JIn.bAllowBeforeCancel = false; JIn.bAllowModify = false; JIn.bAllowTakeFinalCard = false;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("回收先挂起于 M02 移牌子窗"), K.TryBeginJudgment(JIn, Ev, Err));
		TestEqual(TEXT("挂起于回收 M02 确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("回收子窗未结前尚未翻牌入结算区"), K.GetZones().GetSettlementCardsByEvent(Ev).Num(), 0);
		TestTrue(TEXT("确认回收子窗后才继续翻牌并完成判定"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99323ULL, Err));
		TestEqual(TEXT("判定正常完成"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("回收后成功产出 1 条 J04"), K.CountFactsByMoment(EHKAtomicMoment::J04), 1);
	}
	return true;
}

// 6. M4-R1-07：A02/A07、H12/H15 与非终局死亡专属交接真实监听挂起先后观察回归
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR5RealSuspendTest, "HeroKill.M4.ReviewR5.RealListenerSuspensionA02A07H12H15Death", HeroKillM4ReviewR5Tests::Flags)
bool FHeroKillM4ReviewR5RealSuspendTest::RunTest(const FString& Parameters)
{
	FString Err;
	// A：A02（指定目标）与 A15（命中）真实监听挂起与顺次恢复
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR5Tests::MakeConfig(99331ULL,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") });
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(0, TEXT("SK_A02_SUSPEND"), EHKAtomicMoment::A02));
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(0, TEXT("SK_A07_SUSPEND"), EHKAtomicMoment::A07));
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(0, TEXT("SK_A15_SUSPEND"), EHKAtomicMoment::A15));
		FHKBattleFlowKernel K;
		TestTrue(TEXT("A02/A15 挂起局开局"), K.TryStart(Cfg, Err));
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀先挂起于 A02 监听窗"), K.TryBeginStrike(SIn, Ev, Err));
		TestEqual(TEXT("挂起于 A02 确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestTrue(TEXT("确认 A02 后进入攻击开始窗"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99331ULL, Err));
		TestEqual(TEXT("攻击开始先于出闪"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_A07_SUSPEND")));
		TestEqual(TEXT("未命中"), K.CountFactsByMoment(EHKAtomicMoment::A15), 0);
		TestTrue(TEXT("确认 A07 后进入出闪窗"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99331ULL, Err));
		TestEqual(TEXT("进入席 1 出闪窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		FHKFlowDecisionSubmission Pass; Pass.BattleId = 99331ULL; Pass.RequestSeq = K.GetOpenRequest().RequestSeq; Pass.ResponderSeat = 1; Pass.Kind = EHKFlowRequestKind::StrikeDodge; Pass.bAccept = false;
		TestTrue(TEXT("席 1 放弃闪后挂起于 A15 命中窗"), K.SubmitDecision(Pass, Err));
		TestEqual(TEXT("挂起于 A15 确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("A15 挂起期间尚未扣血"), K.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("确认 A15 后造成 1 点伤害并收尾"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99331ULL, Err));
		TestEqual(TEXT("席 1 体力减为 3"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
	}

	// B：H12（支付体力）与 H15（回复体力）独立根真实监听挂起与恢复
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR5Tests::MakeConfig(99332ULL,
			{ TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"), TEXT("CARD_OTHER_4") });
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(0, TEXT("SK_H12_SUSPEND"), EHKAtomicMoment::H12));
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(0, TEXT("SK_H15_SUSPEND"), EHKAtomicMoment::H15));
		FHKBattleFlowKernel K;
		TestTrue(TEXT("H12/H15 挂起局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("TryPayHp 打开独立根并挂起于 H12 窗"), K.TryPayHp(0, 1, TEXT("PaySuspend"), Err));
		TestEqual(TEXT("H12 挂起中"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("支付后体力 3"), K.FindPlayer(0)->CurrentHp, 3);
		TestTrue(TEXT("确认 H12 后全栈结清"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99332ULL, Err));
		TestEqual(TEXT("H12 结清后栈深 0"), K.GetFrameStackDepth(), 0);

		int32 ActualRec = 0;
		TestTrue(TEXT("TryRecoverHp 打开独立根并挂起于 H15 窗"), K.TryRecoverHp(0, 1, TEXT("RecSuspend"), ActualRec, Err));
		TestEqual(TEXT("实际回复 1 点"), ActualRec, 1);
		TestEqual(TEXT("H15 挂起中"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestTrue(TEXT("确认 H15 后全栈结清"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99332ULL, Err));
		TestEqual(TEXT("H15 结清后体力为 4 且栈深 0"), K.FindPlayer(0)->CurrentHp, 4);
		TestEqual(TEXT("栈深为 0"), K.GetFrameStackDepth(), 0);
	}

	// C：非终局死亡专属交接子树真实挂起，观察挂起期间死者剩余装备区尚未被清理，子树恢复后才清余区
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR5Tests::MakeConfig(99333ULL,
			{ TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"),
			  TEXT("CARD_OTHER_4"), TEXT("CARD_WEAPON"), TEXT("CARD_OTHER_5") }, 3, 2, true);
		Cfg.Listeners.Add(HeroKillM4ReviewR5Tests::MakeSuspendListener(0, TEXT("SK_DEATH_TRANSFER_M11"), EHKAtomicMoment::M11));
		FHKBattleFlowKernel K;
		TestTrue(TEXT("死亡专属子树挂起局开局"), K.TryStart(Cfg, Err));
		const int32 S1HandCard = K.GetZones().GetHandCards(1)[0];
		const int32 S1WeaponCard = K.GetZones().GetHandCards(1)[1];
		TestTrue(TEXT("席 1 装备武器留作余区观察"), K.TestOnly_MoveCardDirect(S1WeaponCard, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
		TestTrue(TEXT("配置席 1 死亡专属交接给席 0"), K.TestOnly_SetSeatSpecialDeathTransfer(1, 0, Err));
		TestTrue(TEXT("席 1 设为 1 血"), K.TestOnly_SetSeatHp(1, 1, Err));

		FHKDamageInput Dmg; Dmg.SourceSeat = 2; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("致死伤害进入求药"), K.TryBeginDamage(Dmg, Ev, Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
		{
			FHKFlowDecisionSubmission No; No.BattleId = 99333ULL; No.RequestSeq = K.GetOpenRequest().RequestSeq; No.ResponderSeat = K.GetOpenRequest().ResponderSeat; No.Kind = EHKFlowRequestKind::DyingRescue; No.bAccept = false;
			TestTrue(TEXT("放弃求药"), K.SubmitDecision(No, Err));
		}
		// 此时应挂起在死亡专属交接触发的 M11 监听窗：手牌已交接给席 0，但席 1 的装备绝不可提前清空！
		TestEqual(TEXT("挂起于死亡专属交接 M11 窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestTrue(TEXT("专属手牌已入席 0 手牌"), K.GetZones().GetHandCards(0).Contains(S1HandCard));
		TestEqual(TEXT("专属子树未结前死者装备区尚未提前清理"), K.GetZones().GetAllEquipmentCards(1).Num(), 1);
		TestTrue(TEXT("确认专属交接子窗后才清理死者剩余装备"), HeroKillM4ReviewR5Tests::ConfirmOpenWindow(K, 99333ULL, Err));
		TestEqual(TEXT("专属子树结清后死者装备区已清空"), K.GetZones().GetAllEquipmentCards(1).Num(), 0);
		TestEqual(TEXT("死者装备进入弃牌堆"), K.GetZones().FindEntityCard(S1WeaponCard)->Location.Zone, EHeroKillCardZone::DiscardPile);
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
	}
	return true;
}

#endif
