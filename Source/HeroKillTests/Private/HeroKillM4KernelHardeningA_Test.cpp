// 版权与工程归属：HeroKill
// 职责：覆盖 M1～M4 跨阶段内核加固 KA-R1-01（挂起外部入口拒绝）、KA-R1-02（栈/池跨扩容安全与故障不读空栈）、KA-R1-03（监听费用/双限额/子树抢占）与 KA-R1-04（专项依赖排序与成环拒绝）的自动化回归测试。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头自动化测试，零修改旧战斗代码与既有 174 项测试。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillKernelHardeningATests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(
		uint64 BattleId,
		const TArray<FString>& Cards,
		int32 SeatCount = 2,
		int32 Opening = 1,
		int32 MaxBudget = FHKBudgetState::DefaultMaxRootBudget,
		EHeroKillCardSuit Suit = EHeroKillCardSuit::Heart)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = BattleId;
		Cfg.BattleSeed = BattleId;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.BaseDrawPerTurn = 0;
		Cfg.bStartInPlayPhase = true;
		Cfg.MaxRootBudget = MaxBudget;
		Cfg.Deck.DeckId = TEXT("DECK_KERNEL_HARDENING_A");
		Cfg.Deck.Name = TEXT("内核加固测试牌表A");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FString& CardId : Cards)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = Suit;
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

	static FHKFlowDecisionSubmission MakeSub(const FHKBattleFlowKernel& K, bool bAccept)
	{
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = K.GetBattleId();
		Sub.RequestSeq = K.GetOpenRequest().RequestSeq;
		Sub.ResponderSeat = K.GetOpenRequest().ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = bAccept;
		return Sub;
	}
}

// KA-R1-01：挂起开放请求时统一拒绝全部外部根入口，原状态全守恒且原答复可继续；合法防具嵌套判定仍可用
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA01SuspendedExternalGuardTest, "HeroKill.M4.KernelHardening.KA01_SuspendedExternalGuard", HeroKillKernelHardeningATests::Flags)
bool FHeroKillKA01SuspendedExternalGuardTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 挂起于 H12 确认窗，所有外部写入口（含阶段/整回合跳过排程）均零副作用拒绝，原答复仍可恢复且后续轮转摸牌正常
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880101ULL,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_OTHER_2"), TEXT("CARD_DRAW_1"), TEXT("CARD_DRAW_2") }, 2, 2);
		Cfg.BaseDrawPerTurn = 1;
		FHKFlowListenerSpec H12Wait;
		H12Wait.Registration.Category = EHKSourceCategory::Innate;
		H12Wait.Registration.OwnerSeat = 0;
		H12Wait.Registration.SkillId = TEXT("SK_H12_WAIT");
		H12Wait.Registration.HandlerId = TEXT("H_H12_WAIT");
		H12Wait.Registration.ListenMoment = EHKAtomicMoment::H12;
		H12Wait.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		H12Wait.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		H12Wait.Registration.bMandatory = false;
		H12Wait.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		H12Wait.bAskConfirm = true;
		Cfg.Listeners.Add(H12Wait);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("KA01 开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("TryPayHp 挂起于 H12 确认窗"), K.TryPayHp(0, 1, TEXT("KA01Pay"), Err));
		TestTrue(TEXT("存在开放请求"), K.HasOpenRequest());

		const uint64 ReqSeqBefore = K.GetOpenRequest().RequestSeq;
		const int32 Hp0Before = K.FindPlayer(0)->CurrentHp;
		const int32 Hp1Before = K.FindPlayer(1)->CurrentHp;
		const int32 FactsBefore = K.GetPublishedFacts().Num();
		const int32 BudgetUsedBefore = K.GetBudget().UsedCount;
		const int32 BudgetResBefore = K.GetBudget().ReservedCount;
		const int32 DepthBefore = K.GetFrameStackDepth();

		uint64 Ev = 0ULL;
		int32 ActualRec = 0;
		TestFalse(TEXT("挂起时外部 TryLoseHp 必须拒绝"), K.TryLoseHp(1, 1, TEXT("InjectLose"), Err));
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.ReasonTag = TEXT("InjectJudge");
		TestFalse(TEXT("挂起时外部 TryBeginJudgment 必须拒绝"), K.TryBeginJudgment(JIn, Ev, Err));
		FHKSpecialInteractionInput SIn; SIn.Kind = EHKSpecialInteractionKind::Pindian; SIn.ActorSeat = 0; SIn.TargetSeat = 1;
		TestFalse(TEXT("挂起时外部 TryBeginSpecialInteraction 必须拒绝"), K.TryBeginSpecialInteraction(SIn, Ev, Err));
		TestFalse(TEXT("挂起时外部 TryBeginDelayedJudgmentPhase 必须拒绝"), K.TryBeginDelayedJudgmentPhase(0, Ev, Err));
		TestFalse(TEXT("挂起时外部 TryPlaceDelayedTrick 必须拒绝"), K.TryPlaceDelayedTrick(0, 1, K.GetZones().GetHandCards(0)[0], TEXT("DELAY_INJ"), false, Err));
		FHKDamageInput DIn; DIn.SourceSeat = 0; DIn.TargetSeat = 1; DIn.BaseAmount = 1;
		TestFalse(TEXT("挂起时外部 TryBeginDamage 必须拒绝"), K.TryBeginDamage(DIn, Ev, Err));
		FHKStrikeActionInput StIn; StIn.AttackerSeat = 0; StIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; StIn.TargetSeats = { 1 };
		TestFalse(TEXT("挂起时外部 TryBeginStrike 必须拒绝"), K.TryBeginStrike(StIn, Ev, Err));
		FHKTrickActionInput TrIn; TrIn.ActorSeat = 0; TrIn.Kind = EHKTrickKind::NormalDraw; TrIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); TrIn.BackingCardIds = { K.GetZones().GetHandCards(0)[1] }; TrIn.TargetSeats = { 0 }; TrIn.Amount = 2;
		TestFalse(TEXT("挂起时外部 TryBeginTrick 必须拒绝"), K.TryBeginTrick(TrIn, Ev, Err));
		TestFalse(TEXT("挂起时外部 TryPayHp 必须拒绝"), K.TryPayHp(0, 1, TEXT("InjectPay"), Err));
		TestFalse(TEXT("挂起时外部 TryRecoverHp 必须拒绝"), K.TryRecoverHp(0, 1, TEXT("InjectRec"), ActualRec, Err));
		TestFalse(TEXT("挂起时外部 TryEndPlay 必须拒绝"), K.TryEndPlay(0, Err));
		TestFalse(TEXT("挂起时外部 ScheduleSkipPhase(Draw) 必须拒绝"), K.ScheduleSkipPhase(1, EHeroKillTurnPhase::Draw, Err));
		TestFalse(TEXT("挂起时外部 ScheduleSkipFullTurn 必须拒绝"), K.ScheduleSkipFullTurn(1, Err));

		TestEqual(TEXT("原请求序号守恒"), K.GetOpenRequest().RequestSeq, ReqSeqBefore);
		TestEqual(TEXT("席 0 体力守恒"), K.FindPlayer(0)->CurrentHp, Hp0Before);
		TestEqual(TEXT("席 1 体力守恒"), K.FindPlayer(1)->CurrentHp, Hp1Before);
		TestEqual(TEXT("事实数守恒"), K.GetPublishedFacts().Num(), FactsBefore);
		TestEqual(TEXT("预算已用守恒"), K.GetBudget().UsedCount, BudgetUsedBefore);
		TestEqual(TEXT("预算预留守恒"), K.GetBudget().ReservedCount, BudgetResBefore);
		TestEqual(TEXT("帧栈深度守恒"), K.GetFrameStackDepth(), DepthBefore);

		TestTrue(TEXT("原请求放弃仍可正常恢复结清"), K.SubmitDecision(HeroKillKernelHardeningATests::MakeSub(K, false), Err));
		TestFalse(TEXT("恢复后无开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("恢复后帧栈深度为 0"), K.GetFrameStackDepth(), 0);

		// 验证被拒的排程没有污染席 1：推进至席 1 出牌阶段，席 1 正常轮转并完成摸牌（2->3）
		const int32 Seat1HandBeforeTurn = K.GetZones().GetHandCards(1).Num();
		TestTrue(TEXT("席 0 结束出牌"), K.TryEndPlay(0, Err));
		TestTrue(TEXT("席 0 弃牌->结束"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 0 结束->席 1 开始"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("轮转至席 1（未被跳过整回合）"), K.GetTurnOwnerSeat(), 1);
		TestTrue(TEXT("席 1 开始->判定"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 1 判定->摸牌"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 1 摸牌->出牌"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("席 1 摸牌阶段未被跳过，正常摸 1 张"), K.GetZones().GetHandCards(1).Num(), Seat1HandBeforeTurn + 1);

		// 空闲态正例对照：无开放请求且空栈时，合法排程跳过阶段仍有效
		const int32 Seat0HandBeforeSkipDraw = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("空闲时 ScheduleSkipPhase(0, Draw) 合法成功"), K.ScheduleSkipPhase(0, EHeroKillTurnPhase::Draw, Err));
		TestTrue(TEXT("席 1 结束出牌"), K.TryEndPlay(1, Err));
		TestTrue(TEXT("席 1 弃牌->结束"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 1 结束->席 0 开始"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("回到席 0 回合"), K.GetTurnOwnerSeat(), 0);
		TestTrue(TEXT("席 0 开始->判定"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 0 判定越过被跳过的摸牌直达出牌"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("席 0 摸牌被合法跳过，手牌不变"), K.GetZones().GetHandCards(0).Num(), Seat0HandBeforeSkipDraw);
	}

	// 1b. 空闲态正例对照：ScheduleSkipFullTurn 在空闲时合法生效
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880103ULL,
			{ TEXT("CARD_1"), TEXT("CARD_2"), TEXT("CARD_3"), TEXT("CARD_4") }, 2, 1);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("空闲整回合跳过局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("空闲时 ScheduleSkipFullTurn(1) 合法成功"), K.ScheduleSkipFullTurn(1, Err));
		TestTrue(TEXT("席 0 结束出牌"), K.TryEndPlay(0, Err));
		TestTrue(TEXT("席 0 弃牌->结束"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 0 结束跨过席 1 回到席 0"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("席 1 整回合被合法跳过，归属席仍为 0"), K.GetTurnOwnerSeat(), 0);
	}

	// 2. 合法内部嵌套判定（防具零底牌判定）仍可用
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880102ULL,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_JUDGE_RED"), TEXT("CARD_OTHER_2") }, 2, 1, 256, EHeroKillCardSuit::Heart);
		FHKSeatCombatProfile Prof1;
		Prof1.bHasArmorDodgeJudge = true;
		Cfg.SeatProfiles.Add(1, Prof1);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("防具嵌套局开局"), K.TryStart(Cfg, Err));
		FHKStrikeActionInput StIn; StIn.AttackerSeat = 0; StIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; StIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀挂起于出闪窗"), K.TryBeginStrike(StIn, Ev, Err));
		TestEqual(TEXT("当前为 StrikeDodge"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);

		FHKFlowDecisionSubmission ArmorSub = HeroKillKernelHardeningATests::MakeSub(K, true);
		ArmorSub.bUseArmorZeroBacking = true;
		TestTrue(TEXT("防具内部嵌套红判虚闪成功"), K.SubmitDecision(ArmorSub, Err));
		TestEqual(TEXT("红判虚闪免伤，席 1 仍为 4 血"), K.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("判定结果 Matched"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
	}
	return true;
}

// KA-R1-02：强制跨容量翻牌、跨容量费用子窗，以及 H12 自动伤害预算恰少一格只封口不读空栈
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA02ReallocAndFaultSafetyTest, "HeroKill.M4.KernelHardening.KA02_ReallocSafetyAndFaultNoEmptyRead", HeroKillKernelHardeningATests::Flags)
bool FHeroKillKA02ReallocAndFaultSafetyTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 强制深度嵌套压栈跨 TArray 扩容（翻牌 M02 -> 连续子窗 -> J04 续点），验证父帧续点不因扩容悬空或错乱
	{
		TArray<FString> Cards;
		for (int32 i = 0; i < 24; ++i)
		{
			Cards.Add(FString::Printf(TEXT("CARD_OTHER_%d"), i));
		}
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880201ULL, Cards, 2, 2, 256, EHeroKillCardSuit::Heart);
		// 翻牌 M02 触发 6 层级联摸牌 -> M02 再触发或不同事件压深栈，强制 FrameStack 与 WindowPool 跨越 1/4/8 扩容边界
		FHKFlowListenerSpec FlipM02;
		FlipM02.Registration.Category = EHKSourceCategory::Innate;
		FlipM02.Registration.OwnerSeat = 0;
		FlipM02.Registration.SkillId = TEXT("SK_DEEP_M02");
		FlipM02.Registration.HandlerId = TEXT("H_DEEP_M02");
		FlipM02.Registration.ListenMoment = EHKAtomicMoment::M02;
		FlipM02.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		FlipM02.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		FlipM02.Registration.bMandatory = true;
		FlipM02.Registration.LimitPerTurn = 1;
		FlipM02.Action = EHKFlowListenerAction::DrawCards;
		FlipM02.IntParam = 1;
		Cfg.Listeners.Add(FlipM02);

		FHKFlowListenerSpec CascadeD05;
		CascadeD05.Registration.Category = EHKSourceCategory::Innate;
		CascadeD05.Registration.OwnerSeat = 0;
		CascadeD05.Registration.SkillId = TEXT("SK_DEEP_D05_CASCADE");
		CascadeD05.Registration.HandlerId = TEXT("H_DEEP_D05_CASCADE");
		CascadeD05.Registration.ListenMoment = EHKAtomicMoment::D05;
		CascadeD05.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		CascadeD05.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		CascadeD05.Registration.bMandatory = true;
		CascadeD05.Registration.LimitPerTurn = 6;
		CascadeD05.Action = EHKFlowListenerAction::DrawCards;
		CascadeD05.IntParam = 1;
		Cfg.Listeners.Add(CascadeD05);

		FHKFlowListenerSpec J04Wait;
		J04Wait.Registration.Category = EHKSourceCategory::Innate;
		J04Wait.Registration.OwnerSeat = 0;
		J04Wait.Registration.SkillId = TEXT("SK_WAIT_J04");
		J04Wait.Registration.HandlerId = TEXT("H_WAIT_J04");
		J04Wait.Registration.ListenMoment = EHKAtomicMoment::J04;
		J04Wait.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		J04Wait.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		J04Wait.Registration.bMandatory = false;
		J04Wait.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		J04Wait.bAskConfirm = true;
		Cfg.Listeners.Add(J04Wait);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("跨容量翻牌局开局"), K.TryStart(Cfg, Err));
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.ReasonTag = TEXT("DeepReallocFlip"); JIn.RequiredColor = EHeroKillCardColor::Red;
		JIn.bAllowBeforeCancel = false; JIn.bAllowModify = false; JIn.bAllowTakeFinalCard = false;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("跨容量翻牌成功挂起于 J04"), K.TryBeginJudgment(JIn, Ev, Err));
		TestTrue(TEXT("真实触发多层嵌套跨容量扩容（峰值窗口 >= 6）"), K.TestOnly_GetWindowPoolPeakActive() >= 6);
		TestTrue(TEXT("应挂起于 SK_WAIT_J04"), K.HasOpenRequest() && K.GetOpenRequest().PromptKey == TEXT("SK_WAIT_J04"));
		TestTrue(TEXT("确认 J04 后判定正常完成"), K.SubmitDecision(HeroKillKernelHardeningATests::MakeSub(K, true), Err));
		TestEqual(TEXT("判定结果为 Matched"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
		TestEqual(TEXT("完成后栈深清零"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("完成后活跃池槽清零"), K.GetActiveContextSlotCount(), 0);
	}

	// 2. 费用子窗嵌套压入多个 WindowPool 槽触发扩容后，原父窗 bPendingExecuteAfterCost 正常恢复
	{
		TArray<FString> Cards;
		for (int32 i = 0; i < 20; ++i)
		{
			Cards.Add(FString::Printf(TEXT("CARD_OTHER_%d"), i));
		}
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880202ULL, Cards, 2, 1, 256);
		FHKFlowListenerSpec CostDraw;
		CostDraw.Registration.Category = EHKSourceCategory::Innate;
		CostDraw.Registration.OwnerSeat = 0;
		CostDraw.Registration.SkillId = TEXT("SK_COST_PARENT");
		CostDraw.Registration.HandlerId = TEXT("H_COST_PARENT");
		CostDraw.Registration.ListenMoment = EHKAtomicMoment::H12;
		CostDraw.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		CostDraw.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		CostDraw.Registration.bMandatory = false;
		CostDraw.Action = EHKFlowListenerAction::DrawCards;
		CostDraw.IntParam = 2;
		CostDraw.bAskConfirm = true;
		CostDraw.bRequireDiscardCost = true;
		Cfg.Listeners.Add(CostDraw);

		FHKFlowListenerSpec SubStart;
		SubStart.Registration.Category = EHKSourceCategory::Innate;
		SubStart.Registration.OwnerSeat = 0;
		SubStart.Registration.SkillId = TEXT("SK_M02_START");
		SubStart.Registration.HandlerId = TEXT("H_M02_START");
		SubStart.Registration.ListenMoment = EHKAtomicMoment::M02;
		SubStart.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		SubStart.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		SubStart.Registration.bMandatory = true;
		SubStart.Registration.LimitPerTurn = 1;
		SubStart.Action = EHKFlowListenerAction::DrawCards;
		SubStart.IntParam = 1;
		Cfg.Listeners.Add(SubStart);

		FHKFlowListenerSpec SubCascade;
		SubCascade.Registration.Category = EHKSourceCategory::Innate;
		SubCascade.Registration.OwnerSeat = 0;
		SubCascade.Registration.SkillId = TEXT("SK_D05_CASCADE");
		SubCascade.Registration.HandlerId = TEXT("H_D05_CASCADE");
		SubCascade.Registration.ListenMoment = EHKAtomicMoment::D05;
		SubCascade.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		SubCascade.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		SubCascade.Registration.bMandatory = true;
		SubCascade.Registration.LimitPerTurn = 5;
		SubCascade.Action = EHKFlowListenerAction::DrawCards;
		SubCascade.IntParam = 1;
		Cfg.Listeners.Add(SubCascade);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("跨容量费用子窗局开局"), K.TryStart(Cfg, Err));
		const int32 SoleCard = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("触发 H12 费用确认窗"), K.TryPayHp(0, 1, TEXT("CostRealloc"), Err));
		FHKFlowDecisionSubmission PaySub = HeroKillKernelHardeningATests::MakeSub(K, true);
		PaySub.ChosenEntityCardId = SoleCard;
		TestTrue(TEXT("支付唯一手牌跨越子窗扩容并完成本体摸 2"), K.SubmitDecision(PaySub, Err));
		TestTrue(TEXT("费用子窗真实跨越 WindowPool 扩容（峰值窗口 >= 6）"), K.TestOnly_GetWindowPoolPeakActive() >= 6);
		TestEqual(TEXT("子窗 M02 摸 1 + D05 级联摸 5 + 本体摸 2 = 8 张手牌"), K.GetZones().GetHandCards(0).Num(), 8);
		TestEqual(TEXT("栈深与池槽均清零"), K.GetFrameStackDepth() + K.GetActiveContextSlotCount(), 0);
	}

	// 3. H12 自动伤害监听恰少 1 格预算：只封口 Faulted，不读空栈、不崩溃
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880203ULL,
			{ TEXT("CARD_OTHER_0"), TEXT("CARD_OTHER_1") }, 2, 1, 2); // 根 1 + H12 窗 1 = 2，自动伤害帧缺第 3 格
		FHKFlowListenerSpec AutoDmg;
		AutoDmg.Registration.Category = EHKSourceCategory::Innate;
		AutoDmg.Registration.OwnerSeat = 0;
		AutoDmg.Registration.SkillId = TEXT("SK_AUTO_DMG");
		AutoDmg.Registration.HandlerId = TEXT("H_AUTO_DMG");
		AutoDmg.Registration.ListenMoment = EHKAtomicMoment::H12;
		AutoDmg.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		AutoDmg.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		AutoDmg.Registration.bMandatory = true;
		AutoDmg.Action = EHKFlowListenerAction::DealSkillDamage;
		AutoDmg.IntParam = 1;
		Cfg.Listeners.Add(AutoDmg);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("H12 自动伤害紧预算局开局"), K.TryStart(Cfg, Err));
		TestFalse(TEXT("预算恰少 1 格时干净返回 false 并故障封口"), K.TryPayHp(0, 1, TEXT("TightAutoDmg"), Err));
		TestEqual(TEXT("对局状态精确封口为 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("诊断码为 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
		TestEqual(TEXT("封口后帧栈清空为 0"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("封口后活跃池槽清空为 0"), K.GetActiveContextSlotCount(), 0);
		TestFalse(TEXT("封口后无残留开放请求"), K.HasOpenRequest());
	}
	return true;
}

// KA-R1-03：监听费用不可绕过（含 bAskConfirm=false）、整局限次、无费用牌不询问、成功计次及子树抢占额度复核
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA03ListenerCostAndQuotaTest, "HeroKill.M4.KernelHardening.KA03_ListenerCostAndMatchQuota", HeroKillKernelHardeningATests::Flags)
bool FHeroKillKA03ListenerCostAndQuotaTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. Mode 1：可选监听 bRequireDiscardCost=true 但 bAskConfirm=false，仍必须强制进入支付选牌流程
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880301ULL,
			{ TEXT("CARD_OTHER_0"), TEXT("CARD_OTHER_1"), TEXT("CARD_DRAW_1"), TEXT("CARD_DRAW_2") }, 2, 1);
		FHKFlowListenerSpec CostNoAsk;
		CostNoAsk.Registration.Category = EHKSourceCategory::Innate;
		CostNoAsk.Registration.OwnerSeat = 0;
		CostNoAsk.Registration.SkillId = TEXT("SK_COST_NO_ASK");
		CostNoAsk.Registration.HandlerId = TEXT("H_COST_NO_ASK");
		CostNoAsk.Registration.ListenMoment = EHKAtomicMoment::H12;
		CostNoAsk.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		CostNoAsk.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		CostNoAsk.Registration.bMandatory = false;
		CostNoAsk.Action = EHKFlowListenerAction::DrawCards;
		CostNoAsk.IntParam = 1;
		CostNoAsk.bAskConfirm = false;
		CostNoAsk.bRequireDiscardCost = true;
		Cfg.Listeners.Add(CostNoAsk);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("Mode 1 局开局"), K.TryStart(Cfg, Err));
		const int32 HandCard0 = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("支付体力触发带费监听必须挂起支付确认"), K.TryPayHp(0, 1, TEXT("Mode1Pay"), Err));
		TestTrue(TEXT("未支付费用前必须挂起于 WindowSkillConfirm"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("挂起期间不得提前摸牌，手牌仍为 1"), K.GetZones().GetHandCards(0).Num(), 1);

		FHKFlowDecisionSubmission NoCardSub = HeroKillKernelHardeningATests::MakeSub(K, true);
		TestFalse(TEXT("不提交费用牌被拒绝并保留请求"), K.SubmitDecision(NoCardSub, Err));
		TestTrue(TEXT("原请求保持开放"), K.HasOpenRequest());

		FHKFlowDecisionSubmission PaySub = HeroKillKernelHardeningATests::MakeSub(K, true);
		PaySub.ChosenEntityCardId = HandCard0;
		TestTrue(TEXT("支付手牌后弃 1 摸 1 结清"), K.SubmitDecision(PaySub, Err));
		TestEqual(TEXT("弃 1 摸 1 后手牌精确为 1"), K.GetZones().GetHandCards(0).Num(), 1);
		TestFalse(TEXT("原手牌已弃置"), K.GetZones().GetHandCards(0).Contains(HandCard0));
	}

	// 2. Mode 2：LimitPerMatch=1 跨同回合与跨回合均严格生效，额度不足零收益
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880302ULL,
			{ TEXT("CARD_OTHER_0"), TEXT("CARD_OTHER_1"), TEXT("CARD_DRAW_1"), TEXT("CARD_DRAW_2"), TEXT("CARD_DRAW_3") }, 2, 1);
		FHKFlowListenerSpec OnceMatch;
		OnceMatch.Registration.Category = EHKSourceCategory::Innate;
		OnceMatch.Registration.OwnerSeat = 0;
		OnceMatch.Registration.SkillId = TEXT("SK_ONCE_MATCH");
		OnceMatch.Registration.HandlerId = TEXT("H_ONCE_MATCH");
		OnceMatch.Registration.ListenMoment = EHKAtomicMoment::H12;
		OnceMatch.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		OnceMatch.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		OnceMatch.Registration.bMandatory = true;
		OnceMatch.Registration.LimitPerMatch = 1;
		OnceMatch.Action = EHKFlowListenerAction::DrawCards;
		OnceMatch.IntParam = 1;
		Cfg.Listeners.Add(OnceMatch);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("Mode 2 局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("第 1 次 H12 摸 1"), K.TryPayHp(0, 1, TEXT("Match1"), Err));
		TestEqual(TEXT("第 1 次后手牌为 2"), K.GetZones().GetHandCards(0).Num(), 2);
		TestTrue(TEXT("第 2 次 H12 整局限次已满零收益"), K.TryPayHp(0, 1, TEXT("Match2"), Err));
		TestEqual(TEXT("第 2 次后手牌仍为 2"), K.GetZones().GetHandCards(0).Num(), 2);

		// 结束回合触发 ResetTurnQuotas，整局计次仍须保持拦截
		TestTrue(TEXT("结束出牌"), K.TryEndPlay(0, Err));
		TestTrue(TEXT("过弃牌"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("过结束轮转至席 1"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("跨回合后第 3 次 H12 仍因 LimitPerMatch=1 零收益"), K.TryPayHp(0, 1, TEXT("Match3"), Err));
		TestEqual(TEXT("跨回合后手牌仍为 2"), K.GetZones().GetHandCards(0).Num(), 2);
	}

	// 3. 无费用牌不询问 + 成功计次 + 嵌套子树抢占额度复核
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880303ULL,
			{ TEXT("CARD_OTHER_0"), TEXT("CARD_OTHER_1"), TEXT("CARD_DRAW_1"), TEXT("CARD_DRAW_2"), TEXT("CARD_DRAW_3"), TEXT("CARD_DRAW_4") }, 2, 0);
		FHKFlowListenerSpec NeedCard;
		NeedCard.Registration.Category = EHKSourceCategory::Innate;
		NeedCard.Registration.OwnerSeat = 0;
		NeedCard.Registration.SkillId = TEXT("SK_NEED_CARD");
		NeedCard.Registration.HandlerId = TEXT("H_NEED_CARD");
		NeedCard.Registration.ListenMoment = EHKAtomicMoment::H12;
		NeedCard.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		NeedCard.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		NeedCard.Registration.bMandatory = false;
		NeedCard.Action = EHKFlowListenerAction::DrawCards;
		NeedCard.IntParam = 2;
		NeedCard.bAskConfirm = true;
		NeedCard.bRequireDiscardCost = true;
		Cfg.Listeners.Add(NeedCard);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("空手无费局开局"), K.TryStart(Cfg, Err));
		TestEqual(TEXT("席 0 初始手牌 0"), K.GetZones().GetHandCards(0).Num(), 0);
		TestTrue(TEXT("无费用牌时支付体力不弹出询问"), K.TryPayHp(0, 1, TEXT("NoCardPay"), Err));
		TestFalse(TEXT("无可用费用牌时不产生开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("零收益，手牌仍为 0"), K.GetZones().GetHandCards(0).Num(), 0);
	}

	// 4. 嵌套费用子树抢占同一来源 LimitPerMatch=1 额度：返回外层后必须复核失效，零二次收益
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880304ULL,
			{ TEXT("CARD_COST_1"), TEXT("CARD_OTHER_1"), TEXT("CARD_SUB_1"), TEXT("CARD_SUB_2"), TEXT("CARD_SUB_3"), TEXT("CARD_SUB_4") }, 2, 1);
		// 席 0 监听 H09（受伤害后）：带选牌费用、整局限 1 次、摸 2 张
		FHKFlowListenerSpec OuterH09;
		OuterH09.Registration.Category = EHKSourceCategory::Innate;
		OuterH09.Registration.OwnerSeat = 0;
		OuterH09.Registration.SkillId = TEXT("SK_H09_ONCE_MATCH");
		OuterH09.Registration.HandlerId = TEXT("H_H09_ONCE_MATCH");
		OuterH09.Registration.ListenMoment = EHKAtomicMoment::H09;
		OuterH09.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		OuterH09.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		OuterH09.Registration.bMandatory = false;
		OuterH09.Registration.LimitPerMatch = 1;
		OuterH09.Action = EHKFlowListenerAction::DrawCards;
		OuterH09.IntParam = 2;
		OuterH09.bAskConfirm = true;
		OuterH09.bRequireDiscardCost = true;
		OuterH09.Tag = TEXT("OUTER_H09");
		Cfg.Listeners.Add(OuterH09);

		// 席 0 支付末手触发 M07：先后摸 1 牌（提供内层支付牌）并由席 1 补 1 点技能伤（触发内层 H09 抢占额度）
		FHKFlowListenerSpec M07Refill;
		M07Refill.Registration.Category = EHKSourceCategory::Innate;
		M07Refill.Registration.OwnerSeat = 0;
		M07Refill.Registration.SkillId = TEXT("SK_M07_REFILL");
		M07Refill.Registration.HandlerId = TEXT("H_M07_REFILL");
		M07Refill.Registration.ListenMoment = EHKAtomicMoment::M07;
		M07Refill.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		M07Refill.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		M07Refill.Registration.bMandatory = true;
		M07Refill.Registration.LimitPerMatch = 1;
		M07Refill.Action = EHKFlowListenerAction::DrawCards;
		M07Refill.IntParam = 1;
		Cfg.Listeners.Add(M07Refill);

		FHKFlowListenerSpec M07Ping;
		M07Ping.Registration.Category = EHKSourceCategory::Innate;
		M07Ping.Registration.OwnerSeat = 1;
		M07Ping.Registration.SkillId = TEXT("SK_M07_PING");
		M07Ping.Registration.HandlerId = TEXT("H_M07_PING");
		M07Ping.Registration.ListenMoment = EHKAtomicMoment::M07;
		M07Ping.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		M07Ping.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
		M07Ping.Registration.bMandatory = true;
		M07Ping.Registration.LimitPerMatch = 1;
		M07Ping.Action = EHKFlowListenerAction::DealSkillDamage;
		M07Ping.IntParam = 1;
		Cfg.Listeners.Add(M07Ping);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("子树抢占额度局开局"), K.TryStart(Cfg, Err));
		const int32 InitCard = K.GetZones().GetHandCards(0)[0];
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("外层伤害挂起于 OUTER_H09"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("外层确认窗"), K.GetOpenRequest().PromptKey, TEXT("OUTER_H09"));

		// 外层支付唯一手牌 -> 触发 M07 -> 先摸 1 张再受 1 伤 -> 内层 H09 弹出 OUTER_H09
		FHKFlowDecisionSubmission PayOuter = HeroKillKernelHardeningATests::MakeSub(K, true);
		PayOuter.ChosenEntityCardId = InitCard;
		TestTrue(TEXT("外层支付触发 M07 嵌套伤害并弹出内层 OUTER_H09"), K.SubmitDecision(PayOuter, Err));
		TestTrue(TEXT("当前挂起于内层 OUTER_H09"), K.HasOpenRequest() && K.GetOpenRequest().PromptKey == TEXT("OUTER_H09"));
		TestEqual(TEXT("M07 补牌使席 0 手牌为 1"), K.GetZones().GetHandCards(0).Num(), 1);

		const int32 InnerCard = K.GetZones().GetHandCards(0)[0];
		FHKFlowDecisionSubmission PayInner = HeroKillKernelHardeningATests::MakeSub(K, true);
		PayInner.ChosenEntityCardId = InnerCard;
		TestTrue(TEXT("内层支付并消费整局唯一 1 次额度，外层返回后复核失效零二次收益"), K.SubmitDecision(PayInner, Err));
		TestEqual(TEXT("仅内层摸 2 张，外层因额度已被抢占零收益，最终手牌精确为 2"), K.GetZones().GetHandCards(0).Num(), 2);
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
	}
	return true;
}

// KA-R1-04：专项依赖同席、跨席、链式、无边默认席序对照以及自环/环路开局零副作用拒绝
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA04SpecialDependenciesTest, "HeroKill.M4.KernelHardening.KA04_SpecialDependenciesAndCycles", HeroKillKernelHardeningATests::Flags)
bool FHeroKillKA04SpecialDependenciesTest::RunTest(const FString& Parameters)
{
	FString Err;
	auto MakeH12DrawListener = [](int32 OwnerSeat, const FString& SkillId) -> FHKFlowListenerSpec
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = OwnerSeat;
		Spec.Registration.SkillId = SkillId;
		Spec.Registration.HandlerId = TEXT("H_") + SkillId;
		Spec.Registration.ListenMoment = EHKAtomicMoment::H12;
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.bMandatory = true;
		Spec.Action = EHKFlowListenerAction::ModifyNormalDrawDelta;
		Spec.IntParam = 1;
		return Spec;
	};
	auto ExtractWindowExecSkills = [](const FHKBattleFlowKernel& K) -> TArray<FString>
	{
		TArray<FString> Out;
		for (const FString& Line : K.GetExecutionLog())
		{
			if (Line.StartsWith(TEXT("WindowExec:")))
			{
				FString Rest = Line.Mid(11);
				int32 ColonIdx = INDEX_NONE;
				if (Rest.FindChar(TEXT(':'), ColonIdx))
				{
					Out.Add(Rest.Left(ColonIdx));
				}
			}
		}
		return Out;
	};

	// 1. 同席反字典序专项依赖（Z_FIRST -> COST_DRAW）
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880401ULL, { TEXT("CARD_1"), TEXT("CARD_2") });
		Cfg.Listeners.Add(MakeH12DrawListener(0, TEXT("COST_DRAW")));
		Cfg.Listeners.Add(MakeH12DrawListener(0, TEXT("Z_FIRST")));
		Cfg.SpecialDependencies.Add({ TEXT("Z_FIRST"), TEXT("COST_DRAW") });
		FHKBattleFlowKernel K;
		TestTrue(TEXT("同席专项依赖开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("触发 H12"), K.TryPayHp(0, 1, TEXT("DepSameSeat"), Err));
		const TArray<FString> Order = ExtractWindowExecSkills(K);
		TestEqual(TEXT("执行 2 个监听"), Order.Num(), 2);
		if (Order.Num() == 2)
		{
			TestEqual(TEXT("Z_FIRST 先于 COST_DRAW"), Order[0], TEXT("Z_FIRST"));
			TestEqual(TEXT("COST_DRAW 后执行"), Order[1], TEXT("COST_DRAW"));
		}
	}

	// 2. 跨席依赖（席 1 先于席 0）+ 三节点链式依赖（C_FIRST -> B_MID -> A_LAST）
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880402ULL, { TEXT("CARD_1"), TEXT("CARD_2") });
		Cfg.Listeners.Add(MakeH12DrawListener(0, TEXT("A_LAST")));
		Cfg.Listeners.Add(MakeH12DrawListener(1, TEXT("B_MID")));
		Cfg.Listeners.Add(MakeH12DrawListener(1, TEXT("C_FIRST")));
		Cfg.SpecialDependencies.Add({ TEXT("C_FIRST"), TEXT("B_MID") });
		Cfg.SpecialDependencies.Add({ TEXT("B_MID"), TEXT("A_LAST") });
		FHKBattleFlowKernel K;
		TestTrue(TEXT("跨席链式依赖开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("触发 H12"), K.TryPayHp(0, 1, TEXT("DepChain"), Err));
		const TArray<FString> Order = ExtractWindowExecSkills(K);
		TestEqual(TEXT("执行 3 个监听"), Order.Num(), 3);
		if (Order.Num() == 3)
		{
			TestEqual(TEXT("链首 C_FIRST 跨席最先"), Order[0], TEXT("C_FIRST"));
			TestEqual(TEXT("链中 B_MID 第二"), Order[1], TEXT("B_MID"));
			TestEqual(TEXT("链尾 A_LAST 最后"), Order[2], TEXT("A_LAST"));
		}
	}

	// 3. 无边对照：相同监听不配置专项依赖时按默认席序（席 0 先于席 1）与稳定键序执行
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(880403ULL, { TEXT("CARD_1"), TEXT("CARD_2") });
		Cfg.Listeners.Add(MakeH12DrawListener(0, TEXT("A_LAST")));
		Cfg.Listeners.Add(MakeH12DrawListener(1, TEXT("B_MID")));
		Cfg.Listeners.Add(MakeH12DrawListener(1, TEXT("C_FIRST")));
		FHKBattleFlowKernel K;
		TestTrue(TEXT("无边对照开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("触发 H12"), K.TryPayHp(0, 1, TEXT("DepNone"), Err));
		const TArray<FString> Order = ExtractWindowExecSkills(K);
		TestEqual(TEXT("执行 3 个监听"), Order.Num(), 3);
		if (Order.Num() == 3)
		{
			TestEqual(TEXT("无边时席 0 A_LAST 先于席 1"), Order[0], TEXT("A_LAST"));
			TestEqual(TEXT("无边时席 1 B_MID 先于 C_FIRST"), Order[1], TEXT("B_MID"));
			TestEqual(TEXT("无边时席 1 C_FIRST 最后"), Order[2], TEXT("C_FIRST"));
		}
	}

	// 4. 自环与多节点环路开局拒绝且零副作用
	{
		FHKBattleFlowStartConfig SelfLoop = HeroKillKernelHardeningATests::MakeConfig(880404ULL, { TEXT("CARD_1"), TEXT("CARD_2") });
		SelfLoop.SpecialDependencies.Add({ TEXT("SK_SELF"), TEXT("SK_SELF") });
		FHKBattleFlowKernel KSelf;
		TestFalse(TEXT("自环依赖必须开局拒绝"), KSelf.TryStart(SelfLoop, Err));
		TestFalse(TEXT("拒绝后保持未开局"), KSelf.IsStarted());

		FHKBattleFlowStartConfig CycleCfg = HeroKillKernelHardeningATests::MakeConfig(880405ULL, { TEXT("CARD_1"), TEXT("CARD_2") });
		CycleCfg.SpecialDependencies.Add({ TEXT("SK_A"), TEXT("SK_B") });
		CycleCfg.SpecialDependencies.Add({ TEXT("SK_B"), TEXT("SK_C") });
		CycleCfg.SpecialDependencies.Add({ TEXT("SK_C"), TEXT("SK_A") });
		FHKBattleFlowKernel KCycle;
		TestFalse(TEXT("三节点环路必须开局拒绝"), KCycle.TryStart(CycleCfg, Err));
		TestFalse(TEXT("环路拒绝后保持未开局"), KCycle.IsStarted());
	}
	return true;
}

// KA-R4-01：嵌套借刀内嵌杀的结算区归属隔离（单/双 A07 取牌、先取再按剩余底牌摸牌及 H07 致伤牌定位对照）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA11NestedSettlementOwnerTest, "HeroKill.M4.KernelHardening.KA11_NestedCollateralSettlementOwnerIsolation", HeroKillKernelHardeningATests::Flags)
bool FHeroKillKA11NestedSettlementOwnerTest::RunTest(const FString& Parameters)
{
	FString Err;

	struct FNestedRunResult
	{
		bool bOk = false;
		int32 CollCardId = FHeroKillEntityCard::InvalidEntityCardId;
		int32 StrikeCardId = FHeroKillEntityCard::InvalidEntityCardId;
		int32 Seat2HandDelta = 0;
		bool bSeat2HasStrike = false;
		bool bSeat2HasColl = false;
		int32 CollRecycleBatches = 0;
		int32 StrikeRecycleBatches = 0;
		int32 SelfRefCount = 0;
		int32 Seat2Hp = 0;
		int32 StackDepth = -1;
		int32 ReservedBudget = -1;
	};

	auto MakeListener = [](const FString& SkillId, const FString& HandlerId, EHKAtomicMoment Moment,
		EHKSubscriptionRelation Rel, EHKFlowListenerAction Action, bool bScaleByBase = false)
	{
		FHKFlowListenerSpec L;
		L.Registration.Category = EHKSourceCategory::Innate;
		L.Registration.OwnerSeat = 2;
		L.Registration.SkillId = SkillId;
		L.Registration.HandlerId = HandlerId;
		L.Registration.ListenMoment = Moment;
		L.Registration.SubscriptionRelation = Rel;
		L.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		L.Registration.bMandatory = true;
		L.Action = Action;
		L.bScaleByRemainingBaseCards = bScaleByBase;
		return L;
	};

	auto RunNestedCollateral = [&](uint64 BattleId, const TArray<FHKFlowListenerSpec>& Listeners,
		const TArray<FHKSpecialDepEdge>& Deps) -> FNestedRunResult
	{
		FNestedRunResult Out;
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningATests::MakeConfig(BattleId,
			{ TEXT("CARD_COLLATERAL"), TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"),
			  TEXT("CARD_OTHER_2"), TEXT("CARD_WEAPON"), TEXT("CARD_OTHER_3"),
			  TEXT("CARD_DRAW_1"), TEXT("CARD_DRAW_2") }, 3, 2);
		FHKCardEquipRuleInfo WepRule;
		WepRule.CardId = TEXT("CARD_WEAPON");
		WepRule.Slot = EHeroKillEquipmentSlot::Weapon;
		WepRule.AttackRange = 3;
		WepRule.bIsEquipment = true;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"), WepRule);
		Cfg.Listeners = Listeners;
		Cfg.SpecialDependencies = Deps;

		FHKBattleFlowKernel K;
		if (!K.TryStart(Cfg, Err)) return Out;
		const int32 Seat1WepId = K.GetZones().GetHandCards(1)[1];
		if (!K.TestOnly_MoveCardDirect(Seat1WepId, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err)) return Out;

		Out.CollCardId = K.GetZones().GetHandCards(0)[0];
		Out.StrikeCardId = K.GetZones().GetHandCards(1)[0];
		const int32 Seat2HandBefore = K.GetZones().GetHandCards(2).Num();

		FHKTrickActionInput CollIn;
		CollIn.ActorSeat = 0; CollIn.Kind = EHKTrickKind::Collateral; CollIn.EffectiveCardId = TEXT("CARD_COLLATERAL");
		CollIn.BackingCardIds = { Out.CollCardId }; CollIn.TargetSeats = { 1 }; CollIn.CollateralVictimSeat = 2; CollIn.Amount = 1;
		uint64 TrickEv = 0ULL;
		if (!K.TryBeginTrick(CollIn, TrickEv, Err)) return Out;
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);

		FHKFlowDecisionSubmission EmbedSlash = HeroKillKernelHardeningATests::MakeSub(K, true);
		EmbedSlash.ChosenEntityCardId = Out.StrikeCardId;
		if (!K.SubmitDecision(EmbedSlash, Err)) return Out;
		if (!K.SubmitDecision(HeroKillKernelHardeningATests::MakeSub(K, false), Err)) return Out;

		uint64 NestedStrikeEv = 0ULL;
		TSet<uint64> CollBatches, StrikeBatches;
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			if (F.ParentEventId == F.EventId) ++Out.SelfRefCount;
			if (F.Moment == EHKAtomicMoment::A07) NestedStrikeEv = F.EventId;
		}
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			if (F.ReasonTag == TEXT("SettlementFinish"))
			{
				if (F.ParentEventId == TrickEv) CollBatches.Add(F.BusinessBatchId);
				if (NestedStrikeEv > 0ULL && F.ParentEventId == NestedStrikeEv) StrikeBatches.Add(F.BusinessBatchId);
			}
		}

		const TArray<int32> Seat2HandAfter = K.GetZones().GetHandCards(2);
		Out.Seat2HandDelta = Seat2HandAfter.Num() - Seat2HandBefore;
		Out.bSeat2HasStrike = Seat2HandAfter.Contains(Out.StrikeCardId);
		Out.bSeat2HasColl = Seat2HandAfter.Contains(Out.CollCardId);
		Out.CollRecycleBatches = CollBatches.Num();
		Out.StrikeRecycleBatches = StrikeBatches.Num();
		Out.Seat2Hp = K.FindPlayer(2)->CurrentHp;
		Out.StackDepth = K.GetFrameStackDepth();
		Out.ReservedBudget = K.GetBudget().ReservedCount;
		Out.bOk = true;
		return Out;
	};

	// 1. 单 A07 取牌对照：席 2 仅得杀、不得借刀，借刀回收 1 批、杀回收 0 批
	{
		const FNestedRunResult R = RunNestedCollateral(940101ULL, {
			MakeListener(TEXT("SK_CLAIM_A07_1"), TEXT("H_CLAIM_1"), EHKAtomicMoment::A07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::ClaimSettlementBaseCard)
		}, {});
		TestTrue(TEXT("单监听运行完成"), R.bOk);
		TestTrue(TEXT("单监听席 2 获得杀"), R.bSeat2HasStrike);
		TestFalse(TEXT("单监听席 2 不得获得外层借刀"), R.bSeat2HasColl);
		TestEqual(TEXT("单监听外层借刀精确回收 1 批"), R.CollRecycleBatches, 1);
		TestEqual(TEXT("单监听已取杀无重复回收"), R.StrikeRecycleBatches, 0);
		TestEqual(TEXT("单监听无父号自指"), R.SelfRefCount, 0);
		TestEqual(TEXT("单监听体力 3、栈深 0、预留 0"), R.Seat2Hp == 3 && R.StackDepth == 0 && R.ReservedBudget == 0, true);
	}

	// 2. 双 A07 取牌反例（KA-R4-01 原复现）：第二次取牌见空集合严禁误拿外层借刀
	{
		const FNestedRunResult R = RunNestedCollateral(940102ULL, {
			MakeListener(TEXT("SK_CLAIM_A07_1"), TEXT("H_CLAIM_1"), EHKAtomicMoment::A07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::ClaimSettlementBaseCard),
			MakeListener(TEXT("SK_CLAIM_A07_2"), TEXT("H_CLAIM_2"), EHKAtomicMoment::A07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::ClaimSettlementBaseCard)
		}, {});
		TestTrue(TEXT("双监听运行完成"), R.bOk);
		TestTrue(TEXT("双监听席 2 获得杀"), R.bSeat2HasStrike);
		TestFalse(TEXT("双监听席 2 严禁误拿外层借刀"), R.bSeat2HasColl);
		TestEqual(TEXT("双监听席 2 手牌净增仅 1 张"), R.Seat2HandDelta, 1);
		TestEqual(TEXT("双监听外层借刀仍由外层回收 1 批"), R.CollRecycleBatches, 1);
		TestEqual(TEXT("双监听已取杀无重复回收"), R.StrikeRecycleBatches, 0);
		TestEqual(TEXT("双监听无父号自指"), R.SelfRefCount, 0);
	}

	// 3. A07 先取牌再按剩余底牌数摸牌 vs 仅按剩余底牌数摸牌对照
	{
		const FNestedRunResult ClaimThenDraw = RunNestedCollateral(940103ULL, {
			MakeListener(TEXT("SK_A07_CLAIM"), TEXT("H_CLAIM"), EHKAtomicMoment::A07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::ClaimSettlementBaseCard),
			MakeListener(TEXT("SK_A07_DRAW_REM"), TEXT("H_DRAW"), EHKAtomicMoment::A07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, true)
		}, { { TEXT("SK_A07_CLAIM"), TEXT("SK_A07_DRAW_REM") } });
		TestTrue(TEXT("先取再按剩余摸运行完成"), ClaimThenDraw.bOk);
		TestTrue(TEXT("先取获得杀"), ClaimThenDraw.bSeat2HasStrike);
		TestFalse(TEXT("先取再摸不得误拿借刀"), ClaimThenDraw.bSeat2HasColl);
		TestEqual(TEXT("杀被取尽后剩余底牌为 0，仅手牌 +1（不计入借刀摸牌）"), ClaimThenDraw.Seat2HandDelta, 1);
		TestEqual(TEXT("外层借刀仍回收 1 批"), ClaimThenDraw.CollRecycleBatches, 1);
		TestEqual(TEXT("已取杀回收 0 批"), ClaimThenDraw.StrikeRecycleBatches, 0);

		const FNestedRunResult DrawOnly = RunNestedCollateral(940104ULL, {
			MakeListener(TEXT("SK_A07_DRAW_ONLY"), TEXT("H_DRAW_ONLY"), EHKAtomicMoment::A07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, true)
		}, {});
		TestTrue(TEXT("仅按剩余摸运行完成"), DrawOnly.bOk);
		TestEqual(TEXT("未取走杀时按剩余底牌 1 摸 1 张"), DrawOnly.Seat2HandDelta, 1);
		TestEqual(TEXT("外层借刀回收 1 批"), DrawOnly.CollRecycleBatches, 1);
		TestEqual(TEXT("未取走杀正常回收 1 批"), DrawOnly.StrikeRecycleBatches, 1);
	}

	// 4. 伤害子事件 H07 定位致伤牌对照：H07 仍能定位嵌套杀底牌，且取尽后二次取牌/摸牌绝不误读外层借刀
	{
		const FNestedRunResult H07Combo = RunNestedCollateral(940105ULL, {
			MakeListener(TEXT("SK_H07_CLAIM_1"), TEXT("H_H07_1"), EHKAtomicMoment::H07, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::ClaimSettlementBaseCard),
			MakeListener(TEXT("SK_H07_CLAIM_2"), TEXT("H_H07_2"), EHKAtomicMoment::H07, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::ClaimSettlementBaseCard),
			MakeListener(TEXT("SK_H07_DRAW_REM"), TEXT("H_H07_3"), EHKAtomicMoment::H07, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::DrawCards, true)
		}, { { TEXT("SK_H07_CLAIM_1"), TEXT("SK_H07_CLAIM_2") }, { TEXT("SK_H07_CLAIM_2"), TEXT("SK_H07_DRAW_REM") } });
		TestTrue(TEXT("H07 组合运行完成"), H07Combo.bOk);
		TestTrue(TEXT("H07 伤害子事件准确找到并取走致伤杀"), H07Combo.bSeat2HasStrike);
		TestFalse(TEXT("H07 二次取牌严禁误拿外层借刀"), H07Combo.bSeat2HasColl);
		TestEqual(TEXT("H07 杀取尽后剩余底牌摸 0 张，手牌仅 +1"), H07Combo.Seat2HandDelta, 1);
		TestEqual(TEXT("H07 外层借刀仍精确回收 1 批"), H07Combo.CollRecycleBatches, 1);
		TestEqual(TEXT("H07 已取杀回收 0 批"), H07Combo.StrikeRecycleBatches, 0);
		TestEqual(TEXT("H07 无父号自指"), H07Combo.SelfRefCount, 0);

		const FNestedRunResult H07DrawOnly = RunNestedCollateral(940106ULL, {
			MakeListener(TEXT("SK_H07_DRAW_ONLY"), TEXT("H_H07_DRAW"), EHKAtomicMoment::H07, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::DrawCards, true)
		}, {});
		TestTrue(TEXT("H07 仅按剩余致伤牌摸运行完成"), H07DrawOnly.bOk);
		TestEqual(TEXT("H07 未取走致伤杀时准确摸 1 张"), H07DrawOnly.Seat2HandDelta, 1);
		TestEqual(TEXT("H07 对照外层借刀回收 1 批"), H07DrawOnly.CollRecycleBatches, 1);
		TestEqual(TEXT("H07 对照杀回收 1 批"), H07DrawOnly.StrikeRecycleBatches, 1);
	}
	return true;
}

#endif
