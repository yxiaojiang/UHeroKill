// 版权与工程归属：HeroKill
// 职责：全量核销 HK-CORE-006 Step 28C-04（04.01～04.14 共 14 行）统一事件调度器 B68 排序、专项依赖、重验与 B65/B71/B72 取消契约。
// 依赖：AutomationTest、HKWindowScheduler.h。
// 生命周期边界：纯内存测试，零 UObject、零 I/O。

#include "CoreMinimal.h"
#include "Kernel/HKControlledNestingKernel.h"
#include "Kernel/HKWindowScheduler.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C04Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHKCandidateEntry MakeCand(
		uint64 InstId,
		int32 Seat,
		const FString& SkillId,
		int32 Priority,
		bool bMandatory,
		int32 PhaseOrder = 0,
		int32 SpecialDep = 0,
		int32 HandlerIndex = 0,
		uint64 FactId = 1ULL)
	{
		FHKCandidateEntry C;
		C.SourceInstanceId = InstId;
		C.SourceGeneration = 1U;
		C.OwnerSeat = Seat;
		C.SkillId = SkillId;
		C.HandlerIndex = HandlerIndex;
		C.PhaseOrder = PhaseOrder;
		C.SpecialDepOrder = SpecialDep;
		C.Priority = Priority;
		C.bMandatory = bMandatory;
		C.OpportunityKey.FactId = FactId;
		C.OpportunityKey.Moment = EHKAtomicMoment::H09;
		C.OpportunityKey.SourceInstanceId = InstId;
		C.OpportunityKey.SourceGeneration = 1U;
		C.OpportunityKey.HandlerIndex = HandlerIndex;
		return C;
	}

	FHKAtomicStartConfig MakeKernelConfigWithDeck(uint64 BattleId, int32 SeatCount = 2)
	{
		FHKAtomicStartConfig Cfg;
		Cfg.BattleId = BattleId;
		Cfg.BattleSeed = BattleId;
		Cfg.TurnOwnerSeat = 0;
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s % 2 == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		Cfg.Deck.DeckId = TEXT("S28C04_DECK");
		Cfg.Deck.Name = TEXT("04测试牌堆");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.ExpectedTotalCount = 4;
		Cfg.Deck.bShuffle = false;
		for (int32 i = 1; i <= 4; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = TEXT("CARD_DEMO_STRIKE");
			E.Suit = EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(i, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_01Test, "HeroKill.S28C04.04_01.CounterclockwiseAcrossZero", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_01Test::RunTest(const FString& Parameters)
{
	TArray<FHKCandidateEntry> Cands = {
		HeroKillS28C04Tests::MakeCand(1, 0, TEXT("S0"), 5, true),
		HeroKillS28C04Tests::MakeCand(2, 5, TEXT("S5"), 5, true),
		HeroKillS28C04Tests::MakeCand(3, 6, TEXT("S6"), 5, true)
	};
	FHKWindowScheduler::SortCandidatesB68(Cands, 5, 7);
	TestEqual(TEXT("起点席 5 第一"), Cands[0].OwnerSeat, 5);
	TestEqual(TEXT("跨零前席 6 第二"), Cands[1].OwnerSeat, 6);
	TestEqual(TEXT("跨零后席 0 第三"), Cands[2].OwnerSeat, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_02Test, "HeroKill.S28C04.04_02.FrontSeatOptionalBeforeRearSeatMandatory", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_02Test::RunTest(const FString& Parameters)
{
	TArray<FHKCandidateEntry> Cands = {
		HeroKillS28C04Tests::MakeCand(1, 2, TEXT("REAR_MAND"), 9, true),
		HeroKillS28C04Tests::MakeCand(2, 1, TEXT("FRONT_OPT"), 1, false),
		HeroKillS28C04Tests::MakeCand(3, 1, TEXT("FRONT_MAND"), 1, true)
	};
	FHKWindowScheduler::SortCandidatesB68(Cands, 1, 7);
	TestEqual(TEXT("同席强制第一"), Cands[0].SourceInstanceId, 3ULL);
	TestEqual(TEXT("前席可选第二"), Cands[1].SourceInstanceId, 2ULL);
	TestEqual(TEXT("后席强制第三"), Cands[2].SourceInstanceId, 1ULL);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_03Test, "HeroKill.S28C04.04_03.TwoMandatoryStableAndTwoOptionalOwnerChoice", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_03Test::RunTest(const FString& Parameters)
{
	FHKWindowScheduler Sched;
	Sched.OpenWindow(1ULL, 0, 4, {
		HeroKillS28C04Tests::MakeCand(10, 0, TEXT("OPT_B"), 5, false),
		HeroKillS28C04Tests::MakeCand(11, 0, TEXT("OPT_A"), 5, false),
		HeroKillS28C04Tests::MakeCand(12, 0, TEXT("MAND_B"), 5, true),
		HeroKillS28C04Tests::MakeCand(13, 0, TEXT("MAND_A"), 5, true)
	});
	const TArray<FHKCandidateEntry>& Ord = Sched.GetOrderedCandidates();
	TestEqual(TEXT("强制 A 稳定第一"), Ord[0].SkillId, TEXT("MAND_A"));
	TestEqual(TEXT("强制 B 稳定第二"), Ord[1].SkillId, TEXT("MAND_B"));
	Sched.SetOpportunityStatus(Ord[0].OpportunityKey, EHKOpportunityStatus::Completed);
	Sched.SetOpportunityStatus(Ord[1].OpportunityKey, EHKOpportunityStatus::Completed);

	int32 Seat = INDEX_NONE; TArray<FHKCandidateEntry> Tie;
	TestTrue(TEXT("同席同级两可选弹出自选顺序"), Sched.NeedsOwnerOrderChoice(Seat, Tie));
	TestEqual(TEXT("自选席位为 0"), Seat, 0);
	FString Err;
	TestTrue(TEXT("可选按 B->A 顺序提交成功"), Sched.TryApplyOwnerOrderChoice(0, { 10ULL, 11ULL }, Err));
	TestEqual(TEXT("提交后首可选为 OPT_B"), Sched.GetOrderedCandidates()[2].SourceInstanceId, 10ULL);
	FHKCandidateEntry PointOne = HeroKillS28C04Tests::MakeCand(21, 0, TEXT("POINT"), 5, false);
	PointOne.UnitKind = EHKUnitKind::PerDamagePoint; PointOne.OpportunityKey.UnitKind = PointOne.UnitKind;
	FHKCandidateEntry PointTwo = PointOne; PointTwo.UnitIndex = 1; PointTwo.OpportunityKey.UnitIndex = 1;
	Sched.OpenWindow(2ULL, 0, 4, { PointOne, PointTwo });
	TestFalse(TEXT("同一来源的两点机会不要求选择自身顺序"), Sched.NeedsOwnerOrderChoice(Seat, Tie));
	FHKCandidateEntry Other = HeroKillS28C04Tests::MakeCand(22, 0, TEXT("OTHER"), 5, false);
	Sched.OpenWindow(2ULL, 0, 4, { PointTwo, Other, PointOne });
	TestTrue(TEXT("多点来源与另一来源产生两个自选项"), Sched.NeedsOwnerOrderChoice(Seat, Tie));
	TestEqual(TEXT("菜单来源不重复"), Tie.Num(), 2);
	TestTrue(TEXT("合法来源排序成功"), Sched.TryApplyOwnerOrderChoice(0, { 21ULL, 22ULL }, Err));
	TestEqual(TEXT("第一点保持独立机会"), Sched.GetOrderedCandidates()[0].OpportunityKey.UnitIndex, 0ULL);
	TestEqual(TEXT("第二点保持独立机会"), Sched.GetOrderedCandidates()[1].OpportunityKey.UnitIndex, 1ULL);
	TestEqual(TEXT("另一来源排在两点后"), Sched.GetOrderedCandidates()[2].SourceInstanceId, 22ULL);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_04Test, "HeroKill.S28C04.04_04.SpecialStartAndDepOverrideAndCycleReject", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_04Test::RunTest(const FString& Parameters)
{
	// 改判起点覆盖（席 3 起逆时针）
	TArray<FHKCandidateEntry> Cands = {
		HeroKillS28C04Tests::MakeCand(1, 0, TEXT("J0"), 5, false),
		HeroKillS28C04Tests::MakeCand(2, 3, TEXT("J3"), 5, false)
	};
	FHKWindowScheduler::SortCandidatesB68(Cands, 3, 7);
	TestEqual(TEXT("改判起点席 3 先于席 0"), Cands[0].OwnerSeat, 3);

	// 显式规则成环必须拒绝并指出冲突项
	FString Err;
	TestFalse(TEXT("成环专项依赖必须拒绝"), FHKWindowScheduler::ValidateSpecialDependencies({
		{ TEXT("SK_A"), TEXT("SK_B") },
		{ TEXT("SK_B"), TEXT("SK_A") }
	}, Err));
	TestTrue(TEXT("成环错误指明冲突项"), Err.Contains(TEXT("SK_A")) && Err.Contains(TEXT("SK_B")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_05Test, "HeroKill.S28C04.04_05.TransientCostShortageRecheckedAfterEarlierSupply", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_05Test::RunTest(const FString& Parameters)
{
	FHKWindowScheduler Sched;
	Sched.OpenWindow(1ULL, 0, 4, {
		HeroKillS28C04Tests::MakeCand(1, 0, TEXT("NEEDS_COST"), 9, true),
		HeroKillS28C04Tests::MakeCand(2, 1, TEXT("SUPPLIES_COST"), 5, true)
	});
	bool bHasCard = false;
	FHKCandidateEntry Next; bool bClosed = false;
	TestTrue(TEXT("首轮跳过暂缺费用项，先执行补牌项"), Sched.TrySelectNextExecutable(
		[&](const FHKCandidateEntry& E, bool& bTransient, FString& Reason)
		{
			if (E.SourceInstanceId == 1ULL && !bHasCard) { bTransient = true; Reason = TEXT("NoCardYet"); return false; }
			return true;
		}, Next, bClosed));
	TestEqual(TEXT("先执行项为 2"), Next.SourceInstanceId, 2ULL);
	Sched.SetOpportunityStatus(Next.OpportunityKey, EHKOpportunityStatus::Completed);
	bHasCard = true;

	TestTrue(TEXT("补足费用后原暂缺项重新可选"), Sched.TrySelectNextExecutable(
		[&](const FHKCandidateEntry& E, bool& bTransient, FString& Reason) { return bHasCard; }, Next, bClosed));
	TestEqual(TEXT("重验命中原暂缺项 1"), Next.SourceInstanceId, 1ULL);

	// 新内核 FHKAtomicKernel 贯通实测（M2-R1-04）：同级 1 可付 + 1 暂缺不误弹选序菜单；挂起补牌后原暂缺项重验通过执行
	{
		FHKAtomicStartConfig Cfg = HeroKillS28C04Tests::MakeKernelConfigWithDeck(4051ULL, 2);
		FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP");

		FHKAtomicSourceBehavior NeedsCard;
		NeedsCard.Registration.OwnerSeat = 0; NeedsCard.Registration.SkillId = TEXT("OPT_A_NEEDS_COST");
		NeedsCard.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; NeedsCard.Registration.ControlledTestKind = 1;
		NeedsCard.Registration.Priority = 5; NeedsCard.Registration.bMandatory = false;
		NeedsCard.bAskConfirm = true; NeedsCard.RequiredCostCards = 1;
		NeedsCard.MainEffects.Add(Noop);

		FHKAtomicSourceBehavior Payable;
		Payable.Registration.OwnerSeat = 0; Payable.Registration.SkillId = TEXT("OPT_B_PAYABLE");
		Payable.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; Payable.Registration.ControlledTestKind = 1;
		Payable.Registration.Priority = 5; Payable.Registration.bMandatory = false;
		Payable.bAskConfirm = true; Payable.RequiredCostCards = 0;
		Payable.MainEffects.Add(Noop);

		Cfg.SourceBehaviors = { NeedsCard, Payable };
		FHKAtomicKernel K; FString Err;
		TestTrue(TEXT("暂缺费用新内核开局成功"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));

		FHKFactParticipants P; P.ActorSeat = 0; P.TurnOwnerSeat = 0;
		TestTrue(TEXT("提交受控事实触发窗口"), K.TestOnly_SubmitControlledRootFact(1, 0, P, Err));
		const FHKDecisionRequest FirstReq = K.GetOpenRequest();
		TestTrue(TEXT("存在开放请求"), FirstReq.bOpen);
		TestEqual(TEXT("同级 1 可付 + 1 暂缺不得误弹选序菜单，直接问可付项确认"), FirstReq.Kind, EHKRequestKind::SkillConfirm);
		TestEqual(TEXT("首问可付项 OPT_B_PAYABLE"), FirstReq.PromptKey, TEXT("OPT_B_PAYABLE"));

		// 前项挂起期间为席 0 补牌，放行前项后原暂缺项重验通过并弹出确认
		TestTrue(TEXT("前项挂起期间为席 0 补 1 张手牌"), K.TestOnly_MoveCard(1, FHeroKillCardLocation::MakeHand(0), Err));
		TestTrue(TEXT("接受可付项 OPT_B_PAYABLE"), K.SubmitDecision({ FirstReq.BattleId, FirstReq.RequestSeq, FirstReq.ResponderSeat, FirstReq.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));
		TestEqual(TEXT("前项已执行 1 次"), K.GetEffectExecCount(TEXT("OPT_B_PAYABLE:Main:0")), 1);

		const FHKDecisionRequest SecondReq = K.GetOpenRequest();
		TestTrue(TEXT("前项结束后原暂缺项重验通过并弹出确认"), SecondReq.bOpen && SecondReq.Kind == EHKRequestKind::SkillConfirm);
		TestEqual(TEXT("二次确认项为 OPT_A_NEEDS_COST"), SecondReq.PromptKey, TEXT("OPT_A_NEEDS_COST"));
		TestTrue(TEXT("接受补牌后原暂缺项"), K.SubmitDecision({ SecondReq.BattleId, SecondReq.RequestSeq, SecondReq.ResponderSeat, SecondReq.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));
		TestEqual(TEXT("原暂缺项最终执行 1 次"), K.GetEffectExecCount(TEXT("OPT_A_NEEDS_COST:Main:0")), 1);
		TestEqual(TEXT("窗口完整退空"), K.GetFrameStackDepth(), 0);
	}

	// 同级 2 可付 + 1 暂缺：选序菜单仅列出 2 个可付项，过滤暂缺项且可正常提交 2 项顺位
	{
		FHKAtomicStartConfig Cfg = HeroKillS28C04Tests::MakeKernelConfigWithDeck(4052ULL, 2);
		FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP");
		auto MakeOpt = [&](const TCHAR* Name, int32 CostCards)
		{
			FHKAtomicSourceBehavior B;
			B.Registration.OwnerSeat = 0; B.Registration.SkillId = Name;
			B.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; B.Registration.ControlledTestKind = 1;
			B.Registration.Priority = 5; B.Registration.bMandatory = false;
			B.bAskConfirm = true; B.RequiredCostCards = CostCards;
			B.MainEffects.Add(Noop);
			return B;
		};
		Cfg.SourceBehaviors = { MakeOpt(TEXT("OPT_1"), 0), MakeOpt(TEXT("OPT_2"), 0), MakeOpt(TEXT("OPT_3_SHORT"), 1) };
		FHKAtomicKernel K; FString Err;
		TestTrue(TEXT("2 可付 + 1 暂缺开局成功"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		FHKFactParticipants P; P.ActorSeat = 0; P.TurnOwnerSeat = 0;
		TestTrue(TEXT("提交事实弹出选序"), K.TestOnly_SubmitControlledRootFact(1, 0, P, Err));
		const FHKDecisionRequest OrdReq = K.GetOpenRequest();
		TestEqual(TEXT("弹出 SkillOrderChoice"), OrdReq.Kind, EHKRequestKind::SkillOrderChoice);
		TestEqual(TEXT("选序菜单过滤暂缺项后仅含 2 个可付项"), OrdReq.Options.Num(), 2);

		uint64 Id1 = 0ULL, Id2 = 0ULL;
		for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == TEXT("OPT_1")) Id1 = Inst.SourceInstanceId;
			if (Inst.Spec.SkillId == TEXT("OPT_2")) Id2 = Inst.SourceInstanceId;
		}
		FHKAtomicDecisionSubmission OrdSub;
		OrdSub.BattleId = OrdReq.BattleId; OrdSub.RequestSeq = OrdReq.RequestSeq;
		OrdSub.ResponderSeat = OrdReq.ResponderSeat; OrdSub.Kind = OrdReq.Kind;
		OrdSub.ExpectedFrameKind = EHKAtomicFrameKind::AtomicWindow;
		OrdSub.OrderedInstanceIds = { Id2, Id1 };
		TestTrue(TEXT("提交 2 项合法顺位被接受"), K.SubmitDecision(OrdSub, Err));
		TestEqual(TEXT("按自选先问 OPT_2"), K.GetOpenRequest().PromptKey, TEXT("OPT_2"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_06Test, "HeroKill.S28C04.04_06.LostCardOrEquipInvalidatesSuccessorZeroCost", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_06Test::RunTest(const FString& Parameters)
{
	FHKWindowScheduler Sched;
	Sched.OpenWindow(1ULL, 0, 4, { HeroKillS28C04Tests::MakeCand(1, 0, TEXT("LOST_EQUIP"), 5, true) });
	FHKCandidateEntry Next; bool bClosed = false;
	TestFalse(TEXT("永久失效项直接跳过关闭"), Sched.TrySelectNextExecutable(
		[](const FHKCandidateEntry&, bool& bTransient, FString& Reason) { bTransient = false; Reason = TEXT("EquipRemoved"); return false; },
		Next, bClosed));
	TestTrue(TEXT("窗口关闭"), bClosed);
	EHKOpportunityStatus St = EHKOpportunityStatus::Pending;
	TestTrue(TEXT("记录为 Invalidated 终态"), Sched.IsOpportunityAlreadyHandled(Sched.GetOrderedCandidates()[0].OpportunityKey, St));
	TestEqual(TEXT("终态为 Invalidated"), St, EHKOpportunityStatus::Invalidated);

	// 新内核 FHKAtomicKernel 贯通实测（M2-R1-04）：中途条件失效与席位死亡跳过后继，零扣费零额度零弹窗
	FHKAtomicStartConfig Cfg = HeroKillS28C04Tests::MakeKernelConfigWithDeck(4061ULL, 2);
	FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP");

	FHKAtomicSourceBehavior First;
	First.Registration.OwnerSeat = 0; First.Registration.SkillId = TEXT("FIRST_PAUSE");
	First.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; First.Registration.ControlledTestKind = 1;
	First.Registration.Priority = 9; First.bAskConfirm = true;
	First.MainEffects.Add(Noop);

	FHKAtomicSourceBehavior BrokenCond;
	BrokenCond.Registration.OwnerSeat = 0; BrokenCond.Registration.SkillId = TEXT("SUCC_COND_LOST");
	BrokenCond.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; BrokenCond.Registration.ControlledTestKind = 1;
	BrokenCond.Registration.Priority = 5; BrokenCond.Registration.LimitPerTurn = 1;
	BrokenCond.bRequiresPayment = true;
	BrokenCond.MainEffects.Add(Noop);

	FHKAtomicSourceBehavior DeadSucc;
	DeadSucc.Registration.OwnerSeat = 1; DeadSucc.Registration.SkillId = TEXT("SUCC_DEAD");
	DeadSucc.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; DeadSucc.Registration.ControlledTestKind = 1;
	DeadSucc.Registration.Priority = 5; DeadSucc.Registration.LimitPerTurn = 1;
	DeadSucc.bRequiresPayment = true;
	DeadSucc.MainEffects.Add(Noop);

	Cfg.SourceBehaviors = { First, BrokenCond, DeadSucc };
	FHKAtomicKernel K; FString Err;
	TestTrue(TEXT("中途失效新内核开局成功"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
	FHKFactParticipants P; P.ActorSeat = 0; P.TurnOwnerSeat = 0;
	TestTrue(TEXT("提交受控事实停于首项"), K.TestOnly_SubmitControlledRootFact(1, 0, P, Err));

	uint64 BrokenId = 0ULL, DeadId = 0ULL;
	for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
	{
		if (Inst.Spec.SkillId == TEXT("SUCC_COND_LOST")) BrokenId = Inst.SourceInstanceId;
		if (Inst.Spec.SkillId == TEXT("SUCC_DEAD")) DeadId = Inst.SourceInstanceId;
	}
	TestTrue(TEXT("窗口中途置后继条件失效"), K.TestOnly_SetBehaviorCondition(BrokenId, false));
	K.TestOnly_MarkSeatDeadNonTerminal(1);

	const FHKDecisionRequest Req = K.GetOpenRequest();
	TestTrue(TEXT("放行首项"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));
	TestEqual(TEXT("首项正常执行 1 次"), K.GetEffectExecCount(TEXT("FIRST_PAUSE:Main:0")), 1);
	TestFalse(TEXT("两个失效后继均跳过，零残留开放请求"), K.GetOpenRequest().bOpen);
	TestEqual(TEXT("窗口退空"), K.GetFrameStackDepth(), 0);
	TestEqual(TEXT("条件失效后继执行 0 次"), K.GetEffectExecCount(TEXT("SUCC_COND_LOST:Main:0")), 0);
	TestTrue(TEXT("条件失效后继零扣额度"), K.GetRegistry().HasAvailableQuota(BrokenId));
	TestEqual(TEXT("死亡后继执行 0 次"), K.GetEffectExecCount(TEXT("SUCC_DEAD:Main:0")), 0);
	TestTrue(TEXT("死亡后继零扣额度"), K.GetRegistry().HasAvailableQuota(DeadId));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_07Test, "HeroKill.S28C04.04_07.SingleDeclineAllowsOwnOtherOptions", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_07Test::RunTest(const FString& Parameters)
{
	FHKWindowScheduler Sched;
	Sched.OpenWindow(1ULL, 0, 4, {
		HeroKillS28C04Tests::MakeCand(1, 0, TEXT("OPT_1"), 9, false),
		HeroKillS28C04Tests::MakeCand(2, 0, TEXT("OPT_2"), 5, false)
	});
	Sched.MarkSingleItemDeclined(Sched.GetOrderedCandidates()[0].OpportunityKey);
	FHKCandidateEntry Next; bool bClosed = false;
	TestTrue(TEXT("放弃第一项后本人第二项仍继续"), Sched.TrySelectNextExecutable(
		[](const FHKCandidateEntry&, bool&, FString&) { return true; }, Next, bClosed));
	TestEqual(TEXT("命中 OPT_2"), Next.SourceInstanceId, 2ULL);

	// 新内核 FHKAtomicKernel 贯通实测（M2-R1-04）：技能内主效果与追加效果选择放弃均跳过该段不执行，继续后续段
	FHKAtomicStartConfig Cfg = HeroKillS28C04Tests::MakeKernelConfigWithDeck(4071ULL, 2);
	FHKAtomicSourceBehavior InternalChoice;
	InternalChoice.Registration.OwnerSeat = 0; InternalChoice.Registration.SkillId = TEXT("SK_INNER_CHOICE");
	InternalChoice.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact;
	InternalChoice.Registration.ControlledTestKind = 1;
	InternalChoice.Registration.bMandatory = true;
	FHKAtomicEffectStep AskStep; AskStep.HandlerId = TEXT("EFF_NOOP"); AskStep.bAskChoiceBeforeFinish = true;
	FHKAtomicEffectStep RunStep; RunStep.HandlerId = TEXT("EFF_NOOP"); RunStep.bAskChoiceBeforeFinish = false;
	InternalChoice.MainEffects = { AskStep, RunStep };
	InternalChoice.AppendedEffects = { AskStep, RunStep };
	Cfg.SourceBehaviors = { InternalChoice };

	FHKAtomicKernel K; FString Err;
	TestTrue(TEXT("技能内选择内核开局成功"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
	FHKFactParticipants P; P.ActorSeat = 0; P.TurnOwnerSeat = 0;
	TestTrue(TEXT("触发技能并停于主效果段 0 选择"), K.TestOnly_SubmitControlledRootFact(1, 0, P, Err));
	FHKDecisionRequest Req = K.GetOpenRequest();
	TestTrue(TEXT("主效果段 0 弹出 SkillTrigger 确认"), Req.bOpen && K.GetOpenRequestFrameKind() == EHKAtomicFrameKind::SkillTrigger);
	TestTrue(TEXT("放弃主效果段 0"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::SkillTrigger, false }, Err));

	Req = K.GetOpenRequest();
	TestTrue(TEXT("跳过主段 0 并执行主段 1 后，停于追加段 0 选择"), Req.bOpen && K.GetOpenRequestFrameKind() == EHKAtomicFrameKind::SkillTrigger);
	TestTrue(TEXT("放弃追加效果段 0"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::SkillTrigger, false }, Err));

	TestFalse(TEXT("技能执行完毕无残留请求"), K.GetOpenRequest().bOpen);
	TestEqual(TEXT("帧栈清零"), K.GetFrameStackDepth(), 0);
	TestEqual(TEXT("被放弃的主效果段 0 执行 0 次"), K.GetEffectExecCount(TEXT("SK_INNER_CHOICE:Main:0")), 0);
	TestEqual(TEXT("未放弃的主效果段 1 执行 1 次"), K.GetEffectExecCount(TEXT("SK_INNER_CHOICE:Main:1")), 1);
	TestEqual(TEXT("被放弃的追加效果段 0 执行 0 次"), K.GetEffectExecCount(TEXT("SK_INNER_CHOICE:App:0")), 0);
	TestEqual(TEXT("未放弃的追加效果段 1 执行 1 次"), K.GetEffectExecCount(TEXT("SK_INNER_CHOICE:App:1")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_08Test, "HeroKill.S28C04.04_08.PaymentCancelScopeAndMandatoryReject", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_08Test::RunTest(const FString& Parameters)
{
	FHKWindowScheduler Sched;
	Sched.OpenWindow(1ULL, 0, 4, {
		HeroKillS28C04Tests::MakeCand(1, 0, TEXT("OPT_1"), 9, false),
		HeroKillS28C04Tests::MakeCand(2, 0, TEXT("OPT_2"), 5, false),
		HeroKillS28C04Tests::MakeCand(3, 0, TEXT("MAND_0"), 1, true),
		HeroKillS28C04Tests::MakeCand(4, 1, TEXT("OPT_SEAT1"), 5, false)
	});
	FString Err;
	TestFalse(TEXT("强制选牌禁止取消"), Sched.TryCancelAfterEnteringPayment(Sched.GetOrderedCandidates()[0].OpportunityKey, true, 0, Err));
	TestTrue(TEXT("可选进入支付取消成功"), Sched.TryCancelAfterEnteringPayment(Sched.GetOrderedCandidates()[1].OpportunityKey, false, 0, Err));

	// 校验席 0 剩余可选 OPT_2 已关闭，但席 0 强制与席 1 可选保留
	TArray<uint64> Executed;
	FHKCandidateEntry Next; bool bClosed = false;
	while (Sched.TrySelectNextExecutable([](const FHKCandidateEntry&, bool&, FString&) { return true; }, Next, bClosed))
	{
		Executed.Add(Next.SourceInstanceId);
		Sched.SetOpportunityStatus(Next.OpportunityKey, EHKOpportunityStatus::Completed);
	}
	TestEqual(TEXT("仅执行席 0 强制(3) 与席 1 可选(4)"), Executed.Num(), 2);
	TestTrue(TEXT("保留强制项与他席"), Executed.Contains(3ULL) && Executed.Contains(4ULL) && !Executed.Contains(2ULL));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_09Test, "HeroKill.S28C04.04_09.SameOpportunityDedupAndNewFactReentry", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_09Test::RunTest(const FString& Parameters)
{
	FHKWindowScheduler Sched;
	const FHKCandidateEntry C1 = HeroKillS28C04Tests::MakeCand(1, 0, TEXT("SK"), 5, true, 0, 0, 0, 100ULL);
	Sched.OpenWindow(100ULL, 0, 4, { C1 });
	Sched.SetOpportunityStatus(C1.OpportunityKey, EHKOpportunityStatus::Completed);
	EHKOpportunityStatus St = EHKOpportunityStatus::Pending;
	TestTrue(TEXT("同机会经第二入口命中返回已处理终态"), Sched.IsOpportunityAlreadyHandled(C1.OpportunityKey, St));

	// 新事实 FactId=101 构成独立新机会键，允许重新触发
	FHKWindowScheduler Sched2;
	const FHKCandidateEntry C2 = HeroKillS28C04Tests::MakeCand(1, 0, TEXT("SK"), 5, true, 0, 0, 0, 101ULL);
	Sched2.OpenWindow(101ULL, 0, 4, { C2 });
	TestFalse(TEXT("新事实允许重进"), Sched2.IsOpportunityAlreadyHandled(C2.OpportunityKey, St));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_10Test, "HeroKill.S28C04.04_10.ZeroCandidatesCleanCloseNoBusyLoop", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_10Test::RunTest(const FString& Parameters)
{
	FHKWindowScheduler Sched;
	Sched.OpenWindow(1ULL, 0, 4, {});
	FHKCandidateEntry Next; bool bClosed = false;
	TestFalse(TEXT("零候选一次关闭"), Sched.TrySelectNextExecutable([](const FHKCandidateEntry&, bool&, FString&) { return true; }, Next, bClosed));
	TestTrue(TEXT("直接置关闭标志，无忙循环"), bClosed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_11Test, "HeroKill.S28C04.04_11.RearHighPrioMandatoryVsFrontLowPrioOptionalAndSpecialDep", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_11Test::RunTest(const FString& Parameters)
{
	// 无专项依赖：前席(0)可选优先5 必须先于 后席(1)强制优先9
	TArray<FHKCandidateEntry> Normal = {
		HeroKillS28C04Tests::MakeCand(1, 1, TEXT("REAR_MAND9"), 9, true, 0, 0),
		HeroKillS28C04Tests::MakeCand(2, 0, TEXT("FRONT_OPT5"), 5, false, 0, 0)
	};
	FHKWindowScheduler::SortCandidatesB68(Normal, 0, 7);
	TestEqual(TEXT("无专项依赖时前席 0 先问"), Normal[0].OwnerSeat, 0);

	// 专项依赖反序对照：后席声明更高 SpecialDepOrder 才允许跨席优先
	TArray<FHKCandidateEntry> Special = {
		HeroKillS28C04Tests::MakeCand(1, 1, TEXT("REAR_SPEC"), 9, true, 0, 10),
		HeroKillS28C04Tests::MakeCand(2, 0, TEXT("FRONT_NORM"), 5, false, 0, 0)
	};
	FHKWindowScheduler::SortCandidatesB68(Special, 0, 7);
	TestEqual(TEXT("专项依赖允许跨席优先"), Special[0].OwnerSeat, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_12Test, "HeroKill.S28C04.04_12.S19MigrationTableForwardAndReverse", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_12Test::RunTest(const FString& Parameters)
{
	// 对齐 28C-04 迁移表：阶段0 实例3 先行，阶段1 从席0起：席1 优先9(实例1 效果0,1) 先于 席1 优先5(实例4 效果0)，再 席2(实例2 效果0)
	// 期望实例序：3, 1, 1, 4, 2；效果索引：0, 0, 1, 0, 0
	const TArray<FHKCandidateEntry> Forward = {
		HeroKillS28C04Tests::MakeCand(3, 2, TEXT("SK_P0"), 1, true, 0, 0, 0),
		HeroKillS28C04Tests::MakeCand(4, 1, TEXT("SK_P1_LOW"), 5, true, 1, 0, 0),
		HeroKillS28C04Tests::MakeCand(1, 1, TEXT("SK_P1_HI"), 9, true, 1, 0, 0),
		HeroKillS28C04Tests::MakeCand(1, 1, TEXT("SK_P1_HI"), 9, true, 1, 0, 1),
		HeroKillS28C04Tests::MakeCand(2, 2, TEXT("SK_P1_S2"), 9, true, 1, 0, 0)
	};
	TArray<FHKCandidateEntry> Reverse;
	for (int32 i = Forward.Num() - 1; i >= 0; --i) Reverse.Add(Forward[i]);

	TArray<FHKCandidateEntry> A = Forward, B = Reverse;
	FHKWindowScheduler::SortCandidatesB68(A, 0, 4);
	FHKWindowScheduler::SortCandidatesB68(B, 0, 4);

	const uint64 ExpectedInst[5] = { 3ULL, 1ULL, 1ULL, 4ULL, 2ULL };
	const int32 ExpectedEff[5] = { 0, 0, 1, 0, 0 };
	for (int32 i = 0; i < 5; ++i)
	{
		TestEqual(FString::Printf(TEXT("正序第 %d 位实例号"), i), A[i].SourceInstanceId, ExpectedInst[i]);
		TestEqual(FString::Printf(TEXT("正序第 %d 位效果索引"), i), A[i].HandlerIndex, ExpectedEff[i]);
		TestEqual(FString::Printf(TEXT("逆序第 %d 位实例号一致"), i), B[i].SourceInstanceId, ExpectedInst[i]);
		TestEqual(FString::Printf(TEXT("逆序第 %d 位效果索引一致"), i), B[i].HandlerIndex, ExpectedEff[i]);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_13Test, "HeroKill.S28C04.04_13.DeclineAndCancelIdempotentOnReentry", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_13Test::RunTest(const FString& Parameters)
{
	FHKWindowScheduler Sched;
	const FHKCandidateEntry C1 = HeroKillS28C04Tests::MakeCand(1, 0, TEXT("OPT_A"), 9, false, 0, 0, 0, 10ULL);
	const FHKCandidateEntry C2 = HeroKillS28C04Tests::MakeCand(2, 0, TEXT("OPT_B"), 5, false, 0, 0, 0, 10ULL);
	Sched.OpenWindow(10ULL, 0, 4, { C1, C2 });
	Sched.MarkSingleItemDeclined(C1.OpportunityKey);

	EHKOpportunityStatus St = EHKOpportunityStatus::Pending;
	TestTrue(TEXT("主动放弃后另一入口重发仍保持已放弃"), Sched.IsOpportunityAlreadyHandled(C1.OpportunityKey, St));
	TestEqual(TEXT("状态为 Declined"), St, EHKOpportunityStatus::Declined);

	FString Err;
	TestTrue(TEXT("支付取消关闭剩余可选"), Sched.TryCancelAfterEnteringPayment(C2.OpportunityKey, false, 0, Err));
	TestTrue(TEXT("支付取消后重发仍为 Cancelled"), Sched.IsOpportunityAlreadyHandled(C2.OpportunityKey, St) && St == EHKOpportunityStatus::Cancelled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C04_14Test, "HeroKill.S28C04.04_14.ThirdPartySelfAndDeferredTargetPreservesFactVictim", HeroKillS28C04Tests::Flags)
bool FHeroKillS28C04_14Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec CSpec;
	CSpec.OwnerSeat = 2; CSpec.SkillId = TEXT("C_SELF"); CSpec.ListenMoment = EHKAtomicMoment::H09;
	CSpec.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; CSpec.EffectTargetRule = EHKEffectTargetRule::Self;
	FHKSourceRegistrationSpec DSpec;
	DSpec.OwnerSeat = 3; DSpec.SkillId = TEXT("D_DEFERRED"); DSpec.ListenMoment = EHKAtomicMoment::H09;
	DSpec.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; DSpec.EffectTargetRule = EHKEffectTargetRule::DeferredSelect;
	uint64 Id = 0ULL; uint32 Gen = 0U; FString Err;
	Reg.TryRegisterSource(CSpec, 1ULL, Id, Gen, Err);
	Reg.TryRegisterSource(DSpec, 1ULL, Id, Gen, Err);

	FHKAtomicFactRecord Draft;
	Draft.EventId = 1ULL; Draft.FactId = 1ULL; Draft.CommitSeq = 2ULL; Draft.Moment = EHKAtomicMoment::H09;
	Draft.Amount = 1; Draft.Participants.OriginalSourceSeat = 0; Draft.Participants.AffectedSeat = 1; Draft.Participants.FinalDamagedSeat = 1;
	FHKAtomicFactRecord Fact;
	FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Fact, Err);

	TArray<FHKCandidateEntry> Cands; TArray<FHKCandidateExclusion> Excls;
	Reg.CollectCandidates(Fact, 4, Cands, Excls);
	FHKWindowScheduler::SortCandidatesB68(Cands, 0, 4);
	TestEqual(TEXT("丙(2)与丁(3)均入列"), Cands.Num(), 2);
	TestEqual(TEXT("丙只影响自身(2)"), Cands[0].ResolvedEffectTargetSeat, 2);
	TestTrue(TEXT("丁为延后选人"), Cands[1].bDeferredTargetSelect);
	TestEqual(TEXT("事实受伤者始终为乙(1)"), Fact.Participants.AffectedSeat, 1);
	return true;
}

#endif
